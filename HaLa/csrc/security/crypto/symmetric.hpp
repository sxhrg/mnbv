#pragma once

#include "../security_common.hpp"
#include <vector>

namespace hala {
namespace security {
namespace crypto {

// Symmetric cipher algorithms
enum class SymmetricAlgorithm {
    AES_128_GCM,
    AES_192_GCM,
    AES_256_GCM,
    AES_128_CBC,
    AES_192_CBC,
    AES_256_CBC,
    CHACHA20_POLY1305
};

// Symmetric cipher mode
enum class CipherMode {
    ENCRYPT,
    DECRYPT
};

// Symmetric cipher context
class SymmetricCipher {
public:
    explicit SymmetricCipher(SymmetricAlgorithm algo);
    ~SymmetricCipher();

    // Non-copyable
    SymmetricCipher(const SymmetricCipher&) = delete;
    SymmetricCipher& operator=(const SymmetricCipher&) = delete;

    // Initialize cipher with key and IV
    void init(CipherMode mode, const uint8_t* key, size_t key_len,
              const uint8_t* iv, size_t iv_len);

    // Set additional authenticated data (for AEAD modes)
    void set_aad(const uint8_t* aad, size_t aad_len);

    // Update cipher with data
    size_t update(const uint8_t* input, size_t input_len,
                  uint8_t* output, size_t output_len);

    // Finalize cipher operation
    size_t finalize(uint8_t* output, size_t output_len);

    // Get authentication tag (for AEAD modes)
    void get_tag(uint8_t* tag, size_t tag_len);

    // Set authentication tag for verification (for AEAD modes, decrypt)
    void set_tag(const uint8_t* tag, size_t tag_len);

    // One-shot encryption
    static std::vector<uint8_t> encrypt(
        SymmetricAlgorithm algo,
        const uint8_t* plaintext, size_t plaintext_len,
        const uint8_t* key, size_t key_len,
        const uint8_t* iv, size_t iv_len,
        const uint8_t* aad = nullptr, size_t aad_len = 0);

    // One-shot decryption
    static std::vector<uint8_t> decrypt(
        SymmetricAlgorithm algo,
        const uint8_t* ciphertext, size_t ciphertext_len,
        const uint8_t* key, size_t key_len,
        const uint8_t* iv, size_t iv_len,
        const uint8_t* tag, size_t tag_len,
        const uint8_t* aad = nullptr, size_t aad_len = 0);

    // Get key size for algorithm
    static size_t get_key_size(SymmetricAlgorithm algo);

    // Get IV size for algorithm
    static size_t get_iv_size(SymmetricAlgorithm algo);

    // Get tag size for AEAD algorithms
    static size_t get_tag_size(SymmetricAlgorithm algo);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace crypto
} // namespace security
} // namespace hala
