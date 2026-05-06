// hola/core/stable_id.h - stable serialized identifiers
#pragma once

#include "hola/core/status.h"

#include <compare>
#include <cstddef>
#include <string>
#include <string_view>

namespace hola {

class StableId {
public:
    constexpr StableId() = default;
    constexpr StableId(u64 high, u64 low) : high_(high), low_(low) {}

    static StableId generate();
    static Result<StableId> parse(std::string_view text,
                                  std::string_view domain = "stable_id");

    constexpr bool is_nil() const { return high_ == 0 && low_ == 0; }
    constexpr u64 high() const { return high_; }
    constexpr u64 low() const { return low_; }

    std::string to_string() const;

    auto operator<=>(const StableId& other) const = default;

private:
    u64 high_ = 0;
    u64 low_ = 0;
};

struct StableIdHash {
    size_t operator()(const StableId& id) const noexcept;
};

} // namespace hola
