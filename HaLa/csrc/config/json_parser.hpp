#pragma once

#include "config_types.hpp"
#include <map>
#include <string>

namespace hala {
namespace config {

/**
 * @brief JSON configuration file parser
 */
class JsonParser {
public:
    JsonParser() = default;

    // Parse JSON file and return key-value pairs
    std::map<std::string, ConfigValue> parse_file(const std::string& file_path);

    // Parse JSON string
    std::map<std::string, ConfigValue> parse_string(const std::string& json_str);

    // Save configuration to JSON file
    void save_file(const std::string& file_path, const std::map<std::string, ConfigValue>& values);

    // Convert to JSON string
    std::string to_string(const std::map<std::string, ConfigValue>& values);

private:
    // Helper methods for parsing
    ConfigValue parse_value(const std::string& json, size_t& pos);
    std::string parse_string_value(const std::string& json, size_t& pos);
    double parse_number(const std::string& json, size_t& pos);
    bool parse_bool(const std::string& json, size_t& pos);
    std::vector<ConfigValue> parse_array(const std::string& json, size_t& pos);
    std::map<std::string, ConfigValue> parse_object(const std::string& json, size_t& pos);

    void skip_whitespace(const std::string& json, size_t& pos);
    void expect_char(const std::string& json, size_t& pos, char expected);

    // Helper methods for serialization
    std::string value_to_json(const ConfigValue& value, int indent = 0);
    std::string escape_string(const std::string& str);
};

} // namespace config
} // namespace hala
