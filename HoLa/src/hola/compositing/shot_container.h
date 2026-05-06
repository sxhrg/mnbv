#pragma once

#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/compositing/composition_ref.h"

#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::compositing {

node::ObjectRef make_shot_ref(const StableId& shot_id);
node::ObjectRef make_shot_version_identity_ref(const StableId& lineage_id);

struct ShotVersionEntry {
    node::VersionBoundary version;
    CompositionRef composition;
    std::string label;
    std::string note;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<StableId> approval_ticket_ids;
    StableId introduced_in_container_version_id;
    StableId retired_in_container_version_id;
    bool is_delivery_candidate = false;
    bool is_published = false;
    bool retired = false;

    bool is_active() const { return !retired; }
    Result<void> validate(const StableId& shot_version_lineage_id,
                          const node::ObjectLifecycleRoute& container_route) const;
};

struct ShotVersionCreateInfo {
    CompositionRef composition;
    StableId parent_version_id;
    std::string label;
    std::string note;
    node::ObjectLifecycleRoute lifecycle_route;
};

struct ShotContainerVersionSnapshot {
    node::VersionBoundary version;
    std::string shot_code = "SHOT_0010";
    std::string description;
    node::ObjectLifecycleRoute lifecycle_route;
    StableId shot_version_lineage_id;
    StableId head_version_id;
    StableId current_version_id;
    StableId delivery_version_id;
    std::vector<ShotVersionEntry> versions;
    std::vector<StableId> approval_ticket_ids;

    Result<void> validate(const StableId& container_object_id) const;
};

class ShotContainer {
public:
    ShotContainer();
    explicit ShotContainer(std::string shot_code);

    const StableId& object_id() const { return object_id_; }
    const node::VersionBoundary& version() const { return version_; }
    const std::vector<node::VersionBoundary>& archived_versions() const { return archived_versions_; }
    const std::vector<ShotContainerVersionSnapshot>& archived_container_version_snapshots() const {
        return archived_container_version_snapshots_;
    }
    const StableId& shot_version_lineage_id() const { return shot_version_lineage_id_; }
    const StableId& head_version_id() const { return head_version_id_; }
    const node::VersionBoundary* find_container_version(const StableId& version_id) const;
    Result<node::ObjectRef> container_version_ref(const StableId& version_id) const;
    Result<ShotContainerVersionSnapshot> container_version_snapshot(
        const StableId& version_id) const;
    ShotContainerVersionSnapshot current_container_version_snapshot() const;
    Result<void> fork_version(std::string_view label = {});

    const std::string& shot_code() const { return shot_code_; }
    void set_shot_code(std::string shot_code);

    const std::string& description() const { return description_; }
    void set_description(std::string description);

    void set_lifecycle_route(node::ObjectLifecycleRoute route);
    const node::ObjectLifecycleRoute& lifecycle_route() const { return route_; }

    Result<StableId> add_version(ShotVersionCreateInfo info);
    Result<StableId> add_version(const CompositionRef& composition,
                                 std::string label = {},
                                 std::string note = {});
    Result<void> remove_version(const StableId& version_id);
    Result<void> set_current_version(const StableId& version_id);
    Result<void> set_delivery_version(const StableId& version_id);
    Result<void> mark_version_published(const StableId& version_id, bool published);
    Result<void> attach_version_approval(const StableId& version_id, const StableId& ticket_id);
    Result<void> set_version_lifecycle_route(const StableId& version_id,
                                             node::ObjectLifecycleRoute route);

    const ShotVersionEntry* find_version(const StableId& version_id) const;
    ShotVersionEntry* find_version(const StableId& version_id);
    std::vector<ShotVersionEntry> active_versions() const;
    const std::vector<ShotVersionEntry>& versions() const { return versions_; }

    const StableId& current_version_id() const { return current_version_id_; }
    const StableId& delivery_version_id() const { return delivery_version_id_; }
    Result<StableId> introduced_container_version(const StableId& version_id) const;
    Result<StableId> retired_container_version(const StableId& version_id) const;
    CompositionRef current_composition() const;
    CompositionRef delivery_composition() const;
    node::ObjectRef shot_version_identity_ref() const;
    Result<node::ObjectRef> version_ref(const StableId& version_id) const;
    Result<node::ObjectLifecycleRoute> version_lifecycle_route(const StableId& version_id) const;

    Result<void> attach_approval_ticket(const StableId& ticket_id);
    Result<void> attach_approval_ticket_to_container_version(const StableId& version_id,
                                                             const StableId& ticket_id);
    const std::vector<StableId>& approval_ticket_ids() const { return approval_ticket_ids_; }
    Result<std::vector<StableId>> approval_ticket_ids_for_container_version(
        const StableId& version_id) const;

    node::ObjectRef to_ref() const;
    Result<void> validate() const;

    Signal<> changed;

private:
    ShotContainerVersionSnapshot capture_container_version_snapshot() const;
    const ShotContainerVersionSnapshot* find_archived_container_version_snapshot(
        const StableId& version_id) const;
    ShotContainerVersionSnapshot* find_archived_container_version_snapshot(
        const StableId& version_id);

    StableId object_id_;
    node::VersionBoundary version_;
    std::vector<node::VersionBoundary> archived_versions_;
    std::vector<ShotContainerVersionSnapshot> archived_container_version_snapshots_;
    StableId shot_version_lineage_id_;
    std::string shot_code_ = "SHOT_0010";
    std::string description_;
    node::ObjectLifecycleRoute route_;
    std::vector<ShotVersionEntry> versions_;
    StableId head_version_id_;
    StableId current_version_id_;
    StableId delivery_version_id_;
    std::vector<StableId> approval_ticket_ids_;
    std::vector<StableId> current_version_approval_ticket_ids_;
};

class ShotCatalog {
public:
    ShotCatalog() = default;

    std::shared_ptr<ShotContainer> create_shot(std::string shot_code = "SHOT_0010");
    std::shared_ptr<ShotContainer> find(const StableId& object_id) const;
    std::shared_ptr<ShotContainer> find_by_code(std::string_view shot_code) const;
    Result<void> remove(const StableId& object_id);
    std::vector<std::shared_ptr<ShotContainer>> all_shots() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<StableId, std::shared_ptr<ShotContainer>, StableIdHash> shots_;
};

void register_shot_container_types();

} // namespace hola::compositing
