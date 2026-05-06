#include "json_parser.hpp"
#include <fstream>
#include <sstream>
#include <cctype>
#include <cmath>

namespace hala {
namespace config {

std::map<std::string, ConfigValue> JsonParser::parse_file(const std::string& file_path) {
    std::ifstream file(file_path);
    if (!file) {
        throw ParseException("Failed to open file: " + file_path);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse_string(buffer.str());
}

std::map<std::string, ConfigValue> JsonParser::parse_string(const std::string& json_str) {
    size_t pos = 0;
    skip_whitespace(json_str, pos);

    if (pos >= json_str.length() || json_str[pos] != '{') {
        throw ParseException("Expected object at root");
    }

    return parse_object(json_str, pos);
}

void JsonParser::save_file(const std::string& file_path,
                           const std::map<std::string, ConfigValue>& values) {
    std::ofstream file(file_path);
    if (!file) {
        throw ParseException("Failed to open file for writing: " + file_path);
    }

    file << to_string(values);
}

std::string JsonParser::to_string(const std::map<std::string, ConfigValue>& values) {
    std::ostringstream oss;
    oss << "{\n";

    bool first = true;
    for (const auto& [key, value] : values) {
        if (!first) {
            oss << ",\n";
        }
        first = false;

        oss << "  \"" << escape_string(key) << "\": ";
        oss << value_to_json(value, 2);
    }

    oss << "\n}";
    return oss.str();
}

ConfigValue JsonParser::parse_value(const std::string& json, size_t& pos) {
    skip_whitespace(json, pos);

    if (pos >= json.length()) {
        throw ParseException("Unexpected end of JSON");
    }

    char c = json[pos];

    if (c == '"') {
        return ConfigValue(parse_string_value(json, pos));
    } else if (c == 't' || c == 'f') {
        return ConfigValue(parse_bool(json, pos));
    } else if (c == '[') {
        auto arr = parse_array(json, pos);
        // Convert to typed array if possible
        if (arr.empty()) {
            return ConfigValue(std::vector<std::string>());
        }

        // Check if all elements are the same type
        bool all_bool = true, all_int = true, all_float = true, all_string = true;
        for (const auto& val : arr) {
            if (!std::holds_alternative<bool>(val)) all_bool = false;
            if (!std::holds_alternative<int64_t>(val)) all_int = false;
            if (!std::holds_alternative<double>(val)) all_float = false;
            if (!std::holds_alternative<std::string>(val)) all_string = false;
        }

        if (all_bool) {
            std::vector<bool> result;
            for (const auto& val : arr) {
                result.push_back(std::get<bool>(val));
            }
            return ConfigValue(result);
        } else if (all_int) {
            std::vector<int64_t> result;
            for (const auto& val : arr) {
                result.push_back(std::get<int64_t>(val));
            }
            return ConfigValue(result);
        } else if (all_float) {
            std::vector<double> result;
            for (const auto& val : arr) {
                result.push_back(std::get<double>(val));
            }
            return ConfigValue(result);
        } else if (all_string) {
            std::vector<std::string> result;
            for (const auto& val : arr) {
                result.push_back(std::get<std::string>(val));
            }
            return ConfigValue(result);
        }

        return ConfigValue(std::vector<std::string>());
    } else if (std::isdigit(c) || c == '-' || c == '+') {
        double num = parse_number(json, pos);
        if (std::floor(num) == num && num >= INT64_MIN && num <= INT64_MAX) {
            return ConfigValue(static_cast<int64_t>(num));
        }
        return ConfigValue(num);
    } else if (c == 'n') {
        // null
        if (json.substr(pos, 4) == "null") {
            pos += 4;
            return ConfigValue(std::string(""));
        }
        throw ParseException("Invalid value at position " + std::to_string(pos));
    }

    throw ParseException("Invalid value at position " + std::to_string(pos));
}

std::string JsonParser::parse_string_value(const std::string& json, size_t& pos) {
    expect_char(json, pos, '"');

    std::string result;
    while (pos < json.length() && json[pos] != '"') {
        if (json[pos] == '\\') {
            ++pos;
            if (pos >= json.length()) {
                throw ParseException("Unexpected end of string");
            }

            switch (json[pos]) {
                case '"': result += '"'; break;
                case '\\': result += '\\'; break;
                case '/': result += '/'; break;
                case 'b': result += '\b'; break;
                case 'f': result += '\f'; break;
                case 'n': result += '\n'; break;
                case 'r': result += '\r'; break;
                case 't': result += '\t'; break;
                default:
                    throw ParseException("Invalid escape sequence");
            }
            ++pos;
        } else {
            result += json[pos++];
        }
    }

    expect_char(json, pos, '"');
    return result;
}

double JsonParser::parse_number(const std::string& json, size_t& pos) {
    size_t start = pos;

    if (json[pos] == '-' || json[pos] == '+') {
        ++pos;
    }

    while (pos < json.length() && std::isdigit(json[pos])) {
        ++pos;
    }

    if (pos < json.length() && json[pos] == '.') {
        ++pos;
        while (pos < json.length() && std::isdigit(json[pos])) {
            ++pos;
        }
    }

    if (pos < json.length() && (json[pos] == 'e' || json[pos] == 'E')) {
        ++pos;
        if (pos < json.length() && (json[pos] == '+' || json[pos] == '-')) {
            ++pos;
        }
        while (pos < json.length() && std::isdigit(json[pos])) {
            ++pos;
        }
    }

    try {
        return std::stod(json.substr(start, pos - start));
    } catch (...) {
        throw ParseException("Invalid number at position " + std::to_string(start));
    }
}

bool JsonParser::parse_bool(const std::string& json, size_t& pos) {
    if (json.substr(pos, 4) == "true") {
        pos += 4;
        return true;
    } else if (json.substr(pos, 5) == "false") {
        pos += 5;
        return false;
    }

    throw ParseException("Invalid boolean at position " + std::to_string(pos));
}

std::vector<ConfigValue> JsonParser::parse_array(const std::string& json, size_t& pos) {
    expect_char(json, pos, '[');

    std::vector<ConfigValue> result;

    skip_whitespace(json, pos);
    if (pos < json.length() && json[pos] == ']') {
        ++pos;
        return result;
    }

    while (true) {
        result.push_back(parse_value(json, pos));

        skip_whitespace(json, pos);
        if (pos >= json.length()) {
            throw ParseException("Unexpected end of array");
        }

        if (json[pos] == ']') {
            ++pos;
            break;
        }

        expect_char(json, pos, ',');
    }

    return result;
}

std::map<std::string, ConfigValue> JsonParser::parse_object(const std::string& json, size_t& pos) {
    expect_char(json, pos, '{');

    std::map<std::string, ConfigValue> result;

    skip_whitespace(json, pos);
    if (pos < json.length() && json[pos] == '}') {
        ++pos;
        return result;
    }

    while (true) {
        skip_whitespace(json, pos);
        std::string key = parse_string_value(json, pos);

        skip_whitespace(json, pos);
        expect_char(json, pos, ':');

        ConfigValue value = parse_value(json, pos);
        result[key] = value;

        skip_whitespace(json, pos);
        if (pos >= json.length()) {
            throw ParseException("Unexpected end of object");
        }

        if (json[pos] == '}') {
            ++pos;
            break;
        }

        expect_char(json, pos, ',');
    }

    return result;
}

void JsonParser::skip_whitespace(const std::string& json, size_t& pos) {
    while (pos < json.length() && std::isspace(json[pos])) {
        ++pos;
    }
}

void JsonParser::expect_char(const std::string& json, size_t& pos, char expected) {
    if (pos >= json.length() || json[pos] != expected) {
        throw ParseException("Expected '" + std::string(1, expected) + "' at position " +
                           std::to_string(pos));
    }
    ++pos;
}

std::string JsonParser::value_to_json(const ConfigValue& value, int indent) {
    return std::visit([indent](auto&& arg) -> std::string {
        using T = std::decay_t<decltype(arg)>;

        if constexpr (std::is_same_v<T, bool>) {
            return arg ? "true" : "false";
        } else if constexpr (std::is_same_v<T, int64_t>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, double>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, std::string>) {
            return "\"" + escape_string(arg) + "\"";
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
                oss << "\"" << escape_string(arg[i]) << "\"";
            }
            oss << "]";
            return oss.str();
        }

        return "null";
    }, value);
}

std::string JsonParser::escape_string(const std::string& str) {
    std::string result;
    for (char c : str) {
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default: result += c; break;
        }
    }
    return result;
}

} // namespace config
} // namespace hala
