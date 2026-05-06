// hola/core/semantic_version.h - semantic version baseline for shared formats
#pragma once

#include "hola/core/status.h"

#include <compare>
#include <string>
#include <string_view>

namespace hola {

struct SemanticVersion {
    u32 major = 0;
    u32 minor = 0;
    u32 patch = 0;

    SemanticVersion() = default;
    SemanticVersion(u32 major_, u32 minor_, u32 patch_)
        : major(major_), minor(minor_), patch(patch_) {}

    std::string to_string() const;

    static Result<SemanticVersion> parse(std::string_view text,
                                         std::string_view domain = "semantic_version");

    auto operator<=>(const SemanticVersion& other) const = default;
};

} // namespace hola
