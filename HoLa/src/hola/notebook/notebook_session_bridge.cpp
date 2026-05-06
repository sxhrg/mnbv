// hola/notebook/notebook_session_bridge.cpp
#include "hola/notebook/notebook_session_bridge.h"

#include "hola/core/file_io.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

namespace hola::notebook {

namespace {

constexpr std::string_view kDomain = "notebook.session_bridge";
constexpr std::string_view kWorkspaceRestoreFactPrefixRoot = "workspace.restore.entries.";

constexpr std::string_view kSessionFactSuffixes[] = {
    "active_id",
    "path",
    "title",
    "modified",
    "state",
    "kernel_type",
    "kernel_name",
    "kernel_language",
    "cell_count",
    "execution_count",
    "snapshot_count",
    "recovery_count",
    "last_saved_at_us",
    "last_recovery_at_us",
    "restore_on_launch",
    "recovery_path",
};

std::string default_binding_key(const NotebookSession& session) {
    return "notebook.session." + session.id().to_string();
}

std::string default_surface_path(const NotebookSession& session) {
    return "notebook://session/" + session.id().to_string();
}

std::string saved_path(const NotebookSession& session) {
    return session.notebook_path().empty()
        ? std::string{}
        : path::normalize(session.notebook_path());
}

std::string default_display_name(const NotebookSession& session) {
    if (!session.title().empty()) {
        return session.title();
    }
    const std::string path_text = saved_path(session);
    if (!path_text.empty()) {
        const auto name = path::filename(path_text);
        if (!name.empty()) {
            return std::string(name);
        }
    }
    return "Untitled Notebook";
}

std::string recovery_snapshot_path(const NotebookSession& session,
                                   const core::LifecycleKernel& lifecycle) {
    return path::join(path::join(lifecycle.paths().recovery_dir, "notebook"),
                      "session_" + session.id().to_string() + ".notebook.json");
}

Result<void> persist_recovery_snapshot(const NotebookSession& session,
                                       std::string_view recovery_path) {
    if (recovery_path.empty()) {
        return Status::invalid_argument("recovery path is empty", std::string(kDomain));
    }

    const auto parent = path::parent(recovery_path);
    if (!parent.empty()) {
        HOLA_TRY(path::create_directories(parent));
    }

    JsonWriter writer;
    HOLA_TRY(session.serialize(writer));
    return io::write_text_file(std::string(recovery_path), writer.to_string());
}

Result<void> remove_recovery_snapshot_if_present(std::string_view recovery_path) {
    if (recovery_path.empty() || !path::is_file(recovery_path)) {
        return {};
    }
    return io::remove_file(std::string(recovery_path));
}

const char* session_state_name(SessionState state) {
    switch (state) {
        case SessionState::Initializing:
            return "initializing";
        case SessionState::Ready:
            return "ready";
        case SessionState::Busy:
            return "busy";
        case SessionState::ShuttingDown:
            return "shutting_down";
        case SessionState::Closed:
            return "closed";
        case SessionState::Error:
            return "error";
        default:
            return "unknown";
    }
}

const char* kernel_type_name(KernelType type) {
    switch (type) {
        case KernelType::Native:
            return "native";
        case KernelType::Python:
            return "python";
        case KernelType::R:
            return "r";
        case KernelType::Julia:
            return "julia";
        case KernelType::Lua:
            return "lua";
        case KernelType::Custom:
            return "custom";
        default:
            return "unknown";
    }
}

bool is_workspace_restore_fact_prefix(std::string_view fact_prefix) {
    return fact_prefix.starts_with(kWorkspaceRestoreFactPrefixRoot);
}

Result<void> clear_session_facts(core::LifecycleKernel* lifecycle, std::string_view fact_prefix) {
    if (lifecycle == nullptr || fact_prefix.empty()) {
        return {};
    }

    core::LifecycleBridge bridge(lifecycle);
    for (const auto suffix : kSessionFactSuffixes) {
        HOLA_TRY(bridge.clear_session_fact(std::string(fact_prefix) + "." + std::string(suffix)));
    }
    return {};
}

} // namespace

std::string notebook_workspace_restore_fact_prefix(std::string_view binding_key,
                                                   const StableId& entry_id) {
    std::string prefix(kWorkspaceRestoreFactPrefixRoot);
    if (!binding_key.empty()) {
        prefix += binding_key;
        return prefix;
    }

    prefix += "notebook";
    if (!entry_id.is_nil()) {
        prefix += '.';
        prefix += entry_id.to_string();
    }
    return prefix;
}

NotebookSessionBridge::NotebookSessionBridge(NotebookSession* session,
                                             core::LifecycleKernel* lifecycle)
    : session_(session)
    , bridge_(lifecycle) {}

void NotebookSessionBridge::attach_session(NotebookSession* session) {
    session_ = session;
}

void NotebookSessionBridge::attach_lifecycle(core::LifecycleKernel* lifecycle) {
    bridge_.attach(lifecycle);
}

NotebookWorkspaceEntryView NotebookSessionBridge::describe_workspace_entry(
    std::string_view binding_key,
    std::string_view surface) const {
    NotebookWorkspaceEntryView view;
    if (session_ == nullptr) {
        return view;
    }

    const std::string primary_path = saved_path(*session_).empty()
        ? default_surface_path(*session_)
        : saved_path(*session_);
    std::string recovery_path;
    if (const auto* lifecycle = bridge_.lifecycle(); lifecycle != nullptr && session_->modified()) {
        recovery_path = recovery_snapshot_path(*session_, *lifecycle);
    }

    JsonWriter metadata;
    metadata.begin_object();
    metadata.write("session_id", session_->id().to_string());
    metadata.write("state", session_state_name(session_->state()));
    metadata.write("kernel_type", kernel_type_name(session_->kernel_info().type));
    metadata.write("kernel_name", session_->kernel_info().name);
    metadata.write("kernel_version", session_->kernel_info().version);
    metadata.write("kernel_display_name", session_->kernel_info().display_name);
    metadata.write("language", session_->kernel_info().language);
    metadata.write("notebook_path", session_->notebook_path());
    metadata.write("title", session_->title());
    metadata.write("cell_count", static_cast<i64>(session_->cell_count()));
    metadata.write("execution_count", static_cast<i64>(session_->execution_count()));
    metadata.write("snapshot_count", static_cast<i64>(session_->snapshots().size()));
    metadata.write("recovery_count", static_cast<i64>(session_->recovery_records().size()));
    metadata.write("created_at_us", session_->created_at_us());
    metadata.write("last_activity_us", session_->last_activity_us());
    metadata.write("last_saved_at_us", session_->last_saved_at_us());
    metadata.write("last_recovery_at_us", session_->last_recovery_at_us());
    metadata.write("modified", session_->modified());
    metadata.write("primary_path", primary_path);
    metadata.write("recovery_path", recovery_path);
    if (const auto* recovery = session_->latest_recovery(); recovery != nullptr) {
        metadata.write("latest_recovery_id", recovery->id().to_string());
        metadata.write("latest_recovery_reason", static_cast<i64>(recovery->reason()));
    }
    metadata.end_object();

    view.entry_id = session_->id().raw();
    view.binding_key = binding_key.empty()
        ? default_binding_key(*session_)
        : std::string(binding_key);
    view.surface = surface.empty() ? "hola.notebook" : std::string(surface);
    view.display_name = default_display_name(*session_);
    view.primary_path = primary_path;
    view.recovery_path = recovery_path;
    view.modified = session_->modified();
    view.restore_on_launch = session_->modified() || !saved_path(*session_).empty();
    view.kernel_name = session_->kernel_info().name;
    view.language = session_->kernel_info().language;
    view.cell_count = session_->cell_count();
    view.execution_count = session_->execution_count();
    view.snapshot_count = static_cast<u32>(session_->snapshots().size());
    view.recovery_count = static_cast<u32>(session_->recovery_records().size());
    view.metadata_json = metadata.to_string();
    return view;
}

Result<void> NotebookSessionBridge::sync_workspace_entry(std::string_view binding_key,
                                                         std::string_view surface) const {
    if (session_ == nullptr) {
        return Status::failed_precondition("notebook session is unavailable", std::string(kDomain));
    }

    if (const auto* lifecycle = bridge_.lifecycle(); lifecycle != nullptr) {
        const std::string recovery_path = recovery_snapshot_path(*session_, *lifecycle);
        if (session_->modified()) {
            HOLA_TRY(persist_recovery_snapshot(*session_, recovery_path));
        } else {
            HOLA_TRY(remove_recovery_snapshot_if_present(recovery_path));
        }
    }

    const auto view = describe_workspace_entry(binding_key, surface);

    core::LifecycleWorkspaceEntryDescriptor descriptor;
    descriptor.entry_id = view.entry_id;
    descriptor.binding_key = view.binding_key;
    descriptor.module = "notebook";
    descriptor.surface = view.surface;
    descriptor.kind = "notebook";
    descriptor.display_name = view.display_name;
    descriptor.primary_path = view.primary_path;
    descriptor.recovery_path = view.recovery_path;
    descriptor.modified = view.modified;
    descriptor.restore_on_launch = view.restore_on_launch;
    descriptor.metadata_json = view.metadata_json;
    HOLA_TRY(bridge_.sync_workspace_entry(descriptor));

    auto context = session_->runtime_lifecycle_sync_;
    if (context.lifecycle != nullptr) {
        context.lifecycle = bridge_.lifecycle();
        context.binding_key = view.binding_key;
        context.surface = view.surface;

        if (is_workspace_restore_fact_prefix(context.fact_prefix)) {
            const std::string next_prefix =
                notebook_workspace_restore_fact_prefix(view.binding_key, view.entry_id);
            if (context.fact_prefix != next_prefix) {
                HOLA_TRY(clear_session_facts(session_->runtime_lifecycle_sync_.lifecycle,
                                             session_->runtime_lifecycle_sync_.fact_prefix));
                context.fact_prefix = next_prefix;
                session_->bind_runtime_lifecycle_sync(context);
                HOLA_TRY(sync_session_facts(context.fact_prefix, context.binding_key, context.surface));
                return {};
            }
        }

        session_->bind_runtime_lifecycle_sync(std::move(context));
    }

    return {};
}

Result<void> NotebookSessionBridge::remove_workspace_entry(std::string_view binding_key) const {
    if (session_ == nullptr) {
        return Status::failed_precondition("notebook session is unavailable", std::string(kDomain));
    }

    const std::string resolved_key = binding_key.empty()
        ? default_binding_key(*session_)
        : std::string(binding_key);
    HOLA_TRY(bridge_.remove_workspace_entry(resolved_key));

    if (const auto* lifecycle = bridge_.lifecycle(); lifecycle != nullptr) {
        HOLA_TRY(remove_recovery_snapshot_if_present(
            recovery_snapshot_path(*session_, *lifecycle)));
    }

    HOLA_TRY(clear_session_facts(session_->runtime_lifecycle_sync_.lifecycle,
                                 session_->runtime_lifecycle_sync_.fact_prefix));
    session_->clear_runtime_lifecycle_sync();
    return {};
}

Result<void> NotebookSessionBridge::sync_session_facts(std::string_view fact_prefix,
                                                       std::string_view binding_key,
                                                       std::string_view surface) const {
    if (session_ == nullptr) {
        return Status::failed_precondition("notebook session is unavailable", std::string(kDomain));
    }
    if (fact_prefix.empty()) {
        return Status::invalid_argument("fact prefix is empty", std::string(kDomain));
    }

    const std::string resolved_binding_key = binding_key.empty()
        ? (session_->runtime_lifecycle_sync_.binding_key.empty()
            ? default_binding_key(*session_)
            : session_->runtime_lifecycle_sync_.binding_key)
        : std::string(binding_key);
    const std::string resolved_surface = surface.empty()
        ? (session_->runtime_lifecycle_sync_.surface.empty()
            ? std::string("hola.notebook")
            : session_->runtime_lifecycle_sync_.surface)
        : std::string(surface);

    auto* previous_lifecycle = session_->runtime_lifecycle_sync_.lifecycle;
    const std::string previous_prefix = session_->runtime_lifecycle_sync_.fact_prefix;
    if (!previous_prefix.empty() &&
        (previous_lifecycle != bridge_.lifecycle() || previous_prefix != fact_prefix)) {
        HOLA_TRY(clear_session_facts(previous_lifecycle, previous_prefix));
    }

    if (bridge_.lifecycle() != nullptr) {
        NotebookSession::RuntimeLifecycleSyncContext context;
        context.lifecycle = bridge_.lifecycle();
        context.binding_key = resolved_binding_key;
        context.surface = resolved_surface;
        context.fact_prefix = std::string(fact_prefix);
        session_->bind_runtime_lifecycle_sync(std::move(context));
    }

    const auto view = describe_workspace_entry(resolved_binding_key, resolved_surface);
    const std::string prefix(fact_prefix);
    HOLA_TRY(bridge_.set_session_fact(prefix + ".active_id", session_->id().to_string()));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".path", view.primary_path));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".title", view.display_name));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".modified", view.modified ? "true" : "false"));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".state", session_state_name(session_->state())));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".kernel_type",
                                      kernel_type_name(session_->kernel_info().type)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".kernel_name", session_->kernel_info().name));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".kernel_language",
                                      session_->kernel_info().language));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".cell_count",
                                      std::to_string(view.cell_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".execution_count",
                                      std::to_string(view.execution_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".snapshot_count",
                                      std::to_string(view.snapshot_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".recovery_count",
                                      std::to_string(view.recovery_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".last_saved_at_us",
                                      std::to_string(session_->last_saved_at_us())));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".last_recovery_at_us",
                                      std::to_string(session_->last_recovery_at_us())));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".restore_on_launch",
                                      view.restore_on_launch ? "true" : "false"));
    if (!view.recovery_path.empty()) {
        HOLA_TRY(bridge_.set_session_fact(prefix + ".recovery_path", view.recovery_path));
    } else {
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".recovery_path"));
    }
    return {};
}

} // namespace hola::notebook
