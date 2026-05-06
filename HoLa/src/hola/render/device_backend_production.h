#pragma once

#include "hola/core/rational.h"
#include "hola/core/lifecycle_kernel.h"
#include "hola/render/device_backend_session.h"
#include "hola/render/device_backend_workspace.h"
#include "hola/render/scene3d_backend_bridge.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::render {

struct DeviceBackendProfileState {
    StableId profile_id;
    std::string name;
    DeviceBackendMode mode = DeviceBackendMode::ScenePlayback;
    i64 revision = 0;
    i64 version_count = 0;
    i64 bridge_count = 0;
    i64 recovery_point_count = 0;
    i64 pending_task_count = 0;
    i64 running_task_count = 0;
    i64 completed_task_count = 0;
    i64 failed_task_count = 0;
    i64 cancelled_task_count = 0;
    std::optional<DeviceBackendBackgroundTask> latest_task;
    std::string active_backend;
    std::string active_device_name;
    std::optional<DeviceBackendSelection> active_selection;
    std::optional<DeviceBackendDiagnostics> diagnostics;
    std::optional<DeviceBackendRecoveryPlan> recovery_plan;
    bool draft_staged = false;
    bool lifecycle_bound = false;
    bool bridge_attached = false;
    bool diagnostics_available = false;
    bool diagnostics_healthy = false;
    DeviceBackendRuntimeState runtime_state = DeviceBackendRuntimeState::Unknown;
    bool runtime_device_ready = false;
    bool runtime_cpu_fallback = false;
    bool has_active_version = false;
    bool has_active_selection = false;
    bool active_selection_validated = false;
    bool background_safe = false;
    std::string runtime_summary;
    DeviceBackendGovernanceHealth governance_health = DeviceBackendGovernanceHealth::Unknown;
    std::vector<std::string> warnings;
    std::vector<std::string> blockers;
};

struct DeviceBackendProductionSyncOptions {
    DeviceBackendWorkspaceBindingOptions workspace;
    std::string fact_prefix = "render.device_backend";
    std::string module_record_key = "render.device_backend";
    std::string module_name = "render";
    std::string component_name = "device_backend";
    bool module_required = false;
    bool write_workspace_entry = true;
    bool update_session_facts = true;
    bool update_module_record = true;
};

struct DeviceBackendProductionSnapshot {
    DeviceBackendDocumentId document_id;
    StableId workspace_id;
    node::ObjectRef document_ref;
    DeviceBackendWorkspaceDescriptor workspace;
    DeviceBackendGovernanceHealth governance_health = DeviceBackendGovernanceHealth::Unknown;
    i64 audit_count = 0;
    i64 recovery_point_count = 0;
    i64 bridge_count = 0;
    i64 version_count = 0;
    i64 captured_at_ms = 0;
    bool lifecycle_attached = false;
    std::vector<DeviceBackendProfileState> profiles;
    std::vector<DeviceBackendBackgroundTask> pending_tasks;
    std::vector<DeviceBackendBackgroundTask> running_tasks;
    std::vector<DeviceBackendBackgroundTask> completed_tasks;
    std::vector<DeviceBackendBackgroundTask> failed_tasks;
    std::vector<DeviceBackendBackgroundTask> cancelled_tasks;
};

class DeviceBackendProductionCoordinator {
public:
    explicit DeviceBackendProductionCoordinator(
        std::shared_ptr<DeviceBackendDocument> document,
        core::LifecycleKernel* lifecycle = nullptr);
    ~DeviceBackendProductionCoordinator();

    std::shared_ptr<DeviceBackendDocument> document() const { return document_; }

    void attach_lifecycle(core::LifecycleKernel* lifecycle);
    core::LifecycleKernel* lifecycle() const;

    Result<void> bind_lifecycle_route(
        const StableId& profile_id,
        const node::ObjectLifecycleRoute& route,
        std::string_view actor = {},
        std::string_view summary = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<void> attach_bridge(
        const StableId& profile_id,
        DeviceBackendBridgeRecord bridge,
        std::string_view actor = {},
        std::string_view summary = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<Scene3DDeviceBackendBinding> bind_scene3d_profile(
        std::string_view name,
        const scene3d::RenderSettings& settings,
        const node::ObjectLifecycleRoute& route = {},
        StableId profile_id = {},
        StableId scene_object_id = {},
        std::string_view actor = {},
        std::string_view summary = {},
        bool stage_update = true,
        bool background_batch = false,
        bool require_compute = false,
        StableId project_id = {},
        StableId timeline_id = {},
        StableId history_id = {},
        StableId delivery_id = {},
        std::string_view bridge_key = {},
        std::string_view source_route = "scene3d.render.settings",
        std::string_view target_route = "render.device_backend.intent",
        DeviceBackendProductionSyncOptions options = {},
        Rational time = {},
        std::string_view execution_mode = "runtime");

    Result<DeviceBackendSelection> preview_profile(
        const StableId& profile_id,
        bool use_draft = false,
        bool validate = false,
        std::string_view actor = {},
        std::string_view summary = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<DeviceBackendSelection> activate_profile(
        const StableId& profile_id,
        bool use_draft = false,
        std::string_view actor = {},
        std::string_view summary = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<DeviceBackendDiagnostics> diagnose_profile(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<DeviceBackendRecoveryPlan> plan_profile_recovery(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<DeviceBackendSelection> recover_profile(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<DeviceBackendTaskId> enqueue_diagnostics(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendDiagnostics> sink = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<DeviceBackendTaskId> enqueue_recovery(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendSelection> sink = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<DeviceBackendTaskId> enqueue_batch(
        const DeviceBackendBatchRequest& request,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendBatchRecord> sink = {},
        DeviceBackendProductionSyncOptions options = {});

    Result<void> process_background_tasks(
        CancelTokenPtr cancel = nullptr,
        DeviceBackendProductionSyncOptions options = {});
    std::optional<DeviceBackendBatchRecord> batch_record(const StableId& batch_id) const;
    std::optional<DeviceBackendBackgroundTask> background_task(
        const DeviceBackendTaskId& task_id) const;
    Result<DeviceBackendRuntimeActivation> runtime_activation(
        const StableId& profile_id = {}) const;
    Result<std::unique_ptr<GpuDevice>> create_profile_device(
        const StableId& profile_id) const;
    Result<std::unique_ptr<GpuDevice>> create_active_device() const;

    Result<DeviceBackendProductionSnapshot> snapshot(
        DeviceBackendProductionSyncOptions options = {}) const;

    Result<void> sync_workspace(DeviceBackendProductionSyncOptions options = {});

    Result<void> export_audit_log(std::string_view path) const;
    Result<void> export_recovery_log(std::string_view path) const;
    Result<void> export_snapshot(
        std::string_view path,
        DeviceBackendProductionSyncOptions options = {}) const;

    static Result<std::shared_ptr<DeviceBackendDocument>> restore_from_workspace_entry(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true,
        Config* project_config = nullptr);

private:
    Result<void> ensure_document() const;
    Result<DeviceBackendWorkspaceEntry> describe_workspace_entry(
        DeviceBackendWorkspaceBindingOptions options = {}) const;
    Result<void> refresh_module_record(
        const DeviceBackendProductionSyncOptions& options,
        const DeviceBackendWorkspaceEntry& workspace) const;
    void remember_sync_options(const DeviceBackendProductionSyncOptions& options);
    void track_background_task(
        const DeviceBackendTaskId& task_id,
        const DeviceBackendProductionSyncOptions& options);
    void handle_background_task_updated(const DeviceBackendBackgroundTask& task);

    std::shared_ptr<DeviceBackendDocument> document_;
    core::LifecycleKernel* lifecycle_ = nullptr;
    mutable std::mutex background_task_options_mutex_;
    std::optional<DeviceBackendProductionSyncOptions> last_sync_options_;
    std::unordered_map<DeviceBackendTaskId, DeviceBackendProductionSyncOptions, TypedIdHash<DeviceBackendTaskIdTag>>
        background_task_options_;
    ConnectionId background_task_connection_id_ = 0;
};

void register_device_backend_production_types();

Result<std::string> serialize_device_backend_production_snapshot_json(
    const DeviceBackendProductionSnapshot& snapshot);

} // namespace hola::render
