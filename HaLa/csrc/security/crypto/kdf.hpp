#pragma once

#include "../security_common.hpp"
#include <vector>

namespace hala {
namespace security {
namespace crypto {

// Key derivation function type
enum class KDFAlgorithm {
    PBKDF2_SHA256,
    PBKDF2_SHA512,
    ARGON2I,
    ARGON2D,
    ARGON2ID,
    HKDF_SHA256,
    HKDF_SHA512
};

// Key derivation parameters
struct KDFParams {
    // PBKDF2 parameters
    uint32_t iterations = 100000;

    // Argon2 parameters
    uint32_t memory_cost = 65536;  // in KiB
    uint32_t time_cost = 3;
    uint32_t parallelism = 4;

    // HKDF parameters
    const uint8_t* info = nullptr;
    size_t info_len = 0;
};

// Key derivation function
class KDF {
public:
    // Derive key using PBKDF2
    static std::vector<uint8_t> pbkdf2(
        KDFAlgorithm algo,
        const uint8_t* password, size_t password_len,
        const uint8_t* salt, size_t salt_len,
        uint32_t iterations,
        size_t key_len);

    // Derive key using Argon2
    static std::vector<uint8_t> argon2(
        KDFAlgorithm algo,
        const uint8_t* password, size_t password_len,
        const uint8_t* salt, size_t salt_len,
        const KDFParams& params,
        size_t key_len);

    // Derive key using HKDF
    static std::vector<uint8_t> hkdf(
        KDFAlgorithm algo,
        const uint8_t* key, size_t key_len,
        const uint8_t* salt, size_t salt_len,
        const uint8_t* info, size_t info_len,
        size_t output_len);

    // Generic derive function
    static std::vector<uint8_t> derive(
        KDFAlgorithm algo,
        const uint8_t* input, size_t input_len,
        const uint8_t* salt, size_t salt_len,
        const KDFParams& params,
        size_t output_len);
};

} // namespace crypto
} // namespace security
} // namespace hala
