#pragma once

#include "hola/compositing/compositing_project_database.h"

#include <optional>
#include <string>
#include <vector>

namespace hola::compositing {

struct CompositingApprovalBinding {
    StableId ticket_id;
    node::ObjectRef ticket;
    node::ObjectRef target;
    node::ObjectLifecycleRoute lifecycle_route;
    effects::ApprovalState state = effects::ApprovalState::Draft;
    std::string workflow_name = "default";
    StableId supersedes_ticket_id;
    StableId approved_version_id;
    i64 created_at = 0;
    i64 updated_at = 0;
    bool exact_target = false;
    bool attached_to_formal_object = false;
    bool attached_to_exact_object = false;
    bool terminal = false;

    Result<void> validate() const;
};

struct CompositingApprovalProjection {
    node::ObjectRef formal_object;
    node::ObjectRef exact_object;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    std::vector<StableId> attached_ticket_ids;
    std::vector<CompositingApprovalBinding> bindings;
    effects::ApprovalState resolved_state = effects::ApprovalState::Draft;

    bool has_attached_ticket(const StableId& ticket_id) const;
    const CompositingApprovalBinding* latest_binding() const;
    Result<void> validate() const;
};

struct SequenceRoundtripFormalObject {
    StableId binding_id;
    node::VersionBoundary version;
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
    CompositingApprovalProjection approval;

    Result<void> validate() const;
};

struct NestedCompositionFormalObject {
    StableId link_id;
    node::VersionBoundary version;
    node::ObjectRef nested_composition;
    node::ObjectRef nested_composition_version;
    node::ObjectRef parent_composition;
    node::ObjectRef parent_composition_version;
    node::ObjectRef child_composition;
    node::ObjectRef child_composition_version;
    node::NestedTimeMap time_map;
    node::ObjectLifecycleRoute lifecycle_route;
    CompositingApprovalProjection approval;
    bool collapse_transform = false;
    bool enabled = true;

    Result<void> validate() const;
};

struct ShotVersionFormalObject {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_lineage_id;
    StableId shot_version_id;
    node::VersionBoundary version;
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
    CompositingApprovalProjection approval;
    bool retired = false;
    bool current = false;
    bool delivery_candidate = false;
    bool published = false;

    Result<void> validate() const;
};

struct ShotDeliveryFormalObject {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_id;
    StableId shot_version_lineage_id;
    StableId composition_id;
    StableId composition_version_id;
    std::string shot_code;
    node::ObjectRef shot;
    node::ObjectRef shot_container_version;
    node::ObjectRef shot_version_identity;
    node::ObjectRef shot_version;
    node::ObjectRef composition;
    node::ObjectRef composition_version;
    node::ObjectLifecycleRoute lifecycle_route;
    CompositingApprovalProjection approval;
    bool published = false;
    bool delivery_candidate = false;

    Result<void> validate() const;
};

struct CompositionVersionFormalObject {
    StableId composition_id;
    StableId composition_version_id;
    StableId parent_composition_version_id;
    node::VersionBoundary version;
    node::ObjectRef composition;
    node::ObjectRef composition_version;
    std::string name = "Composition";
    i32 width = 1920;
    i32 height = 1080;
    Rational frame_rate{1, 24};
    Rational duration{10, 1};
    node::ObjectRef graph_document;
    node::ObjectRef graph_document_version;
    StableId sequence_roundtrip_binding_id;
    std::vector<StableId> nested_composition_link_ids;
    std::vector<StableId> parent_composition_ids;
    std::vector<StableId> child_composition_ids;
    std::vector<StableId> shot_ids;
    std::vector<ShotDeliveryFormalObject> shot_deliveries;
    node::ObjectLifecycleRoute lifecycle_route;
    CompositingApprovalProjection approval;
    bool current = false;
    bool archived = false;

    Result<void> validate() const;
};

struct CompositionFormalObject {
    StableId composition_id;
    StableId composition_version_id;
    StableId current_version_id;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_versions;
    node::ObjectRef composition;
    node::ObjectRef composition_version;
    std::string name = "Composition";
    i32 width = 1920;
    i32 height = 1080;
    Rational frame_rate{1, 24};
    Rational duration{10, 1};
    node::ObjectRef graph_document;
    node::ObjectRef graph_document_version;
    std::optional<SequenceRoundtripFormalObject> sequence_roundtrip;
    std::vector<NestedCompositionFormalObject> nested_compositions;
    std::vector<NestedCompositionFormalObject> parent_nested_compositions;
    std::vector<StableId> parent_composition_ids;
    std::vector<StableId> child_composition_ids;
    std::vector<StableId> shot_ids;
    std::vector<ShotVersionFormalObject> shot_versions;
    std::vector<ShotDeliveryFormalObject> shot_deliveries;
    std::vector<CompositionVersionFormalObject> versions;
    node::ObjectLifecycleRoute lifecycle_route;
    CompositingApprovalProjection approval;

    Result<void> validate() const;
};

struct ShotContainerVersionFormalObject {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_lineage_id;
    node::VersionBoundary version;
    node::ObjectRef shot;
    node::ObjectRef shot_container_version;
    std::string shot_code = "SHOT_0010";
    std::string description;
    StableId head_version_id;
    StableId current_version_id;
    StableId delivery_version_id;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<ShotVersionFormalObject> shot_versions;
    CompositingApprovalProjection approval;
    bool current = false;
    bool archived = false;

    Result<void> validate() const;
};

struct ShotContainerFormalObject {
    StableId shot_id;
    StableId shot_container_version_id;
    StableId shot_version_lineage_id;
    node::VersionBoundary version;
    std::vector<node::VersionBoundary> archived_container_versions;
    node::ObjectRef shot;
    node::ObjectRef shot_container_version;
    std::string shot_code = "SHOT_0010";
    std::string description;
    StableId head_version_id;
    StableId current_version_id;
    StableId delivery_version_id;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<ShotVersionFormalObject> versions;
    std::vector<ShotContainerVersionFormalObject> container_versions;
    CompositingApprovalProjection approval;

    Result<void> validate() const;
};

struct CompositingGovernanceSubject {
    node::ObjectRef formal_object;
    node::ObjectRef exact_object;
    node::VersionBoundary version;
    node::ObjectLifecycleRoute lifecycle_route;
    CompositingApprovalProjection approval;

    bool has_attached_ticket(const StableId& ticket_id) const;
    const CompositingApprovalBinding* latest_binding() const;
    Result<void> validate() const;
};

struct CompositingFormalSnapshot {
    std::vector<CompositionFormalObject> compositions;
    std::vector<CompositionVersionFormalObject> composition_versions;
    std::vector<SequenceRoundtripFormalObject> sequence_roundtrips;
    std::vector<NestedCompositionFormalObject> nested_compositions;
    std::vector<ShotContainerFormalObject> shots;
    std::vector<ShotContainerVersionFormalObject> shot_container_versions;
    std::vector<ShotVersionFormalObject> shot_versions;
    std::vector<ShotDeliveryFormalObject> shot_deliveries;
    std::vector<CompositingGovernanceSubject> governance_subjects;

    Result<void> validate() const;
};

class CompositingObjectModel {
public:
    explicit CompositingObjectModel(const CompositingProjectDatabase& database);

    const CompositingProjectDatabase& database() const { return *database_; }

    Result<CompositionFormalObject> composition(const StableId& composition_id,
                                                const StableId& version_id = {}) const;
    Result<CompositionVersionFormalObject> composition_version(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<std::vector<CompositionVersionFormalObject>> composition_versions(
        const StableId& composition_id) const;
    Result<std::vector<CompositionFormalObject>> compositions_for_graph_document(
        const node::ObjectRef& graph_document) const;
    Result<std::vector<CompositionVersionFormalObject>> composition_versions_for_graph_document(
        const node::ObjectRef& graph_document) const;
    Result<SequenceRoundtripFormalObject> sequence_roundtrip(
        const StableId& binding_id,
        const StableId& version_id = {}) const;
    Result<std::vector<SequenceRoundtripFormalObject>> sequence_roundtrips_for_sequence(
        const node::ObjectRef& sequence) const;
    Result<std::vector<CompositionFormalObject>> compositions_for_sequence(
        const node::ObjectRef& sequence) const;
    Result<std::vector<CompositionVersionFormalObject>> composition_versions_for_sequence(
        const node::ObjectRef& sequence) const;
    Result<std::vector<CompositionFormalObject>> child_compositions(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<std::vector<CompositionVersionFormalObject>> child_composition_versions(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<std::vector<NestedCompositionFormalObject>> parent_nested_compositions(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<std::vector<CompositionFormalObject>> parent_compositions(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<std::vector<CompositionVersionFormalObject>> parent_composition_versions(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<NestedCompositionFormalObject> nested_composition(
        const StableId& link_id,
        const StableId& version_id = {}) const;
    Result<std::vector<ShotContainerFormalObject>> shots_for_composition(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<std::vector<ShotVersionFormalObject>> shot_versions_for_composition(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<ShotContainerFormalObject> shot(const StableId& shot_id,
                                           const StableId& shot_container_version_id = {}) const;
    Result<ShotContainerVersionFormalObject> shot_container_version(
        const StableId& shot_id,
        const StableId& shot_container_version_id = {}) const;
    Result<std::vector<ShotContainerVersionFormalObject>> shot_container_versions(
        const StableId& shot_id) const;
    Result<ShotVersionFormalObject> shot_version(
        const StableId& shot_id,
        const StableId& shot_version_id,
        const StableId& shot_container_version_id = {}) const;
    Result<std::vector<ShotDeliveryFormalObject>> shot_deliveries() const;
    Result<std::vector<ShotDeliveryFormalObject>> shot_deliveries_for_composition(
        const StableId& composition_id,
        const StableId& version_id = {}) const;
    Result<ShotDeliveryFormalObject> shot_delivery(const StableId& shot_id,
                                                   const StableId& shot_version_id = {}) const;
    Result<CompositingGovernanceSubject> governance_subject_for_object(
        const node::ObjectRef& object) const;
    Result<std::vector<CompositingGovernanceSubject>> governance_subjects() const;
    Result<std::vector<CompositingGovernanceSubject>> governance_subjects_for_ticket(
        const StableId& ticket_id) const;
    Result<std::vector<CompositingGovernanceSubject>> governance_subjects_for_project(
        const StableId& project_id) const;
    Result<std::vector<CompositingGovernanceSubject>> governance_subjects_for_timeline(
        const StableId& timeline_id) const;
    Result<std::vector<CompositingGovernanceSubject>> governance_subjects_for_history(
        const StableId& history_id) const;
    Result<std::vector<CompositingGovernanceSubject>> governance_subjects_for_delivery(
        const StableId& delivery_id) const;
    Result<CompositingFormalSnapshot> snapshot() const;
    Result<void> validate() const;

private:
    Result<SequenceRoundtripFormalObject> build_sequence_roundtrip_formal(
        const std::shared_ptr<CompositionAsset>& composition_asset,
        const CompositionVersionSnapshot& snapshot) const;
    Result<NestedCompositionFormalObject> build_nested_composition_formal(
        const std::shared_ptr<CompositionAsset>& composition_asset,
        const CompositionVersionSnapshot& snapshot,
        const NestedCompositionLink& link) const;
    Result<CompositionVersionFormalObject> build_composition_version_formal(
        const std::shared_ptr<CompositionAsset>& composition_asset,
        const CompositionVersionSnapshot& snapshot) const;
    Result<ShotContainerVersionFormalObject> build_shot_container_version_formal(
        const std::shared_ptr<ShotContainer>& shot_container,
        const ShotContainerVersionSnapshot& container_snapshot,
        const node::ObjectRef& shot_ref,
        const node::ObjectRef& shot_container_version_ref) const;
    Result<ShotVersionFormalObject> build_shot_version_formal(
        const std::shared_ptr<ShotContainer>& shot_container,
        const ShotContainerVersionSnapshot& container_snapshot,
        const node::ObjectRef& shot_ref,
        const node::ObjectRef& shot_container_version_ref,
        const ShotVersionEntry& entry) const;
    Result<ShotDeliveryFormalObject> build_shot_delivery_formal(
        const ShotDeliveryManifest& manifest) const;
    Result<CompositingGovernanceSubject> build_governance_subject(
        const SequenceRoundtripFormalObject& roundtrip_formal) const;
    Result<CompositingGovernanceSubject> build_governance_subject(
        const NestedCompositionFormalObject& nested_formal) const;
    Result<CompositingGovernanceSubject> build_governance_subject(
        const CompositionFormalObject& composition_formal) const;
    Result<CompositingApprovalProjection> build_discovered_approval_projection(
        const node::ObjectRef& formal_object,
        const node::ObjectRef& exact_object) const;
    Result<CompositingGovernanceSubject> build_governance_subject(
        const ShotContainerFormalObject& shot_formal) const;
    Result<CompositingGovernanceSubject> build_governance_subject(
        const ShotVersionFormalObject& shot_version_formal) const;

    Result<CompositingApprovalProjection> build_approval_projection(
        const node::ObjectRef& formal_object,
        const node::ObjectRef& exact_object,
        const std::vector<StableId>& formal_ticket_ids,
        const std::vector<StableId>& exact_ticket_ids) const;
    Result<std::vector<CompositingGovernanceSubject>> governance_subjects_for_objects(
        const std::vector<node::ObjectRef>& objects) const;

    const CompositingProjectDatabase* database_ = nullptr;
};

void register_compositing_object_model_types();

} // namespace hola::compositing
