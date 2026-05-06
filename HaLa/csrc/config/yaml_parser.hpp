#pragma once

#include "config_types.hpp"
#include <map>
#include <string>

namespace hala {
namespace config {

/**
 * @brief YAML configuration file parser
 */
class YamlParser {
public:
    YamlParser() = default;

    // Parse YAML file and return key-value pairs
    std::map<std::string, ConfigValue> parse_file(const std::string& file_path);

    // Parse YAML string
    std::map<std::string, ConfigValue> parse_string(const std::string& yaml_str);

    // Save configuration to YAML file
    void save_file(const std::string& file_path, const std::map<std::string, ConfigValue>& values);

    // Convert to YAML string
    std::string to_string(const std::map<std::string, ConfigValue>& values);

private:
    // Helper methods for parsing
    std::map<std::string, ConfigValue> parse_document(const std::string& yaml);
    ConfigValue parse_value(const std::string& value_str);
    std::vector<std::string> parse_array(const std::string& array_str);

    std::string trim(const std::string& str);
    bool is_number(const std::string& str);
    bool is_bool(const std::string& str);

    // Helper methods for serialization
    std::string value_to_yaml(const ConfigValue& value, int indent = 0);
};

} // namespace config
} // namespace hala
