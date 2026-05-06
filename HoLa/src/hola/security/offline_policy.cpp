// hola/security/offline_policy.cpp - Offline access policy management
#include "hola/security/offline_policy.h"

namespace hola::security {

const char* offline_capability_name(OfflineCapability cap) {
    switch (cap) {
        case OfflineCapability::Full:     return "Full";
        case OfflineCapability::ReadOnly: return "ReadOnly";
        case OfflineCapability::Disabled: return "Disabled";
    }
    return "Unknown";
}

Status OfflinePolicyManager::set_policy(OfflinePolicy policy) {
    if (policy.feature_name.empty())
        return Status::invalid_argument("feature_name cannot be empty", "offline_policy");
    if (policy.max_offline_days < 0)
        return Status::invalid_argument("max_offline_days cannot be negative", "offline_policy");

    std::lock_guard lock(mutex_);
    std::string key = policy.feature_name;
    policies_.insert_or_assign(std::move(key), std::move(policy));
    return {};
}

const OfflinePolicy* OfflinePolicyManager::get_policy(std::string_view feature) const {
    std::lock_guard lock(mutex_);
    auto it = policies_.find(std::string(feature));
    if (it == policies_.end()) return nullptr;
    return &it->second;
}

OfflineCapability OfflinePolicyManager::check_access(std::string_view feature, i32 days_offline) const {
    std::lock_guard lock(mutex_);

    // If online, everything is Full access
    if (online_) return OfflineCapability::Full;

    auto it = policies_.find(std::string(feature));
    if (it == policies_.end()) return OfflineCapability::Disabled;

    const auto& p = it->second;

    // If capability is already Disabled, no access
    if (p.capability == OfflineCapability::Disabled)
        return OfflineCapability::Disabled;

    // Check expiration: max_offline_days == 0 means unlimited
    if (p.max_offline_days > 0 && days_offline > p.max_offline_days)
        return OfflineCapability::Disabled;

    return p.capability;
}

bool OfflinePolicyManager::is_online() const {
    std::lock_guard lock(mutex_);
    return online_;
}

void OfflinePolicyManager::set_online(bool online) {
    std::lock_guard lock(mutex_);
    online_ = online;
}

std::vector<const OfflinePolicy*> OfflinePolicyManager::enumerate() const {
    std::lock_guard lock(mutex_);
    std::vector<const OfflinePolicy*> result;
    result.reserve(policies_.size());
    for (auto& [k, v] : policies_)
        result.push_back(&v);
    return result;
}

i32 OfflinePolicyManager::count() const {
    std::lock_guard lock(mutex_);
    return static_cast<i32>(policies_.size());
}

void OfflinePolicyManager::clear() {
    std::lock_guard lock(mutex_);
    policies_.clear();
}

} // namespace hola::security
