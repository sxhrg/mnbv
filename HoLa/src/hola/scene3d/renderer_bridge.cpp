#include "hola/scene3d/renderer_bridge.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace hola::scene3d {

namespace {

constexpr char kDomain[] = "scene3d.renderer_bridge";
constexpr f32 kEpsilon = 1.0e-5f;

struct ScreenVertex {
    algo::Vec2 screen;
    algo::Vec3 world;
    algo::Vec3 normal;
    algo::Vec2 uv;
    f32 depth = 1.0f;
};

struct RasterState {
    i32 width = 0;
    i32 height = 0;
    std::vector<algo::Vec4> color;
    std::vector<f32> depth;
};

f32 clamp01(f32 value) {
    return std::clamp(value, 0.0f, 1.0f);
}

algo::Vec3 clamp_color(algo::Vec3 value) {
    value.x = clamp01(value.x);
    value.y = clamp01(value.y);
    value.z = clamp01(value.z);
    return value;
}

bool is_finite_vec2(const algo::Vec2& value) {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

bool is_finite_vec3(const algo::Vec3& value) {
    return std::isfinite(value.x)
        && std::isfinite(value.y)
        && std::isfinite(value.z);
}

algo::Vec3 safe_normalize(algo::Vec3 value, algo::Vec3 fallback = {0.0f, 0.0f, 1.0f}) {
    if (!is_finite_vec3(value) || value.length_sq() <= kEpsilon) {
        return fallback;
    }
    return value.normalize();
}

std::string safe_name(const SceneNode* node, const char* fallback) {
    if (node == nullptr || node->name().empty()) {
        return std::string(fallback);
    }
    return node->name();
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

bool should_bind_device_backend(const SceneRenderRequest& request) {
    return request.backend_runtime != nullptr && request.bind_device_backend;
}

bool is_background_mode(const SceneRenderRequest& request) {
    return request.background_batch
        || request.execution_mode == SceneRenderExecutionMode::BackgroundBatch;
}

bool background_task_active(const render::DeviceBackendBackgroundTask& task) {
    return task.state == render::DeviceBackendTaskState::Pending
        || task.state == render::DeviceBackendTaskState::Running;
}

bool background_task_completed(const render::DeviceBackendBackgroundTask& task) {
    return task.state == render::DeviceBackendTaskState::Completed;
}

bool background_task_failed(const render::DeviceBackendBackgroundTask& task) {
    return task.state == render::DeviceBackendTaskState::Failed;
}

bool background_task_cancelled(const render::DeviceBackendBackgroundTask& task) {
    return task.state == render::DeviceBackendTaskState::Cancelled;
}

bool background_task_resolved(const render::DeviceBackendBackgroundTask& task) {
    return background_task_completed(task)
        || background_task_failed(task)
        || background_task_cancelled(task);
}

void write_task_fields(
    const std::optional<render::DeviceBackendBackgroundTask>& task,
    std::string& name,
    std::string& state,
    std::string& error) {
    name.clear();
    state.clear();
    error.clear();
    if (!task.has_value()) {
        return;
    }
    name = task->name;
    state = render::device_backend_task_state_name(task->state);
    error = task->last_error;
}

i64 background_task_recency(const render::DeviceBackendBackgroundTask& task) {
    return std::max({task.created_at_ms, task.started_at_ms, task.finished_at_ms});
}

DeviceBackendProductionOptions scene_render_production_options() {
    DeviceBackendProductionOptions options;
    options.auto_create_workflow_checkpoint = false;
    return options;
}

DeviceBackendProductionSession make_scene_render_production_session(
    render::DeviceBackendProductionRuntime* runtime) {
    return DeviceBackendProductionSession(
        runtime,
        runtime != nullptr ? runtime->lifecycle() : nullptr,
        scene_render_production_options());
}

std::string summarize_diagnostics(
    const render::DeviceBackendDiagnostics& diagnostics);

void sync_result_snapshot_backend_selection(SceneRenderResult& result) {
    result.snapshot.backend_selection.batch_id = result.batch_id;
    result.snapshot.backend_selection.batch_task_id = result.batch_task_id;
    result.snapshot.backend_selection.batch_task = result.batch_task;
    result.snapshot.backend_selection.batch_record = result.batch_record;
    if (result.snapshot.backend_selection.workflow_report.has_value()) {
        auto& workflow_report = *result.snapshot.backend_selection.workflow_report;
        workflow_report.batch_id = result.batch_id;
        workflow_report.batch_task_id = result.batch_task_id;
        workflow_report.batch_task = result.batch_task;
        workflow_report.batch_record = result.batch_record;
    }
}

DeviceBackendBindingContext scene_render_workspace_context(
    const render::DeviceBackendProductionRuntime& runtime) {
    DeviceBackendBindingContext context;
    auto workspace = runtime.workspace_entry();
    if (!workspace.ok()) {
        return context;
    }

    const auto& session_entry = workspace.value().session_entry;
    context.binding_key = session_entry.binding_key;
    context.surface = session_entry.surface;
    context.kind = session_entry.kind;
    context.primary_path = session_entry.primary_path;
    context.recovery_path = session_entry.recovery_path;
    context.display_name = session_entry.display_name;
    context.modified = session_entry.modified;
    context.restore_on_launch = session_entry.restore_on_launch;
    return context;
}

DeviceBackendWorkflowRequest make_scene_render_workflow_request(
    const SceneRenderRequest& request,
    bool background_batch) {
    DeviceBackendWorkflowRequest workflow;
    workflow.workflow_key = background_batch
        ? "scene3d.render.background_batch"
        : (request.activate_device_backend
            ? "scene3d.render.activate"
            : "scene3d.render.preview");
    workflow.actor = request.actor.empty() ? "system" : request.actor;
    workflow.kind = background_batch
        ? DeviceBackendWorkflowKind::BatchSubmission
        : (request.activate_device_backend
            ? DeviceBackendWorkflowKind::Activation
            : DeviceBackendWorkflowKind::StageBinding);
    workflow.non_destructive = true;
    workflow.validate_before_commit = !background_batch && !request.activate_device_backend;
    workflow.activate_on_commit = !background_batch && request.activate_device_backend;
    workflow.summary = request.summary.empty()
        ? std::string("scene3d render snapshot")
        : request.summary;
    workflow.workspace = scene_render_workspace_context(*request.backend_runtime);

    auto& binding = workflow.binding;
    binding.name = request.name;
    binding.settings = request.settings;
    binding.time = request.time;
    binding.execution_mode = scene_render_execution_mode_name(request.execution_mode);
    binding.route = request.route;
    binding.profile_id = request.device_backend_profile_id;
    binding.scene_object_id = request.scene_object_id;
    binding.actor = workflow.actor;
    binding.summary = workflow.summary;
    binding.stage_update = background_batch ? false : request.stage_device_backend_update;
    binding.background_batch = background_batch;
    binding.require_compute = request.require_compute;
    binding.project_id = request.project_id;
    binding.timeline_id = request.timeline_id;
    binding.history_id = request.history_id;
    binding.delivery_id = request.delivery_id;

    if (background_batch) {
        workflow.batch_name = request.name.empty()
            ? std::string("scene3d-background-batch")
            : request.name + " background batch";
        workflow.requested_batch_id = request.requested_batch_id;
    }

    return workflow;
}

std::optional<render::DeviceBackendSelection> scene_render_workflow_selection(
    const DeviceBackendWorkflowCommitReport& report) {
    if (report.committed_selection.has_value()) {
        return report.committed_selection;
    }
    if (report.preview_selection.has_value()) {
        return report.preview_selection;
    }
    if (report.batch_record.has_value()) {
        const StableId profile_id = !report.profile_id.is_nil()
            ? report.profile_id
            : (report.binding.has_value() ? report.binding->profile_id : StableId{});
        if (!profile_id.is_nil()) {
            const auto it = std::find_if(
                report.batch_record->selections.begin(),
                report.batch_record->selections.end(),
                [&](const render::DeviceBackendSelection& selection) {
                    return selection.profile_id == profile_id;
                });
            if (it != report.batch_record->selections.end()) {
                return *it;
            }
        }
        if (report.batch_record->selections.size() == 1) {
            return report.batch_record->selections.front();
        }
    }
    return std::nullopt;
}

void apply_workflow_report_to_backend_selection(
    SceneRenderBackendSelection& backend,
    const DeviceBackendWorkflowCommitReport& report) {
    backend.workflow_report = report;
    backend.profile_id = report.profile_id;
    backend.batch_id = report.batch_id;
    backend.batch_task_id = report.batch_task_id;
    backend.batch_task = report.batch_task;
    backend.batch_record = report.batch_record;
    backend.activated =
        backend.activated || (report.committed_selection.has_value() && !backend.background_batch);

    if (report.binding.has_value()) {
        backend.binding = report.binding;
        backend.bound_profile = true;
        backend.created_profile = report.binding->created_profile;
        backend.staged_update = report.binding->staged_update;
        backend.profile_id = report.binding->profile_id;
    } else if (!report.profile_id.is_nil()) {
        backend.bound_profile = true;
    }

    if (auto selection = scene_render_workflow_selection(report); selection.has_value()) {
        backend.active_selection = *selection;
        backend.cpu_fallback = selection->backend == GpuBackend::None;
        backend.execution_backend = backend.cpu_fallback
            ? "cpu.software"
            : gpu_backend_name(selection->backend);
        backend.summary = backend.cpu_fallback
            ? (selection->rationale.empty()
                ? std::string("resolved CPU fallback backend")
                : selection->rationale)
            : (std::string(backend.activated ? "activated " : "previewed ")
                + backend.execution_backend);
    } else if (backend.background_batch) {
        backend.cpu_fallback = false;
        backend.execution_backend = "device_backend.batch";
        backend.summary = "queued device backend background batch";
    } else if (!report.summary.empty()) {
        backend.summary = report.summary;
    }
}

void sync_runtime_activation_to_backend_selection(
    SceneRenderBackendSelection& backend,
    const render::DeviceBackendRuntimeActivation& activation) {
    if (backend.profile_id.is_nil() && !activation.profile_id.is_nil()) {
        backend.profile_id = activation.profile_id;
    }
    backend.runtime_activation = activation;
    if (!backend.active_selection.has_value()) {
        backend.active_selection = activation.selection;
    }
    backend.cpu_fallback = activation.cpu_fallback;
    backend.execution_backend = activation.cpu_fallback
        ? "cpu.software"
        : gpu_backend_name(activation.selection.backend);
}

StableId scene_render_status_profile_id(const SceneRenderBackendSelection& backend);
bool scene_render_runtime_activation_matches_profile(
    const render::DeviceBackendRuntimeActivation& activation,
    const StableId& profile_id);

void refresh_scene_render_runtime_activation(
    SceneRenderBackendSelection& backend,
    render::DeviceBackendProductionRuntime* runtime) {
    const StableId profile_id = scene_render_status_profile_id(backend);
    if (backend.runtime_activation.has_value()
        && !scene_render_runtime_activation_matches_profile(
            *backend.runtime_activation,
            profile_id)) {
        backend.runtime_activation.reset();
    }
    if (runtime == nullptr || profile_id.is_nil()) {
        return;
    }

    auto activation = runtime->runtime_activation(profile_id);
    if (!activation.ok()) {
        return;
    }
    sync_runtime_activation_to_backend_selection(backend, activation.value());
}

void materialize_scene_render_runtime_device(
    SceneRenderBackendSelection& backend,
    render::DeviceBackendProductionRuntime* runtime) {
    backend.runtime_activation.reset();
    backend.runtime_device_materialized = false;
    backend.runtime_materialization_error.clear();

    if (runtime == nullptr || backend.profile_id.is_nil() || backend.background_batch) {
        return;
    }

    auto activation = runtime->runtime_activation(backend.profile_id);
    if (!activation.ok()) {
        backend.runtime_materialization_error = activation.error().message();
        if (backend.summary.empty()) {
            backend.summary = backend.runtime_materialization_error;
        }
        return;
    }

    sync_runtime_activation_to_backend_selection(backend, activation.value());
    if (!activation.value().device_ready) {
        backend.runtime_materialization_error = activation.value().summary;
        backend.summary = activation.value().summary;
        return;
    }

    auto device = runtime->create_profile_device(backend.profile_id);
    if (!device.ok()) {
        backend.runtime_materialization_error = device.error().message();
        backend.summary = device.error().message();
        return;
    }

    backend.runtime_device_materialized = true;
    if (backend.summary.empty()) {
        backend.summary = activation.value().summary;
    }
}

StableId scene_render_status_profile_id(const SceneRenderBackendSelection& backend) {
    if (!backend.profile_id.is_nil()) {
        return backend.profile_id;
    }
    if (backend.binding.has_value() && !backend.binding->profile_id.is_nil()) {
        return backend.binding->profile_id;
    }
    if (backend.workflow_report.has_value() && !backend.workflow_report->profile_id.is_nil()) {
        return backend.workflow_report->profile_id;
    }
    if (backend.batch_task.has_value() && !backend.batch_task->profile_id.is_nil()) {
        return backend.batch_task->profile_id;
    }
    if (backend.batch_record.has_value()) {
        StableId single_profile_id;
        for (const auto& profile_id : backend.batch_record->profile_ids) {
            if (profile_id.is_nil()) {
                continue;
            }
            if (!single_profile_id.is_nil() && single_profile_id != profile_id) {
                single_profile_id = {};
                break;
            }
            single_profile_id = profile_id;
        }
        if (!single_profile_id.is_nil()) {
            return single_profile_id;
        }
    }
    if (backend.runtime_activation.has_value()
        && !backend.runtime_activation->profile_id.is_nil()) {
        return backend.runtime_activation->profile_id;
    }
    if (backend.active_selection.has_value() && !backend.active_selection->profile_id.is_nil()) {
        return backend.active_selection->profile_id;
    }
    return {};
}

bool scene_render_selection_matches_profile(
    const render::DeviceBackendSelection& selection,
    const StableId& profile_id) {
    return profile_id.is_nil()
        || selection.profile_id.is_nil()
        || selection.profile_id == profile_id;
}

bool scene_render_runtime_activation_matches_profile(
    const render::DeviceBackendRuntimeActivation& activation,
    const StableId& profile_id) {
    return profile_id.is_nil()
        || activation.profile_id.is_nil()
        || activation.profile_id == profile_id
        || scene_render_selection_matches_profile(activation.selection, profile_id);
}

void apply_runtime_selection_to_deferred_status(
    SceneRenderDeferredStatusView& view,
    const render::DeviceBackendSelection& selection) {
    if (!selection.profile_id.is_nil()) {
        view.profile_id = selection.profile_id;
    }
    view.selection_id = selection.selection_id;
    view.execution_backend = selection.backend == GpuBackend::None
        ? "cpu.software"
        : gpu_backend_name(selection.backend);
    view.device_name = selection.device_name;
    view.selection_degraded = selection.degraded;
    view.selection_validated = selection.validated;
    view.selection_rationale = selection.rationale;
}

void apply_backend_selection_to_deferred_status(
    SceneRenderDeferredStatusView& view,
    const SceneRenderBackendSelection& backend) {
    const StableId profile_id = scene_render_status_profile_id(backend);
    if (!profile_id.is_nil()) {
        view.profile_id = profile_id;
    }
    if (!backend.execution_backend.empty()) {
        view.execution_backend = backend.execution_backend;
    }
    if (backend.active_selection.has_value()
        && scene_render_selection_matches_profile(*backend.active_selection, profile_id)) {
        apply_runtime_selection_to_deferred_status(view, *backend.active_selection);
        return;
    }
    if (backend.runtime_activation.has_value()
        && scene_render_runtime_activation_matches_profile(
            *backend.runtime_activation,
            profile_id)) {
        apply_runtime_selection_to_deferred_status(view, backend.runtime_activation->selection);
        return;
    }
}

void apply_runtime_activation_to_deferred_status(
    SceneRenderDeferredStatusView& view,
    const render::DeviceBackendRuntimeActivation& activation) {
    view.runtime_state_available = true;
    view.runtime_state = activation.state;
    view.runtime_device_ready = activation.device_ready;
    view.runtime_cpu_fallback = activation.cpu_fallback;
    view.runtime_uses_active_selection = activation.used_active_selection;
    view.runtime_summary = activation.summary.empty()
        ? std::string(render::device_backend_runtime_state_name(activation.state))
        : activation.summary;
    if (view.selection_id.is_nil()
        && scene_render_runtime_activation_matches_profile(
            activation,
            view.profile_id)) {
        apply_runtime_selection_to_deferred_status(view, activation.selection);
    }

    if (activation.diagnostics.has_value()) {
        view.diagnostics_health = activation.diagnostics->health;
        view.diagnostics_issue_count =
            static_cast<i32>(activation.diagnostics->issues.size());
        view.diagnostics_summary = summarize_diagnostics(*activation.diagnostics);
    }
    if (activation.recovery_plan.has_value()) {
        view.recovery_action = activation.recovery_plan->action;
        view.recovery_requires_operator_review =
            activation.recovery_plan->requires_operator_review;
        view.recovery_message = activation.recovery_plan->message.empty()
            ? std::string(render::device_backend_recovery_action_name(
                activation.recovery_plan->action))
            : activation.recovery_plan->message;
    }
}

void apply_governance_to_deferred_status(
    SceneRenderDeferredStatusView& view,
    const render::DeviceBackendGovernanceReport& governance) {
    if (!governance.profile_id.is_nil()) {
        view.profile_id = governance.profile_id;
    }
    view.governance_health = governance.health;
    view.lifecycle_bound = governance.lifecycle_bound;
    view.diagnostics_available = governance.diagnostics_available;
    view.diagnostics_healthy = governance.diagnostics_healthy;
    view.recovery_points_available = governance.recovery_points_available;
    view.batch_ready = governance.batch_ready;

    if (governance.active_selection.has_value()
        && view.selection_id.is_nil()
        && scene_render_selection_matches_profile(*governance.active_selection, view.profile_id)) {
        apply_runtime_selection_to_deferred_status(view, *governance.active_selection);
    }
    if (governance.diagnostics.has_value()) {
        view.diagnostics_health = governance.diagnostics->health;
        view.diagnostics_issue_count =
            static_cast<i32>(governance.diagnostics->issues.size());
        view.diagnostics_summary = summarize_diagnostics(*governance.diagnostics);
    }
    if (governance.recovery_plan.has_value()) {
        view.recovery_action = governance.recovery_plan->action;
        view.recovery_requires_operator_review =
            governance.recovery_plan->requires_operator_review;
        view.recovery_message = governance.recovery_plan->message.empty()
            ? std::string(render::device_backend_recovery_action_name(
                governance.recovery_plan->action))
            : governance.recovery_plan->message;
    }
}

bool workspace_entry_matches_render_profile(
    const DeviceBackendWorkspaceEntryView& workspace,
    const StableId& profile_id,
    bool has_render_scoped_identity) {
    if (profile_id.is_nil()) {
        return !has_render_scoped_identity;
    }
    return !workspace.active_profile_id.is_nil()
        && workspace.active_profile_id == profile_id;
}

bool workspace_entry_matches_render_profile(
    const render::DeviceBackendWorkspaceEntry& workspace,
    const StableId& profile_id,
    bool has_render_scoped_identity) {
    if (profile_id.is_nil()) {
        return !has_render_scoped_identity;
    }
    return !workspace.descriptor.active_profile_id.is_nil()
        && workspace.descriptor.active_profile_id == profile_id;
}

bool workflow_report_has_background_tasks(
    const std::optional<DeviceBackendWorkflowCommitReport>& report) {
    if (!report.has_value()) {
        return false;
    }
    return !report->batch_id.is_nil()
        || report->batch_task_id.has_value()
        || report->diagnostics_task_id.has_value()
        || report->recovery_task_id.has_value()
        || (report->batch_task.has_value() && background_task_active(*report->batch_task))
        || (report->diagnostics_task.has_value() && background_task_active(*report->diagnostics_task))
        || (report->recovery_task.has_value() && background_task_active(*report->recovery_task));
}

std::optional<DeviceBackendWorkflowReportView> describe_scene_render_workflow_view(
    render::DeviceBackendProductionRuntime* runtime,
    const std::optional<DeviceBackendWorkflowCommitReport>& report) {
    if (runtime == nullptr) {
        if (!report.has_value()) {
            return std::nullopt;
        }
        auto session = make_scene_render_production_session(runtime);
        return session.describe_workflow_commit_report(*report);
    }

    auto session = make_scene_render_production_session(runtime);
    if (!report.has_value()) {
        auto refreshed = session.refresh_last_commit_report_view({});
        if (refreshed.ok()) {
            return refreshed.value();
        }
        return session.describe_last_commit_report();
    }

    auto refreshed = session.refresh_workflow_commit_report(*report, {});
    if (refreshed.ok()) {
        return session.describe_workflow_commit_report(refreshed.value());
    }

    return session.describe_workflow_commit_report(*report);
}

void apply_workflow_view_to_deferred_status(
    SceneRenderDeferredStatusView& view,
    const DeviceBackendWorkflowReportView& workflow_view) {
    view.workflow_view = workflow_view;
    view.runtime_state_available = true;
    view.module_state = workflow_view.module_state;
    if (!workflow_view.batch_id.is_nil()) {
        view.batch_id = workflow_view.batch_id;
    }
    if (workflow_view.batch_task_id.has_value()) {
        view.batch_task_id = workflow_view.batch_task_id;
    }
    if (workflow_view.batch_task.has_value()) {
        view.batch_task = workflow_view.batch_task;
    }
    if (workflow_view.batch_record.has_value()) {
        view.batch_record = workflow_view.batch_record;
    }
    view.diagnostics_task_id = workflow_view.diagnostics_task_id;
    view.diagnostics_task = workflow_view.diagnostics_task;
    view.recovery_task_id = workflow_view.recovery_task_id;
    view.recovery_task = workflow_view.recovery_task;
    view.latest_background_task_id = workflow_view.latest_background_task_id;
    view.latest_background_task = workflow_view.latest_background_task;
    view.background_task_count = workflow_view.background_task_count;
    view.resolved_background_task_count = workflow_view.resolved_background_task_count;
    view.active_background_task_count = workflow_view.active_background_task_count;
    view.completed_background_task_count = workflow_view.completed_background_task_count;
    view.failed_background_task_count = workflow_view.failed_background_task_count;
    view.cancelled_background_task_count = workflow_view.cancelled_background_task_count;
    view.background_tasks_resolved = workflow_view.background_tasks_resolved;
    view.has_background_activity = workflow_view.has_background_activity;
    view.has_failed_background_activity = workflow_view.has_failed_background_activity;
    view.background_activity_completed = workflow_view.background_activity_completed;
    view.processed_background_tasks = workflow_view.processed_background_tasks;
    if (!workflow_view.snapshot_summary.empty()) {
        view.summary = workflow_view.snapshot_summary;
    } else if (!workflow_view.summary.empty()) {
        view.summary = workflow_view.summary;
    }

    write_task_fields(
        view.batch_task,
        view.batch_name,
        view.batch_task_state,
        view.batch_task_error);
    if (view.batch_record.has_value()) {
        view.batch_name = view.batch_record->name;
        view.batch_state = render::device_backend_batch_state_name(view.batch_record->state);
    } else if (view.deferred) {
        view.batch_state = view.batch_task_state.empty() ? "queued" : view.batch_task_state;
    }

    write_task_fields(
        view.diagnostics_task,
        view.diagnostics_task_name,
        view.diagnostics_task_state,
        view.diagnostics_task_error);
    write_task_fields(
        view.recovery_task,
        view.recovery_task_name,
        view.recovery_task_state,
        view.recovery_task_error);
    write_task_fields(
        view.latest_background_task,
        view.latest_background_task_name,
        view.latest_background_task_state,
        view.latest_background_task_error);
    if (!workflow_view.latest_background_task_name.empty()) {
        view.latest_background_task_name = workflow_view.latest_background_task_name;
    }
    if (!workflow_view.latest_background_task_state.empty()) {
        view.latest_background_task_state = workflow_view.latest_background_task_state;
    }
}

bool deferred_status_has_render_scope(
    const SceneRenderDeferredStatusView& view,
    const std::optional<DeviceBackendWorkflowCommitReport>& workflow_report) {
    return !view.profile_id.is_nil()
        || !view.batch_id.is_nil()
        || view.batch_task_id.has_value()
        || view.batch_task.has_value()
        || view.batch_record.has_value()
        || workflow_report.has_value();
}

bool task_id_matches(
    const render::DeviceBackendBackgroundTask& task,
    const std::optional<render::DeviceBackendTaskId>& task_id) {
    return task_id.has_value() && task.id == *task_id;
}

bool task_id_matches(
    const std::optional<render::DeviceBackendTaskId>& lhs,
    const std::optional<render::DeviceBackendTaskId>& rhs) {
    return lhs.has_value() && rhs.has_value() && *lhs == *rhs;
}

bool task_matches_deferred_status_scope(
    const std::optional<render::DeviceBackendBackgroundTask>& task,
    const SceneRenderDeferredStatusView& view) {
    if (!task.has_value()) {
        return false;
    }
    if (!view.profile_id.is_nil()
        && !task->profile_id.is_nil()
        && task->profile_id == view.profile_id) {
        return true;
    }
    if (!view.batch_id.is_nil()
        && task->batch_id.has_value()
        && *task->batch_id == view.batch_id) {
        return true;
    }
    return task_id_matches(*task, view.batch_task_id)
        || task_id_matches(*task, view.diagnostics_task_id)
        || task_id_matches(*task, view.recovery_task_id)
        || task_id_matches(*task, view.latest_background_task_id);
}

bool workflow_view_matches_deferred_status_scope(
    const DeviceBackendWorkflowReportView& workflow_view,
    const SceneRenderDeferredStatusView& view,
    bool has_render_scoped_identity) {
    if (!has_render_scoped_identity) {
        return false;
    }

    bool matched = false;
    if (!view.profile_id.is_nil() && !workflow_view.profile_id.is_nil()) {
        if (workflow_view.profile_id != view.profile_id) {
            return false;
        }
        matched = true;
    }

    if (!view.batch_id.is_nil()) {
        const bool workflow_batch_matches =
            workflow_view.batch_id == view.batch_id
            || (workflow_view.batch_record.has_value()
                && workflow_view.batch_record->batch_id == view.batch_id)
            || (workflow_view.batch_task.has_value()
                && workflow_view.batch_task->batch_id.has_value()
                && *workflow_view.batch_task->batch_id == view.batch_id);
        if (!workflow_batch_matches) {
            return false;
        }
        matched = true;
    }

    if (view.batch_task_id.has_value()) {
        const bool workflow_task_matches =
            task_id_matches(workflow_view.batch_task_id, view.batch_task_id)
            || task_matches_deferred_status_scope(workflow_view.batch_task, view);
        if (!workflow_task_matches) {
            return false;
        }
        matched = true;
    }

    if (view.diagnostics_task_id.has_value()) {
        const bool workflow_task_matches =
            task_id_matches(workflow_view.diagnostics_task_id, view.diagnostics_task_id)
            || task_matches_deferred_status_scope(workflow_view.diagnostics_task, view);
        if (!workflow_task_matches) {
            return false;
        }
        matched = true;
    }

    if (view.recovery_task_id.has_value()) {
        const bool workflow_task_matches =
            task_id_matches(workflow_view.recovery_task_id, view.recovery_task_id)
            || task_matches_deferred_status_scope(workflow_view.recovery_task, view);
        if (!workflow_task_matches) {
            return false;
        }
        matched = true;
    }

    if (view.latest_background_task_id.has_value()) {
        const bool workflow_task_matches =
            task_id_matches(
                workflow_view.latest_background_task_id,
                view.latest_background_task_id)
            || task_matches_deferred_status_scope(
                workflow_view.latest_background_task,
                view);
        if (!workflow_task_matches) {
            return false;
        }
        matched = true;
    }

    return matched;
}

bool background_task_matches_deferred_status_scope(
    const render::DeviceBackendBackgroundTask& task,
    const SceneRenderDeferredStatusView& view,
    bool has_render_scoped_identity) {
    if (!has_render_scoped_identity) {
        return true;
    }
    const bool has_batch_or_task_scope =
        !view.batch_id.is_nil()
        || view.batch_task_id.has_value()
        || view.diagnostics_task_id.has_value()
        || view.recovery_task_id.has_value()
        || view.latest_background_task_id.has_value();
    if (task_id_matches(task, view.batch_task_id)
        || task_id_matches(task, view.diagnostics_task_id)
        || task_id_matches(task, view.recovery_task_id)
        || task_id_matches(task, view.latest_background_task_id)) {
        return true;
    }
    if (!view.batch_id.is_nil()
        && task.batch_id.has_value()
        && *task.batch_id == view.batch_id) {
        return true;
    }
    if (has_batch_or_task_scope) {
        return false;
    }
    return !view.profile_id.is_nil() && task.profile_id == view.profile_id;
}

std::optional<DeviceBackendWorkspaceEntryView> refresh_scene_render_workspace_entry_view(
    render::DeviceBackendProductionRuntime* runtime) {
    if (runtime == nullptr) {
        return std::nullopt;
    }

    auto session = make_scene_render_production_session(runtime);
    auto workspace_view =
        session.refresh_workspace_entry_view(scene_render_workspace_context(*runtime));
    if (!workspace_view.ok()) {
        return std::nullopt;
    }
    return workspace_view.value();
}

StableId resolved_project_id(const SceneRenderRequest& request) {
    if (!request.project_id.is_nil()) {
        return request.project_id;
    }
    return request.route.project.object_id;
}

StableId resolved_timeline_id(const SceneRenderRequest& request) {
    if (!request.timeline_id.is_nil()) {
        return request.timeline_id;
    }
    return request.route.timeline.object_id;
}

StableId resolved_history_id(const SceneRenderRequest& request) {
    if (!request.history_id.is_nil()) {
        return request.history_id;
    }
    return request.route.history.object_id;
}

StableId resolved_delivery_id(const SceneRenderRequest& request) {
    if (!request.delivery_id.is_nil()) {
        return request.delivery_id;
    }
    return request.route.delivery.object_id;
}

algo::Vec3 material_base_color(const Material& material, f32 ambient_light) {
    algo::Vec3 color = material.emissive + material.diffuse * ambient_light;
    if (color.length_sq() <= kEpsilon) {
        color = material.diffuse;
    }
    return clamp_color(color);
}

f32 point_light_attenuation(const Light& light, f32 distance) {
    const f32 denominator =
        light.attenuation_constant
        + light.attenuation_linear * distance
        + light.attenuation_quadratic * distance * distance;
    if (denominator <= kEpsilon) {
        return 1.0f;
    }
    return 1.0f / denominator;
}

f32 spot_light_factor(const Light& light, const algo::Vec3& light_direction, const algo::Vec3& to_point) {
    const f32 cos_angle = safe_normalize(light_direction).dot(safe_normalize(to_point));
    constexpr f32 kDegreesToRadians = std::numbers::pi_v<f32> / 180.0f;
    const f32 outer_cos = std::cos(light.outer_cone_deg * 0.5f * kDegreesToRadians);
    const f32 inner_cos = std::cos(light.inner_cone_deg * 0.5f * kDegreesToRadians);
    if (cos_angle <= outer_cos) {
        return 0.0f;
    }
    if (cos_angle >= inner_cos) {
        return 1.0f;
    }
    const f32 t = (cos_angle - outer_cos) / std::max(inner_cos - outer_cos, kEpsilon);
    return clamp01(t);
}

algo::Vec3 shade_mesh(
    const SceneRenderSnapshot& snapshot,
    const MeshRenderItem& item,
    const algo::Vec3& world_position,
    algo::Vec3 normal) {
    if (item.mesh == nullptr) {
        return {1.0f, 0.0f, 1.0f};
    }

    const auto& material = item.mesh->material;
    algo::Vec3 shaded = material_base_color(material, snapshot.settings.ambient_light);
    if (!snapshot.settings.enable_lighting) {
        return shaded;
    }

    normal = safe_normalize(normal);
    const algo::Vec3 view_dir =
        safe_normalize(snapshot.plan.camera.world_position - world_position);

    for (const auto& light_item : snapshot.plan.lights) {
        if (light_item.light == nullptr) {
            continue;
        }

        const auto& light = *light_item.light;
        algo::Vec3 light_dir{0.0f, 0.0f, -1.0f};
        f32 attenuation = 1.0f;
        f32 cone_factor = 1.0f;

        switch (light.light_type()) {
            case Light::LightType::Ambient:
                shaded += material.diffuse * light.color * light.intensity;
                continue;
            case Light::LightType::Directional:
                light_dir = safe_normalize(-light_item.world_direction);
                break;
            case Light::LightType::Point:
            case Light::LightType::Spot: {
                const algo::Vec3 to_light = light_item.world_position - world_position;
                const f32 distance = to_light.length();
                if (distance > light.range) {
                    continue;
                }
                light_dir = safe_normalize(to_light);
                attenuation = point_light_attenuation(light, distance);
                if (light.light_type() == Light::LightType::Spot) {
                    cone_factor =
                        spot_light_factor(light, -light_item.world_direction, -light_dir);
                }
                break;
            }
        }

        const f32 diffuse_factor = std::max(0.0f, normal.dot(light_dir));
        if (diffuse_factor <= 0.0f) {
            continue;
        }

        const algo::Vec3 half_vector = safe_normalize(light_dir + view_dir, light_dir);
        const f32 specular_factor =
            std::pow(std::max(0.0f, normal.dot(half_vector)), std::max(material.shininess, 1.0f))
            * 0.25f;
        shaded += (
            material.diffuse * light.color * diffuse_factor
            + material.specular * light.color * specular_factor)
            * (light.intensity * attenuation * cone_factor);
    }

    return clamp_color(shaded);
}

void blend_pixel(
    RasterState& raster,
    i32 x,
    i32 y,
    f32 depth,
    const algo::Vec3& rgb,
    f32 alpha,
    bool write_depth) {
    if (x < 0 || x >= raster.width || y < 0 || y >= raster.height) {
        return;
    }
    if (!std::isfinite(depth) || depth < 0.0f || depth > 1.0f) {
        return;
    }

    const size_t index = static_cast<size_t>(y) * static_cast<size_t>(raster.width)
        + static_cast<size_t>(x);
    if (depth > raster.depth[index] + kEpsilon) {
        return;
    }

    algo::Vec4& dst = raster.color[index];
    const f32 src_alpha = clamp01(alpha);
    const f32 out_alpha = src_alpha + dst.w * (1.0f - src_alpha);

    if (out_alpha <= kEpsilon) {
        dst = {0.0f, 0.0f, 0.0f, 0.0f};
    } else {
        const f32 inv_alpha = 1.0f / out_alpha;
        dst.x = (rgb.x * src_alpha + dst.x * dst.w * (1.0f - src_alpha)) * inv_alpha;
        dst.y = (rgb.y * src_alpha + dst.y * dst.w * (1.0f - src_alpha)) * inv_alpha;
        dst.z = (rgb.z * src_alpha + dst.z * dst.w * (1.0f - src_alpha)) * inv_alpha;
        dst.w = out_alpha;
    }

    if (write_depth) {
        raster.depth[index] = depth;
    }
}

void draw_line(
    RasterState& raster,
    const algo::Vec2& from,
    const algo::Vec2& to,
    f32 depth_from,
    f32 depth_to,
    const algo::Vec3& color,
    f32 alpha,
    bool write_depth) {
    if (!is_finite_vec2(from) || !is_finite_vec2(to)) {
        return;
    }

    const f32 dx = to.x - from.x;
    const f32 dy = to.y - from.y;
    const i32 steps = std::max(
        1,
        static_cast<i32>(std::ceil(std::max(std::abs(dx), std::abs(dy)))));
    for (i32 step = 0; step <= steps; ++step) {
        const f32 t = static_cast<f32>(step) / static_cast<f32>(steps);
        const f32 x = from.x + dx * t;
        const f32 y = from.y + dy * t;
        const f32 depth = depth_from + (depth_to - depth_from) * t;
        blend_pixel(
            raster,
            static_cast<i32>(std::round(x)),
            static_cast<i32>(std::round(y)),
            depth,
            color,
            alpha,
            write_depth);
    }
}

void rasterize_triangle(
    RasterState& raster,
    const ScreenVertex& a,
    const ScreenVertex& b,
    const ScreenVertex& c,
    const algo::Vec3& color,
    f32 alpha,
    bool write_depth,
    bool wireframe) {
    if (wireframe) {
        draw_line(raster, a.screen, b.screen, a.depth, b.depth, color, alpha, write_depth);
        draw_line(raster, b.screen, c.screen, b.depth, c.depth, color, alpha, write_depth);
        draw_line(raster, c.screen, a.screen, c.depth, a.depth, color, alpha, write_depth);
        return;
    }

    const f32 area =
        (b.screen.x - a.screen.x) * (c.screen.y - a.screen.y)
        - (b.screen.y - a.screen.y) * (c.screen.x - a.screen.x);
    if (std::abs(area) <= kEpsilon) {
        return;
    }
    const f32 inv_area = 1.0f / area;

    const i32 min_x = std::max(
        0,
        static_cast<i32>(std::floor(std::min({a.screen.x, b.screen.x, c.screen.x}))));
    const i32 max_x = std::min(
        raster.width - 1,
        static_cast<i32>(std::ceil(std::max({a.screen.x, b.screen.x, c.screen.x}))));
    const i32 min_y = std::max(
        0,
        static_cast<i32>(std::floor(std::min({a.screen.y, b.screen.y, c.screen.y}))));
    const i32 max_y = std::min(
        raster.height - 1,
        static_cast<i32>(std::ceil(std::max({a.screen.y, b.screen.y, c.screen.y}))));

    for (i32 y = min_y; y <= max_y; ++y) {
        for (i32 x = min_x; x <= max_x; ++x) {
            const f32 px = static_cast<f32>(x) + 0.5f;
            const f32 py = static_cast<f32>(y) + 0.5f;

            const f32 w0 =
                ((b.screen.x - px) * (c.screen.y - py)
                 - (b.screen.y - py) * (c.screen.x - px)) * inv_area;
            const f32 w1 =
                ((c.screen.x - px) * (a.screen.y - py)
                 - (c.screen.y - py) * (a.screen.x - px)) * inv_area;
            const f32 w2 = 1.0f - w0 - w1;

            if (w0 < -kEpsilon || w1 < -kEpsilon || w2 < -kEpsilon) {
                continue;
            }

            const f32 depth = w0 * a.depth + w1 * b.depth + w2 * c.depth;
            blend_pixel(raster, x, y, depth, color, alpha, write_depth);
        }
    }
}

ScreenVertex project_vertex(
    const RenderCameraView& camera,
    const RenderSettings& settings,
    const algo::Vec3& world_position,
    const algo::Vec3& world_normal,
    const algo::Vec2& uv) {
    const algo::Vec3 ndc = camera.view_projection.transform_point(world_position);
    ScreenVertex vertex;
    vertex.screen.x = (ndc.x * 0.5f + 0.5f) * static_cast<f32>(settings.width - 1);
    vertex.screen.y = (1.0f - (ndc.y * 0.5f + 0.5f)) * static_cast<f32>(settings.height - 1);
    vertex.world = world_position;
    vertex.normal = safe_normalize(world_normal);
    vertex.uv = uv;
    vertex.depth = clamp01((ndc.z + 1.0f) * 0.5f);
    return vertex;
}

Status validate_snapshot(const SceneRenderSnapshot& snapshot) {
    if (snapshot.scene == nullptr) {
        return Status::failed_precondition(
            "SceneRenderSnapshot requires a scene",
            kDomain);
    }
    HOLA_TRY(snapshot.settings.validate());
    if (snapshot.plan.camera.camera == nullptr) {
        return Status::failed_precondition(
            "SceneRenderSnapshot requires an active camera",
            kDomain);
    }
    if (snapshot.active_camera == nullptr) {
        return Status::failed_precondition(
            "SceneRenderSnapshot lost the active camera binding",
            kDomain);
    }
    return {};
}

SceneRenderBackendSelection build_backend_selection(
    const SceneRenderRequest& request) {
    SceneRenderBackendSelection backend;
    backend.background_batch = is_background_mode(request);
    backend.intent = render::make_scene3d_device_backend_intent(
        request.name,
        request.settings,
        resolved_project_id(request),
        resolved_timeline_id(request),
        resolved_history_id(request),
        resolved_delivery_id(request),
        backend.background_batch,
        request.require_compute);
    backend.summary = should_bind_device_backend(request)
        ? "device backend intent prepared"
        : "using in-process CPU Scene3D renderer";
    return backend;
}

Result<SceneRenderBackendSelection> resolve_backend_selection(
    const SceneRenderRequest& request) {
    SceneRenderBackendSelection backend = build_backend_selection(request);
    if (!should_bind_device_backend(request)) {
        return backend;
    }
    backend.activated = !backend.background_batch && request.activate_device_backend;

    auto session = make_scene_render_production_session(request.backend_runtime);
    auto workflow_request = make_scene_render_workflow_request(request, backend.background_batch);
    auto workflow_session = session.begin_workflow(workflow_request);
    if (!workflow_session.ok()) {
        return workflow_session.error();
    }

    auto report = session.commit_workflow(workflow_session.value());
    if (!report.ok()) {
        return report.error();
    }
    if (!report.value().status.ok()) {
        return report.value().status;
    }

    apply_workflow_report_to_backend_selection(backend, report.value());
    materialize_scene_render_runtime_device(backend, request.backend_runtime);
    return backend;
}

Result<RasterState> make_raster_state(const RenderSettings& settings) {
    HOLA_TRY(settings.validate());

    RasterState raster;
    raster.width = settings.width;
    raster.height = settings.height;
    raster.color.resize(
        static_cast<size_t>(settings.width) * static_cast<size_t>(settings.height),
        {
            settings.background_color.x,
            settings.background_color.y,
            settings.background_color.z,
            1.0f,
        });
    raster.depth.resize(
        static_cast<size_t>(settings.width) * static_cast<size_t>(settings.height),
        1.0f);
    return raster;
}

Result<void> render_mesh_item(
    const SceneRenderSnapshot& snapshot,
    const MeshRenderItem& item,
    bool transparent_pass,
    RasterState& raster,
    std::vector<SceneRenderPassTrace>& trace) {
    if (item.node == nullptr || item.mesh == nullptr) {
        return Status::failed_precondition(
            "SceneRenderPlan mesh pass contains an incomplete mesh item",
            kDomain);
    }

    trace.push_back({
        transparent_pass ? SceneRenderPassKind::Transparent : SceneRenderPassKind::Opaque,
        safe_name(item.node, "mesh"),
        item.camera_distance,
    });

    const auto& mesh = *item.mesh;
    if (mesh.vertices.empty() || mesh.indices.size() < 3) {
        return {};
    }

    const algo::Vec3 solid_color = material_base_color(mesh.material, snapshot.settings.ambient_light);
    const f32 alpha = clamp01(mesh.material.opacity);
    const bool write_depth = !transparent_pass;

    for (size_t index = 0; index + 2 < mesh.indices.size(); index += 3) {
        const u32 i0 = mesh.indices[index];
        const u32 i1 = mesh.indices[index + 1];
        const u32 i2 = mesh.indices[index + 2];
        if (i0 >= mesh.vertices.size() || i1 >= mesh.vertices.size() || i2 >= mesh.vertices.size()) {
            continue;
        }

        const auto& v0 = mesh.vertices[i0];
        const auto& v1 = mesh.vertices[i1];
        const auto& v2 = mesh.vertices[i2];

        const algo::Vec3 world0 = item.world_matrix.transform_point(v0.position);
        const algo::Vec3 world1 = item.world_matrix.transform_point(v1.position);
        const algo::Vec3 world2 = item.world_matrix.transform_point(v2.position);
        const algo::Vec3 face_normal =
            safe_normalize((world1 - world0).cross(world2 - world0));
        const algo::Vec3 centroid = (world0 + world1 + world2) / 3.0f;
        const algo::Vec3 to_camera = snapshot.plan.camera.world_position - centroid;
        if (snapshot.settings.backface_cull && face_normal.dot(to_camera) <= 0.0f) {
            continue;
        }

        const algo::Vec3 normal0 = safe_normalize(item.world_matrix.transform_vector(v0.normal), face_normal);
        const algo::Vec3 normal1 = safe_normalize(item.world_matrix.transform_vector(v1.normal), face_normal);
        const algo::Vec3 normal2 = safe_normalize(item.world_matrix.transform_vector(v2.normal), face_normal);

        const ScreenVertex projected0 = project_vertex(
            snapshot.plan.camera,
            snapshot.settings,
            world0,
            normal0,
            v0.uv);
        const ScreenVertex projected1 = project_vertex(
            snapshot.plan.camera,
            snapshot.settings,
            world1,
            normal1,
            v1.uv);
        const ScreenVertex projected2 = project_vertex(
            snapshot.plan.camera,
            snapshot.settings,
            world2,
            normal2,
            v2.uv);

        const algo::Vec3 shaded =
            shade_mesh(snapshot, item, centroid, (normal0 + normal1 + normal2) / 3.0f);
        const algo::Vec3 final_color = clamp_color(shaded * solid_color);
        rasterize_triangle(
            raster,
            projected0,
            projected1,
            projected2,
            final_color,
            alpha,
            write_depth,
            snapshot.settings.wireframe);
    }

    return {};
}

Result<void> render_particle_item(
    const SceneRenderSnapshot& snapshot,
    const ParticleRenderItem& item,
    RasterState& raster,
    std::vector<SceneRenderPassTrace>& trace) {
    if (item.node == nullptr) {
        return Status::failed_precondition(
            "SceneRenderPlan particle pass contains an incomplete particle emitter item",
            kDomain);
    }

    trace.push_back({
        SceneRenderPassKind::Particle,
        safe_name(item.node, "particles"),
        item.camera_distance,
    });

    const auto& particles = item.node->particle_system().alive_particles();
    std::vector<const Particle*> sorted_particles;
    sorted_particles.reserve(particles.size());
    for (const auto& particle : particles) {
        sorted_particles.push_back(&particle);
    }
    std::sort(
        sorted_particles.begin(),
        sorted_particles.end(),
        [&](const Particle* lhs, const Particle* rhs) {
            if (lhs == nullptr || rhs == nullptr) {
                return lhs != nullptr;
            }
            const algo::Vec3 lhs_world = item.node->world_matrix().transform_point(lhs->position);
            const algo::Vec3 rhs_world = item.node->world_matrix().transform_point(rhs->position);
            return snapshot.plan.camera.world_position.distance(lhs_world)
                > snapshot.plan.camera.world_position.distance(rhs_world);
        });

    for (const Particle* particle : sorted_particles) {
        if (particle == nullptr || !particle->alive()) {
            continue;
        }

        const algo::Vec3 world_position =
            item.node->world_matrix().transform_point(particle->position);
        const ScreenVertex projected = project_vertex(
            snapshot.plan.camera,
            snapshot.settings,
            world_position,
            {0.0f, 0.0f, 1.0f},
            {});

        const f32 radius = std::max(
            1.0f,
            particle->size * static_cast<f32>(std::min(raster.width, raster.height)) * 0.25f);
        const i32 min_x = std::max(0, static_cast<i32>(std::floor(projected.screen.x - radius)));
        const i32 max_x = std::min(
            raster.width - 1,
            static_cast<i32>(std::ceil(projected.screen.x + radius)));
        const i32 min_y = std::max(0, static_cast<i32>(std::floor(projected.screen.y - radius)));
        const i32 max_y = std::min(
            raster.height - 1,
            static_cast<i32>(std::ceil(projected.screen.y + radius)));

        for (i32 y = min_y; y <= max_y; ++y) {
            for (i32 x = min_x; x <= max_x; ++x) {
                const f32 dx = static_cast<f32>(x) + 0.5f - projected.screen.x;
                const f32 dy = static_cast<f32>(y) + 0.5f - projected.screen.y;
                const f32 distance_sq = dx * dx + dy * dy;
                if (distance_sq > radius * radius) {
                    continue;
                }
                const f32 softness = 1.0f - clamp01(std::sqrt(distance_sq) / radius);
                blend_pixel(
                    raster,
                    x,
                    y,
                    projected.depth,
                    clamp_color(particle->color),
                    clamp01(particle->alpha) * softness,
                    false);
            }
        }
    }

    return {};
}

Result<std::shared_ptr<img::Image>> finalize_image(const RasterState& raster) {
    auto image = img::Image::create(raster.width, raster.height, PixelFormat::RGBA8);
    if (!image.ok()) {
        return image.error();
    }

    for (i32 y = 0; y < raster.height; ++y) {
        u8* row = image.value()->row(y);
        for (i32 x = 0; x < raster.width; ++x) {
            const size_t index =
                static_cast<size_t>(y) * static_cast<size_t>(raster.width)
                + static_cast<size_t>(x);
            const algo::Vec4 color = raster.color[index];
            row[x * 4 + 0] = static_cast<u8>(std::round(clamp01(color.x) * 255.0f));
            row[x * 4 + 1] = static_cast<u8>(std::round(clamp01(color.y) * 255.0f));
            row[x * 4 + 2] = static_cast<u8>(std::round(clamp01(color.z) * 255.0f));
            row[x * 4 + 3] = static_cast<u8>(std::round(clamp01(color.w) * 255.0f));
        }
    }
    return image.value();
}

bool background_task_changed(
    const std::optional<render::DeviceBackendBackgroundTask>& lhs,
    const std::optional<render::DeviceBackendBackgroundTask>& rhs) {
    if (lhs.has_value() != rhs.has_value()) {
        return true;
    }
    if (!lhs.has_value()) {
        return false;
    }
    return lhs->id != rhs->id
        || lhs->state != rhs->state
        || lhs->last_error != rhs->last_error
        || lhs->started_at_ms != rhs->started_at_ms
        || lhs->finished_at_ms != rhs->finished_at_ms
        || lhs->batch_id != rhs->batch_id;
}

bool batch_record_changed(
    const std::optional<render::DeviceBackendBatchRecord>& lhs,
    const std::optional<render::DeviceBackendBatchRecord>& rhs) {
    if (lhs.has_value() != rhs.has_value()) {
        return true;
    }
    if (!lhs.has_value()) {
        return false;
    }
    return lhs->batch_id != rhs->batch_id
        || lhs->name != rhs->name
        || lhs->state != rhs->state
        || lhs->completed_timestamp != rhs->completed_timestamp
        || lhs->completed_profiles != rhs->completed_profiles
        || lhs->failed_profiles != rhs->failed_profiles
        || lhs->errors != rhs->errors;
}

const render::DeviceBackendIssue* primary_diagnostics_issue(
    const render::DeviceBackendDiagnostics& diagnostics) {
    const render::DeviceBackendIssue* selected = nullptr;
    for (const auto& issue : diagnostics.issues) {
        if (selected == nullptr
            || static_cast<i32>(issue.severity) > static_cast<i32>(selected->severity)) {
            selected = &issue;
        }
    }
    return selected;
}

std::string summarize_diagnostics(
    const render::DeviceBackendDiagnostics& diagnostics) {
    const auto* issue = primary_diagnostics_issue(diagnostics);
    if (issue != nullptr) {
        std::string summary = issue->message.empty() ? issue->code : issue->message;
        if (summary.empty()) {
            summary = render::device_backend_issue_severity_name(issue->severity);
        }
        if (diagnostics.issues.size() > 1) {
            summary += " (+";
            summary += std::to_string(diagnostics.issues.size() - 1);
            summary += " more)";
        }
        return summary;
    }
    if (diagnostics.health == render::DeviceBackendHealth::Healthy) {
        return {};
    }
    return render::device_backend_health_name(diagnostics.health);
}

bool workflow_report_changed(
    const std::optional<DeviceBackendWorkflowCommitReport>& lhs,
    const std::optional<DeviceBackendWorkflowCommitReport>& rhs) {
    if (lhs.has_value() != rhs.has_value()) {
        return true;
    }
    if (!lhs.has_value()) {
        return false;
    }
    return lhs->workflow_id != rhs->workflow_id
        || lhs->batch_id != rhs->batch_id
        || lhs->batch_task_id != rhs->batch_task_id
        || lhs->diagnostics_task_id != rhs->diagnostics_task_id
        || lhs->recovery_task_id != rhs->recovery_task_id
        || lhs->processed_background_tasks != rhs->processed_background_tasks
        || lhs->status.code() != rhs->status.code()
        || lhs->status.domain() != rhs->status.domain()
        || lhs->status.message() != rhs->status.message()
        || lhs->snapshot.module_state != rhs->snapshot.module_state
        || lhs->snapshot.summary != rhs->snapshot.summary
        || background_task_changed(lhs->batch_task, rhs->batch_task)
        || background_task_changed(lhs->diagnostics_task, rhs->diagnostics_task)
        || background_task_changed(lhs->recovery_task, rhs->recovery_task)
        || batch_record_changed(lhs->batch_record, rhs->batch_record);
}

bool binding_context_changed(
    const DeviceBackendBindingContext& lhs,
    const DeviceBackendBindingContext& rhs) {
    return lhs.binding_key != rhs.binding_key
        || lhs.surface != rhs.surface
        || lhs.kind != rhs.kind
        || lhs.primary_path != rhs.primary_path
        || lhs.recovery_path != rhs.recovery_path
        || lhs.display_name != rhs.display_name
        || lhs.modified != rhs.modified
        || lhs.restore_on_launch != rhs.restore_on_launch
        || lhs.write_primary_copy != rhs.write_primary_copy
        || lhs.write_recovery_copy != rhs.write_recovery_copy;
}

bool workflow_report_view_changed(
    const std::optional<DeviceBackendWorkflowReportView>& lhs,
    const std::optional<DeviceBackendWorkflowReportView>& rhs) {
    if (lhs.has_value() != rhs.has_value()) {
        return true;
    }
    if (!lhs.has_value()) {
        return false;
    }
    return lhs->workflow_id != rhs->workflow_id
        || lhs->profile_id != rhs->profile_id
        || lhs->workflow_key != rhs->workflow_key
        || lhs->actor != rhs->actor
        || lhs->kind != rhs->kind
        || lhs->started_at_ms != rhs->started_at_ms
        || lhs->finished_at_ms != rhs->finished_at_ms
        || lhs->summary != rhs->summary
        || lhs->fact_prefix != rhs->fact_prefix
        || binding_context_changed(lhs->workspace, rhs->workspace)
        || lhs->module_state != rhs->module_state
        || lhs->snapshot_summary != rhs->snapshot_summary
        || lhs->batch_id != rhs->batch_id
        || lhs->batch_task_id != rhs->batch_task_id
        || background_task_changed(lhs->batch_task, rhs->batch_task)
        || batch_record_changed(lhs->batch_record, rhs->batch_record)
        || lhs->diagnostics_task_id != rhs->diagnostics_task_id
        || background_task_changed(lhs->diagnostics_task, rhs->diagnostics_task)
        || lhs->recovery_task_id != rhs->recovery_task_id
        || background_task_changed(lhs->recovery_task, rhs->recovery_task)
        || lhs->latest_background_task_id != rhs->latest_background_task_id
        || lhs->latest_background_task_name != rhs->latest_background_task_name
        || lhs->latest_background_task_state != rhs->latest_background_task_state
        || background_task_changed(lhs->latest_background_task, rhs->latest_background_task)
        || lhs->background_task_count != rhs->background_task_count
        || lhs->resolved_background_task_count != rhs->resolved_background_task_count
        || lhs->active_background_task_count != rhs->active_background_task_count
        || lhs->completed_background_task_count != rhs->completed_background_task_count
        || lhs->failed_background_task_count != rhs->failed_background_task_count
        || lhs->cancelled_background_task_count != rhs->cancelled_background_task_count
        || lhs->background_tasks_resolved != rhs->background_tasks_resolved
        || lhs->has_background_activity != rhs->has_background_activity
        || lhs->has_failed_background_activity != rhs->has_failed_background_activity
        || lhs->background_activity_completed != rhs->background_activity_completed
        || lhs->processed_background_tasks != rhs->processed_background_tasks
        || lhs->rollback_attempted != rhs->rollback_attempted
        || lhs->rolled_back_on_failure != rhs->rolled_back_on_failure
        || lhs->sync_workspace_entry_enabled != rhs->sync_workspace_entry_enabled
        || lhs->sync_session_facts_enabled != rhs->sync_session_facts_enabled
        || lhs->publish_module_record_enabled != rhs->publish_module_record_enabled
        || lhs->synced_workspace_entry != rhs->synced_workspace_entry
        || lhs->synced_session_facts != rhs->synced_session_facts
        || lhs->published_module_record != rhs->published_module_record
        || lhs->rollback_status.code() != rhs->rollback_status.code()
        || lhs->rollback_status.domain() != rhs->rollback_status.domain()
        || lhs->rollback_status.message() != rhs->rollback_status.message()
        || lhs->status.code() != rhs->status.code()
        || lhs->status.domain() != rhs->status.domain()
        || lhs->status.message() != rhs->status.message();
}

bool workspace_entry_view_changed(
    const std::optional<DeviceBackendWorkspaceEntryView>& lhs,
    const std::optional<DeviceBackendWorkspaceEntryView>& rhs) {
    if (lhs.has_value() != rhs.has_value()) {
        return true;
    }
    if (!lhs.has_value()) {
        return false;
    }
    return lhs->entry_id != rhs->entry_id
        || lhs->binding_key != rhs->binding_key
        || lhs->surface != rhs->surface
        || lhs->kind != rhs->kind
        || lhs->display_name != rhs->display_name
        || lhs->primary_path != rhs->primary_path
        || lhs->recovery_path != rhs->recovery_path
        || lhs->modified != rhs->modified
        || lhs->restore_on_launch != rhs->restore_on_launch
        || lhs->profile_count != rhs->profile_count
        || lhs->draft_count != rhs->draft_count
        || lhs->pending_task_count != rhs->pending_task_count
        || lhs->running_task_count != rhs->running_task_count
        || lhs->completed_task_count != rhs->completed_task_count
        || lhs->failed_task_count != rhs->failed_task_count
        || lhs->cancelled_task_count != rhs->cancelled_task_count
        || lhs->background_tasks_idle != rhs->background_tasks_idle
        || lhs->bridge_count != rhs->bridge_count
        || lhs->version_count != rhs->version_count
        || lhs->audit_count != rhs->audit_count
        || lhs->recovery_point_count != rhs->recovery_point_count
        || lhs->batch_count != rhs->batch_count
        || lhs->latest_batch_id != rhs->latest_batch_id
        || lhs->latest_batch_name != rhs->latest_batch_name
        || lhs->latest_batch_state != rhs->latest_batch_state
        || lhs->latest_batch_task_id != rhs->latest_batch_task_id
        || background_task_changed(lhs->latest_batch_task, rhs->latest_batch_task)
        || lhs->latest_diagnostics_task_id != rhs->latest_diagnostics_task_id
        || lhs->latest_diagnostics_task_name != rhs->latest_diagnostics_task_name
        || lhs->latest_diagnostics_task_state != rhs->latest_diagnostics_task_state
        || background_task_changed(lhs->latest_diagnostics_task, rhs->latest_diagnostics_task)
        || lhs->latest_recovery_task_id != rhs->latest_recovery_task_id
        || lhs->latest_recovery_task_name != rhs->latest_recovery_task_name
        || lhs->latest_recovery_task_state != rhs->latest_recovery_task_state
        || background_task_changed(lhs->latest_recovery_task, rhs->latest_recovery_task)
        || lhs->latest_task_id != rhs->latest_task_id
        || lhs->latest_task_name != rhs->latest_task_name
        || lhs->latest_task_state != rhs->latest_task_state
        || background_task_changed(lhs->latest_task, rhs->latest_task)
        || lhs->active_profile_id != rhs->active_profile_id
        || lhs->active_selection_id != rhs->active_selection_id
        || lhs->active_backend != rhs->active_backend
        || lhs->active_device_name != rhs->active_device_name
        || lhs->active_selection_degraded != rhs->active_selection_degraded
        || lhs->has_active_selection != rhs->has_active_selection
        || lhs->active_selection_validated != rhs->active_selection_validated
        || lhs->active_selection_revision != rhs->active_selection_revision
        || lhs->active_selection_timestamp != rhs->active_selection_timestamp
        || lhs->active_selection_rationale != rhs->active_selection_rationale
        || lhs->governance_health != rhs->governance_health
        || lhs->lifecycle_bound != rhs->lifecycle_bound
        || lhs->diagnostics_available != rhs->diagnostics_available
        || lhs->diagnostics_healthy != rhs->diagnostics_healthy
        || lhs->recovery_points_available != rhs->recovery_points_available
        || lhs->batch_ready != rhs->batch_ready
        || lhs->warning_count != rhs->warning_count
        || lhs->blocker_count != rhs->blocker_count
        || lhs->module_state != rhs->module_state
        || lhs->summary != rhs->summary
        || lhs->project_ids != rhs->project_ids
        || lhs->timeline_ids != rhs->timeline_ids
        || lhs->history_ids != rhs->history_ids
        || lhs->delivery_ids != rhs->delivery_ids
        || workflow_report_view_changed(lhs->last_workflow_view, rhs->last_workflow_view)
        || lhs->metadata_json != rhs->metadata_json
        || lhs->metadata_corrected != rhs->metadata_corrected
        || lhs->metadata_migrated != rhs->metadata_migrated;
}

} // namespace

const char* scene_render_execution_mode_name(SceneRenderExecutionMode mode) {
    switch (mode) {
        case SceneRenderExecutionMode::Runtime: return "runtime";
        case SceneRenderExecutionMode::Preview: return "preview";
        case SceneRenderExecutionMode::Export: return "export";
        case SceneRenderExecutionMode::BackgroundBatch: return "background_batch";
    }
    return "unknown";
}

const char* scene_render_pass_kind_name(SceneRenderPassKind pass) {
    switch (pass) {
        case SceneRenderPassKind::Opaque: return "opaque";
        case SceneRenderPassKind::Transparent: return "transparent";
        case SceneRenderPassKind::Particle: return "particle";
    }
    return "unknown";
}

SceneRenderPlanSummary summarize_scene_render_plan(const SceneRenderPlan& plan) {
    SceneRenderPlanSummary summary;
    summary.opaque_mesh_count = static_cast<i32>(plan.opaque_meshes.size());
    summary.transparent_mesh_count = static_cast<i32>(plan.transparent_meshes.size());
    summary.particle_emitter_count = static_cast<i32>(plan.particle_emitters.size());
    summary.light_count = static_cast<i32>(plan.lights.size());
    summary.draw_call_count = plan.total_draw_calls();
    summary.has_visible_content = plan.analysis.has_visible_content;
    summary.has_shadow_casters = plan.has_shadow_casters();
    if (!plan.opaque_meshes.empty()) {
        summary.pass_order.push_back(SceneRenderPassKind::Opaque);
    }
    if (!plan.transparent_meshes.empty()) {
        summary.pass_order.push_back(SceneRenderPassKind::Transparent);
    }
    if (!plan.particle_emitters.empty()) {
        summary.pass_order.push_back(SceneRenderPassKind::Particle);
    }
    return summary;
}

SceneRenderResult refresh_scene_render_result(const SceneRenderResult& result) {
    SceneRenderResult refreshed = result;
    auto* backend_runtime = refreshed.snapshot.backend_runtime;
    if (backend_runtime != nullptr && refreshed.snapshot.backend_selection.workflow_report.has_value()) {
        auto session = make_scene_render_production_session(backend_runtime);
        DeviceBackendWorkflowRefreshOptions options;
        // Background tasks are scheduled onto the device-backend worker when queued.
        // Scene render status refreshes must stay observational; forcing processing here can
        // block inside background-task update callbacks while the task that emitted the callback
        // is still running.
        options.process_background_tasks = false;
        auto workflow_report = session.refresh_workflow_commit_report(
            *refreshed.snapshot.backend_selection.workflow_report,
            options);
        if (workflow_report.ok()) {
            apply_workflow_report_to_backend_selection(
                refreshed.snapshot.backend_selection,
                workflow_report.value());
        }
    }
    if (auto workspace_view = refresh_scene_render_workspace_entry_view(backend_runtime);
        workspace_view.has_value()) {
        refreshed.workspace_entry_view = std::move(workspace_view);
    }
    refreshed.batch_id = refreshed.snapshot.backend_selection.batch_id;
    refreshed.batch_task_id = refreshed.snapshot.backend_selection.batch_task_id;
    refreshed.batch_task = refreshed.snapshot.backend_selection.batch_task;
    refreshed.batch_record = refreshed.snapshot.backend_selection.batch_record;
    refreshed.deferred = refreshed.batch_task_id.has_value();
    if (!refreshed.deferred || backend_runtime == nullptr) {
        sync_result_snapshot_backend_selection(refreshed);
        return refreshed;
    }

    if (refreshed.batch_task_id.has_value()) {
        if (auto batch_task = backend_runtime->background_task(*refreshed.batch_task_id)) {
            refreshed.batch_task = std::move(batch_task);
            if (refreshed.batch_id.is_nil() && refreshed.batch_task->batch_id.has_value()) {
                refreshed.batch_id = *refreshed.batch_task->batch_id;
            }
        }
    }

    StableId batch_id = refreshed.batch_id;
    if (batch_id.is_nil() && refreshed.batch_record.has_value()) {
        batch_id = refreshed.batch_record->batch_id;
    }
    if (!batch_id.is_nil()) {
        if (auto batch_record = backend_runtime->batch_record(batch_id)) {
            refreshed.batch_record = std::move(batch_record);
            refreshed.batch_id = refreshed.batch_record->batch_id;
        }
    }

    refresh_scene_render_runtime_activation(
        refreshed.snapshot.backend_selection,
        backend_runtime);

    sync_result_snapshot_backend_selection(refreshed);
    return refreshed;
}

bool deferred_scene_render_status_changed(
    const SceneRenderResult& lhs,
    const SceneRenderResult& rhs) {
    return lhs.deferred != rhs.deferred
        || lhs.batch_id != rhs.batch_id
        || lhs.batch_task_id != rhs.batch_task_id
        || background_task_changed(lhs.batch_task, rhs.batch_task)
        || batch_record_changed(lhs.batch_record, rhs.batch_record)
        || workflow_report_changed(
            lhs.snapshot.backend_selection.workflow_report,
            rhs.snapshot.backend_selection.workflow_report);
}

bool deferred_scene_render_status_view_changed(
    const std::optional<SceneRenderDeferredStatusView>& lhs,
    const std::optional<SceneRenderDeferredStatusView>& rhs) {
    if (lhs.has_value() != rhs.has_value()) {
        return true;
    }
    if (!lhs.has_value()) {
        return false;
    }
    return lhs->deferred != rhs->deferred
        || lhs->runtime_state_available != rhs->runtime_state_available
        || lhs->profile_id != rhs->profile_id
        || lhs->selection_id != rhs->selection_id
        || lhs->execution_backend != rhs->execution_backend
        || lhs->device_name != rhs->device_name
        || lhs->selection_degraded != rhs->selection_degraded
        || lhs->selection_validated != rhs->selection_validated
        || lhs->selection_rationale != rhs->selection_rationale
        || lhs->runtime_state != rhs->runtime_state
        || lhs->runtime_device_ready != rhs->runtime_device_ready
        || lhs->runtime_cpu_fallback != rhs->runtime_cpu_fallback
        || lhs->runtime_uses_active_selection != rhs->runtime_uses_active_selection
        || lhs->runtime_summary != rhs->runtime_summary
        || lhs->batch_id != rhs->batch_id
        || lhs->batch_name != rhs->batch_name
        || lhs->batch_state != rhs->batch_state
        || lhs->batch_task_id != rhs->batch_task_id
        || lhs->batch_task_state != rhs->batch_task_state
        || lhs->batch_task_error != rhs->batch_task_error
        || background_task_changed(lhs->batch_task, rhs->batch_task)
        || batch_record_changed(lhs->batch_record, rhs->batch_record)
        || lhs->diagnostics_task_id != rhs->diagnostics_task_id
        || lhs->diagnostics_task_name != rhs->diagnostics_task_name
        || lhs->diagnostics_task_state != rhs->diagnostics_task_state
        || lhs->diagnostics_task_error != rhs->diagnostics_task_error
        || background_task_changed(lhs->diagnostics_task, rhs->diagnostics_task)
        || lhs->recovery_task_id != rhs->recovery_task_id
        || lhs->recovery_task_name != rhs->recovery_task_name
        || lhs->recovery_task_state != rhs->recovery_task_state
        || lhs->recovery_task_error != rhs->recovery_task_error
        || background_task_changed(lhs->recovery_task, rhs->recovery_task)
        || lhs->latest_background_task_id != rhs->latest_background_task_id
        || lhs->latest_background_task_name != rhs->latest_background_task_name
        || lhs->latest_background_task_state != rhs->latest_background_task_state
        || lhs->latest_background_task_error != rhs->latest_background_task_error
        || background_task_changed(lhs->latest_background_task, rhs->latest_background_task)
        || lhs->background_task_count != rhs->background_task_count
        || lhs->resolved_background_task_count != rhs->resolved_background_task_count
        || lhs->active_background_task_count != rhs->active_background_task_count
        || lhs->completed_background_task_count != rhs->completed_background_task_count
        || lhs->failed_background_task_count != rhs->failed_background_task_count
        || lhs->cancelled_background_task_count != rhs->cancelled_background_task_count
        || lhs->background_tasks_resolved != rhs->background_tasks_resolved
        || lhs->has_background_activity != rhs->has_background_activity
        || lhs->has_failed_background_activity != rhs->has_failed_background_activity
        || lhs->background_activity_completed != rhs->background_activity_completed
        || lhs->processed_background_tasks != rhs->processed_background_tasks
        || lhs->governance_health != rhs->governance_health
        || lhs->module_state != rhs->module_state
        || lhs->lifecycle_bound != rhs->lifecycle_bound
        || lhs->diagnostics_available != rhs->diagnostics_available
        || lhs->diagnostics_healthy != rhs->diagnostics_healthy
        || lhs->diagnostics_health != rhs->diagnostics_health
        || lhs->diagnostics_issue_count != rhs->diagnostics_issue_count
        || lhs->diagnostics_summary != rhs->diagnostics_summary
        || lhs->recovery_points_available != rhs->recovery_points_available
        || lhs->batch_ready != rhs->batch_ready
        || lhs->recovery_action != rhs->recovery_action
        || lhs->recovery_requires_operator_review != rhs->recovery_requires_operator_review
        || lhs->recovery_message != rhs->recovery_message
        || workflow_report_view_changed(lhs->workflow_view, rhs->workflow_view)
        || workspace_entry_view_changed(lhs->workspace_entry_view, rhs->workspace_entry_view)
        || lhs->summary != rhs->summary;
}

std::optional<SceneRenderDeferredStatusView> describe_scene_render_deferred_status(
    const SceneRenderResult& result) {
    SceneRenderResult refreshed = refresh_scene_render_result(result);
    const auto workflow_view = describe_scene_render_workflow_view(
        refreshed.snapshot.backend_runtime,
        refreshed.snapshot.backend_selection.workflow_report);
    if (!refreshed.deferred
        && refreshed.batch_id.is_nil()
        && !refreshed.batch_task_id.has_value()
        && !refreshed.batch_record.has_value()
        && !workflow_report_has_background_tasks(refreshed.snapshot.backend_selection.workflow_report)) {
        return std::nullopt;
    }

    SceneRenderDeferredStatusView view;
    view.deferred = refreshed.deferred;
    apply_backend_selection_to_deferred_status(view, refreshed.snapshot.backend_selection);
    view.batch_id = refreshed.batch_id;
    view.batch_task_id = refreshed.batch_task_id;
    view.batch_task = refreshed.batch_task;
    view.batch_record = refreshed.batch_record;
    write_task_fields(
        view.batch_task,
        view.batch_name,
        view.batch_task_state,
        view.batch_task_error);
    if (view.batch_record.has_value()) {
        view.batch_name = view.batch_record->name;
        view.batch_state = render::device_backend_batch_state_name(view.batch_record->state);
    } else if (view.deferred) {
        view.batch_state = "queued";
    }

    const bool has_render_scoped_identity = deferred_status_has_render_scope(
        view,
        refreshed.snapshot.backend_selection.workflow_report);
    if (refreshed.workspace_entry_view.has_value()) {
        const bool workspace_matches_render_profile =
            workspace_entry_matches_render_profile(
                *refreshed.workspace_entry_view,
                view.profile_id,
                has_render_scoped_identity);
        if (workspace_matches_render_profile) {
            view.runtime_state_available = true;
            view.workspace_entry_view = refreshed.workspace_entry_view;
            const auto& workspace = *refreshed.workspace_entry_view;
            view.governance_health = workspace.governance_health;
            view.module_state = workspace.module_state;
            view.lifecycle_bound = workspace.lifecycle_bound;
            view.diagnostics_available = workspace.diagnostics_available;
            view.diagnostics_healthy = workspace.diagnostics_healthy;
            view.recovery_points_available = workspace.recovery_points_available;
            view.batch_ready = workspace.batch_ready;
            view.summary = workspace.summary;

            view.diagnostics_task_id = workspace.latest_diagnostics_task_id;
            view.diagnostics_task = workspace.latest_diagnostics_task;
            write_task_fields(
                view.diagnostics_task,
                view.diagnostics_task_name,
                view.diagnostics_task_state,
                view.diagnostics_task_error);

            view.recovery_task_id = workspace.latest_recovery_task_id;
            view.recovery_task = workspace.latest_recovery_task;
            write_task_fields(
                view.recovery_task,
                view.recovery_task_name,
                view.recovery_task_state,
                view.recovery_task_error);
        }
    }

    std::optional<i64> latest_background_task_recency;
    auto accumulate_task = [&](const render::DeviceBackendBackgroundTask& task) {
        ++view.background_task_count;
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

        const i64 recency = background_task_recency(task);
        if (!latest_background_task_recency.has_value()
            || recency >= *latest_background_task_recency) {
            latest_background_task_recency = recency;
            view.latest_background_task_id = task.id;
            view.latest_background_task = task;
        }
    };

    auto* backend_runtime = refreshed.snapshot.backend_runtime;
    std::optional<render::DeviceBackendGovernanceReport> profile_governance;
    bool profile_runtime_resolved = false;
    if (backend_runtime != nullptr) {
        if (!view.profile_id.is_nil()) {
            if (refreshed.snapshot.backend_selection.runtime_activation.has_value()
                && refreshed.snapshot.backend_selection.runtime_activation->profile_id == view.profile_id) {
                apply_runtime_activation_to_deferred_status(
                    view,
                    *refreshed.snapshot.backend_selection.runtime_activation);
                profile_runtime_resolved = true;
            } else {
                auto activation = backend_runtime->runtime_activation(view.profile_id);
                if (activation.ok()) {
                    apply_runtime_activation_to_deferred_status(view, activation.value());
                    profile_runtime_resolved = true;
                } else {
                    view.runtime_state_available = true;
                    view.runtime_state = render::DeviceBackendRuntimeState::Failed;
                    view.runtime_summary = activation.error().message();
                    profile_runtime_resolved = true;
                }
            }

            auto governance = backend_runtime->governance_report(view.profile_id, false, false);
            if (governance.ok()) {
                profile_governance = governance.value();
                apply_governance_to_deferred_status(view, *profile_governance);
            }
        }

        auto capability = backend_runtime->capture_state(false);
        if (capability.ok()) {
            view.runtime_state_available = true;
            const auto& state = capability.value();
            if (!profile_runtime_resolved
                && has_render_scoped_identity
                && !view.profile_id.is_nil()
                && state.active_runtime_activation.has_value()
                && scene_render_runtime_activation_matches_profile(
                    *state.active_runtime_activation,
                    view.profile_id)) {
                apply_runtime_activation_to_deferred_status(view, *state.active_runtime_activation);
            }
            if (!view.workspace_entry_view.has_value()
                && !profile_governance.has_value()
                && state.workspace_entry.has_value()
                && workspace_entry_matches_render_profile(
                    *state.workspace_entry,
                    view.profile_id,
                    has_render_scoped_identity)) {
                const auto& workspace = state.workspace_entry.value();
                view.governance_health = workspace.governance.governance_health;
                view.module_state = workspace.governance.module_state;
                view.lifecycle_bound = workspace.governance.lifecycle_bound;
                view.diagnostics_available = workspace.governance.diagnostics_available;
                view.diagnostics_healthy = workspace.governance.diagnostics_healthy;
                view.recovery_points_available = workspace.governance.recovery_points_available;
                view.batch_ready = workspace.governance.batch_ready;
                view.summary = workspace.governance.summary;

                view.diagnostics_task_id = workspace.descriptor.latest_diagnostics_task_id;
                view.diagnostics_task = workspace.descriptor.latest_diagnostics_task;
                write_task_fields(
                    view.diagnostics_task,
                    view.diagnostics_task_name,
                    view.diagnostics_task_state,
                    view.diagnostics_task_error);

                view.recovery_task_id = workspace.descriptor.latest_recovery_task_id;
                view.recovery_task = workspace.descriptor.latest_recovery_task;
                write_task_fields(
                    view.recovery_task,
                    view.recovery_task_name,
                    view.recovery_task_state,
                    view.recovery_task_error);
            }

            if (state.production.has_value()) {
                const auto& production = state.production.value();
                for (const auto& task : production.pending_tasks) {
                    if (background_task_matches_deferred_status_scope(
                            task,
                            view,
                            has_render_scoped_identity)) {
                        accumulate_task(task);
                    }
                }
                for (const auto& task : production.completed_tasks) {
                    if (background_task_matches_deferred_status_scope(
                            task,
                            view,
                            has_render_scoped_identity)) {
                        accumulate_task(task);
                    }
                }
                for (const auto& task : production.failed_tasks) {
                    if (background_task_matches_deferred_status_scope(
                            task,
                            view,
                            has_render_scoped_identity)) {
                        accumulate_task(task);
                    }
                }
                for (const auto& task : production.cancelled_tasks) {
                    if (background_task_matches_deferred_status_scope(
                            task,
                            view,
                            has_render_scoped_identity)) {
                        accumulate_task(task);
                    }
                }
            }
        }
    }

    if (view.background_task_count == 0) {
        if (view.batch_task.has_value()) {
            accumulate_task(*view.batch_task);
        }
        if (view.diagnostics_task.has_value()) {
            accumulate_task(*view.diagnostics_task);
        }
        if (view.recovery_task.has_value()) {
            accumulate_task(*view.recovery_task);
        }
    }

    if (workflow_view.has_value()
        && workflow_view_matches_deferred_status_scope(
            *workflow_view,
            view,
            has_render_scoped_identity)) {
        apply_workflow_view_to_deferred_status(view, *workflow_view);
    }

    write_task_fields(
        view.latest_background_task,
        view.latest_background_task_name,
        view.latest_background_task_state,
        view.latest_background_task_error);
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
    return view;
}

Result<SceneRenderSnapshot> prepare_scene_render_snapshot(const SceneRenderRequest& request) {
    if (request.scene == nullptr) {
        return Status::failed_precondition(
            "SceneRenderRequest requires a scene",
            kDomain);
    }

    SceneRenderSnapshot snapshot;
    snapshot.scene = request.scene;
    snapshot.active_camera = request.active_camera;
    snapshot.backend_runtime = request.backend_runtime;
    snapshot.settings = normalize_render_settings(request.settings);
    snapshot.time = request.time;
    snapshot.execution_mode = request.execution_mode;
    snapshot.name = request.name.empty() ? "Scene3D" : request.name;
    snapshot.actor = request.actor.empty() ? "system" : request.actor;
    snapshot.summary = request.summary;
    snapshot.background_batch = is_background_mode(request);
    snapshot.require_compute = request.require_compute;
    snapshot.scene_object_id = request.scene_object_id;
    snapshot.project_id = resolved_project_id(request);
    snapshot.timeline_id = resolved_timeline_id(request);
    snapshot.history_id = resolved_history_id(request);
    snapshot.delivery_id = resolved_delivery_id(request);
    snapshot.route = request.route;

    auto plan = request.active_camera != nullptr
        ? build_render_plan(*request.scene, *request.active_camera, snapshot.settings)
        : build_render_plan(
            *request.scene,
            snapshot.settings,
            request.preferred_camera_name);
    if (!plan.ok()) {
        return plan.error();
    }

    snapshot.plan = std::move(plan.value());
    snapshot.active_camera = request.active_camera != nullptr
        ? request.active_camera
        : snapshot.plan.camera.camera;
    snapshot.active_camera_name =
        snapshot.active_camera != nullptr ? snapshot.active_camera->name() : std::string{};
    snapshot.plan_summary = summarize_scene_render_plan(snapshot.plan);

    auto backend = resolve_backend_selection(request);
    if (!backend.ok()) {
        return backend.error();
    }
    snapshot.backend_selection = std::move(backend.value());

    return snapshot;
}

Result<SceneRenderResult> render_scene_snapshot(const SceneRenderSnapshot& snapshot) {
    HOLA_TRY(validate_snapshot(snapshot));

    SceneRenderResult result;
    result.time = snapshot.time;
    result.snapshot = snapshot;
    result.batch_id = snapshot.backend_selection.batch_id;
    result.deferred = snapshot.backend_selection.batch_task_id.has_value();
    result.batch_task_id = snapshot.backend_selection.batch_task_id;
    result.batch_task = snapshot.backend_selection.batch_task;
    result.batch_record = snapshot.backend_selection.batch_record;
    sync_result_snapshot_backend_selection(result);
    if (auto workspace_view = refresh_scene_render_workspace_entry_view(snapshot.backend_runtime);
        workspace_view.has_value()) {
        result.workspace_entry_view = std::move(workspace_view);
    }

    if (result.deferred) {
        return result;
    }

    auto start = std::chrono::steady_clock::now();
    auto raster = make_raster_state(snapshot.settings);
    if (!raster.ok()) {
        return raster.error();
    }

    for (const auto& mesh : snapshot.plan.opaque_meshes) {
        HOLA_TRY(render_mesh_item(snapshot, mesh, false, raster.value(), result.pass_trace));
    }
    for (const auto& mesh : snapshot.plan.transparent_meshes) {
        HOLA_TRY(render_mesh_item(snapshot, mesh, true, raster.value(), result.pass_trace));
    }
    for (const auto& emitter : snapshot.plan.particle_emitters) {
        HOLA_TRY(render_particle_item(snapshot, emitter, raster.value(), result.pass_trace));
    }

    auto image = finalize_image(raster.value());
    if (!image.ok()) {
        return image.error();
    }
    result.image = image.value();

    auto end = std::chrono::steady_clock::now();
    result.render_time_ms =
        std::chrono::duration<f64, std::milli>(end - start).count();
    return result;
}

Result<SceneRenderResult> render_scene_request(const SceneRenderRequest& request) {
    auto snapshot = prepare_scene_render_snapshot(request);
    if (!snapshot.ok()) {
        return snapshot.error();
    }
    return render_scene_snapshot(snapshot.value());
}

} // namespace hola::scene3d
