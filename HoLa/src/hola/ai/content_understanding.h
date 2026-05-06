#pragma once

#include "hola/ai/content_detect.h"
#include "hola/ai/runtime.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::ai {

struct ContentAnalysisOptions {
    std::string label;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    std::string actor;
    std::string summary;
    std::unordered_map<std::string, std::string> metadata;
    f32 face_confidence = 0.45f;
    f32 object_confidence = 0.35f;
    i32 dominant_color_count = 5;
};

struct ContentAnalysisBatchItem {
    std::shared_ptr<img::Image> image;
    ContentAnalysisOptions options;
};

struct ContentAnalysisBatchRequest {
    std::string name;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    std::string actor;
    std::string summary;
    std::unordered_map<std::string, std::string> metadata;
    std::vector<ContentAnalysisBatchItem> items;
};

struct ContentAnalysisPipelineIds {
    RuntimeModelId model_id;
    RuntimeWorkflowId workflow_id;
};

struct ContentAnalysisPipelineObjectRuntimeRef {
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
    std::string runtime_name;
    std::string display_name;
    ml::ModelInfo model_info;
    std::string name;
    std::string description;
    std::vector<RuntimeTensorContract> input_contracts;
    std::vector<RuntimeTensorContract> output_contracts;
    std::vector<RuntimeWorkflowId> workflow_ids;
    std::unordered_map<std::string, RuntimeTensorId> output_heads;
    RuntimeExecutionObjectId last_execution_id;
    std::vector<RuntimeExecutionObjectId> execution_ids;
};

struct ContentAnalysisPipelineRuntimeRefs {
    RuntimeModelId model_id;
    RuntimeWorkflowId workflow_id;
    StableId model_version_id;
    StableId workflow_version_id;
    ContentAnalysisPipelineObjectRuntimeRef model;
    ContentAnalysisPipelineObjectRuntimeRef workflow;
    ContentAnalysisPipelineObjectRuntimeRef model_revision;
    ContentAnalysisPipelineObjectRuntimeRef workflow_revision;
};

struct ContentAnalysisTensorRuntimeRef {
    RuntimeTensorId tensor_id;
    RuntimeWorkflowId workflow_id;
    RuntimeExecutionObjectId execution_id;
    TensorArtifactRole role = TensorArtifactRole::Input;
    TensorArtifactDescriptor descriptor;
    StableId version_id;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    node::ObjectLifecycleRoute route;
    RuntimeLifecycleState lifecycle;
    std::vector<RuntimeBridgeRef> bridges;
    std::unordered_map<std::string, std::string> metadata;
};

struct ContentAnalysisRuntimeRefs {
    ContentAnalysisPipelineRuntimeRefs pipeline;
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    std::vector<RuntimeInputBinding> input_bindings;
    std::vector<RuntimeTensorId> input_tensor_ids;
    std::vector<ContentAnalysisTensorRuntimeRef> inputs;
    RuntimeTensorId image_tensor_id;
    RuntimeTensorId options_tensor_id;
    ContentAnalysisTensorRuntimeRef image_input;
    ContentAnalysisTensorRuntimeRef options_input;
    RuntimeExecutionRuntimeRef execution;
    RuntimeExecutionObjectId execution_id;
    StableId execution_version_id;
    node::VersionBoundary execution_version;
    std::vector<node::VersionBoundary> execution_archived_versions;
    bool publish_outputs = true;
    std::string workflow_name;
    std::string label;
    std::string actor;
    std::string summary;
    RuntimeLifecycleState lifecycle;
    RuntimeExecutionState execution_state = RuntimeExecutionState::Draft;
    StatusCode execution_status_code = StatusCode::Ok;
    std::string error_message;
    RuntimeDiagnosticsSnapshot diagnostics;
    RuntimeRecoveryCaseId recovery_id;
    std::vector<RuntimeAuditId> audit_ids;
    std::optional<RuntimeBatchRuntimeRef> batch;
    std::optional<RuntimeRecoveryRuntimeRef> recovery;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
    std::unordered_map<std::string, std::string> metadata;
    i64 created_at_us = 0;
    i64 started_at_us = 0;
    i64 finished_at_us = 0;
    f64 inference_time_ms = 0.0;
    RuntimeExecutionObjectId workflow_last_execution_id;
    bool is_workflow_last_execution = false;
    node::ObjectLifecycleRoute route;
    std::vector<RuntimeBridgeRef> bridges;
    std::vector<RuntimeTensorId> output_tensor_ids;
    std::vector<ContentAnalysisTensorRuntimeRef> outputs;
    std::unordered_map<std::string, RuntimeTensorId> output_tensors;
    std::unordered_map<std::string, ContentAnalysisTensorRuntimeRef> output_runtime_refs;
    std::unordered_map<std::string, RuntimeTensorId> output_heads;
    std::unordered_map<std::string, ContentAnalysisTensorRuntimeRef> output_head_runtime_refs;
};

struct ContentAnalysisRecord {
    ContentTags tags;
    f32 quality_score = 0.0f;
    std::vector<FaceDetection> faces;
    std::vector<ObjectDetection> objects;
    std::vector<DominantColor> dominant_colors;
    std::vector<TextRegion> text_regions;
    ContentAnalysisRuntimeRefs runtime;
};

struct ContentAnalysisBatchItemRecord {
    RuntimeBatchItemRuntimeRef runtime;
    StatusCode analysis_status_code = StatusCode::Ok;
    std::string analysis_error_message;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
    std::optional<ContentAnalysisRecord> analysis;
};

struct ContentAnalysisBatchRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeBatchRuntimeRef batch;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
    std::vector<ContentAnalysisBatchItemRecord> items;
};

struct ContentAnalysisPendingExecutionRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimePendingExecutionRuntimeRef pending;
    StatusCode batch_status_code = StatusCode::Ok;
    std::string batch_error_message;
    std::optional<ContentAnalysisBatchRecord> batch;
    std::vector<RuntimeBackgroundTaskRuntimeRef> background_tasks;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
};

struct ContentAnalysisBackgroundTaskRecord {
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    std::string project_name;
    RuntimeGovernanceRules governance;
    RuntimeWorkspaceDiagnostics workspace_diagnostics;
    RuntimeBackgroundTaskRuntimeRef task;
    std::vector<ContentAnalysisPendingExecutionRecord> pending_requests;
    std::vector<RuntimeWorkspaceAuditRecord> audits;
    std::vector<RuntimeLineageEdge> lineage_edges;
    StatusCode analysis_status_code = StatusCode::Ok;
    std::string analysis_error_message;
    std::optional<ContentAnalysisRecord> analysis;
    StatusCode batch_status_code = StatusCode::Ok;
    std::string batch_error_message;
    std::optional<ContentAnalysisBatchRecord> batch;
};

ModelPtr create_heuristic_content_understanding_model();

class ContentUnderstandingSystem {
public:
    explicit ContentUnderstandingSystem(ContentRuntimeSystem& runtime);

    static std::string_view default_runtime_name();
    static std::string_view default_workflow_name();

    Result<ContentAnalysisPipelineIds> ensure_pipeline(
        const node::ObjectLifecycleRoute& route = {},
        const std::vector<RuntimeBridgeRef>& bridges = {},
        const std::unordered_map<std::string, std::string>& metadata = {});
    Result<ContentAnalysisPipelineIds> resume_from_archive(
        const node::ObjectLifecycleRoute& route = {},
        const std::vector<RuntimeBridgeRef>& bridges = {},
        const std::unordered_map<std::string, std::string>& metadata = {},
        std::string actor = {},
        std::string summary = {});
    Result<void> save_archive(const RuntimeWorkspaceArchivePaths& paths) const;
    Result<void> load_archive(const RuntimeWorkspaceArchivePaths& paths);

    Result<ContentAnalysisRecord> analyze_image(const img::Image& image,
                                                const ContentAnalysisOptions& options = {},
                                                CancelTokenPtr cancel = nullptr);
    Result<RuntimeBackgroundTaskId> enqueue_background_analysis(
        const img::Image& image,
        const ContentAnalysisOptions& options = {});
    Result<void> resume_background_tasks(std::string actor = {},
                                         std::string summary = {});
    Result<RuntimeBackgroundTaskRuntimeRef> describe_background_task(
        RuntimeBackgroundTaskId id) const;
    Result<ContentAnalysisBackgroundTaskRecord> decode_background_task(
        RuntimeBackgroundTaskId id) const;
    Result<void> process_background_queue(CancelTokenPtr cancel = nullptr);
    Result<RuntimeBackgroundTaskId> enqueue_background_batch(
        const ContentAnalysisBatchRequest& request);
    Result<RuntimeBatchRecordId> submit_batch(const ContentAnalysisBatchRequest& request,
                                              CancelTokenPtr cancel = nullptr);
    Result<RuntimeBatchRuntimeRef> describe_batch(RuntimeBatchRecordId id) const;
    Result<RuntimeBatchHandoff> create_batch_handoff(const ContentAnalysisBatchRequest& request);
    Result<RuntimeBatchRecordId> submit_batch_handoff(const RuntimeBatchHandoff& handoff,
                                                      CancelTokenPtr cancel = nullptr);
    Result<void> wait_batch(RuntimeBatchRecordId id);
    Result<ContentAnalysisBatchRecord> decode_batch(RuntimeBatchRecordId id) const;
    Result<RuntimePendingExecutionRuntimeRef> describe_pending_execution(
        RuntimeExecutionObjectId execution_id) const;
    Result<ContentAnalysisPendingExecutionRecord> decode_pending_execution(
        RuntimeExecutionObjectId execution_id) const;

    Result<ContentAnalysisRecord> decode_execution(RuntimeExecutionObjectId execution_id) const;

    static Result<Tensor> encode_image_tensor(const img::Image& image);
    static Result<Tensor> encode_options_tensor(const ContentAnalysisOptions& options);

private:
    void sync_pipeline_ids_locked();
    Result<void> reattach_default_model_if_needed(std::string_view actor);
    Result<ContentAnalysisPendingExecutionRecord> decode_pending_execution_record(
        const RuntimePendingExecutionProductionRecord& runtime_record) const;
    Result<ContentAnalysisBatchRecord> decode_batch_record(
        const RuntimeBatchProductionRecord& batch) const;

    ContentRuntimeSystem& runtime_;
    mutable std::mutex mutex_;
    RuntimeModelId model_id_;
    RuntimeWorkflowId workflow_id_;
};

} // namespace hola::ai
