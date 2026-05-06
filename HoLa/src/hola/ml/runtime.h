#pragma once

#include "hola/core/cancel_token.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/semantic_version.h"
#include "hola/core/signal.h"
#include "hola/core/status.h"
#include "hola/core/thread_pool.h"
#include "hola/core/typed_id.h"
#include "hola/diag/health.h"
#include "hola/ml/model.h"
#include "hola/ml/serialize.h"
#include "hola/ml/tensor.h"

#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola::ml {

struct TensorArtifactIdTag {};
struct ModelArtifactIdTag {};
struct RuntimeExecutionIdTag {};
struct RuntimeAuditIdTag {};
struct RuntimeRecoveryIdTag {};
struct RuntimeBatchIdTag {};

using TensorArtifactId = TypedId<TensorArtifactIdTag>;
using ModelArtifactId = TypedId<ModelArtifactIdTag>;
using RuntimeExecutionId = TypedId<RuntimeExecutionIdTag>;
using RuntimeAuditId = TypedId<RuntimeAuditIdTag>;
using RuntimeRecoveryId = TypedId<RuntimeRecoveryIdTag>;
using RuntimeBatchId = TypedId<RuntimeBatchIdTag>;

enum class TensorArtifactRole : i32 {
    Input = 0,
    Output = 1,
    Parameter = 2,
    Scratch = 3,
    Diagnostic = 4,
};

enum class RuntimeSeverity : i32 {
    Info = 0,
    Warning = 1,
    Error = 2,
};

enum class RuntimeExecutionState : i32 {
    Draft = 0,
    Queued = 1,
    Running = 2,
    Completed = 3,
    Failed = 4,
    Cancelled = 5,
};

enum class RuntimeBatchState : i32 {
    Queued = 0,
    Running = 1,
    Completed = 2,
    Failed = 3,
    Cancelled = 4,
};

enum class RuntimeRecoveryState : i32 {
    Pending = 0,
    Proposed = 1,
    Applied = 2,
    Discarded = 3,
};

struct TensorArtifactDescriptor {
    std::string name;
    std::vector<i32> shape;
    DataType dtype = DataType::Float32;
    i64 element_count = 0;
    i64 byte_size = 0;
    std::string layout = "contiguous";
    std::string checksum;
};

struct TensorArtifact {
    TensorArtifactId id;
    SemanticVersion schema_version{1, 0, 0};
    TensorArtifactId parent_id;
    TensorArtifactRole role = TensorArtifactRole::Input;
    TensorArtifactDescriptor descriptor;
    Tensor tensor;
    i64 created_at_us = 0;
    std::unordered_map<std::string, std::string> metadata;
};

struct ModelArtifact {
    ModelArtifactId id;
    SemanticVersion contract_version{1, 0, 0};
    std::string runtime_name;
    ModelInfo info;
    std::string checksum;
    i64 registered_at_us = 0;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeAuditEntry {
    RuntimeAuditId id;
    RuntimeExecutionId execution_id;
    RuntimeSeverity severity = RuntimeSeverity::Info;
    std::string category;
    std::string action;
    std::string message;
    i64 timestamp_us = 0;
    std::unordered_map<std::string, std::string> attributes;
};

struct RuntimeRecoveryAction {
    std::string action;
    std::string reason;
    std::unordered_map<std::string, std::string> attributes;
};

struct RuntimeRecoveryRecord {
    RuntimeRecoveryId id;
    RuntimeExecutionId execution_id;
    RuntimeRecoveryState state = RuntimeRecoveryState::Pending;
    std::string reason;
    i64 created_at_us = 0;
    i64 applied_at_us = 0;
    StatusCode last_status_code = StatusCode::Ok;
    std::string last_error;
    std::vector<RuntimeRecoveryAction> actions;
};

struct RuntimeTensorBinding {
    std::string name;
    TensorArtifactId tensor_id;
    TensorArtifactRole role = TensorArtifactRole::Input;
    TensorArtifactDescriptor descriptor;
    bool optional = false;
};

struct RuntimeExecutionPlan {
    RuntimeExecutionId id;
    ModelArtifactId model_id;
    SemanticVersion contract_version{1, 0, 0};
    std::string model_name;
    std::string workflow_name;
    RuntimeExecutionState state = RuntimeExecutionState::Draft;
    i32 priority = 0;
    i64 created_at_us = 0;
    std::vector<RuntimeTensorBinding> inputs;
    std::vector<RuntimeTensorBinding> expected_outputs;
    std::unordered_map<std::string, std::string> bridge_refs;
    std::unordered_map<std::string, std::string> metadata;
};

struct RuntimeExecutionRecord {
    RuntimeExecutionId id;
    ModelArtifactId model_id;
    RuntimeExecutionState state = RuntimeExecutionState::Draft;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    f64 inference_time_ms = 0.0;
    std::vector<RuntimeTensorBinding> inputs;
    std::vector<RuntimeTensorBinding> outputs;
    std::vector<RuntimeAuditId> audit_ids;
    RuntimeRecoveryId recovery_id;
    StatusCode status_code = StatusCode::Ok;
    std::string error_message;
};

struct RuntimeBatchJob {
    RuntimeBatchId id;
    std::string name;
    RuntimeBatchState state = RuntimeBatchState::Queued;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    i32 total_plans = 0;
    i32 completed_plans = 0;
    i32 failed_plans = 0;
    f32 progress = 0.0f;
    std::vector<RuntimeExecutionId> execution_ids;
    std::vector<std::string> errors;
};

struct RuntimeDiagnosticsSnapshot {
    i64 timestamp_us = 0;
    i64 memory_budget_bytes = 0;
    i64 memory_used_bytes = 0;
    i32 pending_requests = 0;
    i32 running_requests = 0;
    i32 completed_requests = 0;
    i64 total_requests = 0;
    i64 registered_models = 0;
    i64 live_models = 0;
    i64 cold_model_artifacts = 0;
    i64 tracked_tensors = 0;
    f64 average_inference_ms = 0.0;
    std::vector<diag::HealthCheck> checks;
};

struct RuntimePolicy {
    SemanticVersion schema_version{1, 0, 0};
    i32 max_concurrent = 2;
    i64 memory_budget_bytes = 2LL * 1024 * 1024 * 1024;
    bool enable_audit = true;
    bool enable_trace = true;
    bool auto_create_recovery = true;
    bool warmup_on_register = true;
};

class ModelRuntime {
public:
    explicit ModelRuntime(RuntimePolicy policy = {});

    const RuntimePolicy& policy() const { return policy_; }

    Result<ModelArtifactId> register_model(ModelArtifact artifact,
                                           ModelPtr model,
                                           const TensorStore* weights = nullptr);
    Result<ModelArtifactId> register_model(std::string runtime_name,
                                           ModelPtr model,
                                           const TensorStore* weights = nullptr);

    Result<TensorArtifactId> stage_tensor(std::string name,
                                          const Tensor& tensor,
                                          TensorArtifactRole role = TensorArtifactRole::Input,
                                          TensorArtifactId parent_id = {});

    Result<RuntimeExecutionPlan> create_plan(std::string_view runtime_name,
                                             const std::unordered_map<std::string, Tensor>& inputs,
                                             std::string workflow_name = {},
                                             i32 priority = 0);
    Result<RuntimeExecutionPlan> create_plan(ModelArtifactId model_id,
                                             const std::unordered_map<std::string, Tensor>& inputs,
                                             std::string workflow_name = {},
                                             i32 priority = 0);

    std::future<RuntimeExecutionRecord> submit(RuntimeExecutionPlan plan,
                                               CancelTokenPtr cancel = nullptr);
    Result<RuntimeExecutionRecord> run(RuntimeExecutionPlan plan,
                                       CancelTokenPtr cancel = nullptr);

    Result<RuntimeBatchId> enqueue_batch(std::string name,
                                         std::vector<RuntimeExecutionPlan> plans,
                                         CancelTokenPtr cancel = nullptr);
    Result<void> wait_batch(RuntimeBatchId id);

    RuntimeDiagnosticsSnapshot diagnostics() const;

    std::vector<ModelArtifact> model_artifacts() const;
    std::vector<TensorArtifact> tensor_artifacts() const;
    std::vector<RuntimeExecutionRecord> execution_records() const;
    std::vector<RuntimeBatchJob> batch_jobs() const;
    std::vector<RuntimeAuditEntry> audit_log() const;
    std::vector<RuntimeRecoveryRecord> recovery_log() const;

    const ModelArtifact* find_model(ModelArtifactId id) const;
    const ModelArtifact* find_model(std::string_view runtime_name) const;
    bool has_live_model(ModelArtifactId id) const;
    bool has_live_model(std::string_view runtime_name) const;
    const TensorArtifact* find_tensor(TensorArtifactId id) const;
    const RuntimeExecutionRecord* find_execution(RuntimeExecutionId id) const;
    const RuntimeBatchJob* find_batch(RuntimeBatchId id) const;
    const RuntimeRecoveryRecord* find_recovery(RuntimeRecoveryId id) const;

    Result<void> save_workspace(std::string_view manifest_path,
                                std::string_view tensor_path) const;
    Result<void> load_workspace(std::string_view manifest_path,
                                std::string_view tensor_path);
    Result<void> export_audit_log(std::string_view path) const;

    void clear();

    Signal<RuntimeAuditEntry> audit_emitted;
    Signal<RuntimeExecutionRecord> execution_finished;
    Signal<RuntimeBatchJob> batch_updated;

private:
    struct RegisteredModel {
        ModelArtifact artifact;
        ModelPtr model;
        TensorStore weights;
    };

    RuntimeAuditId emit_audit(RuntimeExecutionId execution_id,
                              RuntimeSeverity severity,
                              std::string category,
                              std::string action,
                              std::string message,
                              std::unordered_map<std::string, std::string> attributes = {});

    RuntimeRecoveryRecord build_recovery(RuntimeExecutionId execution_id,
                                         StatusCode status_code,
                                         std::string error_message) const;

    Result<RuntimeExecutionPlan> create_plan_locked(const ModelArtifact& model_artifact,
                                                    const std::unordered_map<std::string, Tensor>& inputs,
                                                    std::string workflow_name,
                                                    i32 priority);

    Result<RuntimeExecutionRecord> execute_plan(RuntimeExecutionPlan plan,
                                                CancelTokenPtr cancel);

    RuntimeDiagnosticsSnapshot diagnostics_locked() const;

    RuntimePolicy policy_;
    std::unique_ptr<ThreadPool> pool_;

    mutable std::mutex mutex_;
    std::unordered_map<ModelArtifactId, RegisteredModel> models_;
    std::unordered_map<std::string, ModelArtifactId> model_names_;
    std::unordered_map<TensorArtifactId, TensorArtifact> tensors_;
    std::unordered_map<RuntimeExecutionId, RuntimeExecutionRecord> executions_;
    std::unordered_map<RuntimeBatchId, RuntimeBatchJob> batches_;
    std::unordered_map<RuntimeBatchId, std::shared_future<void>> batch_futures_;
    std::vector<RuntimeAuditEntry> audits_;
    std::unordered_map<RuntimeRecoveryId, RuntimeRecoveryRecord> recoveries_;

    std::atomic<i64> memory_used_bytes_{0};
    std::atomic<i64> pending_requests_{0};
    std::atomic<i64> running_requests_{0};
    std::atomic<i64> completed_requests_{0};
    std::atomic<i64> total_requests_{0};
    std::atomic<i64> total_latency_us_{0};
};

} // namespace hola::ml
