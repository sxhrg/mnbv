#pragma once

#include "hola/colorscience/working_color_workflow.h"
#include "hola/colorscience/working_color_workspace.h"
#include "hola/core/lifecycle_kernel.h"

#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::color {

struct WorkingColorSessionRecord {
    WorkingColorSessionId session_id;
    WorkingColorDocumentId document_id;
    WorkingColorVersionId base_version_id;
    WorkingColorReferenceSemantics reference_semantics;
    WorkingColorSessionState state = WorkingColorSessionState::Clean;
    std::string fingerprint;
    std::string last_status_message;
    i32 validation_issue_count = 0;
    i32 validation_warning_count = 0;
    i32 validation_error_count = 0;
    i32 recovery_repair_count = 0;
    i32 unresolved_bridge_count = 0;
    bool dirty = false;
    bool diagnosed = false;
    bool recoverable = false;
    bool bridge_contracts_valid = true;
    bool bridge_manifest_resolved = false;
    bool publish_ready = false;
};

struct WorkingColorTaskRecord {
    WorkingColorTaskId task_id;
    WorkingColorVersionId version_id;
    std::string name;
    WorkingColorBackgroundTaskState state = WorkingColorBackgroundTaskState::Pending;
    std::string actor;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    f32 progress = 0.0f;
    std::string fingerprint;
    std::string status_message;
    i32 validation_issue_count = 0;
    i32 validation_warning_count = 0;
    i32 validation_error_count = 0;
    i32 recovery_repair_count = 0;
    i32 batch_total_items = 0;
    i32 batch_succeeded_items = 0;
    i32 batch_failed_items = 0;
    bool compiled = false;
    bool recovered = false;
    bool layout_requires_reflow = false;
    i32 unresolved_bridge_count = 0;
    bool bridge_contracts_valid = true;
    bool bridge_manifest_resolved = false;
    bool publish_ready = false;
    bool batch_task = false;
    std::string last_error;
};

struct WorkingColorNodePositionRecord {
    WorkingColorNodeId node_id;
    std::string name;
    WorkingColorNodeKind kind = WorkingColorNodeKind::ColorTransform;
    WorkingColorNodePlacement placement;
    i32 incoming_edge_count = 0;
    i32 outgoing_edge_count = 0;
    bool enabled = true;
};

enum class WorkingColorLayoutSubjectKind : i32 {
    Version = 0,
    Session = 1,
};

struct WorkingColorLayoutSnapshot {
    WorkingColorLayoutSubjectKind subject_kind = WorkingColorLayoutSubjectKind::Version;
    WorkingColorVersionId version_id;
    WorkingColorSessionId session_id;
    std::string fingerprint;
    WorkingColorLayoutDiagnostics diagnostics;
    std::vector<WorkingColorNodePositionRecord> nodes;
};

struct WorkingColorVersionRecord {
    WorkingColorVersionId version_id;
    StableId lineage_id;
    StableId object_version_id;
    StableId parent_version_id;
    SemanticVersion schema_version{1, 2, 0};
    u32 revision = 0;
    i64 generation = 0;
    WorkingColorVersionState state = WorkingColorVersionState::Draft;
    std::string name;
    std::string summary;
    std::string fingerprint;
    WorkingColorReferenceSemantics reference_semantics;
    std::optional<WorkingColorLayoutSnapshot> layout;
    WorkingColorSceneReferenceConfig scene;
    WorkingColorDisplayReferenceConfig display;
    i64 created_at_us = 0;
    i64 updated_at_us = 0;
    i32 audit_count = 0;
    i32 recovery_point_count = 0;
    i32 bridge_count = 0;
    i32 unresolved_bridge_count = 0;
    bool active = false;
    bool locked = false;
    bool bridge_contracts_valid = true;
    bool bridge_manifest_resolved = false;
    bool publish_ready = false;
    bool layout_requires_reflow = false;
    bool compilable = false;
};

enum class WorkingColorDiagnosticSubjectKind : i32 {
    Version = 0,
    Session = 1,
    Task = 2,
};

struct WorkingColorDiagnosticRecord {
    WorkingColorDiagnosticSubjectKind subject_kind = WorkingColorDiagnosticSubjectKind::Version;
    std::string subject_id;
    WorkingColorVersionId version_id;
    std::string fingerprint;
    std::optional<WorkingColorLayoutSnapshot> layout;
    std::string status_message;
    i64 recorded_at_us = 0;
    i32 validation_issue_count = 0;
    i32 validation_warning_count = 0;
    i32 validation_error_count = 0;
    i32 recovery_repair_count = 0;
    i32 unresolved_bridge_count = 0;
    bool compiled = false;
    bool recovered = false;
    bool layout_requires_reflow = false;
    bool bridge_contracts_valid = true;
    bool bridge_manifest_resolved = false;
    bool publish_ready = false;
};

struct WorkingColorRecoveryRecord {
    WorkingColorRecoveryId recovery_id;
    WorkingColorVersionId source_version_id;
    WorkingColorRecoveryReason reason = WorkingColorRecoveryReason::OperatorCheckpoint;
    std::string actor;
    std::string summary;
    std::string fingerprint;
    i64 created_at_us = 0;
    bool source_version_active = false;
    bool restorable = true;
};

struct WorkingColorAuditSummary {
    i64 event_count = 0;
    i64 last_timestamp_us = 0;
    WorkingColorAuditAction last_action = WorkingColorAuditAction::DocumentCreated;
    WorkingColorVersionId last_version_id;
    std::string last_actor;
    i32 layout_update_count = 0;
    i32 queued_task_count = 0;
    i32 completed_task_count = 0;
    i32 failed_task_count = 0;
    i32 batch_render_count = 0;
    i32 recovery_created_count = 0;
    i32 recovery_restored_count = 0;
    i32 publish_count = 0;
    i32 workspace_sync_count = 0;
};

struct WorkingColorProductionSyncOptions {
    WorkingColorWorkspaceBindingOptions workspace;
    std::string session_state_json;
    std::string fact_prefix = "color.working";
    std::string module_record_key = "color.working.production";
    bool write_workspace_entry = true;
    bool update_session_facts = true;
    bool update_module_record = true;
};

struct WorkingColorProductionSnapshot {
    WorkingColorDocumentId document_id;
    WorkingColorVersionId active_version_id;
    node::ObjectRef document_ref;
    node::ObjectRef active_version_ref;
    WorkingColorWorkspaceDescriptor workspace;
    WorkingColorLayoutSnapshot active_layout;
    WorkingColorBridgeManifest active_bridge_manifest;
    WorkingColorReferenceSemantics active_reference_semantics;
    WorkingColorAuditSummary audit_summary;
    std::string active_governance_status;
    i32 dirty_session_count = 0;
    i32 recoverable_session_count = 0;
    i32 pending_task_count = 0;
    i32 failed_task_count = 0;
    i32 completed_task_count = 0;
    i32 cancelled_task_count = 0;
    i32 unresolved_bridge_count = 0;
    i32 diagnostic_error_count = 0;
    i64 audit_count = 0;
    i64 recovery_point_count = 0;
    i64 captured_at_us = 0;
    bool active_publish_ready = false;
    bool active_bridge_manifest_resolved = false;
    bool active_bridge_contracts_valid = true;
    bool lifecycle_attached = false;
    bool queue_attached = false;
    std::vector<WorkingColorVersionRecord> versions;
    std::vector<WorkingColorDiagnosticRecord> diagnostics;
    std::vector<WorkingColorRecoveryRecord> recoveries;
    std::vector<WorkingColorSessionRecord> sessions;
    std::vector<WorkingColorLayoutSnapshot> session_layouts;
    std::vector<WorkingColorTaskRecord> tasks;
};

class WorkingColorProductionCoordinator {
public:
    explicit WorkingColorProductionCoordinator(
        std::shared_ptr<WorkingColorPipelineDocument> document,
        core::LifecycleKernel* lifecycle = nullptr,
        automation::TaskQueue* queue = nullptr);

    std::shared_ptr<WorkingColorPipelineDocument> document() const { return document_; }

    void attach_lifecycle(core::LifecycleKernel* lifecycle);
    core::LifecycleKernel* lifecycle() const;

    void attach_queue(automation::TaskQueue* queue);
    automation::TaskQueue* queue() const;

    WorkingColorAutomationBridge& automation_bridge() { return automation_bridge_; }
    const WorkingColorAutomationBridge& automation_bridge() const { return automation_bridge_; }

    Result<void> bind_lifecycle_route(
        node::ObjectLifecycleRoute route,
        std::string actor,
        std::string summary = {});
    Result<void> update_governance(
        WorkingColorGovernanceRules rules,
        std::string actor,
        std::string summary = {});

    Result<WorkingColorGovernanceReport> active_governance_report() const;

    Result<std::shared_ptr<WorkingColorWorkflowSession>> open_session(
        WorkingColorVersionId base_version_id = {});
    std::shared_ptr<WorkingColorWorkflowSession> find_session(WorkingColorSessionId id) const;
    Result<void> close_session(
        WorkingColorSessionId id,
        bool discard_dirty = false);

    Result<WorkingColorDiagnosticsSnapshot> diagnose_session(
        WorkingColorSessionId id,
        const WorkingColorAssetResolver& assets = {});
    Result<WorkingColorDiagnosticsSnapshot> diagnose_session(
        WorkingColorSessionId id,
        const img::Image& probe_image,
        const WorkingColorAssetResolver& assets = {});
    Result<WorkingColorRecoveryPlan> plan_session_recovery(WorkingColorSessionId id) const;
    Result<WorkingColorRecoveryPlan> apply_session_recovery(WorkingColorSessionId id);
    Result<WorkingColorVersionId> commit_session(
        WorkingColorSessionId id,
        std::string actor,
        std::string version_name = {},
        std::string summary = {},
        WorkingColorCommitPolicy policy = {},
        WorkingColorProductionSyncOptions options = {});
    Result<void> set_active_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {},
        WorkingColorProductionSyncOptions options = {});
    Result<void> approve_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {},
        WorkingColorProductionSyncOptions options = {});
    Result<void> publish_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {},
        WorkingColorProductionSyncOptions options = {});
    Result<void> archive_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {},
        WorkingColorProductionSyncOptions options = {});

    std::vector<WorkingColorSessionRecord> session_records() const;
    std::vector<WorkingColorLayoutSnapshot> session_layout_snapshots() const;
    std::vector<WorkingColorVersionRecord> version_records() const;
    Result<std::vector<WorkingColorDiagnosticRecord>> diagnostic_records() const;
    std::vector<WorkingColorRecoveryRecord> recovery_records() const;
    WorkingColorAuditSummary audit_summary() const;

    Result<WorkingColorTaskSubmission> enqueue_batch(
        WorkingColorBatchTaskRequest request,
        WorkingColorProductionSyncOptions options = {});
    Result<WorkingColorTaskSubmission> enqueue_diagnostics(
        WorkingColorDiagnosticTaskRequest request,
        WorkingColorProductionSyncOptions options = {});
    Result<std::optional<WorkingColorTaskRecord>> find_task_record(
        WorkingColorTaskId id) const;
    std::vector<WorkingColorTaskRecord> task_records() const;

    Result<WorkingColorProductionSnapshot> snapshot(
        WorkingColorProductionSyncOptions options = {}) const;
    Result<void> sync_workspace(WorkingColorProductionSyncOptions options = {});

    Result<void> export_audit_log(std::string_view path) const;
    Result<void> export_recovery_log(std::string_view path) const;
    Result<void> export_snapshot(
        std::string_view path,
        WorkingColorProductionSyncOptions options = {}) const;

    static Result<WorkingColorPipelineDocument> restore_from_workspace_entry(
        const core::SessionWorkspaceEntry& entry,
        bool prefer_recovery = true);

private:
    struct TaskContextRecord {
        std::string actor;
        bool batch_task = false;
        std::shared_ptr<WorkingColorBatchReport> batch_report;
        std::shared_ptr<WorkingColorDiagnosticsSnapshot> diagnostics;
    };

    Result<void> ensure_document() const;
    Result<void> refresh_session_facts(
        const WorkingColorProductionSyncOptions& options);
    void remember_task_context(
        const WorkingColorTaskSubmission& submission,
        std::string actor,
        bool batch_task);
    void remember_sync_options(const WorkingColorProductionSyncOptions& options);
    WorkingColorProductionSyncOptions sync_options_for_actor(
        std::string_view actor = {}) const;
    void on_automation_task_state_changed();
    Result<WorkingColorSessionRecord> make_session_record(
        const WorkingColorWorkflowSession& session) const;
    Result<WorkingColorVersionRecord> make_version_record(
        const WorkingColorVersion& version) const;
    Result<WorkingColorDiagnosticRecord> make_version_diagnostic_record(
        WorkingColorVersionId version_id,
        bool active_version) const;
    WorkingColorDiagnosticRecord make_task_diagnostic_record(
        const WorkingColorTaskRecord& task) const;
    Result<void> refresh_core_module_record(
        core::LifecycleKernel& lifecycle,
        const WorkingColorProductionSnapshot& snapshot,
        const WorkingColorProductionSyncOptions& options) const;

    mutable std::shared_mutex mutex_;
    std::shared_ptr<WorkingColorPipelineDocument> document_;
    core::LifecycleKernel* lifecycle_ = nullptr;
    WorkingColorAutomationBridge automation_bridge_;
    std::unordered_map<WorkingColorSessionId,
                       std::shared_ptr<WorkingColorWorkflowSession>,
                       TypedIdHash<WorkingColorSessionIdTag>> sessions_;
    std::unordered_map<WorkingColorTaskId,
                       TaskContextRecord,
                       TypedIdHash<WorkingColorTaskIdTag>> task_contexts_;
    std::optional<WorkingColorProductionSyncOptions> last_sync_options_;
};

void register_working_color_production_types();

Result<std::string> serialize_working_color_workspace_restore_metadata_json(
    const WorkingColorWorkspaceRestoreMetadata& metadata);
Result<std::string> serialize_working_color_workspace_restore_metadata_json(
    const WorkingColorWorkspaceDescriptor& descriptor,
    std::string_view session_state_json = {});
Result<WorkingColorWorkspaceRestoreMetadata>
deserialize_working_color_workspace_restore_metadata_record_json(
    std::string_view json);
Result<WorkingColorWorkspaceDescriptor> deserialize_working_color_workspace_restore_metadata_json(
    std::string_view json);

Result<std::string> serialize_working_color_production_snapshot_json(
    const WorkingColorProductionSnapshot& snapshot);
Result<WorkingColorProductionSnapshot> deserialize_working_color_production_snapshot_json(
    std::string_view json);

} // namespace hola::color
