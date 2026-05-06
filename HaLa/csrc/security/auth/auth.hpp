#pragma once

#include "../security_common.hpp"
#include <string>
#include <vector>
#include <memory>
#include <chrono>

namespace hala {
namespace security {
namespace auth {

// User role
enum class Role {
    ADMIN,
    USER,
    GUEST,
    CUSTOM
};

// Permission flags
enum class Permission : uint32_t {
    NONE = 0,
    READ = 1 << 0,
    WRITE = 1 << 1,
    EXECUTE = 1 << 2,
    DELETE = 1 << 3,
    ADMIN = 1 << 4,
    ALL = 0xFFFFFFFF
};

inline Permission operator|(Permission a, Permission b) {
    return static_cast<Permission>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

inline Permission operator&(Permission a, Permission b) {
    return static_cast<Permission>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}

// User credentials
struct Credentials {
    std::string username;
    std::string password;
    std::vector<uint8_t> password_hash;
    std::vector<uint8_t> salt;
};

// User information
struct UserInfo {
    std::string user_id;
    std::string username;
    Role role;
    Permission permissions;
    std::chrono::system_clock::time_point created_at;
    std::chrono::system_clock::time_point last_login;
    bool enabled;
};

// Authentication token
struct AuthToken {
    std::string token;
    std::string user_id;
    std::chrono::system_clock::time_point issued_at;
    std::chrono::system_clock::time_point expires_at;
    bool is_valid() const {
        return std::chrono::system_clock::now() < expires_at;
    }
};

// Authenticator
class Authenticator {
public:
    Authenticator();
    ~Authenticator();

    // Hash password with salt
    static std::vector<uint8_t> hash_password(const std::string& password,
                                              const uint8_t* salt, size_t salt_len);

    // Generate random salt
    static std::vector<uint8_t> generate_salt(size_t len = 32);

    // Verify password
    static bool verify_password(const std::string& password,
                               const uint8_t* hash, size_t hash_len,
                               const uint8_t* salt, size_t salt_len);

    // Create user
    void create_user(const std::string& username, const std::string& password,
                    Role role, Permission permissions);

    // Authenticate user
    AuthToken authenticate(const std::string& username, const std::string& password);

    // Verify token
    bool verify_token(const std::string& token);

    // Get user info from token
    UserInfo get_user_info(const std::string& token);

    // Revoke token
    void revoke_token(const std::string& token);

    // Update user permissions
    void update_permissions(const std::string& user_id, Permission permissions);

    // Delete user
    void delete_user(const std::string& user_id);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// Access control list
class ACL {
public:
    ACL();
    ~ACL();

    // Add permission for user
    void grant(const std::string& user_id, const std::string& resource,
              Permission permission);

    // Remove permission
    void revoke(const std::string& user_id, const std::string& resource,
               Permission permission);

    // Check permission
    bool check(const std::string& user_id, const std::string& resource,
              Permission permission) const;

    // Get all permissions for user
    Permission get_permissions(const std::string& user_id,
                              const std::string& resource) const;

    // Clear all permissions for user
    void clear_user(const std::string& user_id);

    // Clear all permissions for resource
    void clear_resource(const std::string& resource);

private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace auth
} // namespace security
} // namespace hala
