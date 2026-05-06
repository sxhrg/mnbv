#include "hola/animation/object_model.h"

#include <algorithm>
#include <cmath>

namespace hola::animation {

namespace {

constexpr std::string_view kAnimationObjectModelDomain = "animation.object_model";
constexpr std::string_view kPlaceholderAnimationObjectType = "hola.animation.placeholder";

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

std::string make_channel_key(const expr::ParameterAddress& address) {
    return address.scope.empty() ? address.parameter : address.scope + ":" + address.parameter;
}

std::string describe_target(const node::ObjectRef& target) {
    if (!target.type_name.empty()) {
        return target.type_name;
    }
    if (!target.interface_name.empty()) {
        return target.interface_name;
    }
    return std::string(node::object_kind_name(target.kind));
}

std::string describe_metadata(const std::unordered_map<std::string, std::string>& metadata) {
    if (metadata.empty()) {
        return {};
    }

    std::vector<std::pair<std::string, std::string>> entries(metadata.begin(), metadata.end());
    std::sort(entries.begin(),
              entries.end(),
              [](const auto& lhs, const auto& rhs) { return lhs.first < rhs.first; });

    std::string summary;
    for (size_t index = 0; index < entries.size(); ++index) {
        if (index != 0) {
            summary += ';';
        }
        summary += entries[index].first;
        summary += '=';
        summary += entries[index].second;
    }
    return summary;
}

std::string describe_rational(const Rational& value) {
    return std::to_string(value.num()) + "/" + std::to_string(value.den());
}

std::string describe_time_context(const BridgeTimeContext& context) {
    if (!context.is_bound()) {
        return {};
    }

    std::string summary;
    if (context.container_duration > Rational()) {
        summary += "container=" + describe_rational(context.container_duration);
    }
    if (context.source_duration > Rational()) {
        if (!summary.empty()) {
            summary += ';';
        }
        summary += "source=" + describe_rational(context.source_duration);
    }
    return summary;
}

bool time_context_equals(const BridgeTimeContext& lhs, const BridgeTimeContext& rhs) {
    return lhs.container_duration == rhs.container_duration &&
           lhs.source_duration == rhs.source_duration;
}

f64 initial_bridge_sample_time(const ChannelTimeModel& model) {
    if (!model.has_range()) {
        return model.offset;
    }

    const f64 start = model.range_start;
    const f64 end = model.range_end;
    const f64 length = end - start;
    if (length <= 1e-9) {
        return start;
    }

    if (model.wrap == TimeWrapMode::Clamp) {
        return std::clamp(model.offset, start, end);
    }

    const f64 local = model.offset - start;
    if (model.wrap == TimeWrapMode::Loop) {
        return start + wrap_positive(local, length);
    }
    return start + ping_pong_positive(local, length);
}

node::TimeWrapContract to_node_time_wrap_contract(TimeWrapMode wrap) {
    switch (wrap) {
    case TimeWrapMode::Clamp: return node::TimeWrapContract::Clamp;
    case TimeWrapMode::Loop: return node::TimeWrapContract::Loop;
    case TimeWrapMode::PingPong: return node::TimeWrapContract::PingPong;
    }
    return node::TimeWrapContract::Clamp;
}

TimeWrapMode time_wrap_mode_from_node_contract(node::TimeWrapContract wrap) {
    switch (wrap) {
    case node::TimeWrapContract::Clamp: return TimeWrapMode::Clamp;
    case node::TimeWrapContract::Loop: return TimeWrapMode::Loop;
    case node::TimeWrapContract::PingPong: return TimeWrapMode::PingPong;
    }
    return TimeWrapMode::Clamp;
}

} // namespace

Result<void> BridgeTimeContext::validate() const {
    if (!is_bound()) {
        return {};
    }

    if (container_duration < Rational()) {
        return Status::invalid_argument("bridge time context container duration must be non-negative",
                                        std::string(kAnimationObjectModelDomain));
    }
    if (source_duration < Rational()) {
        return Status::invalid_argument("bridge time context source duration must be non-negative",
                                        std::string(kAnimationObjectModelDomain));
    }
    if (container_duration.is_zero() && source_duration.is_zero()) {
        return Status::invalid_argument("bridge time context must describe a positive duration",
                                        std::string(kAnimationObjectModelDomain));
    }
    return {};
}

node::ObjectRef BridgeDescriptor::target_ref() const {
    return target;
}

bool BridgeDescriptor::is_valid() const {
    return validate().ok();
}

Result<void> BridgeDescriptor::validate() const {
    if (object_id.is_nil()) {
        return Status::invalid_argument("bridge descriptor is missing animation object id",
                                        std::string(kAnimationObjectModelDomain));
    }

    if (!target.is_valid()) {
        return Status::invalid_argument("bridge descriptor target is not bound",
                                        std::string(kAnimationObjectModelDomain));
    }

    HOLA_TRY(time_context.validate());
    HOLA_TRY(target.validate());
    return {};
}

bool ValidationReport::has_errors() const {
    return error_count() > 0;
}

u32 ValidationReport::error_count() const {
    return static_cast<u32>(std::count_if(
        issues.begin(),
        issues.end(),
        [](const ValidationIssue& issue) {
            return !issue.status.ok() || issue.severity == expr::DiagnosticSeverity::Error;
        }));
}

u32 ValidationReport::warning_count() const {
    return static_cast<u32>(std::count_if(
        issues.begin(),
        issues.end(),
        [](const ValidationIssue& issue) {
            return issue.status.ok() && issue.severity == expr::DiagnosticSeverity::Warning;
        }));
}

Result<void> ChannelTimeModel::validate() const {
    if (!enabled) {
        return {};
    }
    if (std::abs(scale) < 1e-9) {
        return Status::invalid_argument("channel time scale must be non-zero",
                                        std::string(kAnimationObjectModelDomain));
    }
    if (has_range() && range_end <= range_start) {
        return Status::invalid_argument("channel time range must be strictly increasing",
                                        std::string(kAnimationObjectModelDomain));
    }
    return {};
}

Result<node::NestedTimeMap> to_nested_time_map(const ChannelTimeModel& model,
                                               const Rational& container_duration,
                                               const Rational& source_duration) {
    HOLA_TRY(model.validate());

    node::NestedTimeMap map;
    map.container_in = {};
    map.duration = container_duration.is_null() ? Rational() : container_duration;

    if (!model.enabled) {
        map.source_in = {};
        map.speed = 1.0;
        map.wrap = node::TimeWrapContract::Clamp;

        if (!source_duration.is_null() && source_duration > Rational()) {
            map.source_duration = source_duration;
        } else if (map.duration > Rational()) {
            map.source_duration = map.duration;
        }

        if (map.duration <= Rational()) {
            map.duration = map.source_duration > Rational()
                ? map.source_duration
                : Rational(1, 1);
        }
        if (map.source_duration <= Rational()) {
            map.source_duration = map.duration;
        }
        return map;
    }

    map.speed = model.scale;
    map.wrap = to_node_time_wrap_contract(model.wrap);

    if (model.has_range()) {
        const f64 source_span = model.range_end - model.range_start;
        if (model.wrap == TimeWrapMode::Clamp &&
            (model.offset < model.range_start - 1e-9 || model.offset > model.range_end + 1e-9)) {
            return Status::failed_precondition(
                "clamped channel time range with out-of-range offset is not representable as nested time map",
                std::string(kAnimationObjectModelDomain));
        }
        map.source_duration = Rational::from_double(source_span, 1000000);
    } else if (!source_duration.is_null() && source_duration > Rational()) {
        map.source_duration = source_duration;
    } else if (map.duration > Rational()) {
        map.source_duration = Rational::from_double(
            map.duration.to_double() * std::abs(map.speed),
            1000000);
    }

    if (map.duration <= Rational()) {
        if (map.source_duration > Rational() && std::abs(map.speed) > 1e-9) {
            map.duration = Rational::from_double(
                map.source_duration.to_double() / std::abs(map.speed),
                1000000);
        } else {
            map.duration = Rational(1, 1);
        }
    }
    if (map.source_duration <= Rational()) {
        map.source_duration = Rational::from_double(
            map.duration.to_double() * std::abs(map.speed),
            1000000);
    }

    const f64 initial_sample = initial_bridge_sample_time(model);
    const f64 source_span = map.source_duration.to_double();
    const f64 source_in = map.speed < 0.0 ? initial_sample - source_span : initial_sample;
    map.source_in = Rational::from_double(source_in, 1000000);
    return map;
}

ChannelTimeModel channel_time_model_from_nested_time_map(const node::NestedTimeMap& map) {
    ChannelTimeModel model;
    if (!map.is_valid()) {
        return model;
    }

    model.enabled = true;
    model.scale = std::abs(map.speed) < 1e-9 ? 1.0 : map.speed;
    model.range_start = map.source_in.to_double();
    model.range_end = model.range_start + map.source_duration.to_double();
    model.offset = model.scale < 0.0 ? model.range_end : model.range_start;
    model.wrap = time_wrap_mode_from_node_contract(map.wrap);
    return model;
}

bool BatchReport::has_blocking_errors() const {
    if (!status.ok()) {
        return true;
    }

    return std::any_of(
        diagnostics.begin(),
        diagnostics.end(),
        [](const Diagnostic& diagnostic) {
            return !diagnostic.status.ok() ||
                   diagnostic.severity == expr::DiagnosticSeverity::Error;
        });
}

ObjectModel::ObjectModel() {
    register_animation_object_model_types();

    runtime_.on_value_changed.connect([this](const expr::ParameterAddress& address,
                                             const expr::ParamValue& value) {
        if (auto* channel = find_channel_mut(address); channel != nullptr) {
            update_channel_value(*channel, value);
            sync_runtime_binding_state(*channel);
        }
    });
}

ObjectModel::~ObjectModel() = default;

SemanticVersion ObjectModel::schema_version() {
    return {1, 2, 0};
}

void ObjectModel::set_governance_rules(GovernanceRules rules) {
    governance_rules_ = std::move(rules);
}

AnimationObject& ObjectModel::create_object(std::string name,
                                            std::string type_id,
                                            StableId object_id) {
    if (object_id.is_nil()) {
        object_id = StableId::generate();
    }

    if (auto it = objects_.find(object_id); it != objects_.end()) {
        auto& object = *it->second;
        const bool placeholder = object.type_id == kPlaceholderAnimationObjectType;
        const bool missing_name = object.name.empty() && !name.empty();
        const bool missing_type = object.type_id.empty() && !type_id.empty();

        if (placeholder || missing_name || missing_type) {
            const std::string before = object.name + ":" + object.type_id;
            advance_working_version(object, "formalize");
            if (!name.empty()) {
                object.name = std::move(name);
            }
            if (!type_id.empty()) {
                object.type_id = std::move(type_id);
            }
            object.schema_version = schema_version();
            append_audit(object_id,
                         "object",
                         placeholder ? "formalize" : "update",
                         before,
                         object.name + ":" + object.type_id,
                         {},
                         placeholder
                             ? "formalized placeholder animation object"
                             : "completed missing animation object metadata");
        }
        return *it->second;
    }

    auto object = std::make_shared<AnimationObject>();
    object->object_id = object_id;
    object->name = std::move(name);
    object->type_id = std::move(type_id);
    object->schema_version = schema_version();
    object->version = node::make_initial_version("create");
    ensure_object_version(*object, "create");
    object->revision = revision_;

    auto* raw = object.get();
    objects_[object_id] = std::move(object);
    append_audit(object_id,
                 "object",
                 "create",
                 {},
                 raw->name + ":" + raw->type_id,
                 {},
                 "created animation object");
    return *raw;
}

Result<void> ObjectModel::update_lifecycle(const StableId& object_id, LifecycleRoute route) {
    auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    if (governance_rules_.require_valid_lifecycle_routes) {
        HOLA_TRY(route.validate());
    }

    advance_working_version(*object, "lifecycle");
    const std::string before = object->lifecycle.is_bound() ? "bound" : "unbound";
    object->lifecycle = std::move(route);
    const std::string after = object->lifecycle.is_bound() ? "bound" : "unbound";
    append_audit(object_id,
                 "lifecycle",
                 "update",
                 before,
                 after,
                 {},
                 "updated animation lifecycle route");
    return {};
}

Result<void> ObjectModel::remove_object(const StableId& object_id) {
    auto it = objects_.find(object_id);
    if (it == objects_.end()) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    HOLA_TRY(maybe_create_destructive_checkpoint("remove object"));

    for (const auto& [_, channel] : it->second->channels) {
        unindex_alias(channel.alias);
        drop_runtime_binding(channel.address);
    }

    const std::string before = it->second->name + ":" + it->second->type_id;
    objects_.erase(it);
    append_audit(object_id,
                 "object",
                 "remove",
                 before,
                 {},
                 {},
                 "removed animation object");
    return {};
}

Result<void> ObjectModel::clear_object(const StableId& object_id) {
    auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    HOLA_TRY(maybe_create_destructive_checkpoint("clear object"));

    for (const auto& [_, channel] : object->channels) {
        unindex_alias(channel.alias);
        drop_runtime_binding(channel.address);
    }

    advance_working_version(*object, "clear");
    object->time_context.reset();
    object->channels.clear();
    object->bridges.clear();
    object->metadata.clear();
    append_audit(object_id,
                 "object",
                 "clear",
                 {},
                 {},
                 {},
                 "cleared animation object payload");
    return {};
}

void ObjectModel::clear() {
    objects_.clear();
    alias_index_.clear();
    runtime_.clear();
    diagnostics_.clear();
    audit_log_.clear();
    versions_.clear();
    recovery_points_.clear();
    version_payloads_.clear();
    recovery_payloads_.clear();
    revision_ = 0;
    last_recovery_count_ = 0;
}

bool ObjectModel::contains(const StableId& object_id) const {
    return objects_.find(object_id) != objects_.end();
}

AnimationObject* ObjectModel::find_object(const StableId& object_id) {
    auto it = objects_.find(object_id);
    return it == objects_.end() ? nullptr : it->second.get();
}

const AnimationObject* ObjectModel::find_object(const StableId& object_id) const {
    auto it = objects_.find(object_id);
    return it == objects_.end() ? nullptr : it->second.get();
}

std::vector<StableId> ObjectModel::object_ids() const {
    std::vector<StableId> ids;
    ids.reserve(objects_.size());
    for (const auto& [object_id, _] : objects_) {
        ids.push_back(object_id);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

u32 ObjectModel::object_count() const {
    return static_cast<u32>(objects_.size());
}

u32 ObjectModel::channel_count() const {
    return count_channels(capture_state().objects);
}

Result<AnimationChannel*> ObjectModel::ensure_channel(const expr::ParameterAddress& address,
                                                      expr::ParamValue base_value,
                                                      expr::ParamType value_type,
                                                      std::string alias) {
    if (address.owner_id.is_nil()) {
        return Status::invalid_argument("parameter address owner_id is nil",
                                        std::string(kAnimationObjectModelDomain));
    }
    if (address.parameter.empty()) {
        return Status::invalid_argument("parameter address parameter is empty",
                                        std::string(kAnimationObjectModelDomain));
    }

    auto object = get_or_create_placeholder(address);
    const auto key = make_channel_key(address);
    auto [it, inserted] = object->channels.try_emplace(key);
    auto& channel = it->second;

    if (inserted) {
        channel.channel_id = StableId::generate();
        channel.address = address;
        channel.value_type = value_type == expr::ParamType::None
            ? expr::value_type(base_value)
            : value_type;
        channel.base_value = base_value;
        channel.sampled_value = base_value;
        channel.evaluated_value = base_value;
        channel.fallback_value = base_value;
        channel.curve = AnimCurve(address.parameter);
        channel.alias = assign_alias(std::move(alias), address);
        index_alias(address, channel.alias);

        advance_working_version(*object, "ensure_channel");
        channel.revision = revision_;
        record_audit(address,
                     "create_channel",
                     {},
                     expr::value_to_string(channel.base_value),
                     {},
                     "created animation channel");
    } else {
        if (channel.alias.empty()) {
            channel.alias = assign_alias(std::move(alias), address);
            index_alias(address, channel.alias);
        }
        if (channel.value_type == expr::ParamType::None) {
            channel.value_type = value_type == expr::ParamType::None
                ? expr::value_type(base_value)
                : value_type;
        }
    }

    return &channel;
}

Result<void> ObjectModel::attach_bridge(const StableId& object_id, BridgeDescriptor bridge) {
    auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    bridge.object_id = object_id;
    if (bridge.display_name.empty()) {
        bridge.display_name = describe_target(bridge.target_ref());
    }
    if (bridge.core_route.empty()) {
        bridge.core_route = bridge.target.interface_name.empty()
            ? std::string(node::object_kind_name(bridge.target.kind))
            : bridge.target.interface_name;
    }
    if (bridge.type_id.empty()) {
        bridge.type_id = bridge.target.type_name;
    }
    if (bridge.external_key.empty()) {
        bridge.external_key = bridge.target.external_locator;
    }

    HOLA_TRY(bridge.validate());

    advance_working_version(*object, "bridge");
    auto existing = std::find_if(
        object->bridges.begin(),
        object->bridges.end(),
        [&](const BridgeDescriptor& candidate) {
            return candidate.kind == bridge.kind &&
                   candidate.target.matches_exact(bridge.target);
        });
    BridgeDescriptor* stored_bridge = nullptr;
    const bool replaced_existing = existing != object->bridges.end();
    if (existing == object->bridges.end()) {
        object->bridges.push_back(std::move(bridge));
        stored_bridge = &object->bridges.back();
    } else {
        *existing = std::move(bridge);
        stored_bridge = &(*existing);
    }

    append_audit(object_id,
                 "bridge",
                 "attach",
                 {},
                 stored_bridge != nullptr ? stored_bridge->display_name : std::string{},
                 {},
                 replaced_existing
                     ? "updated core bridge binding on animation object"
                     : "attached core bridge to animation object");
    return {};
}

Result<void> ObjectModel::set_object_time_context(const StableId& object_id,
                                                  BridgeTimeContext time_context) {
    auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }
    if (!time_context.is_bound()) {
        return Status::invalid_argument("animation object time context must be bound",
                                        std::string(kAnimationObjectModelDomain));
    }

    HOLA_TRY(time_context.validate());
    if (object->time_context.has_value() &&
        time_context_equals(*object->time_context, time_context)) {
        return {};
    }

    const std::string before = object->time_context.has_value()
        ? describe_time_context(*object->time_context)
        : std::string{};
    const std::string after = describe_time_context(time_context);
    advance_working_version(*object, "time_context");
    object->time_context = std::move(time_context);
    append_audit(object_id,
                 "time_context",
                 "update",
                 before,
                 after,
                 {},
                 "updated animation object time context");
    return {};
}

Result<void> ObjectModel::clear_object_time_context(const StableId& object_id) {
    auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }
    if (!object->time_context.has_value()) {
        return {};
    }

    const std::string before = describe_time_context(*object->time_context);
    advance_working_version(*object, "time_context");
    object->time_context.reset();
    append_audit(object_id,
                 "time_context",
                 "clear",
                 before,
                 {},
                 {},
                 "cleared animation object time context");
    return {};
}

Result<void> ObjectModel::set_object_metadata(
    const StableId& object_id,
    std::unordered_map<std::string, std::string> metadata) {
    auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    if (object->metadata == metadata) {
        return {};
    }

    const std::string before = describe_metadata(object->metadata);
    const std::string after = describe_metadata(metadata);
    advance_working_version(*object, "metadata");
    object->metadata = std::move(metadata);
    append_audit(object_id,
                 "metadata",
                 "replace",
                 before,
                 after,
                 {},
                 "updated animation object metadata");
    return {};
}

Result<void> ObjectModel::set_base_value(const expr::ParameterAddress& address, expr::ParamValue value) {
    const auto channel_result = require_channel_mut(address);
    if (!channel_result.ok()) {
        return channel_result.error();
    }
    auto* channel = channel_result.value();
    auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    advance_working_version(*object, "base_value");
    channel->revision = revision_;
    const std::string before = expr::value_to_string(channel->base_value);
    channel->base_value = std::move(value);
    if (channel->value_type == expr::ParamType::None) {
        channel->value_type = expr::value_type(channel->base_value);
    }

    if (!channel->curve_enabled && runtime_.find(address) == nullptr) {
        restore_non_expression_output(*channel);
    } else if (auto* binding = runtime_.find(address); binding != nullptr) {
        binding->fallback_value = current_source_value(*channel);
        binding->output_type = channel->value_type;
    }

    record_audit(address,
                 "set_base_value",
                 before,
                 expr::value_to_string(channel->base_value),
                 {},
                 "updated animation channel base value");
    return {};
}

Result<void> ObjectModel::set_static_value(const expr::ParameterAddress& address, expr::ParamValue value) {
    const auto channel_result = require_channel_mut(address);
    if (!channel_result.ok()) {
        return channel_result.error();
    }
    auto* channel = channel_result.value();
    auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    if (channel->curve_enabled || !channel->expression_text.empty()) {
        HOLA_TRY(maybe_create_destructive_checkpoint("set static value"));
    }

    advance_working_version(*object, "static_value");
    channel->revision = revision_;
    const std::string before = expr::value_to_string(channel->evaluated_value);

    channel->base_value = std::move(value);
    channel->value_type = expr::value_type(channel->base_value);
    channel->curve = AnimCurve(address.parameter);
    channel->curve_enabled = false;
    channel->expression_text.clear();
    channel->expression_enabled = false;
    channel->time_model = {};
    drop_runtime_binding(address);
    restore_non_expression_output(*channel);

    record_audit(address,
                 "set_static_value",
                 before,
                 expr::value_to_string(channel->evaluated_value),
                 {},
                 "collapsed animation channel to static value");
    return {};
}

Result<void> ObjectModel::set_curve(const expr::ParameterAddress& address, AnimCurve curve) {
    const auto channel_result = require_channel_mut(address);
    if (!channel_result.ok()) {
        return channel_result.error();
    }
    auto* channel = channel_result.value();
    auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    advance_working_version(*object, "curve");
    channel->revision = revision_;
    const std::string before = std::to_string(channel->curve.point_count());

    channel->curve = std::move(curve);
    channel->curve_enabled = channel->curve.point_count() > 0;
    const f64 sample_time = remap_time(channel->time_model, 0.0);
    if (channel->curve_enabled) {
        channel->sampled_value = expr::cast_numeric_value(channel->curve.evaluate(sample_time),
                                                          channel->value_type);
    } else {
        channel->sampled_value = channel->base_value;
    }

    if (auto* binding = runtime_.find(address); binding != nullptr) {
        binding->fallback_value = current_source_value(*channel);
    } else {
        restore_non_expression_output(*channel);
    }

    record_audit(address,
                 "set_curve",
                 before,
                 std::to_string(channel->curve.point_count()),
                 {},
                 "attached animation curve");
    return {};
}

Result<void> ObjectModel::clear_curve_layer(const expr::ParameterAddress& address) {
    const auto channel_result = require_channel_mut(address);
    if (!channel_result.ok()) {
        return channel_result.error();
    }
    auto* channel = channel_result.value();
    auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    if (!channel->curve_enabled) {
        return {};
    }

    HOLA_TRY(maybe_create_destructive_checkpoint("clear curve layer"));

    advance_working_version(*object, "clear_curve");
    channel->revision = revision_;
    channel->curve = AnimCurve(address.parameter);
    channel->curve_enabled = false;
    channel->sampled_value = channel->base_value;

    if (auto* binding = runtime_.find(address); binding != nullptr) {
        binding->fallback_value = channel->base_value;
    } else {
        restore_non_expression_output(*channel);
    }

    record_audit(address,
                 "clear_curve",
                 {},
                 {},
                 {},
                 "removed animation curve layer");
    return {};
}

Result<void> ObjectModel::set_curve_enabled(const expr::ParameterAddress& address, bool enabled) {
    const auto channel_result = require_channel_mut(address);
    if (!channel_result.ok()) {
        return channel_result.error();
    }
    auto* channel = channel_result.value();
    auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    advance_working_version(*object, "curve_enabled");
    channel->revision = revision_;
    const std::string before = channel->curve_enabled ? "true" : "false";
    channel->curve_enabled = enabled && channel->curve.point_count() > 0;
    channel->sampled_value = channel->curve_enabled
        ? expr::cast_numeric_value(channel->curve.evaluate(remap_time(channel->time_model, 0.0)),
                                   channel->value_type)
        : channel->base_value;

    if (auto* binding = runtime_.find(address); binding != nullptr) {
        binding->fallback_value = current_source_value(*channel);
    } else {
        restore_non_expression_output(*channel);
    }

    record_audit(address,
                 "set_curve_enabled",
                 before,
                 channel->curve_enabled ? "true" : "false",
                 {},
                 "toggled animation curve layer");
    return {};
}

} // namespace hola::animation
