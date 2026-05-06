// hola/security/secure_storage.cpp - Secure credential storage
#include "hola/security/secure_storage.h"
#include <fstream>
#include <cstring>
#include <algorithm>

namespace hola::security {

// ============================================================================
// SecureString
// ============================================================================

SecureString::SecureString(std::string_view sv)
    : data_(sv.begin(), sv.end()), size_(sv.size()) {}

SecureString::SecureString(const char* s)
    : SecureString(std::string_view(s)) {}

SecureString::SecureString(const char* s, size_t len)
    : data_(s, s + len), size_(len) {}

SecureString::SecureString(const SecureString& o)
    : data_(o.data_), size_(o.size_) {}

SecureString& SecureString::operator=(const SecureString& o) {
    if (this != &o) {
        zeroize();
        data_ = o.data_;
        size_ = o.size_;
    }
    return *this;
}

SecureString::SecureString(SecureString&& o) noexcept
    : data_(std::move(o.data_)), size_(o.size_) {
    o.size_ = 0;
}

SecureString& SecureString::operator=(SecureString&& o) noexcept {
    if (this != &o) {
        zeroize();
        data_ = std::move(o.data_);
        size_ = o.size_;
        o.size_ = 0;
    }
    return *this;
}

bool SecureString::operator==(const SecureString& o) const {
    if (size_ != o.size_) return false;
    if (size_ == 0) return true;
    return constant_time_equal(
        reinterpret_cast<const u8*>(data_.data()),
        reinterpret_cast<const u8*>(o.data_.data()),
        size_);
}

void SecureString::zeroize() {
    if (!data_.empty()) {
        volatile char* p = data_.data();
        for (size_t i = 0; i < data_.size(); ++i) {
            p[i] = 0;
        }
    }
    data_.clear();
    size_ = 0;
}

// ============================================================================
// KeyStore
// ============================================================================

KeyStore::KeyStore(std::string_view master_password) {
    // Generate random salt
    random_bytes(salt_.data(), salt_.size());
    derive_master_key(master_password);
}

void KeyStore::derive_master_key(std::string_view password) {
    master_key_ = derive_key(password, salt_.data(), salt_.size(), 10000);
}

std::vector<u8> KeyStore::encrypt_value(std::string_view value) const {
    AES aes(master_key_);
    return aes.encrypt_string(value);
}

Result<std::string> KeyStore::decrypt_value(const std::vector<u8>& encrypted) const {
    AES aes(master_key_);
    return aes.decrypt_string(encrypted.data(), encrypted.size());
}

void KeyStore::set(std::string_view key, std::string_view value) {
    auto encrypted = encrypt_value(value);

    // Update existing or add new
    for (auto& entry : entries_) {
        if (entry.key == key) {
            entry.encrypted_value = std::move(encrypted);
            return;
        }
    }
    entries_.push_back({std::string(key), std::move(encrypted)});
}

Result<std::string> KeyStore::get(std::string_view key) const {
    for (const auto& entry : entries_) {
        if (entry.key == key) {
            return decrypt_value(entry.encrypted_value);
        }
    }
    return Status::not_found("Key not found: " + std::string(key), "security");
}

bool KeyStore::contains(std::string_view key) const {
    for (const auto& entry : entries_) {
        if (entry.key == key) return true;
    }
    return false;
}

bool KeyStore::remove(std::string_view key) {
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->key == key) {
            // Zeroize encrypted data before erasing
            volatile u8* p = it->encrypted_value.data();
            for (size_t i = 0; i < it->encrypted_value.size(); ++i) {
                p[i] = 0;
            }
            entries_.erase(it);
            return true;
        }
    }
    return false;
}

std::vector<std::string> KeyStore::keys() const {
    std::vector<std::string> result;
    result.reserve(entries_.size());
    for (const auto& entry : entries_) {
        result.push_back(entry.key);
    }
    return result;
}

void KeyStore::clear() {
    for (auto& entry : entries_) {
        volatile u8* p = entry.encrypted_value.data();
        for (size_t i = 0; i < entry.encrypted_value.size(); ++i) {
            p[i] = 0;
        }
    }
    entries_.clear();
}

void KeyStore::change_password(std::string_view new_password) {
    // Decrypt all values with old key
    std::vector<std::pair<std::string, std::string>> plaintext;
    plaintext.reserve(entries_.size());
    for (const auto& entry : entries_) {
        auto val = decrypt_value(entry.encrypted_value);
        if (val.ok()) {
            plaintext.emplace_back(entry.key, val.value());
        }
    }

    // Re-derive key with new password (keep same salt)
    derive_master_key(new_password);

    // Re-encrypt all values
    clear();
    for (const auto& [k, v] : plaintext) {
        set(k, v);
    }
}

Result<void> KeyStore::save(std::string_view path) const {
    std::ofstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to create keystore: " + std::string(path), "security");
    }

    // Magic + salt + entry count
    file.write("HKST", 4);
    file.write(reinterpret_cast<const char*>(salt_.data()), 16);
    u32 count = static_cast<u32>(entries_.size());
    file.write(reinterpret_cast<const char*>(&count), 4);

    // Compute verification hash: HMAC of salt with master key
    auto verify_tag = hmac_sha256(master_key_.data(), 32, salt_.data(), 16);
    file.write(reinterpret_cast<const char*>(verify_tag.data()), 32);

    for (const auto& entry : entries_) {
        u32 key_len = static_cast<u32>(entry.key.size());
        u32 val_len = static_cast<u32>(entry.encrypted_value.size());
        file.write(reinterpret_cast<const char*>(&key_len), 4);
        file.write(entry.key.data(), key_len);
        file.write(reinterpret_cast<const char*>(&val_len), 4);
        file.write(reinterpret_cast<const char*>(entry.encrypted_value.data()), val_len);
    }
    return {};
}

Result<KeyStore> KeyStore::load(std::string_view path, std::string_view master_password) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return Status::io_error("Failed to open keystore: " + std::string(path), "security");
    }

    char magic[4];
    file.read(magic, 4);
    if (std::memcmp(magic, "HKST", 4) != 0) {
        return Status::parse_error("Invalid keystore magic", "security");
    }

    // Read salt and derive key
    KeyStore store(master_password); // this generates a random salt, we'll overwrite
    file.read(reinterpret_cast<char*>(store.salt_.data()), 16);
    store.derive_master_key(master_password); // re-derive with loaded salt

    u32 count = 0;
    file.read(reinterpret_cast<char*>(&count), 4);

    // Verify master password
    std::array<u8, 32> stored_tag{};
    file.read(reinterpret_cast<char*>(stored_tag.data()), 32);
    auto computed_tag = hmac_sha256(store.master_key_.data(), 32, store.salt_.data(), 16);
    if (!constant_time_equal(computed_tag.data(), stored_tag.data(), 32)) {
        return Status::permission_denied("Invalid master password", "security");
    }

    for (u32 i = 0; i < count; ++i) {
        u32 key_len = 0, val_len = 0;
        file.read(reinterpret_cast<char*>(&key_len), 4);
        if (key_len > 4096) {
            return Status::parse_error("Keystore key too long", "security");
        }
        std::string key(key_len, '\0');
        file.read(key.data(), key_len);

        file.read(reinterpret_cast<char*>(&val_len), 4);
        if (val_len > 1024 * 1024) {
            return Status::parse_error("Keystore value too large", "security");
        }
        std::vector<u8> encrypted(val_len);
        file.read(reinterpret_cast<char*>(encrypted.data()), val_len);

        if (!file.good()) {
            return Status::parse_error("Truncated keystore", "security");
        }
        store.entries_.push_back({std::move(key), std::move(encrypted)});
    }
    return store;
}

// ============================================================================
// CredentialManager
// ============================================================================

CredentialManager& CredentialManager::instance() {
    static CredentialManager mgr;
    return mgr;
}

std::string CredentialManager::make_compound_key(std::string_view service, std::string_view key) {
    std::string result;
    result.reserve(service.size() + 2 + key.size());
    result.append(service);
    result.append("::");
    result.append(key);
    return result;
}

std::pair<std::string, std::string> CredentialManager::split_compound_key(std::string_view compound) {
    auto pos = compound.find("::");
    if (pos == std::string_view::npos) {
        return {std::string(compound), ""};
    }
    return {std::string(compound.substr(0, pos)), std::string(compound.substr(pos + 2))};
}

Result<void> CredentialManager::initialize(std::string_view master_password) {
    std::lock_guard lock(mutex_);
    store_ = std::make_unique<KeyStore>(master_password);
    initialized_ = true;
    return {};
}

Result<void> CredentialManager::store(std::string_view service, std::string_view key,
                                       std::string_view value) {
    std::lock_guard lock(mutex_);
    if (!initialized_) {
        return Status::failed_precondition("CredentialManager not initialized", "security");
    }
    store_->set(make_compound_key(service, key), value);
    return {};
}

Result<std::string> CredentialManager::retrieve(std::string_view service,
                                                 std::string_view key) const {
    std::lock_guard lock(mutex_);
    if (!initialized_) {
        return Status::failed_precondition("CredentialManager not initialized", "security");
    }
    return store_->get(make_compound_key(service, key));
}

bool CredentialManager::remove(std::string_view service, std::string_view key) {
    std::lock_guard lock(mutex_);
    if (!initialized_) return false;
    return store_->remove(make_compound_key(service, key));
}

std::vector<std::string> CredentialManager::services() const {
    std::lock_guard lock(mutex_);
    if (!initialized_) return {};

    std::vector<std::string> result;
    auto all_keys = store_->keys();
    for (const auto& k : all_keys) {
        auto [svc, _] = split_compound_key(k);
        if (std::find(result.begin(), result.end(), svc) == result.end()) {
            result.push_back(svc);
        }
    }
    return result;
}

std::vector<std::string> CredentialManager::keys_for_service(std::string_view service) const {
    std::lock_guard lock(mutex_);
    if (!initialized_) return {};

    std::vector<std::string> result;
    std::string prefix = std::string(service) + "::";
    auto all_keys = store_->keys();
    for (const auto& k : all_keys) {
        if (k.size() > prefix.size() && k.substr(0, prefix.size()) == prefix) {
            result.push_back(k.substr(prefix.size()));
        }
    }
    return result;
}

Result<void> CredentialManager::save(std::string_view path) const {
    std::lock_guard lock(mutex_);
    if (!initialized_) {
        return Status::failed_precondition("CredentialManager not initialized", "security");
    }
    return store_->save(path);
}

Result<void> CredentialManager::load(std::string_view path, std::string_view master_password) {
    std::lock_guard lock(mutex_);
    auto result = KeyStore::load(path, master_password);
    if (!result.ok()) return result.error();
    store_ = std::make_unique<KeyStore>(std::move(result.value()));
    initialized_ = true;
    return {};
}

void CredentialManager::clear() {
    std::lock_guard lock(mutex_);
    if (store_) store_->clear();
    initialized_ = false;
    store_.reset();
}

} // namespace hola::security
