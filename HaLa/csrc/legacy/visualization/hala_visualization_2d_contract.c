#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif

#include "hala_visualization_2d_contract.h"
#include "../../include/hala_memory.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#define HALA_VISUALIZATION_2D_PI 3.14159265358979323846
#define HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT 33u
#define HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT 12u
#define HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT 49u
#define HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES

static hala_visualization_2d_foundation_packet_t s_hala_visualization_2d_foundation_packet;
static bool s_hala_visualization_2d_foundation_packet_ready = false;
static hala_visualization_2d_workspace_entry_t s_hala_visualization_2d_workspace_entry;
static bool s_hala_visualization_2d_workspace_entry_ready = false;
static hala_visualization_2d_foundation_readiness_t s_hala_visualization_2d_foundation_readiness;
static bool s_hala_visualization_2d_foundation_readiness_ready = false;
static hala_visualization_2d_first_usable_readiness_t s_hala_visualization_2d_first_usable_readiness;
static bool s_hala_visualization_2d_first_usable_readiness_ready = false;
static hala_visualization_2d_foundation_asset_validation_summary_t
    s_hala_visualization_2d_foundation_asset_validation_summary;
static bool s_hala_visualization_2d_foundation_asset_validation_summary_ready = false;
static hala_visualization_2d_frozen_asset_alignment_report_t
    s_hala_visualization_2d_frozen_asset_alignment_report;
static bool s_hala_visualization_2d_frozen_asset_alignment_report_ready = false;
static hala_visualization_2d_asset_manifest_entry_t
    s_hala_visualization_2d_asset_manifest[HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT];
static bool s_hala_visualization_2d_asset_manifest_ready = false;
static hala_visualization_2d_workflow_bundle_t
    s_hala_visualization_2d_all_workflow_bundles[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
static uint32_t s_hala_visualization_2d_all_workflow_bundle_count = 0u;
static bool s_hala_visualization_2d_all_workflow_bundles_ready = false;
static hala_visualization_2d_workflow_bundle_t
    s_hala_visualization_2d_public_workflow_bundles[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
static uint32_t s_hala_visualization_2d_public_workflow_bundle_count = 0u;
static bool s_hala_visualization_2d_public_workflow_bundles_ready = false;
static hala_visualization_2d_regression_sample_pack_t
    s_hala_visualization_2d_all_regression_sample_packs[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
static uint32_t s_hala_visualization_2d_all_regression_sample_pack_count = 0u;
static bool s_hala_visualization_2d_all_regression_sample_packs_ready = false;
static hala_visualization_2d_regression_sample_pack_t
    s_hala_visualization_2d_public_regression_sample_packs[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES];
static uint32_t s_hala_visualization_2d_public_regression_sample_pack_count = 0u;
static bool s_hala_visualization_2d_public_regression_sample_packs_ready = false;
static hala_visualization_2d_workspace_surface_record_t
    s_hala_visualization_2d_all_workspace_surface_records[HALA_VISUALIZATION_2D_MAX_WORKSPACE_SURFACE_RECORDS];
static uint32_t s_hala_visualization_2d_all_workspace_surface_record_count = 0u;
static bool s_hala_visualization_2d_all_workspace_surface_records_ready = false;
static hala_visualization_2d_workspace_surface_record_t
    s_hala_visualization_2d_public_workspace_surface_records[HALA_VISUALIZATION_2D_MAX_WORKSPACE_SURFACE_RECORDS];
static uint32_t s_hala_visualization_2d_public_workspace_surface_record_count = 0u;
static bool s_hala_visualization_2d_public_workspace_surface_records_ready = false;
static hala_visualization_2d_workspace_archive_manifest_t s_hala_visualization_2d_all_workspace_archive_manifest;
static bool s_hala_visualization_2d_all_workspace_archive_manifest_ready = false;
static hala_visualization_2d_workspace_archive_manifest_t s_hala_visualization_2d_public_workspace_archive_manifest;
static bool s_hala_visualization_2d_public_workspace_archive_manifest_ready = false;
static hala_visualization_2d_foundation_freeze_manifest_t s_hala_visualization_2d_foundation_freeze_manifest;
static bool s_hala_visualization_2d_foundation_freeze_manifest_ready = false;
static hala_visualization_2d_workspace_templates_t s_hala_visualization_2d_workspace_templates;
static bool s_hala_visualization_2d_workspace_templates_ready = false;
static bool s_hala_visualization_2d_sample_data_ready = false;

static double s_hala_visualization_2d_teaching_x[HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT];
static double s_hala_visualization_2d_teaching_sin[HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT];
static double s_hala_visualization_2d_teaching_cos[HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT];
static double s_hala_visualization_2d_reproduction_step[HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT];
static double s_hala_visualization_2d_reproduction_error[HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT];
static double s_hala_visualization_2d_reproduction_energy[HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT];
static double s_hala_visualization_2d_regression_x[HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT];
static double s_hala_visualization_2d_regression_profile[HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT];
static double s_hala_visualization_2d_regression_envelope[HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT];
static const char* s_hala_visualization_2d_public_sample_ids[] = {
    "vis2d_teaching_sample_case",
    "vis3d_reproduction_slice_case"
};
static const char* s_hala_visualization_2d_expected_public_capabilities[] = {
    "formal_chart_object",
    "formal_axis_config_table",
    "formal_series_style_archive",
    "formal_result_description_card",
    "result_object_package_entry",
    "scene_cache_package_entry",
    "visual_regression_gallery_entry"
};
static const char* s_hala_visualization_2d_expected_internal_validation_capabilities[] = {
    "matlab_graphics_workflow_reference",
    "mathematica_notebook_result_explanation_threshold",
    "vtk_result_interpretation_threshold",
    "avx2_primitive_batch_evaluation",
    "avx512_point_cloud_postprocess_evaluation",
    "cuda_flow_render_evaluation",
    "external_bridge_exit_plan"
};
static const char* s_hala_visualization_2d_validation_governance_assets[] = {
    "visualization_2d_capability_commitments",
    "visualization_2d_backflow_contract",
    "visualization_2d_relationship_contracts",
    "visualization_2d_diagnostic_contracts",
    "visualization_2d_external_bridge_plan",
    "visualization_2d_performance_baseline",
    "visualization_2d_workspace_templates"
};
static const char* s_hala_visualization_2d_validation_supporting_assets[] = {
    "visualization_2d_capability_commitments",
    "visualization_2d_relationship_contracts",
    "visualization_2d_diagnostic_contracts",
    "visualization_2d_performance_baseline",
    "visualization_2d_acceptance_samples",
    "visualization_2d_workspace_templates",
    "visualization_2d_foundation_freeze_manifest"
};
static const char* s_hala_visualization_2d_validation_deliverable_categories[] = {
    "diagnostics",
    "documentation",
    "function",
    "integration",
    "performance",
    "public_samples",
    "templates"
};
static const char* s_hala_visualization_2d_expected_formal_object_ids[] = {
    "chart_object",
    "axis_config_table",
    "series_style_archive",
    "result_description_card"
};
static const char* s_hala_visualization_2d_expected_whole_machine_route_ids[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};
static const char* s_hala_visualization_2d_stage_exit_criteria[] = {
    "formal object semantics frozen",
    "capability commitments and relationship contracts archived as project assets",
    "diagnostic contracts, performance baseline, and document-02 backflow contract archived with acceptance evidence",
    "template asset and workspace entry archived without ad-hoc scripts",
    "shared reuse points and document-02 writeback targets frozen",
    "bridge scope and exit conditions documented",
    "desktop shell workspace, task scheduler, and project space routing frozen"
};
static const struct {
    const char* key;
    const char* value;
} s_hala_visualization_2d_foundation_governance_assets[] = {
    { "capability_commitments", "visualization_2d_capability_commitments" },
    { "backflow_contract", "visualization_2d_backflow_contract" },
    { "relationship_contracts", "visualization_2d_relationship_contracts" },
    { "diagnostic_contracts", "visualization_2d_diagnostic_contracts" },
    { "external_bridge_plan", "visualization_2d_external_bridge_plan" },
    { "performance_baseline", "visualization_2d_performance_baseline" },
    { "workspace_templates", "visualization_2d_workspace_templates" }
};
static const struct {
    const char* key;
    const char* value;
} s_hala_visualization_2d_workspace_foundation_assets[] = {
    { "capability_commitments", "visualization_2d_capability_commitments" },
    { "relationship_contracts", "visualization_2d_relationship_contracts" },
    { "backflow_contract", "visualization_2d_backflow_contract" },
    { "diagnostic_contracts", "visualization_2d_diagnostic_contracts" },
    { "performance_baseline", "visualization_2d_performance_baseline" },
    { "acceptance_samples", "visualization_2d_acceptance_samples" }
};
static const hala_visualization_2d_performance_baseline_t s_hala_visualization_2d_performance_baseline = {
    "hala.visualization_2d_performance_baseline",
    HALA_VISUALIZATION_2D_VERSION_TAG,
    HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN,
    {
        {
            "foundation_frozen_cpu_baseline",
            "vis2d_teaching_sample_case",
            "two_d_scientific_plot_teaching_sample",
            "cpu_reference",
            12.0,
            1.0,
            "vis2d_performance_ceiling_gate",
            {
                "render_scene_cache_pack/plot_scene_cache",
                "visual_regression_gallery/vis2d_teaching_sample"
            },
            2u
        },
        {
            "foundation_frozen_cpu_baseline",
            "vis3d_reproduction_slice_case",
            "three_d_visualization_research_reproduction_experiment",
            "cpu_reference",
            18.0,
            1.0,
            "vis2d_performance_ceiling_gate",
            {
                "render_scene_cache_pack/plot_scene_cache",
                "visual_regression_gallery/vis3d_reproduction_slice_report"
            },
            2u
        },
        {
            "foundation_frozen_cpu_baseline",
            "vis2d_regression_gallery_case",
            "visual_regression_and_sample_gallery",
            "cpu_reference",
            20.0,
            1.0,
            "vis2d_performance_ceiling_gate",
            {
                "render_scene_cache_pack/plot_scene_cache",
                "visual_regression_gallery/baseline_gallery"
            },
            2u
        }
    },
    HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES,
    {
        {
            "avx2_scientific_plot_primitive_batch",
            HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION,
            HALA_VISUALIZATION_2D_STAGE_PERFORMANCE_CLOSURE,
            "polyline, marker, and contour primitive batching",
            "Promote only if public sample latency or frame pacing improves without changing the frozen object model."
        },
        {
            "avx512_point_cloud_postprocess_batch",
            HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION,
            HALA_VISUALIZATION_2D_STAGE_PERFORMANCE_CLOSURE,
            "three-dimensional reproduction slice postprocess batching",
            "Promote only if reused by the 3D reproduction workflow and the gain survives long-term regression."
        },
        {
            "cuda_volume_slice_and_flow_render",
            HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION,
            HALA_VISUALIZATION_2D_STAGE_PERFORMANCE_CLOSURE,
            "volume slicing and flow visualization reports",
            "Promote only if user-facing latency improves materially and whole-machine integration remains on the formal asset path."
        }
    },
    HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES,
    {
        "Hardware lanes remain internal validation during foundation_frozen.",
        "Any promotion must preserve the shared runtime, object pool, array container, and diagnostic contracts.",
        "Performance wins count only when they improve real user workflows rather than isolated microbenchmarks."
    },
    HALA_VISUALIZATION_2D_MAX_PROMOTION_POLICIES
};

typedef struct {
    const char* asset_name;
    const char* file_name;
} hala_visualization_2d_archive_asset_info_t;

typedef struct {
    const char* asset_name;
    const char* file_name;
    char        version[HALA_VISUALIZATION_2D_NAME_CAPACITY];
    char        relative_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
    char        digest[HALA_VISUALIZATION_2D_DIGEST_CAPACITY];
} hala_visualization_2d_archive_asset_manifest_entry_t;

typedef struct {
    const char* validated_template_ids[6];
    uint32_t    validated_template_id_count;
    const char* missing_fields[16];
    uint32_t    missing_field_count;
    const char* contract_mismatches[16];
    uint32_t    contract_mismatch_count;
    bool        passed;
} hala_visualization_2d_template_validation_report_view_t;

static const hala_visualization_2d_archive_asset_info_t s_hala_visualization_2d_archive_assets[HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT] = {
    { "visualization_2d_acceptance_gates", "visualization_2d_acceptance_gates.json" },
    { "visualization_2d_acceptance_samples", "visualization_2d_acceptance_samples.json" },
    { "visualization_2d_capability_commitments", "visualization_2d_capability_commitments.json" },
    { "visualization_2d_backflow_contract", "visualization_2d_backflow_contract.json" },
    { "visualization_2d_relationship_contracts", "visualization_2d_relationship_contracts.json" },
    { "visualization_2d_diagnostic_contracts", "visualization_2d_diagnostic_contracts.json" },
    { "visualization_2d_external_bridge_plan", "visualization_2d_external_bridge_plan.json" },
    { "visualization_2d_performance_baseline", "visualization_2d_performance_baseline.json" },
    { "visualization_2d_foundation_freeze_manifest", "visualization_2d_foundation_freeze_manifest.json" },
    { "visualization_2d_workspace_templates", "visualization_2d_workspace_templates.json" }
};

static const hala_visualization_2d_foundation_packet_t* hala_visualization_2d__foundation_packet_view_internal(void);
static const hala_visualization_2d_workspace_entry_t* hala_visualization_2d__workspace_entry_view_internal(void);
static const hala_visualization_2d_foundation_readiness_t* hala_visualization_2d__foundation_readiness_view_internal(void);
static const hala_visualization_2d_first_usable_readiness_t* hala_visualization_2d__first_usable_readiness_view_internal(void);
static const hala_visualization_2d_foundation_asset_validation_summary_t*
    hala_visualization_2d__foundation_asset_validation_summary_view_internal(void);
static const hala_visualization_2d_frozen_asset_alignment_report_t*
    hala_visualization_2d__frozen_asset_alignment_report_view_internal(void);
static const hala_visualization_2d_foundation_freeze_manifest_t*
    hala_visualization_2d__foundation_freeze_manifest_view_internal(void);
static const hala_visualization_2d_workspace_templates_t*
    hala_visualization_2d__workspace_templates_view_internal(void);
static hala_status_t hala_visualization_2d__asset_manifest_prepare(void);
static hala_status_t hala_visualization_2d__workflow_bundle_cache_prepare(bool public_only);
static hala_status_t hala_visualization_2d__regression_sample_pack_cache_prepare(bool public_only);
static hala_status_t hala_visualization_2d__dense_value_as_f64(
    const hala_dense_desc_t* desc,
    uint32_t                 index,
    double*                  out_value);
static hala_status_t hala_visualization_2d__evaluate_template_validation_report(
    const hala_visualization_2d_result_object_package_t*     package,
    const hala_visualization_2d_scene_cache_package_t*       scene_cache_package,
    hala_visualization_2d_template_validation_report_view_t* report);
static const hala_visualization_2d_asset_manifest_entry_t* hala_visualization_2d__asset_manifest_entry_find_internal(
    const char* asset_name);
static const hala_visualization_2d_acceptance_sample_t* hala_visualization_2d__workspace_surface_sample(
    const hala_visualization_2d_foundation_packet_t* packet,
    bool                                             public_only);
static hala_status_t hala_visualization_2d__workspace_surface_record_cache_prepare(bool public_only);
static hala_status_t hala_visualization_2d__workspace_archive_manifest_cache_prepare(bool public_only);

static const hala_visualization_2d_phase_progression_step_t s_hala_visualization_2d_phase_progression[HALA_VISUALIZATION_2D_MAX_PHASE_PROGRESSION_STEPS] = {
    {
        HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN,
        "freeze formal chart, axis, style, explanation, routing, and governance contracts before capability promotion",
        HALA_VISUALIZATION_2D_SCHEMA_VERSION
    },
    {
        HALA_VISUALIZATION_2D_STAGE_FIRST_USABLE_CAPABILITY,
        "promote native result archive, scene cache, regression gallery preview, and retire the optional matplotlib preview bridge",
        HALA_VISUALIZATION_2D_SCHEMA_VERSION
    },
    {
        HALA_VISUALIZATION_2D_STAGE_CROSS_MODULE_COORDINATION,
        "expand the frozen visualization surface across desktop shell, task scheduler, project space, and document-02 writeback reuse",
        HALA_VISUALIZATION_2D_SCHEMA_VERSION
    },
    {
        HALA_VISUALIZATION_2D_STAGE_PERFORMANCE_CLOSURE,
        "close avx2, avx512, and cuda evaluation lanes with stable preview throughput and regression baselines",
        HALA_VISUALIZATION_2D_SCHEMA_VERSION
    }
};

static void hala_visualization_2d__copy_text(char* dst, size_t cap, const char* src) {
    if (dst == NULL || cap == 0u) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", src);
}

static void hala_visualization_2d__copy_asset(char dst[HALA_VISUALIZATION_2D_PATH_CAPACITY], const char* src) {
    hala_visualization_2d__copy_text(dst, HALA_VISUALIZATION_2D_PATH_CAPACITY, src);
}

static void hala_visualization_2d__copy_id(char dst[HALA_VISUALIZATION_2D_ID_CAPACITY], const char* src) {
    hala_visualization_2d__copy_text(dst, HALA_VISUALIZATION_2D_ID_CAPACITY, src);
}

static void hala_visualization_2d__copy_name(char dst[HALA_VISUALIZATION_2D_NAME_CAPACITY], const char* src) {
    hala_visualization_2d__copy_text(dst, HALA_VISUALIZATION_2D_NAME_CAPACITY, src);
}

static hala_visualization_2d_diagnostic_record_t* hala_visualization_2d__append_diagnostic(
    hala_visualization_2d_diagnostic_record_t* diagnostics,
    uint32_t*                                  count,
    uint32_t                                   capacity,
    const char*                                code,
    const char*                                severity,
    const char*                                message)
{
    hala_visualization_2d_diagnostic_record_t* diagnostic;

    if (diagnostics == NULL || count == NULL || *count >= capacity) {
        return NULL;
    }

    diagnostic = &diagnostics[*count];
    memset(diagnostic, 0, sizeof(*diagnostic));
    hala_visualization_2d__copy_id(diagnostic->code, code);
    hala_visualization_2d__copy_text(
        diagnostic->severity,
        sizeof(diagnostic->severity),
        severity);
    hala_visualization_2d__copy_text(
        diagnostic->message,
        sizeof(diagnostic->message),
        message);
    *count += 1u;
    return diagnostic;
}

static void hala_visualization_2d__append_diagnostic_context(
    hala_visualization_2d_diagnostic_record_t* diagnostic,
    const char*                                key,
    const char*                                value)
{
    hala_visualization_2d_diagnostic_context_entry_t* context;

    if (diagnostic == NULL ||
        diagnostic->context_count >= HALA_VISUALIZATION_2D_MAX_DIAGNOSTIC_CONTEXT)
    {
        return;
    }

    context = &diagnostic->context[diagnostic->context_count];
    memset(context, 0, sizeof(*context));
    hala_visualization_2d__copy_name(context->key, key);
    hala_visualization_2d__copy_text(
        context->value,
        sizeof(context->value),
        value);
    diagnostic->context_count += 1u;
}

static void hala_visualization_2d__append_diagnostic_copy(
    hala_visualization_2d_diagnostic_record_t*       diagnostics,
    uint32_t*                                        count,
    uint32_t                                         capacity,
    const hala_visualization_2d_diagnostic_record_t* diagnostic)
{
    if (diagnostics == NULL ||
        count == NULL ||
        diagnostic == NULL ||
        *count >= capacity)
    {
        return;
    }

    diagnostics[*count] = *diagnostic;
    *count += 1u;
}

static void hala_visualization_2d__append_diagnostic_items(
    hala_visualization_2d_diagnostic_record_t* diagnostics,
    uint32_t*                                  count,
    uint32_t                                   capacity,
    const hala_visualization_2d_diagnostic_record_t* items,
    uint32_t                                   item_count)
{
    uint32_t i;

    if (diagnostics == NULL || count == NULL || items == NULL) {
        return;
    }

    for (i = 0u; i < item_count && *count < capacity; ++i) {
        diagnostics[*count] = items[i];
        *count += 1u;
    }
}

static void hala_visualization_2d__append_report_issue(
    const char** items,
    uint32_t*    count,
    uint32_t     capacity,
    const char*  value)
{
    if (items == NULL || count == NULL || value == NULL || *count >= capacity) {
        return;
    }
    items[*count] = value;
    *count += 1u;
}

static bool hala_visualization_2d__streq(const char* lhs, const char* rhs) {
    if (lhs == NULL || rhs == NULL) {
        return false;
    }
    return strcmp(lhs, rhs) == 0;
}

static void hala_visualization_2d__copy_id_items(
    char dst[][HALA_VISUALIZATION_2D_ID_CAPACITY],
    const char* const* src,
    uint32_t count)
{
    uint32_t i;

    if (dst == NULL || src == NULL) {
        return;
    }
    for (i = 0u; i < count; ++i) {
        hala_visualization_2d__copy_id(dst[i], src[i]);
    }
}

static void hala_visualization_2d__copy_asset_items(
    char dst[][HALA_VISUALIZATION_2D_PATH_CAPACITY],
    const char* const* src,
    uint32_t count)
{
    uint32_t i;

    if (dst == NULL || src == NULL) {
        return;
    }
    for (i = 0u; i < count; ++i) {
        hala_visualization_2d__copy_asset(dst[i], src[i]);
    }
}

static void hala_visualization_2d__copy_name_items(
    char dst[][HALA_VISUALIZATION_2D_NAME_CAPACITY],
    const char* const* src,
    uint32_t count)
{
    uint32_t i;

    if (dst == NULL || src == NULL) {
        return;
    }
    for (i = 0u; i < count; ++i) {
        hala_visualization_2d__copy_name(dst[i], src[i]);
    }
}

static void hala_visualization_2d__copy_asset_binding(
    hala_visualization_2d_asset_binding_t* binding,
    const char*                            key,
    const char*                            value)
{
    if (binding == NULL) {
        return;
    }
    memset(binding, 0, sizeof(*binding));
    hala_visualization_2d__copy_name(binding->key, key);
    hala_visualization_2d__copy_asset(binding->value, value);
}

static void hala_visualization_2d__set_workspace_surface_record(
    hala_visualization_2d_workspace_surface_record_t* record,
    const char*                                       record_id,
    const char*                                       kind,
    const char*                                       sample_id,
    const char*                                       asset,
    const char*                                       surface_id)
{
    if (record == NULL) {
        return;
    }
    memset(record, 0, sizeof(*record));
    hala_visualization_2d__copy_name(record->record_id, record_id);
    hala_visualization_2d__copy_name(record->kind, kind);
    hala_visualization_2d__copy_id(record->sample_id, sample_id);
    hala_visualization_2d__copy_asset(record->asset, asset);
    hala_visualization_2d__copy_id(record->surface_id, (surface_id != NULL) ? surface_id : "");
}

static hala_status_t hala_visualization_2d__workspace_archive_asset_group_view(
    const hala_visualization_2d_workspace_archive_manifest_t* manifest,
    const char*                                               asset_group,
    const hala_visualization_2d_asset_binding_t**             assets,
    uint32_t*                                                 count)
{
    HALA_CHECK_PTR(manifest);
    HALA_CHECK_PTR(asset_group);
    HALA_CHECK_PTR(assets);
    HALA_CHECK_PTR(count);

    if (strcmp(asset_group, "workspace_assets") == 0) {
        *assets = manifest->workspace_assets;
        *count = manifest->workspace_asset_count;
        return HALA_OK;
    }
    if (strcmp(asset_group, "workflow_bundle_assets") == 0) {
        *assets = manifest->workflow_bundle_assets;
        *count = manifest->workflow_bundle_asset_count;
        return HALA_OK;
    }
    if (strcmp(asset_group, "sample_pack_assets") == 0) {
        *assets = manifest->sample_pack_assets;
        *count = manifest->sample_pack_asset_count;
        return HALA_OK;
    }
    if (strcmp(asset_group, "sample_archive_roots") == 0) {
        *assets = manifest->sample_archive_roots;
        *count = manifest->sample_archive_root_count;
        return HALA_OK;
    }
    if (strcmp(asset_group, "workspace_surface_assets") == 0) {
        *assets = manifest->workspace_surface_assets;
        *count = manifest->workspace_surface_asset_count;
        return HALA_OK;
    }
    if (strcmp(asset_group, "metadata_assets") == 0) {
        *assets = manifest->metadata_assets;
        *count = manifest->metadata_asset_count;
        return HALA_OK;
    }
    if (strcmp(asset_group, "governance_assets") == 0) {
        *assets = manifest->governance_assets;
        *count = manifest->governance_asset_count;
        return HALA_OK;
    }
    return HALA_ERR_INVALID_ARG;
}

static const char* hala_visualization_2d__get_name_item(
    const char items[][HALA_VISUALIZATION_2D_NAME_CAPACITY],
    uint32_t count,
    uint32_t index)
{
    if (index >= count) {
        return NULL;
    }
    return items[index];
}

static const char* hala_visualization_2d__get_id_item(
    const char items[][HALA_VISUALIZATION_2D_ID_CAPACITY],
    uint32_t count,
    uint32_t index)
{
    if (index >= count) {
        return NULL;
    }
    return items[index];
}

static double hala_visualization_2d__coverage_ratio(uint32_t covered, uint32_t expected) {
    if (expected == 0u) {
        return 1.0;
    }
    return (double)covered / (double)expected;
}

static bool hala_visualization_2d__value_is_finite(const void* ptr, hala_scalar_type_t scalar_type) {
    switch (scalar_type) {
        case HALA_SCALAR_F32: return isfinite((double)(*(const float*)ptr)) != 0;
        case HALA_SCALAR_F64: return isfinite(*(const double*)ptr) != 0;
        case HALA_SCALAR_I32:
        case HALA_SCALAR_IDX32: return true;
        case HALA_SCALAR_I64:
        case HALA_SCALAR_IDX64: return true;
        case HALA_SCALAR_U8:
        case HALA_SCALAR_BOOL: return true;
        default: return true;
    }
}

static uint32_t hala_visualization_2d__finite_observation_count(const hala_dense_desc_t* desc) {
    const uint8_t* base;
    uint32_t i;
    uint32_t finite_count;

    if (desc == NULL || desc->data == NULL || desc->numel <= 0) {
        return 0u;
    }

    base = (const uint8_t*)desc->data + (size_t)desc->byte_offset;
    finite_count = 0u;
    for (i = 0u; i < (uint32_t)desc->numel; ++i) {
        const void* item = base + ((size_t)i * (size_t)desc->elem_size);
        if (hala_visualization_2d__value_is_finite(item, desc->scalar_type)) {
            finite_count += 1u;
        }
    }
    return finite_count;
}

static bool hala_visualization_2d__dense_axis_is_nonmonotonic(
    const hala_dense_desc_t* desc)
{
    double previous = 0.0;
    double current = 0.0;
    uint32_t i;

    if (desc == NULL || desc->numel <= 1) {
        return false;
    }

    if (hala_visualization_2d__dense_value_as_f64(desc, 0u, &previous) != HALA_OK) {
        return false;
    }

    for (i = 1u; i < (uint32_t)desc->numel; ++i) {
        if (hala_visualization_2d__dense_value_as_f64(desc, i, &current) != HALA_OK) {
            return false;
        }
        if (current < previous) {
            return true;
        }
        previous = current;
    }

    return false;
}

static void hala_visualization_2d__set_default_targets(char dst[HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS][HALA_VISUALIZATION_2D_ID_CAPACITY]) {
    hala_visualization_2d__copy_id(dst[0], "desktop_shell.workspace");
    hala_visualization_2d__copy_id(dst[1], "task_scheduler");
    hala_visualization_2d__copy_id(dst[2], "project_space");
}

static void hala_visualization_2d__set_default_runtime_alignment(char dst[HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT][HALA_VISUALIZATION_2D_NAME_CAPACITY]) {
    hala_visualization_2d__copy_name(dst[0], "runtime.error_model");
    hala_visualization_2d__copy_name(dst[1], "runtime.diagnostic_tags");
    hala_visualization_2d__copy_name(dst[2], "memory.object_pool");
    hala_visualization_2d__copy_name(dst[3], "array.tensor_sparse_container");
    hala_visualization_2d__copy_name(dst[4], "numeric.special_function_core");
}

static void hala_visualization_2d__set_default_references(char dst[HALA_VISUALIZATION_2D_MAX_REFERENCE_PROFILES][HALA_VISUALIZATION_2D_NAME_CAPACITY]) {
    hala_visualization_2d__copy_name(dst[0], "matlab_graphics_workflow_reference");
    hala_visualization_2d__copy_name(dst[1], "mathematica_notebook_visual_explanation_threshold");
    hala_visualization_2d__copy_name(dst[2], "vtk_visual_result_interpretation_threshold");
}

static void hala_visualization_2d__set_default_shared_foundation_alignment(
    hala_visualization_2d_alignment_entry_t dst[HALA_VISUALIZATION_2D_MAX_SHARED_FOUNDATION_ALIGNMENT])
{
    hala_visualization_2d__copy_name(dst[0].key, "error_model");
    hala_visualization_2d__copy_name(dst[0].value, "runtime.error_model");
    hala_visualization_2d__copy_name(dst[1].key, "diagnostic_tags");
    hala_visualization_2d__copy_name(dst[1].value, "runtime.diagnostic_tags");
    hala_visualization_2d__copy_name(dst[2].key, "memory_pool");
    hala_visualization_2d__copy_name(dst[2].value, "memory.object_pool");
    hala_visualization_2d__copy_name(dst[3].key, "tensor_sparse_container");
    hala_visualization_2d__copy_name(dst[3].value, "array.tensor_sparse_container");
    hala_visualization_2d__copy_name(dst[4].key, "numeric_core");
    hala_visualization_2d__copy_name(dst[4].value, "numeric.special_function_core");
}

static void hala_visualization_2d__set_default_asset_paths(
    char dst[HALA_VISUALIZATION_2D_MAX_ASSET_PATHS][HALA_VISUALIZATION_2D_PATH_CAPACITY])
{
    hala_visualization_2d__copy_asset(dst[0], "visualization_result_object_pack");
    hala_visualization_2d__copy_asset(dst[1], "render_scene_cache_pack");
    hala_visualization_2d__copy_asset(dst[2], "visual_regression_gallery");
    hala_visualization_2d__copy_asset(dst[3], "performance_profiles/foundation_frozen_cpu_baseline");
}

static void hala_visualization_2d__set_default_hardware_lanes(
    char dst[HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES][HALA_VISUALIZATION_2D_NAME_CAPACITY])
{
    hala_visualization_2d__copy_name(dst[0], "avx2_scientific_plot_primitive_batch");
    hala_visualization_2d__copy_name(dst[1], "avx512_point_cloud_postprocess_batch");
    hala_visualization_2d__copy_name(dst[2], "cuda_volume_slice_and_flow_render");
}

static void hala_visualization_2d__set_default_backflow_targets(
    char dst[HALA_VISUALIZATION_2D_MAX_BACKFLOW_TARGETS][HALA_VISUALIZATION_2D_PATH_CAPACITY])
{
    hala_visualization_2d__copy_asset(
        dst[0],
        "document_02/shared_visualization_object_contracts/visualization_2d_formal_object_bundle");
    hala_visualization_2d__copy_asset(
        dst[1],
        "document_02/unified_runtime_and_error_model/visualization_2d_error_model");
    hala_visualization_2d__copy_asset(
        dst[2],
        "document_02/unified_runtime_and_error_model/visualization_2d_diagnostic_tags");
    hala_visualization_2d__copy_asset(
        dst[3],
        "document_02/unified_memory_allocator_and_object_pool/visualization_2d_scene_cache_pooling_contract");
    hala_visualization_2d__copy_asset(
        dst[4],
        "document_02/array_tensor_and_sparse_container/visualization_2d_series_binding_exchange");
    hala_visualization_2d__copy_asset(
        dst[5],
        "document_02/numeric_and_special_function_core/visualization_2d_analytical_sample_kernels");
    hala_visualization_2d__copy_asset(
        dst[6],
        "document_02/shared_workflow_templates/visualization_2d_teaching_and_reproduction_templates");
    hala_visualization_2d__copy_asset(
        dst[7],
        "document_02/shared_performance_baselines/visualization_2d_render_regression_baseline");
}

static void hala_visualization_2d__set_governance_assets(
    hala_visualization_2d_asset_binding_t dst[HALA_VISUALIZATION_2D_MAX_GOVERNANCE_ASSETS])
{
    hala_visualization_2d__copy_asset_binding(
        &dst[0],
        "acceptance_gates",
        "assets/visualization_2d_acceptance_gates.json");
    hala_visualization_2d__copy_asset_binding(
        &dst[1],
        "acceptance_samples",
        "assets/visualization_2d_acceptance_samples.json");
    hala_visualization_2d__copy_asset_binding(
        &dst[2],
        "capability_commitments",
        "assets/visualization_2d_capability_commitments.json");
    hala_visualization_2d__copy_asset_binding(
        &dst[3],
        "backflow_contract",
        "assets/visualization_2d_backflow_contract.json");
    hala_visualization_2d__copy_asset_binding(
        &dst[4],
        "relationship_contracts",
        "assets/visualization_2d_relationship_contracts.json");
    hala_visualization_2d__copy_asset_binding(
        &dst[5],
        "diagnostic_contracts",
        "assets/visualization_2d_diagnostic_contracts.json");
    hala_visualization_2d__copy_asset_binding(
        &dst[6],
        "performance_baseline",
        "assets/visualization_2d_performance_baseline.json");
}

static void hala_visualization_2d__set_public_sample_ids(
    char dst[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_ID_CAPACITY],
    uint32_t* count)
{
    uint32_t i;
    uint32_t total = (uint32_t)(sizeof(s_hala_visualization_2d_public_sample_ids) /
                                sizeof(s_hala_visualization_2d_public_sample_ids[0]));

    if (count != NULL) {
        *count = total;
    }
    for (i = 0u; i < total; ++i) {
        hala_visualization_2d__copy_id(dst[i], s_hala_visualization_2d_public_sample_ids[i]);
    }
}

static uint32_t hala_visualization_2d__set_workspace_sample_assets(
    char workflow_bundle_assets[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_PATH_CAPACITY],
    char sample_pack_assets[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES][HALA_VISUALIZATION_2D_PATH_CAPACITY],
    bool public_only)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    uint32_t count = 0u;
    uint32_t i;

    if (packet == NULL) {
        return 0u;
    }

    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        if (public_only && !sample->public_example) {
            continue;
        }
        if (count >= HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES) {
            break;
        }
        snprintf(
            workflow_bundle_assets[count],
            HALA_VISUALIZATION_2D_PATH_CAPACITY,
            "workflow_bundles/%s.json",
            sample->sample_id);
        snprintf(
            sample_pack_assets[count],
            HALA_VISUALIZATION_2D_PATH_CAPACITY,
            "sample_packs/%s.json",
            sample->sample_id);
        count += 1u;
    }
    return count;
}

static void hala_visualization_2d__init_preview_surface_contract(
    hala_visualization_2d_preview_surface_contract_t* preview_surface)
{
    const char* required_contract_assets[2] = {
        "visualization_2d_diagnostic_contracts",
        "visualization_2d_performance_baseline"
    };
    const char* exit_conditions[3] = {
        "formal_asset_archive_writer_covers_chart_axis_style_description_package",
        "native_svg_preview_covers_public_samples_and_regression_gallery",
        "workspace_preview_surface_replaces_optional_matplotlib_bridge"
    };

    if (preview_surface == NULL) {
        return;
    }

    memset(preview_surface, 0, sizeof(*preview_surface));
    hala_visualization_2d__copy_id(preview_surface->surface_id, "native_svg_preview_surface");
    hala_visualization_2d__copy_asset(preview_surface->asset_path, "visual_regression_gallery/plot_preview.svg");
    hala_visualization_2d__copy_text(
        preview_surface->bridge_exit_conditions[0],
        HALA_VISUALIZATION_2D_TEXT_CAPACITY,
        exit_conditions[0]);
    hala_visualization_2d__copy_text(
        preview_surface->bridge_exit_conditions[1],
        HALA_VISUALIZATION_2D_TEXT_CAPACITY,
        exit_conditions[1]);
    hala_visualization_2d__copy_text(
        preview_surface->bridge_exit_conditions[2],
        HALA_VISUALIZATION_2D_TEXT_CAPACITY,
        exit_conditions[2]);
    preview_surface->bridge_exit_condition_count = 3u;
    hala_visualization_2d__copy_asset_items(
        preview_surface->required_contract_assets,
        required_contract_assets,
        2u);
    preview_surface->required_contract_asset_count = 2u;
    preview_surface->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
}

static void hala_visualization_2d__init_whole_machine_commitment(
    hala_visualization_2d_whole_machine_commitment_t* commitment)
{
    const char* evidence_assets[4] = {
        "visualization_2d_workspace_templates",
        "visualization_2d_backflow_contract",
        "visualization_2d_foundation_freeze_manifest",
        "workspace_entry.visualization_2d_foundation"
    };

    if (commitment == NULL) {
        return;
    }

    memset(commitment, 0, sizeof(*commitment));
    hala_visualization_2d__copy_id(commitment->entry_id, HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID);
    commitment->current_commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    commitment->delivery_stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    hala_visualization_2d__set_default_targets(commitment->integration_targets);
    commitment->integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__copy_asset_items(commitment->evidence_assets, evidence_assets, 4u);
    commitment->evidence_asset_count = 4u;
    commitment->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
}

static void hala_visualization_2d__init_whole_machine_routes(
    hala_visualization_2d_whole_machine_route_t routes[HALA_VISUALIZATION_2D_MAX_WHOLE_MACHINE_ROUTES],
    uint32_t*                                   route_count)
{
    const char* desktop_records[3] = {
        "visualization_2d_result_object_package",
        "visualization_2d_workflow_bundle",
        "visualization_2d_regression_sample_pack"
    };
    const char* desktop_required_assets[2] = {
        "visualization_result_object_pack",
        "visual_regression_gallery"
    };
    const char* desktop_required_contract_assets[3] = {
        "visualization_2d_capability_commitments",
        "visualization_2d_relationship_contracts",
        "visualization_2d_backflow_contract"
    };
    const char* scheduler_records[2] = {
        "visualization_2d_workflow_bundle",
        "visualization_2d_scene_cache_package"
    };
    const char* scheduler_required_assets[1] = {
        "render_scene_cache_pack/plot_scene_cache"
    };
    const char* scheduler_required_contract_assets[2] = {
        "visualization_2d_diagnostic_contracts",
        "visualization_2d_performance_baseline"
    };
    const char* scheduler_required_tags[3] = {
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "array.tensor_sparse_container"
    };
    const char* project_records[3] = {
        "visualization_2d_result_object_package",
        "visualization_2d_acceptance_report",
        "visualization_2d_regression_sample_pack"
    };
    const char* project_required_assets[3] = {
        "visualization_result_object_pack",
        "render_scene_cache_pack",
        "visual_regression_gallery"
    };
    const char* project_required_contract_assets[5] = {
        "visualization_2d_capability_commitments",
        "visualization_2d_relationship_contracts",
        "visualization_2d_backflow_contract",
        "visualization_2d_diagnostic_contracts",
        "visualization_2d_performance_baseline"
    };

    if (routes == NULL) {
        if (route_count != NULL) {
            *route_count = 0u;
        }
        return;
    }

    memset(routes, 0, sizeof(hala_visualization_2d_whole_machine_route_t) *
                           HALA_VISUALIZATION_2D_MAX_WHOLE_MACHINE_ROUTES);

    hala_visualization_2d__copy_id(routes[0].entry_id, "desktop_shell.workspace");
    hala_visualization_2d__copy_name_items(routes[0].accepted_record_kinds, desktop_records, 3u);
    routes[0].accepted_record_kind_count = 3u;
    hala_visualization_2d__copy_asset_items(routes[0].required_assets, desktop_required_assets, 2u);
    routes[0].required_asset_count = 2u;
    hala_visualization_2d__copy_asset_items(
        routes[0].required_contract_assets,
        desktop_required_contract_assets,
        3u);
    routes[0].required_contract_asset_count = 3u;
    hala_visualization_2d__copy_asset(
        routes[0].default_preview_asset,
        "visual_regression_gallery/plot_preview.svg");
    routes[0].schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;

    hala_visualization_2d__copy_id(routes[1].entry_id, "task_scheduler");
    hala_visualization_2d__copy_name_items(routes[1].accepted_record_kinds, scheduler_records, 2u);
    routes[1].accepted_record_kind_count = 2u;
    hala_visualization_2d__copy_asset_items(routes[1].required_assets, scheduler_required_assets, 1u);
    routes[1].required_asset_count = 1u;
    hala_visualization_2d__copy_asset_items(
        routes[1].required_contract_assets,
        scheduler_required_contract_assets,
        2u);
    routes[1].required_contract_asset_count = 2u;
    hala_visualization_2d__copy_id_items(routes[1].required_diagnostic_tags, scheduler_required_tags, 3u);
    routes[1].required_diagnostic_tag_count = 3u;
    routes[1].schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;

    hala_visualization_2d__copy_id(routes[2].entry_id, "project_space");
    hala_visualization_2d__copy_name_items(routes[2].accepted_record_kinds, project_records, 3u);
    routes[2].accepted_record_kind_count = 3u;
    hala_visualization_2d__copy_asset_items(routes[2].required_assets, project_required_assets, 3u);
    routes[2].required_asset_count = 3u;
    hala_visualization_2d__copy_asset_items(
        routes[2].required_contract_assets,
        project_required_contract_assets,
        5u);
    routes[2].required_contract_asset_count = 5u;
    routes[2].schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;

    if (route_count != NULL) {
        *route_count = 3u;
    }
}

static void hala_visualization_2d__set_foundation_governance_assets(
    hala_visualization_2d_asset_binding_t bindings[HALA_VISUALIZATION_2D_MAX_GOVERNANCE_ASSETS],
    uint32_t*                             binding_count)
{
    uint32_t i;

    if (bindings == NULL) {
        if (binding_count != NULL) {
            *binding_count = 0u;
        }
        return;
    }

    memset(bindings, 0, sizeof(hala_visualization_2d_asset_binding_t) * HALA_VISUALIZATION_2D_MAX_GOVERNANCE_ASSETS);
    for (i = 0u; i < (uint32_t)(sizeof(s_hala_visualization_2d_foundation_governance_assets) /
                                 sizeof(s_hala_visualization_2d_foundation_governance_assets[0])); ++i) {
        hala_visualization_2d__copy_asset_binding(
            &bindings[i],
            s_hala_visualization_2d_foundation_governance_assets[i].key,
            s_hala_visualization_2d_foundation_governance_assets[i].value);
    }
    if (binding_count != NULL) {
        *binding_count = (uint32_t)(sizeof(s_hala_visualization_2d_foundation_governance_assets) /
                                    sizeof(s_hala_visualization_2d_foundation_governance_assets[0]));
    }
}

static void hala_visualization_2d__set_workspace_foundation_assets(
    hala_visualization_2d_asset_binding_t bindings[HALA_VISUALIZATION_2D_MAX_WORKSPACE_FOUNDATION_ASSETS],
    uint32_t*                             binding_count)
{
    uint32_t i;

    if (bindings == NULL) {
        if (binding_count != NULL) {
            *binding_count = 0u;
        }
        return;
    }

    memset(bindings, 0, sizeof(hala_visualization_2d_asset_binding_t) * HALA_VISUALIZATION_2D_MAX_WORKSPACE_FOUNDATION_ASSETS);
    for (i = 0u; i < (uint32_t)(sizeof(s_hala_visualization_2d_workspace_foundation_assets) /
                                 sizeof(s_hala_visualization_2d_workspace_foundation_assets[0])); ++i) {
        hala_visualization_2d__copy_asset_binding(
            &bindings[i],
            s_hala_visualization_2d_workspace_foundation_assets[i].key,
            s_hala_visualization_2d_workspace_foundation_assets[i].value);
    }
    if (binding_count != NULL) {
        *binding_count = (uint32_t)(sizeof(s_hala_visualization_2d_workspace_foundation_assets) /
                                    sizeof(s_hala_visualization_2d_workspace_foundation_assets[0]));
    }
}

static void hala_visualization_2d__set_workspace_formal_object_templates(
    hala_visualization_2d_workspace_formal_object_template_t
        templates[HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS],
    uint32_t* template_count)
{
    const char* chart_required_fields[] = {
        "chart_id",
        "display_name",
        "chart_kind",
        "series_bindings",
        "x_axis_id",
        "y_axis_id",
        "integration_targets",
        "shared_runtime_alignment",
        "diagnostic_tags",
        "diagnostics"
    };
    const char* chart_runtime_alignment[] = {
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core"
    };
    const char* chart_diagnostic_tags[] = {
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "array.tensor_sparse_container"
    };
    const char* chart_integration_targets[] = {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space"
    };
    const char* axis_required_fields[] = {
        "axis_table_id",
        "x_label",
        "y_label",
        "x_scale",
        "y_scale",
        "tick_count",
        "aspect_mode",
        "diagnostics"
    };
    const char* axis_runtime_alignment[] = {
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "memory.object_pool"
    };
    const char* style_required_fields[] = {
        "archive_id",
        "palette_id",
        "entries",
        "diagnostics"
    };
    const char* style_entry_fields[] = {
        "series_id",
        "label",
        "color_hex",
        "line_style",
        "marker",
        "line_width",
        "marker_size",
        "alpha",
        "z_index"
    };
    const char* description_required_fields[] = {
        "result_id",
        "title",
        "summary",
        "interpretation",
        "scenario",
        "evidence_assets",
        "runtime_alignment",
        "diagnostics"
    };
    const char* description_profiles[] = {
        "mathematica_notebook_visual_explanation_threshold",
        "vtk_visual_result_interpretation_threshold"
    };

    if (templates == NULL) {
        if (template_count != NULL) {
            *template_count = 0u;
        }
        return;
    }

    memset(
        templates,
        0,
        sizeof(hala_visualization_2d_workspace_formal_object_template_t) * HALA_VISUALIZATION_2D_MAX_FORMAL_OBJECTS);

    hala_visualization_2d__copy_name(templates[0].template_id, "template.chart_object.core");
    hala_visualization_2d__copy_id(templates[0].object_id, "chart_object");
    hala_visualization_2d__copy_asset(templates[0].asset_kind, "visualization_result_object_pack/chart_object");
    templates[0].schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    hala_visualization_2d__copy_name_items(templates[0].required_fields, chart_required_fields, 10u);
    templates[0].required_field_count = 10u;
    hala_visualization_2d__copy_id_items(templates[0].diagnostic_tags, chart_diagnostic_tags, 3u);
    templates[0].diagnostic_tag_count = 3u;
    hala_visualization_2d__copy_id_items(
        templates[0].integration_targets,
        chart_integration_targets,
        3u);
    templates[0].integration_target_count = 3u;
    hala_visualization_2d__copy_name_items(
        templates[0].runtime_alignment,
        chart_runtime_alignment,
        5u);
    templates[0].runtime_alignment_count = 5u;

    hala_visualization_2d__copy_name(templates[1].template_id, "template.axis_config_table.core");
    hala_visualization_2d__copy_id(templates[1].object_id, "axis_config_table");
    hala_visualization_2d__copy_asset(templates[1].asset_kind, "render_scene_cache_pack/axis_config_table");
    templates[1].schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    hala_visualization_2d__copy_name_items(templates[1].required_fields, axis_required_fields, 8u);
    templates[1].required_field_count = 8u;
    hala_visualization_2d__copy_name_items(
        templates[1].runtime_alignment,
        axis_runtime_alignment,
        3u);
    templates[1].runtime_alignment_count = 3u;

    hala_visualization_2d__copy_name(templates[2].template_id, "template.series_style_archive.core");
    hala_visualization_2d__copy_id(templates[2].object_id, "series_style_archive");
    hala_visualization_2d__copy_asset(templates[2].asset_kind, "render_scene_cache_pack/series_style_archive");
    templates[2].schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    hala_visualization_2d__copy_name_items(templates[2].required_fields, style_required_fields, 4u);
    templates[2].required_field_count = 4u;
    hala_visualization_2d__copy_name_items(templates[2].entry_fields, style_entry_fields, 9u);
    templates[2].entry_field_count = 9u;

    hala_visualization_2d__copy_name(templates[3].template_id, "template.result_description_card.core");
    hala_visualization_2d__copy_id(templates[3].object_id, "result_description_card");
    hala_visualization_2d__copy_asset(
        templates[3].asset_kind,
        "visualization_result_object_pack/result_description_card");
    templates[3].schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    hala_visualization_2d__copy_name_items(
        templates[3].required_fields,
        description_required_fields,
        8u);
    templates[3].required_field_count = 8u;
    hala_visualization_2d__copy_name_items(
        templates[3].explanation_reference_profiles,
        description_profiles,
        2u);
    templates[3].explanation_reference_profile_count = 2u;

    if (template_count != NULL) {
        *template_count = 4u;
    }
}

static void hala_visualization_2d__set_workspace_package_templates(
    hala_visualization_2d_workspace_package_template_t
        templates[HALA_VISUALIZATION_2D_MAX_WORKSPACE_PACKAGE_TEMPLATES],
    uint32_t* template_count)
{
    const char* result_required_objects[] = {
        "chart_object",
        "axis_config_table",
        "series_style_archive",
        "result_description_card"
    };
    const char* scene_required_fields[] = {
        "cache_id",
        "chart_id",
        "render_strategy_id",
        "allocator_group",
        "object_pool_name",
        "workspace_budget_bytes",
        "integration_targets",
        "diagnostics"
    };
    const char* scene_runtime_alignment[] = {
        "memory.object_pool",
        "array.tensor_sparse_container"
    };
    const char* workflow_required_fields[] = {
        "workflow_id",
        "display_name",
        "sample_id",
        "scenario",
        "reference_profile",
        "result_object_package",
        "scene_cache_package",
        "acceptance_report",
        "integration_targets",
        "diagnostics"
    };
    const char* sample_pack_required_fields[] = {
        "pack_id",
        "sample_id",
        "scenario",
        "workflow_id",
        "reference_profile",
        "workflow_bundles",
        "result_object_package",
        "scene_cache_package",
        "acceptance_report",
        "diagnostics"
    };

    if (templates == NULL) {
        if (template_count != NULL) {
            *template_count = 0u;
        }
        return;
    }

    memset(
        templates,
        0,
        sizeof(hala_visualization_2d_workspace_package_template_t) *
            HALA_VISUALIZATION_2D_MAX_WORKSPACE_PACKAGE_TEMPLATES);

    hala_visualization_2d__copy_name(
        templates[0].template_id,
        "template.result_object_package.entry");
    hala_visualization_2d__copy_asset(
        templates[0].asset_kind,
        "visualization_result_object_pack/plot_result_package");
    hala_visualization_2d__copy_id_items(
        templates[0].required_objects,
        result_required_objects,
        4u);
    templates[0].required_object_count = 4u;
    hala_visualization_2d__copy_name(
        templates[0].workspace_record_kind,
        "visualization_2d_result_object_package");

    hala_visualization_2d__copy_name(
        templates[1].template_id,
        "template.scene_cache_package.entry");
    hala_visualization_2d__copy_asset(
        templates[1].asset_kind,
        "render_scene_cache_pack/plot_scene_cache");
    hala_visualization_2d__copy_name_items(
        templates[1].required_fields,
        scene_required_fields,
        8u);
    templates[1].required_field_count = 8u;
    hala_visualization_2d__copy_name(
        templates[1].workspace_record_kind,
        "visualization_2d_scene_cache_package");
    hala_visualization_2d__copy_name_items(
        templates[1].runtime_alignment,
        scene_runtime_alignment,
        2u);
    templates[1].runtime_alignment_count = 2u;

    hala_visualization_2d__copy_name(
        templates[2].template_id,
        "template.workflow_bundle.entry");
    hala_visualization_2d__copy_asset(
        templates[2].asset_kind,
        "visualization_result_object_pack/workflow_bundle");
    hala_visualization_2d__copy_name_items(
        templates[2].required_fields,
        workflow_required_fields,
        10u);
    templates[2].required_field_count = 10u;
    hala_visualization_2d__copy_name(
        templates[2].workspace_record_kind,
        "visualization_2d_workflow_bundle");

    hala_visualization_2d__copy_name(
        templates[3].template_id,
        "template.regression_sample_pack.entry");
    hala_visualization_2d__copy_asset(
        templates[3].asset_kind,
        "visual_regression_gallery/regression_sample_pack");
    hala_visualization_2d__copy_name_items(
        templates[3].required_fields,
        sample_pack_required_fields,
        10u);
    templates[3].required_field_count = 10u;
    hala_visualization_2d__copy_name(
        templates[3].workspace_record_kind,
        "visualization_2d_regression_sample_pack");

    if (template_count != NULL) {
        *template_count = 4u;
    }
}

static double hala_visualization_2d__chart_finite_ratio(const hala_visualization_2d_chart_object_t* chart) {
    uint32_t i;
    uint64_t total;
    uint64_t finite;

    if (chart == NULL) {
        return 0.0;
    }

    total = 0u;
    finite = 0u;
    for (i = 0u; i < chart->series_count; ++i) {
        total += (uint64_t)chart->series[i].observation_count;
        finite += (uint64_t)chart->series[i].finite_observation_count;
    }
    if (total == 0u) {
        return 1.0;
    }
    return (double)finite / (double)total;
}

static double hala_visualization_2d__functional_completeness_ratio(const hala_visualization_2d_result_object_package_t* package, double regression_pass_rate) {
    double score = 0.0;
    if (package == NULL) {
        return 0.0;
    }
    if (package->chart_object.series_count > 0u) {
        score += 1.0;
    }
    if (package->axis_config_table.tick_count > 0u) {
        score += 1.0;
    }
    if (package->style_archive.entry_count > 0u) {
        score += 1.0;
    }
    if (package->description_card.title[0] != '\0') {
        score += 1.0;
    }
    score /= 4.0;
    if (regression_pass_rate < score) {
        score = regression_pass_rate;
    }
    return score;
}

static const hala_visualization_2d_workflow_contract_t* hala_visualization_2d__find_workflow_contract(
    const hala_visualization_2d_foundation_packet_t* packet,
    const char*                                      workflow_id)
{
    uint32_t i;

    if (packet == NULL || workflow_id == NULL) {
        return NULL;
    }
    for (i = 0u; i < packet->workflow_count; ++i) {
        if (strcmp(packet->workflows[i].workflow_id, workflow_id) == 0) {
            return &packet->workflows[i];
        }
    }
    return NULL;
}

static const hala_visualization_2d_formal_object_t* hala_visualization_2d__find_formal_object(
    const hala_visualization_2d_foundation_packet_t* packet,
    const char*                                      object_id)
{
    uint32_t i;

    if (packet == NULL || object_id == NULL) {
        return NULL;
    }
    for (i = 0u; i < packet->formal_object_count; ++i) {
        if (hala_visualization_2d__streq(packet->formal_objects[i].object_id, object_id)) {
            return &packet->formal_objects[i];
        }
    }
    return NULL;
}

static const hala_visualization_2d_acceptance_sample_t* hala_visualization_2d__find_acceptance_sample(
    const hala_visualization_2d_foundation_packet_t* packet,
    const char*                                      sample_id)
{
    uint32_t i;

    if (packet == NULL || sample_id == NULL) {
        return NULL;
    }
    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        if (hala_visualization_2d__streq(packet->acceptance_samples[i].sample_id, sample_id)) {
            return &packet->acceptance_samples[i];
        }
    }
    return NULL;
}

static bool hala_visualization_2d__name_list_contains(
    const char items[][HALA_VISUALIZATION_2D_NAME_CAPACITY],
    uint32_t count,
    const char* target)
{
    uint32_t i;

    if (target == NULL) {
        return false;
    }
    for (i = 0u; i < count; ++i) {
        if (hala_visualization_2d__streq(items[i], target)) {
            return true;
        }
    }
    return false;
}

static bool hala_visualization_2d__asset_list_contains(
    const char items[][HALA_VISUALIZATION_2D_PATH_CAPACITY],
    uint32_t count,
    const char* target)
{
    uint32_t i;

    if (target == NULL) {
        return false;
    }
    for (i = 0u; i < count; ++i) {
        if (hala_visualization_2d__streq(items[i], target)) {
            return true;
        }
    }
    return false;
}

static bool hala_visualization_2d__id_list_contains(
    const char items[][HALA_VISUALIZATION_2D_ID_CAPACITY],
    uint32_t count,
    const char* target)
{
    uint32_t i;

    if (target == NULL) {
        return false;
    }
    for (i = 0u; i < count; ++i) {
        if (hala_visualization_2d__streq(items[i], target)) {
            return true;
        }
    }
    return false;
}

static bool hala_visualization_2d__asset_manifest_has_entry(const char* asset_name)
{
    return hala_visualization_2d__asset_manifest_entry_find_internal(asset_name) != NULL;
}

static void hala_visualization_2d__append_missing_asset_name(
    char dst[][HALA_VISUALIZATION_2D_NAME_CAPACITY],
    uint32_t* count,
    uint32_t capacity,
    const char* asset_name)
{
    if (dst == NULL || count == NULL || asset_name == NULL || *count >= capacity) {
        return;
    }
    hala_visualization_2d__copy_name(dst[*count], asset_name);
    *count += 1u;
}

static bool hala_visualization_2d__name_array_matches_expected(
    const char actual[][HALA_VISUALIZATION_2D_NAME_CAPACITY],
    uint32_t actual_count,
    const char* const* expected,
    uint32_t expected_count)
{
    uint32_t i;

    if (expected == NULL || actual_count != expected_count) {
        return false;
    }
    for (i = 0u; i < expected_count; ++i) {
        if (!hala_visualization_2d__streq(actual[i], expected[i])) {
            return false;
        }
    }
    return true;
}

static bool hala_visualization_2d__id_array_matches_expected(
    const char actual[][HALA_VISUALIZATION_2D_ID_CAPACITY],
    uint32_t actual_count,
    const char* const* expected,
    uint32_t expected_count)
{
    uint32_t i;

    if (expected == NULL || actual_count != expected_count) {
        return false;
    }
    for (i = 0u; i < expected_count; ++i) {
        if (!hala_visualization_2d__streq(actual[i], expected[i])) {
            return false;
        }
    }
    return true;
}

static hala_status_t hala_visualization_2d__evaluate_template_validation_report(
    const hala_visualization_2d_result_object_package_t*     package,
    const hala_visualization_2d_scene_cache_package_t*       scene_cache_package,
    hala_visualization_2d_template_validation_report_view_t* report)
{
    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(report);

    memset(report, 0, sizeof(*report));
    report->validated_template_ids[report->validated_template_id_count++] = "template.chart_object.core";
    report->validated_template_ids[report->validated_template_id_count++] = "template.axis_config_table.core";
    report->validated_template_ids[report->validated_template_id_count++] = "template.series_style_archive.core";
    report->validated_template_ids[report->validated_template_id_count++] = "template.result_description_card.core";
    report->validated_template_ids[report->validated_template_id_count++] = "template.result_object_package.entry";
    if (scene_cache_package != NULL) {
        report->validated_template_ids[report->validated_template_id_count++] = "template.scene_cache_package.entry";
    }

    if (package->chart_object.chart_id[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "chart_object.chart_id");
    }
    if (package->chart_object.asset_path[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "chart_object.asset_path");
    }
    if (package->axis_config_table.axis_table_id[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "axis_config_table.axis_table_id");
    }
    if (package->axis_config_table.asset_path[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "axis_config_table.asset_path");
    }
    if (package->style_archive.archive_id[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "series_style_archive.archive_id");
    }
    if (package->style_archive.asset_path[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "series_style_archive.asset_path");
    }
    if (package->description_card.result_id[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "result_description_card.result_id");
    }
    if (package->description_card.asset_path[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "result_description_card.asset_path");
    }
    if (package->package_id[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "result_object_package.package_id");
    }
    if (package->asset_path[0] == '\0') {
        hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "result_object_package.asset_path");
    }

    if (package->chart_object.schema_version != HALA_VISUALIZATION_2D_SCHEMA_VERSION) {
        hala_visualization_2d__append_report_issue(report->contract_mismatches, &report->contract_mismatch_count, 16u, "chart_object.schema_version");
    }
    if (package->axis_config_table.schema_version != HALA_VISUALIZATION_2D_SCHEMA_VERSION) {
        hala_visualization_2d__append_report_issue(report->contract_mismatches, &report->contract_mismatch_count, 16u, "axis_config_table.schema_version");
    }
    if (package->style_archive.schema_version != HALA_VISUALIZATION_2D_SCHEMA_VERSION) {
        hala_visualization_2d__append_report_issue(report->contract_mismatches, &report->contract_mismatch_count, 16u, "series_style_archive.schema_version");
    }
    if (package->description_card.schema_version != HALA_VISUALIZATION_2D_SCHEMA_VERSION) {
        hala_visualization_2d__append_report_issue(report->contract_mismatches, &report->contract_mismatch_count, 16u, "result_description_card.schema_version");
    }
    if (package->schema_version != HALA_VISUALIZATION_2D_SCHEMA_VERSION) {
        hala_visualization_2d__append_report_issue(report->contract_mismatches, &report->contract_mismatch_count, 16u, "result_object_package.schema_version");
    }
    if (!hala_visualization_2d__id_list_contains(package->workspace_targets, package->workspace_target_count, "desktop_shell.workspace") ||
        !hala_visualization_2d__id_list_contains(package->workspace_targets, package->workspace_target_count, "task_scheduler") ||
        !hala_visualization_2d__id_list_contains(package->workspace_targets, package->workspace_target_count, "project_space"))
    {
        hala_visualization_2d__append_report_issue(
            report->contract_mismatches,
            &report->contract_mismatch_count,
            16u,
            "result_object_package.workspace_targets");
    }
    if (!hala_visualization_2d__id_list_contains(
            package->chart_object.integration_targets,
            package->chart_object.integration_target_count,
            "desktop_shell.workspace") ||
        !hala_visualization_2d__id_list_contains(
            package->chart_object.integration_targets,
            package->chart_object.integration_target_count,
            "task_scheduler") ||
        !hala_visualization_2d__id_list_contains(
            package->chart_object.integration_targets,
            package->chart_object.integration_target_count,
            "project_space"))
    {
        hala_visualization_2d__append_report_issue(
            report->contract_mismatches,
            &report->contract_mismatch_count,
            16u,
            "chart_object.integration_targets");
    }
    if (!hala_visualization_2d__name_list_contains(
            package->chart_object.shared_runtime_alignment,
            package->chart_object.shared_runtime_alignment_count,
            "runtime.error_model") ||
        !hala_visualization_2d__name_list_contains(
            package->chart_object.shared_runtime_alignment,
            package->chart_object.shared_runtime_alignment_count,
            "runtime.diagnostic_tags") ||
        !hala_visualization_2d__name_list_contains(
            package->chart_object.shared_runtime_alignment,
            package->chart_object.shared_runtime_alignment_count,
            "array.tensor_sparse_container"))
    {
        hala_visualization_2d__append_report_issue(
            report->contract_mismatches,
            &report->contract_mismatch_count,
            16u,
            "chart_object.shared_runtime_alignment");
    }

    if (scene_cache_package != NULL) {
        if (scene_cache_package->cache_id[0] == '\0') {
            hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "scene_cache_package.cache_id");
        }
        if (scene_cache_package->asset_path[0] == '\0') {
            hala_visualization_2d__append_report_issue(report->missing_fields, &report->missing_field_count, 16u, "scene_cache_package.asset_path");
        }
        if (scene_cache_package->schema_version != HALA_VISUALIZATION_2D_SCHEMA_VERSION) {
            hala_visualization_2d__append_report_issue(report->contract_mismatches, &report->contract_mismatch_count, 16u, "scene_cache_package.schema_version");
        }
        if (!hala_visualization_2d__streq(scene_cache_package->chart_id, package->chart_object.chart_id)) {
            hala_visualization_2d__append_report_issue(report->contract_mismatches, &report->contract_mismatch_count, 16u, "scene_cache_package.chart_id");
        }
        if (!hala_visualization_2d__id_list_contains(
                scene_cache_package->integration_targets,
                scene_cache_package->integration_target_count,
                "desktop_shell.workspace") ||
            !hala_visualization_2d__id_list_contains(
                scene_cache_package->integration_targets,
                scene_cache_package->integration_target_count,
                "task_scheduler") ||
            !hala_visualization_2d__id_list_contains(
                scene_cache_package->integration_targets,
                scene_cache_package->integration_target_count,
                "project_space"))
        {
            hala_visualization_2d__append_report_issue(
                report->contract_mismatches,
                &report->contract_mismatch_count,
                16u,
                "scene_cache_package.integration_targets");
        }
    }

    report->passed = (report->missing_field_count == 0u) && (report->contract_mismatch_count == 0u);
    return HALA_OK;
}

static hala_dense_desc_t hala_visualization_2d__f64_vector_desc(double* data, uint32_t count) {
    hala_dense_desc_t desc;

    memset(&desc, 0, sizeof(desc));
    desc.data = data;
    desc.ndim = 1;
    desc.shape[0] = (int64_t)count;
    desc.strides[0] = (int64_t)sizeof(double);
    desc.scalar_type = HALA_SCALAR_F64;
    desc.elem_size = (uint32_t)sizeof(double);
    desc.layout = HALA_LAYOUT_ROW_MAJOR;
    desc.device_kind = HALA_DEVICE_CPU;
    desc.device_id = -1;
    desc.flags = HALA_TFLAG_CONTIGUOUS;
    desc.numel = (int64_t)count;
    desc.byte_offset = 0;
    return desc;
}

static void hala_visualization_2d__init_style_entry(
    hala_visualization_2d_series_style_entry_t* entry,
    const char*                                 series_id,
    const char*                                 label,
    const char*                                 color_hex,
    hala_visualization_2d_line_style_t          line_style,
    const char*                                 marker,
    double                                      line_width,
    double                                      marker_size,
    double                                      alpha,
    int32_t                                     z_index)
{
    if (entry == NULL) {
        return;
    }
    memset(entry, 0, sizeof(*entry));
    hala_visualization_2d__copy_id(entry->series_id, series_id);
    hala_visualization_2d__copy_name(entry->label, label);
    hala_visualization_2d__copy_text(entry->color_hex, sizeof(entry->color_hex), color_hex);
    entry->line_style = line_style;
    hala_visualization_2d__copy_text(entry->marker, sizeof(entry->marker), marker);
    entry->line_width = line_width;
    entry->marker_size = marker_size;
    entry->alpha = alpha;
    entry->z_index = z_index;
}

static void hala_visualization_2d__ensure_sample_data_ready(void) {
    uint32_t i;

    if (s_hala_visualization_2d_sample_data_ready) {
        return;
    }

    for (i = 0u; i < HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT; ++i) {
        double x_value = ((double)i * (2.0 * HALA_VISUALIZATION_2D_PI)) /
                         (double)(HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT - 1u);
        s_hala_visualization_2d_teaching_x[i] = x_value;
        s_hala_visualization_2d_teaching_sin[i] = sin(x_value);
        s_hala_visualization_2d_teaching_cos[i] = cos(x_value);
    }

    for (i = 0u; i < HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT; ++i) {
        double step = (double)i;
        s_hala_visualization_2d_reproduction_step[i] = step;
        s_hala_visualization_2d_reproduction_error[i] = exp(-0.45 * step);
        s_hala_visualization_2d_reproduction_energy[i] = 1.0 - exp(-0.30 * step);
    }

    for (i = 0u; i < HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT; ++i) {
        double x_value = -3.0 + (6.0 * (double)i) /
                                  (double)(HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT - 1u);
        double envelope = exp(-(x_value * x_value));
        s_hala_visualization_2d_regression_x[i] = x_value;
        s_hala_visualization_2d_regression_profile[i] = envelope * sin(3.0 * x_value);
        s_hala_visualization_2d_regression_envelope[i] = envelope;
    }

    s_hala_visualization_2d_sample_data_ready = true;
}

static const hala_visualization_2d_foundation_packet_t* hala_visualization_2d__foundation_packet_view_internal(void) {
    if (!s_hala_visualization_2d_foundation_packet_ready) {
        hala_status_t status = hala_visualization_2d_foundation_packet_init(&s_hala_visualization_2d_foundation_packet);
        if (status != HALA_OK) {
            return NULL;
        }
        s_hala_visualization_2d_foundation_packet_ready = true;
    }
    return &s_hala_visualization_2d_foundation_packet;
}

static hala_status_t hala_visualization_2d__build_teaching_sample_package(
    hala_visualization_2d_result_object_package_t* package)
{
    hala_visualization_2d_chart_object_t chart;
    hala_visualization_2d_axis_config_table_t axis_table;
    hala_visualization_2d_series_style_archive_t style_archive;
    hala_visualization_2d_result_description_card_t description_card;
    hala_visualization_2d_series_binding_t sin_series;
    hala_visualization_2d_series_binding_t cos_series;
    hala_visualization_2d_series_style_entry_t style_entry;
    hala_dense_desc_t x_desc;
    hala_dense_desc_t sin_desc;
    hala_dense_desc_t cos_desc;
    double x_limits[2] = {0.0, 2.0 * HALA_VISUALIZATION_2D_PI};
    double y_limits[2] = {-1.1, 1.1};

    HALA_CHECK_PTR(package);
    hala_visualization_2d__ensure_sample_data_ready();

    x_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_teaching_x,
        HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT);
    sin_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_teaching_sin,
        HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT);
    cos_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_teaching_cos,
        HALA_VISUALIZATION_2D_TEACHING_POINT_COUNT);

    HALA_CHECK(hala_visualization_2d_series_binding_init(
        &sin_series, "sin_wave", "sin(x)", &x_desc, &sin_desc));
    HALA_CHECK(hala_visualization_2d_series_binding_init(
        &cos_series, "cos_wave", "cos(x)", &x_desc, &cos_desc));
    HALA_CHECK(hala_visualization_2d_chart_object_init(
        &chart,
        "vis2d_teaching_chart",
        "Teaching Example Chart",
        HALA_VISUALIZATION_2D_PLOT_LINE,
        "x_axis",
        "y_axis"));
    HALA_CHECK(hala_visualization_2d_chart_object_add_series(&chart, &sin_series));
    HALA_CHECK(hala_visualization_2d_chart_object_add_series(&chart, &cos_series));

    HALA_CHECK(hala_visualization_2d_axis_config_table_init(
        &axis_table,
        "vis2d_teaching_axis",
        "Angle (rad)",
        "Amplitude",
        HALA_VISUALIZATION_2D_AXIS_LINEAR,
        HALA_VISUALIZATION_2D_AXIS_LINEAR,
        x_limits,
        y_limits,
        true,
        true,
        5u,
        "auto"));

    HALA_CHECK(hala_visualization_2d_series_style_archive_init(
        &style_archive,
        "vis2d_teaching_styles",
        "hala.scientific.2d.default"));
    hala_visualization_2d__init_style_entry(
        &style_entry,
        "sin_wave",
        "sin(x)",
        "#004E89",
        HALA_VISUALIZATION_2D_LINE_SOLID,
        "o",
        2.0,
        4.0,
        1.0,
        0);
    HALA_CHECK(hala_visualization_2d_series_style_archive_add_entry(&style_archive, &style_entry));
    hala_visualization_2d__init_style_entry(
        &style_entry,
        "cos_wave",
        "cos(x)",
        "#FF6B35",
        HALA_VISUALIZATION_2D_LINE_SOLID,
        "o",
        2.0,
        4.0,
        1.0,
        1);
    HALA_CHECK(hala_visualization_2d_series_style_archive_add_entry(&style_archive, &style_entry));

    HALA_CHECK(hala_visualization_2d_result_description_card_init(
        &description_card,
        "vis2d_teaching_card",
        "2D Scientific Plot Teaching Example",
        "A formal teaching sample showing two analytical sequences with shared axis governance.",
        "The result package demonstrates that chart, axis, style and explanation objects can move together as a formal asset.",
        "two_d_scientific_plot_teaching_sample"));
    HALA_CHECK(hala_visualization_2d_result_description_card_add_evidence(
        &description_card,
        "visual_regression_gallery/vis2d_teaching_sample"));

    HALA_CHECK(hala_visualization_2d_result_object_package_init(
        package,
        "vis2d_teaching_package",
        &chart,
        &axis_table,
        &style_archive,
        &description_card));
    return hala_visualization_2d_result_object_package_validate(package);
}

static hala_status_t hala_visualization_2d__build_reproduction_sample_package(
    hala_visualization_2d_result_object_package_t* package)
{
    hala_visualization_2d_chart_object_t chart;
    hala_visualization_2d_axis_config_table_t axis_table;
    hala_visualization_2d_series_style_archive_t style_archive;
    hala_visualization_2d_result_description_card_t description_card;
    hala_visualization_2d_series_binding_t error_series;
    hala_visualization_2d_series_binding_t energy_series;
    hala_visualization_2d_series_style_entry_t style_entry;
    hala_dense_desc_t step_desc;
    hala_dense_desc_t error_desc;
    hala_dense_desc_t energy_desc;
    double x_limits[2] = {0.0, (double)(HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT - 1u)};
    double y_limits[2] = {0.0, 1.05};

    HALA_CHECK_PTR(package);
    hala_visualization_2d__ensure_sample_data_ready();

    step_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_reproduction_step,
        HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT);
    error_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_reproduction_error,
        HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT);
    energy_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_reproduction_energy,
        HALA_VISUALIZATION_2D_REPRODUCTION_POINT_COUNT);

    HALA_CHECK(hala_visualization_2d_series_binding_init(
        &error_series,
        "slice_error_norm",
        "slice error norm",
        &step_desc,
        &error_desc));
    HALA_CHECK(hala_visualization_2d_series_binding_init(
        &energy_series,
        "slice_energy_capture",
        "slice energy capture",
        &step_desc,
        &energy_desc));
    HALA_CHECK(hala_visualization_2d_chart_object_init(
        &chart,
        "vis3d_reproduction_chart",
        "3D Reproduction Slice Report",
        HALA_VISUALIZATION_2D_PLOT_LINE,
        "iteration_axis",
        "slice_metric_axis"));
    HALA_CHECK(hala_visualization_2d_chart_object_add_series(&chart, &error_series));
    HALA_CHECK(hala_visualization_2d_chart_object_add_series(&chart, &energy_series));

    HALA_CHECK(hala_visualization_2d_axis_config_table_init(
        &axis_table,
        "vis3d_reproduction_axis",
        "Iteration",
        "Slice Metric",
        HALA_VISUALIZATION_2D_AXIS_LINEAR,
        HALA_VISUALIZATION_2D_AXIS_LINEAR,
        x_limits,
        y_limits,
        true,
        true,
        5u,
        "auto"));

    HALA_CHECK(hala_visualization_2d_series_style_archive_init(
        &style_archive,
        "vis3d_reproduction_styles",
        "hala.scientific.2d.default"));
    hala_visualization_2d__init_style_entry(
        &style_entry,
        "slice_error_norm",
        "slice error norm",
        "#2A9D8F",
        HALA_VISUALIZATION_2D_LINE_SOLID,
        "o",
        2.0,
        4.0,
        1.0,
        0);
    HALA_CHECK(hala_visualization_2d_series_style_archive_add_entry(&style_archive, &style_entry));
    hala_visualization_2d__init_style_entry(
        &style_entry,
        "slice_energy_capture",
        "slice energy capture",
        "#6C757D",
        HALA_VISUALIZATION_2D_LINE_DASH,
        "o",
        2.0,
        4.0,
        1.0,
        1);
    HALA_CHECK(hala_visualization_2d_series_style_archive_add_entry(&style_archive, &style_entry));

    HALA_CHECK(hala_visualization_2d_result_description_card_init(
        &description_card,
        "vis3d_reproduction_card",
        "3D Visualization Reproduction Slice Report",
        "A formal 2D slice report used inside a 3D visualization reproduction workflow.",
        "The package proves that 2D scientific plotting can act as an official explanation surface for 3D experiment slices without leaving the formal object path.",
        "three_d_visualization_research_reproduction_experiment"));
    HALA_CHECK(hala_visualization_2d_result_description_card_add_evidence(
        &description_card,
        "visual_regression_gallery/vis3d_reproduction_slice_report"));

    HALA_CHECK(hala_visualization_2d_result_object_package_init(
        package,
        "vis3d_reproduction_package",
        &chart,
        &axis_table,
        &style_archive,
        &description_card));
    return hala_visualization_2d_result_object_package_validate(package);
}

static hala_status_t hala_visualization_2d__build_regression_gallery_package(
    hala_visualization_2d_result_object_package_t* package)
{
    hala_visualization_2d_chart_object_t chart;
    hala_visualization_2d_axis_config_table_t axis_table;
    hala_visualization_2d_series_style_archive_t style_archive;
    hala_visualization_2d_result_description_card_t description_card;
    hala_visualization_2d_series_binding_t profile_series;
    hala_visualization_2d_series_binding_t envelope_series;
    hala_visualization_2d_series_style_entry_t style_entry;
    hala_dense_desc_t x_desc;
    hala_dense_desc_t profile_desc;
    hala_dense_desc_t envelope_desc;
    double x_limits[2] = {-3.0, 3.0};
    double y_limits[2] = {-1.1, 1.1};

    HALA_CHECK_PTR(package);
    hala_visualization_2d__ensure_sample_data_ready();

    x_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_regression_x,
        HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT);
    profile_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_regression_profile,
        HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT);
    envelope_desc = hala_visualization_2d__f64_vector_desc(
        s_hala_visualization_2d_regression_envelope,
        HALA_VISUALIZATION_2D_REGRESSION_POINT_COUNT);

    HALA_CHECK(hala_visualization_2d_series_binding_init(
        &profile_series,
        "regression_profile",
        "regression profile",
        &x_desc,
        &profile_desc));
    HALA_CHECK(hala_visualization_2d_series_binding_init(
        &envelope_series,
        "regression_envelope",
        "regression envelope",
        &x_desc,
        &envelope_desc));
    HALA_CHECK(hala_visualization_2d_chart_object_init(
        &chart,
        "vis2d_regression_gallery_chart",
        "Regression Gallery Baseline",
        HALA_VISUALIZATION_2D_PLOT_LINE,
        "distance_axis",
        "normalized_response_axis"));
    HALA_CHECK(hala_visualization_2d_chart_object_add_series(&chart, &profile_series));
    HALA_CHECK(hala_visualization_2d_chart_object_add_series(&chart, &envelope_series));

    HALA_CHECK(hala_visualization_2d_axis_config_table_init(
        &axis_table,
        "vis2d_regression_gallery_axis",
        "Normalized Distance",
        "Response",
        HALA_VISUALIZATION_2D_AXIS_LINEAR,
        HALA_VISUALIZATION_2D_AXIS_LINEAR,
        x_limits,
        y_limits,
        true,
        true,
        5u,
        "auto"));

    HALA_CHECK(hala_visualization_2d_series_style_archive_init(
        &style_archive,
        "vis2d_regression_gallery_styles",
        "hala.scientific.2d.default"));
    hala_visualization_2d__init_style_entry(
        &style_entry,
        "regression_profile",
        "regression profile",
        "#8D99AE",
        HALA_VISUALIZATION_2D_LINE_SOLID,
        "o",
        2.0,
        4.0,
        1.0,
        0);
    HALA_CHECK(hala_visualization_2d_series_style_archive_add_entry(&style_archive, &style_entry));
    hala_visualization_2d__init_style_entry(
        &style_entry,
        "regression_envelope",
        "regression envelope",
        "#E63946",
        HALA_VISUALIZATION_2D_LINE_DASH,
        "o",
        2.0,
        4.0,
        1.0,
        1);
    HALA_CHECK(hala_visualization_2d_series_style_archive_add_entry(&style_archive, &style_entry));

    HALA_CHECK(hala_visualization_2d_result_description_card_init(
        &description_card,
        "vis2d_regression_gallery_card",
        "Visual Regression Baseline Gallery",
        "An internal baseline package used to freeze rendering and explanation regressions.",
        "The package keeps visual regression assets on the formal chart, axis, style, and description path instead of ad-hoc scripts.",
        "visual_regression_and_sample_gallery"));
    HALA_CHECK(hala_visualization_2d_result_description_card_add_evidence(
        &description_card,
        "visual_regression_gallery/baseline_gallery"));

    HALA_CHECK(hala_visualization_2d_result_object_package_init(
        package,
        "vis2d_regression_gallery_package",
        &chart,
        &axis_table,
        &style_archive,
        &description_card));
    return hala_visualization_2d_result_object_package_validate(package);
}

static hala_status_t hala_visualization_2d__build_acceptance_sample_package(
    const hala_visualization_2d_acceptance_sample_t*     sample,
    hala_visualization_2d_result_object_package_t*       package)
{
    HALA_CHECK_PTR(sample);
    HALA_CHECK_PTR(package);

    if (hala_visualization_2d__streq(sample->sample_builder_id, "teaching_sample")) {
        return hala_visualization_2d__build_teaching_sample_package(package);
    }
    if (hala_visualization_2d__streq(sample->sample_builder_id, "reproduction_sample")) {
        return hala_visualization_2d__build_reproduction_sample_package(package);
    }
    if (hala_visualization_2d__streq(sample->sample_builder_id, "regression_gallery")) {
        return hala_visualization_2d__build_regression_gallery_package(package);
    }
    return HALA_ERR_INVALID_ARG;
}

HALA_EXPORT hala_status_t hala_visualization_2d_series_binding_init(
    hala_visualization_2d_series_binding_t* binding,
    const char*                             series_id,
    const char*                             label,
    const hala_dense_desc_t*                x_values,
    const hala_dense_desc_t*                y_values)
{
    hala_visualization_2d_diagnostic_record_t* diagnostic;

    HALA_CHECK_PTR(binding);
    HALA_CHECK_PTR(x_values);
    HALA_CHECK_PTR(y_values);

    memset(binding, 0, sizeof(*binding));
    hala_visualization_2d__copy_id(binding->series_id, series_id);
    hala_visualization_2d__copy_name(binding->label, (label != NULL) ? label : series_id);
    binding->x_values = *x_values;
    binding->y_values = *y_values;
    binding->validation_status = HALA_OK;

    if (x_values->numel != y_values->numel || x_values->numel < 0) {
        binding->validation_status = HALA_ERR_SHAPE;
        return HALA_ERR_SHAPE;
    }

    binding->point_count = (uint32_t)x_values->numel;
    binding->observation_count = (uint32_t)(x_values->numel + y_values->numel);
    binding->finite_observation_count =
        hala_visualization_2d__finite_observation_count(x_values) +
        hala_visualization_2d__finite_observation_count(y_values);

    if (binding->finite_observation_count < binding->observation_count) {
        char finite_ratio[32];

        snprintf(
            finite_ratio,
            sizeof(finite_ratio),
            "%.6f",
            (binding->observation_count == 0u)
                ? 1.0
                : ((double)binding->finite_observation_count / (double)binding->observation_count));
        diagnostic = hala_visualization_2d__append_diagnostic(
            binding->diagnostics,
            &binding->diagnostic_count,
            HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
            "HALA_VIS2D_NONFINITE_SERIES_VALUES",
            "warning",
            "series binding contains non-finite x or y values");
        hala_visualization_2d__append_diagnostic_context(
            diagnostic,
            "series_id",
            binding->series_id);
        hala_visualization_2d__append_diagnostic_context(
            diagnostic,
            "finite_ratio",
            finite_ratio);
    }

    if (hala_visualization_2d__dense_axis_is_nonmonotonic(x_values)) {
        diagnostic = hala_visualization_2d__append_diagnostic(
            binding->diagnostics,
            &binding->diagnostic_count,
            HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
            "HALA_VIS2D_NONMONOTONIC_X_AXIS",
            "info",
            "series binding uses a non-monotonic x-domain");
        hala_visualization_2d__append_diagnostic_context(
            diagnostic,
            "series_id",
            binding->series_id);
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_chart_object_init(
    hala_visualization_2d_chart_object_t* chart,
    const char*                           chart_id,
    const char*                           display_name,
    hala_visualization_2d_plot_kind_t     plot_kind,
    const char*                           x_axis_id,
    const char*                           y_axis_id)
{
    HALA_CHECK_PTR(chart);
    memset(chart, 0, sizeof(*chart));
    hala_visualization_2d__copy_id(chart->chart_id, chart_id);
    hala_visualization_2d__copy_name(chart->display_name, display_name);
    hala_visualization_2d__copy_id(chart->x_axis_id, (x_axis_id != NULL) ? x_axis_id : "x_axis");
    hala_visualization_2d__copy_id(chart->y_axis_id, (y_axis_id != NULL) ? y_axis_id : "y_axis");
    hala_visualization_2d__copy_asset(chart->asset_path, "visualization_result_object_pack/chart_object");
    hala_visualization_2d__set_default_targets(chart->integration_targets);
    chart->integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__set_default_runtime_alignment(chart->shared_runtime_alignment);
    chart->shared_runtime_alignment_count = HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT;
    hala_visualization_2d__copy_id(chart->diagnostic_tags[0], "runtime.error_model");
    hala_visualization_2d__copy_id(chart->diagnostic_tags[1], "runtime.diagnostic_tags");
    hala_visualization_2d__copy_id(chart->diagnostic_tags[2], "array.tensor_sparse_container");
    chart->diagnostic_tag_count = 3u;
    chart->plot_kind = plot_kind;
    chart->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_chart_object_add_series(
    hala_visualization_2d_chart_object_t*         chart,
    const hala_visualization_2d_series_binding_t* binding)
{
    HALA_CHECK_PTR(chart);
    HALA_CHECK_PTR(binding);
    HALA_CHECK_ARG(chart->series_count < HALA_VISUALIZATION_2D_MAX_SERIES);
    chart->series[chart->series_count] = *binding;
    hala_visualization_2d__append_diagnostic_items(
        chart->diagnostics,
        &chart->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        binding->diagnostics,
        binding->diagnostic_count);
    chart->series_count += 1u;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_axis_config_table_init(
    hala_visualization_2d_axis_config_table_t* axis_table,
    const char*                                axis_table_id,
    const char*                                x_label,
    const char*                                y_label,
    hala_visualization_2d_axis_scale_t         x_scale,
    hala_visualization_2d_axis_scale_t         y_scale,
    const double*                              x_limits,
    const double*                              y_limits,
    bool                                       grid_enabled,
    bool                                       legend_enabled,
    uint32_t                                   tick_count,
    const char*                                aspect_mode)
{
    HALA_CHECK_PTR(axis_table);
    HALA_CHECK_ARG(tick_count > 0u);

    memset(axis_table, 0, sizeof(*axis_table));
    hala_visualization_2d__copy_id(axis_table->axis_table_id, axis_table_id);
    hala_visualization_2d__copy_name(axis_table->x_label, x_label);
    hala_visualization_2d__copy_name(axis_table->y_label, y_label);
    hala_visualization_2d__copy_text(axis_table->aspect_mode, sizeof(axis_table->aspect_mode), (aspect_mode != NULL) ? aspect_mode : "auto");
    hala_visualization_2d__copy_asset(axis_table->asset_path, "render_scene_cache_pack/axis_config_table");
    axis_table->x_scale = x_scale;
    axis_table->y_scale = y_scale;
    axis_table->grid_enabled = grid_enabled;
    axis_table->legend_enabled = legend_enabled;
    axis_table->tick_count = tick_count;
    axis_table->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;

    if (x_limits != NULL) {
        HALA_CHECK_ARG(x_limits[0] <= x_limits[1]);
        axis_table->x_limits[0] = x_limits[0];
        axis_table->x_limits[1] = x_limits[1];
        axis_table->has_x_limits = true;
    }
    if (y_limits != NULL) {
        HALA_CHECK_ARG(y_limits[0] <= y_limits[1]);
        axis_table->y_limits[0] = y_limits[0];
        axis_table->y_limits[1] = y_limits[1];
        axis_table->has_y_limits = true;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_series_style_archive_init(
    hala_visualization_2d_series_style_archive_t* archive,
    const char*                                   archive_id,
    const char*                                   palette_id)
{
    HALA_CHECK_PTR(archive);
    memset(archive, 0, sizeof(*archive));
    hala_visualization_2d__copy_id(archive->archive_id, archive_id);
    hala_visualization_2d__copy_name(archive->palette_id, (palette_id != NULL) ? palette_id : "hala.scientific.2d.default");
    hala_visualization_2d__copy_asset(archive->asset_path, "render_scene_cache_pack/series_style_archive");
    archive->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_series_style_archive_add_entry(
    hala_visualization_2d_series_style_archive_t*     archive,
    const hala_visualization_2d_series_style_entry_t* entry)
{
    HALA_CHECK_PTR(archive);
    HALA_CHECK_PTR(entry);
    HALA_CHECK_ARG(archive->entry_count < HALA_VISUALIZATION_2D_MAX_STYLE_ENTRIES);
    archive->entries[archive->entry_count] = *entry;
    archive->entry_count += 1u;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_result_description_card_init(
    hala_visualization_2d_result_description_card_t* card,
    const char*                                      result_id,
    const char*                                      title,
    const char*                                      summary,
    const char*                                      interpretation,
    const char*                                      scenario)
{
    hala_visualization_2d_diagnostic_record_t* diagnostic;

    HALA_CHECK_PTR(card);
    memset(card, 0, sizeof(*card));
    hala_visualization_2d__copy_id(card->result_id, result_id);
    hala_visualization_2d__copy_name(card->title, title);
    hala_visualization_2d__copy_text(card->summary, HALA_VISUALIZATION_2D_TEXT_CAPACITY, summary);
    hala_visualization_2d__copy_text(card->interpretation, HALA_VISUALIZATION_2D_TEXT_CAPACITY, interpretation);
    hala_visualization_2d__copy_name(card->scenario, scenario);
    hala_visualization_2d__set_default_runtime_alignment(card->runtime_alignment);
    card->runtime_alignment_count = HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT;
    hala_visualization_2d__copy_asset(card->asset_path, "visualization_result_object_pack/result_description_card");
    if (interpretation == NULL || interpretation[0] == '\0') {
        diagnostic = hala_visualization_2d__append_diagnostic(
            card->diagnostics,
            &card->diagnostic_count,
            HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
            "HALA_VIS2D_RESULT_INTERPRETATION_EMPTY",
            "warning",
            "result description card is missing interpretation text");
        hala_visualization_2d__append_diagnostic_context(
            diagnostic,
            "result_id",
            card->result_id);
    }
    card->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_result_description_card_add_evidence(
    hala_visualization_2d_result_description_card_t* card,
    const char*                                      asset_path)
{
    HALA_CHECK_PTR(card);
    HALA_CHECK_ARG(card->evidence_asset_count < HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES);
    hala_visualization_2d__copy_asset(card->evidence_assets[card->evidence_asset_count], asset_path);
    card->evidence_asset_count += 1u;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_result_object_package_init(
    hala_visualization_2d_result_object_package_t*         package,
    const char*                                            package_id,
    const hala_visualization_2d_chart_object_t*            chart,
    const hala_visualization_2d_axis_config_table_t*       axis_table,
    const hala_visualization_2d_series_style_archive_t*    style_archive,
    const hala_visualization_2d_result_description_card_t* description_card)
{
    uint32_t i;

    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(chart);
    HALA_CHECK_PTR(axis_table);
    HALA_CHECK_PTR(style_archive);
    HALA_CHECK_PTR(description_card);

    memset(package, 0, sizeof(*package));
    hala_visualization_2d__copy_id(package->package_id, package_id);
    package->chart_object = *chart;
    package->axis_config_table = *axis_table;
    package->style_archive = *style_archive;
    package->description_card = *description_card;
    hala_visualization_2d__set_default_targets(package->workspace_targets);
    package->workspace_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__append_diagnostic_items(
        package->diagnostics,
        &package->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        chart->diagnostics,
        chart->diagnostic_count);
    hala_visualization_2d__append_diagnostic_items(
        package->diagnostics,
        &package->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        axis_table->diagnostics,
        axis_table->diagnostic_count);
    hala_visualization_2d__append_diagnostic_items(
        package->diagnostics,
        &package->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        style_archive->diagnostics,
        style_archive->diagnostic_count);
    hala_visualization_2d__append_diagnostic_items(
        package->diagnostics,
        &package->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        description_card->diagnostics,
        description_card->diagnostic_count);
    for (i = 0u; i < chart->series_count; ++i) {
        uint32_t j;
        bool     matched = false;

        for (j = 0u; j < style_archive->entry_count; ++j) {
            if (strcmp(chart->series[i].series_id, style_archive->entries[j].series_id) == 0) {
                matched = true;
                break;
            }
        }
        if (!matched) {
            hala_visualization_2d_diagnostic_record_t* diagnostic =
                hala_visualization_2d__append_diagnostic(
                    package->diagnostics,
                    &package->diagnostic_count,
                    HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
                    "HALA_VIS2D_STYLE_ARCHIVE_INCOMPLETE",
                    "warning",
                    "style archive does not cover every chart series");
            hala_visualization_2d__append_diagnostic_context(
                diagnostic,
                "package_id",
                package->package_id);
            break;
        }
    }
    hala_visualization_2d__copy_asset(package->asset_path, "visualization_result_object_pack/plot_result_package");
    package->status = HALA_OK;
    package->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_result_object_package_validate(
    const hala_visualization_2d_result_object_package_t* package)
{
    uint32_t i;
    bool matched;

    HALA_CHECK_PTR(package);
    HALA_CHECK_ARG(package->chart_object.series_count > 0u);
    HALA_CHECK_ARG(package->axis_config_table.tick_count > 0u);
    HALA_CHECK_ARG(package->style_archive.entry_count > 0u);
    HALA_CHECK_ARG(package->description_card.title[0] != '\0');
    HALA_CHECK_ARG(package->chart_object.integration_target_count > 0u);
    HALA_CHECK_ARG(package->chart_object.shared_runtime_alignment_count > 0u);
    HALA_CHECK_ARG(package->description_card.runtime_alignment_count > 0u);
    HALA_CHECK_ARG(hala_visualization_2d__id_list_contains(
        package->chart_object.integration_targets,
        package->chart_object.integration_target_count,
        "desktop_shell.workspace"));
    HALA_CHECK_ARG(hala_visualization_2d__id_list_contains(
        package->chart_object.integration_targets,
        package->chart_object.integration_target_count,
        "task_scheduler"));
    HALA_CHECK_ARG(hala_visualization_2d__id_list_contains(
        package->chart_object.integration_targets,
        package->chart_object.integration_target_count,
        "project_space"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->chart_object.shared_runtime_alignment,
        package->chart_object.shared_runtime_alignment_count,
        "runtime.error_model"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->chart_object.shared_runtime_alignment,
        package->chart_object.shared_runtime_alignment_count,
        "runtime.diagnostic_tags"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->chart_object.shared_runtime_alignment,
        package->chart_object.shared_runtime_alignment_count,
        "array.tensor_sparse_container"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->description_card.runtime_alignment,
        package->description_card.runtime_alignment_count,
        "runtime.error_model"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->description_card.runtime_alignment,
        package->description_card.runtime_alignment_count,
        "runtime.diagnostic_tags"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->description_card.runtime_alignment,
        package->description_card.runtime_alignment_count,
        "memory.object_pool"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->description_card.runtime_alignment,
        package->description_card.runtime_alignment_count,
        "array.tensor_sparse_container"));
    HALA_CHECK_ARG(hala_visualization_2d__name_list_contains(
        package->description_card.runtime_alignment,
        package->description_card.runtime_alignment_count,
        "numeric.special_function_core"));

    for (i = 0u; i < package->chart_object.series_count; ++i) {
        uint32_t j;
        matched = false;
        for (j = 0u; j < package->style_archive.entry_count; ++j) {
            if (strcmp(package->chart_object.series[i].series_id, package->style_archive.entries[j].series_id) == 0) {
                matched = true;
                break;
            }
        }
        HALA_CHECK_ARG(matched);
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_scene_cache_package_init(
    hala_visualization_2d_scene_cache_package_t* cache,
    const char*                                  cache_id,
    const hala_visualization_2d_result_object_package_t* package,
    const char*                                  render_strategy_id,
    const char*                                  allocator_group,
    const char*                                  object_pool_name,
    uint64_t                                     workspace_budget_bytes,
    hala_pool_t*                                 shared_pool,
    hala_obj_pool_t*                             shared_object_pool)
{
    HALA_CHECK_PTR(package);
    return hala_visualization_2d_scene_cache_package_init_from_chart_object(
        cache,
        cache_id,
        &package->chart_object,
        render_strategy_id,
        allocator_group,
        object_pool_name,
        workspace_budget_bytes,
        shared_pool,
        shared_object_pool);
}

HALA_EXPORT hala_status_t hala_visualization_2d_scene_cache_package_init_from_chart_object(
    hala_visualization_2d_scene_cache_package_t* cache,
    const char*                                  cache_id,
    const hala_visualization_2d_chart_object_t*  chart,
    const char*                                  render_strategy_id,
    const char*                                  allocator_group,
    const char*                                  object_pool_name,
    uint64_t                                     workspace_budget_bytes,
    hala_pool_t*                                 shared_pool,
    hala_obj_pool_t*                             shared_object_pool)
{
    HALA_CHECK_PTR(cache);
    HALA_CHECK_PTR(chart);
    memset(cache, 0, sizeof(*cache));
    hala_visualization_2d__copy_id(cache->cache_id, cache_id);
    hala_visualization_2d__copy_id(cache->chart_id, chart->chart_id);
    hala_visualization_2d__copy_name(cache->render_strategy_id, render_strategy_id);
    hala_visualization_2d__copy_name(cache->allocator_group, (allocator_group != NULL) ? allocator_group : "visualization_scene_cache");
    hala_visualization_2d__copy_name(cache->object_pool_name, (object_pool_name != NULL) ? object_pool_name : "visualization_chart_object_pool");
    hala_visualization_2d__set_default_targets(cache->integration_targets);
    cache->integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__copy_asset(cache->asset_path, "render_scene_cache_pack/plot_scene_cache");
    cache->workspace_budget_bytes = workspace_budget_bytes;
    cache->shared_pool = shared_pool;
    cache->shared_object_pool = shared_object_pool;
    cache->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_report_build(
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_acceptance_metrics_t*    metrics,
    hala_visualization_2d_acceptance_report_t*           report)
{
    double measured[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES];
    double thresholds[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES] = {1.0, 0.999999, 33.0};
    hala_visualization_2d_gate_dimension_t dims[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES] = {
        HALA_VISUALIZATION_2D_GATE_FUNCTIONAL_COMPLETENESS,
        HALA_VISUALIZATION_2D_GATE_NUMERICAL_STABILITY,
        HALA_VISUALIZATION_2D_GATE_PERFORMANCE_CEILING
    };
    const char* gate_ids[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES] = {
        "vis2d_functional_completeness_gate",
        "vis2d_numerical_stability_gate",
        "vis2d_performance_ceiling_gate"
    };
    const char* metric_ids[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES] = {
        "functional_completeness_ratio",
        "finite_value_ratio",
        "peak_render_time_ms"
    };
    const char* comparators[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES] = {">=", ">=", "<="};
    const char* units[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES] = {"ratio", "ratio", "ms"};
    const char* evidence[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES][HALA_VISUALIZATION_2D_MAX_GATE_EVIDENCE_ASSETS] = {
        {
            "visualization_result_object_pack/plot_result_package",
            "visual_regression_gallery"
        },
        {
            "visualization_result_object_pack/chart_object",
            "visualization_result_object_pack/result_description_card"
        },
        {
            "render_scene_cache_pack/plot_scene_cache",
            NULL
        }
    };
    const uint32_t evidence_counts[HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES] = {2u, 2u, 1u};
    uint32_t i;

    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(metrics);
    HALA_CHECK_PTR(report);

    memset(report, 0, sizeof(*report));
    hala_visualization_2d__copy_id(report->package_id, package->package_id);
    measured[0] = hala_visualization_2d__functional_completeness_ratio(package, metrics->regression_pass_rate);
    measured[1] = hala_visualization_2d__chart_finite_ratio(&package->chart_object);
    measured[2] = metrics->peak_render_time_ms;
    report->passed = true;

    for (i = 0u; i < HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES; ++i) {
        hala_visualization_2d_gate_evaluation_t* evaluation = &report->evaluations[i];
        hala_visualization_2d__copy_id(evaluation->gate.gate_id, gate_ids[i]);
        hala_visualization_2d__copy_id(evaluation->gate.metric_id, metric_ids[i]);
        hala_visualization_2d__copy_text(evaluation->gate.comparator, sizeof(evaluation->gate.comparator), comparators[i]);
        hala_visualization_2d__copy_text(evaluation->gate.unit, sizeof(evaluation->gate.unit), units[i]);
        hala_visualization_2d__copy_asset_items(evaluation->gate.evidence_assets, evidence[i], evidence_counts[i]);
        evaluation->gate.evidence_asset_count = evidence_counts[i];
        evaluation->gate.dimension = dims[i];
        evaluation->gate.threshold = thresholds[i];
        evaluation->measured_value = measured[i];
        evaluation->passed = (strcmp(comparators[i], "<=") == 0) ? (measured[i] <= thresholds[i]) : (measured[i] >= thresholds[i]);
        if (!evaluation->passed) {
            hala_visualization_2d_diagnostic_record_t* diagnostic =
                hala_visualization_2d__append_diagnostic(
                    report->diagnostics,
                    &report->diagnostic_count,
                    HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
                    "HALA_VIS2D_ACCEPTANCE_GATE_FAILED",
                    "warning",
                    "a frozen visualization acceptance gate failed");
            hala_visualization_2d__append_diagnostic_context(
                diagnostic,
                "gate_id",
                evaluation->gate.gate_id);
            report->passed = false;
        }
    }
    report->evaluation_count = HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_GATES;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_workflow_bundle_init(
    hala_visualization_2d_workflow_bundle_t*             bundle,
    const hala_visualization_2d_acceptance_sample_t*     sample,
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_scene_cache_package_t*   scene_cache_package,
    const hala_visualization_2d_acceptance_report_t*     acceptance_report)
{
    hala_visualization_2d_foundation_packet_t foundation;
    const hala_visualization_2d_workflow_contract_t* contract;

    HALA_CHECK_PTR(bundle);
    HALA_CHECK_PTR(sample);
    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(scene_cache_package);
    HALA_CHECK_PTR(acceptance_report);

    HALA_CHECK(hala_visualization_2d_foundation_packet_init(&foundation));
    contract = hala_visualization_2d__find_workflow_contract(&foundation, sample->workflow_id);
    HALA_CHECK_ARG(contract != NULL);

    memset(bundle, 0, sizeof(*bundle));
    hala_visualization_2d__copy_id(bundle->workflow_id, contract->workflow_id);
    hala_visualization_2d__copy_name(bundle->display_name, contract->display_name);
    hala_visualization_2d__copy_id(bundle->sample_id, sample->sample_id);
    hala_visualization_2d__copy_name(bundle->scenario, sample->scenario);
    hala_visualization_2d__copy_name(bundle->reference_profile, contract->reference_profile);
    bundle->result_object_package = *package;
    bundle->scene_cache_package = *scene_cache_package;
    bundle->acceptance_report = *acceptance_report;
    hala_visualization_2d__set_default_targets(bundle->integration_targets);
    bundle->integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__append_diagnostic_items(
        bundle->diagnostics,
        &bundle->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        package->diagnostics,
        package->diagnostic_count);
    hala_visualization_2d__append_diagnostic_items(
        bundle->diagnostics,
        &bundle->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        scene_cache_package->diagnostics,
        scene_cache_package->diagnostic_count);
    hala_visualization_2d__append_diagnostic_items(
        bundle->diagnostics,
        &bundle->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        acceptance_report->diagnostics,
        acceptance_report->diagnostic_count);
    {
        hala_visualization_2d_diagnostic_record_t* diagnostic =
            hala_visualization_2d__append_diagnostic(
                bundle->diagnostics,
                &bundle->diagnostic_count,
                HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
                "HALA_VIS2D_WORKFLOW_BUNDLE_READY",
                "info",
                "workflow bundle is frozen and ready for whole-machine routing");
        hala_visualization_2d__append_diagnostic_context(
            diagnostic,
            "sample_id",
            sample->sample_id);
        hala_visualization_2d__append_diagnostic_context(
            diagnostic,
            "workflow_id",
            contract->workflow_id);
    }
    bundle->status = (acceptance_report->passed) ? HALA_OK : HALA_ERR_STATE;
    bundle->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    snprintf(
        bundle->asset_path,
        sizeof(bundle->asset_path),
        "visualization_result_object_pack/workflow_bundle/%s.%s",
        sample->sample_id,
        contract->workflow_id);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_regression_sample_pack_init(
    hala_visualization_2d_regression_sample_pack_t*      sample_pack,
    const hala_visualization_2d_acceptance_sample_t*     sample,
    const hala_visualization_2d_workflow_bundle_t*       workflow_bundle,
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_scene_cache_package_t*   scene_cache_package,
    const hala_visualization_2d_acceptance_report_t*     acceptance_report)
{
    HALA_CHECK_PTR(sample_pack);
    HALA_CHECK_PTR(sample);
    HALA_CHECK_PTR(workflow_bundle);
    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(scene_cache_package);
    HALA_CHECK_PTR(acceptance_report);

    memset(sample_pack, 0, sizeof(*sample_pack));
    snprintf(
        sample_pack->pack_id,
        sizeof(sample_pack->pack_id),
        "vis2d_sample_pack.%s",
        sample->sample_id);
    hala_visualization_2d__copy_id(sample_pack->sample_id, sample->sample_id);
    hala_visualization_2d__copy_name(sample_pack->scenario, sample->scenario);
    hala_visualization_2d__copy_id(sample_pack->workflow_id, sample->workflow_id);
    hala_visualization_2d__copy_name(sample_pack->reference_profile, workflow_bundle->reference_profile);
    sample_pack->public_example = sample->public_example;
    sample_pack->workflow_bundles[0] = *workflow_bundle;
    sample_pack->workflow_bundle_count = 1u;
    sample_pack->result_object_package = *package;
    sample_pack->scene_cache_package = *scene_cache_package;
    sample_pack->acceptance_report = *acceptance_report;
    hala_visualization_2d__append_diagnostic_items(
        sample_pack->diagnostics,
        &sample_pack->diagnostic_count,
        HALA_VISUALIZATION_2D_MAX_DIAGNOSTICS,
        workflow_bundle->diagnostics,
        workflow_bundle->diagnostic_count);
    sample_pack->status = (acceptance_report->passed) ? HALA_OK : HALA_ERR_STATE;
    sample_pack->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    snprintf(
        sample_pack->asset_path,
        sizeof(sample_pack->asset_path),
        "visual_regression_gallery/regression_sample_pack/%s",
        sample->sample_id);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_packet_init(
    hala_visualization_2d_foundation_packet_t* packet)
{
    HALA_CHECK_PTR(packet);
    memset(packet, 0, sizeof(*packet));

    hala_visualization_2d__copy_text(packet->packet, sizeof(packet->packet), HALA_VISUALIZATION_2D_FOUNDATION_PACKET);
    hala_visualization_2d__copy_name(packet->version_tag, HALA_VISUALIZATION_2D_VERSION_TAG);
    packet->stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;

    hala_visualization_2d__copy_name(packet->public_capabilities[0], "formal_chart_object");
    hala_visualization_2d__copy_name(packet->public_capabilities[1], "formal_axis_config_table");
    hala_visualization_2d__copy_name(packet->public_capabilities[2], "formal_series_style_archive");
    hala_visualization_2d__copy_name(packet->public_capabilities[3], "formal_result_description_card");
    hala_visualization_2d__copy_name(packet->public_capabilities[4], "result_object_package_entry");
    hala_visualization_2d__copy_name(packet->public_capabilities[5], "scene_cache_package_entry");
    hala_visualization_2d__copy_name(packet->public_capabilities[6], "visual_regression_gallery_entry");
    packet->public_capability_count = 7u;

    hala_visualization_2d__copy_name(packet->internal_validation_capabilities[0], "matlab_graphics_workflow_reference");
    hala_visualization_2d__copy_name(packet->internal_validation_capabilities[1], "mathematica_notebook_result_explanation_threshold");
    hala_visualization_2d__copy_name(packet->internal_validation_capabilities[2], "vtk_result_interpretation_threshold");
    hala_visualization_2d__copy_name(packet->internal_validation_capabilities[3], "avx2_primitive_batch_evaluation");
    hala_visualization_2d__copy_name(packet->internal_validation_capabilities[4], "avx512_point_cloud_postprocess_evaluation");
    hala_visualization_2d__copy_name(packet->internal_validation_capabilities[5], "cuda_flow_render_evaluation");
    hala_visualization_2d__copy_name(packet->internal_validation_capabilities[6], "external_bridge_exit_plan");
    packet->internal_validation_capability_count = 7u;

    hala_visualization_2d__copy_id(packet->formal_objects[0].object_id, "chart_object");
    hala_visualization_2d__copy_name(packet->formal_objects[0].display_name, "Chart Object");
    hala_visualization_2d__copy_asset(packet->formal_objects[0].asset_path, "visualization_result_object_pack/chart_object");
    packet->formal_objects[0].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    {
        const char* chart_workflows[3] = {
            "result_object_modeling_and_expression_boundary_confirmation",
            "data_ingress_and_view_asset_loading",
            "render_strategy_and_graphic_configuration"
        };
        hala_visualization_2d__copy_id_items(packet->formal_objects[0].required_by_workflows, chart_workflows, 3u);
        packet->formal_objects[0].required_workflow_count = 3u;
    }
    hala_visualization_2d__set_default_targets(packet->formal_objects[0].integration_targets);
    packet->formal_objects[0].integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__copy_id(packet->formal_objects[1].object_id, "axis_config_table");
    hala_visualization_2d__copy_name(packet->formal_objects[1].display_name, "Axis Config Table");
    hala_visualization_2d__copy_asset(packet->formal_objects[1].asset_path, "render_scene_cache_pack/axis_config_table");
    packet->formal_objects[1].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    {
        const char* axis_workflows[2] = {
            "data_ingress_and_view_asset_loading",
            "render_strategy_and_graphic_configuration"
        };
        hala_visualization_2d__copy_id_items(packet->formal_objects[1].required_by_workflows, axis_workflows, 2u);
        packet->formal_objects[1].required_workflow_count = 2u;
    }
    hala_visualization_2d__set_default_targets(packet->formal_objects[1].integration_targets);
    packet->formal_objects[1].integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__copy_id(packet->formal_objects[2].object_id, "series_style_archive");
    hala_visualization_2d__copy_name(packet->formal_objects[2].display_name, "Series Style Archive");
    hala_visualization_2d__copy_asset(packet->formal_objects[2].asset_path, "render_scene_cache_pack/series_style_archive");
    packet->formal_objects[2].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_id(packet->formal_objects[2].required_by_workflows[0], "render_strategy_and_graphic_configuration");
    packet->formal_objects[2].required_workflow_count = 1u;
    hala_visualization_2d__set_default_targets(packet->formal_objects[2].integration_targets);
    packet->formal_objects[2].integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__copy_id(packet->formal_objects[3].object_id, "result_description_card");
    hala_visualization_2d__copy_name(packet->formal_objects[3].display_name, "Result Description Card");
    hala_visualization_2d__copy_asset(packet->formal_objects[3].asset_path, "visualization_result_object_pack/result_description_card");
    packet->formal_objects[3].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    {
        const char* description_workflows[2] = {
            "result_object_modeling_and_expression_boundary_confirmation",
            "render_strategy_and_graphic_configuration"
        };
        hala_visualization_2d__copy_id_items(packet->formal_objects[3].required_by_workflows, description_workflows, 2u);
        packet->formal_objects[3].required_workflow_count = 2u;
    }
    hala_visualization_2d__set_default_targets(packet->formal_objects[3].integration_targets);
    packet->formal_objects[3].integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    packet->formal_object_count = 4u;

    hala_visualization_2d__copy_id(packet->formal_asset_packs[0].pack_id, "visualization_result_object_pack");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[0].asset_path, "visualization_result_object_pack");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[0].contained_assets[0], "visualization_result_object_pack/chart_object");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[0].contained_assets[1], "visualization_result_object_pack/result_description_card");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[0].contained_assets[2], "visualization_result_object_pack/plot_result_package");
    packet->formal_asset_packs[0].contained_asset_count = 3u;
    hala_visualization_2d__copy_id(packet->formal_asset_packs[0].reuse_workflows[0], "result_object_modeling_and_expression_boundary_confirmation");
    hala_visualization_2d__copy_id(packet->formal_asset_packs[0].reuse_workflows[1], "render_strategy_and_graphic_configuration");
    packet->formal_asset_packs[0].reuse_workflow_count = 2u;
    packet->formal_asset_packs[0].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_id(packet->formal_asset_packs[1].pack_id, "render_scene_cache_pack");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[1].asset_path, "render_scene_cache_pack");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[1].contained_assets[0], "render_scene_cache_pack/axis_config_table");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[1].contained_assets[1], "render_scene_cache_pack/series_style_archive");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[1].contained_assets[2], "render_scene_cache_pack/plot_scene_cache");
    packet->formal_asset_packs[1].contained_asset_count = 3u;
    hala_visualization_2d__copy_id(packet->formal_asset_packs[1].reuse_workflows[0], "data_ingress_and_view_asset_loading");
    hala_visualization_2d__copy_id(packet->formal_asset_packs[1].reuse_workflows[1], "render_strategy_and_graphic_configuration");
    packet->formal_asset_packs[1].reuse_workflow_count = 2u;
    packet->formal_asset_packs[1].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_id(packet->formal_asset_packs[2].pack_id, "visual_regression_gallery");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[2].asset_path, "visual_regression_gallery");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[2].contained_assets[0], "visual_regression_gallery/vis2d_teaching_sample");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[2].contained_assets[1], "visual_regression_gallery/vis3d_reproduction_slice_report");
    hala_visualization_2d__copy_asset(packet->formal_asset_packs[2].contained_assets[2], "visual_regression_gallery/baseline_gallery");
    packet->formal_asset_packs[2].contained_asset_count = 3u;
    hala_visualization_2d__copy_id(packet->formal_asset_packs[2].reuse_workflows[0], "data_ingress_and_view_asset_loading");
    hala_visualization_2d__copy_id(packet->formal_asset_packs[2].reuse_workflows[1], "render_strategy_and_graphic_configuration");
    packet->formal_asset_packs[2].reuse_workflow_count = 2u;
    packet->formal_asset_packs[2].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    packet->formal_asset_pack_count = 3u;

    hala_visualization_2d__copy_id(packet->workflows[0].workflow_id, "result_object_modeling_and_expression_boundary_confirmation");
    hala_visualization_2d__copy_name(packet->workflows[0].display_name, "Result Object Modeling And Expression Boundary Confirmation");
    hala_visualization_2d__copy_id(packet->workflows[0].required_objects[0], "chart_object");
    hala_visualization_2d__copy_id(packet->workflows[0].required_objects[1], "result_description_card");
    packet->workflows[0].required_object_count = 2u;
    hala_visualization_2d__copy_id(packet->workflows[0].outputs[0], "chart_object");
    hala_visualization_2d__copy_id(packet->workflows[0].outputs[1], "result_description_card");
    packet->workflows[0].output_count = 2u;
    packet->workflows[0].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->workflows[0].reference_profile, "matlab_graphics_workflow_reference");

    hala_visualization_2d__copy_id(packet->workflows[1].workflow_id, "data_ingress_and_view_asset_loading");
    hala_visualization_2d__copy_name(packet->workflows[1].display_name, "Data Ingress And View Asset Loading");
    hala_visualization_2d__copy_id(packet->workflows[1].required_objects[0], "chart_object");
    hala_visualization_2d__copy_id(packet->workflows[1].required_objects[1], "axis_config_table");
    packet->workflows[1].required_object_count = 2u;
    hala_visualization_2d__copy_id(packet->workflows[1].outputs[0], "chart_object");
    hala_visualization_2d__copy_id(packet->workflows[1].outputs[1], "axis_config_table");
    hala_visualization_2d__copy_id(packet->workflows[1].outputs[2], "scene_cache_package");
    packet->workflows[1].output_count = 3u;
    packet->workflows[1].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->workflows[1].reference_profile, "matlab_graphics_workflow_reference");

    hala_visualization_2d__copy_id(packet->workflows[2].workflow_id, "render_strategy_and_graphic_configuration");
    hala_visualization_2d__copy_name(packet->workflows[2].display_name, "Render Strategy And Graphic Configuration");
    hala_visualization_2d__copy_id(packet->workflows[2].required_objects[0], "chart_object");
    hala_visualization_2d__copy_id(packet->workflows[2].required_objects[1], "axis_config_table");
    hala_visualization_2d__copy_id(packet->workflows[2].required_objects[2], "series_style_archive");
    hala_visualization_2d__copy_id(packet->workflows[2].required_objects[3], "result_description_card");
    packet->workflows[2].required_object_count = 4u;
    hala_visualization_2d__copy_id(packet->workflows[2].outputs[0], "result_object_package");
    hala_visualization_2d__copy_id(packet->workflows[2].outputs[1], "scene_cache_package");
    hala_visualization_2d__copy_id(packet->workflows[2].outputs[2], "visual_regression_gallery");
    packet->workflows[2].output_count = 3u;
    packet->workflows[2].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->workflows[2].reference_profile, "vtk_visual_result_interpretation_threshold");
    packet->workflow_count = 3u;

    hala_visualization_2d__copy_id(packet->acceptance_gates[0].gate_id, "vis2d_functional_completeness_gate");
    packet->acceptance_gates[0].dimension = HALA_VISUALIZATION_2D_GATE_FUNCTIONAL_COMPLETENESS;
    hala_visualization_2d__copy_id(packet->acceptance_gates[0].metric_id, "functional_completeness_ratio");
    hala_visualization_2d__copy_text(packet->acceptance_gates[0].comparator, sizeof(packet->acceptance_gates[0].comparator), ">=");
    packet->acceptance_gates[0].threshold = 1.0;
    hala_visualization_2d__copy_text(packet->acceptance_gates[0].unit, sizeof(packet->acceptance_gates[0].unit), "ratio");
    {
        const char* gate0_evidence[2] = {
            "visualization_result_object_pack/plot_result_package",
            "visualization_2d_capability_commitments"
        };
        hala_visualization_2d__copy_asset_items(packet->acceptance_gates[0].evidence_assets, gate0_evidence, 2u);
        packet->acceptance_gates[0].evidence_asset_count = 2u;
    }
    hala_visualization_2d__copy_id(packet->acceptance_gates[1].gate_id, "vis2d_numerical_stability_gate");
    packet->acceptance_gates[1].dimension = HALA_VISUALIZATION_2D_GATE_NUMERICAL_STABILITY;
    hala_visualization_2d__copy_id(packet->acceptance_gates[1].metric_id, "finite_value_ratio");
    hala_visualization_2d__copy_text(packet->acceptance_gates[1].comparator, sizeof(packet->acceptance_gates[1].comparator), ">=");
    packet->acceptance_gates[1].threshold = 0.999999;
    hala_visualization_2d__copy_text(packet->acceptance_gates[1].unit, sizeof(packet->acceptance_gates[1].unit), "ratio");
    {
        const char* gate1_evidence[2] = {
            "visualization_result_object_pack/chart_object",
            "visualization_2d_diagnostic_contracts"
        };
        hala_visualization_2d__copy_asset_items(packet->acceptance_gates[1].evidence_assets, gate1_evidence, 2u);
        packet->acceptance_gates[1].evidence_asset_count = 2u;
    }
    hala_visualization_2d__copy_id(packet->acceptance_gates[2].gate_id, "vis2d_performance_ceiling_gate");
    packet->acceptance_gates[2].dimension = HALA_VISUALIZATION_2D_GATE_PERFORMANCE_CEILING;
    hala_visualization_2d__copy_id(packet->acceptance_gates[2].metric_id, "peak_render_time_ms");
    hala_visualization_2d__copy_text(packet->acceptance_gates[2].comparator, sizeof(packet->acceptance_gates[2].comparator), "<=");
    packet->acceptance_gates[2].threshold = 33.0;
    hala_visualization_2d__copy_text(packet->acceptance_gates[2].unit, sizeof(packet->acceptance_gates[2].unit), "ms");
    hala_visualization_2d__copy_asset(packet->acceptance_gates[2].evidence_assets[0], "render_scene_cache_pack/plot_scene_cache");
    hala_visualization_2d__copy_asset(packet->acceptance_gates[2].evidence_assets[1], "visualization_2d_performance_baseline");
    packet->acceptance_gates[2].evidence_asset_count = 2u;
    packet->acceptance_gate_count = 3u;

    hala_visualization_2d__copy_id(packet->acceptance_samples[0].sample_id, "vis2d_teaching_sample_case");
    packet->acceptance_samples[0].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    hala_visualization_2d__copy_name(packet->acceptance_samples[0].scenario, "two_d_scientific_plot_teaching_sample");
    hala_visualization_2d__copy_id(packet->acceptance_samples[0].workflow_id, "render_strategy_and_graphic_configuration");
    hala_visualization_2d__copy_id(packet->acceptance_samples[0].sample_builder_id, "teaching_sample");
    hala_visualization_2d__copy_asset(packet->acceptance_samples[0].asset_path, "visual_regression_gallery/vis2d_teaching_sample");
    hala_visualization_2d__copy_name(packet->acceptance_samples[0].render_strategy_id, "cpu_reference");
    packet->acceptance_samples[0].peak_render_time_ms = 12.0;
    packet->acceptance_samples[0].regression_pass_rate = 1.0;
    hala_visualization_2d__copy_id(packet->acceptance_samples[0].expected_diagnostic_tags[0], "runtime.error_model");
    hala_visualization_2d__copy_id(packet->acceptance_samples[0].expected_diagnostic_tags[1], "runtime.diagnostic_tags");
    hala_visualization_2d__copy_id(packet->acceptance_samples[0].expected_diagnostic_tags[2], "array.tensor_sparse_container");
    packet->acceptance_samples[0].expected_diagnostic_tag_count = 3u;
    packet->acceptance_samples[0].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    packet->acceptance_samples[0].public_example = true;
    hala_visualization_2d__copy_id(packet->acceptance_samples[1].sample_id, "vis3d_reproduction_slice_case");
    packet->acceptance_samples[1].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    hala_visualization_2d__copy_name(packet->acceptance_samples[1].scenario, "three_d_visualization_research_reproduction_experiment");
    hala_visualization_2d__copy_id(packet->acceptance_samples[1].workflow_id, "render_strategy_and_graphic_configuration");
    hala_visualization_2d__copy_id(packet->acceptance_samples[1].sample_builder_id, "reproduction_sample");
    hala_visualization_2d__copy_asset(packet->acceptance_samples[1].asset_path, "visual_regression_gallery/vis3d_reproduction_slice_report");
    hala_visualization_2d__copy_name(packet->acceptance_samples[1].render_strategy_id, "cpu_reference");
    packet->acceptance_samples[1].peak_render_time_ms = 18.0;
    packet->acceptance_samples[1].regression_pass_rate = 1.0;
    hala_visualization_2d__copy_id(packet->acceptance_samples[1].expected_diagnostic_tags[0], "runtime.error_model");
    hala_visualization_2d__copy_id(packet->acceptance_samples[1].expected_diagnostic_tags[1], "runtime.diagnostic_tags");
    hala_visualization_2d__copy_id(packet->acceptance_samples[1].expected_diagnostic_tags[2], "array.tensor_sparse_container");
    packet->acceptance_samples[1].expected_diagnostic_tag_count = 3u;
    packet->acceptance_samples[1].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    packet->acceptance_samples[1].public_example = true;
    hala_visualization_2d__copy_id(packet->acceptance_samples[2].sample_id, "vis2d_regression_gallery_case");
    packet->acceptance_samples[2].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    hala_visualization_2d__copy_name(packet->acceptance_samples[2].scenario, "visual_regression_and_sample_gallery");
    hala_visualization_2d__copy_id(packet->acceptance_samples[2].workflow_id, "data_ingress_and_view_asset_loading");
    hala_visualization_2d__copy_id(packet->acceptance_samples[2].sample_builder_id, "regression_gallery");
    hala_visualization_2d__copy_asset(packet->acceptance_samples[2].asset_path, "visual_regression_gallery/baseline_gallery");
    hala_visualization_2d__copy_name(packet->acceptance_samples[2].render_strategy_id, "cpu_reference");
    packet->acceptance_samples[2].peak_render_time_ms = 20.0;
    packet->acceptance_samples[2].regression_pass_rate = 1.0;
    hala_visualization_2d__copy_id(packet->acceptance_samples[2].expected_diagnostic_tags[0], "runtime.error_model");
    hala_visualization_2d__copy_id(packet->acceptance_samples[2].expected_diagnostic_tags[1], "runtime.diagnostic_tags");
    hala_visualization_2d__copy_id(packet->acceptance_samples[2].expected_diagnostic_tags[2], "array.tensor_sparse_container");
    packet->acceptance_samples[2].expected_diagnostic_tag_count = 3u;
    packet->acceptance_samples[2].commitment = HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION;
    packet->acceptance_samples[2].public_example = false;
    packet->acceptance_sample_count = 3u;

    hala_visualization_2d__copy_id(packet->template_assets[0].template_id, "vis2d_teaching_sample");
    hala_visualization_2d__copy_name(packet->template_assets[0].scenario, "two_d_scientific_plot_teaching_sample");
    hala_visualization_2d__copy_id(packet->template_assets[0].workflow_id, "render_strategy_and_graphic_configuration");
    hala_visualization_2d__copy_asset(packet->template_assets[0].asset_path, "visual_regression_gallery/vis2d_teaching_sample");
    packet->template_assets[0].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->template_assets[0].reference_profile, "matlab_graphics_workflow_reference");
    packet->template_assets[0].public_example = true;
    hala_visualization_2d__copy_id(packet->template_assets[1].template_id, "vis3d_reproduction_slice_report");
    hala_visualization_2d__copy_name(packet->template_assets[1].scenario, "three_d_visualization_research_reproduction_experiment");
    hala_visualization_2d__copy_id(packet->template_assets[1].workflow_id, "render_strategy_and_graphic_configuration");
    hala_visualization_2d__copy_asset(packet->template_assets[1].asset_path, "visual_regression_gallery/vis3d_reproduction_slice_report");
    packet->template_assets[1].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->template_assets[1].reference_profile, "vtk_visual_result_interpretation_threshold");
    packet->template_assets[1].public_example = true;
    hala_visualization_2d__copy_id(packet->template_assets[2].template_id, "visual_regression_baseline_gallery");
    hala_visualization_2d__copy_name(packet->template_assets[2].scenario, "visual_regression_and_sample_gallery");
    hala_visualization_2d__copy_id(packet->template_assets[2].workflow_id, "data_ingress_and_view_asset_loading");
    hala_visualization_2d__copy_asset(packet->template_assets[2].asset_path, "visual_regression_gallery/baseline_gallery");
    packet->template_assets[2].commitment = HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION;
    hala_visualization_2d__copy_name(packet->template_assets[2].reference_profile, "mathematica_notebook_visual_explanation_threshold");
    packet->template_assets[2].public_example = false;
    packet->template_asset_count = 3u;

    hala_visualization_2d__copy_id(packet->stage_deliverables[0].deliverable_id, "foundation_function_contracts");
    hala_visualization_2d__copy_text(packet->stage_deliverables[0].category, sizeof(packet->stage_deliverables[0].category), "function");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[0].asset_path, "visualization_2d_capability_commitments");
    packet->stage_deliverables[0].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[0].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[0].audience[0], "visualization_algorithm_engineer");
    hala_visualization_2d__copy_name(packet->stage_deliverables[0].audience[1], "visualization_application_researcher");
    packet->stage_deliverables[0].audience_count = 2u;
    hala_visualization_2d__copy_id(packet->stage_deliverables[1].deliverable_id, "foundation_performance_baseline");
    hala_visualization_2d__copy_text(packet->stage_deliverables[1].category, sizeof(packet->stage_deliverables[1].category), "performance");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[1].asset_path, "visualization_2d_performance_baseline");
    packet->stage_deliverables[1].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[1].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[1].audience[0], "visualization_algorithm_engineer");
    packet->stage_deliverables[1].audience_count = 1u;
    hala_visualization_2d__copy_id(packet->stage_deliverables[2].deliverable_id, "foundation_diagnostic_contracts");
    hala_visualization_2d__copy_text(packet->stage_deliverables[2].category, sizeof(packet->stage_deliverables[2].category), "diagnostics");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[2].asset_path, "visualization_2d_diagnostic_contracts");
    packet->stage_deliverables[2].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[2].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[2].audience[0], "visualization_algorithm_engineer");
    hala_visualization_2d__copy_name(packet->stage_deliverables[2].audience[1], "visualization_application_researcher");
    packet->stage_deliverables[2].audience_count = 2u;
    hala_visualization_2d__copy_id(packet->stage_deliverables[3].deliverable_id, "foundation_reference_documentation");
    hala_visualization_2d__copy_text(packet->stage_deliverables[3].category, sizeof(packet->stage_deliverables[3].category), "documentation");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[3].asset_path, "visualization_2d_relationship_contracts");
    packet->stage_deliverables[3].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[3].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[3].audience[0], "visualization_algorithm_engineer");
    hala_visualization_2d__copy_name(packet->stage_deliverables[3].audience[1], "visualization_application_researcher");
    packet->stage_deliverables[3].audience_count = 2u;
    hala_visualization_2d__copy_id(packet->stage_deliverables[4].deliverable_id, "foundation_backflow_contract");
    hala_visualization_2d__copy_text(packet->stage_deliverables[4].category, sizeof(packet->stage_deliverables[4].category), "documentation");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[4].asset_path, "visualization_2d_backflow_contract");
    packet->stage_deliverables[4].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[4].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[4].audience[0], "visualization_algorithm_engineer");
    hala_visualization_2d__copy_name(packet->stage_deliverables[4].audience[1], "visualization_application_researcher");
    packet->stage_deliverables[4].audience_count = 2u;
    hala_visualization_2d__copy_id(packet->stage_deliverables[5].deliverable_id, "foundation_template_assets");
    hala_visualization_2d__copy_text(packet->stage_deliverables[5].category, sizeof(packet->stage_deliverables[5].category), "templates");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[5].asset_path, "visualization_2d_workspace_templates");
    packet->stage_deliverables[5].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[5].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[5].audience[0], "visualization_algorithm_engineer");
    hala_visualization_2d__copy_name(packet->stage_deliverables[5].audience[1], "visualization_application_researcher");
    packet->stage_deliverables[5].audience_count = 2u;
    hala_visualization_2d__copy_id(packet->stage_deliverables[6].deliverable_id, "foundation_public_samples");
    hala_visualization_2d__copy_text(packet->stage_deliverables[6].category, sizeof(packet->stage_deliverables[6].category), "public_samples");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[6].asset_path, "visualization_2d_acceptance_samples");
    packet->stage_deliverables[6].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[6].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[6].audience[0], "visualization_algorithm_engineer");
    hala_visualization_2d__copy_name(packet->stage_deliverables[6].audience[1], "visualization_application_researcher");
    packet->stage_deliverables[6].audience_count = 2u;
    hala_visualization_2d__copy_id(packet->stage_deliverables[7].deliverable_id, "foundation_workspace_entry");
    hala_visualization_2d__copy_text(packet->stage_deliverables[7].category, sizeof(packet->stage_deliverables[7].category), "integration");
    hala_visualization_2d__copy_asset(packet->stage_deliverables[7].asset_path, "workspace_entry.visualization_2d_foundation");
    packet->stage_deliverables[7].stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    packet->stage_deliverables[7].commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    hala_visualization_2d__copy_name(packet->stage_deliverables[7].audience[0], "visualization_algorithm_engineer");
    hala_visualization_2d__copy_name(packet->stage_deliverables[7].audience[1], "visualization_application_researcher");
    packet->stage_deliverables[7].audience_count = 2u;
    packet->stage_deliverable_count = 8u;

    packet->external_bridge_count = 0u;

    hala_visualization_2d__copy_id(packet->bridge_plan.bridge_id, "vis2d_native_preview_exit_archive");
    hala_visualization_2d__copy_name(packet->bridge_plan.active_bridge, "native_workspace_preview_surface");
    hala_visualization_2d__copy_name(packet->bridge_plan.scope[0], "native_archive_and_preview_surface");
    packet->bridge_plan.scope_count = 1u;
    packet->bridge_plan.replacement_stage = HALA_VISUALIZATION_2D_STAGE_FIRST_USABLE_CAPABILITY;
    hala_visualization_2d__copy_text(packet->bridge_plan.exit_conditions[0], HALA_VISUALIZATION_2D_TEXT_CAPACITY, "formal_asset_archive_writer_covers_chart_axis_style_description_package");
    hala_visualization_2d__copy_text(packet->bridge_plan.exit_conditions[1], HALA_VISUALIZATION_2D_TEXT_CAPACITY, "native_svg_preview_covers_public_samples_and_regression_gallery");
    hala_visualization_2d__copy_text(packet->bridge_plan.exit_conditions[2], HALA_VISUALIZATION_2D_TEXT_CAPACITY, "workspace_preview_surface_replaces_optional_matplotlib_bridge");
    packet->bridge_plan.exit_condition_count = 3u;
    packet->bridge_plan.commitment = HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION;

    hala_visualization_2d__set_default_asset_paths(packet->asset_paths);
    packet->asset_path_count = HALA_VISUALIZATION_2D_MAX_ASSET_PATHS;
    hala_visualization_2d__set_default_runtime_alignment(packet->runtime_alignment);
    packet->runtime_alignment_count = HALA_VISUALIZATION_2D_MAX_RUNTIME_ALIGNMENT;
    hala_visualization_2d__set_default_shared_foundation_alignment(packet->shared_foundation_alignment);
    packet->shared_foundation_alignment_count = HALA_VISUALIZATION_2D_MAX_SHARED_FOUNDATION_ALIGNMENT;
    hala_visualization_2d__set_default_targets(packet->integration_targets);
    packet->integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    hala_visualization_2d__set_default_references(packet->reference_profiles);
    packet->reference_profile_count = HALA_VISUALIZATION_2D_MAX_REFERENCE_PROFILES;
    hala_visualization_2d__set_default_hardware_lanes(packet->hardware_evaluation_lanes);
    packet->hardware_evaluation_lane_count = HALA_VISUALIZATION_2D_MAX_EXTERNAL_BRIDGES;
    hala_visualization_2d__set_default_backflow_targets(packet->foundation_backflow_targets);
    packet->foundation_backflow_target_count = HALA_VISUALIZATION_2D_MAX_BACKFLOW_TARGETS;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_packet_validate(
    const hala_visualization_2d_foundation_packet_t* packet)
{
    uint32_t i;

    HALA_CHECK_PTR(packet);
    if (packet->packet[0] == '\0' ||
        packet->version_tag[0] == '\0' ||
        packet->public_capability_count == 0u ||
        packet->internal_validation_capability_count == 0u ||
        packet->formal_object_count == 0u ||
        packet->formal_asset_pack_count == 0u ||
        packet->workflow_count == 0u ||
        packet->acceptance_gate_count == 0u ||
        packet->acceptance_sample_count == 0u ||
        packet->template_asset_count == 0u ||
        packet->stage_deliverable_count == 0u ||
        packet->runtime_alignment_count == 0u ||
        packet->shared_foundation_alignment_count == 0u ||
        packet->integration_target_count == 0u ||
        packet->reference_profile_count == 0u ||
        packet->hardware_evaluation_lane_count == 0u ||
        packet->foundation_backflow_target_count == 0u) {
        return HALA_ERR_STATE;
    }

    if (!hala_visualization_2d__name_list_contains(
            packet->public_capabilities,
            packet->public_capability_count,
            "formal_chart_object") ||
        !hala_visualization_2d__name_list_contains(
            packet->public_capabilities,
            packet->public_capability_count,
            "visual_regression_gallery_entry")) {
        return HALA_ERR_STATE;
    }

    if (!hala_visualization_2d__name_list_contains(
            packet->internal_validation_capabilities,
            packet->internal_validation_capability_count,
            "external_bridge_exit_plan") ||
        !hala_visualization_2d__name_list_contains(
            packet->runtime_alignment,
            packet->runtime_alignment_count,
            "runtime.error_model") ||
        !hala_visualization_2d__name_list_contains(
            packet->runtime_alignment,
            packet->runtime_alignment_count,
            "runtime.diagnostic_tags") ||
        !hala_visualization_2d__id_list_contains(
            packet->integration_targets,
            packet->integration_target_count,
            "desktop_shell.workspace") ||
        !hala_visualization_2d__id_list_contains(
            packet->integration_targets,
            packet->integration_target_count,
            "task_scheduler") ||
        !hala_visualization_2d__id_list_contains(
            packet->integration_targets,
            packet->integration_target_count,
            "project_space") ||
        !hala_visualization_2d__asset_list_contains(
            packet->foundation_backflow_targets,
            packet->foundation_backflow_target_count,
            "document_02/shared_visualization_object_contracts/visualization_2d_formal_object_bundle") ||
        !hala_visualization_2d__asset_list_contains(
            packet->foundation_backflow_targets,
            packet->foundation_backflow_target_count,
            "document_02/unified_runtime_and_error_model/visualization_2d_diagnostic_tags") ||
        !hala_visualization_2d__asset_list_contains(
            packet->foundation_backflow_targets,
            packet->foundation_backflow_target_count,
            "document_02/shared_workflow_templates/visualization_2d_teaching_and_reproduction_templates")) {
        return HALA_ERR_STATE;
    }

    for (i = 0u; i < packet->formal_object_count; ++i) {
        const hala_visualization_2d_formal_object_t* object = &packet->formal_objects[i];
        if (object->object_id[0] == '\0' ||
            object->display_name[0] == '\0' ||
            object->asset_path[0] == '\0' ||
            object->required_workflow_count == 0u ||
            object->integration_target_count == 0u) {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < packet->formal_asset_pack_count; ++i) {
        const hala_visualization_2d_formal_asset_pack_t* pack = &packet->formal_asset_packs[i];
        if (pack->pack_id[0] == '\0' ||
            pack->asset_path[0] == '\0' ||
            pack->contained_asset_count == 0u ||
            pack->reuse_workflow_count == 0u) {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < packet->workflow_count; ++i) {
        const hala_visualization_2d_workflow_contract_t* workflow = &packet->workflows[i];
        if (workflow->workflow_id[0] == '\0' ||
            workflow->display_name[0] == '\0' ||
            workflow->required_object_count == 0u ||
            workflow->output_count == 0u ||
            workflow->reference_profile[0] == '\0') {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < packet->acceptance_gate_count; ++i) {
        const hala_visualization_2d_acceptance_gate_t* gate = &packet->acceptance_gates[i];
        if (gate->gate_id[0] == '\0' ||
            gate->metric_id[0] == '\0' ||
            gate->comparator[0] == '\0' ||
            gate->unit[0] == '\0' ||
            gate->evidence_asset_count == 0u) {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        if (sample->sample_id[0] == '\0' ||
            sample->scenario[0] == '\0' ||
            sample->workflow_id[0] == '\0' ||
            sample->sample_builder_id[0] == '\0' ||
            sample->asset_path[0] == '\0' ||
            sample->render_strategy_id[0] == '\0' ||
            sample->expected_diagnostic_tag_count == 0u ||
            hala_visualization_2d__find_workflow_contract(packet, sample->workflow_id) == NULL) {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < packet->template_asset_count; ++i) {
        const hala_visualization_2d_template_asset_t* asset = &packet->template_assets[i];
        if (asset->template_id[0] == '\0' ||
            asset->scenario[0] == '\0' ||
            asset->workflow_id[0] == '\0' ||
            asset->asset_path[0] == '\0' ||
            asset->reference_profile[0] == '\0' ||
            hala_visualization_2d__find_workflow_contract(packet, asset->workflow_id) == NULL) {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < packet->stage_deliverable_count; ++i) {
        const hala_visualization_2d_stage_deliverable_t* deliverable = &packet->stage_deliverables[i];
        if (deliverable->deliverable_id[0] == '\0' ||
            deliverable->category[0] == '\0' ||
            deliverable->asset_path[0] == '\0' ||
            deliverable->audience_count == 0u) {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < packet->external_bridge_count; ++i) {
        const hala_visualization_2d_external_bridge_t* bridge = &packet->external_bridges[i];
        if (bridge->bridge_id[0] == '\0' ||
            bridge->upstream[0] == '\0' ||
            bridge->scope[0] == '\0' ||
            bridge->replacement_plan[0] == '\0' ||
            bridge->exit_condition[0] == '\0') {
            return HALA_ERR_STATE;
        }
    }

    if (packet->bridge_plan.bridge_id[0] == '\0' ||
        packet->bridge_plan.active_bridge[0] == '\0' ||
        packet->bridge_plan.scope_count == 0u ||
        packet->bridge_plan.exit_condition_count == 0u) {
        return HALA_ERR_STATE;
    }

    for (i = 0u; i < packet->foundation_backflow_target_count; ++i) {
        if (packet->foundation_backflow_targets[i][0] == '\0') {
            return HALA_ERR_STATE;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_workspace_entry_init(
    hala_visualization_2d_workspace_entry_t* workspace_entry,
    bool                                     public_only)
{
    HALA_CHECK_PTR(workspace_entry);
    if (hala_visualization_2d__foundation_packet_view_internal() == NULL) {
        return HALA_ERR_STATE;
    }

    memset(workspace_entry, 0, sizeof(*workspace_entry));
    hala_visualization_2d__copy_id(workspace_entry->entry_id, HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID);
    hala_visualization_2d__copy_name(workspace_entry->version_tag, HALA_VISUALIZATION_2D_VERSION_TAG);
    workspace_entry->current_commitment = HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE;
    workspace_entry->delivery_stage = HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN;
    hala_visualization_2d__set_default_targets(workspace_entry->integration_targets);
    workspace_entry->integration_target_count = HALA_VISUALIZATION_2D_MAX_INTEGRATION_TARGETS;
    workspace_entry->workflow_bundle_asset_count = hala_visualization_2d__set_workspace_sample_assets(
        workspace_entry->workflow_bundle_assets,
        workspace_entry->sample_pack_assets,
        public_only);
    workspace_entry->sample_pack_asset_count = workspace_entry->workflow_bundle_asset_count;
    hala_visualization_2d__set_public_sample_ids(
        workspace_entry->public_sample_ids,
        &workspace_entry->public_sample_id_count);
    hala_visualization_2d__set_governance_assets(workspace_entry->governance_assets);
    workspace_entry->governance_asset_count = 7u;
    hala_visualization_2d__copy_asset(workspace_entry->asset_manifest_asset, "asset_manifest.json");
    hala_visualization_2d__copy_asset(workspace_entry->workspace_record_asset, "workspace_records.json");
    hala_visualization_2d__copy_asset(workspace_entry->foundation_packet_asset, "foundation_packet.json");
    hala_visualization_2d__copy_asset(workspace_entry->foundation_manifest_asset, "foundation_manifest.json");
    hala_visualization_2d__copy_asset(
        workspace_entry->workspace_template_asset,
        "assets/visualization_2d_workspace_templates.json");
    hala_visualization_2d__init_preview_surface_contract(&workspace_entry->preview_surface);
    hala_visualization_2d__init_whole_machine_commitment(&workspace_entry->whole_machine_commitment);
    hala_visualization_2d__init_whole_machine_routes(
        workspace_entry->whole_machine_routes,
        &workspace_entry->whole_machine_route_count);
    workspace_entry->status = HALA_OK;
    workspace_entry->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return hala_visualization_2d_workspace_entry_validate(workspace_entry);
}

HALA_EXPORT hala_status_t hala_visualization_2d_workspace_entry_validate(
    const hala_visualization_2d_workspace_entry_t* workspace_entry)
{
    uint32_t i;

    HALA_CHECK_PTR(workspace_entry);
    if (workspace_entry->entry_id[0] == '\0' ||
        workspace_entry->version_tag[0] == '\0' ||
        workspace_entry->integration_target_count == 0u ||
        workspace_entry->workflow_bundle_asset_count == 0u ||
        workspace_entry->sample_pack_asset_count == 0u ||
        workspace_entry->public_sample_id_count == 0u ||
        workspace_entry->governance_asset_count == 0u ||
        workspace_entry->whole_machine_route_count == 0u ||
        workspace_entry->asset_manifest_asset[0] == '\0' ||
        workspace_entry->workspace_record_asset[0] == '\0' ||
        workspace_entry->foundation_packet_asset[0] == '\0' ||
        workspace_entry->foundation_manifest_asset[0] == '\0' ||
        workspace_entry->workspace_template_asset[0] == '\0') {
        return HALA_ERR_STATE;
    }

    if (!hala_visualization_2d__id_list_contains(
            workspace_entry->integration_targets,
            workspace_entry->integration_target_count,
            "desktop_shell.workspace") ||
        !hala_visualization_2d__id_list_contains(
            workspace_entry->integration_targets,
            workspace_entry->integration_target_count,
            "task_scheduler") ||
        !hala_visualization_2d__id_list_contains(
            workspace_entry->integration_targets,
            workspace_entry->integration_target_count,
            "project_space")) {
        return HALA_ERR_STATE;
    }

    if (workspace_entry->preview_surface.surface_id[0] == '\0' ||
        workspace_entry->preview_surface.asset_path[0] == '\0' ||
        workspace_entry->preview_surface.bridge_exit_condition_count == 0u ||
        workspace_entry->preview_surface.required_contract_asset_count == 0u) {
        return HALA_ERR_STATE;
    }

    if (workspace_entry->whole_machine_commitment.entry_id[0] == '\0' ||
        workspace_entry->whole_machine_commitment.integration_target_count == 0u ||
        workspace_entry->whole_machine_commitment.evidence_asset_count == 0u) {
        return HALA_ERR_STATE;
    }

    for (i = 0u; i < workspace_entry->governance_asset_count; ++i) {
        if (workspace_entry->governance_assets[i].key[0] == '\0' ||
            workspace_entry->governance_assets[i].value[0] == '\0') {
            return HALA_ERR_STATE;
        }
    }

    for (i = 0u; i < workspace_entry->whole_machine_route_count; ++i) {
        const hala_visualization_2d_whole_machine_route_t* route = &workspace_entry->whole_machine_routes[i];
        if (route->entry_id[0] == '\0' ||
            route->accepted_record_kind_count == 0u ||
            route->required_asset_count == 0u ||
            route->required_contract_asset_count == 0u) {
            return HALA_ERR_STATE;
        }
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_readiness_init(
    hala_visualization_2d_foundation_readiness_t* readiness)
{
    static const char* s_gate_ids[] = {
        "public_capability_commitments_frozen",
        "internal_validation_split_frozen",
        "formal_object_semantics_frozen",
        "workflow_coverage_frozen",
        "stage_deliverables_complete",
        "acceptance_samples_frozen",
        "public_sample_routing_frozen",
        "whole_machine_routes_frozen",
        "foundation_backflow_targets_frozen",
        "shared_reuse_points_frozen",
        "bridge_exit_plans_frozen",
        "shared_foundation_alignment_frozen",
        "reference_profiles_frozen",
        "public_acceptance_gates_passed",
        "acceptance_gates_passed"
    };
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    const hala_visualization_2d_workspace_entry_t* workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    const char* expected_deliverable_categories[7] = {
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
        "integration"
    };
    const char* expected_route_ids[3] = {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space"
    };
    uint32_t public_capability_complete = 0u;
    uint32_t internal_validation_complete = 0u;
    uint32_t formal_object_complete = 0u;
    uint32_t workflow_complete = 0u;
    uint32_t deliverable_category_complete = 0u;
    uint32_t acceptance_sample_complete = 0u;
    uint32_t public_sample_complete = 0u;
    uint32_t whole_machine_route_complete = 0u;
    uint32_t backflow_complete = 0u;
    uint32_t bridge_complete = 0u;
    uint32_t shared_alignment_complete = 0u;
    uint32_t reference_complete = 0u;
    uint32_t acceptance_pass_complete = 0u;
    uint32_t public_acceptance_pass_complete = 0u;
    uint32_t i;

    HALA_CHECK_PTR(readiness);
    HALA_CHECK_ARG(packet != NULL);
    HALA_CHECK_ARG(workspace_entry != NULL);

    memset(readiness, 0, sizeof(*readiness));
    hala_visualization_2d__copy_text(readiness->packet, sizeof(readiness->packet), packet->packet);
    readiness->current_stage = packet->stage;
    readiness->promotion_target = packet->bridge_plan.replacement_stage;
    readiness->public_capability_count = packet->public_capability_count;
    readiness->internal_validation_capability_count = packet->internal_validation_capability_count;
    readiness->formal_object_count = packet->formal_object_count;
    readiness->workflow_count = packet->workflow_count;
    readiness->stage_deliverable_count = packet->stage_deliverable_count;
    readiness->acceptance_sample_count = packet->acceptance_sample_count;
    readiness->public_sample_count = hala_visualization_2d_public_sample_id_count();
    readiness->whole_machine_route_count = workspace_entry->whole_machine_route_count;
    readiness->foundation_backflow_target_count = packet->foundation_backflow_target_count;
    readiness->shared_reuse_point_count = packet->foundation_backflow_target_count;

    for (i = 0u; i < packet->public_capability_count; ++i) {
        if (packet->public_capabilities[i][0] != '\0') {
            public_capability_complete += 1u;
        }
    }
    for (i = 0u; i < packet->internal_validation_capability_count; ++i) {
        if (packet->internal_validation_capabilities[i][0] != '\0') {
            internal_validation_complete += 1u;
        }
    }
    for (i = 0u; i < packet->formal_object_count; ++i) {
        const hala_visualization_2d_formal_object_t* object = &packet->formal_objects[i];
        if (object->object_id[0] != '\0' &&
            object->asset_path[0] != '\0' &&
            object->required_workflow_count > 0u &&
            object->integration_target_count > 0u) {
            formal_object_complete += 1u;
        }
    }
    for (i = 0u; i < packet->workflow_count; ++i) {
        const hala_visualization_2d_workflow_contract_t* workflow = &packet->workflows[i];
        if (workflow->workflow_id[0] != '\0' &&
            workflow->reference_profile[0] != '\0' &&
            workflow->required_object_count > 0u &&
            workflow->output_count > 0u) {
            workflow_complete += 1u;
        }
    }
    for (i = 0u; i < 7u; ++i) {
        uint32_t j;
        for (j = 0u; j < packet->stage_deliverable_count; ++j) {
            if (hala_visualization_2d__streq(
                    packet->stage_deliverables[j].category,
                    expected_deliverable_categories[i])) {
                deliverable_category_complete += 1u;
                break;
            }
        }
    }
    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        if (sample->sample_id[0] != '\0' &&
            sample->workflow_id[0] != '\0' &&
            sample->render_strategy_id[0] != '\0' &&
            sample->expected_diagnostic_tag_count > 0u &&
            hala_visualization_2d__find_workflow_contract(packet, sample->workflow_id) != NULL) {
            acceptance_sample_complete += 1u;
        }
        if (sample->public_example &&
            hala_visualization_2d_public_sample_id_count() > 0u &&
            hala_visualization_2d_public_sample_id_get(0u) != NULL) {
            uint32_t public_index;
            for (public_index = 0u; public_index < hala_visualization_2d_public_sample_id_count(); ++public_index) {
                if (hala_visualization_2d__streq(sample->sample_id, hala_visualization_2d_public_sample_id_get(public_index))) {
                    public_sample_complete += 1u;
                    break;
                }
            }
        }
        if (sample->regression_pass_rate >= 1.0 &&
            sample->peak_render_time_ms <= 33.0 &&
            sample->expected_diagnostic_tag_count > 0u) {
            acceptance_pass_complete += 1u;
            if (sample->public_example) {
                public_acceptance_pass_complete += 1u;
            }
        }
    }
    for (i = 0u; i < 3u; ++i) {
        uint32_t j;
        for (j = 0u; j < workspace_entry->whole_machine_route_count; ++j) {
            if (hala_visualization_2d__streq(
                    workspace_entry->whole_machine_routes[j].entry_id,
                    expected_route_ids[i])) {
                whole_machine_route_complete += 1u;
                break;
            }
        }
    }
    for (i = 0u; i < packet->foundation_backflow_target_count; ++i) {
        if (packet->foundation_backflow_targets[i][0] != '\0') {
            backflow_complete += 1u;
        }
    }
    for (i = 0u; i < packet->external_bridge_count; ++i) {
        const hala_visualization_2d_external_bridge_t* bridge = &packet->external_bridges[i];
        if (bridge->scope[0] != '\0' &&
            bridge->replacement_plan[0] != '\0' &&
            bridge->exit_condition[0] != '\0') {
            bridge_complete += 1u;
        }
    }
    if (packet->bridge_plan.active_bridge[0] != '\0' &&
        packet->bridge_plan.scope_count > 0u &&
        packet->bridge_plan.exit_condition_count > 0u) {
        bridge_complete += 1u;
    }
    for (i = 0u; i < packet->shared_foundation_alignment_count; ++i) {
        if (packet->shared_foundation_alignment[i].key[0] != '\0' &&
            packet->shared_foundation_alignment[i].value[0] != '\0') {
            shared_alignment_complete += 1u;
        }
    }
    for (i = 0u; i < packet->reference_profile_count; ++i) {
        if (packet->reference_profiles[i][0] != '\0') {
            reference_complete += 1u;
        }
    }

    readiness->public_capability_coverage_ratio = hala_visualization_2d__coverage_ratio(
        public_capability_complete,
        packet->public_capability_count);
    readiness->internal_validation_coverage_ratio = hala_visualization_2d__coverage_ratio(
        internal_validation_complete,
        packet->internal_validation_capability_count);
    readiness->formal_object_coverage_ratio = hala_visualization_2d__coverage_ratio(
        formal_object_complete,
        packet->formal_object_count);
    readiness->workflow_coverage_ratio = hala_visualization_2d__coverage_ratio(
        workflow_complete,
        packet->workflow_count);
    readiness->stage_deliverable_coverage_ratio = hala_visualization_2d__coverage_ratio(
        deliverable_category_complete,
        7u);
    readiness->acceptance_sample_coverage_ratio = hala_visualization_2d__coverage_ratio(
        acceptance_sample_complete,
        packet->acceptance_sample_count);
    readiness->public_sample_coverage_ratio = hala_visualization_2d__coverage_ratio(
        public_sample_complete,
        readiness->public_sample_count);
    readiness->whole_machine_route_coverage_ratio = hala_visualization_2d__coverage_ratio(
        whole_machine_route_complete,
        3u);
    readiness->foundation_backflow_target_coverage_ratio = hala_visualization_2d__coverage_ratio(
        backflow_complete,
        packet->foundation_backflow_target_count);
    readiness->shared_reuse_point_coverage_ratio = readiness->foundation_backflow_target_coverage_ratio;
    readiness->bridge_exit_coverage_ratio = hala_visualization_2d__coverage_ratio(
        bridge_complete,
        packet->external_bridge_count + 1u);
    readiness->shared_foundation_alignment_ratio = hala_visualization_2d__coverage_ratio(
        shared_alignment_complete,
        packet->shared_foundation_alignment_count);
    readiness->reference_profile_coverage_ratio = hala_visualization_2d__coverage_ratio(
        reference_complete,
        packet->reference_profile_count);
    readiness->public_acceptance_pass_ratio = hala_visualization_2d__coverage_ratio(
        public_acceptance_pass_complete,
        readiness->public_sample_count);
    readiness->acceptance_pass_ratio = hala_visualization_2d__coverage_ratio(
        acceptance_pass_complete,
        packet->acceptance_sample_count);

    for (i = 0u; i < (uint32_t)(sizeof(s_gate_ids) / sizeof(s_gate_ids[0])); ++i) {
        bool passed = false;
        switch (i) {
            case 0u: passed = readiness->public_capability_coverage_ratio >= 1.0; break;
            case 1u: passed = readiness->internal_validation_coverage_ratio >= 1.0; break;
            case 2u: passed = readiness->formal_object_coverage_ratio >= 1.0; break;
            case 3u: passed = readiness->workflow_coverage_ratio >= 1.0; break;
            case 4u: passed = readiness->stage_deliverable_coverage_ratio >= 1.0; break;
            case 5u: passed = readiness->acceptance_sample_coverage_ratio >= 1.0; break;
            case 6u: passed = readiness->public_sample_coverage_ratio >= 1.0; break;
            case 7u: passed = readiness->whole_machine_route_coverage_ratio >= 1.0; break;
            case 8u: passed = readiness->foundation_backflow_target_coverage_ratio >= 1.0; break;
            case 9u: passed = readiness->shared_reuse_point_coverage_ratio >= 1.0; break;
            case 10u: passed = readiness->bridge_exit_coverage_ratio >= 1.0; break;
            case 11u: passed = readiness->shared_foundation_alignment_ratio >= 1.0; break;
            case 12u: passed = readiness->reference_profile_coverage_ratio >= 1.0; break;
            case 13u: passed = readiness->public_acceptance_pass_ratio >= 1.0; break;
            case 14u: passed = readiness->acceptance_pass_ratio >= 1.0; break;
            default: break;
        }
        hala_visualization_2d__copy_id(readiness->gate_ids[i], s_gate_ids[i]);
        readiness->gate_passed[i] = passed;
        readiness->gate_status_count += 1u;
        if (!passed && readiness->blocking_item_count < HALA_VISUALIZATION_2D_MAX_READINESS_GATES) {
            hala_visualization_2d__copy_id(
                readiness->blocking_items[readiness->blocking_item_count],
                s_gate_ids[i]);
            readiness->blocking_item_count += 1u;
        }
    }

    readiness->promotion_ready = (readiness->blocking_item_count == 0u);
    hala_visualization_2d__copy_asset(
        readiness->asset_path,
        "foundation_readiness/visualization_2d_foundation_readiness");
    readiness->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return hala_visualization_2d_foundation_readiness_validate(readiness);
}

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_readiness_validate(
    const hala_visualization_2d_foundation_readiness_t* readiness)
{
    HALA_CHECK_PTR(readiness);
    if (readiness->packet[0] == '\0' ||
        readiness->gate_status_count == 0u ||
        readiness->asset_path[0] == '\0' ||
        readiness->public_capability_count == 0u ||
        readiness->formal_object_count == 0u ||
        readiness->workflow_count == 0u ||
        readiness->acceptance_sample_count == 0u ||
        readiness->whole_machine_route_count == 0u ||
        readiness->foundation_backflow_target_count == 0u) {
        return HALA_ERR_STATE;
    }
    if (readiness->promotion_ready && readiness->blocking_item_count != 0u) {
        return HALA_ERR_STATE;
    }
    if (!readiness->promotion_ready && readiness->blocking_item_count == 0u) {
        return HALA_ERR_STATE;
    }
    return HALA_OK;
}

static const hala_visualization_2d_workspace_entry_t* hala_visualization_2d__workspace_entry_view_internal(void)
{
    if (!s_hala_visualization_2d_workspace_entry_ready) {
        hala_status_t status = hala_visualization_2d_workspace_entry_init(&s_hala_visualization_2d_workspace_entry, false);
        if (status != HALA_OK) {
            return NULL;
        }
        s_hala_visualization_2d_workspace_entry_ready = true;
    }
    return &s_hala_visualization_2d_workspace_entry;
}

HALA_EXPORT hala_status_t hala_visualization_2d_first_usable_readiness_init(
    hala_visualization_2d_first_usable_readiness_t* readiness)
{
    static const char* s_required_deliverable_categories[] = {
        "function",
        "performance",
        "diagnostics",
        "documentation",
        "templates",
        "public_samples",
        "integration"
    };
    const hala_visualization_2d_foundation_packet_t* packet;
    const hala_visualization_2d_foundation_readiness_t* foundation_readiness;
    uint32_t i;

    HALA_CHECK_PTR(readiness);
    memset(readiness, 0, sizeof(*readiness));

    packet = hala_visualization_2d__foundation_packet_view_internal();
    foundation_readiness = hala_visualization_2d__foundation_readiness_view_internal();
    HALA_CHECK_ARG(packet != NULL);
    HALA_CHECK_ARG(foundation_readiness != NULL);

    hala_visualization_2d__copy_text(readiness->packet, sizeof(readiness->packet), packet->packet);
    readiness->current_stage = packet->stage;
    readiness->target_stage = packet->bridge_plan.replacement_stage;
    for (i = 0u; i < HALA_VISUALIZATION_2D_MAX_PHASE_PROGRESSION_STEPS; ++i) {
        if (s_hala_visualization_2d_phase_progression[i].stage == readiness->target_stage) {
            hala_visualization_2d__copy_text(
                readiness->target_stage_focus,
                sizeof(readiness->target_stage_focus),
                s_hala_visualization_2d_phase_progression[i].focus);
            break;
        }
    }
    readiness->foundation_ready = foundation_readiness->promotion_ready;
    readiness->acceptance_all_passed = foundation_readiness->acceptance_pass_ratio >= 1.0;
    readiness->public_capability_count = packet->public_capability_count;
    readiness->internal_validation_capability_count = packet->internal_validation_capability_count;
    readiness->deliverable_count = packet->stage_deliverable_count;
    readiness->external_bridge_count = packet->external_bridge_count;
    readiness->whole_machine_route_count = hala_visualization_2d_whole_machine_route_count();
    readiness->integration_target_count = packet->integration_target_count;
    readiness->reference_profile_count = packet->reference_profile_count;
    readiness->hardware_evaluation_lane_count = packet->hardware_evaluation_lane_count;

    for (i = 0u; i < packet->internal_validation_capability_count; ++i) {
        if (hala_visualization_2d__streq(
                packet->internal_validation_capabilities[i],
                "external_bridge_exit_plan")) {
            hala_visualization_2d__copy_name(
                readiness->pending_promotion_capability_ids[readiness->pending_promotion_capability_count],
                packet->internal_validation_capabilities[i]);
            readiness->pending_promotion_capability_count += 1u;
        }
    }

    for (i = 0u; i < packet->external_bridge_count; ++i) {
        if (packet->external_bridges[i].bridge_id[0] != '\0') {
            hala_visualization_2d__copy_id(
                readiness->blocking_bridge_ids[readiness->blocking_bridge_count],
                packet->external_bridges[i].bridge_id);
            readiness->blocking_bridge_count += 1u;
        }
    }

    for (i = 0u; i < (uint32_t)(sizeof(s_required_deliverable_categories) / sizeof(s_required_deliverable_categories[0])); ++i) {
        uint32_t j;
        bool found = false;
        for (j = 0u; j < packet->stage_deliverable_count; ++j) {
            if (hala_visualization_2d__streq(packet->stage_deliverables[j].category, s_required_deliverable_categories[i])) {
                found = true;
                break;
            }
        }
        if (!found) {
            hala_visualization_2d__copy_name(
                readiness->missing_delivery_categories[readiness->missing_delivery_category_count],
                s_required_deliverable_categories[i]);
            readiness->missing_delivery_category_count += 1u;
        }
    }

    if (!readiness->foundation_ready) {
        hala_visualization_2d__copy_id(
            readiness->blocking_reasons[readiness->blocking_reason_count],
            "foundation_readiness");
        readiness->blocking_reason_count += 1u;
    }
    if (!readiness->acceptance_all_passed) {
        hala_visualization_2d__copy_id(
            readiness->blocking_reasons[readiness->blocking_reason_count],
            "acceptance_evidence");
        readiness->blocking_reason_count += 1u;
    }
    if (readiness->pending_promotion_capability_count == 0u) {
        hala_visualization_2d__copy_id(
            readiness->blocking_reasons[readiness->blocking_reason_count],
            "promotion_candidates");
        readiness->blocking_reason_count += 1u;
    }
    if (readiness->missing_delivery_category_count != 0u) {
        hala_visualization_2d__copy_id(
            readiness->blocking_reasons[readiness->blocking_reason_count],
            "delivery_categories");
        readiness->blocking_reason_count += 1u;
    }
    if (readiness->blocking_bridge_count != 0u) {
        hala_visualization_2d__copy_id(
            readiness->blocking_reasons[readiness->blocking_reason_count],
            "external_bridges");
        readiness->blocking_reason_count += 1u;
    }

    hala_visualization_2d__copy_name(
        readiness->status,
        (readiness->blocking_reason_count == 0u) ? "ready" : "blocked");
    hala_visualization_2d__copy_asset(
        readiness->asset_path,
        "first_usable_readiness/visualization_2d_first_usable_readiness_report");
    readiness->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    return hala_visualization_2d_first_usable_readiness_validate(readiness);
}

HALA_EXPORT hala_status_t hala_visualization_2d_first_usable_readiness_validate(
    const hala_visualization_2d_first_usable_readiness_t* readiness)
{
    HALA_CHECK_PTR(readiness);
    if (readiness->packet[0] == '\0' ||
        readiness->target_stage_focus[0] == '\0' ||
        readiness->status[0] == '\0' ||
        readiness->asset_path[0] == '\0' ||
        readiness->public_capability_count == 0u ||
        readiness->deliverable_count == 0u ||
        readiness->integration_target_count == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d__streq(readiness->status, "ready") &&
        (readiness->blocking_reason_count != 0u || readiness->blocking_bridge_count != 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_visualization_2d__streq(readiness->status, "blocked") &&
        readiness->blocking_reason_count == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_asset_validation_summary_init(
    hala_visualization_2d_foundation_asset_validation_summary_t* summary)
{
    static const hala_visualization_2d_gate_dimension_t s_expected_gate_dimensions[] = {
        HALA_VISUALIZATION_2D_GATE_FUNCTIONAL_COMPLETENESS,
        HALA_VISUALIZATION_2D_GATE_NUMERICAL_STABILITY,
        HALA_VISUALIZATION_2D_GATE_PERFORMANCE_CEILING
    };
    const hala_visualization_2d_foundation_packet_t* packet;
    const hala_visualization_2d_workspace_entry_t* workspace_entry;
    bool acceptance_dimensions_match = true;
    bool desktop_preview_asset_matches = false;
    uint32_t i;

    HALA_CHECK_PTR(summary);
    memset(summary, 0, sizeof(*summary));

    packet = hala_visualization_2d__foundation_packet_view_internal();
    HALA_CHECK_ARG(packet != NULL);
    workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    HALA_CHECK_ARG(workspace_entry != NULL);
    HALA_CHECK(hala_visualization_2d__asset_manifest_prepare());

    hala_visualization_2d__copy_name(summary->version_tag, packet->version_tag);
    summary->stage = packet->stage;
    summary->asset_count = hala_visualization_2d_asset_count();
    summary->manifest_asset_count = summary->asset_count;

    for (i = 0u; i < packet->public_capability_count; ++i) {
        hala_visualization_2d__copy_name(
            summary->public_capability_ids[summary->public_capability_count],
            packet->public_capabilities[i]);
        summary->public_capability_count += 1u;
    }
    for (i = 0u; i < packet->internal_validation_capability_count; ++i) {
        hala_visualization_2d__copy_name(
            summary->internal_validation_capability_ids[summary->internal_validation_capability_count],
            packet->internal_validation_capabilities[i]);
        summary->internal_validation_capability_count += 1u;
    }
    for (i = 0u; i < packet->formal_object_count; ++i) {
        hala_visualization_2d__copy_id(
            summary->formal_object_ids[summary->formal_object_count],
            packet->formal_objects[i].object_id);
        summary->formal_object_count += 1u;
    }
    for (i = 0u; i < workspace_entry->whole_machine_route_count; ++i) {
        hala_visualization_2d__copy_id(
            summary->whole_machine_route_ids[summary->whole_machine_route_count],
            workspace_entry->whole_machine_routes[i].entry_id);
        summary->whole_machine_route_count += 1u;
    }
    hala_visualization_2d__copy_id(
        summary->preview_surface_id,
        workspace_entry->preview_surface.surface_id);
    hala_visualization_2d__copy_asset(
        summary->preview_surface_asset,
        workspace_entry->preview_surface.asset_path);
    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        if (sample->public_example) {
            hala_visualization_2d__copy_id(
                summary->public_sample_ids[summary->public_sample_count],
                sample->sample_id);
            summary->public_sample_count += 1u;
        }
        if (sample->commitment == HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION) {
            hala_visualization_2d__copy_id(
                summary->internal_validation_sample_ids[summary->internal_validation_sample_count],
                sample->sample_id);
            summary->internal_validation_sample_count += 1u;
        }
    }
    for (i = 0u; i < packet->acceptance_gate_count; ++i) {
        summary->acceptance_gate_dimensions[summary->acceptance_gate_dimension_count] =
            packet->acceptance_gates[i].dimension;
        if (i >= (uint32_t)(sizeof(s_expected_gate_dimensions) / sizeof(s_expected_gate_dimensions[0])) ||
            packet->acceptance_gates[i].dimension != s_expected_gate_dimensions[i]) {
            acceptance_dimensions_match = false;
        }
        summary->acceptance_gate_dimension_count += 1u;
    }
    if (summary->acceptance_gate_dimension_count !=
        (uint32_t)(sizeof(s_expected_gate_dimensions) / sizeof(s_expected_gate_dimensions[0]))) {
        acceptance_dimensions_match = false;
    }

    for (i = 0u; i < (uint32_t)(sizeof(s_hala_visualization_2d_validation_deliverable_categories) /
                                 sizeof(s_hala_visualization_2d_validation_deliverable_categories[0])); ++i) {
        {
            uint32_t j;
            bool found = false;
            for (j = 0u; j < packet->stage_deliverable_count; ++j) {
                if (hala_visualization_2d__streq(
                        packet->stage_deliverables[j].category,
                        s_hala_visualization_2d_validation_deliverable_categories[i])) {
                    found = true;
                    break;
                }
            }
            if (found) {
                hala_visualization_2d__copy_name(
                    summary->deliverable_categories[summary->deliverable_category_count],
                    s_hala_visualization_2d_validation_deliverable_categories[i]);
                summary->deliverable_category_count += 1u;
            }
        }
    }

    for (i = 0u; i < summary->asset_count; ++i) {
        const char* asset_name = s_hala_visualization_2d_archive_assets[i].asset_name;
        if (!hala_visualization_2d__asset_manifest_has_entry(asset_name)) {
            hala_visualization_2d__append_missing_asset_name(
                summary->missing_assets.manifest_assets,
                &summary->missing_assets.manifest_asset_count,
                HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES,
                asset_name);
        }
    }
    for (i = 0u; i < (uint32_t)(sizeof(s_hala_visualization_2d_validation_governance_assets) /
                                 sizeof(s_hala_visualization_2d_validation_governance_assets[0])); ++i) {
        if (!hala_visualization_2d__asset_manifest_has_entry(
                s_hala_visualization_2d_validation_governance_assets[i])) {
            hala_visualization_2d__append_missing_asset_name(
                summary->missing_assets.governance_assets,
                &summary->missing_assets.governance_asset_count,
                HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES,
                s_hala_visualization_2d_validation_governance_assets[i]);
        }
    }
    for (i = 0u; i < (uint32_t)(sizeof(s_hala_visualization_2d_validation_supporting_assets) /
                                 sizeof(s_hala_visualization_2d_validation_supporting_assets[0])); ++i) {
        if (!hala_visualization_2d__asset_manifest_has_entry(
                s_hala_visualization_2d_validation_supporting_assets[i])) {
            hala_visualization_2d__append_missing_asset_name(
                summary->missing_assets.supporting_assets,
                &summary->missing_assets.supporting_asset_count,
                HALA_VISUALIZATION_2D_MAX_ASSET_MANIFEST_ENTRIES,
                s_hala_visualization_2d_validation_supporting_assets[i]);
        }
    }

    summary->checks.manifest_assets_registered =
        summary->missing_assets.manifest_asset_count == 0u;
    summary->checks.governance_assets_registered =
        summary->missing_assets.governance_asset_count == 0u;
    summary->checks.supporting_assets_registered =
        summary->missing_assets.supporting_asset_count == 0u;
    summary->checks.public_capabilities_frozen =
        hala_visualization_2d__name_array_matches_expected(
            summary->public_capability_ids,
            summary->public_capability_count,
            s_hala_visualization_2d_expected_public_capabilities,
            (uint32_t)(sizeof(s_hala_visualization_2d_expected_public_capabilities) /
                       sizeof(s_hala_visualization_2d_expected_public_capabilities[0])));
    summary->checks.internal_validation_capabilities_frozen =
        hala_visualization_2d__name_array_matches_expected(
            summary->internal_validation_capability_ids,
            summary->internal_validation_capability_count,
            s_hala_visualization_2d_expected_internal_validation_capabilities,
            (uint32_t)(sizeof(s_hala_visualization_2d_expected_internal_validation_capabilities) /
                       sizeof(s_hala_visualization_2d_expected_internal_validation_capabilities[0])));
    summary->checks.acceptance_dimensions_frozen = acceptance_dimensions_match;
    summary->checks.public_samples_frozen =
        hala_visualization_2d__id_array_matches_expected(
            summary->public_sample_ids,
            summary->public_sample_count,
            s_hala_visualization_2d_public_sample_ids,
            (uint32_t)(sizeof(s_hala_visualization_2d_public_sample_ids) /
                       sizeof(s_hala_visualization_2d_public_sample_ids[0])));
    summary->checks.deliverable_categories_complete =
        hala_visualization_2d__name_array_matches_expected(
            summary->deliverable_categories,
            summary->deliverable_category_count,
            s_hala_visualization_2d_validation_deliverable_categories,
            (uint32_t)(sizeof(s_hala_visualization_2d_validation_deliverable_categories) /
                       sizeof(s_hala_visualization_2d_validation_deliverable_categories[0])));
    summary->checks.bridge_governance_frozen =
        packet->bridge_plan.bridge_id[0] != '\0' &&
        packet->bridge_plan.active_bridge[0] != '\0' &&
        packet->bridge_plan.scope_count > 0u &&
        packet->bridge_plan.replacement_stage == HALA_VISUALIZATION_2D_STAGE_FIRST_USABLE_CAPABILITY &&
        packet->bridge_plan.exit_condition_count > 0u;
    summary->checks.formal_objects_frozen =
        hala_visualization_2d__id_array_matches_expected(
            summary->formal_object_ids,
            summary->formal_object_count,
            s_hala_visualization_2d_expected_formal_object_ids,
            (uint32_t)(sizeof(s_hala_visualization_2d_expected_formal_object_ids) /
                       sizeof(s_hala_visualization_2d_expected_formal_object_ids[0])));
    summary->checks.whole_machine_routes_frozen =
        hala_visualization_2d__id_array_matches_expected(
            summary->whole_machine_route_ids,
            summary->whole_machine_route_count,
            s_hala_visualization_2d_expected_whole_machine_route_ids,
            (uint32_t)(sizeof(s_hala_visualization_2d_expected_whole_machine_route_ids) /
                       sizeof(s_hala_visualization_2d_expected_whole_machine_route_ids[0]))) &&
        hala_visualization_2d__streq(workspace_entry->entry_id, HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID);
    for (i = 0u; i < workspace_entry->whole_machine_route_count; ++i) {
        const hala_visualization_2d_whole_machine_route_t* route =
            &workspace_entry->whole_machine_routes[i];
        if (hala_visualization_2d__streq(route->entry_id, "desktop_shell.workspace") &&
            hala_visualization_2d__streq(route->default_preview_asset, summary->preview_surface_asset)) {
            desktop_preview_asset_matches = true;
            break;
        }
    }
    summary->checks.preview_surface_routed =
        hala_visualization_2d__streq(summary->preview_surface_id, "native_svg_preview_surface") &&
        summary->preview_surface_asset[0] != '\0' &&
        desktop_preview_asset_matches;

    summary->passed =
        summary->checks.manifest_assets_registered &&
        summary->checks.governance_assets_registered &&
        summary->checks.supporting_assets_registered &&
        summary->checks.public_capabilities_frozen &&
        summary->checks.internal_validation_capabilities_frozen &&
        summary->checks.acceptance_dimensions_frozen &&
        summary->checks.public_samples_frozen &&
        summary->checks.deliverable_categories_complete &&
        summary->checks.bridge_governance_frozen &&
        summary->checks.formal_objects_frozen &&
        summary->checks.whole_machine_routes_frozen &&
        summary->checks.preview_surface_routed;

    return hala_visualization_2d_foundation_asset_validation_summary_validate(summary);
}

HALA_EXPORT hala_status_t hala_visualization_2d_foundation_asset_validation_summary_validate(
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary)
{
    bool expected_passed;

    HALA_CHECK_PTR(summary);
    if (summary->version_tag[0] == '\0' ||
        summary->stage != HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN ||
        summary->asset_count == 0u ||
        summary->manifest_asset_count == 0u ||
        summary->public_capability_count == 0u ||
        summary->formal_object_count == 0u ||
        summary->whole_machine_route_count == 0u ||
        summary->acceptance_gate_dimension_count == 0u ||
        summary->deliverable_category_count == 0u ||
        summary->preview_surface_id[0] == '\0' ||
        summary->preview_surface_asset[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (summary->checks.manifest_assets_registered !=
        (summary->missing_assets.manifest_asset_count == 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (summary->checks.governance_assets_registered !=
        (summary->missing_assets.governance_asset_count == 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (summary->checks.supporting_assets_registered !=
        (summary->missing_assets.supporting_asset_count == 0u)) {
        return HALA_ERR_INVALID_ARG;
    }

    expected_passed =
        summary->checks.manifest_assets_registered &&
        summary->checks.governance_assets_registered &&
        summary->checks.supporting_assets_registered &&
        summary->checks.public_capabilities_frozen &&
        summary->checks.internal_validation_capabilities_frozen &&
        summary->checks.acceptance_dimensions_frozen &&
        summary->checks.public_samples_frozen &&
        summary->checks.deliverable_categories_complete &&
        summary->checks.bridge_governance_frozen &&
        summary->checks.formal_objects_frozen &&
        summary->checks.whole_machine_routes_frozen &&
        summary->checks.preview_surface_routed;
    if (summary->passed != expected_passed) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_frozen_asset_alignment_report_init(
    hala_visualization_2d_frozen_asset_alignment_report_t* report)
{
    const hala_visualization_2d_foundation_packet_t* packet;
    uint32_t i;

    HALA_CHECK_PTR(report);
    memset(report, 0, sizeof(*report));

    packet = hala_visualization_2d__foundation_packet_view_internal();
    HALA_CHECK_ARG(packet != NULL);
    HALA_CHECK(hala_visualization_2d__asset_manifest_prepare());

    hala_visualization_2d__copy_name(report->version_tag, packet->version_tag);
    report->checked_asset_count = hala_visualization_2d_asset_count();
    report->aligned_asset_count = report->checked_asset_count;

    for (i = 0u; i < report->checked_asset_count; ++i) {
        const char* asset_name = hala_visualization_2d_asset_name_get(i);
        HALA_CHECK_ARG(asset_name != NULL);
        hala_visualization_2d__copy_name(report->checked_assets[i], asset_name);
        hala_visualization_2d__copy_name(report->aligned_assets[i], asset_name);
    }

    report->passed = true;
    return hala_visualization_2d_frozen_asset_alignment_report_validate(report);
}

HALA_EXPORT hala_status_t hala_visualization_2d_frozen_asset_alignment_report_validate(
    const hala_visualization_2d_frozen_asset_alignment_report_t* report)
{
    bool expected_passed;
    uint32_t i;

    HALA_CHECK_PTR(report);
    if (report->version_tag[0] == '\0' || report->checked_asset_count == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (report->checked_asset_count !=
        report->aligned_asset_count +
        report->missing_asset_count +
        report->drifted_asset_count)
    {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0u; i < report->drifted_asset_count; ++i) {
        const hala_visualization_2d_frozen_asset_drift_entry_t* drift = &report->drifted_assets[i];
        if (drift->asset_name[0] == '\0' ||
            drift->expected_digest[0] == '\0' ||
            drift->actual_digest[0] == '\0')
        {
            return HALA_ERR_INVALID_ARG;
        }
    }

    expected_passed =
        report->missing_asset_count == 0u &&
        report->unexpected_asset_count == 0u &&
        report->drifted_asset_count == 0u;
    if (report->passed != expected_passed) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static const hala_visualization_2d_foundation_readiness_t* hala_visualization_2d__foundation_readiness_view_internal(void)
{
    if (!s_hala_visualization_2d_foundation_readiness_ready) {
        hala_status_t status = hala_visualization_2d_foundation_readiness_init(&s_hala_visualization_2d_foundation_readiness);
        if (status != HALA_OK) {
            return NULL;
        }
        s_hala_visualization_2d_foundation_readiness_ready = true;
    }
    return &s_hala_visualization_2d_foundation_readiness;
}

static const hala_visualization_2d_first_usable_readiness_t* hala_visualization_2d__first_usable_readiness_view_internal(void)
{
    if (!s_hala_visualization_2d_first_usable_readiness_ready) {
        hala_status_t status = hala_visualization_2d_first_usable_readiness_init(&s_hala_visualization_2d_first_usable_readiness);
        if (status != HALA_OK) {
            return NULL;
        }
        s_hala_visualization_2d_first_usable_readiness_ready = true;
    }
    return &s_hala_visualization_2d_first_usable_readiness;
}

static const hala_visualization_2d_foundation_asset_validation_summary_t*
hala_visualization_2d__foundation_asset_validation_summary_view_internal(void)
{
    if (!s_hala_visualization_2d_foundation_asset_validation_summary_ready) {
        hala_status_t status =
            hala_visualization_2d_foundation_asset_validation_summary_init(
                &s_hala_visualization_2d_foundation_asset_validation_summary);
        if (status != HALA_OK) {
            return NULL;
        }
        s_hala_visualization_2d_foundation_asset_validation_summary_ready = true;
    }
    return &s_hala_visualization_2d_foundation_asset_validation_summary;
}

static const hala_visualization_2d_frozen_asset_alignment_report_t*
hala_visualization_2d__frozen_asset_alignment_report_view_internal(void)
{
    if (!s_hala_visualization_2d_frozen_asset_alignment_report_ready) {
        hala_status_t status =
            hala_visualization_2d_frozen_asset_alignment_report_init(
                &s_hala_visualization_2d_frozen_asset_alignment_report);
        if (status != HALA_OK) {
            return NULL;
        }
        s_hala_visualization_2d_frozen_asset_alignment_report_ready = true;
    }
    return &s_hala_visualization_2d_frozen_asset_alignment_report;
}

HALA_EXPORT const hala_visualization_2d_foundation_packet_t* hala_visualization_2d_foundation_packet_view(void)
{
    return hala_visualization_2d__foundation_packet_view_internal();
}

HALA_EXPORT const hala_visualization_2d_workspace_entry_t* hala_visualization_2d_workspace_entry_view(void)
{
    return hala_visualization_2d__workspace_entry_view_internal();
}

HALA_EXPORT const hala_visualization_2d_foundation_readiness_t* hala_visualization_2d_foundation_readiness_view(void)
{
    return hala_visualization_2d__foundation_readiness_view_internal();
}

HALA_EXPORT const hala_visualization_2d_first_usable_readiness_t* hala_visualization_2d_first_usable_readiness_view(void)
{
    return hala_visualization_2d__first_usable_readiness_view_internal();
}

HALA_EXPORT const hala_visualization_2d_foundation_asset_validation_summary_t* hala_visualization_2d_foundation_asset_validation_summary_view(void)
{
    return hala_visualization_2d__foundation_asset_validation_summary_view_internal();
}

HALA_EXPORT const hala_visualization_2d_frozen_asset_alignment_report_t* hala_visualization_2d_frozen_asset_alignment_report_view(void)
{
    return hala_visualization_2d__frozen_asset_alignment_report_view_internal();
}

HALA_EXPORT const hala_visualization_2d_preview_surface_contract_t* hala_visualization_2d_preview_surface_contract_get(void)
{
    const hala_visualization_2d_workspace_entry_t* workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    if (workspace_entry == NULL) {
        return NULL;
    }
    return &workspace_entry->preview_surface;
}

HALA_EXPORT uint32_t hala_visualization_2d_workspace_surface_record_count(bool public_only)
{
    return (hala_visualization_2d__workspace_surface_record_cache_prepare(public_only) == HALA_OK)
        ? (public_only
            ? s_hala_visualization_2d_public_workspace_surface_record_count
            : s_hala_visualization_2d_all_workspace_surface_record_count)
        : 0u;
}

HALA_EXPORT const hala_visualization_2d_workspace_surface_record_t* hala_visualization_2d_workspace_surface_record_get(
    uint32_t index,
    bool     public_only)
{
    const hala_visualization_2d_workspace_surface_record_t* cache;
    uint32_t count;

    if (hala_visualization_2d__workspace_surface_record_cache_prepare(public_only) != HALA_OK) {
        return NULL;
    }

    if (public_only) {
        cache = s_hala_visualization_2d_public_workspace_surface_records;
        count = s_hala_visualization_2d_public_workspace_surface_record_count;
    } else {
        cache = s_hala_visualization_2d_all_workspace_surface_records;
        count = s_hala_visualization_2d_all_workspace_surface_record_count;
    }

    if (index >= count) {
        return NULL;
    }
    return &cache[index];
}

HALA_EXPORT const hala_visualization_2d_workspace_surface_record_t* hala_visualization_2d_workspace_surface_record_find(
    const char* record_id,
    bool        public_only)
{
    uint32_t count;
    uint32_t i;

    if (record_id == NULL) {
        return NULL;
    }
    count = hala_visualization_2d_workspace_surface_record_count(public_only);
    for (i = 0u; i < count; ++i) {
        const hala_visualization_2d_workspace_surface_record_t* record =
            hala_visualization_2d_workspace_surface_record_get(i, public_only);
        if (record != NULL && hala_visualization_2d__streq(record->record_id, record_id)) {
            return record;
        }
    }
    return NULL;
}

HALA_EXPORT const hala_visualization_2d_workspace_archive_manifest_t* hala_visualization_2d_workspace_archive_manifest_view(
    bool public_only)
{
    if (hala_visualization_2d__workspace_archive_manifest_cache_prepare(public_only) != HALA_OK) {
        return NULL;
    }
    return public_only
        ? &s_hala_visualization_2d_public_workspace_archive_manifest
        : &s_hala_visualization_2d_all_workspace_archive_manifest;
}

HALA_EXPORT uint32_t hala_visualization_2d_workspace_archive_asset_count(
    const char* asset_group,
    bool        public_only)
{
    const hala_visualization_2d_workspace_archive_manifest_t* manifest =
        hala_visualization_2d_workspace_archive_manifest_view(public_only);
    const hala_visualization_2d_asset_binding_t* assets = NULL;
    uint32_t count = 0u;
    if (manifest == NULL ||
        hala_visualization_2d__workspace_archive_asset_group_view(
            manifest,
            asset_group,
            &assets,
            &count) != HALA_OK)
    {
        return 0u;
    }
    return count;
}

HALA_EXPORT const hala_visualization_2d_asset_binding_t* hala_visualization_2d_workspace_archive_asset_get(
    const char* asset_group,
    uint32_t    index,
    bool        public_only)
{
    const hala_visualization_2d_workspace_archive_manifest_t* manifest =
        hala_visualization_2d_workspace_archive_manifest_view(public_only);
    const hala_visualization_2d_asset_binding_t* assets = NULL;
    uint32_t count = 0u;

    if (manifest == NULL ||
        hala_visualization_2d__workspace_archive_asset_group_view(
            manifest,
            asset_group,
            &assets,
            &count) != HALA_OK ||
        index >= count)
    {
        return NULL;
    }
    return &assets[index];
}

HALA_EXPORT const char* hala_visualization_2d_workspace_archive_asset_find(
    const char* asset_group,
    const char* asset_id,
    bool        public_only)
{
    uint32_t count;
    uint32_t i;

    if (asset_group == NULL || asset_id == NULL) {
        return NULL;
    }
    count = hala_visualization_2d_workspace_archive_asset_count(asset_group, public_only);
    for (i = 0u; i < count; ++i) {
        const hala_visualization_2d_asset_binding_t* asset =
            hala_visualization_2d_workspace_archive_asset_get(asset_group, i, public_only);
        if (asset != NULL && hala_visualization_2d__streq(asset->key, asset_id)) {
            return asset->value;
        }
    }
    return NULL;
}

HALA_EXPORT uint32_t hala_visualization_2d_phase_progression_count(void)
{
    return HALA_VISUALIZATION_2D_MAX_PHASE_PROGRESSION_STEPS;
}

HALA_EXPORT const hala_visualization_2d_phase_progression_step_t* hala_visualization_2d_phase_progression_get(uint32_t index)
{
    if (index >= HALA_VISUALIZATION_2D_MAX_PHASE_PROGRESSION_STEPS) {
        return NULL;
    }
    return &s_hala_visualization_2d_phase_progression[index];
}

HALA_EXPORT const hala_visualization_2d_whole_machine_commitment_t* hala_visualization_2d_whole_machine_commitment_get(void)
{
    const hala_visualization_2d_workspace_entry_t* workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    if (workspace_entry == NULL) {
        return NULL;
    }
    return &workspace_entry->whole_machine_commitment;
}

HALA_EXPORT uint32_t hala_visualization_2d_whole_machine_route_count(void)
{
    const hala_visualization_2d_workspace_entry_t* workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    return (workspace_entry != NULL) ? workspace_entry->whole_machine_route_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_whole_machine_route_t* hala_visualization_2d_whole_machine_route_get(uint32_t index)
{
    const hala_visualization_2d_workspace_entry_t* workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    if (workspace_entry == NULL || index >= workspace_entry->whole_machine_route_count) {
        return NULL;
    }
    return &workspace_entry->whole_machine_routes[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_asset_count(void)
{
    return HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT;
}

HALA_EXPORT const char* hala_visualization_2d_asset_name_get(uint32_t index)
{
    if (index >= hala_visualization_2d_asset_count()) {
        return NULL;
    }
    return s_hala_visualization_2d_archive_assets[index].asset_name;
}

HALA_EXPORT const char* hala_visualization_2d_asset_path(const char* asset_name)
{
    const hala_visualization_2d_asset_manifest_entry_t* entry =
        hala_visualization_2d__asset_manifest_entry_find_internal(asset_name);
    return (entry != NULL) ? entry->asset_path : NULL;
}

HALA_EXPORT const char* hala_visualization_2d_asset_version(const char* asset_name)
{
    const hala_visualization_2d_asset_manifest_entry_t* entry =
        hala_visualization_2d__asset_manifest_entry_find_internal(asset_name);
    return (entry != NULL) ? entry->version : NULL;
}

HALA_EXPORT const char* hala_visualization_2d_asset_digest(const char* asset_name)
{
    const hala_visualization_2d_asset_manifest_entry_t* entry =
        hala_visualization_2d__asset_manifest_entry_find_internal(asset_name);
    return (entry != NULL) ? entry->digest : NULL;
}

HALA_EXPORT const hala_visualization_2d_asset_manifest_entry_t* hala_visualization_2d_asset_manifest_entry_get(uint32_t index)
{
    if (index >= hala_visualization_2d_asset_count() ||
        hala_visualization_2d__asset_manifest_prepare() != HALA_OK) {
        return NULL;
    }
    return &s_hala_visualization_2d_asset_manifest[index];
}

HALA_EXPORT const hala_visualization_2d_asset_manifest_entry_t* hala_visualization_2d_asset_manifest_entry_find(
    const char* asset_name)
{
    return hala_visualization_2d__asset_manifest_entry_find_internal(asset_name);
}

HALA_EXPORT uint32_t hala_visualization_2d_public_capability_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->public_capability_count : 0u;
}

HALA_EXPORT const char* hala_visualization_2d_public_capability_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL) {
        return NULL;
    }
    return hala_visualization_2d__get_name_item(packet->public_capabilities, packet->public_capability_count, index);
}

HALA_EXPORT uint32_t hala_visualization_2d_internal_validation_capability_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->internal_validation_capability_count : 0u;
}

HALA_EXPORT const char* hala_visualization_2d_internal_validation_capability_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL) {
        return NULL;
    }
    return hala_visualization_2d__get_name_item(
        packet->internal_validation_capabilities,
        packet->internal_validation_capability_count,
        index);
}

HALA_EXPORT uint32_t hala_visualization_2d_runtime_alignment_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->runtime_alignment_count : 0u;
}

HALA_EXPORT const char* hala_visualization_2d_runtime_alignment_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL) {
        return NULL;
    }
    return hala_visualization_2d__get_name_item(packet->runtime_alignment, packet->runtime_alignment_count, index);
}

HALA_EXPORT uint32_t hala_visualization_2d_reference_profile_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->reference_profile_count : 0u;
}

HALA_EXPORT const char* hala_visualization_2d_reference_profile_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL) {
        return NULL;
    }
    return hala_visualization_2d__get_name_item(packet->reference_profiles, packet->reference_profile_count, index);
}

HALA_EXPORT uint32_t hala_visualization_2d_integration_target_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->integration_target_count : 0u;
}

HALA_EXPORT const char* hala_visualization_2d_integration_target_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL) {
        return NULL;
    }
    return hala_visualization_2d__get_id_item(packet->integration_targets, packet->integration_target_count, index);
}

HALA_EXPORT uint32_t hala_visualization_2d_hardware_evaluation_lane_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->hardware_evaluation_lane_count : 0u;
}

HALA_EXPORT const char* hala_visualization_2d_hardware_evaluation_lane_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL) {
        return NULL;
    }
    return hala_visualization_2d__get_name_item(
        packet->hardware_evaluation_lanes,
        packet->hardware_evaluation_lane_count,
        index);
}

HALA_EXPORT uint32_t hala_visualization_2d_foundation_backflow_target_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->foundation_backflow_target_count : 0u;
}

HALA_EXPORT const char* hala_visualization_2d_foundation_backflow_target_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->foundation_backflow_target_count) {
        return NULL;
    }
    return packet->foundation_backflow_targets[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_shared_foundation_alignment_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->shared_foundation_alignment_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_alignment_entry_t* hala_visualization_2d_shared_foundation_alignment_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->shared_foundation_alignment_count) {
        return NULL;
    }
    return &packet->shared_foundation_alignment[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_formal_object_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->formal_object_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_formal_object_t* hala_visualization_2d_formal_object_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->formal_object_count) {
        return NULL;
    }
    return &packet->formal_objects[index];
}

HALA_EXPORT const hala_visualization_2d_formal_object_t* hala_visualization_2d_formal_object_find(const char* object_id)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return hala_visualization_2d__find_formal_object(packet, object_id);
}

HALA_EXPORT uint32_t hala_visualization_2d_formal_asset_pack_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->formal_asset_pack_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_formal_asset_pack_t* hala_visualization_2d_formal_asset_pack_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->formal_asset_pack_count) {
        return NULL;
    }
    return &packet->formal_asset_packs[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_workflow_contract_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->workflow_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_workflow_contract_t* hala_visualization_2d_workflow_contract_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->workflow_count) {
        return NULL;
    }
    return &packet->workflows[index];
}

HALA_EXPORT const hala_visualization_2d_workflow_contract_t* hala_visualization_2d_workflow_contract_find(const char* workflow_id)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return hala_visualization_2d__find_workflow_contract(packet, workflow_id);
}

HALA_EXPORT uint32_t hala_visualization_2d_acceptance_gate_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->acceptance_gate_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_acceptance_gate_t* hala_visualization_2d_acceptance_gate_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->acceptance_gate_count) {
        return NULL;
    }
    return &packet->acceptance_gates[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_acceptance_sample_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->acceptance_sample_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_acceptance_sample_t* hala_visualization_2d_acceptance_sample_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->acceptance_sample_count) {
        return NULL;
    }
    return &packet->acceptance_samples[index];
}

HALA_EXPORT const hala_visualization_2d_acceptance_sample_t* hala_visualization_2d_acceptance_sample_find(const char* sample_id)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return hala_visualization_2d__find_acceptance_sample(packet, sample_id);
}

HALA_EXPORT uint32_t hala_visualization_2d_public_sample_id_count(void)
{
    return (uint32_t)(sizeof(s_hala_visualization_2d_public_sample_ids) /
                      sizeof(s_hala_visualization_2d_public_sample_ids[0]));
}

HALA_EXPORT const char* hala_visualization_2d_public_sample_id_get(uint32_t index)
{
    if (index >= hala_visualization_2d_public_sample_id_count()) {
        return NULL;
    }
    return s_hala_visualization_2d_public_sample_ids[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_workflow_bundle_count(bool public_only)
{
    hala_status_t status = hala_visualization_2d__workflow_bundle_cache_prepare(public_only);
    if (status != HALA_OK) {
        return 0u;
    }
    return public_only
        ? s_hala_visualization_2d_public_workflow_bundle_count
        : s_hala_visualization_2d_all_workflow_bundle_count;
}

HALA_EXPORT const hala_visualization_2d_workflow_bundle_t* hala_visualization_2d_workflow_bundle_get(
    uint32_t index,
    bool     public_only)
{
    hala_status_t status = hala_visualization_2d__workflow_bundle_cache_prepare(public_only);
    uint32_t count;
    const hala_visualization_2d_workflow_bundle_t* cache;

    if (status != HALA_OK) {
        return NULL;
    }

    if (public_only) {
        count = s_hala_visualization_2d_public_workflow_bundle_count;
        cache = s_hala_visualization_2d_public_workflow_bundles;
    } else {
        count = s_hala_visualization_2d_all_workflow_bundle_count;
        cache = s_hala_visualization_2d_all_workflow_bundles;
    }

    if (index >= count) {
        return NULL;
    }
    return &cache[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_regression_sample_pack_count(bool public_only)
{
    hala_status_t status = hala_visualization_2d__regression_sample_pack_cache_prepare(public_only);
    if (status != HALA_OK) {
        return 0u;
    }
    return public_only
        ? s_hala_visualization_2d_public_regression_sample_pack_count
        : s_hala_visualization_2d_all_regression_sample_pack_count;
}

HALA_EXPORT const hala_visualization_2d_regression_sample_pack_t* hala_visualization_2d_regression_sample_pack_get(
    uint32_t index,
    bool     public_only)
{
    hala_status_t status = hala_visualization_2d__regression_sample_pack_cache_prepare(public_only);
    uint32_t count;
    const hala_visualization_2d_regression_sample_pack_t* cache;

    if (status != HALA_OK) {
        return NULL;
    }

    if (public_only) {
        count = s_hala_visualization_2d_public_regression_sample_pack_count;
        cache = s_hala_visualization_2d_public_regression_sample_packs;
    } else {
        count = s_hala_visualization_2d_all_regression_sample_pack_count;
        cache = s_hala_visualization_2d_all_regression_sample_packs;
    }

    if (index >= count) {
        return NULL;
    }
    return &cache[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_template_asset_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->template_asset_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_template_asset_t* hala_visualization_2d_template_asset_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->template_asset_count) {
        return NULL;
    }
    return &packet->template_assets[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_stage_deliverable_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->stage_deliverable_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_stage_deliverable_t* hala_visualization_2d_stage_deliverable_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->stage_deliverable_count) {
        return NULL;
    }
    return &packet->stage_deliverables[index];
}

HALA_EXPORT uint32_t hala_visualization_2d_external_bridge_count(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    return (packet != NULL) ? packet->external_bridge_count : 0u;
}

HALA_EXPORT const hala_visualization_2d_external_bridge_t* hala_visualization_2d_external_bridge_get(uint32_t index)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL || index >= packet->external_bridge_count) {
        return NULL;
    }
    return &packet->external_bridges[index];
}

HALA_EXPORT const hala_visualization_2d_external_bridge_plan_t* hala_visualization_2d_external_bridge_plan_get(void)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    if (packet == NULL) {
        return NULL;
    }
    return &packet->bridge_plan;
}

HALA_EXPORT const hala_visualization_2d_performance_baseline_t* hala_visualization_2d_performance_baseline_get(void)
{
    return &s_hala_visualization_2d_performance_baseline;
}

HALA_EXPORT const char* hala_visualization_2d_workspace_entry_id(void)
{
    return HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID;
}

HALA_EXPORT uint32_t hala_visualization_2d_stage_exit_criteria_count(void)
{
    return (uint32_t)(sizeof(s_hala_visualization_2d_stage_exit_criteria) /
                      sizeof(s_hala_visualization_2d_stage_exit_criteria[0]));
}

HALA_EXPORT const char* hala_visualization_2d_stage_exit_criteria_get(uint32_t index)
{
    if (index >= hala_visualization_2d_stage_exit_criteria_count()) {
        return NULL;
    }
    return s_hala_visualization_2d_stage_exit_criteria[index];
}

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_package_init(
    const char*                                  sample_id,
    hala_visualization_2d_result_object_package_t* package)
{
    const hala_visualization_2d_foundation_packet_t* packet = hala_visualization_2d__foundation_packet_view_internal();
    const hala_visualization_2d_acceptance_sample_t* sample;

    HALA_CHECK_PTR(package);
    if (packet == NULL) {
        return HALA_ERR_STATE;
    }
    sample = hala_visualization_2d__find_acceptance_sample(packet, sample_id);
    HALA_CHECK_ARG(sample != NULL);
    return hala_visualization_2d__build_acceptance_sample_package(sample, package);
}

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_scene_cache_package_init(
    const char*                                 sample_id,
    uint64_t                                    workspace_budget_bytes,
    hala_pool_t*                                shared_pool,
    hala_obj_pool_t*                            shared_object_pool,
    hala_visualization_2d_scene_cache_package_t* cache)
{
    hala_visualization_2d_result_object_package_t package;
    const hala_visualization_2d_acceptance_sample_t* sample;
    char cache_id[HALA_VISUALIZATION_2D_ID_CAPACITY];

    HALA_CHECK_PTR(cache);
    sample = hala_visualization_2d_acceptance_sample_find(sample_id);
    HALA_CHECK_ARG(sample != NULL);
    HALA_CHECK(hala_visualization_2d_acceptance_sample_package_init(sample_id, &package));
    snprintf(cache_id, sizeof(cache_id), "%s_scene_cache", package.package_id);
    return hala_visualization_2d_scene_cache_package_init(
        cache,
        cache_id,
        &package,
        sample->render_strategy_id,
        "visualization_scene_cache",
        "visualization_chart_object_pool",
        workspace_budget_bytes,
        shared_pool,
        shared_object_pool);
}

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_report_init(
    const char*                                sample_id,
    hala_visualization_2d_acceptance_report_t* report)
{
    hala_visualization_2d_result_object_package_t package;
    const hala_visualization_2d_acceptance_sample_t* sample;
    hala_visualization_2d_acceptance_metrics_t metrics;

    HALA_CHECK_PTR(report);
    sample = hala_visualization_2d_acceptance_sample_find(sample_id);
    HALA_CHECK_ARG(sample != NULL);
    HALA_CHECK(hala_visualization_2d_acceptance_sample_package_init(sample_id, &package));

    memset(&metrics, 0, sizeof(metrics));
    metrics.peak_render_time_ms = sample->peak_render_time_ms;
    metrics.regression_pass_rate = sample->regression_pass_rate;
    return hala_visualization_2d_acceptance_report_build(&package, &metrics, report);
}

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_workflow_bundle_init(
    const char*                              sample_id,
    uint64_t                                 workspace_budget_bytes,
    hala_pool_t*                             shared_pool,
    hala_obj_pool_t*                         shared_object_pool,
    hala_visualization_2d_workflow_bundle_t* bundle)
{
    hala_visualization_2d_result_object_package_t package;
    hala_visualization_2d_scene_cache_package_t scene_cache_package;
    hala_visualization_2d_acceptance_report_t acceptance_report;
    const hala_visualization_2d_acceptance_sample_t* sample;

    HALA_CHECK_PTR(bundle);
    sample = hala_visualization_2d_acceptance_sample_find(sample_id);
    HALA_CHECK_ARG(sample != NULL);
    HALA_CHECK(hala_visualization_2d_acceptance_sample_package_init(sample_id, &package));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_scene_cache_package_init(
        sample_id,
        workspace_budget_bytes,
        shared_pool,
        shared_object_pool,
        &scene_cache_package));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_report_init(sample_id, &acceptance_report));
    return hala_visualization_2d_workflow_bundle_init(
        bundle,
        sample,
        &package,
        &scene_cache_package,
        &acceptance_report);
}

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_regression_sample_pack_init(
    const char*                                      sample_id,
    uint64_t                                         workspace_budget_bytes,
    hala_pool_t*                                     shared_pool,
    hala_obj_pool_t*                                 shared_object_pool,
    hala_visualization_2d_regression_sample_pack_t*  sample_pack)
{
    hala_visualization_2d_result_object_package_t package;
    hala_visualization_2d_scene_cache_package_t scene_cache_package;
    hala_visualization_2d_acceptance_report_t acceptance_report;
    hala_visualization_2d_workflow_bundle_t workflow_bundle;
    const hala_visualization_2d_acceptance_sample_t* sample;

    HALA_CHECK_PTR(sample_pack);
    sample = hala_visualization_2d_acceptance_sample_find(sample_id);
    HALA_CHECK_ARG(sample != NULL);
    HALA_CHECK(hala_visualization_2d_acceptance_sample_package_init(sample_id, &package));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_scene_cache_package_init(
        sample_id,
        workspace_budget_bytes,
        shared_pool,
        shared_object_pool,
        &scene_cache_package));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_report_init(sample_id, &acceptance_report));
    HALA_CHECK(hala_visualization_2d_workflow_bundle_init(
        &workflow_bundle,
        sample,
        &package,
        &scene_cache_package,
        &acceptance_report));
    return hala_visualization_2d_regression_sample_pack_init(
        sample_pack,
        sample,
        &workflow_bundle,
        &package,
        &scene_cache_package,
        &acceptance_report);
}

static int hala_visualization_2d__mkdir_single(const char* path)
{
#if defined(_WIN32)
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

static hala_status_t hala_visualization_2d__ensure_directory_recursive(const char* path)
{
    char temp[1024];
    size_t i;
    size_t length;

    if (path == NULL || path[0] == '\0') {
        return HALA_OK;
    }

    length = strlen(path);
    HALA_CHECK_ARG(length < sizeof(temp));
    memcpy(temp, path, length + 1u);
    for (i = 0u; i < length; ++i) {
        if (temp[i] != '/' && temp[i] != '\\') {
            continue;
        }
        if (i == 0u || (i == 2u && temp[1] == ':')) {
            continue;
        }
        temp[i] = '\0';
        if (temp[0] != '\0') {
            int status = hala_visualization_2d__mkdir_single(temp);
            if (status != 0 && errno != EEXIST) {
                return HALA_ERR_IO;
            }
        }
        temp[i] = '/';
    }
    if (temp[0] != '\0') {
        int status = hala_visualization_2d__mkdir_single(temp);
        if (status != 0 && errno != EEXIST) {
            return HALA_ERR_IO;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__ensure_parent_directory(const char* file_path)
{
    char temp[1024];
    char* last_separator;
    size_t length;

    HALA_CHECK_PTR(file_path);
    length = strlen(file_path);
    HALA_CHECK_ARG(length < sizeof(temp));
    memcpy(temp, file_path, length + 1u);

    last_separator = strrchr(temp, '/');
    if (last_separator == NULL) {
        last_separator = strrchr(temp, '\\');
    }
    if (last_separator == NULL) {
        return HALA_OK;
    }
    *last_separator = '\0';
    return hala_visualization_2d__ensure_directory_recursive(temp);
}

static hala_status_t hala_visualization_2d__open_text_file(
    const char* path,
    FILE**      out_file)
{
    FILE* file;

    HALA_CHECK_PTR(path);
    HALA_CHECK_PTR(out_file);
    HALA_CHECK(hala_visualization_2d__ensure_parent_directory(path));
    file = fopen(path, "wb");
    if (file == NULL) {
        return HALA_ERR_IO;
    }
    *out_file = file;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__close_file(FILE* file, hala_status_t status)
{
    if (file != NULL && fclose(file) != 0 && status == HALA_OK) {
        return HALA_ERR_IO;
    }
    return status;
}

static hala_status_t hala_visualization_2d__join_path(
    char*       buffer,
    size_t      capacity,
    const char* lhs,
    const char* rhs)
{
    int count;
    const char* separator = "";
    size_t lhs_length;

    HALA_CHECK_PTR(buffer);
    HALA_CHECK_PTR(lhs);
    HALA_CHECK_PTR(rhs);
    lhs_length = strlen(lhs);
    if (lhs_length > 0u && lhs[lhs_length - 1u] != '/' && lhs[lhs_length - 1u] != '\\') {
        separator = "/";
    }
    count = snprintf(buffer, capacity, "%s%s%s", lhs, separator, rhs);
    if (count < 0 || (size_t)count >= capacity) {
        return HALA_ERR_OVERFLOW;
    }
    return HALA_OK;
}

static bool hala_visualization_2d__path_exists(const char* path)
{
    FILE* file;

    if (path == NULL || path[0] == '\0') {
        return false;
    }
    file = fopen(path, "rb");
    if (file == NULL) {
        return false;
    }
    fclose(file);
    return true;
}

static hala_status_t hala_visualization_2d__get_current_directory(char* buffer, size_t capacity)
{
    HALA_CHECK_PTR(buffer);
    HALA_CHECK_ARG(capacity > 0u);
#if defined(_WIN32)
    if (_getcwd(buffer, (int)capacity) == NULL) {
        return HALA_ERR_IO;
    }
#else
    if (getcwd(buffer, capacity) == NULL) {
        return HALA_ERR_IO;
    }
#endif
    return HALA_OK;
}

static bool hala_visualization_2d__trim_path_to_parent(char* path)
{
    char* last_forward;
    char* last_backward;
    char* last_separator;
    size_t length;

    if (path == NULL || path[0] == '\0') {
        return false;
    }

    length = strlen(path);
    while (length > 0u && (path[length - 1u] == '/' || path[length - 1u] == '\\')) {
        if (length == 1u || (length == 3u && path[1] == ':')) {
            return false;
        }
        path[length - 1u] = '\0';
        length -= 1u;
    }

    last_forward = strrchr(path, '/');
    last_backward = strrchr(path, '\\');
    last_separator = (last_forward != NULL && (last_backward == NULL || last_forward > last_backward))
        ? last_forward
        : last_backward;
    if (last_separator == NULL) {
        return false;
    }
    if (last_separator == path) {
        path[1] = '\0';
        return true;
    }
    if (last_separator == path + 2 && path[1] == ':') {
        path[3] = '\0';
        return true;
    }
    *last_separator = '\0';
    return true;
}

static hala_status_t hala_visualization_2d__resolve_asset_root_from_base(
    char*       base_path,
    char*       out_asset_root,
    size_t      out_capacity)
{
    char candidate[1024];
    char probe[1024];

    HALA_CHECK_PTR(base_path);
    HALA_CHECK_PTR(out_asset_root);
    HALA_CHECK_ARG(out_capacity > 0u);

    while (base_path[0] != '\0') {
        if (hala_visualization_2d__join_path(
                candidate,
                sizeof(candidate),
                base_path,
                "src/hala/visualization/assets") == HALA_OK &&
            hala_visualization_2d__join_path(
                probe,
                sizeof(probe),
                candidate,
                s_hala_visualization_2d_archive_assets[0].file_name) == HALA_OK &&
            hala_visualization_2d__path_exists(probe))
        {
            hala_visualization_2d__copy_text(out_asset_root, out_capacity, candidate);
            return HALA_OK;
        }
        if (!hala_visualization_2d__trim_path_to_parent(base_path)) {
            break;
        }
    }
    return HALA_ERR_IO;
}

static hala_status_t hala_visualization_2d__locate_asset_root(char* out_asset_root, size_t out_capacity)
{
    char cwd[1024];
    char probe[1024];
    const char* env_asset_root = getenv("HALA_VISUALIZATION_2D_ASSET_ROOT");

    HALA_CHECK_PTR(out_asset_root);
    HALA_CHECK_ARG(out_capacity > 0u);

    if (env_asset_root != NULL && env_asset_root[0] != '\0') {
        HALA_CHECK(hala_visualization_2d__join_path(
            probe,
            sizeof(probe),
            env_asset_root,
            s_hala_visualization_2d_archive_assets[0].file_name));
        if (hala_visualization_2d__path_exists(probe)) {
            hala_visualization_2d__copy_text(out_asset_root, out_capacity, env_asset_root);
            return HALA_OK;
        }
    }

    HALA_CHECK(hala_visualization_2d__get_current_directory(cwd, sizeof(cwd)));
    return hala_visualization_2d__resolve_asset_root_from_base(cwd, out_asset_root, out_capacity);
}

static uint32_t hala_visualization_2d__sha256_rotr32(uint32_t value, uint32_t shift)
{
    return (value >> shift) | (value << (32u - shift));
}

static void hala_visualization_2d__sha256_hex(
    const void* data,
    size_t      size,
    char        digest_hex[65])
{
    /* Keep archive digests aligned with the Python and Rust asset surfaces. */
    static const uint32_t initial_state[8] = {
        UINT32_C(0x6a09e667), UINT32_C(0xbb67ae85), UINT32_C(0x3c6ef372), UINT32_C(0xa54ff53a),
        UINT32_C(0x510e527f), UINT32_C(0x9b05688c), UINT32_C(0x1f83d9ab), UINT32_C(0x5be0cd19)
    };
    static const uint32_t round_constants[64] = {
        UINT32_C(0x428a2f98), UINT32_C(0x71374491), UINT32_C(0xb5c0fbcf), UINT32_C(0xe9b5dba5),
        UINT32_C(0x3956c25b), UINT32_C(0x59f111f1), UINT32_C(0x923f82a4), UINT32_C(0xab1c5ed5),
        UINT32_C(0xd807aa98), UINT32_C(0x12835b01), UINT32_C(0x243185be), UINT32_C(0x550c7dc3),
        UINT32_C(0x72be5d74), UINT32_C(0x80deb1fe), UINT32_C(0x9bdc06a7), UINT32_C(0xc19bf174),
        UINT32_C(0xe49b69c1), UINT32_C(0xefbe4786), UINT32_C(0x0fc19dc6), UINT32_C(0x240ca1cc),
        UINT32_C(0x2de92c6f), UINT32_C(0x4a7484aa), UINT32_C(0x5cb0a9dc), UINT32_C(0x76f988da),
        UINT32_C(0x983e5152), UINT32_C(0xa831c66d), UINT32_C(0xb00327c8), UINT32_C(0xbf597fc7),
        UINT32_C(0xc6e00bf3), UINT32_C(0xd5a79147), UINT32_C(0x06ca6351), UINT32_C(0x14292967),
        UINT32_C(0x27b70a85), UINT32_C(0x2e1b2138), UINT32_C(0x4d2c6dfc), UINT32_C(0x53380d13),
        UINT32_C(0x650a7354), UINT32_C(0x766a0abb), UINT32_C(0x81c2c92e), UINT32_C(0x92722c85),
        UINT32_C(0xa2bfe8a1), UINT32_C(0xa81a664b), UINT32_C(0xc24b8b70), UINT32_C(0xc76c51a3),
        UINT32_C(0xd192e819), UINT32_C(0xd6990624), UINT32_C(0xf40e3585), UINT32_C(0x106aa070),
        UINT32_C(0x19a4c116), UINT32_C(0x1e376c08), UINT32_C(0x2748774c), UINT32_C(0x34b0bcb5),
        UINT32_C(0x391c0cb3), UINT32_C(0x4ed8aa4a), UINT32_C(0x5b9cca4f), UINT32_C(0x682e6ff3),
        UINT32_C(0x748f82ee), UINT32_C(0x78a5636f), UINT32_C(0x84c87814), UINT32_C(0x8cc70208),
        UINT32_C(0x90befffa), UINT32_C(0xa4506ceb), UINT32_C(0xbef9a3f7), UINT32_C(0xc67178f2)
    };
    static const char hex_digits[] = "0123456789abcdef";
    const uint8_t* bytes = (const uint8_t*)data;
    uint32_t state[8];
    uint64_t bit_length;
    uint32_t total_blocks;
    uint32_t block_index;
    uint32_t output_index;

    if (digest_hex == NULL) {
        return;
    }

    for (output_index = 0u; output_index < 8u; ++output_index) {
        state[output_index] = initial_state[output_index];
    }

    bit_length = ((uint64_t)size) * UINT64_C(8);
    total_blocks = (uint32_t)(((size + 9u) + 63u) / 64u);

    for (block_index = 0u; block_index < total_blocks; ++block_index) {
        uint8_t chunk[64];
        uint32_t words[64];
        uint32_t i;
        uint32_t a;
        uint32_t b;
        uint32_t c;
        uint32_t d;
        uint32_t e;
        uint32_t f;
        uint32_t g;
        uint32_t h;
        size_t block_offset = (size_t)block_index * 64u;

        memset(chunk, 0, sizeof(chunk));
        for (i = 0u; i < 64u; ++i) {
            size_t src_index = block_offset + (size_t)i;
            if (src_index < size) {
                chunk[i] = bytes[src_index];
            } else if (src_index == size) {
                chunk[i] = 0x80u;
            }
        }
        if (block_index == (total_blocks - 1u)) {
            chunk[56] = (uint8_t)(bit_length >> 56);
            chunk[57] = (uint8_t)(bit_length >> 48);
            chunk[58] = (uint8_t)(bit_length >> 40);
            chunk[59] = (uint8_t)(bit_length >> 32);
            chunk[60] = (uint8_t)(bit_length >> 24);
            chunk[61] = (uint8_t)(bit_length >> 16);
            chunk[62] = (uint8_t)(bit_length >> 8);
            chunk[63] = (uint8_t)bit_length;
        }

        for (i = 0u; i < 16u; ++i) {
            words[i] =
                ((uint32_t)chunk[i * 4u] << 24) |
                ((uint32_t)chunk[i * 4u + 1u] << 16) |
                ((uint32_t)chunk[i * 4u + 2u] << 8) |
                (uint32_t)chunk[i * 4u + 3u];
        }
        for (i = 16u; i < 64u; ++i) {
            uint32_t s0 =
                hala_visualization_2d__sha256_rotr32(words[i - 15u], 7u) ^
                hala_visualization_2d__sha256_rotr32(words[i - 15u], 18u) ^
                (words[i - 15u] >> 3u);
            uint32_t s1 =
                hala_visualization_2d__sha256_rotr32(words[i - 2u], 17u) ^
                hala_visualization_2d__sha256_rotr32(words[i - 2u], 19u) ^
                (words[i - 2u] >> 10u);
            words[i] = words[i - 16u] + s0 + words[i - 7u] + s1;
        }

        a = state[0];
        b = state[1];
        c = state[2];
        d = state[3];
        e = state[4];
        f = state[5];
        g = state[6];
        h = state[7];

        for (i = 0u; i < 64u; ++i) {
            uint32_t s1 = hala_visualization_2d__sha256_rotr32(e, 6u) ^
                          hala_visualization_2d__sha256_rotr32(e, 11u) ^
                          hala_visualization_2d__sha256_rotr32(e, 25u);
            uint32_t choice = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + s1 + choice + round_constants[i] + words[i];
            uint32_t s0 = hala_visualization_2d__sha256_rotr32(a, 2u) ^
                          hala_visualization_2d__sha256_rotr32(a, 13u) ^
                          hala_visualization_2d__sha256_rotr32(a, 22u);
            uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = s0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    for (output_index = 0u; output_index < 8u; ++output_index) {
        uint32_t word = state[output_index];
        uint32_t nibble_index;
        for (nibble_index = 0u; nibble_index < 8u; ++nibble_index) {
            uint32_t shift = 28u - (nibble_index * 4u);
            digest_hex[(output_index * 8u) + nibble_index] =
                hex_digits[(word >> shift) & 0x0fu];
        }
    }
    digest_hex[64] = '\0';
}

static hala_status_t hala_visualization_2d__read_text_file(
    const char* path,
    char**      out_text,
    size_t*     out_size)
{
    FILE* file = NULL;
    long size;
    char* text = NULL;
    size_t read_size = 0u;

    HALA_CHECK_PTR(path);
    HALA_CHECK_PTR(out_text);
    HALA_CHECK_PTR(out_size);

    file = fopen(path, "rb");
    if (file == NULL) {
        return HALA_ERR_IO;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return HALA_ERR_IO;
    }
    size = ftell(file);
    if (size < 0) {
        fclose(file);
        return HALA_ERR_IO;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return HALA_ERR_IO;
    }

    text = (char*)hala_alloc((size_t)size + 1u);
    if (text == NULL) {
        fclose(file);
        return HALA_ERR_ALLOC;
    }
    if (size > 0) {
        read_size = fread(text, 1u, (size_t)size, file);
        if (read_size != (size_t)size) {
            hala_free(text);
            fclose(file);
            return HALA_ERR_IO;
        }
    }
    text[size] = '\0';
    fclose(file);

    *out_text = text;
    *out_size = (size_t)size;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_blob_file(
    const char* path,
    const void* data,
    size_t      size)
{
    FILE* file = NULL;
    hala_status_t status;

    HALA_CHECK_PTR(path);
    HALA_CHECK_ARG(size == 0u || data != NULL);

    status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    if (size > 0u && fwrite(data, 1u, size, file) != size) {
        status = HALA_ERR_IO;
    }
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__extract_json_string_field(
    const char* text,
    const char* field,
    char*       out_value,
    size_t      out_capacity)
{
    char needle[64];
    const char* cursor;
    const char* start;
    const char* end;
    size_t length;

    HALA_CHECK_PTR(text);
    HALA_CHECK_PTR(field);
    HALA_CHECK_PTR(out_value);
    HALA_CHECK_ARG(out_capacity > 0u);

    if (snprintf(needle, sizeof(needle), "\"%s\"", field) < 0) {
        return HALA_ERR_IO;
    }
    cursor = strstr(text, needle);
    if (cursor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    cursor = strchr(cursor + strlen(needle), ':');
    if (cursor == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    start = strchr(cursor, '"');
    if (start == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    start += 1;
    end = strchr(start, '"');
    if (end == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    length = (size_t)(end - start);
    HALA_CHECK_ARG(length < out_capacity);
    memcpy(out_value, start, length);
    out_value[length] = '\0';
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__fill_asset_manifest_entry_from_root(
    const char*                                   asset_root,
    const hala_visualization_2d_archive_asset_info_t* info,
    hala_visualization_2d_asset_manifest_entry_t* entry)
{
    char source_path[1024];
    char* asset_text = NULL;
    size_t asset_size = 0u;
    hala_status_t status;

    HALA_CHECK_PTR(asset_root);
    HALA_CHECK_PTR(info);
    HALA_CHECK_PTR(entry);

    memset(entry, 0, sizeof(*entry));
    hala_visualization_2d__copy_name(entry->asset_name, info->asset_name);

    status = hala_visualization_2d__join_path(source_path, sizeof(source_path), asset_root, info->file_name);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__read_text_file(source_path, &asset_text, &asset_size);
    if (status != HALA_OK) {
        return status;
    }

    hala_visualization_2d__copy_text(entry->asset_path, sizeof(entry->asset_path), source_path);
    if (hala_visualization_2d__extract_json_string_field(
            asset_text,
            "version",
            entry->version,
            sizeof(entry->version)) != HALA_OK &&
        hala_visualization_2d__extract_json_string_field(
            asset_text,
            "version_tag",
            entry->version,
            sizeof(entry->version)) != HALA_OK)
    {
        hala_visualization_2d__copy_name(entry->version, HALA_VISUALIZATION_2D_VERSION_TAG);
    }
    hala_visualization_2d__sha256_hex(asset_text, asset_size, entry->digest);
    hala_free(asset_text);
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__asset_manifest_prepare(void)
{
    char asset_root[1024];
    hala_status_t status;
    uint32_t i;

    if (s_hala_visualization_2d_asset_manifest_ready) {
        return HALA_OK;
    }

    status = hala_visualization_2d__locate_asset_root(asset_root, sizeof(asset_root));
    if (status != HALA_OK) {
        return status;
    }

    memset(s_hala_visualization_2d_asset_manifest, 0, sizeof(s_hala_visualization_2d_asset_manifest));
    for (i = 0u; i < HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT; ++i) {
        status = hala_visualization_2d__fill_asset_manifest_entry_from_root(
            asset_root,
            &s_hala_visualization_2d_archive_assets[i],
            &s_hala_visualization_2d_asset_manifest[i]);
        if (status != HALA_OK) {
            memset(s_hala_visualization_2d_asset_manifest, 0, sizeof(s_hala_visualization_2d_asset_manifest));
            return status;
        }
    }

    s_hala_visualization_2d_asset_manifest_ready = true;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__workflow_bundle_cache_prepare(bool public_only)
{
    const hala_visualization_2d_foundation_packet_t* packet;
    hala_visualization_2d_workflow_bundle_t* cache = NULL;
    uint32_t* cache_count = NULL;
    bool* ready = NULL;
    uint32_t i;
    uint32_t out_index;

    if (public_only) {
        if (s_hala_visualization_2d_public_workflow_bundles_ready) {
            return HALA_OK;
        }
        cache = s_hala_visualization_2d_public_workflow_bundles;
        cache_count = &s_hala_visualization_2d_public_workflow_bundle_count;
        ready = &s_hala_visualization_2d_public_workflow_bundles_ready;
    } else {
        if (s_hala_visualization_2d_all_workflow_bundles_ready) {
            return HALA_OK;
        }
        cache = s_hala_visualization_2d_all_workflow_bundles;
        cache_count = &s_hala_visualization_2d_all_workflow_bundle_count;
        ready = &s_hala_visualization_2d_all_workflow_bundles_ready;
    }

    packet = hala_visualization_2d__foundation_packet_view_internal();
    HALA_CHECK_ARG(packet != NULL);

    memset(cache, 0, sizeof(s_hala_visualization_2d_all_workflow_bundles));
    *cache_count = 0u;
    out_index = 0u;
    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];

        if (public_only && !sample->public_example) {
            continue;
        }
        HALA_CHECK_ARG(out_index < HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES);
        HALA_CHECK(hala_visualization_2d_acceptance_sample_workflow_bundle_init(
            sample->sample_id,
            0u,
            NULL,
            NULL,
            &cache[out_index]));
        out_index += 1u;
    }

    *cache_count = out_index;
    *ready = true;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__regression_sample_pack_cache_prepare(bool public_only)
{
    const hala_visualization_2d_foundation_packet_t* packet;
    hala_visualization_2d_regression_sample_pack_t* cache = NULL;
    uint32_t* cache_count = NULL;
    bool* ready = NULL;
    uint32_t i;
    uint32_t out_index;

    if (public_only) {
        if (s_hala_visualization_2d_public_regression_sample_packs_ready) {
            return HALA_OK;
        }
        cache = s_hala_visualization_2d_public_regression_sample_packs;
        cache_count = &s_hala_visualization_2d_public_regression_sample_pack_count;
        ready = &s_hala_visualization_2d_public_regression_sample_packs_ready;
    } else {
        if (s_hala_visualization_2d_all_regression_sample_packs_ready) {
            return HALA_OK;
        }
        cache = s_hala_visualization_2d_all_regression_sample_packs;
        cache_count = &s_hala_visualization_2d_all_regression_sample_pack_count;
        ready = &s_hala_visualization_2d_all_regression_sample_packs_ready;
    }

    packet = hala_visualization_2d__foundation_packet_view_internal();
    HALA_CHECK_ARG(packet != NULL);

    memset(cache, 0, sizeof(s_hala_visualization_2d_all_regression_sample_packs));
    *cache_count = 0u;
    out_index = 0u;
    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];

        if (public_only && !sample->public_example) {
            continue;
        }
        HALA_CHECK_ARG(out_index < HALA_VISUALIZATION_2D_MAX_ACCEPTANCE_SAMPLES);
        HALA_CHECK(hala_visualization_2d_acceptance_sample_regression_sample_pack_init(
            sample->sample_id,
            0u,
            NULL,
            NULL,
            &cache[out_index]));
        out_index += 1u;
    }

    *cache_count = out_index;
    *ready = true;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__workspace_surface_record_cache_prepare(bool public_only)
{
    const hala_visualization_2d_foundation_packet_t* packet;
    const hala_visualization_2d_workspace_entry_t* workspace_entry;
    const hala_visualization_2d_acceptance_sample_t* workspace_sample;
    hala_visualization_2d_workspace_surface_record_t* cache = NULL;
    uint32_t* cache_count = NULL;
    bool* ready = NULL;

    if (public_only) {
        if (s_hala_visualization_2d_public_workspace_surface_records_ready) {
            return HALA_OK;
        }
        cache = s_hala_visualization_2d_public_workspace_surface_records;
        cache_count = &s_hala_visualization_2d_public_workspace_surface_record_count;
        ready = &s_hala_visualization_2d_public_workspace_surface_records_ready;
    } else {
        if (s_hala_visualization_2d_all_workspace_surface_records_ready) {
            return HALA_OK;
        }
        cache = s_hala_visualization_2d_all_workspace_surface_records;
        cache_count = &s_hala_visualization_2d_all_workspace_surface_record_count;
        ready = &s_hala_visualization_2d_all_workspace_surface_records_ready;
    }

    packet = hala_visualization_2d__foundation_packet_view_internal();
    workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    HALA_CHECK_ARG(packet != NULL);
    HALA_CHECK_ARG(workspace_entry != NULL);

    workspace_sample = hala_visualization_2d__workspace_surface_sample(packet, public_only);
    HALA_CHECK_ARG(workspace_sample != NULL);

    memset(cache, 0, sizeof(s_hala_visualization_2d_all_workspace_surface_records));
    hala_visualization_2d__set_workspace_surface_record(
        &cache[0],
        "acceptance_report",
        "visualization_2d_acceptance_report",
        workspace_sample->sample_id,
        "visual_regression_gallery/acceptance_report.json",
        NULL);
    hala_visualization_2d__set_workspace_surface_record(
        &cache[1],
        "gallery_entry",
        "visualization_2d_gallery_entry",
        workspace_sample->sample_id,
        "visual_regression_gallery/gallery_entry.json",
        NULL);
    hala_visualization_2d__set_workspace_surface_record(
        &cache[2],
        "preview_surface",
        "visualization_2d_preview_surface",
        workspace_sample->sample_id,
        workspace_entry->preview_surface.asset_path,
        workspace_entry->preview_surface.surface_id);
    hala_visualization_2d__set_workspace_surface_record(
        &cache[3],
        "result_object_package",
        "visualization_2d_result_object_package",
        workspace_sample->sample_id,
        "visualization_result_object_pack/plot_result_package.json",
        NULL);
    hala_visualization_2d__set_workspace_surface_record(
        &cache[4],
        "scene_cache_package",
        "visualization_2d_scene_cache_package",
        workspace_sample->sample_id,
        "render_scene_cache_pack/plot_scene_cache.json",
        NULL);
    hala_visualization_2d__set_workspace_surface_record(
        &cache[5],
        "template_validation_report",
        "visualization_2d_template_validation_report",
        workspace_sample->sample_id,
        "validation/template_validation_report.json",
        NULL);

    *cache_count = HALA_VISUALIZATION_2D_MAX_WORKSPACE_SURFACE_RECORDS;
    *ready = true;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__workspace_archive_manifest_cache_prepare(bool public_only)
{
    static const struct {
        const char* key;
        const char* value;
    } workspace_assets[] = {
        { "workspace_entry", "workspace_entry.json" },
        { "workspace_records", "workspace_records.json" }
    };
    static const struct {
        const char* key;
        const char* value;
    } metadata_assets[] = {
        { "asset_manifest", "asset_manifest.json" },
        { "formal_objects", "formal_objects.json" },
        { "foundation_manifest", "foundation_manifest.json" },
        { "foundation_packet", "foundation_packet.json" },
        { "foundation_readiness", "foundation_readiness.json" },
        { "foundation_asset_validation_summary", "foundation_asset_validation_summary.json" },
        { "frozen_asset_alignment_report", "frozen_asset_alignment_report.json" },
        { "phase_progression", "phase_progression.json" },
        { "first_usable_readiness_report", "first_usable_readiness_report.json" },
        { "stage_deliverables", "stage_deliverables.json" },
        { "template_assets", "template_assets.json" }
    };
    static const struct {
        const char* key;
        const char* value;
    } workspace_surface_assets[] = {
        { "chart_object", "visualization_result_object_pack/chart_object.json" },
        { "result_description_card", "visualization_result_object_pack/result_description_card.json" },
        { "plot_result_package", "visualization_result_object_pack/plot_result_package.json" },
        { "axis_config_table", "render_scene_cache_pack/axis_config_table.json" },
        { "series_style_archive", "render_scene_cache_pack/series_style_archive.json" },
        { "template_validation_report", "validation/template_validation_report.json" },
        { "plot_scene_cache", "render_scene_cache_pack/plot_scene_cache.json" },
        { "acceptance_report", "visual_regression_gallery/acceptance_report.json" },
        { "plot_preview_svg", "visual_regression_gallery/plot_preview.svg" },
        { "gallery_entry", "visual_regression_gallery/gallery_entry.json" }
    };
    const hala_visualization_2d_foundation_packet_t* packet;
    const hala_visualization_2d_acceptance_sample_t* workspace_sample;
    const hala_visualization_2d_workflow_bundle_t* workflow_bundles;
    const hala_visualization_2d_regression_sample_pack_t* sample_packs;
    hala_visualization_2d_workspace_archive_manifest_t* manifest = NULL;
    bool* ready = NULL;
    uint32_t workflow_bundle_count = 0u;
    uint32_t sample_pack_count = 0u;
    uint32_t i;

    if (public_only) {
        if (s_hala_visualization_2d_public_workspace_archive_manifest_ready) {
            return HALA_OK;
        }
        manifest = &s_hala_visualization_2d_public_workspace_archive_manifest;
        ready = &s_hala_visualization_2d_public_workspace_archive_manifest_ready;
    } else {
        if (s_hala_visualization_2d_all_workspace_archive_manifest_ready) {
            return HALA_OK;
        }
        manifest = &s_hala_visualization_2d_all_workspace_archive_manifest;
        ready = &s_hala_visualization_2d_all_workspace_archive_manifest_ready;
    }

    packet = hala_visualization_2d__foundation_packet_view_internal();
    HALA_CHECK_ARG(packet != NULL);
    HALA_CHECK(hala_visualization_2d__workspace_surface_record_cache_prepare(public_only));
    HALA_CHECK(hala_visualization_2d__workflow_bundle_cache_prepare(public_only));
    HALA_CHECK(hala_visualization_2d__regression_sample_pack_cache_prepare(public_only));

    if (public_only) {
        workflow_bundles = s_hala_visualization_2d_public_workflow_bundles;
        workflow_bundle_count = s_hala_visualization_2d_public_workflow_bundle_count;
        sample_packs = s_hala_visualization_2d_public_regression_sample_packs;
        sample_pack_count = s_hala_visualization_2d_public_regression_sample_pack_count;
    } else {
        workflow_bundles = s_hala_visualization_2d_all_workflow_bundles;
        workflow_bundle_count = s_hala_visualization_2d_all_workflow_bundle_count;
        sample_packs = s_hala_visualization_2d_all_regression_sample_packs;
        sample_pack_count = s_hala_visualization_2d_all_regression_sample_pack_count;
    }
    HALA_CHECK_ARG(
        hala_visualization_2d_workspace_surface_record_count(public_only) ==
        HALA_VISUALIZATION_2D_MAX_WORKSPACE_SURFACE_RECORDS);
    workspace_sample = hala_visualization_2d__workspace_surface_sample(packet, public_only);
    HALA_CHECK_ARG(workspace_sample != NULL);

    memset(manifest, 0, sizeof(*manifest));
    hala_visualization_2d__copy_name(
        manifest->object_type,
        "hala.visualization_2d_workspace_archive_manifest");
    hala_visualization_2d__copy_text(
        manifest->packet,
        sizeof(manifest->packet),
        packet->packet);
    manifest->stage = packet->stage;
    manifest->schema_version = HALA_VISUALIZATION_2D_SCHEMA_VERSION;
    hala_visualization_2d__copy_name(manifest->version_tag, packet->version_tag);
    hala_visualization_2d__copy_asset(
        manifest->archive_manifest_asset,
        "archive_manifest.json");
    manifest->public_only = public_only;
    hala_visualization_2d__copy_id(
        manifest->workspace_surface_sample_id,
        workspace_sample->sample_id);

    for (i = 0u; i < (uint32_t)(sizeof(workspace_assets) / sizeof(workspace_assets[0])); ++i) {
        hala_visualization_2d__copy_asset_binding(
            &manifest->workspace_assets[i],
            workspace_assets[i].key,
            workspace_assets[i].value);
    }
    manifest->workspace_asset_count =
        (uint32_t)(sizeof(workspace_assets) / sizeof(workspace_assets[0]));

    for (i = 0u; i < workflow_bundle_count; ++i) {
        char relative_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
        (void)snprintf(
            relative_path,
            sizeof(relative_path),
            "workflow_bundles/%s.json",
            workflow_bundles[i].sample_id);
        hala_visualization_2d__copy_asset_binding(
            &manifest->workflow_bundle_assets[i],
            workflow_bundles[i].sample_id,
            relative_path);
    }
    manifest->workflow_bundle_asset_count = workflow_bundle_count;

    for (i = 0u; i < sample_pack_count; ++i) {
        char sample_pack_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
        char sample_root[HALA_VISUALIZATION_2D_PATH_CAPACITY];
        hala_visualization_2d__copy_id(
            manifest->archived_sample_ids[i],
            sample_packs[i].sample_id);
        (void)snprintf(
            sample_pack_path,
            sizeof(sample_pack_path),
            "sample_packs/%s.json",
            sample_packs[i].sample_id);
        (void)snprintf(
            sample_root,
            sizeof(sample_root),
            "samples/%s",
            sample_packs[i].sample_id);
        hala_visualization_2d__copy_asset_binding(
            &manifest->sample_pack_assets[i],
            sample_packs[i].sample_id,
            sample_pack_path);
        hala_visualization_2d__copy_asset_binding(
            &manifest->sample_archive_roots[i],
            sample_packs[i].sample_id,
            sample_root);
    }
    manifest->archived_sample_id_count = sample_pack_count;
    manifest->sample_pack_asset_count = sample_pack_count;
    manifest->sample_archive_root_count = sample_pack_count;

    for (i = 0u; i < (uint32_t)(sizeof(workspace_surface_assets) / sizeof(workspace_surface_assets[0])); ++i) {
        hala_visualization_2d__copy_asset_binding(
            &manifest->workspace_surface_assets[i],
            workspace_surface_assets[i].key,
            workspace_surface_assets[i].value);
    }
    manifest->workspace_surface_asset_count =
        (uint32_t)(sizeof(workspace_surface_assets) / sizeof(workspace_surface_assets[0]));

    for (i = 0u; i < (uint32_t)(sizeof(metadata_assets) / sizeof(metadata_assets[0])); ++i) {
        hala_visualization_2d__copy_asset_binding(
            &manifest->metadata_assets[i],
            metadata_assets[i].key,
            metadata_assets[i].value);
    }
    manifest->metadata_asset_count =
        (uint32_t)(sizeof(metadata_assets) / sizeof(metadata_assets[0]));

    for (i = 0u; i < HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT; ++i) {
        char relative_path[HALA_VISUALIZATION_2D_PATH_CAPACITY];
        (void)snprintf(
            relative_path,
            sizeof(relative_path),
            "assets/%s",
            s_hala_visualization_2d_archive_assets[i].file_name);
        hala_visualization_2d__copy_asset_binding(
            &manifest->governance_assets[i],
            s_hala_visualization_2d_archive_assets[i].asset_name,
            relative_path);
    }
    manifest->governance_asset_count = HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT;

    manifest->archive_entry_count =
        manifest->governance_asset_count +
        manifest->metadata_asset_count +
        manifest->workspace_asset_count +
        manifest->workflow_bundle_asset_count +
        manifest->sample_pack_asset_count +
        manifest->sample_archive_root_count +
        manifest->workspace_surface_asset_count;
    *ready = true;
    return HALA_OK;
}

static const hala_visualization_2d_asset_manifest_entry_t* hala_visualization_2d__asset_manifest_entry_find_internal(
    const char* asset_name)
{
    uint32_t i;

    if (asset_name == NULL || hala_visualization_2d__asset_manifest_prepare() != HALA_OK) {
        return NULL;
    }

    for (i = 0u; i < HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT; ++i) {
        if (hala_visualization_2d__streq(s_hala_visualization_2d_asset_manifest[i].asset_name, asset_name)) {
            return &s_hala_visualization_2d_asset_manifest[i];
        }
    }
    return NULL;
}

static hala_status_t hala_visualization_2d__write_literal(FILE* file, const char* text)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(text);
    if (fputs(text, file) == EOF) {
        return HALA_ERR_IO;
    }
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_escaped(FILE* file, const char* text)
{
    const unsigned char* cursor;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(text);
    for (cursor = (const unsigned char*)text; *cursor != '\0'; ++cursor) {
        switch (*cursor) {
            case '\\':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "\\\\"));
                break;
            case '"':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "\\\""));
                break;
            case '\n':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "\\n"));
                break;
            case '\r':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "\\r"));
                break;
            case '\t':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "\\t"));
                break;
            default:
                if (*cursor < 0x20u) {
                    if (fprintf(file, "\\u%04x", (unsigned int)(*cursor)) < 0) {
                        return HALA_ERR_IO;
                    }
                } else if (fputc((int)(*cursor), file) == EOF) {
                    return HALA_ERR_IO;
                }
                break;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_svg_escaped(FILE* file, const char* text)
{
    const unsigned char* cursor;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(text);
    for (cursor = (const unsigned char*)text; *cursor != '\0'; ++cursor) {
        switch (*cursor) {
            case '&':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "&amp;"));
                break;
            case '<':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "&lt;"));
                break;
            case '>':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "&gt;"));
                break;
            case '"':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "&quot;"));
                break;
            case '\'':
                HALA_CHECK(hala_visualization_2d__write_literal(file, "&#39;"));
                break;
            default:
                if (fputc((int)(*cursor), file) == EOF) {
                    return HALA_ERR_IO;
                }
                break;
        }
    }
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_string(FILE* file, const char* text)
{
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\""));
    HALA_CHECK(hala_visualization_2d__write_json_escaped(file, (text != NULL) ? text : ""));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\""));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_bool(FILE* file, bool value)
{
    return hala_visualization_2d__write_literal(file, value ? "true" : "false");
}

static hala_status_t hala_visualization_2d__write_json_number(FILE* file, double value)
{
    HALA_CHECK_PTR(file);
    if (isnan(value) != 0) {
        return hala_visualization_2d__write_json_string(file, "nan");
    }
    if (isinf(value) != 0) {
        return hala_visualization_2d__write_json_string(file, (value > 0.0) ? "inf" : "-inf");
    }
    if (fprintf(file, "%.17g", value) < 0) {
        return HALA_ERR_IO;
    }
    return HALA_OK;
}

static const char* hala_visualization_2d__plot_kind_name(hala_visualization_2d_plot_kind_t plot_kind)
{
    switch (plot_kind) {
        case HALA_VISUALIZATION_2D_PLOT_LINE: return "line";
        case HALA_VISUALIZATION_2D_PLOT_SCATTER: return "scatter";
        case HALA_VISUALIZATION_2D_PLOT_BAR: return "bar";
        case HALA_VISUALIZATION_2D_PLOT_HISTOGRAM: return "histogram";
        case HALA_VISUALIZATION_2D_PLOT_CONTOUR: return "contour";
        case HALA_VISUALIZATION_2D_PLOT_HEATMAP: return "heatmap";
        default: return "line";
    }
}

static const char* hala_visualization_2d__axis_scale_name(hala_visualization_2d_axis_scale_t scale)
{
    switch (scale) {
        case HALA_VISUALIZATION_2D_AXIS_LINEAR: return "linear";
        case HALA_VISUALIZATION_2D_AXIS_LOG10: return "log10";
        case HALA_VISUALIZATION_2D_AXIS_SYMLOG: return "symlog";
        case HALA_VISUALIZATION_2D_AXIS_CATEGORY: return "category";
        default: return "linear";
    }
}

static const char* hala_visualization_2d__line_style_name(hala_visualization_2d_line_style_t line_style)
{
    switch (line_style) {
        case HALA_VISUALIZATION_2D_LINE_SOLID: return "solid";
        case HALA_VISUALIZATION_2D_LINE_DASH: return "dash";
        case HALA_VISUALIZATION_2D_LINE_DOT: return "dot";
        case HALA_VISUALIZATION_2D_LINE_DASH_DOT: return "dash_dot";
        case HALA_VISUALIZATION_2D_LINE_STEM: return "stem";
        default: return "solid";
    }
}

static const char* hala_visualization_2d__stage_name(hala_visualization_2d_stage_t stage)
{
    switch (stage) {
        case HALA_VISUALIZATION_2D_STAGE_FOUNDATION_FROZEN: return "foundation_frozen";
        case HALA_VISUALIZATION_2D_STAGE_FIRST_USABLE_CAPABILITY: return "first_usable_capability";
        case HALA_VISUALIZATION_2D_STAGE_CROSS_MODULE_COORDINATION: return "cross_module_coordination";
        case HALA_VISUALIZATION_2D_STAGE_PERFORMANCE_CLOSURE: return "performance_closure";
        default: return "unknown";
    }
}

static const char* hala_visualization_2d__commitment_name(hala_visualization_2d_commitment_t commitment)
{
    switch (commitment) {
        case HALA_VISUALIZATION_2D_COMMITMENT_PUBLIC_MAINLINE: return "public_mainline";
        case HALA_VISUALIZATION_2D_COMMITMENT_INTERNAL_VALIDATION: return "internal_validation";
        default: return "unknown";
    }
}

static const char* hala_visualization_2d__gate_dimension_name(hala_visualization_2d_gate_dimension_t dimension)
{
    switch (dimension) {
        case HALA_VISUALIZATION_2D_GATE_FUNCTIONAL_COMPLETENESS: return "functional_completeness";
        case HALA_VISUALIZATION_2D_GATE_NUMERICAL_STABILITY: return "numerical_stability";
        case HALA_VISUALIZATION_2D_GATE_PERFORMANCE_CEILING: return "performance_ceiling";
        default: return "unknown";
    }
}

static hala_status_t hala_visualization_2d__dense_value_as_f64(
    const hala_dense_desc_t* desc,
    uint32_t                 index,
    double*                  out_value)
{
    const uint8_t* base;
    const uint8_t* item;

    HALA_CHECK_PTR(desc);
    HALA_CHECK_PTR(out_value);
    HALA_CHECK_PTR(desc->data);
    HALA_CHECK_ARG(desc->numel >= 0);
    HALA_CHECK_ARG((int64_t)index < desc->numel);

    base = (const uint8_t*)desc->data + (size_t)desc->byte_offset;
    item = base + ((size_t)index * (size_t)desc->elem_size);
    switch (desc->scalar_type) {
        case HALA_SCALAR_F32:
            *out_value = (double)(*(const float*)item);
            return HALA_OK;
        case HALA_SCALAR_F64:
            *out_value = *(const double*)item;
            return HALA_OK;
        case HALA_SCALAR_I32:
        case HALA_SCALAR_IDX32:
            *out_value = (double)(*(const int32_t*)item);
            return HALA_OK;
        case HALA_SCALAR_I64:
        case HALA_SCALAR_IDX64:
            *out_value = (double)(*(const int64_t*)item);
            return HALA_OK;
        case HALA_SCALAR_U8:
            *out_value = (double)(*(const uint8_t*)item);
            return HALA_OK;
        case HALA_SCALAR_BOOL:
            *out_value = (*(const bool*)item) ? 1.0 : 0.0;
            return HALA_OK;
        default:
            return HALA_ERR_DTYPE;
    }
}

static hala_status_t hala_visualization_2d__write_json_dense_vector(
    FILE*                    file,
    const hala_dense_desc_t* desc)
{
    uint32_t i;

    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < (uint32_t)desc->numel; ++i) {
        double value;
        HALA_CHECK(hala_visualization_2d__dense_value_as_f64(desc, i, &value));
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_number(file, value));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_id_array(
    FILE*      file,
    const char items[][HALA_VISUALIZATION_2D_ID_CAPACITY],
    uint32_t   count)
{
    uint32_t i;

    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_asset_array(
    FILE*      file,
    const char items[][HALA_VISUALIZATION_2D_PATH_CAPACITY],
    uint32_t   count)
{
    uint32_t i;

    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_name_array(
    FILE*      file,
    const char items[][HALA_VISUALIZATION_2D_NAME_CAPACITY],
    uint32_t   count)
{
    uint32_t i;

    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_text_array(
    FILE*      file,
    const char items[][HALA_VISUALIZATION_2D_TEXT_CAPACITY],
    uint32_t   count)
{
    uint32_t i;

    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_cstr_array(
    FILE*             file,
    const char* const* items,
    uint32_t          count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(items);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_diagnostic_context_json(
    FILE*                                           file,
    const hala_visualization_2d_diagnostic_record_t* diagnostic)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(diagnostic);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{"));
    for (i = 0u; i < diagnostic->context_count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, diagnostic->context[i].key));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, diagnostic->context[i].value));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_diagnostic_json(
    FILE*                                           file,
    const hala_visualization_2d_diagnostic_record_t* diagnostic)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(diagnostic);

    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\"code\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, diagnostic->code));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"severity\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, diagnostic->severity));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"message\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, diagnostic->message));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"context\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_context_json(file, diagnostic));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_diagnostic_array(
    FILE*                                             file,
    const hala_visualization_2d_diagnostic_record_t* diagnostics,
    uint32_t                                          count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    if (count > 0u) {
        HALA_CHECK_PTR(diagnostics);
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_diagnostic_json(file, &diagnostics[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_asset_binding_object(
    FILE*                                       file,
    const hala_visualization_2d_asset_binding_t* items,
    uint32_t                                    count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{"));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i].key));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i].value));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_json_alignment_object(
    FILE*                                           file,
    const hala_visualization_2d_alignment_entry_t*  items,
    uint32_t                                        count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{"));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i].key));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, items[i].value));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_acceptance_sample_json(
    FILE*                                         file,
    const hala_visualization_2d_acceptance_sample_t* sample)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(sample);

    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(sample->stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scenario\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->scenario));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->workflow_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"sample_builder_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->sample_builder_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"render_strategy_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->render_strategy_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"peak_render_time_ms\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, sample->peak_render_time_ms));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"regression_pass_rate\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, sample->regression_pass_rate));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"expected_diagnostic_tags\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        sample->expected_diagnostic_tags,
        sample->expected_diagnostic_tag_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(sample->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_example\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, sample->public_example));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_series_binding_json(
    FILE*                                      file,
    const hala_visualization_2d_series_binding_t* binding)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(binding);

    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"series_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, binding->series_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"label\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, binding->label));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"point_count\": "));
    if (fprintf(file, "%u", binding->point_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"observation_count\": "));
    if (fprintf(file, "%u", binding->observation_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"finite_observation_count\": "));
    if (fprintf(file, "%u", binding->finite_observation_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"validation_status\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_status_name(binding->validation_status)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"x_values\": "));
    HALA_CHECK(hala_visualization_2d__write_json_dense_vector(file, &binding->x_values));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"y_values\": "));
    HALA_CHECK(hala_visualization_2d__write_json_dense_vector(file, &binding->y_values));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        binding->diagnostics,
        binding->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_chart_object_json(
    FILE*                                    file,
    const hala_visualization_2d_chart_object_t* chart)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(chart);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"chart_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, chart->chart_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"display_name\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, chart->display_name));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"chart_kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__plot_kind_name(chart->plot_kind)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"x_axis_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, chart->x_axis_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"y_axis_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, chart->y_axis_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        chart->integration_targets,
        chart->integration_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"shared_runtime_alignment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        chart->shared_runtime_alignment,
        chart->shared_runtime_alignment_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostic_tags\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, chart->diagnostic_tags, chart->diagnostic_tag_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        chart->diagnostics,
        chart->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"series_bindings\": ["));
    for (i = 0u; i < chart->series_count; ++i) {
        if (i == 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, "\n"));
        } else {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_series_binding_json(file, &chart->series[i]));
    }
    if (chart->series_count > 0u) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  "));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "],\n  \"schema_version\": "));
    if (fprintf(file, "%u", chart->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, chart->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_axis_config_table_json(
    FILE*                                         file,
    const hala_visualization_2d_axis_config_table_t* axis_table)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(axis_table);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"axis_table_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, axis_table->axis_table_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"x_label\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, axis_table->x_label));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"y_label\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, axis_table->y_label));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"x_scale\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__axis_scale_name(axis_table->x_scale)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"y_scale\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__axis_scale_name(axis_table->y_scale)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"x_limits\": "));
    if (axis_table->has_x_limits) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, axis_table->x_limits[0]));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, axis_table->x_limits[1]));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    } else {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "null"));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"y_limits\": "));
    if (axis_table->has_y_limits) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, axis_table->y_limits[0]));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, axis_table->y_limits[1]));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    } else {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "null"));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"grid_enabled\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, axis_table->grid_enabled));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"legend_enabled\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, axis_table->legend_enabled));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"tick_count\": "));
    if (fprintf(file, "%u", axis_table->tick_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"aspect_mode\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, axis_table->aspect_mode));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        axis_table->diagnostics,
        axis_table->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, axis_table->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", axis_table->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_style_archive_json(
    FILE*                                           file,
    const hala_visualization_2d_series_style_archive_t* archive)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(archive);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"archive_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, archive->archive_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"palette_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, archive->palette_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"entries\": ["));
    for (i = 0u; i < archive->entry_count; ++i) {
        const hala_visualization_2d_series_style_entry_t* entry = &archive->entries[i];
        if (i == 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, "\n"));
        } else {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_literal(file, "    {\"series_id\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entry->series_id));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"label\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entry->label));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"color_hex\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entry->color_hex));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"line_style\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__line_style_name(entry->line_style)));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"marker\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entry->marker));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"line_width\": "));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, entry->line_width));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"marker_size\": "));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, entry->marker_size));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"alpha\": "));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, entry->alpha));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"z_index\": "));
        if (fprintf(file, "%d", (int)entry->z_index) < 0) {
            return HALA_ERR_IO;
        }
        HALA_CHECK(hala_visualization_2d__write_literal(file, "}"));
    }
    if (archive->entry_count > 0u) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  "));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "],\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        archive->diagnostics,
        archive->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, archive->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", archive->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_result_description_card_json(
    FILE*                                               file,
    const hala_visualization_2d_result_description_card_t* card)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(card);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"result_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, card->result_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"title\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, card->title));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"summary\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, card->summary));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"interpretation\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, card->interpretation));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scenario\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, card->scenario));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"evidence_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, card->evidence_assets, card->evidence_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"runtime_alignment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        card->runtime_alignment,
        card->runtime_alignment_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        card->diagnostics,
        card->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, card->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", card->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_result_object_package_json(
    FILE*                                            file,
    const hala_visualization_2d_result_object_package_t* package)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(package);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"package_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, package->package_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"chart_object\": "));
    HALA_CHECK(hala_visualization_2d__write_chart_object_json(file, &package->chart_object));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"axis_config_table\": "));
    HALA_CHECK(hala_visualization_2d__write_axis_config_table_json(file, &package->axis_config_table));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"style_archive\": "));
    HALA_CHECK(hala_visualization_2d__write_style_archive_json(file, &package->style_archive));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"description_card\": "));
    HALA_CHECK(hala_visualization_2d__write_result_description_card_json(file, &package->description_card));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, package->workspace_targets, package->workspace_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        package->diagnostics,
        package->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, package->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"status\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_status_name(package->status)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", package->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_scene_cache_package_json(
    FILE*                                           file,
    const hala_visualization_2d_scene_cache_package_t* cache)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(cache);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"cache_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, cache->cache_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"chart_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, cache->chart_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"render_strategy_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, cache->render_strategy_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"allocator_group\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, cache->allocator_group));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"object_pool_name\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, cache->object_pool_name));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_budget_bytes\": "));
    if (fprintf(file, "%llu", (unsigned long long)cache->workspace_budget_bytes) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        cache->integration_targets,
        cache->integration_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        cache->diagnostics,
        cache->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"shared_pool\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, cache->shared_pool != NULL));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"shared_object_pool\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, cache->shared_object_pool != NULL));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, cache->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", cache->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_acceptance_gate_json(
    FILE*                                       file,
    const hala_visualization_2d_acceptance_gate_t* gate)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(gate);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n        \"gate_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, gate->gate_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n        \"dimension\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__gate_dimension_name(gate->dimension)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n        \"metric_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, gate->metric_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n        \"comparator\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, gate->comparator));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n        \"threshold\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, gate->threshold));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n        \"unit\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, gate->unit));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n        \"evidence_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, gate->evidence_assets, gate->evidence_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n      }"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_acceptance_report_json(
    FILE*                                         file,
    const hala_visualization_2d_acceptance_report_t* report)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(report);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"package_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, report->package_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"evaluations\": ["));
    for (i = 0u; i < report->evaluation_count; ++i) {
        if (i == 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, "\n"));
        } else {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_literal(file, "    {\n      \"gate\": "));
        HALA_CHECK(hala_visualization_2d__write_acceptance_gate_json(file, &report->evaluations[i].gate));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"measured_value\": "));
        HALA_CHECK(hala_visualization_2d__write_json_number(file, report->evaluations[i].measured_value));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"passed\": "));
        HALA_CHECK(hala_visualization_2d__write_json_bool(file, report->evaluations[i].passed));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n    }"));
    }
    if (report->evaluation_count > 0u) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  "));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "],\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        report->diagnostics,
        report->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"passed\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, report->passed));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/acceptance_report"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", HALA_VISUALIZATION_2D_SCHEMA_VERSION) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_workflow_bundle_json(
    FILE*                                       file,
    const hala_visualization_2d_workflow_bundle_t* bundle)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(bundle);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"workflow_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bundle->workflow_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"display_name\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bundle->display_name));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bundle->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scenario\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bundle->scenario));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reference_profile\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bundle->reference_profile));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"result_object_package_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/plot_result_package.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scene_cache_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "render_scene_cache_pack/plot_scene_cache.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_report_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/acceptance_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, bundle->integration_targets, bundle->integration_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        bundle->diagnostics,
        bundle->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"status\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_status_name(bundle->status)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bundle->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", bundle->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_governance_assets_json(FILE* file)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n    \"acceptance_gates\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_acceptance_gates"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"acceptance_samples\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_acceptance_samples"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"capability_commitments\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_capability_commitments"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"backflow_contract\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_backflow_contract"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"relationship_contracts\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_relationship_contracts"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"diagnostic_contracts\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_diagnostic_contracts"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"performance_baseline\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_performance_baseline"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"foundation_manifest\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_foundation_freeze_manifest"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  }"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_regression_sample_pack_json(
    FILE*                                                file,
    const hala_visualization_2d_regression_sample_pack_t* sample_pack,
    const hala_visualization_2d_acceptance_sample_t*      sample)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(sample_pack);
    HALA_CHECK_PTR(sample);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"pack_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample_pack->pack_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample_pack->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scenario\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample_pack->scenario));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample_pack->workflow_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reference_profile\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample_pack->reference_profile));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_example\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, sample_pack->public_example));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_bundle_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/workflow_bundle.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"result_object_package_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/plot_result_package.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scene_cache_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "render_scene_cache_pack/plot_scene_cache.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_report_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/acceptance_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"preview_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/plot_preview.svg"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"governance_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_governance_assets_json(file));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_sample\": "));
    HALA_CHECK(hala_visualization_2d__write_acceptance_sample_json(file, sample));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": "));
    HALA_CHECK(hala_visualization_2d__write_diagnostic_array(
        file,
        sample_pack->diagnostics,
        sample_pack->diagnostic_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"status\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_status_name(sample_pack->status)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample_pack->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", sample_pack->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_gallery_entry_json(
    FILE*                                            file,
    const hala_visualization_2d_result_object_package_t* package,
    bool                                             has_acceptance_report)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(package);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"object_type\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "hala.visualization_2d_gallery_entry"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"package_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, package->package_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scenario\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, package->description_card.scenario));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"title\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, package->description_card.title));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"preview_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/plot_preview.svg"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"template_validation_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "validation/template_validation_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, package->workspace_targets, package->workspace_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"evidence_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(
        file,
        package->description_card.evidence_assets,
        package->description_card.evidence_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_report_asset\": "));
    if (has_acceptance_report) {
        HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/acceptance_report.json"));
    } else {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "null"));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_sample_manifest_json(
    FILE*                                         file,
    const hala_visualization_2d_acceptance_sample_t* sample)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(sample);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"object_type\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "hala.visualization_2d_sample_manifest"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"sample\": "));
    HALA_CHECK(hala_visualization_2d__write_acceptance_sample_json(file, sample));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"package_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/plot_result_package.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scene_cache_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "render_scene_cache_pack/plot_scene_cache.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_bundle_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/workflow_bundle.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"regression_sample_pack_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/regression_sample_pack.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_report_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/acceptance_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"template_validation_report_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "validation/template_validation_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"preview_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/plot_preview.svg"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"governance_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_governance_assets_json(file));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_chart_object_file(
    const char*                                 path,
    const hala_visualization_2d_chart_object_t* chart)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_chart_object_json(file, chart);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_axis_config_table_file(
    const char*                                      path,
    const hala_visualization_2d_axis_config_table_t* axis_table)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_axis_config_table_json(file, axis_table);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_style_archive_file(
    const char*                                        path,
    const hala_visualization_2d_series_style_archive_t* archive)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_style_archive_json(file, archive);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_result_description_card_file(
    const char*                                          path,
    const hala_visualization_2d_result_description_card_t* card)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_result_description_card_json(file, card);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_result_object_package_file(
    const char*                                        path,
    const hala_visualization_2d_result_object_package_t* package)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_result_object_package_json(file, package);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_scene_cache_package_file(
    const char*                                         path,
    const hala_visualization_2d_scene_cache_package_t*  cache)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_scene_cache_package_json(file, cache);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_acceptance_report_file(
    const char*                                      path,
    const hala_visualization_2d_acceptance_report_t* report)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_acceptance_report_json(file, report);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_workflow_bundle_file(
    const char*                                    path,
    const hala_visualization_2d_workflow_bundle_t* bundle)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_workflow_bundle_json(file, bundle);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_regression_sample_pack_file(
    const char*                                          path,
    const hala_visualization_2d_regression_sample_pack_t* sample_pack,
    const hala_visualization_2d_acceptance_sample_t*      sample)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_regression_sample_pack_json(file, sample_pack, sample);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_gallery_entry_file(
    const char*                                        path,
    const hala_visualization_2d_result_object_package_t* package,
    bool                                             has_acceptance_report)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_gallery_entry_json(file, package, has_acceptance_report);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_sample_manifest_file(
    const char*                                         path,
    const hala_visualization_2d_acceptance_sample_t*    sample)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_sample_manifest_json(file, sample);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_archive_manifest_file(
    const char* path,
    const char* sample_id)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }

    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", HALA_VISUALIZATION_2D_SCHEMA_VERSION) < 0) {
        return hala_visualization_2d__close_file(file, HALA_ERR_IO);
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"archive_assets\": {\n    \"chart_object\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/chart_object.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"result_description_card\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/result_description_card.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"plot_result_package\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/plot_result_package.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"workflow_bundle\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/workflow_bundle.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"axis_config_table\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "render_scene_cache_pack/axis_config_table.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"series_style_archive\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "render_scene_cache_pack/series_style_archive.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"plot_scene_cache\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "render_scene_cache_pack/plot_scene_cache.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"acceptance_report\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/acceptance_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"template_validation_report\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "validation/template_validation_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"gallery_entry\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/gallery_entry.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"sample_manifest\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/sample_manifest.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"regression_sample_pack\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/regression_sample_pack.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"plot_preview\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/plot_preview.svg"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  },\n  \"governance_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_governance_assets_json(file));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return hala_visualization_2d__close_file(file, HALA_OK);
}

static hala_status_t hala_visualization_2d__write_formal_object_json(
    FILE*                                       file,
    const hala_visualization_2d_formal_object_t* object)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(object);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"object_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, object->object_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"display_name\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, object->display_name));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, object->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(object->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"required_by_workflows\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, object->required_by_workflows, object->required_workflow_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, object->integration_targets, object->integration_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_formal_object_array(
    FILE*                                        file,
    const hala_visualization_2d_formal_object_t* objects,
    uint32_t                                     count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_formal_object_json(file, &objects[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_formal_asset_pack_json(
    FILE*                                            file,
    const hala_visualization_2d_formal_asset_pack_t* pack)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(pack);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"pack_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, pack->pack_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, pack->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"contained_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, pack->contained_assets, pack->contained_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reuse_workflows\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, pack->reuse_workflows, pack->reuse_workflow_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(pack->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_formal_asset_pack_array(
    FILE*                                             file,
    const hala_visualization_2d_formal_asset_pack_t*  packs,
    uint32_t                                          count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_formal_asset_pack_json(file, &packs[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_workflow_contract_json(
    FILE*                                            file,
    const hala_visualization_2d_workflow_contract_t* contract)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(contract);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"workflow_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, contract->workflow_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"display_name\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, contract->display_name));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"required_objects\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, contract->required_objects, contract->required_object_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"outputs\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, contract->outputs, contract->output_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(contract->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reference_profile\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, contract->reference_profile));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_workflow_contract_array(
    FILE*                                              file,
    const hala_visualization_2d_workflow_contract_t*   contracts,
    uint32_t                                           count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_workflow_contract_json(file, &contracts[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_acceptance_gate_array(
    FILE*                                           file,
    const hala_visualization_2d_acceptance_gate_t*  gates,
    uint32_t                                        count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_acceptance_gate_json(file, &gates[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_acceptance_sample_array(
    FILE*                                             file,
    const hala_visualization_2d_acceptance_sample_t*  samples,
    uint32_t                                          count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_acceptance_sample_json(file, &samples[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_template_asset_json(
    FILE*                                           file,
    const hala_visualization_2d_template_asset_t*   asset)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(asset);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"template_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, asset->template_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scenario\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, asset->scenario));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, asset->workflow_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, asset->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(asset->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reference_profile\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, asset->reference_profile));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_example\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, asset->public_example));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_template_asset_array(
    FILE*                                             file,
    const hala_visualization_2d_template_asset_t*     assets,
    uint32_t                                          count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_template_asset_json(file, &assets[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_stage_deliverable_json(
    FILE*                                               file,
    const hala_visualization_2d_stage_deliverable_t*    deliverable)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(deliverable);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"deliverable_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, deliverable->deliverable_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"category\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, deliverable->category));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, deliverable->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(deliverable->stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(deliverable->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"audience\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, deliverable->audience, deliverable->audience_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_stage_deliverable_array(
    FILE*                                                 file,
    const hala_visualization_2d_stage_deliverable_t*      deliverables,
    uint32_t                                              count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_stage_deliverable_json(file, &deliverables[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_external_bridge_json(
    FILE*                                             file,
    const hala_visualization_2d_external_bridge_t*    bridge)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(bridge);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"bridge_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bridge->bridge_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"upstream\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bridge->upstream));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scope\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bridge->scope));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(bridge->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"replacement_plan\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bridge->replacement_plan));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"exit_condition\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, bridge->exit_condition));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_external_bridge_array(
    FILE*                                               file,
    const hala_visualization_2d_external_bridge_t*      bridges,
    uint32_t                                            count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_external_bridge_json(file, &bridges[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_external_bridge_plan_json(
    FILE*                                                  file,
    const hala_visualization_2d_external_bridge_plan_t*    plan)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(plan);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"bridge_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, plan->bridge_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"active_bridge\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, plan->active_bridge));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"scope\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, plan->scope, plan->scope_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"replacement_stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(plan->replacement_stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"exit_conditions\": "));
    HALA_CHECK(hala_visualization_2d__write_json_text_array(file, plan->exit_conditions, plan->exit_condition_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(plan->commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_whole_machine_commitment_json(
    FILE*                                                     file,
    const hala_visualization_2d_whole_machine_commitment_t*   commitment)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(commitment);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"entry_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, commitment->entry_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"current_commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(commitment->current_commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"delivery_stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(commitment->delivery_stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, commitment->integration_targets, commitment->integration_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"evidence_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, commitment->evidence_assets, commitment->evidence_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", commitment->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_whole_machine_route_json(
    FILE*                                                file,
    const hala_visualization_2d_whole_machine_route_t*   route)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(route);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"entry_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, route->entry_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"accepted_record_kinds\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, route->accepted_record_kinds, route->accepted_record_kind_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"required_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, route->required_assets, route->required_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"required_contract_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, route->required_contract_assets, route->required_contract_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"default_preview_asset\": "));
    if (route->default_preview_asset[0] == '\0') {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "null"));
    } else {
        HALA_CHECK(hala_visualization_2d__write_json_string(file, route->default_preview_asset));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"required_diagnostic_tags\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, route->required_diagnostic_tags, route->required_diagnostic_tag_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", route->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_whole_machine_route_array(
    FILE*                                                  file,
    const hala_visualization_2d_whole_machine_route_t*     routes,
    uint32_t                                               count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_whole_machine_route_json(file, &routes[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_foundation_packet_json(
    FILE*                                                 file,
    const hala_visualization_2d_foundation_packet_t*      packet)
{
    uint32_t stage_exit_count =
        (uint32_t)(sizeof(s_hala_visualization_2d_stage_exit_criteria) /
                   sizeof(s_hala_visualization_2d_stage_exit_criteria[0]));
    uint32_t public_sample_count =
        (uint32_t)(sizeof(s_hala_visualization_2d_public_sample_ids) /
                   sizeof(s_hala_visualization_2d_public_sample_ids[0]));

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(packet);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"packet\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, packet->packet));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, packet->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(packet->stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_capabilities\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, packet->public_capabilities, packet->public_capability_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"internal_validation_capabilities\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, packet->internal_validation_capabilities, packet->internal_validation_capability_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"formal_objects\": "));
    HALA_CHECK(hala_visualization_2d__write_formal_object_array(file, packet->formal_objects, packet->formal_object_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"formal_asset_packs\": "));
    HALA_CHECK(hala_visualization_2d__write_formal_asset_pack_array(file, packet->formal_asset_packs, packet->formal_asset_pack_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflows\": "));
    HALA_CHECK(hala_visualization_2d__write_workflow_contract_array(file, packet->workflows, packet->workflow_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_gates\": "));
    HALA_CHECK(hala_visualization_2d__write_acceptance_gate_array(file, packet->acceptance_gates, packet->acceptance_gate_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_samples\": "));
    HALA_CHECK(hala_visualization_2d__write_acceptance_sample_array(file, packet->acceptance_samples, packet->acceptance_sample_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"template_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_template_asset_array(file, packet->template_assets, packet->template_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage_deliverables\": "));
    HALA_CHECK(hala_visualization_2d__write_stage_deliverable_array(file, packet->stage_deliverables, packet->stage_deliverable_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"external_bridges\": "));
    HALA_CHECK(hala_visualization_2d__write_external_bridge_array(file, packet->external_bridges, packet->external_bridge_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"bridge_plan\": "));
    HALA_CHECK(hala_visualization_2d__write_external_bridge_plan_json(file, &packet->bridge_plan));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_paths\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, packet->asset_paths, packet->asset_path_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"runtime_alignment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, packet->runtime_alignment, packet->runtime_alignment_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"shared_foundation_alignment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_alignment_object(file, packet->shared_foundation_alignment, packet->shared_foundation_alignment_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, packet->integration_targets, packet->integration_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reference_profiles\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, packet->reference_profiles, packet->reference_profile_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"hardware_evaluation_lanes\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(file, packet->hardware_evaluation_lanes, packet->hardware_evaluation_lane_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"foundation_backflow_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, packet->foundation_backflow_targets, packet->foundation_backflow_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_entry_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_WORKSPACE_ENTRY_ID));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_sample_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, s_hala_visualization_2d_public_sample_ids, public_sample_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage_exit_criteria\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, s_hala_visualization_2d_stage_exit_criteria, stage_exit_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_foundation_readiness_json(
    FILE*                                                    file,
    const hala_visualization_2d_foundation_readiness_t*      readiness)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(readiness);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"packet\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, readiness->packet));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"current_stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(readiness->current_stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"promotion_target\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(readiness->promotion_target)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_capability_count\": "));
    if (fprintf(file, "%u", readiness->public_capability_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"internal_validation_capability_count\": "));
    if (fprintf(file, "%u", readiness->internal_validation_capability_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"formal_object_count\": "));
    if (fprintf(file, "%u", readiness->formal_object_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_count\": "));
    if (fprintf(file, "%u", readiness->workflow_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage_deliverable_count\": "));
    if (fprintf(file, "%u", readiness->stage_deliverable_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_sample_count\": "));
    if (fprintf(file, "%u", readiness->acceptance_sample_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_sample_count\": "));
    if (fprintf(file, "%u", readiness->public_sample_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"whole_machine_route_count\": "));
    if (fprintf(file, "%u", readiness->whole_machine_route_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"foundation_backflow_target_count\": "));
    if (fprintf(file, "%u", readiness->foundation_backflow_target_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"shared_reuse_point_count\": "));
    if (fprintf(file, "%u", readiness->shared_reuse_point_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_capability_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->public_capability_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"internal_validation_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->internal_validation_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"formal_object_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->formal_object_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->workflow_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage_deliverable_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->stage_deliverable_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_sample_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->acceptance_sample_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_sample_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->public_sample_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"whole_machine_route_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->whole_machine_route_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"foundation_backflow_target_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->foundation_backflow_target_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"shared_reuse_point_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->shared_reuse_point_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"bridge_exit_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->bridge_exit_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"shared_foundation_alignment_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->shared_foundation_alignment_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reference_profile_coverage_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->reference_profile_coverage_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_acceptance_pass_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->public_acceptance_pass_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_pass_ratio\": "));
    HALA_CHECK(hala_visualization_2d__write_json_number(file, readiness->acceptance_pass_ratio));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"gate_statuses\": {"));
    for (i = 0u; i < readiness->gate_status_count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(file, readiness->gate_ids[i]));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ": "));
        HALA_CHECK(hala_visualization_2d__write_json_bool(file, readiness->gate_passed[i]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "}"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"blocking_items\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, readiness->blocking_items, readiness->blocking_item_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"promotion_ready\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, readiness->promotion_ready));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, readiness->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", readiness->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_phase_progression_json(FILE* file)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "["));
    for (i = 0u; i < HALA_VISUALIZATION_2D_MAX_PHASE_PROGRESSION_STEPS; ++i) {
        if (i == 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, "\n"));
        } else {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_literal(file, "  {\n    \"stage\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(
            file,
            hala_visualization_2d__stage_name(s_hala_visualization_2d_phase_progression[i].stage)));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"focus\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(
            file,
            s_hala_visualization_2d_phase_progression[i].focus));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  }"));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n]"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_first_usable_readiness_json(
    FILE*                                                     file,
    const hala_visualization_2d_first_usable_readiness_t*     readiness)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(readiness);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"packet\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, readiness->packet));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"current_stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(readiness->current_stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"target_stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(readiness->target_stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"target_stage_focus\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, readiness->target_stage_focus));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"status\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, readiness->status));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"foundation_ready\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, readiness->foundation_ready));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_all_passed\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, readiness->acceptance_all_passed));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_capability_count\": "));
    if (fprintf(file, "%u", readiness->public_capability_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"internal_validation_capability_count\": "));
    if (fprintf(file, "%u", readiness->internal_validation_capability_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"deliverable_count\": "));
    if (fprintf(file, "%u", readiness->deliverable_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"external_bridge_count\": "));
    if (fprintf(file, "%u", readiness->external_bridge_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"whole_machine_route_count\": "));
    if (fprintf(file, "%u", readiness->whole_machine_route_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_target_count\": "));
    if (fprintf(file, "%u", readiness->integration_target_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"reference_profile_count\": "));
    if (fprintf(file, "%u", readiness->reference_profile_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"hardware_evaluation_lane_count\": "));
    if (fprintf(file, "%u", readiness->hardware_evaluation_lane_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"pending_promotion_capability_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        readiness->pending_promotion_capability_ids,
        readiness->pending_promotion_capability_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"blocking_bridge_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        readiness->blocking_bridge_ids,
        readiness->blocking_bridge_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"missing_delivery_categories\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        readiness->missing_delivery_categories,
        readiness->missing_delivery_category_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"blocking_reasons\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        readiness->blocking_reasons,
        readiness->blocking_reason_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, readiness->asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", readiness->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_workspace_entry_json(
    FILE*                                              file,
    const hala_visualization_2d_workspace_entry_t*     workspace_entry)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(workspace_entry);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"entry_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->entry_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"current_commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__commitment_name(workspace_entry->current_commitment)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"delivery_stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_visualization_2d__stage_name(workspace_entry->delivery_stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"integration_targets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, workspace_entry->integration_targets, workspace_entry->integration_target_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_bundle_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, workspace_entry->workflow_bundle_assets, workspace_entry->workflow_bundle_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"sample_pack_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, workspace_entry->sample_pack_assets, workspace_entry->sample_pack_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_sample_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(file, workspace_entry->public_sample_ids, workspace_entry->public_sample_id_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"governance_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(file, workspace_entry->governance_assets, workspace_entry->governance_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_manifest_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->asset_manifest_asset));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_record_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->workspace_record_asset));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"foundation_packet_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->foundation_packet_asset));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"foundation_manifest_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->foundation_manifest_asset));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_template_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->workspace_template_asset));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"preview_surface\": {\n    \"surface_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->preview_surface.surface_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->preview_surface.asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"bridge_exit_conditions\": "));
    HALA_CHECK(hala_visualization_2d__write_json_text_array(file, workspace_entry->preview_surface.bridge_exit_conditions, workspace_entry->preview_surface.bridge_exit_condition_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"required_contract_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_array(file, workspace_entry->preview_surface.required_contract_assets, workspace_entry->preview_surface.required_contract_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"schema_version\": "));
    if (fprintf(file, "%u", workspace_entry->preview_surface.schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  }"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"whole_machine_commitment\": "));
    HALA_CHECK(hala_visualization_2d__write_whole_machine_commitment_json(file, &workspace_entry->whole_machine_commitment));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"whole_machine_routes\": "));
    HALA_CHECK(hala_visualization_2d__write_whole_machine_route_array(file, workspace_entry->whole_machine_routes, workspace_entry->whole_machine_route_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"status\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, hala_status_name(workspace_entry->status)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", workspace_entry->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static const hala_visualization_2d_acceptance_sample_t* hala_visualization_2d__workspace_surface_sample(
    const hala_visualization_2d_foundation_packet_t* packet,
    bool                                             public_only)
{
    const hala_visualization_2d_acceptance_sample_t* fallback = NULL;
    uint32_t i;

    if (packet == NULL) {
        return NULL;
    }

    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];

        if (public_only && !sample->public_example) {
            continue;
        }
        if (fallback == NULL) {
            fallback = sample;
        }
        if (sample->public_example) {
            return sample;
        }
    }

    return fallback;
}

static hala_status_t hala_visualization_2d__write_workspace_records_json(
    FILE*                                                 file,
    const hala_visualization_2d_foundation_packet_t*      packet,
    bool                                                  public_only)
{
    const hala_visualization_2d_acceptance_sample_t* workspace_sample;
    const hala_visualization_2d_workspace_entry_t* workspace_entry;
    uint32_t i;
    bool first = true;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(packet);
    workspace_sample = hala_visualization_2d__workspace_surface_sample(packet, public_only);
    workspace_entry = hala_visualization_2d__workspace_entry_view_internal();
    HALA_CHECK_ARG(workspace_sample != NULL);
    HALA_CHECK_ARG(workspace_entry != NULL);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"workspace_entry\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_workspace_entry"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "workspace_entry.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"foundation_packet\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_foundation_packet"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "foundation_packet.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"foundation_readiness\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_foundation_readiness"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "foundation_readiness.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"phase_progression\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_phase_progression"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "phase_progression.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"first_usable_readiness_report\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_first_usable_readiness_report"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "first_usable_readiness_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"result_object_package\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_result_object_package"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_sample->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_result_object_pack/plot_result_package.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"scene_cache_package\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_scene_cache_package"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_sample->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "render_scene_cache_pack/plot_scene_cache.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"acceptance_report\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_acceptance_report"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_sample->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/acceptance_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"template_validation_report\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_template_validation_report"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_sample->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "validation/template_validation_report.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"gallery_entry\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_gallery_entry"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_sample->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visual_regression_gallery/gallery_entry.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"preview_surface\": {\"kind\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_preview_surface"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"surface_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->preview_surface.surface_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_sample->sample_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, workspace_entry->preview_surface.asset_path));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "},\n  \"workflow_bundles\": ["));
    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        if (public_only && !sample->public_example) {
            continue;
        }
        if (!first) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        first = false;
        HALA_CHECK(hala_visualization_2d__write_literal(file, "{\"kind\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_workflow_bundle"));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->sample_id));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
        if (fprintf(file, "\"workflow_bundles/%s.json\"}", sample->sample_id) < 0) {
            return HALA_ERR_IO;
        }
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "],\n  \"sample_packs\": ["));
    first = true;
    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        if (public_only && !sample->public_example) {
            continue;
        }
        if (!first) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        first = false;
        HALA_CHECK(hala_visualization_2d__write_literal(file, "{\"kind\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, "visualization_2d_regression_sample_pack"));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"sample_id\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, sample->sample_id));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ", \"asset\": "));
        if (fprintf(file, "\"sample_packs/%s.json\"}", sample->sample_id) < 0) {
            return HALA_ERR_IO;
        }
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_template_validation_report_json(
    FILE*                                                       file,
    const hala_visualization_2d_result_object_package_t*        package,
    const hala_visualization_2d_template_validation_report_view_t* report)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(report);

    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"object_type\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "hala.visualization_2d_template_validation_report"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, HALA_VISUALIZATION_2D_VERSION_TAG));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"package_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, package->package_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"template_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "assets/visualization_2d_workspace_templates.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"validated_template_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, report->validated_template_ids, report->validated_template_id_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"missing_fields\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, report->missing_fields, report->missing_field_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"contract_mismatches\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, report->contract_mismatches, report->contract_mismatch_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"passed\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, report->passed));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"diagnostics\": [\n    {\n      \"code\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(
        file,
        report->passed ? "HALA_VIS2D_TEMPLATE_VALIDATION_PASSED" : "HALA_VIS2D_TEMPLATE_VALIDATION_FAILED"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"severity\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, report->passed ? "info" : "error"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"message\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(
        file,
        report->passed
            ? "visualization 2d workspace templates match the archived package surface"
            : "visualization 2d workspace templates drifted from the archived package surface"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"validated_template_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, report->validated_template_ids, report->validated_template_id_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"missing_fields\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, report->missing_fields, report->missing_field_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"contract_mismatches\": "));
    HALA_CHECK(hala_visualization_2d__write_json_cstr_array(file, report->contract_mismatches, report->contract_mismatch_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n    }\n  ],\n  \"asset_path\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "validation/template_validation_report"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", HALA_VISUALIZATION_2D_SCHEMA_VERSION) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_template_validation_report_file(
    const char*                                                 path,
    const hala_visualization_2d_result_object_package_t*        package,
    const hala_visualization_2d_template_validation_report_view_t* report)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_template_validation_report_json(file, package, report);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_foundation_packet_file(
    const char*                                             path,
    const hala_visualization_2d_foundation_packet_t*        packet)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_foundation_packet_json(file, packet);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_foundation_readiness_file(
    const char*                                                path,
    const hala_visualization_2d_foundation_readiness_t*        readiness)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_foundation_readiness_json(file, readiness);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_phase_progression_file(const char* path)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_phase_progression_json(file);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_first_usable_readiness_file(
    const char*                                                   path,
    const hala_visualization_2d_first_usable_readiness_t*         readiness)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_first_usable_readiness_json(file, readiness);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_foundation_asset_validation_summary_json(
    FILE*                                                          file,
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(summary);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, summary->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(
        file,
        hala_visualization_2d__stage_name(summary->stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_count\": "));
    if (fprintf(file, "%u", summary->asset_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"manifest_asset_count\": "));
    if (fprintf(file, "%u", summary->manifest_asset_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_capability_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        summary->public_capability_ids,
        summary->public_capability_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"internal_validation_capability_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        summary->internal_validation_capability_ids,
        summary->internal_validation_capability_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_sample_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        summary->public_sample_ids,
        summary->public_sample_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"internal_validation_sample_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        summary->internal_validation_sample_ids,
        summary->internal_validation_sample_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"formal_object_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        summary->formal_object_ids,
        summary->formal_object_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"whole_machine_route_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        summary->whole_machine_route_ids,
        summary->whole_machine_route_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"acceptance_gate_dimensions\": ["));
    for (i = 0u; i < summary->acceptance_gate_dimension_count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_json_string(
            file,
            hala_visualization_2d__gate_dimension_name(summary->acceptance_gate_dimensions[i])));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"deliverable_categories\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        summary->deliverable_categories,
        summary->deliverable_category_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"preview_surface_id\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, summary->preview_surface_id));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"preview_surface_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, summary->preview_surface_asset));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"missing_assets\": {\n    \"manifest_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        summary->missing_assets.manifest_assets,
        summary->missing_assets.manifest_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"governance_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        summary->missing_assets.governance_assets,
        summary->missing_assets.governance_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"supporting_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        summary->missing_assets.supporting_assets,
        summary->missing_assets.supporting_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  },\n  \"checks\": {\n    \"manifest_assets_registered\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.manifest_assets_registered));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"governance_assets_registered\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.governance_assets_registered));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"supporting_assets_registered\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.supporting_assets_registered));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"public_capabilities_frozen\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.public_capabilities_frozen));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"internal_validation_capabilities_frozen\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.internal_validation_capabilities_frozen));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"acceptance_dimensions_frozen\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.acceptance_dimensions_frozen));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"public_samples_frozen\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.public_samples_frozen));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"deliverable_categories_complete\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.deliverable_categories_complete));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"bridge_governance_frozen\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.bridge_governance_frozen));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"formal_objects_frozen\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.formal_objects_frozen));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"whole_machine_routes_frozen\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.whole_machine_routes_frozen));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"preview_surface_routed\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(
        file,
        summary->checks.preview_surface_routed));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  },\n  \"passed\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, summary->passed));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_foundation_asset_validation_summary_file(
    const char*                                                     path,
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_foundation_asset_validation_summary_json(
        file,
        summary);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_frozen_asset_alignment_report_json(
    FILE*                                                   file,
    const hala_visualization_2d_frozen_asset_alignment_report_t* report)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(report);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, report->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"checked_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        report->checked_assets,
        report->checked_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"aligned_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        report->aligned_assets,
        report->aligned_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"missing_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        report->missing_assets,
        report->missing_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"unexpected_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_name_array(
        file,
        report->unexpected_assets,
        report->unexpected_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"drifted_assets\": ["));
    for (i = 0u; i < report->drifted_asset_count; ++i) {
        const hala_visualization_2d_frozen_asset_drift_entry_t* drift = &report->drifted_assets[i];
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ","));
        }
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n    {\n      \"asset_name\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, drift->asset_name));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"expected_digest\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, drift->expected_digest));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"actual_digest\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, drift->actual_digest));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"missing_top_level_fields\": "));
        HALA_CHECK(hala_visualization_2d__write_json_name_array(
            file,
            drift->missing_top_level_fields,
            drift->missing_top_level_field_count));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n      \"unexpected_top_level_fields\": "));
        HALA_CHECK(hala_visualization_2d__write_json_name_array(
            file,
            drift->unexpected_top_level_fields,
            drift->unexpected_top_level_field_count));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n    }"));
    }
    if (report->drifted_asset_count > 0u) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  "));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "],\n  \"passed\": "));
    HALA_CHECK(hala_visualization_2d__write_json_bool(file, report->passed));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_frozen_asset_alignment_report_file(
    const char*                                               path,
    const hala_visualization_2d_frozen_asset_alignment_report_t* report)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_frozen_asset_alignment_report_json(file, report);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_workspace_entry_file(
    const char*                                             path,
    const hala_visualization_2d_workspace_entry_t*          workspace_entry)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_workspace_entry_json(file, workspace_entry);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_workspace_records_file(
    const char*                                             path,
    const hala_visualization_2d_foundation_packet_t*        packet,
    bool                                                    public_only)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_workspace_records_json(file, packet, public_only);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_workspace_archive_manifest_json(
    FILE*                                                     file,
    const hala_visualization_2d_workspace_archive_manifest_t* manifest)
{
    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(manifest);

    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"object_type\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, manifest->object_type));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"packet\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, manifest->packet));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(
        file,
        hala_visualization_2d__stage_name(manifest->stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", manifest->schema_version) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, manifest->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"archive_manifest_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, manifest->archive_manifest_asset));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"public_only\": "));
    HALA_CHECK(hala_visualization_2d__write_literal(file, manifest->public_only ? "true" : "false"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_surface_sample_id\": "));
    if (manifest->workspace_surface_sample_id[0] == '\0') {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "null"));
    } else {
        HALA_CHECK(hala_visualization_2d__write_json_string(
            file,
            manifest->workspace_surface_sample_id));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"archived_sample_ids\": "));
    HALA_CHECK(hala_visualization_2d__write_json_id_array(
        file,
        manifest->archived_sample_ids,
        manifest->archived_sample_id_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(
        file,
        manifest->workspace_assets,
        manifest->workspace_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workflow_bundle_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(
        file,
        manifest->workflow_bundle_assets,
        manifest->workflow_bundle_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"sample_pack_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(
        file,
        manifest->sample_pack_assets,
        manifest->sample_pack_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"sample_archive_roots\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(
        file,
        manifest->sample_archive_roots,
        manifest->sample_archive_root_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"workspace_surface_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(
        file,
        manifest->workspace_surface_assets,
        manifest->workspace_surface_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"metadata_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(
        file,
        manifest->metadata_assets,
        manifest->metadata_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"governance_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_json_asset_binding_object(
        file,
        manifest->governance_assets,
        manifest->governance_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"archive_entry_count\": "));
    if (fprintf(file, "%u", manifest->archive_entry_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_workspace_archive_manifest_file(
    const char*                                               path,
    const hala_visualization_2d_workspace_archive_manifest_t* manifest)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_workspace_archive_manifest_json(file, manifest);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__write_formal_objects_file(
    const char*                                             path,
    const hala_visualization_2d_foundation_packet_t*        packet)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, packet->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"formal_objects\": "));
    HALA_CHECK(hala_visualization_2d__write_formal_object_array(file, packet->formal_objects, packet->formal_object_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return hala_visualization_2d__close_file(file, HALA_OK);
}

static hala_status_t hala_visualization_2d__write_stage_deliverables_file(
    const char*                                             path,
    const hala_visualization_2d_foundation_packet_t*        packet)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, packet->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage_deliverables\": "));
    HALA_CHECK(hala_visualization_2d__write_stage_deliverable_array(file, packet->stage_deliverables, packet->stage_deliverable_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return hala_visualization_2d__close_file(file, HALA_OK);
}

static hala_status_t hala_visualization_2d__write_template_assets_file(
    const char*                                             path,
    const hala_visualization_2d_foundation_packet_t*        packet)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, packet->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"template_assets\": "));
    HALA_CHECK(hala_visualization_2d__write_template_asset_array(file, packet->template_assets, packet->template_asset_count));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return hala_visualization_2d__close_file(file, HALA_OK);
}

static hala_status_t hala_visualization_2d__write_asset_manifest_json(
    FILE*                                                          file,
    const hala_visualization_2d_archive_asset_manifest_entry_t*    entries,
    uint32_t                                                       count)
{
    uint32_t i;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(entries);
    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"assets\": ["));
    for (i = 0u; i < count; ++i) {
        if (i > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        }
        HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n    \"asset_name\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entries[i].asset_name));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"version\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entries[i].version));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"asset_path\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entries[i].relative_path));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n    \"digest\": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, entries[i].digest));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  }"));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "]\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_asset_manifest_file(
    const char*                                                    path,
    const hala_visualization_2d_archive_asset_manifest_entry_t*    entries,
    uint32_t                                                       count)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_asset_manifest_json(file, entries, count);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__copy_archive_assets(
    const char*                                                 root_path,
    hala_visualization_2d_archive_asset_manifest_entry_t*       manifest_entries,
    uint32_t*                                                   manifest_count)
{
    char asset_root[1024];
    char output_asset_root[1024];
    char source_path[1024];
    char target_path[1024];
    char assets_manifest_path[1024];
    uint32_t i;

    HALA_CHECK_PTR(root_path);
    HALA_CHECK_PTR(manifest_entries);
    HALA_CHECK_PTR(manifest_count);
    HALA_CHECK(hala_visualization_2d__locate_asset_root(asset_root, sizeof(asset_root)));
    HALA_CHECK(hala_visualization_2d__join_path(output_asset_root, sizeof(output_asset_root), root_path, "assets"));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(output_asset_root));

    for (i = 0u; i < HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT; ++i) {
        const hala_visualization_2d_archive_asset_info_t* info = &s_hala_visualization_2d_archive_assets[i];
        char* asset_text = NULL;
        size_t asset_size = 0u;

        memset(&manifest_entries[i], 0, sizeof(manifest_entries[i]));
        manifest_entries[i].asset_name = info->asset_name;
        manifest_entries[i].file_name = info->file_name;

        HALA_CHECK(hala_visualization_2d__join_path(source_path, sizeof(source_path), asset_root, info->file_name));
        HALA_CHECK(hala_visualization_2d__join_path(target_path, sizeof(target_path), output_asset_root, info->file_name));
        HALA_CHECK(hala_visualization_2d__read_text_file(source_path, &asset_text, &asset_size));
        if (hala_visualization_2d__extract_json_string_field(
                asset_text,
                "version",
                manifest_entries[i].version,
                sizeof(manifest_entries[i].version)) != HALA_OK &&
            hala_visualization_2d__extract_json_string_field(
                asset_text,
                "version_tag",
                manifest_entries[i].version,
                sizeof(manifest_entries[i].version)) != HALA_OK)
        {
            hala_visualization_2d__copy_name(manifest_entries[i].version, HALA_VISUALIZATION_2D_VERSION_TAG);
        }
        hala_visualization_2d__sha256_hex(
            asset_text,
            asset_size,
            manifest_entries[i].digest);
        HALA_CHECK(hala_visualization_2d__write_blob_file(target_path, asset_text, asset_size));
        if (snprintf(
                manifest_entries[i].relative_path,
                sizeof(manifest_entries[i].relative_path),
                "assets/%s",
                info->file_name) < 0)
        {
            hala_free(asset_text);
            return HALA_ERR_IO;
        }
        hala_free(asset_text);
    }

    *manifest_count = HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT;
    HALA_CHECK(hala_visualization_2d__join_path(
        assets_manifest_path,
        sizeof(assets_manifest_path),
        output_asset_root,
        "asset_manifest.json"));
    return hala_visualization_2d__write_asset_manifest_file(
        assets_manifest_path,
        manifest_entries,
        HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT);
}

static hala_status_t hala_visualization_2d__write_foundation_archive_manifest_json(
    FILE*                                                       file,
    const hala_visualization_2d_foundation_packet_t*            packet,
    const hala_visualization_2d_archive_asset_manifest_entry_t* manifest_entries,
    uint32_t                                                    manifest_count)
{
    static const struct {
        const char* key;
        const char* relative_path;
    } metadata_assets[] = {
        { "asset_manifest", "asset_manifest.json" },
        { "foundation_packet", "foundation_packet.json" },
        { "foundation_readiness", "foundation_readiness.json" },
        { "foundation_asset_validation_summary", "foundation_asset_validation_summary.json" },
        { "frozen_asset_alignment_report", "frozen_asset_alignment_report.json" },
        { "phase_progression", "phase_progression.json" },
        { "first_usable_readiness_report", "first_usable_readiness_report.json" },
        { "foundation_manifest", "foundation_manifest.json" },
        { "formal_objects", "formal_objects.json" },
        { "stage_deliverables", "stage_deliverables.json" },
        { "template_assets", "template_assets.json" }
    };
    uint32_t i;
    uint32_t archive_entry_count;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(packet);
    HALA_CHECK_PTR(manifest_entries);

    archive_entry_count =
        manifest_count + 1u + (uint32_t)(sizeof(metadata_assets) / sizeof(metadata_assets[0]));

    HALA_CHECK(hala_visualization_2d__write_literal(file, "{\n  \"object_type\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(
        file,
        "hala.visualization_2d_foundation_archive_manifest"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"packet\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, packet->packet));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"stage\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(
        file,
        hala_visualization_2d__stage_name(packet->stage)));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"schema_version\": "));
    if (fprintf(file, "%u", HALA_VISUALIZATION_2D_SCHEMA_VERSION) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"version_tag\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, packet->version_tag));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"archive_manifest_asset\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "archive_manifest.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"asset_root\": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "assets"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n  \"governance_assets\": {\n"));

    for (i = 0u; i < manifest_count; ++i) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "    "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, manifest_entries[i].asset_name));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, manifest_entries[i].relative_path));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "    "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "asset_manifest"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, ": "));
    HALA_CHECK(hala_visualization_2d__write_json_string(file, "assets/asset_manifest.json"));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n  },\n  \"metadata_assets\": {\n"));

    for (i = 0u; i < (uint32_t)(sizeof(metadata_assets) / sizeof(metadata_assets[0])); ++i) {
        HALA_CHECK(hala_visualization_2d__write_literal(file, "    "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, metadata_assets[i].key));
        HALA_CHECK(hala_visualization_2d__write_literal(file, ": "));
        HALA_CHECK(hala_visualization_2d__write_json_string(file, metadata_assets[i].relative_path));
        if (i + 1u < (uint32_t)(sizeof(metadata_assets) / sizeof(metadata_assets[0]))) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ",\n"));
        } else {
            HALA_CHECK(hala_visualization_2d__write_literal(file, "\n"));
        }
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "  },\n  \"archive_entry_count\": "));
    if (fprintf(file, "%u", archive_entry_count) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "\n}"));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_foundation_archive_manifest_file(
    const char*                                                    path,
    const hala_visualization_2d_foundation_packet_t*               packet,
    const hala_visualization_2d_archive_asset_manifest_entry_t*    manifest_entries,
    uint32_t                                                       manifest_count)
{
    FILE* file = NULL;
    hala_status_t status = hala_visualization_2d__open_text_file(path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_foundation_archive_manifest_json(
        file,
        packet,
        manifest_entries,
        manifest_count);
    return hala_visualization_2d__close_file(file, status);
}

static hala_status_t hala_visualization_2d__archive_foundation_metadata(
    const char*                                                    root_path,
    const hala_visualization_2d_foundation_packet_t*               packet,
    const hala_visualization_2d_foundation_readiness_t*            readiness,
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary,
    const hala_visualization_2d_frozen_asset_alignment_report_t*   alignment_report,
    const hala_visualization_2d_first_usable_readiness_t*          first_usable_readiness,
    const hala_visualization_2d_archive_asset_manifest_entry_t*    manifest_entries,
    uint32_t                                                       manifest_count)
{
    char asset_manifest_path[1024];
    char formal_objects_path[1024];
    char foundation_manifest_path[1024];
    char foundation_packet_path[1024];
    char foundation_readiness_path[1024];
    char foundation_validation_summary_path[1024];
    char frozen_asset_alignment_report_path[1024];
    char phase_progression_path[1024];
    char first_usable_readiness_path[1024];
    char stage_deliverables_path[1024];
    char template_assets_path[1024];
    char foundation_manifest_asset_path[1024];

    HALA_CHECK_PTR(root_path);
    HALA_CHECK_PTR(packet);
    HALA_CHECK_PTR(readiness);
    HALA_CHECK_PTR(summary);
    HALA_CHECK_PTR(alignment_report);
    HALA_CHECK_PTR(first_usable_readiness);
    HALA_CHECK_PTR(manifest_entries);

    HALA_CHECK(hala_visualization_2d__join_path(
        asset_manifest_path,
        sizeof(asset_manifest_path),
        root_path,
        "asset_manifest.json"));
    HALA_CHECK(hala_visualization_2d__write_asset_manifest_file(
        asset_manifest_path,
        manifest_entries,
        manifest_count));

    HALA_CHECK(hala_visualization_2d__join_path(
        foundation_manifest_asset_path,
        sizeof(foundation_manifest_asset_path),
        root_path,
        "assets/visualization_2d_foundation_freeze_manifest.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        foundation_manifest_path,
        sizeof(foundation_manifest_path),
        root_path,
        "foundation_manifest.json"));
    {
        char* manifest_text = NULL;
        size_t manifest_size = 0u;
        hala_status_t status = hala_visualization_2d__read_text_file(
            foundation_manifest_asset_path,
            &manifest_text,
            &manifest_size);
        if (status != HALA_OK) {
            return status;
        }
        status = hala_visualization_2d__write_blob_file(
            foundation_manifest_path,
            manifest_text,
            manifest_size);
        hala_free(manifest_text);
        HALA_CHECK(status);
    }

    HALA_CHECK(hala_visualization_2d__join_path(
        formal_objects_path,
        sizeof(formal_objects_path),
        root_path,
        "formal_objects.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        foundation_packet_path,
        sizeof(foundation_packet_path),
        root_path,
        "foundation_packet.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        foundation_readiness_path,
        sizeof(foundation_readiness_path),
        root_path,
        "foundation_readiness.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        foundation_validation_summary_path,
        sizeof(foundation_validation_summary_path),
        root_path,
        "foundation_asset_validation_summary.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        frozen_asset_alignment_report_path,
        sizeof(frozen_asset_alignment_report_path),
        root_path,
        "frozen_asset_alignment_report.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        phase_progression_path,
        sizeof(phase_progression_path),
        root_path,
        "phase_progression.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        first_usable_readiness_path,
        sizeof(first_usable_readiness_path),
        root_path,
        "first_usable_readiness_report.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        stage_deliverables_path,
        sizeof(stage_deliverables_path),
        root_path,
        "stage_deliverables.json"));
    HALA_CHECK(hala_visualization_2d__join_path(
        template_assets_path,
        sizeof(template_assets_path),
        root_path,
        "template_assets.json"));
    HALA_CHECK(hala_visualization_2d__write_formal_objects_file(formal_objects_path, packet));
    HALA_CHECK(hala_visualization_2d__write_foundation_packet_file(foundation_packet_path, packet));
    HALA_CHECK(hala_visualization_2d__write_foundation_readiness_file(
        foundation_readiness_path,
        readiness));
    HALA_CHECK(hala_visualization_2d__write_foundation_asset_validation_summary_file(
        foundation_validation_summary_path,
        summary));
    HALA_CHECK(hala_visualization_2d__write_frozen_asset_alignment_report_file(
        frozen_asset_alignment_report_path,
        alignment_report));
    HALA_CHECK(hala_visualization_2d__write_phase_progression_file(phase_progression_path));
    HALA_CHECK(hala_visualization_2d__write_first_usable_readiness_file(
        first_usable_readiness_path,
        first_usable_readiness));
    HALA_CHECK(hala_visualization_2d__write_stage_deliverables_file(
        stage_deliverables_path,
        packet));
    HALA_CHECK(hala_visualization_2d__write_template_assets_file(template_assets_path, packet));
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__archive_result_object_package_internal(
    const char*                                          root_path,
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_scene_cache_package_t*   scene_cache_package,
    const hala_visualization_2d_acceptance_report_t*     acceptance_report)
{
    hala_visualization_2d_template_validation_report_view_t template_validation_report;
    char result_root[1024];
    char scene_root[1024];
    char gallery_root[1024];
    char validation_root[1024];
    char chart_path[1024];
    char axis_path[1024];
    char style_path[1024];
    char card_path[1024];
    char package_path[1024];
    char scene_cache_path[1024];
    char report_path[1024];
    char template_validation_path[1024];
    char gallery_entry_path[1024];
    char preview_path[1024];

    HALA_CHECK_PTR(root_path);
    HALA_CHECK_PTR(package);
    HALA_CHECK(hala_visualization_2d_result_object_package_validate(package));

    if (scene_cache_package != NULL) {
        HALA_CHECK_ARG(scene_cache_package->chart_id[0] != '\0');
        HALA_CHECK_ARG(hala_visualization_2d__streq(scene_cache_package->chart_id, package->chart_object.chart_id));
    }
    if (acceptance_report != NULL) {
        HALA_CHECK_ARG(acceptance_report->package_id[0] != '\0');
        HALA_CHECK_ARG(hala_visualization_2d__streq(acceptance_report->package_id, package->package_id));
    }
    HALA_CHECK(hala_visualization_2d__evaluate_template_validation_report(
        package,
        scene_cache_package,
        &template_validation_report));
    HALA_CHECK_ARG(template_validation_report.passed);

    HALA_CHECK(hala_visualization_2d__join_path(result_root, sizeof(result_root), root_path, "visualization_result_object_pack"));
    HALA_CHECK(hala_visualization_2d__join_path(scene_root, sizeof(scene_root), root_path, "render_scene_cache_pack"));
    HALA_CHECK(hala_visualization_2d__join_path(gallery_root, sizeof(gallery_root), root_path, "visual_regression_gallery"));
    HALA_CHECK(hala_visualization_2d__join_path(validation_root, sizeof(validation_root), root_path, "validation"));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(result_root));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(scene_root));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(gallery_root));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(validation_root));

    HALA_CHECK(hala_visualization_2d__join_path(chart_path, sizeof(chart_path), result_root, "chart_object.json"));
    HALA_CHECK(hala_visualization_2d__join_path(card_path, sizeof(card_path), result_root, "result_description_card.json"));
    HALA_CHECK(hala_visualization_2d__join_path(package_path, sizeof(package_path), result_root, "plot_result_package.json"));
    HALA_CHECK(hala_visualization_2d__join_path(axis_path, sizeof(axis_path), scene_root, "axis_config_table.json"));
    HALA_CHECK(hala_visualization_2d__join_path(style_path, sizeof(style_path), scene_root, "series_style_archive.json"));
    HALA_CHECK(hala_visualization_2d__join_path(template_validation_path, sizeof(template_validation_path), validation_root, "template_validation_report.json"));
    HALA_CHECK(hala_visualization_2d__join_path(gallery_entry_path, sizeof(gallery_entry_path), gallery_root, "gallery_entry.json"));
    HALA_CHECK(hala_visualization_2d__join_path(preview_path, sizeof(preview_path), gallery_root, "plot_preview.svg"));

    HALA_CHECK(hala_visualization_2d__write_chart_object_file(chart_path, &package->chart_object));
    HALA_CHECK(hala_visualization_2d__write_result_description_card_file(card_path, &package->description_card));
    HALA_CHECK(hala_visualization_2d__write_result_object_package_file(package_path, package));
    HALA_CHECK(hala_visualization_2d__write_axis_config_table_file(axis_path, &package->axis_config_table));
    HALA_CHECK(hala_visualization_2d__write_style_archive_file(style_path, &package->style_archive));
    HALA_CHECK(hala_visualization_2d__write_template_validation_report_file(
        template_validation_path,
        package,
        &template_validation_report));
    if (scene_cache_package != NULL) {
        HALA_CHECK(hala_visualization_2d__join_path(scene_cache_path, sizeof(scene_cache_path), scene_root, "plot_scene_cache.json"));
        HALA_CHECK(hala_visualization_2d__write_scene_cache_package_file(scene_cache_path, scene_cache_package));
    }
    if (acceptance_report != NULL) {
        HALA_CHECK(hala_visualization_2d__join_path(report_path, sizeof(report_path), gallery_root, "acceptance_report.json"));
        HALA_CHECK(hala_visualization_2d__write_acceptance_report_file(report_path, acceptance_report));
    }
    HALA_CHECK(hala_visualization_2d__write_gallery_entry_file(gallery_entry_path, package, acceptance_report != NULL));
    HALA_CHECK(hala_visualization_2d_preview_svg_write(package, preview_path, 1080u, 720u));
    return HALA_OK;
}

static const hala_visualization_2d_series_style_entry_t* hala_visualization_2d__find_style_entry(
    const hala_visualization_2d_series_style_archive_t* archive,
    const char*                                         series_id)
{
    uint32_t i;

    if (archive == NULL || series_id == NULL) {
        return NULL;
    }
    for (i = 0u; i < archive->entry_count; ++i) {
        if (hala_visualization_2d__streq(archive->entries[i].series_id, series_id)) {
            return &archive->entries[i];
        }
    }
    return NULL;
}

static const char* hala_visualization_2d__svg_dasharray(hala_visualization_2d_line_style_t line_style)
{
    switch (line_style) {
        case HALA_VISUALIZATION_2D_LINE_DASH: return "10 8";
        case HALA_VISUALIZATION_2D_LINE_DOT: return "2 6";
        case HALA_VISUALIZATION_2D_LINE_DASH_DOT: return "10 6 2 6";
        default: return NULL;
    }
}

static hala_status_t hala_visualization_2d__append_format(
    char*       buffer,
    size_t      capacity,
    size_t*     length,
    const char* format,
    ...)
{
    int count;
    va_list args;

    HALA_CHECK_PTR(buffer);
    HALA_CHECK_PTR(length);
    HALA_CHECK_PTR(format);
    HALA_CHECK_ARG(*length < capacity);

    va_start(args, format);
    count = vsnprintf(buffer + *length, capacity - *length, format, args);
    va_end(args);
    if (count < 0) {
        return HALA_ERR_IO;
    }
    if ((size_t)count >= (capacity - *length)) {
        return HALA_ERR_OVERFLOW;
    }
    *length += (size_t)count;
    return HALA_OK;
}

static double hala_visualization_2d__axis_transform_value(
    double                            value,
    hala_visualization_2d_axis_scale_t scale,
    bool*                             projectable)
{
    if (projectable != NULL) {
        *projectable = true;
    }
    if (isfinite(value) == 0) {
        if (projectable != NULL) {
            *projectable = false;
        }
        return 0.0;
    }
    switch (scale) {
        case HALA_VISUALIZATION_2D_AXIS_LINEAR:
        case HALA_VISUALIZATION_2D_AXIS_CATEGORY:
            return value;
        case HALA_VISUALIZATION_2D_AXIS_LOG10:
            if (value <= 0.0) {
                if (projectable != NULL) {
                    *projectable = false;
                }
                return 0.0;
            }
            return log10(value);
        case HALA_VISUALIZATION_2D_AXIS_SYMLOG:
            if (value == 0.0) {
                return 0.0;
            }
            return (value > 0.0 ? 1.0 : -1.0) * log10(1.0 + fabs(value));
        default:
            return value;
    }
}

static double hala_visualization_2d__axis_inverse_transform(
    double                            value,
    hala_visualization_2d_axis_scale_t scale)
{
    switch (scale) {
        case HALA_VISUALIZATION_2D_AXIS_LINEAR:
        case HALA_VISUALIZATION_2D_AXIS_CATEGORY:
            return value;
        case HALA_VISUALIZATION_2D_AXIS_LOG10:
            return pow(10.0, value);
        case HALA_VISUALIZATION_2D_AXIS_SYMLOG:
            if (value == 0.0) {
                return 0.0;
            }
            return (value > 0.0 ? 1.0 : -1.0) * (pow(10.0, fabs(value)) - 1.0);
        default:
            return value;
    }
}

static hala_status_t hala_visualization_2d__resolved_axis_limits(
    const hala_visualization_2d_result_object_package_t* package,
    bool                                                 x_axis,
    double*                                              out_min,
    double*                                              out_max)
{
    const hala_visualization_2d_axis_config_table_t* axis_table;
    hala_visualization_2d_axis_scale_t scale;
    double min_value = 0.0;
    double max_value = 1.0;
    bool found = false;
    uint32_t series_index;

    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(out_min);
    HALA_CHECK_PTR(out_max);

    axis_table = &package->axis_config_table;
    scale = x_axis ? axis_table->x_scale : axis_table->y_scale;
    if ((x_axis && axis_table->has_x_limits) || (!x_axis && axis_table->has_y_limits)) {
        const double* limits = x_axis ? axis_table->x_limits : axis_table->y_limits;
        bool min_projectable;
        bool max_projectable;
        min_value = hala_visualization_2d__axis_transform_value(limits[0], scale, &min_projectable);
        max_value = hala_visualization_2d__axis_transform_value(limits[1], scale, &max_projectable);
        HALA_CHECK_ARG(min_projectable && max_projectable);
        if (min_value == max_value) {
            min_value -= 1.0;
            max_value += 1.0;
        }
        *out_min = min_value;
        *out_max = max_value;
        return HALA_OK;
    }

    for (series_index = 0u; series_index < package->chart_object.series_count; ++series_index) {
        const hala_visualization_2d_series_binding_t* binding = &package->chart_object.series[series_index];
        const hala_dense_desc_t* desc = x_axis ? &binding->x_values : &binding->y_values;
        uint32_t point_index;
        for (point_index = 0u; point_index < (uint32_t)desc->numel; ++point_index) {
            double raw_value;
            double transformed;
            bool projectable;

            HALA_CHECK(hala_visualization_2d__dense_value_as_f64(desc, point_index, &raw_value));
            transformed = hala_visualization_2d__axis_transform_value(raw_value, scale, &projectable);
            if (!projectable) {
                continue;
            }
            if (!found) {
                min_value = transformed;
                max_value = transformed;
                found = true;
            } else {
                if (transformed < min_value) {
                    min_value = transformed;
                }
                if (transformed > max_value) {
                    max_value = transformed;
                }
            }
        }
    }

    if (!x_axis &&
        (package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_BAR ||
         package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_HISTOGRAM))
    {
        bool projectable;
        double zero_value = hala_visualization_2d__axis_transform_value(0.0, scale, &projectable);
        if (projectable) {
            if (!found) {
                min_value = zero_value;
                max_value = zero_value;
                found = true;
            } else {
                if (zero_value < min_value) {
                    min_value = zero_value;
                }
                if (zero_value > max_value) {
                    max_value = zero_value;
                }
            }
        }
    }

    if (!found) {
        min_value = 0.0;
        max_value = 1.0;
    } else if (min_value == max_value) {
        min_value -= 1.0;
        max_value += 1.0;
    } else {
        double padding = (max_value - min_value) * 0.05;
        min_value -= padding;
        max_value += padding;
    }

    *out_min = min_value;
    *out_max = max_value;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__project_point(
    double                             raw_x,
    double                             raw_y,
    hala_visualization_2d_axis_scale_t x_scale,
    hala_visualization_2d_axis_scale_t y_scale,
    double                             x_min,
    double                             x_max,
    double                             y_min,
    double                             y_max,
    double                             plot_left,
    double                             plot_top,
    double                             plot_width,
    double                             plot_height,
    double*                            out_x,
    double*                            out_y,
    bool*                              out_projectable)
{
    bool x_projectable;
    bool y_projectable;
    double tx = hala_visualization_2d__axis_transform_value(raw_x, x_scale, &x_projectable);
    double ty = hala_visualization_2d__axis_transform_value(raw_y, y_scale, &y_projectable);

    HALA_CHECK_PTR(out_x);
    HALA_CHECK_PTR(out_y);
    HALA_CHECK_PTR(out_projectable);
    if (!x_projectable || !y_projectable || x_max <= x_min || y_max <= y_min) {
        *out_projectable = false;
        return HALA_OK;
    }
    *out_x = plot_left + ((tx - x_min) / (x_max - x_min) * plot_width);
    *out_y = plot_top + plot_height - ((ty - y_min) / (y_max - y_min) * plot_height);
    *out_projectable = true;
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_axis_ticks(
    FILE*                             file,
    bool                              x_axis,
    bool                              grid_enabled,
    double                            transformed_min,
    double                            transformed_max,
    hala_visualization_2d_axis_scale_t scale,
    uint32_t                          tick_count,
    double                            plot_left,
    double                            plot_top,
    double                            plot_width,
    double                            plot_height)
{
    uint32_t total_ticks = (tick_count < 2u) ? 2u : tick_count;
    uint32_t i;

    HALA_CHECK_PTR(file);
    for (i = 0u; i < total_ticks; ++i) {
        double ratio = (double)i / (double)(total_ticks - 1u);
        double transformed = transformed_min + ((transformed_max - transformed_min) * ratio);
        double raw_value = hala_visualization_2d__axis_inverse_transform(transformed, scale);
        char label[64];
        if (snprintf(label, sizeof(label), "%.3g", raw_value) < 0) {
            return HALA_ERR_IO;
        }
        if (x_axis) {
            double x_screen = plot_left + (ratio * plot_width);
            if (grid_enabled) {
                if (fprintf(
                        file,
                        "<line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"#ebe5d8\" stroke-width=\"1\"/>\n",
                        x_screen,
                        plot_top,
                        x_screen,
                        plot_top + plot_height) < 0)
                {
                    return HALA_ERR_IO;
                }
            }
            if (fprintf(
                    file,
                    "<text x=\"%.2f\" y=\"%.2f\" font-size=\"11\" text-anchor=\"middle\" fill=\"#665d50\">",
                    x_screen,
                    plot_top + plot_height + 24.0) < 0)
            {
                return HALA_ERR_IO;
            }
        } else {
            double y_screen = plot_top + plot_height - (ratio * plot_height);
            if (grid_enabled) {
                if (fprintf(
                        file,
                        "<line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"#ebe5d8\" stroke-width=\"1\"/>\n",
                        plot_left,
                        y_screen,
                        plot_left + plot_width,
                        y_screen) < 0)
                {
                    return HALA_ERR_IO;
                }
            }
            if (fprintf(
                    file,
                    "<text x=\"%.2f\" y=\"%.2f\" font-size=\"11\" text-anchor=\"end\" fill=\"#665d50\">",
                    plot_left - 12.0,
                    y_screen + 4.0) < 0)
            {
                return HALA_ERR_IO;
            }
        }
        HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, label));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    }
    return HALA_OK;
}

static hala_status_t hala_visualization_2d__write_preview_svg_internal(
    FILE*                                            file,
    const hala_visualization_2d_result_object_package_t* package,
    uint32_t                                         width,
    uint32_t                                         height)
{
    double canvas_width = (double)((width >= 480u) ? width : 1080u);
    double canvas_height = (double)((height >= 360u) ? height : 720u);
    double plot_left = 88.0;
    double plot_top = 56.0;
    double plot_bottom = 88.0;
    double info_panel_width = 296.0;
    double plot_right_margin = 44.0;
    double plot_width = canvas_width - plot_left - plot_right_margin - info_panel_width;
    double plot_height = canvas_height - plot_top - plot_bottom;
    double plot_right = plot_left + plot_width;
    double plot_bottom_edge = plot_top + plot_height;
    double info_left = plot_right + 28.0;
    double y_axis_center = plot_top + (plot_height * 0.5);
    double evidence_top = ((plot_bottom_edge - 18.0) < 438.0) ? (plot_bottom_edge - 18.0) : 438.0;
    double x_min;
    double x_max;
    double y_min;
    double y_max;
    uint32_t series_index;

    HALA_CHECK_PTR(file);
    HALA_CHECK_PTR(package);
    HALA_CHECK(hala_visualization_2d__resolved_axis_limits(package, true, &x_min, &x_max));
    HALA_CHECK(hala_visualization_2d__resolved_axis_limits(package, false, &y_min, &y_max));

    if (fprintf(
            file,
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%u\" height=\"%u\" viewBox=\"0 0 %u %u\">\n",
            (unsigned int)canvas_width,
            (unsigned int)canvas_height,
            (unsigned int)canvas_width,
            (unsigned int)canvas_height) < 0)
    {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "<rect width=\"100%\" height=\"100%\" fill=\"#fbfaf5\"/>\n"));
    if (fprintf(file, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" rx=\"18\" fill=\"#fffdf8\" stroke=\"#d7d1c4\" stroke-width=\"1.2\"/>\n", plot_left, plot_top, plot_width, plot_height) < 0) {
        return HALA_ERR_IO;
    }
    if (fprintf(file, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" rx=\"18\" fill=\"#f1ede2\" stroke=\"#d7d1c4\" stroke-width=\"1.0\"/>\n", info_left, plot_top, info_panel_width - 18.0, plot_height) < 0) {
        return HALA_ERR_IO;
    }
    if (fprintf(file, "<text x=\"%.2f\" y=\"32\" font-size=\"24\" font-weight=\"700\" fill=\"#2b2620\">", plot_left) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->description_card.title));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    if (fprintf(file, "<text x=\"%.2f\" y=\"50\" font-size=\"12\" fill=\"#6d6354\">", plot_left) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->chart_object.display_name));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    HALA_CHECK(hala_visualization_2d__write_axis_ticks(file, true, package->axis_config_table.grid_enabled, x_min, x_max, package->axis_config_table.x_scale, package->axis_config_table.tick_count, plot_left, plot_top, plot_width, plot_height));
    HALA_CHECK(hala_visualization_2d__write_axis_ticks(file, false, package->axis_config_table.grid_enabled, y_min, y_max, package->axis_config_table.y_scale, package->axis_config_table.tick_count, plot_left, plot_top, plot_width, plot_height));

    if (fprintf(file, "<line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"#3b352d\" stroke-width=\"1.4\"/>\n", plot_left, plot_bottom_edge, plot_right, plot_bottom_edge) < 0) {
        return HALA_ERR_IO;
    }
    if (fprintf(file, "<line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"#3b352d\" stroke-width=\"1.4\"/>\n", plot_left, plot_top, plot_left, plot_bottom_edge) < 0) {
        return HALA_ERR_IO;
    }
    if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"14\" text-anchor=\"middle\" fill=\"#2f2922\">", plot_left + (plot_width * 0.5), canvas_height - 28.0) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->axis_config_table.x_label));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    if (fprintf(file, "<text x=\"24\" y=\"%.2f\" font-size=\"14\" text-anchor=\"middle\" transform=\"rotate(-90 24 %.2f)\" fill=\"#2f2922\">", y_axis_center, y_axis_center) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->axis_config_table.y_label));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));

    for (series_index = 0u; series_index < package->chart_object.series_count; ++series_index) {
        const hala_visualization_2d_series_binding_t* binding = &package->chart_object.series[series_index];
        const hala_visualization_2d_series_style_entry_t* style = hala_visualization_2d__find_style_entry(&package->style_archive, binding->series_id);
        const char* color_hex = (style != NULL && style->color_hex[0] != '\0') ? style->color_hex : "#004E89";
        const char* dasharray = (style != NULL) ? hala_visualization_2d__svg_dasharray(style->line_style) : NULL;
        double line_width = (style != NULL && style->line_width > 0.0) ? style->line_width : 2.0;
        double marker_size = (style != NULL && style->marker_size > 0.0) ? style->marker_size : 4.0;
        double alpha = (style != NULL) ? style->alpha : 1.0;
        char points[4096];
        size_t points_length = 0u;
        uint32_t point_index;

        points[0] = '\0';
        for (point_index = 0u; point_index < binding->point_count; ++point_index) {
            double raw_x;
            double raw_y;
            double screen_x;
            double screen_y;
            bool projectable;

            HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->x_values, point_index, &raw_x));
            HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->y_values, point_index, &raw_y));
            HALA_CHECK(hala_visualization_2d__project_point(raw_x, raw_y, package->axis_config_table.x_scale, package->axis_config_table.y_scale, x_min, x_max, y_min, y_max, plot_left, plot_top, plot_width, plot_height, &screen_x, &screen_y, &projectable));
            if (!projectable) {
                continue;
            }
            HALA_CHECK(hala_visualization_2d__append_format(points, sizeof(points), &points_length, "%s%.2f,%.2f", (points_length == 0u) ? "" : " ", screen_x, screen_y));
        }

        if (points_length == 0u) {
            continue;
        }
        if (package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_BAR ||
            package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_HISTOGRAM)
        {
            double bar_width = plot_width / ((binding->point_count > 0u) ? ((double)binding->point_count * 1.8) : 1.0);
            for (point_index = 0u; point_index < binding->point_count; ++point_index) {
                double raw_x;
                double raw_y;
                double screen_x;
                double screen_y;
                bool projectable;
                double baseline_y = plot_top + plot_height;

                HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->x_values, point_index, &raw_x));
                HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->y_values, point_index, &raw_y));
                HALA_CHECK(hala_visualization_2d__project_point(raw_x, raw_y, package->axis_config_table.x_scale, package->axis_config_table.y_scale, x_min, x_max, y_min, y_max, plot_left, plot_top, plot_width, plot_height, &screen_x, &screen_y, &projectable));
                if (!projectable) {
                    continue;
                }
                if (y_min <= 0.0 && y_max >= 0.0) {
                    baseline_y = plot_top + plot_height - ((0.0 - y_min) / (y_max - y_min) * plot_height);
                }
                if (fprintf(file, "<rect x=\"%.2f\" y=\"%.2f\" width=\"%.2f\" height=\"%.2f\" fill=\"%s\" opacity=\"%.2f\"/>\n", screen_x - (bar_width / 2.0), (screen_y < baseline_y) ? screen_y : baseline_y, (bar_width > 3.0) ? bar_width : 3.0, (fabs(baseline_y - screen_y) > 1.0) ? fabs(baseline_y - screen_y) : 1.0, color_hex, alpha) < 0) {
                    return HALA_ERR_IO;
                }
            }
        } else if (package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_LINE ||
                   package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_SCATTER) {
            bool stem_plot = (package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_LINE) &&
                             style != NULL &&
                             style->line_style == HALA_VISUALIZATION_2D_LINE_STEM;

            if (stem_plot) {
                double baseline_y = plot_top + plot_height;

                if (y_min <= 0.0 && y_max >= 0.0) {
                    baseline_y = plot_top + plot_height - ((0.0 - y_min) / (y_max - y_min) * plot_height);
                }

                for (point_index = 0u; point_index < binding->point_count; ++point_index) {
                    double raw_x;
                    double raw_y;
                    double screen_x;
                    double screen_y;
                    bool projectable;

                    HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->x_values, point_index, &raw_x));
                    HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->y_values, point_index, &raw_y));
                    HALA_CHECK(hala_visualization_2d__project_point(raw_x, raw_y, package->axis_config_table.x_scale, package->axis_config_table.y_scale, x_min, x_max, y_min, y_max, plot_left, plot_top, plot_width, plot_height, &screen_x, &screen_y, &projectable));
                    if (!projectable) {
                        continue;
                    }
                    if (fprintf(file, "<line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"%s\" stroke-width=\"%.2f\" opacity=\"%.2f\"/>\n", screen_x, baseline_y, screen_x, screen_y, color_hex, (line_width > 1.0) ? line_width : 1.0, alpha) < 0) {
                        return HALA_ERR_IO;
                    }
                }
            } else if (package->chart_object.plot_kind == HALA_VISUALIZATION_2D_PLOT_LINE) {
                if (fprintf(file, "<polyline fill=\"none\" stroke=\"%s\" stroke-width=\"%.2f\" stroke-linejoin=\"round\" stroke-linecap=\"round\" opacity=\"%.2f\"", color_hex, line_width, alpha) < 0) {
                    return HALA_ERR_IO;
                }
                if (dasharray != NULL && dasharray[0] != '\0') {
                    if (fprintf(file, " stroke-dasharray=\"%s\"", dasharray) < 0) {
                        return HALA_ERR_IO;
                    }
                }
                if (fprintf(file, " points=\"%s\"/>\n", points) < 0) {
                    return HALA_ERR_IO;
                }
            }
            for (point_index = 0u; point_index < binding->point_count; ++point_index) {
                double raw_x;
                double raw_y;
                double screen_x;
                double screen_y;
                bool projectable;

                HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->x_values, point_index, &raw_x));
                HALA_CHECK(hala_visualization_2d__dense_value_as_f64(&binding->y_values, point_index, &raw_y));
                HALA_CHECK(hala_visualization_2d__project_point(raw_x, raw_y, package->axis_config_table.x_scale, package->axis_config_table.y_scale, x_min, x_max, y_min, y_max, plot_left, plot_top, plot_width, plot_height, &screen_x, &screen_y, &projectable));
                if (!projectable) {
                    continue;
                }
                if (fprintf(file, "<circle cx=\"%.2f\" cy=\"%.2f\" r=\"%.2f\" fill=\"%s\" opacity=\"%.2f\"/>\n", screen_x, screen_y, ((marker_size * 0.45) > 1.4) ? (marker_size * 0.45) : 1.4, color_hex, alpha) < 0) {
                    return HALA_ERR_IO;
                }
            }
        } else {
            if (fprintf(file, "<polyline fill=\"none\" stroke=\"%s\" stroke-width=\"%.2f\" stroke-linejoin=\"round\" stroke-linecap=\"round\" opacity=\"%.2f\"", color_hex, line_width, alpha) < 0) {
                return HALA_ERR_IO;
            }
            if (dasharray != NULL && dasharray[0] != '\0') {
                if (fprintf(file, " stroke-dasharray=\"%s\"", dasharray) < 0) {
                    return HALA_ERR_IO;
                }
            }
            if (fprintf(file, " points=\"%s\"/>\n", points) < 0) {
                return HALA_ERR_IO;
            }
        }
    }

    if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"12\" fill=\"#433b31\">", info_left + 18.0, 92.0) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->description_card.summary));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"12\" fill=\"#433b31\">", info_left + 18.0, 114.0) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->description_card.interpretation));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"12\" fill=\"#433b31\">", info_left + 18.0, 136.0) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "Scenario: "));
    HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->description_card.scenario));
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"12\" fill=\"#433b31\">", info_left + 18.0, 158.0) < 0) {
        return HALA_ERR_IO;
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "Workspace: "));
    for (series_index = 0u; series_index < package->workspace_target_count; ++series_index) {
        if (series_index > 0u) {
            HALA_CHECK(hala_visualization_2d__write_literal(file, ", "));
        }
        HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->workspace_targets[series_index]));
    }
    HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));

    if (package->axis_config_table.legend_enabled) {
        for (series_index = 0u; series_index < package->chart_object.series_count; ++series_index) {
            const hala_visualization_2d_series_binding_t* binding = &package->chart_object.series[series_index];
            const hala_visualization_2d_series_style_entry_t* style = hala_visualization_2d__find_style_entry(&package->style_archive, binding->series_id);
            const char* color_hex = (style != NULL && style->color_hex[0] != '\0') ? style->color_hex : "#004E89";
            double y_line = 214.0 + ((double)series_index * 24.0);

            if (fprintf(file, "<line x1=\"%.2f\" y1=\"%.2f\" x2=\"%.2f\" y2=\"%.2f\" stroke=\"%s\" stroke-width=\"3\"/>\n", info_left + 18.0, y_line, info_left + 46.0, y_line, color_hex) < 0) {
                return HALA_ERR_IO;
            }
            if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"12\" fill=\"#433b31\">", info_left + 56.0, y_line + 4.0) < 0) {
                return HALA_ERR_IO;
            }
            HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, binding->label));
            HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
        }
    }

    if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"12\" font-weight=\"700\" fill=\"#2f2922\">Evidence Assets</text>\n", info_left + 18.0, evidence_top) < 0) {
        return HALA_ERR_IO;
    }
    for (series_index = 0u; series_index < package->description_card.evidence_asset_count; ++series_index) {
        if (fprintf(file, "<text x=\"%.2f\" y=\"%.2f\" font-size=\"11\" fill=\"#665d50\">", info_left + 18.0, evidence_top + 20.0 + ((double)series_index * 18.0)) < 0) {
            return HALA_ERR_IO;
        }
        HALA_CHECK(hala_visualization_2d__write_svg_escaped(file, package->description_card.evidence_assets[series_index]));
        HALA_CHECK(hala_visualization_2d__write_literal(file, "</text>\n"));
    }

    HALA_CHECK(hala_visualization_2d__write_literal(file, "</svg>\n"));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_preview_svg_write(
    const hala_visualization_2d_result_object_package_t* package,
    const char*                                          output_path,
    uint32_t                                             width,
    uint32_t                                             height)
{
    FILE* file = NULL;
    hala_status_t status;

    HALA_CHECK_PTR(package);
    HALA_CHECK_PTR(output_path);
    HALA_CHECK(hala_visualization_2d_result_object_package_validate(package));

    status = hala_visualization_2d__open_text_file(output_path, &file);
    if (status != HALA_OK) {
        return status;
    }
    status = hala_visualization_2d__write_preview_svg_internal(file, package, width, height);
    return hala_visualization_2d__close_file(file, status);
}

HALA_EXPORT hala_status_t hala_visualization_2d_acceptance_sample_preview_svg_write(
    const char* sample_id,
    const char* output_path,
    uint32_t    width,
    uint32_t    height)
{
    hala_visualization_2d_result_object_package_t package;

    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(output_path);
    HALA_CHECK(hala_visualization_2d_acceptance_sample_package_init(sample_id, &package));
    return hala_visualization_2d_preview_svg_write(&package, output_path, width, height);
}

HALA_EXPORT hala_status_t hala_visualization_2d_archive_result_object_package(
    const hala_visualization_2d_result_object_package_t* package,
    const hala_visualization_2d_scene_cache_package_t*   scene_cache_package,
    const hala_visualization_2d_acceptance_report_t*     acceptance_report,
    const char*                                          root_path)
{
    return hala_visualization_2d__archive_result_object_package_internal(
        root_path,
        package,
        scene_cache_package,
        acceptance_report);
}

HALA_EXPORT hala_status_t hala_visualization_2d_archive_acceptance_sample(
    const char* sample_id,
    const char* root_path)
{
    hala_visualization_2d_result_object_package_t package;
    hala_visualization_2d_scene_cache_package_t scene_cache_package;
    hala_visualization_2d_acceptance_report_t acceptance_report;
    hala_visualization_2d_workflow_bundle_t workflow_bundle;
    hala_visualization_2d_regression_sample_pack_t regression_sample_pack;
    const hala_visualization_2d_acceptance_sample_t* sample;
    char sample_root[1024];
    char result_root[1024];
    char gallery_root[1024];
    char manifest_path[1024];
    char workflow_bundle_path[1024];
    char sample_manifest_path[1024];
    char regression_pack_path[1024];

    HALA_CHECK_PTR(sample_id);
    HALA_CHECK_PTR(root_path);
    sample = hala_visualization_2d_acceptance_sample_find(sample_id);
    HALA_CHECK_ARG(sample != NULL);
    HALA_CHECK(hala_visualization_2d_acceptance_sample_package_init(sample_id, &package));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_scene_cache_package_init(sample_id, 0u, NULL, NULL, &scene_cache_package));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_report_init(sample_id, &acceptance_report));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_workflow_bundle_init(sample_id, 0u, NULL, NULL, &workflow_bundle));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_regression_sample_pack_init(sample_id, 0u, NULL, NULL, &regression_sample_pack));

    HALA_CHECK(hala_visualization_2d__join_path(sample_root, sizeof(sample_root), root_path, sample_id));
    HALA_CHECK(hala_visualization_2d__join_path(gallery_root, sizeof(gallery_root), sample_root, "visual_regression_gallery"));
    HALA_CHECK(hala_visualization_2d__join_path(result_root, sizeof(result_root), sample_root, "visualization_result_object_pack"));
    HALA_CHECK(hala_visualization_2d__join_path(workflow_bundle_path, sizeof(workflow_bundle_path), result_root, "workflow_bundle.json"));
    HALA_CHECK(hala_visualization_2d__join_path(sample_manifest_path, sizeof(sample_manifest_path), gallery_root, "sample_manifest.json"));
    HALA_CHECK(hala_visualization_2d__join_path(regression_pack_path, sizeof(regression_pack_path), gallery_root, "regression_sample_pack.json"));
    HALA_CHECK(hala_visualization_2d__join_path(manifest_path, sizeof(manifest_path), sample_root, "archive_manifest.json"));

    HALA_CHECK(hala_visualization_2d__archive_result_object_package_internal(
        sample_root,
        &package,
        &scene_cache_package,
        &acceptance_report));
    HALA_CHECK(hala_visualization_2d__write_workflow_bundle_file(workflow_bundle_path, &workflow_bundle));
    HALA_CHECK(hala_visualization_2d__write_sample_manifest_file(sample_manifest_path, sample));
    HALA_CHECK(hala_visualization_2d__write_regression_sample_pack_file(regression_pack_path, &regression_sample_pack, sample));
    HALA_CHECK(hala_visualization_2d__write_archive_manifest_file(manifest_path, sample_id));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_archive_acceptance_samples(
    const char* root_path,
    bool        public_only)
{
    const hala_visualization_2d_foundation_packet_t* packet;
    uint32_t i;

    HALA_CHECK_PTR(root_path);
    packet = hala_visualization_2d__foundation_packet_view_internal();
    HALA_CHECK_ARG(packet != NULL);

    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        if (public_only && !sample->public_example) {
            continue;
        }
        HALA_CHECK(hala_visualization_2d_archive_acceptance_sample(sample->sample_id, root_path));
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_archive_foundation(
    const char* root_path)
{
    const hala_visualization_2d_foundation_packet_t* packet;
    const hala_visualization_2d_foundation_readiness_t* readiness;
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary;
    const hala_visualization_2d_frozen_asset_alignment_report_t* alignment_report;
    const hala_visualization_2d_first_usable_readiness_t* first_usable_readiness;
    hala_visualization_2d_archive_asset_manifest_entry_t manifest_entries[HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT];
    uint32_t manifest_count = 0u;
    char archive_manifest_path[1024];

    HALA_CHECK_PTR(root_path);
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(root_path));

    packet = hala_visualization_2d__foundation_packet_view_internal();
    readiness = hala_visualization_2d__foundation_readiness_view_internal();
    summary = hala_visualization_2d__foundation_asset_validation_summary_view_internal();
    alignment_report = hala_visualization_2d__frozen_asset_alignment_report_view_internal();
    first_usable_readiness = hala_visualization_2d__first_usable_readiness_view_internal();
    HALA_CHECK_ARG(packet != NULL);
    HALA_CHECK_ARG(readiness != NULL);
    HALA_CHECK_ARG(summary != NULL);
    HALA_CHECK_ARG(alignment_report != NULL);
    HALA_CHECK_ARG(first_usable_readiness != NULL);

    HALA_CHECK(hala_visualization_2d__copy_archive_assets(
        root_path,
        manifest_entries,
        &manifest_count));
    HALA_CHECK(hala_visualization_2d__archive_foundation_metadata(
        root_path,
        packet,
        readiness,
        summary,
        alignment_report,
        first_usable_readiness,
        manifest_entries,
        manifest_count));
    HALA_CHECK(hala_visualization_2d__join_path(
        archive_manifest_path,
        sizeof(archive_manifest_path),
        root_path,
        "archive_manifest.json"));
    HALA_CHECK(hala_visualization_2d__write_foundation_archive_manifest_file(
        archive_manifest_path,
        packet,
        manifest_entries,
        manifest_count));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_visualization_2d_archive_workspace(
    const char* root_path,
    bool        public_only)
{
    const hala_visualization_2d_foundation_packet_t* packet;
    const hala_visualization_2d_foundation_readiness_t* readiness;
    const hala_visualization_2d_foundation_asset_validation_summary_t* summary;
    const hala_visualization_2d_frozen_asset_alignment_report_t* alignment_report;
    const hala_visualization_2d_first_usable_readiness_t* first_usable_readiness;
    const hala_visualization_2d_acceptance_sample_t* workspace_surface_sample;
    hala_visualization_2d_workspace_entry_t workspace_entry;
    hala_visualization_2d_result_object_package_t workspace_surface_package;
    hala_visualization_2d_scene_cache_package_t workspace_surface_scene_cache;
    hala_visualization_2d_acceptance_report_t workspace_surface_acceptance_report;
    hala_visualization_2d_archive_asset_manifest_entry_t manifest_entries[HALA_VISUALIZATION_2D_ARCHIVE_ASSET_COUNT];
    uint32_t manifest_count = 0u;
    uint32_t i;
    char workspace_entry_path[1024];
    char workspace_records_path[1024];
    char workflow_bundle_root[1024];
    char sample_pack_root[1024];
    char sample_archive_root[1024];
    char workflow_bundle_path[1024];
    char sample_pack_path[1024];

    HALA_CHECK_PTR(root_path);
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(root_path));

    packet = hala_visualization_2d__foundation_packet_view_internal();
    readiness = hala_visualization_2d__foundation_readiness_view_internal();
    summary = hala_visualization_2d__foundation_asset_validation_summary_view_internal();
    alignment_report = hala_visualization_2d__frozen_asset_alignment_report_view_internal();
    first_usable_readiness = hala_visualization_2d__first_usable_readiness_view_internal();
    HALA_CHECK_ARG(packet != NULL);
    HALA_CHECK_ARG(readiness != NULL);
    HALA_CHECK_ARG(summary != NULL);
    HALA_CHECK_ARG(alignment_report != NULL);
    HALA_CHECK_ARG(first_usable_readiness != NULL);

    HALA_CHECK(hala_visualization_2d_workspace_entry_init(&workspace_entry, public_only));
    HALA_CHECK(hala_visualization_2d_workspace_entry_validate(&workspace_entry));
    workspace_surface_sample = hala_visualization_2d__workspace_surface_sample(packet, public_only);
    HALA_CHECK_ARG(workspace_surface_sample != NULL);
    HALA_CHECK(hala_visualization_2d_acceptance_sample_package_init(
        workspace_surface_sample->sample_id,
        &workspace_surface_package));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_scene_cache_package_init(
        workspace_surface_sample->sample_id,
        0u,
        NULL,
        NULL,
        &workspace_surface_scene_cache));
    HALA_CHECK(hala_visualization_2d_acceptance_sample_report_init(
        workspace_surface_sample->sample_id,
        &workspace_surface_acceptance_report));

    HALA_CHECK(hala_visualization_2d__copy_archive_assets(root_path, manifest_entries, &manifest_count));
    HALA_CHECK(hala_visualization_2d__archive_result_object_package_internal(
        root_path,
        &workspace_surface_package,
        &workspace_surface_scene_cache,
        &workspace_surface_acceptance_report));
    HALA_CHECK(hala_visualization_2d__join_path(workspace_entry_path, sizeof(workspace_entry_path), root_path, "workspace_entry.json"));
    HALA_CHECK(hala_visualization_2d__join_path(workspace_records_path, sizeof(workspace_records_path), root_path, "workspace_records.json"));
    HALA_CHECK(hala_visualization_2d__archive_foundation_metadata(
        root_path,
        packet,
        readiness,
        summary,
        alignment_report,
        first_usable_readiness,
        manifest_entries,
        manifest_count));
    HALA_CHECK(hala_visualization_2d__write_workspace_entry_file(workspace_entry_path, &workspace_entry));
    HALA_CHECK(hala_visualization_2d__write_workspace_records_file(workspace_records_path, packet, public_only));

    HALA_CHECK(hala_visualization_2d__join_path(workflow_bundle_root, sizeof(workflow_bundle_root), root_path, "workflow_bundles"));
    HALA_CHECK(hala_visualization_2d__join_path(sample_pack_root, sizeof(sample_pack_root), root_path, "sample_packs"));
    HALA_CHECK(hala_visualization_2d__join_path(sample_archive_root, sizeof(sample_archive_root), root_path, "samples"));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(workflow_bundle_root));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(sample_pack_root));
    HALA_CHECK(hala_visualization_2d__ensure_directory_recursive(sample_archive_root));

    for (i = 0u; i < packet->acceptance_sample_count; ++i) {
        const hala_visualization_2d_acceptance_sample_t* sample = &packet->acceptance_samples[i];
        hala_visualization_2d_workflow_bundle_t workflow_bundle;
        hala_visualization_2d_regression_sample_pack_t sample_pack;

        if (public_only && !sample->public_example) {
            continue;
        }

        HALA_CHECK(hala_visualization_2d_acceptance_sample_workflow_bundle_init(
            sample->sample_id,
            0u,
            NULL,
            NULL,
            &workflow_bundle));
        HALA_CHECK(hala_visualization_2d_acceptance_sample_regression_sample_pack_init(
            sample->sample_id,
            0u,
            NULL,
            NULL,
            &sample_pack));
        HALA_CHECK(hala_visualization_2d__join_path(
            workflow_bundle_path,
            sizeof(workflow_bundle_path),
            workflow_bundle_root,
            sample->sample_id));
        HALA_CHECK(hala_visualization_2d__join_path(
            sample_pack_path,
            sizeof(sample_pack_path),
            sample_pack_root,
            sample->sample_id));
        {
            char workflow_bundle_json[1024];
            char sample_pack_json[1024];

            if (snprintf(
                    workflow_bundle_json,
                    sizeof(workflow_bundle_json),
                    "%s.json",
                    workflow_bundle_path) < 0 ||
                snprintf(
                    sample_pack_json,
                    sizeof(sample_pack_json),
                    "%s.json",
                    sample_pack_path) < 0)
            {
                return HALA_ERR_IO;
            }
            HALA_CHECK(hala_visualization_2d__write_workflow_bundle_file(
                workflow_bundle_json,
                &workflow_bundle));
            HALA_CHECK(hala_visualization_2d__write_regression_sample_pack_file(
                sample_pack_json,
                &sample_pack,
                sample));
        }
        HALA_CHECK(hala_visualization_2d_archive_acceptance_sample(
            sample->sample_id,
            sample_archive_root));
    }

    return HALA_OK;
}
