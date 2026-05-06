#include "config_manager.hpp"
#include "json_parser.hpp"
#include "yaml_parser.hpp"
#include "ini_parser.hpp"
#include <algorithm>
#include <sstream>
#include <fstream>
#include <cstdlib>

namespace hala {
namespace config {

ConfigManager& ConfigManager::instance() {
    static ConfigManager instance;
    return instance;
}

void ConfigManager::register_param(const ParamMetadata& metadata) {
    std::unique_lock lock(mutex_);

    if (params_.find(metadata.name) != params_.end()) {
        throw ConfigException("Parameter already registered: " + metadata.name);
    }

    // Validate default value type matches declared type
    ParamType actual_type = value_to_type(metadata.default_value);
    if (actual_type != metadata.type) {
        throw ConfigException("Default value type mismatch for parameter: " + metadata.name);
    }

    params_[metadata.name] = metadata;

    // Set default value at GLOBAL level
    ConfigEntry entry;
    entry.value = metadata.default_value;
    entry.source = ConfigSource::DEFAULT;
    entry.level = ConfigLevel::GLOBAL;
    configs_[ConfigLevel::GLOBAL][metadata.name] = entry;
}

void ConfigManager::unregister_param(const std::string& name) {
    std::unique_lock lock(mutex_);
    params_.erase(name);

    // Remove from all levels
    for (auto& [level, config_map] : configs_) {
        config_map.erase(name);
    }
}

bool ConfigManager::is_registered(const std::string& name) const {
    std::shared_lock lock(mutex_);
    return params_.find(name) != params_.end();
}

ParamMetadata ConfigManager::get_metadata(const std::string& name) const {
    std::shared_lock lock(mutex_);
    auto it = params_.find(name);
    if (it == params_.end()) {
        throw ConfigException("Parameter not registered: " + name);
    }
    return it->second;
}

std::vector<ParamMetadata> ConfigManager::get_all_metadata() const {
    std::shared_lock lock(mutex_);
    std::vector<ParamMetadata> result;
    result.reserve(params_.size());
    for (const auto& [name, metadata] : params_) {
        result.push_back(metadata);
    }
    return result;
}

std::vector<ParamMetadata> ConfigManager::get_metadata_by_category(const std::string& category) const {
    std::shared_lock lock(mutex_);
    std::vector<ParamMetadata> result;
    for (const auto& [name, metadata] : params_) {
        if (metadata.category == category) {
            result.push_back(metadata);
        }
    }
    return result;
}

void ConfigManager::load_json(const std::string& file_path, ConfigLevel level) {
    JsonParser parser;
    auto values = parser.parse_file(file_path);

    std::unique_lock lock(mutex_);
    for (const auto& [key, value] : values) {
        if (params_.find(key) == params_.end()) {
            continue; // Skip unknown parameters
        }

        validate_param_value(key, value);

        ConfigEntry entry;
        entry.value = value;
        entry.source = ConfigSource::FILE_JSON;
        entry.level = level;
        entry.file_path = file_path;
        configs_[level][key] = entry;
    }
}

void ConfigManager::load_yaml(const std::string& file_path, ConfigLevel level) {
    YamlParser parser;
    auto values = parser.parse_file(file_path);

    std::unique_lock lock(mutex_);
    for (const auto& [key, value] : values) {
        if (params_.find(key) == params_.end()) {
            continue;
        }

        validate_param_value(key, value);

        ConfigEntry entry;
        entry.value = value;
        entry.source = ConfigSource::FILE_YAML;
        entry.level = level;
        entry.file_path = file_path;
        configs_[level][key] = entry;
    }
}

void ConfigManager::load_ini(const std::string& file_path, ConfigLevel level) {
    IniParser parser;
    auto values = parser.parse_file(file_path);

    std::unique_lock lock(mutex_);
    for (const auto& [key, value] : values) {
        if (params_.find(key) == params_.end()) {
            continue;
        }

        validate_param_value(key, value);

        ConfigEntry entry;
        entry.value = value;
        entry.source = ConfigSource::FILE_INI;
        entry.level = level;
        entry.file_path = file_path;
        configs_[level][key] = entry;
    }
}

void ConfigManager::load_from_env(const std::string& prefix) {
    std::unique_lock lock(mutex_);

    for (const auto& [name, metadata] : params_) {
        std::string env_name = prefix + name;
        std::transform(env_name.begin(), env_name.end(), env_name.begin(), ::toupper);

        const char* env_value = std::getenv(env_name.c_str());
        if (!env_value) {
            continue;
        }

        ConfigValue value;
        try {
            // Parse environment variable based on parameter type
            switch (metadata.type) {
                case ParamType::BOOL:
                    value = (std::string(env_value) == "true" || std::string(env_value) == "1");
                    break;
                case ParamType::INT:
                    value = static_cast<int64_t>(std::stoll(env_value));
                    break;
                case ParamType::FLOAT:
                    value = std::stod(env_value);
                    break;
                case ParamType::STRING:
                    value = std::string(env_value);
                    break;
                default:
                    continue; // Skip arrays for now
            }

            validate_param_value(name, value);

            ConfigEntry entry;
            entry.value = value;
            entry.source = ConfigSource::ENVIRONMENT;
            entry.level = ConfigLevel::USER;
            configs_[ConfigLevel::USER][name] = entry;
        } catch (...) {
            // Skip invalid environment variables
        }
    }
}

void ConfigManager::load_from_args(int argc, char** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        args.push_back(argv[i]);
    }
    load_from_args(args);
}

void ConfigManager::load_from_args(const std::vector<std::string>& args) {
    std::unique_lock lock(mutex_);

    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];

        // Parse --key=value or --key value
        if (arg.substr(0, 2) != "--") {
            continue;
        }

        std::string key, value_str;
        size_t eq_pos = arg.find('=');

        if (eq_pos != std::string::npos) {
            key = arg.substr(2, eq_pos - 2);
            value_str = arg.substr(eq_pos + 1);
        } else {
            key = arg.substr(2);
            if (i + 1 < args.size() && args[i + 1][0] != '-') {
                value_str = args[++i];
            } else {
                value_str = "true"; // Flag without value
            }
        }

        auto param_it = params_.find(key);
        if (param_it == params_.end()) {
            continue;
        }

        const auto& metadata = param_it->second;
        ConfigValue value;

        try {
            switch (metadata.type) {
                case ParamType::BOOL:
                    value = (value_str == "true" || value_str == "1");
                    break;
                case ParamType::INT:
                    value = static_cast<int64_t>(std::stoll(value_str));
                    break;
                case ParamType::FLOAT:
                    value = std::stod(value_str);
                    break;
                case ParamType::STRING:
                    value = value_str;
                    break;
                default:
                    continue;
            }

            validate_param_value(key, value);

            ConfigEntry entry;
            entry.value = value;
            entry.source = ConfigSource::COMMAND_LINE;
            entry.level = ConfigLevel::RUNTIME;
            configs_[ConfigLevel::RUNTIME][key] = entry;
        } catch (...) {
            // Skip invalid arguments
        }
    }
}

void ConfigManager::save_json(const std::string& file_path, ConfigLevel level) const {
    std::shared_lock lock(mutex_);

    auto it = configs_.find(level);
    if (it == configs_.end()) {
        return;
    }

    JsonParser parser;
    std::map<std::string, ConfigValue> values;
    for (const auto& [key, entry] : it->second) {
        values[key] = entry.value;
    }

    parser.save_file(file_path, values);
}

void ConfigManager::save_yaml(const std::string& file_path, ConfigLevel level) const {
    std::shared_lock lock(mutex_);

    auto it = configs_.find(level);
    if (it == configs_.end()) {
        return;
    }

    YamlParser parser;
    std::map<std::string, ConfigValue> values;
    for (const auto& [key, entry] : it->second) {
        values[key] = entry.value;
    }

    parser.save_file(file_path, values);
}

void ConfigManager::save_ini(const std::string& file_path, ConfigLevel level) const {
    std::shared_lock lock(mutex_);

    auto it = configs_.find(level);
    if (it == configs_.end()) {
        return;
    }

    IniParser parser;
    std::map<std::string, ConfigValue> values;
    for (const auto& [key, entry] : it->second) {
        values[key] = entry.value;
    }

    parser.save_file(file_path, values);
}

ConfigValue ConfigManager::get_value(const std::string& name) const {
    std::shared_lock lock(mutex_);

    if (params_.find(name) == params_.end()) {
        throw ConfigException("Parameter not registered: " + name);
    }

    return resolve_value(name);
}

std::optional<ConfigValue> ConfigManager::try_get_value(const std::string& name) const {
    std::shared_lock lock(mutex_);

    if (params_.find(name) == params_.end()) {
        return std::nullopt;
    }

    return resolve_value(name);
}

void ConfigManager::set(const std::string& name, const ConfigValue& value, ConfigLevel level) {
    std::unique_lock lock(mutex_);

    if (params_.find(name) == params_.end()) {
        throw ConfigException("Parameter not registered: " + name);
    }

    validate_param_value(name, value);

    ConfigValue old_value = resolve_value(name);

    ConfigEntry entry;
    entry.value = value;
    entry.source = ConfigSource::RUNTIME;
    entry.level = level;
    entry.is_modified = true;
    configs_[level][name] = entry;

    lock.unlock();
    notify_change(name, old_value, value);
}

void ConfigManager::set_if_not_exists(const std::string& name, const ConfigValue& value,
                                     ConfigLevel level) {
    std::unique_lock lock(mutex_);

    if (params_.find(name) == params_.end()) {
        throw ConfigException("Parameter not registered: " + name);
    }

    // Check if value exists at this level or higher priority
    bool exists = false;
    if (level == ConfigLevel::GLOBAL) {
        exists = configs_[ConfigLevel::GLOBAL].find(name) != configs_[ConfigLevel::GLOBAL].end();
    } else if (level == ConfigLevel::USER) {
        exists = configs_[ConfigLevel::USER].find(name) != configs_[ConfigLevel::USER].end() ||
                configs_[ConfigLevel::GLOBAL].find(name) != configs_[ConfigLevel::GLOBAL].end();
    } else if (level == ConfigLevel::PROJECT) {
        exists = configs_[ConfigLevel::PROJECT].find(name) != configs_[ConfigLevel::PROJECT].end() ||
                configs_[ConfigLevel::USER].find(name) != configs_[ConfigLevel::USER].end() ||
                configs_[ConfigLevel::GLOBAL].find(name) != configs_[ConfigLevel::GLOBAL].end();
    } else {
        exists = configs_[ConfigLevel::RUNTIME].find(name) != configs_[ConfigLevel::RUNTIME].end() ||
                configs_[ConfigLevel::PROJECT].find(name) != configs_[ConfigLevel::PROJECT].end() ||
                configs_[ConfigLevel::USER].find(name) != configs_[ConfigLevel::USER].end() ||
                configs_[ConfigLevel::GLOBAL].find(name) != configs_[ConfigLevel::GLOBAL].end();
    }

    if (!exists) {
        validate_param_value(name, value);

        ConfigEntry entry;
        entry.value = value;
        entry.source = ConfigSource::RUNTIME;
        entry.level = level;
        configs_[level][name] = entry;
    }
}

void ConfigManager::unset(const std::string& name, ConfigLevel level) {
    std::unique_lock lock(mutex_);

    auto it = configs_.find(level);
    if (it != configs_.end()) {
        it->second.erase(name);
    }
}

void ConfigManager::set_multiple(const std::map<std::string, ConfigValue>& values,
                                ConfigLevel level) {
    for (const auto& [name, value] : values) {
        set(name, value, level);
    }
}

std::map<std::string, ConfigValue> ConfigManager::get_multiple(
    const std::vector<std::string>& names) const {
    std::map<std::string, ConfigValue> result;
    for (const auto& name : names) {
        auto value = try_get_value(name);
        if (value) {
            result[name] = *value;
        }
    }
    return result;
}

std::map<std::string, ConfigValue> ConfigManager::get_all(ConfigLevel level) const {
    std::shared_lock lock(mutex_);

    std::map<std::string, ConfigValue> result;
    auto it = configs_.find(level);
    if (it != configs_.end()) {
        for (const auto& [key, entry] : it->second) {
            result[key] = entry.value;
        }
    }
    return result;
}

std::map<std::string, ConfigValue> ConfigManager::get_all() const {
    std::shared_lock lock(mutex_);

    std::map<std::string, ConfigValue> result;
    for (const auto& [name, metadata] : params_) {
        result[name] = resolve_value(name);
    }
    return result;
}

bool ConfigManager::validate(const std::string& name, const ConfigValue& value) const {
    std::shared_lock lock(mutex_);

    auto it = params_.find(name);
    if (it == params_.end()) {
        return false;
    }

    try {
        validate_param_value(name, value);
        return true;
    } catch (...) {
        return false;
    }
}

void ConfigManager::validate_all() const {
    std::shared_lock lock(mutex_);

    for (const auto& [name, metadata] : params_) {
        ConfigValue value = resolve_value(name);
        validate_param_value(name, value);

        if (metadata.required && !has(name)) {
            throw ValidationException("Required parameter missing: " + name);
        }

        check_dependencies(name);
    }
}

std::vector<std::string> ConfigManager::get_validation_errors() const {
    std::vector<std::string> errors;

    std::shared_lock lock(mutex_);

    for (const auto& [name, metadata] : params_) {
        try {
            ConfigValue value = resolve_value(name);
            validate_param_value(name, value);

            if (metadata.required && !has(name)) {
                errors.push_back("Required parameter missing: " + name);
            }

            auto missing_deps = get_missing_dependencies(name);
            for (const auto& dep : missing_deps) {
                errors.push_back("Missing dependency '" + dep + "' for parameter: " + name);
            }
        } catch (const std::exception& e) {
            errors.push_back(std::string("Validation error for ") + name + ": " + e.what());
        }
    }

    return errors;
}

void ConfigManager::check_dependencies(const std::string& name) const {
    auto it = params_.find(name);
    if (it == params_.end()) {
        return;
    }

    for (const auto& dep : it->second.dependencies) {
        if (!has(dep)) {
            throw DependencyException("Missing dependency '" + dep + "' for parameter: " + name);
        }
    }
}

std::vector<std::string> ConfigManager::get_missing_dependencies(const std::string& name) const {
    std::vector<std::string> missing;

    auto it = params_.find(name);
    if (it == params_.end()) {
        return missing;
    }

    for (const auto& dep : it->second.dependencies) {
        if (!has(dep)) {
            missing.push_back(dep);
        }
    }

    return missing;
}

void ConfigManager::clear_level(ConfigLevel level) {
    std::unique_lock lock(mutex_);
    configs_[level].clear();
}

void ConfigManager::clear_all() {
    std::unique_lock lock(mutex_);
    configs_.clear();
}

void ConfigManager::reset_to_defaults() {
    std::unique_lock lock(mutex_);

    configs_.clear();

    // Restore default values
    for (const auto& [name, metadata] : params_) {
        ConfigEntry entry;
        entry.value = metadata.default_value;
        entry.source = ConfigSource::DEFAULT;
        entry.level = ConfigLevel::GLOBAL;
        configs_[ConfigLevel::GLOBAL][name] = entry;
    }
}

ConfigEntry ConfigManager::get_entry(const std::string& name) const {
    std::shared_lock lock(mutex_);

    // Priority: RUNTIME > PROJECT > USER > GLOBAL
    const ConfigLevel levels[] = {
        ConfigLevel::RUNTIME,
        ConfigLevel::PROJECT,
        ConfigLevel::USER,
        ConfigLevel::GLOBAL
    };

    for (ConfigLevel level : levels) {
        auto level_it = configs_.find(level);
        if (level_it != configs_.end()) {
            auto entry_it = level_it->second.find(name);
            if (entry_it != level_it->second.end()) {
                return entry_it->second;
            }
        }
    }

    throw ConfigException("Parameter not found: " + name);
}

std::vector<ConfigEntry> ConfigManager::get_all_entries(const std::string& name) const {
    std::shared_lock lock(mutex_);

    std::vector<ConfigEntry> entries;

    const ConfigLevel levels[] = {
        ConfigLevel::GLOBAL,
        ConfigLevel::USER,
        ConfigLevel::PROJECT,
        ConfigLevel::RUNTIME
    };

    for (ConfigLevel level : levels) {
        auto level_it = configs_.find(level);
        if (level_it != configs_.end()) {
            auto entry_it = level_it->second.find(name);
            if (entry_it != level_it->second.end()) {
                entries.push_back(entry_it->second);
            }
        }
    }

    return entries;
}

void ConfigManager::enable_hot_reload(const std::string& file_path,
                                     std::chrono::milliseconds check_interval) {
    std::unique_lock lock(mutex_);

    if (!std::filesystem::exists(file_path)) {
        throw ConfigException("File does not exist: " + file_path);
    }

    HotReloadInfo info;
    info.file_path = file_path;
    info.check_interval = check_interval;
    info.last_check = std::chrono::system_clock::now();
    info.last_write_time = std::filesystem::last_write_time(file_path);

    // Determine level and source from file extension
    std::string ext = std::filesystem::path(file_path).extension().string();
    info.level = ConfigLevel::PROJECT; // Default

    hot_reload_files_[file_path] = info;
}

void ConfigManager::disable_hot_reload(const std::string& file_path) {
    std::unique_lock lock(mutex_);
    hot_reload_files_.erase(file_path);
}

void ConfigManager::disable_all_hot_reload() {
    std::unique_lock lock(mutex_);
    hot_reload_files_.clear();
}

void ConfigManager::check_and_reload() {
    std::unique_lock lock(mutex_);

    auto now = std::chrono::system_clock::now();

    for (auto& [path, info] : hot_reload_files_) {
        if (now - info.last_check < info.check_interval) {
            continue;
        }

        info.last_check = now;

        if (!std::filesystem::exists(path)) {
            continue;
        }

        auto current_write_time = std::filesystem::last_write_time(path);
        if (current_write_time != info.last_write_time) {
            info.last_write_time = current_write_time;

            // Reload the file
            lock.unlock();
            try {
                std::string ext = std::filesystem::path(path).extension().string();
                if (ext == ".json") {
                    load_json(path, info.level);
                } else if (ext == ".yaml" || ext == ".yml") {
                    load_yaml(path, info.level);
                } else if (ext == ".ini") {
                    load_ini(path, info.level);
                }
            } catch (...) {
                // Ignore reload errors
            }
            lock.lock();
        }
    }
}

void ConfigManager::add_change_listener(const std::string& name, ConfigChangeCallback callback) {
    std::unique_lock lock(mutex_);
    param_listeners_[name].push_back(callback);
}

void ConfigManager::add_global_change_listener(ConfigChangeCallback callback) {
    std::unique_lock lock(mutex_);
    global_listeners_.push_back(callback);
}

void ConfigManager::remove_change_listener(const std::string& name) {
    std::unique_lock lock(mutex_);
    param_listeners_.erase(name);
}

void ConfigManager::remove_all_change_listeners() {
    std::unique_lock lock(mutex_);
    param_listeners_.clear();
    global_listeners_.clear();
}

void ConfigManager::set_version(const ConfigVersion& version) {
    std::unique_lock lock(mutex_);
    version_ = version;
}

ConfigVersion ConfigManager::get_version() const {
    std::shared_lock lock(mutex_);
    return version_;
}

void ConfigManager::migrate_config(const ConfigVersion& from_version,
                                   const ConfigVersion& to_version) {
    // Placeholder for migration logic
    // In a real implementation, this would handle parameter renames,
    // type changes, and other breaking changes between versions
}

bool ConfigManager::has(const std::string& name) const {
    std::shared_lock lock(mutex_);
    return params_.find(name) != params_.end();
}

bool ConfigManager::has(const std::string& name, ConfigLevel level) const {
    std::shared_lock lock(mutex_);

    auto level_it = configs_.find(level);
    if (level_it == configs_.end()) {
        return false;
    }

    return level_it->second.find(name) != level_it->second.end();
}

ParamType ConfigManager::get_type(const std::string& name) const {
    std::shared_lock lock(mutex_);

    auto it = params_.find(name);
    if (it == params_.end()) {
        throw ConfigException("Parameter not registered: " + name);
    }

    return it->second.type;
}

std::vector<std::string> ConfigManager::get_all_keys() const {
    std::shared_lock lock(mutex_);

    std::vector<std::string> keys;
    keys.reserve(params_.size());
    for (const auto& [name, _] : params_) {
        keys.push_back(name);
    }
    return keys;
}

std::vector<std::string> ConfigManager::get_keys_by_level(ConfigLevel level) const {
    std::shared_lock lock(mutex_);

    std::vector<std::string> keys;
    auto it = configs_.find(level);
    if (it != configs_.end()) {
        for (const auto& [name, _] : it->second) {
            keys.push_back(name);
        }
    }
    return keys;
}

std::string ConfigManager::export_to_json(bool include_defaults) const {
    std::shared_lock lock(mutex_);

    std::ostringstream oss;
    oss << "{\n";

    bool first = true;
    for (const auto& [name, metadata] : params_) {
        if (metadata.hidden) continue;

        ConfigValue value = resolve_value(name);

        // Skip defaults if not requested
        if (!include_defaults && value == metadata.default_value) {
            continue;
        }

        if (!first) oss << ",\n";
        first = false;

        oss << "  \"" << name << "\": ";

        std::visit([&oss](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, bool>) {
                oss << (arg ? "true" : "false");
            } else if constexpr (std::is_same_v<T, int64_t>) {
                oss << arg;
            } else if constexpr (std::is_same_v<T, double>) {
                oss << arg;
            } else if constexpr (std::is_same_v<T, std::string>) {
                oss << "\"" << arg << "\"";
            }
        }, value);
    }

    oss << "\n}";
    return oss.str();
}

std::string ConfigManager::export_to_yaml(bool include_defaults) const {
    std::shared_lock lock(mutex_);

    std::ostringstream oss;

    for (const auto& [name, metadata] : params_) {
        if (metadata.hidden) continue;

        ConfigValue value = resolve_value(name);

        if (!include_defaults && value == metadata.default_value) {
            continue;
        }

        oss << name << ": ";

        std::visit([&oss](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, bool>) {
                oss << (arg ? "true" : "false");
            } else if constexpr (std::is_same_v<T, int64_t>) {
                oss << arg;
            } else if constexpr (std::is_same_v<T, double>) {
                oss << arg;
            } else if constexpr (std::is_same_v<T, std::string>) {
                oss << "\"" << arg << "\"";
            }
        }, value);

        oss << "\n";
    }

    return oss.str();
}

void ConfigManager::import_from_json(const std::string& json_str, ConfigLevel level) {
    JsonParser parser;
    auto values = parser.parse_string(json_str);

    std::unique_lock lock(mutex_);
    for (const auto& [key, value] : values) {
        if (params_.find(key) == params_.end()) {
            continue;
        }

        validate_param_value(key, value);

        ConfigEntry entry;
        entry.value = value;
        entry.source = ConfigSource::RUNTIME;
        entry.level = level;
        configs_[level][key] = entry;
    }
}

void ConfigManager::import_from_yaml(const std::string& yaml_str, ConfigLevel level) {
    YamlParser parser;
    auto values = parser.parse_string(yaml_str);

    std::unique_lock lock(mutex_);
    for (const auto& [key, value] : values) {
        if (params_.find(key) == params_.end()) {
            continue;
        }

        validate_param_value(key, value);

        ConfigEntry entry;
        entry.value = value;
        entry.source = ConfigSource::RUNTIME;
        entry.level = level;
        configs_[level][key] = entry;
    }
}

std::string ConfigManager::generate_markdown_doc() const {
    std::shared_lock lock(mutex_);

    std::ostringstream oss;
    oss << "# Configuration Parameters\n\n";

    // Group by category
    std::map<std::string, std::vector<ParamMetadata>> by_category;
    for (const auto& [name, metadata] : params_) {
        if (metadata.hidden) continue;
        by_category[metadata.category].push_back(metadata);
    }

    for (const auto& [category, params] : by_category) {
        oss << "## " << (category.empty() ? "General" : category) << "\n\n";

        for (const auto& param : params) {
            oss << "### `" << param.name << "`\n\n";
            oss << param.description << "\n\n";
            oss << "- **Type**: " << param_type_to_string(param.type) << "\n";
            oss << "- **Default**: " << value_to_string(param.default_value) << "\n";
            oss << "- **Required**: " << (param.required ? "Yes" : "No") << "\n";

            if (!param.dependencies.empty()) {
                oss << "- **Dependencies**: ";
                for (size_t i = 0; i < param.dependencies.size(); ++i) {
                    if (i > 0) oss << ", ";
                    oss << "`" << param.dependencies[i] << "`";
                }
                oss << "\n";
            }

            oss << "\n";
        }
    }

    return oss.str();
}

std::string ConfigManager::generate_html_doc() const {
    std::shared_lock lock(mutex_);

    std::ostringstream oss;
    oss << "<!DOCTYPE html>\n<html>\n<head>\n";
    oss << "<title>Configuration Parameters</title>\n";
    oss << "<style>\n";
    oss << "body { font-family: Arial, sans-serif; margin: 20px; }\n";
    oss << "h1 { color: #333; }\n";
    oss << "h2 { color: #666; border-bottom: 2px solid #ddd; padding-bottom: 5px; }\n";
    oss << ".param { margin: 20px 0; padding: 15px; background: #f9f9f9; border-left: 4px solid #007bff; }\n";
    oss << ".param-name { font-weight: bold; font-size: 1.2em; color: #007bff; }\n";
    oss << ".param-desc { margin: 10px 0; }\n";
    oss << ".param-meta { color: #666; font-size: 0.9em; }\n";
    oss << "</style>\n</head>\n<body>\n";
    oss << "<h1>Configuration Parameters</h1>\n";

    std::map<std::string, std::vector<ParamMetadata>> by_category;
    for (const auto& [name, metadata] : params_) {
        if (metadata.hidden) continue;
        by_category[metadata.category].push_back(metadata);
    }

    for (const auto& [category, params] : by_category) {
        oss << "<h2>" << (category.empty() ? "General" : category) << "</h2>\n";

        for (const auto& param : params) {
            oss << "<div class=\"param\">\n";
            oss << "<div class=\"param-name\">" << param.name << "</div>\n";
            oss << "<div class=\"param-desc\">" << param.description << "</div>\n";
            oss << "<div class=\"param-meta\">\n";
            oss << "Type: " << param_type_to_string(param.type) << " | ";
            oss << "Default: " << value_to_string(param.default_value) << " | ";
            oss << "Required: " << (param.required ? "Yes" : "No");
            oss << "</div>\n";
            oss << "</div>\n";
        }
    }

    oss << "</body>\n</html>";
    return oss.str();
}

void ConfigManager::save_doc(const std::string& file_path, const std::string& format) const {
    std::string content;
    if (format == "markdown" || format == "md") {
        content = generate_markdown_doc();
    } else if (format == "html") {
        content = generate_html_doc();
    } else {
        throw ConfigException("Unsupported documentation format: " + format);
    }

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

// Helper methods
ConfigValue ConfigManager::resolve_value(const std::string& name) const {
    // Priority: RUNTIME > PROJECT > USER > GLOBAL
    const ConfigLevel levels[] = {
        ConfigLevel::RUNTIME,
        ConfigLevel::PROJECT,
        ConfigLevel::USER,
        ConfigLevel::GLOBAL
    };

    for (ConfigLevel level : levels) {
        auto level_it = configs_.find(level);
        if (level_it != configs_.end()) {
            auto entry_it = level_it->second.find(name);
            if (entry_it != level_it->second.end()) {
                return entry_it->second.value;
            }
        }
    }

    throw ConfigException("Parameter not found: " + name);
}

void ConfigManager::notify_change(const std::string& name, const ConfigValue& old_value,
                                  const ConfigValue& new_value) {
    // Notify parameter-specific listeners
    auto it = param_listeners_.find(name);
    if (it != param_listeners_.end()) {
        for (const auto& callback : it->second) {
            callback(name, old_value, new_value);
        }
    }

    // Notify global listeners
    for (const auto& callback : global_listeners_) {
        callback(name, old_value, new_value);
    }
}

void ConfigManager::validate_param_value(const std::string& name, const ConfigValue& value) const {
    auto it = params_.find(name);
    if (it == params_.end()) {
        throw ValidationException("Parameter not registered: " + name);
    }

    const auto& metadata = it->second;

    // Check type match
    ParamType actual_type = value_to_type(value);
    if (actual_type != metadata.type) {
        throw ValidationException("Type mismatch for parameter " + name);
    }

    // Check constraints
    if (!check_constraints(metadata.constraints, value)) {
        throw ValidationException("Constraint violation for parameter " + name);
    }
}

bool ConfigManager::check_constraints(const ParamConstraints& constraints,
                                      const ConfigValue& value) const {
    return std::visit([&constraints](auto&& arg) -> bool {
        using T = std::decay_t<decltype(arg)>;

        if constexpr (std::is_same_v<T, int64_t>) {
            if (constraints.min_int && arg < *constraints.min_int) return false;
            if (constraints.max_int && arg > *constraints.max_int) return false;
        } else if constexpr (std::is_same_v<T, double>) {
            if (constraints.min_float && arg < *constraints.min_float) return false;
            if (constraints.max_float && arg > *constraints.max_float) return false;
        } else if constexpr (std::is_same_v<T, std::string>) {
            if (constraints.min_length && arg.length() < *constraints.min_length) return false;
            if (constraints.max_length && arg.length() > *constraints.max_length) return false;
            if (!constraints.allowed_values.empty()) {
                bool found = false;
                for (const auto& allowed : constraints.allowed_values) {
                    if (arg == allowed) {
                        found = true;
                        break;
                    }
                }
                if (!found) return false;
            }
        }

        if (constraints.custom_validator) {
            return constraints.custom_validator(value);
        }

        return true;
    }, value);
}

ParamType ConfigManager::value_to_type(const ConfigValue& value) const {
    return std::visit([](auto&& arg) -> ParamType {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, bool>) return ParamType::BOOL;
        else if constexpr (std::is_same_v<T, int64_t>) return ParamType::INT;
        else if constexpr (std::is_same_v<T, double>) return ParamType::FLOAT;
        else if constexpr (std::is_same_v<T, std::string>) return ParamType::STRING;
        else if constexpr (std::is_same_v<T, std::vector<bool>>) return ParamType::BOOL_ARRAY;
        else if constexpr (std::is_same_v<T, std::vector<int64_t>>) return ParamType::INT_ARRAY;
        else if constexpr (std::is_same_v<T, std::vector<double>>) return ParamType::FLOAT_ARRAY;
        else if constexpr (std::is_same_v<T, std::vector<std::string>>) return ParamType::STRING_ARRAY;
        else return ParamType::STRING;
    }, value);
}

// Helper functions for documentation
std::string param_type_to_string(ParamType type) {
    switch (type) {
        case ParamType::BOOL: return "bool";
        case ParamType::INT: return "int";
        case ParamType::FLOAT: return "float";
        case ParamType::STRING: return "string";
        case ParamType::BOOL_ARRAY: return "bool[]";
        case ParamType::INT_ARRAY: return "int[]";
        case ParamType::FLOAT_ARRAY: return "float[]";
        case ParamType::STRING_ARRAY: return "string[]";
        default: return "unknown";
    }
}

std::string value_to_string(const ConfigValue& value) {
    return std::visit([](auto&& arg) -> std::string {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, bool>) {
            return arg ? "true" : "false";
        } else if constexpr (std::is_same_v<T, int64_t>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, double>) {
            return std::to_string(arg);
        } else if constexpr (std::is_same_v<T, std::string>) {
            return "\"" + arg + "\"";
        } else {
            return "[array]";
        }
    }, value);
}

} // namespace config
} // namespace hala
