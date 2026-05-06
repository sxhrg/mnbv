#pragma once

#include "hola/ai/runtime_workspace.h"
#include "hola/ml/model.h"
#include "hola/ml/runtime.h"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hola::ai {

using RuntimePolicy = ml::RuntimePolicy;
using Tensor = ml::Tensor;
using DataType = ml::DataType;
using TensorArtifactRole = ml::TensorArtifactRole;
using TensorArtifactDescriptor = ml::TensorArtifactDescriptor;
using TensorArtifact = ml::TensorArtifact;
using ModelArtifact = ml::ModelArtifact;
using RuntimeExecutionPlan = ml::RuntimeExecutionPlan;
using RuntimeExecutionRecord = ml::RuntimeExecutionRecord;
using RuntimeBatchItem = ml::RuntimeBatchItem;
using RuntimeBatchJob = ml::RuntimeBatchJob;
using RuntimeAuditId = ml::RuntimeAuditId;
using RuntimeAuditEntry = ml::RuntimeAuditEntry;
using RuntimeDiagnosticsSnapshot = ml::RuntimeDiagnosticsSnapshot;
using Model = ml::Model;
using ModelPtr = ml::ModelPtr;
using ModelRuntime = ml::ModelRuntime;
using TensorStore = ml::TensorStore;
using BackgroundQueue = automation::TaskQueue;

struct RuntimeObjectLifecycleRef {
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    StableId revision_id;
    StableId version_id;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    RuntimeLifecycleState lifecycle;
    std::unordered_map<std::string, std::string> metadata;
    i64 recorded_at_us = 0;
    std::string actor;
    std::string summary;
};

struct RuntimeModelRuntimeRef : RuntimeObjectLifecycleRef {
    RuntimeModelId id;
    std::string runtime_name;
    std::string display_name;
    ml::ModelInfo info;
    std::vector<RuntimeWorkflowId> workflow_ids;
};

struct RuntimeWorkflowRuntimeRef : RuntimeObjectLifecycleRef {
    RuntimeWorkflowId id;
    RuntimeModelId model_id;
    std::string name;
    std::string description;
    std::vector<RuntimeTensorContract> input_contracts;
    std::vector<RuntimeTensorContract> output_contracts;
    std::unordered_map<std::string, RuntimeTensorId> output_heads;
    RuntimeExecutionObjectId last_execution_id;
    std::vector<RuntimeExecutionObjectId> execution_ids;
};

struct RuntimeTensorRuntimeRef : RuntimeObjectLifecycleRef {
    RuntimeTensorId id;
    RuntimeWorkflowId workflow_id;
    RuntimeExecutionObjectId execution_id;
    TensorArtifactRole role = TensorArtifactRole::Input;
    TensorArtifactDescriptor descriptor;
};

struct RuntimeExecutionRuntimeRef : RuntimeObjectLifecycleRef {
    RuntimeExecutionObjectId id;
    RuntimeWorkflowId workflow_id;
    StableId workflow_version_id;
    std::string workflow_name;
    std::string label;
    RuntimeModelId model_id;
    StableId model_version_id;
    RuntimeExecutionState state = RuntimeExecutionState::Draft;
    StatusCode status_code = StatusCode::Ok;
    std::string error_message;
    std::vector<RuntimeInputBinding> input_bindings;
    std::vector<RuntimeTensorId> input_tensor_ids;
    std::vector<RuntimeTensorId> output_tensor_ids;
    std::unordered_map<std::string, RuntimeTensorId> output_heads;
    bool publish_outputs = true;
    std::vector<RuntimeAuditId> audit_ids;
    RuntimeRecoveryCaseId recovery_id;
    RuntimeDiagnosticsSnapshot diagnostics;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    f64 inference_time_ms = 0.0;
};

struct RuntimeBatchHandoffRuntimeRef {
    RuntimeBatchRecordId batch_id;
    SemanticVersion schema_version{1, 0, 0};
    RuntimeWorkspaceId source_workspace_id;
    ProjectId source_project_id;
    i64 created_at_us = 0;
    std::string payload_checksum;
};

struct RuntimePendingExecutionRuntimeRef {
    RuntimeExecutionObjectId execution_id;
    RuntimeWorkflowId workflow_id;
    StableId workflow_version_id;
    std::string workflow_name;
    std::string label;
    RuntimeModelId model_id;
    StableId model_version_id;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState workflow_lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeInputBinding> inputs;
    std::unordered_map<std::string, std::string> metadata;
    std::string actor;
    std::string summary;
    bool publish_outputs = true;
    RuntimeBatchRecordId batch_id;
    size_t batch_item_index = static_cast<size_t>(-1);
};

struct RuntimeBatchItemRuntimeRef {
    RuntimeWorkflowId workflow_id;
    StableId workflow_version_id;
    std::string workflow_name;
    std::string label;
    RuntimeExecutionObjectId execution_id;
    StatusCode status_code = StatusCode::Ok;
    std::string error_message;
    std::vector<RuntimeInputBinding> inputs;
    std::optional<RuntimePendingExecutionRuntimeRef> pending;
};

struct RuntimeBatchRuntimeRef : RuntimeObjectLifecycleRef {
    RuntimeBatchRecordId id;
    ml::RuntimeBatchId runtime_batch_id;
    std::string name;
    RuntimeBackgroundTaskState submission_state = RuntimeBackgroundTaskState::Queued;
    RuntimeBatchState state = RuntimeBatchState::Queued;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    i32 total_requests = 0;
    i32 completed_requests = 0;
    i32 failed_requests = 0;
    f32 progress = 0.0f;
    std::optional<RuntimeBatchHandoffRuntimeRef> handoff;
    std::vector<RuntimeBatchItemRuntimeRef> items;
    std::vector<std::string> errors;
};

struct RuntimeRecoveryRuntimeRef {
    RuntimeRecoveryCaseId id;
    RuntimeExecutionObjectId execution_id;
    RuntimeWorkflowId workflow_id;
    RuntimeRecoveryState state = RuntimeRecoveryState::Pending;
    std::string reason;
    std::vector<ml::RuntimeRecoveryAction> actions;
    RuntimeDiagnosticsSnapshot diagnostics;
    RuntimeExecutionObjectId applied_execution_id;
    i32 apply_attempts = 0;
    StatusCode apply_status_code = StatusCode::Ok;
    std::string last_error;
    i64 created_at_us = 0;
    i64 applied_at_us = 0;
    std::vector<RuntimeBridgeRef> bridges;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeRevisionRuntimeRef : RuntimeObjectLifecycleRef {
    RuntimeWorkspaceObjectHandle subject;
    RuntimeWorkspaceObjectHandle owner;
};

struct RuntimeBackgroundTaskRuntimeRef {
    RuntimeBackgroundTaskId id;
    RuntimeBackgroundTaskKind kind = RuntimeBackgroundTaskKind::WorkflowSubmission;
    RuntimeBackgroundTaskState state = RuntimeBackgroundTaskState::Queued;
    RuntimeWorkspaceObjectHandle subject;
    RuntimeExecutionObjectId execution_id;
    RuntimeBatchRecordId batch_id;
    ml::RuntimeBatchId runtime_batch_id;
    std::string name;
    std::string actor;
    std::string summary;
    std::string last_error;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    std::unordered_map<std::string, std::string> metadata;
    std::vector<RuntimePendingExecutionRuntimeRef> pending_requests;
    std::vector<RuntimeLineageEdge> lineage_edges;
};

struct RuntimeExecutionProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeModelRuntimeRef model;
    RuntimeObjectLifecycleRef model_revision;
    RuntimeWorkflowRuntimeRef workflow;
    RuntimeObjectLifecycleRef workflow_revision;
    RuntimeExecutionRuntimeRef execution;
    std::vector<RuntimeTensorRuntimeRef> inputs;
    std::vector<RuntimeTensorRuntimeRef> outputs;
    std::optional<RuntimeBatchRuntimeRef> batch;
    std::optional<RuntimeRecoveryRuntimeRef> recovery;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeBatchItemProductionRecord {
    RuntimeBatchItemRuntimeRef item;
    StatusCode linked_execution_status_code = StatusCode::Ok;
    std::string linked_execution_error_message;
    std::optional<RuntimeExecutionProductionRecord> execution;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeModelProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeModelRuntimeRef model;
    RuntimeObjectLifecycleRef model_revision;
    std::vector<RuntimeWorkflowRuntimeRef> workflows;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeModelRevisionProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeModelRuntimeRef model;
    RuntimeObjectLifecycleRef model_revision;
    std::vector<RuntimeWorkflowRuntimeRef> workflows;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeWorkflowProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeModelRuntimeRef model;
    RuntimeObjectLifecycleRef model_revision;
    RuntimeWorkflowRuntimeRef workflow;
    RuntimeObjectLifecycleRef workflow_revision;
    std::unordered_map<std::string, RuntimeTensorRuntimeRef> output_heads;
    std::optional<RuntimeExecutionRuntimeRef> last_execution;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeWorkflowRevisionProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeModelRuntimeRef model;
    RuntimeObjectLifecycleRef model_revision;
    RuntimeWorkflowRuntimeRef workflow;
    RuntimeObjectLifecycleRef workflow_revision;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeTensorProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeTensorRuntimeRef tensor;
    std::optional<RuntimeTensorRuntimeRef> parent;
    std::optional<RuntimeWorkflowRuntimeRef> workflow;
    std::optional<RuntimeObjectLifecycleRef> workflow_revision;
    std::optional<RuntimeExecutionRuntimeRef> execution;
    std::optional<RuntimeBatchRuntimeRef> batch;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeRecoveryProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeRecoveryRuntimeRef recovery;
    std::optional<RuntimeWorkflowRuntimeRef> workflow;
    std::optional<RuntimeObjectLifecycleRef> workflow_revision;
    std::optional<RuntimeExecutionRuntimeRef> execution;
    std::optional<RuntimeBatchRuntimeRef> batch;
    std::optional<RuntimeExecutionRuntimeRef> applied_execution;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeBatchProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeBatchRuntimeRef batch;
    std::vector<RuntimeBatchItemProductionRecord> items;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimePendingExecutionProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimePendingExecutionRuntimeRef pending;
    StatusCode linked_batch_status_code = StatusCode::Ok;
    std::string linked_batch_error_message;
    std::optional<RuntimeBatchProductionRecord> batch;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeBackgroundTaskProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeBackgroundTaskRuntimeRef task;
    StatusCode linked_execution_status_code = StatusCode::Ok;
    std::string linked_execution_error_message;
    StatusCode linked_batch_status_code = StatusCode::Ok;
    std::string linked_batch_error_message;
    std::optional<RuntimeExecutionProductionRecord> execution;
    std::vector<RuntimePendingExecutionProductionRecord> pending_requests;
    std::optional<RuntimeBatchProductionRecord> batch;
    std::vector<RuntimeLineageEdge> lineage_edges;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct RuntimeWorkspaceProductionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeGovernanceReport governance_report;
    StatusCode validation_status_code = StatusCode::Ok;
    std::string validation_error_message;
    std::vector<RuntimeModelRuntimeRef> models;
    std::vector<RuntimeRevisionRuntimeRef> model_revisions;
    std::vector<RuntimeWorkflowRuntimeRef> workflows;
    std::vector<RuntimeRevisionRuntimeRef> workflow_revisions;
    std::vector<RuntimeTensorRuntimeRef> tensors;
    std::vector<RuntimeRevisionRuntimeRef> tensor_revisions;
    std::vector<RuntimeExecutionRuntimeRef> executions;
    std::vector<RuntimeBatchRuntimeRef> batches;
    std::vector<RuntimeRecoveryRuntimeRef> recoveries;
    std::vector<RuntimePendingExecutionRuntimeRef> pending_executions;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeBridgeBindingView> bridge_bindings;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

class ContentRuntimeSystem {
public:
    explicit ContentRuntimeSystem(RuntimePolicy policy = {},
                                  RuntimeGovernanceRules governance = {});

    RuntimeWorkspace& workspace();
    const RuntimeWorkspace& workspace() const;

    ModelRuntime& runtime();
    const ModelRuntime& runtime() const;
    BackgroundQueue& background_queue();
    const BackgroundQueue& background_queue() const;

    const RuntimeWorkspaceId& workspace_id() const;
    const ProjectId& project_id() const;
    const std::string& project_name() const;
    const RuntimeGovernanceRules& governance() const;

    void set_project_identity(ProjectId project_id, std::string project_name);
    void set_governance(RuntimeGovernanceRules governance);
    void clear();

    Result<RuntimeModelId> register_model(const RuntimeModelRegistration& registration,
                                          ModelPtr model,
                                          const TensorStore* weights = nullptr);

    Result<void> reattach_model(RuntimeModelId id,
                                ModelPtr model,
                                const TensorStore* weights = nullptr,
                                std::string actor = {},
                                std::string summary = {});

    Result<void> reattach_model(std::string_view runtime_name,
                                ModelPtr model,
                                const TensorStore* weights = nullptr,
                                std::string actor = {},
                                std::string summary = {});

    Result<void> update_model_lifecycle(RuntimeModelId id,
                                        const RuntimeLifecycleUpdate& update);

    Result<RuntimeWorkflowId> create_workflow(const RuntimeWorkflowCreateInfo& info);

    Result<void> revise_workflow(RuntimeWorkflowId id,
                                 const RuntimeWorkflowCreateInfo& info);

    Result<void> update_workflow_lifecycle(RuntimeWorkflowId id,
                                           const RuntimeLifecycleUpdate& update);

    Result<RuntimeTensorId> stage_tensor(const RuntimeTensorStageInfo& info,
                                         const Tensor& tensor);

    Result<RuntimeExecutionObjectId> run_workflow(const RuntimeWorkflowRunRequest& request,
                                                  CancelTokenPtr cancel = nullptr);

    Result<RuntimeExecutionObjectId> submit_workflow(const RuntimeWorkflowRunRequest& request,
                                                     CancelTokenPtr cancel = nullptr);

    Result<RuntimeBatchRecordId> submit_batch(const RuntimeBatchSubmitInfo& info,
                                              CancelTokenPtr cancel = nullptr);
    Result<RuntimeBatchHandoff> create_batch_handoff(const RuntimeBatchSubmitInfo& info);
    Result<RuntimeBatchRecordId> submit_batch_handoff(const RuntimeBatchHandoff& handoff,
                                                      CancelTokenPtr cancel = nullptr);

    Result<void> wait_batch(RuntimeBatchRecordId id);

    Result<RuntimeExecutionObjectId> apply_recovery(RuntimeRecoveryCaseId id,
                                                    CancelTokenPtr cancel = nullptr);

    Result<void> discard_recovery(RuntimeRecoveryCaseId id,
                                  std::string actor = {},
                                  std::string summary = {});

    Result<RuntimeBackgroundTaskId> enqueue_background_run(const RuntimeWorkflowRunRequest& request);

    Result<RuntimeBackgroundTaskId> enqueue_background_batch(const RuntimeBatchSubmitInfo& info);

    Result<void> resume_background_tasks(std::string actor = {},
                                         std::string summary = {});

    Result<void> process_background_queue(CancelTokenPtr cancel = nullptr);

    RuntimeWorkspaceDiagnostics diagnostics() const;
    RuntimeGovernanceReport governance_report() const;
    Result<void> validate() const;

    Result<void> save_archive(const RuntimeWorkspaceArchivePaths& paths) const;

    Result<void> load_archive(const RuntimeWorkspaceArchivePaths& paths);

    Result<void> export_workspace_audit_log(std::string_view path) const;

    Result<RuntimeWorkspaceProductionRecord> describe_workspace() const;
    Result<RuntimeModelProductionRecord> describe_model(
        RuntimeModelId id) const;
    Result<RuntimeModelRevisionProductionRecord> describe_model_revision(
        RuntimeModelId id,
        const StableId& version_id) const;
    Result<RuntimeModelRevisionProductionRecord> describe_model_revision(
        const StableId& revision_id) const;
    Result<RuntimeWorkflowProductionRecord> describe_workflow(
        RuntimeWorkflowId id) const;
    Result<RuntimeWorkflowRevisionProductionRecord> describe_workflow_revision(
        RuntimeWorkflowId id,
        const StableId& version_id) const;
    Result<RuntimeWorkflowRevisionProductionRecord> describe_workflow_revision(
        const StableId& revision_id) const;
    Result<RuntimeTensorProductionRecord> describe_tensor(
        RuntimeTensorId id) const;
    Result<RuntimeRecoveryProductionRecord> describe_recovery(
        RuntimeRecoveryCaseId id) const;
    Result<RuntimeExecutionProductionRecord> describe_execution(
        RuntimeExecutionObjectId id) const;
    Result<RuntimePendingExecutionRuntimeRef> describe_pending_execution(
        RuntimeExecutionObjectId id) const;
    Result<RuntimePendingExecutionProductionRecord> describe_pending_execution_production(
        RuntimeExecutionObjectId id) const;
    Result<std::vector<RuntimePendingExecutionProductionRecord>> describe_pending_executions() const;
    Result<RuntimeBatchProductionRecord> describe_batch(
        RuntimeBatchRecordId id) const;
    Result<RuntimeBackgroundTaskRuntimeRef> describe_background_task(
        RuntimeBackgroundTaskId id) const;
    Result<RuntimeBackgroundTaskProductionRecord> describe_background_task_production(
        RuntimeBackgroundTaskId id) const;

    std::optional<RuntimeModelObject> find_model(RuntimeModelId id) const;
    std::optional<RuntimeModelObject> find_model(std::string_view runtime_name) const;
    std::optional<RuntimeModelRevisionRecord> find_model_revision(
        RuntimeModelId id,
        const StableId& version_id) const;
    std::optional<RuntimeModelRevisionRecord> find_model_revision(
        const StableId& revision_id) const;
    std::optional<RuntimeWorkflowObject> find_workflow(RuntimeWorkflowId id) const;
    std::optional<RuntimeWorkflowObject> find_workflow(std::string_view name) const;
    std::optional<RuntimeWorkflowRevisionRecord> find_workflow_revision(
        RuntimeWorkflowId id,
        const StableId& version_id) const;
    std::optional<RuntimeWorkflowRevisionRecord> find_workflow_revision(
        const StableId& revision_id) const;
    std::optional<RuntimeTensorObject> find_tensor(RuntimeTensorId id) const;
    std::optional<RuntimeExecutionObject> find_execution(RuntimeExecutionObjectId id) const;
    std::optional<RuntimeBatchObject> find_batch(RuntimeBatchRecordId id) const;
    std::optional<RuntimeRecoveryCase> find_recovery(RuntimeRecoveryCaseId id) const;
    std::optional<RuntimeBackgroundTaskRecord> find_background_task(RuntimeBackgroundTaskId id) const;

    std::vector<RuntimeModelObject> model_objects() const;
    std::vector<RuntimeModelRevisionRecord> model_revisions(RuntimeModelId id) const;
    std::vector<RuntimeWorkflowObject> workflow_objects() const;
    std::vector<RuntimeWorkflowRevisionRecord> workflow_revisions(RuntimeWorkflowId id) const;
    std::vector<RuntimeTensorObject> tensor_objects() const;
    std::vector<RuntimeExecutionObject> execution_objects() const;
    std::vector<RuntimeBatchObject> batch_objects() const;
    std::vector<RuntimeRecoveryCase> recovery_cases() const;
    std::vector<RuntimeBackgroundTaskRecord> background_tasks() const;
    std::vector<RuntimePendingExecutionRuntimeRef> pending_executions() const;
    std::vector<RuntimeWorkspaceAuditRecord> audit_log() const;
    std::vector<RuntimeBridgeBindingView> bridge_bindings() const;
    std::vector<RuntimeWorkspaceObjectHandle> find_bridge_subjects(const StableId& object_id) const;
    std::vector<RuntimeWorkspaceObjectHandle> find_bridge_subjects(std::string_view external_key) const;

    Signal<RuntimeWorkspaceAuditRecord>& audit_emitted();
    const Signal<RuntimeWorkspaceAuditRecord>& audit_emitted() const;
    Signal<RuntimeExecutionObject>& execution_recorded();
    const Signal<RuntimeExecutionObject>& execution_recorded() const;
    Signal<RuntimeBatchObject>& batch_recorded();
    const Signal<RuntimeBatchObject>& batch_recorded() const;
    Signal<RuntimeRecoveryCase>& recovery_recorded();
    const Signal<RuntimeRecoveryCase>& recovery_recorded() const;
    Signal<RuntimeBackgroundTaskRecord>& background_task_recorded();
    const Signal<RuntimeBackgroundTaskRecord>& background_task_recorded() const;

private:
    RuntimeWorkspace workspace_;
};

} // namespace hola::ai
