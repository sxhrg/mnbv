/**
 * test_shell_route_registry.cpp - Direction 01 route-registry tests
 */

#include "hala_test.h"
#include "hala_shell.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace hala::shell;

namespace {

bool contains_string(const std::vector<String>& values, const char* needle) {
    return std::find(values.begin(), values.end(), String(needle)) != values.end();
}

} // namespace

TEST(route_surface_aliases_normalize_to_canonical_surfaces) {
    const auto desktop = route_surface_from_string("desktop_workspace");
    const auto desktop_alias = route_surface_from_string("desktop_shell_workspace");
    const auto scheduler = route_surface_from_string("task_scheduler");
    const auto scheduler_alias = route_surface_from_string("unified_task_scheduler");
    const auto project = route_surface_from_string("project_space");
    const auto project_alias = route_surface_from_string("project_engineering_space");
    const auto data = route_surface_from_string("data_catalog.database");
    const auto data_alias = route_surface_from_string("unified_database_consumers");
    const auto report = route_surface_from_string("report_system");
    const auto report_alias = route_surface_from_string("unified_reporting");
    const auto diagnostics = route_surface_from_string("diagnostic_center");
    const auto help = route_surface_from_string("help_template_system");
    const auto delivery = route_surface_from_string("offline_distribution");
    const auto delivery_alias = route_surface_from_string("publish_distribution");
    const auto delivery_alias2 = route_surface_from_string("unified_release_offline_distribution");

    ASSERT_TRUE(desktop.has_value());
    ASSERT_TRUE(desktop_alias.has_value());
    ASSERT_TRUE(scheduler.has_value());
    ASSERT_TRUE(scheduler_alias.has_value());
    ASSERT_TRUE(project.has_value());
    ASSERT_TRUE(project_alias.has_value());
    ASSERT_TRUE(data.has_value());
    ASSERT_TRUE(data_alias.has_value());
    ASSERT_TRUE(report.has_value());
    ASSERT_TRUE(report_alias.has_value());
    ASSERT_TRUE(diagnostics.has_value());
    ASSERT_TRUE(help.has_value());
    ASSERT_TRUE(delivery.has_value());
    ASSERT_TRUE(delivery_alias.has_value());
    ASSERT_TRUE(delivery_alias2.has_value());

    ASSERT_TRUE(route_surface_canonical_name(*desktop) == StringView("desktop_shell.workspace"));
    ASSERT_TRUE(*desktop == *desktop_alias);
    ASSERT_TRUE(route_surface_canonical_name(*scheduler) == StringView("unified_task_scheduler"));
    ASSERT_TRUE(*scheduler == *scheduler_alias);
    ASSERT_TRUE(route_surface_canonical_name(*project) == StringView("project_space"));
    ASSERT_TRUE(*project == *project_alias);
    ASSERT_TRUE(route_surface_canonical_name(*data) == StringView("data_directory.database"));
    ASSERT_TRUE(*data == *data_alias);
    ASSERT_TRUE(route_surface_canonical_name(*report) == StringView("visualization.report_system"));
    ASSERT_TRUE(*report == *report_alias);
    ASSERT_TRUE(route_surface_canonical_name(*diagnostics) == StringView("diagnostic_center"));
    ASSERT_TRUE(route_surface_canonical_name(*help) == StringView("help.template_system"));
    ASSERT_TRUE(route_surface_canonical_name(*delivery) == StringView("delivery.offline_distribution"));
    ASSERT_TRUE(*delivery == *delivery_alias);
    ASSERT_TRUE(*delivery == *delivery_alias2);
    ASSERT_FALSE(route_surface_from_string("route_that_does_not_exist").has_value());
    ASSERT_TRUE(!route_surface_plan_name(RouteSurface::TaskScheduler).empty());

    PASS();
}

TEST(route_registry_reports_minimum_routes_and_whole_machine_gaps) {
    RouteRegistry registry;
    ASSERT_EQ(
        registry.register_route(
            "hala.visualization.desktop_workspace_entry",
            "workspace_entry.visualization_2d_foundation",
            "desktop_shell.workspace",
            "desktop_shell.workspace/visualization_2d_workspace_entry",
            "hala.visualization_workspace_entry",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "hala.visualization.scheduler_entry",
            "workspace_entry.visualization_2d_foundation",
            "task_scheduler",
            "task_scheduler/visualization_2d_workflow_bundle",
            "hala.visualization_workflow_bundle",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "hala.visualization.project_space_entry",
            "workspace_entry.visualization_2d_foundation",
            "project_space",
            "project_space/visualization_2d_result_package",
            "hala.visualization_result_package",
            "freeze.1"),
        ShellStatus::Ok);

    ASSERT_EQ(registry.size(), 3u);

    const auto entry_routes = registry.routes_for_entry("workspace_entry.visualization_2d_foundation");
    ASSERT_EQ(entry_routes.size(), 3u);
    ASSERT_TRUE(entry_routes[0].canonical_surface == "desktop_shell.workspace");

    const auto desktop_routes = registry.routes_for_surface(RouteSurface::DesktopWorkspace);
    ASSERT_EQ(desktop_routes.size(), 1u);
    ASSERT_TRUE(desktop_routes[0].route_id == "hala.visualization.desktop_workspace_entry");

    const auto report = registry.coverage_for_entry("workspace_entry.visualization_2d_foundation");
    ASSERT_EQ(report.route_count, 3u);
    ASSERT_EQ(report.canonical_surface_count, 3u);
    ASSERT_TRUE(report.has_minimum_integration_set);
    ASSERT_FALSE(report.has_whole_machine_set);
    ASSERT_TRUE(contains_string(report.present_surfaces, "desktop_shell.workspace"));
    ASSERT_TRUE(contains_string(report.present_surfaces, "unified_task_scheduler"));
    ASSERT_TRUE(contains_string(report.present_surfaces, "project_space"));
    ASSERT_TRUE(contains_string(report.alias_surfaces, "task_scheduler"));
    ASSERT_TRUE(contains_string(report.missing_surfaces, "data_directory.database"));
    ASSERT_TRUE(contains_string(report.missing_surfaces, "visualization.report_system"));
    ASSERT_TRUE(contains_string(report.missing_surfaces, "diagnostic_center"));
    ASSERT_TRUE(contains_string(report.missing_surfaces, "help.template_system"));
    ASSERT_TRUE(contains_string(report.missing_surfaces, "delivery.offline_distribution"));
    ASSERT_TRUE(report.to_json().find("\"has_whole_machine_set\":false") != std::string::npos);

    PASS();
}

TEST(route_registry_accepts_notebook_minimum_route_catalog_without_extra_mapping) {
    RouteRegistry registry;
    const String entry_id = "workspace_entry.interactive_notebook_kernel";

    ASSERT_EQ(
        registry.register_route(
            "hala.notebook.desktop_workspace_entry",
            entry_id,
            "desktop_shell.workspace",
            "desktop_shell.workspace/notebook_workspace_entry",
            "hala.notebook.workspace_entry",
            "hala.notebook.foundation.v1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "hala.notebook.task_scheduler_entry",
            entry_id,
            "task_scheduler",
            "task_scheduler/workspace_session_result_object_pack",
            "hala.notebook.scheduler_entry",
            "hala.notebook.foundation.v1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "hala.notebook.project_space_entry",
            entry_id,
            "project_space",
            "project_space/execution_recovery_cache_pack",
            "hala.notebook.project_entry",
            "hala.notebook.foundation.v1"),
        ShellStatus::Ok);

    const auto routes = registry.routes_for_entry(entry_id);
    ASSERT_EQ(routes.size(), 3u);
    ASSERT_TRUE(routes[0].entry_id == entry_id);

    const auto coverage = registry.coverage_for_entry(entry_id);
    ASSERT_EQ(coverage.route_count, 3u);
    ASSERT_EQ(coverage.canonical_surface_count, 3u);
    ASSERT_TRUE(coverage.has_minimum_integration_set);
    ASSERT_FALSE(coverage.has_whole_machine_set);
    ASSERT_TRUE(contains_string(coverage.route_ids, "hala.notebook.desktop_workspace_entry"));
    ASSERT_TRUE(contains_string(coverage.route_ids, "hala.notebook.task_scheduler_entry"));
    ASSERT_TRUE(contains_string(coverage.route_ids, "hala.notebook.project_space_entry"));
    ASSERT_TRUE(contains_string(coverage.present_surfaces, "desktop_shell.workspace"));
    ASSERT_TRUE(contains_string(coverage.present_surfaces, "unified_task_scheduler"));
    ASSERT_TRUE(contains_string(coverage.present_surfaces, "project_space"));

    const auto scheduler_routes = registry.routes_for_surface(RouteSurface::TaskScheduler);
    ASSERT_EQ(scheduler_routes.size(), 1u);
    ASSERT_TRUE(scheduler_routes[0].canonical_surface == "unified_task_scheduler");
    ASSERT_TRUE(scheduler_routes[0].source_surface == "task_scheduler");

    PASS();
}

TEST(route_registry_rejects_duplicate_route_ids_and_surface_collisions) {
    RouteRegistry registry;

    ASSERT_EQ(
        registry.register_route(
            "circuit.schematic.desktop_workspace_entry",
            "workspace_entry.circuit_schematic_modeling_foundation",
            "desktop_shell.workspace",
            "desktop_shell.workspace/schematic_modeling_workspace_entry",
            "hala.circuit_workspace_entry",
            "freeze.1"),
        ShellStatus::Ok);

    ASSERT_EQ(
        registry.register_route(
            "circuit.schematic.desktop_workspace_entry",
            "workspace_entry.circuit_schematic_modeling_foundation",
            "task_scheduler",
            "task_scheduler/schematic_modeling_workflow_bundle",
            "hala.circuit_workflow_bundle",
            "freeze.1"),
        ShellStatus::Error);

    ASSERT_EQ(
        registry.register_route(
            "circuit.schematic.desktop_workspace_alias",
            "workspace_entry.circuit_schematic_modeling_foundation",
            "desktop_workspace",
            "desktop_shell.workspace/schematic_alias",
            "hala.circuit_workspace_entry",
            "freeze.1"),
        ShellStatus::InvalidState);

    ASSERT_EQ(
        registry.register_route(
            "circuit.schematic.unknown_surface",
            "workspace_entry.circuit_schematic_modeling_foundation",
            "unknown_surface",
            "unknown_surface/path",
            "hala.circuit_workspace_entry",
            "freeze.1"),
        ShellStatus::NotFound);

    ASSERT_TRUE(registry.find_route("circuit.schematic.desktop_workspace_entry").has_value());
    ASSERT_FALSE(registry.find_route("route.that.does.not.exist").has_value());

    PASS();
}

TEST(route_registry_reports_whole_machine_coverage_once_all_surfaces_exist) {
    RouteRegistry registry;
    const String entry_id = "workspace_entry.direction01.full_machine";

    ASSERT_EQ(
        registry.register_route(
            "route.desktop",
            entry_id,
            "desktop_shell.workspace",
            "desktop/workspace_entry.json",
            "hala.workspace_entry",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "route.scheduler",
            entry_id,
            "unified_task_scheduler",
            "runtime/scheduler.json",
            "hala.schedule_log",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "route.project",
            entry_id,
            "project_space",
            "project/entry.json",
            "hala.project_entry",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "route.data",
            entry_id,
            "data_directory.database",
            "data/catalog.json",
            "hala.data_catalog",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "route.report",
            entry_id,
            "visualization.report_system",
            "report/archive.json",
            "hala.report_archive",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "route.diagnostics",
            entry_id,
            "diagnostic_center",
            "diagnostic/report.json",
            "hala.diagnostic_report",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "route.help",
            entry_id,
            "help.template_system",
            "help/template.json",
            "hala.template_bundle",
            "freeze.1"),
        ShellStatus::Ok);
    ASSERT_EQ(
        registry.register_route(
            "route.delivery",
            entry_id,
            "delivery.offline_distribution",
            "delivery/offline.json",
            "hala.offline_manifest",
            "freeze.1"),
        ShellStatus::Ok);

    const auto coverage = registry.coverage_for_entry(entry_id);
    ASSERT_EQ(coverage.route_count, 8u);
    ASSERT_EQ(coverage.canonical_surface_count, 8u);
    ASSERT_TRUE(coverage.has_minimum_integration_set);
    ASSERT_TRUE(coverage.has_whole_machine_set);
    ASSERT_EQ(coverage.missing_surfaces.size(), 0u);
    ASSERT_EQ(registry.routes_for_entry(entry_id).size(), 8u);
    ASSERT_EQ(registry.routes_for_surface(RouteSurface::TaskScheduler).size(), 1u);

    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_shell_route_registry");

    RUN_TEST(route_surface_aliases_normalize_to_canonical_surfaces);
    RUN_TEST(route_registry_reports_minimum_routes_and_whole_machine_gaps);
    RUN_TEST(route_registry_accepts_notebook_minimum_route_catalog_without_extra_mapping);
    RUN_TEST(route_registry_rejects_duplicate_route_ids_and_surface_collisions);
    RUN_TEST(route_registry_reports_whole_machine_coverage_once_all_surfaces_exist);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
