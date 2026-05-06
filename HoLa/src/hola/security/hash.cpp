// hola/security/hash.cpp - Cryptographic and non-cryptographic hashing
#include "hola/security/hash.h"
#include <fstream>
#include <cstring>
#include <sstream>
#include <iomanip>

namespace hola::security {

// ============================================================================
// SHA-256 constants
// ============================================================================

static constexpr std::array<u32, 64> K = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5,
    0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
    0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
    0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
    0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5,
    0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

static constexpr u32 rotr(u32 x, u32 n) {
    return (x >> n) | (x << (32 - n));
}

static constexpr u32 ch(u32 x, u32 y, u32 z) {
    return (x & y) ^ (~x & z);
}

static constexpr u32 maj(u32 x, u32 y, u32 z) {
    return (x & y) ^ (x & z) ^ (y & z);
}

static constexpr u32 sigma0(u32 x) {
    return rotr(x, 2) ^ rotr(x, 13) ^ rotr(x, 22);
}

static constexpr u32 sigma1(u32 x) {
    return rotr(x, 6) ^ rotr(x, 11) ^ rotr(x, 25);
}

static constexpr u32 gamma0(u32 x) {
    return rotr(x, 7) ^ rotr(x, 18) ^ (x >> 3);
}

static constexpr u32 gamma1(u32 x) {
    return rotr(x, 17) ^ rotr(x, 19) ^ (x >> 10);
}

// ============================================================================
// SHA256Hash
// ============================================================================

std::string SHA256Hash::to_hex() const {
    static constexpr char hex_chars[] = "0123456789abcdef";
    std::string result;
    result.reserve(64);
    for (auto b : bytes) {
        result.push_back(hex_chars[(b >> 4) & 0x0F]);
        result.push_back(hex_chars[b & 0x0F]);
    }
    return result;
}

// ============================================================================
// SHA256Hasher
// ============================================================================

SHA256Hasher::SHA256Hasher() {
    reset();
}

void SHA256Hasher::reset() {
    state_ = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    };
    buffer_ = {};
    buffer_len_ = 0;
    total_len_ = 0;
}

void SHA256Hasher::process_block(const u8* block) {
    // Prepare message schedule
    std::array<u32, 64> W{};
    for (i32 i = 0; i < 16; ++i) {
        W[i] = (static_cast<u32>(block[i * 4]) << 24)
             | (static_cast<u32>(block[i * 4 + 1]) << 16)
             | (static_cast<u32>(block[i * 4 + 2]) << 8)
             | (static_cast<u32>(block[i * 4 + 3]));
    }
    for (i32 i = 16; i < 64; ++i) {
        W[i] = gamma1(W[i - 2]) + W[i - 7] + gamma0(W[i - 15]) + W[i - 16];
    }

    // Working variables
    u32 a = state_[0], b = state_[1], c = state_[2], d = state_[3];
    u32 e = state_[4], f = state_[5], g = state_[6], h = state_[7];

    // Compression function
    for (i32 i = 0; i < 64; ++i) {
        u32 t1 = h + sigma1(e) + ch(e, f, g) + K[i] + W[i];
        u32 t2 = sigma0(a) + maj(a, b, c);
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
    state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
}

void SHA256Hasher::update(const u8* data, size_t size) {
    total_len_ += size;
    size_t offset = 0;

    // Fill buffer if partially filled
    if (buffer_len_ > 0) {
        i32 needed = 64 - buffer_len_;
        i32 copy_len = static_cast<i32>(size) < needed ? static_cast<i32>(size) : needed;
        std::memcpy(buffer_.data() + buffer_len_, data, copy_len);
        buffer_len_ += copy_len;
        offset += copy_len;

        if (buffer_len_ == 64) {
            process_block(buffer_.data());
            buffer_len_ = 0;
        }
    }

    // Process full blocks directly from input
    while (offset + 64 <= size) {
        process_block(data + offset);
        offset += 64;
    }

    // Store remaining bytes
    if (offset < size) {
        i32 remaining = static_cast<i32>(size - offset);
        std::memcpy(buffer_.data(), data + offset, remaining);
        buffer_len_ = remaining;
    }
}

void SHA256Hasher::update(std::string_view text) {
    update(reinterpret_cast<const u8*>(text.data()), text.size());
}

SHA256Hash SHA256Hasher::finalize() {
    // Padding: append 1 bit, then zeros, then 64-bit big-endian length
    u64 bit_len = total_len_ * 8;

    // Append 0x80 byte
    buffer_[buffer_len_++] = 0x80;

    // If not enough room for the 8-byte length, pad and process
    if (buffer_len_ > 56) {
        while (buffer_len_ < 64) {
            buffer_[buffer_len_++] = 0x00;
        }
        process_block(buffer_.data());
        buffer_len_ = 0;
    }

    // Pad with zeros up to byte 56
    while (buffer_len_ < 56) {
        buffer_[buffer_len_++] = 0x00;
    }

    // Append 64-bit big-endian bit length
    for (i32 i = 7; i >= 0; --i) {
        buffer_[buffer_len_++] = static_cast<u8>((bit_len >> (i * 8)) & 0xFF);
    }

    process_block(buffer_.data());

    // Extract hash
    SHA256Hash result;
    for (i32 i = 0; i < 8; ++i) {
        result.bytes[i * 4 + 0] = static_cast<u8>((state_[i] >> 24) & 0xFF);
        result.bytes[i * 4 + 1] = static_cast<u8>((state_[i] >> 16) & 0xFF);
        result.bytes[i * 4 + 2] = static_cast<u8>((state_[i] >> 8) & 0xFF);
        result.bytes[i * 4 + 3] = static_cast<u8>(state_[i] & 0xFF);
    }
    return result;
}

// ============================================================================
// One-shot SHA-256
// ============================================================================

SHA256Hash sha256(const u8* data, size_t size) {
    SHA256Hasher hasher;
    hasher.update(data, size);
    return hasher.finalize();
}

SHA256Hash sha256(std::string_view text) {
    return sha256(reinterpret_cast<const u8*>(text.data()), text.size());
}

Result<SHA256Hash> sha256_file(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to open file: " + std::string(path), "security");
    }

    SHA256Hasher hasher;
    std::array<u8, 8192> buf{};
    while (file.read(reinterpret_cast<char*>(buf.data()), buf.size())) {
        hasher.update(buf.data(), static_cast<size_t>(file.gcount()));
    }
    // Process any remaining bytes
    if (file.gcount() > 0) {
        hasher.update(buf.data(), static_cast<size_t>(file.gcount()));
    }

    return hasher.finalize();
}

// ============================================================================
// FNV-1a fast hash
// ============================================================================

u64 fast_hash(const u8* data, size_t size) {
    constexpr u64 fnv_offset_basis = 0xcbf29ce484222325ULL;
    constexpr u64 fnv_prime = 0x100000001b3ULL;

    u64 hash = fnv_offset_basis;
    for (size_t i = 0; i < size; ++i) {
        hash ^= static_cast<u64>(data[i]);
        hash *= fnv_prime;
    }
    return hash;
}

u64 fast_hash(std::string_view text) {
    return fast_hash(reinterpret_cast<const u8*>(text.data()), text.size());
}

// ============================================================================
// CRC32 (polynomial 0xEDB88320, reflected)
// ============================================================================

static constexpr std::array<u32, 256> make_crc32_table() {
    std::array<u32, 256> table{};
    for (u32 i = 0; i < 256; ++i) {
        u32 crc = i;
        for (u32 j = 0; j < 8; ++j) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc >>= 1;
            }
        }
        table[i] = crc;
    }
    return table;
}

static constexpr auto crc32_table = make_crc32_table();

u32 crc32(const u8* data, size_t size) {
    u32 crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; ++i) {
        u8 index = static_cast<u8>((crc ^ data[i]) & 0xFF);
        crc = (crc >> 8) ^ crc32_table[index];
    }
    return crc ^ 0xFFFFFFFF;
}

u32 crc32(std::string_view text) {
    return crc32(reinterpret_cast<const u8*>(text.data()), text.size());
}

} // namespace hola::security
