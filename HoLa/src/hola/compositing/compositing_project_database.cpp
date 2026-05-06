#include "hola/compositing/compositing_project_database.h"

#include "hola/core/type_meta.h"

#include <algorithm>
#include <functional>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hola::compositing {
namespace {

constexpr std::string_view kProjectDatabaseDomain = "compositing.project_database";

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

void append_unique_id(std::vector<StableId>& values, const StableId& value) {
    if (!value.is_nil() && !contains_id(values, value)) {
        values.push_back(value);
    }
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

std::vector<StableId> merge_approval_ticket_ids(const std::vector<StableId>& formal_ticket_ids,
                                                const std::vector<StableId>& exact_ticket_ids) {
    std::vector<StableId> merged_ticket_ids = formal_ticket_ids;
    for (const auto& ticket_id : exact_ticket_ids) {
        append_unique_id(merged_ticket_ids, ticket_id);
    }
    return merged_ticket_ids;
}

bool contains_exact_ref(const std::vector<node::ObjectRef>& refs, const node::ObjectRef& ref) {
    return std::any_of(refs.begin(), refs.end(), [&](const node::ObjectRef& existing) {
        return existing.matches_exact(ref);
    });
}

void append_unique_ref(std::vector<node::ObjectRef>& refs, const node::ObjectRef& ref) {
    if (!contains_exact_ref(refs, ref)) {
        refs.push_back(ref);
    }
}

void add_anchor_binding(
    std::unordered_map<StableId, std::vector<node::ObjectRef>, StableIdHash>& bindings,
    const node::LifecycleAnchor& anchor,
    const node::ObjectRef& object) {
    if (!anchor.is_valid() || anchor.object_id.is_nil()) {
        return;
    }
    append_unique_ref(bindings[anchor.object_id], object);
}

void add_route_bindings(CompositingProjectDatabase::RelationshipIndexes& indexes,
                        const node::ObjectRef& object,
                        const node::ObjectLifecycleRoute& route) {
    add_anchor_binding(indexes.project_bindings, route.project, object);
    add_anchor_binding(indexes.timeline_bindings, route.timeline, object);
    add_anchor_binding(indexes.history_bindings, route.history, object);
    add_anchor_binding(indexes.delivery_bindings, route.delivery, object);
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
        return !exported_version_id.is_nil() ? exported_version_id
                                             : imported_version_id;
    case SequenceRoundtripMode::Detached:
    default:
        return {};
    }
}

struct DiscoveredApprovalTicketIds {
    std::vector<StableId> formal;
    std::vector<StableId> exact;
};

Result<DiscoveredApprovalTicketIds> collect_discovered_approval_ticket_ids(
    const node::ObjectRef& formal_object,
    const node::ObjectRef& exact_object,
    const effects::ApprovalGovernanceHub* approval_hub) {
    HOLA_TRY(formal_object.validate());
    HOLA_TRY(exact_object.validate());

    DiscoveredApprovalTicketIds ticket_ids;
    if (approval_hub == nullptr) {
        return ticket_ids;
    }

    for (const auto& ticket : approval_hub->tickets_for_object(formal_object)) {
        if (!ticket || !ticket->target.same_identity(formal_object)) {
            continue;
        }
        if (ticket->target.has_version()) {
            if (ticket->target.matches_exact(exact_object)) {
                append_unique_id(ticket_ids.exact, ticket->ticket_id);
            }
            continue;
        }
        append_unique_id(ticket_ids.formal, ticket->ticket_id);
    }

    return ticket_ids;
}

template <typename MatchFn>
Result<std::pair<std::shared_ptr<CompositionAsset>, CompositionVersionSnapshot>>
resolve_composition_snapshot_for_embedded_object(const CompositingProjectDatabase& database,
                                                 const StableId& version_id,
                                                 MatchFn&& matches_snapshot,
                                                 std::string_view label) {
    for (const auto& composition : database.all_compositions()) {
        const auto current = composition->current_version_snapshot();
        if (matches_snapshot(current) &&
            (version_id.is_nil() || current.version.version_id == version_id)) {
            return std::make_pair(composition, current);
        }

        if (version_id.is_nil()) {
            continue;
        }

        for (const auto& snapshot : composition->archived_version_snapshots()) {
            if (snapshot.version.version_id != version_id || !matches_snapshot(snapshot)) {
                continue;
            }
            return std::make_pair(composition, snapshot);
        }
    }

    return Status::not_found(std::string(label) + " was not found",
                             std::string(kProjectDatabaseDomain));
}

Result<node::ObjectLifecycleRoute> resolve_shot_version_lifecycle_route(
    const ShotContainer& shot,
    const StableId& shot_version_id) {
    node::ObjectLifecycleRoute fallback_route;
    bool has_fallback_route = false;
    node::ObjectLifecycleRoute introduced_route;

    auto consider_snapshot = [&](const ShotContainerVersionSnapshot& snapshot) {
        const auto found = std::find_if(
            snapshot.versions.begin(), snapshot.versions.end(),
            [&](const ShotVersionEntry& entry) {
                return entry.version.version_id == shot_version_id;
            });
        if (found == snapshot.versions.end()) {
            return false;
        }

        const auto effective_route =
            found->lifecycle_route.inherit_missing(snapshot.lifecycle_route);
        if (!has_fallback_route) {
            fallback_route = effective_route;
            has_fallback_route = true;
        }
        if (found->introduced_in_container_version_id != snapshot.version.version_id) {
            return false;
        }

        introduced_route = effective_route;
        return true;
    };

    for (const auto& snapshot : shot.archived_container_version_snapshots()) {
        if (consider_snapshot(snapshot)) {
            return introduced_route;
        }
    }

    const auto current_snapshot = shot.current_container_version_snapshot();
    if (consider_snapshot(current_snapshot)) {
        return introduced_route;
    }

    if (has_fallback_route) {
        return fallback_route;
    }

    return Status::not_found("shot version was not found",
                             std::string(kProjectDatabaseDomain));
}

std::shared_ptr<ShotContainer> find_shot_by_version_lineage(
    const CompositingProjectDatabase& database,
    const StableId& shot_version_lineage_id) {
    if (shot_version_lineage_id.is_nil()) {
        return nullptr;
    }

    for (const auto& shot : database.all_shots()) {
        if (shot && shot->shot_version_lineage_id() == shot_version_lineage_id) {
            return shot;
        }
    }
    return nullptr;
}

Result<StableId> default_approved_version_id_for_target(
    const CompositingProjectDatabase& database,
    const node::ObjectRef& target) {
    HOLA_TRY(target.validate());

    switch (target.kind) {
    case node::ObjectKind::Composition: {
        auto composition = database.find_composition(target.object_id);
        if (!composition) {
            return Status::not_found("composition approval target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        return target.has_version() ? target.version_id : composition->version().version_id;
    }
    case node::ObjectKind::CompositionRoundtrip: {
        if (target.has_version()) {
            return target.version_id;
        }
        auto resolved = resolve_composition_snapshot_for_embedded_object(
            database,
            {},
            [&](const CompositionVersionSnapshot& snapshot) {
                return snapshot.sequence_roundtrip.has_value() &&
                       snapshot.sequence_roundtrip->binding_id == target.object_id;
            },
            "sequence roundtrip approval target");
        if (!resolved.ok()) {
            return resolved.error();
        }
        return resolved.value().second.version.version_id;
    }
    case node::ObjectKind::NestedComposition: {
        if (target.has_version()) {
            return target.version_id;
        }
        auto resolved = resolve_composition_snapshot_for_embedded_object(
            database,
            {},
            [&](const CompositionVersionSnapshot& snapshot) {
                return std::any_of(snapshot.nested_compositions.begin(),
                                   snapshot.nested_compositions.end(),
                                   [&](const NestedCompositionLink& link) {
                                       return link.link_id == target.object_id;
                                   });
            },
            "nested composition approval target");
        if (!resolved.ok()) {
            return resolved.error();
        }
        return resolved.value().second.version.version_id;
    }
    case node::ObjectKind::ShotContainer: {
        auto shot = database.find_shot(target.object_id);
        if (!shot) {
            return Status::not_found("shot approval target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        return target.has_version() ? target.version_id : shot->version().version_id;
    }
    case node::ObjectKind::ShotVersion: {
        if (target.has_version()) {
            return target.version_id;
        }
        auto shot = find_shot_by_version_lineage(database, target.object_id);
        if (!shot) {
            return Status::not_found("shot version approval target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        const auto snapshot = shot->current_container_version_snapshot();
        if (snapshot.current_version_id.is_nil()) {
            return Status::failed_precondition(
                "shot version approval target does not expose a current exact version",
                std::string(kProjectDatabaseDomain));
        }
        return snapshot.current_version_id;
    }
    default:
        return Status::unsupported("approval target kind is not supported",
                                   std::string(kProjectDatabaseDomain));
    }
}

Result<void> validate_approved_version_id_for_target(
    const CompositingProjectDatabase& database,
    const node::ObjectRef& target,
    const StableId& approved_version_id) {
    HOLA_TRY(target.validate());
    if (approved_version_id.is_nil()) {
        return {};
    }

    switch (target.kind) {
    case node::ObjectKind::Composition: {
        auto composition = database.find_composition(target.object_id);
        if (!composition) {
            return Status::not_found("composition approval target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        if (target.has_version() && approved_version_id != target.version_id) {
            return Status::failed_precondition(
                "approved composition version must match the exact approval target version",
                std::string(kProjectDatabaseDomain));
        }
        if (composition->find_version(approved_version_id) == nullptr) {
            return Status::not_found("approved composition version was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        return {};
    }
    case node::ObjectKind::CompositionRoundtrip: {
        if (target.has_version() && approved_version_id != target.version_id) {
            return Status::failed_precondition(
                "approved sequence roundtrip version must match the exact approval target version",
                std::string(kProjectDatabaseDomain));
        }
        auto resolved = resolve_composition_snapshot_for_embedded_object(
            database,
            approved_version_id,
            [&](const CompositionVersionSnapshot& snapshot) {
                return snapshot.sequence_roundtrip.has_value() &&
                       snapshot.sequence_roundtrip->binding_id == target.object_id;
            },
            "approved sequence roundtrip version");
        if (!resolved.ok()) {
            return resolved.error();
        }
        return {};
    }
    case node::ObjectKind::NestedComposition: {
        if (target.has_version() && approved_version_id != target.version_id) {
            return Status::failed_precondition(
                "approved nested composition version must match the exact approval target version",
                std::string(kProjectDatabaseDomain));
        }
        auto resolved = resolve_composition_snapshot_for_embedded_object(
            database,
            approved_version_id,
            [&](const CompositionVersionSnapshot& snapshot) {
                return std::any_of(snapshot.nested_compositions.begin(),
                                   snapshot.nested_compositions.end(),
                                   [&](const NestedCompositionLink& link) {
                                       return link.link_id == target.object_id;
                                   });
            },
            "approved nested composition version");
        if (!resolved.ok()) {
            return resolved.error();
        }
        return {};
    }
    case node::ObjectKind::ShotContainer: {
        auto shot = database.find_shot(target.object_id);
        if (!shot) {
            return Status::not_found("shot approval target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        if (target.has_version() && approved_version_id != target.version_id) {
            return Status::failed_precondition(
                "approved shot container version must match the exact approval target version",
                std::string(kProjectDatabaseDomain));
        }
        if (shot->find_container_version(approved_version_id) == nullptr) {
            return Status::not_found("approved shot container version was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        return {};
    }
    case node::ObjectKind::ShotVersion: {
        auto shot = find_shot_by_version_lineage(database, target.object_id);
        if (!shot) {
            return Status::not_found("shot version approval target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        if (target.has_version() && approved_version_id != target.version_id) {
            return Status::failed_precondition(
                "approved shot version must match the exact approval target version",
                std::string(kProjectDatabaseDomain));
        }
        if (shot->find_version(approved_version_id) == nullptr) {
            return Status::not_found("approved shot version was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        return {};
    }
    default:
        return Status::unsupported("approval target kind is not supported",
                                   std::string(kProjectDatabaseDomain));
    }
}

bool composition_is_nested_in_any_snapshot(const CompositingProjectDatabase& database,
                                           const StableId& composition_id) {
    for (const auto& parent : database.all_compositions()) {
        auto snapshot_references_target = [&](const CompositionVersionSnapshot& snapshot) {
            return std::any_of(snapshot.nested_compositions.begin(),
                               snapshot.nested_compositions.end(),
                               [&](const NestedCompositionLink& link) {
                                   return link.composition.is_internal() &&
                                          link.composition.object_id == composition_id;
                               });
        };

        if (snapshot_references_target(parent->current_version_snapshot())) {
            return true;
        }
        if (std::any_of(parent->archived_version_snapshots().begin(),
                        parent->archived_version_snapshots().end(),
                        snapshot_references_target)) {
            return true;
        }
    }
    return false;
}

bool ticket_less(const std::shared_ptr<effects::ApprovalTicket>& lhs,
                 const std::shared_ptr<effects::ApprovalTicket>& rhs) {
    if (!lhs) {
        return static_cast<bool>(rhs);
    }
    if (!rhs) {
        return false;
    }
    if (lhs->updated_at != rhs->updated_at) {
        return lhs->updated_at < rhs->updated_at;
    }
    if (lhs->created_at != rhs->created_at) {
        return lhs->created_at < rhs->created_at;
    }
    return lhs->ticket_id < rhs->ticket_id;
}

std::shared_ptr<effects::ApprovalTicket> latest_effective_ticket(
    const std::vector<std::shared_ptr<effects::ApprovalTicket>>& tickets) {
    std::unordered_set<StableId, StableIdHash> superseded_ticket_ids;
    for (const auto& ticket : tickets) {
        if (ticket && !ticket->supersedes_ticket_id.is_nil()) {
            superseded_ticket_ids.insert(ticket->supersedes_ticket_id);
        }
    }

    std::shared_ptr<effects::ApprovalTicket> latest;
    auto consider = [&](const std::shared_ptr<effects::ApprovalTicket>& ticket) {
        if (!ticket) {
            return;
        }
        if (!latest || ticket_less(latest, ticket)) {
            latest = ticket;
        }
    };

    for (const auto& ticket : tickets) {
        if (!ticket ||
            superseded_ticket_ids.find(ticket->ticket_id) != superseded_ticket_ids.end()) {
            continue;
        }
        consider(ticket);
    }
    if (latest) {
        return latest;
    }

    for (const auto& ticket : tickets) {
        consider(ticket);
    }
    return latest;
}

bool target_matches_exactness(const node::ObjectRef& expected, const node::ObjectRef& actual) {
    if (!actual.same_identity(expected)) {
        return false;
    }
    if (expected.has_version()) {
        return actual.matches_exact(expected);
    }
    return !actual.has_version();
}

bool is_discovered_compositing_target(const node::ObjectRef& object) {
    return object.kind == node::ObjectKind::CompositionRoundtrip ||
           object.kind == node::ObjectKind::NestedComposition ||
           (object.kind == node::ObjectKind::ShotVersion && !object.has_version());
}

Result<effects::ApprovalState> resolve_approval_state(
    const std::vector<StableId>& ticket_ids,
    const effects::ApprovalGovernanceHub* approval_hub) {
    if (ticket_ids.empty()) {
        return effects::ApprovalState::Draft;
    }
    if (approval_hub == nullptr) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    std::vector<std::shared_ptr<effects::ApprovalTicket>> tickets;
    tickets.reserve(ticket_ids.size());
    for (const auto& ticket_id : ticket_ids) {
        auto ticket = approval_hub->find_ticket(ticket_id);
        if (!ticket) {
            return Status::not_found("approval ticket was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        tickets.push_back(std::move(ticket));
    }
    auto latest = latest_effective_ticket(tickets);
    return latest ? Result<effects::ApprovalState>(latest->state)
                  : Result<effects::ApprovalState>(effects::ApprovalState::Draft);
}

Result<effects::ApprovalState> resolve_discovered_approval_state(
    const node::ObjectRef& object,
    bool exact_target,
    const effects::ApprovalGovernanceHub* approval_hub) {
    HOLA_TRY(object.validate());
    if (approval_hub == nullptr) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    std::vector<std::shared_ptr<effects::ApprovalTicket>> candidates;
    for (const auto& ticket : approval_hub->tickets_for_object(object)) {
        if (!ticket) {
            continue;
        }
        if (exact_target) {
            if (!ticket->target.has_version() || !ticket->target.matches_exact(object)) {
                continue;
            }
        } else {
            if (ticket->target.has_version() ||
                !ticket->target.matches_exact(object.with_version({}))) {
                continue;
            }
        }
        candidates.push_back(ticket);
    }

    auto latest = latest_effective_ticket(candidates);
    return latest ? Result<effects::ApprovalState>(latest->state)
                  : Result<effects::ApprovalState>(effects::ApprovalState::Draft);
}

Result<StableId> open_discovered_ticket(const node::ObjectRef& target,
                                        std::string workflow_name,
                                        StableId supersedes_ticket_id,
                                        effects::ApprovalGovernanceHub* approval_hub) {
    HOLA_TRY(target.validate());
    if (approval_hub == nullptr) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto ticket = approval_hub->create_ticket(target,
                                              std::move(workflow_name),
                                              supersedes_ticket_id);
    if (!ticket.ok()) {
        return ticket.error();
    }
    return ticket.value()->ticket_id;
}

Result<void> remove_approval_tickets_for_object(effects::ApprovalGovernanceHub* approval_hub,
                                                const node::ObjectRef& object) {
    if (approval_hub == nullptr) {
        return {};
    }
    auto removed = approval_hub->remove_tickets_for_object(object);
    if (!removed.ok()) {
        return removed.error();
    }
    return {};
}

Result<void> remove_approval_tickets_for_exact_targets(
    effects::ApprovalGovernanceHub* approval_hub,
    std::initializer_list<node::ObjectRef> targets) {
    if (approval_hub == nullptr) {
        return {};
    }

    std::vector<node::ObjectRef> valid_targets;
    valid_targets.reserve(targets.size());
    for (const auto& target : targets) {
        if (!target.is_valid()) {
            continue;
        }
        HOLA_TRY(target.validate());
        valid_targets.push_back(target);
    }
    if (valid_targets.empty()) {
        return {};
    }

    for (const auto& ticket : approval_hub->all_tickets()) {
        if (!ticket) {
            continue;
        }
        const bool remove_ticket = std::any_of(valid_targets.begin(),
                                               valid_targets.end(),
                                               [&](const node::ObjectRef& target) {
                                                   return ticket->target.matches_exact(target);
                                               });
        if (!remove_ticket) {
            continue;
        }
        auto removed = approval_hub->remove_ticket(ticket->ticket_id);
        if (!removed.ok()) {
            return removed.error();
        }
    }
    return {};
}

Result<void> remove_live_discovered_approval_tickets(effects::ApprovalGovernanceHub* approval_hub,
                                                     const node::ObjectRef& formal_object,
                                                     const node::ObjectRef& exact_object) {
    return remove_approval_tickets_for_exact_targets(
        approval_hub,
        {formal_object, exact_object});
}

Result<void> remove_composition_approval_tickets(effects::ApprovalGovernanceHub* approval_hub,
                                                 const std::shared_ptr<CompositionAsset>& composition) {
    if (!composition) {
        return {};
    }

    HOLA_TRY(remove_approval_tickets_for_object(approval_hub, composition->to_ref()));

    auto remove_snapshot_tickets = [&](const CompositionVersionSnapshot& snapshot) -> Result<void> {
        if (snapshot.sequence_roundtrip.has_value()) {
            HOLA_TRY(remove_approval_tickets_for_object(
                approval_hub,
                make_roundtrip_ref(snapshot.sequence_roundtrip->binding_id)));
        }
        for (const auto& link : snapshot.nested_compositions) {
            HOLA_TRY(remove_approval_tickets_for_object(approval_hub, make_nested_ref(link.link_id)));
        }
        return {};
    };

    HOLA_TRY(remove_snapshot_tickets(composition->current_version_snapshot()));
    for (const auto& snapshot : composition->archived_version_snapshots()) {
        HOLA_TRY(remove_snapshot_tickets(snapshot));
    }
    return {};
}

Result<void> remove_shot_approval_tickets(effects::ApprovalGovernanceHub* approval_hub,
                                          const std::shared_ptr<ShotContainer>& shot) {
    if (!shot) {
        return {};
    }

    HOLA_TRY(remove_approval_tickets_for_object(approval_hub, shot->to_ref()));
    HOLA_TRY(remove_approval_tickets_for_object(approval_hub,
                                                shot->shot_version_identity_ref()));
    return {};
}

Result<void> require_project_binding(const node::ObjectLifecycleRoute& route,
                                     std::string_view subject_name) {
    if (!route.has_project_binding()) {
        return Status::failed_precondition(
            std::string(subject_name) + " must be bound to a project lifecycle anchor",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

bool reaches_target(const std::unordered_map<StableId, std::vector<StableId>, StableIdHash>& graph,
                    const StableId& start,
                    const StableId& target) {
    if (start.is_nil() || target.is_nil()) {
        return false;
    }

    std::unordered_map<StableId, bool, StableIdHash> visited;
    std::function<bool(const StableId&)> visit = [&](const StableId& node_id) -> bool {
        if (node_id == target) {
            return true;
        }
        auto [it, inserted] = visited.emplace(node_id, true);
        if (!inserted) {
            return false;
        }
        const auto found = graph.find(node_id);
        if (found == graph.end()) {
            return false;
        }
        return std::any_of(found->second.begin(), found->second.end(), visit);
    };

    return visit(start);
}

std::string make_object_identity_key(const node::ObjectRef& object) {
    std::string key = std::string(node::object_kind_name(object.kind));
    key.push_back('|');
    if (object.is_internal()) {
        key += object.object_id.to_string();
    } else {
        key += object.interface_name;
        key.push_back('|');
        key += object.external_locator;
    }
    return key;
}

template <typename SnapshotCollection>
Result<void> validate_unique_graph_binding(const StableId& composition_id,
                                           const SnapshotCollection& snapshots,
                                           std::unordered_map<std::string, StableId>& owners) {
    for (const auto& snapshot : snapshots) {
        if (!snapshot.graph_document.is_valid()) {
            continue;
        }
        const std::string key = make_object_identity_key(snapshot.graph_document);
        const auto [it, inserted] = owners.emplace(key, composition_id);
        if (!inserted && it->second != composition_id) {
            return Status(StatusCode::AlreadyExists,
                          "graph document is already bound to another composition",
                          std::string(kProjectDatabaseDomain));
        }
    }
    return {};
}

template <typename SnapshotCollection>
Result<void> validate_unique_sequence_binding(const StableId& composition_id,
                                              const SnapshotCollection& snapshots,
                                              std::unordered_map<std::string, StableId>& owners) {
    for (const auto& snapshot : snapshots) {
        if (!snapshot.sequence_roundtrip.has_value()) {
            continue;
        }
        const std::string key = make_object_identity_key(snapshot.sequence_roundtrip->sequence);
        const auto [it, inserted] = owners.emplace(key, composition_id);
        if (!inserted && it->second != composition_id) {
            return Status(StatusCode::AlreadyExists,
                          "sequence roundtrip target is already bound to another composition",
                          std::string(kProjectDatabaseDomain));
        }
    }
    return {};
}

} // namespace

Result<void> ShotDeliveryManifest::validate() const {
    if (shot_id.is_nil()) {
        return Status::invalid_argument("shot delivery manifest shot id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (shot_container_version_id.is_nil()) {
        return Status::invalid_argument(
            "shot delivery manifest shot container version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version_id.is_nil()) {
        return Status::invalid_argument("shot delivery manifest shot version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (shot_version_lineage_id.is_nil()) {
        return Status::invalid_argument(
            "shot delivery manifest shot version lineage id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (composition_id.is_nil()) {
        return Status::invalid_argument("shot delivery manifest composition id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (composition_version_id.is_nil()) {
        return Status::invalid_argument(
            "shot delivery manifest composition version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(shot.validate());
    HOLA_TRY(shot_container_version.validate());
    HOLA_TRY(shot_version.validate());
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());
    if (!is_formal_shot_ref(shot) ||
        !is_exact_shot_container_ref(shot_container_version) ||
        shot_version.kind != node::ObjectKind::ShotVersion ||
        composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition("shot delivery manifest references invalid object kinds",
                                           std::string(kProjectDatabaseDomain));
    }
    if (shot.object_id != shot_id ||
        shot_container_version.object_id != shot_id ||
        shot_container_version.version_id != shot_container_version_id) {
        return Status::failed_precondition(
            "shot delivery manifest shot refs do not match the selected shot container version",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version.object_id != shot_version_lineage_id ||
        !shot_version.has_version() ||
        shot_version.version_id != shot_version_id) {
        return Status::failed_precondition(
            "shot delivery manifest shot version ref must target the selected exact shot version",
            std::string(kProjectDatabaseDomain));
    }
    if (composition.object_id != composition_id || composition.has_version()) {
        return Status::failed_precondition(
            "shot delivery manifest composition ref must target the versionless composition",
            std::string(kProjectDatabaseDomain));
    }
    if (composition_version.object_id != composition_id ||
        !composition_version.has_version() ||
        composition_version.version_id != composition_version_id) {
        return Status::failed_precondition(
            "shot delivery manifest composition version ref must target the selected exact composition version",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_code.empty()) {
        return Status::invalid_argument("shot delivery manifest shot code cannot be empty",
                                        std::string(kProjectDatabaseDomain));
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    const auto merged_approval_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (approval_ticket_ids != merged_approval_ticket_ids) {
        return Status::failed_precondition(
            "shot delivery manifest approval_ticket_ids must merge formal and exact-version approvals",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

Result<void> CompositionGovernanceManifest::validate() const {
    if (composition_id.is_nil()) {
        return Status::invalid_argument("composition governance manifest composition id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (composition_version_id.is_nil()) {
        return Status::invalid_argument(
            "composition governance manifest composition version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());
    if (graph_document.is_valid()) {
        HOLA_TRY(graph_document.validate());
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    if (sequence_roundtrip.has_value()) {
        HOLA_TRY(sequence_roundtrip->validate());
    }
    for (const auto& link : nested_compositions) {
        HOLA_TRY(link.validate());
    }
    const auto merged_approval_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (approval_ticket_ids != merged_approval_ticket_ids) {
        return Status::failed_precondition(
            "composition governance manifest approval_ticket_ids must merge formal and exact-version approvals",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

Result<void> SequenceRoundtripGovernanceManifest::validate() const {
    if (binding_id.is_nil()) {
        return Status::invalid_argument(
            "sequence roundtrip governance manifest binding id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (composition_id.is_nil()) {
        return Status::invalid_argument(
            "sequence roundtrip governance manifest composition id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (composition_version_id.is_nil()) {
        return Status::invalid_argument(
            "sequence roundtrip governance manifest composition version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }

    HOLA_TRY(roundtrip.validate());
    HOLA_TRY(roundtrip_version.validate());
    HOLA_TRY(composition.validate());
    HOLA_TRY(composition_version.validate());

    if (sequence.is_valid()) {
        HOLA_TRY(sequence.validate());
    }
    if (sequence_version.is_valid()) {
        HOLA_TRY(sequence_version.validate());
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }

    if (roundtrip.kind != node::ObjectKind::CompositionRoundtrip ||
        roundtrip_version.kind != node::ObjectKind::CompositionRoundtrip ||
        composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition(
            "sequence roundtrip governance manifest references invalid object kinds",
            std::string(kProjectDatabaseDomain));
    }
    if (roundtrip.object_id != binding_id || roundtrip.has_version()) {
        return Status::failed_precondition(
            "sequence roundtrip governance manifest roundtrip ref must target the versionless binding object",
            std::string(kProjectDatabaseDomain));
    }
    if (roundtrip_version.object_id != binding_id ||
        !roundtrip_version.has_version() ||
        roundtrip_version.version_id != composition_version_id) {
        return Status::failed_precondition(
            "sequence roundtrip governance manifest roundtrip version ref must target the selected host composition version",
            std::string(kProjectDatabaseDomain));
    }
    if (composition.object_id != composition_id || composition.has_version()) {
        return Status::failed_precondition(
            "sequence roundtrip governance manifest composition ref must target the versionless host composition",
            std::string(kProjectDatabaseDomain));
    }
    if (composition_version.object_id != composition_id ||
        !composition_version.has_version() ||
        composition_version.version_id != composition_version_id) {
        return Status::failed_precondition(
            "sequence roundtrip governance manifest composition version ref must target the selected host composition version",
            std::string(kProjectDatabaseDomain));
    }

    SequenceRoundtripBinding binding;
    binding.binding_id = binding_id;
    binding.sequence = sequence;
    binding.mode = mode;
    binding.time_map = time_map;
    binding.imported_version_id = imported_version_id;
    binding.exported_version_id = exported_version_id;
    HOLA_TRY(binding.validate());

    if (sequence_version.is_valid()) {
        if (!sequence.same_identity(sequence_version) || !sequence_version.has_version()) {
            return Status::failed_precondition(
                "sequence roundtrip governance manifest sequence refs must share the same identity and the exact ref must carry a version",
                std::string(kProjectDatabaseDomain));
        }
    }

    const auto merged_approval_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (approval_ticket_ids != merged_approval_ticket_ids) {
        return Status::failed_precondition(
            "sequence roundtrip governance manifest approval_ticket_ids must merge formal and exact-version approvals",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

Result<void> NestedCompositionGovernanceManifest::validate() const {
    if (link_id.is_nil()) {
        return Status::invalid_argument(
            "nested composition governance manifest link id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (parent_composition_id.is_nil()) {
        return Status::invalid_argument(
            "nested composition governance manifest parent composition id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (parent_composition_version_id.is_nil()) {
        return Status::invalid_argument(
            "nested composition governance manifest parent composition version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (child_composition_id.is_nil()) {
        return Status::invalid_argument(
            "nested composition governance manifest child composition id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (child_composition_version_id.is_nil()) {
        return Status::invalid_argument(
            "nested composition governance manifest child composition version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }

    HOLA_TRY(nested_composition.validate());
    HOLA_TRY(nested_composition_version.validate());
    HOLA_TRY(parent_composition.validate());
    HOLA_TRY(parent_composition_version.validate());
    HOLA_TRY(child_composition.validate());
    HOLA_TRY(child_composition_version.validate());
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }

    if (nested_composition.kind != node::ObjectKind::NestedComposition ||
        nested_composition_version.kind != node::ObjectKind::NestedComposition ||
        parent_composition.kind != node::ObjectKind::Composition ||
        parent_composition_version.kind != node::ObjectKind::Composition ||
        child_composition.kind != node::ObjectKind::Composition ||
        child_composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition(
            "nested composition governance manifest references invalid object kinds",
            std::string(kProjectDatabaseDomain));
    }
    if (nested_composition.object_id != link_id || nested_composition.has_version()) {
        return Status::failed_precondition(
            "nested composition governance manifest nested ref must target the versionless link object",
            std::string(kProjectDatabaseDomain));
    }
    if (nested_composition_version.object_id != link_id ||
        !nested_composition_version.has_version() ||
        nested_composition_version.version_id != parent_composition_version_id) {
        return Status::failed_precondition(
            "nested composition governance manifest nested version ref must target the selected parent composition version",
            std::string(kProjectDatabaseDomain));
    }
    if (parent_composition.object_id != parent_composition_id || parent_composition.has_version()) {
        return Status::failed_precondition(
            "nested composition governance manifest parent composition ref must target the versionless host composition",
            std::string(kProjectDatabaseDomain));
    }
    if (parent_composition_version.object_id != parent_composition_id ||
        !parent_composition_version.has_version() ||
        parent_composition_version.version_id != parent_composition_version_id) {
        return Status::failed_precondition(
            "nested composition governance manifest parent composition version ref must target the selected host version",
            std::string(kProjectDatabaseDomain));
    }
    if (child_composition.object_id != child_composition_id || child_composition.has_version()) {
        return Status::failed_precondition(
            "nested composition governance manifest child composition ref must target the versionless child composition",
            std::string(kProjectDatabaseDomain));
    }
    if (child_composition_version.object_id != child_composition_id ||
        !child_composition_version.has_version() ||
        child_composition_version.version_id != child_composition_version_id) {
        return Status::failed_precondition(
            "nested composition governance manifest child composition version ref must target the selected child version",
            std::string(kProjectDatabaseDomain));
    }

    NestedCompositionLink link;
    link.link_id = link_id;
    link.composition = child_composition_version;
    link.time_map = time_map;
    link.collapse_transform = collapse_transform;
    link.enabled = enabled;
    HOLA_TRY(link.validate());

    const auto merged_approval_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (approval_ticket_ids != merged_approval_ticket_ids) {
        return Status::failed_precondition(
            "nested composition governance manifest approval_ticket_ids must merge formal and exact-version approvals",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

Result<void> ShotGovernanceManifest::validate() const {
    if (shot_id.is_nil()) {
        return Status::invalid_argument("shot governance manifest shot id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (shot_container_version_id.is_nil()) {
        return Status::invalid_argument(
            "shot governance manifest shot container version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version_lineage_id.is_nil()) {
        return Status::invalid_argument(
            "shot governance manifest shot version lineage id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(shot.validate());
    HOLA_TRY(shot_container_version.validate());
    if (!is_formal_shot_ref(shot) ||
        !is_exact_shot_container_ref(shot_container_version)) {
        return Status::failed_precondition("shot governance manifest references invalid object kinds",
                                           std::string(kProjectDatabaseDomain));
    }
    if (shot.object_id != shot_id || shot.has_version()) {
        return Status::failed_precondition(
            "shot governance manifest shot ref must target the versionless shot object",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_container_version.object_id != shot_id ||
        !shot_container_version.has_version() ||
        shot_container_version.version_id != shot_container_version_id) {
        return Status::failed_precondition(
            "shot governance manifest shot container version ref must target the selected exact version",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_code.empty()) {
        return Status::invalid_argument("shot governance manifest shot code cannot be empty",
                                        std::string(kProjectDatabaseDomain));
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    std::vector<StableId> unique_shot_version_ids;
    unique_shot_version_ids.reserve(shot_version_ids.size());
    for (const auto& shot_version_id : shot_version_ids) {
        if (shot_version_id.is_nil()) {
            return Status::invalid_argument(
                "shot governance manifest shot version ids cannot be nil",
                std::string(kProjectDatabaseDomain));
        }
        if (contains_id(unique_shot_version_ids, shot_version_id)) {
            return Status(StatusCode::AlreadyExists,
                          "shot governance manifest shot version ids must be unique",
                          std::string(kProjectDatabaseDomain));
        }
        unique_shot_version_ids.push_back(shot_version_id);
    }
    if (!head_version_id.is_nil() && !contains_id(shot_version_ids, head_version_id)) {
        return Status::failed_precondition(
            "shot governance manifest head version id must resolve inside the selected snapshot",
            std::string(kProjectDatabaseDomain));
    }
    if (!current_version_id.is_nil() && !contains_id(shot_version_ids, current_version_id)) {
        return Status::failed_precondition(
            "shot governance manifest current version id must resolve inside the selected snapshot",
            std::string(kProjectDatabaseDomain));
    }
    if (!delivery_version_id.is_nil() && !contains_id(shot_version_ids, delivery_version_id)) {
        return Status::failed_precondition(
            "shot governance manifest delivery version id must resolve inside the selected snapshot",
            std::string(kProjectDatabaseDomain));
    }
    const auto merged_approval_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (approval_ticket_ids != merged_approval_ticket_ids) {
        return Status::failed_precondition(
            "shot governance manifest approval_ticket_ids must merge formal and exact-version approvals",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

Result<void> ShotVersionGovernanceManifest::validate() const {
    if (shot_id.is_nil()) {
        return Status::invalid_argument("shot version governance manifest shot id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (shot_container_version_id.is_nil()) {
        return Status::invalid_argument(
            "shot version governance manifest shot container version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version_id.is_nil()) {
        return Status::invalid_argument(
            "shot version governance manifest shot version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version_lineage_id.is_nil()) {
        return Status::invalid_argument(
            "shot version governance manifest shot version lineage id cannot be nil",
            std::string(kProjectDatabaseDomain));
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
    if (!is_formal_shot_ref(shot) ||
        !is_exact_shot_container_ref(shot_container_version) ||
        shot_version_identity.kind != node::ObjectKind::ShotVersion ||
        shot_version.kind != node::ObjectKind::ShotVersion ||
        composition.kind != node::ObjectKind::Composition ||
        composition_version.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition(
            "shot version governance manifest references invalid object kinds",
            std::string(kProjectDatabaseDomain));
    }
    if (shot.object_id != shot_id || shot.has_version()) {
        return Status::failed_precondition(
            "shot version governance manifest shot ref must target the versionless shot object",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_container_version.object_id != shot_id ||
        !shot_container_version.has_version() ||
        shot_container_version.version_id != shot_container_version_id) {
        return Status::failed_precondition(
            "shot version governance manifest shot container version ref must target the selected exact container version",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version_identity.object_id != shot_version_lineage_id ||
        shot_version_identity.has_version()) {
        return Status::failed_precondition(
            "shot version governance manifest shot version identity ref must target the versionless lineage object",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version.object_id != shot_version_lineage_id ||
        !shot_version.has_version() ||
        shot_version.version_id != shot_version_id) {
        return Status::failed_precondition(
            "shot version governance manifest shot version ref must target the selected exact shot version",
            std::string(kProjectDatabaseDomain));
    }
    if (!shot_version_identity.same_identity(shot_version)) {
        return Status::failed_precondition(
            "shot version governance manifest shot version refs must share the same identity",
            std::string(kProjectDatabaseDomain));
    }
    if (composition.has_version() ||
        !composition_version.has_version() ||
        !composition.same_identity(composition_version)) {
        return Status::failed_precondition(
            "shot version governance manifest composition refs must share the same identity and the exact ref must carry a version",
            std::string(kProjectDatabaseDomain));
    }
    if (retired && current) {
        return Status::failed_precondition(
            "retired shot version cannot also be marked as current",
            std::string(kProjectDatabaseDomain));
    }
    if (retired && delivery_candidate) {
        return Status::failed_precondition(
            "retired shot version cannot remain a delivery candidate",
            std::string(kProjectDatabaseDomain));
    }
    const auto merged_approval_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (approval_ticket_ids != merged_approval_ticket_ids) {
        return Status::failed_precondition(
            "shot version governance manifest approval_ticket_ids must merge formal and exact-version approvals",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

Result<void> ShotVersionRelationship::validate() const {
    if (shot_id.is_nil()) {
        return Status::invalid_argument("shot version relationship shot id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (shot_container_version_id.is_nil()) {
        return Status::invalid_argument(
            "shot version relationship shot container version id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    if (shot_version_id.is_nil()) {
        return Status::invalid_argument("shot version relationship shot version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (shot_version_lineage_id.is_nil()) {
        return Status::invalid_argument(
            "shot version relationship shot version lineage id cannot be nil",
            std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(shot.validate());
    HOLA_TRY(shot_version.validate());
    HOLA_TRY(composition.validate());
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    if (!is_formal_shot_ref(shot) ||
        shot_version.kind != node::ObjectKind::ShotVersion ||
        composition.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition("shot version relationship references invalid kinds",
                                           std::string(kProjectDatabaseDomain));
    }
    if (shot.object_id != shot_id) {
        return Status::failed_precondition(
            "shot version relationship shot ref does not match the selected shot id",
            std::string(kProjectDatabaseDomain));
    }
    if (retired && current) {
        return Status::failed_precondition(
            "retired shot version cannot also be marked as current",
            std::string(kProjectDatabaseDomain));
    }
    if (retired && delivery_candidate) {
        return Status::failed_precondition(
            "retired shot version cannot remain a delivery candidate",
            std::string(kProjectDatabaseDomain));
    }
    const auto merged_approval_ticket_ids =
        merge_approval_ticket_ids(formal_approval_ticket_ids, exact_version_approval_ticket_ids);
    if (approval_ticket_ids != merged_approval_ticket_ids) {
        return Status::failed_precondition(
            "shot version relationship approval_ticket_ids must merge formal and exact-version approvals",
            std::string(kProjectDatabaseDomain));
    }
    return {};
}

CompositingProjectDatabase::CompositingProjectDatabase()
    : approval_hub_(std::make_shared<effects::ApprovalGovernanceHub>()) {
    node::register_object_model_types();
    register_composition_asset_types();
    register_shot_container_types();
    effects::register_approval_governance_types();
    register_compositing_project_database_types();
}

CompositingProjectDatabase::CompositingProjectDatabase(
    std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub)
    : CompositingProjectDatabase() {
    set_approval_hub(std::move(approval_hub));
}

void CompositingProjectDatabase::set_approval_hub(
    std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub) {
    approval_hub_ = approval_hub ? std::move(approval_hub)
                                 : std::make_shared<effects::ApprovalGovernanceHub>();
}

Result<std::shared_ptr<CompositionAsset>> CompositingProjectDatabase::create_composition(
    const CompositionAssetCreateInfo& info) {
    if (info.name.empty()) {
        return Status::invalid_argument("composition name cannot be empty",
                                        std::string(kProjectDatabaseDomain));
    }
    if (info.lifecycle_route.is_bound()) {
        HOLA_TRY(info.lifecycle_route.validate());
    }

    auto composition = compositions_.create_composition(info.name);
    auto rollback = [&]() {
        (void)compositions_.remove(composition->object_id());
    };

    auto canvas_status = composition->set_canvas(info.width, info.height);
    if (!canvas_status.ok()) {
        rollback();
        return canvas_status.error();
    }
    auto frame_rate_status = composition->set_frame_rate(info.frame_rate);
    if (!frame_rate_status.ok()) {
        rollback();
        return frame_rate_status.error();
    }
    auto duration_status = composition->set_duration(info.duration);
    if (!duration_status.ok()) {
        rollback();
        return duration_status.error();
    }
    composition->set_lifecycle_route(info.lifecycle_route);

    if (info.graph_document.is_valid()) {
        auto bind_status = bind_graph_document(composition->object_id(), info.graph_document);
        if (!bind_status.ok()) {
            rollback();
            return bind_status.error();
        }
    }
    if (info.sequence_roundtrip.has_value()) {
        auto bind_status = bind_sequence_roundtrip(composition->object_id(),
                                                   *info.sequence_roundtrip);
        if (!bind_status.ok()) {
            rollback();
            return bind_status.error();
        }
    }

    auto validate_status = validate();
    if (!validate_status.ok()) {
        rollback();
        return validate_status.error();
    }
    return composition;
}

Result<std::shared_ptr<ShotContainer>> CompositingProjectDatabase::create_shot(
    const ShotContainerCreateInfo& info) {
    if (info.shot_code.empty()) {
        return Status::invalid_argument("shot code cannot be empty",
                                        std::string(kProjectDatabaseDomain));
    }
    if (info.lifecycle_route.is_bound()) {
        HOLA_TRY(info.lifecycle_route.validate());
    }

    auto shot = shots_.create_shot(info.shot_code);
    auto rollback = [&]() {
        (void)shots_.remove(shot->object_id());
    };

    shot->set_description(info.description);
    shot->set_lifecycle_route(info.lifecycle_route);

    auto validate_status = validate();
    if (!validate_status.ok()) {
        rollback();
        return validate_status.error();
    }
    return shot;
}

std::shared_ptr<CompositionAsset> CompositingProjectDatabase::find_composition(
    const StableId& object_id) const {
    return compositions_.find(object_id);
}

std::shared_ptr<ShotContainer> CompositingProjectDatabase::find_shot(
    const StableId& object_id) const {
    return shots_.find(object_id);
}

std::vector<std::shared_ptr<CompositionAsset>> CompositingProjectDatabase::all_compositions() const {
    return compositions_.all_compositions();
}

std::vector<std::shared_ptr<ShotContainer>> CompositingProjectDatabase::all_shots() const {
    return shots_.all_shots();
}

Result<void> CompositingProjectDatabase::remove_composition(const StableId& object_id) {
    auto composition = find_composition(object_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    if (composition_is_nested_in_any_snapshot(*this, object_id)) {
        return Status::failed_precondition(
            "cannot remove a composition that is nested by another composition",
            std::string(kProjectDatabaseDomain));
    }
    if (!shots_referencing_composition(object_id).empty()) {
        return Status::failed_precondition(
            "cannot remove a composition that is referenced by shots",
            std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(remove_composition_approval_tickets(approval_hub_.get(), composition));
    return compositions_.remove(object_id);
}

Result<void> CompositingProjectDatabase::remove_shot(const StableId& object_id) {
    auto shot = find_shot(object_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(remove_shot_approval_tickets(approval_hub_.get(), shot));
    return shots_.remove(object_id);
}

Result<void> CompositingProjectDatabase::bind_graph_document(
    const StableId& composition_id,
    const node::ObjectRef& graph_document) {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(graph_document.validate());
    if (graph_document.kind != node::ObjectKind::NodeGraphDocument) {
        return Status::invalid_argument("graph document binding must reference a node graph document",
                                        std::string(kProjectDatabaseDomain));
    }

    if (rules_.require_unique_graph_document_binding) {
        for (const auto& other : all_compositions()) {
            if (!other || other->object_id() == composition_id) {
                continue;
            }
            const auto snapshot = other->current_version_snapshot();
            if (snapshot.graph_document.is_valid() &&
                snapshot.graph_document.same_identity(graph_document)) {
                return Status(StatusCode::AlreadyExists,
                              "graph document is already bound to another composition",
                              std::string(kProjectDatabaseDomain));
            }
        }
    }

    return composition->bind_graph_document(graph_document);
}

Result<void> CompositingProjectDatabase::bind_sequence_roundtrip(
    const StableId& composition_id,
    SequenceRoundtripBinding binding) {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(binding.validate());

    if (rules_.require_unique_sequence_roundtrip_binding) {
        for (const auto& other : all_compositions()) {
            if (!other || other->object_id() == composition_id) {
                continue;
            }
            const auto snapshot = other->current_version_snapshot();
            if (snapshot.sequence_roundtrip.has_value() &&
                snapshot.sequence_roundtrip->sequence.same_identity(binding.sequence)) {
                return Status(StatusCode::AlreadyExists,
                              "sequence roundtrip target is already bound to another composition",
                              std::string(kProjectDatabaseDomain));
            }
        }
    }

    const auto current_snapshot = composition->current_version_snapshot();
    const bool replaces_live_binding =
        current_snapshot.sequence_roundtrip.has_value() &&
        current_snapshot.sequence_roundtrip->binding_id != binding.binding_id;
    const StableId replaced_binding_id =
        replaces_live_binding ? current_snapshot.sequence_roundtrip->binding_id : StableId{};
    const StableId current_version_id = current_snapshot.version.version_id;

    HOLA_TRY(composition->bind_sequence_roundtrip(std::move(binding)));
    if (replaces_live_binding) {
        HOLA_TRY(remove_live_discovered_approval_tickets(
            approval_hub_.get(),
            make_roundtrip_ref(replaced_binding_id),
            make_roundtrip_ref(replaced_binding_id, current_version_id)));
    }
    return {};
}

Result<void> CompositingProjectDatabase::clear_sequence_roundtrip(
    const StableId& composition_id) {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }

    const auto current_snapshot = composition->current_version_snapshot();
    if (!current_snapshot.sequence_roundtrip.has_value()) {
        return Status::not_found("sequence roundtrip binding was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    const StableId binding_id = current_snapshot.sequence_roundtrip->binding_id;
    const StableId current_version_id = current_snapshot.version.version_id;
    composition->clear_sequence_roundtrip();
    return remove_live_discovered_approval_tickets(approval_hub_.get(),
                                                   make_roundtrip_ref(binding_id),
                                                   make_roundtrip_ref(binding_id, current_version_id));
}

Result<void> CompositingProjectDatabase::bind_nested_composition(const StableId& parent_composition_id,
                                                                 NestedCompositionLink link) {
    auto parent = find_composition(parent_composition_id);
    if (!parent) {
        return Status::not_found("parent composition was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(link.validate());

    if (link.composition.is_internal()) {
        if (link.composition.object_id == parent_composition_id) {
            return Status::failed_precondition(
                "composition cannot nest itself",
                std::string(kProjectDatabaseDomain));
        }
        if (rules_.require_nested_composition_targets_exist &&
            !find_composition(link.composition.object_id)) {
            return Status::not_found("nested composition target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        if (rules_.require_nested_composition_acyclic) {
            auto indexes = build_indexes();
            if (!indexes.ok()) {
                return indexes.error();
            }
            if (reaches_target(indexes.value().nested_children,
                               link.composition.object_id,
                               parent_composition_id)) {
                return Status::failed_precondition(
                    "nested composition binding would introduce a cycle",
                    std::string(kProjectDatabaseDomain));
            }
        }
    } else if (rules_.require_nested_composition_targets_exist) {
        return Status::invalid_argument(
            "nested composition target must be an internal compositing object",
            std::string(kProjectDatabaseDomain));
    }

    return parent->add_nested_composition(std::move(link));
}

Result<void> CompositingProjectDatabase::replace_nested_composition(
    const StableId& parent_composition_id,
    NestedCompositionLink link) {
    auto parent = find_composition(parent_composition_id);
    if (!parent) {
        return Status::not_found("parent composition was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(link.validate());

    if (link.composition.is_internal()) {
        if (link.composition.object_id == parent_composition_id) {
            return Status::failed_precondition(
                "composition cannot nest itself",
                std::string(kProjectDatabaseDomain));
        }
        if (rules_.require_nested_composition_targets_exist &&
            !find_composition(link.composition.object_id)) {
            return Status::not_found("nested composition target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        if (rules_.require_nested_composition_acyclic) {
            auto indexes = build_indexes();
            if (!indexes.ok()) {
                return indexes.error();
            }
            if (reaches_target(indexes.value().nested_children,
                               link.composition.object_id,
                               parent_composition_id)) {
                return Status::failed_precondition(
                    "nested composition binding would introduce a cycle",
                    std::string(kProjectDatabaseDomain));
            }
        }
    } else if (rules_.require_nested_composition_targets_exist) {
        return Status::invalid_argument(
            "nested composition target must be an internal compositing object",
            std::string(kProjectDatabaseDomain));
    }

    return parent->replace_nested_composition(std::move(link));
}

Result<void> CompositingProjectDatabase::remove_nested_composition_instance(
    const StableId& parent_composition_id,
    const StableId& link_id) {
    auto parent = find_composition(parent_composition_id);
    if (!parent) {
        return Status::not_found("parent composition was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    const auto current_snapshot = parent->current_version_snapshot();
    const auto existing = std::find_if(
        current_snapshot.nested_compositions.begin(),
        current_snapshot.nested_compositions.end(),
        [&](const NestedCompositionLink& link) { return link.link_id == link_id; });
    if (existing == current_snapshot.nested_compositions.end()) {
        return Status::not_found("nested composition link was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    const StableId current_version_id = current_snapshot.version.version_id;
    HOLA_TRY(parent->remove_nested_composition_instance(link_id));
    return remove_live_discovered_approval_tickets(approval_hub_.get(),
                                                   make_nested_ref(link_id),
                                                   make_nested_ref(link_id, current_version_id));
}

Result<StableId> CompositingProjectDatabase::append_shot_version(const StableId& shot_id,
                                                                 ShotVersionCreateInfo info) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (info.lifecycle_route.is_bound()) {
        HOLA_TRY(info.lifecycle_route.validate());
    }
    if (rules_.require_shot_versions_reference_known_compositions) {
        if (!info.composition.is_internal()) {
            return Status::invalid_argument(
                "shot versions must reference internal composition objects",
                std::string(kProjectDatabaseDomain));
        }
        auto composition = find_composition(info.composition.object_id);
        if (!composition) {
            return Status::not_found("shot version composition target was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        if (!info.composition.version_id.is_nil()) {
            auto snapshot = composition->version_snapshot(info.composition.version_id);
            if (!snapshot.ok()) {
                return snapshot.error();
            }
        }
    }
    return shot->add_version(std::move(info));
}

Result<void> CompositingProjectDatabase::attach_composition_ticket(const StableId& composition_id,
                                                                   const StableId& ticket_id) {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(validate_ticket_target(*ticket, composition->to_ref()));
    return composition->attach_approval_ticket(ticket_id);
}

Result<void> CompositingProjectDatabase::attach_shot_ticket(const StableId& shot_id,
                                                            const StableId& ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(validate_ticket_target(*ticket, shot->to_ref()));
    return shot->attach_approval_ticket(ticket_id);
}

Result<void> CompositingProjectDatabase::attach_composition_version_ticket(
    const StableId& composition_id,
    const StableId& version_id,
    const StableId& ticket_id) {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    auto composition_version = composition->version_ref(version_id);
    if (!composition_version.ok()) {
        return composition_version.error();
    }
    HOLA_TRY(validate_ticket_target(*ticket, composition_version.value()));
    return composition->attach_approval_ticket_to_version(version_id, ticket_id);
}

Result<void> CompositingProjectDatabase::attach_shot_container_version_ticket(
    const StableId& shot_id,
    const StableId& version_id,
    const StableId& ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    auto shot_container_version = shot->container_version_ref(version_id);
    if (!shot_container_version.ok()) {
        return shot_container_version.error();
    }
    HOLA_TRY(validate_ticket_target(*ticket, shot_container_version.value()));
    return shot->attach_approval_ticket_to_container_version(version_id, ticket_id);
}

Result<void> CompositingProjectDatabase::attach_shot_version_identity_ticket(
    const StableId& shot_id,
    const StableId& ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    const auto shot_version_identity = shot->shot_version_identity_ref();
    HOLA_TRY(lifecycle_route_for_object(shot_version_identity));
    return validate_ticket_target(*ticket, shot_version_identity);
}

Result<void> CompositingProjectDatabase::attach_shot_version_ticket(const StableId& shot_id,
                                                                    const StableId& version_id,
                                                                    const StableId& ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    auto shot_version = shot->version_ref(version_id);
    if (!shot_version.ok()) {
        return shot_version.error();
    }
    HOLA_TRY(validate_ticket_target(*ticket, shot_version.value()));
    return shot->attach_version_approval(version_id, ticket_id);
}

Result<void> CompositingProjectDatabase::attach_sequence_roundtrip_ticket(
    const StableId& binding_id,
    const StableId& ticket_id) {
    if (binding_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip binding id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    const auto roundtrip = make_roundtrip_ref(binding_id);
    HOLA_TRY(lifecycle_route_for_object(roundtrip));
    return validate_ticket_target(*ticket, roundtrip);
}

Result<void> CompositingProjectDatabase::attach_sequence_roundtrip_version_ticket(
    const StableId& binding_id,
    const StableId& version_id,
    const StableId& ticket_id) {
    if (binding_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip binding id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (version_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    const auto roundtrip_version = make_roundtrip_ref(binding_id, version_id);
    HOLA_TRY(lifecycle_route_for_object(roundtrip_version));
    return validate_ticket_target(*ticket, roundtrip_version);
}

Result<void> CompositingProjectDatabase::attach_nested_composition_ticket(
    const StableId& link_id,
    const StableId& ticket_id) {
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    const auto nested = make_nested_ref(link_id);
    HOLA_TRY(lifecycle_route_for_object(nested));
    HOLA_TRY(validate_ticket_target(*ticket, nested));

    auto resolved = resolve_composition_snapshot_for_embedded_object(
        *this,
        {},
        [&](const CompositionVersionSnapshot& snapshot) {
            return std::any_of(snapshot.nested_compositions.begin(),
                               snapshot.nested_compositions.end(),
                               [&](const NestedCompositionLink& link) {
                                   return link.link_id == link_id;
                               });
        },
        "nested composition link");
    if (!resolved.ok()) {
        return resolved.error();
    }
    return resolved.value().first->attach_nested_composition_ticket(link_id, ticket_id);
}

Result<void> CompositingProjectDatabase::attach_nested_composition_version_ticket(
    const StableId& link_id,
    const StableId& version_id,
    const StableId& ticket_id) {
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (version_id.is_nil()) {
        return Status::invalid_argument("nested composition version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("ticket id cannot be nil", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }
    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    const auto nested_version = make_nested_ref(link_id, version_id);
    HOLA_TRY(lifecycle_route_for_object(nested_version));
    HOLA_TRY(validate_ticket_target(*ticket, nested_version));

    auto resolved = resolve_composition_snapshot_for_embedded_object(
        *this,
        version_id,
        [&](const CompositionVersionSnapshot& snapshot) {
            return std::any_of(snapshot.nested_compositions.begin(),
                               snapshot.nested_compositions.end(),
                               [&](const NestedCompositionLink& link) {
                                   return link.link_id == link_id;
                               });
        },
        "nested composition link");
    if (!resolved.ok()) {
        return resolved.error();
    }
    return resolved.value().first->attach_nested_composition_ticket_to_version(
        link_id,
        version_id,
        ticket_id);
}

Result<StableId> CompositingProjectDatabase::open_composition_ticket(
    const StableId& composition_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto ticket = approval_hub_->create_ticket(composition->to_ref(),
                                               std::move(workflow_name),
                                               supersedes_ticket_id);
    if (!ticket.ok()) {
        return ticket.error();
    }
    auto attach_status = composition->attach_approval_ticket(ticket.value()->ticket_id);
    if (!attach_status.ok()) {
        return attach_status.error();
    }
    return ticket.value()->ticket_id;
}

Result<StableId> CompositingProjectDatabase::open_composition_version_ticket(
    const StableId& composition_id,
    const StableId& version_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto composition_version = composition->version_ref(version_id);
    if (!composition_version.ok()) {
        return composition_version.error();
    }
    auto ticket = approval_hub_->create_ticket(composition_version.value(),
                                               std::move(workflow_name),
                                               supersedes_ticket_id);
    if (!ticket.ok()) {
        return ticket.error();
    }
    auto attach_status = composition->attach_approval_ticket_to_version(
        version_id,
        ticket.value()->ticket_id);
    if (!attach_status.ok()) {
        return attach_status.error();
    }
    return ticket.value()->ticket_id;
}

Result<StableId> CompositingProjectDatabase::open_shot_ticket(const StableId& shot_id,
                                                              std::string workflow_name,
                                                              StableId supersedes_ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto ticket = approval_hub_->create_ticket(shot->to_ref(),
                                               std::move(workflow_name),
                                               supersedes_ticket_id);
    if (!ticket.ok()) {
        return ticket.error();
    }
    auto attach_status = shot->attach_approval_ticket(ticket.value()->ticket_id);
    if (!attach_status.ok()) {
        return attach_status.error();
    }
    return ticket.value()->ticket_id;
}

Result<StableId> CompositingProjectDatabase::open_shot_container_version_ticket(
    const StableId& shot_id,
    const StableId& version_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto shot_container_version = shot->container_version_ref(version_id);
    if (!shot_container_version.ok()) {
        return shot_container_version.error();
    }
    auto ticket = approval_hub_->create_ticket(shot_container_version.value(),
                                               std::move(workflow_name),
                                               supersedes_ticket_id);
    if (!ticket.ok()) {
        return ticket.error();
    }
    auto attach_status = shot->attach_approval_ticket_to_container_version(
        version_id,
        ticket.value()->ticket_id);
    if (!attach_status.ok()) {
        return attach_status.error();
    }
    return ticket.value()->ticket_id;
}

Result<StableId> CompositingProjectDatabase::open_shot_version_identity_ticket(
    const StableId& shot_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }

    const auto shot_version_identity = shot->shot_version_identity_ref();
    HOLA_TRY(lifecycle_route_for_object(shot_version_identity));
    return open_discovered_ticket(shot_version_identity,
                                  std::move(workflow_name),
                                  supersedes_ticket_id,
                                  approval_hub_.get());
}

Result<StableId> CompositingProjectDatabase::open_shot_version_ticket(
    const StableId& shot_id,
    const StableId& version_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (!approval_hub_) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto shot_version = shot->version_ref(version_id);
    if (!shot_version.ok()) {
        return shot_version.error();
    }
    auto ticket = approval_hub_->create_ticket(shot_version.value(),
                                               std::move(workflow_name),
                                               supersedes_ticket_id);
    if (!ticket.ok()) {
        return ticket.error();
    }
    auto attach_status = shot->attach_version_approval(version_id, ticket.value()->ticket_id);
    if (!attach_status.ok()) {
        return attach_status.error();
    }
    return ticket.value()->ticket_id;
}

Result<StableId> CompositingProjectDatabase::open_sequence_roundtrip_ticket(
    const StableId& binding_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    const auto roundtrip = make_roundtrip_ref(binding_id);
    HOLA_TRY(lifecycle_route_for_object(roundtrip));
    return open_discovered_ticket(roundtrip,
                                  std::move(workflow_name),
                                  supersedes_ticket_id,
                                  approval_hub_.get());
}

Result<StableId> CompositingProjectDatabase::open_sequence_roundtrip_version_ticket(
    const StableId& binding_id,
    const StableId& version_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    if (version_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    const auto roundtrip_version = make_roundtrip_ref(binding_id, version_id);
    HOLA_TRY(lifecycle_route_for_object(roundtrip_version));
    return open_discovered_ticket(roundtrip_version,
                                  std::move(workflow_name),
                                  supersedes_ticket_id,
                                  approval_hub_.get());
}

Result<StableId> CompositingProjectDatabase::open_nested_composition_ticket(
    const StableId& link_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    const auto nested = make_nested_ref(link_id);
    HOLA_TRY(lifecycle_route_for_object(nested));
    auto ticket_id = open_discovered_ticket(nested,
                                            std::move(workflow_name),
                                            supersedes_ticket_id,
                                            approval_hub_.get());
    if (!ticket_id.ok()) {
        return ticket_id.error();
    }
    HOLA_TRY(attach_nested_composition_ticket(link_id, ticket_id.value()));
    return ticket_id.value();
}

Result<StableId> CompositingProjectDatabase::open_nested_composition_version_ticket(
    const StableId& link_id,
    const StableId& version_id,
    std::string workflow_name,
    StableId supersedes_ticket_id) {
    if (version_id.is_nil()) {
        return Status::invalid_argument("nested composition version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    const auto nested_version = make_nested_ref(link_id, version_id);
    HOLA_TRY(lifecycle_route_for_object(nested_version));
    auto ticket_id = open_discovered_ticket(nested_version,
                                            std::move(workflow_name),
                                            supersedes_ticket_id,
                                            approval_hub_.get());
    if (!ticket_id.ok()) {
        return ticket_id.error();
    }
    HOLA_TRY(attach_nested_composition_version_ticket(link_id, version_id, ticket_id.value()));
    return ticket_id.value();
}

Result<effects::ApprovalTicket> CompositingProjectDatabase::approval_ticket(
    const StableId& ticket_id) const {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (approval_hub_ == nullptr) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(ticket->validate());
    return *ticket;
}

Result<std::vector<effects::ApprovalTicket>> CompositingProjectDatabase::approval_tickets_for_object(
    const node::ObjectRef& object) const {
    HOLA_TRY(object.validate());

    std::vector<effects::ApprovalTicket> tickets;
    if (approval_hub_ == nullptr) {
        return tickets;
    }

    for (const auto& ticket : approval_hub_->tickets_for_object(object)) {
        if (!ticket) {
            continue;
        }
        HOLA_TRY(ticket->validate());
        tickets.push_back(*ticket);
    }
    return tickets;
}

Result<void> CompositingProjectDatabase::set_approval_ticket_state(
    const StableId& ticket_id,
    effects::ApprovalState state,
    StableId approved_version_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    if (approval_hub_ == nullptr) {
        return Status::failed_precondition("approval hub is not configured",
                                           std::string(kProjectDatabaseDomain));
    }

    auto ticket = approval_hub_->find_ticket(ticket_id);
    if (!ticket) {
        return Status::not_found("approval ticket was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(ticket->validate());

    StableId resolved_approved_version_id = approved_version_id;
    if (state == effects::ApprovalState::Approved &&
        resolved_approved_version_id.is_nil()) {
        auto resolved = default_approved_version_id_for_target(*this, ticket->target);
        if (!resolved.ok()) {
            return resolved.error();
        }
        resolved_approved_version_id = resolved.value();
    }

    HOLA_TRY(validate_approved_version_id_for_target(*this,
                                                     ticket->target,
                                                     resolved_approved_version_id));
    return approval_hub_->set_ticket_state(ticket_id, state, resolved_approved_version_id);
}

Result<effects::ApprovalState> CompositingProjectDatabase::approval_state_for_composition(
    const StableId& composition_id) const {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    return resolve_approval_state(composition->approval_ticket_ids(), approval_hub_.get());
}

Result<effects::ApprovalState> CompositingProjectDatabase::approval_state_for_composition_version(
    const StableId& composition_id,
    const StableId& version_id) const {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    auto ticket_ids = composition->approval_ticket_ids_for_version(version_id);
    if (!ticket_ids.ok()) {
        return ticket_ids.error();
    }
    return resolve_approval_state(ticket_ids.value(), approval_hub_.get());
}

Result<effects::ApprovalState> CompositingProjectDatabase::approval_state_for_shot(
    const StableId& shot_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    return resolve_approval_state(shot->approval_ticket_ids(), approval_hub_.get());
}

Result<effects::ApprovalState> CompositingProjectDatabase::approval_state_for_shot_container_version(
    const StableId& shot_id,
    const StableId& version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    auto ticket_ids = shot->approval_ticket_ids_for_container_version(version_id);
    if (!ticket_ids.ok()) {
        return ticket_ids.error();
    }
    return resolve_approval_state(ticket_ids.value(), approval_hub_.get());
}

Result<effects::ApprovalState> CompositingProjectDatabase::approval_state_for_shot_version(
    const StableId& shot_id,
    const StableId& version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    auto shot_version = shot->version_ref(version_id);
    if (!shot_version.ok()) {
        return shot_version.error();
    }

    auto discovered_ticket_ids = collect_discovered_approval_ticket_ids(
        shot->shot_version_identity_ref(),
        shot_version.value(),
        approval_hub_.get());
    if (!discovered_ticket_ids.ok()) {
        return discovered_ticket_ids.error();
    }

    const auto merged_ticket_ids = merge_approval_ticket_ids(discovered_ticket_ids.value().formal,
                                                             discovered_ticket_ids.value().exact);
    return resolve_approval_state(merged_ticket_ids, approval_hub_.get());
}

Result<effects::ApprovalState> CompositingProjectDatabase::approval_state_for_sequence_roundtrip(
    const StableId& binding_id) const {
    const auto roundtrip = make_roundtrip_ref(binding_id);
    HOLA_TRY(lifecycle_route_for_object(roundtrip));
    return resolve_discovered_approval_state(roundtrip, false, approval_hub_.get());
}

Result<effects::ApprovalState>
CompositingProjectDatabase::approval_state_for_sequence_roundtrip_version(
    const StableId& binding_id,
    const StableId& version_id) const {
    if (version_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    const auto roundtrip_version = make_roundtrip_ref(binding_id, version_id);
    HOLA_TRY(lifecycle_route_for_object(roundtrip_version));
    return resolve_discovered_approval_state(roundtrip_version, true, approval_hub_.get());
}

Result<effects::ApprovalState> CompositingProjectDatabase::approval_state_for_nested_composition(
    const StableId& link_id) const {
    auto manifest = build_nested_composition_governance_manifest(link_id);
    if (!manifest.ok()) {
        return manifest.error();
    }
    return manifest.value().approval_state;
}

Result<effects::ApprovalState>
CompositingProjectDatabase::approval_state_for_nested_composition_version(
    const StableId& link_id,
    const StableId& version_id) const {
    if (version_id.is_nil()) {
        return Status::invalid_argument("nested composition version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    auto manifest = build_nested_composition_governance_manifest(link_id, version_id);
    if (!manifest.ok()) {
        return manifest.error();
    }
    return manifest.value().approval_state;
}

std::vector<StableId> CompositingProjectDatabase::child_compositions_of(
    const StableId& composition_id) const {
    auto indexes = build_indexes();
    if (!indexes.ok()) {
        return {};
    }
    const auto found = indexes.value().nested_children.find(composition_id);
    return found != indexes.value().nested_children.end() ? found->second : std::vector<StableId>{};
}

std::vector<StableId> CompositingProjectDatabase::child_compositions_of(
    const StableId& composition_id,
    const StableId& version_id) const {
    std::vector<StableId> result;
    auto snapshot = composition_version_snapshot(composition_id, version_id);
    if (!snapshot.ok()) {
        return result;
    }
    for (const auto& link : snapshot.value().nested_compositions) {
        if (link.composition.is_internal()) {
            append_unique_id(result, link.composition.object_id);
        }
    }
    return result;
}

std::vector<StableId> CompositingProjectDatabase::parent_compositions_of(
    const StableId& composition_id) const {
    auto indexes = build_indexes();
    if (!indexes.ok()) {
        return {};
    }
    const auto found = indexes.value().nested_parents.find(composition_id);
    return found != indexes.value().nested_parents.end() ? found->second : std::vector<StableId>{};
}

std::vector<StableId> CompositingProjectDatabase::parent_compositions_of(
    const StableId& composition_id,
    const StableId& version_id) const {
    std::vector<StableId> result;
    auto composition = find_composition(composition_id);
    if (!composition) {
        return result;
    }

    auto snapshot = composition_version_snapshot(composition_id, version_id);
    if (!snapshot.ok()) {
        return result;
    }
    const auto expected_version = composition->to_ref().with_version(snapshot.value().version.version_id);

    for (const auto& parent : all_compositions()) {
        auto scan_snapshot = [&](const CompositionVersionSnapshot& parent_snapshot) {
            const bool references_selected_version =
                std::any_of(parent_snapshot.nested_compositions.begin(),
                            parent_snapshot.nested_compositions.end(),
                            [&](const NestedCompositionLink& link) {
                                return link.composition.matches(expected_version);
                            });
            if (references_selected_version) {
                append_unique_id(result, parent->object_id());
            }
        };

        scan_snapshot(parent->current_version_snapshot());
        for (const auto& archived_snapshot : parent->archived_version_snapshots()) {
            scan_snapshot(archived_snapshot);
        }
    }

    return result;
}

std::vector<std::shared_ptr<ShotContainer>> CompositingProjectDatabase::shots_referencing_composition(
    const StableId& composition_id) const {
    std::vector<std::shared_ptr<ShotContainer>> result;
    auto indexes = build_indexes();
    if (!indexes.ok()) {
        return result;
    }
    const auto found = indexes.value().shot_usage.find(composition_id);
    if (found == indexes.value().shot_usage.end()) {
        return result;
    }
    result.reserve(found->second.size());
    for (const auto& shot_id : found->second) {
        if (auto shot = find_shot(shot_id)) {
            result.push_back(std::move(shot));
        }
    }
    return result;
}

std::vector<std::shared_ptr<ShotContainer>> CompositingProjectDatabase::shots_referencing_composition(
    const StableId& composition_id,
    const StableId& version_id) const {
    std::vector<std::shared_ptr<ShotContainer>> result;
    auto composition = find_composition(composition_id);
    if (!composition) {
        return result;
    }

    auto snapshot = composition_version_snapshot(composition_id, version_id);
    if (!snapshot.ok()) {
        return result;
    }
    const auto expected_version = composition->to_ref().with_version(snapshot.value().version.version_id);

    for (const auto& shot : all_shots()) {
        auto references_selected_version = [&](const ShotContainerVersionSnapshot& shot_snapshot) {
            return std::any_of(shot_snapshot.versions.begin(),
                               shot_snapshot.versions.end(),
                               [&](const ShotVersionEntry& entry) {
                                   return entry.composition.matches(expected_version);
                               });
        };

        if (references_selected_version(shot->current_container_version_snapshot())) {
            result.push_back(shot);
            continue;
        }

        const auto& archived_snapshots = shot->archived_container_version_snapshots();
        if (std::any_of(archived_snapshots.begin(),
                        archived_snapshots.end(),
                        references_selected_version)) {
            result.push_back(shot);
        }
    }

    return result;
}

Result<node::ObjectLifecycleRoute> CompositingProjectDatabase::lifecycle_route_for_object(
    const node::ObjectRef& object) const {
    HOLA_TRY(object.validate());

    switch (object.kind) {
    case node::ObjectKind::Composition: {
        auto composition = find_composition(object.object_id);
        if (!composition) {
            return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
        }
        if (!object.version_id.is_nil()) {
            auto snapshot = composition->version_snapshot(object.version_id);
            if (!snapshot.ok()) {
                return snapshot.error();
            }
            return snapshot.value().lifecycle_route;
        }
        return composition->lifecycle_route();
    }
    case node::ObjectKind::CompositionRoundtrip: {
        for (const auto& composition : all_compositions()) {
            const auto current = composition->current_version_snapshot();
            if (current.sequence_roundtrip.has_value() &&
                current.sequence_roundtrip->binding_id == object.object_id &&
                (object.version_id.is_nil() || current.version.version_id == object.version_id)) {
                return current.lifecycle_route;
            }
            if (object.version_id.is_nil()) {
                continue;
            }
            for (const auto& snapshot : composition->archived_version_snapshots()) {
                if (snapshot.sequence_roundtrip.has_value() &&
                    snapshot.sequence_roundtrip->binding_id == object.object_id &&
                    (object.version_id.is_nil() || snapshot.version.version_id == object.version_id)) {
                    return snapshot.lifecycle_route;
                }
            }
        }
        return Status::not_found("composition roundtrip binding was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    case node::ObjectKind::NestedComposition: {
        for (const auto& composition : all_compositions()) {
            const auto current = composition->current_version_snapshot();
            const auto current_link = std::find_if(
                current.nested_compositions.begin(), current.nested_compositions.end(),
                [&](const NestedCompositionLink& link) { return link.link_id == object.object_id; });
            if (current_link != current.nested_compositions.end() &&
                (object.version_id.is_nil() || current.version.version_id == object.version_id)) {
                return current_link->lifecycle_route.inherit_missing(current.lifecycle_route);
            }
            if (object.version_id.is_nil()) {
                continue;
            }
            for (const auto& snapshot : composition->archived_version_snapshots()) {
                const auto archived_link = std::find_if(
                    snapshot.nested_compositions.begin(), snapshot.nested_compositions.end(),
                    [&](const NestedCompositionLink& link) { return link.link_id == object.object_id; });
                if (archived_link != snapshot.nested_compositions.end() &&
                    (object.version_id.is_nil() || snapshot.version.version_id == object.version_id)) {
                    return archived_link->lifecycle_route.inherit_missing(snapshot.lifecycle_route);
                }
            }
        }
        return Status::not_found("nested composition binding was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    case node::ObjectKind::ShotContainer: {
        auto shot = find_shot(object.object_id);
        if (!shot) {
            return Status::not_found("shot container was not found",
                                     std::string(kProjectDatabaseDomain));
        }
        if (!object.version_id.is_nil()) {
            auto snapshot = shot->container_version_snapshot(object.version_id);
            if (!snapshot.ok()) {
                return snapshot.error();
            }
            return snapshot.value().lifecycle_route;
        }
        return shot->lifecycle_route();
    }
    case node::ObjectKind::ShotVersion: {
        for (const auto& shot : all_shots()) {
            if (shot->shot_version_lineage_id() != object.object_id) {
                continue;
            }
            if (object.version_id.is_nil()) {
                const auto current_snapshot = shot->current_container_version_snapshot();
                if (!current_snapshot.current_version_id.is_nil()) {
                    auto current_route = shot->version_lifecycle_route(current_snapshot.current_version_id);
                    if (current_route.ok()) {
                        return current_route.value();
                    }
                }
                return shot->lifecycle_route();
            }
            auto route = resolve_shot_version_lifecycle_route(*shot, object.version_id);
            if (route.ok()) {
                return route.value();
            }
        }
        return Status::not_found("shot version was not found", std::string(kProjectDatabaseDomain));
    }
    default:
        return Status::unsupported("lifecycle route lookup is not supported for object kind",
                                   std::string(kProjectDatabaseDomain));
    }
}

Result<std::vector<node::ObjectRef>> CompositingProjectDatabase::objects_for_project_anchor(
    const StableId& project_id) const {
    if (project_id.is_nil()) {
        return Status::invalid_argument("project anchor id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    auto indexes = build_indexes();
    if (!indexes.ok()) {
        return indexes.error();
    }
    const auto found = indexes.value().project_bindings.find(project_id);
    return found != indexes.value().project_bindings.end() ? found->second
                                                           : std::vector<node::ObjectRef>{};
}

Result<std::vector<node::ObjectRef>> CompositingProjectDatabase::objects_for_timeline_anchor(
    const StableId& timeline_id) const {
    if (timeline_id.is_nil()) {
        return Status::invalid_argument("timeline anchor id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    auto indexes = build_indexes();
    if (!indexes.ok()) {
        return indexes.error();
    }
    const auto found = indexes.value().timeline_bindings.find(timeline_id);
    return found != indexes.value().timeline_bindings.end() ? found->second
                                                            : std::vector<node::ObjectRef>{};
}

Result<std::vector<node::ObjectRef>> CompositingProjectDatabase::objects_for_history_anchor(
    const StableId& history_id) const {
    if (history_id.is_nil()) {
        return Status::invalid_argument("history anchor id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    auto indexes = build_indexes();
    if (!indexes.ok()) {
        return indexes.error();
    }
    const auto found = indexes.value().history_bindings.find(history_id);
    return found != indexes.value().history_bindings.end() ? found->second
                                                           : std::vector<node::ObjectRef>{};
}

Result<std::vector<node::ObjectRef>> CompositingProjectDatabase::objects_for_delivery_anchor(
    const StableId& delivery_id) const {
    if (delivery_id.is_nil()) {
        return Status::invalid_argument("delivery anchor id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }
    auto indexes = build_indexes();
    if (!indexes.ok()) {
        return indexes.error();
    }
    const auto found = indexes.value().delivery_bindings.find(delivery_id);
    return found != indexes.value().delivery_bindings.end() ? found->second
                                                            : std::vector<node::ObjectRef>{};
}

Result<CompositionVersionSnapshot> CompositingProjectDatabase::composition_version_snapshot(
    const StableId& composition_id,
    const StableId& version_id) const {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }
    if (version_id.is_nil()) {
        return composition->current_version_snapshot();
    }
    return composition->version_snapshot(version_id);
}

Result<ShotContainerVersionSnapshot> CompositingProjectDatabase::shot_container_version_snapshot(
    const StableId& shot_id,
    const StableId& version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (version_id.is_nil()) {
        return shot->current_container_version_snapshot();
    }
    return shot->container_version_snapshot(version_id);
}

Result<CompositionGovernanceManifest>
CompositingProjectDatabase::build_composition_governance_manifest(
    const StableId& composition_id,
    const StableId& version_id) const {
    auto composition = find_composition(composition_id);
    if (!composition) {
        return Status::not_found("composition was not found", std::string(kProjectDatabaseDomain));
    }

    auto snapshot = composition_version_snapshot(composition_id, version_id);
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    CompositionGovernanceManifest manifest;
    manifest.composition_id = composition_id;
    manifest.composition_version_id = snapshot.value().version.version_id;
    manifest.composition = composition->to_ref();
    auto composition_version = composition->version_ref(snapshot.value().version.version_id);
    if (!composition_version.ok()) {
        return composition_version.error();
    }
    manifest.composition_version = composition_version.value();
    manifest.graph_document = snapshot.value().graph_document;
    manifest.lifecycle_route = snapshot.value().lifecycle_route;
    manifest.sequence_roundtrip = snapshot.value().sequence_roundtrip;
    manifest.nested_compositions = snapshot.value().nested_compositions;

    for (const auto& link : manifest.nested_compositions) {
        if (link.composition.is_internal()) {
            append_unique_id(manifest.child_composition_ids, link.composition.object_id);
        }
    }

    const auto expected_version = manifest.composition_version;
    for (const auto& parent : all_compositions()) {
        auto scan_parent_snapshot = [&](const CompositionVersionSnapshot& parent_snapshot) {
            const bool references_selected_version =
                std::any_of(parent_snapshot.nested_compositions.begin(),
                            parent_snapshot.nested_compositions.end(),
                            [&](const NestedCompositionLink& link) {
                                return link.composition.matches(expected_version);
                            });
            if (references_selected_version) {
                append_unique_id(manifest.parent_composition_ids, parent->object_id());
            }
        };

        scan_parent_snapshot(parent->current_version_snapshot());
        for (const auto& archived_snapshot : parent->archived_version_snapshots()) {
            scan_parent_snapshot(archived_snapshot);
        }
    }

    for (const auto& shot : all_shots()) {
        auto scan_shot_snapshot = [&](const ShotContainerVersionSnapshot& shot_snapshot) {
            const bool references_selected_version =
                std::any_of(shot_snapshot.versions.begin(),
                            shot_snapshot.versions.end(),
                            [&](const ShotVersionEntry& entry) {
                                return entry.composition.matches(expected_version);
                            });
            if (references_selected_version) {
                append_unique_id(manifest.shot_ids, shot->object_id());
            }
        };

        scan_shot_snapshot(shot->current_container_version_snapshot());
        for (const auto& archived_snapshot : shot->archived_container_version_snapshots()) {
            scan_shot_snapshot(archived_snapshot);
        }
    }
    manifest.formal_approval_ticket_ids = composition->approval_ticket_ids();
    manifest.exact_version_approval_ticket_ids = snapshot.value().approval_ticket_ids;
    manifest.approval_ticket_ids = merge_approval_ticket_ids(
        manifest.formal_approval_ticket_ids,
        manifest.exact_version_approval_ticket_ids);
    auto approval_state = resolve_approval_state(manifest.approval_ticket_ids, approval_hub_.get());
    if (!approval_state.ok()) {
        return approval_state.error();
    }
    manifest.approval_state = approval_state.value();
    HOLA_TRY(manifest.validate());
    return manifest;
}

Result<SequenceRoundtripGovernanceManifest>
CompositingProjectDatabase::build_sequence_roundtrip_governance_manifest(
    const StableId& binding_id,
    const StableId& version_id) const {
    if (binding_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip binding id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    auto resolved = resolve_composition_snapshot_for_embedded_object(
        *this,
        version_id,
        [&](const CompositionVersionSnapshot& snapshot) {
            return snapshot.sequence_roundtrip.has_value() &&
                   snapshot.sequence_roundtrip->binding_id == binding_id;
        },
        "sequence roundtrip binding");
    if (!resolved.ok()) {
        return resolved.error();
    }

    const auto& composition = resolved.value().first;
    const auto& snapshot = resolved.value().second;
    const auto& binding = *snapshot.sequence_roundtrip;

    SequenceRoundtripGovernanceManifest manifest;
    manifest.binding_id = binding.binding_id;
    manifest.composition_id = composition->object_id();
    manifest.composition_version_id = snapshot.version.version_id;
    manifest.roundtrip = make_roundtrip_ref(binding.binding_id);
    manifest.roundtrip_version = make_roundtrip_ref(binding.binding_id,
                                                    snapshot.version.version_id);
    manifest.composition = composition->to_ref();

    auto composition_version = composition->version_ref(snapshot.version.version_id);
    if (!composition_version.ok()) {
        return composition_version.error();
    }
    manifest.composition_version = composition_version.value();
    manifest.sequence = binding.sequence.with_version({});
    const StableId sequence_version_id = preferred_sequence_version_id(binding.sequence,
                                                                       binding.mode,
                                                                       binding.imported_version_id,
                                                                       binding.exported_version_id);
    if (!sequence_version_id.is_nil()) {
        manifest.sequence_version = manifest.sequence.with_version(sequence_version_id);
    }
    manifest.mode = binding.mode;
    manifest.time_map = binding.time_map;
    manifest.imported_version_id = binding.imported_version_id;
    manifest.exported_version_id = binding.exported_version_id;
    manifest.lifecycle_route = snapshot.lifecycle_route;

    auto discovered_ticket_ids = collect_discovered_approval_ticket_ids(manifest.roundtrip,
                                                                        manifest.roundtrip_version,
                                                                        approval_hub_.get());
    if (!discovered_ticket_ids.ok()) {
        return discovered_ticket_ids.error();
    }
    auto ticket_ids = std::move(discovered_ticket_ids).value();
    manifest.formal_approval_ticket_ids = std::move(ticket_ids.formal);
    manifest.exact_version_approval_ticket_ids = std::move(ticket_ids.exact);
    manifest.approval_ticket_ids = merge_approval_ticket_ids(
        manifest.formal_approval_ticket_ids,
        manifest.exact_version_approval_ticket_ids);
    auto approval_state = resolve_approval_state(manifest.approval_ticket_ids, approval_hub_.get());
    if (!approval_state.ok()) {
        return approval_state.error();
    }
    manifest.approval_state = approval_state.value();
    HOLA_TRY(manifest.validate());
    return manifest;
}

Result<NestedCompositionGovernanceManifest>
CompositingProjectDatabase::build_nested_composition_governance_manifest(
    const StableId& link_id,
    const StableId& version_id) const {
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    auto resolved = resolve_composition_snapshot_for_embedded_object(
        *this,
        version_id,
        [&](const CompositionVersionSnapshot& snapshot) {
            return std::any_of(snapshot.nested_compositions.begin(),
                               snapshot.nested_compositions.end(),
                               [&](const NestedCompositionLink& link) {
                                   return link.link_id == link_id;
                               });
        },
        "nested composition link");
    if (!resolved.ok()) {
        return resolved.error();
    }

    const auto& composition = resolved.value().first;
    const auto& snapshot = resolved.value().second;
    const auto found = std::find_if(snapshot.nested_compositions.begin(),
                                    snapshot.nested_compositions.end(),
                                    [&](const NestedCompositionLink& link) {
                                        return link.link_id == link_id;
                                    });
    if (found == snapshot.nested_compositions.end()) {
        return Status::not_found("nested composition link was not found",
                                 std::string(kProjectDatabaseDomain));
    }

    NestedCompositionGovernanceManifest manifest;
    manifest.link_id = found->link_id;
    manifest.parent_composition_id = composition->object_id();
    manifest.parent_composition_version_id = snapshot.version.version_id;
    manifest.child_composition_id = found->composition.object_id;
    manifest.child_composition_version_id = found->composition.version_id;
    manifest.nested_composition = make_nested_ref(found->link_id);
    manifest.nested_composition_version = make_nested_ref(found->link_id,
                                                          snapshot.version.version_id);
    manifest.parent_composition = composition->to_ref();

    auto parent_composition_version = composition->version_ref(snapshot.version.version_id);
    if (!parent_composition_version.ok()) {
        return parent_composition_version.error();
    }
    manifest.parent_composition_version = parent_composition_version.value();
    manifest.child_composition = found->composition.with_version({});
    manifest.child_composition_version = found->composition;
    manifest.time_map = found->time_map;
    manifest.lifecycle_route = found->lifecycle_route.inherit_missing(snapshot.lifecycle_route);
    manifest.collapse_transform = found->collapse_transform;
    manifest.enabled = found->enabled;
    manifest.formal_approval_ticket_ids = found->formal_approval_ticket_ids;
    manifest.exact_version_approval_ticket_ids = found->exact_version_approval_ticket_ids;
    manifest.approval_ticket_ids = merge_approval_ticket_ids(
        manifest.formal_approval_ticket_ids,
        manifest.exact_version_approval_ticket_ids);
    auto approval_state = resolve_approval_state(manifest.approval_ticket_ids, approval_hub_.get());
    if (!approval_state.ok()) {
        return approval_state.error();
    }
    manifest.approval_state = approval_state.value();
    HOLA_TRY(manifest.validate());
    return manifest;
}

Result<ShotGovernanceManifest> CompositingProjectDatabase::build_shot_governance_manifest(
    const StableId& shot_id,
    const StableId& shot_container_version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }

    auto snapshot = shot_container_version_snapshot(shot_id, shot_container_version_id);
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    ShotGovernanceManifest manifest;
    manifest.shot_id = shot_id;
    manifest.shot_container_version_id = snapshot.value().version.version_id;
    manifest.shot_version_lineage_id = snapshot.value().shot_version_lineage_id;
    manifest.shot = shot->to_ref();
    auto shot_container_version = shot->container_version_ref(snapshot.value().version.version_id);
    if (!shot_container_version.ok()) {
        return shot_container_version.error();
    }
    manifest.shot_container_version = shot_container_version.value();
    manifest.shot_code = snapshot.value().shot_code;
    manifest.description = snapshot.value().description;
    manifest.lifecycle_route = snapshot.value().lifecycle_route;
    manifest.head_version_id = snapshot.value().head_version_id;
    manifest.current_version_id = snapshot.value().current_version_id;
    manifest.delivery_version_id = snapshot.value().delivery_version_id;
    manifest.shot_version_ids.reserve(snapshot.value().versions.size());
    for (const auto& entry : snapshot.value().versions) {
        manifest.shot_version_ids.push_back(entry.version.version_id);
    }
    manifest.formal_approval_ticket_ids = shot->approval_ticket_ids();
    manifest.exact_version_approval_ticket_ids = snapshot.value().approval_ticket_ids;
    manifest.approval_ticket_ids = merge_approval_ticket_ids(
        manifest.formal_approval_ticket_ids,
        manifest.exact_version_approval_ticket_ids);
    auto approval_state = resolve_approval_state(manifest.approval_ticket_ids, approval_hub_.get());
    if (!approval_state.ok()) {
        return approval_state.error();
    }
    manifest.approval_state = approval_state.value();
    HOLA_TRY(manifest.validate());
    return manifest;
}

Result<ShotVersionGovernanceManifest>
CompositingProjectDatabase::build_shot_version_governance_manifest(
    const StableId& shot_id,
    const StableId& shot_version_id,
    const StableId& shot_container_version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    if (shot_version_id.is_nil()) {
        return Status::invalid_argument("shot version id cannot be nil",
                                        std::string(kProjectDatabaseDomain));
    }

    auto snapshot = shot_container_version_snapshot(shot_id, shot_container_version_id);
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    const auto found = std::find_if(snapshot.value().versions.begin(),
                                    snapshot.value().versions.end(),
                                    [&](const ShotVersionEntry& entry) {
                                        return entry.version.version_id == shot_version_id;
                                    });
    if (found == snapshot.value().versions.end()) {
        return Status::not_found("requested shot version was not found in the selected shot container snapshot",
                                 std::string(kProjectDatabaseDomain));
    }

    ShotVersionGovernanceManifest manifest;
    manifest.shot_id = shot_id;
    manifest.shot_container_version_id = snapshot.value().version.version_id;
    manifest.shot_version_id = found->version.version_id;
    manifest.shot_version_lineage_id = shot->shot_version_lineage_id();
    manifest.parent_shot_version_id = found->version.parent_version_id;
    manifest.introduced_in_container_version_id = found->introduced_in_container_version_id;
    manifest.retired_in_container_version_id = found->retired_in_container_version_id;
    manifest.shot = shot->to_ref();
    auto shot_container_version = shot->container_version_ref(snapshot.value().version.version_id);
    if (!shot_container_version.ok()) {
        return shot_container_version.error();
    }
    manifest.shot_container_version = shot_container_version.value();
    manifest.shot_version_identity = shot->shot_version_identity_ref();
    auto shot_version = shot->version_ref(found->version.version_id);
    if (!shot_version.ok()) {
        return shot_version.error();
    }
    manifest.shot_version = shot_version.value();
    manifest.composition = found->composition.with_version({});
    manifest.composition_version = found->composition;
    manifest.lifecycle_route = found->lifecycle_route.inherit_missing(snapshot.value().lifecycle_route);

    auto discovered_ticket_ids = collect_discovered_approval_ticket_ids(
        manifest.shot_version_identity,
        manifest.shot_version,
        approval_hub_.get());
    if (!discovered_ticket_ids.ok()) {
        return discovered_ticket_ids.error();
    }
    manifest.formal_approval_ticket_ids = std::move(discovered_ticket_ids.value().formal);
    manifest.exact_version_approval_ticket_ids = std::move(discovered_ticket_ids.value().exact);
    manifest.approval_ticket_ids = merge_approval_ticket_ids(
        manifest.formal_approval_ticket_ids,
        manifest.exact_version_approval_ticket_ids);
    auto approval_state = resolve_approval_state(manifest.approval_ticket_ids, approval_hub_.get());
    if (!approval_state.ok()) {
        return approval_state.error();
    }
    manifest.approval_state = approval_state.value();
    manifest.retired = found->retired;
    manifest.current = snapshot.value().current_version_id == found->version.version_id;
    manifest.delivery_candidate =
        snapshot.value().delivery_version_id == found->version.version_id &&
        found->is_delivery_candidate;
    manifest.published = found->is_published;
    HOLA_TRY(manifest.validate());
    return manifest;
}

Result<std::vector<ShotVersionRelationship>> CompositingProjectDatabase::shot_version_relationships(
    const StableId& shot_id,
    const StableId& shot_container_version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }

    auto snapshot = shot_container_version_snapshot(shot_id, shot_container_version_id);
    if (!snapshot.ok()) {
        return snapshot.error();
    }

    std::vector<ShotVersionRelationship> relationships;
    relationships.reserve(snapshot.value().versions.size());

    for (const auto& entry : snapshot.value().versions) {
        ShotVersionRelationship relationship;
        relationship.shot_id = shot->object_id();
        relationship.shot_container_version_id = snapshot.value().version.version_id;
        relationship.shot_version_id = entry.version.version_id;
        relationship.shot_version_lineage_id = shot->shot_version_lineage_id();
        relationship.parent_shot_version_id = entry.version.parent_version_id;
        relationship.introduced_in_container_version_id = entry.introduced_in_container_version_id;
        relationship.retired_in_container_version_id = entry.retired_in_container_version_id;
        relationship.shot = shot->to_ref();
        auto shot_version = shot->version_ref(entry.version.version_id);
        if (!shot_version.ok()) {
            return shot_version.error();
        }
        relationship.shot_version = shot_version.value();
        relationship.composition = entry.composition;
        relationship.lifecycle_route = entry.lifecycle_route.inherit_missing(
            snapshot.value().lifecycle_route);
        auto discovered_ticket_ids = collect_discovered_approval_ticket_ids(
            shot->shot_version_identity_ref(),
            relationship.shot_version,
            approval_hub_.get());
        if (!discovered_ticket_ids.ok()) {
            return discovered_ticket_ids.error();
        }
        auto ticket_ids = std::move(discovered_ticket_ids).value();
        relationship.formal_approval_ticket_ids = std::move(ticket_ids.formal);
        relationship.exact_version_approval_ticket_ids = std::move(ticket_ids.exact);
        relationship.approval_ticket_ids = merge_approval_ticket_ids(
            relationship.formal_approval_ticket_ids,
            relationship.exact_version_approval_ticket_ids);
        auto approval_state = resolve_approval_state(relationship.approval_ticket_ids,
                                                     approval_hub_.get());
        if (!approval_state.ok()) {
            return approval_state.error();
        }
        relationship.approval_state = approval_state.value();
        relationship.retired = entry.retired;
        relationship.current = snapshot.value().current_version_id == entry.version.version_id;
        relationship.delivery_candidate =
            snapshot.value().delivery_version_id == entry.version.version_id &&
            entry.is_delivery_candidate;
        relationship.published = entry.is_published;
        HOLA_TRY(relationship.validate());
        relationships.push_back(std::move(relationship));
    }

    return relationships;
}

Result<ShotDeliveryManifest> CompositingProjectDatabase::build_shot_delivery_manifest(
    const StableId& shot_id,
    const StableId& version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }

    const auto snapshot = shot->current_container_version_snapshot();
    StableId target_version_id = version_id;
    if (target_version_id.is_nil()) {
        target_version_id = !snapshot.delivery_version_id.is_nil() ? snapshot.delivery_version_id
                                                                   : snapshot.current_version_id;
    }
    if (target_version_id.is_nil()) {
        return Status::not_found("shot does not have a delivery or current version",
                                 std::string(kProjectDatabaseDomain));
    }

    const auto* entry = shot->find_version(target_version_id);
    if (!entry) {
        return Status::not_found("requested shot version was not found",
                                 std::string(kProjectDatabaseDomain));
    }
    if (!entry->is_active()) {
        return Status::failed_precondition("requested shot version is retired",
                                           std::string(kProjectDatabaseDomain));
    }

    ShotDeliveryManifest manifest;
    manifest.shot_id = shot->object_id();
    manifest.shot_container_version_id = snapshot.version.version_id;
    manifest.shot_version_id = entry->version.version_id;
    manifest.shot_version_lineage_id = shot->shot_version_lineage_id();
    manifest.composition_id = entry->composition.object_id;
    manifest.composition_version_id = entry->composition.version_id;
    manifest.shot_code = snapshot.shot_code;
    manifest.shot = shot->to_ref();
    auto shot_container_version = shot->container_version_ref(snapshot.version.version_id);
    if (!shot_container_version.ok()) {
        return shot_container_version.error();
    }
    manifest.shot_container_version = shot_container_version.value();
    auto shot_version = shot->version_ref(entry->version.version_id);
    if (!shot_version.ok()) {
        return shot_version.error();
    }
    manifest.shot_version = shot_version.value();
    manifest.composition = entry->composition.with_version({});
    manifest.composition_version = entry->composition;
    manifest.lifecycle_route = entry->lifecycle_route.inherit_missing(snapshot.lifecycle_route);
    auto discovered_ticket_ids = collect_discovered_approval_ticket_ids(
        shot->shot_version_identity_ref(),
        manifest.shot_version,
        approval_hub_.get());
    if (!discovered_ticket_ids.ok()) {
        return discovered_ticket_ids.error();
    }
    manifest.formal_approval_ticket_ids = std::move(discovered_ticket_ids.value().formal);
    manifest.exact_version_approval_ticket_ids = std::move(discovered_ticket_ids.value().exact);
    manifest.approval_ticket_ids = merge_approval_ticket_ids(
        manifest.formal_approval_ticket_ids,
        manifest.exact_version_approval_ticket_ids);
    auto approval_state = resolve_approval_state(manifest.approval_ticket_ids,
                                                 approval_hub_.get());
    if (!approval_state.ok()) {
        return approval_state.error();
    }
    manifest.approval_state = approval_state.value();
    manifest.published = entry->is_published;
    manifest.delivery_candidate = entry->is_delivery_candidate;
    HOLA_TRY(manifest.validate());
    return manifest;
}

Result<CompositingProjectDatabase::RelationshipIndexes>
CompositingProjectDatabase::build_indexes() const {
    RelationshipIndexes indexes;

    auto add_formal_identity_binding = [&](const node::ObjectRef& object,
                                           const node::ObjectLifecycleRoute& route) {
        add_route_bindings(indexes, object, route);
    };

    auto scan_composition_snapshot = [&](const std::shared_ptr<CompositionAsset>& composition,
                                         const CompositionVersionSnapshot& snapshot,
                                         bool include_live_nested_graph,
                                         bool include_formal_identity) -> Result<void> {
        if (include_formal_identity) {
            add_formal_identity_binding(composition->to_ref(), snapshot.lifecycle_route);
        }

        auto composition_version = composition->version_ref(snapshot.version.version_id);
        if (!composition_version.ok()) {
            return composition_version.error();
        }
        add_route_bindings(indexes, composition_version.value(), snapshot.lifecycle_route);

        if (snapshot.graph_document.is_valid() && snapshot.graph_document.is_internal()) {
            const auto [it, inserted] = indexes.graph_binding_owner.emplace(
                snapshot.graph_document.object_id,
                composition->object_id());
            if (!inserted && it->second != composition->object_id() &&
                rules_.require_unique_graph_document_binding) {
                return Status(StatusCode::AlreadyExists,
                              "graph document is already bound to another composition",
                              std::string(kProjectDatabaseDomain));
            }
        }

        if (snapshot.sequence_roundtrip.has_value()) {
            const auto [it, inserted] = indexes.sequence_binding_owner.emplace(
                snapshot.sequence_roundtrip->binding_id,
                composition->object_id());
            if (!inserted && it->second != composition->object_id()) {
                return Status(StatusCode::AlreadyExists,
                              "sequence roundtrip binding id is duplicated",
                              std::string(kProjectDatabaseDomain));
            }
            if (include_formal_identity) {
                add_route_bindings(indexes,
                                   make_roundtrip_ref(snapshot.sequence_roundtrip->binding_id),
                                   snapshot.lifecycle_route);
            }
            add_route_bindings(indexes,
                               make_roundtrip_ref(snapshot.sequence_roundtrip->binding_id,
                                                  snapshot.version.version_id),
                               snapshot.lifecycle_route);
        }

        for (const auto& link : snapshot.nested_compositions) {
            const auto nested_route =
                link.lifecycle_route.inherit_missing(snapshot.lifecycle_route);
            if (include_formal_identity) {
                add_route_bindings(indexes, make_nested_ref(link.link_id), nested_route);
            }
            add_route_bindings(indexes,
                               make_nested_ref(link.link_id, snapshot.version.version_id),
                               nested_route);

            if (!link.composition.is_internal()) {
                if (rules_.require_nested_composition_targets_exist) {
                    return Status::invalid_argument(
                        "nested composition target must be an internal composition",
                        std::string(kProjectDatabaseDomain));
                }
                continue;
            }
            if (rules_.require_nested_composition_targets_exist &&
                !find_composition(link.composition.object_id)) {
                return Status::not_found("nested composition target was not found",
                                         std::string(kProjectDatabaseDomain));
            }
            // Keep the live nested graph current-snapshot-only so cycle checks and
            // parent/child queries are not broadened by archived edges or
            // current snapshots that still pin an archived child version.
            if (include_live_nested_graph) {
                auto child = find_composition(link.composition.object_id);
                const bool references_live_child =
                    child && (!link.composition.has_version() ||
                              child->version().version_id == link.composition.version_id);
                if (references_live_child) {
                    append_unique_id(indexes.nested_children[composition->object_id()],
                                     link.composition.object_id);
                    append_unique_id(indexes.nested_parents[link.composition.object_id],
                                     composition->object_id());
                }
            }
        }

        return {};
    };

    for (const auto& composition : all_compositions()) {
        HOLA_TRY(scan_composition_snapshot(composition,
                                           composition->current_version_snapshot(),
                                           true,
                                           true));
        for (const auto& snapshot : composition->archived_version_snapshots()) {
            HOLA_TRY(scan_composition_snapshot(composition, snapshot, false, false));
        }
    }

    if (rules_.require_nested_composition_acyclic) {
        for (const auto& [parent_id, child_ids] : indexes.nested_children) {
            for (const auto& child_id : child_ids) {
                if (child_id == parent_id ||
                    reaches_target(indexes.nested_children, child_id, parent_id)) {
                    return Status::failed_precondition(
                        "nested composition graph contains a cycle",
                        std::string(kProjectDatabaseDomain));
                }
            }
        }
    }

    auto scan_shot_snapshot = [&](const std::shared_ptr<ShotContainer>& shot,
                                  const ShotContainerVersionSnapshot& snapshot,
                                  bool include_formal_identity) -> Result<void> {
        if (include_formal_identity) {
            add_formal_identity_binding(shot->to_ref(), snapshot.lifecycle_route);
        }

        auto shot_container_version = shot->container_version_ref(snapshot.version.version_id);
        if (!shot_container_version.ok()) {
            return shot_container_version.error();
        }
        add_route_bindings(indexes, shot_container_version.value(), snapshot.lifecycle_route);

        for (const auto& entry : snapshot.versions) {
            if (rules_.require_shot_versions_reference_known_compositions) {
                if (!entry.composition.is_internal()) {
                    return Status::invalid_argument(
                        "shot versions must reference internal composition objects",
                        std::string(kProjectDatabaseDomain));
                }
                auto composition = find_composition(entry.composition.object_id);
                if (!composition) {
                    return Status::not_found("shot version composition target was not found",
                                             std::string(kProjectDatabaseDomain));
                }
                if (entry.composition.has_version()) {
                    auto version_snapshot = composition->version_snapshot(entry.composition.version_id);
                    if (!version_snapshot.ok()) {
                        return version_snapshot.error();
                    }
                }
            }

            if (entry.composition.is_internal()) {
                append_unique_id(indexes.shot_usage[entry.composition.object_id], shot->object_id());
            }

            auto shot_version = shot->version_ref(entry.version.version_id);
            if (!shot_version.ok()) {
                return shot_version.error();
            }
            if (entry.introduced_in_container_version_id != snapshot.version.version_id) {
                continue;
            }
            add_route_bindings(indexes,
                               shot_version.value(),
                               entry.lifecycle_route.inherit_missing(snapshot.lifecycle_route));
        }

        return {};
    };

    for (const auto& shot : all_shots()) {
        HOLA_TRY(scan_shot_snapshot(shot, shot->current_container_version_snapshot(), true));

        const auto shot_version_identity = shot->shot_version_identity_ref();
        const auto current_snapshot = shot->current_container_version_snapshot();
        node::ObjectLifecycleRoute shot_version_identity_route = current_snapshot.lifecycle_route;
        if (!current_snapshot.current_version_id.is_nil()) {
            auto current_route = shot->version_lifecycle_route(current_snapshot.current_version_id);
            if (current_route.ok()) {
                shot_version_identity_route = current_route.value();
            }
        }
        add_route_bindings(indexes, shot_version_identity, shot_version_identity_route);

        for (const auto& snapshot : shot->archived_container_version_snapshots()) {
            HOLA_TRY(scan_shot_snapshot(shot, snapshot, false));
        }
    }

    return indexes;
}

Result<void> CompositingProjectDatabase::validate_ticket_target(
    const effects::ApprovalTicket& ticket,
    const node::ObjectRef& expected) const {
    HOLA_TRY(ticket.validate());
    HOLA_TRY(expected.validate());
    if (rules_.require_ticket_target_match &&
        !target_matches_exactness(expected, ticket.target)) {
        return Status::failed_precondition(
            "approval ticket target does not match the requested compositing object",
            std::string(kProjectDatabaseDomain));
    }
    HOLA_TRY(validate_approved_version_id_for_target(*this,
                                                     ticket.target,
                                                     ticket.approved_version_id));
    return {};
}

Result<node::ObjectRef> CompositingProjectDatabase::shot_version_ref(
    const StableId& shot_id,
    const StableId& version_id) const {
    auto shot = find_shot(shot_id);
    if (!shot) {
        return Status::not_found("shot was not found", std::string(kProjectDatabaseDomain));
    }
    return shot->version_ref(version_id);
}

Result<void> CompositingProjectDatabase::validate() const {
    std::unordered_map<std::string, StableId> graph_document_owners;
    std::unordered_map<std::string, StableId> sequence_target_owners;

    auto validate_composition_snapshot = [&](const std::shared_ptr<CompositionAsset>& composition,
                                             const CompositionVersionSnapshot& snapshot) -> Result<void> {
        HOLA_TRY(snapshot.validate(composition->object_id()));
        if (rules_.require_graph_document_binding && !snapshot.graph_document.is_valid()) {
            return Status::failed_precondition(
                "composition must be bound to a graph document",
                std::string(kProjectDatabaseDomain));
        }
        if (rules_.require_project_binding) {
            HOLA_TRY(require_project_binding(snapshot.lifecycle_route, "composition"));
        }
        if (snapshot.graph_document.is_valid() && rules_.require_unique_graph_document_binding) {
            std::vector<CompositionVersionSnapshot> single{snapshot};
            HOLA_TRY(validate_unique_graph_binding(composition->object_id(),
                                                   single,
                                                   graph_document_owners));
        }
        if (snapshot.sequence_roundtrip.has_value() &&
            rules_.require_unique_sequence_roundtrip_binding) {
            std::vector<CompositionVersionSnapshot> single{snapshot};
            HOLA_TRY(validate_unique_sequence_binding(composition->object_id(),
                                                      single,
                                                      sequence_target_owners));
        }
        if (rules_.require_ticket_target_match) {
            for (const auto& ticket_id : snapshot.approval_ticket_ids) {
                if (!approval_hub_) {
                    return Status::failed_precondition(
                        "approval hub is not configured",
                        std::string(kProjectDatabaseDomain));
                }
                auto ticket = approval_hub_->find_ticket(ticket_id);
                if (!ticket) {
                    return Status::not_found("approval ticket was not found",
                                             std::string(kProjectDatabaseDomain));
                }
                auto version_ref = composition->version_ref(snapshot.version.version_id);
                if (!version_ref.ok()) {
                    return version_ref.error();
                }
                HOLA_TRY(validate_ticket_target(*ticket, version_ref.value()));
            }
        }

        for (const auto& link : snapshot.nested_compositions) {
            const auto nested_route = link.lifecycle_route.inherit_missing(snapshot.lifecycle_route);
            if (rules_.require_project_binding) {
                HOLA_TRY(require_project_binding(nested_route, "nested composition"));
            }
            if (rules_.require_ticket_target_match) {
                if (!approval_hub_) {
                    return Status::failed_precondition(
                        "approval hub is not configured",
                        std::string(kProjectDatabaseDomain));
                }
                for (const auto& ticket_id : link.formal_approval_ticket_ids) {
                    auto ticket = approval_hub_->find_ticket(ticket_id);
                    if (!ticket) {
                        return Status::not_found("approval ticket was not found",
                                                 std::string(kProjectDatabaseDomain));
                    }
                    HOLA_TRY(validate_ticket_target(*ticket, make_nested_ref(link.link_id)));
                }
                for (const auto& ticket_id : link.exact_version_approval_ticket_ids) {
                    auto ticket = approval_hub_->find_ticket(ticket_id);
                    if (!ticket) {
                        return Status::not_found("approval ticket was not found",
                                                 std::string(kProjectDatabaseDomain));
                    }
                    HOLA_TRY(validate_ticket_target(
                        *ticket,
                        make_nested_ref(link.link_id, snapshot.version.version_id)));
                }
            }
            if (rules_.require_nested_composition_targets_exist) {
                if (!link.composition.is_internal()) {
                    return Status::invalid_argument(
                        "nested composition target must be internal",
                        std::string(kProjectDatabaseDomain));
                }
                if (!find_composition(link.composition.object_id)) {
                    return Status::not_found("nested composition target was not found",
                                             std::string(kProjectDatabaseDomain));
                }
            }
        }
        return {};
    };

    for (const auto& composition : all_compositions()) {
        HOLA_TRY(composition->validate());
        if (rules_.require_ticket_target_match) {
            for (const auto& ticket_id : composition->approval_ticket_ids()) {
                if (!approval_hub_) {
                    return Status::failed_precondition(
                        "approval hub is not configured",
                        std::string(kProjectDatabaseDomain));
                }
                auto ticket = approval_hub_->find_ticket(ticket_id);
                if (!ticket) {
                    return Status::not_found("approval ticket was not found",
                                             std::string(kProjectDatabaseDomain));
                }
                HOLA_TRY(validate_ticket_target(*ticket, composition->to_ref()));
            }
        }
        HOLA_TRY(validate_composition_snapshot(composition, composition->current_version_snapshot()));
        for (const auto& snapshot : composition->archived_version_snapshots()) {
            HOLA_TRY(validate_composition_snapshot(composition, snapshot));
        }
    }

    auto validate_container_snapshot = [&](const std::shared_ptr<ShotContainer>& shot,
                                           const ShotContainerVersionSnapshot& snapshot) -> Result<void> {
        HOLA_TRY(snapshot.validate(shot->object_id()));
        if (rules_.require_project_binding) {
            HOLA_TRY(require_project_binding(snapshot.lifecycle_route, "shot container version"));
        }
        if (rules_.require_ticket_target_match) {
            for (const auto& ticket_id : snapshot.approval_ticket_ids) {
                if (!approval_hub_) {
                    return Status::failed_precondition(
                        "approval hub is not configured",
                        std::string(kProjectDatabaseDomain));
                }
                auto ticket = approval_hub_->find_ticket(ticket_id);
                if (!ticket) {
                    return Status::not_found("approval ticket was not found",
                                             std::string(kProjectDatabaseDomain));
                }
                auto version_ref = shot->container_version_ref(snapshot.version.version_id);
                if (!version_ref.ok()) {
                    return version_ref.error();
                }
                HOLA_TRY(validate_ticket_target(*ticket, version_ref.value()));
            }
        }
        for (const auto& entry : snapshot.versions) {
            if (rules_.require_project_binding) {
                HOLA_TRY(require_project_binding(
                    entry.lifecycle_route.inherit_missing(snapshot.lifecycle_route),
                    "shot version"));
            }
            if (rules_.require_shot_versions_reference_known_compositions) {
                if (!entry.composition.is_internal()) {
                    return Status::invalid_argument(
                        "shot versions must reference internal compositions",
                        std::string(kProjectDatabaseDomain));
                }
                auto composition = find_composition(entry.composition.object_id);
                if (!composition) {
                    return Status::not_found(
                        "shot version composition target was not found",
                        std::string(kProjectDatabaseDomain));
                }
                if (entry.composition.has_version()) {
                    auto version_snapshot = composition->version_snapshot(entry.composition.version_id);
                    if (!version_snapshot.ok()) {
                        return version_snapshot.error();
                    }
                }
            }
            if (rules_.require_ticket_target_match) {
                for (const auto& ticket_id : entry.approval_ticket_ids) {
                    if (!approval_hub_) {
                        return Status::failed_precondition(
                            "approval hub is not configured",
                            std::string(kProjectDatabaseDomain));
                    }
                    auto ticket = approval_hub_->find_ticket(ticket_id);
                    if (!ticket) {
                        return Status::not_found("approval ticket was not found",
                                                 std::string(kProjectDatabaseDomain));
                    }
                    auto version_ref = shot->version_ref(entry.version.version_id);
                    if (!version_ref.ok()) {
                        return version_ref.error();
                    }
                    HOLA_TRY(validate_ticket_target(*ticket, version_ref.value()));
                }
            }
        }
        return {};
    };

    for (const auto& shot : all_shots()) {
        HOLA_TRY(shot->validate());
        if (rules_.require_project_binding) {
            HOLA_TRY(require_project_binding(shot->lifecycle_route(), "shot"));
        }
        if (rules_.require_ticket_target_match) {
            for (const auto& ticket_id : shot->approval_ticket_ids()) {
                if (!approval_hub_) {
                    return Status::failed_precondition(
                        "approval hub is not configured",
                        std::string(kProjectDatabaseDomain));
                }
                auto ticket = approval_hub_->find_ticket(ticket_id);
                if (!ticket) {
                    return Status::not_found("approval ticket was not found",
                                             std::string(kProjectDatabaseDomain));
                }
                HOLA_TRY(validate_ticket_target(*ticket, shot->to_ref()));
            }
        }
        HOLA_TRY(validate_container_snapshot(shot, shot->current_container_version_snapshot()));
        for (const auto& snapshot : shot->archived_container_version_snapshots()) {
            HOLA_TRY(validate_container_snapshot(shot, snapshot));
        }
    }

    if (approval_hub_) {
        for (const auto& ticket : approval_hub_->all_tickets()) {
            if (!ticket || !is_discovered_compositing_target(ticket->target)) {
                continue;
            }
            HOLA_TRY(ticket->validate());
            // Roundtrip/nested approvals are discovery-backed, so validation must confirm the
            // ticket target still resolves to a live compositing object even without snapshot-owned ids.
            HOLA_TRY(lifecycle_route_for_object(ticket->target));
            HOLA_TRY(validate_approved_version_id_for_target(*this,
                                                             ticket->target,
                                                             ticket->approved_version_id));
        }
    }

    HOLA_TRY(build_indexes());
    return {};
}

void register_compositing_project_database_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_named_type<CompositingGovernanceRules>("hola.compositing.CompositingGovernanceRules");
        register_named_type<CompositionAssetCreateInfo>(
            "hola.compositing.CompositionAssetCreateInfo");
        register_named_type<ShotContainerCreateInfo>(
            "hola.compositing.ShotContainerCreateInfo");
        register_named_type<ShotDeliveryManifest>("hola.compositing.ShotDeliveryManifest");
        register_named_type<CompositionGovernanceManifest>(
            "hola.compositing.CompositionGovernanceManifest");
        register_named_type<SequenceRoundtripGovernanceManifest>(
            "hola.compositing.SequenceRoundtripGovernanceManifest");
        register_named_type<NestedCompositionGovernanceManifest>(
            "hola.compositing.NestedCompositionGovernanceManifest");
        register_named_type<ShotGovernanceManifest>(
            "hola.compositing.ShotGovernanceManifest");
        register_named_type<ShotVersionGovernanceManifest>(
            "hola.compositing.ShotVersionGovernanceManifest");
        register_named_type<ShotVersionRelationship>(
            "hola.compositing.ShotVersionRelationship");
        register_named_type<CompositingProjectDatabase>(
            "hola.compositing.CompositingProjectDatabase");
    });
}

} // namespace hola::compositing
