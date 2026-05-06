#include "hola/ide/editor_session_bridge.h"

#include "hola/core/file_io.h"
#include "hola/core/json_writer.h"
#include "hola/core/path_utils.h"

namespace hola::ide {

namespace {

constexpr std::string_view kDomain = "ide.editor_session_bridge";
constexpr std::string_view kWorkspaceRestoreFactPrefixRoot = "workspace.restore.entries.";

constexpr std::string_view kSessionFactSuffixes[] = {
    "active_id",
    "document_id",
    "path",
    "dirty",
    "document_type",
    "language",
    "mode",
    "line_count",
    "selection_count",
    "undo_count",
    "redo_count",
    "restore_on_launch",
    "cursor_line",
    "cursor_col",
    "recovery_path",
};

std::string default_binding_key(const Editor& editor) {
    return "ide.editor." + editor.id().to_string();
}

std::string default_surface_path(const Editor& editor) {
    return "ide://editor/" + editor.id().to_string();
}

std::string default_saved_path(const Editor& editor) {
    if (!editor.document().file_path().empty()) {
        return path::normalize(editor.document().file_path());
    }
    if (const auto* last_save = editor.audit_log().last_successful_save();
        last_save != nullptr && !last_save->file_path.empty()) {
        return path::normalize(last_save->file_path);
    }
    return {};
}

std::string recovery_snapshot_path(const Editor& editor,
                                   const core::LifecycleKernel& lifecycle) {
    return path::join(path::join(lifecycle.paths().recovery_dir, "ide"),
                      "editor_" + editor.id().to_string() + ".recovery.json");
}

bool is_workspace_restore_fact_prefix(std::string_view fact_prefix) {
    return fact_prefix.starts_with(kWorkspaceRestoreFactPrefixRoot);
}

std::string workspace_restore_fact_prefix(std::string_view binding_key,
                                          const StableId& entry_id) {
    std::string prefix(kWorkspaceRestoreFactPrefixRoot);
    if (!binding_key.empty()) {
        prefix += binding_key;
        return prefix;
    }

    prefix += "editor";
    if (!entry_id.is_nil()) {
        prefix += '.';
        prefix += entry_id.to_string();
    }
    return prefix;
}

Result<void> persist_recovery_snapshot(const Editor& editor, std::string_view recovery_path) {
    if (recovery_path.empty()) {
        return Status::invalid_argument("recovery path is empty", std::string(kDomain));
    }

    const auto parent = path::parent(recovery_path);
    if (!parent.empty()) {
        HOLA_TRY(path::create_directories(parent));
    }

    JsonWriter writer;
    if (const auto status = editor.serialize(writer); !status.ok()) {
        return status;
    }
    return io::write_text_file(recovery_path, writer.to_string());
}

Result<void> remove_recovery_snapshot_if_present(std::string_view recovery_path) {
    if (recovery_path.empty() || !path::is_file(recovery_path)) {
        return {};
    }
    return io::remove_file(recovery_path);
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

std::string document_type_name(DocumentType type) {
    switch (type) {
        case DocumentType::PlainText:
            return "plain_text";
        case DocumentType::Script:
            return "script";
        case DocumentType::Notebook:
            return "notebook";
        case DocumentType::RichText:
            return "rich_text";
        case DocumentType::Config:
            return "config";
        case DocumentType::Binary:
            return "binary";
        default:
            return "unknown";
    }
}

std::string editor_mode_name(EditorMode mode) {
    switch (mode) {
        case EditorMode::Normal:
            return "normal";
        case EditorMode::Insert:
            return "insert";
        case EditorMode::Visual:
            return "visual";
        case EditorMode::Command:
            return "command";
        case EditorMode::ReadOnly:
            return "read_only";
        default:
            return "unknown";
    }
}

std::string default_display_name(const Editor& editor) {
    const auto saved_path = default_saved_path(editor);
    if (!saved_path.empty()) {
        const auto name = path::filename(saved_path);
        if (!name.empty()) {
            return std::string(name);
        }
    }
    return "Untitled Editor";
}

} // namespace

EditorSessionBridge::EditorSessionBridge(Editor* editor, core::LifecycleKernel* lifecycle)
    : editor_(editor)
    , bridge_(lifecycle) {}

void EditorSessionBridge::attach_editor(Editor* editor) {
    editor_ = editor;
}

void EditorSessionBridge::attach_lifecycle(core::LifecycleKernel* lifecycle) {
    bridge_.attach(lifecycle);
}

EditorWorkspaceEntryView EditorSessionBridge::describe_workspace_entry(
    std::string_view binding_key,
    std::string_view surface) const {
    EditorWorkspaceEntryView view;
    if (editor_ == nullptr) {
        return view;
    }

    const auto& document = editor_->document();
    const std::string saved_path = default_saved_path(*editor_);
    const std::string primary_path = saved_path.empty()
        ? default_surface_path(*editor_)
        : saved_path;
    std::string recovery_path;
    bool has_recovery_snapshot = false;
    if (const auto* lifecycle = bridge_.lifecycle(); lifecycle != nullptr) {
        recovery_path = recovery_snapshot_path(*editor_, *lifecycle);
        has_recovery_snapshot = path::is_file(recovery_path);
        if (!editor_->is_dirty()) {
            recovery_path.clear();
        }
    }

    JsonWriter metadata;
    metadata.begin_object();
    metadata.write("editor_id", editor_->id().to_string());
    metadata.write("document_id", document.id().to_string());
    metadata.write("document_type", document_type_name(document.type()));
    metadata.write("mode", editor_mode_name(editor_->mode()));
    metadata.write("file_path", document.file_path());
    metadata.write("language", document.language());
    metadata.write("version", static_cast<i64>(document.version()));
    metadata.write("line_count", static_cast<i64>(document.line_count()));
    metadata.write("size_bytes", static_cast<i64>(document.size_bytes()));
    metadata.write("readonly", document.is_readonly());
    metadata.write("primary_path", primary_path);
    metadata.write("recovery_path", recovery_path);
    metadata.write("has_recovery_snapshot", has_recovery_snapshot);
    metadata.write("cursor_line", static_cast<i64>(editor_->cursor().line));
    metadata.write("cursor_col", static_cast<i64>(editor_->cursor().col));
    metadata.write("selection_count", static_cast<i64>(editor_->selection_count()));
    metadata.write("dirty", editor_->is_dirty());
    metadata.write("undo_count", static_cast<i64>(editor_->dirty_tracker().undo_count()));
    metadata.write("redo_count", static_cast<i64>(editor_->dirty_tracker().redo_count()));
    metadata.write("metadata_count", static_cast<i64>(editor_->metadata().size()));
    if (const auto* last_save = editor_->audit_log().last_successful_save()) {
        metadata.write("last_save_path", last_save->file_path);
        metadata.write("last_save_version", static_cast<i64>(last_save->version_saved));
        metadata.write("last_save_completed_at_us", last_save->completed_at_us);
    } else {
        metadata.write("last_save_path", "");
    }
    metadata.end_object();

    view.entry_id = editor_->id().raw();
    view.binding_key = binding_key.empty()
        ? default_binding_key(*editor_)
        : std::string(binding_key);
    view.surface = surface.empty() ? "hola.ide" : std::string(surface);
    view.display_name = default_display_name(*editor_);
    view.primary_path = primary_path;
    view.recovery_path = recovery_path;
    view.modified = editor_->is_dirty();
    view.restore_on_launch = view.modified || !saved_path.empty();
    view.document_type = document.type();
    view.language = document.language();
    view.line_count = document.line_count();
    view.size_bytes = document.size_bytes();
    view.selection_count = editor_->selection_count();
    view.undo_count = editor_->dirty_tracker().undo_count();
    view.redo_count = editor_->dirty_tracker().redo_count();
    view.metadata_json = metadata.to_string();
    return view;
}

Result<void> EditorSessionBridge::sync_workspace_entry(std::string_view binding_key,
                                                       std::string_view surface) {
    if (editor_ == nullptr) {
        return Status::failed_precondition("editor is unavailable", std::string(kDomain));
    }

    if (const auto* lifecycle = bridge_.lifecycle(); lifecycle != nullptr) {
        const std::string recovery_snapshot = recovery_snapshot_path(*editor_, *lifecycle);
        if (editor_->is_dirty()) {
            HOLA_TRY(persist_recovery_snapshot(*editor_, recovery_snapshot));
        } else {
            HOLA_TRY(remove_recovery_snapshot_if_present(recovery_snapshot));
        }
    }
    const auto view = describe_workspace_entry(binding_key, surface);

    core::LifecycleWorkspaceEntryDescriptor descriptor;
    descriptor.entry_id = view.entry_id;
    descriptor.binding_key = view.binding_key;
    descriptor.module = "ide";
    descriptor.surface = view.surface;
    descriptor.kind = "editor";
    descriptor.display_name = view.display_name;
    descriptor.primary_path = view.primary_path;
    descriptor.recovery_path = view.recovery_path;
    descriptor.modified = view.modified;
    descriptor.restore_on_launch = view.restore_on_launch;
    descriptor.metadata_json = view.metadata_json;
    HOLA_TRY(bridge_.sync_workspace_entry(descriptor));

    auto context = editor_->runtime_lifecycle_sync_;
    context.lifecycle = bridge_.lifecycle();
    context.binding_key = view.binding_key;
    context.surface = view.surface;

    if (is_workspace_restore_fact_prefix(context.fact_prefix)) {
        const std::string next_prefix =
            workspace_restore_fact_prefix(view.binding_key, view.entry_id);
        if (context.fact_prefix != next_prefix) {
            HOLA_TRY(clear_session_facts(editor_->runtime_lifecycle_sync_.lifecycle,
                                         editor_->runtime_lifecycle_sync_.fact_prefix));
            context.fact_prefix = next_prefix;
            editor_->bind_runtime_lifecycle_sync(context);
            HOLA_TRY(sync_session_facts(context.fact_prefix));
            return {};
        }
    }

    editor_->bind_runtime_lifecycle_sync(std::move(context));
    return {};
}

Result<void> EditorSessionBridge::remove_workspace_entry(std::string_view binding_key) {
    if (editor_ == nullptr) {
        return Status::failed_precondition("editor is unavailable", std::string(kDomain));
    }

    const std::string resolved_key = binding_key.empty()
        ? default_binding_key(*editor_)
        : std::string(binding_key);
    HOLA_TRY(bridge_.remove_workspace_entry(resolved_key));
    if (const auto* lifecycle = bridge_.lifecycle(); lifecycle != nullptr) {
        HOLA_TRY(remove_recovery_snapshot_if_present(
            recovery_snapshot_path(*editor_, *lifecycle)));
    }

    HOLA_TRY(clear_session_facts(editor_->runtime_lifecycle_sync_.lifecycle,
                                 editor_->runtime_lifecycle_sync_.fact_prefix));
    editor_->clear_runtime_lifecycle_sync();
    return {};
}

Result<void> EditorSessionBridge::sync_session_facts(std::string_view fact_prefix) {
    if (editor_ == nullptr) {
        return Status::failed_precondition("editor is unavailable", std::string(kDomain));
    }
    if (fact_prefix.empty()) {
        return Status::invalid_argument("fact prefix is empty", std::string(kDomain));
    }
    const std::string resolved_fact_prefix(fact_prefix);

    const std::string resolved_binding_key = editor_->runtime_lifecycle_sync_.binding_key.empty()
        ? default_binding_key(*editor_)
        : editor_->runtime_lifecycle_sync_.binding_key;
    const std::string resolved_surface = editor_->runtime_lifecycle_sync_.surface.empty()
        ? std::string("hola.ide")
        : editor_->runtime_lifecycle_sync_.surface;

    auto* previous_lifecycle = editor_->runtime_lifecycle_sync_.lifecycle;
    const std::string previous_prefix = editor_->runtime_lifecycle_sync_.fact_prefix;
    if (!previous_prefix.empty() &&
        (previous_lifecycle != bridge_.lifecycle() || previous_prefix != resolved_fact_prefix)) {
        HOLA_TRY(clear_session_facts(previous_lifecycle, previous_prefix));
    }

    if (bridge_.lifecycle() != nullptr) {
        Editor::RuntimeLifecycleSyncContext context;
        context.lifecycle = bridge_.lifecycle();
        context.binding_key = resolved_binding_key;
        context.surface = resolved_surface;
        context.fact_prefix = resolved_fact_prefix;
        editor_->bind_runtime_lifecycle_sync(std::move(context));
    }

    const auto view = describe_workspace_entry(resolved_binding_key, resolved_surface);
    const std::string& prefix = resolved_fact_prefix;
    HOLA_TRY(bridge_.set_session_fact(prefix + ".active_id",
                                      editor_->id().to_string()));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".document_id",
                                      editor_->document().id().to_string()));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".path", view.primary_path));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".dirty",
                                      view.modified ? "true" : "false"));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".document_type",
                                      document_type_name(view.document_type)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".language",
                                      view.language));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".mode",
                                      editor_mode_name(editor_->mode())));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".line_count",
                                      std::to_string(view.line_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".selection_count",
                                      std::to_string(view.selection_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".undo_count",
                                      std::to_string(view.undo_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".redo_count",
                                      std::to_string(view.redo_count)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".restore_on_launch",
                                      view.restore_on_launch ? "true" : "false"));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".cursor_line",
                                      std::to_string(editor_->cursor().line)));
    HOLA_TRY(bridge_.set_session_fact(prefix + ".cursor_col",
                                      std::to_string(editor_->cursor().col)));
    if (!view.recovery_path.empty()) {
        HOLA_TRY(bridge_.set_session_fact(prefix + ".recovery_path",
                                          view.recovery_path));
    } else {
        HOLA_TRY(bridge_.clear_session_fact(prefix + ".recovery_path"));
    }
    return {};
}

} // namespace hola::ide
