// hola/core/feature_flags.h - feature registration and runtime overrides
#pragma once

#include "hola/core/semantic_version.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hola {

class Config;

enum class FeatureState : i32 {
    Disabled = 0,
    Enabled = 1,
    Experimental = 2,
};

struct FeatureInfo {
    std::string name;
    std::string description;
    FeatureState state = FeatureState::Disabled;
    FeatureState default_state = FeatureState::Disabled;
    SemanticVersion since_version;
    std::string owner;
    bool is_overridden = false;
};

class FeatureFlags {
public:
    static FeatureFlags& instance();

    FeatureFlags(const FeatureFlags&) = delete;
    FeatureFlags& operator=(const FeatureFlags&) = delete;

    Status register_feature(FeatureInfo info);
    bool is_enabled(std::string_view name) const;
    bool is_experimental(std::string_view name) const;
    FeatureState get_state(std::string_view name) const;
    Status set_override(std::string_view name, FeatureState state);
    Status clear_override(std::string_view name);
    const FeatureInfo* get_info(std::string_view name) const;
    std::vector<const FeatureInfo*> enumerate() const;
    Status load_overrides(const Config& cfg);
    Status save_overrides(Config& cfg) const;
    u32 size() const;
    void clear();

private:
    FeatureFlags() = default;

    struct StringHash {
        using is_transparent = void;

        size_t operator()(std::string_view value) const noexcept {
            return std::hash<std::string_view>{}(value);
        }

        size_t operator()(const std::string& value) const noexcept {
            return std::hash<std::string>{}(value);
        }
    };

    using FeatureMap =
        std::unordered_map<std::string, FeatureInfo, StringHash, std::equal_to<>>;

    FeatureMap features_;
    mutable std::shared_mutex mutex_;
};

} // namespace hola

#define HOLA_FEATURE_ENABLED(name) \
    ::hola::FeatureFlags::instance().is_enabled(name)
