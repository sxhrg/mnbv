#include "hola/animation/object_model.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <optional>
#include <unordered_set>
#include <utility>

namespace hola::animation {

namespace {

using Token = JsonReader::Token;

constexpr std::string_view kAnimationObjectModelIoDomain = "animation.object_model.io";

Result<void> skip_json_value(JsonReader& reader, Token token) {
    if (token == Token::ObjectBegin || token == Token::ArrayBegin) {
        return reader.skip_value();
    }
    if (token == Token::Error) {
        return Status::parse_error(reader.error_message(), std::string(kAnimationObjectModelIoDomain));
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
            return Status::parse_error(reader.error_message(), std::string(kAnimationObjectModelIoDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("expected object key", std::string(kAnimationObjectModelIoDomain));
        }

        const std::string key(reader.string_value());
        const Token value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kAnimationObjectModelIoDomain));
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
            return Status::parse_error(reader.error_message(), std::string(kAnimationObjectModelIoDomain));
        }
        HOLA_TRY(on_item(token, reader));
    }
}

Result<std::string> require_string(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::String && token != Token::Key) {
        return Status::parse_error(
            "expected string for " + std::string(field),
            std::string(kAnimationObjectModelIoDomain));
    }
    return std::string(reader.string_value());
}

Result<bool> require_bool(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::Bool) {
        return Status::parse_error(
            "expected bool for " + std::string(field),
            std::string(kAnimationObjectModelIoDomain));
    }
    return reader.bool_value();
}

Result<i64> require_i64(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::Number) {
        return Status::parse_error(
            "expected number for " + std::string(field),
            std::string(kAnimationObjectModelIoDomain));
    }
    return reader.integer_value();
}

Result<f64> require_f64(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::Number) {
        return Status::parse_error(
            "expected number for " + std::string(field),
            std::string(kAnimationObjectModelIoDomain));
    }
    return reader.number_value();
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
    return StableId::parse(text.value(), kAnimationObjectModelIoDomain);
}

void write_semantic_version(JsonWriter& writer,
                            std::string_view key,
                            const SemanticVersion& version) {
    writer.write(key, version.to_string());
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
    return SemanticVersion::parse(text.value(), kAnimationObjectModelIoDomain);
}

void write_rational_value(JsonWriter& writer, const Rational& value) {
    writer.begin_object();
    writer.write("num", value.num());
    writer.write("den", value.den());
    writer.end_object();
}

void write_rational(JsonWriter& writer, std::string_view key, const Rational& value) {
    writer.key(key);
    write_rational_value(writer, value);
}

Result<Rational> parse_rational(JsonReader& reader, Token token, std::string_view field) {
    if (token != Token::ObjectBegin) {
        return Status::parse_error(
            "expected rational object for " + std::string(field),
            std::string(kAnimationObjectModelIoDomain));
    }

    i64 num = 0;
    i64 den = 1;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token value_token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "num") {
            auto parsed = require_i64(object_reader, value_token, key);
            if (!parsed.ok()) return parsed.error();
            num = parsed.value();
            return {};
        }
        if (key == "den") {
            auto parsed = require_i64(object_reader, value_token, key);
            if (!parsed.ok()) return parsed.error();
            den = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, value_token);
    }));

    return Rational(num, den);
}

void write_bridge_time_context_value(JsonWriter& writer, const BridgeTimeContext& context) {
    writer.begin_object();
    write_rational(writer, "container_duration", context.container_duration);
    write_rational(writer, "source_duration", context.source_duration);
    writer.end_object();
}

Result<BridgeTimeContext> parse_bridge_time_context(JsonReader& reader,
                                                    std::string_view field) {
    BridgeTimeContext context;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "container_duration") {
            auto parsed = parse_rational(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            context.container_duration = parsed.value();
            return {};
        }
        if (key == "source_duration") {
            auto parsed = parse_rational(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            context.source_duration = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));

    if (!context.is_bound()) {
        return Status::parse_error(
            "expected bound bridge time context for " + std::string(field),
            std::string(kAnimationObjectModelIoDomain));
    }
    return context;
}

void write_status_value(JsonWriter& writer, const Status& status) {
    if (status.ok()) {
        writer.value_null();
        return;
    }

    writer.begin_object();
    writer.write("code", static_cast<i64>(status.code()));
    writer.write("message", status.message());
    writer.write("domain", status.domain());
    writer.end_object();
}

void write_status(JsonWriter& writer, std::string_view key, const Status& status) {
    writer.key(key);
    write_status_value(writer, status);
}

Result<void> parse_status(JsonReader& reader,
                          Token token,
                          std::string_view field,
                          Status& out_status) {
    if (token == Token::Null) {
        out_status = Status{};
        return {};
    }
    if (token != Token::ObjectBegin) {
        return Status::parse_error(
            "expected status object for " + std::string(field),
            std::string(kAnimationObjectModelIoDomain));
    }

    i64 code = 0;
    std::string message;
    std::string domain;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token value_token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "code") {
            auto parsed = require_i64(object_reader, value_token, key);
            if (!parsed.ok()) return parsed.error();
            code = parsed.value();
            return {};
        }
        if (key == "message") {
            auto parsed = require_string(object_reader, value_token, key);
            if (!parsed.ok()) return parsed.error();
            message = parsed.value();
            return {};
        }
        if (key == "domain") {
            auto parsed = require_string(object_reader, value_token, key);
            if (!parsed.ok()) return parsed.error();
            domain = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, value_token);
    }));

    if (code == 0 && message.empty() && domain.empty()) {
        out_status = Status{};
        return {};
    }
    out_status = Status(static_cast<StatusCode>(code), std::move(message), std::move(domain));
    return {};
}

void write_parameter_address(JsonWriter& writer, const expr::ParameterAddress& address) {
    writer.begin_object();
    write_stable_id(writer, "owner_id", address.owner_id);
    writer.write("scope", address.scope);
    writer.write("parameter", address.parameter);
    writer.end_object();
}

std::vector<expr::ParameterAddress> normalize_batch_targets_for_io(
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

Result<expr::ParameterAddress> parse_parameter_address(JsonReader& reader) {
    expr::ParameterAddress address;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "owner_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            address.owner_id = parsed.value();
            return {};
        }
        if (key == "scope") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            address.scope = parsed.value();
            return {};
        }
        if (key == "parameter") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            address.parameter = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return address;
}

void write_param_value(JsonWriter& writer, const expr::ParamValue& value) {
    writer.begin_object();
    writer.write("type", static_cast<i64>(value.index()));

    if (std::holds_alternative<std::monostate>(value)) {
        writer.write("kind", "null");
    } else if (const auto* flag = std::get_if<bool>(&value)) {
        writer.write("kind", "bool");
        writer.write("value_bool", *flag);
    } else if (const auto* number = std::get_if<i32>(&value)) {
        writer.write("kind", "i32");
        writer.write("value_i64", static_cast<i64>(*number));
    } else if (const auto* number = std::get_if<i64>(&value)) {
        writer.write("kind", "i64");
        writer.write("value_i64", *number);
    } else if (const auto* number = std::get_if<f32>(&value)) {
        writer.write("kind", "f32");
        writer.write("value_f64", static_cast<f64>(*number));
    } else if (const auto* number = std::get_if<f64>(&value)) {
        writer.write("kind", "f64");
        writer.write("value_f64", *number);
    } else if (const auto* text = std::get_if<std::string>(&value)) {
        writer.write("kind", "string");
        writer.write("value_string", *text);
    } else if (const auto* values = std::get_if<std::vector<f32>>(&value)) {
        writer.write("kind", "f32_array");
        writer.key("values");
        writer.begin_array();
        for (const auto item : *values) {
            writer.value_f64(item);
        }
        writer.end_array();
    } else if (const auto* values = std::get_if<std::vector<f64>>(&value)) {
        writer.write("kind", "f64_array");
        writer.key("values");
        writer.begin_array();
        for (const auto item : *values) {
            writer.value_f64(item);
        }
        writer.end_array();
    }

    writer.end_object();
}

Result<expr::ParamValue> parse_param_value(JsonReader& reader) {
    std::string kind = "null";
    bool value_bool = false;
    i64 value_i64 = 0;
    f64 value_f64 = 0.0;
    std::string value_string;
    std::vector<f32> values_f32;
    std::vector<f64> values_f64;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "kind") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            kind = parsed.value();
            return {};
        }
        if (key == "value_bool") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            value_bool = parsed.value();
            return {};
        }
        if (key == "value_i64") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            value_i64 = parsed.value();
            return {};
        }
        if (key == "value_f64") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            value_f64 = parsed.value();
            return {};
        }
        if (key == "value_string") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            value_string = parsed.value();
            return {};
        }
        if (key == "values" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                auto parsed = require_f64(array_reader, item_token, "values[]");
                if (!parsed.ok()) return parsed.error();
                values_f64.push_back(parsed.value());
                values_f32.push_back(static_cast<f32>(parsed.value()));
                return {};
            }));
            return {};
        }
        return skip_json_value(object_reader, token);
    }));

    if (kind == "null") return expr::ParamValue{};
    if (kind == "bool") return expr::ParamValue{value_bool};
    if (kind == "i32") return expr::ParamValue{static_cast<i32>(value_i64)};
    if (kind == "i64") return expr::ParamValue{value_i64};
    if (kind == "f32") return expr::ParamValue{static_cast<f32>(value_f64)};
    if (kind == "f64") return expr::ParamValue{value_f64};
    if (kind == "string") return expr::ParamValue{value_string};
    if (kind == "f32_array") return expr::ParamValue{values_f32};
    if (kind == "f64_array") return expr::ParamValue{values_f64};

    return Status::parse_error(
        "unknown ParamValue kind: " + kind,
        std::string(kAnimationObjectModelIoDomain));
}

void write_string_map(JsonWriter& writer,
                      std::string_view key,
                      const std::unordered_map<std::string, std::string>& values) {
    writer.key(key);
    writer.begin_array();
    std::vector<std::pair<std::string, std::string>> ordered(values.begin(), values.end());
    std::sort(ordered.begin(), ordered.end());
    for (const auto& [map_key, map_value] : ordered) {
        writer.begin_object();
        writer.write("key", map_key);
        writer.write("value", map_value);
        writer.end_object();
    }
    writer.end_array();
}

Result<std::unordered_map<std::string, std::string>> parse_string_map(JsonReader& reader) {
    std::unordered_map<std::string, std::string> values;
    HOLA_TRY(read_array_items(reader, [&](Token token, JsonReader& array_reader) -> Result<void> {
        if (token != Token::ObjectBegin) {
            return Status::parse_error("expected metadata object", std::string(kAnimationObjectModelIoDomain));
        }

        std::string map_key;
        std::string map_value;
        HOLA_TRY(read_object_fields(array_reader, [&](const std::string& field,
                                                     Token value_token,
                                                     JsonReader& object_reader) -> Result<void> {
            if (field == "key") {
                auto parsed = require_string(object_reader, value_token, field);
                if (!parsed.ok()) return parsed.error();
                map_key = parsed.value();
                return {};
            }
            if (field == "value") {
                auto parsed = require_string(object_reader, value_token, field);
                if (!parsed.ok()) return parsed.error();
                map_value = parsed.value();
                return {};
            }
            return skip_json_value(object_reader, value_token);
        }));

        values[std::move(map_key)] = std::move(map_value);
        return {};
    }));
    return values;
}

void write_lifecycle_anchor(JsonWriter& writer, const node::LifecycleAnchor& anchor) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(anchor.kind));
    write_stable_id(writer, "object_id", anchor.object_id);
    writer.write("interface_name", anchor.interface_name);
    writer.write("external_locator", anchor.external_locator);
    writer.end_object();
}

Result<node::LifecycleAnchor> parse_lifecycle_anchor(JsonReader& reader) {
    node::LifecycleAnchor anchor;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "kind") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            anchor.kind = static_cast<node::ObjectKind>(parsed.value());
            return {};
        }
        if (key == "object_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            anchor.object_id = parsed.value();
            return {};
        }
        if (key == "interface_name") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            anchor.interface_name = parsed.value();
            return {};
        }
        if (key == "external_locator") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            anchor.external_locator = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return anchor;
}

void write_lifecycle_route(JsonWriter& writer, const LifecycleRoute& route) {
    writer.begin_object();
    writer.key("project");
    write_lifecycle_anchor(writer, route.project);
    writer.key("timeline");
    write_lifecycle_anchor(writer, route.timeline);
    writer.key("history");
    write_lifecycle_anchor(writer, route.history);
    writer.key("delivery");
    write_lifecycle_anchor(writer, route.delivery);
    writer.end_object();
}

Result<LifecycleRoute> parse_lifecycle_route(JsonReader& reader) {
    LifecycleRoute route;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (token != Token::ObjectBegin) {
            return Status::parse_error("expected lifecycle anchor object", std::string(kAnimationObjectModelIoDomain));
        }
        auto anchor = parse_lifecycle_anchor(object_reader);
        if (!anchor.ok()) return anchor.error();
        if (key == "project") route.project = anchor.value();
        else if (key == "timeline") route.timeline = anchor.value();
        else if (key == "history") route.history = anchor.value();
        else if (key == "delivery") route.delivery = anchor.value();
        return {};
    }));
    return route;
}

void write_object_ref(JsonWriter& writer, const node::ObjectRef& ref) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(ref.kind));
    write_stable_id(writer, "object_id", ref.object_id);
    write_stable_id(writer, "version_id", ref.version_id);
    writer.write("type_name", ref.type_name);
    writer.write("interface_name", ref.interface_name);
    writer.write("external_locator", ref.external_locator);
    writer.end_object();
}

Result<node::ObjectRef> parse_object_ref(JsonReader& reader) {
    node::ObjectRef ref;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "kind") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            ref.kind = static_cast<node::ObjectKind>(parsed.value());
            return {};
        }
        if (key == "object_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            ref.object_id = parsed.value();
            return {};
        }
        if (key == "version_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            ref.version_id = parsed.value();
            return {};
        }
        if (key == "type_name") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            ref.type_name = parsed.value();
            return {};
        }
        if (key == "interface_name") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            ref.interface_name = parsed.value();
            return {};
        }
        if (key == "external_locator") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            ref.external_locator = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return ref;
}

void write_version_boundary(JsonWriter& writer, const node::VersionBoundary& boundary) {
    writer.begin_object();
    write_stable_id(writer, "lineage_id", boundary.lineage_id);
    write_stable_id(writer, "version_id", boundary.version_id);
    write_stable_id(writer, "parent_version_id", boundary.parent_version_id);
    write_semantic_version(writer, "schema_version", boundary.schema_version);
    writer.write("revision", static_cast<i64>(boundary.revision));
    writer.write("generation", boundary.generation);
    writer.write("locked", boundary.locked);
    writer.write("label", boundary.label);
    writer.end_object();
}

Result<node::VersionBoundary> parse_version_boundary(JsonReader& reader) {
    node::VersionBoundary boundary;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "lineage_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.lineage_id = parsed.value();
            return {};
        }
        if (key == "version_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.version_id = parsed.value();
            return {};
        }
        if (key == "parent_version_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.parent_version_id = parsed.value();
            return {};
        }
        if (key == "schema_version") {
            auto parsed = parse_semantic_version(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.schema_version = parsed.value();
            return {};
        }
        if (key == "revision") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.revision = static_cast<u32>(parsed.value());
            return {};
        }
        if (key == "generation") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.generation = parsed.value();
            return {};
        }
        if (key == "locked") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.locked = parsed.value();
            return {};
        }
        if (key == "label") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            boundary.label = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return boundary;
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
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.time = parsed.value();
            return {};
        }
        if (key == "value") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.value = parsed.value();
            return {};
        }
        if (key == "in_tangent_x") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.in_tangent_x = parsed.value();
            return {};
        }
        if (key == "in_tangent_y") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.in_tangent_y = parsed.value();
            return {};
        }
        if (key == "out_tangent_x") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.out_tangent_x = parsed.value();
            return {};
        }
        if (key == "out_tangent_y") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.out_tangent_y = parsed.value();
            return {};
        }
        if (key == "tangent_mode") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.tangent_mode = static_cast<CurvePoint::TangentMode>(parsed.value());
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

Result<AnimCurve> parse_curve(JsonReader& reader) {
    std::string name;
    AnimCurve::Extrapolation pre = AnimCurve::Extrapolation::Constant;
    AnimCurve::Extrapolation post = AnimCurve::Extrapolation::Constant;
    std::vector<CurvePoint> points;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "name") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            name = parsed.value();
            return {};
        }
        if (key == "pre_extrapolation") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            pre = static_cast<AnimCurve::Extrapolation>(parsed.value());
            return {};
        }
        if (key == "post_extrapolation") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            post = static_cast<AnimCurve::Extrapolation>(parsed.value());
            return {};
        }
        if (key == "points" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected curve point object", std::string(kAnimationObjectModelIoDomain));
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

    AnimCurve curve(name);
    for (const auto& point : points) {
        curve.add_point(point);
    }
    curve.set_pre_extrapolation(pre);
    curve.set_post_extrapolation(post);
    return curve;
}

void write_time_model(JsonWriter& writer, const ChannelTimeModel& model) {
    writer.begin_object();
    writer.write("enabled", model.enabled);
    writer.write("offset", model.offset);
    writer.write("scale", model.scale);
    writer.write("range_start", model.range_start);
    writer.write("range_end", model.range_end);
    writer.write("wrap", static_cast<i64>(model.wrap));
    writer.end_object();
}

Result<ChannelTimeModel> parse_time_model(JsonReader& reader) {
    ChannelTimeModel model;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "enabled") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            model.enabled = parsed.value();
            return {};
        }
        if (key == "offset") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            model.offset = parsed.value();
            return {};
        }
        if (key == "scale") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            model.scale = parsed.value();
            return {};
        }
        if (key == "range_start") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            model.range_start = parsed.value();
            return {};
        }
        if (key == "range_end") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            model.range_end = parsed.value();
            return {};
        }
        if (key == "wrap") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            model.wrap = static_cast<TimeWrapMode>(parsed.value());
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return model;
}

void write_bridge(JsonWriter& writer, const BridgeDescriptor& bridge) {
    writer.begin_object();
    writer.write("kind", static_cast<i64>(bridge.kind));
    write_stable_id(writer, "object_id", bridge.object_id);
    writer.write("core_route", bridge.core_route);
    writer.write("type_id", bridge.type_id);
    writer.write("display_name", bridge.display_name);
    writer.write("external_key", bridge.external_key);
    writer.key("target");
    write_object_ref(writer, bridge.target);
    if (bridge.has_time_context()) {
        writer.key("time_context");
        write_bridge_time_context_value(writer, bridge.time_context);
    }
    write_string_map(writer, "metadata", bridge.metadata);
    writer.end_object();
}

Result<BridgeDescriptor> parse_bridge(JsonReader& reader) {
    BridgeDescriptor bridge;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "kind") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            bridge.kind = static_cast<BridgeDescriptor::Kind>(parsed.value());
            return {};
        }
        if (key == "object_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            bridge.object_id = parsed.value();
            return {};
        }
        if (key == "core_route") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            bridge.core_route = parsed.value();
            return {};
        }
        if (key == "type_id") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            bridge.type_id = parsed.value();
            return {};
        }
        if (key == "display_name") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            bridge.display_name = parsed.value();
            return {};
        }
        if (key == "external_key") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            bridge.external_key = parsed.value();
            return {};
        }
        if (key == "target" && token == Token::ObjectBegin) {
            auto parsed = parse_object_ref(object_reader);
            if (!parsed.ok()) return parsed.error();
            bridge.target = parsed.value();
            return {};
        }
        if (key == "time_context" && token == Token::ObjectBegin) {
            auto parsed = parse_bridge_time_context(object_reader, key);
            if (!parsed.ok()) return parsed.error();
            bridge.time_context = parsed.value();
            return {};
        }
        if (key == "metadata" && token == Token::ArrayBegin) {
            auto parsed = parse_string_map(object_reader);
            if (!parsed.ok()) return parsed.error();
            bridge.metadata = std::move(parsed.value());
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return bridge;
}

void write_channel(JsonWriter& writer, const AnimationChannel& channel) {
    writer.begin_object();
    write_stable_id(writer, "channel_id", channel.channel_id);
    writer.key("address");
    write_parameter_address(writer, channel.address);
    writer.write("alias", channel.alias);
    writer.write("value_type", static_cast<i64>(channel.value_type));
    writer.key("base_value");
    write_param_value(writer, channel.base_value);
    writer.key("sampled_value");
    write_param_value(writer, channel.sampled_value);
    writer.key("evaluated_value");
    write_param_value(writer, channel.evaluated_value);
    writer.key("fallback_value");
    write_param_value(writer, channel.fallback_value);
    writer.write("source_kind", static_cast<i64>(channel.source_kind));
    writer.key("curve");
    write_curve(writer, channel.curve);
    writer.write("curve_enabled", channel.curve_enabled);
    writer.key("time_model");
    write_time_model(writer, channel.time_model);
    writer.write("expression_text", channel.expression_text);
    writer.write("expression_enabled", channel.expression_enabled);
    writer.write("enabled", channel.enabled);
    writer.write("recoverable", channel.recoverable);
    writer.write("revision", static_cast<i64>(channel.revision));
    writer.end_object();
}

Result<AnimationChannel> parse_channel(JsonReader& reader) {
    AnimationChannel channel;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "channel_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            channel.channel_id = parsed.value();
            return {};
        }
        if (key == "address" && token == Token::ObjectBegin) {
            auto parsed = parse_parameter_address(object_reader);
            if (!parsed.ok()) return parsed.error();
            channel.address = parsed.value();
            return {};
        }
        if (key == "alias") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            channel.alias = parsed.value();
            return {};
        }
        if (key == "value_type") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            channel.value_type = static_cast<expr::ParamType>(parsed.value());
            return {};
        }
        if ((key == "base_value" || key == "sampled_value" || key == "evaluated_value" || key == "fallback_value") &&
            token == Token::ObjectBegin) {
            auto parsed = parse_param_value(object_reader);
            if (!parsed.ok()) return parsed.error();
            if (key == "base_value") channel.base_value = parsed.value();
            else if (key == "sampled_value") channel.sampled_value = parsed.value();
            else if (key == "evaluated_value") channel.evaluated_value = parsed.value();
            else channel.fallback_value = parsed.value();
            return {};
        }
        if (key == "source_kind") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            channel.source_kind = static_cast<SourceKind>(parsed.value());
            return {};
        }
        if (key == "curve" && token == Token::ObjectBegin) {
            auto parsed = parse_curve(object_reader);
            if (!parsed.ok()) return parsed.error();
            channel.curve = std::move(parsed.value());
            return {};
        }
        if (key == "curve_enabled") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            channel.curve_enabled = parsed.value();
            return {};
        }
        if (key == "time_model" && token == Token::ObjectBegin) {
            auto parsed = parse_time_model(object_reader);
            if (!parsed.ok()) return parsed.error();
            channel.time_model = parsed.value();
            return {};
        }
        if (key == "expression_text") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            channel.expression_text = parsed.value();
            return {};
        }
        if (key == "expression_enabled" || key == "enabled" || key == "recoverable") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "expression_enabled") channel.expression_enabled = parsed.value();
            else if (key == "enabled") channel.enabled = parsed.value();
            else channel.recoverable = parsed.value();
            return {};
        }
        if (key == "revision") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            channel.revision = static_cast<u64>(parsed.value());
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return channel;
}

void write_animation_object(JsonWriter& writer, const AnimationObject& object) {
    writer.begin_object();
    write_stable_id(writer, "object_id", object.object_id);
    write_stable_id(writer, "lineage_id", object.lineage_id);
    writer.write("name", object.name);
    writer.write("type_id", object.type_id);
    write_semantic_version(writer, "schema_version", object.schema_version);
    writer.key("version");
    write_version_boundary(writer, object.version);
    writer.key("archived_versions");
    writer.begin_array();
    for (const auto& boundary : object.archived_versions) {
        write_version_boundary(writer, boundary);
    }
    writer.end_array();
    writer.write("revision", static_cast<i64>(object.revision));
    writer.key("lifecycle");
    write_lifecycle_route(writer, object.lifecycle);
    if (object.time_context.has_value() && object.time_context->is_bound()) {
        writer.key("time_context");
        write_bridge_time_context_value(writer, *object.time_context);
    }
    writer.key("channels");
    writer.begin_array();
    std::vector<const AnimationChannel*> channels;
    channels.reserve(object.channels.size());
    for (const auto& [_, channel] : object.channels) {
        channels.push_back(&channel);
    }
    std::sort(channels.begin(),
              channels.end(),
              [](const AnimationChannel* lhs, const AnimationChannel* rhs) {
                  return expr::address_to_string(lhs->address) < expr::address_to_string(rhs->address);
              });
    for (const auto* channel : channels) {
        write_channel(writer, *channel);
    }
    writer.end_array();
    writer.key("bridges");
    writer.begin_array();
    for (const auto& bridge : object.bridges) {
        write_bridge(writer, bridge);
    }
    writer.end_array();
    write_string_map(writer, "metadata", object.metadata);
    writer.end_object();
}

Result<AnimationObject> parse_animation_object(JsonReader& reader) {
    AnimationObject object;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "object_id" || key == "lineage_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "object_id") object.object_id = parsed.value();
            else object.lineage_id = parsed.value();
            return {};
        }
        if (key == "name" || key == "type_id") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "name") object.name = parsed.value();
            else object.type_id = parsed.value();
            return {};
        }
        if (key == "schema_version") {
            auto parsed = parse_semantic_version(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            object.schema_version = parsed.value();
            return {};
        }
        if (key == "version" && token == Token::ObjectBegin) {
            auto parsed = parse_version_boundary(object_reader);
            if (!parsed.ok()) return parsed.error();
            object.version = parsed.value();
            return {};
        }
        if (key == "archived_versions" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected version boundary object", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_version_boundary(array_reader);
                if (!parsed.ok()) return parsed.error();
                object.archived_versions.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "revision") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            object.revision = static_cast<u64>(parsed.value());
            return {};
        }
        if (key == "lifecycle" && token == Token::ObjectBegin) {
            auto parsed = parse_lifecycle_route(object_reader);
            if (!parsed.ok()) return parsed.error();
            object.lifecycle = parsed.value();
            return {};
        }
        if (key == "time_context" && token == Token::ObjectBegin) {
            auto parsed = parse_bridge_time_context(object_reader, key);
            if (!parsed.ok()) return parsed.error();
            object.time_context = parsed.value();
            return {};
        }
        if (key == "channels" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected animation channel object", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_channel(array_reader);
                if (!parsed.ok()) return parsed.error();
                auto channel = parsed.value();
                if (channel.address.owner_id.is_nil()) {
                    channel.address.owner_id = object.object_id;
                }
                const auto map_key = channel.address.scope.empty()
                    ? channel.address.parameter
                    : channel.address.scope + ":" + channel.address.parameter;
                object.channels.emplace(map_key, std::move(channel));
                return {};
            }));
            return {};
        }
        if (key == "bridges" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected bridge object", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_bridge(array_reader);
                if (!parsed.ok()) return parsed.error();
                auto bridge = parsed.value();
                if (bridge.object_id.is_nil()) {
                    bridge.object_id = object.object_id;
                }
                object.bridges.push_back(std::move(bridge));
                return {};
            }));
            return {};
        }
        if (key == "metadata" && token == Token::ArrayBegin) {
            auto parsed = parse_string_map(object_reader);
            if (!parsed.ok()) return parsed.error();
            object.metadata = std::move(parsed.value());
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return object;
}

void write_audit_entry(JsonWriter& writer, const AuditEntry& entry) {
    writer.begin_object();
    writer.write("revision", static_cast<i64>(entry.revision));
    write_stable_id(writer, "object_id", entry.object_id);
    writer.write("property", entry.property);
    writer.write("action", entry.action);
    writer.write("actor", entry.actor);
    writer.write("before_value", entry.before_value);
    writer.write("after_value", entry.after_value);
    writer.write("detail", entry.detail);
    writer.write("timestamp_ms", entry.timestamp_ms);
    writer.end_object();
}

Result<AuditEntry> parse_audit_entry(JsonReader& reader) {
    AuditEntry entry;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "revision") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            entry.revision = static_cast<u64>(parsed.value());
            return {};
        }
        if (key == "object_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            entry.object_id = parsed.value();
            return {};
        }
        if (key == "timestamp_ms") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            entry.timestamp_ms = parsed.value();
            return {};
        }
        if (key == "property" || key == "action" || key == "actor" || key == "before_value" ||
            key == "after_value" || key == "detail") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "property") entry.property = parsed.value();
            else if (key == "action") entry.action = parsed.value();
            else if (key == "actor") entry.actor = parsed.value();
            else if (key == "before_value") entry.before_value = parsed.value();
            else if (key == "after_value") entry.after_value = parsed.value();
            else entry.detail = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return entry;
}

void write_diagnostic(JsonWriter& writer, const Diagnostic& diagnostic) {
    writer.begin_object();
    writer.write("severity", static_cast<i64>(diagnostic.severity));
    write_status(writer, "status", diagnostic.status);
    writer.key("address");
    write_parameter_address(writer, diagnostic.address);
    writer.write("stage", diagnostic.stage);
    writer.write("message", diagnostic.message);
    writer.write("recoverable", diagnostic.recoverable);
    writer.write("recovered", diagnostic.recovered);
    writer.write("revision", static_cast<i64>(diagnostic.revision));
    writer.write("timestamp_ms", diagnostic.timestamp_ms);
    writer.end_object();
}

Result<Diagnostic> parse_diagnostic(JsonReader& reader) {
    Diagnostic diagnostic;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "severity") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            diagnostic.severity = static_cast<expr::DiagnosticSeverity>(parsed.value());
            return {};
        }
        if (key == "status") {
            auto parsed_status = Status{};
            auto parsed = parse_status(object_reader, token, key, parsed_status);
            if (!parsed.ok()) return parsed.error();
            diagnostic.status = std::move(parsed_status);
            return {};
        }
        if (key == "address" && token == Token::ObjectBegin) {
            auto parsed = parse_parameter_address(object_reader);
            if (!parsed.ok()) return parsed.error();
            diagnostic.address = parsed.value();
            return {};
        }
        if (key == "recoverable" || key == "recovered") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "recoverable") diagnostic.recoverable = parsed.value();
            else diagnostic.recovered = parsed.value();
            return {};
        }
        if (key == "revision" || key == "timestamp_ms") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "revision") diagnostic.revision = static_cast<u64>(parsed.value());
            else diagnostic.timestamp_ms = parsed.value();
            return {};
        }
        if (key == "stage" || key == "message") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "stage") diagnostic.stage = parsed.value();
            else diagnostic.message = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return diagnostic;
}

void write_version_snapshot(JsonWriter& writer, const VersionSnapshot& snapshot) {
    writer.begin_object();
    write_stable_id(writer, "version_id", snapshot.version_id);
    write_stable_id(writer, "parent_version_id", snapshot.parent_version_id);
    writer.write("source_revision", static_cast<i64>(snapshot.source_revision));
    write_semantic_version(writer, "schema_version", snapshot.schema_version);
    writer.write("label", snapshot.label);
    writer.write("actor", snapshot.actor);
    writer.write("summary", snapshot.summary);
    writer.write("created_at_ms", snapshot.created_at_ms);
    writer.write("object_count", static_cast<i64>(snapshot.object_count));
    writer.write("channel_count", static_cast<i64>(snapshot.channel_count));
    writer.end_object();
}

Result<VersionSnapshot> parse_version_snapshot(JsonReader& reader) {
    VersionSnapshot snapshot;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "version_id" || key == "parent_version_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "version_id") snapshot.version_id = parsed.value();
            else snapshot.parent_version_id = parsed.value();
            return {};
        }
        if (key == "schema_version") {
            auto parsed = parse_semantic_version(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            snapshot.schema_version = parsed.value();
            return {};
        }
        if (key == "source_revision" || key == "created_at_ms" || key == "object_count" || key == "channel_count") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "source_revision") snapshot.source_revision = static_cast<u64>(parsed.value());
            else if (key == "created_at_ms") snapshot.created_at_ms = parsed.value();
            else if (key == "object_count") snapshot.object_count = static_cast<u32>(parsed.value());
            else snapshot.channel_count = static_cast<u32>(parsed.value());
            return {};
        }
        if (key == "label" || key == "actor" || key == "summary") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "label") snapshot.label = parsed.value();
            else if (key == "actor") snapshot.actor = parsed.value();
            else snapshot.summary = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return snapshot;
}

void write_recovery_point(JsonWriter& writer, const RecoveryPoint& point) {
    writer.begin_object();
    write_stable_id(writer, "recovery_id", point.recovery_id);
    write_stable_id(writer, "source_version_id", point.source_version_id);
    writer.write("source_revision", static_cast<i64>(point.source_revision));
    writer.write("reason", point.reason);
    writer.write("actor", point.actor);
    writer.write("summary", point.summary);
    writer.write("created_at_ms", point.created_at_ms);
    writer.write("diagnostic_count", static_cast<i64>(point.diagnostic_count));
    writer.write("object_count", static_cast<i64>(point.object_count));
    writer.write("channel_count", static_cast<i64>(point.channel_count));
    writer.write("auto_generated", point.auto_generated);
    writer.end_object();
}

Result<RecoveryPoint> parse_recovery_point(JsonReader& reader) {
    RecoveryPoint point;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "recovery_id" || key == "source_version_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "recovery_id") point.recovery_id = parsed.value();
            else point.source_version_id = parsed.value();
            return {};
        }
        if (key == "source_revision" || key == "created_at_ms" || key == "diagnostic_count" ||
            key == "object_count" || key == "channel_count") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "source_revision") point.source_revision = static_cast<u64>(parsed.value());
            else if (key == "created_at_ms") point.created_at_ms = parsed.value();
            else if (key == "diagnostic_count") point.diagnostic_count = static_cast<u32>(parsed.value());
            else if (key == "object_count") point.object_count = static_cast<u32>(parsed.value());
            else point.channel_count = static_cast<u32>(parsed.value());
            return {};
        }
        if (key == "auto_generated") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            point.auto_generated = parsed.value();
            return {};
        }
        if (key == "reason" || key == "actor" || key == "summary") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "reason") point.reason = parsed.value();
            else if (key == "actor") point.actor = parsed.value();
            else point.summary = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return point;
}

void write_governance_rules(JsonWriter& writer, const GovernanceRules& rules) {
    writer.begin_object();
    write_semantic_version(writer, "schema_version", rules.schema_version);
    writer.write("require_project_binding", rules.require_project_binding);
    writer.write("require_valid_lifecycle_routes", rules.require_valid_lifecycle_routes);
    writer.write("require_valid_bridges", rules.require_valid_bridges);
    writer.write("auto_checkpoint_destructive_edits", rules.auto_checkpoint_destructive_edits);
    writer.write("auto_checkpoint_restore", rules.auto_checkpoint_restore);
    writer.write("validate_before_batch", rules.validate_before_batch);
    writer.end_object();
}

Result<GovernanceRules> parse_governance_rules(JsonReader& reader) {
    GovernanceRules rules;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "schema_version") {
            auto parsed = parse_semantic_version(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            rules.schema_version = parsed.value();
            return {};
        }
        if (key == "require_project_binding" || key == "require_valid_lifecycle_routes" ||
            key == "require_valid_bridges" || key == "auto_checkpoint_destructive_edits" ||
            key == "auto_checkpoint_restore" || key == "validate_before_batch") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "require_project_binding") rules.require_project_binding = parsed.value();
            else if (key == "require_valid_lifecycle_routes") rules.require_valid_lifecycle_routes = parsed.value();
            else if (key == "require_valid_bridges") rules.require_valid_bridges = parsed.value();
            else if (key == "auto_checkpoint_destructive_edits") rules.auto_checkpoint_destructive_edits = parsed.value();
            else if (key == "auto_checkpoint_restore") rules.auto_checkpoint_restore = parsed.value();
            else rules.validate_before_batch = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return rules;
}

void write_evaluation_options(JsonWriter& writer, const EvaluationOptions& options) {
    writer.begin_object();
    writer.write("time", options.time);
    writer.write("frame", options.frame);
    writer.write("fps", options.fps);
    writer.write("duration", options.duration);
    writer.write("speed", options.speed);
    writer.write("recover_on_error", options.recover_on_error);
    writer.end_object();
}

Result<EvaluationOptions> parse_evaluation_options(JsonReader& reader) {
    EvaluationOptions options;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "recover_on_error") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            options.recover_on_error = parsed.value();
            return {};
        }
        if (key == "time" || key == "frame" || key == "fps" || key == "duration" || key == "speed") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "time") options.time = parsed.value();
            else if (key == "frame") options.frame = parsed.value();
            else if (key == "fps") options.fps = parsed.value();
            else if (key == "duration") options.duration = parsed.value();
            else options.speed = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    return options;
}

void write_param_value_map(JsonWriter& writer,
                           std::string_view key,
                           const std::unordered_map<std::string, expr::ParamValue>& values) {
    writer.key(key);
    writer.begin_array();
    std::vector<std::pair<std::string, expr::ParamValue>> ordered(values.begin(), values.end());
    std::sort(ordered.begin(), ordered.end(), [](const auto& lhs, const auto& rhs) {
        return lhs.first < rhs.first;
    });
    for (const auto& [entry_key, value] : ordered) {
        writer.begin_object();
        writer.write("key", entry_key);
        writer.key("value");
        write_param_value(writer, value);
        writer.end_object();
    }
    writer.end_array();
}

Result<std::unordered_map<std::string, expr::ParamValue>> parse_param_value_map(JsonReader& reader) {
    std::unordered_map<std::string, expr::ParamValue> values;
    HOLA_TRY(read_array_items(reader, [&](Token token, JsonReader& array_reader) -> Result<void> {
        if (token != Token::ObjectBegin) {
            return Status::parse_error("expected value map entry", std::string(kAnimationObjectModelIoDomain));
        }

        std::string key;
        expr::ParamValue value;
        HOLA_TRY(read_object_fields(array_reader, [&](const std::string& field,
                                                     Token value_token,
                                                     JsonReader& object_reader) -> Result<void> {
            if (field == "key") {
                auto parsed = require_string(object_reader, value_token, field);
                if (!parsed.ok()) return parsed.error();
                key = parsed.value();
                return {};
            }
            if (field == "value" && value_token == Token::ObjectBegin) {
                auto parsed = parse_param_value(object_reader);
                if (!parsed.ok()) return parsed.error();
                value = parsed.value();
                return {};
            }
            return skip_json_value(object_reader, value_token);
        }));

        values[std::move(key)] = std::move(value);
        return {};
    }));
    return values;
}

void write_batch_request(JsonWriter& writer, const BatchRequest& request) {
    writer.begin_object();
    writer.key("targets");
    writer.begin_array();
    for (const auto& target : request.targets) {
        write_parameter_address(writer, target);
    }
    writer.end_array();
    writer.key("options");
    write_evaluation_options(writer, request.options);
    writer.write("include_all_if_empty", request.include_all_if_empty);
    writer.write("create_recovery_point", request.create_recovery_point);
    writer.write("validate_before_execute", request.validate_before_execute);
    writer.write("actor", request.actor);
    writer.write("label", request.label);
    writer.end_object();
}

Result<BatchRequest> parse_batch_request(JsonReader& reader) {
    BatchRequest request;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "targets" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected batch target address", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_parameter_address(array_reader);
                if (!parsed.ok()) return parsed.error();
                request.targets.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "options" && token == Token::ObjectBegin) {
            auto parsed = parse_evaluation_options(object_reader);
            if (!parsed.ok()) return parsed.error();
            request.options = parsed.value();
            return {};
        }
        if (key == "include_all_if_empty" || key == "create_recovery_point" || key == "validate_before_execute") {
            auto parsed = require_bool(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "include_all_if_empty") request.include_all_if_empty = parsed.value();
            else if (key == "create_recovery_point") request.create_recovery_point = parsed.value();
            else request.validate_before_execute = parsed.value();
            return {};
        }
        if (key == "actor" || key == "label") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "actor") request.actor = parsed.value();
            else request.label = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    request.targets = normalize_batch_targets_for_io(request.targets);
    return request;
}

void write_batch_report(JsonWriter& writer, const BatchReport& report) {
    writer.begin_object();
    writer.key("targets");
    writer.begin_array();
    for (const auto& target : report.targets) {
        write_parameter_address(writer, target);
    }
    writer.end_array();
    write_param_value_map(writer, "values", report.values);
    writer.key("diagnostics");
    writer.begin_array();
    for (const auto& diagnostic : report.diagnostics) {
        write_diagnostic(writer, diagnostic);
    }
    writer.end_array();
    write_status(writer, "status", report.status);
    writer.write("label", report.label);
    writer.write("evaluated_count", static_cast<i64>(report.evaluated_count));
    writer.write("recovered_count", static_cast<i64>(report.recovered_count));
    writer.write("started_at_ms", report.started_at_ms);
    writer.write("finished_at_ms", report.finished_at_ms);
    writer.end_object();
}

Result<BatchReport> parse_batch_report(JsonReader& reader) {
    BatchReport report;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "targets" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected batch report target address", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_parameter_address(array_reader);
                if (!parsed.ok()) return parsed.error();
                report.targets.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "values" && token == Token::ArrayBegin) {
            auto parsed = parse_param_value_map(object_reader);
            if (!parsed.ok()) return parsed.error();
            report.values = std::move(parsed.value());
            return {};
        }
        if (key == "diagnostics" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected diagnostic object", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_diagnostic(array_reader);
                if (!parsed.ok()) return parsed.error();
                report.diagnostics.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "status") {
            auto parsed_status = Status{};
            auto parsed = parse_status(object_reader, token, key, parsed_status);
            if (!parsed.ok()) return parsed.error();
            report.status = std::move(parsed_status);
            return {};
        }
        if (key == "label") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            report.label = parsed.value();
            return {};
        }
        if (key == "evaluated_count" || key == "recovered_count") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "evaluated_count") report.evaluated_count = static_cast<u32>(parsed.value());
            else report.recovered_count = static_cast<u32>(parsed.value());
            return {};
        }
        if (key == "started_at_ms" || key == "finished_at_ms") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "started_at_ms") report.started_at_ms = parsed.value();
            else report.finished_at_ms = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    report.targets = normalize_batch_targets_for_io(report.targets);
    report.evaluated_count = static_cast<u32>(report.values.size());
    return report;
}

void write_background_task(JsonWriter& writer, const BackgroundTask& task) {
    writer.begin_object();
    write_stable_id(writer, "task_id", task.task_id);
    writer.write("name", task.name);
    writer.write("state", static_cast<i64>(task.state));
    writer.key("request");
    write_batch_request(writer, task.request);
    if (task.report.has_value()) {
        writer.key("report");
        write_batch_report(writer, task.report.value());
    } else {
        writer.write_null("report");
    }
    writer.write("progress", static_cast<f64>(task.progress));
    writer.write("processed_targets", static_cast<i64>(task.processed_targets));
    writer.write("total_targets", static_cast<i64>(task.total_targets));
    writer.write("created_at_ms", task.created_at_ms);
    writer.write("started_at_ms", task.started_at_ms);
    writer.write("finished_at_ms", task.finished_at_ms);
    writer.write("last_error", task.last_error);
    writer.end_object();
}

Result<BackgroundTask> parse_background_task(JsonReader& reader) {
    BackgroundTask task;
    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "task_id") {
            auto parsed = parse_stable_id(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            task.task_id = parsed.value();
            return {};
        }
        if (key == "state") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            task.state = static_cast<BackgroundTaskState>(parsed.value());
            return {};
        }
        if (key == "request" && token == Token::ObjectBegin) {
            auto parsed = parse_batch_request(object_reader);
            if (!parsed.ok()) return parsed.error();
            task.request = parsed.value();
            return {};
        }
        if (key == "report") {
            if (token == Token::Null) {
                task.report.reset();
                return {};
            }
            if (token != Token::ObjectBegin) {
                return Status::parse_error("expected batch report object", std::string(kAnimationObjectModelIoDomain));
            }
            auto parsed = parse_batch_report(object_reader);
            if (!parsed.ok()) return parsed.error();
            task.report = parsed.value();
            return {};
        }
        if (key == "name" || key == "last_error") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "name") task.name = parsed.value();
            else task.last_error = parsed.value();
            return {};
        }
        if (key == "progress") {
            auto parsed = require_f64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            task.progress = static_cast<f32>(parsed.value());
            return {};
        }
        if (key == "processed_targets" || key == "total_targets") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "processed_targets") task.processed_targets = static_cast<u32>(parsed.value());
            else task.total_targets = static_cast<u32>(parsed.value());
            return {};
        }
        if (key == "created_at_ms" || key == "started_at_ms" || key == "finished_at_ms") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "created_at_ms") task.created_at_ms = parsed.value();
            else if (key == "started_at_ms") task.started_at_ms = parsed.value();
            else task.finished_at_ms = parsed.value();
            return {};
        }
        return skip_json_value(object_reader, token);
    }));
    task.request.targets = normalize_batch_targets_for_io(task.request.targets);
    if (task.report.has_value()) {
        task.report->targets = normalize_batch_targets_for_io(task.report->targets);
        task.report->evaluated_count = static_cast<u32>(task.report->values.size());
        task.processed_targets = task.report->evaluated_count;
        task.total_targets = static_cast<u32>(task.report->targets.size());
        if (task.state == BackgroundTaskState::Completed) {
            task.progress = 1.0f;
        }
    } else if (!task.request.targets.empty()) {
        task.total_targets = static_cast<u32>(task.request.targets.size());
    }
    return task;
}

} // namespace

Result<std::string> ObjectModel::to_json() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("kind", "hola.animation.ObjectModel");
    write_semantic_version(writer, "schema_version", schema_version());
    writer.key("governance_rules");
    write_governance_rules(writer, governance_rules_);
    writer.write("revision", static_cast<i64>(revision_));
    writer.write("last_recovery_count", static_cast<i64>(last_recovery_count_));

    writer.key("objects");
    writer.begin_array();
    for (const auto& object_id : object_ids()) {
        const auto* object = find_object(object_id);
        if (object != nullptr) {
            write_animation_object(writer, *object);
        }
    }
    writer.end_array();

    writer.key("diagnostics");
    writer.begin_array();
    for (const auto& diagnostic : diagnostics_) {
        write_diagnostic(writer, diagnostic);
    }
    writer.end_array();

    writer.key("audit_log");
    writer.begin_array();
    for (const auto& entry : audit_log_) {
        write_audit_entry(writer, entry);
    }
    writer.end_array();

    writer.key("versions");
    writer.begin_array();
    for (const auto& version : versions_) {
        write_version_snapshot(writer, version);
    }
    writer.end_array();

    writer.key("recovery_points");
    writer.begin_array();
    for (const auto& point : recovery_points_) {
        write_recovery_point(writer, point);
    }
    writer.end_array();

    writer.key("version_payloads");
    writer.begin_array();
    for (const auto& version : versions_) {
        const auto payload_it = version_payloads_.find(version.version_id);
        if (payload_it == version_payloads_.end()) {
            continue;
        }

        writer.begin_object();
        write_stable_id(writer, "version_id", version.version_id);
        writer.key("objects");
        writer.begin_array();
        for (const auto& object : payload_it->second.objects) {
            write_animation_object(writer, object);
        }
        writer.end_array();
        writer.end_object();
    }
    writer.end_array();

    writer.key("recovery_payloads");
    writer.begin_array();
    for (const auto& point : recovery_points_) {
        const auto payload_it = recovery_payloads_.find(point.recovery_id);
        if (payload_it == recovery_payloads_.end()) {
            continue;
        }

        writer.begin_object();
        write_stable_id(writer, "recovery_id", point.recovery_id);
        writer.key("objects");
        writer.begin_array();
        for (const auto& object : payload_it->second.objects) {
            write_animation_object(writer, object);
        }
        writer.end_array();
        writer.end_object();
    }
    writer.end_array();

    writer.end_object();
    return writer.to_string();
}

Result<void> ObjectModel::from_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            "expected animation object model JSON object",
            std::string(kAnimationObjectModelIoDomain));
    }

    std::vector<AnimationObject> objects;
    std::vector<Diagnostic> diagnostics;
    std::vector<AuditEntry> audit_log;
    std::vector<VersionSnapshot> versions;
    std::vector<RecoveryPoint> recovery_points;
    std::unordered_map<StableId, std::vector<AnimationObject>, StableIdHash> version_payloads;
    std::unordered_map<StableId, std::vector<AnimationObject>, StableIdHash> recovery_payloads;
    GovernanceRules governance_rules;
    SemanticVersion persisted_schema;
    u64 revision = 0;
    u32 last_recovery_count = 0;
    bool has_kind = false;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "kind") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (parsed.value() != "hola.animation.ObjectModel") {
                return Status::parse_error(
                    "unexpected animation object model kind: " + parsed.value(),
                    std::string(kAnimationObjectModelIoDomain));
            }
            has_kind = true;
            return {};
        }
        if (key == "schema_version") {
            auto parsed = parse_semantic_version(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            persisted_schema = parsed.value();
            return {};
        }
        if (key == "governance_rules" && token == Token::ObjectBegin) {
            auto parsed = parse_governance_rules(object_reader);
            if (!parsed.ok()) return parsed.error();
            governance_rules = parsed.value();
            return {};
        }
        if (key == "revision" || key == "last_recovery_count") {
            auto parsed = require_i64(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (key == "revision") revision = static_cast<u64>(parsed.value());
            else last_recovery_count = static_cast<u32>(parsed.value());
            return {};
        }
        if (key == "objects" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected animation object payload", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_animation_object(array_reader);
                if (!parsed.ok()) return parsed.error();
                objects.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "diagnostics" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected diagnostic payload", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_diagnostic(array_reader);
                if (!parsed.ok()) return parsed.error();
                diagnostics.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "audit_log" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected audit payload", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_audit_entry(array_reader);
                if (!parsed.ok()) return parsed.error();
                audit_log.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "versions" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected version payload", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_version_snapshot(array_reader);
                if (!parsed.ok()) return parsed.error();
                versions.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if (key == "recovery_points" && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected recovery payload", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_recovery_point(array_reader);
                if (!parsed.ok()) return parsed.error();
                recovery_points.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        if ((key == "version_payloads" || key == "recovery_payloads") && token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected snapshot payload", std::string(kAnimationObjectModelIoDomain));
                }

                StableId payload_id;
                std::vector<AnimationObject> payload_objects;
                HOLA_TRY(read_object_fields(array_reader, [&](const std::string& field,
                                                             Token value_token,
                                                             JsonReader& payload_reader) -> Result<void> {
                    if (field == "version_id" || field == "recovery_id") {
                        auto parsed = parse_stable_id(payload_reader, value_token, field);
                        if (!parsed.ok()) return parsed.error();
                        payload_id = parsed.value();
                        return {};
                    }
                    if (field == "objects" && value_token == Token::ArrayBegin) {
                        HOLA_TRY(read_array_items(payload_reader, [&](Token object_token, JsonReader& object_array_reader) -> Result<void> {
                            if (object_token != Token::ObjectBegin) {
                                return Status::parse_error("expected animation object payload", std::string(kAnimationObjectModelIoDomain));
                            }
                            auto parsed = parse_animation_object(object_array_reader);
                            if (!parsed.ok()) return parsed.error();
                            payload_objects.push_back(parsed.value());
                            return {};
                        }));
                        return {};
                    }
                    return skip_json_value(payload_reader, value_token);
                }));

                if (key == "version_payloads") version_payloads[payload_id] = std::move(payload_objects);
                else recovery_payloads[payload_id] = std::move(payload_objects);
                return {};
            }));
            return {};
        }
        return skip_json_value(object_reader, token);
    }));

    if (!has_kind) {
        return Status::parse_error(
            "animation object model JSON missing kind",
            std::string(kAnimationObjectModelIoDomain));
    }

    (void)persisted_schema;
    objects_.clear();
    for (const auto& object : objects) {
        objects_[object.object_id] = std::make_shared<AnimationObject>(object);
    }

    auto parsed_diagnostics = std::move(diagnostics);
    audit_log_ = std::move(audit_log);
    versions_ = std::move(versions);
    recovery_points_ = std::move(recovery_points);
    version_payloads_.clear();
    recovery_payloads_.clear();
    for (auto& [id, payload_objects] : version_payloads) {
        version_payloads_[id] = CapturedState{std::move(payload_objects)};
    }
    for (auto& [id, payload_objects] : recovery_payloads) {
        recovery_payloads_[id] = CapturedState{std::move(payload_objects)};
    }
    governance_rules_ = std::move(governance_rules);
    revision_ = revision;
    last_recovery_count_ = last_recovery_count;

    alias_index_.clear();
    runtime_.clear();
    rebuild_runtime_from_objects();
    diagnostics_ = std::move(parsed_diagnostics);
    return {};
}

Result<void> ObjectModel::save_to_json(std::string_view path) const {
    const auto json = to_json();
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path, json.value());
}

Result<void> ObjectModel::load_from_json(std::string_view path) {
    const auto payload = io::read_text_file(path);
    if (!payload.ok()) {
        return payload.error();
    }
    return from_json(payload.value());
}

Result<std::string> BackgroundQueue::to_json() const {
    JsonWriter writer;
    writer.begin_object();
    writer.write("kind", "hola.animation.BackgroundQueue");

    auto write_task_array = [&](std::string_view key, const auto& tasks) {
        writer.key(key);
        writer.begin_array();
        for (const auto& task : tasks) {
            write_background_task(writer, task);
        }
        writer.end_array();
    };

    write_task_array("pending", pending_);
    write_task_array("completed", completed_);
    write_task_array("failed", failed_);
    write_task_array("cancelled", cancelled_);
    writer.end_object();
    return writer.to_string();
}

Result<void> BackgroundQueue::from_json(std::string_view json) {
    JsonReader reader(json);
    if (reader.next() != Token::ObjectBegin) {
        return Status::parse_error(
            "expected background queue JSON object",
            std::string(kAnimationObjectModelIoDomain));
    }

    std::deque<BackgroundTask> pending;
    std::vector<BackgroundTask> completed;
    std::vector<BackgroundTask> failed;
    std::vector<BackgroundTask> cancelled;
    bool has_kind = false;

    HOLA_TRY(read_object_fields(reader, [&](const std::string& key,
                                           Token token,
                                           JsonReader& object_reader) -> Result<void> {
        if (key == "kind") {
            auto parsed = require_string(object_reader, token, key);
            if (!parsed.ok()) return parsed.error();
            if (parsed.value() != "hola.animation.BackgroundQueue") {
                return Status::parse_error(
                    "unexpected background queue kind: " + parsed.value(),
                    std::string(kAnimationObjectModelIoDomain));
            }
            has_kind = true;
            return {};
        }
        if ((key == "pending" || key == "completed" || key == "failed" || key == "cancelled") &&
            token == Token::ArrayBegin) {
            HOLA_TRY(read_array_items(object_reader, [&](Token item_token, JsonReader& array_reader) -> Result<void> {
                if (item_token != Token::ObjectBegin) {
                    return Status::parse_error("expected background task payload", std::string(kAnimationObjectModelIoDomain));
                }
                auto parsed = parse_background_task(array_reader);
                if (!parsed.ok()) return parsed.error();
                if (key == "pending") pending.push_back(parsed.value());
                else if (key == "completed") completed.push_back(parsed.value());
                else if (key == "failed") failed.push_back(parsed.value());
                else cancelled.push_back(parsed.value());
                return {};
            }));
            return {};
        }
        return skip_json_value(object_reader, token);
    }));

    if (!has_kind) {
        return Status::parse_error(
            "background queue JSON missing kind",
            std::string(kAnimationObjectModelIoDomain));
    }

    pending_ = std::move(pending);
    completed_ = std::move(completed);
    failed_ = std::move(failed);
    cancelled_ = std::move(cancelled);
    return {};
}

Result<void> BackgroundQueue::save_to_json(std::string_view path) const {
    const auto json = to_json();
    if (!json.ok()) {
        return json.error();
    }
    return io::write_text_file(path, json.value());
}

Result<void> BackgroundQueue::load_from_json(std::string_view path) {
    const auto payload = io::read_text_file(path);
    if (!payload.ok()) {
        return payload.error();
    }
    return from_json(payload.value());
}

} // namespace hola::animation
