/**
 * test_shell_delivery_registry.cpp - Direction 01 delivery registry tests
 */

#include "hala_test.h"
#include "hala_shell.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

using namespace hala::shell;

namespace {

std::filesystem::path resolve_repo_path(const std::filesystem::path& relative_path) {
    std::vector<std::filesystem::path> roots;
    roots.push_back(std::filesystem::current_path());

    std::filesystem::path cursor = std::filesystem::current_path();
    for (int depth = 0; depth < 8; ++depth) {
        cursor = cursor.parent_path();
        if (cursor.empty()) {
            break;
        }
        roots.push_back(cursor);
    }

    for (const auto& root : roots) {
        const auto candidate = root / relative_path;
        if (std::filesystem::exists(candidate)) {
            return candidate;
        }
    }

    return relative_path;
}

std::string read_file_text(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    return buffer.str();
}

} // namespace

TEST(delivery_registry_parses_offline_manifest_and_normalizes_routes) {
    DeliveryRegistry registry;
    const auto manifest_path = resolve_repo_path(
        "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json");
    const std::string manifest_json = read_file_text(manifest_path);

    ASSERT_FALSE(manifest_json.empty());
    ASSERT_EQ(
        registry.register_manifest_from_json(
            manifest_json,
            manifest_path.generic_string()),
        ShellStatus::Ok);
    ASSERT_EQ(registry.manifest_count(), 1u);

    const auto manifest = registry.find_manifest("distribution_manifest.units_foundation");
    ASSERT_TRUE(manifest.has_value());
    ASSERT_EQ(manifest->required_formal_objects.size(), 4u);
    ASSERT_EQ(manifest->public_sample_ids.size(), 2u);
    ASSERT_TRUE(manifest->has_surface(RouteSurface::DeliveryOfflineDistribution));
    ASSERT_TRUE(manifest->has_surface(RouteSurface::DesktopWorkspace));
    ASSERT_TRUE(manifest->has_surface(RouteSurface::TaskScheduler));

    const auto delivery_manifests =
        registry.manifests_for_surface(RouteSurface::DeliveryOfflineDistribution);
    ASSERT_EQ(delivery_manifests.size(), 1u);
    ASSERT_TRUE(
        delivery_manifests[0].delivery_routes[0].to_json().find("delivery.offline_distribution")
        != std::string::npos);

    PASS();
}

TEST(delivery_registry_rejects_duplicate_manifest_ids_and_unknown_surfaces) {
    DeliveryRegistry registry;
    const char* valid_manifest = R"json(
{
  "manifest_id": "distribution_manifest.valid",
  "required_formal_objects": ["obj_a"],
  "delivery_routes": {
    "publish_distribution": "hala://distribution/demo",
    "desktop_shell_workspace": "hala://desktop/demo"
  },
  "template_bundle_id": "template.demo",
  "public_sample_ids": ["sample.demo"],
  "summary": "valid manifest"
}
)json";
    const char* invalid_surface_manifest = R"json(
{
  "manifest_id": "distribution_manifest.invalid_surface",
  "required_formal_objects": ["obj_a"],
  "delivery_routes": {
    "surface_that_does_not_exist": "hala://distribution/demo"
  },
  "template_bundle_id": "template.demo",
  "public_sample_ids": ["sample.demo"],
  "summary": "invalid manifest"
}
)json";

    ASSERT_EQ(
        registry.register_manifest_from_json(valid_manifest, "memory://valid_manifest"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_manifest_from_json(valid_manifest, "memory://valid_manifest_duplicate"),
        ShellStatus::Error);
    ASSERT_EQ(
        registry.register_manifest_from_json(
            invalid_surface_manifest,
            "memory://invalid_surface_manifest"),
        ShellStatus::NotFound);

    PASS();
}

TEST(delivery_registry_reports_windows_packaging_evidence_and_release_guard) {
    DeliveryRegistry registry;
    const auto manifest_path = resolve_repo_path(
        "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json");
    const std::string manifest_json = read_file_text(manifest_path);
    const auto installed_smoke_path = resolve_repo_path(
        "ops/scripts/run_phase1_installed_package_smoke.ps1");
    const auto loader_probe_path = resolve_repo_path(
        "ops/scripts/run_phase1_windows_loader_probe.ps1");
    const auto regression_gate_path = resolve_repo_path(
        "ops/scripts/run_phase1_windows_regression_gate.ps1");
    const auto packaging_doc_path = resolve_repo_path(
        "docs/phase1/windows_loader_packaging_evidence.md");

    ASSERT_EQ(
        registry.register_manifest_from_json(
            manifest_json,
            manifest_path.generic_string()),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_evidence(
            "lane06_installed_package_smoke",
            DeliveryEvidenceKind::InstalledPackageSmokeScript,
            installed_smoke_path.generic_string()),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_evidence(
            "lane06_windows_loader_probe",
            DeliveryEvidenceKind::WindowsLoaderProbeScript,
            loader_probe_path.generic_string()),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_evidence(
            "lane06_windows_regression_gate",
            DeliveryEvidenceKind::WindowsRegressionGateScript,
            regression_gate_path.generic_string()),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_evidence(
            "lane06_packaging_evidence_document",
            DeliveryEvidenceKind::PackagingEvidenceDocument,
            packaging_doc_path.generic_string()),
        ShellStatus::Ok);

    const auto report = registry.coverage_report();
    ASSERT_EQ(report.manifest_count, 1u);
    ASSERT_EQ(report.evidence_count, 4u);
    ASSERT_TRUE(report.has_delivery_surface);
    ASSERT_TRUE(report.has_windows_installed_smoke);
    ASSERT_TRUE(report.has_windows_loader_probe);
    ASSERT_TRUE(report.has_windows_regression_gate);
    ASSERT_TRUE(report.has_packaging_evidence_document);
    ASSERT_TRUE(report.has_release_guard);
    ASSERT_EQ(report.missing_components.size(), 0u);
    ASSERT_TRUE(report.to_json().find("\"has_release_guard\":true") != std::string::npos);

    PASS();
}

TEST(delivery_registry_registers_delivery_guard_bundle_from_json_and_reports_release_guard) {
    DeliveryRegistry registry;
    const auto bundle_path = resolve_repo_path(
        "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json");
    const std::string bundle_json = read_file_text(bundle_path);

    ASSERT_FALSE(bundle_json.empty());
    ASSERT_EQ(registry.register_bundle_from_json(bundle_json), ShellStatus::Ok);

    const auto report = registry.coverage_report();
    ASSERT_EQ(report.manifest_count, 1u);
    ASSERT_EQ(report.evidence_count, 4u);
    ASSERT_EQ(report.manifest_ids.size(), 1u);
    ASSERT_EQ(report.evidence_ids.size(), 4u);
    ASSERT_TRUE(report.has_delivery_surface);
    ASSERT_TRUE(report.has_windows_installed_smoke);
    ASSERT_TRUE(report.has_windows_loader_probe);
    ASSERT_TRUE(report.has_windows_regression_gate);
    ASSERT_TRUE(report.has_packaging_evidence_document);
    ASSERT_TRUE(report.has_release_guard);
    ASSERT_EQ(report.missing_components.size(), 0u);
    ASSERT_TRUE(
        report.to_json().find("\"manifest_ids\":[\"distribution_manifest.units_foundation\"]") !=
        std::string::npos);

    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_shell_delivery_registry");

    RUN_TEST(delivery_registry_parses_offline_manifest_and_normalizes_routes);
    RUN_TEST(delivery_registry_rejects_duplicate_manifest_ids_and_unknown_surfaces);
    RUN_TEST(delivery_registry_reports_windows_packaging_evidence_and_release_guard);
    RUN_TEST(delivery_registry_registers_delivery_guard_bundle_from_json_and_reports_release_guard);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
