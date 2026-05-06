// hola/core/stable_id.cpp
#include "hola/core/stable_id.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <functional>
#include <random>

namespace hola {

namespace {

u64 splitmix64(u64& state) {
    state += 0x9e3779b97f4a7c15ull;
    u64 z = state;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

int hex_value(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (ch >= 'a' && ch <= 'f') return 10 + (ch - 'a');
    return -1;
}

} // namespace

StableId StableId::generate() {
    static std::atomic<u64> counter{1};
    static const u64 entropy_seed = [] {
        std::random_device rd;
        u64 hi = static_cast<u64>(rd()) << 32;
        u64 lo = static_cast<u64>(rd());
        u64 seed = hi ^ lo;
        if (seed == 0) {
            seed = 0xa5a5a5a55a5a5a5aull;
        }
        return seed;
    }();

    const u64 now_ns = static_cast<u64>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
    const u64 sequence = counter.fetch_add(1, std::memory_order_relaxed);

    u64 state = now_ns ^ (sequence * 0x9e3779b97f4a7c15ull) ^ entropy_seed;
    u64 high = splitmix64(state);
    u64 low = splitmix64(state);
    if (high == 0 && low == 0) {
        low = 1;
    }
    return StableId(high, low);
}

Result<StableId> StableId::parse(std::string_view text, std::string_view domain) {
    std::array<char, 32> digits{};
    size_t count = 0;
    for (char ch : text) {
        if (ch == '-') {
            continue;
        }
        if (count >= digits.size()) {
            return Status::parse_error("stable id is too long", std::string(domain));
        }
        if (hex_value(ch) < 0) {
            return Status::parse_error("stable id contains non-hex characters", std::string(domain));
        }
        digits[count++] = ch;
    }

    if (count != digits.size()) {
        return Status::parse_error("stable id must contain 32 hex digits", std::string(domain));
    }

    u64 high = 0;
    u64 low = 0;
    for (size_t i = 0; i < 16; ++i) {
        high = (high << 4) | static_cast<u64>(hex_value(digits[i]));
    }
    for (size_t i = 16; i < 32; ++i) {
        low = (low << 4) | static_cast<u64>(hex_value(digits[i]));
    }
    return StableId(high, low);
}

std::string StableId::to_string() const {
    char buf[37];
    std::snprintf(
        buf,
        sizeof(buf),
        "%08llx-%04llx-%04llx-%04llx-%012llx",
        static_cast<unsigned long long>(high_ >> 32),
        static_cast<unsigned long long>((high_ >> 16) & 0xffffull),
        static_cast<unsigned long long>(high_ & 0xffffull),
        static_cast<unsigned long long>(low_ >> 48),
        static_cast<unsigned long long>(low_ & 0xffffffffffffull));
    return buf;
}

size_t StableIdHash::operator()(const StableId& id) const noexcept {
    size_t hi = std::hash<u64>{}(id.high());
    size_t lo = std::hash<u64>{}(id.low());
    return hi ^ (lo + 0x9e3779b9 + (hi << 6) + (hi >> 2));
}

} // namespace hola
