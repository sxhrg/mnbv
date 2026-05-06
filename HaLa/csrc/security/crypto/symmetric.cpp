#include "symmetric.hpp"
#include <openssl/evp.h>
#include <openssl/err.h>
#include <cstring>

namespace hala {
namespace security {
namespace crypto {

class SymmetricCipher::Impl {
public:
    EVP_CIPHER_CTX* ctx;
    SymmetricAlgorithm algo;
    CipherMode mode;
    bool is_aead;

    Impl() : ctx(nullptr), algo(SymmetricAlgorithm::AES_256_GCM),
             mode(CipherMode::ENCRYPT), is_aead(false) {
        ctx = EVP_CIPHER_CTX_new();
        if (!ctx) {
            throw SecurityException("Failed to create cipher context", SecurityError::CRYPTO_ERROR);
        }
    }

    ~Impl() {
        if (ctx) {
            EVP_CIPHER_CTX_free(ctx);
        }
    }

    const EVP_CIPHER* get_cipher() {
        switch (algo) {
            case SymmetricAlgorithm::AES_128_GCM:
                is_aead = true;
                return EVP_aes_128_gcm();
            case SymmetricAlgorithm::AES_192_GCM:
                is_aead = true;
                return EVP_aes_192_gcm();
            case SymmetricAlgorithm::AES_256_GCM:
                is_aead = true;
                return EVP_aes_256_gcm();
            case SymmetricAlgorithm::AES_128_CBC:
                is_aead = false;
                return EVP_aes_128_cbc();
            case SymmetricAlgorithm::AES_192_CBC:
                is_aead = false;
                return EVP_aes_192_cbc();
            case SymmetricAlgorithm::AES_256_CBC:
                is_aead = false;
                return EVP_aes_256_cbc();
            case SymmetricAlgorithm::CHACHA20_POLY1305:
                is_aead = true;
                return EVP_chacha20_poly1305();
            default:
                throw SecurityException("Unsupported cipher algorithm", SecurityError::INVALID_PARAMETER);
        }
    }
};

SymmetricCipher::SymmetricCipher(SymmetricAlgorithm algo)
    : impl_(std::make_unique<Impl>()) {
    impl_->algo = algo;
}

SymmetricCipher::~SymmetricCipher() = default;

void SymmetricCipher::init(CipherMode mode, const uint8_t* key, size_t key_len,
                           const uint8_t* iv, size_t iv_len) {
    if (!key || key_len == 0) {
        throw SecurityException("Invalid key", SecurityError::INVALID_PARAMETER);
    }

    impl_->mode = mode;
    const EVP_CIPHER* cipher = impl_->get_cipher();

    int ret;
    if (mode == CipherMode::ENCRYPT) {
        ret = EVP_EncryptInit_ex(impl_->ctx, cipher, nullptr, key, iv);
    } else {
        ret = EVP_DecryptInit_ex(impl_->ctx, cipher, nullptr, key, iv);
    }

    if (ret != 1) {
        throw SecurityException("Failed to initialize cipher", SecurityError::CRYPTO_ERROR);
    }
}

void SymmetricCipher::set_aad(const uint8_t* aad, size_t aad_len) {
    if (!impl_->is_aead) {
        throw SecurityException("AAD not supported for non-AEAD ciphers", SecurityError::INVALID_PARAMETER);
    }

    if (!aad || aad_len == 0) {
        return;
    }

    int outlen;
    int ret;
    if (impl_->mode == CipherMode::ENCRYPT) {
        ret = EVP_EncryptUpdate(impl_->ctx, nullptr, &outlen, aad, static_cast<int>(aad_len));
    } else {
        ret = EVP_DecryptUpdate(impl_->ctx, nullptr, &outlen, aad, static_cast<int>(aad_len));
    }

    if (ret != 1) {
        throw SecurityException("Failed to set AAD", SecurityError::CRYPTO_ERROR);
    }
}

size_t SymmetricCipher::update(const uint8_t* input, size_t input_len,
                               uint8_t* output, size_t output_len) {
    if (!input || input_len == 0) {
        return 0;
    }

    if (!output || output_len < input_len + EVP_CIPHER_CTX_block_size(impl_->ctx)) {
        throw SecurityException("Insufficient output buffer", SecurityError::INSUFFICIENT_BUFFER);
    }

    int outlen;
    int ret;
    if (impl_->mode == CipherMode::ENCRYPT) {
        ret = EVP_EncryptUpdate(impl_->ctx, output, &outlen, input, static_cast<int>(input_len));
    } else {
        ret = EVP_DecryptUpdate(impl_->ctx, output, &outlen, input, static_cast<int>(input_len));
    }

    if (ret != 1) {
        throw SecurityException("Cipher update failed", SecurityError::CRYPTO_ERROR);
    }

    return static_cast<size_t>(outlen);
}

size_t SymmetricCipher::finalize(uint8_t* output, size_t output_len) {
    if (!output || output_len < static_cast<size_t>(EVP_CIPHER_CTX_block_size(impl_->ctx))) {
        throw SecurityException("Insufficient output buffer", SecurityError::INSUFFICIENT_BUFFER);
    }

    int outlen;
    int ret;
    if (impl_->mode == CipherMode::ENCRYPT) {
        ret = EVP_EncryptFinal_ex(impl_->ctx, output, &outlen);
    } else {
        ret = EVP_DecryptFinal_ex(impl_->ctx, output, &outlen);
    }

    if (ret != 1) {
        throw SecurityException("Cipher finalization failed", SecurityError::CRYPTO_ERROR);
    }

    return static_cast<size_t>(outlen);
}

void SymmetricCipher::get_tag(uint8_t* tag, size_t tag_len) {
    if (!impl_->is_aead) {
        throw SecurityException("Tag not supported for non-AEAD ciphers", SecurityError::INVALID_PARAMETER);
    }

    if (impl_->mode != CipherMode::ENCRYPT) {
        throw SecurityException("Tag can only be retrieved after encryption", SecurityError::INVALID_PARAMETER);
    }

    if (!tag || tag_len == 0) {
        throw SecurityException("Invalid tag buffer", SecurityError::INVALID_PARAMETER);
    }

    if (EVP_CIPHER_CTX_ctrl(impl_->ctx, EVP_CTRL_AEAD_GET_TAG,
                            static_cast<int>(tag_len), tag) != 1) {
        throw SecurityException("Failed to get authentication tag", SecurityError::CRYPTO_ERROR);
    }
}

void SymmetricCipher::set_tag(const uint8_t* tag, size_t tag_len) {
    if (!impl_->is_aead) {
        throw SecurityException("Tag not supported for non-AEAD ciphers", SecurityError::INVALID_PARAMETER);
    }

    if (impl_->mode != CipherMode::DECRYPT) {
        throw SecurityException("Tag can only be set for decryption", SecurityError::INVALID_PARAMETER);
    }

    if (!tag || tag_len == 0) {
        throw SecurityException("Invalid tag", SecurityError::INVALID_PARAMETER);
    }

    if (EVP_CIPHER_CTX_ctrl(impl_->ctx, EVP_CTRL_AEAD_SET_TAG,
                            static_cast<int>(tag_len), const_cast<uint8_t*>(tag)) != 1) {
        throw SecurityException("Failed to set authentication tag", SecurityError::CRYPTO_ERROR);
    }
}

std::vector<uint8_t> SymmetricCipher::encrypt(
    SymmetricAlgorithm algo,
    const uint8_t* plaintext, size_t plaintext_len,
    const uint8_t* key, size_t key_len,
    const uint8_t* iv, size_t iv_len,
    const uint8_t* aad, size_t aad_len) {

    SymmetricCipher cipher(algo);
    cipher.init(CipherMode::ENCRYPT, key, key_len, iv, iv_len);

    if (aad && aad_len > 0) {
        cipher.set_aad(aad, aad_len);
    }

    std::vector<uint8_t> result(plaintext_len + 64); // Extra space for padding and tag
    size_t offset = 0;

    if (plaintext_len > 0) {
        offset += cipher.update(plaintext, plaintext_len, result.data(), result.size());
    }

    offset += cipher.finalize(result.data() + offset, result.size() - offset);

    // Append tag for AEAD modes
    size_t tag_size = get_tag_size(algo);
    if (tag_size > 0) {
        result.resize(offset + tag_size);
        cipher.get_tag(result.data() + offset, tag_size);
        offset += tag_size;
    } else {
        result.resize(offset);
    }

    return result;
}

std::vector<uint8_t> SymmetricCipher::decrypt(
    SymmetricAlgorithm algo,
    const uint8_t* ciphertext, size_t ciphertext_len,
    const uint8_t* key, size_t key_len,
    const uint8_t* iv, size_t iv_len,
    const uint8_t* tag, size_t tag_len,
    const uint8_t* aad, size_t aad_len) {

    SymmetricCipher cipher(algo);
    cipher.init(CipherMode::DECRYPT, key, key_len, iv, iv_len);

    if (tag && tag_len > 0) {
        cipher.set_tag(tag, tag_len);
    }

    if (aad && aad_len > 0) {
        cipher.set_aad(aad, aad_len);
    }

    std::vector<uint8_t> result(ciphertext_len + 64);
    size_t offset = 0;

    if (ciphertext_len > 0) {
        offset += cipher.update(ciphertext, ciphertext_len, result.data(), result.size());
    }

    offset += cipher.finalize(result.data() + offset, result.size() - offset);
    result.resize(offset);

    return result;
}

size_t SymmetricCipher::get_key_size(SymmetricAlgorithm algo) {
    switch (algo) {
        case SymmetricAlgorithm::AES_128_GCM:
        case SymmetricAlgorithm::AES_128_CBC:
            return 16;
        case SymmetricAlgorithm::AES_192_GCM:
        case SymmetricAlgorithm::AES_192_CBC:
            return 24;
        case SymmetricAlgorithm::AES_256_GCM:
        case SymmetricAlgorithm::AES_256_CBC:
        case SymmetricAlgorithm::CHACHA20_POLY1305:
            return 32;
        default:
            return 0;
    }
}

size_t SymmetricCipher::get_iv_size(SymmetricAlgorithm algo) {
    switch (algo) {
        case SymmetricAlgorithm::AES_128_GCM:
        case SymmetricAlgorithm::AES_192_GCM:
        case SymmetricAlgorithm::AES_256_GCM:
        case SymmetricAlgorithm::CHACHA20_POLY1305:
            return 12;
        case SymmetricAlgorithm::AES_128_CBC:
        case SymmetricAlgorithm::AES_192_CBC:
        case SymmetricAlgorithm::AES_256_CBC:
            return 16;
        default:
            return 0;
    }
}

size_t SymmetricCipher::get_tag_size(SymmetricAlgorithm algo) {
    switch (algo) {
        case SymmetricAlgorithm::AES_128_GCM:
        case SymmetricAlgorithm::AES_192_GCM:
        case SymmetricAlgorithm::AES_256_GCM:
        case SymmetricAlgorithm::CHACHA20_POLY1305:
            return 16;
        default:
            return 0;
    }
}

} // namespace crypto
} // namespace security
} // namespace hala
