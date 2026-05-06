#include "hola/animation/document.h"
#include "hola/animation/object_model.h"
#include "hola/timeline/sequence.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::animation;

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

f64 require_numeric(const ObjectModel& model,
                    const expr::ParameterAddress& address,
                    const std::string& message) {
    auto value = require_ok(model.value_of(address), message);
    auto numeric = expr::value_to_f64(value);
    if (!numeric.ok()) {
        fail(message + ": non-numeric value");
    }
    return numeric.value();
}

bool contains_object(const std::vector<StableId>& ids, const StableId& expected) {
    return std::find(ids.begin(), ids.end(), expected) != ids.end();
}

bool contains_issue_fragment(const ValidationReport& report, std::string_view fragment) {
    return std::any_of(
        report.issues.begin(),
        report.issues.end(),
        [&](const ValidationIssue& issue) {
            return issue.message.find(fragment) != std::string::npos;
        });
}

const TimePropertyBridgeEntry* find_time_property_entry(const TimePropertyManifest& manifest,
                                                        const expr::ParameterAddress& address) {
    auto it = std::find_if(
        manifest.channels.begin(),
        manifest.channels.end(),
        [&](const TimePropertyBridgeEntry& entry) {
            return entry.address == address;
        });
    return it == manifest.channels.end() ? nullptr : &(*it);
}

const AuditEntry* find_last_audit(const std::vector<AuditEntry>& audit_log,
                                  const StableId& object_id,
                                  std::string_view property,
                                  std::string_view action) {
    for (auto it = audit_log.rbegin(); it != audit_log.rend(); ++it) {
        if (it->object_id == object_id &&
            it->property == property &&
            it->action == action) {
            return &(*it);
        }
    }
    return nullptr;
}

void require_time_model_matches(const ChannelTimeModel& actual,
                                const ChannelTimeModel& expected,
                                const std::string& message) {
    require(actual.enabled == expected.enabled, message + ": enabled mismatch");
    require(std::abs(actual.offset - expected.offset) < 1e-6, message + ": offset mismatch");
    require(std::abs(actual.scale - expected.scale) < 1e-6, message + ": scale mismatch");
    require(std::abs(actual.range_start - expected.range_start) < 1e-6,
            message + ": range_start mismatch");
    require(std::abs(actual.range_end - expected.range_end) < 1e-6,
            message + ": range_end mismatch");
    require(actual.wrap == expected.wrap, message + ": wrap mismatch");
}

std::string parameter_address_json(const expr::ParameterAddress& address) {
    return "{\"owner_id\":\"" + address.owner_id.to_string() +
           "\",\"scope\":\"" + address.scope +
           "\",\"parameter\":\"" + address.parameter + "\"}";
}

std::string targets_json(const std::vector<expr::ParameterAddress>& targets) {
    std::string json = "\"targets\":[";
    for (size_t index = 0; index < targets.size(); ++index) {
        if (index != 0) {
            json += ",";
        }
        json += parameter_address_json(targets[index]);
    }
    json += "]";
    return json;
}

void replace_nth_occurrence(std::string& text,
                            std::string_view needle,
                            std::string_view replacement,
                            size_t ordinal,
                            const std::string& message) {
    size_t search_pos = 0;
    size_t match_pos = std::string::npos;
    for (size_t index = 0; index < ordinal; ++index) {
        match_pos = text.find(needle, search_pos);
        if (match_pos == std::string::npos) {
            fail(message);
        }
        search_pos = match_pos + needle.size();
    }
    text.replace(match_pos, needle.size(), replacement);
}

void assert_time_model_bridge_contract() {
    ChannelTimeModel disabled;
    disabled.offset = 7.0;
    disabled.scale = 2.0;
    disabled.range_start = 1.0;
    disabled.range_end = 4.0;
    disabled.wrap = TimeWrapMode::Loop;

    const auto disabled_map =
        require_ok(to_nested_time_map(disabled, Rational(2, 1)), "bridge disabled time model");
    require(std::abs(disabled_map.source_in.to_double()) < 1e-6,
            "disabled time model should bridge as identity");
    require(std::abs(disabled_map.speed - 1.0) < 1e-6,
            "disabled time model should bridge with unit speed");
    require(disabled_map.wrap == node::TimeWrapContract::Clamp,
            "disabled time model should bridge with clamp wrap");
    require(disabled_map.duration == Rational(2, 1),
            "disabled time model should preserve container duration");
    require(disabled_map.source_duration == Rational(2, 1),
            "disabled time model should preserve source duration");

    ChannelTimeModel reverse;
    reverse.enabled = true;
    reverse.offset = 5.0;
    reverse.scale = -2.0;
    reverse.range_start = 2.0;
    reverse.range_end = 5.0;
    reverse.wrap = TimeWrapMode::Clamp;

    const auto reverse_map =
        require_ok(to_nested_time_map(reverse, Rational(3, 2)), "bridge reverse time model");
    require(std::abs(reverse_map.source_in.to_double() - 2.0) < 1e-6,
            "negative speed bridge should anchor source interval at range start");
    require(std::abs(reverse_map.speed + 2.0) < 1e-6,
            "negative speed bridge should preserve playback direction");

    const auto reverse_start =
        require_ok(reverse_map.map_container_to_source(Rational()), "map reverse bridge start");
    const auto reverse_mid = require_ok(reverse_map.map_container_to_source(Rational(1, 2)),
                                        "map reverse bridge midpoint");
    require(std::abs(reverse_start.to_double() - 5.0) < 1e-6,
            "negative speed bridge start time mismatch");
    require(std::abs(reverse_mid.to_double() - 4.0) < 1e-6,
            "negative speed bridge midpoint mismatch");

    const auto roundtrip = channel_time_model_from_nested_time_map(reverse_map);
    require(roundtrip.enabled, "roundtripped time model should stay enabled");
    require(std::abs(roundtrip.offset - reverse.offset) < 1e-6,
            "roundtripped time model offset mismatch");
    require(std::abs(roundtrip.scale - reverse.scale) < 1e-6,
            "roundtripped time model scale mismatch");
    require(std::abs(roundtrip.range_start - reverse.range_start) < 1e-6,
            "roundtripped time model range start mismatch");
    require(std::abs(roundtrip.range_end - reverse.range_end) < 1e-6,
            "roundtripped time model range end mismatch");

    ChannelTimeModel ping_pong;
    ping_pong.enabled = true;
    ping_pong.offset = 0.0;
    ping_pong.scale = 1.0;
    ping_pong.range_start = 0.0;
    ping_pong.range_end = 1.0;
    ping_pong.wrap = TimeWrapMode::PingPong;

    const auto ping_pong_map =
        require_ok(to_nested_time_map(ping_pong, Rational(2, 1)), "bridge ping-pong time model");
    require(ping_pong_map.wrap == node::TimeWrapContract::PingPong,
            "ping-pong bridge should preserve the wrap contract");

    const auto ping_pong_reflected =
        require_ok(ping_pong_map.map_container_to_source(Rational(3, 2)),
                   "map ping-pong reflected sample");
    require(std::abs(ping_pong_reflected.to_double() - 0.5) < 1e-6,
            "ping-pong reflected sample mismatch");

    const auto ping_pong_roundtrip =
        channel_time_model_from_nested_time_map(ping_pong_map);
    require(ping_pong_roundtrip.enabled, "ping-pong roundtrip should stay enabled");
    require(std::abs(ping_pong_roundtrip.offset - ping_pong.offset) < 1e-6,
            "ping-pong roundtrip offset mismatch");
    require(std::abs(ping_pong_roundtrip.scale - ping_pong.scale) < 1e-6,
            "ping-pong roundtrip scale mismatch");
    require(std::abs(ping_pong_roundtrip.range_start - ping_pong.range_start) < 1e-6,
            "ping-pong roundtrip range start mismatch");
    require(std::abs(ping_pong_roundtrip.range_end - ping_pong.range_end) < 1e-6,
            "ping-pong roundtrip range end mismatch");
    require(ping_pong_roundtrip.wrap == TimeWrapMode::PingPong,
            "ping-pong roundtrip wrap mismatch");

    const auto checked_roundtrip = require_ok(
        channel_time_model_from_nested_time_map_checked(reverse_map),
        "strict reverse nested time map roundtrip");
    require_time_model_matches(checked_roundtrip,
                               reverse,
                               "strict reverse nested time map roundtrip");

    auto invalid_map = reverse_map;
    invalid_map.speed = 0.0;
    require(!channel_time_model_from_nested_time_map_checked(invalid_map).ok(),
            "zero-speed nested time map should be rejected");
}

void assert_time_property_manifest_contract() {
    ObjectModel model;

    const StableId object_id = StableId::generate();
    model.create_object("TimeBridgeObject", "animation.time.bridge", object_id);

    const expr::ParameterAddress bridged_address{object_id, "transform", "x"};
    const expr::ParameterAddress blocked_address{object_id, "transform", "y"};
    const expr::ParameterAddress static_address{object_id, "style", "opacity"};

    require_ok(model.ensure_channel(bridged_address, f64(0.0), expr::ParamType::Double, "x"),
               "ensure bridged time channel");
    require_ok(model.ensure_channel(blocked_address, f64(0.0), expr::ParamType::Double, "y"),
               "ensure blocked time channel");
    require_ok(model.ensure_channel(static_address, f64(1.0), expr::ParamType::Double, "opacity"),
               "ensure static channel");

    ChannelTimeModel bridged_model;
    bridged_model.enabled = true;
    bridged_model.offset = 5.0;
    bridged_model.scale = -2.0;
    bridged_model.range_start = 2.0;
    bridged_model.range_end = 5.0;
    bridged_model.wrap = TimeWrapMode::Clamp;
    require_ok(model.set_time_model(bridged_address, bridged_model),
               "set bridgeable time model");

    ChannelTimeModel blocked_model;
    blocked_model.enabled = true;
    blocked_model.offset = 3.0;
    blocked_model.scale = 1.0;
    blocked_model.range_start = 0.0;
    blocked_model.range_end = 2.0;
    blocked_model.wrap = TimeWrapMode::Clamp;
    require_ok(model.set_time_model(blocked_address, blocked_model),
               "set blocked time model");

    const auto described = require_ok(
        model.describe_time_property(bridged_address, Rational(3, 2)),
        "describe bridgeable time property");
    require(described.timed, "bridgeable channel should be marked as timed");
    require(described.bridgeable, "bridgeable channel should export a nested time map");
    require(described.status.ok(), "bridgeable channel should not report an export error");
    require(described.nested_time_map.has_value(),
            "bridgeable channel should include nested time map data");
    require(std::abs(described.nested_time_map->source_in.to_double() - 2.0) < 1e-6,
            "bridgeable channel nested time map source_in mismatch");

    const auto blocked = require_ok(
        model.describe_time_property(blocked_address, Rational(1, 1)),
        "describe blocked time property");
    require(blocked.timed, "blocked channel should still be marked as timed");
    require(!blocked.bridgeable, "blocked channel should fail nested time export");
    require(!blocked.status.ok(), "blocked channel should expose export failure status");
    require(!blocked.nested_time_map.has_value(),
            "blocked channel should not contain nested time map data");

    const auto manifest = model.time_property_manifest(Rational(3, 2));
    require(manifest.total_channels == 3, "time property manifest total channel count mismatch");
    require(manifest.timed_channels == 2, "time property manifest timed channel count mismatch");
    require(manifest.bridgeable_channels == 1,
            "time property manifest bridgeable channel count mismatch");
    require(manifest.blocked_channels == 1,
            "time property manifest blocked channel count mismatch");
    require(!manifest.fully_bridgeable,
            "time property manifest should report blocked time bridges");

    const auto* bridged_entry = find_time_property_entry(manifest, bridged_address);
    require(bridged_entry != nullptr, "manifest should contain bridgeable channel entry");
    require(bridged_entry->bridgeable,
            "manifest bridgeable channel entry should stay bridgeable");

    const auto* blocked_entry = find_time_property_entry(manifest, blocked_address);
    require(blocked_entry != nullptr, "manifest should contain blocked channel entry");
    require(!blocked_entry->status.ok(),
            "manifest blocked channel entry should retain failure status");

    const auto* static_entry = find_time_property_entry(manifest, static_address);
    require(static_entry != nullptr, "manifest should contain static channel entry");
    require(!static_entry->timed, "static channel should not be marked as timed");
    require(static_entry->bridgeable, "static channel should remain non-blocking");
}

void assert_object_model_bridge_time_context_contract() {
    ObjectModel model;

    auto& object = model.create_object("BridgeContextObject", "animation.time.bridge.context");
    const expr::ParameterAddress address{object.object_id, "transform", "x"};
    require_ok(model.ensure_channel(address, f64(0.0), expr::ParamType::Double, "x"),
               "ensure bridge-context time channel");

    ChannelTimeModel time_model;
    time_model.enabled = true;
    time_model.offset = 0.5;
    time_model.scale = 1.0;
    time_model.wrap = TimeWrapMode::Clamp;
    require_ok(model.set_time_model(address, time_model),
               "set bridge-context time model");

    const auto missing_context = require_ok(
        model.describe_time_property(address),
        "describe model timed property without bridge context");
    require(missing_context.timed, "model timed property should stay timed without context");
    require(!missing_context.bridgeable,
            "model timed property without time context should be blocked");
    require(!missing_context.status.ok(),
            "model timed property without time context should expose a blocker status");
    require(!missing_context.nested_time_map.has_value(),
            "model timed property without time context should not export a nested time map");
    require(!missing_context.bridge_time_context_bound,
            "model timed property without bridge context should report no bridge context");

    auto project_bridge = bridge_from_object_ref(
        node::make_internal_ref(node::ObjectKind::Project,
                                StableId::generate(),
                                {},
                                "hola.core.project",
                                "hola.core.project"),
        BridgeDescriptor::Kind::Project,
        "Project Time Context");
    project_bridge.time_context.container_duration = Rational(1, 1);
    project_bridge.time_context.source_duration = Rational(1, 1);
    require_ok(model.attach_bridge(object.object_id, std::move(project_bridge)),
               "attach lower-priority project time context bridge");

    auto clip_bridge = bridge_from_object_ref(
        node::make_internal_ref(node::ObjectKind::Sequence,
                                StableId::generate(),
                                {},
                                "hola.timeline.ClipNode",
                                "hola.timeline.ClipNode"),
        BridgeDescriptor::Kind::TimelineClip,
        "Clip Time Context");
    clip_bridge.time_context.container_duration = Rational(2, 1);
    clip_bridge.time_context.source_duration = Rational(3, 1);
    require_ok(model.attach_bridge(object.object_id, std::move(clip_bridge)),
               "attach clip time context bridge");

    const auto bridged = require_ok(
        model.describe_time_property(address),
        "describe model timed property with bridge context");
    require(bridged.bridgeable, "bridge time context should make model timed property bridgeable");
    require(bridged.status.ok(), "bridge time context should clear model time property blocker");
    require(bridged.nested_time_map.has_value(),
            "bridge time context should export a nested time map");
    require(bridged.bridge_time_context_bound,
            "bridge-derived time context should be marked on model entry");
    require(bridged.bridge_kind == BridgeDescriptor::Kind::TimelineClip,
            "highest-priority bridge time context should be selected");
    require(bridged.bridge_display_name == "Clip Time Context",
            "selected bridge time context should retain its display name");
    require(bridged.resolved_container_duration == Rational(2, 1),
            "bridge time context container duration mismatch");
    require(bridged.resolved_source_duration == Rational(3, 1),
            "bridge time context source duration mismatch");

    const auto manifest = model.time_property_manifest();
    require(manifest.total_channels == 1,
            "bridge-context model manifest total channel count mismatch");
    require(manifest.timed_channels == 1,
            "bridge-context model manifest timed channel count mismatch");
    require(manifest.bridgeable_channels == 1,
            "bridge-context model manifest bridgeable channel count mismatch");
    require(manifest.blocked_channels == 0,
            "bridge-context model manifest blocked channel count mismatch");
    require(manifest.fully_bridgeable,
            "bridge-context model manifest should be fully bridgeable");
    const auto* entry = find_time_property_entry(manifest, address);
    require(entry != nullptr, "bridge-context model manifest should contain channel entry");
    require(entry->bridge_time_context_bound,
            "bridge-context manifest entry should keep bridge context provenance");
    require(entry->bridge_kind == BridgeDescriptor::Kind::TimelineClip,
            "bridge-context manifest entry should keep selected bridge kind");
}

void assert_nested_time_map_ingress_contract() {
    ObjectModel model;

    const StableId object_id = StableId::generate();
    model.create_object("TimeIngressObject", "animation.time.ingress", object_id);

    const expr::ParameterAddress address{object_id, "transform", "x"};
    require_ok(model.ensure_channel(address, f64(0.0), expr::ParamType::Double, "x"),
               "ensure nested time map ingress channel");

    ChannelTimeModel expected;
    expected.enabled = true;
    expected.offset = 5.0;
    expected.scale = -2.0;
    expected.range_start = 2.0;
    expected.range_end = 5.0;
    expected.wrap = TimeWrapMode::Clamp;

    const auto nested_time_map =
        require_ok(to_nested_time_map(expected, Rational(3, 2)), "export nested time map for ingress");
    require_ok(model.set_nested_time_map(address, nested_time_map),
               "ingest nested time map through object model");

    const auto imported = require_ok(model.time_model_of(address), "read imported time model");
    require_time_model_matches(imported, expected, "object model nested time map ingress");

    const auto described = require_ok(
        model.describe_time_property(address, Rational(3, 2)),
        "describe nested time map ingress property");
    require(described.nested_time_map.has_value(),
            "ingested nested time map should re-export as nested time map");
    require(std::abs(described.nested_time_map->source_in.to_double() -
                     nested_time_map.source_in.to_double()) < 1e-6,
            "ingested nested time map source_in mismatch");
    require(std::abs(described.nested_time_map->speed - nested_time_map.speed) < 1e-6,
            "ingested nested time map speed mismatch");
    require(described.nested_time_map->wrap == nested_time_map.wrap,
            "ingested nested time map wrap mismatch");

    auto invalid_map = nested_time_map;
    invalid_map.speed = 0.0;
    require(!model.set_nested_time_map(address, invalid_map).ok(),
            "invalid nested time map should be rejected by object model");
    const auto preserved = require_ok(model.time_model_of(address),
                                      "read preserved time model after invalid nested time map");
    require_time_model_matches(preserved,
                               expected,
                               "invalid nested time map must not mutate object model state");
}

void assert_document_nested_time_map_ingress_contract() {
    AnimationDocument document("TimeIngressDocument");

    AnimationObject* object = require_ok(
        document.create_object("DocumentIngressObject", "animation.document.time.ingress"),
        "create document ingress object");
    const expr::ParameterAddress address{object->object_id, "transform", "y"};
    require_ok(document.object_model().ensure_channel(address,
                                                      f64(0.0),
                                                      expr::ParamType::Double,
                                                      "y"),
               "ensure document ingress channel");

    ChannelTimeModel expected;
    expected.enabled = true;
    expected.offset = 0.5;
    expected.scale = 1.5;
    expected.range_start = 0.5;
    expected.range_end = 2.0;
    expected.wrap = TimeWrapMode::Loop;

    const auto nested_time_map =
        require_ok(to_nested_time_map(expected, Rational(1, 1)), "export document nested time map");
    require_ok(document.set_nested_time_map(address, nested_time_map),
               "ingest nested time map through document");

    const auto imported =
        require_ok(document.object_model().time_model_of(address), "read document imported time model");
    require_time_model_matches(imported, expected, "document nested time map ingress");
}

void assert_document_time_property_requires_context_contract() {
    AnimationDocument document("TimeContextDocument");

    AnimationObject* object = require_ok(
        document.create_object("TimeContextObject", "animation.document.time.context"),
        "create document time context object");
    const expr::ParameterAddress address{object->object_id, "transform", "x"};
    require_ok(document.object_model().ensure_channel(address,
                                                      f64(0.0),
                                                      expr::ParamType::Double,
                                                      "x"),
               "ensure document time context channel");

    ChannelTimeModel time_model;
    time_model.enabled = true;
    time_model.offset = 0.0;
    time_model.scale = 1.25;
    time_model.wrap = TimeWrapMode::Clamp;
    require_ok(document.set_time_model(address, time_model),
               "set document timed channel without bridge context");

    const auto context_missing = require_ok(document.describe_time_property(address),
                                            "describe timed property without context");
    require(context_missing.timed, "context-missing property should stay timed");
    require(!context_missing.bridgeable, "context-missing property should be blocked");
    require(!context_missing.status.ok(),
            "context-missing property should report a bridgeability error");
    require(!context_missing.nested_time_map.has_value(),
            "context-missing property should not export a nested time map");
    require(!context_missing.bridge_time_context_bound,
            "context-missing property should report no bridge context");
    require(context_missing.status.to_string().find(
                "requires object time context, bridge time context, or explicit durations") !=
                std::string::npos,
            "context-missing property error should mention missing time context");

    const auto manifest = document.time_property_manifest();
    require(manifest.total_channels == 1,
            "document context-missing manifest total channel count mismatch");
    require(manifest.timed_channels == 1,
            "document context-missing manifest timed channel count mismatch");
    require(manifest.bridgeable_channels == 0,
            "document context-missing manifest bridgeable channel count mismatch");
    require(manifest.blocked_channels == 1,
            "document context-missing manifest blocked channel count mismatch");
    require(!manifest.fully_bridgeable,
            "document context-missing manifest should remain blocked");

    const auto governance = document.governance_report();
    require(governance.has_blockers,
            "document context-missing governance should expose blockers");
    require(!governance.batch_ready,
            "document context-missing governance should block batch readiness");
    require(!governance.delivery_ready,
            "document context-missing governance should block delivery readiness");
    require(!governance.status.ok(),
            "document context-missing governance status should be non-ok");

    BatchRequest blocked_request;
    blocked_request.include_all_if_empty = false;
    blocked_request.validate_before_execute = true;
    blocked_request.targets = {address};
    const auto blocked_batch = document.execute_batch(blocked_request);
    require(!blocked_batch.ok(),
            "context-missing timed channel should fail document batch preflight");
    require(blocked_batch.error().to_string().find(
                "time property manifest has blocked channels") != std::string::npos,
            "context-missing batch preflight should mention blocked time properties");

    const StableId blocked_task_id = document.enqueue_batch("context-missing-batch", blocked_request);
    const auto* blocked_pending_task = document.background_queue().find_task(blocked_task_id);
    require(blocked_pending_task != nullptr,
            "context-missing queued batch should remain addressable before processing");
    require(blocked_pending_task->state == BackgroundTaskState::Pending,
            "context-missing queued batch should start pending");

    const auto blocked_process = document.process_next_batch();
    require(!blocked_process.ok(),
            "context-missing queued batch should fail during process_next_batch preflight");
    require(blocked_process.error().to_string().find(
                "time property manifest has blocked channels") != std::string::npos,
            "context-missing queued batch failure should mention blocked time properties");
    require(document.background_queue().pending_count() == 0,
            "context-missing queued batch should leave no pending tasks after rejection");

    const auto* blocked_failed_task = document.background_queue().find_task(blocked_task_id);
    require(blocked_failed_task != nullptr,
            "context-missing queued batch should remain addressable after rejection");
    require(blocked_failed_task->state == BackgroundTaskState::Failed,
            "context-missing queued batch should move into failed state after rejection");
    require(!blocked_failed_task->report.has_value(),
            "context-missing queued batch should fail before producing a batch report");
    require(blocked_failed_task->last_error.find("time property manifest has blocked channels") !=
                std::string::npos,
            "context-missing queued batch should persist the preflight failure reason");

    const auto queued_governance = document.governance_report();
    require(queued_governance.pending_background_tasks == 0,
            "context-missing governance pending task count mismatch after queued rejection");
    require(queued_governance.failed_background_tasks == 1,
            "context-missing governance failed task count mismatch after queued rejection");
    require(queued_governance.has_blockers,
            "context-missing governance should remain blocked after queued rejection");

    const auto context_resolved = require_ok(
        document.describe_time_property(address, Rational(2, 1)),
        "describe timed property with explicit duration");
    require(context_resolved.bridgeable,
            "explicit duration should make timed property bridgeable");
    require(context_resolved.status.ok(),
            "explicit duration should clear the bridgeability error");
    require(context_resolved.nested_time_map.has_value(),
            "explicit duration should export a nested time map");
    require(context_resolved.resolved_container_duration == Rational(2, 1),
            "explicit duration should become resolved container duration");
}

void assert_document_object_time_context_contract() {
    AnimationDocument document("ObjectTimeContextDocument");

    AnimationObject* object = require_ok(
        document.create_object("ObjectTimeContextObject", "animation.document.object.time.context"),
        "create object-time-context document object");
    const expr::ParameterAddress address{object->object_id, "transform", "x"};
    require_ok(document.object_model().ensure_channel(address,
                                                      f64(0.0),
                                                      expr::ParamType::Double,
                                                      "x"),
               "ensure object-time-context channel");

    ChannelTimeModel time_model;
    time_model.enabled = true;
    time_model.offset = 0.25;
    time_model.scale = 1.25;
    time_model.wrap = TimeWrapMode::Loop;
    require_ok(document.set_time_model(address, time_model),
               "set object-time-context timed channel");

    BridgeTimeContext object_time_context;
    object_time_context.container_duration = Rational(2, 1);
    object_time_context.source_duration = Rational(5, 2);
    require_ok(document.object_model().set_object_time_context(object->object_id, object_time_context),
               "set object-level time context");

    const auto* stored_object = document.object_model().find_object(object->object_id);
    require(stored_object != nullptr, "stored object should remain addressable after time context set");
    require(stored_object->time_context.has_value(),
            "stored object should retain authored object time context");
    require(stored_object->time_context->container_duration == object_time_context.container_duration,
            "stored object container duration mismatch");
    require(stored_object->time_context->source_duration == object_time_context.source_duration,
            "stored object source duration mismatch");

    const auto* audit =
        find_last_audit(document.audit_log(), object->object_id, "time_context", "update");
    require(audit != nullptr, "object time context update should emit audit");
    require(audit->after_value.find("container=2/1") != std::string::npos,
            "object time context audit should record container duration");

    const auto model_entry = require_ok(document.object_model().describe_time_property(address),
                                        "describe property through object model time context");
    require(model_entry.bridgeable, "object model time context should make timed property bridgeable");
    require(model_entry.status.ok(), "object model time context should clear blocking status");
    require(model_entry.nested_time_map.has_value(),
            "object model time context should export nested time map");
    require(model_entry.resolved_container_duration == object_time_context.container_duration,
            "object model time context should resolve container duration");
    require(model_entry.resolved_source_duration == object_time_context.source_duration,
            "object model time context should resolve source duration");

    const auto document_entry = require_ok(document.describe_time_property(address),
                                           "describe property through document object time context");
    require(document_entry.bridgeable, "document object time context should make property bridgeable");
    require(document_entry.status.ok(), "document object time context should clear blocking status");
    require(document_entry.nested_time_map.has_value(),
            "document object time context should export nested time map");
    require(document_entry.resolved_container_duration == object_time_context.container_duration,
            "document object time context should resolve container duration");
    require(document_entry.resolved_source_duration == object_time_context.source_duration,
            "document object time context should resolve source duration");
    require(!document_entry.bridge_time_context_bound,
            "object-level time context should not be reported as bridge-derived");

    const auto manifest = document.time_property_manifest();
    require(manifest.total_channels == 1, "object time context manifest total channel count mismatch");
    require(manifest.timed_channels == 1, "object time context manifest timed channel count mismatch");
    require(manifest.bridgeable_channels == 1,
            "object time context manifest bridgeable channel count mismatch");
    require(manifest.blocked_channels == 0,
            "object time context manifest blocked channel count mismatch");
    require(manifest.fully_bridgeable,
            "object time context manifest should be fully bridgeable");

    const auto governance = document.governance_report();
    require(!governance.has_blockers,
            "object time context governance should clear blockers");
    require(governance.batch_ready,
            "object time context governance should allow batch execution");
    require(governance.time_bridge_application_manifest.total_entries == 1,
            "object time context governance should expose one time bridge application entry");
    require(governance.time_bridge_application_manifest.ready_entries == 0,
            "object time context without bridge target should expose zero ready time bridges");
    require(governance.time_bridge_application_manifest.blocked_entries == 1,
            "object time context without bridge target should expose one blocked time bridge");
    require(!governance.time_bridge_application_manifest.fully_resolved,
            "object time context without bridge target should not be application-resolved");
    require(!governance.delivery_ready,
            "object time context governance should still require delivery bindings and checkpoints");

    BatchRequest request;
    request.include_all_if_empty = false;
    request.validate_before_execute = true;
    request.targets = {address};
    request.label = "object-time-context-batch";

    const auto batch = require_ok(document.execute_batch(request),
                                  "execute batch with object time context");
    require(batch.evaluated_count == 1,
            "object time context batch should evaluate exactly one target");
    require(batch.values.contains(expr::address_to_string(address)),
            "object time context batch should publish evaluated value");

    const auto json = require_ok(document.to_json(),
                                 "serialize document with object time context");
    AnimationDocument restored("RestoredObjectTimeContextDocument");
    require_ok(restored.from_json(json),
               "restore document with object time context");

    const auto restored_entry = require_ok(restored.describe_time_property(address),
                                           "describe restored property through object time context");
    require(restored_entry.bridgeable,
            "restored object time context should remain bridgeable");
    require(restored_entry.resolved_container_duration == object_time_context.container_duration,
            "restored object time context container duration mismatch");
    require(restored_entry.resolved_source_duration == object_time_context.source_duration,
            "restored object time context source duration mismatch");

    const auto* restored_object = restored.object_model().find_object(object->object_id);
    require(restored_object != nullptr, "restored object should remain addressable");
    require(restored_object->time_context.has_value(),
            "restored object should preserve authored time context");
    require(restored_object->time_context->container_duration ==
                object_time_context.container_duration,
            "restored object container duration mismatch");
    require(restored_object->time_context->source_duration == object_time_context.source_duration,
            "restored object source duration mismatch");

    require_ok(restored.object_model().clear_object_time_context(object->object_id),
               "clear restored object time context");
    const auto cleared_entry = require_ok(restored.describe_time_property(address),
                                          "describe property after clearing object time context");
    require(!cleared_entry.bridgeable,
            "clearing object time context should reintroduce bridgeability blocker");
    require(!cleared_entry.status.ok(),
            "clearing object time context should restore blocking status");
    require(cleared_entry.status.to_string().find(
                "requires object time context, bridge time context, or explicit durations") !=
                std::string::npos,
            "clearing object time context should surface the missing context error");

    AnimationObjectContract contract;
    contract.object_id = object->object_id;
    contract.name = "ObjectTimeContextObject";
    contract.type_id = "animation.document.object.time.context";
    contract.bind_to_document_defaults = false;
    contract.time_context = object_time_context;
    require_ok(restored.upsert_object_contract(std::move(contract)),
               "restore object time context through object contract");

    const auto contract_entry = require_ok(
        restored.describe_time_property(address),
        "describe property after restoring object time context through contract");
    require(contract_entry.bridgeable,
            "object contract time context should restore bridgeability");
    require(contract_entry.resolved_container_duration == object_time_context.container_duration,
            "object contract time context container duration mismatch");
}

void assert_document_bridge_time_context_expression_contract() {
    AnimationDocument document("BridgeTimeContextRuntimeDocument");
    LifecycleRoute route;
    route.timeline = node::make_internal_anchor(node::ObjectKind::Timeline,
                                                StableId::generate(),
                                                "hola.timeline.sequence");
    document.set_default_lifecycle_route(route);

    AnimationObject* object = require_ok(
        document.create_object("BridgeTimeContextObject", "animation.document.bridge.runtime"),
        "create bridge-time-context document object");
    const expr::ParameterAddress address{object->object_id, "style", "opacity"};
    require_ok(document.object_model().ensure_channel(address,
                                                      f64(0.0),
                                                      expr::ParamType::Double,
                                                      "opacity"),
               "ensure bridge-time-context channel");
    require_ok(document.object_model().set_expression(
                   address,
                   "duration + container_duration + source_duration"),
               "set bridge-time-context expression");

    ChannelTimeModel time_model;
    time_model.enabled = true;
    time_model.offset = 0.0;
    time_model.scale = 1.0;
    time_model.wrap = TimeWrapMode::Clamp;
    require_ok(document.set_time_model(address, time_model),
               "set bridge-time-context time model");

    ClipNode clip;
    clip.set_in_point(Rational());
    clip.set_out_point(Rational(3, 1));
    clip.set_speed(2.0);
    require_ok(document.attach_clip_bridge(object->object_id, clip),
               "attach bridge-time-context clip bridge");

    const auto described = require_ok(document.describe_time_property(address),
                                      "describe bridge-time-context property");
    require(described.bridge_time_context_bound,
            "bridge-time-context property should report a bridge-derived time context");
    require(described.resolved_container_duration == Rational(3, 1),
            "bridge-time-context property container duration mismatch");
    require(described.resolved_source_duration == Rational(6, 1),
            "bridge-time-context property source duration mismatch");

    const auto time_bridge_manifest = document.time_bridge_application_manifest();
    require(time_bridge_manifest.total_entries == 1,
            "bridge-time-context application manifest total entry count mismatch");
    require(time_bridge_manifest.ready_entries == 1,
            "bridge-time-context application manifest ready entry count mismatch");
    require(time_bridge_manifest.blocked_entries == 0,
            "bridge-time-context application manifest blocked entry count mismatch");
    require(time_bridge_manifest.fully_resolved,
            "bridge-time-context application manifest should be fully resolved");
    require(time_bridge_manifest.entries.front().ready,
            "bridge-time-context application entry should be ready");

    BatchRequest request;
    request.targets = {address};
    request.include_all_if_empty = false;
    request.validate_before_execute = true;
    request.options.time = 0.5;
    request.options.duration = 1.0;
    request.options.recover_on_error = false;

    const auto batch = require_ok(document.execute_batch(request),
                                  "evaluate bridge-time-context expression");
    require(batch.status.ok(), "bridge-time-context batch should succeed");
    require(std::abs(require_numeric(document.object_model(),
                                     address,
                                     "read bridge-time-context expression value") - 12.0) < 1e-6,
            "bridge-time-context expression should use resolved container/source durations");
}

void assert_document_bridge_governance_blocks_batch_contract() {
    AnimationDocument document("BridgeGovernanceBatchDocument");

    AnimationObject* object = require_ok(
        document.create_object("BridgeGovernanceObject", "animation.document.bridge.governance"),
        "create bridge-governance document object");
    const expr::ParameterAddress address{object->object_id, "transform", "x"};
    require_ok(document.object_model().ensure_channel(address,
                                                      f64(3.0),
                                                      expr::ParamType::Double,
                                                      "x"),
               "ensure bridge-governance channel");

    const auto target = node::make_internal_ref(node::ObjectKind::Timeline,
                                                StableId::generate(),
                                                {},
                                                "hola.timeline.sequence",
                                                "hola.timeline.sequence");
    require_ok(document.attach_bridge_ref(object->object_id,
                                          target,
                                          BridgeDescriptor::Kind::Generic,
                                          "Unbound Generic Bridge"),
               "attach unresolved generic bridge");

    const auto governance = document.governance_report();
    require(!governance.bridge_manifest.fully_resolved,
            "unbound generic bridge should leave bridge manifest unresolved");
    require(governance.has_blockers,
            "unbound generic bridge should surface governance blockers");
    require(!governance.batch_ready,
            "unbound generic bridge should block document batch readiness");

    BatchRequest request;
    request.targets = {address};
    request.include_all_if_empty = false;
    request.validate_before_execute = true;
    request.options.recover_on_error = false;

    const auto blocked_batch = document.execute_batch(request);
    require(!blocked_batch.ok(),
            "unresolved bridge should fail document batch preflight");
    require(blocked_batch.error().to_string().find(
                "bridge manifest is not fully resolved") != std::string::npos,
            "unresolved bridge batch preflight should mention bridge manifest");

    const StableId blocked_task_id = document.enqueue_batch("bridge-governance-batch", request);
    const auto blocked_process = document.process_next_batch();
    require(!blocked_process.ok(),
            "unresolved bridge queued batch should fail document preflight");
    require(blocked_process.error().to_string().find(
                "bridge manifest is not fully resolved") != std::string::npos,
            "unresolved bridge queued batch failure should mention bridge manifest");

    const auto* blocked_task = document.background_queue().find_task(blocked_task_id);
    require(blocked_task != nullptr,
            "unresolved bridge queued batch should remain addressable");
    require(blocked_task->state == BackgroundTaskState::Failed,
            "unresolved bridge queued batch should move into failed state");
    require(!blocked_task->report.has_value(),
            "unresolved bridge queued batch should fail before producing a report");
    require(blocked_task->last_error.find("bridge manifest is not fully resolved") !=
                std::string::npos,
            "unresolved bridge queued batch should persist bridge manifest failure");

    LifecycleRoute route;
    route.project.kind = node::ObjectKind::Project;
    route.project.object_id = StableId::generate();
    route.project.interface_name = "hola.core.project";
    route.project.external_locator = "project://bridge-governance";
    document.set_default_lifecycle_route(route);
    require_ok(document.bind_object_to_document(object->object_id, true),
               "bind bridge-governance object to document lifecycle");

    const auto resolved_governance = document.governance_report();
    require(resolved_governance.bridge_manifest.fully_resolved,
            "binding object lifecycle should resolve bridge manifest");
    require(resolved_governance.failed_background_tasks == 1,
            "bridge-governance failure should leave one failed background task");
    require(!resolved_governance.batch_ready,
            "failed background task should keep document batch readiness blocked");

    const auto failed_task_batch = document.execute_batch(request);
    require(!failed_task_batch.ok(),
            "failed background task should block subsequent document batches");
    require(failed_task_batch.error().to_string().find(
                "failed background tasks") != std::string::npos,
            "failed background task preflight should mention failed tasks");
}

void assert_document_runtime_recovery_blocks_batch_contract() {
    AnimationDocument document("RuntimeRecoveryBatchDocument");

    AnimationObject* object = require_ok(
        document.create_object("RuntimeRecoveryObject", "animation.document.runtime.recovery"),
        "create runtime-recovery document object");
    const expr::ParameterAddress address{object->object_id, "style", "opacity"};
    require_ok(document.object_model().ensure_channel(address,
                                                      f64(0.25),
                                                      expr::ParamType::Double,
                                                      "opacity"),
               "ensure runtime-recovery channel");
    require_ok(document.object_model().set_expression(address, "missing_value + 1"),
               "set runtime-recovery expression");

    EvaluationOptions options;
    options.recover_on_error = false;
    const auto failed_evaluate = document.object_model().evaluate_targets({address}, options);
    require(!failed_evaluate.ok(),
            "runtime-recovery smoke requires an initial evaluation failure");

    const auto governance = document.governance_report();
    require(governance.runtime_health.recovery_required,
            "runtime evaluation failure should require recovery");
    require(governance.has_blockers,
            "runtime evaluation failure should surface governance blockers");
    require(!governance.batch_ready,
            "runtime evaluation failure should block batch readiness");

    BatchRequest request;
    request.targets = {address};
    request.include_all_if_empty = false;
    request.validate_before_execute = true;
    request.options.recover_on_error = false;

    const auto blocked_batch = document.execute_batch(request);
    require(!blocked_batch.ok(),
            "runtime recovery requirement should fail document batch preflight");
    require(blocked_batch.error().to_string().find(
                "runtime requires recovery before batch execution") != std::string::npos,
            "runtime recovery batch preflight should mention recovery requirement");

    const StableId blocked_task_id = document.enqueue_batch("runtime-recovery-batch", request);
    const auto blocked_process = document.process_next_batch();
    require(!blocked_process.ok(),
            "runtime recovery requirement should fail queued batch preflight");
    require(blocked_process.error().to_string().find(
                "runtime requires recovery before batch execution") != std::string::npos,
            "runtime recovery queued batch failure should mention recovery requirement");

    const auto* blocked_task = document.background_queue().find_task(blocked_task_id);
    require(blocked_task != nullptr,
            "runtime recovery queued batch should remain addressable");
    require(blocked_task->state == BackgroundTaskState::Failed,
            "runtime recovery queued batch should move into failed state");
    require(!blocked_task->report.has_value(),
            "runtime recovery queued batch should fail before producing a report");
    require(blocked_task->last_error.find(
                "runtime requires recovery before batch execution") != std::string::npos,
            "runtime recovery queued batch should persist recovery failure");
}

void assert_object_model_core() {
    ObjectModel model;

    const StableId object_id = StableId::generate();
    model.create_object("SmokeObject", "animation.smoke", object_id);

    const expr::ParameterAddress address_x{object_id, "transform", "x"};
    const expr::ParameterAddress address_y{object_id, "transform", "y"};
    const expr::ParameterAddress address_opacity{object_id, "style", "opacity"};

    require_ok(model.ensure_channel(address_x, f64(0.0), expr::ParamType::Double, "x"),
               "ensure x channel");
    require_ok(model.ensure_channel(address_y, f64(3.0), expr::ParamType::Double, "y"),
               "ensure y channel");
    require_ok(model.ensure_channel(address_opacity, f64(0.25), expr::ParamType::Double, "opacity"),
               "ensure opacity channel");

    AnimCurve x_curve("x");
    x_curve.add_point(CurvePoint{0.0, 0.0});
    x_curve.add_point(CurvePoint{1.0, 10.0});
    require_ok(model.set_curve(address_x, std::move(x_curve)), "set x curve");
    require_ok(model.set_expression(address_y, "x * 2"), "set y expression");

    EvaluationOptions eval;
    eval.time = 0.5;
    eval.frame = 12.0;
    eval.fps = 24.0;
    eval.duration = 1.0;
    require_ok(model.evaluate(eval), "evaluate model at t=0.5");

    require(std::abs(require_numeric(model, address_x, "read x") - 5.0) < 1e-6,
            "x curve evaluation mismatch");
    require(std::abs(require_numeric(model, address_y, "read y") - 10.0) < 1e-6,
            "y expression evaluation mismatch");
    require(std::abs(require_numeric(model, address_opacity, "read opacity") - 0.25) < 1e-6,
            "opacity static value mismatch");

    const StableId version_id =
        require_ok(model.create_version_snapshot("baseline"), "create version snapshot");

    require_ok(model.set_static_value(address_opacity, f64(0.8)), "set static opacity");
    require(std::abs(require_numeric(model, address_opacity, "read changed opacity") - 0.8) < 1e-6,
            "static opacity update mismatch");

    require_ok(model.restore_version_snapshot(version_id), "restore version snapshot");
    const auto* restored_after_version = model.find_object(object_id);
    require(restored_after_version != nullptr,
            "version restore must preserve object lookup by stable id");
    require(std::abs(require_numeric(model, address_opacity, "read restored opacity") - 0.25) < 1e-6,
            "version restore did not recover opacity");

    const StableId recovery_id =
        require_ok(model.create_recovery_point("baseline"), "create recovery point");
    require_ok(model.set_static_value(address_opacity, f64(0.9)), "set static opacity again");
    require_ok(model.restore_recovery_point(recovery_id), "restore recovery point");
    const auto* restored_after_recovery = model.find_object(object_id);
    require(restored_after_recovery != nullptr,
            "recovery point restore must preserve object lookup by stable id");
    require(std::abs(require_numeric(model, address_opacity, "read recovered opacity") - 0.25) < 1e-6,
            "recovery point restore did not recover opacity");

    node::ObjectRef target = node::make_internal_ref(node::ObjectKind::Project,
                                                     StableId::generate(),
                                                     {},
                                                     "hola.core.project",
                                                     "hola.core.project");
    require_ok(model.attach_bridge(object_id,
                                   bridge_from_object_ref(std::move(target),
                                                          BridgeDescriptor::Kind::Project,
                                                          "Project Bridge")),
               "attach bridge");
    auto targets = require_ok(model.bridge_targets(object_id), "read bridge targets");
    require(targets.size() == 1, "bridge target count mismatch");
    auto bridged_objects = model.find_bridged_objects(targets.front());
    require(contains_object(bridged_objects, object_id), "bridged object lookup mismatch");

    BatchRequest request;
    request.label = "smoke-batch";
    request.options.time = 1.0;
    request.options.frame = 24.0;
    request.options.fps = 24.0;
    request.options.duration = 1.0;
    request.targets = {address_x, address_y};

    BackgroundQueue queue;
    const StableId task_id = queue.enqueue_batch(model, "batch-1", request);
    require_ok(queue.process_next(model), "process background batch");
    const auto* task = queue.find_task(task_id);
    require(task != nullptr, "background task missing");
    require(task->state == BackgroundTaskState::Completed, "background task not completed");
    require(task->report.has_value(), "background task missing report");
    require(task->report->status.ok(), "background batch report failed");
    require(task->report->evaluated_count == 2, "background batch evaluated count mismatch");

    const auto x_value = task->report->values.find(expr::address_to_string(address_x));
    const auto y_value = task->report->values.find(expr::address_to_string(address_y));
    require(x_value != task->report->values.end(), "batch report missing x value");
    require(y_value != task->report->values.end(), "batch report missing y value");
    require(std::abs(require_numeric(model, address_x, "read batch x") - 10.0) < 1e-6,
            "batch x value mismatch");
    require(std::abs(require_numeric(model, address_y, "read batch y") - 20.0) < 1e-6,
            "batch y value mismatch");

    require_ok(model.set_expression_enabled(address_y, false), "disable y expression");
    require(std::abs(require_numeric(model, address_y, "read disabled y") - 3.0) < 1e-6,
            "disabling expression should restore fallback");

    require_ok(model.recover_channel(address_y), "recover disabled y channel");
    require(model.last_recovery_count() == 0,
            "recover_channel should not count a disabled binding as recovered");
    require(std::abs(require_numeric(model, address_y, "read recovered disabled y") - 3.0) < 1e-6,
            "recovering a disabled expression should preserve fallback");

    require_ok(model.recover_object(object_id), "recover object with disabled expression");
    require(model.last_recovery_count() == 0,
            "recover_object should not count disabled expression bindings as recovered");

    require_ok(model.recover_all(), "recover all with disabled expression");
    require(model.last_recovery_count() == 0,
            "recover_all should not count disabled expression bindings as recovered");

    auto invalid_expr = model.set_expression(address_y, "x +");
    require(!invalid_expr.ok(), "invalid expression should fail compilation");
    require_ok(model.recover_channel(address_y), "recover y channel");
    require(std::abs(require_numeric(model, address_y, "read recovered y") - 3.0) < 1e-6,
            "recover channel did not restore fallback");
}

void assert_targeted_batch_scopes_runtime_evaluation() {
    ObjectModel model;

    auto& object = model.create_object("ScopedBatchObject", "animation.batch.targeted");
    const expr::ParameterAddress driver{object.object_id, "transform", "driver"};
    const expr::ParameterAddress helper{object.object_id, "transform", "helper"};
    const expr::ParameterAddress output{object.object_id, "transform", "output"};
    const expr::ParameterAddress unrelated{object.object_id, "style", "broken"};

    require_ok(model.ensure_channel(driver, f64(4.0), expr::ParamType::Double, "driver"),
               "ensure targeted batch driver");
    require_ok(model.ensure_channel(helper, f64(0.0), expr::ParamType::Double, "helper"),
               "ensure targeted batch helper");
    require_ok(model.ensure_channel(output, f64(0.0), expr::ParamType::Double, "output"),
               "ensure targeted batch output");
    require_ok(model.ensure_channel(unrelated, f64(1.0), expr::ParamType::Double, "broken"),
               "ensure targeted batch unrelated");

    require_ok(model.set_expression(helper, "driver * 2"),
               "set targeted batch helper expression");
    require_ok(model.set_expression(output, "helper + 1"),
               "set targeted batch output expression");
    require_ok(model.set_expression(unrelated, "missing_value + 1"),
               "set targeted batch unrelated expression");
    require_ok(model.set_channel_recoverable(unrelated, false),
               "mark unrelated targeted batch binding non-recoverable");

    EvaluationOptions poisoned_options;
    poisoned_options.recover_on_error = false;
    const auto poisoned_eval = model.evaluate(poisoned_options);
    require(!poisoned_eval.ok(),
            "unrelated targeted batch binding should be able to enter failed runtime state");

    BatchRequest request;
    request.label = "scoped-batch";
    request.include_all_if_empty = false;
    request.targets = {output};

    BackgroundQueue queue;
    const StableId task_id = queue.enqueue_batch(model, "scoped-batch", request);
    require_ok(queue.process_next(model),
               "process targeted batch without unrelated runtime failures");

    const auto* task = queue.find_task(task_id);
    require(task != nullptr, "targeted batch task missing");
    require(task->state == BackgroundTaskState::Completed,
            "targeted batch task should complete successfully");
    require(task->report.has_value(), "targeted batch report missing");
    require(task->report->status.ok(), "targeted batch report should stay successful");
    require(task->report->evaluated_count == 1,
            "targeted batch should only report the requested output");
    require(task->report->values.size() == 1,
            "targeted batch should only serialize the requested output value");
    require(task->report->values.contains(expr::address_to_string(output)),
            "targeted batch output value missing from report");
    require(task->report->recovered_count == 0,
            "targeted batch should not recover unrelated broken bindings");

    require(std::abs(require_numeric(model, driver, "read targeted batch driver") - 4.0) < 1e-6,
            "targeted batch driver value mismatch");
    require(std::abs(require_numeric(model, helper, "read targeted batch helper") - 8.0) < 1e-6,
            "targeted batch should evaluate expression dependencies");
    require(std::abs(require_numeric(model, output, "read targeted batch output") - 9.0) < 1e-6,
            "targeted batch output value mismatch");

    const auto unrelated_snapshot =
        require_ok(model.runtime().snapshot(unrelated), "snapshot unrelated targeted batch binding");
    require(unrelated_snapshot.last_status.ok(),
            "unrelated targeted batch binding should remain unevaluated");
    require(!unrelated_snapshot.needs_recovery,
            "unrelated targeted batch binding should not be marked for recovery");
    require(unrelated_snapshot.recovery_count == 0,
            "unrelated targeted batch binding should not be recovered");
    require(model.last_recovery_count() == 0,
            "targeted batch should not report unrelated recoveries");
}

void assert_duplicate_batch_targets_are_normalized() {
    ObjectModel model;

    auto& object = model.create_object("DuplicateBatchObject", "animation.batch.deduped");
    const expr::ParameterAddress driver{object.object_id, "transform", "driver"};
    const expr::ParameterAddress helper{object.object_id, "transform", "helper"};
    const expr::ParameterAddress output{object.object_id, "transform", "output"};

    require_ok(model.ensure_channel(driver, f64(3.0), expr::ParamType::Double, "driver"),
               "ensure duplicate batch driver");
    require_ok(model.ensure_channel(helper, f64(0.0), expr::ParamType::Double, "helper"),
               "ensure duplicate batch helper");
    require_ok(model.ensure_channel(output, f64(0.0), expr::ParamType::Double, "output"),
               "ensure duplicate batch output");
    require_ok(model.set_expression(helper, "driver * 2"),
               "set duplicate batch helper expression");
    require_ok(model.set_expression(output, "helper + 1"),
               "set duplicate batch output expression");

    BatchRequest request;
    request.label = "dedupe-batch";
    request.include_all_if_empty = false;
    request.targets = {output, output, helper, output};

    BackgroundQueue queue;
    const StableId task_id = queue.enqueue_batch(model, "dedupe-batch", request);
    const auto* pending_task = queue.find_task(task_id);
    require(pending_task != nullptr, "duplicate batch pending task missing");
    require(pending_task->request.targets.size() == 2,
            "duplicate batch should normalize queued targets");
    require(expr::address_to_string(pending_task->request.targets[0]) == expr::address_to_string(output),
            "duplicate batch should preserve first output target");
    require(expr::address_to_string(pending_task->request.targets[1]) == expr::address_to_string(helper),
            "duplicate batch should preserve first helper target");
    require(pending_task->total_targets == 2,
            "duplicate batch should normalize queued total_targets");

    require_ok(queue.process_next(model), "process duplicate batch request");

    const auto* task = queue.find_task(task_id);
    require(task != nullptr, "duplicate batch task missing after processing");
    require(task->state == BackgroundTaskState::Completed,
            "duplicate batch task should complete successfully");
    require(task->report.has_value(), "duplicate batch report missing");
    require(task->report->status.ok(), "duplicate batch report should stay successful");
    require(task->report->targets.size() == 2,
            "duplicate batch report should use normalized target list");
    require(expr::address_to_string(task->report->targets[0]) == expr::address_to_string(output),
            "duplicate batch report should preserve first output target");
    require(expr::address_to_string(task->report->targets[1]) == expr::address_to_string(helper),
            "duplicate batch report should preserve first helper target");
    require(task->report->evaluated_count == 2,
            "duplicate batch evaluated_count should use normalized targets");
    require(task->report->values.size() == 2,
            "duplicate batch values should only contain normalized targets");
    require(task->report->values.contains(expr::address_to_string(output)),
            "duplicate batch output value missing from report");
    require(task->report->values.contains(expr::address_to_string(helper)),
            "duplicate batch helper value missing from report");
    require(task->processed_targets == 2,
            "duplicate batch processed_targets should use normalized targets");
    require(task->total_targets == 2,
            "duplicate batch total_targets should use normalized targets");

    require(std::abs(require_numeric(model, helper, "read duplicate batch helper") - 6.0) < 1e-6,
            "duplicate batch helper value mismatch");
    require(std::abs(require_numeric(model, output, "read duplicate batch output") - 7.0) < 1e-6,
            "duplicate batch output value mismatch");
}

void assert_background_queue_roundtrip_backfills_legacy_batch_counts() {
    ObjectModel model;

    auto& object = model.create_object("LegacyQueueObject", "animation.batch.legacy");
    const expr::ParameterAddress driver{object.object_id, "transform", "driver"};
    const expr::ParameterAddress helper{object.object_id, "transform", "helper"};
    const expr::ParameterAddress output{object.object_id, "transform", "output"};

    require_ok(model.ensure_channel(driver, f64(2.0), expr::ParamType::Double, "driver"),
               "ensure legacy queue driver");
    require_ok(model.ensure_channel(helper, f64(0.0), expr::ParamType::Double, "helper"),
               "ensure legacy queue helper");
    require_ok(model.ensure_channel(output, f64(0.0), expr::ParamType::Double, "output"),
               "ensure legacy queue output");
    require_ok(model.set_expression(helper, "driver * 2"),
               "set legacy queue helper expression");
    require_ok(model.set_expression(output, "helper + 1"),
               "set legacy queue output expression");

    BatchRequest completed_request;
    completed_request.label = "legacy.completed";
    completed_request.include_all_if_empty = false;
    completed_request.targets = {output, helper};

    BackgroundQueue queue;
    const StableId completed_task_id =
        queue.enqueue_batch(model, "legacy-completed-task", completed_request);
    require_ok(queue.process_next(model), "process completed legacy queue task");

    BatchRequest pending_request;
    pending_request.label = "legacy.pending";
    pending_request.include_all_if_empty = false;
    pending_request.targets = {output, helper};
    const StableId pending_task_id =
        queue.enqueue_batch(model, "legacy-pending-task", pending_request);

    const std::string normalized_targets =
        targets_json(std::vector<expr::ParameterAddress>{output, helper});
    const std::string legacy_targets =
        targets_json(std::vector<expr::ParameterAddress>{output, output, helper, output});

    auto legacy_json = require_ok(queue.to_json(), "serialize legacy background queue fixture");
    replace_nth_occurrence(legacy_json,
                           normalized_targets,
                           legacy_targets,
                           3,
                           "legacy queue report targets not found in serialized JSON");
    replace_nth_occurrence(legacy_json,
                           normalized_targets,
                           legacy_targets,
                           2,
                           "legacy queue completed request targets not found in serialized JSON");
    replace_nth_occurrence(legacy_json,
                           normalized_targets,
                           legacy_targets,
                           1,
                           "legacy queue pending request targets not found in serialized JSON");
    replace_nth_occurrence(legacy_json,
                           "\"total_targets\":2",
                           "\"total_targets\":4",
                           2,
                           "legacy queue completed total_targets not found in serialized JSON");
    replace_nth_occurrence(legacy_json,
                           "\"total_targets\":2",
                           "\"total_targets\":4",
                           1,
                           "legacy queue pending total_targets not found in serialized JSON");
    replace_nth_occurrence(legacy_json,
                           "\"processed_targets\":2",
                           "\"processed_targets\":4",
                           1,
                           "legacy queue processed_targets not found in serialized JSON");
    replace_nth_occurrence(legacy_json,
                           "\"evaluated_count\":2",
                           "\"evaluated_count\":4",
                           1,
                           "legacy queue evaluated_count not found in serialized JSON");

    BackgroundQueue restored;
    require_ok(restored.from_json(legacy_json), "restore legacy background queue payload");

    const auto* restored_pending = restored.find_task(pending_task_id);
    require(restored_pending != nullptr, "restored legacy pending task missing");
    require(restored_pending->request.targets.size() == 2,
            "restored legacy pending task should normalize request targets");
    require(expr::address_to_string(restored_pending->request.targets[0]) ==
                expr::address_to_string(output),
            "restored legacy pending task should preserve first output target");
    require(expr::address_to_string(restored_pending->request.targets[1]) ==
                expr::address_to_string(helper),
            "restored legacy pending task should preserve first helper target");
    require(restored_pending->total_targets == 2,
            "restored legacy pending task should backfill total_targets");

    const auto* restored_completed = restored.find_task(completed_task_id);
    require(restored_completed != nullptr, "restored legacy completed task missing");
    require(restored_completed->request.targets.size() == 2,
            "restored legacy completed task should normalize request targets");
    require(restored_completed->report.has_value(),
            "restored legacy completed task should preserve report payload");
    require(restored_completed->report->targets.size() == 2,
            "restored legacy completed task should normalize report targets");
    require(expr::address_to_string(restored_completed->report->targets[0]) ==
                expr::address_to_string(output),
            "restored legacy completed report should preserve first output target");
    require(expr::address_to_string(restored_completed->report->targets[1]) ==
                expr::address_to_string(helper),
            "restored legacy completed report should preserve first helper target");
    require(restored_completed->report->evaluated_count == 2,
            "restored legacy completed report should backfill evaluated_count");
    require(restored_completed->processed_targets == 2,
            "restored legacy completed task should backfill processed_targets");
    require(restored_completed->total_targets == 2,
            "restored legacy completed task should backfill total_targets");
}

void assert_batch_execution_writes_audit_trail() {
    ObjectModel model;

    auto& object = model.create_object("AuditedBatchObject", "animation.batch.audit");
    const expr::ParameterAddress driver{object.object_id, "transform", "driver"};
    const expr::ParameterAddress output{object.object_id, "transform", "output"};

    require_ok(model.ensure_channel(driver, f64(3.0), expr::ParamType::Double, "driver"),
               "ensure audited batch driver");
    require_ok(model.ensure_channel(output, f64(0.0), expr::ParamType::Double, "output"),
               "ensure audited batch output");
    require_ok(model.set_expression(output, "driver + 4"),
               "set audited batch output expression");

    BatchRequest request;
    request.label = "audit.direct";
    request.actor = "audit-smoke";
    request.include_all_if_empty = false;
    request.targets = {output};

    BatchProcessor processor;
    auto direct_report = require_ok(processor.execute(model, request),
                                    "execute audited direct batch");
    require(direct_report.ok(), "audited direct batch should succeed");

    const auto* direct_audit =
        find_last_audit(model.audit_log(), {}, "batch", "batch_execute");
    require(direct_audit != nullptr, "direct batch should emit an audit record");
    require(direct_audit->before_value == "audit.direct",
            "direct batch audit should retain request label");
    require(direct_audit->actor == "audit-smoke",
            "direct batch audit should retain request actor");
    require(direct_audit->detail.find("targets=1") != std::string::npos,
            "direct batch audit should include target count");
    require(direct_audit->detail.find("evaluated=1") != std::string::npos,
            "direct batch audit should include evaluated count");

    BackgroundQueue queue;
    const StableId task_id = queue.enqueue_batch(model, "audit-background", request);
    const auto* enqueue_audit =
        find_last_audit(model.audit_log(), task_id, "background_batch", "background_batch_enqueued");
    require(enqueue_audit != nullptr, "background enqueue should emit an audit record");
    require(enqueue_audit->after_value == "audit-background",
            "background enqueue audit should retain task name");

    require_ok(queue.process_next(model), "process audited background batch");
    const auto* complete_audit =
        find_last_audit(model.audit_log(), task_id, "background_batch", "background_batch_completed");
    require(complete_audit != nullptr, "background completion should emit an audit record");
    require(complete_audit->actor == "audit-smoke",
            "background completion audit should retain request actor");
    require(complete_audit->detail.find("evaluated=1") != std::string::npos,
            "background completion audit should include evaluated count");

    const StableId failed_task_id = queue.enqueue_batch(model, "audit-background-failed", request);
    queue.fail_next(model, Status::failed_precondition("audit forced failure", "animation.test"));
    const auto* failed_task = queue.find_task(failed_task_id);
    require(failed_task != nullptr, "failed audited background task should remain addressable");
    require(failed_task->state == BackgroundTaskState::Failed,
            "failed audited background task should move into failed state");
    require(failed_task->last_error.find("audit forced failure") != std::string::npos,
            "failed audited background task should retain failure reason");

    const auto* failed_audit =
        find_last_audit(model.audit_log(), failed_task_id, "background_batch", "background_batch_failed");
    require(failed_audit != nullptr, "background failure should emit an audit record");
    require(failed_audit->actor == "audit-smoke",
            "background failure audit should retain request actor");
    require(failed_audit->after_value.find("audit forced failure") != std::string::npos,
            "background failure audit should retain failure reason");
    require(failed_audit->detail.find("before execution") != std::string::npos,
            "background failure audit should describe pre-execution failure");
}

void assert_placeholder_formalization() {
    ObjectModel model;

    const StableId object_id = StableId::generate();
    const expr::ParameterAddress address{object_id, "transform", "x"};

    require_ok(model.ensure_channel(address, f64(2.0), expr::ParamType::Double, "x"),
               "ensure placeholder-backed channel");

    const auto initial_report = model.validate();
    require(initial_report.has_errors(),
            "placeholder-backed object should block validation-sensitive workflows");
    require(contains_issue_fragment(initial_report, "placeholder"),
            "placeholder-backed object should emit a placeholder validation issue");

    auto& formalized = model.create_object("FormalizedObject", "animation.formalized", object_id);
    require(formalized.name == "FormalizedObject",
            "formalized placeholder should adopt the requested object name");
    require(formalized.type_id == "animation.formalized",
            "formalized placeholder should adopt the requested object type");
    require(formalized.channels.size() == 1,
            "formalizing a placeholder should preserve existing channels");

    const auto formalized_report = model.validate();
    require(!contains_issue_fragment(formalized_report, "placeholder"),
            "formalized object should clear placeholder validation issues");
}

void assert_formal_object_version_governance() {
    ObjectModel model;

    auto& object = model.create_object("GovernedObject", "animation.governed");
    require(object.version.is_valid(),
            "newly created formal object should have a valid working version");
    require(object.version.lineage_id == object.lineage_id,
            "newly created formal object should align working version lineage");
    require(object.version.schema_version == object.schema_version,
            "newly created formal object should align working version schema");

    const expr::ParameterAddress address{object.object_id, "transform", "x"};
    require_ok(model.ensure_channel(address, f64(1.0), expr::ParamType::Double, "x"),
               "ensure governed channel");

    const auto valid_report = model.validate();
    require(!contains_issue_fragment(valid_report, "working version"),
            "valid governed object should not emit working version issues");

    auto* governed = model.find_object(object.object_id);
    require(governed != nullptr, "governed object should remain addressable");
    require(!governed->archived_versions.empty(),
            "governed object mutation should archive the previous working version");

    governed->version.lineage_id = StableId::generate();
    const auto invalid_report = model.validate();
    require(invalid_report.has_errors(),
            "corrupted working version lineage should fail validation");
    require(contains_issue_fragment(invalid_report, "working version must remain in object lineage"),
            "corrupted working version lineage should emit a governance issue");
}

void assert_bridge_audit_tracks_updated_binding() {
    ObjectModel model;

    auto& object = model.create_object("BridgeGovernedObject", "animation.governed");

    const auto primary_target = node::make_internal_ref(node::ObjectKind::Project,
                                                        StableId::generate(),
                                                        {},
                                                        "hola.core.project",
                                                        "hola.core.project");
    const auto secondary_target = node::make_internal_ref(node::ObjectKind::Timeline,
                                                          StableId::generate(),
                                                          {},
                                                          "hola.timeline.sequence",
                                                          "hola.timeline.sequence");

    require_ok(model.attach_bridge(
                   object.object_id,
                   bridge_from_object_ref(primary_target,
                                          BridgeDescriptor::Kind::Project,
                                          "Primary Bridge")),
               "attach primary bridge");
    require_ok(model.attach_bridge(
                   object.object_id,
                   bridge_from_object_ref(secondary_target,
                                          BridgeDescriptor::Kind::TimelineNode,
                                          "Secondary Bridge")),
               "attach secondary bridge");

    auto updated_bridge =
        bridge_from_object_ref(primary_target, BridgeDescriptor::Kind::Project, "Updated Primary Bridge");
    updated_bridge.metadata.emplace("binding", "updated");
    require_ok(model.attach_bridge(object.object_id, std::move(updated_bridge)),
               "update primary bridge");

    auto targets = require_ok(model.bridge_targets(object.object_id), "read updated bridge targets");
    require(targets.size() == 2, "updating an existing bridge should not duplicate entries");

    const auto* audit =
        find_last_audit(model.audit_log(), object.object_id, "bridge", "attach");
    require(audit != nullptr, "bridge update should emit an audit record");
    require(audit->after_value == "Updated Primary Bridge",
            "bridge update audit should describe the updated bridge binding");
    require(audit->detail.find("updated core bridge binding") != std::string::npos,
            "bridge update audit should mark the mutation as an update");
}

void assert_bridge_ownership_governance() {
    ObjectModel model;

    auto& object = model.create_object("BridgeOwnership", "animation.governed");
    const auto target = node::make_internal_ref(node::ObjectKind::Project,
                                                StableId::generate(),
                                                {},
                                                "hola.core.project",
                                                "hola.core.project");

    require_ok(model.attach_bridge(
                   object.object_id,
                   bridge_from_object_ref(target,
                                          BridgeDescriptor::Kind::Project,
                                          "Owned Bridge")),
               "attach owned bridge");

    auto* stored = model.find_object(object.object_id);
    require(stored != nullptr, "bridge ownership object should remain available");
    require(stored->bridges.size() == 1, "bridge ownership smoke requires a single bridge");

    stored->bridges.front().object_id = StableId::generate();
    const auto mismatched_report = model.validate();
    require(contains_issue_fragment(mismatched_report,
                                    "bridge owner does not match containing animation object"),
            "bridge owner mismatch should fail governance validation");

    const auto json = require_ok(model.to_json(), "serialize object model for bridge ownership");
    const auto bridge_display_name_pos = json.find("\"display_name\":\"Owned Bridge\"");
    require(bridge_display_name_pos != std::string::npos,
            "legacy bridge ownership smoke requires bridge display name in JSON payload");
    const auto bridge_owner_key_pos = json.rfind("\"object_id\":\"", bridge_display_name_pos);
    require(bridge_owner_key_pos != std::string::npos,
            "legacy bridge ownership smoke requires serialized bridge owner");
    const auto bridge_owner_value_start =
        bridge_owner_key_pos + std::string("\"object_id\":\"").size();
    const auto bridge_owner_value_end = json.find('"', bridge_owner_value_start);
    require(bridge_owner_value_end != std::string::npos,
            "legacy bridge ownership smoke requires serialized bridge owner terminator");

    std::string legacy_json = json;
    legacy_json.replace(bridge_owner_key_pos,
                        bridge_owner_value_end - bridge_owner_key_pos + 1,
                        "\"object_id\":null");

    ObjectModel restored;
    require_ok(restored.from_json(legacy_json), "load legacy bridge ownership payload");
    const auto* restored_object = restored.find_object(object.object_id);
    require(restored_object != nullptr,
            "legacy bridge ownership payload should restore the original object");
    require(restored_object->bridges.size() == 1,
            "legacy bridge ownership payload should restore the bridge");
    require(restored_object->bridges.front().object_id == object.object_id,
            "legacy bridge ownership payload should backfill bridge ownership");

    const auto restored_report = restored.validate();
    require(!contains_issue_fragment(restored_report,
                                     "bridge owner does not match containing animation object"),
            "legacy bridge ownership payload should validate after ownership backfill");
}

void assert_channel_ownership_governance() {
    ObjectModel model;

    auto& object = model.create_object("ChannelOwnership", "animation.governed");
    const expr::ParameterAddress opacity_address{object.object_id, "style", "opacity"};
    require_ok(model.ensure_channel(opacity_address, f64(0.5), expr::ParamType::Double, "opacity"),
               "ensure owned opacity channel");

    auto* stored = model.find_object(object.object_id);
    require(stored != nullptr, "channel ownership object should remain available");
    const auto channel_it = stored->channels.find("style:opacity");
    require(channel_it != stored->channels.end(),
            "channel ownership smoke requires stored opacity channel");

    channel_it->second.address.owner_id = StableId::generate();
    const auto mismatched_report = model.validate();
    require(contains_issue_fragment(mismatched_report,
                                    "channel owner id does not match object id"),
            "channel owner mismatch should fail governance validation");

    const auto json = require_ok(model.to_json(), "serialize object model for channel ownership");
    const auto parameter_pos = json.find("\"parameter\":\"opacity\"");
    require(parameter_pos != std::string::npos,
            "legacy channel ownership smoke requires opacity parameter in JSON payload");
    const auto owner_key_pos = json.rfind("\"owner_id\":\"", parameter_pos);
    require(owner_key_pos != std::string::npos,
            "legacy channel ownership smoke requires serialized channel owner");
    const auto owner_value_start = owner_key_pos + std::string("\"owner_id\":\"").size();
    const auto owner_value_end = json.find('"', owner_value_start);
    require(owner_value_end != std::string::npos,
            "legacy channel ownership smoke requires serialized channel owner terminator");

    std::string legacy_json = json;
    legacy_json.replace(owner_key_pos,
                        owner_value_end - owner_key_pos + 1,
                        "\"owner_id\":null");

    ObjectModel restored;
    require_ok(restored.from_json(legacy_json), "load legacy channel ownership payload");
    const auto* restored_object = restored.find_object(object.object_id);
    require(restored_object != nullptr,
            "legacy channel ownership payload should restore the original object");
    const auto restored_channel_it = restored_object->channels.find("style:opacity");
    require(restored_channel_it != restored_object->channels.end(),
            "legacy channel ownership payload should restore the opacity channel");
    require(restored_channel_it->second.address.owner_id == object.object_id,
            "legacy channel ownership payload should backfill channel ownership");

    const auto restored_report = restored.validate();
    require(!contains_issue_fragment(restored_report,
                                     "channel owner id does not match object id"),
            "legacy channel ownership payload should validate after ownership backfill");
}

} // namespace

int main() {
    assert_time_model_bridge_contract();
    assert_time_property_manifest_contract();
    assert_object_model_bridge_time_context_contract();
    assert_nested_time_map_ingress_contract();
    assert_document_nested_time_map_ingress_contract();
    assert_document_time_property_requires_context_contract();
    assert_document_object_time_context_contract();
    assert_document_bridge_time_context_expression_contract();
    assert_document_bridge_governance_blocks_batch_contract();
    assert_document_runtime_recovery_blocks_batch_contract();
    assert_object_model_core();
    assert_targeted_batch_scopes_runtime_evaluation();
    assert_duplicate_batch_targets_are_normalized();
    assert_background_queue_roundtrip_backfills_legacy_batch_counts();
    assert_batch_execution_writes_audit_trail();
    assert_placeholder_formalization();
    assert_formal_object_version_governance();
    assert_bridge_audit_tracks_updated_binding();
    assert_bridge_ownership_governance();
    assert_channel_ownership_governance();
    return 0;
}
