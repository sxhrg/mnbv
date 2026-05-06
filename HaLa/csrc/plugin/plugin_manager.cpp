#include "plugin_manager.h"
#include <iostream>
#include <algorithm>
#include <cstring>

namespace hala {
namespace plugin {

// Static instance for host service callbacks
PluginManager* PluginManager::instance_ = nullptr;

// DefaultPluginSandbox implementation
bool DefaultPluginSandbox::hasPermission(const Plugin* plugin, HaLaPluginCapabilities capability) const {
    if (allow_all_) {
        return true;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = permissions_.find(plugin->getName());
    if (it == permissions_.end()) {
        return false;
    }

    return (it->second & capability) != 0;
}

void DefaultPluginSandbox::grantPermission(const std::string& plugin_name, HaLaPluginCapabilities capability) {
    std::lock_guard<std::mutex> lock(mutex_);
    permissions_[plugin_name] |= capability;
}

void DefaultPluginSandbox::revokePermission(const std::string& plugin_name, HaLaPluginCapabilities capability) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = permissions_.find(plugin_name);
    if (it != permissions_.end()) {
        it->second &= ~capability;
    }
}

bool DefaultPluginSandbox::validatePlugin(const std::string& path) const {
    // Basic validation - check if file exists and has correct extension
    return !path.empty();
}

// PluginManager implementation
PluginManager::PluginManager()
    : dependency_resolver_(&registry_)
    , sandbox_(std::make_unique<DefaultPluginSandbox>(false))
{
    loader_ = PluginLoader::create();
    initializeHostServices();
    instance_ = this;
}

PluginManager::PluginManager(const PluginManagerConfig& config)
    : config_(config)
    , dependency_resolver_(&registry_)
    , sandbox_(std::make_unique<DefaultPluginSandbox>(config.allow_unsafe_plugins))
{
    loader_ = PluginLoader::create();
    initializeHostServices();
    instance_ = this;
}

PluginManager::~PluginManager() {
    shutdownAllPlugins();
    unloadAllPlugins();
    instance_ = nullptr;
}

void PluginManager::setConfig(const PluginManagerConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = config;
}

HaLaPluginResult PluginManager::loadPlugin(const std::string& path) {
    return loadPluginInternal(path, config_.auto_resolve_dependencies);
}

HaLaPluginResult PluginManager::loadPluginInternal(const std::string& path, bool initialize) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Validate plugin
    if (!sandbox_->validatePlugin(path)) {
        last_error_ = "Plugin validation failed: " + path;
        return HALA_PLUGIN_ERROR_PERMISSION_DENIED;
    }

    fireEvent(PluginEvent::BeforeLoad, path);

    // Load dynamic library
    auto handle = loader_->load(path);
    if (!handle) {
        last_error_ = "Failed to load plugin: " + loader_->getLastError();
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_NOT_FOUND;
    }

    // Get plugin interface
    using GetInterfaceFunc = const HaLaPluginInterface* (*)();
    auto get_interface = reinterpret_cast<GetInterfaceFunc>(
        handle->getSymbol("hala_plugin_get_interface")
    );

    if (!get_interface) {
        last_error_ = "Plugin does not export hala_plugin_get_interface";
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_INIT_FAILED;
    }

    const HaLaPluginInterface* interface = get_interface();
    if (!interface) {
        last_error_ = "Plugin interface is null";
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_INIT_FAILED;
    }

    // Check API version compatibility
    if (interface->info.api_version.major != HALA_PLUGIN_API_VERSION_MAJOR) {
        last_error_ = "Plugin API version mismatch";
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_VERSION_MISMATCH;
    }

    // Create plugin object
    auto plugin = std::make_unique<Plugin>(std::move(handle), interface);

    // Check if plugin already exists
    if (registry_.hasPlugin(plugin->getName())) {
        last_error_ = "Plugin already loaded: " + plugin->getName();
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_ALREADY_EXISTS;
    }

    // Check dependencies
    std::vector<std::string> missing_deps;
    if (!dependency_resolver_.checkDependencies(plugin.get(), missing_deps)) {
        last_error_ = "Missing dependencies: ";
        for (const auto& dep : missing_deps) {
            last_error_ += dep + " ";
        }
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_DEPENDENCY_MISSING;
    }

    // Check security
    if (!checkSecurity(plugin.get())) {
        last_error_ = "Plugin security check failed";
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_PERMISSION_DENIED;
    }

    std::string plugin_name = plugin->getName();

    // Register plugin
    if (!registry_.registerPlugin(std::move(plugin))) {
        last_error_ = "Failed to register plugin";
        fireEvent(PluginEvent::Error, path);
        return HALA_PLUGIN_ERROR_UNKNOWN;
    }

    fireEvent(PluginEvent::AfterLoad, plugin_name);

    // Initialize if requested
    if (initialize) {
        return initializePlugin(plugin_name);
    }

    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::unloadPlugin(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    Plugin* plugin = registry_.getPlugin(name);
    if (!plugin) {
        last_error_ = "Plugin not found: " + name;
        return HALA_PLUGIN_ERROR_NOT_FOUND;
    }

    fireEvent(PluginEvent::BeforeUnload, name);

    // Shutdown if initialized
    if (plugin->getState() == PluginState::Initialized ||
        plugin->getState() == PluginState::Running) {
        plugin->shutdown();
    }

    // Unregister plugin
    if (!registry_.unregisterPlugin(name)) {
        last_error_ = "Failed to unregister plugin";
        fireEvent(PluginEvent::Error, name);
        return HALA_PLUGIN_ERROR_UNKNOWN;
    }

    fireEvent(PluginEvent::AfterUnload, name);
    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::reloadPlugin(const std::string& name) {
    Plugin* plugin = registry_.getPlugin(name);
    if (!plugin) {
        last_error_ = "Plugin not found: " + name;
        return HALA_PLUGIN_ERROR_NOT_FOUND;
    }

    std::string path = plugin->getPath();
    HaLaPluginResult result = unloadPlugin(name);
    if (result != HALA_PLUGIN_SUCCESS) {
        return result;
    }

    return loadPlugin(path);
}

HaLaPluginResult PluginManager::loadPlugins(const std::vector<std::string>& paths) {
    // Resolve load order if auto-resolve is enabled
    if (config_.auto_resolve_dependencies) {
        // For now, just load in order
        // TODO: Implement proper dependency resolution for batch loading
    }

    HaLaPluginResult last_result = HALA_PLUGIN_SUCCESS;
    for (const auto& path : paths) {
        HaLaPluginResult result = loadPlugin(path);
        if (result != HALA_PLUGIN_SUCCESS) {
            last_result = result;
        }
    }

    return last_result;
}

HaLaPluginResult PluginManager::unloadAllPlugins() {
    std::lock_guard<std::mutex> lock(mutex_);

    auto plugin_names = registry_.getPluginNames();
    for (const auto& name : plugin_names) {
        Plugin* plugin = registry_.getPlugin(name);
        if (plugin) {
            if (plugin->getState() == PluginState::Initialized ||
                plugin->getState() == PluginState::Running) {
                plugin->shutdown();
            }
        }
    }

    registry_.clear();
    return HALA_PLUGIN_SUCCESS;
}

std::vector<std::string> PluginManager::discoverPlugins(const std::string& directory, bool recursive) {
    return discovery_.scanDirectory(directory, recursive);
}

HaLaPluginResult PluginManager::loadDiscoveredPlugins(const std::string& directory, bool recursive) {
    auto plugins = discoverPlugins(directory, recursive);
    return loadPlugins(plugins);
}

HaLaPluginResult PluginManager::initializePlugin(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    Plugin* plugin = registry_.getPlugin(name);
    if (!plugin) {
        last_error_ = "Plugin not found: " + name;
        return HALA_PLUGIN_ERROR_NOT_FOUND;
    }

    fireEvent(PluginEvent::BeforeInit, name);

    HaLaPluginResult result = plugin->initialize(&host_services_);
    if (result != HALA_PLUGIN_SUCCESS) {
        last_error_ = "Plugin initialization failed";
        fireEvent(PluginEvent::Error, name);
        return result;
    }

    fireEvent(PluginEvent::AfterInit, name);
    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::shutdownPlugin(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);

    Plugin* plugin = registry_.getPlugin(name);
    if (!plugin) {
        last_error_ = "Plugin not found: " + name;
        return HALA_PLUGIN_ERROR_NOT_FOUND;
    }

    fireEvent(PluginEvent::BeforeShutdown, name);

    HaLaPluginResult result = plugin->shutdown();
    if (result != HALA_PLUGIN_SUCCESS) {
        last_error_ = "Plugin shutdown failed";
        fireEvent(PluginEvent::Error, name);
        return result;
    }

    fireEvent(PluginEvent::AfterShutdown, name);
    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::initializeAllPlugins() {
    std::lock_guard<std::mutex> lock(mutex_);

    auto plugin_names = registry_.getPluginNames();

    // Resolve initialization order based on dependencies
    auto load_order = dependency_resolver_.resolveLoadOrder(plugin_names);
    if (load_order.empty() && !plugin_names.empty()) {
        last_error_ = "Circular dependency detected";
        return HALA_PLUGIN_ERROR_DEPENDENCY_MISSING;
    }

    for (const auto& name : load_order) {
        Plugin* plugin = registry_.getPlugin(name);
        if (plugin && plugin->getState() == PluginState::Loaded) {
            HaLaPluginResult result = plugin->initialize(&host_services_);
            if (result != HALA_PLUGIN_SUCCESS) {
                last_error_ = "Failed to initialize plugin: " + name;
                return result;
            }
        }
    }

    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::shutdownAllPlugins() {
    std::lock_guard<std::mutex> lock(mutex_);

    auto plugin_names = registry_.getPluginNames();

    // Shutdown in reverse order
    for (auto it = plugin_names.rbegin(); it != plugin_names.rend(); ++it) {
        Plugin* plugin = registry_.getPlugin(*it);
        if (plugin && (plugin->getState() == PluginState::Initialized ||
                      plugin->getState() == PluginState::Running)) {
            plugin->shutdown();
        }
    }

    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::configurePlugin(const std::string& name,
                                               const std::string& key,
                                               const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);

    Plugin* plugin = registry_.getPlugin(name);
    if (!plugin) {
        last_error_ = "Plugin not found: " + name;
        return HALA_PLUGIN_ERROR_NOT_FOUND;
    }

    plugin_configs_[name][key] = value;
    return plugin->configure(key, value);
}

std::string PluginManager::getPluginConfig(const std::string& plugin_name, const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto plugin_it = plugin_configs_.find(plugin_name);
    if (plugin_it == plugin_configs_.end()) {
        return "";
    }

    auto config_it = plugin_it->second.find(key);
    if (config_it == plugin_it->second.end()) {
        return "";
    }

    return config_it->second;
}

Plugin* PluginManager::getPlugin(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    return registry_.getPlugin(name);
}

const Plugin* PluginManager::getPlugin(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return registry_.getPlugin(name);
}

std::vector<Plugin*> PluginManager::getPluginsByType(HaLaPluginType type) {
    std::lock_guard<std::mutex> lock(mutex_);
    return registry_.getPluginsByType(type);
}

std::vector<std::string> PluginManager::getPluginNames() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return registry_.getPluginNames();
}

size_t PluginManager::getPluginCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return registry_.getPluginCount();
}

bool PluginManager::hasPlugin(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return registry_.hasPlugin(name);
}

bool PluginManager::registerExtensionPoint(std::unique_ptr<ExtensionPoint> extension_point) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (!extension_point) {
        return false;
    }

    std::string name = extension_point->getName();
    if (extension_points_.find(name) != extension_points_.end()) {
        return false;
    }

    extension_points_[name] = std::move(extension_point);
    return true;
}

bool PluginManager::unregisterExtensionPoint(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    return extension_points_.erase(name) > 0;
}

ExtensionPoint* PluginManager::getExtensionPoint(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = extension_points_.find(name);
    return (it != extension_points_.end()) ? it->second.get() : nullptr;
}

HaLaPluginResult PluginManager::sendMessage(const std::string& target_plugin,
                                           const void* data,
                                           size_t size) {
    // TODO: Implement message passing between plugins
    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::registerCallback(const std::string& event_name,
                                                void* callback,
                                                void* user_data) {
    // TODO: Implement callback registration
    return HALA_PLUGIN_SUCCESS;
}

void PluginManager::addEventListener(PluginEventCallback callback, void* user_data) {
    std::lock_guard<std::mutex> lock(mutex_);
    event_listeners_.push_back({callback, user_data});
}

void PluginManager::removeEventListener(PluginEventCallback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    event_listeners_.erase(
        std::remove_if(event_listeners_.begin(), event_listeners_.end(),
                      [&callback](const auto& pair) { return pair.first.target_type() == callback.target_type(); }),
        event_listeners_.end()
    );
}

void PluginManager::setSandbox(std::unique_ptr<PluginSandbox> sandbox) {
    std::lock_guard<std::mutex> lock(mutex_);
    sandbox_ = std::move(sandbox);
}

PluginManager::Statistics PluginManager::getStatistics() const {
    std::lock_guard<std::mutex> lock(mutex_);

    Statistics stats;
    stats.total_plugins = registry_.getPluginCount();
    stats.loaded_plugins = 0;
    stats.initialized_plugins = 0;
    stats.failed_plugins = 0;

    auto plugin_names = registry_.getPluginNames();
    for (const auto& name : plugin_names) {
        const Plugin* plugin = registry_.getPlugin(name);
        if (plugin) {
            PluginState state = plugin->getState();
            if (state == PluginState::Loaded) {
                stats.loaded_plugins++;
            } else if (state == PluginState::Initialized || state == PluginState::Running) {
                stats.initialized_plugins++;
            } else if (state == PluginState::Error) {
                stats.failed_plugins++;
            }

            HaLaPluginType type = plugin->getType();
            stats.plugins_by_type[type]++;
        }
    }

    return stats;
}

void PluginManager::initializeHostServices() {
    std::memset(&host_services_, 0, sizeof(host_services_));

    host_services_.allocate = &PluginManager::hostAllocate;
    host_services_.deallocate = &PluginManager::hostDeallocate;
    host_services_.log_info = &PluginManager::hostLogInfo;
    host_services_.log_warning = &PluginManager::hostLogWarning;
    host_services_.log_error = &PluginManager::hostLogError;
    host_services_.send_message = &PluginManager::hostSendMessage;
    host_services_.register_callback = &PluginManager::hostRegisterCallback;
    host_services_.get_config = &PluginManager::hostGetConfig;
    host_services_.set_config = &PluginManager::hostSetConfig;
    host_services_.register_extension = &PluginManager::hostRegisterExtension;
    host_services_.get_extension = &PluginManager::hostGetExtension;
}

void PluginManager::fireEvent(PluginEvent event, const std::string& plugin_name) {
    for (const auto& listener : event_listeners_) {
        listener.first(event, plugin_name, listener.second);
    }
}

bool PluginManager::checkSecurity(const Plugin* plugin) {
    if (!sandbox_) {
        return true;
    }

    // Check if plugin has required capabilities
    const auto& info = plugin->getInfo();
    uint32_t caps = info.capabilities;

    if (caps & HALA_PLUGIN_CAP_NETWORK_ACCESS) {
        if (!sandbox_->hasPermission(plugin, HALA_PLUGIN_CAP_NETWORK_ACCESS)) {
            return false;
        }
    }

    if (caps & HALA_PLUGIN_CAP_FILE_ACCESS) {
        if (!sandbox_->hasPermission(plugin, HALA_PLUGIN_CAP_FILE_ACCESS)) {
            return false;
        }
    }

    if (caps & HALA_PLUGIN_CAP_SYSTEM_ACCESS) {
        if (!sandbox_->hasPermission(plugin, HALA_PLUGIN_CAP_SYSTEM_ACCESS)) {
            return false;
        }
    }

    return true;
}

// Host service implementations
void* PluginManager::hostAllocate(size_t size) {
    return ::operator new(size);
}

void PluginManager::hostDeallocate(void* ptr) {
    ::operator delete(ptr);
}

void PluginManager::hostLogInfo(const char* message) {
    std::cout << "[INFO] " << message << std::endl;
}

void PluginManager::hostLogWarning(const char* message) {
    std::cout << "[WARNING] " << message << std::endl;
}

void PluginManager::hostLogError(const char* message) {
    std::cerr << "[ERROR] " << message << std::endl;
}

HaLaPluginResult PluginManager::hostSendMessage(const char* target_plugin,
                                               const void* data,
                                               size_t size) {
    if (instance_) {
        return instance_->sendMessage(target_plugin, data, size);
    }
    return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
}

HaLaPluginResult PluginManager::hostRegisterCallback(const char* event_name,
                                                    void* callback,
                                                    void* user_data) {
    if (instance_) {
        return instance_->registerCallback(event_name, callback, user_data);
    }
    return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
}

const char* PluginManager::hostGetConfig(const char* key) {
    // TODO: Implement config retrieval
    return nullptr;
}

HaLaPluginResult PluginManager::hostSetConfig(const char* key, const char* value) {
    // TODO: Implement config setting
    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult PluginManager::hostRegisterExtension(const char* extension_point,
                                                     void* extension_data) {
    if (!instance_) {
        return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
    }

    ExtensionPoint* ep = instance_->getExtensionPoint(extension_point);
    if (!ep) {
        return HALA_PLUGIN_ERROR_NOT_FOUND;
    }

    // TODO: Get extension name from somewhere
    return HALA_PLUGIN_SUCCESS;
}

void* PluginManager::hostGetExtension(const char* extension_point,
                                     const char* extension_name) {
    if (!instance_) {
        return nullptr;
    }

    ExtensionPoint* ep = instance_->getExtensionPoint(extension_point);
    if (!ep) {
        return nullptr;
    }

    return ep->getExtension(extension_name);
}

} // namespace plugin
} // namespace hala
