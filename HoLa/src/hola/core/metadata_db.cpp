// hola/core/metadata_db.cpp - metadata store implementation
#include "hola/core/metadata_db.h"

#include "hola/core/file_io.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <chrono>
#include <optional>
#include <cstdio>
#include <mutex>
#include <utility>

namespace hola {

i64 InMemoryMetadataStore::now_timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch());
    return static_cast<i64>(ms.count());
}

Status InMemoryMetadataStore::set(StableId id,
                                  std::string_view key,
                                  MetadataValue value,
                                  std::string_view domain) {
    if (key.empty()) {
        return Status::invalid_argument("metadata key cannot be empty", "metadata_db");
    }

    std::unique_lock lock(mutex_);
    auto& entry = data_[id][std::string(key)];
    entry.object_id = id;
    entry.key = std::string(key);
    entry.value = std::move(value);
    entry.timestamp = now_timestamp();
    entry.domain = std::string(domain);
    return {};
}

Result<MetadataValue> InMemoryMetadataStore::get(StableId id, std::string_view key) {
    std::shared_lock lock(mutex_);
    const auto object_it = data_.find(id);
    if (object_it == data_.end()) {
        return Status::not_found("object not found", "metadata_db");
    }

    const auto key_it = object_it->second.find(std::string(key));
    if (key_it == object_it->second.end()) {
        return Status::not_found("key not found", "metadata_db");
    }

    return key_it->second.value;
}

Status InMemoryMetadataStore::remove(StableId id, std::string_view key) {
    std::unique_lock lock(mutex_);
    const auto object_it = data_.find(id);
    if (object_it == data_.end()) {
        return Status::not_found("object not found", "metadata_db");
    }

    const auto key_it = object_it->second.find(std::string(key));
    if (key_it == object_it->second.end()) {
        return Status::not_found("key not found", "metadata_db");
    }

    object_it->second.erase(key_it);
    if (object_it->second.empty()) {
        data_.erase(object_it);
    }
    return {};
}

bool InMemoryMetadataStore::has(StableId id, std::string_view key) {
    std::shared_lock lock(mutex_);
    const auto object_it = data_.find(id);
    if (object_it == data_.end()) {
        return false;
    }
    return object_it->second.count(std::string(key)) > 0;
}

Result<std::vector<std::string>> InMemoryMetadataStore::list_keys(StableId id) {
    std::shared_lock lock(mutex_);
    const auto object_it = data_.find(id);
    if (object_it == data_.end()) {
        return std::vector<std::string>{};
    }

    std::vector<std::string> keys;
    keys.reserve(object_it->second.size());
    for (const auto& [key, entry] : object_it->second) {
        (void)entry;
        keys.push_back(key);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

Result<std::vector<StableId>> InMemoryMetadataStore::list_objects() {
    std::shared_lock lock(mutex_);
    std::vector<StableId> ids;
    ids.reserve(data_.size());
    for (const auto& [id, entry] : data_) {
        (void)entry;
        ids.push_back(id);
    }
    return ids;
}

Status InMemoryMetadataStore::remove_all(StableId id) {
    std::unique_lock lock(mutex_);
    const auto it = data_.find(id);
    if (it == data_.end()) {
        return Status::not_found("object not found", "metadata_db");
    }
    data_.erase(it);
    return {};
}

i64 InMemoryMetadataStore::count() {
    std::shared_lock lock(mutex_);
    i64 total = 0;
    for (const auto& [id, keys] : data_) {
        (void)id;
        total += static_cast<i64>(keys.size());
    }
    return total;
}

namespace {

const char* value_type_tag(const MetadataValue& value) {
    switch (value.index()) {
        case 0: return "null";
        case 1: return "bool";
        case 2: return "i64";
        case 3: return "f64";
        case 4: return "string";
        case 5: return "blob";
        default: return "null";
    }
}

std::string blob_to_hex(const std::vector<u8>& data) {
    std::string hex;
    hex.reserve(data.size() * 2);
    for (const u8 byte : data) {
        char buffer[4];
        std::snprintf(buffer, sizeof(buffer), "%02x", byte);
        hex += buffer;
    }
    return hex;
}

std::vector<u8> hex_to_blob(std::string_view hex) {
    std::vector<u8> data;
    data.reserve(hex.size() / 2);
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        unsigned int byte = 0;
        const auto token = std::string(hex.substr(i, 2));
        std::sscanf(token.c_str(), "%02x", &byte);
        data.push_back(static_cast<u8>(byte));
    }
    return data;
}

Status parse_value(const std::string& type_tag,
                   JsonReader::Token value_token,
                   JsonReader& reader,
                   MetadataValue& value) {
    if (type_tag == "null") {
        value = std::monostate{};
    } else if (type_tag == "bool") {
        if (value_token != JsonReader::Token::Bool) {
            return Status::parse_error("expected bool value", "metadata_db");
        }
        value = reader.bool_value();
    } else if (type_tag == "i64") {
        if (value_token != JsonReader::Token::Number) {
            return Status::parse_error("expected number value", "metadata_db");
        }
        value = reader.integer_value();
    } else if (type_tag == "f64") {
        if (value_token != JsonReader::Token::Number) {
            return Status::parse_error("expected number value", "metadata_db");
        }
        value = reader.number_value();
    } else if (type_tag == "string") {
        if (value_token != JsonReader::Token::String) {
            return Status::parse_error("expected string value", "metadata_db");
        }
        value = std::string(reader.string_value());
    } else if (type_tag == "blob") {
        if (value_token != JsonReader::Token::String) {
            return Status::parse_error("expected hex string for blob", "metadata_db");
        }
        value = hex_to_blob(reader.string_value());
    } else {
        return Status::parse_error("unknown type tag: " + type_tag, "metadata_db");
    }

    return {};
}

} // namespace

Status InMemoryMetadataStore::save(std::string_view path) {
    std::shared_lock lock(mutex_);

    JsonWriter writer;
    writer.begin_object();
    writer.key("entries");
    writer.begin_array();

    for (const auto& [id, entries] : data_) {
        for (const auto& [key, entry] : entries) {
            (void)key;
            writer.begin_object();
            const auto id_str = id.to_string();
            writer.write("object_id", std::string_view(id_str));
            writer.write("key", std::string_view(entry.key));
            writer.write("type", std::string_view(value_type_tag(entry.value)));
            writer.write("timestamp", entry.timestamp);
            writer.write("domain", std::string_view(entry.domain));

            writer.key("value");
            switch (entry.value.index()) {
                case 0: writer.value_null(); break;
                case 1: writer.value_bool(std::get<bool>(entry.value)); break;
                case 2: writer.value_i64(std::get<i64>(entry.value)); break;
                case 3: writer.value_f64(std::get<f64>(entry.value)); break;
                case 4: writer.value_string(std::get<std::string>(entry.value)); break;
                case 5:
                    writer.value_string(blob_to_hex(std::get<std::vector<u8>>(entry.value)));
                    break;
            }

            writer.end_object();
        }
    }

    writer.end_array();
    writer.end_object();

    const auto write_result = io::write_text_file(path, writer.to_string());
    return write_result.ok() ? Status{} : write_result.error();
}

Status InMemoryMetadataStore::load(std::string_view path) {
    const auto content_result = io::read_text_file(path);
    if (!content_result.ok()) {
        return content_result.error();
    }

    JsonReader reader(content_result.value());
    if (reader.next() != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("expected object", "metadata_db");
    }
    if (reader.next() != JsonReader::Token::Key || reader.string_value() != "entries") {
        return Status::parse_error("expected 'entries' key", "metadata_db");
    }
    if (reader.next() != JsonReader::Token::ArrayBegin) {
        return Status::parse_error("expected array", "metadata_db");
    }

    DataMap staged_data;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ArrayEnd) {
            break;
        }
        if (token != JsonReader::Token::ObjectBegin) {
            return Status::parse_error("expected entry object", "metadata_db");
        }

        std::string object_id;
        std::string entry_key;
        std::string type_tag;
        i64 timestamp = 0;
        std::string domain;
        MetadataValue value;
        bool value_read = false;
        bool deferred_value = false;
        std::string raw_value;

        while (true) {
            const auto field_token = reader.next();
            if (field_token == JsonReader::Token::ObjectEnd) {
                break;
            }
            if (field_token != JsonReader::Token::Key) {
                return Status::parse_error("expected field key", "metadata_db");
            }

            const auto field_name = std::string(reader.string_value());
            if (field_name == "object_id") {
                if (reader.next() != JsonReader::Token::String) {
                    return Status::parse_error("expected string for object_id", "metadata_db");
                }
                object_id = std::string(reader.string_value());
            } else if (field_name == "key") {
                if (reader.next() != JsonReader::Token::String) {
                    return Status::parse_error("expected string for key", "metadata_db");
                }
                entry_key = std::string(reader.string_value());
            } else if (field_name == "type") {
                if (reader.next() != JsonReader::Token::String) {
                    return Status::parse_error("expected string for type", "metadata_db");
                }
                type_tag = std::string(reader.string_value());
            } else if (field_name == "timestamp") {
                if (reader.next() != JsonReader::Token::Number) {
                    return Status::parse_error("expected number for timestamp", "metadata_db");
                }
                timestamp = reader.integer_value();
            } else if (field_name == "domain") {
                if (reader.next() != JsonReader::Token::String) {
                    return Status::parse_error("expected string for domain", "metadata_db");
                }
                domain = std::string(reader.string_value());
            } else if (field_name == "value") {
                const auto value_token = reader.next();
                if (type_tag.empty()) {
                    deferred_value = true;
                    if (value_token == JsonReader::Token::String) {
                        raw_value = std::string(reader.string_value());
                    } else if (value_token == JsonReader::Token::Number) {
                        raw_value = std::to_string(reader.number_value());
                    } else if (value_token == JsonReader::Token::Bool) {
                        raw_value = reader.bool_value() ? "true" : "false";
                    } else {
                        raw_value.clear();
                    }
                } else {
                    const auto status = parse_value(type_tag, value_token, reader, value);
                    if (!status.ok()) {
                        return status;
                    }
                    value_read = true;
                }
            } else {
                reader.skip_value();
            }
        }

        if (deferred_value && !value_read) {
            if (type_tag == "null") {
                value = std::monostate{};
            } else if (type_tag == "bool") {
                value = raw_value == "true";
            } else if (type_tag == "i64") {
                value = static_cast<i64>(std::stoll(raw_value));
            } else if (type_tag == "f64") {
                value = std::stod(raw_value);
            } else if (type_tag == "string") {
                value = raw_value;
            } else if (type_tag == "blob") {
                value = hex_to_blob(raw_value);
            } else {
                return Status::parse_error("unknown type tag: " + type_tag, "metadata_db");
            }
            value_read = true;
        }

        if (object_id.empty() || entry_key.empty() || !value_read) {
            return Status::parse_error("incomplete entry", "metadata_db");
        }

        const auto id_result = StableId::parse(object_id, "metadata_db");
        if (!id_result.ok()) {
            return id_result.error();
        }

        MetadataEntry entry;
        entry.object_id = id_result.value();
        entry.key = entry_key;
        entry.value = std::move(value);
        entry.timestamp = timestamp;
        entry.domain = std::move(domain);

        staged_data[entry.object_id][entry.key] = std::move(entry);
    }

    std::unique_lock lock(mutex_);
    data_ = std::move(staged_data);
    return {};
}

namespace {

std::optional<f64> metadata_numeric_value(const MetadataValue& value) {
    if (const auto* integer = std::get_if<i64>(&value)) {
        return static_cast<f64>(*integer);
    }
    if (const auto* number = std::get_if<f64>(&value)) {
        return *number;
    }
    return std::nullopt;
}

bool metadata_values_equal(const MetadataValue& lhs, const MetadataValue& rhs) {
    if (lhs.index() == rhs.index()) {
        return lhs == rhs;
    }

    const auto lhs_number = metadata_numeric_value(lhs);
    const auto rhs_number = metadata_numeric_value(rhs);
    if (lhs_number.has_value() && rhs_number.has_value()) {
        return *lhs_number == *rhs_number;
    }

    return false;
}

Result<bool> matches_exact_filter(IMetadataStore& store,
                                  StableId object_id,
                                  const MetadataExactMatch& filter) {
    auto value = store.get(object_id, filter.key);
    if (!value.ok()) {
        if (value.error().code() == StatusCode::NotFound) {
            return false;
        }
        return value.error();
    }
    return metadata_values_equal(value.value(), filter.value);
}

Result<bool> matches_numeric_range_filter(IMetadataStore& store,
                                          StableId object_id,
                                          const MetadataNumericRangeMatch& filter) {
    auto value = store.get(object_id, filter.key);
    if (!value.ok()) {
        if (value.error().code() == StatusCode::NotFound) {
            return false;
        }
        return value.error();
    }

    const auto numeric = metadata_numeric_value(value.value());
    if (!numeric.has_value()) {
        return false;
    }

    if (filter.range.minimum.has_value() && *numeric < *filter.range.minimum) {
        return false;
    }
    if (filter.range.maximum.has_value() && *numeric > *filter.range.maximum) {
        return false;
    }
    return true;
}

} // namespace

Result<std::vector<StableId>> query_metadata_objects(IMetadataStore& store,
                                                     const MetadataObjectQuery& query) {
    auto objects = store.list_objects();
    if (!objects.ok()) {
        return objects.error();
    }

    std::vector<StableId> matches;
    matches.reserve(objects.value().size());
    for (const auto& object_id : objects.value()) {
        bool matched = true;
        for (const auto& filter : query.exact_matches) {
            auto current = matches_exact_filter(store, object_id, filter);
            if (!current.ok()) {
                return current.error();
            }
            if (!current.value()) {
                matched = false;
                break;
            }
        }
        if (!matched) {
            continue;
        }
        for (const auto& filter : query.numeric_range_matches) {
            auto current = matches_numeric_range_filter(store, object_id, filter);
            if (!current.ok()) {
                return current.error();
            }
            if (!current.value()) {
                matched = false;
                break;
            }
        }
        if (matched) {
            matches.push_back(object_id);
        }
    }

    return matches;
}

} // namespace hola
