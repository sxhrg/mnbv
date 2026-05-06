#include "hola/compositing/compositing_object_model.h"

#include "hola/core/type_meta.h"

#include <algorithm>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hola::compositing {
namespace {

constexpr std::string_view kObjectModelDomain = "compositing.object_model";

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Runtime metadata registration is best-effort only.
    }
}

bool contains_id(const std::vector<StableId>& values, const StableId& value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

bool same_id_set(const std::vector<StableId>& lhs, const std::vector<StableId>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    return std::all_of(lhs.begin(), lhs.end(), [&](const StableId& value) {
        return contains_id(rhs, value);
    });
}

void append_unique_id(std::vector<StableId>& values, const StableId& value) {
    if (!value.is_nil() && !contains_id(values, value)) {
        values.push_back(value);
    }
}

std::vector<StableId> merge_approval_ticket_ids(const std::vector<StableId>& formal_ticket_ids,
                                                const std::vector<StableId>& exact_ticket_ids) {
    std::vector<StableId> merged_ticket_ids = formal_ticket_ids;
    for (const auto& ticket_id : exact_ticket_ids) {
        append_unique_id(merged_ticket_ids, ticket_id);
    }
    return merged_ticket_ids;
}

template <typename T>
Result<void> validate_unique_ids(const std::vector<T>& values,
                                 std::string_view label,
                                 std::string_view domain) {
    std::vector<T> unique;
    unique.reserve(values.size());
    for (const auto& value : values) {
        if (std::find(unique.begin(), unique.end(), value) != unique.end()) {
            return Status(StatusCode::AlreadyExists,
                          std::string(label) + " ids must be unique",
                          std::string(domain));
        }
        unique.push_back(value);
    }
    return {};
}

Result<void> validate_unique_version_boundaries(
    const std::vector<node::VersionBoundary>& values,
    std::string_view label,
    std::string_view domain) {
    std::vector<StableId> version_ids;
    version_ids.reserve(values.size());
    for (const auto& value : values) {
        if (contains_id(version_ids, value.version_id)) {
            return Status(StatusCode::AlreadyExists,
                          std::string(label) + " version ids must be unique",
                          std::string(domain));
        }
        version_ids.push_back(value.version_id);
    }
    return {};
}

bool is_formal_shot_ref(const node::ObjectRef& ref) {
    return ref.kind == node::ObjectKind::ShotContainer &&
           !ref.has_version() &&
           ref.type_name == "hola.compositing.Shot" &&
           ref.interface_name == "hola.compositing.shot";
}

bool is_exact_shot_container_ref(const node::ObjectRef& ref) {
    return ref.kind == node::ObjectKind::ShotContainer &&
           ref.has_version() &&
           ref.type_name == "hola.compositing.ShotContainer" &&
           ref.interface_name == "hola.compositing.shot_container";
}

node::ObjectRef make_shot_formal_ref(const StableId& shot_id) {
    return make_shot_ref(shot_id);
}

StableId resolve_target_composition_version_id(const CompositingProjectDatabase& database,
                                               const StableId& composition_id,
                                               const StableId& version_id) {
    if (!version_id.is_nil()) {
        return version_id;
    }
    auto composition = database.find_composition(composition_id);
    return composition ? composition->version().version_id : StableId{};
}

Result<std::pair<StableId, StableId>> resolve_shot_version_subject_scope(
    const CompositingProjectDatabase& database,
    const node::ObjectRef& shot_version_target) {
    if (shot_version_target.kind != node::ObjectKind::ShotVersion) {
        return Status::invalid_argument("governance ticket target is not a shot version",
                                        std::string(kObjectModelDomain));
    }
    if (shot_version_target.object_id.is_nil()) {
        return Status::invalid_argument("shot version governance target id cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    if (shot_version_target.version_id.is_nil()) {
        return Status::failed_precondition(
            "shot version governance ticket target must carry an exact version id",
            std::string(kObjectModelDomain));
    }

    for (const auto& shot : database.all_shots()) {
        if (shot->shot_version_lineage_id() != shot_version_target.object_id) {
            continue;
        }

        std::optional<std::pair<StableId, StableId>> fallback_scope;
        auto select_snapshot = [&](const ShotContainerVersionSnapshot& snapshot) -> bool {
            const auto found = std::find_if(
                snapshot.versions.begin(), snapshot.versions.end(),
                [&](const ShotVersionEntry& entry) {
                    return entry.version.version_id == shot_version_target.version_id;
                });
            if (found == snapshot.versions.end()) {
                return false;
            }

            if (!fallback_scope.has_value()) {
                fallback_scope = std::make_pair(shot->object_id(), snapshot.version.version_id);
            }
            return found->introduced_in_container_version_id == snapshot.version.version_id;
        };

        for (const auto& snapshot : shot->archived_container_version_snapshots()) {
            if (select_snapshot(snapshot)) {
                return std::make_pair(shot->object_id(), snapshot.version.version_id);
            }
        }
        const auto current_snapshot = shot->current_container_version_snapshot();
        if (select_snapshot(current_snapshot)) {
            return std::make_pair(shot->object_id(), current_snapshot.version.version_id);
        }
        if (fallback_scope.has_value()) {
            return fallback_scope.value();
        }
    }

    return Status::not_found("shot version governance subject was not found",
                             std::string(kObjectModelDomain));
}

bool approval_binding_less(const CompositingApprovalBinding& lhs,
                          const CompositingApprovalBinding& rhs) {
    if (lhs.updated_at != rhs.updated_at) {
        return lhs.updated_at < rhs.updated_at;
    }
    if (lhs.created_at != rhs.created_at) {
        return lhs.created_at < rhs.created_at;
    }
    return lhs.ticket_id < rhs.ticket_id;
}

const CompositingApprovalBinding* latest_binding_ptr(
    const std::vector<CompositingApprovalBinding>& bindings) {
    if (bindings.empty()) {
        return nullptr;
    }

    std::unordered_set<StableId, StableIdHash> superseded_ticket_ids;
    for (const auto& binding : bindings) {
        if (!binding.supersedes_ticket_id.is_nil()) {
            superseded_ticket_ids.insert(binding.supersedes_ticket_id);
        }
    }

    const CompositingApprovalBinding* latest = nullptr;
    auto consider = [&](const CompositingApprovalBinding& binding) {
        if (latest == nullptr || approval_binding_less(*latest, binding)) {
            latest = &binding;
        }
    };

    for (const auto& binding : bindings) {
        if (superseded_ticket_ids.find(binding.ticket_id) != superseded_ticket_ids.end()) {
            continue;
        }
        consider(binding);
    }
    if (latest != nullptr) {
        return latest;
    }

    for (const auto& binding : bindings) {
        consider(binding);
    }
    return latest;
}

StableId child_composition_id_for(const NestedCompositionLink& link) {
    return link.composition.is_internal() ? link.composition.object_id : StableId{};
}

template <typename MatchFn>
Result<node::VersionBoundary> build_embedded_version_boundary(
    const CompositionAsset& composition_asset,
    const CompositionVersionSnapshot& selected_snapshot,
    const StableId& embedded_object_id,
    MatchFn&& snapshot_matches,
    std::string_view label) {
    if (embedded_object_id.is_nil()) {
        return Status::invalid_argument(std::string(label) + " object id cannot be nil",
                                        std::string(kObjectModelDomain));
    }

    node::VersionBoundary previous_boundary;
    bool has_previous_boundary = false;

    auto derive_boundary = [&](const CompositionVersionSnapshot& snapshot,
                               bool* selected) -> Result<node::VersionBoundary> {
        if (selected != nullptr) {
            *selected = false;
        }
        if (!snapshot_matches(snapshot)) {
            return Status::not_found(std::string(label) + " was not found in composition history",
                                     std::string(kObjectModelDomain));
        }

        node::VersionBoundary boundary = snapshot.version;
        boundary.lineage_id = embedded_object_id;
        if (has_previous_boundary) {
            boundary.parent_version_id = previous_boundary.version_id;
            boundary.revision = previous_boundary.revision + 1;
            boundary.generation = previous_boundary.generation + 1;
        } else {
            boundary.parent_version_id = {};
            boundary.revision = 1;
            boundary.generation = 0;
        }
        if (selected != nullptr) {
            *selected = snapshot.version.version_id == selected_snapshot.version.version_id;
        }
        return boundary;
    };

    for (const auto& archived_snapshot : composition_asset.archived_version_snapshots()) {
        const bool matches = snapshot_matches(archived_snapshot);
        const bool is_selected =
            archived_snapshot.version.version_id == selected_snapshot.version.version_id;
        if (!matches) {
            if (is_selected) {
                return Status::not_found(std::string(label) +
                                             " was not found in the selected composition version",
                                         std::string(kObjectModelDomain));
            }
            continue;
        }

        bool selected = false;
        auto boundary = derive_boundary(archived_snapshot, &selected);
        if (!boundary.ok()) {
            return boundary.error();
        }
        if (selected) {
            return boundary.value();
        }
        previous_boundary = boundary.value();
        has_previous_boundary = true;
    }

    const auto current_snapshot = composition_asset.current_version_snapshot();
    const bool current_matches = snapshot_matches(current_snapshot);
    const bool current_is_selected =
        current_snapshot.version.version_id == selected_snapshot.version.version_id;
    if (!current_matches) {
        if (current_is_selected) {
            return Status::not_found(std::string(label) +
                                         " was not found in the selected composition version",
                                     std::string(kObjectModelDomain));
        }
        return Status::not_found(std::string(label) + " was not found in composition history",
                                 std::string(kObjectModelDomain));
    }

    bool selected = false;
    auto boundary = derive_boundary(current_snapshot, &selected);
    if (!boundary.ok()) {
        return boundary.error();
    }
    if (!selected) {
        return Status::not_found(std::string(label) +
                                     " was not found in the selected composition version",
                                 std::string(kObjectModelDomain));
    }
    return boundary.value();
}

Result<void> validate_version_boundary(const node::VersionBoundary& version,
                                       std::string_view label) {
    if (!version.is_valid()) {
        return Status::failed_precondition(std::string(label) + " version boundary is invalid",
                                           std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> validate_time_map(const node::NestedTimeMap& time_map,
                               std::string_view label) {
    if (!time_map.is_valid()) {
        return Status::failed_precondition(std::string(label) + " time map is invalid",
                                           std::string(kObjectModelDomain));
    }
    return {};
}

StableId preferred_sequence_version_id(const node::ObjectRef& sequence,
                                       SequenceRoundtripMode mode,
                                       const StableId& imported_version_id,
                                       const StableId& exported_version_id) {
    if (sequence.has_version()) {
        return sequence.version_id;
    }

    switch (mode) {
    case SequenceRoundtripMode::PullFromSequence:
        return imported_version_id;
    case SequenceRoundtripMode::PushToSequence:
        return exported_version_id;
    case SequenceRoundtripMode::Bidirectional:
        // Prefer the pushed sequence revision when one exists because it
        // represents the latest exact sequence state after roundtrip writeback.
        return !exported_version_id.is_nil() ? exported_version_id
                                             : imported_version_id;
    case SequenceRoundtripMode::Detached:
    default:
        return {};
    }
}

Result<void> validate_graph_document_pair(const node::ObjectRef& graph_document,
                                          const node::ObjectRef& graph_document_version) {
    if (!graph_document.is_valid() && !graph_document_version.is_valid()) {
        return {};
    }
    if (!graph_document.is_valid() || !graph_document_version.is_valid()) {
        return Status::failed_precondition(
            "composition formal object must expose both graph document identity and exact version",
            std::string(kObjectModelDomain));
    }

    HOLA_TRY(graph_document.validate());
    HOLA_TRY(graph_document_version.validate());
    if (graph_document.kind != node::ObjectKind::NodeGraphDocument ||
        graph_document_version.kind != node::ObjectKind::NodeGraphDocument) {
        return Status::failed_precondition(
            "composition formal object graph document refs must target node graph documents",
            std::string(kObjectModelDomain));
    }
    if (graph_document.has_version()) {
        return Status::failed_precondition(
            "composition formal object graph document identity cannot carry a version",
            std::string(kObjectModelDomain));
    }
    if (!graph_document_version.has_version()) {
        return Status::failed_precondition(
            "composition formal object graph document version must carry an exact version id",
            std::string(kObjectModelDomain));
    }
    if (!graph_document.same_identity(graph_document_version)) {
        return Status::failed_precondition(
            "composition formal object graph document refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    return {};
}

bool same_anchor(const node::LifecycleAnchor& lhs,
                 const node::LifecycleAnchor& rhs) {
    return lhs.kind == rhs.kind &&
           lhs.object_id == rhs.object_id &&
           lhs.interface_name == rhs.interface_name &&
           lhs.external_locator == rhs.external_locator;
}

bool same_route(const node::ObjectLifecycleRoute& lhs,
                const node::ObjectLifecycleRoute& rhs) {
    return same_anchor(lhs.project, rhs.project) &&
           same_anchor(lhs.timeline, rhs.timeline) &&
           same_anchor(lhs.history, rhs.history) &&
           same_anchor(lhs.delivery, rhs.delivery);
}

bool same_ref(const node::ObjectRef& lhs,
              const node::ObjectRef& rhs) {
    return lhs.kind == rhs.kind &&
           lhs.object_id == rhs.object_id &&
           lhs.version_id == rhs.version_id &&
           lhs.type_name == rhs.type_name &&
           lhs.interface_name == rhs.interface_name &&
           lhs.external_locator == rhs.external_locator;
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

bool same_time_map(const node::NestedTimeMap& lhs,
                   const node::NestedTimeMap& rhs) {
    return lhs.container_in == rhs.container_in &&
           lhs.source_in == rhs.source_in &&
           lhs.duration == rhs.duration &&
           lhs.source_duration == rhs.source_duration &&
           lhs.speed == rhs.speed &&
           lhs.wrap == rhs.wrap;
}

bool same_approval_binding(const CompositingApprovalBinding& lhs,
                           const CompositingApprovalBinding& rhs) {
    return lhs.ticket_id == rhs.ticket_id &&
           same_ref(lhs.ticket, rhs.ticket) &&
           same_ref(lhs.target, rhs.target) &&
           same_route(lhs.lifecycle_route, rhs.lifecycle_route) &&
           lhs.state == rhs.state &&
           lhs.workflow_name == rhs.workflow_name &&
           lhs.supersedes_ticket_id == rhs.supersedes_ticket_id &&
           lhs.approved_version_id == rhs.approved_version_id &&
           lhs.created_at == rhs.created_at &&
           lhs.updated_at == rhs.updated_at &&
           lhs.exact_target == rhs.exact_target &&
           lhs.attached_to_formal_object == rhs.attached_to_formal_object &&
           lhs.attached_to_exact_object == rhs.attached_to_exact_object &&
           lhs.terminal == rhs.terminal;
}

bool same_approval_projection(const CompositingApprovalProjection& lhs,
                              const CompositingApprovalProjection& rhs) {
    if (!same_ref(lhs.formal_object, rhs.formal_object) ||
        !same_ref(lhs.exact_object, rhs.exact_object) ||
        !same_id_set(lhs.formal_approval_ticket_ids, rhs.formal_approval_ticket_ids) ||
        !same_id_set(lhs.exact_version_approval_ticket_ids,
                     rhs.exact_version_approval_ticket_ids) ||
        !same_id_set(lhs.attached_ticket_ids, rhs.attached_ticket_ids) ||
        lhs.resolved_state != rhs.resolved_state ||
        lhs.bindings.size() != rhs.bindings.size()) {
        return false;
    }

    for (const auto& lhs_binding : lhs.bindings) {
        const auto rhs_it = std::find_if(rhs.bindings.begin(),
                                         rhs.bindings.end(),
                                         [&](const CompositingApprovalBinding& rhs_binding) {
                                             return rhs_binding.ticket_id == lhs_binding.ticket_id;
                                         });
        if (rhs_it == rhs.bindings.end() ||
            !same_approval_binding(lhs_binding, *rhs_it)) {
            return false;
        }
    }
    return true;
}

bool same_governance_subject_identity(const CompositingGovernanceSubject& lhs,
                                      const CompositingGovernanceSubject& rhs) {
    return same_ref(lhs.formal_object, rhs.formal_object) &&
           same_ref(lhs.exact_object, rhs.exact_object);
}

bool same_governance_subject(const CompositingGovernanceSubject& lhs,
                             const CompositingGovernanceSubject& rhs) {
    return same_governance_subject_identity(lhs, rhs) &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_route(lhs.lifecycle_route, rhs.lifecycle_route) &&
           same_approval_projection(lhs.approval, rhs.approval);
}

void append_unique_governance_subject(std::vector<CompositingGovernanceSubject>& subjects,
                                      CompositingGovernanceSubject subject) {
    const auto duplicate = std::find_if(subjects.begin(),
                                        subjects.end(),
                                        [&](const CompositingGovernanceSubject& existing) {
                                            return same_governance_subject_identity(existing, subject);
                                        });
    if (duplicate == subjects.end()) {
        subjects.push_back(std::move(subject));
    }
}

bool same_roundtrip_formal(const SequenceRoundtripFormalObject& lhs,
                           const SequenceRoundtripFormalObject& rhs) {
    return lhs.binding_id == rhs.binding_id &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_ref(lhs.roundtrip, rhs.roundtrip) &&
           same_ref(lhs.roundtrip_version, rhs.roundtrip_version) &&
           same_ref(lhs.composition, rhs.composition) &&
           same_ref(lhs.composition_version, rhs.composition_version) &&
           same_ref(lhs.sequence, rhs.sequence) &&
           same_ref(lhs.sequence_version, rhs.sequence_version) &&
           lhs.mode == rhs.mode &&
           same_time_map(lhs.time_map, rhs.time_map) &&
           lhs.imported_version_id == rhs.imported_version_id &&
           lhs.exported_version_id == rhs.exported_version_id &&
           same_route(lhs.lifecycle_route, rhs.lifecycle_route) &&
           same_approval_projection(lhs.approval, rhs.approval);
}

bool sequence_query_matches_formal(const SequenceRoundtripFormalObject& formal,
                                   const node::ObjectRef& sequence) {
    if (!formal.sequence.matches(sequence)) {
        return false;
    }
    if (!sequence.has_version()) {
        return true;
    }
    return formal.sequence_version.is_valid() &&
           formal.sequence_version.matches_exact(sequence);
}

bool graph_document_query_matches_formal(const CompositionVersionFormalObject& formal,
                                         const node::ObjectRef& graph_document) {
    if (!formal.graph_document.is_valid() || !formal.graph_document.matches(graph_document)) {
        return false;
    }
    if (!graph_document.has_version()) {
        return true;
    }
    return formal.graph_document_version.is_valid() &&
           formal.graph_document_version.matches_exact(graph_document);
}

void append_unique_roundtrip_formal(std::vector<SequenceRoundtripFormalObject>& roundtrips,
                                    SequenceRoundtripFormalObject roundtrip) {
    const auto duplicate = std::find_if(
        roundtrips.begin(), roundtrips.end(),
        [&](const SequenceRoundtripFormalObject& existing) {
            return existing.roundtrip_version.matches_exact(roundtrip.roundtrip_version);
        });
    if (duplicate == roundtrips.end()) {
        roundtrips.push_back(std::move(roundtrip));
    }
}

void append_unique_composition_version_formal(
    std::vector<CompositionVersionFormalObject>& versions,
    CompositionVersionFormalObject version) {
    const auto duplicate = std::find_if(
        versions.begin(), versions.end(),
        [&](const CompositionVersionFormalObject& existing) {
            return existing.composition_version.matches_exact(version.composition_version);
        });
    if (duplicate == versions.end()) {
        versions.push_back(std::move(version));
    }
}

bool same_nested_formal(const NestedCompositionFormalObject& lhs,
                        const NestedCompositionFormalObject& rhs) {
    return lhs.link_id == rhs.link_id &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_ref(lhs.nested_composition, rhs.nested_composition) &&
           same_ref(lhs.nested_composition_version, rhs.nested_composition_version) &&
           same_ref(lhs.parent_composition, rhs.parent_composition) &&
           same_ref(lhs.parent_composition_version, rhs.parent_composition_version) &&
           same_ref(lhs.child_composition, rhs.child_composition) &&
           same_ref(lhs.child_composition_version, rhs.child_composition_version) &&
           same_time_map(lhs.time_map, rhs.time_map) &&
           same_route(lhs.lifecycle_route, rhs.lifecycle_route) &&
           same_approval_projection(lhs.approval, rhs.approval) &&
           lhs.collapse_transform == rhs.collapse_transform &&
           lhs.enabled == rhs.enabled;
}

bool same_shot_delivery_formal(const ShotDeliveryFormalObject& lhs,
                               const ShotDeliveryFormalObject& rhs);

bool same_shot_delivery_formal_set(const std::vector<ShotDeliveryFormalObject>& lhs,
                                   const std::vector<ShotDeliveryFormalObject>& rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }

    for (const auto& lhs_delivery : lhs) {
        const auto rhs_it = std::find_if(
            rhs.begin(), rhs.end(),
            [&](const ShotDeliveryFormalObject& rhs_delivery) {
                return rhs_delivery.shot_id == lhs_delivery.shot_id &&
                       rhs_delivery.shot_container_version.matches_exact(
                           lhs_delivery.shot_container_version) &&
                       rhs_delivery.shot_version.matches_exact(lhs_delivery.shot_version);
            });
        if (rhs_it == rhs.end() ||
            !same_shot_delivery_formal(lhs_delivery, *rhs_it)) {
            return false;
        }
    }
    return true;
}

bool same_composition_version_formal(const CompositionVersionFormalObject& lhs,
                                     const CompositionVersionFormalObject& rhs) {
    return lhs.composition_id == rhs.composition_id &&
           lhs.composition_version_id == rhs.composition_version_id &&
           lhs.parent_composition_version_id == rhs.parent_composition_version_id &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_ref(lhs.composition, rhs.composition) &&
           same_ref(lhs.composition_version, rhs.composition_version) &&
           lhs.name == rhs.name &&
           lhs.width == rhs.width &&
           lhs.height == rhs.height &&
           lhs.frame_rate == rhs.frame_rate &&
           lhs.duration == rhs.duration &&
           same_ref(lhs.graph_document, rhs.graph_document) &&
           same_ref(lhs.graph_document_version, rhs.graph_document_version) &&
           lhs.sequence_roundtrip_binding_id == rhs.sequence_roundtrip_binding_id &&
           same_id_set(lhs.nested_composition_link_ids, rhs.nested_composition_link_ids) &&
           same_id_set(lhs.parent_composition_ids, rhs.parent_composition_ids) &&
           same_id_set(lhs.child_composition_ids, rhs.child_composition_ids) &&
           same_id_set(lhs.shot_ids, rhs.shot_ids) &&
           same_shot_delivery_formal_set(lhs.shot_deliveries, rhs.shot_deliveries) &&
           same_route(lhs.lifecycle_route, rhs.lifecycle_route) &&
           same_approval_projection(lhs.approval, rhs.approval) &&
           lhs.current == rhs.current &&
           lhs.archived == rhs.archived;
}

bool same_shot_version_formal(const ShotVersionFormalObject& lhs,
                              const ShotVersionFormalObject& rhs) {
    return lhs.shot_id == rhs.shot_id &&
           lhs.shot_container_version_id == rhs.shot_container_version_id &&
           lhs.shot_version_lineage_id == rhs.shot_version_lineage_id &&
           lhs.shot_version_id == rhs.shot_version_id &&
           lhs.parent_shot_version_id == rhs.parent_shot_version_id &&
           lhs.introduced_in_container_version_id == rhs.introduced_in_container_version_id &&
           lhs.retired_in_container_version_id == rhs.retired_in_container_version_id &&
           same_version_boundary(lhs.version, rhs.version) &&
           same_ref(lhs.shot, rhs.shot) &&
           same_ref(lhs.shot_container_version, rhs.shot_container_version) &&
           same_ref(lhs.shot_version_identity, rhs.shot_version_identity) &&
           same_ref(lhs.shot_version, rhs.shot_version) &&
           same_ref(lhs.composition, rhs.composition) &&
           same_ref(lhs.composition_version, rhs.composition_version) &&
           same_route(lhs.lifecycle_route, rhs.lifecycle_route) &&
           same_approval_projection(lhs.approval, rhs.approval) &&
           lhs.retired == rhs.retired &&
           lhs.current == rhs.current &&
           lhs.delivery_candidate == rhs.delivery_candidate &&
           lhs.published == rhs.published;
}

bool same_shot_delivery_formal(const ShotDeliveryFormalObject& lhs,
                               const ShotDeliveryFormalObject& rhs) {
    return lhs.shot_id == rhs.shot_id &&
           lhs.shot_container_version_id == rhs.shot_container_version_id &&
           lhs.shot_version_id == rhs.shot_version_id &&
           lhs.shot_version_lineage_id == rhs.shot_version_lineage_id &&
           lhs.composition_id == rhs.composition_id &&
           lhs.composition_version_id == rhs.composition_version_id &&
           lhs.shot_code == rhs.shot_code &&
           same_ref(lhs.shot, rhs.shot) &&
           same_ref(lhs.shot_container_version, rhs.shot_container_version) &&
           same_ref(lhs.shot_version_identity, rhs.shot_version_identity) &&
           same_ref(lhs.shot_version, rhs.shot_version) &&
           same_ref(lhs.composition, rhs.composition) &&
           same_ref(lhs.composition_version, rhs.composition_version) &&
           same_route(lhs.lifecycle_route, rhs.lifecycle_route) &&
           same_approval_projection(lhs.approval, rhs.approval) &&
           lhs.published == rhs.published &&
           lhs.delivery_candidate == rhs.delivery_candidate;
}

void append_unique_shot_delivery_formal(std::vector<ShotDeliveryFormalObject>& deliveries,
                                        ShotDeliveryFormalObject delivery) {
    const auto duplicate = std::find_if(
        deliveries.begin(), deliveries.end(),
        [&](const ShotDeliveryFormalObject& existing) {
            return existing.shot_id == delivery.shot_id &&
                   existing.shot_container_version.matches_exact(
                       delivery.shot_container_version) &&
                   existing.shot_version.matches_exact(delivery.shot_version);
        });
    if (duplicate == deliveries.end()) {
        deliveries.push_back(std::move(delivery));
    }
}

bool same_shot_container_version_formal(const ShotContainerVersionFormalObject& lhs,
                                        const ShotContainerVersionFormalObject& rhs) {
    if (lhs.shot_id != rhs.shot_id ||
        lhs.shot_container_version_id != rhs.shot_container_version_id ||
        lhs.shot_version_lineage_id != rhs.shot_version_lineage_id ||
        !same_version_boundary(lhs.version, rhs.version) ||
        !same_ref(lhs.shot, rhs.shot) ||
        !same_ref(lhs.shot_container_version, rhs.shot_container_version) ||
        lhs.shot_code != rhs.shot_code ||
        lhs.description != rhs.description ||
        lhs.head_version_id != rhs.head_version_id ||
        lhs.current_version_id != rhs.current_version_id ||
        lhs.delivery_version_id != rhs.delivery_version_id ||
        !same_route(lhs.lifecycle_route, rhs.lifecycle_route) ||
        !same_approval_projection(lhs.approval, rhs.approval) ||
        lhs.current != rhs.current ||
        lhs.archived != rhs.archived ||
        lhs.shot_versions.size() != rhs.shot_versions.size()) {
        return false;
    }

    for (const auto& lhs_version : lhs.shot_versions) {
        const auto rhs_it = std::find_if(
            rhs.shot_versions.begin(),
            rhs.shot_versions.end(),
            [&](const ShotVersionFormalObject& rhs_version) {
                return rhs_version.shot_container_version.matches_exact(
                           lhs_version.shot_container_version) &&
                       rhs_version.shot_version.matches_exact(lhs_version.shot_version);
            });
        if (rhs_it == rhs.shot_versions.end() ||
            !same_shot_version_formal(lhs_version, *rhs_it)) {
            return false;
        }
    }
    return true;
}

} // namespace

Result<void> CompositingApprovalBinding::validate() const {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval binding ticket id cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(ticket.validate());
    HOLA_TRY(target.validate());
    if (ticket.kind != node::ObjectKind::ApprovalTicket) {
        return Status::failed_precondition("approval binding ticket ref must target an approval ticket",
                                           std::string(kObjectModelDomain));
    }
    if (workflow_name.empty()) {
        return Status::invalid_argument("approval binding workflow name cannot be empty",
                                        std::string(kObjectModelDomain));
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    if (updated_at < created_at) {
        return Status::failed_precondition(
            "approval binding updated time cannot precede created time",
            std::string(kObjectModelDomain));
    }
    if (terminal != effects::approval_state_is_terminal(state)) {
        return Status::failed_precondition(
            "approval binding terminal flag does not match approval state",
            std::string(kObjectModelDomain));
    }
    if (attached_to_exact_object && !exact_target) {
        return Status::failed_precondition(
            "approval binding attached to exact object must also target an exact version",
            std::string(kObjectModelDomain));
    }
    if (attached_to_formal_object && exact_target) {
        return Status::failed_precondition(
            "approval binding attached to a formal object cannot also be exact-targeted",
            std::string(kObjectModelDomain));
    }
    return {};
}

bool CompositingApprovalProjection::has_attached_ticket(const StableId& ticket_id) const {
    return contains_id(attached_ticket_ids, ticket_id);
}

const CompositingApprovalBinding* CompositingApprovalProjection::latest_binding() const {
    return latest_binding_ptr(bindings);
}

Result<void> CompositingApprovalProjection::validate() const {
    HOLA_TRY(formal_object.validate());
    HOLA_TRY(exact_object.validate());
    HOLA_TRY(validate_unique_ids(formal_approval_ticket_ids,
                                 "approval projection formal attached ticket",
                                 kObjectModelDomain));
    HOLA_TRY(validate_unique_ids(exact_version_approval_ticket_ids,
                                 "approval projection exact attached ticket",
                                 kObjectModelDomain));
    HOLA_TRY(validate_unique_ids(attached_ticket_ids,
                                 "approval projection attached ticket",
                                 kObjectModelDomain));
    const auto merged_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (attached_ticket_ids != merged_ticket_ids) {
        return Status::failed_precondition(
            "approval projection attached ticket ids must merge formal and exact-version approvals",
            std::string(kObjectModelDomain));
    }
    for (const auto& binding : bindings) {
        HOLA_TRY(binding.validate());
        if (!binding.target.matches(formal_object) && !binding.target.matches(exact_object)) {
            return Status::failed_precondition(
                "approval binding target does not match the projected compositing object",
                std::string(kObjectModelDomain));
        }
        if (!has_attached_ticket(binding.ticket_id)) {
            return Status::failed_precondition(
                "approval projection bindings must appear in attached ticket ids",
                std::string(kObjectModelDomain));
        }
        if (binding.attached_to_formal_object &&
            !contains_id(formal_approval_ticket_ids, binding.ticket_id)) {
            return Status::failed_precondition(
                "approval projection formal bindings must appear in formal attached ticket ids",
                std::string(kObjectModelDomain));
        }
        if (binding.attached_to_exact_object &&
            !contains_id(exact_version_approval_ticket_ids, binding.ticket_id)) {
            return Status::failed_precondition(
                "approval projection exact bindings must appear in exact attached ticket ids",
                std::string(kObjectModelDomain));
        }
    }
    return {};
}

Result<void> SequenceRoundtripFormalObject::validate() const {
    if (binding_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip binding id cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_version_boundary(version, "sequence roundtrip"));
    HOLA_TRY(roundtrip.validate());
    HOLA_TRY(roundtrip_version.validate());
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());
    HOLA_TRY(sequence.validate());
    if (sequence_version.is_valid()) {
        HOLA_TRY(sequence_version.validate());
    }
    HOLA_TRY(validate_time_map(time_map, "sequence roundtrip"));
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (roundtrip.kind != node::ObjectKind::CompositionRoundtrip ||
        roundtrip_version.kind != node::ObjectKind::CompositionRoundtrip ||
        composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition ||
        sequence.kind != node::ObjectKind::Sequence) {
        return Status::failed_precondition("sequence roundtrip formal object has invalid kinds",
                                           std::string(kObjectModelDomain));
    }
    if (roundtrip.has_version()) {
        return Status::failed_precondition(
            "sequence roundtrip formal object identity ref cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!composition_version.has_version()) {
        return Status::failed_precondition(
            "sequence roundtrip formal object composition exact ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!roundtrip.same_identity(roundtrip_version)) {
        return Status::failed_precondition(
            "sequence roundtrip formal refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (!composition.same_identity(composition_version)) {
        return Status::failed_precondition(
            "sequence roundtrip composition refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (sequence.has_version()) {
        return Status::failed_precondition(
            "sequence roundtrip formal object sequence identity cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (mode == SequenceRoundtripMode::Detached) {
        return Status::failed_precondition(
            "sequence roundtrip formal object must represent an active roundtrip binding",
            std::string(kObjectModelDomain));
    }
    if (roundtrip.object_id != binding_id || roundtrip_version.object_id != binding_id) {
        return Status::failed_precondition(
            "sequence roundtrip refs must share the binding id",
            std::string(kObjectModelDomain));
    }
    if (version.lineage_id != binding_id || roundtrip_version.version_id != version.version_id) {
        return Status::failed_precondition(
            "sequence roundtrip formal object version boundary must be keyed by the binding id",
            std::string(kObjectModelDomain));
    }
    if (!roundtrip_version.has_version() || roundtrip_version.version_id != version.version_id ||
        composition_version.version_id != version.version_id) {
        return Status::failed_precondition(
            "sequence roundtrip exact refs must match the selected roundtrip and composition version",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(roundtrip) ||
        !approval.exact_object.matches_exact(roundtrip_version)) {
        return Status::failed_precondition(
            "sequence roundtrip formal object approval projection must target the selected roundtrip refs",
            std::string(kObjectModelDomain));
    }

    const StableId preferred_sequence_version = preferred_sequence_version_id(
        sequence, mode, imported_version_id, exported_version_id);
    if (preferred_sequence_version.is_nil()) {
        if (sequence_version.is_valid()) {
            return Status::failed_precondition(
                "sequence roundtrip formal object cannot expose an exact sequence version without a known version id",
                std::string(kObjectModelDomain));
        }
        return {};
    }
    if (!sequence_version.is_valid()) {
        return Status::failed_precondition(
            "sequence roundtrip formal object must expose an exact sequence version when known",
            std::string(kObjectModelDomain));
    }
    if (sequence_version.kind != node::ObjectKind::Sequence) {
        return Status::failed_precondition(
            "sequence roundtrip exact sequence ref must target a sequence object",
            std::string(kObjectModelDomain));
    }
    if (!sequence_version.has_version()) {
        return Status::failed_precondition(
            "sequence roundtrip exact sequence ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!sequence.same_identity(sequence_version)) {
        return Status::failed_precondition(
            "sequence roundtrip sequence refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (sequence_version.version_id != preferred_sequence_version) {
        return Status::failed_precondition(
            "sequence roundtrip exact sequence ref must match the preferred sequence version id",
            std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> NestedCompositionFormalObject::validate() const {
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_version_boundary(version, "nested composition"));
    HOLA_TRY(nested_composition.validate());
    HOLA_TRY(nested_composition_version.validate());
    HOLA_TRY(parent_composition.validate());
    HOLA_TRY(parent_composition_version.validate());
    HOLA_TRY(child_composition.validate());
    if (child_composition_version.is_valid()) {
        HOLA_TRY(child_composition_version.validate());
    }
    HOLA_TRY(validate_time_map(time_map, "nested composition"));
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (nested_composition.kind != node::ObjectKind::NestedComposition ||
        nested_composition_version.kind != node::ObjectKind::NestedComposition ||
        parent_composition.kind != node::ObjectKind::Composition ||
        parent_composition_version.kind != node::ObjectKind::Composition ||
        child_composition.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition("nested composition formal object has invalid kinds",
                                           std::string(kObjectModelDomain));
    }
    if (nested_composition.has_version()) {
        return Status::failed_precondition(
            "nested composition formal object identity ref cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!parent_composition_version.has_version()) {
        return Status::failed_precondition(
            "nested composition formal object parent exact ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!nested_composition.same_identity(nested_composition_version)) {
        return Status::failed_precondition(
            "nested composition refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (!parent_composition.same_identity(parent_composition_version)) {
        return Status::failed_precondition(
            "nested composition parent refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (child_composition_version.is_valid()) {
        if (!child_composition_version.has_version()) {
            return Status::failed_precondition(
                "nested composition child exact ref must carry a version id when present",
                std::string(kObjectModelDomain));
        }
        if (!child_composition.same_identity(child_composition_version)) {
            return Status::failed_precondition(
                "nested composition child refs must share the same identity",
                std::string(kObjectModelDomain));
        }
    }
    if (nested_composition.object_id != link_id || nested_composition_version.object_id != link_id) {
        return Status::failed_precondition(
            "nested composition refs must share the link id",
            std::string(kObjectModelDomain));
    }
    if (version.lineage_id != link_id || nested_composition_version.version_id != version.version_id) {
        return Status::failed_precondition(
            "nested composition formal object version boundary must be keyed by the link id",
            std::string(kObjectModelDomain));
    }
    if (!nested_composition_version.has_version() ||
        nested_composition_version.version_id != version.version_id ||
        parent_composition_version.version_id != version.version_id) {
        return Status::failed_precondition(
            "nested composition exact refs must match the selected nested object and parent composition version",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(nested_composition) ||
        !approval.exact_object.matches_exact(nested_composition_version)) {
        return Status::failed_precondition(
            "nested composition formal object approval projection must target the selected nested refs",
            std::string(kObjectModelDomain));
    }
    if (child_composition.same_identity(parent_composition)) {
        return Status::failed_precondition("nested composition parent and child cannot match",
                                           std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> ShotVersionFormalObject::validate() const {
    if (shot_id.is_nil() || shot_container_version_id.is_nil() || shot_version_lineage_id.is_nil() ||
        shot_version_id.is_nil()) {
        return Status::invalid_argument("shot version formal object ids cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_version_boundary(version, "shot version"));
    HOLA_TRY(shot.validate());
    HOLA_TRY(shot_container_version.validate());
    HOLA_TRY(shot_version_identity.validate());
    HOLA_TRY(shot_version.validate());
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (!is_formal_shot_ref(shot) ||
        !is_exact_shot_container_ref(shot_container_version) ||
        shot_version_identity.kind != node::ObjectKind::ShotVersion ||
        shot_version.kind != node::ObjectKind::ShotVersion ||
        composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition("shot version formal object has invalid kinds",
                                           std::string(kObjectModelDomain));
    }
    if (shot.has_version()) {
        return Status::failed_precondition(
            "shot version formal object shot identity cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!shot_container_version.has_version()) {
        return Status::failed_precondition(
            "shot version formal object shot container exact-version ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!shot.same_identity(shot_container_version)) {
        return Status::failed_precondition(
            "shot version formal object shot refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (version.lineage_id != shot_version_lineage_id || version.version_id != shot_version_id) {
        return Status::failed_precondition(
            "shot version formal object version boundary does not match identity fields",
            std::string(kObjectModelDomain));
    }
    if (shot.object_id != shot_id || shot_container_version.object_id != shot_id ||
        shot_container_version.version_id != shot_container_version_id) {
        return Status::failed_precondition(
            "shot version formal object shot refs do not match shot ids",
            std::string(kObjectModelDomain));
    }
    if (shot_version_identity.object_id != shot_version_lineage_id ||
        shot_version.object_id != shot_version_lineage_id ||
        shot_version.version_id != shot_version_id) {
        return Status::failed_precondition(
            "shot version formal object shot version refs do not match identity fields",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(shot_version_identity) ||
        !approval.exact_object.matches_exact(shot_version)) {
        return Status::failed_precondition(
            "shot version formal object approval projection must target the selected shot version refs",
            std::string(kObjectModelDomain));
    }
    if (parent_shot_version_id != version.parent_version_id) {
        return Status::failed_precondition(
            "shot version formal object parent shot version id does not match version boundary parent",
            std::string(kObjectModelDomain));
    }
    if (introduced_in_container_version_id.is_nil()) {
        return Status::failed_precondition(
            "shot version formal object must record the container version that introduced it",
            std::string(kObjectModelDomain));
    }
    if (retired) {
        if (retired_in_container_version_id.is_nil()) {
            return Status::failed_precondition(
                "retired shot version formal object must record the container version that retired it",
                std::string(kObjectModelDomain));
        }
    } else if (!retired_in_container_version_id.is_nil()) {
        return Status::failed_precondition(
            "active shot version formal object cannot record a retirement container version",
            std::string(kObjectModelDomain));
    }
    if (composition.has_version()) {
        return Status::failed_precondition(
            "shot version formal object composition identity cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!composition_version.has_version()) {
        return Status::failed_precondition(
            "shot version formal object composition version must carry an exact version id",
            std::string(kObjectModelDomain));
    }
    if (!composition.same_identity(composition_version)) {
        return Status::failed_precondition(
            "shot version formal object composition refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (retired && current) {
        return Status::failed_precondition(
            "retired shot version cannot also be current",
            std::string(kObjectModelDomain));
    }
    if (retired && delivery_candidate) {
        return Status::failed_precondition(
            "retired shot version cannot remain a delivery candidate",
            std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> ShotDeliveryFormalObject::validate() const {
    if (shot_id.is_nil() || shot_container_version_id.is_nil() || shot_version_id.is_nil() ||
        shot_version_lineage_id.is_nil() || composition_id.is_nil() ||
        composition_version_id.is_nil()) {
        return Status::invalid_argument("shot delivery formal object ids cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    if (shot_code.empty()) {
        return Status::invalid_argument("shot delivery formal object shot code cannot be empty",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(shot.validate());
    HOLA_TRY(shot_container_version.validate());
    HOLA_TRY(shot_version_identity.validate());
    HOLA_TRY(shot_version.validate());
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (!is_formal_shot_ref(shot) ||
        !is_exact_shot_container_ref(shot_container_version) ||
        shot_version_identity.kind != node::ObjectKind::ShotVersion ||
        shot_version.kind != node::ObjectKind::ShotVersion ||
        composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition("shot delivery formal object has invalid kinds",
                                           std::string(kObjectModelDomain));
    }
    if (shot.has_version()) {
        return Status::failed_precondition(
            "shot delivery formal object shot identity cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!shot_container_version.has_version()) {
        return Status::failed_precondition(
            "shot delivery formal object shot container exact-version ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!shot.same_identity(shot_container_version)) {
        return Status::failed_precondition(
            "shot delivery formal object shot refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (shot.object_id != shot_id || shot_container_version.object_id != shot_id ||
        shot_container_version.version_id != shot_container_version_id) {
        return Status::failed_precondition(
            "shot delivery formal object shot refs do not match shot ids",
            std::string(kObjectModelDomain));
    }
    if (shot_version_identity.object_id != shot_version_lineage_id ||
        shot_version_identity.has_version() ||
        shot_version.object_id != shot_version_lineage_id ||
        !shot_version.has_version() ||
        shot_version.version_id != shot_version_id) {
        return Status::failed_precondition(
            "shot delivery formal object shot version refs do not match identity fields",
            std::string(kObjectModelDomain));
    }
    if (!shot_version_identity.same_identity(shot_version)) {
        return Status::failed_precondition(
            "shot delivery formal object shot version refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (composition.object_id != composition_id || composition.has_version()) {
        return Status::failed_precondition(
            "shot delivery formal object composition ref must target the versionless composition",
            std::string(kObjectModelDomain));
    }
    if (composition_version.object_id != composition_id ||
        !composition_version.has_version() ||
        composition_version.version_id != composition_version_id) {
        return Status::failed_precondition(
            "shot delivery formal object composition version ref must target the selected exact composition version",
            std::string(kObjectModelDomain));
    }
    if (!composition.same_identity(composition_version)) {
        return Status::failed_precondition(
            "shot delivery formal object composition refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(shot_version_identity) ||
        !approval.exact_object.matches_exact(shot_version)) {
        return Status::failed_precondition(
            "shot delivery formal object approval projection must target the selected shot version refs",
            std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> CompositionVersionFormalObject::validate() const {
    if (composition_id.is_nil() || composition_version_id.is_nil()) {
        return Status::invalid_argument("composition version formal object ids cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_version_boundary(version, "composition version"));
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());
    HOLA_TRY(validate_graph_document_pair(graph_document, graph_document_version));
    if (name.empty() || width <= 0 || height <= 0 || frame_rate <= Rational() ||
        duration <= Rational()) {
        return Status::invalid_argument(
            "composition version formal object has invalid core properties",
            std::string(kObjectModelDomain));
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition(
            "composition version formal object has invalid kinds",
            std::string(kObjectModelDomain));
    }
    if (composition.has_version()) {
        return Status::failed_precondition(
            "composition version formal object identity ref cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!composition_version.has_version()) {
        return Status::failed_precondition(
            "composition version formal object exact-version ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!composition.same_identity(composition_version)) {
        return Status::failed_precondition(
            "composition version formal object refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (version.lineage_id != composition_id || version.version_id != composition_version_id ||
        parent_composition_version_id != version.parent_version_id) {
        return Status::failed_precondition(
            "composition version formal object version boundary does not match ids",
            std::string(kObjectModelDomain));
    }
    if (composition.object_id != composition_id ||
        composition_version.object_id != composition_id ||
        composition_version.version_id != composition_version_id) {
        return Status::failed_precondition(
            "composition version formal object refs do not match composition ids",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(composition) ||
        !approval.exact_object.matches_exact(composition_version)) {
        return Status::failed_precondition(
            "composition version formal object approval projection must target the selected composition refs",
            std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_unique_ids(nested_composition_link_ids,
                                 "composition version nested composition link",
                                 kObjectModelDomain));
    HOLA_TRY(validate_unique_ids(parent_composition_ids,
                                 "composition version parent composition",
                                 kObjectModelDomain));
    HOLA_TRY(validate_unique_ids(child_composition_ids,
                                 "composition version child composition",
                                 kObjectModelDomain));
    HOLA_TRY(validate_unique_ids(shot_ids,
                                 "composition version shot",
                                 kObjectModelDomain));
    std::vector<StableId> delivery_shot_ids;
    delivery_shot_ids.reserve(shot_deliveries.size());
    for (const auto& delivery_formal : shot_deliveries) {
        HOLA_TRY(delivery_formal.validate());
        if (!delivery_formal.composition.matches(composition) ||
            !delivery_formal.composition_version.matches_exact(composition_version)) {
            return Status::failed_precondition(
                "composition version formal object embedded shot deliveries must target the selected composition version",
                std::string(kObjectModelDomain));
        }
        if (!contains_id(shot_ids, delivery_formal.shot_id)) {
            return Status::failed_precondition(
                "composition version formal object embedded shot deliveries must be backed by a shot relationship",
                std::string(kObjectModelDomain));
        }
        if (contains_id(delivery_shot_ids, delivery_formal.shot_id)) {
            return Status(StatusCode::AlreadyExists,
                          "composition version formal object embedded shot deliveries must be unique per shot identity",
                          std::string(kObjectModelDomain));
        }
        delivery_shot_ids.push_back(delivery_formal.shot_id);
    }
    if (current == archived) {
        return Status::failed_precondition(
            "composition version formal object must be either current or archived",
            std::string(kObjectModelDomain));
    }
    if (parent_composition_version_id.is_nil()) {
        if (!version.is_initial_revision()) {
            return Status::failed_precondition(
                "root composition version formal object must be an initial revision",
                std::string(kObjectModelDomain));
        }
    } else if (version.is_initial_revision()) {
        return Status::failed_precondition(
            "non-root composition version formal object cannot be an initial revision",
            std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> ShotContainerVersionFormalObject::validate() const {
    if (shot_id.is_nil() || shot_container_version_id.is_nil() || shot_version_lineage_id.is_nil()) {
        return Status::invalid_argument("shot container version formal object ids cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_version_boundary(version, "shot container version"));
    HOLA_TRY(shot.validate());
    HOLA_TRY(shot_container_version.validate());
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (!is_formal_shot_ref(shot) ||
        !is_exact_shot_container_ref(shot_container_version)) {
        return Status::failed_precondition(
            "shot container version formal object has invalid kinds",
            std::string(kObjectModelDomain));
    }
    if (shot.has_version()) {
        return Status::failed_precondition(
            "shot container version formal object shot identity cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (version.lineage_id != shot_id || version.version_id != shot_container_version_id) {
        return Status::failed_precondition(
            "shot container version formal object version boundary does not match ids",
            std::string(kObjectModelDomain));
    }
    if (shot.object_id != shot_id || shot_container_version.object_id != shot_id) {
        return Status::failed_precondition(
            "shot container version formal object refs do not match shot ids",
            std::string(kObjectModelDomain));
    }
    if (!shot_container_version.has_version() ||
        !shot.same_identity(shot_container_version) ||
        shot_container_version.version_id != shot_container_version_id ||
        shot_container_version.version_id != version.version_id) {
        return Status::failed_precondition(
            "shot container version formal object exact-version ref does not match shot container version id",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(shot) ||
        !approval.exact_object.matches_exact(shot_container_version)) {
        return Status::failed_precondition(
            "shot container version formal object approval projection must target the selected shot refs",
            std::string(kObjectModelDomain));
    }
    if (current == archived) {
        return Status::failed_precondition(
            "shot container version formal object must be either current or archived",
            std::string(kObjectModelDomain));
    }

    std::unordered_map<StableId, const ShotVersionFormalObject*, StableIdHash>
        embedded_versions_by_id;
    embedded_versions_by_id.reserve(shot_versions.size());
    const ShotVersionFormalObject* head_formal = nullptr;
    const ShotVersionFormalObject* current_formal = nullptr;
    const ShotVersionFormalObject* delivery_formal = nullptr;
    i32 current_formal_matches = 0;
    i32 delivery_formal_matches = 0;
    bool has_active_formal_version = false;
    auto validate_selected_composition_binding =
        [](const ShotVersionFormalObject& shot_version_formal,
           std::string_view label) -> Result<void> {
        if (shot_version_formal.composition.has_version()) {
            return Status::failed_precondition(
                std::string(label) +
                    " shot container version formal object composition identity cannot carry an exact version",
                std::string(kObjectModelDomain));
        }
        if (!shot_version_formal.composition_version.has_version()) {
            return Status::failed_precondition(
                std::string(label) +
                    " shot container version formal object composition version must carry an exact version id",
                std::string(kObjectModelDomain));
        }
        if (!shot_version_formal.composition.same_identity(
                shot_version_formal.composition_version)) {
            return Status::failed_precondition(
                std::string(label) +
                    " shot container version formal object composition refs must share the same identity",
                std::string(kObjectModelDomain));
        }
        return {};
    };

    for (const auto& shot_version_formal : shot_versions) {
        HOLA_TRY(shot_version_formal.validate());
        if (shot_version_formal.shot_id != shot_id ||
            shot_version_formal.shot_container_version_id != shot_container_version_id ||
            shot_version_formal.shot_version_lineage_id != shot_version_lineage_id) {
            return Status::failed_precondition(
                "shot container version formal object contains a version from another shot container",
                std::string(kObjectModelDomain));
        }
        if (!shot_version_formal.shot.same_identity(shot) ||
            !shot_version_formal.shot_container_version.matches_exact(shot_container_version)) {
            return Status::failed_precondition(
                "shot container version formal object contains a version with a mismatched shot container exact-version ref",
                std::string(kObjectModelDomain));
        }
        const auto [embedded_it, inserted] =
            embedded_versions_by_id.emplace(shot_version_formal.shot_version_id,
                                            &shot_version_formal);
        (void)embedded_it;
        if (!inserted) {
            return Status::failed_precondition(
                "shot container version formal object contains duplicate shot version ids that make ancestry ambiguous",
                std::string(kObjectModelDomain));
        }
        const bool matches_head = shot_version_formal.shot_version_id == head_version_id;
        const bool matches_current = shot_version_formal.shot_version_id == current_version_id;
        const bool matches_delivery = shot_version_formal.shot_version_id == delivery_version_id;
        if (!shot_version_formal.retired) {
            has_active_formal_version = true;
        }
        if (matches_head) {
            if (head_formal != nullptr) {
                return Status::failed_precondition(
                    "head shot version id resolves to multiple formal shot versions",
                    std::string(kObjectModelDomain));
            }
            head_formal = &shot_version_formal;
        }
        if (matches_current) {
            if (current_formal != nullptr) {
                return Status::failed_precondition(
                    "current shot version id resolves to multiple formal shot versions",
                    std::string(kObjectModelDomain));
            }
            current_formal = &shot_version_formal;
        }
        if (matches_delivery) {
            if (delivery_formal != nullptr) {
                return Status::failed_precondition(
                    "delivery shot version id resolves to multiple formal shot versions",
                    std::string(kObjectModelDomain));
            }
            delivery_formal = &shot_version_formal;
        }
        if (shot_version_formal.current) {
            ++current_formal_matches;
            if (!matches_current) {
                return Status::failed_precondition(
                    "shot container version formal object contains a non-selected current shot version",
                    std::string(kObjectModelDomain));
            }
        }
        if (shot_version_formal.delivery_candidate) {
            ++delivery_formal_matches;
            if (!matches_delivery) {
                return Status::failed_precondition(
                    "shot container version formal object contains a non-selected delivery shot version",
                    std::string(kObjectModelDomain));
            }
        }
    }

    if (head_version_id.is_nil()) {
        if (head_formal != nullptr || has_active_formal_version) {
            return Status::failed_precondition(
                "head shot version id must be populated when active formal shot versions exist",
                std::string(kObjectModelDomain));
        }
    } else if (head_formal == nullptr || head_formal->retired) {
        return Status::failed_precondition(
            "head shot version id must resolve to an active formal shot version",
            std::string(kObjectModelDomain));
    }

    if (current_version_id.is_nil()) {
        if (has_active_formal_version) {
            return Status::failed_precondition(
                "active shot versions require a current shot version id",
                std::string(kObjectModelDomain));
        }
        if (current_formal_matches != 0) {
            return Status::failed_precondition(
                "shot container version formal object cannot expose a current shot version without a current version id",
                std::string(kObjectModelDomain));
        }
    } else {
        if (current_formal == nullptr) {
            return Status::failed_precondition(
                "current shot version id does not resolve to a formal shot version",
                std::string(kObjectModelDomain));
        }
        if (!current_formal->current || current_formal_matches != 1) {
            return Status::failed_precondition(
                "current shot version id must resolve to exactly one current formal shot version",
                std::string(kObjectModelDomain));
        }
        if (current_formal->retired) {
            return Status::failed_precondition(
                "current shot version id does not resolve to an active formal shot version",
                std::string(kObjectModelDomain));
        }
        HOLA_TRY(validate_selected_composition_binding(*current_formal, "current"));
    }
    if (delivery_version_id.is_nil()) {
        if (delivery_formal_matches != 0) {
            return Status::failed_precondition(
                "shot container version formal object cannot expose a delivery candidate without a delivery shot version id",
                std::string(kObjectModelDomain));
        }
    } else {
        if (delivery_formal == nullptr) {
            return Status::failed_precondition(
                "delivery shot version id does not resolve to a formal shot version",
                std::string(kObjectModelDomain));
        }
        if (!delivery_formal->delivery_candidate || delivery_formal_matches != 1) {
            return Status::failed_precondition(
                "delivery shot version id must resolve to exactly one delivery candidate formal shot version",
                std::string(kObjectModelDomain));
        }
        HOLA_TRY(validate_selected_composition_binding(*delivery_formal, "delivery"));
    }

    for (const auto& shot_version_formal : shot_versions) {
        if (shot_version_formal.parent_shot_version_id.is_nil()) {
            if (!shot_version_formal.version.is_initial_revision()) {
                return Status::failed_precondition(
                    "shot container version formal object embedded root shot version must be an initial revision",
                    std::string(kObjectModelDomain));
            }
            continue;
        }

        const auto parent = embedded_versions_by_id.find(shot_version_formal.parent_shot_version_id);
        if (parent == embedded_versions_by_id.end()) {
            return Status::failed_precondition(
                "shot container version formal object embedded shot version parent is missing from the shot history",
                std::string(kObjectModelDomain));
        }
        HOLA_TRY(shot_version_formal.version.validate_successor(parent->second->version));
    }

    return {};
}

Result<void> ShotContainerFormalObject::validate() const {
    if (shot_id.is_nil() || shot_container_version_id.is_nil() || shot_version_lineage_id.is_nil()) {
        return Status::invalid_argument("shot container formal object ids cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_version_boundary(version, "shot container"));
    HOLA_TRY(shot.validate());
    HOLA_TRY(shot_container_version.validate());
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (!is_formal_shot_ref(shot) ||
        !is_exact_shot_container_ref(shot_container_version)) {
        return Status::failed_precondition("shot container formal object has invalid kinds",
                                           std::string(kObjectModelDomain));
    }
    if (shot.has_version()) {
        return Status::failed_precondition(
            "shot container formal object shot identity cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (version.lineage_id != shot_id || version.version_id != shot_container_version_id) {
        return Status::failed_precondition(
            "shot container formal object version boundary does not match ids",
            std::string(kObjectModelDomain));
    }
    if (shot.object_id != shot_id || shot_container_version.object_id != shot_id) {
        return Status::failed_precondition(
            "shot container formal object refs do not match shot ids",
            std::string(kObjectModelDomain));
    }
    if (!shot_container_version.has_version() ||
        !shot.same_identity(shot_container_version) ||
        shot_container_version.version_id != shot_container_version_id ||
        shot_container_version.version_id != version.version_id) {
        return Status::failed_precondition(
            "shot container formal object exact-version ref does not match shot container version id",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(shot) ||
        !approval.exact_object.matches_exact(shot_container_version)) {
        return Status::failed_precondition(
            "shot container formal object approval projection must target the selected shot refs",
            std::string(kObjectModelDomain));
    }
    for (const auto& archived : archived_container_versions) {
        HOLA_TRY(validate_version_boundary(archived, "archived shot container"));
        if (archived.lineage_id != shot_id) {
            return Status::failed_precondition(
                "archived shot container versions must share the shot lineage id",
                std::string(kObjectModelDomain));
        }
        if (archived.version_id == shot_container_version_id) {
            return Status::failed_precondition(
                "archived shot container versions cannot include the selected shot container version",
                std::string(kObjectModelDomain));
        }
    }
    HOLA_TRY(validate_unique_version_boundaries(archived_container_versions,
                                                "archived shot container",
                                                kObjectModelDomain));
    if (container_versions.empty()) {
        return Status::failed_precondition(
            "shot container formal object must expose shot container version history",
            std::string(kObjectModelDomain));
    }
    std::unordered_map<StableId, const ShotContainerVersionFormalObject*, StableIdHash>
        container_versions_by_id;
    container_versions_by_id.reserve(container_versions.size());
    std::vector<StableId> expected_archived_container_version_ids;
    expected_archived_container_version_ids.reserve(container_versions.size());
    const ShotContainerVersionFormalObject* selected_container_version_formal = nullptr;
    const ShotContainerVersionFormalObject* current_container_version_formal = nullptr;
    for (const auto& container_version_formal : container_versions) {
        HOLA_TRY(container_version_formal.validate());
        const auto [container_it, inserted] =
            container_versions_by_id.emplace(container_version_formal.shot_container_version_id,
                                             &container_version_formal);
        (void)container_it;
        if (!inserted) {
            return Status::failed_precondition(
                "shot container formal object contains duplicate shot container version ids",
                std::string(kObjectModelDomain));
        }
        if (container_version_formal.shot_id != shot_id ||
            container_version_formal.shot_version_lineage_id != shot_version_lineage_id ||
            !same_ref(container_version_formal.shot, shot)) {
            return Status::failed_precondition(
                "shot container formal object embedded container versions must target this shot identity",
                std::string(kObjectModelDomain));
        }
        if (container_version_formal.shot_container_version_id == shot_container_version_id) {
            if (selected_container_version_formal != nullptr) {
                return Status::failed_precondition(
                    "shot container formal object must resolve exactly one selected embedded shot container version",
                    std::string(kObjectModelDomain));
            }
            if (!container_version_formal.shot_container_version.matches_exact(
                    shot_container_version)) {
                return Status::failed_precondition(
                    "shot container formal object selected embedded shot container version must match the selected exact-version ref",
                    std::string(kObjectModelDomain));
            }
            selected_container_version_formal = &container_version_formal;
        }
        if (container_version_formal.current) {
            if (current_container_version_formal != nullptr) {
                return Status::failed_precondition(
                    "shot container formal object must expose exactly one current embedded shot container version",
                    std::string(kObjectModelDomain));
            }
            current_container_version_formal = &container_version_formal;
        }
        if (container_version_formal.archived &&
            container_version_formal.shot_container_version_id != shot_container_version_id) {
            append_unique_id(expected_archived_container_version_ids,
                             container_version_formal.shot_container_version_id);
        }
    }
    if (selected_container_version_formal == nullptr) {
        return Status::failed_precondition(
            "shot container formal object selected shot container version must resolve to an embedded version",
            std::string(kObjectModelDomain));
    }
    if (current_container_version_formal == nullptr || current_container_version_formal->archived) {
        return Status::failed_precondition(
            "shot container formal object must expose exactly one live current embedded shot container version",
            std::string(kObjectModelDomain));
    }
    if (!same_version_boundary(selected_container_version_formal->version, version) ||
        selected_container_version_formal->shot_code != shot_code ||
        selected_container_version_formal->description != description ||
        selected_container_version_formal->head_version_id != head_version_id ||
        selected_container_version_formal->current_version_id != current_version_id ||
        selected_container_version_formal->delivery_version_id != delivery_version_id ||
        !same_route(selected_container_version_formal->lifecycle_route, lifecycle_route) ||
        !same_approval_projection(selected_container_version_formal->approval, approval)) {
        return Status::failed_precondition(
            "shot container formal object selected snapshot fields must mirror the embedded selected shot container version",
            std::string(kObjectModelDomain));
    }
    std::vector<StableId> archived_container_version_ids;
    archived_container_version_ids.reserve(archived_container_versions.size());
    for (const auto& archived : archived_container_versions) {
        append_unique_id(archived_container_version_ids, archived.version_id);
    }
    if (!same_id_set(archived_container_version_ids, expected_archived_container_version_ids)) {
        return Status::failed_precondition(
            "shot container formal object archived version boundaries must mirror embedded archived shot container versions",
            std::string(kObjectModelDomain));
    }
    std::unordered_map<StableId, const ShotVersionFormalObject*, StableIdHash>
        embedded_versions_by_id;
    embedded_versions_by_id.reserve(versions.size());
    const ShotVersionFormalObject* head_formal = nullptr;
    const ShotVersionFormalObject* current_formal = nullptr;
    const ShotVersionFormalObject* delivery_formal = nullptr;
    i32 current_formal_matches = 0;
    i32 delivery_formal_matches = 0;
    bool has_active_formal_version = false;
    auto resolves_container_version_anchor =
        [&](const StableId& container_version_id) -> bool {
        return container_versions_by_id.find(container_version_id) != container_versions_by_id.end();
    };
    auto validate_selected_composition_binding =
        [](const ShotVersionFormalObject& shot_version_formal,
           std::string_view label) -> Result<void> {
        if (shot_version_formal.composition.has_version()) {
            return Status::failed_precondition(
                std::string(label) +
                    " shot version formal object composition identity cannot carry an exact version",
                std::string(kObjectModelDomain));
        }
        if (!shot_version_formal.composition_version.has_version()) {
            return Status::failed_precondition(
                std::string(label) +
                    " shot version formal object composition version must carry an exact version id",
                std::string(kObjectModelDomain));
        }
        if (!shot_version_formal.composition.same_identity(
                shot_version_formal.composition_version)) {
            return Status::failed_precondition(
                std::string(label) +
                    " shot version formal object composition refs must share the same identity",
                std::string(kObjectModelDomain));
        }
        return {};
    };
    for (const auto& shot_version_formal : versions) {
        HOLA_TRY(shot_version_formal.validate());
        if (shot_version_formal.shot_id != shot_id ||
            shot_version_formal.shot_container_version_id != shot_container_version_id ||
            shot_version_formal.shot_version_lineage_id != shot_version_lineage_id) {
            return Status::failed_precondition(
                "shot container formal object contains a version from another shot container",
                std::string(kObjectModelDomain));
        }
        if (!shot_version_formal.shot.same_identity(shot) ||
            !shot_version_formal.shot_container_version.matches_exact(shot_container_version)) {
            return Status::failed_precondition(
                "shot container formal object contains a version with a mismatched shot container exact-version ref",
                std::string(kObjectModelDomain));
        }
        if (!resolves_container_version_anchor(
                shot_version_formal.introduced_in_container_version_id)) {
            return Status::failed_precondition(
                "shot container formal object shot version introduced container version id does not resolve to the selected or archived container versions",
                std::string(kObjectModelDomain));
        }
        if (!shot_version_formal.retired_in_container_version_id.is_nil() &&
            !resolves_container_version_anchor(
                shot_version_formal.retired_in_container_version_id)) {
            return Status::failed_precondition(
                "shot container formal object shot version retired container version id does not resolve to the selected or archived container versions",
                std::string(kObjectModelDomain));
        }
        const auto [embedded_it, inserted] =
            embedded_versions_by_id.emplace(shot_version_formal.shot_version_id,
                                            &shot_version_formal);
        (void)embedded_it;
        if (!inserted) {
            return Status::failed_precondition(
                "shot container formal object contains duplicate shot version ids that make ancestry ambiguous",
                std::string(kObjectModelDomain));
        }
        const bool matches_head = shot_version_formal.shot_version_id == head_version_id;
        const bool matches_current = shot_version_formal.shot_version_id == current_version_id;
        const bool matches_delivery = shot_version_formal.shot_version_id == delivery_version_id;
        if (!shot_version_formal.retired) {
            has_active_formal_version = true;
        }
        if (matches_head) {
            if (head_formal != nullptr) {
                return Status::failed_precondition(
                    "head shot version id resolves to multiple formal shot versions",
                    std::string(kObjectModelDomain));
            }
            head_formal = &shot_version_formal;
        }
        if (matches_current) {
            if (current_formal != nullptr) {
                return Status::failed_precondition(
                    "current shot version id resolves to multiple formal shot versions",
                    std::string(kObjectModelDomain));
            }
            current_formal = &shot_version_formal;
        }
        if (matches_delivery) {
            if (delivery_formal != nullptr) {
                return Status::failed_precondition(
                    "delivery shot version id resolves to multiple formal shot versions",
                    std::string(kObjectModelDomain));
            }
            delivery_formal = &shot_version_formal;
        }
        if (shot_version_formal.current) {
            ++current_formal_matches;
            if (!matches_current) {
                return Status::failed_precondition(
                    "shot container formal object contains a non-selected current shot version",
                    std::string(kObjectModelDomain));
            }
        }
        if (shot_version_formal.delivery_candidate) {
            ++delivery_formal_matches;
            if (!matches_delivery) {
                return Status::failed_precondition(
                    "shot container formal object contains a non-selected delivery candidate",
                    std::string(kObjectModelDomain));
            }
        }
    }
    for (const auto& shot_version_formal : versions) {
        if (shot_version_formal.parent_shot_version_id.is_nil()) {
            if (!shot_version_formal.version.is_initial_revision()) {
                return Status::failed_precondition(
                    "shot container formal object root shot version must keep a nil parent shot version id and an initial revision boundary",
                    std::string(kObjectModelDomain));
            }
            continue;
        }

        const auto parent_it = embedded_versions_by_id.find(shot_version_formal.parent_shot_version_id);
        if (parent_it == embedded_versions_by_id.end()) {
            return Status::failed_precondition(
                "shot container formal object shot version parent shot version id does not resolve to another embedded formal shot version",
                std::string(kObjectModelDomain));
        }

        const auto successor_status =
            shot_version_formal.version.validate_successor(parent_it->second->version);
        if (!successor_status.ok()) {
            return Status::failed_precondition(
                "shot container formal object shot version boundary is not a valid successor of its embedded parent: " +
                    successor_status.error().message(),
                std::string(kObjectModelDomain));
        }
    }
    if (head_version_id.is_nil()) {
        if (has_active_formal_version) {
            return Status::failed_precondition(
                "active shot versions require a head shot version id",
                std::string(kObjectModelDomain));
        }
    } else {
        if (head_formal == nullptr) {
            return Status::failed_precondition(
                "head shot version id does not resolve to a formal shot version",
                std::string(kObjectModelDomain));
        }
        if (head_formal->retired) {
            return Status::failed_precondition(
                "head shot version id does not resolve to an active formal shot version",
                std::string(kObjectModelDomain));
        }
    }
    if (current_version_id.is_nil()) {
        if (has_active_formal_version) {
            return Status::failed_precondition(
                "active shot versions require a current shot version id",
                std::string(kObjectModelDomain));
        }
        if (current_formal_matches != 0) {
            return Status::failed_precondition(
                "shot container formal object cannot expose a current flag without a current shot version id",
                std::string(kObjectModelDomain));
        }
    } else {
        if (current_formal == nullptr) {
            return Status::failed_precondition(
                "current shot version id does not resolve to a formal shot version",
                std::string(kObjectModelDomain));
        }
        if (current_formal->retired) {
            return Status::failed_precondition(
                "current shot version id does not resolve to an active formal shot version",
                std::string(kObjectModelDomain));
        }
        if (!current_formal->current || current_formal_matches != 1) {
            return Status::failed_precondition(
                "current shot version id must resolve to exactly one current formal shot version",
                std::string(kObjectModelDomain));
        }
        HOLA_TRY(validate_selected_composition_binding(*current_formal, "current"));
    }
    if (delivery_version_id.is_nil()) {
        if (delivery_formal_matches != 0) {
            return Status::failed_precondition(
                "shot container formal object cannot expose a delivery candidate without a delivery shot version id",
                std::string(kObjectModelDomain));
        }
    } else {
        if (delivery_formal == nullptr) {
            return Status::failed_precondition(
                "delivery shot version id does not resolve to a formal shot version",
                std::string(kObjectModelDomain));
        }
        if (!delivery_formal->delivery_candidate || delivery_formal_matches != 1) {
            return Status::failed_precondition(
                "delivery shot version id must resolve to exactly one delivery candidate formal shot version",
                std::string(kObjectModelDomain));
        }
        HOLA_TRY(validate_selected_composition_binding(*delivery_formal, "delivery"));
    }
    if (selected_container_version_formal->shot_versions.size() != versions.size()) {
        return Status::failed_precondition(
            "shot container formal object embedded selected shot container version must mirror the selected shot version projection list",
            std::string(kObjectModelDomain));
    }
    for (const auto& shot_version_formal : versions) {
        const auto selected_it = std::find_if(
            selected_container_version_formal->shot_versions.begin(),
            selected_container_version_formal->shot_versions.end(),
            [&](const ShotVersionFormalObject& selected_embedded_shot_version) {
                return selected_embedded_shot_version.shot_version_id ==
                       shot_version_formal.shot_version_id;
            });
        if (selected_it == selected_container_version_formal->shot_versions.end() ||
            !same_shot_version_formal(shot_version_formal, *selected_it)) {
            return Status::failed_precondition(
                "shot container formal object selected shot version projections must mirror the embedded selected shot container version",
                std::string(kObjectModelDomain));
        }
    }
    return {};
}

bool CompositingGovernanceSubject::has_attached_ticket(const StableId& ticket_id) const {
    return approval.has_attached_ticket(ticket_id);
}

const CompositingApprovalBinding* CompositingGovernanceSubject::latest_binding() const {
    return approval.latest_binding();
}

Result<void> CompositingGovernanceSubject::validate() const {
    HOLA_TRY(formal_object.validate());
    HOLA_TRY(exact_object.validate());
    HOLA_TRY(validate_version_boundary(version, "governance subject"));
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (formal_object.kind != exact_object.kind) {
        return Status::failed_precondition(
            "governance subject formal and exact refs must share the same object kind",
            std::string(kObjectModelDomain));
    }
    switch (formal_object.kind) {
    case node::ObjectKind::Composition:
    case node::ObjectKind::CompositionRoundtrip:
    case node::ObjectKind::NestedComposition:
    case node::ObjectKind::ShotContainer:
    case node::ObjectKind::ShotVersion:
        break;
    default:
        return Status::failed_precondition(
            "governance subject kind must be composition, roundtrip, nested composition, shot container, or shot version",
            std::string(kObjectModelDomain));
    }
    if (formal_object.kind == node::ObjectKind::ShotContainer &&
        (!is_formal_shot_ref(formal_object) ||
         !is_exact_shot_container_ref(exact_object))) {
        return Status::failed_precondition(
            "governance subject shot refs must expose the shot identity and exact shot container version contracts",
            std::string(kObjectModelDomain));
    }
    if (formal_object.has_version()) {
        return Status::failed_precondition(
            "governance subject formal ref cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!exact_object.has_version()) {
        return Status::failed_precondition(
            "governance subject exact ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!formal_object.same_identity(exact_object)) {
        return Status::failed_precondition(
            "governance subject refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (formal_object.object_id != version.lineage_id ||
        exact_object.object_id != version.lineage_id ||
        exact_object.version_id != version.version_id) {
        return Status::failed_precondition(
            "governance subject refs must match the selected version boundary",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(formal_object) ||
        !approval.exact_object.matches_exact(exact_object)) {
        return Status::failed_precondition(
            "governance subject approval projection must target the selected formal and exact refs",
            std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> CompositionFormalObject::validate() const {
    if (composition_id.is_nil() || composition_version_id.is_nil() ||
        current_version_id.is_nil()) {
        return Status::invalid_argument("composition formal object ids cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    HOLA_TRY(validate_version_boundary(version, "composition"));
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());
    HOLA_TRY(validate_graph_document_pair(graph_document, graph_document_version));
    if (name.empty() || width <= 0 || height <= 0 || frame_rate <= Rational() ||
        duration <= Rational()) {
        return Status::invalid_argument("composition formal object has invalid core properties",
                                        std::string(kObjectModelDomain));
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(approval.validate());
    if (composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition("composition formal object has invalid kinds",
                                           std::string(kObjectModelDomain));
    }
    if (composition.has_version()) {
        return Status::failed_precondition(
            "composition formal object identity ref cannot carry an exact version",
            std::string(kObjectModelDomain));
    }
    if (!composition_version.has_version()) {
        return Status::failed_precondition(
            "composition formal object exact-version ref must carry a version id",
            std::string(kObjectModelDomain));
    }
    if (!composition.same_identity(composition_version)) {
        return Status::failed_precondition(
            "composition formal object refs must share the same identity",
            std::string(kObjectModelDomain));
    }
    if (version.lineage_id != composition_id || version.version_id != composition_version_id) {
        return Status::failed_precondition(
            "composition formal object version boundary does not match ids",
            std::string(kObjectModelDomain));
    }
    if (composition.object_id != composition_id || composition_version.object_id != composition_id ||
        composition_version.version_id != composition_version_id) {
        return Status::failed_precondition(
            "composition formal object refs do not match composition ids",
            std::string(kObjectModelDomain));
    }
    if (!approval.formal_object.matches(composition) ||
        !approval.exact_object.matches_exact(composition_version)) {
        return Status::failed_precondition(
            "composition formal object approval projection must target the selected composition refs",
            std::string(kObjectModelDomain));
    }
    for (const auto& archived : archived_versions) {
        HOLA_TRY(validate_version_boundary(archived, "archived composition"));
        if (archived.lineage_id != composition_id) {
            return Status::failed_precondition(
                "archived composition versions must share the composition lineage id",
                std::string(kObjectModelDomain));
        }
        if (archived.version_id == composition_version_id) {
            return Status::failed_precondition(
                "archived composition versions cannot include the selected composition version",
                std::string(kObjectModelDomain));
        }
    }
    HOLA_TRY(validate_unique_version_boundaries(archived_versions,
                                               "archived composition",
                                               kObjectModelDomain));
    if (sequence_roundtrip.has_value()) {
        HOLA_TRY(sequence_roundtrip->validate());
        if (!sequence_roundtrip->composition.matches(composition) ||
            !sequence_roundtrip->composition_version.matches_exact(composition_version)) {
            return Status::failed_precondition(
                "composition formal object sequence roundtrip must target the selected composition version",
                std::string(kObjectModelDomain));
        }
    }
    std::vector<StableId> expected_child_composition_ids;
    expected_child_composition_ids.reserve(nested_compositions.size());
    for (const auto& nested : nested_compositions) {
        HOLA_TRY(nested.validate());
        if (!nested.parent_composition.matches(composition) ||
            !nested.parent_composition_version.matches_exact(composition_version)) {
            return Status::failed_precondition(
                "composition formal object nested children must point back to the selected composition version",
                std::string(kObjectModelDomain));
        }
        if (nested.child_composition.is_internal()) {
            append_unique_id(expected_child_composition_ids, nested.child_composition.object_id);
        }
    }
    std::vector<StableId> expected_parent_composition_ids;
    expected_parent_composition_ids.reserve(parent_nested_compositions.size());
    for (const auto& nested : parent_nested_compositions) {
        HOLA_TRY(nested.validate());
        if (!nested.child_composition.matches(composition)) {
            return Status::failed_precondition(
                "composition formal object parent nested links must target this composition identity",
                std::string(kObjectModelDomain));
        }
        append_unique_id(expected_parent_composition_ids, nested.parent_composition.object_id);
    }
    HOLA_TRY(validate_unique_ids(parent_composition_ids,
                                 "parent composition",
                                 kObjectModelDomain));
    HOLA_TRY(validate_unique_ids(child_composition_ids,
                                 "child composition",
                                 kObjectModelDomain));
    HOLA_TRY(validate_unique_ids(shot_ids,
                                 "shot",
                                 kObjectModelDomain));
    if (!same_id_set(parent_composition_ids, expected_parent_composition_ids)) {
        return Status::failed_precondition(
            "composition formal object parent composition ids must mirror embedded parent nesting links",
            std::string(kObjectModelDomain));
    }
    if (!same_id_set(child_composition_ids, expected_child_composition_ids)) {
        return Status::failed_precondition(
            "composition formal object child composition ids must mirror embedded nested composition children",
            std::string(kObjectModelDomain));
    }
    std::vector<StableId> expected_shot_ids;
    expected_shot_ids.reserve(shot_versions.size());
    for (const auto& shot_version_formal : shot_versions) {
        HOLA_TRY(shot_version_formal.validate());
        if (!shot_version_formal.composition.matches(composition)) {
            return Status::failed_precondition(
                "composition formal object embedded shot versions must target this composition identity",
                std::string(kObjectModelDomain));
        }
        append_unique_id(expected_shot_ids, shot_version_formal.shot_id);
    }
    if (!same_id_set(shot_ids, expected_shot_ids)) {
        return Status::failed_precondition(
            "composition formal object shot ids must mirror embedded shot version relationships",
            std::string(kObjectModelDomain));
    }

    std::vector<StableId> delivery_shot_ids;
    delivery_shot_ids.reserve(shot_deliveries.size());
    for (const auto& delivery_formal : shot_deliveries) {
        HOLA_TRY(delivery_formal.validate());
        if (!delivery_formal.composition.matches(composition) ||
            !delivery_formal.composition_version.matches_exact(composition_version)) {
            return Status::failed_precondition(
                "composition formal object embedded shot deliveries must target the selected composition version",
                std::string(kObjectModelDomain));
        }
        if (!contains_id(shot_ids, delivery_formal.shot_id)) {
            return Status::failed_precondition(
                "composition formal object embedded shot deliveries must be backed by a shot relationship",
                std::string(kObjectModelDomain));
        }
        if (contains_id(delivery_shot_ids, delivery_formal.shot_id)) {
            return Status(StatusCode::AlreadyExists,
                          "composition formal object embedded shot deliveries must be unique per shot identity",
                          std::string(kObjectModelDomain));
        }
        delivery_shot_ids.push_back(delivery_formal.shot_id);
    }
    if (versions.empty()) {
        return Status::failed_precondition(
            "composition formal object must expose at least one composition version",
            std::string(kObjectModelDomain));
    }
    std::unordered_map<StableId, const CompositionVersionFormalObject*, StableIdHash>
        embedded_versions_by_id;
    embedded_versions_by_id.reserve(versions.size());
    const CompositionVersionFormalObject* selected_version_formal = nullptr;
    const CompositionVersionFormalObject* current_version_formal = nullptr;
    std::vector<StableId> expected_archived_version_ids;
    expected_archived_version_ids.reserve(versions.size());
    for (const auto& version_formal : versions) {
        HOLA_TRY(version_formal.validate());
        const auto [version_it, inserted] =
            embedded_versions_by_id.emplace(version_formal.composition_version_id,
                                            &version_formal);
        (void)version_it;
        if (!inserted) {
            return Status::failed_precondition(
                "composition formal object contains duplicate composition version ids",
                std::string(kObjectModelDomain));
        }
        if (version_formal.composition_id != composition_id ||
            !version_formal.composition.matches(composition)) {
            return Status::failed_precondition(
                "composition formal object embedded versions must target this composition identity",
                std::string(kObjectModelDomain));
        }
        if (version_formal.composition_version_id == composition_version_id) {
            if (selected_version_formal != nullptr) {
                return Status::failed_precondition(
                    "composition formal object must resolve exactly one selected embedded composition version",
                    std::string(kObjectModelDomain));
            }
            if (!version_formal.composition_version.matches_exact(composition_version)) {
                return Status::failed_precondition(
                    "composition formal object selected embedded composition version must match the selected exact-version ref",
                    std::string(kObjectModelDomain));
            }
            selected_version_formal = &version_formal;
        }
        if (version_formal.current) {
            if (current_version_formal != nullptr) {
                return Status::failed_precondition(
                    "composition formal object must expose exactly one current embedded composition version",
                    std::string(kObjectModelDomain));
            }
            current_version_formal = &version_formal;
        }
        if (version_formal.archived &&
            version_formal.composition_version_id != composition_version_id) {
            append_unique_id(expected_archived_version_ids,
                             version_formal.composition_version_id);
        }
    }
    if (selected_version_formal == nullptr) {
        return Status::failed_precondition(
            "composition formal object selected composition version must resolve to an embedded version",
            std::string(kObjectModelDomain));
    }
    if (!same_shot_delivery_formal_set(selected_version_formal->shot_deliveries,
                                       shot_deliveries)) {
        return Status::failed_precondition(
            "composition formal object selected embedded version shot deliveries must mirror the selected composition projection",
            std::string(kObjectModelDomain));
    }
    if (current_version_formal == nullptr ||
        current_version_formal->composition_version_id != current_version_id) {
        return Status::failed_precondition(
            "composition formal object current version id must resolve to the embedded current composition version",
            std::string(kObjectModelDomain));
    }
    for (const auto& version_formal : versions) {
        if (version_formal.current !=
            (version_formal.composition_version_id == current_version_id)) {
            return Status::failed_precondition(
                "composition formal object embedded current-version flag must match the current version id",
                std::string(kObjectModelDomain));
        }
        if (version_formal.archived == version_formal.current) {
            return Status::failed_precondition(
                "composition formal object embedded versions must be either current or archived",
                std::string(kObjectModelDomain));
        }
        if (version_formal.parent_composition_version_id.is_nil()) {
            if (!version_formal.version.is_initial_revision()) {
                return Status::failed_precondition(
                    "composition formal object embedded root version must be an initial revision",
                    std::string(kObjectModelDomain));
            }
            continue;
        }

        const auto parent = embedded_versions_by_id.find(
            version_formal.parent_composition_version_id);
        if (parent == embedded_versions_by_id.end()) {
            return Status::failed_precondition(
                "composition formal object embedded version parent is missing from the composition history",
                std::string(kObjectModelDomain));
        }
        HOLA_TRY(version_formal.version.validate_successor(parent->second->version));
    }
    std::vector<StableId> archived_version_ids;
    archived_version_ids.reserve(archived_versions.size());
    for (const auto& archived : archived_versions) {
        append_unique_id(archived_version_ids, archived.version_id);
    }
    if (!same_id_set(archived_version_ids, expected_archived_version_ids)) {
        return Status::failed_precondition(
            "composition formal object archived version boundaries must mirror embedded archived composition versions",
            std::string(kObjectModelDomain));
    }
    return {};
}

Result<void> CompositingFormalSnapshot::validate() const {
    std::unordered_map<StableId, const CompositionFormalObject*, StableIdHash> compositions_by_id;
    compositions_by_id.reserve(compositions.size());
    for (const auto& composition : compositions) {
        HOLA_TRY(composition.validate());
        const auto [it, inserted] =
            compositions_by_id.emplace(composition.composition_id, &composition);
        (void)it;
        if (!inserted) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot composition ids must be unique",
                          std::string(kObjectModelDomain));
        }
    }

    std::vector<const CompositionVersionFormalObject*> composition_versions_by_exact_ref;
    composition_versions_by_exact_ref.reserve(composition_versions.size());
    for (const auto& composition_version : composition_versions) {
        HOLA_TRY(composition_version.validate());
        if (!compositions_by_id.contains(composition_version.composition_id)) {
            return Status::failed_precondition(
                "compositing formal snapshot composition version references an unknown composition identity",
                std::string(kObjectModelDomain));
        }
        const auto duplicate = std::find_if(
            composition_versions_by_exact_ref.begin(),
            composition_versions_by_exact_ref.end(),
            [&](const CompositionVersionFormalObject* existing) {
                return existing->composition_version.matches_exact(
                    composition_version.composition_version);
            });
        if (duplicate != composition_versions_by_exact_ref.end()) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot composition version exact refs must be unique",
                          std::string(kObjectModelDomain));
        }
        composition_versions_by_exact_ref.push_back(&composition_version);
    }

    size_t expected_composition_version_count = 0;
    for (const auto& composition : compositions) {
        for (const auto& composition_version : composition.versions) {
            ++expected_composition_version_count;
            const auto found = std::find_if(
                composition_versions_by_exact_ref.begin(),
                composition_versions_by_exact_ref.end(),
                [&](const CompositionVersionFormalObject* top_level_version) {
                    return top_level_version->composition_version.matches_exact(
                        composition_version.composition_version);
                });
            if (found == composition_versions_by_exact_ref.end() ||
                !same_composition_version_formal(**found, composition_version)) {
                return Status::failed_precondition(
                    "compositing formal snapshot top-level composition version collection must mirror embedded composition version histories",
                    std::string(kObjectModelDomain));
            }
        }
    }
    if (expected_composition_version_count != composition_versions.size()) {
        return Status::failed_precondition(
            "compositing formal snapshot top-level composition version collection must mirror embedded composition version histories",
            std::string(kObjectModelDomain));
    }

    std::unordered_map<StableId, const SequenceRoundtripFormalObject*, StableIdHash>
        roundtrips_by_id;
    roundtrips_by_id.reserve(sequence_roundtrips.size());
    for (const auto& roundtrip : sequence_roundtrips) {
        HOLA_TRY(roundtrip.validate());
        const auto [it, inserted] = roundtrips_by_id.emplace(roundtrip.binding_id, &roundtrip);
        (void)it;
        if (!inserted) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot sequence roundtrip binding ids must be unique",
                          std::string(kObjectModelDomain));
        }
        if (roundtrip.composition.is_internal() &&
            !compositions_by_id.contains(roundtrip.composition.object_id)) {
            return Status::failed_precondition(
                "compositing formal snapshot sequence roundtrip references an unknown composition identity",
                std::string(kObjectModelDomain));
        }
    }

    std::unordered_map<StableId, const NestedCompositionFormalObject*, StableIdHash> nested_by_id;
    nested_by_id.reserve(nested_compositions.size());
    for (const auto& nested : nested_compositions) {
        HOLA_TRY(nested.validate());
        const auto [it, inserted] = nested_by_id.emplace(nested.link_id, &nested);
        (void)it;
        if (!inserted) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot nested composition link ids must be unique",
                          std::string(kObjectModelDomain));
        }
        if (nested.parent_composition.is_internal() &&
            !compositions_by_id.contains(nested.parent_composition.object_id)) {
            return Status::failed_precondition(
                "compositing formal snapshot nested composition references an unknown parent composition identity",
                std::string(kObjectModelDomain));
        }
        if (nested.child_composition.is_internal() &&
            !compositions_by_id.contains(nested.child_composition.object_id)) {
            return Status::failed_precondition(
                "compositing formal snapshot nested composition references an unknown child composition identity",
                std::string(kObjectModelDomain));
        }
    }

    std::unordered_map<StableId, const ShotContainerFormalObject*, StableIdHash> shots_by_id;
    shots_by_id.reserve(shots.size());
    for (const auto& shot : shots) {
        HOLA_TRY(shot.validate());
        const auto [it, inserted] = shots_by_id.emplace(shot.shot_id, &shot);
        (void)it;
        if (!inserted) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot shot ids must be unique",
                          std::string(kObjectModelDomain));
        }
        for (const auto& version : shot.versions) {
            if (version.composition.is_internal() &&
                !compositions_by_id.contains(version.composition.object_id)) {
                return Status::failed_precondition(
                    "compositing formal snapshot shot version references an unknown composition identity",
                    std::string(kObjectModelDomain));
            }
        }
    }

    std::vector<const ShotContainerVersionFormalObject*> shot_container_versions_by_exact_ref;
    shot_container_versions_by_exact_ref.reserve(shot_container_versions.size());
    for (const auto& shot_container_version : shot_container_versions) {
        HOLA_TRY(shot_container_version.validate());
        if (!shots_by_id.contains(shot_container_version.shot_id)) {
            return Status::failed_precondition(
                "compositing formal snapshot shot container version references an unknown shot identity",
                std::string(kObjectModelDomain));
        }
        const auto duplicate = std::find_if(
            shot_container_versions_by_exact_ref.begin(),
            shot_container_versions_by_exact_ref.end(),
            [&](const ShotContainerVersionFormalObject* existing) {
                return existing->shot_container_version.matches_exact(
                    shot_container_version.shot_container_version);
            });
        if (duplicate != shot_container_versions_by_exact_ref.end()) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot shot container version exact refs must be unique",
                          std::string(kObjectModelDomain));
        }
        shot_container_versions_by_exact_ref.push_back(&shot_container_version);
    }

    std::vector<const ShotVersionFormalObject*> shot_versions_by_context_ref;
    shot_versions_by_context_ref.reserve(shot_versions.size());
    for (const auto& shot_version : shot_versions) {
        HOLA_TRY(shot_version.validate());
        if (!shots_by_id.contains(shot_version.shot_id)) {
            return Status::failed_precondition(
                "compositing formal snapshot shot version references an unknown shot identity",
                std::string(kObjectModelDomain));
        }
        if (shot_version.composition_version.is_internal()) {
            const auto composition_version_context = std::find_if(
                composition_versions_by_exact_ref.begin(),
                composition_versions_by_exact_ref.end(),
                [&](const CompositionVersionFormalObject* composition_version) {
                    return composition_version->composition_version.matches_exact(
                        shot_version.composition_version);
                });
            if (composition_version_context == composition_versions_by_exact_ref.end()) {
                return Status::failed_precondition(
                    "compositing formal snapshot shot version references an unknown composition version context",
                    std::string(kObjectModelDomain));
            }
        }
        const auto container_context = std::find_if(
            shot_container_versions_by_exact_ref.begin(),
            shot_container_versions_by_exact_ref.end(),
            [&](const ShotContainerVersionFormalObject* shot_container_version) {
                return shot_container_version->shot_container_version.matches_exact(
                    shot_version.shot_container_version);
            });
        if (container_context == shot_container_versions_by_exact_ref.end()) {
            return Status::failed_precondition(
                "compositing formal snapshot shot version references an unknown shot container version context",
                std::string(kObjectModelDomain));
        }
        const auto duplicate = std::find_if(
            shot_versions_by_context_ref.begin(),
            shot_versions_by_context_ref.end(),
            [&](const ShotVersionFormalObject* existing) {
                return existing->shot_container_version.matches_exact(
                           shot_version.shot_container_version) &&
                       existing->shot_version.matches_exact(shot_version.shot_version);
            });
        if (duplicate != shot_versions_by_context_ref.end()) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot shot version context refs must be unique",
                          std::string(kObjectModelDomain));
        }
        shot_versions_by_context_ref.push_back(&shot_version);
    }

    std::vector<const ShotDeliveryFormalObject*> shot_deliveries_by_shot_id;
    shot_deliveries_by_shot_id.reserve(shot_deliveries.size());
    for (const auto& shot_delivery : shot_deliveries) {
        HOLA_TRY(shot_delivery.validate());
        if (!shots_by_id.contains(shot_delivery.shot_id)) {
            return Status::failed_precondition(
                "compositing formal snapshot shot delivery references an unknown shot identity",
                std::string(kObjectModelDomain));
        }
        const auto composition_version_context = std::find_if(
            composition_versions_by_exact_ref.begin(),
            composition_versions_by_exact_ref.end(),
            [&](const CompositionVersionFormalObject* composition_version) {
                return composition_version->composition_version.matches_exact(
                    shot_delivery.composition_version);
            });
        if (composition_version_context == composition_versions_by_exact_ref.end()) {
            return Status::failed_precondition(
                "compositing formal snapshot shot delivery references an unknown composition version context",
                std::string(kObjectModelDomain));
        }
        const auto container_context = std::find_if(
            shot_container_versions_by_exact_ref.begin(),
            shot_container_versions_by_exact_ref.end(),
            [&](const ShotContainerVersionFormalObject* shot_container_version) {
                return shot_container_version->shot_container_version.matches_exact(
                    shot_delivery.shot_container_version);
            });
        if (container_context == shot_container_versions_by_exact_ref.end()) {
            return Status::failed_precondition(
                "compositing formal snapshot shot delivery references an unknown shot container version context",
                std::string(kObjectModelDomain));
        }
        const auto shot_version_context = std::find_if(
            shot_versions_by_context_ref.begin(),
            shot_versions_by_context_ref.end(),
            [&](const ShotVersionFormalObject* shot_version) {
                return shot_version->shot_container_version.matches_exact(
                           shot_delivery.shot_container_version) &&
                       shot_version->shot_version.matches_exact(shot_delivery.shot_version);
            });
        if (shot_version_context == shot_versions_by_context_ref.end()) {
            return Status::failed_precondition(
                "compositing formal snapshot shot delivery references an unknown shot version context",
                std::string(kObjectModelDomain));
        }
        const auto duplicate = std::find_if(
            shot_deliveries_by_shot_id.begin(),
            shot_deliveries_by_shot_id.end(),
            [&](const ShotDeliveryFormalObject* existing) {
                return existing->shot_id == shot_delivery.shot_id;
            });
        if (duplicate != shot_deliveries_by_shot_id.end()) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot shot deliveries must be unique per shot identity",
                          std::string(kObjectModelDomain));
        }
        shot_deliveries_by_shot_id.push_back(&shot_delivery);
    }

    std::vector<const CompositingGovernanceSubject*> governance_subjects_by_identity;
    governance_subjects_by_identity.reserve(governance_subjects.size());
    for (const auto& subject : governance_subjects) {
        HOLA_TRY(subject.validate());
        const auto duplicate = std::find_if(
            governance_subjects_by_identity.begin(),
            governance_subjects_by_identity.end(),
            [&](const CompositingGovernanceSubject* existing) {
                return same_governance_subject_identity(*existing, subject);
            });
        if (duplicate != governance_subjects_by_identity.end()) {
            return Status(StatusCode::AlreadyExists,
                          "compositing formal snapshot governance subject identities must be unique",
                          std::string(kObjectModelDomain));
        }
        governance_subjects_by_identity.push_back(&subject);
    }

    size_t expected_roundtrip_count = 0;
    size_t expected_nested_count = 0;
    std::vector<ShotDeliveryFormalObject> expected_embedded_deliveries;
    for (const auto& composition : compositions) {
        if (composition.sequence_roundtrip.has_value()) {
            ++expected_roundtrip_count;
            const auto found = roundtrips_by_id.find(composition.sequence_roundtrip->binding_id);
            if (found == roundtrips_by_id.end() ||
                !same_roundtrip_formal(*found->second, *composition.sequence_roundtrip)) {
                return Status::failed_precondition(
                    "compositing formal snapshot top-level sequence roundtrip collection must mirror embedded composition roundtrips",
                    std::string(kObjectModelDomain));
            }
        }
        for (const auto& nested : composition.nested_compositions) {
            ++expected_nested_count;
            const auto found = nested_by_id.find(nested.link_id);
            if (found == nested_by_id.end() ||
                !same_nested_formal(*found->second, nested)) {
                return Status::failed_precondition(
                    "compositing formal snapshot top-level nested composition collection must mirror embedded composition nesting",
                    std::string(kObjectModelDomain));
            }
        }
        for (const auto& delivery : composition.shot_deliveries) {
            append_unique_shot_delivery_formal(expected_embedded_deliveries, delivery);
        }
    }
    if (expected_roundtrip_count != sequence_roundtrips.size()) {
        return Status::failed_precondition(
            "compositing formal snapshot top-level sequence roundtrip collection must mirror embedded composition roundtrips",
            std::string(kObjectModelDomain));
    }
    if (expected_nested_count != nested_compositions.size()) {
        return Status::failed_precondition(
            "compositing formal snapshot top-level nested composition collection must mirror embedded composition nesting",
            std::string(kObjectModelDomain));
    }

    size_t expected_shot_container_version_count = 0;
    for (const auto& shot : shots) {
        for (const auto& shot_container_version : shot.container_versions) {
            ++expected_shot_container_version_count;
            const auto found = std::find_if(
                shot_container_versions_by_exact_ref.begin(),
                shot_container_versions_by_exact_ref.end(),
                [&](const ShotContainerVersionFormalObject* top_level_version) {
                    return top_level_version->shot_container_version.matches_exact(
                        shot_container_version.shot_container_version);
                });
            if (found == shot_container_versions_by_exact_ref.end() ||
                !same_shot_container_version_formal(**found, shot_container_version)) {
                return Status::failed_precondition(
                    "compositing formal snapshot top-level shot container version collection must mirror embedded shot container version histories",
                    std::string(kObjectModelDomain));
            }
        }
    }
    if (expected_shot_container_version_count != shot_container_versions.size()) {
        return Status::failed_precondition(
            "compositing formal snapshot top-level shot container version collection must mirror embedded shot container version histories",
            std::string(kObjectModelDomain));
    }

    size_t expected_shot_version_count = 0;
    for (const auto& shot_container_version : shot_container_versions) {
        for (const auto& shot_version : shot_container_version.shot_versions) {
            ++expected_shot_version_count;
            const auto found = std::find_if(
                shot_versions_by_context_ref.begin(),
                shot_versions_by_context_ref.end(),
                [&](const ShotVersionFormalObject* top_level_version) {
                    return top_level_version->shot_container_version.matches_exact(
                               shot_version.shot_container_version) &&
                           top_level_version->shot_version.matches_exact(shot_version.shot_version);
                });
            if (found == shot_versions_by_context_ref.end() ||
                !same_shot_version_formal(**found, shot_version)) {
                return Status::failed_precondition(
                    "compositing formal snapshot top-level shot version collection must mirror embedded shot container version relationships",
                    std::string(kObjectModelDomain));
            }
        }
    }
    if (expected_shot_version_count != shot_versions.size()) {
        return Status::failed_precondition(
            "compositing formal snapshot top-level shot version collection must mirror embedded shot container version relationships",
            std::string(kObjectModelDomain));
    }

    size_t expected_shot_delivery_count = 0;
    for (const auto& shot : shots) {
        const ShotVersionFormalObject* selected_delivery = nullptr;
        if (!shot.delivery_version_id.is_nil()) {
            const auto found = std::find_if(
                shot.versions.begin(),
                shot.versions.end(),
                [&](const ShotVersionFormalObject& shot_version) {
                    return shot_version.shot_version_id == shot.delivery_version_id;
                });
            if (found == shot.versions.end()) {
                return Status::failed_precondition(
                    "compositing formal snapshot shot delivery version id must resolve inside the selected shot formal object",
                    std::string(kObjectModelDomain));
            }
            selected_delivery = &(*found);
        } else if (!shot.current_version_id.is_nil()) {
            const auto found = std::find_if(
                shot.versions.begin(),
                shot.versions.end(),
                [&](const ShotVersionFormalObject& shot_version) {
                    return shot_version.shot_version_id == shot.current_version_id;
                });
            if (found == shot.versions.end()) {
                return Status::failed_precondition(
                    "compositing formal snapshot shot current version id must resolve inside the selected shot formal object",
                    std::string(kObjectModelDomain));
            }
            selected_delivery = &(*found);
        }

        if (selected_delivery == nullptr) {
            continue;
        }

        ++expected_shot_delivery_count;
        ShotDeliveryFormalObject expected_delivery;
        expected_delivery.shot_id = shot.shot_id;
        expected_delivery.shot_container_version_id = shot.shot_container_version_id;
        expected_delivery.shot_version_id = selected_delivery->shot_version_id;
        expected_delivery.shot_version_lineage_id = selected_delivery->shot_version_lineage_id;
        expected_delivery.composition_id = selected_delivery->composition.object_id;
        expected_delivery.composition_version_id = selected_delivery->composition_version.version_id;
        expected_delivery.shot_code = shot.shot_code;
        expected_delivery.shot = shot.shot;
        expected_delivery.shot_container_version = shot.shot_container_version;
        expected_delivery.shot_version_identity = selected_delivery->shot_version_identity;
        expected_delivery.shot_version = selected_delivery->shot_version;
        expected_delivery.composition = selected_delivery->composition;
        expected_delivery.composition_version = selected_delivery->composition_version;
        expected_delivery.lifecycle_route = selected_delivery->lifecycle_route;
        expected_delivery.approval = selected_delivery->approval;
        expected_delivery.published = selected_delivery->published;
        expected_delivery.delivery_candidate = selected_delivery->delivery_candidate;

        const auto found = std::find_if(
            shot_deliveries_by_shot_id.begin(),
            shot_deliveries_by_shot_id.end(),
            [&](const ShotDeliveryFormalObject* delivery) {
                return delivery->shot_id == shot.shot_id;
            });
        if (found == shot_deliveries_by_shot_id.end() ||
            !same_shot_delivery_formal(**found, expected_delivery)) {
            return Status::failed_precondition(
                "compositing formal snapshot top-level shot delivery collection must mirror selected shot delivery states",
                std::string(kObjectModelDomain));
        }
    }
    if (expected_shot_delivery_count != shot_deliveries.size()) {
        return Status::failed_precondition(
            "compositing formal snapshot top-level shot delivery collection must mirror selected shot delivery states",
            std::string(kObjectModelDomain));
    }
    for (const auto& expected_delivery : expected_embedded_deliveries) {
        const auto found = std::find_if(
            shot_deliveries_by_shot_id.begin(),
            shot_deliveries_by_shot_id.end(),
            [&](const ShotDeliveryFormalObject* delivery) {
                return delivery->shot_id == expected_delivery.shot_id;
            });
        if (found == shot_deliveries_by_shot_id.end() ||
            !same_shot_delivery_formal(**found, expected_delivery)) {
            return Status::failed_precondition(
                "compositing formal snapshot embedded composition shot deliveries must mirror top-level shot deliveries",
                std::string(kObjectModelDomain));
        }
    }

    size_t expected_governance_subject_count = 0;
    auto require_governance_subject_mirror =
        [&](const CompositingGovernanceSubject& expected_subject) -> Result<void> {
        HOLA_TRY(expected_subject.validate());
        ++expected_governance_subject_count;

        const auto found = std::find_if(
            governance_subjects_by_identity.begin(),
            governance_subjects_by_identity.end(),
            [&](const CompositingGovernanceSubject* subject) {
                return same_governance_subject_identity(*subject, expected_subject);
            });
        if (found == governance_subjects_by_identity.end() ||
            !same_governance_subject(**found, expected_subject)) {
            return Status::failed_precondition(
                "compositing formal snapshot top-level governance subject collection must mirror current governable compositing objects",
                std::string(kObjectModelDomain));
        }
        return {};
    };

    for (const auto& composition : compositions) {
        HOLA_TRY(require_governance_subject_mirror(
            {composition.composition,
             composition.composition_version,
             composition.version,
             composition.lifecycle_route,
             composition.approval}));
    }
    for (const auto& roundtrip : sequence_roundtrips) {
        HOLA_TRY(require_governance_subject_mirror(
            {roundtrip.roundtrip,
             roundtrip.roundtrip_version,
             roundtrip.version,
             roundtrip.lifecycle_route,
             roundtrip.approval}));
    }
    for (const auto& nested : nested_compositions) {
        HOLA_TRY(require_governance_subject_mirror(
            {nested.nested_composition,
             nested.nested_composition_version,
             nested.version,
             nested.lifecycle_route,
             nested.approval}));
    }
    for (const auto& shot : shots) {
        HOLA_TRY(require_governance_subject_mirror(
            {shot.shot,
             shot.shot_container_version,
             shot.version,
             shot.lifecycle_route,
             shot.approval}));
        for (const auto& shot_version : shot.versions) {
            HOLA_TRY(require_governance_subject_mirror(
                {shot_version.shot_version_identity,
                 shot_version.shot_version,
                 shot_version.version,
                 shot_version.lifecycle_route,
                 shot_version.approval}));
        }
    }
    if (expected_governance_subject_count != governance_subjects.size()) {
        return Status::failed_precondition(
            "compositing formal snapshot top-level governance subject collection must mirror current governable compositing objects",
            std::string(kObjectModelDomain));
    }
    return {};
}

CompositingObjectModel::CompositingObjectModel(const CompositingProjectDatabase& database)
    : database_(&database) {
    register_compositing_project_database_types();
    register_compositing_object_model_types();
}

Result<CompositionFormalObject> CompositingObjectModel::composition(
    const StableId& composition_id,
    const StableId& version_id) const {
    auto composition_asset = database().find_composition(composition_id);
    if (!composition_asset) {
        return Status::not_found("composition was not found", std::string(kObjectModelDomain));
    }

    auto snapshot_result = database().composition_version_snapshot(composition_id, version_id);
    if (!snapshot_result.ok()) {
        return snapshot_result.error();
    }
    const auto& snapshot = snapshot_result.value();

    CompositionFormalObject formal;
    formal.composition_id = composition_id;
    formal.composition_version_id = snapshot.version.version_id;
    formal.current_version_id = composition_asset->version().version_id;
    formal.version = snapshot.version;
    formal.archived_versions.reserve(composition_asset->archived_versions().size());
    for (const auto& archived : composition_asset->archived_versions()) {
        if (archived.version_id != snapshot.version.version_id) {
            formal.archived_versions.push_back(archived);
        }
    }
    formal.composition = composition_asset->to_ref();
    auto composition_version = composition_asset->version_ref(snapshot.version.version_id);
    if (!composition_version.ok()) {
        return composition_version.error();
    }
    formal.composition_version = composition_version.value();
    formal.name = snapshot.name;
    formal.width = snapshot.width;
    formal.height = snapshot.height;
    formal.frame_rate = snapshot.frame_rate;
    formal.duration = snapshot.duration;
    if (snapshot.graph_document.is_valid()) {
        formal.graph_document = snapshot.graph_document.with_version({});
        formal.graph_document_version = snapshot.graph_document;
    }
    if (snapshot.sequence_roundtrip.has_value()) {
        auto roundtrip = build_sequence_roundtrip_formal(composition_asset, snapshot);
        if (!roundtrip.ok()) {
            return roundtrip.error();
        }
        formal.sequence_roundtrip = std::move(roundtrip).value();
    }
    formal.nested_compositions.reserve(snapshot.nested_compositions.size());
    for (const auto& link : snapshot.nested_compositions) {
        auto nested = build_nested_composition_formal(composition_asset, snapshot, link);
        if (!nested.ok()) {
            return nested.error();
        }
        formal.nested_compositions.push_back(std::move(nested).value());
        append_unique_id(formal.child_composition_ids, child_composition_id_for(link));
    }
    auto parents = parent_nested_compositions(composition_id, version_id);
    if (!parents.ok()) {
        return parents.error();
    }
    formal.parent_nested_compositions = parents.value();
    for (const auto& parent_link : formal.parent_nested_compositions) {
        append_unique_id(formal.parent_composition_ids, parent_link.parent_composition.object_id);
    }
    auto shot_versions = shot_versions_for_composition(composition_id, version_id);
    if (!shot_versions.ok()) {
        return shot_versions.error();
    }
    formal.shot_versions = shot_versions.value();
    for (const auto& shot_version_formal : formal.shot_versions) {
        append_unique_id(formal.shot_ids, shot_version_formal.shot_id);
    }
    auto shot_deliveries = shot_deliveries_for_composition(composition_id, version_id);
    if (!shot_deliveries.ok()) {
        return shot_deliveries.error();
    }
    formal.shot_deliveries = std::move(shot_deliveries).value();
    formal.lifecycle_route = snapshot.lifecycle_route;
    auto approval = build_approval_projection(formal.composition,
                                              formal.composition_version,
                                              composition_asset->approval_ticket_ids(),
                                              snapshot.approval_ticket_ids);
    if (!approval.ok()) {
        return approval.error();
    }
    formal.approval = std::move(approval).value();
    auto versions = composition_versions(composition_id);
    if (!versions.ok()) {
        return versions.error();
    }
    formal.versions = std::move(versions).value();
    HOLA_TRY(formal.validate());
    return formal;
}

Result<CompositionVersionFormalObject> CompositingObjectModel::composition_version(
    const StableId& composition_id,
    const StableId& version_id) const {
    auto composition_asset = database().find_composition(composition_id);
    if (!composition_asset) {
        return Status::not_found("composition was not found", std::string(kObjectModelDomain));
    }

    auto snapshot_result = database().composition_version_snapshot(composition_id, version_id);
    if (!snapshot_result.ok()) {
        return snapshot_result.error();
    }
    return build_composition_version_formal(composition_asset, snapshot_result.value());
}

Result<std::vector<CompositionVersionFormalObject>> CompositingObjectModel::composition_versions(
    const StableId& composition_id) const {
    auto composition_asset = database().find_composition(composition_id);
    if (!composition_asset) {
        return Status::not_found("composition was not found", std::string(kObjectModelDomain));
    }

    std::vector<CompositionVersionFormalObject> result;
    result.reserve(composition_asset->archived_version_snapshots().size() + 1);
    for (const auto& snapshot : composition_asset->archived_version_snapshots()) {
        auto formal = build_composition_version_formal(composition_asset, snapshot);
        if (!formal.ok()) {
            return formal.error();
        }
        result.push_back(std::move(formal).value());
    }

    auto current_formal = build_composition_version_formal(
        composition_asset,
        composition_asset->current_version_snapshot());
    if (!current_formal.ok()) {
        return current_formal.error();
    }
    result.push_back(std::move(current_formal).value());
    return result;
}

Result<std::vector<CompositionFormalObject>>
CompositingObjectModel::compositions_for_graph_document(
    const node::ObjectRef& graph_document) const {
    auto versions = composition_versions_for_graph_document(graph_document);
    if (!versions.ok()) {
        return versions.error();
    }

    std::vector<CompositionFormalObject> result;
    result.reserve(versions.value().size());
    for (const auto& version_formal : versions.value()) {
        auto composition_formal = composition(version_formal.composition_id,
                                              version_formal.composition_version_id);
        if (!composition_formal.ok()) {
            return composition_formal.error();
        }

        const auto duplicate = std::find_if(
            result.begin(), result.end(),
            [&](const CompositionFormalObject& existing) {
                return existing.composition_version.matches_exact(
                    composition_formal.value().composition_version);
            });
        if (duplicate == result.end()) {
            result.push_back(std::move(composition_formal).value());
        }
    }

    return result;
}

Result<std::vector<CompositionVersionFormalObject>>
CompositingObjectModel::composition_versions_for_graph_document(
    const node::ObjectRef& graph_document) const {
    HOLA_TRY(graph_document.validate());
    if (graph_document.kind != node::ObjectKind::NodeGraphDocument) {
        return Status::invalid_argument(
            "graph document reverse lookup requires a node graph document object",
            std::string(kObjectModelDomain));
    }

    std::vector<CompositionVersionFormalObject> result;
    for (const auto& composition_asset : database().all_compositions()) {
        auto collect = [&](const CompositionVersionSnapshot& snapshot) -> Result<void> {
            if (!snapshot.graph_document.is_valid() ||
                !snapshot.graph_document.matches(graph_document)) {
                return {};
            }

            auto formal = build_composition_version_formal(composition_asset, snapshot);
            if (!formal.ok()) {
                return formal.error();
            }
            if (!graph_document_query_matches_formal(formal.value(), graph_document)) {
                return {};
            }

            append_unique_composition_version_formal(result, std::move(formal).value());
            return {};
        };

        for (const auto& snapshot : composition_asset->archived_version_snapshots()) {
            HOLA_TRY(collect(snapshot));
        }
        HOLA_TRY(collect(composition_asset->current_version_snapshot()));
    }

    if (result.empty()) {
        return Status::not_found("composition was not found for graph document",
                                 std::string(kObjectModelDomain));
    }
    return result;
}

Result<SequenceRoundtripFormalObject> CompositingObjectModel::sequence_roundtrip(
    const StableId& binding_id,
    const StableId& version_id) const {
    for (const auto& composition_asset : database().all_compositions()) {
        auto consider = [&](const CompositionVersionSnapshot& snapshot)
            -> Result<std::optional<SequenceRoundtripFormalObject>> {
            if (!snapshot.sequence_roundtrip.has_value() ||
                snapshot.sequence_roundtrip->binding_id != binding_id) {
                return std::optional<SequenceRoundtripFormalObject>{};
            }
            if (!version_id.is_nil() && snapshot.version.version_id != version_id) {
                return std::optional<SequenceRoundtripFormalObject>{};
            }
            auto formal = build_sequence_roundtrip_formal(composition_asset, snapshot);
            if (!formal.ok()) {
                return formal.error();
            }
            return std::optional<SequenceRoundtripFormalObject>(std::move(formal).value());
        };

        auto current = consider(composition_asset->current_version_snapshot());
        if (!current.ok()) {
            return current.error();
        }
        if (current.value().has_value()) {
            return std::move(current).value().value();
        }
        if (version_id.is_nil()) {
            continue;
        }
        for (const auto& snapshot : composition_asset->archived_version_snapshots()) {
            auto archived = consider(snapshot);
            if (!archived.ok()) {
                return archived.error();
            }
            if (archived.value().has_value()) {
                return std::move(archived).value().value();
            }
        }
    }
    return Status::not_found("sequence roundtrip binding was not found",
                             std::string(kObjectModelDomain));
}

Result<std::vector<SequenceRoundtripFormalObject>>
CompositingObjectModel::sequence_roundtrips_for_sequence(const node::ObjectRef& sequence) const {
    HOLA_TRY(sequence.validate());
    if (sequence.kind != node::ObjectKind::Sequence) {
        return Status::invalid_argument("sequence reverse lookup requires a sequence object",
                                        std::string(kObjectModelDomain));
    }

    std::vector<SequenceRoundtripFormalObject> result;
    for (const auto& composition_asset : database().all_compositions()) {
        auto collect = [&](const CompositionVersionSnapshot& snapshot) -> Result<void> {
            if (!snapshot.sequence_roundtrip.has_value() ||
                !snapshot.sequence_roundtrip->matches_sequence(sequence)) {
                return {};
            }

            auto formal = build_sequence_roundtrip_formal(composition_asset, snapshot);
            if (!formal.ok()) {
                return formal.error();
            }
            if (!sequence_query_matches_formal(formal.value(), sequence)) {
                return {};
            }

            append_unique_roundtrip_formal(result, std::move(formal).value());
            return {};
        };

        for (const auto& snapshot : composition_asset->archived_version_snapshots()) {
            HOLA_TRY(collect(snapshot));
        }
        HOLA_TRY(collect(composition_asset->current_version_snapshot()));
    }

    if (result.empty()) {
        return Status::not_found("sequence roundtrip binding was not found for sequence",
                                 std::string(kObjectModelDomain));
    }
    return result;
}

Result<std::vector<CompositionFormalObject>>
CompositingObjectModel::compositions_for_sequence(const node::ObjectRef& sequence) const {
    auto roundtrips = sequence_roundtrips_for_sequence(sequence);
    if (!roundtrips.ok()) {
        return roundtrips.error();
    }

    std::vector<CompositionFormalObject> result;
    result.reserve(roundtrips.value().size());
    for (const auto& roundtrip_formal : roundtrips.value()) {
        auto composition_formal = composition(roundtrip_formal.composition.object_id,
                                              roundtrip_formal.composition_version.version_id);
        if (!composition_formal.ok()) {
            return composition_formal.error();
        }

        const auto duplicate = std::find_if(
            result.begin(), result.end(),
            [&](const CompositionFormalObject& existing) {
                return existing.composition_version.matches_exact(
                    composition_formal.value().composition_version);
            });
        if (duplicate == result.end()) {
            result.push_back(std::move(composition_formal).value());
        }
    }

    return result;
}

Result<std::vector<CompositionVersionFormalObject>>
CompositingObjectModel::composition_versions_for_sequence(const node::ObjectRef& sequence) const {
    auto roundtrips = sequence_roundtrips_for_sequence(sequence);
    if (!roundtrips.ok()) {
        return roundtrips.error();
    }

    std::vector<CompositionVersionFormalObject> result;
    result.reserve(roundtrips.value().size());
    for (const auto& roundtrip_formal : roundtrips.value()) {
        auto version_formal = composition_version(roundtrip_formal.composition.object_id,
                                                  roundtrip_formal.composition_version.version_id);
        if (!version_formal.ok()) {
            return version_formal.error();
        }

        append_unique_composition_version_formal(result,
                                                 std::move(version_formal).value());
    }

    return result;
}

Result<std::vector<CompositionFormalObject>>
CompositingObjectModel::child_compositions(const StableId& composition_id,
                                           const StableId& version_id) const {
    auto host_composition = composition(composition_id, version_id);
    if (!host_composition.ok()) {
        return host_composition.error();
    }

    std::vector<CompositionFormalObject> result;
    result.reserve(host_composition.value().nested_compositions.size());
    for (const auto& nested_formal : host_composition.value().nested_compositions) {
        if (!nested_formal.child_composition.is_internal() ||
            !nested_formal.child_composition_version.has_version()) {
            continue;
        }

        auto child_formal = composition(nested_formal.child_composition.object_id,
                                        nested_formal.child_composition_version.version_id);
        if (!child_formal.ok()) {
            return child_formal.error();
        }

        const auto duplicate = std::find_if(
            result.begin(), result.end(),
            [&](const CompositionFormalObject& existing) {
                return existing.composition_version.matches_exact(
                    child_formal.value().composition_version);
            });
        if (duplicate == result.end()) {
            result.push_back(std::move(child_formal).value());
        }
    }

    return result;
}

Result<std::vector<CompositionVersionFormalObject>>
CompositingObjectModel::child_composition_versions(const StableId& composition_id,
                                                   const StableId& version_id) const {
    auto host_composition = composition(composition_id, version_id);
    if (!host_composition.ok()) {
        return host_composition.error();
    }

    std::vector<CompositionVersionFormalObject> result;
    result.reserve(host_composition.value().nested_compositions.size());
    for (const auto& nested_formal : host_composition.value().nested_compositions) {
        if (!nested_formal.child_composition.is_internal() ||
            !nested_formal.child_composition_version.has_version()) {
            continue;
        }

        auto child_formal = composition_version(
            nested_formal.child_composition.object_id,
            nested_formal.child_composition_version.version_id);
        if (!child_formal.ok()) {
            return child_formal.error();
        }

        append_unique_composition_version_formal(result,
                                                 std::move(child_formal).value());
    }

    return result;
}

Result<std::vector<NestedCompositionFormalObject>>
CompositingObjectModel::parent_nested_compositions(const StableId& composition_id,
                                                   const StableId& version_id) const {
    std::vector<NestedCompositionFormalObject> result;
    const auto expected = node::make_internal_ref(
        node::ObjectKind::Composition,
        composition_id,
        resolve_target_composition_version_id(database(), composition_id, version_id));

    for (const auto& composition_asset : database().all_compositions()) {
        auto scan_snapshot = [&](const CompositionVersionSnapshot& snapshot) -> Result<void> {
            for (const auto& link : snapshot.nested_compositions) {
                if (!link.composition.matches(expected)) {
                    continue;
                }
                auto nested = build_nested_composition_formal(composition_asset, snapshot, link);
                if (!nested.ok()) {
                    return nested.error();
                }
                result.push_back(std::move(nested).value());
            }
            return {};
        };

        HOLA_TRY(scan_snapshot(composition_asset->current_version_snapshot()));
        for (const auto& snapshot : composition_asset->archived_version_snapshots()) {
            HOLA_TRY(scan_snapshot(snapshot));
        }
    }

    return result;
}

Result<std::vector<CompositionFormalObject>>
CompositingObjectModel::parent_compositions(const StableId& composition_id,
                                            const StableId& version_id) const {
    auto parent_links = parent_nested_compositions(composition_id, version_id);
    if (!parent_links.ok()) {
        return parent_links.error();
    }

    std::vector<CompositionFormalObject> result;
    result.reserve(parent_links.value().size());
    for (const auto& nested_formal : parent_links.value()) {
        if (!nested_formal.parent_composition.is_internal() ||
            !nested_formal.parent_composition_version.has_version()) {
            continue;
        }

        auto parent_formal = composition(nested_formal.parent_composition.object_id,
                                         nested_formal.parent_composition_version.version_id);
        if (!parent_formal.ok()) {
            return parent_formal.error();
        }

        const auto duplicate = std::find_if(
            result.begin(), result.end(),
            [&](const CompositionFormalObject& existing) {
                return existing.composition_version.matches_exact(
                    parent_formal.value().composition_version);
            });
        if (duplicate == result.end()) {
            result.push_back(std::move(parent_formal).value());
        }
    }

    return result;
}

Result<std::vector<CompositionVersionFormalObject>>
CompositingObjectModel::parent_composition_versions(const StableId& composition_id,
                                                    const StableId& version_id) const {
    auto parent_links = parent_nested_compositions(composition_id, version_id);
    if (!parent_links.ok()) {
        return parent_links.error();
    }

    std::vector<CompositionVersionFormalObject> result;
    result.reserve(parent_links.value().size());
    for (const auto& nested_formal : parent_links.value()) {
        if (!nested_formal.parent_composition.is_internal() ||
            !nested_formal.parent_composition_version.has_version()) {
            continue;
        }

        auto parent_formal = composition_version(
            nested_formal.parent_composition.object_id,
            nested_formal.parent_composition_version.version_id);
        if (!parent_formal.ok()) {
            return parent_formal.error();
        }

        append_unique_composition_version_formal(result,
                                                 std::move(parent_formal).value());
    }

    return result;
}

Result<NestedCompositionFormalObject> CompositingObjectModel::nested_composition(
    const StableId& link_id,
    const StableId& version_id) const {
    for (const auto& composition_asset : database().all_compositions()) {
        auto consider = [&](const CompositionVersionSnapshot& snapshot)
            -> Result<std::optional<NestedCompositionFormalObject>> {
            const auto found = std::find_if(snapshot.nested_compositions.begin(),
                                            snapshot.nested_compositions.end(),
                                            [&](const NestedCompositionLink& link) {
                                                return link.link_id == link_id;
                                            });
            if (found == snapshot.nested_compositions.end()) {
                return std::optional<NestedCompositionFormalObject>{};
            }
            if (!version_id.is_nil() && snapshot.version.version_id != version_id) {
                return std::optional<NestedCompositionFormalObject>{};
            }
            auto formal = build_nested_composition_formal(composition_asset, snapshot, *found);
            if (!formal.ok()) {
                return formal.error();
            }
            return std::optional<NestedCompositionFormalObject>(std::move(formal).value());
        };

        auto current = consider(composition_asset->current_version_snapshot());
        if (!current.ok()) {
            return current.error();
        }
        if (current.value().has_value()) {
            return std::move(current).value().value();
        }
        if (version_id.is_nil()) {
            continue;
        }
        for (const auto& snapshot : composition_asset->archived_version_snapshots()) {
            auto archived = consider(snapshot);
            if (!archived.ok()) {
                return archived.error();
            }
            if (archived.value().has_value()) {
                return std::move(archived).value().value();
            }
        }
    }
    return Status::not_found("nested composition link was not found",
                             std::string(kObjectModelDomain));
}

Result<std::vector<ShotContainerFormalObject>>
CompositingObjectModel::shots_for_composition(const StableId& composition_id,
                                              const StableId& version_id) const {
    auto shot_version_formals = shot_versions_for_composition(composition_id, version_id);
    if (!shot_version_formals.ok()) {
        return shot_version_formals.error();
    }

    std::vector<ShotContainerFormalObject> result;
    result.reserve(shot_version_formals.value().size());
    for (const auto& shot_version_formal : shot_version_formals.value()) {
        auto shot_formal = shot(shot_version_formal.shot_id,
                                shot_version_formal.shot_container_version_id);
        if (!shot_formal.ok()) {
            return shot_formal.error();
        }

        const auto duplicate = std::find_if(
            result.begin(), result.end(),
            [&](const ShotContainerFormalObject& existing) {
                return existing.shot_container_version.matches_exact(
                    shot_formal.value().shot_container_version);
            });
        if (duplicate == result.end()) {
            result.push_back(std::move(shot_formal).value());
        }
    }

    return result;
}

Result<std::vector<ShotVersionFormalObject>>
CompositingObjectModel::shot_versions_for_composition(const StableId& composition_id,
                                                      const StableId& version_id) const {
    std::vector<ShotVersionFormalObject> result;
    const auto expected = node::make_internal_ref(
        node::ObjectKind::Composition,
        composition_id,
        resolve_target_composition_version_id(database(), composition_id, version_id));

    for (const auto& shot_container : database().all_shots()) {
        auto shot_ref = shot_container->to_ref();

        auto scan_snapshot = [&](const ShotContainerVersionSnapshot& snapshot) -> Result<void> {
            auto container_version_ref = shot_container->container_version_ref(snapshot.version.version_id);
            if (!container_version_ref.ok()) {
                return container_version_ref.error();
            }
            for (const auto& entry : snapshot.versions) {
                if (!entry.composition.matches(expected)) {
                    continue;
                }
                auto formal = build_shot_version_formal(shot_container,
                                                        snapshot,
                                                        shot_ref,
                                                        container_version_ref.value(),
                                                        entry);
                if (!formal.ok()) {
                    return formal.error();
                }
                result.push_back(std::move(formal).value());
            }
            return {};
        };

        for (const auto& snapshot : shot_container->archived_container_version_snapshots()) {
            HOLA_TRY(scan_snapshot(snapshot));
        }
        HOLA_TRY(scan_snapshot(shot_container->current_container_version_snapshot()));
    }

    return result;
}

Result<ShotContainerVersionFormalObject> CompositingObjectModel::shot_container_version(
    const StableId& shot_id,
    const StableId& shot_container_version_id) const {
    auto shot_container = database().find_shot(shot_id);
    if (!shot_container) {
        return Status::not_found("shot was not found", std::string(kObjectModelDomain));
    }

    const StableId selected_shot_container_version_id =
        shot_container_version_id.is_nil() ? shot_container->version().version_id
                                           : shot_container_version_id;
    auto snapshot_result =
        database().shot_container_version_snapshot(shot_id, selected_shot_container_version_id);
    if (!snapshot_result.ok()) {
        return snapshot_result.error();
    }
    const auto& snapshot = snapshot_result.value();
    if (snapshot.version.version_id != selected_shot_container_version_id) {
        return Status::failed_precondition(
            "shot container snapshot boundary does not match the requested version",
            std::string(kObjectModelDomain));
    }

    auto shot_ref = make_shot_formal_ref(shot_container->object_id());
    auto shot_container_version_ref =
        shot_container->container_version_ref(selected_shot_container_version_id);
    if (!shot_container_version_ref.ok()) {
        return shot_container_version_ref.error();
    }
    return build_shot_container_version_formal(shot_container,
                                               snapshot,
                                               shot_ref,
                                               shot_container_version_ref.value());
}

Result<std::vector<ShotContainerVersionFormalObject>>
CompositingObjectModel::shot_container_versions(const StableId& shot_id) const {
    auto shot_container = database().find_shot(shot_id);
    if (!shot_container) {
        return Status::not_found("shot was not found", std::string(kObjectModelDomain));
    }

    std::vector<ShotContainerVersionFormalObject> result;
    result.reserve(shot_container->archived_container_version_snapshots().size() + 1);
    auto shot_ref = make_shot_formal_ref(shot_container->object_id());
    auto append_version = [&](const ShotContainerVersionSnapshot& snapshot) -> Result<void> {
        auto shot_container_version_ref =
            shot_container->container_version_ref(snapshot.version.version_id);
        if (!shot_container_version_ref.ok()) {
            return shot_container_version_ref.error();
        }
        auto formal = build_shot_container_version_formal(shot_container,
                                                          snapshot,
                                                          shot_ref,
                                                          shot_container_version_ref.value());
        if (!formal.ok()) {
            return formal.error();
        }
        result.push_back(std::move(formal).value());
        return {};
    };

    for (const auto& snapshot : shot_container->archived_container_version_snapshots()) {
        HOLA_TRY(append_version(snapshot));
    }
    HOLA_TRY(append_version(shot_container->current_container_version_snapshot()));
    return result;
}

Result<ShotContainerFormalObject> CompositingObjectModel::shot(
    const StableId& shot_id,
    const StableId& shot_container_version_id) const {
    auto shot_container = database().find_shot(shot_id);
    if (!shot_container) {
        return Status::not_found("shot was not found", std::string(kObjectModelDomain));
    }

    const StableId selected_shot_container_version_id =
        shot_container_version_id.is_nil() ? shot_container->version().version_id
                                           : shot_container_version_id;
    auto snapshot_result =
        database().shot_container_version_snapshot(shot_id, selected_shot_container_version_id);
    if (!snapshot_result.ok()) {
        return snapshot_result.error();
    }
    const auto& snapshot = snapshot_result.value();
    if (snapshot.version.version_id != selected_shot_container_version_id) {
        return Status::failed_precondition(
            "shot container snapshot boundary does not match the requested version",
            std::string(kObjectModelDomain));
    }

    ShotContainerFormalObject formal;
    formal.shot_id = shot_container->object_id();
    formal.shot_container_version_id = selected_shot_container_version_id;
    formal.shot_version_lineage_id = snapshot.shot_version_lineage_id;
    formal.archived_container_versions.reserve(shot_container->archived_versions().size());
    for (const auto& archived : shot_container->archived_versions()) {
        if (archived.version_id != selected_shot_container_version_id) {
            formal.archived_container_versions.push_back(archived);
        }
    }
    formal.shot = make_shot_formal_ref(shot_container->object_id());
    auto shot_container_history = shot_container_versions(shot_id);
    if (!shot_container_history.ok()) {
        return shot_container_history.error();
    }
    formal.container_versions = std::move(shot_container_history).value();
    const auto selected_it = std::find_if(
        formal.container_versions.begin(), formal.container_versions.end(),
        [&](const ShotContainerVersionFormalObject& container_version_formal) {
            return container_version_formal.shot_container_version_id ==
                   selected_shot_container_version_id;
        });
    if (selected_it == formal.container_versions.end()) {
        return Status::failed_precondition(
            "selected shot container version formal object was not found in the shot container history",
            std::string(kObjectModelDomain));
    }
    formal.version = selected_it->version;
    formal.shot_container_version = selected_it->shot_container_version;
    formal.shot_code = selected_it->shot_code;
    formal.description = selected_it->description;
    formal.head_version_id = selected_it->head_version_id;
    formal.current_version_id = selected_it->current_version_id;
    formal.delivery_version_id = selected_it->delivery_version_id;
    formal.lifecycle_route = selected_it->lifecycle_route;
    formal.versions = selected_it->shot_versions;
    formal.approval = selected_it->approval;
    HOLA_TRY(formal.validate());
    return formal;
}

Result<ShotVersionFormalObject> CompositingObjectModel::shot_version(
    const StableId& shot_id,
    const StableId& shot_version_id,
    const StableId& shot_container_version_id) const {
    auto shot_container = database().find_shot(shot_id);
    if (!shot_container) {
        return Status::not_found("shot was not found", std::string(kObjectModelDomain));
    }

    const StableId selected_shot_container_version_id =
        shot_container_version_id.is_nil() ? shot_container->version().version_id
                                           : shot_container_version_id;
    auto snapshot_result =
        database().shot_container_version_snapshot(shot_id, selected_shot_container_version_id);
    if (!snapshot_result.ok()) {
        return snapshot_result.error();
    }
    const auto& snapshot = snapshot_result.value();
    if (snapshot.version.version_id != selected_shot_container_version_id) {
        return Status::failed_precondition(
            "shot container snapshot boundary does not match the requested version",
            std::string(kObjectModelDomain));
    }

    const auto it = std::find_if(snapshot.versions.begin(), snapshot.versions.end(),
                                 [&](const ShotVersionEntry& candidate) {
                                     return candidate.version.version_id == shot_version_id;
                                 });
    if (it == snapshot.versions.end()) {
        return Status::not_found("shot version was not found", std::string(kObjectModelDomain));
    }

    auto shot_ref = make_shot_formal_ref(shot_container->object_id());
    auto shot_container_version =
        shot_container->container_version_ref(selected_shot_container_version_id);
    if (!shot_container_version.ok()) {
        return shot_container_version.error();
    }
    return build_shot_version_formal(shot_container,
                                     snapshot,
                                     shot_ref,
                                     shot_container_version.value(),
                                     *it);
}

Result<ShotDeliveryFormalObject> CompositingObjectModel::shot_delivery(
    const StableId& shot_id,
    const StableId& shot_version_id) const {
    auto manifest = database().build_shot_delivery_manifest(shot_id, shot_version_id);
    if (!manifest.ok()) {
        return manifest.error();
    }
    return build_shot_delivery_formal(manifest.value());
}

Result<std::vector<ShotDeliveryFormalObject>> CompositingObjectModel::shot_deliveries() const {
    std::vector<ShotDeliveryFormalObject> result;
    result.reserve(database().all_shots().size());

    for (const auto& shot_container : database().all_shots()) {
        auto delivery = shot_delivery(shot_container->object_id());
        if (!delivery.ok()) {
            if (delivery.error().code() == StatusCode::NotFound) {
                continue;
            }
            return delivery.error();
        }
        result.push_back(std::move(delivery).value());
    }

    return result;
}

Result<std::vector<ShotDeliveryFormalObject>>
CompositingObjectModel::shot_deliveries_for_composition(const StableId& composition_id,
                                                        const StableId& version_id) const {
    const StableId expected_version_id =
        resolve_target_composition_version_id(database(), composition_id, version_id);

    const auto expected = node::make_internal_ref(node::ObjectKind::Composition,
                                                  composition_id,
                                                  expected_version_id);
    auto deliveries = shot_deliveries();
    if (!deliveries.ok()) {
        return deliveries.error();
    }

    std::vector<ShotDeliveryFormalObject> result;
    result.reserve(deliveries.value().size());
    for (const auto& delivery : deliveries.value()) {
        if (delivery.composition_version.matches_exact(expected)) {
            result.push_back(delivery);
        }
    }
    return result;
}

Result<CompositingGovernanceSubject> CompositingObjectModel::governance_subject_for_object(
    const node::ObjectRef& object) const {
    HOLA_TRY(object.validate());

    switch (object.kind) {
    case node::ObjectKind::Composition: {
        auto composition_formal = composition(object.object_id, object.version_id);
        if (!composition_formal.ok()) {
            return composition_formal.error();
        }
        return build_governance_subject(composition_formal.value());
    }
    case node::ObjectKind::CompositionRoundtrip: {
        auto roundtrip_formal = sequence_roundtrip(object.object_id, object.version_id);
        if (!roundtrip_formal.ok()) {
            return roundtrip_formal.error();
        }
        return build_governance_subject(roundtrip_formal.value());
    }
    case node::ObjectKind::NestedComposition: {
        auto nested_formal = nested_composition(object.object_id, object.version_id);
        if (!nested_formal.ok()) {
            return nested_formal.error();
        }
        return build_governance_subject(nested_formal.value());
    }
    case node::ObjectKind::ShotContainer: {
        auto shot_formal = shot(object.object_id, object.version_id);
        if (!shot_formal.ok()) {
            return shot_formal.error();
        }
        return build_governance_subject(shot_formal.value());
    }
    case node::ObjectKind::ShotVersion: {
        if (!object.has_version()) {
            for (const auto& shot : database().all_shots()) {
                if (shot->shot_version_lineage_id() != object.object_id) {
                    continue;
                }

                const auto current_snapshot = shot->current_container_version_snapshot();
                if (current_snapshot.current_version_id.is_nil()) {
                    return Status::failed_precondition(
                        "shot version governance subject lookup requires a current version when no exact version id is provided",
                        std::string(kObjectModelDomain));
                }

                auto current_shot_version_formal =
                    shot_version(shot->object_id(),
                                 current_snapshot.current_version_id,
                                 current_snapshot.version.version_id);
                if (!current_shot_version_formal.ok()) {
                    return current_shot_version_formal.error();
                }
                return build_governance_subject(current_shot_version_formal.value());
            }
            return Status::not_found("shot version governance subject was not found",
                                     std::string(kObjectModelDomain));
        }
        auto shot_version_scope = resolve_shot_version_subject_scope(database(), object);
        if (!shot_version_scope.ok()) {
            return shot_version_scope.error();
        }
        auto shot_version_formal =
            shot_version(shot_version_scope.value().first,
                         object.version_id,
                         shot_version_scope.value().second);
        if (!shot_version_formal.ok()) {
            return shot_version_formal.error();
        }
        return build_governance_subject(shot_version_formal.value());
    }
    default:
        return Status::unsupported("governance subject lookup is not supported for object kind",
                                   std::string(kObjectModelDomain));
    }
}

Result<std::vector<CompositingGovernanceSubject>> CompositingObjectModel::governance_subjects() const {
    std::vector<CompositingGovernanceSubject> subjects;
    auto append_subject =
        [&](Result<CompositingGovernanceSubject> subject_result) -> Result<void> {
        if (!subject_result.ok()) {
            return subject_result.error();
        }
        append_unique_governance_subject(subjects, std::move(subject_result).value());
        return {};
    };

    auto append_composition_subjects =
        [&](const StableId& composition_id, const StableId& version_id) -> Result<void> {
        auto composition_formal = composition(composition_id, version_id);
        if (!composition_formal.ok()) {
            return composition_formal.error();
        }
        HOLA_TRY(append_subject(build_governance_subject(composition_formal.value())));
        if (composition_formal.value().sequence_roundtrip.has_value()) {
            HOLA_TRY(append_subject(
                build_governance_subject(*composition_formal.value().sequence_roundtrip)));
        }
        for (const auto& nested_formal : composition_formal.value().nested_compositions) {
            HOLA_TRY(append_subject(build_governance_subject(nested_formal)));
        }
        return {};
    };

    auto append_shot_subjects =
        [&](const StableId& shot_id, const StableId& shot_container_version_id) -> Result<void> {
        auto shot_formal = shot(shot_id, shot_container_version_id);
        if (!shot_formal.ok()) {
            return shot_formal.error();
        }
        HOLA_TRY(append_subject(build_governance_subject(shot_formal.value())));
        for (const auto& shot_version_formal : shot_formal.value().versions) {
            HOLA_TRY(append_subject(build_governance_subject(shot_version_formal)));
        }
        return {};
    };

    for (const auto& composition_asset : database().all_compositions()) {
        for (const auto& archived : composition_asset->archived_versions()) {
            HOLA_TRY(append_composition_subjects(composition_asset->object_id(),
                                                 archived.version_id));
        }
        HOLA_TRY(
            append_composition_subjects(composition_asset->object_id(),
                                        composition_asset->version().version_id));
    }

    for (const auto& shot_container : database().all_shots()) {
        for (const auto& archived : shot_container->archived_versions()) {
            HOLA_TRY(append_shot_subjects(shot_container->object_id(),
                                          archived.version_id));
        }
        HOLA_TRY(
            append_shot_subjects(shot_container->object_id(),
                                 shot_container->version().version_id));
    }

    return subjects;
}

Result<std::vector<CompositingGovernanceSubject>>
CompositingObjectModel::governance_subjects_for_ticket(const StableId& ticket_id) const {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("governance ticket id cannot be nil",
                                        std::string(kObjectModelDomain));
    }
    auto ticket = database().approval_ticket(ticket_id);
    if (!ticket.ok()) {
        return ticket.error();
    }
    auto subject = governance_subject_for_object(ticket.value().target);
    if (!subject.ok()) {
        return subject.error();
    }
    return std::vector<CompositingGovernanceSubject>{std::move(subject).value()};
}

Result<std::vector<CompositingGovernanceSubject>>
CompositingObjectModel::governance_subjects_for_project(const StableId& project_id) const {
    auto objects = database().objects_for_project_anchor(project_id);
    if (!objects.ok()) {
        return objects.error();
    }
    return governance_subjects_for_objects(objects.value());
}

Result<std::vector<CompositingGovernanceSubject>>
CompositingObjectModel::governance_subjects_for_timeline(const StableId& timeline_id) const {
    auto objects = database().objects_for_timeline_anchor(timeline_id);
    if (!objects.ok()) {
        return objects.error();
    }
    return governance_subjects_for_objects(objects.value());
}

Result<std::vector<CompositingGovernanceSubject>>
CompositingObjectModel::governance_subjects_for_history(const StableId& history_id) const {
    auto objects = database().objects_for_history_anchor(history_id);
    if (!objects.ok()) {
        return objects.error();
    }
    return governance_subjects_for_objects(objects.value());
}

Result<std::vector<CompositingGovernanceSubject>>
CompositingObjectModel::governance_subjects_for_delivery(const StableId& delivery_id) const {
    auto objects = database().objects_for_delivery_anchor(delivery_id);
    if (!objects.ok()) {
        return objects.error();
    }
    return governance_subjects_for_objects(objects.value());
}

Result<CompositingFormalSnapshot> CompositingObjectModel::snapshot() const {
    CompositingFormalSnapshot formal_snapshot;
    auto append_subject = [&](Result<CompositingGovernanceSubject> subject_result) -> Result<void> {
        if (!subject_result.ok()) {
            return subject_result.error();
        }
        append_unique_governance_subject(formal_snapshot.governance_subjects,
                                         std::move(subject_result).value());
        return {};
    };

    for (const auto& composition_asset : database().all_compositions()) {
        auto composition_formal = composition(composition_asset->object_id());
        if (!composition_formal.ok()) {
            return composition_formal.error();
        }
        HOLA_TRY(append_subject(build_governance_subject(composition_formal.value())));
        if (composition_formal.value().sequence_roundtrip.has_value()) {
            formal_snapshot.sequence_roundtrips.push_back(
                *composition_formal.value().sequence_roundtrip);
            HOLA_TRY(append_subject(
                build_governance_subject(*composition_formal.value().sequence_roundtrip)));
        }
        for (const auto& nested : composition_formal.value().nested_compositions) {
            formal_snapshot.nested_compositions.push_back(nested);
            HOLA_TRY(append_subject(build_governance_subject(nested)));
        }
        for (const auto& version : composition_formal.value().versions) {
            formal_snapshot.composition_versions.push_back(version);
        }
        formal_snapshot.compositions.push_back(std::move(composition_formal).value());
    }

    for (const auto& shot_container : database().all_shots()) {
        auto shot_formal = shot(shot_container->object_id());
        if (!shot_formal.ok()) {
            return shot_formal.error();
        }
        HOLA_TRY(append_subject(build_governance_subject(shot_formal.value())));
        for (const auto& container_version : shot_formal.value().container_versions) {
            formal_snapshot.shot_container_versions.push_back(container_version);
            for (const auto& shot_version : container_version.shot_versions) {
                formal_snapshot.shot_versions.push_back(shot_version);
            }
        }
        for (const auto& shot_version : shot_formal.value().versions) {
            HOLA_TRY(append_subject(build_governance_subject(shot_version)));
        }
        auto shot_delivery_formal = shot_delivery(shot_container->object_id());
        if (shot_delivery_formal.ok()) {
            formal_snapshot.shot_deliveries.push_back(std::move(shot_delivery_formal).value());
        } else if (shot_delivery_formal.error().code() != StatusCode::NotFound) {
            return shot_delivery_formal.error();
        }
        formal_snapshot.shots.push_back(std::move(shot_formal).value());
    }

    HOLA_TRY(formal_snapshot.validate());
    return formal_snapshot;
}

Result<void> CompositingObjectModel::validate() const {
    HOLA_TRY(database().validate());
    auto formal_snapshot = snapshot();
    if (!formal_snapshot.ok()) {
        return formal_snapshot.error();
    }
    return formal_snapshot.value().validate();
}

Result<SequenceRoundtripFormalObject>
CompositingObjectModel::build_sequence_roundtrip_formal(
    const std::shared_ptr<CompositionAsset>& composition_asset,
    const CompositionVersionSnapshot& snapshot) const {
    if (!snapshot.sequence_roundtrip.has_value()) {
        return Status::not_found("composition version does not define a sequence roundtrip",
                                 std::string(kObjectModelDomain));
    }

    SequenceRoundtripFormalObject formal;
    formal.binding_id = snapshot.sequence_roundtrip->binding_id;
    auto roundtrip_version = build_embedded_version_boundary(
        *composition_asset,
        snapshot,
        formal.binding_id,
        [&](const CompositionVersionSnapshot& candidate) {
            return candidate.sequence_roundtrip.has_value() &&
                   candidate.sequence_roundtrip->binding_id == formal.binding_id;
        },
        "sequence roundtrip");
    if (!roundtrip_version.ok()) {
        return roundtrip_version.error();
    }
    formal.version = roundtrip_version.value();
    formal.roundtrip = make_roundtrip_ref(formal.binding_id);
    formal.roundtrip_version = make_roundtrip_ref(formal.binding_id,
                                                  snapshot.version.version_id);
    formal.composition = composition_asset->to_ref();
    auto composition_version = composition_asset->version_ref(snapshot.version.version_id);
    if (!composition_version.ok()) {
        return composition_version.error();
    }
    formal.composition_version = composition_version.value();
    formal.sequence = snapshot.sequence_roundtrip->sequence.with_version({});
    const StableId sequence_version_id = preferred_sequence_version_id(
        snapshot.sequence_roundtrip->sequence,
        snapshot.sequence_roundtrip->mode,
        snapshot.sequence_roundtrip->imported_version_id,
        snapshot.sequence_roundtrip->exported_version_id);
    if (!sequence_version_id.is_nil()) {
        formal.sequence_version = formal.sequence.with_version(sequence_version_id);
    }
    formal.mode = snapshot.sequence_roundtrip->mode;
    formal.time_map = snapshot.sequence_roundtrip->time_map;
    formal.imported_version_id = snapshot.sequence_roundtrip->imported_version_id;
    formal.exported_version_id = snapshot.sequence_roundtrip->exported_version_id;
    formal.lifecycle_route = snapshot.lifecycle_route;
    auto approval = build_discovered_approval_projection(formal.roundtrip,
                                                         formal.roundtrip_version);
    if (!approval.ok()) {
        return approval.error();
    }
    formal.approval = std::move(approval).value();
    HOLA_TRY(formal.validate());
    return formal;
}

Result<NestedCompositionFormalObject>
CompositingObjectModel::build_nested_composition_formal(
    const std::shared_ptr<CompositionAsset>& composition_asset,
    const CompositionVersionSnapshot& snapshot,
    const NestedCompositionLink& link) const {
    NestedCompositionFormalObject formal;
    formal.link_id = link.link_id;
    auto nested_version = build_embedded_version_boundary(
        *composition_asset,
        snapshot,
        formal.link_id,
        [&](const CompositionVersionSnapshot& candidate) {
            return std::any_of(candidate.nested_compositions.begin(),
                               candidate.nested_compositions.end(),
                               [&](const NestedCompositionLink& candidate_link) {
                                   return candidate_link.link_id == formal.link_id;
                               });
        },
        "nested composition");
    if (!nested_version.ok()) {
        return nested_version.error();
    }
    formal.version = nested_version.value();
    formal.nested_composition = make_nested_ref(link.link_id);
    formal.nested_composition_version = make_nested_ref(link.link_id,
                                                        snapshot.version.version_id);
    formal.parent_composition = composition_asset->to_ref();
    auto parent_version = composition_asset->version_ref(snapshot.version.version_id);
    if (!parent_version.ok()) {
        return parent_version.error();
    }
    formal.parent_composition_version = parent_version.value();
    formal.child_composition = link.composition.with_version({});
    formal.child_composition_version = link.composition;
    formal.time_map = link.time_map;
    formal.lifecycle_route = link.lifecycle_route.inherit_missing(snapshot.lifecycle_route);
    formal.collapse_transform = link.collapse_transform;
    formal.enabled = link.enabled;
    auto approval = build_approval_projection(formal.nested_composition,
                                              formal.nested_composition_version,
                                              link.formal_approval_ticket_ids,
                                              link.exact_version_approval_ticket_ids);
    if (!approval.ok()) {
        return approval.error();
    }
    formal.approval = std::move(approval).value();
    HOLA_TRY(formal.validate());
    return formal;
}

Result<CompositionVersionFormalObject>
CompositingObjectModel::build_composition_version_formal(
    const std::shared_ptr<CompositionAsset>& composition_asset,
    const CompositionVersionSnapshot& snapshot) const {
    CompositionVersionFormalObject formal;
    formal.composition_id = composition_asset->object_id();
    formal.composition_version_id = snapshot.version.version_id;
    formal.parent_composition_version_id = snapshot.version.parent_version_id;
    formal.version = snapshot.version;
    formal.composition = composition_asset->to_ref();
    auto composition_version = composition_asset->version_ref(snapshot.version.version_id);
    if (!composition_version.ok()) {
        return composition_version.error();
    }
    formal.composition_version = composition_version.value();
    formal.name = snapshot.name;
    formal.width = snapshot.width;
    formal.height = snapshot.height;
    formal.frame_rate = snapshot.frame_rate;
    formal.duration = snapshot.duration;
    if (snapshot.graph_document.is_valid()) {
        formal.graph_document = snapshot.graph_document.with_version({});
        formal.graph_document_version = snapshot.graph_document;
    }
    if (snapshot.sequence_roundtrip.has_value()) {
        formal.sequence_roundtrip_binding_id = snapshot.sequence_roundtrip->binding_id;
    }
    for (const auto& link : snapshot.nested_compositions) {
        append_unique_id(formal.nested_composition_link_ids, link.link_id);
        append_unique_id(formal.child_composition_ids, child_composition_id_for(link));
    }
    auto parents = parent_nested_compositions(formal.composition_id,
                                              formal.composition_version_id);
    if (!parents.ok()) {
        return parents.error();
    }
    for (const auto& parent_link : parents.value()) {
        append_unique_id(formal.parent_composition_ids,
                         parent_link.parent_composition.object_id);
    }
    auto shot_versions = shot_versions_for_composition(formal.composition_id,
                                                       formal.composition_version_id);
    if (!shot_versions.ok()) {
        return shot_versions.error();
    }
    for (const auto& shot_version_formal : shot_versions.value()) {
        append_unique_id(formal.shot_ids, shot_version_formal.shot_id);
    }
    auto shot_deliveries = shot_deliveries_for_composition(formal.composition_id,
                                                           formal.composition_version_id);
    if (!shot_deliveries.ok()) {
        return shot_deliveries.error();
    }
    formal.shot_deliveries = std::move(shot_deliveries).value();
    formal.lifecycle_route = snapshot.lifecycle_route;
    auto approval = build_approval_projection(formal.composition,
                                              formal.composition_version,
                                              composition_asset->approval_ticket_ids(),
                                              snapshot.approval_ticket_ids);
    if (!approval.ok()) {
        return approval.error();
    }
    formal.approval = std::move(approval).value();
    formal.current = composition_asset->version().version_id == formal.composition_version_id;
    formal.archived = !formal.current;
    HOLA_TRY(formal.validate());
    return formal;
}

Result<ShotContainerVersionFormalObject>
CompositingObjectModel::build_shot_container_version_formal(
    const std::shared_ptr<ShotContainer>& shot_container,
    const ShotContainerVersionSnapshot& container_snapshot,
    const node::ObjectRef& shot_ref,
    const node::ObjectRef& shot_container_version_ref) const {
    auto resolved_shot_container_version =
        shot_container->container_version_ref(container_snapshot.version.version_id);
    if (!resolved_shot_container_version.ok()) {
        return resolved_shot_container_version.error();
    }
    if (!shot_container_version_ref.matches_exact(resolved_shot_container_version.value())) {
        return Status::failed_precondition(
            "shot container version formal object exact-version ref does not match container snapshot version",
            std::string(kObjectModelDomain));
    }

    ShotContainerVersionFormalObject formal;
    formal.shot_id = shot_container->object_id();
    formal.shot_container_version_id = container_snapshot.version.version_id;
    formal.shot_version_lineage_id = container_snapshot.shot_version_lineage_id;
    formal.version = container_snapshot.version;
    formal.shot = shot_ref.with_version({});
    formal.shot_container_version = resolved_shot_container_version.value();
    formal.shot_code = container_snapshot.shot_code;
    formal.description = container_snapshot.description;
    formal.head_version_id = container_snapshot.head_version_id;
    formal.current_version_id = container_snapshot.current_version_id;
    formal.delivery_version_id = container_snapshot.delivery_version_id;
    formal.lifecycle_route = container_snapshot.lifecycle_route;
    formal.shot_versions.reserve(container_snapshot.versions.size());
    for (const auto& entry : container_snapshot.versions) {
        auto shot_version_formal = build_shot_version_formal(shot_container,
                                                             container_snapshot,
                                                             formal.shot,
                                                             formal.shot_container_version,
                                                             entry);
        if (!shot_version_formal.ok()) {
            return shot_version_formal.error();
        }
        formal.shot_versions.push_back(std::move(shot_version_formal).value());
    }
    auto approval = build_approval_projection(formal.shot,
                                              formal.shot_container_version,
                                              shot_container->approval_ticket_ids(),
                                              container_snapshot.approval_ticket_ids);
    if (!approval.ok()) {
        return approval.error();
    }
    formal.approval = std::move(approval).value();
    formal.current = shot_container->version().version_id == formal.shot_container_version_id;
    formal.archived = !formal.current;
    HOLA_TRY(formal.validate());
    return formal;
}

Result<ShotVersionFormalObject> CompositingObjectModel::build_shot_version_formal(
    const std::shared_ptr<ShotContainer>& shot_container,
    const ShotContainerVersionSnapshot& container_snapshot,
    const node::ObjectRef& shot_ref,
    const node::ObjectRef& shot_container_version_ref,
    const ShotVersionEntry& entry) const {
    auto resolved_shot_container_version =
        shot_container->container_version_ref(container_snapshot.version.version_id);
    if (!resolved_shot_container_version.ok()) {
        return resolved_shot_container_version.error();
    }
    if (!shot_container_version_ref.matches_exact(resolved_shot_container_version.value())) {
        return Status::failed_precondition(
            "shot version formal object shot container exact-version ref does not match container snapshot version",
            std::string(kObjectModelDomain));
    }

    ShotVersionFormalObject formal;
    formal.shot_id = shot_container->object_id();
    formal.shot_container_version_id = container_snapshot.version.version_id;
    formal.shot_version_lineage_id = shot_container->shot_version_lineage_id();
    formal.shot_version_id = entry.version.version_id;
    formal.version = entry.version;
    formal.parent_shot_version_id = entry.version.parent_version_id;
    formal.introduced_in_container_version_id = entry.introduced_in_container_version_id;
    formal.retired_in_container_version_id = entry.retired_in_container_version_id;
    formal.shot = shot_ref.with_version({});
    formal.shot_container_version = resolved_shot_container_version.value();
    formal.shot_version_identity = shot_container->shot_version_identity_ref();
    auto shot_version = shot_container->version_ref(entry.version.version_id);
    if (!shot_version.ok()) {
        return shot_version.error();
    }
    formal.shot_version = shot_version.value();
    formal.composition = entry.composition.with_version({});
    formal.composition_version = entry.composition;
    formal.lifecycle_route = entry.lifecycle_route.inherit_missing(container_snapshot.lifecycle_route);
    auto approval = build_discovered_approval_projection(formal.shot_version_identity,
                                                         formal.shot_version);
    if (!approval.ok()) {
        return approval.error();
    }
    formal.approval = std::move(approval).value();
    formal.retired = entry.retired;
    formal.current = container_snapshot.current_version_id == entry.version.version_id;
    formal.delivery_candidate = container_snapshot.delivery_version_id == entry.version.version_id &&
                                entry.is_delivery_candidate;
    formal.published = entry.is_published;
    HOLA_TRY(formal.validate());
    return formal;
}

Result<ShotDeliveryFormalObject> CompositingObjectModel::build_shot_delivery_formal(
    const ShotDeliveryManifest& manifest) const {
    HOLA_TRY(manifest.validate());

    auto shot_container = database().find_shot(manifest.shot_id);
    if (!shot_container) {
        return Status::not_found("shot was not found", std::string(kObjectModelDomain));
    }

    ShotDeliveryFormalObject formal;
    formal.shot_id = manifest.shot_id;
    formal.shot_container_version_id = manifest.shot_container_version_id;
    formal.shot_version_id = manifest.shot_version_id;
    formal.shot_version_lineage_id = manifest.shot_version_lineage_id;
    formal.composition_id = manifest.composition_id;
    formal.composition_version_id = manifest.composition_version_id;
    formal.shot_code = manifest.shot_code;
    formal.shot = manifest.shot;
    formal.shot_container_version = manifest.shot_container_version;
    formal.shot_version_identity = shot_container->shot_version_identity_ref();
    formal.shot_version = manifest.shot_version;
    formal.composition = manifest.composition;
    formal.composition_version = manifest.composition_version;
    formal.lifecycle_route = manifest.lifecycle_route;
    auto approval = build_approval_projection(formal.shot_version_identity,
                                              formal.shot_version,
                                              manifest.formal_approval_ticket_ids,
                                              manifest.exact_version_approval_ticket_ids);
    if (!approval.ok()) {
        return approval.error();
    }
    formal.approval = std::move(approval).value();
    formal.published = manifest.published;
    formal.delivery_candidate = manifest.delivery_candidate;
    HOLA_TRY(formal.validate());
    return formal;
}

Result<CompositingGovernanceSubject> CompositingObjectModel::build_governance_subject(
    const SequenceRoundtripFormalObject& roundtrip_formal) const {
    HOLA_TRY(roundtrip_formal.validate());

    CompositingGovernanceSubject subject;
    subject.formal_object = roundtrip_formal.roundtrip;
    subject.exact_object = roundtrip_formal.roundtrip_version;
    subject.version = roundtrip_formal.version;
    subject.lifecycle_route = roundtrip_formal.lifecycle_route;
    subject.approval = roundtrip_formal.approval;
    HOLA_TRY(subject.validate());
    return subject;
}

Result<CompositingGovernanceSubject> CompositingObjectModel::build_governance_subject(
    const NestedCompositionFormalObject& nested_formal) const {
    HOLA_TRY(nested_formal.validate());

    CompositingGovernanceSubject subject;
    subject.formal_object = nested_formal.nested_composition;
    subject.exact_object = nested_formal.nested_composition_version;
    subject.version = nested_formal.version;
    subject.lifecycle_route = nested_formal.lifecycle_route;
    subject.approval = nested_formal.approval;
    HOLA_TRY(subject.validate());
    return subject;
}

Result<CompositingGovernanceSubject> CompositingObjectModel::build_governance_subject(
    const CompositionFormalObject& composition_formal) const {
    HOLA_TRY(composition_formal.validate());

    CompositingGovernanceSubject subject;
    subject.formal_object = composition_formal.composition;
    subject.exact_object = composition_formal.composition_version;
    subject.version = composition_formal.version;
    subject.lifecycle_route = composition_formal.lifecycle_route;
    subject.approval = composition_formal.approval;
    HOLA_TRY(subject.validate());
    return subject;
}

Result<CompositingApprovalProjection> CompositingObjectModel::build_discovered_approval_projection(
    const node::ObjectRef& formal_object,
    const node::ObjectRef& exact_object) const {
    std::vector<StableId> formal_ticket_ids;
    std::vector<StableId> exact_ticket_ids;

    auto tickets = database().approval_tickets_for_object(formal_object);
    if (!tickets.ok()) {
        return tickets.error();
    }
    for (const auto& ticket : tickets.value()) {
        if (!ticket.target.same_identity(formal_object)) {
            continue;
        }
        if (ticket.target.has_version()) {
            if (ticket.target.matches_exact(exact_object)) {
                append_unique_id(exact_ticket_ids, ticket.ticket_id);
            }
            continue;
        }
        append_unique_id(formal_ticket_ids, ticket.ticket_id);
    }

    return build_approval_projection(formal_object,
                                     exact_object,
                                     formal_ticket_ids,
                                     exact_ticket_ids);
}

Result<CompositingGovernanceSubject> CompositingObjectModel::build_governance_subject(
    const ShotContainerFormalObject& shot_formal) const {
    HOLA_TRY(shot_formal.validate());

    CompositingGovernanceSubject subject;
    subject.formal_object = shot_formal.shot;
    subject.exact_object = shot_formal.shot_container_version;
    subject.version = shot_formal.version;
    subject.lifecycle_route = shot_formal.lifecycle_route;
    subject.approval = shot_formal.approval;
    HOLA_TRY(subject.validate());
    return subject;
}

Result<CompositingGovernanceSubject> CompositingObjectModel::build_governance_subject(
    const ShotVersionFormalObject& shot_version_formal) const {
    HOLA_TRY(shot_version_formal.validate());

    CompositingGovernanceSubject subject;
    subject.formal_object = shot_version_formal.shot_version_identity;
    subject.exact_object = shot_version_formal.shot_version;
    subject.version = shot_version_formal.version;
    subject.lifecycle_route = shot_version_formal.lifecycle_route;
    subject.approval = shot_version_formal.approval;
    HOLA_TRY(subject.validate());
    return subject;
}

Result<CompositingApprovalProjection> CompositingObjectModel::build_approval_projection(
    const node::ObjectRef& formal_object,
    const node::ObjectRef& exact_object,
    const std::vector<StableId>& formal_ticket_ids,
    const std::vector<StableId>& exact_ticket_ids) const {
    CompositingApprovalProjection projection;
    projection.formal_object = formal_object;
    projection.exact_object = exact_object;
    projection.formal_approval_ticket_ids = formal_ticket_ids;
    projection.exact_version_approval_ticket_ids = exact_ticket_ids;
    projection.attached_ticket_ids = merge_approval_ticket_ids(
        projection.formal_approval_ticket_ids,
        projection.exact_version_approval_ticket_ids);

    auto append_binding = [&](const StableId& ticket_id, bool attached_to_formal) -> Result<void> {
        auto ticket = database().approval_ticket(ticket_id);
        if (!ticket.ok()) {
            return ticket.error();
        }
        const auto& ticket_value = ticket.value();

        CompositingApprovalBinding binding;
        binding.ticket_id = ticket_value.ticket_id;
        binding.ticket = ticket_value.to_ref();
        binding.target = ticket_value.target;
        auto route = database().lifecycle_route_for_object(ticket_value.target);
        if (route.ok()) {
            binding.lifecycle_route = route.value();
        }
        binding.state = ticket_value.state;
        binding.workflow_name = ticket_value.workflow_name;
        binding.supersedes_ticket_id = ticket_value.supersedes_ticket_id;
        binding.approved_version_id = ticket_value.approved_version_id;
        binding.created_at = ticket_value.created_at;
        binding.updated_at = ticket_value.updated_at;
        binding.exact_target = ticket_value.target.has_version();
        binding.attached_to_formal_object = attached_to_formal;
        binding.attached_to_exact_object = !attached_to_formal;
        binding.terminal = ticket_value.is_terminal();
        HOLA_TRY(binding.validate());
        projection.bindings.push_back(std::move(binding));
        return {};
    };

    for (const auto& ticket_id : formal_ticket_ids) {
        HOLA_TRY(append_binding(ticket_id, true));
    }
    for (const auto& ticket_id : exact_ticket_ids) {
        HOLA_TRY(append_binding(ticket_id, false));
    }

    if (const auto* latest = projection.latest_binding()) {
        projection.resolved_state = latest->state;
    } else {
        projection.resolved_state = effects::ApprovalState::Draft;
    }
    HOLA_TRY(projection.validate());
    return projection;
}

Result<std::vector<CompositingGovernanceSubject>>
CompositingObjectModel::governance_subjects_for_objects(
    const std::vector<node::ObjectRef>& objects) const {
    std::vector<CompositingGovernanceSubject> subjects;
    subjects.reserve(objects.size());

    for (const auto& object : objects) {
        auto subject = governance_subject_for_object(object);
        if (!subject.ok()) {
            return subject.error();
        }
        append_unique_governance_subject(subjects, std::move(subject).value());
    }

    return subjects;
}

void register_compositing_object_model_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_named_type<CompositingApprovalBinding>("hola.compositing.CompositingApprovalBinding");
        register_named_type<CompositingApprovalProjection>(
            "hola.compositing.CompositingApprovalProjection");
        register_named_type<SequenceRoundtripFormalObject>(
            "hola.compositing.SequenceRoundtripFormalObject");
        register_named_type<NestedCompositionFormalObject>(
            "hola.compositing.NestedCompositionFormalObject");
        register_named_type<ShotVersionFormalObject>("hola.compositing.ShotVersionFormalObject");
        register_named_type<ShotDeliveryFormalObject>("hola.compositing.ShotDeliveryFormalObject");
        register_named_type<CompositionVersionFormalObject>(
            "hola.compositing.CompositionVersionFormalObject");
        register_named_type<CompositionFormalObject>("hola.compositing.CompositionFormalObject");
        register_named_type<ShotContainerVersionFormalObject>(
            "hola.compositing.ShotContainerVersionFormalObject");
        register_named_type<ShotContainerFormalObject>(
            "hola.compositing.ShotContainerFormalObject");
        register_named_type<CompositingGovernanceSubject>(
            "hola.compositing.CompositingGovernanceSubject");
        register_named_type<CompositingFormalSnapshot>("hola.compositing.CompositingFormalSnapshot");
        register_named_type<CompositingObjectModel>("hola.compositing.CompositingObjectModel");
    });
}

} // namespace hola::compositing
