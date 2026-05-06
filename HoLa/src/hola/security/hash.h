// hola/security/hash.h - Cryptographic and non-cryptographic hashing
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>
#include <array>

namespace hola::security {

// SHA-256 hash (32 bytes)
struct SHA256Hash {
    std::array<u8, 32> bytes{};
    std::string to_hex() const;
    bool operator==(const SHA256Hash&) const = default;
};

// Compute SHA-256 of data
SHA256Hash sha256(const u8* data, size_t size);
SHA256Hash sha256(std::string_view text);

// Compute SHA-256 of a file
Result<SHA256Hash> sha256_file(std::string_view path);

// Incremental SHA-256 hasher
class SHA256Hasher {
public:
    SHA256Hasher();
    void update(const u8* data, size_t size);
    void update(std::string_view text);
    SHA256Hash finalize();
    void reset();

private:
    // SHA-256 state
    std::array<u32, 8> state_;
    std::array<u8, 64> buffer_;
    i32 buffer_len_ = 0;
    u64 total_len_ = 0;

    void process_block(const u8* block);
};

// Fast non-cryptographic hash (for hash tables, checksums)
u64 fast_hash(const u8* data, size_t size);
u64 fast_hash(std::string_view text);

// CRC32 (for file integrity)
u32 crc32(const u8* data, size_t size);
u32 crc32(std::string_view text);

} // namespace hola::security
