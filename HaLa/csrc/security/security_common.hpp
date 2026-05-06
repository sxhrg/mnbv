#pragma once

#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>

namespace hala {
namespace security {

// Security error codes
enum class SecurityError {
    SUCCESS = 0,
    INVALID_PARAMETER,
    INSUFFICIENT_BUFFER,
    CRYPTO_ERROR,
    AUTH_FAILED,
    PERMISSION_DENIED,
    RESOURCE_EXHAUSTED,
    INTERNAL_ERROR
};

// Security exception
class SecurityException : public std::runtime_error {
public:
    explicit SecurityException(const std::string& msg, SecurityError code = SecurityError::INTERNAL_ERROR)
        : std::runtime_error(msg), error_code_(code) {}

    SecurityError code() const noexcept { return error_code_; }

private:
    SecurityError error_code_;
};

// Secure memory buffer with automatic zeroing
class SecureBuffer {
public:
    explicit SecureBuffer(size_t size);
    ~SecureBuffer();

    // Non-copyable
    SecureBuffer(const SecureBuffer&) = delete;
    SecureBuffer& operator=(const SecureBuffer&) = delete;

    // Movable
    SecureBuffer(SecureBuffer&& other) noexcept;
    SecureBuffer& operator=(SecureBuffer&& other) noexcept;

    uint8_t* data() noexcept { return data_; }
    const uint8_t* data() const noexcept { return data_; }
    size_t size() const noexcept { return size_; }

    void zero();

private:
    uint8_t* data_;
    size_t size_;
};

// Secure random number generation
class SecureRandom {
public:
    static void generate(uint8_t* buffer, size_t size);
    static uint32_t generate_uint32();
    static uint64_t generate_uint64();
    static std::vector<uint8_t> generate_bytes(size_t count);
};

// Constant-time comparison
bool constant_time_compare(const uint8_t* a, const uint8_t* b, size_t len);

// Secure memory operations
void secure_zero(void* ptr, size_t len);
void* secure_alloc(size_t size);
void secure_free(void* ptr, size_t size);

} // namespace security
} // namespace hala
