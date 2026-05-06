#pragma once

#include "config_types.hpp"
#include <map>
#include <string>

namespace hala {
namespace config {

/**
 * @brief INI configuration file parser
 */
class IniParser {
public:
    IniParser() = default;

    // Parse INI file and return key-value pairs
    std::map<std::string, ConfigValue> parse_file(const std::string& file_path);

    // Parse INI string
    std::map<std::string, ConfigValue> parse_string(const std::string& ini_str);

    // Save configuration to INI file
    void save_file(const std::string& file_path, const std::map<std::string, ConfigValue>& values);

    // Convert to INI string
    std::string to_string(const std::map<std::string, ConfigValue>& values);

private:
    // Helper methods for parsing
    ConfigValue parse_value(const std::string& value_str);
    std::string trim(const std::string& str);
    bool is_number(const std::string& str);
    bool is_bool(const std::string& str);

    // Helper methods for serialization
    std::string value_to_ini(const ConfigValue& value);
};

} // namespace config
} // namespace hala
