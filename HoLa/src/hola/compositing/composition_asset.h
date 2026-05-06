#pragma once

#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/compositing/composition_ref.h"

#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola::compositing {

node::ObjectRef make_roundtrip_ref(const StableId& binding_id,
                                   const StableId& version_id = {});
node::ObjectRef make_nested_ref(const StableId& link_id,
                                const StableId& version_id = {});

enum class SequenceRoundtripMode : i32 {
    Detached = 0,
    PullFromSequence,
    PushToSequence,
    Bidirectional,
};

struct SequenceRoundtripBinding {
    StableId binding_id = StableId::generate();
    node::ObjectRef sequence;
    SequenceRoundtripMode mode = SequenceRoundtripMode::Detached;
    node::NestedTimeMap time_map;
    StableId imported_version_id;
    StableId exported_version_id;

    bool is_configured() const;
    bool matches_binding(const StableId& id) const;
    bool matches_sequence(const node::ObjectRef& object) const;
    bool can_pull() const;
    bool can_push() const;
    Result<void> validate() const;
};

struct NestedCompositionLink {
    StableId link_id = StableId::generate();
    CompositionRef composition;
    node::NestedTimeMap time_map;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<StableId> formal_approval_ticket_ids;
    std::vector<StableId> exact_version_approval_ticket_ids;
    bool collapse_transform = false;
    bool enabled = true;

    bool matches(const CompositionRef& object) const;
    bool matches_link(const StableId& id) const;
    Result<void> validate() const;
};

struct CompositionVersionSnapshot {
    node::VersionBoundary version;
    std::string name = "Composition";
    i32 width = 1920;
    i32 height = 1080;
    Rational frame_rate{1, 24};
    Rational duration{10, 1};
    node::ObjectRef graph_document;
    std::optional<SequenceRoundtripBinding> sequence_roundtrip;
    std::vector<NestedCompositionLink> nested_compositions;
    node::ObjectLifecycleRoute lifecycle_route;
    std::vector<StableId> approval_ticket_ids;

    bool has_graph_document() const { return graph_document.is_valid(); }
    bool has_sequence_roundtrip() const { return sequence_roundtrip.has_value(); }
    Result<void> validate(const StableId& object_id) const;
};

class CompositionAsset {
public:
    CompositionAsset();
    explicit CompositionAsset(std::string name);

    const StableId& object_id() const { return object_id_; }
    const node::VersionBoundary& version() const { return version_; }
    const std::vector<node::VersionBoundary>& archived_versions() const { return archived_versions_; }
    const std::vector<CompositionVersionSnapshot>& archived_version_snapshots() const {
        return archived_version_snapshots_;
    }
    const node::VersionBoundary* find_version(const StableId& version_id) const;
    Result<CompositionRef> version_ref(const StableId& version_id) const;
    Result<CompositionVersionSnapshot> version_snapshot(const StableId& version_id) const;
    CompositionVersionSnapshot current_version_snapshot() const;
    Result<void> fork_version(std::string_view label = {});

    const std::string& name() const { return name_; }
    void set_name(std::string name);

    Result<void> set_canvas(i32 width, i32 height);
    i32 width() const { return width_; }
    i32 height() const { return height_; }

    Result<void> set_frame_rate(const Rational& frame_rate);
    Rational frame_rate() const { return frame_rate_; }

    Result<void> set_duration(const Rational& duration);
    Rational duration() const { return duration_; }

    Result<void> bind_graph_document(const node::ObjectRef& graph_document);
    const node::ObjectRef& graph_document() const { return graph_document_; }
    bool has_graph_document() const { return graph_document_.is_valid(); }

    Result<void> bind_sequence_roundtrip(SequenceRoundtripBinding binding);
    void clear_sequence_roundtrip();
    const std::optional<SequenceRoundtripBinding>& sequence_roundtrip() const { return sequence_roundtrip_; }
    bool has_sequence_roundtrip() const { return sequence_roundtrip_.has_value(); }
    Result<void> set_sequence_roundtrip_versions(const StableId& imported_version_id,
                                                 const StableId& exported_version_id);
    Result<void> mark_sequence_imported(const StableId& imported_version_id);
    Result<void> mark_sequence_exported(const StableId& exported_version_id);
    Result<node::ObjectRef> sequence_roundtrip_ref(const StableId& version_id = {}) const;
    Result<Rational> map_to_sequence_time(const Rational& time) const;
    Result<Rational> map_from_sequence_time(const Rational& time) const;

    Result<void> add_nested_composition(NestedCompositionLink link);
    Result<void> replace_nested_composition(NestedCompositionLink link);
    Result<void> remove_nested_composition_instance(const StableId& link_id);
    Result<void> remove_nested_composition(const StableId& child_object_id);
    Result<void> set_nested_composition_lifecycle_route(const StableId& link_id,
                                                        node::ObjectLifecycleRoute route);
    Result<void> attach_nested_composition_ticket(const StableId& link_id,
                                                  const StableId& ticket_id);
    Result<void> attach_nested_composition_ticket_to_version(const StableId& link_id,
                                                             const StableId& version_id,
                                                             const StableId& ticket_id);
    const std::vector<NestedCompositionLink>& nested_compositions() const { return nested_compositions_; }
    bool has_nested_composition_instance(const StableId& link_id) const;
    const NestedCompositionLink* find_nested_composition_instance(const StableId& link_id) const;
    NestedCompositionLink* find_nested_composition_instance(const StableId& link_id);
    Result<node::ObjectRef> nested_composition_ref(const StableId& link_id,
                                                   const StableId& version_id = {}) const;
    bool has_nested_composition(const StableId& child_object_id) const;
    const NestedCompositionLink* find_nested_composition(const StableId& child_object_id) const;
    NestedCompositionLink* find_nested_composition(const StableId& child_object_id);

    void set_lifecycle_route(node::ObjectLifecycleRoute route);
    const node::ObjectLifecycleRoute& lifecycle_route() const { return route_; }

    Result<void> attach_approval_ticket(const StableId& ticket_id);
    Result<void> attach_approval_ticket_to_version(const StableId& version_id,
                                                   const StableId& ticket_id);
    const std::vector<StableId>& approval_ticket_ids() const { return approval_ticket_ids_; }
    Result<std::vector<StableId>> approval_ticket_ids_for_version(
        const StableId& version_id) const;

    CompositionRef to_ref() const;
    Result<void> validate() const;

    Signal<> changed;

private:
    CompositionVersionSnapshot capture_version_snapshot() const;
    const CompositionVersionSnapshot* find_archived_version_snapshot(
        const StableId& version_id) const;
    CompositionVersionSnapshot* find_archived_version_snapshot(const StableId& version_id);

    StableId object_id_;
    node::VersionBoundary version_;
    std::vector<node::VersionBoundary> archived_versions_;
    std::vector<CompositionVersionSnapshot> archived_version_snapshots_;
    std::string name_ = "Composition";
    i32 width_ = 1920;
    i32 height_ = 1080;
    Rational frame_rate_{1, 24};
    Rational duration_{10, 1};
    node::ObjectRef graph_document_;
    std::optional<SequenceRoundtripBinding> sequence_roundtrip_;
    std::vector<NestedCompositionLink> nested_compositions_;
    node::ObjectLifecycleRoute route_;
    std::vector<StableId> approval_ticket_ids_;
    std::vector<StableId> current_version_approval_ticket_ids_;
};

class CompositionCatalog {
public:
    CompositionCatalog() = default;

    std::shared_ptr<CompositionAsset> create_composition(std::string name = "Composition");
    std::shared_ptr<CompositionAsset> find(const StableId& object_id) const;
    Result<void> remove(const StableId& object_id);
    std::vector<std::shared_ptr<CompositionAsset>> all_compositions() const;

private:
    mutable std::shared_mutex mutex_;
    std::unordered_map<StableId, std::shared_ptr<CompositionAsset>, StableIdHash> compositions_;
};

void register_composition_asset_types();

} // namespace hola::compositing
