#pragma once

#include "config_manager.hpp"

namespace hala {
namespace config {

/**
 * @brief Convenience macros for parameter registration
 */

// Register a simple parameter with default value
#define HALA_CONFIG_PARAM(name, type, default_val, desc) \
    do { \
        hala::config::ParamMetadata metadata; \
        metadata.name = name; \
        metadata.type = type; \
        metadata.default_value = default_val; \
        metadata.description = desc; \
        hala::config::ConfigManager::instance().register_param(metadata); \
    } while(0)

// Register a required parameter
#define HALA_CONFIG_PARAM_REQUIRED(name, type, default_val, desc) \
    do { \
        hala::config::ParamMetadata metadata; \
        metadata.name = name; \
        metadata.type = type; \
        metadata.default_value = default_val; \
        metadata.description = desc; \
        metadata.required = true; \
        hala::config::ConfigManager::instance().register_param(metadata); \
    } while(0)

// Register a parameter with constraints
#define HALA_CONFIG_PARAM_CONSTRAINED(name, type, default_val, desc, constraints) \
    do { \
        hala::config::ParamMetadata metadata; \
        metadata.name = name; \
        metadata.type = type; \
        metadata.default_value = default_val; \
        metadata.description = desc; \
        metadata.constraints = constraints; \
        hala::config::ConfigManager::instance().register_param(metadata); \
    } while(0)

// Register a parameter with category
#define HALA_CONFIG_PARAM_CATEGORY(name, type, default_val, desc, cat) \
    do { \
        hala::config::ParamMetadata metadata; \
        metadata.name = name; \
        metadata.type = type; \
        metadata.default_value = default_val; \
        metadata.description = desc; \
        metadata.category = cat; \
        hala::config::ConfigManager::instance().register_param(metadata); \
    } while(0)

// Get configuration value
#define HALA_CONFIG_GET(name, type) \
    hala::config::ConfigManager::instance().get<type>(name)

// Set configuration value
#define HALA_CONFIG_SET(name, value) \
    hala::config::ConfigManager::instance().set(name, value)

// Check if parameter exists
#define HALA_CONFIG_HAS(name) \
    hala::config::ConfigManager::instance().has(name)

/**
 * @brief RAII helper for configuration scope
 */
class ConfigScope {
public:
    ConfigScope(const std::string& name, const ConfigValue& value,
                ConfigLevel level = ConfigLevel::RUNTIME)
        : name_(name), level_(level) {
        auto& manager = ConfigManager::instance();
        if (manager.has(name)) {
            old_value_ = manager.get_value(name);
            has_old_value_ = true;
        }
        manager.set(name, value, level);
    }

    ~ConfigScope() {
        auto& manager = ConfigManager::instance();
        if (has_old_value_) {
            manager.set(name_, old_value_, level_);
        } else {
            manager.unset(name_, level_);
        }
    }

private:
    std::string name_;
    ConfigLevel level_;
    ConfigValue old_value_;
    bool has_old_value_ = false;
};

/**
 * @brief Configuration builder for fluent API
 */
class ConfigBuilder {
public:
    ConfigBuilder& add_param(const std::string& name, ParamType type,
                            const ConfigValue& default_value,
                            const std::string& description = "") {
        ParamMetadata metadata;
        metadata.name = name;
        metadata.type = type;
        metadata.default_value = default_value;
        metadata.description = description;
        params_.push_back(metadata);
        return *this;
    }

    ConfigBuilder& set_category(const std::string& category) {
        if (!params_.empty()) {
            params_.back().category = category;
        }
        return *this;
    }

    ConfigBuilder& set_required(bool required = true) {
        if (!params_.empty()) {
            params_.back().required = required;
        }
        return *this;
    }

    ConfigBuilder& set_hidden(bool hidden = true) {
        if (!params_.empty()) {
            params_.back().hidden = hidden;
        }
        return *this;
    }

    ConfigBuilder& add_dependency(const std::string& dep) {
        if (!params_.empty()) {
            params_.back().dependencies.push_back(dep);
        }
        return *this;
    }

    ConfigBuilder& set_min_int(int64_t min) {
        if (!params_.empty()) {
            params_.back().constraints.min_int = min;
        }
        return *this;
    }

    ConfigBuilder& set_max_int(int64_t max) {
        if (!params_.empty()) {
            params_.back().constraints.max_int = max;
        }
        return *this;
    }

    ConfigBuilder& set_min_float(double min) {
        if (!params_.empty()) {
            params_.back().constraints.min_float = min;
        }
        return *this;
    }

    ConfigBuilder& set_max_float(double max) {
        if (!params_.empty()) {
            params_.back().constraints.max_float = max;
        }
        return *this;
    }

    ConfigBuilder& set_allowed_values(const std::vector<std::string>& values) {
        if (!params_.empty()) {
            params_.back().constraints.allowed_values = values;
        }
        return *this;
    }

    void build() {
        auto& manager = ConfigManager::instance();
        for (const auto& param : params_) {
            manager.register_param(param);
        }
        params_.clear();
    }

private:
    std::vector<ParamMetadata> params_;
};

} // namespace config
} // namespace hala
