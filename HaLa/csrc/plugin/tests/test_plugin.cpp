#include "../plugin_loader.h"
#include "../plugin_manager.h"
#include <cassert>
#include <iostream>

using namespace hala::plugin;

void test_version_checker() {
    std::cout << "Testing VersionChecker...\n";

    HaLaVersion v1 = {1, 0, 0};
    HaLaVersion v2 = {1, 0, 1};
    HaLaVersion v3 = {1, 1, 0};
    HaLaVersion v4 = {2, 0, 0};

    assert(VersionChecker::compare(v1, v1) == 0);
    assert(VersionChecker::compare(v1, v2) < 0);
    assert(VersionChecker::compare(v2, v1) > 0);
    assert(VersionChecker::compare(v1, v3) < 0);
    assert(VersionChecker::compare(v1, v4) < 0);

    HaLaVersion min = {1, 0, 0};
    HaLaVersion max = {2, 0, 0};
    assert(VersionChecker::isCompatible(v1, min, max));
    assert(VersionChecker::isCompatible(v2, min, max));
    assert(VersionChecker::isCompatible(v3, min, max));
    assert(VersionChecker::isCompatible(v4, min, max));

    std::string version_str = VersionChecker::toString(v1);
    assert(version_str == "1.0.0");

    HaLaVersion parsed;
    assert(VersionChecker::fromString("1.2.3", parsed));
    assert(parsed.major == 1 && parsed.minor == 2 && parsed.patch == 3);

    std::cout << "  VersionChecker tests passed!\n";
}

void test_plugin_discovery() {
    std::cout << "Testing PluginDiscovery...\n";

    PluginDiscovery discovery;

    std::string ext = PluginDiscovery::getPluginExtension();
#ifdef _WIN32
    assert(ext == ".dll");
#elif defined(__APPLE__)
    assert(ext == ".dylib");
#else
    assert(ext == ".so");
#endif

    std::cout << "  Plugin extension: " << ext << "\n";
    std::cout << "  PluginDiscovery tests passed!\n";
}

void test_plugin_registry() {
    std::cout << "Testing PluginRegistry...\n";

    PluginRegistry registry;

    assert(registry.getPluginCount() == 0);
    assert(!registry.hasPlugin("test"));
    assert(registry.getPlugin("test") == nullptr);

    std::cout << "  PluginRegistry tests passed!\n";
}

void test_plugin_manager() {
    std::cout << "Testing PluginManager...\n";

    PluginManagerConfig config;
    config.plugin_paths = {"./plugins"};
    config.auto_discover = true;
    config.auto_resolve_dependencies = true;

    PluginManager manager(config);

    assert(manager.getPluginCount() == 0);
    assert(!manager.hasPlugin("test"));

    auto stats = manager.getStatistics();
    assert(stats.total_plugins == 0);
    assert(stats.loaded_plugins == 0);
    assert(stats.initialized_plugins == 0);
    assert(stats.failed_plugins == 0);

    std::cout << "  PluginManager tests passed!\n";
}

void test_extension_points() {
    std::cout << "Testing ExtensionPoints...\n";

    auto ext_point = std::make_unique<TypedExtensionPoint<int>>("test");

    int value1 = 42;
    int value2 = 100;

    assert(ext_point->registerExtension("ext1", &value1));
    assert(ext_point->registerExtension("ext2", &value2));
    assert(!ext_point->registerExtension("ext1", &value1)); // Duplicate

    assert(ext_point->getExtension("ext1") == &value1);
    assert(ext_point->getExtension("ext2") == &value2);
    assert(ext_point->getExtension("ext3") == nullptr);

    auto names = ext_point->getExtensionNames();
    assert(names.size() == 2);

    assert(ext_point->unregisterExtension("ext1"));
    assert(!ext_point->unregisterExtension("ext1")); // Already removed

    std::cout << "  ExtensionPoints tests passed!\n";
}

void test_sandbox() {
    std::cout << "Testing PluginSandbox...\n";

    DefaultPluginSandbox sandbox(false);

    sandbox.grantPermission("test_plugin", HALA_PLUGIN_CAP_NETWORK_ACCESS);
    sandbox.grantPermission("test_plugin", HALA_PLUGIN_CAP_FILE_ACCESS);

    // Note: We can't test hasPermission without a real Plugin object
    // This is a basic test of the interface

    sandbox.revokePermission("test_plugin", HALA_PLUGIN_CAP_NETWORK_ACCESS);

    std::cout << "  PluginSandbox tests passed!\n";
}

int main() {
    std::cout << "Running HaLa Plugin System Tests\n";
    std::cout << "=================================\n\n";

    try {
        test_version_checker();
        test_plugin_discovery();
        test_plugin_registry();
        test_plugin_manager();
        test_extension_points();
        test_sandbox();

        std::cout << "\nAll tests passed!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << "\n";
        return 1;
    }
}
