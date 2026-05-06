#pragma once

#include "hola/automation/task_queue.h"
#include "hola/core/cancel_token.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/typed_id.h"
#include "hola/diag/health.h"
#include "hola/ml/model.h"
#include "hola/ml/runtime.h"
#include "hola/node/object_model.h"

#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ml {

struct RuntimeWorkspaceIdTag {};
struct RuntimeWorkflowIdTag {};
struct RuntimeBatchRecordIdTag {};
struct RuntimeWorkspaceAuditIdTag {};
struct RuntimeBackgroundTaskIdTag {};

using RuntimeWorkspaceId = TypedId<RuntimeWorkspaceIdTag>;
using RuntimeWorkflowId = TypedId<RuntimeWorkflowIdTag>;
using RuntimeBatchRecordId = TypedId<RuntimeBatchRecordIdTag>;
using RuntimeWorkspaceAuditId = TypedId<RuntimeWorkspaceAuditIdTag>;
using RuntimeBackgroundTaskId = TypedId<RuntimeBackgroundTaskIdTag>;

using RuntimeModelId = ModelArtifactId;
using RuntimeTensorId = TensorArtifactId;
using RuntimeExecutionObjectId = RuntimeExecutionId;
using RuntimeRecoveryCaseId = RuntimeRecoveryId;

enum class RuntimeWorkspaceObjectKind : i32 {
    None = 0,
    Model,
    Workflow,
    Tensor,
    Execution,
    Batch,
    Recovery,
    WorkflowRevision,
    ModelRevision,
    TensorRevision,
    BackgroundTask,
};

enum class RuntimeBridgeKind : i32 {
    Generic = 0,
    ImageDocument,
    AudioObject,
    VideoObject,
    TimelineNode,
    TimelineClip,
    DeliveryPackage,
    Project,
    HistoryRecord,
};

enum class RuntimeApprovalState : i32 {
    Draft = 0,
    InReview,
    ChangesRequested,
    Approved,
    Rejected,
    Superseded,
};

enum class RuntimeDeliveryState : i32 {
    Working = 0,
    ReadyForDelivery,
    Delivered,
    Published,
    Archived,
    Recalled,
};

enum class RuntimeBackgroundTaskState : i32 {
    Queued = 0,
    Submitted,
    Running,
    Completed,
    Failed,
    Cancelled,
};

enum class RuntimeBackgroundTaskKind : i32 {
    WorkflowSubmission = 0,
    BatchSubmission = 1,
};

enum class RuntimeGovernanceReadiness : i32 {
    Ready = 0,
    AttentionRequired,
    Blocked,
};

enum class RuntimeLineageEdgeKind : i32 {
    ModelOwnsWorkflow = 0,
    WorkflowHasRevision,
    ModelHasRevision,
    TensorHasRevision,
    WorkflowStagesTensor,
    TensorDerivedFromTensor,
    TensorFeedsExecution,
    ExecutionProducesTensor,
    WorkflowRunsExecution,
    BatchContainsExecution,
    ExecutionOpenedRecovery,
    RecoveryAppliedExecution,
    WorkflowQueuesBackgroundTask,
    BackgroundTaskRunsExecution,
    BackgroundTaskSubmitsBatch,
};

struct RuntimeWorkspaceObjectHandle {
    RuntimeWorkspaceObjectKind kind = RuntimeWorkspaceObjectKind::None;
    StableId id;

    bool is_valid() const;
};

struct RuntimeLineageEdge {
    RuntimeLineageEdgeKind kind = RuntimeLineageEdgeKind::WorkflowRunsExecution;
    RuntimeWorkspaceObjectHandle from;
    RuntimeWorkspaceObjectHandle to;
    std::string label;
    i64 timestamp_us = 0;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeLineageSnapshot {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    i64 generated_at_us = 0;
    i64 object_count = 0;
    std::vector<RuntimeWorkspaceObjectHandle> roots;
    std::vector<RuntimeWorkspaceObjectHandle> leaves;
    std::vector<RuntimeLineageEdge> edges;

    bool empty() const { return object_count == 0 && edges.empty(); }
};

struct RuntimeLifecycleState {
    RuntimeApprovalState approval_state = RuntimeApprovalState::Draft;
    RuntimeDeliveryState delivery_state = RuntimeDeliveryState::Working;
    i64 created_at_us = 0;
    i64 updated_at_us = 0;
};

struct RuntimeBridgeRef {
    RuntimeBridgeKind kind = RuntimeBridgeKind::Generic;
    StableId object_id;
    std::string core_route;
    std::string type_name;
    std::string display_name;
    std::string external_key;
    std::unordered_map<std::string, std::string> metadata;

    bool has_object_identity() const { return !object_id.is_nil(); }
    bool has_external_identity() const { return !external_key.empty(); }
    bool is_valid() const;
    std::string identity_key() const;
    std::string dedupe_key() const;
    std::string describe_identity() const;
};

RuntimeBridgeRef make_object_bridge_ref(
    RuntimeBridgeKind kind,
    std::string core_route,
    std::string type_name,
    const StableId& object_id,
    std::string display_name = {},
    std::unordered_map<std::string, std::string> metadata = {});

RuntimeBridgeRef make_external_bridge_ref(
    RuntimeBridgeKind kind,
    std::string core_route,
    std::string type_name,
    std::string external_key,
    std::string display_name = {},
    std::unordered_map<std::string, std::string> metadata = {});

struct RuntimeTensorContract {
    std::string name;
    std::vector<i32> shape;
    DataType dtype = DataType::Float32;
    bool optional = false;
    bool validate_dtype = false;
    std::string semantic_label;

    Result<void> validate(const TensorArtifactDescriptor& descriptor) const;
};

struct RuntimeGovernanceRules {
    SemanticVersion schema_version{1, 0, 0};
    bool require_project_binding = true;
    bool require_contract_validation = true;
    bool require_non_destructive_lineage = true;
    bool require_runtime_audit = true;
    bool require_recovery_case_for_failures = true;
    bool require_route_for_published_outputs = true;
    bool mirror_security_audit = true;
};

struct RuntimeLifecycleUpdate {
    RuntimeApprovalState approval_state = RuntimeApprovalState::Draft;
    RuntimeDeliveryState delivery_state = RuntimeDeliveryState::Working;
    std::string actor;
    std::string summary;
};

struct RuntimeModelRegistration {
    std::string runtime_name;
    std::string display_name;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    RuntimeApprovalState approval_state = RuntimeApprovalState::Draft;
    RuntimeDeliveryState delivery_state = RuntimeDeliveryState::Working;
    std::string actor;
    std::string summary;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeWorkflowCreateInfo {
    std::string name;
    std::string description;
    RuntimeModelId model_id;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeTensorContract> input_contracts;
    std::vector<RuntimeTensorContract> output_contracts;
    RuntimeApprovalState approval_state = RuntimeApprovalState::Draft;
    RuntimeDeliveryState delivery_state = RuntimeDeliveryState::Working;
    std::string actor;
    std::string summary;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeTensorStageInfo {
    std::string name;
    TensorArtifactRole role = TensorArtifactRole::Input;
    RuntimeTensorId parent_tensor_id;
    RuntimeWorkflowId workflow_id;
    RuntimeExecutionObjectId execution_id;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    RuntimeApprovalState approval_state = RuntimeApprovalState::Draft;
    RuntimeDeliveryState delivery_state = RuntimeDeliveryState::Working;
    std::string actor;
    std::string summary;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeInputBinding {
    std::string name;
    RuntimeTensorId tensor_id;
    bool optional = false;
};

struct RuntimeWorkflowRunRequest {
    RuntimeWorkflowId workflow_id;
    std::string label;
    std::vector<RuntimeInputBinding> inputs;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    std::string actor;
    std::string summary;
    i32 priority = 0;
    bool publish_outputs = true;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeBatchSubmitInfo {
    std::string name;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeWorkflowRunRequest> requests;
    std::string actor;
    std::string summary;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeBatchHandoff {
    RuntimeBatchRecordId batch_id;
    SemanticVersion schema_version{1, 0, 0};
    RuntimeWorkspaceId source_workspace_id;
    ProjectId source_project_id;
    std::string name;
    i32 request_count = 0;
    i64 created_at_us = 0;
    std::string payload_checksum;
    std::string payload;

    bool is_valid() const;
};

struct RuntimeModelRevisionRecord {
    StableId revision_id = StableId::generate();
    RuntimeModelId model_id;
    ModelArtifact artifact;
    std::string display_name;
    node::VersionBoundary version;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::unordered_map<std::string, std::string> metadata;
    i64 recorded_at_us = 0;
    std::string actor;
    std::string summary;
};

struct RuntimeWorkflowRevisionRecord {
    StableId revision_id = StableId::generate();
    RuntimeWorkflowId workflow_id;
    RuntimeModelId model_id;
    StableId model_version_id;
    std::string name;
    std::string description;
    node::VersionBoundary version;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeTensorContract> input_contracts;
    std::vector<RuntimeTensorContract> output_contracts;
    std::unordered_map<std::string, std::string> metadata;
    i64 recorded_at_us = 0;
    std::string actor;
    std::string summary;
};

struct RuntimeTensorRevisionRecord {
    StableId revision_id = StableId::generate();
    RuntimeTensorId tensor_id;
    TensorArtifact artifact;
    RuntimeWorkflowId workflow_id;
    RuntimeExecutionObjectId execution_id;
    node::VersionBoundary version;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::unordered_map<std::string, std::string> metadata;
    i64 recorded_at_us = 0;
    std::string actor;
    std::string summary;
};

struct RuntimeModelObject {
    RuntimeModelId id;
    ModelArtifact artifact;
    std::string display_name;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeWorkflowId> workflow_ids;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeWorkflowObject {
    RuntimeWorkflowId id;
    RuntimeModelId model_id;
    std::string name;
    std::string description;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeTensorContract> input_contracts;
    std::vector<RuntimeTensorContract> output_contracts;
    std::unordered_map<std::string, RuntimeTensorId> output_heads;
    RuntimeExecutionObjectId last_execution_id;
    std::vector<RuntimeExecutionObjectId> execution_ids;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeTensorObject {
    RuntimeTensorId id;
    TensorArtifact artifact;
    RuntimeWorkflowId workflow_id;
    RuntimeExecutionObjectId execution_id;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeExecutionObject {
    RuntimeExecutionObjectId id;
    RuntimeWorkflowId workflow_id;
    StableId workflow_version_id;
    std::string workflow_name;
    std::string label;
    RuntimeModelId model_id;
    StableId model_version_id;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    RuntimeExecutionState state = RuntimeExecutionState::Draft;
    StatusCode status_code = StatusCode::Ok;
    std::string error_message;
    std::vector<RuntimeInputBinding> input_bindings;
    std::vector<RuntimeTensorId> input_tensor_ids;
    std::vector<RuntimeTensorId> output_tensor_ids;
    std::unordered_map<std::string, RuntimeTensorId> output_heads;
    bool publish_outputs = true;
    std::string actor;
    std::string summary;
    std::vector<RuntimeAuditId> audit_ids;
    RuntimeRecoveryCaseId recovery_id;
    RuntimeDiagnosticsSnapshot diagnostics;
    std::vector<RuntimeBridgeRef> bridges;
    std::unordered_map<std::string, std::string> metadata;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    f64 inference_time_ms = 0.0;
};

struct RuntimeBatchItem {
    RuntimeWorkflowId workflow_id;
    StableId workflow_version_id;
    std::string workflow_name;
    std::string label;
    RuntimeExecutionObjectId execution_id;
    StatusCode status_code = StatusCode::Ok;
    std::string error_message;
    std::vector<RuntimeInputBinding> inputs;
};

struct RuntimeBatchObject {
    RuntimeBatchRecordId id;
    RuntimeBatchId runtime_batch_id;
    std::string name;
    node::VersionBoundary version;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    RuntimeBackgroundTaskState submission_state = RuntimeBackgroundTaskState::Queued;
    RuntimeBatchState state = RuntimeBatchState::Queued;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    i32 total_requests = 0;
    i32 completed_requests = 0;
    i32 failed_requests = 0;
    f32 progress = 0.0f;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeBatchItem> items;
    std::vector<std::string> errors;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeRecoveryCase {
    RuntimeRecoveryCaseId id;
    RuntimeExecutionObjectId execution_id;
    RuntimeWorkflowId workflow_id;
    RuntimeRecoveryState state = RuntimeRecoveryState::Pending;
    std::string reason;
    std::vector<RuntimeRecoveryAction> actions;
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

struct RuntimeWorkspaceAuditRecord {
    RuntimeWorkspaceAuditId id;
    RuntimeWorkspaceObjectHandle subject;
    RuntimeSeverity severity = RuntimeSeverity::Info;
    std::string category;
    std::string action;
    std::string message;
    i64 timestamp_us = 0;
    std::unordered_map<std::string, std::string> attributes;
};

struct RuntimeBackgroundTaskRecord {
    RuntimeBackgroundTaskId id;
    RuntimeBackgroundTaskKind kind = RuntimeBackgroundTaskKind::WorkflowSubmission;
    RuntimeBackgroundTaskState state = RuntimeBackgroundTaskState::Queued;
    RuntimeWorkspaceObjectHandle subject;
    RuntimeExecutionObjectId execution_id;
    RuntimeBatchRecordId batch_id;
    RuntimeBatchId runtime_batch_id;
    std::string name;
    std::string actor;
    std::string summary;
    std::string last_error;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimePendingExecutionObject {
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

struct RuntimeWorkspaceDiagnostics {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    RuntimeDiagnosticsSnapshot runtime_snapshot;
    i64 registered_models = 0;
    i64 registered_workflows = 0;
    i64 published_tensors = 0;
    i64 recorded_executions = 0;
    i64 tracked_batches = 0;
    i64 tracked_recoveries = 0;
    i32 background_pending = 0;
    i32 background_completed = 0;
    i32 background_failed = 0;
    std::vector<diag::HealthCheck> checks;
};

struct RuntimeGovernanceFinding {
    RuntimeSeverity severity = RuntimeSeverity::Info;
    RuntimeWorkspaceObjectHandle subject;
    std::string category;
    std::string code;
    std::string message;
    std::unordered_map<std::string, std::string> attributes;
};

struct RuntimeGovernanceReport {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    SemanticVersion schema_version{1, 0, 0};
    RuntimeGovernanceReadiness readiness = RuntimeGovernanceReadiness::Ready;
    i64 generated_at_us = 0;
    i64 formal_models = 0;
    i64 formal_workflows = 0;
    i64 published_tensors = 0;
    i64 recorded_executions = 0;
    i64 tracked_batches = 0;
    i64 tracked_recoveries = 0;
    i64 tracked_background_tasks = 0;
    i64 model_revision_records = 0;
    i64 workflow_revision_records = 0;
    i64 tensor_revision_records = 0;
    i64 bridge_bindings = 0;
    i64 lineage_edges = 0;
    i64 pending_recoveries = 0;
    i64 failed_executions = 0;
    i64 unaudited_executions = 0;
    i64 pending_background_tasks = 0;
    i64 failed_background_tasks = 0;
    std::vector<RuntimeGovernanceFinding> findings;

    bool ready() const { return readiness == RuntimeGovernanceReadiness::Ready; }
};

struct RuntimeWorkspaceArchivePaths {
    std::string workspace_manifest_path;
    std::string runtime_manifest_path;
    std::string tensor_store_path;
};

struct RuntimeBridgeBindingView {
    RuntimeBridgeRef bridge;
    RuntimeWorkspaceObjectHandle subject;
};

class RuntimeWorkspace {
public:
    using PendingExecutionContext = RuntimePendingExecutionObject;

    explicit RuntimeWorkspace(RuntimePolicy policy = {},
                              RuntimeGovernanceRules governance = {});
    ~RuntimeWorkspace();

    const RuntimeWorkspaceId& workspace_id() const { return workspace_id_; }
    const ProjectId& project_id() const { return project_id_; }
    const std::string& project_name() const { return project_name_; }
    const RuntimeGovernanceRules& governance() const { return governance_; }

    ModelRuntime& runtime() { return runtime_; }
    const ModelRuntime& runtime() const { return runtime_; }

    automation::TaskQueue& background_queue() { return background_queue_; }
    const automation::TaskQueue& background_queue() const { return background_queue_; }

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
    Result<void> update_model_lifecycle(RuntimeModelId id, const RuntimeLifecycleUpdate& update);
    Result<RuntimeWorkflowId> create_workflow(const RuntimeWorkflowCreateInfo& info);
    Result<void> revise_workflow(RuntimeWorkflowId id, const RuntimeWorkflowCreateInfo& info);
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
    Result<void> resume_background_tasks(std::string actor = {}, std::string summary = {});
    Result<void> process_background_queue(CancelTokenPtr cancel = nullptr);

    RuntimeWorkspaceDiagnostics diagnostics() const;
    RuntimeGovernanceReport governance_report() const;
    Result<void> validate() const;
    Result<void> save_archive(const RuntimeWorkspaceArchivePaths& paths) const;
    Result<void> load_archive(const RuntimeWorkspaceArchivePaths& paths);
    Result<void> export_workspace_audit_log(std::string_view path) const;

    std::optional<RuntimeModelObject> find_model(RuntimeModelId id) const;
    std::optional<RuntimeModelObject> find_model(std::string_view runtime_name) const;
    std::optional<RuntimeModelRevisionRecord> find_model_revision(
        RuntimeModelId id,
        const StableId& version_id) const;
    std::optional<RuntimeWorkflowObject> find_workflow(RuntimeWorkflowId id) const;
    std::optional<RuntimeWorkflowObject> find_workflow(std::string_view name) const;
    std::optional<RuntimeWorkflowRevisionRecord> find_workflow_revision(
        RuntimeWorkflowId id,
        const StableId& version_id) const;
    std::optional<RuntimeTensorObject> find_tensor(RuntimeTensorId id) const;
    std::optional<RuntimeTensorRevisionRecord> find_tensor_revision(
        RuntimeTensorId id,
        const StableId& version_id) const;
    std::optional<RuntimeTensorRevisionRecord> find_tensor_revision(
        const StableId& revision_id) const;
    std::optional<RuntimeExecutionObject> find_execution(RuntimeExecutionObjectId id) const;
    std::optional<RuntimeBatchObject> find_batch(RuntimeBatchRecordId id) const;
    std::optional<RuntimeRecoveryCase> find_recovery(RuntimeRecoveryCaseId id) const;
    std::optional<RuntimeBackgroundTaskRecord> find_background_task(RuntimeBackgroundTaskId id) const;
    std::optional<PendingExecutionContext> find_pending_execution(
        RuntimeExecutionObjectId id) const;

    std::vector<RuntimeModelObject> model_objects() const;
    std::vector<RuntimeModelRevisionRecord> model_revisions(RuntimeModelId id) const;
    std::vector<RuntimeWorkflowObject> workflow_objects() const;
    std::vector<RuntimeWorkflowRevisionRecord> workflow_revisions(RuntimeWorkflowId id) const;
    std::vector<RuntimeTensorObject> tensor_objects() const;
    std::vector<RuntimeTensorRevisionRecord> tensor_revisions(RuntimeTensorId id) const;
    std::vector<RuntimeExecutionObject> execution_objects() const;
    std::vector<RuntimeBatchObject> batch_objects() const;
    std::vector<RuntimeRecoveryCase> recovery_cases() const;
    std::vector<RuntimeBackgroundTaskRecord> background_tasks() const;
    std::vector<PendingExecutionContext> pending_executions() const;
    std::vector<RuntimeWorkspaceAuditRecord> audit_log() const;
    RuntimeLineageSnapshot lineage_snapshot() const;
    std::vector<RuntimeLineageEdge> lineage_for_subject(
        RuntimeWorkspaceObjectHandle subject) const;
    std::vector<RuntimeBridgeBindingView> bridge_bindings() const;
    std::vector<RuntimeWorkspaceObjectHandle> find_bridge_subjects(const StableId& object_id) const;
    std::vector<RuntimeWorkspaceObjectHandle> find_bridge_subjects(std::string_view external_key) const;

    Signal<RuntimeWorkspaceAuditRecord> audit_emitted;
    Signal<RuntimeExecutionObject> execution_recorded;
    Signal<RuntimeBatchObject> batch_recorded;
    Signal<RuntimeRecoveryCase> recovery_recorded;
    Signal<RuntimeBackgroundTaskRecord> background_task_recorded;

    struct PreparedExecution {
        RuntimeExecutionPlan plan;
        PendingExecutionContext context;
    };

    struct PreparedBatchSubmission {
        RuntimeBatchObject batch;
        std::vector<PreparedExecution> requests;
        std::string actor;
        std::string summary;
    };

    static inline constexpr std::string_view kPreparedExecutionMetadataKey =
        "resume.prepared_execution";
    static inline constexpr std::string_view kPreparedBatchMetadataKey =
        "resume.prepared_batch";

private:
    void connect_runtime_signals();
    void disconnect_runtime_signals();
    void connect_background_queue_signals();
    void disconnect_background_queue_signals();

    Result<void> ensure_project_identity();
    node::ObjectLifecycleRoute normalize_route(node::ObjectLifecycleRoute route) const;
    Result<node::ObjectLifecycleRoute> validate_and_normalize_route(
        node::ObjectLifecycleRoute route,
        const node::ObjectLifecycleRoute* fallback = nullptr) const;
    Result<void> validate_lifecycle_state(const RuntimeLifecycleState& lifecycle) const;
    Result<void> validate_bridges(const std::vector<RuntimeBridgeRef>& bridges) const;
    Result<void> validate_workflow_contracts(const RuntimeWorkflowObject& workflow,
                                            const std::vector<RuntimeInputBinding>& inputs) const;
    Result<PreparedExecution> prepare_execution(const RuntimeWorkflowRunRequest& request);
    Result<PreparedBatchSubmission> prepare_batch_submission(const RuntimeBatchSubmitInfo& info);
    Result<RuntimeExecutionObjectId> run_prepared_execution(PreparedExecution prepared,
                                                            CancelTokenPtr cancel);
    Result<RuntimeExecutionObjectId> submit_prepared_execution(PreparedExecution prepared,
                                                               CancelTokenPtr cancel);
    Result<RuntimeBatchRecordId> submit_prepared_batch(PreparedBatchSubmission prepared,
                                                       CancelTokenPtr cancel);
    static Result<std::string> serialize_prepared_execution(const PreparedExecution& prepared);
    static Result<PreparedExecution> deserialize_prepared_execution(std::string_view payload);
    static Result<std::string> serialize_prepared_batch(const PreparedBatchSubmission& prepared);
    static Result<PreparedBatchSubmission> deserialize_prepared_batch(std::string_view payload);
    Result<void> restore_queued_background_tasks(std::string actor = {},
                                                 std::string summary = {},
                                                 bool restore_archived_runtime_submissions = false);

    RuntimeModelRevisionRecord make_model_revision_record(const RuntimeModelObject& object,
                                                          std::string actor,
                                                          std::string summary) const;
    RuntimeWorkflowRevisionRecord make_workflow_revision_record(const RuntimeWorkflowObject& object,
                                                                const RuntimeModelObject& model,
                                                                std::string actor,
                                                                std::string summary) const;
    RuntimeTensorRevisionRecord make_tensor_revision_record(const RuntimeTensorObject& object,
                                                            std::string actor,
                                                            std::string summary) const;
    RuntimeBackgroundTaskRecord make_background_task_record(RuntimeBackgroundTaskKind kind,
                                                            RuntimeWorkspaceObjectHandle subject,
                                                            std::string name,
                                                            std::string actor,
                                                            std::string summary,
                                                            std::unordered_map<std::string, std::string> metadata) const;
    void rebuild_bridge_bindings_locked();

    RuntimeWorkspaceAuditId emit_workspace_audit(RuntimeWorkspaceObjectHandle subject,
                                                 RuntimeSeverity severity,
                                                 std::string category,
                                                 std::string action,
                                                 std::string message,
                                                 std::unordered_map<std::string, std::string> attributes = {});

    Result<RuntimeTensorId> adopt_runtime_tensor(const TensorArtifact& artifact,
                                                 const RuntimeTensorStageInfo& info);

    void handle_background_task_started(const automation::AutoTaskPtr& task);
    void handle_background_task_completed(const automation::AutoTaskPtr& task);
    void handle_background_task_failed(const automation::AutoTaskPtr& task);
    void handle_runtime_audit(const RuntimeAuditEntry& entry);
    void handle_runtime_execution_finished(const RuntimeExecutionRecord& record);
    void handle_runtime_batch_updated(const RuntimeBatchJob& batch);

    RuntimeWorkspaceId workspace_id_;
    ProjectId project_id_;
    std::string project_name_;
    RuntimeGovernanceRules governance_;
    ModelRuntime runtime_;
    automation::TaskQueue background_queue_;

    mutable std::mutex mutex_;
    std::unordered_map<RuntimeModelId, RuntimeModelObject, TypedIdHash<ModelArtifactIdTag>> models_;
    std::unordered_map<RuntimeModelId, std::vector<RuntimeModelRevisionRecord>, TypedIdHash<ModelArtifactIdTag>> model_revisions_;
    std::unordered_map<std::string, RuntimeModelId> runtime_name_index_;
    std::unordered_map<RuntimeWorkflowId, RuntimeWorkflowObject, TypedIdHash<RuntimeWorkflowIdTag>> workflows_;
    std::unordered_map<RuntimeWorkflowId, std::vector<RuntimeWorkflowRevisionRecord>, TypedIdHash<RuntimeWorkflowIdTag>> workflow_revisions_;
    std::unordered_map<std::string, RuntimeWorkflowId> workflow_name_index_;
    std::unordered_map<RuntimeTensorId, RuntimeTensorObject, TypedIdHash<TensorArtifactIdTag>> tensors_;
    std::unordered_map<StableId, std::vector<RuntimeTensorRevisionRecord>, StableIdHash> tensor_revisions_;
    std::unordered_map<RuntimeExecutionObjectId, RuntimeExecutionObject, TypedIdHash<RuntimeExecutionIdTag>> executions_;
    std::unordered_map<RuntimeBatchRecordId, RuntimeBatchObject, TypedIdHash<RuntimeBatchRecordIdTag>> batches_;
    std::unordered_map<RuntimeBatchId, RuntimeBatchRecordId, TypedIdHash<RuntimeBatchIdTag>> runtime_batch_index_;
    std::unordered_map<RuntimeRecoveryCaseId, RuntimeRecoveryCase, TypedIdHash<RuntimeRecoveryIdTag>> recoveries_;
    std::unordered_map<RuntimeBackgroundTaskId, RuntimeBackgroundTaskRecord, TypedIdHash<RuntimeBackgroundTaskIdTag>> background_tasks_;
    std::vector<RuntimeWorkspaceAuditRecord> audits_;
    std::unordered_map<RuntimeExecutionObjectId, PendingExecutionContext, TypedIdHash<RuntimeExecutionIdTag>> pending_executions_;
    std::unordered_map<const automation::AutoTask*, RuntimeBackgroundTaskId> background_task_handles_;
    std::vector<RuntimeBridgeBindingView> bridge_bindings_;
    std::unordered_map<StableId, std::vector<RuntimeWorkspaceObjectHandle>, StableIdHash> bridge_object_index_;
    std::unordered_map<std::string, std::vector<RuntimeWorkspaceObjectHandle>> bridge_external_index_;

    ConnectionId runtime_audit_connection_ = 0;
    ConnectionId runtime_execution_connection_ = 0;
    ConnectionId runtime_batch_connection_ = 0;
    ConnectionId background_started_connection_ = 0;
    ConnectionId background_completed_connection_ = 0;
    ConnectionId background_failed_connection_ = 0;
};

} // namespace hola::ml
