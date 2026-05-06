# HaLa Configuration System

A comprehensive configuration management system for the HaLa project with support for multiple file formats, hierarchical configuration levels, and advanced features.

## Features

### Configuration File Support
- **JSON**: Full JSON parsing and serialization
- **YAML**: YAML format support with comments
- **INI**: Traditional INI file format
- **Command Line**: Parse command-line arguments
- **Environment Variables**: Load from environment with prefix support

### Parameter Management
- **Type System**: Support for bool, int, float, string, and arrays
- **Validation**: Parameter constraints and custom validators
- **Default Values**: Automatic default value handling
- **Dependencies**: Parameter dependency tracking
- **Persistence**: Save and load configurations

### Configuration Hierarchy
1. **Global**: System-wide configuration
2. **User**: User-specific settings
3. **Project**: Project-level configuration
4. **Runtime**: Runtime overrides (highest priority)

### Advanced Features
- **Hot Reload**: Automatic configuration file reloading
- **Version Management**: Configuration versioning and migration
- **Change Notifications**: Callbacks for configuration changes
- **Documentation Generation**: Auto-generate docs in multiple formats

## Quick Start

### Basic Usage

```cpp
#include "config/config.hpp"

using namespace hala::config;

// Register parameters
ConfigBuilder()
    .add_param("max_threads", ParamType::INT, 4, "Maximum number of threads")
    .set_category("Performance")
    .set_min_int(1)
    .set_max_int(64)
    .add_param("debug_mode", ParamType::BOOL, false, "Enable debug output")
    .set_category("Debug")
    .build();

// Load configuration
auto& config = ConfigManager::instance();
config.load_json("config.json");
config.load_from_env("HALA_");

// Access values
int threads = config.get<int64_t>("max_threads");
bool debug = config.get<bool>("debug_mode");

// Set values
config.set("max_threads", 8);

// Save configuration
config.save_json("config.json", ConfigLevel::PROJECT);
```

### Using Macros

```cpp
// Register parameters
HALA_CONFIG_PARAM("timeout", ParamType::INT, 30, "Request timeout in seconds");
HALA_CONFIG_PARAM_REQUIRED("api_key", ParamType::STRING, "", "API key");

// Access values
int timeout = HALA_CONFIG_GET("timeout", int64_t);
HALA_CONFIG_SET("timeout", 60);
```

### Configuration Scope

```cpp
// Temporarily override a value
{
    ConfigScope scope("debug_mode", true);
    // debug_mode is true here
}
// debug_mode is restored to previous value
```

## Configuration Files

### JSON Format

```json
{
  // Performance settings
  "max_threads": 8,
  "cache_size": 1024,
  
  // Debug settings
  "debug_mode": false,
  "log_level": "info"
}
```

### YAML Format

```yaml
# Performance settings
max_threads: 8
cache_size: 1024

# Debug settings
debug_mode: false
log_level: info
```

### INI Format

```ini
[Performance]
max_threads = 8
cache_size = 1024

[Debug]
debug_mode = false
log_level = info
```

## Parameter Constraints

```cpp
ParamMetadata param;
param.name = "port";
param.type = ParamType::INT;
param.default_value = static_cast<int64_t>(8080);
param.description = "Server port";

// Set constraints
param.constraints.min_int = 1024;
param.constraints.max_int = 65535;

// Custom validator
param.constraints.custom_validator = [](const ConfigValue& value) {
    int64_t port = std::get<int64_t>(value);
    return port % 2 == 0; // Only even ports
};

config.register_param(param);
```

## Hot Reload

```cpp
// Enable hot reload for a configuration file
config.enable_hot_reload("config.json", std::chrono::seconds(5));

// Check for changes and reload
config.check_and_reload();

// Disable hot reload
config.disable_hot_reload("config.json");
```

## Change Notifications

```cpp
// Listen to specific parameter changes
config.add_change_listener("max_threads", 
    [](const std::string& key, const ConfigValue& old_val, const ConfigValue& new_val) {
        std::cout << key << " changed from " 
                  << std::get<int64_t>(old_val) << " to " 
                  << std::get<int64_t>(new_val) << "\n";
    });

// Listen to all changes
config.add_global_change_listener(
    [](const std::string& key, const ConfigValue& old_val, const ConfigValue& new_val) {
        std::cout << "Configuration changed: " << key << "\n";
    });
```

## Configuration Tools

### Generate Configuration Template

```cpp
ConfigGenerator generator(config);
generator.generate_template("config_template.json", "json");
generator.generate_template("config_template.yaml", "yaml");
```

### Validate Configuration

```cpp
ConfigValidator validator(config);
std::vector<std::string> errors;

if (!validator.validate_file("config.json", errors)) {
    for (const auto& error : errors) {
        std::cerr << "Validation error: " << error << "\n";
    }
}
```

### Migrate Configuration

```cpp
ConfigMigrator migrator(config);

// Register migration rules
migrator.register_rename("old_param", "new_param", ConfigVersion{2, 0, 0});
migrator.register_removal("deprecated_param", ConfigVersion{2, 0, 0});

// Perform migration
migrator.migrate("old_config.json", "new_config.json", 
                ConfigVersion{1, 0, 0}, ConfigVersion{2, 0, 0});
```

### Generate Documentation

```cpp
ConfigDocGenerator doc_gen(config);

// Generate in various formats
doc_gen.generate_markdown("CONFIG.md");
doc_gen.generate_html("config.html");
doc_gen.generate_rst("config.rst");
doc_gen.generate_json_schema("config_schema.json");
```

## API Reference

### ConfigManager

Main configuration manager class (singleton).

**Methods:**
- `register_param(metadata)` - Register a parameter
- `get<T>(name)` - Get parameter value
- `set(name, value, level)` - Set parameter value
- `load_json/yaml/ini(file, level)` - Load from file
- `save_json/yaml/ini(file, level)` - Save to file
- `validate(name, value)` - Validate parameter value
- `enable_hot_reload(file, interval)` - Enable hot reload

### ConfigBuilder

Fluent API for parameter registration.

**Methods:**
- `add_param(name, type, default, desc)` - Add parameter
- `set_category(category)` - Set category
- `set_required(bool)` - Mark as required
- `set_min_int/max_int(value)` - Set integer constraints
- `set_allowed_values(values)` - Set allowed values
- `build()` - Register all parameters

### Configuration Tools

- **ConfigGenerator**: Generate configuration templates
- **ConfigValidator**: Validate configuration files
- **ConfigMigrator**: Migrate between versions
- **ConfigDocGenerator**: Generate documentation

## Building

```bash
mkdir build && cd build
cmake ..
make hala_config
```

## Testing

```bash
# Build and run tests
cd build
make
./config/test_config
```

## License

Part of the HaLa project.
