/**
 * types.cpp - Platform-native implementations for shell base types
 *
 * generate_unique_id(): Windows -> CoCreateGuid, others -> /dev/urandom
 * current_timestamp():  Windows -> QueryPerformanceCounter
 */

#include "hala/shell/types.h"

#include <cstdio>
#include <cstring>
#include <algorithm>

// ── Platform headers ──────────────────────────────────────────────

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <objbase.h>   // CoCreateGuid
#else
    #include <cstdio>      // fopen for /dev/urandom
    #include <ctime>       // clock_gettime
#endif

namespace hala::shell {

// ── UniqueId::to_string ───────────────────────────────────────────

String UniqueId::to_string() const {
    // Layout: xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx
    // Bytes from high (big-endian) then low (big-endian).
    uint8_t bytes[16];
    bytes[0]  = static_cast<uint8_t>(high >> 56);
    bytes[1]  = static_cast<uint8_t>(high >> 48);
    bytes[2]  = static_cast<uint8_t>(high >> 40);
    bytes[3]  = static_cast<uint8_t>(high >> 32);
    bytes[4]  = static_cast<uint8_t>(high >> 24);
    bytes[5]  = static_cast<uint8_t>(high >> 16);
    bytes[6]  = static_cast<uint8_t>(high >> 8);
    bytes[7]  = static_cast<uint8_t>(high);
    bytes[8]  = static_cast<uint8_t>(low >> 56);
    bytes[9]  = static_cast<uint8_t>(low >> 48);
    bytes[10] = static_cast<uint8_t>(low >> 40);
    bytes[11] = static_cast<uint8_t>(low >> 32);
    bytes[12] = static_cast<uint8_t>(low >> 24);
    bytes[13] = static_cast<uint8_t>(low >> 16);
    bytes[14] = static_cast<uint8_t>(low >> 8);
    bytes[15] = static_cast<uint8_t>(low);

    char buf[37]; // 32 hex + 4 dashes + null
    std::snprintf(buf, sizeof(buf),
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        bytes[0], bytes[1], bytes[2],  bytes[3],
        bytes[4], bytes[5],
        bytes[6], bytes[7],
        bytes[8], bytes[9],
        bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15]);
    return String(buf);
}

hala_object_id_t UniqueId::to_runtime_object_id() const noexcept {
    hala_object_id_t object_id{};
    object_id.hi = high;
    object_id.lo = low;
    return object_id;
}

UniqueId UniqueId::from_runtime_object_id(const hala_object_id_t& object_id) noexcept {
    return UniqueId{object_id.hi, object_id.lo};
}

// ── UniqueId::from_string ─────────────────────────────────────────

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

UniqueId UniqueId::from_string(StringView str) {
    // Accept "xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx" (36 chars)
    // or     "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"     (32 chars)
    UniqueId result{};

    // Strip optional braces
    if (str.size() >= 2 && str.front() == '{' && str.back() == '}') {
        str = str.substr(1, str.size() - 2);
    }

    // Collect hex digits, skip dashes
    uint8_t bytes[16];
    size_t byte_idx = 0;
    size_t i = 0;

    while (i < str.size() && byte_idx < 16) {
        if (str[i] == '-') { ++i; continue; }

        if (i + 1 >= str.size()) return UniqueId::null();

        int hi = hex_digit(str[i]);
        int lo = hex_digit(str[i + 1]);
        if (hi < 0 || lo < 0) return UniqueId::null();

        bytes[byte_idx++] = static_cast<uint8_t>((hi << 4) | lo);
        i += 2;
    }

    if (byte_idx != 16) return UniqueId::null();

    result.high = (static_cast<uint64_t>(bytes[0])  << 56) |
                  (static_cast<uint64_t>(bytes[1])  << 48) |
                  (static_cast<uint64_t>(bytes[2])  << 40) |
                  (static_cast<uint64_t>(bytes[3])  << 32) |
                  (static_cast<uint64_t>(bytes[4])  << 24) |
                  (static_cast<uint64_t>(bytes[5])  << 16) |
                  (static_cast<uint64_t>(bytes[6])  << 8)  |
                  (static_cast<uint64_t>(bytes[7]));

    result.low  = (static_cast<uint64_t>(bytes[8])  << 56) |
                  (static_cast<uint64_t>(bytes[9])  << 48) |
                  (static_cast<uint64_t>(bytes[10]) << 40) |
                  (static_cast<uint64_t>(bytes[11]) << 32) |
                  (static_cast<uint64_t>(bytes[12]) << 24) |
                  (static_cast<uint64_t>(bytes[13]) << 16) |
                  (static_cast<uint64_t>(bytes[14]) << 8)  |
                  (static_cast<uint64_t>(bytes[15]));

    return result;
}

// ── generate_unique_id ────────────────────────────────────────────

#if defined(_WIN32)

UniqueId generate_unique_id() {
    GUID guid{};
    HRESULT hr = CoCreateGuid(&guid);
    if (FAILED(hr)) {
        // Fallback: use QueryPerformanceCounter + thread id for entropy.
        // This should essentially never happen.
        LARGE_INTEGER pc;
        QueryPerformanceCounter(&pc);
        UniqueId fallback;
        fallback.high = static_cast<uint64_t>(pc.QuadPart);
        fallback.low  = static_cast<uint64_t>(GetCurrentThreadId()) ^
                        (static_cast<uint64_t>(GetTickCount64()) << 32);
        return fallback;
    }

    UniqueId id;
    // GUID layout: Data1 (4) + Data2 (2) + Data3 (2) = 8 bytes -> high
    //              Data4[8] = 8 bytes -> low
    //
    // Data4 is already exposed as bytes in string order. Build low
    // explicitly so UniqueId::to_string() preserves the canonical GUID
    // tail instead of reversing it on little-endian Windows systems.
    id.high = (static_cast<uint64_t>(guid.Data1) << 32) |
              (static_cast<uint64_t>(guid.Data2) << 16) |
              (static_cast<uint64_t>(guid.Data3));
    id.low = (static_cast<uint64_t>(guid.Data4[0]) << 56) |
             (static_cast<uint64_t>(guid.Data4[1]) << 48) |
             (static_cast<uint64_t>(guid.Data4[2]) << 40) |
             (static_cast<uint64_t>(guid.Data4[3]) << 32) |
             (static_cast<uint64_t>(guid.Data4[4]) << 24) |
             (static_cast<uint64_t>(guid.Data4[5]) << 16) |
             (static_cast<uint64_t>(guid.Data4[6]) << 8) |
             static_cast<uint64_t>(guid.Data4[7]);

    return id;
}

#else // POSIX

UniqueId generate_unique_id() {
    UniqueId id{};
    FILE* f = std::fopen("/dev/urandom", "rb");
    if (f) {
        uint8_t bytes[16];
        size_t read = std::fread(bytes, 1, 16, f);
        std::fclose(f);

        if (read == 16) {
            id.high = (static_cast<uint64_t>(bytes[0])  << 56) |
                      (static_cast<uint64_t>(bytes[1])  << 48) |
                      (static_cast<uint64_t>(bytes[2])  << 40) |
                      (static_cast<uint64_t>(bytes[3])  << 32) |
                      (static_cast<uint64_t>(bytes[4])  << 24) |
                      (static_cast<uint64_t>(bytes[5])  << 16) |
                      (static_cast<uint64_t>(bytes[6])  << 8)  |
                      (static_cast<uint64_t>(bytes[7]));

            id.low  = (static_cast<uint64_t>(bytes[8])  << 56) |
                      (static_cast<uint64_t>(bytes[9])  << 48) |
                      (static_cast<uint64_t>(bytes[10]) << 40) |
                      (static_cast<uint64_t>(bytes[11]) << 32) |
                      (static_cast<uint64_t>(bytes[12]) << 24) |
                      (static_cast<uint64_t>(bytes[13]) << 16) |
                      (static_cast<uint64_t>(bytes[14]) << 8)  |
                      (static_cast<uint64_t>(bytes[15]));

            // Set version 4 (random) UUID bits
            // Version: high bits 48..51 = 0100
            id.high = (id.high & ~(uint64_t{0xF} << 12)) | (uint64_t{0x4} << 12);
            // Variant: low bits 62..63 = 10
            id.low = (id.low & ~(uint64_t{0x3} << 62)) | (uint64_t{0x2} << 62);
        }
    }
    return id;
}

#endif

// ── current_timestamp ─────────────────────────────────────────────

#if defined(_WIN32)

/// Cached QPC frequency (queried once).
static int64_t get_qpc_frequency() {
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    return freq.QuadPart;
}

Timestamp current_timestamp() {
    static const int64_t freq = get_qpc_frequency();

    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);

    // Convert to nanoseconds: counter * 1e9 / freq
    // Use 128-bit intermediate to avoid overflow on long uptimes.
    int64_t seconds = counter.QuadPart / freq;
    int64_t remainder = counter.QuadPart % freq;

    int64_t nanos = seconds * 1'000'000'000LL + (remainder * 1'000'000'000LL) / freq;
    return Timestamp{nanos};
}

#else // POSIX

Timestamp current_timestamp() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    int64_t nanos = static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
    return Timestamp{nanos};
}

#endif

} // namespace hala::shell
