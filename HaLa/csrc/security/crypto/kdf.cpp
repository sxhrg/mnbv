#include "kdf.hpp"
#include <openssl/evp.h>
#include <openssl/kdf.h>
#include <cstring>

namespace hala {
namespace security {
namespace crypto {

std::vector<uint8_t> KDF::pbkdf2(
    KDFAlgorithm algo,
    const uint8_t* password, size_t password_len,
    const uint8_t* salt, size_t salt_len,
    uint32_t iterations,
    size_t key_len) {

    if (!password || password_len == 0) {
        throw SecurityException("Invalid password", SecurityError::INVALID_PARAMETER);
    }

    if (!salt || salt_len == 0) {
        throw SecurityException("Invalid salt", SecurityError::INVALID_PARAMETER);
    }

    if (key_len == 0) {
        throw SecurityException("Invalid key length", SecurityError::INVALID_PARAMETER);
    }

    const EVP_MD* md;
    switch (algo) {
        case KDFAlgorithm::PBKDF2_SHA256:
            md = EVP_sha256();
            break;
        case KDFAlgorithm::PBKDF2_SHA512:
            md = EVP_sha512();
            break;
        default:
            throw SecurityException("Invalid PBKDF2 algorithm", SecurityError::INVALID_PARAMETER);
    }

    std::vector<uint8_t> result(key_len);

    if (PKCS5_PBKDF2_HMAC(reinterpret_cast<const char*>(password),
                          static_cast<int>(password_len),
                          salt, static_cast<int>(salt_len),
                          static_cast<int>(iterations),
                          md, static_cast<int>(key_len),
                          result.data()) != 1) {
        throw SecurityException("PBKDF2 derivation failed", SecurityError::CRYPTO_ERROR);
    }

    return result;
}

std::vector<uint8_t> KDF::argon2(
    KDFAlgorithm algo,
    const uint8_t* password, size_t password_len,
    const uint8_t* salt, size_t salt_len,
    const KDFParams& params,
    size_t key_len) {

    // Note: Argon2 requires external library (libargon2)
    // This is a placeholder implementation
    // In production, use libargon2 or similar

    throw SecurityException("Argon2 not implemented (requires libargon2)",
                          SecurityError::INVALID_PARAMETER);
}

std::vector<uint8_t> KDF::hkdf(
    KDFAlgorithm algo,
    const uint8_t* key, size_t key_len,
    const uint8_t* salt, size_t salt_len,
    const uint8_t* info, size_t info_len,
    size_t output_len) {

    if (!key || key_len == 0) {
        throw SecurityException("Invalid key", SecurityError::INVALID_PARAMETER);
    }

    if (output_len == 0) {
        throw SecurityException("Invalid output length", SecurityError::INVALID_PARAMETER);
    }

    const EVP_MD* md;
    switch (algo) {
        case KDFAlgorithm::HKDF_SHA256:
            md = EVP_sha256();
            break;
        case KDFAlgorithm::HKDF_SHA512:
            md = EVP_sha512();
            break;
        default:
            throw SecurityException("Invalid HKDF algorithm", SecurityError::INVALID_PARAMETER);
    }

    EVP_PKEY_CTX* pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF, nullptr);
    if (!pctx) {
        throw SecurityException("Failed to create HKDF context", SecurityError::CRYPTO_ERROR);
    }

    std::vector<uint8_t> result(output_len);
    size_t outlen = output_len;

    do {
        if (EVP_PKEY_derive_init(pctx) != 1) {
            break;
        }

        if (EVP_PKEY_CTX_set_hkdf_md(pctx, md) != 1) {
            break;
        }

        if (EVP_PKEY_CTX_set1_hkdf_key(pctx, key, static_cast<int>(key_len)) != 1) {
            break;
        }

        if (salt && salt_len > 0) {
            if (EVP_PKEY_CTX_set1_hkdf_salt(pctx, salt, static_cast<int>(salt_len)) != 1) {
                break;
            }
        }

        if (info && info_len > 0) {
            if (EVP_PKEY_CTX_add1_hkdf_info(pctx, info, static_cast<int>(info_len)) != 1) {
                break;
            }
        }

        if (EVP_PKEY_derive(pctx, result.data(), &outlen) != 1) {
            break;
        }

        EVP_PKEY_CTX_free(pctx);
        result.resize(outlen);
        return result;

    } while (false);

    EVP_PKEY_CTX_free(pctx);
    throw SecurityException("HKDF derivation failed", SecurityError::CRYPTO_ERROR);
}

std::vector<uint8_t> KDF::derive(
    KDFAlgorithm algo,
    const uint8_t* input, size_t input_len,
    const uint8_t* salt, size_t salt_len,
    const KDFParams& params,
    size_t output_len) {

    switch (algo) {
        case KDFAlgorithm::PBKDF2_SHA256:
        case KDFAlgorithm::PBKDF2_SHA512:
            return pbkdf2(algo, input, input_len, salt, salt_len,
                         params.iterations, output_len);

        case KDFAlgorithm::ARGON2I:
        case KDFAlgorithm::ARGON2D:
        case KDFAlgorithm::ARGON2ID:
            return argon2(algo, input, input_len, salt, salt_len,
                         params, output_len);

        case KDFAlgorithm::HKDF_SHA256:
        case KDFAlgorithm::HKDF_SHA512:
            return hkdf(algo, input, input_len, salt, salt_len,
                       params.info, params.info_len, output_len);

        default:
            throw SecurityException("Unsupported KDF algorithm", SecurityError::INVALID_PARAMETER);
    }
}

} // namespace crypto
} // namespace security
} // namespace hala
