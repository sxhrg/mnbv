// hola/core/config.cpp - hierarchical configuration system implementation
#include "hola/core/config.h"
#include "hola/core/json_reader.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <unordered_set>

namespace hola {

namespace {

constexpr std::string_view kConfigDomain = "config";
constexpr i64 kCurrentConfigSchemaVersion = 1;

Result<Config::Value> parse_scalar_value(JsonReader& reader, JsonReader::Token token) {
    switch (token) {
        case JsonReader::Token::String:
            return Config::Value{std::string(reader.string_value())};
        case JsonReader::Token::Number: {
            const f64 num = reader.number_value();
            const i64 ival = reader.integer_value();
            if (num == static_cast<f64>(ival) && std::floor(num) == num) {
                return Config::Value{ival};
            }
            return Config::Value{num};
        }
        case JsonReader::Token::Bool:
            return Config::Value{reader.bool_value()};
        case JsonReader::Token::Null:
            return Config::Value{std::monostate{}};
        default:
            return Status::parse_error("unexpected scalar token in config", std::string(kConfigDomain));
    }
}

Result<void> skip_value(JsonReader& reader, JsonReader::Token token) {
    if (token == JsonReader::Token::ObjectBegin || token == JsonReader::Token::ArrayBegin) {
        HOLA_TRY(reader.skip_value());
    }
    return {};
}

Result<void> flatten_object(JsonReader& reader,
                            std::string_view prefix,
                            std::unordered_map<std::string, Config::Value>& values);

Result<void> flatten_named_value(JsonReader& reader,
                                 std::string_view key,
                                 JsonReader::Token value_token,
                                 std::unordered_map<std::string, Config::Value>& values) {
    if (value_token == JsonReader::Token::ObjectBegin) {
        return flatten_object(reader, key, values);
    }

    if (value_token == JsonReader::Token::ArrayBegin) {
        return skip_value(reader, value_token);
    }

    auto value = parse_scalar_value(reader, value_token);
    if (!value.ok()) {
        return value.error();
    }
    if (!std::holds_alternative<std::monostate>(value.value())) {
        values[std::string(key)] = std::move(value.value());
    }
    return {};
}

Result<void> flatten_object(JsonReader& reader,
                            std::string_view prefix,
                            std::unordered_map<std::string, Config::Value>& values) {
    while (true) {
        const auto tok = reader.next();
        if (tok == JsonReader::Token::ObjectEnd) {
            return {};
        }
        if (tok == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kConfigDomain));
        }
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("expected key in config object", std::string(kConfigDomain));
        }

        const std::string key(reader.string_value());
        const std::string full_key = prefix.empty() ? key : std::string(prefix) + "." + key;

        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kConfigDomain));
        }

        HOLA_TRY(flatten_named_value(reader, full_key, value_token, values));
    }
}

struct ConfigTreeNode {
    std::optional<Config::Value> value;
    std::map<std::string, ConfigTreeNode> children;
};

std::vector<std::string> split_config_key(std::string_view key) {
    std::vector<std::string> parts;
    std::string current;
    bool saw_delimiter = false;

    for (char ch : key) {
        if (ch == '.') {
            saw_delimiter = true;
            if (current.empty()) {
                return {std::string(key)};
            }
            parts.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }

    if (current.empty()) {
        return {std::string(key)};
    }

    if (!saw_delimiter) {
        return {std::string(key)};
    }

    parts.push_back(std::move(current));
    return parts;
}

Status insert_tree_value(ConfigTreeNode& root,
                         std::string_view full_key,
                         const Config::Value& value) {
    auto parts = split_config_key(full_key);
    ConfigTreeNode* node = &root;
    std::string path;

    for (size_t i = 0; i < parts.size(); ++i) {
        const bool is_leaf = (i + 1 == parts.size());
        if (!path.empty()) {
            path += '.';
        }
        path += parts[i];

        auto& child = node->children[parts[i]];
        if (!is_leaf) {
            if (child.value.has_value()) {
                return Status::serialization_error(
                    "config key tree conflict at '" + path + "'",
                    std::string(kConfigDomain));
            }
            node = &child;
            continue;
        }

        if (!child.children.empty()) {
            return Status::serialization_error(
                "config key tree conflict at '" + path + "'",
                std::string(kConfigDomain));
        }
        child.value = value;
    }

    return {};
}

void write_config_value(JsonWriter& writer, const Config::Value& value) {
    std::visit([&](const auto& v) {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
            writer.value_null();
        } else if constexpr (std::is_same_v<T, bool>) {
            writer.value_bool(v);
        } else if constexpr (std::is_same_v<T, i64>) {
            writer.value_i64(v);
        } else if constexpr (std::is_same_v<T, f64>) {
            writer.value_f64(v);
        } else if constexpr (std::is_same_v<T, std::string>) {
            writer.value_string(v);
        }
    }, value);
}

void write_tree(JsonWriter& writer, const ConfigTreeNode& node) {
    for (const auto& [key, child] : node.children) {
        writer.key(key);
        if (!child.children.empty()) {
            writer.begin_object();
            write_tree(writer, child);
            writer.end_object();
        } else if (child.value.has_value()) {
            write_config_value(writer, *child.value);
        } else {
            writer.begin_object();
            writer.end_object();
        }
    }
}

Result<void> parse_config_document(JsonReader& reader,
                                   std::unordered_map<std::string, Config::Value>& values) {
    bool legacy_mode = false;
    bool versioned_mode = false;
    bool saw_values_object = false;
    i64 schema_version = kCurrentConfigSchemaVersion;

    while (true) {
        const auto token = reader.next();
        if (token == JsonReader::Token::ObjectEnd) {
            if (!versioned_mode) {
                return {};
            }
            if (schema_version <= 0 || schema_version > kCurrentConfigSchemaVersion) {
                return Status::parse_error("config schema_version is outside supported range",
                                           std::string(kConfigDomain));
            }
            if (!saw_values_object) {
                return Status::parse_error("versioned config file is missing values object",
                                           std::string(kConfigDomain));
            }
            return {};
        }
        if (token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kConfigDomain));
        }
        if (token != JsonReader::Token::Key) {
            return Status::parse_error("expected key in config document", std::string(kConfigDomain));
        }

        const std::string key(reader.string_value());
        const auto value_token = reader.next();
        if (value_token == JsonReader::Token::Error) {
            return Status::parse_error(reader.error_message(), std::string(kConfigDomain));
        }

        if (!legacy_mode && key == "schema_version" && value_token == JsonReader::Token::Number) {
            versioned_mode = true;
            schema_version = reader.integer_value();
            continue;
        }

        if (versioned_mode) {
            if (key == "values") {
                if (value_token != JsonReader::Token::ObjectBegin) {
                    return Status::parse_error("versioned config values must be a JSON object",
                                               std::string(kConfigDomain));
                }
                HOLA_TRY(flatten_object(reader, "", values));
                saw_values_object = true;
            } else {
                HOLA_TRY(skip_value(reader, value_token));
            }
            continue;
        }

        legacy_mode = true;
        HOLA_TRY(flatten_named_value(reader, key, value_token, values));
    }
}

} // namespace

Result<void> Config::load_file(std::string_view path, Layer layer) {
    // Read file contents
    std::ifstream file(std::string(path), std::ios::in | std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error(
            std::string("failed to open config file: ") + std::string(path), "config");
    }

    std::ostringstream ss;
    ss << file.rdbuf();
    if (file.bad()) {
        return Status::io_error(
            std::string("failed to read config file: ") + std::string(path), "config");
    }
    std::string content = ss.str();

    // Parse JSON
    JsonReader reader(content);
    auto tok = reader.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("config file must contain a JSON object", std::string(kConfigDomain));
    }

    std::unordered_map<std::string, Value> flattened_values;
    HOLA_TRY(parse_config_document(reader, flattened_values));

    i32 layer_idx = static_cast<i32>(layer);
    std::lock_guard<std::mutex> lock(mutex_);
    layers_[layer_idx].values = std::move(flattened_values);

    return {};
}

Result<void> Config::save_file(std::string_view path) const {
    JsonWriter writer;
    ConfigTreeNode root;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        // Collect all effective key-value pairs
        auto all_keys = keys_unlocked();
        std::sort(all_keys.begin(), all_keys.end());

        for (const auto& k : all_keys) {
            const Value* val = resolve(k);
            if (!val) continue;
            HOLA_TRY(insert_tree_value(root, k, *val));
        }
    }

    writer.begin_object();
    writer.write("schema_version", kCurrentConfigSchemaVersion);
    writer.key("values");
    writer.begin_object();
    write_tree(writer, root);
    writer.end_object();
    writer.end_object();

    std::ofstream file(std::string(path), std::ios::out | std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error(
            std::string("failed to open file for writing: ") + std::string(path), "config");
    }

    file << writer.to_string();
    if (file.bad()) {
        return Status::io_error(
            std::string("failed to write config file: ") + std::string(path), "config");
    }

    return {};
}

void Config::set(std::string_view key, Value value, Layer layer) {
    std::lock_guard<std::mutex> lock(mutex_);
    layers_[static_cast<i32>(layer)].values[std::string(key)] = std::move(value);
}

Config::Value Config::get(std::string_view key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const Value* val = resolve(key);
    if (val) return *val;
    return std::monostate{};
}

bool Config::get_bool(std::string_view key, bool default_val) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const Value* val = resolve(key);
    if (!val) return default_val;
    if (auto* p = std::get_if<bool>(val)) return *p;
    return default_val;
}

i64 Config::get_i64(std::string_view key, i64 default_val) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const Value* val = resolve(key);
    if (!val) return default_val;
    if (auto* p = std::get_if<i64>(val)) return *p;
    // Auto-convert from f64 (truncate)
    if (auto* p = std::get_if<f64>(val)) return static_cast<i64>(*p);
    return default_val;
}

f64 Config::get_f64(std::string_view key, f64 default_val) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const Value* val = resolve(key);
    if (!val) return default_val;
    if (auto* p = std::get_if<f64>(val)) return *p;
    // Auto-convert from i64
    if (auto* p = std::get_if<i64>(val)) return static_cast<f64>(*p);
    return default_val;
}

std::string Config::get_string(std::string_view key, std::string_view default_val) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const Value* val = resolve(key);
    if (!val) return std::string(default_val);
    if (auto* p = std::get_if<std::string>(val)) return *p;
    return std::string(default_val);
}

bool Config::has(std::string_view key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return resolve(key) != nullptr;
}

void Config::remove(std::string_view key, Layer layer) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string k(key);
    layers_[static_cast<i32>(layer)].values.erase(k);
}

void Config::clear_layer(Layer layer) {
    std::lock_guard<std::mutex> lock(mutex_);
    layers_[static_cast<i32>(layer)].values.clear();
}

void Config::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (i32 i = 0; i < NUM_LAYERS; ++i) {
        layers_[i].values.clear();
    }
}

std::vector<std::string> Config::keys() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return keys_unlocked();
}

std::optional<Config::Layer> Config::defined_in(std::string_view key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string k(key);
    for (i32 i = NUM_LAYERS - 1; i >= 0; --i) {
        if (layers_[i].values.count(k)) {
            return static_cast<Layer>(i);
        }
    }
    return std::nullopt;
}

const Config::Value* Config::resolve(std::string_view key) const {
    std::string k(key);
    for (i32 i = NUM_LAYERS - 1; i >= 0; --i) {
        auto it = layers_[i].values.find(k);
        if (it != layers_[i].values.end()) {
            return &it->second;
        }
    }
    return nullptr;
}

std::vector<std::string> Config::keys_unlocked() const {
    std::unordered_set<std::string> seen;
    for (i32 i = 0; i < NUM_LAYERS; ++i) {
        for (const auto& [k, v] : layers_[i].values) {
            seen.insert(k);
        }
    }
    return {seen.begin(), seen.end()};
}

} // namespace hola
