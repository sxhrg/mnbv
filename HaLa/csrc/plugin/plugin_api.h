#ifndef HALA_PLUGIN_API_H
#define HALA_PLUGIN_API_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>

// Plugin API version
#define HALA_PLUGIN_API_VERSION_MAJOR 1
#define HALA_PLUGIN_API_VERSION_MINOR 0
#define HALA_PLUGIN_API_VERSION_PATCH 0

// Platform-specific exports
#ifdef _WIN32
    #ifdef HALA_PLUGIN_EXPORTS
        #define HALA_PLUGIN_API __declspec(dllexport)
    #else
        #define HALA_PLUGIN_API __declspec(dllimport)
    #endif
    #define HALA_PLUGIN_CALL __cdecl
#else
    #define HALA_PLUGIN_API __attribute__((visibility("default")))
    #define HALA_PLUGIN_CALL
#endif

// Return codes
typedef enum {
    HALA_PLUGIN_SUCCESS = 0,
    HALA_PLUGIN_ERROR_INVALID_PARAM = -1,
    HALA_PLUGIN_ERROR_NOT_FOUND = -2,
    HALA_PLUGIN_ERROR_ALREADY_EXISTS = -3,
    HALA_PLUGIN_ERROR_VERSION_MISMATCH = -4,
    HALA_PLUGIN_ERROR_DEPENDENCY_MISSING = -5,
    HALA_PLUGIN_ERROR_INIT_FAILED = -6,
    HALA_PLUGIN_ERROR_NOT_INITIALIZED = -7,
    HALA_PLUGIN_ERROR_OUT_OF_MEMORY = -8,
    HALA_PLUGIN_ERROR_PERMISSION_DENIED = -9,
    HALA_PLUGIN_ERROR_UNKNOWN = -100
} HaLaPluginResult;

// Plugin types
typedef enum {
    HALA_PLUGIN_TYPE_ALGORITHM = 1,
    HALA_PLUGIN_TYPE_DATA_FORMAT = 2,
    HALA_PLUGIN_TYPE_VISUALIZATION = 3,
    HALA_PLUGIN_TYPE_UI = 4,
    HALA_PLUGIN_TYPE_CUSTOM = 100
} HaLaPluginType;

// Plugin capabilities flags
typedef enum {
    HALA_PLUGIN_CAP_NONE = 0,
    HALA_PLUGIN_CAP_MULTITHREADED = 1 << 0,
    HALA_PLUGIN_CAP_GPU_ACCELERATED = 1 << 1,
    HALA_PLUGIN_CAP_NETWORK_ACCESS = 1 << 2,
    HALA_PLUGIN_CAP_FILE_ACCESS = 1 << 3,
    HALA_PLUGIN_CAP_SYSTEM_ACCESS = 1 << 4
} HaLaPluginCapabilities;

// Version structure
typedef struct {
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
} HaLaVersion;

// Plugin dependency
typedef struct {
    const char* name;
    HaLaVersion min_version;
    HaLaVersion max_version;
    int required;
} HaLaPluginDependency;

// Plugin metadata
typedef struct {
    const char* name;
    const char* description;
    const char* author;
    const char* license;
    HaLaVersion version;
    HaLaVersion api_version;
    HaLaPluginType type;
    uint32_t capabilities;
    const HaLaPluginDependency* dependencies;
    size_t dependency_count;
} HaLaPluginInfo;

// Forward declarations
typedef struct HaLaPluginContext HaLaPluginContext;
typedef struct HaLaPluginHost HaLaPluginHost;

// Plugin lifecycle callbacks
typedef HaLaPluginResult (HALA_PLUGIN_CALL *HaLaPluginInitFunc)(HaLaPluginContext* context);
typedef HaLaPluginResult (HALA_PLUGIN_CALL *HaLaPluginShutdownFunc)(HaLaPluginContext* context);
typedef HaLaPluginResult (HALA_PLUGIN_CALL *HaLaPluginConfigureFunc)(HaLaPluginContext* context, const char* key, const char* value);

// Plugin interface
typedef struct {
    HaLaPluginInfo info;
    HaLaPluginInitFunc init;
    HaLaPluginShutdownFunc shutdown;
    HaLaPluginConfigureFunc configure;
    void* reserved[8];  // For future extensions
} HaLaPluginInterface;

// Host services for plugins
typedef struct HaLaPluginHost {
    // Memory management
    void* (HALA_PLUGIN_CALL *allocate)(size_t size);
    void (HALA_PLUGIN_CALL *deallocate)(void* ptr);

    // Logging
    void (HALA_PLUGIN_CALL *log_info)(const char* message);
    void (HALA_PLUGIN_CALL *log_warning)(const char* message);
    void (HALA_PLUGIN_CALL *log_error)(const char* message);

    // Plugin communication
    HaLaPluginResult (HALA_PLUGIN_CALL *send_message)(const char* target_plugin, const void* data, size_t size);
    HaLaPluginResult (HALA_PLUGIN_CALL *register_callback)(const char* event_name, void* callback, void* user_data);

    // Configuration
    const char* (HALA_PLUGIN_CALL *get_config)(const char* key);
    HaLaPluginResult (HALA_PLUGIN_CALL *set_config)(const char* key, const char* value);

    // Extension points
    HaLaPluginResult (HALA_PLUGIN_CALL *register_extension)(const char* extension_point, void* extension_data);
    void* (HALA_PLUGIN_CALL *get_extension)(const char* extension_point, const char* extension_name);

    void* reserved[16];  // For future extensions
} HaLaPluginHost;

// Plugin context
struct HaLaPluginContext {
    const HaLaPluginHost* host;
    void* plugin_data;
    void* reserved[8];
};

// Plugin entry point - must be exported by all plugins
HALA_PLUGIN_API const HaLaPluginInterface* HALA_PLUGIN_CALL hala_plugin_get_interface(void);

// Helper macros for plugin development
#define HALA_PLUGIN_DEFINE_INFO(name_, desc_, author_, license_, major_, minor_, patch_) \
    static const HaLaPluginInfo plugin_info = { \
        .name = name_, \
        .description = desc_, \
        .author = author_, \
        .license = license_, \
        .version = {major_, minor_, patch_}, \
        .api_version = {HALA_PLUGIN_API_VERSION_MAJOR, HALA_PLUGIN_API_VERSION_MINOR, HALA_PLUGIN_API_VERSION_PATCH}, \
        .type = HALA_PLUGIN_TYPE_CUSTOM, \
        .capabilities = HALA_PLUGIN_CAP_NONE, \
        .dependencies = NULL, \
        .dependency_count = 0 \
    }

#define HALA_PLUGIN_EXPORT_INTERFACE(init_func, shutdown_func, config_func) \
    HALA_PLUGIN_API const HaLaPluginInterface* HALA_PLUGIN_CALL hala_plugin_get_interface(void) { \
        static const HaLaPluginInterface interface = { \
            .info = plugin_info, \
            .init = init_func, \
            .shutdown = shutdown_func, \
            .configure = config_func, \
            .reserved = {0} \
        }; \
        return &interface; \
    }

#ifdef __cplusplus
}
#endif

#endif // HALA_PLUGIN_API_H
