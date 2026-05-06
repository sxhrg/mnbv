#include "hola/animation/document.h"
#include "hola/animation/motion_graphics_bridge.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <unordered_set>
#include <utility>

namespace hola::animation {

namespace {

using Token = JsonReader::Token;

constexpr std::string_view kAnimationDocumentDomain = "animation.document";

const char* background_task_state_name(BackgroundTaskState state) {
    switch (state) {
    case BackgroundTaskState::Pending: return "pending";
    case BackgroundTaskState::Running: return "running";
    case BackgroundTaskState::Completed: return "completed";
    case BackgroundTaskState::Failed: return "failed";
    case BackgroundTaskState::Cancelled: return "cancelled";
    }
    return "unknown";
}

std::string background_task_detail(const BackgroundTask& task) {
    std::string detail = "task_id=" + task.task_id.to_string();
    if (!task.name.empty()) {
        detail += ";name=" + task.name;
    }
    if (!task.request.label.empty()) {
        detail += ";label=" + task.request.label;
    }
    detail += ";state=";
    detail += background_task_state_name(task.state);
    detail += ";processed_targets=" + std::to_string(task.processed_targets);
    detail += ";total_targets=" + std::to_string(task.total_targets);
    if (!task.last_error.empty()) {
        detail += ";error=" + task.last_error;
    }
    return detail;
}

std::string batch_report_detail(const BatchReport& report) {
    std::string detail = "label=" + report.label;
    detail += ";status=" + report.status.to_string();
    detail += ";targets=" + std::to_string(report.targets.size());
    detail += ";evaluated_count=" + std::to_string(report.evaluated_count);
    detail += ";recovered_count=" + std::to_string(report.recovered_count);
    return detail;
}

struct ParsedDocumentData {
    StableId document_id;
    std::string name;
    SemanticVersion schema_version;
    LifecycleRoute default_lifecycle_route;
    std::string object_model_json;
    std::string background_queue_json;
};

Result<void> skip_json_value(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value();
    }
    if (token == Token::Error) {
        return Status::parse_error(
            reader.error_message(),
            std::string(kAnimationDocumentDomain));
    }
    return {};
}

Result<void> validate_object_contract(const AnimationObjectContract& contract) {
    if (contract.name.empty()) {
        return Status::invalid_argument("animation object contract name is empty",
                                        std::string(kAnimationDocumentDomain));
    }
    if (contract.type_id.empty()) {
        return Status::invalid_argument("animation object contract type_id is empty",
                                        std::string(kAnimationDocumentDomain));
    }
    return {};
}

template <typename Fn>
Result<void> read_object_fields(JsonReader& reader, Fn&& on_field) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ObjectEnd) {
            return {};
        }
        if (token == Token::Error) {
            return Status::parse_error(
                reader.error_message(),
                std::string(kAnimationDocumentDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error(
                "expected object key",
                std::string(kAnimationDocumentDomain));
        }

        const std::string key(reader.string_value());
        const Token value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(
                reader.error_message(),
                std::string(kAnimationDocumentDomain));
        }

        HOLA_TRY(on_field(key, value_token, reader));
    }
}

Result<std::string> require_string(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::String && token != Token::Key) {
        return Status::parse_error(
            "expected string for " + std::string(field),
            std::string(kAnimationDocumentDomain));
    }
    return std::string(reader.string_value());
}

void write_stable_id_value(JsonWriter& writer, const StableId& id) {
    if (id.is_nil()) {
        writer.value_null();
        return;
    }
    writer.value_string(id.to_string());
}

void write_stable_id(JsonWriter& writer, std::string_view key, const StableId& id) {
    writer.key(key);
    write_stable_id_value(writer, id);
}

Result<StableId> parse_stable_id(JsonReader& reader, Token token, std::string_view field) {
    if (token == Token::Null) {
        return StableId{};
    }

    const auto text = require_string(reader, token, field);
    if (!text.ok()) {
        return text.error();
    }

    return StableId::parse(text.value(), kAnimationDocumentDomain);
}

void write_semantic_version(JsonWriter& writer,
                            std::string_view key,
                            const SemanticVersion& version) {
    writer.key(key);
    writer.value_string(version.to_string());
}

Result<SemanticVersion> parse_semantic_version(JsonReader& reader,
                                               Token token,
                                               std::string_view field) {
    if (token == Token::Null) {
        return SemanticVersion{};
    }

    const auto text = require_string(reader, token, field);
    if (!text.ok()) {
        return text.error();
    }

    return SemanticVersion::parse(text.value(), kAnimationDocumentDomain);
}

void write_lifecycle_anchor(JsonWriter& writer,
                            std::string_view key,
                            const node::LifecycleAnchor& anchor) {
    writer.key(key);
    writer.begin_object();
    writer.write("kind", node::object_kind_name(anchor.kind));
    write_stable_id(writer, "object_id", anchor.object_id);
    writer.write("interface_name", anchor.interface_name);
    writer.write("external_locator", anchor.external_locator);
    writer.end_object();
}

Result<node::ObjectKind> parse_object_kind(std::string_view text) {
    using node::ObjectKind;
    if (text == "unknown" || text == "Unknown") return ObjectKind::Unknown;
    if (text == "project" || text == "Project") return ObjectKind::Project;
    if (text == "timeline" || text == "Timeline") return ObjectKind::Timeline;
    if (text == "sequence" || text == "Sequence") return ObjectKind::Sequence;
    if (text == "history_record" || text == "HistoryRecord") return ObjectKind::HistoryRecord;
    if (text == "delivery_package" || text == "DeliveryPackage") return ObjectKind::DeliveryPackage;
    if (text == "node_graph_document" || text == "NodeGraphDocument") return ObjectKind::NodeGraphDocument;
    if (text == "composition" || text == "Composition") return ObjectKind::Composition;
    if (text == "shot_container" || text == "ShotContainer") return ObjectKind::ShotContainer;
    if (text == "shot_version" || text == "ShotVersion") return ObjectKind::ShotVersion;
    if (text == "approval_ticket" || text == "ApprovalTicket") return ObjectKind::ApprovalTicket;
    if (text == "effect_stack" || text == "EffectStack") return ObjectKind::EffectStack;
    if (text == "ofx_chain" || text == "OfxChain") return ObjectKind::OfxChain;
    return Status::parse_error(
        "unknown object kind: " + std::string(text),
        std::string(kAnimationDocumentDomain));
}

Result<node::LifecycleAnchor> parse_lifecycle_anchor(JsonReader& reader) {
    node::LifecycleAnchor anchor;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& field_reader) -> Result<void> {
        if (key == "kind") {
            const auto kind = require_string(field_reader, token, key);
            if (!kind.ok()) {
                return kind.error();
            }
            const auto parsed_kind = parse_object_kind(kind.value());
            if (!parsed_kind.ok()) {
                return parsed_kind.error();
            }
            anchor.kind = parsed_kind.value();
            return {};
        }
        if (key == "object_id") {
            const auto parsed_id = parse_stable_id(field_reader, token, key);
            if (!parsed_id.ok()) {
                return parsed_id.error();
            }
            anchor.object_id = parsed_id.value();
            return {};
        }
        if (key == "interface_name") {
            const auto text = require_string(field_reader, token, key);
            if (!text.ok()) {
                return text.error();
            }
            anchor.interface_name = text.value();
            return {};
        }
        if (key == "external_locator") {
            const auto text = require_string(field_reader, token, key);
            if (!text.ok()) {
                return text.error();
            }
            anchor.external_locator = text.value();
            return {};
        }
        return skip_json_value(field_reader, token);
    }));

    return anchor;
}

void write_lifecycle_route(JsonWriter& writer,
                           std::string_view key,
                           const LifecycleRoute& route) {
    writer.key(key);
    writer.begin_object();
    write_lifecycle_anchor(writer, "project", route.project);
    write_lifecycle_anchor(writer, "timeline", route.timeline);
    write_lifecycle_anchor(writer, "history", route.history);
    write_lifecycle_anchor(writer, "delivery", route.delivery);
    writer.end_object();
}

Result<LifecycleRoute> parse_lifecycle_route(JsonReader& reader) {
    LifecycleRoute route;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& field_reader) -> Result<void> {
        if (token != Token::ObjectBegin) {
            return Status::parse_error(
                "expected object for lifecycle anchor " + key,
                std::string(kAnimationDocumentDomain));
        }

        const auto anchor = parse_lifecycle_anchor(field_reader);
        if (!anchor.ok()) {
            return anchor.error();
        }

        if (key == "project") {
            route.project = anchor.value();
            return {};
        }
        if (key == "timeline") {
            route.timeline = anchor.value();
            return {};
        }
        if (key == "history") {
            route.history = anchor.value();
            return {};
        }
        if (key == "delivery") {
            route.delivery = anchor.value();
            return {};
        }
        return {};
    }));

    return route;
}

i32 bridge_time_context_priority(BridgeDescriptor::Kind kind) {
    switch (kind) {
    case BridgeDescriptor::Kind::TimelineClip: return 300;
    case BridgeDescriptor::Kind::TimelineTrack: return 200;
    case BridgeDescriptor::Kind::TimelineNode: return 100;
    default: return 0;
    }
}

struct ResolvedTimePropertyContext {
    BridgeTimeContext time_context;
    bool bridge_time_context_bound = false;
    BridgeDescriptor::Kind bridge_kind = BridgeDescriptor::Kind::Generic;
    std::string bridge_display_name;
};

ResolvedTimePropertyContext resolve_object_time_context(const AnimationObject& object) {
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

Rational resolved_time_property_duration(const Rational& explicit_duration,
                                         const Rational& contextual_duration) {
    return explicit_duration > Rational() ? explicit_duration : contextual_duration;
}

bool has_resolved_time_property_duration(const Rational& container_duration,
                                         const Rational& source_duration) {
    return container_duration > Rational() || source_duration > Rational();
}

struct BatchTargetScope {
    bool global = false;
    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> addresses;
    std::unordered_set<StableId, StableIdHash> objects;

    bool empty() const {
        return !global && addresses.empty() && objects.empty();
    }

    bool matches_object(const StableId& object_id) const {
        return global || (!object_id.is_nil() && objects.contains(object_id));
    }

    bool matches_address(const expr::ParameterAddress& address) const {
        if (global) {
            return true;
        }

        if (!address.owner_id.is_nil() ||
            !address.scope.empty() ||
            !address.parameter.empty()) {
            if (addresses.contains(address)) {
                return true;
            }
        }

        return !address.owner_id.is_nil() && objects.contains(address.owner_id);
    }
};

BatchTargetScope build_batch_target_scope(const BatchRequest& request) {
    BatchTargetScope scope;
    scope.global = request.targets.empty() && request.include_all_if_empty;
    if (scope.global) {
        return scope;
    }

    scope.addresses.reserve(request.targets.size());
    scope.objects.reserve(request.targets.size());
    for (const auto& target : request.targets) {
        scope.addresses.insert(target);
        if (!target.owner_id.is_nil()) {
            scope.objects.insert(target.owner_id);
        }
    }
    return scope;
}

void append_time_property_entry(TimePropertyManifest& manifest, TimePropertyBridgeEntry entry) {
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

Status missing_time_bridge_target_status() {
    return Status::failed_precondition(
        "timed animation property has no attached bridge target",
        std::string(kAnimationDocumentDomain));
}

Status resolve_time_bridge_application_status(const TimeBridgeApplicationEntry& entry) {
    if (!entry.property.status.ok()) {
        return entry.property.status;
    }
    if (!entry.bridge_status.ok()) {
        return entry.bridge_status;
    }
    return {};
}

void append_time_bridge_application_entry(TimeBridgeApplicationManifest& manifest,
                                          TimeBridgeApplicationEntry entry) {
    ++manifest.total_entries;
    if (entry.ready) {
        ++manifest.ready_entries;
    } else {
        ++manifest.blocked_entries;
    }
    manifest.entries.push_back(std::move(entry));
}

bool time_property_entry_is_blocking(const TimePropertyBridgeEntry& entry) {
    return entry.timed && !entry.bridgeable;
}

bool time_property_entry_blocks_batch(const TimePropertyBridgeEntry& entry,
                                      const BatchTargetScope& scope) {
    if (!time_property_entry_is_blocking(entry)) {
        return false;
    }

    if (scope.global) {
        return true;
    }

    if (entry.address.owner_id.is_nil() && entry.object_id.is_nil()) {
        return true;
    }

    if (scope.matches_address(entry.address)) {
        return true;
    }

    return scope.matches_object(entry.object_id);
}

bool time_property_manifest_blocks_batch(const TimePropertyManifest& manifest,
                                         const BatchTargetScope& scope) {
    if (!manifest.has_blockers()) {
        return false;
    }

    if (scope.empty()) {
        return false;
    }

    return std::any_of(
        manifest.channels.begin(),
        manifest.channels.end(),
        [&](const TimePropertyBridgeEntry& entry) {
            return time_property_entry_blocks_batch(entry, scope);
        });
}

bool bridge_manifest_blocks_batch(const BridgeManifest& manifest, const BatchTargetScope& scope) {
    if (manifest.fully_resolved || scope.empty()) {
        return false;
    }

    return std::any_of(
        manifest.entries.begin(),
        manifest.entries.end(),
        [&](const BridgeManifestEntry& entry) {
            return !entry.resolved && scope.matches_object(entry.object_id);
        });
}

bool runtime_health_blocks_batch(const expr::RuntimeHealthReport& report,
                                 const BatchTargetScope& scope) {
    if (scope.empty()) {
        return false;
    }

    const auto diagnostic_blocks = [&](const expr::RuntimeDiagnostic& diagnostic) {
        if (diagnostic.status.ok() &&
            diagnostic.severity != expr::DiagnosticSeverity::Error) {
            return false;
        }
        return scope.matches_address(diagnostic.address);
    };

    if (std::any_of(report.diagnostics.begin(), report.diagnostics.end(), diagnostic_blocks)) {
        return true;
    }

    return std::any_of(
        report.bindings.begin(),
        report.bindings.end(),
        [&](const expr::RuntimeBindingHealth& binding) {
            const bool blocking =
                binding.needs_recovery ||
                !binding.status.ok() ||
                binding.last_failure_reason != expr::BindingFailureReason::None;
            return blocking && scope.matches_address(binding.address);
        });
}

Result<void> validate_batch_preflight(const AnimationDocument& document,
                                      const BatchRequest& request) {
    const bool validate_before_execute =
        request.validate_before_execute || document.governance_rules().validate_before_batch;
    if (!validate_before_execute) {
        return {};
    }

    const auto scope = build_batch_target_scope(request);
    if (scope.empty()) {
        return {};
    }

    const auto manifest = document.time_property_manifest();
    if (time_property_manifest_blocks_batch(manifest, scope)) {
        return Status::failed_precondition(
            "animation time property manifest has blocked channels",
            std::string(kAnimationDocumentDomain));
    }

    if (document.governance_rules().require_valid_bridges &&
        bridge_manifest_blocks_batch(document.bridge_manifest(), scope)) {
        return Status::failed_precondition(
            "animation bridge manifest is not fully resolved",
            std::string(kAnimationDocumentDomain));
    }

    const auto runtime_health = expr::make_runtime_health_report(document.object_model().runtime());
    if (runtime_health_blocks_batch(runtime_health, scope)) {
        return Status::failed_precondition(
            runtime_health.recovery_required
                ? "animation runtime requires recovery before batch execution"
                : "animation runtime health has blocking diagnostics",
            std::string(kAnimationDocumentDomain));
    }

    if (!document.background_queue().failed_tasks().empty()) {
        return Status::failed_precondition(
            "animation document has failed background tasks",
            std::string(kAnimationDocumentDomain));
    }

    return {};
}

Status bridge_binding_status(const AnimationObject& object, const BridgeDescriptor& bridge) {
    const auto bridge_status = bridge.validate();
    if (!bridge_status.ok()) {
        return bridge_status.error();
    }

    switch (bridge.kind) {
    case BridgeDescriptor::Kind::Generic:
        if (!object.lifecycle.is_bound()) {
            return Status::failed_precondition(
                "generic animation bridge requires a lifecycle binding",
                std::string(kAnimationDocumentDomain));
        }
        break;
    case BridgeDescriptor::Kind::Project:
        if (!object.lifecycle.has_project_binding()) {
            return Status::failed_precondition(
                "project bridge requires a project lifecycle binding",
                std::string(kAnimationDocumentDomain));
        }
        break;
    case BridgeDescriptor::Kind::TimelineNode:
    case BridgeDescriptor::Kind::TimelineTrack:
    case BridgeDescriptor::Kind::TimelineClip:
        if (!object.lifecycle.has_timeline_binding()) {
            return Status::failed_precondition(
                "timeline bridge requires a timeline lifecycle binding",
                std::string(kAnimationDocumentDomain));
        }
        break;
    case BridgeDescriptor::Kind::EffectNode:
    case BridgeDescriptor::Kind::EffectProcessor:
        if (!object.lifecycle.has_timeline_binding() && !object.lifecycle.has_project_binding()) {
            return Status::failed_precondition(
                "effect bridge requires a project or timeline lifecycle binding",
                std::string(kAnimationDocumentDomain));
        }
        break;
    case BridgeDescriptor::Kind::HistoryRecord:
        if (!object.lifecycle.has_history_binding()) {
            return Status::failed_precondition(
                "history bridge requires a history lifecycle binding",
                std::string(kAnimationDocumentDomain));
        }
        break;
    case BridgeDescriptor::Kind::DeliveryPackage:
        if (!object.lifecycle.has_delivery_binding()) {
            return Status::failed_precondition(
                "delivery bridge requires a delivery lifecycle binding",
                std::string(kAnimationDocumentDomain));
        }
        break;
    }

    return {};
}

Status first_validation_error(const ValidationReport& report) {
    for (const auto& issue : report.issues) {
        if (!issue.status.ok() || issue.severity == expr::DiagnosticSeverity::Error) {
            return issue.status.ok()
                ? Status::failed_precondition(issue.message, std::string(kAnimationDocumentDomain))
                : issue.status;
        }
    }
    return {};
}

} // namespace

AnimationDocument::AnimationDocument(std::string name)
    : name_(std::move(name))
    , schema_version_(document_schema_version()) {
    register_animation_production_types();
    forward_signals();
}

SemanticVersion AnimationDocument::document_schema_version() {
    return ObjectModel::schema_version();
}

void AnimationDocument::set_default_lifecycle_route(LifecycleRoute route) {
    default_lifecycle_route_ = std::move(route);
}

Result<AnimationObject*> AnimationDocument::create_object(std::string name,
                                                          std::string type_id,
                                                          StableId object_id) {
    auto& object = object_model_.create_object(std::move(name), std::move(type_id), object_id);
    if (default_lifecycle_route_.is_bound()) {
        HOLA_TRY(bind_object_to_document(object.object_id, false));
    }
    return &object;
}

Result<AnimationObject*> AnimationDocument::upsert_object_contract(
    AnimationObjectContract contract) {
    HOLA_TRY(validate_object_contract(contract));

    if (contract.object_id.is_nil()) {
        contract.object_id = StableId::generate();
    }

    HOLA_TRY(create_object(contract.name, contract.type_id, contract.object_id));

    auto* object = object_model_.find_object(contract.object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found", std::string(kAnimationDocumentDomain));
    }

    if (contract.lifecycle.has_value()) {
        LifecycleRoute route = contract.overwrite_existing_lifecycle
            ? *contract.lifecycle
            : object->lifecycle.inherit_missing(*contract.lifecycle);
        if (contract.bind_to_document_defaults && default_lifecycle_route_.is_bound()) {
            route = route.inherit_missing(default_lifecycle_route_);
        }
        HOLA_TRY(object_model_.update_lifecycle(contract.object_id, std::move(route)));
    } else if (contract.bind_to_document_defaults && default_lifecycle_route_.is_bound()) {
        HOLA_TRY(bind_object_to_document(contract.object_id, false));
    }

    if (contract.time_context.has_value()) {
        HOLA_TRY(object_model_.set_object_time_context(contract.object_id, *contract.time_context));
    }

    if (contract.metadata.has_value()) {
        HOLA_TRY(object_model_.set_object_metadata(contract.object_id,
                                                   std::move(*contract.metadata)));
    }

    object = object_model_.find_object(contract.object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found", std::string(kAnimationDocumentDomain));
    }
    return object;
}

Result<void> AnimationDocument::bind_object_to_document(const StableId& object_id,
                                                        bool overwrite_existing) {
    auto* object = object_model_.find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found", std::string(kAnimationDocumentDomain));
    }

    const auto route = overwrite_existing
        ? default_lifecycle_route_
        : object->lifecycle.inherit_missing(default_lifecycle_route_);
    HOLA_TRY(object_model_.update_lifecycle(object_id, route));
    return {};
}

Result<void> AnimationDocument::bind_all_objects_to_document(bool overwrite_existing) {
    for (const auto& object_id : object_model_.object_ids()) {
        HOLA_TRY(bind_object_to_document(object_id, overwrite_existing));
    }
    return {};
}

Result<void> AnimationDocument::attach_bridge(const StableId& object_id, BridgeDescriptor bridge) {
    if (default_lifecycle_route_.is_bound()) {
        auto* object = object_model_.find_object(object_id);
        if (object != nullptr && !object->lifecycle.is_bound()) {
            HOLA_TRY(bind_object_to_document(object_id, false));
        }
    }
    HOLA_TRY(object_model_.attach_bridge(object_id, std::move(bridge)));
    return {};
}

Result<void> AnimationDocument::attach_bridge_ref(const StableId& object_id,
                                                  node::ObjectRef target,
                                                  BridgeDescriptor::Kind kind,
                                                  std::string display_name) {
    return attach_bridge(
        object_id,
        bridge_from_object_ref(std::move(target), kind, std::move(display_name)));
}

Result<void> AnimationDocument::attach_timeline_bridge(const StableId& object_id,
                                                       const ::hola::TimelineNode& timeline) {
    return attach_bridge(object_id, bridge_from_timeline(timeline));
}

Result<void> AnimationDocument::attach_track_bridge(const StableId& object_id,
                                                    const ::hola::TrackNode& track) {
    return attach_bridge(object_id, bridge_from_track(track));
}

Result<void> AnimationDocument::attach_clip_bridge(const StableId& object_id,
                                                   const ::hola::ClipNode& clip) {
    return attach_bridge(object_id, bridge_from_clip(clip));
}

Result<void> AnimationDocument::attach_effect_node_bridge(const StableId& object_id,
                                                          const ::hola::EffectNode& effect) {
    return attach_bridge(object_id, bridge_from_effect_node(effect, object_id));
}

Result<void> AnimationDocument::attach_effect_processor_bridge(
    const StableId& object_id,
    const ::hola::EffectProcessor& processor) {
    return attach_bridge(object_id, bridge_from_effect_processor(processor, object_id));
}

Result<void> AnimationDocument::set_time_model(const expr::ParameterAddress& address,
                                               ChannelTimeModel model) {
    return object_model_.set_time_model(address, std::move(model));
}

Result<void> AnimationDocument::set_nested_time_map(const expr::ParameterAddress& address,
                                                    const node::NestedTimeMap& map) {
    return object_model_.set_nested_time_map(address, map);
}

Result<ChannelTimeModel> AnimationDocument::time_model_of(
    const expr::ParameterAddress& address) const {
    return object_model_.time_model_of(address);
}

Result<TimePropertyBridgeEntry> AnimationDocument::describe_time_property(
    const expr::ParameterAddress& address,
    const Rational& container_duration,
    const Rational& source_duration) const {
    const auto* object = object_model_.find_object(address.owner_id);
    if (object == nullptr) {
        return Status::not_found("animation object not found", std::string(kAnimationDocumentDomain));
    }

    const auto context = resolve_object_time_context(*object);
    const Rational resolved_container_duration =
        resolved_time_property_duration(container_duration, context.time_context.container_duration);
    const Rational resolved_source_duration =
        resolved_time_property_duration(source_duration, context.time_context.source_duration);

    auto entry = object_model_.describe_time_property(
        address,
        resolved_container_duration,
        resolved_source_duration);
    if (!entry.ok()) {
        return entry.error();
    }

    auto described = entry.value();
    described.bridge_time_context_bound = context.bridge_time_context_bound;
    described.bridge_kind = context.bridge_kind;
    described.bridge_display_name = std::move(context.bridge_display_name);
    described.resolved_container_duration = resolved_container_duration;
    described.resolved_source_duration = resolved_source_duration;

    if (described.timed &&
        !has_resolved_time_property_duration(resolved_container_duration,
                                             resolved_source_duration)) {
        described.bridgeable = false;
        described.nested_time_map.reset();
        if (described.status.ok()) {
            described.status = Status::failed_precondition(
                "timed animation property requires object time context, bridge time context, or explicit durations",
                std::string(kAnimationDocumentDomain));
        }
    }
    return described;
}

BridgeManifest AnimationDocument::bridge_manifest() const {
    BridgeManifest manifest;

    for (const auto& object_id : object_model_.object_ids()) {
        const auto* object = object_model_.find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        for (const auto& bridge : object->bridges) {
            BridgeManifestEntry entry;
            entry.object_id = object_id;
            entry.object_name = object->name;
            entry.bridge = bridge;
            entry.lifecycle_bound = object->lifecycle.is_bound();
            entry.status = bridge_binding_status(*object, bridge);
            entry.resolved = entry.status.ok();
            manifest.entries.push_back(std::move(entry));
        }
    }

    std::sort(
        manifest.entries.begin(),
        manifest.entries.end(),
        [](const BridgeManifestEntry& lhs, const BridgeManifestEntry& rhs) {
            if (lhs.object_name != rhs.object_name) {
                return lhs.object_name < rhs.object_name;
            }
            if (lhs.bridge.display_name != rhs.bridge.display_name) {
                return lhs.bridge.display_name < rhs.bridge.display_name;
            }
            return lhs.object_id.to_string() < rhs.object_id.to_string();
        });

    manifest.total_entries = static_cast<u32>(manifest.entries.size());
    manifest.resolved_entries = static_cast<u32>(std::count_if(
        manifest.entries.begin(),
        manifest.entries.end(),
        [](const BridgeManifestEntry& entry) { return entry.resolved; }));
    manifest.unresolved_entries = manifest.total_entries - manifest.resolved_entries;
    manifest.fully_resolved = manifest.unresolved_entries == 0;
    return manifest;
}

MotionGraphicsGovernanceManifest AnimationDocument::motion_graphics_manifest() const {
    MotionGraphicsGovernanceManifest manifest;

    for (const auto& object_id : object_model_.object_ids()) {
        auto instance = inspect_motion_template_instance(*this, object_id);
        if (!instance.ok()) {
            continue;
        }
        const auto& instance_manifest = instance.value();

        MotionGraphicsGovernanceEntry entry;
        entry.root_object_id = instance_manifest.root_object_id;
        entry.template_name = instance_manifest.template_name;
        entry.category = instance_manifest.category;
        entry.duration = instance_manifest.duration;
        entry.object_count = static_cast<u32>(instance_manifest.objects.size());
        entry.parameter_count = static_cast<u32>(instance_manifest.parameters.size());
        entry.parameter_channel_count =
            static_cast<u32>(instance_manifest.parameter_channels.size());
        entry.parameter_schema_channel_count =
            static_cast<u32>(instance_manifest.parameter_schema_channels.size());
        entry.parameter_component_channel_count =
            static_cast<u32>(instance_manifest.parameter_component_channels.size());

        manifest.total_objects += entry.object_count;
        manifest.total_parameters += entry.parameter_count;
        manifest.total_parameter_channels += entry.parameter_channel_count;
        manifest.total_parameter_schema_channels += entry.parameter_schema_channel_count;
        manifest.total_parameter_component_channels += entry.parameter_component_channel_count;
        manifest.instances.push_back(std::move(entry));
    }

    std::sort(
        manifest.instances.begin(),
        manifest.instances.end(),
        [](const MotionGraphicsGovernanceEntry& lhs, const MotionGraphicsGovernanceEntry& rhs) {
            if (lhs.template_name != rhs.template_name) {
                return lhs.template_name < rhs.template_name;
            }
            if (lhs.category != rhs.category) {
                return lhs.category < rhs.category;
            }
            return lhs.root_object_id < rhs.root_object_id;
        });
    manifest.total_instances = static_cast<u32>(manifest.instances.size());
    return manifest;
}

TimePropertyManifest AnimationDocument::time_property_manifest(const Rational& container_duration,
                                                              const Rational& source_duration) const {
    TimePropertyManifest manifest;

    for (const auto& address : object_model_.all_addresses()) {
        const auto entry = describe_time_property(address, container_duration, source_duration);
        if (!entry.ok()) {
            continue;
        }

        append_time_property_entry(manifest, entry.value());
    }

    manifest.fully_bridgeable = manifest.blocked_channels == 0;
    return manifest;
}

TimeBridgeApplicationManifest AnimationDocument::time_bridge_application_manifest(
    const Rational& container_duration,
    const Rational& source_duration) const {
    TimeBridgeApplicationManifest manifest;

    for (const auto& address : object_model_.all_addresses()) {
        const auto property = describe_time_property(address, container_duration, source_duration);
        if (!property.ok() || !property.value().timed) {
            continue;
        }

        const auto* object = object_model_.find_object(address.owner_id);
        if (object == nullptr) {
            continue;
        }

        const auto append_entry = [&](std::optional<BridgeDescriptor> bridge,
                                      Status bridge_status) {
            TimeBridgeApplicationEntry entry;
            entry.property = property.value();
            entry.bridge = std::move(bridge);
            entry.bridge_status = std::move(bridge_status);
            entry.ready = entry.property.bridgeable && entry.bridge_status.ok();
            entry.status = resolve_time_bridge_application_status(entry);
            append_time_bridge_application_entry(manifest, std::move(entry));
        };

        if (object->bridges.empty()) {
            append_entry(std::nullopt, missing_time_bridge_target_status());
            continue;
        }

        for (const auto& bridge : object->bridges) {
            append_entry(bridge, bridge_binding_status(*object, bridge));
        }
    }

    std::sort(
        manifest.entries.begin(),
        manifest.entries.end(),
        [](const TimeBridgeApplicationEntry& lhs, const TimeBridgeApplicationEntry& rhs) {
            if (lhs.property.object_name != rhs.property.object_name) {
                return lhs.property.object_name < rhs.property.object_name;
            }

            const std::string lhs_address = expr::address_to_string(lhs.property.address);
            const std::string rhs_address = expr::address_to_string(rhs.property.address);
            if (lhs_address != rhs_address) {
                return lhs_address < rhs_address;
            }

            const std::string lhs_bridge_name =
                lhs.bridge.has_value() ? lhs.bridge->display_name : std::string{};
            const std::string rhs_bridge_name =
                rhs.bridge.has_value() ? rhs.bridge->display_name : std::string{};
            if (lhs_bridge_name != rhs_bridge_name) {
                return lhs_bridge_name < rhs_bridge_name;
            }

            const std::string lhs_target =
                lhs.bridge.has_value() ? lhs.bridge->target_ref().external_locator : std::string{};
            const std::string rhs_target =
                rhs.bridge.has_value() ? rhs.bridge->target_ref().external_locator : std::string{};
            return lhs_target < rhs_target;
        });

    manifest.fully_resolved = manifest.blocked_entries == 0;
    return manifest;
}

GovernanceReport AnimationDocument::governance_report() const {
    GovernanceReport report;
    report.validation = object_model_.validate();
    report.runtime_health = expr::make_runtime_health_report(object_model_.runtime());
    report.bridge_manifest = bridge_manifest();
    report.motion_graphics_manifest = motion_graphics_manifest();
    report.time_property_manifest = time_property_manifest();
    report.time_bridge_application_manifest = time_bridge_application_manifest();
    report.object_count = object_model_.object_count();
    report.channel_count = object_model_.channel_count();
    report.version_count = static_cast<u32>(object_model_.versions().size());
    report.recovery_point_count = static_cast<u32>(object_model_.recovery_points().size());
    report.last_recovered_binding_count = object_model_.last_recovery_count();
    report.pending_background_tasks = static_cast<u32>(background_queue_.pending_count());
    report.completed_background_tasks =
        static_cast<u32>(background_queue_.completed_tasks().size());
    report.failed_background_tasks = static_cast<u32>(background_queue_.failed_tasks().size());
    report.cancelled_background_tasks =
        static_cast<u32>(background_queue_.cancelled_tasks().size());

    for (const auto& object_id : object_model_.object_ids()) {
        const auto* object = object_model_.find_object(object_id);
        if (object != nullptr && object->lifecycle.is_bound()) {
            ++report.lifecycle_bound_objects;
        }
    }

    const auto bridge_blocker =
        object_model_.governance_rules().require_valid_bridges &&
        !report.bridge_manifest.fully_resolved;
    const bool time_property_blocker = report.time_property_manifest.has_blockers();
    report.has_blockers =
        report.validation.has_errors() ||
        report.runtime_health.has_errors ||
        report.runtime_health.recovery_required ||
        time_property_blocker ||
        bridge_blocker ||
        report.failed_background_tasks != 0;

    report.non_destructive_ready =
        report.object_count != 0 &&
        !report.validation.has_errors() &&
        object_model_.governance_rules().auto_checkpoint_destructive_edits &&
        object_model_.governance_rules().auto_checkpoint_restore;

    report.batch_ready =
        report.object_count != 0 &&
        !report.has_blockers;

    report.delivery_ready =
        report.batch_ready &&
        report.lifecycle_bound_objects == report.object_count &&
        report.bridge_manifest.fully_resolved &&
        report.time_property_manifest.fully_bridgeable &&
        report.time_bridge_application_manifest.fully_resolved &&
        (report.version_count != 0 || report.recovery_point_count != 0);

    if (const auto status = first_validation_error(report.validation); !status.ok()) {
        report.status = status;
    } else if (!report.runtime_health.status.ok()) {
        report.status = report.runtime_health.status;
    } else if (bridge_blocker) {
        report.status = Status::failed_precondition(
            "animation bridge manifest is not fully resolved",
            std::string(kAnimationDocumentDomain));
    } else if (time_property_blocker) {
        report.status = Status::failed_precondition(
            "animation time property manifest has blocked channels",
            std::string(kAnimationDocumentDomain));
    } else if (report.failed_background_tasks != 0) {
        report.status = Status::failed_precondition(
            "animation document has failed background tasks",
            std::string(kAnimationDocumentDomain));
    }

    return report;
}

Result<StableId> AnimationDocument::create_version_snapshot(std::string label,
                                                            std::string actor,
                                                            std::string summary) {
    return object_model_.create_version_snapshot(
        std::move(label),
        std::move(actor),
        std::move(summary));
}

Result<void> AnimationDocument::restore_version_snapshot(const StableId& version_id) {
    return object_model_.restore_version_snapshot(version_id);
}

Result<StableId> AnimationDocument::create_recovery_point(std::string reason,
                                                          std::string actor,
                                                          std::string summary,
                                                          bool auto_generated) {
    return object_model_.create_recovery_point(
        std::move(reason),
        std::move(actor),
        std::move(summary),
        auto_generated);
}

Result<void> AnimationDocument::restore_recovery_point(const StableId& recovery_id) {
    return object_model_.restore_recovery_point(recovery_id);
}

Result<BatchReport> AnimationDocument::execute_batch(const BatchRequest& request,
                                                     ThreadPool* pool) {
    HOLA_TRY(validate_batch_preflight(*this, request));

    BatchProcessor processor;
    auto report = processor.execute(object_model_, request, pool);
    if (!report.ok()) {
        return report.error();
    }

    object_model_.record_system_event("batch_executed",
                                      {},
                                      "batch",
                                      {},
                                      report.value().label,
                                      request.actor.empty() ? "system" : request.actor,
                                      batch_report_detail(report.value()));
    on_batch_executed.emit(report.value());
    return report.value();
}

StableId AnimationDocument::enqueue_batch(std::string name, BatchRequest request) {
    return background_queue_.enqueue_batch(object_model_, std::move(name), std::move(request));
}

Result<void> AnimationDocument::process_next_batch(ThreadPool* pool, CancelTokenPtr cancel) {
    const auto pending = background_queue_.pending_tasks();
    if (!pending.empty()) {
        const auto preflight = validate_batch_preflight(*this, pending.front().request);
        if (!preflight.ok()) {
            background_queue_.fail_next(object_model_,
                                        preflight.error(),
                                        "document preflight failure before execution");
            return preflight.error();
        }
    }
    return background_queue_.process_next(object_model_, pool, std::move(cancel));
}

Result<void> AnimationDocument::process_all_batches(ThreadPool* pool, CancelTokenPtr cancel) {
    while (background_queue_.pending_count() > 0) {
        const auto pending = background_queue_.pending_tasks();
        if (pending.empty()) {
            break;
        }

        const auto preflight = validate_batch_preflight(*this, pending.front().request);
        if (!preflight.ok()) {
            background_queue_.fail_next(object_model_,
                                        preflight.error(),
                                        "document preflight failure before execution");
            return preflight.error();
        }
        HOLA_TRY(background_queue_.process_next(object_model_, pool, cancel));
    }
    return {};
}

Result<std::string> AnimationDocument::to_json() const {
    const auto model_json = object_model_.to_json();
    if (!model_json.ok()) {
        return model_json.error();
    }
    const auto queue_json = background_queue_.to_json();
    if (!queue_json.ok()) {
        return queue_json.error();
    }

    JsonWriter writer;
    writer.begin_object();
    writer.write("kind", "hola.animation.AnimationDocument");
    write_stable_id(writer, "document_id", document_id_);
    writer.write("name", name_);
    write_semantic_version(writer, "schema_version", schema_version_);
    write_lifecycle_route(writer, "default_lifecycle_route", default_lifecycle_route_);
    writer.write("object_model_json", model_json.value());
    writer.write("background_queue_json", queue_json.value());
    writer.end_object();
    return writer.to_string();
}

Result<void> AnimationDocument::from_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            "expected animation document JSON object",
            std::string(kAnimationDocumentDomain));
    }

    ParsedDocumentData data;
    bool has_kind = false;
    bool has_model_json = false;
    bool has_queue_json = false;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& field_reader) -> Result<void> {
        if (key == "kind") {
            const auto text = require_string(field_reader, token, key);
            if (!text.ok()) {
                return text.error();
            }
            if (text.value() != "hola.animation.AnimationDocument") {
                return Status::parse_error(
                    "unexpected animation document kind: " + text.value(),
                    std::string(kAnimationDocumentDomain));
            }
            has_kind = true;
            return {};
        }
        if (key == "document_id") {
            const auto id = parse_stable_id(field_reader, token, key);
            if (!id.ok()) {
                return id.error();
            }
            data.document_id = id.value();
            return {};
        }
        if (key == "name") {
            const auto text = require_string(field_reader, token, key);
            if (!text.ok()) {
                return text.error();
            }
            data.name = text.value();
            return {};
        }
        if (key == "schema_version") {
            const auto version = parse_semantic_version(field_reader, token, key);
            if (!version.ok()) {
                return version.error();
            }
            data.schema_version = version.value();
            return {};
        }
        if (key == "default_lifecycle_route") {
            if (token != Token::ObjectBegin) {
                return Status::parse_error(
                    "expected object for default_lifecycle_route",
                    std::string(kAnimationDocumentDomain));
            }
            const auto route = parse_lifecycle_route(field_reader);
            if (!route.ok()) {
                return route.error();
            }
            data.default_lifecycle_route = route.value();
            return {};
        }
        if (key == "object_model_json") {
            const auto text = require_string(field_reader, token, key);
            if (!text.ok()) {
                return text.error();
            }
            data.object_model_json = text.value();
            has_model_json = true;
            return {};
        }
        if (key == "background_queue_json") {
            const auto text = require_string(field_reader, token, key);
            if (!text.ok()) {
                return text.error();
            }
            data.background_queue_json = text.value();
            has_queue_json = true;
            return {};
        }
        return skip_json_value(field_reader, token);
    }));

    if (!has_kind) {
        return Status::parse_error(
            "animation document JSON missing kind",
            std::string(kAnimationDocumentDomain));
    }
    if (!has_model_json || !has_queue_json) {
        return Status::parse_error(
            "animation document JSON missing model or background queue payload",
            std::string(kAnimationDocumentDomain));
    }

    HOLA_TRY(object_model_.from_json(data.object_model_json));
    HOLA_TRY(background_queue_.from_json(data.background_queue_json));

    document_id_ = data.document_id.is_nil() ? StableId::generate() : data.document_id;
    name_ = std::move(data.name);
    schema_version_ = data.schema_version == SemanticVersion{}
        ? document_schema_version()
        : data.schema_version;
    default_lifecycle_route_ = std::move(data.default_lifecycle_route);
    return {};
}

Result<void> AnimationDocument::save_to_json(std::string_view path) const {
    const auto json = to_json();
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path, json.value());
}

Result<void> AnimationDocument::load_from_json(std::string_view path) {
    const auto payload = io::read_text_file(path);
    if (!payload.ok()) {
        return payload.error();
    }
    return from_json(payload.value());
}

void AnimationDocument::forward_signals() {
    object_model_.on_value_changed.connect([this](const expr::ParameterAddress& address,
                                                  const expr::ParamValue& value) {
        on_value_changed.emit(address, value);
    });
    object_model_.on_diagnostic.connect([this](const Diagnostic& diagnostic) {
        on_diagnostic.emit(diagnostic);
    });
    object_model_.on_audit.connect([this](const AuditEntry& entry) {
        on_audit.emit(entry);
    });
    object_model_.on_version_created.connect([this](const VersionSnapshot& snapshot) {
        on_version_created.emit(snapshot);
    });
    object_model_.on_recovery_point_created.connect([this](const RecoveryPoint& point) {
        on_recovery_point_created.emit(point);
    });
    background_queue_.on_task_updated.connect([this](const BackgroundTask& task) {
        object_model_.record_system_event(
            std::string("background_task_") + background_task_state_name(task.state),
            {},
            "background_task",
            {},
            task.task_id.to_string(),
            task.request.actor.empty() ? "system" : task.request.actor,
            background_task_detail(task));
        on_task_updated.emit(task);
    });
}

} // namespace hola::animation
