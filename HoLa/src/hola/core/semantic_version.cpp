// hola/core/semantic_version.cpp
#include "hola/core/semantic_version.h"

#include <charconv>

namespace hola {

namespace {

Result<u32> parse_component(std::string_view text, std::string_view label, std::string_view domain) {
    if (text.empty()) {
        return Status::parse_error("missing " + std::string(label), std::string(domain));
    }
    if (text.size() > 1 && text.front() == '0') {
        return Status::parse_error("leading zeros are not allowed in " + std::string(label),
                                   std::string(domain));
    }

    u32 value = 0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr != end) {
        return Status::parse_error("invalid numeric " + std::string(label), std::string(domain));
    }
    return value;
}

} // namespace

std::string SemanticVersion::to_string() const {
    return std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
}

Result<SemanticVersion> SemanticVersion::parse(std::string_view text, std::string_view domain) {
    size_t first_dot = text.find('.');
    if (first_dot == std::string_view::npos) {
        return Status::parse_error("semantic version must be major.minor.patch", std::string(domain));
    }

    size_t second_dot = text.find('.', first_dot + 1);
    if (second_dot == std::string_view::npos) {
        return Status::parse_error("semantic version must be major.minor.patch", std::string(domain));
    }
    if (text.find('.', second_dot + 1) != std::string_view::npos) {
        return Status::parse_error("semantic version has too many components", std::string(domain));
    }

    auto major = parse_component(text.substr(0, first_dot), "major", domain);
    if (!major) return major.error();

    auto minor = parse_component(text.substr(first_dot + 1, second_dot - first_dot - 1), "minor", domain);
    if (!minor) return minor.error();

    auto patch = parse_component(text.substr(second_dot + 1), "patch", domain);
    if (!patch) return patch.error();

    return SemanticVersion{major.value(), minor.value(), patch.value()};
}

} // namespace hola
