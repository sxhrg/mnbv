// hola/security/permissions.cpp - Permission and sandbox system
#include "hola/security/permissions.h"
#include <algorithm>

namespace hola::security {

// ============================================================================
// permission_name
// ============================================================================

const char* permission_name(Permission p) {
    switch (p) {
        case Permission::FileRead:        return "FileRead";
        case Permission::FileWrite:       return "FileWrite";
        case Permission::NetworkAccess:   return "NetworkAccess";
        case Permission::ProcessSpawn:    return "ProcessSpawn";
        case Permission::PluginLoad:      return "PluginLoad";
        case Permission::ScriptExecute:   return "ScriptExecute";
        case Permission::SystemInfo:      return "SystemInfo";
        case Permission::ClipboardAccess: return "ClipboardAccess";
        case Permission::CameraAccess:    return "CameraAccess";
        case Permission::MicrophoneAccess:return "MicrophoneAccess";
        case Permission::GPUAccess:       return "GPUAccess";
        case Permission::PrintAccess:     return "PrintAccess";
        case Permission::All:             return "All";
        case Permission::None:            return "None";
        default:                          return "Unknown";
    }
}

// ============================================================================
// SecurityContext
// ============================================================================

SecurityContext::SecurityContext(std::string name, Permission granted)
    : name_(std::move(name)), granted_(granted) {}

bool SecurityContext::check(Permission p) const {
    return has_permission(granted_, p);
}

Result<void> SecurityContext::require(Permission p) const {
    if (!check(p)) {
        return Status::permission_denied(
            "Context '" + name_ + "' lacks permission: " + permission_name(p),
            "security");
    }
    return {};
}

void SecurityContext::grant(Permission p) {
    granted_ = granted_ | p;
}

void SecurityContext::revoke(Permission p) {
    granted_ = granted_ & ~p;
}

void SecurityContext::add_allowed_path(std::string path) {
    allowed_paths_.push_back(std::move(path));
}

bool SecurityContext::is_path_allowed(std::string_view path) const {
    if (allowed_paths_.empty()) {
        // No restrictions set means nothing is allowed by default
        return false;
    }
    for (const auto& allowed : allowed_paths_) {
        // Check if path starts with an allowed prefix
        if (path.size() >= allowed.size() &&
            path.substr(0, allowed.size()) == allowed) {
            return true;
        }
    }
    return false;
}

// ============================================================================
// SecurityManager
// ============================================================================

SecurityManager& SecurityManager::instance() {
    static SecurityManager mgr;
    return mgr;
}

SecurityContext& SecurityManager::create_context(std::string name, Permission initial) {
    std::lock_guard lock(mutex_);
    auto [it, inserted] = contexts_.try_emplace(
        name, SecurityContext(name, initial | default_perms_));
    if (!inserted) {
        // Update existing context with new permissions
        it->second.grant(initial | default_perms_);
    }
    return it->second;
}

SecurityContext* SecurityManager::find_context(std::string_view name) {
    std::lock_guard lock(mutex_);
    auto it = contexts_.find(std::string(name));
    if (it == contexts_.end()) return nullptr;
    return &it->second;
}

void SecurityManager::remove_context(std::string_view name) {
    std::lock_guard lock(mutex_);
    contexts_.erase(std::string(name));
}

void SecurityManager::clear() {
    std::lock_guard lock(mutex_);
    contexts_.clear();
    default_perms_ = Permission::None;
}

} // namespace hola::security
