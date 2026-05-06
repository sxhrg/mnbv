#include "ini_parser.hpp"
#include <fstream>
#include <sstream>
#include <cctype>

namespace hala {
namespace config {

std::map<std::string, ConfigValue> IniParser::parse_file(const std::string& file_path) {
    std::ifstream file(file_path);
    if (!file) {
        throw ParseException("Failed to open file: " + file_path);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse_string(buffer.str());
}

std::map<std::string, ConfigValue> IniParser::parse_string(const std::string& ini_str) {
    std::map<std::string, ConfigValue> result;

    std::istringstream stream(ini_str);
    std::string line;
    std::string current_section;

    while (std::getline(stream, line)) {
        // Trim whitespace
        line = trim(line);

        // Skip empty lines and comments
        if (line.empty() || line[0] == ';' || line[0] == '#') {
            continue;
        }

        // Check for section header
        if (line[0] == '[' && line[line.length() - 1] == ']') {
            current_section = line.substr(1, line.length() - 2);
            continue;
        }

        // Parse key-value pair
        size_t eq_pos = line.find('=');
        if (eq_pos == std::string::npos) {
            continue;
        }

        std::string key = trim(line.substr(0, eq_pos));
        std::string value_str = trim(line.substr(eq_pos + 1));

        if (key.empty()) {
            continue;
        }

        // Prepend section to key if present
        if (!current_section.empty()) {
            key = current_section + "." + key;
        }

        // Parse the value
        ConfigValue value = parse_value(value_str);
        result[key] = value;
    }

    return result;
}

void IniParser::save_file(const std::string& file_path,
                          const std::map<std::string, ConfigValue>& values) {
    std::ofstream file(file_path);
    if (!file) {
        throw ParseException("Failed to open file for writing: " + file_path);
    }

    file << to_string(values);
}

std::string IniParser::to_string(const std::map<std::string, ConfigValue>& values) {
    std::ostringstream oss;

    // Group by section
    std::map<std::string, std::map<std::string, ConfigValue>> sections;

    for (const auto& [key, value] : values) {
        size_t dot_pos = key.find('.');
        if (dot_pos != std::string::npos) {
            std::string section = key.substr(0, dot_pos);
            std::string param = key.substr(dot_pos + 1);
            sections[section][param] = value;
        } else {
            sections[""][key] = value;
        }
    }

    // Write sections
    for (const auto& [section, params] : sections) {
        if (!section.empty()) {
            oss << "[" << section << "]\n";
        }

        for (const auto& [param, value] : params) {
            oss << param << " = " << value_to_ini(value) << "\n";
        }

        oss << "\n";
    }

    return oss.str();
}

ConfigValue IniParser::parse_value(const std::string& value_str) {
    std::string trimmed = trim(value_str);

    if (trimmed.empty()) {
        return ConfigValue(std::string(""));
    }

    // Remove quotes if present
    if (trimmed.length() >= 2 &&
        ((trimmed[0] == '"' && trimmed[trimmed.length() - 1] == '"') ||
         (trimmed[0] == '\'' && trimmed[trimmed.length() - 1] == '\''))) {
        return ConfigValue(trimmed.substr(1, trimmed.length() - 2));
    }

    // Check for boolean
    if (is_bool(trimmed)) {
        return ConfigValue(trimmed == "true" || trimmed == "yes" ||
                         trimmed == "on" || trimmed == "1");
    }

    // Check for number
    if (is_number(trimmed)) {
        if (trimmed.find('.') != std::string::npos) {
            return ConfigValue(std::stod(trimmed));
        } else {
            return ConfigValue(static_cast<int64_t>(std::stoll(trimmed)));
        }
    }

    return ConfigValue(trimmed);
}

std::string IniParser::trim(const std::string& str) {
    size_t start = 0;
    while (start < str.length() && std::isspace(str[start])) {
        ++start;
    }

    size_t end = str.length();
    while (end > start && std::isspace(str[end - 1])) {
        --end;
    }

    return str.substr(start, end - start);
}

bool IniParser::is_number(const std::string& str) {
    if (str.empty()) return false;

    size_t i = 0;
    if (str[i] == '+' || str[i] == '-') {
        ++i;
    }

    bool has_digit = false;
    bool has_dot = false;

    while (i < str.length()) {
        if (std::isdigit(str[i])) {
            has_digit = true;
        } else if (str[i] == '.' && !has_dot) {
            has_dot = true;
        } else {
            return false;
        }
        ++i;
    }

    return has_digit;
}

bool IniParser::is_bool(const std::string& str) {
    return str == "true" || str == "false" ||
           str == "yes" || str == "no" ||
           str == "on" || str == "off" ||
           str == "1" || str == "0";
}

std::string IniParser::value_to_ini(const ConfigValue& value) {
    return std::visit([](auto&& arg) -> std::string {
        using T = std::decay_t<decltype(arg)>;

        if constexpr (std::is_same_v<T, bool>) {
            return arg ? "true" : "false";
        } else if constexpr (std::is_same_v<T, int64_t>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, double>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, std::string>) {
            // Quote string if it contains special characters
            if (arg.find(' ') != std::string::npos ||
                arg.find('=') != std::string::npos ||
                arg.find(';') != std::string::npos ||
                arg.find('#') != std::string::npos) {
                return "\"" + arg + "\"";
            }
            return arg;
        } else {
            // Arrays not directly supported in INI, convert to comma-separated
            return "[array]";
        }
    }, value);
}

} // namespace config
} // namespace hala
