#include "test_framework.h"

#include "hola/app/plugin_catalog.h"
#include "hola/core/path_utils.h"
#include "hola/security/permissions.h"

#include <filesystem>
#include <fstream>
#include <string>

using namespace hola;
using namespace hola::app;
using namespace hola::security;

namespace {

namespace fs = std::filesystem;

fs::path make_temp_root(std::string_view name) {
    const fs::path root = fs::temp_directory_path() / std::string(name);
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);
    return root;
}

void write_binary_stub(const fs::path& path) {
    std::ofstream file(path, std::ios::binary);
    file << "hola-plugin";
}

PluginManifest build_manifest(std::string id,
                              std::string name,
                              std::string library,
                              bool enabled = true) {
    PluginManifest manifest;
    manifest.plugin_id = std::move(id);
    manifest.name = std::move(name);
    manifest.library_path = std::move(library);
    manifest.version = SemanticVersion(1, 0, 0);
    manifest.api_version = SemanticVersion(1, 0, 0);
    manifest.enabled = enabled;
    return manifest;
}

SecurityContext& create_plugin_context(const std::string& name, const fs::path& root) {
    auto& context = SecurityManager::instance().create_context(
        name,
        Permission::FileRead | Permission::PluginLoad | Permission::SystemInfo);
    context.add_allowed_path(path::normalize(root.string()));
    return context;
}

void cleanup_context_and_root(const std::string& name, const fs::path& root) {
    SecurityManager::instance().remove_context(name);
    std::error_code ec;
    fs::remove_all(root, ec);
}

} // namespace

TEST(plugin_catalog_manifest_roundtrip) {
    const fs::path root = make_temp_root("hola_plugin_catalog_roundtrip");
    const fs::path manifest_path = root / "echo.hola.plugin.json";

    PluginManifest manifest = build_manifest("hola.echo", "Echo", "echo.dll");
    manifest.vendor = "HoLa";
    manifest.description = "roundtrip";
    manifest.capabilities = {"render", "inspect"};
    manifest.dependencies.push_back(PluginDependency{
        .plugin_id = "hola.core",
        .minimum_version = SemanticVersion(1, 0, 0),
        .optional = false,
    });

    auto save_result = PluginCatalog::save_manifest(manifest_path.string(), manifest);
    ASSERT_TRUE(save_result.ok());

    auto load_result = PluginCatalog::load_manifest(manifest_path.string());
    ASSERT_TRUE(load_result.ok());
    ASSERT_EQ(load_result.value().plugin_id, std::string("hola.echo"));
    ASSERT_EQ(load_result.value().name, std::string("Echo"));
    ASSERT_EQ(load_result.value().library_path, std::string("echo.dll"));
    ASSERT_EQ(static_cast<i32>(load_result.value().capabilities.size()), 2);
    ASSERT_EQ(static_cast<i32>(load_result.value().dependencies.size()), 1);

    cleanup_context_and_root("unused", root);
    return true;
}

TEST(plugin_catalog_scan_orders_dependencies_and_keeps_disabled_entries) {
    const fs::path root = make_temp_root("hola_plugin_catalog_order");
    const std::string context_name = "plugin_catalog_order_context";
    create_plugin_context(context_name, root);

    write_binary_stub(root / "base.dll");
    write_binary_stub(root / "consumer.dll");
    write_binary_stub(root / "disabled.dll");

    auto base_manifest = build_manifest("hola.base", "Base", "base.dll");
    auto consumer_manifest = build_manifest("hola.consumer", "Consumer", "consumer.dll");
    consumer_manifest.dependencies.push_back(PluginDependency{
        .plugin_id = "hola.base",
        .minimum_version = SemanticVersion(1, 0, 0),
        .optional = false,
    });
    auto disabled_manifest = build_manifest("hola.disabled", "Disabled", "disabled.dll", false);

    ASSERT_TRUE(PluginCatalog::save_manifest((root / "base.hola.plugin.json").string(),
                                             base_manifest)
                    .ok());
    ASSERT_TRUE(PluginCatalog::save_manifest((root / "consumer.hola.plugin.json").string(),
                                             consumer_manifest)
                    .ok());
    ASSERT_TRUE(PluginCatalog::save_manifest((root / "disabled.hola.plugin.json").string(),
                                             disabled_manifest)
                    .ok());

    PluginCatalog catalog;
    PluginCatalogScanOptions options;
    options.roots = {path::normalize(root.string())};
    options.security_context_name = context_name;

    auto scan_result = catalog.scan(options);
    ASSERT_TRUE(scan_result.ok());

    const auto stats = catalog.summary();
    ASSERT_EQ(stats.total_entries, 3);
    ASSERT_EQ(stats.ready_entries, 2);
    ASSERT_EQ(stats.disabled_entries, 1);
    ASSERT_EQ(stats.invalid_entries, 0);
    ASSERT_EQ(static_cast<i32>(catalog.load_order().size()), 2);
    ASSERT_EQ(catalog.load_order()[0], std::string("hola.base"));
    ASSERT_EQ(catalog.load_order()[1], std::string("hola.consumer"));

    const auto* base_entry = catalog.find("hola.base");
    ASSERT_TRUE(base_entry != nullptr);
    ASSERT_EQ(base_entry->state, PluginCatalogState::Ready);

    const auto* disabled_entry = catalog.find("hola.disabled");
    ASSERT_TRUE(disabled_entry != nullptr);
    ASSERT_EQ(disabled_entry->state, PluginCatalogState::Disabled);

    cleanup_context_and_root(context_name, root);
    return true;
}

TEST(plugin_catalog_blocks_missing_dependencies) {
    const fs::path root = make_temp_root("hola_plugin_catalog_missing_dep");
    const std::string context_name = "plugin_catalog_missing_dep_context";
    create_plugin_context(context_name, root);

    write_binary_stub(root / "orphan.dll");
    auto orphan_manifest = build_manifest("hola.orphan", "Orphan", "orphan.dll");
    orphan_manifest.dependencies.push_back(PluginDependency{
        .plugin_id = "hola.missing",
        .minimum_version = SemanticVersion(1, 0, 0),
        .optional = false,
    });
    ASSERT_TRUE(PluginCatalog::save_manifest((root / "orphan.hola.plugin.json").string(),
                                             orphan_manifest)
                    .ok());

    PluginCatalog catalog;
    PluginCatalogScanOptions options;
    options.roots = {path::normalize(root.string())};
    options.security_context_name = context_name;
    ASSERT_TRUE(catalog.scan(options).ok());

    const auto* orphan_entry = catalog.find("hola.orphan");
    ASSERT_TRUE(orphan_entry != nullptr);
    ASSERT_EQ(orphan_entry->state, PluginCatalogState::DependencyRejected);
    ASSERT_EQ(static_cast<i32>(catalog.load_order().size()), 0);

    cleanup_context_and_root(context_name, root);
    return true;
}

TEST(plugin_catalog_requires_signature_when_requested) {
    const fs::path root = make_temp_root("hola_plugin_catalog_signature");
    const std::string context_name = "plugin_catalog_signature_context";
    create_plugin_context(context_name, root);

    write_binary_stub(root / "signed.dll");
    auto manifest = build_manifest("hola.signature", "Signature", "signed.dll");
    ASSERT_TRUE(PluginCatalog::save_manifest((root / "signed.hola.plugin.json").string(), manifest)
                    .ok());

    PluginCatalog catalog;
    PluginCatalogScanOptions options;
    options.roots = {path::normalize(root.string())};
    options.security_context_name = context_name;
    options.require_signature = true;
    ASSERT_TRUE(catalog.scan(options).ok());

    const auto* entry = catalog.find("hola.signature");
    ASSERT_TRUE(entry != nullptr);
    ASSERT_EQ(entry->state, PluginCatalogState::SignatureRejected);
    ASSERT_EQ(static_cast<i32>(catalog.load_order().size()), 0);

    cleanup_context_and_root(context_name, root);
    return true;
}
