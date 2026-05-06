// hola/security/secure_storage.h - Secure credential storage
#pragma once

#include "hola/security/crypto.h"
#include "hola/security/hash.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <memory>
#include <mutex>

namespace hola::security {

// String that zeroizes memory on destruction
class SecureString {
public:
    SecureString() = default;
    explicit SecureString(std::string_view sv);
    explicit SecureString(const char* s);
    SecureString(const char* s, size_t len);

    ~SecureString() { zeroize(); }

    SecureString(const SecureString& o);
    SecureString& operator=(const SecureString& o);
    SecureString(SecureString&& o) noexcept;
    SecureString& operator=(SecureString&& o) noexcept;

    const char* data() const { return data_.data(); }
    size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    std::string_view view() const { return {data_.data(), size_}; }
    std::string to_string() const { return std::string(data_.data(), size_); }

    bool operator==(const SecureString& o) const;
    bool operator!=(const SecureString& o) const { return !(*this == o); }

    void zeroize();
    void clear() { zeroize(); }

private:
    std::vector<char> data_;
    size_t size_ = 0;
};

// Allocator that zeroizes memory on deallocation
template <typename T>
class SecureAllocator {
public:
    using value_type = T;

    SecureAllocator() noexcept = default;

    template <typename U>
    SecureAllocator(const SecureAllocator<U>&) noexcept {}

    T* allocate(size_t n) {
        return static_cast<T*>(::operator new(n * sizeof(T)));
    }

    void deallocate(T* p, size_t n) noexcept {
        if (p) {
            volatile u8* vp = reinterpret_cast<volatile u8*>(p);
            size_t bytes = n * sizeof(T);
            for (size_t i = 0; i < bytes; ++i) {
                vp[i] = 0;
            }
            ::operator delete(p);
        }
    }

    template <typename U>
    bool operator==(const SecureAllocator<U>&) const noexcept { return true; }

    template <typename U>
    bool operator!=(const SecureAllocator<U>&) const noexcept { return false; }
};

// Secure vector using SecureAllocator
using SecureBytes = std::vector<u8, SecureAllocator<u8>>;

// Encrypted key-value store backed by file
// Master key derived from password via PBKDF2
class KeyStore {
public:
    // Create a new keystore with a master password
    explicit KeyStore(std::string_view master_password);

    // Set a key-value pair (encrypted in memory)
    void set(std::string_view key, std::string_view value);

    // Get a value by key
    Result<std::string> get(std::string_view key) const;

    // Check if key exists
    bool contains(std::string_view key) const;

    // Remove a key
    bool remove(std::string_view key);

    // List all keys (keys are not encrypted, only values)
    std::vector<std::string> keys() const;

    // Number of entries
    i32 size() const { return static_cast<i32>(entries_.size()); }

    // Clear all entries
    void clear();

    // Save/load to encrypted file
    Result<void> save(std::string_view path) const;
    static Result<KeyStore> load(std::string_view path, std::string_view master_password);

    // Change master password (re-encrypts all values)
    void change_password(std::string_view new_password);

private:
    AES::Key master_key_{};
    std::array<u8, 16> salt_{};

    struct Entry {
        std::string key;
        std::vector<u8> encrypted_value; // AES-256 encrypted
    };
    std::vector<Entry> entries_;

    std::vector<u8> encrypt_value(std::string_view value) const;
    Result<std::string> decrypt_value(const std::vector<u8>& encrypted) const;
    void derive_master_key(std::string_view password);
};

// High-level credential manager for API keys, tokens, etc.
class CredentialManager {
public:
    static CredentialManager& instance();

    // Initialize with a master password (must be called before use)
    Result<void> initialize(std::string_view master_password);

    // Check if initialized
    bool is_initialized() const { return initialized_; }

    // Store a credential
    Result<void> store(std::string_view service, std::string_view key, std::string_view value);

    // Retrieve a credential
    Result<std::string> retrieve(std::string_view service, std::string_view key) const;

    // Remove a credential
    bool remove(std::string_view service, std::string_view key);

    // List services
    std::vector<std::string> services() const;

    // List keys for a service
    std::vector<std::string> keys_for_service(std::string_view service) const;

    // Save/load the credential store
    Result<void> save(std::string_view path) const;
    Result<void> load(std::string_view path, std::string_view master_password);

    // Clear all credentials
    void clear();

private:
    CredentialManager() = default;
    mutable std::mutex mutex_;
    std::unique_ptr<KeyStore> store_;
    bool initialized_ = false;

    // Compound key: "service::key"
    static std::string make_compound_key(std::string_view service, std::string_view key);
    static std::pair<std::string, std::string> split_compound_key(std::string_view compound);
};

} // namespace hola::security
