#pragma once

#include "../security_common.hpp"
#include <vector>
#include <memory>

namespace hala {
namespace security {
namespace crypto {

// Asymmetric key types
enum class KeyType {
    RSA_2048,
    RSA_3072,
    RSA_4096,
    EC_P256,
    EC_P384,
    EC_P521,
    ED25519
};

// Padding schemes for RSA
enum class RSAPadding {
    PKCS1,
    OAEP_SHA256,
    OAEP_SHA512,
    PSS_SHA256,
    PSS_SHA512
};

// Public key
class PublicKey {
public:
    PublicKey();
    ~PublicKey();

    // Non-copyable
    PublicKey(const PublicKey&) = delete;
    PublicKey& operator=(const PublicKey&) = delete;

    // Movable
    PublicKey(PublicKey&& other) noexcept;
    PublicKey& operator=(PublicKey&& other) noexcept;

    // Load from PEM
    void load_pem(const uint8_t* data, size_t len);

    // Load from DER
    void load_der(const uint8_t* data, size_t len);

    // Export to PEM
    std::vector<uint8_t> export_pem() const;

    // Export to DER
    std::vector<uint8_t> export_der() const;

    // Verify signature
    bool verify(const uint8_t* data, size_t data_len,
                const uint8_t* signature, size_t sig_len,
                RSAPadding padding = RSAPadding::PSS_SHA256) const;

    // Encrypt (RSA only)
    std::vector<uint8_t> encrypt(const uint8_t* plaintext, size_t len,
                                 RSAPadding padding = RSAPadding::OAEP_SHA256) const;

    // Get key type
    KeyType get_type() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
    friend class PrivateKey;
};

// Private key
class PrivateKey {
public:
    PrivateKey();
    ~PrivateKey();

    // Non-copyable
    PrivateKey(const PrivateKey&) = delete;
    PrivateKey& operator=(const PrivateKey&) = delete;

    // Movable
    PrivateKey(PrivateKey&& other) noexcept;
    PrivateKey& operator=(PrivateKey&& other) noexcept;

    // Generate new key pair
    void generate(KeyType type);

    // Load from PEM
    void load_pem(const uint8_t* data, size_t len, const char* password = nullptr);

    // Load from DER
    void load_der(const uint8_t* data, size_t len);

    // Export to PEM
    std::vector<uint8_t> export_pem(const char* password = nullptr) const;

    // Export to DER
    std::vector<uint8_t> export_der() const;

    // Get public key
    PublicKey get_public_key() const;

    // Sign data
    std::vector<uint8_t> sign(const uint8_t* data, size_t len,
                              RSAPadding padding = RSAPadding::PSS_SHA256) const;

    // Decrypt (RSA only)
    std::vector<uint8_t> decrypt(const uint8_t* ciphertext, size_t len,
                                 RSAPadding padding = RSAPadding::OAEP_SHA256) const;

    // Get key type
    KeyType get_type() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace crypto
} // namespace security
} // namespace hala
