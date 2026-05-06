#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/render/device_backend_workspace.h"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace hola::render {

struct DeviceBackendWorkspaceGovernanceState {
    DeviceBackendGovernanceHealth governance_health = DeviceBackendGovernanceHealth::Unknown;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    StableId active_profile_id;
    StableId active_selection_id;
    std::string active_backend;
    std::string active_device_name;
    bool active_selection_degraded = false;
    bool has_active_selection = false;
    bool active_selection_validated = false;
    i64 active_selection_revision = 0;
    i64 active_selection_timestamp = 0;
    std::string active_selection_rationale;
    bool lifecycle_bound = false;
    bool diagnostics_available = false;
    bool diagnostics_healthy = false;
    bool recovery_points_available = false;
    bool batch_ready = false;
    i32 warning_count = 0;
    i32 blocker_count = 0;
    std::string summary;
};

struct DeviceBackendWorkspaceEntry {
    core::SessionWorkspaceEntry session_entry;
    DeviceBackendWorkspaceDescriptor descriptor;
    DeviceBackendWorkspaceGovernanceState governance;
    std::string metadata_json;
    bool metadata_corrected = false;
    bool metadata_migrated = false;
};

struct DeviceBackendWorkspaceEntryView {
    DeviceBackendWorkspaceEntry workspace;
    StableId entry_id;
    std::string binding_key;
    std::string surface;
    std::string kind;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    bool modified = false;
    bool restore_on_launch = true;
    i32 profile_count = 0;
    i32 draft_count = 0;
    i32 pending_task_count = 0;
    i32 running_task_count = 0;
    i32 completed_task_count = 0;
    i32 failed_task_count = 0;
    i32 cancelled_task_count = 0;
    bool background_tasks_idle = true;
    i32 bridge_count = 0;
    i32 version_count = 0;
    i32 audit_count = 0;
    i32 recovery_point_count = 0;
    i32 batch_count = 0;
    StableId latest_batch_id;
    std::string latest_batch_name;
    std::string latest_batch_state;
    std::optional<DeviceBackendTaskId> latest_batch_task_id;
    std::optional<DeviceBackendBackgroundTask> latest_batch_task;
    std::optional<DeviceBackendTaskId> latest_diagnostics_task_id;
    std::string latest_diagnostics_task_name;
    std::string latest_diagnostics_task_state;
    std::optional<DeviceBackendBackgroundTask> latest_diagnostics_task;
    std::optional<DeviceBackendTaskId> latest_recovery_task_id;
    std::string latest_recovery_task_name;
    std::string latest_recovery_task_state;
    std::optional<DeviceBackendBackgroundTask> latest_recovery_task;
    std::optional<DeviceBackendTaskId> latest_task_id;
    std::string latest_task_name;
    std::string latest_task_state;
    std::optional<DeviceBackendBackgroundTask> latest_task;
    StableId active_profile_id;
    StableId active_selection_id;
    std::string active_backend;
    std::string active_device_name;
    bool active_selection_degraded = false;
    bool has_active_selection = false;
    bool active_selection_validated = false;
    i64 active_selection_revision = 0;
    i64 active_selection_timestamp = 0;
    std::string active_selection_rationale;
    DeviceBackendGovernanceHealth governance_health = DeviceBackendGovernanceHealth::Unknown;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    bool lifecycle_bound = false;
    bool diagnostics_available = false;
    bool diagnostics_healthy = false;
    bool recovery_points_available = false;
    bool batch_ready = false;
    i32 warning_count = 0;
    i32 blocker_count = 0;
    std::string summary;
    std::vector<StableId> project_ids;
    std::vector<StableId> timeline_ids;
    std::vector<StableId> history_ids;
    std::vector<StableId> delivery_ids;
    std::string metadata_json;
    bool metadata_corrected = false;
    bool metadata_migrated = false;
};

class DeviceBackendSessionBridge {
public:
    explicit DeviceBackendSessionBridge(
        std::shared_ptr<DeviceBackendDocument> document,
        core::LifecycleKernel* lifecycle = nullptr);

    const std::shared_ptr<DeviceBackendDocument>& document() const { return document_; }
    core::LifecycleKernel* lifecycle() const { return lifecycle_; }
    void attach_lifecycle(core::LifecycleKernel* lifecycle) { lifecycle_ = lifecycle; }

    Result<DeviceBackendWorkspaceEntry> describe_workspace(
        std::string_view binding_key = {},
        std::string_view surface = "render.device_backend") const;
    Result<DeviceBackendWorkspaceEntry> describe_workspace(
        DeviceBackendWorkspaceBindingOptions options) const;

    DeviceBackendWorkspaceEntryView describe_workspace_entry(
        std::string_view binding_key = {},
        std::string_view surface = "render.device_backend") const;

    Result<void> sync_workspace_entry(
        std::string_view binding_key = {},
        std::string_view surface = "render.device_backend",
        bool update_session_facts = true,
        std::string_view fact_prefix = "render.device_backend");
    Result<void> sync_workspace_entry(
        const DeviceBackendWorkspaceEntry& workspace,
        bool update_session_facts = true,
        std::string_view fact_prefix = "render.device_backend");

    Result<void> sync_session_facts(
        std::string_view fact_prefix = "render.device_backend",
        std::string_view binding_key = {},
        std::string_view surface = "render.device_backend") const;
    Result<void> sync_session_facts(
        const DeviceBackendWorkspaceEntry& workspace,
        std::string_view fact_prefix = "render.device_backend") const;

    Result<void> remove_workspace_entry(std::string_view binding_key = {});

private:
    Result<void> validate_workspace_entry(const DeviceBackendWorkspaceEntry& workspace) const;

    std::shared_ptr<DeviceBackendDocument> document_;
    core::LifecycleKernel* lifecycle_ = nullptr;
};

using DeviceBackendSession = DeviceBackendSessionBridge;

} // namespace hola::render
