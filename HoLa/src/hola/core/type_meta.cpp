// hola/core/type_meta.cpp - runtime type metadata and reflection helpers
#include "hola/core/type_meta.h"

#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <charconv>
#include <cmath>
#include <limits>

namespace {

constexpr std::string_view kTypeMetaDomain = "type_meta";
constexpr hola::i64 kTypeRegistrySchemaVersion = 1;

std::string format_type_id(hola::TypeId id) {
    constexpr char kDigits[] = "0123456789abcdef";
    std::string text(16, '0');
    hola::u64 value = id.hash;
    for (int index = 15; index >= 0; --index) {
        text[static_cast<size_t>(index)] = kDigits[value & 0xF];
        value >>= 4;
    }
    return text;
}

hola::Result<hola::TypeId> parse_type_id(std::string_view text) {
    if (text.empty()) {
        return hola::Status::parse_error("type id cannot be empty", std::string(kTypeMetaDomain));
    }
    if (text.size() > 16) {
        return hola::Status::parse_error("type id must be at most 16 hex digits",
                                         std::string(kTypeMetaDomain));
    }

    hola::u64 value = 0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    auto [ptr, ec] = std::from_chars(begin, end, value, 16);
    if (ec != std::errc{} || ptr != end) {
        return hola::Status::parse_error("invalid type id hex string",
                                         std::string(kTypeMetaDomain));
    }
    return hola::TypeId{value};
}

hola::Result<hola::u32> parse_u32_number(const hola::JsonReader& reader,
                                         std::string_view field_name) {
    const hola::f64 number = reader.number_value();
    if (!std::isfinite(number) || std::floor(number) != number) {
        return hola::Status::parse_error(
            "field '" + std::string(field_name) + "' must be an integer",
            std::string(kTypeMetaDomain));
    }

    if (number < 0.0 ||
        number > static_cast<hola::f64>(std::numeric_limits<hola::u32>::max())) {
        return hola::Status::parse_error(
            "field '" + std::string(field_name) + "' is out of range for u32",
            std::string(kTypeMetaDomain));
    }

    return static_cast<hola::u32>(number);
}

hola::Status skip_unknown_value(hola::JsonReader& reader,
                                hola::JsonReader::Token token,
                                std::string_view field_name) {
    switch (token) {
        case hola::JsonReader::Token::ObjectBegin:
        case hola::JsonReader::Token::ArrayBegin: {
            const auto skipped = reader.skip_value();
            if (!skipped.ok()) {
                return skipped.error().with_context(
                    "failed to skip unknown field '" + std::string(field_name) + "'");
            }
            break;
        }
        case hola::JsonReader::Token::String:
        case hola::JsonReader::Token::Number:
        case hola::JsonReader::Token::Bool:
        case hola::JsonReader::Token::Null:
            break;
        default:
            return hola::Status::parse_error(
                "unexpected token while skipping field '" + std::string(field_name) + "'",
                std::string(kTypeMetaDomain));
    }
    return {};
}

hola::Result<hola::PropertyMeta> parse_property_meta(hola::JsonReader& reader) {
    using Token = hola::JsonReader::Token;

    hola::PropertyMeta property;
    bool saw_name = false;
    bool saw_type_id = false;
    bool saw_offset = false;
    bool saw_size = false;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token == Token::Error) {
            return hola::Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }
        if (token != Token::Key) {
            return hola::Status::parse_error("property metadata expected key",
                                             std::string(kTypeMetaDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == Token::Error) {
            return hola::Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }

        if (key == "name") {
            if (value_token != Token::String) {
                return hola::Status::parse_error("property field 'name' must be a string",
                                                 std::string(kTypeMetaDomain));
            }
            property.name = std::string(reader.string_value());
            saw_name = true;
        } else if (key == "type_id") {
            if (value_token != Token::String) {
                return hola::Status::parse_error("property field 'type_id' must be a string",
                                                 std::string(kTypeMetaDomain));
            }
            auto type_id = parse_type_id(reader.string_value());
            if (!type_id.ok()) {
                return type_id.error().with_context("property type_id");
            }
            property.type_id = type_id.value();
            saw_type_id = true;
        } else if (key == "offset") {
            if (value_token != Token::Number) {
                return hola::Status::parse_error("property field 'offset' must be a number",
                                                 std::string(kTypeMetaDomain));
            }
            auto offset = parse_u32_number(reader, "offset");
            if (!offset.ok()) {
                return offset.error();
            }
            property.offset = offset.value();
            saw_offset = true;
        } else if (key == "size") {
            if (value_token != Token::Number) {
                return hola::Status::parse_error("property field 'size' must be a number",
                                                 std::string(kTypeMetaDomain));
            }
            auto size = parse_u32_number(reader, "size");
            if (!size.ok()) {
                return size.error();
            }
            property.size = size.value();
            saw_size = true;
        } else if (key == "serializable") {
            if (value_token != Token::Bool) {
                return hola::Status::parse_error(
                    "property field 'serializable' must be a bool",
                    std::string(kTypeMetaDomain));
            }
            property.serializable = reader.bool_value();
        } else {
            auto skipped = skip_unknown_value(reader, value_token, key);
            if (!skipped.ok()) {
                return skipped;
            }
        }
    }

    if (!saw_name) {
        return hola::Status::parse_error("property metadata missing required field 'name'",
                                         std::string(kTypeMetaDomain));
    }
    if (!saw_type_id) {
        return hola::Status::parse_error("property metadata missing required field 'type_id'",
                                         std::string(kTypeMetaDomain));
    }
    if (!saw_offset) {
        return hola::Status::parse_error("property metadata missing required field 'offset'",
                                         std::string(kTypeMetaDomain));
    }
    if (!saw_size) {
        return hola::Status::parse_error("property metadata missing required field 'size'",
                                         std::string(kTypeMetaDomain));
    }
    if (!property.type_id.is_valid()) {
        return hola::Status::parse_error("property metadata type_id must be non-zero",
                                         std::string(kTypeMetaDomain));
    }
    if (property.size == 0) {
        return hola::Status::parse_error("property metadata size must be non-zero",
                                         std::string(kTypeMetaDomain));
    }

    return property;
}

} // namespace

namespace hola {

const PropertyMeta* TypeMeta::find_property(std::string_view prop_name) const {
    for (const auto& property : properties) {
        if (property.name == prop_name) {
            return &property;
        }
    }
    return nullptr;
}

Status TypeMeta::serialize(JsonWriter& writer) const {
    if (!id.is_valid()) {
        return Status::invalid_argument("field 'id' must be non-zero",
                                        std::string(kTypeMetaDomain));
    }
    if (size == 0) {
        return Status::invalid_argument("field 'size' must be non-zero",
                                        std::string(kTypeMetaDomain));
    }
    if (alignment == 0) {
        return Status::invalid_argument("field 'alignment' must be non-zero",
                                        std::string(kTypeMetaDomain));
    }

    writer.begin_object();
    writer.write("name", name);
    writer.write("id", format_type_id(id));
    writer.write("size", static_cast<i64>(size));
    writer.write("alignment", static_cast<i64>(alignment));
    writer.write("version", version.to_string());
    writer.write("serializable", serializable);
    writer.key("properties");
    writer.begin_array();
    for (const auto& property : properties) {
        writer.begin_object();
        writer.write("name", property.name);
        writer.write("type_id", format_type_id(property.type_id));
        writer.write("offset", static_cast<i64>(property.offset));
        writer.write("size", static_cast<i64>(property.size));
        writer.write("serializable", property.serializable);
        writer.end_object();
    }
    writer.end_array();
    writer.end_object();
    return {};
}

Result<TypeMeta> TypeMeta::deserialize(JsonReader& reader) {
    using Token = JsonReader::Token;

    if (reader.next() != Token::ObjectBegin) {
        if (reader.has_error()) {
            return Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }
        return Status::parse_error("type metadata must begin with an object",
                                   std::string(kTypeMetaDomain));
    }

    TypeMeta meta;
    bool saw_name = false;
    bool saw_id = false;
    bool saw_size = false;
    bool saw_alignment = false;
    bool saw_version = false;
    bool saw_serializable = false;
    bool saw_properties = false;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("type metadata expected key",
                                       std::string(kTypeMetaDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }

        if (key == "name") {
            if (value_token != Token::String) {
                return Status::parse_error("field 'name' must be a string",
                                           std::string(kTypeMetaDomain));
            }
            meta.name = std::string(reader.string_value());
            saw_name = true;
        } else if (key == "id") {
            if (value_token != Token::String) {
                return Status::parse_error("field 'id' must be a string",
                                           std::string(kTypeMetaDomain));
            }
            auto parsed_id = parse_type_id(reader.string_value());
            if (!parsed_id.ok()) {
                return parsed_id.error().with_context("field 'id'");
            }
            meta.id = parsed_id.value();
            saw_id = true;
        } else if (key == "size") {
            if (value_token != Token::Number) {
                return Status::parse_error("field 'size' must be a number",
                                           std::string(kTypeMetaDomain));
            }
            auto parsed_size = parse_u32_number(reader, "size");
            if (!parsed_size.ok()) {
                return parsed_size.error();
            }
            meta.size = parsed_size.value();
            saw_size = true;
        } else if (key == "alignment") {
            if (value_token != Token::Number) {
                return Status::parse_error("field 'alignment' must be a number",
                                           std::string(kTypeMetaDomain));
            }
            auto parsed_alignment = parse_u32_number(reader, "alignment");
            if (!parsed_alignment.ok()) {
                return parsed_alignment.error();
            }
            meta.alignment = parsed_alignment.value();
            saw_alignment = true;
        } else if (key == "version") {
            if (value_token != Token::String) {
                return Status::parse_error("field 'version' must be a string",
                                           std::string(kTypeMetaDomain));
            }
            auto parsed_version = SemanticVersion::parse(reader.string_value(), kTypeMetaDomain);
            if (!parsed_version.ok()) {
                return parsed_version.error();
            }
            meta.version = parsed_version.value();
            saw_version = true;
        } else if (key == "serializable") {
            if (value_token != Token::Bool) {
                return Status::parse_error("field 'serializable' must be a bool",
                                           std::string(kTypeMetaDomain));
            }
            meta.serializable = reader.bool_value();
            saw_serializable = true;
        } else if (key == "properties") {
            if (value_token != Token::ArrayBegin) {
                return Status::parse_error("field 'properties' must be an array",
                                           std::string(kTypeMetaDomain));
            }
            meta.properties.clear();
            while (true) {
                const auto property_token = reader.next();
                if (property_token == Token::ArrayEnd) {
                    break;
                }
                if (property_token == Token::Error) {
                    return Status::parse_error(reader.error_message(),
                                               std::string(kTypeMetaDomain));
                }
                if (property_token != Token::ObjectBegin) {
                    return Status::parse_error("properties array must contain objects",
                                               std::string(kTypeMetaDomain));
                }
                auto property = parse_property_meta(reader);
                if (!property.ok()) {
                    return property.error();
                }
                meta.properties.push_back(std::move(property.value()));
            }
            saw_properties = true;
        } else {
            auto skipped = skip_unknown_value(reader, value_token, key);
            if (!skipped.ok()) {
                return skipped;
            }
        }
    }

    if (!saw_name) {
        return Status::parse_error("type metadata missing required field 'name'",
                                   std::string(kTypeMetaDomain));
    }
    if (!saw_id) {
        return Status::parse_error("type metadata missing required field 'id'",
                                   std::string(kTypeMetaDomain));
    }
    if (!saw_size) {
        return Status::parse_error("type metadata missing required field 'size'",
                                   std::string(kTypeMetaDomain));
    }
    if (!saw_alignment) {
        return Status::parse_error("type metadata missing required field 'alignment'",
                                   std::string(kTypeMetaDomain));
    }
    if (!saw_version) {
        return Status::parse_error("type metadata missing required field 'version'",
                                   std::string(kTypeMetaDomain));
    }
    if (!saw_serializable) {
        return Status::parse_error("type metadata missing required field 'serializable'",
                                   std::string(kTypeMetaDomain));
    }
    if (!saw_properties) {
        return Status::parse_error("type metadata missing required field 'properties'",
                                   std::string(kTypeMetaDomain));
    }
    if (!meta.id.is_valid()) {
        return Status::parse_error("field 'id' must be non-zero",
                                   std::string(kTypeMetaDomain));
    }
    if (meta.size == 0) {
        return Status::parse_error("field 'size' must be non-zero",
                                   std::string(kTypeMetaDomain));
    }
    if (meta.alignment == 0) {
        return Status::parse_error("field 'alignment' must be non-zero",
                                   std::string(kTypeMetaDomain));
    }

    return meta;
}

TypeRegistry& TypeRegistry::instance() {
    static TypeRegistry registry;
    return registry;
}

Status TypeRegistry::register_type(TypeMeta meta) {
    std::unique_lock lock(mutex_);
    const auto it = by_id_.find(meta.id);
    if (it != by_id_.end()) {
        if (it->second.name != meta.name) {
            return Status::internal(
                "TypeId hash collision: '" + meta.name + "' vs '" + it->second.name + "'",
                "type_meta");
        }
        return Status(
            StatusCode::AlreadyExists,
            "type already registered: " + meta.name,
            "type_meta");
    }

    const auto id = meta.id;
    auto name = meta.name;
    by_id_.emplace(id, std::move(meta));
    by_name_.emplace(std::move(name), id);
    return {};
}

const TypeMeta* TypeRegistry::find_by_id(TypeId id) const {
    std::shared_lock lock(mutex_);
    const auto it = by_id_.find(id);
    return it != by_id_.end() ? &it->second : nullptr;
}

const TypeMeta* TypeRegistry::find_by_name(std::string_view name) const {
    std::shared_lock lock(mutex_);
    const auto by_name_it = by_name_.find(name);
    if (by_name_it == by_name_.end()) {
        return nullptr;
    }

    const auto by_id_it = by_id_.find(by_name_it->second);
    return by_id_it != by_id_.end() ? &by_id_it->second : nullptr;
}

Result<const TypeMeta*> TypeRegistry::find_by_id_or_error(TypeId id) const {
    std::shared_lock lock(mutex_);
    const auto it = by_id_.find(id);
    if (it == by_id_.end()) {
        return Status::not_found(
            "type not found by id: " + std::to_string(id.hash),
            "type_meta");
    }
    return &it->second;
}

Result<const TypeMeta*> TypeRegistry::find_by_name_or_error(std::string_view name) const {
    std::shared_lock lock(mutex_);
    const auto by_name_it = by_name_.find(name);
    if (by_name_it == by_name_.end()) {
        return Status::not_found(
            "type not found by name: " + std::string(name),
            "type_meta");
    }

    const auto by_id_it = by_id_.find(by_name_it->second);
    if (by_id_it == by_id_.end()) {
        return Status::internal(
            "type name lookup out of sync for: " + std::string(name),
            "type_meta");
    }
    return &by_id_it->second;
}

Status TypeRegistry::serialize(JsonWriter& writer) const {
    std::shared_lock lock(mutex_);

    writer.begin_object();
    writer.write("schema_version", kTypeRegistrySchemaVersion);
    writer.key("types");
    writer.begin_array();
    for (const auto& [id, meta] : by_id_) {
        (void)id;
        HOLA_TRY(meta.serialize(writer));
    }
    writer.end_array();
    writer.end_object();
    return {};
}

Result<size_t> TypeRegistry::deserialize(JsonReader& reader, bool clear_existing) {
    using Token = JsonReader::Token;

    if (reader.next() != Token::ObjectBegin) {
        if (reader.has_error()) {
            return Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }
        return Status::parse_error("type registry snapshot must begin with an object",
                                   std::string(kTypeMetaDomain));
    }

    bool saw_schema_version = false;
    bool saw_types = false;
    i64 schema_version = 0;
    std::vector<TypeMeta> parsed_types;

    while (true) {
        const auto token = reader.next();
        if (token == Token::ObjectEnd) {
            break;
        }
        if (token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }
        if (token != Token::Key) {
            return Status::parse_error("type registry snapshot expected key",
                                       std::string(kTypeMetaDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kTypeMetaDomain));
        }

        if (key == "schema_version") {
            if (value_token != Token::Number) {
                return Status::parse_error("field 'schema_version' must be a number",
                                           std::string(kTypeMetaDomain));
            }
            schema_version = reader.integer_value();
            if (reader.number_value() != static_cast<f64>(schema_version) || schema_version <= 0) {
                return Status::parse_error("field 'schema_version' must be a positive integer",
                                           std::string(kTypeMetaDomain));
            }
            saw_schema_version = true;
        } else if (key == "types") {
            if (value_token != Token::ArrayBegin) {
                return Status::parse_error("field 'types' must be an array",
                                           std::string(kTypeMetaDomain));
            }
            while (true) {
                const auto type_token = reader.next();
                if (type_token == Token::ArrayEnd) {
                    break;
                }
                if (type_token == Token::Error) {
                    return Status::parse_error(reader.error_message(),
                                               std::string(kTypeMetaDomain));
                }
                if (type_token != Token::ObjectBegin) {
                    return Status::parse_error("registry 'types' array must contain objects",
                                               std::string(kTypeMetaDomain));
                }
                auto parsed = TypeMeta::deserialize(reader);
                if (!parsed.ok()) {
                    return parsed.error().with_context("registry type entry");
                }
                parsed_types.push_back(std::move(parsed.value()));
            }
            saw_types = true;
        } else {
            HOLA_TRY(skip_unknown_value(reader, value_token, key));
        }
    }

    if (!saw_schema_version) {
        return Status::parse_error("type registry snapshot missing required field 'schema_version'",
                                   std::string(kTypeMetaDomain));
    }
    if (schema_version != kTypeRegistrySchemaVersion) {
        return Status::unsupported(
            "unsupported type registry schema version: " + std::to_string(schema_version),
            std::string(kTypeMetaDomain));
    }
    if (!saw_types) {
        return Status::parse_error("type registry snapshot missing required field 'types'",
                                   std::string(kTypeMetaDomain));
    }

    {
        std::unique_lock lock(mutex_);
        std::unordered_map<TypeId, TypeMeta, TypeIdHash> by_id_backup;
        std::unordered_map<std::string, TypeId, StringHash, std::equal_to<>> by_name_backup;
        if (!clear_existing) {
            by_id_backup = by_id_;
            by_name_backup = by_name_;
        }

        auto apply_type = [&](TypeMeta meta) -> Status {
            const auto it = by_id_.find(meta.id);
            if (it != by_id_.end()) {
                if (it->second.name != meta.name) {
                    return Status::internal(
                        "TypeId hash collision: '" + meta.name + "' vs '" + it->second.name + "'",
                        "type_meta");
                }
                return Status(StatusCode::AlreadyExists,
                              "type already registered: " + meta.name,
                              "type_meta");
            }
            const auto id = meta.id;
            auto name = meta.name;
            by_id_.emplace(id, std::move(meta));
            by_name_.emplace(std::move(name), id);
            return {};
        };

        if (clear_existing) {
            by_id_.clear();
            by_name_.clear();
        }

        for (auto& meta : parsed_types) {
            auto status = apply_type(std::move(meta));
            if (!status.ok()) {
                if (clear_existing) {
                    by_id_.clear();
                    by_name_.clear();
                } else {
                    by_id_ = std::move(by_id_backup);
                    by_name_ = std::move(by_name_backup);
                }
                return status;
            }
        }
    }

    return parsed_types.size();
}

std::vector<const TypeMeta*> TypeRegistry::enumerate() const {
    std::shared_lock lock(mutex_);
    std::vector<const TypeMeta*> result;
    result.reserve(by_id_.size());
    for (const auto& [id, meta] : by_id_) {
        (void)id;
        result.push_back(&meta);
    }
    return result;
}

size_t TypeRegistry::size() const {
    std::shared_lock lock(mutex_);
    return by_id_.size();
}

void TypeRegistry::clear() {
    std::unique_lock lock(mutex_);
    by_id_.clear();
    by_name_.clear();
}

} // namespace hola
