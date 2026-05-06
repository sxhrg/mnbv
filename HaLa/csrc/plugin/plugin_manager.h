#ifndef HALA_PLUGIN_MANAGER_H
#define HALA_PLUGIN_MANAGER_H

#include "plugin_api.h"
#include "plugin_loader.h"
#include <string>
#include <memory>
#include <vector>
#include <map>
#include <functional>
#include <mutex>

namespace hala {
namespace plugin {

// Plugin event types
enum class PluginEvent {
    BeforeLoad,
    AfterLoad,
    BeforeUnload,
    AfterUnload,
    BeforeInit,
    AfterInit,
    BeforeShutdown,
    AfterShutdown,
    Error
};

// Plugin event callback
using PluginEventCallback = std::function<void(PluginEvent event, const std::string& plugin_name, void* user_data)>;

// Plugin manager configuration
struct PluginManagerConfig {
    std::vector<std::string> plugin_paths;
    bool auto_discover = true;
    bool auto_resolve_dependencies = true;
    bool allow_unsafe_plugins = false;
    size_t max_plugins = 1000;
    std::string config_file;
};

// Extension point - allows plugins to extend functionality
class ExtensionPoint {
public:
    ExtensionPoint(const std::string& name) : name_(name) {}
    virtual ~ExtensionPoint() = default;

    const std::string& getName() const { return name_; }

    // Register extension
    virtual bool registerExtension(const std::string& name, void* extension) = 0;

    // Unregister extension
    virtual bool unregisterExtension(const std::string& name) = 0;

    // Get extension
    virtual void* getExtension(const std::string& name) = 0;

    // Get all extensions
    virtual std::vector<std::string> getExtensionNames() const = 0;

protected:
    std::string name_;
};

// Generic extension point implementation
template<typename T>
class TypedExtensionPoint : public ExtensionPoint {
public:
    TypedExtensionPoint(const std::string& name) : ExtensionPoint(name) {}

    bool registerExtension(const std::string& name, void* extension) override {
        if (!extension) return false;
        extensions_[name] = static_cast<T*>(extension);
        return true;
    }

    bool unregisterExtension(const std::string& name) override {
        return extensions_.erase(name) > 0;
    }

    void* getExtension(const std::string& name) override {
        auto it = extensions_.find(name);
        return (it != extensions_.end()) ? it->second : nullptr;
    }

    std::vector<std::string> getExtensionNames() const override {
        std::vector<std::string> names;
        for (const auto& pair : extensions_) {
            names.push_back(pair.first);
        }
        return names;
    }

    T* getTypedExtension(const std::string& name) {
        return static_cast<T*>(getExtension(name));
    }

private:
    std::map<std::string, T*> extensions_;
};

// Plugin sandbox - isolates plugin execution
class PluginSandbox {
public:
    PluginSandbox() = default;
    virtual ~PluginSandbox() = default;

    // Check if plugin has permission
    virtual bool hasPermission(const Plugin* plugin, HaLaPluginCapabilities capability) const = 0;

    // Grant permission
    virtual void grantPermission(const std::string& plugin_name, HaLaPluginCapabilities capability) = 0;

    // Revoke permission
    virtual void revokePermission(const std::string& plugin_name, HaLaPluginCapabilities capability) = 0;

    // Validate plugin before loading
    virtual bool validatePlugin(const std::string& path) const = 0;
};

// Default sandbox implementation
class DefaultPluginSandbox : public PluginSandbox {
public:
    DefaultPluginSandbox(bool allow_all = false) : allow_all_(allow_all) {}

    bool hasPermission(const Plugin* plugin, HaLaPluginCapabilities capability) const override;
    void grantPermission(const std::string& plugin_name, HaLaPluginCapabilities capability) override;
    void revokePermission(const std::string& plugin_name, HaLaPluginCapabilities capability) override;
    bool validatePlugin(const std::string& path) const override;

private:
    bool allow_all_;
    std::map<std::string, uint32_t> permissions_;
    mutable std::mutex mutex_;
};

// Plugin manager - main interface for plugin system
class PluginManager {
public:
    PluginManager();
    explicit PluginManager(const PluginManagerConfig& config);
    ~PluginManager();

    // Configuration
    void setConfig(const PluginManagerConfig& config);
    const PluginManagerConfig& getConfig() const { return config_; }

    // Plugin loading
    HaLaPluginResult loadPlugin(const std::string& path);
    HaLaPluginResult unloadPlugin(const std::string& name);
    HaLaPluginResult reloadPlugin(const std::string& name);

    // Batch operations
    HaLaPluginResult loadPlugins(const std::vector<std::string>& paths);
    HaLaPluginResult unloadAllPlugins();

    // Plugin discovery
    std::vector<std::string> discoverPlugins(const std::string& directory, bool recursive = false);
    HaLaPluginResult loadDiscoveredPlugins(const std::string& directory, bool recursive = false);

    // Plugin lifecycle
    HaLaPluginResult initializePlugin(const std::string& name);
    HaLaPluginResult shutdownPlugin(const std::string& name);
    HaLaPluginResult initializeAllPlugins();
    HaLaPluginResult shutdownAllPlugins();

    // Plugin configuration
    HaLaPluginResult configurePlugin(const std::string& name, const std::string& key, const std::string& value);
    std::string getPluginConfig(const std::string& plugin_name, const std::string& key);

    // Plugin query
    Plugin* getPlugin(const std::string& name);
    const Plugin* getPlugin(const std::string& name) const;
    std::vector<Plugin*> getPluginsByType(HaLaPluginType type);
    std::vector<std::string> getPluginNames() const;
    size_t getPluginCount() const;
    bool hasPlugin(const std::string& name) const;

    // Extension points
    bool registerExtensionPoint(std::unique_ptr<ExtensionPoint> extension_point);
    bool unregisterExtensionPoint(const std::string& name);
    ExtensionPoint* getExtensionPoint(const std::string& name);

    // Plugin communication
    HaLaPluginResult sendMessage(const std::string& target_plugin, const void* data, size_t size);
    HaLaPluginResult registerCallback(const std::string& event_name, void* callback, void* user_data);

    // Event handling
    void addEventListener(PluginEventCallback callback, void* user_data = nullptr);
    void removeEventListener(PluginEventCallback callback);

    // Sandbox management
    void setSandbox(std::unique_ptr<PluginSandbox> sandbox);
    PluginSandbox* getSandbox() { return sandbox_.get(); }

    // Error handling
    std::string getLastError() const { return last_error_; }

    // Statistics
    struct Statistics {
        size_t total_plugins;
        size_t loaded_plugins;
        size_t initialized_plugins;
        size_t failed_plugins;
        std::map<HaLaPluginType, size_t> plugins_by_type;
    };
    Statistics getStatistics() const;

private:
    PluginManagerConfig config_;
    std::unique_ptr<PluginLoader> loader_;
    PluginRegistry registry_;
    DependencyResolver dependency_resolver_;
    PluginDiscovery discovery_;
    std::unique_ptr<PluginSandbox> sandbox_;

    // Extension points
    std::map<std::string, std::unique_ptr<ExtensionPoint>> extension_points_;

    // Event listeners
    std::vector<std::pair<PluginEventCallback, void*>> event_listeners_;

    // Plugin configurations
    std::map<std::string, std::map<std::string, std::string>> plugin_configs_;

    // Host services
    HaLaPluginHost host_services_;

    // Thread safety
    mutable std::mutex mutex_;

    // Error tracking
    std::string last_error_;

    // Internal methods
    void initializeHostServices();
    void fireEvent(PluginEvent event, const std::string& plugin_name);
    bool checkSecurity(const Plugin* plugin);
    HaLaPluginResult loadPluginInternal(const std::string& path, bool initialize);

    // Host service implementations
    static void* hostAllocate(size_t size);
    static void hostDeallocate(void* ptr);
    static void hostLogInfo(const char* message);
    static void hostLogWarning(const char* message);
    static void hostLogError(const char* message);
    static HaLaPluginResult hostSendMessage(const char* target_plugin, const void* data, size_t size);
    static HaLaPluginResult hostRegisterCallback(const char* event_name, void* callback, void* user_data);
    static const char* hostGetConfig(const char* key);
    static HaLaPluginResult hostSetConfig(const char* key, const char* value);
    static HaLaPluginResult hostRegisterExtension(const char* extension_point, void* extension_data);
    static void* hostGetExtension(const char* extension_point, const char* extension_name);

    // Singleton for host service callbacks
    static PluginManager* instance_;
};

} // namespace plugin
} // namespace hala

#endif // HALA_PLUGIN_MANAGER_H
