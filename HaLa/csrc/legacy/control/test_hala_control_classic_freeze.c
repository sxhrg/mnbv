#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_control.h"
#include "../../include/hala_memory.h"

#include "../../tests/hala_test.h"

#include <stdlib.h>
#include <string.h>

#ifdef HALA_WINDOWS
#include <direct.h>
#include <sys/stat.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static int32_t classic_control_test_file_exists(const char* path)
{
#ifdef HALA_WINDOWS
    struct _stat info;
    if (!path || _stat(path, &info) != 0) {
        return 0;
    }
    return (info.st_mode & _S_IFREG) != 0;
#else
    struct stat info;
    if (!path || stat(path, &info) != 0) {
        return 0;
    }
    return S_ISREG(info.st_mode) ? 1 : 0;
#endif
}

static int32_t classic_control_test_directory_exists(const char* path)
{
#ifdef HALA_WINDOWS
    struct _stat info;
    if (!path || _stat(path, &info) != 0) {
        return 0;
    }
    return (info.st_mode & _S_IFDIR) != 0;
#else
    struct stat info;
    if (!path || stat(path, &info) != 0) {
        return 0;
    }
    return S_ISDIR(info.st_mode) ? 1 : 0;
#endif
}

static int32_t classic_control_test_path_join(
    char* buffer,
    size_t buffer_size,
    const char* lhs,
    const char* rhs)
{
    const size_t lhs_len = (lhs != NULL) ? strlen(lhs) : 0u;
    const int needs_sep =
        lhs_len > 0u && lhs[lhs_len - 1u] != '/' && lhs[lhs_len - 1u] != '\\';
    if (!buffer || buffer_size == 0u || !lhs || !rhs) {
        return 0;
    }
    return snprintf(buffer,
                    buffer_size,
                    needs_sep ? "%s/%s" : "%s%s",
                    lhs,
                    rhs) > 0;
}

static void classic_control_test_remove_file_if_exists(const char* path)
{
    if (classic_control_test_file_exists(path)) {
        remove(path);
    }
}

static void classic_control_test_remove_directory_if_exists(const char* path)
{
    if (!classic_control_test_directory_exists(path)) {
        return;
    }
#ifdef HALA_WINDOWS
    _rmdir(path);
#else
    rmdir(path);
#endif
}

static int32_t classic_control_test_file_contains(const char* path, const char* needle)
{
    FILE* file;
    long size;
    char* buffer;
    size_t read_size;
    int32_t found = 0;

    if (!path || !needle) {
        return 0;
    }
#ifdef HALA_WINDOWS
    if (fopen_s(&file, path, "rb") != 0) {
        file = NULL;
    }
#else
    file = fopen(path, "rb");
#endif
    if (file == NULL) {
        return 0;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    size = ftell(file);
    if (size < 0L || fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }

    buffer = (char*)hala_alloc((size_t)size + 1u);
    if (buffer == NULL) {
        fclose(file);
        return 0;
    }
    read_size = fread(buffer, 1u, (size_t)size, file);
    fclose(file);
    if (read_size == (size_t)size) {
        buffer[read_size] = '\0';
        found = strstr(buffer, needle) != NULL;
    }
    hala_free(buffer);
    return found;
}

static int32_t classic_control_test_write_text(const char* path, const char* text)
{
    FILE* file;
    const size_t text_len = (text != NULL) ? strlen(text) : 0u;

    if (!path || !text) {
        return 0;
    }
#ifdef HALA_WINDOWS
    if (fopen_s(&file, path, "wb") != 0) {
        file = NULL;
    }
#else
    file = fopen(path, "wb");
#endif
    if (!file) {
        return 0;
    }
    if (text_len > 0u && fwrite(text, 1u, text_len, file) != text_len) {
        fclose(file);
        return 0;
    }
    fclose(file);
    return 1;
}

static int32_t classic_control_test_indent_json_lines(const char* text,
                                                      char* buffer,
                                                      size_t buffer_size)
{
    size_t read_index = 0u;
    size_t write_index = 0u;
    int32_t at_line_start = 1;

    if (!text || !buffer || buffer_size == 0u) {
        return 0;
    }

    while (text[read_index] != '\0') {
        if (at_line_start) {
            if (write_index + 2u >= buffer_size) {
                return 0;
            }
            buffer[write_index++] = ' ';
            buffer[write_index++] = ' ';
            at_line_start = 0;
        }
        if (write_index + 1u >= buffer_size) {
            return 0;
        }
        buffer[write_index] = text[read_index];
        at_line_start = (text[read_index] == '\n') ? 1 : 0;
        write_index++;
        read_index++;
    }

    if (write_index == 0u || buffer[write_index - 1u] != '\n') {
        if (write_index + 1u >= buffer_size) {
            return 0;
        }
        buffer[write_index++] = '\n';
    }
    buffer[write_index] = '\0';
    return 1;
}

static void classic_control_test_cleanup_materialized_root(const char* root)
{
    int32_t index;
    char path[512];

    if (!root) {
        return;
    }
    for (index = 0; index < hala_control_classic_frozen_asset_count(); ++index) {
        if (classic_control_test_path_join(
                path,
                sizeof(path),
                root,
                hala_control_classic_frozen_asset_path_at(index))) {
            classic_control_test_remove_file_if_exists(path);
        }
    }
    if (classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            "rsrc/hala-control/workspace-entry")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    if (classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            "rsrc/hala-control/assets")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    if (classic_control_test_path_join(path, sizeof(path), root, "rsrc/hala-control")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    if (classic_control_test_path_join(path, sizeof(path), root, "rsrc")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    classic_control_test_remove_directory_if_exists(root);
}

static void classic_control_test_cleanup_writeback_root(const char* root)
{
    int32_t index;
    char path[512];

    if (!root) {
        return;
    }
    for (index = 0; index < hala_control_classic_foundation_backflow_target_count(); ++index) {
        if (classic_control_test_path_join(
                path,
                sizeof(path),
                root,
                hala_control_classic_foundation_backflow_target(index))) {
            classic_control_test_remove_file_if_exists(path);
        }
    }
    if (classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            "document_02/unified_runtime_and_error_model")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    if (classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            "document_02/unified_memory_allocator_and_object_pool")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    if (classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            "document_02/array_tensor_and_sparse_container")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    if (classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            "document_02/numeric_and_special_function_core")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    if (classic_control_test_path_join(path, sizeof(path), root, "document_02")) {
        classic_control_test_remove_directory_if_exists(path);
    }
    classic_control_test_remove_directory_if_exists(root);
}

typedef struct {
    hala_control_classic_object_t control_object;
    hala_control_classic_frequency_record_t frequency_record;
    hala_control_classic_margin_archive_t margin_archive;
    hala_control_classic_report_t report;
    hala_control_classic_acceptance_gate_t acceptance_gate;
    hala_control_classic_package_t package;
    hala_control_classic_workspace_entry_t workspace_entry;
} hala_control_classic_fixture_t;

static const hala_control_classic_entry_route_t* classic_control_fixture_route_by_target(
    const hala_control_classic_fixture_t* fixture,
    const char* target)
{
    int32_t index;
    if (!fixture || !target) {
        return NULL;
    }
    for (index = 0; index < fixture->workspace_entry.route_count; ++index) {
        if (strcmp(fixture->workspace_entry.routes[index].entry_target, target) == 0) {
            return &fixture->workspace_entry.routes[index];
        }
    }
    return NULL;
}

static int32_t classic_control_route_has_required_object(
    const hala_control_classic_entry_route_t* route,
    const char* object_name)
{
    int32_t index;
    if (!route || !object_name) {
        return 0;
    }
    for (index = 0; index < route->required_object_count; ++index) {
        if (strcmp(route->required_objects[index], object_name) == 0) {
            return 1;
        }
    }
    return 0;
}

static int32_t classic_control_text_table_contains(
    const char items[][HALA_CONTROL_CLASSIC_TEXT_MAX],
    int32_t count,
    const char* needle)
{
    int32_t index;
    if (!items || !needle) {
        return 0;
    }
    for (index = 0; index < count; ++index) {
        if (strcmp(items[index], needle) == 0) {
            return 1;
        }
    }
    return 0;
}

static void classic_control_fixture_reset(
    hala_control_classic_fixture_t* fixture)
{
    if (!fixture) {
        return;
    }

    hala_control_classic_workspace_entry_reset(&fixture->workspace_entry);
    hala_control_classic_package_reset(&fixture->package);
    hala_control_classic_report_reset(&fixture->report);
    hala_control_classic_margin_archive_reset(&fixture->margin_archive);
    hala_control_classic_frequency_record_reset(&fixture->frequency_record);
    hala_control_classic_object_reset(&fixture->control_object);
    hala_control_classic_acceptance_gate_reset(&fixture->acceptance_gate);
}

static hala_status_t classic_control_fixture_build(
    hala_control_classic_fixture_t* fixture)
{
    hala_status_t status = HALA_OK;
    const int64_t coeff_shape[1] = { 2 };
    const int64_t response_shape[1] = { 512 };
    const double numerator_data[2] = { 1.0, 0.5 };
    const double denominator_data[2] = { 1.0, 2.0 };
    const char* const interpretation_notes[] = {
        "Frozen acceptance contract exercised from the native C surface.",
        "Workspace-entry routing remains aligned with the public foundation freeze.",
    };
    hala_array_t* numerator = NULL;
    hala_array_t* denominator = NULL;
    hala_array_t* omega_rad_s = NULL;
    hala_array_t* magnitude_db = NULL;
    hala_array_t* phase_deg = NULL;
    hala_array_t* magnitude_abs = NULL;

    if (!fixture) {
        return HALA_ERR_NULL_PTR;
    }

    memset(fixture, 0, sizeof(*fixture));

    numerator = hala_array_from_data(numerator_data, 1, coeff_shape, HALA_F64);
    denominator = hala_array_from_data(denominator_data, 1, coeff_shape, HALA_F64);
    omega_rad_s = hala_array_linspace(0.1, 51.2, response_shape[0], HALA_F64);
    magnitude_db = hala_array_zeros(1, response_shape, HALA_F64);
    phase_deg = hala_array_zeros(1, response_shape, HALA_F64);
    magnitude_abs = hala_array_ones(1, response_shape, HALA_F64);
    if (!numerator || !denominator || !omega_rad_s || !magnitude_db ||
        !phase_deg || !magnitude_abs) {
        status = HALA_ERR_NULL_PTR;
        goto cleanup;
    }

    status = hala_control_classic_object_init_tf(
        &fixture->control_object,
        "classic_control_foundation_native_fixture",
        "hala.test.native",
        HALA_CONTROL_CLASSIC_WORKFLOW_MODEL_BOUNDARY,
        numerator,
        denominator,
        0.1,
        1,
        1,
        1,
        1,
        "native freeze validation boundary");
    if (status != HALA_OK) {
        goto cleanup;
    }

    hala_array_decref(numerator);
    numerator = NULL;
    hala_array_decref(denominator);
    denominator = NULL;

    status = hala_control_classic_frequency_record_init(
        &fixture->frequency_record,
        &fixture->control_object,
        omega_rad_s,
        magnitude_db,
        phase_deg,
        magnitude_abs,
        12.0);
    if (status != HALA_OK) {
        goto cleanup;
    }

    hala_array_decref(omega_rad_s);
    omega_rad_s = NULL;
    hala_array_decref(magnitude_db);
    magnitude_db = NULL;
    hala_array_decref(phase_deg);
    phase_deg = NULL;
    hala_array_decref(magnitude_abs);
    magnitude_abs = NULL;

    status = hala_control_classic_margin_archive_init(
        &fixture->margin_archive,
        &fixture->control_object,
        2.5,
        8.0,
        45.0,
        8.0,
        4.0,
        1,
        1);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_control_classic_report_init(
        &fixture->report,
        &fixture->control_object,
        "Native foundation packet remains complete and acceptance-ready.",
        "Workspace exposure is ready for desktop, scheduler, and project publication.",
        "control object boundary confirmed and frozen",
        "frequency response identification inputs prepared",
        "tuning configuration remains routed through the public freeze",
        interpretation_notes,
        2);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_control_classic_acceptance_gate_default(
        &fixture->acceptance_gate,
        &fixture->control_object,
        &fixture->frequency_record,
        &fixture->margin_archive,
        &fixture->report,
        120.0);
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_control_classic_result_package_init(
        &fixture->package,
        "classic_control_foundation_native_fixture_package",
        "hala.test.native",
        &fixture->control_object,
        &fixture->frequency_record,
        &fixture->margin_archive,
        &fixture->report,
        &fixture->acceptance_gate,
        "",
        "",
        "");
    if (status != HALA_OK) {
        goto cleanup;
    }

    status = hala_control_classic_workspace_entry_init(
        &fixture->workspace_entry,
        HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID,
        "hala.test.native",
        &fixture->package,
        NULL,
        NULL);
    if (status != HALA_OK) {
        goto cleanup;
    }

cleanup:
    if (numerator) {
        hala_array_decref(numerator);
    }
    if (denominator) {
        hala_array_decref(denominator);
    }
    if (omega_rad_s) {
        hala_array_decref(omega_rad_s);
    }
    if (magnitude_db) {
        hala_array_decref(magnitude_db);
    }
    if (phase_deg) {
        hala_array_decref(phase_deg);
    }
    if (magnitude_abs) {
        hala_array_decref(magnitude_abs);
    }
    if (status != HALA_OK) {
        classic_control_fixture_reset(fixture);
    }
    return status;
}

TEST(classic_control_foundation_metadata_is_frozen) {
    hala_control_classic_diagnostic_route_t route;
    hala_control_classic_workspace_route_contract_t route_contract;
    hala_control_classic_shared_foundation_reuse_point_t reuse_point;
    hala_control_classic_template_asset_t template_asset;
    hala_control_classic_public_sample_package_t sample_package;
    hala_control_classic_performance_baseline_case_t baseline_case;
    static const char* const expected_frozen_objects[] = {
        "control_object",
        "stability_margin_archive",
        "frequency_response_record",
        "explanation_report",
    };
    int32_t frozen_object_index;

    memset(&route, 0, sizeof(route));
    memset(&route_contract, 0, sizeof(route_contract));
    memset(&reuse_point, 0, sizeof(reuse_point));
    memset(&template_asset, 0, sizeof(template_asset));
    memset(&sample_package, 0, sizeof(sample_package));
    memset(&baseline_case, 0, sizeof(baseline_case));

    ASSERT_EQ(strcmp(hala_control_classic_diagnostic_contract_id(),
                     "classic_control_diagnostic_tags"),
              0);
    ASSERT_EQ(strcmp(hala_control_classic_diagnostic_contract_version(), "1.0.0"), 0);
    ASSERT_EQ(hala_control_classic_diagnostic_acceptance_note_count(), 6);
    ASSERT_EQ(hala_control_classic_workspace_entry_tag_count(), 3);
    ASSERT_EQ(hala_control_classic_workspace_route_tag_count(), 4);
    ASSERT_EQ(hala_control_classic_whole_machine_entry_target_count(), 3);
    ASSERT_EQ(hala_control_classic_diagnostic_route_count(), 3);
    ASSERT_EQ(hala_control_classic_workspace_route_contract_count(), 3);
    ASSERT_EQ(hala_control_classic_shared_foundation_reuse_point_count(), 5);
    ASSERT_EQ(hala_control_classic_template_asset_count(), 2);
    ASSERT_EQ(hala_control_classic_public_sample_package_count(), 4);
    ASSERT_EQ(hala_control_classic_performance_baseline_case_count(), 4);
    ASSERT_EQ(hala_control_classic_reference_profile_count(), 3);
    ASSERT_EQ(hala_control_classic_frozen_object_count(), 4);
    ASSERT_TRUE(hala_control_classic_public_capability_count() >= 15);
    ASSERT_TRUE(hala_control_classic_internal_validation_capability_count() >= 5);
    ASSERT_TRUE(hala_control_classic_frozen_object(-1) == NULL);
    ASSERT_EQ(strcmp(hala_control_classic_workspace_entry_id(),
                     HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID),
              0);
    ASSERT_EQ(strcmp(hala_control_classic_workspace_entry_asset_path(),
                     HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH),
              0);
    ASSERT_EQ(strcmp(hala_control_classic_performance_profile_id(),
                     "classic_control_cpu_baseline"),
              0);
    ASSERT_NOT_NULL(strstr(hala_control_classic_performance_measurement_policy(), "AVX2"));
    for (frozen_object_index = 0;
         frozen_object_index < hala_control_classic_frozen_object_count();
         ++frozen_object_index) {
        ASSERT_EQ(strcmp(hala_control_classic_frozen_object(frozen_object_index),
                         expected_frozen_objects[frozen_object_index]),
                  0);
    }
    ASSERT_TRUE(
        hala_control_classic_frozen_object(hala_control_classic_frozen_object_count()) == NULL);

    ASSERT_EQ(hala_control_classic_diagnostic_route_get(0, &route), HALA_OK);
    ASSERT_EQ(strcmp(route.route_id, "control.classic.desktop_workspace_entry"), 0);
    ASSERT_EQ(strcmp(route.target, "desktop_workspace"), 0);

    ASSERT_EQ(
        hala_control_classic_workspace_route_contract_find(
            "control.classic.project_space_entry",
            &route_contract),
        HALA_OK);
    ASSERT_EQ(strcmp(route_contract.display_name, "Project Space Entry"), 0);
    ASSERT_EQ(strcmp(route_contract.target, "project_space"), 0);
    ASSERT_EQ(route_contract.package_kind_count, 3);
    ASSERT_EQ(route_contract.required_object_count, 4);
    ASSERT_EQ(strcmp(route_contract.scheduler_lane, "hala.control.classic.foundation"), 0);
    ASSERT_TRUE(route_contract.public_route);

    ASSERT_EQ(
        hala_control_classic_shared_foundation_reuse_point_find(
            "shared_numeric_special_core",
            &reuse_point),
        HALA_OK);
    ASSERT_EQ(strcmp(reuse_point.foundation_owner, "numeric_and_special_function_core"), 0);
    ASSERT_EQ(strcmp(reuse_point.commitment, "public_freeze"), 0);
    ASSERT_EQ(
        strcmp(reuse_point.writeback_target,
               "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels"),
        0);

    ASSERT_EQ(
        hala_control_classic_template_asset_find(
            "classic_control_teaching_template",
            &template_asset),
        HALA_OK);
    ASSERT_EQ(strcmp(template_asset.reference_profile,
                     "matlab_control_system_toolbox_workflow_reference"),
              0);
    ASSERT_EQ(strcmp(template_asset.builder, "make_teaching_example_package"), 0);

    ASSERT_EQ(
        hala_control_classic_public_sample_package_find(
            "classic_control_tuning_cache_case_v1",
            &sample_package),
        HALA_OK);
    ASSERT_EQ(strcmp(sample_package.template_id, "classic_control_teaching_template"), 0);
    ASSERT_EQ(strcmp(sample_package.package_kind, "tuning_closed_loop_cache_package"), 0);
    ASSERT_EQ(sample_package.required_object_count, 4);
    ASSERT_EQ(sample_package.integration_target_count, 3);

    ASSERT_EQ(
        hala_control_classic_performance_baseline_case_find(
            "classic_control_tuning_cache_case_v1",
            &baseline_case),
        HALA_OK);
    ASSERT_EQ(strcmp(baseline_case.package_id, "8de75556231782c7"), 0);
    ASSERT_EQ(baseline_case.frequency_points, 512);
    ASSERT_NEAR(baseline_case.build_time_ms, 1.6827999997985899, 1e-12);
    PASS();
}

TEST(classic_control_foundation_acceptance_catalog_is_frozen) {
    hala_control_classic_workflow_contract_t workflow;
    hala_control_classic_acceptance_gate_spec_t gate_spec;
    hala_control_classic_acceptance_case_t acceptance_case;
    hala_control_classic_stage_deliverable_t deliverable;
    hala_control_classic_performance_baseline_case_t baseline_case;
    int32_t gate_index;
    int32_t lane_index;

    memset(&workflow, 0, sizeof(workflow));
    memset(&gate_spec, 0, sizeof(gate_spec));
    memset(&acceptance_case, 0, sizeof(acceptance_case));
    memset(&deliverable, 0, sizeof(deliverable));
    memset(&baseline_case, 0, sizeof(baseline_case));

    ASSERT_EQ(hala_control_classic_workflow_contract_count(), 3);
    ASSERT_EQ(hala_control_classic_acceptance_gate_spec_count(0), 4);
    ASSERT_EQ(hala_control_classic_acceptance_gate_spec_count(1), 3);
    ASSERT_EQ(hala_control_classic_acceptance_case_count(0), 4);
    ASSERT_EQ(hala_control_classic_acceptance_case_count(1), 4);
    ASSERT_EQ(hala_control_classic_stage_deliverable_count(), 7);

    ASSERT_EQ(
        hala_control_classic_workflow_contract_find(
            "object_loading_identification_data_prepare",
            &workflow),
        HALA_OK);
    ASSERT_EQ(strcmp(workflow.display_name,
                     "Object Loading and Identification Data Preparation"),
              0);
    ASSERT_EQ(workflow.required_object_count, 3);
    ASSERT_EQ(workflow.output_count, 2);
    ASSERT_EQ(strcmp(workflow.outputs[1], "bench_regression_sample_package"), 0);

    ASSERT_EQ(
        hala_control_classic_acceptance_gate_spec_find(
            "classic_control_package_path_gate",
            &gate_spec),
        HALA_OK);
    ASSERT_EQ(strcmp(gate_spec.dimension, "functional_completeness"), 0);
    ASSERT_EQ(strcmp(gate_spec.metric_id, "package_kind_coverage_ratio"), 0);
    ASSERT_EQ(strcmp(gate_spec.comparator, ">="), 0);
    ASSERT_FALSE(gate_spec.public_gate);
    ASSERT_EQ(gate_spec.evidence_asset_count, 3);

    ASSERT_EQ(
        hala_control_classic_acceptance_case_find(
            "classic_control_result_object_case_v1",
            &acceptance_case),
        HALA_OK);
    ASSERT_TRUE(acceptance_case.public_case);
    ASSERT_EQ(strcmp(acceptance_case.package_kind,
                     "control_identification_result_object_package"),
              0);
    ASSERT_EQ(strcmp(acceptance_case.template_id, "classic_control_teaching_template"), 0);
    ASSERT_EQ(strcmp(acceptance_case.builder, "make_result_object_foundation_package"), 0);
    ASSERT_EQ(acceptance_case.gate_id_count, 4);
    ASSERT_EQ(acceptance_case.workflow_lane_count, 2);

    ASSERT_EQ(
        hala_control_classic_performance_baseline_case_find(
            acceptance_case.case_id,
            &baseline_case),
        HALA_OK);
    ASSERT_TRUE(baseline_case.frequency_points >= 512);

    for (gate_index = 0; gate_index < acceptance_case.gate_id_count; ++gate_index) {
        ASSERT_EQ(
            hala_control_classic_acceptance_gate_spec_find(
                acceptance_case.gate_ids[gate_index],
                &gate_spec),
            HALA_OK);
        ASSERT_TRUE(gate_spec.threshold >= 0.0);
    }

    for (lane_index = 0; lane_index < acceptance_case.workflow_lane_count; ++lane_index) {
        ASSERT_EQ(
            hala_control_classic_workflow_contract_find(
                acceptance_case.workflow_lanes[lane_index],
                &workflow),
            HALA_OK);
        ASSERT_TRUE(workflow.output_count >= 1);
    }

    ASSERT_EQ(
        hala_control_classic_acceptance_case_get(1, 1, &acceptance_case),
        HALA_OK);
    ASSERT_TRUE(acceptance_case.public_case);
    ASSERT_EQ(strcmp(acceptance_case.case_id,
                     "classic_control_frequency_research_case_v1"),
              0);

    ASSERT_EQ(
        hala_control_classic_stage_deliverable_find(
            "foundation_public_samples",
            &deliverable),
        HALA_OK);
    ASSERT_EQ(strcmp(deliverable.category, "public_samples"), 0);
    ASSERT_EQ(strcmp(deliverable.asset_path,
                     "rsrc/hala-control/assets/classic_control_teaching_case_package.json"),
              0);
    ASSERT_EQ(deliverable.audience_count, 2);
    PASS();
}

TEST(classic_control_foundation_acceptance_reports_build_and_format) {
    hala_control_classic_acceptance_case_report_t report;
    hala_control_classic_acceptance_evaluation_t evaluation;
    char buffer[2048];

    memset(&report, 0, sizeof(report));
    memset(&evaluation, 0, sizeof(evaluation));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(hala_control_classic_acceptance_case_report_count(0), 4);
    ASSERT_EQ(hala_control_classic_acceptance_case_report_count(1), 3);

    ASSERT_EQ(
        hala_control_classic_acceptance_case_report_get(0, 1, &report),
        HALA_OK);
    ASSERT_TRUE(report.case_record.public_case);
    ASSERT_EQ(strcmp(report.case_record.case_id, "classic_control_teaching_case_v1"), 0);
    ASSERT_EQ(strcmp(report.baseline_case.package_id, "55b3731abcef3c3a"), 0);
    ASSERT_TRUE(report.template_asset_ready);
    ASSERT_TRUE(report.frozen_asset_ready);
    ASSERT_TRUE(report.public_sample_alignment);
    ASSERT_NEAR(report.workflow_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.package_kind_match_ratio, 1.0, 1e-12);
    ASSERT_EQ(report.failing_gate_count, 0);
    ASSERT_TRUE(report.passed);

    ASSERT_EQ(
        hala_control_classic_acceptance_case_report_find(
            "classic_control_result_object_case_v1",
            &report),
        HALA_OK);
    ASSERT_TRUE(report.case_record.public_case);
    ASSERT_EQ(strcmp(report.case_record.package_kind,
                     "control_identification_result_object_package"),
              0);
    ASSERT_TRUE(report.template_asset_ready);
    ASSERT_TRUE(report.frozen_asset_ready);
    ASSERT_TRUE(report.public_sample_alignment);
    ASSERT_EQ(report.failing_gate_count, 0);
    ASSERT_TRUE(report.passed);

    ASSERT_EQ(
        hala_control_classic_acceptance_case_report_format(
            &report,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "AcceptanceCase: classic_control_result_object_case_v1"));
    ASSERT_NOT_NULL(strstr(buffer, "Passed: yes"));

    ASSERT_EQ(hala_control_classic_acceptance_evaluation_build(0, &evaluation), HALA_OK);
    ASSERT_EQ(evaluation.case_report_count, 4);
    ASSERT_TRUE(evaluation.passed);
    ASSERT_EQ(evaluation.failing_gate_count, 0);
    ASSERT_NEAR(evaluation.minimum_functional_completeness, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.minimum_numeric_stability, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.maximum_build_time_ms, 7.21489999887126, 1e-12);
    ASSERT_NEAR(evaluation.workflow_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.package_kind_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.frozen_asset_ready_ratio, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.public_case_pass_ratio, 1.0, 1e-12);

    ASSERT_EQ(
        hala_control_classic_acceptance_evaluation_format(
            &evaluation,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "CaseReports: 4"));
    ASSERT_NOT_NULL(strstr(buffer, "Passed: yes"));

    ASSERT_EQ(hala_control_classic_acceptance_evaluation_build(1, &evaluation), HALA_OK);
    ASSERT_EQ(evaluation.case_report_count, 4);
    ASSERT_TRUE(evaluation.passed);
    ASSERT_EQ(evaluation.failing_gate_count, 0);
    ASSERT_NEAR(evaluation.workflow_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.package_kind_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.frozen_asset_ready_ratio, 1.0, 1e-12);
    ASSERT_NEAR(evaluation.public_case_pass_ratio, 1.0, 1e-12);

    ASSERT_EQ(
        hala_control_classic_acceptance_evaluation_format(
            &evaluation,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "PublicOnly: yes"));
    ASSERT_NOT_NULL(strstr(buffer, "Passed: yes"));
    PASS();
}

TEST(classic_control_acceptance_document_writers_materialize_text_outputs) {
    const char* root = "csrc/legacy/control/.tmp_acceptance_documents";
    char case_path[512];
    char evaluation_path[512];
    hala_control_classic_acceptance_case_report_t report;
    hala_control_classic_acceptance_evaluation_t evaluation;

    memset(case_path, 0, sizeof(case_path));
    memset(evaluation_path, 0, sizeof(evaluation_path));
    memset(&report, 0, sizeof(report));
    memset(&evaluation, 0, sizeof(evaluation));

    ASSERT_TRUE(
        classic_control_test_path_join(
            case_path,
            sizeof(case_path),
            root,
            "acceptance_case_report.txt"));
    ASSERT_TRUE(
        classic_control_test_path_join(
            evaluation_path,
            sizeof(evaluation_path),
            root,
            "acceptance_evaluation.txt"));

    classic_control_test_remove_file_if_exists(case_path);
    classic_control_test_remove_file_if_exists(evaluation_path);
    classic_control_test_remove_directory_if_exists(root);

    ASSERT_EQ(
        hala_control_classic_acceptance_case_report_find(
            "classic_control_result_object_case_v1",
            &report),
        HALA_OK);
    ASSERT_EQ(hala_control_classic_acceptance_evaluation_build(1, &evaluation), HALA_OK);

    ASSERT_EQ(
        hala_control_classic_write_acceptance_case_report_document(
            &report,
            case_path),
        HALA_OK);
    ASSERT_EQ(
        hala_control_classic_write_acceptance_evaluation_document(
            &evaluation,
            evaluation_path),
        HALA_OK);

    ASSERT_TRUE(
        classic_control_test_file_contains(
            case_path,
            "AcceptanceCase: classic_control_result_object_case_v1"));
    ASSERT_TRUE(classic_control_test_file_contains(case_path, "Passed: yes"));
    ASSERT_TRUE(classic_control_test_file_contains(evaluation_path, "PublicOnly: yes"));
    ASSERT_TRUE(classic_control_test_file_contains(evaluation_path, "Passed: yes"));

    classic_control_test_remove_file_if_exists(case_path);
    classic_control_test_remove_file_if_exists(evaluation_path);
    classic_control_test_remove_directory_if_exists(root);
    PASS();
}

TEST(classic_control_foundation_governance_metadata_is_frozen) {
    hala_control_classic_capability_commitment_t commitment;
    hala_control_classic_relationship_contract_t relationship;
    hala_control_classic_delivery_checklist_item_t delivery;
    hala_control_classic_user_role_profile_t role_profile;
    hala_control_classic_external_bridge_policy_t bridge_policy;
    hala_control_classic_external_bridge_t bridge;
    hala_control_classic_promotion_rule_t promotion_rule;

    memset(&commitment, 0, sizeof(commitment));
    memset(&relationship, 0, sizeof(relationship));
    memset(&delivery, 0, sizeof(delivery));
    memset(&role_profile, 0, sizeof(role_profile));
    memset(&bridge_policy, 0, sizeof(bridge_policy));
    memset(&bridge, 0, sizeof(bridge));
    memset(&promotion_rule, 0, sizeof(promotion_rule));

    ASSERT_EQ(hala_control_classic_capability_commitment_count(), 8);
    ASSERT_EQ(hala_control_classic_relationship_contract_count(), 9);
    ASSERT_EQ(hala_control_classic_delivery_checklist_item_count(), 7);
    ASSERT_EQ(hala_control_classic_user_role_profile_count(), 2);
    ASSERT_EQ(hala_control_classic_external_bridge_count(), 3);
    ASSERT_EQ(hala_control_classic_promotion_rule_count(), 5);

    ASSERT_EQ(
        hala_control_classic_capability_commitment_find(
            "shared_foundation_writeback_contracts",
            &commitment),
        HALA_OK);
    ASSERT_EQ(strcmp(commitment.mainline_decision_stage, "cross_module_coordination"), 0);
    ASSERT_EQ(strcmp(commitment.disposition, "public_commitment"), 0);
    ASSERT_EQ(commitment.covered_capability_count, 4);
    ASSERT_EQ(commitment.evidence_asset_count, 5);
    ASSERT_EQ(commitment.integration_target_count, 3);
    ASSERT_EQ(strcmp(commitment.covered_capabilities[3],
                     "classic_control_foundation_backflow_targets"),
              0);

    ASSERT_EQ(
        hala_control_classic_capability_commitment_find(
            "hardware_acceleration_validation_lanes",
            &commitment),
        HALA_OK);
    ASSERT_EQ(strcmp(commitment.commitment, "internal_validation"), 0);
    ASSERT_EQ(commitment.served_workflow_count, 2);
    ASSERT_EQ(commitment.integration_target_count, 0);

    ASSERT_EQ(
        hala_control_classic_relationship_contract_get(
            0,
            &relationship),
        HALA_OK);
    ASSERT_EQ(strcmp(relationship.relationship_id,
                     "classic_control_to_model_boundary_workflow"),
              0);
    ASSERT_EQ(
        hala_control_classic_relationship_contract_find(
            "classic_control_to_unified_runtime",
            &relationship),
        HALA_OK);
    ASSERT_EQ(strcmp(relationship.relationship_type, "shared_foundation_dependency"), 0);
    ASSERT_EQ(strcmp(relationship.counterpart_id, "unified_runtime_and_error_model"), 0);
    ASSERT_EQ(relationship.evidence_asset_count, 3);

    ASSERT_EQ(
        hala_control_classic_delivery_checklist_item_find(
            "foundation_documentation_delivery",
            &delivery),
        HALA_OK);
    ASSERT_EQ(strcmp(delivery.category, "documentation"), 0);
    ASSERT_EQ(delivery.asset_path_count, 1);
    ASSERT_EQ(delivery.acceptance_gate_count, 0);
    ASSERT_TRUE(delivery.ready);

    ASSERT_EQ(
        hala_control_classic_user_role_profile_get(
            1,
            &role_profile),
        HALA_OK);
    ASSERT_EQ(strcmp(role_profile.role_id, "control_system_application_researcher"), 0);
    ASSERT_EQ(role_profile.required_capability_count, 6);

    ASSERT_EQ(
        hala_control_classic_user_role_profile_find(
            "control_system_algorithm_engineer",
            &role_profile),
        HALA_OK);
    ASSERT_EQ(strcmp(role_profile.working_mode, "full_stack_formal_workflow"), 0);
    ASSERT_EQ(role_profile.required_capability_count, 7);
    ASSERT_EQ(role_profile.evidence_asset_count, 3);
    ASSERT_EQ(strcmp(role_profile.required_capabilities[4],
                     "classic_control_acceptance_evaluation"),
              0);

    ASSERT_EQ(hala_control_classic_external_bridge_policy_get(&bridge_policy), HALA_OK);
    ASSERT_NOT_NULL(strstr(bridge_policy.temporary_bridge_scope, "foundation_freeze"));
    ASSERT_NOT_NULL(strstr(bridge_policy.replacement_plan, "first_usable_capability"));
    ASSERT_NOT_NULL(strstr(bridge_policy.replacement_plan, "performance_closure"));
    ASSERT_NOT_NULL(strstr(bridge_policy.exit_condition, "legacy bridge scripts"));

    ASSERT_EQ(hala_control_classic_external_bridge_get(0, &bridge), HALA_OK);
    ASSERT_EQ(strcmp(bridge.bridge_id, "matlab_workflow_reference_bridge"), 0);
    ASSERT_EQ(strcmp(bridge.commitment, "internal_validation"), 0);
    ASSERT_NOT_NULL(strstr(bridge.upstream, "MATLAB"));

    ASSERT_EQ(
        hala_control_classic_external_bridge_find(
            "legacy_mat_csv_format_bridge",
            &bridge),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(bridge.scope, "foundation_freeze"));
    ASSERT_NOT_NULL(strstr(bridge.replacement_plan,
                           "bench_regression_sample_package"));
    ASSERT_NOT_NULL(strstr(bridge.exit_condition, "ad-hoc bridge scripts"));

    ASSERT_EQ(hala_control_classic_promotion_rule_get(1, &promotion_rule), HALA_OK);
    ASSERT_EQ(strcmp(promotion_rule.capability_id,
                     "tuning_closed_loop_cache_package"),
              0);
    ASSERT_EQ(strcmp(promotion_rule.target_stage, "first_usable_capability"), 0);

    ASSERT_EQ(
        hala_control_classic_promotion_rule_find(
            "cuda_identification_scan_lane",
            &promotion_rule),
        HALA_OK);
    ASSERT_EQ(strcmp(promotion_rule.current_commitment, "internal_validation"), 0);
    ASSERT_EQ(strcmp(promotion_rule.target_commitment, "mainline_ready"), 0);
    ASSERT_EQ(strcmp(promotion_rule.target_stage, "performance_closure"), 0);
    ASSERT_NOT_NULL(strstr(promotion_rule.condition, "gpu identification"));
    PASS();
}

TEST(classic_control_foundation_first_usable_readiness_report_is_quantified) {
    hala_control_classic_first_usable_readiness_report_t report;
    char buffer[2048];

    memset(&report, 0, sizeof(report));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(
        hala_control_classic_first_usable_readiness_report_get(&report),
        HALA_OK);
    ASSERT_EQ(strcmp(report.packet_id, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(strcmp(report.current_stage, "foundation_freeze"), 0);
    ASSERT_EQ(strcmp(report.target_stage, "first_usable_capability"), 0);
    ASSERT_NOT_NULL(strstr(report.target_stage_focus, "tuning-cache"));
    ASSERT_EQ(strcmp(report.status, "blocked"), 0);
    ASSERT_TRUE(report.foundation_ready);
    ASSERT_TRUE(report.acceptance_all_passed);
    ASSERT_NEAR(report.workflow_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.package_kind_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.frozen_asset_ready_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.public_case_pass_ratio, 1.0, 1e-12);
    ASSERT_EQ(report.public_capability_count, hala_control_classic_public_capability_count());
    ASSERT_EQ(report.internal_validation_capability_count,
              hala_control_classic_internal_validation_capability_count());
    ASSERT_EQ(report.deliverable_count, hala_control_classic_stage_deliverable_count());
    ASSERT_EQ(report.external_bridge_count, hala_control_classic_external_bridge_count());
    ASSERT_EQ(report.integration_target_count,
              hala_control_classic_workspace_route_contract_count());
    ASSERT_EQ(report.reference_profile_count, hala_control_classic_reference_profile_count());
    ASSERT_EQ(report.pending_promotion_capability_count, 2);
    ASSERT_TRUE(
        classic_control_text_table_contains(
            report.pending_promotion_capability_ids,
            report.pending_promotion_capability_count,
            "control_identification_result_object_package"));
    ASSERT_TRUE(
        classic_control_text_table_contains(
            report.pending_promotion_capability_ids,
            report.pending_promotion_capability_count,
            "tuning_closed_loop_cache_package"));
    ASSERT_EQ(report.blocking_bridge_count, 2);
    ASSERT_TRUE(
        classic_control_text_table_contains(
            report.blocking_bridge_ids,
            report.blocking_bridge_count,
            "matlab_workflow_reference_bridge"));
    ASSERT_TRUE(
        classic_control_text_table_contains(
            report.blocking_bridge_ids,
            report.blocking_bridge_count,
            "legacy_mat_csv_format_bridge"));
    ASSERT_EQ(report.missing_delivery_category_count, 0);
    ASSERT_EQ(report.blocking_reason_count, 1);
    ASSERT_TRUE(
        classic_control_text_table_contains(
            report.blocking_reasons,
            report.blocking_reason_count,
            "blocking_bridges"));

    ASSERT_EQ(
        hala_control_classic_first_usable_readiness_report_format(
            &report,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "Status: blocked"));
    ASSERT_NOT_NULL(strstr(buffer, "PendingPromotions: 2"));
    ASSERT_NOT_NULL(strstr(buffer, "BlockingBridge[0]:"));
    ASSERT_NOT_NULL(strstr(buffer, "BlockingReason[0]: blocking_bridges"));
    PASS();
}

TEST(classic_control_capability_promotion_statuses_explain_stage_boundary) {
    hala_control_classic_capability_promotion_status_t result_status;
    hala_control_classic_capability_promotion_status_t tuning_status;
    hala_control_classic_capability_promotion_status_t hardware_status;
    char buffer[2048];

    memset(&result_status, 0, sizeof(result_status));
    memset(&tuning_status, 0, sizeof(tuning_status));
    memset(&hardware_status, 0, sizeof(hardware_status));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(
        hala_control_classic_capability_promotion_status_count(
            "first_usable_capability"),
        2);
    ASSERT_EQ(
        hala_control_classic_capability_promotion_status_count(NULL),
        hala_control_classic_promotion_rule_count());

    ASSERT_EQ(
        hala_control_classic_capability_promotion_status_get(
            0,
            "first_usable_capability",
            &result_status),
        HALA_OK);
    ASSERT_EQ(
        strcmp(result_status.capability_id,
               "control_identification_result_object_package"),
        0);
    ASSERT_EQ(strcmp(result_status.status, "blocked"), 0);
    ASSERT_EQ(result_status.blocking_reason_count, 1);
    ASSERT_TRUE(
        classic_control_text_table_contains(
            result_status.blocking_reasons,
            result_status.blocking_reason_count,
            "blocking_bridges"));
    ASSERT_TRUE(
        classic_control_text_table_contains(
            result_status.blocking_bridge_ids,
            result_status.blocking_bridge_count,
            "matlab_workflow_reference_bridge"));

    ASSERT_EQ(
        hala_control_classic_capability_promotion_status_get(
            1,
            "first_usable_capability",
            &tuning_status),
        HALA_OK);
    ASSERT_EQ(strcmp(tuning_status.target_commitment, "mainline_ready"), 0);
    ASSERT_NOT_NULL(strstr(tuning_status.condition, "closed-loop cache"));

    ASSERT_EQ(
        hala_control_classic_capability_promotion_status_find(
            "cuda_identification_scan_lane",
            &hardware_status),
        HALA_OK);
    ASSERT_EQ(strcmp(hardware_status.status, "deferred_to_performance_closure"), 0);
    ASSERT_EQ(hardware_status.blocking_reason_count, 1);
    ASSERT_TRUE(
        classic_control_text_table_contains(
            hardware_status.blocking_reasons,
            hardware_status.blocking_reason_count,
            "target_stage_deferred"));

    ASSERT_EQ(
        hala_control_classic_capability_promotion_status_format(
            &hardware_status,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "CapabilityId: cuda_identification_scan_lane"));
    ASSERT_NOT_NULL(strstr(buffer, "Status: deferred_to_performance_closure"));
    ASSERT_NOT_NULL(strstr(buffer, "BlockingReason[0]: target_stage_deferred"));

    ASSERT_TRUE(
        hala_control_classic_capability_promotion_status_get(
            2,
            "first_usable_capability",
            &result_status) != HALA_OK);
    ASSERT_TRUE(
        hala_control_classic_capability_promotion_status_find(
            "missing_capability",
            &result_status) != HALA_OK);
    PASS();
}

TEST(classic_control_foundation_freeze_gate_report_is_quantified) {
    const char* root = "csrc/legacy/control/.tmp_foundation_freeze_gate_document";
    hala_control_classic_fixture_t fixture;
    hala_control_classic_foundation_freeze_gate_report_t report;
    hala_control_classic_foundation_freeze_gate_report_t blocked_report;
    char buffer[2048];
    char output_path[512];

    memset(&fixture, 0, sizeof(fixture));
    memset(&report, 0, sizeof(report));
    memset(&blocked_report, 0, sizeof(blocked_report));
    memset(buffer, 0, sizeof(buffer));
    memset(output_path, 0, sizeof(output_path));

    ASSERT_TRUE(
        classic_control_test_path_join(
            output_path,
            sizeof(output_path),
            root,
            "foundation_freeze_gate_report.txt"));
    classic_control_test_remove_file_if_exists(output_path);
    classic_control_test_remove_directory_if_exists(root);

    ASSERT_EQ(classic_control_fixture_build(&fixture), HALA_OK);
    ASSERT_EQ(
        hala_control_classic_foundation_freeze_gate_report_build(
            &fixture.workspace_entry,
            &report),
        HALA_OK);
    ASSERT_EQ(strcmp(report.packet_id, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(strcmp(report.stage_name, "foundation_freeze"), 0);
    ASSERT_TRUE(report.ready);
    ASSERT_EQ(strcmp(report.status, "ready"), 0);
    ASSERT_EQ(report.check_count, 6);
    ASSERT_EQ(report.failed_check_count, 0);
    ASSERT_NEAR(report.workflow_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.package_kind_coverage_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.frozen_asset_ready_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.diagnostic_contract_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.public_case_pass_ratio, 1.0, 1e-12);
    ASSERT_NEAR(report.route_contract_ready_ratio, 1.0, 1e-12);
    ASSERT_EQ(report.checked_asset_count, hala_control_classic_frozen_asset_count());
    ASSERT_EQ(report.route_contract_count,
              hala_control_classic_workspace_route_contract_count());
    ASSERT_TRUE(report.diagnostic_count >= report.check_count);

    ASSERT_EQ(
        hala_control_classic_foundation_freeze_gate_report_format(
            &report,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "Status: ready"));
    ASSERT_NOT_NULL(strstr(buffer, "Check[0]: acceptance_evaluation passed=yes"));
    ASSERT_NOT_NULL(strstr(buffer, "FailedChecks: 0"));
    ASSERT_NOT_NULL(strstr(buffer, "RouteContractReady: 1.000000"));

    ASSERT_EQ(
        hala_control_classic_write_foundation_freeze_gate_report_document(
            &report,
            output_path),
        HALA_OK);
    ASSERT_TRUE(classic_control_test_file_contains(output_path, "Status: ready"));
    ASSERT_TRUE(
        classic_control_test_file_contains(
            output_path,
            "Check[0]: acceptance_evaluation passed=yes"));

    fixture.workspace_entry.route_count -= 1;
    ASSERT_EQ(
        hala_control_classic_foundation_freeze_gate_report_build(
            &fixture.workspace_entry,
            &blocked_report),
        HALA_OK);
    ASSERT_FALSE(blocked_report.ready);
    ASSERT_TRUE(
        classic_control_text_table_contains(
            blocked_report.failed_check_ids,
            blocked_report.failed_check_count,
            "workspace_routes"));

    classic_control_fixture_reset(&fixture);
    classic_control_test_remove_file_if_exists(output_path);
    classic_control_test_remove_directory_if_exists(root);
    PASS();
}

TEST(classic_control_foundation_asset_bundle_is_frozen) {
    hala_control_classic_frozen_asset_descriptor_t descriptor;
    int32_t asset_index;
    int32_t other_index;
    int32_t saw_workspace_entry = 0;
    int32_t saw_default_acceptance = 0;

    memset(&descriptor, 0, sizeof(descriptor));

    ASSERT_EQ(hala_control_classic_frozen_asset_count(), 11);
    ASSERT_TRUE(hala_control_classic_foundation_asset_name(-1) == NULL);
    ASSERT_EQ(
        strcmp(
            hala_control_classic_frozen_asset_path_at(0),
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json"),
        0);
    ASSERT_EQ(strcmp(hala_control_classic_foundation_asset_name(0), "foundation_packet"), 0);
    ASSERT_EQ(
        strcmp(
            hala_control_classic_frozen_asset_path_at(10),
            "rsrc/hala-control/assets/classic_control_tuning_cache_case_package.json"),
        0);
    ASSERT_EQ(strcmp(hala_control_classic_foundation_asset_name(10), "tuning_cache_case_package"), 0);
    ASSERT_TRUE(hala_control_classic_frozen_asset_path_at(-1) == NULL);
    ASSERT_TRUE(
        hala_control_classic_frozen_asset_path_at(
            hala_control_classic_frozen_asset_count()) == NULL);
    ASSERT_TRUE(
        hala_control_classic_foundation_asset_name(
            hala_control_classic_frozen_asset_count()) == NULL);

    ASSERT_EQ(
        hala_control_classic_frozen_asset_descriptor_find(
            "classic_control_workspace_entry.json",
            &descriptor),
        HALA_OK);
    ASSERT_EQ(strcmp(descriptor.asset_id, "workspace_entry"), 0);
    ASSERT_EQ(strcmp(descriptor.file_asset, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH), 0);

    for (asset_index = 0; asset_index < hala_control_classic_frozen_asset_count(); ++asset_index) {
        const char* asset_name = hala_control_classic_foundation_asset_name(asset_index);
        const char* asset_path = hala_control_classic_frozen_asset_path_at(asset_index);
        ASSERT_NOT_NULL(asset_name);
        ASSERT_TRUE(asset_name[0] != '\0');
        ASSERT_NOT_NULL(asset_path);
        ASSERT_TRUE(asset_path[0] != '\0');
        ASSERT_EQ(
            hala_control_classic_frozen_asset_descriptor_get(asset_index, &descriptor),
            HALA_OK);
        ASSERT_EQ(strcmp(descriptor.asset_id, asset_name), 0);
        ASSERT_EQ(strcmp(descriptor.file_asset, asset_path), 0);
        if (strcmp(asset_path, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH) == 0) {
            saw_workspace_entry = 1;
        }
        if (strcmp(asset_path,
                   "rsrc/hala-control/assets/classic_control_default_acceptance.json") == 0) {
            saw_default_acceptance = 1;
        }
        for (other_index = asset_index + 1;
             other_index < hala_control_classic_frozen_asset_count();
             ++other_index) {
            ASSERT_TRUE(
                strcmp(asset_path,
                       hala_control_classic_frozen_asset_path_at(other_index)) != 0);
        }
    }

    ASSERT_TRUE(saw_workspace_entry);
    ASSERT_TRUE(saw_default_acceptance);
    PASS();
}

TEST(classic_control_foundation_sample_metadata_aligns_with_routes) {
    hala_control_classic_fixture_t fixture;
    hala_control_classic_template_asset_t template_asset;
    hala_control_classic_public_sample_package_t sample_package;
    hala_control_classic_performance_baseline_case_t baseline_case;
    hala_control_classic_workspace_route_contract_t route_contract;
    int32_t sample_index;
    int32_t object_index;
    int32_t target_index;

    memset(&fixture, 0, sizeof(fixture));
    memset(&template_asset, 0, sizeof(template_asset));
    memset(&sample_package, 0, sizeof(sample_package));
    memset(&baseline_case, 0, sizeof(baseline_case));
    memset(&route_contract, 0, sizeof(route_contract));

    ASSERT_EQ(classic_control_fixture_build(&fixture), HALA_OK);

    for (sample_index = 0;
         sample_index < hala_control_classic_public_sample_package_count();
         ++sample_index) {
        const hala_control_classic_entry_route_t* route;

        ASSERT_EQ(
            hala_control_classic_public_sample_package_get(sample_index, &sample_package),
            HALA_OK);
        ASSERT_EQ(
            hala_control_classic_template_asset_find(sample_package.template_id, &template_asset),
            HALA_OK);
        ASSERT_EQ(strcmp(template_asset.scenario, sample_package.scenario), 0);
        ASSERT_EQ(
            hala_control_classic_performance_baseline_case_find(sample_package.sample_id,
                                                                &baseline_case),
            HALA_OK);
        ASSERT_TRUE(baseline_case.frequency_points >= 512);
        ASSERT_TRUE(baseline_case.build_time_ms <= fixture.acceptance_gate.performance_budget_ms);

        for (target_index = 0; target_index < sample_package.integration_target_count; ++target_index) {
            int32_t matched_package_kind = 0;
            int32_t package_kind_index;
            ASSERT_EQ(strcmp(sample_package.integration_targets[target_index],
                             hala_control_classic_whole_machine_entry_target(target_index)),
                      0);
            route = classic_control_fixture_route_by_target(
                &fixture,
                sample_package.integration_targets[target_index]);
            ASSERT_NOT_NULL(route);
            ASSERT_EQ(
                hala_control_classic_workspace_route_contract_find(route->route_id, &route_contract),
                HALA_OK);
            ASSERT_EQ(strcmp(route_contract.target, route->entry_target), 0);
            ASSERT_EQ(strcmp(route_contract.project_family, route->project_family), 0);
            ASSERT_EQ(strcmp(route_contract.scheduler_lane, route->scheduler_lane), 0);
            ASSERT_TRUE(route_contract.public_route);
            for (package_kind_index = 0;
                 package_kind_index < route_contract.package_kind_count;
                 ++package_kind_index) {
                if (strcmp(route_contract.package_kinds[package_kind_index],
                           route->package_kind) == 0) {
                    matched_package_kind = 1;
                    break;
                }
            }
            ASSERT_TRUE(matched_package_kind);
            for (object_index = 0; object_index < sample_package.required_object_count; ++object_index) {
                ASSERT_TRUE(classic_control_route_has_required_object(
                    route,
                    sample_package.required_objects[object_index]));
            }
        }
    }

    classic_control_fixture_reset(&fixture);
    PASS();
}

TEST(classic_control_foundation_workspace_entry_validates_end_to_end) {
    hala_control_classic_fixture_t fixture;
    hala_control_classic_diagnostic_route_t route;
    char buffer[2048];

    memset(&fixture, 0, sizeof(fixture));
    memset(&route, 0, sizeof(route));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(classic_control_fixture_build(&fixture), HALA_OK);
    ASSERT_TRUE(fixture.acceptance_gate.overall_passed);
    ASSERT_EQ(fixture.acceptance_gate.note_count, 0);
    ASSERT_EQ(fixture.workspace_entry.route_count, 3);
    ASSERT_EQ(strcmp(fixture.workspace_entry.workspace_entry_id,
                     HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID),
              0);
    ASSERT_EQ(strcmp(fixture.package.identity.kind,
                     "control_identification_result_object_package"),
              0);

    ASSERT_EQ(hala_control_classic_package_validate(&fixture.package), HALA_OK);
    ASSERT_EQ(hala_control_classic_validate_diagnostic_contract(&fixture.package), HALA_OK);
    ASSERT_EQ(hala_control_classic_workspace_entry_validate(&fixture.workspace_entry), HALA_OK);
    ASSERT_EQ(hala_control_classic_foundation_freeze_validate(&fixture.workspace_entry), HALA_OK);
    ASSERT_TRUE(hala_control_classic_foundation_freeze_ready(&fixture.workspace_entry));

    ASSERT_EQ(hala_control_classic_diagnostic_route_get(2, &route), HALA_OK);
    ASSERT_EQ(strcmp(route.route_id, "control.classic.project_space_entry"), 0);
    ASSERT_EQ(strcmp(route.target, "project_space"), 0);
    ASSERT_EQ(strcmp(fixture.workspace_entry.routes[2].route_id, route.route_id), 0);

    ASSERT_EQ(hala_control_classic_report_format(&fixture.report, buffer, sizeof(buffer)), HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, "Acceptance gate passed."));
    ASSERT_NOT_NULL(strstr(buffer, "Native foundation packet remains complete"));

    ASSERT_EQ(
        hala_control_classic_workspace_entry_format(
            &fixture.workspace_entry,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID));
    ASSERT_NOT_NULL(strstr(buffer, "Routes: 3"));

    classic_control_fixture_reset(&fixture);
    PASS();
}

TEST(classic_control_tuning_package_freezes_controller_configuration_semantics) {
    hala_control_classic_fixture_t fixture;
    hala_control_classic_package_t tuning_package;

    memset(&fixture, 0, sizeof(fixture));
    memset(&tuning_package, 0, sizeof(tuning_package));

    ASSERT_EQ(classic_control_fixture_build(&fixture), HALA_OK);
    ASSERT_EQ(
        hala_control_classic_tuning_package_init(
            &tuning_package,
            "classic_control_tuning_native_fixture_package",
            "hala.test.native",
            &fixture.control_object,
            &fixture.frequency_record,
            &fixture.margin_archive,
            &fixture.report,
            &fixture.acceptance_gate,
            "P",
            "foundation_frozen_pid_seed",
            "unity_feedback_gain_seed",
            "servo_tuning_closed_loop_v1",
            "",
            "",
            ""),
        HALA_OK);
    ASSERT_EQ(hala_control_classic_package_validate(&tuning_package), HALA_OK);
    ASSERT_EQ(strcmp(tuning_package.identity.kind, "tuning_closed_loop_cache_package"), 0);
    ASSERT_EQ(strcmp(tuning_package.controller_kind, "P"), 0);
    ASSERT_EQ(strcmp(tuning_package.controller_configuration_state,
                     "foundation_frozen_pid_seed"),
              0);
    ASSERT_EQ(strcmp(tuning_package.controller_profile, "unity_feedback_gain_seed"), 0);
    ASSERT_EQ(strcmp(tuning_package.closed_loop_snapshot_id,
                     "servo_tuning_closed_loop_v1"),
              0);
    ASSERT_TRUE(
        classic_control_text_table_contains(
            tuning_package.package_focus,
            tuning_package.package_focus_count,
            "closed_loop_snapshot_ready"));
    classic_control_fixture_reset(&fixture);
    PASS();
}

TEST(classic_control_foundation_manifest_builds_and_formats) {
    hala_control_classic_foundation_manifest_t manifest;
    hala_control_classic_formal_object_t formal_object;
    hala_control_classic_formal_asset_pack_t formal_asset_pack;
    char buffer[2048];

    memset(&manifest, 0, sizeof(manifest));
    memset(&formal_object, 0, sizeof(formal_object));
    memset(&formal_asset_pack, 0, sizeof(formal_asset_pack));
    memset(buffer, 0, sizeof(buffer));

    ASSERT_EQ(strcmp(hala_control_classic_foundation_packet_id(),
                     HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID),
              0);
    ASSERT_EQ(strcmp(hala_control_classic_foundation_version_semantics(),
                     HALA_CONTROL_CLASSIC_FOUNDATION_VERSION_SEMANTICS),
              0);

    hala_control_classic_foundation_manifest_reset(&manifest);
    ASSERT_EQ(hala_control_classic_foundation_manifest_build(&manifest), HALA_OK);
    ASSERT_EQ(hala_control_classic_foundation_manifest_validate(&manifest), HALA_OK);

    ASSERT_EQ(strcmp(manifest.packet_id, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID), 0);
    ASSERT_EQ(strcmp(manifest.stage_name, "foundation_freeze"), 0);
    ASSERT_EQ(strcmp(manifest.version_semantics,
                     HALA_CONTROL_CLASSIC_FOUNDATION_VERSION_SEMANTICS),
              0);
    ASSERT_EQ(strcmp(manifest.workspace_entry_id, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID), 0);
    ASSERT_EQ(strcmp(manifest.workspace_entry_asset,
                     HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH),
              0);
    ASSERT_EQ(manifest.frozen_object_count, 4);
    ASSERT_EQ(manifest.public_capability_count,
              hala_control_classic_public_capability_count());
    ASSERT_EQ(manifest.internal_validation_capability_count,
              hala_control_classic_internal_validation_capability_count());
    ASSERT_EQ(manifest.formal_object_count, hala_control_classic_formal_object_count());
    ASSERT_EQ(manifest.formal_asset_pack_count,
              hala_control_classic_formal_asset_pack_count());
    ASSERT_EQ(manifest.route_count, hala_control_classic_workspace_route_contract_count());
    ASSERT_EQ(manifest.reference_profile_count, hala_control_classic_reference_profile_count());
    ASSERT_EQ(manifest.foundation_backflow_target_count,
              hala_control_classic_foundation_backflow_target_count());
    ASSERT_EQ(manifest.workflow_contract_count, hala_control_classic_workflow_contract_count());
    ASSERT_EQ(manifest.acceptance_gate_count,
              hala_control_classic_acceptance_gate_spec_count(0));
    ASSERT_EQ(manifest.public_acceptance_gate_count,
              hala_control_classic_acceptance_gate_spec_count(1));
    ASSERT_EQ(manifest.acceptance_case_count,
              hala_control_classic_acceptance_case_count(0));
    ASSERT_EQ(manifest.public_acceptance_case_count,
              hala_control_classic_acceptance_case_count(1));
    ASSERT_EQ(manifest.shared_foundation_reuse_point_count,
              hala_control_classic_shared_foundation_reuse_point_count());
    ASSERT_EQ(manifest.template_asset_count, hala_control_classic_template_asset_count());
    ASSERT_EQ(manifest.public_sample_package_count,
              hala_control_classic_public_sample_package_count());
    ASSERT_EQ(manifest.performance_baseline_case_count,
              hala_control_classic_performance_baseline_case_count());
    ASSERT_EQ(manifest.stage_deliverable_count,
              hala_control_classic_stage_deliverable_count());
    ASSERT_EQ(manifest.capability_commitment_count,
              hala_control_classic_capability_commitment_count());
    ASSERT_EQ(manifest.relationship_contract_count,
              hala_control_classic_relationship_contract_count());
    ASSERT_EQ(manifest.delivery_checklist_item_count,
              hala_control_classic_delivery_checklist_item_count());
    ASSERT_EQ(manifest.user_role_profile_count,
              hala_control_classic_user_role_profile_count());
    ASSERT_EQ(manifest.frozen_asset_count, hala_control_classic_frozen_asset_count());
    ASSERT_TRUE(manifest.foundation_ready);
    ASSERT_EQ(strcmp(manifest.formal_objects[0].object_id, "control_object"), 0);
    ASSERT_EQ(strcmp(manifest.routes[0].route_id, "control.classic.desktop_workspace_entry"), 0);

    ASSERT_EQ(hala_control_classic_formal_object_get(0, &formal_object), HALA_OK);
    ASSERT_EQ(strcmp(formal_object.object_id, "control_object"), 0);
    ASSERT_EQ(hala_control_classic_formal_object_find("explanation_report", &formal_object),
              HALA_OK);
    ASSERT_EQ(strcmp(formal_object.asset_path,
                     "control_identification_result_object_package/explanation_report"),
              0);
    ASSERT_EQ(hala_control_classic_formal_asset_pack_get(0, &formal_asset_pack), HALA_OK);
    ASSERT_EQ(strcmp(formal_asset_pack.pack_id,
                     "control_identification_result_object_package"),
              0);
    ASSERT_EQ(
        hala_control_classic_formal_asset_pack_find(
            "bench_regression_sample_package",
            &formal_asset_pack),
        HALA_OK);
    ASSERT_EQ(strcmp(formal_asset_pack.asset_path,
                     "bench_regression_sample_package"),
              0);

    ASSERT_EQ(
        hala_control_classic_foundation_manifest_format(
            &manifest,
            buffer,
            sizeof(buffer)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(buffer, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID));
    ASSERT_NOT_NULL(strstr(buffer, "Ready: yes"));
    ASSERT_NOT_NULL(strstr(buffer, "CapabilityCommitments: 8"));
    ASSERT_NOT_NULL(strstr(buffer, "RelationshipContracts: 9"));
    ASSERT_NOT_NULL(strstr(buffer, "DeliveryChecklist: 7"));
    ASSERT_NOT_NULL(strstr(buffer, "UserRoleProfiles: 2"));
    ASSERT_NOT_NULL(strstr(buffer, "Routes: 3"));
    ASSERT_NOT_NULL(strstr(buffer, "FrozenAssets: 11"));

    hala_control_classic_foundation_manifest_reset(&manifest);
    ASSERT_EQ(manifest.foundation_ready, 0);
    ASSERT_EQ(manifest.route_count, 0);
    ASSERT_EQ(manifest.packet_id[0], '\0');
    PASS();
}

TEST(classic_control_foundation_assets_can_be_materialized_to_scratch_root) {
    const char* root = "csrc/legacy/control/.tmp_foundation_assets";
    char path[512];
    int32_t index;
    int32_t written_count = 0;

    memset(path, 0, sizeof(path));
    classic_control_test_cleanup_materialized_root(root);

    ASSERT_EQ(
        hala_control_classic_write_foundation_assets(root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, hala_control_classic_frozen_asset_count());

    for (index = 0; index < hala_control_classic_frozen_asset_count(); ++index) {
        ASSERT_TRUE(
            classic_control_test_path_join(
                path,
                sizeof(path),
                root,
                hala_control_classic_frozen_asset_path_at(index)));
        ASSERT_TRUE(classic_control_test_file_exists(path));
    }

    ASSERT_TRUE(
        classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json"));
    ASSERT_TRUE(
        classic_control_test_file_contains(path, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID));

    ASSERT_TRUE(
        classic_control_test_path_join(
            path,
            sizeof(path),
            root,
            HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ASSET_PATH));
    ASSERT_TRUE(
        classic_control_test_file_contains(path, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID));

    classic_control_test_cleanup_materialized_root(root);
    PASS();
}

TEST(classic_control_foundation_single_asset_helpers_track_write_read_and_status) {
    const char* root = "csrc/legacy/control/.tmp_foundation_single_asset";
    char asset_root[512];
    char foundation_path[512];
    char workspace_path[512];
    char foundation_document[65536];
    char workspace_document[16384];
    char reformatted_foundation[131072];
    size_t foundation_len = 0u;
    size_t workspace_len = 0u;
    hala_control_classic_asset_status_t foundation_status;
    hala_control_classic_asset_status_t workspace_status;
    hala_control_classic_asset_status_t missing_status;

    memset(asset_root, 0, sizeof(asset_root));
    memset(foundation_path, 0, sizeof(foundation_path));
    memset(workspace_path, 0, sizeof(workspace_path));
    memset(foundation_document, 0, sizeof(foundation_document));
    memset(workspace_document, 0, sizeof(workspace_document));
    memset(reformatted_foundation, 0, sizeof(reformatted_foundation));
    memset(&foundation_status, 0, sizeof(foundation_status));
    memset(&workspace_status, 0, sizeof(workspace_status));
    memset(&missing_status, 0, sizeof(missing_status));

    classic_control_test_cleanup_materialized_root(root);
    ASSERT_TRUE(
        classic_control_test_path_join(asset_root, sizeof(asset_root), root, "rsrc/hala-control"));

    ASSERT_EQ(
        hala_control_classic_write_foundation_asset_document(
            "foundation_packet",
            root,
            foundation_path,
            sizeof(foundation_path)),
        HALA_OK);
    ASSERT_EQ(
        hala_control_classic_write_foundation_asset_document(
            "classic_control_workspace_entry.json",
            asset_root,
            workspace_path,
            sizeof(workspace_path)),
        HALA_OK);
    ASSERT_TRUE(classic_control_test_file_exists(foundation_path));
    ASSERT_TRUE(classic_control_test_file_exists(workspace_path));
    ASSERT_TRUE(classic_control_test_file_contains(foundation_path, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID));
    ASSERT_TRUE(classic_control_test_file_contains(workspace_path, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID));

    ASSERT_EQ(
        hala_control_classic_foundation_asset_document_read(
            "foundation_packet",
            root,
            foundation_document,
            sizeof(foundation_document),
            &foundation_len),
        HALA_OK);
    ASSERT_TRUE(foundation_len > 0u);
    ASSERT_NOT_NULL(strstr(foundation_document, HALA_CONTROL_CLASSIC_FOUNDATION_PACKET_ID));

    ASSERT_EQ(
        hala_control_classic_foundation_asset_document_read(
            "classic_control_workspace_entry.json",
            asset_root,
            workspace_document,
            sizeof(workspace_document),
            &workspace_len),
        HALA_OK);
    ASSERT_TRUE(workspace_len > 0u);
    ASSERT_NOT_NULL(strstr(workspace_document, HALA_CONTROL_CLASSIC_WORKSPACE_ENTRY_ID));

    ASSERT_EQ(
        hala_control_classic_foundation_asset_status("foundation_packet", root, &foundation_status),
        HALA_OK);
    ASSERT_EQ(
        hala_control_classic_foundation_asset_status(
            "classic_control_workspace_entry.json",
            asset_root,
            &workspace_status),
        HALA_OK);
    ASSERT_EQ(
        hala_control_classic_foundation_asset_status("default_acceptance", root, &missing_status),
        HALA_OK);

    ASSERT_EQ(strcmp(foundation_status.asset_id, "foundation_packet"), 0);
    ASSERT_TRUE(foundation_status.exists);
    ASSERT_TRUE(foundation_status.in_sync);
    ASSERT_EQ(foundation_status.drift_field_count, 0);
    ASSERT_EQ(strcmp(workspace_status.asset_id, "workspace_entry"), 0);
    ASSERT_TRUE(workspace_status.exists);
    ASSERT_TRUE(workspace_status.in_sync);
    ASSERT_EQ(workspace_status.drift_field_count, 0);

    ASSERT_TRUE(classic_control_test_indent_json_lines(
        foundation_document,
        reformatted_foundation,
        sizeof(reformatted_foundation)));
    ASSERT_TRUE(classic_control_test_write_text(
        foundation_path,
        reformatted_foundation));
    ASSERT_EQ(
        hala_control_classic_foundation_asset_status("foundation_packet", root, &foundation_status),
        HALA_OK);
    ASSERT_TRUE(foundation_status.exists);
    ASSERT_TRUE(foundation_status.in_sync);
    ASSERT_EQ(foundation_status.drift_field_count, 0);

    ASSERT_EQ(strcmp(missing_status.asset_id, "default_acceptance"), 0);
    ASSERT_FALSE(missing_status.exists);
    ASSERT_FALSE(missing_status.in_sync);
    ASSERT_EQ(missing_status.drift_field_count, 1);
    ASSERT_EQ(strcmp(missing_status.drift_fields[0], "missing"), 0);

    ASSERT_TRUE(classic_control_test_write_text(
        foundation_path,
        "drifted classic-control foundation packet\n"));
    ASSERT_EQ(
        hala_control_classic_foundation_asset_status("foundation_packet", root, &foundation_status),
        HALA_OK);
    ASSERT_TRUE(foundation_status.exists);
    ASSERT_FALSE(foundation_status.in_sync);
    ASSERT_EQ(foundation_status.drift_field_count, 1);
    ASSERT_EQ(strcmp(foundation_status.drift_fields[0], "document"), 0);

    ASSERT_TRUE(
        hala_control_classic_foundation_asset_document_read(
            "missing_asset",
            root,
            foundation_document,
            sizeof(foundation_document),
            &foundation_len) != HALA_OK);
    ASSERT_TRUE(
        hala_control_classic_foundation_asset_status("missing_asset", root, &foundation_status) !=
        HALA_OK);
    ASSERT_TRUE(
        hala_control_classic_write_foundation_asset_document(
            "missing_asset",
            root,
            foundation_path,
            sizeof(foundation_path)) != HALA_OK);

    classic_control_test_cleanup_materialized_root(root);
    PASS();
}

TEST(classic_control_foundation_asset_sync_report_batches_materialized_assets) {
    const char* root = "csrc/legacy/control/.tmp_foundation_asset_report";
    char foundation_path[512];
    char missing_path[512];
    char report_text[32768];
    hala_control_classic_asset_sync_report_t report;
    int32_t written_count = 0;
    int32_t index = 0;
    int32_t saw_missing_asset = 0;
    int32_t saw_drifted_asset = 0;

    memset(foundation_path, 0, sizeof(foundation_path));
    memset(missing_path, 0, sizeof(missing_path));
    memset(report_text, 0, sizeof(report_text));
    memset(&report, 0, sizeof(report));

    classic_control_test_cleanup_materialized_root(root);
    ASSERT_EQ(hala_control_classic_write_foundation_assets(root, &written_count), HALA_OK);
    ASSERT_EQ(written_count, hala_control_classic_frozen_asset_count());
    ASSERT_EQ(
        hala_control_classic_write_foundation_asset_document(
            "foundation_packet",
            root,
            foundation_path,
            sizeof(foundation_path)),
        HALA_OK);
    ASSERT_EQ(
        hala_control_classic_write_foundation_asset_document(
            "default_acceptance",
            root,
            missing_path,
            sizeof(missing_path)),
        HALA_OK);

    hala_control_classic_foundation_asset_sync_report_init(&report);
    ASSERT_EQ(hala_control_classic_verify_foundation_assets(root, &report), HALA_OK);
    ASSERT_EQ(
        hala_control_classic_foundation_asset_sync_report_validate(&report),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(report.root_path, "rsrc/hala-control"));
    ASSERT_EQ(report.checked_asset_count, hala_control_classic_frozen_asset_count());
    ASSERT_EQ(report.asset_status_count, report.checked_asset_count);
    ASSERT_TRUE(report.in_sync);
    ASSERT_EQ(report.missing_asset_count, 0);
    ASSERT_EQ(report.drifted_asset_count, 0);
    ASSERT_EQ(report.diagnostic_count, 1);
    ASSERT_EQ(strcmp(report.diagnostics[0].code, "HALA_CONTROL_RESOURCE_ASSETS_IN_SYNC"), 0);
    ASSERT_EQ(
        hala_control_classic_foundation_asset_sync_report_format(
            &report,
            report_text,
            sizeof(report_text)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(report_text, "RootPath: "));
    ASSERT_NOT_NULL(strstr(report_text, "CheckedAssets: "));
    ASSERT_NOT_NULL(strstr(report_text, "InSync: yes"));
    ASSERT_NOT_NULL(strstr(report_text, "AssetStatus[0]: "));

    ASSERT_TRUE(
        classic_control_test_write_text(
            foundation_path,
            "drifted classic-control foundation packet\n"));
    classic_control_test_remove_file_if_exists(missing_path);

    memset(&report, 0, sizeof(report));
    memset(report_text, 0, sizeof(report_text));
    ASSERT_EQ(hala_control_classic_verify_foundation_assets(root, &report), HALA_OK);
    ASSERT_EQ(
        hala_control_classic_foundation_asset_sync_report_validate(&report),
        HALA_OK);
    ASSERT_FALSE(report.in_sync);
    ASSERT_EQ(report.missing_asset_count, 1);
    ASSERT_EQ(report.drifted_asset_count, 2);
    ASSERT_EQ(report.diagnostic_count, 2);
    ASSERT_EQ(strcmp(report.diagnostics[0].code, "HALA_CONTROL_RESOURCE_ASSETS_MISSING"), 0);
    ASSERT_EQ(strcmp(report.diagnostics[1].code, "HALA_CONTROL_RESOURCE_ASSET_DRIFT"), 0);

    for (index = 0; index < report.asset_status_count; ++index) {
        const hala_control_classic_asset_status_t* status = &report.asset_statuses[index];

        if (strcmp(status->asset_id, "default_acceptance") == 0) {
            saw_missing_asset = 1;
            ASSERT_FALSE(status->exists);
            ASSERT_FALSE(status->in_sync);
            ASSERT_EQ(status->drift_field_count, 1);
            ASSERT_EQ(strcmp(status->drift_fields[0], "missing"), 0);
        }
        if (strcmp(status->asset_id, "foundation_packet") == 0) {
            saw_drifted_asset = 1;
            ASSERT_TRUE(status->exists);
            ASSERT_FALSE(status->in_sync);
            ASSERT_EQ(status->drift_field_count, 1);
            ASSERT_EQ(strcmp(status->drift_fields[0], "document"), 0);
        }
    }
    ASSERT_TRUE(saw_missing_asset);
    ASSERT_TRUE(saw_drifted_asset);

    ASSERT_EQ(
        hala_control_classic_foundation_asset_sync_report_format(
            &report,
            report_text,
            sizeof(report_text)),
        HALA_OK);
    ASSERT_NOT_NULL(strstr(report_text, "InSync: no"));
    ASSERT_NOT_NULL(strstr(report_text, "Missing[0]: "));
    ASSERT_NOT_NULL(strstr(report_text, "Drifted[0]: "));

    classic_control_test_cleanup_materialized_root(root);
    PASS();
}

TEST(classic_control_foundation_asset_sync_report_writer_materializes_text_output) {
    const char* root = "csrc/legacy/control/.tmp_foundation_asset_report_document";
    char report_path[512];
    hala_control_classic_asset_sync_report_t report;
    int32_t written_count = 0;

    memset(report_path, 0, sizeof(report_path));
    memset(&report, 0, sizeof(report));

    ASSERT_TRUE(
        classic_control_test_path_join(
            report_path,
            sizeof(report_path),
            root,
            "foundation_asset_sync.txt"));

    classic_control_test_remove_file_if_exists(report_path);
    classic_control_test_cleanup_materialized_root(root);

    ASSERT_EQ(hala_control_classic_write_foundation_assets(root, &written_count), HALA_OK);
    ASSERT_EQ(written_count, hala_control_classic_frozen_asset_count());
    hala_control_classic_foundation_asset_sync_report_init(&report);
    ASSERT_EQ(hala_control_classic_verify_foundation_assets(root, &report), HALA_OK);
    ASSERT_EQ(
        hala_control_classic_write_foundation_asset_sync_report_document(
            &report,
            report_path),
        HALA_OK);
    ASSERT_TRUE(classic_control_test_file_contains(report_path, "InSync: yes"));
    ASSERT_TRUE(classic_control_test_file_contains(report_path, "AssetStatus[0]: "));

    classic_control_test_remove_file_if_exists(report_path);
    classic_control_test_cleanup_materialized_root(root);
    PASS();
}

TEST(classic_control_foundation_writeback_document_helpers_materialize_engineering_docs) {
    const char* root = "csrc/legacy/control/.tmp_foundation_writeback_docs";
    const char* writeback_basename = "classic_control_error_model";
    char buffer[8192];
    char written_path[512];
    char expected_path[512];
    char document_root[512];
    char batch_path[512];
    size_t read_len = 0u;
    int32_t written_count = 0;

    memset(buffer, 0, sizeof(buffer));
    memset(written_path, 0, sizeof(written_path));
    memset(expected_path, 0, sizeof(expected_path));
    memset(document_root, 0, sizeof(document_root));
    memset(batch_path, 0, sizeof(batch_path));

    classic_control_test_cleanup_writeback_root(root);
    ASSERT_TRUE(
        classic_control_test_path_join(
            expected_path,
            sizeof(expected_path),
            root,
            "document_02/unified_runtime_and_error_model/classic_control_error_model"));
    ASSERT_TRUE(
        classic_control_test_path_join(
            document_root,
            sizeof(document_root),
            root,
            "document_02"));

    ASSERT_EQ(
        hala_control_classic_foundation_writeback_document_read(
            writeback_basename,
            buffer,
            sizeof(buffer),
            &read_len),
        HALA_OK);
    ASSERT_TRUE(read_len > 0u);
    ASSERT_NOT_NULL(strstr(buffer, "WritebackTarget: document_02/unified_runtime_and_error_model/classic_control_error_model"));
    ASSERT_NOT_NULL(strstr(buffer, "ReuseId: shared_runtime_error_model"));
    ASSERT_NOT_NULL(strstr(buffer, "FoundationOwner: unified_runtime_and_error_model"));
    ASSERT_NOT_NULL(strstr(buffer, "AlignmentNote: hala_runtime diagnostic context and unified error model"));

    ASSERT_EQ(
        hala_control_classic_write_foundation_writeback_document(
            writeback_basename,
            root,
            written_path,
            sizeof(written_path)),
        HALA_OK);
    ASSERT_EQ(strcmp(written_path, expected_path), 0);
    ASSERT_TRUE(classic_control_test_file_exists(written_path));
    ASSERT_TRUE(classic_control_test_file_contains(written_path, "ReuseId: shared_runtime_error_model"));

    memset(written_path, 0, sizeof(written_path));
    ASSERT_EQ(
        hala_control_classic_write_foundation_writeback_document(
            "document_02/unified_runtime_and_error_model/classic_control_error_model",
            document_root,
            written_path,
            sizeof(written_path)),
        HALA_OK);
    ASSERT_EQ(strcmp(written_path, expected_path), 0);

    ASSERT_EQ(
        hala_control_classic_write_foundation_writeback_documents(root, &written_count),
        HALA_OK);
    ASSERT_EQ(
        written_count,
        hala_control_classic_foundation_backflow_target_count());
    ASSERT_TRUE(
        classic_control_test_path_join(
            batch_path,
            sizeof(batch_path),
            root,
            "document_02/numeric_and_special_function_core/classic_control_frequency_margin_numeric_kernels"));
    ASSERT_TRUE(classic_control_test_file_exists(batch_path));
    ASSERT_TRUE(classic_control_test_file_contains(
        batch_path,
        "ReuseId: shared_numeric_special_core"));

    ASSERT_TRUE(
        hala_control_classic_foundation_writeback_document_read(
            "missing_target",
            buffer,
            sizeof(buffer),
            &read_len) != HALA_OK);
    ASSERT_TRUE(
        hala_control_classic_write_foundation_writeback_document(
            "missing_target",
            root,
            written_path,
            sizeof(written_path)) != HALA_OK);

    classic_control_test_cleanup_writeback_root(root);
    PASS();
}

TEST(classic_control_materialization_flow_uses_shared_memory_stats) {
    const char* root = "csrc/legacy/control/.tmp_foundation_assets_stats";
    hala_mem_stats_t before;
    hala_mem_stats_t after;
    int32_t written_count = 0;

    classic_control_test_cleanup_materialized_root(root);
    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(
        hala_control_classic_write_foundation_assets(root, &written_count),
        HALA_OK);
    ASSERT_EQ(written_count, hala_control_classic_frozen_asset_count());

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.alloc_count > before.alloc_count);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    ASSERT_TRUE(after.peak_bytes >= after.bytes_allocated);

    classic_control_test_cleanup_materialized_root(root);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_control_classic_freeze");
    RUN_TEST(classic_control_foundation_metadata_is_frozen);
    RUN_TEST(classic_control_foundation_acceptance_catalog_is_frozen);
    RUN_TEST(classic_control_foundation_acceptance_reports_build_and_format);
    RUN_TEST(classic_control_acceptance_document_writers_materialize_text_outputs);
    RUN_TEST(classic_control_foundation_governance_metadata_is_frozen);
    RUN_TEST(classic_control_foundation_first_usable_readiness_report_is_quantified);
    RUN_TEST(classic_control_capability_promotion_statuses_explain_stage_boundary);
    RUN_TEST(classic_control_foundation_freeze_gate_report_is_quantified);
    RUN_TEST(classic_control_foundation_asset_bundle_is_frozen);
    RUN_TEST(classic_control_foundation_sample_metadata_aligns_with_routes);
    RUN_TEST(classic_control_foundation_workspace_entry_validates_end_to_end);
    RUN_TEST(classic_control_foundation_manifest_builds_and_formats);
    RUN_TEST(classic_control_foundation_assets_can_be_materialized_to_scratch_root);
    RUN_TEST(classic_control_foundation_single_asset_helpers_track_write_read_and_status);
    RUN_TEST(classic_control_foundation_asset_sync_report_batches_materialized_assets);
    RUN_TEST(classic_control_foundation_asset_sync_report_writer_materializes_text_output);
    RUN_TEST(classic_control_foundation_writeback_document_helpers_materialize_engineering_docs);
    RUN_TEST(classic_control_materialization_flow_uses_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
