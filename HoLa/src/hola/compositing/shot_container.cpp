#include "hola/compositing/shot_container.h"

#include "hola/core/object_registry.h"
#include "hola/core/type_meta.h"

#include <algorithm>
#include <mutex>
#include <utility>

namespace hola::compositing {
namespace {

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Metadata registration is optional.
    }
}

std::string make_default_shot_label(u32 revision) {
    return "v" + std::to_string(revision);
}

Result<void> validate_object_ref(const node::ObjectRef& ref,
                                 const char* message,
                                 std::string_view domain) {
    auto status = ref.validate();
    if (!status.ok()) {
        return status.error().with_context(message);
    }
    return {};
}

Result<void> validate_ticket_ids(const std::vector<StableId>& ticket_ids,
                                 std::string_view domain) {
    std::vector<StableId> unique_ids;
    unique_ids.reserve(ticket_ids.size());
    for (const auto& ticket_id : ticket_ids) {
        if (ticket_id.is_nil()) {
            return Status::invalid_argument(
                "approval ticket id cannot be nil",
                std::string(domain));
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

StableId latest_active_version_id(const std::vector<ShotVersionEntry>& versions) {
    for (auto it = versions.rbegin(); it != versions.rend(); ++it) {
        if (it->is_active()) {
            return it->version.version_id;
        }
    }
    return {};
}

Result<void> validate_archived_snapshots(
    const StableId& container_object_id,
    const std::vector<node::VersionBoundary>& archived_versions,
    const std::vector<ShotContainerVersionSnapshot>& archived_snapshots,
    std::string_view domain) {
    if (archived_versions.size() != archived_snapshots.size()) {
        return Status::failed_precondition(
            "archived shot container version boundaries must match archived snapshots",
            std::string(domain));
    }
    for (size_t index = 0; index < archived_snapshots.size(); ++index) {
        const auto& boundary = archived_versions[index];
        const auto& snapshot = archived_snapshots[index];
        if (snapshot.version.version_id != boundary.version_id ||
            snapshot.version.lineage_id != boundary.lineage_id) {
            return Status::failed_precondition(
                "archived shot container snapshot does not match its version boundary",
                std::string(domain));
        }
        HOLA_TRY(snapshot.validate(container_object_id));
    }
    return {};
}

} // namespace

node::ObjectRef make_shot_ref(const StableId& shot_id) {
    return node::make_internal_ref(node::ObjectKind::ShotContainer,
                                   shot_id,
                                   {},
                                   "hola.compositing.Shot",
                                   "hola.compositing.shot");
}

node::ObjectRef make_shot_version_identity_ref(const StableId& lineage_id) {
    return node::make_internal_ref(node::ObjectKind::ShotVersion,
                                   lineage_id,
                                   {},
                                   "hola.compositing.ShotVersion",
                                   "hola.compositing.shot_version");
}

Result<void> ShotVersionEntry::validate(
    const StableId& shot_version_lineage_id,
    const node::ObjectLifecycleRoute& container_route) const {
    if (!version.is_valid() || version.lineage_id != shot_version_lineage_id) {
        return Status::failed_precondition(
            "shot version boundary is invalid",
            "compositing.shot_container");
    }
    HOLA_TRY(composition.validate());
    if (composition.kind != node::ObjectKind::Composition) {
        return Status::failed_precondition(
            "shot version must reference a composition object",
            "compositing.shot_container");
    }
    if (composition.is_internal() && !composition.has_version()) {
        return Status::failed_precondition(
            "shot version composition reference must include a composition version boundary",
            "compositing.shot_container");
    }
    const auto effective_route = lifecycle_route.inherit_missing(container_route);
    if (effective_route.is_bound()) {
        HOLA_TRY(effective_route.validate());
    }
    HOLA_TRY(validate_ticket_ids(approval_ticket_ids,
                                 "compositing.shot_container"));
    if (introduced_in_container_version_id.is_nil()) {
        return Status::failed_precondition(
            "shot version must record the container version that introduced it",
            "compositing.shot_container");
    }
    if (retired) {
        if (retired_in_container_version_id.is_nil()) {
            return Status::failed_precondition(
                "retired shot version must record the container version that retired it",
                "compositing.shot_container");
        }
        if (is_delivery_candidate) {
            return Status::failed_precondition(
                "retired shot version cannot remain a delivery candidate",
                "compositing.shot_container");
        }
    } else if (!retired_in_container_version_id.is_nil()) {
        return Status::failed_precondition(
            "active shot version cannot record a retirement container version",
            "compositing.shot_container");
    }
    return {};
}

Result<void> ShotContainerVersionSnapshot::validate(const StableId& container_object_id) const {
    if (!version.is_valid() || version.lineage_id != container_object_id) {
        return Status::failed_precondition(
            "shot container version snapshot boundary is invalid",
            "compositing.shot_container");
    }
    if (shot_version_lineage_id.is_nil()) {
        return Status::failed_precondition(
            "shot container version snapshot shot lineage id cannot be nil",
            "compositing.shot_container");
    }
    if (lifecycle_route.is_bound()) {
        HOLA_TRY(lifecycle_route.validate());
    }
    HOLA_TRY(validate_ticket_ids(approval_ticket_ids,
                                 "compositing.shot_container"));

    std::vector<StableId> seen_version_ids;
    seen_version_ids.reserve(versions.size());
    i32 delivery_candidates = 0;
    bool delivery_id_matched = delivery_version_id.is_nil();
    bool head_id_matched = head_version_id.is_nil();
    bool current_id_matched = current_version_id.is_nil();
    for (const auto& entry : versions) {
        HOLA_TRY(entry.validate(shot_version_lineage_id, lifecycle_route));
        if (std::find(seen_version_ids.begin(), seen_version_ids.end(), entry.version.version_id) !=
            seen_version_ids.end()) {
            return Status(StatusCode::AlreadyExists,
                          "shot version ids must be unique within a container snapshot",
                          "compositing.shot_container");
        }
        seen_version_ids.push_back(entry.version.version_id);

        if (entry.version.parent_version_id.is_nil()) {
            if (!entry.version.is_initial_revision()) {
                return Status::failed_precondition(
                    "root shot version must be an initial revision",
                    "compositing.shot_container");
            }
        } else {
            const auto parent = std::find_if(
                versions.begin(), versions.end(),
                [&entry](const ShotVersionEntry& candidate) {
                    return candidate.version.version_id == entry.version.parent_version_id;
                });
            if (parent == versions.end()) {
                return Status::failed_precondition(
                    "shot version parent is missing from container snapshot",
                    "compositing.shot_container");
            }
            HOLA_TRY(entry.version.validate_successor(parent->version));
        }

        if (entry.is_delivery_candidate) {
            ++delivery_candidates;
            delivery_id_matched = delivery_id_matched ||
                                  (entry.version.version_id == delivery_version_id);
        }
        if (entry.is_active()) {
            head_id_matched = head_id_matched || (entry.version.version_id == head_version_id);
            current_id_matched = current_id_matched || (entry.version.version_id == current_version_id);
        }
    }

    if (!head_id_matched) {
        return Status::failed_precondition(
            "head shot version id does not resolve to an active version",
            "compositing.shot_container");
    }
    if (!current_id_matched) {
        return Status::failed_precondition(
            "current shot version id does not resolve to an active version",
            "compositing.shot_container");
    }
    if (!delivery_id_matched) {
        return Status::failed_precondition(
            "delivery shot version id does not resolve to a delivery candidate",
            "compositing.shot_container");
    }
    if (delivery_candidates > 1) {
        return Status::failed_precondition(
            "only one shot version can be marked as a delivery candidate",
            "compositing.shot_container");
    }
    return {};
}

ShotContainer::ShotContainer()
    : object_id_(StableId::generate())
    , version_(node::make_initial_version("initial"))
    , shot_version_lineage_id_(StableId::generate()) {
    version_.lineage_id = object_id_;
}

ShotContainer::ShotContainer(std::string shot_code)
    : ShotContainer() {
    shot_code_ = std::move(shot_code);
}

const node::VersionBoundary* ShotContainer::find_container_version(
    const StableId& version_id) const {
    if (version_id.is_nil()) {
        return nullptr;
    }
    if (version_.version_id == version_id) {
        return &version_;
    }
    auto it = std::find_if(
        archived_versions_.begin(), archived_versions_.end(),
        [&version_id](const node::VersionBoundary& boundary) {
            return boundary.version_id == version_id;
        });
    return it == archived_versions_.end() ? nullptr : &(*it);
}

Result<node::ObjectRef> ShotContainer::container_version_ref(const StableId& version_id) const {
    const auto* boundary = find_container_version(version_id);
    if (boundary == nullptr) {
        return Status::not_found(
            "shot container version not found",
            "compositing.shot_container");
    }
    if (!boundary->is_valid() || boundary->lineage_id != object_id_ ||
        boundary->version_id != version_id) {
        return Status::failed_precondition(
            "shot container version boundary is invalid",
            "compositing.shot_container");
    }
    if (version_id != version_.version_id) {
        const auto* snapshot = find_archived_container_version_snapshot(version_id);
        if (snapshot == nullptr) {
            return Status::failed_precondition(
                "archived shot container version snapshot not found",
                "compositing.shot_container");
        }
        if (snapshot->version.version_id != boundary->version_id ||
            snapshot->version.lineage_id != boundary->lineage_id) {
            return Status::failed_precondition(
                "archived shot container version boundary does not match archived snapshot",
                "compositing.shot_container");
        }
    }
    return node::make_internal_ref(node::ObjectKind::ShotContainer,
                                   object_id_,
                                   boundary->version_id,
                                   "hola.compositing.ShotContainer",
                                   "hola.compositing.shot_container");
}

Result<ShotContainerVersionSnapshot> ShotContainer::container_version_snapshot(
    const StableId& version_id) const {
    if (version_id.is_nil()) {
        return Status::invalid_argument(
            "shot container version id cannot be nil",
            "compositing.shot_container");
    }
    if (version_.version_id == version_id) {
        return current_container_version_snapshot();
    }
    const auto* snapshot = find_archived_container_version_snapshot(version_id);
    if (snapshot == nullptr) {
        return Status::not_found(
            "shot container version snapshot not found",
            "compositing.shot_container");
    }
    return *snapshot;
}

ShotContainerVersionSnapshot ShotContainer::current_container_version_snapshot() const {
    return capture_container_version_snapshot();
}

Result<void> ShotContainer::fork_version(std::string_view label) {
    archived_versions_.push_back(version_);
    archived_container_version_snapshots_.push_back(capture_container_version_snapshot());
    current_version_approval_ticket_ids_.clear();
    version_ = node::make_next_version(version_, label);
    version_.lineage_id = object_id_;
    changed.emit();
    return {};
}

void ShotContainer::set_shot_code(std::string shot_code) {
    shot_code_ = std::move(shot_code);
    changed.emit();
}

void ShotContainer::set_description(std::string description) {
    description_ = std::move(description);
    changed.emit();
}

void ShotContainer::set_lifecycle_route(node::ObjectLifecycleRoute route) {
    route_ = std::move(route);
    changed.emit();
}

Result<StableId> ShotContainer::add_version(ShotVersionCreateInfo info) {
    if (info.composition.kind == node::ObjectKind::Unknown) {
        info.composition.kind = node::ObjectKind::Composition;
    }
    HOLA_TRY(validate_object_ref(info.composition,
                                 "shot version requires a valid composition reference",
                                 "compositing.shot_container"));
    if (info.composition.kind != node::ObjectKind::Composition) {
        return Status::invalid_argument(
            "shot version must reference a composition object",
            "compositing.shot_container");
    }
    if (info.composition.is_internal() && !info.composition.has_version()) {
        return Status::invalid_argument(
            "shot version composition reference must include a composition version boundary",
            "compositing.shot_container");
    }

    const ShotVersionEntry* parent_entry = nullptr;
    StableId parent_version_id = info.parent_version_id;
    if (parent_version_id.is_nil()) {
        parent_version_id = head_version_id_;
    }
    if (!parent_version_id.is_nil()) {
        parent_entry = find_version(parent_version_id);
        if (parent_entry == nullptr) {
            return Status::not_found(
                "shot version parent not found",
                "compositing.shot_container");
        }
    }

    ShotVersionEntry entry;
    if (parent_entry == nullptr) {
        entry.version = node::make_initial_version(info.label);
    } else {
        entry.version = node::make_next_version(parent_entry->version, info.label);
    }
    entry.version.lineage_id = shot_version_lineage_id_;
    entry.composition = std::move(info.composition);
    entry.label = info.label.empty() ? make_default_shot_label(entry.version.revision)
                                     : std::move(info.label);
    entry.note = std::move(info.note);
    entry.lifecycle_route = std::move(info.lifecycle_route);
    entry.introduced_in_container_version_id = version_.version_id;
    if (entry.version.label.empty()) {
        entry.version.label = entry.label;
    }

    const StableId version_id = entry.version.version_id;
    versions_.push_back(std::move(entry));
    head_version_id_ = version_id;
    if (current_version_id_.is_nil()) {
        current_version_id_ = version_id;
    }
    changed.emit();
    return version_id;
}

Result<StableId> ShotContainer::add_version(const CompositionRef& composition,
                                            std::string label,
                                            std::string note) {
    ShotVersionCreateInfo info;
    info.composition = composition;
    info.label = std::move(label);
    info.note = std::move(note);
    return add_version(std::move(info));
}

Result<void> ShotContainer::remove_version(const StableId& version_id) {
    const auto has_child = std::any_of(
        versions_.begin(), versions_.end(),
        [&version_id](const ShotVersionEntry& entry) {
            return entry.version.parent_version_id == version_id && entry.is_active();
        });
    if (has_child) {
        return Status::failed_precondition(
            "cannot remove a shot version that still has descendants",
            "compositing.shot_container");
    }

    auto it = std::find_if(
        versions_.begin(), versions_.end(),
        [&version_id](const ShotVersionEntry& entry) {
            return entry.version.version_id == version_id;
        });
    if (it == versions_.end()) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    if (it->retired) {
        return Status::failed_precondition(
            "shot version is already retired",
            "compositing.shot_container");
    }

    it->retired = true;
    it->retired_in_container_version_id = version_.version_id;
    it->is_delivery_candidate = false;
    if (head_version_id_ == version_id) {
        head_version_id_ = latest_active_version_id(versions_);
    }
    if (current_version_id_ == version_id) {
        current_version_id_ = head_version_id_;
    }
    if (delivery_version_id_ == version_id) {
        delivery_version_id_ = {};
    }
    changed.emit();
    return {};
}

Result<void> ShotContainer::set_current_version(const StableId& version_id) {
    auto* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    if (!entry->is_active()) {
        return Status::failed_precondition(
            "cannot set a retired shot version as current",
            "compositing.shot_container");
    }
    current_version_id_ = version_id;
    changed.emit();
    return {};
}

Result<void> ShotContainer::set_delivery_version(const StableId& version_id) {
    auto* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "delivery shot version not found",
            "compositing.shot_container");
    }
    if (!entry->is_active()) {
        return Status::failed_precondition(
            "cannot set a retired shot version as the delivery candidate",
            "compositing.shot_container");
    }

    for (auto& candidate : versions_) {
        candidate.is_delivery_candidate = false;
    }
    entry->is_delivery_candidate = true;
    delivery_version_id_ = version_id;
    changed.emit();
    return {};
}

Result<void> ShotContainer::mark_version_published(const StableId& version_id, bool published) {
    auto* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    entry->is_published = published;
    changed.emit();
    return {};
}

Result<void> ShotContainer::attach_version_approval(const StableId& version_id,
                                                    const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument(
            "approval ticket id cannot be nil",
            "compositing.shot_container");
    }
    auto* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    if (std::find(entry->approval_ticket_ids.begin(), entry->approval_ticket_ids.end(), ticket_id) ==
        entry->approval_ticket_ids.end()) {
        entry->approval_ticket_ids.push_back(ticket_id);
        changed.emit();
    }
    return {};
}

Result<void> ShotContainer::set_version_lifecycle_route(const StableId& version_id,
                                                        node::ObjectLifecycleRoute route) {
    auto* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    entry->lifecycle_route = std::move(route);
    changed.emit();
    return {};
}

const ShotVersionEntry* ShotContainer::find_version(const StableId& version_id) const {
    auto it = std::find_if(
        versions_.begin(), versions_.end(),
        [&version_id](const ShotVersionEntry& entry) {
            return entry.version.version_id == version_id;
        });
    return it != versions_.end() ? &(*it) : nullptr;
}

ShotVersionEntry* ShotContainer::find_version(const StableId& version_id) {
    auto it = std::find_if(
        versions_.begin(), versions_.end(),
        [&version_id](const ShotVersionEntry& entry) {
            return entry.version.version_id == version_id;
        });
    return it != versions_.end() ? &(*it) : nullptr;
}

std::vector<ShotVersionEntry> ShotContainer::active_versions() const {
    std::vector<ShotVersionEntry> result;
    result.reserve(versions_.size());
    for (const auto& entry : versions_) {
        if (entry.is_active()) {
            result.push_back(entry);
        }
    }
    return result;
}

Result<StableId> ShotContainer::introduced_container_version(const StableId& version_id) const {
    const auto* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    return entry->introduced_in_container_version_id;
}

Result<StableId> ShotContainer::retired_container_version(const StableId& version_id) const {
    const auto* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    return entry->retired_in_container_version_id;
}

CompositionRef ShotContainer::current_composition() const {
    const ShotVersionEntry* entry = find_version(current_version_id_);
    return entry != nullptr ? entry->composition : CompositionRef{};
}

CompositionRef ShotContainer::delivery_composition() const {
    const ShotVersionEntry* entry = find_version(delivery_version_id_);
    return entry != nullptr ? entry->composition : CompositionRef{};
}

node::ObjectRef ShotContainer::shot_version_identity_ref() const {
    return make_shot_version_identity_ref(shot_version_lineage_id_);
}

Result<node::ObjectRef> ShotContainer::version_ref(const StableId& version_id) const {
    const ShotVersionEntry* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    return node::make_internal_ref(node::ObjectKind::ShotVersion,
                                   shot_version_lineage_id_,
                                   entry->version.version_id,
                                   "hola.compositing.ShotVersion",
                                   "hola.compositing.shot_version");
}

Result<node::ObjectLifecycleRoute> ShotContainer::version_lifecycle_route(
    const StableId& version_id) const {
    const ShotVersionEntry* entry = find_version(version_id);
    if (entry == nullptr) {
        return Status::not_found(
            "shot version not found",
            "compositing.shot_container");
    }
    return entry->lifecycle_route.inherit_missing(route_);
}

Result<void> ShotContainer::attach_approval_ticket(const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument(
            "approval ticket id cannot be nil",
            "compositing.shot_container");
    }
    if (std::find(approval_ticket_ids_.begin(), approval_ticket_ids_.end(), ticket_id) ==
        approval_ticket_ids_.end()) {
        approval_ticket_ids_.push_back(ticket_id);
        changed.emit();
    }
    return {};
}

Result<void> ShotContainer::attach_approval_ticket_to_container_version(
    const StableId& version_id,
    const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument(
            "approval ticket id cannot be nil",
            "compositing.shot_container");
    }
    if (version_id.is_nil()) {
        return Status::invalid_argument(
            "shot container version id cannot be nil",
            "compositing.shot_container");
    }
    if (version_id == version_.version_id) {
        if (std::find(current_version_approval_ticket_ids_.begin(),
                      current_version_approval_ticket_ids_.end(),
                      ticket_id) == current_version_approval_ticket_ids_.end()) {
            current_version_approval_ticket_ids_.push_back(ticket_id);
            changed.emit();
        }
        return {};
    }
    if (find_container_version(version_id) == nullptr) {
        return Status::not_found(
            "shot container version not found",
            "compositing.shot_container");
    }
    auto* snapshot = find_archived_container_version_snapshot(version_id);
    if (snapshot == nullptr) {
        return Status::not_found(
            "shot container version snapshot not found",
            "compositing.shot_container");
    }
    if (std::find(snapshot->approval_ticket_ids.begin(),
                  snapshot->approval_ticket_ids.end(),
                  ticket_id) == snapshot->approval_ticket_ids.end()) {
        snapshot->approval_ticket_ids.push_back(ticket_id);
        changed.emit();
    }
    return {};
}

Result<std::vector<StableId>> ShotContainer::approval_ticket_ids_for_container_version(
    const StableId& version_id) const {
    if (version_id.is_nil()) {
        return Status::invalid_argument(
            "shot container version id cannot be nil",
            "compositing.shot_container");
    }
    if (version_id == version_.version_id) {
        return current_version_approval_ticket_ids_;
    }
    if (find_container_version(version_id) == nullptr) {
        return Status::not_found(
            "shot container version not found",
            "compositing.shot_container");
    }
    const auto* snapshot = find_archived_container_version_snapshot(version_id);
    if (snapshot == nullptr) {
        return std::vector<StableId>{};
    }
    return snapshot->approval_ticket_ids;
}

node::ObjectRef ShotContainer::to_ref() const {
    return make_shot_ref(object_id_);
}

Result<void> ShotContainer::validate() const {
    if (object_id_.is_nil()) {
        return Status::invalid_argument(
            "shot container object id cannot be nil",
            "compositing.shot_container");
    }
    if (shot_version_lineage_id_.is_nil()) {
        return Status::failed_precondition(
            "shot version lineage id cannot be nil",
            "compositing.shot_container");
    }
    if (!version_.is_valid() || version_.lineage_id != object_id_) {
        return Status::failed_precondition(
            "shot container version boundary is invalid",
            "compositing.shot_container");
    }
    HOLA_TRY(current_container_version_snapshot().validate(object_id_));
    for (const auto& archived : archived_versions_) {
        if (!archived.is_valid() || archived.lineage_id != object_id_) {
            return Status::failed_precondition(
                "archived shot container version boundary is invalid",
                "compositing.shot_container");
        }
    }
    HOLA_TRY(validate_ticket_ids(approval_ticket_ids_,
                                 "compositing.shot_container"));
    HOLA_TRY(validate_ticket_ids(current_version_approval_ticket_ids_,
                                 "compositing.shot_container"));
    HOLA_TRY(validate_archived_snapshots(object_id_,
                                         archived_versions_,
                                         archived_container_version_snapshots_,
                                         "compositing.shot_container"));

    for (const auto& entry : versions_) {
        HOLA_TRY(entry.validate(shot_version_lineage_id_, route_));
        if (find_container_version(entry.introduced_in_container_version_id) == nullptr) {
            return Status::failed_precondition(
                "shot version introduced container version does not exist",
                "compositing.shot_container");
        }
        if (entry.retired && find_container_version(entry.retired_in_container_version_id) == nullptr) {
            return Status::failed_precondition(
                "shot version retired container version does not exist",
                "compositing.shot_container");
        }
    }
    return {};
}

ShotContainerVersionSnapshot ShotContainer::capture_container_version_snapshot() const {
    ShotContainerVersionSnapshot snapshot;
    snapshot.version = version_;
    snapshot.shot_code = shot_code_;
    snapshot.description = description_;
    snapshot.lifecycle_route = route_;
    snapshot.shot_version_lineage_id = shot_version_lineage_id_;
    snapshot.head_version_id = head_version_id_;
    snapshot.current_version_id = current_version_id_;
    snapshot.delivery_version_id = delivery_version_id_;
    snapshot.versions = versions_;
    snapshot.approval_ticket_ids = current_version_approval_ticket_ids_;
    return snapshot;
}

const ShotContainerVersionSnapshot* ShotContainer::find_archived_container_version_snapshot(
    const StableId& version_id) const {
    auto it = std::find_if(
        archived_container_version_snapshots_.begin(),
        archived_container_version_snapshots_.end(),
        [&version_id](const ShotContainerVersionSnapshot& snapshot) {
            return snapshot.version.version_id == version_id;
        });
    return it == archived_container_version_snapshots_.end() ? nullptr : &(*it);
}

ShotContainerVersionSnapshot* ShotContainer::find_archived_container_version_snapshot(
    const StableId& version_id) {
    auto it = std::find_if(
        archived_container_version_snapshots_.begin(),
        archived_container_version_snapshots_.end(),
        [&version_id](const ShotContainerVersionSnapshot& snapshot) {
            return snapshot.version.version_id == version_id;
        });
    return it == archived_container_version_snapshots_.end() ? nullptr : &(*it);
}

std::shared_ptr<ShotContainer> ShotCatalog::create_shot(std::string shot_code) {
    node::register_object_model_types();
    register_shot_container_types();

    auto shot = std::make_shared<ShotContainer>(std::move(shot_code));
    {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        shots_[shot->object_id()] = shot;
    }
    ObjectRegistry::instance().register_object(shot->object_id(), shot);
    return shot;
}

std::shared_ptr<ShotContainer> ShotCatalog::find(const StableId& object_id) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    auto it = shots_.find(object_id);
    return it != shots_.end() ? it->second : nullptr;
}

std::shared_ptr<ShotContainer> ShotCatalog::find_by_code(std::string_view shot_code) const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    auto it = std::find_if(
        shots_.begin(), shots_.end(),
        [shot_code](const auto& entry) {
            return entry.second->shot_code() == shot_code;
        });
    return it != shots_.end() ? it->second : nullptr;
}

Result<void> ShotCatalog::remove(const StableId& object_id) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    auto it = shots_.find(object_id);
    if (it == shots_.end()) {
        return Status::not_found(
            "shot container not found",
            "compositing.shot_container");
    }
    ObjectRegistry::instance().unregister(object_id);
    shots_.erase(it);
    return {};
}

std::vector<std::shared_ptr<ShotContainer>> ShotCatalog::all_shots() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    std::vector<std::shared_ptr<ShotContainer>> result;
    result.reserve(shots_.size());
    for (const auto& [id, shot] : shots_) {
        (void)id;
        result.push_back(shot);
    }
    return result;
}

void register_shot_container_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_named_type<ShotVersionEntry>("hola.compositing.ShotVersionEntry");
        register_named_type<ShotContainerVersionSnapshot>("hola.compositing.ShotContainerVersionSnapshot");
        register_named_type<ShotContainer>("hola.compositing.ShotContainer");
    });
}

} // namespace hola::compositing
