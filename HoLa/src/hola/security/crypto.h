// hola/security/crypto.h - Cryptographic primitives
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <cstring>

namespace hola::security {

// Secure key container that zeroizes memory on destruction
struct SecureKey {
    std::array<u8, 32> data{};
    i32 size = 32; // 16 for AES-128, 32 for AES-256

    SecureKey() = default;
    explicit SecureKey(const std::array<u8, 32>& key) : data(key) {}
    explicit SecureKey(const std::array<u8, 16>& key) : size(16) {
        std::memcpy(data.data(), key.data(), 16);
    }

    ~SecureKey() { zeroize(); }

    SecureKey(const SecureKey& o) : data(o.data), size(o.size) {}
    SecureKey& operator=(const SecureKey& o) {
        if (this != &o) { data = o.data; size = o.size; }
        return *this;
    }
    SecureKey(SecureKey&& o) noexcept : data(o.data), size(o.size) { o.zeroize(); }
    SecureKey& operator=(SecureKey&& o) noexcept {
        if (this != &o) { data = o.data; size = o.size; o.zeroize(); }
        return *this;
    }

    void zeroize() {
        volatile u8* p = data.data();
        for (i32 i = 0; i < 32; ++i) p[i] = 0;
        size = 0;
    }

    bool operator==(const SecureKey& o) const { return data == o.data && size == o.size; }
    bool operator!=(const SecureKey& o) const { return !(*this == o); }
};

// AES block cipher supporting both 128 and 256 bit keys
class AES {
public:
    using Block = std::array<u8, 16>;

    enum class KeySize { AES128 = 16, AES256 = 32 };

    explicit AES(const SecureKey& key);

    // Legacy constructor for AES-256 compatibility
    using Key = std::array<u8, 32>;
    explicit AES(const Key& key);

    KeySize key_size() const { return key_size_; }
    i32 num_rounds() const { return key_size_ == KeySize::AES128 ? 10 : 14; }

    // Single block encrypt/decrypt (ECB)
    Block encrypt_block(const Block& plaintext) const;
    Block decrypt_block(const Block& ciphertext) const;

    // ECB mode: encrypt/decrypt arbitrary data with PKCS7 padding
    std::vector<u8> encrypt(const u8* data, size_t size) const;
    Result<std::vector<u8>> decrypt(const u8* data, size_t size) const;

    // CTR mode: encrypt/decrypt streaming data (no padding needed)
    // nonce must be 12 bytes; counter starts at initial_counter
    std::vector<u8> encrypt_ctr(const u8* data, size_t size,
                                 const u8 nonce[12], u32 initial_counter = 1) const;
    // CTR decrypt is identical to encrypt
    std::vector<u8> decrypt_ctr(const u8* data, size_t size,
                                 const u8 nonce[12], u32 initial_counter = 1) const;

    // Convenience for strings (ECB mode)
    std::vector<u8> encrypt_string(std::string_view text) const;
    Result<std::string> decrypt_string(const u8* data, size_t size) const;

private:
    KeySize key_size_;
    std::array<u8, 240> round_keys_{}; // max size for AES-256

    void key_expansion(const u8* key_data, i32 key_len);
    void sub_bytes(u8 state[16]) const;
    void shift_rows(u8 state[16]) const;
    void mix_columns(u8 state[16]) const;
    void add_round_key(u8 state[16], i32 round) const;
    void inv_sub_bytes(u8 state[16]) const;
    void inv_shift_rows(u8 state[16]) const;
    void inv_mix_columns(u8 state[16]) const;
};

// Backward-compatible alias
using AES256 = AES;

// Derive a key from a password (PBKDF2-HMAC-SHA256)
AES::Key derive_key(std::string_view password, const u8* salt, size_t salt_len, i32 iterations = 10000);

// Generate random bytes (using OS entropy)
void random_bytes(u8* buffer, size_t count);

// HMAC-SHA256
std::array<u8, 32> hmac_sha256(const u8* key, size_t key_len, const u8* data, size_t data_len);

// Constant-time comparison (prevents timing side-channel attacks)
bool constant_time_equal(const u8* a, const u8* b, size_t len);

// Base64 encode/decode
std::string base64_encode(const u8* data, size_t size);
Result<std::vector<u8>> base64_decode(std::string_view encoded);

} // namespace hola::security
