#pragma once

// Main configuration system headers
#include "config_types.hpp"
#include "config_manager.hpp"
#include "config_helpers.hpp"
#include "config_tools.hpp"

// Parser headers
#include "json_parser.hpp"
#include "yaml_parser.hpp"
#include "ini_parser.hpp"

/**
 * @file config.hpp
 * @brief Main header for HaLa configuration management system
 *
 * This configuration system provides:
 * - Multiple file format support (JSON, YAML, INI)
 * - Hierarchical configuration levels (Global, User, Project, Runtime)
 * - Type-safe parameter access
 * - Parameter validation and constraints
 * - Hot reload support
 * - Configuration migration tools
 * - Documentation generation
 *
 * Example usage:
 * @code
 * #include "config/config.hpp"
 *
 * using namespace hala::config;
 *
 * // Register parameters
 * ConfigBuilder()
 *     .add_param("max_threads", ParamType::INT, 4, "Maximum number of threads")
 *     .set_category("Performance")
 *     .set_min_int(1)
 *     .set_max_int(64)
 *     .add_param("debug_mode", ParamType::BOOL, false, "Enable debug output")
 *     .set_category("Debug")
 *     .build();
 *
 * // Load configuration
 * auto& config = ConfigManager::instance();
 * config.load_json("config.json");
 * config.load_from_env("HALA_");
 *
 * // Access values
 * int threads = config.get<int64_t>("max_threads");
 * bool debug = config.get<bool>("debug_mode");
 *
 * // Set values
 * config.set("max_threads", 8);
 *
 * // Save configuration
 * config.save_json("config.json", ConfigLevel::PROJECT);
 * @endcode
 */

namespace hala {
namespace config {

/**
 * @brief Initialize the configuration system with default parameters
 */
inline void init_config_system() {
    // This function can be used to register common parameters
    // that are used across the entire HaLa system
}

/**
 * @brief Get the global configuration manager instance
 */
inline ConfigManager& get_config() {
    return ConfigManager::instance();
}

} // namespace config
} // namespace hala
