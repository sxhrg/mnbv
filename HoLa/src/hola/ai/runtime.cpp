#include "hola/ai/runtime.h"

#include <algorithm>
#include <exception>
#include <set>
#include <utility>

namespace hola::ai {

namespace {

constexpr std::string_view kBatchHandoffSchemaVersionMetadataKey =
    "handoff.schema_version";
constexpr std::string_view kBatchHandoffSourceWorkspaceMetadataKey =
    "handoff.source_workspace_id";
constexpr std::string_view kBatchHandoffSourceProjectMetadataKey =
    "handoff.source_project_id";
constexpr std::string_view kBatchHandoffCreatedAtMetadataKey =
    "handoff.created_at_us";
constexpr std::string_view kBatchHandoffChecksumMetadataKey =
    "handoff.payload_checksum";

std::optional<RuntimeBatchHandoffRuntimeRef> parse_batch_handoff_runtime_ref(
    RuntimeBatchRecordId batch_id,
    const std::unordered_map<std::string, std::string>& metadata);

template <typename ProductionRecord>
void populate_workspace_context(const RuntimeWorkspace& workspace,
                                ProductionRecord& record) {
    record.workspace_id = workspace.workspace_id();
    record.project_id = workspace.project_id();
    record.project_name = workspace.project_name();
    record.governance = workspace.governance();
    record.workspace_diagnostics = workspace.diagnostics();
}

RuntimeObjectLifecycleRef make_lifecycle_ref(const RuntimeModelObject& object) {
    RuntimeObjectLifecycleRef ref;
    ref.route = object.route;
    ref.bridges = object.bridges;
    ref.version_id = object.version.version_id;
    ref.version = object.version;
    ref.archived_versions = object.archived_versions;
    ref.lifecycle = object.lifecycle;
    ref.metadata = object.metadata;
    ref.recorded_at_us = object.lifecycle.updated_at_us;
    return ref;
}

RuntimeObjectLifecycleRef make_lifecycle_ref(const RuntimeWorkflowObject& object) {
    RuntimeObjectLifecycleRef ref;
    ref.route = object.route;
    ref.bridges = object.bridges;
    ref.version_id = object.version.version_id;
    ref.version = object.version;
    ref.archived_versions = object.archived_versions;
    ref.lifecycle = object.lifecycle;
    ref.metadata = object.metadata;
    ref.recorded_at_us = object.lifecycle.updated_at_us;
    return ref;
}

RuntimeObjectLifecycleRef make_lifecycle_ref(const RuntimeModelRevisionRecord& revision) {
    RuntimeObjectLifecycleRef ref;
    ref.route = revision.route;
    ref.bridges = revision.bridges;
    ref.revision_id = revision.revision_id;
    ref.version_id = revision.version.version_id;
    ref.version = revision.version;
    ref.lifecycle = revision.lifecycle;
    ref.metadata = revision.metadata;
    ref.recorded_at_us = revision.recorded_at_us;
    ref.actor = revision.actor;
    ref.summary = revision.summary;
    return ref;
}

RuntimeObjectLifecycleRef make_lifecycle_ref(const RuntimeWorkflowRevisionRecord& revision) {
    RuntimeObjectLifecycleRef ref;
    ref.route = revision.route;
    ref.bridges = revision.bridges;
    ref.revision_id = revision.revision_id;
    ref.version_id = revision.version.version_id;
    ref.version = revision.version;
    ref.lifecycle = revision.lifecycle;
    ref.metadata = revision.metadata;
    ref.recorded_at_us = revision.recorded_at_us;
    ref.actor = revision.actor;
    ref.summary = revision.summary;
    return ref;
}

RuntimeObjectLifecycleRef make_lifecycle_ref(const RuntimeTensorRevisionRecord& revision) {
    RuntimeObjectLifecycleRef ref;
    ref.route = revision.route;
    ref.bridges = revision.bridges;
    ref.revision_id = revision.revision_id;
    ref.version_id = revision.version.version_id;
    ref.version = revision.version;
    ref.lifecycle = revision.lifecycle;
    ref.metadata = revision.metadata;
    ref.recorded_at_us = revision.recorded_at_us;
    ref.actor = revision.actor;
    ref.summary = revision.summary;
    return ref;
}

RuntimeModelRuntimeRef make_runtime_ref(const RuntimeModelObject& object) {
    RuntimeModelRuntimeRef ref;
    static_cast<RuntimeObjectLifecycleRef&>(ref) = make_lifecycle_ref(object);
    ref.id = object.id;
    ref.runtime_name = object.artifact.runtime_name;
    ref.display_name = object.display_name;
    ref.info = object.artifact.info;
    ref.workflow_ids = object.workflow_ids;
    return ref;
}

RuntimeWorkflowRuntimeRef make_runtime_ref(const RuntimeWorkflowObject& object) {
    RuntimeWorkflowRuntimeRef ref;
    static_cast<RuntimeObjectLifecycleRef&>(ref) = make_lifecycle_ref(object);
    ref.id = object.id;
    ref.model_id = object.model_id;
    ref.name = object.name;
    ref.description = object.description;
    ref.input_contracts = object.input_contracts;
    ref.output_contracts = object.output_contracts;
    ref.output_heads = object.output_heads;
    ref.last_execution_id = object.last_execution_id;
    ref.execution_ids = object.execution_ids;
    return ref;
}

RuntimeRevisionRuntimeRef make_revision_ref(const RuntimeModelRevisionRecord& revision) {
    RuntimeRevisionRuntimeRef ref;
    static_cast<RuntimeObjectLifecycleRef&>(ref) = make_lifecycle_ref(revision);
    ref.subject = {RuntimeWorkspaceObjectKind::ModelRevision, revision.revision_id};
    ref.owner = {RuntimeWorkspaceObjectKind::Model, revision.model_id.raw()};
    return ref;
}

RuntimeRevisionRuntimeRef make_revision_ref(const RuntimeWorkflowRevisionRecord& revision) {
    RuntimeRevisionRuntimeRef ref;
    static_cast<RuntimeObjectLifecycleRef&>(ref) = make_lifecycle_ref(revision);
    ref.subject = {RuntimeWorkspaceObjectKind::WorkflowRevision, revision.revision_id};
    ref.owner = {RuntimeWorkspaceObjectKind::Workflow, revision.workflow_id.raw()};
    return ref;
}

RuntimeRevisionRuntimeRef make_revision_ref(const RuntimeTensorRevisionRecord& revision) {
    RuntimeRevisionRuntimeRef ref;
    static_cast<RuntimeObjectLifecycleRef&>(ref) = make_lifecycle_ref(revision);
    ref.subject = {RuntimeWorkspaceObjectKind::TensorRevision, revision.revision_id};
    ref.owner = {RuntimeWorkspaceObjectKind::Tensor, revision.tensor_id.raw()};
    return ref;
}

RuntimeTensorRuntimeRef make_runtime_ref(const RuntimeTensorObject& object) {
    RuntimeTensorRuntimeRef ref;
    ref.route = object.route;
    ref.bridges = object.bridges;
    ref.version_id = object.version.version_id;
    ref.version = object.version;
    ref.archived_versions = object.archived_versions;
    ref.lifecycle = object.lifecycle;
    ref.metadata = object.metadata;
    ref.recorded_at_us = object.lifecycle.updated_at_us;
    ref.id = object.id;
    ref.workflow_id = object.workflow_id;
    ref.execution_id = object.execution_id;
    ref.role = object.artifact.role;
    ref.descriptor = object.artifact.descriptor;
    return ref;
}

RuntimeExecutionRuntimeRef make_runtime_ref(const RuntimeExecutionObject& object) {
    RuntimeExecutionRuntimeRef ref;
    ref.route = object.route;
    ref.bridges = object.bridges;
    ref.version_id = object.version.version_id;
    ref.version = object.version;
    ref.archived_versions = object.archived_versions;
    ref.lifecycle = object.lifecycle;
    ref.metadata = object.metadata;
    ref.recorded_at_us = object.lifecycle.updated_at_us;
    ref.id = object.id;
    ref.workflow_id = object.workflow_id;
    ref.workflow_version_id = object.workflow_version_id;
    ref.workflow_name = object.workflow_name;
    ref.label = object.label;
    ref.model_id = object.model_id;
    ref.model_version_id = object.model_version_id;
    ref.state = object.state;
    ref.status_code = object.status_code;
    ref.error_message = object.error_message;
    ref.input_bindings = object.input_bindings;
    ref.input_tensor_ids = object.input_tensor_ids;
    ref.output_tensor_ids = object.output_tensor_ids;
    ref.output_heads = object.output_heads;
    ref.publish_outputs = object.publish_outputs;
    ref.actor = object.actor;
    ref.summary = object.summary;
    ref.audit_ids = object.audit_ids;
    ref.recovery_id = object.recovery_id;
    ref.diagnostics = object.diagnostics;
    ref.created_at_us = object.created_at_us;
    ref.started_at_us = object.started_at_us;
    ref.finished_at_us = object.finished_at_us;
    ref.inference_time_ms = object.inference_time_ms;
    return ref;
}

RuntimePendingExecutionRuntimeRef make_runtime_ref(
    RuntimeExecutionObjectId execution_id,
    const RuntimeWorkspace::PendingExecutionContext& context) {
    RuntimePendingExecutionRuntimeRef ref;
    ref.execution_id = execution_id;
    ref.workflow_id = context.workflow_id;
    ref.workflow_version_id = context.workflow_version_id;
    ref.workflow_name = context.workflow_name;
    ref.label = context.label;
    ref.model_id = context.model_id;
    ref.model_version_id = context.model_version_id;
    ref.route = context.route;
    ref.workflow_lifecycle = context.workflow_lifecycle;
    ref.bridges = context.bridges;
    ref.inputs = context.inputs;
    ref.metadata = context.metadata;
    ref.actor = context.actor;
    ref.summary = context.summary;
    ref.publish_outputs = context.publish_outputs;
    ref.batch_id = context.batch_id;
    ref.batch_item_index = context.batch_item_index;
    return ref;
}

RuntimeBatchItemRuntimeRef make_runtime_ref(const RuntimeWorkspace& workspace,
                                            const ml::RuntimeBatchItem& object) {
    RuntimeBatchItemRuntimeRef ref;
    ref.workflow_id = object.workflow_id;
    ref.workflow_version_id = object.workflow_version_id;
    ref.workflow_name = object.workflow_name;
    ref.label = object.label;
    ref.execution_id = object.execution_id;
    ref.status_code = object.status_code;
    ref.error_message = object.error_message;
    ref.inputs = object.inputs;
    if (!object.execution_id.is_nil()) {
        const auto pending = workspace.find_pending_execution(object.execution_id);
        if (pending.has_value()) {
            ref.pending = make_runtime_ref(object.execution_id, *pending);
        }
    }
    return ref;
}

RuntimeBatchRuntimeRef make_runtime_ref(const RuntimeWorkspace& workspace,
                                        const RuntimeBatchObject& object) {
    RuntimeBatchRuntimeRef ref;
    ref.route = object.route;
    ref.bridges = object.bridges;
    ref.version_id = object.version.version_id;
    ref.version = object.version;
    ref.lifecycle = object.lifecycle;
    ref.metadata = object.metadata;
    ref.recorded_at_us = object.lifecycle.updated_at_us;
    ref.id = object.id;
    ref.runtime_batch_id = object.runtime_batch_id;
    ref.name = object.name;
    ref.submission_state = object.submission_state;
    ref.state = object.state;
    ref.created_at_us = object.created_at_us;
    ref.started_at_us = object.started_at_us;
    ref.finished_at_us = object.finished_at_us;
    ref.total_requests = object.total_requests;
    ref.completed_requests = object.completed_requests;
    ref.failed_requests = object.failed_requests;
    ref.progress = object.progress;
    ref.handoff = parse_batch_handoff_runtime_ref(ref.id, object.metadata);
    ref.items.reserve(object.items.size());
    for (const auto& item : object.items) {
        ref.items.push_back(make_runtime_ref(workspace, item));
    }
    ref.errors = object.errors;
    return ref;
}

RuntimeRecoveryRuntimeRef make_runtime_ref(const RuntimeRecoveryCase& object) {
    RuntimeRecoveryRuntimeRef ref;
    ref.id = object.id;
    ref.execution_id = object.execution_id;
    ref.workflow_id = object.workflow_id;
    ref.state = object.state;
    ref.reason = object.reason;
    ref.actions = object.actions;
    ref.diagnostics = object.diagnostics;
    ref.applied_execution_id = object.applied_execution_id;
    ref.apply_attempts = object.apply_attempts;
    ref.apply_status_code = object.apply_status_code;
    ref.last_error = object.last_error;
    ref.created_at_us = object.created_at_us;
    ref.applied_at_us = object.applied_at_us;
    ref.bridges = object.bridges;
    ref.metadata = object.metadata;
    return ref;
}

template <typename Id>
Id parse_metadata_id(std::string_view key,
                     const std::unordered_map<std::string, std::string>& metadata) {
    const auto it = metadata.find(std::string(key));
    if (it == metadata.end()) {
        return {};
    }

    auto parsed = Id::parse(it->second);
    if (!parsed.ok()) {
        return {};
    }
    return parsed.value();
}

std::optional<i64> parse_metadata_i64(
    std::string_view key,
    const std::unordered_map<std::string, std::string>& metadata) {
    const auto it = metadata.find(std::string(key));
    if (it == metadata.end()) {
        return std::nullopt;
    }

    try {
        return std::stoll(it->second);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::optional<RuntimeBatchHandoffRuntimeRef> parse_batch_handoff_runtime_ref(
    RuntimeBatchRecordId batch_id,
    const std::unordered_map<std::string, std::string>& metadata) {
    const auto schema_it = metadata.find(std::string(kBatchHandoffSchemaVersionMetadataKey));
    if (schema_it == metadata.end()) {
        return std::nullopt;
    }

    const auto source_workspace_id =
        parse_metadata_id<RuntimeWorkspaceId>(kBatchHandoffSourceWorkspaceMetadataKey, metadata);
    const auto source_project_id =
        parse_metadata_id<ProjectId>(kBatchHandoffSourceProjectMetadataKey, metadata);
    const auto created_at_us =
        parse_metadata_i64(kBatchHandoffCreatedAtMetadataKey, metadata);
    const auto checksum_it = metadata.find(std::string(kBatchHandoffChecksumMetadataKey));
    auto schema_version = SemanticVersion::parse(schema_it->second, "ai.runtime");
    if (!schema_version.ok() ||
        source_workspace_id.is_nil() ||
        source_project_id.is_nil() ||
        !created_at_us.has_value() ||
        checksum_it == metadata.end() ||
        checksum_it->second.empty()) {
        return std::nullopt;
    }

    RuntimeBatchHandoffRuntimeRef ref;
    ref.batch_id = batch_id;
    ref.schema_version = schema_version.value();
    ref.source_workspace_id = source_workspace_id;
    ref.source_project_id = source_project_id;
    ref.created_at_us = *created_at_us;
    ref.payload_checksum = checksum_it->second;
    return ref;
}

void append_unique_audit(std::vector<RuntimeWorkspaceAuditRecord>& audits,
                         const RuntimeWorkspaceAuditRecord& audit) {
    const auto duplicate =
        std::find_if(audits.begin(),
                     audits.end(),
                     [&audit](const RuntimeWorkspaceAuditRecord& existing) {
                         return existing.id == audit.id;
                     });
    if (duplicate == audits.end()) {
        audits.push_back(audit);
    }
}

std::optional<RuntimeModelRevisionRecord> find_model_revision_by_revision_id(
    const RuntimeWorkspace& workspace,
    const StableId& revision_id) {
    if (revision_id.is_nil()) {
        return std::nullopt;
    }

    for (const auto& model : workspace.model_objects()) {
        const auto revisions = workspace.model_revisions(model.id);
        const auto it = std::find_if(
            revisions.begin(),
            revisions.end(),
            [&revision_id](const RuntimeModelRevisionRecord& revision) {
                return revision.revision_id == revision_id;
            });
        if (it != revisions.end()) {
            return *it;
        }
    }

    return std::nullopt;
}

std::optional<RuntimeWorkflowRevisionRecord> find_workflow_revision_by_revision_id(
    const RuntimeWorkspace& workspace,
    const StableId& revision_id) {
    if (revision_id.is_nil()) {
        return std::nullopt;
    }

    for (const auto& workflow : workspace.workflow_objects()) {
        const auto revisions = workspace.workflow_revisions(workflow.id);
        const auto it = std::find_if(
            revisions.begin(),
            revisions.end(),
            [&revision_id](const RuntimeWorkflowRevisionRecord& revision) {
                return revision.revision_id == revision_id;
            });
        if (it != revisions.end()) {
            return *it;
        }
    }

    return std::nullopt;
}

void append_subject_audits(const RuntimeWorkspace& workspace,
                           RuntimeWorkspaceObjectKind kind,
                           const StableId& id,
                           std::vector<RuntimeWorkspaceAuditRecord>& audits) {
    if (id.is_nil()) {
        return;
    }
    for (const auto& audit : workspace.audit_log()) {
        if (audit.subject.kind == kind && audit.subject.id == id) {
            append_unique_audit(audits, audit);
        }
    }
}

void append_attribute_audits(const RuntimeWorkspace& workspace,
                             std::string_view key,
                             std::string_view value,
                             std::vector<RuntimeWorkspaceAuditRecord>& audits) {
    if (value.empty()) {
        return;
    }

    for (const auto& audit : workspace.audit_log()) {
        const auto it = audit.attributes.find(std::string(key));
        if (it != audit.attributes.end() && it->second == value) {
            append_unique_audit(audits, audit);
        }
    }
}

void append_execution_audits(const RuntimeWorkspace& workspace,
                             const RuntimeExecutionRuntimeRef& execution,
                             const std::optional<RuntimeRecoveryRuntimeRef>& recovery,
                             const std::optional<RuntimeBatchRuntimeRef>& batch,
                             std::vector<RuntimeWorkspaceAuditRecord>& audits) {
    const auto matches_audit_id = [&](const RuntimeWorkspaceAuditRecord& audit) {
        return std::any_of(execution.audit_ids.begin(),
                           execution.audit_ids.end(),
                           [&audit](const RuntimeAuditId& audit_id) {
                               return audit.id.raw() == audit_id.raw();
                           });
    };
    const auto matches_subject = [&](const RuntimeWorkspaceAuditRecord& audit) {
        if (audit.subject.kind == RuntimeWorkspaceObjectKind::Execution &&
            audit.subject.id == execution.id.raw()) {
            return true;
        }
        if (recovery.has_value() &&
            audit.subject.kind == RuntimeWorkspaceObjectKind::Recovery &&
            audit.subject.id == recovery->id.raw()) {
            return true;
        }
        if (batch.has_value() &&
            audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
            audit.subject.id == batch->id.raw()) {
            return true;
        }
        return false;
    };

    for (const auto& audit : workspace.audit_log()) {
        if (matches_audit_id(audit) || matches_subject(audit)) {
            const auto duplicate =
                std::find_if(audits.begin(),
                             audits.end(),
                             [&audit](const RuntimeWorkspaceAuditRecord& existing) {
                                 return existing.id == audit.id;
                             });
            if (duplicate == audits.end()) {
                audits.push_back(audit);
            }
        }
    }
}

std::optional<RuntimeBatchRuntimeRef> find_batch_for_execution(
    const RuntimeWorkspace& workspace,
    RuntimeExecutionObjectId execution_id) {
    for (const auto& batch : workspace.batch_objects()) {
        const auto it =
            std::find_if(batch.items.begin(),
                         batch.items.end(),
                         [execution_id](const ml::RuntimeBatchItem& candidate) {
                             return candidate.execution_id == execution_id;
                         });
        if (it != batch.items.end()) {
            return make_runtime_ref(workspace, batch);
        }
    }
    return std::nullopt;
}

std::vector<RuntimeWorkspaceAuditRecord> collect_background_task_audits(
    const RuntimeWorkspace& workspace,
    RuntimeBackgroundTaskId id) {
    std::vector<RuntimeWorkspaceAuditRecord> audits;
    const std::string id_text = id.to_string();
    for (const auto& audit : workspace.audit_log()) {
        const auto it = audit.attributes.find("background_task_id");
        if (it != audit.attributes.end() && it->second == id_text) {
            audits.push_back(audit);
        }
    }
    return audits;
}

std::vector<RuntimeWorkspaceAuditRecord> collect_pending_execution_audits(
    const RuntimeWorkspace& workspace,
    RuntimeExecutionObjectId execution_id,
    RuntimeBatchRecordId batch_id,
    const std::vector<RuntimeBackgroundTaskRuntimeRef>& background_tasks) {
    std::vector<RuntimeWorkspaceAuditRecord> audits;
    const std::string execution_id_text = execution_id.to_string();
    const std::string batch_id_text = batch_id.to_string();
    const auto matches_background_task = [&](const RuntimeWorkspaceAuditRecord& audit) {
        return std::any_of(background_tasks.begin(),
                           background_tasks.end(),
                           [&audit](const RuntimeBackgroundTaskRuntimeRef& task) {
                               return audit.attributes.contains("background_task_id") &&
                                       audit.attributes.at("background_task_id") ==
                                           task.id.to_string();
                           });
    };

    for (const auto& audit : workspace.audit_log()) {
        if (matches_background_task(audit)) {
            audits.push_back(audit);
            continue;
        }
        if (audit.attributes.contains("execution_id") &&
            audit.attributes.at("execution_id") == execution_id_text) {
            audits.push_back(audit);
            continue;
        }
        if (!batch_id.is_nil() &&
            ((audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
              audit.subject.id == batch_id.raw()) ||
             (audit.attributes.contains("batch_id") &&
              audit.attributes.at("batch_id") == batch_id_text))) {
            audits.push_back(audit);
        }
    }

    return audits;
}

bool same_object_handle(const RuntimeWorkspaceObjectHandle& lhs,
                        const RuntimeWorkspaceObjectHandle& rhs) {
    return lhs.kind == rhs.kind && lhs.id == rhs.id;
}

void append_unique_lineage_edge(std::vector<RuntimeLineageEdge>& edges,
                                const RuntimeLineageEdge& edge) {
    const auto duplicate =
        std::find_if(edges.begin(),
                     edges.end(),
                     [&edge](const RuntimeLineageEdge& existing) {
                         return existing.kind == edge.kind &&
                                same_object_handle(existing.from, edge.from) &&
                                same_object_handle(existing.to, edge.to) &&
                                existing.label == edge.label;
                     });
    if (duplicate == edges.end()) {
        edges.push_back(edge);
    }
}

std::vector<RuntimeLineageEdge> collect_background_task_lineage_edges(
    const RuntimeWorkspace& workspace,
    const RuntimeBackgroundTaskRecord& object) {
    const RuntimeWorkspaceObjectHandle task_handle{
        RuntimeWorkspaceObjectKind::BackgroundTask,
        object.id.raw(),
    };
    const RuntimeWorkspaceObjectHandle execution_handle{
        RuntimeWorkspaceObjectKind::Execution,
        object.execution_id.raw(),
    };
    const RuntimeWorkspaceObjectHandle batch_handle{
        RuntimeWorkspaceObjectKind::Batch,
        object.batch_id.raw(),
    };

    std::vector<RuntimeLineageEdge> edges;
    const auto snapshot = workspace.lineage_snapshot();
    for (const auto& edge : snapshot.edges) {
        const bool task_edge =
            same_object_handle(edge.from, task_handle) ||
            same_object_handle(edge.to, task_handle);
        const bool workflow_execution_edge =
            object.kind == RuntimeBackgroundTaskKind::WorkflowSubmission &&
            !object.execution_id.is_nil() &&
            edge.kind == RuntimeLineageEdgeKind::WorkflowRunsExecution &&
            same_object_handle(edge.to, execution_handle);
        const bool batch_execution_edge =
            object.kind == RuntimeBackgroundTaskKind::BatchSubmission &&
            !object.batch_id.is_nil() &&
            edge.kind == RuntimeLineageEdgeKind::BatchContainsExecution &&
            same_object_handle(edge.from, batch_handle);
        if (task_edge || workflow_execution_edge || batch_execution_edge) {
            append_unique_lineage_edge(edges, edge);
        }
    }
    return edges;
}

RuntimeBackgroundTaskRuntimeRef make_runtime_ref(const RuntimeWorkspace& workspace,
                                                 const RuntimeBackgroundTaskRecord& object) {
    RuntimeBackgroundTaskRuntimeRef ref;
    ref.id = object.id;
    ref.kind = object.kind;
    ref.state = object.state;
    ref.subject = object.subject;
    ref.execution_id = object.execution_id;
    ref.batch_id = object.batch_id;
    ref.runtime_batch_id = object.runtime_batch_id;
    if (ref.runtime_batch_id.is_nil() && !ref.batch_id.is_nil()) {
        if (const auto batch = workspace.find_batch(ref.batch_id); batch.has_value()) {
            ref.runtime_batch_id = batch->runtime_batch_id;
        }
    }
    ref.name = object.name;
    ref.actor = object.actor;
    ref.summary = object.summary;
    ref.last_error = object.last_error;
    ref.created_at_us = object.created_at_us;
    ref.started_at_us = object.started_at_us;
    ref.finished_at_us = object.finished_at_us;
    ref.metadata = object.metadata;
    ref.lineage_edges = collect_background_task_lineage_edges(workspace, object);
    if (!ref.execution_id.is_nil()) {
        const auto pending = workspace.find_pending_execution(ref.execution_id);
        if (pending.has_value()) {
            ref.pending_requests.push_back(make_runtime_ref(ref.execution_id, *pending));
        }
    } else if (!ref.batch_id.is_nil()) {
        const auto batch = workspace.find_batch(ref.batch_id);
        if (batch.has_value()) {
            ref.pending_requests.reserve(batch->items.size());
            for (const auto& item : batch->items) {
                if (item.execution_id.is_nil()) {
                    continue;
                }
                const auto pending = workspace.find_pending_execution(item.execution_id);
                if (pending.has_value()) {
                    ref.pending_requests.push_back(
                        make_runtime_ref(item.execution_id, *pending));
                }
            }
        }
    }
    return ref;
}

} // namespace

ContentRuntimeSystem::ContentRuntimeSystem(RuntimePolicy policy,
                                           RuntimeGovernanceRules governance)
    : workspace_(std::move(policy), std::move(governance)) {}

RuntimeWorkspace& ContentRuntimeSystem::workspace() {
    return workspace_;
}

const RuntimeWorkspace& ContentRuntimeSystem::workspace() const {
    return workspace_;
}

ModelRuntime& ContentRuntimeSystem::runtime() {
    return workspace_.runtime();
}

const ModelRuntime& ContentRuntimeSystem::runtime() const {
    return workspace_.runtime();
}

BackgroundQueue& ContentRuntimeSystem::background_queue() {
    return workspace_.background_queue();
}

const BackgroundQueue& ContentRuntimeSystem::background_queue() const {
    return workspace_.background_queue();
}

const RuntimeWorkspaceId& ContentRuntimeSystem::workspace_id() const {
    return workspace_.workspace_id();
}

const ProjectId& ContentRuntimeSystem::project_id() const {
    return workspace_.project_id();
}

const std::string& ContentRuntimeSystem::project_name() const {
    return workspace_.project_name();
}

const RuntimeGovernanceRules& ContentRuntimeSystem::governance() const {
    return workspace_.governance();
}

void ContentRuntimeSystem::set_project_identity(ProjectId project_id,
                                                std::string project_name) {
    workspace_.set_project_identity(project_id, std::move(project_name));
}

void ContentRuntimeSystem::set_governance(RuntimeGovernanceRules governance) {
    workspace_.set_governance(std::move(governance));
}

void ContentRuntimeSystem::clear() {
    workspace_.clear();
}

Result<RuntimeModelId> ContentRuntimeSystem::register_model(
    const RuntimeModelRegistration& registration,
    ModelPtr model,
    const TensorStore* weights) {
    return workspace_.register_model(registration, std::move(model), weights);
}

Result<void> ContentRuntimeSystem::reattach_model(RuntimeModelId id,
                                                  ModelPtr model,
                                                  const TensorStore* weights,
                                                  std::string actor,
                                                  std::string summary) {
    return workspace_.reattach_model(id,
                                     std::move(model),
                                     weights,
                                     std::move(actor),
                                     std::move(summary));
}

Result<void> ContentRuntimeSystem::reattach_model(std::string_view runtime_name,
                                                  ModelPtr model,
                                                  const TensorStore* weights,
                                                  std::string actor,
                                                  std::string summary) {
    return workspace_.reattach_model(runtime_name,
                                     std::move(model),
                                     weights,
                                     std::move(actor),
                                     std::move(summary));
}

Result<void> ContentRuntimeSystem::update_model_lifecycle(
    RuntimeModelId id,
    const RuntimeLifecycleUpdate& update) {
    return workspace_.update_model_lifecycle(id, update);
}

Result<RuntimeWorkflowId> ContentRuntimeSystem::create_workflow(
    const RuntimeWorkflowCreateInfo& info) {
    return workspace_.create_workflow(info);
}

Result<void> ContentRuntimeSystem::revise_workflow(
    RuntimeWorkflowId id,
    const RuntimeWorkflowCreateInfo& info) {
    return workspace_.revise_workflow(id, info);
}

Result<void> ContentRuntimeSystem::update_workflow_lifecycle(
    RuntimeWorkflowId id,
    const RuntimeLifecycleUpdate& update) {
    return workspace_.update_workflow_lifecycle(id, update);
}

Result<RuntimeTensorId> ContentRuntimeSystem::stage_tensor(
    const RuntimeTensorStageInfo& info,
    const Tensor& tensor) {
    return workspace_.stage_tensor(info, tensor);
}

Result<RuntimeExecutionObjectId> ContentRuntimeSystem::run_workflow(
    const RuntimeWorkflowRunRequest& request,
    CancelTokenPtr cancel) {
    return workspace_.run_workflow(request, std::move(cancel));
}

Result<RuntimeExecutionObjectId> ContentRuntimeSystem::submit_workflow(
    const RuntimeWorkflowRunRequest& request,
    CancelTokenPtr cancel) {
    return workspace_.submit_workflow(request, std::move(cancel));
}

Result<RuntimeBatchRecordId> ContentRuntimeSystem::submit_batch(
    const RuntimeBatchSubmitInfo& info,
    CancelTokenPtr cancel) {
    return workspace_.submit_batch(info, std::move(cancel));
}

Result<RuntimeBatchHandoff> ContentRuntimeSystem::create_batch_handoff(
    const RuntimeBatchSubmitInfo& info) {
    return workspace_.create_batch_handoff(info);
}

Result<RuntimeBatchRecordId> ContentRuntimeSystem::submit_batch_handoff(
    const RuntimeBatchHandoff& handoff,
    CancelTokenPtr cancel) {
    return workspace_.submit_batch_handoff(handoff, std::move(cancel));
}

Result<void> ContentRuntimeSystem::wait_batch(RuntimeBatchRecordId id) {
    return workspace_.wait_batch(id);
}

Result<RuntimeExecutionObjectId> ContentRuntimeSystem::apply_recovery(
    RuntimeRecoveryCaseId id,
    CancelTokenPtr cancel) {
    return workspace_.apply_recovery(id, std::move(cancel));
}

Result<void> ContentRuntimeSystem::discard_recovery(
    RuntimeRecoveryCaseId id,
    std::string actor,
    std::string summary) {
    return workspace_.discard_recovery(id, std::move(actor), std::move(summary));
}

Result<RuntimeBackgroundTaskId> ContentRuntimeSystem::enqueue_background_run(
    const RuntimeWorkflowRunRequest& request) {
    return workspace_.enqueue_background_run(request);
}

Result<RuntimeBackgroundTaskId> ContentRuntimeSystem::enqueue_background_batch(
    const RuntimeBatchSubmitInfo& info) {
    return workspace_.enqueue_background_batch(info);
}

Result<void> ContentRuntimeSystem::resume_background_tasks(std::string actor,
                                                           std::string summary) {
    return workspace_.resume_background_tasks(std::move(actor), std::move(summary));
}

Result<void> ContentRuntimeSystem::process_background_queue(CancelTokenPtr cancel) {
    return workspace_.process_background_queue(std::move(cancel));
}

RuntimeWorkspaceDiagnostics ContentRuntimeSystem::diagnostics() const {
    return workspace_.diagnostics();
}

RuntimeGovernanceReport ContentRuntimeSystem::governance_report() const {
    return workspace_.governance_report();
}

Result<void> ContentRuntimeSystem::validate() const {
    return workspace_.validate();
}

Result<void> ContentRuntimeSystem::save_archive(
    const RuntimeWorkspaceArchivePaths& paths) const {
    return workspace_.save_archive(paths);
}

Result<void> ContentRuntimeSystem::load_archive(
    const RuntimeWorkspaceArchivePaths& paths) {
    return workspace_.load_archive(paths);
}

Result<void> ContentRuntimeSystem::export_workspace_audit_log(
    std::string_view path) const {
    return workspace_.export_workspace_audit_log(path);
}

Result<RuntimeWorkspaceProductionRecord> ContentRuntimeSystem::describe_workspace() const {
    RuntimeWorkspaceProductionRecord record;
    populate_workspace_context(workspace_, record);
    record.governance_report = workspace_.governance_report();

    auto validation = workspace_.validate();
    if (!validation.ok()) {
        record.validation_status_code = validation.error().code();
        record.validation_error_message = validation.error().message();
    }

    const auto models = workspace_.model_objects();
    record.models.reserve(models.size());
    for (const auto& model : models) {
        record.models.push_back(make_runtime_ref(model));
        const auto revisions = workspace_.model_revisions(model.id);
        for (const auto& revision : revisions) {
            record.model_revisions.push_back(make_revision_ref(revision));
        }
    }

    const auto workflows = workspace_.workflow_objects();
    record.workflows.reserve(workflows.size());
    for (const auto& workflow : workflows) {
        record.workflows.push_back(make_runtime_ref(workflow));
        const auto revisions = workspace_.workflow_revisions(workflow.id);
        for (const auto& revision : revisions) {
            record.workflow_revisions.push_back(make_revision_ref(revision));
        }
    }

    const auto tensors = workspace_.tensor_objects();
    record.tensors.reserve(tensors.size());
    std::set<StableId> tensor_revision_ids;
    for (const auto& tensor : tensors) {
        record.tensors.push_back(make_runtime_ref(tensor));
        const auto revisions = workspace_.tensor_revisions(tensor.id);
        for (const auto& revision : revisions) {
            if (!tensor_revision_ids.insert(revision.revision_id).second) {
                continue;
            }
            record.tensor_revisions.push_back(make_revision_ref(revision));
        }
    }

    for (const auto& execution : workspace_.execution_objects()) {
        record.executions.push_back(make_runtime_ref(execution));
    }
    for (const auto& batch : workspace_.batch_objects()) {
        record.batches.push_back(make_runtime_ref(workspace_, batch));
    }
    for (const auto& recovery : workspace_.recovery_cases()) {
        record.recoveries.push_back(make_runtime_ref(recovery));
    }
    for (const auto& pending : workspace_.pending_executions()) {
        record.pending_executions.push_back(make_runtime_ref(pending.execution_id, pending));
    }
    for (const auto& task : workspace_.background_tasks()) {
        record.background_tasks.push_back(make_runtime_ref(workspace_, task));
    }

    record.bridge_bindings = workspace_.bridge_bindings();
    record.audits = workspace_.audit_log();
    return record;
}

Result<RuntimeModelProductionRecord> ContentRuntimeSystem::describe_model(
    RuntimeModelId id) const {
    const auto model = workspace_.find_model(id);
    if (!model.has_value()) {
        return Status::not_found("Runtime model not found", "ai");
    }

    RuntimeModelProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.model = make_runtime_ref(*model);

    if (const auto revision = workspace_.find_model_revision(id, model->version.version_id);
        revision.has_value()) {
        record.model_revision = make_lifecycle_ref(*revision);
    } else {
        record.model_revision = make_lifecycle_ref(*model);
    }

    for (const auto workflow_id : model->workflow_ids) {
        const auto workflow = workspace_.find_workflow(workflow_id);
        if (!workflow.has_value()) {
            return Status::data_loss("Runtime model references a missing workflow object", "ai");
        }
        if (workflow->model_id != model->id) {
            return Status::data_loss("Runtime model workflow ownership does not match the model",
                                     "ai");
        }
        record.workflows.push_back(make_runtime_ref(*workflow));
    }

    append_subject_audits(
        workspace_, RuntimeWorkspaceObjectKind::Model, id.raw(), record.audits);
    append_attribute_audits(workspace_,
                            "model_id",
                            record.model.id.to_string(),
                            record.audits);
    return record;
}

Result<RuntimeModelRevisionProductionRecord> ContentRuntimeSystem::describe_model_revision(
    RuntimeModelId id,
    const StableId& version_id) const {
    const auto revision = workspace_.find_model_revision(id, version_id);
    if (!revision.has_value()) {
        return Status::not_found("Runtime model revision not found", "ai");
    }

    const auto model = workspace_.find_model(id);
    if (!model.has_value()) {
        return Status::data_loss("Runtime model revision references a missing model object", "ai");
    }

    RuntimeModelRevisionProductionRecord record;
    populate_workspace_context(workspace_, record);
    record.model = make_runtime_ref(*model);
    record.model_revision = make_lifecycle_ref(*revision);

    for (const auto workflow_id : model->workflow_ids) {
        const auto workflow = workspace_.find_workflow(workflow_id);
        if (!workflow.has_value()) {
            return Status::data_loss(
                "Runtime model revision references a missing workflow object",
                "ai");
        }
        if (workflow->model_id != model->id) {
            return Status::data_loss(
                "Runtime model revision workflow ownership does not match the model",
                "ai");
        }
        record.workflows.push_back(make_runtime_ref(*workflow));
    }

    append_subject_audits(
        workspace_, RuntimeWorkspaceObjectKind::ModelRevision, revision->revision_id, record.audits);
    append_attribute_audits(workspace_,
                            "version_id",
                            record.model_revision.version_id.to_string(),
                            record.audits);
    append_attribute_audits(workspace_,
                            "revision_id",
                            record.model_revision.revision_id.to_string(),
                            record.audits);
    return record;
}

Result<RuntimeModelRevisionProductionRecord> ContentRuntimeSystem::describe_model_revision(
    const StableId& revision_id) const {
    const auto revision = find_model_revision_by_revision_id(workspace_, revision_id);
    if (!revision.has_value()) {
        return Status::not_found("Runtime model revision not found", "ai");
    }
    return describe_model_revision(revision->model_id, revision->version.version_id);
}

Result<RuntimeWorkflowProductionRecord> ContentRuntimeSystem::describe_workflow(
    RuntimeWorkflowId id) const {
    const auto workflow = workspace_.find_workflow(id);
    if (!workflow.has_value()) {
        return Status::not_found("Runtime workflow not found", "ai");
    }

    const auto model = workspace_.find_model(workflow->model_id);
    if (!model.has_value()) {
        return Status::data_loss("Runtime workflow references a missing model object", "ai");
    }

    RuntimeWorkflowProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.model = make_runtime_ref(*model);
    record.workflow = make_runtime_ref(*workflow);

    if (const auto revision = workspace_.find_model_revision(model->id, model->version.version_id);
        revision.has_value()) {
        record.model_revision = make_lifecycle_ref(*revision);
    } else {
        record.model_revision = make_lifecycle_ref(*model);
    }

    if (const auto revision = workspace_.find_workflow_revision(id, workflow->version.version_id);
        revision.has_value()) {
        record.workflow_revision = make_lifecycle_ref(*revision);
    } else {
        record.workflow_revision = make_lifecycle_ref(*workflow);
    }

    for (const auto& [output_name, tensor_id] : workflow->output_heads) {
        const auto tensor = workspace_.find_tensor(tensor_id);
        if (!tensor.has_value()) {
            return Status::data_loss("Runtime workflow output head references a missing tensor object",
                                     "ai");
        }
        if (tensor->workflow_id != workflow->id) {
            return Status::data_loss(
                "Runtime workflow output head ownership does not match the workflow",
                "ai");
        }
        record.output_heads.insert_or_assign(output_name, make_runtime_ref(*tensor));
    }

    if (!workflow->last_execution_id.is_nil()) {
        const auto execution = workspace_.find_execution(workflow->last_execution_id);
        if (!execution.has_value()) {
            return Status::data_loss("Runtime workflow references a missing last execution", "ai");
        }
        if (execution->workflow_id != workflow->id || execution->model_id != model->id) {
            return Status::data_loss(
                "Runtime workflow last execution ownership does not match the workflow",
                "ai");
        }
        record.last_execution = make_runtime_ref(*execution);
    }

    append_subject_audits(
        workspace_, RuntimeWorkspaceObjectKind::Workflow, id.raw(), record.audits);
    append_attribute_audits(workspace_,
                            "workflow_id",
                            record.workflow.id.to_string(),
                            record.audits);
    append_attribute_audits(workspace_,
                            "model_id",
                            record.model.id.to_string(),
                            record.audits);
    if (record.last_execution.has_value()) {
        std::optional<RuntimeRecoveryRuntimeRef> recovery;
        if (!record.last_execution->recovery_id.is_nil()) {
            const auto runtime_recovery = workspace_.find_recovery(record.last_execution->recovery_id);
            if (!runtime_recovery.has_value()) {
                return Status::data_loss(
                    "Runtime workflow last execution references a missing recovery case",
                    "ai");
            }
            recovery = make_runtime_ref(*runtime_recovery);
        }
        append_execution_audits(workspace_,
                                *record.last_execution,
                                recovery,
                                find_batch_for_execution(workspace_, record.last_execution->id),
                                record.audits);
    }
    return record;
}

Result<RuntimeWorkflowRevisionProductionRecord> ContentRuntimeSystem::describe_workflow_revision(
    RuntimeWorkflowId id,
    const StableId& version_id) const {
    const auto revision = workspace_.find_workflow_revision(id, version_id);
    if (!revision.has_value()) {
        return Status::not_found("Runtime workflow revision not found", "ai");
    }

    const auto workflow = workspace_.find_workflow(id);
    if (!workflow.has_value()) {
        return Status::data_loss(
            "Runtime workflow revision references a missing workflow object",
            "ai");
    }

    const auto model = workspace_.find_model(revision->model_id);
    if (!model.has_value()) {
        return Status::data_loss(
            "Runtime workflow revision references a missing model object",
            "ai");
    }

    RuntimeWorkflowRevisionProductionRecord record;
    populate_workspace_context(workspace_, record);
    record.model = make_runtime_ref(*model);
    if (!revision->model_version_id.is_nil()) {
        const auto model_revision =
            workspace_.find_model_revision(revision->model_id, revision->model_version_id);
        if (!model_revision.has_value()) {
            return Status::data_loss(
                "Runtime workflow revision references a missing model revision",
                "ai");
        }
        record.model_revision = make_lifecycle_ref(*model_revision);
    } else if (const auto model_revision =
                   workspace_.find_model_revision(model->id, model->version.version_id);
               model_revision.has_value()) {
        record.model_revision = make_lifecycle_ref(*model_revision);
    } else {
        record.model_revision = make_lifecycle_ref(*model);
    }
    record.workflow = make_runtime_ref(*workflow);
    record.workflow_revision = make_lifecycle_ref(*revision);

    append_subject_audits(workspace_,
                          RuntimeWorkspaceObjectKind::WorkflowRevision,
                          revision->revision_id,
                          record.audits);
    append_attribute_audits(workspace_,
                            "version_id",
                            record.workflow_revision.version_id.to_string(),
                            record.audits);
    append_attribute_audits(workspace_,
                            "revision_id",
                            record.workflow_revision.revision_id.to_string(),
                            record.audits);
    if (!revision->model_version_id.is_nil()) {
        append_attribute_audits(workspace_,
                                "model_version_id",
                                revision->model_version_id.to_string(),
                                record.audits);
    }
    return record;
}

Result<RuntimeWorkflowRevisionProductionRecord> ContentRuntimeSystem::describe_workflow_revision(
    const StableId& revision_id) const {
    const auto revision = find_workflow_revision_by_revision_id(workspace_, revision_id);
    if (!revision.has_value()) {
        return Status::not_found("Runtime workflow revision not found", "ai");
    }
    return describe_workflow_revision(revision->workflow_id, revision->version.version_id);
}

Result<RuntimeTensorProductionRecord> ContentRuntimeSystem::describe_tensor(
    RuntimeTensorId id) const {
    const auto tensor = workspace_.find_tensor(id);
    if (!tensor.has_value()) {
        return Status::not_found("Runtime tensor not found", "ai");
    }

    RuntimeTensorProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.tensor = make_runtime_ref(*tensor);

    if (!tensor->artifact.parent_id.is_nil()) {
        const auto parent = workspace_.find_tensor(tensor->artifact.parent_id);
        if (!parent.has_value()) {
            return Status::data_loss("Runtime tensor references a missing parent tensor", "ai");
        }
        record.parent = make_runtime_ref(*parent);
    }

    std::optional<RuntimeExecutionObject> execution;
    if (!tensor->execution_id.is_nil()) {
        execution = workspace_.find_execution(tensor->execution_id);
        if (!execution.has_value()) {
            return Status::data_loss("Runtime tensor references a missing execution object", "ai");
        }
        record.execution = make_runtime_ref(*execution);
        record.batch = find_batch_for_execution(workspace_, tensor->execution_id);
    }

    if (!tensor->workflow_id.is_nil()) {
        const auto workflow = workspace_.find_workflow(tensor->workflow_id);
        if (!workflow.has_value()) {
            return Status::data_loss("Runtime tensor references a missing workflow object", "ai");
        }
        if (execution.has_value() && execution->workflow_id != workflow->id) {
            return Status::data_loss("Runtime tensor workflow ownership does not match its execution",
                                     "ai");
        }

        record.workflow = make_runtime_ref(*workflow);
        const StableId workflow_version_id = execution.has_value()
            ? execution->workflow_version_id
            : workflow->version.version_id;
        if (const auto revision =
                workspace_.find_workflow_revision(workflow->id, workflow_version_id);
            revision.has_value()) {
            record.workflow_revision = make_lifecycle_ref(*revision);
        } else {
            record.workflow_revision = make_lifecycle_ref(*workflow);
        }
    }

    append_subject_audits(
        workspace_, RuntimeWorkspaceObjectKind::Tensor, id.raw(), record.audits);
    append_attribute_audits(workspace_,
                            "tensor_id",
                            record.tensor.id.to_string(),
                            record.audits);
    if (record.execution.has_value()) {
        std::optional<RuntimeRecoveryRuntimeRef> recovery;
        if (!record.execution->recovery_id.is_nil()) {
            const auto runtime_recovery = workspace_.find_recovery(record.execution->recovery_id);
            if (!runtime_recovery.has_value()) {
                return Status::data_loss(
                    "Runtime tensor execution references a missing recovery case",
                    "ai");
            }
            recovery = make_runtime_ref(*runtime_recovery);
        }
        append_execution_audits(
            workspace_, *record.execution, recovery, record.batch, record.audits);
    }
    return record;
}

Result<RuntimeRecoveryProductionRecord> ContentRuntimeSystem::describe_recovery(
    RuntimeRecoveryCaseId id) const {
    const auto recovery = workspace_.find_recovery(id);
    if (!recovery.has_value()) {
        return Status::not_found("Runtime recovery case not found", "ai");
    }

    RuntimeRecoveryProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.recovery = make_runtime_ref(*recovery);

    std::optional<RuntimeWorkflowObject> workflow;
    if (!recovery->workflow_id.is_nil()) {
        workflow = workspace_.find_workflow(recovery->workflow_id);
        if (!workflow.has_value()) {
            return Status::data_loss("Runtime recovery references a missing workflow object", "ai");
        }
        record.workflow = make_runtime_ref(*workflow);
    }

    if (!recovery->execution_id.is_nil()) {
        const auto execution = workspace_.find_execution(recovery->execution_id);
        if (!execution.has_value()) {
            return Status::data_loss("Runtime recovery references a missing execution object", "ai");
        }
        if (record.workflow.has_value() && execution->workflow_id != record.workflow->id) {
            return Status::data_loss("Runtime recovery workflow ownership does not match its execution",
                                     "ai");
        }

        record.execution = make_runtime_ref(*execution);
        record.batch = find_batch_for_execution(workspace_, recovery->execution_id);

        if (record.workflow.has_value()) {
            if (const auto revision = workspace_.find_workflow_revision(
                    execution->workflow_id,
                    execution->workflow_version_id);
                revision.has_value()) {
                record.workflow_revision = make_lifecycle_ref(*revision);
            } else {
                record.workflow_revision = make_lifecycle_ref(*workflow);
            }
        }
    } else if (record.workflow.has_value()) {
        if (const auto revision = workspace_.find_workflow_revision(
                record.workflow->id,
                record.workflow->version.version_id);
            revision.has_value()) {
            record.workflow_revision = make_lifecycle_ref(*revision);
        } else {
            record.workflow_revision = make_lifecycle_ref(*workflow);
        }
    }

    if (!recovery->applied_execution_id.is_nil()) {
        const auto applied_execution = workspace_.find_execution(recovery->applied_execution_id);
        if (!applied_execution.has_value()) {
            return Status::data_loss("Runtime recovery references a missing applied execution",
                                     "ai");
        }
        if (record.workflow.has_value() && applied_execution->workflow_id != record.workflow->id) {
            return Status::data_loss(
                "Runtime recovery applied execution ownership does not match the workflow",
                "ai");
        }
        record.applied_execution = make_runtime_ref(*applied_execution);
    }

    append_subject_audits(
        workspace_, RuntimeWorkspaceObjectKind::Recovery, id.raw(), record.audits);
    append_attribute_audits(workspace_,
                            "recovery_id",
                            record.recovery.id.to_string(),
                            record.audits);
    if (record.execution.has_value()) {
        append_execution_audits(
            workspace_, *record.execution, record.recovery, record.batch, record.audits);
    }
    if (record.applied_execution.has_value()) {
        append_execution_audits(workspace_,
                                *record.applied_execution,
                                std::nullopt,
                                find_batch_for_execution(workspace_, record.applied_execution->id),
                                record.audits);
    }
    return record;
}

Result<RuntimeExecutionProductionRecord> ContentRuntimeSystem::describe_execution(
    RuntimeExecutionObjectId id) const {
    const auto execution = workspace_.find_execution(id);
    if (!execution.has_value()) {
        return Status::not_found("Runtime execution not found", "ai");
    }

    const auto model = workspace_.find_model(execution->model_id);
    if (!model.has_value()) {
        return Status::data_loss("Runtime execution references a missing model object", "ai");
    }

    const auto workflow = workspace_.find_workflow(execution->workflow_id);
    if (!workflow.has_value()) {
        return Status::data_loss("Runtime execution references a missing workflow object", "ai");
    }

    RuntimeExecutionProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.model = make_runtime_ref(*model);
    record.workflow = make_runtime_ref(*workflow);
    record.execution = make_runtime_ref(*execution);

    if (const auto model_revision =
            workspace_.find_model_revision(execution->model_id, execution->model_version_id);
        model_revision.has_value()) {
        record.model_revision = make_lifecycle_ref(*model_revision);
    } else {
        record.model_revision = make_lifecycle_ref(*model);
    }

    if (const auto workflow_revision =
            workspace_.find_workflow_revision(execution->workflow_id,
                                              execution->workflow_version_id);
        workflow_revision.has_value()) {
        record.workflow_revision = make_lifecycle_ref(*workflow_revision);
    } else {
        record.workflow_revision = make_lifecycle_ref(*workflow);
    }

    for (const auto& tensor_id : execution->input_tensor_ids) {
        const auto tensor = workspace_.find_tensor(tensor_id);
        if (!tensor.has_value()) {
            return Status::data_loss("Runtime execution references a missing input tensor object",
                                     "ai");
        }
        record.inputs.push_back(make_runtime_ref(*tensor));
    }

    for (const auto& tensor_id : execution->output_tensor_ids) {
        const auto tensor = workspace_.find_tensor(tensor_id);
        if (!tensor.has_value()) {
            return Status::data_loss("Runtime execution references a missing output tensor object",
                                     "ai");
        }
        record.outputs.push_back(make_runtime_ref(*tensor));
    }

    if (!execution->recovery_id.is_nil()) {
        const auto recovery = workspace_.find_recovery(execution->recovery_id);
        if (!recovery.has_value()) {
            return Status::data_loss("Runtime execution references a missing recovery case", "ai");
        }
        record.recovery = make_runtime_ref(*recovery);
    }

    record.batch = find_batch_for_execution(workspace_, id);

    for (const auto& task : workspace_.background_tasks()) {
        if (task.execution_id == id ||
            (record.batch.has_value() && task.batch_id == record.batch->id)) {
            record.background_tasks.push_back(make_runtime_ref(workspace_, task));
        }
    }

    append_execution_audits(
        workspace_, record.execution, record.recovery, record.batch, record.audits);

    return record;
}

Result<RuntimePendingExecutionRuntimeRef> ContentRuntimeSystem::describe_pending_execution(
    RuntimeExecutionObjectId id) const {
    const auto pending = workspace_.find_pending_execution(id);
    if (!pending.has_value()) {
        return Status::not_found("Runtime pending execution not found", "ai");
    }
    return make_runtime_ref(id, *pending);
}

Result<RuntimePendingExecutionProductionRecord>
ContentRuntimeSystem::describe_pending_execution_production(
    RuntimeExecutionObjectId id) const {
    auto pending = describe_pending_execution(id);
    if (!pending.ok()) {
        return pending.error();
    }

    RuntimePendingExecutionProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.pending = std::move(pending.value());

    if (!record.pending.batch_id.is_nil()) {
        auto batch = describe_batch(record.pending.batch_id);
        if (!batch.ok()) {
            record.linked_batch_status_code = batch.error().code();
            record.linked_batch_error_message = batch.error().message();
        } else {
            record.batch = std::move(batch.value());
        }
    }

    for (const auto& task : workspace_.background_tasks()) {
        if (task.execution_id == id ||
            (!record.pending.batch_id.is_nil() && task.batch_id == record.pending.batch_id)) {
            record.background_tasks.push_back(make_runtime_ref(workspace_, task));
        }
    }

    record.audits = collect_pending_execution_audits(
        workspace_,
        id,
        record.pending.batch_id,
        record.background_tasks);
    return record;
}

Result<std::vector<RuntimePendingExecutionProductionRecord>>
ContentRuntimeSystem::describe_pending_executions() const {
    const auto pending = workspace_.pending_executions();
    std::vector<RuntimePendingExecutionProductionRecord> records;
    records.reserve(pending.size());
    for (const auto& item : pending) {
        auto record = describe_pending_execution_production(item.execution_id);
        if (!record.ok()) {
            return record.error();
        }
        records.push_back(std::move(record.value()));
    }
    return records;
}

Result<RuntimeBatchProductionRecord> ContentRuntimeSystem::describe_batch(
    RuntimeBatchRecordId id) const {
    const auto batch = workspace_.find_batch(id);
    if (!batch.has_value()) {
        return Status::not_found("Runtime batch not found", "ai");
    }

    RuntimeBatchProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.batch = make_runtime_ref(workspace_, *batch);
    const auto append_unique_audit = [&](const RuntimeWorkspaceAuditRecord& audit) {
        const auto duplicate =
            std::find_if(record.audits.begin(),
                         record.audits.end(),
                         [&audit](const RuntimeWorkspaceAuditRecord& existing) {
                             return existing.id == audit.id;
                         });
        if (duplicate == record.audits.end()) {
            record.audits.push_back(audit);
        }
    };
    const auto append_item_audits = [&](const std::vector<RuntimeWorkspaceAuditRecord>& audits) {
        for (const auto& audit : audits) {
            append_unique_audit(audit);
        }
    };

    for (const auto& task : workspace_.background_tasks()) {
        if (task.batch_id == id) {
            record.background_tasks.push_back(make_runtime_ref(workspace_, task));
        }
    }

    for (const auto& audit : workspace_.audit_log()) {
        if (audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
            audit.subject.id == id.raw()) {
            append_unique_audit(audit);
        }
    }

    record.items.reserve(record.batch.items.size());
    for (const auto& runtime_item : record.batch.items) {
        RuntimeBatchItemProductionRecord item_record;
        item_record.item = runtime_item;
        const RuntimeExecutionObjectId pending_execution_id =
            runtime_item.pending.has_value() ? runtime_item.pending->execution_id
                                             : runtime_item.execution_id;
        if (runtime_item.execution_id.is_nil()) {
            if (!pending_execution_id.is_nil()) {
                auto pending = describe_pending_execution_production(pending_execution_id);
                if (pending.ok()) {
                    item_record.background_tasks = pending.value().background_tasks;
                    item_record.audits = pending.value().audits;
                    append_item_audits(item_record.audits);
                }
            }
            item_record.linked_execution_status_code = runtime_item.status_code == StatusCode::Ok
                ? StatusCode::FailedPrecondition
                : runtime_item.status_code;
            item_record.linked_execution_error_message =
                runtime_item.pending.has_value()
                ? "Batch item execution is queued and not materialized yet"
                : (runtime_item.error_message.empty()
                    ? "Batch item execution has not been materialized"
                    : runtime_item.error_message);
            record.items.push_back(std::move(item_record));
            continue;
        }

        auto execution = describe_execution(runtime_item.execution_id);
        if (!execution.ok()) {
            if (runtime_item.pending.has_value() && !pending_execution_id.is_nil()) {
                auto pending = describe_pending_execution_production(pending_execution_id);
                if (pending.ok()) {
                    item_record.background_tasks = pending.value().background_tasks;
                    item_record.audits = pending.value().audits;
                    append_item_audits(item_record.audits);
                }
            }
            item_record.linked_execution_status_code = execution.error().code();
            item_record.linked_execution_error_message =
                (execution.error().code() == StatusCode::NotFound &&
                 runtime_item.pending.has_value())
                ? "Batch item execution is queued and not materialized yet"
                : execution.error().message();
            record.items.push_back(std::move(item_record));
            continue;
        }

        item_record.execution = std::move(execution.value());
        item_record.background_tasks = item_record.execution->background_tasks;
        item_record.audits = item_record.execution->audits;
        append_item_audits(item_record.audits);
        append_execution_audits(workspace_,
                                item_record.execution->execution,
                                item_record.execution->recovery,
                                item_record.execution->batch,
                                record.audits);
        record.items.push_back(std::move(item_record));
    }

    return record;
}

Result<RuntimeBackgroundTaskRuntimeRef> ContentRuntimeSystem::describe_background_task(
    RuntimeBackgroundTaskId id) const {
    const auto task = workspace_.find_background_task(id);
    if (!task.has_value()) {
        return Status::not_found("Runtime background task not found", "ai");
    }
    return make_runtime_ref(workspace_, *task);
}

Result<RuntimeBackgroundTaskProductionRecord>
ContentRuntimeSystem::describe_background_task_production(
    RuntimeBackgroundTaskId id) const {
    auto task = describe_background_task(id);
    if (!task.ok()) {
        return task.error();
    }

    RuntimeBackgroundTaskProductionRecord record;
    record.workspace_id = workspace_.workspace_id();
    record.project_id = workspace_.project_id();
    record.project_name = workspace_.project_name();
    record.governance = workspace_.governance();
    record.workspace_diagnostics = workspace_.diagnostics();
    record.task = std::move(task.value());
    record.lineage_edges = record.task.lineage_edges;
    record.audits = collect_background_task_audits(workspace_, record.task.id);
    record.pending_requests.reserve(record.task.pending_requests.size());
    for (const auto& pending_request : record.task.pending_requests) {
        auto pending = describe_pending_execution_production(pending_request.execution_id);
        if (!pending.ok()) {
            continue;
        }
        record.pending_requests.push_back(std::move(pending.value()));
    }

    switch (record.task.kind) {
    case RuntimeBackgroundTaskKind::WorkflowSubmission: {
        if (record.task.execution_id.is_nil()) {
            record.linked_execution_status_code = StatusCode::FailedPrecondition;
            record.linked_execution_error_message = record.task.last_error.empty()
                ? "Background workflow task does not reference an execution"
                : record.task.last_error;
            break;
        }

        auto execution = describe_execution(record.task.execution_id);
        if (!execution.ok()) {
            record.linked_execution_status_code = execution.error().code();
            record.linked_execution_error_message =
                (execution.error().code() == StatusCode::NotFound &&
                 !record.task.pending_requests.empty())
                ? "Background workflow execution is queued and not materialized yet"
                : execution.error().message();
        } else {
            record.execution = std::move(execution.value());
        }
        break;
    }
    case RuntimeBackgroundTaskKind::BatchSubmission: {
        if (record.task.batch_id.is_nil()) {
            record.linked_batch_status_code = StatusCode::FailedPrecondition;
            record.linked_batch_error_message = record.task.last_error.empty()
                ? "Background batch task does not reference a batch"
                : record.task.last_error;
            break;
        }

        auto batch = describe_batch(record.task.batch_id);
        if (!batch.ok()) {
            record.linked_batch_status_code = batch.error().code();
            record.linked_batch_error_message = batch.error().message();
        } else {
            record.batch = std::move(batch.value());
        }
        break;
    }
    }

    return record;
}

std::optional<RuntimeModelObject> ContentRuntimeSystem::find_model(
    RuntimeModelId id) const {
    return workspace_.find_model(id);
}

std::optional<RuntimeModelObject> ContentRuntimeSystem::find_model(
    std::string_view runtime_name) const {
    return workspace_.find_model(runtime_name);
}

std::optional<RuntimeModelRevisionRecord> ContentRuntimeSystem::find_model_revision(
    RuntimeModelId id,
    const StableId& version_id) const {
    return workspace_.find_model_revision(id, version_id);
}

std::optional<RuntimeModelRevisionRecord> ContentRuntimeSystem::find_model_revision(
    const StableId& revision_id) const {
    return find_model_revision_by_revision_id(workspace_, revision_id);
}

std::optional<RuntimeWorkflowObject> ContentRuntimeSystem::find_workflow(
    RuntimeWorkflowId id) const {
    return workspace_.find_workflow(id);
}

std::optional<RuntimeWorkflowObject> ContentRuntimeSystem::find_workflow(
    std::string_view name) const {
    return workspace_.find_workflow(name);
}

std::optional<RuntimeWorkflowRevisionRecord> ContentRuntimeSystem::find_workflow_revision(
    RuntimeWorkflowId id,
    const StableId& version_id) const {
    return workspace_.find_workflow_revision(id, version_id);
}

std::optional<RuntimeWorkflowRevisionRecord> ContentRuntimeSystem::find_workflow_revision(
    const StableId& revision_id) const {
    return find_workflow_revision_by_revision_id(workspace_, revision_id);
}

std::optional<RuntimeTensorObject> ContentRuntimeSystem::find_tensor(
    RuntimeTensorId id) const {
    return workspace_.find_tensor(id);
}

std::optional<RuntimeExecutionObject> ContentRuntimeSystem::find_execution(
    RuntimeExecutionObjectId id) const {
    return workspace_.find_execution(id);
}

std::optional<RuntimeBatchObject> ContentRuntimeSystem::find_batch(
    RuntimeBatchRecordId id) const {
    return workspace_.find_batch(id);
}

std::optional<RuntimeRecoveryCase> ContentRuntimeSystem::find_recovery(
    RuntimeRecoveryCaseId id) const {
    return workspace_.find_recovery(id);
}

std::optional<RuntimeBackgroundTaskRecord> ContentRuntimeSystem::find_background_task(
    RuntimeBackgroundTaskId id) const {
    return workspace_.find_background_task(id);
}

std::vector<RuntimeModelObject> ContentRuntimeSystem::model_objects() const {
    return workspace_.model_objects();
}

std::vector<RuntimeModelRevisionRecord> ContentRuntimeSystem::model_revisions(
    RuntimeModelId id) const {
    return workspace_.model_revisions(id);
}

std::vector<RuntimeWorkflowObject> ContentRuntimeSystem::workflow_objects() const {
    return workspace_.workflow_objects();
}

std::vector<RuntimeWorkflowRevisionRecord> ContentRuntimeSystem::workflow_revisions(
    RuntimeWorkflowId id) const {
    return workspace_.workflow_revisions(id);
}

std::vector<RuntimeTensorObject> ContentRuntimeSystem::tensor_objects() const {
    return workspace_.tensor_objects();
}

std::vector<RuntimeExecutionObject> ContentRuntimeSystem::execution_objects() const {
    return workspace_.execution_objects();
}

std::vector<RuntimeBatchObject> ContentRuntimeSystem::batch_objects() const {
    return workspace_.batch_objects();
}

std::vector<RuntimeRecoveryCase> ContentRuntimeSystem::recovery_cases() const {
    return workspace_.recovery_cases();
}

std::vector<RuntimeBackgroundTaskRecord> ContentRuntimeSystem::background_tasks() const {
    return workspace_.background_tasks();
}

std::vector<RuntimePendingExecutionRuntimeRef> ContentRuntimeSystem::pending_executions() const {
    const auto pending = workspace_.pending_executions();
    std::vector<RuntimePendingExecutionRuntimeRef> records;
    records.reserve(pending.size());
    for (const auto& item : pending) {
        records.push_back(make_runtime_ref(item.execution_id, item));
    }
    return records;
}

std::vector<RuntimeWorkspaceAuditRecord> ContentRuntimeSystem::audit_log() const {
    return workspace_.audit_log();
}

std::vector<RuntimeBridgeBindingView> ContentRuntimeSystem::bridge_bindings() const {
    return workspace_.bridge_bindings();
}

std::vector<RuntimeWorkspaceObjectHandle> ContentRuntimeSystem::find_bridge_subjects(
    const StableId& object_id) const {
    return workspace_.find_bridge_subjects(object_id);
}

std::vector<RuntimeWorkspaceObjectHandle> ContentRuntimeSystem::find_bridge_subjects(
    std::string_view external_key) const {
    return workspace_.find_bridge_subjects(external_key);
}

Signal<RuntimeWorkspaceAuditRecord>& ContentRuntimeSystem::audit_emitted() {
    return workspace_.audit_emitted;
}

const Signal<RuntimeWorkspaceAuditRecord>& ContentRuntimeSystem::audit_emitted() const {
    return workspace_.audit_emitted;
}

Signal<RuntimeExecutionObject>& ContentRuntimeSystem::execution_recorded() {
    return workspace_.execution_recorded;
}

const Signal<RuntimeExecutionObject>& ContentRuntimeSystem::execution_recorded() const {
    return workspace_.execution_recorded;
}

Signal<RuntimeBatchObject>& ContentRuntimeSystem::batch_recorded() {
    return workspace_.batch_recorded;
}

const Signal<RuntimeBatchObject>& ContentRuntimeSystem::batch_recorded() const {
    return workspace_.batch_recorded;
}

Signal<RuntimeRecoveryCase>& ContentRuntimeSystem::recovery_recorded() {
    return workspace_.recovery_recorded;
}

const Signal<RuntimeRecoveryCase>& ContentRuntimeSystem::recovery_recorded() const {
    return workspace_.recovery_recorded;
}

Signal<RuntimeBackgroundTaskRecord>& ContentRuntimeSystem::background_task_recorded() {
    return workspace_.background_task_recorded;
}

const Signal<RuntimeBackgroundTaskRecord>& ContentRuntimeSystem::background_task_recorded() const {
    return workspace_.background_task_recorded;
}

} // namespace hola::ai
