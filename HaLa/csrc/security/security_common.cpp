#include "security_common.hpp"
#include <openssl/rand.h>
#include <openssl/crypto.h>
#include <cstring>

namespace hala {
namespace security {

// SecureBuffer implementation
SecureBuffer::SecureBuffer(size_t size) : data_(nullptr), size_(size) {
    if (size > 0) {
        data_ = static_cast<uint8_t*>(secure_alloc(size));
        if (!data_) {
            throw SecurityException("Failed to allocate secure buffer", SecurityError::RESOURCE_EXHAUSTED);
        }
    }
}

SecureBuffer::~SecureBuffer() {
    if (data_) {
        secure_free(data_, size_);
        data_ = nullptr;
        size_ = 0;
    }
}

SecureBuffer::SecureBuffer(SecureBuffer&& other) noexcept
    : data_(other.data_), size_(other.size_) {
    other.data_ = nullptr;
    other.size_ = 0;
}

SecureBuffer& SecureBuffer::operator=(SecureBuffer&& other) noexcept {
    if (this != &other) {
        if (data_) {
            secure_free(data_, size_);
        }
        data_ = other.data_;
        size_ = other.size_;
        other.data_ = nullptr;
        other.size_ = 0;
    }
    return *this;
}

void SecureBuffer::zero() {
    if (data_) {
        secure_zero(data_, size_);
    }
}

// SecureRandom implementation
void SecureRandom::generate(uint8_t* buffer, size_t size) {
    if (!buffer || size == 0) {
        throw SecurityException("Invalid parameters for random generation", SecurityError::INVALID_PARAMETER);
    }

    if (RAND_bytes(buffer, static_cast<int>(size)) != 1) {
        throw SecurityException("Failed to generate random bytes", SecurityError::CRYPTO_ERROR);
    }
}

uint32_t SecureRandom::generate_uint32() {
    uint32_t value;
    generate(reinterpret_cast<uint8_t*>(&value), sizeof(value));
    return value;
}

uint64_t SecureRandom::generate_uint64() {
    uint64_t value;
    generate(reinterpret_cast<uint8_t*>(&value), sizeof(value));
    return value;
}

std::vector<uint8_t> SecureRandom::generate_bytes(size_t count) {
    std::vector<uint8_t> result(count);
    if (count > 0) {
        generate(result.data(), count);
    }
    return result;
}

// Constant-time comparison
bool constant_time_compare(const uint8_t* a, const uint8_t* b, size_t len) {
    if (!a || !b) {
        return false;
    }
    return CRYPTO_memcmp(a, b, len) == 0;
}

// Secure memory operations
void secure_zero(void* ptr, size_t len) {
    if (ptr && len > 0) {
        OPENSSL_cleanse(ptr, len);
    }
}

void* secure_alloc(size_t size) {
    if (size == 0) {
        return nullptr;
    }
    void* ptr = OPENSSL_malloc(size);
    if (ptr) {
        std::memset(ptr, 0, size);
    }
    return ptr;
}

void secure_free(void* ptr, size_t size) {
    if (ptr) {
        secure_zero(ptr, size);
        OPENSSL_free(ptr);
    }
}

} // namespace security
} // namespace hala
