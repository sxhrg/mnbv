#include "hola/compositing/compositing_object_model.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

using namespace hola;
using namespace hola::compositing;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_error(const Status& error,
                   StatusCode expected_code,
                   std::string_view expected_message,
                   const std::string& scope) {
    require(error.code() == expected_code,
            scope + ": unexpected status code " + std::string(status_code_name(error.code())));
    require(error.message().find(expected_message) != std::string::npos,
            scope + ": unexpected status message " + error.message());
}

node::ObjectLifecycleRoute make_route(const StableId& project_id,
                                      const StableId& timeline_id,
                                      const StableId& history_id,
                                      const StableId& delivery_id) {
    node::ObjectLifecycleRoute route;
    route.project = node::make_internal_anchor(node::ObjectKind::Project,
                                               project_id,
                                               "hola.core.project");
    route.timeline = node::make_internal_anchor(node::ObjectKind::Timeline,
                                                timeline_id,
                                                "hola.timeline.timeline");
    route.history = node::make_internal_anchor(node::ObjectKind::HistoryRecord,
                                               history_id,
                                               "hola.core.history");
    route.delivery = node::make_internal_anchor(node::ObjectKind::DeliveryPackage,
                                                delivery_id,
                                                "hola.core.delivery");
    return route;
}

node::NestedTimeMap make_time_map() {
    node::NestedTimeMap map;
    map.container_in = Rational(0, 1);
    map.source_in = Rational(0, 1);
    map.duration = Rational(120, 1);
    map.source_duration = Rational(120, 1);
    map.speed = 1.0;
    map.wrap = node::TimeWrapContract::Clamp;
    return map;
}

bool contains_object(const std::vector<node::ObjectRef>& refs, const node::ObjectRef& expected) {
    return std::any_of(refs.begin(), refs.end(), [&](const node::ObjectRef& ref) {
        return ref.matches(expected);
    });
}

bool contains_id(const std::vector<StableId>& ids, const StableId& expected) {
    return std::find(ids.begin(), ids.end(), expected) != ids.end();
}

bool contains_ticket_id(const std::vector<effects::ApprovalTicket>& tickets,
                        const StableId& expected) {
    return std::any_of(tickets.begin(),
                       tickets.end(),
                       [&](const effects::ApprovalTicket& ticket) {
                           return ticket.ticket_id == expected;
                       });
}

const effects::ApprovalTicket& require_ticket_record(
    const std::vector<effects::ApprovalTicket>& tickets,
    const StableId& expected_ticket_id,
    const std::string& scope) {
    const effects::ApprovalTicket* selected = nullptr;
    for (const auto& ticket : tickets) {
        if (ticket.ticket_id != expected_ticket_id) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one approval ticket");
        selected = &ticket;
    }
    require(selected != nullptr,
            scope + " should resolve an approval ticket");
    return *selected;
}

size_t count_exact_objects(const std::vector<node::ObjectRef>& refs,
                           const node::ObjectRef& expected) {
    return static_cast<size_t>(std::count_if(
        refs.begin(), refs.end(), [&](const node::ObjectRef& ref) {
            return ref.matches_exact(expected);
        }));
}

void assert_public_shot_object_refs() {
    ShotContainer shot("ShotIdentityContract");

    const auto shot_ref = shot.to_ref();
    require(shot_ref.kind == node::ObjectKind::ShotContainer,
            "public shot ref contract should keep shot identity in the shot container kind lineage");
    require(!shot_ref.has_version(),
            "public shot ref contract should keep the formal shot ref versionless");
    require(shot_ref.type_name == "hola.compositing.Shot",
            "public shot ref contract should expose the dedicated shot type name");
    require(shot_ref.interface_name == "hola.compositing.shot",
            "public shot ref contract should expose the dedicated shot interface");

    const auto shot_container_version =
        require_ok(shot.container_version_ref(shot.version().version_id),
                   "public shot ref contract exact shot container ref failed");
    require(shot_container_version.kind == node::ObjectKind::ShotContainer,
            "public shot ref contract exact ref should stay in the shot container kind lineage");
    require(shot_container_version.has_version(),
            "public shot ref contract exact ref should carry a container version id");
    require(shot_container_version.type_name == "hola.compositing.ShotContainer",
            "public shot ref contract exact ref should keep the shot container type name");
    require(shot_container_version.interface_name == "hola.compositing.shot_container",
            "public shot ref contract exact ref should keep the shot container interface");
    require(shot_ref.same_identity(shot_container_version),
            "public shot ref contract formal and exact refs should share the same lineage identity");
    require(!shot_ref.matches_exact(shot_container_version),
            "public shot ref contract formal and exact refs should remain distinct contracts");
}

const ShotVersionFormalObject& require_selected_shot_version(
    const ShotContainerFormalObject& shot_formal,
    const StableId& shot_version_id,
    const std::string& scope) {
    const ShotVersionFormalObject* selected = nullptr;
    for (const auto& candidate : shot_formal.versions) {
        if (candidate.shot_version_id != shot_version_id) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one formal shot version");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a formal shot version");
    return *selected;
}

const SequenceRoundtripFormalObject& require_selected_roundtrip_formal(
    const std::vector<SequenceRoundtripFormalObject>& roundtrips,
    const node::ObjectRef& expected_roundtrip_version,
    const std::string& scope) {
    const SequenceRoundtripFormalObject* selected = nullptr;
    for (const auto& candidate : roundtrips) {
        if (!candidate.roundtrip_version.matches_exact(expected_roundtrip_version)) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one formal roundtrip");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a formal roundtrip");
    return *selected;
}

const CompositionFormalObject& require_selected_composition_formal(
    const std::vector<CompositionFormalObject>& compositions,
    const node::ObjectRef& expected_composition_version,
    const std::string& scope) {
    const CompositionFormalObject* selected = nullptr;
    for (const auto& candidate : compositions) {
        if (!candidate.composition_version.matches_exact(expected_composition_version)) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one formal composition");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a formal composition");
    return *selected;
}

const CompositionVersionFormalObject& require_selected_composition_version(
    const std::vector<CompositionVersionFormalObject>& versions,
    const StableId& composition_version_id,
    const std::string& scope) {
    const CompositionVersionFormalObject* selected = nullptr;
    for (const auto& candidate : versions) {
        if (candidate.composition_version_id != composition_version_id) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one formal composition version");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a formal composition version");
    return *selected;
}

const CompositionVersionFormalObject& require_selected_composition_version(
    const CompositionFormalObject& composition_formal,
    const StableId& composition_version_id,
    const std::string& scope) {
    return require_selected_composition_version(
        composition_formal.versions,
        composition_version_id,
        scope);
}

const ShotContainerVersionFormalObject& require_selected_shot_container_version(
    const std::vector<ShotContainerVersionFormalObject>& versions,
    const StableId& shot_container_version_id,
    const std::string& scope) {
    const ShotContainerVersionFormalObject* selected = nullptr;
    for (const auto& candidate : versions) {
        if (candidate.shot_container_version_id != shot_container_version_id) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one formal shot container version");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a formal shot container version");
    return *selected;
}

const ShotContainerVersionFormalObject& require_selected_shot_container_version(
    const ShotContainerFormalObject& shot_formal,
    const StableId& shot_container_version_id,
    const std::string& scope) {
    return require_selected_shot_container_version(
        shot_formal.container_versions,
        shot_container_version_id,
        scope);
}

const ShotContainerFormalObject& require_selected_shot_formal(
    const std::vector<ShotContainerFormalObject>& shots,
    const node::ObjectRef& expected_shot_container_version,
    const std::string& scope) {
    const ShotContainerFormalObject* selected = nullptr;
    for (const auto& candidate : shots) {
        if (!candidate.shot_container_version.matches_exact(expected_shot_container_version)) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one formal shot");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a formal shot");
    return *selected;
}

const CompositingGovernanceSubject& require_governance_subject(
    const std::vector<CompositingGovernanceSubject>& subjects,
    const node::ObjectRef& expected_formal,
    const std::string& scope) {
    const CompositingGovernanceSubject* selected = nullptr;
    for (const auto& candidate : subjects) {
        if (!candidate.formal_object.matches(expected_formal)) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one governance subject");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a governance subject");
    return *selected;
}

const CompositingGovernanceSubject& require_exact_governance_subject(
    const std::vector<CompositingGovernanceSubject>& subjects,
    const node::ObjectRef& expected_formal,
    const node::ObjectRef& expected_exact,
    const std::string& scope) {
    const CompositingGovernanceSubject* selected = nullptr;
    for (const auto& candidate : subjects) {
        if (!candidate.formal_object.matches(expected_formal) ||
            !candidate.exact_object.matches_exact(expected_exact)) {
            continue;
        }
        require(selected == nullptr,
                scope + " should resolve exactly one governance subject");
        selected = &candidate;
    }
    require(selected != nullptr,
            scope + " should resolve a governance subject");
    return *selected;
}

void require_selected_snapshot_version(const ShotContainerFormalObject& shot_formal,
                                       const node::ObjectRef& expected_composition_version,
                                       const std::string& scope) {
    const auto& current_formal =
        require_selected_shot_version(shot_formal,
                                      shot_formal.current_version_id,
                                      scope + " current pointer");
    require(current_formal.current,
            scope + " current pointer should select the current formal shot version");
    require(current_formal.composition.same_identity(expected_composition_version),
            scope + " current pointer should expose the composition identity");
    require(!current_formal.composition.has_version(),
            scope + " current pointer should keep the composition identity versionless");
    require(current_formal.composition_version.matches_exact(expected_composition_version),
            scope + " current pointer should expose the exact composition version");

    const auto& delivery_formal =
        require_selected_shot_version(shot_formal,
                                      shot_formal.delivery_version_id,
                                      scope + " delivery pointer");
    require(delivery_formal.delivery_candidate,
            scope + " delivery pointer should select the delivery candidate");
    require(delivery_formal.composition.same_identity(expected_composition_version),
            scope + " delivery pointer should expose the composition identity");
    require(!delivery_formal.composition.has_version(),
            scope + " delivery pointer should keep the composition identity versionless");
    require(delivery_formal.composition_version.matches_exact(expected_composition_version),
            scope + " delivery pointer should expose the exact composition version");
}

void require_same_route(const node::ObjectLifecycleRoute& actual,
                        const node::ObjectLifecycleRoute& expected,
                        const std::string& scope) {
    require(actual.project.object_id == expected.project.object_id,
            scope + " should keep the project anchor");
    require(actual.timeline.object_id == expected.timeline.object_id,
            scope + " should keep the timeline anchor");
    require(actual.history.object_id == expected.history.object_id,
            scope + " should keep the history anchor");
    require(actual.delivery.object_id == expected.delivery.object_id,
            scope + " should keep the delivery anchor");
}

void assert_public_compositing_object_refs() {
    CompositionAsset composition("RefContract");

    SequenceRoundtripBinding archived_roundtrip;
    archived_roundtrip.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    archived_roundtrip.mode = SequenceRoundtripMode::Bidirectional;
    archived_roundtrip.time_map = make_time_map();

    const StableId archived_roundtrip_id = archived_roundtrip.binding_id;
    require_ok(composition.bind_sequence_roundtrip(archived_roundtrip),
               "public ref contract archived roundtrip bind failed");

    NestedCompositionLink archived_nested;
    archived_nested.composition =
        node::make_internal_ref(node::ObjectKind::Composition,
                                StableId::generate(),
                                StableId::generate(),
                                "hola.compositing.Composition",
                                "hola.compositing.composition");
    archived_nested.time_map = make_time_map();
    const StableId archived_nested_id = archived_nested.link_id;
    require_ok(composition.add_nested_composition(archived_nested),
               "public ref contract archived nested bind failed");

    const StableId archived_version_id = composition.version().version_id;
    require(require_ok(composition.sequence_roundtrip_ref(),
                       "public ref contract live roundtrip ref before fork")
                .matches(make_roundtrip_ref(archived_roundtrip_id)),
            "public ref contract live roundtrip ref before fork should expose the formal identity");
    require(require_ok(composition.sequence_roundtrip_ref(archived_version_id),
                       "public ref contract archived exact roundtrip ref before fork")
                .matches_exact(make_roundtrip_ref(archived_roundtrip_id, archived_version_id)),
            "public ref contract archived exact roundtrip ref before fork should expose the exact version");
    require(require_ok(composition.nested_composition_ref(archived_nested_id),
                       "public ref contract live nested ref before fork")
                .matches(make_nested_ref(archived_nested_id)),
            "public ref contract live nested ref before fork should expose the formal identity");
    require(require_ok(composition.nested_composition_ref(archived_nested_id, archived_version_id),
                       "public ref contract archived exact nested ref before fork")
                .matches_exact(make_nested_ref(archived_nested_id, archived_version_id)),
            "public ref contract archived exact nested ref before fork should expose the exact version");

    require_ok(composition.fork_version("ref-contract-live"),
               "public ref contract composition fork failed");

    SequenceRoundtripBinding current_roundtrip;
    current_roundtrip.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    current_roundtrip.mode = SequenceRoundtripMode::PushToSequence;
    current_roundtrip.time_map = make_time_map();
    const StableId current_roundtrip_id = current_roundtrip.binding_id;
    require_ok(composition.bind_sequence_roundtrip(current_roundtrip),
               "public ref contract current roundtrip bind failed");

    require_ok(composition.remove_nested_composition_instance(archived_nested_id),
               "public ref contract archived nested remove failed");
    NestedCompositionLink current_nested;
    current_nested.composition =
        node::make_internal_ref(node::ObjectKind::Composition,
                                StableId::generate(),
                                StableId::generate(),
                                "hola.compositing.Composition",
                                "hola.compositing.composition");
    current_nested.time_map = make_time_map();
    const StableId current_nested_id = current_nested.link_id;
    require_ok(composition.add_nested_composition(current_nested),
               "public ref contract current nested bind failed");

    require(require_ok(composition.sequence_roundtrip_ref(),
                       "public ref contract live roundtrip ref after fork")
                .matches(make_roundtrip_ref(current_roundtrip_id)),
            "public ref contract live roundtrip ref after fork should expose the current formal identity");
    require(require_ok(composition.sequence_roundtrip_ref(archived_version_id),
                       "public ref contract archived exact roundtrip ref after fork")
                .matches_exact(make_roundtrip_ref(archived_roundtrip_id, archived_version_id)),
            "public ref contract archived exact roundtrip ref after fork should keep the archived binding identity");
    require(require_ok(composition.nested_composition_ref(current_nested_id),
                       "public ref contract live nested ref after fork")
                .matches(make_nested_ref(current_nested_id)),
            "public ref contract live nested ref after fork should expose the current formal identity");
    require(require_ok(composition.nested_composition_ref(archived_nested_id, archived_version_id),
                       "public ref contract archived exact nested ref after fork")
                .matches_exact(make_nested_ref(archived_nested_id, archived_version_id)),
            "public ref contract archived exact nested ref after fork should keep the archived link identity");

    auto missing_live_archived_nested = composition.nested_composition_ref(archived_nested_id);
    require(!missing_live_archived_nested.ok(),
            "public ref contract archived nested link should disappear from the live composition");
    require_error(missing_live_archived_nested.error(),
                  StatusCode::NotFound,
                  "nested composition link was not found",
                  "public ref contract missing live archived nested");

    auto missing_archived_current_nested =
        composition.nested_composition_ref(current_nested_id, archived_version_id);
    require(!missing_archived_current_nested.ok(),
            "public ref contract current nested link should not appear in the archived version");
    require_error(missing_archived_current_nested.error(),
                  StatusCode::NotFound,
                  "nested composition link was not found in the selected version",
                  "public ref contract missing archived current nested");

    ShotContainer shot("SHOT_REF_CONTRACT");
    require(shot.shot_version_identity_ref().matches(
                make_shot_version_identity_ref(shot.shot_version_lineage_id())),
            "public ref contract shot version identity helper should expose the lineage identity");
}

void assert_formal_compositing_object_model() {
    const StableId project_id = StableId::generate();
    const StableId timeline_a = StableId::generate();
    const StableId timeline_b = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();

    const auto main_graph = node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                                    StableId::generate(),
                                                    StableId::generate(),
                                                    "hola.node.GraphDocument",
                                                    "hola.node.graph_document");
    const auto nested_graph = node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                                      StableId::generate(),
                                                      StableId::generate(),
                                                      "hola.node.GraphDocument",
                                                      "hola.node.graph_document");

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    rules.require_graph_document_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo main_info;
    main_info.name = "MainComp";
    main_info.width = 1920;
    main_info.height = 1080;
    main_info.frame_rate = Rational(24, 1);
    main_info.duration = Rational(120, 1);
    main_info.graph_document = main_graph;
    main_info.lifecycle_route = make_route(project_id, timeline_a, history_id, delivery_id);
    main_info.sequence_roundtrip = SequenceRoundtripBinding{};
    main_info.sequence_roundtrip->sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    const auto main_sequence_identity = main_info.sequence_roundtrip->sequence;
    const StableId main_sequence_imported_version_id = StableId::generate();
    const StableId main_sequence_exported_version_id = StableId::generate();
    main_info.sequence_roundtrip->mode = SequenceRoundtripMode::Bidirectional;
    main_info.sequence_roundtrip->time_map = make_time_map();
    main_info.sequence_roundtrip->imported_version_id = main_sequence_imported_version_id;
    main_info.sequence_roundtrip->exported_version_id = main_sequence_exported_version_id;

    auto main_comp = require_ok(database.create_composition(main_info),
                                "main composition creation failed");
    const auto main_comp_version =
        require_ok(main_comp->version_ref(main_comp->version().version_id),
                   "main composition version ref failed");

    CompositionAssetCreateInfo nested_info;
    nested_info.name = "NestedComp";
    nested_info.width = 1280;
    nested_info.height = 720;
    nested_info.frame_rate = Rational(24, 1);
    nested_info.duration = Rational(60, 1);
    nested_info.graph_document = nested_graph;
    nested_info.lifecycle_route = make_route(project_id, timeline_b, history_id, delivery_id);

    auto nested_comp = require_ok(database.create_composition(nested_info),
                                  "nested composition creation failed");

    NestedCompositionLink invalid_nested_kind = {};
    invalid_nested_kind.composition =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                StableId::generate(),
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    invalid_nested_kind.time_map = make_time_map();
    auto invalid_nested_kind_status = invalid_nested_kind.validate();
    require(!invalid_nested_kind_status.ok(),
            "nested composition should reject non-composition targets");
    require_error(invalid_nested_kind_status.error(),
                  StatusCode::FailedPrecondition,
                  "nested composition link must reference a composition object",
                  "nested composition kind validation");

    NestedCompositionLink invalid_nested_version = {};
    invalid_nested_version.composition = nested_comp->to_ref();
    invalid_nested_version.time_map = make_time_map();
    auto invalid_nested_version_status = invalid_nested_version.validate();
    require(!invalid_nested_version_status.ok(),
            "nested composition should require an exact composition version");
    require_error(invalid_nested_version_status.error(),
                  StatusCode::FailedPrecondition,
                  "nested composition link must reference an exact composition version",
                  "nested composition exact-version validation");

    NestedCompositionLink nested_link;
    nested_link.composition = nested_comp->to_ref().with_version(nested_comp->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(main_comp->object_id(), nested_link),
               "nested composition binding failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_0010";
    shot_info.description = "formal compositing smoke";
    shot_info.lifecycle_route = make_route(project_id, StableId::generate(), history_id, delivery_id);
    auto shot = require_ok(database.create_shot(shot_info), "shot creation failed");

    ShotVersionCreateInfo invalid_shot_kind_info;
    invalid_shot_kind_info.composition =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                StableId::generate(),
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    auto invalid_shot_kind_status = shot->add_version(invalid_shot_kind_info);
    require(!invalid_shot_kind_status.ok(),
            "shot versions should reject non-composition targets");
    require_error(invalid_shot_kind_status.error(),
                  StatusCode::InvalidArgument,
                  "shot version must reference a composition object",
                  "shot version kind validation");

    ShotVersionCreateInfo invalid_shot_version_info;
    invalid_shot_version_info.composition = main_comp->to_ref();
    auto invalid_shot_version_status = shot->add_version(invalid_shot_version_info);
    require(!invalid_shot_version_status.ok(),
            "shot versions should require an exact composition version");
    require_error(invalid_shot_version_status.error(),
                  StatusCode::InvalidArgument,
                  "shot version composition reference must include a composition version boundary",
                  "shot version exact-version validation");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = main_comp->to_ref().with_version(main_comp->version().version_id);
    shot_version_info.label = "main-delivery";
    shot_version_info.lifecycle_route = make_route(project_id,
                                                   StableId::generate(),
                                                   history_id,
                                                   delivery_id);
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "shot version append failed");
    const auto shot_version =
        require_ok(shot->version_ref(shot_version_id), "shot version ref failed");

    require_ok(shot->set_current_version(shot_version_id), "setting current shot version failed");
    require_ok(shot->set_delivery_version(shot_version_id), "setting delivery shot version failed");
    require_ok(shot->mark_version_published(shot_version_id, true),
               "marking shot version published failed");
    const StableId archived_shot_container_version_id = shot->version().version_id;
    require_ok(shot->fork_version("delivery-pass"), "forking shot container version failed");
    const StableId current_shot_container_version_id = shot->version().version_id;
    const auto current_shot_container_version =
        require_ok(shot->container_version_ref(current_shot_container_version_id),
                   "current shot container version ref failed");

    const StableId composition_ticket =
        require_ok(database.open_composition_ticket(main_comp->object_id(), "review"),
                   "opening composition ticket failed");
    const StableId composition_version_ticket =
        require_ok(database.open_composition_version_ticket(main_comp->object_id(),
                                                            main_comp->version().version_id,
                                                            "review"),
                   "opening composition version ticket failed");
    const auto external_composition_version_ticket =
        require_ok(database.approval_hub()->create_ticket(main_comp_version,
                                                          "external-review"),
                   "creating external composition version ticket failed");
    require_ok(database.attach_composition_version_ticket(
                   main_comp->object_id(),
                   main_comp->version().version_id,
                   external_composition_version_ticket->ticket_id),
               "attaching external composition version ticket failed");
    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "shot-review"),
                   "opening shot ticket failed");
    const StableId shot_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     shot_version_id,
                                                     "shot-review"),
                   "opening shot version ticket failed");
    const auto external_shot_version_ticket =
        require_ok(database.approval_hub()->create_ticket(shot_version,
                                                          "external-shot-review"),
                   "creating external shot version ticket failed");
    require_ok(database.attach_shot_version_ticket(shot->object_id(),
                                                   shot_version_id,
                                                   external_shot_version_ticket->ticket_id),
               "attaching external shot version ticket failed");
    const auto shot_container_version_ticket =
        require_ok(database.approval_hub()->create_ticket(current_shot_container_version,
                                                          "shot-container-review"),
                   "creating shot container version ticket failed");
    require_ok(database.attach_shot_container_version_ticket(shot->object_id(),
                                                             current_shot_container_version_id,
                                                             shot_container_version_ticket->ticket_id),
               "attaching shot container version ticket failed");

    require_ok(database.approval_hub()->set_ticket_state(composition_ticket,
                                                         effects::ApprovalState::InReview),
               "composition ticket state update failed");
    require_ok(database.approval_hub()->set_ticket_state(composition_version_ticket,
                                                         effects::ApprovalState::Approved),
               "composition version ticket state update failed");
    require_ok(database.approval_hub()->set_ticket_state(shot_ticket,
                                                         effects::ApprovalState::InReview),
               "shot ticket state update failed");
    require_ok(database.approval_hub()->set_ticket_state(shot_version_ticket,
                                                         effects::ApprovalState::Approved),
               "shot version ticket state update failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(external_shot_version_ticket->ticket_id,
                                                         effects::ApprovalState::Rejected),
               "external shot version ticket state update failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(shot_container_version_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "shot container version ticket state update failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(
                   external_composition_version_ticket->ticket_id,
                   effects::ApprovalState::ChangesRequested),
               "external composition version ticket state update failed");

    require_ok(database.validate(), "compositing database validation failed");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "compositing object model validation failed");

    auto main_formal = require_ok(model.composition(main_comp->object_id()),
                                  "composition formal projection failed");
    require(main_formal.graph_document.same_identity(main_graph.with_version({})),
            "main composition should expose the graph document identity");
    require(!main_formal.graph_document.has_version(),
            "main composition graph document identity should not carry a version");
    require(main_formal.graph_document_version.matches_exact(main_graph),
            "main composition should expose the exact graph document version");
    require(main_formal.sequence_roundtrip.has_value(),
            "main composition should expose a sequence roundtrip");
    require(main_formal.sequence_roundtrip->sequence.same_identity(main_sequence_identity),
            "main composition should expose the sequence identity");
    require(!main_formal.sequence_roundtrip->sequence.has_version(),
            "main composition sequence identity should not carry a version");
    require(main_formal.sequence_roundtrip->sequence_version.matches_exact(
                main_sequence_identity.with_version(main_sequence_exported_version_id)),
            "main composition should expose the preferred exact sequence version");
    require(main_formal.child_composition_ids.size() == 1 &&
                main_formal.child_composition_ids.front() == nested_comp->object_id(),
            "main composition should expose the nested child composition");
    require(main_formal.approval.has_attached_ticket(composition_ticket),
            "composition formal approval should contain the composition ticket");
    require(main_formal.approval.has_attached_ticket(composition_version_ticket),
            "composition formal approval should contain the composition version ticket");
    require(main_formal.approval.has_attached_ticket(external_composition_version_ticket->ticket_id),
            "composition formal approval should contain the externally attached composition version ticket");
    require(main_formal.shot_ids.size() == 1 && main_formal.shot_ids.front() == shot->object_id(),
            "composition formal should expose the referencing shot");
    require(main_formal.shot_versions.size() == 2,
            "composition formal should expose the shot across archived and current container versions");
    require(main_formal.shot_deliveries.size() == 1,
            "composition formal should expose selected delivery shots that return this composition version");
    require(main_formal.shot_deliveries.front().shot_id == shot->object_id(),
            "composition formal delivery should preserve the shot identity");
    require(main_formal.shot_deliveries.front().composition_version.matches_exact(main_comp_version),
            "composition formal delivery should target the selected exact composition version");
    require(main_formal.shot_deliveries.front().shot_version.matches_exact(shot_version),
            "composition formal delivery should expose the selected exact shot version");
    require(main_formal.shot_deliveries.front().approval.resolved_state ==
                effects::ApprovalState::Rejected,
            "composition formal delivery should carry the selected shot-version approval projection");
    require(std::any_of(main_formal.shot_versions.begin(), main_formal.shot_versions.end(),
                        [&](const ShotVersionFormalObject& shot_version_formal) {
                            return shot_version_formal.shot_container_version_id ==
                                   archived_shot_container_version_id;
                        }),
            "composition formal should expose the archived shot container version relationship");
    require(std::any_of(main_formal.shot_versions.begin(), main_formal.shot_versions.end(),
                        [&](const ShotVersionFormalObject& shot_version_formal) {
                            return shot_version_formal.shot_container_version_id ==
                                   current_shot_container_version_id;
                        }),
            "composition formal should expose the current shot container version relationship");

    auto invalid_composition_identity_formal = main_formal;
    invalid_composition_identity_formal.composition =
        invalid_composition_identity_formal.composition.with_version(
            invalid_composition_identity_formal.composition_version_id);
    auto invalid_composition_identity_status = invalid_composition_identity_formal.validate();
    require(!invalid_composition_identity_status.ok(),
            "composition formal should reject an exact-version identity ref");
    require_error(invalid_composition_identity_status.error(),
                  StatusCode::FailedPrecondition,
                  "composition formal object identity ref cannot carry an exact version",
                  "composition formal identity validation");

    auto invalid_composition_approval_formal = main_formal;
    invalid_composition_approval_formal.approval.exact_object =
        nested_comp->to_ref().with_version(nested_comp->version().version_id);
    auto invalid_composition_approval_status = invalid_composition_approval_formal.validate();
    require(!invalid_composition_approval_status.ok(),
            "composition formal should reject an approval projection bound to another composition");
    require_error(
        invalid_composition_approval_status.error(),
        StatusCode::FailedPrecondition,
        "composition formal object approval projection must target the selected composition refs",
        "composition formal approval projection validation");

    auto invalid_nested_parent_formal = main_formal;
    invalid_nested_parent_formal.nested_compositions.front().parent_composition_version =
        nested_comp->to_ref().with_version(main_formal.composition_version_id);
    auto invalid_nested_parent_status = invalid_nested_parent_formal.validate();
    require(!invalid_nested_parent_status.ok(),
            "composition formal should reject nested links that do not point back to the selected composition");
    require(invalid_nested_parent_status.error().code() == StatusCode::FailedPrecondition,
            "composition formal nested parent validation should fail with failed precondition");
    const auto& invalid_nested_parent_message = invalid_nested_parent_status.error().message();
    require(invalid_nested_parent_message ==
                    "composition formal object nested children must point back to the selected composition version" ||
                invalid_nested_parent_message ==
                    "nested composition parent refs must share the same identity",
            "composition formal nested parent validation: unexpected status message " +
                invalid_nested_parent_message);

    auto invalid_shot_embedding_formal = main_formal;
    invalid_shot_embedding_formal.shot_versions.front().composition = nested_comp->to_ref();
    invalid_shot_embedding_formal.shot_versions.front().composition_version =
        nested_comp->to_ref().with_version(nested_comp->version().version_id);
    auto invalid_shot_embedding_status = invalid_shot_embedding_formal.validate();
    require(!invalid_shot_embedding_status.ok(),
            "composition formal should reject embedded shot versions that target another composition");
    require(invalid_shot_embedding_status.error().code() == StatusCode::FailedPrecondition,
            "composition formal shot embedding validation should fail with failed precondition");
    const auto& invalid_shot_embedding_message = invalid_shot_embedding_status.error().message();
    require(invalid_shot_embedding_message ==
                    "composition formal object embedded shot versions must target this composition identity" ||
                invalid_shot_embedding_message ==
                    "shot version formal object composition refs must share the same identity",
            "composition formal shot embedding validation: unexpected status message " +
                invalid_shot_embedding_message);

    auto shot_version_formal =
        require_ok(model.shot_version(shot->object_id(), shot_version_id),
                   "shot version formal projection failed");
    require(shot_version_formal.composition.same_identity(main_comp->to_ref()),
            "shot version formal should expose the composition identity");
    require(!shot_version_formal.composition.has_version(),
            "shot version formal composition identity should not carry a version");
    require(shot_version_formal.composition_version.matches_exact(main_comp_version),
            "shot version formal should expose the exact composition version");
    require(shot_version_formal.approval.has_attached_ticket(shot_version_ticket),
            "shot version formal approval should contain the opened shot-version ticket");
    require(shot_version_formal.approval.has_attached_ticket(external_shot_version_ticket->ticket_id),
            "shot version formal approval should contain the externally attached shot-version ticket");
    require(shot_version_formal.approval.resolved_state == effects::ApprovalState::Rejected,
            "shot version formal approval should resolve from the externally attached latest ticket");
    require(shot_version_formal.approval.bindings.size() == 2,
            "shot version formal approval should expose both shot-version approval bindings");
    const auto* latest_shot_version_binding = shot_version_formal.approval.latest_binding();
    require(latest_shot_version_binding != nullptr,
            "shot version formal approval should expose the latest approval binding");
    require(latest_shot_version_binding->ticket_id == external_shot_version_ticket->ticket_id,
            "shot version formal approval should expose the externally attached latest ticket");
    require(latest_shot_version_binding->attached_to_exact_object,
            "shot version formal approval binding should be attached to the exact shot version");
    require(!latest_shot_version_binding->attached_to_formal_object,
            "shot version formal approval binding should not be attached to the formal shot object");
    require(latest_shot_version_binding->exact_target,
            "shot version formal approval binding should target an exact shot version");
    require(latest_shot_version_binding->target.matches_exact(shot_version),
            "shot version formal approval binding should target the selected exact shot version");
    require(latest_shot_version_binding->approved_version_id == shot_version_id,
            "shot version formal approval binding should record the selected shot version id");
    require_same_route(latest_shot_version_binding->lifecycle_route,
                       shot_version_info.lifecycle_route,
                       "shot version formal approval binding reverse lookup");
    auto invalid_shot_version_approval_formal = shot_version_formal;
    invalid_shot_version_approval_formal.approval.exact_object =
        invalid_shot_version_approval_formal.shot_version_identity.with_version(StableId::generate());
    auto invalid_shot_version_approval_status = invalid_shot_version_approval_formal.validate();
    require(!invalid_shot_version_approval_status.ok(),
            "shot version formal should reject an approval projection bound to another exact shot version");
    require_error(
        invalid_shot_version_approval_status.error(),
        StatusCode::FailedPrecondition,
        "shot version formal object approval projection must target the selected shot version refs",
        "shot version formal approval projection validation");
    require(require_ok(database.approval_state_for_composition(main_comp->object_id()),
                       "composition approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "composition approval state should stay governed by the composition-level ticket");
    require(require_ok(database.approval_state_for_composition_version(
                           main_comp->object_id(),
                           main_comp->version().version_id),
                       "composition version approval state lookup failed") ==
                effects::ApprovalState::ChangesRequested,
            "composition version approval state should reflect the externally attached ticket");

    auto nested_formal = require_ok(model.nested_composition(nested_link_id),
                                    "nested composition formal projection failed");
    require(nested_formal.child_composition.same_identity(nested_comp->to_ref()),
            "nested composition should reference the nested composition");

    auto shot_formal = require_ok(model.shot(shot->object_id()), "shot formal projection failed");
    require_ok(shot_formal.validate(), "shot formal self-validation should pass");
    require(shot_formal.versions.size() == 1, "shot formal should contain one version");
    require(shot_formal.approval.has_attached_ticket(shot_ticket),
            "shot formal approval should contain the shot ticket");
    require(shot_formal.approval.has_attached_ticket(shot_container_version_ticket->ticket_id),
            "shot formal approval should contain the shot container version ticket");
    require(shot_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "shot formal approval should resolve the latest shot container version ticket state");
    require(shot_formal.versions.front().approval.has_attached_ticket(shot_version_ticket),
            "shot version formal approval should contain the shot version ticket");
    require(shot_formal.versions.front().approval.has_attached_ticket(
                external_shot_version_ticket->ticket_id),
            "embedded shot version formal approval should contain the externally attached shot-version ticket");
    require(shot_formal.versions.front().approval.resolved_state == effects::ApprovalState::Rejected,
            "embedded shot version formal approval should resolve from the externally attached latest ticket");
    require(shot_formal.versions.front().delivery_candidate,
            "shot version should be the delivery candidate");
    require(shot_formal.versions.front().published,
            "shot version should be marked as published");
    require(require_ok(database.approval_state_for_shot(shot->object_id()),
                       "shot approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "shot approval state should resolve from the shot-level ticket only");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           current_shot_container_version_id),
                       "shot container version approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "shot container version approval state should reflect the attached ticket");
    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                shot_version_id),
                       "shot version approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "shot version approval state should resolve from the externally attached latest ticket");

    auto mismatched_shot_formal = shot_formal;
    mismatched_shot_formal.shot_container_version =
        mismatched_shot_formal.shot_container_version.with_version(archived_shot_container_version_id);
    auto mismatched_shot_formal_status = mismatched_shot_formal.validate();
    require(!mismatched_shot_formal_status.ok(),
            "shot formal should reject a mismatched container exact-version ref");
    require_error(mismatched_shot_formal_status.error(),
                  StatusCode::FailedPrecondition,
                  "shot container formal object exact-version ref does not match shot container version id",
                  "shot container exact-version validation");
    auto invalid_shot_approval_formal = shot_formal;
    invalid_shot_approval_formal.approval.exact_object =
        invalid_shot_approval_formal.shot.with_version(archived_shot_container_version_id);
    auto invalid_shot_approval_status = invalid_shot_approval_formal.validate();
    require(!invalid_shot_approval_status.ok(),
            "shot formal should reject an approval projection bound to another exact shot container version");
    require_error(
        invalid_shot_approval_status.error(),
        StatusCode::FailedPrecondition,
        "shot container formal object approval projection must target the selected shot refs",
        "shot container formal approval projection validation");

    auto invalid_lifecycle_anchor_shot_formal = shot_formal;
    invalid_lifecycle_anchor_shot_formal.versions.front().introduced_in_container_version_id =
        StableId::generate();
    auto invalid_lifecycle_anchor_status = invalid_lifecycle_anchor_shot_formal.validate();
    require(!invalid_lifecycle_anchor_status.ok(),
            "shot formal should reject an unresolved introduced container version anchor");
    require_error(
        invalid_lifecycle_anchor_status.error(),
        StatusCode::FailedPrecondition,
        "shot container formal object shot version introduced container version id does not resolve to the selected or archived container versions",
        "shot container lifecycle anchor validation");

    auto relationships =
        require_ok(database.shot_version_relationships(shot->object_id()),
                   "shot version relationships failed");
    require(relationships.size() == 1, "shot version relationships should contain one item");
    require(relationships.front().formal_approval_ticket_ids.empty(),
            "shot version relationship should keep formal shot-version approvals separate and empty");
    require(relationships.front().exact_version_approval_ticket_ids.size() == 2 &&
                relationships.front().exact_version_approval_ticket_ids.front() ==
                    shot_version_ticket &&
                relationships.front().exact_version_approval_ticket_ids.back() ==
                    external_shot_version_ticket->ticket_id,
            "shot version relationship should keep exact shot-version approvals separate");
    require(relationships.front().approval_ticket_ids.size() == 2 &&
                relationships.front().approval_ticket_ids.front() == shot_version_ticket &&
                relationships.front().approval_ticket_ids.back() ==
                    external_shot_version_ticket->ticket_id,
            "shot version relationship should preserve both shot-version approval tickets");
    require(relationships.front().approval_state == effects::ApprovalState::Rejected,
            "shot version relationship approval state should resolve from the externally attached latest ticket");

    auto delivery_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id()),
                   "shot delivery manifest build failed");
    require(delivery_manifest.shot_container_version_id == current_shot_container_version_id,
            "shot delivery manifest should bind to the current shot container version");
    require(delivery_manifest.shot_container_version.matches_exact(current_shot_container_version),
            "shot delivery manifest should expose the current exact shot container version");
    require(delivery_manifest.formal_approval_ticket_ids.empty(),
            "shot delivery manifest should keep formal shot-version approvals separate and empty");
    require(delivery_manifest.exact_version_approval_ticket_ids.size() == 2 &&
                delivery_manifest.exact_version_approval_ticket_ids.front() == shot_version_ticket &&
                delivery_manifest.exact_version_approval_ticket_ids.back() ==
                    external_shot_version_ticket->ticket_id,
            "shot delivery manifest should keep both selected exact shot-version approvals separately");
    require(delivery_manifest.approval_ticket_ids.size() == 2 &&
                delivery_manifest.approval_ticket_ids.front() == shot_version_ticket &&
                delivery_manifest.approval_ticket_ids.back() ==
                    external_shot_version_ticket->ticket_id,
            "shot delivery manifest should keep both selected shot-version approval tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      composition_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "shot delivery manifest should exclude composition-level approval tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      composition_version_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "shot delivery manifest should exclude exact composition-version approval tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      external_composition_version_ticket->ticket_id) ==
                delivery_manifest.approval_ticket_ids.end(),
            "shot delivery manifest should exclude externally attached exact composition-version approval tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      shot_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "shot delivery manifest should exclude shot-level approval tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      shot_container_version_ticket->ticket_id) ==
                delivery_manifest.approval_ticket_ids.end(),
            "shot delivery manifest should exclude shot container-version approval tickets");
    require(delivery_manifest.approval_state == effects::ApprovalState::Rejected,
            "shot delivery manifest should resolve approval state from the externally attached latest shot-version ticket");
    require(delivery_manifest.delivery_candidate,
            "shot delivery manifest should identify the delivery candidate");
    require(delivery_manifest.published,
            "shot delivery manifest should preserve published state");

    auto project_objects =
        require_ok(database.objects_for_project_anchor(project_id),
                   "project anchor lookup failed");
    require(contains_object(project_objects, main_comp->to_ref()),
            "project anchor bindings should contain the main composition");
    require(contains_object(project_objects, shot->to_ref()),
            "project anchor bindings should contain the shot");

    auto snapshot = require_ok(model.snapshot(), "formal compositing snapshot failed");
    require(snapshot.compositions.size() == 2, "snapshot should expose two compositions");
    size_t expected_composition_version_count = 0;
    for (const auto& composition : snapshot.compositions) {
        expected_composition_version_count += composition.versions.size();
    }
    require(snapshot.composition_versions.size() == expected_composition_version_count,
            "snapshot should expose every embedded composition version as a top-level formal object");
    require(snapshot.sequence_roundtrips.size() == 1, "snapshot should expose one roundtrip");
    require(snapshot.nested_compositions.size() == 1, "snapshot should expose one nested link");
    require(snapshot.shots.size() == 1, "snapshot should expose one shot");
    size_t expected_shot_container_version_count = 0;
    size_t expected_shot_version_count = 0;
    for (const auto& shot : snapshot.shots) {
        expected_shot_container_version_count += shot.container_versions.size();
        for (const auto& container_version : shot.container_versions) {
            expected_shot_version_count += container_version.shot_versions.size();
        }
    }
    require(snapshot.shot_container_versions.size() == expected_shot_container_version_count,
            "snapshot should expose every embedded shot container version as a top-level formal object");
    require(snapshot.shot_versions.size() == expected_shot_version_count,
            "snapshot should expose every embedded shot version context as a top-level formal object");
    size_t expected_governance_subject_count = snapshot.compositions.size() +
                                               snapshot.sequence_roundtrips.size() +
                                               snapshot.nested_compositions.size() +
                                               snapshot.shots.size();
    for (const auto& shot_snapshot : snapshot.shots) {
        expected_governance_subject_count += shot_snapshot.versions.size();
    }
    require(snapshot.governance_subjects.size() == expected_governance_subject_count,
            "snapshot should expose every current governable compositing object as a top-level governance subject");
    const auto& snapshot_main_subject =
        require_governance_subject(snapshot.governance_subjects,
                                   main_comp->to_ref(),
                                   "snapshot governance main composition subject");
    require(snapshot_main_subject.exact_object.matches_exact(main_comp_version),
            "snapshot governance subject should expose the exact main composition version");
    const auto& snapshot_shot_subject =
        require_governance_subject(snapshot.governance_subjects,
                                   shot->to_ref(),
                                   "snapshot governance shot subject");
    require(snapshot_shot_subject.exact_object.matches_exact(current_shot_container_version),
            "snapshot governance subject should expose the exact current shot container version");
    require_ok(snapshot.validate(), "formal compositing snapshot self-validation failed");

    require(!snapshot.composition_versions.empty(),
            "snapshot should have composition versions for mirror validation");
    auto missing_composition_version_snapshot = snapshot;
    missing_composition_version_snapshot.composition_versions.pop_back();
    auto missing_composition_version_status = missing_composition_version_snapshot.validate();
    require(!missing_composition_version_status.ok(),
            "snapshot validation should reject missing top-level composition version mirrors");
    require_error(missing_composition_version_status.error(),
                  StatusCode::FailedPrecondition,
                  "top-level composition version collection must mirror embedded composition version histories",
                  "snapshot missing composition version mirror validation");

    auto missing_roundtrip_snapshot = snapshot;
    missing_roundtrip_snapshot.sequence_roundtrips.clear();
    auto missing_roundtrip_status = missing_roundtrip_snapshot.validate();
    require(!missing_roundtrip_status.ok(),
            "snapshot validation should reject missing top-level roundtrip mirrors");
    require_error(missing_roundtrip_status.error(),
                  StatusCode::FailedPrecondition,
                  "top-level sequence roundtrip collection must mirror embedded composition roundtrips",
                  "snapshot missing roundtrip mirror validation");

    auto duplicate_nested_snapshot = snapshot;
    duplicate_nested_snapshot.nested_compositions.push_back(snapshot.nested_compositions.front());
    auto duplicate_nested_status = duplicate_nested_snapshot.validate();
    require(!duplicate_nested_status.ok(),
            "snapshot validation should reject duplicate top-level nested links");
    require_error(duplicate_nested_status.error(),
                  StatusCode::AlreadyExists,
                  "nested composition link ids must be unique",
                  "snapshot duplicate nested link validation");

    require(!snapshot.shot_versions.empty(),
            "snapshot should have shot versions for mirror validation");
    auto duplicate_shot_version_snapshot = snapshot;
    duplicate_shot_version_snapshot.shot_versions.push_back(snapshot.shot_versions.front());
    auto duplicate_shot_version_status = duplicate_shot_version_snapshot.validate();
    require(!duplicate_shot_version_status.ok(),
            "snapshot validation should reject duplicate top-level shot version contexts");
    require_error(duplicate_shot_version_status.error(),
                  StatusCode::AlreadyExists,
                  "shot version context refs must be unique",
                  "snapshot duplicate shot version context validation");

    require(!snapshot.governance_subjects.empty(),
            "snapshot should have governance subjects for mirror validation");
    auto missing_governance_subject_snapshot = snapshot;
    missing_governance_subject_snapshot.governance_subjects.pop_back();
    auto missing_governance_subject_status = missing_governance_subject_snapshot.validate();
    require(!missing_governance_subject_status.ok(),
            "snapshot validation should reject missing top-level governance subject mirrors");
    require_error(missing_governance_subject_status.error(),
                  StatusCode::FailedPrecondition,
                  "top-level governance subject collection must mirror current governable compositing objects",
                  "snapshot missing governance subject mirror validation");

    auto duplicate_governance_subject_snapshot = snapshot;
    duplicate_governance_subject_snapshot.governance_subjects.push_back(
        snapshot.governance_subjects.front());
    auto duplicate_governance_subject_status = duplicate_governance_subject_snapshot.validate();
    require(!duplicate_governance_subject_status.ok(),
            "snapshot validation should reject duplicate top-level governance subjects");
    require_error(duplicate_governance_subject_status.error(),
                  StatusCode::AlreadyExists,
                  "governance subject identities must be unique",
                  "snapshot duplicate governance subject validation");
}

void assert_shot_formal_embedded_ancestry_validation() {
    const StableId project_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "ShotAncestryComp";
    composition_info.width = 1920;
    composition_info.height = 1080;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(96, 1);
    composition_info.lifecycle_route =
        make_route(project_id, StableId::generate(), history_id, delivery_id);
    auto composition = require_ok(database.create_composition(composition_info),
                                  "shot ancestry composition creation failed");
    const auto composition_ref =
        composition->to_ref().with_version(composition->version().version_id);

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_ANCESTRY_0010";
    shot_info.description = "shot formal embedded ancestry validation smoke";
    shot_info.lifecycle_route =
        make_route(project_id, StableId::generate(), history_id, delivery_id);
    auto shot = require_ok(database.create_shot(shot_info), "shot ancestry shot creation failed");

    ShotVersionCreateInfo root_version_info;
    root_version_info.composition = composition_ref;
    root_version_info.label = "root";
    const StableId root_version_id =
        require_ok(database.append_shot_version(shot->object_id(), root_version_info),
                   "shot ancestry root version append failed");

    ShotVersionCreateInfo child_version_info;
    child_version_info.composition = composition_ref;
    child_version_info.parent_version_id = root_version_id;
    child_version_info.label = "child";
    const StableId child_version_id =
        require_ok(database.append_shot_version(shot->object_id(), child_version_info),
                   "shot ancestry child version append failed");

    require_ok(shot->set_current_version(child_version_id),
               "setting shot ancestry current version failed");
    require_ok(shot->set_delivery_version(child_version_id),
               "setting shot ancestry delivery version failed");

    require_ok(database.validate(), "shot ancestry database validation failed");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "shot ancestry object model validation failed");

    auto shot_formal =
        require_ok(model.shot(shot->object_id()), "shot ancestry formal projection failed");
    require_ok(shot_formal.validate(), "shot ancestry formal self-validation should pass");
    require(shot_formal.versions.size() == 2,
            "shot ancestry formal should contain a parent/child pair");

    auto invalid_parent_shot_formal = shot_formal;
    auto invalid_child_it =
        std::find_if(invalid_parent_shot_formal.versions.begin(),
                     invalid_parent_shot_formal.versions.end(),
                     [&](const ShotVersionFormalObject& shot_version_formal) {
                         return shot_version_formal.shot_version_id == child_version_id;
                     });
    require(invalid_child_it != invalid_parent_shot_formal.versions.end(),
            "shot ancestry formal should expose the child version");

    const StableId dangling_parent_id = StableId::generate();
    invalid_child_it->parent_shot_version_id = dangling_parent_id;
    invalid_child_it->version.parent_version_id = dangling_parent_id;

    auto invalid_parent_status = invalid_parent_shot_formal.validate();
    require(!invalid_parent_status.ok(),
            "shot ancestry formal should reject a dangling embedded parent");
    require_error(
        invalid_parent_status.error(),
        StatusCode::FailedPrecondition,
        "shot container formal object shot version parent shot version id does not resolve to another embedded formal shot version",
        "shot formal embedded ancestry validation");

    auto invalid_successor_shot_formal = shot_formal;
    auto invalid_successor_child_it =
        std::find_if(invalid_successor_shot_formal.versions.begin(),
                     invalid_successor_shot_formal.versions.end(),
                     [&](const ShotVersionFormalObject& shot_version_formal) {
                         return shot_version_formal.shot_version_id == child_version_id;
                     });
    require(invalid_successor_child_it != invalid_successor_shot_formal.versions.end(),
            "shot ancestry successor-boundary formal should expose the child version");

    auto invalid_successor_parent_it =
        std::find_if(invalid_successor_shot_formal.versions.begin(),
                     invalid_successor_shot_formal.versions.end(),
                     [&](const ShotVersionFormalObject& shot_version_formal) {
                         return shot_version_formal.shot_version_id ==
                                invalid_successor_child_it->parent_shot_version_id;
                     });
    require(invalid_successor_parent_it != invalid_successor_shot_formal.versions.end(),
            "shot ancestry successor-boundary formal should keep the embedded parent resolvable");

    invalid_successor_child_it->version.revision += 1;
    require_ok(invalid_successor_child_it->validate(),
               "shot ancestry successor-boundary child should remain self-consistent");

    auto invalid_successor_status = invalid_successor_shot_formal.validate();
    require(!invalid_successor_status.ok(),
            "shot ancestry formal should reject a child boundary that is not a valid successor");
    require_error(
        invalid_successor_status.error(),
        StatusCode::FailedPrecondition,
        "shot container formal object shot version boundary is not a valid successor of its embedded parent: successor version revision must increment by one",
        "shot formal embedded ancestry successor-boundary validation");
}

void assert_archived_shot_container_indexes() {
    const StableId project_id = StableId::generate();
    const StableId archived_timeline_id = StableId::generate();
    const StableId current_timeline_id = StableId::generate();
    const StableId archived_history_id = StableId::generate();
    const StableId current_history_id = StableId::generate();
    const StableId archived_delivery_id = StableId::generate();
    const StableId current_delivery_id = StableId::generate();
    const auto archived_route =
        make_route(project_id, archived_timeline_id, archived_history_id, archived_delivery_id);
    const auto current_route = make_route(project_id,
                                          current_timeline_id,
                                          current_history_id,
                                          current_delivery_id);

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo archived_comp_info;
    archived_comp_info.name = "ArchivedOnlyComp";
    archived_comp_info.width = 1920;
    archived_comp_info.height = 1080;
    archived_comp_info.frame_rate = Rational(24, 1);
    archived_comp_info.duration = Rational(48, 1);
    archived_comp_info.lifecycle_route = make_route(project_id,
                                                    StableId::generate(),
                                                    StableId::generate(),
                                                    StableId::generate());
    auto archived_comp = require_ok(database.create_composition(archived_comp_info),
                                    "archived composition creation failed");

    CompositionAssetCreateInfo current_comp_info;
    current_comp_info.name = "CurrentComp";
    current_comp_info.width = 1920;
    current_comp_info.height = 1080;
    current_comp_info.frame_rate = Rational(24, 1);
    current_comp_info.duration = Rational(48, 1);
    current_comp_info.lifecycle_route = make_route(project_id,
                                                   StableId::generate(),
                                                   StableId::generate(),
                                                   StableId::generate());
    auto current_comp = require_ok(database.create_composition(current_comp_info),
                                   "current composition creation failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_ARCHIVE_0010";
    shot_info.description = "archived shot container index smoke";
    shot_info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(shot_info), "archived-index shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    const auto archived_comp_ref =
        archived_comp->to_ref().with_version(archived_comp->version().version_id);
    const auto current_comp_ref =
        current_comp->to_ref().with_version(current_comp->version().version_id);
    shot_version_info.composition = archived_comp_ref;
    shot_version_info.label = "archive-bound";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "archived-index shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting archived-index shot current version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "setting archived-index shot delivery version failed");

    const StableId archived_shot_container_version_id = shot->version().version_id;
    const auto archived_shot_container_version =
        require_ok(shot->container_version_ref(archived_shot_container_version_id),
                   "archived shot container version ref failed");
    const auto shot_version_ref =
        require_ok(shot->version_ref(shot_version_id), "shot version ref failed");
    const auto shot_version_identity = shot_version_ref.with_version({});

    require_ok(shot->fork_version("archive-only-comp"), "forking archived-index shot failed");
    shot->set_lifecycle_route(current_route);

    auto* live_entry = shot->find_version(shot_version_id);
    require(live_entry != nullptr, "live shot version entry should exist after fork");
    live_entry->composition = current_comp_ref;

    const StableId current_shot_container_version_id = shot->version().version_id;
    const auto current_shot_container_version =
        require_ok(shot->container_version_ref(current_shot_container_version_id),
                   "current shot container version ref failed");

    require_ok(database.validate(), "archived shot container database validation failed");

    auto archived_relationships =
        require_ok(database.shot_version_relationships(shot->object_id(),
                                                       archived_shot_container_version_id),
                   "archived shot version relationships failed");
    require(archived_relationships.size() == 1,
            "archived shot version relationships should stay scoped to the archived container snapshot");
    require(archived_relationships.front().shot_container_version_id ==
                archived_shot_container_version_id,
            "archived shot version relationships should report the archived container version id");
    require(archived_relationships.front().shot_version_id == shot_version_id,
            "archived shot version relationships should keep the archived shot version id");
    require(archived_relationships.front().composition.matches_exact(archived_comp_ref),
            "archived shot version relationships should expose the archived exact composition version");
    require_same_route(archived_relationships.front().lifecycle_route,
                       archived_route,
                       "archived shot version relationship route");

    auto current_relationships =
        require_ok(database.shot_version_relationships(shot->object_id(),
                                                       current_shot_container_version_id),
                   "current shot version relationships failed");
    require(current_relationships.size() == 1,
            "current shot version relationships should stay scoped to the current container snapshot");
    require(current_relationships.front().shot_container_version_id ==
                current_shot_container_version_id,
            "current shot version relationships should report the current container version id");
    require(current_relationships.front().shot_version_id == shot_version_id,
            "current shot version relationships should keep the current shot version id");
    require(current_relationships.front().composition.matches_exact(current_comp_ref),
            "current shot version relationships should expose the current exact composition version");
    require_same_route(current_relationships.front().lifecycle_route,
                       current_route,
                       "current shot version relationship route");

    auto default_relationships =
        require_ok(database.shot_version_relationships(shot->object_id()),
                   "default shot version relationships failed");
    require(default_relationships.size() == 1,
            "default shot version relationships should resolve through the current container snapshot");
    require(default_relationships.front().shot_container_version_id ==
                current_shot_container_version_id,
            "default shot version relationships should report the current container version id");
    require(default_relationships.front().composition.matches_exact(current_comp_ref),
            "default shot version relationships should expose the current exact composition version");

    auto archived_shots = database.shots_referencing_composition(archived_comp->object_id());
    require(archived_shots.size() == 1 &&
                archived_shots.front()->object_id() == shot->object_id(),
            "archived-only composition should still resolve to the shot");

    auto archived_manifest =
        require_ok(database.build_composition_governance_manifest(archived_comp->object_id()),
                   "archived-only governance manifest build failed");
    require(archived_manifest.shot_ids.size() == 1 &&
                archived_manifest.shot_ids.front() == shot->object_id(),
            "archived-only governance manifest should keep the shot id");

    auto archived_history_objects =
        require_ok(database.objects_for_history_anchor(archived_history_id),
                   "archived history anchor lookup failed");
    require(contains_object(archived_history_objects, archived_shot_container_version),
            "archived history anchor should expose the archived shot container version");
    require(contains_object(archived_history_objects, shot_version_ref),
            "archived history anchor should expose the archived shot version binding");
    require(count_exact_objects(archived_history_objects, shot->to_ref()) == 0,
            "archived history anchor should not expose the versionless shot identity once current route changes");
    require(count_exact_objects(archived_history_objects, shot_version_identity) == 0,
            "archived history anchor should not expose the exact versionless shot-version identity once current route changes");

    auto current_history_objects =
        require_ok(database.objects_for_history_anchor(current_history_id),
                   "current history anchor lookup failed");
    require(count_exact_objects(current_history_objects, shot->to_ref()) == 1,
            "current history anchor should expose the exact versionless current shot identity");
    require(contains_object(current_history_objects, current_shot_container_version),
            "current history anchor should expose the current shot container version");
    require(count_exact_objects(current_history_objects, shot_version_identity) == 1,
            "current history anchor should expose the exact versionless current shot-version identity");

    auto project_objects =
        require_ok(database.objects_for_project_anchor(project_id),
                   "shared project anchor lookup failed");
    require(contains_object(project_objects, archived_shot_container_version),
            "shared project anchor should expose the archived shot container version");
    require(contains_object(project_objects, current_shot_container_version),
            "shared project anchor should expose the current shot container version");
    require(count_exact_objects(project_objects, shot_version_ref) == 1,
            "shared project anchor should not duplicate the shot version binding");
    require(count_exact_objects(project_objects, shot_version_identity) == 1,
            "shared project anchor should not duplicate the versionless shot-version identity");

    auto shot_version_identity_route =
        require_ok(database.lifecycle_route_for_object(shot_version_identity),
                   "versionless shot-version reverse lookup failed");
    require_same_route(shot_version_identity_route,
                       current_route,
                       "versionless shot-version reverse lookup");
    auto exact_shot_version_route =
        require_ok(database.lifecycle_route_for_object(shot_version_ref),
                   "exact shot-version reverse lookup failed");
    require_same_route(exact_shot_version_route,
                       archived_route,
                       "exact shot-version reverse lookup");
    auto shot_identity_route =
        require_ok(database.lifecycle_route_for_object(shot->to_ref()),
                   "versionless shot reverse lookup failed");
    require_same_route(shot_identity_route,
                       current_route,
                       "versionless shot reverse lookup");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "archived shot container object model validation failed");

    auto anchored_shot_version_subject =
        require_ok(model.governance_subject_for_object(shot_version_ref),
                   "anchored exact shot version subject lookup failed");
    require(anchored_shot_version_subject.formal_object.matches(shot_version_identity),
            "anchored exact shot version subject should keep the versionless shot-version identity");
    require(anchored_shot_version_subject.exact_object.matches_exact(shot_version_ref),
            "anchored exact shot version subject should keep the exact shot-version ref");
    require_same_route(anchored_shot_version_subject.lifecycle_route,
                       archived_route,
                       "anchored exact shot version subject route");

    auto archived_formal =
        require_ok(model.shot(shot->object_id(), archived_shot_container_version_id),
                   "archived shot container projection failed");
    require_selected_snapshot_version(archived_formal,
                                      archived_comp_ref,
                                      "archived shot container projection");
    require(archived_formal.archived_container_versions.empty(),
            "archived shot container projection should exclude the selected archived container version from archived boundaries");

    auto current_formal =
        require_ok(model.shot(shot->object_id(), current_shot_container_version_id),
                   "current shot container projection failed");
    require_selected_snapshot_version(current_formal,
                                      current_comp_ref,
                                      "current shot container projection");
    require(current_formal.archived_container_versions.size() == 1 &&
                current_formal.archived_container_versions.front().version_id ==
                    archived_shot_container_version_id,
            "current shot container projection should retain the archived container boundary");

    auto invalid_archived_boundary_formal = archived_formal;
    invalid_archived_boundary_formal.archived_container_versions.push_back(archived_formal.version);
    auto invalid_archived_boundary_status = invalid_archived_boundary_formal.validate();
    require(!invalid_archived_boundary_status.ok(),
            "shot formal should reject archived boundary collections that include the selected container version");
    require_error(
        invalid_archived_boundary_status.error(),
        StatusCode::FailedPrecondition,
        "archived shot container versions cannot include the selected shot container version",
        "shot container archived boundary validation");

    auto archived_shot_version_formal =
        require_ok(model.shot_version(shot->object_id(),
                                      shot_version_id,
                                      archived_shot_container_version_id),
                   "archived shot version projection failed");
    require(archived_shot_version_formal.shot_container_version_id ==
                archived_shot_container_version_id,
            "archived shot version projection should keep the archived container version id");
    require(archived_shot_version_formal.shot_container_version.matches_exact(
                archived_shot_container_version),
            "archived shot version projection should expose the archived exact container version");
    require(archived_shot_version_formal.composition.same_identity(archived_comp_ref),
            "archived shot version projection should keep the archived composition identity");
    require(!archived_shot_version_formal.composition.has_version(),
            "archived shot version projection should keep the composition identity versionless");
    require(archived_shot_version_formal.composition_version.matches_exact(archived_comp_ref),
            "archived shot version projection should expose the archived exact composition version");
    require_same_route(archived_shot_version_formal.lifecycle_route,
                       archived_route,
                       "archived shot version projection route");

    auto current_shot_version_formal =
        require_ok(model.shot_version(shot->object_id(),
                                      shot_version_id,
                                      current_shot_container_version_id),
                   "current shot version projection failed");
    require(current_shot_version_formal.shot_container_version_id ==
                current_shot_container_version_id,
            "current shot version projection should keep the current container version id");
    require(current_shot_version_formal.shot_container_version.matches_exact(
                current_shot_container_version),
            "current shot version projection should expose the current exact container version");
    require(current_shot_version_formal.composition.same_identity(current_comp_ref),
            "current shot version projection should keep the current composition identity");
    require(!current_shot_version_formal.composition.has_version(),
            "current shot version projection should keep the composition identity versionless");
    require(current_shot_version_formal.composition_version.matches_exact(current_comp_ref),
            "current shot version projection should expose the current exact composition version");
    require_same_route(current_shot_version_formal.lifecycle_route,
                       current_route,
                       "current shot version projection route");

    auto default_shot_version_formal =
        require_ok(model.shot_version(shot->object_id(), shot_version_id),
                   "default shot version projection failed");
    require(default_shot_version_formal.shot_container_version_id ==
                current_shot_container_version_id,
            "default shot version projection should resolve through the current container version");
    require(default_shot_version_formal.shot_container_version.matches_exact(
                current_shot_container_version),
            "default shot version projection should expose the current exact container version");
    require(default_shot_version_formal.composition.same_identity(current_comp_ref),
            "default shot version projection should keep the current composition identity");
    require(!default_shot_version_formal.composition.has_version(),
            "default shot version projection should keep the composition identity versionless");
    require(default_shot_version_formal.composition_version.matches_exact(current_comp_ref),
            "default shot version projection should expose the current exact composition version");
    require_same_route(default_shot_version_formal.lifecycle_route,
                       current_route,
                       "default shot version projection route");
}

void assert_shot_container_version_history_formalization() {
    const StableId project_id = StableId::generate();
    const StableId archived_timeline_id = StableId::generate();
    const StableId current_timeline_id = StableId::generate();
    const StableId archived_history_id = StableId::generate();
    const StableId current_history_id = StableId::generate();
    const StableId archived_delivery_id = StableId::generate();
    const StableId current_delivery_id = StableId::generate();
    const auto archived_route =
        make_route(project_id, archived_timeline_id, archived_history_id, archived_delivery_id);
    const auto current_route =
        make_route(project_id, current_timeline_id, current_history_id, current_delivery_id);

    auto approval_hub = std::make_shared<effects::ApprovalGovernanceHub>();
    CompositingProjectDatabase database(approval_hub);
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo archived_comp_info;
    archived_comp_info.name = "ShotHistoryArchived";
    archived_comp_info.width = 1920;
    archived_comp_info.height = 1080;
    archived_comp_info.frame_rate = Rational(24, 1);
    archived_comp_info.duration = Rational(48, 1);
    archived_comp_info.lifecycle_route = archived_route;
    auto archived_comp = require_ok(database.create_composition(archived_comp_info),
                                    "shot history archived composition creation failed");

    CompositionAssetCreateInfo current_comp_info;
    current_comp_info.name = "ShotHistoryCurrent";
    current_comp_info.width = 1920;
    current_comp_info.height = 1080;
    current_comp_info.frame_rate = Rational(24, 1);
    current_comp_info.duration = Rational(48, 1);
    current_comp_info.lifecycle_route = current_route;
    auto current_comp = require_ok(database.create_composition(current_comp_info),
                                   "shot history current composition creation failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_HISTORY_0010";
    shot_info.description = "shot container version history formalization smoke";
    shot_info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "shot history shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    const auto archived_comp_ref =
        archived_comp->to_ref().with_version(archived_comp->version().version_id);
    const auto current_comp_ref =
        current_comp->to_ref().with_version(current_comp->version().version_id);
    shot_version_info.composition = archived_comp_ref;
    shot_version_info.label = "history-root";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "shot history shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "shot history set current version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "shot history set delivery version failed");

    const StableId archived_shot_container_version_id = shot->version().version_id;
    const auto archived_shot_container_version =
        require_ok(shot->container_version_ref(archived_shot_container_version_id),
                   "shot history archived shot container version ref failed");

    require_ok(shot->fork_version("history-pass"),
               "shot history fork shot container version failed");
    shot->set_lifecycle_route(current_route);
    auto* live_entry = shot->find_version(shot_version_id);
    require(live_entry != nullptr, "shot history live entry should exist after fork");
    live_entry->composition = current_comp_ref;

    const StableId current_shot_container_version_id = shot->version().version_id;
    const auto current_shot_container_version =
        require_ok(shot->container_version_ref(current_shot_container_version_id),
                   "shot history current shot container version ref failed");

    const auto current_container_ticket =
        require_ok(approval_hub->create_ticket(current_shot_container_version,
                                               "shot-container-history-review"),
                   "shot history container ticket creation failed");
    require_ok(database.attach_shot_container_version_ticket(shot->object_id(),
                                                             current_shot_container_version_id,
                                                             current_container_ticket->ticket_id),
               "shot history attach container ticket failed");
    require_ok(approval_hub->set_ticket_state(current_container_ticket->ticket_id,
                                              effects::ApprovalState::Approved),
               "shot history container ticket state update failed");

    CompositingObjectModel model(database);
    require_ok(model.validate(),
               "shot history compositing object model validation failed");

    const auto version_history =
        require_ok(model.shot_container_versions(shot->object_id()),
                   "shot history version history list projection failed");
    require(version_history.size() == 2,
            "shot history version history list should expose both archived and current container versions");

    const auto& archived_version_formal =
        require_selected_shot_container_version(version_history,
                                                archived_shot_container_version_id,
                                                "shot history archived version list");
    require(archived_version_formal.archived,
            "shot history archived container version should expose the archived flag");
    require(!archived_version_formal.current,
            "shot history archived container version should not expose the current flag");
    require(archived_version_formal.shot_container_version.matches_exact(
                archived_shot_container_version),
            "shot history archived container version should expose the archived exact ref");
    require_same_route(archived_version_formal.lifecycle_route,
                       archived_route,
                       "shot history archived container version route");
    require(archived_version_formal.shot_versions.size() == 1,
            "shot history archived container version should embed one shot version");
    require(archived_version_formal.shot_versions.front().composition_version.matches_exact(
                archived_comp_ref),
            "shot history archived container version should keep the archived exact composition version");
    require(archived_version_formal.approval.resolved_state == effects::ApprovalState::Draft,
            "shot history archived container version should stay draft without attached approvals");

    const auto& current_version_formal =
        require_selected_shot_container_version(version_history,
                                                current_shot_container_version_id,
                                                "shot history current version list");
    require(current_version_formal.current,
            "shot history current container version should expose the current flag");
    require(!current_version_formal.archived,
            "shot history current container version should not expose the archived flag");
    require(current_version_formal.shot_container_version.matches_exact(
                current_shot_container_version),
            "shot history current container version should expose the current exact ref");
    require_same_route(current_version_formal.lifecycle_route,
                       current_route,
                       "shot history current container version route");
    require(current_version_formal.shot_versions.size() == 1,
            "shot history current container version should embed one shot version");
    require(current_version_formal.shot_versions.front().composition_version.matches_exact(
                current_comp_ref),
            "shot history current container version should keep the current exact composition version");
    require(current_version_formal.approval.has_attached_ticket(current_container_ticket->ticket_id),
            "shot history current container version should expose the attached exact approval ticket");
    require(current_version_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "shot history current container version should resolve the attached approval state");

    const auto default_version_formal =
        require_ok(model.shot_container_version(shot->object_id()),
                   "shot history default shot container version projection failed");
    require(default_version_formal.shot_container_version_id == current_shot_container_version_id,
            "shot history default shot container version projection should resolve through the current container version");
    require(default_version_formal.current,
            "shot history default shot container version projection should expose the current flag");

    const auto archived_formal =
        require_ok(model.shot(shot->object_id(), archived_shot_container_version_id),
                   "shot history archived shot container projection failed");
    require(archived_formal.container_versions.size() == 2,
            "shot history archived shot container projection should embed the full container version history");
    require(require_selected_shot_container_version(archived_formal,
                                                   archived_shot_container_version_id,
                                                   "shot history archived embedded selected version")
                .archived,
            "shot history archived shot container projection should keep the archived embedded selected version");
    require(require_selected_shot_container_version(archived_formal,
                                                   current_shot_container_version_id,
                                                   "shot history archived embedded current version")
                .current,
            "shot history archived shot container projection should keep the current embedded container version");
    require(archived_formal.versions.size() == 1 &&
                archived_formal.versions.front().composition_version.matches_exact(
                    archived_comp_ref),
            "shot history archived shot container projection should keep the archived selected shot version projection");

    const auto current_formal =
        require_ok(model.shot(shot->object_id(), current_shot_container_version_id),
                   "shot history current shot container projection failed");
    require(current_formal.container_versions.size() == 2,
            "shot history current shot container projection should embed the full container version history");
    require(require_selected_shot_container_version(current_formal,
                                                   archived_shot_container_version_id,
                                                   "shot history current embedded archived version")
                .archived,
            "shot history current shot container projection should keep the archived embedded container version");
    require(require_selected_shot_container_version(current_formal,
                                                   current_shot_container_version_id,
                                                   "shot history current embedded selected version")
                .current,
            "shot history current shot container projection should keep the current embedded selected version");
    require(current_formal.versions.size() == 1 &&
                current_formal.versions.front().composition_version.matches_exact(
                    current_comp_ref),
            "shot history current shot container projection should keep the current selected shot version projection");

    auto invalid_selected_history = current_formal;
    invalid_selected_history.container_versions.erase(
        std::remove_if(invalid_selected_history.container_versions.begin(),
                       invalid_selected_history.container_versions.end(),
                       [&](const ShotContainerVersionFormalObject& container_version_formal) {
                           return container_version_formal.shot_container_version_id ==
                                  current_formal.shot_container_version_id;
                       }),
        invalid_selected_history.container_versions.end());
    auto invalid_selected_history_status = invalid_selected_history.validate();
    require(!invalid_selected_history_status.ok(),
            "shot history formal object should reject container histories that drop the selected embedded container version");
    require_error(invalid_selected_history_status.error(),
                  StatusCode::FailedPrecondition,
                  "selected shot container version must resolve to an embedded version",
                  "shot history embedded selected container version validation");
}

void assert_archived_composition_indexes_and_projection() {
    const StableId project_id = StableId::generate();
    const StableId archived_timeline_id = StableId::generate();
    const StableId current_timeline_id = StableId::generate();
    const StableId archived_history_id = StableId::generate();
    const StableId current_history_id = StableId::generate();
    const StableId archived_delivery_id = StableId::generate();
    const StableId current_delivery_id = StableId::generate();
    const auto archived_route =
        make_route(project_id, archived_timeline_id, archived_history_id, archived_delivery_id);
    const auto current_route =
        make_route(project_id, current_timeline_id, current_history_id, current_delivery_id);
    const auto archived_parent_graph =
        node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                StableId::generate(),
                                StableId::generate(),
                                "hola.node.GraphDocument",
                                "hola.node.graph_document");
    const auto current_parent_graph =
        node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                archived_parent_graph.object_id,
                                StableId::generate(),
                                "hola.node.GraphDocument",
                                "hola.node.graph_document");

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    SequenceRoundtripBinding archived_roundtrip;
    archived_roundtrip.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    const auto archived_roundtrip_sequence_identity = archived_roundtrip.sequence;
    const StableId archived_roundtrip_imported_version_id = StableId::generate();
    const StableId archived_roundtrip_exported_version_id = StableId::generate();
    archived_roundtrip.mode = SequenceRoundtripMode::Bidirectional;
    archived_roundtrip.time_map = make_time_map();
    archived_roundtrip.imported_version_id = archived_roundtrip_imported_version_id;
    archived_roundtrip.exported_version_id = archived_roundtrip_exported_version_id;

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "HistoryParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(96, 1);
    parent_info.graph_document = archived_parent_graph;
    parent_info.lifecycle_route = archived_route;
    parent_info.sequence_roundtrip = archived_roundtrip;
    auto parent = require_ok(database.create_composition(parent_info),
                             "archived-history parent composition creation failed");

    CompositionAssetCreateInfo child_info;
    child_info.name = "HistoryChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(48, 1);
    child_info.lifecycle_route = make_route(project_id,
                                            StableId::generate(),
                                            StableId::generate(),
                                            StableId::generate());
    auto child = require_ok(database.create_composition(child_info),
                            "archived-history child composition creation failed");

    CompositionAssetCreateInfo grandparent_info;
    grandparent_info.name = "HistoryGrandparent";
    grandparent_info.width = 2048;
    grandparent_info.height = 1152;
    grandparent_info.frame_rate = Rational(24, 1);
    grandparent_info.duration = Rational(144, 1);
    grandparent_info.lifecycle_route = make_route(project_id,
                                                  StableId::generate(),
                                                  StableId::generate(),
                                                  StableId::generate());
    auto grandparent = require_ok(database.create_composition(grandparent_info),
                                  "archived-history grandparent composition creation failed");

    NestedCompositionLink archived_link;
    archived_link.composition = child->to_ref().with_version(child->version().version_id);
    archived_link.time_map = make_time_map();
    const StableId archived_link_id = archived_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), archived_link),
               "archived-history nested composition binding failed");

    const StableId archived_parent_version_id = parent->version().version_id;
    const StableId archived_roundtrip_binding_id = archived_roundtrip.binding_id;

    NestedCompositionLink archived_parent_link;
    archived_parent_link.composition =
        parent->to_ref().with_version(archived_parent_version_id);
    archived_parent_link.time_map = make_time_map();
    require_ok(database.bind_nested_composition(grandparent->object_id(), archived_parent_link),
               "archived-history parent nesting into grandparent failed");

    require_ok(parent->fork_version("history-current"),
               "forking archived-history parent version failed");
    parent->set_lifecycle_route(current_route);
    require_ok(database.bind_graph_document(parent->object_id(), current_parent_graph),
               "rebinding archived-history graph document failed");

    SequenceRoundtripBinding current_roundtrip;
    current_roundtrip.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    const auto current_roundtrip_sequence_identity = current_roundtrip.sequence;
    const StableId current_roundtrip_imported_version_id = StableId::generate();
    current_roundtrip.mode = SequenceRoundtripMode::PullFromSequence;
    current_roundtrip.time_map = make_time_map();
    current_roundtrip.imported_version_id = current_roundtrip_imported_version_id;
    require_ok(database.bind_sequence_roundtrip(parent->object_id(), current_roundtrip),
               "rebinding archived-history roundtrip failed");
    require_ok(parent->remove_nested_composition_instance(archived_link_id),
               "removing archived-history nested child from current version failed");

    const StableId current_parent_version_id = parent->version().version_id;
    const StableId current_roundtrip_binding_id = current_roundtrip.binding_id;

    const auto archived_parent_version =
        require_ok(parent->version_ref(archived_parent_version_id),
                   "archived parent composition version ref failed");
    const auto current_parent_version =
        require_ok(parent->version_ref(current_parent_version_id),
                   "current parent composition version ref failed");
    const auto archived_roundtrip_version =
        make_roundtrip_ref(archived_roundtrip_binding_id, archived_parent_version_id);
    const auto archived_nested_version =
        make_nested_ref(archived_link_id, archived_parent_version_id);
    const auto archived_roundtrip_ref = make_roundtrip_ref(archived_roundtrip_binding_id);
    const auto archived_nested_ref = make_nested_ref(archived_link_id);
    const auto current_roundtrip_version =
        make_roundtrip_ref(current_roundtrip_binding_id, current_parent_version_id);
    const auto current_roundtrip_ref = make_roundtrip_ref(current_roundtrip_binding_id);

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_HISTORY_0010";
    shot_info.description = "archived-history manifest split";
    shot_info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "archived-history shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = archived_parent_version;
    shot_version_info.label = "archived-parent";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "archived-history shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting archived-history shot current version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "setting archived-history shot delivery version failed");
    const StableId archived_shot_container_version_id = shot->version().version_id;
    require_ok(shot->fork_version("history-current-shot"),
               "forking archived-history shot container failed");
    shot->set_lifecycle_route(current_route);
    const StableId current_shot_container_version_id = shot->version().version_id;

    auto* live_shot_entry = shot->find_version(shot_version_id);
    require(live_shot_entry != nullptr,
            "archived-history live shot version entry should exist after fork");
    live_shot_entry->composition =
        child->to_ref().with_version(child->version().version_id);

    require_ok(database.validate(), "archived-history composition database validation failed");

    auto require_archived_bindings = [&](const std::vector<node::ObjectRef>& objects,
                                         const std::string& scope) {
        require(contains_object(objects, archived_parent_version),
                scope + " should expose the archived composition version");
        require(contains_object(objects, archived_roundtrip_version),
                scope + " should expose the archived roundtrip ref");
        require(contains_object(objects, archived_nested_version),
                scope + " should expose the archived nested-link ref");
    };

    auto project_objects =
        require_ok(database.objects_for_project_anchor(project_id),
                   "archived composition project anchor lookup failed");
    require_archived_bindings(project_objects, "project anchor");

    auto archived_timeline_objects =
        require_ok(database.objects_for_timeline_anchor(archived_timeline_id),
                   "archived composition timeline anchor lookup failed");
    require_archived_bindings(archived_timeline_objects, "timeline anchor");

    auto archived_history_objects =
        require_ok(database.objects_for_history_anchor(archived_history_id),
                   "archived composition history anchor lookup failed");
    require_archived_bindings(archived_history_objects, "history anchor");
    require(count_exact_objects(archived_history_objects, parent->to_ref()) == 0,
            "archived history anchor should not expose the versionless composition identity once current route changes");
    require(count_exact_objects(archived_history_objects, archived_roundtrip_ref) == 0,
            "archived history anchor should not expose the archived-only roundtrip identity once removed from current");
    require(count_exact_objects(archived_history_objects, archived_nested_ref) == 0,
            "archived history anchor should not expose the archived-only nested-link identity once removed from current");

    auto archived_delivery_objects =
        require_ok(database.objects_for_delivery_anchor(archived_delivery_id),
                   "archived composition delivery anchor lookup failed");
    require_archived_bindings(archived_delivery_objects, "delivery anchor");

    auto current_history_objects =
        require_ok(database.objects_for_history_anchor(current_history_id),
                   "current composition history anchor lookup failed");
    require(count_exact_objects(current_history_objects, parent->to_ref()) == 1,
            "current history anchor should expose the exact versionless current composition identity");
    require(contains_object(current_history_objects, current_parent_version),
            "current history anchor should expose the current composition version");
    require(count_exact_objects(current_history_objects, current_roundtrip_ref) == 1,
            "current history anchor should expose the exact versionless current roundtrip identity");
    require(contains_object(current_history_objects, current_roundtrip_version),
            "current history anchor should expose the current roundtrip ref");
    require(!contains_object(current_history_objects, archived_roundtrip_version),
            "current history anchor should not expose the archived roundtrip ref");
    require(!contains_object(current_history_objects, archived_nested_version),
            "current history anchor should not expose the archived nested-link ref");
    require(count_exact_objects(current_history_objects, archived_roundtrip_ref) == 0,
            "current history anchor should not expose the archived-only roundtrip identity");
    require(count_exact_objects(current_history_objects, archived_nested_ref) == 0,
            "current history anchor should not expose the archived-only nested-link identity");

    require(count_exact_objects(project_objects, archived_roundtrip_ref) == 0,
            "shared project anchor should not expose the archived-only roundtrip identity");
    require(count_exact_objects(project_objects, archived_nested_ref) == 0,
            "shared project anchor should not expose the archived-only nested-link identity");
    require(count_exact_objects(project_objects, current_roundtrip_ref) == 1,
            "shared project anchor should keep the current roundtrip identity exactly once");

    auto current_parent_children = database.child_compositions_of(parent->object_id());
    require(current_parent_children.empty(),
            "current child composition lookup should not keep archived-only nested children");

    auto current_parent_parents = database.parent_compositions_of(parent->object_id());
    require(current_parent_parents.empty(),
            "current parent composition lookup should not keep archived-only parent links");

    auto current_child_parents = database.parent_compositions_of(child->object_id());
    require(current_child_parents.empty(),
            "current child parent lookup should not keep archived-only parent compositions");

    auto current_grandparent_children = database.child_compositions_of(grandparent->object_id());
    require(current_grandparent_children.empty(),
            "current grandparent child lookup should not keep archived-only nested descendants");

    auto archived_parent_children =
        database.child_compositions_of(parent->object_id(), archived_parent_version_id);
    require(archived_parent_children.size() == 1 &&
                archived_parent_children.front() == child->object_id(),
            "exact archived child composition lookup should keep the archived nested child");

    auto archived_parent_parents =
        database.parent_compositions_of(parent->object_id(), archived_parent_version_id);
    require(archived_parent_parents.size() == 1 &&
                archived_parent_parents.front() == grandparent->object_id(),
            "exact archived parent composition lookup should keep the archived parent");

    auto archived_parent_shots =
        database.shots_referencing_composition(parent->object_id(), archived_parent_version_id);
    require(archived_parent_shots.size() == 1 &&
                archived_parent_shots.front()->object_id() == shot->object_id(),
            "exact archived shot lookup should keep the archived shot relationship");

    auto current_parent_children_exact =
        database.child_compositions_of(parent->object_id(), current_parent_version_id);
    require(current_parent_children_exact.empty(),
            "exact current child composition lookup should exclude archived nested children");

    auto current_parent_parents_exact =
        database.parent_compositions_of(parent->object_id(), current_parent_version_id);
    require(current_parent_parents_exact.empty(),
            "exact current parent composition lookup should exclude archived parent links");

    auto current_parent_shots_exact =
        database.shots_referencing_composition(parent->object_id(), current_parent_version_id);
    require(current_parent_shots_exact.empty(),
            "exact current shot lookup should exclude archived shot relationships");

    auto archived_roundtrip_version_route =
        require_ok(database.lifecycle_route_for_object(archived_roundtrip_version),
                   "archived roundtrip reverse lookup failed");
    require_same_route(archived_roundtrip_version_route,
                       archived_route,
                       "archived roundtrip reverse lookup");
    auto archived_nested_version_route =
        require_ok(database.lifecycle_route_for_object(archived_nested_version),
                   "archived nested reverse lookup failed");
    require_same_route(archived_nested_version_route,
                       archived_route,
                       "archived nested reverse lookup");

    auto archived_roundtrip_identity_route =
        database.lifecycle_route_for_object(archived_roundtrip_ref);
    require(!archived_roundtrip_identity_route.ok(),
            "archived-only roundtrip identity reverse lookup should fail once removed from current");
    require_error(archived_roundtrip_identity_route.error(),
                  StatusCode::NotFound,
                  "composition roundtrip binding was not found",
                  "archived-only roundtrip identity reverse lookup");

    auto archived_nested_identity_route =
        database.lifecycle_route_for_object(archived_nested_ref);
    require(!archived_nested_identity_route.ok(),
            "archived-only nested identity reverse lookup should fail once removed from current");
    require_error(archived_nested_identity_route.error(),
                  StatusCode::NotFound,
                  "nested composition binding was not found",
                  "archived-only nested identity reverse lookup");

    auto current_roundtrip_identity_route =
        require_ok(database.lifecycle_route_for_object(current_roundtrip_ref),
                   "current roundtrip identity reverse lookup failed");
    require_same_route(current_roundtrip_identity_route,
                       current_route,
                       "current roundtrip identity reverse lookup");
    auto composition_identity_route =
        require_ok(database.lifecycle_route_for_object(parent->to_ref()),
                   "versionless composition reverse lookup failed");
    require_same_route(composition_identity_route,
                       current_route,
                       "versionless composition reverse lookup");
    auto current_roundtrip_version_route =
        require_ok(database.lifecycle_route_for_object(current_roundtrip_version),
                   "current roundtrip exact reverse lookup failed");
    require_same_route(current_roundtrip_version_route,
                       current_route,
                       "current roundtrip exact reverse lookup");

    auto archived_manifest =
        require_ok(database.build_composition_governance_manifest(parent->object_id(),
                                                                  archived_parent_version_id),
                   "archived-history archived governance manifest build failed");
    require(archived_manifest.parent_composition_ids.size() == 1 &&
                archived_manifest.parent_composition_ids.front() == grandparent->object_id(),
            "archived manifest should keep the archived parent composition id");
    require(archived_manifest.child_composition_ids.size() == 1 &&
                archived_manifest.child_composition_ids.front() == child->object_id(),
            "archived manifest should keep the archived child composition id");
    require(archived_manifest.shot_ids.size() == 1 &&
                archived_manifest.shot_ids.front() == shot->object_id(),
            "archived manifest should keep the archived shot reference");

    auto current_manifest =
        require_ok(database.build_composition_governance_manifest(parent->object_id(),
                                                                  current_parent_version_id),
                   "archived-history current governance manifest build failed");
    require(current_manifest.parent_composition_ids.empty(),
            "current manifest should not keep archived parent composition ids");
    require(current_manifest.child_composition_ids.empty(),
            "current manifest should not keep archived child composition ids");
    require(current_manifest.shot_ids.empty(),
            "current manifest should not keep archived shot references");

    auto archived_roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(
                       archived_roundtrip_binding_id,
                       archived_parent_version_id),
                   "archived-history archived roundtrip governance manifest build failed");
    require(archived_roundtrip_manifest.binding_id == archived_roundtrip_binding_id,
            "archived roundtrip governance manifest should keep the archived binding id");
    require(archived_roundtrip_manifest.roundtrip.matches(archived_roundtrip_ref),
            "archived roundtrip governance manifest should expose the versionless archived binding ref");
    require(archived_roundtrip_manifest.roundtrip_version.matches_exact(archived_roundtrip_version),
            "archived roundtrip governance manifest should expose the archived exact roundtrip ref");
    require(archived_roundtrip_manifest.composition_version.matches_exact(archived_parent_version),
            "archived roundtrip governance manifest should expose the archived host composition version");
    require(archived_roundtrip_manifest.sequence.same_identity(archived_roundtrip_sequence_identity),
            "archived roundtrip governance manifest should keep the archived sequence identity");
    require(archived_roundtrip_manifest.sequence_version.matches_exact(
                archived_roundtrip_sequence_identity.with_version(
                    archived_roundtrip_exported_version_id)),
            "archived roundtrip governance manifest should prefer the archived exported sequence version");
    require_same_route(archived_roundtrip_manifest.lifecycle_route,
                       archived_route,
                       "archived roundtrip governance manifest route");
    require(archived_roundtrip_manifest.approval_ticket_ids.empty() &&
                archived_roundtrip_manifest.approval_state == effects::ApprovalState::Draft,
            "archived roundtrip governance manifest should stay draft without attached tickets");

    auto archived_roundtrip_default_manifest =
        database.build_sequence_roundtrip_governance_manifest(archived_roundtrip_binding_id);
    require(!archived_roundtrip_default_manifest.ok(),
            "default roundtrip governance manifest lookup should not fall back to archived-only bindings");
    require_error(archived_roundtrip_default_manifest.error(),
                  StatusCode::NotFound,
                  "sequence roundtrip binding was not found",
                  "default archived-only roundtrip governance manifest lookup");

    auto current_roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(current_roundtrip_binding_id),
                   "current roundtrip governance manifest build failed");
    require(current_roundtrip_manifest.binding_id == current_roundtrip_binding_id,
            "current roundtrip governance manifest should keep the current binding id");
    require(current_roundtrip_manifest.roundtrip.matches(current_roundtrip_ref),
            "current roundtrip governance manifest should expose the versionless current binding ref");
    require(current_roundtrip_manifest.roundtrip_version.matches_exact(current_roundtrip_version),
            "current roundtrip governance manifest should expose the current exact roundtrip ref");
    require(current_roundtrip_manifest.composition_version.matches_exact(current_parent_version),
            "current roundtrip governance manifest should expose the current host composition version");
    require(current_roundtrip_manifest.sequence.same_identity(current_roundtrip_sequence_identity),
            "current roundtrip governance manifest should keep the current sequence identity");
    require(current_roundtrip_manifest.sequence_version.matches_exact(
                current_roundtrip_sequence_identity.with_version(
                    current_roundtrip_imported_version_id)),
            "current roundtrip governance manifest should prefer the imported sequence version");
    require_same_route(current_roundtrip_manifest.lifecycle_route,
                       current_route,
                       "current roundtrip governance manifest route");
    require(current_roundtrip_manifest.approval_ticket_ids.empty() &&
                current_roundtrip_manifest.approval_state == effects::ApprovalState::Draft,
            "current roundtrip governance manifest should stay draft without attached tickets");

    auto archived_nested_manifest =
        require_ok(database.build_nested_composition_governance_manifest(archived_link_id,
                                                                         archived_parent_version_id),
                   "archived-history archived nested governance manifest build failed");
    require(archived_nested_manifest.link_id == archived_link_id,
            "archived nested governance manifest should keep the archived link id");
    require(archived_nested_manifest.nested_composition.matches(archived_nested_ref),
            "archived nested governance manifest should expose the versionless archived link ref");
    require(archived_nested_manifest.nested_composition_version.matches_exact(archived_nested_version),
            "archived nested governance manifest should expose the archived exact nested ref");
    require(archived_nested_manifest.parent_composition_version.matches_exact(archived_parent_version),
            "archived nested governance manifest should expose the archived host composition version");
    require(archived_nested_manifest.child_composition_version.matches_exact(
                child->to_ref().with_version(child->version().version_id)),
            "archived nested governance manifest should expose the archived child composition version");
    require_same_route(archived_nested_manifest.lifecycle_route,
                       archived_route,
                       "archived nested governance manifest route");
    require(archived_nested_manifest.approval_ticket_ids.empty() &&
                archived_nested_manifest.approval_state == effects::ApprovalState::Draft,
            "archived nested governance manifest should stay draft without attached tickets");

    auto archived_nested_default_manifest =
        database.build_nested_composition_governance_manifest(archived_link_id);
    require(!archived_nested_default_manifest.ok(),
            "default nested governance manifest lookup should not fall back to archived-only links");
    require_error(archived_nested_default_manifest.error(),
                  StatusCode::NotFound,
                  "nested composition link was not found",
                  "default archived-only nested governance manifest lookup");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "archived-history compositing object model validation failed");

    auto archived_formal =
        require_ok(model.composition(parent->object_id(), archived_parent_version_id),
                   "archived-history archived composition projection failed");
    require(archived_formal.composition_version.matches_exact(archived_parent_version),
            "archived projection should expose the archived composition version ref");
    require(archived_formal.sequence_roundtrip.has_value(),
            "archived projection should keep the archived roundtrip");
    require(archived_formal.sequence_roundtrip->binding_id == archived_roundtrip_binding_id,
            "archived projection should keep the archived roundtrip binding id");
    require(archived_formal.sequence_roundtrip->version.lineage_id ==
                archived_roundtrip_binding_id &&
                archived_formal.sequence_roundtrip->version.version_id ==
                    archived_parent_version_id,
            "archived projection should formalize the archived roundtrip boundary against the binding identity");
    require(archived_formal.sequence_roundtrip->version.is_initial_revision(),
            "archived projection archived roundtrip should start a fresh binding-local revision chain");
    require(archived_formal.sequence_roundtrip->roundtrip_version.matches_exact(
                archived_roundtrip_version),
            "archived projection should expose the archived roundtrip version ref");
    require(archived_formal.sequence_roundtrip->sequence.same_identity(
                archived_roundtrip_sequence_identity),
            "archived projection should expose the archived roundtrip sequence identity");
    require(!archived_formal.sequence_roundtrip->sequence.has_version(),
            "archived projection sequence identity should stay versionless");
    require(archived_formal.sequence_roundtrip->sequence_version.matches_exact(
                archived_roundtrip_sequence_identity.with_version(
                    archived_roundtrip_exported_version_id)),
            "archived projection should expose the archived preferred exact sequence version");
    require(archived_formal.nested_compositions.size() == 1,
            "archived projection should keep the archived nested child");
    require(archived_formal.nested_compositions.front().version.lineage_id ==
                archived_link_id &&
                archived_formal.nested_compositions.front().version.version_id ==
                    archived_parent_version_id,
            "archived projection should formalize the archived nested-link boundary against the link identity");
    require(archived_formal.nested_compositions.front().version.is_initial_revision(),
            "archived projection archived nested link should start a fresh link-local revision chain");
    require(archived_formal.nested_compositions.front().nested_composition_version.matches_exact(
                archived_nested_version),
            "archived projection should expose the archived nested-link ref");
    require(archived_formal.parent_nested_compositions.size() == 1,
            "archived projection should keep the archived parent nesting");
    require(archived_formal.parent_nested_compositions.front().parent_composition.object_id ==
                grandparent->object_id(),
            "archived projection should keep the archived parent composition");
    require(archived_formal.parent_composition_ids.size() == 1 &&
                archived_formal.parent_composition_ids.front() == grandparent->object_id(),
            "archived projection should keep the archived parent composition id");
    require(archived_formal.child_composition_ids.size() == 1 &&
                archived_formal.child_composition_ids.front() == child->object_id(),
            "archived projection should keep the archived child composition id");
    require(archived_formal.shot_versions.size() == 1,
            "archived projection should keep the archived shot version relationship");
    require(archived_formal.shot_versions.front().shot_id == shot->object_id() &&
                archived_formal.shot_versions.front().shot_container_version_id ==
                    archived_shot_container_version_id,
            "archived projection should keep the archived shot container relationship");
    require(archived_formal.shot_ids.size() == 1 &&
                archived_formal.shot_ids.front() == shot->object_id(),
            "archived projection should keep the archived shot id");

    auto current_formal = require_ok(model.composition(parent->object_id()),
                                     "archived-history current composition projection failed");
    require(current_formal.composition_version.matches_exact(current_parent_version),
            "current projection should expose the current composition version ref");
    require(current_formal.sequence_roundtrip.has_value(),
            "current projection should keep the replacement roundtrip");
    require(current_formal.sequence_roundtrip->binding_id == current_roundtrip_binding_id,
            "current projection should expose the replacement roundtrip binding id");
    require(current_formal.sequence_roundtrip->binding_id != archived_roundtrip_binding_id,
            "current projection should not be polluted by the archived roundtrip binding id");
    require(current_formal.sequence_roundtrip->version.lineage_id ==
                current_roundtrip_binding_id &&
                current_formal.sequence_roundtrip->version.version_id ==
                    current_parent_version_id,
            "current projection should formalize the replacement roundtrip boundary against the binding identity");
    require(current_formal.sequence_roundtrip->version.is_initial_revision(),
            "current projection replacement roundtrip should start a fresh binding-local revision chain");
    require(current_formal.sequence_roundtrip->roundtrip_version.matches_exact(
                current_roundtrip_version),
            "current projection should expose the replacement roundtrip ref");
    require(current_formal.sequence_roundtrip->sequence.same_identity(
                current_roundtrip_sequence_identity),
            "current projection should expose the replacement roundtrip sequence identity");
    require(!current_formal.sequence_roundtrip->sequence.has_version(),
            "current projection sequence identity should stay versionless");
    require(current_formal.sequence_roundtrip->sequence_version.matches_exact(
                current_roundtrip_sequence_identity.with_version(
                    current_roundtrip_imported_version_id)),
            "current projection should expose the imported exact sequence version");
    require(current_formal.nested_compositions.empty(),
            "current projection should not keep the archived nested child");
    require(current_formal.parent_nested_compositions.empty(),
            "current projection should not keep archived parent nesting");
    require(current_formal.parent_composition_ids.empty(),
            "current projection should not keep archived parent composition ids");
    require(current_formal.child_composition_ids.empty(),
            "current projection should not keep archived child composition ids");
    require(current_formal.shot_versions.empty(),
            "current projection should not keep archived shot version relationships");
    require(current_formal.shot_ids.empty(),
            "current projection should not keep archived shot ids");

    auto archived_graph_versions =
        require_ok(model.composition_versions_for_graph_document(archived_parent_graph),
                   "archived graph document composition-version lookup failed");
    require(archived_graph_versions.size() == 1,
            "archived graph document lookup should resolve exactly one archived composition version");
    require_selected_composition_version(archived_graph_versions,
                                         archived_parent_version_id,
                                         "archived graph document composition-version lookup");
    auto archived_graph_compositions =
        require_ok(model.compositions_for_graph_document(archived_parent_graph),
                   "archived graph document composition lookup failed");
    require(archived_graph_compositions.size() == 1,
            "archived graph document composition lookup should resolve exactly one archived composition");
    require_selected_composition_formal(archived_graph_compositions,
                                        archived_parent_version,
                                        "archived graph document composition lookup");

    auto current_graph_versions =
        require_ok(model.composition_versions_for_graph_document(current_parent_graph.with_version({})),
                   "current graph document composition-version lookup failed");
    require(current_graph_versions.size() == 1,
            "current graph document lookup should resolve exactly one current composition version");
    require_selected_composition_version(current_graph_versions,
                                         current_parent_version_id,
                                         "current graph document composition-version lookup");
    auto missing_graph_versions =
        model.composition_versions_for_graph_document(archived_parent_graph.with_version(
            StableId::generate()));
    require(!missing_graph_versions.ok(),
            "graph document lookup should reject unknown exact graph document versions");
    require_error(missing_graph_versions.error(),
                  StatusCode::NotFound,
                  "composition was not found for graph document",
                  "missing exact graph document lookup");

    auto archived_roundtrip_formal =
        require_ok(model.sequence_roundtrip(archived_roundtrip_binding_id,
                                            archived_parent_version_id),
                   "archived roundtrip exact lookup failed");
    require(archived_roundtrip_formal.roundtrip_version.matches_exact(archived_roundtrip_version),
            "archived roundtrip exact lookup should keep the archived exact ref");
    auto archived_roundtrip_default =
        model.sequence_roundtrip(archived_roundtrip_binding_id);
    require(!archived_roundtrip_default.ok(),
            "default roundtrip lookup should not fall back to archived-only bindings");
    require_error(archived_roundtrip_default.error(),
                  StatusCode::NotFound,
                  "sequence roundtrip binding was not found",
                  "default archived-only roundtrip lookup");

    auto archived_nested_formal =
        require_ok(model.nested_composition(archived_link_id, archived_parent_version_id),
                   "archived nested exact lookup failed");
    require(archived_nested_formal.nested_composition_version.matches_exact(archived_nested_version),
            "archived nested exact lookup should keep the archived exact ref");
    auto archived_nested_default = model.nested_composition(archived_link_id);
    require(!archived_nested_default.ok(),
            "default nested lookup should not fall back to archived-only links");
    require_error(archived_nested_default.error(),
                  StatusCode::NotFound,
                  "nested composition link was not found",
                  "default archived-only nested lookup");

    auto current_roundtrip_formal =
        require_ok(model.sequence_roundtrip(current_roundtrip_binding_id),
                   "current roundtrip default lookup failed");
    require(current_roundtrip_formal.roundtrip_version.matches_exact(current_roundtrip_version),
            "current roundtrip default lookup should keep the current exact ref");

    auto default_parent_links =
        require_ok(model.parent_nested_compositions(parent->object_id()),
                   "default current parent nested composition lookup failed");
    require(default_parent_links.empty(),
            "default current parent nested composition lookup should not return archived links");
    auto default_child_compositions =
        require_ok(model.child_compositions(parent->object_id()),
                   "default current child compositions lookup failed");
    require(default_child_compositions.empty(),
            "default current child compositions lookup should not return archived nested targets");
    auto archived_parent_links =
        require_ok(model.parent_nested_compositions(parent->object_id(), archived_parent_version_id),
                   "archived parent nested composition lookup failed");
    require(archived_parent_links.size() == 1,
            "archived parent nested composition lookup should keep the archived link");
    auto archived_child_compositions =
        require_ok(model.child_compositions(parent->object_id(), archived_parent_version_id),
                   "archived child compositions lookup failed");
    require(archived_child_compositions.size() == 1,
            "archived child compositions lookup should keep the archived nested target");
    require_selected_composition_formal(archived_child_compositions,
                                        child->to_ref().with_version(child->version().version_id),
                                        "archived child compositions lookup");

    auto default_parent_compositions =
        require_ok(model.parent_compositions(parent->object_id()),
                   "default current parent compositions lookup failed");
    require(default_parent_compositions.empty(),
            "default current parent compositions lookup should not return archived parent versions");
    auto archived_parent_compositions =
        require_ok(model.parent_compositions(parent->object_id(), archived_parent_version_id),
                   "archived parent compositions lookup failed");
    require(archived_parent_compositions.size() == 1,
            "archived parent compositions lookup should keep the archived parent version");
    require_selected_composition_formal(
        archived_parent_compositions,
        grandparent->to_ref().with_version(grandparent->version().version_id),
        "archived parent compositions lookup");

    auto default_shot_versions =
        require_ok(model.shot_versions_for_composition(parent->object_id()),
                   "default current shot versions for composition lookup failed");
    require(default_shot_versions.empty(),
            "default current shot versions for composition lookup should not return archived relationships");
    auto default_shots =
        require_ok(model.shots_for_composition(parent->object_id()),
                   "default current shots for composition lookup failed");
    require(default_shots.empty(),
            "default current shots for composition lookup should not return archived shot containers");
    auto archived_shot_versions =
        require_ok(model.shot_versions_for_composition(parent->object_id(),
                                                       archived_parent_version_id),
                   "archived shot versions for composition lookup failed");
    require(archived_shot_versions.size() == 1,
            "archived shot versions for composition lookup should keep the archived relationship");
    auto archived_shots =
        require_ok(model.shots_for_composition(parent->object_id(), archived_parent_version_id),
                   "archived shots for composition lookup failed");
    require(archived_shots.size() == 1,
            "archived shots for composition lookup should keep the archived shot container version");
    require_selected_shot_formal(archived_shots,
                                 require_ok(shot->container_version_ref(archived_shot_container_version_id),
                                            "archived shots for composition lookup exact ref"),
                                 "archived shots for composition lookup");

    auto current_child_shots =
        require_ok(model.shots_for_composition(child->object_id()),
                   "current child shots for composition lookup failed");
    require(current_child_shots.size() == 1,
            "current child shots for composition lookup should keep the live shot container version");
    require_selected_shot_formal(current_child_shots,
                                 require_ok(shot->container_version_ref(current_shot_container_version_id),
                                            "current shots for composition lookup exact ref"),
                                 "current child shots for composition lookup");
}

void assert_roundtrip_and_nested_governance_subjects_track_binding_local_boundaries() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo child_info;
    child_info.name = "GovernedNestedChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(72, 1);
    child_info.lifecycle_route = route;
    auto child = require_ok(database.create_composition(child_info),
                            "governed nested child composition creation failed");

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "GovernedNestedParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(96, 1);
    parent_info.lifecycle_route = route;
    parent_info.sequence_roundtrip = SequenceRoundtripBinding{};
    parent_info.sequence_roundtrip->sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    parent_info.sequence_roundtrip->mode = SequenceRoundtripMode::Bidirectional;
    parent_info.sequence_roundtrip->time_map = make_time_map();
    parent_info.sequence_roundtrip->imported_version_id = StableId::generate();
    parent_info.sequence_roundtrip->exported_version_id = StableId::generate();
    const StableId roundtrip_binding_id = parent_info.sequence_roundtrip->binding_id;

    auto parent = require_ok(database.create_composition(parent_info),
                             "governed nested parent composition creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "governed nested binding failed");

    const StableId archived_parent_version_id = parent->version().version_id;
    const auto archived_roundtrip_exact =
        make_roundtrip_ref(roundtrip_binding_id, archived_parent_version_id);
    const auto archived_nested_exact =
        make_nested_ref(nested_link_id, archived_parent_version_id);

    require_ok(parent->fork_version("governed-roundtrip-live"),
               "forking governed nested parent composition failed");
    const StableId current_parent_version_id = parent->version().version_id;
    const auto current_roundtrip_exact =
        make_roundtrip_ref(roundtrip_binding_id, current_parent_version_id);
    const auto current_nested_exact =
        make_nested_ref(nested_link_id, current_parent_version_id);

    const StableId roundtrip_formal_ticket =
        require_ok(database.open_sequence_roundtrip_ticket(roundtrip_binding_id,
                                                           "roundtrip-formal-review"),
                   "opening roundtrip formal governance ticket failed");
    require_ok(database.set_approval_ticket_state(roundtrip_formal_ticket,
                                                  effects::ApprovalState::InReview),
               "setting roundtrip formal governance ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const StableId archived_roundtrip_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(roundtrip_binding_id,
                                                                   archived_parent_version_id,
                                                                   "roundtrip-archived-review"),
                   "opening archived roundtrip governance ticket failed");
    require_ok(database.set_approval_ticket_state(archived_roundtrip_ticket,
                                                  effects::ApprovalState::Rejected),
               "setting archived roundtrip governance ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const StableId current_roundtrip_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(roundtrip_binding_id,
                                                                   current_parent_version_id,
                                                                   "roundtrip-current-review"),
                   "opening current roundtrip governance ticket failed");
    require_ok(database.set_approval_ticket_state(current_roundtrip_ticket,
                                                  effects::ApprovalState::Approved),
               "setting current roundtrip governance ticket state failed");

    const StableId nested_formal_ticket =
        require_ok(database.open_nested_composition_ticket(nested_link_id,
                                                           "nested-formal-review"),
                   "opening nested formal governance ticket failed");
    require_ok(database.set_approval_ticket_state(nested_formal_ticket,
                                                  effects::ApprovalState::InReview),
               "setting nested formal governance ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const StableId archived_nested_ticket =
        require_ok(database.open_nested_composition_version_ticket(nested_link_id,
                                                                   archived_parent_version_id,
                                                                   "nested-archived-review"),
                   "opening archived nested governance ticket failed");
    require_ok(database.set_approval_ticket_state(archived_nested_ticket,
                                                  effects::ApprovalState::Rejected),
               "setting archived nested governance ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const StableId current_nested_ticket =
        require_ok(database.open_nested_composition_version_ticket(nested_link_id,
                                                                   current_parent_version_id,
                                                                   "nested-current-review"),
                   "opening current nested governance ticket failed");
    require_ok(database.set_approval_ticket_state(current_nested_ticket,
                                                  effects::ApprovalState::Approved),
               "setting current nested governance ticket state failed");

    require(require_ok(database.approval_state_for_sequence_roundtrip(roundtrip_binding_id),
                       "roundtrip formal approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "roundtrip formal approval state should resolve from the formal governance ticket");
    require(require_ok(database.approval_state_for_sequence_roundtrip_version(
                           roundtrip_binding_id,
                           archived_parent_version_id),
                       "archived roundtrip approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "archived roundtrip approval state should resolve from the archived exact governance ticket");
    require(require_ok(database.approval_state_for_sequence_roundtrip_version(
                           roundtrip_binding_id,
                           current_parent_version_id),
                       "current roundtrip approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current roundtrip approval state should resolve from the current exact governance ticket");
    require(require_ok(database.approval_state_for_nested_composition(nested_link_id),
                       "nested formal approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "nested formal approval state should resolve from the formal governance ticket");
    require(require_ok(database.approval_state_for_nested_composition_version(
                           nested_link_id,
                           archived_parent_version_id),
                       "archived nested approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "archived nested approval state should resolve from the archived exact governance ticket");
    require(require_ok(database.approval_state_for_nested_composition_version(
                           nested_link_id,
                           current_parent_version_id),
                       "current nested approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current nested approval state should resolve from the current exact governance ticket");

    require_ok(database.validate(), "roundtrip/nested governance database validation failed");

    auto roundtrip_formal_ticket_record =
        require_ok(database.approval_ticket(roundtrip_formal_ticket),
                   "roundtrip formal approval ticket lookup failed");
    require(roundtrip_formal_ticket_record.target.matches(make_roundtrip_ref(roundtrip_binding_id)),
            "roundtrip formal approval ticket lookup should expose the versionless roundtrip target");
    require(roundtrip_formal_ticket_record.state == effects::ApprovalState::InReview,
            "roundtrip formal approval ticket lookup should expose the updated formal state");
    require(roundtrip_formal_ticket_record.approved_version_id.is_nil(),
            "roundtrip formal approval ticket lookup should keep approved_version_id empty");

    auto current_roundtrip_ticket_record =
        require_ok(database.approval_ticket(current_roundtrip_ticket),
                   "current roundtrip approval ticket lookup failed");
    require(current_roundtrip_ticket_record.target.matches_exact(current_roundtrip_exact),
            "current roundtrip approval ticket lookup should expose the exact current roundtrip target");
    require(current_roundtrip_ticket_record.state == effects::ApprovalState::Approved,
            "current roundtrip approval ticket lookup should expose the updated exact state");
    require(current_roundtrip_ticket_record.approved_version_id == current_parent_version_id,
            "current roundtrip approval ticket lookup should preserve the selected exact version id");

    auto nested_formal_ticket_record =
        require_ok(database.approval_ticket(nested_formal_ticket),
                   "nested formal approval ticket lookup failed");
    require(nested_formal_ticket_record.target.matches(make_nested_ref(nested_link_id)),
            "nested formal approval ticket lookup should expose the versionless nested target");
    require(nested_formal_ticket_record.state == effects::ApprovalState::InReview,
            "nested formal approval ticket lookup should expose the updated formal state");
    require(nested_formal_ticket_record.approved_version_id.is_nil(),
            "nested formal approval ticket lookup should keep approved_version_id empty");

    auto current_nested_ticket_record =
        require_ok(database.approval_ticket(current_nested_ticket),
                   "current nested approval ticket lookup failed");
    require(current_nested_ticket_record.target.matches_exact(current_nested_exact),
            "current nested approval ticket lookup should expose the exact current nested target");
    require(current_nested_ticket_record.state == effects::ApprovalState::Approved,
            "current nested approval ticket lookup should expose the updated exact state");
    require(current_nested_ticket_record.approved_version_id == current_parent_version_id,
            "current nested approval ticket lookup should preserve the selected exact version id");

    auto roundtrip_tickets =
        require_ok(database.approval_tickets_for_object(make_roundtrip_ref(roundtrip_binding_id)),
                   "roundtrip approval ticket enumeration failed");
    require(roundtrip_tickets.size() == 3,
            "roundtrip approval ticket enumeration should return formal plus archived/current exact tickets");
    require(contains_ticket_id(roundtrip_tickets, roundtrip_formal_ticket),
            "roundtrip approval ticket enumeration should include the formal ticket");
    require(contains_ticket_id(roundtrip_tickets, archived_roundtrip_ticket),
            "roundtrip approval ticket enumeration should include the archived exact ticket");
    require(contains_ticket_id(roundtrip_tickets, current_roundtrip_ticket),
            "roundtrip approval ticket enumeration should include the current exact ticket");
    require(require_ticket_record(roundtrip_tickets,
                                  current_roundtrip_ticket,
                                  "roundtrip approval ticket enumeration current exact")
                .target.matches_exact(current_roundtrip_exact),
            "roundtrip approval ticket enumeration should preserve the current exact target");

    auto archived_roundtrip_tickets =
        require_ok(database.approval_tickets_for_object(archived_roundtrip_exact),
                   "archived roundtrip approval ticket enumeration failed");
    require(archived_roundtrip_tickets.size() == 2,
            "archived roundtrip approval ticket enumeration should include the formal and archived exact tickets");
    require(contains_ticket_id(archived_roundtrip_tickets, roundtrip_formal_ticket),
            "archived roundtrip approval ticket enumeration should include the formal ticket");
    require(contains_ticket_id(archived_roundtrip_tickets, archived_roundtrip_ticket),
            "archived roundtrip approval ticket enumeration should include the archived exact ticket");
    require(!contains_ticket_id(archived_roundtrip_tickets, current_roundtrip_ticket),
            "archived roundtrip approval ticket enumeration should exclude the current exact ticket");

    auto current_roundtrip_tickets =
        require_ok(database.approval_tickets_for_object(current_roundtrip_exact),
                   "current roundtrip approval ticket enumeration failed");
    require(current_roundtrip_tickets.size() == 2,
            "current roundtrip approval ticket enumeration should include the formal and current exact tickets");
    require(contains_ticket_id(current_roundtrip_tickets, roundtrip_formal_ticket),
            "current roundtrip approval ticket enumeration should include the formal ticket");
    require(contains_ticket_id(current_roundtrip_tickets, current_roundtrip_ticket),
            "current roundtrip approval ticket enumeration should include the current exact ticket");
    require(!contains_ticket_id(current_roundtrip_tickets, archived_roundtrip_ticket),
            "current roundtrip approval ticket enumeration should exclude the archived exact ticket");

    auto nested_tickets =
        require_ok(database.approval_tickets_for_object(make_nested_ref(nested_link_id)),
                   "nested approval ticket enumeration failed");
    require(nested_tickets.size() == 3,
            "nested approval ticket enumeration should return formal plus archived/current exact tickets");
    require(contains_ticket_id(nested_tickets, nested_formal_ticket),
            "nested approval ticket enumeration should include the formal ticket");
    require(contains_ticket_id(nested_tickets, archived_nested_ticket),
            "nested approval ticket enumeration should include the archived exact ticket");
    require(contains_ticket_id(nested_tickets, current_nested_ticket),
            "nested approval ticket enumeration should include the current exact ticket");
    require(require_ticket_record(nested_tickets,
                                  current_nested_ticket,
                                  "nested approval ticket enumeration current exact")
                .target.matches_exact(current_nested_exact),
            "nested approval ticket enumeration should preserve the current exact target");

    auto archived_nested_tickets =
        require_ok(database.approval_tickets_for_object(archived_nested_exact),
                   "archived nested approval ticket enumeration failed");
    require(archived_nested_tickets.size() == 2,
            "archived nested approval ticket enumeration should include the formal and archived exact tickets");
    require(contains_ticket_id(archived_nested_tickets, nested_formal_ticket),
            "archived nested approval ticket enumeration should include the formal ticket");
    require(contains_ticket_id(archived_nested_tickets, archived_nested_ticket),
            "archived nested approval ticket enumeration should include the archived exact ticket");
    require(!contains_ticket_id(archived_nested_tickets, current_nested_ticket),
            "archived nested approval ticket enumeration should exclude the current exact ticket");

    auto current_nested_tickets =
        require_ok(database.approval_tickets_for_object(current_nested_exact),
                   "current nested approval ticket enumeration failed");
    require(current_nested_tickets.size() == 2,
            "current nested approval ticket enumeration should include the formal and current exact tickets");
    require(contains_ticket_id(current_nested_tickets, nested_formal_ticket),
            "current nested approval ticket enumeration should include the formal ticket");
    require(contains_ticket_id(current_nested_tickets, current_nested_ticket),
            "current nested approval ticket enumeration should include the current exact ticket");
    require(!contains_ticket_id(current_nested_tickets, archived_nested_ticket),
            "current nested approval ticket enumeration should exclude the archived exact ticket");

    auto archived_roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(roundtrip_binding_id,
                                                                         archived_parent_version_id),
                   "archived roundtrip governance manifest build failed");
    require(archived_roundtrip_manifest.roundtrip.matches(make_roundtrip_ref(roundtrip_binding_id)),
            "archived roundtrip governance manifest should expose the versionless binding ref");
    require(archived_roundtrip_manifest.roundtrip_version.matches_exact(archived_roundtrip_exact),
            "archived roundtrip governance manifest should expose the archived exact roundtrip ref");
    require(archived_roundtrip_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_roundtrip_manifest.formal_approval_ticket_ids.front() ==
                    roundtrip_formal_ticket,
            "archived roundtrip governance manifest should keep the formal ticket separately");
    require(archived_roundtrip_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_roundtrip_manifest.exact_version_approval_ticket_ids.front() ==
                    archived_roundtrip_ticket,
            "archived roundtrip governance manifest should keep the archived exact ticket separately");
    require(archived_roundtrip_manifest.approval_ticket_ids.size() == 2 &&
                archived_roundtrip_manifest.approval_ticket_ids.front() ==
                    roundtrip_formal_ticket &&
                archived_roundtrip_manifest.approval_ticket_ids.back() ==
                    archived_roundtrip_ticket,
            "archived roundtrip governance manifest should merge the formal and archived exact tickets");
    require(archived_roundtrip_manifest.approval_state == effects::ApprovalState::Rejected,
            "archived roundtrip governance manifest should resolve from the archived exact ticket");

    auto current_roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(roundtrip_binding_id),
                   "current roundtrip governance manifest build failed");
    require(current_roundtrip_manifest.roundtrip_version.matches_exact(current_roundtrip_exact),
            "current roundtrip governance manifest should expose the current exact roundtrip ref");
    require(current_roundtrip_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_roundtrip_manifest.formal_approval_ticket_ids.front() ==
                    roundtrip_formal_ticket,
            "current roundtrip governance manifest should keep the formal ticket");
    require(current_roundtrip_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                current_roundtrip_manifest.exact_version_approval_ticket_ids.front() ==
                    current_roundtrip_ticket,
            "current roundtrip governance manifest should keep the current exact ticket");
    require(!contains_id(current_roundtrip_manifest.exact_version_approval_ticket_ids,
                         archived_roundtrip_ticket),
            "current roundtrip governance manifest should exclude archived exact tickets");
    require(current_roundtrip_manifest.approval_state == effects::ApprovalState::Approved,
            "current roundtrip governance manifest should resolve from the current exact ticket");

    auto archived_nested_manifest =
        require_ok(database.build_nested_composition_governance_manifest(nested_link_id,
                                                                         archived_parent_version_id),
                   "archived nested governance manifest build failed");
    require(archived_nested_manifest.nested_composition.matches(make_nested_ref(nested_link_id)),
            "archived nested governance manifest should expose the versionless link ref");
    require(archived_nested_manifest.nested_composition_version.matches_exact(archived_nested_exact),
            "archived nested governance manifest should expose the archived exact nested ref");
    require(archived_nested_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_nested_manifest.formal_approval_ticket_ids.front() ==
                    nested_formal_ticket,
            "archived nested governance manifest should keep the formal ticket separately");
    require(archived_nested_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_nested_manifest.exact_version_approval_ticket_ids.front() ==
                    archived_nested_ticket,
            "archived nested governance manifest should keep the archived exact ticket separately");
    require(archived_nested_manifest.approval_ticket_ids.size() == 2 &&
                archived_nested_manifest.approval_ticket_ids.front() ==
                    nested_formal_ticket &&
                archived_nested_manifest.approval_ticket_ids.back() ==
                    archived_nested_ticket,
            "archived nested governance manifest should merge the formal and archived exact tickets");
    require(archived_nested_manifest.approval_state == effects::ApprovalState::Rejected,
            "archived nested governance manifest should resolve from the archived exact ticket");

    auto current_nested_manifest =
        require_ok(database.build_nested_composition_governance_manifest(nested_link_id),
                   "current nested governance manifest build failed");
    require(current_nested_manifest.nested_composition_version.matches_exact(current_nested_exact),
            "current nested governance manifest should expose the current exact nested ref");
    require(current_nested_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_nested_manifest.formal_approval_ticket_ids.front() ==
                    nested_formal_ticket,
            "current nested governance manifest should keep the formal ticket");
    require(current_nested_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                current_nested_manifest.exact_version_approval_ticket_ids.front() ==
                    current_nested_ticket,
            "current nested governance manifest should keep the current exact ticket");
    require(!contains_id(current_nested_manifest.exact_version_approval_ticket_ids,
                         archived_nested_ticket),
            "current nested governance manifest should exclude archived exact tickets");
    require(current_nested_manifest.approval_state == effects::ApprovalState::Approved,
            "current nested governance manifest should resolve from the current exact ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "roundtrip/nested governance object model validation failed");

    auto current_roundtrip_formal =
        require_ok(model.sequence_roundtrip(roundtrip_binding_id),
                   "current roundtrip governance projection failed");
    require(current_roundtrip_formal.version.lineage_id == roundtrip_binding_id &&
                current_roundtrip_formal.version.version_id == current_parent_version_id,
            "current roundtrip governance projection should keep a binding-local exact boundary");
    require(current_roundtrip_formal.version.parent_version_id == archived_parent_version_id,
            "current roundtrip governance projection should chain to the archived host version id");
    require(current_roundtrip_formal.version.revision == 2 &&
                current_roundtrip_formal.version.generation == 1,
            "current roundtrip governance projection should advance its binding-local revision counter");
    require(current_roundtrip_formal.approval.has_attached_ticket(roundtrip_formal_ticket),
            "current roundtrip governance projection should keep the roundtrip formal ticket");
    require(current_roundtrip_formal.approval.has_attached_ticket(current_roundtrip_ticket),
            "current roundtrip governance projection should keep the current exact roundtrip ticket");
    require(!current_roundtrip_formal.approval.has_attached_ticket(archived_roundtrip_ticket),
            "current roundtrip governance projection should exclude archived exact roundtrip tickets");
    require(current_roundtrip_formal.approval.latest_binding() != nullptr &&
                current_roundtrip_formal.approval.latest_binding()->ticket_id ==
                    current_roundtrip_ticket,
            "current roundtrip governance projection should resolve the latest current exact roundtrip ticket");

    auto current_nested_formal =
        require_ok(model.nested_composition(nested_link_id),
                   "current nested governance projection failed");
    require(current_nested_formal.version.lineage_id == nested_link_id &&
                current_nested_formal.version.version_id == current_parent_version_id,
            "current nested governance projection should keep a link-local exact boundary");
    require(current_nested_formal.version.parent_version_id == archived_parent_version_id,
            "current nested governance projection should chain to the archived host version id");
    require(current_nested_formal.version.revision == 2 &&
                current_nested_formal.version.generation == 1,
            "current nested governance projection should advance its link-local revision counter");
    require(current_nested_formal.approval.has_attached_ticket(nested_formal_ticket),
            "current nested governance projection should keep the nested formal ticket");
    require(current_nested_formal.approval.has_attached_ticket(current_nested_ticket),
            "current nested governance projection should keep the current exact nested ticket");
    require(!current_nested_formal.approval.has_attached_ticket(archived_nested_ticket),
            "current nested governance projection should exclude archived exact nested tickets");
    require(current_nested_formal.approval.latest_binding() != nullptr &&
                current_nested_formal.approval.latest_binding()->ticket_id ==
                    current_nested_ticket,
            "current nested governance projection should resolve the latest current exact nested ticket");

    auto subjects =
        require_ok(model.governance_subjects(),
                   "roundtrip/nested governance subject enumeration failed");
    require(subjects.size() == 7,
            "roundtrip/nested governance should enumerate archived and current exact subjects for the parent composition, child composition, roundtrip, and nested link");
    require_exact_governance_subject(subjects,
                                     parent->to_ref(),
                                     parent->to_ref().with_version(archived_parent_version_id),
                                     "roundtrip/nested archived parent composition subject");
    require_exact_governance_subject(subjects,
                                     parent->to_ref(),
                                     parent->to_ref().with_version(current_parent_version_id),
                                     "roundtrip/nested current parent composition subject");
    require_exact_governance_subject(subjects,
                                     child->to_ref(),
                                     child->to_ref().with_version(child->version().version_id),
                                     "roundtrip/nested child composition subject");
    require_exact_governance_subject(subjects,
                                     make_roundtrip_ref(roundtrip_binding_id),
                                     archived_roundtrip_exact,
                                     "roundtrip/nested archived roundtrip subject");
    require_exact_governance_subject(subjects,
                                     make_roundtrip_ref(roundtrip_binding_id),
                                     current_roundtrip_exact,
                                     "roundtrip/nested current roundtrip subject");
    require_exact_governance_subject(subjects,
                                     make_nested_ref(nested_link_id),
                                     archived_nested_exact,
                                     "roundtrip/nested archived nested subject");
    require_exact_governance_subject(subjects,
                                     make_nested_ref(nested_link_id),
                                     current_nested_exact,
                                     "roundtrip/nested current nested subject");

    const auto& roundtrip_subject =
        require_exact_governance_subject(subjects,
                                         make_roundtrip_ref(roundtrip_binding_id),
                                         current_roundtrip_exact,
                                         "roundtrip governance current subject");
    require(roundtrip_subject.exact_object.matches_exact(current_roundtrip_exact),
            "roundtrip governance subject should expose the current exact roundtrip ref");
    require(roundtrip_subject.version.parent_version_id == archived_parent_version_id,
            "roundtrip governance subject should keep the binding-local parent version boundary");
    require(roundtrip_subject.has_attached_ticket(roundtrip_formal_ticket),
            "roundtrip governance subject should keep the formal roundtrip ticket");
    require(roundtrip_subject.has_attached_ticket(current_roundtrip_ticket),
            "roundtrip governance subject should keep the current exact roundtrip ticket");
    require(!roundtrip_subject.has_attached_ticket(archived_roundtrip_ticket),
            "roundtrip governance subject should exclude archived exact roundtrip tickets");

    const auto& nested_subject =
        require_exact_governance_subject(subjects,
                                         make_nested_ref(nested_link_id),
                                         current_nested_exact,
                                         "nested governance current subject");
    require(nested_subject.exact_object.matches_exact(current_nested_exact),
            "nested governance subject should expose the current exact nested ref");
    require(nested_subject.version.parent_version_id == archived_parent_version_id,
            "nested governance subject should keep the link-local parent version boundary");
    require(nested_subject.has_attached_ticket(nested_formal_ticket),
            "nested governance subject should keep the formal nested ticket");
    require(nested_subject.has_attached_ticket(current_nested_ticket),
            "nested governance subject should keep the current exact nested ticket");
    require(!nested_subject.has_attached_ticket(archived_nested_ticket),
            "nested governance subject should exclude archived exact nested tickets");

    auto archived_roundtrip_subjects =
        require_ok(model.governance_subjects_for_ticket(archived_roundtrip_ticket),
                   "archived roundtrip governance reverse lookup failed");
    require(archived_roundtrip_subjects.size() == 1 &&
                archived_roundtrip_subjects.front().formal_object.matches(
                    make_roundtrip_ref(roundtrip_binding_id)),
            "archived roundtrip governance reverse lookup should resolve the roundtrip subject");
    require(archived_roundtrip_subjects.front().exact_object.matches_exact(archived_roundtrip_exact),
            "archived roundtrip governance reverse lookup should expose the archived exact roundtrip ref");
    require(archived_roundtrip_subjects.front().latest_binding() != nullptr &&
                archived_roundtrip_subjects.front().latest_binding()->ticket_id ==
                    archived_roundtrip_ticket,
            "archived roundtrip governance reverse lookup should keep the archived exact ticket as latest");

    auto archived_nested_subjects =
        require_ok(model.governance_subjects_for_ticket(archived_nested_ticket),
                   "archived nested governance reverse lookup failed");
    require(archived_nested_subjects.size() == 1 &&
                archived_nested_subjects.front().formal_object.matches(
                    make_nested_ref(nested_link_id)),
            "archived nested governance reverse lookup should resolve the nested subject");
    require(archived_nested_subjects.front().exact_object.matches_exact(archived_nested_exact),
            "archived nested governance reverse lookup should expose the archived exact nested ref");
    require(archived_nested_subjects.front().latest_binding() != nullptr &&
                archived_nested_subjects.front().latest_binding()->ticket_id ==
                    archived_nested_ticket,
            "archived nested governance reverse lookup should keep the archived exact ticket as latest");
}

void assert_current_roundtrip_and_nested_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());
    const auto nested_route = make_route(project_id,
                                         StableId::generate(),
                                         StableId::generate(),
                                         StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo child_info;
    child_info.name = "RoundtripNestedApprovalChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(96, 1);
    child_info.lifecycle_route = route;
    auto child =
        require_ok(database.create_composition(child_info),
                   "current roundtrip/nested external attach child composition creation failed");

    SequenceRoundtripBinding roundtrip_binding;
    roundtrip_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.sequence.Asset",
                                "hola.sequence.asset");
    roundtrip_binding.mode = SequenceRoundtripMode::Bidirectional;
    roundtrip_binding.time_map = make_time_map();
    roundtrip_binding.imported_version_id = StableId::generate();
    roundtrip_binding.exported_version_id = StableId::generate();
    const StableId roundtrip_binding_id = roundtrip_binding.binding_id;

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "RoundtripNestedApprovalParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(120, 1);
    parent_info.sequence_roundtrip = roundtrip_binding;
    parent_info.lifecycle_route = route;
    auto parent =
        require_ok(database.create_composition(parent_info),
                   "current roundtrip/nested external attach parent composition creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child->version().version_id);
    nested_link.time_map = make_time_map();
    nested_link.lifecycle_route = nested_route;
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "current roundtrip/nested external attach nested binding failed");

    const StableId parent_version_id = parent->version().version_id;
    const auto roundtrip_formal_ref = make_roundtrip_ref(roundtrip_binding_id);
    const auto roundtrip_exact_ref = make_roundtrip_ref(roundtrip_binding_id, parent_version_id);
    const auto nested_formal_ref = make_nested_ref(nested_link_id);
    const auto nested_exact_ref = make_nested_ref(nested_link_id, parent_version_id);

    const auto roundtrip_formal_ticket =
        require_ok(database.approval_hub()->create_ticket(roundtrip_formal_ref,
                                                          "roundtrip-formal-external"),
                   "creating external formal roundtrip ticket failed");
    require_ok(database.attach_sequence_roundtrip_ticket(roundtrip_binding_id,
                                                         roundtrip_formal_ticket->ticket_id),
               "attaching external formal roundtrip ticket failed");
    require_ok(database.set_approval_ticket_state(roundtrip_formal_ticket->ticket_id,
                                                  effects::ApprovalState::Approved),
               "setting external formal roundtrip ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const auto roundtrip_exact_ticket =
        require_ok(database.approval_hub()->create_ticket(roundtrip_exact_ref,
                                                          "roundtrip-exact-external"),
                   "creating external exact roundtrip ticket failed");
    require_ok(database.attach_sequence_roundtrip_version_ticket(roundtrip_binding_id,
                                                                 parent_version_id,
                                                                 roundtrip_exact_ticket->ticket_id),
               "attaching external exact roundtrip ticket failed");
    require_ok(database.set_approval_ticket_state(roundtrip_exact_ticket->ticket_id,
                                                  effects::ApprovalState::Rejected),
               "setting external exact roundtrip ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const auto nested_formal_ticket =
        require_ok(database.approval_hub()->create_ticket(nested_formal_ref,
                                                          "nested-formal-external"),
                   "creating external formal nested ticket failed");
    require_ok(database.attach_nested_composition_ticket(nested_link_id,
                                                         nested_formal_ticket->ticket_id),
               "attaching external formal nested ticket failed");
    require_ok(database.set_approval_ticket_state(nested_formal_ticket->ticket_id,
                                                  effects::ApprovalState::Approved),
               "setting external formal nested ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const auto nested_exact_ticket =
        require_ok(database.approval_hub()->create_ticket(nested_exact_ref,
                                                          "nested-exact-external"),
                   "creating external exact nested ticket failed");
    require_ok(database.attach_nested_composition_version_ticket(nested_link_id,
                                                                 parent_version_id,
                                                                 nested_exact_ticket->ticket_id),
               "attaching external exact nested ticket failed");
    require_ok(database.set_approval_ticket_state(nested_exact_ticket->ticket_id,
                                                  effects::ApprovalState::InReview),
               "setting external exact nested ticket state failed");

    require_ok(database.validate(), "current roundtrip/nested external attach database validation failed");

    auto roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(roundtrip_binding_id),
                   "current roundtrip external attach governance manifest build failed");
    require(roundtrip_manifest.formal_approval_ticket_ids.size() == 1 &&
                roundtrip_manifest.formal_approval_ticket_ids.front() ==
                    roundtrip_formal_ticket->ticket_id,
            "current roundtrip external attach manifest should keep the formal ticket");
    require(roundtrip_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                roundtrip_manifest.exact_version_approval_ticket_ids.front() ==
                    roundtrip_exact_ticket->ticket_id,
            "current roundtrip external attach manifest should keep the current exact ticket");
    require(roundtrip_manifest.approval_state == effects::ApprovalState::Rejected,
            "current roundtrip external attach manifest should resolve from the latest exact ticket");

    auto nested_manifest =
        require_ok(database.build_nested_composition_governance_manifest(nested_link_id),
                   "current nested external attach governance manifest build failed");
    require(nested_manifest.formal_approval_ticket_ids.size() == 1 &&
                nested_manifest.formal_approval_ticket_ids.front() ==
                    nested_formal_ticket->ticket_id,
            "current nested external attach manifest should keep the formal ticket");
    require(nested_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                nested_manifest.exact_version_approval_ticket_ids.front() ==
                    nested_exact_ticket->ticket_id,
            "current nested external attach manifest should keep the current exact ticket");
    require(nested_manifest.approval_state == effects::ApprovalState::InReview,
            "current nested external attach manifest should resolve from the latest exact ticket");
    require_same_route(nested_manifest.lifecycle_route,
                       nested_route,
                       "current nested external attach manifest route");

    const auto parent_snapshot = parent->current_version_snapshot();
    require(parent_snapshot.nested_compositions.size() == 1,
            "current nested external attach should keep one live nested link snapshot");
    require_same_route(parent_snapshot.nested_compositions.front().lifecycle_route,
                       nested_route,
                       "current nested external attach stored nested route");
    require(parent_snapshot.nested_compositions.front().formal_approval_ticket_ids.size() == 1 &&
                parent_snapshot.nested_compositions.front().formal_approval_ticket_ids.front() ==
                    nested_formal_ticket->ticket_id,
            "current nested external attach should store the formal nested ticket on the link");
    require(parent_snapshot.nested_compositions.front().exact_version_approval_ticket_ids.size() == 1 &&
                parent_snapshot.nested_compositions.front().exact_version_approval_ticket_ids.front() ==
                    nested_exact_ticket->ticket_id,
            "current nested external attach should store the current exact nested ticket on the live link");

    require(require_ok(database.approval_state_for_sequence_roundtrip(roundtrip_binding_id),
                       "current roundtrip formal approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current roundtrip formal approval state should stay governed by the formal ticket");
    require(require_ok(database.approval_state_for_sequence_roundtrip_version(
                           roundtrip_binding_id,
                           parent_version_id),
                       "current roundtrip exact approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "current roundtrip exact approval state should reflect the external exact ticket");
    require(require_ok(database.approval_state_for_nested_composition(nested_link_id),
                       "current nested formal approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current nested formal approval state should stay governed by the formal ticket");
    require(require_ok(database.approval_state_for_nested_composition_version(
                           nested_link_id,
                           parent_version_id),
                       "current nested exact approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "current nested exact approval state should reflect the external exact ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "current roundtrip/nested external attach object model validation failed");

    auto roundtrip_formal =
        require_ok(model.sequence_roundtrip(roundtrip_binding_id),
                   "current roundtrip external attach projection failed");
    require(roundtrip_formal.approval.bindings.size() == 2,
            "current roundtrip external attach projection should expose formal and exact bindings");
    require(roundtrip_formal.approval.has_attached_ticket(roundtrip_formal_ticket->ticket_id),
            "current roundtrip external attach projection should keep the formal ticket");
    require(roundtrip_formal.approval.has_attached_ticket(roundtrip_exact_ticket->ticket_id),
            "current roundtrip external attach projection should keep the exact ticket");
    require(roundtrip_formal.approval.resolved_state == effects::ApprovalState::Rejected,
            "current roundtrip external attach projection should resolve from the latest exact ticket");
    require(roundtrip_formal.approval.latest_binding() != nullptr &&
                roundtrip_formal.approval.latest_binding()->ticket_id ==
                    roundtrip_exact_ticket->ticket_id,
            "current roundtrip external attach projection should expose the exact ticket as latest");
    require(roundtrip_formal.approval.latest_binding()->attached_to_exact_object,
            "current roundtrip external attach latest binding should attach to the exact object");
    require(roundtrip_formal.approval.latest_binding()->target.matches_exact(roundtrip_exact_ref),
            "current roundtrip external attach latest binding should target the current exact roundtrip");

    auto nested_formal =
        require_ok(model.nested_composition(nested_link_id),
                   "current nested external attach projection failed");
    require(nested_formal.approval.bindings.size() == 2,
            "current nested external attach projection should expose formal and exact bindings");
    require(nested_formal.approval.has_attached_ticket(nested_formal_ticket->ticket_id),
            "current nested external attach projection should keep the formal ticket");
    require(nested_formal.approval.has_attached_ticket(nested_exact_ticket->ticket_id),
            "current nested external attach projection should keep the exact ticket");
    require(nested_formal.approval.resolved_state == effects::ApprovalState::InReview,
            "current nested external attach projection should resolve from the latest exact ticket");
    require(nested_formal.approval.latest_binding() != nullptr &&
                nested_formal.approval.latest_binding()->ticket_id ==
                    nested_exact_ticket->ticket_id,
            "current nested external attach projection should expose the exact ticket as latest");
    require(nested_formal.approval.latest_binding()->attached_to_exact_object,
            "current nested external attach latest binding should attach to the exact object");
    require(nested_formal.approval.latest_binding()->target.matches_exact(nested_exact_ref),
            "current nested external attach latest binding should target the current exact nested object");
    require_same_route(nested_formal.lifecycle_route,
                       nested_route,
                       "current nested external attach formal route");

    auto roundtrip_subjects =
        require_ok(model.governance_subjects_for_ticket(roundtrip_exact_ticket->ticket_id),
                   "current roundtrip external attach ticket reverse lookup failed");
    require(roundtrip_subjects.size() == 1 &&
                roundtrip_subjects.front().formal_object.matches(roundtrip_formal_ref),
            "current roundtrip external attach ticket reverse lookup should resolve the roundtrip subject");
    require(roundtrip_subjects.front().exact_object.matches_exact(roundtrip_exact_ref),
            "current roundtrip external attach ticket reverse lookup should expose the current exact roundtrip");

    auto nested_subjects =
        require_ok(model.governance_subjects_for_ticket(nested_exact_ticket->ticket_id),
                   "current nested external attach ticket reverse lookup failed");
    require(nested_subjects.size() == 1 &&
                nested_subjects.front().formal_object.matches(nested_formal_ref),
            "current nested external attach ticket reverse lookup should resolve the nested subject");
    require(nested_subjects.front().exact_object.matches_exact(nested_exact_ref),
            "current nested external attach ticket reverse lookup should expose the current exact nested object");
}

void assert_roundtrip_exact_approval_supersession_preserves_effective_binding() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    SequenceRoundtripBinding roundtrip_binding;
    roundtrip_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.sequence.Asset",
                                "hola.sequence.asset");
    roundtrip_binding.mode = SequenceRoundtripMode::Bidirectional;
    roundtrip_binding.time_map = make_time_map();
    roundtrip_binding.imported_version_id = StableId::generate();
    roundtrip_binding.exported_version_id = StableId::generate();
    const StableId roundtrip_binding_id = roundtrip_binding.binding_id;

    CompositionAssetCreateInfo info;
    info.name = "RoundtripSupersession";
    info.width = 1920;
    info.height = 1080;
    info.frame_rate = Rational(24, 1);
    info.duration = Rational(120, 1);
    info.sequence_roundtrip = roundtrip_binding;
    info.lifecycle_route = route;
    auto composition = require_ok(database.create_composition(info),
                                  "roundtrip supersession composition creation failed");
    const StableId composition_version_id = composition->version().version_id;
    const auto roundtrip_exact_ref =
        make_roundtrip_ref(roundtrip_binding_id, composition_version_id);

    const StableId original_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(
                       roundtrip_binding_id,
                       composition_version_id,
                       "roundtrip-supersession-original"),
                   "opening roundtrip supersession original ticket failed");
    require_ok(database.set_approval_ticket_state(original_ticket,
                                                  effects::ApprovalState::Approved),
               "setting roundtrip supersession original ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const StableId successor_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(
                       roundtrip_binding_id,
                       composition_version_id,
                       "roundtrip-supersession-successor",
                       original_ticket),
                   "opening roundtrip supersession successor ticket failed");
    require_ok(database.set_approval_ticket_state(successor_ticket,
                                                  effects::ApprovalState::Rejected),
               "setting roundtrip supersession successor ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    require_ok(database.set_approval_ticket_state(original_ticket,
                                                  effects::ApprovalState::Superseded),
               "setting roundtrip superseded ticket state failed");
    require_ok(database.validate(), "roundtrip supersession database validation failed");

    auto manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(roundtrip_binding_id),
                   "roundtrip supersession governance manifest build failed");
    require(manifest.exact_version_approval_ticket_ids.size() == 2 &&
                contains_id(manifest.exact_version_approval_ticket_ids, original_ticket) &&
                contains_id(manifest.exact_version_approval_ticket_ids, successor_ticket),
            "roundtrip supersession manifest should keep both exact tickets");
    require(manifest.approval_state == effects::ApprovalState::Rejected,
            "roundtrip supersession manifest should resolve from the unsuperseded successor");
    require(require_ok(database.approval_state_for_sequence_roundtrip_version(
                           roundtrip_binding_id,
                           composition_version_id),
                       "roundtrip supersession exact approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "roundtrip supersession exact approval state should ignore the later superseded ticket update");
    require(require_ok(database.approval_hub()->state_for_exact(roundtrip_exact_ref),
                       "roundtrip supersession approval hub exact-state lookup failed") ==
                effects::ApprovalState::Rejected,
            "roundtrip supersession approval hub exact-state should ignore the superseded ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "roundtrip supersession object model validation failed");

    auto roundtrip_formal =
        require_ok(model.sequence_roundtrip(roundtrip_binding_id),
                   "roundtrip supersession projection failed");
    require(roundtrip_formal.approval.bindings.size() == 2,
            "roundtrip supersession projection should expose both exact approval bindings");
    require(roundtrip_formal.approval.resolved_state == effects::ApprovalState::Rejected,
            "roundtrip supersession projection should resolve from the successor ticket");
    require(roundtrip_formal.approval.latest_binding() != nullptr &&
                roundtrip_formal.approval.latest_binding()->ticket_id == successor_ticket,
            "roundtrip supersession projection should expose the unsuperseded successor as latest");
    require(roundtrip_formal.approval.latest_binding()->supersedes_ticket_id == original_ticket,
            "roundtrip supersession latest binding should point back to the superseded ticket");

    auto original_subjects =
        require_ok(model.governance_subjects_for_ticket(original_ticket),
                   "roundtrip supersession reverse lookup failed");
    require(original_subjects.size() == 1,
            "roundtrip supersession reverse lookup should resolve one governance subject");
    require(original_subjects.front().approval.resolved_state == effects::ApprovalState::Rejected,
            "roundtrip supersession reverse lookup should resolve from the unsuperseded successor");
    require(original_subjects.front().latest_binding() != nullptr &&
                original_subjects.front().latest_binding()->ticket_id == successor_ticket,
            "roundtrip supersession reverse lookup should surface the successor as latest");
}

void assert_archived_roundtrip_and_nested_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo child_info;
    child_info.name = "ArchivedRoundtripNestedApprovalChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(96, 1);
    child_info.lifecycle_route = archived_route;
    auto child =
        require_ok(database.create_composition(child_info),
                   "archived roundtrip/nested external attach child composition creation failed");

    SequenceRoundtripBinding roundtrip_binding;
    roundtrip_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.sequence.Asset",
                                "hola.sequence.asset");
    roundtrip_binding.mode = SequenceRoundtripMode::Bidirectional;
    roundtrip_binding.time_map = make_time_map();
    roundtrip_binding.imported_version_id = StableId::generate();
    roundtrip_binding.exported_version_id = StableId::generate();
    const StableId roundtrip_binding_id = roundtrip_binding.binding_id;

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "ArchivedRoundtripNestedApprovalParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(120, 1);
    parent_info.sequence_roundtrip = roundtrip_binding;
    parent_info.lifecycle_route = archived_route;
    auto parent =
        require_ok(database.create_composition(parent_info),
                   "archived roundtrip/nested external attach parent composition creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "archived roundtrip/nested external attach nested binding failed");

    const StableId archived_parent_version_id = parent->version().version_id;
    const auto roundtrip_formal_ref = make_roundtrip_ref(roundtrip_binding_id);
    const auto archived_roundtrip_exact =
        make_roundtrip_ref(roundtrip_binding_id, archived_parent_version_id);
    const auto nested_formal_ref = make_nested_ref(nested_link_id);
    const auto archived_nested_exact =
        make_nested_ref(nested_link_id, archived_parent_version_id);

    require_ok(parent->fork_version("archived-roundtrip-nested-live"),
               "forking archived roundtrip/nested parent composition failed");
    parent->set_lifecycle_route(current_route);
    const StableId current_parent_version_id = parent->version().version_id;
    const auto current_roundtrip_exact =
        make_roundtrip_ref(roundtrip_binding_id, current_parent_version_id);
    const auto current_nested_exact =
        make_nested_ref(nested_link_id, current_parent_version_id);

    const auto roundtrip_formal_ticket =
        require_ok(database.approval_hub()->create_ticket(roundtrip_formal_ref,
                                                          "archived-roundtrip-formal-external"),
                   "creating archived external formal roundtrip ticket failed");
    require_ok(database.attach_sequence_roundtrip_ticket(roundtrip_binding_id,
                                                         roundtrip_formal_ticket->ticket_id),
               "attaching archived external formal roundtrip ticket failed");
    require_ok(database.set_approval_ticket_state(roundtrip_formal_ticket->ticket_id,
                                                  effects::ApprovalState::InReview),
               "setting archived external formal roundtrip ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const auto archived_roundtrip_ticket =
        require_ok(database.approval_hub()->create_ticket(
                       archived_roundtrip_exact,
                       "archived-roundtrip-exact-external"),
                   "creating archived external exact roundtrip ticket failed");
    require_ok(database.attach_sequence_roundtrip_version_ticket(
                   roundtrip_binding_id,
                   archived_parent_version_id,
                   archived_roundtrip_ticket->ticket_id),
               "attaching archived external exact roundtrip ticket failed");
    require_ok(database.set_approval_ticket_state(archived_roundtrip_ticket->ticket_id,
                                                  effects::ApprovalState::Approved),
               "setting archived external exact roundtrip ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const auto nested_formal_ticket =
        require_ok(database.approval_hub()->create_ticket(nested_formal_ref,
                                                          "archived-nested-formal-external"),
                   "creating archived external formal nested ticket failed");
    require_ok(database.attach_nested_composition_ticket(nested_link_id,
                                                         nested_formal_ticket->ticket_id),
               "attaching archived external formal nested ticket failed");
    require_ok(database.set_approval_ticket_state(nested_formal_ticket->ticket_id,
                                                  effects::ApprovalState::Rejected),
               "setting archived external formal nested ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const auto archived_nested_ticket =
        require_ok(database.approval_hub()->create_ticket(archived_nested_exact,
                                                          "archived-nested-exact-external"),
                   "creating archived external exact nested ticket failed");
    require_ok(database.attach_nested_composition_version_ticket(
                   nested_link_id,
                   archived_parent_version_id,
                   archived_nested_ticket->ticket_id),
               "attaching archived external exact nested ticket failed");
    require_ok(database.set_approval_ticket_state(archived_nested_ticket->ticket_id,
                                                  effects::ApprovalState::Approved),
               "setting archived external exact nested ticket state failed");

    require_ok(database.validate(),
               "archived roundtrip/nested external attach database validation failed");

    auto archived_roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(roundtrip_binding_id,
                                                                         archived_parent_version_id),
                   "archived roundtrip external attach governance manifest build failed");
    require(archived_roundtrip_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_roundtrip_manifest.formal_approval_ticket_ids.front() ==
                    roundtrip_formal_ticket->ticket_id &&
                archived_roundtrip_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_roundtrip_manifest.exact_version_approval_ticket_ids.front() ==
                    archived_roundtrip_ticket->ticket_id &&
                archived_roundtrip_manifest.approval_state == effects::ApprovalState::Approved,
            "archived roundtrip external attach manifest should keep formal/exact tickets split");

    auto current_roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(roundtrip_binding_id),
                   "current roundtrip manifest after archived external attach failed");
    require(current_roundtrip_manifest.roundtrip_version.matches_exact(current_roundtrip_exact) &&
                current_roundtrip_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_roundtrip_manifest.formal_approval_ticket_ids.front() ==
                    roundtrip_formal_ticket->ticket_id &&
                current_roundtrip_manifest.exact_version_approval_ticket_ids.empty() &&
                current_roundtrip_manifest.approval_state == effects::ApprovalState::InReview,
            "current roundtrip manifest should exclude archived exact tickets");

    auto archived_nested_manifest =
        require_ok(database.build_nested_composition_governance_manifest(nested_link_id,
                                                                         archived_parent_version_id),
                   "archived nested external attach governance manifest build failed");
    require(archived_nested_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_nested_manifest.formal_approval_ticket_ids.front() ==
                    nested_formal_ticket->ticket_id &&
                archived_nested_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_nested_manifest.exact_version_approval_ticket_ids.front() ==
                    archived_nested_ticket->ticket_id &&
                archived_nested_manifest.approval_state == effects::ApprovalState::Approved,
            "archived nested external attach manifest should keep formal/exact tickets split");

    auto current_nested_manifest =
        require_ok(database.build_nested_composition_governance_manifest(nested_link_id),
                   "current nested manifest after archived external attach failed");
    require(current_nested_manifest.nested_composition_version.matches_exact(current_nested_exact) &&
                current_nested_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_nested_manifest.formal_approval_ticket_ids.front() ==
                    nested_formal_ticket->ticket_id &&
                current_nested_manifest.exact_version_approval_ticket_ids.empty() &&
                current_nested_manifest.approval_state == effects::ApprovalState::Rejected,
            "current nested manifest should exclude archived exact tickets");

    require(require_ok(database.approval_state_for_sequence_roundtrip(roundtrip_binding_id),
                       "archived roundtrip formal approval state lookup failed") ==
                effects::ApprovalState::InReview &&
                require_ok(database.approval_state_for_sequence_roundtrip_version(
                               roundtrip_binding_id,
                               archived_parent_version_id),
                           "archived roundtrip exact approval state lookup failed") ==
                    effects::ApprovalState::Approved &&
                require_ok(database.approval_state_for_sequence_roundtrip_version(
                               roundtrip_binding_id,
                               current_parent_version_id),
                           "current roundtrip exact approval state after archived attach failed") ==
                    effects::ApprovalState::Draft,
            "roundtrip approval-state queries should distinguish formal, archived exact, and current exact");
    require(require_ok(database.approval_state_for_nested_composition(nested_link_id),
                       "archived nested formal approval state lookup failed") ==
                effects::ApprovalState::Rejected &&
                require_ok(database.approval_state_for_nested_composition_version(
                               nested_link_id,
                               archived_parent_version_id),
                           "archived nested exact approval state lookup failed") ==
                    effects::ApprovalState::Approved &&
                require_ok(database.approval_state_for_nested_composition_version(
                               nested_link_id,
                               current_parent_version_id),
                           "current nested exact approval state after archived attach failed") ==
                    effects::ApprovalState::Draft,
            "nested approval-state queries should distinguish formal, archived exact, and current exact");

    CompositingObjectModel model(database);
    require_ok(model.validate(),
               "archived roundtrip/nested external attach object model validation failed");

    auto archived_roundtrip_formal =
        require_ok(model.sequence_roundtrip(roundtrip_binding_id, archived_parent_version_id),
                   "archived roundtrip external attach projection failed");
    require(archived_roundtrip_formal.roundtrip_version.matches_exact(archived_roundtrip_exact) &&
                archived_roundtrip_formal.approval.has_attached_ticket(
                    roundtrip_formal_ticket->ticket_id) &&
                archived_roundtrip_formal.approval.has_attached_ticket(
                    archived_roundtrip_ticket->ticket_id) &&
                archived_roundtrip_formal.approval.resolved_state ==
                    effects::ApprovalState::Approved &&
                archived_roundtrip_formal.approval.latest_binding() != nullptr &&
                archived_roundtrip_formal.approval.latest_binding()->ticket_id ==
                    archived_roundtrip_ticket->ticket_id,
            "archived roundtrip projection should resolve from the archived exact ticket");
    require_same_route(archived_roundtrip_formal.approval.latest_binding()->lifecycle_route,
                       archived_route,
                       "archived roundtrip external attach latest binding reverse lookup");

    auto current_roundtrip_formal =
        require_ok(model.sequence_roundtrip(roundtrip_binding_id),
                   "current roundtrip projection after archived external attach failed");
    require(current_roundtrip_formal.roundtrip_version.matches_exact(current_roundtrip_exact) &&
                current_roundtrip_formal.approval.has_attached_ticket(
                    roundtrip_formal_ticket->ticket_id) &&
                !current_roundtrip_formal.approval.has_attached_ticket(
                    archived_roundtrip_ticket->ticket_id) &&
                current_roundtrip_formal.approval.resolved_state ==
                    effects::ApprovalState::InReview,
            "current roundtrip projection should ignore archived exact tickets");

    auto archived_nested_formal =
        require_ok(model.nested_composition(nested_link_id, archived_parent_version_id),
                   "archived nested external attach projection failed");
    require(archived_nested_formal.nested_composition_version.matches_exact(archived_nested_exact) &&
                archived_nested_formal.approval.has_attached_ticket(
                    nested_formal_ticket->ticket_id) &&
                archived_nested_formal.approval.has_attached_ticket(
                    archived_nested_ticket->ticket_id) &&
                archived_nested_formal.approval.resolved_state ==
                    effects::ApprovalState::Approved &&
                archived_nested_formal.approval.latest_binding() != nullptr &&
                archived_nested_formal.approval.latest_binding()->ticket_id ==
                    archived_nested_ticket->ticket_id,
            "archived nested projection should resolve from the archived exact ticket");
    require_same_route(archived_nested_formal.approval.latest_binding()->lifecycle_route,
                       archived_route,
                       "archived nested external attach latest binding reverse lookup");

    auto current_nested_formal =
        require_ok(model.nested_composition(nested_link_id),
                   "current nested projection after archived external attach failed");
    require(current_nested_formal.nested_composition_version.matches_exact(current_nested_exact) &&
                current_nested_formal.approval.has_attached_ticket(
                    nested_formal_ticket->ticket_id) &&
                !current_nested_formal.approval.has_attached_ticket(
                    archived_nested_ticket->ticket_id) &&
                current_nested_formal.approval.resolved_state ==
                    effects::ApprovalState::Rejected,
            "current nested projection should ignore archived exact tickets");

    auto archived_roundtrip_subjects =
        require_ok(model.governance_subjects_for_ticket(archived_roundtrip_ticket->ticket_id),
                   "archived roundtrip external attach ticket reverse lookup failed");
    require(archived_roundtrip_subjects.size() == 1 &&
                archived_roundtrip_subjects.front().formal_object.matches(roundtrip_formal_ref) &&
                archived_roundtrip_subjects.front().exact_object.matches_exact(
                    archived_roundtrip_exact),
            "archived roundtrip external attach ticket reverse lookup should expose the archived exact roundtrip");

    auto archived_nested_subjects =
        require_ok(model.governance_subjects_for_ticket(archived_nested_ticket->ticket_id),
                   "archived nested external attach ticket reverse lookup failed");
    require(archived_nested_subjects.size() == 1 &&
                archived_nested_subjects.front().formal_object.matches(nested_formal_ref) &&
                archived_nested_subjects.front().exact_object.matches_exact(
                    archived_nested_exact),
            "archived nested external attach ticket reverse lookup should expose the archived exact nested object");
}

void assert_roundtrip_and_nested_validate_discovered_ticket_targets() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo child_info;
    child_info.name = "DiscoveredValidationChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(96, 1);
    child_info.lifecycle_route = route;
    auto child = require_ok(database.create_composition(child_info),
                            "discovered validation child composition creation failed");

    SequenceRoundtripBinding roundtrip_binding;
    roundtrip_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.sequence.Asset",
                                "hola.sequence.asset");
    roundtrip_binding.mode = SequenceRoundtripMode::Bidirectional;
    roundtrip_binding.time_map = make_time_map();
    roundtrip_binding.imported_version_id = StableId::generate();
    roundtrip_binding.exported_version_id = StableId::generate();
    const StableId roundtrip_binding_id = roundtrip_binding.binding_id;

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "DiscoveredValidationParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(120, 1);
    parent_info.sequence_roundtrip = roundtrip_binding;
    parent_info.lifecycle_route = route;
    auto parent = require_ok(database.create_composition(parent_info),
                             "discovered validation parent composition creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "discovered validation nested binding failed");

    const StableId parent_version_id = parent->version().version_id;
    const auto roundtrip_formal_ref = make_roundtrip_ref(roundtrip_binding_id);
    const auto nested_exact_ref = make_nested_ref(nested_link_id, parent_version_id);

    const auto roundtrip_formal_ticket =
        require_ok(database.approval_hub()->create_ticket(roundtrip_formal_ref,
                                                          "discovered-roundtrip-formal"),
                   "creating discovered formal roundtrip ticket failed");
    require_ok(database.set_approval_ticket_state(roundtrip_formal_ticket->ticket_id,
                                                  effects::ApprovalState::InReview),
               "setting discovered formal roundtrip ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const auto nested_exact_ticket =
        require_ok(database.approval_hub()->create_ticket(nested_exact_ref,
                                                          "discovered-nested-exact"),
                   "creating discovered exact nested ticket failed");
    require_ok(database.set_approval_ticket_state(nested_exact_ticket->ticket_id,
                                                  effects::ApprovalState::Approved),
               "setting discovered exact nested ticket state failed");

    require_ok(database.validate(),
               "discovered roundtrip/nested ticket validation should accept reachable targets");

    auto roundtrip_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(roundtrip_binding_id),
                   "discovered roundtrip governance manifest build failed");
    require(roundtrip_manifest.formal_approval_ticket_ids.size() == 1 &&
                roundtrip_manifest.formal_approval_ticket_ids.front() ==
                    roundtrip_formal_ticket->ticket_id,
            "discovered roundtrip manifest should surface the reachable formal ticket");

    auto nested_manifest =
        require_ok(database.build_nested_composition_governance_manifest(nested_link_id),
                   "discovered nested governance manifest build failed");
    require(nested_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                nested_manifest.exact_version_approval_ticket_ids.front() ==
                    nested_exact_ticket->ticket_id,
            "discovered nested manifest should surface the reachable exact ticket");

    database.approval_hub()->clear();
    require_ok(database.approval_hub()->create_ticket(make_roundtrip_ref(roundtrip_binding_id,
                                                                         StableId::generate()),
                                                      "orphan-roundtrip-ticket"),
               "creating orphan roundtrip ticket failed");
    auto orphan_roundtrip_validation = database.validate();
    require(!orphan_roundtrip_validation.ok(),
            "discovered roundtrip validation should reject orphan exact tickets");
    require_error(orphan_roundtrip_validation.error(),
                  StatusCode::NotFound,
                  "composition roundtrip binding was not found",
                  "discovered roundtrip orphan validation");

    database.approval_hub()->clear();
    require_ok(database.approval_hub()->create_ticket(make_nested_ref(nested_link_id,
                                                                      StableId::generate()),
                                                      "orphan-nested-ticket"),
               "creating orphan nested ticket failed");
    auto orphan_nested_validation = database.validate();
    require(!orphan_nested_validation.ok(),
            "discovered nested validation should reject orphan exact tickets");
    require_error(orphan_nested_validation.error(),
                  StatusCode::NotFound,
                  "nested composition binding was not found",
                  "discovered nested orphan validation");
}

void assert_archived_composition_exact_version_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const StableId archived_timeline_id = StableId::generate();
    const StableId current_timeline_id = StableId::generate();
    const StableId archived_history_id = StableId::generate();
    const StableId current_history_id = StableId::generate();
    const StableId archived_delivery_id = StableId::generate();
    const StableId current_delivery_id = StableId::generate();

    const auto archived_route = make_route(project_id,
                                           archived_timeline_id,
                                           archived_history_id,
                                           archived_delivery_id);
    const auto current_route = make_route(project_id,
                                          current_timeline_id,
                                          current_history_id,
                                          current_delivery_id);

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo info;
    info.name = "ArchivedApprovalComp";
    info.width = 1920;
    info.height = 1080;
    info.frame_rate = Rational(24, 1);
    info.duration = Rational(72, 1);
    info.lifecycle_route = archived_route;
    auto composition = require_ok(database.create_composition(info),
                                  "archived approval composition creation failed");

    const StableId archived_version_id = composition->version().version_id;
    const auto archived_version =
        require_ok(composition->version_ref(archived_version_id),
                   "archived approval composition version ref failed");

    require_ok(composition->fork_version("archived-approval-live"),
               "forking archived approval composition failed");
    composition->set_lifecycle_route(current_route);

    const StableId composition_ticket =
        require_ok(database.open_composition_ticket(composition->object_id(), "formal-review"),
                   "opening composition-level approval ticket failed");
    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(archived_version,
                                                          "archived-external-review"),
                   "creating archived external composition version ticket failed");
    require_ok(database.attach_composition_version_ticket(composition->object_id(),
                                                          archived_version_id,
                                                          external_ticket->ticket_id),
               "attaching archived external composition version ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(composition_ticket,
                                                         effects::ApprovalState::InReview),
               "setting composition-level approval ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(external_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting archived external composition version ticket state failed");

    require_ok(database.validate(), "archived approval database validation failed");

    auto archived_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id(),
                                                                  archived_version_id),
                   "archived approval governance manifest build failed");
    require(archived_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_manifest.formal_approval_ticket_ids.front() == composition_ticket,
            "archived approval manifest should expose the composition-level ticket separately");
    require(archived_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_manifest.exact_version_approval_ticket_ids.front() ==
                    external_ticket->ticket_id,
            "archived approval manifest should expose the archived exact-version ticket separately");
    require(archived_manifest.approval_ticket_ids.size() == 2 &&
                archived_manifest.approval_ticket_ids.front() == composition_ticket &&
                archived_manifest.approval_ticket_ids.back() == external_ticket->ticket_id,
            "archived approval manifest should expose a merged approval ticket list");
    require(archived_manifest.approval_state == effects::ApprovalState::Approved,
            "archived approval manifest should resolve the merged latest approval state");

    auto current_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id()),
                   "current approval governance manifest build failed");
    require(current_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_manifest.formal_approval_ticket_ids.front() == composition_ticket,
            "current approval manifest should keep the composition-level ticket");
    require(current_manifest.exact_version_approval_ticket_ids.empty(),
            "current approval manifest should exclude archived exact-version tickets");
    require(current_manifest.approval_ticket_ids.size() == 1 &&
                current_manifest.approval_ticket_ids.front() == composition_ticket,
            "current approval manifest should merge only the live composition-level ticket");
    require(current_manifest.approval_state == effects::ApprovalState::InReview,
            "current approval manifest should resolve from the composition-level ticket only");
    require(require_ok(database.approval_state_for_composition(composition->object_id()),
                       "composition approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "composition approval state should resolve from the composition-level ticket only");
    require(require_ok(database.approval_state_for_composition_version(
                           composition->object_id(),
                           composition->version().version_id),
                       "current composition exact approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "current composition exact approval state should ignore archived exact-version tickets");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "archived approval object model validation failed");

    auto archived_formal =
        require_ok(model.composition(composition->object_id(), archived_version_id),
                   "archived approval composition projection failed");
    require(archived_formal.composition_version.matches_exact(archived_version),
            "archived approval projection should expose the archived exact version");
    require(archived_formal.approval.has_attached_ticket(composition_ticket),
            "archived approval projection should contain the composition-level ticket");
    require(archived_formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "archived approval projection should contain the external exact-version ticket");
    require(archived_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "archived approval projection should resolve the external exact-version ticket state");
    require(archived_formal.approval.bindings.size() == 2,
            "archived approval projection should expose both formal and exact-version approval bindings");

    const auto* latest_binding = archived_formal.approval.latest_binding();
    require(latest_binding != nullptr,
            "archived approval projection should expose the latest approval binding");
    require(latest_binding->ticket_id == external_ticket->ticket_id,
            "archived approval projection should expose the attached external ticket");
    require(latest_binding->attached_to_exact_object,
            "archived approval binding should be attached to the exact archived version");
    require(!latest_binding->attached_to_formal_object,
            "archived approval binding should not be attached to the formal composition object");
    require(latest_binding->exact_target,
            "archived approval binding should target an exact version");
    require(latest_binding->target.matches_exact(archived_version),
            "archived approval binding should target the archived exact version");
    require(latest_binding->approved_version_id == archived_version_id,
            "archived approval binding should record the archived approved version id");
    require_same_route(latest_binding->lifecycle_route,
                       archived_route,
                       "archived approval binding reverse lookup");

    require(require_ok(database.approval_state_for_composition_version(
                           composition->object_id(),
                           archived_version_id),
                       "archived composition approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "archived composition approval state should reflect the external exact-version ticket");

    const auto archived_reverse_route =
        require_ok(database.lifecycle_route_for_object(archived_version),
                   "archived composition version reverse lookup failed");
    require_same_route(archived_reverse_route,
                       archived_route,
                       "archived composition version reverse lookup");

    auto current_formal =
        require_ok(model.composition(composition->object_id()),
                   "current composition projection after archived approval attach failed");
    require(current_formal.approval.has_attached_ticket(composition_ticket),
            "current composition projection should keep the composition-level ticket");
    require(!current_formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "current composition projection should not inherit the archived exact-version ticket");
    require(current_formal.approval.resolved_state == effects::ApprovalState::InReview,
            "current composition projection should resolve from the composition-level ticket");
}

void assert_composition_formal_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo info;
    info.name = "FormalAttachComp";
    info.width = 1920;
    info.height = 1080;
    info.frame_rate = Rational(24, 1);
    info.duration = Rational(72, 1);
    info.lifecycle_route = route;
    auto composition = require_ok(database.create_composition(info),
                                  "formal attach composition creation failed");
    const StableId composition_version_id = composition->version().version_id;
    const auto composition_version =
        require_ok(composition->version_ref(composition_version_id),
                   "formal attach composition version ref failed");

    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(composition->to_ref(),
                                                          "external-formal-review"),
                   "creating external formal composition ticket failed");
    require_ok(database.attach_composition_ticket(composition->object_id(),
                                                  external_ticket->ticket_id),
               "attaching external formal composition ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(external_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting external formal composition ticket state failed");

    require_ok(database.validate(), "formal attach composition database validation failed");

    auto manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id()),
                   "formal attach composition governance manifest build failed");
    require(manifest.formal_approval_ticket_ids.size() == 1 &&
                manifest.formal_approval_ticket_ids.front() == external_ticket->ticket_id,
            "formal attach composition governance manifest should keep the formal ticket");
    require(manifest.exact_version_approval_ticket_ids.empty(),
            "formal attach composition governance manifest should not create exact-version approvals");
    require(manifest.approval_ticket_ids.size() == 1 &&
                manifest.approval_ticket_ids.front() == external_ticket->ticket_id,
            "formal attach composition governance manifest should merge only the formal ticket");
    require(manifest.approval_state == effects::ApprovalState::Approved,
            "formal attach composition governance manifest should resolve from the formal ticket");

    auto exact_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id(),
                                                                  composition_version_id),
                   "formal attach exact composition governance manifest build failed");
    require(exact_manifest.formal_approval_ticket_ids.size() == 1 &&
                exact_manifest.formal_approval_ticket_ids.front() == external_ticket->ticket_id,
            "formal attach exact composition governance manifest should keep the formal ticket");
    require(exact_manifest.exact_version_approval_ticket_ids.empty(),
            "formal attach exact composition governance manifest should keep exact-version approvals empty");
    require(exact_manifest.approval_state == effects::ApprovalState::Approved,
            "formal attach exact composition governance manifest should still resolve from the formal ticket");

    require(require_ok(database.approval_state_for_composition(composition->object_id()),
                       "formal attach composition approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "formal attach composition approval state should resolve from the formal ticket");
    require(require_ok(database.approval_state_for_composition_version(
                           composition->object_id(),
                           composition_version_id),
                       "formal attach exact composition approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "formal attach exact composition approval state should stay draft without an exact-version ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "formal attach composition object model validation failed");

    auto formal =
        require_ok(model.composition(composition->object_id()),
                   "formal attach composition projection failed");
    require(formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "formal attach composition projection should expose the formal ticket");
    require(formal.approval.resolved_state == effects::ApprovalState::Approved,
            "formal attach composition projection should resolve from the formal ticket");
    require(formal.approval.bindings.size() == 1,
            "formal attach composition projection should expose a single approval binding");

    const auto* latest_binding = formal.approval.latest_binding();
    require(latest_binding != nullptr,
            "formal attach composition projection should expose the latest approval binding");
    require(latest_binding->ticket_id == external_ticket->ticket_id,
            "formal attach composition projection should expose the attached formal ticket");
    require(latest_binding->attached_to_formal_object,
            "formal attach composition approval binding should be attached to the formal composition object");
    require(!latest_binding->attached_to_exact_object,
            "formal attach composition approval binding should not be attached to an exact composition version");
    require(!latest_binding->exact_target,
            "formal attach composition approval binding should stay versionless");
    require(latest_binding->target.same_identity(composition->to_ref()) &&
                !latest_binding->target.has_version(),
            "formal attach composition approval binding should target the versionless composition identity");
    require(latest_binding->approved_version_id.is_nil(),
            "formal attach composition approval binding should not record an approved exact version id");
    require_same_route(latest_binding->lifecycle_route,
                       route,
                       "formal attach composition approval binding reverse lookup");

    auto ticket_subjects =
        require_ok(model.governance_subjects_for_ticket(external_ticket->ticket_id),
                   "formal attach composition ticket reverse lookup failed");
    require(ticket_subjects.size() == 1,
            "formal attach composition ticket reverse lookup should resolve one governance subject");
    require(ticket_subjects.front().formal_object.matches(composition->to_ref()),
            "formal attach composition ticket reverse lookup should resolve the composition subject");
    require(ticket_subjects.front().exact_object.matches_exact(composition_version),
            "formal attach composition ticket reverse lookup should expose the current exact composition version");
    require(ticket_subjects.front().has_attached_ticket(external_ticket->ticket_id),
            "formal attach composition ticket reverse lookup should keep the attached formal ticket");
    require(ticket_subjects.front().latest_binding() != nullptr &&
                ticket_subjects.front().latest_binding()->ticket_id == external_ticket->ticket_id,
            "formal attach composition ticket reverse lookup should expose the formal approval binding");
    require_same_route(ticket_subjects.front().lifecycle_route,
                       route,
                       "formal attach composition ticket reverse lookup route");
}

void assert_composition_approval_supersession_preserves_effective_binding() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo info;
    info.name = "CompositionSupersession";
    info.width = 1920;
    info.height = 1080;
    info.frame_rate = Rational(24, 1);
    info.duration = Rational(72, 1);
    info.lifecycle_route = route;
    auto composition = require_ok(database.create_composition(info),
                                  "composition supersession creation failed");
    const StableId composition_version_id = composition->version().version_id;
    const auto composition_version =
        require_ok(composition->version_ref(composition_version_id),
                   "composition supersession version ref failed");

    const StableId original_ticket =
        require_ok(database.open_composition_ticket(composition->object_id(),
                                                    "composition-supersession-original"),
                   "opening composition supersession original ticket failed");
    require_ok(database.set_approval_ticket_state(original_ticket,
                                                  effects::ApprovalState::Approved),
               "setting composition supersession original ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    const StableId successor_ticket =
        require_ok(database.open_composition_ticket(composition->object_id(),
                                                    "composition-supersession-successor",
                                                    original_ticket),
                   "opening composition supersession successor ticket failed");
    require_ok(database.set_approval_ticket_state(successor_ticket,
                                                  effects::ApprovalState::InReview),
               "setting composition supersession successor ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    require_ok(database.set_approval_ticket_state(original_ticket,
                                                  effects::ApprovalState::Superseded),
               "setting composition superseded ticket state failed");
    require_ok(database.validate(), "composition supersession database validation failed");

    auto manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id()),
                   "composition supersession governance manifest build failed");
    require(manifest.formal_approval_ticket_ids.size() == 2 &&
                contains_id(manifest.formal_approval_ticket_ids, original_ticket) &&
                contains_id(manifest.formal_approval_ticket_ids, successor_ticket),
            "composition supersession manifest should keep both formal tickets");
    require(manifest.approval_state == effects::ApprovalState::InReview,
            "composition supersession manifest should resolve from the unsuperseded successor");
    require(require_ok(database.approval_state_for_composition(composition->object_id()),
                       "composition supersession approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "composition supersession approval state should ignore the later superseded ticket update");
    require(require_ok(database.approval_hub()->state_for_exact(composition_version),
                       "composition supersession approval hub exact-state lookup failed") ==
                effects::ApprovalState::InReview,
            "composition supersession approval hub exact-state should ignore the superseded ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "composition supersession object model validation failed");

    auto formal =
        require_ok(model.composition(composition->object_id()),
                   "composition supersession projection failed");
    require(formal.approval.bindings.size() == 2,
            "composition supersession projection should expose both formal approval bindings");
    require(formal.approval.resolved_state == effects::ApprovalState::InReview,
            "composition supersession projection should resolve from the successor ticket");
    require(formal.approval.latest_binding() != nullptr &&
                formal.approval.latest_binding()->ticket_id == successor_ticket,
            "composition supersession projection should expose the unsuperseded successor as latest");
    require(formal.approval.latest_binding()->supersedes_ticket_id == original_ticket,
            "composition supersession latest binding should point back to the superseded ticket");

    auto original_subjects =
        require_ok(model.governance_subjects_for_ticket(original_ticket),
                   "composition supersession reverse lookup failed");
    require(original_subjects.size() == 1,
            "composition supersession reverse lookup should resolve one governance subject");
    require(original_subjects.front().approval.resolved_state == effects::ApprovalState::InReview,
            "composition supersession reverse lookup should resolve from the unsuperseded successor");
    require(original_subjects.front().latest_binding() != nullptr &&
                original_subjects.front().latest_binding()->ticket_id == successor_ticket,
            "composition supersession reverse lookup should surface the successor as latest");
}

void assert_shot_formal_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    ShotContainerCreateInfo info;
    info.shot_code = "SHOT_ATTACH_0010";
    info.description = "formal attach shot";
    info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(info), "formal attach shot creation failed");
    const StableId shot_container_version_id = shot->version().version_id;
    const auto shot_container_version =
        require_ok(shot->container_version_ref(shot_container_version_id),
                   "formal attach shot container version ref failed");

    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(shot->to_ref(), "external-formal-review"),
                   "creating external formal shot ticket failed");
    require_ok(database.attach_shot_ticket(shot->object_id(), external_ticket->ticket_id),
               "attaching external formal shot ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(external_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting external formal shot ticket state failed");

    require_ok(database.validate(), "formal attach shot database validation failed");

    auto manifest = require_ok(database.build_shot_governance_manifest(shot->object_id()),
                               "formal attach shot governance manifest build failed");
    require(manifest.shot_container_version_id == shot_container_version_id,
            "formal attach shot governance manifest should keep the current container version");
    require(manifest.shot_container_version.matches_exact(shot_container_version),
            "formal attach shot governance manifest should expose the current exact container version");
    require(manifest.formal_approval_ticket_ids.size() == 1 &&
                manifest.formal_approval_ticket_ids.front() == external_ticket->ticket_id,
            "formal attach shot governance manifest should keep the formal ticket");
    require(manifest.exact_version_approval_ticket_ids.empty(),
            "formal attach shot governance manifest should not create exact-version approvals");
    require(manifest.approval_ticket_ids.size() == 1 &&
                manifest.approval_ticket_ids.front() == external_ticket->ticket_id,
            "formal attach shot governance manifest should merge only the formal ticket");
    require(manifest.approval_state == effects::ApprovalState::Approved,
            "formal attach shot governance manifest should resolve from the formal ticket");

    auto exact_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id(),
                                                           shot_container_version_id),
                   "formal attach exact shot governance manifest build failed");
    require(exact_manifest.formal_approval_ticket_ids.size() == 1 &&
                exact_manifest.formal_approval_ticket_ids.front() == external_ticket->ticket_id,
            "formal attach exact shot governance manifest should keep the formal ticket");
    require(exact_manifest.exact_version_approval_ticket_ids.empty(),
            "formal attach exact shot governance manifest should keep exact-version approvals empty");
    require(exact_manifest.approval_state == effects::ApprovalState::Approved,
            "formal attach exact shot governance manifest should still resolve from the formal ticket");

    require(require_ok(database.approval_state_for_shot(shot->object_id()),
                       "formal attach shot approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "formal attach shot approval state should resolve from the formal ticket");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           shot_container_version_id),
                       "formal attach exact shot approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "formal attach exact shot approval state should stay draft without an exact-version ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "formal attach shot object model validation failed");

    auto formal = require_ok(model.shot(shot->object_id()), "formal attach shot projection failed");
    require(formal.shot_container_version.matches_exact(shot_container_version),
            "formal attach shot projection should expose the current exact container version");
    require(formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "formal attach shot projection should expose the formal ticket");
    require(formal.approval.resolved_state == effects::ApprovalState::Approved,
            "formal attach shot projection should resolve from the formal ticket");
    require(formal.approval.bindings.size() == 1,
            "formal attach shot projection should expose a single approval binding");

    const auto* latest_binding = formal.approval.latest_binding();
    require(latest_binding != nullptr,
            "formal attach shot projection should expose the latest approval binding");
    require(latest_binding->ticket_id == external_ticket->ticket_id,
            "formal attach shot projection should expose the attached formal ticket");
    require(latest_binding->attached_to_formal_object,
            "formal attach shot approval binding should be attached to the formal shot object");
    require(!latest_binding->attached_to_exact_object,
            "formal attach shot approval binding should not be attached to an exact shot container version");
    require(!latest_binding->exact_target,
            "formal attach shot approval binding should stay versionless");
    require(latest_binding->target.same_identity(shot->to_ref()) &&
                !latest_binding->target.has_version(),
            "formal attach shot approval binding should target the versionless shot identity");
    require(latest_binding->approved_version_id.is_nil(),
            "formal attach shot approval binding should not record an approved exact version id");
    require_same_route(latest_binding->lifecycle_route,
                       route,
                       "formal attach shot approval binding reverse lookup");

    auto ticket_subjects =
        require_ok(model.governance_subjects_for_ticket(external_ticket->ticket_id),
                   "formal attach shot ticket reverse lookup failed");
    require(ticket_subjects.size() == 1,
            "formal attach shot ticket reverse lookup should resolve one governance subject");
    require(ticket_subjects.front().formal_object.matches(shot->to_ref()),
            "formal attach shot ticket reverse lookup should resolve the shot subject");
    require(ticket_subjects.front().exact_object.matches_exact(shot_container_version),
            "formal attach shot ticket reverse lookup should expose the current exact shot container version");
    require(ticket_subjects.front().has_attached_ticket(external_ticket->ticket_id),
            "formal attach shot ticket reverse lookup should keep the attached formal ticket");
    require(ticket_subjects.front().latest_binding() != nullptr &&
                ticket_subjects.front().latest_binding()->ticket_id == external_ticket->ticket_id,
            "formal attach shot ticket reverse lookup should expose the formal approval binding");
    require_same_route(ticket_subjects.front().lifecycle_route,
                       route,
                       "formal attach shot ticket reverse lookup route");
}

void assert_approval_attach_rejects_target_mismatch() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "ApprovalAttachMismatchComp";
    composition_info.width = 1920;
    composition_info.height = 1080;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(96, 1);
    composition_info.lifecycle_route = route;
    auto composition =
        require_ok(database.create_composition(composition_info),
                   "approval attach mismatch composition creation failed");
    const StableId archived_composition_version_id = composition->version().version_id;
    const auto archived_composition_version =
        require_ok(composition->version_ref(archived_composition_version_id),
                   "approval attach mismatch archived composition version ref failed");
    require_ok(composition->fork_version("approval-attach-mismatch-live"),
               "approval attach mismatch composition fork failed");
    const StableId current_composition_version_id = composition->version().version_id;
    const auto current_composition_version =
        require_ok(composition->version_ref(current_composition_version_id),
                   "approval attach mismatch current composition version ref failed");

    CompositionAssetCreateInfo nested_child_info;
    nested_child_info.name = "ApprovalAttachMismatchChild";
    nested_child_info.width = 1280;
    nested_child_info.height = 720;
    nested_child_info.frame_rate = Rational(24, 1);
    nested_child_info.duration = Rational(48, 1);
    nested_child_info.lifecycle_route = route;
    auto nested_child =
        require_ok(database.create_composition(nested_child_info),
                   "approval attach mismatch nested child composition creation failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_ATTACH_MISMATCH_0010";
    shot_info.description = "approval attach mismatch shot";
    shot_info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "approval attach mismatch shot creation failed");

    ShotVersionCreateInfo primary_version_info;
    primary_version_info.composition = current_composition_version;
    primary_version_info.label = "primary";
    const StableId primary_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), primary_version_info),
                   "approval attach mismatch primary shot version append failed");

    const StableId archived_shot_container_version_id = shot->version().version_id;
    const auto archived_shot_container_version =
        require_ok(shot->container_version_ref(archived_shot_container_version_id),
                   "approval attach mismatch archived shot container version ref failed");
    require_ok(shot->fork_version("approval-attach-mismatch-live"),
               "approval attach mismatch shot fork failed");
    const StableId current_shot_container_version_id = shot->version().version_id;
    const auto current_shot_container_version =
        require_ok(shot->container_version_ref(current_shot_container_version_id),
                   "approval attach mismatch current shot container version ref failed");

    ShotVersionCreateInfo sibling_version_info;
    sibling_version_info.composition = current_composition_version;
    sibling_version_info.label = "sibling";
    const StableId sibling_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), sibling_version_info),
                   "approval attach mismatch sibling shot version append failed");
    const auto sibling_shot_version =
        require_ok(shot->version_ref(sibling_shot_version_id),
                   "approval attach mismatch sibling shot version ref failed");

    const auto formal_composition_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(current_composition_version,
                                                          "formal-composition-mismatch"),
                   "creating formal composition mismatch ticket failed");
    auto attach_formal_composition_status =
        database.attach_composition_ticket(composition->object_id(),
                                           formal_composition_mismatch_ticket->ticket_id);
    require(!attach_formal_composition_status.ok(),
            "formal composition attach should reject an exact-version ticket target");
    require_error(attach_formal_composition_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "formal composition attach target mismatch");

    const auto exact_composition_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(archived_composition_version,
                                                          "exact-composition-mismatch"),
                   "creating exact composition mismatch ticket failed");
    auto attach_exact_composition_status =
        database.attach_composition_version_ticket(composition->object_id(),
                                                   current_composition_version_id,
                                                   exact_composition_mismatch_ticket->ticket_id);
    require(!attach_exact_composition_status.ok(),
            "exact composition attach should reject a ticket for another composition version");
    require_error(attach_exact_composition_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "exact composition attach target mismatch");

    const auto formal_shot_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(current_shot_container_version,
                                                          "formal-shot-mismatch"),
                   "creating formal shot mismatch ticket failed");
    auto attach_formal_shot_status =
        database.attach_shot_ticket(shot->object_id(), formal_shot_mismatch_ticket->ticket_id);
    require(!attach_formal_shot_status.ok(),
            "formal shot attach should reject an exact-version ticket target");
    require_error(attach_formal_shot_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "formal shot attach target mismatch");

    const auto exact_shot_container_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(archived_shot_container_version,
                                                          "exact-shot-container-mismatch"),
                   "creating exact shot container mismatch ticket failed");
    auto attach_exact_shot_container_status =
        database.attach_shot_container_version_ticket(shot->object_id(),
                                                      current_shot_container_version_id,
                                                      exact_shot_container_mismatch_ticket->ticket_id);
    require(!attach_exact_shot_container_status.ok(),
            "exact shot-container attach should reject a ticket for another container version");
    require_error(attach_exact_shot_container_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "exact shot-container attach target mismatch");

    const auto exact_shot_version_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(sibling_shot_version,
                                                          "exact-shot-version-mismatch"),
                   "creating exact shot version mismatch ticket failed");
    auto attach_exact_shot_version_status =
        database.attach_shot_version_ticket(shot->object_id(),
                                            primary_shot_version_id,
                                            exact_shot_version_mismatch_ticket->ticket_id);
    require(!attach_exact_shot_version_status.ok(),
            "exact shot-version attach should reject a ticket for another shot version");
    require_error(attach_exact_shot_version_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "exact shot-version attach target mismatch");

    SequenceRoundtripBinding roundtrip_binding;
    roundtrip_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                StableId::generate(),
                                "hola.sequence.Asset",
                                "hola.sequence.asset");
    roundtrip_binding.mode = SequenceRoundtripMode::Bidirectional;
    roundtrip_binding.time_map = make_time_map();
    roundtrip_binding.imported_version_id = StableId::generate();
    roundtrip_binding.exported_version_id = StableId::generate();
    const StableId roundtrip_binding_id = roundtrip_binding.binding_id;
    require_ok(database.bind_sequence_roundtrip(composition->object_id(), roundtrip_binding),
               "approval attach mismatch roundtrip binding failed");

    NestedCompositionLink nested_link;
    nested_link.composition =
        nested_child->to_ref().with_version(nested_child->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(composition->object_id(), nested_link),
               "approval attach mismatch nested binding failed");

    const auto formal_roundtrip_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(current_composition_version,
                                                          "formal-roundtrip-mismatch"),
                   "creating formal roundtrip mismatch ticket failed");
    auto attach_formal_roundtrip_status =
        database.attach_sequence_roundtrip_ticket(roundtrip_binding_id,
                                                  formal_roundtrip_mismatch_ticket->ticket_id);
    require(!attach_formal_roundtrip_status.ok(),
            "formal roundtrip attach should reject a non-roundtrip target");
    require_error(attach_formal_roundtrip_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "formal roundtrip attach target mismatch");

    const auto exact_roundtrip_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(
                       make_roundtrip_ref(roundtrip_binding_id, archived_composition_version_id),
                       "exact-roundtrip-mismatch"),
                   "creating exact roundtrip mismatch ticket failed");
    auto attach_exact_roundtrip_status =
        database.attach_sequence_roundtrip_version_ticket(roundtrip_binding_id,
                                                          current_composition_version_id,
                                                          exact_roundtrip_mismatch_ticket->ticket_id);
    require(!attach_exact_roundtrip_status.ok(),
            "exact roundtrip attach should reject a ticket for another composition version");
    require_error(attach_exact_roundtrip_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "exact roundtrip attach target mismatch");

    const auto formal_nested_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(current_composition_version,
                                                          "formal-nested-mismatch"),
                   "creating formal nested mismatch ticket failed");
    auto attach_formal_nested_status =
        database.attach_nested_composition_ticket(nested_link_id,
                                                  formal_nested_mismatch_ticket->ticket_id);
    require(!attach_formal_nested_status.ok(),
            "formal nested attach should reject a non-nested target");
    require_error(attach_formal_nested_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "formal nested attach target mismatch");

    const auto exact_nested_mismatch_ticket =
        require_ok(database.approval_hub()->create_ticket(
                       make_nested_ref(nested_link_id, archived_composition_version_id),
                       "exact-nested-mismatch"),
                   "creating exact nested mismatch ticket failed");
    auto attach_exact_nested_status =
        database.attach_nested_composition_version_ticket(nested_link_id,
                                                          current_composition_version_id,
                                                          exact_nested_mismatch_ticket->ticket_id);
    require(!attach_exact_nested_status.ok(),
            "exact nested attach should reject a ticket for another composition version");
    require_error(attach_exact_nested_status.error(),
                  StatusCode::FailedPrecondition,
                  "approval ticket target does not match the requested compositing object",
                  "exact nested attach target mismatch");

    require(composition->approval_ticket_ids().empty(),
            "rejected formal composition attach should not mutate the composition approval list");
    require(require_ok(composition->approval_ticket_ids_for_version(current_composition_version_id),
                       "reading exact composition approval list after rejected attach failed")
                .empty(),
            "rejected exact composition attach should not mutate the version approval list");
    require(shot->approval_ticket_ids().empty(),
            "rejected formal shot attach should not mutate the shot approval list");
    require(require_ok(shot->approval_ticket_ids_for_container_version(
                           current_shot_container_version_id),
                       "reading exact shot-container approval list after rejected attach failed")
                .empty(),
            "rejected exact shot-container attach should not mutate the container-version approval list");
    const auto* primary_entry = shot->find_version(primary_shot_version_id);
    require(primary_entry != nullptr,
            "primary shot version should exist after rejected exact shot-version attach");
    require(primary_entry->approval_ticket_ids.empty(),
            "rejected exact shot-version attach should not mutate the shot-version approval list");
    require(require_ok(database.approval_state_for_sequence_roundtrip(roundtrip_binding_id),
                       "reading roundtrip formal approval state after rejected attach failed") ==
                effects::ApprovalState::Draft,
            "rejected roundtrip attaches should not surface a formal approval state");
    require(require_ok(database.approval_state_for_sequence_roundtrip_version(
                           roundtrip_binding_id,
                           current_composition_version_id),
                       "reading roundtrip exact approval state after rejected attach failed") ==
                effects::ApprovalState::Draft,
            "rejected roundtrip attaches should not surface an exact approval state");
    require(require_ok(database.approval_state_for_nested_composition(nested_link_id),
                       "reading nested formal approval state after rejected attach failed") ==
                effects::ApprovalState::Draft,
            "rejected nested attaches should not surface a formal approval state");
    require(require_ok(database.approval_state_for_nested_composition_version(
                           nested_link_id,
                           current_composition_version_id),
                       "reading nested exact approval state after rejected attach failed") ==
                effects::ApprovalState::Draft,
            "rejected nested attaches should not surface an exact approval state");

    // Rejected attach attempts intentionally leave the caller-created mismatch tickets unattached.
    // Clear them before validate() so discovery-backed orphan checks stay focused on live bindings.
    database.approval_hub()->clear();
    require_ok(database.validate(), "approval attach mismatch database validation failed");
}

void assert_current_shot_container_exact_version_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    ShotContainerCreateInfo info;
    info.shot_code = "SHOT_CURRENT_ATTACH_0010";
    info.description = "current external attach shot";
    info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(info),
                           "current external attach shot creation failed");

    const StableId shot_container_version_id = shot->version().version_id;
    const auto shot_container_version =
        require_ok(shot->container_version_ref(shot_container_version_id),
                   "current external attach shot container version ref failed");

    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(shot_container_version,
                                                          "current-external-review"),
                   "creating current external shot container version ticket failed");
    require_ok(database.attach_shot_container_version_ticket(shot->object_id(),
                                                             shot_container_version_id,
                                                             external_ticket->ticket_id),
               "attaching current external shot container version ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(external_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting current external shot container version ticket state failed");

    require_ok(database.validate(), "current external attach database validation failed");

    auto manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id()),
                   "current external attach shot governance manifest build failed");
    require(manifest.shot_container_version_id == shot_container_version_id,
            "current external attach shot manifest should keep the current container version");
    require(manifest.shot_container_version.matches_exact(shot_container_version),
            "current external attach shot manifest should expose the current exact container version");
    require(manifest.formal_approval_ticket_ids.empty(),
            "current external attach shot manifest should not create a shot-level approval");
    require(manifest.exact_version_approval_ticket_ids.size() == 1 &&
                manifest.exact_version_approval_ticket_ids.front() == external_ticket->ticket_id,
            "current external attach shot manifest should expose the current exact container-version ticket");
    require(manifest.approval_ticket_ids.size() == 1 &&
                manifest.approval_ticket_ids.front() == external_ticket->ticket_id,
            "current external attach shot manifest should merge only the current exact container-version ticket");
    require(manifest.approval_state == effects::ApprovalState::Approved,
            "current external attach shot manifest should resolve the current exact container-version ticket state");

    auto exact_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id(),
                                                           shot_container_version_id),
                   "current exact attach shot governance manifest build failed");
    require(exact_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                exact_manifest.exact_version_approval_ticket_ids.front() ==
                    external_ticket->ticket_id,
            "current exact attach shot manifest should keep the current exact container-version ticket");
    require(exact_manifest.approval_state == effects::ApprovalState::Approved,
            "current exact attach shot manifest should resolve the current exact container-version ticket state");

    require(require_ok(database.approval_state_for_shot(shot->object_id()),
                       "current external attach shot approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "current external attach shot approval state should stay draft without a shot-level ticket");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           shot_container_version_id),
                       "current external attach shot container version approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current external attach shot container version approval state should reflect the external exact-version ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "current external attach shot object model validation failed");

    auto formal =
        require_ok(model.shot(shot->object_id()),
                   "current external attach shot projection failed");
    require(formal.shot_container_version.matches_exact(shot_container_version),
            "current external attach shot projection should expose the current exact container version");
    require(formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "current external attach shot projection should contain the external exact-version ticket");
    require(formal.approval.resolved_state == effects::ApprovalState::Approved,
            "current external attach shot projection should resolve the external exact-version ticket state");
    require(formal.approval.bindings.size() == 1,
            "current external attach shot projection should expose one exact-version approval binding");

    const auto* latest_binding = formal.approval.latest_binding();
    require(latest_binding != nullptr,
            "current external attach shot projection should expose the latest approval binding");
    require(latest_binding->ticket_id == external_ticket->ticket_id,
            "current external attach shot projection should expose the attached external ticket");
    require(latest_binding->attached_to_exact_object,
            "current external attach shot approval binding should be attached to the current exact container version");
    require(!latest_binding->attached_to_formal_object,
            "current external attach shot approval binding should not be attached to the formal shot object");
    require(latest_binding->exact_target,
            "current external attach shot approval binding should target an exact version");
    require(latest_binding->target.matches_exact(shot_container_version),
            "current external attach shot approval binding should target the current exact container version");
    require(latest_binding->approved_version_id == shot_container_version_id,
            "current external attach shot approval binding should record the current container version id");
    require_same_route(latest_binding->lifecycle_route,
                       route,
                       "current external attach shot approval binding reverse lookup");
}

void assert_current_composition_exact_version_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo info;
    info.name = "CurrentApprovalComp";
    info.width = 1920;
    info.height = 1080;
    info.frame_rate = Rational(24, 1);
    info.duration = Rational(72, 1);
    info.lifecycle_route = route;
    auto composition = require_ok(database.create_composition(info),
                                  "current external attach composition creation failed");

    const StableId composition_version_id = composition->version().version_id;
    const auto composition_version =
        require_ok(composition->version_ref(composition_version_id),
                   "current external attach composition version ref failed");

    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(composition_version,
                                                          "current-external-review"),
                   "creating current external composition version ticket failed");
    require_ok(database.attach_composition_version_ticket(composition->object_id(),
                                                          composition_version_id,
                                                          external_ticket->ticket_id),
               "attaching current external composition version ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(external_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting current external composition version ticket state failed");

    require_ok(database.validate(), "current external attach composition database validation failed");

    auto manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id()),
                   "current external attach composition governance manifest build failed");
    require(manifest.formal_approval_ticket_ids.empty(),
            "current external attach composition manifest should not create a formal approval");
    require(manifest.exact_version_approval_ticket_ids.size() == 1 &&
                manifest.exact_version_approval_ticket_ids.front() == external_ticket->ticket_id,
            "current external attach composition manifest should expose the current exact-version ticket");
    require(manifest.approval_ticket_ids.size() == 1 &&
                manifest.approval_ticket_ids.front() == external_ticket->ticket_id,
            "current external attach composition manifest should merge only the current exact-version ticket");
    require(manifest.approval_state == effects::ApprovalState::Approved,
            "current external attach composition manifest should resolve the current exact-version ticket state");

    auto exact_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id(),
                                                                  composition_version_id),
                   "current exact attach composition governance manifest build failed");
    require(exact_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                exact_manifest.exact_version_approval_ticket_ids.front() ==
                    external_ticket->ticket_id,
            "current exact attach composition manifest should keep the current exact-version ticket");
    require(exact_manifest.approval_state == effects::ApprovalState::Approved,
            "current exact attach composition manifest should resolve the current exact-version ticket state");

    require(require_ok(database.approval_state_for_composition(composition->object_id()),
                       "current external attach composition approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "current external attach composition approval state should stay draft without a formal ticket");
    require(require_ok(database.approval_state_for_composition_version(
                           composition->object_id(),
                           composition_version_id),
                       "current external attach composition version approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current external attach composition version approval state should reflect the external exact-version ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "current external attach composition object model validation failed");

    auto formal =
        require_ok(model.composition(composition->object_id()),
                   "current external attach composition projection failed");
    require(formal.composition_version.matches_exact(composition_version),
            "current external attach composition projection should expose the current exact version");
    require(formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "current external attach composition projection should contain the external exact-version ticket");
    require(formal.approval.resolved_state == effects::ApprovalState::Approved,
            "current external attach composition projection should resolve the external exact-version ticket state");
    require(formal.approval.bindings.size() == 1,
            "current external attach composition projection should expose one exact-version approval binding");

    const auto* latest_binding = formal.approval.latest_binding();
    require(latest_binding != nullptr,
            "current external attach composition projection should expose the latest approval binding");
    require(latest_binding->ticket_id == external_ticket->ticket_id,
            "current external attach composition projection should expose the attached external ticket");
    require(latest_binding->attached_to_exact_object,
            "current external attach composition approval binding should be attached to the current exact version");
    require(!latest_binding->attached_to_formal_object,
            "current external attach composition approval binding should not be attached to the formal composition object");
    require(latest_binding->exact_target,
            "current external attach composition approval binding should target an exact version");
    require(latest_binding->target.matches_exact(composition_version),
            "current external attach composition approval binding should target the current exact version");
    require(latest_binding->approved_version_id == composition_version_id,
            "current external attach composition approval binding should record the current composition version id");
    require_same_route(latest_binding->lifecycle_route,
                       route,
                       "current external attach composition approval binding reverse lookup");
}

void assert_current_composition_governance_manifest_exact_version_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo info;
    info.name = "CurrentGovernanceApprovalComp";
    info.width = 1920;
    info.height = 1080;
    info.frame_rate = Rational(24, 1);
    info.duration = Rational(72, 1);
    info.lifecycle_route = archived_route;
    auto composition = require_ok(database.create_composition(info),
                                  "current composition governance creation failed");

    const StableId archived_version_id = composition->version().version_id;
    const auto archived_version =
        require_ok(composition->version_ref(archived_version_id),
                   "current composition governance archived version ref failed");

    require_ok(composition->fork_version("current-composition-governance-live"),
               "forking current composition governance composition failed");
    composition->set_lifecycle_route(current_route);

    const StableId current_version_id = composition->version().version_id;
    const auto current_version =
        require_ok(composition->version_ref(current_version_id),
                   "current composition governance current version ref failed");

    const StableId composition_ticket =
        require_ok(database.open_composition_ticket(composition->object_id(), "formal-review"),
                   "opening current composition governance formal ticket failed");
    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(current_version,
                                                          "current-external-review"),
                   "creating current composition governance exact ticket failed");
    require_ok(database.attach_composition_version_ticket(composition->object_id(),
                                                          current_version_id,
                                                          external_ticket->ticket_id),
               "attaching current composition governance exact ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(composition_ticket,
                                                         effects::ApprovalState::InReview),
               "setting current composition governance formal ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(external_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting current composition governance exact ticket state failed");

    require_ok(database.validate(), "current composition governance database validation failed");

    auto archived_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id(),
                                                                  archived_version_id),
                   "archived current composition governance manifest build failed");
    require(archived_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_manifest.formal_approval_ticket_ids.front() == composition_ticket,
            "archived current composition governance manifest should keep the formal ticket");
    require(archived_manifest.exact_version_approval_ticket_ids.empty(),
            "archived current composition governance manifest should exclude the current exact-version ticket");
    require(archived_manifest.approval_ticket_ids.size() == 1 &&
                archived_manifest.approval_ticket_ids.front() == composition_ticket,
            "archived current composition governance manifest should merge only the formal ticket");
    require(archived_manifest.approval_state == effects::ApprovalState::InReview,
            "archived current composition governance manifest should resolve from the formal ticket");

    auto current_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id()),
                   "current composition governance manifest build failed");
    require(current_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_manifest.formal_approval_ticket_ids.front() == composition_ticket,
            "current composition governance manifest should keep the formal ticket");
    require(current_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                current_manifest.exact_version_approval_ticket_ids.front() ==
                    external_ticket->ticket_id,
            "current composition governance manifest should keep the current exact-version ticket");
    require(current_manifest.approval_ticket_ids.size() == 2 &&
                current_manifest.approval_ticket_ids.front() == composition_ticket &&
                current_manifest.approval_ticket_ids.back() == external_ticket->ticket_id,
            "current composition governance manifest should merge formal and current exact-version tickets");
    require(current_manifest.approval_state == effects::ApprovalState::Approved,
            "current composition governance manifest should resolve from the current exact-version ticket");

    auto explicit_current_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id(),
                                                                  current_version_id),
                   "explicit current composition governance manifest build failed");
    require(explicit_current_manifest.formal_approval_ticket_ids.size() == 1 &&
                explicit_current_manifest.formal_approval_ticket_ids.front() ==
                    composition_ticket,
            "explicit current composition governance manifest should keep the formal ticket");
    require(explicit_current_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                explicit_current_manifest.exact_version_approval_ticket_ids.front() ==
                    external_ticket->ticket_id,
            "explicit current composition governance manifest should keep the current exact-version ticket");
    require(explicit_current_manifest.approval_state == effects::ApprovalState::Approved,
            "explicit current composition governance manifest should resolve from the current exact-version ticket");

    require(require_ok(database.approval_state_for_composition(composition->object_id()),
                       "current composition governance formal approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "current composition governance formal approval state should stay formal-only");
    require(require_ok(database.approval_state_for_composition_version(
                           composition->object_id(),
                           archived_version_id),
                       "archived current composition governance exact approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "archived current composition governance exact approval state should ignore the current exact-version ticket");
    require(require_ok(database.approval_state_for_composition_version(
                           composition->object_id(),
                           current_version_id),
                       "current composition governance exact approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current composition governance exact approval state should reflect the current exact-version ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "current composition governance object model validation failed");

    auto archived_formal =
        require_ok(model.composition(composition->object_id(), archived_version_id),
                   "archived current composition governance projection failed");
    require(archived_formal.composition_version.matches_exact(archived_version),
            "archived current composition governance projection should expose the archived exact version");
    require(archived_formal.approval.has_attached_ticket(composition_ticket),
            "archived current composition governance projection should keep the formal ticket");
    require(!archived_formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "archived current composition governance projection should exclude the current exact-version ticket");
    require(archived_formal.approval.resolved_state == effects::ApprovalState::InReview,
            "archived current composition governance projection should resolve from the formal ticket");

    auto current_formal =
        require_ok(model.composition(composition->object_id()),
                   "current composition governance projection failed");
    require(current_formal.composition_version.matches_exact(current_version),
            "current composition governance projection should expose the current exact version");
    require(current_formal.approval.has_attached_ticket(composition_ticket),
            "current composition governance projection should keep the formal ticket");
    require(current_formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "current composition governance projection should contain the current exact-version ticket");
    require(current_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "current composition governance projection should resolve from the current exact-version ticket");
    require(current_formal.approval.bindings.size() == 2,
            "current composition governance projection should expose both formal and exact-version approval bindings");

    const auto* current_latest_binding = current_formal.approval.latest_binding();
    require(current_latest_binding != nullptr,
            "current composition governance projection should expose the latest approval binding");
    require(current_latest_binding->ticket_id == external_ticket->ticket_id,
            "current composition governance projection should expose the current exact-version ticket");
    require(current_latest_binding->attached_to_exact_object,
            "current composition governance approval binding should be attached to the current exact version");
    require(!current_latest_binding->attached_to_formal_object,
            "current composition governance approval binding should not be attached to the formal composition object");
    require(current_latest_binding->exact_target,
            "current composition governance approval binding should target an exact version");
    require(current_latest_binding->target.matches_exact(current_version),
            "current composition governance approval binding should target the current exact version");
    require(current_latest_binding->approved_version_id == current_version_id,
            "current composition governance approval binding should record the current version id");
    require_same_route(current_latest_binding->lifecycle_route,
                       current_route,
                       "current composition governance approval binding reverse lookup");

    auto explicit_current_formal =
        require_ok(model.composition(composition->object_id(), current_version_id),
                   "explicit current composition governance projection failed");
    require(explicit_current_formal.approval.has_attached_ticket(composition_ticket),
            "explicit current composition governance projection should keep the formal ticket");
    require(explicit_current_formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "explicit current composition governance projection should keep the current exact-version ticket");
    require(explicit_current_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "explicit current composition governance projection should resolve from the current exact-version ticket");
}

void assert_archived_shot_container_exact_version_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const StableId archived_timeline_id = StableId::generate();
    const StableId current_timeline_id = StableId::generate();
    const StableId archived_history_id = StableId::generate();
    const StableId current_history_id = StableId::generate();
    const StableId archived_delivery_id = StableId::generate();
    const StableId current_delivery_id = StableId::generate();

    const auto archived_route = make_route(project_id,
                                           archived_timeline_id,
                                           archived_history_id,
                                           archived_delivery_id);
    const auto current_route = make_route(project_id,
                                          current_timeline_id,
                                          current_history_id,
                                          current_delivery_id);

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    ShotContainerCreateInfo info;
    info.shot_code = "SHOT_ARCH_ATTACH_0010";
    info.description = "archived external attach shot";
    info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(info),
                           "archived external attach shot creation failed");

    const StableId archived_container_version_id = shot->version().version_id;
    const auto archived_container_version =
        require_ok(shot->container_version_ref(archived_container_version_id),
                   "archived external attach shot container version ref failed");

    require_ok(shot->fork_version("archived-shot-external-attach-live"),
               "forking archived external attach shot failed");
    shot->set_description("current external attach shot");
    shot->set_lifecycle_route(current_route);

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "formal-review"),
                   "opening archived external attach shot-level approval ticket failed");
    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(archived_container_version,
                                                          "archived-external-review"),
                   "creating archived external shot container version ticket failed");
    require_ok(database.attach_shot_container_version_ticket(shot->object_id(),
                                                             archived_container_version_id,
                                                             external_ticket->ticket_id),
               "attaching archived external shot container version ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(shot_ticket,
                                                         effects::ApprovalState::InReview),
               "setting archived external attach shot-level approval ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(external_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting archived external shot container version ticket state failed");

    require_ok(database.validate(), "archived external attach database validation failed");

    auto archived_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id(),
                                                           archived_container_version_id),
                   "archived external attach shot governance manifest build failed");
    require(archived_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_manifest.formal_approval_ticket_ids.front() == shot_ticket,
            "archived external attach shot manifest should expose the shot-level ticket separately");
    require(archived_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_manifest.exact_version_approval_ticket_ids.front() ==
                    external_ticket->ticket_id,
            "archived external attach shot manifest should expose the archived exact container-version ticket separately");
    require(archived_manifest.approval_ticket_ids.size() == 2 &&
                archived_manifest.approval_ticket_ids.front() == shot_ticket &&
                archived_manifest.approval_ticket_ids.back() == external_ticket->ticket_id,
            "archived external attach shot manifest should expose a merged approval ticket list");
    require(archived_manifest.approval_state == effects::ApprovalState::Approved,
            "archived external attach shot manifest should resolve the external exact-version ticket state");

    auto current_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id()),
                   "current external attach shot governance manifest build failed");
    require(current_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_manifest.formal_approval_ticket_ids.front() == shot_ticket,
            "current external attach shot manifest should keep the shot-level ticket");
    require(current_manifest.exact_version_approval_ticket_ids.empty(),
            "current external attach shot manifest should exclude archived exact container-version tickets");
    require(current_manifest.approval_ticket_ids.size() == 1 &&
                current_manifest.approval_ticket_ids.front() == shot_ticket,
            "current external attach shot manifest should merge only the shot-level ticket");
    require(current_manifest.approval_state == effects::ApprovalState::InReview,
            "current external attach shot manifest should resolve from the shot-level ticket only");

    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           archived_container_version_id),
                       "archived external attach shot container version approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "archived external attach shot container version approval state should reflect the external exact-version ticket");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           shot->version().version_id),
                       "current external attach shot container version approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "current external attach shot container version approval state should ignore archived exact-version tickets");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "archived external attach shot object model validation failed");

    auto archived_formal =
        require_ok(model.shot(shot->object_id(), archived_container_version_id),
                   "archived external attach shot projection failed");
    require(archived_formal.shot_container_version.matches_exact(archived_container_version),
            "archived external attach shot projection should expose the archived exact container version");
    require(archived_formal.approval.has_attached_ticket(shot_ticket),
            "archived external attach shot projection should contain the shot-level ticket");
    require(archived_formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "archived external attach shot projection should contain the external exact-version ticket");
    require(archived_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "archived external attach shot projection should resolve the external exact-version ticket state");
    require(archived_formal.approval.bindings.size() == 2,
            "archived external attach shot projection should expose both formal and exact-version approval bindings");

    const auto* archived_latest_binding = archived_formal.approval.latest_binding();
    require(archived_latest_binding != nullptr,
            "archived external attach shot projection should expose the latest approval binding");
    require(archived_latest_binding->ticket_id == external_ticket->ticket_id,
            "archived external attach shot projection should expose the attached external ticket");
    require(archived_latest_binding->attached_to_exact_object,
            "archived external attach shot approval binding should be attached to the archived exact container version");
    require(!archived_latest_binding->attached_to_formal_object,
            "archived external attach shot approval binding should not be attached to the formal shot object");
    require(archived_latest_binding->exact_target,
            "archived external attach shot approval binding should target an exact version");
    require(archived_latest_binding->target.matches_exact(archived_container_version),
            "archived external attach shot approval binding should target the archived exact container version");
    require(archived_latest_binding->approved_version_id == archived_container_version_id,
            "archived external attach shot approval binding should record the archived container version id");
    require_same_route(archived_latest_binding->lifecycle_route,
                       archived_route,
                       "archived external attach shot approval binding reverse lookup");

    auto current_formal =
        require_ok(model.shot(shot->object_id()),
                   "current shot projection after archived external attach failed");
    require(current_formal.approval.has_attached_ticket(shot_ticket),
            "current shot projection should keep the shot-level ticket");
    require(!current_formal.approval.has_attached_ticket(external_ticket->ticket_id),
            "current shot projection should not inherit the archived exact-version ticket");
    require(current_formal.approval.resolved_state == effects::ApprovalState::InReview,
            "current shot projection should resolve from the shot-level ticket");
}

void assert_shot_delivery_manifest_ignores_selected_composition_approvals() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "DeliveryAuthorityComp";
    composition_info.width = 1920;
    composition_info.height = 1080;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(72, 1);
    composition_info.lifecycle_route = route;
    auto composition = require_ok(database.create_composition(composition_info),
                                  "delivery authority composition creation failed");
    const StableId composition_version_id = composition->version().version_id;
    const auto composition_version =
        require_ok(composition->version_ref(composition_version_id),
                   "delivery authority composition version ref failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_DEL_0020";
    shot_info.description = "delivery authority composition precedence";
    shot_info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "delivery authority shot creation failed");

    ShotVersionCreateInfo current_version_info;
    current_version_info.composition = composition_version;
    current_version_info.label = "delivery-authority-current";
    const StableId current_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                current_version_info),
                   "delivery authority current shot version append failed");

    ShotVersionCreateInfo delivery_version_info;
    delivery_version_info.composition = composition_version;
    delivery_version_info.parent_version_id = current_version_id;
    delivery_version_info.label = "delivery-authority-delivery";
    const StableId delivery_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                delivery_version_info),
                   "delivery authority delivery shot version append failed");

    ShotVersionCreateInfo sibling_version_info;
    sibling_version_info.composition = composition_version;
    sibling_version_info.parent_version_id = current_version_id;
    sibling_version_info.label = "delivery-authority-sibling";
    const StableId sibling_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                sibling_version_info),
                   "delivery authority sibling shot version append failed");

    require_ok(shot->set_current_version(current_version_id),
               "setting delivery authority current version failed");
    require_ok(shot->set_delivery_version(delivery_version_id),
               "setting delivery authority delivery version failed");
    require_ok(shot->mark_version_published(current_version_id, true),
               "marking delivery authority current shot version published failed");
    require_ok(shot->mark_version_published(delivery_version_id, true),
               "marking delivery authority delivery shot version published failed");

    const StableId current_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     current_version_id,
                                                     "current-review"),
                   "opening delivery authority current shot-version ticket failed");
    const StableId delivery_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     delivery_version_id,
                                                     "delivery-review"),
                   "opening delivery authority delivery shot-version ticket failed");
    const StableId sibling_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     sibling_version_id,
                                                     "sibling-review"),
                   "opening delivery authority sibling shot-version ticket failed");
    const StableId composition_ticket =
        require_ok(database.open_composition_ticket(composition->object_id(),
                                                    "composition-review"),
                   "opening delivery authority composition ticket failed");
    const StableId composition_version_ticket =
        require_ok(database.open_composition_version_ticket(composition->object_id(),
                                                            composition_version_id,
                                                            "exact-review"),
                   "opening delivery authority composition-version ticket failed");

    require_ok(database.approval_hub()->set_ticket_state(current_version_ticket,
                                                         effects::ApprovalState::InReview),
               "setting delivery authority current shot-version ticket state failed");
    require_ok(database.approval_hub()->set_ticket_state(delivery_version_ticket,
                                                         effects::ApprovalState::Approved),
               "setting delivery authority delivery shot-version ticket state failed");
    require_ok(database.approval_hub()->set_ticket_state(sibling_version_ticket,
                                                         effects::ApprovalState::Rejected),
               "setting delivery authority sibling shot-version ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(composition_ticket,
                                                         effects::ApprovalState::InReview),
               "setting delivery authority composition ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(composition_version_ticket,
                                                         effects::ApprovalState::Rejected),
               "setting delivery authority composition-version ticket state failed");

    const auto current_version_ticket_record =
        database.approval_hub()->find_ticket(current_version_ticket);
    const auto delivery_version_ticket_record =
        database.approval_hub()->find_ticket(delivery_version_ticket);
    const auto sibling_version_ticket_record =
        database.approval_hub()->find_ticket(sibling_version_ticket);
    const auto composition_ticket_record =
        database.approval_hub()->find_ticket(composition_ticket);
    const auto composition_version_ticket_record =
        database.approval_hub()->find_ticket(composition_version_ticket);
    require(current_version_ticket_record != nullptr,
            "delivery authority current shot-version ticket record should exist");
    require(delivery_version_ticket_record != nullptr,
            "delivery authority delivery shot-version ticket record should exist");
    require(sibling_version_ticket_record != nullptr,
            "delivery authority sibling shot-version ticket record should exist");
    require(composition_ticket_record != nullptr,
            "delivery authority composition ticket record should exist");
    require(composition_version_ticket_record != nullptr,
            "delivery authority composition-version ticket record should exist");
    require(delivery_version_ticket_record->updated_at < composition_ticket_record->updated_at,
            "delivery authority composition-level ticket should update after the delivery shot-version ticket");
    require(composition_ticket_record->updated_at <
                composition_version_ticket_record->updated_at,
            "delivery authority exact composition-version ticket should update after the composition-level ticket");

    require_ok(database.validate(), "delivery authority database validation failed");

    auto composition_manifest =
        require_ok(database.build_composition_governance_manifest(composition->object_id()),
                   "delivery authority composition governance manifest build failed");
    require(composition_manifest.formal_approval_ticket_ids.size() == 1 &&
                composition_manifest.formal_approval_ticket_ids.front() == composition_ticket,
            "delivery authority composition manifest should keep the composition-level ticket");
    require(composition_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                composition_manifest.exact_version_approval_ticket_ids.front() ==
                    composition_version_ticket,
            "delivery authority composition manifest should keep the exact composition-version ticket");
    require(composition_manifest.approval_ticket_ids.size() == 2 &&
                composition_manifest.approval_ticket_ids.front() == composition_ticket &&
                composition_manifest.approval_ticket_ids.back() == composition_version_ticket,
            "delivery authority composition manifest should merge composition approval tickets");
    require(composition_manifest.approval_state == effects::ApprovalState::Rejected,
            "delivery authority composition manifest should resolve from the latest exact composition-version ticket");
    require(require_ok(database.approval_state_for_composition(composition->object_id()),
                       "delivery authority composition formal approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "delivery authority composition formal approval state should stay governed by the composition-level ticket");
    require(require_ok(database.approval_state_for_composition_version(
                           composition->object_id(),
                           composition_version_id),
                       "delivery authority composition approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "delivery authority composition approval state should reflect the exact composition-version ticket");
    require(require_ok(database.approval_state_for_shot(shot->object_id()),
                       "delivery authority shot formal approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "delivery authority shot formal approval state should stay draft without a shot-level ticket");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           shot->version().version_id),
                       "delivery authority shot container approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "delivery authority shot container approval state should stay draft without an exact container-version ticket");
    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                current_version_id),
                       "delivery authority current shot-version approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "delivery authority current shot-version approval state should stay governed by the current shot-version ticket");
    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                delivery_version_id),
                       "delivery authority delivery shot-version approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "delivery authority delivery shot-version approval state should stay governed by the delivery shot-version ticket");
    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                sibling_version_id),
                       "delivery authority sibling shot-version approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "delivery authority sibling shot-version approval state should stay governed by the sibling shot-version ticket");

    auto delivery_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id()),
                   "delivery authority shot delivery manifest build failed");
    require(delivery_manifest.shot_version_id == delivery_version_id,
            "delivery authority shot delivery manifest should prefer the selected delivery shot version id");
    require(delivery_manifest.composition_id == composition->object_id() &&
                delivery_manifest.composition_version_id == composition_version.version_id,
            "delivery authority shot delivery manifest should expose selected composition ids");
    require(delivery_manifest.composition.matches(composition->to_ref()) &&
                !delivery_manifest.composition.has_version(),
            "delivery authority shot delivery manifest should expose the formal composition ref");
    require(delivery_manifest.composition_version.matches_exact(composition_version),
            "delivery authority shot delivery manifest should expose the selected exact composition version");
    require(delivery_manifest.approval_ticket_ids.size() == 1 &&
                delivery_manifest.approval_ticket_ids.front() == delivery_version_ticket,
            "delivery authority shot delivery manifest should keep only the selected shot-version ticket");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      current_version_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "delivery authority shot delivery manifest should exclude current shot-version tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      sibling_version_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "delivery authority shot delivery manifest should exclude sibling shot-version tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      composition_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "delivery authority shot delivery manifest should exclude composition-level tickets");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      composition_version_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "delivery authority shot delivery manifest should exclude exact composition-version tickets");
    require(delivery_manifest.approval_state == effects::ApprovalState::Approved,
            "delivery authority shot delivery manifest should remain governed by the selected shot-version ticket");
    require(delivery_manifest.published,
            "delivery authority shot delivery manifest should preserve published state");
    require(delivery_manifest.delivery_candidate,
            "delivery authority shot delivery manifest should preserve delivery-candidate state");

    auto explicit_delivery_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id(), delivery_version_id),
                   "explicit delivery authority shot delivery manifest build failed");
    require(explicit_delivery_manifest.approval_ticket_ids.size() == 1 &&
                explicit_delivery_manifest.approval_ticket_ids.front() == delivery_version_ticket,
            "explicit delivery authority shot delivery manifest should keep only the selected shot-version ticket");
    require(explicit_delivery_manifest.approval_state == effects::ApprovalState::Approved,
            "explicit delivery authority shot delivery manifest should resolve from the selected shot-version ticket");

    require_ok(shot->remove_version(delivery_version_id),
               "clearing delivery authority delivery shot version failed");
    require_ok(database.validate(),
               "delivery authority database validation after clearing delivery failed");

    auto fallback_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id()),
                   "fallback delivery authority shot delivery manifest build failed");
    require(fallback_manifest.shot_version_id == current_version_id,
            "delivery authority shot delivery manifest should fall back to the current shot version when delivery is cleared");
    require(fallback_manifest.approval_ticket_ids.size() == 1 &&
                fallback_manifest.approval_ticket_ids.front() == current_version_ticket,
            "fallback delivery authority shot delivery manifest should keep only the current shot-version ticket");
    require(std::find(fallback_manifest.approval_ticket_ids.begin(),
                      fallback_manifest.approval_ticket_ids.end(),
                      sibling_version_ticket) == fallback_manifest.approval_ticket_ids.end(),
            "fallback delivery authority shot delivery manifest should not inherit sibling shot-version tickets");
    require(fallback_manifest.approval_state == effects::ApprovalState::InReview,
            "fallback delivery authority shot delivery manifest should resolve from the current shot-version ticket only");
    require(!fallback_manifest.delivery_candidate,
            "fallback delivery authority shot delivery manifest should not mark the current shot version as a delivery candidate after clearing delivery");

    auto sibling_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id(), sibling_version_id),
                   "sibling delivery authority shot delivery manifest build failed");
    require(sibling_manifest.approval_state == effects::ApprovalState::Rejected,
            "sibling delivery authority shot delivery manifest should keep its own approval state");

    auto retired_delivery_manifest =
        database.build_shot_delivery_manifest(shot->object_id(), delivery_version_id);
    require(!retired_delivery_manifest.ok(),
            "explicit retired delivery authority shot delivery manifest should fail");
    require_error(retired_delivery_manifest.error(),
                  StatusCode::FailedPrecondition,
                  "requested shot version is retired",
                  "retired delivery authority shot delivery manifest");
}

void assert_archived_shot_governance_manifest_exact_version_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "ShotGovernanceComp";
    composition_info.width = 1920;
    composition_info.height = 1080;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(72, 1);
    composition_info.lifecycle_route = archived_route;
    auto composition = require_ok(database.create_composition(composition_info),
                                  "shot governance composition creation failed");
    const auto composition_version =
        require_ok(composition->version_ref(composition->version().version_id),
                   "shot governance composition version ref failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_GOV_0010";
    shot_info.description = "archived shot governance";
    shot_info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "shot governance shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = composition_version;
    shot_version_info.label = "shot-governance-v1";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                std::move(shot_version_info)),
                   "shot governance shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting shot governance current version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "setting shot governance delivery version failed");

    const StableId archived_container_version_id = shot->version().version_id;
    const auto archived_container_version =
        require_ok(shot->container_version_ref(archived_container_version_id),
                   "shot governance archived container version ref failed");

    require_ok(shot->fork_version("shot-governance-live"),
               "forking shot governance container failed");
    shot->set_description("current shot governance");
    shot->set_lifecycle_route(current_route);

    const StableId current_container_version_id = shot->version().version_id;
    const auto current_container_version =
        require_ok(shot->container_version_ref(current_container_version_id),
                   "shot governance current container version ref failed");
    require(current_container_version_id != archived_container_version_id,
            "shot governance current container version should differ from the archived version");

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "formal-review"),
                   "opening shot governance shot-level approval ticket failed");
    const StableId shot_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     shot_version_id,
                                                     "delivery-version-review"),
                   "opening shot governance shot-version approval ticket failed");
    const StableId archived_container_ticket =
        require_ok(database.open_shot_container_version_ticket(shot->object_id(),
                                                               archived_container_version_id,
                                                               "archived-exact-review"),
                   "opening archived shot governance container-version ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(shot_ticket,
                                                         effects::ApprovalState::InReview),
               "setting shot governance shot-level approval ticket state failed");
    require_ok(database.approval_hub()->set_ticket_state(shot_version_ticket,
                                                         effects::ApprovalState::ChangesRequested),
               "setting shot governance shot-version approval ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(archived_container_ticket,
                                                         effects::ApprovalState::Approved),
               "setting archived shot governance container-version ticket state failed");

    require_ok(database.validate(), "shot governance database validation failed");

    auto archived_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id(),
                                                           archived_container_version_id),
                   "archived shot governance manifest build failed");
    require(archived_manifest.shot_id == shot->object_id(),
            "archived shot governance manifest should keep the shot id");
    require(archived_manifest.shot_container_version_id == archived_container_version_id,
            "archived shot governance manifest should keep the archived container version id");
    require(archived_manifest.shot_version_lineage_id == shot->shot_version_lineage_id(),
            "archived shot governance manifest should keep the shot version lineage id");
    require(archived_manifest.shot.matches(shot->to_ref()) && !archived_manifest.shot.has_version(),
            "archived shot governance manifest should expose the versionless shot ref");
    require(archived_manifest.shot_container_version.matches_exact(archived_container_version),
            "archived shot governance manifest should expose the archived exact container version");
    require(archived_manifest.shot_code == "SHOT_GOV_0010",
            "archived shot governance manifest should keep the shot code");
    require(archived_manifest.description == "archived shot governance",
            "archived shot governance manifest should keep the archived description");
    require_same_route(archived_manifest.lifecycle_route,
                       archived_route,
                       "archived shot governance manifest route");
    require(archived_manifest.head_version_id == shot_version_id,
            "archived shot governance manifest should keep the head version id");
    require(archived_manifest.current_version_id == shot_version_id,
            "archived shot governance manifest should keep the current version id");
    require(archived_manifest.delivery_version_id == shot_version_id,
            "archived shot governance manifest should keep the delivery version id");
    require(archived_manifest.shot_version_ids.size() == 1 &&
                archived_manifest.shot_version_ids.front() == shot_version_id,
            "archived shot governance manifest should expose the archived snapshot shot version ids");
    require(archived_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_manifest.formal_approval_ticket_ids.front() == shot_ticket,
            "archived shot governance manifest should expose the shot-level ticket separately");
    require(archived_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_manifest.exact_version_approval_ticket_ids.front() ==
                    archived_container_ticket,
            "archived shot governance manifest should expose the archived exact container-version ticket separately");
    require(archived_manifest.approval_ticket_ids.size() == 2 &&
                archived_manifest.approval_ticket_ids.front() == shot_ticket &&
                archived_manifest.approval_ticket_ids.back() == archived_container_ticket,
            "archived shot governance manifest should expose a merged approval ticket list");
    require(archived_manifest.approval_state == effects::ApprovalState::Approved,
            "archived shot governance manifest should resolve the merged latest approval state");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           archived_container_version_id),
                       "archived shot container version approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "archived shot container version approval state should reflect the archived exact ticket only");

    auto current_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id()),
                   "current shot governance manifest build failed");
    require(current_manifest.shot_container_version_id == current_container_version_id,
            "current shot governance manifest should select the current container version");
    require(current_manifest.shot_container_version.matches_exact(current_container_version),
            "current shot governance manifest should expose the current exact container version");
    require(current_manifest.description == "current shot governance",
            "current shot governance manifest should keep the current description");
    require_same_route(current_manifest.lifecycle_route,
                       current_route,
                       "current shot governance manifest route");
    require(current_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_manifest.formal_approval_ticket_ids.front() == shot_ticket,
            "current shot governance manifest should keep the shot-level ticket");
    require(current_manifest.exact_version_approval_ticket_ids.empty(),
            "current shot governance manifest should exclude archived exact container-version tickets");
    require(current_manifest.approval_ticket_ids.size() == 1 &&
                current_manifest.approval_ticket_ids.front() == shot_ticket,
            "current shot governance manifest should merge only the shot-level ticket");
    require(current_manifest.approval_state == effects::ApprovalState::InReview,
            "current shot governance manifest should resolve from the shot-level ticket only");
    require(require_ok(database.approval_state_for_shot(shot->object_id()),
                       "archived shot approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "archived shot approval state should stay governed by the shot-level ticket");
    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                shot_version_id),
                       "archived shot version approval state lookup failed") ==
                effects::ApprovalState::ChangesRequested,
            "archived shot version approval state should stay governed by the shot-version ticket");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           current_container_version_id),
                       "current shot container version approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "current shot container version approval state should ignore the shot-level ticket when no exact current ticket exists");

    auto delivery_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id()),
                   "shot governance delivery manifest build failed");
    require(delivery_manifest.shot_container_version_id == current_container_version_id,
            "shot delivery manifest should bind to the current shot container version");
    require(delivery_manifest.shot_container_version.matches_exact(current_container_version),
            "shot delivery manifest should expose the current exact shot container version");
    require(delivery_manifest.approval_ticket_ids.size() == 1 &&
                delivery_manifest.approval_ticket_ids.front() == shot_version_ticket,
            "shot delivery manifest should keep only the selected shot-version approval ticket");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      shot_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "shot delivery manifest should exclude the shot-level approval ticket");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      archived_container_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "shot delivery manifest should exclude archived exact container-version tickets");
    require(delivery_manifest.approval_state == effects::ApprovalState::ChangesRequested,
            "shot delivery manifest should resolve approval state from the selected shot-version ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "shot governance object model validation failed");

    auto archived_formal =
        require_ok(model.shot(shot->object_id(), archived_container_version_id),
                   "archived shot governance formal projection failed");
    require(archived_formal.shot_container_version.matches_exact(archived_container_version),
            "archived shot governance formal should expose the archived exact container version");
    require(archived_formal.approval.has_attached_ticket(shot_ticket),
            "archived shot governance formal should contain the shot-level ticket");
    require(archived_formal.approval.has_attached_ticket(archived_container_ticket),
            "archived shot governance formal should contain the archived exact container-version ticket");
    require(archived_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "archived shot governance formal should resolve the archived exact container-version ticket state");
    require(archived_formal.approval.bindings.size() == 2,
            "archived shot governance formal should expose both formal and exact-version approval bindings");

    const auto* archived_latest_binding = archived_formal.approval.latest_binding();
    require(archived_latest_binding != nullptr,
            "archived shot governance formal should expose the latest approval binding");
    require(archived_latest_binding->ticket_id == archived_container_ticket,
            "archived shot governance formal should expose the archived exact container-version ticket");
    require(archived_latest_binding->attached_to_exact_object,
            "archived shot governance approval binding should be attached to the archived exact container version");
    require(!archived_latest_binding->attached_to_formal_object,
            "archived shot governance approval binding should not be attached to the formal shot object");
    require(archived_latest_binding->exact_target,
            "archived shot governance approval binding should target an exact version");
    require(archived_latest_binding->target.matches_exact(archived_container_version),
            "archived shot governance approval binding should target the archived exact container version");
    require(archived_latest_binding->approved_version_id == archived_container_version_id,
            "archived shot governance approval binding should record the archived container version id");
    require_same_route(archived_latest_binding->lifecycle_route,
                       archived_route,
                       "archived shot governance approval binding reverse lookup");

    auto current_formal =
        require_ok(model.shot(shot->object_id()),
                   "current shot governance formal projection failed");
    require(current_formal.shot_container_version.matches_exact(current_container_version),
            "current shot governance formal should expose the current exact container version");
    require(current_formal.approval.has_attached_ticket(shot_ticket),
            "current shot governance formal should keep the shot-level ticket");
    require(!current_formal.approval.has_attached_ticket(archived_container_ticket),
            "current shot governance formal should exclude the archived exact container-version ticket");
    require(current_formal.approval.resolved_state == effects::ApprovalState::InReview,
            "current shot governance formal should resolve from the shot-level ticket");

    auto explicit_current_formal =
        require_ok(model.shot(shot->object_id(), current_container_version_id),
                   "explicit current shot governance formal projection failed");
    require(explicit_current_formal.approval.has_attached_ticket(shot_ticket),
            "explicit current shot governance formal should keep the shot-level ticket");
    require(!explicit_current_formal.approval.has_attached_ticket(archived_container_ticket),
            "explicit current shot governance formal should exclude the archived exact container-version ticket");
    require(explicit_current_formal.approval.resolved_state == effects::ApprovalState::InReview,
            "explicit current shot governance formal should resolve from the shot-level ticket");
}

void assert_current_shot_governance_manifest_exact_version_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "CurrentShotGovernanceComp";
    composition_info.width = 1920;
    composition_info.height = 1080;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(72, 1);
    composition_info.lifecycle_route = archived_route;
    auto composition = require_ok(database.create_composition(composition_info),
                                  "current shot governance composition creation failed");
    const auto composition_version =
        require_ok(composition->version_ref(composition->version().version_id),
                   "current shot governance composition version ref failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_GOV_CURRENT_0010";
    shot_info.description = "current shot governance";
    shot_info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "current shot governance shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = composition_version;
    shot_version_info.label = "current-shot-governance-v1";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                std::move(shot_version_info)),
                   "current shot governance shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting current shot governance current version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "setting current shot governance delivery version failed");

    const StableId archived_container_version_id = shot->version().version_id;
    const auto archived_container_version =
        require_ok(shot->container_version_ref(archived_container_version_id),
                   "current shot governance archived container version ref failed");

    require_ok(shot->fork_version("current-shot-governance-live"),
               "forking current shot governance container failed");
    shot->set_description("current shot governance live");
    shot->set_lifecycle_route(current_route);

    const StableId current_container_version_id = shot->version().version_id;
    const auto current_container_version =
        require_ok(shot->container_version_ref(current_container_version_id),
                   "current shot governance current container version ref failed");
    require(current_container_version_id != archived_container_version_id,
            "current shot governance current container version should differ from the archived version");

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "formal-review"),
                   "opening current shot governance shot-level approval ticket failed");
    const StableId shot_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     shot_version_id,
                                                     "delivery-version-review"),
                   "opening current shot governance shot-version approval ticket failed");
    const auto current_container_ticket =
        require_ok(database.approval_hub()->create_ticket(current_container_version,
                                                          "current-exact-review"),
                   "creating current shot governance container-version approval ticket failed");
    require_ok(database.attach_shot_container_version_ticket(shot->object_id(),
                                                             current_container_version_id,
                                                             current_container_ticket->ticket_id),
               "attaching current shot governance container-version approval ticket failed");
    require_ok(database.approval_hub()->set_ticket_state(shot_ticket,
                                                         effects::ApprovalState::InReview),
               "setting current shot governance shot-level approval ticket state failed");
    require_ok(database.approval_hub()->set_ticket_state(shot_version_ticket,
                                                         effects::ApprovalState::ChangesRequested),
               "setting current shot governance shot-version approval ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.approval_hub()->set_ticket_state(current_container_ticket->ticket_id,
                                                         effects::ApprovalState::Approved),
               "setting current shot governance container-version approval ticket state failed");

    require_ok(database.validate(), "current shot governance database validation failed");

    auto archived_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id(),
                                                           archived_container_version_id),
                   "archived current-shot governance manifest build failed");
    require(archived_manifest.shot_container_version_id == archived_container_version_id,
            "archived current-shot governance manifest should keep the archived container version id");
    require(archived_manifest.shot_container_version.matches_exact(archived_container_version),
            "archived current-shot governance manifest should expose the archived exact container version");
    require(archived_manifest.formal_approval_ticket_ids.size() == 1 &&
                archived_manifest.formal_approval_ticket_ids.front() == shot_ticket,
            "archived current-shot governance manifest should keep the shot-level ticket");
    require(archived_manifest.exact_version_approval_ticket_ids.empty(),
            "archived current-shot governance manifest should exclude the current exact container-version ticket");
    require(archived_manifest.approval_ticket_ids.size() == 1 &&
                archived_manifest.approval_ticket_ids.front() == shot_ticket,
            "archived current-shot governance manifest should merge only the shot-level ticket");
    require(archived_manifest.approval_state == effects::ApprovalState::InReview,
            "archived current-shot governance manifest should resolve from the shot-level ticket only");

    auto current_manifest =
        require_ok(database.build_shot_governance_manifest(shot->object_id()),
                   "current shot governance manifest build failed");
    require(current_manifest.shot_container_version_id == current_container_version_id,
            "current shot governance manifest should select the current container version");
    require(current_manifest.shot_container_version.matches_exact(current_container_version),
            "current shot governance manifest should expose the current exact container version");
    require(current_manifest.description == "current shot governance live",
            "current shot governance manifest should keep the current description");
    require_same_route(current_manifest.lifecycle_route,
                       current_route,
                       "current shot governance manifest route");
    require(current_manifest.formal_approval_ticket_ids.size() == 1 &&
                current_manifest.formal_approval_ticket_ids.front() == shot_ticket,
            "current shot governance manifest should keep the shot-level ticket");
    require(current_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                current_manifest.exact_version_approval_ticket_ids.front() ==
                    current_container_ticket->ticket_id,
            "current shot governance manifest should expose the current exact container-version ticket separately");
    require(current_manifest.approval_ticket_ids.size() == 2 &&
                current_manifest.approval_ticket_ids.front() == shot_ticket &&
                current_manifest.approval_ticket_ids.back() == current_container_ticket->ticket_id,
            "current shot governance manifest should expose a merged shot-level and current exact approval ticket list");
    require(current_manifest.approval_state == effects::ApprovalState::Approved,
            "current shot governance manifest should resolve the current exact container-version ticket state");
    require(require_ok(database.approval_state_for_shot(shot->object_id()),
                       "current shot approval state lookup failed") ==
                effects::ApprovalState::InReview,
            "current shot approval state should stay governed by the shot-level ticket");
    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                shot_version_id),
                       "current shot version approval state lookup failed") ==
                effects::ApprovalState::ChangesRequested,
            "current shot version approval state should stay governed by the shot-version ticket");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           archived_container_version_id),
                       "archived current-shot governance container version approval state lookup failed") ==
                effects::ApprovalState::Draft,
            "archived current-shot governance container version approval state should ignore the current exact ticket");
    require(require_ok(database.approval_state_for_shot_container_version(
                           shot->object_id(),
                           current_container_version_id),
                       "current shot governance container version approval state lookup failed") ==
                effects::ApprovalState::Approved,
            "current shot governance container version approval state should reflect the current exact ticket");

    auto delivery_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id()),
                   "current shot governance delivery manifest build failed");
    require(delivery_manifest.shot_container_version_id == current_container_version_id,
            "current shot governance delivery manifest should bind to the current shot container version");
    require(delivery_manifest.shot_container_version.matches_exact(current_container_version),
            "current shot governance delivery manifest should expose the current exact shot container version");
    require(delivery_manifest.formal_approval_ticket_ids.empty(),
            "current shot governance delivery manifest should keep formal shot-version approvals empty");
    require(delivery_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                delivery_manifest.exact_version_approval_ticket_ids.front() == shot_version_ticket,
            "current shot governance delivery manifest should keep the selected exact shot-version approval separately");
    require(delivery_manifest.approval_ticket_ids.size() == 1 &&
                delivery_manifest.approval_ticket_ids.front() == shot_version_ticket,
            "current shot governance delivery manifest should keep only the selected shot-version approval ticket");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      shot_ticket) == delivery_manifest.approval_ticket_ids.end(),
            "current shot governance delivery manifest should exclude the shot-level approval ticket");
    require(std::find(delivery_manifest.approval_ticket_ids.begin(),
                      delivery_manifest.approval_ticket_ids.end(),
                      current_container_ticket->ticket_id) == delivery_manifest.approval_ticket_ids.end(),
            "current shot governance delivery manifest should exclude the current exact container-version ticket");
    require(delivery_manifest.approval_state == effects::ApprovalState::ChangesRequested,
            "current shot governance delivery manifest should resolve approval state from the selected shot-version ticket");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "current shot governance object model validation failed");

    auto archived_formal =
        require_ok(model.shot(shot->object_id(), archived_container_version_id),
                   "archived current-shot governance formal projection failed");
    require(archived_formal.shot_container_version.matches_exact(archived_container_version),
            "archived current-shot governance formal should expose the archived exact container version");
    require(archived_formal.approval.has_attached_ticket(shot_ticket),
            "archived current-shot governance formal should keep the shot-level ticket");
    require(!archived_formal.approval.has_attached_ticket(current_container_ticket->ticket_id),
            "archived current-shot governance formal should exclude the current exact container-version ticket");
    require(archived_formal.approval.resolved_state == effects::ApprovalState::InReview,
            "archived current-shot governance formal should resolve from the shot-level ticket");

    auto current_formal =
        require_ok(model.shot(shot->object_id()),
                   "current current-shot governance formal projection failed");
    require(current_formal.shot_container_version.matches_exact(current_container_version),
            "current current-shot governance formal should expose the current exact container version");
    require(current_formal.approval.has_attached_ticket(shot_ticket),
            "current current-shot governance formal should keep the shot-level ticket");
    require(current_formal.approval.has_attached_ticket(current_container_ticket->ticket_id),
            "current current-shot governance formal should contain the current exact container-version ticket");
    require(current_formal.approval.resolved_state == effects::ApprovalState::Approved,
            "current current-shot governance formal should resolve the current exact container-version ticket state");
    require(current_formal.approval.bindings.size() == 2,
            "current current-shot governance formal should expose both formal and current exact-version approval bindings");

    const auto* current_latest_binding = current_formal.approval.latest_binding();
    require(current_latest_binding != nullptr,
            "current current-shot governance formal should expose the latest approval binding");
    require(current_latest_binding->ticket_id == current_container_ticket->ticket_id,
            "current current-shot governance formal should expose the current exact container-version ticket");
    require(current_latest_binding->attached_to_exact_object,
            "current current-shot governance approval binding should be attached to the current exact container version");
    require(!current_latest_binding->attached_to_formal_object,
            "current current-shot governance approval binding should not be attached to the formal shot object");
    require(current_latest_binding->exact_target,
            "current current-shot governance approval binding should target an exact version");
    require(current_latest_binding->target.matches_exact(current_container_version),
            "current current-shot governance approval binding should target the current exact container version");
    require(current_latest_binding->approved_version_id == current_container_version_id,
            "current current-shot governance approval binding should record the current container version id");
    require_same_route(current_latest_binding->lifecycle_route,
                       current_route,
                       "current current-shot governance approval binding reverse lookup");
}

void assert_shot_version_governance_manifest_exact_version_external_approval_attach() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "ShotVersionGovernanceComp";
    composition_info.width = 1920;
    composition_info.height = 1080;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(72, 1);
    composition_info.lifecycle_route = archived_route;
    auto composition = require_ok(database.create_composition(composition_info),
                                  "shot-version governance composition creation failed");
    const auto composition_version =
        require_ok(composition->version_ref(composition->version().version_id),
                   "shot-version governance composition version ref failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_VER_GOV_0010";
    shot_info.description = "shot-version governance";
    shot_info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "shot-version governance shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = composition_version;
    shot_version_info.label = "shot-version-governance-v1";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "shot-version governance shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting shot-version governance current version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "setting shot-version governance delivery version failed");

    const StableId archived_container_version_id = shot->version().version_id;
    const auto archived_container_version =
        require_ok(shot->container_version_ref(archived_container_version_id),
                   "shot-version governance archived container version ref failed");
    const auto shot_version =
        require_ok(shot->version_ref(shot_version_id),
                   "shot-version governance shot version ref failed");

    const StableId original_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     shot_version_id,
                                                     "shot-version-review"),
                   "opening shot-version governance exact shot-version ticket failed");
    require_ok(database.set_approval_ticket_state(original_ticket,
                                                  effects::ApprovalState::InReview),
               "setting shot-version governance exact shot-version ticket state failed");

    require_ok(shot->fork_version("shot-version-governance-live"),
               "forking shot-version governance container failed");
    shot->set_lifecycle_route(current_route);

    const StableId current_container_version_id = shot->version().version_id;
    const auto current_container_version =
        require_ok(shot->container_version_ref(current_container_version_id),
                   "shot-version governance current container version ref failed");

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "shot-level-review"),
                   "opening shot-version governance shot-level ticket failed");
    const StableId current_container_ticket =
        require_ok(database.open_shot_container_version_ticket(shot->object_id(),
                                                               current_container_version_id,
                                                               "current-container-review"),
                   "opening shot-version governance current container-version ticket failed");
    const auto external_ticket =
        require_ok(database.approval_hub()->create_ticket(shot_version,
                                                          "external-shot-version-review"),
                   "creating shot-version governance external exact ticket failed");
    require_ok(database.attach_shot_version_ticket(shot->object_id(),
                                                   shot_version_id,
                                                   external_ticket->ticket_id),
               "attaching shot-version governance external exact ticket failed");
    require_ok(database.set_approval_ticket_state(shot_ticket,
                                                  effects::ApprovalState::Approved),
               "setting shot-version governance shot-level ticket state failed");
    require_ok(database.set_approval_ticket_state(current_container_ticket,
                                                  effects::ApprovalState::ChangesRequested),
               "setting shot-version governance current container-version ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.set_approval_ticket_state(external_ticket->ticket_id,
                                                  effects::ApprovalState::Rejected),
               "setting shot-version governance external exact ticket state failed");

    require_ok(database.validate(), "shot-version governance database validation failed");

    auto archived_manifest =
        require_ok(database.build_shot_version_governance_manifest(shot->object_id(),
                                                                   shot_version_id,
                                                                   archived_container_version_id),
                   "archived shot-version governance manifest build failed");
    require(archived_manifest.shot_id == shot->object_id(),
            "archived shot-version governance manifest should keep the shot id");
    require(archived_manifest.shot_container_version_id == archived_container_version_id,
            "archived shot-version governance manifest should keep the archived container version id");
    require(archived_manifest.shot_version_id == shot_version_id,
            "archived shot-version governance manifest should keep the shot version id");
    require(archived_manifest.shot_version_lineage_id == shot->shot_version_lineage_id(),
            "archived shot-version governance manifest should keep the shot version lineage id");
    require(archived_manifest.shot.matches(shot->to_ref()) && !archived_manifest.shot.has_version(),
            "archived shot-version governance manifest should expose the versionless shot ref");
    require(archived_manifest.shot_container_version.matches_exact(archived_container_version),
            "archived shot-version governance manifest should expose the archived exact container version");
    require(archived_manifest.shot_version_identity.matches(make_shot_version_identity_ref(
                shot->shot_version_lineage_id())),
            "archived shot-version governance manifest should expose the versionless shot-version identity");
    require(archived_manifest.shot_version.matches_exact(shot_version),
            "archived shot-version governance manifest should expose the exact shot version");
    require(archived_manifest.composition.same_identity(composition->to_ref()) &&
                !archived_manifest.composition.has_version(),
            "archived shot-version governance manifest should expose the versionless composition identity");
    require(archived_manifest.composition_version.matches_exact(composition_version),
            "archived shot-version governance manifest should expose the exact composition version");
    require_same_route(archived_manifest.lifecycle_route,
                       archived_route,
                       "archived shot-version governance manifest route");
    require(archived_manifest.formal_approval_ticket_ids.empty(),
            "archived shot-version governance manifest should keep formal shot-version approvals empty");
    require(archived_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_manifest.exact_version_approval_ticket_ids.front() == original_ticket,
            "archived shot-version governance manifest should keep only the archived exact shot-version ticket");
    require(archived_manifest.approval_ticket_ids.size() == 1 &&
                archived_manifest.approval_ticket_ids.front() == original_ticket,
            "archived shot-version governance manifest should merge only the archived exact shot-version ticket");
    require(archived_manifest.approval_state == effects::ApprovalState::InReview,
            "archived shot-version governance manifest should resolve from the archived exact shot-version ticket");
    require(archived_manifest.current,
            "archived shot-version governance manifest should keep the archived current flag");
    require(archived_manifest.delivery_candidate,
            "archived shot-version governance manifest should keep the archived delivery-candidate flag");
    require(!archived_manifest.retired,
            "archived shot-version governance manifest should keep the shot version active");
    require(!archived_manifest.published,
            "archived shot-version governance manifest should keep the unpublished state");

    auto current_manifest =
        require_ok(database.build_shot_version_governance_manifest(shot->object_id(),
                                                                   shot_version_id),
                   "current shot-version governance manifest build failed");
    require(current_manifest.shot_container_version_id == current_container_version_id,
            "current shot-version governance manifest should select the current container version");
    require(current_manifest.shot_container_version.matches_exact(current_container_version),
            "current shot-version governance manifest should expose the current exact container version");
    require(current_manifest.shot_version_identity.matches(make_shot_version_identity_ref(
                shot->shot_version_lineage_id())),
            "current shot-version governance manifest should expose the versionless shot-version identity");
    require(current_manifest.shot_version.matches_exact(shot_version),
            "current shot-version governance manifest should expose the exact shot version");
    require_same_route(current_manifest.lifecycle_route,
                       current_route,
                       "current shot-version governance manifest route");
    require(current_manifest.formal_approval_ticket_ids.empty(),
            "current shot-version governance manifest should keep formal shot-version approvals empty");
    require(current_manifest.exact_version_approval_ticket_ids.size() == 2 &&
                current_manifest.exact_version_approval_ticket_ids.front() == original_ticket &&
                current_manifest.exact_version_approval_ticket_ids.back() ==
                    external_ticket->ticket_id,
            "current shot-version governance manifest should expose both exact shot-version tickets");
    require(current_manifest.approval_ticket_ids.size() == 2 &&
                current_manifest.approval_ticket_ids.front() == original_ticket &&
                current_manifest.approval_ticket_ids.back() == external_ticket->ticket_id,
            "current shot-version governance manifest should keep only the exact shot-version approval tickets");
    require(std::find(current_manifest.approval_ticket_ids.begin(),
                      current_manifest.approval_ticket_ids.end(),
                      shot_ticket) == current_manifest.approval_ticket_ids.end(),
            "current shot-version governance manifest should exclude the shot-level ticket");
    require(std::find(current_manifest.approval_ticket_ids.begin(),
                      current_manifest.approval_ticket_ids.end(),
                      current_container_ticket) == current_manifest.approval_ticket_ids.end(),
            "current shot-version governance manifest should exclude the shot container-version ticket");
    require(current_manifest.approval_state == effects::ApprovalState::Rejected,
            "current shot-version governance manifest should resolve from the externally attached latest exact shot-version ticket");
    require(current_manifest.current,
            "current shot-version governance manifest should keep the current flag");
    require(current_manifest.delivery_candidate,
            "current shot-version governance manifest should keep the delivery-candidate flag");
    require(!current_manifest.retired,
            "current shot-version governance manifest should keep the shot version active");
    require(!current_manifest.published,
            "current shot-version governance manifest should keep the unpublished state");

    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                shot_version_id),
                       "shot-version governance approval state lookup failed") ==
                effects::ApprovalState::Rejected,
            "shot-version governance approval state should resolve from the current exact shot-version ticket set");

    auto delivery_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id()),
                   "shot-version governance delivery manifest build failed");
    require(delivery_manifest.formal_approval_ticket_ids.empty(),
            "shot-version governance delivery manifest should keep formal shot-version approvals empty");
    require(delivery_manifest.exact_version_approval_ticket_ids.size() == 2 &&
                delivery_manifest.exact_version_approval_ticket_ids.front() == original_ticket &&
                delivery_manifest.exact_version_approval_ticket_ids.back() == external_ticket->ticket_id,
            "shot-version governance delivery manifest should keep exact shot-version approvals separate");
    require(delivery_manifest.approval_ticket_ids.size() == 2 &&
                delivery_manifest.approval_ticket_ids.front() == original_ticket &&
                delivery_manifest.approval_ticket_ids.back() == external_ticket->ticket_id,
            "shot-version governance delivery manifest should stay aligned with the current exact shot-version ticket list");
    require(delivery_manifest.approval_state == effects::ApprovalState::Rejected,
            "shot-version governance delivery manifest should resolve from the externally attached latest exact shot-version ticket");
}

void assert_unified_compositing_governance_subjects() {
    const StableId project_id = StableId::generate();
    const auto composition_route = make_route(project_id,
                                              StableId::generate(),
                                              StableId::generate(),
                                              StableId::generate());
    const auto shot_route = make_route(project_id,
                                       StableId::generate(),
                                       StableId::generate(),
                                       StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "UnifiedGovernanceComp";
    composition_info.width = 2048;
    composition_info.height = 1152;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(96, 1);
    composition_info.lifecycle_route = composition_route;
    auto composition = require_ok(database.create_composition(composition_info),
                                  "unified governance composition creation failed");
    const auto composition_version =
        require_ok(composition->version_ref(composition->version().version_id),
                   "unified governance composition version ref failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_UNIFIED_0010";
    shot_info.description = "unified governance";
    shot_info.lifecycle_route = shot_route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "unified governance shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = composition_version;
    shot_version_info.label = "unified-governance-v1";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "unified governance shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting unified governance current shot version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "setting unified governance delivery shot version failed");

    const auto shot_version =
        require_ok(shot->version_ref(shot_version_id),
                   "unified governance shot version ref failed");
    const auto shot_container_version =
        require_ok(shot->container_version_ref(shot->version().version_id),
                   "unified governance shot container version ref failed");

    const StableId composition_ticket =
        require_ok(database.open_composition_ticket(composition->object_id(), "governance-review"),
                   "opening unified governance composition ticket failed");
    const StableId composition_version_ticket =
        require_ok(database.open_composition_version_ticket(composition->object_id(),
                                                            composition->version().version_id,
                                                            "governance-version-review"),
                   "opening unified governance composition exact-version ticket failed");

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "governance-review"),
                   "opening unified governance shot ticket failed");
    const StableId shot_container_ticket =
        require_ok(database.open_shot_container_version_ticket(shot->object_id(),
                                                               shot->version().version_id,
                                                               "governance-container-review"),
                   "opening unified governance shot container exact-version ticket failed");

    const StableId shot_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     shot_version_id,
                                                     "governance-version-review"),
                   "opening unified governance shot version ticket failed");

    require_ok(database.set_approval_ticket_state(composition_ticket,
                                                  effects::ApprovalState::InReview),
               "setting unified governance composition ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.set_approval_ticket_state(composition_version_ticket,
                                                  effects::ApprovalState::Approved),
               "setting unified governance composition exact-version ticket state failed");
    require_ok(database.set_approval_ticket_state(shot_ticket,
                                                  effects::ApprovalState::InReview),
               "setting unified governance shot ticket state failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.set_approval_ticket_state(shot_container_ticket,
                                                  effects::ApprovalState::Approved),
               "setting unified governance shot container exact-version ticket state failed");
    require_ok(database.set_approval_ticket_state(shot_version_ticket,
                                                  effects::ApprovalState::ChangesRequested),
               "setting unified governance shot version ticket state failed");

    require_ok(database.validate(), "unified governance database validation failed");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "unified governance object model validation failed");

    auto subjects =
        require_ok(model.governance_subjects(),
                   "unified governance subject enumeration failed");
    require(subjects.size() == 3,
            "unified governance should enumerate composition, shot container, and shot version subjects");
    auto snapshot =
        require_ok(model.snapshot(),
                   "unified governance snapshot generation failed");
    require(snapshot.governance_subjects.size() == subjects.size(),
            "unified governance snapshot should mirror the dedicated governance subject enumeration");

    const auto& composition_subject =
        require_governance_subject(subjects,
                                   composition->to_ref(),
                                   "unified governance composition subject");
    require(composition_subject.exact_object.matches_exact(composition_version),
            "unified governance composition subject should expose the exact composition version");
    require(composition_subject.has_attached_ticket(composition_ticket),
            "unified governance composition subject should keep the composition-level ticket");
    require(composition_subject.has_attached_ticket(composition_version_ticket),
            "unified governance composition subject should keep the exact composition-version ticket");
    require(composition_subject.latest_binding() != nullptr &&
                composition_subject.latest_binding()->ticket_id == composition_version_ticket,
            "unified governance composition subject should resolve the latest exact-version approval binding");

    const auto& shot_subject =
        require_governance_subject(subjects,
                                   shot->to_ref(),
                                   "unified governance shot subject");
    require(shot_subject.exact_object.matches_exact(shot_container_version),
            "unified governance shot subject should expose the exact shot container version");
    require(shot_subject.has_attached_ticket(shot_ticket),
            "unified governance shot subject should keep the shot-level ticket");
    require(shot_subject.has_attached_ticket(shot_container_ticket),
            "unified governance shot subject should keep the exact shot container-version ticket");
    require(shot_subject.latest_binding() != nullptr &&
                shot_subject.latest_binding()->ticket_id == shot_container_ticket,
            "unified governance shot subject should resolve the latest exact-version approval binding");
    const auto& snapshot_shot_subject =
        require_exact_governance_subject(snapshot.governance_subjects,
                                         shot_subject.formal_object,
                                         shot_subject.exact_object,
                                         "unified governance snapshot shot subject");
    require(snapshot_shot_subject.latest_binding() != nullptr &&
                snapshot_shot_subject.latest_binding()->ticket_id == shot_container_ticket,
            "unified governance snapshot shot subject should preserve the latest exact-version approval binding");

    const auto shot_version_identity =
        node::make_internal_ref(node::ObjectKind::ShotVersion,
                                shot->shot_version_lineage_id(),
                                {},
                                "hola.compositing.ShotVersion",
                                "hola.compositing.shot_version");
    const auto& shot_version_subject =
        require_governance_subject(subjects,
                                   shot_version_identity,
                                   "unified governance shot version subject");
    require(shot_version_subject.exact_object.matches_exact(shot_version),
            "unified governance shot version subject should expose the exact shot version");
    require(shot_version_subject.has_attached_ticket(shot_version_ticket),
            "unified governance shot version subject should keep the shot-version ticket");
    require(!shot_version_subject.has_attached_ticket(shot_ticket),
            "unified governance shot version subject should exclude the shot-level ticket");

    auto composition_ticket_subjects =
        require_ok(model.governance_subjects_for_ticket(composition_ticket),
                   "unified governance composition ticket reverse lookup failed");
    require(composition_ticket_subjects.size() == 1 &&
                composition_ticket_subjects.front().formal_object.matches(composition->to_ref()),
            "unified governance composition ticket reverse lookup should resolve the composition subject");

    auto shot_container_ticket_subjects =
        require_ok(model.governance_subjects_for_ticket(shot_container_ticket),
                   "unified governance shot container ticket reverse lookup failed");
    require(shot_container_ticket_subjects.size() == 1 &&
                shot_container_ticket_subjects.front().formal_object.matches(shot->to_ref()),
            "unified governance shot container ticket reverse lookup should resolve the shot subject");

    auto shot_version_ticket_subjects =
        require_ok(model.governance_subjects_for_ticket(shot_version_ticket),
                   "unified governance shot version ticket reverse lookup failed");
    require(shot_version_ticket_subjects.size() == 1 &&
                shot_version_ticket_subjects.front().formal_object.matches(shot_version_identity),
            "unified governance shot version ticket reverse lookup should resolve the shot version subject");
}

void assert_database_approval_state_resolves_formal_targets_to_live_versions() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "FormalApprovalResolutionComp";
    composition_info.lifecycle_route = route;
    auto composition = require_ok(database.create_composition(composition_info),
                                  "formal approval resolution composition creation failed");
    const StableId composition_version_id = composition->version().version_id;
    const auto composition_version =
        require_ok(composition->version_ref(composition_version_id),
                   "formal approval resolution composition version ref failed");

    const StableId composition_ticket =
        require_ok(database.open_composition_ticket(composition->object_id(), "formal-review"),
                   "opening formal approval resolution composition ticket failed");
    require_ok(database.set_approval_ticket_state(composition_ticket,
                                                  effects::ApprovalState::Approved),
               "approving formal approval resolution composition ticket failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_FORMAL_APPROVAL_0010";
    shot_info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "formal approval resolution shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = composition_version;
    shot_version_info.label = "formal-approval-resolution-v1";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "formal approval resolution shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting formal approval resolution current shot version failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "setting formal approval resolution delivery shot version failed");

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "formal-review"),
                   "opening formal approval resolution shot ticket failed");
    require_ok(database.set_approval_ticket_state(shot_ticket,
                                                  effects::ApprovalState::Approved),
               "approving formal approval resolution shot ticket failed");

    require_ok(database.validate(), "formal approval resolution database validation failed");

    const auto composition_ticket_record =
        require_ok(database.approval_ticket(composition_ticket),
                   "formal approval resolution composition ticket lookup failed");
    require(composition_ticket_record.approved_version_id == composition_version_id,
            "formal approval resolution composition ticket should capture the live composition version");

    const auto shot_ticket_record =
        require_ok(database.approval_ticket(shot_ticket),
                   "formal approval resolution shot ticket lookup failed");
    require(shot_ticket_record.approved_version_id == shot->version().version_id,
            "formal approval resolution shot ticket should capture the live shot container version");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "formal approval resolution object model validation failed");

    auto composition_formal =
        require_ok(model.composition(composition->object_id()),
                   "formal approval resolution composition projection failed");
    require(composition_formal.approval.latest_binding() != nullptr &&
                composition_formal.approval.latest_binding()->ticket_id == composition_ticket,
            "formal approval resolution composition projection should keep the formal ticket as latest");
    require(composition_formal.approval.latest_binding()->approved_version_id ==
                composition_version_id,
            "formal approval resolution composition projection should expose the resolved approved version");

    auto shot_formal =
        require_ok(model.shot(shot->object_id()),
                   "formal approval resolution shot projection failed");
    require(shot_formal.approval.latest_binding() != nullptr &&
                shot_formal.approval.latest_binding()->ticket_id == shot_ticket,
            "formal approval resolution shot projection should keep the formal ticket as latest");
    require(shot_formal.approval.latest_binding()->approved_version_id ==
                shot->version().version_id,
            "formal approval resolution shot projection should expose the resolved approved version");
}

void assert_database_approval_state_rejects_mismatched_approved_versions() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "MismatchApprovedVersionParent";
    parent_info.lifecycle_route = route;
    parent_info.sequence_roundtrip = SequenceRoundtripBinding{};
    parent_info.sequence_roundtrip->sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    parent_info.sequence_roundtrip->mode = SequenceRoundtripMode::Bidirectional;
    parent_info.sequence_roundtrip->time_map = make_time_map();
    auto parent = require_ok(database.create_composition(parent_info),
                             "mismatched approved version parent composition creation failed");
    const StableId parent_version_id = parent->version().version_id;
    const StableId roundtrip_binding_id = parent->sequence_roundtrip()->binding_id;

    CompositionAssetCreateInfo child_info;
    child_info.name = "MismatchApprovedVersionChild";
    child_info.lifecycle_route = route;
    auto child = require_ok(database.create_composition(child_info),
                            "mismatched approved version child composition creation failed");
    const StableId child_version_id = child->version().version_id;

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child_version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "mismatched approved version nested composition binding failed");

    const auto parent_version =
        require_ok(parent->version_ref(parent_version_id),
                   "mismatched approved version parent composition version ref failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_MISMATCH_APPROVAL_0010";
    shot_info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "mismatched approved version shot creation failed");

    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition = parent_version;
    shot_version_info.label = "mismatched-approved-version-v1";
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "mismatched approved version shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "setting mismatched approved version current shot version failed");

    const StableId composition_version_ticket =
        require_ok(database.open_composition_version_ticket(parent->object_id(),
                                                            parent_version_id,
                                                            "exact-review"),
                   "opening mismatched approved version exact composition ticket failed");
    auto exact_status =
        database.set_approval_ticket_state(composition_version_ticket,
                                           effects::ApprovalState::Approved,
                                           child_version_id);
    require(!exact_status.ok(),
            "mismatched approved version exact composition update should fail");
    require_error(exact_status.error(),
                  StatusCode::FailedPrecondition,
                  "approved composition version must match the exact approval target version",
                  "mismatched approved version exact composition update");

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "formal-review"),
                   "opening mismatched approved version shot ticket failed");
    auto shot_status =
        database.set_approval_ticket_state(shot_ticket,
                                           effects::ApprovalState::Approved,
                                           child_version_id);
    require(!shot_status.ok(),
            "mismatched approved version shot update should fail");
    require_error(shot_status.error(),
                  StatusCode::NotFound,
                  "approved shot container version was not found",
                  "mismatched approved version shot update");

    const StableId roundtrip_ticket =
        require_ok(database.open_sequence_roundtrip_ticket(roundtrip_binding_id,
                                                           "formal-review"),
                   "opening mismatched approved version roundtrip ticket failed");
    auto roundtrip_status =
        database.set_approval_ticket_state(roundtrip_ticket,
                                           effects::ApprovalState::Approved,
                                           child_version_id);
    require(!roundtrip_status.ok(),
            "mismatched approved version roundtrip update should fail");
    require_error(roundtrip_status.error(),
                  StatusCode::NotFound,
                  "approved sequence roundtrip version was not found",
                  "mismatched approved version roundtrip update");

    const StableId nested_ticket =
        require_ok(database.open_nested_composition_ticket(nested_link_id,
                                                           "formal-review"),
                   "opening mismatched approved version nested ticket failed");
    auto nested_status =
        database.set_approval_ticket_state(nested_ticket,
                                           effects::ApprovalState::Approved,
                                           child_version_id);
    require(!nested_status.ok(),
            "mismatched approved version nested update should fail");
    require_error(nested_status.error(),
                  StatusCode::NotFound,
                  "approved nested composition version was not found",
                  "mismatched approved version nested update");

    require_ok(database.approval_hub()->set_ticket_state(roundtrip_ticket,
                                                         effects::ApprovalState::Approved,
                                                         child_version_id),
               "forcing mismatched approved version through approval hub failed");
    auto validate_status = database.validate();
    require(!validate_status.ok(),
            "mismatched approved version database validation should fail");
    require_error(validate_status.error(),
                  StatusCode::NotFound,
                  "approved sequence roundtrip version was not found",
                  "mismatched approved version database validation");
}

void assert_unified_governance_ticket_reverse_lookup_supports_archived_exact_targets() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "UnifiedArchivedGovernanceComp";
    composition_info.width = 2048;
    composition_info.height = 1152;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(96, 1);
    composition_info.lifecycle_route = archived_route;
    auto composition = require_ok(database.create_composition(composition_info),
                                  "unified archived governance composition creation failed");
    const StableId archived_composition_version_id = composition->version().version_id;
    const auto archived_composition_version =
        require_ok(composition->version_ref(archived_composition_version_id),
                   "unified archived governance composition version ref failed");
    require_ok(composition->fork_version("unified-archived-governance-live"),
               "forking unified archived governance composition failed");
    composition->set_lifecycle_route(current_route);

    const StableId archived_composition_ticket =
        require_ok(database.open_composition_version_ticket(composition->object_id(),
                                                            archived_composition_version_id,
                                                            "unified-archived-composition-review"),
                   "opening unified archived composition exact-version ticket failed");
    require_ok(database.set_approval_ticket_state(archived_composition_ticket,
                                                  effects::ApprovalState::Approved),
               "setting unified archived composition exact-version ticket state failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_UNIFIED_ARCH_0010";
    shot_info.description = "unified archived governance";
    shot_info.lifecycle_route = archived_route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "unified archived governance shot creation failed");
    const StableId archived_shot_container_version_id = shot->version().version_id;
    const auto archived_shot_container_version =
        require_ok(shot->container_version_ref(archived_shot_container_version_id),
                   "unified archived governance shot container version ref failed");
    require_ok(shot->fork_version("unified-archived-governance-live"),
               "forking unified archived governance shot failed");
    shot->set_lifecycle_route(current_route);

    const StableId archived_shot_ticket =
        require_ok(database.open_shot_container_version_ticket(shot->object_id(),
                                                               archived_shot_container_version_id,
                                                               "unified-archived-shot-review"),
                   "opening unified archived shot exact-version ticket failed");
    require_ok(database.set_approval_ticket_state(archived_shot_ticket,
                                                  effects::ApprovalState::Approved),
               "setting unified archived shot exact-version ticket state failed");

    require_ok(database.validate(), "unified archived governance database validation failed");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "unified archived governance object model validation failed");

    auto archived_composition_subjects =
        require_ok(model.governance_subjects_for_ticket(archived_composition_ticket),
                   "unified archived composition ticket reverse lookup failed");
    require(archived_composition_subjects.size() == 1,
            "unified archived composition ticket reverse lookup should resolve one subject");
    require(archived_composition_subjects.front().formal_object.matches(composition->to_ref()),
            "unified archived composition ticket reverse lookup should resolve the composition subject");
    require(archived_composition_subjects.front().exact_object.matches_exact(
                archived_composition_version),
            "unified archived composition ticket reverse lookup should expose the archived exact composition version");
    require(archived_composition_subjects.front().latest_binding() != nullptr &&
                archived_composition_subjects.front().latest_binding()->ticket_id ==
                    archived_composition_ticket,
            "unified archived composition ticket reverse lookup should keep the archived exact-version binding");
    require_same_route(archived_composition_subjects.front().lifecycle_route,
                       archived_route,
                       "unified archived composition ticket reverse lookup route");

    auto archived_shot_subjects =
        require_ok(model.governance_subjects_for_ticket(archived_shot_ticket),
                   "unified archived shot ticket reverse lookup failed");
    require(archived_shot_subjects.size() == 1,
            "unified archived shot ticket reverse lookup should resolve one subject");
    require(archived_shot_subjects.front().formal_object.matches(shot->to_ref()),
            "unified archived shot ticket reverse lookup should resolve the shot subject");
    require(archived_shot_subjects.front().exact_object.matches_exact(archived_shot_container_version),
            "unified archived shot ticket reverse lookup should expose the archived exact shot container version");
    require(archived_shot_subjects.front().latest_binding() != nullptr &&
                archived_shot_subjects.front().latest_binding()->ticket_id == archived_shot_ticket,
            "unified archived shot ticket reverse lookup should keep the archived exact-version binding");
    require_same_route(archived_shot_subjects.front().lifecycle_route,
                       archived_route,
                       "unified archived shot ticket reverse lookup route");

    auto missing_ticket_subjects = model.governance_subjects_for_ticket(StableId::generate());
    require(!missing_ticket_subjects.ok(),
            "unified governance missing ticket reverse lookup should fail");
    require_error(missing_ticket_subjects.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "unified governance missing ticket reverse lookup");
}

void assert_rebinding_sequence_roundtrip_cleans_replaced_live_approval_tickets() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    SequenceRoundtripBinding archived_binding;
    archived_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    archived_binding.mode = SequenceRoundtripMode::Bidirectional;
    archived_binding.time_map = make_time_map();
    archived_binding.imported_version_id = StableId::generate();
    archived_binding.exported_version_id = StableId::generate();
    const StableId archived_binding_id = archived_binding.binding_id;

    CompositionAssetCreateInfo info;
    info.name = "RebindRoundtripApprovalComp";
    info.width = 1920;
    info.height = 1080;
    info.frame_rate = Rational(24, 1);
    info.duration = Rational(72, 1);
    info.lifecycle_route = archived_route;
    info.sequence_roundtrip = archived_binding;
    auto composition = require_ok(database.create_composition(info),
                                  "rebind roundtrip composition creation failed");

    const StableId archived_version_id = composition->version().version_id;
    const StableId formal_ticket =
        require_ok(database.open_sequence_roundtrip_ticket(archived_binding_id,
                                                           "rebind-roundtrip-formal"),
                   "opening rebind roundtrip formal ticket failed");
    const StableId archived_exact_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(archived_binding_id,
                                                                   archived_version_id,
                                                                   "rebind-roundtrip-archived"),
                   "opening rebind archived roundtrip exact ticket failed");

    require_ok(composition->fork_version("rebind-roundtrip-live"),
               "forking rebind roundtrip composition failed");
    composition->set_lifecycle_route(current_route);

    const StableId current_version_id = composition->version().version_id;
    const StableId current_exact_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(archived_binding_id,
                                                                   current_version_id,
                                                                   "rebind-roundtrip-current"),
                   "opening rebind current roundtrip exact ticket failed");

    SequenceRoundtripBinding current_binding;
    current_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    current_binding.mode = SequenceRoundtripMode::PullFromSequence;
    current_binding.time_map = make_time_map();
    current_binding.imported_version_id = StableId::generate();
    current_binding.exported_version_id = StableId::generate();
    const StableId current_binding_id = current_binding.binding_id;

    require_ok(database.bind_sequence_roundtrip(composition->object_id(), current_binding),
               "rebinding current sequence roundtrip should succeed");
    require_ok(database.validate(),
               "rebinding sequence roundtrip should not leave live approval tickets orphaned");

    auto archived_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(archived_binding_id,
                                                                         archived_version_id),
                   "archived roundtrip manifest after rebind failed");
    require(archived_manifest.formal_approval_ticket_ids.empty(),
            "archived roundtrip manifest after rebind should drop the removed live formal ticket");
    require(archived_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_manifest.exact_version_approval_ticket_ids.front() == archived_exact_ticket,
            "archived roundtrip manifest after rebind should preserve the archived exact ticket");

    auto removed_live_manifest =
        database.build_sequence_roundtrip_governance_manifest(archived_binding_id);
    require(!removed_live_manifest.ok(),
            "replaced roundtrip should no longer resolve as the live versionless binding");
    require_error(removed_live_manifest.error(),
                  StatusCode::NotFound,
                  "sequence roundtrip binding was not found",
                  "replaced roundtrip live manifest lookup");

    auto kept_archived_ticket = require_ok(database.approval_ticket(archived_exact_ticket),
                                           "archived roundtrip ticket lookup after rebind failed");
    require(kept_archived_ticket.target.matches_exact(
                make_roundtrip_ref(archived_binding_id, archived_version_id)),
            "archived roundtrip exact ticket should still target the archived binding version");

    auto removed_formal_ticket = database.approval_ticket(formal_ticket);
    require(!removed_formal_ticket.ok(),
            "replaced roundtrip formal ticket should be removed from the approval hub");
    require_error(removed_formal_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "replaced roundtrip formal ticket lookup");

    auto removed_current_ticket = database.approval_ticket(current_exact_ticket);
    require(!removed_current_ticket.ok(),
            "replaced roundtrip current exact ticket should be removed from the approval hub");
    require_error(removed_current_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "replaced roundtrip current exact ticket lookup");

    auto archived_roundtrip_tickets =
        require_ok(database.approval_tickets_for_object(make_roundtrip_ref(archived_binding_id)),
                   "enumerating archived roundtrip tickets after rebind failed");
    require(archived_roundtrip_tickets.size() == 1 &&
                archived_roundtrip_tickets.front().ticket_id == archived_exact_ticket,
            "replaced roundtrip ticket enumeration should keep only the archived exact ticket");

    auto current_manifest =
        require_ok(database.build_sequence_roundtrip_governance_manifest(current_binding_id),
                   "current roundtrip manifest after rebind failed");
    require(current_manifest.binding_id == current_binding_id,
            "current roundtrip manifest after rebind should expose the new binding");
    require(current_manifest.approval_ticket_ids.empty() &&
                current_manifest.approval_state == effects::ApprovalState::Draft,
            "newly rebound roundtrip should start with no approval tickets");
}

void assert_remove_nested_instance_cleans_replaced_live_approval_tickets() {
    const StableId project_id = StableId::generate();
    const auto archived_route = make_route(project_id,
                                           StableId::generate(),
                                           StableId::generate(),
                                           StableId::generate());
    const auto current_route = make_route(project_id,
                                          StableId::generate(),
                                          StableId::generate(),
                                          StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo child_info;
    child_info.name = "RemoveNestedLiveApprovalChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(96, 1);
    child_info.lifecycle_route = archived_route;
    auto child = require_ok(database.create_composition(child_info),
                            "remove nested live approval child creation failed");

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "RemoveNestedLiveApprovalParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(120, 1);
    parent_info.lifecycle_route = archived_route;
    auto parent = require_ok(database.create_composition(parent_info),
                             "remove nested live approval parent creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "remove nested live approval binding failed");

    const StableId archived_version_id = parent->version().version_id;
    const StableId formal_ticket =
        require_ok(database.open_nested_composition_ticket(nested_link_id,
                                                           "remove-nested-live-formal"),
                   "opening remove nested live formal ticket failed");
    const StableId archived_exact_ticket =
        require_ok(database.open_nested_composition_version_ticket(nested_link_id,
                                                                   archived_version_id,
                                                                   "remove-nested-live-archived"),
                   "opening remove nested live archived exact ticket failed");

    require_ok(parent->fork_version("remove-nested-live-current"),
               "forking remove nested live parent failed");
    parent->set_lifecycle_route(current_route);

    const StableId current_version_id = parent->version().version_id;
    const StableId current_exact_ticket =
        require_ok(database.open_nested_composition_version_ticket(nested_link_id,
                                                                   current_version_id,
                                                                   "remove-nested-live-current"),
                   "opening remove nested live current exact ticket failed");

    require_ok(database.remove_nested_composition_instance(parent->object_id(), nested_link_id),
               "removing current nested composition instance should succeed");
    require_ok(database.validate(),
               "removing current nested instance should not leave live approval tickets orphaned");

    auto archived_manifest =
        require_ok(database.build_nested_composition_governance_manifest(nested_link_id,
                                                                         archived_version_id),
                   "archived nested manifest after live removal failed");
    require(archived_manifest.formal_approval_ticket_ids.empty(),
            "archived nested manifest after live removal should drop the removed formal ticket");
    require(archived_manifest.exact_version_approval_ticket_ids.size() == 1 &&
                archived_manifest.exact_version_approval_ticket_ids.front() == archived_exact_ticket,
            "archived nested manifest after live removal should preserve the archived exact ticket");

    auto removed_live_manifest =
        database.build_nested_composition_governance_manifest(nested_link_id);
    require(!removed_live_manifest.ok(),
            "removed nested link should no longer resolve as a live versionless binding");
    require_error(removed_live_manifest.error(),
                  StatusCode::NotFound,
                  "nested composition link was not found",
                  "removed nested live manifest lookup");

    auto kept_archived_ticket = require_ok(database.approval_ticket(archived_exact_ticket),
                                           "archived nested ticket lookup after live removal failed");
    require(kept_archived_ticket.target.matches_exact(
                make_nested_ref(nested_link_id, archived_version_id)),
            "archived nested exact ticket should still target the archived parent version");

    auto removed_formal_ticket = database.approval_ticket(formal_ticket);
    require(!removed_formal_ticket.ok(),
            "removed nested formal ticket should be removed from the approval hub");
    require_error(removed_formal_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "removed nested formal ticket lookup");

    auto removed_current_ticket = database.approval_ticket(current_exact_ticket);
    require(!removed_current_ticket.ok(),
            "removed nested current exact ticket should be removed from the approval hub");
    require_error(removed_current_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "removed nested current exact ticket lookup");

    auto archived_nested_tickets =
        require_ok(database.approval_tickets_for_object(make_nested_ref(nested_link_id)),
                   "enumerating nested tickets after live removal failed");
    require(archived_nested_tickets.size() == 1 &&
                archived_nested_tickets.front().ticket_id == archived_exact_ticket,
            "removed nested ticket enumeration should keep only the archived exact ticket");
}

void assert_remove_composition_cleans_embedded_approval_tickets() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo child_info;
    child_info.name = "RemoveApprovalChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(96, 1);
    child_info.lifecycle_route = route;
    auto child = require_ok(database.create_composition(child_info),
                            "remove approval child composition creation failed");

    SequenceRoundtripBinding roundtrip_binding;
    roundtrip_binding.sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    roundtrip_binding.mode = SequenceRoundtripMode::Bidirectional;
    roundtrip_binding.time_map = make_time_map();
    roundtrip_binding.imported_version_id = StableId::generate();
    roundtrip_binding.exported_version_id = StableId::generate();
    const StableId roundtrip_binding_id = roundtrip_binding.binding_id;

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "RemoveApprovalParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(120, 1);
    parent_info.sequence_roundtrip = roundtrip_binding;
    parent_info.lifecycle_route = route;
    auto parent = require_ok(database.create_composition(parent_info),
                             "remove approval parent composition creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "remove approval nested composition binding failed");

    const StableId archived_parent_version_id = parent->version().version_id;
    require_ok(parent->fork_version("remove-approval-live"),
               "remove approval parent composition fork failed");
    const StableId current_parent_version_id = parent->version().version_id;

    const StableId composition_formal_ticket =
        require_ok(database.open_composition_ticket(parent->object_id(), "remove-parent-formal"),
                   "opening remove approval composition formal ticket failed");
    const StableId archived_composition_ticket =
        require_ok(database.open_composition_version_ticket(parent->object_id(),
                                                            archived_parent_version_id,
                                                            "remove-parent-archived"),
                   "opening remove approval archived composition ticket failed");
    const StableId current_composition_ticket =
        require_ok(database.open_composition_version_ticket(parent->object_id(),
                                                            current_parent_version_id,
                                                            "remove-parent-current"),
                   "opening remove approval current composition ticket failed");
    const StableId roundtrip_formal_ticket =
        require_ok(database.open_sequence_roundtrip_ticket(roundtrip_binding_id,
                                                           "remove-roundtrip-formal"),
                   "opening remove approval roundtrip formal ticket failed");
    const StableId archived_roundtrip_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(roundtrip_binding_id,
                                                                   archived_parent_version_id,
                                                                   "remove-roundtrip-archived"),
                   "opening remove approval archived roundtrip ticket failed");
    const StableId current_roundtrip_ticket =
        require_ok(database.open_sequence_roundtrip_version_ticket(roundtrip_binding_id,
                                                                   current_parent_version_id,
                                                                   "remove-roundtrip-current"),
                   "opening remove approval current roundtrip ticket failed");
    const StableId nested_formal_ticket =
        require_ok(database.open_nested_composition_ticket(nested_link_id,
                                                           "remove-nested-formal"),
                   "opening remove approval nested formal ticket failed");
    const StableId archived_nested_ticket =
        require_ok(database.open_nested_composition_version_ticket(nested_link_id,
                                                                   archived_parent_version_id,
                                                                   "remove-nested-archived"),
                   "opening remove approval archived nested ticket failed");
    const StableId current_nested_ticket =
        require_ok(database.open_nested_composition_version_ticket(nested_link_id,
                                                                   current_parent_version_id,
                                                                   "remove-nested-current"),
                   "opening remove approval current nested ticket failed");

    require(database.approval_hub()->ticket_count() == 9,
            "remove approval setup should create composition, roundtrip, and nested ticket chains");

    require_ok(database.remove_composition(parent->object_id()),
               "removing approval-bearing composition should succeed");
    require(database.find_composition(parent->object_id()) == nullptr,
            "removed approval-bearing composition should leave the catalog");
    require(database.approval_hub()->ticket_count() == 0,
            "removing a composition should clear composition and embedded discovery-backed tickets");
    require_ok(database.validate(),
               "composition removal should not leave orphan approval tickets behind");

    require(require_ok(database.approval_tickets_for_object(parent->to_ref()),
                       "enumerating removed composition approval tickets failed")
                .empty(),
            "removed composition should not keep formal or exact approval tickets");
    require(require_ok(database.approval_tickets_for_object(make_roundtrip_ref(roundtrip_binding_id)),
                       "enumerating removed roundtrip approval tickets failed")
                .empty(),
            "removed composition should clear roundtrip approval tickets");
    require(require_ok(database.approval_tickets_for_object(make_nested_ref(nested_link_id)),
                       "enumerating removed nested approval tickets failed")
                .empty(),
            "removed composition should clear nested approval tickets");

    auto removed_composition_ticket = database.approval_ticket(current_composition_ticket);
    require(!removed_composition_ticket.ok(),
            "removed composition exact approval ticket should no longer resolve");
    require_error(removed_composition_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "removed composition exact approval ticket");

    auto removed_roundtrip_ticket = database.approval_ticket(current_roundtrip_ticket);
    require(!removed_roundtrip_ticket.ok(),
            "removed roundtrip exact approval ticket should no longer resolve");
    require_error(removed_roundtrip_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "removed roundtrip exact approval ticket");

    auto removed_nested_ticket = database.approval_ticket(current_nested_ticket);
    require(!removed_nested_ticket.ok(),
            "removed nested exact approval ticket should no longer resolve");
    require_error(removed_nested_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "removed nested exact approval ticket");

    (void)composition_formal_ticket;
    (void)archived_composition_ticket;
    (void)roundtrip_formal_ticket;
    (void)archived_roundtrip_ticket;
    (void)nested_formal_ticket;
    (void)archived_nested_ticket;
}

void assert_remove_composition_rejects_archived_nested_references() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo child_info;
    child_info.name = "RemoveArchivedNestedChild";
    child_info.width = 1280;
    child_info.height = 720;
    child_info.frame_rate = Rational(24, 1);
    child_info.duration = Rational(96, 1);
    child_info.lifecycle_route = route;
    auto child = require_ok(database.create_composition(child_info),
                            "remove archived nested child composition creation failed");
    const StableId child_version_id = child->version().version_id;

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "RemoveArchivedNestedParent";
    parent_info.width = 1920;
    parent_info.height = 1080;
    parent_info.frame_rate = Rational(24, 1);
    parent_info.duration = Rational(120, 1);
    parent_info.lifecycle_route = route;
    auto parent = require_ok(database.create_composition(parent_info),
                             "remove archived nested parent composition creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child_version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "binding archived nested removal test link failed");

    require_ok(parent->fork_version("remove-archived-nested-live"),
               "forking archived nested removal parent failed");
    require_ok(database.remove_nested_composition_instance(parent->object_id(), nested_link_id),
               "removing live nested instance for archived nested removal test failed");

    require(database.parent_compositions_of(child->object_id()).empty(),
            "current-only parent lookup should clear once the live nested link is removed");
    const auto exact_parents = database.parent_compositions_of(child->object_id(), child_version_id);
    require(exact_parents.size() == 1 && exact_parents.front() == parent->object_id(),
            "exact parent lookup should still expose the archived nested reference");

    auto remove_status = database.remove_composition(child->object_id());
    require(!remove_status.ok(),
            "removing a composition should fail while an archived parent snapshot still references it");
    require_error(remove_status.error(),
                  StatusCode::FailedPrecondition,
                  "cannot remove a composition that is nested by another composition",
                  "remove archived nested child composition");
    require(database.find_composition(child->object_id()) != nullptr,
            "rejected archived nested removal should keep the child composition in the catalog");
    require_ok(database.validate(),
               "rejecting archived nested child removal should keep the database valid");
}

void assert_remove_shot_cleans_embedded_approval_tickets() {
    const StableId project_id = StableId::generate();
    const auto route = make_route(project_id,
                                  StableId::generate(),
                                  StableId::generate(),
                                  StableId::generate());

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "RemoveShotComposition";
    composition_info.width = 1920;
    composition_info.height = 1080;
    composition_info.frame_rate = Rational(24, 1);
    composition_info.duration = Rational(96, 1);
    composition_info.lifecycle_route = route;
    auto composition =
        require_ok(database.create_composition(composition_info),
                   "remove shot backing composition creation failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_REMOVE_APPROVAL_0010";
    shot_info.description = "remove shot approval cleanup";
    shot_info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "remove shot approval cleanup shot creation failed");

    ShotVersionCreateInfo primary_version_info;
    primary_version_info.composition =
        composition->to_ref().with_version(composition->version().version_id);
    primary_version_info.label = "remove-shot-primary";
    primary_version_info.note = "approval cleanup primary";
    primary_version_info.lifecycle_route = route;
    const StableId primary_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), primary_version_info),
                   "appending remove shot approval cleanup primary version failed");

    const StableId archived_container_version_id = shot->version().version_id;
    require_ok(shot->fork_version("remove-shot-live"),
               "remove shot approval cleanup container fork failed");
    const StableId current_container_version_id = shot->version().version_id;

    ShotVersionCreateInfo sibling_version_info;
    sibling_version_info.composition =
        composition->to_ref().with_version(composition->version().version_id);
    sibling_version_info.label = "remove-shot-sibling";
    sibling_version_info.note = "approval cleanup sibling";
    sibling_version_info.lifecycle_route = route;
    const StableId sibling_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), sibling_version_info),
                   "appending remove shot approval cleanup sibling version failed");

    const StableId shot_ticket =
        require_ok(database.open_shot_ticket(shot->object_id(), "remove-shot-formal"),
                   "opening remove shot formal ticket failed");
    const StableId archived_container_ticket =
        require_ok(database.open_shot_container_version_ticket(shot->object_id(),
                                                               archived_container_version_id,
                                                               "remove-shot-archived-container"),
                   "opening remove shot archived container ticket failed");
    const StableId current_container_ticket =
        require_ok(database.open_shot_container_version_ticket(shot->object_id(),
                                                               current_container_version_id,
                                                               "remove-shot-current-container"),
                   "opening remove shot current container ticket failed");
    const StableId primary_shot_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     primary_shot_version_id,
                                                     "remove-shot-primary-version"),
                   "opening remove shot primary version ticket failed");
    const StableId sibling_shot_version_ticket =
        require_ok(database.open_shot_version_ticket(shot->object_id(),
                                                     sibling_shot_version_id,
                                                     "remove-shot-sibling-version"),
                   "opening remove shot sibling version ticket failed");

    require(database.approval_hub()->ticket_count() == 5,
            "remove shot setup should create formal, container-version, and shot-version tickets");

    require_ok(database.remove_shot(shot->object_id()),
               "removing approval-bearing shot should succeed");
    require(database.find_shot(shot->object_id()) == nullptr,
            "removed approval-bearing shot should leave the catalog");
    require(database.approval_hub()->ticket_count() == 0,
            "removing a shot should clear formal, container-version, and shot-version tickets");
    require_ok(database.validate(),
               "shot removal should not leave orphan approval tickets behind");

    require(require_ok(database.approval_tickets_for_object(shot->to_ref()),
                       "enumerating removed shot approval tickets failed")
                .empty(),
            "removed shot should not keep shot or container approval tickets");
    require(require_ok(database.approval_tickets_for_object(
                           make_shot_version_identity_ref(shot->shot_version_lineage_id())),
                       "enumerating removed shot-version approval tickets failed")
                .empty(),
            "removed shot should not keep shot-version approval tickets");

    auto removed_container_ticket = database.approval_ticket(current_container_ticket);
    require(!removed_container_ticket.ok(),
            "removed shot container approval ticket should no longer resolve");
    require_error(removed_container_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "removed shot container approval ticket");

    auto removed_shot_version_ticket = database.approval_ticket(sibling_shot_version_ticket);
    require(!removed_shot_version_ticket.ok(),
            "removed shot version approval ticket should no longer resolve");
    require_error(removed_shot_version_ticket.error(),
                  StatusCode::NotFound,
                  "approval ticket was not found",
                  "removed shot version approval ticket");

    (void)shot_ticket;
    (void)archived_container_ticket;
    (void)primary_shot_version_ticket;
}

void assert_anchor_governance_subject_queries() {
    const StableId project_id = StableId::generate();
    const StableId timeline_archived = StableId::generate();
    const StableId timeline_current = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();
    const StableId child_project_id = StableId::generate();

    const auto route_archived = make_route(project_id,
                                           timeline_archived,
                                           history_id,
                                           delivery_id);
    const auto route_current = make_route(project_id,
                                          timeline_current,
                                          history_id,
                                          delivery_id);
    const auto child_route = make_route(child_project_id,
                                        StableId::generate(),
                                        StableId::generate(),
                                        StableId::generate());

    const auto parent_graph = node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                                      StableId::generate(),
                                                      StableId::generate(),
                                                      "hola.node.GraphDocument",
                                                      "hola.node.graph_document");
    const auto child_graph = node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                                     StableId::generate(),
                                                     StableId::generate(),
                                                     "hola.node.GraphDocument",
                                                     "hola.node.graph_document");

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    rules.require_graph_document_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "AnchorParent";
    parent_info.graph_document = parent_graph;
    parent_info.lifecycle_route = route_archived;
    parent_info.sequence_roundtrip = SequenceRoundtripBinding{};
    parent_info.sequence_roundtrip->sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    parent_info.sequence_roundtrip->mode = SequenceRoundtripMode::Bidirectional;
    parent_info.sequence_roundtrip->time_map = make_time_map();

    auto parent = require_ok(database.create_composition(parent_info),
                             "anchor governance parent composition creation failed");

    CompositionAssetCreateInfo child_info;
    child_info.name = "AnchorChild";
    child_info.graph_document = child_graph;
    child_info.lifecycle_route = child_route;

    auto child = require_ok(database.create_composition(child_info),
                            "anchor governance child composition creation failed");

    NestedCompositionLink nested_link;
    nested_link.composition = child->to_ref().with_version(child->version().version_id);
    nested_link.time_map = make_time_map();
    const StableId nested_link_id = nested_link.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), nested_link),
               "anchor governance nested composition binding failed");

    const StableId archived_composition_version_id = parent->version().version_id;
    const auto archived_composition_version =
        require_ok(parent->version_ref(archived_composition_version_id),
                   "anchor governance archived composition version ref failed");
    const StableId roundtrip_binding_id = parent->sequence_roundtrip()->binding_id;
    const auto archived_roundtrip_ref =
        make_roundtrip_ref(roundtrip_binding_id, archived_composition_version_id);
    const auto archived_nested_ref =
        make_nested_ref(nested_link_id, archived_composition_version_id);

    require_ok(parent->fork_version("anchor-governance-live"),
               "anchor governance parent composition fork failed");
    parent->set_lifecycle_route(route_current);
    const StableId current_composition_version_id = parent->version().version_id;
    const auto current_composition_version =
        require_ok(parent->version_ref(current_composition_version_id),
                   "anchor governance current composition version ref failed");
    const auto current_roundtrip_ref =
        make_roundtrip_ref(roundtrip_binding_id, current_composition_version_id);
    const auto current_nested_ref =
        make_nested_ref(nested_link_id, current_composition_version_id);

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_ANCHOR_0010";
    shot_info.description = "anchor governance lookup";
    shot_info.lifecycle_route = route_archived;

    auto shot = require_ok(database.create_shot(shot_info),
                           "anchor governance shot creation failed");
    const StableId archived_shot_container_version_id = shot->version().version_id;
    const auto archived_shot_container_version =
        require_ok(shot->container_version_ref(archived_shot_container_version_id),
                   "anchor governance archived shot container ref failed");

    ShotVersionCreateInfo archived_shot_version_info;
    archived_shot_version_info.composition = archived_composition_version;
    const StableId archived_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                archived_shot_version_info),
                   "anchor governance archived shot version creation failed");
    const auto archived_shot_version =
        require_ok(shot->version_ref(archived_shot_version_id),
                   "anchor governance archived shot version ref failed");

    require_ok(shot->fork_version("anchor-governance-live"),
               "anchor governance shot fork failed");
    shot->set_lifecycle_route(route_current);
    const StableId current_shot_container_version_id = shot->version().version_id;
    const auto current_shot_container_version =
        require_ok(shot->container_version_ref(current_shot_container_version_id),
                   "anchor governance current shot container ref failed");

    ShotVersionCreateInfo current_shot_version_info;
    current_shot_version_info.composition = current_composition_version;
    const StableId current_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                current_shot_version_info),
                   "anchor governance current shot version creation failed");
    require_ok(shot->set_current_version(current_shot_version_id),
               "anchor governance setting current shot version failed");
    require_ok(shot->set_delivery_version(current_shot_version_id),
               "anchor governance setting delivery shot version failed");
    const auto current_shot_version =
        require_ok(shot->version_ref(current_shot_version_id),
                   "anchor governance current shot version ref failed");

    const auto shot_version_identity =
        node::make_internal_ref(node::ObjectKind::ShotVersion,
                                shot->shot_version_lineage_id(),
                                {},
                                "hola.compositing.ShotVersion",
                                "hola.compositing.shot_version");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "anchor governance object model validation failed");

    auto default_shot_version_subject =
        require_ok(model.governance_subject_for_object(shot_version_identity),
                   "anchor governance default shot version subject lookup failed");
    require(default_shot_version_subject.formal_object.matches(shot_version_identity),
            "anchor governance default shot version subject should keep the versionless shot version identity");
    require(default_shot_version_subject.exact_object.matches_exact(current_shot_version),
            "anchor governance default shot version subject should resolve the current exact shot version");
    require_same_route(default_shot_version_subject.lifecycle_route,
                       route_current,
                       "anchor governance default shot version subject route");

    auto archived_shot_version_subject =
        require_ok(model.governance_subject_for_object(archived_shot_version),
                   "anchor governance archived shot version subject lookup failed");
    require(archived_shot_version_subject.formal_object.matches(shot_version_identity),
            "anchor governance archived shot version subject should keep the versionless shot version identity");
    require(archived_shot_version_subject.exact_object.matches_exact(archived_shot_version),
            "anchor governance archived shot version subject should keep the archived exact shot version");
    require_same_route(archived_shot_version_subject.lifecycle_route,
                       route_archived,
                       "anchor governance archived shot version subject route");

    auto archived_timeline_subjects =
        require_ok(model.governance_subjects_for_timeline(timeline_archived),
                   "anchor governance archived timeline lookup failed");
    require(archived_timeline_subjects.size() == 5,
            "anchor governance archived timeline should expose five archived governance subjects");
    require_exact_governance_subject(archived_timeline_subjects,
                                     parent->to_ref(),
                                     archived_composition_version,
                                     "anchor governance archived composition subject");
    require_exact_governance_subject(archived_timeline_subjects,
                                     make_roundtrip_ref(roundtrip_binding_id),
                                     archived_roundtrip_ref,
                                     "anchor governance archived roundtrip subject");
    require_exact_governance_subject(archived_timeline_subjects,
                                     make_nested_ref(nested_link_id),
                                     archived_nested_ref,
                                     "anchor governance archived nested subject");
    require_exact_governance_subject(archived_timeline_subjects,
                                     shot->to_ref(),
                                     archived_shot_container_version,
                                     "anchor governance archived shot subject");
    require_exact_governance_subject(archived_timeline_subjects,
                                     shot_version_identity,
                                     archived_shot_version,
                                     "anchor governance archived shot version subject");

    auto current_timeline_subjects =
        require_ok(model.governance_subjects_for_timeline(timeline_current),
                   "anchor governance current timeline lookup failed");
    require(current_timeline_subjects.size() == 5,
            "anchor governance current timeline should expose five current governance subjects");
    require_exact_governance_subject(current_timeline_subjects,
                                     parent->to_ref(),
                                     current_composition_version,
                                     "anchor governance current composition subject");
    require_exact_governance_subject(current_timeline_subjects,
                                     make_roundtrip_ref(roundtrip_binding_id),
                                     current_roundtrip_ref,
                                     "anchor governance current roundtrip subject");
    require_exact_governance_subject(current_timeline_subjects,
                                     make_nested_ref(nested_link_id),
                                     current_nested_ref,
                                     "anchor governance current nested subject");
    require_exact_governance_subject(current_timeline_subjects,
                                     shot->to_ref(),
                                     current_shot_container_version,
                                     "anchor governance current shot subject");
    require_exact_governance_subject(current_timeline_subjects,
                                     shot_version_identity,
                                     current_shot_version,
                                     "anchor governance current shot version subject");

    auto project_subjects =
        require_ok(model.governance_subjects_for_project(project_id),
                   "anchor governance project lookup failed");
    require(project_subjects.size() == 10,
            "anchor governance project lookup should merge current and archived exact subjects without duplicate formal subjects");

    auto history_subjects =
        require_ok(model.governance_subjects_for_history(history_id),
                   "anchor governance history lookup failed");
    require(history_subjects.size() == project_subjects.size(),
            "anchor governance history lookup should mirror the project-scoped subjects");

    auto delivery_subjects =
        require_ok(model.governance_subjects_for_delivery(delivery_id),
                   "anchor governance delivery lookup failed");
    require(delivery_subjects.size() == project_subjects.size(),
            "anchor governance delivery lookup should mirror the project-scoped subjects");

    auto global_subjects =
        require_ok(model.governance_subjects(),
                   "anchor governance global subject lookup failed");
    require(global_subjects.size() == 11,
            "anchor governance global lookup should include archived and current exact subjects across all governed objects");
    require_exact_governance_subject(global_subjects,
                                     parent->to_ref(),
                                     archived_composition_version,
                                     "anchor governance global archived composition subject");
    require_exact_governance_subject(global_subjects,
                                     parent->to_ref(),
                                     current_composition_version,
                                     "anchor governance global current composition subject");
    require_exact_governance_subject(global_subjects,
                                     make_roundtrip_ref(roundtrip_binding_id),
                                     archived_roundtrip_ref,
                                     "anchor governance global archived roundtrip subject");
    require_exact_governance_subject(global_subjects,
                                     make_roundtrip_ref(roundtrip_binding_id),
                                     current_roundtrip_ref,
                                     "anchor governance global current roundtrip subject");
    require_exact_governance_subject(global_subjects,
                                     make_nested_ref(nested_link_id),
                                     archived_nested_ref,
                                     "anchor governance global archived nested subject");
    require_exact_governance_subject(global_subjects,
                                     make_nested_ref(nested_link_id),
                                     current_nested_ref,
                                     "anchor governance global current nested subject");
    require_exact_governance_subject(global_subjects,
                                     shot->to_ref(),
                                     archived_shot_container_version,
                                     "anchor governance global archived shot subject");
    require_exact_governance_subject(global_subjects,
                                     shot->to_ref(),
                                     current_shot_container_version,
                                     "anchor governance global current shot subject");
    require_exact_governance_subject(global_subjects,
                                     shot_version_identity,
                                     archived_shot_version,
                                     "anchor governance global archived shot version subject");
    require_exact_governance_subject(global_subjects,
                                     shot_version_identity,
                                     current_shot_version,
                                     "anchor governance global current shot version subject");
    require_exact_governance_subject(global_subjects,
                                     child->to_ref(),
                                     child->to_ref().with_version(child->version().version_id),
                                     "anchor governance global child composition subject");

    auto missing_project_subjects = model.governance_subjects_for_project({});
    require(!missing_project_subjects.ok(),
            "anchor governance nil project lookup should fail");
    require_error(missing_project_subjects.error(),
                  StatusCode::InvalidArgument,
                  "project anchor id cannot be nil",
                  "anchor governance nil project lookup");

    auto missing_timeline_subjects = model.governance_subjects_for_timeline({});
    require(!missing_timeline_subjects.ok(),
            "anchor governance nil timeline lookup should fail");
    require_error(missing_timeline_subjects.error(),
                  StatusCode::InvalidArgument,
                  "timeline anchor id cannot be nil",
                  "anchor governance nil timeline lookup");

    auto missing_history_subjects = model.governance_subjects_for_history({});
    require(!missing_history_subjects.ok(),
            "anchor governance nil history lookup should fail");
    require_error(missing_history_subjects.error(),
                  StatusCode::InvalidArgument,
                  "history anchor id cannot be nil",
                  "anchor governance nil history lookup");

    auto missing_delivery_subjects = model.governance_subjects_for_delivery({});
    require(!missing_delivery_subjects.ok(),
            "anchor governance nil delivery lookup should fail");
    require_error(missing_delivery_subjects.error(),
                  StatusCode::InvalidArgument,
                  "delivery anchor id cannot be nil",
                  "anchor governance nil delivery lookup");
}

void assert_composition_formal_embeds_version_history() {
    const StableId project_id = StableId::generate();
    const StableId timeline_id = StableId::generate();
    const StableId history_id = StableId::generate();
    const StableId delivery_id = StableId::generate();

    const auto route = make_route(project_id, timeline_id, history_id, delivery_id);
    const auto parent_graph = node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                                      StableId::generate(),
                                                      StableId::generate(),
                                                      "hola.node.GraphDocument",
                                                      "hola.node.graph_document");
    const auto child_graph = node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                                     StableId::generate(),
                                                     StableId::generate(),
                                                     "hola.node.GraphDocument",
                                                     "hola.node.graph_document");

    CompositingProjectDatabase database;
    CompositingGovernanceRules rules;
    rules.require_project_binding = true;
    rules.require_graph_document_binding = true;
    database.set_rules(rules);

    CompositionAssetCreateInfo parent_info;
    parent_info.name = "VersionedParent";
    parent_info.graph_document = parent_graph;
    parent_info.lifecycle_route = route;
    parent_info.sequence_roundtrip = SequenceRoundtripBinding{};
    parent_info.sequence_roundtrip->sequence =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");
    parent_info.sequence_roundtrip->mode = SequenceRoundtripMode::Bidirectional;
    parent_info.sequence_roundtrip->time_map = make_time_map();

    auto parent = require_ok(database.create_composition(parent_info),
                             "composition version history parent creation failed");
    const StableId archived_version_id = parent->version().version_id;
    const StableId archived_roundtrip_id = parent->sequence_roundtrip()->binding_id;
    const auto archived_composition_version =
        require_ok(parent->version_ref(archived_version_id),
                   "composition version history archived composition ref failed");

    CompositionAssetCreateInfo child_info;
    child_info.name = "VersionedChild";
    child_info.graph_document = child_graph;
    child_info.lifecycle_route = route;
    auto child = require_ok(database.create_composition(child_info),
                            "composition version history child creation failed");

    NestedCompositionLink archived_nested;
    archived_nested.composition = child->to_ref().with_version(child->version().version_id);
    archived_nested.time_map = make_time_map();
    const StableId archived_nested_id = archived_nested.link_id;
    require_ok(database.bind_nested_composition(parent->object_id(), archived_nested),
               "composition version history archived nested binding failed");

    ShotContainerCreateInfo shot_info;
    shot_info.shot_code = "SHOT_VERSIONED_0010";
    shot_info.description = "composition version history";
    shot_info.lifecycle_route = route;
    auto shot = require_ok(database.create_shot(shot_info),
                           "composition version history shot creation failed");

    ShotVersionCreateInfo archived_shot_version_info;
    archived_shot_version_info.composition = archived_composition_version;
    const StableId archived_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                archived_shot_version_info),
                   "composition version history archived shot version creation failed");
    require_ok(shot->set_delivery_version(archived_shot_version_id),
               "composition version history archived shot delivery selection failed");

    require_ok(parent->fork_version("version-history-current"),
               "composition version history parent fork failed");
    require_ok(database.clear_sequence_roundtrip(parent->object_id()),
               "composition version history roundtrip clear failed");
    require_ok(database.remove_nested_composition_instance(parent->object_id(), archived_nested_id),
               "composition version history nested removal failed");

    const StableId current_version_id = parent->version().version_id;
    const auto current_composition_version =
        require_ok(parent->version_ref(current_version_id),
                   "composition version history current composition ref failed");

    ShotVersionCreateInfo current_shot_version_info;
    current_shot_version_info.composition = current_composition_version;
    current_shot_version_info.parent_version_id = archived_shot_version_id;
    const StableId current_shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(),
                                                current_shot_version_info),
                   "composition version history current shot version creation failed");
    require_ok(shot->set_current_version(current_shot_version_id),
               "composition version history current shot version selection failed");
    require_ok(shot->set_delivery_version(current_shot_version_id),
               "composition version history current shot delivery selection failed");

    CompositingObjectModel model(database);
    require_ok(model.validate(), "composition version history object model validation failed");

    const auto archived_version_formal =
        require_ok(model.composition_version(parent->object_id(), archived_version_id),
                   "composition version history archived version projection failed");
    require(archived_version_formal.archived,
            "composition version history archived version should be marked archived");
    require(!archived_version_formal.current,
            "composition version history archived version should not be marked current");
    require(archived_version_formal.parent_composition_version_id.is_nil(),
            "composition version history archived root version should not have a parent");
    require(archived_version_formal.sequence_roundtrip_binding_id == archived_roundtrip_id,
            "composition version history archived version should keep the archived roundtrip binding");
    require(contains_id(archived_version_formal.nested_composition_link_ids, archived_nested_id),
            "composition version history archived version should keep the archived nested link id");
    require(contains_id(archived_version_formal.child_composition_ids, child->object_id()),
            "composition version history archived version should keep the archived child composition id");
    require(contains_id(archived_version_formal.shot_ids, shot->object_id()),
            "composition version history archived version should keep the archived shot relationship");
    require(archived_version_formal.shot_deliveries.empty(),
            "composition version history archived version should not expose delivery shots after delivery moved");

    const auto current_version_formal =
        require_ok(model.composition_version(parent->object_id(), current_version_id),
                   "composition version history current version projection failed");
    require(current_version_formal.current,
            "composition version history current version should be marked current");
    require(!current_version_formal.archived,
            "composition version history current version should not be marked archived");
    require(current_version_formal.parent_composition_version_id == archived_version_id,
            "composition version history current version should point at the archived parent version");
    require(current_version_formal.sequence_roundtrip_binding_id.is_nil(),
            "composition version history current version should drop the cleared roundtrip binding");
    require(current_version_formal.nested_composition_link_ids.empty(),
            "composition version history current version should not keep removed nested links");
    require(current_version_formal.child_composition_ids.empty(),
            "composition version history current version should not keep removed nested child ids");
    require(contains_id(current_version_formal.shot_ids, shot->object_id()),
            "composition version history current version should keep the current shot relationship");
    require(current_version_formal.shot_deliveries.size() == 1,
            "composition version history current version should expose the selected delivery shot");
    require(current_version_formal.shot_deliveries.front().shot_id == shot->object_id(),
            "composition version history current version delivery should preserve the shot identity");
    require(current_version_formal.shot_deliveries.front().shot_version_id == current_shot_version_id,
            "composition version history current version delivery should select the delivery shot version");
    require(current_version_formal.shot_deliveries.front().composition_version.matches_exact(
                current_composition_version),
            "composition version history current version delivery should target the current exact composition version");

    const auto archived_child_versions =
        require_ok(model.child_composition_versions(parent->object_id(), archived_version_id),
                   "composition version history archived child version lookup failed");
    require(archived_child_versions.size() == 1,
            "composition version history archived child version lookup should expose the nested child version");
    require(require_selected_composition_version(archived_child_versions,
                                                child->version().version_id,
                                                "composition version history archived child version lookup")
                .composition.matches(child->to_ref()),
            "composition version history archived child version lookup should target the nested child identity");

    const auto current_child_versions =
        require_ok(model.child_composition_versions(parent->object_id(), current_version_id),
                   "composition version history current child version lookup failed");
    require(current_child_versions.empty(),
            "composition version history current child version lookup should not keep removed nested children");

    const auto parent_versions_for_child =
        require_ok(model.parent_composition_versions(child->object_id(),
                                                     child->version().version_id),
                   "composition version history child parent version lookup failed");
    require(parent_versions_for_child.size() == 1,
            "composition version history child parent version lookup should expose the archived parent version");
    require(require_selected_composition_version(parent_versions_for_child,
                                                archived_version_id,
                                                "composition version history child parent version lookup")
                .composition.matches(parent->to_ref()),
            "composition version history child parent version lookup should target the parent identity");

    const auto version_history =
        require_ok(model.composition_versions(parent->object_id()),
                   "composition version history list projection failed");
    require(version_history.size() == 2,
            "composition version history list should expose both archived and current versions");
    require(require_selected_composition_version(version_history,
                                                archived_version_id,
                                                "composition version history list archived")
                .archived,
            "composition version history list should expose the archived version flag");
    require(require_selected_composition_version(version_history,
                                                current_version_id,
                                                "composition version history list current")
                .current,
            "composition version history list should expose the current version flag");

    const auto archived_formal =
        require_ok(model.composition(parent->object_id(), archived_version_id),
                   "composition version history archived composition projection failed");
    require(archived_formal.current_version_id == current_version_id,
            "composition version history archived composition projection should expose the current version id");
    require(archived_formal.archived_versions.empty(),
            "composition version history archived composition projection should exclude the selected archived version from archived boundaries");
    require(archived_formal.versions.size() == 2,
            "composition version history archived composition projection should embed the full version history");
    require(require_selected_composition_version(archived_formal,
                                                archived_version_id,
                                                "composition version history archived embedded version")
                .archived,
            "composition version history archived composition projection should keep the archived embedded version");
    require(require_selected_composition_version(archived_formal,
                                                current_version_id,
                                                "composition version history current embedded version from archived selection")
                .current,
            "composition version history archived composition projection should keep the current embedded version");

    const auto current_formal =
        require_ok(model.composition(parent->object_id(), current_version_id),
                   "composition version history current composition projection failed");
    require(current_formal.current_version_id == current_version_id,
            "composition version history current composition projection should expose the current version id");
    require(current_formal.archived_versions.size() == 1 &&
                current_formal.archived_versions.front().version_id == archived_version_id,
            "composition version history current composition projection should retain the archived boundary");
    require(current_formal.versions.size() == 2,
            "composition version history current composition projection should embed the full version history");
    require(require_selected_composition_version(current_formal,
                                                current_version_id,
                                                "composition version history current embedded version")
                .current,
            "composition version history current composition projection should keep the current embedded version");
    require(require_selected_composition_version(current_formal,
                                                current_version_id,
                                                "composition version history current embedded version delivery")
                .shot_deliveries.size() == 1,
            "composition version history current embedded version should mirror delivery shots");
    require(require_selected_composition_version(current_formal,
                                                archived_version_id,
                                                "composition version history archived embedded version delivery")
                .shot_deliveries.empty(),
            "composition version history archived embedded version should drop moved delivery shots");
    require(current_formal.shot_deliveries.size() == 1,
            "composition version history current composition projection should expose the selected delivery shot");
    require(current_formal.shot_deliveries.front().shot_id == shot->object_id(),
            "composition version history current delivery should preserve the shot identity");
    require(current_formal.shot_deliveries.front().shot_version_id == current_shot_version_id,
            "composition version history current delivery should select the current delivery shot version");
    require(current_formal.shot_deliveries.front().composition_version.matches_exact(
                current_composition_version),
            "composition version history current delivery should target the current exact composition version");

    const auto archived_formal_after_delivery_switch =
        require_ok(model.composition(parent->object_id(), archived_version_id),
                   "composition version history archived composition delivery projection failed");
    require(archived_formal_after_delivery_switch.shot_deliveries.empty(),
            "composition version history archived composition projection should not expose deliveries after the shot delivery moved to the current version");

    auto invalid_archived_boundary_formal = archived_formal;
    invalid_archived_boundary_formal.archived_versions.push_back(archived_formal.version);
    auto invalid_archived_boundary_status = invalid_archived_boundary_formal.validate();
    require(!invalid_archived_boundary_status.ok(),
            "composition version history formal validation should reject archived boundary collections that include the selected version");
    require_error(
        invalid_archived_boundary_status.error(),
        StatusCode::FailedPrecondition,
        "archived composition versions cannot include the selected composition version",
                  "composition version history archived boundary validation");
}

void assert_sequence_reverse_lookup_exposes_formal_roundtrips() {
    CompositingProjectDatabase database;

    const auto sequence_identity =
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.Sequence",
                                "hola.timeline.sequence");

    CompositionAssetCreateInfo composition_info;
    composition_info.name = "SequenceReverseLookup";
    composition_info.sequence_roundtrip = SequenceRoundtripBinding{};
    composition_info.sequence_roundtrip->sequence = sequence_identity;
    composition_info.sequence_roundtrip->mode = SequenceRoundtripMode::Bidirectional;
    composition_info.sequence_roundtrip->time_map = make_time_map();
    const StableId archived_imported_version_id = StableId::generate();
    const StableId archived_exported_version_id = StableId::generate();
    composition_info.sequence_roundtrip->imported_version_id = archived_imported_version_id;
    composition_info.sequence_roundtrip->exported_version_id = archived_exported_version_id;

    auto composition = require_ok(database.create_composition(composition_info),
                                  "sequence reverse lookup composition creation failed");
    const StableId archived_composition_version_id = composition->version().version_id;
    const StableId archived_roundtrip_binding_id =
        composition->sequence_roundtrip()->binding_id;
    const auto archived_roundtrip_exact =
        make_roundtrip_ref(archived_roundtrip_binding_id, archived_composition_version_id);
    const auto archived_sequence_exact =
        sequence_identity.with_version(archived_exported_version_id);

    require_ok(composition->fork_version("sequence-rebind"),
               "sequence reverse lookup composition fork failed");
    const StableId current_composition_version_id = composition->version().version_id;

    SequenceRoundtripBinding current_roundtrip;
    current_roundtrip.sequence = sequence_identity;
    current_roundtrip.mode = SequenceRoundtripMode::Bidirectional;
    current_roundtrip.time_map = make_time_map();
    const StableId current_imported_version_id = StableId::generate();
    const StableId current_exported_version_id = StableId::generate();
    current_roundtrip.imported_version_id = current_imported_version_id;
    current_roundtrip.exported_version_id = current_exported_version_id;
    const StableId current_roundtrip_binding_id = current_roundtrip.binding_id;

    require_ok(database.bind_sequence_roundtrip(composition->object_id(), current_roundtrip),
               "sequence reverse lookup current roundtrip bind failed");

    CompositingObjectModel model(database);

    const auto versionless_roundtrips =
        require_ok(model.sequence_roundtrips_for_sequence(sequence_identity),
                   "sequence reverse lookup versionless roundtrip query failed");
    require(versionless_roundtrips.size() == 2,
            "sequence reverse lookup versionless roundtrip query should return archived and current matches");
    require(require_selected_roundtrip_formal(versionless_roundtrips,
                                              archived_roundtrip_exact,
                                              "sequence reverse lookup archived roundtrip")
                .sequence_version.matches_exact(archived_sequence_exact),
            "sequence reverse lookup archived roundtrip should expose the archived preferred exact sequence version");
    require(require_selected_roundtrip_formal(
                versionless_roundtrips,
                make_roundtrip_ref(current_roundtrip_binding_id, current_composition_version_id),
                "sequence reverse lookup current roundtrip")
                .sequence_version.matches_exact(
                    sequence_identity.with_version(current_exported_version_id)),
            "sequence reverse lookup current roundtrip should expose the current preferred exact sequence version");

    const auto archived_exact_roundtrips =
        require_ok(model.sequence_roundtrips_for_sequence(archived_sequence_exact),
                   "sequence reverse lookup archived exact roundtrip query failed");
    require(archived_exact_roundtrips.size() == 1,
            "sequence reverse lookup archived exact roundtrip query should select one match");
    require(require_selected_roundtrip_formal(archived_exact_roundtrips,
                                              archived_roundtrip_exact,
                                              "sequence reverse lookup archived exact roundtrip")
                .binding_id == archived_roundtrip_binding_id,
            "sequence reverse lookup archived exact roundtrip query should keep the archived binding");

    const auto versionless_compositions =
        require_ok(model.compositions_for_sequence(sequence_identity),
                   "sequence reverse lookup versionless composition query failed");
    require(versionless_compositions.size() == 2,
            "sequence reverse lookup versionless composition query should return archived and current compositions");
    require(require_selected_composition_formal(
                versionless_compositions,
                composition->to_ref().with_version(archived_composition_version_id),
                "sequence reverse lookup archived composition")
                .sequence_roundtrip.has_value(),
            "sequence reverse lookup archived composition should keep the archived roundtrip");
    require(require_selected_composition_formal(
                versionless_compositions,
                composition->to_ref().with_version(current_composition_version_id),
                "sequence reverse lookup current composition")
                .sequence_roundtrip.has_value(),
            "sequence reverse lookup current composition should keep the current roundtrip");

    const auto versionless_composition_versions =
        require_ok(model.composition_versions_for_sequence(sequence_identity),
                   "sequence reverse lookup versionless composition version query failed");
    require(versionless_composition_versions.size() == 2,
            "sequence reverse lookup versionless composition version query should return archived and current versions");
    require(require_selected_composition_version(versionless_composition_versions,
                                                archived_composition_version_id,
                                                "sequence reverse lookup archived composition version")
                .sequence_roundtrip_binding_id == archived_roundtrip_binding_id,
            "sequence reverse lookup archived composition version should keep the archived roundtrip binding");
    require(require_selected_composition_version(versionless_composition_versions,
                                                current_composition_version_id,
                                                "sequence reverse lookup current composition version")
                .sequence_roundtrip_binding_id == current_roundtrip_binding_id,
            "sequence reverse lookup current composition version should keep the current roundtrip binding");

    const auto current_exact_compositions =
        require_ok(model.compositions_for_sequence(
                       sequence_identity.with_version(current_exported_version_id)),
                   "sequence reverse lookup current exact composition query failed");
    require(current_exact_compositions.size() == 1,
            "sequence reverse lookup current exact composition query should select one composition");
    require(require_selected_composition_formal(
                current_exact_compositions,
                composition->to_ref().with_version(current_composition_version_id),
                "sequence reverse lookup current exact composition")
                .sequence_roundtrip->binding_id == current_roundtrip_binding_id,
            "sequence reverse lookup current exact composition should resolve the current binding");

    const auto current_exact_composition_versions =
        require_ok(model.composition_versions_for_sequence(
                       sequence_identity.with_version(current_exported_version_id)),
                   "sequence reverse lookup current exact composition version query failed");
    require(current_exact_composition_versions.size() == 1,
            "sequence reverse lookup current exact composition version query should select one version");
    require(require_selected_composition_version(
                current_exact_composition_versions,
                current_composition_version_id,
                "sequence reverse lookup current exact composition version")
                .current,
            "sequence reverse lookup current exact composition version should resolve the current version");

    auto missing_sequence_roundtrips =
        model.sequence_roundtrips_for_sequence(sequence_identity.with_version(StableId::generate()));
    require(!missing_sequence_roundtrips.ok(),
            "sequence reverse lookup should fail when no exact sequence version matches");
    require_error(missing_sequence_roundtrips.error(),
                  StatusCode::NotFound,
                  "sequence roundtrip binding was not found for sequence",
                  "sequence reverse lookup missing exact version");
}

void assert_shot_version_formal_discovers_lineage_approval() {
    auto approval_hub = std::make_shared<effects::ApprovalGovernanceHub>();
    CompositingProjectDatabase database(approval_hub);

    auto composition = require_ok(database.create_composition(),
                                  "shot version formal discovery composition creation failed");

    auto shot = require_ok(database.create_shot(),
                           "shot version formal discovery shot creation failed");
    ShotVersionCreateInfo shot_version_info;
    shot_version_info.composition =
        composition->to_ref().with_version(composition->version().version_id);
    const StableId shot_version_id =
        require_ok(database.append_shot_version(shot->object_id(), shot_version_info),
                   "shot version formal discovery shot version append failed");
    require_ok(shot->set_current_version(shot_version_id),
               "shot version formal discovery set current failed");
    require_ok(shot->set_delivery_version(shot_version_id),
               "shot version formal discovery set delivery failed");

    const StableId lineage_ticket_id =
        require_ok(database.open_shot_version_identity_ticket(shot->object_id(),
                                                              "shot-lineage-review"),
                   "shot version formal discovery lineage ticket creation failed");
    require_ok(database.set_approval_ticket_state(lineage_ticket_id,
                                                  effects::ApprovalState::InReview),
               "shot version formal discovery lineage ticket state update failed");

    const auto external_lineage_ticket =
        require_ok(approval_hub->create_ticket(shot->shot_version_identity_ref(),
                                               "external-shot-lineage-review"),
                   "shot version formal discovery external lineage ticket creation failed");
    require_ok(database.attach_shot_version_identity_ticket(shot->object_id(),
                                                            external_lineage_ticket->ticket_id),
               "shot version formal discovery external lineage ticket attach failed");
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    require_ok(database.set_approval_ticket_state(external_lineage_ticket->ticket_id,
                                                  effects::ApprovalState::ChangesRequested),
               "shot version formal discovery external lineage ticket state update failed");

    require(require_ok(database.approval_state_for_shot_version(shot->object_id(),
                                                                shot_version_id),
                       "shot version formal discovery approval state lookup failed") ==
                effects::ApprovalState::ChangesRequested,
            "shot version formal discovery approval state should include lineage tickets");

    const auto manifest =
        require_ok(database.build_shot_version_governance_manifest(shot->object_id(),
                                                                   shot_version_id),
                   "shot version formal discovery governance manifest failed");
    require(manifest.formal_approval_ticket_ids.size() == 2 &&
                manifest.formal_approval_ticket_ids.front() == lineage_ticket_id &&
                manifest.formal_approval_ticket_ids.back() ==
                    external_lineage_ticket->ticket_id,
            "shot version formal discovery manifest should expose both lineage formal tickets");
    require(manifest.exact_version_approval_ticket_ids.empty(),
            "shot version formal discovery manifest should keep exact shot-version approvals empty");
    require(manifest.approval_ticket_ids.size() == 2 &&
                manifest.approval_ticket_ids.front() == lineage_ticket_id &&
                manifest.approval_ticket_ids.back() == external_lineage_ticket->ticket_id,
            "shot version formal discovery manifest should merge lineage tickets");
    require(manifest.approval_state == effects::ApprovalState::ChangesRequested,
            "shot version formal discovery manifest should resolve the latest lineage approval state");

    CompositingObjectModel model(database);
    const auto shot_version_formal =
        require_ok(model.shot_version(shot->object_id(), shot_version_id),
                   "shot version formal discovery formal lookup failed");
    require(shot_version_formal.approval.has_attached_ticket(lineage_ticket_id),
            "shot version formal discovery formal shot version should expose the lineage ticket");
    require(shot_version_formal.approval.has_attached_ticket(external_lineage_ticket->ticket_id),
            "shot version formal discovery formal shot version should expose the externally attached lineage ticket");
    require(shot_version_formal.approval.resolved_state == effects::ApprovalState::ChangesRequested,
            "shot version formal discovery formal shot version should resolve the latest lineage approval state");
    require(shot_version_formal.approval.bindings.size() == 2,
            "shot version formal discovery formal shot version should expose both lineage bindings");
    const auto* latest_lineage_binding = shot_version_formal.approval.latest_binding();
    require(latest_lineage_binding != nullptr,
            "shot version formal discovery formal shot version should expose the latest lineage binding");
    require(latest_lineage_binding->ticket_id == external_lineage_ticket->ticket_id,
            "shot version formal discovery formal shot version should expose the latest externally attached lineage ticket");
    require(latest_lineage_binding->attached_to_formal_object,
            "shot version formal discovery formal shot version should mark lineage tickets as formal-object attachments");
    require(!latest_lineage_binding->attached_to_exact_object,
            "shot version formal discovery formal shot version should not mark lineage tickets as exact-object attachments");
    require(!latest_lineage_binding->exact_target,
            "shot version formal discovery formal shot version should keep lineage tickets versionless");
    require(latest_lineage_binding->target.matches(shot->shot_version_identity_ref()),
            "shot version formal discovery formal shot version should target the shot-version identity");

    const auto relationships =
        require_ok(database.shot_version_relationships(shot->object_id()),
                   "shot version formal discovery relationship lookup failed");
    require(relationships.size() == 1,
            "shot version formal discovery relationship lookup should expose one shot version");
    require(relationships.front().formal_approval_ticket_ids.size() == 2 &&
                relationships.front().formal_approval_ticket_ids.front() == lineage_ticket_id &&
                relationships.front().formal_approval_ticket_ids.back() ==
                    external_lineage_ticket->ticket_id,
            "shot version formal discovery relationship should keep lineage tickets in the formal bucket");
    require(relationships.front().exact_version_approval_ticket_ids.empty(),
            "shot version formal discovery relationship should keep exact approvals empty");
    require(relationships.front().approval_ticket_ids.size() == 2 &&
                relationships.front().approval_ticket_ids.front() == lineage_ticket_id &&
                relationships.front().approval_ticket_ids.back() ==
                    external_lineage_ticket->ticket_id,
            "shot version formal discovery relationship should merge lineage tickets");
    require(relationships.front().approval_state == effects::ApprovalState::ChangesRequested,
            "shot version formal discovery relationship should resolve the latest lineage approval state");

    const auto delivery_manifest =
        require_ok(database.build_shot_delivery_manifest(shot->object_id()),
                   "shot version formal discovery delivery manifest failed");
    require(delivery_manifest.formal_approval_ticket_ids.size() == 2 &&
                delivery_manifest.formal_approval_ticket_ids.front() == lineage_ticket_id &&
                delivery_manifest.formal_approval_ticket_ids.back() ==
                    external_lineage_ticket->ticket_id,
            "shot version formal discovery delivery manifest should keep lineage approvals in the formal bucket");
    require(delivery_manifest.exact_version_approval_ticket_ids.empty(),
            "shot version formal discovery delivery manifest should keep exact shot-version approvals empty");
    require(delivery_manifest.approval_ticket_ids.size() == 2 &&
                delivery_manifest.approval_ticket_ids.front() == lineage_ticket_id &&
                delivery_manifest.approval_ticket_ids.back() ==
                    external_lineage_ticket->ticket_id,
            "shot version formal discovery delivery manifest should merge lineage tickets");
    require(delivery_manifest.approval_state == effects::ApprovalState::ChangesRequested,
            "shot version formal discovery delivery manifest should resolve the latest lineage approval state");

    const auto delivery_formal =
        require_ok(model.shot_delivery(shot->object_id()),
                   "shot version formal discovery delivery formal lookup failed");
    require(delivery_formal.shot_version_identity.matches(shot->shot_version_identity_ref()),
            "shot version formal discovery delivery formal should expose the shot-version identity");
    require(delivery_formal.approval.formal_approval_ticket_ids.size() == 2 &&
                delivery_formal.approval.formal_approval_ticket_ids.front() == lineage_ticket_id &&
                delivery_formal.approval.formal_approval_ticket_ids.back() ==
                    external_lineage_ticket->ticket_id,
            "shot version formal discovery delivery formal should keep lineage approvals in the formal bucket");
    require(delivery_formal.approval.exact_version_approval_ticket_ids.empty(),
            "shot version formal discovery delivery formal should keep exact shot-version approvals empty");
    require(delivery_formal.approval.attached_ticket_ids.size() == 2 &&
                delivery_formal.approval.attached_ticket_ids.front() == lineage_ticket_id &&
                delivery_formal.approval.attached_ticket_ids.back() ==
                    external_lineage_ticket->ticket_id,
            "shot version formal discovery delivery formal should merge lineage approvals");
    require(delivery_formal.approval.resolved_state == effects::ApprovalState::ChangesRequested,
            "shot version formal discovery delivery formal should resolve the latest lineage approval state");
    require(delivery_formal.approval.bindings.size() == 2,
            "shot version formal discovery delivery formal should expose both lineage bindings");
    const auto* latest_delivery_binding = delivery_formal.approval.latest_binding();
    require(latest_delivery_binding != nullptr,
            "shot version formal discovery delivery formal should expose the latest lineage binding");
    require(latest_delivery_binding->ticket_id == external_lineage_ticket->ticket_id,
            "shot version formal discovery delivery formal should expose the latest externally attached lineage ticket");
    require(latest_delivery_binding->attached_to_formal_object,
            "shot version formal discovery delivery formal should mark lineage tickets as formal-object attachments");
    require(!latest_delivery_binding->attached_to_exact_object,
            "shot version formal discovery delivery formal should not mark lineage tickets as exact-object attachments");
    require(latest_delivery_binding->target.matches(shot->shot_version_identity_ref()),
            "shot version formal discovery delivery formal should target the shot-version identity");
}

} // namespace

int main() {
    assert_public_compositing_object_refs();
    assert_public_shot_object_refs();
    assert_formal_compositing_object_model();
    assert_shot_formal_embedded_ancestry_validation();
    assert_archived_shot_container_indexes();
    assert_shot_container_version_history_formalization();
    assert_archived_composition_indexes_and_projection();
    assert_composition_formal_external_approval_attach();
    assert_composition_approval_supersession_preserves_effective_binding();
    assert_shot_formal_external_approval_attach();
    assert_approval_attach_rejects_target_mismatch();
    assert_archived_composition_exact_version_external_approval_attach();
    assert_roundtrip_and_nested_governance_subjects_track_binding_local_boundaries();
    assert_current_roundtrip_and_nested_external_approval_attach();
    assert_roundtrip_exact_approval_supersession_preserves_effective_binding();
    assert_archived_roundtrip_and_nested_external_approval_attach();
    assert_roundtrip_and_nested_validate_discovered_ticket_targets();
    assert_current_composition_exact_version_external_approval_attach();
    assert_current_composition_governance_manifest_exact_version_external_approval_attach();
    assert_current_shot_container_exact_version_external_approval_attach();
    assert_archived_shot_container_exact_version_external_approval_attach();
    assert_shot_delivery_manifest_ignores_selected_composition_approvals();
    assert_archived_shot_governance_manifest_exact_version_approval_attach();
    assert_current_shot_governance_manifest_exact_version_external_approval_attach();
    assert_shot_version_governance_manifest_exact_version_external_approval_attach();
    assert_unified_compositing_governance_subjects();
    assert_database_approval_state_resolves_formal_targets_to_live_versions();
    assert_database_approval_state_rejects_mismatched_approved_versions();
    assert_unified_governance_ticket_reverse_lookup_supports_archived_exact_targets();
    assert_rebinding_sequence_roundtrip_cleans_replaced_live_approval_tickets();
    assert_remove_nested_instance_cleans_replaced_live_approval_tickets();
    assert_remove_composition_cleans_embedded_approval_tickets();
    assert_remove_composition_rejects_archived_nested_references();
    assert_remove_shot_cleans_embedded_approval_tickets();
    assert_anchor_governance_subject_queries();
    assert_composition_formal_embeds_version_history();
    assert_sequence_reverse_lookup_exposes_formal_roundtrips();
    assert_shot_version_formal_discovers_lineage_approval();
    std::cout << "compositing_object_model_smoke_ok" << std::endl;
    return 0;
}
