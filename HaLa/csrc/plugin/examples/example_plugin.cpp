#include "../plugin_api.h"
#include <cstring>
#include <cstdio>

// Example plugin that provides a simple algorithm

// Plugin data structure
struct ExamplePluginData {
    int call_count;
    char config_value[256];
};

// Plugin initialization
static HaLaPluginResult HALA_PLUGIN_CALL example_init(HaLaPluginContext* context) {
    if (!context || !context->host) {
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }

    // Allocate plugin data
    ExamplePluginData* data = static_cast<ExamplePluginData*>(
        context->host->allocate(sizeof(ExamplePluginData))
    );

    if (!data) {
        return HALA_PLUGIN_ERROR_OUT_OF_MEMORY;
    }

    data->call_count = 0;
    std::strcpy(data->config_value, "default");

    context->plugin_data = data;

    context->host->log_info("Example plugin initialized");

    return HALA_PLUGIN_SUCCESS;
}

// Plugin shutdown
static HaLaPluginResult HALA_PLUGIN_CALL example_shutdown(HaLaPluginContext* context) {
    if (!context || !context->host) {
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }

    if (context->plugin_data) {
        ExamplePluginData* data = static_cast<ExamplePluginData*>(context->plugin_data);

        char msg[256];
        std::snprintf(msg, sizeof(msg), "Example plugin shutting down. Total calls: %d",
                     data->call_count);
        context->host->log_info(msg);

        context->host->deallocate(context->plugin_data);
        context->plugin_data = nullptr;
    }

    return HALA_PLUGIN_SUCCESS;
}

// Plugin configuration
static HaLaPluginResult HALA_PLUGIN_CALL example_configure(HaLaPluginContext* context,
                                                           const char* key,
                                                           const char* value) {
    if (!context || !key || !value) {
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }

    ExamplePluginData* data = static_cast<ExamplePluginData*>(context->plugin_data);
    if (!data) {
        return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
    }

    if (std::strcmp(key, "config_value") == 0) {
        std::strncpy(data->config_value, value, sizeof(data->config_value) - 1);
        data->config_value[sizeof(data->config_value) - 1] = '\0';

        char msg[512];
        std::snprintf(msg, sizeof(msg), "Configuration updated: %s = %s", key, value);
        context->host->log_info(msg);

        return HALA_PLUGIN_SUCCESS;
    }

    return HALA_PLUGIN_ERROR_NOT_FOUND;
}

// Plugin metadata
static const HaLaPluginDependency example_dependencies[] = {
    // No dependencies for this example
};

static const HaLaPluginInfo example_info = {
    .name = "example_plugin",
    .description = "Example plugin demonstrating the HaLa plugin API",
    .author = "HaLa Team",
    .license = "MIT",
    .version = {1, 0, 0},
    .api_version = {HALA_PLUGIN_API_VERSION_MAJOR,
                   HALA_PLUGIN_API_VERSION_MINOR,
                   HALA_PLUGIN_API_VERSION_PATCH},
    .type = HALA_PLUGIN_TYPE_ALGORITHM,
    .capabilities = HALA_PLUGIN_CAP_MULTITHREADED,
    .dependencies = example_dependencies,
    .dependency_count = 0
};

// Plugin interface
static const HaLaPluginInterface example_interface = {
    .info = example_info,
    .init = example_init,
    .shutdown = example_shutdown,
    .configure = example_configure,
    .reserved = {0}
};

// Plugin entry point
HALA_PLUGIN_API const HaLaPluginInterface* HALA_PLUGIN_CALL hala_plugin_get_interface(void) {
    return &example_interface;
}

// Example algorithm function (can be registered as an extension)
extern "C" HALA_PLUGIN_API int example_algorithm(const void* input, size_t input_size,
                                                 void* output, size_t* output_size) {
    if (!input || !output || !output_size) {
        return -1;
    }

    // Simple example: copy input to output
    if (*output_size < input_size) {
        *output_size = input_size;
        return -1;
    }

    std::memcpy(output, input, input_size);
    *output_size = input_size;

    return 0;
}
