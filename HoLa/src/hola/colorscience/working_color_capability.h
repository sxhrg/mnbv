#pragma once

#include "hola/colorscience/working_color_production.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hola::color {

struct WorkingColorCapabilityConfig {
    WorkingColorGovernanceRules governance;
    node::ObjectLifecycleRoute lifecycle_route;
    WorkingColorWorkspaceBindingOptions workspace;
    automation::TaskQueue* automation_queue = nullptr;
    bool open_session_on_create = true;
};

enum class WorkingColorCapabilityHealthState : i32 {
    Ready = 0,
    Degraded = 1,
    Blocked = 2,
    Recoverable = 3,
};

enum class WorkingColorCapabilityBlockerKind : i32 {
    GovernanceUnavailable = 0,
    GovernanceBlocked = 1,
    LifecycleRouteUnbound = 2,
    LayoutRequiresReflow = 3,
    ValidationErrors = 4,
    BridgeManifestUnresolved = 5,
    BridgeContractInvalid = 6,
    DirtySession = 7,
    RecoverableSession = 8,
    DiagnosticErrors = 9,
    BackgroundTaskFailed = 10,
    BackgroundTaskPending = 11,
    AutomationQueueDetached = 12,
    ExecutionPlanUnavailable = 13,
};

struct WorkingColorCapabilityBlocker {
    WorkingColorCapabilityBlockerKind kind =
        WorkingColorCapabilityBlockerKind::GovernanceBlocked;
    WorkingColorIssueSeverity severity = WorkingColorIssueSeverity::Warning;
    std::string code;
    std::string message;
    i32 count = 0;
    bool publish_blocking = false;
    bool recoverable = false;
    bool session_related = false;
    bool bridge_related = false;
    bool background_related = false;
};

struct WorkingColorCapabilityHealth {
    WorkingColorCapabilityHealthState state = WorkingColorCapabilityHealthState::Blocked;
    std::string summary;
    std::vector<WorkingColorCapabilityBlocker> blockers;
    i32 blocker_count = 0;
    i32 warning_count = 0;
    i32 error_count = 0;
    bool can_render = false;
    bool can_publish = false;
    bool can_queue_background = false;
    bool can_restore = false;
    bool has_open_work = false;
    bool has_recoverable_work = false;
    bool requires_operator_action = false;
    bool layout_ready = true;
    bool bridge_ready = true;
    bool diagnostics_clean = true;
    bool background_idle = true;
    bool lifecycle_ready = false;
};

struct WorkingColorCapabilitySnapshot {
    WorkingColorDocumentId document_id;
    WorkingColorVersionId active_version_id;
    node::ObjectRef document_ref;
    node::ObjectRef active_version_ref;
    WorkingColorLayoutDiagnostics active_layout;
    std::optional<WorkingColorLayoutSnapshot> active_layout_snapshot;
    std::optional<WorkingColorExecutionPlan> active_execution_plan;
    std::optional<WorkingColorBridgeManifest> active_bridge_manifest;
    WorkingColorReferenceSemantics active_reference_semantics;
    WorkingColorAuditSummary audit_summary;
    std::optional<WorkingColorGovernanceReport> governance;
    std::optional<WorkingColorDiagnosticsSnapshot> diagnostics;
    std::optional<WorkingColorSessionSnapshot> session;
    std::optional<WorkingColorLayoutSnapshot> session_layout_snapshot;
    std::optional<WorkingColorExecutionPlan> session_execution_plan;
    std::optional<WorkingColorBridgeManifest> session_bridge_manifest;
    std::optional<WorkingColorWorkspaceDescriptor> workspace;
    std::optional<WorkingColorProductionSnapshot> production;
    WorkingColorCapabilityHealth health;
    std::vector<WorkingColorBackgroundTask> background_tasks;
    std::vector<WorkingColorSessionRecord> session_records;
    std::vector<WorkingColorLayoutSnapshot> session_layout_snapshots;
    std::vector<WorkingColorVersionRecord> version_records;
    std::vector<WorkingColorDiagnosticRecord> diagnostic_records;
    std::vector<WorkingColorRecoveryRecord> recovery_records;
    std::vector<WorkingColorTaskRecord> task_records;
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
    bool automation_queue_attached = false;
    bool lifecycle_attached = false;
    bool publish_ready = false;
    bool active_bridge_manifest_resolved = false;
    bool active_bridge_contracts_valid = true;
};

WorkingColorCapabilityHealth evaluate_working_color_capability_health(
    const WorkingColorCapabilitySnapshot& snapshot);

class WorkingColorProductionRuntime {
public:
    static Result<WorkingColorProductionRuntime> create(
        std::string document_name = "Working Color Pipeline",
        WorkingColorCapabilityConfig config = {});
    static Result<WorkingColorProductionRuntime> restore_from_workspace_entry(
        const core::SessionWorkspaceEntry& entry,
        WorkingColorCapabilityConfig config = {},
        bool prefer_recovery = true);

    explicit WorkingColorProductionRuntime(
        std::shared_ptr<WorkingColorPipelineDocument> document,
        WorkingColorCapabilityConfig config = {});

    WorkingColorProductionRuntime(WorkingColorProductionRuntime&&) noexcept = default;
    WorkingColorProductionRuntime& operator=(WorkingColorProductionRuntime&&) noexcept = default;
    WorkingColorProductionRuntime(const WorkingColorProductionRuntime&) = delete;
    WorkingColorProductionRuntime& operator=(const WorkingColorProductionRuntime&) = delete;
    ~WorkingColorProductionRuntime() = default;

    std::shared_ptr<WorkingColorPipelineDocument> document() const { return document_; }
    const WorkingColorCapabilityConfig& config() const { return config_; }
    WorkingColorProductionCoordinator* coordinator();
    const WorkingColorProductionCoordinator* coordinator() const;

    Result<void> reconfigure(
        WorkingColorCapabilityConfig config,
        std::string actor = "system");

    void attach_automation_queue(automation::TaskQueue* queue);
    automation::TaskQueue* automation_queue() const;

    bool has_session() const { return session() != nullptr; }
    WorkingColorWorkflowSession* session();
    const WorkingColorWorkflowSession* session() const;

    Result<void> open_session(WorkingColorVersionId base_version_id = {});
    Result<void> discard_session();
    Result<void> reset_session_to_active_version();
    Result<WorkingColorSessionSnapshot> session_snapshot() const;
    Result<void> replace_session_graph(WorkingColorGraph graph);
    Result<WorkingColorNodeId> add_session_node(
        WorkingColorNodeKind kind,
        WorkingColorNodePlacement placement = {},
        std::string name = {});
    Result<WorkingColorNodeId> insert_session_node_between(
        WorkingColorNodeId from,
        WorkingColorNodeId to,
        WorkingColorNodeKind kind,
        std::string name = {});
    Result<void> remove_session_node(
        WorkingColorNodeId id,
        bool reconnect_neighbors = true);
    Result<void> connect_session_nodes(
        WorkingColorNodeId from,
        WorkingColorNodeId to,
        bool enabled = true);
    Result<void> disconnect_session_nodes(
        WorkingColorNodeId from,
        WorkingColorNodeId to);
    Result<void> move_session_node(
        WorkingColorNodeId id,
        WorkingColorNodePlacement placement);
    Result<void> apply_session_node_placements(
        const std::vector<WorkingColorNodePlacementUpdate>& updates);
    Result<void> rename_session_node(
        WorkingColorNodeId id,
        std::string name);
    Result<void> set_session_node_enabled(
        WorkingColorNodeId id,
        bool enabled);
    Result<void> set_session_node_mix(
        WorkingColorNodeId id,
        f32 mix);
    Result<void> update_session_node_settings(
        WorkingColorNodeId id,
        WorkingColorNodeSettings settings);

    Result<WorkingColorExecutionPlan> compile_active_execution_plan() const;
    Result<WorkingColorExecutionPlan> compile_session_execution_plan() const;
    Result<WorkingColorBridgeManifest> build_active_bridge_manifest() const;
    Result<WorkingColorBridgeManifest> build_session_bridge_manifest() const;
    Result<WorkingColorDiagnosticsSnapshot> diagnose_active_version(
        const WorkingColorAssetResolver& assets = {}) const;
    Result<WorkingColorDiagnosticsSnapshot> diagnose_active_version(
        const img::Image& probe_image,
        const WorkingColorAssetResolver& assets = {}) const;
    Result<::hola::GradingStack> build_active_legacy_grading_stack(
        const WorkingColorAssetResolver& assets = {}) const;
    Result<::hola::GradingStack> build_session_legacy_grading_stack(
        const WorkingColorAssetResolver& assets = {}) const;
    Result<std::shared_ptr<img::Image>> render_active_image(
        const img::Image& input,
        const WorkingColorAssetResolver& assets = {},
        CancelTokenPtr cancel = nullptr) const;
    Result<std::shared_ptr<img::Image>> render_session_image(
        const img::Image& input,
        const WorkingColorAssetResolver& assets = {},
        CancelTokenPtr cancel = nullptr) const;
    Result<WorkingColorLayoutSnapshot> describe_active_layout() const;
    Result<WorkingColorLayoutSnapshot> describe_session_layout() const;

    Result<WorkingColorDiagnosticsSnapshot> diagnose_session(
        const WorkingColorAssetResolver& assets = {});
    Result<WorkingColorDiagnosticsSnapshot> diagnose_session(
        const img::Image& probe_image,
        const WorkingColorAssetResolver& assets = {});
    Result<WorkingColorLayoutNormalizationResult> normalize_session_layout(
        const WorkingColorLayoutConfig& config = {});
    Result<WorkingColorRecoveryPlan> plan_session_recovery() const;
    Result<void> apply_session_recovery();

    Result<WorkingColorVersionId> commit_session(
        std::string actor,
        std::string version_name = {},
        std::string summary = {},
        WorkingColorCommitPolicy policy = {});

    Result<void> approve_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string summary = {});
    Result<void> publish_version(
        WorkingColorVersionId version_id,
        std::string actor,
        std::string approve_summary = {},
        std::string publish_summary = {});
    Result<void> approve_active_version(
        std::string actor,
        std::string summary = {});
    Result<void> publish_active_version(
        std::string actor,
        std::string approve_summary = {},
        std::string publish_summary = {});

    Result<WorkingColorTaskSubmission> enqueue_batch(
        WorkingColorBatchTaskRequest request);
    Result<WorkingColorTaskSubmission> enqueue_diagnostics(
        WorkingColorDiagnosticTaskRequest request);

    Result<WorkingColorWorkspaceDescriptor> workspace_descriptor() const;
    Result<WorkingColorGovernanceReport> active_governance_report() const;
    Result<std::vector<WorkingColorSessionRecord>> session_records() const;
    Result<std::vector<WorkingColorLayoutSnapshot>> session_layout_snapshots() const;
    Result<std::vector<WorkingColorVersionRecord>> version_records() const;
    Result<std::vector<WorkingColorDiagnosticRecord>> diagnostic_records() const;
    Result<std::vector<WorkingColorRecoveryRecord>> recovery_records() const;
    Result<WorkingColorAuditSummary> audit_summary() const;
    Result<std::optional<WorkingColorTaskRecord>> find_task_record(
        WorkingColorTaskId id) const;
    Result<std::vector<WorkingColorTaskRecord>> task_records() const;
    Result<WorkingColorProductionSnapshot> production_snapshot(
        WorkingColorProductionSyncOptions options = {}) const;
    Result<void> export_audit_log(std::string_view path) const;
    Result<void> export_recovery_log(std::string_view path) const;
    Result<void> export_snapshot(
        std::string_view path,
        WorkingColorProductionSyncOptions options = {}) const;
    Result<void> persist_workspace(
        std::string actor = "system",
        std::string summary = {});
    Result<void> sync_workspace(
        core::LifecycleKernel& lifecycle,
        std::string actor = "system",
        std::string summary = {});

    Result<WorkingColorCapabilitySnapshot> capture_state(
        bool include_session = true,
        bool include_diagnostics = true) const;

private:
    Result<void> ensure_document() const;
    Result<WorkingColorVersionId> resolve_active_version_id() const;
    Result<WorkingColorProductionCoordinator*> require_coordinator();
    Result<const WorkingColorProductionCoordinator*> require_coordinator() const;
    Result<WorkingColorWorkflowSession*> require_session();
    Result<const WorkingColorWorkflowSession*> require_session() const;
    Result<void> persist_session_state_sidecar(
        WorkingColorWorkspaceBindingOptions workspace) const;
    Result<void> sync_runtime_state(std::string actor);
    Result<void> apply_config(std::string actor, bool audit);

    std::shared_ptr<WorkingColorPipelineDocument> document_;
    WorkingColorCapabilityConfig config_;
    std::unique_ptr<WorkingColorProductionCoordinator> coordinator_;
    std::optional<WorkingColorSessionId> session_id_;
};

void register_working_color_capability_types();

} // namespace hola::color
