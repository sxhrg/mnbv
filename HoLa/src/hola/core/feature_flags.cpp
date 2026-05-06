// hola/core/feature_flags.cpp - feature registration and runtime overrides
#include "hola/core/feature_flags.h"

#include "hola/core/config.h"

#include <algorithm>
#include <mutex>
#include <optional>
#include <utility>

namespace hola {

namespace {

constexpr std::string_view kDomain = "feature_flags";

std::string_view feature_state_name(FeatureState state) {
    switch (state) {
        case FeatureState::Disabled:
            return "disabled";
        case FeatureState::Enabled:
            return "enabled";
        case FeatureState::Experimental:
            return "experimental";
    }
    return "disabled";
}

Result<std::optional<FeatureState>> decode_override_value(const Config::Value& value,
                                                          FeatureState default_state,
                                                          std::string_view feature_name) {
    if (std::holds_alternative<std::monostate>(value)) {
        return std::optional<FeatureState>{};
    }

    if (const auto* enabled = std::get_if<bool>(&value)) {
        if (*enabled) {
            return std::optional<FeatureState>{
                default_state == FeatureState::Experimental
                    ? FeatureState::Experimental
                    : FeatureState::Enabled};
        }
        return std::optional<FeatureState>{FeatureState::Disabled};
    }

    if (const auto* text = std::get_if<std::string>(&value)) {
        if (*text == "disabled" || *text == "false") {
            return std::optional<FeatureState>{FeatureState::Disabled};
        }
        if (*text == "enabled" || *text == "true") {
            return std::optional<FeatureState>{FeatureState::Enabled};
        }
        if (*text == "experimental") {
            return std::optional<FeatureState>{FeatureState::Experimental};
        }

        return Status::parse_error(
            "invalid override state for feature '" + std::string(feature_name) +
                "': " + *text,
            std::string(kDomain));
    }

    return Status::invalid_argument(
        "override for feature '" + std::string(feature_name) +
            "' must be bool or string",
        std::string(kDomain));
}

} // namespace

FeatureFlags& FeatureFlags::instance() {
    static FeatureFlags instance;
    return instance;
}

Status FeatureFlags::register_feature(FeatureInfo info) {
    if (info.name.empty()) {
        return Status::invalid_argument("feature name must not be empty", "feature_flags");
    }

    std::unique_lock lock(mutex_);
    if (features_.find(info.name) != features_.end()) {
        return Status(
            StatusCode::AlreadyExists,
            "feature already registered: " + info.name,
            "feature_flags");
    }

    info.state = info.default_state;
    info.is_overridden = false;
    auto key = info.name;
    features_.emplace(std::move(key), std::move(info));
    return {};
}

bool FeatureFlags::is_enabled(std::string_view name) const {
    std::shared_lock lock(mutex_);
    const auto it = features_.find(name);
    if (it == features_.end()) {
        return false;
    }
    return it->second.state == FeatureState::Enabled ||
           it->second.state == FeatureState::Experimental;
}

bool FeatureFlags::is_experimental(std::string_view name) const {
    std::shared_lock lock(mutex_);
    const auto it = features_.find(name);
    if (it == features_.end()) {
        return false;
    }
    return it->second.state == FeatureState::Experimental;
}

FeatureState FeatureFlags::get_state(std::string_view name) const {
    std::shared_lock lock(mutex_);
    const auto it = features_.find(name);
    return it != features_.end() ? it->second.state : FeatureState::Disabled;
}

Status FeatureFlags::set_override(std::string_view name, FeatureState state) {
    std::unique_lock lock(mutex_);
    const auto it = features_.find(name);
    if (it == features_.end()) {
        return Status::not_found(
            "feature not registered: " + std::string(name),
            "feature_flags");
    }

    it->second.state = state;
    it->second.is_overridden = true;
    return {};
}

Status FeatureFlags::clear_override(std::string_view name) {
    std::unique_lock lock(mutex_);
    const auto it = features_.find(name);
    if (it == features_.end()) {
        return Status::not_found(
            "feature not registered: " + std::string(name),
            "feature_flags");
    }

    it->second.state = it->second.default_state;
    it->second.is_overridden = false;
    return {};
}

const FeatureInfo* FeatureFlags::get_info(std::string_view name) const {
    std::shared_lock lock(mutex_);
    const auto it = features_.find(name);
    return it != features_.end() ? &it->second : nullptr;
}

std::vector<const FeatureInfo*> FeatureFlags::enumerate() const {
    std::shared_lock lock(mutex_);
    std::vector<const FeatureInfo*> result;
    result.reserve(features_.size());
    for (const auto& [name, info] : features_) {
        (void)name;
        result.push_back(&info);
    }

    std::sort(
        result.begin(),
        result.end(),
        [](const FeatureInfo* lhs, const FeatureInfo* rhs) { return lhs->name < rhs->name; });
    return result;
}

Status FeatureFlags::load_overrides(const Config& cfg) {
    struct PendingOverride {
        std::string name;
        FeatureState default_state;
    };

    std::vector<PendingOverride> registered;
    {
        std::shared_lock lock(mutex_);
        registered.reserve(features_.size());
        for (const auto& [name, info] : features_) {
            registered.push_back({name, info.default_state});
        }
    }

    struct ResolvedOverride {
        std::string name;
        FeatureState state;
    };

    std::vector<ResolvedOverride> overrides;
    for (const auto& registered_feature : registered) {
        const std::string key = "feature." + registered_feature.name;
        auto decoded = decode_override_value(cfg.get(key),
                                             registered_feature.default_state,
                                             registered_feature.name);
        if (!decoded.ok()) {
            return decoded.error();
        }
        if (!decoded.value().has_value()) {
            continue;
        }
        overrides.push_back({registered_feature.name, decoded.value().value()});
    }

    {
        std::unique_lock lock(mutex_);
        for (const auto& registered_feature : registered) {
            const auto it = features_.find(registered_feature.name);
            if (it == features_.end()) {
                continue;
            }
            it->second.state = it->second.default_state;
            it->second.is_overridden = false;
        }

        for (const auto& override_entry : overrides) {
            const auto it = features_.find(override_entry.name);
            if (it == features_.end()) {
                continue;
            }
            it->second.state = override_entry.state;
            it->second.is_overridden = true;
        }
    }

    return {};
}

Status FeatureFlags::save_overrides(Config& cfg) const {
    std::shared_lock lock(mutex_);
    for (const auto& [name, info] : features_) {
        const std::string key = "feature." + name;
        if (!info.is_overridden) {
            cfg.remove(key);
            continue;
        }

        cfg.set(key, std::string(feature_state_name(info.state)));
    }
    return {};
}

u32 FeatureFlags::size() const {
    std::shared_lock lock(mutex_);
    return static_cast<u32>(features_.size());
}

void FeatureFlags::clear() {
    std::unique_lock lock(mutex_);
    features_.clear();
}

} // namespace hola
