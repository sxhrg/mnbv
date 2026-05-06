#include "asymmetric.hpp"
#include <openssl/rsa.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/bio.h>
#include <openssl/err.h>

namespace hala {
namespace security {
namespace crypto {

// PublicKey implementation
class PublicKey::Impl {
public:
    EVP_PKEY* pkey;
    KeyType type;

    Impl() : pkey(nullptr), type(KeyType::RSA_2048) {}

    ~Impl() {
        if (pkey) {
            EVP_PKEY_free(pkey);
        }
    }
};

PublicKey::PublicKey() : impl_(std::make_unique<Impl>()) {}
PublicKey::~PublicKey() = default;

PublicKey::PublicKey(PublicKey&& other) noexcept = default;
PublicKey& PublicKey::operator=(PublicKey&& other) noexcept = default;

void PublicKey::load_pem(const uint8_t* data, size_t len) {
    BIO* bio = BIO_new_mem_buf(data, static_cast<int>(len));
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    EVP_PKEY* pkey = PEM_read_bio_PUBKEY(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);

    if (!pkey) {
        throw SecurityException("Failed to load public key from PEM", SecurityError::CRYPTO_ERROR);
    }

    if (impl_->pkey) {
        EVP_PKEY_free(impl_->pkey);
    }
    impl_->pkey = pkey;
}

void PublicKey::load_der(const uint8_t* data, size_t len) {
    const uint8_t* p = data;
    EVP_PKEY* pkey = d2i_PUBKEY(nullptr, &p, static_cast<long>(len));

    if (!pkey) {
        throw SecurityException("Failed to load public key from DER", SecurityError::CRYPTO_ERROR);
    }

    if (impl_->pkey) {
        EVP_PKEY_free(impl_->pkey);
    }
    impl_->pkey = pkey;
}

std::vector<uint8_t> PublicKey::export_pem() const {
    if (!impl_->pkey) {
        throw SecurityException("No public key loaded", SecurityError::INVALID_PARAMETER);
    }

    BIO* bio = BIO_new(BIO_s_mem());
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    if (PEM_write_bio_PUBKEY(bio, impl_->pkey) != 1) {
        BIO_free(bio);
        throw SecurityException("Failed to export public key to PEM", SecurityError::CRYPTO_ERROR);
    }

    BUF_MEM* mem;
    BIO_get_mem_ptr(bio, &mem);
    std::vector<uint8_t> result(mem->data, mem->data + mem->length);
    BIO_free(bio);

    return result;
}

std::vector<uint8_t> PublicKey::export_der() const {
    if (!impl_->pkey) {
        throw SecurityException("No public key loaded", SecurityError::INVALID_PARAMETER);
    }

    BIO* bio = BIO_new(BIO_s_mem());
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    if (i2d_PUBKEY_bio(bio, impl_->pkey) != 1) {
        BIO_free(bio);
        throw SecurityException("Failed to export public key to DER", SecurityError::CRYPTO_ERROR);
    }

    BUF_MEM* mem;
    BIO_get_mem_ptr(bio, &mem);
    std::vector<uint8_t> result(mem->data, mem->data + mem->length);
    BIO_free(bio);

    return result;
}

bool PublicKey::verify(const uint8_t* data, size_t data_len,
                       const uint8_t* signature, size_t sig_len,
                       RSAPadding padding) const {
    if (!impl_->pkey) {
        throw SecurityException("No public key loaded", SecurityError::INVALID_PARAMETER);
    }

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) {
        return false;
    }

    bool result = false;
    do {
        const EVP_MD* md = EVP_sha256();
        if (EVP_DigestVerifyInit(ctx, nullptr, md, nullptr, impl_->pkey) != 1) {
            break;
        }

        if (EVP_DigestVerify(ctx, signature, sig_len, data, data_len) == 1) {
            result = true;
        }
    } while (false);

    EVP_MD_CTX_free(ctx);
    return result;
}

std::vector<uint8_t> PublicKey::encrypt(const uint8_t* plaintext, size_t len,
                                        RSAPadding padding) const {
    if (!impl_->pkey) {
        throw SecurityException("No public key loaded", SecurityError::INVALID_PARAMETER);
    }

    EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new(impl_->pkey, nullptr);
    if (!ctx) {
        throw SecurityException("Failed to create context", SecurityError::CRYPTO_ERROR);
    }

    std::vector<uint8_t> result;
    do {
        if (EVP_PKEY_encrypt_init(ctx) != 1) {
            break;
        }

        int pad = RSA_PKCS1_OAEP_PADDING;
        if (EVP_PKEY_CTX_set_rsa_padding(ctx, pad) != 1) {
            break;
        }

        size_t outlen;
        if (EVP_PKEY_encrypt(ctx, nullptr, &outlen, plaintext, len) != 1) {
            break;
        }

        result.resize(outlen);
        if (EVP_PKEY_encrypt(ctx, result.data(), &outlen, plaintext, len) != 1) {
            result.clear();
            break;
        }

        result.resize(outlen);
    } while (false);

    EVP_PKEY_CTX_free(ctx);

    if (result.empty()) {
        throw SecurityException("Encryption failed", SecurityError::CRYPTO_ERROR);
    }

    return result;
}

KeyType PublicKey::get_type() const {
    return impl_->type;
}

// PrivateKey implementation
class PrivateKey::Impl {
public:
    EVP_PKEY* pkey;
    KeyType type;

    Impl() : pkey(nullptr), type(KeyType::RSA_2048) {}

    ~Impl() {
        if (pkey) {
            EVP_PKEY_free(pkey);
        }
    }
};

PrivateKey::PrivateKey() : impl_(std::make_unique<Impl>()) {}
PrivateKey::~PrivateKey() = default;

PrivateKey::PrivateKey(PrivateKey&& other) noexcept = default;
PrivateKey& PrivateKey::operator=(PrivateKey&& other) noexcept = default;

void PrivateKey::generate(KeyType type) {
    EVP_PKEY_CTX* ctx = nullptr;
    EVP_PKEY* pkey = nullptr;

    switch (type) {
        case KeyType::RSA_2048:
        case KeyType::RSA_3072:
        case KeyType::RSA_4096: {
            int bits = (type == KeyType::RSA_2048) ? 2048 :
                      (type == KeyType::RSA_3072) ? 3072 : 4096;
            ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
            if (!ctx || EVP_PKEY_keygen_init(ctx) != 1 ||
                EVP_PKEY_CTX_set_rsa_keygen_bits(ctx, bits) != 1 ||
                EVP_PKEY_keygen(ctx, &pkey) != 1) {
                if (ctx) EVP_PKEY_CTX_free(ctx);
                throw SecurityException("RSA key generation failed", SecurityError::CRYPTO_ERROR);
            }
            break;
        }
        case KeyType::EC_P256:
        case KeyType::EC_P384:
        case KeyType::EC_P521: {
            int nid = (type == KeyType::EC_P256) ? NID_X9_62_prime256v1 :
                     (type == KeyType::EC_P384) ? NID_secp384r1 : NID_secp521r1;
            ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
            if (!ctx || EVP_PKEY_keygen_init(ctx) != 1 ||
                EVP_PKEY_CTX_set_ec_paramgen_curve_nid(ctx, nid) != 1 ||
                EVP_PKEY_keygen(ctx, &pkey) != 1) {
                if (ctx) EVP_PKEY_CTX_free(ctx);
                throw SecurityException("EC key generation failed", SecurityError::CRYPTO_ERROR);
            }
            break;
        }
        case KeyType::ED25519: {
            ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, nullptr);
            if (!ctx || EVP_PKEY_keygen_init(ctx) != 1 ||
                EVP_PKEY_keygen(ctx, &pkey) != 1) {
                if (ctx) EVP_PKEY_CTX_free(ctx);
                throw SecurityException("Ed25519 key generation failed", SecurityError::CRYPTO_ERROR);
            }
            break;
        }
        default:
            throw SecurityException("Unsupported key type", SecurityError::INVALID_PARAMETER);
    }

    EVP_PKEY_CTX_free(ctx);

    if (impl_->pkey) {
        EVP_PKEY_free(impl_->pkey);
    }
    impl_->pkey = pkey;
    impl_->type = type;
}

void PrivateKey::load_pem(const uint8_t* data, size_t len, const char* password) {
    BIO* bio = BIO_new_mem_buf(data, static_cast<int>(len));
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr,
                                              const_cast<char*>(password));
    BIO_free(bio);

    if (!pkey) {
        throw SecurityException("Failed to load private key from PEM", SecurityError::CRYPTO_ERROR);
    }

    if (impl_->pkey) {
        EVP_PKEY_free(impl_->pkey);
    }
    impl_->pkey = pkey;
}

void PrivateKey::load_der(const uint8_t* data, size_t len) {
    const uint8_t* p = data;
    EVP_PKEY* pkey = d2i_PrivateKey(EVP_PKEY_RSA, nullptr, &p, static_cast<long>(len));

    if (!pkey) {
        throw SecurityException("Failed to load private key from DER", SecurityError::CRYPTO_ERROR);
    }

    if (impl_->pkey) {
        EVP_PKEY_free(impl_->pkey);
    }
    impl_->pkey = pkey;
}

std::vector<uint8_t> PrivateKey::export_pem(const char* password) const {
    if (!impl_->pkey) {
        throw SecurityException("No private key loaded", SecurityError::INVALID_PARAMETER);
    }

    BIO* bio = BIO_new(BIO_s_mem());
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    int ret;
    if (password) {
        ret = PEM_write_bio_PrivateKey(bio, impl_->pkey, EVP_aes_256_cbc(),
                                       nullptr, 0, nullptr, const_cast<char*>(password));
    } else {
        ret = PEM_write_bio_PrivateKey(bio, impl_->pkey, nullptr,
                                       nullptr, 0, nullptr, nullptr);
    }

    if (ret != 1) {
        BIO_free(bio);
        throw SecurityException("Failed to export private key to PEM", SecurityError::CRYPTO_ERROR);
    }

    BUF_MEM* mem;
    BIO_get_mem_ptr(bio, &mem);
    std::vector<uint8_t> result(mem->data, mem->data + mem->length);
    BIO_free(bio);

    return result;
}

std::vector<uint8_t> PrivateKey::export_der() const {
    if (!impl_->pkey) {
        throw SecurityException("No private key loaded", SecurityError::INVALID_PARAMETER);
    }

    BIO* bio = BIO_new(BIO_s_mem());
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    if (i2d_PrivateKey_bio(bio, impl_->pkey) != 1) {
        BIO_free(bio);
        throw SecurityException("Failed to export private key to DER", SecurityError::CRYPTO_ERROR);
    }

    BUF_MEM* mem;
    BIO_get_mem_ptr(bio, &mem);
    std::vector<uint8_t> result(mem->data, mem->data + mem->length);
    BIO_free(bio);

    return result;
}

PublicKey PrivateKey::get_public_key() const {
    if (!impl_->pkey) {
        throw SecurityException("No private key loaded", SecurityError::INVALID_PARAMETER);
    }

    PublicKey pubkey;
    auto der = export_der();

    // Extract public key from private key
    BIO* bio = BIO_new(BIO_s_mem());
    if (!bio) {
        throw SecurityException("Failed to create BIO", SecurityError::CRYPTO_ERROR);
    }

    if (PEM_write_bio_PUBKEY(bio, impl_->pkey) != 1) {
        BIO_free(bio);
        throw SecurityException("Failed to extract public key", SecurityError::CRYPTO_ERROR);
    }

    BUF_MEM* mem;
    BIO_get_mem_ptr(bio, &mem);
    pubkey.load_pem(reinterpret_cast<const uint8_t*>(mem->data), mem->length);
    BIO_free(bio);

    return pubkey;
}

std::vector<uint8_t> PrivateKey::sign(const uint8_t* data, size_t len,
                                      RSAPadding padding) const {
    if (!impl_->pkey) {
        throw SecurityException("No private key loaded", SecurityError::INVALID_PARAMETER);
    }

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) {
        throw SecurityException("Failed to create context", SecurityError::CRYPTO_ERROR);
    }

    std::vector<uint8_t> result;
    do {
        const EVP_MD* md = EVP_sha256();
        if (EVP_DigestSignInit(ctx, nullptr, md, nullptr, impl_->pkey) != 1) {
            break;
        }

        size_t sig_len;
        if (EVP_DigestSign(ctx, nullptr, &sig_len, data, len) != 1) {
            break;
        }

        result.resize(sig_len);
        if (EVP_DigestSign(ctx, result.data(), &sig_len, data, len) != 1) {
            result.clear();
            break;
        }

        result.resize(sig_len);
    } while (false);

    EVP_MD_CTX_free(ctx);

    if (result.empty()) {
        throw SecurityException("Signing failed", SecurityError::CRYPTO_ERROR);
    }

    return result;
}

std::vector<uint8_t> PrivateKey::decrypt(const uint8_t* ciphertext, size_t len,
                                         RSAPadding padding) const {
    if (!impl_->pkey) {
        throw SecurityException("No private key loaded", SecurityError::INVALID_PARAMETER);
    }

    EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new(impl_->pkey, nullptr);
    if (!ctx) {
        throw SecurityException("Failed to create context", SecurityError::CRYPTO_ERROR);
    }

    std::vector<uint8_t> result;
    do {
        if (EVP_PKEY_decrypt_init(ctx) != 1) {
            break;
        }

        int pad = RSA_PKCS1_OAEP_PADDING;
        if (EVP_PKEY_CTX_set_rsa_padding(ctx, pad) != 1) {
            break;
        }

        size_t outlen;
        if (EVP_PKEY_decrypt(ctx, nullptr, &outlen, ciphertext, len) != 1) {
            break;
        }

        result.resize(outlen);
        if (EVP_PKEY_decrypt(ctx, result.data(), &outlen, ciphertext, len) != 1) {
            result.clear();
            break;
        }

        result.resize(outlen);
    } while (false);

    EVP_PKEY_CTX_free(ctx);

    if (result.empty()) {
        throw SecurityException("Decryption failed", SecurityError::CRYPTO_ERROR);
    }

    return result;
}

KeyType PrivateKey::get_type() const {
    return impl_->type;
}

} // namespace crypto
} // namespace security
} // namespace hala
