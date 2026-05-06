#include "hola/compositing/composition_asset.h"

#include "hola/core/object_registry.h"
#include "hola/core/type_meta.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace hola::compositing {
namespace {

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Metadata registration is best-effort only.
    }
}

Result<void> validate_ticket_ids(const std::vector<StableId>& ticket_ids,
                                 std::string_view domain) {
    std::vector<StableId> unique_ids;
    unique_ids.reserve(ticket_ids.size());
    for (const auto& ticket_id : ticket_ids) {
        if (ticket_id.is_nil()) {
            return Status::invalid_argument("approval ticket id cannot be nil", std::string(domain));
        }
        if (std::find(unique_ids.begin(), unique_ids.end(), ticket_id) != unique_ids.end()) {
            return Status(StatusCode::AlreadyExists,
                          "approval ticket id is duplicated",
                          std::string(domain));
        }
        unique_ids.push_back(ticket_id);
    }
    return {};
}

Result<void> validate_archived_snapshots(
    const StableId& composition_object_id,
    const std::vector<node::VersionBoundary>& archived_versions,
    const std::vector<CompositionVersionSnapshot>& archived_snapshots,
    std::string_view domain) {
    if (archived_versions.size() != archived_snapshots.size()) {
        return Status::failed_precondition(
            "archived composition version boundaries must match archived snapshots",
            std::string(domain));
    }
    for (size_t index = 0; index < archived_snapshots.size(); ++index) {
        const auto& boundary = archived_versions[index];
        const auto& snapshot = archived_snapshots[index];
        if (snapshot.version.version_id != boundary.version_id ||
            snapshot.version.lineage_id != boundary.lineage_id) {
            return Status::failed_precondition(
                "archived composition snapshot does not match its version boundary",
                std::string(domain));
        }
        HOLA_TRY(snapshot.validate(composition_object_id));
    }
    return {};
}

} // namespace

node::ObjectRef make_roundtrip_ref(const StableId& binding_id, const StableId& version_id) {
    return node::make_internal_ref(node::ObjectKind::CompositionRoundtrip,
                                   binding_id,
                                   version_id,
                                   "hola.compositing.SequenceRoundtrip",
                                   "hola.compositing.sequence_roundtrip");
}

node::ObjectRef make_nested_ref(const StableId& link_id, const StableId& version_id) {
    return node::make_internal_ref(node::ObjectKind::NestedComposition,
                                   link_id,
                                   version_id,
                                   "hola.compositing.NestedCompositionLink",
                                   "hola.compositing.nested_composition");
}

bool SequenceRoundtripBinding::is_configured() const {
    return sequence.is_valid() && mode != SequenceRoundtripMode::Detached;
}

bool SequenceRoundtripBinding::matches_binding(const StableId& id) const {
    return binding_id == id;
}

bool SequenceRoundtripBinding::matches_sequence(const node::ObjectRef& object) const {
    return sequence.matches(object);
}

bool SequenceRoundtripBinding::can_pull() const {
    return mode == SequenceRoundtripMode::PullFromSequence || mode == SequenceRoundtripMode::Bidirectional;
}

bool SequenceRoundtripBinding::can_push() const {
    return mode == SequenceRoundtripMode::PushToSequence || mode == SequenceRoundtripMode::Bidirectional;
}

Result<void> SequenceRoundtripBinding::validate() const {
    if (binding_id.is_nil()) {
        return Status::invalid_argument("sequence roundtrip binding id cannot be nil", "compositing.composition_asset");
    }
    HOLA_TRY(sequence.validate());
    if (sequence.kind != node::ObjectKind::Sequence) {
        return Status::failed_precondition("sequence roundtrip binding must reference a sequence object", "compositing.composition_asset");
    }
    if (mode == SequenceRoundtripMode::Detached) {
        return Status::failed_precondition("sequence roundtrip binding must be configured to exchange with a sequence", "compositing.composition_asset");
    }
    if (!time_map.is_valid()) {
        return Status::failed_precondition("sequence roundtrip time map is invalid", "compositing.composition_asset");
    }
    return {};
}

bool NestedCompositionLink::matches(const CompositionRef& object) const {
    return composition.matches(object);
}

bool NestedCompositionLink::matches_link(const StableId& id) const {
    return link_id == id;
}

Result<void> NestedCompositionLink::validate() const {
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil", "compositing.composition_asset");
    }
    HOLA_TRY(composition.validate());
    if (composition.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition("nested composition link must reference a composition object", "compositing.composition_asset");
    }
    if (composition.is_internal() && !composition.has_version()) {
        return Status::failed_precondition(
            "nested composition link must reference an exact composition version",
            "compositing.composition_asset");
    }
    if (!time_map.is_valid()) {
        return Status::failed_precondition("nested composition time map is invalid", "compositing.composition_asset");
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(validate_ticket_ids(formal_approval_ticket_ids, "compositing.composition_asset"));
    HOLA_TRY(validate_ticket_ids(exact_version_approval_ticket_ids, "compositing.composition_asset"));
    return {};
}

Result<void> CompositionVersionSnapshot::validate(const StableId& object_id) const {
    if (!version.is_valid() || version.lineage_id != object_id) {
        return Status::failed_precondition("composition version snapshot boundary is invalid", "compositing.composition_asset");
    }
    if (name.empty()) {
        return Status::invalid_argument("composition name cannot be empty", "compositing.composition_asset");
    }
    if (width <= 0 || height <= 0) {
        return Status::invalid_argument("composition canvas dimensions must be positive", "compositing.composition_asset");
    }
    if (frame_rate <= Rational()) {
        return Status::invalid_argument("composition frame rate must be positive", "compositing.composition_asset");
    }
    if (duration <= Rational()) {
        return Status::invalid_argument("composition duration must be positive", "compositing.composition_asset");
    }
    if (graph_document.is_valid()) {
        HOLA_TRY(graph_document.validate());
        if (graph_document.kind != node::ObjectKind::NodeGraphDocument) {
            return Status::failed_precondition("composition graph document must reference a node graph document", "compositing.composition_asset");
        }
        if (!graph_document.has_version()) {
            return Status::failed_precondition(
                "composition graph document binding must reference an exact graph document version",
                "compositing.composition_asset");
        }
    }
    if (sequence_roundtrip.has_value()) HOLA_TRY(sequence_roundtrip->validate());
    HOLA_TRY(validate_ticket_ids(approval_ticket_ids, "compositing.composition_asset"));

    std::vector<StableId> nested_ids;
    nested_ids.reserve(nested_compositions.size());
    for (const auto& link : nested_compositions) {
        HOLA_TRY(link.validate());
        if (std::find(nested_ids.begin(), nested_ids.end(), link.link_id) != nested_ids.end()) {
            return Status(StatusCode::AlreadyExists,
                          "nested composition link ids must be unique within a composition version",
                          "compositing.composition_asset");
        }
        nested_ids.push_back(link.link_id);
    }
    if (lifecycle_route.is_bound()) HOLA_TRY(lifecycle_route.validate());
    return {};
}

CompositionAsset::CompositionAsset()
    : object_id_(StableId::generate())
    , version_(node::make_initial_version("initial")) {
    version_.lineage_id = object_id_;
}

CompositionAsset::CompositionAsset(std::string name)
    : CompositionAsset() {
    name_ = std::move(name);
}

const node::VersionBoundary* CompositionAsset::find_version(const StableId& version_id) const {
    if (version_id.is_nil()) return nullptr;
    if (version_.version_id == version_id) return &version_;
    auto it = std::find_if(archived_versions_.begin(), archived_versions_.end(),
                           [&](const node::VersionBoundary& boundary) { return boundary.version_id == version_id; });
    return it == archived_versions_.end() ? nullptr : &(*it);
}

Result<CompositionRef> CompositionAsset::version_ref(const StableId& version_id) const {
    const auto* boundary = find_version(version_id);
    if (boundary == nullptr) {
        return Status::not_found("composition version not found", "compositing.composition_asset");
    }
    return node::make_internal_ref(node::ObjectKind::Composition,
                                   object_id_,
                                   boundary->version_id,
                                   "hola.compositing.Composition",
                                   "hola.compositing.composition");
}

Result<CompositionVersionSnapshot> CompositionAsset::version_snapshot(const StableId& version_id) const {
    if (version_id.is_nil()) {
        return Status::invalid_argument("composition version id cannot be nil", "compositing.composition_asset");
    }
    if (version_id == version_.version_id) return current_version_snapshot();
    const auto* snapshot = find_archived_version_snapshot(version_id);
    if (snapshot == nullptr) {
        return Status::not_found("composition version snapshot not found", "compositing.composition_asset");
    }
    return *snapshot;
}

CompositionVersionSnapshot CompositionAsset::current_version_snapshot() const {
    return capture_version_snapshot();
}

Result<void> CompositionAsset::fork_version(std::string_view label) {
    archived_versions_.push_back(version_);
    archived_version_snapshots_.push_back(capture_version_snapshot());
    current_version_approval_ticket_ids_.clear();
    for (auto& link : nested_compositions_) {
        link.exact_version_approval_ticket_ids.clear();
    }
    version_ = node::make_next_version(version_, label);
    version_.lineage_id = object_id_;
    changed.emit();
    return {};
}

void CompositionAsset::set_name(std::string name) {
    name_ = std::move(name);
    changed.emit();
}

Result<void> CompositionAsset::set_canvas(i32 width, i32 height) {
    if (width <= 0 || height <= 0) {
        return Status::invalid_argument("composition canvas dimensions must be positive", "compositing.composition_asset");
    }
    width_ = width;
    height_ = height;
    changed.emit();
    return {};
}

Result<void> CompositionAsset::set_frame_rate(const Rational& frame_rate) {
    if (frame_rate <= Rational()) {
        return Status::invalid_argument("composition frame rate must be positive", "compositing.composition_asset");
    }
    frame_rate_ = frame_rate;
    changed.emit();
    return {};
}

Result<void> CompositionAsset::set_duration(const Rational& duration) {
    if (duration <= Rational()) {
        return Status::invalid_argument("composition duration must be positive", "compositing.composition_asset");
    }
    duration_ = duration;
    changed.emit();
    return {};
}

Result<void> CompositionAsset::bind_graph_document(const node::ObjectRef& graph_document) {
    HOLA_TRY(graph_document.validate());
    if (graph_document.kind != node::ObjectKind::NodeGraphDocument) {
        return Status::failed_precondition("composition graph document must reference a node graph document", "compositing.composition_asset");
    }
    if (!graph_document.has_version()) {
        return Status::failed_precondition(
            "composition graph document binding must reference an exact graph document version",
            "compositing.composition_asset");
    }
    graph_document_ = graph_document;
    changed.emit();
    return {};
}

Result<void> CompositionAsset::bind_sequence_roundtrip(SequenceRoundtripBinding binding) {
    HOLA_TRY(binding.validate());
    sequence_roundtrip_ = std::move(binding);
    changed.emit();
    return {};
}

void CompositionAsset::clear_sequence_roundtrip() {
    sequence_roundtrip_.reset();
    changed.emit();
}

Result<void> CompositionAsset::set_sequence_roundtrip_versions(const StableId& imported_version_id,
                                                               const StableId& exported_version_id) {
    if (!sequence_roundtrip_.has_value()) {
        return Status::failed_precondition("composition does not have a sequence roundtrip binding", "compositing.composition_asset");
    }
    sequence_roundtrip_->imported_version_id = imported_version_id;
    sequence_roundtrip_->exported_version_id = exported_version_id;
    changed.emit();
    return {};
}

Result<void> CompositionAsset::mark_sequence_imported(const StableId& imported_version_id) {
    return set_sequence_roundtrip_versions(imported_version_id,
                                           sequence_roundtrip_.has_value() ? sequence_roundtrip_->exported_version_id : StableId{});
}

Result<void> CompositionAsset::mark_sequence_exported(const StableId& exported_version_id) {
    return set_sequence_roundtrip_versions(sequence_roundtrip_.has_value() ? sequence_roundtrip_->imported_version_id : StableId{},
                                           exported_version_id);
}

Result<node::ObjectRef> CompositionAsset::sequence_roundtrip_ref(const StableId& version_id) const {
    if (version_id.is_nil()) {
        if (!sequence_roundtrip_.has_value()) {
            return Status::not_found("composition does not have a sequence roundtrip binding",
                                     "compositing.composition_asset");
        }
        return make_roundtrip_ref(sequence_roundtrip_->binding_id);
    }

    auto snapshot = version_snapshot(version_id);
    if (!snapshot.ok()) {
        return snapshot.error();
    }
    if (!snapshot.value().sequence_roundtrip.has_value()) {
        return Status::not_found("composition version does not have a sequence roundtrip binding",
                                 "compositing.composition_asset");
    }
    return make_roundtrip_ref(snapshot.value().sequence_roundtrip->binding_id, version_id);
}

Result<Rational> CompositionAsset::map_to_sequence_time(const Rational& time) const {
    if (!sequence_roundtrip_.has_value()) {
        return Status::failed_precondition("composition does not have a sequence roundtrip binding", "compositing.composition_asset");
    }
    return sequence_roundtrip_->time_map.map_container_to_source(time);
}

Result<Rational> CompositionAsset::map_from_sequence_time(const Rational& time) const {
    if (!sequence_roundtrip_.has_value()) {
        return Status::failed_precondition("composition does not have a sequence roundtrip binding", "compositing.composition_asset");
    }
    return sequence_roundtrip_->time_map.map_source_to_container(time);
}

Result<void> CompositionAsset::add_nested_composition(NestedCompositionLink link) {
    HOLA_TRY(link.validate());
    if (has_nested_composition_instance(link.link_id)) {
        return Status(StatusCode::AlreadyExists,
                      "nested composition link id already exists",
                      "compositing.composition_asset");
    }
    nested_compositions_.push_back(std::move(link));
    changed.emit();
    return {};
}

Result<void> CompositionAsset::replace_nested_composition(NestedCompositionLink link) {
    HOLA_TRY(link.validate());
    auto* existing = find_nested_composition_instance(link.link_id);
    if (existing == nullptr) {
        return Status::not_found("nested composition link was not found", "compositing.composition_asset");
    }
    if (!link.lifecycle_route.is_bound()) {
        link.lifecycle_route = existing->lifecycle_route;
    }
    if (link.formal_approval_ticket_ids.empty()) {
        link.formal_approval_ticket_ids = existing->formal_approval_ticket_ids;
    }
    if (link.exact_version_approval_ticket_ids.empty()) {
        link.exact_version_approval_ticket_ids = existing->exact_version_approval_ticket_ids;
    }
    *existing = std::move(link);
    changed.emit();
    return {};
}

Result<void> CompositionAsset::remove_nested_composition_instance(const StableId& link_id) {
    auto it = std::find_if(nested_compositions_.begin(), nested_compositions_.end(),
                           [&](const NestedCompositionLink& link) { return link.link_id == link_id; });
    if (it == nested_compositions_.end()) {
        return Status::not_found("nested composition link was not found", "compositing.composition_asset");
    }
    nested_compositions_.erase(it);
    changed.emit();
    return {};
}

Result<void> CompositionAsset::remove_nested_composition(const StableId& child_object_id) {
    const auto original_size = nested_compositions_.size();
    nested_compositions_.erase(
        std::remove_if(nested_compositions_.begin(), nested_compositions_.end(),
                       [&](const NestedCompositionLink& link) { return link.composition.object_id == child_object_id; }),
        nested_compositions_.end());
    if (nested_compositions_.size() == original_size) {
        return Status::not_found("nested composition target was not found", "compositing.composition_asset");
    }
    changed.emit();
    return {};
}

Result<void> CompositionAsset::set_nested_composition_lifecycle_route(
    const StableId& link_id,
    node::ObjectLifecycleRoute route) {
    auto* link = find_nested_composition_instance(link_id);
    if (link == nullptr) {
        return Status::not_found("nested composition link was not found", "compositing.composition_asset");
    }
    if (route.is_bound()) {
        HOLA_TRY(route.validate());
    }
    link->lifecycle_route = std::move(route);
    changed.emit();
    return {};
}

Result<void> CompositionAsset::attach_nested_composition_ticket(const StableId& link_id,
                                                                const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil", "compositing.composition_asset");
    }
    auto* link = find_nested_composition_instance(link_id);
    if (link == nullptr) {
        return Status::not_found("nested composition link was not found", "compositing.composition_asset");
    }
    if (std::find(link->formal_approval_ticket_ids.begin(),
                  link->formal_approval_ticket_ids.end(),
                  ticket_id) == link->formal_approval_ticket_ids.end()) {
        link->formal_approval_ticket_ids.push_back(ticket_id);
        changed.emit();
    }
    return {};
}

Result<void> CompositionAsset::attach_nested_composition_ticket_to_version(
    const StableId& link_id,
    const StableId& version_id,
    const StableId& ticket_id) {
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil",
                                        "compositing.composition_asset");
    }
    if (version_id.is_nil()) {
        return Status::invalid_argument("composition version id cannot be nil", "compositing.composition_asset");
    }
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil", "compositing.composition_asset");
    }

    auto attach_to_link = [&](NestedCompositionLink* link) -> Result<void> {
        if (link == nullptr) {
            return Status::not_found("nested composition link was not found", "compositing.composition_asset");
        }
        if (std::find(link->exact_version_approval_ticket_ids.begin(),
                      link->exact_version_approval_ticket_ids.end(),
                      ticket_id) == link->exact_version_approval_ticket_ids.end()) {
            link->exact_version_approval_ticket_ids.push_back(ticket_id);
            changed.emit();
        }
        return {};
    };

    if (version_id == version_.version_id) {
        return attach_to_link(find_nested_composition_instance(link_id));
    }
    if (find_version(version_id) == nullptr) {
        return Status::not_found("composition version not found", "compositing.composition_asset");
    }
    auto* snapshot = find_archived_version_snapshot(version_id);
    if (snapshot == nullptr) {
        return Status::not_found("composition version snapshot not found", "compositing.composition_asset");
    }
    auto it = std::find_if(snapshot->nested_compositions.begin(),
                           snapshot->nested_compositions.end(),
                           [&](const NestedCompositionLink& link) {
                               return link.link_id == link_id;
                           });
    if (it == snapshot->nested_compositions.end()) {
        return Status::not_found("nested composition link was not found in the selected version",
                                 "compositing.composition_asset");
    }
    return attach_to_link(&(*it));
}

bool CompositionAsset::has_nested_composition_instance(const StableId& link_id) const {
    return find_nested_composition_instance(link_id) != nullptr;
}

const NestedCompositionLink* CompositionAsset::find_nested_composition_instance(const StableId& link_id) const {
    auto it = std::find_if(nested_compositions_.begin(), nested_compositions_.end(),
                           [&](const NestedCompositionLink& link) { return link.link_id == link_id; });
    return it == nested_compositions_.end() ? nullptr : &(*it);
}

NestedCompositionLink* CompositionAsset::find_nested_composition_instance(const StableId& link_id) {
    auto it = std::find_if(nested_compositions_.begin(), nested_compositions_.end(),
                           [&](const NestedCompositionLink& link) { return link.link_id == link_id; });
    return it == nested_compositions_.end() ? nullptr : &(*it);
}

Result<node::ObjectRef> CompositionAsset::nested_composition_ref(const StableId& link_id,
                                                                 const StableId& version_id) const {
    if (link_id.is_nil()) {
        return Status::invalid_argument("nested composition link id cannot be nil",
                                        "compositing.composition_asset");
    }

    if (version_id.is_nil()) {
        if (!has_nested_composition_instance(link_id)) {
            return Status::not_found("nested composition link was not found",
                                     "compositing.composition_asset");
        }
        return make_nested_ref(link_id);
    }

    auto snapshot = version_snapshot(version_id);
    if (!snapshot.ok()) {
        return snapshot.error();
    }
    const auto found = std::find_if(snapshot.value().nested_compositions.begin(),
                                    snapshot.value().nested_compositions.end(),
                                    [&](const NestedCompositionLink& link) {
                                        return link.link_id == link_id;
                                    });
    if (found == snapshot.value().nested_compositions.end()) {
        return Status::not_found("nested composition link was not found in the selected version",
                                 "compositing.composition_asset");
    }
    return make_nested_ref(link_id, version_id);
}

bool CompositionAsset::has_nested_composition(const StableId& child_object_id) const {
    return find_nested_composition(child_object_id) != nullptr;
}

const NestedCompositionLink* CompositionAsset::find_nested_composition(const StableId& child_object_id) const {
    auto it = std::find_if(nested_compositions_.begin(), nested_compositions_.end(),
                           [&](const NestedCompositionLink& link) { return link.composition.object_id == child_object_id; });
    return it == nested_compositions_.end() ? nullptr : &(*it);
}

NestedCompositionLink* CompositionAsset::find_nested_composition(const StableId& child_object_id) {
    auto it = std::find_if(nested_compositions_.begin(), nested_compositions_.end(),
                           [&](const NestedCompositionLink& link) { return link.composition.object_id == child_object_id; });
    return it == nested_compositions_.end() ? nullptr : &(*it);
}

void CompositionAsset::set_lifecycle_route(node::ObjectLifecycleRoute route) {
    route_ = std::move(route);
    changed.emit();
}

Result<void> CompositionAsset::attach_approval_ticket(const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil", "compositing.composition_asset");
    }
    if (std::find(approval_ticket_ids_.begin(), approval_ticket_ids_.end(), ticket_id) == approval_ticket_ids_.end()) {
        approval_ticket_ids_.push_back(ticket_id);
        changed.emit();
    }
    return {};
}

Result<void> CompositionAsset::attach_approval_ticket_to_version(const StableId& version_id,
                                                                 const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("approval ticket id cannot be nil", "compositing.composition_asset");
    }
    if (version_id.is_nil()) {
        return Status::invalid_argument("composition version id cannot be nil", "compositing.composition_asset");
    }
    if (version_id == version_.version_id) {
        if (std::find(current_version_approval_ticket_ids_.begin(), current_version_approval_ticket_ids_.end(), ticket_id) ==
            current_version_approval_ticket_ids_.end()) {
            current_version_approval_ticket_ids_.push_back(ticket_id);
            changed.emit();
        }
        return {};
    }
    if (find_version(version_id) == nullptr) {
        return Status::not_found("composition version not found", "compositing.composition_asset");
    }
    auto* snapshot = find_archived_version_snapshot(version_id);
    if (snapshot == nullptr) {
        return Status::not_found("composition version snapshot not found", "compositing.composition_asset");
    }
    if (std::find(snapshot->approval_ticket_ids.begin(), snapshot->approval_ticket_ids.end(), ticket_id) ==
        snapshot->approval_ticket_ids.end()) {
        snapshot->approval_ticket_ids.push_back(ticket_id);
        changed.emit();
    }
    return {};
}

Result<std::vector<StableId>> CompositionAsset::approval_ticket_ids_for_version(const StableId& version_id) const {
    if (version_id.is_nil()) {
        return Status::invalid_argument("composition version id cannot be nil", "compositing.composition_asset");
    }
    if (version_id == version_.version_id) return current_version_approval_ticket_ids_;
    if (find_version(version_id) == nullptr) {
        return Status::not_found("composition version not found", "compositing.composition_asset");
    }
    const auto* snapshot = find_archived_version_snapshot(version_id);
    return snapshot == nullptr ? std::vector<StableId>{} : snapshot->approval_ticket_ids;
}

CompositionRef CompositionAsset::to_ref() const {
    return node::make_internal_ref(node::ObjectKind::Composition,
                                   object_id_,
                                   {},
                                   "hola.compositing.Composition",
                                   "hola.compositing.composition");
}

Result<void> CompositionAsset::validate() const {
    if (object_id_.is_nil()) {
        return Status::invalid_argument("composition object id cannot be nil", "compositing.composition_asset");
    }
    if (!version_.is_valid() || version_.lineage_id != object_id_) {
        return Status::failed_precondition("composition version boundary is invalid", "compositing.composition_asset");
    }
    HOLA_TRY(current_version_snapshot().validate(object_id_));
    for (const auto& archived : archived_versions_) {
        if (!archived.is_valid() || archived.lineage_id != object_id_) {
            return Status::failed_precondition("archived composition version boundary is invalid", "compositing.composition_asset");
        }
    }
    HOLA_TRY(validate_ticket_ids(approval_ticket_ids_, "compositing.composition_asset"));
    HOLA_TRY(validate_ticket_ids(current_version_approval_ticket_ids_, "compositing.composition_asset"));
    HOLA_TRY(validate_archived_snapshots(object_id_, archived_versions_, archived_version_snapshots_, "compositing.composition_asset"));
    return {};
}

CompositionVersionSnapshot CompositionAsset::capture_version_snapshot() const {
    CompositionVersionSnapshot snapshot;
    snapshot.version = version_;
    snapshot.name = name_;
    snapshot.width = width_;
    snapshot.height = height_;
    snapshot.frame_rate = frame_rate_;
    snapshot.duration = duration_;
    snapshot.graph_document = graph_document_;
    snapshot.sequence_roundtrip = sequence_roundtrip_;
    snapshot.nested_compositions = nested_compositions_;
    snapshot.lifecycle_route = route_;
    snapshot.approval_ticket_ids = current_version_approval_ticket_ids_;
    return snapshot;
}

const CompositionVersionSnapshot* CompositionAsset::find_archived_version_snapshot(const StableId& version_id) const {
    auto it = std::find_if(archived_version_snapshots_.begin(), archived_version_snapshots_.end(),
                           [&](const CompositionVersionSnapshot& snapshot) { return snapshot.version.version_id == version_id; });
    return it == archived_version_snapshots_.end() ? nullptr : &(*it);
}

CompositionVersionSnapshot* CompositionAsset::find_archived_version_snapshot(const StableId& version_id) {
    auto it = std::find_if(archived_version_snapshots_.begin(), archived_version_snapshots_.end(),
                           [&](const CompositionVersionSnapshot& snapshot) { return snapshot.version.version_id == version_id; });
    return it == archived_version_snapshots_.end() ? nullptr : &(*it);
}

std::shared_ptr<CompositionAsset> CompositionCatalog::create_composition(std::string name) {
    node::register_object_model_types();
    register_composition_asset_types();

    auto composition = std::make_shared<CompositionAsset>(std::move(name));
    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        compositions_[composition->object_id()] = composition;
    }
    ObjectRegistry::instance().register_object(composition->object_id(), composition);
    return composition;
}

std::shared_ptr<CompositionAsset> CompositionCatalog::find(const StableId& object_id) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    auto it = compositions_.find(object_id);
    return it != compositions_.end() ? it->second : nullptr;
}

Result<void> CompositionCatalog::remove(const StableId& object_id) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    auto it = compositions_.find(object_id);
    if (it == compositions_.end()) {
        return Status::not_found("composition asset not found", "compositing.composition_asset");
    }
    ObjectRegistry::instance().unregister(object_id);
    compositions_.erase(it);
    return {};
}

std::vector<std::shared_ptr<CompositionAsset>> CompositionCatalog::all_compositions() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    std::vector<std::shared_ptr<CompositionAsset>> result;
    result.reserve(compositions_.size());
    for (const auto& [id, composition] : compositions_) {
        (void)id;
        result.push_back(composition);
    }
    return result;
}

void register_composition_asset_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_named_type<SequenceRoundtripBinding>("hola.compositing.SequenceRoundtripBinding");
        register_named_type<NestedCompositionLink>("hola.compositing.NestedCompositionLink");
        register_named_type<CompositionVersionSnapshot>("hola.compositing.CompositionVersionSnapshot");
        register_named_type<CompositionAsset>("hola.compositing.CompositionAsset");
    });
}

} // namespace hola::compositing
