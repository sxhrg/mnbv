# HaLa Plugin System - Quick Reference

## Plugin Types

| Type | Description | Use Case |
|------|-------------|----------|
| `ALGORITHM` | Algorithm extensions | Custom numerical algorithms, solvers |
| `DATA_FORMAT` | Data format handlers | File I/O, serialization |
| `VISUALIZATION` | Visualization renderers | Custom plots, 3D rendering |
| `UI` | User interface components | Panels, dialogs, widgets |
| `CUSTOM` | Custom extensions | Any other functionality |

## Plugin Capabilities

| Capability | Description | Security Impact |
|------------|-------------|-----------------|
| `MULTITHREADED` | Uses multiple threads | Low |
| `GPU_ACCELERATED` | Uses GPU resources | Medium |
| `NETWORK_ACCESS` | Accesses network | High |
| `FILE_ACCESS` | Accesses file system | High |
| `SYSTEM_ACCESS` | System-level access | Critical |

## API Functions

### Plugin Entry Point
```cpp
HALA_PLUGIN_API const HaLaPluginInterface* HALA_PLUGIN_CALL 
hala_plugin_get_interface(void);
```

### Lifecycle Functions
```cpp
HaLaPluginResult init(HaLaPluginContext* context);
HaLaPluginResult shutdown(HaLaPluginContext* context);
HaLaPluginResult configure(HaLaPluginContext* context, 
                          const char* key, 
                          const char* value);
```

### Host Services

#### Memory Management
```cpp
void* allocate(size_t size);
void deallocate(void* ptr);
```

#### Logging
```cpp
void log_info(const char* message);
void log_warning(const char* message);
void log_error(const char* message);
```

#### Communication
```cpp
HaLaPluginResult send_message(const char* target_plugin, 
                              const void* data, 
                              size_t size);
HaLaPluginResult register_callback(const char* event_name, 
                                   void* callback, 
                                   void* user_data);
```

#### Configuration
```cpp
const char* get_config(const char* key);
HaLaPluginResult set_config(const char* key, const char* value);
```

#### Extensions
```cpp
HaLaPluginResult register_extension(const char* extension_point, 
                                    void* extension_data);
void* get_extension(const char* extension_point, 
                   const char* extension_name);
```

## Error Codes

| Code | Value | Description |
|------|-------|-------------|
| `HALA_PLUGIN_SUCCESS` | 0 | Operation successful |
| `HALA_PLUGIN_ERROR_INVALID_PARAM` | -1 | Invalid parameter |
| `HALA_PLUGIN_ERROR_NOT_FOUND` | -2 | Resource not found |
| `HALA_PLUGIN_ERROR_ALREADY_EXISTS` | -3 | Resource already exists |
| `HALA_PLUGIN_ERROR_VERSION_MISMATCH` | -4 | Version incompatible |
| `HALA_PLUGIN_ERROR_DEPENDENCY_MISSING` | -5 | Missing dependency |
| `HALA_PLUGIN_ERROR_INIT_FAILED` | -6 | Initialization failed |
| `HALA_PLUGIN_ERROR_NOT_INITIALIZED` | -7 | Not initialized |
| `HALA_PLUGIN_ERROR_OUT_OF_MEMORY` | -8 | Out of memory |
| `HALA_PLUGIN_ERROR_PERMISSION_DENIED` | -9 | Permission denied |

## Plugin Manager API

### Loading
```cpp
HaLaPluginResult loadPlugin(const std::string& path);
HaLaPluginResult unloadPlugin(const std::string& name);
HaLaPluginResult reloadPlugin(const std::string& name);
```

### Discovery
```cpp
std::vector<std::string> discoverPlugins(const std::string& directory, 
                                         bool recursive = false);
HaLaPluginResult loadDiscoveredPlugins(const std::string& directory, 
                                       bool recursive = false);
```

### Lifecycle
```cpp
HaLaPluginResult initializePlugin(const std::string& name);
HaLaPluginResult shutdownPlugin(const std::string& name);
HaLaPluginResult initializeAllPlugins();
HaLaPluginResult shutdownAllPlugins();
```

### Configuration
```cpp
HaLaPluginResult configurePlugin(const std::string& name, 
                                const std::string& key, 
                                const std::string& value);
std::string getPluginConfig(const std::string& plugin_name, 
                           const std::string& key);
```

### Query
```cpp
Plugin* getPlugin(const std::string& name);
std::vector<Plugin*> getPluginsByType(HaLaPluginType type);
std::vector<std::string> getPluginNames() const;
size_t getPluginCount() const;
bool hasPlugin(const std::string& name) const;
```

## Extension Points

### Predefined Extension Points
```cpp
ExtensionPoints::ALGORITHM        // "hala.extension.algorithm"
ExtensionPoints::DATA_FORMAT      // "hala.extension.data_format"
ExtensionPoints::VISUALIZATION    // "hala.extension.visualization"
ExtensionPoints::UI               // "hala.extension.ui"
ExtensionPoints::CUSTOM           // "hala.extension.custom"
```

### Algorithm Categories
```cpp
AlgorithmCategories::NUMERIC           // "numeric"
AlgorithmCategories::LINEAR_ALGEBRA    // "linalg"
AlgorithmCategories::OPTIMIZATION      // "optimization"
AlgorithmCategories::SIGNAL_PROCESSING // "signal"
AlgorithmCategories::IMAGE_PROCESSING  // "image"
AlgorithmCategories::MACHINE_LEARNING  // "ml"
AlgorithmCategories::STATISTICS        // "stats"
AlgorithmCategories::GRAPH             // "graph"
```

## Macros

### Plugin Definition
```cpp
HALA_PLUGIN_DEFINE_INFO(name, desc, author, license, major, minor, patch)
HALA_PLUGIN_EXPORT_INTERFACE(init_func, shutdown_func, config_func)
```

### Platform Detection
```cpp
#ifdef _WIN32
    // Windows
#elif defined(__APPLE__)
    // macOS
#else
    // Linux/Unix
#endif
```

## Common Patterns

### Basic Plugin Structure
```cpp
#include "plugin_api.h"

struct PluginData { /* ... */ };

static HaLaPluginResult init(HaLaPluginContext* ctx) { /* ... */ }
static HaLaPluginResult shutdown(HaLaPluginContext* ctx) { /* ... */ }
static HaLaPluginResult configure(HaLaPluginContext* ctx, 
                                  const char* k, const char* v) { /* ... */ }

HALA_PLUGIN_DEFINE_INFO("name", "desc", "author", "MIT", 1, 0, 0);
HALA_PLUGIN_EXPORT_INTERFACE(init, shutdown, configure);
```

### Using Plugin Manager
```cpp
#include "plugin_manager.h"

PluginManager manager;
manager.loadPlugin("./plugin.dll");
manager.configurePlugin("plugin", "key", "value");
Plugin* p = manager.getPlugin("plugin");
```

### Registering Extensions
```cpp
auto ext = ExtensionFactory::createAlgorithm(
    "name", "desc", "category", algorithm_func
);
context->host->register_extension(
    ExtensionPoints::ALGORITHM, ext.get()
);
```

## File Extensions

| Platform | Extension |
|----------|-----------|
| Windows | `.dll` |
| Linux | `.so` |
| macOS | `.dylib` |

## Version Format

Semantic versioning: `MAJOR.MINOR.PATCH`

- **MAJOR**: Incompatible API changes
- **MINOR**: Backward-compatible functionality
- **PATCH**: Backward-compatible bug fixes

## Configuration File

Location: `plugin_config.json`

```json
{
  "paths": {
    "plugin_directory": "./plugins"
  },
  "security": {
    "sandbox_enabled": true
  },
  "plugins": {
    "plugin_name": {
      "enabled": true,
      "config": { "key": "value" }
    }
  }
}
```

## Command Line Tools

### Generate Plugin Template
```bash
python generate_plugin.py my_plugin \
    --description "My plugin" \
    --author "Your Name" \
    --type algorithm \
    --multithreaded
```

### Build Plugin
```bash
mkdir build && cd build
cmake ..
cmake --build .
```

## Debugging Tips

1. Enable verbose logging
2. Check return codes
3. Validate pointers
4. Use debugger with host process
5. Check plugin dependencies
6. Verify API version compatibility

## Performance Tips

1. Minimize allocations in hot paths
2. Use plugin data for caching
3. Implement lazy initialization
4. Use multithreading when appropriate
5. Profile plugin code
6. Optimize extension lookups

## Security Checklist

- [ ] Validate all input parameters
- [ ] Check buffer sizes
- [ ] Use host memory functions
- [ ] Declare required capabilities
- [ ] Handle errors gracefully
- [ ] Clean up resources
- [ ] Avoid global state
- [ ] Use const for read-only data

## Resources

- **API Header**: `plugin_api.h`
- **Manager Header**: `plugin_manager.h`
- **Extensions Header**: `plugin_extensions.h`
- **Example Plugin**: `examples/example_plugin.cpp`
- **Development Guide**: `PLUGIN_DEVELOPMENT.md`
- **README**: `README.md`
