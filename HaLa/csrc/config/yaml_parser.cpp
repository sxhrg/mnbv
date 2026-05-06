#include "yaml_parser.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace hala {
namespace config {

std::map<std::string, ConfigValue> YamlParser::parse_file(const std::string& file_path) {
    std::ifstream file(file_path);
    if (!file) {
        throw ParseException("Failed to open file: " + file_path);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse_string(buffer.str());
}

std::map<std::string, ConfigValue> YamlParser::parse_string(const std::string& yaml_str) {
    return parse_document(yaml_str);
}

void YamlParser::save_file(const std::string& file_path,
                           const std::map<std::string, ConfigValue>& values) {
    std::ofstream file(file_path);
    if (!file) {
        throw ParseException("Failed to open file for writing: " + file_path);
    }

    file << to_string(values);
}

std::string YamlParser::to_string(const std::map<std::string, ConfigValue>& values) {
    std::ostringstream oss;

    for (const auto& [key, value] : values) {
        oss << key << ": " << value_to_yaml(value, 0) << "\n";
    }

    return oss.str();
}

std::map<std::string, ConfigValue> YamlParser::parse_document(const std::string& yaml) {
    std::map<std::string, ConfigValue> result;

    std::istringstream stream(yaml);
    std::string line;

    while (std::getline(stream, line)) {
        // Skip empty lines and comments
        line = trim(line);
        if (line.empty() || line[0] == '#') {
            continue;
        }

        // Find key-value separator
        size_t colon_pos = line.find(':');
        if (colon_pos == std::string::npos) {
            continue;
        }

        std::string key = trim(line.substr(0, colon_pos));
        std::string value_str = trim(line.substr(colon_pos + 1));

        if (key.empty()) {
            continue;
        }

        // Parse the value
        ConfigValue value = parse_value(value_str);
        result[key] = value;
    }

    return result;
}

ConfigValue YamlParser::parse_value(const std::string& value_str) {
    std::string trimmed = trim(value_str);

    if (trimmed.empty() || trimmed == "null" || trimmed == "~") {
        return ConfigValue(std::string(""));
    }

    // Check for array
    if (trimmed[0] == '[' && trimmed[trimmed.length() - 1] == ']') {
        auto arr = parse_array(trimmed.substr(1, trimmed.length() - 2));

        if (arr.empty()) {
            return ConfigValue(std::vector<std::string>());
        }

        // Try to determine array type
        bool all_bool = true, all_int = true, all_float = true;

        for (const auto& elem : arr) {
            std::string elem_trimmed = trim(elem);
            if (!is_bool(elem_trimmed)) all_bool = false;
            if (!is_number(elem_trimmed)) {
                all_int = false;
                all_float = false;
            } else {
                if (elem_trimmed.find('.') != std::string::npos ||
                    elem_trimmed.find('e') != std::string::npos ||
                    elem_trimmed.find('E') != std::string::npos) {
                    all_int = false;
                }
            }
        }

        if (all_bool) {
            std::vector<bool> result;
            for (const auto& elem : arr) {
                std::string elem_trimmed = trim(elem);
                result.push_back(elem_trimmed == "true" || elem_trimmed == "yes" ||
                               elem_trimmed == "on" || elem_trimmed == "1");
            }
            return ConfigValue(result);
        } else if (all_int) {
            std::vector<int64_t> result;
            for (const auto& elem : arr) {
                result.push_back(std::stoll(trim(elem)));
            }
            return ConfigValue(result);
        } else if (all_float) {
            std::vector<double> result;
            for (const auto& elem : arr) {
                result.push_back(std::stod(trim(elem)));
            }
            return ConfigValue(result);
        } else {
            std::vector<std::string> result;
            for (const auto& elem : arr) {
                std::string elem_trimmed = trim(elem);
                // Remove quotes if present
                if (elem_trimmed.length() >= 2 &&
                    ((elem_trimmed[0] == '"' && elem_trimmed[elem_trimmed.length() - 1] == '"') ||
                     (elem_trimmed[0] == '\'' && elem_trimmed[elem_trimmed.length() - 1] == '\''))) {
                    elem_trimmed = elem_trimmed.substr(1, elem_trimmed.length() - 2);
                }
                result.push_back(elem_trimmed);
            }
            return ConfigValue(result);
        }
    }

    // Check for boolean
    if (is_bool(trimmed)) {
        return ConfigValue(trimmed == "true" || trimmed == "yes" ||
                         trimmed == "on" || trimmed == "1");
    }

    // Check for number
    if (is_number(trimmed)) {
        if (trimmed.find('.') != std::string::npos ||
            trimmed.find('e') != std::string::npos ||
            trimmed.find('E') != std::string::npos) {
            return ConfigValue(std::stod(trimmed));
        } else {
            return ConfigValue(static_cast<int64_t>(std::stoll(trimmed)));
        }
    }

    // String value - remove quotes if present
    if (trimmed.length() >= 2 &&
        ((trimmed[0] == '"' && trimmed[trimmed.length() - 1] == '"') ||
         (trimmed[0] == '\'' && trimmed[trimmed.length() - 1] == '\''))) {
        return ConfigValue(trimmed.substr(1, trimmed.length() - 2));
    }

    return ConfigValue(trimmed);
}

std::vector<std::string> YamlParser::parse_array(const std::string& array_str) {
    std::vector<std::string> result;

    std::string current;
    int depth = 0;
    bool in_quotes = false;
    char quote_char = '\0';

    for (char c : array_str) {
        if (!in_quotes) {
            if (c == '"' || c == '\'') {
                in_quotes = true;
                quote_char = c;
                current += c;
            } else if (c == '[' || c == '{') {
                ++depth;
                current += c;
            } else if (c == ']' || c == '}') {
                --depth;
                current += c;
            } else if (c == ',' && depth == 0) {
                if (!current.empty()) {
                    result.push_back(current);
                    current.clear();
                }
            } else {
                current += c;
            }
        } else {
            current += c;
            if (c == quote_char) {
                in_quotes = false;
            }
        }
    }

    if (!current.empty()) {
        result.push_back(current);
    }

    return result;
}

std::string YamlParser::trim(const std::string& str) {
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

bool YamlParser::is_number(const std::string& str) {
    if (str.empty()) return false;

    size_t i = 0;
    if (str[i] == '+' || str[i] == '-') {
        ++i;
    }

    bool has_digit = false;
    bool has_dot = false;
    bool has_exp = false;

    while (i < str.length()) {
        if (std::isdigit(str[i])) {
            has_digit = true;
        } else if (str[i] == '.' && !has_dot && !has_exp) {
            has_dot = true;
        } else if ((str[i] == 'e' || str[i] == 'E') && !has_exp && has_digit) {
            has_exp = true;
            if (i + 1 < str.length() && (str[i + 1] == '+' || str[i + 1] == '-')) {
                ++i;
            }
        } else {
            return false;
        }
        ++i;
    }

    return has_digit;
}

bool YamlParser::is_bool(const std::string& str) {
    return str == "true" || str == "false" ||
           str == "yes" || str == "no" ||
           str == "on" || str == "off" ||
           str == "1" || str == "0";
}

std::string YamlParser::value_to_yaml(const ConfigValue& value, int indent) {
    return std::visit([indent](auto&& arg) -> std::string {
        using T = std::decay_t<decltype(arg)>;

        if constexpr (std::is_same_v<T, bool>) {
            return arg ? "true" : "false";
        } else if constexpr (std::is_same_v<T, int64_t>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, double>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, std::string>) {
            // Quote string if it contains special characters
            if (arg.find(':') != std::string::npos ||
                arg.find('#') != std::string::npos ||
                arg.find('[') != std::string::npos ||
                arg.find(']') != std::string::npos) {
                return "\"" + arg + "\"";
            }
            return arg;
        } else if constexpr (std::is_same_v<T, std::vector<bool>>) {
            std::ostringstream oss;
            oss << "[";
            for (size_t i = 0; i < arg.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << (arg[i] ? "true" : "false");
            }
            oss << "]";
            return oss.str();
        } else if constexpr (std::is_same_v<T, std::vector<int64_t>>) {
            std::ostringstream oss;
            oss << "[";
            for (size_t i = 0; i < arg.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << arg[i];
            }
            oss << "]";
            return oss.str();
        } else if constexpr (std::is_same_v<T, std::vector<double>>) {
            std::ostringstream oss;
            oss << "[";
            for (size_t i = 0; i < arg.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << arg[i];
            }
            oss << "]";
            return oss.str();
        } else if constexpr (std::is_same_v<T, std::vector<std::string>>) {
            std::ostringstream oss;
            oss << "[";
            for (size_t i = 0; i < arg.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << "\"" << arg[i] << "\"";
            }
            oss << "]";
            return oss.str();
        }

        return "null";
    }, value);
}

} // namespace config
} // namespace hala
