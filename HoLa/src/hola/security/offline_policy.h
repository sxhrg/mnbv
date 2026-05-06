// hola/security/offline_policy.h - Offline access policy management
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <mutex>

namespace hola::security {

enum class OfflineCapability : i32 {
    Full     = 0,
    ReadOnly = 1,
    Disabled = 2,
};

const char* offline_capability_name(OfflineCapability cap);

struct OfflinePolicy {
    std::string       feature_name;
    OfflineCapability capability = OfflineCapability::Disabled;
    i32               max_offline_days = 0;   // 0 = unlimited
    bool              requires_sync_on_reconnect = false;
};

class OfflinePolicyManager {
public:
    Status set_policy(OfflinePolicy policy);
    const OfflinePolicy* get_policy(std::string_view feature) const;
    OfflineCapability check_access(std::string_view feature, i32 days_offline) const;

    bool is_online() const;
    void set_online(bool online);

    std::vector<const OfflinePolicy*> enumerate() const;
    i32  count() const;
    void clear();

private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, OfflinePolicy> policies_;
    bool online_ = true;
};

} // namespace hola::security
