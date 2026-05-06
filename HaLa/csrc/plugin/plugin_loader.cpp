#include "plugin_loader.h"
#include <algorithm>
#include <sstream>
#include <queue>
#include <set>

#ifdef _WIN32
#include <windows.h>
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <dlfcn.h>
#include <dirent.h>
#include <sys/stat.h>
#include <filesystem>
namespace fs = std::filesystem;
#endif

namespace hala {
namespace plugin {

// Platform-specific plugin handle implementations
#ifdef _WIN32
class WindowsPluginHandle : public PluginHandle {
public:
    WindowsPluginHandle(HMODULE handle, const std::string& path)
        : handle_(handle), path_(path) {}

    ~WindowsPluginHandle() override {
        if (handle_) {
            FreeLibrary(handle_);
        }
    }

    void* getSymbol(const char* name) override {
        return reinterpret_cast<void*>(GetProcAddress(handle_, name));
    }

    const std::string& getPath() const override {
        return path_;
    }

private:
    HMODULE handle_;
    std::string path_;
};

class WindowsPluginLoader : public PluginLoader {
public:
    std::unique_ptr<PluginHandle> load(const std::string& path) override {
        HMODULE handle = LoadLibraryA(path.c_str());
        if (!handle) {
            last_error_ = "Failed to load library: " + std::to_string(GetLastError());
            return nullptr;
        }
        return std::make_unique<WindowsPluginHandle>(handle, path);
    }

    void unload(PluginHandle* handle) override {
        delete handle;
    }

    std::string getLastError() const override {
        return last_error_;
    }

private:
    std::string last_error_;
};
#else
class UnixPluginHandle : public PluginHandle {
public:
    UnixPluginHandle(void* handle, const std::string& path)
        : handle_(handle), path_(path) {}

    ~UnixPluginHandle() override {
        if (handle_) {
            dlclose(handle_);
        }
    }

    void* getSymbol(const char* name) override {
        return dlsym(handle_, name);
    }

    const std::string& getPath() const override {
        return path_;
    }

private:
    void* handle_;
    std::string path_;
};

class UnixPluginLoader : public PluginLoader {
public:
    std::unique_ptr<PluginHandle> load(const std::string& path) override {
        void* handle = dlopen(path.c_str(), RTLD_LAZY | RTLD_LOCAL);
        if (!handle) {
            last_error_ = std::string("Failed to load library: ") + dlerror();
            return nullptr;
        }
        return std::make_unique<UnixPluginHandle>(handle, path);
    }

    void unload(PluginHandle* handle) override {
        delete handle;
    }

    std::string getLastError() const override {
        return last_error_;
    }

private:
    std::string last_error_;
};
#endif

// PluginLoader implementation
std::unique_ptr<PluginLoader> PluginLoader::create() {
#ifdef _WIN32
    return std::make_unique<WindowsPluginLoader>();
#else
    return std::make_unique<UnixPluginLoader>();
#endif
}

// Plugin implementation
Plugin::Plugin(std::unique_ptr<PluginHandle> handle, const HaLaPluginInterface* interface)
    : handle_(std::move(handle))
    , interface_(interface)
    , state_(PluginState::Loaded)
{
    name_ = interface_->info.name;
    context_.plugin_data = nullptr;
    context_.host = nullptr;
}

Plugin::~Plugin() {
    if (state_ == PluginState::Initialized || state_ == PluginState::Running) {
        shutdown();
    }
}

HaLaPluginResult Plugin::initialize(const HaLaPluginHost* host) {
    if (state_ != PluginState::Loaded) {
        return HALA_PLUGIN_ERROR_INVALID_PARAM;
    }

    context_.host = host;

    if (interface_->init) {
        HaLaPluginResult result = interface_->init(&context_);
        if (result == HALA_PLUGIN_SUCCESS) {
            state_ = PluginState::Initialized;
        } else {
            state_ = PluginState::Error;
        }
        return result;
    }

    state_ = PluginState::Initialized;
    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult Plugin::shutdown() {
    if (state_ != PluginState::Initialized && state_ != PluginState::Running) {
        return HALA_PLUGIN_ERROR_NOT_INITIALIZED;
    }

    if (interface_->shutdown) {
        HaLaPluginResult result = interface_->shutdown(&context_);
        state_ = PluginState::Loaded;
        return result;
    }

    state_ = PluginState::Loaded;
    return HALA_PLUGIN_SUCCESS;
}

HaLaPluginResult Plugin::configure(const std::string& key, const std::string& value) {
    if (interface_->configure) {
        return interface_->configure(&context_, key.c_str(), value.c_str());
    }
    return HALA_PLUGIN_SUCCESS;
}

std::vector<std::string> Plugin::getDependencies() const {
    std::vector<std::string> deps;
    for (size_t i = 0; i < interface_->info.dependency_count; ++i) {
        deps.push_back(interface_->info.dependencies[i].name);
    }
    return deps;
}

bool Plugin::hasDependency(const std::string& name) const {
    for (size_t i = 0; i < interface_->info.dependency_count; ++i) {
        if (interface_->info.dependencies[i].name == name) {
            return true;
        }
    }
    return false;
}

// PluginDiscovery implementation
std::vector<std::string> PluginDiscovery::scanDirectory(const std::string& path, bool recursive) {
    std::vector<std::string> plugins;

    try {
        if (recursive) {
            for (const auto& entry : fs::recursive_directory_iterator(path)) {
                if (entry.is_regular_file() && isPluginFile(entry.path().string())) {
                    plugins.push_back(entry.path().string());
                }
            }
        } else {
            for (const auto& entry : fs::directory_iterator(path)) {
                if (entry.is_regular_file() && isPluginFile(entry.path().string())) {
                    plugins.push_back(entry.path().string());
                }
            }
        }
    } catch (const std::exception&) {
        // Directory doesn't exist or can't be read
    }

    return plugins;
}

bool PluginDiscovery::isPluginFile(const std::string& path) {
    return matchesPattern(path);
}

std::string PluginDiscovery::getPluginExtension() {
#ifdef _WIN32
    return ".dll";
#elif defined(__APPLE__)
    return ".dylib";
#else
    return ".so";
#endif
}

bool PluginDiscovery::matchesPattern(const std::string& filename) {
    std::string ext = getPluginExtension();
    if (filename.length() < ext.length()) {
        return false;
    }
    return filename.compare(filename.length() - ext.length(), ext.length(), ext) == 0;
}

// PluginRegistry implementation
bool PluginRegistry::registerPlugin(std::unique_ptr<Plugin> plugin) {
    if (!plugin) {
        return false;
    }

    std::string name = plugin->getName();
    if (hasPlugin(name)) {
        return false;
    }

    plugins_[name] = std::move(plugin);
    return true;
}

bool PluginRegistry::unregisterPlugin(const std::string& name) {
    auto it = plugins_.find(name);
    if (it == plugins_.end()) {
        return false;
    }

    plugins_.erase(it);
    return true;
}

Plugin* PluginRegistry::getPlugin(const std::string& name) {
    auto it = plugins_.find(name);
    return (it != plugins_.end()) ? it->second.get() : nullptr;
}

const Plugin* PluginRegistry::getPlugin(const std::string& name) const {
    auto it = plugins_.find(name);
    return (it != plugins_.end()) ? it->second.get() : nullptr;
}

std::vector<Plugin*> PluginRegistry::getPluginsByType(HaLaPluginType type) {
    std::vector<Plugin*> result;
    for (auto& pair : plugins_) {
        if (pair.second->getType() == type) {
            result.push_back(pair.second.get());
        }
    }
    return result;
}

std::vector<std::string> PluginRegistry::getPluginNames() const {
    std::vector<std::string> names;
    for (const auto& pair : plugins_) {
        names.push_back(pair.first);
    }
    return names;
}

bool PluginRegistry::hasPlugin(const std::string& name) const {
    return plugins_.find(name) != plugins_.end();
}

void PluginRegistry::clear() {
    plugins_.clear();
}

// DependencyResolver implementation
bool DependencyResolver::checkDependencies(const Plugin* plugin, std::vector<std::string>& missing) {
    missing.clear();

    const auto& info = plugin->getInfo();
    for (size_t i = 0; i < info.dependency_count; ++i) {
        const auto& dep = info.dependencies[i];

        const Plugin* dep_plugin = registry_->getPlugin(dep.name);
        if (!dep_plugin) {
            if (dep.required) {
                missing.push_back(dep.name);
            }
            continue;
        }

        // Check version compatibility
        if (!VersionChecker::isCompatible(dep_plugin->getVersion(),
                                         dep.min_version,
                                         dep.max_version)) {
            missing.push_back(std::string(dep.name) + " (version mismatch)");
        }
    }

    return missing.empty();
}

std::vector<std::string> DependencyResolver::resolveLoadOrder(const std::vector<std::string>& plugin_names) {
    std::vector<std::string> sorted;
    if (!topologicalSort(plugin_names, sorted)) {
        return {};
    }
    return sorted;
}

bool DependencyResolver::hasCircularDependency(const std::vector<std::string>& plugin_names) {
    std::vector<std::string> sorted;
    return !topologicalSort(plugin_names, sorted);
}

void DependencyResolver::buildDependencyGraph(const std::vector<std::string>& plugins,
                                             std::map<std::string, std::vector<std::string>>& graph) {
    for (const auto& name : plugins) {
        const Plugin* plugin = registry_->getPlugin(name);
        if (plugin) {
            graph[name] = plugin->getDependencies();
        }
    }
}

bool DependencyResolver::topologicalSort(const std::vector<std::string>& plugins,
                                        std::vector<std::string>& sorted) {
    std::map<std::string, std::vector<std::string>> graph;
    buildDependencyGraph(plugins, graph);

    std::map<std::string, int> in_degree;
    for (const auto& name : plugins) {
        in_degree[name] = 0;
    }

    for (const auto& pair : graph) {
        for (const auto& dep : pair.second) {
            if (in_degree.find(dep) != in_degree.end()) {
                in_degree[dep]++;
            }
        }
    }

    std::queue<std::string> queue;
    for (const auto& pair : in_degree) {
        if (pair.second == 0) {
            queue.push(pair.first);
        }
    }

    while (!queue.empty()) {
        std::string current = queue.front();
        queue.pop();
        sorted.push_back(current);

        for (const auto& dep : graph[current]) {
            if (in_degree.find(dep) != in_degree.end()) {
                in_degree[dep]--;
                if (in_degree[dep] == 0) {
                    queue.push(dep);
                }
            }
        }
    }

    return sorted.size() == plugins.size();
}

// VersionChecker implementation
bool VersionChecker::isCompatible(const HaLaVersion& version,
                                 const HaLaVersion& min_version,
                                 const HaLaVersion& max_version) {
    return compare(version, min_version) >= 0 && compare(version, max_version) <= 0;
}

int VersionChecker::compare(const HaLaVersion& v1, const HaLaVersion& v2) {
    if (v1.major != v2.major) return v1.major - v2.major;
    if (v1.minor != v2.minor) return v1.minor - v2.minor;
    return v1.patch - v2.patch;
}

std::string VersionChecker::toString(const HaLaVersion& version) {
    std::ostringstream oss;
    oss << version.major << "." << version.minor << "." << version.patch;
    return oss.str();
}

bool VersionChecker::fromString(const std::string& str, HaLaVersion& version) {
    std::istringstream iss(str);
    char dot;
    if (!(iss >> version.major >> dot >> version.minor >> dot >> version.patch)) {
        return false;
    }
    return dot == '.';
}

} // namespace plugin
} // namespace hala
