#include "hola/animation/preset.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"
#include "hola/core/semantic_version.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <utility>

namespace hola {

namespace {

using Token = JsonReader::Token;

constexpr std::string_view kAnimationPresetIoDomain = "animation.preset.io";
const SemanticVersion kAnimationPresetSchemaVersion{1, 0, 0};

Result<void> skip_json_value(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value();
    }
    if (token == Token::Error) {
        return Status::parse_error(reader.error_message(), std::string(kAnimationPresetIoDomain));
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
            return Status::parse_error(reader.error_message(), std::string(kAnimationPresetIoDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("expected object key", std::string(kAnimationPresetIoDomain));
        }

        const std::string key(reader.string_value());
        const Token value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kAnimationPresetIoDomain));
        }

        HOLA_TRY(on_field(key, value_token, reader));
    }
}

template <typename Fn>
Result<void> read_array_items(JsonReader& reader, Fn&& on_item) {
    while (true) {
        const Token token = reader.next();
        if (token == Token::ArrayEnd) {
            return {};
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kAnimationPresetIoDomain));
        }
        HOLA_TRY(on_item(token, reader));
    }
}

Result<std::string> require_string(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::String && token != Token::Key) {
        return Status::parse_error(
            "expected string for " + std::string(field),
            std::string(kAnimationPresetIoDomain));
    }
    return std::string(reader.string_value());
}

Result<f64> require_f64(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::Number) {
        return Status::parse_error(
            "expected number for " + std::string(field),
            std::string(kAnimationPresetIoDomain));
    }
    return reader.number_value();
}

Result<i64> require_i64(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::Number) {
        return Status::parse_error(
            "expected number for " + std::string(field),
            std::string(kAnimationPresetIoDomain));
    }
    return reader.integer_value();
}

void write_curve_point(JsonWriter& writer, const CurvePoint& point) {
    writer.begin_object();
    writer.write("time", point.time);
    writer.write("value", point.value);
    writer.write("in_tangent_x", point.in_tangent_x);
    writer.write("in_tangent_y", point.in_tangent_y);
    writer.write("out_tangent_x", point.out_tangent_x);
    writer.write("out_tangent_y", point.out_tangent_y);
    writer.write("tangent_mode", static_cast<i64>(point.tangent_mode));
    writer.end_object();
}

Result<CurvePoint> parse_curve_point(JsonReader& reader) {
    CurvePoint point;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "time") {
            auto value = require_f64(object_reader, token, key);
            if (!value.ok()) return value.error();
            point.time = value.value();
            return {};
        }
        if (key == "value") {
            auto value = require_f64(object_reader, token, key);
            if (!value.ok()) return value.error();
            point.value = value.value();
            return {};
        }
        if (key == "in_tangent_x") {
            auto value = require_f64(object_reader, token, key);
            if (!value.ok()) return value.error();
            point.in_tangent_x = value.value();
            return {};
        }
        if (key == "in_tangent_y") {
            auto value = require_f64(object_reader, token, key);
            if (!value.ok()) return value.error();
            point.in_tangent_y = value.value();
            return {};
        }
        if (key == "out_tangent_x") {
            auto value = require_f64(object_reader, token, key);
            if (!value.ok()) return value.error();
            point.out_tangent_x = value.value();
            return {};
        }
        if (key == "out_tangent_y") {
            auto value = require_f64(object_reader, token, key);
            if (!value.ok()) return value.error();
            point.out_tangent_y = value.value();
            return {};
        }
        if (key == "tangent_mode") {
            auto value = require_i64(object_reader, token, key);
            if (!value.ok()) return value.error();
            const i64 raw_mode = value.value();
            if (raw_mode < static_cast<i64>(CurvePoint::TangentMode::Free) ||
                raw_mode > static_cast<i64>(CurvePoint::TangentMode::Auto)) {
                return Status::parse_error(
                    "curve point tangent_mode is out of range",
                    std::string(kAnimationPresetIoDomain));
            }
            point.tangent_mode = static_cast<CurvePoint::TangentMode>(raw_mode);
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return point;
}

void write_curve(JsonWriter& writer, const AnimCurve& curve) {
    writer.begin_object();
    writer.write("name", curve.name());
    writer.write("pre_extrapolation", static_cast<i64>(curve.pre_extrapolation()));
    writer.write("post_extrapolation", static_cast<i64>(curve.post_extrapolation()));
    writer.key("points");
    writer.begin_array();
    for (const auto& point : curve.points()) {
        write_curve_point(writer, point);
    }
    writer.end_array();
    writer.end_object();
}

Result<AnimCurve> parse_curve(JsonReader& reader, std::string_view property_name) {
    std::string curve_name;
    AnimCurve::Extrapolation pre = AnimCurve::Extrapolation::Constant;
    AnimCurve::Extrapolation post = AnimCurve::Extrapolation::Constant;
    std::vector<CurvePoint> points;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "name") {
            auto value = require_string(object_reader, token, key);
            if (!value.ok()) return value.error();
            curve_name = value.value();
            return {};
        }
        if (key == "pre_extrapolation") {
            auto value = require_i64(object_reader, token, key);
            if (!value.ok()) return value.error();
            const i64 raw = value.value();
            if (raw < static_cast<i64>(AnimCurve::Extrapolation::Constant) ||
                raw > static_cast<i64>(AnimCurve::Extrapolation::PingPong)) {
                return Status::parse_error(
                    "curve pre_extrapolation is out of range",
                    std::string(kAnimationPresetIoDomain));
            }
            pre = static_cast<AnimCurve::Extrapolation>(raw);
            return {};
        }
        if (key == "post_extrapolation") {
            auto value = require_i64(object_reader, token, key);
            if (!value.ok()) return value.error();
            const i64 raw = value.value();
            if (raw < static_cast<i64>(AnimCurve::Extrapolation::Constant) ||
                raw > static_cast<i64>(AnimCurve::Extrapolation::PingPong)) {
                return Status::parse_error(
                    "curve post_extrapolation is out of range",
                    std::string(kAnimationPresetIoDomain));
            }
            post = static_cast<AnimCurve::Extrapolation>(raw);
            return {};
        }
        if (key == "points") {
            if (token != Token::ArrayBegin) {
                return Status::parse_error(
                    "expected array for curve points",
                    std::string(kAnimationPresetIoDomain));
            }
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error(
                        "expected curve point object",
                        std::string(kAnimationPresetIoDomain));
                }
                auto point = parse_curve_point(array_reader);
                if (!point.ok()) return point.error();
                points.push_back(point.value());
                return {};
            }));
            return {};
        }
        return skip_json_value(object_reader, token);
    }));

    if (curve_name.empty()) {
        curve_name = std::string(property_name);
    }

    AnimCurve curve(curve_name);
    for (const auto& point : points) {
        curve.add_point(point);
    }
    curve.set_pre_extrapolation(pre);
    curve.set_post_extrapolation(post);
    return curve;
}

AnimCurve rename_curve_if_needed(const AnimCurve& curve, std::string_view property_name) {
    if (!curve.name().empty() || property_name.empty()) {
        return curve;
    }

    AnimCurve renamed{std::string(property_name)};
    for (const auto& point : curve.points()) {
        renamed.add_point(point);
    }
    renamed.set_pre_extrapolation(curve.pre_extrapolation());
    renamed.set_post_extrapolation(curve.post_extrapolation());
    return renamed;
}

void write_preset(JsonWriter& writer, const AnimPreset& preset) {
    writer.begin_object();
    writer.write("schema_version", kAnimationPresetSchemaVersion.to_string());
    writer.write("name", preset.name);
    writer.write("category", preset.category);
    writer.write("description", preset.description);
    writer.write("duration", preset.duration);
    writer.key("curves");
    writer.begin_array();

    std::vector<std::string> properties;
    properties.reserve(preset.curves.size());
    for (const auto& [property, curve] : preset.curves) {
        static_cast<void>(curve);
        properties.push_back(property);
    }
    std::sort(properties.begin(), properties.end());

    for (const auto& property : properties) {
        const auto it = preset.curves.find(property);
        if (it == preset.curves.end()) {
            continue;
        }
        writer.begin_object();
        writer.write("property", property);
        writer.key("curve");
        write_curve(writer, it->second);
        writer.end_object();
    }

    writer.end_array();
    writer.end_object();
}

Result<AnimPreset> parse_preset(JsonReader& reader) {
    AnimPreset preset;
    SemanticVersion schema_version = kAnimationPresetSchemaVersion;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "schema_version") {
            auto text = require_string(object_reader, token, key);
            if (!text.ok()) return text.error();
            auto parsed = SemanticVersion::parse(text.value(), kAnimationPresetIoDomain);
            if (!parsed.ok()) return parsed.error();
            schema_version = parsed.value();
            return {};
        }
        if (key == "name") {
            auto value = require_string(object_reader, token, key);
            if (!value.ok()) return value.error();
            preset.name = value.value();
            return {};
        }
        if (key == "category") {
            auto value = require_string(object_reader, token, key);
            if (!value.ok()) return value.error();
            preset.category = value.value();
            return {};
        }
        if (key == "description") {
            auto value = require_string(object_reader, token, key);
            if (!value.ok()) return value.error();
            preset.description = value.value();
            return {};
        }
        if (key == "duration") {
            auto value = require_f64(object_reader, token, key);
            if (!value.ok()) return value.error();
            preset.duration = value.value();
            return {};
        }
        if (key == "curves") {
            if (token != Token::ArrayBegin) {
                return Status::parse_error(
                    "expected array for curves",
                    std::string(kAnimationPresetIoDomain));
            }
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error(
                        "expected curve entry object",
                        std::string(kAnimationPresetIoDomain));
                }

                std::string property;
                std::optional<AnimCurve> curve;
                HOLA_TRY(read_object_fields(array_reader, [&](const std::string& entry_key,
                                                             Token entry_token,
                                                             JsonReader& entry_reader) -> Result<void> {
                    if (entry_key == "property") {
                        auto value = require_string(entry_reader, entry_token, entry_key);
                        if (!value.ok()) return value.error();
                        property = value.value();
                        return {};
                    }
                    if (entry_key == "curve") {
                        if (entry_token != Token::ObjectBegin) {
                            return Status::parse_error(
                                "expected object for curve entry",
                                std::string(kAnimationPresetIoDomain));
                        }
                        auto parsed_curve = parse_curve(entry_reader, {});
                        if (!parsed_curve.ok()) return parsed_curve.error();
                        curve = std::move(parsed_curve.value());
                        return {};
                    }
                    return skip_json_value(entry_reader, entry_token);
                }));

                if (property.empty()) {
                    return Status::parse_error(
                        "curve entry property must not be empty",
                        std::string(kAnimationPresetIoDomain));
                }
                if (!curve.has_value()) {
                    return Status::parse_error(
                        "curve entry is missing curve data",
                        std::string(kAnimationPresetIoDomain));
                }
                if (preset.curves.contains(property)) {
                    return Status::parse_error(
                        "duplicate curve property: " + property,
                        std::string(kAnimationPresetIoDomain));
                }

                preset.curves.emplace(property, rename_curve_if_needed(curve.value(), property));
                return {};
            }));
            return {};
        }
        return skip_json_value(object_reader, token);
    }));

    if (schema_version.major != kAnimationPresetSchemaVersion.major) {
        return Status::unsupported(
            "unsupported preset schema version: " + schema_version.to_string(),
            std::string(kAnimationPresetIoDomain));
    }
    if (preset.name.empty()) {
        return Status::parse_error("preset name must not be empty", std::string(kAnimationPresetIoDomain));
    }
    if (!std::isfinite(preset.duration) || preset.duration < 0.0) {
        return Status::parse_error("preset duration must be a finite non-negative number",
                                   std::string(kAnimationPresetIoDomain));
    }
    return preset;
}

} // namespace

// ============================================================
// Easing curves
// ============================================================

namespace easing {

AnimCurve linear(f64 duration) {
    AnimCurve c("linear");
    CurvePoint p0; p0.time = 0; p0.value = 0;
    p0.out_tangent_x = duration / 3.0; p0.out_tangent_y = 1.0 / 3.0;
    p0.tangent_mode = CurvePoint::TangentMode::Linear;

    CurvePoint p1; p1.time = duration; p1.value = 1.0;
    p1.in_tangent_x = -duration / 3.0; p1.in_tangent_y = -1.0 / 3.0;
    p1.tangent_mode = CurvePoint::TangentMode::Linear;

    c.add_point(p0);
    c.add_point(p1);
    return c;
}

AnimCurve ease_in(f64 duration) {
    AnimCurve c("ease_in");
    CurvePoint p0; p0.time = 0; p0.value = 0;
    p0.out_tangent_x = duration * 0.42; p0.out_tangent_y = 0.0;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 1.0;
    p1.in_tangent_x = -duration * 0.42; p1.in_tangent_y = -1.0 * 0.42;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    c.add_point(p0);
    c.add_point(p1);
    return c;
}

AnimCurve ease_out(f64 duration) {
    AnimCurve c("ease_out");
    CurvePoint p0; p0.time = 0; p0.value = 0;
    p0.out_tangent_x = duration * 0.42; p0.out_tangent_y = 1.0 * 0.42;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 1.0;
    p1.in_tangent_x = -duration * 0.42; p1.in_tangent_y = 0.0;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    c.add_point(p0);
    c.add_point(p1);
    return c;
}

AnimCurve ease_in_out(f64 duration) {
    AnimCurve c("ease_in_out");
    CurvePoint p0; p0.time = 0; p0.value = 0;
    p0.out_tangent_x = duration * 0.42; p0.out_tangent_y = 0.0;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 1.0;
    p1.in_tangent_x = -duration * 0.42; p1.in_tangent_y = 0.0;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    c.add_point(p0);
    c.add_point(p1);
    return c;
}

AnimCurve bounce_out(f64 duration) {
    AnimCurve c("bounce_out");
    // Approximate bounce with multiple keyframes
    f64 d = duration;
    auto make_pt = [](f64 t, f64 v, CurvePoint::TangentMode mode = CurvePoint::TangentMode::Auto) {
        CurvePoint p; p.time = t; p.value = v; p.tangent_mode = mode; return p;
    };

    c.add_point(make_pt(0.0,        0.0));
    c.add_point(make_pt(d * 0.3636, 1.0));
    c.add_point(make_pt(d * 0.5454, 0.75));
    c.add_point(make_pt(d * 0.7272, 1.0));
    c.add_point(make_pt(d * 0.8181, 0.9375));
    c.add_point(make_pt(d * 0.9090, 1.0));
    c.add_point(make_pt(d * 0.9545, 0.984375));
    c.add_point(make_pt(d,          1.0));
    c.auto_tangents();
    return c;
}

AnimCurve elastic_out(f64 duration) {
    AnimCurve c("elastic_out");
    f64 d = duration;
    auto make_pt = [](f64 t, f64 v) {
        CurvePoint p; p.time = t; p.value = v; p.tangent_mode = CurvePoint::TangentMode::Auto; return p;
    };

    c.add_point(make_pt(0.0,      0.0));
    c.add_point(make_pt(d * 0.2,  1.1));
    c.add_point(make_pt(d * 0.4,  0.95));
    c.add_point(make_pt(d * 0.6,  1.02));
    c.add_point(make_pt(d * 0.8,  0.99));
    c.add_point(make_pt(d,        1.0));
    c.auto_tangents();
    return c;
}

AnimCurve overshoot(f64 duration) {
    AnimCurve c("overshoot");
    f64 d = duration;
    auto make_pt = [](f64 t, f64 v) {
        CurvePoint p; p.time = t; p.value = v; p.tangent_mode = CurvePoint::TangentMode::Auto; return p;
    };

    c.add_point(make_pt(0.0,      0.0));
    c.add_point(make_pt(d * 0.5,  1.15));
    c.add_point(make_pt(d * 0.75, 0.97));
    c.add_point(make_pt(d,        1.0));
    c.auto_tangents();
    return c;
}

} // namespace easing

// ============================================================
// PresetLibrary
// ============================================================

PresetLibrary& PresetLibrary::instance() {
    static PresetLibrary lib;
    return lib;
}

void PresetLibrary::add_preset(AnimPreset preset) {
    presets_.push_back(std::move(preset));
}

const AnimPreset* PresetLibrary::find(std::string_view name) const {
    for (const auto& p : presets_) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

std::vector<const AnimPreset*> PresetLibrary::presets_in_category(std::string_view category) const {
    std::vector<const AnimPreset*> result;
    for (const auto& p : presets_) {
        if (p.category == category) result.push_back(&p);
    }
    return result;
}

std::vector<std::string> PresetLibrary::categories() const {
    std::set<std::string> cats;
    for (const auto& p : presets_) {
        if (!p.category.empty()) cats.insert(p.category);
    }
    return {cats.begin(), cats.end()};
}

std::vector<const AnimPreset*> PresetLibrary::all_presets() const {
    std::vector<const AnimPreset*> result;
    result.reserve(presets_.size());
    for (const auto& p : presets_) {
        result.push_back(&p);
    }
    return result;
}

void PresetLibrary::register_builtins() {
    // Easing presets
    auto add_easing = [&](const std::string& name, AnimCurve curve) {
        AnimPreset p;
        p.name = name;
        p.category = "Easing";
        p.description = name + " easing curve";
        p.duration = 1.0;
        p.curves["value"] = std::move(curve);
        add_preset(std::move(p));
    };

    add_easing("linear", easing::linear());
    add_easing("ease_in", easing::ease_in());
    add_easing("ease_out", easing::ease_out());
    add_easing("ease_in_out", easing::ease_in_out());
    add_easing("bounce_out", easing::bounce_out());
    add_easing("elastic_out", easing::elastic_out());
    add_easing("overshoot", easing::overshoot());

    // Motion presets
    add_preset(motion_presets::fade_in());
    add_preset(motion_presets::fade_out());
    add_preset(motion_presets::slide_in_left());
    add_preset(motion_presets::slide_in_right());
    add_preset(motion_presets::slide_in_up());
    add_preset(motion_presets::slide_in_down());
    add_preset(motion_presets::scale_up());
    add_preset(motion_presets::scale_down());
    add_preset(motion_presets::spin_in());
    add_preset(motion_presets::pop_in());
    add_preset(motion_presets::typewriter());
}

Result<void> PresetLibrary::save_preset(const AnimPreset& preset, std::string_view path) const {
    if (preset.name.empty()) {
        return Status::invalid_argument("preset name must not be empty", std::string(kAnimationPresetIoDomain));
    }
    if (path.empty()) {
        return Status::invalid_argument("preset path must not be empty", std::string(kAnimationPresetIoDomain));
    }
    if (!std::isfinite(preset.duration) || preset.duration < 0.0) {
        return Status::invalid_argument(
            "preset duration must be a finite non-negative number",
            std::string(kAnimationPresetIoDomain));
    }

    for (const auto& [property, curve] : preset.curves) {
        static_cast<void>(curve);
        if (property.empty()) {
            return Status::invalid_argument(
                "preset curve property must not be empty",
                std::string(kAnimationPresetIoDomain));
        }
    }

    JsonWriter writer;
    write_preset(writer, preset);
    return io::write_text_file(path, writer.to_string());
}

Result<AnimPreset> PresetLibrary::load_preset(std::string_view path) const {
    if (path.empty()) {
        return Status::invalid_argument("preset path must not be empty", std::string(kAnimationPresetIoDomain));
    }

    const auto text = io::read_text_file(path);
    if (!text.ok()) {
        return text.error();
    }

    JsonReader reader(text.value());
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error("expected preset object at root", std::string(kAnimationPresetIoDomain));
    }
    return parse_preset(reader);
}

i32 PresetLibrary::preset_count() const {
    return static_cast<i32>(presets_.size());
}

void PresetLibrary::clear() {
    presets_.clear();
}

// ============================================================
// Motion presets
// ============================================================

namespace motion_presets {

AnimPreset fade_in(f64 duration) {
    AnimPreset p;
    p.name = "fade_in";
    p.category = "In";
    p.description = "Fade in from transparent";
    p.duration = duration;
    p.curves["opacity"] = easing::ease_out(duration);
    return p;
}

AnimPreset fade_out(f64 duration) {
    AnimPreset p;
    p.name = "fade_out";
    p.category = "Out";
    p.description = "Fade out to transparent";
    p.duration = duration;

    // Opacity goes from 1 to 0
    AnimCurve c("opacity");
    CurvePoint p0; p0.time = 0; p0.value = 1.0;
    p0.out_tangent_x = duration * 0.42; p0.out_tangent_y = -0.42;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 0.0;
    p1.in_tangent_x = -duration * 0.42; p1.in_tangent_y = 0.0;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    c.add_point(p0);
    c.add_point(p1);
    p.curves["opacity"] = std::move(c);
    return p;
}

static AnimPreset make_slide_in(const std::string& name, const std::string& prop,
                                f64 from_val, f64 duration) {
    AnimPreset p;
    p.name = name;
    p.category = "In";
    p.description = "Slide in animation";
    p.duration = duration;

    // Position curve: from_val -> 0
    AnimCurve pos(prop);
    CurvePoint p0; p0.time = 0; p0.value = from_val;
    p0.out_tangent_x = duration * 0.3; p0.out_tangent_y = (-from_val) * 0.3;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 0.0;
    p1.in_tangent_x = -duration * 0.3; p1.in_tangent_y = 0.0;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    pos.add_point(p0);
    pos.add_point(p1);
    p.curves[prop] = std::move(pos);

    // Also fade in opacity
    p.curves["opacity"] = easing::ease_out(duration);
    return p;
}

AnimPreset slide_in_left(f64 duration) {
    return make_slide_in("slide_in_left", "position_x", -500.0, duration);
}

AnimPreset slide_in_right(f64 duration) {
    return make_slide_in("slide_in_right", "position_x", 500.0, duration);
}

AnimPreset slide_in_up(f64 duration) {
    return make_slide_in("slide_in_up", "position_y", -500.0, duration);
}

AnimPreset slide_in_down(f64 duration) {
    return make_slide_in("slide_in_down", "position_y", 500.0, duration);
}

AnimPreset scale_up(f64 duration) {
    AnimPreset p;
    p.name = "scale_up";
    p.category = "In";
    p.description = "Scale up from zero";
    p.duration = duration;

    // Scale: 0 -> 1
    AnimCurve sc("scale");
    CurvePoint p0; p0.time = 0; p0.value = 0.0;
    p0.out_tangent_x = duration * 0.3; p0.out_tangent_y = 0.3;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 1.0;
    p1.in_tangent_x = -duration * 0.3; p1.in_tangent_y = 0.0;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    sc.add_point(p0);
    sc.add_point(p1);
    p.curves["scale"] = std::move(sc);
    p.curves["opacity"] = easing::ease_out(duration);
    return p;
}

AnimPreset scale_down(f64 duration) {
    AnimPreset p;
    p.name = "scale_down";
    p.category = "Out";
    p.description = "Scale down to zero";
    p.duration = duration;

    AnimCurve sc("scale");
    CurvePoint p0; p0.time = 0; p0.value = 1.0;
    p0.out_tangent_x = duration * 0.3; p0.out_tangent_y = -0.3;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 0.0;
    p1.in_tangent_x = -duration * 0.3; p1.in_tangent_y = 0.0;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    sc.add_point(p0);
    sc.add_point(p1);
    p.curves["scale"] = std::move(sc);
    return p;
}

AnimPreset spin_in(f64 duration) {
    AnimPreset p;
    p.name = "spin_in";
    p.category = "In";
    p.description = "Spin in with rotation";
    p.duration = duration;

    // Rotation: -360 -> 0
    AnimCurve rot("rotation");
    CurvePoint p0; p0.time = 0; p0.value = -360.0;
    p0.out_tangent_x = duration * 0.3; p0.out_tangent_y = 360.0 * 0.3;
    p0.tangent_mode = CurvePoint::TangentMode::Free;

    CurvePoint p1; p1.time = duration; p1.value = 0.0;
    p1.in_tangent_x = -duration * 0.3; p1.in_tangent_y = 0.0;
    p1.tangent_mode = CurvePoint::TangentMode::Free;

    rot.add_point(p0);
    rot.add_point(p1);
    p.curves["rotation"] = std::move(rot);
    p.curves["opacity"] = easing::ease_out(duration);
    p.curves["scale"] = easing::ease_out(duration);
    return p;
}

AnimPreset pop_in(f64 duration) {
    AnimPreset p;
    p.name = "pop_in";
    p.category = "In";
    p.description = "Pop in with overshoot";
    p.duration = duration;

    p.curves["scale"] = easing::overshoot(duration);
    p.curves["opacity"] = easing::ease_out(duration);
    return p;
}

AnimPreset typewriter(f64 char_delay) {
    AnimPreset p;
    p.name = "typewriter";
    p.category = "Emphasis";
    p.description = "Typewriter text reveal";
    p.duration = char_delay * 20.0; // assume ~20 chars default

    // Reveal progress: 0 -> 1 with staircase-like linear
    AnimCurve reveal("reveal_progress");
    CurvePoint p0; p0.time = 0; p0.value = 0.0;
    p0.tangent_mode = CurvePoint::TangentMode::Linear;
    p0.out_tangent_x = p.duration / 3.0;
    p0.out_tangent_y = 1.0 / 3.0;

    CurvePoint p1; p1.time = p.duration; p1.value = 1.0;
    p1.tangent_mode = CurvePoint::TangentMode::Linear;
    p1.in_tangent_x = -p.duration / 3.0;
    p1.in_tangent_y = -1.0 / 3.0;

    reveal.add_point(p0);
    reveal.add_point(p1);
    p.curves["reveal_progress"] = std::move(reveal);
    return p;
}

} // namespace motion_presets

} // namespace hola
