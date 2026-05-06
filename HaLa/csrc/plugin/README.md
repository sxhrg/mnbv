# HaLa Plugin System

A comprehensive plugin system and extension framework for the HaLa project.

## Features

### Plugin Loading
- Dynamic library loading (DLL on Windows, SO on Linux, DYLIB on macOS)
- Plugin discovery and registration
- Dependency management with version checking
- Automatic dependency resolution
- Plugin version compatibility checking
- Plugin isolation and sandboxing

### Extension Points
- **Algorithm Extension Point**: Extend with custom algorithms
- **Data Format Extension Point**: Add support for new file formats
- **Visualization Extension Point**: Create custom visualizations
- **UI Extension Point**: Add UI components and panels
- **Custom Extension Points**: Define your own extension types

### Plugin API
- Stable C API with guaranteed ABI compatibility
- Plugin lifecycle management (init, shutdown, configure)
- Host services for plugins (memory, logging, messaging)
- Plugin communication and event system
- Configuration management

### Plugin Management
- Plugin installation and uninstallation
- Plugin updates and version management
- Plugin marketplace interface
- Package building and distribution
- Auto-update support

### Security
- Plugin sandboxing with capability-based permissions
- Plugin validation before loading
- Secure plugin isolation
- Permission management (network, file, system access)

## Architecture

```
plugin/
├── plugin_api.h              # C API for plugin development
├── plugin_loader.h/cpp       # Dynamic library loading
├── plugin_manager.h/cpp      # Main plugin management
├── plugin_extensions.h/cpp   # Extension point system
├── plugin_marketplace.h/cpp  # Plugin marketplace
├── examples/                 # Example plugins and usage
│   ├── example_plugin.cpp    # Sample plugin implementation
│   └── plugin_example.cpp    # Plugin manager usage example
└── tests/                    # Unit tests
    └── test_plugin.cpp       # Plugin system tests
```

## Quick Start

### Creating a Plugin

```cpp
#include "plugin_api.h"

// Define plugin info
HALA_PLUGIN_DEFINE_INFO(
    "my_plugin",
    "My custom plugin",
    "Author Name",
    "MIT",
    1, 0, 0
);

// Implement lifecycle functions
static HaLaPluginResult init(HaLaPluginContext* context) {
    context->host->log_info("Plugin initialized");
    return HALA_PLUGIN_SUCCESS;
}

static HaLaPluginResult shutdown(HaLaPluginContext* context) {
    context->host->log_info("Plugin shutdown");
    return HALA_PLUGIN_SUCCESS;
}

static HaLaPluginResult configure(HaLaPluginContext* context,
                                  const char* key,
                                  const char* value) {
    // Handle configuration
    return HALA_PLUGIN_SUCCESS;
}

// Export plugin interface
HALA_PLUGIN_EXPORT_INTERFACE(init, shutdown, configure);
```

### Using the Plugin Manager

```cpp
#include "plugin_manager.h"

using namespace hala::plugin;

int main() {
    // Create plugin manager
    PluginManagerConfig config;
    config.plugin_paths = {"./plugins"};
    config.auto_discover = true;
    
    PluginManager manager(config);
    
    // Load plugin
    manager.loadPlugin("./my_plugin.dll");
    
    // Configure plugin
    manager.configurePlugin("my_plugin", "key", "value");
    
    // Get plugin info
    Plugin* plugin = manager.getPlugin("my_plugin");
    if (plugin) {
        const auto& info = plugin->getInfo();
        std::cout << "Loaded: " << info.name << "\n";
    }
    
    return 0;
}
```

### Registering Extensions

```cpp
// In your plugin
auto algorithm = ExtensionFactory::createAlgorithm(
    "my_algorithm",
    "Custom algorithm",
    AlgorithmCategories::NUMERIC,
    [](const void* input, size_t input_size,
       void* output, size_t* output_size) {
        // Algorithm implementation
        return 0;
    }
);

context->host->register_extension(
    ExtensionPoints::ALGORITHM,
    algorithm.get()
);
```

## Building

```bash
mkdir build
cd build
cmake ..
cmake --build .
```

## API Reference

### Plugin Lifecycle

- `hala_plugin_get_interface()`: Entry point, returns plugin interface
- `init()`: Called when plugin is initialized
- `shutdown()`: Called when plugin is shut down
- `configure()`: Called to configure plugin parameters

### Host Services

Plugins can access host services through the `HaLaPluginHost` structure:

- `allocate()` / `deallocate()`: Memory management
- `log_info()` / `log_warning()` / `log_error()`: Logging
- `send_message()`: Inter-plugin communication
- `register_callback()`: Event registration
- `get_config()` / `set_config()`: Configuration access
- `register_extension()` / `get_extension()`: Extension point access

### Plugin Capabilities

Plugins can declare required capabilities:

- `HALA_PLUGIN_CAP_MULTITHREADED`: Multi-threading support
- `HALA_PLUGIN_CAP_GPU_ACCELERATED`: GPU acceleration
- `HALA_PLUGIN_CAP_NETWORK_ACCESS`: Network access
- `HALA_PLUGIN_CAP_FILE_ACCESS`: File system access
- `HALA_PLUGIN_CAP_SYSTEM_ACCESS`: System-level access

## Extension Points

### Algorithm Extension

```cpp
struct AlgorithmExtension {
    const char* name;
    const char* description;
    const char* category;
    AlgorithmFunc execute;
    std::vector<Parameter> parameters;
};
```

### Data Format Extension

```cpp
struct DataFormatExtension {
    const char* name;
    const char* file_extension;
    const char* mime_type;
    ReadFunc read;
    WriteFunc write;
    ValidateFunc validate;
};
```

### Visualization Extension

```cpp
struct VisualizationExtension {
    const char* name;
    const char* type;
    RenderFunc render;
    ConfigureFunc configure;
};
```

### UI Extension

```cpp
struct UIExtension {
    const char* name;
    const char* location;
    CreateFunc create;
    EventHandler on_event;
    DestroyFunc destroy;
};
```

## Security

The plugin system includes a sandbox mechanism to control plugin permissions:

```cpp
// Grant permissions
sandbox->grantPermission("plugin_name", HALA_PLUGIN_CAP_FILE_ACCESS);

// Check permissions
if (sandbox->hasPermission(plugin, HALA_PLUGIN_CAP_NETWORK_ACCESS)) {
    // Allow network operations
}

// Revoke permissions
sandbox->revokePermission("plugin_name", HALA_PLUGIN_CAP_NETWORK_ACCESS);
```

## Plugin Marketplace

The plugin marketplace provides plugin discovery and installation:

```cpp
LocalPluginMarketplace marketplace;

// Search plugins
auto results = marketplace.searchPlugins("algorithm");

// Install plugin
marketplace.installPlugin("plugin_id", [](const std::string& status, int progress) {
    std::cout << status << ": " << progress << "%\n";
});

// Check for updates
auto updates = marketplace.checkForUpdates();

// Update all plugins
marketplace.updateAllPlugins();
```

## Best Practices

1. **Version Compatibility**: Always check API version compatibility
2. **Error Handling**: Return appropriate error codes from plugin functions
3. **Resource Management**: Clean up resources in shutdown function
4. **Thread Safety**: Use proper synchronization if plugin is multi-threaded
5. **Dependencies**: Declare all plugin dependencies explicitly
6. **Security**: Request only necessary capabilities
7. **Documentation**: Document plugin configuration options
8. **Testing**: Test plugin with different host configurations

## License

MIT License - See LICENSE file for details
