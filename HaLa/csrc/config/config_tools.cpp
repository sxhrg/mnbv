#include "config_tools.hpp"
#include "json_parser.hpp"
#include "yaml_parser.hpp"
#include "ini_parser.hpp"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace hala {
namespace config {

// ConfigGenerator implementation
ConfigGenerator::ConfigGenerator(ConfigManager& manager) : manager_(manager) {}

void ConfigGenerator::generate_json(const std::string& file_path, bool include_comments) {
    std::string content = generate_json_with_comments(true);

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

void ConfigGenerator::generate_yaml(const std::string& file_path, bool include_comments) {
    std::string content = generate_yaml_with_comments(true);

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

void ConfigGenerator::generate_ini(const std::string& file_path, bool include_comments) {
    std::string content = generate_ini_with_comments(true);

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

void ConfigGenerator::generate_template(const std::string& file_path, const std::string& format) {
    if (format == "json") {
        generate_json(file_path, true);
    } else if (format == "yaml" || format == "yml") {
        generate_yaml(file_path, true);
    } else if (format == "ini") {
        generate_ini(file_path, true);
    } else {
        throw ConfigException("Unsupported format: " + format);
    }
}

void ConfigGenerator::generate_example(const std::string& file_path, const std::string& format) {
    generate_template(file_path, format);
}

std::string ConfigGenerator::generate_json_with_comments(bool include_defaults) {
    std::ostringstream oss;
    oss << "{\n";

    auto metadata_list = manager_.get_all_metadata();
    std::map<std::string, std::vector<ParamMetadata>> by_category;

    for (const auto& metadata : metadata_list) {
        if (metadata.hidden) continue;
        by_category[metadata.category].push_back(metadata);
    }

    bool first_category = true;
    for (const auto& [category, params] : by_category) {
        if (!first_category) {
            oss << ",\n";
        }
        first_category = false;

        if (!category.empty()) {
            oss << "  // " << category << "\n";
        }

        bool first_param = true;
        for (const auto& param : params) {
            if (!first_param) {
                oss << ",\n";
            }
            first_param = false;

            if (!param.description.empty()) {
                oss << "  // " << param.description << "\n";
            }
            oss << "  // Type: " << param_type_to_string(param.type);
            if (param.required) {
                oss << " (required)";
            }
            oss << "\n";

            oss << "  \"" << param.name << "\": ";
            oss << value_to_string(param.default_value);
        }
    }

    oss << "\n}";
    return oss.str();
}

std::string ConfigGenerator::generate_yaml_with_comments(bool include_defaults) {
    std::ostringstream oss;

    auto metadata_list = manager_.get_all_metadata();
    std::map<std::string, std::vector<ParamMetadata>> by_category;

    for (const auto& metadata : metadata_list) {
        if (metadata.hidden) continue;
        by_category[metadata.category].push_back(metadata);
    }

    for (const auto& [category, params] : by_category) {
        if (!category.empty()) {
            oss << "# " << category << "\n";
        }

        for (const auto& param : params) {
            if (!param.description.empty()) {
                oss << "# " << param.description << "\n";
            }
            oss << "# Type: " << param_type_to_string(param.type);
            if (param.required) {
                oss << " (required)";
            }
            oss << "\n";

            oss << param.name << ": " << value_to_string(param.default_value) << "\n\n";
        }
    }

    return oss.str();
}

std::string ConfigGenerator::generate_ini_with_comments(bool include_defaults) {
    std::ostringstream oss;

    auto metadata_list = manager_.get_all_metadata();
    std::map<std::string, std::vector<ParamMetadata>> by_category;

    for (const auto& metadata : metadata_list) {
        if (metadata.hidden) continue;
        by_category[metadata.category].push_back(metadata);
    }

    for (const auto& [category, params] : by_category) {
        if (!category.empty()) {
            oss << "[" << category << "]\n";
        }

        for (const auto& param : params) {
            if (!param.description.empty()) {
                oss << "; " << param.description << "\n";
            }
            oss << "; Type: " << param_type_to_string(param.type);
            if (param.required) {
                oss << " (required)";
            }
            oss << "\n";

            std::string key = param.name;
            if (!category.empty() && key.find(category + ".") == 0) {
                key = key.substr(category.length() + 1);
            }

            oss << key << " = " << value_to_string(param.default_value) << "\n\n";
        }
    }

    return oss.str();
}

// ConfigValidator implementation
ConfigValidator::ConfigValidator(ConfigManager& manager) : manager_(manager) {}

bool ConfigValidator::validate_file(const std::string& file_path,
                                    std::vector<std::string>& errors) {
    try {
        // Determine file type and load
        std::string ext = std::filesystem::path(file_path).extension().string();

        std::map<std::string, ConfigValue> values;
        if (ext == ".json") {
            JsonParser parser;
            values = parser.parse_file(file_path);
        } else if (ext == ".yaml" || ext == ".yml") {
            YamlParser parser;
            values = parser.parse_file(file_path);
        } else if (ext == ".ini") {
            IniParser parser;
            values = parser.parse_file(file_path);
        } else {
            errors.push_back("Unsupported file format: " + ext);
            return false;
        }

        return validate_values(values, errors);
    } catch (const std::exception& e) {
        errors.push_back(std::string("Parse error: ") + e.what());
        return false;
    }
}

bool ConfigValidator::validate_values(const std::map<std::string, ConfigValue>& values,
                                      std::vector<std::string>& errors) {
    bool valid = true;

    // Check each value
    for (const auto& [key, value] : values) {
        if (!manager_.is_registered(key)) {
            errors.push_back("Unknown parameter: " + key);
            valid = false;
            continue;
        }

        if (!manager_.validate(key, value)) {
            errors.push_back("Validation failed for parameter: " + key);
            valid = false;
        }

        auto missing_deps = manager_.get_missing_dependencies(key);
        for (const auto& dep : missing_deps) {
            if (values.find(dep) == values.end()) {
                errors.push_back("Missing dependency '" + dep + "' for parameter: " + key);
                valid = false;
            }
        }
    }

    // Check required parameters
    auto required = check_required_params();
    for (const auto& param : required) {
        if (values.find(param) == values.end()) {
            errors.push_back("Required parameter missing: " + param);
            valid = false;
        }
    }

    return valid;
}

std::vector<std::string> ConfigValidator::check_required_params() {
    std::vector<std::string> required;

    auto metadata_list = manager_.get_all_metadata();
    for (const auto& metadata : metadata_list) {
        if (metadata.required) {
            required.push_back(metadata.name);
        }
    }

    return required;
}

std::vector<std::string> ConfigValidator::check_deprecated_params() {
    // Placeholder for deprecated parameter checking
    return {};
}

std::string ConfigValidator::generate_report() {
    std::ostringstream oss;
    oss << "Configuration Validation Report\n";
    oss << "================================\n\n";

    auto errors = manager_.get_validation_errors();
    if (errors.empty()) {
        oss << "All parameters are valid.\n";
    } else {
        oss << "Validation Errors:\n";
        for (const auto& error : errors) {
            oss << "  - " << error << "\n";
        }
    }

    return oss.str();
}

// ConfigMigrator implementation
ConfigMigrator::ConfigMigrator(ConfigManager& manager) : manager_(manager) {}

void ConfigMigrator::migrate(const std::string& input_file, const std::string& output_file,
                             const ConfigVersion& from_version, const ConfigVersion& to_version) {
    // Load old configuration
    std::string ext = std::filesystem::path(input_file).extension().string();
    std::map<std::string, ConfigValue> old_config;

    if (ext == ".json") {
        JsonParser parser;
        old_config = parser.parse_file(input_file);
    } else if (ext == ".yaml" || ext == ".yml") {
        YamlParser parser;
        old_config = parser.parse_file(input_file);
    } else if (ext == ".ini") {
        IniParser parser;
        old_config = parser.parse_file(input_file);
    } else {
        throw ConfigException("Unsupported file format: " + ext);
    }

    // Apply migrations
    auto new_config = apply_migrations(old_config, from_version, to_version);

    // Save new configuration
    std::string out_ext = std::filesystem::path(output_file).extension().string();
    if (out_ext == ".json") {
        JsonParser parser;
        parser.save_file(output_file, new_config);
    } else if (out_ext == ".yaml" || out_ext == ".yml") {
        YamlParser parser;
        parser.save_file(output_file, new_config);
    } else if (out_ext == ".ini") {
        IniParser parser;
        parser.save_file(output_file, new_config);
    } else {
        throw ConfigException("Unsupported output format: " + out_ext);
    }
}

void ConfigMigrator::register_rename(const std::string& old_name, const std::string& new_name,
                                    const ConfigVersion& version) {
    MigrationRule rule;
    rule.type = MigrationRule::Type::RENAME;
    rule.old_name = old_name;
    rule.new_name = new_name;
    rule.version = version;
    rules_.push_back(rule);
}

void ConfigMigrator::register_type_change(const std::string& name, ParamType old_type,
                                         ParamType new_type, const ConfigVersion& version) {
    MigrationRule rule;
    rule.type = MigrationRule::Type::TYPE_CHANGE;
    rule.old_name = name;
    rule.old_param_type = old_type;
    rule.new_param_type = new_type;
    rule.version = version;
    rules_.push_back(rule);
}

void ConfigMigrator::register_removal(const std::string& name, const ConfigVersion& version) {
    MigrationRule rule;
    rule.type = MigrationRule::Type::REMOVAL;
    rule.old_name = name;
    rule.version = version;
    rules_.push_back(rule);
}

std::map<std::string, ConfigValue> ConfigMigrator::apply_migrations(
    const std::map<std::string, ConfigValue>& old_config,
    const ConfigVersion& from_version,
    const ConfigVersion& to_version) {

    std::map<std::string, ConfigValue> result = old_config;

    // Sort rules by version
    auto sorted_rules = rules_;
    std::sort(sorted_rules.begin(), sorted_rules.end(),
             [](const MigrationRule& a, const MigrationRule& b) {
                 return a.version < b.version;
             });

    // Apply applicable rules
    for (const auto& rule : sorted_rules) {
        if (rule.version < from_version || to_version < rule.version) {
            continue;
        }

        switch (rule.type) {
            case MigrationRule::Type::RENAME: {
                auto it = result.find(rule.old_name);
                if (it != result.end()) {
                    result[rule.new_name] = it->second;
                    result.erase(it);
                }
                break;
            }
            case MigrationRule::Type::TYPE_CHANGE: {
                // Type conversion logic would go here
                break;
            }
            case MigrationRule::Type::REMOVAL: {
                result.erase(rule.old_name);
                break;
            }
        }
    }

    return result;
}

// ConfigDocGenerator implementation
ConfigDocGenerator::ConfigDocGenerator(ConfigManager& manager) : manager_(manager) {}

void ConfigDocGenerator::generate_markdown(const std::string& file_path) {
    std::string content = generate_markdown_content();

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

void ConfigDocGenerator::generate_html(const std::string& file_path) {
    std::string content = generate_html_content();

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

void ConfigDocGenerator::generate_rst(const std::string& file_path) {
    std::string content = generate_rst_content();

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

void ConfigDocGenerator::generate_man(const std::string& file_path) {
    std::string content = generate_man_content();

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << content;
}

void ConfigDocGenerator::generate_api_doc(const std::string& file_path,
                                         const std::string& language) {
    std::ostringstream oss;

    if (language == "cpp" || language == "c++") {
        oss << "// Configuration API Documentation\n\n";
        oss << "#include \"config_manager.hpp\"\n\n";
        oss << "// Example usage:\n";
        oss << "auto& config = hala::config::ConfigManager::instance();\n\n";

        auto metadata_list = manager_.get_all_metadata();
        for (const auto& metadata : metadata_list) {
            if (metadata.hidden) continue;

            oss << "// " << metadata.description << "\n";
            oss << "config.set(\"" << metadata.name << "\", ";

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
            }, metadata.default_value);

            oss << ");\n\n";
        }
    } else if (language == "python") {
        oss << "# Configuration API Documentation\n\n";
        oss << "from hala import config\n\n";
        oss << "# Example usage:\n";
        oss << "cfg = config.ConfigManager()\n\n";

        auto metadata_list = manager_.get_all_metadata();
        for (const auto& metadata : metadata_list) {
            if (metadata.hidden) continue;

            oss << "# " << metadata.description << "\n";
            oss << "cfg.set('" << metadata.name << "', ";

            std::visit([&oss](auto&& arg) {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, bool>) {
                    oss << (arg ? "True" : "False");
                } else if constexpr (std::is_same_v<T, int64_t>) {
                    oss << arg;
                } else if constexpr (std::is_same_v<T, double>) {
                    oss << arg;
                } else if constexpr (std::is_same_v<T, std::string>) {
                    oss << "'" << arg << "'";
                }
            }, metadata.default_value);

            oss << ")\n\n";
        }
    }

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << oss.str();
}

void ConfigDocGenerator::generate_json_schema(const std::string& file_path) {
    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"$schema\": \"http://json-schema.org/draft-07/schema#\",\n";
    oss << "  \"title\": \"HaLa Configuration Schema\",\n";
    oss << "  \"type\": \"object\",\n";
    oss << "  \"properties\": {\n";

    auto metadata_list = manager_.get_all_metadata();
    bool first = true;

    for (const auto& metadata : metadata_list) {
        if (metadata.hidden) continue;

        if (!first) {
            oss << ",\n";
        }
        first = false;

        oss << "    \"" << metadata.name << "\": {\n";
        oss << "      \"description\": \"" << metadata.description << "\",\n";

        switch (metadata.type) {
            case ParamType::BOOL:
                oss << "      \"type\": \"boolean\"";
                break;
            case ParamType::INT:
                oss << "      \"type\": \"integer\"";
                break;
            case ParamType::FLOAT:
                oss << "      \"type\": \"number\"";
                break;
            case ParamType::STRING:
                oss << "      \"type\": \"string\"";
                break;
            case ParamType::BOOL_ARRAY:
                oss << "      \"type\": \"array\",\n";
                oss << "      \"items\": { \"type\": \"boolean\" }";
                break;
            case ParamType::INT_ARRAY:
                oss << "      \"type\": \"array\",\n";
                oss << "      \"items\": { \"type\": \"integer\" }";
                break;
            case ParamType::FLOAT_ARRAY:
                oss << "      \"type\": \"array\",\n";
                oss << "      \"items\": { \"type\": \"number\" }";
                break;
            case ParamType::STRING_ARRAY:
                oss << "      \"type\": \"array\",\n";
                oss << "      \"items\": { \"type\": \"string\" }";
                break;
        }

        oss << "\n    }";
    }

    oss << "\n  },\n";
    oss << "  \"required\": [";

    first = true;
    for (const auto& metadata : metadata_list) {
        if (metadata.required) {
            if (!first) {
                oss << ", ";
            }
            first = false;
            oss << "\"" << metadata.name << "\"";
        }
    }

    oss << "]\n";
    oss << "}\n";

    std::ofstream file(file_path);
    if (!file) {
        throw ConfigException("Failed to open file for writing: " + file_path);
    }
    file << oss.str();
}

std::string ConfigDocGenerator::generate_markdown_content() {
    return manager_.generate_markdown_doc();
}

std::string ConfigDocGenerator::generate_html_content() {
    return manager_.generate_html_doc();
}

std::string ConfigDocGenerator::generate_rst_content() {
    std::ostringstream oss;
    oss << "Configuration Parameters\n";
    oss << "========================\n\n";

    auto metadata_list = manager_.get_all_metadata();
    std::map<std::string, std::vector<ParamMetadata>> by_category;

    for (const auto& metadata : metadata_list) {
        if (metadata.hidden) continue;
        by_category[metadata.category].push_back(metadata);
    }

    for (const auto& [category, params] : by_category) {
        oss << (category.empty() ? "General" : category) << "\n";
        oss << std::string((category.empty() ? 7 : category.length()), '-') << "\n\n";

        for (const auto& param : params) {
            oss << "``" << param.name << "``\n";
            oss << std::string(param.name.length() + 4, '~') << "\n\n";
            oss << param.description << "\n\n";
            oss << "- **Type**: " << param_type_to_string(param.type) << "\n";
            oss << "- **Default**: ``" << value_to_string(param.default_value) << "``\n";
            oss << "- **Required**: " << (param.required ? "Yes" : "No") << "\n\n";
        }
    }

    return oss.str();
}

std::string ConfigDocGenerator::generate_man_content() {
    std::ostringstream oss;
    oss << ".TH HALA-CONFIG 5 \"" << __DATE__ << "\" \"HaLa Configuration\"\n";
    oss << ".SH NAME\n";
    oss << "hala-config \\- HaLa configuration file format\n";
    oss << ".SH DESCRIPTION\n";
    oss << "The HaLa configuration file contains parameters for configuring the HaLa system.\n";
    oss << ".SH PARAMETERS\n";

    auto metadata_list = manager_.get_all_metadata();
    for (const auto& metadata : metadata_list) {
        if (metadata.hidden) continue;

        oss << ".TP\n";
        oss << ".B " << metadata.name << "\n";
        oss << metadata.description << "\n";
        oss << "Type: " << param_type_to_string(metadata.type) << "\n";
        oss << "Default: " << value_to_string(metadata.default_value) << "\n";
    }

    oss << ".SH SEE ALSO\n";
    oss << "hala(1)\n";

    return oss.str();
}

} // namespace config
} // namespace hala
