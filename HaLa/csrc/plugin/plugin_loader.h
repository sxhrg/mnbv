#ifndef HALA_PLUGIN_LOADER_H
#define HALA_PLUGIN_LOADER_H

#include "plugin_api.h"
#include <string>
#include <memory>
#include <vector>
#include <map>
#include <functional>

namespace hala {
namespace plugin {

// Forward declarations
class Plugin;
class PluginManager;

// Plugin handle for dynamic library
class PluginHandle {
public:
    virtual ~PluginHandle() = default;
    virtual void* getSymbol(const char* name) = 0;
    virtual const std::string& getPath() const = 0;
};

// Plugin loader - handles dynamic library loading
class PluginLoader {
public:
    PluginLoader() = default;
    virtual ~PluginLoader() = default;

    // Load plugin from file
    virtual std::unique_ptr<PluginHandle> load(const std::string& path) = 0;

    // Unload plugin
    virtual void unload(PluginHandle* handle) = 0;

    // Get last error
    virtual std::string getLastError() const = 0;

    // Create platform-specific loader
    static std::unique_ptr<PluginLoader> create();
};

// Plugin state
enum class PluginState {
    Unloaded,
    Loaded,
    Initialized,
    Running,
    Error
};

// Plugin class - represents a loaded plugin
class Plugin {
public:
    Plugin(std::unique_ptr<PluginHandle> handle, const HaLaPluginInterface* interface);
    ~Plugin();

    // Lifecycle management
    HaLaPluginResult initialize(const HaLaPluginHost* host);
    HaLaPluginResult shutdown();
    HaLaPluginResult configure(const std::string& key, const std::string& value);

    // Getters
    const HaLaPluginInfo& getInfo() const { return interface_->info; }
    const std::string& getName() const { return name_; }
    const HaLaVersion& getVersion() const { return interface_->info.version; }
    HaLaPluginType getType() const { return interface_->info.type; }
    PluginState getState() const { return state_; }
    const std::string& getPath() const { return handle_->getPath(); }

    // Dependency management
    std::vector<std::string> getDependencies() const;
    bool hasDependency(const std::string& name) const;

    // Capability checks
    bool hasCapability(HaLaPluginCapabilities cap) const {
        return (interface_->info.capabilities & cap) != 0;
    }

    // Context access
    HaLaPluginContext* getContext() { return &context_; }
    void setPluginData(void* data) { context_.plugin_data = data; }
    void* getPluginData() const { return context_.plugin_data; }

private:
    std::unique_ptr<PluginHandle> handle_;
    const HaLaPluginInterface* interface_;
    HaLaPluginContext context_;
    std::string name_;
    PluginState state_;
};

// Plugin discovery - finds plugins in directories
class PluginDiscovery {
public:
    PluginDiscovery() = default;
    virtual ~PluginDiscovery() = default;

    // Scan directory for plugins
    std::vector<std::string> scanDirectory(const std::string& path, bool recursive = false);

    // Check if file is a valid plugin
    bool isPluginFile(const std::string& path);

    // Get plugin extension for current platform
    static std::string getPluginExtension();

private:
    bool matchesPattern(const std::string& filename);
};

// Plugin registry - manages loaded plugins
class PluginRegistry {
public:
    PluginRegistry() = default;
    ~PluginRegistry() = default;

    // Register/unregister plugins
    bool registerPlugin(std::unique_ptr<Plugin> plugin);
    bool unregisterPlugin(const std::string& name);

    // Query plugins
    Plugin* getPlugin(const std::string& name);
    const Plugin* getPlugin(const std::string& name) const;
    std::vector<Plugin*> getPluginsByType(HaLaPluginType type);
    std::vector<std::string> getPluginNames() const;
    size_t getPluginCount() const { return plugins_.size(); }

    // Check if plugin exists
    bool hasPlugin(const std::string& name) const;

    // Clear all plugins
    void clear();

private:
    std::map<std::string, std::unique_ptr<Plugin>> plugins_;
};

// Plugin dependency resolver
class DependencyResolver {
public:
    DependencyResolver(PluginRegistry* registry) : registry_(registry) {}

    // Check if dependencies are satisfied
    bool checkDependencies(const Plugin* plugin, std::vector<std::string>& missing);

    // Get load order based on dependencies
    std::vector<std::string> resolveLoadOrder(const std::vector<std::string>& plugin_names);

    // Check for circular dependencies
    bool hasCircularDependency(const std::vector<std::string>& plugin_names);

private:
    PluginRegistry* registry_;

    bool topologicalSort(const std::vector<std::string>& plugins,
                        std::vector<std::string>& sorted);
    void buildDependencyGraph(const std::vector<std::string>& plugins,
                             std::map<std::string, std::vector<std::string>>& graph);
};

// Plugin version checker
class VersionChecker {
public:
    // Check if version is compatible
    static bool isCompatible(const HaLaVersion& version,
                           const HaLaVersion& min_version,
                           const HaLaVersion& max_version);

    // Compare versions
    static int compare(const HaLaVersion& v1, const HaLaVersion& v2);

    // Version to string
    static std::string toString(const HaLaVersion& version);

    // Parse version from string
    static bool fromString(const std::string& str, HaLaVersion& version);
};

} // namespace plugin
} // namespace hala

#endif // HALA_PLUGIN_LOADER_H
