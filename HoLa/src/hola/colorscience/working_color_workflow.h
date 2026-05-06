#pragma once

#include "hola/automation/task_queue.h"
#include "hola/colorscience/working_color_pipeline.h"

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::color {

struct WorkingColorSessionIdTag {};
using WorkingColorSessionId = TypedId<WorkingColorSessionIdTag>;

enum class WorkingColorSessionState : i32 {
    Clean = 0,
    Dirty = 1,
    Diagnosed = 2,
    Recoverable = 3,
    Failed = 4,
};

enum class WorkingColorCommitMode : i32 {
    NonDestructiveFork = 0,
    ReplaceDraft = 1,
};

struct WorkingColorCommitPolicy {
    WorkingColorCommitMode mode = WorkingColorCommitMode::NonDestructiveFork;
    bool activate_after_commit = true;
    bool create_checkpoint = true;
    bool auto_recover_invalid_graph = true;
    bool auto_reflow_layout = true;
    bool run_governance_checks = true;
};

struct WorkingColorSessionSnapshot {
    WorkingColorSessionId session_id;
    WorkingColorDocumentId document_id;
    WorkingColorVersionId base_version_id;
    WorkingColorSessionState state = WorkingColorSessionState::Clean;
    WorkingColorGraph graph;
    WorkingColorValidationReport validation;
    WorkingColorLayoutDiagnostics layout;
    WorkingColorReferenceSemantics reference_semantics;
    std::optional<WorkingColorGovernanceReport> governance;
    std::optional<WorkingColorDiagnosticsSnapshot> diagnostics;
    std::string governance_status;
    std::string fingerprint;
    i32 unresolved_bridge_count = 0;
    bool dirty = false;
    bool bridge_manifest_resolved = false;
    bool bridge_contracts_valid = true;
    bool publish_ready = false;
};

class WorkingColorWorkflowSession {
public:
    explicit WorkingColorWorkflowSession(
        std::shared_ptr<WorkingColorPipelineDocument> document,
        WorkingColorVersionId base_version_id = {});

    WorkingColorSessionId id() const { return id_; }
    std::shared_ptr<WorkingColorPipelineDocument> document() const { return document_; }
    WorkingColorVersionId base_version_id() const { return base_version_id_; }
    WorkingColorSessionState state() const { return state_; }
    bool dirty() const { return dirty_; }

    const WorkingColorGraph& staged_graph() const { return staged_graph_; }
    Result<void> replace_staged_graph(WorkingColorGraph graph);

    Result<WorkingColorNodeId> add_node(
        WorkingColorNodeKind kind,
        WorkingColorNodePlacement placement = {},
        std::string name = {});
    Result<WorkingColorNodeId> insert_node_between(
        WorkingColorNodeId from,
        WorkingColorNodeId to,
        WorkingColorNodeKind kind,
        std::string name = {});
    Result<void> remove_node(
        WorkingColorNodeId id,
        bool reconnect_neighbors = true);
    Result<void> connect_nodes(
        WorkingColorNodeId from,
        WorkingColorNodeId to,
        bool enabled = true);
    Result<void> disconnect_nodes(
        WorkingColorNodeId from,
        WorkingColorNodeId to);
    Result<void> move_node(
        WorkingColorNodeId id,
        WorkingColorNodePlacement placement);
    Result<void> apply_node_placements(
        const std::vector<WorkingColorNodePlacementUpdate>& updates);
    Result<void> rename_node(
        WorkingColorNodeId id,
        std::string name);
    Result<void> set_node_enabled(
        WorkingColorNodeId id,
        bool enabled);
    Result<void> set_node_mix(
        WorkingColorNodeId id,
        f32 mix);
    Result<void> update_node_settings(
        WorkingColorNodeId id,
        WorkingColorNodeSettings settings);

    Result<WorkingColorSessionSnapshot> snapshot() const;
    Result<WorkingColorDiagnosticsSnapshot> diagnose(
        const WorkingColorAssetResolver& assets = {});
    Result<WorkingColorDiagnosticsSnapshot> diagnose(
        const img::Image& probe_image,
        const WorkingColorAssetResolver& assets = {});
    Result<WorkingColorLayoutNormalizationResult> normalize_layout(
        const WorkingColorLayoutConfig& config = {});
    Result<void> restore_persisted_state(
        WorkingColorSessionState state,
        bool dirty,
        std::string fingerprint,
        std::optional<WorkingColorDiagnosticsSnapshot> diagnostics = std::nullopt);
    Result<WorkingColorRecoveryPlan> plan_recovery() const;
    Result<void> apply_recovery();
    Result<void> reset_to_base();
    Result<WorkingColorBridgeManifest> build_bridge_manifest() const;

    Result<WorkingColorVersionId> commit(
        std::string actor,
        std::string version_name = {},
        std::string summary = {},
        WorkingColorCommitPolicy policy = {});

private:
    Result<void> ensure_document() const;
    void mark_dirty();

    WorkingColorSessionId id_ = WorkingColorSessionId::generate();
    std::shared_ptr<WorkingColorPipelineDocument> document_;
    WorkingColorVersionId base_version_id_;
    WorkingColorGraph staged_graph_;
    WorkingColorSessionState state_ = WorkingColorSessionState::Clean;
    std::optional<WorkingColorDiagnosticsSnapshot> last_diagnostics_;
    std::string fingerprint_;
    bool dirty_ = false;
};

struct WorkingColorBatchTaskRequest {
    std::string task_name;
    WorkingColorVersionId version_id;
    std::vector<WorkingColorBatchItem> items;
    WorkingColorAssetResolver assets;
    std::string actor;
};

struct WorkingColorDiagnosticTaskRequest {
    std::string task_name;
    WorkingColorVersionId version_id;
    WorkingColorAssetResolver assets;
    std::shared_ptr<img::Image> probe_image;
    std::string actor;
};

struct WorkingColorTaskSubmission {
    WorkingColorTaskId task_id;
    WorkingColorVersionId version_id;
    std::string name;
    std::shared_ptr<WorkingColorBatchReport> batch_report;
    std::shared_ptr<WorkingColorDiagnosticsSnapshot> diagnostics;
};

class WorkingColorAutomationBridge {
public:
    explicit WorkingColorAutomationBridge(
        std::shared_ptr<WorkingColorPipelineDocument> document,
        automation::TaskQueue* queue = nullptr);
    ~WorkingColorAutomationBridge();

    WorkingColorAutomationBridge(const WorkingColorAutomationBridge&) = delete;
    WorkingColorAutomationBridge& operator=(const WorkingColorAutomationBridge&) = delete;

    void attach_queue(automation::TaskQueue* queue);
    automation::TaskQueue* queue() const;
    void set_task_state_callback(std::function<void()> callback);

    Result<WorkingColorTaskSubmission> enqueue_batch(
        WorkingColorBatchTaskRequest request);
    Result<WorkingColorTaskSubmission> enqueue_diagnostics(
        WorkingColorDiagnosticTaskRequest request);

    std::optional<WorkingColorBackgroundTask> find_task(WorkingColorTaskId id) const;
    std::vector<WorkingColorBackgroundTask> tasks() const;

private:
    class AutomationTaskBase;
    class BatchAutomationTask;
    class DiagnosticsAutomationTask;

    struct TaskContext {
        WorkingColorTaskId id;
        WorkingColorVersionId version_id;
        std::string actor;
        bool batch_task = false;
    };

    void disconnect_queue_locked();
    void connect_queue_locked();
    void on_task_started(automation::AutoTaskPtr task);
    void on_task_completed(automation::AutoTaskPtr task);
    void on_task_failed(automation::AutoTaskPtr task);

    std::shared_ptr<WorkingColorPipelineDocument> document_;
    automation::TaskQueue* queue_ = nullptr;
    ConnectionId started_conn_ = 0;
    ConnectionId completed_conn_ = 0;
    ConnectionId failed_conn_ = 0;
    mutable std::mutex mutex_;
    std::function<void()> task_state_callback_;
    std::unordered_map<const automation::AutoTask*, TaskContext> contexts_;
    std::unordered_map<WorkingColorTaskId,
                       WorkingColorBackgroundTask,
                       TypedIdHash<WorkingColorTaskIdTag>> tasks_;
};

void register_working_color_workflow_types();

} // namespace hola::color
