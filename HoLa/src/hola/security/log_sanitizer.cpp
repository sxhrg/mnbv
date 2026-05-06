// hola/security/log_sanitizer.cpp - Log sanitization (no std::regex)
#include "hola/security/log_sanitizer.h"
#include <algorithm>
#include <cctype>

namespace hola::security {

// ---- Magic pattern tokens used by pre-defined rules ----
static constexpr const char* kEmailPattern = "__BUILTIN_EMAIL__";
static constexpr const char* kIpPattern    = "__BUILTIN_IP__";
static constexpr const char* kPathPattern  = "__BUILTIN_PATH__";

SanitizeRule email_rule() {
    return {kEmailPattern, "[EMAIL]"};
}

SanitizeRule ip_rule() {
    return {kIpPattern, "[IP]"};
}

SanitizeRule path_rule() {
    return {kPathPattern, "[USER]"};
}

// ---- LogSanitizer ----

Status LogSanitizer::add_rule(SanitizeRule rule) {
    if (rule.pattern.empty())
        return Status::invalid_argument("pattern cannot be empty", "log_sanitizer");
    rules_.push_back(std::move(rule));
    return {};
}

Status LogSanitizer::remove_rule(i32 index) {
    if (index < 0 || index >= static_cast<i32>(rules_.size()))
        return Status::invalid_argument("index out of range", "log_sanitizer");
    rules_.erase(rules_.begin() + index);
    return {};
}

std::span<const SanitizeRule> LogSanitizer::rules() const {
    return {rules_.data(), rules_.size()};
}

void LogSanitizer::clear() {
    rules_.clear();
}

std::string LogSanitizer::sanitize(std::string_view input) const {
    std::string current(input);
    for (auto& rule : rules_) {
        if (rule.pattern == kEmailPattern) {
            current = apply_email(current, rule.replacement);
        } else if (rule.pattern == kIpPattern) {
            current = apply_ip(current, rule.replacement);
        } else if (rule.pattern == kPathPattern) {
            current = apply_path(current, rule.replacement);
        } else {
            current = apply_substring(current, rule.pattern, rule.replacement);
        }
    }
    return current;
}

// ---- Helpers: hand-rolled pattern matching, no std::regex ----

// Check if char is valid in the local part of an email
static bool is_email_local_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) ||
           c == '.' || c == '_' || c == '-' || c == '+';
}

// Check if char is valid in domain part
static bool is_domain_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-';
}

std::string LogSanitizer::apply_email(std::string_view input, const std::string& replacement) {
    std::string result;
    result.reserve(input.size());
    size_t i = 0;
    while (i < input.size()) {
        // Look for '@'
        size_t at = input.find('@', i);
        if (at == std::string_view::npos || at == 0) {
            result.append(input.substr(i));
            break;
        }
        // Scan backwards for local part
        size_t local_start = at;
        while (local_start > i && is_email_local_char(input[local_start - 1]))
            --local_start;
        // Must have at least 1 char in local part
        if (local_start == at) {
            result.append(input.substr(i, at - i + 1));
            i = at + 1;
            continue;
        }
        // Scan forward for domain part
        size_t domain_end = at + 1;
        while (domain_end < input.size() && is_domain_char(input[domain_end]))
            ++domain_end;
        // Domain must contain at least one dot and 2+ chars after last dot
        std::string_view domain = input.substr(at + 1, domain_end - at - 1);
        auto dot_pos = domain.rfind('.');
        if (dot_pos == std::string_view::npos || dot_pos == 0 || dot_pos + 2 >= domain.size()) {
            // Not a valid email, copy up to at+1
            result.append(input.substr(i, at - i + 1));
            i = at + 1;
            continue;
        }
        // Valid email found: [local_start, domain_end)
        result.append(input.substr(i, local_start - i));
        result.append(replacement);
        i = domain_end;
    }
    return result;
}

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

// Parse a decimal number at pos, return value and advance pos. Returns -1 if not a number.
static int parse_octet(std::string_view s, size_t& pos) {
    if (pos >= s.size() || !is_digit(s[pos])) return -1;
    int val = 0;
    size_t start = pos;
    while (pos < s.size() && is_digit(s[pos]) && (pos - start) < 3) {
        val = val * 10 + (s[pos] - '0');
        ++pos;
    }
    return val;
}

std::string LogSanitizer::apply_ip(std::string_view input, const std::string& replacement) {
    std::string result;
    result.reserve(input.size());
    size_t i = 0;
    while (i < input.size()) {
        // Try to match an IPv4 address starting at i
        if (is_digit(input[i])) {
            size_t start = i;
            size_t pos = i;
            bool valid = true;
            for (int octet = 0; octet < 4; ++octet) {
                int val = parse_octet(input, pos);
                if (val < 0 || val > 255) { valid = false; break; }
                if (octet < 3) {
                    if (pos >= input.size() || input[pos] != '.') { valid = false; break; }
                    ++pos; // skip dot
                }
            }
            // Make sure IP is not followed by another digit or dot (avoid partial match)
            if (valid && pos < input.size() && (is_digit(input[pos]) || input[pos] == '.'))
                valid = false;
            if (valid) {
                result.append(replacement);
                i = pos;
                continue;
            }
        }
        result.push_back(input[i]);
        ++i;
    }
    return result;
}

std::string LogSanitizer::apply_path(std::string_view input, const std::string& replacement) {
    // Match patterns like C:\Users\<username>\ or /home/<username>/
    // and replace the username portion
    std::string result;
    result.reserve(input.size());
    size_t i = 0;

    while (i < input.size()) {
        bool matched = false;

        // Windows: C:\Users\<name>\ or C:/Users/<name>/
        if (i + 9 < input.size()) {
            // Check for drive letter + :\Users\ or :/Users/
            bool win_match = false;
            size_t prefix_end = 0;
            if (std::isalpha(static_cast<unsigned char>(input[i])) &&
                (i + 1 < input.size()) && input[i + 1] == ':') {
                std::string_view after_drive = input.substr(i + 2);
                if (after_drive.starts_with("\\Users\\") || after_drive.starts_with("/Users/")) {
                    prefix_end = i + 9; // drive + ":\Users\"
                    win_match = true;
                }
            }
            if (win_match && prefix_end < input.size()) {
                // Extract username until next slash or backslash or end
                size_t name_start = prefix_end;
                size_t name_end = name_start;
                while (name_end < input.size() && input[name_end] != '\\' && input[name_end] != '/' &&
                       input[name_end] != ' ' && input[name_end] != '\t')
                    ++name_end;
                if (name_end > name_start) {
                    result.append(input.substr(i, name_start - i));
                    result.append(replacement);
                    i = name_end;
                    matched = true;
                }
            }
        }

        // Unix: /home/<name>/
        if (!matched && i + 6 < input.size()) {
            std::string_view slice = input.substr(i);
            if (slice.starts_with("/home/")) {
                size_t name_start = i + 6;
                size_t name_end = name_start;
                while (name_end < input.size() && input[name_end] != '/' &&
                       input[name_end] != ' ' && input[name_end] != '\t')
                    ++name_end;
                if (name_end > name_start) {
                    result.append("/home/");
                    result.append(replacement);
                    i = name_end;
                    matched = true;
                }
            }
        }

        if (!matched) {
            result.push_back(input[i]);
            ++i;
        }
    }
    return result;
}

std::string LogSanitizer::apply_substring(std::string_view input, const std::string& pattern, const std::string& replacement) {
    std::string result;
    result.reserve(input.size());
    size_t i = 0;
    while (i < input.size()) {
        size_t found = input.find(pattern, i);
        if (found == std::string_view::npos) {
            result.append(input.substr(i));
            break;
        }
        result.append(input.substr(i, found - i));
        result.append(replacement);
        i = found + pattern.size();
    }
    return result;
}

} // namespace hola::security
