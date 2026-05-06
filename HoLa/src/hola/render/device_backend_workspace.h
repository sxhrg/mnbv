#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/render/device_backend_document.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::render {

struct DeviceBackendWorkspaceBindingOptions {
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "render";
    std::string surface = "render.device_backend";
    std::string kind = "device-backend";
    std::string actor = "system";
    bool restore_on_launch = true;
    bool write_primary_copy = true;
    bool write_recovery_copy = true;
};

struct DeviceBackendWorkspaceDescriptor {
    DeviceBackendDocumentId document_id;
    StableId workspace_id;
    SemanticVersion schema_version{1, 1, 0};
    std::string binding_key;
    std::string display_name;
    std::string primary_path;
    std::string recovery_path;
    std::string module = "render";
    std::string surface = "render.device_backend";
    std::string kind = "device-backend";
    std::string actor = "system";
    DeviceBackendGovernanceHealth governance_health = DeviceBackendGovernanceHealth::Unknown;
    i64 profile_count = 0;
    i64 draft_count = 0;
    i64 bridge_count = 0;
    i64 version_count = 0;
    i64 audit_count = 0;
    i64 recovery_point_count = 0;
    i64 batch_count = 0;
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
    i64 pending_task_count = 0;
    i64 running_task_count = 0;
    i64 completed_task_count = 0;
    i64 failed_task_count = 0;
    i64 cancelled_task_count = 0;
    bool background_tasks_idle = true;
    i64 active_updated_at_ms = 0;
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
    bool modified = false;
    bool restore_on_launch = true;
    bool lifecycle_bound = false;
    bool diagnostics_available = false;
    bool diagnostics_healthy = false;
    bool recovery_points_available = false;
    bool batch_ready = false;
    std::vector<StableId> project_ids;
    std::vector<StableId> timeline_ids;
    std::vector<StableId> history_ids;
    std::vector<StableId> delivery_ids;
    std::vector<std::string> warnings;
    std::vector<std::string> blockers;
};

class DeviceBackendWorkspaceBridge {
public:
    static Result<void> save_document(
        const DeviceBackendDocument& document,
        std::string_view path);

    static Result<std::shared_ptr<DeviceBackendDocument>> load_document(
        std::string_view path,
        Config* project_config = nullptr);

    static Result<DeviceBackendWorkspaceDescriptor> describe_document(
        DeviceBackendDocument& document,
        DeviceBackendWorkspaceBindingOptions options = {});

    static Result<std::string> serialize_descriptor_json(
        const DeviceBackendWorkspaceDescriptor& descriptor);

    static Result<DeviceBackendWorkspaceDescriptor> deserialize_descriptor_json(
        std::string_view json);

    static Result<core::SessionWorkspaceEntry> make_workspace_entry(
        DeviceBackendDocument& document,
        DeviceBackendWorkspaceBindingOptions options = {});

    static Result<void> persist_workspace(
        const DeviceBackendDocument& document,
        DeviceBackendWorkspaceBindingOptions options = {});

    static Result<void> sync_workspace(
        core::LifecycleKernel& lifecycle,
        DeviceBackendDocument& document,
        DeviceBackendWorkspaceBindingOptions options = {});

    static Result<std::shared_ptr<DeviceBackendDocument>> restore_document(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true,
        Config* project_config = nullptr);
};

} // namespace hola::render
