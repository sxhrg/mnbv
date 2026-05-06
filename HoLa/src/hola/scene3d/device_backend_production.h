#pragma once

#include "hola/core/lifecycle_kernel.h"
#include "hola/core/signal.h"
#include "hola/render/device_backend_capability.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::scene3d {

enum class DeviceBackendWorkflowKind : i32 {
    StageBinding = 0,
    Activation = 1,
    DiagnosticsRecovery = 2,
    BatchSubmission = 3,
};

const char* device_backend_workflow_kind_name(DeviceBackendWorkflowKind kind);

void register_scene3d_device_backend_production_types();

struct DeviceBackendProductionOptions {
    std::string binding_key_prefix = "scene3d.device_backend";
    std::string workspace_module = "scene3d";
    std::string workspace_surface = "scene3d.device_backend";
    std::string workspace_kind = "scene3d_device_backend";
    std::string workspace_display_name = "Scene3D Device Backend";
    std::string fact_prefix = "scene3d.device_backend";
    std::string module_record_key = "scene3d.device_backend";
    std::string module_name = "scene3d";
    std::string component_name = "device_backend";
    bool module_required = false;
    bool auto_create_workflow_checkpoint = true;
    bool auto_sync_workspace_entry = true;
    bool auto_sync_session_facts = true;
    bool auto_publish_module_record = true;
};

struct DeviceBackendBindingContext {
    std::string binding_key;
    std::string surface;
    std::string kind;
    std::string primary_path;
    std::string recovery_path;
    std::string display_name;
    std::optional<bool> modified;
    std::optional<bool> restore_on_launch;
    bool write_primary_copy = true;
    bool write_recovery_copy = true;
};

struct DeviceBackendWorkflowReportView {
    StableId workflow_id;
    StableId profile_id;
    std::string workflow_key;
    std::string actor = "system";
    DeviceBackendWorkflowKind kind = DeviceBackendWorkflowKind::StageBinding;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    std::string summary;
    std::string fact_prefix;
    DeviceBackendBindingContext workspace;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    std::string snapshot_summary;
    StableId batch_id;
    std::optional<render::DeviceBackendTaskId> batch_task_id;
    std::optional<render::DeviceBackendBackgroundTask> batch_task;
    std::optional<render::DeviceBackendBatchRecord> batch_record;
    std::optional<render::DeviceBackendTaskId> diagnostics_task_id;
    std::optional<render::DeviceBackendBackgroundTask> diagnostics_task;
    std::optional<render::DeviceBackendTaskId> recovery_task_id;
    std::optional<render::DeviceBackendBackgroundTask> recovery_task;
    std::optional<render::DeviceBackendTaskId> latest_background_task_id;
    std::string latest_background_task_name;
    std::string latest_background_task_state;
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
    bool rollback_attempted = false;
    bool rolled_back_on_failure = false;
    bool sync_workspace_entry_enabled = true;
    bool sync_session_facts_enabled = true;
    bool publish_module_record_enabled = true;
    bool synced_workspace_entry = false;
    bool synced_session_facts = false;
    bool published_module_record = false;
    Status rollback_status;
    Status status;
};

struct DeviceBackendWorkspaceEntryView {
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
    std::optional<render::DeviceBackendTaskId> latest_batch_task_id;
    std::optional<render::DeviceBackendBackgroundTask> latest_batch_task;
    std::optional<render::DeviceBackendTaskId> latest_diagnostics_task_id;
    std::string latest_diagnostics_task_name;
    std::string latest_diagnostics_task_state;
    std::optional<render::DeviceBackendBackgroundTask> latest_diagnostics_task;
    std::optional<render::DeviceBackendTaskId> latest_recovery_task_id;
    std::string latest_recovery_task_name;
    std::string latest_recovery_task_state;
    std::optional<render::DeviceBackendBackgroundTask> latest_recovery_task;
    std::optional<render::DeviceBackendTaskId> latest_task_id;
    std::string latest_task_name;
    std::string latest_task_state;
    std::optional<render::DeviceBackendBackgroundTask> latest_task;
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
    render::DeviceBackendGovernanceHealth governance_health =
        render::DeviceBackendGovernanceHealth::Unknown;
    bool lifecycle_bound = false;
    bool diagnostics_available = false;
    bool diagnostics_healthy = false;
    bool recovery_points_available = false;
    bool batch_ready = false;
    i32 warning_count = 0;
    i32 blocker_count = 0;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    std::string summary;
    std::vector<StableId> project_ids;
    std::vector<StableId> timeline_ids;
    std::vector<StableId> history_ids;
    std::vector<StableId> delivery_ids;
    std::optional<DeviceBackendWorkflowReportView> last_workflow_view;
    std::optional<render::DeviceBackendWorkspaceDescriptor> descriptor;
    std::string metadata_json;
    bool metadata_corrected = false;
    bool metadata_migrated = false;
};

struct DeviceBackendProductionState {
    StableId profile_id;
    render::DeviceBackendDocumentId document_id;
    StableId workspace_id;
    std::optional<render::DeviceBackendWorkspaceDescriptor> workspace;
    std::optional<render::DeviceBackendProductionSnapshot> production;
    std::optional<render::DeviceBackendGovernanceReport> governance;
    std::optional<render::DeviceBackendProfile> profile;
    std::optional<render::DeviceBackendDraft> draft;
    std::optional<render::DeviceBackendVersionRecord> active_version;
    std::optional<render::DeviceBackendSelection> active_selection;
    std::optional<node::ObjectLifecycleRoute> lifecycle_route;
    std::vector<render::DeviceBackendBridgeRecord> bridges;
    core::ModuleAssemblyState module_state = core::ModuleAssemblyState::Planned;
    std::string summary;
    Status status;
};

struct DeviceBackendWorkflowRequest {
    std::string workflow_key;
    std::string actor = "system";
    DeviceBackendWorkflowKind kind = DeviceBackendWorkflowKind::StageBinding;
    bool non_destructive = true;
    bool validate_before_commit = true;
    bool activate_on_commit = true;
    bool run_diagnostics_on_commit = false;
    bool enqueue_diagnostics_on_commit = false;
    bool enqueue_recovery_on_commit = false;
    bool auto_recover_on_commit = false;
    bool sync_workspace_entry_on_commit = true;
    bool sync_session_facts_on_commit = true;
    bool publish_module_record_on_commit = true;
    bool include_bound_profile_in_batch = true;
    bool stop_batch_on_failure = false;
    bool process_background_tasks_on_commit = false;
    std::string summary;
    std::string fact_prefix;
    std::string batch_name;
    std::vector<StableId> batch_profile_ids;
    StableId requested_batch_id;
    DeviceBackendBindingContext workspace;
    render::DeviceBackendScene3DBindingRequest binding;
};

struct DeviceBackendWorkflowSession {
    StableId workflow_id = StableId::generate();
    std::string workflow_key;
    std::string actor = "system";
    DeviceBackendWorkflowKind kind = DeviceBackendWorkflowKind::StageBinding;
    bool non_destructive = true;
    bool validate_before_commit = true;
    bool activate_on_commit = true;
    bool run_diagnostics_on_commit = false;
    bool enqueue_diagnostics_on_commit = false;
    bool enqueue_recovery_on_commit = false;
    bool auto_recover_on_commit = false;
    bool sync_workspace_entry_on_commit = true;
    bool sync_session_facts_on_commit = true;
    bool publish_module_record_on_commit = true;
    bool include_bound_profile_in_batch = true;
    bool stop_batch_on_failure = false;
    bool process_background_tasks_on_commit = false;
    bool active = false;
    bool created_profile = false;
    bool staged_update = false;
    i64 started_at_ms = 0;
    i64 baseline_audit_count = 0;
    std::string summary;
    std::string fact_prefix;
    std::string batch_name;
    std::vector<StableId> batch_profile_ids;
    StableId requested_batch_id;
    DeviceBackendBindingContext workspace;
    render::DeviceBackendScene3DBindingRequest binding;
    StableId profile_id;
    std::optional<render::DeviceBackendDocumentSnapshot> baseline_document;
    std::optional<render::DeviceBackendProfile> baseline_profile;
    std::optional<render::DeviceBackendRecoveryId> baseline_recovery_id;
    std::optional<node::ObjectLifecycleRoute> baseline_route;
    std::optional<render::DeviceBackendBridgeRecord> baseline_bridge;
    std::optional<render::DeviceBackendSelection> baseline_selection;
    render::Scene3DDeviceBackendBinding binding_result;
};

struct DeviceBackendWorkflowCommitReport {
    StableId workflow_id;
    StableId profile_id;
    std::string workflow_key;
    std::string actor = "system";
    DeviceBackendWorkflowKind kind = DeviceBackendWorkflowKind::StageBinding;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    i64 baseline_audit_count = 0;
    std::string summary;
    std::string fact_prefix;
    DeviceBackendBindingContext workspace;
    bool sync_workspace_entry_enabled = true;
    bool sync_session_facts_enabled = true;
    bool publish_module_record_enabled = true;
    std::optional<render::Scene3DDeviceBackendBinding> binding;
    std::optional<render::DeviceBackendSelection> preview_selection;
    std::optional<render::DeviceBackendSelection> committed_selection;
    std::optional<render::DeviceBackendTaskId> diagnostics_task_id;
    std::optional<render::DeviceBackendBackgroundTask> diagnostics_task;
    std::optional<render::DeviceBackendTaskId> recovery_task_id;
    std::optional<render::DeviceBackendBackgroundTask> recovery_task;
    std::optional<render::DeviceBackendDiagnostics> diagnostics;
    std::optional<render::DeviceBackendRecoveryPlan> recovery_plan;
    StableId batch_id;
    std::optional<render::DeviceBackendTaskId> batch_task_id;
    std::optional<render::DeviceBackendBackgroundTask> batch_task;
    std::optional<render::DeviceBackendBatchRecord> batch_record;
    std::vector<render::DeviceBackendAuditEntry> audit_entries;
    DeviceBackendProductionState snapshot;
    bool processed_background_tasks = false;
    bool rollback_attempted = false;
    bool rolled_back_on_failure = false;
    bool synced_workspace_entry = false;
    bool synced_session_facts = false;
    bool published_module_record = false;
    Status rollback_status;
    Status status;
};

struct DeviceBackendWorkflowRefreshOptions {
    bool refresh_diagnostics = false;
    bool process_background_tasks = false;
    std::optional<bool> sync_workspace_entry;
    std::optional<bool> sync_session_facts;
    std::optional<bool> publish_module_record;
};

class DeviceBackendProductionSession {
public:
    explicit DeviceBackendProductionSession(
        render::DeviceBackendProductionRuntime* runtime = nullptr,
        core::LifecycleKernel* lifecycle = nullptr,
        DeviceBackendProductionOptions options = {});

    void attach_runtime(render::DeviceBackendProductionRuntime* runtime);
    void attach_lifecycle(core::LifecycleKernel* lifecycle);

    render::DeviceBackendProductionRuntime* runtime() const { return runtime_; }
    core::LifecycleKernel* lifecycle() const;

    const DeviceBackendProductionOptions& options() const { return options_; }
    void set_options(DeviceBackendProductionOptions options) { options_ = std::move(options); }

    DeviceBackendWorkspaceEntryView describe_workspace_entry(
        DeviceBackendBindingContext context = {}) const;
    Result<DeviceBackendWorkspaceEntryView> refresh_workspace_entry_view(
        DeviceBackendBindingContext context = {},
        DeviceBackendWorkflowRefreshOptions options = {});

    Result<void> sync_workspace_entry(
        DeviceBackendBindingContext context = {},
        std::string_view actor = {},
        bool update_session_facts = true,
        bool publish_module_record = true);
    Result<void> persist_workspace(
        DeviceBackendBindingContext context = {},
        std::string_view actor = {}) const;
    Result<void> process_background_tasks(
        CancelTokenPtr cancel = nullptr,
        DeviceBackendBindingContext context = {},
        std::string_view actor = {},
        bool update_session_facts = true,
        bool publish_module_record = true);
    Result<render::DeviceBackendTaskId> enqueue_diagnostics(
        StableId profile_id = {},
        bool deep_probe = true,
        DeviceBackendBindingContext context = {},
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<render::DeviceBackendDiagnostics> sink = {});
    Result<render::DeviceBackendTaskId> enqueue_recovery(
        StableId profile_id = {},
        DeviceBackendBindingContext context = {},
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<render::DeviceBackendSelection> sink = {});
    Result<render::DeviceBackendTaskId> enqueue_batch(
        const render::DeviceBackendBatchRequest& request,
        DeviceBackendBindingContext context = {},
        std::string_view actor = {},
        std::string_view summary = {},
        std::shared_ptr<render::DeviceBackendBatchRecord> sink = {});
    std::optional<render::DeviceBackendBatchRecord> batch_record(const StableId& batch_id) const;
    std::optional<render::DeviceBackendBackgroundTask> background_task(
        const render::DeviceBackendTaskId& task_id) const;

    Result<void> remove_workspace_entry(std::string_view binding_key = {});

    Result<DeviceBackendProductionState> snapshot(
        StableId profile_id = {},
        bool refresh_diagnostics = false,
        bool deep_probe = true,
        DeviceBackendBindingContext context = {}) const;

    Result<DeviceBackendProductionState> publish_state(
        StableId profile_id = {},
        std::string_view detail = {},
        bool required = false,
        DeviceBackendBindingContext context = {});

    Result<void> sync_session_facts(
        StableId profile_id = {},
        std::string_view fact_prefix = {},
        DeviceBackendBindingContext context = {});
    Result<void> export_audit_log(std::string_view path) const;
    Result<void> export_recovery_log(std::string_view path) const;
    Result<void> export_snapshot(
        std::string_view path,
        DeviceBackendBindingContext context = {}) const;

    Result<DeviceBackendWorkflowSession> begin_workflow(const DeviceBackendWorkflowRequest& request);
    Result<DeviceBackendWorkflowCommitReport> commit_workflow(DeviceBackendWorkflowSession& session);
    Result<DeviceBackendWorkflowCommitReport> refresh_workflow_commit_report(
        const DeviceBackendWorkflowCommitReport& report,
        DeviceBackendWorkflowRefreshOptions options = {});
    Result<std::optional<DeviceBackendWorkflowCommitReport>> refresh_last_commit_report(
        DeviceBackendWorkflowRefreshOptions options = {});
    DeviceBackendWorkflowReportView describe_workflow_commit_report(
        const DeviceBackendWorkflowCommitReport& report) const;
    std::optional<DeviceBackendWorkflowReportView> describe_last_commit_report() const;
    Result<std::optional<DeviceBackendWorkflowReportView>> refresh_last_commit_report_view(
        DeviceBackendWorkflowRefreshOptions options = {});
    Status rollback_workflow(DeviceBackendWorkflowSession& session, std::string_view note = {});
    const std::optional<DeviceBackendWorkflowCommitReport>& last_commit_report() const {
        return last_commit_report_;
    }

    Signal<const DeviceBackendWorkspaceEntryView&> on_workspace_synced;
    Signal<const DeviceBackendProductionState&> on_state_published;
    Signal<const DeviceBackendWorkflowCommitReport&> on_workflow_committed;
    Signal<const DeviceBackendWorkflowSession&> on_workflow_rolled_back;

private:
    Result<render::DeviceBackendProductionCoordinator*> require_coordinator() const;
    Result<render::DeviceBackendDocument*> require_document() const;
    render::DeviceBackendWorkspaceBindingOptions make_workspace_options(
        const DeviceBackendBindingContext& context,
        std::string_view actor) const;
    render::DeviceBackendProductionSyncOptions make_sync_options(
        const DeviceBackendBindingContext& context,
        std::string_view actor,
        bool write_workspace_entry,
        bool update_session_facts,
        bool update_module_record) const;
    render::DeviceBackendProductionSyncOptions make_quiet_sync_options(
        const DeviceBackendBindingContext& context,
        std::string_view actor) const;
    render::DeviceBackendScene3DBindingRequest resolve_binding_request(
        const DeviceBackendWorkflowRequest& request) const;
    Result<void> restore_workflow_baseline(
        const DeviceBackendWorkflowSession& session,
        std::string_view note) const;
    std::vector<render::DeviceBackendAuditEntry> collect_audit_since(i64 baseline_audit_count) const;
    std::string default_binding_key(const render::DeviceBackendDocument& document) const;
    static core::ModuleAssemblyState module_state_from_health(
        render::DeviceBackendGovernanceHealth health);
    static std::string make_summary(const DeviceBackendProductionState& state);
    static std::string normalize_actor(std::string_view actor);
    static std::string default_workflow_key(DeviceBackendWorkflowKind kind);
    static i64 now_ms();
    std::string default_session_fact_prefix() const;
    std::optional<DeviceBackendWorkflowCommitReport> restore_last_commit_report_from_session_facts() const;
    void ensure_last_commit_report_loaded() const;

    render::DeviceBackendProductionRuntime* runtime_ = nullptr;
    core::LifecycleKernel* lifecycle_ = nullptr;
    DeviceBackendProductionOptions options_;
    mutable std::optional<DeviceBackendWorkflowCommitReport> last_commit_report_;
};

Result<std::string> serialize_device_backend_workspace_entry_view_json(
    const DeviceBackendWorkspaceEntryView& view);
Result<std::string> serialize_device_backend_production_state_json(
    const DeviceBackendProductionState& state);
Result<std::string> serialize_device_backend_workflow_request_json(
    const DeviceBackendWorkflowRequest& request);
Result<std::string> serialize_device_backend_workflow_session_json(
    const DeviceBackendWorkflowSession& session);
Result<std::string> serialize_device_backend_workflow_commit_report_json(
    const DeviceBackendWorkflowCommitReport& report);
Result<std::string> serialize_device_backend_workflow_report_view_json(
    const DeviceBackendWorkflowReportView& view);

} // namespace hola::scene3d
