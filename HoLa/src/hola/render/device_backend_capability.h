#pragma once

#include "hola/core/rational.h"
#include "hola/render/device_backend_production.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace hola::render {

struct DeviceBackendCapabilityConfig {
    DeviceBackendGovernanceRules governance;
    node::ObjectLifecycleRoute default_lifecycle_route;
    DeviceBackendWorkspaceBindingOptions workspace;
    core::LifecycleKernel* lifecycle = nullptr;
};

struct DeviceBackendScene3DBindingRequest {
    std::string name;
    scene3d::RenderSettings settings;
    Rational time;
    std::string execution_mode = "runtime";
    node::ObjectLifecycleRoute route;
    StableId profile_id;
    StableId scene_object_id;
    std::string actor = "system";
    std::string summary;
    bool stage_update = true;
    bool background_batch = false;
    bool require_compute = false;
    StableId project_id;
    StableId timeline_id;
    StableId history_id;
    StableId delivery_id;
    std::string bridge_key;
    std::string source_route = "scene3d.render.settings";
    std::string target_route = "render.device_backend.intent";
};

struct DeviceBackendCapabilitySnapshot {
    DeviceBackendDocumentId document_id;
    StableId workspace_id;
    std::optional<DeviceBackendSelection> active_selection;
    std::optional<DeviceBackendRuntimeActivation> active_runtime_activation;
    std::optional<DeviceBackendGovernanceReport> active_governance;
    std::optional<DeviceBackendWorkspaceEntry> workspace_entry;
    std::optional<DeviceBackendWorkspaceDescriptor> workspace;
    std::optional<DeviceBackendProductionSnapshot> production;
    i64 audit_count = 0;
    i64 recovery_point_count = 0;
    i64 bridge_count = 0;
    i64 version_count = 0;
    bool lifecycle_attached = false;
    bool default_lifecycle_bound = false;
};

class DeviceBackendProductionRuntime {
public:
    static Result<DeviceBackendProductionRuntime> create(
        std::string document_name = "Device Backend",
        DeviceBackendCapabilityConfig config = {},
        Config* project_config = nullptr);

    static Result<DeviceBackendProductionRuntime> restore_from_workspace_entry(
        const core::SessionWorkspaceEntry& entry,
        DeviceBackendCapabilityConfig config = {},
        Config* project_config = nullptr,
        bool prefer_recovery = true);

    explicit DeviceBackendProductionRuntime(
        std::shared_ptr<DeviceBackendDocument> document,
        DeviceBackendCapabilityConfig config = {});

    DeviceBackendProductionRuntime(DeviceBackendProductionRuntime&&) noexcept = default;
    DeviceBackendProductionRuntime& operator=(DeviceBackendProductionRuntime&&) noexcept = default;
    DeviceBackendProductionRuntime(const DeviceBackendProductionRuntime&) = delete;
    DeviceBackendProductionRuntime& operator=(const DeviceBackendProductionRuntime&) = delete;
    ~DeviceBackendProductionRuntime() = default;

    std::shared_ptr<DeviceBackendDocument> document() const { return document_; }
    const DeviceBackendCapabilityConfig& config() const { return config_; }
    DeviceBackendProductionCoordinator* coordinator();
    const DeviceBackendProductionCoordinator* coordinator() const;

    void attach_lifecycle(core::LifecycleKernel* lifecycle);
    core::LifecycleKernel* lifecycle() const;

    Result<void> reconfigure(
        DeviceBackendCapabilityConfig config,
        std::string actor = "system");

    Result<DeviceBackendProfile> create_profile(
        std::string_view name,
        const DeviceBackendIntent& intent,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<Scene3DDeviceBackendBinding> bind_scene3d_profile(
        const DeviceBackendScene3DBindingRequest& request);

    Result<DeviceBackendSelection> preview_profile(
        const StableId& profile_id,
        bool use_draft = false,
        bool validate = false,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendSelection> activate_profile(
        const StableId& profile_id,
        bool use_draft = false,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendDiagnostics> diagnose_profile(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendRecoveryPlan> plan_profile_recovery(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendSelection> recover_profile(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {});

    Result<DeviceBackendTaskId> enqueue_diagnostics(
        const StableId& profile_id,
        bool deep_probe = true,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendDiagnostics> sink = {});

    Result<DeviceBackendTaskId> enqueue_recovery(
        const StableId& profile_id,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendSelection> sink = {});

    Result<DeviceBackendTaskId> enqueue_batch(
        const DeviceBackendBatchRequest& request,
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<DeviceBackendBatchRecord> sink = {});

    Result<void> process_background_tasks(CancelTokenPtr cancel = nullptr);
    std::optional<DeviceBackendBatchRecord> batch_record(const StableId& batch_id) const;
    std::optional<DeviceBackendBackgroundTask> background_task(
        const DeviceBackendTaskId& task_id) const;

    Result<DeviceBackendWorkspaceEntry> workspace_entry() const;
    Result<DeviceBackendWorkspaceDescriptor> workspace_descriptor() const;
    Result<DeviceBackendProductionSnapshot> production_snapshot() const;
    Result<DeviceBackendRuntimeActivation> runtime_activation(
        const StableId& profile_id = {}) const;
    Result<std::unique_ptr<GpuDevice>> create_profile_device(
        const StableId& profile_id) const;
    Result<std::unique_ptr<GpuDevice>> create_active_device() const;
    Result<DeviceBackendGovernanceReport> governance_report(
        const StableId& profile_id = {},
        bool refresh_diagnostics = false,
        bool deep_probe = true) const;
    Result<void> sync_session_facts(
        std::string_view fact_prefix = "render.device_backend") const;
    Result<void> sync_workspace_entry(
        bool update_session_facts = true,
        std::string_view fact_prefix = "render.device_backend") const;
    Result<void> remove_workspace_entry(std::string_view binding_key = {});
    Result<void> export_audit_log(std::string_view path) const;
    Result<void> export_recovery_log(std::string_view path) const;
    Result<void> export_snapshot(std::string_view path) const;
    Result<void> persist_workspace(std::string_view actor = {}) const;
    Result<void> sync_workspace(std::string_view actor = {});
    Result<DeviceBackendCapabilitySnapshot> capture_state(
        bool include_active_governance = true) const;

private:
    Result<void> ensure_document() const;
    Result<void> apply_config(std::string actor, bool sync_workspace);
    Result<void> ensure_profile_lifecycle(
        const StableId& profile_id,
        const node::ObjectLifecycleRoute& route,
        std::string_view actor,
        std::string_view summary);
    DeviceBackendWorkspaceBindingOptions workspace_options(std::string_view actor) const;
    DeviceBackendProductionSyncOptions sync_options(std::string_view actor) const;
    node::ObjectLifecycleRoute resolve_lifecycle_route(
        const node::ObjectLifecycleRoute& route) const;

    std::shared_ptr<DeviceBackendDocument> document_;
    DeviceBackendCapabilityConfig config_;
    std::unique_ptr<DeviceBackendProductionCoordinator> coordinator_;
};

} // namespace hola::render
