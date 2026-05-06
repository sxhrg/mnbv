// hola/security/permission_model.h - Resource-level permission model
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <shared_mutex>
#include <string>
#include <string_view>
#include <vector>

namespace hola::security {

enum class PermLevel : i32 {
    None    = 0,
    Read    = 1,
    Write   = 2,
    Execute = 3,
    Admin   = 4,
};

const char* perm_level_name(PermLevel level);

struct PermissionEntry {
    std::string subject;   // user / plugin ID
    std::string resource;  // resource path
    PermLevel   level = PermLevel::None;
};

class PermissionManager {
public:
    Status grant(std::string_view subject, std::string_view resource, PermLevel level);
    Status revoke(std::string_view subject, std::string_view resource);
    bool   check(std::string_view subject, std::string_view resource, PermLevel required) const;
    PermLevel get_level(std::string_view subject, std::string_view resource) const;

    std::vector<PermissionEntry> list_for_subject(std::string_view subject) const;
    std::vector<PermissionEntry> list_for_resource(std::string_view resource) const;

    i32  count() const;
    void clear();

private:
    struct Key {
        std::string subject;
        std::string resource;
        bool operator==(const Key& o) const { return subject == o.subject && resource == o.resource; }
    };
    struct KeyHash {
        size_t operator()(const Key& k) const {
            size_t h1 = std::hash<std::string>{}(k.subject);
            size_t h2 = std::hash<std::string>{}(k.resource);
            return h1 ^ (h2 * 2654435761u);
        }
    };

    mutable std::shared_mutex mutex_;
    std::unordered_map<Key, PermLevel, KeyHash> entries_;
};

} // namespace hola::security
