#include "hola/render/device_backend_session.h"

#include "hola/core/json_writer.h"

#include <algorithm>
#include <cassert>
#include <limits>
#include <optional>
#include <utility>

namespace hola::render {

namespace {

constexpr std::string_view kDomain = "render.device_backend.session";

std::string default_binding_key(const DeviceBackendDocument& document) {
    return "render.device_backend." + document.id().to_string();
}

const char* module_state_name(core::ModuleAssemblyState state) {
    switch (state) {
        case core::ModuleAssemblyState::Planned: return "planned";
        case core::ModuleAssemblyState::Starting: return "starting";
        case core::ModuleAssemblyState::Ready: return "ready";
        case core::ModuleAssemblyState::Degraded: return "degraded";
        case core::ModuleAssemblyState::Failed: return "failed";
        case core::ModuleAssemblyState::Stopped: return "stopped";
        case core::ModuleAssemblyState::Disabled: return "disabled";
    }
    return "unknown";
}

i32 narrow_count(i64 value) {
    assert(value >= 0);
    if (value <= 0) {
        return 0;
    }

    constexpr i64 kMaxCount = static_cast<i64>(std::numeric_limits<i32>::max());
    return static_cast<i32>(std::min(value, kMaxCount));
}

std::string truncated_summary_text(std::string_view text, size_t max_chars = 96) {
    if (text.size() <= max_chars) {
        return std::string(text);
    }
    if (max_chars <= 3) {
        return std::string(text.substr(0, max_chars));
    }
    return std::string(text.substr(0, max_chars - 3)) + "...";
}

std::string active_selection_summary_suffix(
    const StableId& selection_id,
    bool has_active_selection,
    bool degraded,
    bool validated,
    i64 revision,
    std::string_view rationale) {
    if (!has_active_selection) {
        return {};
    }

    std::string suffix;
    if (!selection_id.is_nil()) {
        suffix += " selection=" + selection_id.to_string();
    }
    if (revision > 0) {
        suffix += " rev=" + std::to_string(revision);
    }
    if (degraded) {
        suffix += " degraded";
    }
    if (!validated) {
        suffix += " unvalidated";
    }
    if (!rationale.empty() && (degraded || !validated)) {
        suffix += " rationale=" + truncated_summary_text(rationale);
    }
    return suffix;
}

core::ModuleAssemblyState module_state_from_workspace(
    const DeviceBackendWorkspaceDescriptor& descriptor) {
    if (descriptor.pending_task_count > 0 || descriptor.running_task_count > 0) {
        return core::ModuleAssemblyState::Starting;
    }
    if (descriptor.governance_health == DeviceBackendGovernanceHealth::Blocked
        || descriptor.failed_task_count > 0) {
        return core::ModuleAssemblyState::Failed;
    }
    if (descriptor.governance_health == DeviceBackendGovernanceHealth::AttentionNeeded
        || descriptor.cancelled_task_count > 0) {
        return core::ModuleAssemblyState::Degraded;
    }
    if (descriptor.profile_count > 0) {
        return descriptor.has_active_selection
            ? core::ModuleAssemblyState::Ready
            : core::ModuleAssemblyState::Degraded;
    }
    return core::ModuleAssemblyState::Planned;
}

std::string make_summary(
    const DeviceBackendWorkspaceDescriptor& descriptor,
    core::ModuleAssemblyState module_state) {
    const std::string display_name = descriptor.display_name.empty()
        ? std::string("Device Backend")
        : descriptor.display_name;

    std::string summary =
        display_name + " [" + std::string(module_state_name(module_state)) + "]";
    summary += " profiles=" + std::to_string(descriptor.profile_count);
    summary += " health="
        + std::string(device_backend_governance_health_name(descriptor.governance_health));
    if (!descriptor.active_backend.empty()) {
        summary += " backend=" + descriptor.active_backend;
    }
    summary += active_selection_summary_suffix(
        descriptor.active_selection_id,
        descriptor.has_active_selection,
        descriptor.active_selection_degraded,
        descriptor.active_selection_validated,
        descriptor.active_selection_revision,
        descriptor.active_selection_rationale);
    if (descriptor.pending_task_count > 0) {
        summary += " pending_tasks=" + std::to_string(descriptor.pending_task_count);
    }
    if (descriptor.running_task_count > 0) {
        summary += " running_tasks=" + std::to_string(descriptor.running_task_count);
    }
    return summary;
}

DeviceBackendWorkspaceGovernanceState make_governance_state(
    const DeviceBackendWorkspaceDescriptor& descriptor) {
    DeviceBackendWorkspaceGovernanceState governance;
    governance.governance_health = descriptor.governance_health;
    governance.module_state = module_state_from_workspace(descriptor);
    governance.active_profile_id = descriptor.active_profile_id;
    governance.active_selection_id = descriptor.active_selection_id;
    governance.active_backend = descriptor.active_backend;
    governance.active_device_name = descriptor.active_device_name;
    governance.active_selection_degraded = descriptor.active_selection_degraded;
    governance.has_active_selection = descriptor.has_active_selection;
    governance.active_selection_validated = descriptor.active_selection_validated;
    governance.active_selection_revision = descriptor.active_selection_revision;
    governance.active_selection_timestamp = descriptor.active_selection_timestamp;
    governance.active_selection_rationale = descriptor.active_selection_rationale;
    governance.lifecycle_bound = descriptor.lifecycle_bound;
    governance.diagnostics_available = descriptor.diagnostics_available;
    governance.diagnostics_healthy = descriptor.diagnostics_healthy;
    governance.recovery_points_available = descriptor.recovery_points_available;
    governance.batch_ready = descriptor.batch_ready;
    governance.warning_count = narrow_count(static_cast<i64>(descriptor.warnings.size()));
    governance.blocker_count = narrow_count(static_cast<i64>(descriptor.blockers.size()));
    governance.summary = make_summary(descriptor, governance.module_state);
    return governance;
}

void write_background_task_summary(JsonWriter& writer, const DeviceBackendBackgroundTask& task) {
    writer.begin_object();
    writer.write("id", task.id.to_string());
    writer.write("profile_id", task.profile_id.to_string());
    writer.write("kind", static_cast<i64>(task.kind));
    writer.write("kind_name", std::string(device_backend_task_kind_name(task.kind)));
    writer.write("name", task.name);
    writer.write("state", static_cast<i64>(task.state));
    writer.write("state_name", std::string(device_backend_task_state_name(task.state)));
    writer.write("deep_probe", task.deep_probe);
    writer.write("created_at_ms", task.created_at_ms);
    writer.write("started_at_ms", task.started_at_ms);
    writer.write("finished_at_ms", task.finished_at_ms);
    writer.write("actor", task.actor);
    writer.write("summary", task.summary);
    writer.write("last_error", task.last_error);
    if (task.batch_id.has_value()) {
        writer.write("batch_id", task.batch_id->to_string());
    } else {
        writer.write_null("batch_id");
    }
    writer.end_object();
}

std::string join_stable_ids(const std::vector<StableId>& ids) {
    std::string joined;
    for (const auto& id : ids) {
        if (!joined.empty()) {
            joined.push_back(',');
        }
        joined += id.to_string();
    }
    return joined;
}

DeviceBackendWorkspaceEntryView make_workspace_view(
    const DeviceBackendWorkspaceEntry& workspace) {
    DeviceBackendWorkspaceEntryView view;
    view.workspace = workspace;
    view.entry_id = workspace.session_entry.entry_id;
    view.binding_key = workspace.session_entry.binding_key;
    view.surface = workspace.session_entry.surface;
    view.kind = workspace.session_entry.kind;
    view.display_name = workspace.session_entry.display_name;
    view.primary_path = workspace.session_entry.primary_path;
    view.recovery_path = workspace.session_entry.recovery_path;
    view.modified = workspace.session_entry.modified;
    view.restore_on_launch = workspace.session_entry.restore_on_launch;
    view.profile_count = narrow_count(workspace.descriptor.profile_count);
    view.draft_count = narrow_count(workspace.descriptor.draft_count);
    view.pending_task_count = narrow_count(workspace.descriptor.pending_task_count);
    view.running_task_count = narrow_count(workspace.descriptor.running_task_count);
    view.completed_task_count = narrow_count(workspace.descriptor.completed_task_count);
    view.failed_task_count = narrow_count(workspace.descriptor.failed_task_count);
    view.cancelled_task_count = narrow_count(workspace.descriptor.cancelled_task_count);
    view.background_tasks_idle = workspace.descriptor.background_tasks_idle;
    view.bridge_count = narrow_count(workspace.descriptor.bridge_count);
    view.version_count = narrow_count(workspace.descriptor.version_count);
    view.audit_count = narrow_count(workspace.descriptor.audit_count);
    view.recovery_point_count = narrow_count(workspace.descriptor.recovery_point_count);
    view.batch_count = narrow_count(workspace.descriptor.batch_count);
    view.latest_batch_id = workspace.descriptor.latest_batch_id;
    view.latest_batch_name = workspace.descriptor.latest_batch_name;
    view.latest_batch_state = workspace.descriptor.latest_batch_state;
    view.latest_batch_task_id = workspace.descriptor.latest_batch_task_id;
    view.latest_batch_task = workspace.descriptor.latest_batch_task;
    view.latest_diagnostics_task_id = workspace.descriptor.latest_diagnostics_task_id;
    view.latest_diagnostics_task_name = workspace.descriptor.latest_diagnostics_task_name;
    view.latest_diagnostics_task_state = workspace.descriptor.latest_diagnostics_task_state;
    view.latest_diagnostics_task = workspace.descriptor.latest_diagnostics_task;
    view.latest_recovery_task_id = workspace.descriptor.latest_recovery_task_id;
    view.latest_recovery_task_name = workspace.descriptor.latest_recovery_task_name;
    view.latest_recovery_task_state = workspace.descriptor.latest_recovery_task_state;
    view.latest_recovery_task = workspace.descriptor.latest_recovery_task;
    view.latest_task_id = workspace.descriptor.latest_task_id;
    view.latest_task_name = workspace.descriptor.latest_task_name;
    view.latest_task_state = workspace.descriptor.latest_task_state;
    view.latest_task = workspace.descriptor.latest_task;
    view.active_profile_id = workspace.governance.active_profile_id;
    view.active_selection_id = workspace.governance.active_selection_id;
    view.active_backend = workspace.governance.active_backend;
    view.active_device_name = workspace.governance.active_device_name;
    view.active_selection_degraded = workspace.governance.active_selection_degraded;
    view.has_active_selection = workspace.governance.has_active_selection;
    view.active_selection_validated = workspace.governance.active_selection_validated;
    view.active_selection_revision = workspace.governance.active_selection_revision;
    view.active_selection_timestamp = workspace.governance.active_selection_timestamp;
    view.active_selection_rationale = workspace.governance.active_selection_rationale;
    view.governance_health = workspace.governance.governance_health;
    view.module_state = workspace.governance.module_state;
    view.lifecycle_bound = workspace.governance.lifecycle_bound;
    view.diagnostics_available = workspace.governance.diagnostics_available;
    view.diagnostics_healthy = workspace.governance.diagnostics_healthy;
    view.recovery_points_available = workspace.governance.recovery_points_available;
    view.batch_ready = workspace.governance.batch_ready;
    view.warning_count = workspace.governance.warning_count;
    view.blocker_count = workspace.governance.blocker_count;
    view.summary = workspace.governance.summary;
    view.project_ids = workspace.descriptor.project_ids;
    view.timeline_ids = workspace.descriptor.timeline_ids;
    view.history_ids = workspace.descriptor.history_ids;
    view.delivery_ids = workspace.descriptor.delivery_ids;
    view.metadata_json = workspace.metadata_json;
    view.metadata_corrected = workspace.metadata_corrected;
    view.metadata_migrated = workspace.metadata_migrated;
    return view;
}

std::optional<core::SessionWorkspaceEntry> existing_workspace_entry(
    const core::LifecycleKernel* lifecycle,
    std::string_view binding_key) {
    if (lifecycle == nullptr || binding_key.empty()) {
        return std::nullopt;
    }
    return lifecycle->workspace_entry(binding_key);
}

std::optional<DeviceBackendWorkspaceDescriptor> existing_workspace_descriptor(
    const DeviceBackendDocument& document,
    const core::SessionWorkspaceEntry& entry,
    std::string_view binding_key) {
    if (entry.metadata_json.empty()) {
        return std::nullopt;
    }

    auto descriptor = DeviceBackendWorkspaceBridge::deserialize_descriptor_json(entry.metadata_json);
    if (!descriptor.ok()) {
        return std::nullopt;
    }

    if (descriptor.value().document_id != document.id()) {
        return std::nullopt;
    }
    if (descriptor.value().binding_key.empty()
        || descriptor.value().binding_key != binding_key) {
        return std::nullopt;
    }
    return descriptor.value();
}

DeviceBackendWorkspaceBindingOptions canonicalize_workspace_options(
    const DeviceBackendDocument& document,
    const core::LifecycleKernel* lifecycle,
    DeviceBackendWorkspaceBindingOptions options) {
    const std::string resolved_binding_key = options.binding_key.empty()
        ? default_binding_key(document)
        : std::move(options.binding_key);
    options.binding_key = resolved_binding_key;

    const auto existing_entry = existing_workspace_entry(lifecycle, resolved_binding_key);
    if (!existing_entry.has_value()) {
        return options;
    }

    const auto metadata_descriptor =
        existing_workspace_descriptor(document, existing_entry.value(), resolved_binding_key);

    if (options.display_name.empty()) {
        options.display_name = metadata_descriptor.has_value()
            && !metadata_descriptor->display_name.empty()
            ? metadata_descriptor->display_name
            : existing_entry->display_name;
    }
    if (options.primary_path.empty()) {
        options.primary_path = metadata_descriptor.has_value()
            && !metadata_descriptor->primary_path.empty()
            ? metadata_descriptor->primary_path
            : existing_entry->primary_path;
    }
    if (options.recovery_path.empty()) {
        options.recovery_path = metadata_descriptor.has_value()
            && !metadata_descriptor->recovery_path.empty()
            ? metadata_descriptor->recovery_path
            : existing_entry->recovery_path;
    }
    if (options.module.empty()) {
        options.module = metadata_descriptor.has_value()
            && !metadata_descriptor->module.empty()
            ? metadata_descriptor->module
            : existing_entry->module;
    }
    if (options.surface.empty()) {
        options.surface = metadata_descriptor.has_value()
            && !metadata_descriptor->surface.empty()
            ? metadata_descriptor->surface
            : existing_entry->surface;
    }
    if (options.kind.empty()) {
        options.kind = metadata_descriptor.has_value()
            && !metadata_descriptor->kind.empty()
            ? metadata_descriptor->kind
            : existing_entry->kind;
    }
    options.restore_on_launch = metadata_descriptor.has_value()
        ? metadata_descriptor->restore_on_launch
        : existing_entry->restore_on_launch;
    return options;
}

} // namespace

DeviceBackendSessionBridge::DeviceBackendSessionBridge(
    std::shared_ptr<DeviceBackendDocument> document,
    core::LifecycleKernel* lifecycle)
    : document_(std::move(document))
    , lifecycle_(lifecycle) {}

Result<DeviceBackendWorkspaceEntry> DeviceBackendSessionBridge::describe_workspace(
    std::string_view binding_key,
    std::string_view surface) const {
    DeviceBackendWorkspaceBindingOptions options;
    if (!binding_key.empty()) {
        options.binding_key = std::string(binding_key);
    }
    if (!surface.empty()) {
        options.surface = std::string(surface);
    }
    return describe_workspace(std::move(options));
}

Result<DeviceBackendWorkspaceEntry> DeviceBackendSessionBridge::describe_workspace(
    DeviceBackendWorkspaceBindingOptions options) const {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend document is unavailable",
            std::string(kDomain));
    }

    options = canonicalize_workspace_options(*document_, lifecycle_, std::move(options));
    const auto existing_entry = existing_workspace_entry(lifecycle_, options.binding_key);

    auto descriptor = DeviceBackendWorkspaceBridge::describe_document(*document_, options);
    if (!descriptor.ok()) {
        return descriptor.error();
    }

    DeviceBackendWorkspaceEntry workspace;
    workspace.descriptor = std::move(descriptor.value());

    auto metadata_json = DeviceBackendWorkspaceBridge::serialize_descriptor_json(workspace.descriptor);
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }

    workspace.metadata_json = std::move(metadata_json.value());
    if (existing_entry.has_value()) {
        workspace.metadata_corrected = existing_entry->metadata_json != workspace.metadata_json;
        workspace.metadata_migrated =
            existing_entry->metadata_json.empty()
            || workspace.metadata_corrected;
    }

    workspace.session_entry.entry_id = workspace.descriptor.document_id.raw();
    workspace.session_entry.binding_key = workspace.descriptor.binding_key.empty()
        ? options.binding_key
        : workspace.descriptor.binding_key;
    workspace.session_entry.module = workspace.descriptor.module;
    workspace.session_entry.surface = workspace.descriptor.surface;
    workspace.session_entry.kind = workspace.descriptor.kind;
    workspace.session_entry.display_name = workspace.descriptor.display_name;
    workspace.session_entry.primary_path = workspace.descriptor.primary_path;
    workspace.session_entry.recovery_path = workspace.descriptor.recovery_path;
    workspace.session_entry.modified = workspace.descriptor.modified;
    workspace.session_entry.restore_on_launch = workspace.descriptor.restore_on_launch;
    workspace.session_entry.last_touched_at = workspace.descriptor.active_updated_at_ms;
    workspace.session_entry.metadata_json = workspace.metadata_json;

    workspace.governance = make_governance_state(workspace.descriptor);
    return workspace;
}

DeviceBackendWorkspaceEntryView DeviceBackendSessionBridge::describe_workspace_entry(
    std::string_view binding_key,
    std::string_view surface) const {
    DeviceBackendWorkspaceEntryView view;
    auto workspace = describe_workspace(binding_key, surface);
    if (!workspace.ok()) {
        return view;
    }
    return make_workspace_view(workspace.value());
}

Result<void> DeviceBackendSessionBridge::sync_workspace_entry(
    std::string_view binding_key,
    std::string_view surface,
    bool update_session_facts,
    std::string_view fact_prefix) {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend document is unavailable",
            std::string(kDomain));
    }
    if (!lifecycle_) {
        return Status::failed_precondition(
            "Lifecycle kernel is unavailable",
            std::string(kDomain));
    }

    DeviceBackendWorkspaceBindingOptions options;
    if (!binding_key.empty()) {
        options.binding_key = std::string(binding_key);
    }
    if (!surface.empty()) {
        options.surface = std::string(surface);
    }

    auto workspace = describe_workspace(std::move(options));
    if (!workspace.ok()) {
        return workspace.error();
    }

    return sync_workspace_entry(workspace.value(), update_session_facts, fact_prefix);
}

Result<void> DeviceBackendSessionBridge::sync_workspace_entry(
    const DeviceBackendWorkspaceEntry& workspace,
    bool update_session_facts,
    std::string_view fact_prefix) {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend document is unavailable",
            std::string(kDomain));
    }
    if (!lifecycle_) {
        return Status::failed_precondition(
            "Lifecycle kernel is unavailable",
            std::string(kDomain));
    }

    HOLA_TRY(validate_workspace_entry(workspace));
    HOLA_TRY(lifecycle_->upsert_workspace_entry(workspace.session_entry));
    if (update_session_facts) {
        HOLA_TRY(sync_session_facts(workspace, fact_prefix));
    }
    return {};
}

Result<void> DeviceBackendSessionBridge::sync_session_facts(
    std::string_view fact_prefix,
    std::string_view binding_key,
    std::string_view surface) const {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend document is unavailable",
            std::string(kDomain));
    }
    if (!lifecycle_) {
        return Status::failed_precondition(
            "Lifecycle kernel is unavailable",
            std::string(kDomain));
    }
    if (fact_prefix.empty()) {
        return Status::invalid_argument(
            "fact prefix is empty",
            std::string(kDomain));
    }

    DeviceBackendWorkspaceBindingOptions options;
    if (!binding_key.empty()) {
        options.binding_key = std::string(binding_key);
    }
    if (!surface.empty()) {
        options.surface = std::string(surface);
    }

    auto workspace = describe_workspace(std::move(options));
    if (!workspace.ok()) {
        return workspace.error();
    }

    return sync_session_facts(workspace.value(), fact_prefix);
}

Result<void> DeviceBackendSessionBridge::sync_session_facts(
    const DeviceBackendWorkspaceEntry& workspace,
    std::string_view fact_prefix) const {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend document is unavailable",
            std::string(kDomain));
    }
    if (!lifecycle_) {
        return Status::failed_precondition(
            "Lifecycle kernel is unavailable",
            std::string(kDomain));
    }
    if (fact_prefix.empty()) {
        return Status::invalid_argument(
            "fact prefix is empty",
            std::string(kDomain));
    }

    HOLA_TRY(validate_workspace_entry(workspace));

    const std::string prefix(fact_prefix);
    const auto& descriptor = workspace.descriptor;
    const auto& governance = workspace.governance;
    auto serialize_task = [&](const std::optional<DeviceBackendBackgroundTask>& task) {
        if (!task.has_value()) {
            return std::string{};
        }
        JsonWriter writer;
        write_background_task_summary(writer, *task);
        return writer.to_string();
    };

    auto set_fact = [&](std::string_view suffix, std::string value) {
        lifecycle_->set_session_fact(prefix + "." + std::string(suffix), value);
    };

    set_fact("document_id", descriptor.document_id.to_string());
    set_fact("workspace_id", descriptor.workspace_id.to_string());
    set_fact("binding_key", workspace.session_entry.binding_key);
    set_fact("surface", workspace.session_entry.surface);
    set_fact("kind", workspace.session_entry.kind);
    set_fact("display_name", workspace.session_entry.display_name);
    set_fact("primary_path", workspace.session_entry.primary_path);
    set_fact("recovery_path", workspace.session_entry.recovery_path);
    set_fact("profile_count", std::to_string(descriptor.profile_count));
    set_fact("draft_count", std::to_string(descriptor.draft_count));
    set_fact("pending_task_count", std::to_string(descriptor.pending_task_count));
    set_fact("running_task_count", std::to_string(descriptor.running_task_count));
    set_fact("completed_task_count", std::to_string(descriptor.completed_task_count));
    set_fact("failed_task_count", std::to_string(descriptor.failed_task_count));
    set_fact("cancelled_task_count", std::to_string(descriptor.cancelled_task_count));
    set_fact(
        "background_tasks_idle",
        descriptor.background_tasks_idle ? "true" : "false");
    set_fact("bridge_count", std::to_string(descriptor.bridge_count));
    set_fact("version_count", std::to_string(descriptor.version_count));
    set_fact("audit_count", std::to_string(descriptor.audit_count));
    set_fact("recovery_point_count", std::to_string(descriptor.recovery_point_count));
    set_fact("batch_count", std::to_string(descriptor.batch_count));
    set_fact("latest_batch_id", descriptor.latest_batch_id.to_string());
    set_fact("latest_batch_name", descriptor.latest_batch_name);
    set_fact("latest_batch_state", descriptor.latest_batch_state);
    set_fact(
        "latest_batch_task_id",
        descriptor.latest_batch_task_id.has_value()
            ? descriptor.latest_batch_task_id->to_string()
            : std::string{});
    set_fact(
        "latest_batch_task_name",
        descriptor.latest_batch_task.has_value()
            ? descriptor.latest_batch_task->name
            : std::string{});
    set_fact(
        "latest_batch_task_state",
        descriptor.latest_batch_task.has_value()
            ? std::string(device_backend_task_state_name(descriptor.latest_batch_task->state))
            : std::string{});
    set_fact("latest_batch_task_json", serialize_task(descriptor.latest_batch_task));
    set_fact(
        "latest_diagnostics_task_id",
        descriptor.latest_diagnostics_task_id.has_value()
            ? descriptor.latest_diagnostics_task_id->to_string()
            : std::string{});
    set_fact(
        "latest_diagnostics_task_name",
        descriptor.latest_diagnostics_task.has_value()
            ? descriptor.latest_diagnostics_task->name
            : descriptor.latest_diagnostics_task_name);
    set_fact(
        "latest_diagnostics_task_state",
        descriptor.latest_diagnostics_task.has_value()
            ? std::string(device_backend_task_state_name(descriptor.latest_diagnostics_task->state))
            : descriptor.latest_diagnostics_task_state);
    set_fact(
        "latest_diagnostics_task_json",
        serialize_task(descriptor.latest_diagnostics_task));
    set_fact(
        "latest_recovery_task_id",
        descriptor.latest_recovery_task_id.has_value()
            ? descriptor.latest_recovery_task_id->to_string()
            : std::string{});
    set_fact(
        "latest_recovery_task_name",
        descriptor.latest_recovery_task.has_value()
            ? descriptor.latest_recovery_task->name
            : descriptor.latest_recovery_task_name);
    set_fact(
        "latest_recovery_task_state",
        descriptor.latest_recovery_task.has_value()
            ? std::string(device_backend_task_state_name(descriptor.latest_recovery_task->state))
            : descriptor.latest_recovery_task_state);
    set_fact("latest_recovery_task_json", serialize_task(descriptor.latest_recovery_task));
    set_fact(
        "latest_task_id",
        descriptor.latest_task_id.has_value()
            ? descriptor.latest_task_id->to_string()
            : std::string{});
    set_fact(
        "latest_task_name",
        descriptor.latest_task.has_value()
            ? descriptor.latest_task->name
            : descriptor.latest_task_name);
    set_fact(
        "latest_task_state",
        descriptor.latest_task.has_value()
            ? std::string(device_backend_task_state_name(descriptor.latest_task->state))
            : descriptor.latest_task_state);
    set_fact("latest_task_json", serialize_task(descriptor.latest_task));
    set_fact("workspace_modified", workspace.session_entry.modified ? "true" : "false");
    set_fact(
        "restore_on_launch",
        workspace.session_entry.restore_on_launch ? "true" : "false");
    set_fact(
        "has_active_selection",
        governance.has_active_selection ? "true" : "false");
    set_fact(
        "active_selection_validated",
        governance.active_selection_validated ? "true" : "false");
    set_fact("active_selection_id", governance.active_selection_id.to_string());
    set_fact(
        "active_selection_degraded",
        governance.active_selection_degraded ? "true" : "false");
    set_fact(
        "active_selection_revision",
        std::to_string(governance.active_selection_revision));
    set_fact(
        "active_selection_timestamp",
        std::to_string(governance.active_selection_timestamp));
    set_fact("active_selection_rationale", governance.active_selection_rationale);
    set_fact("active_profile_id", governance.active_profile_id.to_string());
    set_fact("project_ids", join_stable_ids(descriptor.project_ids));
    set_fact("timeline_ids", join_stable_ids(descriptor.timeline_ids));
    set_fact("history_ids", join_stable_ids(descriptor.history_ids));
    set_fact("delivery_ids", join_stable_ids(descriptor.delivery_ids));
    set_fact("active_backend", governance.active_backend);
    set_fact("active_device_name", governance.active_device_name);
    set_fact(
        "governance_health",
        std::string(device_backend_governance_health_name(governance.governance_health)));
    set_fact("module_state", module_state_name(governance.module_state));
    set_fact("summary", governance.summary);
    set_fact("lifecycle_bound", governance.lifecycle_bound ? "true" : "false");
    set_fact(
        "diagnostics_available",
        governance.diagnostics_available ? "true" : "false");
    set_fact(
        "diagnostics_healthy",
        governance.diagnostics_healthy ? "true" : "false");
    set_fact(
        "recovery_points_available",
        governance.recovery_points_available ? "true" : "false");
    set_fact("batch_ready", governance.batch_ready ? "true" : "false");
    set_fact("warning_count", std::to_string(governance.warning_count));
    set_fact("blocker_count", std::to_string(governance.blocker_count));
    set_fact(
        "metadata_corrected",
        workspace.metadata_corrected ? "true" : "false");
    set_fact(
        "metadata_migrated",
        workspace.metadata_migrated ? "true" : "false");
    return {};
}

Result<void> DeviceBackendSessionBridge::remove_workspace_entry(std::string_view binding_key) {
    if (!document_) {
        return Status::failed_precondition(
            "Device backend document is unavailable",
            std::string(kDomain));
    }
    if (!lifecycle_) {
        return Status::failed_precondition(
            "Lifecycle kernel is unavailable",
            std::string(kDomain));
    }

    const std::string resolved_key = binding_key.empty()
        ? default_binding_key(*document_)
        : std::string(binding_key);
    return lifecycle_->remove_workspace_entry(resolved_key);
}

Result<void> DeviceBackendSessionBridge::validate_workspace_entry(
    const DeviceBackendWorkspaceEntry& workspace) const {
    if (workspace.session_entry.entry_id.is_nil()) {
        return Status::failed_precondition(
            "Device backend workspace entry id is nil",
            std::string(kDomain));
    }
    if (workspace.session_entry.binding_key.empty()) {
        return Status::failed_precondition(
            "Device backend workspace binding key is empty",
            std::string(kDomain));
    }
    if (workspace.session_entry.entry_id != workspace.descriptor.document_id.raw()) {
        return Status::failed_precondition(
            "Device backend workspace entry id does not match descriptor document id",
            std::string(kDomain));
    }
    if (workspace.session_entry.binding_key != workspace.descriptor.binding_key
        || workspace.session_entry.module != workspace.descriptor.module
        || workspace.session_entry.surface != workspace.descriptor.surface
        || workspace.session_entry.kind != workspace.descriptor.kind
        || workspace.session_entry.display_name != workspace.descriptor.display_name
        || workspace.session_entry.primary_path != workspace.descriptor.primary_path
        || workspace.session_entry.recovery_path != workspace.descriptor.recovery_path
        || workspace.session_entry.modified != workspace.descriptor.modified
        || workspace.session_entry.restore_on_launch != workspace.descriptor.restore_on_launch) {
        return Status::failed_precondition(
            "Device backend workspace entry and descriptor are out of sync",
            std::string(kDomain));
    }
    if (workspace.metadata_json.empty()) {
        return Status::failed_precondition(
            "Device backend workspace metadata is empty",
            std::string(kDomain));
    }

    auto metadata_json = DeviceBackendWorkspaceBridge::serialize_descriptor_json(workspace.descriptor);
    if (!metadata_json.ok()) {
        return metadata_json.error();
    }
    if (metadata_json.value() != workspace.metadata_json) {
        return Status::failed_precondition(
            "Device backend workspace metadata is stale",
            std::string(kDomain));
    }
    return {};
}

} // namespace hola::render
