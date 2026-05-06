// hola/core/string_utils.h - string manipulation utilities
#pragma once

#include "hola/core/types.h"
#include <string>
#include <string_view>
#include <vector>
#include <algorithm>
#include <cctype>
#include <sstream>
#include <charconv>

namespace hola::str {

// Trim whitespace from both ends
std::string_view trim(std::string_view s);
std::string_view trim_left(std::string_view s);
std::string_view trim_right(std::string_view s);

// Split string by delimiter
std::vector<std::string> split(std::string_view s, char delim);
std::vector<std::string> split(std::string_view s, std::string_view delim);

// Join strings with separator
std::string join(const std::vector<std::string>& parts, std::string_view sep);

// Case conversion
std::string to_lower(std::string_view s);
std::string to_upper(std::string_view s);

// Prefix/suffix checks (C++20 has starts_with but provide for consistency)
bool starts_with(std::string_view s, std::string_view prefix);
bool ends_with(std::string_view s, std::string_view suffix);
bool contains(std::string_view s, std::string_view substr);

// Replace all occurrences
std::string replace_all(std::string_view s, std::string_view from, std::string_view to);

// Numeric conversions with error handling
template <typename T>
bool try_parse(std::string_view s, T& out) {
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && ptr == s.data() + s.size();
}

// Check if string is empty or only whitespace
bool is_blank(std::string_view s);

} // namespace hola::str
