#include "hola/node/object_model.h"

#include "hola/core/type_meta.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>

namespace hola::node {
namespace {

constexpr f64 kTimeMapEpsilon = 1e-9;

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(make_type_meta<T>(std::string(name)));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Runtime type metadata is best-effort for these lightweight bridge objects.
    }
}

f64 wrap_positive(f64 value, f64 period) {
    if (period <= 0.0) {
        return value;
    }
    f64 wrapped = std::fmod(value, period);
    if (wrapped < 0.0) {
        wrapped += period;
    }
    return wrapped;
}

f64 clamp_near_range(f64 value, f64 min, f64 max) {
    if (value < min && value > min - kTimeMapEpsilon) {
        return min;
    }
    if (value > max && value < max + kTimeMapEpsilon) {
        return max;
    }
    return value;
}

f64 ping_pong_positive(f64 value, f64 span) {
    if (span <= 0.0) {
        return value;
    }
    const f64 cycle = span * 2.0;
    f64 reflected = wrap_positive(value, cycle);
    if (reflected > span) {
        reflected = cycle - reflected;
    }
    return reflected;
}

Result<void> validate_time_map(const NestedTimeMap& map) {
    if (map.duration <= Rational()) {
        return Status::invalid_argument("nested time map requires positive container duration",
                                        "node.object_model");
    }
    if (map.source_duration <= Rational()) {
        return Status::invalid_argument("nested time map requires positive source duration",
                                        "node.object_model");
    }
    if (std::abs(map.speed) < 1e-9) {
        return Status::invalid_argument("nested time map speed must be non-zero",
                                        "node.object_model");
    }
    return {};
}

Result<void> validate_binding_kind(ObjectKind kind, std::string_view message) {
    if (kind == ObjectKind::Unknown) {
        return Status::invalid_argument(std::string(message), "node.object_model");
    }
    return {};
}

} // namespace

const char* object_kind_name(ObjectKind kind) {
    switch (kind) {
    case ObjectKind::Unknown: return "unknown";
    case ObjectKind::Project: return "project";
    case ObjectKind::Timeline: return "timeline";
    case ObjectKind::Sequence: return "sequence";
    case ObjectKind::HistoryRecord: return "history_record";
    case ObjectKind::DeliveryPackage: return "delivery_package";
    case ObjectKind::NodeGraphDocument: return "node_graph_document";
    case ObjectKind::Composition: return "composition";
    case ObjectKind::CompositionRoundtrip: return "composition_roundtrip";
    case ObjectKind::NestedComposition: return "nested_composition";
    case ObjectKind::ShotContainer: return "shot_container";
    case ObjectKind::ShotVersion: return "shot_version";
    case ObjectKind::ApprovalTicket: return "approval_ticket";
    case ObjectKind::EffectStack: return "effect_stack";
    case ObjectKind::OfxChain: return "ofx_chain";
    }
    return "unknown";
}

bool LifecycleAnchor::is_valid() const {
    return !object_id.is_nil() || !external_locator.empty();
}

Result<void> LifecycleAnchor::validate() const {
    HOLA_TRY(validate_binding_kind(kind, "lifecycle anchor requires a concrete object kind"));
    if (object_id.is_nil() && external_locator.empty()) {
        return Status::invalid_argument(
            "lifecycle anchor requires an internal id or external locator",
            "node.object_model");
    }
    if (!external_locator.empty() && interface_name.empty()) {
        return Status::invalid_argument(
            "external lifecycle anchor requires an interface name",
            "node.object_model");
    }
    return {};
}

bool ObjectLifecycleRoute::is_bound() const {
    return project.is_valid() || timeline.is_valid() || history.is_valid() || delivery.is_valid();
}

bool ObjectLifecycleRoute::has_project_binding() const {
    return project.is_valid();
}

bool ObjectLifecycleRoute::has_timeline_binding() const {
    return timeline.is_valid();
}

bool ObjectLifecycleRoute::has_history_binding() const {
    return history.is_valid();
}

bool ObjectLifecycleRoute::has_delivery_binding() const {
    return delivery.is_valid();
}

Result<void> ObjectLifecycleRoute::validate() const {
    if (project.is_valid()) {
        HOLA_TRY(project.validate());
        if (project.kind != ObjectKind::Project) {
            return Status::invalid_argument("project lifecycle anchor must target a project object",
                                            "node.object_model");
        }
    }
    if (timeline.is_valid()) {
        HOLA_TRY(timeline.validate());
    }
    if (history.is_valid()) {
        HOLA_TRY(history.validate());
        if (history.kind != ObjectKind::HistoryRecord) {
            return Status::invalid_argument(
                "history lifecycle anchor must target a history record",
                "node.object_model");
        }
    }
    if (delivery.is_valid()) {
        HOLA_TRY(delivery.validate());
        if (delivery.kind != ObjectKind::DeliveryPackage) {
            return Status::invalid_argument(
                "delivery lifecycle anchor must target a delivery package",
                "node.object_model");
        }
    }
    return {};
}

ObjectLifecycleRoute ObjectLifecycleRoute::inherit_missing(const ObjectLifecycleRoute& fallback) const {
    ObjectLifecycleRoute route = *this;
    if (!route.project.is_valid() && fallback.project.is_valid()) {
        route.project = fallback.project;
    }
    if (!route.timeline.is_valid() && fallback.timeline.is_valid()) {
        route.timeline = fallback.timeline;
    }
    if (!route.history.is_valid() && fallback.history.is_valid()) {
        route.history = fallback.history;
    }
    if (!route.delivery.is_valid() && fallback.delivery.is_valid()) {
        route.delivery = fallback.delivery;
    }
    return route;
}

bool ObjectRef::is_valid() const {
    return !object_id.is_nil() || !external_locator.empty();
}

bool ObjectRef::is_internal() const {
    return !object_id.is_nil();
}

bool ObjectRef::has_version() const {
    return !version_id.is_nil();
}

bool ObjectRef::targets_kind(ObjectKind expected_kind) const {
    return kind == expected_kind;
}

bool ObjectRef::same_identity(const ObjectRef& other) const {
    if (kind != other.kind) {
        return false;
    }
    if (!object_id.is_nil() && !other.object_id.is_nil()) {
        return object_id == other.object_id;
    }
    if (!external_locator.empty() && !other.external_locator.empty()) {
        return interface_name == other.interface_name && external_locator == other.external_locator;
    }
    return false;
}

bool ObjectRef::matches_exact(const ObjectRef& other) const {
    if (!same_identity(other)) {
        return false;
    }
    if (version_id.is_nil() || other.version_id.is_nil()) {
        return version_id.is_nil() && other.version_id.is_nil();
    }
    return version_id == other.version_id;
}

bool ObjectRef::matches(const ObjectRef& other) const {
    if (!same_identity(other)) {
        return false;
    }
    if (!version_id.is_nil() && !other.version_id.is_nil()) {
        return version_id == other.version_id;
    }
    return true;
}

Result<void> ObjectRef::validate() const {
    HOLA_TRY(validate_binding_kind(kind, "object reference requires a concrete object kind"));
    if (object_id.is_nil() && external_locator.empty()) {
        return Status::invalid_argument("object reference requires an internal id or external locator",
                                        "node.object_model");
    }
    if (!external_locator.empty() && interface_name.empty()) {
        return Status::invalid_argument("external object reference requires an interface name",
                                        "node.object_model");
    }
    return {};
}

ObjectRef ObjectRef::with_version(const StableId& new_version_id) const {
    ObjectRef copy = *this;
    copy.version_id = new_version_id;
    return copy;
}

bool VersionBoundary::is_valid() const {
    return !lineage_id.is_nil() && !version_id.is_nil() && revision > 0;
}

bool VersionBoundary::same_lineage(const VersionBoundary& other) const {
    return !lineage_id.is_nil() && lineage_id == other.lineage_id;
}

bool VersionBoundary::is_initial_revision() const {
    return revision == 1 && generation == 0 && parent_version_id.is_nil();
}

bool VersionBoundary::is_successor_of(const VersionBoundary& parent) const {
    return validate_successor(parent).ok();
}

Result<void> VersionBoundary::validate_successor(const VersionBoundary& parent) const {
    if (!parent.is_valid()) {
        return Status::invalid_argument("parent version boundary is invalid", "node.object_model");
    }
    if (!is_valid()) {
        return Status::invalid_argument("successor version boundary is invalid", "node.object_model");
    }
    if (!same_lineage(parent)) {
        return Status::failed_precondition("version successor must remain in the same lineage",
                                           "node.object_model");
    }
    if (version_id == parent.version_id) {
        return Status::failed_precondition("successor version id must differ from parent version id",
                                           "node.object_model");
    }
    if (parent_version_id != parent.version_id) {
        return Status::failed_precondition("successor version must reference the parent version id",
                                           "node.object_model");
    }
    if (revision != parent.revision + 1) {
        return Status::failed_precondition("successor version revision must increment by one",
                                           "node.object_model");
    }
    if (generation != parent.generation + 1) {
        return Status::failed_precondition("successor version generation must increment by one",
                                           "node.object_model");
    }
    return {};
}

bool NestedTimeMap::is_valid() const {
    return validate_time_map(*this).ok();
}

Result<Rational> NestedTimeMap::map_container_to_source(const Rational& time) const {
    HOLA_TRY(validate_time_map(*this));

    const Rational relative = time - container_in;
    if (wrap == TimeWrapContract::Clamp &&
        (relative < Rational() || relative > duration)) {
        return Status::invalid_argument("container time is outside nested range",
                                        "node.object_model");
    }

    const f64 source_span = source_duration.to_double();
    const f64 initial_offset = speed > 0.0 ? 0.0 : source_span;
    const f64 linear_source_offset = initial_offset + relative.to_double() * speed;

    f64 source_offset = 0.0;
    switch (wrap) {
    case TimeWrapContract::Clamp:
        source_offset = clamp_near_range(linear_source_offset, 0.0, source_span);
        if (source_offset < -kTimeMapEpsilon || source_offset > source_span + kTimeMapEpsilon) {
            return Status::failed_precondition("mapped source time is outside nested source range",
                                               "node.object_model");
        }
        break;
    case TimeWrapContract::Loop:
        source_offset = wrap_positive(linear_source_offset, source_span);
        break;
    case TimeWrapContract::PingPong:
        source_offset = ping_pong_positive(linear_source_offset, source_span);
        break;
    }

    return source_in + Rational::from_double(source_offset, 1000000);
}

Result<Rational> NestedTimeMap::map_source_to_container(const Rational& time) const {
    HOLA_TRY(validate_time_map(*this));

    const f64 source_span = source_duration.to_double();
    f64 source_offset = (time - source_in).to_double();
    switch (wrap) {
    case TimeWrapContract::Clamp:
        source_offset = clamp_near_range(source_offset, 0.0, source_span);
        if (source_offset < -kTimeMapEpsilon || source_offset > source_span + kTimeMapEpsilon) {
            return Status::invalid_argument("source time is outside nested source range",
                                            "node.object_model");
        }
        break;
    case TimeWrapContract::Loop:
        source_offset = wrap_positive(source_offset, source_span);
        break;
    case TimeWrapContract::PingPong:
        source_offset = ping_pong_positive(source_offset, source_span);
        break;
    }

    f64 container_offset = 0.0;
    if (speed > 0.0) {
        container_offset = source_offset / speed;
    } else {
        container_offset = (source_offset - source_span) / speed;
    }

    if (wrap == TimeWrapContract::Clamp) {
        container_offset = clamp_near_range(container_offset, 0.0, duration.to_double());
        const f64 container_span = duration.to_double();
        if (container_offset < -kTimeMapEpsilon ||
            container_offset > container_span + kTimeMapEpsilon) {
            return Status::failed_precondition("mapped container time is outside nested range",
                                               "node.object_model");
        }
    }

    return container_in + Rational::from_double(container_offset, 1000000);
}

VersionBoundary make_initial_version(std::string_view label) {
    VersionBoundary boundary;
    boundary.lineage_id = StableId::generate();
    boundary.version_id = StableId::generate();
    boundary.parent_version_id = {};
    boundary.schema_version = {1, 0, 0};
    boundary.revision = 1;
    boundary.generation = 0;
    boundary.locked = false;
    boundary.label = std::string(label);
    return boundary;
}

VersionBoundary make_next_version(const VersionBoundary& current, std::string_view label) {
    VersionBoundary boundary;
    boundary.lineage_id = current.lineage_id;
    boundary.version_id = StableId::generate();
    boundary.parent_version_id = current.version_id;
    boundary.schema_version = current.schema_version;
    boundary.revision = current.revision + 1;
    boundary.generation = current.generation + 1;
    boundary.locked = false;
    boundary.label = std::string(label);
    return boundary;
}

LifecycleAnchor make_internal_anchor(ObjectKind kind,
                                     const StableId& object_id,
                                     std::string_view interface_name) {
    LifecycleAnchor anchor;
    anchor.kind = kind;
    anchor.object_id = object_id;
    anchor.interface_name = std::string(interface_name);
    return anchor;
}

ObjectRef make_internal_ref(ObjectKind kind,
                            const StableId& object_id,
                            const StableId& version_id,
                            std::string_view type_name,
                            std::string_view interface_name) {
    ObjectRef ref;
    ref.kind = kind;
    ref.object_id = object_id;
    ref.version_id = version_id;
    ref.type_name = std::string(type_name);
    ref.interface_name = std::string(interface_name);
    return ref;
}

void register_object_model_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_named_type<LifecycleAnchor>("hola.node.LifecycleAnchor");
        register_named_type<ObjectLifecycleRoute>("hola.node.ObjectLifecycleRoute");
        register_named_type<ObjectRef>("hola.node.ObjectRef");
        register_named_type<VersionBoundary>("hola.node.VersionBoundary");
        register_named_type<TimeWrapContract>("hola.node.TimeWrapContract");
        register_named_type<NestedTimeMap>("hola.node.NestedTimeMap");
    });
}

} // namespace hola::node
