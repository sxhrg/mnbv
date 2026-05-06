#pragma once

#include "../security_common.hpp"
#include <memory>

namespace hala {
namespace security {
namespace protection {

// Data protection class for encrypting sensitive data at rest
class DataProtection {
public:
    DataProtection();
    ~DataProtection();

    // Set master key
    void set_master_key(const uint8_t* key, size_t key_len);

    // Generate random master key
    void generate_master_key();

    // Encrypt data
    std::vector<uint8_t> encrypt(const uint8_t* data, size_t len);

    // Decrypt data
    std::vector<uint8_t> decrypt(const uint8_t* data, size_t len);

    // Encrypt string
    std::vector<uint8_t> encrypt_string(const std::string& str);

    // Decrypt to string
    std::string decrypt_string(const uint8_t* data, size_t len);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// Secure memory allocator with guard pages
class SecureAllocator {
public:
    // Allocate secure memory
    static void* allocate(size_t size);

    // Free secure memory
    static void deallocate(void* ptr, size_t size);

    // Lock memory (prevent swapping)
    static bool lock_memory(void* ptr, size_t size);

    // Unlock memory
    static bool unlock_memory(void* ptr, size_t size);
};

// Secure string that zeros memory on destruction
class SecureString {
public:
    SecureString();
    explicit SecureString(const std::string& str);
    explicit SecureString(const char* str);
    SecureString(const char* str, size_t len);
    ~SecureString();

    // Non-copyable
    SecureString(const SecureString&) = delete;
    SecureString& operator=(const SecureString&) = delete;

    // Movable
    SecureString(SecureString&& other) noexcept;
    SecureString& operator=(SecureString&& other) noexcept;

    // Access
    const char* c_str() const;
    size_t size() const;
    bool empty() const;

    // Clear
    void clear();

    // Append
    void append(const char* str, size_t len);
    void append(const std::string& str);

private:
    char* data_;
    size_t size_;
    size_t capacity_;

    void resize(size_t new_capacity);
};

// Memory protection utilities
class MemoryProtection {
public:
    // Make memory read-only
    static bool make_readonly(void* ptr, size_t size);

    // Make memory read-write
    static bool make_readwrite(void* ptr, size_t size);

    // Make memory no-access
    static bool make_noaccess(void* ptr, size_t size);

    // Check if address is readable
    static bool is_readable(const void* ptr, size_t size);

    // Get page size
    static size_t get_page_size();
};

// Secure file operations
class SecureFile {
public:
    // Write data securely (atomic write with fsync)
    static void write(const std::string& path, const uint8_t* data, size_t len);

    // Read data securely
    static std::vector<uint8_t> read(const std::string& path);

    // Secure delete (overwrite before deletion)
    static void secure_delete(const std::string& path);

    // Set file permissions (Unix-style)
    static void set_permissions(const std::string& path, uint32_t mode);
};

} // namespace protection
} // namespace security
} // namespace hala
