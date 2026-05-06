/**
 * test_shell_offline_distribution.cpp - Direction 01 offline delivery tests
 */

#include "hala_test.h"
#include "hala_shell.h"

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace hala::shell;

namespace {

constexpr const char* kInstalledPackageSmokePath =
    "ops/scripts/run_phase1_installed_package_smoke.ps1";
constexpr const char* kWindowsLoaderProbePath =
    "ops/scripts/run_phase1_windows_loader_probe.ps1";
constexpr const char* kPackagingEvidencePath =
    "docs/phase1/windows_loader_packaging_evidence.md";
constexpr const char* kUnitsDistributionManifestPath =
    "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json";
constexpr const char* kUnitsBundleManifestPath =
    "rsrc/hala-numeric/distribution/units_offline_delivery_bundle.json";

std::string read_file_text(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

DeliveryArtifactRecord make_artifact(
    DeliveryArtifactKind kind,
    const char* artifact_id,
    const char* logical_asset,
    const char* source_path)
{
    DeliveryArtifactRecord artifact;
    artifact.artifact_id = artifact_id;
    artifact.kind = kind;
    artifact.logical_asset = logical_asset;
    artifact.source_path = source_path;
    artifact.version_tag = "freeze.1";
    artifact.checksum = "sha256:test";
    artifact.size_bytes = 1024u;
    artifact.required = true;
    return artifact;
}

OfflineDistributionPackage make_package(const char* package_id, const char* entry_id) {
    OfflineDistributionPackage package;
    package.package_id = package_id;
    package.entry_id = entry_id;
    package.channel = "enterprise_offline";
    package.version_line = "2026.03";
    package.help_bundle_id = "help_bundle.direction01.offline_delivery";
    package.artifact_ids = {
        "installer_image.core",
        "component_inventory.core",
        "driver_check_result.core",
        "incremental_patch.core",
        "rollback_image.core",
        "offline_package_index.core",
    };
    package.public_sample_ids = {
        "offline_delivery_teaching_sample",
        "offline_delivery_enterprise_replay_sample",
    };
    return package;
}

void register_delivery_surfaces(RouteRegistry& routes, const char* entry_id) {
    ASSERT_EQ(
        routes.register_route(
            "delivery.route.offline",
            entry_id,
            "delivery.offline_distribution",
            "delivery/offline_distribution_manifest.json",
            "hala.offline_manifest",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        routes.register_route(
            "delivery.route.report",
            entry_id,
            "visualization.report_system",
            "report/offline_delivery_archive.json",
            "hala.report_archive",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        routes.register_route(
            "delivery.route.diagnostic",
            entry_id,
            "diagnostic_center",
            "diagnostic/offline_delivery_report.json",
            "hala.diagnostic_report",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        routes.register_route(
            "delivery.route.help",
            entry_id,
            "help.template_system",
            "help/offline_delivery_template_bundle.json",
            "hala.template_bundle",
            "freeze.1"),
        ShellStatus::Ok);
}

} // namespace

TEST(delivery_artifact_kind_aliases_roundtrip_to_canonical_names) {
    const auto installer = delivery_artifact_kind_from_string("installation_image");
    const auto component_inventory = delivery_artifact_kind_from_string("component_manifest");
    const auto driver_check = delivery_artifact_kind_from_string("driver_check_result");
    const auto incremental_patch = delivery_artifact_kind_from_string("delta_patch");
    const auto rollback = delivery_artifact_kind_from_string("rollback_image");
    const auto offline_index = delivery_artifact_kind_from_string("offline_distribution_index");

    ASSERT_TRUE(installer.has_value());
    ASSERT_TRUE(component_inventory.has_value());
    ASSERT_TRUE(driver_check.has_value());
    ASSERT_TRUE(incremental_patch.has_value());
    ASSERT_TRUE(rollback.has_value());
    ASSERT_TRUE(offline_index.has_value());

    ASSERT_TRUE(
        delivery_artifact_kind_canonical_name(*installer) ==
        StringView("installation_image"));
    ASSERT_TRUE(
        delivery_artifact_kind_canonical_name(*component_inventory) ==
        StringView("component_manifest"));
    ASSERT_TRUE(
        delivery_artifact_kind_canonical_name(*driver_check) ==
        StringView("driver_check_result"));
    ASSERT_TRUE(
        delivery_artifact_kind_canonical_name(*incremental_patch) ==
        StringView("incremental_patch"));
    ASSERT_TRUE(
        delivery_artifact_kind_canonical_name(*rollback) ==
        StringView("rollback_image"));
    ASSERT_TRUE(
        delivery_artifact_kind_canonical_name(*offline_index) ==
        StringView("offline_package_index"));
    ASSERT_FALSE(delivery_artifact_kind_from_string("missing_kind").has_value());

    PASS();
}

TEST(offline_distribution_registry_reports_ready_enterprise_delivery_when_full_inventory_exists) {
    OfflineDistributionRegistry registry;
    RouteRegistry routes;
    const char* entry_id = "workspace_entry.direction01.offline_delivery";

    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::InstallationImage,
            "installer_image.core",
            "delivery/installer_image.msi",
            kInstalledPackageSmokePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::ComponentManifest,
            "component_inventory.core",
            "delivery/component_inventory.json",
            kUnitsDistributionManifestPath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::DriverCheckResult,
            "driver_check_result.core",
            "delivery/driver_check_result.json",
            kWindowsLoaderProbePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::IncrementalPatch,
            "incremental_patch.core",
            "delivery/incremental_patch.msp",
            kPackagingEvidencePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::RollbackImage,
            "rollback_image.core",
            "delivery/rollback_image.zip",
            kPackagingEvidencePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::OfflinePackageIndex,
            "offline_package_index.core",
            "delivery/offline_package_index.json",
            kUnitsBundleManifestPath)),
        ShellStatus::Ok);

    ASSERT_EQ(
        registry.register_package(make_package("package.enterprise.full", entry_id)),
        ShellStatus::Ok);
    register_delivery_surfaces(routes, entry_id);

    const DeliveryReadinessReport report =
        registry.readiness_for_package("package.enterprise.full", &routes);

    ASSERT_EQ(report.artifact_count, 6u);
    ASSERT_EQ(report.required_artifact_kind_count, 6u);
    ASSERT_TRUE(report.has_required_artifacts);
    ASSERT_TRUE(report.has_existing_artifact_sources);
    ASSERT_TRUE(report.has_release_bus);
    ASSERT_TRUE(report.has_supporting_surface_set);
    ASSERT_TRUE(report.has_help_bundle);
    ASSERT_TRUE(report.ready_for_enterprise_delivery);
    ASSERT_EQ(report.missing_artifact_kinds.size(), 0u);
    ASSERT_EQ(report.missing_source_artifact_ids.size(), 0u);
    ASSERT_EQ(report.missing_surfaces.size(), 0u);
    ASSERT_TRUE(
        report.to_json().find("\"ready_for_enterprise_delivery\":true") != std::string::npos);

    PASS();
}

TEST(offline_distribution_registry_reports_missing_artifacts_and_support_surfaces) {
    OfflineDistributionRegistry registry;
    RouteRegistry routes;
    OfflineDistributionPackage package = make_package(
        "package.enterprise.partial",
        "workspace_entry.direction01.partial_delivery");

    package.help_bundle_id.clear();
    package.artifact_ids = {
        "installer_image.partial",
        "component_inventory.partial",
        "offline_package_index.partial",
        "rollback_image.missing",
    };

    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::InstallationImage,
            "installer_image.partial",
            "delivery/installer_image_partial.msi",
            kInstalledPackageSmokePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::ComponentManifest,
            "component_inventory.partial",
            "delivery/component_inventory_partial.json",
            kUnitsDistributionManifestPath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::OfflinePackageIndex,
            "offline_package_index.partial",
            "delivery/offline_package_index_partial.json",
            "rsrc/hala-numeric/distribution/missing_offline_package_index.json")),
        ShellStatus::Ok);

    ASSERT_EQ(registry.register_package(package), ShellStatus::Ok);
    ASSERT_EQ(
        routes.register_route(
            "delivery.route.partial.offline",
            package.entry_id.c_str(),
            "offline_distribution",
            "delivery/offline_distribution_partial.json",
            "hala.offline_manifest",
            "freeze.1"),
        ShellStatus::Ok);

    const DeliveryReadinessReport report =
        registry.readiness_for_package("package.enterprise.partial", &routes);

    ASSERT_FALSE(report.has_required_artifacts);
    ASSERT_FALSE(report.has_existing_artifact_sources);
    ASSERT_TRUE(report.has_release_bus);
    ASSERT_FALSE(report.has_supporting_surface_set);
    ASSERT_FALSE(report.has_help_bundle);
    ASSERT_FALSE(report.ready_for_enterprise_delivery);
    ASSERT_TRUE(report.missing_artifact_kinds.size() >= 3u);
    ASSERT_TRUE(report.missing_artifact_ids.size() >= 1u);
    ASSERT_TRUE(report.missing_source_artifact_ids.size() >= 1u);
    ASSERT_TRUE(report.missing_surfaces.size() >= 3u);
    ASSERT_TRUE(
        report.to_json().find("\"has_supporting_surface_set\":false") != std::string::npos);

    PASS();
}

TEST(offline_distribution_registry_rejects_duplicate_ids_and_duplicate_package_entries) {
    OfflineDistributionRegistry registry;
    OfflineDistributionPackage package = make_package(
        "package.enterprise.duplicate",
        "workspace_entry.direction01.duplicate_delivery");

    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::InstallationImage,
            "installer_image.duplicate",
            "delivery/installer_duplicate.msi",
            kInstalledPackageSmokePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_artifact(make_artifact(
            DeliveryArtifactKind::InstallationImage,
            "installer_image.duplicate",
            "delivery/installer_duplicate_retry.msi",
            kInstalledPackageSmokePath)),
        ShellStatus::Error);

    package.artifact_ids = {
        "installer_image.duplicate",
        "installer_image.duplicate",
    };
    ASSERT_EQ(registry.register_package(package), ShellStatus::InvalidState);

    package.artifact_ids = {"installer_image.duplicate"};
    ASSERT_EQ(registry.register_package(package), ShellStatus::Ok);
    ASSERT_EQ(registry.register_package(package), ShellStatus::Error);

    PASS();
}

TEST(offline_distribution_registry_registers_bundle_manifest_from_json_and_verifies_asset_sources) {
    OfflineDistributionRegistry registry;
    RouteRegistry routes;
    const auto bundle_path = std::filesystem::path(kUnitsBundleManifestPath);
    const std::string bundle_json = read_file_text(bundle_path);

    ASSERT_FALSE(bundle_json.empty());
    ASSERT_EQ(
        registry.register_bundle_from_json(
            bundle_json,
            bundle_path.generic_string()),
        ShellStatus::Ok);
    ASSERT_EQ(registry.package_count(), 1u);
    ASSERT_EQ(registry.artifact_count(), 6u);

    const auto package = registry.find_package("package.enterprise.units_bundle");
    ASSERT_TRUE(package.has_value());
    ASSERT_TRUE(package->entry_id == "workspace_entry.direction01.offline_delivery");
    ASSERT_EQ(package->artifact_ids.size(), 6u);

    const auto bundle_index = registry.find_artifact("units_offline_package_index");
    ASSERT_TRUE(bundle_index.has_value());
    ASSERT_TRUE(bundle_index->source_exists);
    ASSERT_TRUE(bundle_index->to_json().find("\"source_exists\":true") != std::string::npos);

    register_delivery_surfaces(routes, package->entry_id.c_str());
    const DeliveryReadinessReport report =
        registry.readiness_for_package("package.enterprise.units_bundle", &routes);

    ASSERT_TRUE(report.has_required_artifacts);
    ASSERT_TRUE(report.has_existing_artifact_sources);
    ASSERT_TRUE(report.has_release_bus);
    ASSERT_TRUE(report.has_supporting_surface_set);
    ASSERT_TRUE(report.has_help_bundle);
    ASSERT_TRUE(report.ready_for_enterprise_delivery);
    ASSERT_EQ(report.missing_artifact_ids.size(), 0u);
    ASSERT_EQ(report.missing_source_artifact_ids.size(), 0u);
    ASSERT_TRUE(
        report.to_json().find("\"has_existing_artifact_sources\":true") != std::string::npos);

    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_shell_offline_distribution");

    RUN_TEST(delivery_artifact_kind_aliases_roundtrip_to_canonical_names);
    RUN_TEST(offline_distribution_registry_reports_ready_enterprise_delivery_when_full_inventory_exists);
    RUN_TEST(offline_distribution_registry_reports_missing_artifacts_and_support_surfaces);
    RUN_TEST(offline_distribution_registry_rejects_duplicate_ids_and_duplicate_package_entries);
    RUN_TEST(offline_distribution_registry_registers_bundle_manifest_from_json_and_verifies_asset_sources);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
