// hola/security/permissions.h - Permission and sandbox system
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <mutex>

namespace hola::security {

// Permission categories
enum class Permission : u32 {
    FileRead        = 0x0001,
    FileWrite       = 0x0002,
    NetworkAccess   = 0x0004,
    ProcessSpawn    = 0x0008,
    PluginLoad      = 0x0010,
    ScriptExecute   = 0x0020,
    SystemInfo      = 0x0040,
    ClipboardAccess = 0x0080,
    CameraAccess    = 0x0100,
    MicrophoneAccess= 0x0200,
    GPUAccess       = 0x0400,
    PrintAccess     = 0x0800,

    All             = 0xFFFF,
    None            = 0x0000,
};

// Bitwise operators for Permission
inline Permission operator|(Permission a, Permission b) {
    return static_cast<Permission>(static_cast<u32>(a) | static_cast<u32>(b));
}
inline Permission operator&(Permission a, Permission b) {
    return static_cast<Permission>(static_cast<u32>(a) & static_cast<u32>(b));
}
inline Permission& operator|=(Permission& a, Permission b) {
    a = a | b;
    return a;
}
inline Permission& operator&=(Permission& a, Permission b) {
    a = a & b;
    return a;
}
inline Permission operator~(Permission a) {
    return static_cast<Permission>(~static_cast<u32>(a));
}
inline bool has_permission(Permission set, Permission check) {
    return (static_cast<u32>(set) & static_cast<u32>(check)) != 0;
}

const char* permission_name(Permission p);

// A security context for a plugin, script, or module
class SecurityContext {
public:
    explicit SecurityContext(std::string name, Permission granted = Permission::None);

    const std::string& name() const { return name_; }

    // Check if a permission is granted
    bool check(Permission p) const;

    // Request a permission (returns error if denied)
    Result<void> require(Permission p) const;

    // Grant/revoke permissions
    void grant(Permission p);
    void revoke(Permission p);

    Permission granted() const { return granted_; }

    // Path restrictions
    void add_allowed_path(std::string path);
    bool is_path_allowed(std::string_view path) const;
    const std::vector<std::string>& allowed_paths() const { return allowed_paths_; }

private:
    std::string name_;
    Permission granted_ = Permission::None;
    std::vector<std::string> allowed_paths_;
};

// Global security manager
class SecurityManager {
public:
    static SecurityManager& instance();

    // Create a security context for a plugin/script
    SecurityContext& create_context(std::string name, Permission initial = Permission::None);

    // Get existing context
    SecurityContext* find_context(std::string_view name);

    // Remove context
    void remove_context(std::string_view name);

    // Default permissions for new plugins
    void set_default_permissions(Permission p) { default_perms_ = p; }
    Permission default_permissions() const { return default_perms_; }

    void clear();

private:
    SecurityManager() = default;
    std::unordered_map<std::string, SecurityContext> contexts_;
    Permission default_perms_ = Permission::None;
    mutable std::mutex mutex_;
};

} // namespace hola::security
