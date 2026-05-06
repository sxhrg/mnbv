#pragma once

#include "hola/compositing/composition_asset.h"
#include "hola/compositing/shot_container.h"
#include "hola/effects/approval_governance.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::compositing {

struct CompositingGovernanceRules {
    bool require_project_binding = false;
    bool require_graph_document_binding = false;
    bool require_unique_graph_document_binding = true;
    bool require_unique_sequence_roundtrip_binding = true;
    bool require_nested_composition_targets_exist = true;
    bool require_nested_composition_acyclic = true;
    bool require_shot_versions_reference_known_compositions = true;
    bool require_ticket_target_match = true;
};

struct CompositionAssetCreateInfo {
    std::string name = "Composition";
    i32 width = 1920;
    i32 height = 1080;
    Rational frame_rate{1, 24};
    Rational duration{10, 1};
    node::ObjectRef graph_document;
    std::optional<SequenceRoundtripBinding> sequence_roundtrip;
    node::ObjectLifecycleRoute lifecycle_route;
};

struct ShotContainerCreateInfo {
    std::string shot_code = "SHOT_0010";
    std::string description;
    node::ObjectLifecycleRoute lifecycle_route;
};

struct ShotDeliveryManifest {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_id;
    StableId shot_version_lineage_id;
    StableId composition_id;
    StableId composition_version_id;
    std::string shot_code;
    node::ObjectRef shot;
    node::ObjectRef shot_container_version;
    node::ObjectRef shot_version;
    node::ObjectRef composition;
    node::ObjectRef composition_version;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> approval_ticket_ids;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    bool published = false;
    bool delivery_candidate = false;

    Result<void> validate() const;
};

struct CompositionGovernanceManifest {
    StableId composition_id;
    StableId composition_version_id;
    node::ObjectRef composition;
    node::ObjectRef composition_version;
    node::ObjectRef graph_document;
    node::ObjectLifecycleRoute lifecycle_route;
    std::optional<SequenceRoundtripBinding> sequence_roundtrip;
    std::vector<NestedCompositionLink> nested_compositions;
    std::vector<StableId> parent_composition_ids;
    std::vector<StableId> child_composition_ids;
    std::vector<StableId> shot_ids;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> approval_ticket_ids;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;

    Result<void> validate() const;
};

struct SequenceRoundtripGovernanceManifest {
    StableId binding_id;
    StableId composition_id;
    StableId composition_version_id;
    node::ObjectRef roundtrip;
    node::ObjectRef roundtrip_version;
    node::ObjectRef composition;
    node::ObjectRef composition_version;
    node::ObjectRef sequence;
    node::ObjectRef sequence_version;
    SequenceRoundtripMode mode = SequenceRoundtripMode::Detached;
    node::NestedTimeMap time_map;
    StableId imported_version_id;
    StableId exported_version_id;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> approval_ticket_ids;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;

    Result<void> validate() const;
};

struct NestedCompositionGovernanceManifest {
    StableId link_id;
    StableId parent_composition_id;
    StableId parent_composition_version_id;
    StableId child_composition_id;
    StableId child_composition_version_id;
    node::ObjectRef nested_composition;
    node::ObjectRef nested_composition_version;
    node::ObjectRef parent_composition;
    node::ObjectRef parent_composition_version;
    node::ObjectRef child_composition;
    node::ObjectRef child_composition_version;
    node::NestedTimeMap time_map;
    node::ObjectLifecycleRoute lifecycle_route;
    bool collapse_transform = false;
    bool enabled = true;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> approval_ticket_ids;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;

    Result<void> validate() const;
};

struct ShotGovernanceManifest {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_lineage_id;
    node::ObjectRef shot;
    node::ObjectRef shot_container_version;
    std::string shot_code;
    std::string description;
    node::ObjectLifecycleRoute lifecycle_route;
    StableId head_version_id;
    StableId current_version_id;
    StableId delivery_version_id;
    std::vector<StableId> shot_version_ids;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> approval_ticket_ids;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;

    Result<void> validate() const;
};

struct ShotVersionGovernanceManifest {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_id;
    StableId shot_version_lineage_id;
    StableId parent_shot_version_id;
    StableId introduced_in_container_version_id;
    StableId retired_in_container_version_id;
    node::ObjectRef shot;
    node::ObjectRef shot_container_version;
    node::ObjectRef shot_version_identity;
    node::ObjectRef shot_version;
    node::ObjectRef composition;
    node::ObjectRef composition_version;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> approval_ticket_ids;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    bool retired = false;
    bool current = false;
    bool delivery_candidate = false;
    bool published = false;

    Result<void> validate() const;
};

struct ShotVersionRelationship {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_id;
    StableId shot_version_lineage_id;
    StableId parent_shot_version_id;
    StableId introduced_in_container_version_id;
    StableId retired_in_container_version_id;
    node::ObjectRef shot;
    node::ObjectRef shot_version;
    node::ObjectRef composition;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> approval_ticket_ids;
    effects::ApprovalState approval_state = effects::ApprovalState::Draft;
    bool retired = false;
    bool current = false;
    bool delivery_candidate = false;
    bool published = false;

    Result<void> validate() const;
};

class CompositingProjectDatabase {
public:
    struct RelationshipIndexes {
        std::unordered_map<StableId, StableId, StableIdHash> graph_binding_owner;
        std::unordered_map<StableId, StableId, StableIdHash> sequence_binding_owner;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> nested_children;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> nested_parents;
        std::unordered_map<StableId, std::vector<StableId>, StableIdHash> shot_usage;
        std::unordered_map<StableId, std::vector<node::ObjectRef>, StableIdHash> project_bindings;
        std::unordered_map<StableId, std::vector<node::ObjectRef>, StableIdHash> timeline_bindings;
        std::unordered_map<StableId, std::vector<node::ObjectRef>, StableIdHash> history_bindings;
        std::unordered_map<StableId, std::vector<node::ObjectRef>, StableIdHash> delivery_bindings;
    };

    CompositingProjectDatabase();
    explicit CompositingProjectDatabase(std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub);

    void set_rules(const CompositingGovernanceRules& rules) { rules_ = rules; }
    const CompositingGovernanceRules& rules() const { return rules_; }

    void set_approval_hub(std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub);
    effects::ApprovalGovernanceHub* approval_hub() { return approval_hub_.get(); }
    const effects::ApprovalGovernanceHub* approval_hub() const { return approval_hub_.get(); }

    Result<std::shared_ptr<CompositionAsset>> create_composition(const CompositionAssetCreateInfo& info = {});
    Result<std::shared_ptr<ShotContainer>> create_shot(const ShotContainerCreateInfo& info = {});

    std::shared_ptr<CompositionAsset> find_composition(const StableId& object_id) const;
    std::shared_ptr<ShotContainer> find_shot(const StableId& object_id) const;
    std::vector<std::shared_ptr<CompositionAsset>> all_compositions() const;
    std::vector<std::shared_ptr<ShotContainer>> all_shots() const;

    Result<void> remove_composition(const StableId& object_id);
    Result<void> remove_shot(const StableId& object_id);

    Result<void> bind_graph_document(const StableId& composition_id,
                                     const node::ObjectRef& graph_document);
    Result<void> bind_sequence_roundtrip(const StableId& composition_id,
                                         SequenceRoundtripBinding binding);
    Result<void> clear_sequence_roundtrip(const StableId& composition_id);
    Result<void> bind_nested_composition(const StableId& parent_composition_id,
                                         NestedCompositionLink link);
    Result<void> replace_nested_composition(const StableId& parent_composition_id,
                                            NestedCompositionLink link);
    Result<void> remove_nested_composition_instance(const StableId& parent_composition_id,
                                                    const StableId& link_id);
    Result<StableId> append_shot_version(const StableId& shot_id,
                                         ShotVersionCreateInfo info);

    Result<void> attach_composition_ticket(const StableId& composition_id,
                                           const StableId& ticket_id);
    Result<void> attach_composition_version_ticket(const StableId& composition_id,
                                                   const StableId& version_id,
                                                   const StableId& ticket_id);
    Result<void> attach_shot_ticket(const StableId& shot_id,
                                    const StableId& ticket_id);
    Result<void> attach_shot_container_version_ticket(const StableId& shot_id,
                                                      const StableId& version_id,
                                                      const StableId& ticket_id);
    Result<void> attach_shot_version_identity_ticket(const StableId& shot_id,
                                                     const StableId& ticket_id);
    Result<void> attach_shot_version_ticket(const StableId& shot_id,
                                            const StableId& version_id,
                                            const StableId& ticket_id);
    Result<void> attach_sequence_roundtrip_ticket(const StableId& binding_id,
                                                  const StableId& ticket_id);
    Result<void> attach_sequence_roundtrip_version_ticket(const StableId& binding_id,
                                                          const StableId& version_id,
                                                          const StableId& ticket_id);
    Result<void> attach_nested_composition_ticket(const StableId& link_id,
                                                  const StableId& ticket_id);
    Result<void> attach_nested_composition_version_ticket(const StableId& link_id,
                                                          const StableId& version_id,
                                                          const StableId& ticket_id);

    Result<StableId> open_composition_ticket(const StableId& composition_id,
                                             std::string workflow_name = "default",
                                             StableId supersedes_ticket_id = {});
    Result<StableId> open_composition_version_ticket(const StableId& composition_id,
                                                     const StableId& version_id,
                                                     std::string workflow_name = "default",
                                                     StableId supersedes_ticket_id = {});
    Result<StableId> open_shot_ticket(const StableId& shot_id,
                                      std::string workflow_name = "default",
                                      StableId supersedes_ticket_id = {});
    Result<StableId> open_shot_container_version_ticket(const StableId& shot_id,
                                                        const StableId& version_id,
                                                        std::string workflow_name = "default",
                                                        StableId supersedes_ticket_id = {});
    Result<StableId> open_shot_version_identity_ticket(const StableId& shot_id,
                                                       std::string workflow_name = "default",
                                                       StableId supersedes_ticket_id = {});
    Result<StableId> open_shot_version_ticket(const StableId& shot_id,
                                              const StableId& version_id,
                                              std::string workflow_name = "default",
                                              StableId supersedes_ticket_id = {});
    Result<StableId> open_sequence_roundtrip_ticket(const StableId& binding_id,
                                                    std::string workflow_name = "default",
                                                    StableId supersedes_ticket_id = {});
    Result<StableId> open_sequence_roundtrip_version_ticket(
        const StableId& binding_id,
        const StableId& version_id,
        std::string workflow_name = "default",
        StableId supersedes_ticket_id = {});
    Result<StableId> open_nested_composition_ticket(const StableId& link_id,
                                                    std::string workflow_name = "default",
                                                    StableId supersedes_ticket_id = {});
    Result<StableId> open_nested_composition_version_ticket(
        const StableId& link_id,
        const StableId& version_id,
        std::string workflow_name = "default",
        StableId supersedes_ticket_id = {});

    Result<effects::ApprovalTicket> approval_ticket(const StableId& ticket_id) const;
    Result<std::vector<effects::ApprovalTicket>> approval_tickets_for_object(
        const node::ObjectRef& object) const;
    Result<void> set_approval_ticket_state(const StableId& ticket_id,
                                           effects::ApprovalState state,
                                           StableId approved_version_id = {});

    Result<effects::ApprovalState> approval_state_for_composition(const StableId& composition_id) const;
    Result<effects::ApprovalState> approval_state_for_composition_version(
        const StableId& composition_id,
        const StableId& version_id) const;
    Result<effects::ApprovalState> approval_state_for_shot(const StableId& shot_id) const;
    Result<effects::ApprovalState> approval_state_for_shot_container_version(
        const StableId& shot_id,
        const StableId& version_id) const;
    Result<effects::ApprovalState> approval_state_for_shot_version(const StableId& shot_id,
                                                                   const StableId& version_id) const;
    Result<effects::ApprovalState> approval_state_for_sequence_roundtrip(
        const StableId& binding_id) const;
    Result<effects::ApprovalState> approval_state_for_sequence_roundtrip_version(
        const StableId& binding_id,
        const StableId& version_id) const;
    Result<effects::ApprovalState> approval_state_for_nested_composition(
        const StableId& link_id) const;
    Result<effects::ApprovalState> approval_state_for_nested_composition_version(
        const StableId& link_id,
        const StableId& version_id) const;

    std::vector<StableId> child_compositions_of(const StableId& composition_id) const;
    std::vector<StableId> child_compositions_of(const StableId& composition_id,
                                                const StableId& version_id) const;
    std::vector<StableId> parent_compositions_of(const StableId& composition_id) const;
    std::vector<StableId> parent_compositions_of(const StableId& composition_id,
                                                 const StableId& version_id) const;
    std::vector<std::shared_ptr<ShotContainer>> shots_referencing_composition(
        const StableId& composition_id) const;
    std::vector<std::shared_ptr<ShotContainer>> shots_referencing_composition(
        const StableId& composition_id,
        const StableId& version_id) const;
    Result<node::ObjectLifecycleRoute> lifecycle_route_for_object(
        const node::ObjectRef& object) const;
    Result<std::vector<node::ObjectRef>> objects_for_project_anchor(const StableId& project_id) const;
    Result<std::vector<node::ObjectRef>> objects_for_timeline_anchor(const StableId& timeline_id) const;
    Result<std::vector<node::ObjectRef>> objects_for_history_anchor(const StableId& history_id) const;
    Result<std::vector<node::ObjectRef>> objects_for_delivery_anchor(const StableId& delivery_id) const;

    Result<CompositionVersionSnapshot> composition_version_snapshot(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<ShotContainerVersionSnapshot> shot_container_version_snapshot(
        const StableId& shot_id,
        const StableId& version_id = {}) const;
    Result<CompositionGovernanceManifest> build_composition_governance_manifest(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<SequenceRoundtripGovernanceManifest> build_sequence_roundtrip_governance_manifest(
        const StableId& binding_id,
        const StableId& version_id = {}) const;
    Result<NestedCompositionGovernanceManifest> build_nested_composition_governance_manifest(
        const StableId& link_id,
        const StableId& version_id = {}) const;
    Result<ShotGovernanceManifest> build_shot_governance_manifest(
        const StableId& shot_id,
        const StableId& shot_container_version_id = {}) const;
    Result<ShotVersionGovernanceManifest> build_shot_version_governance_manifest(
        const StableId& shot_id,
        const StableId& shot_version_id,
        const StableId& shot_container_version_id = {}) const;
    Result<std::vector<ShotVersionRelationship>> shot_version_relationships(
        const StableId& shot_id,
        const StableId& shot_container_version_id = {}) const;
    Result<ShotDeliveryManifest> build_shot_delivery_manifest(const StableId& shot_id,
                                                              const StableId& version_id = {}) const;
    Result<void> validate() const;

private:
    Result<RelationshipIndexes> build_indexes() const;
    Result<void> validate_ticket_target(const effects::ApprovalTicket& ticket,
                                        const node::ObjectRef& expected) const;
    Result<node::ObjectRef> shot_version_ref(const StableId& shot_id,
                                             const StableId& version_id) const;

    CompositionCatalog compositions_;
    ShotCatalog shots_;
    std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub_;
    CompositingGovernanceRules rules_;
};

void register_compositing_project_database_types();

} // namespace hola::compositing
