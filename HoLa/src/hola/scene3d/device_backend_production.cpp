#include "hola/scene3d/device_backend_production.h"

#include "hola/core/json_writer.h"
#include "hola/core/type_meta.h"
#include "hola/render/device_backend_workspace.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <limits>
#include <mutex>
#include <string_view>
#include <utility>

namespace hola::scene3d {

namespace {

constexpr std::string_view kDomain = "scene3d.device_backend.production";
const SemanticVersion kScene3DDeviceBackendProductionTypeVersion{1, 0, 0};

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name), kScene3DDeviceBackendProductionTypeVersion));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Runtime metadata registration is best-effort for Scene3D device-backend contracts.
    }
}

void write_workflow_report_view(JsonWriter& writer, const DeviceBackendWorkflowReportView& view);
void write_background_task_summary(
    JsonWriter& writer,
    const render::DeviceBackendBackgroundTask& task);

Status first_error(Status current, const Status& candidate) {
    if (!current.ok()) {
        return current;
    }
    return candidate;
}

std::string bool_text(bool value) {
    return value ? "true" : "false";
}

std::string default_fact_prefix(const DeviceBackendProductionOptions& options) {
    return options.fact_prefix.empty()
        ? std::string("scene3d.device_backend")
        : options.fact_prefix;
}

std::string read_session_fact(const core::LifecycleKernel* lifecycle_kernel,
                              std::string_view prefix,
                              std::string_view suffix) {
    if (lifecycle_kernel == nullptr || prefix.empty() || suffix.empty()) {
        return {};
    }
    return lifecycle_kernel->session_fact(
        std::string(prefix) + "." + std::string(suffix));
}

bool parse_bool_text(std::string_view text, bool fallback = false) {
    if (text == "true" || text == "1") {
        return true;
    }
    if (text == "false" || text == "0") {
        return false;
    }
    return fallback;
}

template <typename Integer>
Integer parse_integer_text(std::string_view text, Integer fallback = 0) {
    if (text.empty()) {
        return fallback;
    }

    Integer value = fallback;
    const char* begin = text.data();
    const char* end = begin + text.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end) {
        return fallback;
    }
    return value;
}

template <typename Enum>
Enum parse_enum_text(std::string_view text, Enum fallback) {
    return static_cast<Enum>(
        parse_integer_text<i64>(text, static_cast<i64>(fallback)));
}

template <typename Id>
Id parse_id_text(std::string_view text) {
    if (text.empty()) {
        return {};
    }
    auto parsed = Id::parse(text);
    return parsed.ok() ? parsed.value() : Id{};
}

StatusCode parse_status_code_name_text(std::string_view name) {
    if (name == "ok") {
        return StatusCode::Ok;
    }
    if (name == "cancelled") {
        return StatusCode::Cancelled;
    }
    if (name == "invalid_argument") {
        return StatusCode::InvalidArgument;
    }
    if (name == "not_found") {
        return StatusCode::NotFound;
    }
    if (name == "already_exists") {
        return StatusCode::AlreadyExists;
    }
    if (name == "failed_precondition") {
        return StatusCode::FailedPrecondition;
    }
    if (name == "resource_exhausted") {
        return StatusCode::ResourceExhausted;
    }
    if (name == "unsupported") {
        return StatusCode::Unsupported;
    }
    if (name == "parse_error") {
        return StatusCode::ParseError;
    }
    if (name == "serialization_error") {
        return StatusCode::SerializationError;
    }
    if (name == "io_error") {
        return StatusCode::IoError;
    }
    if (name == "timeout") {
        return StatusCode::Timeout;
    }
    if (name == "unimplemented") {
        return StatusCode::Unimplemented;
    }
    if (name == "internal") {
        return StatusCode::Internal;
    }
    if (name == "deadline_exceeded") {
        return StatusCode::DeadlineExceeded;
    }
    if (name == "data_loss") {
        return StatusCode::DataLoss;
    }
    if (name == "permission_denied") {
        return StatusCode::PermissionDenied;
    }
    return StatusCode::FailedPrecondition;
}

Status restore_status_from_facts(const core::LifecycleKernel* lifecycle_kernel,
                                 std::string_view prefix,
                                 std::string_view stem) {
    const std::string ok_text =
        read_session_fact(lifecycle_kernel, prefix, std::string(stem) + "_ok");
    const std::string code_name =
        read_session_fact(lifecycle_kernel, prefix, std::string(stem) + "_code_name");
    const std::string domain =
        read_session_fact(lifecycle_kernel, prefix, std::string(stem) + "_domain");
    const std::string message =
        read_session_fact(lifecycle_kernel, prefix, std::string(stem) + "_message");

    if (ok_text.empty() && code_name.empty() && domain.empty() && message.empty()) {
        return {};
    }
    if (parse_bool_text(ok_text, false)) {
        return {};
    }

    return Status(
        parse_status_code_name_text(code_name),
        message.empty() ? std::string(stem) + " failed" : message,
        domain);
}

render::DeviceBackendTaskState parse_task_state_name_text(std::string_view text) {
    if (text == "running") {
        return render::DeviceBackendTaskState::Running;
    }
    if (text == "completed") {
        return render::DeviceBackendTaskState::Completed;
    }
    if (text == "failed") {
        return render::DeviceBackendTaskState::Failed;
    }
    if (text == "cancelled") {
        return render::DeviceBackendTaskState::Cancelled;
    }
    return render::DeviceBackendTaskState::Pending;
}

std::optional<render::DeviceBackendBackgroundTask> restore_task_from_facts(
    const core::LifecycleKernel* lifecycle_kernel,
    std::string_view prefix,
    std::string_view id_suffix,
    std::string_view name_suffix,
    std::string_view state_suffix,
    render::DeviceBackendTaskKind kind,
    const StableId& profile_id,
    std::string_view actor,
    std::string_view summary,
    std::optional<StableId> batch_id = std::nullopt) {
    const auto id =
        parse_id_text<render::DeviceBackendTaskId>(
            read_session_fact(lifecycle_kernel, prefix, id_suffix));
    const std::string name = read_session_fact(lifecycle_kernel, prefix, name_suffix);
    const std::string state_text = read_session_fact(lifecycle_kernel, prefix, state_suffix);
    if (id.is_nil() && name.empty() && state_text.empty()) {
        return std::nullopt;
    }

    render::DeviceBackendBackgroundTask task;
    task.id = id;
    task.profile_id = profile_id;
    task.kind = kind;
    task.name = name;
    task.state = parse_task_state_name_text(state_text);
    task.actor = std::string(actor);
    task.summary = std::string(summary);
    task.batch_id = batch_id;
    task.deep_probe = kind != render::DeviceBackendTaskKind::Batch;
    return task;
}

std::optional<DeviceBackendWorkflowCommitReport> restore_workflow_commit_report_from_facts(
    const core::LifecycleKernel* lifecycle_kernel,
    std::string_view prefix,
    const DeviceBackendProductionOptions& options) {
    if (lifecycle_kernel == nullptr || prefix.empty()) {
        return std::nullopt;
    }
    if (!parse_bool_text(
            read_session_fact(lifecycle_kernel, prefix, "last_workflow_available"),
            false)) {
        return std::nullopt;
    }

    DeviceBackendWorkflowCommitReport report;
    report.workflow_id =
        parse_id_text<StableId>(read_session_fact(lifecycle_kernel, prefix, "last_workflow_id"));
    report.profile_id =
        parse_id_text<StableId>(
            read_session_fact(lifecycle_kernel, prefix, "last_workflow_profile_id"));
    report.workflow_key = read_session_fact(lifecycle_kernel, prefix, "last_workflow_key");
    report.actor = read_session_fact(lifecycle_kernel, prefix, "last_workflow_actor");
    if (report.actor.empty()) {
        report.actor = "system";
    }
    report.kind = parse_enum_text<DeviceBackendWorkflowKind>(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_kind"),
        DeviceBackendWorkflowKind::StageBinding);
    report.started_at_ms = parse_integer_text<i64>(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_started_at_ms"));
    report.finished_at_ms = parse_integer_text<i64>(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_finished_at_ms"));
    report.summary = read_session_fact(lifecycle_kernel, prefix, "last_workflow_summary");
    if (report.summary.empty()) {
        report.summary = report.workflow_key;
    }
    report.fact_prefix =
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_fact_prefix");
    if (report.fact_prefix.empty()) {
        report.fact_prefix = std::string(prefix);
    }
    report.workspace.binding_key = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_workspace_binding_key");
    report.workspace.surface = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_workspace_surface");
    report.workspace.kind = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_workspace_kind");
    report.workspace.primary_path = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_workspace_primary_path");
    report.workspace.recovery_path = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_workspace_recovery_path");
    report.workspace.display_name = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_workspace_display_name");
    report.processed_background_tasks = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_processed_background_tasks"));
    report.rollback_attempted = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_rollback_attempted"));
    report.rolled_back_on_failure = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_rolled_back_on_failure"));
    report.status = restore_status_from_facts(
        lifecycle_kernel,
        prefix,
        "last_workflow_status");
    report.rollback_status = restore_status_from_facts(
        lifecycle_kernel,
        prefix,
        "last_workflow_rollback_status");
    report.sync_workspace_entry_enabled = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_sync_workspace_entry_enabled"),
        options.auto_sync_workspace_entry);
    report.sync_session_facts_enabled = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_sync_session_facts_enabled"),
        options.auto_sync_session_facts);
    report.publish_module_record_enabled = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_publish_module_record_enabled"),
        options.auto_publish_module_record);
    report.synced_workspace_entry = parse_bool_text(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_synced_workspace_entry"),
        options.auto_sync_workspace_entry);
    report.synced_session_facts = parse_bool_text(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_synced_session_facts"),
        true);
    report.published_module_record = parse_bool_text(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_published_module_record"),
        options.auto_publish_module_record);

    report.batch_id =
        parse_id_text<StableId>(
            read_session_fact(lifecycle_kernel, prefix, "last_workflow_batch_id"));
    if (const auto task_id =
            parse_id_text<render::DeviceBackendTaskId>(
                read_session_fact(
                    lifecycle_kernel,
                    prefix,
                    "last_workflow_batch_task_id"));
        !task_id.is_nil()) {
        report.batch_task_id = task_id;
    }
    if (auto task = restore_task_from_facts(
            lifecycle_kernel,
            prefix,
            "last_workflow_batch_task_id",
            "last_workflow_batch_task_name",
            "last_workflow_batch_task_state",
            render::DeviceBackendTaskKind::Batch,
            report.profile_id,
            report.actor,
            report.summary,
            report.batch_id.is_nil()
                ? std::optional<StableId>{}
                : std::optional<StableId>{report.batch_id});
        task.has_value()) {
        report.batch_task = *task;
        if (!report.batch_task_id.has_value() && !task->id.is_nil()) {
            report.batch_task_id = task->id;
        }
    }

    if (const auto task_id =
            parse_id_text<render::DeviceBackendTaskId>(
                read_session_fact(
                    lifecycle_kernel,
                    prefix,
                    "last_workflow_diagnostics_task_id"));
        !task_id.is_nil()) {
        report.diagnostics_task_id = task_id;
    }
    if (auto task = restore_task_from_facts(
            lifecycle_kernel,
            prefix,
            "last_workflow_diagnostics_task_id",
            "last_workflow_diagnostics_task_name",
            "last_workflow_diagnostics_task_state",
            render::DeviceBackendTaskKind::Diagnostics,
            report.profile_id,
            report.actor,
            report.summary);
        task.has_value()) {
        report.diagnostics_task = *task;
        if (!report.diagnostics_task_id.has_value() && !task->id.is_nil()) {
            report.diagnostics_task_id = task->id;
        }
    }

    if (const auto task_id =
            parse_id_text<render::DeviceBackendTaskId>(
                read_session_fact(
                    lifecycle_kernel,
                    prefix,
                    "last_workflow_recovery_task_id"));
        !task_id.is_nil()) {
        report.recovery_task_id = task_id;
    }
    if (auto task = restore_task_from_facts(
            lifecycle_kernel,
            prefix,
            "last_workflow_recovery_task_id",
            "last_workflow_recovery_task_name",
            "last_workflow_recovery_task_state",
            render::DeviceBackendTaskKind::Recovery,
            report.profile_id,
            report.actor,
            report.summary);
        task.has_value()) {
        report.recovery_task = *task;
        if (!report.recovery_task_id.has_value() && !task->id.is_nil()) {
            report.recovery_task_id = task->id;
        }
    }

    if (report.workflow_id.is_nil()
        && report.workflow_key.empty()
        && report.profile_id.is_nil()
        && report.batch_id.is_nil()) {
        return std::nullopt;
    }

    return report;
}

void overlay_workflow_view_from_facts(const core::LifecycleKernel* lifecycle_kernel,
                                      std::string_view prefix,
                                      DeviceBackendWorkflowReportView& view) {
    if (lifecycle_kernel == nullptr || prefix.empty()) {
        return;
    }

    const std::string summary = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_summary");
    const std::string snapshot_summary = read_session_fact(
        lifecycle_kernel,
        prefix,
        "last_workflow_snapshot_summary");
    if (!summary.empty()) {
        view.summary = summary;
    }
    if (!snapshot_summary.empty()) {
        view.snapshot_summary = snapshot_summary;
    }

    view.module_state = parse_enum_text<core::ModuleAssemblyState>(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_module_state"),
        view.module_state);
    view.background_task_count = static_cast<i32>(parse_integer_text<i64>(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_background_task_count"),
        view.background_task_count));
    view.resolved_background_task_count = static_cast<i32>(parse_integer_text<i64>(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_resolved_background_task_count"),
        view.resolved_background_task_count));
    view.active_background_task_count = static_cast<i32>(parse_integer_text<i64>(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_active_background_task_count"),
        view.active_background_task_count));
    view.completed_background_task_count = static_cast<i32>(parse_integer_text<i64>(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_completed_background_task_count"),
        view.completed_background_task_count));
    view.failed_background_task_count = static_cast<i32>(parse_integer_text<i64>(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_failed_background_task_count"),
        view.failed_background_task_count));
    view.cancelled_background_task_count = static_cast<i32>(parse_integer_text<i64>(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_cancelled_background_task_count"),
        view.cancelled_background_task_count));
    view.background_tasks_resolved = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_background_tasks_resolved"),
        view.background_tasks_resolved);
    view.has_background_activity = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_has_background_activity"),
        view.has_background_activity);
    view.has_failed_background_activity = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_has_failed_background_activity"),
        view.has_failed_background_activity);
    view.background_activity_completed = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_background_activity_completed"),
        view.background_activity_completed);
    view.sync_workspace_entry_enabled = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_sync_workspace_entry_enabled"),
        view.sync_workspace_entry_enabled);
    view.sync_session_facts_enabled = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_sync_session_facts_enabled"),
        view.sync_session_facts_enabled);
    view.publish_module_record_enabled = parse_bool_text(
        read_session_fact(
            lifecycle_kernel,
            prefix,
            "last_workflow_publish_module_record_enabled"),
        view.publish_module_record_enabled);
    view.synced_workspace_entry = parse_bool_text(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_synced_workspace_entry"),
        view.synced_workspace_entry);
    view.synced_session_facts = parse_bool_text(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_synced_session_facts"),
        view.synced_session_facts);
    view.published_module_record = parse_bool_text(
        read_session_fact(lifecycle_kernel, prefix, "last_workflow_published_module_record"),
        view.published_module_record);
    view.status = restore_status_from_facts(
        lifecycle_kernel,
        prefix,
        "last_workflow_status");
    view.rollback_status = restore_status_from_facts(
        lifecycle_kernel,
        prefix,
        "last_workflow_rollback_status");

    if (auto task = restore_task_from_facts(
            lifecycle_kernel,
            prefix,
            "last_workflow_latest_background_task_id",
            "last_workflow_latest_background_task_name",
            "last_workflow_latest_background_task_state",
            render::DeviceBackendTaskKind::Diagnostics,
            view.profile_id,
            view.actor,
            view.summary);
        task.has_value()) {
        view.latest_background_task = *task;
        if (!task->id.is_nil()) {
            view.latest_background_task_id = task->id;
        }
        if (!task->name.empty()) {
            view.latest_background_task_name = task->name;
        }
        view.latest_background_task_state =
            render::device_backend_task_state_name(task->state);
    }
}

void sync_report_profile_identity(
    DeviceBackendWorkflowCommitReport& report,
    const DeviceBackendProductionState& state) {
    if (!state.profile_id.is_nil()) {
        report.profile_id = state.profile_id;
    }
}

bool has_persistable_workspace_target(
    const render::DeviceBackendWorkspaceBindingOptions& options) {
    return (!options.primary_path.empty() && options.write_primary_copy)
        || (!options.recovery_path.empty() && options.write_recovery_copy);
}

bool background_task_completed(
    const std::optional<render::DeviceBackendBackgroundTask>& task) {
    return task.has_value()
        && task->state == render::DeviceBackendTaskState::Completed;
}

bool background_task_active(const std::optional<render::DeviceBackendBackgroundTask>& task) {
    return task.has_value()
        && (task->state == render::DeviceBackendTaskState::Pending
            || task->state == render::DeviceBackendTaskState::Running);
}

bool background_task_failed(const std::optional<render::DeviceBackendBackgroundTask>& task) {
    return task.has_value()
        && task->state == render::DeviceBackendTaskState::Failed;
}

bool background_task_cancelled(const std::optional<render::DeviceBackendBackgroundTask>& task) {
    return task.has_value()
        && task->state == render::DeviceBackendTaskState::Cancelled;
}

bool background_task_resolved(const std::optional<render::DeviceBackendBackgroundTask>& task) {
    return background_task_completed(task)
        || background_task_failed(task)
        || background_task_cancelled(task);
}

i64 background_task_recency(const render::DeviceBackendBackgroundTask& task) {
    return std::max({task.created_at_ms, task.started_at_ms, task.finished_at_ms});
}

StableId first_non_nil_id(const StableId& primary,
                          const StableId& secondary,
                          const std::vector<StableId>& fallbacks) {
    if (!primary.is_nil()) {
        return primary;
    }
    if (!secondary.is_nil()) {
        return secondary;
    }
    return fallbacks.empty() ? StableId{} : fallbacks.front();
}

std::string join_stable_ids(const std::vector<StableId>& ids) {
    std::string joined;
    for (const auto& id : ids) {
        if (id.is_nil()) {
            continue;
        }
        if (!joined.empty()) {
            joined += ",";
        }
        joined += id.to_string();
    }
    return joined;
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

const char* gpu_backend_name(GpuBackend backend) {
    switch (backend) {
        case GpuBackend::None: return "CPU";
        case GpuBackend::Vulkan: return "Vulkan";
        case GpuBackend::D3D12: return "D3D12";
        case GpuBackend::Metal: return "Metal";
    }
    return "Unknown";
}

core::ModuleAssemblyState module_state_from_workspace_descriptor(
    const render::DeviceBackendWorkspaceDescriptor& descriptor) {
    if (descriptor.pending_task_count > 0 || descriptor.running_task_count > 0) {
        return core::ModuleAssemblyState::Starting;
    }
    if (descriptor.governance_health == render::DeviceBackendGovernanceHealth::Blocked
        || descriptor.failed_task_count > 0) {
        return core::ModuleAssemblyState::Failed;
    }
    if (descriptor.governance_health == render::DeviceBackendGovernanceHealth::AttentionNeeded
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

std::string make_workspace_summary(
    const render::DeviceBackendWorkspaceDescriptor& descriptor,
    core::ModuleAssemblyState module_state) {
    const std::string display_name = descriptor.display_name.empty()
        ? std::string("Scene3D Device Backend")
        : descriptor.display_name;

    std::string summary =
        display_name + " [" + std::string(module_state_name(module_state)) + "]";
    summary += " profiles=" + std::to_string(descriptor.profile_count);
    summary += " health="
        + std::string(render::device_backend_governance_health_name(descriptor.governance_health));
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

DeviceBackendBindingContext binding_context_from_report(
    const DeviceBackendWorkflowCommitReport& report) {
    DeviceBackendBindingContext context = report.workspace;
    if (!report.snapshot.workspace.has_value()) {
        return context;
    }

    const auto& workspace = *report.snapshot.workspace;
    if (context.binding_key.empty()) {
        context.binding_key = workspace.binding_key;
    }
    if (context.surface.empty()) {
        context.surface = workspace.surface;
    }
    if (context.kind.empty()) {
        context.kind = workspace.kind;
    }
    if (context.primary_path.empty()) {
        context.primary_path = workspace.primary_path;
    }
    if (context.recovery_path.empty()) {
        context.recovery_path = workspace.recovery_path;
    }
    if (context.display_name.empty()) {
        context.display_name = workspace.display_name;
    }
    if (!context.modified.has_value()) {
        context.modified = workspace.modified;
    }
    if (!context.restore_on_launch.has_value()) {
        context.restore_on_launch = workspace.restore_on_launch;
    }
    return context;
}

bool resolve_refresh_toggle(std::optional<bool> requested, bool fallback) {
    return requested.has_value() ? *requested : fallback;
}

DeviceBackendWorkflowRefreshOptions make_quiet_workflow_refresh_options(
    DeviceBackendWorkflowRefreshOptions options = {}) {
    options.process_background_tasks = false;
    options.sync_workspace_entry = false;
    options.sync_session_facts = false;
    options.publish_module_record = false;
    return options;
}

StableId resolve_profile_id(const render::DeviceBackendDocument& document, const StableId& requested) {
    if (!requested.is_nil()) {
        return requested;
    }

    const auto snapshot = document.snapshot();
    if (snapshot.workspace.active_selection.has_value()) {
        return snapshot.workspace.active_selection->profile_id;
    }

    const auto profiles = document.profiles();
    if (profiles.size() == 1) {
        return profiles.front().profile_id;
    }
    return {};
}

render::DeviceBackendGovernanceHealth resolve_health(
    const DeviceBackendProductionState& state) {
    if (state.governance.has_value()) {
        return state.governance->health;
    }
    if (state.workspace.has_value()) {
        return state.workspace->governance_health;
    }
    if (state.production.has_value()) {
        return state.production->governance_health;
    }
    return render::DeviceBackendGovernanceHealth::Unknown;
}

void append_unique_profile_id(std::vector<StableId>& profile_ids, const StableId& profile_id) {
    if (profile_id.is_nil()) {
        return;
    }
    const auto it = std::find(profile_ids.begin(), profile_ids.end(), profile_id);
    if (it == profile_ids.end()) {
        profile_ids.push_back(profile_id);
    }
}

std::vector<StableId> resolve_batch_profile_ids(
    const DeviceBackendWorkflowSession& session,
    const StableId& profile_id) {
    std::vector<StableId> resolved = session.batch_profile_ids;
    if (session.include_bound_profile_in_batch || resolved.empty()) {
        append_unique_profile_id(resolved, profile_id);
    }
    resolved.erase(
        std::remove_if(
            resolved.begin(),
            resolved.end(),
            [](const StableId& id) { return id.is_nil(); }),
        resolved.end());
    return resolved;
}

std::string resolve_batch_name(const DeviceBackendWorkflowSession& session) {
    if (!session.batch_name.empty()) {
        return session.batch_name;
    }
    if (!session.summary.empty()) {
        return session.summary;
    }
    if (!session.binding.name.empty()) {
        return session.binding.name;
    }
    if (!session.workflow_key.empty()) {
        return session.workflow_key;
    }
    return "scene3d-batch";
}

void write_string_array(JsonWriter& writer,
                        std::string_view key,
                        const std::vector<std::string>& values) {
    writer.key(key);
    writer.begin_array();
    for (const auto& value : values) {
        writer.value_string(value);
    }
    writer.end_array();
}

void write_stable_id_array(JsonWriter& writer,
                           std::string_view key,
                           const std::vector<StableId>& ids) {
    writer.key(key);
    writer.begin_array();
    for (const auto& id : ids) {
        writer.value_string(id.to_string());
    }
    writer.end_array();
}

void write_status_object(JsonWriter& writer, const Status& status) {
    writer.begin_object();
    writer.write("ok", status.ok());
    writer.write("code", static_cast<i64>(status.code()));
    writer.write("code_name", std::string(status_code_name(status.code())));
    writer.write("domain", status.domain());
    writer.write("message", status.message());
    writer.end_object();
}

void write_status(JsonWriter& writer, std::string_view key, const Status& status) {
    writer.key(key);
    write_status_object(writer, status);
}

void write_lifecycle_anchor(JsonWriter& writer,
                            std::string_view key,
                            const node::LifecycleAnchor& anchor) {
    writer.key(key);
    writer.begin_object();
    writer.write("kind", static_cast<i64>(anchor.kind));
    writer.write("kind_name", std::string(node::object_kind_name(anchor.kind)));
    writer.write("object_id", anchor.object_id.to_string());
    writer.write("interface_name", anchor.interface_name);
    writer.write("external_locator", anchor.external_locator);
    auto validation = anchor.validate();
    write_status(writer, "validation", validation.ok() ? Status{} : validation.error());
    writer.end_object();
}

void write_lifecycle_route(JsonWriter& writer,
                           std::string_view key,
                           const node::ObjectLifecycleRoute& route) {
    writer.key(key);
    writer.begin_object();
    writer.write("is_bound", route.is_bound());
    writer.write("has_project_binding", route.has_project_binding());
    writer.write("has_timeline_binding", route.has_timeline_binding());
    writer.write("has_history_binding", route.has_history_binding());
    writer.write("has_delivery_binding", route.has_delivery_binding());
    auto validation = route.validate();
    write_status(writer, "validation", validation.ok() ? Status{} : validation.error());
    write_lifecycle_anchor(writer, "project", route.project);
    write_lifecycle_anchor(writer, "timeline", route.timeline);
    write_lifecycle_anchor(writer, "history", route.history);
    write_lifecycle_anchor(writer, "delivery", route.delivery);
    writer.end_object();
}

void write_object_ref(JsonWriter& writer, std::string_view key, const node::ObjectRef& ref) {
    writer.key(key);
    writer.begin_object();
    writer.write("kind", static_cast<i64>(ref.kind));
    writer.write("kind_name", std::string(node::object_kind_name(ref.kind)));
    writer.write("object_id", ref.object_id.to_string());
    writer.write("version_id", ref.version_id.to_string());
    writer.write("type_name", ref.type_name);
    writer.write("interface_name", ref.interface_name);
    writer.write("external_locator", ref.external_locator);
    auto validation = ref.validate();
    write_status(writer, "validation", validation.ok() ? Status{} : validation.error());
    writer.end_object();
}

void write_rational(JsonWriter& writer, std::string_view key, const Rational& value) {
    writer.key(key);
    writer.begin_object();
    writer.write("num", value.num());
    writer.write("den", value.den());
    writer.end_object();
}

void write_render_settings(JsonWriter& writer,
                           std::string_view key,
                           const RenderSettings& settings) {
    writer.key(key);
    writer.begin_object();
    writer.write("width", static_cast<i64>(settings.width));
    writer.write("height", static_cast<i64>(settings.height));
    writer.write("wireframe", settings.wireframe);
    writer.write("backface_cull", settings.backface_cull);
    writer.write("enable_particles", settings.enable_particles);
    writer.write("enable_lighting", settings.enable_lighting);
    writer.write("enable_shadows", settings.enable_shadows);
    writer.write("enable_depth_of_field", settings.enable_depth_of_field);
    writer.write("msaa_samples", static_cast<i64>(settings.msaa_samples));
    writer.write("ambient_light", static_cast<f64>(settings.ambient_light));
    writer.write("background_r", static_cast<f64>(settings.background_color.x));
    writer.write("background_g", static_cast<f64>(settings.background_color.y));
    writer.write("background_b", static_cast<f64>(settings.background_color.z));
    auto validation = settings.validate();
    write_status(writer, "validation", validation.ok() ? Status{} : validation.error());
    writer.end_object();
}

void write_binding_context(JsonWriter& writer,
                           std::string_view key,
                           const DeviceBackendBindingContext& context) {
    writer.key(key);
    writer.begin_object();
    writer.write("binding_key", context.binding_key);
    writer.write("surface", context.surface);
    writer.write("kind", context.kind);
    writer.write("primary_path", context.primary_path);
    writer.write("recovery_path", context.recovery_path);
    writer.write("display_name", context.display_name);
    if (context.modified.has_value()) {
        writer.write("modified", *context.modified);
    } else {
        writer.write_null("modified");
    }
    if (context.restore_on_launch.has_value()) {
        writer.write("restore_on_launch", *context.restore_on_launch);
    } else {
        writer.write_null("restore_on_launch");
    }
    writer.write("write_primary_copy", context.write_primary_copy);
    writer.write("write_recovery_copy", context.write_recovery_copy);
    writer.end_object();
}

void write_binding_request(JsonWriter& writer,
                           std::string_view key,
                           const render::DeviceBackendScene3DBindingRequest& request) {
    writer.key(key);
    writer.begin_object();
    writer.write("name", request.name);
    write_render_settings(writer, "settings", request.settings);
    write_rational(writer, "time", request.time);
    writer.write("execution_mode", request.execution_mode);
    write_lifecycle_route(writer, "route", request.route);
    writer.write("profile_id", request.profile_id.to_string());
    writer.write("scene_object_id", request.scene_object_id.to_string());
    writer.write("actor", request.actor);
    writer.write("summary", request.summary);
    writer.write("stage_update", request.stage_update);
    writer.write("background_batch", request.background_batch);
    writer.write("require_compute", request.require_compute);
    writer.write("project_id", request.project_id.to_string());
    writer.write("timeline_id", request.timeline_id.to_string());
    writer.write("history_id", request.history_id.to_string());
    writer.write("delivery_id", request.delivery_id.to_string());
    writer.write("bridge_key", request.bridge_key);
    writer.write("source_route", request.source_route);
    writer.write("target_route", request.target_route);
    writer.end_object();
}

void write_document_snapshot_overview(JsonWriter& writer,
                                      std::string_view key,
                                      const render::DeviceBackendDocumentSnapshot& snapshot) {
    writer.key(key);
    writer.begin_object();
    writer.write("document_id", snapshot.document_id.to_string());
    writer.write("schema_version", snapshot.schema_version.to_string());
    writer.write("name", snapshot.name);
    writer.write("workspace_id", snapshot.workspace.workspace_id.to_string());
    writer.write("workspace_name", snapshot.workspace.name);
    writer.write(
        "profile_count",
        static_cast<i64>(snapshot.workspace.profiles.size()));
    writer.write(
        "draft_count",
        static_cast<i64>(snapshot.workspace.drafts.size()));
    writer.write(
        "diagnostics_count",
        static_cast<i64>(snapshot.workspace.diagnostics.size()));
    writer.write(
        "recovery_plan_count",
        static_cast<i64>(snapshot.workspace.recovery_plans.size()));
    writer.write(
        "batch_count",
        static_cast<i64>(snapshot.workspace.batches.size()));
    writer.write(
        "lifecycle_binding_count",
        static_cast<i64>(snapshot.lifecycle_bindings.size()));
    writer.write(
        "bridge_count",
        static_cast<i64>(snapshot.bridge_records.size()));
    writer.write(
        "version_count",
        static_cast<i64>(snapshot.version_records.size()));
    writer.write(
        "recovery_point_count",
        static_cast<i64>(snapshot.recovery_points.size()));
    writer.write(
        "audit_count",
        static_cast<i64>(snapshot.audit_log.size()));
    writer.write(
        "pending_task_count",
        static_cast<i64>(snapshot.pending_tasks.size()));
    writer.write(
        "completed_task_count",
        static_cast<i64>(snapshot.completed_tasks.size()));
    writer.write(
        "failed_task_count",
        static_cast<i64>(snapshot.failed_tasks.size()));
    writer.write(
        "cancelled_task_count",
        static_cast<i64>(snapshot.cancelled_tasks.size()));
    writer.write(
        "has_active_selection",
        snapshot.workspace.active_selection.has_value());
    writer.end_object();
}

void write_bridge_record(JsonWriter& writer, const render::DeviceBackendBridgeRecord& bridge) {
    writer.begin_object();
    writer.write("bridge_id", bridge.bridge_id.to_string());
    writer.write("profile_id", bridge.profile_id.to_string());
    writer.write("bridge_key", bridge.bridge_key);
    writer.write("source_route", bridge.source_route);
    writer.write("target_route", bridge.target_route);
    writer.write("payload", bridge.payload);
    writer.write("enabled", bridge.enabled);
    writer.end_object();
}

void write_profile_summary(JsonWriter& writer, const render::DeviceBackendProfile& profile) {
    writer.begin_object();
    writer.write("profile_id", profile.profile_id.to_string());
    writer.write("workspace_id", profile.workspace_id.to_string());
    writer.write("schema_version", profile.schema_version.to_string());
    writer.write("revision", profile.revision);
    writer.write("created_timestamp", profile.created_timestamp);
    writer.write("updated_timestamp", profile.updated_timestamp);
    writer.write("name", profile.name);
    writer.write("description", profile.description);
    writer.write("mode", static_cast<i64>(profile.intent.mode));
    writer.write("mode_name", std::string(render::device_backend_mode_name(profile.intent.mode)));
    writer.write("audit_subject", profile.intent.audit_subject);
    writer.write("target_width", static_cast<i64>(profile.intent.target_width));
    writer.write("target_height", static_cast<i64>(profile.intent.target_height));
    writer.write("allow_degraded_mode", profile.intent.allow_degraded_mode);
    writer.write("preserve_active_backend", profile.intent.preserve_active_backend);
    writer.write("background_safe", profile.intent.background_safe);
    writer.write("require_graphics", profile.intent.capabilities.require_graphics);
    writer.write("require_compute", profile.intent.capabilities.require_compute);
    writer.write("require_video_decode", profile.intent.capabilities.require_video_decode);
    writer.write("require_video_encode", profile.intent.capabilities.require_video_encode);
    writer.write(
        "minimum_vram_bytes",
        static_cast<i64>(profile.intent.capabilities.minimum_vram_bytes));
    writer.key("preferred_backends");
    writer.begin_array();
    for (const auto backend : profile.intent.preferred_backends) {
        writer.begin_object();
        writer.write("backend", static_cast<i64>(backend));
        writer.write("backend_name", std::string(gpu_backend_name(backend)));
        writer.end_object();
    }
    writer.end_array();
    writer.write("project_id", profile.intent.project_id.to_string());
    writer.write("timeline_id", profile.intent.timeline_id.to_string());
    writer.write("history_id", profile.intent.history_id.to_string());
    writer.write("delivery_id", profile.intent.delivery_id.to_string());
    writer.end_object();
}

void write_draft_summary(JsonWriter& writer, const render::DeviceBackendDraft& draft) {
    writer.begin_object();
    writer.write("draft_id", draft.draft_id.to_string());
    writer.write("profile_id", draft.profile_id.to_string());
    writer.write("workspace_id", draft.workspace_id.to_string());
    writer.write("base_revision", draft.base_revision);
    writer.write("created_timestamp", draft.created_timestamp);
    writer.write("reason", draft.reason);
    writer.key("staged_profile");
    write_profile_summary(writer, draft.staged_profile);
    writer.end_object();
}

void write_version_summary(JsonWriter& writer, const render::DeviceBackendVersionRecord& version) {
    writer.begin_object();
    writer.write("version_id", version.id.to_string());
    writer.write("profile_id", version.profile_id.to_string());
    writer.write("state", static_cast<i64>(version.state));
    writer.write(
        "state_name",
        std::string(render::device_backend_version_state_name(version.state)));
    writer.write("created_at_ms", version.created_at_ms);
    writer.write("updated_at_ms", version.updated_at_ms);
    writer.write("actor", version.actor);
    writer.write("summary", version.summary);
    writer.write("lineage_id", version.boundary.lineage_id.to_string());
    writer.write("boundary_version_id", version.boundary.version_id.to_string());
    writer.write("parent_version_id", version.boundary.parent_version_id.to_string());
    writer.write("schema_version", version.boundary.schema_version.to_string());
    writer.write("revision", static_cast<i64>(version.boundary.revision));
    writer.write("generation", version.boundary.generation);
    writer.write("locked", version.boundary.locked);
    writer.write("label", version.boundary.label);
    writer.write("bridge_count", static_cast<i64>(version.bridges.size()));
    write_lifecycle_route(writer, "lifecycle_route", version.lifecycle_route);
    writer.end_object();
}

void write_selection_summary(JsonWriter& writer, const render::DeviceBackendSelection& selection) {
    writer.begin_object();
    writer.write("selection_id", selection.selection_id.to_string());
    writer.write("profile_id", selection.profile_id.to_string());
    writer.write("workspace_id", selection.workspace_id.to_string());
    writer.write("backend", static_cast<i64>(selection.backend));
    writer.write("backend_name", std::string(gpu_backend_name(selection.backend)));
    writer.write("device_name", selection.device_name);
    writer.write("device_vram_bytes", static_cast<i64>(selection.device_vram_bytes));
    writer.write("degraded", selection.degraded);
    writer.write("validated", selection.validated);
    writer.write("revision", selection.revision);
    writer.write("timestamp", selection.timestamp);
    writer.write("rationale", selection.rationale);
    writer.end_object();
}

void write_probe_summary(JsonWriter& writer, const render::DeviceBackendProbe& probe) {
    writer.begin_object();
    writer.write("backend", static_cast<i64>(probe.backend));
    writer.write("backend_name", std::string(gpu_backend_name(probe.backend)));
    writer.write("device_name", probe.device_name);
    writer.write("device_vram_bytes", static_cast<i64>(probe.device_vram_bytes));
    writer.write("available", probe.available);
    writer.write("meets_requirements", probe.meets_requirements);
    writer.write("preferred", probe.preferred);
    writer.write("preference_rank", static_cast<i64>(probe.preference_rank));
    writer.write("supports_compute", probe.supports_compute);
    writer.write("supports_video_decode", probe.supports_video_decode);
    writer.write("supports_video_encode", probe.supports_video_encode);
    writer.write("runtime_validation_attempted", probe.runtime_validation_attempted);
    writer.write("runtime_ready", probe.runtime_ready);
    writer.write("selected", probe.selected);
    writer.write("message", probe.message);
    writer.end_object();
}

void write_diagnostics_summary(JsonWriter& writer, const render::DeviceBackendDiagnostics& diagnostics) {
    writer.begin_object();
    writer.write("profile_id", diagnostics.profile_id.to_string());
    writer.write("workspace_id", diagnostics.workspace_id.to_string());
    writer.write("timestamp", diagnostics.timestamp);
    writer.write("health", static_cast<i64>(diagnostics.health));
    writer.write(
        "health_name",
        std::string(render::device_backend_health_name(diagnostics.health)));
    writer.write("probe_count", static_cast<i64>(diagnostics.probes.size()));
    writer.write("issue_count", static_cast<i64>(diagnostics.issues.size()));
    writer.write("rhi_command_count", static_cast<i64>(diagnostics.rhi_command_count));
    writer.write(
        "render_graph_pass_count",
        static_cast<i64>(diagnostics.render_graph_pass_count));
    writer.key("recommended_selection");
    write_selection_summary(writer, diagnostics.recommended_selection);
    writer.key("probes");
    writer.begin_array();
    for (const auto& probe : diagnostics.probes) {
        write_probe_summary(writer, probe);
    }
    writer.end_array();
    writer.key("issues");
    writer.begin_array();
    for (const auto& issue : diagnostics.issues) {
        writer.begin_object();
        writer.write("severity", static_cast<i64>(issue.severity));
        writer.write(
            "severity_name",
            std::string(render::device_backend_issue_severity_name(issue.severity)));
        writer.write("code", issue.code);
        writer.write("message", issue.message);
        writer.write("suggested_action", issue.suggested_action);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
}

void write_recovery_plan_summary(JsonWriter& writer, const render::DeviceBackendRecoveryPlan& plan) {
    writer.begin_object();
    writer.write("profile_id", plan.profile_id.to_string());
    writer.write("workspace_id", plan.workspace_id.to_string());
    writer.write("timestamp", plan.timestamp);
    writer.write("action", static_cast<i64>(plan.action));
    writer.write(
        "action_name",
        std::string(render::device_backend_recovery_action_name(plan.action)));
    writer.write("target_backend", static_cast<i64>(plan.target_backend));
    writer.write("target_backend_name", std::string(gpu_backend_name(plan.target_backend)));
    writer.write("requires_operator_review", plan.requires_operator_review);
    writer.write("message", plan.message);
    writer.end_object();
}

void write_governance_summary(JsonWriter& writer, const render::DeviceBackendGovernanceReport& governance) {
    writer.begin_object();
    writer.write("profile_id", governance.profile_id.to_string());
    writer.write("health", static_cast<i64>(governance.health));
    writer.write(
        "health_name",
        std::string(render::device_backend_governance_health_name(governance.health)));
    writer.write("lifecycle_bound", governance.lifecycle_bound);
    writer.write("bridges_attached", governance.bridges_attached);
    writer.write("diagnostics_available", governance.diagnostics_available);
    writer.write("diagnostics_healthy", governance.diagnostics_healthy);
    writer.write("recovery_points_available", governance.recovery_points_available);
    writer.write("audit_log_available", governance.audit_log_available);
    writer.write("active_selection_available", governance.active_selection_available);
    writer.write("active_selection_validated", governance.active_selection_validated);
    writer.write("batch_ready", governance.batch_ready);
    writer.write("background_tasks_idle", governance.background_tasks_idle);
    writer.write("pending_task_count", governance.pending_task_count);
    writer.write("running_task_count", governance.running_task_count);
    writer.write("completed_task_count", governance.completed_task_count);
    writer.write("failed_task_count", governance.failed_task_count);
    writer.write("cancelled_task_count", governance.cancelled_task_count);
    if (governance.latest_task.has_value()) {
        writer.key("latest_task");
        write_background_task_summary(writer, *governance.latest_task);
    } else {
        writer.write_null("latest_task");
    }
    write_string_array(writer, "warnings", governance.warnings);
    write_string_array(writer, "blockers", governance.blockers);
    writer.key("bridges");
    writer.begin_array();
    for (const auto& bridge : governance.bridges) {
        writer.begin_object();
        writer.write("profile_id", bridge.profile_id.to_string());
        writer.write("bridge_id", bridge.bridge_id.to_string());
        writer.write("bridge_key", bridge.bridge_key);
        writer.write("source_route", bridge.source_route);
        writer.write("target_route", bridge.target_route);
        writer.write("payload", bridge.payload);
        writer.write("enabled", bridge.enabled);
        write_stable_id_array(writer, "object_ids", bridge.object_ids);
        writer.end_object();
    }
    writer.end_array();
    if (governance.diagnostics.has_value()) {
        writer.key("diagnostics");
        write_diagnostics_summary(writer, *governance.diagnostics);
    } else {
        writer.write_null("diagnostics");
    }
    if (governance.recovery_plan.has_value()) {
        writer.key("recovery_plan");
        write_recovery_plan_summary(writer, *governance.recovery_plan);
    } else {
        writer.write_null("recovery_plan");
    }
    if (governance.active_selection.has_value()) {
        writer.key("active_selection");
        write_selection_summary(writer, *governance.active_selection);
    } else {
        writer.write_null("active_selection");
    }
    writer.end_object();
}

void write_batch_record_summary(JsonWriter& writer, const render::DeviceBackendBatchRecord& batch) {
    writer.begin_object();
    writer.write("batch_id", batch.batch_id.to_string());
    writer.write("workspace_id", batch.workspace_id.to_string());
    writer.write("name", batch.name);
    writer.write("created_timestamp", batch.created_timestamp);
    writer.write("completed_timestamp", batch.completed_timestamp);
    writer.write("state", static_cast<i64>(batch.state));
    writer.write("state_name", std::string(render::device_backend_batch_state_name(batch.state)));
    writer.write("completed_profiles", static_cast<i64>(batch.completed_profiles));
    writer.write("failed_profiles", static_cast<i64>(batch.failed_profiles));
    writer.write("selection_count", static_cast<i64>(batch.selections.size()));
    writer.write("error_count", static_cast<i64>(batch.errors.size()));
    writer.write("run_diagnostics", batch.run_diagnostics);
    writer.write("auto_recover", batch.auto_recover);
    writer.write("stop_on_failure", batch.stop_on_failure);
    write_stable_id_array(writer, "profile_ids", batch.profile_ids);
    write_string_array(writer, "errors", batch.errors);
    writer.end_object();
}

void write_background_task_summary(
    JsonWriter& writer,
    const render::DeviceBackendBackgroundTask& task) {
    writer.begin_object();
    writer.write("task_id", task.id.to_string());
    writer.write("profile_id", task.profile_id.to_string());
    writer.write("kind", static_cast<i64>(task.kind));
    writer.write("kind_name", std::string(render::device_backend_task_kind_name(task.kind)));
    writer.write("name", task.name);
    writer.write("state", static_cast<i64>(task.state));
    writer.write("state_name", std::string(render::device_backend_task_state_name(task.state)));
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

void write_audit_entry_summary(JsonWriter& writer, const render::DeviceBackendAuditEntry& entry) {
    writer.begin_object();
    writer.write("audit_id", entry.id.to_string());
    writer.write("profile_id", entry.profile_id.to_string());
    writer.write("version_id", entry.version_id.to_string());
    writer.write("action", static_cast<i64>(entry.action));
    writer.write(
        "action_name",
        std::string(render::device_backend_audit_action_name(entry.action)));
    writer.write("actor", entry.actor);
    writer.write("summary", entry.summary);
    writer.write("timestamp_ms", entry.timestamp_ms);
    writer.write("detail", entry.detail);
    writer.end_object();
}

void write_binding_summary(JsonWriter& writer, const render::Scene3DDeviceBackendBinding& binding) {
    writer.begin_object();
    writer.write("document_id", binding.document_id.to_string());
    writer.write("workspace_id", binding.workspace_id.to_string());
    write_object_ref(writer, "document_ref", binding.document_ref);
    write_lifecycle_route(writer, "lifecycle_route", binding.lifecycle_route);
    writer.write("name", binding.name);
    writer.write("actor", binding.actor);
    writer.write("summary", binding.summary);
    write_rational(writer, "time", binding.time);
    writer.write("execution_mode", binding.execution_mode);
    writer.write("scene_object_id", binding.scene_object_id.to_string());
    writer.write("project_id", binding.project_id.to_string());
    writer.write("timeline_id", binding.timeline_id.to_string());
    writer.write("history_id", binding.history_id.to_string());
    writer.write("delivery_id", binding.delivery_id.to_string());
    writer.write("profile_id", binding.profile_id.to_string());
    writer.write("created_profile", binding.created_profile);
    writer.write("staged_update", binding.staged_update);
    writer.write("lifecycle_bound", binding.lifecycle_bound);
    writer.write("background_batch", binding.background_batch);
    writer.write("require_compute", binding.require_compute);
    if (binding.profile.has_value()) {
        writer.key("profile");
        write_profile_summary(writer, *binding.profile);
    } else {
        writer.write_null("profile");
    }
    if (binding.draft.has_value()) {
        writer.key("draft");
        write_draft_summary(writer, *binding.draft);
    } else {
        writer.write_null("draft");
    }
    writer.key("bridge");
    write_bridge_record(writer, binding.bridge);
    writer.end_object();
}

void write_workspace_entry_view(JsonWriter& writer, const DeviceBackendWorkspaceEntryView& view) {
    writer.begin_object();
    writer.write("type", "hola.scene3d.DeviceBackendWorkspaceEntryView");
    writer.write("entry_id", view.entry_id.to_string());
    writer.write("binding_key", view.binding_key);
    writer.write("surface", view.surface);
    writer.write("kind", view.kind);
    writer.write("display_name", view.display_name);
    writer.write("primary_path", view.primary_path);
    writer.write("recovery_path", view.recovery_path);
    writer.write("modified", view.modified);
    writer.write("restore_on_launch", view.restore_on_launch);
    writer.write("profile_count", static_cast<i64>(view.profile_count));
    writer.write("draft_count", static_cast<i64>(view.draft_count));
    writer.write("pending_task_count", static_cast<i64>(view.pending_task_count));
    writer.write("running_task_count", static_cast<i64>(view.running_task_count));
    writer.write("completed_task_count", static_cast<i64>(view.completed_task_count));
    writer.write("failed_task_count", static_cast<i64>(view.failed_task_count));
    writer.write("cancelled_task_count", static_cast<i64>(view.cancelled_task_count));
    writer.write("background_tasks_idle", view.background_tasks_idle);
    writer.write("bridge_count", static_cast<i64>(view.bridge_count));
    writer.write("version_count", static_cast<i64>(view.version_count));
    writer.write("audit_count", static_cast<i64>(view.audit_count));
    writer.write("recovery_point_count", static_cast<i64>(view.recovery_point_count));
    writer.write("batch_count", static_cast<i64>(view.batch_count));
    writer.write("latest_batch_id", view.latest_batch_id.to_string());
    writer.write("latest_batch_name", view.latest_batch_name);
    writer.write("latest_batch_state", view.latest_batch_state);
    if (view.latest_batch_task_id.has_value()) {
        writer.write("latest_batch_task_id", view.latest_batch_task_id->to_string());
    } else {
        writer.write_null("latest_batch_task_id");
    }
    if (view.latest_batch_task.has_value()) {
        writer.key("latest_batch_task");
        write_background_task_summary(writer, *view.latest_batch_task);
    } else {
        writer.write_null("latest_batch_task");
    }
    if (view.latest_diagnostics_task_id.has_value()) {
        writer.write(
            "latest_diagnostics_task_id",
            view.latest_diagnostics_task_id->to_string());
    } else {
        writer.write_null("latest_diagnostics_task_id");
    }
    writer.write("latest_diagnostics_task_name", view.latest_diagnostics_task_name);
    writer.write("latest_diagnostics_task_state", view.latest_diagnostics_task_state);
    if (view.latest_diagnostics_task.has_value()) {
        writer.key("latest_diagnostics_task");
        write_background_task_summary(writer, *view.latest_diagnostics_task);
    } else {
        writer.write_null("latest_diagnostics_task");
    }
    if (view.latest_recovery_task_id.has_value()) {
        writer.write(
            "latest_recovery_task_id",
            view.latest_recovery_task_id->to_string());
    } else {
        writer.write_null("latest_recovery_task_id");
    }
    writer.write("latest_recovery_task_name", view.latest_recovery_task_name);
    writer.write("latest_recovery_task_state", view.latest_recovery_task_state);
    if (view.latest_recovery_task.has_value()) {
        writer.key("latest_recovery_task");
        write_background_task_summary(writer, *view.latest_recovery_task);
    } else {
        writer.write_null("latest_recovery_task");
    }
    if (view.latest_task_id.has_value()) {
        writer.write("latest_task_id", view.latest_task_id->to_string());
    } else {
        writer.write_null("latest_task_id");
    }
    writer.write("latest_task_name", view.latest_task_name);
    writer.write("latest_task_state", view.latest_task_state);
    if (view.latest_task.has_value()) {
        writer.key("latest_task");
        write_background_task_summary(writer, *view.latest_task);
    } else {
        writer.write_null("latest_task");
    }
    writer.write("active_profile_id", view.active_profile_id.to_string());
    writer.write("active_selection_id", view.active_selection_id.to_string());
    writer.write("active_backend", view.active_backend);
    writer.write("active_device_name", view.active_device_name);
    writer.write("active_selection_degraded", view.active_selection_degraded);
    writer.write("has_active_selection", view.has_active_selection);
    writer.write("active_selection_validated", view.active_selection_validated);
    writer.write("active_selection_revision", view.active_selection_revision);
    writer.write("active_selection_timestamp", view.active_selection_timestamp);
    writer.write("active_selection_rationale", view.active_selection_rationale);
    writer.write("governance_health", static_cast<i64>(view.governance_health));
    writer.write(
        "governance_health_name",
        std::string(render::device_backend_governance_health_name(view.governance_health)));
    writer.write("lifecycle_bound", view.lifecycle_bound);
    writer.write("diagnostics_available", view.diagnostics_available);
    writer.write("diagnostics_healthy", view.diagnostics_healthy);
    writer.write("recovery_points_available", view.recovery_points_available);
    writer.write("batch_ready", view.batch_ready);
    writer.write("warning_count", static_cast<i64>(view.warning_count));
    writer.write("blocker_count", static_cast<i64>(view.blocker_count));
    writer.write("module_state", static_cast<i64>(view.module_state));
    writer.write("module_state_name", std::string(module_state_name(view.module_state)));
    writer.write("summary", view.summary);
    write_stable_id_array(writer, "project_ids", view.project_ids);
    write_stable_id_array(writer, "timeline_ids", view.timeline_ids);
    write_stable_id_array(writer, "history_ids", view.history_ids);
    write_stable_id_array(writer, "delivery_ids", view.delivery_ids);
    if (view.last_workflow_view.has_value()) {
        writer.key("last_workflow_view");
        write_workflow_report_view(writer, *view.last_workflow_view);
    } else {
        writer.write_null("last_workflow_view");
    }
    writer.write("metadata_json", view.metadata_json);
    writer.write("metadata_corrected", view.metadata_corrected);
    writer.write("metadata_migrated", view.metadata_migrated);
    if (view.descriptor.has_value()) {
        auto descriptor_json =
            render::DeviceBackendWorkspaceBridge::serialize_descriptor_json(*view.descriptor);
        if (descriptor_json.ok()) {
            writer.write("descriptor_json", descriptor_json.value());
        } else {
            writer.write_null("descriptor_json");
        }
    } else {
        writer.write_null("descriptor_json");
    }
    writer.end_object();
}

void write_production_state(JsonWriter& writer, const DeviceBackendProductionState& state) {
    writer.begin_object();
    writer.write("type", "hola.scene3d.DeviceBackendProductionState");
    writer.write("profile_id", state.profile_id.to_string());
    writer.write("document_id", state.document_id.to_string());
    writer.write("workspace_id", state.workspace_id.to_string());
    writer.write("module_state", static_cast<i64>(state.module_state));
    writer.write("module_state_name", std::string(module_state_name(state.module_state)));
    writer.write("summary", state.summary);
    write_status(writer, "status", state.status);
    if (state.workspace.has_value()) {
        auto workspace_json =
            render::DeviceBackendWorkspaceBridge::serialize_descriptor_json(*state.workspace);
        if (workspace_json.ok()) {
            writer.write("workspace_descriptor_json", workspace_json.value());
        } else {
            writer.write_null("workspace_descriptor_json");
        }
    } else {
        writer.write_null("workspace_descriptor_json");
    }
    if (state.production.has_value()) {
        auto production_json =
            render::serialize_device_backend_production_snapshot_json(*state.production);
        if (production_json.ok()) {
            writer.write("production_snapshot_json", production_json.value());
        } else {
            writer.write_null("production_snapshot_json");
        }
    } else {
        writer.write_null("production_snapshot_json");
    }
    if (state.profile.has_value()) {
        writer.key("profile");
        write_profile_summary(writer, *state.profile);
    } else {
        writer.write_null("profile");
    }
    if (state.draft.has_value()) {
        writer.key("draft");
        write_draft_summary(writer, *state.draft);
    } else {
        writer.write_null("draft");
    }
    if (state.active_version.has_value()) {
        writer.key("active_version");
        write_version_summary(writer, *state.active_version);
    } else {
        writer.write_null("active_version");
    }
    if (state.active_selection.has_value()) {
        writer.key("active_selection");
        write_selection_summary(writer, *state.active_selection);
    } else {
        writer.write_null("active_selection");
    }
    if (state.lifecycle_route.has_value()) {
        write_lifecycle_route(writer, "lifecycle_route", *state.lifecycle_route);
    } else {
        writer.write_null("lifecycle_route");
    }
    writer.key("bridges");
    writer.begin_array();
    for (const auto& bridge : state.bridges) {
        write_bridge_record(writer, bridge);
    }
    writer.end_array();
    if (state.governance.has_value()) {
        writer.key("governance");
        write_governance_summary(writer, *state.governance);
    } else {
        writer.write_null("governance");
    }
    writer.end_object();
}

void write_workflow_request(JsonWriter& writer, const DeviceBackendWorkflowRequest& request) {
    writer.begin_object();
    writer.write("type", "hola.scene3d.DeviceBackendWorkflowRequest");
    writer.write("workflow_key", request.workflow_key);
    writer.write("actor", request.actor);
    writer.write("kind", static_cast<i64>(request.kind));
    writer.write("kind_name", std::string(device_backend_workflow_kind_name(request.kind)));
    writer.write("non_destructive", request.non_destructive);
    writer.write("validate_before_commit", request.validate_before_commit);
    writer.write("activate_on_commit", request.activate_on_commit);
    writer.write("run_diagnostics_on_commit", request.run_diagnostics_on_commit);
    writer.write("enqueue_diagnostics_on_commit", request.enqueue_diagnostics_on_commit);
    writer.write("enqueue_recovery_on_commit", request.enqueue_recovery_on_commit);
    writer.write("auto_recover_on_commit", request.auto_recover_on_commit);
    writer.write("sync_workspace_entry_on_commit", request.sync_workspace_entry_on_commit);
    writer.write("sync_session_facts_on_commit", request.sync_session_facts_on_commit);
    writer.write("publish_module_record_on_commit", request.publish_module_record_on_commit);
    writer.write("include_bound_profile_in_batch", request.include_bound_profile_in_batch);
    writer.write("stop_batch_on_failure", request.stop_batch_on_failure);
    writer.write("process_background_tasks_on_commit", request.process_background_tasks_on_commit);
    writer.write("summary", request.summary);
    writer.write("fact_prefix", request.fact_prefix);
    writer.write("batch_name", request.batch_name);
    writer.write("requested_batch_id", request.requested_batch_id.to_string());
    write_stable_id_array(writer, "batch_profile_ids", request.batch_profile_ids);
    write_binding_context(writer, "workspace", request.workspace);
    write_binding_request(writer, "binding", request.binding);
    writer.end_object();
}

void write_workflow_session(JsonWriter& writer, const DeviceBackendWorkflowSession& session) {
    writer.begin_object();
    writer.write("type", "hola.scene3d.DeviceBackendWorkflowSession");
    writer.write("workflow_id", session.workflow_id.to_string());
    writer.write("workflow_key", session.workflow_key);
    writer.write("actor", session.actor);
    writer.write("kind", static_cast<i64>(session.kind));
    writer.write("kind_name", std::string(device_backend_workflow_kind_name(session.kind)));
    writer.write("non_destructive", session.non_destructive);
    writer.write("validate_before_commit", session.validate_before_commit);
    writer.write("activate_on_commit", session.activate_on_commit);
    writer.write("run_diagnostics_on_commit", session.run_diagnostics_on_commit);
    writer.write("enqueue_diagnostics_on_commit", session.enqueue_diagnostics_on_commit);
    writer.write("enqueue_recovery_on_commit", session.enqueue_recovery_on_commit);
    writer.write("auto_recover_on_commit", session.auto_recover_on_commit);
    writer.write("sync_workspace_entry_on_commit", session.sync_workspace_entry_on_commit);
    writer.write("sync_session_facts_on_commit", session.sync_session_facts_on_commit);
    writer.write("publish_module_record_on_commit", session.publish_module_record_on_commit);
    writer.write("include_bound_profile_in_batch", session.include_bound_profile_in_batch);
    writer.write("stop_batch_on_failure", session.stop_batch_on_failure);
    writer.write("process_background_tasks_on_commit", session.process_background_tasks_on_commit);
    writer.write("active", session.active);
    writer.write("created_profile", session.created_profile);
    writer.write("staged_update", session.staged_update);
    writer.write("started_at_ms", session.started_at_ms);
    writer.write("baseline_audit_count", session.baseline_audit_count);
    writer.write("summary", session.summary);
    writer.write("fact_prefix", session.fact_prefix);
    writer.write("batch_name", session.batch_name);
    writer.write("requested_batch_id", session.requested_batch_id.to_string());
    write_stable_id_array(writer, "batch_profile_ids", session.batch_profile_ids);
    write_binding_context(writer, "workspace", session.workspace);
    write_binding_request(writer, "binding", session.binding);
    writer.write("profile_id", session.profile_id.to_string());
    if (session.baseline_document.has_value()) {
        write_document_snapshot_overview(writer, "baseline_document", *session.baseline_document);
    } else {
        writer.write_null("baseline_document");
    }
    if (session.baseline_profile.has_value()) {
        writer.key("baseline_profile");
        write_profile_summary(writer, *session.baseline_profile);
    } else {
        writer.write_null("baseline_profile");
    }
    if (session.baseline_recovery_id.has_value()) {
        writer.write("baseline_recovery_id", session.baseline_recovery_id->to_string());
    } else {
        writer.write_null("baseline_recovery_id");
    }
    if (session.baseline_route.has_value()) {
        write_lifecycle_route(writer, "baseline_route", *session.baseline_route);
    } else {
        writer.write_null("baseline_route");
    }
    if (session.baseline_bridge.has_value()) {
        writer.key("baseline_bridge");
        write_bridge_record(writer, *session.baseline_bridge);
    } else {
        writer.write_null("baseline_bridge");
    }
    if (session.baseline_selection.has_value()) {
        writer.key("baseline_selection");
        write_selection_summary(writer, *session.baseline_selection);
    } else {
        writer.write_null("baseline_selection");
    }
    writer.key("binding_result");
    write_binding_summary(writer, session.binding_result);
    writer.end_object();
}

void write_workflow_commit_report(JsonWriter& writer, const DeviceBackendWorkflowCommitReport& report) {
    writer.begin_object();
    writer.write("type", "hola.scene3d.DeviceBackendWorkflowCommitReport");
    writer.write("workflow_id", report.workflow_id.to_string());
    writer.write("profile_id", report.profile_id.to_string());
    writer.write("workflow_key", report.workflow_key);
    writer.write("actor", report.actor);
    writer.write("kind", static_cast<i64>(report.kind));
    writer.write("kind_name", std::string(device_backend_workflow_kind_name(report.kind)));
    writer.write("started_at_ms", report.started_at_ms);
    writer.write("finished_at_ms", report.finished_at_ms);
    writer.write("baseline_audit_count", report.baseline_audit_count);
    writer.write("summary", report.summary);
    writer.write("fact_prefix", report.fact_prefix);
    write_binding_context(writer, "workspace", report.workspace);
    writer.write("batch_id", report.batch_id.to_string());
    if (report.batch_task_id.has_value()) {
        writer.write("batch_task_id", report.batch_task_id->to_string());
    } else {
        writer.write_null("batch_task_id");
    }
    if (report.diagnostics_task_id.has_value()) {
        writer.write("diagnostics_task_id", report.diagnostics_task_id->to_string());
    } else {
        writer.write_null("diagnostics_task_id");
    }
    if (report.recovery_task_id.has_value()) {
        writer.write("recovery_task_id", report.recovery_task_id->to_string());
    } else {
        writer.write_null("recovery_task_id");
    }
    if (report.diagnostics_task.has_value()) {
        writer.key("diagnostics_task");
        write_background_task_summary(writer, *report.diagnostics_task);
    } else {
        writer.write_null("diagnostics_task");
    }
    if (report.recovery_task.has_value()) {
        writer.key("recovery_task");
        write_background_task_summary(writer, *report.recovery_task);
    } else {
        writer.write_null("recovery_task");
    }
    writer.write("processed_background_tasks", report.processed_background_tasks);
    writer.write("sync_workspace_entry_enabled", report.sync_workspace_entry_enabled);
    writer.write("sync_session_facts_enabled", report.sync_session_facts_enabled);
    writer.write("publish_module_record_enabled", report.publish_module_record_enabled);
    writer.write("rollback_attempted", report.rollback_attempted);
    writer.write("rolled_back_on_failure", report.rolled_back_on_failure);
    writer.write("synced_workspace_entry", report.synced_workspace_entry);
    writer.write("synced_session_facts", report.synced_session_facts);
    writer.write("published_module_record", report.published_module_record);
    write_status(writer, "status", report.status);
    write_status(writer, "rollback_status", report.rollback_status);
    if (report.binding.has_value()) {
        writer.key("binding");
        write_binding_summary(writer, *report.binding);
    } else {
        writer.write_null("binding");
    }
    if (report.preview_selection.has_value()) {
        writer.key("preview_selection");
        write_selection_summary(writer, *report.preview_selection);
    } else {
        writer.write_null("preview_selection");
    }
    if (report.committed_selection.has_value()) {
        writer.key("committed_selection");
        write_selection_summary(writer, *report.committed_selection);
    } else {
        writer.write_null("committed_selection");
    }
    if (report.diagnostics.has_value()) {
        writer.key("diagnostics");
        write_diagnostics_summary(writer, *report.diagnostics);
    } else {
        writer.write_null("diagnostics");
    }
    if (report.recovery_plan.has_value()) {
        writer.key("recovery_plan");
        write_recovery_plan_summary(writer, *report.recovery_plan);
    } else {
        writer.write_null("recovery_plan");
    }
    if (report.batch_record.has_value()) {
        writer.key("batch_record");
        write_batch_record_summary(writer, *report.batch_record);
    } else {
        writer.write_null("batch_record");
    }
    if (report.batch_task.has_value()) {
        writer.key("batch_task");
        write_background_task_summary(writer, *report.batch_task);
    } else {
        writer.write_null("batch_task");
    }
    writer.key("audit_entries");
    writer.begin_array();
    for (const auto& entry : report.audit_entries) {
        write_audit_entry_summary(writer, entry);
    }
    writer.end_array();
    auto snapshot_json = serialize_device_backend_production_state_json(report.snapshot);
    if (snapshot_json.ok()) {
        writer.write("snapshot_json", snapshot_json.value());
    } else {
        writer.write_null("snapshot_json");
    }
    writer.end_object();
}

void write_workflow_report_view(JsonWriter& writer, const DeviceBackendWorkflowReportView& view) {
    writer.begin_object();
    writer.write("type", "hola.scene3d.DeviceBackendWorkflowReportView");
    writer.write("workflow_id", view.workflow_id.to_string());
    writer.write("profile_id", view.profile_id.to_string());
    writer.write("workflow_key", view.workflow_key);
    writer.write("actor", view.actor);
    writer.write("kind", static_cast<i64>(view.kind));
    writer.write("kind_name", std::string(device_backend_workflow_kind_name(view.kind)));
    writer.write("started_at_ms", view.started_at_ms);
    writer.write("finished_at_ms", view.finished_at_ms);
    writer.write("summary", view.summary);
    writer.write("fact_prefix", view.fact_prefix);
    write_binding_context(writer, "workspace", view.workspace);
    writer.write("module_state", static_cast<i64>(view.module_state));
    writer.write("module_state_name", std::string(module_state_name(view.module_state)));
    writer.write("snapshot_summary", view.snapshot_summary);
    writer.write("batch_id", view.batch_id.to_string());
    if (view.batch_task_id.has_value()) {
        writer.write("batch_task_id", view.batch_task_id->to_string());
    } else {
        writer.write_null("batch_task_id");
    }
    if (view.batch_task.has_value()) {
        writer.key("batch_task");
        write_background_task_summary(writer, *view.batch_task);
    } else {
        writer.write_null("batch_task");
    }
    if (view.batch_record.has_value()) {
        writer.key("batch_record");
        write_batch_record_summary(writer, *view.batch_record);
    } else {
        writer.write_null("batch_record");
    }
    if (view.diagnostics_task_id.has_value()) {
        writer.write("diagnostics_task_id", view.diagnostics_task_id->to_string());
    } else {
        writer.write_null("diagnostics_task_id");
    }
    if (view.diagnostics_task.has_value()) {
        writer.key("diagnostics_task");
        write_background_task_summary(writer, *view.diagnostics_task);
    } else {
        writer.write_null("diagnostics_task");
    }
    if (view.recovery_task_id.has_value()) {
        writer.write("recovery_task_id", view.recovery_task_id->to_string());
    } else {
        writer.write_null("recovery_task_id");
    }
    if (view.recovery_task.has_value()) {
        writer.key("recovery_task");
        write_background_task_summary(writer, *view.recovery_task);
    } else {
        writer.write_null("recovery_task");
    }
    if (view.latest_background_task_id.has_value()) {
        writer.write("latest_background_task_id", view.latest_background_task_id->to_string());
    } else {
        writer.write_null("latest_background_task_id");
    }
    writer.write("latest_background_task_name", view.latest_background_task_name);
    writer.write("latest_background_task_state", view.latest_background_task_state);
    if (view.latest_background_task.has_value()) {
        writer.key("latest_background_task");
        write_background_task_summary(writer, *view.latest_background_task);
    } else {
        writer.write_null("latest_background_task");
    }
    writer.write("background_task_count", static_cast<i64>(view.background_task_count));
    writer.write(
        "resolved_background_task_count",
        static_cast<i64>(view.resolved_background_task_count));
    writer.write(
        "active_background_task_count",
        static_cast<i64>(view.active_background_task_count));
    writer.write(
        "completed_background_task_count",
        static_cast<i64>(view.completed_background_task_count));
    writer.write(
        "failed_background_task_count",
        static_cast<i64>(view.failed_background_task_count));
    writer.write(
        "cancelled_background_task_count",
        static_cast<i64>(view.cancelled_background_task_count));
    writer.write("background_tasks_resolved", view.background_tasks_resolved);
    writer.write("has_background_activity", view.has_background_activity);
    writer.write("has_failed_background_activity", view.has_failed_background_activity);
    writer.write("background_activity_completed", view.background_activity_completed);
    writer.write("processed_background_tasks", view.processed_background_tasks);
    writer.write("rollback_attempted", view.rollback_attempted);
    writer.write("rolled_back_on_failure", view.rolled_back_on_failure);
    writer.write("sync_workspace_entry_enabled", view.sync_workspace_entry_enabled);
    writer.write("sync_session_facts_enabled", view.sync_session_facts_enabled);
    writer.write("publish_module_record_enabled", view.publish_module_record_enabled);
    writer.write("synced_workspace_entry", view.synced_workspace_entry);
    writer.write("synced_session_facts", view.synced_session_facts);
    writer.write("published_module_record", view.published_module_record);
    write_status(writer, "status", view.status);
    write_status(writer, "rollback_status", view.rollback_status);
    writer.end_object();
}

} // namespace

void register_scene3d_device_backend_production_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        render::register_device_backend_production_types();

        register_named_type<DeviceBackendWorkflowKind>(
            "hola.scene3d.DeviceBackendWorkflowKind");
        register_named_type<DeviceBackendProductionOptions>(
            "hola.scene3d.DeviceBackendProductionOptions");
        register_named_type<DeviceBackendBindingContext>(
            "hola.scene3d.DeviceBackendBindingContext");
        register_named_type<DeviceBackendWorkspaceEntryView>(
            "hola.scene3d.DeviceBackendWorkspaceEntryView");
        register_named_type<DeviceBackendProductionState>(
            "hola.scene3d.DeviceBackendProductionState");
        register_named_type<DeviceBackendWorkflowRequest>(
            "hola.scene3d.DeviceBackendWorkflowRequest");
        register_named_type<DeviceBackendWorkflowSession>(
            "hola.scene3d.DeviceBackendWorkflowSession");
        register_named_type<DeviceBackendWorkflowRefreshOptions>(
            "hola.scene3d.DeviceBackendWorkflowRefreshOptions");
        register_named_type<DeviceBackendWorkflowCommitReport>(
            "hola.scene3d.DeviceBackendWorkflowCommitReport");
        register_named_type<DeviceBackendWorkflowReportView>(
            "hola.scene3d.DeviceBackendWorkflowReportView");
        register_named_type<DeviceBackendProductionSession>(
            "hola.scene3d.DeviceBackendProductionSession");
    });
}

const char* device_backend_workflow_kind_name(DeviceBackendWorkflowKind kind) {
    switch (kind) {
        case DeviceBackendWorkflowKind::StageBinding: return "stage_binding";
        case DeviceBackendWorkflowKind::Activation: return "activation";
        case DeviceBackendWorkflowKind::DiagnosticsRecovery: return "diagnostics_recovery";
        case DeviceBackendWorkflowKind::BatchSubmission: return "batch_submission";
    }
    return "unknown";
}

DeviceBackendProductionSession::DeviceBackendProductionSession(
    render::DeviceBackendProductionRuntime* runtime,
    core::LifecycleKernel* lifecycle,
    DeviceBackendProductionOptions options)
    : runtime_(runtime)
    , lifecycle_(lifecycle)
    , options_(std::move(options)) {
    register_scene3d_device_backend_production_types();
    if (runtime_ != nullptr && lifecycle_ != nullptr) {
        runtime_->attach_lifecycle(lifecycle_);
    }
    ensure_last_commit_report_loaded();
}

void DeviceBackendProductionSession::attach_runtime(render::DeviceBackendProductionRuntime* runtime) {
    runtime_ = runtime;
    if (runtime_ != nullptr && lifecycle_ != nullptr) {
        runtime_->attach_lifecycle(lifecycle_);
    }
    ensure_last_commit_report_loaded();
}

void DeviceBackendProductionSession::attach_lifecycle(core::LifecycleKernel* lifecycle) {
    lifecycle_ = lifecycle;
    if (runtime_ != nullptr && lifecycle_ != nullptr) {
        runtime_->attach_lifecycle(lifecycle_);
    }
    ensure_last_commit_report_loaded();
}

core::LifecycleKernel* DeviceBackendProductionSession::lifecycle() const {
    if (lifecycle_ != nullptr) {
        return lifecycle_;
    }
    return runtime_ != nullptr ? runtime_->lifecycle() : nullptr;
}

Result<render::DeviceBackendProductionCoordinator*> DeviceBackendProductionSession::require_coordinator() const {
    if (runtime_ == nullptr) {
        return Status::failed_precondition(
            "Scene3D device backend runtime is unavailable",
            std::string(kDomain));
    }

    auto* coordinator = runtime_->coordinator();
    if (coordinator == nullptr) {
        return Status::failed_precondition(
            "Scene3D device backend coordinator is unavailable",
            std::string(kDomain));
    }
    return coordinator;
}

Result<render::DeviceBackendDocument*> DeviceBackendProductionSession::require_document() const {
    if (runtime_ == nullptr) {
        return Status::failed_precondition(
            "Scene3D device backend runtime is unavailable",
            std::string(kDomain));
    }

    auto document = runtime_->document();
    if (!document) {
        return Status::failed_precondition(
            "Scene3D device backend document is unavailable",
            std::string(kDomain));
    }
    return document.get();
}

render::DeviceBackendWorkspaceBindingOptions DeviceBackendProductionSession::make_workspace_options(
    const DeviceBackendBindingContext& context,
    std::string_view actor) const {
    render::DeviceBackendWorkspaceBindingOptions options;
    const auto document_result = require_document();

    options.binding_key = context.binding_key.empty()
        ? (document_result.ok()
            ? default_binding_key(*document_result.value())
            : (options_.binding_key_prefix.empty()
                ? "scene3d.device_backend"
                : options_.binding_key_prefix))
        : context.binding_key;
    options.display_name = context.display_name.empty()
        ? (options_.workspace_display_name.empty()
            ? "Scene3D Device Backend"
            : options_.workspace_display_name)
        : context.display_name;
    options.primary_path = context.primary_path;
    options.recovery_path = context.recovery_path;
    options.module = options_.workspace_module.empty()
        ? "scene3d"
        : options_.workspace_module;
    options.surface = context.surface.empty()
        ? (options_.workspace_surface.empty()
            ? "scene3d.device_backend"
            : options_.workspace_surface)
        : context.surface;
    options.kind = context.kind.empty()
        ? (options_.workspace_kind.empty()
            ? "scene3d_device_backend"
            : options_.workspace_kind)
        : context.kind;
    options.actor = normalize_actor(actor);
    options.restore_on_launch = context.restore_on_launch.value_or(true);
    options.write_primary_copy = context.write_primary_copy;
    options.write_recovery_copy = context.write_recovery_copy;
    return options;
}

render::DeviceBackendProductionSyncOptions DeviceBackendProductionSession::make_sync_options(
    const DeviceBackendBindingContext& context,
    std::string_view actor,
    bool write_workspace_entry,
    bool update_session_facts,
    bool update_module_record) const {
    render::DeviceBackendProductionSyncOptions options;
    options.workspace = make_workspace_options(context, actor);
    options.fact_prefix = options_.fact_prefix.empty()
        ? "scene3d.device_backend"
        : options_.fact_prefix;
    options.module_record_key = options_.module_record_key.empty()
        ? "scene3d.device_backend"
        : options_.module_record_key;
    options.module_name = options_.module_name.empty()
        ? "scene3d"
        : options_.module_name;
    options.component_name = options_.component_name.empty()
        ? "device_backend"
        : options_.component_name;
    options.module_required = options_.module_required;
    options.write_workspace_entry = write_workspace_entry;
    options.update_session_facts = update_session_facts;
    options.update_module_record = update_module_record;
    return options;
}

render::DeviceBackendProductionSyncOptions DeviceBackendProductionSession::make_quiet_sync_options(
    const DeviceBackendBindingContext& context,
    std::string_view actor) const {
    return make_sync_options(context, actor, false, false, false);
}

render::DeviceBackendScene3DBindingRequest DeviceBackendProductionSession::resolve_binding_request(
    const DeviceBackendWorkflowRequest& request) const {
    auto binding = request.binding;
    binding.actor = normalize_actor(binding.actor.empty() ? request.actor : binding.actor);
    if (binding.summary.empty()) {
        binding.summary = request.summary;
    }
    if (request.kind == DeviceBackendWorkflowKind::BatchSubmission) {
        binding.background_batch = true;
    }
    return binding;
}

Result<void> DeviceBackendProductionSession::restore_workflow_baseline(
    const DeviceBackendWorkflowSession& session,
    std::string_view) const {
    if (!session.baseline_document.has_value()) {
        return {};
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }
    return document_result.value()->restore_snapshot(
        *session.baseline_document,
        true,
        true);
}

std::vector<render::DeviceBackendAuditEntry> DeviceBackendProductionSession::collect_audit_since(
    i64 baseline_audit_count) const {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return {};
    }

    const auto& audit_log = document_result.value()->audit_log();
    if (baseline_audit_count <= 0) {
        return audit_log;
    }
    if (baseline_audit_count >= static_cast<i64>(audit_log.size())) {
        return {};
    }
    return {
        audit_log.begin() + baseline_audit_count,
        audit_log.end(),
    };
}

std::string DeviceBackendProductionSession::default_binding_key(
    const render::DeviceBackendDocument& document) const {
    const std::string prefix = options_.binding_key_prefix.empty()
        ? "scene3d.device_backend"
        : options_.binding_key_prefix;
    return prefix + "." + document.id().to_string();
}

core::ModuleAssemblyState DeviceBackendProductionSession::module_state_from_health(
    render::DeviceBackendGovernanceHealth health) {
    switch (health) {
        case render::DeviceBackendGovernanceHealth::Nominal:
            return core::ModuleAssemblyState::Ready;
        case render::DeviceBackendGovernanceHealth::AttentionNeeded:
            return core::ModuleAssemblyState::Degraded;
        case render::DeviceBackendGovernanceHealth::Blocked:
            return core::ModuleAssemblyState::Failed;
        case render::DeviceBackendGovernanceHealth::Unknown:
        default:
            return core::ModuleAssemblyState::Planned;
    }
}

std::string DeviceBackendProductionSession::make_summary(const DeviceBackendProductionState& state) {
    const std::string profile_name = state.profile.has_value()
        ? state.profile->name
        : std::string("Scene3D Device Backend");
    const std::string backend_name = state.active_selection.has_value()
        ? std::string(gpu_backend_name(state.active_selection->backend))
        : (state.workspace.has_value() ? state.workspace->active_backend : std::string{});
    const bool has_active_selection =
        state.active_selection.has_value()
        || (state.workspace.has_value() && state.workspace->has_active_selection);
    const StableId active_selection_id = state.active_selection.has_value()
        ? state.active_selection->selection_id
        : (state.workspace.has_value() ? state.workspace->active_selection_id : StableId{});
    const bool active_selection_degraded = state.active_selection.has_value()
        ? state.active_selection->degraded
        : (state.workspace.has_value() && state.workspace->active_selection_degraded);
    const bool active_selection_validated = state.active_selection.has_value()
        ? state.active_selection->validated
        : (state.workspace.has_value() && state.workspace->active_selection_validated);
    const i64 active_selection_revision = state.active_selection.has_value()
        ? state.active_selection->revision
        : (state.workspace.has_value() ? state.workspace->active_selection_revision : 0);
    const std::string active_selection_rationale = state.active_selection.has_value()
        ? state.active_selection->rationale
        : (state.workspace.has_value() ? state.workspace->active_selection_rationale : std::string{});
    const std::string health_name =
        render::device_backend_governance_health_name(resolve_health(state));
    const i64 profile_count = state.workspace.has_value() ? state.workspace->profile_count : 0;
    const i64 pending_task_count = state.production.has_value()
        ? static_cast<i64>(state.production->pending_tasks.size())
        : 0;

    std::string summary =
        profile_name + " [" + std::string(module_state_name(state.module_state)) + "]";
    summary += " profiles=" + std::to_string(profile_count);
    summary += " health=" + health_name;
    if (!backend_name.empty()) {
        summary += " backend=" + backend_name;
    }
    summary += active_selection_summary_suffix(
        active_selection_id,
        has_active_selection,
        active_selection_degraded,
        active_selection_validated,
        active_selection_revision,
        active_selection_rationale);
    if (pending_task_count > 0) {
        summary += " pending_tasks=" + std::to_string(pending_task_count);
    }
    return summary;
}

std::string DeviceBackendProductionSession::normalize_actor(std::string_view actor) {
    return actor.empty() ? "system" : std::string(actor);
}

std::string DeviceBackendProductionSession::default_workflow_key(DeviceBackendWorkflowKind kind) {
    return "scene3d.device_backend." + std::string(device_backend_workflow_kind_name(kind));
}

i64 DeviceBackendProductionSession::now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(
        system_clock::now().time_since_epoch()).count();
}

std::string DeviceBackendProductionSession::default_session_fact_prefix() const {
    return default_fact_prefix(options_);
}

std::optional<DeviceBackendWorkflowCommitReport>
DeviceBackendProductionSession::restore_last_commit_report_from_session_facts() const {
    return restore_workflow_commit_report_from_facts(
        lifecycle(),
        default_session_fact_prefix(),
        options_);
}

void DeviceBackendProductionSession::ensure_last_commit_report_loaded() const {
    if (last_commit_report_.has_value()) {
        return;
    }
    last_commit_report_ = restore_last_commit_report_from_session_facts();
}

DeviceBackendWorkspaceEntryView DeviceBackendProductionSession::describe_workspace_entry(
    DeviceBackendBindingContext context) const {
    DeviceBackendWorkspaceEntryView view;

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return view;
    }

    auto descriptor = render::DeviceBackendWorkspaceBridge::describe_document(
        *document_result.value(),
        make_workspace_options(context, {}));
    if (!descriptor.ok()) {
        return view;
    }

    auto descriptor_value = descriptor.value();
    descriptor_value.modified = context.modified.value_or(descriptor_value.modified);
    descriptor_value.restore_on_launch =
        context.restore_on_launch.value_or(descriptor_value.restore_on_launch);

    auto metadata_json =
        render::DeviceBackendWorkspaceBridge::serialize_descriptor_json(descriptor_value);

    view.entry_id = descriptor_value.document_id.raw();
    view.binding_key = descriptor_value.binding_key;
    view.surface = descriptor_value.surface;
    view.kind = descriptor_value.kind;
    view.display_name = descriptor_value.display_name;
    view.primary_path = descriptor_value.primary_path;
    view.recovery_path = descriptor_value.recovery_path;
    view.modified = descriptor_value.modified;
    view.restore_on_launch = descriptor_value.restore_on_launch;
    view.profile_count = static_cast<i32>(descriptor_value.profile_count);
    view.draft_count = static_cast<i32>(descriptor_value.draft_count);
    view.pending_task_count = static_cast<i32>(descriptor_value.pending_task_count);
    view.running_task_count = static_cast<i32>(descriptor_value.running_task_count);
    view.completed_task_count = static_cast<i32>(descriptor_value.completed_task_count);
    view.failed_task_count = static_cast<i32>(descriptor_value.failed_task_count);
    view.cancelled_task_count = static_cast<i32>(descriptor_value.cancelled_task_count);
    view.background_tasks_idle = descriptor_value.background_tasks_idle;
    view.bridge_count = static_cast<i32>(descriptor_value.bridge_count);
    view.version_count = static_cast<i32>(descriptor_value.version_count);
    view.audit_count = static_cast<i32>(descriptor_value.audit_count);
    view.recovery_point_count = static_cast<i32>(descriptor_value.recovery_point_count);
    view.batch_count = static_cast<i32>(descriptor_value.batch_count);
    view.latest_batch_id = descriptor_value.latest_batch_id;
    view.latest_batch_name = descriptor_value.latest_batch_name;
    view.latest_batch_state = descriptor_value.latest_batch_state;
    view.latest_batch_task_id = descriptor_value.latest_batch_task_id;
    view.latest_batch_task = descriptor_value.latest_batch_task;
    view.latest_diagnostics_task_id = descriptor_value.latest_diagnostics_task_id;
    view.latest_diagnostics_task_name = descriptor_value.latest_diagnostics_task_name;
    view.latest_diagnostics_task_state = descriptor_value.latest_diagnostics_task_state;
    view.latest_diagnostics_task = descriptor_value.latest_diagnostics_task;
    view.latest_recovery_task_id = descriptor_value.latest_recovery_task_id;
    view.latest_recovery_task_name = descriptor_value.latest_recovery_task_name;
    view.latest_recovery_task_state = descriptor_value.latest_recovery_task_state;
    view.latest_recovery_task = descriptor_value.latest_recovery_task;
    view.latest_task_id = descriptor_value.latest_task_id;
    view.latest_task_name = descriptor_value.latest_task_name;
    view.latest_task_state = descriptor_value.latest_task_state;
    view.latest_task = descriptor_value.latest_task;
    view.active_profile_id = descriptor_value.active_profile_id;
    view.active_selection_id = descriptor_value.active_selection_id;
    view.active_backend = descriptor_value.active_backend;
    view.active_device_name = descriptor_value.active_device_name;
    view.active_selection_degraded = descriptor_value.active_selection_degraded;
    view.has_active_selection = descriptor_value.has_active_selection;
    view.active_selection_validated = descriptor_value.active_selection_validated;
    view.active_selection_revision = descriptor_value.active_selection_revision;
    view.active_selection_timestamp = descriptor_value.active_selection_timestamp;
    view.active_selection_rationale = descriptor_value.active_selection_rationale;
    view.governance_health = descriptor_value.governance_health;
    view.lifecycle_bound = descriptor_value.lifecycle_bound;
    view.diagnostics_available = descriptor_value.diagnostics_available;
    view.diagnostics_healthy = descriptor_value.diagnostics_healthy;
    view.recovery_points_available = descriptor_value.recovery_points_available;
    view.batch_ready = descriptor_value.batch_ready;
    view.warning_count = static_cast<i32>(descriptor_value.warnings.size());
    view.blocker_count = static_cast<i32>(descriptor_value.blockers.size());
    view.module_state = module_state_from_workspace_descriptor(descriptor_value);
    view.summary = make_workspace_summary(descriptor_value, view.module_state);
    view.project_ids = descriptor_value.project_ids;
    view.timeline_ids = descriptor_value.timeline_ids;
    view.history_ids = descriptor_value.history_ids;
    view.delivery_ids = descriptor_value.delivery_ids;
    view.last_workflow_view = describe_last_commit_report();
    view.descriptor = std::move(descriptor_value);
    view.metadata_json = metadata_json.ok() ? metadata_json.value() : std::string{};
    auto* lifecycle_kernel = lifecycle();
    if (lifecycle_kernel != nullptr && !view.binding_key.empty()) {
        if (const auto existing = lifecycle_kernel->workspace_entry(view.binding_key);
            existing.has_value()) {
            view.metadata_corrected = existing->metadata_json != view.metadata_json;
            view.metadata_migrated =
                existing->metadata_json.empty() || view.metadata_corrected;
        }
    }
    return view;
}

Result<DeviceBackendWorkspaceEntryView>
DeviceBackendProductionSession::refresh_workspace_entry_view(
    DeviceBackendBindingContext context,
    DeviceBackendWorkflowRefreshOptions options) {
    if (last_commit_report_.has_value()) {
        auto refreshed =
            refresh_last_commit_report(make_quiet_workflow_refresh_options(std::move(options)));
        if (!refreshed.ok()) {
            return refreshed.error();
        }
    }
    return describe_workspace_entry(std::move(context));
}

Result<void> DeviceBackendProductionSession::sync_workspace_entry(
    DeviceBackendBindingContext context,
    std::string_view actor,
    bool update_session_facts,
    bool publish_module_record) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    const auto options = make_workspace_options(context, actor);
    if (has_persistable_workspace_target(options)) {
        HOLA_TRY(render::DeviceBackendWorkspaceBridge::persist_workspace(
            *document_result.value(),
            options));
    }

    auto* lifecycle_kernel = lifecycle();
    if (lifecycle_kernel != nullptr) {
        auto entry = render::DeviceBackendWorkspaceBridge::make_workspace_entry(
            *document_result.value(),
            options);
        if (!entry.ok()) {
            return entry.error();
        }

        if (context.modified.has_value()) {
            entry.value().modified = *context.modified;
        }
        if (context.restore_on_launch.has_value()) {
            entry.value().restore_on_launch = *context.restore_on_launch;
        }
        if (context.modified.has_value() || context.restore_on_launch.has_value()) {
            auto descriptor = render::DeviceBackendWorkspaceBridge::deserialize_descriptor_json(
                entry.value().metadata_json);
            if (!descriptor.ok()) {
                return descriptor.error();
            }
            if (context.modified.has_value()) {
                descriptor.value().modified = *context.modified;
            }
            if (context.restore_on_launch.has_value()) {
                descriptor.value().restore_on_launch = *context.restore_on_launch;
            }

            auto metadata_json = render::DeviceBackendWorkspaceBridge::serialize_descriptor_json(
                descriptor.value());
            if (!metadata_json.ok()) {
                return metadata_json.error();
            }
            entry.value().metadata_json = std::move(metadata_json.value());
        }

        HOLA_TRY(lifecycle_kernel->upsert_workspace_entry(std::move(entry.value())));
    }

    if (update_session_facts) {
        HOLA_TRY(sync_session_facts({}, {}, context));
    }
    if (publish_module_record) {
        auto published = publish_state({}, {}, options_.module_required, context);
        if (!published.ok()) {
            return published.error();
        }
    }

    auto view = refresh_workspace_entry_view(std::move(context));
    if (!view.ok()) {
        return view.error();
    }
    on_workspace_synced.emit(view.value());
    return {};
}

Result<void> DeviceBackendProductionSession::persist_workspace(
    DeviceBackendBindingContext context,
    std::string_view actor) const {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    const auto options = make_workspace_options(context, actor);
    if (!has_persistable_workspace_target(options)) {
        return Status::invalid_argument(
            "Scene3D device backend workspace persistence requires a readable primary or recovery file path",
            std::string(kDomain));
    }

    return render::DeviceBackendWorkspaceBridge::persist_workspace(
        *document_result.value(),
        options);
}

Result<void> DeviceBackendProductionSession::process_background_tasks(
    CancelTokenPtr cancel,
    DeviceBackendBindingContext context,
    std::string_view actor,
    bool update_session_facts,
    bool publish_module_record) {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }

    HOLA_TRY(coordinator_result.value()->process_background_tasks(
        std::move(cancel),
        make_quiet_sync_options(context, actor)));
    return sync_workspace_entry(
        std::move(context),
        actor,
        update_session_facts,
        publish_module_record);
}

Result<render::DeviceBackendTaskId> DeviceBackendProductionSession::enqueue_diagnostics(
    StableId profile_id,
    bool deep_probe,
    DeviceBackendBindingContext context,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<render::DeviceBackendDiagnostics> sink) {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    const StableId resolved_profile_id = resolve_profile_id(*document_result.value(), profile_id);
    if (resolved_profile_id.is_nil()) {
        return Status::not_found(
            "Scene3D device backend profile not found",
            std::string(kDomain));
    }

    return coordinator_result.value()->enqueue_diagnostics(
        resolved_profile_id,
        deep_probe,
        actor,
        summary,
        std::move(sink),
        make_sync_options(
            context,
            actor,
            options_.auto_sync_workspace_entry,
            options_.auto_sync_session_facts,
            options_.auto_publish_module_record));
}

Result<render::DeviceBackendTaskId> DeviceBackendProductionSession::enqueue_recovery(
    StableId profile_id,
    DeviceBackendBindingContext context,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<render::DeviceBackendSelection> sink) {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    const StableId resolved_profile_id = resolve_profile_id(*document_result.value(), profile_id);
    if (resolved_profile_id.is_nil()) {
        return Status::not_found(
            "Scene3D device backend profile not found",
            std::string(kDomain));
    }

    return coordinator_result.value()->enqueue_recovery(
        resolved_profile_id,
        actor,
        summary,
        std::move(sink),
        make_sync_options(
            context,
            actor,
            options_.auto_sync_workspace_entry,
            options_.auto_sync_session_facts,
            options_.auto_publish_module_record));
}

Result<render::DeviceBackendTaskId> DeviceBackendProductionSession::enqueue_batch(
    const render::DeviceBackendBatchRequest& request,
    DeviceBackendBindingContext context,
    std::string_view actor,
    std::string_view summary,
    std::shared_ptr<render::DeviceBackendBatchRecord> sink) {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }

    return coordinator_result.value()->enqueue_batch(
        request,
        actor,
        summary,
        std::move(sink),
        make_sync_options(
            context,
            actor,
            options_.auto_sync_workspace_entry,
            options_.auto_sync_session_facts,
            options_.auto_publish_module_record));
}

std::optional<render::DeviceBackendBatchRecord> DeviceBackendProductionSession::batch_record(
    const StableId& batch_id) const {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return {};
    }
    return coordinator_result.value()->batch_record(batch_id);
}

std::optional<render::DeviceBackendBackgroundTask> DeviceBackendProductionSession::background_task(
    const render::DeviceBackendTaskId& task_id) const {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return {};
    }
    return coordinator_result.value()->background_task(task_id);
}

Result<void> DeviceBackendProductionSession::remove_workspace_entry(std::string_view binding_key) {
    auto* lifecycle_kernel = lifecycle();
    if (lifecycle_kernel == nullptr) {
        return {};
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    const std::string resolved_key = binding_key.empty()
        ? default_binding_key(*document_result.value())
        : std::string(binding_key);
    if (resolved_key.empty()) {
        return {};
    }
    return lifecycle_kernel->remove_workspace_entry(resolved_key);
}

Result<DeviceBackendProductionState> DeviceBackendProductionSession::snapshot(
    StableId profile_id,
    bool refresh_diagnostics,
    bool deep_probe,
    DeviceBackendBindingContext context) const {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }

    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    auto* coordinator = coordinator_result.value();
    auto* document = document_result.value();
    const StableId resolved_profile_id = resolve_profile_id(*document, profile_id);

    if (refresh_diagnostics && !resolved_profile_id.is_nil()) {
        auto diagnostics = coordinator->diagnose_profile(
            resolved_profile_id,
            deep_probe,
            {},
            "scene3d production state refresh",
            make_quiet_sync_options(context, {}));
        if (!diagnostics.ok()) {
            return diagnostics.error();
        }
    }

    DeviceBackendProductionState state;
    state.profile_id = resolved_profile_id;
    state.document_id = document->id();
    state.workspace_id = document->workspace_id();

    auto workspace = render::DeviceBackendWorkspaceBridge::describe_document(
        *document,
        make_workspace_options(context, {}));
    if (!workspace.ok()) {
        return workspace.error();
    }
    state.workspace = workspace.value();

    auto production = coordinator->snapshot(make_quiet_sync_options(context, {}));
    if (!production.ok()) {
        return production.error();
    }
    state.production = production.value();

    const auto document_snapshot = document->snapshot();
    if (document_snapshot.workspace.active_selection.has_value()) {
        if (resolved_profile_id.is_nil()
            || document_snapshot.workspace.active_selection->profile_id == resolved_profile_id) {
            state.active_selection = document_snapshot.workspace.active_selection;
        }
    }

    if (!resolved_profile_id.is_nil()) {
        state.profile = document->profile(resolved_profile_id);
        if (!state.profile.has_value()) {
            return Status::not_found(
                "Scene3D device backend profile not found",
                std::string(kDomain));
        }

        state.draft = document->draft(resolved_profile_id);
        state.active_version = document->active_version(resolved_profile_id);
        state.lifecycle_route = document->lifecycle_route(resolved_profile_id);
        state.bridges = document->bridges(resolved_profile_id);

        auto governance = document->governance_report(
            resolved_profile_id,
            false,
            deep_probe);
        if (!governance.ok()) {
            return governance.error();
        }
        state.governance = governance.value();
    }

    state.module_state = module_state_from_health(resolve_health(state));
    if (state.workspace.has_value() && state.workspace->profile_count == 0) {
        state.module_state = core::ModuleAssemblyState::Planned;
    } else if (state.production.has_value()) {
        if (!state.production->failed_tasks.empty()) {
            state.module_state = core::ModuleAssemblyState::Failed;
        } else if (!state.production->pending_tasks.empty()) {
            state.module_state = core::ModuleAssemblyState::Starting;
        } else if (!state.production->cancelled_tasks.empty()
                   && state.module_state == core::ModuleAssemblyState::Ready) {
            state.module_state = core::ModuleAssemblyState::Degraded;
        } else if (state.module_state == core::ModuleAssemblyState::Ready
                   && !state.production->workspace.has_active_selection) {
            state.module_state = core::ModuleAssemblyState::Degraded;
        }
    }

    state.summary = make_summary(state);
    state.status = {};
    return state;
}

Result<DeviceBackendProductionState> DeviceBackendProductionSession::publish_state(
    StableId profile_id,
    std::string_view detail,
    bool required,
    DeviceBackendBindingContext context) {
    auto state = snapshot(profile_id, false, true, std::move(context));
    if (!state.ok()) {
        return state.error();
    }

    auto* lifecycle_kernel = lifecycle();
    if (lifecycle_kernel != nullptr) {
        core::ModuleAssemblyRecord record;
        record.key = options_.module_record_key.empty()
            ? "scene3d.device_backend"
            : options_.module_record_key;
        record.module = options_.module_name.empty()
            ? "scene3d"
            : options_.module_name;
        record.component = options_.component_name.empty()
            ? "device_backend"
            : options_.component_name;
        record.state = state.value().module_state;
        record.required = required || options_.module_required;
        record.detail = detail.empty()
            ? state.value().summary
            : std::string(detail) + " | " + state.value().summary;
        HOLA_TRY(lifecycle_kernel->upsert_module_record(std::move(record)));
    }

    on_state_published.emit(state.value());
    return state.value();
}

Result<void> DeviceBackendProductionSession::sync_session_facts(
    StableId profile_id,
    std::string_view fact_prefix,
    DeviceBackendBindingContext context) {
    auto* lifecycle_kernel = lifecycle();
    if (lifecycle_kernel == nullptr) {
        return {};
    }

    if (last_commit_report_.has_value()) {
        auto refreshed = refresh_last_commit_report(make_quiet_workflow_refresh_options());
        if (!refreshed.ok()) {
            return refreshed.error();
        }
    }

    auto state = snapshot(profile_id, false, true, context);
    if (!state.ok()) {
        return state.error();
    }

    const auto view = describe_workspace_entry(context);
    const std::string prefix = fact_prefix.empty()
        ? (options_.fact_prefix.empty() ? "scene3d.device_backend" : options_.fact_prefix)
        : std::string(fact_prefix);

    const StableId fact_profile_id =
        !state.value().profile_id.is_nil()
        ? state.value().profile_id
        : view.active_profile_id;
    const StableId route_project_id = state.value().lifecycle_route.has_value()
        ? state.value().lifecycle_route->project.object_id
        : StableId{};
    const StableId route_timeline_id = state.value().lifecycle_route.has_value()
        ? state.value().lifecycle_route->timeline.object_id
        : StableId{};
    const StableId route_history_id = state.value().lifecycle_route.has_value()
        ? state.value().lifecycle_route->history.object_id
        : StableId{};
    const StableId route_delivery_id = state.value().lifecycle_route.has_value()
        ? state.value().lifecycle_route->delivery.object_id
        : StableId{};
    const StableId intent_project_id = state.value().profile.has_value()
        ? state.value().profile->intent.project_id
        : StableId{};
    const StableId intent_timeline_id = state.value().profile.has_value()
        ? state.value().profile->intent.timeline_id
        : StableId{};
    const StableId intent_history_id = state.value().profile.has_value()
        ? state.value().profile->intent.history_id
        : StableId{};
    const StableId intent_delivery_id = state.value().profile.has_value()
        ? state.value().profile->intent.delivery_id
        : StableId{};
    const StableId fact_project_id =
        first_non_nil_id(route_project_id, intent_project_id, view.project_ids);
    const StableId fact_timeline_id =
        first_non_nil_id(route_timeline_id, intent_timeline_id, view.timeline_ids);
    const StableId fact_history_id =
        first_non_nil_id(route_history_id, intent_history_id, view.history_ids);
    const StableId fact_delivery_id =
        first_non_nil_id(route_delivery_id, intent_delivery_id, view.delivery_ids);

    const std::string profile_name = state.value().profile.has_value()
        ? state.value().profile->name
        : std::string{};
    const std::string backend_name = state.value().active_selection.has_value()
        ? std::string(gpu_backend_name(state.value().active_selection->backend))
        : view.active_backend;
    const std::string device_name = state.value().active_selection.has_value()
        ? state.value().active_selection->device_name
        : view.active_device_name;
    const bool has_active_selection =
        state.value().active_selection.has_value() || view.has_active_selection;
    const StableId active_selection_id = state.value().active_selection.has_value()
        ? state.value().active_selection->selection_id
        : view.active_selection_id;
    const bool active_selection_degraded = state.value().active_selection.has_value()
        ? state.value().active_selection->degraded
        : view.active_selection_degraded;
    const bool active_selection_validated = state.value().active_selection.has_value()
        ? state.value().active_selection->validated
        : view.active_selection_validated;
    const i64 active_selection_revision = state.value().active_selection.has_value()
        ? state.value().active_selection->revision
        : view.active_selection_revision;
    const i64 active_selection_timestamp = state.value().active_selection.has_value()
        ? state.value().active_selection->timestamp
        : view.active_selection_timestamp;
    const std::string active_selection_rationale = state.value().active_selection.has_value()
        ? state.value().active_selection->rationale
        : view.active_selection_rationale;
    const auto governance_health = resolve_health(state.value());
    const bool lifecycle_bound =
        state.value().lifecycle_route.has_value()
        ? (state.value().lifecycle_route->is_bound() && state.value().lifecycle_route->validate().ok())
        : view.lifecycle_bound;
    const bool diagnostics_available =
        state.value().governance.has_value()
        ? state.value().governance->diagnostics_available
        : view.diagnostics_available;
    const bool diagnostics_healthy =
        state.value().governance.has_value()
        ? state.value().governance->diagnostics_healthy
        : view.diagnostics_healthy;
    auto serialize_task = [&](const std::optional<render::DeviceBackendBackgroundTask>& task) {
        if (!task.has_value()) {
            return std::string{};
        }
        JsonWriter writer;
        write_background_task_summary(writer, *task);
        return writer.to_string();
    };
    auto serialize_batch_record = [&](const std::optional<render::DeviceBackendBatchRecord>& record) {
        if (!record.has_value()) {
            return std::string{};
        }
        JsonWriter writer;
        write_batch_record_summary(writer, *record);
        return writer.to_string();
    };
    auto serialize_status = [&](const Status& status) {
        JsonWriter writer;
        write_status_object(writer, status);
        return writer.to_string();
    };
    auto serialize_state = [&](const DeviceBackendProductionState& workflow_state) {
        auto json = serialize_device_backend_production_state_json(workflow_state);
        return json.ok() ? std::move(json.value()) : std::string{};
    };
    auto serialize_workflow_report = [&](const DeviceBackendWorkflowCommitReport& workflow_report) {
        auto json = serialize_device_backend_workflow_commit_report_json(workflow_report);
        return json.ok() ? std::move(json.value()) : std::string{};
    };
    auto serialize_workflow_view = [&](const DeviceBackendWorkflowReportView& workflow_view) {
        auto json = serialize_device_backend_workflow_report_view_json(workflow_view);
        return json.ok() ? std::move(json.value()) : std::string{};
    };
    const DeviceBackendWorkflowCommitReport* workflow_report =
        last_commit_report_.has_value() ? &*last_commit_report_ : nullptr;
    const auto workflow_view = describe_last_commit_report();
    const DeviceBackendWorkflowReportView* workflow_view_value =
        workflow_view.has_value() ? &*workflow_view : nullptr;
    auto set_fact = [&](std::string_view suffix, std::string value) {
        lifecycle_kernel->set_session_fact(prefix + "." + std::string(suffix), value);
    };

    set_fact("document_id", state.value().document_id.to_string());
    set_fact("workspace_id", state.value().workspace_id.to_string());
    set_fact("binding_key", view.binding_key);
    set_fact("surface", view.surface);
    set_fact("kind", view.kind);
    set_fact("display_name", view.display_name);
    set_fact("primary_path", view.primary_path);
    set_fact("recovery_path", view.recovery_path);
    set_fact("profile_count", std::to_string(view.profile_count));
    set_fact("draft_count", std::to_string(view.draft_count));
    set_fact("pending_task_count", std::to_string(view.pending_task_count));
    set_fact("running_task_count", std::to_string(view.running_task_count));
    set_fact("completed_task_count", std::to_string(view.completed_task_count));
    set_fact("failed_task_count", std::to_string(view.failed_task_count));
    set_fact("cancelled_task_count", std::to_string(view.cancelled_task_count));
    set_fact("background_tasks_idle", bool_text(view.background_tasks_idle));
    set_fact("bridge_count", std::to_string(view.bridge_count));
    set_fact("version_count", std::to_string(view.version_count));
    set_fact("audit_count", std::to_string(view.audit_count));
    set_fact("recovery_point_count", std::to_string(view.recovery_point_count));
    set_fact("batch_count", std::to_string(view.batch_count));
    set_fact("latest_batch_id", view.latest_batch_id.to_string());
    set_fact("latest_batch_name", view.latest_batch_name);
    set_fact("latest_batch_state", view.latest_batch_state);
    set_fact(
        "latest_batch_task_id",
        view.latest_batch_task_id.has_value()
            ? view.latest_batch_task_id->to_string()
            : std::string{});
    set_fact(
        "latest_batch_task_name",
        view.latest_batch_task.has_value() ? view.latest_batch_task->name : std::string{});
    set_fact(
        "latest_batch_task_state",
        view.latest_batch_task.has_value()
            ? std::string(render::device_backend_task_state_name(view.latest_batch_task->state))
            : std::string{});
    set_fact("latest_batch_task_json", serialize_task(view.latest_batch_task));
    set_fact(
        "latest_diagnostics_task_id",
        view.latest_diagnostics_task_id.has_value()
            ? view.latest_diagnostics_task_id->to_string()
            : std::string{});
    set_fact("latest_diagnostics_task_name", view.latest_diagnostics_task_name);
    set_fact("latest_diagnostics_task_state", view.latest_diagnostics_task_state);
    set_fact("latest_diagnostics_task_json", serialize_task(view.latest_diagnostics_task));
    set_fact(
        "latest_recovery_task_id",
        view.latest_recovery_task_id.has_value()
            ? view.latest_recovery_task_id->to_string()
            : std::string{});
    set_fact("latest_recovery_task_name", view.latest_recovery_task_name);
    set_fact("latest_recovery_task_state", view.latest_recovery_task_state);
    set_fact("latest_recovery_task_json", serialize_task(view.latest_recovery_task));
    set_fact(
        "latest_task_id",
        view.latest_task_id.has_value() ? view.latest_task_id->to_string() : std::string{});
    set_fact("latest_task_name", view.latest_task_name);
    set_fact("latest_task_state", view.latest_task_state);
    set_fact("latest_task_json", serialize_task(view.latest_task));
    set_fact("workspace_modified", bool_text(view.modified));
    set_fact("restore_on_launch", bool_text(view.restore_on_launch));
    set_fact("has_active_selection", bool_text(has_active_selection));
    set_fact("active_selection_id", active_selection_id.to_string());
    set_fact("active_selection_degraded", bool_text(active_selection_degraded));
    set_fact("active_selection_validated", bool_text(active_selection_validated));
    set_fact("active_selection_revision", std::to_string(active_selection_revision));
    set_fact("active_selection_timestamp", std::to_string(active_selection_timestamp));
    set_fact("active_selection_rationale", active_selection_rationale);
    set_fact("active_profile_id", view.active_profile_id.to_string());
    set_fact("profile_id", fact_profile_id.to_string());
    set_fact("profile_name", profile_name);
    set_fact("project_id", fact_project_id.to_string());
    set_fact("timeline_id", fact_timeline_id.to_string());
    set_fact("history_id", fact_history_id.to_string());
    set_fact("delivery_id", fact_delivery_id.to_string());
    set_fact("route_project_id", route_project_id.to_string());
    set_fact("route_timeline_id", route_timeline_id.to_string());
    set_fact("route_history_id", route_history_id.to_string());
    set_fact("route_delivery_id", route_delivery_id.to_string());
    set_fact("project_ids", join_stable_ids(view.project_ids));
    set_fact("timeline_ids", join_stable_ids(view.timeline_ids));
    set_fact("history_ids", join_stable_ids(view.history_ids));
    set_fact("delivery_ids", join_stable_ids(view.delivery_ids));
    set_fact("module_state", module_state_name(state.value().module_state));
    set_fact("summary", state.value().summary);
    set_fact("governance_health", render::device_backend_governance_health_name(governance_health));
    set_fact("active_backend", backend_name);
    set_fact("active_device_name", device_name);
    set_fact("lifecycle_bound", bool_text(lifecycle_bound));
    set_fact("diagnostics_available", bool_text(diagnostics_available));
    set_fact("diagnostics_healthy", bool_text(diagnostics_healthy));
    set_fact("recovery_points_available", bool_text(view.recovery_points_available));
    set_fact("batch_ready", bool_text(view.batch_ready));
    set_fact("warning_count", std::to_string(view.warning_count));
    set_fact("blocker_count", std::to_string(view.blocker_count));
    set_fact("metadata_corrected", bool_text(view.metadata_corrected));
    set_fact("metadata_migrated", bool_text(view.metadata_migrated));
    set_fact("last_workflow_available", bool_text(workflow_report != nullptr));
    set_fact(
        "last_workflow_id",
        workflow_report != nullptr ? workflow_report->workflow_id.to_string() : std::string{});
    set_fact(
        "last_workflow_profile_id",
        workflow_report != nullptr ? workflow_report->profile_id.to_string() : std::string{});
    set_fact(
        "last_workflow_key",
        workflow_report != nullptr ? workflow_report->workflow_key : std::string{});
    set_fact(
        "last_workflow_actor",
        workflow_report != nullptr ? workflow_report->actor : std::string{});
    set_fact(
        "last_workflow_kind",
        workflow_report != nullptr
            ? std::to_string(static_cast<i64>(workflow_report->kind))
            : std::string{});
    set_fact(
        "last_workflow_kind_name",
        workflow_report != nullptr
            ? std::string(device_backend_workflow_kind_name(workflow_report->kind))
            : std::string{});
    set_fact(
        "last_workflow_started_at_ms",
        workflow_report != nullptr
            ? std::to_string(workflow_report->started_at_ms)
            : std::string{});
    set_fact(
        "last_workflow_finished_at_ms",
        workflow_report != nullptr
            ? std::to_string(workflow_report->finished_at_ms)
            : std::string{});
    set_fact(
        "last_workflow_summary",
        workflow_view_value != nullptr
            ? workflow_view_value->summary
            : std::string{});
    set_fact(
        "last_workflow_fact_prefix",
        workflow_report != nullptr ? workflow_report->fact_prefix : std::string{});
    set_fact(
        "last_workflow_workspace_binding_key",
        workflow_report != nullptr ? workflow_report->workspace.binding_key : std::string{});
    set_fact(
        "last_workflow_workspace_surface",
        workflow_report != nullptr ? workflow_report->workspace.surface : std::string{});
    set_fact(
        "last_workflow_workspace_kind",
        workflow_report != nullptr ? workflow_report->workspace.kind : std::string{});
    set_fact(
        "last_workflow_workspace_primary_path",
        workflow_report != nullptr ? workflow_report->workspace.primary_path : std::string{});
    set_fact(
        "last_workflow_workspace_recovery_path",
        workflow_report != nullptr ? workflow_report->workspace.recovery_path : std::string{});
    set_fact(
        "last_workflow_workspace_display_name",
        workflow_report != nullptr ? workflow_report->workspace.display_name : std::string{});
    set_fact(
        "last_workflow_status_ok",
        workflow_report != nullptr ? bool_text(workflow_report->status.ok()) : std::string{});
    set_fact(
        "last_workflow_status_code_name",
        workflow_report != nullptr
            ? std::string(status_code_name(workflow_report->status.code()))
            : std::string{});
    set_fact(
        "last_workflow_status_domain",
        workflow_report != nullptr ? workflow_report->status.domain() : std::string{});
    set_fact(
        "last_workflow_status_message",
        workflow_report != nullptr ? workflow_report->status.message() : std::string{});
    set_fact(
        "last_workflow_status_json",
        workflow_report != nullptr ? serialize_status(workflow_report->status) : std::string{});
    set_fact(
        "last_workflow_rollback_status_ok",
        workflow_report != nullptr
            ? bool_text(workflow_report->rollback_status.ok())
            : std::string{});
    set_fact(
        "last_workflow_rollback_status_code_name",
        workflow_report != nullptr
            ? std::string(status_code_name(workflow_report->rollback_status.code()))
            : std::string{});
    set_fact(
        "last_workflow_rollback_status_domain",
        workflow_report != nullptr ? workflow_report->rollback_status.domain() : std::string{});
    set_fact(
        "last_workflow_rollback_status_message",
        workflow_report != nullptr ? workflow_report->rollback_status.message() : std::string{});
    set_fact(
        "last_workflow_rollback_status_json",
        workflow_report != nullptr
            ? serialize_status(workflow_report->rollback_status)
            : std::string{});
    set_fact(
        "last_workflow_processed_background_tasks",
        workflow_report != nullptr
            ? bool_text(workflow_report->processed_background_tasks)
            : std::string{});
    set_fact(
        "last_workflow_sync_workspace_entry_enabled",
        workflow_report != nullptr
            ? bool_text(workflow_report->sync_workspace_entry_enabled)
            : std::string{});
    set_fact(
        "last_workflow_sync_session_facts_enabled",
        workflow_report != nullptr
            ? bool_text(workflow_report->sync_session_facts_enabled)
            : std::string{});
    set_fact(
        "last_workflow_publish_module_record_enabled",
        workflow_report != nullptr
            ? bool_text(workflow_report->publish_module_record_enabled)
            : std::string{});
    set_fact(
        "last_workflow_synced_workspace_entry",
        workflow_report != nullptr
            ? bool_text(workflow_report->synced_workspace_entry)
            : std::string{});
    set_fact(
        "last_workflow_synced_session_facts",
        workflow_report != nullptr
            ? bool_text(workflow_report->synced_session_facts)
            : std::string{});
    set_fact(
        "last_workflow_published_module_record",
        workflow_report != nullptr
            ? bool_text(workflow_report->published_module_record)
            : std::string{});
    set_fact(
        "last_workflow_rollback_attempted",
        workflow_report != nullptr
            ? bool_text(workflow_report->rollback_attempted)
            : std::string{});
    set_fact(
        "last_workflow_rolled_back_on_failure",
        workflow_report != nullptr
            ? bool_text(workflow_report->rolled_back_on_failure)
            : std::string{});
    set_fact(
        "last_workflow_batch_id",
        workflow_report != nullptr ? workflow_report->batch_id.to_string() : std::string{});
    set_fact(
        "last_workflow_batch_task_id",
        workflow_report != nullptr && workflow_report->batch_task_id.has_value()
            ? workflow_report->batch_task_id->to_string()
            : std::string{});
    set_fact(
        "last_workflow_batch_task_name",
        workflow_report != nullptr && workflow_report->batch_task.has_value()
            ? workflow_report->batch_task->name
            : std::string{});
    set_fact(
        "last_workflow_batch_task_state",
        workflow_report != nullptr && workflow_report->batch_task.has_value()
            ? std::string(render::device_backend_task_state_name(
                workflow_report->batch_task->state))
            : std::string{});
    set_fact(
        "last_workflow_batch_task_json",
        workflow_report != nullptr ? serialize_task(workflow_report->batch_task) : std::string{});
    set_fact(
        "last_workflow_batch_record_json",
        workflow_report != nullptr
            ? serialize_batch_record(workflow_report->batch_record)
            : std::string{});
    set_fact(
        "last_workflow_diagnostics_task_id",
        workflow_report != nullptr && workflow_report->diagnostics_task_id.has_value()
            ? workflow_report->diagnostics_task_id->to_string()
            : std::string{});
    set_fact(
        "last_workflow_diagnostics_task_name",
        workflow_report != nullptr && workflow_report->diagnostics_task.has_value()
            ? workflow_report->diagnostics_task->name
            : std::string{});
    set_fact(
        "last_workflow_diagnostics_task_state",
        workflow_report != nullptr && workflow_report->diagnostics_task.has_value()
            ? std::string(render::device_backend_task_state_name(
                workflow_report->diagnostics_task->state))
            : std::string{});
    set_fact(
        "last_workflow_diagnostics_task_json",
        workflow_report != nullptr
            ? serialize_task(workflow_report->diagnostics_task)
            : std::string{});
    set_fact(
        "last_workflow_recovery_task_id",
        workflow_report != nullptr && workflow_report->recovery_task_id.has_value()
            ? workflow_report->recovery_task_id->to_string()
            : std::string{});
    set_fact(
        "last_workflow_recovery_task_name",
        workflow_report != nullptr && workflow_report->recovery_task.has_value()
            ? workflow_report->recovery_task->name
            : std::string{});
    set_fact(
        "last_workflow_recovery_task_state",
        workflow_report != nullptr && workflow_report->recovery_task.has_value()
            ? std::string(render::device_backend_task_state_name(
                workflow_report->recovery_task->state))
            : std::string{});
    set_fact(
        "last_workflow_recovery_task_json",
        workflow_report != nullptr ? serialize_task(workflow_report->recovery_task) : std::string{});
    set_fact(
        "last_workflow_snapshot_summary",
        workflow_view_value != nullptr
            ? workflow_view_value->snapshot_summary
            : std::string{});
    set_fact(
        "last_workflow_module_state",
        workflow_view_value != nullptr
            ? std::to_string(static_cast<i64>(workflow_view_value->module_state))
            : std::string{});
    set_fact(
        "last_workflow_module_state_name",
        workflow_view_value != nullptr
            ? std::string(module_state_name(workflow_view_value->module_state))
            : std::string{});
    set_fact(
        "last_workflow_background_task_count",
        workflow_view_value != nullptr
            ? std::to_string(workflow_view_value->background_task_count)
            : std::string{});
    set_fact(
        "last_workflow_resolved_background_task_count",
        workflow_view_value != nullptr
            ? std::to_string(workflow_view_value->resolved_background_task_count)
            : std::string{});
    set_fact(
        "last_workflow_active_background_task_count",
        workflow_view_value != nullptr
            ? std::to_string(workflow_view_value->active_background_task_count)
            : std::string{});
    set_fact(
        "last_workflow_completed_background_task_count",
        workflow_view_value != nullptr
            ? std::to_string(workflow_view_value->completed_background_task_count)
            : std::string{});
    set_fact(
        "last_workflow_failed_background_task_count",
        workflow_view_value != nullptr
            ? std::to_string(workflow_view_value->failed_background_task_count)
            : std::string{});
    set_fact(
        "last_workflow_cancelled_background_task_count",
        workflow_view_value != nullptr
            ? std::to_string(workflow_view_value->cancelled_background_task_count)
            : std::string{});
    set_fact(
        "last_workflow_background_tasks_resolved",
        workflow_view_value != nullptr
            ? bool_text(workflow_view_value->background_tasks_resolved)
            : std::string{});
    set_fact(
        "last_workflow_has_background_activity",
        workflow_view_value != nullptr
            ? bool_text(workflow_view_value->has_background_activity)
            : std::string{});
    set_fact(
        "last_workflow_has_failed_background_activity",
        workflow_view_value != nullptr
            ? bool_text(workflow_view_value->has_failed_background_activity)
            : std::string{});
    set_fact(
        "last_workflow_background_activity_completed",
        workflow_view_value != nullptr
            ? bool_text(workflow_view_value->background_activity_completed)
            : std::string{});
    set_fact(
        "last_workflow_latest_background_task_id",
        workflow_view_value != nullptr
            && workflow_view_value->latest_background_task_id.has_value()
            ? workflow_view_value->latest_background_task_id->to_string()
            : std::string{});
    set_fact(
        "last_workflow_latest_background_task_name",
        workflow_view_value != nullptr
            ? workflow_view_value->latest_background_task_name
            : std::string{});
    set_fact(
        "last_workflow_latest_background_task_state",
        workflow_view_value != nullptr
            ? workflow_view_value->latest_background_task_state
            : std::string{});
    set_fact(
        "last_workflow_latest_background_task_json",
        workflow_view_value != nullptr
            ? serialize_task(workflow_view_value->latest_background_task)
            : std::string{});
    set_fact(
        "last_workflow_snapshot_json",
        workflow_report != nullptr ? serialize_state(workflow_report->snapshot) : std::string{});
    set_fact(
        "last_workflow_json",
        workflow_report != nullptr
            ? serialize_workflow_report(*workflow_report)
            : std::string{});
    set_fact(
        "last_workflow_view_json",
        workflow_view_value != nullptr
            ? serialize_workflow_view(*workflow_view_value)
            : std::string{});
    return {};
}

Result<void> DeviceBackendProductionSession::export_audit_log(std::string_view path) const {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }
    return coordinator_result.value()->export_audit_log(path);
}

Result<void> DeviceBackendProductionSession::export_recovery_log(std::string_view path) const {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }
    return coordinator_result.value()->export_recovery_log(path);
}

Result<void> DeviceBackendProductionSession::export_snapshot(
    std::string_view path,
    DeviceBackendBindingContext context) const {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }
    return coordinator_result.value()->export_snapshot(
        path,
        make_quiet_sync_options(context, {}));
}

Result<DeviceBackendWorkflowSession> DeviceBackendProductionSession::begin_workflow(
    const DeviceBackendWorkflowRequest& request) {
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    if (request.enqueue_diagnostics_on_commit) {
        if (!request.run_diagnostics_on_commit) {
            return Status::invalid_argument(
                "Queued diagnostics require run_diagnostics_on_commit to be enabled",
                std::string(kDomain));
        }
        if (request.kind == DeviceBackendWorkflowKind::BatchSubmission) {
            return Status::invalid_argument(
                "Batch workflows already route diagnostics through the batch task pipeline",
                std::string(kDomain));
        }
        if (request.auto_recover_on_commit) {
            return Status::invalid_argument(
                "Queued diagnostics cannot be combined with auto recovery on commit",
                std::string(kDomain));
        }
    }
    if (request.enqueue_recovery_on_commit) {
        if (request.kind == DeviceBackendWorkflowKind::BatchSubmission) {
            return Status::invalid_argument(
                "Batch workflows already route recovery through the batch task pipeline",
                std::string(kDomain));
        }
        if (request.auto_recover_on_commit) {
            return Status::invalid_argument(
                "Queued recovery cannot be combined with auto recovery on commit",
                std::string(kDomain));
        }
    }

    auto binding = resolve_binding_request(request);
    if (binding.route.is_bound()) {
        HOLA_TRY(binding.route.validate());
    }

    if (!binding.profile_id.is_nil()
        && !document_result.value()->profile(binding.profile_id).has_value()) {
        return Status::not_found(
            "Scene3D device backend profile not found",
            std::string(kDomain));
    }

    DeviceBackendWorkflowSession session;
    session.workflow_key = request.workflow_key.empty()
        ? default_workflow_key(request.kind)
        : request.workflow_key;
    session.actor = normalize_actor(binding.actor.empty() ? request.actor : binding.actor);
    session.kind = request.kind;
    session.non_destructive = request.non_destructive;
    session.validate_before_commit = request.validate_before_commit;
    session.activate_on_commit = request.activate_on_commit;
    session.run_diagnostics_on_commit = request.run_diagnostics_on_commit;
    session.enqueue_diagnostics_on_commit = request.enqueue_diagnostics_on_commit;
    session.enqueue_recovery_on_commit = request.enqueue_recovery_on_commit;
    session.auto_recover_on_commit = request.auto_recover_on_commit;
    session.sync_workspace_entry_on_commit = request.sync_workspace_entry_on_commit;
    session.sync_session_facts_on_commit = request.sync_session_facts_on_commit;
    session.publish_module_record_on_commit = request.publish_module_record_on_commit;
    session.include_bound_profile_in_batch = request.include_bound_profile_in_batch;
    session.stop_batch_on_failure = request.stop_batch_on_failure;
    session.process_background_tasks_on_commit = request.process_background_tasks_on_commit;
    session.active = true;
    session.started_at_ms = now_ms();
    session.baseline_audit_count =
        static_cast<i64>(document_result.value()->audit_log().size());
    session.summary = request.summary.empty() ? binding.summary : request.summary;
    session.fact_prefix = request.fact_prefix.empty()
        ? (options_.fact_prefix.empty() ? "scene3d.device_backend" : options_.fact_prefix)
        : request.fact_prefix;
    session.batch_name = request.batch_name;
    session.batch_profile_ids = request.batch_profile_ids;
    session.requested_batch_id = request.requested_batch_id;
    session.workspace = request.workspace;
    session.binding = std::move(binding);
    session.profile_id = session.binding.profile_id;
    session.baseline_document = document_result.value()->snapshot();

    if (session.kind == DeviceBackendWorkflowKind::BatchSubmission
        && session.requested_batch_id.is_nil()) {
        session.requested_batch_id = session.workflow_id;
    }

    if (!session.profile_id.is_nil()) {
        session.baseline_profile = document_result.value()->profile(session.profile_id);
        session.baseline_route = document_result.value()->lifecycle_route(session.profile_id);

        const auto bridges = document_result.value()->bridges(session.profile_id);
        if (!bridges.empty()) {
            if (!session.binding.bridge_key.empty()) {
                const auto it = std::find_if(
                    bridges.begin(),
                    bridges.end(),
                    [&](const render::DeviceBackendBridgeRecord& bridge) {
                        return bridge.bridge_key == session.binding.bridge_key;
                    });
                session.baseline_bridge = it != bridges.end() ? *it : bridges.front();
            } else {
                session.baseline_bridge = bridges.front();
            }
        }

        const auto document_snapshot = document_result.value()->snapshot();
        if (document_snapshot.workspace.active_selection.has_value()
            && document_snapshot.workspace.active_selection->profile_id == session.profile_id) {
            session.baseline_selection = document_snapshot.workspace.active_selection;
        }

        if (session.non_destructive && options_.auto_create_workflow_checkpoint) {
            auto recovery = document_result.value()->create_recovery_point(
                session.profile_id,
                render::DeviceBackendRecoveryReason::OperatorCheckpoint,
                session.actor,
                session.summary.empty() ? session.workflow_key : session.summary);
            if (!recovery.ok()) {
                return recovery.error();
            }
            session.baseline_recovery_id = recovery.value().id;
        }
    }

    return session;
}

Result<DeviceBackendWorkflowCommitReport> DeviceBackendProductionSession::commit_workflow(
    DeviceBackendWorkflowSession& session) {
    if (!session.active) {
        return Status::failed_precondition(
            "workflow session is not active",
            std::string(kDomain));
    }

    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }
    const auto document_result = require_document();
    if (!document_result.ok()) {
        return document_result.error();
    }

    DeviceBackendWorkflowCommitReport report;
    report.workflow_id = session.workflow_id;
    report.profile_id = session.profile_id;
    report.workflow_key = session.workflow_key;
    report.actor = session.actor;
    report.kind = session.kind;
    report.started_at_ms = session.started_at_ms;
    report.baseline_audit_count = session.baseline_audit_count;

    auto* coordinator = coordinator_result.value();
    auto* document = document_result.value();
    const auto sync_options = make_quiet_sync_options(session.workspace, session.actor);
    const std::string summary = session.summary.empty()
        ? session.workflow_key
        : session.summary;
    report.summary = summary;
    report.fact_prefix = session.fact_prefix;
    report.workspace = session.workspace;
    report.sync_workspace_entry_enabled = session.sync_workspace_entry_on_commit;
    report.sync_session_facts_enabled = session.sync_session_facts_on_commit;
    report.publish_module_record_enabled = session.publish_module_record_on_commit;

    auto process_pending_background_tasks = [&]() -> Result<void> {
        auto processed = coordinator->process_background_tasks(nullptr, sync_options);
        report.processed_background_tasks =
            report.processed_background_tasks || processed.ok();
        if (!processed.ok()) {
            return processed.error();
        }
        return {};
    };

    auto rollback_failed_commit = [&](const Status& failure) {
        report.status = failure;
        if (!session.non_destructive || !session.active) {
            return;
        }

        report.rollback_attempted = true;
        std::string rollback_note = session.workflow_key.empty()
            ? std::string("scene3d workflow auto rollback")
            : (session.workflow_key + " auto rollback");
        if (!failure.message().empty()) {
            rollback_note += ": " + failure.message();
        }

        report.rollback_status = rollback_workflow(session, rollback_note);
        report.rolled_back_on_failure = report.rollback_status.ok();
    };

    auto finalize_report = [&]() -> DeviceBackendWorkflowCommitReport {
        if (report.batch_id.is_nil() && report.batch_record.has_value()) {
            report.batch_id = report.batch_record->batch_id;
        }
        if (report.batch_id.is_nil()
            && report.batch_task.has_value()
            && report.batch_task->batch_id.has_value()) {
            report.batch_id = *report.batch_task->batch_id;
        }
        report.audit_entries = collect_audit_since(session.baseline_audit_count);
        if (!session.profile_id.is_nil()) {
            auto state = snapshot(session.profile_id, false, true, session.workspace);
            if (state.ok()) {
                report.snapshot = state.value();
                sync_report_profile_identity(report, report.snapshot);
                if (report.snapshot.governance.has_value()) {
                    if (report.snapshot.governance->diagnostics.has_value()) {
                        report.diagnostics = report.snapshot.governance->diagnostics;
                    }
                    if (report.snapshot.governance->recovery_plan.has_value()) {
                        report.recovery_plan = report.snapshot.governance->recovery_plan;
                    }
                }
                if (report.snapshot.active_selection.has_value()
                    && report.snapshot.active_selection->profile_id == session.profile_id
                    && (report.committed_selection.has_value()
                        || background_task_completed(report.recovery_task))) {
                    report.committed_selection = report.snapshot.active_selection;
                }
                report.status = first_error(report.status, report.snapshot.status);
            } else {
                if (report.rollback_attempted && report.rolled_back_on_failure) {
                    auto restored_state = snapshot({}, false, true, session.workspace);
                    if (restored_state.ok()) {
                        report.snapshot = restored_state.value();
                        sync_report_profile_identity(report, report.snapshot);
                    } else {
                        report.status = first_error(report.status, restored_state.error());
                    }
                } else {
                    report.status = first_error(report.status, state.error());
                }
            }
        }
        report.finished_at_ms = now_ms();
        return report;
    };

    auto finish_and_cache_report = [&]() -> DeviceBackendWorkflowCommitReport {
        auto final_report = finalize_report();
        last_commit_report_ = final_report;
        return final_report;
    };

    auto binding_result = coordinator->bind_scene3d_profile(
        session.binding.name,
        session.binding.settings,
        session.binding.route,
        session.binding.profile_id,
        session.binding.scene_object_id,
        session.actor,
        summary,
        session.binding.stage_update,
        session.binding.background_batch,
        session.binding.require_compute,
        session.binding.project_id,
        session.binding.timeline_id,
        session.binding.history_id,
        session.binding.delivery_id,
        session.binding.bridge_key,
        session.binding.source_route,
        session.binding.target_route,
        sync_options);
    if (!binding_result.ok()) {
        rollback_failed_commit(binding_result.error());
        return finish_and_cache_report();
    }

    session.binding_result = binding_result.value();
    session.profile_id = binding_result.value().profile_id;
    session.created_profile = binding_result.value().created_profile;
    session.staged_update = binding_result.value().staged_update;
    report.binding = session.binding_result;
    report.profile_id = session.profile_id;

    const bool use_draft = binding_result.value().staged_update;
    if (session.validate_before_commit) {
        auto preview = coordinator->preview_profile(
            session.profile_id,
            use_draft,
            true,
            session.actor,
            summary,
            sync_options);
        if (!preview.ok()) {
            rollback_failed_commit(preview.error());
            return finish_and_cache_report();
        }
        report.preview_selection = preview.value();
    }

    if (session.activate_on_commit) {
        auto selection = coordinator->activate_profile(
            session.profile_id,
            use_draft,
            session.actor,
            summary,
            sync_options);
        if (!selection.ok()) {
            rollback_failed_commit(selection.error());
            return finish_and_cache_report();
        }
        report.committed_selection = selection.value();
    }

    if (session.kind == DeviceBackendWorkflowKind::BatchSubmission) {
        render::DeviceBackendBatchRequest batch_request;
        batch_request.name = resolve_batch_name(session);
        batch_request.profile_ids = resolve_batch_profile_ids(session, session.profile_id);
        batch_request.requested_batch_id = session.requested_batch_id.is_nil()
            ? session.workflow_id
            : session.requested_batch_id;
        batch_request.run_diagnostics = session.run_diagnostics_on_commit;
        batch_request.auto_recover = session.auto_recover_on_commit;
        batch_request.stop_on_failure = session.stop_batch_on_failure;

        if (batch_request.profile_ids.empty()) {
            rollback_failed_commit(Status::invalid_argument(
                "Scene3D batch workflow requires at least one profile id",
                std::string(kDomain)));
            return finish_and_cache_report();
        }

        auto task_id = coordinator->enqueue_batch(
            batch_request,
            session.actor,
            summary,
            {},
            sync_options);
        if (!task_id.ok()) {
            rollback_failed_commit(task_id.error());
            return finish_and_cache_report();
        }
        report.batch_id = batch_request.requested_batch_id;
        report.batch_task_id = task_id.value();
        report.batch_task = coordinator->background_task(task_id.value());
        report.batch_record = coordinator->batch_record(batch_request.requested_batch_id);

        if (session.process_background_tasks_on_commit) {
            auto processed = process_pending_background_tasks();
            if (!processed.ok()) {
                rollback_failed_commit(processed.error());
                return finish_and_cache_report();
            }
            report.batch_task = coordinator->background_task(task_id.value());
            report.batch_record = coordinator->batch_record(batch_request.requested_batch_id);
        }
    } else if (session.run_diagnostics_on_commit) {
        if (session.enqueue_diagnostics_on_commit) {
            auto task_id = coordinator->enqueue_diagnostics(
                session.profile_id,
                true,
                session.actor,
                summary,
                {},
                sync_options);
            if (!task_id.ok()) {
                rollback_failed_commit(task_id.error());
                return finish_and_cache_report();
            }
            report.diagnostics_task_id = task_id.value();
            report.diagnostics_task = coordinator->background_task(task_id.value());

            if (session.process_background_tasks_on_commit) {
                auto processed = process_pending_background_tasks();
                if (!processed.ok()) {
                    rollback_failed_commit(processed.error());
                    return finish_and_cache_report();
                }
                report.diagnostics_task = coordinator->background_task(task_id.value());

                auto governance = document->governance_report(session.profile_id, false, true);
                if (!governance.ok()) {
                    rollback_failed_commit(governance.error());
                    return finish_and_cache_report();
                }
                if (governance.value().diagnostics.has_value()) {
                    report.diagnostics = governance.value().diagnostics;
                }
            }
        } else {
            auto diagnostics = coordinator->diagnose_profile(
                session.profile_id,
                true,
                session.actor,
                summary,
                sync_options);
            if (!diagnostics.ok()) {
                rollback_failed_commit(diagnostics.error());
                return finish_and_cache_report();
            }
            report.diagnostics = diagnostics.value();

            if (session.auto_recover_on_commit
                && report.diagnostics->health == render::DeviceBackendHealth::Failed) {
                auto recovery_plan = coordinator->plan_profile_recovery(
                    session.profile_id,
                    true,
                    session.actor,
                    summary,
                    sync_options);
                if (!recovery_plan.ok()) {
                    rollback_failed_commit(recovery_plan.error());
                    return finish_and_cache_report();
                }
                report.recovery_plan = recovery_plan.value();

                auto recovered = coordinator->recover_profile(
                    session.profile_id,
                    session.actor,
                    summary,
                    sync_options);
                if (!recovered.ok()) {
                    rollback_failed_commit(recovered.error());
                    return finish_and_cache_report();
                }
                report.committed_selection = recovered.value();
            }
        }
    }
    if (session.kind != DeviceBackendWorkflowKind::BatchSubmission
        && session.enqueue_recovery_on_commit) {
        auto task_id = coordinator->enqueue_recovery(
            session.profile_id,
            session.actor,
            summary,
            {},
            sync_options);
        if (!task_id.ok()) {
            rollback_failed_commit(task_id.error());
            return finish_and_cache_report();
        }
        report.recovery_task_id = task_id.value();
        report.recovery_task = coordinator->background_task(task_id.value());

        if (session.process_background_tasks_on_commit) {
            auto processed = process_pending_background_tasks();
            if (!processed.ok()) {
                rollback_failed_commit(processed.error());
                return finish_and_cache_report();
            }
            report.recovery_task = coordinator->background_task(task_id.value());
        }
    }

    if (session.sync_workspace_entry_on_commit && options_.auto_sync_workspace_entry) {
        auto synced = sync_workspace_entry(session.workspace, session.actor, false, false);
        report.synced_workspace_entry = synced.ok();
        report.status = first_error(
            report.status,
            synced.ok() ? Status{} : synced.error());
    }

    if (session.sync_session_facts_on_commit && options_.auto_sync_session_facts) {
        auto synced = sync_session_facts(session.profile_id, session.fact_prefix, session.workspace);
        report.synced_session_facts = synced.ok();
        report.status = first_error(
            report.status,
            synced.ok() ? Status{} : synced.error());
    }

    if (session.publish_module_record_on_commit && options_.auto_publish_module_record) {
        auto published = publish_state(
            session.profile_id,
            summary,
            options_.module_required,
            session.workspace);
        report.published_module_record = published.ok();
        if (published.ok()) {
            report.snapshot = published.value();
            sync_report_profile_identity(report, report.snapshot);
            report.status = first_error(report.status, published.value().status);
        } else {
            report.status = first_error(report.status, published.error());
        }
    }

    if (!report.status.ok()) {
        rollback_failed_commit(report.status);
    }

    report = finish_and_cache_report();
    if (session.sync_session_facts_on_commit && options_.auto_sync_session_facts) {
        // Re-sync after caching the final report so workflow facts surface this commit.
        auto synced = sync_session_facts(report.profile_id, report.fact_prefix, report.workspace);
        report.synced_session_facts = synced.ok();
        last_commit_report_ = report;
    }
    if (report.status.ok()) {
        session.active = false;
        on_workflow_committed.emit(report);
    }
    return report;
}

Result<DeviceBackendWorkflowCommitReport> DeviceBackendProductionSession::refresh_workflow_commit_report(
    const DeviceBackendWorkflowCommitReport& report,
    DeviceBackendWorkflowRefreshOptions options) {
    const auto coordinator_result = require_coordinator();
    if (!coordinator_result.ok()) {
        return coordinator_result.error();
    }

    auto* coordinator = coordinator_result.value();
    DeviceBackendWorkflowCommitReport refreshed = report;
    if (refreshed.summary.empty()) {
        refreshed.summary = refreshed.workflow_key;
    }

    if (refreshed.batch_task_id.has_value()) {
        if (auto batch_task = coordinator->background_task(*refreshed.batch_task_id)) {
            refreshed.batch_task = std::move(batch_task);
        }
    }
    if (refreshed.batch_id.is_nil()
        && refreshed.batch_task.has_value()
        && refreshed.batch_task->batch_id.has_value()) {
        refreshed.batch_id = *refreshed.batch_task->batch_id;
    }

    StableId batch_id = refreshed.batch_id;
    if (batch_id.is_nil() && refreshed.batch_record.has_value()) {
        batch_id = refreshed.batch_record->batch_id;
    }
    if (!batch_id.is_nil()) {
        if (auto batch_record = coordinator->batch_record(batch_id)) {
            refreshed.batch_record = std::move(batch_record);
            refreshed.batch_id = refreshed.batch_record->batch_id;
        }
    }

    if (refreshed.diagnostics_task_id.has_value()) {
        if (auto diagnostics_task = coordinator->background_task(*refreshed.diagnostics_task_id)) {
            refreshed.diagnostics_task = std::move(diagnostics_task);
        }
    }
    if (refreshed.recovery_task_id.has_value()) {
        if (auto recovery_task = coordinator->background_task(*refreshed.recovery_task_id)) {
            refreshed.recovery_task = std::move(recovery_task);
        }
    }

    StableId refreshed_profile_id = refreshed.profile_id;
    if (refreshed_profile_id.is_nil()
        || (refreshed.rolled_back_on_failure && !refreshed.snapshot.profile_id.is_nil())) {
        refreshed_profile_id = refreshed.snapshot.profile_id;
    }

    const auto refresh_context = binding_context_from_report(refreshed);
    refreshed.workspace = refresh_context;

    const bool can_process_background_tasks =
        refreshed.batch_task_id.has_value()
        || refreshed.diagnostics_task_id.has_value()
        || refreshed.recovery_task_id.has_value()
        || background_task_active(refreshed.batch_task)
        || background_task_active(refreshed.diagnostics_task)
        || background_task_active(refreshed.recovery_task);
    if (options.process_background_tasks && can_process_background_tasks) {
        HOLA_TRY(coordinator->process_background_tasks(
            nullptr,
            make_quiet_sync_options(refresh_context, refreshed.actor)));
        refreshed.processed_background_tasks = true;
    }

    auto apply_snapshot_to_report = [&](const DeviceBackendProductionState& state) {
        refreshed.snapshot = state;
        sync_report_profile_identity(refreshed, refreshed.snapshot);
        refreshed_profile_id = refreshed.profile_id;
        if (refreshed.snapshot.governance.has_value()) {
            if (refreshed.snapshot.governance->diagnostics.has_value()) {
                refreshed.diagnostics = refreshed.snapshot.governance->diagnostics;
            }
            if (refreshed.snapshot.governance->recovery_plan.has_value()) {
                refreshed.recovery_plan = refreshed.snapshot.governance->recovery_plan;
            }
        }
        if (refreshed.snapshot.active_selection.has_value()
            && refreshed.snapshot.active_selection->profile_id == refreshed_profile_id
            && (refreshed.committed_selection.has_value()
                || background_task_completed(refreshed.recovery_task))) {
            refreshed.committed_selection = refreshed.snapshot.active_selection;
        }
        refreshed.status = first_error(refreshed.status, refreshed.snapshot.status);
    };

    auto state = snapshot(
        refreshed_profile_id,
        options.refresh_diagnostics,
        true,
        refresh_context);
    if (!state.ok()) {
        return state.error();
    }
    apply_snapshot_to_report(state.value());

    const bool should_sync_workspace_entry =
        options_.auto_sync_workspace_entry
        && resolve_refresh_toggle(
            options.sync_workspace_entry,
            refreshed.sync_workspace_entry_enabled);
    if (should_sync_workspace_entry) {
        const auto synced = sync_workspace_entry(refresh_context, refreshed.actor, false, false);
        refreshed.synced_workspace_entry = synced.ok();
        refreshed.status = first_error(
            refreshed.status,
            synced.ok() ? Status{} : synced.error());
    }

    const bool should_sync_session_facts =
        options_.auto_sync_session_facts
        && resolve_refresh_toggle(
            options.sync_session_facts,
            refreshed.sync_session_facts_enabled);
    if (should_sync_session_facts) {
        const auto synced =
            sync_session_facts(refreshed_profile_id, refreshed.fact_prefix, refresh_context);
        refreshed.synced_session_facts = synced.ok();
        refreshed.status = first_error(
            refreshed.status,
            synced.ok() ? Status{} : synced.error());
    }

    const bool should_publish_module_record =
        options_.auto_publish_module_record
        && resolve_refresh_toggle(
            options.publish_module_record,
            refreshed.publish_module_record_enabled);
    if (should_publish_module_record) {
        auto published = publish_state(
            refreshed_profile_id,
            refreshed.summary,
            options_.module_required,
            refresh_context);
        refreshed.published_module_record = published.ok();
        if (published.ok()) {
            apply_snapshot_to_report(published.value());
        } else {
            refreshed.status = first_error(refreshed.status, published.error());
        }
    }

    const bool updates_last_commit_report =
        last_commit_report_.has_value()
        && last_commit_report_->workflow_id == refreshed.workflow_id;
    if (updates_last_commit_report) {
        last_commit_report_ = refreshed;
        if (should_sync_session_facts) {
            // Re-sync after caching the refreshed report so workflow facts stay current.
            auto synced =
                sync_session_facts(refreshed_profile_id, refreshed.fact_prefix, refresh_context);
            refreshed.synced_session_facts = synced.ok();
            last_commit_report_ = refreshed;
        }
    }
    return refreshed;
}

Result<std::optional<DeviceBackendWorkflowCommitReport>>
DeviceBackendProductionSession::refresh_last_commit_report(
    DeviceBackendWorkflowRefreshOptions options) {
    ensure_last_commit_report_loaded();
    if (!last_commit_report_.has_value()) {
        return std::optional<DeviceBackendWorkflowCommitReport>{};
    }

    auto refreshed = refresh_workflow_commit_report(*last_commit_report_, std::move(options));
    if (!refreshed.ok()) {
        return refreshed.error();
    }

    last_commit_report_ = refreshed.value();
    return std::optional<DeviceBackendWorkflowCommitReport>{*last_commit_report_};
}

DeviceBackendWorkflowReportView DeviceBackendProductionSession::describe_workflow_commit_report(
    const DeviceBackendWorkflowCommitReport& report) const {
    DeviceBackendWorkflowReportView view;
    view.workflow_id = report.workflow_id;
    view.profile_id = report.profile_id;
    view.workflow_key = report.workflow_key;
    view.actor = report.actor;
    view.kind = report.kind;
    view.started_at_ms = report.started_at_ms;
    view.finished_at_ms = report.finished_at_ms;
    view.summary = report.summary.empty() ? report.workflow_key : report.summary;
    view.fact_prefix = report.fact_prefix;
    view.workspace = report.workspace;
    view.module_state = report.snapshot.module_state;
    view.snapshot_summary = report.snapshot.summary;
    view.batch_id = report.batch_id;
    view.batch_task_id = report.batch_task_id;
    view.batch_task = report.batch_task;
    view.batch_record = report.batch_record;
    view.diagnostics_task_id = report.diagnostics_task_id;
    view.diagnostics_task = report.diagnostics_task;
    view.recovery_task_id = report.recovery_task_id;
    view.recovery_task = report.recovery_task;
    view.processed_background_tasks = report.processed_background_tasks;
    view.rollback_attempted = report.rollback_attempted;
    view.rolled_back_on_failure = report.rolled_back_on_failure;
    view.sync_workspace_entry_enabled = report.sync_workspace_entry_enabled;
    view.sync_session_facts_enabled = report.sync_session_facts_enabled;
    view.publish_module_record_enabled = report.publish_module_record_enabled;
    view.synced_workspace_entry = report.synced_workspace_entry;
    view.synced_session_facts = report.synced_session_facts;
    view.published_module_record = report.published_module_record;
    view.rollback_status = report.rollback_status;
    view.status = report.status;

    std::optional<render::DeviceBackendBackgroundTask> latest_background_task;
    std::optional<render::DeviceBackendTaskId> latest_background_task_id;
    i64 latest_background_task_recency = std::numeric_limits<i64>::min();
    auto accumulate_task = [&](const std::optional<render::DeviceBackendTaskId>& task_id,
                               const std::optional<render::DeviceBackendBackgroundTask>& task) {
        if (task_id.has_value() || task.has_value()) {
            ++view.background_task_count;
        }
        if (!task.has_value()) {
            return;
        }

        if (background_task_resolved(task)) {
            ++view.resolved_background_task_count;
        }
        if (background_task_active(task)) {
            ++view.active_background_task_count;
        } else if (background_task_completed(task)) {
            ++view.completed_background_task_count;
        } else if (background_task_failed(task)) {
            ++view.failed_background_task_count;
        } else if (background_task_cancelled(task)) {
            ++view.cancelled_background_task_count;
        }

        const i64 recency = background_task_recency(*task);
        if (!latest_background_task.has_value() || recency >= latest_background_task_recency) {
            latest_background_task = task;
            latest_background_task_id = task->id;
            latest_background_task_recency = recency;
        }
    };

    accumulate_task(view.batch_task_id, view.batch_task);
    accumulate_task(view.diagnostics_task_id, view.diagnostics_task);
    accumulate_task(view.recovery_task_id, view.recovery_task);

    view.latest_background_task_id = latest_background_task_id;
    view.latest_background_task = latest_background_task;
    if (latest_background_task.has_value()) {
        view.latest_background_task_name = latest_background_task->name;
        view.latest_background_task_state =
            render::device_backend_task_state_name(latest_background_task->state);
    }

    view.background_tasks_resolved =
        view.background_task_count == view.resolved_background_task_count;
    view.has_background_activity = view.active_background_task_count > 0;
    view.has_failed_background_activity =
        view.failed_background_task_count > 0 || view.cancelled_background_task_count > 0;
    view.background_activity_completed =
        view.background_task_count > 0
        && view.background_tasks_resolved
        && view.active_background_task_count == 0
        && view.failed_background_task_count == 0
        && view.cancelled_background_task_count == 0
        && view.completed_background_task_count == view.background_task_count;

    const std::string fact_prefix = report.fact_prefix.empty()
        ? default_session_fact_prefix()
        : report.fact_prefix;
    overlay_workflow_view_from_facts(lifecycle(), fact_prefix, view);
    return view;
}

std::optional<DeviceBackendWorkflowReportView>
DeviceBackendProductionSession::describe_last_commit_report() const {
    ensure_last_commit_report_loaded();
    if (!last_commit_report_.has_value()) {
        return std::nullopt;
    }
    return describe_workflow_commit_report(*last_commit_report_);
}

Result<std::optional<DeviceBackendWorkflowReportView>>
DeviceBackendProductionSession::refresh_last_commit_report_view(
    DeviceBackendWorkflowRefreshOptions options) {
    auto refreshed = refresh_last_commit_report(std::move(options));
    if (!refreshed.ok()) {
        return refreshed.error();
    }
    if (!refreshed.value().has_value()) {
        return std::optional<DeviceBackendWorkflowReportView>{};
    }
    return std::optional<DeviceBackendWorkflowReportView>{
        describe_workflow_commit_report(*refreshed.value())};
}

Status DeviceBackendProductionSession::rollback_workflow(
    DeviceBackendWorkflowSession& session,
    std::string_view note) {
    if (!session.active) {
        return Status::failed_precondition(
            "workflow session is not active",
            std::string(kDomain));
    }

    const auto restored = restore_workflow_baseline(session, note);
    Status status = restored.ok() ? Status{} : restored.error();
    const StableId restored_profile_id = session.baseline_profile.has_value()
        ? session.baseline_profile->profile_id
        : StableId{};

    if (options_.auto_sync_workspace_entry && session.sync_workspace_entry_on_commit) {
        const auto synced = sync_workspace_entry(session.workspace, session.actor, false, false);
        status = first_error(status, synced.ok() ? Status{} : synced.error());
    }
    if (options_.auto_sync_session_facts && session.sync_session_facts_on_commit) {
        const auto synced =
            sync_session_facts(restored_profile_id, session.fact_prefix, session.workspace);
        status = first_error(status, synced.ok() ? Status{} : synced.error());
    }
    if (options_.auto_publish_module_record && session.publish_module_record_on_commit) {
        auto published = publish_state(
            restored_profile_id,
            note.empty() ? "scene3d workflow rollback" : note,
            options_.module_required,
            session.workspace);
        status = first_error(status, published.ok() ? published.value().status : published.error());
    }

    session.active = false;
    on_workflow_rolled_back.emit(session);
    return status;
}

Result<std::string> serialize_device_backend_workspace_entry_view_json(
    const DeviceBackendWorkspaceEntryView& view) {
    JsonWriter writer;
    write_workspace_entry_view(writer, view);
    return writer.to_string();
}

Result<std::string> serialize_device_backend_production_state_json(
    const DeviceBackendProductionState& state) {
    JsonWriter writer;
    write_production_state(writer, state);
    return writer.to_string();
}

Result<std::string> serialize_device_backend_workflow_request_json(
    const DeviceBackendWorkflowRequest& request) {
    JsonWriter writer;
    write_workflow_request(writer, request);
    return writer.to_string();
}

Result<std::string> serialize_device_backend_workflow_session_json(
    const DeviceBackendWorkflowSession& session) {
    JsonWriter writer;
    write_workflow_session(writer, session);
    return writer.to_string();
}

Result<std::string> serialize_device_backend_workflow_commit_report_json(
    const DeviceBackendWorkflowCommitReport& report) {
    JsonWriter writer;
    write_workflow_commit_report(writer, report);
    return writer.to_string();
}

Result<std::string> serialize_device_backend_workflow_report_view_json(
    const DeviceBackendWorkflowReportView& view) {
    JsonWriter writer;
    write_workflow_report_view(writer, view);
    return writer.to_string();
}

} // namespace hola::scene3d
