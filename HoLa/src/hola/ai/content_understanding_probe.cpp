#include "hola/ai/content_understanding.h"

#include <algorithm>
#include <exception>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

using namespace hola;
using namespace hola::ai;
using namespace hola::img;

namespace fs = std::filesystem;

namespace {

std::shared_ptr<Image> make_outdoor_scene(i32 w, i32 h) {
    auto image = Image::create(w, h, PixelFormat::RGBA8).value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = image->row(y);
        for (i32 x = 0; x < w; ++x) {
            if (y < h / 2) {
                row[x * 4 + 0] = 70;
                row[x * 4 + 1] = 145;
                row[x * 4 + 2] = 235;
            } else {
                row[x * 4 + 0] = 45;
                row[x * 4 + 1] = 155;
                row[x * 4 + 2] = 60;
            }
            row[x * 4 + 3] = 255;
        }
    }
    return image;
}

std::shared_ptr<Image> make_portrait_scene(i32 w, i32 h) {
    auto image = Image::create(w, h, PixelFormat::RGBA8).value();
    image->fill(0.20f, 0.24f, 0.30f, 1.0f);

    const f32 cx = static_cast<f32>(w) * 0.5f;
    const f32 cy = static_cast<f32>(h) * 0.48f;
    const f32 rx = static_cast<f32>(w) * 0.18f;
    const f32 ry = static_cast<f32>(h) * 0.27f;

    for (i32 y = 0; y < h; ++y) {
        u8* row = image->row(y);
        for (i32 x = 0; x < w; ++x) {
            const f32 dx = (static_cast<f32>(x) + 0.5f - cx) / rx;
            const f32 dy = (static_cast<f32>(y) + 0.5f - cy) / ry;
            if (dx * dx + dy * dy > 1.0f) {
                continue;
            }

            row[x * 4 + 0] = 214;
            row[x * 4 + 1] = 168;
            row[x * 4 + 2] = 132;
            row[x * 4 + 3] = 255;
        }
    }

    for (i32 y = h / 3; y < h / 3 + 3; ++y) {
        u8* row = image->row(y);
        for (i32 x = w / 2 - 12; x <= w / 2 - 6; ++x) {
            row[x * 4 + 0] = 32;
            row[x * 4 + 1] = 22;
            row[x * 4 + 2] = 18;
        }
        for (i32 x = w / 2 + 6; x <= w / 2 + 12; ++x) {
            row[x * 4 + 0] = 32;
            row[x * 4 + 1] = 22;
            row[x * 4 + 2] = 18;
        }
    }

    for (i32 y = (h * 11) / 18; y < (h * 11) / 18 + 2; ++y) {
        u8* row = image->row(y);
        for (i32 x = w / 2 - 10; x <= w / 2 + 10; ++x) {
            row[x * 4 + 0] = 96;
            row[x * 4 + 1] = 44;
            row[x * 4 + 2] = 44;
        }
    }

    return image;
}

class ProbeWorkflowRevisionModel final : public ml::Model {
public:
    explicit ProbeWorkflowRevisionModel(std::string version) {
        info_.name = "probe_workflow_revision_model";
        info_.version = std::move(version);
        info_.format = "native";
        info_.input_names = {"input"};
        info_.output_names = {"output"};
        info_.input_shapes["input"] = {1, 4};
        info_.output_shapes["output"] = {1, 4};
    }

    const ml::ModelInfo& info() const override { return info_; }

    Result<std::unordered_map<std::string, Tensor>> infer(
        const std::unordered_map<std::string, Tensor>& inputs,
        CancelTokenPtr) override {
        const auto it = inputs.find("input");
        if (it == inputs.end()) {
            return Status::not_found("probe workflow revision model missing input",
                                     "ai.content_understanding_probe");
        }

        std::unordered_map<std::string, Tensor> outputs;
        outputs.emplace("output", it->second.clone());
        return outputs;
    }

private:
    ml::ModelInfo info_;
};

bool has_tag(const std::vector<std::string>& tags, const char* value) {
    return std::find(tags.begin(), tags.end(), value) != tags.end();
}

bool has_subject_kind(const std::vector<RuntimeWorkspaceObjectHandle>& subjects,
                      RuntimeWorkspaceObjectKind kind) {
    return std::any_of(subjects.begin(),
                       subjects.end(),
                       [kind](const RuntimeWorkspaceObjectHandle& subject) {
                           return subject.kind == kind;
                       });
}

bool has_subject_id(const std::vector<RuntimeWorkspaceObjectHandle>& subjects,
                    RuntimeWorkspaceObjectKind kind,
                    const StableId& id) {
    return std::any_of(subjects.begin(),
                       subjects.end(),
                       [kind, &id](const RuntimeWorkspaceObjectHandle& subject) {
                           return subject.kind == kind && subject.id == id;
                       });
}

bool has_binding(const std::vector<RuntimeBridgeBindingView>& bindings,
                 RuntimeWorkspaceObjectKind kind,
                 const char* core_route,
                 const char* external_key) {
    return std::any_of(bindings.begin(),
                       bindings.end(),
                       [kind, core_route, external_key](const RuntimeBridgeBindingView& binding) {
                           return binding.subject.kind == kind &&
                                  binding.bridge.core_route == core_route &&
                                  binding.bridge.external_key == external_key;
                       });
}

bool has_binding_for_subject(const std::vector<RuntimeBridgeBindingView>& bindings,
                             RuntimeWorkspaceObjectKind kind,
                             const StableId& subject_id,
                             const char* core_route,
                             const char* external_key) {
    return std::any_of(
        bindings.begin(),
        bindings.end(),
        [kind, &subject_id, core_route, external_key](const RuntimeBridgeBindingView& binding) {
            return binding.subject.kind == kind &&
                   binding.subject.id == subject_id &&
                   binding.bridge.core_route == core_route &&
                   binding.bridge.external_key == external_key;
        });
}

bool has_bridge_ref(const std::vector<RuntimeBridgeRef>& bridges,
                    RuntimeBridgeKind kind,
                    const char* core_route,
                    const char* external_key) {
    return std::any_of(bridges.begin(),
                       bridges.end(),
                       [kind, core_route, external_key](const RuntimeBridgeRef& bridge) {
                           return bridge.kind == kind &&
                                  bridge.core_route == core_route &&
                                  bridge.external_key == external_key;
                        });
}

bool has_metadata_value(const std::unordered_map<std::string, std::string>& metadata,
                        std::string_view key,
                        std::string_view value) {
    const auto it = metadata.find(std::string(key));
    return it != metadata.end() && it->second == value;
}

bool has_audit_attribute(const std::vector<RuntimeWorkspaceAuditRecord>& audits,
                         std::string_view key,
                         std::string_view value) {
    return std::any_of(
        audits.begin(),
        audits.end(),
        [key, value](const RuntimeWorkspaceAuditRecord& audit) {
            const auto it = audit.attributes.find(std::string(key));
            return it != audit.attributes.end() && it->second == value;
        });
}

bool same_health_check(const diag::HealthCheck& lhs, const diag::HealthCheck& rhs) {
    return lhs.name == rhs.name &&
           lhs.category == rhs.category &&
           lhs.status == rhs.status &&
           lhs.message == rhs.message &&
           lhs.value == rhs.value &&
           lhs.unit == rhs.unit;
}

bool same_diagnostics_snapshot(const RuntimeDiagnosticsSnapshot& lhs,
                               const RuntimeDiagnosticsSnapshot& rhs) {
    if (lhs.timestamp_us != rhs.timestamp_us ||
        lhs.memory_budget_bytes != rhs.memory_budget_bytes ||
        lhs.memory_used_bytes != rhs.memory_used_bytes ||
        lhs.pending_requests != rhs.pending_requests ||
        lhs.running_requests != rhs.running_requests ||
        lhs.completed_requests != rhs.completed_requests ||
        lhs.total_requests != rhs.total_requests ||
        lhs.registered_models != rhs.registered_models ||
        lhs.live_models != rhs.live_models ||
        lhs.cold_model_artifacts != rhs.cold_model_artifacts ||
        lhs.tracked_tensors != rhs.tracked_tensors ||
        lhs.average_inference_ms != rhs.average_inference_ms ||
        lhs.checks.size() != rhs.checks.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.checks.size(); ++index) {
        if (!same_health_check(lhs.checks[index], rhs.checks[index])) {
            return false;
        }
    }
    return true;
}

bool same_governance_rules(const RuntimeGovernanceRules& lhs,
                           const RuntimeGovernanceRules& rhs) {
    return lhs.schema_version == rhs.schema_version &&
           lhs.require_project_binding == rhs.require_project_binding &&
           lhs.require_contract_validation == rhs.require_contract_validation &&
           lhs.require_non_destructive_lineage == rhs.require_non_destructive_lineage &&
           lhs.require_runtime_audit == rhs.require_runtime_audit &&
           lhs.require_recovery_case_for_failures == rhs.require_recovery_case_for_failures &&
           lhs.require_route_for_published_outputs == rhs.require_route_for_published_outputs &&
           lhs.mirror_security_audit == rhs.mirror_security_audit;
}

bool same_workspace_diagnostics(const RuntimeWorkspaceDiagnostics& lhs,
                                const RuntimeWorkspaceDiagnostics& rhs) {
    if (lhs.workspace_id != rhs.workspace_id ||
        lhs.project_id != rhs.project_id ||
        !same_diagnostics_snapshot(lhs.runtime_snapshot, rhs.runtime_snapshot) ||
        lhs.registered_models != rhs.registered_models ||
        lhs.registered_workflows != rhs.registered_workflows ||
        lhs.published_tensors != rhs.published_tensors ||
        lhs.recorded_executions != rhs.recorded_executions ||
        lhs.tracked_batches != rhs.tracked_batches ||
        lhs.tracked_recoveries != rhs.tracked_recoveries ||
        lhs.background_pending != rhs.background_pending ||
        lhs.background_completed != rhs.background_completed ||
        lhs.background_failed != rhs.background_failed ||
        lhs.checks.size() != rhs.checks.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.checks.size(); ++index) {
        if (!same_health_check(lhs.checks[index], rhs.checks[index])) {
            return false;
        }
    }
    return true;
}

bool same_execution_head_state(const ContentAnalysisRuntimeRefs& lhs,
                               const ContentAnalysisRuntimeRefs& rhs) {
    return lhs.workflow_last_execution_id == rhs.workflow_last_execution_id &&
           lhs.is_workflow_last_execution == rhs.is_workflow_last_execution &&
           lhs.publish_outputs == rhs.publish_outputs;
}

bool same_execution_request_state(const ContentAnalysisRuntimeRefs& lhs,
                                  const ContentAnalysisRuntimeRefs& rhs) {
    return lhs.workflow_name == rhs.workflow_name &&
           lhs.label == rhs.label &&
           lhs.actor == rhs.actor &&
           lhs.summary == rhs.summary;
}

bool same_version_boundary(const node::VersionBoundary& lhs,
                           const node::VersionBoundary& rhs) {
    return lhs.lineage_id == rhs.lineage_id &&
           lhs.version_id == rhs.version_id &&
           lhs.parent_version_id == rhs.parent_version_id &&
           lhs.schema_version == rhs.schema_version &&
           lhs.revision == rhs.revision &&
           lhs.generation == rhs.generation &&
           lhs.locked == rhs.locked &&
           lhs.label == rhs.label;
}

bool same_version_boundaries(const std::vector<node::VersionBoundary>& lhs,
                             const std::vector<node::VersionBoundary>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!same_version_boundary(lhs[index], rhs[index])) {
            return false;
        }
    }
    return true;
}

bool same_anchor(const node::LifecycleAnchor& lhs, const node::LifecycleAnchor& rhs) {
    return lhs.kind == rhs.kind &&
           lhs.object_id == rhs.object_id &&
           lhs.interface_name == rhs.interface_name &&
           lhs.external_locator == rhs.external_locator;
}

bool same_route(const node::ObjectLifecycleRoute& lhs, const node::ObjectLifecycleRoute& rhs) {
    return same_anchor(lhs.project, rhs.project) &&
           same_anchor(lhs.timeline, rhs.timeline) &&
           same_anchor(lhs.history, rhs.history) &&
           same_anchor(lhs.delivery, rhs.delivery);
}

std::vector<std::string> sorted_bridge_keys(const std::vector<RuntimeBridgeRef>& bridges) {
    std::vector<std::string> keys;
    keys.reserve(bridges.size());
    for (const auto& bridge : bridges) {
        keys.push_back(bridge.dedupe_key());
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

bool same_bridge_set(const std::vector<RuntimeBridgeRef>& lhs,
                     const std::vector<RuntimeBridgeRef>& rhs) {
    return sorted_bridge_keys(lhs) == sorted_bridge_keys(rhs);
}

bool same_lifecycle(const RuntimeLifecycleState& lhs, const RuntimeLifecycleState& rhs) {
    return lhs.approval_state == rhs.approval_state &&
           lhs.delivery_state == rhs.delivery_state &&
           lhs.created_at_us == rhs.created_at_us &&
           lhs.updated_at_us == rhs.updated_at_us;
}

bool same_metadata(const std::unordered_map<std::string, std::string>& lhs,
                   const std::unordered_map<std::string, std::string>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (const auto& [key, value] : lhs) {
        const auto it = rhs.find(key);
        if (it == rhs.end() || it->second != value) {
            return false;
        }
    }

    return true;
}

bool same_shape_map(const std::unordered_map<std::string, std::vector<i32>>& lhs,
                    const std::unordered_map<std::string, std::vector<i32>>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (const auto& [name, shape] : lhs) {
        const auto it = rhs.find(name);
        if (it == rhs.end() || it->second != shape) {
            return false;
        }
    }

    return true;
}

bool same_model_info(const ml::ModelInfo& lhs,
                     const ml::ModelInfo& rhs) {
    return lhs.name == rhs.name &&
           lhs.version == rhs.version &&
           lhs.format == rhs.format &&
           lhs.input_names == rhs.input_names &&
           lhs.output_names == rhs.output_names &&
           same_shape_map(lhs.input_shapes, rhs.input_shapes) &&
           same_shape_map(lhs.output_shapes, rhs.output_shapes) &&
           lhs.parameter_count == rhs.parameter_count &&
           lhs.model_size_bytes == rhs.model_size_bytes;
}

bool same_tensor_contract(const RuntimeTensorContract& lhs,
                          const RuntimeTensorContract& rhs) {
    return lhs.name == rhs.name &&
           lhs.shape == rhs.shape &&
           lhs.dtype == rhs.dtype &&
           lhs.optional == rhs.optional &&
           lhs.validate_dtype == rhs.validate_dtype &&
           lhs.semantic_label == rhs.semantic_label;
}

bool same_tensor_contracts(const std::vector<RuntimeTensorContract>& lhs,
                           const std::vector<RuntimeTensorContract>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!same_tensor_contract(lhs[index], rhs[index])) {
            return false;
        }
    }

    return true;
}

bool has_tensor_contract(const std::vector<RuntimeTensorContract>& contracts,
                         std::string_view name,
                         const std::vector<i32>& shape,
                         std::string_view semantic_label) {
    return std::any_of(
        contracts.begin(),
        contracts.end(),
        [name, &shape, semantic_label](const RuntimeTensorContract& contract) {
            return contract.name == name &&
                   contract.shape == shape &&
                   contract.dtype == DataType::Float32 &&
                   !contract.optional &&
                   contract.validate_dtype &&
                   contract.semantic_label == semantic_label;
        });
}

bool has_input_binding(const std::vector<RuntimeInputBinding>& bindings,
                       std::string_view name,
                       RuntimeTensorId tensor_id,
                       bool optional) {
    return std::any_of(bindings.begin(),
                       bindings.end(),
                       [name, tensor_id, optional](const RuntimeInputBinding& binding) {
                           return binding.name == name &&
                                  binding.tensor_id == tensor_id &&
                                  binding.optional == optional;
                       });
}

bool same_input_bindings(const std::vector<RuntimeInputBinding>& lhs,
                         const std::vector<RuntimeInputBinding>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (lhs[index].name != rhs[index].name ||
            lhs[index].tensor_id != rhs[index].tensor_id ||
            lhs[index].optional != rhs[index].optional) {
            return false;
        }
    }
    return true;
}

bool same_workspace_object_handle(const RuntimeWorkspaceObjectHandle& lhs,
                                  const RuntimeWorkspaceObjectHandle& rhs) {
    return lhs.kind == rhs.kind && lhs.id == rhs.id;
}

bool same_pending_execution_runtime_ref(
    const RuntimePendingExecutionRuntimeRef& ref,
    RuntimeExecutionObjectId execution_id,
    const ml::RuntimeWorkspace::PendingExecutionContext& context) {
    return ref.execution_id == execution_id &&
           ref.workflow_id == context.workflow_id &&
           ref.workflow_version_id == context.workflow_version_id &&
           ref.workflow_name == context.workflow_name &&
           ref.label == context.label &&
           ref.model_id == context.model_id &&
           ref.model_version_id == context.model_version_id &&
           same_route(ref.route, context.route) &&
           same_lifecycle(ref.workflow_lifecycle, context.workflow_lifecycle) &&
           same_bridge_set(ref.bridges, context.bridges) &&
           same_input_bindings(ref.inputs, context.inputs) &&
           same_metadata(ref.metadata, context.metadata) &&
           ref.actor == context.actor &&
           ref.summary == context.summary &&
           ref.publish_outputs == context.publish_outputs &&
           ref.batch_id == context.batch_id &&
           ref.batch_item_index == context.batch_item_index;
}

bool same_batch_items(const std::vector<RuntimeBatchItemRuntimeRef>& lhs,
                      const std::vector<ml::RuntimeBatchItem>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (lhs[index].workflow_id != rhs[index].workflow_id ||
            lhs[index].workflow_version_id != rhs[index].workflow_version_id ||
            lhs[index].workflow_name != rhs[index].workflow_name ||
            lhs[index].label != rhs[index].label ||
            lhs[index].execution_id != rhs[index].execution_id ||
            lhs[index].status_code != rhs[index].status_code ||
            lhs[index].error_message != rhs[index].error_message ||
            !same_input_bindings(lhs[index].inputs, rhs[index].inputs)) {
            return false;
        }
    }
    return true;
}

bool same_batch_item(const ContentAnalysisBatchItemRecord& ref,
                     const ml::RuntimeBatchItem& object) {
    return ref.runtime.workflow_id == object.workflow_id &&
           ref.runtime.workflow_version_id == object.workflow_version_id &&
           ref.runtime.workflow_name == object.workflow_name &&
           ref.runtime.label == object.label &&
           ref.runtime.execution_id == object.execution_id &&
           ref.runtime.status_code == object.status_code &&
           ref.runtime.error_message == object.error_message &&
           !ref.runtime.pending.has_value() &&
           !ref.runtime.execution_id.is_nil() &&
           same_input_bindings(ref.runtime.inputs, object.inputs);
}

bool same_batch_handoff_runtime_ref(const std::optional<RuntimeBatchHandoffRuntimeRef>& ref,
                                    const RuntimeBatchObject& object);

bool same_batch_runtime_ref(const RuntimeBatchRuntimeRef& ref,
                            const RuntimeBatchObject& object) {
    return same_route(ref.route, object.route) &&
           same_bridge_set(ref.bridges, object.bridges) &&
           same_lifecycle(ref.lifecycle, object.lifecycle) &&
           same_metadata(ref.metadata, object.metadata) &&
           ref.recorded_at_us == object.lifecycle.updated_at_us &&
           ref.archived_versions.empty() &&
           ref.id == object.id &&
           ref.runtime_batch_id == object.runtime_batch_id &&
           ref.name == object.name &&
           ref.submission_state == object.submission_state &&
           ref.state == object.state &&
           ref.version_id == object.version.version_id &&
           !ref.version_id.is_nil() &&
           same_version_boundary(ref.version, object.version) &&
           ref.created_at_us == object.created_at_us &&
           ref.started_at_us == object.started_at_us &&
           ref.finished_at_us == object.finished_at_us &&
           ref.total_requests == object.total_requests &&
           ref.completed_requests == object.completed_requests &&
           ref.failed_requests == object.failed_requests &&
           ref.progress == object.progress &&
           same_batch_handoff_runtime_ref(ref.handoff, object) &&
           same_batch_items(ref.items, object.items) &&
           ref.errors == object.errors;
}

template <typename Id>
Id parse_metadata_id(const std::unordered_map<std::string, std::string>& metadata,
                     std::string_view key) {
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
    const std::unordered_map<std::string, std::string>& metadata,
    std::string_view key) {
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

std::optional<SemanticVersion> parse_metadata_semantic_version(
    const std::unordered_map<std::string, std::string>& metadata,
    std::string_view key) {
    const auto it = metadata.find(std::string(key));
    if (it == metadata.end()) {
        return std::nullopt;
    }

    auto parsed = SemanticVersion::parse(it->second, "ai.content_understanding_probe");
    if (!parsed.ok()) {
        return std::nullopt;
    }
    return parsed.value();
}

bool same_batch_handoff_runtime_ref(const RuntimeBatchHandoffRuntimeRef& ref,
                                    const RuntimeBatchHandoff& object) {
    return ref.batch_id == object.batch_id &&
           ref.schema_version == object.schema_version &&
           ref.source_workspace_id == object.source_workspace_id &&
           ref.source_project_id == object.source_project_id &&
           ref.created_at_us == object.created_at_us &&
           ref.payload_checksum == object.payload_checksum;
}

bool same_batch_handoff_runtime_ref(
    const std::optional<RuntimeBatchHandoffRuntimeRef>& lhs,
    const std::optional<RuntimeBatchHandoffRuntimeRef>& rhs) {
    if (lhs.has_value() != rhs.has_value()) {
        return false;
    }
    if (!lhs.has_value()) {
        return true;
    }
    return lhs->batch_id == rhs->batch_id &&
           lhs->schema_version == rhs->schema_version &&
           lhs->source_workspace_id == rhs->source_workspace_id &&
           lhs->source_project_id == rhs->source_project_id &&
           lhs->created_at_us == rhs->created_at_us &&
           lhs->payload_checksum == rhs->payload_checksum;
}

bool same_batch_handoff_runtime_ref(const std::optional<RuntimeBatchHandoffRuntimeRef>& ref,
                                    const RuntimeBatchObject& object) {
    const auto schema_version =
        parse_metadata_semantic_version(object.metadata, "handoff.schema_version");
    const auto source_workspace_id =
        parse_metadata_id<RuntimeWorkspaceId>(object.metadata, "handoff.source_workspace_id");
    const auto source_project_id =
        parse_metadata_id<ProjectId>(object.metadata, "handoff.source_project_id");
    const auto created_at_us = parse_metadata_i64(object.metadata, "handoff.created_at_us");
    const auto checksum_it = object.metadata.find("handoff.payload_checksum");
    const bool has_complete_metadata =
        schema_version.has_value() &&
        !source_workspace_id.is_nil() &&
        !source_project_id.is_nil() &&
        created_at_us.has_value() &&
        checksum_it != object.metadata.end() &&
        !checksum_it->second.empty();
    if (!has_complete_metadata) {
        return !ref.has_value();
    }

    return ref.has_value() &&
           ref->batch_id == object.id &&
           ref->schema_version == *schema_version &&
           ref->source_workspace_id == source_workspace_id &&
           ref->source_project_id == source_project_id &&
           ref->created_at_us == *created_at_us &&
           ref->payload_checksum == checksum_it->second;
}

bool same_background_task_runtime_ref(const RuntimeBackgroundTaskRuntimeRef& ref,
                                      const RuntimeBackgroundTaskRecord& object) {
    return ref.id == object.id &&
           ref.kind == object.kind &&
           ref.state == object.state &&
           same_workspace_object_handle(ref.subject, object.subject) &&
           ref.execution_id == object.execution_id &&
           ref.batch_id == object.batch_id &&
           ref.runtime_batch_id == object.runtime_batch_id &&
           ref.name == object.name &&
           ref.actor == object.actor &&
           ref.summary == object.summary &&
           ref.last_error == object.last_error &&
           ref.created_at_us == object.created_at_us &&
           ref.started_at_us == object.started_at_us &&
           ref.finished_at_us == object.finished_at_us &&
           same_metadata(ref.metadata, object.metadata);
}

bool same_background_task_runtime_refs(
    const std::vector<RuntimeBackgroundTaskRuntimeRef>& lhs,
    const std::vector<RuntimeBackgroundTaskRuntimeRef>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!same_workspace_object_handle(lhs[index].subject, rhs[index].subject) ||
            lhs[index].id != rhs[index].id ||
            lhs[index].kind != rhs[index].kind ||
            lhs[index].state != rhs[index].state ||
            lhs[index].execution_id != rhs[index].execution_id ||
            lhs[index].batch_id != rhs[index].batch_id ||
            lhs[index].runtime_batch_id != rhs[index].runtime_batch_id ||
            lhs[index].name != rhs[index].name ||
            lhs[index].actor != rhs[index].actor ||
            lhs[index].summary != rhs[index].summary ||
            lhs[index].last_error != rhs[index].last_error ||
            lhs[index].created_at_us != rhs[index].created_at_us ||
            lhs[index].started_at_us != rhs[index].started_at_us ||
            lhs[index].finished_at_us != rhs[index].finished_at_us ||
            !same_metadata(lhs[index].metadata, rhs[index].metadata)) {
            return false;
        }
    }
    return true;
}

bool same_workspace_audit(const RuntimeWorkspaceAuditRecord& lhs,
                          const RuntimeWorkspaceAuditRecord& rhs) {
    return lhs.id == rhs.id &&
           same_workspace_object_handle(lhs.subject, rhs.subject) &&
           lhs.severity == rhs.severity &&
           lhs.category == rhs.category &&
           lhs.action == rhs.action &&
           lhs.message == rhs.message &&
           lhs.timestamp_us == rhs.timestamp_us &&
           same_metadata(lhs.attributes, rhs.attributes);
}

bool same_workspace_audits(const std::vector<RuntimeWorkspaceAuditRecord>& lhs,
                           const std::vector<RuntimeWorkspaceAuditRecord>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!same_workspace_audit(lhs[index], rhs[index])) {
            return false;
        }
    }
    return true;
}

std::vector<RuntimeWorkspaceAuditRecord> collect_background_task_audits(
    const std::vector<RuntimeWorkspaceAuditRecord>& audits,
    RuntimeBackgroundTaskId task_id) {
    std::vector<RuntimeWorkspaceAuditRecord> filtered;
    const auto task_id_text = task_id.to_string();
    for (const auto& audit : audits) {
        if (has_metadata_value(audit.attributes, "background_task_id", task_id_text)) {
            filtered.push_back(audit);
        }
    }
    return filtered;
}

bool has_background_task_audit_action(const std::vector<RuntimeWorkspaceAuditRecord>& audits,
                                      RuntimeBackgroundTaskId task_id,
                                      std::string_view action) {
    const auto task_id_text = task_id.to_string();
    return std::any_of(audits.begin(),
                       audits.end(),
                       [&](const RuntimeWorkspaceAuditRecord& audit) {
                           return audit.category == "background" &&
                                  audit.action == action &&
                                  has_metadata_value(
                                      audit.attributes, "background_task_id", task_id_text);
                       });
}

bool contains_audit(const std::vector<RuntimeWorkspaceAuditRecord>& audits,
                    const RuntimeWorkspaceAuditRecord& expected) {
    return std::any_of(audits.begin(),
                       audits.end(),
                       [&expected](const RuntimeWorkspaceAuditRecord& audit) {
                           return same_workspace_audit(audit, expected);
                       });
}

bool has_runtime_audit_refs(const std::vector<RuntimeAuditId>& audit_ids,
                            const std::vector<RuntimeWorkspaceAuditRecord>& surfaced,
                            const std::vector<RuntimeWorkspaceAuditRecord>& live) {
    if (surfaced.size() < audit_ids.size()) {
        return false;
    }

    for (const auto& audit_id : audit_ids) {
        const auto live_it =
            std::find_if(live.begin(),
                         live.end(),
                         [audit_id](const RuntimeWorkspaceAuditRecord& audit) {
                             return audit.id.raw() == audit_id.raw();
                         });
        if (live_it == live.end() || !contains_audit(surfaced, *live_it)) {
            return false;
        }
    }
    return true;
}

bool same_tensor_ids(const std::vector<RuntimeTensorId>& lhs,
                     const std::vector<RuntimeTensorId>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (lhs[index] != rhs[index]) {
            return false;
        }
    }
    return true;
}

bool same_named_tensor_ids(const std::unordered_map<std::string, RuntimeTensorId>& lhs,
                           const std::unordered_map<std::string, RuntimeTensorId>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (const auto& [name, tensor_id] : lhs) {
        const auto it = rhs.find(name);
        if (it == rhs.end() || it->second != tensor_id) {
            return false;
        }
    }
    return true;
}

bool same_execution_runtime_ref(const RuntimeExecutionRuntimeRef& ref,
                                const RuntimeExecutionObject& object) {
    return same_route(ref.route, object.route) &&
           same_bridge_set(ref.bridges, object.bridges) &&
           ref.revision_id.is_nil() &&
           ref.version_id == object.version.version_id &&
           !ref.version_id.is_nil() &&
           same_version_boundary(ref.version, object.version) &&
           same_version_boundaries(ref.archived_versions, object.archived_versions) &&
           same_lifecycle(ref.lifecycle, object.lifecycle) &&
           same_metadata(ref.metadata, object.metadata) &&
           ref.recorded_at_us == 0 &&
           ref.id == object.id &&
           ref.workflow_id == object.workflow_id &&
           ref.workflow_version_id == object.workflow_version_id &&
           ref.workflow_name == object.workflow_name &&
           ref.label == object.label &&
           ref.model_id == object.model_id &&
           ref.model_version_id == object.model_version_id &&
           ref.state == object.state &&
           ref.status_code == object.status_code &&
           ref.error_message == object.error_message &&
           same_input_bindings(ref.input_bindings, object.input_bindings) &&
           same_tensor_ids(ref.input_tensor_ids, object.input_tensor_ids) &&
           same_tensor_ids(ref.output_tensor_ids, object.output_tensor_ids) &&
           same_named_tensor_ids(ref.output_heads, object.output_heads) &&
           ref.publish_outputs == object.publish_outputs &&
           ref.actor == object.actor &&
           ref.summary == object.summary &&
           ref.audit_ids == object.audit_ids &&
           ref.recovery_id == object.recovery_id &&
           same_diagnostics_snapshot(ref.diagnostics, object.diagnostics) &&
           ref.created_at_us == object.created_at_us &&
           ref.started_at_us == object.started_at_us &&
           ref.finished_at_us == object.finished_at_us &&
           ref.inference_time_ms == object.inference_time_ms;
}

bool same_execution_runtime_ref(const RuntimeExecutionRuntimeRef& lhs,
                                const RuntimeExecutionRuntimeRef& rhs) {
    return same_route(lhs.route, rhs.route) &&
           same_bridge_set(lhs.bridges, rhs.bridges) &&
           lhs.revision_id == rhs.revision_id &&
           lhs.version_id == rhs.version_id &&
           !lhs.version_id.is_nil() &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_version_boundaries(lhs.archived_versions, rhs.archived_versions) &&
           same_lifecycle(lhs.lifecycle, rhs.lifecycle) &&
           same_metadata(lhs.metadata, rhs.metadata) &&
           lhs.recorded_at_us == rhs.recorded_at_us &&
           lhs.id == rhs.id &&
           lhs.workflow_id == rhs.workflow_id &&
           lhs.workflow_version_id == rhs.workflow_version_id &&
           lhs.workflow_name == rhs.workflow_name &&
           lhs.label == rhs.label &&
           lhs.model_id == rhs.model_id &&
           lhs.model_version_id == rhs.model_version_id &&
           lhs.state == rhs.state &&
           lhs.status_code == rhs.status_code &&
           lhs.error_message == rhs.error_message &&
           same_input_bindings(lhs.input_bindings, rhs.input_bindings) &&
           same_tensor_ids(lhs.input_tensor_ids, rhs.input_tensor_ids) &&
           same_tensor_ids(lhs.output_tensor_ids, rhs.output_tensor_ids) &&
           same_named_tensor_ids(lhs.output_heads, rhs.output_heads) &&
           lhs.publish_outputs == rhs.publish_outputs &&
           lhs.actor == rhs.actor &&
           lhs.summary == rhs.summary &&
           lhs.audit_ids == rhs.audit_ids &&
           lhs.recovery_id == rhs.recovery_id &&
           same_diagnostics_snapshot(lhs.diagnostics, rhs.diagnostics) &&
           lhs.created_at_us == rhs.created_at_us &&
           lhs.started_at_us == rhs.started_at_us &&
           lhs.finished_at_us == rhs.finished_at_us &&
           lhs.inference_time_ms == rhs.inference_time_ms;
}

bool same_execution_runtime_surface(const ContentAnalysisRuntimeRefs& refs) {
    return refs.execution.id == refs.execution_id &&
           refs.execution.workflow_id == refs.pipeline.workflow_id &&
           refs.execution.workflow_version_id == refs.pipeline.workflow_version_id &&
           refs.execution.model_id == refs.pipeline.model_id &&
           refs.execution.model_version_id == refs.pipeline.model_version_id &&
           refs.execution.version_id == refs.execution_version_id &&
           !refs.execution.version_id.is_nil() &&
           same_version_boundary(refs.execution.version, refs.execution_version) &&
           same_version_boundaries(refs.execution.archived_versions,
                                   refs.execution_archived_versions) &&
           refs.execution.publish_outputs == refs.publish_outputs &&
           refs.execution.workflow_name == refs.workflow_name &&
           refs.execution.label == refs.label &&
           refs.execution.actor == refs.actor &&
           refs.execution.summary == refs.summary &&
           same_lifecycle(refs.execution.lifecycle, refs.lifecycle) &&
           refs.execution.state == refs.execution_state &&
           refs.execution.status_code == refs.execution_status_code &&
           refs.execution.error_message == refs.error_message &&
           same_input_bindings(refs.execution.input_bindings, refs.input_bindings) &&
           same_tensor_ids(refs.execution.input_tensor_ids, refs.input_tensor_ids) &&
           same_tensor_ids(refs.execution.output_tensor_ids, refs.output_tensor_ids) &&
           same_named_tensor_ids(refs.execution.output_heads, refs.output_heads) &&
           refs.execution.recovery_id == refs.recovery_id &&
           refs.execution.audit_ids == refs.audit_ids &&
           same_diagnostics_snapshot(refs.execution.diagnostics, refs.diagnostics) &&
           same_metadata(refs.execution.metadata, refs.metadata) &&
           refs.execution.created_at_us == refs.created_at_us &&
           refs.execution.started_at_us == refs.started_at_us &&
           refs.execution.finished_at_us == refs.finished_at_us &&
           refs.execution.inference_time_ms == refs.inference_time_ms &&
           same_route(refs.execution.route, refs.route) &&
           same_bridge_set(refs.execution.bridges, refs.bridges);
}

bool same_tensor_descriptor(const TensorArtifactDescriptor& lhs,
                            const TensorArtifactDescriptor& rhs) {
    return lhs.name == rhs.name &&
           lhs.shape == rhs.shape &&
           lhs.dtype == rhs.dtype &&
           lhs.element_count == rhs.element_count &&
           lhs.byte_size == rhs.byte_size &&
           lhs.layout == rhs.layout &&
           lhs.checksum == rhs.checksum;
}

bool same_tensor_runtime_ref_version_state(const ContentAnalysisTensorRuntimeRef& ref,
                                           const RuntimeTensorObject& tensor) {
    return ref.tensor_id == tensor.id &&
           ref.role == tensor.artifact.role &&
           same_tensor_descriptor(ref.descriptor, tensor.artifact.descriptor) &&
           ref.version_id == tensor.version.version_id &&
           !ref.version_id.is_nil() &&
           same_version_boundary(ref.version, tensor.version) &&
           same_version_boundaries(ref.archived_versions, tensor.archived_versions);
}

bool same_tensor_runtime_ref_state(const ContentAnalysisTensorRuntimeRef& ref,
                                   const RuntimeTensorObject& tensor) {
    return same_tensor_runtime_ref_version_state(ref, tensor) &&
           ref.workflow_id == tensor.workflow_id &&
           ref.execution_id == tensor.execution_id &&
           same_lifecycle(ref.lifecycle, tensor.lifecycle) &&
           same_metadata(ref.metadata, tensor.metadata);
}

bool same_tensor_runtime_ref_state(const ContentAnalysisTensorRuntimeRef& ref,
                                   const RuntimeTensorRuntimeRef& runtime_ref) {
    return ref.tensor_id == runtime_ref.id &&
           ref.workflow_id == runtime_ref.workflow_id &&
           ref.execution_id == runtime_ref.execution_id &&
           ref.role == runtime_ref.role &&
           same_tensor_descriptor(ref.descriptor, runtime_ref.descriptor) &&
           ref.version_id == runtime_ref.version_id &&
           !ref.version_id.is_nil() &&
           same_version_boundary(ref.version, runtime_ref.version) &&
           same_version_boundaries(ref.archived_versions, runtime_ref.archived_versions) &&
           same_route(ref.route, runtime_ref.route) &&
           same_lifecycle(ref.lifecycle, runtime_ref.lifecycle) &&
           same_bridge_set(ref.bridges, runtime_ref.bridges) &&
           same_metadata(ref.metadata, runtime_ref.metadata);
}

bool same_tensor_runtime_version_state(const ContentAnalysisTensorRuntimeRef& lhs,
                                       const ContentAnalysisTensorRuntimeRef& rhs) {
    return lhs.tensor_id == rhs.tensor_id &&
           lhs.workflow_id == rhs.workflow_id &&
           lhs.execution_id == rhs.execution_id &&
           lhs.role == rhs.role &&
           same_tensor_descriptor(lhs.descriptor, rhs.descriptor) &&
           lhs.version_id == rhs.version_id &&
           !lhs.version_id.is_nil() &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_version_boundaries(lhs.archived_versions, rhs.archived_versions) &&
           same_lifecycle(lhs.lifecycle, rhs.lifecycle) &&
           same_metadata(lhs.metadata, rhs.metadata);
}

bool same_tensor_runtime_ref_state(const ContentAnalysisTensorRuntimeRef& lhs,
                                   const ContentAnalysisTensorRuntimeRef& rhs) {
    return same_tensor_runtime_version_state(lhs, rhs) &&
           same_route(lhs.route, rhs.route) &&
           same_bridge_set(lhs.bridges, rhs.bridges);
}

bool same_tensor_runtime_refs(const std::vector<ContentAnalysisTensorRuntimeRef>& lhs,
                              const std::vector<RuntimeTensorRuntimeRef>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!same_tensor_runtime_ref_state(lhs[index], rhs[index])) {
            return false;
        }
    }

    return true;
}

bool same_tensor_runtime_refs(const std::vector<ContentAnalysisTensorRuntimeRef>& lhs,
                              const std::vector<ContentAnalysisTensorRuntimeRef>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!same_tensor_runtime_ref_state(lhs[index], rhs[index])) {
            return false;
        }
    }

    return true;
}

bool has_named_output_runtime_ref(
    const RuntimeWorkspace& workspace,
    const std::unordered_map<std::string, ContentAnalysisTensorRuntimeRef>& output_runtime_refs,
    const std::unordered_map<std::string, RuntimeTensorId>& output_tensors,
    std::string_view name,
    const node::ObjectLifecycleRoute& route,
    RuntimeBridgeKind bridge_kind,
    const char* core_route,
    const char* external_key) {
    const auto runtime_it = output_runtime_refs.find(std::string(name));
    const auto tensor_it = output_tensors.find(std::string(name));
    if (runtime_it == output_runtime_refs.end() || tensor_it == output_tensors.end()) {
        return false;
    }

    auto tensor = workspace.find_tensor(tensor_it->second);
    return tensor.has_value() &&
           same_tensor_runtime_ref_state(runtime_it->second, *tensor) &&
           same_route(runtime_it->second.route, route) &&
           has_bridge_ref(runtime_it->second.bridges, bridge_kind, core_route, external_key);
}

bool has_matching_named_output_runtime_ref(
    const std::unordered_map<std::string, ContentAnalysisTensorRuntimeRef>& lhs,
    const std::unordered_map<std::string, ContentAnalysisTensorRuntimeRef>& rhs,
    std::string_view name) {
    const auto lhs_it = lhs.find(std::string(name));
    const auto rhs_it = rhs.find(std::string(name));
    if (lhs_it == lhs.end() || rhs_it == rhs.end()) {
        return false;
    }

    return lhs_it->second.tensor_id == rhs_it->second.tensor_id &&
           lhs_it->second.workflow_id == rhs_it->second.workflow_id &&
           lhs_it->second.execution_id == rhs_it->second.execution_id &&
           lhs_it->second.role == rhs_it->second.role &&
           same_tensor_descriptor(lhs_it->second.descriptor, rhs_it->second.descriptor) &&
           lhs_it->second.version_id == rhs_it->second.version_id &&
           !lhs_it->second.version_id.is_nil() &&
           same_version_boundary(lhs_it->second.version, rhs_it->second.version) &&
           same_version_boundaries(lhs_it->second.archived_versions,
                                   rhs_it->second.archived_versions) &&
           same_lifecycle(lhs_it->second.lifecycle, rhs_it->second.lifecycle) &&
           same_metadata(lhs_it->second.metadata, rhs_it->second.metadata);
}

bool has_pipeline_runtime_ref(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                              const node::ObjectLifecycleRoute& route,
                              RuntimeBridgeKind bridge_kind,
                              const char* core_route,
                              const char* external_key) {
    return same_route(ref.route, route) &&
           has_bridge_ref(ref.bridges, bridge_kind, core_route, external_key);
}

bool same_pipeline_runtime_governance(const ContentAnalysisPipelineObjectRuntimeRef& lhs,
                                      const ContentAnalysisPipelineObjectRuntimeRef& rhs) {
    return lhs.revision_id == rhs.revision_id &&
           lhs.version_id == rhs.version_id &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_version_boundaries(lhs.archived_versions, rhs.archived_versions) &&
           same_lifecycle(lhs.lifecycle, rhs.lifecycle) &&
           same_metadata(lhs.metadata, rhs.metadata) &&
           lhs.recorded_at_us == rhs.recorded_at_us &&
           lhs.actor == rhs.actor &&
           lhs.summary == rhs.summary;
}

template <typename PipelineObject>
bool same_pipeline_object_identity_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                         const PipelineObject&) {
    return ref.runtime_name.empty() &&
           ref.display_name.empty() &&
           same_model_info(ref.model_info, ml::ModelInfo{}) &&
           ref.name.empty() &&
           ref.description.empty() &&
           ref.input_contracts.empty() &&
           ref.output_contracts.empty();
}

bool same_pipeline_object_identity_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                         const RuntimeModelObject& object) {
    return ref.runtime_name == object.artifact.runtime_name &&
           ref.display_name == object.display_name &&
           same_model_info(ref.model_info, object.artifact.info) &&
           ref.name.empty() &&
           ref.description.empty() &&
           ref.input_contracts.empty() &&
           ref.output_contracts.empty();
}

bool same_pipeline_object_identity_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                         const RuntimeModelRevisionRecord& revision) {
    return ref.runtime_name == revision.artifact.runtime_name &&
           ref.display_name == revision.display_name &&
           same_model_info(ref.model_info, revision.artifact.info) &&
           ref.name.empty() &&
           ref.description.empty() &&
           ref.input_contracts.empty() &&
           ref.output_contracts.empty();
}

bool same_pipeline_object_identity_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                         const RuntimeWorkflowObject& object) {
    return ref.runtime_name.empty() &&
           ref.display_name.empty() &&
           same_model_info(ref.model_info, ml::ModelInfo{}) &&
           ref.name == object.name &&
           ref.description == object.description &&
           same_tensor_contracts(ref.input_contracts, object.input_contracts) &&
           same_tensor_contracts(ref.output_contracts, object.output_contracts);
}

bool same_pipeline_object_identity_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                         const RuntimeWorkflowRevisionRecord& revision) {
    return ref.runtime_name.empty() &&
           ref.display_name.empty() &&
           same_model_info(ref.model_info, ml::ModelInfo{}) &&
           ref.name == revision.name &&
           ref.description == revision.description &&
           same_tensor_contracts(ref.input_contracts, revision.input_contracts) &&
           same_tensor_contracts(ref.output_contracts, revision.output_contracts);
}

template <typename PipelineObject>
bool same_pipeline_object_linkage_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                        const PipelineObject&) {
    return ref.workflow_ids.empty() &&
           ref.output_heads.empty() &&
           ref.last_execution_id.is_nil() &&
           ref.execution_ids.empty();
}

bool same_pipeline_object_linkage_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                        const RuntimeModelObject& object) {
    return ref.workflow_ids == object.workflow_ids &&
           ref.output_heads.empty() &&
           ref.last_execution_id.is_nil() &&
           ref.execution_ids.empty();
}

bool same_pipeline_object_linkage_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                        const RuntimeWorkflowObject& object) {
    return ref.workflow_ids.empty() &&
           same_named_tensor_ids(ref.output_heads, object.output_heads) &&
           ref.last_execution_id == object.last_execution_id &&
           ref.execution_ids == object.execution_ids;
}

template <typename PipelineObject>
bool same_pipeline_object_runtime_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                        const PipelineObject& object) {
    return ref.revision_id.is_nil() &&
           ref.version_id == object.version.version_id &&
           !ref.version_id.is_nil() &&
           same_version_boundary(ref.version, object.version) &&
           same_version_boundaries(ref.archived_versions, object.archived_versions) &&
           same_lifecycle(ref.lifecycle, object.lifecycle) &&
           same_metadata(ref.metadata, object.metadata) &&
           ref.recorded_at_us == 0 &&
           ref.actor.empty() &&
           ref.summary.empty() &&
           same_pipeline_object_identity_state(ref, object) &&
           same_pipeline_object_linkage_state(ref, object);
}

template <typename RevisionRecord>
bool same_pipeline_revision_runtime_state(const ContentAnalysisPipelineObjectRuntimeRef& ref,
                                          const RevisionRecord& revision) {
    return ref.revision_id == revision.revision_id &&
           !ref.revision_id.is_nil() &&
           ref.version_id == revision.version.version_id &&
           !ref.version_id.is_nil() &&
           same_version_boundary(ref.version, revision.version) &&
           ref.archived_versions.empty() &&
           same_lifecycle(ref.lifecycle, revision.lifecycle) &&
           same_metadata(ref.metadata, revision.metadata) &&
           ref.recorded_at_us == revision.recorded_at_us &&
           ref.actor == revision.actor &&
           ref.summary == revision.summary &&
           same_pipeline_object_identity_state(ref, revision) &&
           ref.workflow_ids.empty() &&
           ref.output_heads.empty() &&
           ref.last_execution_id.is_nil() &&
           ref.execution_ids.empty();
}

RuntimeWorkspaceArchivePaths make_archive_paths(const fs::path& root, std::string_view prefix) {
    RuntimeWorkspaceArchivePaths paths;
    paths.workspace_manifest_path = (root / (std::string(prefix) + "_workspace.json")).string();
    paths.runtime_manifest_path = (root / (std::string(prefix) + "_runtime.json")).string();
    paths.tensor_store_path = (root / (std::string(prefix) + "_runtime.tensors.bin")).string();
    return paths;
}

struct TempDirGuard {
    fs::path path;

    ~TempDirGuard() {
        if (path.empty()) {
            return;
        }
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

node::ObjectLifecycleRoute make_probe_route(const ProjectId& project_id,
                                            std::string suffix) {
    node::ObjectLifecycleRoute route;
    route.project.kind = node::ObjectKind::Project;
    route.project.object_id = project_id.raw();
    route.project.interface_name = "core.project";
    route.project.external_locator = "project://probe/" + suffix;

    route.timeline.kind = node::ObjectKind::Timeline;
    route.timeline.interface_name = "core.timeline.node";
    route.timeline.external_locator = "timeline://probe/" + suffix;

    route.history.kind = node::ObjectKind::HistoryRecord;
    route.history.interface_name = "core.history";
    route.history.external_locator = "history://probe/" + suffix;

    route.delivery.kind = node::ObjectKind::DeliveryPackage;
    route.delivery.interface_name = "core.delivery.package";
    route.delivery.external_locator = "delivery://probe/" + suffix;
    return route;
}

} // namespace

int main() {
    auto outdoor = make_outdoor_scene(96, 64);
    ContentAnalysisOptions options;
    options.label = "probe.outdoor";
    options.metadata.insert_or_assign("probe.case", "outdoor");

    auto encoded_image = ContentUnderstandingSystem::encode_image_tensor(*outdoor);
    if (!encoded_image.ok()) {
        std::fprintf(stderr, "encode_image_tensor failed\n");
        return 1;
    }

    const auto& image_shape = encoded_image.value().shape();
    if (!(image_shape.size() == 4 && image_shape[0] == 1 && image_shape[1] == 64 &&
          image_shape[2] == 96 && image_shape[3] == 4)) {
        std::fprintf(stderr, "encoded image tensor shape unexpected\n");
        return 2;
    }

    auto encoded_options = ContentUnderstandingSystem::encode_options_tensor(options);
    if (!encoded_options.ok() || encoded_options.value().numel() != 3) {
        std::fprintf(stderr, "encode_options_tensor failed\n");
        return 3;
    }

    ContentRuntimeSystem runtime;
    const auto project_id = ProjectId::generate();
    runtime.set_project_identity(project_id, "Content Understanding Probe");
    ContentUnderstandingSystem system(runtime);

    options.route = make_probe_route(project_id, "content-understanding");

    auto outdoor_analysis = system.analyze_image(*outdoor, options);
    if (!outdoor_analysis.ok()) {
        std::fprintf(stderr,
                     "analyze_image failed: %s\n",
                     outdoor_analysis.error().message().c_str());
        return 4;
    }

    const auto& outdoor_record = outdoor_analysis.value();
    const auto outdoor_execution = runtime.find_execution(outdoor_record.runtime.execution_id);
    const auto outdoor_production = runtime.describe_execution(outdoor_record.runtime.execution_id);
    const auto outdoor_image_tensor =
        runtime.workspace().find_tensor(outdoor_record.runtime.image_tensor_id);
    const auto outdoor_options_tensor =
        runtime.workspace().find_tensor(outdoor_record.runtime.options_tensor_id);
    const auto outdoor_workspace_diagnostics = runtime.diagnostics();
    if (outdoor_record.runtime.execution_id.is_nil() ||
        !outdoor_execution.has_value() ||
        !outdoor_production.ok() ||
        !same_execution_runtime_surface(outdoor_record.runtime) ||
        !same_execution_runtime_ref(outdoor_record.runtime.execution, *outdoor_execution) ||
        !same_execution_runtime_ref(outdoor_record.runtime.execution,
                                    outdoor_production.value().execution) ||
        outdoor_record.runtime.workspace_id != runtime.workspace_id() ||
        outdoor_record.runtime.project_id != runtime.project_id() ||
        outdoor_record.runtime.project_name != runtime.project_name() ||
        !same_governance_rules(outdoor_record.runtime.governance, runtime.governance()) ||
        !same_workspace_diagnostics(outdoor_record.runtime.workspace_diagnostics,
                                    outdoor_workspace_diagnostics) ||
        outdoor_record.runtime.execution_version_id.is_nil() ||
        outdoor_record.runtime.execution_version.version_id !=
            outdoor_record.runtime.execution_version_id ||
        !same_version_boundary(outdoor_record.runtime.execution_version,
                               outdoor_execution->version) ||
        !same_version_boundaries(outdoor_record.runtime.execution_archived_versions,
                                 outdoor_execution->archived_versions) ||
        !outdoor_record.runtime.publish_outputs ||
        outdoor_record.runtime.publish_outputs != outdoor_execution->publish_outputs ||
        outdoor_record.runtime.workflow_last_execution_id != outdoor_record.runtime.execution_id ||
        !outdoor_record.runtime.is_workflow_last_execution ||
        outdoor_record.runtime.input_bindings.size() != 2 ||
        !same_tensor_ids(outdoor_record.runtime.input_tensor_ids,
                         outdoor_execution->input_tensor_ids) ||
        !same_tensor_runtime_refs(outdoor_record.runtime.inputs,
                                  outdoor_production.value().inputs) ||
        outdoor_record.runtime.image_tensor_id.is_nil() ||
        outdoor_record.runtime.options_tensor_id.is_nil() ||
        outdoor_record.runtime.pipeline.model_id.is_nil() ||
        outdoor_record.runtime.pipeline.workflow_id.is_nil() ||
        outdoor_record.runtime.pipeline.model_version_id.is_nil() ||
        outdoor_record.runtime.pipeline.workflow_version_id.is_nil() ||
        outdoor_record.runtime.workflow_name != ContentUnderstandingSystem::default_workflow_name() ||
        outdoor_record.runtime.label != "probe.outdoor" ||
        outdoor_record.runtime.actor != "hola.ai" ||
        outdoor_record.runtime.summary != "Analyze image content" ||
        outdoor_record.runtime.execution_state != RuntimeExecutionState::Completed ||
        outdoor_record.runtime.execution_status_code != StatusCode::Ok ||
        !outdoor_record.runtime.error_message.empty() ||
        outdoor_record.runtime.diagnostics.timestamp_us <= 0 ||
        outdoor_record.runtime.diagnostics.timestamp_us < outdoor_record.runtime.finished_at_us ||
        outdoor_record.runtime.diagnostics.memory_budget_bytes <= 0 ||
        outdoor_record.runtime.diagnostics.registered_models < 1 ||
        outdoor_record.runtime.diagnostics.live_models < 1 ||
        outdoor_record.runtime.diagnostics.cold_model_artifacts < 0 ||
        outdoor_record.runtime.diagnostics.live_models +
                outdoor_record.runtime.diagnostics.cold_model_artifacts !=
            outdoor_record.runtime.diagnostics.registered_models ||
        outdoor_record.runtime.diagnostics.tracked_tensors < 2 ||
        outdoor_record.runtime.diagnostics.checks.size() < 3 ||
        outdoor_record.runtime.lifecycle.created_at_us != outdoor_record.runtime.created_at_us ||
        outdoor_record.runtime.lifecycle.updated_at_us != outdoor_record.runtime.finished_at_us ||
        outdoor_record.runtime.created_at_us <= 0 ||
        outdoor_record.runtime.started_at_us < outdoor_record.runtime.created_at_us ||
        outdoor_record.runtime.finished_at_us < outdoor_record.runtime.started_at_us ||
        outdoor_record.runtime.audit_ids.size() < 2 ||
        outdoor_record.runtime.batch.has_value() ||
        outdoor_record.runtime.recovery.has_value() ||
        !outdoor_record.runtime.background_tasks.empty() ||
        outdoor_record.runtime.inference_time_ms < 0.0 ||
        !outdoor_record.runtime.recovery_id.is_nil() ||
        !has_input_binding(outdoor_record.runtime.input_bindings,
                           "image_rgba",
                           outdoor_record.runtime.image_tensor_id,
                           false) ||
        !has_input_binding(outdoor_record.runtime.input_bindings,
                           "analysis_config",
                           outdoor_record.runtime.options_tensor_id,
                           false) ||
        outdoor_record.runtime.label != outdoor_execution->label ||
        outdoor_record.runtime.actor != outdoor_execution->actor ||
        outdoor_record.runtime.summary != outdoor_execution->summary ||
        !has_metadata_value(outdoor_record.runtime.metadata, "probe.case", "outdoor") ||
        !has_metadata_value(outdoor_record.runtime.metadata, "ai.execution_kind", "image_analysis") ||
        !has_metadata_value(outdoor_record.runtime.metadata, "ai.subsystem", "content_understanding") ||
        !has_metadata_value(outdoor_record.runtime.metadata, "ai.pipeline", "heuristic") ||
        !has_metadata_value(outdoor_record.runtime.metadata, "ai.label", "probe.outdoor")) {
        std::fprintf(stderr, "runtime references were not populated\n");
        return 5;
    }
    const auto live_audits = runtime.audit_log();
    if (!has_runtime_audit_refs(outdoor_record.runtime.audit_ids,
                                outdoor_record.runtime.audits,
                                live_audits)) {
        std::fprintf(stderr, "execution audit refs did not match the live audit log\n");
        return 5;
    }
    if (!(has_tag(outdoor_record.tags.scene_tags, "outdoor") &&
          has_tag(outdoor_record.tags.object_tags, "sky") &&
          has_tag(outdoor_record.tags.object_tags, "plant") &&
          outdoor_record.quality_score > 20.0f &&
          !outdoor_record.dominant_colors.empty())) {
        std::fprintf(stderr, "outdoor analysis content unexpected\n");
        return 6;
    }
    if (!same_tensor_ids(outdoor_record.runtime.output_tensor_ids,
                         outdoor_execution->output_tensor_ids) ||
        !same_tensor_runtime_refs(outdoor_record.runtime.outputs,
                                  outdoor_production.value().outputs) ||
        outdoor_record.runtime.output_tensors.size() < 8 ||
        !same_named_tensor_ids(outdoor_record.runtime.output_tensors,
                               outdoor_record.runtime.output_heads)) {
        std::fprintf(stderr, "execution outputs were not published\n");
        return 7;
    }
    if (outdoor_record.runtime.output_runtime_refs.size() !=
            outdoor_record.runtime.output_tensors.size() ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      outdoor_record.runtime.output_runtime_refs,
                                      outdoor_record.runtime.output_tensors,
                                      "metrics",
                                      options.route,
                                      RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "history://probe/content-understanding") ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      outdoor_record.runtime.output_runtime_refs,
                                      outdoor_record.runtime.output_tensors,
                                      "text_regions",
                                      options.route,
                                      RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "delivery://probe/content-understanding")) {
        std::fprintf(stderr, "analysis result did not expose output tensor lifecycle context\n");
        return 8;
    }
    if (outdoor_record.runtime.output_head_runtime_refs.size() !=
            outdoor_record.runtime.output_heads.size() ||
        !same_named_tensor_ids(outdoor_record.runtime.output_heads,
                               outdoor_record.runtime.output_tensors) ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      outdoor_record.runtime.output_head_runtime_refs,
                                      outdoor_record.runtime.output_heads,
                                      "metrics",
                                      options.route,
                                      RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "history://probe/content-understanding") ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      outdoor_record.runtime.output_head_runtime_refs,
                                      outdoor_record.runtime.output_heads,
                                      "text_regions",
                                      options.route,
                                      RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "delivery://probe/content-understanding")) {
        std::fprintf(stderr, "analysis result did not expose workflow output head lifecycle context\n");
        return 9;
    }
    const bool has_model_runtime_ref =
        has_pipeline_runtime_ref(outdoor_record.runtime.pipeline.model,
                                 options.route,
                                 RuntimeBridgeKind::HistoryRecord,
                                 "core.history",
                                 "history://probe/content-understanding");
    const bool has_model_revision_runtime_ref =
        has_pipeline_runtime_ref(outdoor_record.runtime.pipeline.model_revision,
                                 options.route,
                                 RuntimeBridgeKind::HistoryRecord,
                                 "core.history",
                                 "history://probe/content-understanding");
    const bool has_workflow_runtime_ref =
        has_pipeline_runtime_ref(outdoor_record.runtime.pipeline.workflow,
                                 options.route,
                                 RuntimeBridgeKind::DeliveryPackage,
                                 "core.delivery.package",
                                 "delivery://probe/content-understanding");
    const bool has_workflow_revision_runtime_ref =
        has_pipeline_runtime_ref(outdoor_record.runtime.pipeline.workflow_revision,
                                 options.route,
                                 RuntimeBridgeKind::DeliveryPackage,
                                 "core.delivery.package",
                                 "delivery://probe/content-understanding");
    if (!has_model_runtime_ref ||
        !has_model_revision_runtime_ref ||
        !has_workflow_runtime_ref ||
        !has_workflow_revision_runtime_ref) {
        std::fprintf(stderr,
                     "analysis result did not expose pipeline lifecycle context "
                     "(model=%d model_revision=%d workflow=%d workflow_revision=%d)\n",
                     has_model_runtime_ref ? 1 : 0,
                     has_model_revision_runtime_ref ? 1 : 0,
                     has_workflow_runtime_ref ? 1 : 0,
                     has_workflow_revision_runtime_ref ? 1 : 0);
        return 9;
    }
    const auto outdoor_model =
        runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    const auto outdoor_workflow =
        runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    const auto outdoor_model_revision =
        runtime.find_model_revision(outdoor_record.runtime.pipeline.model_id,
                                    outdoor_record.runtime.pipeline.model_version_id);
    const auto outdoor_workflow_revision =
        runtime.find_workflow_revision(outdoor_record.runtime.pipeline.workflow_id,
                                       outdoor_record.runtime.pipeline.workflow_version_id);
    if (!outdoor_model.has_value() ||
        !same_pipeline_object_runtime_state(outdoor_record.runtime.pipeline.model, *outdoor_model) ||
        !outdoor_workflow.has_value() ||
        !same_pipeline_object_runtime_state(outdoor_record.runtime.pipeline.workflow,
                                            *outdoor_workflow) ||
        !outdoor_model_revision.has_value() ||
        !same_pipeline_revision_runtime_state(outdoor_record.runtime.pipeline.model_revision,
                                              *outdoor_model_revision) ||
        !outdoor_workflow_revision.has_value() ||
        !same_pipeline_revision_runtime_state(outdoor_record.runtime.pipeline.workflow_revision,
                                              *outdoor_workflow_revision)) {
        std::fprintf(stderr,
                     "analysis result did not mirror pipeline governance facts\n");
        return 10;
    }
    if (outdoor_workflow->input_contracts.size() != 2 ||
        outdoor_workflow->output_contracts.size() != 8 ||
        !has_tensor_contract(outdoor_record.runtime.pipeline.workflow.input_contracts,
                             "image_rgba",
                             {1, -1, -1, 4},
                             "rgba_image_nhwc") ||
        !has_tensor_contract(outdoor_record.runtime.pipeline.workflow.input_contracts,
                             "analysis_config",
                             {3},
                             "analysis_thresholds") ||
        !has_tensor_contract(outdoor_record.runtime.pipeline.workflow.output_contracts,
                             "metrics",
                             {8},
                             "quality_and_summary_metrics") ||
        !has_tensor_contract(outdoor_record.runtime.pipeline.workflow.output_contracts,
                             "text_regions",
                             {-1, 6},
                             "text_region_rows")) {
        std::fprintf(stderr,
                     "analysis workflow did not expose formal tensor contracts\n");
        return 10;
    }
    if (!same_route(outdoor_record.runtime.route, options.route) ||
        !has_bridge_ref(outdoor_record.runtime.bridges,
                        RuntimeBridgeKind::TimelineNode,
                        "core.timeline.node",
                        "timeline://probe/content-understanding") ||
        !has_bridge_ref(outdoor_record.runtime.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(outdoor_record.runtime.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding")) {
        std::fprintf(stderr, "analysis result did not expose effective execution lifecycle context\n");
        return 10;
    }
    if (outdoor_record.runtime.image_input.tensor_id != outdoor_record.runtime.image_tensor_id ||
        !outdoor_image_tensor.has_value() ||
        !same_route(outdoor_record.runtime.image_input.route, options.route) ||
        !same_tensor_runtime_ref_state(outdoor_record.runtime.image_input,
                                       *outdoor_image_tensor) ||
        !has_bridge_ref(outdoor_record.runtime.image_input.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        outdoor_record.runtime.options_input.tensor_id != outdoor_record.runtime.options_tensor_id ||
        !outdoor_options_tensor.has_value() ||
        !same_route(outdoor_record.runtime.options_input.route, options.route) ||
        !same_tensor_runtime_ref_state(outdoor_record.runtime.options_input,
                                       *outdoor_options_tensor) ||
        !has_bridge_ref(outdoor_record.runtime.options_input.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding")) {
        std::fprintf(stderr, "analysis result did not expose input tensor lifecycle context\n");
        return 11;
    }

    auto decoded = system.decode_execution(outdoor_record.runtime.execution_id);
    if (!decoded.ok()) {
        std::fprintf(stderr,
                     "decode_execution failed: %s\n",
                     decoded.error().message().c_str());
        return 12;
    }

    const auto& decoded_record = decoded.value();
    if (decoded_record.runtime.execution_version_id != outdoor_record.runtime.execution_version_id ||
        decoded_record.runtime.workspace_id != outdoor_record.runtime.workspace_id ||
        decoded_record.runtime.project_id != outdoor_record.runtime.project_id ||
        decoded_record.runtime.project_name != outdoor_record.runtime.project_name ||
        !same_governance_rules(decoded_record.runtime.governance,
                               outdoor_record.runtime.governance) ||
        !same_workspace_diagnostics(decoded_record.runtime.workspace_diagnostics,
                                    outdoor_record.runtime.workspace_diagnostics) ||
        !same_execution_runtime_surface(decoded_record.runtime) ||
        !same_execution_runtime_ref(decoded_record.runtime.execution,
                                    outdoor_record.runtime.execution) ||
        !same_version_boundary(decoded_record.runtime.execution_version,
                               outdoor_record.runtime.execution_version) ||
        !same_version_boundaries(decoded_record.runtime.execution_archived_versions,
                                 outdoor_record.runtime.execution_archived_versions) ||
        !same_tensor_ids(decoded_record.runtime.input_tensor_ids,
                         outdoor_record.runtime.input_tensor_ids) ||
        !same_tensor_runtime_refs(decoded_record.runtime.inputs,
                                  outdoor_record.runtime.inputs) ||
        !same_tensor_ids(decoded_record.runtime.output_tensor_ids,
                         outdoor_record.runtime.output_tensor_ids) ||
        !same_tensor_runtime_refs(decoded_record.runtime.outputs,
                                  outdoor_record.runtime.outputs) ||
        !same_input_bindings(decoded_record.runtime.input_bindings,
                             outdoor_record.runtime.input_bindings) ||
        decoded_record.runtime.image_tensor_id != outdoor_record.runtime.image_tensor_id ||
        decoded_record.runtime.options_tensor_id != outdoor_record.runtime.options_tensor_id ||
        !same_execution_head_state(decoded_record.runtime, outdoor_record.runtime) ||
        !has_tag(decoded_record.tags.scene_tags, "outdoor") ||
        decoded_record.runtime.pipeline.model_version_id !=
            outdoor_record.runtime.pipeline.model_version_id ||
        decoded_record.runtime.pipeline.workflow_version_id !=
            outdoor_record.runtime.pipeline.workflow_version_id ||
        !same_pipeline_runtime_governance(decoded_record.runtime.pipeline.model,
                                          outdoor_record.runtime.pipeline.model) ||
        !same_pipeline_runtime_governance(decoded_record.runtime.pipeline.model_revision,
                                          outdoor_record.runtime.pipeline.model_revision) ||
        !same_pipeline_runtime_governance(decoded_record.runtime.pipeline.workflow,
                                          outdoor_record.runtime.pipeline.workflow) ||
        !same_pipeline_runtime_governance(decoded_record.runtime.pipeline.workflow_revision,
                                          outdoor_record.runtime.pipeline.workflow_revision) ||
        !same_route(decoded_record.runtime.pipeline.model.route,
                    outdoor_record.runtime.pipeline.model.route) ||
        !same_route(decoded_record.runtime.pipeline.model_revision.route,
                    outdoor_record.runtime.pipeline.model_revision.route) ||
        !same_route(decoded_record.runtime.pipeline.workflow.route,
                    outdoor_record.runtime.pipeline.workflow.route) ||
        !same_route(decoded_record.runtime.pipeline.workflow_revision.route,
                    outdoor_record.runtime.pipeline.workflow_revision.route) ||
        !same_route(decoded_record.runtime.route, outdoor_record.runtime.route) ||
        !same_route(decoded_record.runtime.image_input.route, outdoor_record.runtime.image_input.route) ||
        !same_tensor_runtime_version_state(decoded_record.runtime.image_input,
                                           outdoor_record.runtime.image_input) ||
        !same_route(decoded_record.runtime.options_input.route, outdoor_record.runtime.options_input.route) ||
        !same_tensor_runtime_version_state(decoded_record.runtime.options_input,
                                           outdoor_record.runtime.options_input) ||
        !has_bridge_ref(decoded_record.runtime.pipeline.model.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(decoded_record.runtime.pipeline.model_revision.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(decoded_record.runtime.pipeline.workflow.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !has_bridge_ref(decoded_record.runtime.pipeline.workflow_revision.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !has_bridge_ref(decoded_record.runtime.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(decoded_record.runtime.image_input.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(decoded_record.runtime.options_input.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      decoded_record.runtime.output_runtime_refs,
                                      decoded_record.runtime.output_tensors,
                                      "metrics",
                                      options.route,
                                      RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "history://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(decoded_record.runtime.output_runtime_refs,
                                               outdoor_record.runtime.output_runtime_refs,
                                               "metrics") ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      decoded_record.runtime.output_runtime_refs,
                                      decoded_record.runtime.output_tensors,
                                      "text_regions",
                                      options.route,
                                      RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "delivery://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(decoded_record.runtime.output_runtime_refs,
                                               outdoor_record.runtime.output_runtime_refs,
                                               "text_regions") ||
        decoded_record.runtime.output_head_runtime_refs.size() !=
            decoded_record.runtime.output_heads.size() ||
        !same_named_tensor_ids(decoded_record.runtime.output_heads,
                               decoded_record.runtime.output_tensors) ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      decoded_record.runtime.output_head_runtime_refs,
                                      decoded_record.runtime.output_heads,
                                      "metrics",
                                      options.route,
                                      RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "history://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(decoded_record.runtime.output_head_runtime_refs,
                                               outdoor_record.runtime.output_head_runtime_refs,
                                               "metrics") ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      decoded_record.runtime.output_head_runtime_refs,
                                      decoded_record.runtime.output_heads,
                                      "text_regions",
                                      options.route,
                                      RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "delivery://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(decoded_record.runtime.output_head_runtime_refs,
                                               outdoor_record.runtime.output_head_runtime_refs,
                                               "text_regions") ||
        !has_bridge_ref(decoded_record.runtime.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !same_execution_request_state(decoded_record.runtime, outdoor_record.runtime) ||
        decoded_record.runtime.execution_state != outdoor_record.runtime.execution_state ||
        decoded_record.runtime.execution_status_code != outdoor_record.runtime.execution_status_code ||
        decoded_record.runtime.error_message != outdoor_record.runtime.error_message ||
        !same_lifecycle(decoded_record.runtime.lifecycle, outdoor_record.runtime.lifecycle) ||
        !same_diagnostics_snapshot(decoded_record.runtime.diagnostics,
                                   outdoor_record.runtime.diagnostics) ||
        decoded_record.runtime.batch.has_value() != outdoor_record.runtime.batch.has_value() ||
        decoded_record.runtime.recovery.has_value() != outdoor_record.runtime.recovery.has_value() ||
        !same_background_task_runtime_refs(decoded_record.runtime.background_tasks,
                                           outdoor_record.runtime.background_tasks) ||
        decoded_record.runtime.recovery_id != outdoor_record.runtime.recovery_id ||
        decoded_record.runtime.audit_ids != outdoor_record.runtime.audit_ids ||
        !same_workspace_audits(decoded_record.runtime.audits, outdoor_record.runtime.audits) ||
        decoded_record.runtime.metadata != outdoor_record.runtime.metadata ||
        decoded_record.runtime.created_at_us != outdoor_record.runtime.created_at_us ||
        decoded_record.runtime.started_at_us != outdoor_record.runtime.started_at_us ||
        decoded_record.runtime.finished_at_us != outdoor_record.runtime.finished_at_us ||
        decoded_record.runtime.inference_time_ms != outdoor_record.runtime.inference_time_ms) {
        std::fprintf(stderr, "decoded execution did not round-trip runtime metadata\n");
        return 13;
    }

    auto validation = runtime.validate();
    if (!validation.ok()) {
        std::fprintf(stderr,
                     "runtime validation failed: %s\n",
                     validation.error().message().c_str());
        return 14;
    }

    const auto timeline_subjects =
        runtime.find_bridge_subjects("timeline://probe/content-understanding");
    const auto history_subjects =
        runtime.find_bridge_subjects("history://probe/content-understanding");
    const auto delivery_subjects =
        runtime.find_bridge_subjects("delivery://probe/content-understanding");
    const auto project_subjects =
        runtime.find_bridge_subjects("project://probe/content-understanding");

    if (!has_subject_kind(timeline_subjects, RuntimeWorkspaceObjectKind::Execution) ||
        !has_subject_kind(history_subjects, RuntimeWorkspaceObjectKind::Execution) ||
        !has_subject_kind(delivery_subjects, RuntimeWorkspaceObjectKind::Execution) ||
        !has_subject_kind(project_subjects, RuntimeWorkspaceObjectKind::Model)) {
        std::fprintf(stderr, "route lifecycle anchors did not materialize runtime bridge subjects\n");
        return 15;
    }

    const auto bindings = runtime.bridge_bindings();
    if (!has_binding(bindings,
                     RuntimeWorkspaceObjectKind::Execution,
                     "core.timeline.node",
                     "timeline://probe/content-understanding") ||
        !has_binding(bindings,
                     RuntimeWorkspaceObjectKind::Execution,
                     "core.history",
                     "history://probe/content-understanding") ||
        !has_binding(bindings,
                     RuntimeWorkspaceObjectKind::Execution,
                     "core.delivery.package",
                     "delivery://probe/content-understanding")) {
        std::fprintf(stderr, "execution bridge bindings did not retain route-derived external locators\n");
        return 16;
    }

    const auto runtime_model =
        runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    if (!runtime_model.has_value()) {
        std::fprintf(stderr, "runtime model disappeared before revision inspection\n");
        return 160;
    }

    auto model_revision = runtime.describe_model_revision(
        runtime_model->id,
        runtime_model->version.version_id);
    if (!model_revision.ok() ||
        !has_subject_id(project_subjects,
                        RuntimeWorkspaceObjectKind::ModelRevision,
                        model_revision.value().model_revision.revision_id) ||
        !has_binding_for_subject(bindings,
                                 RuntimeWorkspaceObjectKind::ModelRevision,
                                 model_revision.value().model_revision.revision_id,
                                 "core.project",
                                 "project://probe/content-understanding") ||
        !has_bridge_ref(model_revision.value().model_revision.bridges,
                        RuntimeBridgeKind::Project,
                        "core.project",
                        "project://probe/content-understanding")) {
        std::fprintf(stderr, "model revision bridge surface was not materialized\n");
        return 161;
    }

    auto model_revision_by_handle =
        runtime.describe_model_revision(model_revision.value().model_revision.revision_id);
    if (!model_revision_by_handle.ok() ||
        model_revision_by_handle.value().model_revision.revision_id !=
            model_revision.value().model_revision.revision_id ||
        model_revision_by_handle.value().model_revision.version_id !=
            model_revision.value().model_revision.version_id ||
        !has_audit_attribute(model_revision_by_handle.value().audits,
                             "revision_id",
                             model_revision.value().model_revision.revision_id.to_string()) ||
        !has_audit_attribute(model_revision_by_handle.value().audits,
                             "version_id",
                             model_revision.value().model_revision.version_id.to_string())) {
        std::fprintf(stderr, "model revision production record lost revision audit attribution\n");
        return 162;
    }

    ContentRuntimeSystem lifecycle_runtime;
    const auto lifecycle_project_id = ProjectId::generate();
    lifecycle_runtime.set_project_identity(lifecycle_project_id,
                                           "Content Understanding Probe Lifecycle");
    ContentUnderstandingSystem lifecycle_system(lifecycle_runtime);

    ContentAnalysisOptions lifecycle_options = options;
    lifecycle_options.label = "probe.lifecycle";
    lifecycle_options.route = make_probe_route(lifecycle_project_id, "content-understanding-lifecycle");
    lifecycle_options.metadata.insert_or_assign("probe.case", "workflow-lifecycle");

    auto lifecycle_analysis = lifecycle_system.analyze_image(*outdoor, lifecycle_options);
    if (!lifecycle_analysis.ok()) {
        std::fprintf(stderr,
                     "lifecycle analyze_image failed: %s\n",
                     lifecycle_analysis.error().message().c_str());
        return 163;
    }

    const auto lifecycle_workflow =
        lifecycle_runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    if (!lifecycle_workflow.has_value()) {
        std::fprintf(stderr, "lifecycle workflow disappeared before update\n");
        return 164;
    }

    RuntimeLifecycleUpdate lifecycle_update;
    lifecycle_update.approval_state = RuntimeApprovalState::Approved;
    lifecycle_update.delivery_state = RuntimeDeliveryState::ReadyForDelivery;
    lifecycle_update.actor = "probe";
    lifecycle_update.summary = "workflow_lifecycle_publish";
    auto lifecycle_update_status =
        lifecycle_runtime.update_workflow_lifecycle(lifecycle_workflow->id, lifecycle_update);
    if (!lifecycle_update_status.ok()) {
        std::fprintf(stderr,
                     "update_workflow_lifecycle failed: %s\n",
                     lifecycle_update_status.error().message().c_str());
        return 165;
    }

    const auto updated_lifecycle_workflow = lifecycle_runtime.find_workflow(lifecycle_workflow->id);
    if (!updated_lifecycle_workflow.has_value()) {
        std::fprintf(stderr, "lifecycle workflow disappeared after update\n");
        return 166;
    }

    auto lifecycle_revision = lifecycle_runtime.describe_workflow_revision(
        updated_lifecycle_workflow->id,
        updated_lifecycle_workflow->version.version_id);
    const auto lifecycle_subjects =
        lifecycle_runtime.find_bridge_subjects("project://probe/content-understanding-lifecycle");
    const auto lifecycle_bindings = lifecycle_runtime.bridge_bindings();
    auto lifecycle_revision_by_handle = lifecycle_runtime.describe_workflow_revision(
        lifecycle_revision.ok()
            ? lifecycle_revision.value().workflow_revision.revision_id
            : StableId{});
    if (!lifecycle_revision.ok() ||
        !has_subject_id(lifecycle_subjects,
                        RuntimeWorkspaceObjectKind::WorkflowRevision,
                        lifecycle_revision.value().workflow_revision.revision_id) ||
        !has_binding_for_subject(lifecycle_bindings,
                                 RuntimeWorkspaceObjectKind::WorkflowRevision,
                                 lifecycle_revision.value().workflow_revision.revision_id,
                                 "core.project",
                                 "project://probe/content-understanding-lifecycle") ||
        !has_bridge_ref(lifecycle_revision.value().workflow_revision.bridges,
                        RuntimeBridgeKind::Project,
                        "core.project",
                        "project://probe/content-understanding-lifecycle") ||
        !lifecycle_revision_by_handle.ok() ||
        lifecycle_revision_by_handle.value().workflow_revision.revision_id !=
            lifecycle_revision.value().workflow_revision.revision_id ||
        lifecycle_revision_by_handle.value().workflow_revision.version_id !=
            updated_lifecycle_workflow->version.version_id ||
        lifecycle_revision_by_handle.value().workflow_revision.lifecycle.approval_state !=
            RuntimeApprovalState::Approved ||
        lifecycle_revision_by_handle.value().workflow_revision.lifecycle.delivery_state !=
            RuntimeDeliveryState::ReadyForDelivery ||
        !has_audit_attribute(lifecycle_revision_by_handle.value().audits,
                             "revision_id",
                             lifecycle_revision.value().workflow_revision.revision_id.to_string()) ||
        !has_audit_attribute(lifecycle_revision_by_handle.value().audits,
                             "version_id",
                             updated_lifecycle_workflow->version.version_id.to_string())) {
        std::fprintf(stderr,
                     "workflow lifecycle revision did not rebuild bridge/audit surfaces\n");
        return 167;
    }

    ContentRuntimeSystem anchored_runtime;
    const auto anchored_project_id = ProjectId::generate();
    anchored_runtime.set_project_identity(anchored_project_id,
                                          "Content Understanding Probe Workflow Revision Anchor");

    RuntimeModelRegistration anchored_model_registration;
    anchored_model_registration.runtime_name = "probe.workflow_revision_anchor";
    anchored_model_registration.display_name = "Probe Workflow Revision Anchor";
    anchored_model_registration.route =
        make_probe_route(anchored_project_id, "workflow-revision-anchor-model");
    anchored_model_registration.actor = "probe";
    anchored_model_registration.summary = "register_model_v1";

    auto anchored_model_id = anchored_runtime.register_model(
        anchored_model_registration,
        std::make_shared<ProbeWorkflowRevisionModel>("1.0"));
    if (!anchored_model_id.ok()) {
        std::fprintf(stderr,
                     "anchored register_model v1 failed: %s\n",
                     anchored_model_id.error().message().c_str());
        return 168;
    }

    const auto initial_anchored_model = anchored_runtime.find_model(anchored_model_id.value());
    if (!initial_anchored_model.has_value()) {
        std::fprintf(stderr, "anchored model disappeared after initial registration\n");
        return 169;
    }

    RuntimeWorkflowCreateInfo anchored_workflow_info;
    anchored_workflow_info.name = "probe.workflow_revision_anchor";
    anchored_workflow_info.description = "Probe workflow revision anchor";
    anchored_workflow_info.model_id = anchored_model_id.value();
    anchored_workflow_info.route =
        make_probe_route(anchored_project_id, "workflow-revision-anchor-workflow");
    anchored_workflow_info.actor = "probe";
    anchored_workflow_info.summary = "create_workflow";

    auto anchored_workflow_id = anchored_runtime.create_workflow(anchored_workflow_info);
    if (!anchored_workflow_id.ok()) {
        std::fprintf(stderr,
                     "anchored create_workflow failed: %s\n",
                     anchored_workflow_id.error().message().c_str());
        return 170;
    }

    const auto anchored_workflow = anchored_runtime.find_workflow(anchored_workflow_id.value());
    if (!anchored_workflow.has_value()) {
        std::fprintf(stderr, "anchored workflow disappeared after creation\n");
        return 171;
    }

    auto anchored_workflow_revision = anchored_runtime.describe_workflow_revision(
        anchored_workflow_id.value(),
        anchored_workflow->version.version_id);
    if (!anchored_workflow_revision.ok() ||
        anchored_workflow_revision.value().model_revision.version_id !=
            initial_anchored_model->version.version_id) {
        std::fprintf(stderr, "anchored workflow revision did not capture its initial model version\n");
        return 172;
    }

    const auto anchored_revision_id =
        anchored_workflow_revision.value().workflow_revision.revision_id;
    const auto anchored_model_version_id =
        anchored_workflow_revision.value().model_revision.version_id;

    anchored_model_registration.summary = "register_model_v2";
    auto anchored_model_reregistration = anchored_runtime.register_model(
        anchored_model_registration,
        std::make_shared<ProbeWorkflowRevisionModel>("2.0"));
    if (!anchored_model_reregistration.ok() ||
        anchored_model_reregistration.value() != anchored_model_id.value()) {
        std::fprintf(stderr,
                     "anchored register_model v2 failed: %s\n",
                     anchored_model_reregistration.ok()
                         ? "model id changed unexpectedly"
                         : anchored_model_reregistration.error().message().c_str());
        return 173;
    }

    const auto current_anchored_model = anchored_runtime.find_model(anchored_model_id.value());
    auto anchored_workflow_revision_by_handle =
        anchored_runtime.describe_workflow_revision(anchored_revision_id);
    if (!current_anchored_model.has_value() ||
        current_anchored_model->version.version_id == anchored_model_version_id ||
        !anchored_workflow_revision_by_handle.ok() ||
        anchored_workflow_revision_by_handle.value().model.version_id !=
            current_anchored_model->version.version_id ||
        anchored_workflow_revision_by_handle.value().model_revision.version_id !=
            anchored_model_version_id ||
        !has_audit_attribute(anchored_workflow_revision_by_handle.value().audits,
                             "model_version_id",
                             anchored_model_version_id.to_string())) {
        std::fprintf(stderr,
                     "workflow revision production drifted away from its anchored model revision\n");
        return 174;
    }

    auto portrait = make_portrait_scene(96, 96);
    auto portrait_analysis = system.analyze_image(*portrait);
    if (!portrait_analysis.ok()) {
        std::fprintf(stderr,
                     "portrait analyze_image failed: %s\n",
                     portrait_analysis.error().message().c_str());
        return 17;
    }

    const auto& portrait_record = portrait_analysis.value();
    if (portrait_record.faces.empty() || !portrait_record.tags.has_faces ||
        !has_tag(portrait_record.tags.object_tags, "person") ||
        portrait_record.runtime.workflow_last_execution_id !=
            portrait_record.runtime.execution_id ||
        !portrait_record.runtime.is_workflow_last_execution) {
        std::fprintf(stderr, "portrait analysis did not recover face/person tags\n");
        return 18;
    }
    if (!same_route(portrait_record.runtime.route, options.route) ||
        !has_bridge_ref(portrait_record.runtime.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(portrait_record.runtime.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding")) {
        std::fprintf(stderr,
                     "route-less pipeline reuse did not expose inherited execution lifecycle context\n");
        return 19;
    }
    if (!same_route(portrait_record.runtime.image_input.route, options.route) ||
        !has_bridge_ref(portrait_record.runtime.image_input.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(portrait_record.runtime.image_input.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        portrait_record.runtime.options_input.tensor_id != portrait_record.runtime.options_tensor_id ||
        !same_route(portrait_record.runtime.options_input.route, options.route) ||
        !has_bridge_ref(portrait_record.runtime.options_input.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(portrait_record.runtime.options_input.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding")) {
        std::fprintf(stderr,
                     "reused route-less analysis did not expose inherited input tensor bridges\n");
        return 20;
    }
    if (portrait_record.runtime.output_head_runtime_refs.size() !=
            portrait_record.runtime.output_heads.size() ||
        !same_named_tensor_ids(portrait_record.runtime.output_heads,
                               portrait_record.runtime.output_tensors) ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      portrait_record.runtime.output_head_runtime_refs,
                                      portrait_record.runtime.output_heads,
                                      "metrics",
                                      options.route,
                                      RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "history://probe/content-understanding") ||
        !has_named_output_runtime_ref(runtime.workspace(),
                                      portrait_record.runtime.output_head_runtime_refs,
                                      portrait_record.runtime.output_heads,
                                      "text_regions",
                                      options.route,
                                      RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "delivery://probe/content-understanding")) {
        std::fprintf(stderr,
                     "reused route-less analysis did not expose current workflow output heads\n");
        return 21;
    }

    auto stale_outdoor = system.decode_execution(outdoor_record.runtime.execution_id);
    if (!stale_outdoor.ok()) {
        std::fprintf(stderr,
                     "stale outdoor decode_execution failed: %s\n",
                     stale_outdoor.error().message().c_str());
        return 22;
    }
    const auto current_model =
        runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    const auto current_workflow =
        runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    if (stale_outdoor.value().runtime.output_head_runtime_refs.size() !=
            stale_outdoor.value().runtime.output_heads.size() ||
        !current_model.has_value() ||
        !same_pipeline_object_runtime_state(stale_outdoor.value().runtime.pipeline.model,
                                            *current_model) ||
        !current_workflow.has_value() ||
        !same_pipeline_object_runtime_state(stale_outdoor.value().runtime.pipeline.workflow,
                                            *current_workflow) ||
        !same_tensor_ids(stale_outdoor.value().runtime.input_tensor_ids,
                         outdoor_record.runtime.input_tensor_ids) ||
        !same_tensor_ids(stale_outdoor.value().runtime.output_tensor_ids,
                         outdoor_record.runtime.output_tensor_ids) ||
        !same_named_tensor_ids(stale_outdoor.value().runtime.output_heads,
                               stale_outdoor.value().runtime.output_tensors) ||
        !same_named_tensor_ids(stale_outdoor.value().runtime.pipeline.workflow.output_heads,
                               portrait_record.runtime.output_heads) ||
        same_named_tensor_ids(stale_outdoor.value().runtime.pipeline.workflow.output_heads,
                              stale_outdoor.value().runtime.output_heads) ||
        stale_outdoor.value().runtime.pipeline.workflow.last_execution_id !=
            portrait_record.runtime.execution_id ||
        !has_matching_named_output_runtime_ref(stale_outdoor.value().runtime.output_head_runtime_refs,
                                               outdoor_record.runtime.output_head_runtime_refs,
                                               "metrics") ||
        !has_matching_named_output_runtime_ref(stale_outdoor.value().runtime.output_head_runtime_refs,
                                               outdoor_record.runtime.output_head_runtime_refs,
                                               "text_regions") ||
        !same_input_bindings(stale_outdoor.value().runtime.input_bindings,
                             outdoor_record.runtime.input_bindings) ||
        stale_outdoor.value().runtime.workflow_last_execution_id !=
            portrait_record.runtime.execution_id ||
        stale_outdoor.value().runtime.is_workflow_last_execution) {
        std::fprintf(stderr,
                     "superseded execution lost frozen output-head ownership\n");
        return 23;
    }

    ContentRuntimeSystem refreshed_runtime;
    const auto refreshed_project_id = ProjectId::generate();
    refreshed_runtime.set_project_identity(refreshed_project_id,
                                           "Content Understanding Refresh Probe");
    ContentUnderstandingSystem refreshed_system(refreshed_runtime);

    ContentAnalysisOptions bootstrap_options;
    bootstrap_options.label = "probe.bootstrap";
    auto bootstrap_analysis = refreshed_system.analyze_image(*outdoor, bootstrap_options);
    if (!bootstrap_analysis.ok()) {
        std::fprintf(stderr,
                     "bootstrap analyze_image failed: %s\n",
                     bootstrap_analysis.error().message().c_str());
        return 20;
    }

    ContentAnalysisOptions refreshed_options;
    refreshed_options.label = "probe.refresh";
    refreshed_options.route =
        make_probe_route(refreshed_project_id, "content-understanding-refresh");
    auto refreshed_analysis = refreshed_system.analyze_image(*outdoor, refreshed_options);
    if (!refreshed_analysis.ok()) {
        std::fprintf(stderr,
                     "refreshed analyze_image failed: %s\n",
                     refreshed_analysis.error().message().c_str());
        return 22;
    }
    if (!has_pipeline_runtime_ref(refreshed_analysis.value().runtime.pipeline.model,
                                  refreshed_options.route,
                                  RuntimeBridgeKind::HistoryRecord,
                                  "core.history",
                                  "history://probe/content-understanding-refresh") ||
        !has_pipeline_runtime_ref(refreshed_analysis.value().runtime.pipeline.model_revision,
                                  refreshed_options.route,
                                  RuntimeBridgeKind::HistoryRecord,
                                  "core.history",
                                  "history://probe/content-understanding-refresh") ||
        !has_pipeline_runtime_ref(refreshed_analysis.value().runtime.pipeline.workflow,
                                  refreshed_options.route,
                                  RuntimeBridgeKind::DeliveryPackage,
                                  "core.delivery.package",
                                  "delivery://probe/content-understanding-refresh") ||
        !has_pipeline_runtime_ref(refreshed_analysis.value().runtime.pipeline.workflow_revision,
                                  refreshed_options.route,
                                  RuntimeBridgeKind::DeliveryPackage,
                                  "core.delivery.package",
                                  "delivery://probe/content-understanding-refresh") ||
        refreshed_analysis.value().runtime.pipeline.model_version_id.is_nil() ||
        refreshed_analysis.value().runtime.pipeline.workflow_version_id.is_nil() ||
        refreshed_analysis.value().runtime.pipeline.model_version_id ==
            bootstrap_analysis.value().runtime.pipeline.model_version_id ||
        refreshed_analysis.value().runtime.pipeline.workflow_version_id ==
            bootstrap_analysis.value().runtime.pipeline.workflow_version_id) {
        std::fprintf(stderr,
                     "reused pipeline analysis did not expose refreshed pipeline revision context\n");
        return 23;
    }

    auto refreshed_validation = refreshed_runtime.validate();
    if (!refreshed_validation.ok()) {
        std::fprintf(stderr,
                     "refreshed runtime validation failed: %s\n",
                     refreshed_validation.error().message().c_str());
        return 24;
    }

    auto refreshed_model =
        refreshed_runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    if (!refreshed_model.has_value() ||
        !has_bridge_ref(refreshed_model->bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding-refresh") ||
        !has_bridge_ref(refreshed_model->bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding-refresh")) {
        std::fprintf(stderr,
                     "reused pipeline did not refresh model route-derived bridges\n");
        return 25;
    }

    auto refreshed_workflow =
        refreshed_runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    if (!refreshed_workflow.has_value() ||
        refreshed_model->archived_versions.empty() ||
        refreshed_workflow->archived_versions.empty() ||
        !same_pipeline_object_runtime_state(refreshed_analysis.value().runtime.pipeline.model,
                                            *refreshed_model) ||
        !same_pipeline_object_runtime_state(refreshed_analysis.value().runtime.pipeline.workflow,
                                            *refreshed_workflow) ||
        !has_bridge_ref(refreshed_workflow->bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding-refresh") ||
        !has_bridge_ref(refreshed_workflow->bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding-refresh")) {
        std::fprintf(stderr,
                     "reused pipeline did not refresh workflow route-derived bridges/history\n");
        return 26;
    }

    const auto refreshed_history_subjects =
        refreshed_runtime.find_bridge_subjects("history://probe/content-understanding-refresh");
    const auto refreshed_delivery_subjects =
        refreshed_runtime.find_bridge_subjects("delivery://probe/content-understanding-refresh");

    if (!has_subject_kind(refreshed_history_subjects, RuntimeWorkspaceObjectKind::Model) ||
        !has_subject_kind(refreshed_history_subjects, RuntimeWorkspaceObjectKind::Workflow) ||
        !has_subject_kind(refreshed_delivery_subjects, RuntimeWorkspaceObjectKind::Model) ||
        !has_subject_kind(refreshed_delivery_subjects, RuntimeWorkspaceObjectKind::Workflow)) {
        std::fprintf(stderr,
                     "reused pipeline did not refresh model/workflow route-derived bridge subjects\n");
        return 27;
    }

    auto refreshed_bootstrap =
        refreshed_system.decode_execution(bootstrap_analysis.value().runtime.execution_id);
    if (!refreshed_bootstrap.ok()) {
        std::fprintf(stderr,
                     "refreshed bootstrap decode_execution failed: %s\n",
                     refreshed_bootstrap.error().message().c_str());
        return 28;
    }
    if (refreshed_bootstrap.value().runtime.pipeline.model_version_id !=
            bootstrap_analysis.value().runtime.pipeline.model_version_id ||
        refreshed_bootstrap.value().runtime.pipeline.workflow_version_id !=
            bootstrap_analysis.value().runtime.pipeline.workflow_version_id ||
        refreshed_bootstrap.value().runtime.workflow_last_execution_id !=
            refreshed_analysis.value().runtime.execution_id ||
        refreshed_bootstrap.value().runtime.is_workflow_last_execution ||
        !same_pipeline_object_runtime_state(refreshed_bootstrap.value().runtime.pipeline.model,
                                            *refreshed_model) ||
        !same_pipeline_object_runtime_state(refreshed_bootstrap.value().runtime.pipeline.workflow,
                                            *refreshed_workflow) ||
        !same_pipeline_runtime_governance(refreshed_bootstrap.value().runtime.pipeline.model_revision,
                                          bootstrap_analysis.value().runtime.pipeline.model_revision) ||
        !same_pipeline_runtime_governance(
            refreshed_bootstrap.value().runtime.pipeline.workflow_revision,
            bootstrap_analysis.value().runtime.pipeline.workflow_revision) ||
        !same_route(refreshed_bootstrap.value().runtime.pipeline.model_revision.route,
                    bootstrap_analysis.value().runtime.pipeline.model_revision.route) ||
        !same_route(refreshed_bootstrap.value().runtime.pipeline.workflow_revision.route,
                    bootstrap_analysis.value().runtime.pipeline.workflow_revision.route) ||
        !same_route(refreshed_bootstrap.value().runtime.pipeline.model.route,
                    refreshed_analysis.value().runtime.pipeline.model.route) ||
        !same_route(refreshed_bootstrap.value().runtime.pipeline.workflow.route,
                    refreshed_analysis.value().runtime.pipeline.workflow.route) ||
        same_route(refreshed_bootstrap.value().runtime.pipeline.model.route,
                   refreshed_bootstrap.value().runtime.pipeline.model_revision.route) ||
        same_route(refreshed_bootstrap.value().runtime.pipeline.workflow.route,
                   refreshed_bootstrap.value().runtime.pipeline.workflow_revision.route)) {
        std::fprintf(stderr,
                     "historical decode did not preserve execution-specific pipeline revisions\n");
        return 29;
    }

    ContentRuntimeSystem manual_runtime;
    const auto manual_project_id = ProjectId::generate();
    manual_runtime.set_project_identity(manual_project_id, "Content Understanding Manual Probe");
    ContentUnderstandingSystem manual_system(manual_runtime);

    const auto manual_pipeline_route =
        make_probe_route(manual_project_id, "content-understanding-manual-pipeline");
    auto manual_pipeline =
        manual_system.ensure_pipeline(manual_pipeline_route, make_route_bridges(manual_pipeline_route));
    if (!manual_pipeline.ok()) {
        std::fprintf(stderr,
                     "manual ensure_pipeline failed: %s\n",
                     manual_pipeline.error().message().c_str());
        return 28;
    }

    auto manual_image_tensor = ContentUnderstandingSystem::encode_image_tensor(*outdoor);
    if (!manual_image_tensor.ok()) {
        std::fprintf(stderr, "manual encode_image_tensor failed\n");
        return 29;
    }

    ContentAnalysisOptions manual_options_payload;
    manual_options_payload.label = "probe.manual";
    auto manual_options_tensor =
        ContentUnderstandingSystem::encode_options_tensor(manual_options_payload);
    if (!manual_options_tensor.ok()) {
        std::fprintf(stderr, "manual encode_options_tensor failed\n");
        return 30;
    }

    const auto manual_image_route =
        make_probe_route(manual_project_id, "content-understanding-manual-image");
    const auto manual_options_route =
        make_probe_route(manual_project_id, "content-understanding-manual-options");
    const auto manual_execution_route =
        make_probe_route(manual_project_id, "content-understanding-manual-execution");

    RuntimeTensorStageInfo manual_image_stage;
    manual_image_stage.name = "image_rgba";
    manual_image_stage.role = TensorArtifactRole::Input;
    manual_image_stage.workflow_id = manual_pipeline.value().workflow_id;
    manual_image_stage.route = manual_image_route;
    manual_image_stage.bridges = make_route_bridges(manual_image_route);
    manual_image_stage.actor = "hola.ai.probe";
    manual_image_stage.summary = "Stage manual content-understanding image input";

    auto manual_image_tensor_id =
        manual_runtime.stage_tensor(manual_image_stage, manual_image_tensor.value());
    if (!manual_image_tensor_id.ok()) {
        std::fprintf(stderr,
                     "manual stage image tensor failed: %s\n",
                     manual_image_tensor_id.error().message().c_str());
        return 31;
    }

    RuntimeTensorStageInfo manual_options_stage = manual_image_stage;
    manual_options_stage.name = "analysis_config";
    manual_options_stage.route = manual_options_route;
    manual_options_stage.bridges = make_route_bridges(manual_options_route);
    manual_options_stage.summary = "Stage manual content-understanding options input";

    auto manual_options_tensor_id =
        manual_runtime.stage_tensor(manual_options_stage, manual_options_tensor.value());
    if (!manual_options_tensor_id.ok()) {
        std::fprintf(stderr,
                     "manual stage options tensor failed: %s\n",
                     manual_options_tensor_id.error().message().c_str());
        return 32;
    }

    RuntimeWorkflowRunRequest manual_request;
    manual_request.workflow_id = manual_pipeline.value().workflow_id;
    manual_request.label = "probe.manual.execution";
    manual_request.inputs = {
        RuntimeInputBinding{"image_rgba", manual_image_tensor_id.value(), false},
        RuntimeInputBinding{"analysis_config", manual_options_tensor_id.value(), false},
    };
    manual_request.route = manual_execution_route;
    manual_request.bridges = make_route_bridges(manual_execution_route);
    manual_request.actor = "hola.ai.probe";
    manual_request.summary = "Run manual content-understanding execution";
    manual_request.metadata.insert_or_assign("probe.case", "manual");
    manual_request.metadata.insert_or_assign("probe.surface", "decode_execution");

    auto manual_execution_id = manual_runtime.run_workflow(manual_request);
    if (!manual_execution_id.ok()) {
        std::fprintf(stderr,
                     "manual run_workflow failed: %s\n",
                     manual_execution_id.error().message().c_str());
        return 33;
    }

    auto manual_decoded = manual_system.decode_execution(manual_execution_id.value());
    if (!manual_decoded.ok()) {
        std::fprintf(stderr,
                     "manual decode_execution failed: %s\n",
                     manual_decoded.error().message().c_str());
        return 34;
    }

    const auto manual_execution = manual_runtime.find_execution(manual_execution_id.value());
    const auto manual_production = manual_runtime.describe_execution(manual_execution_id.value());
    const auto manual_workspace_diagnostics = manual_runtime.diagnostics();
    const auto manual_model =
        manual_runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    const auto manual_workflow =
        manual_runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    const auto manual_model_revision =
        manual_runtime.find_model_revision(manual_decoded.value().runtime.pipeline.model_id,
                                           manual_decoded.value().runtime.pipeline.model_version_id);
    const auto manual_workflow_revision =
        manual_runtime.find_workflow_revision(manual_decoded.value().runtime.pipeline.workflow_id,
                                              manual_decoded.value().runtime.pipeline.workflow_version_id);
    const auto manual_image_runtime_tensor =
        manual_runtime.workspace().find_tensor(manual_decoded.value().runtime.image_tensor_id);
    const auto manual_options_runtime_tensor =
        manual_runtime.workspace().find_tensor(manual_decoded.value().runtime.options_tensor_id);
    if (!same_route(manual_decoded.value().runtime.route, manual_execution_route) ||
        !manual_execution.has_value() ||
        !manual_production.ok() ||
        !same_execution_runtime_surface(manual_decoded.value().runtime) ||
        !same_execution_runtime_ref(manual_decoded.value().runtime.execution,
                                    *manual_execution) ||
        !same_execution_runtime_ref(manual_decoded.value().runtime.execution,
                                    manual_production.value().execution) ||
        manual_decoded.value().runtime.workspace_id != manual_runtime.workspace_id() ||
        manual_decoded.value().runtime.project_id != manual_runtime.project_id() ||
        manual_decoded.value().runtime.project_name != manual_runtime.project_name() ||
        !same_governance_rules(manual_decoded.value().runtime.governance,
                               manual_runtime.governance()) ||
        !same_workspace_diagnostics(manual_decoded.value().runtime.workspace_diagnostics,
                                    manual_workspace_diagnostics) ||
        !manual_model.has_value() ||
        !same_pipeline_object_runtime_state(manual_decoded.value().runtime.pipeline.model,
                                            *manual_model) ||
        !manual_workflow.has_value() ||
        !same_pipeline_object_runtime_state(manual_decoded.value().runtime.pipeline.workflow,
                                            *manual_workflow) ||
        !manual_model_revision.has_value() ||
        !same_pipeline_revision_runtime_state(manual_decoded.value().runtime.pipeline.model_revision,
                                              *manual_model_revision) ||
        !manual_workflow_revision.has_value() ||
        !same_pipeline_revision_runtime_state(
            manual_decoded.value().runtime.pipeline.workflow_revision,
            *manual_workflow_revision) ||
        manual_decoded.value().runtime.execution_version_id.is_nil() ||
        manual_decoded.value().runtime.execution_version.version_id !=
            manual_decoded.value().runtime.execution_version_id ||
        !same_version_boundary(manual_decoded.value().runtime.execution_version,
                               manual_execution->version) ||
        !same_version_boundaries(manual_decoded.value().runtime.execution_archived_versions,
                                 manual_execution->archived_versions) ||
        !manual_decoded.value().runtime.publish_outputs ||
        manual_decoded.value().runtime.publish_outputs != manual_execution->publish_outputs ||
        manual_decoded.value().runtime.workflow_last_execution_id !=
            manual_decoded.value().runtime.execution_id ||
        !manual_decoded.value().runtime.is_workflow_last_execution ||
        manual_decoded.value().runtime.input_bindings.size() != 2 ||
        !same_tensor_ids(manual_decoded.value().runtime.input_tensor_ids,
                         manual_execution->input_tensor_ids) ||
        !same_tensor_runtime_refs(manual_decoded.value().runtime.inputs,
                                  manual_production.value().inputs) ||
        !same_tensor_ids(manual_decoded.value().runtime.output_tensor_ids,
                         manual_execution->output_tensor_ids) ||
        !same_tensor_runtime_refs(manual_decoded.value().runtime.outputs,
                                  manual_production.value().outputs) ||
        !same_route(manual_decoded.value().runtime.pipeline.model.route, manual_pipeline_route) ||
        !same_route(manual_decoded.value().runtime.pipeline.model_revision.route, manual_pipeline_route) ||
        !same_route(manual_decoded.value().runtime.pipeline.workflow.route, manual_pipeline_route) ||
        !same_route(manual_decoded.value().runtime.pipeline.workflow_revision.route,
                    manual_pipeline_route) ||
        same_route(manual_decoded.value().runtime.image_input.route, manual_execution_route) ||
        !same_route(manual_decoded.value().runtime.image_input.route, manual_image_route) ||
        !manual_image_runtime_tensor.has_value() ||
        !same_tensor_runtime_ref_state(manual_decoded.value().runtime.image_input,
                                       *manual_image_runtime_tensor) ||
        !same_route(manual_decoded.value().runtime.options_input.route, manual_options_route) ||
        !manual_options_runtime_tensor.has_value() ||
        !same_tensor_runtime_ref_state(manual_decoded.value().runtime.options_input,
                                       *manual_options_runtime_tensor) ||
        manual_decoded.value().runtime.pipeline.model_version_id.is_nil() ||
        manual_decoded.value().runtime.pipeline.workflow_version_id.is_nil() ||
        !has_bridge_ref(manual_decoded.value().runtime.pipeline.model.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding-manual-pipeline") ||
        !has_bridge_ref(manual_decoded.value().runtime.pipeline.model_revision.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding-manual-pipeline") ||
        !has_bridge_ref(manual_decoded.value().runtime.pipeline.workflow.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding-manual-pipeline") ||
        !has_bridge_ref(manual_decoded.value().runtime.pipeline.workflow_revision.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding-manual-pipeline") ||
        !has_bridge_ref(manual_decoded.value().runtime.image_input.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding-manual-image") ||
        !has_bridge_ref(manual_decoded.value().runtime.options_input.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding-manual-options") ||
        !has_bridge_ref(manual_decoded.value().runtime.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding-manual-execution") ||
        manual_decoded.value().runtime.workflow_name !=
            ContentUnderstandingSystem::default_workflow_name() ||
        manual_decoded.value().runtime.label != manual_request.label ||
        manual_decoded.value().runtime.label != manual_execution->label ||
        manual_decoded.value().runtime.actor != manual_request.actor ||
        manual_decoded.value().runtime.actor != manual_execution->actor ||
        manual_decoded.value().runtime.summary != manual_request.summary ||
        manual_decoded.value().runtime.summary != manual_execution->summary ||
        manual_decoded.value().runtime.execution_state != RuntimeExecutionState::Completed ||
        manual_decoded.value().runtime.execution_status_code != StatusCode::Ok ||
        !manual_decoded.value().runtime.error_message.empty() ||
        manual_decoded.value().runtime.diagnostics.timestamp_us <= 0 ||
        manual_decoded.value().runtime.diagnostics.timestamp_us <
            manual_decoded.value().runtime.finished_at_us ||
        manual_decoded.value().runtime.diagnostics.memory_budget_bytes <= 0 ||
        manual_decoded.value().runtime.diagnostics.registered_models < 1 ||
        manual_decoded.value().runtime.diagnostics.live_models < 1 ||
        manual_decoded.value().runtime.diagnostics.cold_model_artifacts < 0 ||
        manual_decoded.value().runtime.diagnostics.live_models +
                manual_decoded.value().runtime.diagnostics.cold_model_artifacts !=
            manual_decoded.value().runtime.diagnostics.registered_models ||
        manual_decoded.value().runtime.diagnostics.tracked_tensors < 2 ||
        manual_decoded.value().runtime.diagnostics.checks.size() < 3 ||
        manual_decoded.value().runtime.lifecycle.created_at_us !=
            manual_decoded.value().runtime.created_at_us ||
        manual_decoded.value().runtime.lifecycle.updated_at_us !=
            manual_decoded.value().runtime.finished_at_us ||
        manual_decoded.value().runtime.created_at_us <= 0 ||
        manual_decoded.value().runtime.started_at_us <
            manual_decoded.value().runtime.created_at_us ||
        manual_decoded.value().runtime.finished_at_us <
            manual_decoded.value().runtime.started_at_us ||
        manual_decoded.value().runtime.audit_ids.size() < 2 ||
        manual_decoded.value().runtime.inference_time_ms < 0.0 ||
        !manual_decoded.value().runtime.recovery_id.is_nil() ||
        !has_input_binding(manual_decoded.value().runtime.input_bindings,
                           "image_rgba",
                           manual_decoded.value().runtime.image_tensor_id,
                           false) ||
        !has_input_binding(manual_decoded.value().runtime.input_bindings,
                           "analysis_config",
                           manual_decoded.value().runtime.options_tensor_id,
                           false) ||
        !has_metadata_value(manual_decoded.value().runtime.metadata, "probe.case", "manual") ||
        !has_metadata_value(manual_decoded.value().runtime.metadata,
                            "probe.surface",
                            "decode_execution")) {
        std::fprintf(stderr,
                     "decode_execution did not preserve pipeline/tensor-specific lifecycle context\n");
        return 35;
    }

    const fs::path archive_root =
        fs::temp_directory_path() / "hola_content_understanding_probe_archive";
    std::error_code ec;
    fs::remove_all(archive_root, ec);
    fs::create_directories(archive_root, ec);
    TempDirGuard archive_guard{archive_root};
    const auto archive_paths = make_archive_paths(archive_root, "content_understanding_probe");

    ContentAnalysisOptions archived_background_options = options;
    archived_background_options.label = "probe.archive.background";
    archived_background_options.actor = "probe.archive.restore";
    archived_background_options.summary =
        "Queue background content analysis before archive save";
    archived_background_options.metadata.insert_or_assign("probe.case", "archive_restore");
    archived_background_options.metadata.insert_or_assign("probe.surface",
                                                         "archive_restore_background");

    auto archived_background_task_id =
        system.enqueue_background_analysis(*outdoor, archived_background_options);
    if (!archived_background_task_id.ok()) {
        std::fprintf(stderr,
                     "enqueue_background_analysis before archive save failed: %s\n",
                     archived_background_task_id.error().message().c_str());
        return 400;
    }

    auto archived_background_task =
        system.describe_background_task(archived_background_task_id.value());
    if (!archived_background_task.ok() ||
        archived_background_task.value().state != RuntimeBackgroundTaskState::Queued ||
        archived_background_task.value().execution_id.is_nil() ||
        archived_background_task.value().actor != archived_background_options.actor ||
        archived_background_task.value().summary != archived_background_options.summary ||
        !has_metadata_value(archived_background_task.value().metadata,
                            "probe.surface",
                            "archive_restore_background")) {
        std::fprintf(stderr,
                     "queued archive background task did not materialize expected state\n");
        return 401;
    }
    const auto archived_background_execution_id =
        archived_background_task.value().execution_id;
    const auto archived_background_pending =
        runtime.workspace().find_pending_execution(archived_background_execution_id);
    if (!archived_background_pending.has_value() ||
        archived_background_task.value().pending_requests.size() != 1 ||
        !same_pending_execution_runtime_ref(
            archived_background_task.value().pending_requests.front(),
            archived_background_execution_id,
            *archived_background_pending) ||
        runtime.find_execution(archived_background_execution_id).has_value()) {
        std::fprintf(stderr,
                     "queued archive background task did not preserve pending execution state\n");
        return 402;
    }

    auto save_archive = system.save_archive(archive_paths);
    if (!save_archive.ok()) {
        std::fprintf(stderr,
                     "save_archive failed: %s\n",
                     save_archive.error().message().c_str());
        return 36;
    }

    ContentRuntimeSystem restored_runtime;
    ContentUnderstandingSystem restored_system(restored_runtime);
    auto load_archive = restored_system.load_archive(archive_paths);
    if (!load_archive.ok()) {
        std::fprintf(stderr,
                     "load_archive failed: %s\n",
                     load_archive.error().message().c_str());
        return 37;
    }

    auto restored_validation = restored_runtime.validate();
    if (!restored_validation.ok()) {
        std::fprintf(stderr,
                     "restored runtime validation failed: %s\n",
                     restored_validation.error().message().c_str());
        return 38;
    }

    ContentRuntimeSystem resumed_runtime;
    ContentUnderstandingSystem resumed_system(resumed_runtime);
    auto resumed_load_archive = resumed_system.load_archive(archive_paths);
    if (!resumed_load_archive.ok()) {
        std::fprintf(stderr,
                     "resume runtime load_archive failed: %s\n",
                     resumed_load_archive.error().message().c_str());
        return 403;
    }

    auto resumed_validation = resumed_runtime.validate();
    if (!resumed_validation.ok()) {
        std::fprintf(stderr,
                     "resume runtime validation failed: %s\n",
                     resumed_validation.error().message().c_str());
        return 404;
    }

    const auto blocked_archive_task_snapshot =
        resumed_runtime.find_background_task(archived_background_task_id.value());
    const auto blocked_archive_pending =
        resumed_runtime.workspace().find_pending_execution(archived_background_execution_id);
    const auto blocked_archive_diagnostics = resumed_runtime.diagnostics();
    auto blocked_archive_task =
        resumed_system.describe_background_task(archived_background_task_id.value());
    if (!blocked_archive_task.ok() ||
        !blocked_archive_task_snapshot.has_value() ||
        !blocked_archive_pending.has_value() ||
        !same_background_task_runtime_ref(blocked_archive_task.value(),
                                          *blocked_archive_task_snapshot) ||
        blocked_archive_task.value().state != RuntimeBackgroundTaskState::Queued ||
        blocked_archive_task.value().execution_id != archived_background_execution_id ||
        blocked_archive_task.value().pending_requests.size() != 1 ||
        !same_pending_execution_runtime_ref(
            blocked_archive_task.value().pending_requests.front(),
            archived_background_execution_id,
            *blocked_archive_pending) ||
        blocked_archive_task.value().last_error.empty() ||
        blocked_archive_diagnostics.background_pending != 1 ||
        resumed_runtime.find_execution(archived_background_execution_id).has_value()) {
        std::fprintf(stderr,
                     "archive restore did not surface blocked background task state in ai facade\n");
        return 405;
    }

    auto blocked_archive_pending_surface =
        resumed_system.describe_pending_execution(archived_background_execution_id);
    if (!blocked_archive_pending_surface.ok() ||
        !same_pending_execution_runtime_ref(blocked_archive_pending_surface.value(),
                                            archived_background_execution_id,
                                            *blocked_archive_pending)) {
        std::fprintf(stderr,
                     "archive restore did not surface blocked pending execution in ai facade\n");
        return 406;
    }

    auto blocked_archive_pending_record =
        resumed_system.decode_pending_execution(archived_background_execution_id);
    if (!blocked_archive_pending_record.ok() ||
        blocked_archive_pending_record.value().workspace_id != resumed_runtime.workspace_id() ||
        blocked_archive_pending_record.value().project_id != resumed_runtime.project_id() ||
        !same_governance_rules(blocked_archive_pending_record.value().governance,
                               resumed_runtime.governance()) ||
        !same_workspace_diagnostics(blocked_archive_pending_record.value().workspace_diagnostics,
                                    resumed_runtime.diagnostics()) ||
        !same_pending_execution_runtime_ref(blocked_archive_pending_record.value().pending,
                                            archived_background_execution_id,
                                            *blocked_archive_pending) ||
        blocked_archive_pending_record.value().batch.has_value() ||
        blocked_archive_pending_record.value().batch_status_code != StatusCode::Ok ||
        !blocked_archive_pending_record.value().batch_error_message.empty() ||
        blocked_archive_pending_record.value().background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            blocked_archive_pending_record.value().background_tasks.front(),
            *blocked_archive_task_snapshot) ||
        !has_background_task_audit_action(blocked_archive_pending_record.value().audits,
                                          archived_background_task_id.value(),
                                          "resume_waiting_live_model")) {
        std::fprintf(stderr,
                     "decode_pending_execution did not expose archive-blocked ai task state\n");
        return 407;
    }

    auto blocked_archive_task_record =
        resumed_system.decode_background_task(archived_background_task_id.value());
    const auto blocked_archive_task_audits =
        collect_background_task_audits(resumed_runtime.audit_log(),
                                       archived_background_task_id.value());
    if (!blocked_archive_task_record.ok() ||
        !same_background_task_runtime_ref(blocked_archive_task_record.value().task,
                                          *blocked_archive_task_snapshot) ||
        !same_workspace_audits(blocked_archive_task_record.value().audits,
                               blocked_archive_task_audits) ||
        !has_background_task_audit_action(blocked_archive_task_record.value().audits,
                                          archived_background_task_id.value(),
                                          "queued") ||
        !has_background_task_audit_action(blocked_archive_task_record.value().audits,
                                          archived_background_task_id.value(),
                                          "resume_waiting_live_model") ||
        blocked_archive_task_record.value().task.pending_requests.size() != 1 ||
        !same_pending_execution_runtime_ref(
            blocked_archive_task_record.value().task.pending_requests.front(),
            archived_background_execution_id,
            *blocked_archive_pending) ||
        blocked_archive_task_record.value().analysis.has_value() ||
        blocked_archive_task_record.value().batch.has_value() ||
        blocked_archive_task_record.value().analysis_status_code != StatusCode::NotFound ||
        blocked_archive_task_record.value().analysis_error_message !=
            "Background workflow execution is queued and not materialized yet" ||
        blocked_archive_task_record.value().batch_status_code != StatusCode::Ok ||
        !blocked_archive_task_record.value().batch_error_message.empty()) {
        std::fprintf(stderr,
                     "decode_background_task did not expose archive-blocked ai task state\n");
        return 408;
    }

    const auto blocked_archive_model =
        resumed_runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    const auto blocked_archive_workflow =
        resumed_runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    if (!blocked_archive_model.has_value() ||
        resumed_runtime.runtime().has_live_model(blocked_archive_model->id)) {
        std::fprintf(stderr,
                     "archive restore did not preserve cold heuristic model state\n");
        return 409;
    }

    auto resume_archived_pipeline =
        resumed_system.resume_from_archive(options.route,
                                           options.bridges,
                                           {},
                                           "probe.archive.restore",
                                           "Resume archived background content analysis");
    if (!resume_archived_pipeline.ok()) {
        std::fprintf(stderr,
                     "archive facade resume_from_archive failed: %s\n",
                     resume_archived_pipeline.error().message().c_str());
        return 410;
    }

    const auto resumed_archive_model =
        resumed_runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    const auto resumed_archive_workflow =
        resumed_runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    if (!blocked_archive_workflow.has_value() ||
        !resumed_archive_model.has_value() ||
        !resumed_archive_workflow.has_value() ||
        resume_archived_pipeline.value().model_id != resumed_archive_model->id ||
        resume_archived_pipeline.value().workflow_id != resumed_archive_workflow->id ||
        resumed_archive_model->id != blocked_archive_model->id ||
        resumed_archive_workflow->id != blocked_archive_workflow->id ||
        resumed_archive_model->version.version_id != blocked_archive_model->version.version_id ||
        resumed_archive_workflow->version.version_id != blocked_archive_workflow->version.version_id ||
        !resumed_runtime.runtime().has_live_model(resumed_archive_model->id)) {
        std::fprintf(stderr,
                     "archive facade resume_from_archive did not warm the archived pipeline without version churn\n");
        return 411;
    }

    const auto resumed_archive_task_snapshot =
        resumed_runtime.find_background_task(archived_background_task_id.value());
    auto resumed_archive_task =
        resumed_system.describe_background_task(archived_background_task_id.value());
    if (!resumed_archive_task.ok() ||
        !resumed_archive_task_snapshot.has_value() ||
        !same_background_task_runtime_ref(resumed_archive_task.value(),
                                          *resumed_archive_task_snapshot) ||
        resumed_archive_task.value().state != RuntimeBackgroundTaskState::Queued ||
        !resumed_archive_task.value().last_error.empty() ||
        resumed_archive_task.value().pending_requests.size() != 1 ||
        !has_background_task_audit_action(resumed_runtime.audit_log(),
                                          archived_background_task_id.value(),
                                          "resumed")) {
        std::fprintf(stderr,
                     "archive facade resume did not clear blocked background task state\n");
        return 413;
    }

    auto process_archived_background = resumed_system.process_background_queue();
    if (!process_archived_background.ok()) {
        std::fprintf(stderr,
                     "archive facade process_background_queue failed: %s\n",
                     process_archived_background.error().message().c_str());
        return 414;
    }

    const auto completed_archive_task_snapshot =
        resumed_runtime.find_background_task(archived_background_task_id.value());
    auto completed_archive_task =
        resumed_system.describe_background_task(archived_background_task_id.value());
    if (!completed_archive_task.ok() ||
        !completed_archive_task_snapshot.has_value() ||
        !same_background_task_runtime_ref(completed_archive_task.value(),
                                          *completed_archive_task_snapshot) ||
        completed_archive_task.value().state != RuntimeBackgroundTaskState::Completed ||
        completed_archive_task.value().execution_id != archived_background_execution_id ||
        !completed_archive_task.value().pending_requests.empty() ||
        completed_archive_task.value().started_at_us <= 0 ||
        completed_archive_task.value().finished_at_us <
            completed_archive_task.value().started_at_us ||
        !completed_archive_task.value().last_error.empty()) {
        std::fprintf(stderr,
                     "archive facade resumed background task did not complete successfully\n");
        return 415;
    }

    auto completed_archive_pending_surface =
        resumed_system.describe_pending_execution(archived_background_execution_id);
    if (completed_archive_pending_surface.ok() ||
        completed_archive_pending_surface.error().code() != StatusCode::NotFound) {
        std::fprintf(stderr,
                     "archive facade did not clear pending execution after completion\n");
        return 416;
    }

    auto completed_archive_task_record =
        resumed_system.decode_background_task(archived_background_task_id.value());
    const auto completed_archive_task_audits =
        collect_background_task_audits(resumed_runtime.audit_log(),
                                       archived_background_task_id.value());
    if (!completed_archive_task_record.ok() ||
        !same_background_task_runtime_ref(completed_archive_task_record.value().task,
                                          *completed_archive_task_snapshot) ||
        !same_workspace_audits(completed_archive_task_record.value().audits,
                               completed_archive_task_audits) ||
        !has_background_task_audit_action(completed_archive_task_record.value().audits,
                                          archived_background_task_id.value(),
                                          "queued") ||
        !has_background_task_audit_action(completed_archive_task_record.value().audits,
                                          archived_background_task_id.value(),
                                          "resume_waiting_live_model") ||
        !has_background_task_audit_action(completed_archive_task_record.value().audits,
                                          archived_background_task_id.value(),
                                          "resumed") ||
        !has_background_task_audit_action(completed_archive_task_record.value().audits,
                                          archived_background_task_id.value(),
                                          "started") ||
        !has_background_task_audit_action(completed_archive_task_record.value().audits,
                                          archived_background_task_id.value(),
                                          "completed") ||
        completed_archive_task_record.value().analysis_status_code != StatusCode::Ok ||
        !completed_archive_task_record.value().analysis_error_message.empty() ||
        !completed_archive_task_record.value().analysis.has_value() ||
        completed_archive_task_record.value().batch.has_value() ||
        completed_archive_task_record.value().analysis->runtime.execution_id !=
            archived_background_execution_id ||
        !same_execution_runtime_surface(
            completed_archive_task_record.value().analysis->runtime) ||
        completed_archive_task_record.value().analysis->runtime.label !=
            archived_background_options.label ||
        completed_archive_task_record.value().analysis->runtime.actor !=
            archived_background_options.actor ||
        completed_archive_task_record.value().analysis->runtime.summary !=
            archived_background_options.summary ||
        completed_archive_task_record.value().analysis->runtime.background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            completed_archive_task_record.value().analysis->runtime.background_tasks.front(),
            *completed_archive_task_snapshot)) {
        std::fprintf(stderr,
                     "archive facade decode_background_task did not resolve resumed work\n");
        return 417;
    }

    const auto resumed_live_audits = resumed_runtime.audit_log();
    auto resumed_archive_record =
        resumed_system.decode_execution(archived_background_execution_id);
    if (!resumed_archive_record.ok() ||
        resumed_archive_record.value().runtime.execution_id !=
            archived_background_execution_id ||
        !same_execution_runtime_surface(resumed_archive_record.value().runtime) ||
        resumed_archive_record.value().runtime.label != archived_background_options.label ||
        resumed_archive_record.value().runtime.actor != archived_background_options.actor ||
        resumed_archive_record.value().runtime.summary != archived_background_options.summary ||
        resumed_archive_record.value().runtime.execution_state !=
            RuntimeExecutionState::Completed ||
        resumed_archive_record.value().runtime.batch.has_value() ||
        resumed_archive_record.value().runtime.recovery.has_value() ||
        resumed_archive_record.value().runtime.background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            resumed_archive_record.value().runtime.background_tasks.front(),
            *completed_archive_task_snapshot) ||
        !has_runtime_audit_refs(resumed_archive_record.value().runtime.audit_ids,
                                resumed_archive_record.value().runtime.audits,
                                resumed_live_audits) ||
        !has_metadata_value(resumed_archive_record.value().runtime.metadata,
                            "probe.surface",
                            "archive_restore_background")) {
        std::fprintf(stderr,
                     "archive facade decode_execution did not resolve resumed work\n");
        return 418;
    }

    auto restored_decoded = restored_system.decode_execution(outdoor_record.runtime.execution_id);
    if (!restored_decoded.ok()) {
        std::fprintf(stderr,
                     "restored decode_execution failed: %s\n",
                     restored_decoded.error().message().c_str());
        return 39;
    }
    const auto restored_image_tensor =
        restored_runtime.workspace().find_tensor(restored_decoded.value().runtime.image_tensor_id);
    const auto restored_options_tensor =
        restored_runtime.workspace().find_tensor(restored_decoded.value().runtime.options_tensor_id);
    const auto restored_workspace_diagnostics = restored_runtime.diagnostics();

    if (!same_route(restored_decoded.value().runtime.route, options.route) ||
        restored_decoded.value().runtime.workspace_id != restored_runtime.workspace_id() ||
        restored_decoded.value().runtime.project_id != restored_runtime.project_id() ||
        restored_decoded.value().runtime.project_name != restored_runtime.project_name() ||
        !same_governance_rules(restored_decoded.value().runtime.governance,
                               restored_runtime.governance()) ||
        !same_workspace_diagnostics(restored_decoded.value().runtime.workspace_diagnostics,
                                    restored_workspace_diagnostics) ||
        !same_execution_runtime_surface(restored_decoded.value().runtime) ||
        !same_execution_runtime_ref(restored_decoded.value().runtime.execution,
                                    outdoor_record.runtime.execution) ||
        restored_decoded.value().runtime.execution_version_id !=
            outdoor_record.runtime.execution_version_id ||
        !same_version_boundary(restored_decoded.value().runtime.execution_version,
                               outdoor_record.runtime.execution_version) ||
        !same_version_boundaries(restored_decoded.value().runtime.execution_archived_versions,
                                 outdoor_record.runtime.execution_archived_versions) ||
        restored_decoded.value().runtime.publish_outputs !=
            outdoor_record.runtime.publish_outputs ||
        !same_tensor_ids(restored_decoded.value().runtime.input_tensor_ids,
                         outdoor_record.runtime.input_tensor_ids) ||
        !same_tensor_runtime_refs(restored_decoded.value().runtime.inputs,
                                  outdoor_record.runtime.inputs) ||
        !same_tensor_ids(restored_decoded.value().runtime.output_tensor_ids,
                         outdoor_record.runtime.output_tensor_ids) ||
        !same_tensor_runtime_refs(restored_decoded.value().runtime.outputs,
                                  outdoor_record.runtime.outputs) ||
        restored_decoded.value().runtime.workflow_last_execution_id !=
            portrait_record.runtime.execution_id ||
        restored_decoded.value().runtime.is_workflow_last_execution ||
        !same_input_bindings(restored_decoded.value().runtime.input_bindings,
                             outdoor_record.runtime.input_bindings) ||
        !same_route(restored_decoded.value().runtime.pipeline.model.route, options.route) ||
        !same_route(restored_decoded.value().runtime.pipeline.model_revision.route, options.route) ||
        !same_route(restored_decoded.value().runtime.pipeline.workflow.route, options.route) ||
        !same_route(restored_decoded.value().runtime.pipeline.workflow_revision.route, options.route) ||
        !same_route(restored_decoded.value().runtime.image_input.route, options.route) ||
        !same_route(restored_decoded.value().runtime.options_input.route, options.route) ||
        !restored_image_tensor.has_value() ||
        !same_tensor_runtime_version_state(restored_decoded.value().runtime.image_input,
                                           outdoor_record.runtime.image_input) ||
        !same_tensor_runtime_ref_state(restored_decoded.value().runtime.image_input,
                                       *restored_image_tensor) ||
        !restored_options_tensor.has_value() ||
        !same_tensor_runtime_version_state(restored_decoded.value().runtime.options_input,
                                           outdoor_record.runtime.options_input) ||
        !same_tensor_runtime_ref_state(restored_decoded.value().runtime.options_input,
                                       *restored_options_tensor) ||
        restored_decoded.value().runtime.pipeline.model_version_id !=
            outdoor_record.runtime.pipeline.model_version_id ||
        restored_decoded.value().runtime.pipeline.workflow_version_id !=
            outdoor_record.runtime.pipeline.workflow_version_id ||
        !same_pipeline_runtime_governance(restored_decoded.value().runtime.pipeline.model,
                                          outdoor_record.runtime.pipeline.model) ||
        !same_pipeline_runtime_governance(restored_decoded.value().runtime.pipeline.model_revision,
                                          outdoor_record.runtime.pipeline.model_revision) ||
        !same_pipeline_runtime_governance(restored_decoded.value().runtime.pipeline.workflow,
                                          outdoor_record.runtime.pipeline.workflow) ||
        !same_pipeline_runtime_governance(
            restored_decoded.value().runtime.pipeline.workflow_revision,
            outdoor_record.runtime.pipeline.workflow_revision) ||
        !has_bridge_ref(restored_decoded.value().runtime.pipeline.model.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(restored_decoded.value().runtime.pipeline.model_revision.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(restored_decoded.value().runtime.pipeline.workflow.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !has_bridge_ref(restored_decoded.value().runtime.pipeline.workflow_revision.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !has_bridge_ref(restored_decoded.value().runtime.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(restored_decoded.value().runtime.image_input.bridges,
                        RuntimeBridgeKind::HistoryRecord,
                        "core.history",
                        "history://probe/content-understanding") ||
        !has_bridge_ref(restored_decoded.value().runtime.options_input.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !has_named_output_runtime_ref(restored_runtime.workspace(),
                                      restored_decoded.value().runtime.output_runtime_refs,
                                      restored_decoded.value().runtime.output_tensors,
                                      "metrics",
                                      options.route,
                                      RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "history://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(restored_decoded.value().runtime.output_runtime_refs,
                                               outdoor_record.runtime.output_runtime_refs,
                                               "metrics") ||
        !has_named_output_runtime_ref(restored_runtime.workspace(),
                                      restored_decoded.value().runtime.output_runtime_refs,
                                      restored_decoded.value().runtime.output_tensors,
                                      "text_regions",
                                      options.route,
                                      RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "delivery://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(restored_decoded.value().runtime.output_runtime_refs,
                                               outdoor_record.runtime.output_runtime_refs,
                                               "text_regions") ||
        !has_bridge_ref(restored_decoded.value().runtime.bridges,
                        RuntimeBridgeKind::DeliveryPackage,
                        "core.delivery.package",
                        "delivery://probe/content-understanding") ||
        !same_execution_request_state(restored_decoded.value().runtime, outdoor_record.runtime) ||
        restored_decoded.value().runtime.execution_state !=
            outdoor_record.runtime.execution_state ||
        restored_decoded.value().runtime.execution_status_code !=
            outdoor_record.runtime.execution_status_code ||
        restored_decoded.value().runtime.error_message !=
            outdoor_record.runtime.error_message ||
        !same_lifecycle(restored_decoded.value().runtime.lifecycle,
                        outdoor_record.runtime.lifecycle) ||
        !same_diagnostics_snapshot(restored_decoded.value().runtime.diagnostics,
                                   outdoor_record.runtime.diagnostics) ||
        restored_decoded.value().runtime.batch.has_value() !=
            outdoor_record.runtime.batch.has_value() ||
        restored_decoded.value().runtime.recovery.has_value() !=
            outdoor_record.runtime.recovery.has_value() ||
        !same_background_task_runtime_refs(restored_decoded.value().runtime.background_tasks,
                                           outdoor_record.runtime.background_tasks) ||
        restored_decoded.value().runtime.recovery_id != outdoor_record.runtime.recovery_id ||
        restored_decoded.value().runtime.audit_ids != outdoor_record.runtime.audit_ids ||
        !same_workspace_audits(restored_decoded.value().runtime.audits,
                               outdoor_record.runtime.audits) ||
        restored_decoded.value().runtime.metadata != outdoor_record.runtime.metadata ||
        restored_decoded.value().runtime.created_at_us != outdoor_record.runtime.created_at_us ||
        restored_decoded.value().runtime.started_at_us != outdoor_record.runtime.started_at_us ||
        restored_decoded.value().runtime.finished_at_us != outdoor_record.runtime.finished_at_us ||
        restored_decoded.value().runtime.inference_time_ms !=
            outdoor_record.runtime.inference_time_ms) {
        std::fprintf(stderr,
                     "archive round-trip did not preserve decoded pipeline/tensor lifecycle context\n");
        return 40;
    }
    const auto restored_model =
        restored_runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    const auto restored_workflow =
        restored_runtime.find_workflow(ContentUnderstandingSystem::default_workflow_name());
    if (restored_decoded.value().runtime.output_head_runtime_refs.size() !=
            restored_decoded.value().runtime.output_heads.size() ||
        !restored_model.has_value() ||
        !same_pipeline_object_runtime_state(restored_decoded.value().runtime.pipeline.model,
                                            *restored_model) ||
        !restored_workflow.has_value() ||
        !same_pipeline_object_runtime_state(restored_decoded.value().runtime.pipeline.workflow,
                                            *restored_workflow) ||
        !same_named_tensor_ids(restored_decoded.value().runtime.output_heads,
                               restored_decoded.value().runtime.output_tensors) ||
        !same_named_tensor_ids(restored_decoded.value().runtime.pipeline.workflow.output_heads,
                               portrait_record.runtime.output_heads) ||
        same_named_tensor_ids(restored_decoded.value().runtime.pipeline.workflow.output_heads,
                              restored_decoded.value().runtime.output_heads) ||
        restored_decoded.value().runtime.pipeline.workflow.last_execution_id !=
            portrait_record.runtime.execution_id ||
        !has_matching_named_output_runtime_ref(restored_decoded.value().runtime.output_head_runtime_refs,
                                               outdoor_record.runtime.output_head_runtime_refs,
                                               "metrics") ||
        !has_matching_named_output_runtime_ref(restored_decoded.value().runtime.output_head_runtime_refs,
                                               outdoor_record.runtime.output_head_runtime_refs,
                                               "text_regions")) {
        std::fprintf(stderr,
                     "archive round-trip lost frozen stale-execution output heads\n");
        return 41;
    }

    auto restored_current = restored_system.decode_execution(portrait_record.runtime.execution_id);
    if (!restored_current.ok()) {
        std::fprintf(stderr,
                     "restored current decode_execution failed: %s\n",
                     restored_current.error().message().c_str());
        return 42;
    }
    if (restored_current.value().runtime.output_head_runtime_refs.size() !=
            restored_current.value().runtime.output_heads.size() ||
        !restored_model.has_value() ||
        !same_pipeline_object_runtime_state(restored_current.value().runtime.pipeline.model,
                                            *restored_model) ||
        !restored_workflow.has_value() ||
        !same_pipeline_object_runtime_state(restored_current.value().runtime.pipeline.workflow,
                                            *restored_workflow) ||
        !same_execution_request_state(restored_current.value().runtime, portrait_record.runtime) ||
        !same_tensor_ids(restored_current.value().runtime.input_tensor_ids,
                         portrait_record.runtime.input_tensor_ids) ||
        !same_tensor_runtime_refs(restored_current.value().runtime.inputs,
                                  portrait_record.runtime.inputs) ||
        !same_tensor_ids(restored_current.value().runtime.output_tensor_ids,
                         portrait_record.runtime.output_tensor_ids) ||
        !same_tensor_runtime_refs(restored_current.value().runtime.outputs,
                                  portrait_record.runtime.outputs) ||
        restored_current.value().runtime.workflow_last_execution_id !=
            restored_current.value().runtime.execution_id ||
        !restored_current.value().runtime.is_workflow_last_execution ||
        !same_named_tensor_ids(restored_current.value().runtime.output_heads,
                               restored_current.value().runtime.output_tensors) ||
        !same_named_tensor_ids(restored_current.value().runtime.pipeline.workflow.output_heads,
                               portrait_record.runtime.output_heads) ||
        restored_current.value().runtime.pipeline.workflow.last_execution_id !=
            restored_current.value().runtime.execution_id ||
        !has_named_output_runtime_ref(restored_runtime.workspace(),
                                      restored_current.value().runtime.output_head_runtime_refs,
                                      restored_current.value().runtime.output_heads,
                                      "metrics",
                                      options.route,
                                      RuntimeBridgeKind::HistoryRecord,
                                      "core.history",
                                      "history://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(restored_current.value().runtime.output_head_runtime_refs,
                                               portrait_record.runtime.output_head_runtime_refs,
                                               "metrics") ||
        !has_named_output_runtime_ref(restored_runtime.workspace(),
                                      restored_current.value().runtime.output_head_runtime_refs,
                                      restored_current.value().runtime.output_heads,
                                      "text_regions",
                                      options.route,
                                      RuntimeBridgeKind::DeliveryPackage,
                                      "core.delivery.package",
                                      "delivery://probe/content-understanding") ||
        !has_matching_named_output_runtime_ref(restored_current.value().runtime.output_head_runtime_refs,
                                               portrait_record.runtime.output_head_runtime_refs,
                                               "text_regions")) {
        std::fprintf(stderr,
                     "archive round-trip did not preserve current workflow output heads\n");
        return 43;
    }

    const auto restored_history_subjects =
        restored_runtime.find_bridge_subjects("history://probe/content-understanding");
    const auto restored_delivery_subjects =
        restored_runtime.find_bridge_subjects("delivery://probe/content-understanding");
    if (!has_subject_kind(restored_history_subjects, RuntimeWorkspaceObjectKind::Execution) ||
        !has_subject_kind(restored_delivery_subjects, RuntimeWorkspaceObjectKind::Tensor)) {
        std::fprintf(stderr,
                     "archive round-trip did not rebuild lifecycle bridge subject indexes\n");
        return 44;
    }

    auto background_pipeline = restored_system.ensure_pipeline(options.route);
    if (!background_pipeline.ok()) {
        std::fprintf(stderr,
                     "background ensure_pipeline failed: %s\n",
                     background_pipeline.error().message().c_str());
        return 45;
    }
    const auto warmed_restored_model =
        restored_runtime.find_model(ContentUnderstandingSystem::default_runtime_name());
    const auto warmed_background_diagnostics = restored_runtime.diagnostics();
    if (!restored_model.has_value() ||
        !restored_workflow.has_value() ||
        !warmed_restored_model.has_value() ||
        background_pipeline.value().model_id != warmed_restored_model->id ||
        background_pipeline.value().workflow_id != restored_workflow->id ||
        warmed_restored_model->version.version_id == restored_model->version.version_id ||
        warmed_restored_model->archived_versions.empty() ||
        !same_version_boundary(warmed_restored_model->archived_versions.back(),
                               restored_model->version) ||
        warmed_restored_model->artifact.runtime_name !=
            ContentUnderstandingSystem::default_runtime_name() ||
        !restored_runtime.runtime().has_live_model(warmed_restored_model->id) ||
        warmed_background_diagnostics.runtime_snapshot.live_models < 1 ||
        warmed_background_diagnostics.runtime_snapshot.cold_model_artifacts != 0 ||
        warmed_background_diagnostics.runtime_snapshot.live_models +
                warmed_background_diagnostics.runtime_snapshot.cold_model_artifacts !=
            warmed_background_diagnostics.runtime_snapshot.registered_models) {
        std::fprintf(stderr,
                     "background ensure_pipeline did not reattach the archived heuristic live model\n");
        return 46;
    }

    ContentAnalysisOptions background_options = options;
    background_options.label = "probe.background";
    background_options.actor = "probe.background";
    background_options.summary = "Queue background content analysis";
    background_options.metadata.insert_or_assign("probe.case", "background");
    background_options.metadata.insert_or_assign("probe.surface", "background_queue");

    auto background_task_id =
        restored_system.enqueue_background_analysis(*outdoor, background_options);
    if (!background_task_id.ok()) {
        std::fprintf(stderr,
                     "enqueue_background_analysis failed: %s\n",
                     background_task_id.error().message().c_str());
        return 49;
    }

    auto queued_background_task = restored_system.describe_background_task(background_task_id.value());
    if (!queued_background_task.ok() ||
        queued_background_task.value().id != background_task_id.value() ||
        queued_background_task.value().subject.kind != RuntimeWorkspaceObjectKind::Workflow ||
        queued_background_task.value().subject.id != background_pipeline.value().workflow_id.raw() ||
        queued_background_task.value().state != RuntimeBackgroundTaskState::Queued ||
        queued_background_task.value().execution_id.is_nil() ||
        !queued_background_task.value().batch_id.is_nil() ||
        !queued_background_task.value().runtime_batch_id.is_nil() ||
        queued_background_task.value().name != "ml.runtime.submit_workflow" ||
        queued_background_task.value().actor != "probe.background" ||
        queued_background_task.value().summary != "Queue background content analysis" ||
        !has_metadata_value(queued_background_task.value().metadata, "probe.case", "background") ||
        !has_metadata_value(queued_background_task.value().metadata,
                            "probe.surface",
                            "background_queue")) {
        std::fprintf(stderr,
                     "background task handle did not expose queued task state\n");
        return 50;
    }
    const auto queued_background_pending =
        restored_runtime.workspace().find_pending_execution(queued_background_task.value().execution_id);
    if (!queued_background_pending.has_value() ||
        queued_background_task.value().pending_requests.size() != 1 ||
        !same_pending_execution_runtime_ref(queued_background_task.value().pending_requests.front(),
                                            queued_background_task.value().execution_id,
                                            *queued_background_pending)) {
        std::fprintf(stderr,
                     "background task handle did not expose queued request context\n");
        return 51;
    }
    auto queued_background_pending_surface =
        restored_system.describe_pending_execution(queued_background_task.value().execution_id);
    if (!queued_background_pending_surface.ok() ||
        !same_pending_execution_runtime_ref(queued_background_pending_surface.value(),
                                            queued_background_task.value().execution_id,
                                            *queued_background_pending)) {
        std::fprintf(stderr,
                     "describe_pending_execution did not expose queued workflow context\n");
        return 100;
    }

    const auto queued_background_task_snapshot =
        restored_runtime.find_background_task(background_task_id.value());
    const auto queued_background_task_audits =
        collect_background_task_audits(restored_runtime.audit_log(), background_task_id.value());
    auto queued_background_pending_record =
        restored_system.decode_pending_execution(queued_background_task.value().execution_id);
    if (!queued_background_task_snapshot.has_value() ||
        !queued_background_pending_record.ok() ||
        queued_background_pending_record.value().workspace_id != restored_runtime.workspace_id() ||
        queued_background_pending_record.value().project_id != restored_runtime.project_id() ||
        !same_governance_rules(queued_background_pending_record.value().governance,
                               restored_runtime.governance()) ||
        !same_workspace_diagnostics(queued_background_pending_record.value().workspace_diagnostics,
                                    restored_runtime.diagnostics()) ||
        !same_pending_execution_runtime_ref(queued_background_pending_record.value().pending,
                                            queued_background_task.value().execution_id,
                                            *queued_background_pending) ||
        queued_background_pending_record.value().batch.has_value() ||
        queued_background_pending_record.value().batch_status_code != StatusCode::Ok ||
        !queued_background_pending_record.value().batch_error_message.empty() ||
        queued_background_pending_record.value().background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            queued_background_pending_record.value().background_tasks.front(),
            *queued_background_task_snapshot) ||
        !same_workspace_audits(queued_background_pending_record.value().audits,
                               queued_background_task_audits) ||
        !has_background_task_audit_action(queued_background_pending_record.value().audits,
                                          background_task_id.value(),
                                          "queued")) {
        std::fprintf(stderr,
                     "decode_pending_execution did not expose queued workflow context\n");
        return 104;
    }

    const auto queued_pending_surfaces = restored_runtime.pending_executions();
    auto queued_pending_surface_records = restored_runtime.describe_pending_executions();
    if (queued_pending_surfaces.size() != 1 ||
        !same_pending_execution_runtime_ref(queued_pending_surfaces.front(),
                                            queued_background_task.value().execution_id,
                                            *queued_background_pending) ||
        !queued_pending_surface_records.ok() ||
        queued_pending_surface_records.value().size() != 1 ||
        queued_pending_surface_records.value().front().workspace_id !=
            restored_runtime.workspace_id() ||
        queued_pending_surface_records.value().front().project_id !=
            restored_runtime.project_id() ||
        !same_governance_rules(queued_pending_surface_records.value().front().governance,
                               restored_runtime.governance()) ||
        !same_workspace_diagnostics(queued_pending_surface_records.value().front().workspace_diagnostics,
                                    restored_runtime.diagnostics()) ||
        !same_pending_execution_runtime_ref(
            queued_pending_surface_records.value().front().pending,
            queued_background_task.value().execution_id,
            *queued_background_pending) ||
        queued_pending_surface_records.value().front().batch.has_value() ||
        queued_pending_surface_records.value().front().linked_batch_status_code != StatusCode::Ok ||
        !queued_pending_surface_records.value().front().linked_batch_error_message.empty() ||
        queued_pending_surface_records.value().front().background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            queued_pending_surface_records.value().front().background_tasks.front(),
            *queued_background_task_snapshot) ||
        !same_workspace_audits(queued_pending_surface_records.value().front().audits,
                               queued_background_task_audits)) {
        std::fprintf(stderr,
                     "describe_pending_executions did not expose queued workflow context\n");
        return 107;
    }

    auto queued_background_task_record =
        restored_system.decode_background_task(background_task_id.value());
    if (!queued_background_task_snapshot.has_value() ||
        !queued_background_task_record.ok() ||
        queued_background_task_record.value().workspace_id != restored_runtime.workspace_id() ||
        queued_background_task_record.value().project_id != restored_runtime.project_id() ||
        !same_governance_rules(queued_background_task_record.value().governance,
                               restored_runtime.governance()) ||
        !same_workspace_diagnostics(queued_background_task_record.value().workspace_diagnostics,
                                    restored_runtime.diagnostics()) ||
        !same_background_task_runtime_ref(queued_background_task_record.value().task,
                                          *queued_background_task_snapshot) ||
        !same_workspace_audits(queued_background_task_record.value().audits,
                               queued_background_task_audits) ||
        !has_background_task_audit_action(queued_background_task_record.value().audits,
                                          background_task_id.value(),
                                          "queued") ||
        queued_background_task_record.value().task.pending_requests.size() != 1 ||
        !same_pending_execution_runtime_ref(
            queued_background_task_record.value().task.pending_requests.front(),
            queued_background_task.value().execution_id,
            *queued_background_pending) ||
        queued_background_task_record.value().analysis.has_value() ||
        queued_background_task_record.value().batch.has_value() ||
        queued_background_task_record.value().analysis_status_code != StatusCode::NotFound ||
        queued_background_task_record.value().analysis_error_message !=
            "Background workflow execution is queued and not materialized yet" ||
        queued_background_task_record.value().batch_status_code != StatusCode::Ok ||
        !queued_background_task_record.value().batch_error_message.empty()) {
        std::fprintf(stderr,
                     "decode_background_task did not expose queued workflow task state\n");
        return 96;
    }

    const auto background_execution_id = queued_background_task.value().execution_id;
    if (restored_runtime.find_execution(background_execution_id).has_value()) {
        std::fprintf(stderr, "background execution was recorded before queue processing\n");
        return 53;
    }

    auto process_background = restored_system.process_background_queue();
    if (!process_background.ok()) {
        std::fprintf(stderr,
                     "process_background_queue failed: %s\n",
                     process_background.error().message().c_str());
        return 54;
    }

    auto completed_background_task =
        restored_system.describe_background_task(background_task_id.value());
    if (!completed_background_task.ok() ||
        completed_background_task.value().state != RuntimeBackgroundTaskState::Completed ||
        completed_background_task.value().execution_id != background_execution_id ||
        !completed_background_task.value().pending_requests.empty() ||
        completed_background_task.value().started_at_us <= 0 ||
        completed_background_task.value().finished_at_us <
            completed_background_task.value().started_at_us ||
        !completed_background_task.value().last_error.empty()) {
        std::fprintf(stderr,
                     "background task handle did not close with a completed state\n");
        return 55;
    }
    auto completed_background_pending_surface =
        restored_system.describe_pending_execution(background_execution_id);
    if (completed_background_pending_surface.ok() ||
        completed_background_pending_surface.error().code() != StatusCode::NotFound) {
        std::fprintf(stderr,
                     "describe_pending_execution did not clear after workflow materialization\n");
        return 101;
    }
    auto completed_background_pending_record =
        restored_system.decode_pending_execution(background_execution_id);
    if (completed_background_pending_record.ok() ||
        completed_background_pending_record.error().code() != StatusCode::NotFound) {
        std::fprintf(stderr,
                     "decode_pending_execution did not clear after workflow materialization\n");
        return 105;
    }
    if (!restored_runtime.pending_executions().empty()) {
        std::fprintf(stderr,
                     "pending_executions did not clear after workflow materialization\n");
        return 108;
    }
    auto completed_pending_surface_records = restored_runtime.describe_pending_executions();
    if (!completed_pending_surface_records.ok() ||
        !completed_pending_surface_records.value().empty()) {
        std::fprintf(stderr,
                     "describe_pending_executions did not clear after workflow materialization\n");
        return 109;
    }

    const auto completed_background_task_record =
        restored_runtime.find_background_task(background_task_id.value());
    if (!completed_background_task_record.has_value() ||
        !same_background_task_runtime_ref(completed_background_task.value(),
                                          *completed_background_task_record)) {
        std::fprintf(stderr,
                     "background task runtime ref diverged from workspace record\n");
        return 56;
    }

    auto completed_background_task_surface =
        restored_system.decode_background_task(background_task_id.value());
    const auto completed_background_task_audits =
        collect_background_task_audits(restored_runtime.audit_log(), background_task_id.value());
    if (!completed_background_task_surface.ok() ||
        !same_background_task_runtime_ref(completed_background_task_surface.value().task,
                                          *completed_background_task_record) ||
        !same_workspace_audits(completed_background_task_surface.value().audits,
                               completed_background_task_audits) ||
        !has_background_task_audit_action(completed_background_task_surface.value().audits,
                                          background_task_id.value(),
                                          "queued") ||
        !has_background_task_audit_action(completed_background_task_surface.value().audits,
                                          background_task_id.value(),
                                          "started") ||
        !has_background_task_audit_action(completed_background_task_surface.value().audits,
                                          background_task_id.value(),
                                          "completed") ||
        completed_background_task_surface.value().analysis_status_code != StatusCode::Ok ||
        !completed_background_task_surface.value().analysis_error_message.empty() ||
        !completed_background_task_surface.value().analysis.has_value() ||
        completed_background_task_surface.value().batch.has_value() ||
        completed_background_task_surface.value().analysis->runtime.execution_id !=
            background_execution_id ||
        !same_execution_runtime_surface(completed_background_task_surface.value().analysis->runtime) ||
        completed_background_task_surface.value().analysis->runtime.label != background_options.label ||
        completed_background_task_surface.value().analysis->runtime.actor != background_options.actor ||
        completed_background_task_surface.value().analysis->runtime.summary != background_options.summary ||
        completed_background_task_surface.value().analysis->runtime.background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            completed_background_task_surface.value().analysis->runtime.background_tasks.front(),
            *completed_background_task_record)) {
        std::fprintf(stderr,
                     "decode_background_task did not expose completed workflow task state\n");
        return 97;
    }

    const auto restored_live_audits = restored_runtime.audit_log();
    auto background_record = restored_system.decode_execution(background_execution_id);
    if (!background_record.ok() ||
        background_record.value().runtime.execution_id != background_execution_id ||
        !same_execution_runtime_surface(background_record.value().runtime) ||
        background_record.value().runtime.label != background_options.label ||
        background_record.value().runtime.actor != background_options.actor ||
        background_record.value().runtime.summary != background_options.summary ||
        background_record.value().runtime.execution_state != RuntimeExecutionState::Completed ||
        background_record.value().runtime.batch.has_value() ||
        background_record.value().runtime.recovery.has_value() ||
        background_record.value().runtime.background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(background_record.value().runtime.background_tasks.front(),
                                          *completed_background_task_record) ||
        !has_runtime_audit_refs(background_record.value().runtime.audit_ids,
                                background_record.value().runtime.audits,
                                restored_live_audits) ||
        !has_metadata_value(background_record.value().runtime.metadata,
                            "probe.surface",
                            "background_queue")) {
        std::fprintf(stderr,
                     "background task handle did not resolve to a recorded execution\n");
        return 57;
    }

    ContentAnalysisOptions batch_item_options = options;
    batch_item_options.label = "probe.batch.item0";
    batch_item_options.summary = "Batch content analysis item";
    batch_item_options.metadata.insert_or_assign("probe.case", "batch");

    ContentAnalysisBatchRequest batch_request;
    batch_request.name = "probe.batch";
    batch_request.route = options.route;
    batch_request.actor = "probe.batch";
    batch_request.summary = "Submit batch content analysis";
    batch_request.metadata = options.metadata;
    batch_request.metadata.insert_or_assign("probe.case", "batch");
    batch_request.metadata.insert_or_assign("probe.surface", "submit_batch");
    batch_request.items.push_back(ContentAnalysisBatchItem{outdoor, batch_item_options});

    auto batch_id = restored_system.submit_batch(batch_request);
    if (!batch_id.ok()) {
        std::fprintf(stderr,
                     "content batch submit failed: %s\n",
                     batch_id.error().message().c_str());
        return 58;
    }

    auto wait_batch = restored_system.wait_batch(batch_id.value());
    if (!wait_batch.ok()) {
        std::fprintf(stderr,
                     "content batch wait failed: %s\n",
                     wait_batch.error().message().c_str());
        return 59;
    }

    const auto batch = restored_runtime.find_batch(batch_id.value());
    if (!batch.has_value() ||
        batch->state != RuntimeBatchState::Completed ||
        batch->items.size() != 1 ||
        batch->completed_requests != 1 ||
        batch->failed_requests != 0 ||
        batch->items.front().execution_id.is_nil()) {
        std::fprintf(stderr, "batch submission did not materialize a completed batch record\n");
        return 60;
    }

    auto batch_runtime = restored_system.describe_batch(batch_id.value());
    if (!batch_runtime.ok() ||
        !same_batch_runtime_ref(batch_runtime.value(), *batch) ||
        !has_metadata_value(batch_runtime.value().metadata, "probe.surface", "submit_batch")) {
        std::fprintf(stderr, "describe_batch did not expose the submitted batch runtime state\n");
        return 61;
    }

    const auto batch_record_id = batch->id;
    const auto batch_live_audits = restored_runtime.audit_log();
    auto batch_record = restored_system.decode_batch(batch_id.value());
    if (!batch_record.ok() ||
        batch_record.value().workspace_id != restored_runtime.workspace_id() ||
        batch_record.value().project_id != restored_runtime.project_id() ||
        !same_governance_rules(batch_record.value().governance, restored_runtime.governance()) ||
        !same_workspace_diagnostics(batch_record.value().workspace_diagnostics,
                                    restored_runtime.diagnostics()) ||
        !same_batch_runtime_ref(batch_record.value().batch, *batch) ||
        !batch_record.value().background_tasks.empty() ||
        batch_record.value().items.size() != 1 ||
        !same_batch_item(batch_record.value().items.front(), batch->items.front()) ||
        batch_record.value().items.front().analysis_status_code != StatusCode::Ok ||
        !batch_record.value().items.front().analysis_error_message.empty() ||
        !batch_record.value().items.front().analysis.has_value() ||
        batch_record.value().items.front().analysis->runtime.execution_id !=
            batch->items.front().execution_id ||
        !same_execution_runtime_surface(batch_record.value().items.front().analysis->runtime) ||
        batch_record.value().items.front().analysis->runtime.label != batch_item_options.label ||
        batch_record.value().items.front().analysis->runtime.actor != batch_request.actor ||
        batch_record.value().items.front().analysis->runtime.summary != batch_item_options.summary ||
        !batch_record.value().items.front().analysis->runtime.batch.has_value() ||
        !same_batch_runtime_ref(*batch_record.value().items.front().analysis->runtime.batch, *batch) ||
        batch_record.value().items.front().analysis->runtime.recovery.has_value() ||
        !batch_record.value().items.front().analysis->runtime.background_tasks.empty() ||
        !has_metadata_value(batch_record.value().items.front().analysis->runtime.batch->metadata,
                            "probe.surface",
                            "submit_batch") ||
        !has_runtime_audit_refs(batch_record.value().items.front().analysis->runtime.audit_ids,
                                batch_record.value().items.front().analysis->runtime.audits,
                                batch_live_audits) ||
        !std::any_of(batch_record.value().items.front().analysis->runtime.audits.begin(),
                     batch_record.value().items.front().analysis->runtime.audits.end(),
                     [batch_record_id](const RuntimeWorkspaceAuditRecord& audit) {
                         return audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
                                audit.subject.id == batch_record_id.raw();
                     }) ||
        !std::any_of(batch_record.value().audits.begin(),
                     batch_record.value().audits.end(),
                     [batch_record_id](const RuntimeWorkspaceAuditRecord& audit) {
                         return audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
                                audit.subject.id == batch_record_id.raw();
                     })) {
        std::fprintf(stderr, "decode_batch did not expose batch runtime context\n");
        return 62;
    }

    ContentAnalysisOptions handoff_item_options = options;
    handoff_item_options.label = "probe.batch.handoff.item0";
    handoff_item_options.summary = "Batch handoff content analysis item";
    handoff_item_options.metadata.insert_or_assign("probe.case", "batch_handoff");

    ContentAnalysisBatchRequest handoff_request;
    handoff_request.name = "probe.batch.handoff";
    handoff_request.route = options.route;
    handoff_request.actor = "probe.handoff";
    handoff_request.summary = "Submit batch handoff content analysis";
    handoff_request.metadata = options.metadata;
    handoff_request.metadata.insert_or_assign("probe.case", "batch_handoff");
    handoff_request.metadata.insert_or_assign("probe.surface", "batch_handoff");
    handoff_request.items.push_back(ContentAnalysisBatchItem{portrait, handoff_item_options});

    auto batch_handoff = restored_system.create_batch_handoff(handoff_request);
    if (!batch_handoff.ok()) {
        std::fprintf(stderr,
                     "create_batch_handoff failed: %s\n",
                     batch_handoff.error().message().c_str());
        return 62;
    }

    auto handoff_batch_id = restored_system.submit_batch_handoff(batch_handoff.value());
    if (!handoff_batch_id.ok()) {
        std::fprintf(stderr,
                     "submit_batch_handoff failed: %s\n",
                     handoff_batch_id.error().message().c_str());
        return 63;
    }

    auto wait_handoff_batch = restored_system.wait_batch(handoff_batch_id.value());
    if (!wait_handoff_batch.ok()) {
        std::fprintf(stderr,
                     "wait_batch_handoff failed: %s\n",
                     wait_handoff_batch.error().message().c_str());
        return 64;
    }

    const auto handoff_batch = restored_runtime.find_batch(handoff_batch_id.value());
    if (!handoff_batch.has_value() ||
        handoff_batch->state != RuntimeBatchState::Completed ||
        handoff_batch->items.size() != 1 ||
        handoff_batch->completed_requests != 1 ||
        handoff_batch->failed_requests != 0 ||
        handoff_batch->items.front().execution_id.is_nil()) {
        std::fprintf(stderr, "batch handoff did not materialize a completed batch record\n");
        return 63;
    }

    auto handoff_batch_runtime = restored_system.describe_batch(handoff_batch_id.value());
    if (!handoff_batch_runtime.ok() ||
        !same_batch_runtime_ref(handoff_batch_runtime.value(), *handoff_batch) ||
        !handoff_batch_runtime.value().handoff.has_value() ||
        !same_batch_handoff_runtime_ref(*handoff_batch_runtime.value().handoff,
                                        batch_handoff.value()) ||
        !has_metadata_value(handoff_batch_runtime.value().metadata, "probe.surface", "batch_handoff")) {
        std::fprintf(stderr, "describe_batch did not expose the handoff batch runtime state\n");
        return 64;
    }

    const auto handoff_batch_record_id = handoff_batch->id;
    const auto handoff_live_audits = restored_runtime.audit_log();
    auto handoff_record = restored_system.decode_batch(handoff_batch_id.value());
    if (!handoff_record.ok() ||
        handoff_record.value().workspace_id != restored_runtime.workspace_id() ||
        handoff_record.value().project_id != restored_runtime.project_id() ||
        !same_governance_rules(handoff_record.value().governance, restored_runtime.governance()) ||
        !same_workspace_diagnostics(handoff_record.value().workspace_diagnostics,
                                    restored_runtime.diagnostics()) ||
        !same_batch_runtime_ref(handoff_record.value().batch, *handoff_batch) ||
        !handoff_record.value().background_tasks.empty() ||
        handoff_record.value().items.size() != 1 ||
        !same_batch_item(handoff_record.value().items.front(), handoff_batch->items.front()) ||
        handoff_record.value().items.front().analysis_status_code != StatusCode::Ok ||
        !handoff_record.value().items.front().analysis_error_message.empty() ||
        !handoff_record.value().items.front().analysis.has_value() ||
        handoff_record.value().items.front().analysis->runtime.execution_id !=
            handoff_batch->items.front().execution_id ||
        !same_execution_runtime_surface(handoff_record.value().items.front().analysis->runtime) ||
        handoff_record.value().items.front().analysis->runtime.label != handoff_item_options.label ||
        handoff_record.value().items.front().analysis->runtime.actor != handoff_request.actor ||
        handoff_record.value().items.front().analysis->runtime.summary != handoff_item_options.summary ||
        !handoff_record.value().items.front().analysis->runtime.batch.has_value() ||
        !same_batch_runtime_ref(*handoff_record.value().items.front().analysis->runtime.batch,
                                *handoff_batch) ||
        !handoff_record.value().batch.handoff.has_value() ||
        !same_batch_handoff_runtime_ref(*handoff_record.value().batch.handoff,
                                        batch_handoff.value()) ||
        !handoff_record.value().items.front().analysis->runtime.batch->handoff.has_value() ||
        !same_batch_handoff_runtime_ref(
            *handoff_record.value().items.front().analysis->runtime.batch->handoff,
            batch_handoff.value()) ||
        !same_batch_handoff_runtime_ref(
            handoff_record.value().batch.handoff,
            handoff_record.value().items.front().analysis->runtime.batch->handoff) ||
        handoff_record.value().items.front().analysis->runtime.recovery.has_value() ||
        !handoff_record.value().items.front().analysis->runtime.background_tasks.empty() ||
        !has_metadata_value(handoff_record.value().items.front().analysis->runtime.batch->metadata,
                            "probe.surface",
                            "batch_handoff") ||
        !has_metadata_value(handoff_record.value().items.front().analysis->runtime.batch->metadata,
                            "handoff.source_workspace_id",
                            batch_handoff.value().source_workspace_id.to_string()) ||
        !has_metadata_value(handoff_record.value().items.front().analysis->runtime.batch->metadata,
                            "handoff.source_project_id",
                            batch_handoff.value().source_project_id.to_string()) ||
        !has_metadata_value(handoff_record.value().items.front().analysis->runtime.batch->metadata,
                            "handoff.schema_version",
                            batch_handoff.value().schema_version.to_string()) ||
        !has_metadata_value(handoff_record.value().items.front().analysis->runtime.batch->metadata,
                            "handoff.created_at_us",
                            std::to_string(batch_handoff.value().created_at_us)) ||
        !has_metadata_value(handoff_record.value().items.front().analysis->runtime.batch->metadata,
                            "handoff.payload_checksum",
                            batch_handoff.value().payload_checksum) ||
        !has_runtime_audit_refs(handoff_record.value().items.front().analysis->runtime.audit_ids,
                                handoff_record.value().items.front().analysis->runtime.audits,
                                handoff_live_audits) ||
        !std::any_of(handoff_record.value().items.front().analysis->runtime.audits.begin(),
                     handoff_record.value().items.front().analysis->runtime.audits.end(),
                     [&](const RuntimeWorkspaceAuditRecord& audit) {
                         return audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
                                audit.subject.id == handoff_batch_record_id.raw() &&
                                audit.action == "handoff_received" &&
                                has_metadata_value(audit.attributes,
                                                   "source_workspace_id",
                                                   batch_handoff.value().source_workspace_id.to_string()) &&
                                has_metadata_value(audit.attributes,
                                                   "source_project_id",
                                                   batch_handoff.value().source_project_id.to_string()) &&
                                has_metadata_value(audit.attributes,
                                                   "target_workspace_id",
                                                   restored_runtime.workspace_id().to_string()) &&
                                has_metadata_value(audit.attributes,
                                                   "schema_version",
                                                   batch_handoff.value().schema_version.to_string()) &&
                                has_metadata_value(audit.attributes,
                                                   "payload_checksum",
                                                   batch_handoff.value().payload_checksum);
                     }) ||
        !std::any_of(handoff_record.value().audits.begin(),
                     handoff_record.value().audits.end(),
                     [handoff_batch_record_id](const RuntimeWorkspaceAuditRecord& audit) {
                         return audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
                                audit.subject.id == handoff_batch_record_id.raw();
                     })) {
        std::fprintf(stderr, "decode_batch did not surface handoff governance metadata\n");
        return 65;
    }

    ContentAnalysisOptions background_batch_item_options = options;
    background_batch_item_options.label = "probe.batch.background.item0";
    background_batch_item_options.summary = "Background batch content analysis item";
    background_batch_item_options.metadata.insert_or_assign("probe.case", "background_batch");

    ContentAnalysisBatchRequest background_batch_request;
    background_batch_request.name = "probe.batch.background";
    background_batch_request.route = options.route;
    background_batch_request.actor = "probe.batch.background";
    background_batch_request.summary = "Queue background batch content analysis";
    background_batch_request.metadata = options.metadata;
    background_batch_request.metadata.insert_or_assign("probe.case", "background_batch");
    background_batch_request.metadata.insert_or_assign("probe.surface", "background_batch");
    background_batch_request.items.push_back(
        ContentAnalysisBatchItem{portrait, background_batch_item_options});

    auto background_batch_task_id =
        restored_system.enqueue_background_batch(background_batch_request);
    if (!background_batch_task_id.ok()) {
        std::fprintf(stderr,
                     "enqueue_background_batch failed: %s\n",
                     background_batch_task_id.error().message().c_str());
        return 66;
    }

    auto queued_background_batch_task =
        restored_system.describe_background_task(background_batch_task_id.value());
    if (!queued_background_batch_task.ok() ||
        queued_background_batch_task.value().kind != RuntimeBackgroundTaskKind::BatchSubmission ||
        queued_background_batch_task.value().subject.kind != RuntimeWorkspaceObjectKind::Batch ||
        queued_background_batch_task.value().batch_id.is_nil() ||
        !queued_background_batch_task.value().execution_id.is_nil() ||
        queued_background_batch_task.value().state != RuntimeBackgroundTaskState::Queued ||
        !queued_background_batch_task.value().runtime_batch_id.is_nil() ||
        queued_background_batch_task.value().name != "ml.runtime.submit_batch" ||
        queued_background_batch_task.value().actor != background_batch_request.actor ||
        queued_background_batch_task.value().summary != background_batch_request.summary ||
        !has_metadata_value(queued_background_batch_task.value().metadata,
                            "probe.surface",
                            "background_batch")) {
        std::fprintf(stderr,
                     "background batch task handle did not expose queued batch state\n");
        return 67;
    }

    auto queued_background_batch =
        restored_system.describe_batch(queued_background_batch_task.value().batch_id);
    if (!queued_background_batch.ok() ||
        queued_background_batch.value().id != queued_background_batch_task.value().batch_id ||
        !queued_background_batch.value().runtime_batch_id.is_nil() ||
        queued_background_batch.value().submission_state != RuntimeBackgroundTaskState::Queued ||
        queued_background_batch.value().state != RuntimeBatchState::Queued ||
        queued_background_batch.value().items.size() != 1 ||
        !has_metadata_value(queued_background_batch.value().metadata,
                            "probe.surface",
                            "background_batch")) {
        std::fprintf(stderr, "describe_batch did not expose queued background batch state\n");
        return 68;
    }
    const auto queued_background_batch_pending =
        restored_runtime.workspace().find_pending_execution(
            queued_background_batch.value().items.front().execution_id);
    if (!queued_background_batch_pending.has_value() ||
        !queued_background_batch.value().items.front().pending.has_value() ||
        !same_pending_execution_runtime_ref(*queued_background_batch.value().items.front().pending,
                                            queued_background_batch.value().items.front().execution_id,
                                            *queued_background_batch_pending)) {
        std::fprintf(stderr, "describe_batch did not expose queued background batch item context\n");
        return 69;
    }
    auto queued_background_batch_pending_surface =
        restored_system.describe_pending_execution(
            queued_background_batch.value().items.front().execution_id);
    if (!queued_background_batch_pending_surface.ok() ||
        !same_pending_execution_runtime_ref(
            queued_background_batch_pending_surface.value(),
            queued_background_batch.value().items.front().execution_id,
            *queued_background_batch_pending)) {
        std::fprintf(stderr,
                     "describe_pending_execution did not expose queued batch item context\n");
        return 102;
    }

    const auto queued_background_batch_task_snapshot =
        restored_runtime.find_background_task(background_batch_task_id.value());
    const auto queued_background_batch_snapshot =
        restored_runtime.find_batch(queued_background_batch_task.value().batch_id);
    const auto queued_background_batch_task_audits =
        collect_background_task_audits(restored_runtime.audit_log(), background_batch_task_id.value());
    auto queued_background_batch_pending_record =
        restored_system.decode_pending_execution(
            queued_background_batch.value().items.front().execution_id);
    if (!queued_background_batch_task_snapshot.has_value() ||
        !queued_background_batch_snapshot.has_value() ||
        !queued_background_batch_pending_record.ok() ||
        queued_background_batch_pending_record.value().workspace_id !=
            restored_runtime.workspace_id() ||
        queued_background_batch_pending_record.value().project_id != restored_runtime.project_id() ||
        !same_governance_rules(queued_background_batch_pending_record.value().governance,
                               restored_runtime.governance()) ||
        !same_workspace_diagnostics(
            queued_background_batch_pending_record.value().workspace_diagnostics,
            restored_runtime.diagnostics()) ||
        !same_pending_execution_runtime_ref(
            queued_background_batch_pending_record.value().pending,
            queued_background_batch.value().items.front().execution_id,
            *queued_background_batch_pending) ||
        queued_background_batch_pending_record.value().batch_status_code != StatusCode::Ok ||
        !queued_background_batch_pending_record.value().batch_error_message.empty() ||
        !queued_background_batch_pending_record.value().batch.has_value() ||
        !same_batch_runtime_ref(queued_background_batch_pending_record.value().batch->batch,
                                *queued_background_batch_snapshot) ||
        queued_background_batch_pending_record.value().batch->background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            queued_background_batch_pending_record.value().batch->background_tasks.front(),
            *queued_background_batch_task_snapshot) ||
        queued_background_batch_pending_record.value().batch->items.size() != 1 ||
        !queued_background_batch_pending_record.value().batch->items.front().runtime.pending.has_value() ||
        !same_pending_execution_runtime_ref(
            *queued_background_batch_pending_record.value().batch->items.front().runtime.pending,
            queued_background_batch.value().items.front().execution_id,
            *queued_background_batch_pending) ||
        queued_background_batch_pending_record.value().batch->items.front().analysis.has_value() ||
        queued_background_batch_pending_record.value().batch->items.front().analysis_status_code !=
            StatusCode::NotFound ||
        queued_background_batch_pending_record.value().batch->items.front().analysis_error_message !=
            "Batch item execution is queued and not materialized yet" ||
        queued_background_batch_pending_record.value().background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            queued_background_batch_pending_record.value().background_tasks.front(),
            *queued_background_batch_task_snapshot) ||
        queued_background_batch_pending_record.value().audits.empty() ||
        !has_background_task_audit_action(queued_background_batch_pending_record.value().audits,
                                          background_batch_task_id.value(),
                                          "queued") ||
        !std::any_of(queued_background_batch_pending_record.value().audits.begin(),
                     queued_background_batch_pending_record.value().audits.end(),
                     [&](const RuntimeWorkspaceAuditRecord& audit) {
                         return audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
                                audit.subject.id == queued_background_batch_snapshot->id.raw();
                     })) {
        std::fprintf(stderr,
                     "decode_pending_execution did not expose queued batch item context\n");
        return 106;
    }

    auto queued_background_batch_record =
        restored_system.decode_batch(queued_background_batch_task.value().batch_id);
    if (!queued_background_batch_snapshot.has_value() ||
        !queued_background_batch_record.ok() ||
        !same_batch_runtime_ref(queued_background_batch_record.value().batch,
                                *queued_background_batch_snapshot) ||
        queued_background_batch_record.value().background_tasks.size() != 1 ||
        queued_background_batch_record.value().items.size() != 1 ||
        !queued_background_batch_record.value().items.front().runtime.pending.has_value() ||
        !same_pending_execution_runtime_ref(
            *queued_background_batch_record.value().items.front().runtime.pending,
            queued_background_batch.value().items.front().execution_id,
            *queued_background_batch_pending) ||
        queued_background_batch_record.value().items.front().analysis.has_value() ||
        queued_background_batch_record.value().items.front().analysis_status_code !=
            StatusCode::NotFound ||
        queued_background_batch_record.value().items.front().analysis_error_message !=
            "Batch item execution is queued and not materialized yet") {
        std::fprintf(stderr,
                     "decode_batch did not report queued background batch materialization status\n");
        return 97;
    }

    auto queued_background_batch_surface =
        restored_system.decode_background_task(background_batch_task_id.value());
    if (!queued_background_batch_task_snapshot.has_value() ||
        !queued_background_batch_surface.ok() ||
        queued_background_batch_surface.value().workspace_id != restored_runtime.workspace_id() ||
        queued_background_batch_surface.value().project_id != restored_runtime.project_id() ||
        !same_governance_rules(queued_background_batch_surface.value().governance,
                               restored_runtime.governance()) ||
        !same_workspace_diagnostics(queued_background_batch_surface.value().workspace_diagnostics,
                                    restored_runtime.diagnostics()) ||
        !same_background_task_runtime_ref(queued_background_batch_surface.value().task,
                                          *queued_background_batch_task_snapshot) ||
        !same_workspace_audits(queued_background_batch_surface.value().audits,
                               queued_background_batch_task_audits) ||
        !has_background_task_audit_action(queued_background_batch_surface.value().audits,
                                          background_batch_task_id.value(),
                                          "queued") ||
        queued_background_batch_surface.value().task.pending_requests.size() != 1 ||
        !same_pending_execution_runtime_ref(
            queued_background_batch_surface.value().task.pending_requests.front(),
            queued_background_batch.value().items.front().execution_id,
            *queued_background_batch_pending) ||
        queued_background_batch_surface.value().analysis.has_value() ||
        queued_background_batch_surface.value().batch_status_code != StatusCode::Ok ||
        !queued_background_batch_surface.value().batch_error_message.empty() ||
        !queued_background_batch_surface.value().batch.has_value() ||
        !queued_background_batch_surface.value().analysis_error_message.empty() ||
        !same_batch_runtime_ref(queued_background_batch_surface.value().batch->batch,
                                *queued_background_batch_snapshot) ||
        queued_background_batch_surface.value().batch->background_tasks.size() != 1 ||
        queued_background_batch_surface.value().batch->items.size() != 1 ||
        !queued_background_batch_surface.value().batch->items.front().runtime.pending.has_value() ||
        !same_pending_execution_runtime_ref(
            *queued_background_batch_surface.value().batch->items.front().runtime.pending,
            queued_background_batch.value().items.front().execution_id,
            *queued_background_batch_pending) ||
        queued_background_batch_surface.value().batch->items.front().analysis.has_value() ||
        queued_background_batch_surface.value().batch->items.front().analysis_status_code !=
            StatusCode::NotFound ||
        queued_background_batch_surface.value().batch->items.front().analysis_error_message !=
            "Batch item execution is queued and not materialized yet") {
        std::fprintf(stderr,
                     "decode_background_task did not expose queued batch task state\n");
        return 98;
    }

    auto process_background_batch = restored_system.process_background_queue();
    if (!process_background_batch.ok()) {
        std::fprintf(stderr,
                     "process_background_queue for background batch failed: %s\n",
                     process_background_batch.error().message().c_str());
        return 70;
    }

    auto completed_background_batch_task =
        restored_system.describe_background_task(background_batch_task_id.value());
    if (!completed_background_batch_task.ok() ||
        completed_background_batch_task.value().state != RuntimeBackgroundTaskState::Completed ||
        completed_background_batch_task.value().batch_id !=
            queued_background_batch_task.value().batch_id ||
        completed_background_batch_task.value().runtime_batch_id.is_nil() ||
        !completed_background_batch_task.value().execution_id.is_nil() ||
        !completed_background_batch_task.value().pending_requests.empty() ||
        completed_background_batch_task.value().started_at_us <= 0 ||
        completed_background_batch_task.value().finished_at_us <
            completed_background_batch_task.value().started_at_us ||
        !completed_background_batch_task.value().last_error.empty()) {
        std::fprintf(stderr,
                     "background batch task handle did not close with a completed state\n");
        return 71;
    }

    auto wait_background_batch =
        restored_system.wait_batch(queued_background_batch_task.value().batch_id);
    if (!wait_background_batch.ok()) {
        std::fprintf(stderr,
                     "wait_batch for background batch failed: %s\n",
                     wait_background_batch.error().message().c_str());
        return 72;
    }

    const auto background_batch =
        restored_runtime.find_batch(queued_background_batch_task.value().batch_id);
    if (!background_batch.has_value() ||
        background_batch->state != RuntimeBatchState::Completed ||
        background_batch->items.size() != 1 ||
        background_batch->completed_requests != 1 ||
        background_batch->failed_requests != 0 ||
        background_batch->runtime_batch_id != completed_background_batch_task.value().runtime_batch_id ||
        background_batch->items.front().execution_id.is_nil()) {
        std::fprintf(stderr,
                     "background batch submission did not materialize a completed batch record\n");
        return 73;
    }
    auto completed_background_batch_pending_surface =
        restored_system.describe_pending_execution(background_batch->items.front().execution_id);
    if (completed_background_batch_pending_surface.ok() ||
        completed_background_batch_pending_surface.error().code() != StatusCode::NotFound) {
        std::fprintf(stderr,
                     "describe_pending_execution did not clear after batch item materialization\n");
        return 103;
    }
    auto completed_background_batch_pending_record =
        restored_system.decode_pending_execution(background_batch->items.front().execution_id);
    if (completed_background_batch_pending_record.ok() ||
        completed_background_batch_pending_record.error().code() != StatusCode::NotFound) {
        std::fprintf(stderr,
                     "decode_pending_execution did not clear after batch item materialization\n");
        return 107;
    }

    auto background_batch_runtime =
        restored_system.describe_batch(queued_background_batch_task.value().batch_id);
    if (!background_batch_runtime.ok() ||
        !same_batch_runtime_ref(background_batch_runtime.value(), *background_batch) ||
        !has_metadata_value(background_batch_runtime.value().metadata,
                            "probe.surface",
                            "background_batch")) {
        std::fprintf(stderr, "describe_batch did not expose completed background batch state\n");
        return 74;
    }

    const auto background_batch_live_audits = restored_runtime.audit_log();
    auto background_batch_record =
        restored_system.decode_batch(queued_background_batch_task.value().batch_id);
    const auto completed_background_batch_task_record =
        restored_runtime.find_background_task(background_batch_task_id.value());
    if (!completed_background_batch_task_record.has_value() ||
        !background_batch_record.ok() ||
        !same_batch_runtime_ref(background_batch_record.value().batch, *background_batch) ||
        background_batch_record.value().background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(background_batch_record.value().background_tasks.front(),
                                          *completed_background_batch_task_record) ||
        background_batch_record.value().items.size() != 1 ||
        !same_batch_item(background_batch_record.value().items.front(),
                         background_batch->items.front()) ||
        background_batch_record.value().items.front().analysis_status_code != StatusCode::Ok ||
        !background_batch_record.value().items.front().analysis_error_message.empty() ||
        !background_batch_record.value().items.front().analysis.has_value() ||
        background_batch_record.value().items.front().analysis->runtime.execution_id !=
            background_batch->items.front().execution_id ||
        background_batch_record.value().items.front().analysis->runtime.label !=
            background_batch_item_options.label ||
        background_batch_record.value().items.front().analysis->runtime.actor !=
            background_batch_request.actor ||
        background_batch_record.value().items.front().analysis->runtime.summary !=
            background_batch_item_options.summary ||
        !background_batch_record.value().items.front().analysis->runtime.batch.has_value() ||
        !same_batch_runtime_ref(
            *background_batch_record.value().items.front().analysis->runtime.batch,
            *background_batch) ||
        !has_runtime_audit_refs(
            background_batch_record.value().items.front().analysis->runtime.audit_ids,
            background_batch_record.value().items.front().analysis->runtime.audits,
            background_batch_live_audits) ||
        !std::any_of(background_batch_record.value().audits.begin(),
                     background_batch_record.value().audits.end(),
                     [&](const RuntimeWorkspaceAuditRecord& audit) {
                         return audit.subject.kind == RuntimeWorkspaceObjectKind::Batch &&
                                audit.subject.id == background_batch->id.raw();
                     })) {
        std::fprintf(stderr,
                     "decode_batch did not expose completed background batch context\n");
        return 75;
    }

    auto completed_background_batch_surface =
        restored_system.decode_background_task(background_batch_task_id.value());
    const auto completed_background_batch_task_audits =
        collect_background_task_audits(restored_runtime.audit_log(), background_batch_task_id.value());
    if (!completed_background_batch_surface.ok() ||
        !same_background_task_runtime_ref(completed_background_batch_surface.value().task,
                                          *completed_background_batch_task_record) ||
        !same_workspace_audits(completed_background_batch_surface.value().audits,
                               completed_background_batch_task_audits) ||
        !has_background_task_audit_action(completed_background_batch_surface.value().audits,
                                          background_batch_task_id.value(),
                                          "queued") ||
        !has_background_task_audit_action(completed_background_batch_surface.value().audits,
                                          background_batch_task_id.value(),
                                          "started") ||
        !has_background_task_audit_action(completed_background_batch_surface.value().audits,
                                          background_batch_task_id.value(),
                                          "completed") ||
        completed_background_batch_surface.value().analysis.has_value() ||
        completed_background_batch_surface.value().batch_status_code != StatusCode::Ok ||
        !completed_background_batch_surface.value().batch_error_message.empty() ||
        !completed_background_batch_surface.value().batch.has_value() ||
        !same_batch_runtime_ref(completed_background_batch_surface.value().batch->batch,
                                *background_batch) ||
        completed_background_batch_surface.value().batch->background_tasks.size() != 1 ||
        !same_background_task_runtime_ref(
            completed_background_batch_surface.value().batch->background_tasks.front(),
            *completed_background_batch_task_record) ||
        completed_background_batch_surface.value().batch->items.size() != 1 ||
        !completed_background_batch_surface.value().batch->items.front().analysis.has_value() ||
        completed_background_batch_surface.value().batch->items.front().analysis_status_code !=
            StatusCode::Ok ||
        !completed_background_batch_surface.value().batch->items.front().analysis_error_message.empty() ||
        completed_background_batch_surface.value().batch->items.front().analysis->runtime.execution_id !=
            background_batch->items.front().execution_id ||
        completed_background_batch_surface.value().batch->items.front().analysis->runtime.label !=
            background_batch_item_options.label ||
        completed_background_batch_surface.value().batch->items.front().analysis->runtime.actor !=
            background_batch_request.actor ||
        completed_background_batch_surface.value().batch->items.front().analysis->runtime.summary !=
            background_batch_item_options.summary) {
        std::fprintf(stderr,
                     "decode_background_task did not expose completed batch task state\n");
        return 99;
    }

    std::printf("content_understanding probe passed\n");
    return 0;
}
