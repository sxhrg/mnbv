#include "../plugin_manager.h"
#include "../plugin_extensions.h"
#include <iostream>
#include <memory>

using namespace hala::plugin;

int main(int argc, char** argv) {
    std::cout << "HaLa Plugin System Example\n";
    std::cout << "==========================\n\n";

    // Create plugin manager
    PluginManagerConfig config;
    config.plugin_paths = {"./plugins"};
    config.auto_discover = true;
    config.auto_resolve_dependencies = true;
    config.allow_unsafe_plugins = false;

    PluginManager manager(config);

    // Register extension points
    auto algo_ext = std::make_unique<TypedExtensionPoint<AlgorithmExtension>>(
        ExtensionPoints::ALGORITHM
    );
    manager.registerExtensionPoint(std::move(algo_ext));

    auto data_ext = std::make_unique<TypedExtensionPoint<DataFormatExtension>>(
        ExtensionPoints::DATA_FORMAT
    );
    manager.registerExtensionPoint(std::move(data_ext));

    auto viz_ext = std::make_unique<TypedExtensionPoint<VisualizationExtension>>(
        ExtensionPoints::VISUALIZATION
    );
    manager.registerExtensionPoint(std::move(viz_ext));

    // Add event listener
    manager.addEventListener([](PluginEvent event, const std::string& plugin_name, void* user_data) {
        const char* event_name = "Unknown";
        switch (event) {
            case PluginEvent::BeforeLoad: event_name = "BeforeLoad"; break;
            case PluginEvent::AfterLoad: event_name = "AfterLoad"; break;
            case PluginEvent::BeforeUnload: event_name = "BeforeUnload"; break;
            case PluginEvent::AfterUnload: event_name = "AfterUnload"; break;
            case PluginEvent::BeforeInit: event_name = "BeforeInit"; break;
            case PluginEvent::AfterInit: event_name = "AfterInit"; break;
            case PluginEvent::BeforeShutdown: event_name = "BeforeShutdown"; break;
            case PluginEvent::AfterShutdown: event_name = "AfterShutdown"; break;
            case PluginEvent::Error: event_name = "Error"; break;
        }
        std::cout << "[Event] " << event_name << ": " << plugin_name << "\n";
    });

    // Load plugin
    std::string plugin_path;
    if (argc > 1) {
        plugin_path = argv[1];
    } else {
#ifdef _WIN32
        plugin_path = "./example_plugin.dll";
#elif defined(__APPLE__)
        plugin_path = "./libexample_plugin.dylib";
#else
        plugin_path = "./libexample_plugin.so";
#endif
    }

    std::cout << "Loading plugin: " << plugin_path << "\n\n";

    HaLaPluginResult result = manager.loadPlugin(plugin_path);
    if (result != HALA_PLUGIN_SUCCESS) {
        std::cerr << "Failed to load plugin: " << manager.getLastError() << "\n";
        return 1;
    }

    // Get plugin info
    auto plugin_names = manager.getPluginNames();
    if (plugin_names.empty()) {
        std::cerr << "No plugins loaded\n";
        return 1;
    }

    std::cout << "\nLoaded plugins:\n";
    for (const auto& name : plugin_names) {
        const Plugin* plugin = manager.getPlugin(name);
        if (plugin) {
            const auto& info = plugin->getInfo();
            std::cout << "  - " << info.name << " v"
                     << info.version.major << "."
                     << info.version.minor << "."
                     << info.version.patch << "\n";
            std::cout << "    Description: " << info.description << "\n";
            std::cout << "    Author: " << info.author << "\n";
            std::cout << "    License: " << info.license << "\n";
            std::cout << "    Type: " << static_cast<int>(info.type) << "\n";
        }
    }

    // Configure plugin
    std::cout << "\nConfiguring plugin...\n";
    result = manager.configurePlugin(plugin_names[0], "config_value", "test_value");
    if (result != HALA_PLUGIN_SUCCESS) {
        std::cerr << "Failed to configure plugin\n";
    }

    // Get statistics
    std::cout << "\nPlugin Statistics:\n";
    auto stats = manager.getStatistics();
    std::cout << "  Total plugins: " << stats.total_plugins << "\n";
    std::cout << "  Loaded plugins: " << stats.loaded_plugins << "\n";
    std::cout << "  Initialized plugins: " << stats.initialized_plugins << "\n";
    std::cout << "  Failed plugins: " << stats.failed_plugins << "\n";

    // Discover plugins in directory
    std::cout << "\nDiscovering plugins in ./plugins...\n";
    auto discovered = manager.discoverPlugins("./plugins", false);
    std::cout << "Found " << discovered.size() << " plugin(s)\n";
    for (const auto& path : discovered) {
        std::cout << "  - " << path << "\n";
    }

    // Unload plugin
    std::cout << "\nUnloading plugin...\n";
    result = manager.unloadPlugin(plugin_names[0]);
    if (result != HALA_PLUGIN_SUCCESS) {
        std::cerr << "Failed to unload plugin\n";
    }

    std::cout << "\nExample completed successfully!\n";
    return 0;
}
