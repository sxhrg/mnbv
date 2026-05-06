/**
 * test_shell_release_train_registry.cpp - Topic 20 release-train tests
 */

#include "hala_test.h"
#include "hala_shell.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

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
constexpr const char* kPhase1ReleaseTrainBundlePath =
    "rsrc/hala-numeric/distribution/phase1_release_train_bundle.json";

bool contains_string(const std::vector<String>& values, const char* needle) {
    return std::find(values.begin(), values.end(), String(needle)) != values.end();
}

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
    ASSERT_EQ(
        routes.register_route(
            "delivery.route.data",
            entry_id,
            "data_directory.database",
            "data/offline_delivery_catalog.json",
            "hala.data_catalog",
            "freeze.1"),
        ShellStatus::Ok);
}

void register_full_delivery_package(
    OfflineDistributionRegistry& registry,
    RouteRegistry& routes,
    const char* package_id,
    const char* entry_id)
{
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
    ASSERT_EQ(registry.register_package(make_package(package_id, entry_id)), ShellStatus::Ok);
    register_delivery_surfaces(routes, entry_id);
}

ReleaseGateRecord make_gate(ReleaseGateKind gate, ReleaseGateState state, const char* evidence_ref) {
    ReleaseGateRecord record;
    record.gate = gate;
    record.state = state;
    record.evidence_ref = evidence_ref;
    record.summary = "freeze gate";
    return record;
}

} // namespace

TEST(release_gate_aliases_roundtrip_to_canonical_names) {
    const auto direction = release_gate_kind_from_string("direction_freeze");
    const auto algorithm = release_gate_kind_from_string("algorithm_freeze");
    const auto installation = release_gate_kind_from_string("install_freeze");
    const auto help = release_gate_kind_from_string("help_freeze");
    const auto regression = release_gate_kind_from_string("regression_gate");
    const auto passed = release_gate_state_from_string("passed");
    const auto pending = release_gate_state_from_string("pending");
    const auto failed = release_gate_state_from_string("failed");

    ASSERT_TRUE(direction.has_value());
    ASSERT_TRUE(algorithm.has_value());
    ASSERT_TRUE(installation.has_value());
    ASSERT_TRUE(help.has_value());
    ASSERT_TRUE(regression.has_value());
    ASSERT_TRUE(passed.has_value());
    ASSERT_TRUE(pending.has_value());
    ASSERT_TRUE(failed.has_value());

    ASSERT_TRUE(release_gate_kind_canonical_name(*direction) == StringView("direction_freeze"));
    ASSERT_TRUE(
        release_gate_kind_canonical_name(*algorithm) == StringView("algorithm_library_freeze"));
    ASSERT_TRUE(
        release_gate_kind_canonical_name(*installation) == StringView("installation_freeze"));
    ASSERT_TRUE(release_gate_kind_canonical_name(*help) == StringView("help_freeze"));
    ASSERT_TRUE(release_gate_kind_canonical_name(*regression) == StringView("regression_freeze"));
    ASSERT_TRUE(release_gate_state_canonical_name(*passed) == StringView("passed"));
    ASSERT_TRUE(release_gate_state_canonical_name(*pending) == StringView("pending"));
    ASSERT_TRUE(release_gate_state_canonical_name(*failed) == StringView("failed"));
    ASSERT_FALSE(release_gate_kind_from_string("missing_gate").has_value());

    PASS();
}

TEST(release_train_registry_parses_release_train_bundle_asset_and_reports_ready_candidate) {
    ReleaseTrainRegistry registry;
    OfflineDistributionRegistry delivery_registry;
    RouteRegistry route_registry;
    const auto bundle_path =
        std::filesystem::path("rsrc/hala-numeric/distribution/phase1_release_train_bundle.json");
    const std::string bundle_json = read_file_text(bundle_path);

    ASSERT_FALSE(bundle_json.empty());
    register_full_delivery_package(
        delivery_registry,
        route_registry,
        "package.enterprise.full",
        "workspace_entry.direction01.release_candidate");

    ASSERT_EQ(
        registry.register_release_train_bundle_from_json(bundle_json),
        ShellStatus::Ok);

    const ReleaseCandidateReport report =
        registry.release_candidate_report(
            "release_candidate.2026.03",
            &delivery_registry,
            &route_registry);

    ASSERT_EQ(report.direction_count, 2u);
    ASSERT_EQ(report.milestone_count, 1u);
    ASSERT_EQ(report.batch_count, 1u);
    ASSERT_TRUE(report.has_direction_convergence_list);
    ASSERT_TRUE(report.has_integration_calendar);
    ASSERT_TRUE(report.has_release_train_timetable);
    ASSERT_TRUE(report.has_delivery_readiness);
    ASSERT_TRUE(report.ready_for_release_candidate);
    ASSERT_EQ(report.missing_components.size(), 0u);

    PASS();
}

TEST(release_train_registry_reports_ready_release_candidate_when_all_gates_and_delivery_are_present) {
    ReleaseTrainRegistry registry;
    OfflineDistributionRegistry delivery_registry;
    RouteRegistry route_registry;
    const char* entry_id = "workspace_entry.direction01.release_candidate";
    const char* package_id = "package.enterprise.full";
    const char* candidate_id = "release_candidate.2026.03";

    register_full_delivery_package(delivery_registry, route_registry, package_id, entry_id);

    DirectionConvergenceRecord finance;
    finance.direction_id = "direction.finance";
    finance.workspace_entry_id = entry_id;
    finance.freeze_tag = "freeze.finance.v1";
    finance.summary = "finance converged";
    ASSERT_EQ(registry.register_direction(finance), ShellStatus::Ok);

    DirectionConvergenceRecord graph;
    graph.direction_id = "direction.graph";
    graph.workspace_entry_id = entry_id;
    graph.freeze_tag = "freeze.graph.v1";
    graph.summary = "graph converged";
    ASSERT_EQ(registry.register_direction(graph), ShellStatus::Ok);

    IntegrationCalendarEntry milestone;
    milestone.milestone_id = "milestone.integration.freeze";
    milestone.scheduled_date = "2026-03-25";
    milestone.workflow_id = "workflow.master_application_integration";
    milestone.direction_ids = {"direction.finance", "direction.graph"};
    ASSERT_EQ(registry.register_calendar_entry(milestone), ShellStatus::Ok);

    ReleaseBatch batch;
    batch.batch_id = "batch.rc.2026.03.primary";
    batch.package_id = package_id;
    batch.release_candidate_id = candidate_id;
    batch.version_line = "2026.03";
    batch.direction_ids = {"direction.finance", "direction.graph"};
    batch.milestone_ids = {"milestone.integration.freeze"};
    batch.gates = {
        make_gate(ReleaseGateKind::DirectionFreeze, ReleaseGateState::Passed, "gate.direction"),
        make_gate(ReleaseGateKind::AlgorithmLibraryFreeze, ReleaseGateState::Passed, "gate.algorithm"),
        make_gate(ReleaseGateKind::InstallationFreeze, ReleaseGateState::Passed, "gate.install"),
        make_gate(ReleaseGateKind::HelpFreeze, ReleaseGateState::Passed, "gate.help"),
        make_gate(ReleaseGateKind::RegressionFreeze, ReleaseGateState::Passed, "gate.regression"),
    };
    ASSERT_EQ(registry.register_batch(batch), ShellStatus::Ok);

    ReleaseTrainSchedule schedule;
    schedule.train_id = "train.2026.03.primary";
    schedule.release_candidate_id = candidate_id;
    schedule.dispatch_window = "2026-03-25T10:00:00Z/2026-03-26T10:00:00Z";
    schedule.batch_ids = {"batch.rc.2026.03.primary"};
    schedule.milestone_ids = {"milestone.integration.freeze"};
    ASSERT_EQ(registry.register_schedule(schedule), ShellStatus::Ok);

    const ReleaseCandidateReport report =
        registry.release_candidate_report(candidate_id, &delivery_registry, &route_registry);

    ASSERT_EQ(report.direction_count, 2u);
    ASSERT_EQ(report.milestone_count, 1u);
    ASSERT_EQ(report.batch_count, 1u);
    ASSERT_TRUE(report.has_direction_convergence_list);
    ASSERT_TRUE(report.has_integration_calendar);
    ASSERT_TRUE(report.has_batch_switches);
    ASSERT_TRUE(report.has_release_train_timetable);
    ASSERT_TRUE(report.has_direction_freeze);
    ASSERT_TRUE(report.has_algorithm_library_freeze);
    ASSERT_TRUE(report.has_installation_freeze);
    ASSERT_TRUE(report.has_help_freeze);
    ASSERT_TRUE(report.has_regression_freeze);
    ASSERT_TRUE(report.has_delivery_readiness);
    ASSERT_TRUE(report.has_data_directory_backflow);
    ASSERT_TRUE(report.has_report_backflow);
    ASSERT_TRUE(report.has_diagnostic_backflow);
    ASSERT_TRUE(report.has_result_backflow_set);
    ASSERT_TRUE(report.ready_for_release_candidate);
    ASSERT_EQ(report.missing_components.size(), 0u);
    ASSERT_EQ(report.missing_result_surfaces.size(), 0u);
    ASSERT_TRUE(
        report.to_json().find("\"ready_for_release_candidate\":true") != std::string::npos);

    PASS();
}

TEST(release_train_registry_requires_result_backflow_even_when_delivery_is_ready) {
    ReleaseTrainRegistry registry;
    OfflineDistributionRegistry delivery_registry;
    RouteRegistry route_registry;
    const char* entry_id = "workspace_entry.direction01.backflow_gap";
    const char* package_id = "package.enterprise.backflow_gap";
    const char* candidate_id = "release_candidate.backflow_gap";

    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::InstallationImage,
            "installer_image.core",
            "delivery/installer_image.msi",
            kInstalledPackageSmokePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::ComponentManifest,
            "component_inventory.core",
            "delivery/component_inventory.json",
            kUnitsDistributionManifestPath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::DriverCheckResult,
            "driver_check_result.core",
            "delivery/driver_check_result.json",
            kWindowsLoaderProbePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::IncrementalPatch,
            "incremental_patch.core",
            "delivery/incremental_patch.msp",
            kPackagingEvidencePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::RollbackImage,
            "rollback_image.core",
            "delivery/rollback_image.zip",
            kPackagingEvidencePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::OfflinePackageIndex,
            "offline_package_index.core",
            "delivery/offline_package_index.json",
            kUnitsBundleManifestPath)),
        ShellStatus::Ok);
    ASSERT_EQ(delivery_registry.register_package(make_package(package_id, entry_id)), ShellStatus::Ok);
    ASSERT_EQ(
        route_registry.register_route(
            "delivery.route.offline",
            entry_id,
            "delivery.offline_distribution",
            "delivery/offline_distribution_manifest.json",
            "hala.offline_manifest",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        route_registry.register_route(
            "delivery.route.report",
            entry_id,
            "visualization.report_system",
            "report/offline_delivery_archive.json",
            "hala.report_archive",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        route_registry.register_route(
            "delivery.route.diagnostic",
            entry_id,
            "diagnostic_center",
            "diagnostic/offline_delivery_report.json",
            "hala.diagnostic_report",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        route_registry.register_route(
            "delivery.route.help",
            entry_id,
            "help.template_system",
            "help/offline_delivery_template_bundle.json",
            "hala.template_bundle",
            "freeze.1"),
        ShellStatus::Ok);

    DirectionConvergenceRecord direction;
    direction.direction_id = "direction.finance";
    direction.workspace_entry_id = entry_id;
    direction.freeze_tag = "freeze.finance.v1";
    direction.summary = "finance converged";
    ASSERT_EQ(registry.register_direction(direction), ShellStatus::Ok);

    IntegrationCalendarEntry milestone;
    milestone.milestone_id = "milestone.backflow_gap";
    milestone.scheduled_date = "2026-03-25";
    milestone.workflow_id = "workflow.master_application_integration";
    milestone.direction_ids = {"direction.finance"};
    ASSERT_EQ(registry.register_calendar_entry(milestone), ShellStatus::Ok);

    ReleaseBatch batch;
    batch.batch_id = "batch.backflow_gap";
    batch.package_id = package_id;
    batch.release_candidate_id = candidate_id;
    batch.version_line = "2026.03";
    batch.direction_ids = {"direction.finance"};
    batch.milestone_ids = {"milestone.backflow_gap"};
    batch.gates = {
        make_gate(ReleaseGateKind::DirectionFreeze, ReleaseGateState::Passed, "gate.direction"),
        make_gate(ReleaseGateKind::AlgorithmLibraryFreeze, ReleaseGateState::Passed, "gate.algorithm"),
        make_gate(ReleaseGateKind::InstallationFreeze, ReleaseGateState::Passed, "gate.install"),
        make_gate(ReleaseGateKind::HelpFreeze, ReleaseGateState::Passed, "gate.help"),
        make_gate(ReleaseGateKind::RegressionFreeze, ReleaseGateState::Passed, "gate.regression"),
    };
    ASSERT_EQ(registry.register_batch(batch), ShellStatus::Ok);

    ReleaseTrainSchedule schedule;
    schedule.train_id = "train.backflow_gap";
    schedule.release_candidate_id = candidate_id;
    schedule.dispatch_window = "2026-03-25T10:00:00Z/2026-03-26T10:00:00Z";
    schedule.batch_ids = {"batch.backflow_gap"};
    schedule.milestone_ids = {"milestone.backflow_gap"};
    ASSERT_EQ(registry.register_schedule(schedule), ShellStatus::Ok);

    const ReleaseCandidateReport report =
        registry.release_candidate_report(candidate_id, &delivery_registry, &route_registry);

    ASSERT_TRUE(report.has_delivery_readiness);
    ASSERT_FALSE(report.has_data_directory_backflow);
    ASSERT_TRUE(report.has_report_backflow);
    ASSERT_TRUE(report.has_diagnostic_backflow);
    ASSERT_FALSE(report.has_result_backflow_set);
    ASSERT_FALSE(report.ready_for_release_candidate);
    ASSERT_TRUE(contains_string(report.missing_components, "result_backflow_set"));
    ASSERT_TRUE(contains_string(report.missing_result_surfaces, "data_directory.database"));

    PASS();
}

TEST(release_train_registry_reports_missing_gates_and_delivery_dependencies) {
    ReleaseTrainRegistry registry;
    OfflineDistributionRegistry delivery_registry;
    RouteRegistry route_registry;
    const char* candidate_id = "release_candidate.partial";

    DirectionConvergenceRecord finance;
    finance.direction_id = "direction.finance";
    finance.workspace_entry_id = "workspace_entry.direction01.partial";
    finance.freeze_tag = "freeze.finance.partial";
    finance.integrated = false;
    finance.summary = "still drifting";
    ASSERT_EQ(registry.register_direction(finance), ShellStatus::Ok);

    ReleaseBatch batch;
    batch.batch_id = "batch.partial";
    batch.package_id = "package.enterprise.partial";
    batch.release_candidate_id = candidate_id;
    batch.version_line = "2026.03";
    batch.direction_ids = {"direction.finance"};
    batch.gates = {
        make_gate(ReleaseGateKind::DirectionFreeze, ReleaseGateState::Passed, "gate.direction"),
        make_gate(ReleaseGateKind::AlgorithmLibraryFreeze, ReleaseGateState::Pending, "gate.algorithm"),
        make_gate(ReleaseGateKind::InstallationFreeze, ReleaseGateState::Failed, "gate.install"),
    };
    ASSERT_EQ(registry.register_batch(batch), ShellStatus::Ok);

    OfflineDistributionPackage package = make_package(
        "package.enterprise.partial",
        "workspace_entry.direction01.partial");
    package.help_bundle_id.clear();
    package.artifact_ids = {
        "installer_image.partial",
        "component_inventory.partial",
        "offline_package_index.partial",
    };
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::InstallationImage,
            "installer_image.partial",
            "delivery/installer_image_partial.msi",
            kInstalledPackageSmokePath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::ComponentManifest,
            "component_inventory.partial",
            "delivery/component_inventory_partial.json",
            kUnitsDistributionManifestPath)),
        ShellStatus::Ok);
    ASSERT_EQ(
        delivery_registry.register_artifact(make_artifact(
            DeliveryArtifactKind::OfflinePackageIndex,
            "offline_package_index.partial",
            "delivery/offline_package_index_partial.json",
            "rsrc/hala-numeric/distribution/missing_offline_package_index.json")),
        ShellStatus::Ok);
    ASSERT_EQ(delivery_registry.register_package(package), ShellStatus::Ok);
    register_delivery_surfaces(route_registry, "workspace_entry.direction01.partial");

    ReleaseTrainSchedule schedule;
    schedule.train_id = "train.partial";
    schedule.release_candidate_id = candidate_id;
    schedule.dispatch_window = "2026-03-25T10:00:00Z/2026-03-26T10:00:00Z";
    schedule.batch_ids = {"batch.partial"};
    ASSERT_EQ(registry.register_schedule(schedule), ShellStatus::Ok);

    const ReleaseCandidateReport report =
        registry.release_candidate_report(candidate_id, &delivery_registry, &route_registry);

    ASSERT_FALSE(report.has_direction_convergence_list);
    ASSERT_FALSE(report.has_integration_calendar);
    ASSERT_TRUE(report.has_batch_switches);
    ASSERT_TRUE(report.has_release_train_timetable);
    ASSERT_TRUE(report.has_direction_freeze);
    ASSERT_FALSE(report.has_algorithm_library_freeze);
    ASSERT_FALSE(report.has_installation_freeze);
    ASSERT_FALSE(report.has_help_freeze);
    ASSERT_FALSE(report.has_regression_freeze);
    ASSERT_FALSE(report.has_delivery_readiness);
    ASSERT_FALSE(report.has_data_directory_backflow);
    ASSERT_FALSE(report.has_result_backflow_set);
    ASSERT_FALSE(report.ready_for_release_candidate);
    ASSERT_TRUE(contains_string(report.missing_components, "direction_convergence_list"));
    ASSERT_TRUE(contains_string(report.missing_components, "integration_calendar"));
    ASSERT_TRUE(contains_string(report.missing_components, "algorithm_library_freeze"));
    ASSERT_TRUE(contains_string(report.missing_components, "installation_freeze"));
    ASSERT_TRUE(contains_string(report.missing_components, "help_freeze"));
    ASSERT_TRUE(contains_string(report.missing_components, "regression_freeze"));
    ASSERT_TRUE(contains_string(report.missing_components, "delivery_readiness"));
    ASSERT_TRUE(contains_string(report.missing_components, "result_backflow_set"));

    PASS();
}

TEST(release_train_registry_rejects_duplicate_ids_unknown_batch_refs_and_duplicate_gates) {
    ReleaseTrainRegistry registry;

    DirectionConvergenceRecord direction;
    direction.direction_id = "direction.finance";
    direction.workspace_entry_id = "workspace_entry.direction01.release";
    direction.freeze_tag = "freeze.finance";
    direction.summary = "ready";

    ASSERT_EQ(registry.register_direction(direction), ShellStatus::Ok);
    ASSERT_EQ(registry.register_direction(direction), ShellStatus::Error);

    IntegrationCalendarEntry milestone;
    milestone.milestone_id = "milestone.release";
    milestone.scheduled_date = "2026-03-25";
    milestone.workflow_id = "workflow.master_application_integration";
    milestone.direction_ids = {"direction.finance"};
    ASSERT_EQ(registry.register_calendar_entry(milestone), ShellStatus::Ok);

    ReleaseBatch duplicate_gate_batch;
    duplicate_gate_batch.batch_id = "batch.duplicate_gate";
    duplicate_gate_batch.package_id = "package.enterprise.full";
    duplicate_gate_batch.release_candidate_id = "release_candidate.duplicate";
    duplicate_gate_batch.version_line = "2026.03";
    duplicate_gate_batch.direction_ids = {"direction.finance"};
    duplicate_gate_batch.gates = {
        make_gate(ReleaseGateKind::DirectionFreeze, ReleaseGateState::Passed, "gate.1"),
        make_gate(ReleaseGateKind::DirectionFreeze, ReleaseGateState::Passed, "gate.2"),
    };
    ASSERT_EQ(registry.register_batch(duplicate_gate_batch), ShellStatus::InvalidState);

    ReleaseBatch batch;
    batch.batch_id = "batch.valid";
    batch.package_id = "package.enterprise.full";
    batch.release_candidate_id = "release_candidate.valid";
    batch.version_line = "2026.03";
    batch.direction_ids = {"direction.finance"};
    batch.milestone_ids = {"milestone.release"};
    batch.gates = {
        make_gate(ReleaseGateKind::DirectionFreeze, ReleaseGateState::Passed, "gate.direction"),
        make_gate(ReleaseGateKind::AlgorithmLibraryFreeze, ReleaseGateState::Passed, "gate.algorithm"),
        make_gate(ReleaseGateKind::InstallationFreeze, ReleaseGateState::Passed, "gate.install"),
        make_gate(ReleaseGateKind::HelpFreeze, ReleaseGateState::Passed, "gate.help"),
        make_gate(ReleaseGateKind::RegressionFreeze, ReleaseGateState::Passed, "gate.regression"),
    };
    ASSERT_EQ(registry.register_batch(batch), ShellStatus::Ok);

    ReleaseTrainSchedule missing_batch_schedule;
    missing_batch_schedule.train_id = "train.missing";
    missing_batch_schedule.release_candidate_id = "release_candidate.valid";
    missing_batch_schedule.dispatch_window = "2026-03-25";
    missing_batch_schedule.batch_ids = {"batch.missing"};
    ASSERT_EQ(registry.register_schedule(missing_batch_schedule), ShellStatus::NotFound);

    ReleaseTrainSchedule valid_schedule;
    valid_schedule.train_id = "train.valid";
    valid_schedule.release_candidate_id = "release_candidate.valid";
    valid_schedule.dispatch_window = "2026-03-25";
    valid_schedule.batch_ids = {"batch.valid"};
    valid_schedule.milestone_ids = {"milestone.release"};
    ASSERT_EQ(registry.register_schedule(valid_schedule), ShellStatus::Ok);
    ASSERT_EQ(registry.register_schedule(valid_schedule), ShellStatus::Error);

    PASS();
}

TEST(release_train_registry_bundle_asset_is_available_for_json_ingestion) {
    ReleaseTrainRegistry registry;
    const auto bundle_path = std::filesystem::path(kPhase1ReleaseTrainBundlePath);
    const std::string bundle_json = read_file_text(bundle_path);

    ASSERT_FALSE(bundle_json.empty());
    ASSERT_EQ(registry.register_release_train_bundle_from_json(bundle_json), ShellStatus::Ok);
    ASSERT_EQ(registry.direction_count(), 2u);
    ASSERT_EQ(registry.calendar_entry_count(), 1u);
    ASSERT_EQ(registry.batch_count(), 1u);
    ASSERT_EQ(registry.schedule_count(), 1u);
    ASSERT_TRUE(registry.find_direction("direction.finance").has_value());
    ASSERT_TRUE(registry.find_batch("batch.rc.2026.03.primary").has_value());
    ASSERT_TRUE(registry.find_schedule("train.2026.03.primary").has_value());

    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_shell_release_train_registry");

    RUN_TEST(release_gate_aliases_roundtrip_to_canonical_names);
    RUN_TEST(release_train_registry_parses_release_train_bundle_asset_and_reports_ready_candidate);
    RUN_TEST(release_train_registry_reports_ready_release_candidate_when_all_gates_and_delivery_are_present);
    RUN_TEST(release_train_registry_requires_result_backflow_even_when_delivery_is_ready);
    RUN_TEST(release_train_registry_reports_missing_gates_and_delivery_dependencies);
    RUN_TEST(release_train_registry_rejects_duplicate_ids_unknown_batch_refs_and_duplicate_gates);
    RUN_TEST(release_train_registry_bundle_asset_is_available_for_json_ingestion);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
