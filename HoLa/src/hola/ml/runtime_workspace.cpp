#include "hola/ml/runtime_workspace.h"

#include "hola/security/audit.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <map>
#include <sstream>
#include <set>
#include <string_view>

namespace hola::ml {
namespace {

constexpr std::string_view kDomain = "ml.runtime_workspace";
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
constexpr u64 kFNVOffsetBasis64 = 14695981039346656037ull;
constexpr u64 kFNVPrime64 = 1099511628211ull;

i64 now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

const SemanticVersion& batch_handoff_schema_version() {
    static const SemanticVersion version{1, 0, 0};
    return version;
}

u64 fnv1a_append(u64 hash, const void* data, size_t size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < size; ++i) {
        hash ^= static_cast<u64>(bytes[i]);
        hash *= kFNVPrime64;
    }
    return hash;
}

u64 fnv1a_string(u64 hash, std::string_view text) {
    return fnv1a_append(hash, text.data(), text.size());
}

std::string hex_u64(u64 value) {
    std::ostringstream stream;
    stream << std::hex << std::setfill('0') << std::setw(16) << value;
    return stream.str();
}

std::string batch_handoff_checksum(const RuntimeBatchHandoff& handoff) {
    u64 hash = kFNVOffsetBasis64;
    hash = fnv1a_string(hash, handoff.schema_version.to_string());
    hash = fnv1a_string(hash, handoff.source_workspace_id.to_string());
    hash = fnv1a_string(hash, handoff.source_project_id.to_string());
    hash = fnv1a_string(hash, handoff.batch_id.to_string());
    hash = fnv1a_string(hash, handoff.name);
    hash = fnv1a_append(hash, &handoff.request_count, sizeof(handoff.request_count));
    hash = fnv1a_append(hash, &handoff.created_at_us, sizeof(handoff.created_at_us));
    hash = fnv1a_string(hash, handoff.payload);
    return hex_u64(hash);
}

void attach_batch_handoff_metadata(
    const RuntimeBatchHandoff& handoff,
    RuntimeWorkspace::PreparedBatchSubmission& prepared) {
    const auto apply = [&handoff](std::unordered_map<std::string, std::string>& metadata) {
        metadata.insert_or_assign(std::string(kBatchHandoffSchemaVersionMetadataKey),
                                  handoff.schema_version.to_string());
        metadata.insert_or_assign(std::string(kBatchHandoffSourceWorkspaceMetadataKey),
                                  handoff.source_workspace_id.to_string());
        metadata.insert_or_assign(std::string(kBatchHandoffSourceProjectMetadataKey),
                                  handoff.source_project_id.to_string());
        metadata.insert_or_assign(std::string(kBatchHandoffCreatedAtMetadataKey),
                                  std::to_string(handoff.created_at_us));
        metadata.insert_or_assign(std::string(kBatchHandoffChecksumMetadataKey),
                                  handoff.payload_checksum);
    };

    apply(prepared.batch.metadata);
    for (auto& request : prepared.requests) {
        apply(request.plan.metadata);
        request.context.metadata = request.plan.metadata;
    }
}

node::VersionBoundary make_object_version(const StableId& lineage_id,
                                          std::string_view label) {
    auto version = node::make_initial_version(label);
    version.lineage_id = lineage_id;
    return version;
}

RuntimeWorkspaceObjectHandle make_handle(RuntimeWorkspaceObjectKind kind,
                                         const StableId& id) {
    RuntimeWorkspaceObjectHandle handle;
    handle.kind = kind;
    handle.id = id;
    return handle;
}

template <typename Id, typename Value, typename Hash>
std::vector<Value> snapshot_values(const std::unordered_map<Id, Value, Hash>& values) {
    std::vector<Value> result;
    result.reserve(values.size());
    for (const auto& [_, value] : values) {
        result.push_back(value);
    }
    return result;
}

template <typename RevisionRecord>
std::optional<RevisionRecord> find_revision_by_version_id(
    const std::vector<RevisionRecord>& revisions,
    const StableId& version_id) {
    if (version_id.is_nil()) {
        return std::nullopt;
    }

    const auto it = std::find_if(
        revisions.begin(),
        revisions.end(),
        [&version_id](const RevisionRecord& revision) {
            return revision.version.version_id == version_id;
        });
    return it == revisions.end() ? std::nullopt : std::optional<RevisionRecord>(*it);
}

std::vector<RuntimeTensorContract> derive_input_contracts(const ModelArtifact& artifact) {
    std::vector<RuntimeTensorContract> contracts;
    for (const auto& name : artifact.info.input_names) {
        RuntimeTensorContract contract;
        contract.name = name;
        const auto it = artifact.info.input_shapes.find(name);
        if (it != artifact.info.input_shapes.end()) {
            contract.shape = it->second;
        }
        contracts.push_back(std::move(contract));
    }
    return contracts;
}

std::vector<RuntimeTensorContract> derive_output_contracts(const ModelArtifact& artifact) {
    std::vector<RuntimeTensorContract> contracts;
    for (const auto& name : artifact.info.output_names) {
        RuntimeTensorContract contract;
        contract.name = name;
        const auto it = artifact.info.output_shapes.find(name);
        if (it != artifact.info.output_shapes.end()) {
            contract.shape = it->second;
        }
        contracts.push_back(std::move(contract));
    }
    return contracts;
}

std::string runtime_model_label(const RuntimeModelObject& model) {
    if (!model.artifact.runtime_name.empty()) {
        return model.artifact.runtime_name;
    }
    if (!model.display_name.empty()) {
        return model.display_name;
    }
    if (!model.artifact.info.name.empty()) {
        return model.artifact.info.name;
    }
    return model.id.to_string();
}

std::string live_model_required_message(const RuntimeModelObject& model,
                                        std::string_view action) {
    return "Model '" + runtime_model_label(model) +
           "' has no live model instance; reload the model artifact before " +
           std::string(action);
}

std::string join_labels(const std::vector<std::string>& labels) {
    std::string joined;
    for (size_t index = 0; index < labels.size(); ++index) {
        if (index > 0) {
            joined += ", ";
        }
        joined += "'" + labels[index] + "'";
    }
    return joined;
}

std::string batch_live_model_required_message(const std::vector<std::string>& labels,
                                              std::string_view action) {
    if (labels.size() == 1) {
        return "Batch submission was blocked because model " + join_labels(labels) +
               " has no live model instance; reload the model artifact before " +
               std::string(action);
    }
    return "Batch submission was blocked because models " + join_labels(labels) +
           " have no live model instances; reload the model artifacts before " +
           std::string(action);
}

Result<void> validate_unique_contract_names(const std::vector<RuntimeTensorContract>& contracts,
                                            std::string_view label) {
    std::set<std::string> names;
    for (const auto& contract : contracts) {
        if (contract.name.empty()) {
            return Status::invalid_argument(
                std::string(label) + " tensor contract requires a name",
                std::string(kDomain));
        }
        if (!names.insert(contract.name).second) {
            return Status(
                StatusCode::AlreadyExists,
                std::string(label) + " tensor contract name already exists: " + contract.name,
                std::string(kDomain));
        }
    }
    return {};
}

Result<void> validate_contract_descriptors(
    const std::vector<RuntimeTensorContract>& contracts,
    const std::unordered_map<std::string, TensorArtifactDescriptor>& descriptors,
    std::string_view label,
    std::string_view domain) {
    if (contracts.empty()) {
        return {};
    }

    std::set<std::string> contract_names;
    for (const auto& contract : contracts) {
        contract_names.insert(contract.name);
        const auto descriptor_it = descriptors.find(contract.name);
        if (descriptor_it == descriptors.end()) {
            if (contract.optional) {
                continue;
            }
            return Status::failed_precondition(
                "Missing required " + std::string(label) + " tensor '" + contract.name + "'",
                std::string(domain));
        }
        HOLA_TRY(contract.validate(descriptor_it->second));
    }

    for (const auto& [name, _] : descriptors) {
        if (!contract_names.contains(name)) {
            return Status::failed_precondition(
                "Unexpected " + std::string(label) + " tensor '" + name + "'",
                std::string(domain));
        }
    }

    return {};
}

std::vector<RuntimeRecoveryAction> build_recovery_actions(StatusCode status_code) {
    std::vector<RuntimeRecoveryAction> actions;
    auto add_action = [&actions](std::string action, std::string reason) {
        RuntimeRecoveryAction item;
        item.action = std::move(action);
        item.reason = std::move(reason);
        actions.push_back(std::move(item));
    };

    switch (status_code) {
    case StatusCode::InvalidArgument:
    case StatusCode::ParseError:
        add_action("inspect_tensor_contract",
                   "Validate tensor shapes, dtype, and binding names.");
        add_action("rebuild_execution_plan",
                   "Re-stage inputs and rebuild a clean non-destructive plan.");
        break;
    case StatusCode::ResourceExhausted:
        add_action("reduce_batch_footprint",
                   "Split batch size or shrink staged tensor residency.");
        add_action("retry_after_cleanup",
                   "Retry after memory pressure clears.");
        break;
    case StatusCode::NotFound:
    case StatusCode::FailedPrecondition:
        add_action("revalidate_workspace",
                   "Confirm workflow contracts, routes, and registered artifacts still agree.");
        add_action("retry_with_frozen_inputs",
                   "Retry from immutable staged inputs after governance issues are cleared.");
        break;
    case StatusCode::Cancelled:
    case StatusCode::DeadlineExceeded:
        add_action("retry_when_ready",
                   "Retry after cancellation or deadline pressure is cleared.");
        add_action("capture_partial_diagnostics",
                   "Persist diagnostics before resubmission.");
        break;
    default:
        add_action("capture_diagnostics",
                   "Persist runtime diagnostics and audit context.");
        add_action("retry_once",
                   "Retry a fresh execution from immutable staged inputs.");
        break;
    }

    return actions;
}

void adopt_tensor_lineage(RuntimeTensorObject& object,
                          const RuntimeTensorObject& previous,
                          std::string_view label) {
    object.archived_versions = previous.archived_versions;
    object.archived_versions.push_back(previous.version);
    object.version = node::make_next_version(previous.version, label);
    object.version.lineage_id =
        previous.version.lineage_id.is_nil() ? previous.id.raw() : previous.version.lineage_id;
}

StableId tensor_lineage_id(const RuntimeTensorObject& object) {
    return object.version.lineage_id.is_nil() ? object.id.raw() : object.version.lineage_id;
}

StableId tensor_lineage_id(const RuntimeTensorRevisionRecord& record) {
    return record.version.lineage_id.is_nil() ? record.tensor_id.raw() : record.version.lineage_id;
}

RuntimeRecoveryCase make_workspace_recovery_case(
    RuntimeRecoveryId recovery_id,
    RuntimeExecutionObjectId execution_id,
    RuntimeWorkflowId workflow_id,
    const RuntimeDiagnosticsSnapshot& diagnostics,
    StatusCode status_code,
    std::string error_message,
    const std::unordered_map<std::string, std::string>& metadata) {
    RuntimeRecoveryCase recovery;
    recovery.id = recovery_id.is_nil() ? RuntimeRecoveryId::generate() : recovery_id;
    recovery.execution_id = execution_id;
    recovery.workflow_id = workflow_id;
    recovery.state = RuntimeRecoveryState::Proposed;
    recovery.reason = error_message;
    recovery.actions = build_recovery_actions(status_code);
    recovery.diagnostics = diagnostics;
    recovery.apply_status_code = status_code;
    recovery.last_error = std::move(error_message);
    recovery.created_at_us = now_us();
    recovery.metadata = metadata;
    return recovery;
}

bool delivery_requires_approval(RuntimeDeliveryState state) {
    switch (state) {
    case RuntimeDeliveryState::Working:
        return false;
    case RuntimeDeliveryState::ReadyForDelivery:
    case RuntimeDeliveryState::Delivered:
    case RuntimeDeliveryState::Published:
    case RuntimeDeliveryState::Archived:
    case RuntimeDeliveryState::Recalled:
        return true;
    }
    return false;
}

bool is_resumable_background_task_state(RuntimeBackgroundTaskState state) {
    switch (state) {
    case RuntimeBackgroundTaskState::Queued:
    case RuntimeBackgroundTaskState::Submitted:
    case RuntimeBackgroundTaskState::Running:
        return true;
    case RuntimeBackgroundTaskState::Completed:
    case RuntimeBackgroundTaskState::Failed:
    case RuntimeBackgroundTaskState::Cancelled:
        return false;
    }
    return false;
}

bool is_matching_batch_placeholder(
    const RuntimeWorkspace::PendingExecutionContext& existing,
    const RuntimeWorkspace::PreparedExecution& prepared,
    const RuntimeBatchObject& batch) {
    return !existing.batch_id.is_nil() &&
           existing.batch_id == batch.id &&
           prepared.context.batch_id == batch.id &&
           existing.batch_item_index == prepared.context.batch_item_index &&
           prepared.context.batch_item_index < batch.items.size() &&
           batch.items[prepared.context.batch_item_index].execution_id == prepared.plan.id &&
           existing.workflow_id == prepared.context.workflow_id &&
           existing.workflow_version_id == prepared.context.workflow_version_id &&
           existing.model_id == prepared.context.model_id &&
           existing.model_version_id == prepared.context.model_version_id;
}

bool is_terminal_execution_state(RuntimeExecutionState state) {
    switch (state) {
    case RuntimeExecutionState::Completed:
    case RuntimeExecutionState::Failed:
    case RuntimeExecutionState::Cancelled:
        return true;
    case RuntimeExecutionState::Draft:
    case RuntimeExecutionState::Queued:
    case RuntimeExecutionState::Running:
        return false;
    }
    return false;
}

bool is_open_recovery_state(RuntimeRecoveryState state) {
    switch (state) {
    case RuntimeRecoveryState::Pending:
    case RuntimeRecoveryState::Proposed:
        return true;
    case RuntimeRecoveryState::Applied:
    case RuntimeRecoveryState::Discarded:
        return false;
    }
    return false;
}

bool is_unresolved_background_task_state(RuntimeBackgroundTaskState state) {
    switch (state) {
    case RuntimeBackgroundTaskState::Queued:
    case RuntimeBackgroundTaskState::Submitted:
    case RuntimeBackgroundTaskState::Running:
        return true;
    case RuntimeBackgroundTaskState::Completed:
    case RuntimeBackgroundTaskState::Failed:
    case RuntimeBackgroundTaskState::Cancelled:
        return false;
    }
    return false;
}

bool is_matching_prepared_execution(
    const RuntimeWorkspace::PendingExecutionContext& existing,
    const RuntimeWorkspace::PreparedExecution& prepared) {
    return existing.workflow_id == prepared.context.workflow_id &&
           existing.workflow_version_id == prepared.context.workflow_version_id &&
           existing.workflow_name == prepared.context.workflow_name &&
           existing.model_id == prepared.context.model_id &&
           existing.model_version_id == prepared.context.model_version_id &&
           existing.publish_outputs == prepared.context.publish_outputs &&
           existing.batch_id == prepared.context.batch_id &&
           existing.batch_item_index == prepared.context.batch_item_index;
}

bool is_resumable_archived_execution(
    const RuntimeExecutionObject& existing,
    const RuntimeWorkspace::PreparedExecution& prepared,
    const RuntimeBatchObject& batch) {
    return !is_terminal_execution_state(existing.state) &&
           !prepared.context.batch_id.is_nil() &&
           prepared.context.batch_id == batch.id &&
           prepared.context.batch_item_index < batch.items.size() &&
           batch.items[prepared.context.batch_item_index].execution_id == prepared.plan.id &&
           existing.id == prepared.plan.id &&
           existing.workflow_id == prepared.context.workflow_id &&
           existing.workflow_version_id == prepared.context.workflow_version_id &&
           existing.model_id == prepared.context.model_id &&
           existing.model_version_id == prepared.context.model_version_id;
}

std::string prepared_execution_version_drift_message(std::string_view workflow_name) {
    if (workflow_name.empty()) {
        return "Prepared execution was blocked because the workflow or model version changed after the execution plan was frozen";
    }
    return "Prepared execution for workflow '" + std::string(workflow_name) +
           "' was blocked because the workflow or model version changed after the execution plan was frozen";
}

Result<RuntimeModelObject> admit_prepared_execution(
    const RuntimeWorkspace& workspace,
    const RuntimeWorkspace::PreparedExecution& prepared) {
    auto workflow = workspace.find_workflow(prepared.context.workflow_id);
    if (!workflow.has_value()) {
        return Status::not_found("Prepared execution workflow was not registered",
                                 std::string(kDomain));
    }
    auto model = workspace.find_model(prepared.context.model_id);
    if (!model.has_value()) {
        return Status::not_found("Prepared execution model was not registered",
                                 std::string(kDomain));
    }
    if (workflow->model_id != prepared.context.model_id ||
        workflow->version.version_id != prepared.context.workflow_version_id ||
        model->version.version_id != prepared.context.model_version_id) {
        return Status::failed_precondition(
            prepared_execution_version_drift_message(prepared.context.workflow_name),
            std::string(kDomain));
    }
    return std::move(*model);
}

Result<void> validate_lifecycle_state_value(const RuntimeLifecycleState& lifecycle) {
    if (delivery_requires_approval(lifecycle.delivery_state) &&
        lifecycle.approval_state != RuntimeApprovalState::Approved &&
        lifecycle.approval_state != RuntimeApprovalState::Superseded) {
        return Status::failed_precondition(
            "Formal delivery states require an approved lifecycle state",
            std::string(kDomain));
    }

    if ((lifecycle.approval_state == RuntimeApprovalState::ChangesRequested ||
         lifecycle.approval_state == RuntimeApprovalState::Rejected) &&
        lifecycle.delivery_state != RuntimeDeliveryState::Working) {
        return Status::failed_precondition(
            "Rejected or changes-requested objects may only remain in the working delivery state",
            std::string(kDomain));
    }

    if (lifecycle.approval_state == RuntimeApprovalState::Superseded &&
        lifecycle.delivery_state != RuntimeDeliveryState::Working &&
        lifecycle.delivery_state != RuntimeDeliveryState::Archived) {
        return Status::failed_precondition(
            "Superseded objects may only remain working or archived",
            std::string(kDomain));
    }

    return {};
}

std::string stringify_subject(const RuntimeWorkspaceObjectHandle& subject) {
    if (!subject.is_valid()) {
        return "workspace";
    }
    return std::to_string(static_cast<i32>(subject.kind)) + ":" + subject.id.to_string();
}

std::vector<RuntimeBridgeRef> merge_bridges(const std::vector<RuntimeBridgeRef>& first,
                                            const std::vector<RuntimeBridgeRef>& second) {
    std::vector<RuntimeBridgeRef> merged = first;
    for (const auto& candidate : second) {
        const auto duplicate = std::find_if(
            merged.begin(), merged.end(),
            [&candidate](const RuntimeBridgeRef& existing) {
                return existing.dedupe_key() == candidate.dedupe_key();
            });
        if (duplicate == merged.end()) {
            merged.push_back(candidate);
        }
    }
    return merged;
}

bool same_subject(const RuntimeWorkspaceObjectHandle& lhs,
                  const RuntimeWorkspaceObjectHandle& rhs) {
    return lhs.kind == rhs.kind && lhs.id == rhs.id;
}

void push_unique_subject(std::vector<RuntimeWorkspaceObjectHandle>& subjects,
                         RuntimeWorkspaceObjectHandle subject) {
    const auto duplicate = std::find_if(
        subjects.begin(),
        subjects.end(),
        [&subject](const RuntimeWorkspaceObjectHandle& existing) {
            return same_subject(existing, subject);
        });
    if (duplicate == subjects.end()) {
        subjects.push_back(subject);
    }
}

std::string_view subject_kind_name(RuntimeWorkspaceObjectKind kind);
std::string describe_subject_handle(const RuntimeWorkspaceObjectHandle& subject);

struct NormalizedSubjectKey {
    RuntimeWorkspaceObjectKind kind = RuntimeWorkspaceObjectKind::None;
    StableId id;

    auto operator<=>(const NormalizedSubjectKey& other) const = default;
};

struct NormalizedBridgeKey {
    RuntimeBridgeKind kind = RuntimeBridgeKind::Generic;
    StableId object_id;
    std::string core_route;
    std::string type_name;
    std::string display_name;
    std::string external_key;
    std::vector<std::pair<std::string, std::string>> metadata;

    auto operator<=>(const NormalizedBridgeKey& other) const = default;
};

struct NormalizedBridgeBindingKey {
    NormalizedSubjectKey subject;
    NormalizedBridgeKey bridge;

    auto operator<=>(const NormalizedBridgeBindingKey& other) const = default;
};

struct DerivedBridgeRegistry {
    std::vector<RuntimeBridgeBindingView> bindings;
    std::unordered_map<StableId, std::vector<RuntimeWorkspaceObjectHandle>, StableIdHash> object_index;
    std::unordered_map<std::string, std::vector<RuntimeWorkspaceObjectHandle>> external_index;
    std::set<NormalizedSubjectKey> known_subjects;
};

NormalizedSubjectKey normalize_subject(const RuntimeWorkspaceObjectHandle& subject) {
    return {subject.kind, subject.id};
}

NormalizedBridgeKey normalize_bridge(const RuntimeBridgeRef& bridge) {
    NormalizedBridgeKey key;
    key.kind = bridge.kind;
    key.object_id = bridge.object_id;
    key.core_route = bridge.core_route;
    key.type_name = bridge.type_name;
    key.display_name = bridge.display_name;
    key.external_key = bridge.external_key;
    key.metadata.reserve(bridge.metadata.size());
    for (const auto& [name, value] : bridge.metadata) {
        key.metadata.emplace_back(name, value);
    }
    std::sort(key.metadata.begin(), key.metadata.end());
    return key;
}

NormalizedBridgeBindingKey normalize_binding(const RuntimeBridgeBindingView& binding) {
    return {normalize_subject(binding.subject), normalize_bridge(binding.bridge)};
}

std::string describe_bridge(const RuntimeBridgeRef& bridge) {
    return "route '" + bridge.core_route + "' " + bridge.describe_identity();
}

std::string describe_binding(const RuntimeBridgeBindingView& binding) {
    return "subject " + describe_subject_handle(binding.subject) + " " + describe_bridge(binding.bridge);
}

std::string describe_subject_key(const NormalizedSubjectKey& subject) {
    RuntimeWorkspaceObjectHandle handle;
    handle.kind = subject.kind;
    handle.id = subject.id;
    return describe_subject_handle(handle);
}

std::string join_subject_keys(const std::set<NormalizedSubjectKey>& subjects) {
    std::string joined;
    for (const auto& subject : subjects) {
        if (!joined.empty()) {
            joined += ", ";
        }
        joined += describe_subject_key(subject);
    }
    return joined;
}

std::set<NormalizedSubjectKey> subtract_subject_sets(const std::set<NormalizedSubjectKey>& lhs,
                                                     const std::set<NormalizedSubjectKey>& rhs) {
    std::set<NormalizedSubjectKey> out;
    std::set_difference(lhs.begin(),
                        lhs.end(),
                        rhs.begin(),
                        rhs.end(),
                        std::inserter(out, out.end()));
    return out;
}

std::set<NormalizedSubjectKey> make_subject_set(
    const std::vector<RuntimeWorkspaceObjectHandle>& subjects) {
    std::set<NormalizedSubjectKey> keys;
    for (const auto& subject : subjects) {
        keys.insert(normalize_subject(subject));
    }
    return keys;
}

template <typename Id, typename Value, typename Hash>
void append_declared_bridges(DerivedBridgeRegistry& registry,
                             const std::unordered_map<Id, Value, Hash>& objects,
                             RuntimeWorkspaceObjectKind kind) {
    for (const auto& [id, object] : objects) {
        const auto subject = make_handle(kind, id.raw());
        registry.known_subjects.insert(normalize_subject(subject));
        for (const auto& bridge : object.bridges) {
            registry.bindings.push_back({bridge, subject});
            if (!bridge.object_id.is_nil()) {
                push_unique_subject(registry.object_index[bridge.object_id], subject);
            }
            if (!bridge.external_key.empty()) {
                push_unique_subject(registry.external_index[bridge.external_key], subject);
            }
        }
    }
}

void append_workflow_revision_bridges(
    DerivedBridgeRegistry& registry,
    const std::unordered_map<RuntimeWorkflowId,
                             std::vector<RuntimeWorkflowRevisionRecord>,
                             TypedIdHash<RuntimeWorkflowIdTag>>& workflow_revisions) {
    for (const auto& [_, revisions] : workflow_revisions) {
        for (const auto& revision : revisions) {
            const auto subject = make_handle(
                RuntimeWorkspaceObjectKind::WorkflowRevision,
                revision.revision_id);
            registry.known_subjects.insert(normalize_subject(subject));
            for (const auto& bridge : revision.bridges) {
                registry.bindings.push_back({bridge, subject});
                if (!bridge.object_id.is_nil()) {
                    push_unique_subject(registry.object_index[bridge.object_id], subject);
                }
                if (!bridge.external_key.empty()) {
                    push_unique_subject(registry.external_index[bridge.external_key], subject);
                }
            }
        }
    }
}

void append_model_revision_bridges(
    DerivedBridgeRegistry& registry,
    const std::unordered_map<RuntimeModelId,
                             std::vector<RuntimeModelRevisionRecord>,
                             TypedIdHash<ModelArtifactIdTag>>& model_revisions) {
    for (const auto& [_, revisions] : model_revisions) {
        for (const auto& revision : revisions) {
            const auto subject = make_handle(
                RuntimeWorkspaceObjectKind::ModelRevision,
                revision.revision_id);
            registry.known_subjects.insert(normalize_subject(subject));
            for (const auto& bridge : revision.bridges) {
                registry.bindings.push_back({bridge, subject});
                if (!bridge.object_id.is_nil()) {
                    push_unique_subject(registry.object_index[bridge.object_id], subject);
                }
                if (!bridge.external_key.empty()) {
                    push_unique_subject(registry.external_index[bridge.external_key], subject);
                }
            }
        }
    }
}

void append_tensor_revision_bridges(
    DerivedBridgeRegistry& registry,
    const std::unordered_map<StableId,
                             std::vector<RuntimeTensorRevisionRecord>,
                             StableIdHash>& tensor_revisions) {
    for (const auto& [lineage_id, revisions] : tensor_revisions) {
        (void)lineage_id;
        for (const auto& revision : revisions) {
            const auto subject = make_handle(
                RuntimeWorkspaceObjectKind::TensorRevision,
                revision.revision_id);
            registry.known_subjects.insert(normalize_subject(subject));
            for (const auto& bridge : revision.bridges) {
                registry.bindings.push_back({bridge, subject});
                if (!bridge.object_id.is_nil()) {
                    push_unique_subject(registry.object_index[bridge.object_id], subject);
                }
                if (!bridge.external_key.empty()) {
                    push_unique_subject(registry.external_index[bridge.external_key], subject);
                }
            }
        }
    }
}

DerivedBridgeRegistry derive_declared_bridge_registry(
    const std::unordered_map<RuntimeModelId, RuntimeModelObject, TypedIdHash<ModelArtifactIdTag>>& models,
    const std::unordered_map<RuntimeModelId,
                             std::vector<RuntimeModelRevisionRecord>,
                             TypedIdHash<ModelArtifactIdTag>>& model_revisions,
    const std::unordered_map<RuntimeWorkflowId, RuntimeWorkflowObject, TypedIdHash<RuntimeWorkflowIdTag>>& workflows,
    const std::unordered_map<RuntimeWorkflowId,
                             std::vector<RuntimeWorkflowRevisionRecord>,
                             TypedIdHash<RuntimeWorkflowIdTag>>& workflow_revisions,
    const std::unordered_map<RuntimeTensorId, RuntimeTensorObject, TypedIdHash<TensorArtifactIdTag>>& tensors,
    const std::unordered_map<StableId,
                             std::vector<RuntimeTensorRevisionRecord>,
                             StableIdHash>& tensor_revisions,
    const std::unordered_map<RuntimeExecutionObjectId, RuntimeExecutionObject, TypedIdHash<RuntimeExecutionIdTag>>& executions,
    const std::unordered_map<RuntimeBatchRecordId, RuntimeBatchObject, TypedIdHash<RuntimeBatchRecordIdTag>>& batches,
    const std::unordered_map<RuntimeRecoveryCaseId, RuntimeRecoveryCase, TypedIdHash<RuntimeRecoveryIdTag>>& recoveries) {
    DerivedBridgeRegistry registry;
    append_declared_bridges(registry, models, RuntimeWorkspaceObjectKind::Model);
    append_model_revision_bridges(registry, model_revisions);
    append_declared_bridges(registry, workflows, RuntimeWorkspaceObjectKind::Workflow);
    append_workflow_revision_bridges(registry, workflow_revisions);
    append_declared_bridges(registry, tensors, RuntimeWorkspaceObjectKind::Tensor);
    append_tensor_revision_bridges(registry, tensor_revisions);
    append_declared_bridges(registry, executions, RuntimeWorkspaceObjectKind::Execution);
    append_declared_bridges(registry, batches, RuntimeWorkspaceObjectKind::Batch);
    append_declared_bridges(registry, recoveries, RuntimeWorkspaceObjectKind::Recovery);
    return registry;
}

std::string_view historical_bridge_drift_prefix(RuntimeWorkspaceObjectKind kind) {
    switch (kind) {
    case RuntimeWorkspaceObjectKind::ModelRevision:
        return "Historical model revision bridge drift detected: ";
    case RuntimeWorkspaceObjectKind::WorkflowRevision:
        return "Historical workflow revision bridge drift detected: ";
    case RuntimeWorkspaceObjectKind::TensorRevision:
        return "Historical tensor revision bridge drift detected: ";
    default:
        return {};
    }
}

Result<void> validate_bridge_binding_registry(const std::vector<RuntimeBridgeBindingView>& actual_bindings,
                                              const DerivedBridgeRegistry& expected_registry) {
    std::set<NormalizedBridgeBindingKey> actual_keys;
    std::map<NormalizedBridgeBindingKey, RuntimeBridgeBindingView> expected_bindings;
    for (const auto& binding : expected_registry.bindings) {
        expected_bindings.insert_or_assign(normalize_binding(binding), binding);
    }

    for (const auto& binding : actual_bindings) {
        if (!binding.bridge.is_valid()) {
            return Status::data_loss("Bridge binding registry contains incomplete entry for " +
                                         describe_binding(binding),
                                     std::string(kDomain));
        }

        const auto normalized_subject = normalize_subject(binding.subject);
        if (!expected_registry.known_subjects.contains(normalized_subject)) {
            return Status::data_loss("Bridge binding registry contains ghost subject '" +
                                         describe_subject_key(normalized_subject) + "' for " +
                                         describe_bridge(binding.bridge),
                                     std::string(kDomain));
        }

        const auto binding_key = normalize_binding(binding);
        if (!actual_keys.insert(binding_key).second) {
            return Status(StatusCode::AlreadyExists,
                          "Bridge binding registry contains duplicate entry for " +
                              describe_binding(binding),
                          std::string(kDomain));
        }

        if (!expected_bindings.contains(binding_key)) {
            const auto drift_prefix = historical_bridge_drift_prefix(binding.subject.kind);
            if (!drift_prefix.empty()) {
                return Status::data_loss(
                    std::string(drift_prefix) +
                        "bridge binding registry contains stale entry for " +
                        describe_binding(binding),
                    std::string(kDomain));
            }
            return Status::data_loss("Bridge binding registry contains extra entry for " +
                                         describe_binding(binding),
                                     std::string(kDomain));
        }
    }

    for (const auto& [binding_key, binding] : expected_bindings) {
        if (!actual_keys.contains(binding_key)) {
            const auto drift_prefix = historical_bridge_drift_prefix(binding.subject.kind);
            if (!drift_prefix.empty()) {
                return Status::data_loss(
                    std::string(drift_prefix) +
                        "bridge binding registry is missing entry for " +
                        describe_binding(binding),
                    std::string(kDomain));
            }
            return Status::data_loss("Bridge binding registry is missing entry for " +
                                         describe_binding(binding),
                                     std::string(kDomain));
        }
    }

    return {};
}

template <typename IndexMap, typename KeyFormatter>
Result<void> validate_bridge_subject_index(
    const IndexMap& actual_index,
    const IndexMap& expected_index,
    const std::set<NormalizedSubjectKey>& known_subjects,
    std::string_view label,
    KeyFormatter format_key) {
    for (const auto& [key, actual_subjects] : actual_index) {
        const auto expected_it = expected_index.find(key);
        if (expected_it == expected_index.end()) {
            return Status::data_loss("Bridge " + std::string(label) +
                                         " index contains extra key " + format_key(key),
                                     std::string(kDomain));
        }

        std::set<NormalizedSubjectKey> actual_subject_set;
        for (const auto& subject : actual_subjects) {
            const auto normalized_subject = normalize_subject(subject);
            if (!known_subjects.contains(normalized_subject)) {
                return Status::data_loss("Bridge " + std::string(label) +
                                             " index contains ghost subject '" +
                                             describe_subject_key(normalized_subject) +
                                             "' for key " + format_key(key),
                                         std::string(kDomain));
            }
            if (!actual_subject_set.insert(normalized_subject).second) {
                return Status(StatusCode::AlreadyExists,
                              "Bridge " + std::string(label) +
                                  " index contains duplicate subject '" +
                                  describe_subject_key(normalized_subject) +
                                  "' for key " + format_key(key),
                              std::string(kDomain));
            }
        }

        const auto expected_subject_set = make_subject_set(expected_it->second);
        if (actual_subject_set != expected_subject_set) {
            const auto missing_subjects = subtract_subject_sets(expected_subject_set, actual_subject_set);
            const auto extra_subjects = subtract_subject_sets(actual_subject_set, expected_subject_set);
            std::string message = "Bridge " + std::string(label) +
                " index subject set mismatch for key " + format_key(key);
            if (!missing_subjects.empty()) {
                message += "; missing [" + join_subject_keys(missing_subjects) + "]";
            }
            if (!extra_subjects.empty()) {
                message += "; extra [" + join_subject_keys(extra_subjects) + "]";
            }
            return Status::data_loss(std::move(message), std::string(kDomain));
        }
    }

    for (const auto& [key, _] : expected_index) {
        if (actual_index.find(key) == actual_index.end()) {
            return Status::data_loss("Bridge " + std::string(label) +
                                         " index is missing key " + format_key(key),
                                     std::string(kDomain));
        }
    }

    return {};
}

std::string_view subject_kind_name(RuntimeWorkspaceObjectKind kind) {
    switch (kind) {
    case RuntimeWorkspaceObjectKind::None:
        return "None";
    case RuntimeWorkspaceObjectKind::Model:
        return "Model";
    case RuntimeWorkspaceObjectKind::Workflow:
        return "Workflow";
    case RuntimeWorkspaceObjectKind::Tensor:
        return "Tensor";
    case RuntimeWorkspaceObjectKind::Execution:
        return "Execution";
    case RuntimeWorkspaceObjectKind::Batch:
        return "Batch";
    case RuntimeWorkspaceObjectKind::Recovery:
        return "Recovery";
    case RuntimeWorkspaceObjectKind::WorkflowRevision:
        return "WorkflowRevision";
    case RuntimeWorkspaceObjectKind::ModelRevision:
        return "ModelRevision";
    case RuntimeWorkspaceObjectKind::TensorRevision:
        return "TensorRevision";
    case RuntimeWorkspaceObjectKind::BackgroundTask:
        return "BackgroundTask";
    }
    return "Unknown";
}

std::string describe_subject_handle(const RuntimeWorkspaceObjectHandle& subject) {
    if (!subject.is_valid()) {
        return "workspace";
    }
    return std::string(subject_kind_name(subject.kind)) + " '" + subject.id.to_string() + "'";
}

Result<StableId> require_project_anchor(const node::ObjectLifecycleRoute& route,
                                        std::string_view subject) {
    if (!route.has_project_binding()) {
        return Status::failed_precondition(
            std::string(subject) + " is not bound to a project route",
            std::string(kDomain));
    }
    if (route.project.object_id.is_nil()) {
        return Status::failed_precondition(
            std::string(subject) + " project route is missing a project object id",
            std::string(kDomain));
    }
    return route.project.object_id;
}

Result<StableId> derive_subject_project_anchor(
    const RuntimeWorkspaceObjectHandle& subject,
    const std::unordered_map<RuntimeModelId, RuntimeModelObject, TypedIdHash<ModelArtifactIdTag>>& models,
    const std::unordered_map<RuntimeModelId,
                             std::vector<RuntimeModelRevisionRecord>,
                             TypedIdHash<ModelArtifactIdTag>>& model_revisions,
    const std::unordered_map<RuntimeWorkflowId, RuntimeWorkflowObject, TypedIdHash<RuntimeWorkflowIdTag>>& workflows,
    const std::unordered_map<RuntimeWorkflowId,
                             std::vector<RuntimeWorkflowRevisionRecord>,
                             TypedIdHash<RuntimeWorkflowIdTag>>& workflow_revisions,
    const std::unordered_map<RuntimeTensorId, RuntimeTensorObject, TypedIdHash<TensorArtifactIdTag>>& tensors,
    const std::unordered_map<RuntimeExecutionObjectId, RuntimeExecutionObject, TypedIdHash<RuntimeExecutionIdTag>>& executions,
    const std::unordered_map<RuntimeBatchRecordId, RuntimeBatchObject, TypedIdHash<RuntimeBatchRecordIdTag>>& batches,
    const std::unordered_map<RuntimeRecoveryCaseId, RuntimeRecoveryCase, TypedIdHash<RuntimeRecoveryIdTag>>& recoveries) {
    const auto subject_label = describe_subject_handle(subject);

    switch (subject.kind) {
    case RuntimeWorkspaceObjectKind::Model: {
        const auto it = models.find(RuntimeModelId(subject.id));
        if (it == models.end()) {
            return Status::data_loss("Bridge subject " + subject_label + " is missing its model object",
                                     std::string(kDomain));
        }
        return require_project_anchor(it->second.route, subject_label);
    }
    case RuntimeWorkspaceObjectKind::ModelRevision: {
        for (const auto& [model_id, revisions] : model_revisions) {
            (void)model_id;
            const auto revision_it = std::find_if(
                revisions.begin(),
                revisions.end(),
                [&subject](const RuntimeModelRevisionRecord& revision) {
                    return revision.revision_id == subject.id;
                });
            if (revision_it != revisions.end()) {
                return require_project_anchor(revision_it->route, subject_label);
            }
        }
        return Status::data_loss(
            "Bridge subject " + subject_label + " is missing its model revision",
            std::string(kDomain));
    }
    case RuntimeWorkspaceObjectKind::Workflow: {
        const auto it = workflows.find(RuntimeWorkflowId(subject.id));
        if (it == workflows.end()) {
            return Status::data_loss("Bridge subject " + subject_label + " is missing its workflow object",
                                     std::string(kDomain));
        }
        return require_project_anchor(it->second.route, subject_label);
    }
    case RuntimeWorkspaceObjectKind::WorkflowRevision: {
        for (const auto& [workflow_id, revisions] : workflow_revisions) {
            (void)workflow_id;
            const auto revision_it = std::find_if(
                revisions.begin(),
                revisions.end(),
                [&subject](const RuntimeWorkflowRevisionRecord& revision) {
                    return revision.revision_id == subject.id;
                });
            if (revision_it != revisions.end()) {
                return require_project_anchor(revision_it->route, subject_label);
            }
        }
        return Status::data_loss(
            "Bridge subject " + subject_label + " is missing its workflow revision",
            std::string(kDomain));
    }
    case RuntimeWorkspaceObjectKind::Tensor: {
        const auto it = tensors.find(RuntimeTensorId(subject.id));
        if (it == tensors.end()) {
            return Status::data_loss("Bridge subject " + subject_label + " is missing its tensor object",
                                     std::string(kDomain));
        }
        return require_project_anchor(it->second.route, subject_label);
    }
    case RuntimeWorkspaceObjectKind::Execution: {
        const auto it = executions.find(RuntimeExecutionObjectId(subject.id));
        if (it == executions.end()) {
            return Status::data_loss("Bridge subject " + subject_label + " is missing its execution object",
                                     std::string(kDomain));
        }
        return require_project_anchor(it->second.route, subject_label);
    }
    case RuntimeWorkspaceObjectKind::Batch: {
        const auto it = batches.find(RuntimeBatchRecordId(subject.id));
        if (it == batches.end()) {
            return Status::data_loss("Bridge subject " + subject_label + " is missing its batch object",
                                     std::string(kDomain));
        }
        return require_project_anchor(it->second.route, subject_label);
    }
    case RuntimeWorkspaceObjectKind::Recovery: {
        const auto recovery_it = recoveries.find(RuntimeRecoveryCaseId(subject.id));
        if (recovery_it == recoveries.end()) {
            return Status::data_loss("Bridge subject " + subject_label + " is missing its recovery case",
                                     std::string(kDomain));
        }
        const auto& recovery = recovery_it->second;
        if (!recovery.execution_id.is_nil()) {
            const auto execution_it = executions.find(recovery.execution_id);
            if (execution_it == executions.end()) {
                return Status::data_loss(
                    "Bridge subject " + subject_label +
                        " references a missing recovery source execution",
                    std::string(kDomain));
            }
            return require_project_anchor(
                execution_it->second.route,
                subject_label + " via recovery source execution");
        }
        if (!recovery.workflow_id.is_nil()) {
            const auto workflow_it = workflows.find(recovery.workflow_id);
            if (workflow_it == workflows.end()) {
                return Status::data_loss(
                    "Bridge subject " + subject_label + " references a missing recovery workflow",
                    std::string(kDomain));
            }
            return require_project_anchor(
                workflow_it->second.route,
                subject_label + " via recovery workflow");
        }
        return Status::failed_precondition(
            "Bridge subject " + subject_label +
                " cannot derive a project route because recovery references are empty",
            std::string(kDomain));
    }
    case RuntimeWorkspaceObjectKind::None:
        break;
    }

    return Status::invalid_argument("Bridge subject " + subject_label + " has an unsupported kind",
                                    std::string(kDomain));
}

} // namespace

bool RuntimeWorkspaceObjectHandle::is_valid() const {
    return kind != RuntimeWorkspaceObjectKind::None && !id.is_nil();
}

std::string_view bridge_kind_identity_label(RuntimeBridgeKind kind) {
    switch (kind) {
    case RuntimeBridgeKind::Generic:
        return "generic";
    case RuntimeBridgeKind::ImageDocument:
        return "image_document";
    case RuntimeBridgeKind::AudioObject:
        return "audio_object";
    case RuntimeBridgeKind::VideoObject:
        return "video_object";
    case RuntimeBridgeKind::TimelineNode:
        return "timeline_node";
    case RuntimeBridgeKind::TimelineClip:
        return "timeline_clip";
    case RuntimeBridgeKind::DeliveryPackage:
        return "delivery_package";
    case RuntimeBridgeKind::Project:
        return "project";
    case RuntimeBridgeKind::HistoryRecord:
        return "history_record";
    }
    return "unknown";
}

RuntimeBridgeRef make_object_bridge_ref(
    RuntimeBridgeKind kind,
    std::string core_route,
    std::string type_name,
    const StableId& object_id,
    std::string display_name,
    std::unordered_map<std::string, std::string> metadata) {
    RuntimeBridgeRef bridge;
    bridge.kind = kind;
    bridge.object_id = object_id;
    bridge.core_route = std::move(core_route);
    bridge.type_name = std::move(type_name);
    bridge.display_name = std::move(display_name);
    bridge.metadata = std::move(metadata);
    return bridge;
}

RuntimeBridgeRef make_external_bridge_ref(
    RuntimeBridgeKind kind,
    std::string core_route,
    std::string type_name,
    std::string external_key,
    std::string display_name,
    std::unordered_map<std::string, std::string> metadata) {
    RuntimeBridgeRef bridge;
    bridge.kind = kind;
    bridge.core_route = std::move(core_route);
    bridge.type_name = std::move(type_name);
    bridge.display_name = std::move(display_name);
    bridge.external_key = std::move(external_key);
    bridge.metadata = std::move(metadata);
    return bridge;
}

bool RuntimeBridgeRef::is_valid() const {
    return !core_route.empty() && !type_name.empty() &&
        (has_object_identity() || has_external_identity());
}

std::string RuntimeBridgeRef::identity_key() const {
    const std::string prefix(bridge_kind_identity_label(kind));
    if (has_object_identity()) {
        return prefix + "|object:" + object_id.to_string();
    }
    if (has_external_identity()) {
        return prefix + "|external:" + external_key;
    }
    return {};
}

std::string RuntimeBridgeRef::dedupe_key() const {
    const std::string identity = identity_key();
    if (!identity.empty()) {
        return identity + "|" + core_route;
    }
    return std::string(bridge_kind_identity_label(kind)) + "|route:" + core_route;
}

std::string RuntimeBridgeRef::describe_identity() const {
    if (has_object_identity() && has_external_identity()) {
        return "object_id '" + object_id.to_string() + "' external_key '" + external_key + "'";
    }
    if (has_object_identity()) {
        return "object_id '" + object_id.to_string() + "'";
    }
    if (has_external_identity()) {
        return "external_key '" + external_key + "'";
    }
    return "missing bridge identity";
}

Result<void> RuntimeTensorContract::validate(const TensorArtifactDescriptor& descriptor) const {
    if (!name.empty() && descriptor.name != name) {
        return Status::failed_precondition(
            "Tensor contract name mismatch for '" + name + "'",
            std::string(kDomain));
    }

    if (validate_dtype && descriptor.dtype != dtype) {
        return Status::failed_precondition(
            "Tensor contract dtype mismatch for '" + name + "'",
            std::string(kDomain));
    }

    if (!shape.empty()) {
        if (descriptor.shape.size() != shape.size()) {
            return Status::failed_precondition(
                "Tensor contract rank mismatch for '" + name + "'",
                std::string(kDomain));
        }
        for (size_t i = 0; i < shape.size(); ++i) {
            if (shape[i] > 0 && descriptor.shape[i] != shape[i]) {
                return Status::failed_precondition(
                    "Tensor contract shape mismatch for '" + name + "'",
                    std::string(kDomain));
            }
        }
    }

    return {};
}

bool RuntimeBatchHandoff::is_valid() const {
    return !batch_id.is_nil() &&
           schema_version.major > 0 &&
           !source_workspace_id.is_nil() &&
           !source_project_id.is_nil() &&
           request_count > 0 &&
           created_at_us > 0 &&
           !payload_checksum.empty() &&
           !payload.empty();
}

RuntimeWorkspace::RuntimeWorkspace(RuntimePolicy policy,
                                   RuntimeGovernanceRules governance)
    : workspace_id_(RuntimeWorkspaceId::generate())
    , governance_(std::move(governance))
    , runtime_(std::move(policy)) {
    connect_runtime_signals();
    connect_background_queue_signals();
}

RuntimeWorkspace::~RuntimeWorkspace() {
    disconnect_background_queue_signals();
    disconnect_runtime_signals();
}

void RuntimeWorkspace::connect_runtime_signals() {
    runtime_audit_connection_ = runtime_.audit_emitted.connect(
        [this](const RuntimeAuditEntry& entry) { handle_runtime_audit(entry); });
    runtime_execution_connection_ = runtime_.execution_finished.connect(
        [this](const RuntimeExecutionRecord& record) { handle_runtime_execution_finished(record); });
    runtime_batch_connection_ = runtime_.batch_updated.connect(
        [this](const RuntimeBatchJob& batch) { handle_runtime_batch_updated(batch); });
}

void RuntimeWorkspace::disconnect_runtime_signals() {
    if (runtime_audit_connection_ != 0) {
        runtime_.audit_emitted.disconnect(runtime_audit_connection_);
        runtime_audit_connection_ = 0;
    }
    if (runtime_execution_connection_ != 0) {
        runtime_.execution_finished.disconnect(runtime_execution_connection_);
        runtime_execution_connection_ = 0;
    }
    if (runtime_batch_connection_ != 0) {
        runtime_.batch_updated.disconnect(runtime_batch_connection_);
        runtime_batch_connection_ = 0;
    }
}

void RuntimeWorkspace::connect_background_queue_signals() {
    background_started_connection_ = background_queue_.on_task_started.connect(
        [this](const automation::AutoTaskPtr& task) { handle_background_task_started(task); });
    background_completed_connection_ = background_queue_.on_task_completed.connect(
        [this](const automation::AutoTaskPtr& task) { handle_background_task_completed(task); });
    background_failed_connection_ = background_queue_.on_task_failed.connect(
        [this](const automation::AutoTaskPtr& task) { handle_background_task_failed(task); });
}

void RuntimeWorkspace::disconnect_background_queue_signals() {
    if (background_started_connection_ != 0) {
        background_queue_.on_task_started.disconnect(background_started_connection_);
        background_started_connection_ = 0;
    }
    if (background_completed_connection_ != 0) {
        background_queue_.on_task_completed.disconnect(background_completed_connection_);
        background_completed_connection_ = 0;
    }
    if (background_failed_connection_ != 0) {
        background_queue_.on_task_failed.disconnect(background_failed_connection_);
        background_failed_connection_ = 0;
    }
}

Result<void> RuntimeWorkspace::ensure_project_identity() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (project_id_.is_nil()) {
        project_id_ = ProjectId::generate();
    }
    if (project_name_.empty()) {
        project_name_ = "AI Runtime Workspace";
    }
    return {};
}

node::ObjectLifecycleRoute RuntimeWorkspace::normalize_route(node::ObjectLifecycleRoute route) const {
    if (!project_id_.is_nil() && !route.project.is_valid()) {
        route.project.kind = node::ObjectKind::Project;
        route.project.object_id = project_id_.raw();
        route.project.interface_name = "core.project";
        route.project.external_locator = project_name_;
    }
    return route;
}

Result<node::ObjectLifecycleRoute> RuntimeWorkspace::validate_and_normalize_route(
    node::ObjectLifecycleRoute route,
    const node::ObjectLifecycleRoute* fallback) const {
    if (fallback != nullptr) {
        route = route.inherit_missing(*fallback);
    }
    route = normalize_route(std::move(route));
    auto validation = route.validate();
    if (!validation.ok()) {
        return validation.error().with_context("runtime lifecycle route");
    }
    if (governance_.require_project_binding &&
        !project_id_.is_nil() &&
        route.has_project_binding() &&
        route.project.object_id != project_id_.raw()) {
        return Status::failed_precondition(
            "Runtime lifecycle route project binding does not match the runtime workspace project",
            std::string(kDomain));
    }
    return route;
}

Result<void> RuntimeWorkspace::validate_lifecycle_state(
    const RuntimeLifecycleState& lifecycle) const {
    return validate_lifecycle_state_value(lifecycle);
}

Result<void> RuntimeWorkspace::validate_bridges(const std::vector<RuntimeBridgeRef>& bridges) const {
    std::set<std::string> keys;
    for (const auto& bridge : bridges) {
        if (!bridge.is_valid()) {
            return Status::invalid_argument(
                "Bridge reference is incomplete for route '" + bridge.core_route + "'",
                std::string(kDomain));
        }
        const std::string key = bridge.dedupe_key();
        if (!keys.insert(key).second) {
            return Status(
                StatusCode::AlreadyExists,
                "Duplicate bridge reference detected for route '" + bridge.core_route +
                    "' and " + bridge.describe_identity(),
                std::string(kDomain));
        }
    }
    return {};
}

Result<void> RuntimeWorkspace::validate_workflow_contracts(const RuntimeWorkflowObject& workflow,
                                                           const std::vector<RuntimeInputBinding>& inputs) const {
    if (!governance_.require_contract_validation) {
        return {};
    }

    std::unordered_map<std::string, TensorArtifactDescriptor> descriptors;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& binding : inputs) {
            if (!descriptors.emplace(binding.name, TensorArtifactDescriptor{}).second) {
                return Status(
                    StatusCode::AlreadyExists,
                    "Duplicate workflow input binding '" + binding.name + "'",
                    std::string(kDomain));
            }
            auto tensor_it = tensors_.find(binding.tensor_id);
            if (tensor_it == tensors_.end()) {
                return Status::not_found(
                    "Input tensor is not registered in the runtime workspace: " + binding.tensor_id.to_string(),
                    std::string(kDomain));
            }
            descriptors.at(binding.name) = tensor_it->second.artifact.descriptor;
        }
    }

    return validate_contract_descriptors(workflow.input_contracts,
                                         descriptors,
                                         "input",
                                         kDomain);
}

RuntimeModelRevisionRecord RuntimeWorkspace::make_model_revision_record(
    const RuntimeModelObject& object,
    std::string actor,
    std::string summary) const {
    RuntimeModelRevisionRecord record;
    record.model_id = object.id;
    record.artifact = object.artifact;
    record.display_name = object.display_name;
    record.version = object.version;
    record.route = object.route;
    record.lifecycle = object.lifecycle;
    record.bridges = object.bridges;
    record.metadata = object.metadata;
    record.recorded_at_us = object.lifecycle.updated_at_us == 0
        ? now_us()
        : object.lifecycle.updated_at_us;
    record.actor = std::move(actor);
    record.summary = std::move(summary);
    return record;
}

RuntimeWorkflowRevisionRecord RuntimeWorkspace::make_workflow_revision_record(
    const RuntimeWorkflowObject& object,
    const RuntimeModelObject& model,
    std::string actor,
    std::string summary) const {
    RuntimeWorkflowRevisionRecord record;
    record.workflow_id = object.id;
    record.model_id = object.model_id;
    record.model_version_id = model.version.version_id;
    record.name = object.name;
    record.description = object.description;
    record.version = object.version;
    record.route = object.route;
    record.lifecycle = object.lifecycle;
    record.bridges = object.bridges;
    record.input_contracts = object.input_contracts;
    record.output_contracts = object.output_contracts;
    record.metadata = object.metadata;
    record.recorded_at_us = object.lifecycle.updated_at_us == 0
        ? now_us()
        : object.lifecycle.updated_at_us;
    record.actor = std::move(actor);
    record.summary = std::move(summary);
    return record;
}

RuntimeTensorRevisionRecord RuntimeWorkspace::make_tensor_revision_record(
    const RuntimeTensorObject& object,
    std::string actor,
    std::string summary) const {
    RuntimeTensorRevisionRecord record;
    record.tensor_id = object.id;
    record.artifact = object.artifact;
    record.workflow_id = object.workflow_id;
    record.execution_id = object.execution_id;
    record.version = object.version;
    record.route = object.route;
    record.lifecycle = object.lifecycle;
    record.bridges = object.bridges;
    record.metadata = object.metadata;
    record.recorded_at_us = object.lifecycle.updated_at_us == 0
        ? now_us()
        : object.lifecycle.updated_at_us;
    record.actor = std::move(actor);
    record.summary = std::move(summary);
    return record;
}

RuntimeBackgroundTaskRecord RuntimeWorkspace::make_background_task_record(
    RuntimeBackgroundTaskKind kind,
    RuntimeWorkspaceObjectHandle subject,
    std::string name,
    std::string actor,
    std::string summary,
    std::unordered_map<std::string, std::string> metadata) const {
    RuntimeBackgroundTaskRecord record;
    record.id = RuntimeBackgroundTaskId::generate();
    record.kind = kind;
    record.subject = subject;
    record.name = std::move(name);
    record.actor = std::move(actor);
    record.summary = std::move(summary);
    record.created_at_us = now_us();
    record.metadata = std::move(metadata);
    return record;
}

void RuntimeWorkspace::rebuild_bridge_bindings_locked() {
    auto registry = derive_declared_bridge_registry(
        models_,
        model_revisions_,
        workflows_,
        workflow_revisions_,
        tensors_,
        tensor_revisions_,
        executions_,
        batches_,
        recoveries_);
    bridge_bindings_ = std::move(registry.bindings);
    bridge_object_index_ = std::move(registry.object_index);
    bridge_external_index_ = std::move(registry.external_index);
}

RuntimeWorkspaceAuditId RuntimeWorkspace::emit_workspace_audit(
    RuntimeWorkspaceObjectHandle subject,
    RuntimeSeverity severity,
    std::string category,
    std::string action,
    std::string message,
    std::unordered_map<std::string, std::string> attributes) {
    RuntimeWorkspaceAuditRecord record;
    record.id = RuntimeWorkspaceAuditId::generate();
    record.subject = subject;
    record.severity = severity;
    record.category = std::move(category);
    record.action = std::move(action);
    record.message = std::move(message);
    record.timestamp_us = now_us();
    record.attributes = std::move(attributes);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        audits_.push_back(record);
    }

    if (governance_.mirror_security_audit) {
        security::AuditEvent event;
        event.timestamp = record.timestamp_us;
        switch (record.severity) {
        case RuntimeSeverity::Info:
            event.severity = security::AuditEvent::Severity::Info;
            break;
        case RuntimeSeverity::Warning:
            event.severity = security::AuditEvent::Severity::Warning;
            break;
        case RuntimeSeverity::Error:
            event.severity = security::AuditEvent::Severity::Error;
            break;
        }
        event.category = "ml.workspace";
        event.action = record.category + "." + record.action;
        event.subject = stringify_subject(record.subject);
        event.object = record.message;
        event.detail = record.message;
        event.allowed = record.severity != RuntimeSeverity::Error;
        security::AuditLog::instance().log(std::move(event));
    }

    audit_emitted.emit(record);
    return record.id;
}

void RuntimeWorkspace::set_project_identity(ProjectId project_id, std::string project_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    project_id_ = project_id.is_nil() ? ProjectId::generate() : project_id;
    project_name_ = std::move(project_name);
    if (project_name_.empty()) {
        project_name_ = "AI Runtime Workspace";
    }
}

void RuntimeWorkspace::set_governance(RuntimeGovernanceRules governance) {
    std::lock_guard<std::mutex> lock(mutex_);
    governance_ = std::move(governance);
}

void RuntimeWorkspace::clear() {
    runtime_.clear();
    std::lock_guard<std::mutex> lock(mutex_);
    models_.clear();
    model_revisions_.clear();
    runtime_name_index_.clear();
    workflows_.clear();
    workflow_revisions_.clear();
    workflow_name_index_.clear();
    tensors_.clear();
    tensor_revisions_.clear();
    executions_.clear();
    batches_.clear();
    runtime_batch_index_.clear();
    recoveries_.clear();
    background_tasks_.clear();
    audits_.clear();
    pending_executions_.clear();
    background_task_handles_.clear();
    bridge_bindings_.clear();
    bridge_object_index_.clear();
    bridge_external_index_.clear();
    background_queue_.clear();
}

Result<RuntimeModelId> RuntimeWorkspace::register_model(const RuntimeModelRegistration& registration,
                                                        ModelPtr model,
                                                        const TensorStore* weights) {
    HOLA_TRY(ensure_project_identity());
    HOLA_TRY(validate_bridges(registration.bridges));
    RuntimeLifecycleState lifecycle;
    lifecycle.approval_state = registration.approval_state;
    lifecycle.delivery_state = registration.delivery_state;
    HOLA_TRY(validate_lifecycle_state(lifecycle));
    auto route_result = validate_and_normalize_route(registration.route);
    if (!route_result.ok()) {
        return route_result.error();
    }

    ModelArtifact artifact;
    artifact.runtime_name = registration.runtime_name;
    if (model) {
        artifact.info = model->info();
    }

    auto model_id_result = runtime_.register_model(std::move(artifact), std::move(model), weights);
    if (!model_id_result.ok()) {
        return model_id_result.error();
    }

    const auto model_id = model_id_result.value();
    const auto* registered = runtime_.find_model(model_id);
    if (registered == nullptr) {
        return Status::internal("Registered model artifact disappeared from runtime", std::string(kDomain));
    }

    RuntimeModelObject snapshot;
    RuntimeModelRevisionRecord revision_snapshot;
    const i64 timestamp = now_us();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        RuntimeModelObject& object = models_[model_id];
        const std::string previous_runtime_name = object.artifact.runtime_name;
        if (object.id.is_nil()) {
            object.id = model_id;
            object.version = make_object_version(model_id.raw(), registered->runtime_name);
            object.lifecycle.created_at_us = timestamp;
        } else {
            object.archived_versions.push_back(object.version);
            object.version = node::make_next_version(object.version, "registration");
            object.version.lineage_id = model_id.raw();
        }

        object.artifact = *registered;
        object.display_name = registration.display_name.empty()
            ? (registered->info.name.empty() ? registered->runtime_name : registered->info.name)
            : registration.display_name;
        object.route = route_result.value();
        object.lifecycle.approval_state = registration.approval_state;
        object.lifecycle.delivery_state = registration.delivery_state;
        object.lifecycle.updated_at_us = timestamp;
        object.bridges = registration.bridges;
        object.metadata = registration.metadata;
        if (!previous_runtime_name.empty() && previous_runtime_name != registered->runtime_name) {
            runtime_name_index_.erase(previous_runtime_name);
        }
        runtime_name_index_[registered->runtime_name] = model_id;
        auto revision = make_model_revision_record(object, registration.actor, registration.summary);
        model_revisions_[model_id].push_back(revision);
        revision_snapshot = revision;
        rebuild_bridge_bindings_locked();
        snapshot = object;
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Model, model_id.raw()),
                         RuntimeSeverity::Info,
                         "model",
                         "registered",
                         "Registered model artifact '" + registered->runtime_name + "'",
                         {{"model_id", model_id.to_string()},
                          {"version_id", snapshot.version.version_id.to_string()},
                          {"revision_id", revision_snapshot.revision_id.to_string()},
                          {"actor", registration.actor},
                          {"summary", registration.summary}});
    return snapshot.id;
}

Result<void> RuntimeWorkspace::reattach_model(RuntimeModelId id,
                                              ModelPtr model,
                                              const TensorStore* weights,
                                              std::string actor,
                                              std::string summary) {
    if (!model) {
        return Status::invalid_argument("Live model reattach requires a model instance",
                                        std::string(kDomain));
    }

    RuntimeModelObject snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = models_.find(id);
        if (it == models_.end()) {
            return Status::not_found("Runtime model object was not found", std::string(kDomain));
        }
        snapshot = it->second;
    }

    auto attached = runtime_.register_model(snapshot.artifact, std::move(model), weights);
    if (!attached.ok()) {
        return attached.error().with_context("runtime workspace live model reattach");
    }
    if (attached.value() != id) {
        return Status::data_loss("Live model reattach changed the formal model artifact id",
                                 std::string(kDomain));
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Model, id.raw()),
                         RuntimeSeverity::Info,
                         "model",
                         "reattached_live_model",
                         "Reattached live model instance for '" +
                             runtime_model_label(snapshot) + "'",
                         {{"model_id", id.to_string()},
                          {"runtime_name", snapshot.artifact.runtime_name},
                          {"actor", actor},
                          {"summary", summary}});
    return {};
}

Result<void> RuntimeWorkspace::reattach_model(std::string_view runtime_name,
                                              ModelPtr model,
                                              const TensorStore* weights,
                                              std::string actor,
                                              std::string summary) {
    RuntimeModelId id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = runtime_name_index_.find(std::string(runtime_name));
        if (it == runtime_name_index_.end()) {
            return Status::not_found("Runtime model object was not found: " +
                                         std::string(runtime_name),
                                     std::string(kDomain));
        }
        id = it->second;
    }
    return reattach_model(id,
                          std::move(model),
                          weights,
                          std::move(actor),
                          std::move(summary));
}

Result<void> RuntimeWorkspace::update_model_lifecycle(RuntimeModelId id,
                                                      const RuntimeLifecycleUpdate& update) {
    RuntimeLifecycleState lifecycle;
    lifecycle.approval_state = update.approval_state;
    lifecycle.delivery_state = update.delivery_state;
    HOLA_TRY(validate_lifecycle_state(lifecycle));

    RuntimeModelRevisionRecord revision_snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = models_.find(id);
        if (it == models_.end()) {
            return Status::not_found("Model object not found", std::string(kDomain));
        }

        RuntimeModelObject& object = it->second;
        if (object.lifecycle.approval_state == update.approval_state &&
            object.lifecycle.delivery_state == update.delivery_state) {
            return {};
        }

        object.archived_versions.push_back(object.version);
        object.version = node::make_next_version(
            object.version,
            update.summary.empty() ? "lifecycle_update" : update.summary);
        object.version.lineage_id = id.raw();
        object.lifecycle.approval_state = update.approval_state;
        object.lifecycle.delivery_state = update.delivery_state;
        object.lifecycle.updated_at_us = now_us();
        auto revision = make_model_revision_record(object, update.actor, update.summary);
        model_revisions_[id].push_back(revision);
        revision_snapshot = revision;
        rebuild_bridge_bindings_locked();
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Model, id.raw()),
                         RuntimeSeverity::Info,
                         "model",
                         "lifecycle_updated",
                         "Updated model lifecycle state",
                         {{"model_id", id.to_string()},
                          {"version_id", revision_snapshot.version.version_id.to_string()},
                          {"revision_id", revision_snapshot.revision_id.to_string()},
                          {"actor", update.actor},
                          {"summary", update.summary}});
    return {};
}

Result<RuntimeWorkflowId> RuntimeWorkspace::create_workflow(const RuntimeWorkflowCreateInfo& info) {
    HOLA_TRY(ensure_project_identity());

    if (info.name.empty()) {
        return Status::invalid_argument("Workflow requires a name", std::string(kDomain));
    }

    auto model_snapshot = find_model(info.model_id);
    if (!model_snapshot.has_value()) {
        return Status::not_found("Workflow model was not registered", std::string(kDomain));
    }

    HOLA_TRY(validate_bridges(info.bridges));
    RuntimeLifecycleState lifecycle;
    lifecycle.approval_state = info.approval_state;
    lifecycle.delivery_state = info.delivery_state;
    HOLA_TRY(validate_lifecycle_state(lifecycle));
    auto route_result = validate_and_normalize_route(info.route);
    if (!route_result.ok()) {
        return route_result.error();
    }

    std::vector<RuntimeTensorContract> input_contracts = info.input_contracts.empty()
        ? derive_input_contracts(model_snapshot->artifact)
        : info.input_contracts;
    std::vector<RuntimeTensorContract> output_contracts = info.output_contracts.empty()
        ? derive_output_contracts(model_snapshot->artifact)
        : info.output_contracts;

    HOLA_TRY(validate_unique_contract_names(input_contracts, "input"));
    HOLA_TRY(validate_unique_contract_names(output_contracts, "output"));

    RuntimeWorkflowObject snapshot;
    RuntimeWorkflowRevisionRecord revision_snapshot;
    const RuntimeWorkflowId workflow_id = RuntimeWorkflowId::generate();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (workflow_name_index_.contains(info.name)) {
            return Status(
                StatusCode::AlreadyExists,
                "Workflow name already exists: " + info.name,
                std::string(kDomain));
        }

        RuntimeWorkflowObject object;
        object.id = workflow_id;
        object.model_id = info.model_id;
        object.name = info.name;
        object.description = info.description;
        object.version = make_object_version(workflow_id.raw(), info.name);
        object.route = route_result.value();
        object.lifecycle.approval_state = info.approval_state;
        object.lifecycle.delivery_state = info.delivery_state;
        object.lifecycle.created_at_us = now_us();
        object.lifecycle.updated_at_us = object.lifecycle.created_at_us;
        object.bridges = info.bridges;
        object.input_contracts = std::move(input_contracts);
        object.output_contracts = std::move(output_contracts);
        object.metadata = info.metadata;

        workflows_.emplace(workflow_id, object);
        workflow_name_index_[info.name] = workflow_id;
        auto model_it = models_.find(info.model_id);
        if (model_it == models_.end()) {
            return Status::data_loss("Workflow model disappeared during creation", std::string(kDomain));
        }
        model_it->second.workflow_ids.push_back(workflow_id);
        auto revision = make_workflow_revision_record(
            object,
            model_it->second,
            info.actor,
            info.summary);
        workflow_revisions_[workflow_id].push_back(revision);
        revision_snapshot = revision;
        rebuild_bridge_bindings_locked();
        snapshot = object;
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Workflow, workflow_id.raw()),
                         RuntimeSeverity::Info,
                         "workflow",
                         "created",
                         "Created workflow '" + info.name + "'",
                         {{"workflow_id", workflow_id.to_string()},
                          {"version_id", snapshot.version.version_id.to_string()},
                          {"revision_id", revision_snapshot.revision_id.to_string()},
                          {"model_id", info.model_id.to_string()},
                          {"actor", info.actor},
                          {"summary", info.summary}});
    return snapshot.id;
}

Result<void> RuntimeWorkspace::revise_workflow(RuntimeWorkflowId id,
                                               const RuntimeWorkflowCreateInfo& info) {
    HOLA_TRY(ensure_project_identity());
    HOLA_TRY(validate_bridges(info.bridges));
    RuntimeLifecycleState lifecycle;
    lifecycle.approval_state = info.approval_state;
    lifecycle.delivery_state = info.delivery_state;
    HOLA_TRY(validate_lifecycle_state(lifecycle));
    auto route_result = validate_and_normalize_route(info.route);
    if (!route_result.ok()) {
        return route_result.error();
    }

    RuntimeWorkflowObject snapshot;
    RuntimeWorkflowRevisionRecord revision_snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = workflows_.find(id);
        if (it == workflows_.end()) {
            return Status::not_found("Workflow not found", std::string(kDomain));
        }

        if (info.name.empty()) {
            return Status::invalid_argument("Workflow revision requires a name", std::string(kDomain));
        }

        auto name_it = workflow_name_index_.find(info.name);
        if (name_it != workflow_name_index_.end() && name_it->second != id) {
            return Status(
                StatusCode::AlreadyExists,
                "Workflow name already exists: " + info.name,
                std::string(kDomain));
        }

        auto model_it = models_.find(info.model_id);
        if (model_it == models_.end()) {
            return Status::not_found("Workflow model was not registered", std::string(kDomain));
        }

        auto input_contracts = info.input_contracts.empty()
            ? derive_input_contracts(model_it->second.artifact)
            : info.input_contracts;
        auto output_contracts = info.output_contracts.empty()
            ? derive_output_contracts(model_it->second.artifact)
            : info.output_contracts;
        HOLA_TRY(validate_unique_contract_names(input_contracts, "input"));
        HOLA_TRY(validate_unique_contract_names(output_contracts, "output"));

        RuntimeWorkflowObject& object = it->second;
        const auto previous_model_id = object.model_id;
        workflow_name_index_.erase(object.name);
        object.archived_versions.push_back(object.version);
        object.version = node::make_next_version(object.version, info.name);
        object.version.lineage_id = id.raw();
        object.model_id = info.model_id;
        object.name = info.name;
        object.description = info.description;
        object.route = route_result.value();
        object.lifecycle.approval_state = info.approval_state;
        object.lifecycle.delivery_state = info.delivery_state;
        object.lifecycle.updated_at_us = now_us();
        object.bridges = info.bridges;
        object.input_contracts = std::move(input_contracts);
        object.output_contracts = std::move(output_contracts);
        object.metadata = info.metadata;
        std::set<std::string> retained_outputs;
        for (const auto& contract : object.output_contracts) {
            retained_outputs.insert(contract.name);
        }
        for (auto head_it = object.output_heads.begin(); head_it != object.output_heads.end();) {
            if (!retained_outputs.contains(head_it->first)) {
                head_it = object.output_heads.erase(head_it);
            } else {
                ++head_it;
            }
        }
        workflow_name_index_[object.name] = id;
        if (previous_model_id != object.model_id) {
            auto previous_model_it = models_.find(previous_model_id);
            if (previous_model_it != models_.end()) {
                auto& previous_ids = previous_model_it->second.workflow_ids;
                previous_ids.erase(
                    std::remove(previous_ids.begin(), previous_ids.end(), id),
                    previous_ids.end());
            }
            model_it->second.workflow_ids.push_back(id);
        }
        auto revision = make_workflow_revision_record(
            object,
            model_it->second,
            info.actor,
            info.summary);
        workflow_revisions_[id].push_back(revision);
        revision_snapshot = revision;
        rebuild_bridge_bindings_locked();
        snapshot = object;
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Workflow, id.raw()),
                         RuntimeSeverity::Info,
                         "workflow",
                         "revised",
                         "Revised workflow '" + info.name + "'",
                         {{"workflow_id", id.to_string()},
                          {"version_id", snapshot.version.version_id.to_string()},
                          {"revision_id", revision_snapshot.revision_id.to_string()},
                          {"actor", info.actor},
                          {"summary", info.summary}});
    return {};
}

Result<void> RuntimeWorkspace::update_workflow_lifecycle(RuntimeWorkflowId id,
                                                         const RuntimeLifecycleUpdate& update) {
    RuntimeLifecycleState lifecycle;
    lifecycle.approval_state = update.approval_state;
    lifecycle.delivery_state = update.delivery_state;
    HOLA_TRY(validate_lifecycle_state(lifecycle));

    RuntimeWorkflowRevisionRecord revision_snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = workflows_.find(id);
        if (it == workflows_.end()) {
            return Status::not_found("Workflow not found", std::string(kDomain));
        }

        RuntimeWorkflowObject& object = it->second;
        const auto model_it = models_.find(object.model_id);
        if (model_it == models_.end()) {
            return Status::data_loss("Workflow lifecycle update references a missing model",
                                     std::string(kDomain));
        }
        if (object.lifecycle.approval_state == update.approval_state &&
            object.lifecycle.delivery_state == update.delivery_state) {
            return {};
        }

        object.archived_versions.push_back(object.version);
        object.version = node::make_next_version(
            object.version,
            update.summary.empty() ? "lifecycle_update" : update.summary);
        object.version.lineage_id = id.raw();
        object.lifecycle.approval_state = update.approval_state;
        object.lifecycle.delivery_state = update.delivery_state;
        object.lifecycle.updated_at_us = now_us();
        auto revision = make_workflow_revision_record(
            object,
            model_it->second,
            update.actor,
            update.summary);
        workflow_revisions_[id].push_back(revision);
        revision_snapshot = revision;
        rebuild_bridge_bindings_locked();
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Workflow, id.raw()),
                         RuntimeSeverity::Info,
                         "workflow",
                         "lifecycle_updated",
                         "Updated workflow lifecycle state",
                         {{"workflow_id", id.to_string()},
                          {"version_id", revision_snapshot.version.version_id.to_string()},
                          {"revision_id", revision_snapshot.revision_id.to_string()},
                          {"actor", update.actor},
                          {"summary", update.summary}});
    return {};
}

Result<RuntimeTensorId> RuntimeWorkspace::adopt_runtime_tensor(const TensorArtifact& artifact,
                                                              const RuntimeTensorStageInfo& info) {
    HOLA_TRY(ensure_project_identity());
    HOLA_TRY(validate_bridges(info.bridges));
    RuntimeLifecycleState lifecycle;
    lifecycle.approval_state = info.approval_state;
    lifecycle.delivery_state = info.delivery_state;
    HOLA_TRY(validate_lifecycle_state(lifecycle));

    RuntimeTensorObject snapshot;
    RuntimeTensorRevisionRecord revision_snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!info.workflow_id.is_nil() && !workflows_.contains(info.workflow_id)) {
            return Status::not_found("Workflow for tensor adoption was not found", std::string(kDomain));
        }
        if (!info.execution_id.is_nil() && !executions_.contains(info.execution_id)) {
            return Status::not_found("Execution for tensor adoption was not found", std::string(kDomain));
        }

        node::ObjectLifecycleRoute fallback_route;
        if (!info.execution_id.is_nil()) {
            fallback_route = executions_.at(info.execution_id).route;
        } else if (!info.workflow_id.is_nil()) {
            fallback_route = workflows_.at(info.workflow_id).route;
        }
        auto route_result = validate_and_normalize_route(
            info.route,
            fallback_route.is_bound() ? &fallback_route : nullptr);
        if (!route_result.ok()) {
            return route_result.error();
        }
        if (governance_.require_route_for_published_outputs &&
            artifact.role == TensorArtifactRole::Output &&
            !route_result.value().is_bound()) {
            return Status::failed_precondition(
                "Published tensor outputs require lifecycle route bindings",
                std::string(kDomain));
        }

        RuntimeTensorObject object;
        object.id = artifact.id;
        object.artifact = artifact;
        object.workflow_id = info.workflow_id;
        object.execution_id = info.execution_id;
        object.route = route_result.value();
        object.lifecycle.approval_state = info.approval_state;
        object.lifecycle.delivery_state = info.delivery_state;
        object.lifecycle.created_at_us = artifact.created_at_us == 0 ? now_us() : artifact.created_at_us;
        object.lifecycle.updated_at_us = now_us();
        object.bridges = info.bridges;
        object.metadata = info.metadata;

        auto previous = tensors_.find(info.parent_tensor_id);
        if (!info.parent_tensor_id.is_nil() && previous != tensors_.end()
            && governance_.require_non_destructive_lineage) {
            adopt_tensor_lineage(object, previous->second, artifact.descriptor.name);
        } else {
            object.version = make_object_version(artifact.id.raw(), artifact.descriptor.name);
        }

        auto revision = make_tensor_revision_record(object, info.actor, info.summary);
        tensors_[artifact.id] = object;
        tensor_revisions_[tensor_lineage_id(object)].push_back(revision);
        revision_snapshot = revision;
        rebuild_bridge_bindings_locked();
        snapshot = object;
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Tensor, artifact.id.raw()),
                         RuntimeSeverity::Info,
                         "tensor",
                         "adopted",
                         "Registered tensor artifact '" + artifact.descriptor.name + "'",
                         {{"tensor_id", artifact.id.to_string()},
                          {"version_id", snapshot.version.version_id.to_string()},
                          {"revision_id", revision_snapshot.revision_id.to_string()},
                          {"actor", info.actor},
                          {"summary", info.summary}});
    return snapshot.id;
}

Result<RuntimeTensorId> RuntimeWorkspace::stage_tensor(const RuntimeTensorStageInfo& info,
                                                       const Tensor& tensor) {
    auto staged = runtime_.stage_tensor(
        info.name.empty() ? "tensor" : info.name,
        tensor,
        info.role,
        info.parent_tensor_id);
    if (!staged.ok()) {
        return staged.error();
    }

    const auto* artifact = runtime_.find_tensor(staged.value());
    if (artifact == nullptr) {
        return Status::internal("Staged tensor artifact could not be found", std::string(kDomain));
    }

    RuntimeTensorStageInfo adopted = info;
    if (adopted.name.empty()) {
        adopted.name = artifact->descriptor.name;
    }
    return adopt_runtime_tensor(*artifact, adopted);
}

Result<RuntimeWorkspace::PreparedExecution> RuntimeWorkspace::prepare_execution(
    const RuntimeWorkflowRunRequest& request) {
    if (request.workflow_id.is_nil()) {
        return Status::invalid_argument("Workflow run request requires a workflow id", std::string(kDomain));
    }
    if (request.inputs.empty()) {
        return Status::invalid_argument("Workflow run request requires at least one input", std::string(kDomain));
    }

    RuntimeWorkflowObject workflow;
    RuntimeModelObject model;
    std::unordered_map<std::string, Tensor> runtime_inputs;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto workflow_it = workflows_.find(request.workflow_id);
        if (workflow_it == workflows_.end()) {
            return Status::not_found("Workflow not found", std::string(kDomain));
        }
        workflow = workflow_it->second;
        auto model_it = models_.find(workflow.model_id);
        if (model_it == models_.end()) {
            return Status::not_found("Workflow model was not registered", std::string(kDomain));
        }
        model = model_it->second;
    }

    if (!runtime_.has_live_model(model.id)) {
        const std::string error_message = live_model_required_message(
            model,
            "running workflow '" + workflow.name + "'");
        emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Workflow, workflow.id.raw()),
                             RuntimeSeverity::Warning,
                             "execution",
                             "blocked_missing_live_model",
                             error_message,
                             {{"workflow_id", workflow.id.to_string()},
                              {"model_id", model.id.to_string()},
                              {"runtime_name", runtime_model_label(model)}});
        return Status::failed_precondition(error_message, std::string(kDomain));
    }

    HOLA_TRY(validate_workflow_contracts(workflow, request.inputs));
    HOLA_TRY(validate_bridges(request.bridges));

    for (const auto& binding : request.inputs) {
        const auto* tensor = runtime_.find_tensor(binding.tensor_id);
        if (tensor == nullptr) {
            return Status::not_found(
                "Input tensor was not staged in the runtime: " + binding.tensor_id.to_string(),
                std::string(kDomain));
        }
        runtime_inputs.emplace(binding.name, tensor->tensor.clone());
    }

    auto plan_result = runtime_.create_plan(workflow.model_id,
                                            runtime_inputs,
                                            workflow.name,
                                            request.priority);
    if (!plan_result.ok()) {
        return plan_result.error();
    }

    PreparedExecution prepared;
    prepared.plan = std::move(plan_result.value());
    prepared.plan.metadata = request.metadata;
    if (!request.actor.empty()) {
        prepared.plan.metadata.insert_or_assign("actor", request.actor);
    }
    if (!request.summary.empty()) {
        prepared.plan.metadata.insert_or_assign("summary", request.summary);
    }

    const auto merged_bridges = merge_bridges(workflow.bridges, request.bridges);
    for (const auto& bridge : merged_bridges) {
        const std::string key = bridge.identity_key();
        if (key.empty()) {
            return Status::invalid_argument("Prepared execution bridge is missing identity",
                                            std::string(kDomain));
        }
        prepared.plan.bridge_refs[key] = bridge.core_route;
    }

    prepared.context.workflow_id = workflow.id;
    prepared.context.workflow_version_id = workflow.version.version_id;
    prepared.context.workflow_name = workflow.name;
    prepared.context.model_id = workflow.model_id;
    prepared.context.model_version_id = model.version.version_id;
    auto route_result = validate_and_normalize_route(request.route, &workflow.route);
    if (!route_result.ok()) {
        return route_result.error();
    }
    if (request.publish_outputs &&
        governance_.require_route_for_published_outputs &&
        !route_result.value().is_bound()) {
        return Status::failed_precondition(
            "Published workflow executions require lifecycle route bindings",
            std::string(kDomain));
    }
    prepared.context.route = route_result.value();
    prepared.context.workflow_lifecycle = workflow.lifecycle;
    prepared.context.bridges = merged_bridges;
    prepared.context.inputs = request.inputs;
    prepared.context.metadata = prepared.plan.metadata;
    prepared.context.label = request.label;
    prepared.context.execution_id = prepared.plan.id;
    prepared.context.actor = request.actor;
    prepared.context.summary = request.summary;
    prepared.context.publish_outputs = request.publish_outputs;
    return prepared;
}

Result<RuntimeWorkspace::PreparedBatchSubmission> RuntimeWorkspace::prepare_batch_submission(
    const RuntimeBatchSubmitInfo& info) {
    HOLA_TRY(ensure_project_identity());
    if (info.requests.empty()) {
        return Status::invalid_argument("Batch submission requires at least one request", std::string(kDomain));
    }
    HOLA_TRY(validate_bridges(info.bridges));

    auto batch_route_result = validate_and_normalize_route(info.route);
    if (!batch_route_result.ok()) {
        return batch_route_result.error();
    }

    PreparedBatchSubmission prepared;
    prepared.batch.id = RuntimeBatchRecordId::generate();
    prepared.batch.name = info.name.empty() ? "runtime_batch" : info.name;
    prepared.batch.version = make_object_version(prepared.batch.id.raw(), prepared.batch.name);
    prepared.batch.route = batch_route_result.value();
    prepared.batch.lifecycle.created_at_us = now_us();
    prepared.batch.lifecycle.updated_at_us = prepared.batch.lifecycle.created_at_us;
    prepared.batch.created_at_us = prepared.batch.lifecycle.created_at_us;
    prepared.batch.total_requests = static_cast<i32>(info.requests.size());
    prepared.batch.bridges = info.bridges;
    prepared.batch.metadata = info.metadata;
    if (!info.actor.empty()) {
        prepared.batch.metadata.insert_or_assign("actor", info.actor);
    }
    if (!info.summary.empty()) {
        prepared.batch.metadata.insert_or_assign("summary", info.summary);
    }
    prepared.actor = info.actor;
    prepared.summary = info.summary;
    prepared.requests.reserve(info.requests.size());

    for (size_t i = 0; i < info.requests.size(); ++i) {
        RuntimeWorkflowRunRequest request = info.requests[i];
        if (request.actor.empty()) {
            request.actor = info.actor;
        }
        if (request.summary.empty()) {
            request.summary = info.summary;
        }
        request.route = request.route.inherit_missing(prepared.batch.route);
        request.bridges = merge_bridges(info.bridges, request.bridges);
        auto prepared_request = prepare_execution(request);
        if (!prepared_request.ok()) {
            return prepared_request.error();
        }

        prepared_request.value().context.batch_id = prepared.batch.id;
        prepared_request.value().context.batch_item_index = i;

        RuntimeBatchItem item;
        item.workflow_id = prepared_request.value().context.workflow_id;
        item.workflow_version_id = prepared_request.value().context.workflow_version_id;
        item.workflow_name = prepared_request.value().context.workflow_name;
        item.label = request.label;
        item.execution_id = prepared_request.value().plan.id;
        item.inputs = request.inputs;
        prepared.batch.items.push_back(std::move(item));
        prepared.batch.bridges = merge_bridges(prepared.batch.bridges,
                                               prepared_request.value().context.bridges);

        prepared.requests.push_back(std::move(prepared_request.value()));
    }

    return prepared;
}

Result<RuntimeExecutionObjectId> RuntimeWorkspace::run_prepared_execution(
    PreparedExecution prepared,
    CancelTokenPtr cancel) {
    auto admission = admit_prepared_execution(*this, prepared);
    if (!admission.ok()) {
        if (admission.error().code() == StatusCode::FailedPrecondition) {
            emit_workspace_audit(
                make_handle(RuntimeWorkspaceObjectKind::Workflow, prepared.context.workflow_id.raw()),
                RuntimeSeverity::Warning,
                "execution",
                "version_drift",
                admission.error().message(),
                {{"workflow_id", prepared.context.workflow_id.to_string()},
                 {"model_id", prepared.context.model_id.to_string()},
                 {"execution_id", prepared.plan.id.to_string()}});
        }
        return admission.error();
    }
    RuntimeModelObject model = std::move(admission.value());
    if (!runtime_.has_live_model(model.id)) {
        const std::string error_message = live_model_required_message(
            model,
            "dispatching prepared execution for workflow '" + prepared.context.workflow_name + "'");
        emit_workspace_audit(
            make_handle(RuntimeWorkspaceObjectKind::Workflow, prepared.context.workflow_id.raw()),
            RuntimeSeverity::Warning,
            "execution",
            "blocked_missing_live_model",
            error_message,
            {{"workflow_id", prepared.context.workflow_id.to_string()},
             {"model_id", model.id.to_string()},
             {"runtime_name", runtime_model_label(model)}});
        return Status::failed_precondition(error_message, std::string(kDomain));
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_executions_[prepared.plan.id] = prepared.context;
    }

    const auto execution_id = prepared.plan.id;
    auto result = runtime_.run(std::move(prepared.plan), std::move(cancel));
    if (!result.ok()) {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_executions_.erase(execution_id);
        return result.error();
    }
    return execution_id;
}

Result<RuntimeExecutionObjectId> RuntimeWorkspace::submit_prepared_execution(
    PreparedExecution prepared,
    CancelTokenPtr cancel) {
    auto admission = admit_prepared_execution(*this, prepared);
    if (!admission.ok()) {
        if (admission.error().code() == StatusCode::FailedPrecondition) {
            emit_workspace_audit(
                make_handle(RuntimeWorkspaceObjectKind::Workflow, prepared.context.workflow_id.raw()),
                RuntimeSeverity::Warning,
                "execution",
                "version_drift",
                admission.error().message(),
                {{"workflow_id", prepared.context.workflow_id.to_string()},
                 {"model_id", prepared.context.model_id.to_string()},
                 {"execution_id", prepared.plan.id.to_string()}});
        }
        return admission.error();
    }
    RuntimeModelObject model = std::move(admission.value());
    if (!runtime_.has_live_model(model.id)) {
        const std::string error_message = live_model_required_message(
            model,
            "submitting prepared execution for workflow '" + prepared.context.workflow_name + "'");
        emit_workspace_audit(
            make_handle(RuntimeWorkspaceObjectKind::Workflow, prepared.context.workflow_id.raw()),
            RuntimeSeverity::Warning,
            "execution",
            "blocked_missing_live_model",
            error_message,
            {{"workflow_id", prepared.context.workflow_id.to_string()},
             {"model_id", model.id.to_string()},
             {"runtime_name", runtime_model_label(model)}});
        return Status::failed_precondition(error_message, std::string(kDomain));
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_executions_[prepared.plan.id] = prepared.context;
    }

    const auto execution_id = prepared.plan.id;
    (void)runtime_.submit(std::move(prepared.plan), std::move(cancel));
    return execution_id;
}

Result<RuntimeBatchRecordId> RuntimeWorkspace::submit_prepared_batch(
    PreparedBatchSubmission prepared,
    CancelTokenPtr cancel) {
    std::vector<std::string> missing_model_labels;
    for (const auto& request : prepared.requests) {
        auto admission = admit_prepared_execution(*this, request);
        if (!admission.ok()) {
            if (admission.error().code() == StatusCode::FailedPrecondition) {
                emit_workspace_audit(
                    make_handle(RuntimeWorkspaceObjectKind::Batch, prepared.batch.id.raw()),
                    RuntimeSeverity::Warning,
                    "batch",
                    "version_drift",
                    admission.error().message(),
                    {{"batch_id", prepared.batch.id.to_string()},
                     {"workflow_id", request.context.workflow_id.to_string()},
                     {"model_id", request.context.model_id.to_string()},
                     {"execution_id", request.plan.id.to_string()}});
            }
            return admission.error();
        }
        if (!runtime_.has_live_model(admission.value().id)) {
            const auto label = runtime_model_label(admission.value());
            if (std::find(missing_model_labels.begin(),
                          missing_model_labels.end(),
                          label) == missing_model_labels.end()) {
                missing_model_labels.push_back(label);
            }
        }
    }
    if (!missing_model_labels.empty()) {
        const std::string error_message = batch_live_model_required_message(
            missing_model_labels,
            "submitting batch '" + prepared.batch.name + "'");
        emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Batch, prepared.batch.id.raw()),
                             RuntimeSeverity::Warning,
                             "batch",
                             "blocked_missing_live_model",
                             error_message,
                             {{"batch_id", prepared.batch.id.to_string()},
                              {"missing_model_count",
                               std::to_string(missing_model_labels.size())}});
        return Status::failed_precondition(error_message, std::string(kDomain));
    }

    std::vector<RuntimeExecutionPlan> plans;
    plans.reserve(prepared.requests.size());

    {
        std::lock_guard<std::mutex> lock(mutex_);
        const RuntimeBatchObject* batch_placeholder = nullptr;
        bool resumable_placeholder = false;
        auto existing_batch = batches_.find(prepared.batch.id);
        if (existing_batch != batches_.end()) {
            resumable_placeholder =
                existing_batch->second.runtime_batch_id.is_nil() &&
                existing_batch->second.state == RuntimeBatchState::Queued &&
                (existing_batch->second.submission_state == RuntimeBackgroundTaskState::Queued ||
                 existing_batch->second.submission_state == RuntimeBackgroundTaskState::Running) &&
                existing_batch->second.version.version_id == prepared.batch.version.version_id &&
                existing_batch->second.name == prepared.batch.name;
            if (!resumable_placeholder) {
                return Status(
                    StatusCode::AlreadyExists,
                    "Batch handoff was already submitted: " + prepared.batch.id.to_string(),
                    std::string(kDomain));
            }
            batch_placeholder = &existing_batch->second;
        }
        for (const auto& request : prepared.requests) {
            const auto execution_it = executions_.find(request.plan.id);
            const bool resumable_archived_execution_snapshot =
                execution_it != executions_.end() &&
                resumable_placeholder &&
                batch_placeholder != nullptr &&
                is_resumable_archived_execution(
                    execution_it->second,
                    request,
                    *batch_placeholder);
            if (execution_it != executions_.end() &&
                !resumable_archived_execution_snapshot) {
                return Status(
                    StatusCode::AlreadyExists,
                    "Batch handoff reuses an existing execution id: " + request.plan.id.to_string(),
                    std::string(kDomain));
            }
            const auto pending_it = pending_executions_.find(request.plan.id);
            if (pending_it != pending_executions_.end() &&
                !(resumable_placeholder &&
                  batch_placeholder != nullptr &&
                  is_matching_batch_placeholder(
                      pending_it->second,
                      request,
                      *batch_placeholder))) {
                return Status(
                    StatusCode::AlreadyExists,
                    "Batch handoff reuses an existing execution id: " + request.plan.id.to_string(),
                    std::string(kDomain));
            }
        }
        batches_[prepared.batch.id] = prepared.batch;
        for (auto& request : prepared.requests) {
            pending_executions_[request.plan.id] = request.context;
            plans.push_back(std::move(request.plan));
        }
        rebuild_bridge_bindings_locked();
    }

    auto runtime_batch = runtime_.enqueue_batch(prepared.batch.name, std::move(plans), std::move(cancel));
    if (!runtime_batch.ok()) {
        std::lock_guard<std::mutex> lock(mutex_);
        batches_[prepared.batch.id].submission_state = RuntimeBackgroundTaskState::Failed;
        batches_[prepared.batch.id].errors.push_back(runtime_batch.error().message());
        for (auto& item : batches_[prepared.batch.id].items) {
            item.status_code = runtime_batch.error().code();
            if (item.error_message.empty()) {
                item.error_message = runtime_batch.error().message();
            }
            pending_executions_.erase(item.execution_id);
        }
        return runtime_batch.error();
    }

    RuntimeBatchObject snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        RuntimeBatchObject& stored = batches_[prepared.batch.id];
        stored.runtime_batch_id = runtime_batch.value();
        stored.submission_state = RuntimeBackgroundTaskState::Submitted;
        runtime_batch_index_[runtime_batch.value()] = prepared.batch.id;
        for (auto& [task_id, task] : background_tasks_) {
            if (task.kind == RuntimeBackgroundTaskKind::BatchSubmission &&
                task.batch_id == prepared.batch.id) {
                task.runtime_batch_id = runtime_batch.value();
            }
        }
        snapshot = stored;
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Batch, prepared.batch.id.raw()),
                         RuntimeSeverity::Info,
                         "batch",
                         "submitted",
                         "Submitted runtime batch '" + prepared.batch.name + "'",
                         {{"batch_id", prepared.batch.id.to_string()},
                          {"runtime_batch_id", runtime_batch.value().to_string()},
                          {"actor", prepared.actor},
                          {"summary", prepared.summary}});
    batch_recorded.emit(snapshot);
    return prepared.batch.id;
}

Result<RuntimeExecutionObjectId> RuntimeWorkspace::run_workflow(
    const RuntimeWorkflowRunRequest& request,
    CancelTokenPtr cancel) {
    auto prepared = prepare_execution(request);
    if (!prepared.ok()) {
        return prepared.error();
    }
    return run_prepared_execution(std::move(prepared.value()), std::move(cancel));
}

Result<RuntimeExecutionObjectId> RuntimeWorkspace::submit_workflow(
    const RuntimeWorkflowRunRequest& request,
    CancelTokenPtr cancel) {
    auto prepared = prepare_execution(request);
    if (!prepared.ok()) {
        return prepared.error();
    }
    return submit_prepared_execution(std::move(prepared.value()), std::move(cancel));
}

Result<RuntimeBatchRecordId> RuntimeWorkspace::submit_batch(const RuntimeBatchSubmitInfo& info,
                                                            CancelTokenPtr cancel) {
    auto prepared = prepare_batch_submission(info);
    if (!prepared.ok()) {
        return prepared.error();
    }
    return submit_prepared_batch(std::move(prepared.value()), std::move(cancel));
}

Result<RuntimeBatchHandoff> RuntimeWorkspace::create_batch_handoff(
    const RuntimeBatchSubmitInfo& info) {
    auto prepared = prepare_batch_submission(info);
    if (!prepared.ok()) {
        return prepared.error();
    }

    RuntimeBatchHandoff handoff;
    handoff.batch_id = prepared.value().batch.id;
    handoff.schema_version = batch_handoff_schema_version();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        handoff.source_workspace_id = workspace_id_;
        handoff.source_project_id = project_id_;
    }
    handoff.name = prepared.value().batch.name;
    handoff.request_count = prepared.value().batch.total_requests;
    handoff.created_at_us = prepared.value().batch.created_at_us == 0
        ? prepared.value().batch.lifecycle.created_at_us
        : prepared.value().batch.created_at_us;

    auto payload = serialize_prepared_batch(prepared.value());
    if (!payload.ok()) {
        return payload.error();
    }
    handoff.payload = std::move(payload.value());
    handoff.payload_checksum = batch_handoff_checksum(handoff);
    return handoff;
}

Result<RuntimeBatchRecordId> RuntimeWorkspace::submit_batch_handoff(
    const RuntimeBatchHandoff& handoff,
    CancelTokenPtr cancel) {
    if (!handoff.is_valid()) {
        return Status::invalid_argument("Batch handoff payload is incomplete", std::string(kDomain));
    }
    if (handoff.schema_version.major != batch_handoff_schema_version().major) {
        return Status::failed_precondition(
            "Batch handoff schema major version is incompatible",
            std::string(kDomain));
    }
    if (batch_handoff_checksum(handoff) != handoff.payload_checksum) {
        return Status::data_loss(
            "Batch handoff checksum does not match its manifest fields",
            std::string(kDomain));
    }

    auto prepared = deserialize_prepared_batch(handoff.payload);
    if (!prepared.ok()) {
        return prepared.error().with_context("batch handoff");
    }
    auto prepared_submission = std::move(prepared.value());

    if (prepared_submission.batch.id != handoff.batch_id) {
        return Status::failed_precondition(
            "Batch handoff id does not match its prepared payload",
            std::string(kDomain));
    }
    if (prepared_submission.batch.name != handoff.name) {
        return Status::failed_precondition(
            "Batch handoff name does not match its prepared payload",
            std::string(kDomain));
    }
    if (prepared_submission.batch.total_requests != handoff.request_count) {
        return Status::failed_precondition(
            "Batch handoff request count does not match its prepared payload",
            std::string(kDomain));
    }
    if (prepared_submission.batch.created_at_us == 0) {
        prepared_submission.batch.created_at_us = handoff.created_at_us;
    }
    if (prepared_submission.batch.lifecycle.created_at_us == 0) {
        prepared_submission.batch.lifecycle.created_at_us = handoff.created_at_us;
    }
    if (prepared_submission.batch.lifecycle.updated_at_us == 0) {
        prepared_submission.batch.lifecycle.updated_at_us =
            prepared_submission.batch.lifecycle.created_at_us;
    }

    HOLA_TRY(ensure_project_identity());
    RuntimeWorkspaceId workspace_id;
    ProjectId project_id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        workspace_id = workspace_id_;
        project_id = project_id_;
    }
    if (handoff.source_project_id != project_id) {
        return Status::failed_precondition(
            "Batch handoff project binding does not match the current workspace project",
            std::string(kDomain));
    }

    auto batch_route = validate_and_normalize_route(prepared_submission.batch.route);
    if (!batch_route.ok()) {
        return batch_route.error().with_context("batch handoff");
    }
    prepared_submission.batch.route = std::move(batch_route.value());
    for (auto& request : prepared_submission.requests) {
        auto request_route = validate_and_normalize_route(request.context.route);
        if (!request_route.ok()) {
            return request_route.error().with_context("batch handoff");
        }
        request.context.route = std::move(request_route.value());
    }
    attach_batch_handoff_metadata(handoff, prepared_submission);

    auto submitted =
        submit_prepared_batch(std::move(prepared_submission), std::move(cancel));
    if (!submitted.ok()) {
        return submitted.error();
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Batch, handoff.batch_id.raw()),
                         RuntimeSeverity::Info,
                         "batch",
                         "handoff_received",
                         "Accepted batch handoff payload",
                         {{"batch_id", handoff.batch_id.to_string()},
                          {"source_workspace_id", handoff.source_workspace_id.to_string()},
                          {"source_project_id", handoff.source_project_id.to_string()},
                          {"target_workspace_id", workspace_id.to_string()},
                          {"schema_version", handoff.schema_version.to_string()},
                          {"payload_checksum", handoff.payload_checksum}});

    return submitted.value();
}

Result<void> RuntimeWorkspace::wait_batch(RuntimeBatchRecordId id) {
    RuntimeBatchId runtime_batch_id;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = batches_.find(id);
        if (it == batches_.end()) {
            return Status::not_found("Batch record not found", std::string(kDomain));
        }
        if (it->second.runtime_batch_id.is_nil()) {
            return Status::failed_precondition("Batch record has not been submitted to runtime", std::string(kDomain));
        }
        runtime_batch_id = it->second.runtime_batch_id;
    }
    return runtime_.wait_batch(runtime_batch_id);
}

Result<RuntimeExecutionObjectId> RuntimeWorkspace::apply_recovery(RuntimeRecoveryCaseId id,
                                                                  CancelTokenPtr cancel) {
    RuntimeExecutionObject execution;
    RuntimeWorkflowObject workflow;
    RuntimeModelObject model;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto recovery_it = recoveries_.find(id);
        if (recovery_it == recoveries_.end()) {
            return Status::not_found("Recovery case not found", std::string(kDomain));
        }
        if (recovery_it->second.state == RuntimeRecoveryState::Discarded) {
            return Status::failed_precondition("Recovery case was discarded", std::string(kDomain));
        }
        if (recovery_it->second.state == RuntimeRecoveryState::Applied) {
            return Status::failed_precondition("Recovery case was already applied", std::string(kDomain));
        }
        auto execution_it = executions_.find(recovery_it->second.execution_id);
        if (execution_it == executions_.end()) {
            return Status::not_found("Recovery source execution not found", std::string(kDomain));
        }
        auto workflow_it = workflows_.find(recovery_it->second.workflow_id);
        if (workflow_it == workflows_.end()) {
            return Status::not_found("Recovery workflow not found", std::string(kDomain));
        }
        auto model_it = models_.find(execution_it->second.model_id);
        if (model_it == models_.end()) {
            return Status::not_found("Recovery model not found", std::string(kDomain));
        }
        execution = execution_it->second;
        workflow = workflow_it->second;
        model = model_it->second;
    }

    if (workflow.version.version_id != execution.workflow_version_id ||
        model.version.version_id != execution.model_version_id) {
        const std::string drift_message =
            "Recovery rerun was blocked because the workflow or model version has changed since the failed execution";
        RuntimeRecoveryCase snapshot;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            RuntimeRecoveryCase& stored = recoveries_[id];
            ++stored.apply_attempts;
            stored.apply_status_code = StatusCode::FailedPrecondition;
            stored.last_error = drift_message;
            snapshot = stored;
        }
        emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Recovery, id.raw()),
                             RuntimeSeverity::Warning,
                             "recovery",
                             "version_drift",
                             drift_message,
                             {{"recovery_id", id.to_string()},
                              {"workflow_version_id", execution.workflow_version_id.to_string()},
                              {"model_version_id", execution.model_version_id.to_string()}});
        recovery_recorded.emit(snapshot);
        return Status::failed_precondition(drift_message, std::string(kDomain));
    }

    if (!runtime_.has_live_model(model.id)) {
        const std::string error_message =
            live_model_required_message(model, "applying recovery");
        RuntimeRecoveryCase snapshot;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            RuntimeRecoveryCase& stored = recoveries_[id];
            ++stored.apply_attempts;
            stored.apply_status_code = StatusCode::FailedPrecondition;
            stored.last_error = error_message;
            snapshot = stored;
        }
        emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Recovery, id.raw()),
                             RuntimeSeverity::Warning,
                             "recovery",
                             "blocked_missing_live_model",
                             error_message,
                             {{"recovery_id", id.to_string()},
                              {"workflow_id", workflow.id.to_string()},
                              {"model_id", model.id.to_string()},
                              {"runtime_name", runtime_model_label(model)}});
        recovery_recorded.emit(snapshot);
        return Status::failed_precondition(error_message, std::string(kDomain));
    }

    RuntimeWorkflowRunRequest request;
    request.workflow_id = execution.workflow_id;
    request.label = "recovery";
    request.inputs = execution.input_bindings;
    request.route = execution.route;
    request.bridges = execution.bridges;
    request.actor = "runtime_recovery";
    request.summary = "recovery_apply";
    request.metadata = execution.metadata;
    request.metadata["recovery_id"] = id.to_string();

    auto rerun = run_workflow(request, std::move(cancel));
    if (!rerun.ok()) {
        RuntimeRecoveryCase snapshot;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            RuntimeRecoveryCase& stored = recoveries_[id];
            ++stored.apply_attempts;
            stored.apply_status_code = rerun.error().code();
            stored.last_error = rerun.error().message();
            snapshot = stored;
        }
        emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Recovery, id.raw()),
                             RuntimeSeverity::Warning,
                             "recovery",
                             "apply_failed",
                             "Recovery apply failed",
                             {{"recovery_id", id.to_string()},
                              {"status_code", status_code_name(rerun.error().code())}});
        recovery_recorded.emit(snapshot);
        return rerun.error();
    }

    auto rerun_snapshot = find_execution(rerun.value());
    RuntimeRecoveryCase stored_snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        RuntimeRecoveryCase& stored = recoveries_[id];
        ++stored.apply_attempts;
        stored.applied_execution_id = rerun.value();
        stored.applied_at_us = now_us();
        if (rerun_snapshot.has_value() &&
            rerun_snapshot->state == RuntimeExecutionState::Completed) {
            stored.state = RuntimeRecoveryState::Applied;
            stored.apply_status_code = StatusCode::Ok;
            stored.last_error.clear();
        } else {
            stored.apply_status_code = rerun_snapshot.has_value()
                ? rerun_snapshot->status_code
                : StatusCode::Internal;
            stored.last_error = rerun_snapshot.has_value()
                ? rerun_snapshot->error_message
                : "Recovery rerun did not materialize an execution snapshot";
        }
        stored_snapshot = stored;
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Recovery, id.raw()),
                         stored_snapshot.state == RuntimeRecoveryState::Applied
                             ? RuntimeSeverity::Info
                             : RuntimeSeverity::Warning,
                         "recovery",
                         stored_snapshot.state == RuntimeRecoveryState::Applied
                             ? "applied"
                             : "apply_incomplete",
                         stored_snapshot.state == RuntimeRecoveryState::Applied
                             ? "Recovery rerun completed successfully"
                             : "Recovery rerun completed without a successful execution",
                         {{"recovery_id", id.to_string()},
                          {"execution_id", rerun.value().to_string()}});
    recovery_recorded.emit(stored_snapshot);

    return rerun.value();
}

Result<void> RuntimeWorkspace::discard_recovery(RuntimeRecoveryCaseId id,
                                                std::string actor,
                                                std::string summary) {
    RuntimeRecoveryCase snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = recoveries_.find(id);
        if (it == recoveries_.end()) {
            return Status::not_found("Recovery case not found", std::string(kDomain));
        }
        if (it->second.state == RuntimeRecoveryState::Applied) {
            return Status::failed_precondition("Applied recovery case cannot be discarded",
                                               std::string(kDomain));
        }

        it->second.state = RuntimeRecoveryState::Discarded;
        it->second.applied_at_us = now_us();
        if (!actor.empty()) {
            it->second.metadata.insert_or_assign("discard_actor", actor);
        }
        if (!summary.empty()) {
            it->second.metadata.insert_or_assign("discard_summary", summary);
        }
        snapshot = it->second;
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Recovery, id.raw()),
                         RuntimeSeverity::Info,
                         "recovery",
                         "discarded",
                         "Recovery case discarded",
                         {{"recovery_id", id.to_string()},
                          {"actor", actor},
                          {"summary", summary}});
    recovery_recorded.emit(snapshot);
    return {};
}

Result<RuntimeBackgroundTaskId> RuntimeWorkspace::enqueue_background_run(
    const RuntimeWorkflowRunRequest& request) {
    auto prepared = prepare_execution(request);
    if (!prepared.ok()) {
        return prepared.error();
    }

    auto prepared_execution = std::move(prepared.value());
    auto resume_payload = serialize_prepared_execution(prepared_execution);
    if (!resume_payload.ok()) {
        return resume_payload.error();
    }

    const auto execution_id = prepared_execution.plan.id;
    auto metadata = prepared_execution.plan.metadata;
    metadata.insert_or_assign("workflow_id", request.workflow_id.to_string());
    metadata.insert_or_assign("execution_id", execution_id.to_string());
    metadata.insert_or_assign(std::string(kPreparedExecutionMetadataKey), resume_payload.value());
    RuntimeBackgroundTaskRecord record = make_background_task_record(
        RuntimeBackgroundTaskKind::WorkflowSubmission,
        make_handle(RuntimeWorkspaceObjectKind::Workflow, request.workflow_id.raw()),
        "ml.runtime.submit_workflow",
        request.actor,
        request.summary,
        std::move(metadata));
    record.execution_id = execution_id;

    auto task = std::make_shared<automation::LambdaTask>(
        "ml.runtime.submit_workflow",
        [this, prepared = std::move(prepared_execution)](CancelTokenPtr cancel) mutable -> Result<void> {
            auto result = submit_prepared_execution(std::move(prepared), std::move(cancel));
            if (!result.ok()) {
                return result.error();
            }
            return {};
        });

    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_executions_[execution_id] = prepared_execution.context;
        background_tasks_[record.id] = record;
        background_task_handles_[task.get()] = record.id;
    }
    background_queue_.enqueue(task);

    emit_workspace_audit(record.subject,
                         RuntimeSeverity::Info,
                         "background",
                         "queued",
                         "Queued background workflow submission",
                         {{"background_task_id", record.id.to_string()},
                          {"execution_id", execution_id.to_string()}});
    background_task_recorded.emit(record);
    return record.id;
}

Result<RuntimeBackgroundTaskId> RuntimeWorkspace::enqueue_background_batch(
    const RuntimeBatchSubmitInfo& info) {
    auto prepared = prepare_batch_submission(info);
    if (!prepared.ok()) {
        return prepared.error();
    }

    auto prepared_batch = std::move(prepared.value());
    auto resume_payload = serialize_prepared_batch(prepared_batch);
    if (!resume_payload.ok()) {
        return resume_payload.error();
    }

    RuntimeBatchObject batch_snapshot = prepared_batch.batch;
    const auto batch_id = batch_snapshot.id;
    auto metadata = batch_snapshot.metadata;
    metadata.insert_or_assign("batch_id", batch_id.to_string());
    metadata.insert_or_assign(std::string(kPreparedBatchMetadataKey), resume_payload.value());
    RuntimeBackgroundTaskRecord record = make_background_task_record(
        RuntimeBackgroundTaskKind::BatchSubmission,
        make_handle(RuntimeWorkspaceObjectKind::Batch, batch_id.raw()),
        "ml.runtime.submit_batch",
        info.actor,
        info.summary,
        std::move(metadata));
    record.batch_id = batch_id;

    auto task = std::make_shared<automation::LambdaTask>(
        "ml.runtime.submit_batch",
        [this, prepared = std::move(prepared_batch)](CancelTokenPtr cancel) mutable -> Result<void> {
            auto result = submit_prepared_batch(std::move(prepared), std::move(cancel));
            if (!result.ok()) {
                return result.error();
            }
            return {};
        });

    {
        std::lock_guard<std::mutex> lock(mutex_);
        batches_.insert_or_assign(batch_id, batch_snapshot);
        for (const auto& request : prepared_batch.requests) {
            pending_executions_[request.plan.id] = request.context;
        }
        background_tasks_[record.id] = record;
        background_task_handles_[task.get()] = record.id;
    }
    background_queue_.enqueue(task);

    emit_workspace_audit(record.subject,
                         RuntimeSeverity::Info,
                         "background",
                         "queued",
                         "Queued background batch submission",
                         {{"background_task_id", record.id.to_string()},
                          {"batch_id", batch_id.to_string()}});
    batch_recorded.emit(batch_snapshot);
    background_task_recorded.emit(record);
    return record.id;
}

Result<void> RuntimeWorkspace::resume_background_tasks(std::string actor, std::string summary) {
    return restore_queued_background_tasks(std::move(actor), std::move(summary));
}

Result<void> RuntimeWorkspace::process_background_queue(CancelTokenPtr cancel) {
    return background_queue_.process_all(std::move(cancel));
}

void RuntimeWorkspace::handle_background_task_started(const automation::AutoTaskPtr& task) {
    RuntimeBackgroundTaskRecord snapshot;
    RuntimeBatchObject batch_snapshot;
    bool batch_found = false;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto handle_it = background_task_handles_.find(task.get());
        if (handle_it == background_task_handles_.end()) {
            return;
        }
        auto record_it = background_tasks_.find(handle_it->second);
        if (record_it == background_tasks_.end()) {
            return;
        }
        record_it->second.state = RuntimeBackgroundTaskState::Running;
        record_it->second.started_at_us = now_us();
        if (record_it->second.subject.kind == RuntimeWorkspaceObjectKind::Batch) {
            auto batch_it = batches_.find(RuntimeBatchRecordId(record_it->second.subject.id));
            if (batch_it != batches_.end() && batch_it->second.runtime_batch_id.is_nil()) {
                batch_it->second.submission_state = RuntimeBackgroundTaskState::Running;
                batch_snapshot = batch_it->second;
                batch_found = true;
            }
        }
        snapshot = record_it->second;
        found = true;
    }

    if (found) {
        emit_workspace_audit(snapshot.subject,
                             RuntimeSeverity::Info,
                             "background",
                             "started",
                             "Background task started",
                             {{"background_task_id", snapshot.id.to_string()}});
        if (batch_found) {
            batch_recorded.emit(batch_snapshot);
        }
        background_task_recorded.emit(snapshot);
    }
}

void RuntimeWorkspace::handle_background_task_completed(const automation::AutoTaskPtr& task) {
    RuntimeBackgroundTaskRecord snapshot;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto handle_it = background_task_handles_.find(task.get());
        if (handle_it == background_task_handles_.end()) {
            return;
        }
        auto record_it = background_tasks_.find(handle_it->second);
        if (record_it == background_tasks_.end()) {
            return;
        }
        record_it->second.state = RuntimeBackgroundTaskState::Completed;
        record_it->second.finished_at_us = now_us();
        snapshot = record_it->second;
        background_task_handles_.erase(handle_it);
        found = true;
    }

    if (found) {
        emit_workspace_audit(snapshot.subject,
                             RuntimeSeverity::Info,
                             "background",
                             "completed",
                             "Background task completed",
                             {{"background_task_id", snapshot.id.to_string()}});
        background_task_recorded.emit(snapshot);
    }
}

void RuntimeWorkspace::handle_background_task_failed(const automation::AutoTaskPtr& task) {
    RuntimeBackgroundTaskRecord snapshot;
    RuntimeBatchObject batch_snapshot;
    bool batch_found = false;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto handle_it = background_task_handles_.find(task.get());
        if (handle_it == background_task_handles_.end()) {
            return;
        }
        auto record_it = background_tasks_.find(handle_it->second);
        if (record_it == background_tasks_.end()) {
            return;
        }
        record_it->second.state = task->state() == automation::AutoTask::State::Cancelled
            ? RuntimeBackgroundTaskState::Cancelled
            : RuntimeBackgroundTaskState::Failed;
        record_it->second.finished_at_us = now_us();
        record_it->second.last_error = task->error_message();
        if (record_it->second.kind == RuntimeBackgroundTaskKind::WorkflowSubmission &&
            !record_it->second.execution_id.is_nil() &&
            !executions_.contains(record_it->second.execution_id)) {
            pending_executions_.erase(record_it->second.execution_id);
        }
        if (record_it->second.subject.kind == RuntimeWorkspaceObjectKind::Batch) {
            auto batch_it = batches_.find(RuntimeBatchRecordId(record_it->second.subject.id));
            if (batch_it != batches_.end() && batch_it->second.runtime_batch_id.is_nil()) {
                batch_it->second.submission_state = record_it->second.state;
                batch_it->second.state = task->state() == automation::AutoTask::State::Cancelled
                    ? RuntimeBatchState::Cancelled
                    : RuntimeBatchState::Failed;
                batch_it->second.finished_at_us = record_it->second.finished_at_us;
                if (!record_it->second.last_error.empty()) {
                    batch_it->second.errors.push_back(record_it->second.last_error);
                }
                for (auto& item : batch_it->second.items) {
                    pending_executions_.erase(item.execution_id);
                    if (!record_it->second.last_error.empty() &&
                        item.error_message.empty() &&
                        !executions_.contains(item.execution_id)) {
                        item.error_message = record_it->second.last_error;
                    }
                }
                batch_snapshot = batch_it->second;
                batch_found = true;
            }
        }
        snapshot = record_it->second;
        background_task_handles_.erase(handle_it);
        found = true;
    }

    if (found) {
        emit_workspace_audit(snapshot.subject,
                             snapshot.state == RuntimeBackgroundTaskState::Cancelled
                                 ? RuntimeSeverity::Warning
                                 : RuntimeSeverity::Error,
                             "background",
                             snapshot.state == RuntimeBackgroundTaskState::Cancelled
                                 ? "cancelled"
                                 : "failed",
                             snapshot.last_error.empty()
                                 ? "Background task failed"
                                 : snapshot.last_error,
                             {{"background_task_id", snapshot.id.to_string()}});
        if (batch_found) {
            batch_recorded.emit(batch_snapshot);
        }
        background_task_recorded.emit(snapshot);
    }
}

void RuntimeWorkspace::handle_runtime_audit(const RuntimeAuditEntry& entry) {
    RuntimeWorkspaceAuditRecord record;
    record.id = RuntimeWorkspaceAuditId(entry.id.raw());
    record.subject = entry.execution_id.is_nil()
        ? RuntimeWorkspaceObjectHandle{}
        : make_handle(RuntimeWorkspaceObjectKind::Execution, entry.execution_id.raw());
    record.severity = entry.severity;
    record.category = entry.category;
    record.action = entry.action;
    record.message = entry.message;
    record.timestamp_us = entry.timestamp_us;
    record.attributes = entry.attributes;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        audits_.push_back(record);
    }

    if (governance_.mirror_security_audit) {
        security::AuditEvent event;
        event.timestamp = record.timestamp_us;
        event.severity = record.severity == RuntimeSeverity::Error
            ? security::AuditEvent::Severity::Error
            : (record.severity == RuntimeSeverity::Warning
                ? security::AuditEvent::Severity::Warning
                : security::AuditEvent::Severity::Info);
        event.category = "ml.runtime";
        event.action = record.category + "." + record.action;
        event.subject = entry.execution_id.is_nil() ? "runtime" : entry.execution_id.to_string();
        event.object = record.message;
        event.detail = record.message;
        event.allowed = record.severity != RuntimeSeverity::Error;
        security::AuditLog::instance().log(std::move(event));
    }

    audit_emitted.emit(record);
}

void RuntimeWorkspace::handle_runtime_execution_finished(const RuntimeExecutionRecord& record) {
    PendingExecutionContext context;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto pending_it = pending_executions_.find(record.id);
        if (pending_it == pending_executions_.end()) {
            return;
        }
        context = pending_it->second;
        pending_executions_.erase(pending_it);
    }

    RuntimeExecutionObject execution;
    execution.id = record.id;
    execution.workflow_id = context.workflow_id;
    execution.workflow_version_id = context.workflow_version_id;
    execution.workflow_name = context.workflow_name;
    execution.label = context.label;
    execution.model_id = context.model_id;
    execution.model_version_id = context.model_version_id;
    execution.version = make_object_version(record.id.raw(), context.workflow_name);
    execution.route = context.route;
    execution.lifecycle.approval_state = context.workflow_lifecycle.approval_state;
    execution.lifecycle.delivery_state = context.workflow_lifecycle.delivery_state;
    execution.lifecycle.created_at_us = record.created_at_us;
    execution.lifecycle.updated_at_us = record.finished_at_us;
    execution.state = record.state;
    execution.status_code = record.status_code;
    execution.error_message = record.error_message;
    execution.input_bindings = context.inputs;
    execution.publish_outputs = context.publish_outputs;
    execution.actor = context.actor;
    execution.summary = context.summary;
    execution.audit_ids = record.audit_ids;
    execution.recovery_id = record.recovery_id;
    execution.diagnostics = runtime_.diagnostics();
    execution.bridges = context.bridges;
    execution.metadata = context.metadata;
    execution.created_at_us = record.created_at_us;
    execution.started_at_us = record.started_at_us;
    execution.finished_at_us = record.finished_at_us;
    execution.inference_time_ms = record.inference_time_ms;
    for (const auto& binding : context.inputs) {
        execution.input_tensor_ids.push_back(binding.tensor_id);
    }

    RuntimeRecoveryCase recovery_case;
    bool has_recovery_case = false;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto workflow_it = workflows_.find(context.workflow_id);
        if (workflow_it == workflows_.end()) {
            return;
        }

        const auto publish_route = normalize_route(
            context.route.is_bound() ? context.route : workflow_it->second.route);
        Status postflight_error;
        if (execution.state == RuntimeExecutionState::Completed) {
            if (context.publish_outputs &&
                governance_.require_route_for_published_outputs &&
                !publish_route.is_bound()) {
                postflight_error = Status::failed_precondition(
                    "Published workflow outputs require lifecycle route bindings",
                    std::string(kDomain));
            } else if (governance_.require_contract_validation) {
                std::unordered_map<std::string, TensorArtifactDescriptor> output_descriptors;
                for (const auto& output : record.outputs) {
                    if (!output_descriptors.emplace(output.name, output.descriptor).second) {
                        postflight_error = Status(
                            StatusCode::AlreadyExists,
                            "Duplicate workflow output '" + output.name + "'",
                            std::string(kDomain));
                        break;
                    }
                }
                if (postflight_error.ok()) {
                    auto validation = validate_contract_descriptors(workflow_it->second.output_contracts,
                                                                   output_descriptors,
                                                                   "output",
                                                                   kDomain);
                    if (!validation.ok()) {
                        postflight_error = validation.error();
                    }
                }
            }
        }

        if (!postflight_error.ok()) {
            execution.state = RuntimeExecutionState::Failed;
            execution.status_code = postflight_error.code();
            execution.error_message = postflight_error.message();
            execution.finished_at_us = now_us();
            execution.lifecycle.updated_at_us = execution.finished_at_us;
        } else if (context.publish_outputs) {
            for (const auto& output : record.outputs) {
                const auto* artifact = runtime_.find_tensor(output.tensor_id);
                if (artifact == nullptr) {
                    continue;
                }

                execution.output_tensor_ids.push_back(output.tensor_id);
                execution.output_heads[output.name] = artifact->id;

                RuntimeTensorObject tensor_object;
                tensor_object.id = artifact->id;
                tensor_object.artifact = *artifact;
                tensor_object.workflow_id = context.workflow_id;
                tensor_object.execution_id = record.id;
                tensor_object.route = publish_route;
                tensor_object.lifecycle.approval_state = workflow_it->second.lifecycle.approval_state;
                tensor_object.lifecycle.delivery_state = workflow_it->second.lifecycle.delivery_state;
                tensor_object.lifecycle.created_at_us =
                    artifact->created_at_us == 0 ? now_us() : artifact->created_at_us;
                tensor_object.lifecycle.updated_at_us = now_us();
                tensor_object.bridges = context.bridges;
                tensor_object.metadata = context.metadata;

                auto previous_head = workflow_it->second.output_heads.find(output.name);
                if (previous_head != workflow_it->second.output_heads.end()) {
                    auto previous_tensor = tensors_.find(previous_head->second);
                    if (previous_tensor != tensors_.end() && governance_.require_non_destructive_lineage) {
                        adopt_tensor_lineage(
                            tensor_object,
                            previous_tensor->second,
                            artifact->descriptor.name);
                    } else {
                        tensor_object.version = make_object_version(artifact->id.raw(), artifact->descriptor.name);
                    }
                } else {
                    tensor_object.version = make_object_version(artifact->id.raw(), artifact->descriptor.name);
                }

                auto revision = make_tensor_revision_record(
                    tensor_object,
                    context.actor,
                    context.summary);
                tensors_[artifact->id] = tensor_object;
                tensor_revisions_[tensor_lineage_id(tensor_object)].push_back(std::move(revision));
                workflow_it->second.output_heads[output.name] = artifact->id;
            }
        }

        if (!record.recovery_id.is_nil()) {
            RuntimeRecoveryCase recovery = make_workspace_recovery_case(
                record.recovery_id,
                record.id,
                context.workflow_id,
                execution.diagnostics,
                execution.status_code,
                execution.error_message,
                execution.metadata);
            if (const auto* runtime_recovery = runtime_.find_recovery(record.recovery_id)) {
                recovery.state = runtime_recovery->state;
                recovery.reason = runtime_recovery->reason;
                recovery.actions = runtime_recovery->actions;
                recovery.created_at_us = runtime_recovery->created_at_us;
                recovery.apply_status_code = runtime_recovery->last_status_code;
                recovery.last_error = runtime_recovery->last_error;
            }
            recovery.bridges = context.bridges;
            execution.recovery_id = recovery.id;
            recoveries_[recovery.id] = recovery;
            recovery_case = recovery;
            has_recovery_case = true;
        } else if (governance_.require_recovery_case_for_failures &&
                   execution.state == RuntimeExecutionState::Failed) {
            RuntimeRecoveryCase recovery = make_workspace_recovery_case(
                {},
                record.id,
                context.workflow_id,
                execution.diagnostics,
                execution.status_code,
                execution.error_message,
                execution.metadata);
            recovery.bridges = context.bridges;
            execution.recovery_id = recovery.id;
            recoveries_[recovery.id] = recovery;
            recovery_case = recovery;
            has_recovery_case = true;
        }

        workflow_it->second.last_execution_id = record.id;
        workflow_it->second.execution_ids.push_back(record.id);
        executions_[record.id] = execution;

        if (!context.batch_id.is_nil()) {
            auto batch_it = batches_.find(context.batch_id);
            if (batch_it != batches_.end() &&
                context.batch_item_index < batch_it->second.items.size()) {
                auto& item = batch_it->second.items[context.batch_item_index];
                item.execution_id = record.id;
                item.status_code = execution.status_code;
                item.error_message = execution.error_message;
            }
        }
        rebuild_bridge_bindings_locked();
    }

    emit_workspace_audit(make_handle(RuntimeWorkspaceObjectKind::Execution, record.id.raw()),
                         execution.state == RuntimeExecutionState::Completed
                             ? RuntimeSeverity::Info
                             : RuntimeSeverity::Warning,
                         "execution",
                         execution.state == RuntimeExecutionState::Completed ? "recorded" : "failed",
                         execution.state == RuntimeExecutionState::Completed
                             ? "Execution recorded"
                             : (execution.error_message.empty()
                                 ? "Execution completed with a failure state"
                                 : execution.error_message),
                         {{"execution_id", record.id.to_string()},
                          {"workflow_id", context.workflow_id.to_string()},
                          {"status_code", status_code_name(execution.status_code)}});
    execution_recorded.emit(execution);

    if (has_recovery_case) {
        recovery_recorded.emit(recovery_case);
    }
}

void RuntimeWorkspace::handle_runtime_batch_updated(const RuntimeBatchJob& batch) {
    RuntimeBatchObject snapshot;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto index_it = runtime_batch_index_.find(batch.id);
        if (index_it == runtime_batch_index_.end()) {
            return;
        }
        auto batch_it = batches_.find(index_it->second);
        if (batch_it == batches_.end()) {
            return;
        }

        batch_it->second.runtime_batch_id = batch.id;
        batch_it->second.state = batch.state;
        batch_it->second.started_at_us = batch.started_at_us;
        batch_it->second.finished_at_us = batch.finished_at_us;
        batch_it->second.completed_requests = batch.completed_plans;
        batch_it->second.failed_requests = batch.failed_plans;
        batch_it->second.progress = batch.progress;
        batch_it->second.errors = batch.errors;
        for (auto& [task_id, task] : background_tasks_) {
            if (task.kind == RuntimeBackgroundTaskKind::BatchSubmission &&
                task.batch_id == batch_it->second.id) {
                task.runtime_batch_id = batch.id;
            }
        }
        switch (batch.state) {
        case RuntimeBatchState::Queued:
            batch_it->second.submission_state = RuntimeBackgroundTaskState::Submitted;
            break;
        case RuntimeBatchState::Running:
            batch_it->second.submission_state = RuntimeBackgroundTaskState::Running;
            break;
        case RuntimeBatchState::Completed:
            batch_it->second.submission_state = RuntimeBackgroundTaskState::Completed;
            break;
        case RuntimeBatchState::Failed:
            batch_it->second.submission_state = RuntimeBackgroundTaskState::Failed;
            break;
        case RuntimeBatchState::Cancelled:
            batch_it->second.submission_state = RuntimeBackgroundTaskState::Cancelled;
            break;
        }

        i32 effective_completed = 0;
        i32 effective_failed = 0;
        bool has_running = false;
        bool has_cancelled = false;
        for (auto& item : batch_it->second.items) {
            if (pending_executions_.contains(item.execution_id)) {
                has_running = true;
                continue;
            }
            auto execution_it = executions_.find(item.execution_id);
            if (execution_it == executions_.end()) {
                has_running = true;
                continue;
            }

            item.status_code = execution_it->second.status_code;
            item.error_message = execution_it->second.error_message;
            switch (execution_it->second.state) {
            case RuntimeExecutionState::Completed:
                ++effective_completed;
                break;
            case RuntimeExecutionState::Cancelled:
                has_cancelled = true;
                ++effective_failed;
                break;
            case RuntimeExecutionState::Failed:
                ++effective_failed;
                break;
            case RuntimeExecutionState::Draft:
            case RuntimeExecutionState::Queued:
            case RuntimeExecutionState::Running:
                has_running = true;
                break;
            }

            if ((execution_it->second.state == RuntimeExecutionState::Failed ||
                 execution_it->second.state == RuntimeExecutionState::Cancelled) &&
                !execution_it->second.error_message.empty() &&
                std::find(batch_it->second.errors.begin(),
                          batch_it->second.errors.end(),
                          execution_it->second.error_message) == batch_it->second.errors.end()) {
                batch_it->second.errors.push_back(execution_it->second.error_message);
            }
        }

        batch_it->second.completed_requests = effective_completed;
        batch_it->second.failed_requests = effective_failed;
        const i32 resolved = effective_completed + effective_failed;
        batch_it->second.progress = batch_it->second.total_requests == 0
            ? 1.0f
            : static_cast<f32>(resolved) / static_cast<f32>(batch_it->second.total_requests);
        if (has_running) {
            batch_it->second.state = RuntimeBatchState::Running;
        } else if (effective_failed > 0) {
            batch_it->second.state = has_cancelled && effective_failed == batch_it->second.total_requests
                ? RuntimeBatchState::Cancelled
                : RuntimeBatchState::Failed;
        } else if (resolved == batch_it->second.total_requests) {
            batch_it->second.state = RuntimeBatchState::Completed;
        }
        snapshot = batch_it->second;
        found = true;
    }

    if (found) {
        batch_recorded.emit(snapshot);
    }
}

RuntimeWorkspaceDiagnostics RuntimeWorkspace::diagnostics() const {
    RuntimeWorkspaceDiagnostics diagnostics;
    diagnostics.runtime_snapshot = runtime_.diagnostics();
    diagnostics.workspace_id = workspace_id_;
    diagnostics.project_id = project_id_;
    i64 recovery_backlog = 0;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        diagnostics.registered_models = static_cast<i64>(models_.size());
        diagnostics.registered_workflows = static_cast<i64>(workflows_.size());
        diagnostics.published_tensors = static_cast<i64>(tensors_.size());
        diagnostics.recorded_executions = static_cast<i64>(executions_.size());
        diagnostics.tracked_batches = static_cast<i64>(batches_.size());
        diagnostics.tracked_recoveries = static_cast<i64>(recoveries_.size());
        for (const auto& [_, recovery] : recoveries_) {
            if (recovery.state != RuntimeRecoveryState::Applied &&
                recovery.state != RuntimeRecoveryState::Discarded) {
                ++recovery_backlog;
            }
        }
        for (const auto& [_, task] : background_tasks_) {
            switch (task.state) {
            case RuntimeBackgroundTaskState::Queued:
            case RuntimeBackgroundTaskState::Running:
            case RuntimeBackgroundTaskState::Submitted:
                ++diagnostics.background_pending;
                break;
            case RuntimeBackgroundTaskState::Completed:
                ++diagnostics.background_completed;
                break;
            case RuntimeBackgroundTaskState::Failed:
            case RuntimeBackgroundTaskState::Cancelled:
                ++diagnostics.background_failed;
                break;
            }
        }
    }

    diag::HealthCheck project_check;
    project_check.name = "workspace_project_binding";
    project_check.category = "ml_runtime_workspace";
    project_check.status = (!governance_.require_project_binding || !project_id_.is_nil())
        ? diag::HealthCheck::Status::Ok
        : diag::HealthCheck::Status::Error;
    project_check.message = project_check.status == diag::HealthCheck::Status::Ok
        ? "Project identity is available"
        : "Project identity has not been assigned";
    diagnostics.checks.push_back(project_check);

    diag::HealthCheck workflow_check;
    workflow_check.name = "workspace_workflow_registry";
    workflow_check.category = "ml_runtime_workspace";
    workflow_check.status = diagnostics.registered_workflows == 0
        ? diag::HealthCheck::Status::Warning
        : diag::HealthCheck::Status::Ok;
    workflow_check.message = diagnostics.registered_workflows == 0
        ? "No workflows are registered"
        : "Formal workflows are registered";
    workflow_check.value = static_cast<f64>(diagnostics.registered_workflows);
    workflow_check.unit = "workflows";
    diagnostics.checks.push_back(workflow_check);

    diag::HealthCheck recovery_check;
    recovery_check.name = "workspace_recovery_backlog";
    recovery_check.category = "ml_runtime_workspace";
    recovery_check.status = recovery_backlog > 0
        ? diag::HealthCheck::Status::Warning
        : diag::HealthCheck::Status::Ok;
    recovery_check.message = recovery_backlog > 0
        ? "Recovery cases need attention"
        : "No pending recovery cases";
    recovery_check.value = static_cast<f64>(recovery_backlog);
    recovery_check.unit = "cases";
    diagnostics.checks.push_back(recovery_check);

    diag::HealthCheck background_check;
    background_check.name = "workspace_background_queue";
    background_check.category = "ml_runtime_workspace";
    background_check.status = diagnostics.background_failed > 0
        ? diag::HealthCheck::Status::Error
        : (diagnostics.background_pending > 0
            ? diag::HealthCheck::Status::Warning
            : diag::HealthCheck::Status::Ok);
    background_check.message = diagnostics.background_failed > 0
        ? "Background submissions have failures"
        : (diagnostics.background_pending > 0
            ? "Background submissions are pending"
            : "Background submission queue is idle");
    background_check.value = static_cast<f64>(diagnostics.background_pending);
    background_check.unit = "tasks";
    diagnostics.checks.push_back(background_check);

    diag::HealthCheck live_model_check;
    live_model_check.name = "workspace_live_model_instances";
    live_model_check.category = "ml_runtime_workspace";
    live_model_check.status = diagnostics.runtime_snapshot.cold_model_artifacts > 0
        ? diag::HealthCheck::Status::Warning
        : diag::HealthCheck::Status::Ok;
    live_model_check.message = diagnostics.runtime_snapshot.cold_model_artifacts > 0
        ? "Some runtime model artifacts cannot execute until live model instances are reattached"
        : "All runtime model artifacts are executable";
    live_model_check.value = static_cast<f64>(diagnostics.runtime_snapshot.cold_model_artifacts);
    live_model_check.unit = "models";
    diagnostics.checks.push_back(live_model_check);

    return diagnostics;
}

RuntimeGovernanceReport RuntimeWorkspace::governance_report() const {
    RuntimeGovernanceReport report;
    report.workspace_id = workspace_id_;
    report.project_id = project_id_;
    report.schema_version = governance_.schema_version;
    report.generated_at_us = now_us();

    const auto add_finding =
        [&report](RuntimeSeverity severity,
                  RuntimeWorkspaceObjectHandle subject,
                  std::string category,
                  std::string code,
                  std::string message,
                  std::unordered_map<std::string, std::string> attributes = {}) {
        RuntimeGovernanceFinding finding;
        finding.severity = severity;
        finding.subject = subject;
        finding.category = std::move(category);
        finding.code = std::move(code);
        finding.message = std::move(message);
        finding.attributes = std::move(attributes);
        report.findings.push_back(std::move(finding));
        if (severity == RuntimeSeverity::Error) {
            report.readiness = RuntimeGovernanceReadiness::Blocked;
        } else if (severity == RuntimeSeverity::Warning &&
                   report.readiness == RuntimeGovernanceReadiness::Ready) {
            report.readiness = RuntimeGovernanceReadiness::AttentionRequired;
        }
    };

    const RuntimeDiagnosticsSnapshot runtime_snapshot = runtime_.diagnostics();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        report.formal_models = static_cast<i64>(models_.size());
        report.formal_workflows = static_cast<i64>(workflows_.size());
        report.published_tensors = static_cast<i64>(tensors_.size());
        report.recorded_executions = static_cast<i64>(executions_.size());
        report.tracked_batches = static_cast<i64>(batches_.size());
        report.tracked_recoveries = static_cast<i64>(recoveries_.size());
        report.tracked_background_tasks = static_cast<i64>(background_tasks_.size());
        report.bridge_bindings = static_cast<i64>(bridge_bindings_.size());

        for (const auto& [model_id, model] : models_) {
            const auto revision_it = model_revisions_.find(model_id);
            const i64 revision_count = revision_it == model_revisions_.end()
                ? 0
                : static_cast<i64>(revision_it->second.size());
            report.model_revision_records += revision_count;
            if (revision_count == 0) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Model, model_id.raw()),
                            "version",
                            "missing_model_revision",
                            "Model is missing formal revision history",
                            {{"model_id", model_id.to_string()},
                             {"runtime_name", model.artifact.runtime_name}});
            } else if (revision_it->second.back().version.version_id != model.version.version_id) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Model, model_id.raw()),
                            "version",
                            "model_revision_drift",
                            "Model active version is not the latest formal revision",
                            {{"model_id", model_id.to_string()},
                             {"active_version_id", model.version.version_id.to_string()},
                             {"latest_revision_version_id",
                              revision_it->second.back().version.version_id.to_string()}});
            }

            if (governance_.require_project_binding && !model.route.has_project_binding()) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Model, model_id.raw()),
                            "route",
                            "model_missing_project_route",
                            "Model object is not bound to a project route",
                            {{"model_id", model_id.to_string()}});
            }
        }

        for (const auto& [workflow_id, workflow] : workflows_) {
            const auto revision_it = workflow_revisions_.find(workflow_id);
            const i64 revision_count = revision_it == workflow_revisions_.end()
                ? 0
                : static_cast<i64>(revision_it->second.size());
            report.workflow_revision_records += revision_count;
            if (revision_count == 0) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Workflow, workflow_id.raw()),
                            "version",
                            "missing_workflow_revision",
                            "Workflow is missing formal revision history",
                            {{"workflow_id", workflow_id.to_string()},
                             {"workflow_name", workflow.name}});
            } else if (revision_it->second.back().version.version_id != workflow.version.version_id) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Workflow, workflow_id.raw()),
                            "version",
                            "workflow_revision_drift",
                            "Workflow active version is not the latest formal revision",
                            {{"workflow_id", workflow_id.to_string()},
                             {"active_version_id", workflow.version.version_id.to_string()},
                             {"latest_revision_version_id",
                              revision_it->second.back().version.version_id.to_string()}});
            }

            if (governance_.require_project_binding && !workflow.route.has_project_binding()) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Workflow, workflow_id.raw()),
                            "route",
                            "workflow_missing_project_route",
                            "Workflow object is not bound to a project route",
                            {{"workflow_id", workflow_id.to_string()},
                             {"workflow_name", workflow.name}});
            }

            if (workflow.execution_ids.empty()) {
                add_finding(RuntimeSeverity::Warning,
                            make_handle(RuntimeWorkspaceObjectKind::Workflow, workflow_id.raw()),
                            "execution",
                            "workflow_never_executed",
                            "Workflow has no recorded execution",
                            {{"workflow_id", workflow_id.to_string()},
                             {"workflow_name", workflow.name}});
            }
        }

        std::set<StableId> tensor_lineages_with_current_object;
        for (const auto& [tensor_id, tensor] : tensors_) {
            tensor_lineages_with_current_object.insert(tensor_lineage_id(tensor));
            if (governance_.require_route_for_published_outputs &&
                tensor.artifact.role == TensorArtifactRole::Output &&
                !tensor.route.is_bound()) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Tensor, tensor_id.raw()),
                            "route",
                            "published_tensor_missing_route",
                            "Published tensor is missing lifecycle route bindings",
                            {{"tensor_id", tensor_id.to_string()},
                             {"tensor_name", tensor.artifact.descriptor.name}});
            }
        }

        for (const auto& [lineage_id, revisions] : tensor_revisions_) {
            report.tensor_revision_records += static_cast<i64>(revisions.size());
            if (revisions.empty()) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::TensorRevision, lineage_id),
                            "version",
                            "empty_tensor_lineage",
                            "Tensor revision lineage contains no revisions",
                            {{"lineage_id", lineage_id.to_string()}});
            }
            if (!tensor_lineages_with_current_object.contains(lineage_id)) {
                add_finding(RuntimeSeverity::Warning,
                            make_handle(RuntimeWorkspaceObjectKind::TensorRevision, lineage_id),
                            "version",
                            "archived_tensor_lineage",
                            "Tensor revision lineage has no current tensor head",
                            {{"lineage_id", lineage_id.to_string()}});
            }
        }

        for (const auto& [execution_id, execution] : executions_) {
            if (execution.state == RuntimeExecutionState::Failed ||
                execution.state == RuntimeExecutionState::Cancelled) {
                ++report.failed_executions;
            }
            if (governance_.require_runtime_audit && execution.audit_ids.empty()) {
                ++report.unaudited_executions;
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Execution, execution_id.raw()),
                            "audit",
                            "execution_missing_runtime_audit",
                            "Execution is missing runtime audit entries",
                            {{"execution_id", execution_id.to_string()},
                             {"workflow_id", execution.workflow_id.to_string()}});
            }
            if (governance_.require_recovery_case_for_failures &&
                execution.state == RuntimeExecutionState::Failed &&
                execution.recovery_id.is_nil()) {
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::Execution, execution_id.raw()),
                            "recovery",
                            "failed_execution_missing_recovery",
                            "Failed execution is missing a recovery case",
                            {{"execution_id", execution_id.to_string()},
                             {"status_code", status_code_name(execution.status_code)}});
            }
            if (!is_terminal_execution_state(execution.state)) {
                add_finding(RuntimeSeverity::Warning,
                            make_handle(RuntimeWorkspaceObjectKind::Execution, execution_id.raw()),
                            "execution",
                            "execution_not_terminal",
                            "Execution has not reached a terminal state",
                            {{"execution_id", execution_id.to_string()}});
            }
        }

        for (const auto& [recovery_id, recovery] : recoveries_) {
            if (is_open_recovery_state(recovery.state)) {
                ++report.pending_recoveries;
                add_finding(RuntimeSeverity::Warning,
                            make_handle(RuntimeWorkspaceObjectKind::Recovery, recovery_id.raw()),
                            "recovery",
                            "recovery_pending",
                            "Recovery case is still open",
                            {{"recovery_id", recovery_id.to_string()},
                             {"execution_id", recovery.execution_id.to_string()}});
            }
        }

        for (const auto& [task_id, task] : background_tasks_) {
            if (is_unresolved_background_task_state(task.state)) {
                ++report.pending_background_tasks;
                add_finding(RuntimeSeverity::Warning,
                            make_handle(RuntimeWorkspaceObjectKind::BackgroundTask, task_id.raw()),
                            "background",
                            "background_task_pending",
                            "Background runtime task has not completed",
                            {{"background_task_id", task_id.to_string()},
                             {"task_name", task.name}});
            } else if (task.state == RuntimeBackgroundTaskState::Failed ||
                       task.state == RuntimeBackgroundTaskState::Cancelled) {
                ++report.failed_background_tasks;
                add_finding(RuntimeSeverity::Error,
                            make_handle(RuntimeWorkspaceObjectKind::BackgroundTask, task_id.raw()),
                            "background",
                            task.state == RuntimeBackgroundTaskState::Cancelled
                                ? "background_task_cancelled"
                                : "background_task_failed",
                            task.last_error.empty()
                                ? "Background runtime task did not complete"
                                : task.last_error,
                            {{"background_task_id", task_id.to_string()},
                             {"task_name", task.name}});
            }
        }

        if (governance_.require_project_binding && project_id_.is_nil()) {
            add_finding(RuntimeSeverity::Error,
                        {},
                        "project",
                        "workspace_missing_project_identity",
                        "Runtime workspace project identity is not set");
        }

        if (runtime_snapshot.cold_model_artifacts > 0) {
            add_finding(RuntimeSeverity::Warning,
                        {},
                        "runtime",
                        "cold_model_artifacts",
                        "Some runtime model artifacts cannot execute until live model instances are reattached",
                        {{"cold_model_artifacts",
                          std::to_string(runtime_snapshot.cold_model_artifacts)}});
        }
    }

    report.lineage_edges = static_cast<i64>(lineage_snapshot().edges.size());
    std::sort(report.findings.begin(),
              report.findings.end(),
              [](const RuntimeGovernanceFinding& lhs,
                 const RuntimeGovernanceFinding& rhs) {
                  if (lhs.severity != rhs.severity) {
                      return static_cast<i32>(lhs.severity) >
                             static_cast<i32>(rhs.severity);
                  }
                  if (lhs.category != rhs.category) {
                      return lhs.category < rhs.category;
                  }
                  if (lhs.code != rhs.code) {
                      return lhs.code < rhs.code;
                  }
                  const auto lhs_subject =
                      std::string(subject_kind_name(lhs.subject.kind)) + ":" +
                      lhs.subject.id.to_string();
                  const auto rhs_subject =
                      std::string(subject_kind_name(rhs.subject.kind)) + ":" +
                      rhs.subject.id.to_string();
                  return lhs_subject < rhs_subject;
              });
    return report;
}

Result<void> RuntimeWorkspace::validate() const {
    if (governance_.require_project_binding && project_id_.is_nil()) {
        return Status::failed_precondition("Runtime workspace project identity is not set", std::string(kDomain));
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const bool enforce_project_route_governance =
        governance_.require_project_binding && !project_id_.is_nil();
    const auto workspace_project_id = project_id_.raw();
    const auto find_linked_recovery =
        [&](const RuntimeExecutionObjectId& execution_id,
            const RuntimeExecutionObject& execution) -> Result<const RuntimeRecoveryCase*> {
        if (execution.recovery_id.is_nil()) {
            return static_cast<const RuntimeRecoveryCase*>(nullptr);
        }
        const auto recovery_it = recoveries_.find(execution.recovery_id);
        if (recovery_it == recoveries_.end()) {
            return Status::data_loss("Execution references a missing recovery case", std::string(kDomain));
        }
        if (recovery_it->second.execution_id != execution_id) {
            return Status::data_loss("Execution recovery case references the wrong execution",
                                     std::string(kDomain));
        }
        if (recovery_it->second.workflow_id != execution.workflow_id) {
            return Status::data_loss("Execution recovery case references the wrong workflow",
                                     std::string(kDomain));
        }
        return &recovery_it->second;
    };
    const auto make_recovery_bridge_project_mismatch_status =
        [&](const RuntimeRecoveryCase* recovery,
            const StableId& resolved_project_id) -> std::optional<Status> {
        if (recovery == nullptr) {
            return std::nullopt;
        }
        for (const auto& bridge : recovery->bridges) {
            if (!bridge.object_id.is_nil()) {
                return Status::failed_precondition(
                    "Bridge object_id key '" + bridge.object_id.to_string() +
                        "' subject type 'Recovery' resolved project '" +
                        resolved_project_id.to_string() +
                        "' but workspace project is '" +
                        workspace_project_id.to_string() + "'",
                    std::string(kDomain));
            }
            if (!bridge.external_key.empty()) {
                return Status::failed_precondition(
                    "Bridge external_key key '" + bridge.external_key +
                        "' subject type 'Recovery' resolved project '" +
                        resolved_project_id.to_string() +
                        "' but workspace project is '" +
                        workspace_project_id.to_string() + "'",
                    std::string(kDomain));
            }
        }
        return std::nullopt;
    };
    const auto has_live_background_handle = [&](RuntimeBackgroundTaskId task_id) {
        return std::any_of(background_task_handles_.begin(),
                           background_task_handles_.end(),
                           [&](const auto& entry) { return entry.second == task_id; });
    };

    for (const auto& [id, model] : models_) {
        if (runtime_.find_model(id) == nullptr) {
            return Status::data_loss("Formal model object lost its runtime artifact", std::string(kDomain));
        }
        HOLA_TRY(validate_lifecycle_state(model.lifecycle));
        HOLA_TRY(model.route.validate());
        HOLA_TRY(validate_bridges(model.bridges));
        if (governance_.require_project_binding && !model.route.has_project_binding()) {
            return Status::failed_precondition("Model object is not bound to a project route", std::string(kDomain));
        }
        if (enforce_project_route_governance) {
            auto model_project_id = require_project_anchor(model.route, "Model");
            if (!model_project_id.ok()) {
                return model_project_id.error();
            }
            if (model_project_id.value() != workspace_project_id) {
                return Status::failed_precondition(
                    "Model project route does not match the workspace project",
                    std::string(kDomain));
            }
        }
        auto revision_it = model_revisions_.find(id);
        if (revision_it == model_revisions_.end() || revision_it->second.empty()) {
            return Status::data_loss("Model object is missing revision history", std::string(kDomain));
        }
        for (const auto& revision : revision_it->second) {
            if (revision.model_id != id) {
                return Status::data_loss("Model revision references the wrong model id", std::string(kDomain));
            }
            HOLA_TRY(validate_lifecycle_state(revision.lifecycle));
            HOLA_TRY(revision.route.validate());
            HOLA_TRY(validate_bridges(revision.bridges));
            if (enforce_project_route_governance) {
                auto revision_project_id = require_project_anchor(revision.route, "Model revision");
                if (!revision_project_id.ok()) {
                    return revision_project_id.error();
                }
                if (revision_project_id.value() != workspace_project_id) {
                    return Status::failed_precondition(
                        "Model revision project route does not match the workspace project",
                        std::string(kDomain));
                }
            }
        }
        if (revision_it->second.back().version.version_id != model.version.version_id) {
            return Status::data_loss("Model revision history does not match the active version", std::string(kDomain));
        }
    }

    for (const auto& [id, workflow] : workflows_) {
        if (!models_.contains(workflow.model_id)) {
            return Status::data_loss("Workflow references a missing model object", std::string(kDomain));
        }
        HOLA_TRY(validate_lifecycle_state(workflow.lifecycle));
        HOLA_TRY(workflow.route.validate());
        HOLA_TRY(validate_unique_contract_names(workflow.input_contracts, "input"));
        HOLA_TRY(validate_unique_contract_names(workflow.output_contracts, "output"));
        HOLA_TRY(validate_bridges(workflow.bridges));
        if (governance_.require_project_binding && !workflow.route.has_project_binding()) {
            return Status::failed_precondition("Workflow is not bound to a project route", std::string(kDomain));
        }
        if (enforce_project_route_governance) {
            auto workflow_project_id = require_project_anchor(workflow.route, "Workflow");
            if (!workflow_project_id.ok()) {
                return workflow_project_id.error();
            }
            if (workflow_project_id.value() != workspace_project_id) {
                return Status::failed_precondition(
                    "Workflow project route does not match the workspace project",
                    std::string(kDomain));
            }
        }
        std::set<std::string> output_contract_names;
        for (const auto& contract : workflow.output_contracts) {
            output_contract_names.insert(contract.name);
        }
        for (const auto& [output_name, tensor_id] : workflow.output_heads) {
            if (!output_contract_names.contains(output_name)) {
                return Status::data_loss("Workflow output head is not declared by output contracts",
                                         std::string(kDomain));
            }
            const auto tensor_it = tensors_.find(tensor_id);
            if (tensor_it == tensors_.end()) {
                return Status::data_loss("Workflow output head references a missing tensor", std::string(kDomain));
            }
            const auto& tensor = tensor_it->second;
            if (tensor.artifact.role != TensorArtifactRole::Output) {
                return Status::data_loss("Workflow output head references a tensor that is not an output",
                                         std::string(kDomain));
            }
            if (tensor.workflow_id != workflow.id) {
                return Status::data_loss("Workflow output head references a tensor owned by another workflow",
                                         std::string(kDomain));
            }
            if (tensor.execution_id.is_nil()) {
                return Status::data_loss("Workflow output head references a tensor without an execution",
                                         std::string(kDomain));
            }
            if (tensor.artifact.descriptor.name != output_name) {
                return Status::data_loss("Workflow output head drifted from its tensor descriptor name",
                                         std::string(kDomain));
            }
            const auto execution_it = executions_.find(tensor.execution_id);
            if (execution_it == executions_.end()) {
                return Status::data_loss("Workflow output head references a missing execution provenance",
                                         std::string(kDomain));
            }
            if (execution_it->second.workflow_id != workflow.id) {
                return Status::data_loss("Workflow output head references an execution owned by another workflow",
                                         std::string(kDomain));
            }
            if (execution_it->second.state != RuntimeExecutionState::Completed) {
                return Status::data_loss("Workflow output head references a non-completed execution provenance",
                                         std::string(kDomain));
            }
            if (std::find(execution_it->second.output_tensor_ids.begin(),
                          execution_it->second.output_tensor_ids.end(),
                          tensor_id) == execution_it->second.output_tensor_ids.end()) {
                return Status::data_loss(
                    "Workflow output head references a tensor not indexed by its execution outputs",
                    std::string(kDomain));
            }
            if (std::find(workflow.execution_ids.begin(),
                          workflow.execution_ids.end(),
                          tensor.execution_id) == workflow.execution_ids.end()) {
                return Status::data_loss(
                    "Workflow output head execution provenance is not indexed by the workflow",
                    std::string(kDomain));
            }
        }
        auto revision_it = workflow_revisions_.find(id);
        if (revision_it == workflow_revisions_.end() || revision_it->second.empty()) {
            return Status::data_loss("Workflow object is missing revision history", std::string(kDomain));
        }
        for (const auto& revision : revision_it->second) {
            if (revision.workflow_id != id) {
                return Status::data_loss("Workflow revision references the wrong workflow id", std::string(kDomain));
            }
            if (revision.model_id.is_nil() || !models_.contains(revision.model_id)) {
                return Status::data_loss("Workflow revision references a missing model object", std::string(kDomain));
            }
            if (!revision.model_version_id.is_nil()) {
                const auto model_revision_it = model_revisions_.find(revision.model_id);
                if (model_revision_it == model_revisions_.end() ||
                    !find_revision_by_version_id(model_revision_it->second,
                                                 revision.model_version_id)
                         .has_value()) {
                    return Status::data_loss("Workflow revision references a missing model revision",
                                             std::string(kDomain));
                }
            }
            HOLA_TRY(validate_lifecycle_state(revision.lifecycle));
            HOLA_TRY(revision.route.validate());
            HOLA_TRY(validate_bridges(revision.bridges));
            HOLA_TRY(validate_unique_contract_names(revision.input_contracts, "input"));
            HOLA_TRY(validate_unique_contract_names(revision.output_contracts, "output"));
            if (enforce_project_route_governance) {
                auto revision_project_id = require_project_anchor(revision.route, "Workflow revision");
                if (!revision_project_id.ok()) {
                    return revision_project_id.error();
                }
                if (revision_project_id.value() != workspace_project_id) {
                    return Status::failed_precondition(
                        "Workflow revision project route does not match the workspace project",
                        std::string(kDomain));
                }
            }
        }
        if (revision_it->second.back().version.version_id != workflow.version.version_id) {
            return Status::data_loss("Workflow revision history does not match the active version", std::string(kDomain));
        }
        const auto model_it = models_.find(workflow.model_id);
        if (model_it == models_.end() ||
            std::find(model_it->second.workflow_ids.begin(),
                      model_it->second.workflow_ids.end(),
                      id) == model_it->second.workflow_ids.end()) {
            return Status::data_loss("Workflow is not indexed by its owning model", std::string(kDomain));
        }
        if (!workflow.last_execution_id.is_nil()) {
            const auto execution_it = executions_.find(workflow.last_execution_id);
            if (execution_it == executions_.end()) {
                return Status::data_loss("Workflow last execution references a missing execution",
                                         std::string(kDomain));
            }
            if (execution_it->second.workflow_id != id) {
                return Status::data_loss("Workflow last execution references the wrong workflow",
                                         std::string(kDomain));
            }
            if (std::find(workflow.execution_ids.begin(),
                          workflow.execution_ids.end(),
                          workflow.last_execution_id) == workflow.execution_ids.end()) {
                return Status::data_loss("Workflow last execution is not indexed in workflow execution history",
                                         std::string(kDomain));
            }
        }
        std::set<RuntimeExecutionObjectId> indexed_execution_ids;
        for (const auto& execution_id : workflow.execution_ids) {
            if (!indexed_execution_ids.insert(execution_id).second) {
                return Status::data_loss("Workflow execution history contains duplicate execution ids",
                                         std::string(kDomain));
            }
            const auto execution_it = executions_.find(execution_id);
            if (execution_it == executions_.end()) {
                return Status::data_loss("Workflow execution history references a missing execution",
                                         std::string(kDomain));
            }
            if (execution_it->second.workflow_id != id) {
                return Status::data_loss("Workflow execution history references the wrong workflow",
                                         std::string(kDomain));
            }
        }
        if (workflow.execution_ids.empty()) {
            if (!workflow.last_execution_id.is_nil()) {
                return Status::data_loss("Workflow last execution is set but workflow execution history is empty",
                                         std::string(kDomain));
            }
        } else {
            if (workflow.last_execution_id.is_nil()) {
                return Status::failed_precondition("Workflow execution history is missing a last execution",
                                                   std::string(kDomain));
            }
            if (workflow.last_execution_id != workflow.execution_ids.back()) {
                return Status::data_loss("Workflow last execution does not match workflow execution history",
                                         std::string(kDomain));
            }
        }
    }

    for (const auto& [id, tensor] : tensors_) {
        if (runtime_.find_tensor(id) == nullptr) {
            return Status::data_loss("Formal tensor object lost its runtime tensor artifact", std::string(kDomain));
        }
        HOLA_TRY(validate_lifecycle_state(tensor.lifecycle));
        HOLA_TRY(tensor.route.validate());
        const RuntimeExecutionObject* owning_execution = nullptr;
        const RuntimeRecoveryCase* owning_execution_recovery = nullptr;
        if (!tensor.execution_id.is_nil()) {
            auto execution_it = executions_.find(tensor.execution_id);
            if (execution_it == executions_.end()) {
                return Status::data_loss("Tensor references a missing execution", std::string(kDomain));
            }
            owning_execution = &execution_it->second;
            auto linked_recovery = find_linked_recovery(tensor.execution_id, *owning_execution);
            if (!linked_recovery.ok()) {
                return linked_recovery.error();
            }
            owning_execution_recovery = linked_recovery.value();
            if (std::find(owning_execution->output_tensor_ids.begin(),
                          owning_execution->output_tensor_ids.end(),
                          id) == owning_execution->output_tensor_ids.end()) {
                return Status::data_loss("Tensor is not indexed by its owning execution outputs",
                                         std::string(kDomain));
            }
        }
        if (enforce_project_route_governance) {
            auto tensor_project_id = require_project_anchor(tensor.route, "Tensor");
            if (!tensor_project_id.ok()) {
                return tensor_project_id.error();
            }
            if (tensor_project_id.value() != workspace_project_id) {
                return Status::failed_precondition(
                    "Tensor project route does not match the workspace project",
                    std::string(kDomain));
            }
            if (owning_execution != nullptr) {
                auto execution_project_id = require_project_anchor(
                    owning_execution->route,
                    "Tensor owning execution");
                if (!execution_project_id.ok()) {
                    return execution_project_id.error();
                }
                if (tensor_project_id.value() != execution_project_id.value()) {
                    if (const auto bridge_status = make_recovery_bridge_project_mismatch_status(
                            owning_execution_recovery,
                            execution_project_id.value());
                        bridge_status.has_value()) {
                        return bridge_status.value();
                    }
                    return Status::failed_precondition(
                        "Tensor project route drifted from its owning execution",
                        std::string(kDomain));
                }
            } else if (!tensor.workflow_id.is_nil()) {
                auto workflow_it = workflows_.find(tensor.workflow_id);
                if (workflow_it == workflows_.end()) {
                    return Status::data_loss("Tensor references a missing workflow", std::string(kDomain));
                }
                auto workflow_project_id = require_project_anchor(
                    workflow_it->second.route,
                    "Tensor owning workflow");
                if (!workflow_project_id.ok()) {
                    return workflow_project_id.error();
                }
                if (tensor_project_id.value() != workflow_project_id.value()) {
                    return Status::failed_precondition(
                        "Tensor project route drifted from its owning workflow",
                        std::string(kDomain));
                }
            }
        }
        if (governance_.require_route_for_published_outputs &&
            tensor.artifact.role == TensorArtifactRole::Output &&
            !tensor.route.is_bound()) {
            return Status::failed_precondition("Published tensor is missing lifecycle route bindings", std::string(kDomain));
        }
        HOLA_TRY(validate_bridges(tensor.bridges));
    }

    std::set<StableId> indexed_tensor_revision_ids;
    for (const auto& [lineage_id, revisions] : tensor_revisions_) {
        if (lineage_id.is_nil()) {
            return Status::data_loss("Tensor revision history is indexed by an empty lineage id",
                                     std::string(kDomain));
        }
        if (revisions.empty()) {
            return Status::data_loss("Tensor revision history contains an empty lineage",
                                     std::string(kDomain));
        }
        for (const auto& revision : revisions) {
            if (revision.revision_id.is_nil()) {
                return Status::data_loss("Tensor revision is missing its revision id",
                                         std::string(kDomain));
            }
            if (!indexed_tensor_revision_ids.insert(revision.revision_id).second) {
                return Status::data_loss("Tensor revision id is duplicated",
                                         std::string(kDomain));
            }
            if (revision.tensor_id.is_nil()) {
                return Status::data_loss("Tensor revision is missing its tensor id",
                                         std::string(kDomain));
            }
            const auto tensor_it = tensors_.find(revision.tensor_id);
            if (tensor_it == tensors_.end()) {
                return Status::data_loss("Tensor revision references a missing tensor object",
                                         std::string(kDomain));
            }
            if (revision.artifact.id != revision.tensor_id) {
                return Status::data_loss("Tensor revision artifact id does not match its tensor id",
                                         std::string(kDomain));
            }
            if (tensor_lineage_id(revision) != lineage_id) {
                return Status::data_loss("Tensor revision is indexed under the wrong lineage",
                                         std::string(kDomain));
            }
            HOLA_TRY(validate_lifecycle_state(revision.lifecycle));
            HOLA_TRY(revision.route.validate());
            HOLA_TRY(validate_bridges(revision.bridges));
        }
    }

    for (const auto& [id, tensor] : tensors_) {
        const auto lineage_id = tensor_lineage_id(tensor);
        const auto revisions_it = tensor_revisions_.find(lineage_id);
        if (revisions_it == tensor_revisions_.end()) {
            return Status::data_loss("Tensor object is missing its revision history",
                                     std::string(kDomain));
        }
        const auto revision_it = std::find_if(
            revisions_it->second.begin(),
            revisions_it->second.end(),
            [&id, &tensor](const RuntimeTensorRevisionRecord& revision) {
                return revision.tensor_id == id &&
                       revision.version.version_id == tensor.version.version_id;
            });
        if (revision_it == revisions_it->second.end()) {
            return Status::data_loss("Tensor object current version has no revision record",
                                     std::string(kDomain));
        }
    }

    for (const auto& [id, execution] : executions_) {
        auto workflow_it = workflows_.find(execution.workflow_id);
        if (workflow_it == workflows_.end()) {
            return Status::data_loss("Execution references a missing workflow", std::string(kDomain));
        }
        if (std::find(workflow_it->second.execution_ids.begin(),
                      workflow_it->second.execution_ids.end(),
                      id) == workflow_it->second.execution_ids.end()) {
            return Status::data_loss("Execution is not indexed by its owning workflow", std::string(kDomain));
        }
        std::set<RuntimeTensorId> indexed_output_tensor_ids;
        for (const auto& tensor_id : execution.output_tensor_ids) {
            if (!indexed_output_tensor_ids.insert(tensor_id).second) {
                return Status::data_loss("Execution output list contains duplicate tensor ids",
                                         std::string(kDomain));
            }
            const auto tensor_it = tensors_.find(tensor_id);
            if (tensor_it == tensors_.end()) {
                return Status::data_loss("Execution output references a missing tensor", std::string(kDomain));
            }
            if (tensor_it->second.execution_id != id) {
                return Status::data_loss("Execution output tensor references the wrong execution",
                                         std::string(kDomain));
            }
            if (tensor_it->second.workflow_id != execution.workflow_id) {
                return Status::data_loss("Execution output tensor references the wrong workflow",
                                         std::string(kDomain));
            }
        }
        for (const auto& [output_name, tensor_id] : execution.output_heads) {
            if (!indexed_output_tensor_ids.contains(tensor_id)) {
                return Status::data_loss(
                    "Execution output head references a tensor outside the execution outputs",
                    std::string(kDomain));
            }
            const auto tensor_it = tensors_.find(tensor_id);
            if (tensor_it == tensors_.end()) {
                return Status::data_loss("Execution output head references a missing tensor",
                                         std::string(kDomain));
            }
            if (tensor_it->second.artifact.descriptor.name != output_name) {
                return Status::data_loss("Execution output head name drifted from the tensor descriptor",
                                         std::string(kDomain));
            }
        }
        HOLA_TRY(validate_lifecycle_state(execution.lifecycle));
        HOLA_TRY(execution.route.validate());
        HOLA_TRY(validate_bridges(execution.bridges));
        auto linked_recovery = find_linked_recovery(id, execution);
        if (!linked_recovery.ok()) {
            return linked_recovery.error();
        }
        if (enforce_project_route_governance) {
            auto execution_project_id = require_project_anchor(execution.route, "Execution");
            if (!execution_project_id.ok()) {
                return execution_project_id.error();
            }
            if (execution_project_id.value() != workspace_project_id) {
                if (const auto bridge_status = make_recovery_bridge_project_mismatch_status(
                        linked_recovery.value(),
                        execution_project_id.value());
                    bridge_status.has_value()) {
                    return bridge_status.value();
                }
                return Status::failed_precondition(
                    "Execution project route does not match the workspace project",
                    std::string(kDomain));
            }
            auto workflow_project_id = require_project_anchor(
                workflow_it->second.route,
                "Execution owning workflow");
            if (!workflow_project_id.ok()) {
                return workflow_project_id.error();
            }
            if (execution_project_id.value() != workflow_project_id.value()) {
                return Status::failed_precondition(
                    "Execution project route drifted from its owning workflow",
                    std::string(kDomain));
            }
        }
        if (execution.workflow_version_id.is_nil() || execution.model_version_id.is_nil()) {
            return Status::failed_precondition("Execution is missing frozen workflow/model version references", std::string(kDomain));
        }
        if (governance_.require_runtime_audit && execution.audit_ids.empty()) {
            return Status::failed_precondition("Execution is missing runtime audit entries", std::string(kDomain));
        }
        if (execution.input_tensor_ids.size() != execution.input_bindings.size()) {
            return Status::data_loss("Execution input tensor index length does not match input bindings",
                                     std::string(kDomain));
        }
        for (std::size_t index = 0; index < execution.input_tensor_ids.size(); ++index) {
            const auto& tensor_id = execution.input_tensor_ids[index];
            const auto& binding = execution.input_bindings[index];
            if (tensor_id != binding.tensor_id) {
                return Status::data_loss(
                    "Execution input tensor index drifted from indexed input bindings",
                    std::string(kDomain));
            }
            if (!tensors_.contains(tensor_id)) {
                return Status::data_loss("Execution input tensor index references a missing tensor",
                                         std::string(kDomain));
            }
        }
        if (governance_.require_contract_validation) {
            std::unordered_map<std::string, TensorArtifactDescriptor> input_descriptors;
            for (const auto& binding : execution.input_bindings) {
                auto tensor_it = tensors_.find(binding.tensor_id);
                if (tensor_it == tensors_.end()) {
                    return Status::data_loss("Execution input binding references a missing tensor", std::string(kDomain));
                }
                if (!input_descriptors.emplace(binding.name, tensor_it->second.artifact.descriptor).second) {
                    return Status(StatusCode::AlreadyExists,
                                  "Execution input contract names are not unique",
                                  std::string(kDomain));
                }
            }
            HOLA_TRY(validate_contract_descriptors(workflow_it->second.input_contracts,
                                                   input_descriptors,
                                                   "input",
                                                   kDomain));
        }
        if (governance_.require_contract_validation &&
            execution.state == RuntimeExecutionState::Completed) {
            std::unordered_map<std::string, TensorArtifactDescriptor> output_descriptors;
            for (const auto& tensor_id : execution.output_tensor_ids) {
                auto tensor_it = tensors_.find(tensor_id);
                if (tensor_it == tensors_.end()) {
                    return Status::data_loss("Execution output references a missing tensor", std::string(kDomain));
                }
                const auto& descriptor = tensor_it->second.artifact.descriptor;
                if (!output_descriptors.emplace(descriptor.name, descriptor).second) {
                    return Status(StatusCode::AlreadyExists,
                                  "Execution output contract names are not unique",
                                  std::string(kDomain));
                }
            }
            HOLA_TRY(validate_contract_descriptors(workflow_it->second.output_contracts,
                                                   output_descriptors,
                                                   "output",
                                                   kDomain));
        }
        if (governance_.require_recovery_case_for_failures &&
            execution.state == RuntimeExecutionState::Failed &&
            execution.recovery_id.is_nil()) {
            return Status::failed_precondition("Failed execution is missing a recovery case", std::string(kDomain));
        }
        (void)id;
    }

    for (const auto& [_, batch] : batches_) {
        HOLA_TRY(validate_lifecycle_state(batch.lifecycle));
        HOLA_TRY(batch.route.validate());
        HOLA_TRY(validate_bridges(batch.bridges));
        Result<StableId> batch_project_id = StableId{};
        if (enforce_project_route_governance) {
            batch_project_id = require_project_anchor(batch.route, "Batch");
            if (!batch_project_id.ok()) {
                return batch_project_id.error();
            }
            if (batch_project_id.value() != workspace_project_id) {
                return Status::failed_precondition(
                    "Batch project route does not match the workspace project",
                    std::string(kDomain));
            }
        }
        if (!batch.runtime_batch_id.is_nil() &&
            runtime_.find_batch(batch.runtime_batch_id) == nullptr &&
            batch.submission_state != RuntimeBackgroundTaskState::Failed) {
            return Status::data_loss("Batch record lost its runtime batch state", std::string(kDomain));
        }
        for (const auto& item : batch.items) {
            if (!item.execution_id.is_nil() &&
                !executions_.contains(item.execution_id) &&
                !pending_executions_.contains(item.execution_id)) {
                return Status::data_loss("Batch item execution handle is missing", std::string(kDomain));
            }
            if (item.workflow_version_id.is_nil()) {
                return Status::failed_precondition("Batch item is missing a frozen workflow version", std::string(kDomain));
            }
            if (enforce_project_route_governance && !item.execution_id.is_nil()) {
                auto execution_it = executions_.find(item.execution_id);
                if (execution_it != executions_.end()) {
                    auto execution_project_id = require_project_anchor(
                        execution_it->second.route,
                        "Batch referenced execution");
                    if (!execution_project_id.ok()) {
                        return execution_project_id.error();
                    }
                    if (batch_project_id.value() != execution_project_id.value()) {
                        return Status::failed_precondition(
                            "Batch project route drifted from a referenced execution",
                            std::string(kDomain));
                    }
                } else {
                    auto pending_it = pending_executions_.find(item.execution_id);
                    if (pending_it != pending_executions_.end()) {
                        auto pending_project_id = require_project_anchor(
                            pending_it->second.route,
                            "Batch pending execution");
                        if (!pending_project_id.ok()) {
                            return pending_project_id.error();
                        }
                        if (batch_project_id.value() != pending_project_id.value()) {
                            return Status::failed_precondition(
                                "Batch project route drifted from a pending execution",
                                std::string(kDomain));
                        }
                    }
                }
            }
        }
    }

    for (const auto& [_, recovery] : recoveries_) {
        if (recovery.workflow_id.is_nil()) {
            return Status::failed_precondition("Recovery case is missing a workflow reference",
                                               std::string(kDomain));
        }
        if (!workflows_.contains(recovery.workflow_id)) {
            return Status::data_loss("Recovery case references a missing workflow", std::string(kDomain));
        }
        const auto execution_it = executions_.find(recovery.execution_id);
        if (execution_it == executions_.end()) {
            return Status::data_loss("Recovery case references a missing execution", std::string(kDomain));
        }
        if (execution_it->second.workflow_id != recovery.workflow_id) {
            return Status::data_loss("Recovery source execution references the wrong workflow",
                                     std::string(kDomain));
        }
        if (recovery.state == RuntimeRecoveryState::Applied &&
            recovery.applied_execution_id.is_nil()) {
            return Status::failed_precondition(
                "Applied recovery case is missing an applied execution",
                std::string(kDomain));
        }
        if (!recovery.applied_execution_id.is_nil()) {
            const auto applied_execution_it = executions_.find(recovery.applied_execution_id);
            if (applied_execution_it == executions_.end()) {
                return Status::data_loss("Recovery case references a missing applied execution",
                                         std::string(kDomain));
            }
            if (applied_execution_it->second.workflow_id != recovery.workflow_id) {
                return Status::data_loss("Recovery applied execution references the wrong workflow",
                                         std::string(kDomain));
            }
        }
        HOLA_TRY(validate_bridges(recovery.bridges));
    }

    const auto expected_bridge_registry = derive_declared_bridge_registry(
        models_,
        model_revisions_,
        workflows_,
        workflow_revisions_,
        tensors_,
        tensor_revisions_,
        executions_,
        batches_,
        recoveries_);
    HOLA_TRY(validate_bridge_binding_registry(bridge_bindings_, expected_bridge_registry));
    HOLA_TRY(validate_bridge_subject_index(
        bridge_object_index_,
        expected_bridge_registry.object_index,
        expected_bridge_registry.known_subjects,
        "object_id",
        [](const StableId& object_id) {
            return "'" + object_id.to_string() + "'";
        }));
    HOLA_TRY(validate_bridge_subject_index(
        bridge_external_index_,
        expected_bridge_registry.external_index,
        expected_bridge_registry.known_subjects,
        "external_key",
        [](const std::string& external_key) {
            return "'" + external_key + "'";
        }));
    if (enforce_project_route_governance) {
        const auto validate_bridge_subject_projects =
            [&](const auto& subject_index, std::string_view label, auto format_key) -> Result<void> {
            for (const auto& [key, subjects] : subject_index) {
                const auto formatted_key = format_key(key);
                StableId bridge_project_id;
                std::string bridge_subject_type;
                for (const auto& subject : subjects) {
                    const auto subject_type = std::string(subject_kind_name(subject.kind));
                    auto subject_project_id = derive_subject_project_anchor(
                        subject,
                        models_,
                        model_revisions_,
                        workflows_,
                        workflow_revisions_,
                        tensors_,
                        executions_,
                        batches_,
                        recoveries_);
                    if (!subject_project_id.ok()) {
                        return Status(
                            subject_project_id.error().code(),
                            "Bridge " + std::string(label) + " key " + formatted_key +
                                " subject type '" + subject_type +
                                "' failed project anchor resolution: " +
                                subject_project_id.error().message(),
                            std::string(kDomain));
                    }
                    if (subject_project_id.value().is_nil()) {
                        return Status::failed_precondition(
                            "Bridge " + std::string(label) + " key " + formatted_key +
                                " subject type '" + subject_type +
                                "' resolved an empty project id",
                            std::string(kDomain));
                    }
                    if (bridge_project_id.is_nil()) {
                        bridge_project_id = subject_project_id.value();
                        bridge_subject_type = subject_type;
                    } else if (subject_project_id.value() != bridge_project_id) {
                        return Status::failed_precondition(
                            "Bridge " + std::string(label) + " key " + formatted_key +
                                " mixes subject type '" + subject_type + "' project '" +
                                subject_project_id.value().to_string() +
                                "' with subject type '" + bridge_subject_type + "' project '" +
                                bridge_project_id.to_string() + "'",
                            std::string(kDomain));
                    }
                    if (subject_project_id.value() != workspace_project_id) {
                        return Status::failed_precondition(
                            "Bridge " + std::string(label) + " key " + formatted_key +
                                " subject type '" + subject_type + "' resolved project '" +
                                subject_project_id.value().to_string() +
                                "' but workspace project is '" +
                                workspace_project_id.to_string() + "'",
                            std::string(kDomain));
                    }
                }
            }
            return {};
        };
        HOLA_TRY(validate_bridge_subject_projects(
            bridge_object_index_,
            "object_id",
            [](const StableId& object_id) {
                return "'" + object_id.to_string() + "'";
            }));
        HOLA_TRY(validate_bridge_subject_projects(
            bridge_external_index_,
            "external_key",
            [](const std::string& external_key) {
                return "'" + external_key + "'";
            }));
    }

    for (const auto& [task_id, task] : background_tasks_) {
        if (!task.subject.is_valid()) {
            continue;
        }
        switch (task.subject.kind) {
        case RuntimeWorkspaceObjectKind::Workflow:
            if (!workflows_.contains(RuntimeWorkflowId(task.subject.id))) {
                return Status::data_loss("Background task references a missing workflow subject", std::string(kDomain));
            }
            break;
        case RuntimeWorkspaceObjectKind::Batch:
            if (!batches_.contains(RuntimeBatchRecordId(task.subject.id))) {
                return Status::data_loss("Background task references a missing batch subject", std::string(kDomain));
            }
            break;
        default:
            break;
        }

        if (!is_resumable_background_task_state(task.state)) {
            continue;
        }

        switch (task.kind) {
        case RuntimeBackgroundTaskKind::WorkflowSubmission: {
            const auto payload_it =
                task.metadata.find(std::string(kPreparedExecutionMetadataKey));
            if (payload_it == task.metadata.end() || payload_it->second.empty()) {
                if (has_live_background_handle(task_id)) {
                    break;
                }
                return Status::data_loss(
                    "Resumable background workflow task is missing its prepared execution payload",
                    std::string(kDomain));
            }

            auto prepared = deserialize_prepared_execution(payload_it->second);
            if (!prepared.ok()) {
                return prepared.error().with_context("background workflow validation");
            }

            if (task.subject.kind != RuntimeWorkspaceObjectKind::Workflow) {
                return Status::data_loss(
                    "Background workflow task is not bound to a workflow subject",
                    std::string(kDomain));
            }
            if (task.execution_id.is_nil()) {
                return Status::data_loss(
                    "Background workflow task is missing its execution id",
                    std::string(kDomain));
            }

            if (prepared.value().context.workflow_id.is_nil() ||
                prepared.value().context.workflow_id.raw() != task.subject.id) {
                return Status::data_loss(
                    "Background workflow task subject does not match its prepared execution payload",
                    std::string(kDomain));
            }
            if (prepared.value().plan.id.is_nil() ||
                prepared.value().plan.id != task.execution_id) {
                return Status::data_loss(
                    "Background workflow task execution id does not match its prepared execution payload",
                    std::string(kDomain));
            }
            if (!executions_.contains(task.execution_id)) {
                const auto pending_it = pending_executions_.find(task.execution_id);
                if (pending_it == pending_executions_.end()) {
                    return Status::data_loss(
                        "Resumable background workflow task is missing its pending execution placeholder",
                        std::string(kDomain));
                }
                if (!is_matching_prepared_execution(pending_it->second, prepared.value())) {
                    return Status::data_loss(
                        "Background workflow task pending execution drifted from its prepared execution payload",
                        std::string(kDomain));
                }
            }
            break;
        }
        case RuntimeBackgroundTaskKind::BatchSubmission: {
            const auto payload_it =
                task.metadata.find(std::string(kPreparedBatchMetadataKey));
            if (payload_it == task.metadata.end() || payload_it->second.empty()) {
                if (has_live_background_handle(task_id)) {
                    break;
                }
                return Status::data_loss(
                    "Resumable background batch task is missing its prepared batch payload",
                    std::string(kDomain));
            }

            auto prepared = deserialize_prepared_batch(payload_it->second);
            if (!prepared.ok()) {
                return prepared.error().with_context("background batch validation");
            }

            if (task.subject.kind != RuntimeWorkspaceObjectKind::Batch) {
                return Status::data_loss(
                    "Background batch task is not bound to a batch subject",
                    std::string(kDomain));
            }
            if (task.batch_id.is_nil()) {
                return Status::data_loss(
                    "Background batch task is missing its batch id",
                    std::string(kDomain));
            }
            if (task.batch_id.raw() != task.subject.id) {
                return Status::data_loss(
                    "Background batch task batch id does not match its batch subject",
                    std::string(kDomain));
            }

            if (prepared.value().batch.id.is_nil() ||
                prepared.value().batch.id != task.batch_id) {
                return Status::data_loss(
                    "Background batch task subject does not match its prepared batch payload",
                    std::string(kDomain));
            }
            break;
        }
        }
    }

    return {};
}

std::optional<RuntimeModelObject> RuntimeWorkspace::find_model(RuntimeModelId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = models_.find(id);
    return it == models_.end() ? std::nullopt : std::optional<RuntimeModelObject>(it->second);
}

std::optional<RuntimeModelObject> RuntimeWorkspace::find_model(std::string_view runtime_name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto name_it = runtime_name_index_.find(std::string(runtime_name));
    if (name_it == runtime_name_index_.end()) {
        return std::nullopt;
    }
    auto it = models_.find(name_it->second);
    return it == models_.end() ? std::nullopt : std::optional<RuntimeModelObject>(it->second);
}

std::optional<RuntimeModelRevisionRecord> RuntimeWorkspace::find_model_revision(
    RuntimeModelId id,
    const StableId& version_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = model_revisions_.find(id);
    return it == model_revisions_.end()
        ? std::nullopt
        : find_revision_by_version_id(it->second, version_id);
}

std::optional<RuntimeWorkflowObject> RuntimeWorkspace::find_workflow(RuntimeWorkflowId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = workflows_.find(id);
    return it == workflows_.end() ? std::nullopt : std::optional<RuntimeWorkflowObject>(it->second);
}

std::optional<RuntimeWorkflowObject> RuntimeWorkspace::find_workflow(std::string_view name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto name_it = workflow_name_index_.find(std::string(name));
    if (name_it == workflow_name_index_.end()) {
        return std::nullopt;
    }
    auto it = workflows_.find(name_it->second);
    return it == workflows_.end() ? std::nullopt : std::optional<RuntimeWorkflowObject>(it->second);
}

std::optional<RuntimeWorkflowRevisionRecord> RuntimeWorkspace::find_workflow_revision(
    RuntimeWorkflowId id,
    const StableId& version_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = workflow_revisions_.find(id);
    return it == workflow_revisions_.end()
        ? std::nullopt
        : find_revision_by_version_id(it->second, version_id);
}

std::optional<RuntimeTensorObject> RuntimeWorkspace::find_tensor(RuntimeTensorId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tensors_.find(id);
    return it == tensors_.end() ? std::nullopt : std::optional<RuntimeTensorObject>(it->second);
}

std::optional<RuntimeTensorRevisionRecord> RuntimeWorkspace::find_tensor_revision(
    RuntimeTensorId id,
    const StableId& version_id) const {
    if (version_id.is_nil()) {
        return std::nullopt;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const auto tensor_it = tensors_.find(id);
    if (tensor_it == tensors_.end()) {
        return std::nullopt;
    }
    const auto revisions_it = tensor_revisions_.find(tensor_lineage_id(tensor_it->second));
    return revisions_it == tensor_revisions_.end()
        ? std::nullopt
        : find_revision_by_version_id(revisions_it->second, version_id);
}

std::optional<RuntimeTensorRevisionRecord> RuntimeWorkspace::find_tensor_revision(
    const StableId& revision_id) const {
    if (revision_id.is_nil()) {
        return std::nullopt;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [_, revisions] : tensor_revisions_) {
        const auto revision_it =
            std::find_if(revisions.begin(),
                         revisions.end(),
                         [&revision_id](const RuntimeTensorRevisionRecord& revision) {
                             return revision.revision_id == revision_id;
                         });
        if (revision_it != revisions.end()) {
            return *revision_it;
        }
    }
    return std::nullopt;
}

std::optional<RuntimeExecutionObject> RuntimeWorkspace::find_execution(RuntimeExecutionObjectId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = executions_.find(id);
    return it == executions_.end() ? std::nullopt : std::optional<RuntimeExecutionObject>(it->second);
}

std::optional<RuntimeBatchObject> RuntimeWorkspace::find_batch(RuntimeBatchRecordId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = batches_.find(id);
    return it == batches_.end() ? std::nullopt : std::optional<RuntimeBatchObject>(it->second);
}

std::optional<RuntimeRecoveryCase> RuntimeWorkspace::find_recovery(RuntimeRecoveryCaseId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = recoveries_.find(id);
    return it == recoveries_.end() ? std::nullopt : std::optional<RuntimeRecoveryCase>(it->second);
}

std::optional<RuntimeBackgroundTaskRecord> RuntimeWorkspace::find_background_task(
    RuntimeBackgroundTaskId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = background_tasks_.find(id);
    return it == background_tasks_.end()
        ? std::nullopt
        : std::optional<RuntimeBackgroundTaskRecord>(it->second);
}

std::optional<RuntimeWorkspace::PendingExecutionContext> RuntimeWorkspace::find_pending_execution(
    RuntimeExecutionObjectId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = pending_executions_.find(id);
    if (it == pending_executions_.end()) {
        return std::nullopt;
    }

    auto pending = it->second;
    if (pending.execution_id.is_nil()) {
        pending.execution_id = id;
    }
    return pending;
}

std::vector<RuntimeModelObject> RuntimeWorkspace::model_objects() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_values(models_);
}

std::vector<RuntimeModelRevisionRecord> RuntimeWorkspace::model_revisions(RuntimeModelId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = model_revisions_.find(id);
    return it == model_revisions_.end() ? std::vector<RuntimeModelRevisionRecord>{} : it->second;
}

std::vector<RuntimeWorkflowObject> RuntimeWorkspace::workflow_objects() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_values(workflows_);
}

std::vector<RuntimeWorkflowRevisionRecord> RuntimeWorkspace::workflow_revisions(
    RuntimeWorkflowId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = workflow_revisions_.find(id);
    return it == workflow_revisions_.end()
        ? std::vector<RuntimeWorkflowRevisionRecord>{}
        : it->second;
}

std::vector<RuntimeTensorObject> RuntimeWorkspace::tensor_objects() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_values(tensors_);
}

std::vector<RuntimeTensorRevisionRecord> RuntimeWorkspace::tensor_revisions(
    RuntimeTensorId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto tensor_it = tensors_.find(id);
    if (tensor_it == tensors_.end()) {
        return {};
    }
    const auto revisions_it = tensor_revisions_.find(tensor_lineage_id(tensor_it->second));
    return revisions_it == tensor_revisions_.end()
        ? std::vector<RuntimeTensorRevisionRecord>{}
        : revisions_it->second;
}

std::vector<RuntimeExecutionObject> RuntimeWorkspace::execution_objects() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_values(executions_);
}

std::vector<RuntimeBatchObject> RuntimeWorkspace::batch_objects() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_values(batches_);
}

std::vector<RuntimeRecoveryCase> RuntimeWorkspace::recovery_cases() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_values(recoveries_);
}

std::vector<RuntimeBackgroundTaskRecord> RuntimeWorkspace::background_tasks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_values(background_tasks_);
}

std::vector<RuntimeWorkspace::PendingExecutionContext> RuntimeWorkspace::pending_executions() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<PendingExecutionContext> result;
    result.reserve(pending_executions_.size());
    for (const auto& [execution_id, pending] : pending_executions_) {
        auto snapshot = pending;
        if (snapshot.execution_id.is_nil()) {
            snapshot.execution_id = execution_id;
        }
        result.push_back(std::move(snapshot));
    }
    std::sort(result.begin(),
              result.end(),
              [](const PendingExecutionContext& lhs, const PendingExecutionContext& rhs) {
                  return lhs.execution_id.to_string() < rhs.execution_id.to_string();
              });
    return result;
}

std::vector<RuntimeWorkspaceAuditRecord> RuntimeWorkspace::audit_log() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return audits_;
}

RuntimeLineageSnapshot RuntimeWorkspace::lineage_snapshot() const {
    RuntimeLineageSnapshot snapshot;
    snapshot.generated_at_us = now_us();

    const auto handle_key = [](const RuntimeWorkspaceObjectHandle& handle) {
        return std::string(subject_kind_name(handle.kind)) + ":" + handle.id.to_string();
    };
    const auto add_object =
        [&](std::map<std::string, RuntimeWorkspaceObjectHandle>& objects,
            const RuntimeWorkspaceObjectHandle& handle) {
            if (handle.is_valid()) {
                objects.insert_or_assign(handle_key(handle), handle);
            }
        };
    const auto add_edge =
        [&](RuntimeLineageEdgeKind kind,
            RuntimeWorkspaceObjectHandle from,
            RuntimeWorkspaceObjectHandle to,
            std::string label,
            i64 timestamp_us,
            std::unordered_map<std::string, std::string> metadata = {}) {
            if (!from.is_valid() || !to.is_valid()) {
                return;
            }
            RuntimeLineageEdge edge;
            edge.kind = kind;
            edge.from = from;
            edge.to = to;
            edge.label = std::move(label);
            edge.timestamp_us = timestamp_us;
            edge.metadata = std::move(metadata);
            snapshot.edges.push_back(std::move(edge));
        };

    std::map<std::string, RuntimeWorkspaceObjectHandle> objects;
    std::set<std::string> incoming;
    std::set<std::string> outgoing;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        snapshot.workspace_id = workspace_id_;
        snapshot.project_id = project_id_;

        for (const auto& [id, model] : models_) {
            const auto model_handle = make_handle(RuntimeWorkspaceObjectKind::Model, id.raw());
            add_object(objects, model_handle);
            for (const auto& revision : model_revisions_.contains(id)
                     ? model_revisions_.at(id)
                     : std::vector<RuntimeModelRevisionRecord>{}) {
                const auto revision_handle =
                    make_handle(RuntimeWorkspaceObjectKind::ModelRevision, revision.revision_id);
                add_object(objects, revision_handle);
                add_edge(RuntimeLineageEdgeKind::ModelHasRevision,
                         model_handle,
                         revision_handle,
                         "model_revision",
                         revision.recorded_at_us,
                         {{"actor", revision.actor}, {"summary", revision.summary}});
            }
            for (const auto workflow_id : model.workflow_ids) {
                add_edge(RuntimeLineageEdgeKind::ModelOwnsWorkflow,
                         model_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Workflow, workflow_id.raw()),
                         "model_workflow",
                         model.lifecycle.updated_at_us,
                         {{"runtime_name", model.artifact.runtime_name}});
            }
        }

        for (const auto& [id, workflow] : workflows_) {
            const auto workflow_handle =
                make_handle(RuntimeWorkspaceObjectKind::Workflow, id.raw());
            add_object(objects, workflow_handle);
            for (const auto& revision : workflow_revisions_.contains(id)
                     ? workflow_revisions_.at(id)
                     : std::vector<RuntimeWorkflowRevisionRecord>{}) {
                const auto revision_handle =
                    make_handle(RuntimeWorkspaceObjectKind::WorkflowRevision, revision.revision_id);
                add_object(objects, revision_handle);
                add_edge(RuntimeLineageEdgeKind::WorkflowHasRevision,
                         workflow_handle,
                         revision_handle,
                         "workflow_revision",
                         revision.recorded_at_us,
                         {{"actor", revision.actor}, {"summary", revision.summary}});
            }
            for (const auto execution_id : workflow.execution_ids) {
                add_edge(RuntimeLineageEdgeKind::WorkflowRunsExecution,
                         workflow_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Execution, execution_id.raw()),
                         "workflow_execution",
                         workflow.lifecycle.updated_at_us,
                         {{"workflow_name", workflow.name}});
            }
            for (const auto& [output_name, tensor_id] : workflow.output_heads) {
                add_edge(RuntimeLineageEdgeKind::WorkflowStagesTensor,
                         workflow_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Tensor, tensor_id.raw()),
                         "workflow_output_head",
                         workflow.lifecycle.updated_at_us,
                         {{"output_name", output_name}});
            }
        }

        for (const auto& [id, tensor] : tensors_) {
            const auto tensor_handle = make_handle(RuntimeWorkspaceObjectKind::Tensor, id.raw());
            add_object(objects, tensor_handle);
            if (!tensor.workflow_id.is_nil()) {
                add_edge(RuntimeLineageEdgeKind::WorkflowStagesTensor,
                         make_handle(RuntimeWorkspaceObjectKind::Workflow, tensor.workflow_id.raw()),
                         tensor_handle,
                         "workflow_tensor",
                         tensor.lifecycle.created_at_us,
                         {{"tensor_name", tensor.artifact.descriptor.name}});
            }
            if (!tensor.artifact.parent_id.is_nil()) {
                add_edge(RuntimeLineageEdgeKind::TensorDerivedFromTensor,
                         make_handle(RuntimeWorkspaceObjectKind::Tensor,
                                     tensor.artifact.parent_id.raw()),
                         tensor_handle,
                         "tensor_parent",
                         tensor.artifact.created_at_us,
                         {{"tensor_name", tensor.artifact.descriptor.name}});
            }
            const auto revisions_it = tensor_revisions_.find(id.raw());
            if (revisions_it != tensor_revisions_.end()) {
                for (const auto& revision : revisions_it->second) {
                    const auto revision_handle = make_handle(
                        RuntimeWorkspaceObjectKind::TensorRevision,
                        revision.revision_id);
                    add_object(objects, revision_handle);
                    add_edge(RuntimeLineageEdgeKind::TensorHasRevision,
                             tensor_handle,
                             revision_handle,
                             "tensor_revision",
                             revision.recorded_at_us,
                             {{"actor", revision.actor}, {"summary", revision.summary}});
                }
            }
        }

        for (const auto& [id, execution] : executions_) {
            const auto execution_handle =
                make_handle(RuntimeWorkspaceObjectKind::Execution, id.raw());
            add_object(objects, execution_handle);
            for (const auto tensor_id : execution.input_tensor_ids) {
                add_edge(RuntimeLineageEdgeKind::TensorFeedsExecution,
                         make_handle(RuntimeWorkspaceObjectKind::Tensor, tensor_id.raw()),
                         execution_handle,
                         "execution_input_tensor",
                         execution.created_at_us,
                         {{"workflow_name", execution.workflow_name}});
            }
            for (const auto tensor_id : execution.output_tensor_ids) {
                add_edge(RuntimeLineageEdgeKind::ExecutionProducesTensor,
                         execution_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Tensor, tensor_id.raw()),
                         "execution_output_tensor",
                         execution.finished_at_us,
                         {{"workflow_name", execution.workflow_name}});
            }
            if (!execution.recovery_id.is_nil()) {
                add_edge(RuntimeLineageEdgeKind::ExecutionOpenedRecovery,
                         execution_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Recovery,
                                     execution.recovery_id.raw()),
                         "execution_recovery",
                         execution.finished_at_us,
                         {{"status_code", status_code_name(execution.status_code)}});
            }
        }

        for (const auto& [id, batch] : batches_) {
            const auto batch_handle = make_handle(RuntimeWorkspaceObjectKind::Batch, id.raw());
            add_object(objects, batch_handle);
            for (const auto& item : batch.items) {
                add_edge(RuntimeLineageEdgeKind::BatchContainsExecution,
                         batch_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Execution,
                                     item.execution_id.raw()),
                         "batch_execution",
                         batch.created_at_us,
                         {{"workflow_name", item.workflow_name},
                          {"label", item.label}});
            }
        }

        for (const auto& [id, task] : background_tasks_) {
            const auto task_handle =
                make_handle(RuntimeWorkspaceObjectKind::BackgroundTask, id.raw());
            add_object(objects, task_handle);

            std::unordered_map<std::string, std::string> metadata{
                {"task_name", task.name},
                {"actor", task.actor},
                {"summary", task.summary},
                {"state", std::to_string(static_cast<i32>(task.state))},
            };

            if (task.kind == RuntimeBackgroundTaskKind::WorkflowSubmission &&
                task.subject.kind == RuntimeWorkspaceObjectKind::Workflow &&
                workflows_.contains(RuntimeWorkflowId(task.subject.id))) {
                add_edge(RuntimeLineageEdgeKind::WorkflowQueuesBackgroundTask,
                         make_handle(RuntimeWorkspaceObjectKind::Workflow, task.subject.id),
                         task_handle,
                         "workflow_background_task",
                         task.created_at_us,
                         metadata);
            }

            if (task.kind == RuntimeBackgroundTaskKind::WorkflowSubmission &&
                !task.execution_id.is_nil() &&
                executions_.contains(task.execution_id)) {
                add_edge(RuntimeLineageEdgeKind::BackgroundTaskRunsExecution,
                         task_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Execution,
                                     task.execution_id.raw()),
                         "background_execution",
                         task.started_at_us == 0 ? task.created_at_us : task.started_at_us,
                         metadata);
            }

            if (task.kind == RuntimeBackgroundTaskKind::BatchSubmission &&
                !task.batch_id.is_nil() &&
                batches_.contains(task.batch_id)) {
                add_edge(RuntimeLineageEdgeKind::BackgroundTaskSubmitsBatch,
                         task_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Batch, task.batch_id.raw()),
                         "background_batch",
                         task.started_at_us == 0 ? task.created_at_us : task.started_at_us,
                         metadata);
            }
        }

        for (const auto& [id, recovery] : recoveries_) {
            const auto recovery_handle =
                make_handle(RuntimeWorkspaceObjectKind::Recovery, id.raw());
            add_object(objects, recovery_handle);
            if (!recovery.execution_id.is_nil()) {
                add_edge(RuntimeLineageEdgeKind::ExecutionOpenedRecovery,
                         make_handle(RuntimeWorkspaceObjectKind::Execution,
                                     recovery.execution_id.raw()),
                         recovery_handle,
                         "recovery_source_execution",
                         recovery.created_at_us,
                         {{"reason", recovery.reason}});
            }
            if (!recovery.applied_execution_id.is_nil()) {
                add_edge(RuntimeLineageEdgeKind::RecoveryAppliedExecution,
                         recovery_handle,
                         make_handle(RuntimeWorkspaceObjectKind::Execution,
                                     recovery.applied_execution_id.raw()),
                         "recovery_applied_execution",
                         recovery.applied_at_us,
                         {{"state", std::to_string(static_cast<i32>(recovery.state))}});
            }
        }
    }

    for (const auto& edge : snapshot.edges) {
        outgoing.insert(handle_key(edge.from));
        incoming.insert(handle_key(edge.to));
    }
    snapshot.object_count = static_cast<i64>(objects.size());
    for (const auto& [key, handle] : objects) {
        if (!incoming.contains(key)) {
            snapshot.roots.push_back(handle);
        }
        if (!outgoing.contains(key)) {
            snapshot.leaves.push_back(handle);
        }
    }
    std::sort(snapshot.edges.begin(),
              snapshot.edges.end(),
              [&](const RuntimeLineageEdge& lhs, const RuntimeLineageEdge& rhs) {
                  const auto left_key = handle_key(lhs.from) + ">" + handle_key(lhs.to) +
                                        ":" + lhs.label;
                  const auto right_key = handle_key(rhs.from) + ">" + handle_key(rhs.to) +
                                         ":" + rhs.label;
                  return left_key < right_key;
              });

    return snapshot;
}

std::vector<RuntimeLineageEdge> RuntimeWorkspace::lineage_for_subject(
    RuntimeWorkspaceObjectHandle subject) const {
    if (!subject.is_valid()) {
        return {};
    }
    const auto matches = [&subject](const RuntimeWorkspaceObjectHandle& candidate) {
        return candidate.kind == subject.kind && candidate.id == subject.id;
    };

    std::vector<RuntimeLineageEdge> result;
    auto snapshot = lineage_snapshot();
    for (const auto& edge : snapshot.edges) {
        if (matches(edge.from) || matches(edge.to)) {
            result.push_back(edge);
        }
    }
    return result;
}

} // namespace hola::ml
