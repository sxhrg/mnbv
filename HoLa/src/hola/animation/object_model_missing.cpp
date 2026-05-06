#include "hola/animation/object_model.h"
#include "hola/timeline/sequence.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <utility>

namespace hola::animation {

namespace {

constexpr std::string_view kAnimationObjectModelDomain = "animation.object_model";
constexpr std::string_view kPlaceholderAnimationObjectType = "hola.animation.placeholder";

i64 wall_time_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string make_channel_key(const expr::ParameterAddress& address) {
    return address.scope.empty() ? address.parameter : address.scope + ":" + address.parameter;
}

std::string format_channel_property(const expr::ParameterAddress& address) {
    return address.scope.empty() ? address.parameter : address.scope + "." + address.parameter;
}

std::string external_locator_from_pointer(std::string_view prefix, const void* pointer) {
    std::ostringstream oss;
    oss << prefix << "@" << pointer;
    return oss.str();
}

Rational track_duration(const ::hola::TrackNode& track) {
    Rational duration;
    for (const auto& clip : track.clips()) {
        if (clip && clip->out_point() > duration) {
            duration = clip->out_point();
        }
    }
    return duration;
}

BridgeTimeContext bridge_time_context_from_duration(const Rational& container_duration,
                                                    const Rational& source_duration) {
    BridgeTimeContext context;
    if (container_duration > Rational()) {
        context.container_duration = container_duration;
    }
    if (source_duration > Rational()) {
        context.source_duration = source_duration;
    }
    return context;
}

BridgeTimeContext bridge_time_context_from_timeline(const ::hola::TimelineNode& timeline) {
    const Rational duration = timeline.duration();
    return bridge_time_context_from_duration(duration, duration);
}

BridgeTimeContext bridge_time_context_from_track(const ::hola::TrackNode& track) {
    const Rational duration = track_duration(track);
    return bridge_time_context_from_duration(duration, duration);
}

BridgeTimeContext bridge_time_context_from_clip(const ::hola::ClipNode& clip) {
    const Rational container_duration = clip.duration();
    if (container_duration <= Rational()) {
        return {};
    }

    const f64 speed = std::abs(clip.speed());
    const Rational source_duration = speed <= 1e-9
        ? container_duration
        : Rational::from_double(container_duration.to_double() * speed, 1000000);
    return bridge_time_context_from_duration(container_duration, source_duration);
}

bool is_expression_active(const AnimationChannel& channel) {
    return channel.expression_enabled && !channel.expression_text.empty();
}

bool is_context_variable_name(std::string_view name) {
    return name == "time" ||
           name == "frame" ||
           name == "fps" ||
           name == "duration" ||
           name == "value" ||
           name == "speed";
}

void append_issue(ValidationReport& report,
                  expr::DiagnosticSeverity severity,
                  Status status,
                  StableId object_id,
                  expr::ParameterAddress address,
                  std::string stage,
                  std::string message) {
    ValidationIssue issue;
    issue.severity = severity;
    issue.status = std::move(status);
    issue.object_id = object_id;
    issue.address = std::move(address);
    issue.stage = std::move(stage);
    issue.message = std::move(message);
    report.issues.push_back(std::move(issue));
}

u32 recovery_count_of(const expr::RuntimeStore& runtime, const expr::ParameterAddress& address) {
    const auto snapshot = runtime.snapshot(address);
    return snapshot.ok() ? snapshot.value().recovery_count : 0;
}

std::vector<expr::ParameterAddress> normalize_batch_targets(
    const std::vector<expr::ParameterAddress>& targets) {
    std::vector<expr::ParameterAddress> normalized;
    normalized.reserve(targets.size());

    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> seen;
    seen.reserve(targets.size());

    for (const auto& target : targets) {
        if (seen.insert(target).second) {
            normalized.push_back(target);
        }
    }
    return normalized;
}

std::string describe_batch_targets(u32 target_count, u32 evaluated_count, u32 recovered_count) {
    return "targets=" + std::to_string(target_count) +
           ";evaluated=" + std::to_string(evaluated_count) +
           ";recovered=" + std::to_string(recovered_count);
}

bool validation_issue_is_blocking(const ValidationIssue& issue) {
    return !issue.status.ok() || issue.severity == expr::DiagnosticSeverity::Error;
}

bool validation_issue_blocks_targets(
    const ValidationIssue& issue,
    const std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash>& target_addresses,
    const std::unordered_set<StableId, StableIdHash>& target_objects) {
    if (!validation_issue_is_blocking(issue)) {
        return false;
    }

    if (issue.address.owner_id.is_nil() && issue.object_id.is_nil()) {
        return true;
    }

    const bool channel_scoped_issue =
        !issue.address.owner_id.is_nil() ||
        !issue.address.scope.empty() ||
        !issue.address.parameter.empty();
    if (channel_scoped_issue) {
        return target_addresses.contains(issue.address);
    }

    if (!issue.object_id.is_nil() && target_objects.contains(issue.object_id)) {
        return true;
    }

    return false;
}

bool validation_report_blocks_batch(
    const ValidationReport& report,
    const std::vector<expr::ParameterAddress>& explicit_targets,
    bool include_all_if_empty) {
    if (!report.has_errors()) {
        return false;
    }

    if (explicit_targets.empty()) {
        return include_all_if_empty;
    }

    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> target_addresses;
    target_addresses.reserve(explicit_targets.size());
    std::unordered_set<StableId, StableIdHash> target_objects;
    target_objects.reserve(explicit_targets.size());

    for (const auto& target : explicit_targets) {
        target_addresses.insert(target);
        if (!target.owner_id.is_nil()) {
            target_objects.insert(target.owner_id);
        }
    }

    return std::any_of(
        report.issues.begin(),
        report.issues.end(),
        [&](const ValidationIssue& issue) {
            return validation_issue_blocks_targets(issue, target_addresses, target_objects);
        });
}

std::vector<const AnimationChannel*> ordered_channels(const AnimationObject& object) {
    std::vector<const AnimationChannel*> ordered;
    ordered.reserve(object.channels.size());
    for (const auto& [_, channel] : object.channels) {
        ordered.push_back(&channel);
    }
    std::sort(
        ordered.begin(),
        ordered.end(),
        [](const AnimationChannel* lhs, const AnimationChannel* rhs) {
            return expr::address_to_string(lhs->address) < expr::address_to_string(rhs->address);
        });
    return ordered;
}

struct ResolvedTimePropertyContext {
    BridgeTimeContext time_context;
    bool bridge_time_context_bound = false;
    BridgeDescriptor::Kind bridge_kind = BridgeDescriptor::Kind::Generic;
    std::string bridge_display_name;
};

TimePropertyBridgeEntry build_time_property_entry(const AnimationObject& object,
                                                  const AnimationChannel& channel,
                                                  const Rational& container_duration,
                                                  const Rational& source_duration) {
    TimePropertyBridgeEntry entry;
    entry.object_id = object.object_id;
    entry.channel_id = channel.channel_id;
    entry.object_name = object.name;
    entry.address = channel.address;
    entry.alias = channel.alias;
    entry.source_kind = channel.source_kind;
    entry.value_type = channel.value_type;
    entry.recoverable = channel.recoverable;
    entry.object_revision = object.revision;
    entry.channel_revision = channel.revision;
    entry.lifecycle_bound = object.lifecycle.is_bound();
    entry.resolved_container_duration = container_duration;
    entry.resolved_source_duration = source_duration;
    entry.time_model = channel.time_model;
    entry.timed = channel.time_model.enabled;
    entry.bridgeable = !entry.timed;

    if (!entry.timed) {
        return entry;
    }

    const auto exported = to_nested_time_map(channel.time_model, container_duration, source_duration);
    if (!exported.ok()) {
        entry.status = exported.error();
        return entry;
    }

    entry.nested_time_map = exported.value();
    entry.bridgeable = true;
    return entry;
}

Rational resolve_time_property_duration(const Rational& explicit_duration,
                                        const BridgeTimeContext& time_context,
                                        bool use_container_duration) {
    if (explicit_duration > Rational()) {
        return explicit_duration;
    }
    return use_container_duration
        ? time_context.container_duration
        : time_context.source_duration;
}

i32 bridge_time_context_priority(BridgeDescriptor::Kind kind) {
    switch (kind) {
    case BridgeDescriptor::Kind::TimelineClip: return 300;
    case BridgeDescriptor::Kind::TimelineTrack: return 200;
    case BridgeDescriptor::Kind::TimelineNode: return 100;
    default: return 0;
    }
}

ResolvedTimePropertyContext resolve_time_property_context(const AnimationObject& object) {
    ResolvedTimePropertyContext resolved;
    i32 resolved_priority = -2;

    if (object.time_context.has_value() && object.time_context->is_bound()) {
        resolved.time_context = *object.time_context;
        resolved_priority = -1;
    }

    for (const auto& bridge : object.bridges) {
        if (!bridge.has_time_context()) {
            continue;
        }

        const i32 priority = bridge_time_context_priority(bridge.kind);
        if (priority < resolved_priority) {
            continue;
        }

        resolved.time_context = bridge.time_context;
        resolved.bridge_time_context_bound = true;
        resolved.bridge_kind = bridge.kind;
        resolved.bridge_display_name = bridge.display_name;
        resolved_priority = priority;
    }

    return resolved;
}

bool has_resolved_time_property_duration(const Rational& container_duration,
                                         const Rational& source_duration) {
    return container_duration > Rational() || source_duration > Rational();
}

void apply_time_property_context(TimePropertyBridgeEntry& entry,
                                 const ResolvedTimePropertyContext& context) {
    entry.bridge_time_context_bound = context.bridge_time_context_bound;
    entry.bridge_kind = context.bridge_kind;
    entry.bridge_display_name = context.bridge_display_name;

    if (entry.timed &&
        !has_resolved_time_property_duration(entry.resolved_container_duration,
                                             entry.resolved_source_duration)) {
        entry.bridgeable = false;
        entry.nested_time_map.reset();
        if (entry.status.ok()) {
            entry.status = Status::failed_precondition(
                "timed animation property requires object time context, bridge time context, or explicit durations",
                std::string(kAnimationObjectModelDomain));
        }
    }
}

struct ResolvedRuntimeTimeContext {
    Rational container_duration;
    Rational source_duration;
};

ResolvedRuntimeTimeContext resolve_runtime_time_context(const AnimationObject& object,
                                                        const EvaluationOptions& options) {
    ResolvedRuntimeTimeContext resolved;
    i32 resolved_priority = -2;

    if (object.time_context.has_value() && object.time_context->is_bound()) {
        resolved.container_duration = object.time_context->container_duration;
        resolved.source_duration = object.time_context->source_duration;
        resolved_priority = -1;
    }

    for (const auto& bridge : object.bridges) {
        if (!bridge.has_time_context()) {
            continue;
        }

        const i32 priority = bridge_time_context_priority(bridge.kind);
        if (priority < resolved_priority) {
            continue;
        }

        resolved.container_duration = bridge.time_context.container_duration;
        resolved.source_duration = bridge.time_context.source_duration;
        resolved_priority = priority;
    }

    if (resolved.container_duration <= Rational() && options.duration > 0.0) {
        resolved.container_duration = Rational::from_double(options.duration, 1000000);
    }
    if (resolved.source_duration <= Rational() && resolved.container_duration > Rational()) {
        resolved.source_duration = resolved.container_duration;
    } else if (resolved.container_duration <= Rational() &&
               resolved.source_duration > Rational()) {
        resolved.container_duration = resolved.source_duration;
    }

    return resolved;
}

void apply_runtime_time_context(expr::ExpressionContext& context,
                                const AnimationObject& object,
                                const EvaluationOptions& options) {
    const auto resolved = resolve_runtime_time_context(object, options);
    if (resolved.container_duration > Rational()) {
        context.container_duration = resolved.container_duration.to_double();
        context.duration = context.container_duration;
    } else {
        context.container_duration = context.duration;
    }

    if (resolved.source_duration > Rational()) {
        context.source_duration = resolved.source_duration.to_double();
    } else {
        context.source_duration = context.container_duration;
    }
}

} // namespace

Result<ChannelTimeModel> channel_time_model_from_nested_time_map_checked(
    const node::NestedTimeMap& map) {
    if (std::abs(map.speed) < 1e-9) {
        return Status::invalid_argument("nested time map speed must be non-zero",
                                        std::string(kAnimationObjectModelDomain));
    }
    if (map.duration <= Rational()) {
        return Status::invalid_argument("nested time map duration must be positive",
                                        std::string(kAnimationObjectModelDomain));
    }
    if (map.source_duration <= Rational()) {
        return Status::invalid_argument("nested time map source duration must be positive",
                                        std::string(kAnimationObjectModelDomain));
    }
    if (!map.is_valid()) {
        return Status::invalid_argument("nested time map is invalid",
                                        std::string(kAnimationObjectModelDomain));
    }

    auto model = channel_time_model_from_nested_time_map(map);
    HOLA_TRY(model.validate());
    return model;
}

std::shared_ptr<AnimationObject> ObjectModel::get_or_create_placeholder(
    const expr::ParameterAddress& address) {
    if (auto it = objects_.find(address.owner_id); it != objects_.end()) {
        return it->second;
    }

    auto object = std::make_shared<AnimationObject>();
    object->object_id = address.owner_id;
    object->lineage_id = StableId::generate();
    object->name = "AnimationObject";
    object->type_id = "hola.animation.placeholder";
    object->schema_version = schema_version();
    object->version = node::make_initial_version("placeholder");
    object->version.lineage_id = object->lineage_id;
    object->version.schema_version = schema_version();
    object->revision = revision_;
    objects_[address.owner_id] = std::move(object);

    append_audit(address.owner_id,
                 "object",
                 "placeholder",
                 {},
                 "hola.animation.placeholder",
                 {},
                 "created placeholder animation object for channel owner");
    return objects_.at(address.owner_id);
}

Result<AnimationChannel*> ObjectModel::require_channel_mut(const expr::ParameterAddress& address) {
    auto* channel = find_channel_mut(address);
    if (channel == nullptr) {
        return Status::not_found("animation channel not found: " + expr::address_to_string(address),
                                 std::string(kAnimationObjectModelDomain));
    }
    return channel;
}

AnimationChannel* ObjectModel::find_channel_mut(const expr::ParameterAddress& address) {
    auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return nullptr;
    }

    const auto key = make_channel_key(address);
    auto it = object->channels.find(key);
    return it == object->channels.end() ? nullptr : &it->second;
}

const AnimationChannel* ObjectModel::find_channel(const expr::ParameterAddress& address) const {
    auto it = objects_.find(address.owner_id);
    if (it == objects_.end()) {
        return nullptr;
    }

    const auto key = make_channel_key(address);
    auto channel_it = it->second->channels.find(key);
    return channel_it == it->second->channels.end() ? nullptr : &channel_it->second;
}

std::string ObjectModel::assign_alias(std::string requested,
                                      const expr::ParameterAddress& address) const {
    std::string base = requested.empty()
        ? expr::sanitize_alias(address.parameter)
        : expr::sanitize_alias(requested);
    std::string candidate = base;
    i32 suffix = 1;

    while (true) {
        const auto it = alias_index_.find(candidate);
        if (it == alias_index_.end() || it->second == address) {
            return candidate;
        }
        candidate = base + "_" + std::to_string(++suffix);
    }
}

void ObjectModel::index_alias(const expr::ParameterAddress& address, std::string alias) {
    if (!alias.empty()) {
        alias_index_[expr::sanitize_alias(alias)] = address;
    }
}

void ObjectModel::unindex_alias(std::string_view alias) {
    if (!alias.empty()) {
        alias_index_.erase(expr::sanitize_alias(alias));
    }
}

void ObjectModel::record_audit(const expr::ParameterAddress& address,
                               std::string action,
                               std::string before_value,
                               std::string after_value,
                               std::string actor,
                               std::string detail) {
    append_audit(address.owner_id,
                 format_channel_property(address),
                 std::move(action),
                 std::move(before_value),
                 std::move(after_value),
                 std::move(actor),
                 std::move(detail));
}

void ObjectModel::append_audit(StableId object_id,
                               std::string property,
                               std::string action,
                               std::string before_value,
                               std::string after_value,
                               std::string actor,
                               std::string detail) {
    AuditEntry entry;
    entry.revision = revision_;
    entry.object_id = object_id;
    entry.property = std::move(property);
    entry.action = std::move(action);
    entry.actor = std::move(actor);
    entry.before_value = std::move(before_value);
    entry.after_value = std::move(after_value);
    entry.detail = std::move(detail);
    entry.timestamp_ms = current_time_ms();
    audit_log_.push_back(entry);
    on_audit.emit(audit_log_.back());
}

void ObjectModel::record_diagnostic(Diagnostic diagnostic) {
    diagnostic.revision = revision_;
    if (diagnostic.timestamp_ms == 0) {
        diagnostic.timestamp_ms = current_time_ms();
    }
    diagnostics_.push_back(std::move(diagnostic));
    on_diagnostic.emit(diagnostics_.back());
}

void ObjectModel::ingest_runtime_diagnostics() {
    for (const auto& runtime_diagnostic : runtime_.diagnostics()) {
        Diagnostic diagnostic;
        diagnostic.severity = runtime_diagnostic.severity;
        diagnostic.status = runtime_diagnostic.status;
        diagnostic.address = runtime_diagnostic.address;
        diagnostic.stage = runtime_diagnostic.stage;
        diagnostic.message = runtime_diagnostic.message;
        diagnostic.recoverable = runtime_diagnostic.recoverable;
        diagnostic.recovered = runtime_diagnostic.recovered;
        diagnostic.timestamp_ms = runtime_diagnostic.timestamp_ms;
        record_diagnostic(std::move(diagnostic));
    }
}

void ObjectModel::update_channel_value(AnimationChannel& channel, const expr::ParamValue& value) {
    if (!expr::values_equal(channel.evaluated_value, value)) {
        channel.evaluated_value = value;
        on_value_changed.emit(channel.address, channel.evaluated_value);
    } else {
        channel.evaluated_value = value;
    }
    channel.source_kind = compute_source_kind(channel);
}

expr::ParamValue ObjectModel::current_source_value(const AnimationChannel& channel) {
    return channel.curve_enabled ? channel.sampled_value : channel.base_value;
}

void ObjectModel::sync_runtime_binding_state(AnimationChannel& channel) {
    channel.source_kind = compute_source_kind(channel);
    if (auto* binding = runtime_.find(channel.address); binding != nullptr) {
        channel.fallback_value = binding->fallback_value;
        channel.recoverable = binding->recoverable;
    } else {
        channel.fallback_value = current_source_value(channel);
    }
}

void ObjectModel::restore_non_expression_output(AnimationChannel& channel) {
    update_channel_value(channel, current_source_value(channel));
    sync_runtime_binding_state(channel);
}

Result<void> ObjectModel::refresh_runtime_binding(AnimationChannel& channel) {
    if (channel.expression_text.empty()) {
        drop_runtime_binding(channel.address);
        restore_non_expression_output(channel);
        return {};
    }

    expr::RuntimeBinding binding;
    binding.address = channel.address;
    binding.alias = channel.alias;
    binding.expression_text = channel.expression_text;
    binding.output_type = channel.value_type;
    binding.fallback_value = current_source_value(channel);
    binding.last_value = channel.evaluated_value;
    binding.enabled = channel.expression_enabled;
    binding.recoverable = channel.recoverable;

    auto status = runtime_.upsert(std::move(binding));
    if (auto* runtime_binding = runtime_.find(channel.address); runtime_binding != nullptr) {
        runtime_binding->enabled = channel.expression_enabled && runtime_binding->compiled;
        runtime_binding->recoverable = channel.recoverable;
        runtime_binding->fallback_value = current_source_value(channel);
        if (!channel.expression_enabled) {
            runtime_binding->last_value = current_source_value(channel);
        }
    }

    sync_runtime_binding_state(channel);
    if (!status.ok()) {
        ingest_runtime_diagnostics();
        return status.error();
    }
    return {};
}

void ObjectModel::drop_runtime_binding(const expr::ParameterAddress& address) {
    runtime_.remove(address);
}

void ObjectModel::rebuild_runtime_from_objects() {
    runtime_.clear();
    rebuild_alias_index();

    for (const auto& object_id : object_ids()) {
        auto* object = find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        for (auto& [_, channel] : object->channels) {
            channel.source_kind = compute_source_kind(channel);
            if (channel.curve_enabled) {
                channel.sampled_value = expr::cast_numeric_value(
                    channel.curve.evaluate(remap_time(channel.time_model, 0.0)),
                    channel.value_type);
            } else {
                channel.sampled_value = channel.base_value;
            }

            if (!channel.expression_text.empty()) {
                auto refresh = refresh_runtime_binding(channel);
                if (!refresh.ok()) {
                    restore_non_expression_output(channel);
                }
            } else {
                restore_non_expression_output(channel);
            }
        }
    }

    ingest_runtime_diagnostics();
}

void ObjectModel::rebuild_alias_index() {
    alias_index_.clear();

    for (const auto& object_id : object_ids()) {
        auto* object = find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        for (auto& [_, channel] : object->channels) {
            channel.alias = assign_alias(channel.alias, channel.address);
            index_alias(channel.address, channel.alias);
        }
    }
}

SourceKind ObjectModel::compute_source_kind(const AnimationChannel& channel) {
    if (is_expression_active(channel)) {
        return SourceKind::Expression;
    }
    if (channel.curve_enabled) {
        return SourceKind::Curve;
    }
    return SourceKind::Static;
}

expr::ExpressionContext ObjectModel::make_context(const EvaluationOptions& options) {
    expr::ExpressionContext context;
    context.time = options.time;
    context.frame = options.frame;
    context.fps = options.fps;
    context.duration = options.duration;
    context.speed = options.speed;
    return context;
}

expr::ExpressionContext ObjectModel::make_context(const EvaluationOptions& options,
                                                  const AnimationChannel& channel) {
    auto context = make_context(options);
    context.time = remap_time(channel.time_model, options.time);
    auto numeric = expr::value_to_f64(current_source_value(channel));
    context.value = numeric.ok() ? numeric.value() : 0.0;
    return context;
}

f64 ObjectModel::remap_time(const ChannelTimeModel& model, f64 time) {
    if (!model.enabled) {
        return time;
    }

    f64 mapped = model.offset + (time * model.scale);
    if (!model.has_range()) {
        return mapped;
    }

    const f64 start = model.range_start;
    const f64 end = model.range_end;
    const f64 length = end - start;
    if (length <= 1e-9) {
        return start;
    }

    if (model.wrap == TimeWrapMode::Clamp) {
        return std::clamp(mapped, start, end);
    }

    if (model.wrap == TimeWrapMode::Loop) {
        f64 local = std::fmod(mapped - start, length);
        if (local < 0.0) {
            local += length;
        }
        return start + local;
    }

    const f64 cycle = length * 2.0;
    f64 ping_pong = std::fmod(mapped - start, cycle);
    if (ping_pong < 0.0) {
        ping_pong += cycle;
    }
    if (ping_pong > length) {
        ping_pong = cycle - ping_pong;
    }
    return start + ping_pong;
}

Result<void> ObjectModel::maybe_create_destructive_checkpoint(std::string reason,
                                                              std::string actor,
                                                              std::string summary) {
    if (!governance_rules_.auto_checkpoint_destructive_edits || objects_.empty()) {
        return {};
    }
    HOLA_TRY(create_recovery_point(std::move(reason),
                                   std::move(actor),
                                   std::move(summary),
                                   true));
    return {};
}

void ObjectModel::ensure_object_version(AnimationObject& object, std::string_view label) {
    if (!object.version.is_valid()) {
        object.version = node::make_initial_version(label);
    }
    object.version.lineage_id = object.lineage_id;
    object.version.schema_version = schema_version();
    if (!label.empty()) {
        object.version.label = std::string(label);
    }
}

void ObjectModel::advance_working_version(AnimationObject& object, std::string_view label) {
    ensure_object_version(object, label);
    object.archived_versions.push_back(object.version);
    object.version = node::make_next_version(object.version, label);
    object.version.lineage_id = object.lineage_id;
    object.version.schema_version = schema_version();
    ++revision_;
    object.revision = revision_;
}

void ObjectModel::advance_working_versions(std::string_view label) {
    for (const auto& object_id : object_ids()) {
        auto* object = find_object(object_id);
        if (object != nullptr) {
            advance_working_version(*object, label);
        }
    }
}

i64 ObjectModel::current_time_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

u32 ObjectModel::count_channels(const std::vector<AnimationObject>& objects) {
    u32 total = 0;
    for (const auto& object : objects) {
        total += static_cast<u32>(object.channels.size());
    }
    return total;
}

ObjectModel::CapturedState ObjectModel::capture_state() const {
    CapturedState state;
    const auto ordered_ids = object_ids();
    state.objects.reserve(ordered_ids.size());
    for (const auto& object_id : ordered_ids) {
        const auto* object = find_object(object_id);
        if (object != nullptr) {
            state.objects.push_back(*object);
        }
    }
    return state;
}

void ObjectModel::restore_state(const CapturedState& state) {
    objects_.clear();
    for (const auto& object : state.objects) {
        objects_[object.object_id] = std::make_shared<AnimationObject>(object);
    }
    alias_index_.clear();
    runtime_.clear();
    diagnostics_.clear();
    rebuild_runtime_from_objects();
}

Result<void> ObjectModel::set_expression(const expr::ParameterAddress& address,
                                         std::string_view expression_text) {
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

    if (expression_text.empty()) {
        return clear_expression_layer(address);
    }

    advance_working_version(*object, "expression");
    channel->revision = revision_;
    const std::string before = channel->expression_text;
    channel->expression_text = std::string(expression_text);
    channel->expression_enabled = true;
    channel->source_kind = SourceKind::Expression;
    channel->fallback_value = current_source_value(*channel);

    record_audit(address,
                 "set_expression",
                 before,
                 channel->expression_text,
                 {},
                 "updated animation expression layer");

    auto status = refresh_runtime_binding(*channel);
    if (!status.ok()) {
        return status.error();
    }
    return {};
}

Result<void> ObjectModel::clear_expression_layer(const expr::ParameterAddress& address) {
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

    if (channel->expression_text.empty()) {
        return {};
    }

    HOLA_TRY(maybe_create_destructive_checkpoint("clear expression layer"));
    advance_working_version(*object, "clear_expression");
    channel->revision = revision_;
    const std::string before = channel->expression_text;
    channel->expression_text.clear();
    channel->expression_enabled = false;
    drop_runtime_binding(address);
    restore_non_expression_output(*channel);

    record_audit(address,
                 "clear_expression",
                 before,
                 {},
                 {},
                 "removed animation expression layer");
    return {};
}

Result<void> ObjectModel::set_expression_enabled(const expr::ParameterAddress& address, bool enabled) {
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
    if (enabled && channel->expression_text.empty()) {
        return Status::invalid_argument("cannot enable empty expression layer",
                                        std::string(kAnimationObjectModelDomain));
    }

    advance_working_version(*object, "expression_enabled");
    channel->revision = revision_;
    const std::string before = channel->expression_enabled ? "true" : "false";
    channel->expression_enabled = enabled && !channel->expression_text.empty();

    if (!channel->expression_text.empty()) {
        auto status = refresh_runtime_binding(*channel);
        if (!status.ok() && channel->expression_enabled) {
            record_audit(address,
                         "set_expression_enabled",
                         before,
                         channel->expression_enabled ? "true" : "false",
                         {},
                         "toggled animation expression layer");
            return status.error();
        }
    }

    if (!channel->expression_enabled) {
        restore_non_expression_output(*channel);
    } else if (auto* binding = runtime_.find(address); binding != nullptr) {
        update_channel_value(*channel, binding->last_value);
        sync_runtime_binding_state(*channel);
    }

    record_audit(address,
                 "set_expression_enabled",
                 before,
                 channel->expression_enabled ? "true" : "false",
                 {},
                 "toggled animation expression layer");
    return {};
}

Result<void> ObjectModel::set_channel_recoverable(const expr::ParameterAddress& address,
                                                  bool recoverable) {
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

    advance_working_version(*object, "recoverable");
    channel->revision = revision_;
    const std::string before = channel->recoverable ? "true" : "false";
    channel->recoverable = recoverable;
    if (auto* binding = runtime_.find(address); binding != nullptr) {
        binding->recoverable = recoverable;
    }

    record_audit(address,
                 "set_channel_recoverable",
                 before,
                 recoverable ? "true" : "false",
                 {},
                 "updated channel recovery policy");
    return {};
}

Result<void> ObjectModel::set_time_model(const expr::ParameterAddress& address, ChannelTimeModel model) {
    HOLA_TRY(model.validate());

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

    advance_working_version(*object, "time_model");
    channel->revision = revision_;
    channel->time_model = std::move(model);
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
                 "set_time_model",
                 {},
                 channel->time_model.enabled ? "enabled" : "disabled",
                 {},
                 "updated channel time remapping");
    return {};
}

Result<void> ObjectModel::set_nested_time_map(const expr::ParameterAddress& address,
                                              const node::NestedTimeMap& map) {
    const auto model = channel_time_model_from_nested_time_map_checked(map);
    if (!model.ok()) {
        return model.error();
    }
    return set_time_model(address, model.value());
}

Result<ChannelTimeModel> ObjectModel::time_model_of(const expr::ParameterAddress& address) const {
    const auto* channel = find_channel(address);
    if (channel == nullptr) {
        return Status::not_found("animation channel not found: " + expr::address_to_string(address),
                                 std::string(kAnimationObjectModelDomain));
    }
    return channel->time_model;
}

Result<TimePropertyBridgeEntry> ObjectModel::describe_time_property(
    const expr::ParameterAddress& address,
    const Rational& container_duration,
    const Rational& source_duration) const {
    const auto* channel = find_channel(address);
    if (channel == nullptr) {
        return Status::not_found("animation channel not found: " + expr::address_to_string(address),
                                 std::string(kAnimationObjectModelDomain));
    }

    const auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    const auto context = resolve_time_property_context(*object);
    const Rational resolved_container_duration =
        resolve_time_property_duration(container_duration, context.time_context, true);
    const Rational resolved_source_duration =
        resolve_time_property_duration(source_duration, context.time_context, false);
    auto entry = build_time_property_entry(*object,
                                           *channel,
                                           resolved_container_duration,
                                           resolved_source_duration);
    apply_time_property_context(entry, context);
    return entry;
}

TimePropertyManifest ObjectModel::time_property_manifest(const Rational& container_duration,
                                                         const Rational& source_duration) const {
    TimePropertyManifest manifest;

    for (const auto& object_id : object_ids()) {
        const auto* object = find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        const auto context = resolve_time_property_context(*object);
        const Rational resolved_container_duration =
            resolve_time_property_duration(container_duration, context.time_context, true);
        const Rational resolved_source_duration =
            resolve_time_property_duration(source_duration, context.time_context, false);
        for (const auto* channel : ordered_channels(*object)) {
            auto entry = build_time_property_entry(*object,
                                                   *channel,
                                                   resolved_container_duration,
                                                   resolved_source_duration);
            apply_time_property_context(entry, context);
            ++manifest.total_channels;
            if (entry.timed) {
                ++manifest.timed_channels;
                if (entry.bridgeable) {
                    ++manifest.bridgeable_channels;
                } else {
                    ++manifest.blocked_channels;
                }
            }
            manifest.channels.push_back(std::move(entry));
        }
    }

    manifest.fully_bridgeable = manifest.blocked_channels == 0;
    return manifest;
}

Result<bool> ObjectModel::recoverable_of(const expr::ParameterAddress& address) const {
    const auto* channel = find_channel(address);
    if (channel == nullptr) {
        return Status::not_found("animation channel not found: " + expr::address_to_string(address),
                                 std::string(kAnimationObjectModelDomain));
    }
    return channel->recoverable;
}

Result<void> ObjectModel::remove_channel(const expr::ParameterAddress& address) {
    auto* object = find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    const auto key = make_channel_key(address);
    auto it = object->channels.find(key);
    if (it == object->channels.end()) {
        return Status::not_found("animation channel not found: " + expr::address_to_string(address),
                                 std::string(kAnimationObjectModelDomain));
    }

    HOLA_TRY(maybe_create_destructive_checkpoint("remove channel"));
    advance_working_version(*object, "remove_channel");
    unindex_alias(it->second.alias);
    drop_runtime_binding(address);
    object->channels.erase(it);

    record_audit(address,
                 "remove_channel",
                 {},
                 {},
                 {},
                 "removed animation channel");
    return {};
}

bool ObjectModel::has_channel(const expr::ParameterAddress& address) const {
    return find_channel(address) != nullptr;
}

Result<expr::ParamValue> ObjectModel::value_of(const expr::ParameterAddress& address) const {
    const auto* channel = find_channel(address);
    if (channel == nullptr) {
        return Status::not_found("animation channel not found: " + expr::address_to_string(address),
                                 std::string(kAnimationObjectModelDomain));
    }
    return channel->evaluated_value;
}

std::vector<expr::ParameterAddress> ObjectModel::all_addresses() const {
    std::vector<expr::ParameterAddress> result;
    for (const auto& [_, object] : objects_) {
        for (const auto& [__, channel] : object->channels) {
            result.push_back(channel.address);
        }
    }
    std::sort(result.begin(), result.end(), [](const auto& lhs, const auto& rhs) {
        return expr::address_to_string(lhs) < expr::address_to_string(rhs);
    });
    return result;
}

Result<void> ObjectModel::evaluate(const EvaluationOptions& options) {
    runtime_.clear_external_values();
    runtime_.clear_binding_contexts();
    runtime_.clear_diagnostics();
    last_recovery_count_ = 0;

    for (const auto& object_id : object_ids()) {
        auto* object = find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        for (auto& [_, channel] : object->channels) {
            channel.source_kind = compute_source_kind(channel);
            channel.sampled_value = channel.curve_enabled
                ? expr::cast_numeric_value(
                    channel.curve.evaluate(remap_time(channel.time_model, options.time)),
                    channel.value_type)
                : channel.base_value;

            if (is_expression_active(channel)) {
                auto binding_context = make_context(options, channel);
                apply_runtime_time_context(binding_context, *object, options);
                runtime_.set_binding_context(channel.address, std::move(binding_context));
            } else {
                restore_non_expression_output(channel);
                const auto numeric = expr::value_to_f64(channel.evaluated_value);
                if (numeric.ok()) {
                    runtime_.set_external_value(channel.alias, numeric.value());
                }
            }
        }
    }

    auto summary = runtime_.evaluate_all_with_summary(make_context(options), options.recover_on_error);
    if (summary.ok()) {
        last_recovery_count_ = static_cast<u32>(summary.value().recovered_bindings);
    } else {
        last_recovery_count_ = static_cast<u32>(runtime_.last_summary().recovered_bindings);
    }

    for (const auto& object_id : object_ids()) {
        auto* object = find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        for (auto& [_, channel] : object->channels) {
            if (auto* binding = runtime_.find(channel.address); binding != nullptr &&
                !channel.expression_text.empty()) {
                if (channel.expression_enabled) {
                    update_channel_value(channel, binding->last_value);
                } else {
                    restore_non_expression_output(channel);
                }
                sync_runtime_binding_state(channel);
            } else {
                restore_non_expression_output(channel);
            }
        }
    }

    ingest_runtime_diagnostics();
    if (!summary.ok()) {
        return summary.error();
    }
    return summary.value().status;
}

Result<void> ObjectModel::evaluate_targets(const std::vector<expr::ParameterAddress>& targets,
                                           const EvaluationOptions& options) {
    if (targets.empty()) {
        last_recovery_count_ = 0;
        return {};
    }

    runtime_.clear_external_values();
    runtime_.clear_binding_contexts();
    runtime_.clear_diagnostics();
    last_recovery_count_ = 0;

    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> required_addresses;

    auto expand_dependencies =
        [&](auto&& self, const expr::ParameterAddress& address) -> Result<void> {
        if (!required_addresses.insert(address).second) {
            return {};
        }

        auto* channel = find_channel_mut(address);
        if (channel == nullptr || !is_expression_active(*channel)) {
            return {};
        }

        if (runtime_.find(address) == nullptr) {
            auto refresh = refresh_runtime_binding(*channel);
            if (!refresh.ok() && runtime_.find(address) == nullptr) {
                return refresh.error();
            }
        }

        const auto* binding = runtime_.find(address);
        if (binding == nullptr) {
            return {};
        }

        for (const auto& variable : binding->variables) {
            if (is_context_variable_name(variable)) {
                continue;
            }

            const auto alias_it = alias_index_.find(expr::sanitize_alias(variable));
            if (alias_it == alias_index_.end()) {
                continue;
            }
            HOLA_TRY(self(self, alias_it->second));
        }
        return {};
    };

    for (const auto& address : targets) {
        HOLA_TRY(expand_dependencies(expand_dependencies, address));
    }

    std::vector<expr::ParameterAddress> required_list(required_addresses.begin(),
                                                      required_addresses.end());
    std::sort(required_list.begin(),
              required_list.end(),
              [](const auto& lhs, const auto& rhs) {
                  return expr::address_to_string(lhs) < expr::address_to_string(rhs);
              });

    std::unordered_map<expr::ParameterAddress, u32, expr::ParameterAddressHash>
        recovery_counts_before;
    recovery_counts_before.reserve(required_list.size());

    for (const auto& address : required_list) {
        auto* channel = find_channel_mut(address);
        if (channel == nullptr) {
            continue;
        }
        auto* object = find_object(address.owner_id);
        if (object == nullptr) {
            return Status::not_found("animation object not found",
                                     std::string(kAnimationObjectModelDomain));
        }

        channel->source_kind = compute_source_kind(*channel);
        channel->sampled_value = channel->curve_enabled
            ? expr::cast_numeric_value(
                channel->curve.evaluate(remap_time(channel->time_model, options.time)),
                channel->value_type)
            : channel->base_value;

        if (is_expression_active(*channel)) {
            if (runtime_.find(address) == nullptr) {
                auto refresh = refresh_runtime_binding(*channel);
                if (!refresh.ok() && runtime_.find(address) == nullptr) {
                    return refresh.error();
                }
            }

            auto binding_context = make_context(options, *channel);
            apply_runtime_time_context(binding_context, *object, options);
            runtime_.set_binding_context(address, std::move(binding_context));
            recovery_counts_before.emplace(address, recovery_count_of(runtime_, address));
            continue;
        }

        restore_non_expression_output(*channel);
        const auto numeric = expr::value_to_f64(channel->evaluated_value);
        if (numeric.ok()) {
            runtime_.set_external_value(channel->alias, numeric.value());
        }
    }

    enum class VisitState : u8 {
        None = 0,
        Visiting,
        Visited,
    };

    std::unordered_map<expr::ParameterAddress, VisitState, expr::ParameterAddressHash> visit_state;
    visit_state.reserve(required_list.size());
    std::vector<expr::ParameterAddress> evaluation_order;
    evaluation_order.reserve(required_list.size());

    auto order_dependencies =
        [&](auto&& self, const expr::ParameterAddress& address) -> Result<void> {
        if (!required_addresses.contains(address)) {
            return {};
        }

        const auto state_it = visit_state.find(address);
        if (state_it != visit_state.end()) {
            if (state_it->second == VisitState::Visited) {
                return {};
            }
            if (state_it->second == VisitState::Visiting) {
                return Status::failed_precondition(
                    "cyclic expression dependency in targeted animation evaluation: " +
                        expr::address_to_string(address),
                    std::string(kAnimationObjectModelDomain));
            }
        }

        auto* channel = find_channel_mut(address);
        if (channel == nullptr || !is_expression_active(*channel)) {
            visit_state[address] = VisitState::Visited;
            return {};
        }

        visit_state[address] = VisitState::Visiting;

        const auto* binding = runtime_.find(address);
        if (binding != nullptr) {
            for (const auto& variable : binding->variables) {
                if (is_context_variable_name(variable)) {
                    continue;
                }

                const auto alias_it = alias_index_.find(expr::sanitize_alias(variable));
                if (alias_it == alias_index_.end() ||
                    !required_addresses.contains(alias_it->second)) {
                    continue;
                }
                HOLA_TRY(self(self, alias_it->second));
            }
        }

        visit_state[address] = VisitState::Visited;
        evaluation_order.push_back(address);
        return {};
    };

    for (const auto& address : targets) {
        HOLA_TRY(order_dependencies(order_dependencies, address));
    }

    Status first_failure;
    u32 recovered = 0;

    for (const auto& address : evaluation_order) {
        auto* channel = find_channel_mut(address);
        if (channel == nullptr || !is_expression_active(*channel)) {
            continue;
        }

        const auto result = runtime_.evaluate_one(address,
                                                  make_context(options, *channel),
                                                  options.recover_on_error);

        if (auto* binding = runtime_.find(address); binding != nullptr) {
            if (channel->expression_enabled) {
                update_channel_value(*channel, binding->last_value);
            } else {
                restore_non_expression_output(*channel);
            }
            sync_runtime_binding_state(*channel);

            const auto before_it = recovery_counts_before.find(address);
            const u32 recovery_count_before = before_it == recovery_counts_before.end()
                ? 0
                : before_it->second;
            recovered += binding->recovery_count - recovery_count_before;
        } else {
            restore_non_expression_output(*channel);
        }

        if (!result.ok() && first_failure.ok()) {
            first_failure = result.error();
        }
    }

    last_recovery_count_ = recovered;
    ingest_runtime_diagnostics();

    if (!first_failure.ok()) {
        return first_failure;
    }
    return {};
}

Result<void> ObjectModel::recover_all() {
    std::unordered_map<expr::ParameterAddress, u32, expr::ParameterAddressHash> recovery_counts_before;
    for (const auto& address : runtime_.addresses()) {
        recovery_counts_before.emplace(address, recovery_count_of(runtime_, address));
    }

    HOLA_TRY(runtime_.recover_all());
    u32 recovered = 0;

    for (const auto& address : runtime_.addresses()) {
        if (auto* binding = runtime_.find(address); binding != nullptr) {
            auto* channel = find_channel_mut(address);
            if (channel == nullptr) {
                continue;
            }
            update_channel_value(*channel, binding->last_value);
            sync_runtime_binding_state(*channel);
            const auto before_it = recovery_counts_before.find(address);
            const u32 recovery_count_before = before_it == recovery_counts_before.end()
                ? 0
                : before_it->second;
            recovered += binding->recovery_count - recovery_count_before;
        }
    }

    last_recovery_count_ = recovered;
    ingest_runtime_diagnostics();
    return {};
}

Result<void> ObjectModel::recover_with_checkpoint(std::string reason,
                                                  std::string actor,
                                                  std::string summary) {
    HOLA_TRY(create_recovery_point(std::move(reason),
                                   std::move(actor),
                                   std::move(summary),
                                   true));
    return recover_all();
}

Result<StableId> ObjectModel::create_version_snapshot(std::string label,
                                                      std::string actor,
                                                      std::string summary) {
    VersionSnapshot snapshot;
    snapshot.parent_version_id = versions_.empty() ? StableId{} : versions_.back().version_id;
    snapshot.source_revision = revision_;
    snapshot.schema_version = schema_version();
    snapshot.label = label.empty() ? "snapshot" : std::move(label);
    snapshot.actor = std::move(actor);
    snapshot.summary = std::move(summary);
    snapshot.created_at_ms = current_time_ms();
    const auto state = capture_state();
    snapshot.object_count = static_cast<u32>(state.objects.size());
    snapshot.channel_count = count_channels(state.objects);

    version_payloads_[snapshot.version_id] = state;
    versions_.push_back(snapshot);
    append_audit({},
                 "version",
                 "snapshot",
                 {},
                 versions_.back().label,
                 versions_.back().actor,
                 "created animation version snapshot");
    on_version_created.emit(versions_.back());
    return versions_.back().version_id;
}

Result<void> ObjectModel::restore_version_snapshot(const StableId& version_id) {
    const auto payload_it = version_payloads_.find(version_id);
    if (payload_it == version_payloads_.end()) {
        return Status::not_found("version snapshot payload not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    if (governance_rules_.auto_checkpoint_restore) {
        HOLA_TRY(create_recovery_point("pre_restore_version_snapshot",
                                       {},
                                       "auto-checkpoint before restore",
                                       true));
    }

    restore_state(payload_it->second);
    const auto version_it = std::find_if(
        versions_.begin(),
        versions_.end(),
        [&](const VersionSnapshot& snapshot) { return snapshot.version_id == version_id; });
    if (version_it != versions_.end()) {
        revision_ = std::max(revision_, static_cast<u64>(version_it->source_revision));
    }

    append_audit({},
                 "version",
                 "restore",
                 {},
                 version_id.to_string(),
                 {},
                 "restored animation version snapshot");
    return {};
}

Result<StableId> ObjectModel::create_recovery_point(std::string reason,
                                                    std::string actor,
                                                    std::string summary,
                                                    bool auto_generated) {
    RecoveryPoint point;
    point.source_version_id = versions_.empty() ? StableId{} : versions_.back().version_id;
    point.source_revision = revision_;
    point.reason = reason.empty() ? "recovery_point" : std::move(reason);
    point.actor = std::move(actor);
    point.summary = std::move(summary);
    point.created_at_ms = current_time_ms();
    const auto state = capture_state();
    point.object_count = static_cast<u32>(state.objects.size());
    point.channel_count = count_channels(state.objects);
    point.diagnostic_count = static_cast<u32>(diagnostics_.size());
    point.auto_generated = auto_generated;

    recovery_payloads_[point.recovery_id] = state;
    recovery_points_.push_back(point);
    append_audit({},
                 "recovery",
                 "create",
                 {},
                 recovery_points_.back().reason,
                 recovery_points_.back().actor,
                 "created animation recovery point");
    on_recovery_point_created.emit(recovery_points_.back());
    return recovery_points_.back().recovery_id;
}

Result<void> ObjectModel::restore_recovery_point(const StableId& recovery_id) {
    const auto payload_it = recovery_payloads_.find(recovery_id);
    if (payload_it == recovery_payloads_.end()) {
        return Status::not_found("recovery point payload not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    restore_state(payload_it->second);
    append_audit({},
                 "recovery",
                 "restore",
                 {},
                 recovery_id.to_string(),
                 {},
                 "restored animation recovery point");
    return {};
}

Result<node::VersionBoundary> ObjectModel::object_version(const StableId& object_id) const {
    const auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }
    return object->version;
}

Result<std::vector<node::VersionBoundary>> ObjectModel::archived_versions_of(
    const StableId& object_id) const {
    const auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }
    return object->archived_versions;
}

Result<node::ObjectRef> ObjectModel::object_ref(const StableId& object_id) const {
    const auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }
    return node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                   object->object_id,
                                   {},
                                   object->type_id,
                                   "hola.animation.AnimationObject");
}

Result<node::ObjectRef> ObjectModel::object_version_ref(const StableId& object_id,
                                                        const StableId& version_id) const {
    const auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }
    return node::make_internal_ref(node::ObjectKind::NodeGraphDocument,
                                   object->object_id,
                                   version_id,
                                   object->type_id,
                                   "hola.animation.AnimationObject");
}

Result<std::vector<node::ObjectRef>> ObjectModel::bridge_targets(const StableId& object_id) const {
    const auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    std::vector<node::ObjectRef> refs;
    refs.reserve(object->bridges.size());
    for (const auto& bridge : object->bridges) {
        refs.push_back(bridge.target_ref());
    }
    return refs;
}

std::vector<StableId> ObjectModel::find_bridged_objects(const node::ObjectRef& target) const {
    std::vector<StableId> matches;
    for (const auto& [object_id, object] : objects_) {
        const auto found = std::find_if(
            object->bridges.begin(),
            object->bridges.end(),
            [&](const BridgeDescriptor& bridge) {
                return bridge.target_ref().matches(target);
            });
        if (found != object->bridges.end()) {
            matches.push_back(object_id);
        }
    }
    std::sort(matches.begin(), matches.end());
    return matches;
}

ValidationReport ObjectModel::validate() const {
    ValidationReport report;

    for (const auto& object_id : object_ids()) {
        const auto* object = find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        if (object->type_id == kPlaceholderAnimationObjectType) {
            append_issue(report,
                         expr::DiagnosticSeverity::Error,
                         Status::failed_precondition(
                             "animation object must be formalized before validation-sensitive workflows",
                             std::string(kAnimationObjectModelDomain)),
                         object_id,
                         {},
                         "object",
                         "animation object remains a placeholder and must be formalized");
        }

        if (object->lineage_id.is_nil()) {
            append_issue(report,
                         expr::DiagnosticSeverity::Error,
                         Status::failed_precondition("animation object lineage is missing",
                                                     std::string(kAnimationObjectModelDomain)),
                         object_id,
                         {},
                         "version",
                         "animation object lineage is missing");
        }

        if (!object->version.is_valid()) {
            append_issue(report,
                         expr::DiagnosticSeverity::Error,
                         Status::failed_precondition("animation object working version is invalid",
                                                     std::string(kAnimationObjectModelDomain)),
                         object_id,
                         {},
                         "version",
                         "animation object working version is invalid");
        } else {
            if (object->version.lineage_id != object->lineage_id) {
                append_issue(report,
                             expr::DiagnosticSeverity::Error,
                             Status::failed_precondition(
                                 "animation object working version must remain in object lineage",
                                 std::string(kAnimationObjectModelDomain)),
                             object_id,
                             {},
                             "version",
                             "animation object working version must remain in object lineage");
            }

            if (object->version.schema_version != object->schema_version) {
                append_issue(report,
                             expr::DiagnosticSeverity::Error,
                             Status::failed_precondition(
                                 "animation object working version schema does not match object schema",
                                 std::string(kAnimationObjectModelDomain)),
                             object_id,
                             {},
                             "version",
                             "animation object working version schema does not match object schema");
            }

            if (object->archived_versions.empty()) {
                if (!object->version.is_initial_revision()) {
                    append_issue(report,
                                 expr::DiagnosticSeverity::Error,
                                 Status::failed_precondition(
                                     "animation object working version history is incomplete",
                                     std::string(kAnimationObjectModelDomain)),
                                 object_id,
                                 {},
                                 "version",
                                 "animation object working version history is incomplete");
                }
            } else {
                for (size_t archived_index = 0; archived_index < object->archived_versions.size();
                     ++archived_index) {
                    const auto& archived = object->archived_versions[archived_index];
                    if (!archived.is_valid()) {
                        append_issue(report,
                                     expr::DiagnosticSeverity::Error,
                                     Status::failed_precondition(
                                         "archived animation object version is invalid",
                                         std::string(kAnimationObjectModelDomain)),
                                     object_id,
                                     {},
                                     "version",
                                     "archived animation object version is invalid");
                        continue;
                    }

                    if (archived.lineage_id != object->lineage_id) {
                        append_issue(report,
                                     expr::DiagnosticSeverity::Error,
                                     Status::failed_precondition(
                                         "archived animation object version must remain in object lineage",
                                         std::string(kAnimationObjectModelDomain)),
                                     object_id,
                                     {},
                                     "version",
                                     "archived animation object version must remain in object lineage");
                    }

                    if (archived_index > 0) {
                        const auto successor_status = archived.validate_successor(
                            object->archived_versions[archived_index - 1]);
                        if (!successor_status.ok()) {
                            append_issue(report,
                                         expr::DiagnosticSeverity::Error,
                                         successor_status.error(),
                                         object_id,
                                         {},
                                         "version",
                                         successor_status.error().to_string());
                        }
                    }
                }

                const auto working_successor_status =
                    object->version.validate_successor(object->archived_versions.back());
                if (!working_successor_status.ok()) {
                    append_issue(report,
                                 expr::DiagnosticSeverity::Error,
                                 working_successor_status.error(),
                                 object_id,
                                 {},
                                 "version",
                                 working_successor_status.error().to_string());
                }
            }
        }

        if (governance_rules_.require_project_binding && !object->lifecycle.has_project_binding()) {
            append_issue(report,
                         expr::DiagnosticSeverity::Error,
                         Status::failed_precondition("animation object is not project-bound",
                                                     std::string(kAnimationObjectModelDomain)),
                         object_id,
                         {},
                         "lifecycle",
                         "animation object is not project-bound");
        }

        if (governance_rules_.require_valid_lifecycle_routes) {
            auto lifecycle_status = object->lifecycle.validate();
            if (!lifecycle_status.ok()) {
                append_issue(report,
                             expr::DiagnosticSeverity::Error,
                             lifecycle_status.error(),
                             object_id,
                             {},
                             "lifecycle",
                             lifecycle_status.error().to_string());
            }
        }

        if (object->time_context.has_value()) {
            auto time_context_status = object->time_context->validate();
            if (!time_context_status.ok()) {
                append_issue(report,
                             expr::DiagnosticSeverity::Error,
                             time_context_status.error(),
                             object_id,
                             {},
                             "time_context",
                             time_context_status.error().to_string());
            }
        }

        if (governance_rules_.require_valid_bridges) {
            for (const auto& bridge : object->bridges) {
                if (bridge.object_id != object_id) {
                    append_issue(report,
                                 expr::DiagnosticSeverity::Error,
                                 Status::failed_precondition(
                                     "animation bridge owner does not match containing animation object",
                                     std::string(kAnimationObjectModelDomain)),
                                 object_id,
                                 {},
                                 "bridge",
                                 "animation bridge owner does not match containing animation object");
                }

                auto bridge_status = bridge.validate();
                if (!bridge_status.ok()) {
                    append_issue(report,
                                 expr::DiagnosticSeverity::Error,
                                 bridge_status.error(),
                                 object_id,
                                 {},
                                 "bridge",
                                 bridge_status.error().to_string());
                }
            }
        }

        for (const auto& [_, channel] : object->channels) {
            if (channel.address.owner_id != object_id) {
                append_issue(report,
                             expr::DiagnosticSeverity::Error,
                             Status::failed_precondition("channel owner id does not match object id",
                                                         std::string(kAnimationObjectModelDomain)),
                             object_id,
                             channel.address,
                             "channel",
                             "channel owner id does not match object id");
            }

            auto time_status = channel.time_model.validate();
            if (!time_status.ok()) {
                append_issue(report,
                             expr::DiagnosticSeverity::Error,
                             time_status.error(),
                             object_id,
                             channel.address,
                             "time_model",
                             time_status.error().to_string());
            }

            if (channel.expression_enabled && channel.expression_text.empty()) {
                append_issue(report,
                             expr::DiagnosticSeverity::Warning,
                             Status::failed_precondition("expression layer enabled without expression text",
                                                         std::string(kAnimationObjectModelDomain)),
                             object_id,
                             channel.address,
                             "expression",
                             "expression layer enabled without expression text");
            }
        }
    }

    for (const auto& address : runtime_.addresses()) {
        auto snapshot = runtime_.snapshot(address);
        if (!snapshot.ok()) {
            continue;
        }

        if (!snapshot.value().last_status.ok() || snapshot.value().needs_recovery ||
            !snapshot.value().compiled) {
            append_issue(report,
                         expr::DiagnosticSeverity::Error,
                         snapshot.value().last_status.ok()
                             ? Status::failed_precondition("runtime binding requires recovery",
                                                          std::string(kAnimationObjectModelDomain))
                             : snapshot.value().last_status,
                         address.owner_id,
                         address,
                         "runtime",
                         snapshot.value().last_status.ok()
                             ? "runtime binding requires recovery"
                             : snapshot.value().last_status.to_string());
        }
    }

    return report;
}

Result<void> ObjectModel::recover_channel(const expr::ParameterAddress& address,
                                          bool create_checkpoint,
                                          std::string actor,
                                          std::string summary) {
    auto* channel = find_channel_mut(address);
    if (channel == nullptr) {
        return Status::not_found("animation channel not found: " + expr::address_to_string(address),
                                 std::string(kAnimationObjectModelDomain));
    }

    if (create_checkpoint) {
        HOLA_TRY(create_recovery_point("recover_channel", std::move(actor), std::move(summary), true));
    }

    if (runtime_.find(address) == nullptr && !channel->expression_text.empty()) {
        auto refresh = refresh_runtime_binding(*channel);
        if (!refresh.ok() && runtime_.find(address) == nullptr) {
            restore_non_expression_output(*channel);
            return refresh.error();
        }
    }

    if (auto* binding = runtime_.find(address); binding != nullptr) {
        const u32 recovery_count_before = binding->recovery_count;
        HOLA_TRY(runtime_.recover(address));
        update_channel_value(*channel, binding->last_value);
        sync_runtime_binding_state(*channel);
        last_recovery_count_ = binding->recovery_count - recovery_count_before;
        ingest_runtime_diagnostics();
    } else {
        restore_non_expression_output(*channel);
        last_recovery_count_ = 0;
    }

    record_audit(address,
                 "recover_channel",
                 {},
                 expr::value_to_string(channel->evaluated_value),
                 {},
                 "recovered animation channel");
    return {};
}

Result<void> ObjectModel::recover_object(const StableId& object_id,
                                         bool create_checkpoint,
                                         std::string actor,
                                         std::string summary) {
    auto* object = find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found",
                                 std::string(kAnimationObjectModelDomain));
    }

    if (create_checkpoint) {
        HOLA_TRY(create_recovery_point("recover_object", std::move(actor), std::move(summary), true));
    }

    u32 recovered = 0;
    for (const auto& [_, channel] : object->channels) {
        if (!channel.expression_text.empty()) {
            HOLA_TRY(recover_channel(channel.address, false));
            recovered += last_recovery_count_;
        }
    }
    last_recovery_count_ = recovered;
    return {};
}

void ObjectModel::record_system_event(std::string action,
                                      StableId object_id,
                                      std::string property,
                                      std::string before_value,
                                      std::string after_value,
                                      std::string actor,
                                      std::string detail) {
    append_audit(object_id,
                 property.empty() ? "system" : std::move(property),
                 std::move(action),
                 std::move(before_value),
                 std::move(after_value),
                 std::move(actor),
                 std::move(detail));
}

Result<BatchReport> BatchProcessor::execute(ObjectModel& model,
                                            const BatchRequest& request,
                                            ThreadPool* pool) const {
    (void)pool;

    BatchReport report;
    report.label = request.label;
    report.started_at_ms = wall_time_ms();

    const auto explicit_targets = normalize_batch_targets(request.targets);
    report.targets = explicit_targets;
    if (report.targets.empty() && request.include_all_if_empty) {
        report.targets = model.all_addresses();
    }

    if ((request.validate_before_execute || model.governance_rules().validate_before_batch) &&
        validation_report_blocks_batch(model.validate(),
                                       explicit_targets,
                                       request.include_all_if_empty)) {
        report.status = Status::failed_precondition("animation object model validation failed",
                                                    std::string(kAnimationObjectModelDomain));
        report.finished_at_ms = wall_time_ms();
        model.record_system_event("batch_preflight_failed",
                                  {},
                                  "batch",
                                  request.label,
                                  report.status.to_string(),
                                  request.actor,
                                  describe_batch_targets(
                                      static_cast<u32>(report.targets.size()),
                                      report.evaluated_count,
                                      report.recovered_count));
        return report;
    }

    if (request.create_recovery_point) {
        HOLA_TRY(model.create_recovery_point(
            request.label.empty() ? "batch_execute" : request.label,
            request.actor,
            "automatic checkpoint before batch execution",
            true));
    }

    auto evaluate_status = report.targets.empty()
        ? Result<void>{}
        : (explicit_targets.empty() && request.include_all_if_empty
            ? model.evaluate(request.options)
            : model.evaluate_targets(report.targets, request.options));
    report.status = evaluate_status.ok() ? Status{} : evaluate_status.error();
    report.diagnostics = model.diagnostics();
    report.recovered_count = model.last_recovery_count();

    for (const auto& address : report.targets) {
        auto value = model.value_of(address);
        if (!value.ok()) {
            if (report.status.ok()) {
                report.status = value.error();
            }
            continue;
        }
        report.values.emplace(expr::address_to_string(address), value.value());
        ++report.evaluated_count;
    }

    report.finished_at_ms = wall_time_ms();
    model.record_system_event(report.status.ok() ? "batch_execute" : "batch_failed",
                              {},
                              "batch",
                              request.label,
                              report.status.ok() ? "ok" : report.status.to_string(),
                              request.actor,
                              describe_batch_targets(
                                  static_cast<u32>(report.targets.size()),
                                  report.evaluated_count,
                                  report.recovered_count));
    return report;
}

StableId BackgroundQueue::enqueue_batch(ObjectModel& model,
                                        std::string name,
                                        BatchRequest request) {
    BackgroundTask task;
    task.name = std::move(name);
    task.request = std::move(request);
    task.request.targets = normalize_batch_targets(task.request.targets);
    task.created_at_ms = wall_time_ms();
    task.total_targets = static_cast<u32>(
        task.request.targets.empty() && task.request.include_all_if_empty
            ? model.all_addresses().size()
            : task.request.targets.size());
    pending_.push_back(std::move(task));
    model.record_system_event("background_batch_enqueued",
                              pending_.back().task_id,
                              "background_batch",
                              {},
                              pending_.back().name,
                              pending_.back().request.actor,
                              "targets=" + std::to_string(pending_.back().total_targets));
    on_task_updated.emit(pending_.back());
    return pending_.back().task_id;
}

void BackgroundQueue::fail_next(ObjectModel& model, Status error, std::string detail) {
    if (pending_.empty()) {
        return;
    }

    BackgroundTask task = std::move(pending_.front());
    pending_.pop_front();
    task.state = BackgroundTaskState::Failed;
    task.finished_at_ms = wall_time_ms();
    task.last_error = error.to_string();
    if (detail.empty()) {
        detail = "forced failure before execution";
    }
    model.record_system_event("background_batch_failed",
                              task.task_id,
                              "background_batch",
                              task.name,
                              task.last_error,
                              task.request.actor,
                              std::move(detail));
    failed_.push_back(std::move(task));
    on_task_updated.emit(failed_.back());
}

Result<void> BackgroundQueue::process_next(ObjectModel& model,
                                           ThreadPool* pool,
                                           CancelTokenPtr cancel) {
    if (pending_.empty()) {
        return {};
    }

    BackgroundTask task = std::move(pending_.front());
    pending_.pop_front();

    if (cancel != nullptr && cancel->is_cancelled()) {
        task.state = BackgroundTaskState::Cancelled;
        task.finished_at_ms = wall_time_ms();
        task.last_error = cancel->cancel_reason();
        model.record_system_event("background_batch_cancelled",
                                  task.task_id,
                                  "background_batch",
                                  task.name,
                                  task.last_error,
                                  task.request.actor,
                                  "cancelled before execution");
        cancelled_.push_back(std::move(task));
        on_task_updated.emit(cancelled_.back());
        return Status::cancelled("background batch cancelled before execution",
                                 std::string(kAnimationObjectModelDomain));
    }

    task.state = BackgroundTaskState::Running;
    task.started_at_ms = wall_time_ms();
    on_task_updated.emit(task);

    auto report = batch_processor_.execute(model, task.request, pool);
    task.finished_at_ms = wall_time_ms();

    if (!report.ok()) {
        task.state = BackgroundTaskState::Failed;
        task.last_error = report.error().to_string();
        model.record_system_event("background_batch_failed",
                                  task.task_id,
                                  "background_batch",
                                  task.name,
                                  task.last_error,
                                  task.request.actor,
                                  "batch processor failed before report");
        failed_.push_back(std::move(task));
        on_task_updated.emit(failed_.back());
        return report.error();
    }

    task.report = report.value();
    task.processed_targets = task.report->evaluated_count;
    task.total_targets = static_cast<u32>(task.report->targets.size());
    task.progress = 1.0f;

    if (cancel != nullptr && cancel->is_cancelled()) {
        task.state = BackgroundTaskState::Cancelled;
        task.last_error = cancel->cancel_reason();
        model.record_system_event("background_batch_cancelled",
                                  task.task_id,
                                  "background_batch",
                                  task.name,
                                  task.last_error,
                                  task.request.actor,
                                  describe_batch_targets(
                                      task.total_targets,
                                      task.processed_targets,
                                      task.report->recovered_count));
        cancelled_.push_back(std::move(task));
        on_task_updated.emit(cancelled_.back());
        return Status::cancelled("background batch cancelled after execution",
                                 std::string(kAnimationObjectModelDomain));
    }

    if (task.report->status.ok()) {
        task.state = BackgroundTaskState::Completed;
        model.record_system_event("background_batch_completed",
                                  task.task_id,
                                  "background_batch",
                                  task.name,
                                  "ok",
                                  task.request.actor,
                                  describe_batch_targets(
                                      task.total_targets,
                                      task.processed_targets,
                                      task.report->recovered_count));
        completed_.push_back(std::move(task));
        on_task_updated.emit(completed_.back());
        return {};
    }

    task.state = BackgroundTaskState::Failed;
    task.last_error = task.report->status.to_string();
    model.record_system_event("background_batch_failed",
                              task.task_id,
                              "background_batch",
                              task.name,
                              task.last_error,
                              task.request.actor,
                              describe_batch_targets(
                                  task.total_targets,
                                  task.processed_targets,
                                  task.report->recovered_count));
    failed_.push_back(std::move(task));
    on_task_updated.emit(failed_.back());
    return task.report->status;
}

Result<void> BackgroundQueue::process_all(ObjectModel& model,
                                          ThreadPool* pool,
                                          CancelTokenPtr cancel) {
    while (!pending_.empty()) {
        auto status = process_next(model, pool, cancel);
        if (!status.ok()) {
            return status.error();
        }
    }
    return {};
}

BackgroundTask* BackgroundQueue::find_task(const StableId& task_id) {
    auto find_in = [&](auto& tasks) -> BackgroundTask* {
        auto it = std::find_if(tasks.begin(), tasks.end(), [&](auto& task) {
            return task.task_id == task_id;
        });
        return it == tasks.end() ? nullptr : &(*it);
    };

    if (auto* task = find_in(pending_); task != nullptr) {
        return task;
    }
    if (auto* task = find_in(completed_); task != nullptr) {
        return task;
    }
    if (auto* task = find_in(failed_); task != nullptr) {
        return task;
    }
    return find_in(cancelled_);
}

const BackgroundTask* BackgroundQueue::find_task(const StableId& task_id) const {
    auto find_in = [&](const auto& tasks) -> const BackgroundTask* {
        auto it = std::find_if(tasks.begin(), tasks.end(), [&](const auto& task) {
            return task.task_id == task_id;
        });
        return it == tasks.end() ? nullptr : &(*it);
    };

    if (const auto* task = find_in(pending_); task != nullptr) {
        return task;
    }
    if (const auto* task = find_in(completed_); task != nullptr) {
        return task;
    }
    if (const auto* task = find_in(failed_); task != nullptr) {
        return task;
    }
    return find_in(cancelled_);
}

void BackgroundQueue::clear() {
    pending_.clear();
    completed_.clear();
    failed_.clear();
    cancelled_.clear();
}

BridgeDescriptor bridge_from_object_ref(node::ObjectRef target,
                                        BridgeDescriptor::Kind kind,
                                        std::string display_name) {
    BridgeDescriptor descriptor;
    descriptor.kind = kind;
    descriptor.target = std::move(target);
    descriptor.display_name = std::move(display_name);
    return descriptor;
}

BridgeDescriptor bridge_from_timeline(const ::hola::TimelineNode& timeline) {
    node::ObjectRef ref;
    ref.kind = node::ObjectKind::Timeline;
    ref.type_name = "hola.timeline.TimelineNode";
    ref.interface_name = "hola.timeline.TimelineNode";
    ref.external_locator = external_locator_from_pointer("timeline", &timeline);
    auto descriptor = bridge_from_object_ref(std::move(ref),
                                             BridgeDescriptor::Kind::TimelineNode,
                                             "Timeline");
    descriptor.time_context = bridge_time_context_from_timeline(timeline);
    return descriptor;
}

BridgeDescriptor bridge_from_track(const ::hola::TrackNode& track) {
    node::ObjectRef ref;
    ref.kind = node::ObjectKind::Sequence;
    ref.type_name = "hola.timeline.TrackNode";
    ref.interface_name = "hola.timeline.TrackNode";
    ref.external_locator = external_locator_from_pointer("track", &track);
    auto descriptor = bridge_from_object_ref(std::move(ref),
                                             BridgeDescriptor::Kind::TimelineTrack,
                                             "Track");
    descriptor.time_context = bridge_time_context_from_track(track);
    return descriptor;
}

BridgeDescriptor bridge_from_clip(const ::hola::ClipNode& clip) {
    node::ObjectRef ref;
    ref.kind = node::ObjectKind::Sequence;
    ref.type_name = "hola.timeline.ClipNode";
    ref.interface_name = "hola.timeline.ClipNode";
    ref.external_locator = external_locator_from_pointer("clip", &clip);
    auto descriptor = bridge_from_object_ref(std::move(ref),
                                             BridgeDescriptor::Kind::TimelineClip,
                                             "Clip");
    descriptor.time_context = bridge_time_context_from_clip(clip);
    return descriptor;
}

BridgeDescriptor bridge_from_effect_node(const ::hola::EffectNode& effect,
                                         const StableId& object_id) {
    node::ObjectRef ref;
    ref.kind = node::ObjectKind::EffectStack;
    ref.type_name = "hola.effects.EffectNode";
    ref.interface_name = "hola.effects.EffectNode";
    ref.external_locator = external_locator_from_pointer("effect_node", &effect);

    auto descriptor = bridge_from_object_ref(std::move(ref),
                                             BridgeDescriptor::Kind::EffectNode,
                                             "Effect Node");
    descriptor.object_id = object_id;
    return descriptor;
}

BridgeDescriptor bridge_from_effect_processor(const ::hola::EffectProcessor& processor,
                                              const StableId& object_id) {
    node::ObjectRef ref;
    ref.kind = node::ObjectKind::OfxChain;
    ref.type_name = "hola.effects.EffectProcessor";
    ref.interface_name = "hola.effects.EffectProcessor";
    ref.external_locator = external_locator_from_pointer("effect_processor", &processor);

    auto descriptor = bridge_from_object_ref(std::move(ref),
                                             BridgeDescriptor::Kind::EffectProcessor,
                                             "Effect Processor");
    descriptor.object_id = object_id;
    return descriptor;
}

} // namespace hola::animation
