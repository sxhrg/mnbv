#pragma once

#include "hola/core/rational.h"
#include "hola/core/semantic_version.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <string>
#include <string_view>

namespace hola::node {

enum class ObjectKind : i32 {
    Unknown = 0,
    Project,
    Timeline,
    Sequence,
    HistoryRecord,
    DeliveryPackage,
    NodeGraphDocument,
    Composition,
    CompositionRoundtrip,
    NestedComposition,
    ShotContainer,
    ShotVersion,
    ApprovalTicket,
    EffectStack,
    OfxChain,
};

const char* object_kind_name(ObjectKind kind);

struct LifecycleAnchor {
    ObjectKind kind = ObjectKind::Unknown;
    StableId object_id;
    std::string interface_name;
    std::string external_locator;

    bool is_valid() const;
    Result<void> validate() const;
};

struct ObjectLifecycleRoute {
    LifecycleAnchor project;
    LifecycleAnchor timeline;
    LifecycleAnchor history;
    LifecycleAnchor delivery;

    bool is_bound() const;
    bool has_project_binding() const;
    bool has_timeline_binding() const;
    bool has_history_binding() const;
    bool has_delivery_binding() const;
    Result<void> validate() const;
    ObjectLifecycleRoute inherit_missing(const ObjectLifecycleRoute& fallback) const;
};

struct ObjectRef {
    ObjectKind kind = ObjectKind::Unknown;
    StableId object_id;
    StableId version_id;
    std::string type_name;
    std::string interface_name;
    std::string external_locator;

    bool is_valid() const;
    bool is_internal() const;
    bool has_version() const;
    bool targets_kind(ObjectKind expected_kind) const;
    bool same_identity(const ObjectRef& other) const;
    bool matches_exact(const ObjectRef& other) const;
    bool matches(const ObjectRef& other) const;
    Result<void> validate() const;
    ObjectRef with_version(const StableId& new_version_id) const;
};

struct VersionBoundary {
    StableId lineage_id;
    StableId version_id;
    StableId parent_version_id;
    SemanticVersion schema_version{1, 0, 0};
    u32 revision = 1;
    i64 generation = 0;
    bool locked = false;
    std::string label;

    bool is_valid() const;
    bool same_lineage(const VersionBoundary& other) const;
    bool is_initial_revision() const;
    bool is_successor_of(const VersionBoundary& parent) const;
    Result<void> validate_successor(const VersionBoundary& parent) const;
};

enum class TimeWrapContract : u8 {
    Clamp = 0,
    Loop,
    PingPong,
};

struct NestedTimeMap {
    Rational container_in;
    Rational source_in;
    Rational duration;
    Rational source_duration;
    f64 speed = 1.0;
    TimeWrapContract wrap = TimeWrapContract::Clamp;

    bool is_valid() const;
    Result<Rational> map_container_to_source(const Rational& time) const;
    Result<Rational> map_source_to_container(const Rational& time) const;
};

VersionBoundary make_initial_version(std::string_view label = {});
VersionBoundary make_next_version(const VersionBoundary& current,
                                  std::string_view label = {});
LifecycleAnchor make_internal_anchor(ObjectKind kind,
                                     const StableId& object_id,
                                     std::string_view interface_name = {});
ObjectRef make_internal_ref(ObjectKind kind,
                            const StableId& object_id,
                            const StableId& version_id = {},
                            std::string_view type_name = {},
                            std::string_view interface_name = {});

void register_object_model_types();

} // namespace hola::node
