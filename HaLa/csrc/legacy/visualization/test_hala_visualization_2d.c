#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_visualization.h"

#include "../../include/hala_memory.h"
#include "../../tests/hala_test.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#include <direct.h>
#else
#include <unistd.h>
#endif

static void hala_visualization_2d_test_unique_path(
    char*       buffer,
    size_t      capacity,
    const char* prefix,
    const char* suffix)
{
    static unsigned long counter = 0u;
    unsigned long ticket = (unsigned long)time(NULL);

    if (buffer == NULL || capacity == 0u) {
        return;
    }

    ++counter;
    if (suffix == NULL) {
        suffix = "";
    }

    (void)snprintf(
        buffer,
        capacity,
        "./%s_%lu_%lu%s",
        prefix,
        ticket,
        counter,
        suffix);
}

static void hala_visualization_2d_test_join_path(
    char*       buffer,
    size_t      capacity,
    const char* root,
    const char* leaf)
{
    if (buffer == NULL || capacity == 0u) {
        return;
    }
    if (root == NULL || leaf == NULL) {
        buffer[0] = '\0';
        return;
    }

    (void)snprintf(buffer, capacity, "%s/%s", root, leaf);
}

static hala_dense_desc_t hala_visualization_2d_test_make_f64_desc(
    double*  data,
    int64_t  count)
{
    int64_t shape[1];

    shape[0] = count;
    return hala_dense_desc_create(data, HALA_SCALAR_F64, 1, shape);
}

static void hala_visualization_2d_test_copy_text(
    char*       buffer,
    size_t      capacity,
    const char* value)
{
    if (buffer == NULL || capacity == 0u) {
        return;
    }

    (void)snprintf(buffer, capacity, "%s", (value != NULL) ? value : "");
}

static hala_status_t hala_visualization_2d_test_build_preview_package(
    hala_visualization_2d_result_object_package_t* package,
    hala_visualization_2d_plot_kind_t             plot_kind,
    hala_visualization_2d_line_style_t            line_style,
    bool                                          legend_enabled,
    const char*                                   series_id,
    const char*                                   label,
    const char*                                   color_hex,
    double*                                       x_values,
    double*                                       y_values,
    uint32_t                                      point_count)
{
    hala_dense_desc_t x_desc;
    hala_dense_desc_t y_desc;
    hala_visualization_2d_series_binding_t binding;
    hala_visualization_2d_chart_object_t chart;
    hala_visualization_2d_axis_config_table_t axis_table;
    hala_visualization_2d_series_style_archive_t style_archive;
    hala_visualization_2d_series_style_entry_t style_entry;
    hala_visualization_2d_result_description_card_t description_card;

    if (package == NULL || x_values == NULL || y_values == NULL || point_count == 0u) {
        return HALA_ERR_INVALID_ARG;
    }

    x_desc = hala_visualization_2d_test_make_f64_desc(x_values, (int64_t)point_count);
    y_desc = hala_visualization_2d_test_make_f64_desc(y_values, (int64_t)point_count);

    memset(&binding, 0, sizeof(binding));
    memset(&chart, 0, sizeof(chart));
    memset(&axis_table, 0, sizeof(axis_table));
    memset(&style_archive, 0, sizeof(style_archive));
    memset(&style_entry, 0, sizeof(style_entry));
    memset(&description_card, 0, sizeof(description_card));
    memset(package, 0, sizeof(*package));

    if (hala_visualization_2d_series_binding_init(&binding, series_id, label, &x_desc, &y_desc) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d_chart_object_init(
            &chart,
            "vis2d_preview_semantics_chart",
            "Preview Semantics Chart",
            plot_kind,
            "x_axis",
            "y_axis") != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d_chart_object_add_series(&chart, &binding) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d_axis_config_table_init(
            &axis_table,
            "vis2d_preview_semantics_axis",
            "x",
            "y",
            HALA_VISUALIZATION_2D_AXIS_LINEAR,
            HALA_VISUALIZATION_2D_AXIS_LINEAR,
            NULL,
            NULL,
            false,
            legend_enabled,
            4u,
            "auto") != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d_series_style_archive_init(
            &style_archive,
            "vis2d_preview_semantics_styles",
            "hala.test.preview.semantic") != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    hala_visualization_2d_test_copy_text(style_entry.series_id, sizeof(style_entry.series_id), series_id);
    hala_visualization_2d_test_copy_text(style_entry.label, sizeof(style_entry.label), label);
    hala_visualization_2d_test_copy_text(style_entry.color_hex, sizeof(style_entry.color_hex), color_hex);
    hala_visualization_2d_test_copy_text(style_entry.marker, sizeof(style_entry.marker), "o");
    style_entry.line_style = line_style;
    style_entry.line_width = 1.75;
    style_entry.marker_size = 5.0;
    style_entry.alpha = 1.0;
    style_entry.z_index = 0;

    if (hala_visualization_2d_series_style_archive_add_entry(&style_archive, &style_entry) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d_result_description_card_init(
            &description_card,
            "vis2d_preview_semantics_card",
            "Preview Semantics Verification",
            "Renderer semantics verification package.",
            "Validates scatter and stem SVG behavior.",
            "unit_test") != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d_result_description_card_add_evidence(
            &description_card,
            "visual_regression_gallery/preview_semantics_check") != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d_result_object_package_init(
            package,
            "vis2d_preview_semantics_package",
            &chart,
            &axis_table,
            &style_archive,
            &description_card) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_visualization_2d_result_object_package_validate(package);
}

static bool hala_visualization_2d_test_file_exists(const char* path) {
    FILE* file;

    if (path == NULL) {
        return false;
    }

    file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }

    fclose(file);
    return true;
}

static bool hala_visualization_2d_test_file_contains(
    const char* path,
    const char* needle)
{
    FILE* file = NULL;
    char* buffer = NULL;
    long file_length = 0;
    size_t bytes_read = 0u;
    bool found = false;

    if (path == NULL || needle == NULL) {
        return false;
    }

    file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    if (fseek(file, 0L, SEEK_END) != 0) {
        fclose(file);
        return false;
    }

    file_length = ftell(file);
    if (file_length < 0) {
        fclose(file);
        return false;
    }
    if (fseek(file, 0L, SEEK_SET) != 0) {
        fclose(file);
        return false;
    }

    buffer = (char*)hala_alloc((size_t)file_length + 1u);
    if (buffer == NULL) {
        fclose(file);
        return false;
    }

    bytes_read = fread(buffer, 1u, (size_t)file_length, file);
    if (bytes_read != (size_t)file_length && ferror(file) != 0) {
        hala_free(buffer);
        fclose(file);
        return false;
    }

    buffer[bytes_read] = '\0';
    found = strstr(buffer, needle) != NULL;

    hala_free(buffer);
    fclose(file);
    return found;
}

static void hala_visualization_2d_test_remove_file_if_exists(const char* path) {
    if (path != NULL) {
        (void)remove(path);
    }
}

static void hala_visualization_2d_test_remove_dir_if_exists(const char* path) {
    if (path == NULL) {
        return;
    }

#if defined(_WIN32)
    (void)_rmdir(path);
#else
    (void)rmdir(path);
#endif
}

static void hala_visualization_2d_test_cleanup_acceptance_archive(
    const char* archive_root,
    const char* sample_id)
{
    static const char* result_files[] = {
        "chart_object.json",
        "result_description_card.json",
        "plot_result_package.json",
        "workflow_bundle.json"
    };
    static const char* scene_cache_files[] = {
        "axis_config_table.json",
        "series_style_archive.json",
        "plot_scene_cache.json"
    };
    static const char* gallery_files[] = {
        "acceptance_report.json",
        "gallery_entry.json",
        "sample_manifest.json",
        "regression_sample_pack.json",
        "plot_preview.svg"
    };
    static const char* validation_files[] = {
        "template_validation_report.json"
    };
    char sample_root[1536];
    char directory_path[1536];
    char file_path[1536];
    uint32_t i;

    hala_visualization_2d_test_join_path(sample_root, sizeof(sample_root), archive_root, sample_id);

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        sample_root,
        "visualization_result_object_pack");
    for (i = 0u; i < (uint32_t)(sizeof(result_files) / sizeof(result_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, result_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        sample_root,
        "render_scene_cache_pack");
    for (i = 0u; i < (uint32_t)(sizeof(scene_cache_files) / sizeof(scene_cache_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, scene_cache_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        sample_root,
        "visual_regression_gallery");
    for (i = 0u; i < (uint32_t)(sizeof(gallery_files) / sizeof(gallery_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, gallery_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        sample_root,
        "validation");
    for (i = 0u; i < (uint32_t)(sizeof(validation_files) / sizeof(validation_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, validation_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(file_path, sizeof(file_path), sample_root, "archive_manifest.json");
    hala_visualization_2d_test_remove_file_if_exists(file_path);
    hala_visualization_2d_test_remove_dir_if_exists(sample_root);
}

static void hala_visualization_2d_test_cleanup_result_object_archive(const char* root_path) {
    static const char* result_files[] = {
        "chart_object.json",
        "result_description_card.json",
        "plot_result_package.json"
    };
    static const char* scene_cache_files[] = {
        "axis_config_table.json",
        "series_style_archive.json",
        "plot_scene_cache.json"
    };
    static const char* gallery_files[] = {
        "acceptance_report.json",
        "gallery_entry.json",
        "plot_preview.svg"
    };
    static const char* validation_files[] = {
        "template_validation_report.json"
    };
    char directory_path[1536];
    char file_path[1536];
    uint32_t i;

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        root_path,
        "visualization_result_object_pack");
    for (i = 0u; i < (uint32_t)(sizeof(result_files) / sizeof(result_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, result_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        root_path,
        "render_scene_cache_pack");
    for (i = 0u; i < (uint32_t)(sizeof(scene_cache_files) / sizeof(scene_cache_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, scene_cache_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        root_path,
        "visual_regression_gallery");
    for (i = 0u; i < (uint32_t)(sizeof(gallery_files) / sizeof(gallery_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, gallery_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(
        directory_path,
        sizeof(directory_path),
        root_path,
        "validation");
    for (i = 0u; i < (uint32_t)(sizeof(validation_files) / sizeof(validation_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, validation_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);
}

static void hala_visualization_2d_test_cleanup_public_workspace_archive(const char* root_path) {
    static const char* root_files[] = {
        "archive_manifest.json",
        "asset_manifest.json",
        "formal_objects.json",
        "foundation_manifest.json",
        "foundation_packet.json",
        "foundation_readiness.json",
        "foundation_asset_validation_summary.json",
        "frozen_asset_alignment_report.json",
        "phase_progression.json",
        "first_usable_readiness_report.json",
        "stage_deliverables.json",
        "template_assets.json",
        "workspace_entry.json",
        "workspace_records.json"
    };
    static const char* asset_files[] = {
        "visualization_2d_acceptance_gates.json",
        "visualization_2d_acceptance_samples.json",
        "visualization_2d_capability_commitments.json",
        "visualization_2d_backflow_contract.json",
        "visualization_2d_relationship_contracts.json",
        "visualization_2d_diagnostic_contracts.json",
        "visualization_2d_external_bridge_plan.json",
        "visualization_2d_performance_baseline.json",
        "visualization_2d_foundation_freeze_manifest.json",
        "visualization_2d_workspace_templates.json"
    };
    static const char* public_sample_ids[] = {
        "vis2d_teaching_sample_case",
        "vis3d_reproduction_slice_case"
    };
    static const char* all_sample_ids[] = {
        "vis2d_teaching_sample_case",
        "vis3d_reproduction_slice_case",
        "vis2d_regression_gallery_case"
    };
    char file_path[1536];
    char directory_path[1536];
    uint32_t i;

    for (i = 0u; i < (uint32_t)(sizeof(root_files) / sizeof(root_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), root_path, root_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_cleanup_result_object_archive(root_path);

    hala_visualization_2d_test_join_path(directory_path, sizeof(directory_path), root_path, "assets");
    for (i = 0u; i < (uint32_t)(sizeof(asset_files) / sizeof(asset_files[0])); ++i) {
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, asset_files[i]);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(directory_path, sizeof(directory_path), root_path, "workflow_bundles");
    for (i = 0u; i < (uint32_t)(sizeof(all_sample_ids) / sizeof(all_sample_ids[0])); ++i) {
        char file_name[160];

        (void)snprintf(file_name, sizeof(file_name), "%s.json", all_sample_ids[i]);
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, file_name);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(directory_path, sizeof(directory_path), root_path, "sample_packs");
    for (i = 0u; i < (uint32_t)(sizeof(all_sample_ids) / sizeof(all_sample_ids[0])); ++i) {
        char file_name[160];

        (void)snprintf(file_name, sizeof(file_name), "%s.json", all_sample_ids[i]);
        hala_visualization_2d_test_join_path(file_path, sizeof(file_path), directory_path, file_name);
        hala_visualization_2d_test_remove_file_if_exists(file_path);
    }
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_join_path(directory_path, sizeof(directory_path), root_path, "samples");
    for (i = 0u; i < (uint32_t)(sizeof(public_sample_ids) / sizeof(public_sample_ids[0])); ++i) {
        hala_visualization_2d_test_cleanup_acceptance_archive(directory_path, public_sample_ids[i]);
    }
    hala_visualization_2d_test_cleanup_acceptance_archive(directory_path, "vis2d_regression_gallery_case");
    hala_visualization_2d_test_remove_dir_if_exists(directory_path);

    hala_visualization_2d_test_remove_dir_if_exists(root_path);
}

TEST(visualization_2d_foundation_packet_is_public_and_quantified) {
    const hala_visualization_2d_foundation_packet_t* packet =
        hala_visualization_2d_foundation_packet_view();

    ASSERT_NOT_NULL(packet);
    ASSERT_EQ(strcmp(packet->packet, HALA_VISUALIZATION_2D_FOUNDATION_PACKET), 0);
    ASSERT_EQ(packet->stage, HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(packet->formal_object_count, 4u);
    ASSERT_EQ(packet->acceptance_sample_count, 3u);
    ASSERT_EQ(packet->template_asset_count, 3u);
    ASSERT_EQ(packet->external_bridge_count, 0u);
    ASSERT_EQ(packet->public_capability_count, hala_visualization_2d_public_capability_count());
    PASS();
}

TEST(visualization_2d_workspace_and_readiness_views_are_public) {
    const hala_visualization_2d_workspace_entry_t* workspace =
        hala_visualization_2d_workspace_entry_view();
    const hala_visualization_2d_foundation_readiness_t* readiness =
        hala_visualization_2d_foundation_readiness_view();
    const hala_visualization_2d_first_usable_readiness_t* first_usable =
        hala_visualization_2d_first_usable_readiness_view();
    const hala_visualization_2d_phase_progression_step_t* first_usable_step =
        hala_visualization_2d_phase_progression_get(1u);

    ASSERT_NOT_NULL(workspace);
    ASSERT_NOT_NULL(readiness);
    ASSERT_NOT_NULL(first_usable);
    ASSERT_NOT_NULL(first_usable_step);
    ASSERT_EQ(strcmp(workspace->entry_id, HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID), 0);
    ASSERT_EQ(workspace->public_sample_id_count, hala_visualization_2d_public_sample_id_count());
    ASSERT_EQ(workspace->whole_machine_route_count, hala_visualization_2d_whole_machine_route_count());
    ASSERT_EQ(hala_visualization_2d_workspace_entry_validate(workspace), HALA_OK);
    ASSERT_EQ(hala_visualization_2d_foundation_readiness_validate(readiness), HALA_OK);
    ASSERT_EQ(hala_visualization_2d_first_usable_readiness_validate(first_usable), HALA_OK);
    ASSERT_EQ(hala_visualization_2d_external_bridge_count(), 0u);
    ASSERT_EQ(hala_visualization_2d_phase_progression_count(), 4u);
    ASSERT_EQ(first_usable_step->stage, HALA_VISUALIZATION_2D_STAGE_FIRST_USABLE_CAPABILITY);
    ASSERT_EQ(first_usable->target_stage, HALA_VISUALIZATION_2D_STAGE_FIRST_USABLE_CAPABILITY);
    ASSERT_EQ(strcmp(first_usable->pending_promotion_capability_ids[0], "external_bridge_exit_plan"), 0);
    ASSERT_EQ(first_usable->external_bridge_count, 0u);
    ASSERT_EQ(first_usable->blocking_bridge_count, 0u);
    ASSERT_EQ(first_usable->blocking_reason_count, 0u);
    ASSERT_EQ(strcmp(first_usable->status, "ready"), 0);
    ASSERT_TRUE(readiness->promotion_ready);
    PASS();
}

TEST(visualization_2d_performance_baseline_view_is_typed_and_lane_aligned) {
    const hala_visualization_2d_performance_baseline_t* baseline =
        hala_visualization_2d_performance_baseline_get();

    ASSERT_NOT_NULL(baseline);
    ASSERT_EQ(strcmp(baseline->object_type, "hala.visualization_2d_performance_baseline"), 0);
    ASSERT_EQ(strcmp(baseline->version_tag, HALA_VISUALIZATION_2D_VERSION_TAG), 0);
    ASSERT_EQ(baseline->stage, HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(baseline->baseline_profile_count, HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES);
    ASSERT_EQ(baseline->hardware_evaluation_lane_count, hala_visualization_2d_hardware_evaluation_lane_count());
    ASSERT_EQ(baseline->mainline_promotion_policy_count, HALA_VISUALIZATION_2D_MAX_PROMOTION_POLICIES);

    ASSERT_EQ(strcmp(baseline->baseline_profiles[0].profile_id, "foundation_frozen_cpu_baseline"), 0);
    ASSERT_EQ(strcmp(baseline->baseline_profiles[0].sample_id, "vis2d_teaching_sample_case"), 0);
    ASSERT_NEAR(baseline->baseline_profiles[1].peak_render_time_ms, 18.0, 1e-12);
    ASSERT_NEAR(baseline->baseline_profiles[2].regression_pass_rate, 1.0, 1e-12);
    ASSERT_EQ(strcmp(baseline->baseline_profiles[2].evidence_assets[1], "visual_regression_gallery/baseline_gallery"), 0);

    ASSERT_EQ(
        baseline->hardware_evaluation_lanes[0].current_commitment,
        HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION);
    ASSERT_EQ(
        baseline->hardware_evaluation_lanes[1].promotion_stage,
        HALA_VISUALIZATION_2D_STAGE_PERFORMANCE_CLOSURE);
    ASSERT_EQ(
        strcmp(
            baseline->hardware_evaluation_lanes[2].lane_id,
            hala_visualization_2d_hardware_evaluation_lane_get(2u)),
        0);
    ASSERT_TRUE(strstr(baseline->hardware_evaluation_lanes[2].promotion_rule, "whole-machine integration") != NULL);
    ASSERT_TRUE(strstr(baseline->mainline_promotion_policy[1], "diagnostic contracts") != NULL);
    PASS();
}

TEST(visualization_2d_asset_manifest_entries_are_public_and_resolved) {
    const char* expected_assets[] = {
        "visualization_2d_capability_commitments",
        "visualization_2d_backflow_contract",
        "visualization_2d_relationship_contracts",
        "visualization_2d_diagnostic_contracts",
        "visualization_2d_external_bridge_plan",
        "visualization_2d_performance_baseline",
    };
    uint32_t i;

    ASSERT_EQ(hala_visualization_2d_asset_count(), HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES);

    for (i = 0u; i < (uint32_t)(sizeof(expected_assets) / sizeof(expected_assets[0])); ++i) {
        const hala_visualization_2d_asset_manifest_entry_t* entry =
            hala_visualization_2d_asset_manifest_entry_find(expected_assets[i]);
        const char* asset_path = hala_visualization_2d_asset_path(expected_assets[i]);
        const char* version = hala_visualization_2d_asset_version(expected_assets[i]);
        const char* digest = hala_visualization_2d_asset_digest(expected_assets[i]);

        ASSERT_NOT_NULL(entry);
        ASSERT_NOT_NULL(asset_path);
        ASSERT_NOT_NULL(version);
        ASSERT_NOT_NULL(digest);
        ASSERT_EQ(strcmp(entry->asset_name, expected_assets[i]), 0);
        ASSERT_EQ(strcmp(version, HALA_VISUALIZATION_2D_VERSION_TAG), 0);
        ASSERT_EQ(strcmp(asset_path, entry->asset_path), 0);
        ASSERT_EQ(strcmp(digest, entry->digest), 0);
        ASSERT_TRUE(strstr(asset_path, ".json") != NULL);
        ASSERT_TRUE(strlen(digest) == 64u);
    }

    ASSERT_NOT_NULL(hala_visualization_2d_asset_manifest_entry_get(0u));
    ASSERT_TRUE(hala_visualization_2d_asset_manifest_entry_get(hala_visualization_2d_asset_count()) == NULL);
    ASSERT_TRUE(hala_visualization_2d_asset_path("visualization_2d_missing_asset") == NULL);
    PASS();
}

TEST(visualization_2d_foundation_asset_validation_summary_covers_frozen_assets) {
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary =
        hala_visualization_2d_foundation_asset_validation_summary_view();

    ASSERT_NOT_NULL(summary);
    ASSERT_EQ(hala_visualization_2d_foundation_asset_validation_summary_validate(summary), HALA_OK);
    ASSERT_EQ(strcmp(summary->version_tag, HALA_VISUALIZATION_2D_VERSION_TAG), 0);
    ASSERT_EQ(summary->stage, HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN);
    ASSERT_EQ(summary->asset_count, hala_visualization_2d_asset_count());
    ASSERT_EQ(summary->manifest_asset_count, hala_visualization_2d_asset_count());
    ASSERT_EQ(summary->public_capability_count, 7u);
    ASSERT_EQ(summary->internal_validation_capability_count, 7u);
    ASSERT_EQ(summary->public_sample_count, hala_visualization_2d_public_sample_id_count());
    ASSERT_EQ(summary->internal_validation_sample_count, 1u);
    ASSERT_EQ(summary->formal_object_count, 4u);
    ASSERT_EQ(summary->whole_machine_route_count, 3u);
    ASSERT_EQ(summary->acceptance_gate_dimension_count, 3u);
    ASSERT_EQ(summary->deliverable_category_count, 7u);
    ASSERT_EQ(strcmp(summary->public_capability_ids[0], "formal_chart_object"), 0);
    ASSERT_EQ(strcmp(summary->internal_validation_sample_ids[0], "vis2d_regression_gallery_case"), 0);
    ASSERT_EQ(strcmp(summary->formal_object_ids[0], "chart_object"), 0);
    ASSERT_EQ(strcmp(summary->formal_object_ids[3], "result_description_card"), 0);
    ASSERT_EQ(strcmp(summary->whole_machine_route_ids[0], "desktop_shell.workspace"), 0);
    ASSERT_EQ(strcmp(summary->whole_machine_route_ids[2], "project_space"), 0);
    ASSERT_EQ(strcmp(summary->preview_surface_id, "native_svg_preview_surface"), 0);
    ASSERT_EQ(strcmp(summary->preview_surface_asset, "visual_regression_gallery/plot_preview.svg"), 0);
    ASSERT_TRUE(summary->checks.manifest_assets_registered);
    ASSERT_TRUE(summary->checks.governance_assets_registered);
    ASSERT_TRUE(summary->checks.supporting_assets_registered);
    ASSERT_TRUE(summary->checks.public_capabilities_frozen);
    ASSERT_TRUE(summary->checks.internal_validation_capabilities_frozen);
    ASSERT_TRUE(summary->checks.acceptance_dimensions_frozen);
    ASSERT_TRUE(summary->checks.public_samples_frozen);
    ASSERT_TRUE(summary->checks.deliverable_categories_complete);
    ASSERT_TRUE(summary->checks.bridge_governance_frozen);
    ASSERT_TRUE(summary->checks.formal_objects_frozen);
    ASSERT_TRUE(summary->checks.whole_machine_routes_frozen);
    ASSERT_TRUE(summary->checks.preview_surface_routed);
    ASSERT_EQ(summary->missing_assets.manifest_asset_count, 0u);
    ASSERT_EQ(summary->missing_assets.governance_asset_count, 0u);
    ASSERT_EQ(summary->missing_assets.supporting_asset_count, 0u);
    ASSERT_TRUE(summary->passed);
    PASS();
}

TEST(visualization_2d_frozen_asset_alignment_report_covers_frozen_assets) {
    const hala_visualization_2d_frozen_asset_alignment_report_t* report =
        hala_visualization_2d_frozen_asset_alignment_report_view();

    ASSERT_NOT_NULL(report);
    ASSERT_EQ(hala_visualization_2d_frozen_asset_alignment_report_validate(report), HALA_OK);
    ASSERT_EQ(strcmp(report->version_tag, HALA_VISUALIZATION_2D_VERSION_TAG), 0);
    ASSERT_EQ(report->checked_asset_count, hala_visualization_2d_asset_count());
    ASSERT_EQ(report->aligned_asset_count, hala_visualization_2d_asset_count());
    ASSERT_EQ(report->missing_asset_count, 0u);
    ASSERT_EQ(report->unexpected_asset_count, 0u);
    ASSERT_EQ(report->drifted_asset_count, 0u);
    ASSERT_EQ(strcmp(report->checked_assets[0], "visualization_2d_acceptance_gates"), 0);
    ASSERT_EQ(strcmp(report->aligned_assets[9], "visualization_2d_workspace_templates"), 0);
    ASSERT_TRUE(report->passed);
    PASS();
}

TEST(visualization_2d_acceptance_sample_runtime_objects_are_queryable) {
    hala_visualization_2d_result_object_package_t package;
    hala_visualization_2d_acceptance_report_t report;
    const hala_visualization_2d_acceptance_sample_t* sample =
        hala_visualization_2d_acceptance_sample_find("vis2d_teaching_sample_case");

    memset(&package, 0, sizeof(package));
    memset(&report, 0, sizeof(report));

    ASSERT_NOT_NULL(sample);
    ASSERT_EQ(strcmp(sample->sample_id, "vis2d_teaching_sample_case"), 0);
    ASSERT_EQ(hala_visualization_2d_acceptance_sample_package_init(sample->sample_id, &package), HALA_OK);
    ASSERT_EQ(hala_visualization_2d_result_object_package_validate(&package), HALA_OK);
    ASSERT_EQ(package.chart_object.series_count, 2u);
    ASSERT_EQ(package.workspace_target_count, 3u);
    ASSERT_EQ(hala_visualization_2d_acceptance_sample_report_init(sample->sample_id, &report), HALA_OK);
    ASSERT_EQ(strcmp(report.package_id, package.package_id), 0);
    ASSERT_EQ(report.evaluation_count, 3u);
    ASSERT_TRUE(report.passed);
    PASS();
}

TEST(visualization_2d_result_description_card_runtime_alignment_is_frozen_and_archived) {
    const char* sample_id = "vis2d_teaching_sample_case";
    hala_visualization_2d_result_object_package_t package;
    char archive_root[512];
    char card_path[1024];

    memset(&package, 0, sizeof(package));

    ASSERT_EQ(
        hala_visualization_2d_acceptance_sample_package_init(sample_id, &package),
        HALA_OK);
    ASSERT_EQ(package.description_card.runtime_alignment_count, HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT);
    ASSERT_EQ(strcmp(package.description_card.runtime_alignment[0], "runtime.error_model"), 0);
    ASSERT_EQ(strcmp(package.description_card.runtime_alignment[1], "runtime.diagnostic_tags"), 0);
    ASSERT_EQ(
        strcmp(
            package.description_card.runtime_alignment[HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT - 1u],
            "numeric.special_function_core"),
        0);
    ASSERT_EQ(hala_visualization_2d_result_object_package_validate(&package), HALA_OK);

    hala_visualization_2d_test_unique_path(
        archive_root,
        sizeof(archive_root),
        "tmp_vis2d_card_alignment",
        "");
    ASSERT_EQ(hala_visualization_2d_archive_acceptance_sample(sample_id, archive_root), HALA_OK);

    hala_visualization_2d_test_join_path(
        card_path,
        sizeof(card_path),
        archive_root,
        "vis2d_teaching_sample_case/visualization_result_object_pack/result_description_card.json");
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(card_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(card_path, "\"runtime_alignment\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(card_path, "\"runtime.error_model\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(card_path, "\"runtime.diagnostic_tags\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(card_path, "\"numeric.special_function_core\""));

    hala_visualization_2d_test_cleanup_acceptance_archive(archive_root, sample_id);
    hala_visualization_2d_test_remove_dir_if_exists(archive_root);
    PASS();
}

TEST(visualization_2d_workflow_bundle_and_regression_pack_are_queryable) {
    hala_visualization_2d_workflow_bundle_t bundle;
    hala_visualization_2d_regression_sample_pack_t sample_pack;
    const hala_visualization_2d_acceptance_sample_t* sample =
        hala_visualization_2d_acceptance_sample_find("vis3d_reproduction_slice_case");

    memset(&bundle, 0, sizeof(bundle));
    memset(&sample_pack, 0, sizeof(sample_pack));

    ASSERT_NOT_NULL(sample);
    ASSERT_EQ(
        hala_visualization_2d_acceptance_sample_workflow_bundle_init(
            sample->sample_id,
            0u,
            NULL,
            NULL,
            &bundle),
        HALA_OK);
    ASSERT_EQ(
        hala_visualization_2d_acceptance_sample_regression_sample_pack_init(
            sample->sample_id,
            0u,
            NULL,
            NULL,
            &sample_pack),
        HALA_OK);

    ASSERT_EQ(strcmp(bundle.sample_id, sample->sample_id), 0);
    ASSERT_EQ(strcmp(bundle.workflow_id, sample->workflow_id), 0);
    ASSERT_EQ(bundle.status, HALA_OK);
    ASSERT_EQ(bundle.integration_target_count, 3u);
    ASSERT_EQ(
        strcmp(bundle.scene_cache_package.chart_id, bundle.result_object_package.chart_object.chart_id),
        0);
    ASSERT_TRUE(bundle.acceptance_report.passed);

    ASSERT_EQ(strcmp(sample_pack.sample_id, sample->sample_id), 0);
    ASSERT_EQ(sample_pack.workflow_bundle_count, 1u);
    ASSERT_EQ(strcmp(sample_pack.workflow_bundles[0].sample_id, sample->sample_id), 0);
    ASSERT_EQ(sample_pack.public_example, sample->public_example);
    ASSERT_EQ(sample_pack.status, HALA_OK);
    PASS();
}

TEST(visualization_2d_workflow_bundle_and_regression_pack_views_filter_internal_samples) {
    const hala_visualization_2d_workflow_bundle_t* all_bundle0 =
        hala_visualization_2d_workflow_bundle_get(0u, false);
    const hala_visualization_2d_workflow_bundle_t* all_bundle1 =
        hala_visualization_2d_workflow_bundle_get(1u, false);
    const hala_visualization_2d_workflow_bundle_t* all_bundle2 =
        hala_visualization_2d_workflow_bundle_get(2u, false);
    const hala_visualization_2d_workflow_bundle_t* public_bundle0 =
        hala_visualization_2d_workflow_bundle_get(0u, true);
    const hala_visualization_2d_workflow_bundle_t* public_bundle1 =
        hala_visualization_2d_workflow_bundle_get(1u, true);
    const hala_visualization_2d_regression_sample_pack_t* all_pack2 =
        hala_visualization_2d_regression_sample_pack_get(2u, false);
    const hala_visualization_2d_regression_sample_pack_t* public_pack1 =
        hala_visualization_2d_regression_sample_pack_get(1u, true);

    ASSERT_EQ(hala_visualization_2d_workflow_bundle_count(false), 3u);
    ASSERT_EQ(hala_visualization_2d_workflow_bundle_count(true), 2u);
    ASSERT_EQ(hala_visualization_2d_regression_sample_pack_count(false), 3u);
    ASSERT_EQ(hala_visualization_2d_regression_sample_pack_count(true), 2u);

    ASSERT_NOT_NULL(all_bundle0);
    ASSERT_NOT_NULL(all_bundle1);
    ASSERT_NOT_NULL(all_bundle2);
    ASSERT_NOT_NULL(public_bundle0);
    ASSERT_NOT_NULL(public_bundle1);
    ASSERT_NOT_NULL(all_pack2);
    ASSERT_NOT_NULL(public_pack1);

    ASSERT_EQ(strcmp(all_bundle0->sample_id, "vis2d_teaching_sample_case"), 0);
    ASSERT_EQ(strcmp(all_bundle1->sample_id, "vis3d_reproduction_slice_case"), 0);
    ASSERT_EQ(strcmp(all_bundle2->sample_id, "vis2d_regression_gallery_case"), 0);
    ASSERT_EQ(strcmp(public_bundle0->sample_id, "vis2d_teaching_sample_case"), 0);
    ASSERT_EQ(strcmp(public_bundle1->sample_id, "vis3d_reproduction_slice_case"), 0);
    ASSERT_EQ(strcmp(all_pack2->sample_id, "vis2d_regression_gallery_case"), 0);
    ASSERT_EQ(strcmp(public_pack1->sample_id, "vis3d_reproduction_slice_case"), 0);

    ASSERT_TRUE(!all_pack2->public_example);
    ASSERT_TRUE(public_pack1->public_example);
    ASSERT_TRUE(hala_visualization_2d_workflow_bundle_get(2u, true) == NULL);
    ASSERT_TRUE(hala_visualization_2d_regression_sample_pack_get(2u, true) == NULL);
    PASS();
}

TEST(visualization_2d_direct_archive_rejects_mismatched_companion_assets) {
    const char* sample_id = "vis2d_teaching_sample_case";
    hala_visualization_2d_result_object_package_t package;
    hala_visualization_2d_scene_cache_package_t scene_cache_package;
    hala_visualization_2d_acceptance_report_t acceptance_report;
    char bad_scene_root[512];
    char bad_report_root[512];
    char chart_path[1024];
    char report_path[1024];

    memset(&package, 0, sizeof(package));
    memset(&scene_cache_package, 0, sizeof(scene_cache_package));
    memset(&acceptance_report, 0, sizeof(acceptance_report));

    ASSERT_EQ(
        hala_visualization_2d_acceptance_sample_package_init(sample_id, &package),
        HALA_OK);
    ASSERT_EQ(
        hala_visualization_2d_acceptance_sample_scene_cache_package_init(
            sample_id,
            0u,
            NULL,
            NULL,
            &scene_cache_package),
        HALA_OK);
    ASSERT_EQ(
        hala_visualization_2d_acceptance_sample_report_init(sample_id, &acceptance_report),
        HALA_OK);

    hala_visualization_2d_test_unique_path(
        bad_scene_root,
        sizeof(bad_scene_root),
        "tmp_vis2d_archive_bad_scene",
        "");
    hala_visualization_2d_test_join_path(
        chart_path,
        sizeof(chart_path),
        bad_scene_root,
        "visualization_result_object_pack/chart_object.json");
    (void)snprintf(
        scene_cache_package.chart_id,
        sizeof(scene_cache_package.chart_id),
        "%s",
        "wrong_chart_id");
    ASSERT_EQ(
        hala_visualization_2d_archive_result_object_package(
            &package,
            &scene_cache_package,
            NULL,
            bad_scene_root),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(!hala_visualization_2d_test_file_exists(chart_path));

    hala_visualization_2d_test_unique_path(
        bad_report_root,
        sizeof(bad_report_root),
        "tmp_vis2d_archive_bad_report",
        "");
    hala_visualization_2d_test_join_path(
        report_path,
        sizeof(report_path),
        bad_report_root,
        "visual_regression_gallery/acceptance_report.json");
    (void)snprintf(
        acceptance_report.package_id,
        sizeof(acceptance_report.package_id),
        "%s",
        "wrong_package_id");
    ASSERT_EQ(
        hala_visualization_2d_archive_result_object_package(
            &package,
            NULL,
            &acceptance_report,
            bad_report_root),
        HALA_ERR_INVALID_ARG);
    ASSERT_TRUE(!hala_visualization_2d_test_file_exists(report_path));

    hala_visualization_2d_test_remove_dir_if_exists(bad_scene_root);
    hala_visualization_2d_test_remove_dir_if_exists(bad_report_root);
    PASS();
}

TEST(visualization_2d_preview_and_acceptance_archive_emit_expected_files) {
    const char* sample_id = "vis2d_teaching_sample_case";
    char preview_path[512];
    char archive_root[512];
    char chart_object_path[1024];
    char axis_config_path[1024];
    char style_archive_path[1024];
    char description_card_path[1024];
    char result_package_path[1024];
    char scene_cache_path[1024];
    char acceptance_report_path[1024];
    char workflow_bundle_path[1024];
    char preview_archive_path[1024];
    char template_validation_path[1024];
    char gallery_entry_path[1024];
    char sample_manifest_path[1024];
    char manifest_path[1024];

    hala_visualization_2d_test_unique_path(
        preview_path,
        sizeof(preview_path),
        "tmp_vis2d_preview",
        ".svg");
    hala_visualization_2d_test_unique_path(
        archive_root,
        sizeof(archive_root),
        "tmp_vis2d_archive",
        "");

    ASSERT_EQ(
        hala_visualization_2d_acceptance_sample_preview_svg_write(
            sample_id,
            preview_path,
            960u,
            540u),
        HALA_OK);
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(preview_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_path, "<svg"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_path, "sin(x)"));

    ASSERT_EQ(
        hala_visualization_2d_archive_acceptance_sample(sample_id, archive_root),
        HALA_OK);

    hala_visualization_2d_test_join_path(
        workflow_bundle_path,
        sizeof(workflow_bundle_path),
        archive_root,
        "vis2d_teaching_sample_case/visualization_result_object_pack/workflow_bundle.json");
    hala_visualization_2d_test_join_path(
        chart_object_path,
        sizeof(chart_object_path),
        archive_root,
        "vis2d_teaching_sample_case/visualization_result_object_pack/chart_object.json");
    hala_visualization_2d_test_join_path(
        axis_config_path,
        sizeof(axis_config_path),
        archive_root,
        "vis2d_teaching_sample_case/render_scene_cache_pack/axis_config_table.json");
    hala_visualization_2d_test_join_path(
        style_archive_path,
        sizeof(style_archive_path),
        archive_root,
        "vis2d_teaching_sample_case/render_scene_cache_pack/series_style_archive.json");
    hala_visualization_2d_test_join_path(
        description_card_path,
        sizeof(description_card_path),
        archive_root,
        "vis2d_teaching_sample_case/visualization_result_object_pack/result_description_card.json");
    hala_visualization_2d_test_join_path(
        result_package_path,
        sizeof(result_package_path),
        archive_root,
        "vis2d_teaching_sample_case/visualization_result_object_pack/plot_result_package.json");
    hala_visualization_2d_test_join_path(
        scene_cache_path,
        sizeof(scene_cache_path),
        archive_root,
        "vis2d_teaching_sample_case/render_scene_cache_pack/plot_scene_cache.json");
    hala_visualization_2d_test_join_path(
        acceptance_report_path,
        sizeof(acceptance_report_path),
        archive_root,
        "vis2d_teaching_sample_case/visual_regression_gallery/acceptance_report.json");
    hala_visualization_2d_test_join_path(
        preview_archive_path,
        sizeof(preview_archive_path),
        archive_root,
        "vis2d_teaching_sample_case/visual_regression_gallery/plot_preview.svg");
    hala_visualization_2d_test_join_path(
        template_validation_path,
        sizeof(template_validation_path),
        archive_root,
        "vis2d_teaching_sample_case/validation/template_validation_report.json");
    hala_visualization_2d_test_join_path(
        gallery_entry_path,
        sizeof(gallery_entry_path),
        archive_root,
        "vis2d_teaching_sample_case/visual_regression_gallery/gallery_entry.json");
    hala_visualization_2d_test_join_path(
        sample_manifest_path,
        sizeof(sample_manifest_path),
        archive_root,
        "vis2d_teaching_sample_case/visual_regression_gallery/sample_manifest.json");
    hala_visualization_2d_test_join_path(
        manifest_path,
        sizeof(manifest_path),
        archive_root,
        "vis2d_teaching_sample_case/archive_manifest.json");

    ASSERT_TRUE(hala_visualization_2d_test_file_exists(chart_object_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(axis_config_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(style_archive_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(description_card_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(result_package_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(scene_cache_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(acceptance_report_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(workflow_bundle_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(preview_archive_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(template_validation_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(gallery_entry_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(sample_manifest_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(manifest_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        chart_object_path,
        "\"integration_targets\": [\"desktop_shell.workspace\", \"task_scheduler\", \"project_space\"]"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        chart_object_path,
        "\"shared_runtime_alignment\": [\"runtime.error_model\", \"runtime.diagnostic_tags\", \"memory.object_pool\", \"array.tensor_sparse_container\", \"numeric.special_function_core\"]"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        chart_object_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        chart_object_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        axis_config_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        axis_config_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        style_archive_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        style_archive_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        description_card_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        description_card_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        result_package_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        result_package_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        scene_cache_path,
        "\"integration_targets\": [\"desktop_shell.workspace\", \"task_scheduler\", \"project_space\"]"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        scene_cache_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        scene_cache_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        acceptance_report_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        acceptance_report_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(workflow_bundle_path, sample_id));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workflow_bundle_path,
        "\"diagnostics\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workflow_bundle_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_archive_path, "<svg"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        template_validation_path,
        "\"template_asset\": \"assets/visualization_2d_workspace_templates.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        template_validation_path,
        "\"passed\": true"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        gallery_entry_path,
        "\"template_validation_asset\": \"validation/template_validation_report.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        sample_manifest_path,
        "\"template_validation_report_asset\": \"validation/template_validation_report.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(manifest_path, "\"workflow_bundle\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(manifest_path, "\"plot_preview\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        manifest_path,
        "\"template_validation_report\": \"validation/template_validation_report.json\""));

    hala_visualization_2d_test_remove_file_if_exists(preview_path);
    hala_visualization_2d_test_cleanup_acceptance_archive(archive_root, sample_id);
    hala_visualization_2d_test_remove_dir_if_exists(archive_root);
    PASS();
}

TEST(visualization_2d_foundation_archive_emits_manifest_for_reuse) {
    char foundation_root[512];
    char archive_manifest_path[1024];
    char asset_manifest_path[1024];
    char external_bridge_plan_path[1024];
    char foundation_validation_summary_path[1024];
    char frozen_asset_alignment_report_path[1024];
    char formal_objects_path[1024];

    hala_visualization_2d_test_unique_path(
        foundation_root,
        sizeof(foundation_root),
        "tmp_vis2d_foundation_archive",
        "");

    ASSERT_EQ(hala_visualization_2d_archive_foundation(foundation_root), HALA_OK);

    hala_visualization_2d_test_join_path(
        archive_manifest_path,
        sizeof(archive_manifest_path),
        foundation_root,
        "archive_manifest.json");
    hala_visualization_2d_test_join_path(
        asset_manifest_path,
        sizeof(asset_manifest_path),
        foundation_root,
        "asset_manifest.json");
    hala_visualization_2d_test_join_path(
        external_bridge_plan_path,
        sizeof(external_bridge_plan_path),
        foundation_root,
        "assets/visualization_2d_external_bridge_plan.json");
    hala_visualization_2d_test_join_path(
        foundation_validation_summary_path,
        sizeof(foundation_validation_summary_path),
        foundation_root,
        "foundation_asset_validation_summary.json");
    hala_visualization_2d_test_join_path(
        frozen_asset_alignment_report_path,
        sizeof(frozen_asset_alignment_report_path),
        foundation_root,
        "frozen_asset_alignment_report.json");
    hala_visualization_2d_test_join_path(
        formal_objects_path,
        sizeof(formal_objects_path),
        foundation_root,
        "formal_objects.json");

    ASSERT_TRUE(hala_visualization_2d_test_file_exists(archive_manifest_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(asset_manifest_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(external_bridge_plan_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(foundation_validation_summary_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(frozen_asset_alignment_report_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(formal_objects_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"object_type\": \"hala.visualization_2d_foundation_archive_manifest\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"version_tag\": \"" HALA_VISUALIZATION_2D_VERSION_TAG "\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"stage\": \"foundation_frozen\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"visualization_2d_external_bridge_plan\": \"assets/visualization_2d_external_bridge_plan.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"visualization_2d_workspace_templates\": \"assets/visualization_2d_workspace_templates.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"asset_manifest\": \"assets/asset_manifest.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"foundation_readiness\": \"foundation_readiness.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"foundation_asset_validation_summary\": \"foundation_asset_validation_summary.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"frozen_asset_alignment_report\": \"frozen_asset_alignment_report.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"phase_progression\": \"phase_progression.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"first_usable_readiness_report\": \"first_usable_readiness_report.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        archive_manifest_path,
        "\"archive_entry_count\": 22"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        foundation_validation_summary_path,
        "\"passed\": true"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        frozen_asset_alignment_report_path,
        "\"passed\": true"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(asset_manifest_path, "\"assets\": ["));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        asset_manifest_path,
        "\"asset_name\": \"visualization_2d_external_bridge_plan\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(formal_objects_path, "\"formal_objects\": ["));

    hala_visualization_2d_test_cleanup_public_workspace_archive(foundation_root);
    PASS();
}

TEST(visualization_2d_preview_svg_renders_scatter_without_polyline_connections) {
    hala_visualization_2d_result_object_package_t package;
    double x_values[] = { 0.0, 1.0, 2.0, 3.0 };
    double y_values[] = { 1.5, 0.5, 1.0, 2.0 };
    char preview_path[512];

    ASSERT_EQ(
        hala_visualization_2d_test_build_preview_package(
            &package,
            HALA_VISUALIZATION_2D_PLOT_SCATTER,
            HALA_VISUALIZATION_2D_LINE_SOLID,
            false,
            "scatter_series",
            "scatter series",
            "#1188cc",
            x_values,
            y_values,
            4u),
        HALA_OK);

    hala_visualization_2d_test_unique_path(
        preview_path,
        sizeof(preview_path),
        "tmp_vis2d_scatter_preview",
        ".svg");

    ASSERT_EQ(
        hala_visualization_2d_preview_svg_write(&package, preview_path, 640u, 480u),
        HALA_OK);
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(preview_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_path, "<circle"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_path, "fill=\"#1188cc\""));
    ASSERT_TRUE(!hala_visualization_2d_test_file_contains(
        preview_path,
        "<polyline fill=\"none\" stroke=\"#1188cc\""));

    hala_visualization_2d_test_remove_file_if_exists(preview_path);
    PASS();
}

TEST(visualization_2d_preview_svg_renders_stem_series_without_polyline_path) {
    hala_visualization_2d_result_object_package_t package;
    double x_values[] = { 0.0, 1.0, 2.0, 3.0 };
    double y_values[] = { 0.8, 1.4, 0.6, 1.8 };
    char preview_path[512];

    ASSERT_EQ(
        hala_visualization_2d_test_build_preview_package(
            &package,
            HALA_VISUALIZATION_2D_PLOT_LINE,
            HALA_VISUALIZATION_2D_LINE_STEM,
            false,
            "stem_series",
            "stem series",
            "#aa5500",
            x_values,
            y_values,
            4u),
        HALA_OK);

    hala_visualization_2d_test_unique_path(
        preview_path,
        sizeof(preview_path),
        "tmp_vis2d_stem_preview",
        ".svg");

    ASSERT_EQ(
        hala_visualization_2d_preview_svg_write(&package, preview_path, 640u, 480u),
        HALA_OK);
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(preview_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_path, "stroke=\"#aa5500\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_path, "<circle"));
    ASSERT_TRUE(!hala_visualization_2d_test_file_contains(
        preview_path,
        "<polyline fill=\"none\" stroke=\"#aa5500\""));

    hala_visualization_2d_test_remove_file_if_exists(preview_path);
    PASS();
}

TEST(visualization_2d_preview_svg_omits_nonfinite_projected_points) {
    hala_visualization_2d_result_object_package_t package;
    double x_values[] = { 0.0, 1.0, 2.0, 3.0 };
    double y_values[] = { 1.0, NAN, INFINITY, 4.0 };
    char preview_path[512];

    ASSERT_EQ(
        hala_visualization_2d_test_build_preview_package(
            &package,
            HALA_VISUALIZATION_2D_PLOT_LINE,
            HALA_VISUALIZATION_2D_LINE_SOLID,
            false,
            "nonfinite_series",
            "nonfinite series",
            "#227755",
            x_values,
            y_values,
            4u),
        HALA_OK);

    hala_visualization_2d_test_unique_path(
        preview_path,
        sizeof(preview_path),
        "tmp_vis2d_nonfinite_preview",
        ".svg");

    ASSERT_EQ(
        hala_visualization_2d_preview_svg_write(&package, preview_path, 640u, 480u),
        HALA_OK);
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(preview_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(preview_path, "<circle"));
    ASSERT_TRUE(!hala_visualization_2d_test_file_contains(preview_path, "nan"));
    ASSERT_TRUE(!hala_visualization_2d_test_file_contains(preview_path, "inf"));

    hala_visualization_2d_test_remove_file_if_exists(preview_path);
    PASS();
}

TEST(visualization_2d_public_workspace_archive_filters_internal_samples) {
    char workspace_root[512];
    char workspace_manifest_path[1024];
    char workspace_records_path[1024];
    char asset_manifest_path[1024];
    char phase_progression_path[1024];
    char first_usable_readiness_path[1024];
    char foundation_validation_summary_path[1024];
    char frozen_asset_alignment_report_path[1024];
    char workspace_package_path[1024];
    char workspace_scene_cache_path[1024];
    char workspace_preview_path[1024];
    char workspace_template_validation_path[1024];
    char teaching_bundle_path[1024];
    char internal_bundle_path[1024];
    char reproduction_pack_path[1024];
    char reproduction_manifest_path[1024];

    hala_visualization_2d_test_unique_path(
        workspace_root,
        sizeof(workspace_root),
        "tmp_vis2d_workspace",
        "");

    ASSERT_EQ(hala_visualization_2d_archive_workspace(workspace_root, true), HALA_OK);

    hala_visualization_2d_test_join_path(
        workspace_manifest_path,
        sizeof(workspace_manifest_path),
        workspace_root,
        "archive_manifest.json");
    hala_visualization_2d_test_join_path(
        workspace_records_path,
        sizeof(workspace_records_path),
        workspace_root,
        "workspace_records.json");
    hala_visualization_2d_test_join_path(
        asset_manifest_path,
        sizeof(asset_manifest_path),
        workspace_root,
        "asset_manifest.json");
    hala_visualization_2d_test_join_path(
        phase_progression_path,
        sizeof(phase_progression_path),
        workspace_root,
        "phase_progression.json");
    hala_visualization_2d_test_join_path(
        first_usable_readiness_path,
        sizeof(first_usable_readiness_path),
        workspace_root,
        "first_usable_readiness_report.json");
    hala_visualization_2d_test_join_path(
        foundation_validation_summary_path,
        sizeof(foundation_validation_summary_path),
        workspace_root,
        "foundation_asset_validation_summary.json");
    hala_visualization_2d_test_join_path(
        frozen_asset_alignment_report_path,
        sizeof(frozen_asset_alignment_report_path),
        workspace_root,
        "frozen_asset_alignment_report.json");
    hala_visualization_2d_test_join_path(
        workspace_package_path,
        sizeof(workspace_package_path),
        workspace_root,
        "visualization_result_object_pack/plot_result_package.json");
    hala_visualization_2d_test_join_path(
        workspace_scene_cache_path,
        sizeof(workspace_scene_cache_path),
        workspace_root,
        "render_scene_cache_pack/plot_scene_cache.json");
    hala_visualization_2d_test_join_path(
        workspace_preview_path,
        sizeof(workspace_preview_path),
        workspace_root,
        "visual_regression_gallery/plot_preview.svg");
    hala_visualization_2d_test_join_path(
        workspace_template_validation_path,
        sizeof(workspace_template_validation_path),
        workspace_root,
        "validation/template_validation_report.json");
    hala_visualization_2d_test_join_path(
        teaching_bundle_path,
        sizeof(teaching_bundle_path),
        workspace_root,
        "workflow_bundles/vis2d_teaching_sample_case.json");
    hala_visualization_2d_test_join_path(
        internal_bundle_path,
        sizeof(internal_bundle_path),
        workspace_root,
        "workflow_bundles/vis2d_regression_gallery_case.json");
    hala_visualization_2d_test_join_path(
        reproduction_pack_path,
        sizeof(reproduction_pack_path),
        workspace_root,
        "sample_packs/vis3d_reproduction_slice_case.json");
    hala_visualization_2d_test_join_path(
        reproduction_manifest_path,
        sizeof(reproduction_manifest_path),
        workspace_root,
        "samples/vis3d_reproduction_slice_case/archive_manifest.json");

    ASSERT_TRUE(hala_visualization_2d_test_file_exists(workspace_manifest_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(workspace_records_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(asset_manifest_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(phase_progression_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(first_usable_readiness_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(foundation_validation_summary_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(frozen_asset_alignment_report_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(workspace_package_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(workspace_scene_cache_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(workspace_preview_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(workspace_template_validation_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(teaching_bundle_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(reproduction_pack_path));
    ASSERT_TRUE(hala_visualization_2d_test_file_exists(reproduction_manifest_path));
    ASSERT_TRUE(!hala_visualization_2d_test_file_exists(internal_bundle_path));

    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "vis2d_teaching_sample_case"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "vis3d_reproduction_slice_case"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "\"phase_progression\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "\"first_usable_readiness_report\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "\"template_validation_report\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "\"result_object_package\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "\"scene_cache_package\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "\"preview_surface\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_template_validation_path,
        "\"passed\": true"));
    ASSERT_TRUE(!hala_visualization_2d_test_file_contains(
        workspace_records_path,
        "vis2d_regression_gallery_case"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        phase_progression_path,
        "\"first_usable_capability\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        first_usable_readiness_path,
        "\"external_bridge_exit_plan\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        foundation_validation_summary_path,
        "\"passed\": true"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        frozen_asset_alignment_report_path,
        "\"passed\": true"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        asset_manifest_path,
        "visualization_2d_external_bridge_plan"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        asset_manifest_path,
        "visualization_2d_workspace_templates"));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_manifest_path,
        "\"foundation_asset_validation_summary\": \"foundation_asset_validation_summary.json\""));
    ASSERT_TRUE(hala_visualization_2d_test_file_contains(
        workspace_manifest_path,
        "\"frozen_asset_alignment_report\": \"frozen_asset_alignment_report.json\""));

    hala_visualization_2d_test_cleanup_public_workspace_archive(workspace_root);
    PASS();
}

TEST(visualization_2d_workspace_archive_flows_through_shared_memory_stats) {
    char workspace_root[512];
    hala_mem_stats_t before;
    hala_mem_stats_t after;

    hala_visualization_2d_test_unique_path(
        workspace_root,
        sizeof(workspace_root),
        "tmp_vis2d_workspace_stats",
        "");

    hala_visualization_2d_test_cleanup_public_workspace_archive(workspace_root);
    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    ASSERT_EQ(hala_visualization_2d_archive_workspace(workspace_root, true), HALA_OK);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    ASSERT_TRUE(after.alloc_count > before.alloc_count);
    ASSERT_TRUE(after.free_count > before.free_count);
    ASSERT_TRUE(after.peak_bytes > 0);
    ASSERT_TRUE(after.peak_bytes >= after.bytes_allocated);

    hala_visualization_2d_test_cleanup_public_workspace_archive(workspace_root);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_visualization_2d");
    RUN_TEST(visualization_2d_foundation_packet_is_public_and_quantified);
    RUN_TEST(visualization_2d_workspace_and_readiness_views_are_public);
    RUN_TEST(visualization_2d_performance_baseline_view_is_typed_and_lane_aligned);
    RUN_TEST(visualization_2d_asset_manifest_entries_are_public_and_resolved);
    RUN_TEST(visualization_2d_acceptance_sample_runtime_objects_are_queryable);
    RUN_TEST(visualization_2d_result_description_card_runtime_alignment_is_frozen_and_archived);
    RUN_TEST(visualization_2d_workflow_bundle_and_regression_pack_are_queryable);
    RUN_TEST(visualization_2d_workflow_bundle_and_regression_pack_views_filter_internal_samples);
    RUN_TEST(visualization_2d_direct_archive_rejects_mismatched_companion_assets);
    RUN_TEST(visualization_2d_preview_and_acceptance_archive_emit_expected_files);
    RUN_TEST(visualization_2d_foundation_archive_emits_manifest_for_reuse);
    RUN_TEST(visualization_2d_preview_svg_renders_scatter_without_polyline_connections);
    RUN_TEST(visualization_2d_preview_svg_renders_stem_series_without_polyline_path);
    RUN_TEST(visualization_2d_preview_svg_omits_nonfinite_projected_points);
    RUN_TEST(visualization_2d_public_workspace_archive_filters_internal_samples);
    RUN_TEST(visualization_2d_workspace_archive_flows_through_shared_memory_stats);
    TEST_SUITE_END();
    return g_tests_failed ? 1 : 0;
}
