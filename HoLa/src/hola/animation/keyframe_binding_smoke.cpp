#include "hola/animation/document.h"
#include "hola/animation/keyframe.h"
#include "hola/timeline/sequence.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <variant>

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

const TimePropertyBridgeEntry* find_time_property_entry(const TimePropertyManifest& manifest,
                                                        const expr::ParameterAddress& address) {
    const auto it = std::find_if(
        manifest.channels.begin(),
        manifest.channels.end(),
        [&](const TimePropertyBridgeEntry& entry) {
            return entry.address == address;
        });
    return it == manifest.channels.end() ? nullptr : &(*it);
}

f64 require_key_value_double(const KeyValue& value, const std::string& message) {
    if (const auto* scalar = std::get_if<f64>(&value)) {
        return *scalar;
    }
    fail(message + ": expected f64 value");
}

i32 require_key_value_i32(const KeyValue& value, const std::string& message) {
    if (const auto* scalar = std::get_if<i32>(&value)) {
        return *scalar;
    }
    fail(message + ": expected i32 value");
}

bool require_key_value_bool(const KeyValue& value, const std::string& message) {
    if (const auto* flag = std::get_if<bool>(&value)) {
        return *flag;
    }
    fail(message + ": expected bool value");
}

std::string require_key_value_string(const KeyValue& value, const std::string& message) {
    if (const auto* text = std::get_if<std::string>(&value)) {
        return *text;
    }
    fail(message + ": expected string value");
}

template <size_t N>
std::array<f32, N> require_key_value_array(const KeyValue& value, const std::string& message) {
    if (const auto* vector = std::get_if<std::array<f32, N>>(&value)) {
        return *vector;
    }
    fail(message + ": expected vector value");
}

void assert_keyframe_track_happy_path() {
    KeyframeTrack track("opacity");

    Keyframe end_keyframe;
    end_keyframe.time = Rational(1, 1);
    end_keyframe.value = 1.0f;
    end_keyframe.interp = InterpMode::Linear;

    Keyframe start_keyframe;
    start_keyframe.time = Rational(0, 1);
    start_keyframe.value = 0.0f;
    start_keyframe.interp = InterpMode::Linear;

    require(track.add_keyframe(end_keyframe) == 0, "end keyframe insertion index mismatch");
    require(track.add_keyframe(start_keyframe) == 0, "start keyframe should sort to the front");
    require(track.keyframe_count() == 2, "keyframe count mismatch");
    require(std::abs(track.first_time().to_double() - 0.0) < 1e-9, "first keyframe time mismatch");
    require(std::abs(track.last_time().to_double() - 1.0) < 1e-9, "last keyframe time mismatch");
    require(std::abs(track.evaluate_float(Rational(1, 2)) - 0.5f) < 1e-6f,
            "keyframe interpolation mismatch");
}

void assert_keyframe_track_extended_types_and_loops() {
    KeyframeTrack double_track("blur");
    Keyframe double_start;
    double_start.time = Rational(0, 1);
    double_start.value = f64(0.0);
    double_start.interp = InterpMode::Linear;

    Keyframe double_end;
    double_end.time = Rational(2, 1);
    double_end.value = f64(8.0);
    double_end.interp = InterpMode::Linear;

    require(double_track.add_keyframe(double_start) == 0, "double start insertion mismatch");
    require(double_track.add_keyframe(double_end) == 1, "double end insertion mismatch");
    require(std::abs(double_track.evaluate_double(Rational(1, 1)) - 4.0) < 1e-9,
            "double interpolation mismatch");
    require(std::abs(require_key_value_double(double_track.evaluate(Rational(1, 1)),
                                              "evaluate double track") -
                         4.0) < 1e-9,
            "double KeyValue interpolation mismatch");

    KeyframeTrack int_track("count");
    Keyframe int_start;
    int_start.time = Rational(0, 1);
    int_start.value = i32(0);
    int_start.interp = InterpMode::Linear;

    Keyframe int_end;
    int_end.time = Rational(4, 1);
    int_end.value = i32(8);
    int_end.interp = InterpMode::Linear;

    require(int_track.add_keyframe(int_start) == 0, "int start insertion mismatch");
    require(int_track.add_keyframe(int_end) == 1, "int end insertion mismatch");
    require(require_key_value_i32(int_track.evaluate(Rational(2, 1)), "evaluate int track") == 4,
            "int interpolation mismatch");

    KeyframeTrack color_track("color");
    Keyframe color_start;
    color_start.time = Rational(0, 1);
    color_start.value = std::array<f32, 4>{0.0f, 0.25f, 0.5f, 1.0f};
    color_start.interp = InterpMode::Linear;

    Keyframe color_end;
    color_end.time = Rational(1, 1);
    color_end.value = std::array<f32, 4>{1.0f, 0.75f, 0.0f, 0.5f};
    color_end.interp = InterpMode::Linear;

    require(color_track.add_keyframe(color_start) == 0, "color start insertion mismatch");
    require(color_track.add_keyframe(color_end) == 1, "color end insertion mismatch");
    const auto color_mid =
        require_key_value_array<4>(color_track.evaluate(Rational(1, 2)), "evaluate color track");
    require(std::abs(color_mid[0] - 0.5f) < 1e-6f, "color interpolation red mismatch");
    require(std::abs(color_mid[1] - 0.5f) < 1e-6f, "color interpolation green mismatch");
    require(std::abs(color_mid[2] - 0.25f) < 1e-6f, "color interpolation blue mismatch");
    require(std::abs(color_mid[3] - 0.75f) < 1e-6f, "color interpolation alpha mismatch");

    KeyframeTrack visible_track("visible");
    Keyframe visible_start;
    visible_start.time = Rational(0, 1);
    visible_start.value = false;
    visible_start.interp = InterpMode::Linear;

    Keyframe visible_end;
    visible_end.time = Rational(1, 1);
    visible_end.value = true;
    visible_end.interp = InterpMode::Linear;

    require(visible_track.add_keyframe(visible_start) == 0, "bool start insertion mismatch");
    require(visible_track.add_keyframe(visible_end) == 1, "bool end insertion mismatch");
    require(!require_key_value_bool(visible_track.evaluate(Rational(1, 2)), "evaluate bool track"),
            "bool track should step until the next keyframe");
    require(require_key_value_bool(visible_track.evaluate(Rational(1, 1)), "evaluate bool edge"),
            "bool track should adopt next keyframe at the boundary");

    KeyframeTrack label_track("label");
    Keyframe label_start;
    label_start.time = Rational(0, 1);
    label_start.value = std::string("intro");
    label_start.interp = InterpMode::Linear;

    Keyframe label_end;
    label_end.time = Rational(1, 1);
    label_end.value = std::string("outro");
    label_end.interp = InterpMode::Linear;

    require(label_track.add_keyframe(label_start) == 0, "string start insertion mismatch");
    require(label_track.add_keyframe(label_end) == 1, "string end insertion mismatch");
    require(require_key_value_string(label_track.evaluate(Rational(1, 2)), "evaluate string track") ==
                "intro",
            "string track should stay on the previous keyframe between samples");
    require(require_key_value_string(label_track.evaluate(Rational(1, 1)), "evaluate string edge") ==
                "outro",
            "string track should adopt the next keyframe at the boundary");

    KeyframeTrack continue_track("offset");
    Keyframe continue_start;
    continue_start.time = Rational(0, 1);
    continue_start.value = 0.0f;
    continue_start.interp = InterpMode::Linear;

    Keyframe continue_end;
    continue_end.time = Rational(1, 1);
    continue_end.value = 10.0f;
    continue_end.interp = InterpMode::Linear;

    require(continue_track.add_keyframe(continue_start) == 0, "continue start insertion mismatch");
    require(continue_track.add_keyframe(continue_end) == 1, "continue end insertion mismatch");
    continue_track.set_pre_loop(KeyframeTrack::LoopMode::Continue);
    continue_track.set_post_loop(KeyframeTrack::LoopMode::Continue);
    require(std::abs(continue_track.evaluate_float(Rational(-1, 2)) - (-5.0f)) < 1e-6f,
            "pre-loop continue extrapolation mismatch");
    require(std::abs(continue_track.evaluate_float(Rational(3, 2)) - 15.0f) < 1e-6f,
            "post-loop continue extrapolation mismatch");
}

void assert_document_binding_happy_path() {
    AnimationDocument document("Direction09 Subsystem02 Smoke");

    GovernanceRules rules;
    rules.require_project_binding = true;
    document.set_governance_rules(rules);

    node::ObjectLifecycleRoute route;
    route.project = node::make_internal_anchor(
        node::ObjectKind::Project,
        StableId::generate(),
        "hola.project.Project");
    route.timeline = node::make_internal_anchor(
        node::ObjectKind::Timeline,
        StableId::generate(),
        "hola.timeline.TimelineNode");
    document.set_default_lifecycle_route(route);

    AnimationObject* object = require_ok(
        document.create_object("Subsystem02Object", "animation.subsystem02.smoke"),
        "create subsystem02 object");
    require(object->lifecycle.has_project_binding(),
            "document default lifecycle route was not applied");

    const expr::ParameterAddress driver_address{object->object_id, "transform", "driver"};
    const expr::ParameterAddress bound_address{object->object_id, "style", "opacity"};

    require_ok(document.object_model().ensure_channel(
                   driver_address,
                   f64(0.0),
                   expr::ParamType::Double,
                   "driver"),
               "ensure driver channel");
    require_ok(document.object_model().ensure_channel(
                   bound_address,
                   f64(0.0),
                   expr::ParamType::Double,
                   "opacity"),
               "ensure opacity channel");

    AnimCurve driver_curve("driver");
    driver_curve.add_point(CurvePoint{0.0, 0.0});
    driver_curve.add_point(CurvePoint{1.0, 1.0});
    require_ok(document.object_model().set_curve(driver_address, std::move(driver_curve)),
               "set driver curve");
    require_ok(document.object_model().set_expression(bound_address, "driver * 0.5 + 0.25"),
               "set opacity binding expression");

    ChannelTimeModel opacity_time_model;
    opacity_time_model.enabled = true;
    opacity_time_model.offset = 0.25;
    opacity_time_model.scale = 1.0;
    opacity_time_model.wrap = TimeWrapMode::Clamp;
    require_ok(document.object_model().set_time_model(bound_address, opacity_time_model),
               "set opacity time model");

    ClipNode clip;
    clip.set_in_point(Rational(0, 1));
    clip.set_out_point(Rational(3, 1));
    clip.set_speed(2.0);
    require_ok(document.attach_clip_bridge(object->object_id, clip),
               "attach clip bridge");

    BatchRequest request;
    request.targets = {driver_address, bound_address};
    request.label = "subsystem02-keyframe-binding";
    request.options.time = 0.5;
    request.options.frame = 12.0;
    request.options.fps = 24.0;
    request.options.duration = 1.0;

    const BatchReport report = require_ok(document.execute_batch(request), "execute document batch");
    require(report.status.ok(), "document batch should succeed");
    require(report.evaluated_count == 2, "document batch evaluated count mismatch");
    require(std::abs(require_numeric(document.object_model(), driver_address, "read driver value") - 0.5) <
                1e-6,
            "driver value mismatch after evaluation");
    require(std::abs(require_numeric(document.object_model(), bound_address, "read opacity value") - 0.5) <
                1e-6,
            "opacity binding value mismatch after evaluation");

    const auto governance = document.governance_report();
    require(governance.status.ok(), "governance report should be OK");
    require(!governance.has_blockers, "governance report should not have blockers");
    require(governance.batch_ready, "document should be batch-ready");
    require(governance.object_count == 1, "governance object count mismatch");
    require(governance.channel_count == 2, "governance channel count mismatch");
    require(governance.lifecycle_bound_objects == 1, "governance lifecycle binding mismatch");
    require(governance.last_recovered_binding_count == 0,
            "normal batch should not report recovered bindings");
    require(governance.recovery_point_count == 0,
            "normal batch should not change recovery_point_count semantics");
    require(governance.time_property_manifest.total_channels == 2,
            "governance time property total channel count mismatch");
    require(governance.time_property_manifest.timed_channels == 1,
            "governance time property timed channel count mismatch");
    require(governance.time_property_manifest.bridgeable_channels == 1,
            "governance time property bridgeable channel count mismatch");
    require(governance.time_property_manifest.blocked_channels == 0,
            "governance time property blocked channel count mismatch");
    require(governance.time_property_manifest.fully_bridgeable,
            "governance time property manifest should be fully bridgeable");
    const auto* governance_entry =
        find_time_property_entry(governance.time_property_manifest, bound_address);
    require(governance_entry != nullptr,
            "governance time property manifest should include opacity entry");
    require(governance_entry->nested_time_map.has_value(),
            "governance time property entry should expose nested time map");
    require(governance_entry->nested_time_map->duration == Rational(3, 1),
            "governance time property entry should adopt clip container duration");
    require(governance_entry->nested_time_map->source_duration == Rational(6, 1),
            "governance time property entry should adopt clip source duration");

    const auto time_properties = document.time_property_manifest();
    require(time_properties.total_channels == 2,
            "document time property manifest total channel count mismatch");
    require(time_properties.timed_channels == 1,
            "document time property manifest timed channel count mismatch");
    require(time_properties.bridgeable_channels == 1,
            "document time property manifest bridgeable channel count mismatch");
    require(time_properties.blocked_channels == 0,
            "document time property manifest blocked channel count mismatch");
    require(time_properties.fully_bridgeable,
            "document time property manifest should be fully bridgeable");
    const auto* time_property_entry = find_time_property_entry(time_properties, bound_address);
    require(time_property_entry != nullptr,
            "document time property manifest should include opacity entry");
    require(time_property_entry->nested_time_map.has_value(),
            "document time property manifest should expose nested time map");
    require(time_property_entry->nested_time_map->duration == Rational(3, 1),
            "document time property manifest should adopt clip container duration");
    require(time_property_entry->nested_time_map->source_duration == Rational(6, 1),
            "document time property manifest should adopt clip source duration");
}

} // namespace

int main() {
    assert_keyframe_track_happy_path();
    assert_keyframe_track_extended_types_and_loops();
    assert_document_binding_happy_path();
    std::cout << "keyframe_binding_smoke_ok" << std::endl;
    return 0;
}
