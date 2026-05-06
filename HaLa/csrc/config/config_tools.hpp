#pragma once

#include "config_manager.hpp"
#include <string>
#include <vector>

namespace hala {
namespace config {

/**
 * @brief Configuration file generator utility
 */
class ConfigGenerator {
public:
    ConfigGenerator(ConfigManager& manager);

    // Generate configuration file with all registered parameters
    void generate_json(const std::string& file_path, bool include_comments = true);
    void generate_yaml(const std::string& file_path, bool include_comments = true);
    void generate_ini(const std::string& file_path, bool include_comments = true);

    // Generate template with default values
    void generate_template(const std::string& file_path, const std::string& format = "json");

    // Generate example configuration with sample values
    void generate_example(const std::string& file_path, const std::string& format = "json");

private:
    ConfigManager& manager_;

    std::string generate_json_with_comments(bool include_defaults);
    std::string generate_yaml_with_comments(bool include_defaults);
    std::string generate_ini_with_comments(bool include_defaults);
};

/**
 * @brief Configuration validation utility
 */
class ConfigValidator {
public:
    ConfigValidator(ConfigManager& manager);

    // Validate configuration file
    bool validate_file(const std::string& file_path, std::vector<std::string>& errors);

    // Validate configuration values
    bool validate_values(const std::map<std::string, ConfigValue>& values,
                        std::vector<std::string>& errors);

    // Check for missing required parameters
    std::vector<std::string> check_required_params();

    // Check for deprecated parameters
    std::vector<std::string> check_deprecated_params();

    // Generate validation report
    std::string generate_report();

private:
    ConfigManager& manager_;
};

/**
 * @brief Configuration migration utility
 */
class ConfigMigrator {
public:
    ConfigMigrator(ConfigManager& manager);

    // Migrate configuration from old version to new version
    void migrate(const std::string& input_file, const std::string& output_file,
                const ConfigVersion& from_version, const ConfigVersion& to_version);

    // Register migration rule
    void register_rename(const std::string& old_name, const std::string& new_name,
                        const ConfigVersion& version);
    void register_type_change(const std::string& name, ParamType old_type, ParamType new_type,
                             const ConfigVersion& version);
    void register_removal(const std::string& name, const ConfigVersion& version);

    // Apply migrations
    std::map<std::string, ConfigValue> apply_migrations(
        const std::map<std::string, ConfigValue>& old_config,
        const ConfigVersion& from_version,
        const ConfigVersion& to_version);

private:
    ConfigManager& manager_;

    struct MigrationRule {
        enum class Type { RENAME, TYPE_CHANGE, REMOVAL };
        Type type;
        std::string old_name;
        std::string new_name;
        ParamType old_param_type;
        ParamType new_param_type;
        ConfigVersion version;
    };

    std::vector<MigrationRule> rules_;
};

/**
 * @brief Configuration documentation generator
 */
class ConfigDocGenerator {
public:
    ConfigDocGenerator(ConfigManager& manager);

    // Generate documentation in various formats
    void generate_markdown(const std::string& file_path);
    void generate_html(const std::string& file_path);
    void generate_rst(const std::string& file_path);  // ReStructuredText
    void generate_man(const std::string& file_path);  // Man page

    // Generate API documentation
    void generate_api_doc(const std::string& file_path, const std::string& language = "cpp");

    // Generate configuration schema
    void generate_json_schema(const std::string& file_path);

private:
    ConfigManager& manager_;

    std::string generate_markdown_content();
    std::string generate_html_content();
    std::string generate_rst_content();
    std::string generate_man_content();
};

} // namespace config
} // namespace hala
