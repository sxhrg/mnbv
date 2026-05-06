// hola/security/log_sanitizer.h - Log sanitization (no std::regex)
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hola::security {

struct SanitizeRule {
    std::string pattern;      // simple substring or pattern token
    std::string replacement;  // e.g. "***"
};

// Pre-defined rule factories
SanitizeRule email_rule();
SanitizeRule ip_rule();
SanitizeRule path_rule();

class LogSanitizer {
public:
    Status add_rule(SanitizeRule rule);
    Status remove_rule(i32 index);
    std::string sanitize(std::string_view input) const;
    std::span<const SanitizeRule> rules() const;
    void clear();

private:
    // Internal pattern-match helpers (no std::regex)
    static std::string apply_email(std::string_view input, const std::string& replacement);
    static std::string apply_ip(std::string_view input, const std::string& replacement);
    static std::string apply_path(std::string_view input, const std::string& replacement);
    static std::string apply_substring(std::string_view input, const std::string& pattern, const std::string& replacement);

    std::vector<SanitizeRule> rules_;
};

} // namespace hola::security
