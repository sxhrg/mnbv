// hola/security/crypto.cpp - Encryption utilities
#include "hola/security/crypto.h"
#include "hola/security/hash.h"
#include <cstdio>
#include <cstring>
#include <chrono>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#endif

namespace hola::security {

// ============================================================================
// AES-256 S-Box
// ============================================================================

static constexpr u8 sbox[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16,
};

static constexpr u8 inv_sbox[256] = {
    0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
    0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
    0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
    0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
    0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
    0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
    0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
    0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
    0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
    0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
    0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
    0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
    0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
    0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
    0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
    0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d,
};

// Round constants for key expansion
static constexpr u8 rcon[11] = {
    0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36
};

// ============================================================================
// GF(2^8) multiplication helpers for MixColumns
// ============================================================================

static constexpr u8 xtime(u8 x) {
    return static_cast<u8>((x << 1) ^ (((x >> 7) & 1) * 0x1b));
}

static constexpr u8 gf_mul(u8 a, u8 b) {
    u8 result = 0;
    u8 aa = a;
    u8 bb = b;
    for (int i = 0; i < 8; ++i) {
        if (bb & 1) result ^= aa;
        u8 hi = aa & 0x80;
        aa = static_cast<u8>(aa << 1);
        if (hi) aa ^= 0x1b;
        bb >>= 1;
    }
    return result;
}

// ============================================================================
// AES implementation
// ============================================================================

AES::AES(const SecureKey& key)
    : key_size_(key.size <= 16 ? KeySize::AES128 : KeySize::AES256) {
    round_keys_.fill(0);
    const i32 key_len = key_size_ == KeySize::AES128 ? 16 : 32;
    key_expansion(key.data.data(), key_len);
}

AES::AES(const Key& key)
    : AES(SecureKey(key)) {}

void AES::key_expansion(const u8* key_data, i32 key_len) {
    const i32 total_round_keys = (num_rounds() + 1) * 16;
    std::memcpy(round_keys_.data(), key_data, key_len);

    i32 bytes_generated = key_len;
    i32 rcon_idx = 1;

    while (bytes_generated < total_round_keys) {
        // Grab last 4 bytes
        u8 temp[4];
        std::memcpy(temp, round_keys_.data() + bytes_generated - 4, 4);

        if (bytes_generated % key_len == 0) {
            // RotWord
            u8 t = temp[0];
            temp[0] = temp[1];
            temp[1] = temp[2];
            temp[2] = temp[3];
            temp[3] = t;
            // SubWord
            temp[0] = sbox[temp[0]];
            temp[1] = sbox[temp[1]];
            temp[2] = sbox[temp[2]];
            temp[3] = sbox[temp[3]];
            // XOR with Rcon
            temp[0] ^= rcon[rcon_idx++];
        } else if (key_len == 32 && bytes_generated % key_len == 16) {
            // Extra SubWord for AES-256
            temp[0] = sbox[temp[0]];
            temp[1] = sbox[temp[1]];
            temp[2] = sbox[temp[2]];
            temp[3] = sbox[temp[3]];
        }

        // XOR with word 8 positions back
        for (int i = 0; i < 4; ++i) {
            round_keys_[bytes_generated] =
                round_keys_[bytes_generated - key_len] ^ temp[i];
            ++bytes_generated;
        }
    }
}

void AES::sub_bytes(u8 state[16]) const {
    for (int i = 0; i < 16; ++i) {
        state[i] = sbox[state[i]];
    }
}

void AES::shift_rows(u8 state[16]) const {
    // Row 0: no shift
    // Row 1: shift left 1
    u8 t = state[1];
    state[1] = state[5]; state[5] = state[9]; state[9] = state[13]; state[13] = t;
    // Row 2: shift left 2
    u8 t0 = state[2], t1 = state[6];
    state[2] = state[10]; state[6] = state[14]; state[10] = t0; state[14] = t1;
    // Row 3: shift left 3 (= shift right 1)
    t = state[15];
    state[15] = state[11]; state[11] = state[7]; state[7] = state[3]; state[3] = t;
}

void AES::mix_columns(u8 state[16]) const {
    for (int c = 0; c < 4; ++c) {
        i32 base = c * 4;
        u8 a0 = state[base], a1 = state[base + 1];
        u8 a2 = state[base + 2], a3 = state[base + 3];
        state[base]     = static_cast<u8>(xtime(a0) ^ xtime(a1) ^ a1 ^ a2 ^ a3);
        state[base + 1] = static_cast<u8>(a0 ^ xtime(a1) ^ xtime(a2) ^ a2 ^ a3);
        state[base + 2] = static_cast<u8>(a0 ^ a1 ^ xtime(a2) ^ xtime(a3) ^ a3);
        state[base + 3] = static_cast<u8>(xtime(a0) ^ a0 ^ a1 ^ a2 ^ xtime(a3));
    }
}

void AES::add_round_key(u8 state[16], i32 round) const {
    const u8* rk = round_keys_.data() + round * 16;
    for (int i = 0; i < 16; ++i) {
        state[i] ^= rk[i];
    }
}

void AES::inv_sub_bytes(u8 state[16]) const {
    for (int i = 0; i < 16; ++i) {
        state[i] = inv_sbox[state[i]];
    }
}

void AES::inv_shift_rows(u8 state[16]) const {
    // Row 1: shift right 1
    u8 t = state[13];
    state[13] = state[9]; state[9] = state[5]; state[5] = state[1]; state[1] = t;
    // Row 2: shift right 2
    u8 t0 = state[2], t1 = state[6];
    state[2] = state[10]; state[6] = state[14]; state[10] = t0; state[14] = t1;
    // Row 3: shift right 3 (= shift left 1)
    t = state[3];
    state[3] = state[7]; state[7] = state[11]; state[11] = state[15]; state[15] = t;
}

void AES::inv_mix_columns(u8 state[16]) const {
    for (int c = 0; c < 4; ++c) {
        i32 base = c * 4;
        u8 a0 = state[base], a1 = state[base + 1];
        u8 a2 = state[base + 2], a3 = state[base + 3];
        state[base]     = static_cast<u8>(gf_mul(a0, 0x0e) ^ gf_mul(a1, 0x0b) ^ gf_mul(a2, 0x0d) ^ gf_mul(a3, 0x09));
        state[base + 1] = static_cast<u8>(gf_mul(a0, 0x09) ^ gf_mul(a1, 0x0e) ^ gf_mul(a2, 0x0b) ^ gf_mul(a3, 0x0d));
        state[base + 2] = static_cast<u8>(gf_mul(a0, 0x0d) ^ gf_mul(a1, 0x09) ^ gf_mul(a2, 0x0e) ^ gf_mul(a3, 0x0b));
        state[base + 3] = static_cast<u8>(gf_mul(a0, 0x0b) ^ gf_mul(a1, 0x0d) ^ gf_mul(a2, 0x09) ^ gf_mul(a3, 0x0e));
    }
}

AES::Block AES::encrypt_block(const Block& plaintext) const {
    u8 state[16];
    std::memcpy(state, plaintext.data(), 16);

    add_round_key(state, 0);

    for (i32 round = 1; round < num_rounds(); ++round) {
        sub_bytes(state);
        shift_rows(state);
        mix_columns(state);
        add_round_key(state, round);
    }

    // Final round (no MixColumns)
    sub_bytes(state);
    shift_rows(state);
    add_round_key(state, num_rounds());

    Block result;
    std::memcpy(result.data(), state, 16);
    return result;
}

AES::Block AES::decrypt_block(const Block& ciphertext) const {
    u8 state[16];
    std::memcpy(state, ciphertext.data(), 16);

    add_round_key(state, num_rounds());

    for (i32 round = num_rounds() - 1; round >= 1; --round) {
        inv_shift_rows(state);
        inv_sub_bytes(state);
        add_round_key(state, round);
        inv_mix_columns(state);
    }

    // Final round (no InvMixColumns)
    inv_shift_rows(state);
    inv_sub_bytes(state);
    add_round_key(state, 0);

    Block result;
    std::memcpy(result.data(), state, 16);
    return result;
}

std::vector<u8> AES::encrypt(const u8* data, size_t size) const {
    // PKCS7 padding
    u8 pad_len = static_cast<u8>(16 - (size % 16));
    size_t padded_size = size + pad_len;

    std::vector<u8> padded(padded_size);
    std::memcpy(padded.data(), data, size);
    for (size_t i = size; i < padded_size; ++i) {
        padded[i] = pad_len;
    }

    std::vector<u8> output(padded_size);
    for (size_t offset = 0; offset < padded_size; offset += 16) {
        Block block;
        std::memcpy(block.data(), padded.data() + offset, 16);
        Block encrypted = encrypt_block(block);
        std::memcpy(output.data() + offset, encrypted.data(), 16);
    }
    return output;
}

Result<std::vector<u8>> AES::decrypt(const u8* data, size_t size) const {
    if (size == 0 || size % 16 != 0) {
        return Status::invalid_argument("Ciphertext size must be a positive multiple of 16", "security");
    }

    std::vector<u8> output(size);
    for (size_t offset = 0; offset < size; offset += 16) {
        Block block;
        std::memcpy(block.data(), data + offset, 16);
        Block decrypted = decrypt_block(block);
        std::memcpy(output.data() + offset, decrypted.data(), 16);
    }

    // Remove PKCS7 padding
    u8 pad_len = output.back();
    if (pad_len == 0 || pad_len > 16) {
        return Status::invalid_argument("Invalid PKCS7 padding", "security");
    }
    for (size_t i = size - pad_len; i < size; ++i) {
        if (output[i] != pad_len) {
            return Status::invalid_argument("Invalid PKCS7 padding", "security");
        }
    }
    output.resize(size - pad_len);
    return output;
}

std::vector<u8> AES::encrypt_string(std::string_view text) const {
    return encrypt(reinterpret_cast<const u8*>(text.data()), text.size());
}

Result<std::string> AES::decrypt_string(const u8* data, size_t size) const {
    auto result = decrypt(data, size);
    if (!result.ok()) return result.error();
    auto& bytes = result.value();
    return std::string(bytes.begin(), bytes.end());
}

// ============================================================================
// HMAC-SHA256
// ============================================================================

std::array<u8, 32> hmac_sha256(const u8* key, size_t key_len,
                                const u8* data, size_t data_len) {
    constexpr size_t block_size = 64;
    u8 key_block[block_size] = {};

    // If key > block_size, hash it first
    if (key_len > block_size) {
        auto hashed = sha256(key, key_len);
        std::memcpy(key_block, hashed.bytes.data(), 32);
    } else {
        std::memcpy(key_block, key, key_len);
    }

    // Inner padding
    u8 i_key_pad[block_size];
    for (size_t i = 0; i < block_size; ++i) {
        i_key_pad[i] = key_block[i] ^ 0x36;
    }

    // Outer padding
    u8 o_key_pad[block_size];
    for (size_t i = 0; i < block_size; ++i) {
        o_key_pad[i] = key_block[i] ^ 0x5c;
    }

    // Inner hash: SHA256(i_key_pad || data)
    SHA256Hasher inner;
    inner.update(i_key_pad, block_size);
    inner.update(data, data_len);
    auto inner_hash = inner.finalize();

    // Outer hash: SHA256(o_key_pad || inner_hash)
    SHA256Hasher outer;
    outer.update(o_key_pad, block_size);
    outer.update(inner_hash.bytes.data(), 32);
    auto outer_hash = outer.finalize();

    return outer_hash.bytes;
}

// ============================================================================
// PBKDF2-HMAC-SHA256
// ============================================================================

AES::Key derive_key(std::string_view password, const u8* salt, size_t salt_len,
                    i32 iterations) {
    AES::Key result = {};

    // PBKDF2 with dkLen=32, so we need 1 block (block_index=1)
    // U1 = HMAC(password, salt || INT_32_BE(1))
    std::vector<u8> salt_block(salt_len + 4);
    std::memcpy(salt_block.data(), salt, salt_len);
    // Big-endian block index = 1
    salt_block[salt_len]     = 0;
    salt_block[salt_len + 1] = 0;
    salt_block[salt_len + 2] = 0;
    salt_block[salt_len + 3] = 1;

    auto pw = reinterpret_cast<const u8*>(password.data());
    auto pw_len = password.size();

    auto u = hmac_sha256(pw, pw_len, salt_block.data(), salt_block.size());
    std::array<u8, 32> t = u;

    for (i32 i = 1; i < iterations; ++i) {
        u = hmac_sha256(pw, pw_len, u.data(), 32);
        for (int j = 0; j < 32; ++j) {
            t[j] ^= u[j];
        }
    }

    std::memcpy(result.data(), t.data(), 32);
    return result;
}

// ============================================================================
// Constant-time comparison
// ============================================================================

bool constant_time_equal(const u8* a, const u8* b, size_t len) {
    volatile u8 diff = 0;
    for (size_t i = 0; i < len; ++i) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

// ============================================================================
// CTR mode
// ============================================================================

std::vector<u8> AES::encrypt_ctr(const u8* data, size_t size,
                                 const u8 nonce[12], u32 initial_counter) const {
    std::vector<u8> output(size);
    Block counter_block{};
    std::memcpy(counter_block.data(), nonce, 12);

    size_t offset = 0;
    u32 ctr = initial_counter;
    while (offset < size) {
        // Set counter bytes (big-endian)
        counter_block[12] = static_cast<u8>((ctr >> 24) & 0xFF);
        counter_block[13] = static_cast<u8>((ctr >> 16) & 0xFF);
        counter_block[14] = static_cast<u8>((ctr >> 8) & 0xFF);
        counter_block[15] = static_cast<u8>(ctr & 0xFF);

        Block keystream = encrypt_block(counter_block);

        size_t chunk = (size - offset < 16) ? (size - offset) : 16;
        for (size_t i = 0; i < chunk; ++i) {
            output[offset + i] = data[offset + i] ^ keystream[i];
        }
        offset += chunk;
        ++ctr;
    }
    return output;
}

std::vector<u8> AES::decrypt_ctr(const u8* data, size_t size,
                                 const u8 nonce[12], u32 initial_counter) const {
    return encrypt_ctr(data, size, nonce, initial_counter);
}

// ============================================================================
// Random bytes
// ============================================================================

void random_bytes(u8* buffer, size_t count) {
#ifdef _WIN32
    BCryptGenRandom(nullptr, buffer, static_cast<ULONG>(count),
                    BCRYPT_USE_SYSTEM_PREFERRED_RNG);
#else
    // Fallback: read from /dev/urandom
    FILE* f = std::fopen("/dev/urandom", "rb");
    if (f) {
        std::fread(buffer, 1, count, f);
        std::fclose(f);
    } else {
        // Last resort: seed from time + address entropy
        auto seed = static_cast<u64>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count());
        seed ^= reinterpret_cast<u64>(buffer);
        for (size_t i = 0; i < count; ++i) {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            buffer[i] = static_cast<u8>(seed >> 33);
        }
    }
#endif
}

// ============================================================================
// Base64
// ============================================================================

static constexpr char b64_table[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64_encode(const u8* data, size_t size) {
    std::string result;
    result.reserve(((size + 2) / 3) * 4);

    for (size_t i = 0; i < size; i += 3) {
        u32 triple = static_cast<u32>(data[i]) << 16;
        if (i + 1 < size) triple |= static_cast<u32>(data[i + 1]) << 8;
        if (i + 2 < size) triple |= static_cast<u32>(data[i + 2]);

        result.push_back(b64_table[(triple >> 18) & 0x3F]);
        result.push_back(b64_table[(triple >> 12) & 0x3F]);
        result.push_back((i + 1 < size) ? b64_table[(triple >> 6) & 0x3F] : '=');
        result.push_back((i + 2 < size) ? b64_table[triple & 0x3F] : '=');
    }
    return result;
}

static i32 b64_decode_char(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

Result<std::vector<u8>> base64_decode(std::string_view encoded) {
    if (encoded.empty()) return std::vector<u8>{};
    if (encoded.size() % 4 != 0) {
        return Status::invalid_argument("Base64 input length must be a multiple of 4", "security");
    }

    std::vector<u8> result;
    result.reserve((encoded.size() / 4) * 3);

    for (size_t i = 0; i < encoded.size(); i += 4) {
        i32 a = b64_decode_char(encoded[i]);
        i32 b = b64_decode_char(encoded[i + 1]);
        if (a < 0 || b < 0) {
            return Status::invalid_argument("Invalid base64 character", "security");
        }

        u32 triple = (static_cast<u32>(a) << 18) | (static_cast<u32>(b) << 12);

        if (encoded[i + 2] != '=') {
            i32 c = b64_decode_char(encoded[i + 2]);
            if (c < 0) return Status::invalid_argument("Invalid base64 character", "security");
            triple |= static_cast<u32>(c) << 6;
        }
        if (encoded[i + 3] != '=') {
            i32 d = b64_decode_char(encoded[i + 3]);
            if (d < 0) return Status::invalid_argument("Invalid base64 character", "security");
            triple |= static_cast<u32>(d);
        }

        result.push_back(static_cast<u8>((triple >> 16) & 0xFF));
        if (encoded[i + 2] != '=') result.push_back(static_cast<u8>((triple >> 8) & 0xFF));
        if (encoded[i + 3] != '=') result.push_back(static_cast<u8>(triple & 0xFF));
    }
    return result;
}

} // namespace hola::security
