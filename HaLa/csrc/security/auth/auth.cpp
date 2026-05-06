#include "auth.hpp"
#include "../crypto/hash.hpp"
#include "../crypto/kdf.hpp"
#include <map>
#include <mutex>
#include <random>
#include <sstream>
#include <iomanip>

namespace hala {
namespace security {
namespace auth {

// Authenticator implementation
class Authenticator::Impl {
public:
    std::map<std::string, UserInfo> users;
    std::map<std::string, Credentials> credentials;
    std::map<std::string, AuthToken> tokens;
    std::mutex mutex;

    std::string generate_user_id() {
        auto bytes = SecureRandom::generate_bytes(16);
        std::stringstream ss;
        for (auto b : bytes) {
            ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(b);
        }
        return ss.str();
    }

    std::string generate_token() {
        auto bytes = SecureRandom::generate_bytes(32);
        std::stringstream ss;
        for (auto b : bytes) {
            ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(b);
        }
        return ss.str();
    }
};

Authenticator::Authenticator() : impl_(std::make_unique<Impl>()) {}
Authenticator::~Authenticator() = default;

std::vector<uint8_t> Authenticator::hash_password(const std::string& password,
                                                  const uint8_t* salt, size_t salt_len) {
    return crypto::KDF::pbkdf2(
        crypto::KDFAlgorithm::PBKDF2_SHA256,
        reinterpret_cast<const uint8_t*>(password.data()), password.size(),
        salt, salt_len,
        100000,
        32
    );
}

std::vector<uint8_t> Authenticator::generate_salt(size_t len) {
    return SecureRandom::generate_bytes(len);
}

bool Authenticator::verify_password(const std::string& password,
                                    const uint8_t* hash, size_t hash_len,
                                    const uint8_t* salt, size_t salt_len) {
    auto computed = hash_password(password, salt, salt_len);
    if (computed.size() != hash_len) {
        return false;
    }
    return constant_time_compare(computed.data(), hash, hash_len);
}

void Authenticator::create_user(const std::string& username, const std::string& password,
                                Role role, Permission permissions) {
    std::lock_guard<std::mutex> lock(impl_->mutex);

    // Check if user exists
    for (const auto& [uid, cred] : impl_->credentials) {
        if (cred.username == username) {
            throw SecurityException("User already exists", SecurityError::INVALID_PARAMETER);
        }
    }

    // Generate user ID
    std::string user_id = impl_->generate_user_id();

    // Hash password
    auto salt = generate_salt();
    auto hash = hash_password(password, salt.data(), salt.size());

    // Store credentials
    Credentials cred;
    cred.username = username;
    cred.password_hash = hash;
    cred.salt = salt;
    impl_->credentials[user_id] = cred;

    // Store user info
    UserInfo info;
    info.user_id = user_id;
    info.username = username;
    info.role = role;
    info.permissions = permissions;
    info.created_at = std::chrono::system_clock::now();
    info.enabled = true;
    impl_->users[user_id] = info;
}

AuthToken Authenticator::authenticate(const std::string& username, const std::string& password) {
    std::lock_guard<std::mutex> lock(impl_->mutex);

    // Find user
    std::string user_id;
    for (const auto& [uid, cred] : impl_->credentials) {
        if (cred.username == username) {
            user_id = uid;
            break;
        }
    }

    if (user_id.empty()) {
        throw SecurityException("Invalid credentials", SecurityError::AUTH_FAILED);
    }

    // Verify password
    const auto& cred = impl_->credentials[user_id];
    if (!verify_password(password, cred.password_hash.data(), cred.password_hash.size(),
                        cred.salt.data(), cred.salt.size())) {
        throw SecurityException("Invalid credentials", SecurityError::AUTH_FAILED);
    }

    // Check if user is enabled
    auto& user = impl_->users[user_id];
    if (!user.enabled) {
        throw SecurityException("User disabled", SecurityError::AUTH_FAILED);
    }

    // Generate token
    AuthToken token;
    token.token = impl_->generate_token();
    token.user_id = user_id;
    token.issued_at = std::chrono::system_clock::now();
    token.expires_at = token.issued_at + std::chrono::hours(24);

    impl_->tokens[token.token] = token;

    // Update last login
    user.last_login = std::chrono::system_clock::now();

    return token;
}

bool Authenticator::verify_token(const std::string& token) {
    std::lock_guard<std::mutex> lock(impl_->mutex);

    auto it = impl_->tokens.find(token);
    if (it == impl_->tokens.end()) {
        return false;
    }

    return it->second.is_valid();
}

UserInfo Authenticator::get_user_info(const std::string& token) {
    std::lock_guard<std::mutex> lock(impl_->mutex);

    auto it = impl_->tokens.find(token);
    if (it == impl_->tokens.end() || !it->second.is_valid()) {
        throw SecurityException("Invalid token", SecurityError::AUTH_FAILED);
    }

    const std::string& user_id = it->second.user_id;
    auto user_it = impl_->users.find(user_id);
    if (user_it == impl_->users.end()) {
        throw SecurityException("User not found", SecurityError::AUTH_FAILED);
    }

    return user_it->second;
}

void Authenticator::revoke_token(const std::string& token) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->tokens.erase(token);
}

void Authenticator::update_permissions(const std::string& user_id, Permission permissions) {
    std::lock_guard<std::mutex> lock(impl_->mutex);

    auto it = impl_->users.find(user_id);
    if (it == impl_->users.end()) {
        throw SecurityException("User not found", SecurityError::INVALID_PARAMETER);
    }

    it->second.permissions = permissions;
}

void Authenticator::delete_user(const std::string& user_id) {
    std::lock_guard<std::mutex> lock(impl_->mutex);

    impl_->users.erase(user_id);
    impl_->credentials.erase(user_id);

    // Revoke all tokens for this user
    for (auto it = impl_->tokens.begin(); it != impl_->tokens.end();) {
        if (it->second.user_id == user_id) {
            it = impl_->tokens.erase(it);
        } else {
            ++it;
        }
    }
}

// ACL implementation
class ACL::Impl {
public:
    std::map<std::string, std::map<std::string, Permission>> acl;
    mutable std::mutex mutex;
};

ACL::ACL() : impl_(std::make_unique<Impl>()) {}
ACL::~ACL() = default;

void ACL::grant(const std::string& user_id, const std::string& resource,
               Permission permission) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto current = impl_->acl[user_id][resource];
    impl_->acl[user_id][resource] = current | permission;
}

void ACL::revoke(const std::string& user_id, const std::string& resource,
                Permission permission) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto it = impl_->acl.find(user_id);
    if (it != impl_->acl.end()) {
        auto res_it = it->second.find(resource);
        if (res_it != it->second.end()) {
            auto current = res_it->second;
            res_it->second = static_cast<Permission>(
                static_cast<uint32_t>(current) & ~static_cast<uint32_t>(permission)
            );
        }
    }
}

bool ACL::check(const std::string& user_id, const std::string& resource,
               Permission permission) const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto it = impl_->acl.find(user_id);
    if (it == impl_->acl.end()) {
        return false;
    }

    auto res_it = it->second.find(resource);
    if (res_it == it->second.end()) {
        return false;
    }

    return (res_it->second & permission) == permission;
}

Permission ACL::get_permissions(const std::string& user_id,
                               const std::string& resource) const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto it = impl_->acl.find(user_id);
    if (it == impl_->acl.end()) {
        return Permission::NONE;
    }

    auto res_it = it->second.find(resource);
    if (res_it == it->second.end()) {
        return Permission::NONE;
    }

    return res_it->second;
}

void ACL::clear_user(const std::string& user_id) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->acl.erase(user_id);
}

void ACL::clear_resource(const std::string& resource) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    for (auto& [user_id, resources] : impl_->acl) {
        resources.erase(resource);
    }
}

} // namespace auth
} // namespace security
} // namespace hala
