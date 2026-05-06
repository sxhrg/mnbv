# HaLa Plugin Development Guide

## Introduction

This guide will help you develop plugins for the HaLa system. Plugins allow you to extend HaLa's functionality without modifying the core codebase.

## Plugin Structure

A HaLa plugin is a shared library (.dll, .so, or .dylib) that exports a specific interface defined by the HaLa Plugin API.

### Minimum Requirements

1. Export `hala_plugin_get_interface()` function
2. Implement plugin lifecycle functions (init, shutdown)
3. Provide plugin metadata (name, version, description, etc.)
4. Use stable C API for ABI compatibility

## Step-by-Step Plugin Development

### Step 1: Set Up Your Project

Create a new C++ project that builds a shared library:

```cmake
cmake_minimum_required(VERSION 3.15)
project(my_plugin)

add_library(my_plugin SHARED
    my_plugin.cpp
)

target_include_directories(my_plugin PRIVATE
    /path/to/hala/plugin
)

target_compile_definitions(my_plugin PRIVATE HALA_PLUGIN_EXPORTS)
target_compile_features(my_plugin PRIVATE cxx_std_17)
```

### Step 2: Include the Plugin API

```cpp
#include "plugin_api.h"
```

### Step 3: Define Plugin Metadata

```cpp
// Define dependencies (if any)
static const HaLaPluginDependency my_dependencies[] = {
    {
        .name = "core_plugin",
        .min_version = {1, 0, 0},
        .max_version = {2, 0, 0},
        .required = 1
    }
};

// Define plugin info
static const HaLaPluginInfo my_plugin_info = {
    .name = "my_plugin",
    .description = "My custom plugin for HaLa",
    .author = "Your Name",
    .license = "MIT",
    .version = {1, 0, 0},
    .api_version = {
        HALA_PLUGIN_API_VERSION_MAJOR,
        HALA_PLUGIN_API_VERSION_MINOR,
        HALA_PLUGIN_API_VERSION_PATCH
    },
    .type = HALA_PLUGIN_TYPE_ALGORITHM,
    .capabilities = HALA_PLUGIN_CAP_MULTITHREADED | HALA_PLUGIN_CAP_FILE_ACCESS,
    .dependencies = my_dependencies,
    .dependency_count = 1
};
```

### Step 4: Implement Lifecycle Functions

```cpp
// Plugin data structure
struct MyPluginData {
    int state;
    void* resources;
};

// Initialize plugin
static HaLaPluginResult HALA_PLUGIN_CALL my_plugin_init(HaLaPluginContext* context) {
    if (!context || !context->host) {
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }

    // Allocate plugin data
    MyPluginData* data = static_cast<MyPluginData*>(
        context->host->allocate(sizeof(MyPluginData))
    );

    if (!data) {
        return HALA_PLUGIN_ERROR_OUT_OF_MEMORY;
    }

    // Initialize data
    data->state = 0;
    data->resources = nullptr;

    context->plugin_data = data;

    // Log initialization
    context->host->log_info("My plugin initialized successfully");

    return HALA_PLUGIN_SUCCESS;
}

// Shutdown plugin
static HaLaPluginResult HALA_PLUGIN_CALL my_plugin_shutdown(HaLaPluginContext* context) {
    if (!context || !context->host) {
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }

    if (context->plugin_data) {
        MyPluginData* data = static_cast<MyPluginData*>(context->plugin_data);

        // Clean up resources
        if (data->resources) {
            // Free resources
        }

        context->host->deallocate(context->plugin_data);
        context->plugin_data = nullptr;
    }

    context->host->log_info("My plugin shut down");

    return HALA_PLUGIN_SUCCESS;
}

// Configure plugin
static HaLaPluginResult HALA_PLUGIN_CALL my_plugin_configure(
    HaLaPluginContext* context,
    const char* key,
    const char* value)
{
    if (!context || !key || !value) {
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }

    MyPluginData* data = static_cast<MyPluginData*>(context->plugin_data);
    if (!data) {
        return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
    }

    // Handle configuration
    if (strcmp(key, "state") == 0) {
        data->state = atoi(value);
        return HALA_PLUGIN_SUCCESS;
    }

    return HALA_PLUGIN_ERROR_NOT_FOUND;
}
```

### Step 5: Export Plugin Interface

```cpp
// Define plugin interface
static const HaLaPluginInterface my_plugin_interface = {
    .info = my_plugin_info,
    .init = my_plugin_init,
    .shutdown = my_plugin_shutdown,
    .configure = my_plugin_configure,
    .reserved = {0}
};

// Export entry point
HALA_PLUGIN_API const HaLaPluginInterface* HALA_PLUGIN_CALL 
hala_plugin_get_interface(void) {
    return &my_plugin_interface;
}
```

## Using Host Services

### Memory Management

```cpp
// Allocate memory
void* buffer = context->host->allocate(1024);

// Use buffer...

// Free memory
context->host->deallocate(buffer);
```

### Logging

```cpp
context->host->log_info("Information message");
context->host->log_warning("Warning message");
context->host->log_error("Error message");
```

### Configuration

```cpp
// Get configuration value
const char* value = context->host->get_config("my_key");

// Set configuration value
context->host->set_config("my_key", "my_value");
```

### Inter-Plugin Communication

```cpp
// Send message to another plugin
const char* message = "Hello from my plugin";
context->host->send_message("target_plugin", message, strlen(message));

// Register callback for events
context->host->register_callback("event_name", my_callback, user_data);
```

## Registering Extensions

### Algorithm Extension

```cpp
// In your init function
static int my_algorithm(const void* input, size_t input_size,
                       void* output, size_t* output_size) {
    // Algorithm implementation
    return 0;
}

// Register extension
AlgorithmExtension* ext = /* create extension */;
ext->name = "my_algorithm";
ext->execute = my_algorithm;

context->host->register_extension(
    ExtensionPoints::ALGORITHM,
    ext
);
```

### Data Format Extension

```cpp
static int read_format(const char* filename, void** data, size_t* size) {
    // Read file
    return 0;
}

static int write_format(const char* filename, const void* data, size_t size) {
    // Write file
    return 0;
}

DataFormatExtension* ext = /* create extension */;
ext->name = "my_format";
ext->file_extension = ".myf";
ext->read = read_format;
ext->write = write_format;

context->host->register_extension(
    ExtensionPoints::DATA_FORMAT,
    ext
);
```

## Error Handling

Always return appropriate error codes:

```cpp
if (!context) {
    return HALA_PLUGIN_ERROR_INVALID_PARAM;
}

if (!initialized) {
    return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
}

if (allocation_failed) {
    return HALA_PLUGIN_ERROR_OUT_OF_MEMORY;
}

if (permission_denied) {
    return HALA_PLUGIN_ERROR_PERMISSION_DENIED;
}

// Success
return HALA_PLUGIN_SUCCESS;
```

## Thread Safety

If your plugin uses multiple threads:

```cpp
static const HaLaPluginInfo my_plugin_info = {
    // ...
    .capabilities = HALA_PLUGIN_CAP_MULTITHREADED,
    // ...
};

// Use proper synchronization
struct MyPluginData {
    std::mutex mutex;
    // ...
};

// In your functions
std::lock_guard<std::mutex> lock(data->mutex);
```

## Testing Your Plugin

Create a test program:

```cpp
#include "plugin_manager.h"

int main() {
    PluginManager manager;
    
    // Load your plugin
    HaLaPluginResult result = manager.loadPlugin("./my_plugin.dll");
    if (result != HALA_PLUGIN_SUCCESS) {
        std::cerr << "Failed to load plugin\n";
        return 1;
    }
    
    // Test configuration
    manager.configurePlugin("my_plugin", "state", "42");
    
    // Test functionality
    Plugin* plugin = manager.getPlugin("my_plugin");
    // ...
    
    return 0;
}
```

## Packaging Your Plugin

Use the PluginPackageBuilder:

```cpp
PluginPackageBuilder builder;
builder.setName("my_plugin")
       .setDescription("My custom plugin")
       .setAuthor("Your Name")
       .setLicense("MIT")
       .setVersion({1, 0, 0})
       .addFile("my_plugin.dll", "bin/my_plugin.dll")
       .addFile("README.md", "README.md");

builder.build("my_plugin-1.0.0.zip");
```

## Best Practices

1. **Always check pointers**: Validate all input parameters
2. **Clean up resources**: Free all allocated resources in shutdown
3. **Use host services**: Don't use malloc/free directly
4. **Handle errors gracefully**: Return appropriate error codes
5. **Document configuration**: List all configuration keys
6. **Version carefully**: Use semantic versioning
7. **Test thoroughly**: Test with different host versions
8. **Minimize dependencies**: Keep plugin dependencies minimal
9. **Use stable API**: Only use documented API functions
10. **Log appropriately**: Use host logging services

## Common Pitfalls

1. **Memory leaks**: Not freeing allocated memory in shutdown
2. **Invalid pointers**: Using context after shutdown
3. **ABI incompatibility**: Using C++ classes in API
4. **Version mismatch**: Not checking API version
5. **Missing exports**: Not exporting hala_plugin_get_interface
6. **Thread safety**: Not synchronizing shared data
7. **Resource cleanup**: Not cleaning up on error paths

## Advanced Topics

### Custom Extension Points

```cpp
// Define custom extension type
struct MyExtension {
    const char* name;
    void (*custom_func)(void*);
};

// Register custom extension point
auto ext_point = std::make_unique<TypedExtensionPoint<MyExtension>>(
    "my.custom.extension"
);
manager.registerExtensionPoint(std::move(ext_point));
```

### Plugin Communication

```cpp
// In plugin A
context->host->register_callback("data_ready", on_data_ready, nullptr);

// In plugin B
context->host->send_message("plugin_a", data, size);
```

### Dynamic Configuration

```cpp
// Watch for configuration changes
static HaLaPluginResult my_plugin_configure(
    HaLaPluginContext* context,
    const char* key,
    const char* value)
{
    if (strcmp(key, "reload") == 0) {
        // Reload plugin configuration
        reload_config(context);
    }
    return HALA_PLUGIN_SUCCESS;
}
```

## Debugging

### Enable Logging

```cpp
context->host->log_info("Debug: entering function");
context->host->log_info("Debug: variable value = %d", value);
```

### Use Debugger

Attach debugger to host process and set breakpoints in your plugin code.

### Check Return Values

Always check return values from host services:

```cpp
void* ptr = context->host->allocate(size);
if (!ptr) {
    context->host->log_error("Allocation failed");
    return HALA_PLUGIN_ERROR_OUT_OF_MEMORY;
}
```

## Resources

- Plugin API Reference: `plugin_api.h`
- Example Plugin: `examples/example_plugin.cpp`
- Plugin Manager: `plugin_manager.h`
- Extension Points: `plugin_extensions.h`

## Support

For questions and support, please refer to the HaLa documentation or contact the development team.
