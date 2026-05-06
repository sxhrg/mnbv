// hola/core/string_utils.cpp - string manipulation utilities
#include "hola/core/string_utils.h"

namespace hola::str {

std::string_view trim_left(std::string_view s) {
    size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    return s.substr(i);
}

std::string_view trim_right(std::string_view s) {
    size_t i = s.size();
    while (i > 0 && std::isspace(static_cast<unsigned char>(s[i - 1]))) --i;
    return s.substr(0, i);
}

std::string_view trim(std::string_view s) {
    return trim_left(trim_right(s));
}

std::vector<std::string> split(std::string_view s, char delim) {
    std::vector<std::string> result;
    size_t start = 0;
    for (size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == delim) {
            result.emplace_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return result;
}

std::vector<std::string> split(std::string_view s, std::string_view delim) {
    std::vector<std::string> result;
    if (delim.empty()) {
        result.emplace_back(s);
        return result;
    }
    size_t start = 0;
    size_t pos = s.find(delim, start);
    while (pos != std::string_view::npos) {
        result.emplace_back(s.substr(start, pos - start));
        start = pos + delim.size();
        pos = s.find(delim, start);
    }
    result.emplace_back(s.substr(start));
    return result;
}

std::string join(const std::vector<std::string>& parts, std::string_view sep) {
    if (parts.empty()) return {};
    std::string result = parts[0];
    for (size_t i = 1; i < parts.size(); ++i) {
        result.append(sep);
        result.append(parts[i]);
    }
    return result;
}

std::string to_lower(std::string_view s) {
    std::string result(s);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::string to_upper(std::string_view s) {
    std::string result(s);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return result;
}

bool starts_with(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

bool ends_with(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

bool contains(std::string_view s, std::string_view substr) {
    return s.find(substr) != std::string_view::npos;
}

std::string replace_all(std::string_view s, std::string_view from, std::string_view to) {
    if (from.empty()) return std::string(s);
    std::string result;
    size_t start = 0;
    size_t pos = s.find(from, start);
    while (pos != std::string_view::npos) {
        result.append(s.substr(start, pos - start));
        result.append(to);
        start = pos + from.size();
        pos = s.find(from, start);
    }
    result.append(s.substr(start));
    return result;
}

bool is_blank(std::string_view s) {
    return trim(s).empty();
}

} // namespace hola::str
