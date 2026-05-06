#pragma once

#include "config_types.hpp"
#include <mutex>
#include <shared_mutex>
#include <unordered_map>
#include <filesystem>
#include <chrono>

namespace hala {
namespace config {

/**
 * @brief Central configuration manager with hierarchical configuration support
 *
 * Supports multiple configuration sources with priority:
 * RUNTIME > COMMAND_LINE > ENVIRONMENT > PROJECT > USER > GLOBAL > DEFAULT
 */
class ConfigManager {
public:
    static ConfigManager& instance();

    // Parameter registration
    void register_param(const ParamMetadata& metadata);
    void unregister_param(const std::string& name);
    bool is_registered(const std::string& name) const;
    ParamMetadata get_metadata(const std::string& name) const;
    std::vector<ParamMetadata> get_all_metadata() const;
    std::vector<ParamMetadata> get_metadata_by_category(const std::string& category) const;

    // Configuration loading
    void load_json(const std::string& file_path, ConfigLevel level = ConfigLevel::PROJECT);
    void load_yaml(const std::string& file_path, ConfigLevel level = ConfigLevel::PROJECT);
    void load_ini(const std::string& file_path, ConfigLevel level = ConfigLevel::PROJECT);
    void load_from_env(const std::string& prefix = "HALA_");
    void load_from_args(int argc, char** argv);
    void load_from_args(const std::vector<std::string>& args);

    // Configuration saving
    void save_json(const std::string& file_path, ConfigLevel level = ConfigLevel::PROJECT) const;
    void save_yaml(const std::string& file_path, ConfigLevel level = ConfigLevel::PROJECT) const;
    void save_ini(const std::string& file_path, ConfigLevel level = ConfigLevel::PROJECT) const;

    // Value access (with type safety)
    template<typename T>
    T get(const std::string& name) const;

    template<typename T>
    T get(const std::string& name, const T& default_value) const;

    ConfigValue get_value(const std::string& name) const;
    std::optional<ConfigValue> try_get_value(const std::string& name) const;

    // Value modification
    void set(const std::string& name, const ConfigValue& value,
             ConfigLevel level = ConfigLevel::RUNTIME);
    void set_if_not_exists(const std::string& name, const ConfigValue& value,
                          ConfigLevel level = ConfigLevel::RUNTIME);
    void unset(const std::string& name, ConfigLevel level = ConfigLevel::RUNTIME);

    // Batch operations
    void set_multiple(const std::map<std::string, ConfigValue>& values,
                     ConfigLevel level = ConfigLevel::RUNTIME);
    std::map<std::string, ConfigValue> get_multiple(const std::vector<std::string>& names) const;
    std::map<std::string, ConfigValue> get_all(ConfigLevel level) const;
    std::map<std::string, ConfigValue> get_all() const;

    // Validation
    bool validate(const std::string& name, const ConfigValue& value) const;
    void validate_all() const;
    std::vector<std::string> get_validation_errors() const;

    // Dependencies
    void check_dependencies(const std::string& name) const;
    std::vector<std::string> get_missing_dependencies(const std::string& name) const;

    // Configuration hierarchy
    void clear_level(ConfigLevel level);
    void clear_all();
    void reset_to_defaults();
    ConfigEntry get_entry(const std::string& name) const;
    std::vector<ConfigEntry> get_all_entries(const std::string& name) const;

    // Hot reload support
    void enable_hot_reload(const std::string& file_path,
                          std::chrono::milliseconds check_interval = std::chrono::seconds(5));
    void disable_hot_reload(const std::string& file_path);
    void disable_all_hot_reload();
    void check_and_reload();

    // Change notifications
    void add_change_listener(const std::string& name, ConfigChangeCallback callback);
    void add_global_change_listener(ConfigChangeCallback callback);
    void remove_change_listener(const std::string& name);
    void remove_all_change_listeners();

    // Version management
    void set_version(const ConfigVersion& version);
    ConfigVersion get_version() const;
    void migrate_config(const ConfigVersion& from_version, const ConfigVersion& to_version);

    // Utility functions
    bool has(const std::string& name) const;
    bool has(const std::string& name, ConfigLevel level) const;
    ParamType get_type(const std::string& name) const;
    std::vector<std::string> get_all_keys() const;
    std::vector<std::string> get_keys_by_level(ConfigLevel level) const;

    // Configuration export/import
    std::string export_to_json(bool include_defaults = false) const;
    std::string export_to_yaml(bool include_defaults = false) const;
    void import_from_json(const std::string& json_str, ConfigLevel level = ConfigLevel::RUNTIME);
    void import_from_yaml(const std::string& yaml_str, ConfigLevel level = ConfigLevel::RUNTIME);

    // Documentation generation
    std::string generate_markdown_doc() const;
    std::string generate_html_doc() const;
    void save_doc(const std::string& file_path, const std::string& format = "markdown") const;

private:
    ConfigManager() = default;
    ~ConfigManager() = default;
    ConfigManager(const ConfigManager&) = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    // Internal storage
    std::unordered_map<std::string, ParamMetadata> params_;
    std::unordered_map<ConfigLevel, std::unordered_map<std::string, ConfigEntry>> configs_;

    // Change listeners
    std::unordered_map<std::string, std::vector<ConfigChangeCallback>> param_listeners_;
    std::vector<ConfigChangeCallback> global_listeners_;

    // Hot reload tracking
    struct HotReloadInfo {
        std::string file_path;
        ConfigLevel level;
        std::chrono::milliseconds check_interval;
        std::chrono::system_clock::time_point last_check;
        std::filesystem::file_time_type last_write_time;
    };
    std::unordered_map<std::string, HotReloadInfo> hot_reload_files_;

    // Version info
    ConfigVersion version_;

    // Thread safety
    mutable std::shared_mutex mutex_;

    // Helper methods
    ConfigValue resolve_value(const std::string& name) const;
    void notify_change(const std::string& name, const ConfigValue& old_value,
                      const ConfigValue& new_value);
    void validate_param_value(const std::string& name, const ConfigValue& value) const;
    bool check_constraints(const ParamConstraints& constraints, const ConfigValue& value) const;
    ParamType value_to_type(const ConfigValue& value) const;
};

// Template implementations
template<typename T>
T ConfigManager::get(const std::string& name) const {
    ConfigValue value = get_value(name);
    try {
        return std::get<T>(value);
    } catch (const std::bad_variant_access&) {
        throw ConfigException("Type mismatch for parameter: " + name);
    }
}

template<typename T>
T ConfigManager::get(const std::string& name, const T& default_value) const {
    auto value = try_get_value(name);
    if (!value) {
        return default_value;
    }
    try {
        return std::get<T>(*value);
    } catch (const std::bad_variant_access&) {
        return default_value;
    }
}

} // namespace config
} // namespace hala
