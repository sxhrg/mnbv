#pragma once

#include "../security_common.hpp"
#include <vector>

namespace hala {
namespace security {
namespace crypto {

// Hash algorithms
enum class HashAlgorithm {
    SHA256,
    SHA384,
    SHA512,
    SHA3_256,
    SHA3_384,
    SHA3_512,
    BLAKE3
};

// Hash context
class Hash {
public:
    explicit Hash(HashAlgorithm algo);
    ~Hash();

    // Non-copyable
    Hash(const Hash&) = delete;
    Hash& operator=(const Hash&) = delete;

    // Update hash with data
    void update(const uint8_t* data, size_t len);

    // Finalize and get hash
    std::vector<uint8_t> finalize();

    // Reset hash state
    void reset();

    // One-shot hash
    static std::vector<uint8_t> compute(HashAlgorithm algo,
                                        const uint8_t* data, size_t len);

    // Get hash size
    static size_t get_hash_size(HashAlgorithm algo);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// HMAC (Hash-based Message Authentication Code)
class HMAC {
public:
    explicit HMAC(HashAlgorithm algo);
    ~HMAC();

    // Non-copyable
    HMAC(const HMAC&) = delete;
    HMAC& operator=(const HMAC&) = delete;

    // Initialize with key
    void init(const uint8_t* key, size_t key_len);

    // Update with data
    void update(const uint8_t* data, size_t len);

    // Finalize and get HMAC
    std::vector<uint8_t> finalize();

    // Reset state
    void reset();

    // One-shot HMAC
    static std::vector<uint8_t> compute(HashAlgorithm algo,
                                        const uint8_t* key, size_t key_len,
                                        const uint8_t* data, size_t data_len);

    // Verify HMAC
    static bool verify(HashAlgorithm algo,
                       const uint8_t* key, size_t key_len,
                       const uint8_t* data, size_t data_len,
                       const uint8_t* mac, size_t mac_len);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace crypto
} // namespace security
} // namespace hala
