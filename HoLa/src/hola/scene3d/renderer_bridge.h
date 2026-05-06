#pragma once

#include "hola/core/rational.h"
#include "hola/node/object_model.h"
#include "hola/render/device_backend_capability.h"
#include "hola/scene3d/device_backend_production.h"
#include "hola/scene3d/renderer3d.h"

#include <optional>
#include <string>
#include <vector>

namespace hola::scene3d {

enum class SceneRenderExecutionMode : i32 {
    Runtime = 0,
    Preview = 1,
    Export = 2,
    BackgroundBatch = 3,
};

const char* scene_render_execution_mode_name(SceneRenderExecutionMode mode);

enum class SceneRenderPassKind : i32 {
    Opaque = 0,
    Transparent = 1,
    Particle = 2,
};

const char* scene_render_pass_kind_name(SceneRenderPassKind pass);

struct SceneRenderPlanSummary {
    i32 opaque_mesh_count = 0;
    i32 transparent_mesh_count = 0;
    i32 particle_emitter_count = 0;
    i32 light_count = 0;
    i32 draw_call_count = 0;
    bool has_visible_content = false;
    bool has_shadow_casters = false;
    std::vector<SceneRenderPassKind> pass_order;
};

struct SceneRenderPassTrace {
    SceneRenderPassKind pass = SceneRenderPassKind::Opaque;
    std::string item_name;
    f32 camera_distance = 0.0f;
};

struct SceneRenderBackendSelection {
    render::DeviceBackendIntent intent;
    StableId profile_id;
    StableId batch_id;
    bool bound_profile = false;
    bool created_profile = false;
    bool staged_update = false;
    bool activated = false;
    bool cpu_fallback = true;
    bool background_batch = false;
    std::string execution_backend = "cpu.software";
    std::optional<render::Scene3DDeviceBackendBinding> binding;
    std::optional<render::DeviceBackendSelection> active_selection;
    std::optional<render::DeviceBackendRuntimeActivation> runtime_activation;
    bool runtime_device_materialized = false;
    std::string runtime_materialization_error;
    std::optional<render::DeviceBackendTaskId> batch_task_id;
    std::optional<render::DeviceBackendBackgroundTask> batch_task;
    std::optional<render::DeviceBackendBatchRecord> batch_record;
    std::optional<DeviceBackendWorkflowCommitReport> workflow_report;
    std::string summary;
};

struct SceneRenderRequest {
    const Scene* scene = nullptr;
    const Camera* active_camera = nullptr;
    RenderSettings settings;
    std::string preferred_camera_name;
    Rational time;
    SceneRenderExecutionMode execution_mode = SceneRenderExecutionMode::Runtime;
    std::string name = "Scene3D";
    std::string actor = "system";
    std::string summary;
    bool bind_device_backend = false;
    bool activate_device_backend = false;
    bool stage_device_backend_update = true;
    bool background_batch = false;
    bool require_compute = false;
    StableId scene_object_id;
    StableId project_id;
    StableId timeline_id;
    StableId history_id;
    StableId delivery_id;
    StableId device_backend_profile_id;
    StableId requested_batch_id;
    node::ObjectLifecycleRoute route;
    render::DeviceBackendProductionRuntime* backend_runtime = nullptr;
};

struct SceneRenderSnapshot {
    const Scene* scene = nullptr;
    const Camera* active_camera = nullptr;
    render::DeviceBackendProductionRuntime* backend_runtime = nullptr;
    RenderSettings settings;
    std::string active_camera_name;
    Rational time;
    SceneRenderExecutionMode execution_mode = SceneRenderExecutionMode::Runtime;
    std::string name = "Scene3D";
    std::string actor = "system";
    std::string summary;
    bool background_batch = false;
    bool require_compute = false;
    StableId scene_object_id;
    StableId project_id;
    StableId timeline_id;
    StableId history_id;
    StableId delivery_id;
    node::ObjectLifecycleRoute route;
    SceneRenderPlan plan;
    SceneRenderPlanSummary plan_summary;
    SceneRenderBackendSelection backend_selection;
};

struct SceneRenderResult {
    std::shared_ptr<img::Image> image;
    Rational time;
    SceneRenderSnapshot snapshot;
    std::vector<SceneRenderPassTrace> pass_trace;
    bool deferred = false;
    StableId batch_id;
    std::optional<render::DeviceBackendTaskId> batch_task_id;
    std::optional<render::DeviceBackendBackgroundTask> batch_task;
    std::optional<render::DeviceBackendBatchRecord> batch_record;
    std::optional<DeviceBackendWorkspaceEntryView> workspace_entry_view;
    f64 render_time_ms = 0.0;
};

struct SceneRenderDeferredStatusView {
    bool deferred = false;
    bool runtime_state_available = false;
    StableId profile_id;
    StableId selection_id;
    std::string execution_backend;
    std::string device_name;
    bool selection_degraded = false;
    bool selection_validated = false;
    std::string selection_rationale;
    StableId batch_id;
    std::string batch_name;
    std::string batch_state;
    std::optional<render::DeviceBackendTaskId> batch_task_id;
    std::string batch_task_state;
    std::string batch_task_error;
    std::optional<render::DeviceBackendBackgroundTask> batch_task;
    std::optional<render::DeviceBackendBatchRecord> batch_record;
    std::optional<render::DeviceBackendTaskId> diagnostics_task_id;
    std::string diagnostics_task_name;
    std::string diagnostics_task_state;
    std::string diagnostics_task_error;
    std::optional<render::DeviceBackendBackgroundTask> diagnostics_task;
    std::optional<render::DeviceBackendTaskId> recovery_task_id;
    std::string recovery_task_name;
    std::string recovery_task_state;
    std::string recovery_task_error;
    std::optional<render::DeviceBackendBackgroundTask> recovery_task;
    std::optional<render::DeviceBackendTaskId> latest_background_task_id;
    std::string latest_background_task_name;
    std::string latest_background_task_state;
    std::string latest_background_task_error;
    std::optional<render::DeviceBackendBackgroundTask> latest_background_task;
    i32 background_task_count = 0;
    i32 resolved_background_task_count = 0;
    i32 active_background_task_count = 0;
    i32 completed_background_task_count = 0;
    i32 failed_background_task_count = 0;
    i32 cancelled_background_task_count = 0;
    bool background_tasks_resolved = true;
    bool has_background_activity = false;
    bool has_failed_background_activity = false;
    bool background_activity_completed = false;
    bool processed_background_tasks = false;
    render::DeviceBackendGovernanceHealth governance_health =
        render::DeviceBackendGovernanceHealth::Unknown;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    bool lifecycle_bound = false;
    bool diagnostics_available = false;
    bool diagnostics_healthy = false;
    bool recovery_points_available = false;
    bool batch_ready = false;
    render::DeviceBackendRuntimeState runtime_state =
        render::DeviceBackendRuntimeState::Unknown;
    bool runtime_device_ready = false;
    bool runtime_cpu_fallback = false;
    bool runtime_uses_active_selection = false;
    std::string runtime_summary;
    render::DeviceBackendHealth diagnostics_health =
        render::DeviceBackendHealth::Unknown;
    i32 diagnostics_issue_count = 0;
    std::string diagnostics_summary;
    render::DeviceBackendRecoveryAction recovery_action =
        render::DeviceBackendRecoveryAction::None;
    bool recovery_requires_operator_review = false;
    std::string recovery_message;
    std::optional<DeviceBackendWorkflowReportView> workflow_view;
    std::optional<DeviceBackendWorkspaceEntryView> workspace_entry_view;
    std::string summary;
};

SceneRenderPlanSummary summarize_scene_render_plan(const SceneRenderPlan& plan);
SceneRenderResult refresh_scene_render_result(const SceneRenderResult& result);
bool deferred_scene_render_status_changed(
    const SceneRenderResult& lhs,
    const SceneRenderResult& rhs);
bool deferred_scene_render_status_view_changed(
    const std::optional<SceneRenderDeferredStatusView>& lhs,
    const std::optional<SceneRenderDeferredStatusView>& rhs);
std::optional<SceneRenderDeferredStatusView> describe_scene_render_deferred_status(
    const SceneRenderResult& result);

Result<SceneRenderSnapshot> prepare_scene_render_snapshot(const SceneRenderRequest& request);
Result<SceneRenderResult> render_scene_snapshot(const SceneRenderSnapshot& snapshot);
Result<SceneRenderResult> render_scene_request(const SceneRenderRequest& request);

} // namespace hola::scene3d
