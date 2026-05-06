#include "hash.hpp"
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <cstring>

namespace hala {
namespace security {
namespace crypto {

// Hash implementation
class Hash::Impl {
public:
    EVP_MD_CTX* ctx;
    HashAlgorithm algo;

    Impl() : ctx(nullptr), algo(HashAlgorithm::SHA256) {
        ctx = EVP_MD_CTX_new();
        if (!ctx) {
            throw SecurityException("Failed to create hash context", SecurityError::CRYPTO_ERROR);
        }
    }

    ~Impl() {
        if (ctx) {
            EVP_MD_CTX_free(ctx);
        }
    }

    const EVP_MD* get_md() {
        switch (algo) {
            case HashAlgorithm::SHA256:
                return EVP_sha256();
            case HashAlgorithm::SHA384:
                return EVP_sha384();
            case HashAlgorithm::SHA512:
                return EVP_sha512();
            case HashAlgorithm::SHA3_256:
                return EVP_sha3_256();
            case HashAlgorithm::SHA3_384:
                return EVP_sha3_384();
            case HashAlgorithm::SHA3_512:
                return EVP_sha3_512();
            case HashAlgorithm::BLAKE3:
                // Note: BLAKE3 requires external library, fallback to SHA256
                return EVP_sha256();
            default:
                throw SecurityException("Unsupported hash algorithm", SecurityError::INVALID_PARAMETER);
        }
    }
};

Hash::Hash(HashAlgorithm algo) : impl_(std::make_unique<Impl>()) {
    impl_->algo = algo;
    reset();
}

Hash::~Hash() = default;

void Hash::update(const uint8_t* data, size_t len) {
    if (!data || len == 0) {
        return;
    }

    if (EVP_DigestUpdate(impl_->ctx, data, len) != 1) {
        throw SecurityException("Hash update failed", SecurityError::CRYPTO_ERROR);
    }
}

std::vector<uint8_t> Hash::finalize() {
    std::vector<uint8_t> result(EVP_MD_size(impl_->get_md()));
    unsigned int len;

    if (EVP_DigestFinal_ex(impl_->ctx, result.data(), &len) != 1) {
        throw SecurityException("Hash finalization failed", SecurityError::CRYPTO_ERROR);
    }

    result.resize(len);
    return result;
}

void Hash::reset() {
    if (EVP_DigestInit_ex(impl_->ctx, impl_->get_md(), nullptr) != 1) {
        throw SecurityException("Hash initialization failed", SecurityError::CRYPTO_ERROR);
    }
}

std::vector<uint8_t> Hash::compute(HashAlgorithm algo, const uint8_t* data, size_t len) {
    Hash hash(algo);
    if (data && len > 0) {
        hash.update(data, len);
    }
    return hash.finalize();
}

size_t Hash::get_hash_size(HashAlgorithm algo) {
    switch (algo) {
        case HashAlgorithm::SHA256:
        case HashAlgorithm::SHA3_256:
        case HashAlgorithm::BLAKE3:
            return 32;
        case HashAlgorithm::SHA384:
        case HashAlgorithm::SHA3_384:
            return 48;
        case HashAlgorithm::SHA512:
        case HashAlgorithm::SHA3_512:
            return 64;
        default:
            return 0;
    }
}

// HMAC implementation
class HMAC::Impl {
public:
    HMAC_CTX* ctx;
    HashAlgorithm algo;
    bool initialized;

    Impl() : ctx(nullptr), algo(HashAlgorithm::SHA256), initialized(false) {
        ctx = HMAC_CTX_new();
        if (!ctx) {
            throw SecurityException("Failed to create HMAC context", SecurityError::CRYPTO_ERROR);
        }
    }

    ~Impl() {
        if (ctx) {
            HMAC_CTX_free(ctx);
        }
    }

    const EVP_MD* get_md() {
        switch (algo) {
            case HashAlgorithm::SHA256:
                return EVP_sha256();
            case HashAlgorithm::SHA384:
                return EVP_sha384();
            case HashAlgorithm::SHA512:
                return EVP_sha512();
            case HashAlgorithm::SHA3_256:
                return EVP_sha3_256();
            case HashAlgorithm::SHA3_384:
                return EVP_sha3_384();
            case HashAlgorithm::SHA3_512:
                return EVP_sha3_512();
            case HashAlgorithm::BLAKE3:
                return EVP_sha256();
            default:
                throw SecurityException("Unsupported hash algorithm", SecurityError::INVALID_PARAMETER);
        }
    }
};

HMAC::HMAC(HashAlgorithm algo) : impl_(std::make_unique<Impl>()) {
    impl_->algo = algo;
}

HMAC::~HMAC() = default;

void HMAC::init(const uint8_t* key, size_t key_len) {
    if (!key || key_len == 0) {
        throw SecurityException("Invalid HMAC key", SecurityError::INVALID_PARAMETER);
    }

    if (HMAC_Init_ex(impl_->ctx, key, static_cast<int>(key_len),
                     impl_->get_md(), nullptr) != 1) {
        throw SecurityException("HMAC initialization failed", SecurityError::CRYPTO_ERROR);
    }

    impl_->initialized = true;
}

void HMAC::update(const uint8_t* data, size_t len) {
    if (!impl_->initialized) {
        throw SecurityException("HMAC not initialized", SecurityError::INVALID_PARAMETER);
    }

    if (!data || len == 0) {
        return;
    }

    if (HMAC_Update(impl_->ctx, data, len) != 1) {
        throw SecurityException("HMAC update failed", SecurityError::CRYPTO_ERROR);
    }
}

std::vector<uint8_t> HMAC::finalize() {
    if (!impl_->initialized) {
        throw SecurityException("HMAC not initialized", SecurityError::INVALID_PARAMETER);
    }

    std::vector<uint8_t> result(EVP_MD_size(impl_->get_md()));
    unsigned int len;

    if (HMAC_Final(impl_->ctx, result.data(), &len) != 1) {
        throw SecurityException("HMAC finalization failed", SecurityError::CRYPTO_ERROR);
    }

    result.resize(len);
    impl_->initialized = false;
    return result;
}

void HMAC::reset() {
    impl_->initialized = false;
}

std::vector<uint8_t> HMAC::compute(HashAlgorithm algo,
                                   const uint8_t* key, size_t key_len,
                                   const uint8_t* data, size_t data_len) {
    HMAC hmac(algo);
    hmac.init(key, key_len);
    if (data && data_len > 0) {
        hmac.update(data, data_len);
    }
    return hmac.finalize();
}

bool HMAC::verify(HashAlgorithm algo,
                  const uint8_t* key, size_t key_len,
                  const uint8_t* data, size_t data_len,
                  const uint8_t* mac, size_t mac_len) {
    auto computed = compute(algo, key, key_len, data, data_len);
    if (computed.size() != mac_len) {
        return false;
    }
    return constant_time_compare(computed.data(), mac, mac_len);
}

} // namespace crypto
} // namespace security
} // namespace hala
