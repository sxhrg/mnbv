#include "../config/config.hpp"
#include <iostream>

using namespace hala::config;

int main() {
    std::cout << "HaLa Configuration System - Complete Example\n";
    std::cout << "=============================================\n\n";

    // Get configuration manager instance
    auto& config = ConfigManager::instance();

    // Register parameters using ConfigBuilder
    std::cout << "1. Registering parameters...\n";
    ConfigBuilder()
        // Performance parameters
        .add_param("max_threads", ParamType::INT, static_cast<int64_t>(4),
                  "Maximum number of worker threads")
        .set_category("Performance")
        .set_min_int(1)
        .set_max_int(64)

        .add_param("cache_size", ParamType::INT, static_cast<int64_t>(1024),
                  "Cache size in MB")
        .set_category("Performance")
        .set_min_int(64)
        .set_max_int(8192)

        // Debug parameters
        .add_param("debug_mode", ParamType::BOOL, false,
                  "Enable debug output")
        .set_category("Debug")

        .add_param("log_level", ParamType::STRING, std::string("info"),
                  "Logging level")
        .set_category("Debug")
        .set_allowed_values({"debug", "info", "warning", "error"})

        // Network parameters
        .add_param("timeout", ParamType::INT, static_cast<int64_t>(30),
                  "Request timeout in seconds")
        .set_category("Network")
        .set_min_int(1)
        .set_max_int(300)

        .add_param("retry_count", ParamType::INT, static_cast<int64_t>(3),
                  "Number of retry attempts")
        .set_category("Network")
        .set_min_int(0)
        .set_max_int(10)

        // Output parameters
        .add_param("enable_compression", ParamType::BOOL, true,
                  "Enable output compression")
        .set_category("Output")

        .add_param("output_format", ParamType::STRING, std::string("json"),
                  "Output format")
        .set_category("Output")
        .set_allowed_values({"json", "yaml", "xml", "binary"})

        .build();

    std::cout << "   Registered " << config.get_all_keys().size() << " parameters\n\n";

    // Load configuration from JSON file
    std::cout << "2. Loading configuration from JSON...\n";
    try {
        config.load_json("examples/config.json", ConfigLevel::PROJECT);
        std::cout << "   Configuration loaded successfully\n\n";
    } catch (const std::exception& e) {
        std::cout << "   Note: Could not load config.json (this is OK for demo)\n\n";
    }

    // Display current configuration
    std::cout << "3. Current configuration values:\n";
    auto all_values = config.get_all();
    for (const auto& [key, value] : all_values) {
        std::cout << "   " << key << " = ";
        std::visit([](auto&& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, bool>) {
                std::cout << (arg ? "true" : "false");
            } else if constexpr (std::is_same_v<T, int64_t>) {
                std::cout << arg;
            } else if constexpr (std::is_same_v<T, double>) {
                std::cout << arg;
            } else if constexpr (std::is_same_v<T, std::string>) {
                std::cout << "\"" << arg << "\"";
            }
        }, value);
        std::cout << "\n";
    }
    std::cout << "\n";

    // Modify some values
    std::cout << "4. Modifying configuration values...\n";
    config.set("max_threads", static_cast<int64_t>(8));
    config.set("debug_mode", true);
    config.set("log_level", std::string("debug"));
    std::cout << "   max_threads = " << config.get<int64_t>("max_threads") << "\n";
    std::cout << "   debug_mode = " << (config.get<bool>("debug_mode") ? "true" : "false") << "\n";
    std::cout << "   log_level = " << config.get<std::string>("log_level") << "\n\n";

    // Test configuration scope
    std::cout << "5. Testing configuration scope...\n";
    std::cout << "   Before scope: timeout = " << config.get<int64_t>("timeout") << "\n";
    {
        ConfigScope scope("timeout", static_cast<int64_t>(60));
        std::cout << "   Inside scope: timeout = " << config.get<int64_t>("timeout") << "\n";
    }
    std::cout << "   After scope: timeout = " << config.get<int64_t>("timeout") << "\n\n";

    // Validate configuration
    std::cout << "6. Validating configuration...\n";
    ConfigValidator validator(config);
    std::vector<std::string> errors;
    if (validator.validate_values(config.get_all(), errors)) {
        std::cout << "   All parameters are valid\n";
    } else {
        std::cout << "   Validation errors found:\n";
        for (const auto& error : errors) {
            std::cout << "   - " << error << "\n";
        }
    }
    std::cout << "\n";

    // Generate configuration template
    std::cout << "7. Generating configuration templates...\n";
    ConfigGenerator generator(config);
    try {
        generator.generate_template("examples/template.json", "json");
        std::cout << "   Generated: examples/template.json\n";

        generator.generate_template("examples/template.yaml", "yaml");
        std::cout << "   Generated: examples/template.yaml\n";

        generator.generate_template("examples/template.ini", "ini");
        std::cout << "   Generated: examples/template.ini\n";
    } catch (const std::exception& e) {
        std::cout << "   Note: Could not generate templates (directory may not exist)\n";
    }
    std::cout << "\n";

    // Generate documentation
    std::cout << "8. Generating documentation...\n";
    ConfigDocGenerator doc_gen(config);
    try {
        doc_gen.generate_markdown("examples/CONFIG_PARAMS.md");
        std::cout << "   Generated: examples/CONFIG_PARAMS.md\n";

        doc_gen.generate_json_schema("examples/config_schema.json");
        std::cout << "   Generated: examples/config_schema.json\n";
    } catch (const std::exception& e) {
        std::cout << "   Note: Could not generate documentation (directory may not exist)\n";
    }
    std::cout << "\n";

    // Export configuration
    std::cout << "9. Exporting configuration...\n";
    std::cout << "   JSON format:\n";
    std::cout << config.export_to_json(false) << "\n\n";

    std::cout << "   YAML format:\n";
    std::cout << config.export_to_yaml(false) << "\n\n";

    // Test change notifications
    std::cout << "10. Testing change notifications...\n";
    config.add_change_listener("max_threads",
        [](const std::string& key, const ConfigValue& old_val, const ConfigValue& new_val) {
            std::cout << "   Change detected: " << key << " changed from "
                      << std::get<int64_t>(old_val) << " to "
                      << std::get<int64_t>(new_val) << "\n";
        });

    config.set("max_threads", static_cast<int64_t>(16));
    std::cout << "\n";

    // Display metadata for a parameter
    std::cout << "11. Parameter metadata example:\n";
    auto metadata = config.get_metadata("max_threads");
    std::cout << "   Name: " << metadata.name << "\n";
    std::cout << "   Description: " << metadata.description << "\n";
    std::cout << "   Type: " << param_type_to_string(metadata.type) << "\n";
    std::cout << "   Category: " << metadata.category << "\n";
    std::cout << "   Required: " << (metadata.required ? "yes" : "no") << "\n";
    if (metadata.constraints.min_int) {
        std::cout << "   Min value: " << *metadata.constraints.min_int << "\n";
    }
    if (metadata.constraints.max_int) {
        std::cout << "   Max value: " << *metadata.constraints.max_int << "\n";
    }
    std::cout << "\n";

    std::cout << "=============================================\n";
    std::cout << "Example completed successfully!\n";

    return 0;
}
