// hola/security/permission_model.cpp - Resource-level permission model
#include "hola/security/permission_model.h"
#include <unordered_map>

namespace hola::security {

const char* perm_level_name(PermLevel level) {
    switch (level) {
        case PermLevel::None:    return "None";
        case PermLevel::Read:    return "Read";
        case PermLevel::Write:   return "Write";
        case PermLevel::Execute: return "Execute";
        case PermLevel::Admin:   return "Admin";
    }
    return "Unknown";
}

Status PermissionManager::grant(std::string_view subject, std::string_view resource, PermLevel level) {
    if (subject.empty())
        return Status::invalid_argument("subject cannot be empty", "permission_model");
    if (resource.empty())
        return Status::invalid_argument("resource cannot be empty", "permission_model");
    if (level == PermLevel::None)
        return Status::invalid_argument("cannot grant None permission, use revoke", "permission_model");

    std::unique_lock lock(mutex_);
    Key key{std::string(subject), std::string(resource)};
    entries_[std::move(key)] = level;
    return {};
}

Status PermissionManager::revoke(std::string_view subject, std::string_view resource) {
    std::unique_lock lock(mutex_);
    Key key{std::string(subject), std::string(resource)};
    auto it = entries_.find(key);
    if (it == entries_.end())
        return Status::not_found("permission entry not found", "permission_model");
    entries_.erase(it);
    return {};
}

bool PermissionManager::check(std::string_view subject, std::string_view resource, PermLevel required) const {
    std::shared_lock lock(mutex_);
    Key key{std::string(subject), std::string(resource)};
    auto it = entries_.find(key);
    if (it == entries_.end()) return false;
    return static_cast<i32>(it->second) >= static_cast<i32>(required);
}

PermLevel PermissionManager::get_level(std::string_view subject, std::string_view resource) const {
    std::shared_lock lock(mutex_);
    Key key{std::string(subject), std::string(resource)};
    auto it = entries_.find(key);
    if (it == entries_.end()) return PermLevel::None;
    return it->second;
}

std::vector<PermissionEntry> PermissionManager::list_for_subject(std::string_view subject) const {
    std::shared_lock lock(mutex_);
    std::vector<PermissionEntry> result;
    for (auto& [k, v] : entries_) {
        if (k.subject == subject)
            result.push_back({k.subject, k.resource, v});
    }
    return result;
}

std::vector<PermissionEntry> PermissionManager::list_for_resource(std::string_view resource) const {
    std::shared_lock lock(mutex_);
    std::vector<PermissionEntry> result;
    for (auto& [k, v] : entries_) {
        if (k.resource == resource)
            result.push_back({k.subject, k.resource, v});
    }
    return result;
}

i32 PermissionManager::count() const {
    std::shared_lock lock(mutex_);
    return static_cast<i32>(entries_.size());
}

void PermissionManager::clear() {
    std::unique_lock lock(mutex_);
    entries_.clear();
}

} // namespace hola::security
