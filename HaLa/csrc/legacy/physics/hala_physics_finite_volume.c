#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "hala_physics_finite_volume.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t hala_physics_fv__asset_count_internal(void);
static hala_physics_fv_asset_record_t HALA_PHYSICS_FV_ASSET_RECORDS[];

static void hala_physics_fv__copy_label(char* dst, size_t dst_size, const char* src)
{
    size_t i;
    if (dst == NULL || dst_size == 0u) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    for (i = 0u; i + 1u < dst_size && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static void hala_physics_fv__compose_label(
    char* dst,
    size_t dst_size,
    const char* prefix,
    const char* suffix)
{
    const char* safe_prefix = (prefix != NULL) ? prefix : "";
    const char* safe_suffix = (suffix != NULL) ? suffix : "";
    if (dst == NULL || dst_size == 0u) {
        return;
    }
    (void)snprintf(dst, dst_size, "%s%s", safe_prefix, safe_suffix);
    dst[dst_size - 1u] = '\0';
}

static void hala_physics_fv__compose_sample_asset_path(
    char* dst,
    size_t dst_size,
    const char* root,
    const char* object_id)
{
    const char* safe_root = (root != NULL) ? root : "";
    const char* safe_object_id = (object_id != NULL) ? object_id : "";
    if (dst == NULL || dst_size == 0u) {
        return;
    }
    if (safe_root[0] == '\0') {
        dst[0] = '\0';
        return;
    }
    if (safe_object_id[0] == '\0') {
        hala_physics_fv__copy_label(dst, dst_size, safe_root);
        return;
    }
    (void)snprintf(dst, dst_size, "%s/%s", safe_root, safe_object_id);
    dst[dst_size - 1u] = '\0';
}

static void hala_physics_fv__zero_bytes(void* ptr, size_t count)
{
    if (ptr != NULL && count > 0u) {
        memset(ptr, 0, count);
    }
}

static double* hala_physics_fv__alloc_doubles(size_t count)
{
    double* buffer;
    if (count == 0u) {
        return NULL;
    }
    buffer = (double*)hala_alloc(count * sizeof(double));
    if (buffer != NULL) {
        hala_physics_fv__zero_bytes(buffer, count * sizeof(double));
    }
    return buffer;
}

static hala_status_t hala_physics_fv__copy_doubles(double** out_buffer, const double* src, size_t count)
{
    double* buffer;
    if (out_buffer == NULL || src == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    buffer = hala_physics_fv__alloc_doubles(count);
    if (count > 0u && buffer == NULL) {
        return HALA_ERR_ALLOC;
    }
    if (count > 0u) {
        memcpy(buffer, src, count * sizeof(double));
    }
    *out_buffer = buffer;
    return HALA_OK;
}

static void hala_physics_fv__release_array(const hala_array_t** slot)
{
    if (slot != NULL && *slot != NULL) {
        hala_array_decref((hala_array_t*)(*slot));
        *slot = NULL;
    }
}

static void hala_physics_fv__append_diagnostic(
    char (*diagnostics)[HALA_PHYSICS_FV_LABEL_MAX],
    size_t* diagnostic_count,
    const char* label)
{
    if (diagnostics == NULL || diagnostic_count == NULL || label == NULL) {
        return;
    }
    if (*diagnostic_count >= HALA_PHYSICS_FV_DIAG_MAX) {
        return;
    }
    hala_physics_fv__copy_label(diagnostics[*diagnostic_count], HALA_PHYSICS_FV_LABEL_MAX, label);
    *diagnostic_count += 1u;
}

static void hala_physics_fv__append_diagnostic_block(
    char (*diagnostics)[HALA_PHYSICS_FV_LABEL_MAX],
    size_t* diagnostic_count,
    char const (*src)[HALA_PHYSICS_FV_LABEL_MAX],
    size_t src_count)
{
    size_t i;
    if (diagnostics == NULL || diagnostic_count == NULL || src == NULL) {
        return;
    }
    for (i = 0u; i < src_count; ++i) {
        hala_physics_fv__append_diagnostic(diagnostics, diagnostic_count, src[i]);
    }
}

static double hala_physics_fv__boundary_face_value(
    hala_physics_fv_boundary_spec_t boundary,
    double cell_value,
    double dx_half)
{
    switch (boundary.kind) {
        case HALA_PHYSICS_FV_BOUNDARY_DIRICHLET:
            return boundary.value;
        case HALA_PHYSICS_FV_BOUNDARY_NEUMANN:
            return cell_value - boundary.value * dx_half;
        case HALA_PHYSICS_FV_BOUNDARY_SYMMETRY:
        case HALA_PHYSICS_FV_BOUNDARY_OUTFLOW:
        default:
            return cell_value;
    }
}

static double hala_physics_fv__max_abs(const double* values, size_t count)
{
    size_t i;
    double result = 0.0;
    if (values == NULL) {
        return 0.0;
    }
    for (i = 0u; i < count; ++i) {
        double value = fabs(values[i]);
        if (value > result) {
            result = value;
        }
    }
    return result;
}

static const void* hala_physics_fv__find_record_by_id(
    const void* records,
    size_t count,
    size_t stride,
    size_t id_offset,
    const char* needle)
{
    const unsigned char* base = (const unsigned char*)records;
    size_t i;
    if (records == NULL || needle == NULL || needle[0] == '\0') {
        return NULL;
    }
    for (i = 0u; i < count; ++i) {
        const char* const* candidate =
            (const char* const*)(const void*)(base + i * stride + id_offset);
        if (*candidate != NULL && strcmp(*candidate, needle) == 0) {
            return (const void*)(base + i * stride);
        }
    }
    return NULL;
}

static hala_status_t hala_physics_fv__read_text_file(
    const char* path,
    char** out_text,
    size_t* out_size)
{
    FILE* file;
    long file_size_long;
    size_t file_size;
    size_t read_count;
    char* buffer;

    if (path == NULL || out_text == NULL || out_size == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    file = fopen(path, "rb");
    if (file == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    file_size_long = ftell(file);
    if (file_size_long < 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return (hala_status_t)HALA_ERR_IO;
    }
    if ((unsigned long long)file_size_long > ((unsigned long long)((size_t)-1) - 1ull)) {
        fclose(file);
        return (hala_status_t)HALA_ERR_OVERFLOW;
    }
    file_size = (size_t)file_size_long;
    buffer = (char*)hala_alloc(file_size + 1u);
    if (buffer == NULL) {
        fclose(file);
        return HALA_ERR_ALLOC;
    }
    if (file_size > 0u) {
        read_count = fread(buffer, 1u, file_size, file);
        if (read_count != file_size) {
            fclose(file);
            hala_free(buffer);
            return (hala_status_t)HALA_ERR_IO;
        }
    }
    buffer[file_size] = '\0';
    fclose(file);

    *out_text = buffer;
    *out_size = file_size;
    return HALA_OK;
}

static void hala_physics_fv__compose_asset_fs_path(
    char* dst,
    size_t dst_size,
    const char* root,
    const char* relative_path)
{
    size_t root_length;
    const char* separator = "/";

    if (dst == NULL || dst_size == 0u) {
        return;
    }
    if (relative_path == NULL) {
        dst[0] = '\0';
        return;
    }
    if (root == NULL || root[0] == '\0') {
        hala_physics_fv__copy_label(dst, dst_size, relative_path);
        return;
    }

    root_length = strlen(root);
    if (root_length > 0u && (root[root_length - 1u] == '/' || root[root_length - 1u] == '\\')) {
        separator = "";
    }
    (void)snprintf(dst, dst_size, "%s%s%s", root, separator, relative_path);
    dst[dst_size - 1u] = '\0';
}

static bool hala_physics_fv__starts_with(const char* value, const char* prefix)
{
    size_t prefix_length;
    if (value == NULL || prefix == NULL) {
        return false;
    }
    prefix_length = strlen(prefix);
    return strncmp(value, prefix, prefix_length) == 0;
}

static void hala_physics_fv__normalize_asset_reference(
    char* dst,
    size_t dst_size,
    const char* asset_reference,
    bool trim_json_suffix)
{
    size_t start;
    size_t end;
    size_t write_index = 0u;

    if (dst == NULL || dst_size == 0u) {
        return;
    }
    dst[0] = '\0';
    if (asset_reference == NULL) {
        return;
    }

    start = 0u;
    end = strlen(asset_reference);
    while (start < end && isspace((unsigned char)asset_reference[start]) != 0) {
        start += 1u;
    }
    while (end > start && isspace((unsigned char)asset_reference[end - 1u]) != 0) {
        end -= 1u;
    }

    while (start < end && write_index + 1u < dst_size) {
        char ch = asset_reference[start];
        dst[write_index] = (ch == '\\') ? '/' : ch;
        write_index += 1u;
        start += 1u;
    }
    dst[write_index] = '\0';

    while (write_index > 0u && dst[write_index - 1u] == '/') {
        write_index -= 1u;
        dst[write_index] = '\0';
    }
    if (trim_json_suffix && write_index > 5u && strcmp(dst + write_index - 5u, ".json") == 0) {
        dst[write_index - 5u] = '\0';
    }
}

static const char* hala_physics_fv__foundation_asset_relative_path(const char* asset_path)
{
    static const char* prefix = "rsrc/hala-physics/";
    if (asset_path == NULL) {
        return NULL;
    }
    if (hala_physics_fv__starts_with(asset_path, prefix)) {
        return asset_path + strlen(prefix);
    }
    return asset_path;
}

static const void* hala_physics_fv__find_record_by_asset_path(
    const void* records,
    size_t count,
    size_t stride,
    size_t asset_path_offset,
    const char* asset_path)
{
    const unsigned char* base = (const unsigned char*)records;
    char normalized[HALA_PHYSICS_FV_PATH_MAX];
    const char* needle;
    size_t i;

    hala_physics_fv__normalize_asset_reference(
        normalized,
        sizeof(normalized),
        asset_path,
        true);
    needle = hala_physics_fv__foundation_asset_relative_path(normalized);
    if (needle == NULL || needle[0] == '\0') {
        return NULL;
    }

    for (i = 0u; i < count; ++i) {
        const unsigned char* record = base + (i * stride);
        const char* candidate = *(const char* const*)(record + asset_path_offset);
        char candidate_buffer[HALA_PHYSICS_FV_PATH_MAX];
        const char* candidate_key;

        if (candidate == NULL || candidate[0] == '\0') {
            continue;
        }

        hala_physics_fv__normalize_asset_reference(
            candidate_buffer,
            sizeof(candidate_buffer),
            candidate,
            true);
        candidate_key = hala_physics_fv__foundation_asset_relative_path(candidate_buffer);
        if (candidate_key != NULL && strcmp(candidate_key, needle) == 0) {
            return record;
        }
    }

    return NULL;
}

static const hala_physics_fv_asset_record_t* hala_physics_fv__foundation_asset_record_from_reference(
    const char* asset_reference,
    const char** out_relative_path)
{
    char normalized[HALA_PHYSICS_FV_PATH_MAX];
    size_t i;

    hala_physics_fv__normalize_asset_reference(
        normalized,
        sizeof(normalized),
        asset_reference,
        false);
    if (normalized[0] == '\0') {
        return NULL;
    }

    for (i = 0u; i < hala_physics_fv__asset_count_internal(); ++i) {
        const hala_physics_fv_asset_record_t* asset = &HALA_PHYSICS_FV_ASSET_RECORDS[i];
        const char* relative_path = hala_physics_fv__foundation_asset_relative_path(asset->asset_path);
        if (strcmp(asset->asset_id, normalized) == 0 ||
            strcmp(asset->asset_path, normalized) == 0 ||
            (relative_path != NULL && strcmp(relative_path, normalized) == 0)) {
            if (out_relative_path != NULL) {
                *out_relative_path = relative_path;
            }
            return asset;
        }
    }
    return NULL;
}

static const hala_physics_fv_acceptance_case_t* hala_physics_fv__acceptance_case_from_pack_asset_path(
    const char* asset_path,
    const char* prefix)
{
    char normalized[HALA_PHYSICS_FV_PATH_MAX];
    const char* case_id;

    hala_physics_fv__normalize_asset_reference(
        normalized,
        sizeof(normalized),
        asset_path,
        true);
    if (normalized[0] == '\0' || prefix == NULL || !hala_physics_fv__starts_with(normalized, prefix)) {
        return NULL;
    }

    case_id = normalized + strlen(prefix);
    if (case_id[0] == '\0' || strchr(case_id, '/') != NULL) {
        return NULL;
    }
    return hala_physics_fv_acceptance_case_find(case_id);
}

static void hala_physics_fv__append_drift_field(
    hala_physics_fv_foundation_asset_status_t* status,
    const char* field)
{
    if (status == NULL || field == NULL) {
        return;
    }
    if (status->drift_field_count >= HALA_PHYSICS_FV_DRIFT_FIELD_MAX) {
        return;
    }
    hala_physics_fv__copy_label(
        status->drift_fields[status->drift_field_count],
        HALA_PHYSICS_FV_LABEL_MAX,
        field);
    status->drift_field_count += 1u;
}

static const char* const HALA_PHYSICS_FV_PUBLIC_CAPABILITIES[] = {
    "formal_control_volume_object",
    "formal_flux_table",
    "formal_discretization_record",
    "formal_interpretation_report",
    "workflow_fluid_object_modeling_and_boundary_confirmation",
    "workflow_mesh_asset_and_material_loading",
    "workflow_solver_strategy_and_turbulence_configuration",
    "finite_volume_formal_objects",
    "finite_volume_workflow_contracts",
    "finite_volume_acceptance_gates",
    "finite_volume_template_assets",
    "finite_volume_stage_deliverables",
    "finite_volume_external_bridges",
    "finite_volume_capability_contracts",
    "finite_volume_relationship_contracts",
    "finite_volume_promotion_rules",
    "finite_volume_workspace_route_contracts",
    "finite_volume_foundation_readiness",
    "finite_volume_foundation_commitment_ledger",
    "finite_volume_foundation_packet",
    "finite_volume_acceptance_suite",
    "finite_volume_result_object_packs",
    "finite_volume_field_cache_packs",
    "finite_volume_regression_sample_packs",
    "finite_volume_workspace_entry"
};

static const char* const HALA_PHYSICS_FV_INTERNAL_CAPABILITIES[] = {
    "ansys_fluent_workflow_reference",
    "openfoam_capability_threshold",
    "comsol_result_interpretation_threshold",
    "avx2_flux_reconstruction_evaluation",
    "avx512_pressure_velocity_turbulence_evaluation",
    "cuda_field_solve_postprocess_evaluation",
    "external_bridge_exit_plan"
};

static const char* const HALA_PHYSICS_FV_INTEGRATION_TARGETS[] = {
    "fluid_thermal_result_object_package",
    "solver_and_field_cache_package",
    "industrial_case_and_public_regression_package",
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space"
};

static const char* const HALA_PHYSICS_FV_RUNTIME_ALIGNMENT[] = {
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core"
};

static const char* const HALA_PHYSICS_FV_REFERENCE_PROFILES[] = {
    "ansys_fluent_workflow_reference",
    "openfoam_capability_threshold",
    "comsol_result_interpretation_threshold"
};

static const char* const HALA_PHYSICS_FV_FROZEN_OBJECTS[] = {
    "control_volume_object",
    "flux_table",
    "discretization_record",
    "interpretation_report"
};

static const char* const HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES[] = {
    "avx2_flux_reconstruction_evaluation",
    "avx512_pressure_velocity_turbulence_evaluation",
    "cuda_field_solve_postprocess_evaluation"
};

static const char* const HALA_PHYSICS_FV_ASSET_PATHS[] = {
    "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
    "rsrc/hala-physics/foundation_packet.json",
    "rsrc/hala-physics/workspace_entry.json",
    "rsrc/hala-physics/teaching_samples/control_volume_scalar_transport.json",
    "rsrc/hala-physics/research_samples/mesh_import_boundary_reproduction.json",
    "rsrc/hala-physics/industrial_samples/regression_case_pack.json",
    "rsrc/hala-physics/performance_profiles/foundation_frozen_face_update_baseline.json",
    "rsrc/hala-physics/performance_profiles/hardware_promotion_evaluation.json",
    "fluid_thermal_result_object_package/result_object_pack",
    "solver_and_field_cache_package/field_cache_pack",
    "industrial_case_and_public_regression_package/finite_volume_sample_pack",
    "unified_desktop_shell_workspace/finite_volume_workspace_entry",
    "unified_task_scheduler/finite_volume_workspace_entry",
    "unified_project_engineering_space/finite_volume_workspace_entry"
};

static hala_physics_fv_asset_record_t HALA_PHYSICS_FV_ASSET_RECORDS[] = {
    {
        "finite_volume_foundation_freeze_manifest",
        "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
        NULL,
        0u
    },
    { "foundation_packet", "rsrc/hala-physics/foundation_packet.json", NULL, 0u },
    { "workspace_entry", "rsrc/hala-physics/workspace_entry.json", NULL, 0u },
    {
        "control_volume_scalar_transport_teaching_sample",
        "rsrc/hala-physics/teaching_samples/control_volume_scalar_transport.json",
        NULL,
        0u
    },
    {
        "mesh_import_boundary_reproduction",
        "rsrc/hala-physics/research_samples/mesh_import_boundary_reproduction.json",
        NULL,
        0u
    },
    {
        "industrial_regression_case_pack",
        "rsrc/hala-physics/industrial_samples/regression_case_pack.json",
        NULL,
        0u
    },
    {
        "foundation_frozen_face_update_baseline",
        "rsrc/hala-physics/performance_profiles/foundation_frozen_face_update_baseline.json",
        NULL,
        0u
    },
    {
        "hardware_promotion_evaluation",
        "rsrc/hala-physics/performance_profiles/hardware_promotion_evaluation.json",
        NULL,
        0u
    }
};

static bool HALA_PHYSICS_FV_ASSET_LOAD_ATTEMPTED[
    sizeof(HALA_PHYSICS_FV_ASSET_RECORDS) / sizeof(HALA_PHYSICS_FV_ASSET_RECORDS[0])] = { false };
static hala_status_t HALA_PHYSICS_FV_ASSET_LOAD_STATUS[
    sizeof(HALA_PHYSICS_FV_ASSET_RECORDS) / sizeof(HALA_PHYSICS_FV_ASSET_RECORDS[0])] = { 0 };

static size_t hala_physics_fv__asset_count_internal(void)
{
    return sizeof(HALA_PHYSICS_FV_ASSET_RECORDS) / sizeof(HALA_PHYSICS_FV_ASSET_RECORDS[0]);
}

static hala_status_t hala_physics_fv__try_load_asset_payload(
    const char* relative_path,
    char** out_text,
    size_t* out_size)
{
    static const char* const root_env_names[] = {
        "HALA_PHYSICS_FV_PROJECT_ROOT",
        "HALA_PROJECT_ROOT"
    };
    char resolved_path[512];
    hala_status_t status;
    size_t i;

    if (relative_path == NULL || out_text == NULL || out_size == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    for (i = 0u; i < sizeof(root_env_names) / sizeof(root_env_names[0]); ++i) {
        const char* root = getenv(root_env_names[i]);
        if (root == NULL || root[0] == '\0') {
            continue;
        }
        hala_physics_fv__compose_asset_fs_path(resolved_path, sizeof(resolved_path), root, relative_path);
        status = hala_physics_fv__read_text_file(resolved_path, out_text, out_size);
        if (status == HALA_OK) {
            return HALA_OK;
        }
    }

    return hala_physics_fv__read_text_file(relative_path, out_text, out_size);
}

static hala_status_t hala_physics_fv__ensure_asset_loaded(size_t index)
{
    hala_status_t status;
    char* payload_json = NULL;
    size_t payload_size = 0u;

    if (index >= hala_physics_fv__asset_count_internal()) {
        return HALA_ERR_INVALID_ARG;
    }
    if (HALA_PHYSICS_FV_ASSET_LOAD_ATTEMPTED[index]) {
        return HALA_PHYSICS_FV_ASSET_LOAD_STATUS[index];
    }

    HALA_PHYSICS_FV_ASSET_LOAD_ATTEMPTED[index] = true;
    status = hala_physics_fv__try_load_asset_payload(
        HALA_PHYSICS_FV_ASSET_RECORDS[index].asset_path,
        &payload_json,
        &payload_size);
    HALA_PHYSICS_FV_ASSET_LOAD_STATUS[index] = status;
    if (status != HALA_OK) {
        return status;
    }

    HALA_PHYSICS_FV_ASSET_RECORDS[index].payload_json = payload_json;
    HALA_PHYSICS_FV_ASSET_RECORDS[index].payload_size = payload_size;
    return HALA_OK;
}

static hala_status_t hala_physics_fv__collect_public_sample_ids(
    const hala_physics_fv_regression_sample_pack_t* samples,
    size_t sample_count,
    const char* const** out_ids,
    size_t* out_count)
{
    const char** ids;
    size_t public_count = 0u;
    size_t write_index = 0u;
    size_t i;

    if (out_ids == NULL || out_count == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    *out_ids = NULL;
    *out_count = 0u;

    for (i = 0u; i < sample_count; ++i) {
        if (samples != NULL && samples[i].public_case) {
            public_count += 1u;
        }
    }
    if (public_count == 0u) {
        return HALA_OK;
    }

    ids = (const char**)hala_alloc(public_count * sizeof(const char*));
    if (ids == NULL) {
        return HALA_ERR_ALLOC;
    }
    for (i = 0u; i < sample_count; ++i) {
        if (samples != NULL && samples[i].public_case) {
            ids[write_index] = samples[i].sample_id;
            write_index += 1u;
        }
    }

    *out_ids = ids;
    *out_count = public_count;
    return HALA_OK;
}

static const char* const HALA_PHYSICS_FV_WORKSPACE_ENTRY_ID =
    "workspace_entry.control_volume_finite_volume_framework";

static const hala_physics_fv_bridge_policy_t HALA_PHYSICS_FV_BRIDGE_POLICIES[] = {
    { "ansys_fluent_reference_bridge", "workflow_reference_only" },
    { "openfoam_threshold_bridge", "capability_bar_and_template_reference_only" },
    { "comsol_interpretation_bridge", "result_interpretation_reference_only" },
    { "mesh_format_ingress_bridge", "temporary_bridge_with_exit_plan" }
};

static const char* const HALA_PHYSICS_FV_WORKFLOW_MODELING[] = {
    "fluid_object_modeling_and_boundary_confirmation",
    "mesh_asset_and_material_loading",
    "solver_strategy_and_turbulence_configuration"
};

static const char* const HALA_PHYSICS_FV_WORKFLOW_MESH[] = {
    "mesh_asset_and_material_loading",
    "solver_strategy_and_turbulence_configuration"
};

static const char* const HALA_PHYSICS_FV_WORKFLOW_SOLVER[] = {
    "solver_strategy_and_turbulence_configuration",
    "teaching_sample_delivery",
    "mesh_import_boundary_reproduction"
};
static const char* const HALA_PHYSICS_FV_OWNER_SOLVER_ONLY[] = {
    "solver_strategy_and_turbulence_configuration"
};

static const hala_physics_fv_formal_object_t HALA_PHYSICS_FV_FORMAL_OBJECTS[] = {
    { "control_volume_object", "Control Volume Object", "fluid_thermal_result_object_package/control_volume_object", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_INTEGRATION_TARGETS, 6u },
    { "flux_table", "Flux Table", "solver_and_field_cache_package/flux_table", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_WORKFLOW_MESH, 2u, HALA_PHYSICS_FV_INTEGRATION_TARGETS, 6u },
    { "discretization_record", "Discretization Record", "solver_and_field_cache_package/discretization_record", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_INTEGRATION_TARGETS, 6u },
    { "interpretation_report", "Interpretation Report", "fluid_thermal_result_object_package/interpretation_report", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_WORKFLOW_SOLVER, 3u, HALA_PHYSICS_FV_INTEGRATION_TARGETS, 6u }
};

static const char* const HALA_PHYSICS_FV_PACKAGE_BINDINGS_CONTROL_VOLUME[] = {
    "fluid_thermal_result_object_package/control_volume_object",
    "fluid_thermal_result_object_package/result_object_pack"
};
static const char* const HALA_PHYSICS_FV_PACKAGE_BINDINGS_FLUX_TABLE[] = {
    "solver_and_field_cache_package/flux_table",
    "solver_and_field_cache_package/field_cache_pack"
};
static const char* const HALA_PHYSICS_FV_PACKAGE_BINDINGS_DISCRETIZATION[] = {
    "solver_and_field_cache_package/discretization_record",
    "solver_and_field_cache_package/field_cache_pack"
};
static const char* const HALA_PHYSICS_FV_PACKAGE_BINDINGS_INTERPRETATION[] = {
    "fluid_thermal_result_object_package/interpretation_report",
    "industrial_case_and_public_regression_package/finite_volume_sample_pack"
};
static const char* const HALA_PHYSICS_FV_CONTROL_VOLUME_PARAMETER_FIELDS[] = {
    "control_volume_id",
    "mesh_asset_id",
    "material_asset_id",
    "cell_centers",
    "cell_widths",
    "cell_volumes",
    "face_areas",
    "left_boundary",
    "right_boundary"
};
static const char* const HALA_PHYSICS_FV_FLUX_TABLE_PARAMETER_FIELDS[] = {
    "control_volume_id",
    "reconstruction_scheme",
    "face_velocity",
    "face_diffusivity",
    "convective_flux",
    "diffusive_flux",
    "total_flux"
};
static const char* const HALA_PHYSICS_FV_DISCRETIZATION_PARAMETER_FIELDS[] = {
    "control_volume_id",
    "equation_name",
    "time_step",
    "cfl",
    "balance_error",
    "residual_l1",
    "convection_scheme",
    "diffusion_scheme",
    "time_integration",
    "pressure_velocity_coupling",
    "turbulence_model",
    "source_term",
    "old_field",
    "updated_field"
};
static const char* const HALA_PHYSICS_FV_INTERPRETATION_PARAMETER_FIELDS[] = {
    "control_volume_id",
    "workflow_lane",
    "min_field",
    "max_field",
    "balance_error",
    "overshoot",
    "undershoot",
    "throughput_ratio",
    "functional_completeness",
    "numerical_stability",
    "performance_ceiling"
};
static const char* const HALA_PHYSICS_FV_CONTROL_VOLUME_INTERPRETATION_FOCUS[] = {
    "cell geometry and boundary payloads are the authoritative control-volume carrier for mesh and boundary replay",
    "geometry payloads stay allocator-backed and tensor-aligned inside the shared array boundary",
    "control-volume identity is the frozen bridge into result object packs and whole-machine workspace routes"
};
static const char* const HALA_PHYSICS_FV_FLUX_TABLE_INTERPRETATION_FOCUS[] = {
    "face fluxes are the authoritative cache object for mesh, material, and boundary replay diagnostics",
    "reconstruction metadata stays frozen so AVX2 and other hardware evaluations never change public semantics",
    "flux totals remain the stable evidence path into field cache packages"
};
static const char* const HALA_PHYSICS_FV_DISCRETIZATION_INTERPRETATION_FOCUS[] = {
    "discretization records freeze the update formula, residual trace, and transport balance evidence",
    "pressure-velocity and turbulence fields remain public metadata even when only reference models are active",
    "updated_field is the authoritative input to interpretation reports and regression packs"
};
static const char* const HALA_PHYSICS_FV_INTERPRETATION_INTERPRETATION_FOCUS[] = {
    "interpretation reports are the frozen explanation carrier for application researchers",
    "functional, stability, and performance gates must be readable without inspecting low-level buffers",
    "result explanations stay hala-owned even when external projects define comparison thresholds"
};

static const hala_physics_fv_object_semantic_contract_t HALA_PHYSICS_FV_OBJECT_SEMANTICS[] = {
    { "control_volume_object", "Frozen carrier for cell topology, geometry metrics, boundary semantics, and whole-machine bindings.", HALA_PHYSICS_FV_OBJECT_VERSION_TAG, HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_PACKAGE_BINDINGS_CONTROL_VOLUME, 2u, HALA_PHYSICS_FV_RUNTIME_ALIGNMENT, 5u, HALA_PHYSICS_FV_CONTROL_VOLUME_PARAMETER_FIELDS, 9u, HALA_PHYSICS_FV_CONTROL_VOLUME_INTERPRETATION_FOCUS, 3u },
    { "flux_table", "Frozen face-centered transport cache for reconstruction, diffusion, and total flux evidence.", HALA_PHYSICS_FV_OBJECT_VERSION_TAG, HALA_PHYSICS_FV_WORKFLOW_MESH, 2u, HALA_PHYSICS_FV_PACKAGE_BINDINGS_FLUX_TABLE, 2u, HALA_PHYSICS_FV_RUNTIME_ALIGNMENT, 5u, HALA_PHYSICS_FV_FLUX_TABLE_PARAMETER_FIELDS, 7u, HALA_PHYSICS_FV_FLUX_TABLE_INTERPRETATION_FOCUS, 3u },
    { "discretization_record", "Frozen discrete-update record for transport balance, residual trace, and solver metadata.", HALA_PHYSICS_FV_OBJECT_VERSION_TAG, HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_PACKAGE_BINDINGS_DISCRETIZATION, 2u, HALA_PHYSICS_FV_RUNTIME_ALIGNMENT, 5u, HALA_PHYSICS_FV_DISCRETIZATION_PARAMETER_FIELDS, 14u, HALA_PHYSICS_FV_DISCRETIZATION_INTERPRETATION_FOCUS, 3u },
    { "interpretation_report", "Frozen explanation object that translates field updates into functional, stability, and performance conclusions.", HALA_PHYSICS_FV_OBJECT_VERSION_TAG, HALA_PHYSICS_FV_WORKFLOW_SOLVER, 3u, HALA_PHYSICS_FV_PACKAGE_BINDINGS_INTERPRETATION, 2u, HALA_PHYSICS_FV_RUNTIME_ALIGNMENT, 5u, HALA_PHYSICS_FV_INTERPRETATION_PARAMETER_FIELDS, 11u, HALA_PHYSICS_FV_INTERPRETATION_INTERPRETATION_FOCUS, 3u }
};

static const char* const HALA_PHYSICS_FV_OBJECTS_MODELING[] = { "control_volume_object", "discretization_record" };
static const char* const HALA_PHYSICS_FV_OBJECTS_MESH[] = { "control_volume_object", "flux_table" };
static const char* const HALA_PHYSICS_FV_OBJECTS_SOLVER[] = { "control_volume_object", "flux_table", "discretization_record", "interpretation_report" };
static const char* const HALA_PHYSICS_FV_OUTPUTS_MODELING[] = { "control_volume_object", "discretization_record" };
static const char* const HALA_PHYSICS_FV_OUTPUTS_MESH[] = { "control_volume_object", "flux_table" };
static const char* const HALA_PHYSICS_FV_OUTPUTS_SOLVER[] = { "discretization_record", "interpretation_report" };
static const char* const HALA_PHYSICS_FV_EVIDENCE_FORMAL_OBJECTS[] = {
    "fluid_thermal_result_object_package/control_volume_object",
    "solver_and_field_cache_package/flux_table",
    "solver_and_field_cache_package/discretization_record",
    "fluid_thermal_result_object_package/interpretation_report"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_WORKFLOWS[] = {
    "fluid_object_modeling_and_boundary_confirmation",
    "mesh_asset_and_material_loading",
    "solver_strategy_and_turbulence_configuration"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_STABILITY[] = {
    "teaching_samples/control_volume_scalar_transport",
    "research_samples/mesh_import_boundary_reproduction"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_PERFORMANCE[] = {
    "industrial_samples/regression_case_pack",
    "performance_profiles/foundation_frozen_face_update_baseline"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_ROUTE_CONTRACTS[] = {
    "unified_desktop_shell_workspace/finite_volume_workspace_entry",
    "unified_task_scheduler/finite_volume_workspace_entry",
    "unified_project_engineering_space/finite_volume_workspace_entry",
    "rsrc/hala-physics/workspace_entry.json"
};

static const hala_physics_fv_workflow_contract_t HALA_PHYSICS_FV_WORKFLOWS[] = {
    { "fluid_object_modeling_and_boundary_confirmation", "Fluid Object Modeling And Boundary Confirmation", HALA_PHYSICS_FV_OBJECTS_MODELING, 2u, HALA_PHYSICS_FV_OUTPUTS_MODELING, 2u, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE },
    { "mesh_asset_and_material_loading", "Mesh Asset And Material Loading", HALA_PHYSICS_FV_OBJECTS_MESH, 2u, HALA_PHYSICS_FV_OUTPUTS_MESH, 2u, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE },
    { "solver_strategy_and_turbulence_configuration", "Solver Strategy And Turbulence Configuration", HALA_PHYSICS_FV_OBJECTS_SOLVER, 4u, HALA_PHYSICS_FV_OUTPUTS_SOLVER, 2u, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE }
};

static const hala_physics_fv_acceptance_gate_t HALA_PHYSICS_FV_ACCEPTANCE_GATES[] = {
    { "functional_object_coverage", HALA_PHYSICS_FV_GATE_FUNCTIONAL_COMPLETENESS, "formal_object_coverage_ratio", ">=", 1.0, "ratio", HALA_PHYSICS_FV_EVIDENCE_FORMAL_OBJECTS, 4u },
    { "workflow_coverage", HALA_PHYSICS_FV_GATE_FUNCTIONAL_COMPLETENESS, "required_workflow_coverage_ratio", ">=", 1.0, "ratio", HALA_PHYSICS_FV_EVIDENCE_WORKFLOWS, 3u },
    { "workspace_route_coverage", HALA_PHYSICS_FV_GATE_FUNCTIONAL_COMPLETENESS, "whole_machine_route_coverage_ratio", ">=", 1.0, "ratio", HALA_PHYSICS_FV_EVIDENCE_ROUTE_CONTRACTS, 4u },
    { "transport_balance_and_boundedness", HALA_PHYSICS_FV_GATE_NUMERICAL_STABILITY, "max_balance_error_and_overshoot", "<=", 0.05, "normalized_error", HALA_PHYSICS_FV_EVIDENCE_STABILITY, 2u },
    { "frozen_baseline_face_updates", HALA_PHYSICS_FV_GATE_PERFORMANCE_CEILING, "normalized_face_update_ratio", ">=", 1.0, "baseline_ratio", HALA_PHYSICS_FV_EVIDENCE_PERFORMANCE, 2u }
};

static const hala_physics_fv_template_asset_t HALA_PHYSICS_FV_TEMPLATE_ASSETS[] = {
    { "control_volume_teaching_sample", "Control volume and finite volume teaching sample", "solver_strategy_and_turbulence_configuration", "teaching_samples/control_volume_scalar_transport", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, "ansys_fluent_workflow_reference" },
    { "mesh_import_boundary_reproduction", "Mesh import and boundary reproduction for research reuse", "mesh_asset_and_material_loading", "research_samples/mesh_import_boundary_reproduction", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, "openfoam_capability_threshold" },
    { "industrial_regression_case_pack", "Industrial operating condition regression case pack", "solver_strategy_and_turbulence_configuration", "industrial_samples/regression_case_pack", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, "comsol_result_interpretation_threshold" },
    { "hardware_promotion_evaluation", "AVX2 AVX512 CUDA promotion evaluation", "solver_strategy_and_turbulence_configuration", "performance_profiles/hardware_promotion_evaluation", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, "openfoam_capability_threshold" }
};

static const char* const HALA_PHYSICS_FV_AUDIENCE_ALL[] = {
    "fluid_thermal_analysis_algorithm_engineer",
    "fluid_thermal_analysis_application_researcher"
};

static const char* const HALA_PHYSICS_FV_AUDIENCE_ALGO_ONLY[] = {
    "fluid_thermal_analysis_algorithm_engineer"
};

static const hala_physics_fv_stage_deliverable_t HALA_PHYSICS_FV_STAGE_DELIVERABLES[] = {
    { "foundation_function_contracts", "function", "fluid_thermal_result_object_package/result_object_pack", HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_AUDIENCE_ALL, 2u },
    { "foundation_performance_baseline", "performance", "performance_profiles/foundation_frozen_face_update_baseline", HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_AUDIENCE_ALGO_ONLY, 1u },
    { "foundation_diagnostic_contracts", "diagnostics", "runtime.error_model", HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_AUDIENCE_ALL, 2u },
    { "foundation_reference_documentation", "documentation", "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json", HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_AUDIENCE_ALL, 2u },
    { "foundation_template_assets", "templates", "teaching_samples/control_volume_scalar_transport", HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_AUDIENCE_ALL, 2u },
    { "foundation_public_samples", "public_samples", "research_samples/mesh_import_boundary_reproduction", HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_AUDIENCE_ALL, 2u }
};

static const hala_physics_fv_external_bridge_t HALA_PHYSICS_FV_EXTERNAL_BRIDGES[] = {
    { "ansys_fluent_reference_bridge", "ansys_fluent", "workflow wording, migration review, and acceptance checklist comparison only during foundation_freeze", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, "retain only frozen workflow references after hala-owned result packs and reports are validated in public workflows", "formal workflow contracts and acceptance samples are reviewed without replaying Ansys Fluent projects" },
    { "openfoam_threshold_bridge", "openfoam", "capability bar, template threshold, and hardware promotion comparison only during foundation_freeze", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, "move all retained thresholds into hala-owned template assets and performance profiles before first_usable_capability", "template assets and hardware baselines are maintained without importing OpenFOAM case assets" },
    { "comsol_interpretation_bridge", "comsol_cfd", "result interpretation threshold and explanation review only during foundation_freeze", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, "freeze hala-owned interpretation reports and public regression samples before first_usable_capability", "interpretation reports are approved from hala-owned result objects without replaying COMSOL studies" },
    { "mesh_format_ingress_bridge", "legacy_mesh_format", "one-way mesh and boundary bridge for research reproduction samples during foundation_freeze only", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, "promote imported mesh and boundary assets into hala-owned result and cache packs before first_usable_capability", "research reproduction samples load from hala-owned mesh, boundary, and regression assets without ad-hoc bridge code" }
};

static const char* const HALA_PHYSICS_FV_EVIDENCE_RESULT_PACKS[] = {
    "fluid_thermal_result_object_package/result_object_pack",
    "industrial_case_and_public_regression_package/finite_volume_sample_pack"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_FIELD_CACHE_PACKS[] = {
    "solver_and_field_cache_package/field_cache_pack",
    "performance_profiles/foundation_frozen_face_update_baseline"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_REGRESSION_PACKS[] = {
    "industrial_case_and_public_regression_package/finite_volume_sample_pack",
    "industrial_samples/regression_case_pack"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_WORKSPACE_ENTRY[] = {
    "unified_desktop_shell_workspace/finite_volume_workspace_entry",
    "rsrc/hala-physics/workspace_entry.json"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_READINESS[] = {
    "rsrc/hala-physics/foundation_packet.json",
    "rsrc/hala-physics/workspace_entry.json"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_MANIFEST_RESEARCH[] = {
    "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
    "research_samples/mesh_import_boundary_reproduction"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_RUNTIME_PACKET[] = {
    "runtime.error_model",
    "rsrc/hala-physics/foundation_packet.json"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_MEMORY_FIELD_CACHE[] = {
    "memory.object_pool",
    "solver_and_field_cache_package/field_cache_pack"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_ARRAY_CONTROL_VOLUME[] = {
    "array.tensor_sparse_container",
    "fluid_thermal_result_object_package/control_volume_object"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_REFERENCE_ANSYS[] = {
    "ansys_fluent_workflow_reference",
    "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_REFERENCE_OPENFOAM[] = {
    "openfoam_capability_threshold",
    "performance_profiles/hardware_promotion_evaluation"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_REFERENCE_COMSOL[] = {
    "comsol_result_interpretation_threshold",
    "fluid_thermal_result_object_package/interpretation_report"
};
static const char* const HALA_PHYSICS_FV_EVIDENCE_TEMPLATE_BASELINES[] = {
    "teaching_samples/control_volume_scalar_transport",
    "research_samples/mesh_import_boundary_reproduction",
    "performance_profiles/foundation_frozen_face_update_baseline"
};

static const hala_physics_fv_capability_contract_t HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[] = {
    { "formal_control_volume_object", "Formal Control Volume Object", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "foundation_freeze", HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_EVIDENCE_RESULT_PACKS, 2u },
    { "formal_flux_table", "Formal Flux Table", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "foundation_freeze", HALA_PHYSICS_FV_WORKFLOW_MESH, 2u, HALA_PHYSICS_FV_EVIDENCE_FIELD_CACHE_PACKS, 2u },
    { "formal_discretization_record", "Formal Discretization Record", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "foundation_freeze", HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_EVIDENCE_FIELD_CACHE_PACKS, 2u },
    { "formal_interpretation_report", "Formal Interpretation Report", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "foundation_freeze", HALA_PHYSICS_FV_OWNER_SOLVER_ONLY, 1u, HALA_PHYSICS_FV_EVIDENCE_RESULT_PACKS, 2u },
    { "finite_volume_result_object_packs", "Finite Volume Result Object Packs", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "first_usable_capability", HALA_PHYSICS_FV_OWNER_SOLVER_ONLY, 1u, HALA_PHYSICS_FV_EVIDENCE_RESULT_PACKS, 2u },
    { "finite_volume_field_cache_packs", "Finite Volume Field Cache Packs", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "first_usable_capability", HALA_PHYSICS_FV_WORKFLOW_MESH, 2u, HALA_PHYSICS_FV_EVIDENCE_FIELD_CACHE_PACKS, 2u },
    { "finite_volume_regression_sample_packs", "Finite Volume Regression Sample Packs", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "first_usable_capability", HALA_PHYSICS_FV_WORKFLOW_MESH, 2u, HALA_PHYSICS_FV_EVIDENCE_REGRESSION_PACKS, 2u },
    { "finite_volume_workspace_entry", "Finite Volume Workspace Entry", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "first_usable_capability", HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_EVIDENCE_WORKSPACE_ENTRY, 2u },
    { "finite_volume_workspace_route_contracts", "Finite Volume Workspace Route Contracts", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "foundation_freeze", HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_EVIDENCE_ROUTE_CONTRACTS, 4u },
    { "finite_volume_foundation_readiness", "Finite Volume Foundation Readiness", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "first_usable_capability", HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_EVIDENCE_READINESS, 2u },
    { "external_bridge_exit_plan", "External Bridge Exit Plan", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "first_usable_capability", HALA_PHYSICS_FV_WORKFLOW_MESH, 2u, HALA_PHYSICS_FV_EVIDENCE_MANIFEST_RESEARCH, 2u },
    { "avx2_flux_reconstruction_evaluation", "AVX2 Flux Reconstruction Evaluation", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "performance_closure", HALA_PHYSICS_FV_OWNER_SOLVER_ONLY, 1u, HALA_PHYSICS_FV_EVIDENCE_PERFORMANCE, 2u },
    { "avx512_pressure_velocity_turbulence_evaluation", "AVX-512 Pressure Velocity Turbulence Evaluation", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "performance_closure", HALA_PHYSICS_FV_OWNER_SOLVER_ONLY, 1u, HALA_PHYSICS_FV_EVIDENCE_PERFORMANCE, 2u },
    { "cuda_field_solve_postprocess_evaluation", "CUDA Field Solve And Postprocess Evaluation", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, "performance_closure", HALA_PHYSICS_FV_OWNER_SOLVER_ONLY, 1u, HALA_PHYSICS_FV_EVIDENCE_REGRESSION_PACKS, 2u }
};

static const hala_physics_fv_relationship_contract_t HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[] = {
    { "workflow_fluid_object_modeling_and_boundary_confirmation", "fluid_object_modeling_and_boundary_confirmation", "workflow_service", "control_volume_object and discretization_record directly support fluid object modeling and boundary confirmation during foundation_freeze and first usable capability.", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_EVIDENCE_FORMAL_OBJECTS, 4u },
    { "workflow_mesh_asset_and_material_loading", "mesh_asset_and_material_loading", "workflow_service", "control_volume_object and flux_table directly support mesh asset ingestion, material loading, and boundary replay without private cache formats.", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_EVIDENCE_STABILITY, 2u },
    { "workflow_solver_strategy_and_turbulence_configuration", "solver_strategy_and_turbulence_configuration", "workflow_service", "all four frozen objects and both pack types directly support solver strategy selection, turbulence configuration, and interpretation in the mainline workflow.", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_EVIDENCE_RESULT_PACKS, 2u },
    { "shared_runtime_and_error_model", "unified_runtime_and_error_model", "shared_foundation_alignment", "finite-volume diagnostics, gate states, and promotion readiness reuse the unified runtime error model and diagnostic tag vocabulary.", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_EVIDENCE_RUNTIME_PACKET, 2u },
    { "shared_memory_allocator_and_object_pool", "unified_memory_allocator_and_object_pool", "shared_foundation_alignment", "cell and face payloads must remain inside shared allocator and object pool boundaries rather than introducing private finite-volume caches.", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_EVIDENCE_MEMORY_FIELD_CACHE, 2u },
    { "shared_array_tensor_sparse_container", "array_tensor_and_sparse_container", "shared_foundation_alignment", "control-volume geometry and field payloads stay tensor-aligned and do not bypass the shared array and sparse container operator exit.", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_EVIDENCE_ARRAY_CONTROL_VOLUME, 2u },
    { "whole_machine_workspace_entry", "unified_desktop_shell_workspace", "whole_machine_integration", "result packs and regression packs must enter the desktop shell workspace, task scheduler, and project engineering space through one frozen workspace entry.", HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE, HALA_PHYSICS_FV_EVIDENCE_WORKSPACE_ENTRY, 2u },
    { "reference_ansys_fluent", "ansys_fluent", "workflow_reference_only", "Ansys Fluent remains a workflow organization and migration checklist reference only and never becomes a runtime dependency.", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, HALA_PHYSICS_FV_EVIDENCE_REFERENCE_ANSYS, 2u },
    { "reference_openfoam", "openfoam", "capability_threshold_reference_only", "OpenFOAM is used only to calibrate capability thresholds, template assets, and hardware evaluation bars during foundation_freeze.", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, HALA_PHYSICS_FV_EVIDENCE_REFERENCE_OPENFOAM, 2u },
    { "reference_comsol_cfd", "comsol_cfd", "result_interpretation_reference_only", "COMSOL CFD is used only to define explanation and interpretation thresholds for public regression reports.", HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION, HALA_PHYSICS_FV_EVIDENCE_REFERENCE_COMSOL, 2u }
};

static const hala_physics_fv_shared_recovery_point_t HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[] = {
    { "runtime_diagnostic_writeback", "finite-volume diagnostics, gate states, and explanation tags", "document_02.unified_runtime_and_error_model", "unified_runtime_and_error_model", "Do not retain topic-private exception semantics or diagnostic vocabularies after foundation_freeze.", HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_EVIDENCE_RUNTIME_PACKET, 2u },
    { "allocator_pool_writeback", "control-volume, flux, and discretization intermediate buffers", "document_02.unified_memory_allocator_and_object_pool", "unified_memory_allocator_and_object_pool", "Do not retain topic-private cell or face cache allocators after foundation_freeze.", HALA_PHYSICS_FV_WORKFLOW_MESH, 2u, HALA_PHYSICS_FV_EVIDENCE_MEMORY_FIELD_CACHE, 2u },
    { "tensor_sparse_writeback", "geometry tensors, field tensors, and sparse neighborhood alignment", "document_02.array_tensor_and_sparse_container", "array_tensor_and_sparse_container", "Do not bypass the shared tensor and sparse operator exit from finite-volume objects.", HALA_PHYSICS_FV_WORKFLOW_MODELING, 3u, HALA_PHYSICS_FV_EVIDENCE_ARRAY_CONTROL_VOLUME, 2u },
    { "template_benchmark_writeback", "teaching templates, research reproduction assets, and frozen face-update baselines", "document_02.shared_template_and_benchmark_ledger", "direction_02_shared_foundation_asset_ledger", "Reusable templates, diagnostics, and baselines must leave topic-private storage before first_usable_capability.", HALA_PHYSICS_FV_WORKFLOW_SOLVER, 3u, HALA_PHYSICS_FV_EVIDENCE_TEMPLATE_BASELINES, 3u }
};

static const char* const HALA_PHYSICS_FV_PROMOTION_FOUNDATION_GATES[] = {
    "functional_object_coverage",
    "workflow_coverage",
    "workspace_route_coverage",
    "transport_balance_and_boundedness",
    "frozen_baseline_face_updates"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_FOUNDATION_DELIVERABLES[] = {
    "foundation_function_contracts",
    "foundation_performance_baseline",
    "foundation_diagnostic_contracts",
    "foundation_reference_documentation",
    "foundation_template_assets",
    "foundation_public_samples"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_ALL_BRIDGES[] = {
    "ansys_fluent_reference_bridge",
    "openfoam_threshold_bridge",
    "comsol_interpretation_bridge",
    "mesh_format_ingress_bridge"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_FIRST_CAPABILITIES[] = {
    "finite_volume_result_object_packs",
    "finite_volume_field_cache_packs",
    "finite_volume_regression_sample_packs",
    "finite_volume_workspace_entry",
    "finite_volume_foundation_readiness",
    "external_bridge_exit_plan"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_CROSS_GATES[] = {
    "functional_object_coverage",
    "workflow_coverage",
    "workspace_route_coverage",
    "transport_balance_and_boundedness"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_CROSS_DELIVERABLES[] = {
    "foundation_function_contracts",
    "foundation_diagnostic_contracts",
    "foundation_template_assets",
    "foundation_public_samples"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_MESH_BRIDGE[] = {
    "mesh_format_ingress_bridge"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_WORKFLOW_CAPABILITIES[] = {
    "workflow_fluid_object_modeling_and_boundary_confirmation",
    "workflow_mesh_asset_and_material_loading",
    "workflow_solver_strategy_and_turbulence_configuration"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_PERFORMANCE_GATES[] = {
    "transport_balance_and_boundedness",
    "frozen_baseline_face_updates"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_PERFORMANCE_DELIVERABLES[] = {
    "foundation_performance_baseline",
    "foundation_diagnostic_contracts"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_REFERENCE_BRIDGES[] = {
    "openfoam_threshold_bridge",
    "comsol_interpretation_bridge"
};
static const char* const HALA_PHYSICS_FV_PROMOTION_HARDWARE_CAPABILITIES[] = {
    "avx2_flux_reconstruction_evaluation",
    "avx512_pressure_velocity_turbulence_evaluation",
    "cuda_field_solve_postprocess_evaluation"
};

static const hala_physics_fv_promotion_rule_t HALA_PHYSICS_FV_PROMOTION_RULES[] = {
    { "foundation_freeze_to_first_usable_capability", HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN, HALA_PHYSICS_FV_STAGE_FIRST_USABLE, HALA_PHYSICS_FV_PROMOTION_FOUNDATION_GATES, 5u, HALA_PHYSICS_FV_PROMOTION_FOUNDATION_DELIVERABLES, 6u, HALA_PHYSICS_FV_PROMOTION_ALL_BRIDGES, 4u, HALA_PHYSICS_FV_PROMOTION_FIRST_CAPABILITIES, 6u, "Foundation freeze only promotes into first usable capability after all four frozen objects, all six deliverable categories, and every external bridge exit condition are validated inside hala-owned assets." },
    { "first_usable_capability_to_cross_module_coordination", HALA_PHYSICS_FV_STAGE_FIRST_USABLE, HALA_PHYSICS_FV_STAGE_CROSS_MODULE, HALA_PHYSICS_FV_PROMOTION_CROSS_GATES, 4u, HALA_PHYSICS_FV_PROMOTION_CROSS_DELIVERABLES, 4u, HALA_PHYSICS_FV_PROMOTION_MESH_BRIDGE, 1u, HALA_PHYSICS_FV_PROMOTION_WORKFLOW_CAPABILITIES, 3u, "Cross-module coordination starts only after the frozen workflow entry, mesh and boundary replay path, and public regression packs run inside the formal workspace and scheduler targets." },
    { "cross_module_coordination_to_performance_closure", HALA_PHYSICS_FV_STAGE_CROSS_MODULE, HALA_PHYSICS_FV_STAGE_PERFORMANCE_CLOSURE, HALA_PHYSICS_FV_PROMOTION_PERFORMANCE_GATES, 2u, HALA_PHYSICS_FV_PROMOTION_PERFORMANCE_DELIVERABLES, 2u, HALA_PHYSICS_FV_PROMOTION_REFERENCE_BRIDGES, 2u, HALA_PHYSICS_FV_PROMOTION_HARDWARE_CAPABILITIES, 3u, "Hardware lanes only move toward performance closure after cross-module coupling is stable and the retained thresholds are no longer dependent on external project assets." }
};

static const char* const HALA_PHYSICS_FV_PUBLIC_ENTRYPOINTS[] = {
    "control_volume_object",
    "flux_table",
    "discretization_record",
    "interpretation_report",
    "workflow_fluid_object_modeling_and_boundary_confirmation",
    "workflow_mesh_asset_and_material_loading",
    "workflow_solver_strategy_and_turbulence_configuration",
    "finite_volume_formal_objects",
    "finite_volume_workflow_contracts",
    "finite_volume_acceptance_gates",
    "finite_volume_template_assets",
    "finite_volume_stage_deliverables",
    "finite_volume_external_bridges",
    "finite_volume_capability_contracts",
    "finite_volume_relationship_contracts",
    "finite_volume_promotion_rules",
    "finite_volume_workspace_route_contracts",
    "finite_volume_foundation_readiness",
    "finite_volume_foundation_commitment_ledger",
    "finite_volume_foundation_packet",
    "finite_volume_acceptance_suite",
    "finite_volume_result_object_packs",
    "finite_volume_field_cache_packs",
    "finite_volume_regression_sample_packs",
    "finite_volume_workspace_entry"
};
static const char* const HALA_PHYSICS_FV_REQUIRED_PUBLIC_ENTRYPOINTS[] = {
    "control_volume_object",
    "flux_table",
    "discretization_record",
    "interpretation_report",
    "finite_volume_formal_objects",
    "finite_volume_workflow_contracts",
    "finite_volume_acceptance_gates",
    "finite_volume_template_assets",
    "finite_volume_stage_deliverables",
    "finite_volume_external_bridges",
    "finite_volume_capability_contracts",
    "finite_volume_relationship_contracts",
    "finite_volume_promotion_rules",
    "finite_volume_workspace_route_contracts",
    "finite_volume_foundation_readiness",
    "finite_volume_foundation_commitment_ledger",
    "finite_volume_foundation_packet",
    "finite_volume_acceptance_suite",
    "finite_volume_result_object_packs",
    "finite_volume_field_cache_packs",
    "finite_volume_regression_sample_packs",
    "finite_volume_workspace_entry"
};
static const char* const HALA_PHYSICS_FV_REQUIRED_WORKFLOWS[] = {
    "fluid_object_modeling_and_boundary_confirmation",
    "mesh_asset_and_material_loading",
    "solver_strategy_and_turbulence_configuration"
};
static const char* const HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES[] = {
    "function",
    "performance",
    "diagnostics",
    "documentation",
    "templates",
    "public_samples"
};
static const char* const HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS[] = {
    "unified_desktop_shell_workspace",
    "unified_task_scheduler",
    "unified_project_engineering_space"
};
static const char* const HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS[] = {
    "control_volume_object",
    "flux_table",
    "discretization_record",
    "interpretation_report"
};
static const char* const HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS[] = {
    "runtime_diagnostic_writeback",
    "allocator_pool_writeback",
    "tensor_sparse_writeback",
    "template_benchmark_writeback"
};
static const char* const HALA_PHYSICS_FV_SUPPORTED_PACKAGE_KINDS[] = {
    "result_object_pack",
    "field_cache_pack",
    "regression_sample_pack"
};

static const hala_physics_fv_workspace_route_contract_t HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[3];

static const hala_physics_fv_shared_foundation_alignment_t HALA_PHYSICS_FV_SHARED_FOUNDATION_ALIGNMENT = {
    "hala.core.foundation.DiagnosticRecord",
    "hala_alloc and hala_free aligned field buffer group",
    "cell and face payloads stay tensor-aligned without private shared-operator exits",
    "transport coefficients and reference metrics stay inside the shared numeric core boundary"
};

static const hala_physics_fv_acceptance_thresholds_t HALA_PHYSICS_FV_ACCEPTANCE_THRESHOLDS = {
    {
        HALA_PHYSICS_FV_REQUIRED_PUBLIC_ENTRYPOINTS,
        sizeof(HALA_PHYSICS_FV_REQUIRED_PUBLIC_ENTRYPOINTS) / sizeof(HALA_PHYSICS_FV_REQUIRED_PUBLIC_ENTRYPOINTS[0]),
        HALA_PHYSICS_FV_FROZEN_OBJECTS,
        sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS) / sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS[0]),
        HALA_PHYSICS_FV_REQUIRED_WORKFLOWS,
        sizeof(HALA_PHYSICS_FV_REQUIRED_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_REQUIRED_WORKFLOWS[0]),
        HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES,
        sizeof(HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES) / sizeof(HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES[0]),
        HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS,
        sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS) / sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS[0])
    },
    {
        1.0e-6,
        1.0e-9,
        0.05,
        1.0e-6
    },
    {
        true,
        true,
        HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES,
        sizeof(HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES) / sizeof(HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES[0])
    },
    {
        HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS,
        sizeof(HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS) / sizeof(HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS[0]),
        HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS,
        sizeof(HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS) / sizeof(HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS[0])
    }
};

static HALA_THREAD_LOCAL hala_physics_fv_foundation_readiness_t hala_physics_fv__tls_readiness;
static HALA_THREAD_LOCAL const char* hala_physics_fv__tls_blocking_items[9];
static HALA_THREAD_LOCAL hala_physics_fv_foundation_packet_t hala_physics_fv__tls_packet;
static HALA_THREAD_LOCAL hala_physics_fv_foundation_freeze_contract_report_t
    hala_physics_fv__tls_freeze_contract_report;
static HALA_THREAD_LOCAL hala_physics_fv_foundation_commitment_ledger_t
    hala_physics_fv__tls_commitment_ledger;
static HALA_THREAD_LOCAL const hala_physics_fv_workflow_contract_t*
    hala_physics_fv__tls_public_workflows[
        sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_workflow_contract_t*
    hala_physics_fv__tls_internal_workflows[
        sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_template_asset_t*
    hala_physics_fv__tls_public_template_assets[
        sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS) / sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_template_asset_t*
    hala_physics_fv__tls_internal_template_assets[
        sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS) / sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_capability_contract_t*
    hala_physics_fv__tls_public_capability_contracts[
        sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_capability_contract_t*
    hala_physics_fv__tls_internal_capability_contracts[
        sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_stage_deliverable_t*
    hala_physics_fv__tls_public_stage_deliverables[
        sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES) / sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_stage_deliverable_t*
    hala_physics_fv__tls_internal_stage_deliverables[
        sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES) / sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_relationship_contract_t*
    hala_physics_fv__tls_public_relationship_contracts[
        sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS) / sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_relationship_contract_t*
    hala_physics_fv__tls_internal_relationship_contracts[
        sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS) / sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_external_bridge_t*
    hala_physics_fv__tls_public_external_bridges[
        sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES) / sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_external_bridge_t*
    hala_physics_fv__tls_internal_external_bridges[
        sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES) / sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[0])];
static HALA_THREAD_LOCAL hala_physics_fv_capability_promotion_path_t
    hala_physics_fv__tls_promotion_paths[
        sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0])];
static HALA_THREAD_LOCAL const char*
    hala_physics_fv__tls_promotion_rule_ids
        [sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0])]
        [sizeof(HALA_PHYSICS_FV_PROMOTION_RULES) / sizeof(HALA_PHYSICS_FV_PROMOTION_RULES[0])];
static HALA_THREAD_LOCAL hala_physics_fv_commitment_context_entry_t
    hala_physics_fv__tls_ready_context[3];
static HALA_THREAD_LOCAL hala_physics_fv_commitment_context_entry_t
    hala_physics_fv__tls_warning_contexts
        [sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0])][2];
static HALA_THREAD_LOCAL hala_physics_fv_commitment_diagnostic_t
    hala_physics_fv__tls_commitment_diagnostics
        [1u + (sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0]))];
static HALA_THREAD_LOCAL char hala_physics_fv__tls_public_capability_count_text[32];
static HALA_THREAD_LOCAL char hala_physics_fv__tls_internal_capability_count_text[32];

static const char* hala_physics_fv__stage_name(hala_physics_fv_stage_t stage)
{
    switch (stage) {
        case HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN:
            return "foundation_freeze";
        case HALA_PHYSICS_FV_STAGE_FIRST_USABLE:
            return "first_usable_capability";
        case HALA_PHYSICS_FV_STAGE_CROSS_MODULE:
            return "cross_module_coordination";
        case HALA_PHYSICS_FV_STAGE_PERFORMANCE_CLOSURE:
            return "performance_closure";
        default:
            return "unknown";
    }
}

static bool hala_physics_fv__string_has_text(const char* value)
{
    return value != NULL && value[0] != '\0';
}

static bool hala_physics_fv__list_contains(
    const char* const* values,
    size_t value_count,
    const char* needle)
{
    size_t i;
    if (values == NULL || needle == NULL) {
        return false;
    }
    for (i = 0u; i < value_count; ++i) {
        if (values[i] != NULL && strcmp(values[i], needle) == 0) {
            return true;
        }
    }
    return false;
}

static void hala_physics_fv__append_unique_text(
    const char** values,
    size_t* value_count,
    size_t capacity,
    const char* value)
{
    if (values == NULL || value_count == NULL || value == NULL || value[0] == '\0') {
        return;
    }
    if (*value_count >= capacity) {
        return;
    }
    if (hala_physics_fv__list_contains(values, *value_count, value)) {
        return;
    }
    values[*value_count] = value;
    *value_count += 1u;
}

static double hala_physics_fv__coverage_ratio(
    const char* const* available,
    size_t available_count,
    const char* const* required,
    size_t required_count)
{
    size_t matched = 0u;
    size_t i;
    if (required_count == 0u) {
        return 1.0;
    }
    for (i = 0u; i < required_count; ++i) {
        if (hala_physics_fv__list_contains(available, available_count, required[i])) {
            matched += 1u;
        }
    }
    return (double)matched / (double)required_count;
}

static bool hala_physics_fv__is_whole_machine_target(const char* target)
{
    return target != NULL &&
           (strcmp(target, "unified_desktop_shell_workspace") == 0 ||
            strcmp(target, "unified_task_scheduler") == 0 ||
            strcmp(target, "unified_project_engineering_space") == 0);
}

static bool hala_physics_fv__has_stage_deliverable_category(
    hala_physics_fv_stage_t stage,
    const char* category)
{
    size_t i;
    if (category == NULL) {
        return false;
    }
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES) / sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0]); ++i) {
        if (HALA_PHYSICS_FV_STAGE_DELIVERABLES[i].stage == stage &&
            HALA_PHYSICS_FV_STAGE_DELIVERABLES[i].category != NULL &&
            strcmp(HALA_PHYSICS_FV_STAGE_DELIVERABLES[i].category, category) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_physics_fv__has_workflow(const char* workflow_id)
{
    size_t i;
    if (workflow_id == NULL) {
        return false;
    }
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0]); ++i) {
        if (HALA_PHYSICS_FV_WORKFLOWS[i].workflow_id != NULL &&
            strcmp(HALA_PHYSICS_FV_WORKFLOWS[i].workflow_id, workflow_id) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_physics_fv__has_object_semantic(const char* object_id)
{
    size_t i;
    if (object_id == NULL) {
        return false;
    }
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_OBJECT_SEMANTICS) / sizeof(HALA_PHYSICS_FV_OBJECT_SEMANTICS[0]); ++i) {
        if (HALA_PHYSICS_FV_OBJECT_SEMANTICS[i].object_id != NULL &&
            strcmp(HALA_PHYSICS_FV_OBJECT_SEMANTICS[i].object_id, object_id) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_physics_fv__has_shared_recovery_point(const char* recovery_id)
{
    size_t i;
    if (recovery_id == NULL) {
        return false;
    }
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS) / sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[0]); ++i) {
        if (HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[i].recovery_id != NULL &&
            strcmp(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[i].recovery_id, recovery_id) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_physics_fv__route_contract_is_complete(
    const hala_physics_fv_workspace_route_contract_t* route)
{
    size_t i;
    if (route == NULL ||
        !hala_physics_fv__string_has_text(route->target) ||
        !hala_physics_fv__string_has_text(route->workspace_entry) ||
        !hala_physics_fv__string_has_text(route->scheduler_entry) ||
        !hala_physics_fv__string_has_text(route->project_entry) ||
        route->required_objects == NULL ||
        route->workflow_ids == NULL ||
        route->package_kinds == NULL ||
        route->required_object_count == 0u ||
        route->workflow_id_count == 0u ||
        route->package_kind_count == 0u) {
        return false;
    }

    for (i = 0u; i < route->required_object_count; ++i) {
        if (!hala_physics_fv__list_contains(
                HALA_PHYSICS_FV_FROZEN_OBJECTS,
                sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS) / sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS[0]),
                route->required_objects[i])) {
            return false;
        }
    }
    for (i = 0u; i < route->workflow_id_count; ++i) {
        if (!hala_physics_fv__has_workflow(route->workflow_ids[i])) {
            return false;
        }
    }
    for (i = 0u; i < route->package_kind_count; ++i) {
        if (!hala_physics_fv__list_contains(
                HALA_PHYSICS_FV_SUPPORTED_PACKAGE_KINDS,
                sizeof(HALA_PHYSICS_FV_SUPPORTED_PACKAGE_KINDS) / sizeof(HALA_PHYSICS_FV_SUPPORTED_PACKAGE_KINDS[0]),
                route->package_kinds[i])) {
            return false;
        }
    }
    return true;
}

static bool hala_physics_fv__has_public_route_target(const char* target)
{
    size_t i;
    if (target == NULL) {
        return false;
    }
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS) / sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[0]); ++i) {
        if (HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[i].public_route &&
            hala_physics_fv__route_contract_is_complete(&HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[i]) &&
            HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[i].target != NULL &&
            strcmp(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[i].target, target) == 0) {
            return true;
        }
    }
    return false;
}

static bool hala_physics_fv__bridge_has_exit_plan(const char* bridge_id)
{
    size_t i;
    if (bridge_id == NULL) {
        return false;
    }
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES) / sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[0]); ++i) {
        if (HALA_PHYSICS_FV_EXTERNAL_BRIDGES[i].bridge_id != NULL &&
            strcmp(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[i].bridge_id, bridge_id) == 0) {
            return hala_physics_fv__string_has_text(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[i].replacement_plan) &&
                   hala_physics_fv__string_has_text(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[i].exit_condition);
        }
    }
    return false;
}

static const char* hala_physics_fv__canonical_bridge_policy_id(const char* bridge_id)
{
    if (bridge_id == NULL) {
        return NULL;
    }
    if (strcmp(bridge_id, "ansys_fluent") == 0) {
        return "ansys_fluent_reference_bridge";
    }
    if (strcmp(bridge_id, "openfoam") == 0) {
        return "openfoam_threshold_bridge";
    }
    if (strcmp(bridge_id, "comsol_cfd") == 0) {
        return "comsol_interpretation_bridge";
    }
    if (strcmp(bridge_id, "mesh_format_bridge") == 0 ||
        strcmp(bridge_id, "legacy_mesh_format") == 0) {
        return "mesh_format_ingress_bridge";
    }
    return bridge_id;
}

static double hala_physics_fv__bridge_exit_coverage_ratio(void)
{
    size_t i;
    size_t matched = 0u;
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_PROMOTION_ALL_BRIDGES) / sizeof(HALA_PHYSICS_FV_PROMOTION_ALL_BRIDGES[0]); ++i) {
        if (hala_physics_fv__bridge_has_exit_plan(HALA_PHYSICS_FV_PROMOTION_ALL_BRIDGES[i])) {
            matched += 1u;
        }
    }
    return (double)matched / (double)(sizeof(HALA_PHYSICS_FV_PROMOTION_ALL_BRIDGES) / sizeof(HALA_PHYSICS_FV_PROMOTION_ALL_BRIDGES[0]));
}

static double hala_physics_fv__workflow_coverage_ratio(void)
{
    size_t i;
    size_t matched = 0u;
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_REQUIRED_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_REQUIRED_WORKFLOWS[0]); ++i) {
        if (hala_physics_fv__has_workflow(HALA_PHYSICS_FV_REQUIRED_WORKFLOWS[i])) {
            matched += 1u;
        }
    }
    return (double)matched / (double)(sizeof(HALA_PHYSICS_FV_REQUIRED_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_REQUIRED_WORKFLOWS[0]));
}

static double hala_physics_fv__stage_deliverable_coverage_ratio(void)
{
    size_t i;
    size_t matched = 0u;
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES) / sizeof(HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES[0]); ++i) {
        if (hala_physics_fv__has_stage_deliverable_category(
                HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN,
                HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES[i])) {
            matched += 1u;
        }
    }
    return (double)matched / (double)(sizeof(HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES) / sizeof(HALA_PHYSICS_FV_REQUIRED_STAGE_DELIVERABLE_CATEGORIES[0]));
}

static double hala_physics_fv__workspace_route_coverage_ratio(void)
{
    size_t i;
    size_t matched = 0u;
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS) / sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS[0]); ++i) {
        if (hala_physics_fv__has_public_route_target(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS[i])) {
            matched += 1u;
        }
    }
    return (double)matched / (double)(sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS) / sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS[0]));
}

static double hala_physics_fv__object_semantic_coverage_ratio(void)
{
    size_t i;
    size_t matched = 0u;
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS) / sizeof(HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS[0]); ++i) {
        if (hala_physics_fv__has_object_semantic(HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS[i])) {
            matched += 1u;
        }
    }
    return (double)matched / (double)(sizeof(HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS) / sizeof(HALA_PHYSICS_FV_REQUIRED_OBJECT_SEMANTIC_IDS[0]));
}

static double hala_physics_fv__shared_recovery_coverage_ratio(void)
{
    size_t i;
    size_t matched = 0u;
    for (i = 0u; i < sizeof(HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS) / sizeof(HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS[0]); ++i) {
        if (hala_physics_fv__has_shared_recovery_point(HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS[i])) {
            matched += 1u;
        }
    }
    return (double)matched / (double)(sizeof(HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS) / sizeof(HALA_PHYSICS_FV_REQUIRED_SHARED_RECOVERY_IDS[0]));
}

static void hala_physics_fv__append_blocking_item(
    hala_physics_fv_foundation_readiness_t* readiness,
    const char** blocking_items,
    size_t blocking_capacity,
    size_t* blocking_count,
    const char* item)
{
    if (readiness == NULL || blocking_count == NULL || item == NULL) {
        return;
    }
    if (blocking_items != NULL && *blocking_count < blocking_capacity) {
        blocking_items[*blocking_count] = item;
    }
    *blocking_count += 1u;
    readiness->promotion_ready = false;
}

static void hala_physics_fv__build_foundation_readiness(
    hala_physics_fv_foundation_readiness_t* out_readiness,
    const char** blocking_items,
    size_t blocking_capacity)
{
    size_t i;
    size_t blocking_count = 0u;
    size_t case_count = hala_physics_fv_acceptance_case_count();
    double min_throughput_ratio = 1.0;
    bool first_report = true;

    if (out_readiness == NULL) {
        return;
    }

    memset(out_readiness, 0, sizeof(*out_readiness));
    if (blocking_items != NULL && blocking_capacity > 0u) {
        for (i = 0u; i < blocking_capacity; ++i) {
            blocking_items[i] = NULL;
        }
    }

    out_readiness->current_stage = HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN;
    out_readiness->promotion_target = HALA_PHYSICS_FV_STAGE_FIRST_USABLE;
    out_readiness->public_entrypoint_coverage_ratio = hala_physics_fv__coverage_ratio(
        HALA_PHYSICS_FV_PUBLIC_ENTRYPOINTS,
        sizeof(HALA_PHYSICS_FV_PUBLIC_ENTRYPOINTS) / sizeof(HALA_PHYSICS_FV_PUBLIC_ENTRYPOINTS[0]),
        HALA_PHYSICS_FV_REQUIRED_PUBLIC_ENTRYPOINTS,
        sizeof(HALA_PHYSICS_FV_REQUIRED_PUBLIC_ENTRYPOINTS) / sizeof(HALA_PHYSICS_FV_REQUIRED_PUBLIC_ENTRYPOINTS[0]));
    out_readiness->frozen_object_coverage_ratio = hala_physics_fv__coverage_ratio(
        HALA_PHYSICS_FV_FROZEN_OBJECTS,
        sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS) / sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS[0]),
        HALA_PHYSICS_FV_FROZEN_OBJECTS,
        sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS) / sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS[0]));
    out_readiness->object_semantic_coverage_ratio = hala_physics_fv__object_semantic_coverage_ratio();
    out_readiness->workflow_coverage_ratio = hala_physics_fv__workflow_coverage_ratio();
    out_readiness->deliverable_category_coverage_ratio = hala_physics_fv__stage_deliverable_coverage_ratio();
    out_readiness->workspace_route_coverage_ratio = hala_physics_fv__workspace_route_coverage_ratio();
    out_readiness->shared_recovery_coverage_ratio = hala_physics_fv__shared_recovery_coverage_ratio();
    out_readiness->bridge_exit_coverage_ratio = hala_physics_fv__bridge_exit_coverage_ratio();

    out_readiness->gate_transport_balance_and_boundedness = true;
    out_readiness->gate_frozen_baseline_face_updates = true;
    for (i = 0u; i < case_count; ++i) {
        hala_physics_fv_interpretation_report_t report;
        hala_status_t status;
        memset(&report, 0, sizeof(report));
        status = hala_physics_fv_run_acceptance_case(i, &report);
        if (status != HALA_OK) {
            out_readiness->gate_transport_balance_and_boundedness = false;
            out_readiness->gate_frozen_baseline_face_updates = false;
            min_throughput_ratio = 0.0;
            first_report = false;
            continue;
        }
        if (report.balance_error > out_readiness->worst_balance_error) {
            out_readiness->worst_balance_error = report.balance_error;
        }
        if (report.overshoot > out_readiness->worst_overshoot) {
            out_readiness->worst_overshoot = report.overshoot;
        }
        if (report.undershoot > out_readiness->worst_undershoot) {
            out_readiness->worst_undershoot = report.undershoot;
        }
        if (first_report || report.throughput_ratio < min_throughput_ratio) {
            min_throughput_ratio = report.throughput_ratio;
            first_report = false;
        }
        if (!report.numerical_stability) {
            out_readiness->gate_transport_balance_and_boundedness = false;
        }
        if (!report.performance_ceiling) {
            out_readiness->gate_frozen_baseline_face_updates = false;
        }
    }
    out_readiness->min_throughput_ratio = (case_count > 0u) ? min_throughput_ratio : 1.0;

    out_readiness->gate_functional_object_coverage =
        out_readiness->public_entrypoint_coverage_ratio >= 1.0 &&
        out_readiness->frozen_object_coverage_ratio >= 1.0 &&
        out_readiness->object_semantic_coverage_ratio >= 1.0;
    out_readiness->gate_workflow_coverage = out_readiness->workflow_coverage_ratio >= 1.0;
    out_readiness->gate_object_semantics_frozen = out_readiness->object_semantic_coverage_ratio >= 1.0;
    out_readiness->gate_stage_deliverable_coverage = out_readiness->deliverable_category_coverage_ratio >= 1.0;
    out_readiness->gate_workspace_route_coverage = out_readiness->workspace_route_coverage_ratio >= 1.0;
    out_readiness->gate_external_bridge_exit_plans = out_readiness->bridge_exit_coverage_ratio >= 1.0;
    out_readiness->gate_shared_recovery_points_frozen = out_readiness->shared_recovery_coverage_ratio >= 1.0;
    out_readiness->promotion_ready = true;

    if (!out_readiness->gate_functional_object_coverage) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "functional_object_coverage");
    }
    if (!out_readiness->gate_workflow_coverage) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "workflow_coverage");
    }
    if (!out_readiness->gate_transport_balance_and_boundedness) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "transport_balance_and_boundedness");
    }
    if (!out_readiness->gate_frozen_baseline_face_updates) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "frozen_baseline_face_updates");
    }
    if (!out_readiness->gate_object_semantics_frozen) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "object_semantics_frozen");
    }
    if (!out_readiness->gate_stage_deliverable_coverage) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "stage_deliverable_coverage");
    }
    if (!out_readiness->gate_workspace_route_coverage) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "workspace_route_coverage");
    }
    if (!out_readiness->gate_external_bridge_exit_plans) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "external_bridge_exit_plans");
    }
    if (!out_readiness->gate_shared_recovery_points_frozen) {
        hala_physics_fv__append_blocking_item(out_readiness, blocking_items, blocking_capacity, &blocking_count, "shared_recovery_points_frozen");
    }

    out_readiness->blocking_items =
        (blocking_items != NULL && blocking_capacity > 0u) ? blocking_items : NULL;
    out_readiness->blocking_item_count =
        (blocking_items != NULL && blocking_capacity > 0u)
            ? HALA_MIN(blocking_count, blocking_capacity)
            : 0u;
    if (blocking_count == 0u) {
        out_readiness->promotion_ready = true;
        out_readiness->blocking_items = NULL;
        out_readiness->blocking_item_count = 0u;
    }
}

static const double HALA_PHYSICS_FV_TEACHING_CENTERS[] = { 0.5, 1.5, 2.5, 3.5 };
static const double HALA_PHYSICS_FV_TEACHING_WIDTHS[] = { 1.0, 1.0, 1.0, 1.0 };
static const double HALA_PHYSICS_FV_TEACHING_FIELD[] = { 1.0, 0.6, 0.2, 0.0 };
static const double HALA_PHYSICS_FV_TEACHING_FACE_V[] = { 0.0, 0.25, 0.25, 0.25, 0.0 };
static const double HALA_PHYSICS_FV_TEACHING_FACE_G[] = { 0.08, 0.08, 0.08, 0.08, 0.08 };
static const double HALA_PHYSICS_FV_TEACHING_SOURCE[] = { 0.0, 0.0, 0.0, 0.0 };
static const double HALA_PHYSICS_FV_RESEARCH_CENTERS[] = { 0.4, 1.35, 2.35, 3.6 };
static const double HALA_PHYSICS_FV_RESEARCH_WIDTHS[] = { 0.8, 1.1, 0.9, 1.6 };
static const double HALA_PHYSICS_FV_RESEARCH_FIELD[] = { 310.0, 325.0, 350.0, 360.0 };
static const double HALA_PHYSICS_FV_RESEARCH_FACE_V[] = { 0.0, 0.15, 0.15, 0.15, 0.15 };
static const double HALA_PHYSICS_FV_RESEARCH_FACE_G[] = { 0.05, 0.05, 0.05, 0.05, 0.05 };
static const double HALA_PHYSICS_FV_RESEARCH_SOURCE[] = { 0.0, 0.0, 0.0, 0.0 };
static const double HALA_PHYSICS_FV_INDUSTRIAL_CENTERS[] = { 0.25, 0.75, 1.25, 1.75, 2.25, 2.75 };
static const double HALA_PHYSICS_FV_INDUSTRIAL_WIDTHS[] = { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };
static const double HALA_PHYSICS_FV_INDUSTRIAL_FIELD[] = { 0.2, 0.4, 0.9, 0.8, 0.5, 0.3 };
static const double HALA_PHYSICS_FV_INDUSTRIAL_FACE_V[] = { 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1 };
static const double HALA_PHYSICS_FV_INDUSTRIAL_FACE_G[] = { 0.02, 0.02, 0.02, 0.02, 0.02, 0.02, 0.02 };
static const double HALA_PHYSICS_FV_INDUSTRIAL_SOURCE[] = { 0.0, 0.01, 0.02, 0.02, 0.01, 0.0 };
static const char* const HALA_PHYSICS_FV_CASE_WORKFLOWS_0[] = { "fluid_object_modeling_and_boundary_confirmation", "solver_strategy_and_turbulence_configuration" };
static const char* const HALA_PHYSICS_FV_CASE_WORKFLOWS_1[] = { "mesh_asset_and_material_loading", "solver_strategy_and_turbulence_configuration" };
static const char* const HALA_PHYSICS_FV_CASE_WORKFLOWS_2[] = { "solver_strategy_and_turbulence_configuration" };
static const char* const HALA_PHYSICS_FV_ROUTE_OBJECTS_0[] = { "control_volume_object", "interpretation_report" };
static const char* const HALA_PHYSICS_FV_ROUTE_OBJECTS_1[] = { "flux_table", "discretization_record" };
static const char* const HALA_PHYSICS_FV_ROUTE_OBJECTS_2[] = { "control_volume_object", "flux_table", "discretization_record", "interpretation_report" };
static const char* const HALA_PHYSICS_FV_ROUTE_WORKFLOWS_0[] = { "fluid_object_modeling_and_boundary_confirmation", "solver_strategy_and_turbulence_configuration" };
static const char* const HALA_PHYSICS_FV_ROUTE_WORKFLOWS_1[] = { "mesh_asset_and_material_loading", "solver_strategy_and_turbulence_configuration" };
static const char* const HALA_PHYSICS_FV_ROUTE_WORKFLOWS_2[] = { "fluid_object_modeling_and_boundary_confirmation", "mesh_asset_and_material_loading", "solver_strategy_and_turbulence_configuration" };
static const char* const HALA_PHYSICS_FV_ROUTE_PACKAGES_0[] = { "result_object_pack", "regression_sample_pack" };
static const char* const HALA_PHYSICS_FV_ROUTE_PACKAGES_1[] = { "field_cache_pack", "regression_sample_pack" };
static const char* const HALA_PHYSICS_FV_ROUTE_PACKAGES_2[] = { "result_object_pack", "field_cache_pack", "regression_sample_pack" };

static const hala_physics_fv_workspace_route_contract_t HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[] = {
    { "desktop_shell_workspace_route", "unified_desktop_shell_workspace", HALA_PHYSICS_FV_ROUTE_OBJECTS_0, 2u, HALA_PHYSICS_FV_ROUTE_WORKFLOWS_0, 2u, HALA_PHYSICS_FV_ROUTE_PACKAGES_0, 2u, "hala.workspace.physics.fv", "hala.scheduler.physics.fv.results", "hala.project.physics.fv", true },
    { "task_scheduler_route", "unified_task_scheduler", HALA_PHYSICS_FV_ROUTE_OBJECTS_1, 2u, HALA_PHYSICS_FV_ROUTE_WORKFLOWS_1, 2u, HALA_PHYSICS_FV_ROUTE_PACKAGES_1, 2u, "hala.workspace.physics.fv", "hala.scheduler.physics.fv.field-cache", "hala.project.physics.fv", true },
    { "project_engineering_space_route", "unified_project_engineering_space", HALA_PHYSICS_FV_ROUTE_OBJECTS_2, 4u, HALA_PHYSICS_FV_ROUTE_WORKFLOWS_2, 3u, HALA_PHYSICS_FV_ROUTE_PACKAGES_2, 3u, "hala.workspace.physics.fv", "hala.scheduler.physics.fv.project-sync", "hala.project.physics.fv", true }
};

static const hala_physics_fv_acceptance_case_t HALA_PHYSICS_FV_ACCEPTANCE_CASES[] = {
    { "teaching_scalar_transport_1d", "foundation_freeze", "Control volume and finite volume teaching sample", "scalar_transport_1d", HALA_PHYSICS_FV_TEACHING_CENTERS, HALA_PHYSICS_FV_TEACHING_WIDTHS, HALA_PHYSICS_FV_TEACHING_FIELD, HALA_PHYSICS_FV_TEACHING_FACE_V, HALA_PHYSICS_FV_TEACHING_FACE_G, HALA_PHYSICS_FV_TEACHING_SOURCE, 4u, 5u, { HALA_PHYSICS_FV_BOUNDARY_DIRICHLET, 1.0 }, { HALA_PHYSICS_FV_BOUNDARY_DIRICHLET, 0.0 }, 0.1, 0.0, 1.0, 0.05, 1.0e-6, HALA_PHYSICS_FV_CASE_WORKFLOWS_0, 2u, true },
    { "research_mesh_import_boundary_reproduction", "foundation_freeze", "Mesh import and boundary reproduction for research reuse", "scalar_transport_1d", HALA_PHYSICS_FV_RESEARCH_CENTERS, HALA_PHYSICS_FV_RESEARCH_WIDTHS, HALA_PHYSICS_FV_RESEARCH_FIELD, HALA_PHYSICS_FV_RESEARCH_FACE_V, HALA_PHYSICS_FV_RESEARCH_FACE_G, HALA_PHYSICS_FV_RESEARCH_SOURCE, 4u, 5u, { HALA_PHYSICS_FV_BOUNDARY_DIRICHLET, 300.0 }, { HALA_PHYSICS_FV_BOUNDARY_OUTFLOW, 0.0 }, 0.05, 300.0, 360.0, 0.05, 1.0e-6, HALA_PHYSICS_FV_CASE_WORKFLOWS_1, 2u, true },
    { "industrial_regression_mixing_channel", "foundation_freeze", "Industrial operating condition regression case pack", "scalar_transport_1d", HALA_PHYSICS_FV_INDUSTRIAL_CENTERS, HALA_PHYSICS_FV_INDUSTRIAL_WIDTHS, HALA_PHYSICS_FV_INDUSTRIAL_FIELD, HALA_PHYSICS_FV_INDUSTRIAL_FACE_V, HALA_PHYSICS_FV_INDUSTRIAL_FACE_G, HALA_PHYSICS_FV_INDUSTRIAL_SOURCE, 6u, 7u, { HALA_PHYSICS_FV_BOUNDARY_DIRICHLET, 0.2 }, { HALA_PHYSICS_FV_BOUNDARY_OUTFLOW, 0.0 }, 0.04, 0.2, 0.9, 0.05, 1.0e-6, HALA_PHYSICS_FV_CASE_WORKFLOWS_2, 1u, true }
};

static const hala_physics_fv_performance_metric_t HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS[] = {
    {
        "cpu.scalar",
        "scalar_transport_1d",
        "face_updates_per_second",
        "faces_per_second",
        2400000.0,
        "solver_strategy_and_turbulence_configuration"
    },
    {
        "cpu.scalar",
        "boundary_confirmation",
        "boundary_reconstruction_per_second",
        "faces_per_second",
        920000.0,
        "fluid_object_modeling_and_boundary_confirmation"
    },
    {
        "cpu.scalar",
        "field_cache_pack",
        "field_cache_pack_builds_per_second",
        "packs_per_second",
        450.0,
        "mesh_asset_and_material_loading"
    }
};

static const hala_physics_fv_face_update_baseline_t HALA_PHYSICS_FV_FACE_UPDATE_BASELINE = {
    "P1-PHYSICS-FV-FACE-UPDATE-BASELINE-001",
    "performance_profiles/foundation_frozen_face_update_baseline",
    HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN,
    "openfoam_capability_threshold",
    HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS,
    sizeof(HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS) /
        sizeof(HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS[0]),
    HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
    sizeof(HALA_PHYSICS_FV_RUNTIME_ALIGNMENT) / sizeof(HALA_PHYSICS_FV_RUNTIME_ALIGNMENT[0])
};

static const hala_physics_fv_hardware_promotion_candidate_t HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES[] = {
    {
        "avx2_flux_reconstruction_evaluation",
        "face_updates_per_second",
        2400000.0,
        3200000.0,
        "candidate_value >= 1.25 * baseline_value",
        true,
        "mesh_asset_and_material_loading"
    },
    {
        "avx512_pressure_velocity_turbulence_evaluation",
        "boundary_reconstruction_per_second",
        920000.0,
        1240000.0,
        "candidate_value >= 1.25 * baseline_value",
        true,
        "solver_strategy_and_turbulence_configuration"
    },
    {
        "cuda_field_solve_postprocess_evaluation",
        "field_cache_pack_builds_per_second",
        450.0,
        1800.0,
        "candidate_value >= 3.00 * baseline_value",
        true,
        "solver_strategy_and_turbulence_configuration"
    }
};

static const hala_physics_fv_hardware_promotion_evaluation_t HALA_PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION = {
    "P1-PHYSICS-FV-HARDWARE-EVAL-001",
    "performance_profiles/hardware_promotion_evaluation",
    HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN,
    "promotion remains internal validation until face-update gains survive long-horizon regression, mesh-import workloads, and user-visible CAE workflow review",
    HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES,
    sizeof(HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES) /
        sizeof(HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES[0]),
    HALA_PHYSICS_FV_RUNTIME_ALIGNMENT,
    sizeof(HALA_PHYSICS_FV_RUNTIME_ALIGNMENT) / sizeof(HALA_PHYSICS_FV_RUNTIME_ALIGNMENT[0])
};

static HALA_THREAD_LOCAL char hala_physics_fv__tls_topic_shell_paths
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
    [HALA_PHYSICS_FV_PATH_MAX];
static HALA_THREAD_LOCAL hala_physics_fv_topic_shell_t hala_physics_fv__tls_topic_shells
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])];
static HALA_THREAD_LOCAL const char* hala_physics_fv__tls_topic_template_ids
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
    [sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS) / sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0])];
static HALA_THREAD_LOCAL const char* hala_physics_fv__tls_topic_sample_ids
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
    [sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES[0])];
static HALA_THREAD_LOCAL const char* hala_physics_fv__tls_topic_acceptance_case_ids
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
    [sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_template_asset_t*
    hala_physics_fv__tls_topic_template_assets
        [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
        [sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS) / sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_acceptance_case_t*
    hala_physics_fv__tls_topic_acceptance_cases
        [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
        [sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_stage_deliverable_t*
    hala_physics_fv__tls_topic_stage_deliverables
        [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
        [sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES) / sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_capability_contract_t*
    hala_physics_fv__tls_topic_capability_contracts
        [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
        [sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_relationship_contract_t*
    hala_physics_fv__tls_topic_relationship_contracts
        [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
        [sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS) / sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_shared_recovery_point_t*
    hala_physics_fv__tls_topic_shared_recovery_points
        [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
        [sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS) / sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[0])];
static HALA_THREAD_LOCAL const hala_physics_fv_workspace_route_contract_t*
    hala_physics_fv__tls_topic_route_contracts
        [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
        [sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS) / sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[0])];
static HALA_THREAD_LOCAL const char* hala_physics_fv__tls_topic_package_targets
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
    [sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS) / sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS[0])];
static HALA_THREAD_LOCAL const char* hala_physics_fv__tls_topic_whole_machine_targets
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
    [sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS) / sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS[0])];
static HALA_THREAD_LOCAL const char* hala_physics_fv__tls_topic_integration_targets
    [sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0])]
    [sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS) / sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS[0])];

static hala_physics_fv_foundation_packet_t hala_physics_fv__make_packet_template(void)
{
    hala_physics_fv_foundation_packet_t packet;

    memset(&packet, 0, sizeof(packet));
    packet.packet_id = HALA_PHYSICS_FV_FOUNDATION_PACKET_ID;
    packet.version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    packet.stage = HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN;
    packet.frozen_objects = HALA_PHYSICS_FV_FROZEN_OBJECTS;
    packet.frozen_object_count =
        sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS) / sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS[0]);
    packet.public_capabilities = HALA_PHYSICS_FV_PUBLIC_CAPABILITIES;
    packet.public_capability_count =
        sizeof(HALA_PHYSICS_FV_PUBLIC_CAPABILITIES) / sizeof(HALA_PHYSICS_FV_PUBLIC_CAPABILITIES[0]);
    packet.internal_validation_capabilities = HALA_PHYSICS_FV_INTERNAL_CAPABILITIES;
    packet.internal_validation_capability_count =
        sizeof(HALA_PHYSICS_FV_INTERNAL_CAPABILITIES) / sizeof(HALA_PHYSICS_FV_INTERNAL_CAPABILITIES[0]);
    packet.capability_contracts = HALA_PHYSICS_FV_CAPABILITY_CONTRACTS;
    packet.capability_contract_count =
        sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0]);
    packet.formal_objects = HALA_PHYSICS_FV_FORMAL_OBJECTS;
    packet.formal_object_count =
        sizeof(HALA_PHYSICS_FV_FORMAL_OBJECTS) / sizeof(HALA_PHYSICS_FV_FORMAL_OBJECTS[0]);
    packet.object_semantics = HALA_PHYSICS_FV_OBJECT_SEMANTICS;
    packet.object_semantic_count =
        sizeof(HALA_PHYSICS_FV_OBJECT_SEMANTICS) / sizeof(HALA_PHYSICS_FV_OBJECT_SEMANTICS[0]);
    packet.workflows = HALA_PHYSICS_FV_WORKFLOWS;
    packet.workflow_count =
        sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0]);
    packet.acceptance_gates = HALA_PHYSICS_FV_ACCEPTANCE_GATES;
    packet.acceptance_gate_count =
        sizeof(HALA_PHYSICS_FV_ACCEPTANCE_GATES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_GATES[0]);
    packet.template_assets = HALA_PHYSICS_FV_TEMPLATE_ASSETS;
    packet.template_asset_count =
        sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS) / sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0]);
    packet.stage_deliverables = HALA_PHYSICS_FV_STAGE_DELIVERABLES;
    packet.stage_deliverable_count =
        sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES) / sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0]);
    packet.external_bridges = HALA_PHYSICS_FV_EXTERNAL_BRIDGES;
    packet.external_bridge_count =
        sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES) / sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[0]);
    packet.relationship_contracts = HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS;
    packet.relationship_contract_count =
        sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS) / sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[0]);
    packet.shared_recovery_points = HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS;
    packet.shared_recovery_point_count =
        sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS) / sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[0]);
    packet.promotion_rules = HALA_PHYSICS_FV_PROMOTION_RULES;
    packet.promotion_rule_count =
        sizeof(HALA_PHYSICS_FV_PROMOTION_RULES) / sizeof(HALA_PHYSICS_FV_PROMOTION_RULES[0]);
    packet.runtime_alignment = HALA_PHYSICS_FV_RUNTIME_ALIGNMENT;
    packet.runtime_alignment_count =
        sizeof(HALA_PHYSICS_FV_RUNTIME_ALIGNMENT) / sizeof(HALA_PHYSICS_FV_RUNTIME_ALIGNMENT[0]);
    packet.integration_targets = HALA_PHYSICS_FV_INTEGRATION_TARGETS;
    packet.integration_target_count =
        sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS) / sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS[0]);
    packet.workspace_entry_id = HALA_PHYSICS_FV_WORKSPACE_ENTRY_ID;
    packet.route_contracts = HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS;
    packet.route_contract_count =
        sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS) / sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[0]);
    packet.reference_profiles = HALA_PHYSICS_FV_REFERENCE_PROFILES;
    packet.reference_profile_count =
        sizeof(HALA_PHYSICS_FV_REFERENCE_PROFILES) / sizeof(HALA_PHYSICS_FV_REFERENCE_PROFILES[0]);
    packet.shared_foundation_alignment = &HALA_PHYSICS_FV_SHARED_FOUNDATION_ALIGNMENT;
    packet.acceptance_thresholds = &HALA_PHYSICS_FV_ACCEPTANCE_THRESHOLDS;
    packet.acceptance_cases = HALA_PHYSICS_FV_ACCEPTANCE_CASES;
    packet.acceptance_case_count =
        sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES[0]);
    packet.asset_paths = HALA_PHYSICS_FV_ASSET_PATHS;
    packet.asset_path_count =
        sizeof(HALA_PHYSICS_FV_ASSET_PATHS) / sizeof(HALA_PHYSICS_FV_ASSET_PATHS[0]);
    packet.hardware_evaluation_lanes = HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES;
    packet.hardware_evaluation_lane_count =
        sizeof(HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES) / sizeof(HALA_PHYSICS_FV_HARDWARE_EVALUATION_LANES[0]);
    packet.external_bridge_policy = HALA_PHYSICS_FV_BRIDGE_POLICIES;
    packet.external_bridge_policy_count =
        sizeof(HALA_PHYSICS_FV_BRIDGE_POLICIES) / sizeof(HALA_PHYSICS_FV_BRIDGE_POLICIES[0]);
    packet.readiness = NULL;
    return packet;
}

static bool hala_physics_fv__stage_deliverable_belongs_to_topic_shell(
    const hala_physics_fv_stage_deliverable_t* deliverable,
    const hala_physics_fv_topic_shell_t* shell)
{
    size_t i;
    if (deliverable == NULL || shell == NULL || deliverable->asset_path == NULL) {
        return false;
    }
    for (i = 0u; i < shell->template_asset_count; ++i) {
        const hala_physics_fv_template_asset_t* asset = shell->template_assets[i];
        if (asset != NULL &&
            asset->asset_path != NULL &&
            strcmp(deliverable->asset_path, asset->asset_path) == 0) {
            return true;
        }
    }
    for (i = 0u; i < shell->sample_id_count; ++i) {
        char sample_asset_path[HALA_PHYSICS_FV_PATH_MAX];
        (void)snprintf(
            sample_asset_path,
            sizeof(sample_asset_path),
            "industrial_case_and_public_regression_package/finite_volume_sample_pack/%s",
            shell->sample_ids[i]);
        sample_asset_path[sizeof(sample_asset_path) - 1u] = '\0';
        if (strcmp(deliverable->asset_path, sample_asset_path) == 0) {
            return true;
        }
    }
    return false;
}

static size_t hala_physics_fv__build_topic_shells(void)
{
    const char* stage_name = hala_physics_fv__stage_name(HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN);
    size_t workflow_count = sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0]);
    size_t shell_count = 0u;
    size_t i;

    for (i = 0u; i < workflow_count; ++i) {
        const hala_physics_fv_workflow_contract_t* workflow = &HALA_PHYSICS_FV_WORKFLOWS[i];
        hala_physics_fv_topic_shell_t* shell = &hala_physics_fv__tls_topic_shells[shell_count];
        size_t j;

        memset(shell, 0, sizeof(*shell));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_shell_paths[shell_count],
            sizeof(hala_physics_fv__tls_topic_shell_paths[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_template_ids[shell_count],
            sizeof(hala_physics_fv__tls_topic_template_ids[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_sample_ids[shell_count],
            sizeof(hala_physics_fv__tls_topic_sample_ids[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_acceptance_case_ids[shell_count],
            sizeof(hala_physics_fv__tls_topic_acceptance_case_ids[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_template_assets[shell_count],
            sizeof(hala_physics_fv__tls_topic_template_assets[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_acceptance_cases[shell_count],
            sizeof(hala_physics_fv__tls_topic_acceptance_cases[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_stage_deliverables[shell_count],
            sizeof(hala_physics_fv__tls_topic_stage_deliverables[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_capability_contracts[shell_count],
            sizeof(hala_physics_fv__tls_topic_capability_contracts[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_relationship_contracts[shell_count],
            sizeof(hala_physics_fv__tls_topic_relationship_contracts[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_shared_recovery_points[shell_count],
            sizeof(hala_physics_fv__tls_topic_shared_recovery_points[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_route_contracts[shell_count],
            sizeof(hala_physics_fv__tls_topic_route_contracts[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_package_targets[shell_count],
            sizeof(hala_physics_fv__tls_topic_package_targets[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_whole_machine_targets[shell_count],
            sizeof(hala_physics_fv__tls_topic_whole_machine_targets[shell_count]));
        hala_physics_fv__zero_bytes(
            hala_physics_fv__tls_topic_integration_targets[shell_count],
            sizeof(hala_physics_fv__tls_topic_integration_targets[shell_count]));

        (void)snprintf(
            hala_physics_fv__tls_topic_shell_paths[shell_count],
            sizeof(hala_physics_fv__tls_topic_shell_paths[shell_count]),
            "topic_shells/%s/%s.json",
            workflow->workflow_id,
            stage_name);
        hala_physics_fv__tls_topic_shell_paths[shell_count]
            [sizeof(hala_physics_fv__tls_topic_shell_paths[shell_count]) - 1u] = '\0';

        shell->topic_id = workflow->workflow_id;
        shell->topic_order = i + 1u;
        shell->display_name = workflow->display_name;
        shell->stage = HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN;
        shell->asset_path = hala_physics_fv__tls_topic_shell_paths[shell_count];
        shell->workflow = workflow;
        shell->template_ids = hala_physics_fv__tls_topic_template_ids[shell_count];
        shell->sample_ids = hala_physics_fv__tls_topic_sample_ids[shell_count];
        shell->acceptance_case_ids = hala_physics_fv__tls_topic_acceptance_case_ids[shell_count];
        shell->template_assets = hala_physics_fv__tls_topic_template_assets[shell_count];
        shell->acceptance_cases = hala_physics_fv__tls_topic_acceptance_cases[shell_count];
        shell->stage_deliverables = hala_physics_fv__tls_topic_stage_deliverables[shell_count];
        shell->capability_contracts = hala_physics_fv__tls_topic_capability_contracts[shell_count];
        shell->relationship_contracts = hala_physics_fv__tls_topic_relationship_contracts[shell_count];
        shell->shared_recovery_points = hala_physics_fv__tls_topic_shared_recovery_points[shell_count];
        shell->route_contracts = hala_physics_fv__tls_topic_route_contracts[shell_count];
        shell->package_integration_targets = hala_physics_fv__tls_topic_package_targets[shell_count];
        shell->whole_machine_targets = hala_physics_fv__tls_topic_whole_machine_targets[shell_count];
        shell->integration_targets = hala_physics_fv__tls_topic_integration_targets[shell_count];

        for (j = 0u; j < sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS) / sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0]); ++j) {
            const hala_physics_fv_template_asset_t* asset = &HALA_PHYSICS_FV_TEMPLATE_ASSETS[j];
            if (asset->workflow_id != NULL && strcmp(asset->workflow_id, workflow->workflow_id) == 0) {
                hala_physics_fv__tls_topic_template_ids[shell_count][shell->template_id_count++] =
                    asset->template_id;
                hala_physics_fv__tls_topic_template_assets[shell_count][shell->template_asset_count++] =
                    asset;
            }
        }

        for (j = 0u; j < sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES[0]); ++j) {
            const hala_physics_fv_acceptance_case_t* acceptance_case = &HALA_PHYSICS_FV_ACCEPTANCE_CASES[j];
            if (acceptance_case->stage != NULL &&
                strcmp(acceptance_case->stage, stage_name) == 0 &&
                hala_physics_fv__list_contains(
                    acceptance_case->workflow_lanes,
                    acceptance_case->workflow_lane_count,
                    workflow->workflow_id)) {
                hala_physics_fv__tls_topic_acceptance_case_ids[shell_count]
                    [shell->acceptance_case_id_count++] = acceptance_case->case_id;
                hala_physics_fv__tls_topic_acceptance_cases[shell_count]
                    [shell->acceptance_case_count++] = acceptance_case;
            }
            if (acceptance_case->public_case &&
                acceptance_case->workflow_lane_count > 0u &&
                acceptance_case->workflow_lanes != NULL &&
                strcmp(acceptance_case->workflow_lanes[0], workflow->workflow_id) == 0) {
                hala_physics_fv__tls_topic_sample_ids[shell_count][shell->sample_id_count++] =
                    acceptance_case->case_id;
            }
        }

        for (j = 0u; j < sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES) / sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0]); ++j) {
            const hala_physics_fv_stage_deliverable_t* deliverable = &HALA_PHYSICS_FV_STAGE_DELIVERABLES[j];
            if (deliverable->stage == shell->stage &&
                hala_physics_fv__stage_deliverable_belongs_to_topic_shell(deliverable, shell)) {
                hala_physics_fv__tls_topic_stage_deliverables[shell_count]
                    [shell->stage_deliverable_count++] = deliverable;
            }
        }

        for (j = 0u; j < sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0]); ++j) {
            const hala_physics_fv_capability_contract_t* capability = &HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[j];
            if (capability->availability_stage == shell->stage &&
                hala_physics_fv__list_contains(
                    capability->owner_workflows,
                    capability->owner_workflow_count,
                    workflow->workflow_id)) {
                hala_physics_fv__tls_topic_capability_contracts[shell_count]
                    [shell->capability_contract_count++] = capability;
            }
        }

        for (j = 0u; j < sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS) / sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[0]); ++j) {
            const hala_physics_fv_relationship_contract_t* relation = &HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[j];
            if (relation->counterpart != NULL && strcmp(relation->counterpart, workflow->workflow_id) == 0) {
                hala_physics_fv__tls_topic_relationship_contracts[shell_count]
                    [shell->relationship_contract_count++] = relation;
            }
        }

        for (j = 0u; j < sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS) / sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[0]); ++j) {
            const hala_physics_fv_shared_recovery_point_t* recovery = &HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[j];
            if (hala_physics_fv__list_contains(
                    recovery->trigger_workflows,
                    recovery->trigger_workflow_count,
                    workflow->workflow_id)) {
                hala_physics_fv__tls_topic_shared_recovery_points[shell_count]
                    [shell->shared_recovery_point_count++] = recovery;
            }
        }

        for (j = 0u; j < sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS) / sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[0]); ++j) {
            const hala_physics_fv_workspace_route_contract_t* route = &HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[j];
            if (hala_physics_fv__list_contains(
                    route->workflow_ids,
                    route->workflow_id_count,
                    workflow->workflow_id)) {
                hala_physics_fv__tls_topic_route_contracts[shell_count]
                    [shell->route_contract_count++] = route;
                if (route->public_route) {
                    hala_physics_fv__append_unique_text(
                        hala_physics_fv__tls_topic_whole_machine_targets[shell_count],
                        &shell->whole_machine_target_count,
                        sizeof(hala_physics_fv__tls_topic_whole_machine_targets[shell_count]) /
                            sizeof(hala_physics_fv__tls_topic_whole_machine_targets[shell_count][0]),
                        route->target);
                }
            }
        }

        if (shell->sample_id_count > 0u) {
            for (j = 0u; j < sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS) / sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS[0]); ++j) {
                const char* target = HALA_PHYSICS_FV_INTEGRATION_TARGETS[j];
                if (!hala_physics_fv__list_contains(
                        shell->whole_machine_targets,
                        shell->whole_machine_target_count,
                        target)) {
                    hala_physics_fv__append_unique_text(
                        hala_physics_fv__tls_topic_package_targets[shell_count],
                        &shell->package_integration_target_count,
                        sizeof(hala_physics_fv__tls_topic_package_targets[shell_count]) /
                            sizeof(hala_physics_fv__tls_topic_package_targets[shell_count][0]),
                        target);
                }
            }
        }

        for (j = 0u; j < shell->package_integration_target_count; ++j) {
            hala_physics_fv__append_unique_text(
                hala_physics_fv__tls_topic_integration_targets[shell_count],
                &shell->integration_target_count,
                sizeof(hala_physics_fv__tls_topic_integration_targets[shell_count]) /
                    sizeof(hala_physics_fv__tls_topic_integration_targets[shell_count][0]),
                shell->package_integration_targets[j]);
        }
        for (j = 0u; j < shell->whole_machine_target_count; ++j) {
            hala_physics_fv__append_unique_text(
                hala_physics_fv__tls_topic_integration_targets[shell_count],
                &shell->integration_target_count,
                sizeof(hala_physics_fv__tls_topic_integration_targets[shell_count]) /
                    sizeof(hala_physics_fv__tls_topic_integration_targets[shell_count][0]),
                shell->whole_machine_targets[j]);
        }

        if (shell->template_asset_count > 0u ||
            shell->sample_id_count > 0u ||
            shell->acceptance_case_count > 0u ||
            shell->stage_deliverable_count > 0u ||
            shell->capability_contract_count > 0u ||
            shell->relationship_contract_count > 0u ||
            shell->shared_recovery_point_count > 0u ||
            shell->route_contract_count > 0u) {
            shell_count += 1u;
        }
    }

    return shell_count;
}

static const hala_physics_fv_foundation_commitment_ledger_t*
hala_physics_fv__build_foundation_commitment_ledger(void)
{
    const hala_physics_fv_foundation_packet_t* foundation_packet = hala_physics_fv_foundation_packet();
    const char* stage_name = hala_physics_fv__stage_name(foundation_packet->stage);
    size_t i;
    size_t public_workflow_count = 0u;
    size_t internal_workflow_count = 0u;
    size_t public_template_count = 0u;
    size_t internal_template_count = 0u;
    size_t public_capability_count = 0u;
    size_t internal_capability_count = 0u;
    size_t public_deliverable_count = 0u;
    size_t internal_deliverable_count = 0u;
    size_t public_relationship_count = 0u;
    size_t internal_relationship_count = 0u;
    size_t public_bridge_count = 0u;
    size_t internal_bridge_count = 0u;
    size_t diagnostic_count = 1u;

    for (i = 0u; i < foundation_packet->workflow_count; ++i) {
        const hala_physics_fv_workflow_contract_t* workflow = &foundation_packet->workflows[i];
        if (workflow->commitment == HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE) {
            hala_physics_fv__tls_public_workflows[public_workflow_count++] = workflow;
        } else {
            hala_physics_fv__tls_internal_workflows[internal_workflow_count++] = workflow;
        }
    }
    for (i = 0u; i < foundation_packet->template_asset_count; ++i) {
        const hala_physics_fv_template_asset_t* asset = &foundation_packet->template_assets[i];
        if (asset->commitment == HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE) {
            hala_physics_fv__tls_public_template_assets[public_template_count++] = asset;
        } else {
            hala_physics_fv__tls_internal_template_assets[internal_template_count++] = asset;
        }
    }
    for (i = 0u; i < foundation_packet->capability_contract_count; ++i) {
        const hala_physics_fv_capability_contract_t* capability =
            &foundation_packet->capability_contracts[i];
        hala_physics_fv_capability_promotion_path_t* path =
            &hala_physics_fv__tls_promotion_paths[i];
        size_t j;
        size_t bound_rule_count = 0u;

        if (capability->commitment == HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE) {
            hala_physics_fv__tls_public_capability_contracts[public_capability_count++] = capability;
        } else {
            hala_physics_fv__tls_internal_capability_contracts[internal_capability_count++] = capability;
        }

        path->capability_id = capability->capability_id;
        path->current_commitment = capability->commitment;
        path->availability_stage = capability->availability_stage;
        path->mainline_target = capability->mainline_target;
        path->evidence_assets = capability->evidence_assets;
        path->evidence_asset_count = capability->evidence_asset_count;

        for (j = 0u; j < foundation_packet->promotion_rule_count; ++j) {
            const hala_physics_fv_promotion_rule_t* rule = &foundation_packet->promotion_rules[j];
            if (hala_physics_fv__list_contains(
                    rule->promoted_capabilities,
                    rule->promoted_capability_count,
                    capability->capability_id)) {
                hala_physics_fv__tls_promotion_rule_ids[i][bound_rule_count++] = rule->rule_id;
            }
        }
        path->promotion_rule_ids = hala_physics_fv__tls_promotion_rule_ids[i];
        path->promotion_rule_count = bound_rule_count;

        if (path->current_commitment == HALA_PHYSICS_FV_COMMITMENT_INTERNAL_VALIDATION &&
            strcmp(path->mainline_target, stage_name) != 0 &&
            path->promotion_rule_count == 0u) {
            size_t warning_index = diagnostic_count - 1u;
            hala_physics_fv__tls_warning_contexts[warning_index][0].key = "capability_id";
            hala_physics_fv__tls_warning_contexts[warning_index][0].value = path->capability_id;
            hala_physics_fv__tls_warning_contexts[warning_index][1].key = "mainline_target";
            hala_physics_fv__tls_warning_contexts[warning_index][1].value = path->mainline_target;
            hala_physics_fv__tls_commitment_diagnostics[diagnostic_count].code =
                "HALA_PHYSICS_FV_PROMOTION_PATH_UNBOUND";
            hala_physics_fv__tls_commitment_diagnostics[diagnostic_count].severity = "warning";
            hala_physics_fv__tls_commitment_diagnostics[diagnostic_count].message =
                "finite-volume internal-validation capability is missing an explicit promotion rule binding";
            hala_physics_fv__tls_commitment_diagnostics[diagnostic_count].context_entries =
                hala_physics_fv__tls_warning_contexts[warning_index];
            hala_physics_fv__tls_commitment_diagnostics[diagnostic_count].context_entry_count = 2u;
            diagnostic_count += 1u;
        }
    }
    for (i = 0u; i < foundation_packet->stage_deliverable_count; ++i) {
        const hala_physics_fv_stage_deliverable_t* deliverable =
            &foundation_packet->stage_deliverables[i];
        if (deliverable->commitment == HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE) {
            hala_physics_fv__tls_public_stage_deliverables[public_deliverable_count++] = deliverable;
        } else {
            hala_physics_fv__tls_internal_stage_deliverables[internal_deliverable_count++] = deliverable;
        }
    }
    for (i = 0u; i < foundation_packet->relationship_contract_count; ++i) {
        const hala_physics_fv_relationship_contract_t* relationship =
            &foundation_packet->relationship_contracts[i];
        if (relationship->commitment == HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE) {
            hala_physics_fv__tls_public_relationship_contracts[public_relationship_count++] = relationship;
        } else {
            hala_physics_fv__tls_internal_relationship_contracts[internal_relationship_count++] =
                relationship;
        }
    }
    for (i = 0u; i < foundation_packet->external_bridge_count; ++i) {
        const hala_physics_fv_external_bridge_t* bridge = &foundation_packet->external_bridges[i];
        if (bridge->commitment == HALA_PHYSICS_FV_COMMITMENT_PUBLIC_MAINLINE) {
            hala_physics_fv__tls_public_external_bridges[public_bridge_count++] = bridge;
        } else {
            hala_physics_fv__tls_internal_external_bridges[internal_bridge_count++] = bridge;
        }
    }

    (void)snprintf(
        hala_physics_fv__tls_public_capability_count_text,
        sizeof(hala_physics_fv__tls_public_capability_count_text),
        "%zu",
        foundation_packet->public_capability_count);
    hala_physics_fv__tls_public_capability_count_text[
        sizeof(hala_physics_fv__tls_public_capability_count_text) - 1u] = '\0';
    (void)snprintf(
        hala_physics_fv__tls_internal_capability_count_text,
        sizeof(hala_physics_fv__tls_internal_capability_count_text),
        "%zu",
        foundation_packet->internal_validation_capability_count);
    hala_physics_fv__tls_internal_capability_count_text[
        sizeof(hala_physics_fv__tls_internal_capability_count_text) - 1u] = '\0';

    hala_physics_fv__tls_ready_context[0].key = "stage";
    hala_physics_fv__tls_ready_context[0].value = stage_name;
    hala_physics_fv__tls_ready_context[1].key = "public_capability_count";
    hala_physics_fv__tls_ready_context[1].value =
        hala_physics_fv__tls_public_capability_count_text;
    hala_physics_fv__tls_ready_context[2].key = "internal_validation_capability_count";
    hala_physics_fv__tls_ready_context[2].value =
        hala_physics_fv__tls_internal_capability_count_text;
    hala_physics_fv__tls_commitment_diagnostics[0].code =
        "HALA_PHYSICS_FV_COMMITMENT_LEDGER_READY";
    hala_physics_fv__tls_commitment_diagnostics[0].severity = "info";
    hala_physics_fv__tls_commitment_diagnostics[0].message =
        "finite-volume foundation commitment ledger separates public mainline contracts from internal validation work";
    hala_physics_fv__tls_commitment_diagnostics[0].context_entries =
        hala_physics_fv__tls_ready_context;
    hala_physics_fv__tls_commitment_diagnostics[0].context_entry_count = 3u;

    hala_physics_fv__tls_commitment_ledger.stage = foundation_packet->stage;
    hala_physics_fv__tls_commitment_ledger.public_workflows = hala_physics_fv__tls_public_workflows;
    hala_physics_fv__tls_commitment_ledger.public_workflow_count = public_workflow_count;
    hala_physics_fv__tls_commitment_ledger.internal_validation_workflows =
        hala_physics_fv__tls_internal_workflows;
    hala_physics_fv__tls_commitment_ledger.internal_validation_workflow_count =
        internal_workflow_count;
    hala_physics_fv__tls_commitment_ledger.public_template_assets =
        hala_physics_fv__tls_public_template_assets;
    hala_physics_fv__tls_commitment_ledger.public_template_asset_count = public_template_count;
    hala_physics_fv__tls_commitment_ledger.internal_validation_template_assets =
        hala_physics_fv__tls_internal_template_assets;
    hala_physics_fv__tls_commitment_ledger.internal_validation_template_asset_count =
        internal_template_count;
    hala_physics_fv__tls_commitment_ledger.public_capability_contracts =
        hala_physics_fv__tls_public_capability_contracts;
    hala_physics_fv__tls_commitment_ledger.public_capability_contract_count =
        public_capability_count;
    hala_physics_fv__tls_commitment_ledger.internal_validation_capability_contracts =
        hala_physics_fv__tls_internal_capability_contracts;
    hala_physics_fv__tls_commitment_ledger.internal_validation_capability_contract_count =
        internal_capability_count;
    hala_physics_fv__tls_commitment_ledger.public_stage_deliverables =
        hala_physics_fv__tls_public_stage_deliverables;
    hala_physics_fv__tls_commitment_ledger.public_stage_deliverable_count =
        public_deliverable_count;
    hala_physics_fv__tls_commitment_ledger.internal_validation_stage_deliverables =
        hala_physics_fv__tls_internal_stage_deliverables;
    hala_physics_fv__tls_commitment_ledger.internal_validation_stage_deliverable_count =
        internal_deliverable_count;
    hala_physics_fv__tls_commitment_ledger.public_relationship_contracts =
        hala_physics_fv__tls_public_relationship_contracts;
    hala_physics_fv__tls_commitment_ledger.public_relationship_contract_count =
        public_relationship_count;
    hala_physics_fv__tls_commitment_ledger.internal_validation_relationship_contracts =
        hala_physics_fv__tls_internal_relationship_contracts;
    hala_physics_fv__tls_commitment_ledger.internal_validation_relationship_contract_count =
        internal_relationship_count;
    hala_physics_fv__tls_commitment_ledger.public_external_bridges =
        hala_physics_fv__tls_public_external_bridges;
    hala_physics_fv__tls_commitment_ledger.public_external_bridge_count = public_bridge_count;
    hala_physics_fv__tls_commitment_ledger.internal_validation_external_bridges =
        hala_physics_fv__tls_internal_external_bridges;
    hala_physics_fv__tls_commitment_ledger.internal_validation_external_bridge_count =
        internal_bridge_count;
    hala_physics_fv__tls_commitment_ledger.promotion_paths = hala_physics_fv__tls_promotion_paths;
    hala_physics_fv__tls_commitment_ledger.promotion_path_count =
        foundation_packet->capability_contract_count;
    hala_physics_fv__tls_commitment_ledger.diagnostics =
        hala_physics_fv__tls_commitment_diagnostics;
    hala_physics_fv__tls_commitment_ledger.diagnostic_count = diagnostic_count;
    return &hala_physics_fv__tls_commitment_ledger;
}

HALA_EXPORT void hala_physics_fv_control_volume_reset(hala_physics_fv_control_volume_t* control_volume)
{
    if (control_volume == NULL) {
        return;
    }
    hala_physics_fv__release_array(&control_volume->geometry_tensor);
    hala_physics_fv__release_array(&control_volume->field_tensor);
    hala_free(control_volume->cell_centers);
    hala_free(control_volume->cell_widths);
    hala_free(control_volume->cell_volumes);
    hala_free(control_volume->face_areas);
    memset(control_volume, 0, sizeof(*control_volume));
}

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_sync_tensors(
    hala_physics_fv_control_volume_t* control_volume,
    const double* field,
    size_t field_count)
{
    int64_t geometry_shape[2];
    int64_t field_shape[1];
    size_t i;
    hala_array_t* geometry_tensor = NULL;
    hala_array_t* field_tensor = NULL;

    if (control_volume == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (control_volume->cell_count == 0u ||
        control_volume->face_count != control_volume->cell_count + 1u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (control_volume->cell_centers == NULL ||
        control_volume->cell_widths == NULL ||
        control_volume->cell_volumes == NULL ||
        control_volume->face_areas == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (field != NULL && field_count != control_volume->cell_count) {
        return HALA_ERR_INVALID_ARG;
    }

    /* Row-major [4 x face_count]: centers, widths, volumes, then face areas. */
    geometry_shape[0] = 4;
    geometry_shape[1] = (int64_t)control_volume->face_count;
    geometry_tensor = hala_array_zeros(2, geometry_shape, HALA_F64);
    if (geometry_tensor == NULL) {
        return HALA_ERR_ALLOC;
    }

    for (i = 0u; i < control_volume->cell_count; ++i) {
        hala_array_set_f64(geometry_tensor, (int64_t)i, control_volume->cell_centers[i]);
        hala_array_set_f64(
            geometry_tensor,
            (int64_t)control_volume->face_count + (int64_t)i,
            control_volume->cell_widths[i]);
        hala_array_set_f64(
            geometry_tensor,
            2ll * (int64_t)control_volume->face_count + (int64_t)i,
            control_volume->cell_volumes[i]);
    }
    for (i = 0u; i < control_volume->face_count; ++i) {
        hala_array_set_f64(
            geometry_tensor,
            3ll * (int64_t)control_volume->face_count + (int64_t)i,
            control_volume->face_areas[i]);
    }

    field_shape[0] = (int64_t)control_volume->cell_count;
    if (field != NULL) {
        field_tensor = hala_array_from_data(field, 1, field_shape, HALA_F64);
    } else {
        field_tensor = hala_array_zeros(1, field_shape, HALA_F64);
    }
    if (field_tensor == NULL) {
        hala_array_decref(geometry_tensor);
        return HALA_ERR_ALLOC;
    }

    hala_physics_fv__release_array(&control_volume->geometry_tensor);
    hala_physics_fv__release_array(&control_volume->field_tensor);
    control_volume->geometry_tensor = geometry_tensor;
    control_volume->field_tensor = field_tensor;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_init(
    hala_physics_fv_control_volume_t* out_control_volume,
    const char* control_volume_id,
    const char* mesh_asset_id,
    const char* material_asset_id,
    const double* cell_centers,
    const double* cell_widths,
    size_t cell_count,
    hala_physics_fv_boundary_spec_t left_boundary,
    hala_physics_fv_boundary_spec_t right_boundary)
{
    size_t i;
    hala_status_t status;
    if (out_control_volume == NULL || cell_centers == NULL || cell_widths == NULL || cell_count == 0u) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_control_volume, 0, sizeof(*out_control_volume));
    out_control_volume->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_control_volume->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    out_control_volume->cell_count = cell_count;
    out_control_volume->face_count = cell_count + 1u;
    out_control_volume->left_boundary = left_boundary;
    out_control_volume->right_boundary = right_boundary;
    hala_physics_fv__copy_label(out_control_volume->control_volume_id, sizeof(out_control_volume->control_volume_id), control_volume_id);
    hala_physics_fv__copy_label(out_control_volume->mesh_asset_id, sizeof(out_control_volume->mesh_asset_id), mesh_asset_id);
    hala_physics_fv__copy_label(out_control_volume->material_asset_id, sizeof(out_control_volume->material_asset_id), material_asset_id);
    hala_physics_fv__compose_sample_asset_path(
        out_control_volume->asset_path,
        sizeof(out_control_volume->asset_path),
        "fluid_thermal_result_object_package/control_volume_object",
        control_volume_id);

    status = hala_physics_fv__copy_doubles(&out_control_volume->cell_centers, cell_centers, cell_count);
    if (status != HALA_OK) {
        hala_physics_fv_control_volume_reset(out_control_volume);
        return status;
    }
    status = hala_physics_fv__copy_doubles(&out_control_volume->cell_widths, cell_widths, cell_count);
    if (status != HALA_OK) {
        hala_physics_fv_control_volume_reset(out_control_volume);
        return status;
    }
    out_control_volume->cell_volumes = hala_physics_fv__alloc_doubles(cell_count);
    out_control_volume->face_areas = hala_physics_fv__alloc_doubles(cell_count + 1u);
    if (out_control_volume->cell_volumes == NULL || out_control_volume->face_areas == NULL) {
        hala_physics_fv_control_volume_reset(out_control_volume);
        return HALA_ERR_ALLOC;
    }

    for (i = 0u; i < cell_count + 1u; ++i) {
        out_control_volume->face_areas[i] = 1.0;
    }
    for (i = 0u; i < cell_count; ++i) {
        out_control_volume->cell_volumes[i] = out_control_volume->cell_widths[i];
        if (out_control_volume->cell_widths[i] <= 0.0) {
            hala_physics_fv__append_diagnostic(
                out_control_volume->diagnostics,
                &out_control_volume->diagnostic_count,
                "HALA_PHYSICS_FV_NONPOSITIVE_WIDTH");
        }
    }
    for (i = 1u; i < cell_count; ++i) {
        if (out_control_volume->cell_centers[i] <= out_control_volume->cell_centers[i - 1u]) {
            hala_physics_fv__append_diagnostic(
                out_control_volume->diagnostics,
                &out_control_volume->diagnostic_count,
                "HALA_PHYSICS_FV_CENTER_ORDER_WARNING");
            break;
        }
    }
    status = hala_physics_fv_control_volume_sync_tensors(out_control_volume, NULL, 0u);
    if (status != HALA_OK) {
        hala_physics_fv_control_volume_reset(out_control_volume);
        return status;
    }
    hala_physics_fv__append_diagnostic(
        out_control_volume->diagnostics,
        &out_control_volume->diagnostic_count,
        "HALA_PHYSICS_FV_TENSOR_ALIGNMENT_READY");
    return HALA_OK;
}

HALA_EXPORT void hala_physics_fv_flux_table_reset(hala_physics_fv_flux_table_t* flux_table)
{
    if (flux_table == NULL) {
        return;
    }
    hala_free(flux_table->face_velocity);
    hala_free(flux_table->face_diffusivity);
    hala_free(flux_table->convective_flux);
    hala_free(flux_table->diffusive_flux);
    hala_free(flux_table->total_flux);
    memset(flux_table, 0, sizeof(*flux_table));
}

HALA_EXPORT hala_status_t hala_physics_fv_flux_table_build(
    hala_physics_fv_flux_table_t* out_flux_table,
    const hala_physics_fv_control_volume_t* control_volume,
    const double* field,
    const double* face_velocity,
    const double* face_diffusivity)
{
    size_t face_index;
    hala_status_t status;
    if (out_flux_table == NULL || control_volume == NULL || field == NULL || face_velocity == NULL || face_diffusivity == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_flux_table, 0, sizeof(*out_flux_table));
    out_flux_table->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_flux_table->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    out_flux_table->face_count = control_volume->face_count;
    hala_physics_fv__copy_label(out_flux_table->control_volume_id, sizeof(out_flux_table->control_volume_id), control_volume->control_volume_id);
    hala_physics_fv__copy_label(out_flux_table->reconstruction_scheme, sizeof(out_flux_table->reconstruction_scheme), "upwind_two_point_flux");
    hala_physics_fv__compose_sample_asset_path(
        out_flux_table->asset_path,
        sizeof(out_flux_table->asset_path),
        "solver_and_field_cache_package/flux_table",
        control_volume->control_volume_id);

    status = hala_physics_fv__copy_doubles(&out_flux_table->face_velocity, face_velocity, control_volume->face_count);
    if (status != HALA_OK) { hala_physics_fv_flux_table_reset(out_flux_table); return status; }
    status = hala_physics_fv__copy_doubles(&out_flux_table->face_diffusivity, face_diffusivity, control_volume->face_count);
    if (status != HALA_OK) { hala_physics_fv_flux_table_reset(out_flux_table); return status; }
    out_flux_table->convective_flux = hala_physics_fv__alloc_doubles(control_volume->face_count);
    out_flux_table->diffusive_flux = hala_physics_fv__alloc_doubles(control_volume->face_count);
    out_flux_table->total_flux = hala_physics_fv__alloc_doubles(control_volume->face_count);
    if (out_flux_table->convective_flux == NULL || out_flux_table->diffusive_flux == NULL || out_flux_table->total_flux == NULL) {
        hala_physics_fv_flux_table_reset(out_flux_table);
        return HALA_ERR_ALLOC;
    }

    {
        double left_dx = 0.5 * control_volume->cell_widths[0];
        double left_value = hala_physics_fv__boundary_face_value(control_volume->left_boundary, field[0], left_dx);
        double left_gradient = (field[0] - left_value) / HALA_MAX(left_dx, 1.0e-12);
        out_flux_table->convective_flux[0] = face_velocity[0] * ((face_velocity[0] >= 0.0) ? left_value : field[0]);
        out_flux_table->diffusive_flux[0] = -face_diffusivity[0] * left_gradient;
        out_flux_table->total_flux[0] = out_flux_table->convective_flux[0] + out_flux_table->diffusive_flux[0];
    }
    for (face_index = 1u; face_index < control_volume->cell_count; ++face_index) {
        double dx = 0.5 * (control_volume->cell_widths[face_index - 1u] + control_volume->cell_widths[face_index]);
        double left_state = field[face_index - 1u];
        double right_state = field[face_index];
        double upwind = (face_velocity[face_index] >= 0.0) ? left_state : right_state;
        double gradient = (right_state - left_state) / HALA_MAX(dx, 1.0e-12);
        out_flux_table->convective_flux[face_index] = face_velocity[face_index] * upwind;
        out_flux_table->diffusive_flux[face_index] = -face_diffusivity[face_index] * gradient;
        out_flux_table->total_flux[face_index] = out_flux_table->convective_flux[face_index] + out_flux_table->diffusive_flux[face_index];
    }
    {
        size_t last_face = control_volume->face_count - 1u;
        size_t last_cell = control_volume->cell_count - 1u;
        double right_dx = 0.5 * control_volume->cell_widths[last_cell];
        double right_value = hala_physics_fv__boundary_face_value(control_volume->right_boundary, field[last_cell], right_dx);
        double right_gradient = (right_value - field[last_cell]) / HALA_MAX(right_dx, 1.0e-12);
        out_flux_table->convective_flux[last_face] = face_velocity[last_face] * ((face_velocity[last_face] >= 0.0) ? field[last_cell] : right_value);
        out_flux_table->diffusive_flux[last_face] = -face_diffusivity[last_face] * right_gradient;
        out_flux_table->total_flux[last_face] = out_flux_table->convective_flux[last_face] + out_flux_table->diffusive_flux[last_face];
    }
    return HALA_OK;
}

HALA_EXPORT void hala_physics_fv_discretization_record_reset(hala_physics_fv_discretization_record_t* record)
{
    if (record == NULL) {
        return;
    }
    hala_free(record->source_term);
    hala_free(record->old_field);
    hala_free(record->updated_field);
    memset(record, 0, sizeof(*record));
}

HALA_EXPORT hala_status_t hala_physics_fv_discretization_record_build(
    hala_physics_fv_discretization_record_t* out_record,
    const hala_physics_fv_control_volume_t* control_volume,
    const hala_physics_fv_flux_table_t* flux_table,
    const double* field,
    const double* source_term,
    double time_step)
{
    size_t i;
    double old_mass = 0.0;
    double new_mass = 0.0;
    double source_mass = 0.0;
    hala_status_t status;
    if (out_record == NULL || control_volume == NULL || flux_table == NULL || field == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_record, 0, sizeof(*out_record));
    out_record->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_record->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    out_record->cell_count = control_volume->cell_count;
    out_record->time_step = time_step;
    hala_physics_fv__copy_label(out_record->control_volume_id, sizeof(out_record->control_volume_id), control_volume->control_volume_id);
    hala_physics_fv__copy_label(out_record->equation_name, sizeof(out_record->equation_name), control_volume->material_asset_id);
    hala_physics_fv__compose_sample_asset_path(
        out_record->asset_path,
        sizeof(out_record->asset_path),
        "solver_and_field_cache_package/discretization_record",
        control_volume->control_volume_id);
    hala_physics_fv__copy_label(out_record->convection_scheme, sizeof(out_record->convection_scheme), "upwind");
    hala_physics_fv__copy_label(out_record->diffusion_scheme, sizeof(out_record->diffusion_scheme), "two_point_flux");
    hala_physics_fv__copy_label(out_record->time_integration, sizeof(out_record->time_integration), "explicit_euler");
    hala_physics_fv__copy_label(out_record->pressure_velocity_coupling, sizeof(out_record->pressure_velocity_coupling), "segregated_reference");
    hala_physics_fv__copy_label(out_record->turbulence_model, sizeof(out_record->turbulence_model), "laminar_reference");
    status = hala_physics_fv__copy_doubles(&out_record->old_field, field, control_volume->cell_count);
    if (status != HALA_OK) { hala_physics_fv_discretization_record_reset(out_record); return status; }
    if (source_term != NULL) {
        status = hala_physics_fv__copy_doubles(&out_record->source_term, source_term, control_volume->cell_count);
    } else {
        out_record->source_term = hala_physics_fv__alloc_doubles(control_volume->cell_count);
        status = (out_record->source_term == NULL && control_volume->cell_count > 0u) ? HALA_ERR_ALLOC : HALA_OK;
    }
    if (status != HALA_OK) { hala_physics_fv_discretization_record_reset(out_record); return status; }
    out_record->updated_field = hala_physics_fv__alloc_doubles(control_volume->cell_count);
    if (out_record->updated_field == NULL && control_volume->cell_count > 0u) {
        hala_physics_fv_discretization_record_reset(out_record);
        return HALA_ERR_ALLOC;
    }

    for (i = 0u; i < control_volume->cell_count; ++i) {
        out_record->updated_field[i] = field[i] - time_step * (flux_table->total_flux[i + 1u] - flux_table->total_flux[i]) / control_volume->cell_volumes[i] + time_step * out_record->source_term[i];
        old_mass += field[i] * control_volume->cell_volumes[i];
        new_mass += out_record->updated_field[i] * control_volume->cell_volumes[i];
        source_mass += out_record->source_term[i] * control_volume->cell_volumes[i] * time_step;
        out_record->residual_l1 += fabs(out_record->updated_field[i] - field[i]);
    }
    out_record->residual_l1 /= (control_volume->cell_count > 0u) ? (double)control_volume->cell_count : 1.0;
    out_record->balance_error = fabs(new_mass - (old_mass - time_step * (flux_table->total_flux[control_volume->face_count - 1u] - flux_table->total_flux[0]) + source_mass)) / HALA_MAX(1.0, fabs(old_mass + source_mass));
    out_record->cfl = fabs(time_step) * hala_physics_fv__max_abs(flux_table->face_velocity, flux_table->face_count) / HALA_MAX(1.0e-12, control_volume->cell_widths[0]);
    for (i = 1u; i < control_volume->cell_count; ++i) {
        double candidate = fabs(time_step) * hala_physics_fv__max_abs(flux_table->face_velocity, flux_table->face_count) / HALA_MAX(1.0e-12, control_volume->cell_widths[i]);
        if (candidate > out_record->cfl) {
            out_record->cfl = candidate;
        }
    }
    if (out_record->cfl > 1.0) {
        hala_physics_fv__append_diagnostic(
            out_record->diagnostics,
            &out_record->diagnostic_count,
            "HALA_PHYSICS_FV_CFL_WARNING");
    }
    if (out_record->balance_error > 0.05) {
        hala_physics_fv__append_diagnostic(
            out_record->diagnostics,
            &out_record->diagnostic_count,
            "HALA_PHYSICS_FV_BALANCE_WARNING");
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_physics_fv_interpretation_report_build(
    hala_physics_fv_interpretation_report_t* out_report,
    const hala_physics_fv_control_volume_t* control_volume,
    const hala_physics_fv_flux_table_t* flux_table,
    const hala_physics_fv_discretization_record_t* record,
    const char* workflow_lane,
    double expected_minimum,
    double expected_maximum,
    double max_balance_error,
    double max_overshoot,
    double baseline_face_updates)
{
    size_t i;
    if (out_report == NULL || control_volume == NULL || flux_table == NULL || record == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_report, 0, sizeof(*out_report));
    out_report->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_report->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    hala_physics_fv__copy_label(out_report->control_volume_id, sizeof(out_report->control_volume_id), control_volume->control_volume_id);
    hala_physics_fv__copy_label(out_report->workflow_lane, sizeof(out_report->workflow_lane), workflow_lane);
    hala_physics_fv__compose_sample_asset_path(
        out_report->asset_path,
        sizeof(out_report->asset_path),
        "fluid_thermal_result_object_package/interpretation_report",
        control_volume->control_volume_id);
    out_report->min_field = record->updated_field[0];
    out_report->max_field = record->updated_field[0];
    for (i = 1u; i < record->cell_count; ++i) {
        if (record->updated_field[i] < out_report->min_field) {
            out_report->min_field = record->updated_field[i];
        }
        if (record->updated_field[i] > out_report->max_field) {
            out_report->max_field = record->updated_field[i];
        }
    }
    out_report->balance_error = record->balance_error;
    out_report->overshoot = HALA_MAX(0.0, out_report->max_field - expected_maximum);
    out_report->undershoot = HALA_MAX(0.0, expected_minimum - out_report->min_field);
    out_report->throughput_ratio = (double)flux_table->face_count / HALA_MAX(1.0, baseline_face_updates);
    out_report->functional_completeness = (flux_table->face_count == control_volume->face_count);
    out_report->numerical_stability = (record->balance_error <= max_balance_error) && (out_report->overshoot <= max_overshoot) && (out_report->undershoot <= max_overshoot);
    out_report->performance_ceiling = (out_report->throughput_ratio >= 1.0);
    if (out_report->functional_completeness) {
        hala_physics_fv__append_diagnostic(
            out_report->diagnostics,
            &out_report->diagnostic_count,
            "HALA_PHYSICS_FV_FUNCTIONAL_GATE_PASS");
    }
    if (!out_report->numerical_stability) {
        hala_physics_fv__append_diagnostic(
            out_report->diagnostics,
            &out_report->diagnostic_count,
            "HALA_PHYSICS_FV_STABILITY_GATE_FAIL");
    }
    if (out_report->performance_ceiling) {
        hala_physics_fv__append_diagnostic(
            out_report->diagnostics,
            &out_report->diagnostic_count,
            "HALA_PHYSICS_FV_PERFORMANCE_GATE_PASS");
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
    const hala_physics_fv_acceptance_case_t* acceptance_case,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_discretization_record_t* out_record)
{
    hala_status_t status;
    hala_physics_fv_flux_table_t flux_table;
    if (acceptance_case == NULL || out_control_volume == NULL || out_record == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(&flux_table, 0, sizeof(flux_table));
    memset(out_record, 0, sizeof(*out_record));

    status = hala_physics_fv_control_volume_init(
        out_control_volume,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
    if (status == HALA_OK) {
        status = hala_physics_fv_flux_table_build(
            &flux_table,
            out_control_volume,
            acceptance_case->initial_field,
            acceptance_case->face_velocity,
            acceptance_case->face_diffusivity);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_discretization_record_build(
            out_record,
            out_control_volume,
            &flux_table,
            acceptance_case->initial_field,
            acceptance_case->source_term,
            acceptance_case->dt);
    }

    hala_physics_fv_flux_table_reset(&flux_table);
    if (status != HALA_OK) {
        hala_physics_fv_control_volume_reset(out_control_volume);
        hala_physics_fv_discretization_record_reset(out_record);
    }
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_fluid_object_modeling_and_boundary_confirmation_by_id(
    const char* case_id,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_discretization_record_t* out_record)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (case_id == NULL || out_control_volume == NULL || out_record == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(case_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
        acceptance_case,
        out_control_volume,
        out_record);
}

HALA_EXPORT hala_status_t hala_physics_fv_mesh_asset_and_material_loading(
    const hala_physics_fv_acceptance_case_t* acceptance_case,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_flux_table_t* out_flux_table)
{
    hala_status_t status;
    if (acceptance_case == NULL || out_control_volume == NULL || out_flux_table == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_flux_table, 0, sizeof(*out_flux_table));

    status = hala_physics_fv_control_volume_init(
        out_control_volume,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
    if (status == HALA_OK) {
        status = hala_physics_fv_flux_table_build(
            out_flux_table,
            out_control_volume,
            acceptance_case->initial_field,
            acceptance_case->face_velocity,
            acceptance_case->face_diffusivity);
    }
    if (status != HALA_OK) {
        hala_physics_fv_control_volume_reset(out_control_volume);
        hala_physics_fv_flux_table_reset(out_flux_table);
    }
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_mesh_asset_and_material_loading_by_id(
    const char* case_id,
    hala_physics_fv_control_volume_t* out_control_volume,
    hala_physics_fv_flux_table_t* out_flux_table)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (case_id == NULL || out_control_volume == NULL || out_flux_table == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(case_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_mesh_asset_and_material_loading(
        acceptance_case,
        out_control_volume,
        out_flux_table);
}

HALA_EXPORT hala_status_t hala_physics_fv_solver_strategy_and_turbulence_configuration(
    const hala_physics_fv_acceptance_case_t* acceptance_case,
    hala_physics_fv_discretization_record_t* out_record,
    hala_physics_fv_interpretation_report_t* out_report)
{
    hala_status_t status;
    hala_physics_fv_control_volume_t control_volume;
    hala_physics_fv_flux_table_t flux_table;
    if (acceptance_case == NULL || out_record == NULL || out_report == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(&control_volume, 0, sizeof(control_volume));
    memset(&flux_table, 0, sizeof(flux_table));
    memset(out_record, 0, sizeof(*out_record));
    memset(out_report, 0, sizeof(*out_report));

    status = hala_physics_fv_control_volume_init(
        &control_volume,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
    if (status == HALA_OK) {
        status = hala_physics_fv_flux_table_build(
            &flux_table,
            &control_volume,
            acceptance_case->initial_field,
            acceptance_case->face_velocity,
            acceptance_case->face_diffusivity);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_discretization_record_build(
            out_record,
            &control_volume,
            &flux_table,
            acceptance_case->initial_field,
            acceptance_case->source_term,
            acceptance_case->dt);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_interpretation_report_build(
            out_report,
            &control_volume,
            &flux_table,
            out_record,
            "solver_strategy_and_turbulence_configuration",
            acceptance_case->expected_minimum,
            acceptance_case->expected_maximum,
            acceptance_case->expected_max_balance_error,
            acceptance_case->expected_max_overshoot,
            (double)acceptance_case->face_count);
    }

    hala_physics_fv_flux_table_reset(&flux_table);
    hala_physics_fv_control_volume_reset(&control_volume);
    if (status != HALA_OK) {
        hala_physics_fv_discretization_record_reset(out_record);
        memset(out_report, 0, sizeof(*out_report));
    }
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_solver_strategy_and_turbulence_configuration_by_id(
    const char* case_id,
    hala_physics_fv_discretization_record_t* out_record,
    hala_physics_fv_interpretation_report_t* out_report)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (case_id == NULL || out_record == NULL || out_report == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(case_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_solver_strategy_and_turbulence_configuration(
        acceptance_case,
        out_record,
        out_report);
}

static const char* hala_physics_fv__reference_profile_for_case(const char* case_id)
{
    if (case_id == NULL) {
        return "comsol_result_interpretation_threshold";
    }
    if (strncmp(case_id, "teaching_", 9u) == 0) {
        return "ansys_fluent_workflow_reference";
    }
    if (strncmp(case_id, "research_", 9u) == 0) {
        return "openfoam_capability_threshold";
    }
    return "comsol_result_interpretation_threshold";
}

HALA_EXPORT void hala_physics_fv_result_object_pack_reset(hala_physics_fv_result_object_pack_t* pack)
{
    if (pack == NULL) {
        return;
    }
    hala_physics_fv_control_volume_reset(&pack->control_volume_object);
    memset(pack, 0, sizeof(*pack));
}

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_build(
    hala_physics_fv_result_object_pack_t* out_pack,
    const hala_physics_fv_acceptance_case_t* acceptance_case)
{
    hala_status_t status;
    hala_physics_fv_flux_table_t flux_table;
    hala_physics_fv_discretization_record_t record;
    if (out_pack == NULL || acceptance_case == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_pack, 0, sizeof(*out_pack));
    memset(&flux_table, 0, sizeof(flux_table));
    memset(&record, 0, sizeof(record));

    out_pack->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_pack->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    hala_physics_fv__compose_label(out_pack->pack_id, sizeof(out_pack->pack_id), "result_object_pack.", acceptance_case->case_id);
    hala_physics_fv__copy_label(out_pack->sample_id, sizeof(out_pack->sample_id), acceptance_case->case_id);
    hala_physics_fv__copy_label(out_pack->primary_result_name, sizeof(out_pack->primary_result_name), "scalar_field");
    out_pack->workflow_lanes = acceptance_case->workflow_lanes;
    out_pack->workflow_lane_count = acceptance_case->workflow_lane_count;
    out_pack->workspace_targets = HALA_PHYSICS_FV_INTEGRATION_TARGETS;
    out_pack->workspace_target_count = sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS) / sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS[0]);

    status = hala_physics_fv_control_volume_init(
        &out_pack->control_volume_object,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
    if (status == HALA_OK) {
        status = hala_physics_fv_flux_table_build(
            &flux_table,
            &out_pack->control_volume_object,
            acceptance_case->initial_field,
            acceptance_case->face_velocity,
            acceptance_case->face_diffusivity);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_discretization_record_build(
            &record,
            &out_pack->control_volume_object,
            &flux_table,
            acceptance_case->initial_field,
            acceptance_case->source_term,
            acceptance_case->dt);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_interpretation_report_build(
            &out_pack->interpretation_report,
            &out_pack->control_volume_object,
            &flux_table,
            &record,
            (acceptance_case->workflow_lane_count > 0u) ? acceptance_case->workflow_lanes[0] : "solver_strategy_and_turbulence_configuration",
            acceptance_case->expected_minimum,
            acceptance_case->expected_maximum,
            acceptance_case->expected_max_balance_error,
            acceptance_case->expected_max_overshoot,
            (double)acceptance_case->face_count);
    }
    if (status == HALA_OK) {
        size_t i;
        status = hala_physics_fv_control_volume_sync_tensors(
            &out_pack->control_volume_object,
            record.updated_field,
            record.cell_count);
        if (status == HALA_OK) {
            out_pack->result_cell_count = record.cell_count;
            out_pack->result_preview_count = (record.cell_count < HALA_PHYSICS_FV_PREVIEW_MAX) ? record.cell_count : HALA_PHYSICS_FV_PREVIEW_MAX;
            for (i = 0u; i < out_pack->result_preview_count; ++i) {
                out_pack->result_preview[i] = record.updated_field[i];
            }
            hala_physics_fv__append_diagnostic_block(
                out_pack->diagnostics,
                &out_pack->diagnostic_count,
                out_pack->control_volume_object.diagnostics,
                out_pack->control_volume_object.diagnostic_count);
            hala_physics_fv__append_diagnostic_block(
                out_pack->diagnostics,
                &out_pack->diagnostic_count,
                out_pack->interpretation_report.diagnostics,
                out_pack->interpretation_report.diagnostic_count);
        }
    }

    hala_physics_fv_discretization_record_reset(&record);
    hala_physics_fv_flux_table_reset(&flux_table);
    if (status != HALA_OK) {
        hala_physics_fv_result_object_pack_reset(out_pack);
    }
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_build_for_sample(
    hala_physics_fv_result_object_pack_t* out_pack,
    const char* sample_id)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_pack == NULL || sample_id == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(sample_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_result_object_pack_build(out_pack, acceptance_case);
}

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_find(
    hala_physics_fv_result_object_pack_t* out_pack,
    const char* sample_id)
{
    return hala_physics_fv_result_object_pack_build_for_sample(out_pack, sample_id);
}

HALA_EXPORT hala_status_t hala_physics_fv_result_object_pack_find_by_asset_path(
    hala_physics_fv_result_object_pack_t* out_pack,
    const char* asset_path)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_pack == NULL || asset_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv__acceptance_case_from_pack_asset_path(
        asset_path,
        "fluid_thermal_result_object_package/result_object_pack/");
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_result_object_pack_build(out_pack, acceptance_case);
}

HALA_EXPORT void hala_physics_fv_field_cache_pack_reset(hala_physics_fv_field_cache_pack_t* pack)
{
    if (pack == NULL) {
        return;
    }
    hala_physics_fv_flux_table_reset(&pack->flux_table);
    hala_physics_fv_discretization_record_reset(&pack->discretization_record);
    memset(pack, 0, sizeof(*pack));
}

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_build(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const hala_physics_fv_acceptance_case_t* acceptance_case)
{
    hala_status_t status;
    hala_physics_fv_control_volume_t control_volume;
    hala_physics_fv_interpretation_report_t report;
    if (out_pack == NULL || acceptance_case == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_pack, 0, sizeof(*out_pack));
    memset(&control_volume, 0, sizeof(control_volume));
    memset(&report, 0, sizeof(report));

    out_pack->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_pack->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    hala_physics_fv__compose_label(out_pack->pack_id, sizeof(out_pack->pack_id), "field_cache_pack.", acceptance_case->case_id);
    hala_physics_fv__copy_label(out_pack->sample_id, sizeof(out_pack->sample_id), acceptance_case->case_id);
    hala_physics_fv__copy_label(out_pack->equation_name, sizeof(out_pack->equation_name), acceptance_case->model);
    hala_physics_fv__copy_label(out_pack->hardware_lane, sizeof(out_pack->hardware_lane), "c_reference");

    status = hala_physics_fv_control_volume_init(
        &control_volume,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
    if (status == HALA_OK) {
        status = hala_physics_fv_flux_table_build(
            &out_pack->flux_table,
            &control_volume,
            acceptance_case->initial_field,
            acceptance_case->face_velocity,
            acceptance_case->face_diffusivity);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_discretization_record_build(
            &out_pack->discretization_record,
            &control_volume,
            &out_pack->flux_table,
            acceptance_case->initial_field,
            acceptance_case->source_term,
            acceptance_case->dt);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_interpretation_report_build(
            &report,
            &control_volume,
            &out_pack->flux_table,
            &out_pack->discretization_record,
            (acceptance_case->workflow_lane_count > 0u) ? acceptance_case->workflow_lanes[0] : "solver_strategy_and_turbulence_configuration",
            acceptance_case->expected_minimum,
            acceptance_case->expected_maximum,
            acceptance_case->expected_max_balance_error,
            acceptance_case->expected_max_overshoot,
            (double)acceptance_case->face_count);
    }
    if (status == HALA_OK) {
        out_pack->face_update_count = out_pack->flux_table.face_count;
        out_pack->baseline_face_updates = acceptance_case->face_count;
        out_pack->throughput_ratio = report.throughput_ratio;
        hala_physics_fv__append_diagnostic_block(
            out_pack->diagnostics,
            &out_pack->diagnostic_count,
            out_pack->flux_table.diagnostics,
            out_pack->flux_table.diagnostic_count);
        hala_physics_fv__append_diagnostic_block(
            out_pack->diagnostics,
            &out_pack->diagnostic_count,
            out_pack->discretization_record.diagnostics,
            out_pack->discretization_record.diagnostic_count);
        hala_physics_fv__append_diagnostic_block(
            out_pack->diagnostics,
            &out_pack->diagnostic_count,
            report.diagnostics,
            report.diagnostic_count);
    }

    hala_physics_fv_control_volume_reset(&control_volume);
    if (status != HALA_OK) {
        hala_physics_fv_field_cache_pack_reset(out_pack);
    }
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_build_for_sample(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const char* sample_id)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_pack == NULL || sample_id == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(sample_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_field_cache_pack_build(out_pack, acceptance_case);
}

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_find(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const char* sample_id)
{
    return hala_physics_fv_field_cache_pack_build_for_sample(out_pack, sample_id);
}

HALA_EXPORT hala_status_t hala_physics_fv_field_cache_pack_find_by_asset_path(
    hala_physics_fv_field_cache_pack_t* out_pack,
    const char* asset_path)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_pack == NULL || asset_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv__acceptance_case_from_pack_asset_path(
        asset_path,
        "solver_and_field_cache_package/field_cache_pack/");
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_field_cache_pack_build(out_pack, acceptance_case);
}

HALA_EXPORT void hala_physics_fv_regression_sample_pack_reset(hala_physics_fv_regression_sample_pack_t* pack)
{
    if (pack == NULL) {
        return;
    }
    hala_physics_fv_result_object_pack_reset(&pack->result_object_pack);
    hala_physics_fv_field_cache_pack_reset(&pack->field_cache_pack);
    memset(pack, 0, sizeof(*pack));
}

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_build(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const hala_physics_fv_acceptance_case_t* acceptance_case)
{
    hala_status_t status;
    if (out_pack == NULL || acceptance_case == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_pack, 0, sizeof(*out_pack));
    out_pack->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_pack->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    hala_physics_fv__compose_label(out_pack->pack_id, sizeof(out_pack->pack_id), "finite_volume_sample_pack.", acceptance_case->case_id);
    hala_physics_fv__copy_label(out_pack->sample_id, sizeof(out_pack->sample_id), acceptance_case->case_id);
    hala_physics_fv__copy_label(out_pack->scenario, sizeof(out_pack->scenario), acceptance_case->scenario);
    hala_physics_fv__copy_label(
        out_pack->workflow_id,
        sizeof(out_pack->workflow_id),
        (acceptance_case->workflow_lane_count > 0u) ? acceptance_case->workflow_lanes[0] : "solver_strategy_and_turbulence_configuration");
    hala_physics_fv__copy_label(
        out_pack->reference_profile,
        sizeof(out_pack->reference_profile),
        hala_physics_fv__reference_profile_for_case(acceptance_case->case_id));
    out_pack->public_case = acceptance_case->public_case;

    status = hala_physics_fv_result_object_pack_build(&out_pack->result_object_pack, acceptance_case);
    if (status == HALA_OK) {
        status = hala_physics_fv_field_cache_pack_build(&out_pack->field_cache_pack, acceptance_case);
    }
    if (status == HALA_OK) {
        hala_physics_fv__append_diagnostic_block(
            out_pack->diagnostics,
            &out_pack->diagnostic_count,
            out_pack->result_object_pack.diagnostics,
            out_pack->result_object_pack.diagnostic_count);
        hala_physics_fv__append_diagnostic_block(
            out_pack->diagnostics,
            &out_pack->diagnostic_count,
            out_pack->field_cache_pack.diagnostics,
            out_pack->field_cache_pack.diagnostic_count);
    }
    if (status != HALA_OK) {
        hala_physics_fv_regression_sample_pack_reset(out_pack);
    }
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_build_for_sample(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const char* sample_id)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_pack == NULL || sample_id == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(sample_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_regression_sample_pack_build(out_pack, acceptance_case);
}

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_find(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const char* sample_id)
{
    return hala_physics_fv_regression_sample_pack_build_for_sample(out_pack, sample_id);
}

HALA_EXPORT hala_status_t hala_physics_fv_regression_sample_pack_find_by_asset_path(
    hala_physics_fv_regression_sample_pack_t* out_pack,
    const char* asset_path)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_pack == NULL || asset_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv__acceptance_case_from_pack_asset_path(
        asset_path,
        "industrial_case_and_public_regression_package/finite_volume_sample_pack/");
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_regression_sample_pack_build(out_pack, acceptance_case);
}

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_object_find(
    hala_physics_fv_control_volume_t* out_control_volume,
    const char* sample_id)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_control_volume == NULL || sample_id == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(sample_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_control_volume_init(
        out_control_volume,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
}

HALA_EXPORT hala_status_t hala_physics_fv_control_volume_object_find_by_asset_path(
    hala_physics_fv_control_volume_t* out_control_volume,
    const char* asset_path)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_control_volume == NULL || asset_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv__acceptance_case_from_pack_asset_path(
        asset_path,
        "fluid_thermal_result_object_package/control_volume_object/");
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_control_volume_init(
        out_control_volume,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
}

HALA_EXPORT hala_status_t hala_physics_fv_flux_table_find(
    hala_physics_fv_flux_table_t* out_flux_table,
    const char* sample_id)
{
    hala_status_t status;
    hala_physics_fv_control_volume_t control_volume;
    if (out_flux_table == NULL || sample_id == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(&control_volume, 0, sizeof(control_volume));
    status = hala_physics_fv_mesh_asset_and_material_loading_by_id(
        sample_id,
        &control_volume,
        out_flux_table);
    hala_physics_fv_control_volume_reset(&control_volume);
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_flux_table_find_by_asset_path(
    hala_physics_fv_flux_table_t* out_flux_table,
    const char* asset_path)
{
    hala_status_t status;
    hala_physics_fv_control_volume_t control_volume;
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_flux_table == NULL || asset_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv__acceptance_case_from_pack_asset_path(
        asset_path,
        "solver_and_field_cache_package/flux_table/");
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(&control_volume, 0, sizeof(control_volume));
    status = hala_physics_fv_mesh_asset_and_material_loading(
        acceptance_case,
        &control_volume,
        out_flux_table);
    hala_physics_fv_control_volume_reset(&control_volume);
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_discretization_record_find(
    hala_physics_fv_discretization_record_t* out_record,
    const char* sample_id)
{
    hala_status_t status;
    hala_physics_fv_control_volume_t control_volume;
    if (out_record == NULL || sample_id == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    memset(&control_volume, 0, sizeof(control_volume));
    status = hala_physics_fv_fluid_object_modeling_and_boundary_confirmation_by_id(
        sample_id,
        &control_volume,
        out_record);
    hala_physics_fv_control_volume_reset(&control_volume);
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_discretization_record_find_by_asset_path(
    hala_physics_fv_discretization_record_t* out_record,
    const char* asset_path)
{
    hala_status_t status;
    hala_physics_fv_control_volume_t control_volume;
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_record == NULL || asset_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv__acceptance_case_from_pack_asset_path(
        asset_path,
        "solver_and_field_cache_package/discretization_record/");
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(&control_volume, 0, sizeof(control_volume));
    status = hala_physics_fv_fluid_object_modeling_and_boundary_confirmation(
        acceptance_case,
        &control_volume,
        out_record);
    hala_physics_fv_control_volume_reset(&control_volume);
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_interpretation_report_find(
    hala_physics_fv_interpretation_report_t* out_report,
    const char* sample_id)
{
    if (out_report == NULL || sample_id == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    return hala_physics_fv_run_acceptance_case_by_id(sample_id, out_report);
}

HALA_EXPORT hala_status_t hala_physics_fv_interpretation_report_find_by_asset_path(
    hala_physics_fv_interpretation_report_t* out_report,
    const char* asset_path)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    if (out_report == NULL || asset_path == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv__acceptance_case_from_pack_asset_path(
        asset_path,
        "fluid_thermal_result_object_package/interpretation_report/");
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    return hala_physics_fv_run_acceptance_case_by_id(
        acceptance_case->case_id,
        out_report);
}

HALA_EXPORT void hala_physics_fv_workspace_entry_reset(hala_physics_fv_workspace_entry_t* entry)
{
    size_t i;
    if (entry == NULL) {
        return;
    }
    if (entry->regression_samples != NULL) {
        for (i = 0u; i < entry->regression_sample_count; ++i) {
            hala_physics_fv_regression_sample_pack_reset(&entry->regression_samples[i]);
        }
    }
    hala_free(entry->regression_samples);
    memset(entry, 0, sizeof(*entry));
}

HALA_EXPORT hala_status_t hala_physics_fv_workspace_entry_build(
    hala_physics_fv_workspace_entry_t* out_entry,
    bool public_only)
{
    size_t i;
    size_t write_index = 0u;
    size_t sample_count = 0u;
    if (out_entry == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_entry, 0, sizeof(*out_entry));

    for (i = 0u; i < hala_physics_fv_acceptance_case_count(); ++i) {
        const hala_physics_fv_acceptance_case_t* acceptance_case = hala_physics_fv_acceptance_case_at(i);
        if (acceptance_case != NULL && (!public_only || acceptance_case->public_case)) {
            sample_count += 1u;
        }
    }

    out_entry->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_entry->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    hala_physics_fv__copy_label(out_entry->entry_id, sizeof(out_entry->entry_id), HALA_PHYSICS_FV_WORKSPACE_ENTRY_ID);
    out_entry->foundation_packet = hala_physics_fv_foundation_packet();
    out_entry->route_contracts = HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS;
    out_entry->route_contract_count = sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS) / sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[0]);
    out_entry->integration_targets = HALA_PHYSICS_FV_INTEGRATION_TARGETS;
    out_entry->integration_target_count = sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS) / sizeof(HALA_PHYSICS_FV_INTEGRATION_TARGETS[0]);
    out_entry->regression_sample_count = sample_count;
    if (sample_count > 0u) {
        out_entry->regression_samples = (hala_physics_fv_regression_sample_pack_t*)hala_alloc(sample_count * sizeof(hala_physics_fv_regression_sample_pack_t));
        if (out_entry->regression_samples == NULL) {
            hala_physics_fv_workspace_entry_reset(out_entry);
            return HALA_ERR_ALLOC;
        }
        hala_physics_fv__zero_bytes(out_entry->regression_samples, sample_count * sizeof(hala_physics_fv_regression_sample_pack_t));
    }

    for (i = 0u; i < hala_physics_fv_acceptance_case_count(); ++i) {
        hala_status_t status;
        const hala_physics_fv_acceptance_case_t* acceptance_case = hala_physics_fv_acceptance_case_at(i);
        if (acceptance_case == NULL || (public_only && !acceptance_case->public_case)) {
            continue;
        }
        status = hala_physics_fv_regression_sample_pack_build(&out_entry->regression_samples[write_index], acceptance_case);
        if (status != HALA_OK) {
            hala_physics_fv_workspace_entry_reset(out_entry);
            return status;
        }
        hala_physics_fv__append_diagnostic_block(
            out_entry->diagnostics,
            &out_entry->diagnostic_count,
            out_entry->regression_samples[write_index].diagnostics,
            out_entry->regression_samples[write_index].diagnostic_count);
        write_index += 1u;
    }
    hala_physics_fv__append_diagnostic(
        out_entry->diagnostics,
        &out_entry->diagnostic_count,
        "HALA_PHYSICS_FV_STAGE_DELIVERABLES_FROZEN");
    hala_physics_fv__append_diagnostic(
        out_entry->diagnostics,
        &out_entry->diagnostic_count,
        "HALA_PHYSICS_FV_FOUNDATION_FROZEN");
    return HALA_OK;
}

HALA_EXPORT size_t hala_physics_fv_asset_count(void)
{
    return hala_physics_fv__asset_count_internal();
}

HALA_EXPORT const hala_physics_fv_asset_record_t* hala_physics_fv_asset_at(size_t index)
{
    if (index >= hala_physics_fv_asset_count()) {
        return NULL;
    }
    if (hala_physics_fv__ensure_asset_loaded(index) != HALA_OK) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_ASSET_RECORDS[index];
}

HALA_EXPORT const hala_physics_fv_asset_record_t* hala_physics_fv_asset_find(const char* asset_id)
{
    size_t i;
    if (asset_id == NULL || asset_id[0] == '\0') {
        return NULL;
    }
    for (i = 0u; i < hala_physics_fv_asset_count(); ++i) {
        if (strcmp(HALA_PHYSICS_FV_ASSET_RECORDS[i].asset_id, asset_id) == 0) {
            return hala_physics_fv_asset_at(i);
        }
    }
    return NULL;
}

HALA_EXPORT hala_status_t hala_physics_fv_foundation_asset_document_read(
    const char* asset_reference,
    const char* root_directory,
    char* buffer,
    size_t buffer_size,
    size_t* out_len)
{
    const hala_physics_fv_asset_record_t* asset;
    const char* relative_path = NULL;
    char resolved_path[HALA_PHYSICS_FV_PATH_MAX];
    char* text = NULL;
    size_t text_size = 0u;
    hala_status_t status;

    if (asset_reference == NULL || buffer == NULL || out_len == NULL) {
        return HALA_ERR_NULL_PTR;
    }

    asset = hala_physics_fv__foundation_asset_record_from_reference(
        asset_reference,
        &relative_path);
    if (asset == NULL || relative_path == NULL) {
        return HALA_ERR_INVALID_ARG;
    }

    if (root_directory == NULL || root_directory[0] == '\0') {
        hala_physics_fv__copy_label(resolved_path, sizeof(resolved_path), asset->asset_path);
    } else {
        hala_physics_fv__compose_asset_fs_path(
            resolved_path,
            sizeof(resolved_path),
            root_directory,
            relative_path);
    }

    status = hala_physics_fv__read_text_file(resolved_path, &text, &text_size);
    if (status != HALA_OK) {
        return status;
    }
    *out_len = text_size;
    if (text_size + 1u > buffer_size) {
        hala_free(text);
        return (hala_status_t)HALA_ERR_OVERFLOW;
    }
    memcpy(buffer, text, text_size + 1u);
    hala_free(text);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_physics_fv_foundation_asset_status(
    const char* asset_reference,
    const char* root_directory,
    hala_physics_fv_foundation_asset_status_t* out_status)
{
    const hala_physics_fv_asset_record_t* asset;
    const char* relative_path = NULL;
    char* actual_text = NULL;
    size_t actual_size = 0u;
    hala_status_t read_status;

    if (asset_reference == NULL || out_status == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_status, 0, sizeof(*out_status));

    asset = hala_physics_fv__foundation_asset_record_from_reference(
        asset_reference,
        &relative_path);
    if (asset == NULL || relative_path == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    asset = hala_physics_fv_asset_find(asset->asset_id);
    if (asset == NULL) {
        return (hala_status_t)HALA_ERR_IO;
    }

    hala_physics_fv__copy_label(out_status->asset_id, sizeof(out_status->asset_id), asset->asset_id);
    hala_physics_fv__copy_label(out_status->asset_path, sizeof(out_status->asset_path), relative_path);
    if (root_directory == NULL || root_directory[0] == '\0') {
        hala_physics_fv__copy_label(out_status->resolved_path, sizeof(out_status->resolved_path), asset->asset_path);
    } else {
        hala_physics_fv__compose_asset_fs_path(
            out_status->resolved_path,
            sizeof(out_status->resolved_path),
            root_directory,
            relative_path);
    }

    read_status = hala_physics_fv__read_text_file(
        out_status->resolved_path,
        &actual_text,
        &actual_size);
    if (read_status == HALA_OK) {
        out_status->exists = true;
        out_status->in_sync = (asset->payload_json != NULL) &&
            (actual_size == asset->payload_size) &&
            (memcmp(actual_text, asset->payload_json, actual_size) == 0);
        if (!out_status->in_sync) {
            hala_physics_fv__append_drift_field(out_status, "content");
        }
        hala_free(actual_text);
        return HALA_OK;
    }
    if (read_status == (hala_status_t)HALA_ERR_IO) {
        hala_physics_fv__append_drift_field(out_status, "missing");
        return HALA_OK;
    }
    return read_status;
}

HALA_EXPORT size_t hala_physics_fv_topic_shell_count(void)
{
    return hala_physics_fv__build_topic_shells();
}

HALA_EXPORT const hala_physics_fv_topic_shell_t* hala_physics_fv_topic_shell_at(size_t index)
{
    size_t count = hala_physics_fv__build_topic_shells();
    if (index >= count) {
        return NULL;
    }
    return &hala_physics_fv__tls_topic_shells[index];
}

HALA_EXPORT const hala_physics_fv_topic_shell_t* hala_physics_fv_topic_shell_find(
    const char* topic_id)
{
    size_t count;
    if (topic_id == NULL || topic_id[0] == '\0') {
        return NULL;
    }
    count = hala_physics_fv__build_topic_shells();
    return (const hala_physics_fv_topic_shell_t*)hala_physics_fv__find_record_by_id(
        hala_physics_fv__tls_topic_shells,
        count,
        sizeof(hala_physics_fv__tls_topic_shells[0]),
        offsetof(hala_physics_fv_topic_shell_t, topic_id),
        topic_id);
}

HALA_EXPORT const hala_physics_fv_topic_shell_t* hala_physics_fv_topic_shell_find_by_asset_path(
    const char* asset_path)
{
    size_t count;
    if (asset_path == NULL || asset_path[0] == '\0') {
        return NULL;
    }
    count = hala_physics_fv__build_topic_shells();
    return (const hala_physics_fv_topic_shell_t*)hala_physics_fv__find_record_by_asset_path(
        hala_physics_fv__tls_topic_shells,
        count,
        sizeof(hala_physics_fv__tls_topic_shells[0]),
        offsetof(hala_physics_fv_topic_shell_t, asset_path),
        asset_path);
}

HALA_EXPORT void hala_physics_fv_foundation_manifest_reset(
    hala_physics_fv_foundation_manifest_t* manifest)
{
    size_t i;
    if (manifest == NULL) {
        return;
    }
    if (manifest->result_object_packs != NULL) {
        for (i = 0u; i < manifest->result_object_pack_count; ++i) {
            hala_physics_fv_result_object_pack_reset(&manifest->result_object_packs[i]);
        }
        hala_free(manifest->result_object_packs);
    }
    if (manifest->field_cache_packs != NULL) {
        for (i = 0u; i < manifest->field_cache_pack_count; ++i) {
            hala_physics_fv_field_cache_pack_reset(&manifest->field_cache_packs[i]);
        }
        hala_free(manifest->field_cache_packs);
    }
    hala_free((void*)manifest->public_sample_ids);
    hala_physics_fv_workspace_entry_reset(&manifest->workspace_entry);
    memset(manifest, 0, sizeof(*manifest));
}

HALA_EXPORT hala_status_t hala_physics_fv_foundation_manifest_build(
    hala_physics_fv_foundation_manifest_t* out_manifest)
{
    hala_status_t status = HALA_OK;
    size_t i;
    size_t case_count;

    if (out_manifest == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    memset(out_manifest, 0, sizeof(*out_manifest));

    out_manifest->schema_version = HALA_PHYSICS_FV_OBJECT_SCHEMA_VERSION;
    out_manifest->version_tag = HALA_PHYSICS_FV_OBJECT_VERSION_TAG;
    out_manifest->foundation_packet = hala_physics_fv_foundation_packet();
    out_manifest->face_update_baseline = hala_physics_fv_face_update_baseline();
    out_manifest->hardware_promotion_evaluation = hala_physics_fv_hardware_promotion_evaluation();
    out_manifest->integration_targets = out_manifest->foundation_packet->integration_targets;
    out_manifest->integration_target_count = out_manifest->foundation_packet->integration_target_count;
    out_manifest->asset_paths = out_manifest->foundation_packet->asset_paths;
    out_manifest->asset_path_count = out_manifest->foundation_packet->asset_path_count;

    for (i = 0u; i < hala_physics_fv_asset_count(); ++i) {
        status = hala_physics_fv__ensure_asset_loaded(i);
        if (status != HALA_OK) {
            goto fail;
        }
    }
    out_manifest->assets = HALA_PHYSICS_FV_ASSET_RECORDS;
    out_manifest->asset_count = hala_physics_fv_asset_count();

    status = hala_physics_fv_workspace_entry_build(&out_manifest->workspace_entry, false);
    if (status != HALA_OK) {
        goto fail;
    }
    out_manifest->regression_sample_packs = out_manifest->workspace_entry.regression_samples;
    out_manifest->regression_sample_pack_count = out_manifest->workspace_entry.regression_sample_count;
    out_manifest->topic_shell_count = hala_physics_fv__build_topic_shells();
    out_manifest->topic_shells =
        (out_manifest->topic_shell_count > 0u) ? hala_physics_fv__tls_topic_shells : NULL;

    case_count = hala_physics_fv_acceptance_case_count();
    out_manifest->result_object_pack_count = case_count;
    out_manifest->field_cache_pack_count = case_count;
    if (case_count > 0u) {
        out_manifest->result_object_packs = (hala_physics_fv_result_object_pack_t*)hala_alloc(
            case_count * sizeof(hala_physics_fv_result_object_pack_t));
        if (out_manifest->result_object_packs == NULL) {
            status = HALA_ERR_ALLOC;
            goto fail;
        }
        out_manifest->field_cache_packs = (hala_physics_fv_field_cache_pack_t*)hala_alloc(
            case_count * sizeof(hala_physics_fv_field_cache_pack_t));
        if (out_manifest->field_cache_packs == NULL) {
            status = HALA_ERR_ALLOC;
            goto fail;
        }
        hala_physics_fv__zero_bytes(
            out_manifest->result_object_packs,
            case_count * sizeof(hala_physics_fv_result_object_pack_t));
        hala_physics_fv__zero_bytes(
            out_manifest->field_cache_packs,
            case_count * sizeof(hala_physics_fv_field_cache_pack_t));
    }

    for (i = 0u; i < case_count; ++i) {
        const hala_physics_fv_acceptance_case_t* acceptance_case = hala_physics_fv_acceptance_case_at(i);
        if (acceptance_case == NULL) {
            status = (hala_status_t)HALA_ERR_INTERNAL;
            goto fail;
        }
        status = hala_physics_fv_result_object_pack_build(
            &out_manifest->result_object_packs[i],
            acceptance_case);
        if (status != HALA_OK) {
            goto fail;
        }
        status = hala_physics_fv_field_cache_pack_build(
            &out_manifest->field_cache_packs[i],
            acceptance_case);
        if (status != HALA_OK) {
            goto fail;
        }
    }

    status = hala_physics_fv__collect_public_sample_ids(
        out_manifest->regression_sample_packs,
        out_manifest->regression_sample_pack_count,
        &out_manifest->public_sample_ids,
        &out_manifest->public_sample_id_count);
    if (status != HALA_OK) {
        goto fail;
    }

    hala_physics_fv__append_diagnostic(
        out_manifest->diagnostics,
        &out_manifest->diagnostic_count,
        "HALA_PHYSICS_FV_ASSET_CATALOG_READY");
    hala_physics_fv__append_diagnostic(
        out_manifest->diagnostics,
        &out_manifest->diagnostic_count,
        "HALA_PHYSICS_FV_WORKSPACE_ENTRY_READY");
    hala_physics_fv__append_diagnostic(
        out_manifest->diagnostics,
        &out_manifest->diagnostic_count,
        "HALA_PHYSICS_FV_FOUNDATION_MANIFEST_READY");
    return HALA_OK;

fail:
    hala_physics_fv_foundation_manifest_reset(out_manifest);
    return status;
}

HALA_EXPORT const hala_physics_fv_foundation_freeze_contract_report_t*
hala_physics_fv_foundation_freeze_contract_report(const char* root_directory)
{
    hala_physics_fv_foundation_freeze_contract_report_t* report =
        &hala_physics_fv__tls_freeze_contract_report;
    const hala_physics_fv_foundation_packet_t* packet = hala_physics_fv_foundation_packet();
    const hala_physics_fv_foundation_readiness_t* readiness = hala_physics_fv_foundation_readiness();
    const hala_physics_fv_foundation_commitment_ledger_t* ledger =
        hala_physics_fv_foundation_commitment_ledger();
    const size_t sample_count = hala_physics_fv_acceptance_case_count();
    size_t whole_targets = 0u;
    size_t package_targets = 0u;
    size_t i;

    memset(report, 0, sizeof(*report));
    report->gate_id = "foundation_freeze_contract";
    report->stage = HALA_PHYSICS_FV_STAGE_FOUNDATION_FROZEN;
    report->foundation_packet_id = HALA_PHYSICS_FV_FOUNDATION_PACKET_ID;
    report->promotion_ready = (readiness != NULL) && readiness->promotion_ready;
    report->readiness = readiness;
    report->sample_count = sample_count;
    report->formal_object_kind_count =
        sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS) / sizeof(HALA_PHYSICS_FV_FROZEN_OBJECTS[0]);
    report->object_instance_count = sample_count * report->formal_object_kind_count;
    report->route_contract_count = hala_physics_fv_workspace_route_contract_count();
    report->topic_shell_count = hala_physics_fv_topic_shell_count();
    report->asset_count = hala_physics_fv_asset_count();

    for (i = 0u; i < sample_count; ++i) {
        const hala_physics_fv_acceptance_case_t* acceptance_case = hala_physics_fv_acceptance_case_at(i);
        hala_physics_fv_control_volume_t control_volume;
        hala_physics_fv_flux_table_t flux_table;
        hala_physics_fv_discretization_record_t discretization_record;
        hala_physics_fv_interpretation_report_t interpretation_report;
        hala_status_t status;

        memset(&control_volume, 0, sizeof(control_volume));
        memset(&flux_table, 0, sizeof(flux_table));
        memset(&discretization_record, 0, sizeof(discretization_record));
        memset(&interpretation_report, 0, sizeof(interpretation_report));

        if (acceptance_case == NULL) {
            continue;
        }
        if (acceptance_case->public_case) {
            report->public_sample_count += 1u;
        }

        status = hala_physics_fv_control_volume_object_find(
            &control_volume,
            acceptance_case->case_id);
        if (status == HALA_OK) {
            report->loadable_object_instance_count += 1u;
        }
        hala_physics_fv_control_volume_reset(&control_volume);

        status = hala_physics_fv_flux_table_find(&flux_table, acceptance_case->case_id);
        if (status == HALA_OK) {
            report->loadable_object_instance_count += 1u;
        }
        hala_physics_fv_flux_table_reset(&flux_table);

        status = hala_physics_fv_discretization_record_find(
            &discretization_record,
            acceptance_case->case_id);
        if (status == HALA_OK) {
            report->loadable_object_instance_count += 1u;
        }
        hala_physics_fv_discretization_record_reset(&discretization_record);

        status = hala_physics_fv_interpretation_report_find(
            &interpretation_report,
            acceptance_case->case_id);
        if (status == HALA_OK &&
            interpretation_report.functional_completeness &&
            interpretation_report.numerical_stability &&
            interpretation_report.performance_ceiling) {
            report->loadable_object_instance_count += 1u;
        }
    }

    for (i = 0u; i < report->asset_count; ++i) {
        const hala_physics_fv_asset_record_t* asset = hala_physics_fv_asset_at(i);
        hala_physics_fv_foundation_asset_status_t status;
        hala_status_t status_code;

        if (asset == NULL) {
            report->asset_missing_count += 1u;
            continue;
        }

        memset(&status, 0, sizeof(status));
        status_code = hala_physics_fv_foundation_asset_status(
            asset->asset_id,
            root_directory,
            &status);
        if (status_code != HALA_OK || !status.exists) {
            report->asset_missing_count += 1u;
        } else if (status.in_sync) {
            report->asset_in_sync_count += 1u;
        } else {
            report->asset_drift_count += 1u;
        }
    }

    for (i = 0u; i < report->route_contract_count; ++i) {
        const hala_physics_fv_workspace_route_contract_t* route =
            hala_physics_fv_workspace_route_contract_at(i);
        size_t j;
        if (route == NULL || !route->public_route || !hala_physics_fv__route_contract_is_complete(route)) {
            continue;
        }
        if (hala_physics_fv__is_whole_machine_target(route->target)) {
            whole_targets += 1u;
        } else {
            package_targets += 1u;
        }
        for (j = 0u; j < route->package_kind_count; ++j) {
            if (hala_physics_fv__list_contains(
                    HALA_PHYSICS_FV_SUPPORTED_PACKAGE_KINDS,
                    sizeof(HALA_PHYSICS_FV_SUPPORTED_PACKAGE_KINDS) /
                        sizeof(HALA_PHYSICS_FV_SUPPORTED_PACKAGE_KINDS[0]),
                    route->package_kinds[j])) {
                package_targets += 1u;
            }
        }
    }
    report->whole_machine_target_count = whole_targets;
    report->package_target_count = package_targets;

    report->asset_sync_passes =
        report->asset_count > 0u &&
        report->asset_in_sync_count == report->asset_count &&
        report->asset_missing_count == 0u &&
        report->asset_drift_count == 0u;
    report->object_instance_load_passes =
        report->object_instance_count > 0u &&
        report->loadable_object_instance_count == report->object_instance_count;
    report->workspace_route_passes =
        report->route_contract_count >=
            (sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS) /
             sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS[0])) &&
        report->whole_machine_target_count >=
            (sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS) /
             sizeof(HALA_PHYSICS_FV_REQUIRED_WORKSPACE_ROUTE_TARGETS[0]));
    report->acceptance_sample_passes =
        report->sample_count > 0u &&
        report->public_sample_count == report->sample_count &&
        readiness != NULL &&
        readiness->gate_transport_balance_and_boundedness &&
        readiness->gate_frozen_baseline_face_updates;
    report->passes =
        packet != NULL &&
        ledger != NULL &&
        report->promotion_ready &&
        report->asset_sync_passes &&
        report->object_instance_load_passes &&
        report->workspace_route_passes &&
        report->acceptance_sample_passes;

    hala_physics_fv__append_diagnostic(
        report->diagnostics,
        &report->diagnostic_count,
        report->promotion_ready
            ? "HALA_PHYSICS_FV_FREEZE_PROMOTION_READY"
            : "HALA_PHYSICS_FV_FREEZE_PROMOTION_BLOCKED");
    hala_physics_fv__append_diagnostic(
        report->diagnostics,
        &report->diagnostic_count,
        report->asset_sync_passes
            ? "HALA_PHYSICS_FV_FREEZE_ASSETS_IN_SYNC"
            : "HALA_PHYSICS_FV_FREEZE_ASSET_DRIFT");
    hala_physics_fv__append_diagnostic(
        report->diagnostics,
        &report->diagnostic_count,
        report->object_instance_load_passes
            ? "HALA_PHYSICS_FV_FREEZE_OBJECTS_LOADABLE"
            : "HALA_PHYSICS_FV_FREEZE_OBJECT_LOAD_GAP");
    hala_physics_fv__append_diagnostic(
        report->diagnostics,
        &report->diagnostic_count,
        report->workspace_route_passes
            ? "HALA_PHYSICS_FV_FREEZE_WORKSPACE_ROUTES_READY"
            : "HALA_PHYSICS_FV_FREEZE_WORKSPACE_ROUTE_GAP");
    hala_physics_fv__append_diagnostic(
        report->diagnostics,
        &report->diagnostic_count,
        report->passes
            ? "HALA_PHYSICS_FV_FOUNDATION_FREEZE_CONTRACT_READY"
            : "HALA_PHYSICS_FV_FOUNDATION_FREEZE_CONTRACT_BLOCKED");
    return report;
}

HALA_EXPORT const hala_physics_fv_foundation_packet_t* hala_physics_fv_foundation_packet(void)
{
    hala_physics_fv__tls_packet = hala_physics_fv__make_packet_template();
    hala_physics_fv__tls_packet.readiness = hala_physics_fv_foundation_readiness();
    return &hala_physics_fv__tls_packet;
}

HALA_EXPORT const hala_physics_fv_foundation_readiness_t* hala_physics_fv_foundation_readiness(void)
{
    hala_physics_fv__build_foundation_readiness(
        &hala_physics_fv__tls_readiness,
        hala_physics_fv__tls_blocking_items,
        sizeof(hala_physics_fv__tls_blocking_items) / sizeof(hala_physics_fv__tls_blocking_items[0]));
    return &hala_physics_fv__tls_readiness;
}

HALA_EXPORT const hala_physics_fv_foundation_commitment_ledger_t*
hala_physics_fv_foundation_commitment_ledger(void)
{
    return hala_physics_fv__build_foundation_commitment_ledger();
}

HALA_EXPORT size_t hala_physics_fv_commitment_promotion_path_count(void)
{
    return hala_physics_fv_foundation_commitment_ledger()->promotion_path_count;
}

HALA_EXPORT const hala_physics_fv_capability_promotion_path_t* hala_physics_fv_commitment_promotion_path_at(
    size_t index)
{
    const hala_physics_fv_foundation_commitment_ledger_t* ledger =
        hala_physics_fv_foundation_commitment_ledger();
    if (index >= ledger->promotion_path_count) {
        return NULL;
    }
    return &ledger->promotion_paths[index];
}

HALA_EXPORT const hala_physics_fv_capability_promotion_path_t* hala_physics_fv_commitment_promotion_path_find(
    const char* capability_id)
{
    const hala_physics_fv_foundation_commitment_ledger_t* ledger =
        hala_physics_fv_foundation_commitment_ledger();
    return (const hala_physics_fv_capability_promotion_path_t*)hala_physics_fv__find_record_by_id(
        ledger->promotion_paths,
        ledger->promotion_path_count,
        sizeof(ledger->promotion_paths[0]),
        offsetof(hala_physics_fv_capability_promotion_path_t, capability_id),
        capability_id);
}

HALA_EXPORT size_t hala_physics_fv_commitment_diagnostic_count(void)
{
    return hala_physics_fv_foundation_commitment_ledger()->diagnostic_count;
}

HALA_EXPORT const hala_physics_fv_commitment_diagnostic_t* hala_physics_fv_commitment_diagnostic_at(
    size_t index)
{
    const hala_physics_fv_foundation_commitment_ledger_t* ledger =
        hala_physics_fv_foundation_commitment_ledger();
    if (index >= ledger->diagnostic_count) {
        return NULL;
    }
    return &ledger->diagnostics[index];
}

HALA_EXPORT const hala_physics_fv_commitment_diagnostic_t* hala_physics_fv_commitment_diagnostic_find(
    const char* code,
    const char* capability_id)
{
    const hala_physics_fv_foundation_commitment_ledger_t* ledger =
        hala_physics_fv_foundation_commitment_ledger();
    size_t i;
    if (code == NULL || code[0] == '\0') {
        return NULL;
    }
    for (i = 0u; i < ledger->diagnostic_count; ++i) {
        const hala_physics_fv_commitment_diagnostic_t* diagnostic = &ledger->diagnostics[i];
        size_t j;
        if (strcmp(diagnostic->code, code) != 0) {
            continue;
        }
        if (capability_id == NULL) {
            return diagnostic;
        }
        for (j = 0u; j < diagnostic->context_entry_count; ++j) {
            const hala_physics_fv_commitment_context_entry_t* entry =
                &diagnostic->context_entries[j];
            if (strcmp(entry->key, "capability_id") == 0 &&
                strcmp(entry->value, capability_id) == 0) {
                return diagnostic;
            }
        }
    }
    return NULL;
}

HALA_EXPORT const hala_physics_fv_shared_foundation_alignment_t* hala_physics_fv_shared_foundation_alignment(void)
{
    return &HALA_PHYSICS_FV_SHARED_FOUNDATION_ALIGNMENT;
}

HALA_EXPORT const hala_physics_fv_acceptance_thresholds_t* hala_physics_fv_acceptance_thresholds(void)
{
    return &HALA_PHYSICS_FV_ACCEPTANCE_THRESHOLDS;
}

HALA_EXPORT size_t hala_physics_fv_capability_contract_count(void)
{
    return sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS) / sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0]);
}

HALA_EXPORT const hala_physics_fv_capability_contract_t* hala_physics_fv_capability_contract_at(size_t index)
{
    if (index >= hala_physics_fv_capability_contract_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[index];
}

HALA_EXPORT const hala_physics_fv_capability_contract_t* hala_physics_fv_capability_contract_find(
    const char* capability_id)
{
    return (const hala_physics_fv_capability_contract_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_CAPABILITY_CONTRACTS,
        hala_physics_fv_capability_contract_count(),
        sizeof(HALA_PHYSICS_FV_CAPABILITY_CONTRACTS[0]),
        offsetof(hala_physics_fv_capability_contract_t, capability_id),
        capability_id);
}

HALA_EXPORT size_t hala_physics_fv_formal_object_count(void)
{
    return sizeof(HALA_PHYSICS_FV_FORMAL_OBJECTS) / sizeof(HALA_PHYSICS_FV_FORMAL_OBJECTS[0]);
}

HALA_EXPORT const hala_physics_fv_formal_object_t* hala_physics_fv_formal_object_at(size_t index)
{
    if (index >= hala_physics_fv_formal_object_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_FORMAL_OBJECTS[index];
}

HALA_EXPORT const hala_physics_fv_formal_object_t* hala_physics_fv_formal_object_find(const char* object_id)
{
    return (const hala_physics_fv_formal_object_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_FORMAL_OBJECTS,
        hala_physics_fv_formal_object_count(),
        sizeof(HALA_PHYSICS_FV_FORMAL_OBJECTS[0]),
        offsetof(hala_physics_fv_formal_object_t, object_id),
        object_id);
}

HALA_EXPORT const hala_physics_fv_formal_object_t* hala_physics_fv_formal_object_find_by_asset_path(
    const char* asset_path)
{
    return (const hala_physics_fv_formal_object_t*)hala_physics_fv__find_record_by_asset_path(
        HALA_PHYSICS_FV_FORMAL_OBJECTS,
        hala_physics_fv_formal_object_count(),
        sizeof(HALA_PHYSICS_FV_FORMAL_OBJECTS[0]),
        offsetof(hala_physics_fv_formal_object_t, asset_path),
        asset_path);
}

HALA_EXPORT size_t hala_physics_fv_object_semantic_contract_count(void)
{
    return sizeof(HALA_PHYSICS_FV_OBJECT_SEMANTICS) / sizeof(HALA_PHYSICS_FV_OBJECT_SEMANTICS[0]);
}

HALA_EXPORT const hala_physics_fv_object_semantic_contract_t* hala_physics_fv_object_semantic_contract_at(size_t index)
{
    if (index >= hala_physics_fv_object_semantic_contract_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_OBJECT_SEMANTICS[index];
}

HALA_EXPORT const hala_physics_fv_object_semantic_contract_t* hala_physics_fv_object_semantic_contract_find(
    const char* object_id)
{
    return (const hala_physics_fv_object_semantic_contract_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_OBJECT_SEMANTICS,
        hala_physics_fv_object_semantic_contract_count(),
        sizeof(HALA_PHYSICS_FV_OBJECT_SEMANTICS[0]),
        offsetof(hala_physics_fv_object_semantic_contract_t, object_id),
        object_id);
}

HALA_EXPORT size_t hala_physics_fv_workflow_count(void)
{
    return sizeof(HALA_PHYSICS_FV_WORKFLOWS) / sizeof(HALA_PHYSICS_FV_WORKFLOWS[0]);
}

HALA_EXPORT const hala_physics_fv_workflow_contract_t* hala_physics_fv_workflow_at(size_t index)
{
    if (index >= hala_physics_fv_workflow_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_WORKFLOWS[index];
}

HALA_EXPORT const hala_physics_fv_workflow_contract_t* hala_physics_fv_workflow_find(const char* workflow_id)
{
    return (const hala_physics_fv_workflow_contract_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_WORKFLOWS,
        hala_physics_fv_workflow_count(),
        sizeof(HALA_PHYSICS_FV_WORKFLOWS[0]),
        offsetof(hala_physics_fv_workflow_contract_t, workflow_id),
        workflow_id);
}

HALA_EXPORT size_t hala_physics_fv_acceptance_gate_count(void)
{
    return sizeof(HALA_PHYSICS_FV_ACCEPTANCE_GATES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_GATES[0]);
}

HALA_EXPORT const hala_physics_fv_acceptance_gate_t* hala_physics_fv_acceptance_gate_at(size_t index)
{
    if (index >= hala_physics_fv_acceptance_gate_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_ACCEPTANCE_GATES[index];
}

HALA_EXPORT const hala_physics_fv_acceptance_gate_t* hala_physics_fv_acceptance_gate_find(const char* gate_id)
{
    return (const hala_physics_fv_acceptance_gate_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_ACCEPTANCE_GATES,
        hala_physics_fv_acceptance_gate_count(),
        sizeof(HALA_PHYSICS_FV_ACCEPTANCE_GATES[0]),
        offsetof(hala_physics_fv_acceptance_gate_t, gate_id),
        gate_id);
}

HALA_EXPORT size_t hala_physics_fv_template_asset_count(void)
{
    return sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS) / sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0]);
}

HALA_EXPORT const hala_physics_fv_template_asset_t* hala_physics_fv_template_asset_at(size_t index)
{
    if (index >= hala_physics_fv_template_asset_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_TEMPLATE_ASSETS[index];
}

HALA_EXPORT const hala_physics_fv_template_asset_t* hala_physics_fv_template_asset_find(const char* template_id)
{
    return (const hala_physics_fv_template_asset_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_TEMPLATE_ASSETS,
        hala_physics_fv_template_asset_count(),
        sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0]),
        offsetof(hala_physics_fv_template_asset_t, template_id),
        template_id);
}

HALA_EXPORT const hala_physics_fv_template_asset_t* hala_physics_fv_template_asset_find_by_asset_path(
    const char* asset_path)
{
    return (const hala_physics_fv_template_asset_t*)hala_physics_fv__find_record_by_asset_path(
        HALA_PHYSICS_FV_TEMPLATE_ASSETS,
        hala_physics_fv_template_asset_count(),
        sizeof(HALA_PHYSICS_FV_TEMPLATE_ASSETS[0]),
        offsetof(hala_physics_fv_template_asset_t, asset_path),
        asset_path);
}

HALA_EXPORT size_t hala_physics_fv_stage_deliverable_count(void)
{
    return sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES) / sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0]);
}

HALA_EXPORT const hala_physics_fv_stage_deliverable_t* hala_physics_fv_stage_deliverable_at(size_t index)
{
    if (index >= hala_physics_fv_stage_deliverable_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_STAGE_DELIVERABLES[index];
}

HALA_EXPORT const hala_physics_fv_stage_deliverable_t* hala_physics_fv_stage_deliverable_find(
    const char* deliverable_id)
{
    return (const hala_physics_fv_stage_deliverable_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_STAGE_DELIVERABLES,
        hala_physics_fv_stage_deliverable_count(),
        sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0]),
        offsetof(hala_physics_fv_stage_deliverable_t, deliverable_id),
        deliverable_id);
}

HALA_EXPORT const hala_physics_fv_stage_deliverable_t* hala_physics_fv_stage_deliverable_find_by_asset_path(
    const char* asset_path)
{
    return (const hala_physics_fv_stage_deliverable_t*)hala_physics_fv__find_record_by_asset_path(
        HALA_PHYSICS_FV_STAGE_DELIVERABLES,
        hala_physics_fv_stage_deliverable_count(),
        sizeof(HALA_PHYSICS_FV_STAGE_DELIVERABLES[0]),
        offsetof(hala_physics_fv_stage_deliverable_t, asset_path),
        asset_path);
}

HALA_EXPORT size_t hala_physics_fv_external_bridge_count(void)
{
    return sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES) / sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[0]);
}

HALA_EXPORT const hala_physics_fv_external_bridge_t* hala_physics_fv_external_bridge_at(size_t index)
{
    if (index >= hala_physics_fv_external_bridge_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_EXTERNAL_BRIDGES[index];
}

HALA_EXPORT const hala_physics_fv_external_bridge_t* hala_physics_fv_external_bridge_find(const char* bridge_id)
{
    return (const hala_physics_fv_external_bridge_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_EXTERNAL_BRIDGES,
        hala_physics_fv_external_bridge_count(),
        sizeof(HALA_PHYSICS_FV_EXTERNAL_BRIDGES[0]),
        offsetof(hala_physics_fv_external_bridge_t, bridge_id),
        bridge_id);
}

HALA_EXPORT size_t hala_physics_fv_relationship_contract_count(void)
{
    return sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS) / sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[0]);
}

HALA_EXPORT const hala_physics_fv_relationship_contract_t* hala_physics_fv_relationship_contract_at(size_t index)
{
    if (index >= hala_physics_fv_relationship_contract_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[index];
}

HALA_EXPORT const hala_physics_fv_relationship_contract_t* hala_physics_fv_relationship_contract_find(
    const char* relation_id)
{
    return (const hala_physics_fv_relationship_contract_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS,
        hala_physics_fv_relationship_contract_count(),
        sizeof(HALA_PHYSICS_FV_RELATIONSHIP_CONTRACTS[0]),
        offsetof(hala_physics_fv_relationship_contract_t, relation_id),
        relation_id);
}

HALA_EXPORT size_t hala_physics_fv_shared_recovery_point_count(void)
{
    return sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS) / sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[0]);
}

HALA_EXPORT const hala_physics_fv_shared_recovery_point_t* hala_physics_fv_shared_recovery_point_at(size_t index)
{
    if (index >= hala_physics_fv_shared_recovery_point_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[index];
}

HALA_EXPORT const hala_physics_fv_shared_recovery_point_t* hala_physics_fv_shared_recovery_point_find(
    const char* recovery_id)
{
    return (const hala_physics_fv_shared_recovery_point_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS,
        hala_physics_fv_shared_recovery_point_count(),
        sizeof(HALA_PHYSICS_FV_SHARED_RECOVERY_POINTS[0]),
        offsetof(hala_physics_fv_shared_recovery_point_t, recovery_id),
        recovery_id);
}

HALA_EXPORT size_t hala_physics_fv_promotion_rule_count(void)
{
    return sizeof(HALA_PHYSICS_FV_PROMOTION_RULES) / sizeof(HALA_PHYSICS_FV_PROMOTION_RULES[0]);
}

HALA_EXPORT const hala_physics_fv_promotion_rule_t* hala_physics_fv_promotion_rule_at(size_t index)
{
    if (index >= hala_physics_fv_promotion_rule_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_PROMOTION_RULES[index];
}

HALA_EXPORT const hala_physics_fv_promotion_rule_t* hala_physics_fv_promotion_rule_find(const char* rule_id)
{
    return (const hala_physics_fv_promotion_rule_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_PROMOTION_RULES,
        hala_physics_fv_promotion_rule_count(),
        sizeof(HALA_PHYSICS_FV_PROMOTION_RULES[0]),
        offsetof(hala_physics_fv_promotion_rule_t, rule_id),
        rule_id);
}

HALA_EXPORT size_t hala_physics_fv_workspace_route_contract_count(void)
{
    return sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS) / sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[0]);
}

HALA_EXPORT const hala_physics_fv_workspace_route_contract_t* hala_physics_fv_workspace_route_contract_at(size_t index)
{
    if (index >= hala_physics_fv_workspace_route_contract_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[index];
}

HALA_EXPORT const hala_physics_fv_workspace_route_contract_t* hala_physics_fv_workspace_route_contract_find(
    const char* route_id)
{
    return (const hala_physics_fv_workspace_route_contract_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS,
        hala_physics_fv_workspace_route_contract_count(),
        sizeof(HALA_PHYSICS_FV_WORKSPACE_ROUTE_CONTRACTS[0]),
        offsetof(hala_physics_fv_workspace_route_contract_t, route_id),
        route_id);
}

HALA_EXPORT size_t hala_physics_fv_bridge_policy_count(void)
{
    return sizeof(HALA_PHYSICS_FV_BRIDGE_POLICIES) / sizeof(HALA_PHYSICS_FV_BRIDGE_POLICIES[0]);
}

HALA_EXPORT const hala_physics_fv_bridge_policy_t* hala_physics_fv_bridge_policy_at(size_t index)
{
    if (index >= hala_physics_fv_bridge_policy_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_BRIDGE_POLICIES[index];
}

HALA_EXPORT const hala_physics_fv_bridge_policy_t* hala_physics_fv_bridge_policy_find(const char* bridge_id)
{
    const char* canonical_bridge_id = hala_physics_fv__canonical_bridge_policy_id(bridge_id);
    return (const hala_physics_fv_bridge_policy_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_BRIDGE_POLICIES,
        hala_physics_fv_bridge_policy_count(),
        sizeof(HALA_PHYSICS_FV_BRIDGE_POLICIES[0]),
        offsetof(hala_physics_fv_bridge_policy_t, bridge_id),
        canonical_bridge_id);
}

HALA_EXPORT size_t hala_physics_fv_acceptance_case_count(void)
{
    return sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES) / sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES[0]);
}

HALA_EXPORT const hala_physics_fv_acceptance_case_t* hala_physics_fv_acceptance_case_at(size_t index)
{
    if (index >= hala_physics_fv_acceptance_case_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_ACCEPTANCE_CASES[index];
}

HALA_EXPORT const hala_physics_fv_acceptance_case_t* hala_physics_fv_acceptance_case_find(const char* case_id)
{
    return (const hala_physics_fv_acceptance_case_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_ACCEPTANCE_CASES,
        hala_physics_fv_acceptance_case_count(),
        sizeof(HALA_PHYSICS_FV_ACCEPTANCE_CASES[0]),
        offsetof(hala_physics_fv_acceptance_case_t, case_id),
        case_id);
}

HALA_EXPORT const hala_physics_fv_face_update_baseline_t* hala_physics_fv_face_update_baseline(void)
{
    return &HALA_PHYSICS_FV_FACE_UPDATE_BASELINE;
}

HALA_EXPORT size_t hala_physics_fv_face_update_baseline_metric_count(void)
{
    return sizeof(HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS) /
           sizeof(HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS[0]);
}

HALA_EXPORT const hala_physics_fv_performance_metric_t* hala_physics_fv_face_update_baseline_metric_at(
    size_t index)
{
    if (index >= hala_physics_fv_face_update_baseline_metric_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS[index];
}

HALA_EXPORT const hala_physics_fv_performance_metric_t* hala_physics_fv_face_update_baseline_metric_find(
    const char* metric_id)
{
    return (const hala_physics_fv_performance_metric_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS,
        hala_physics_fv_face_update_baseline_metric_count(),
        sizeof(HALA_PHYSICS_FV_FACE_UPDATE_BASELINE_METRICS[0]),
        offsetof(hala_physics_fv_performance_metric_t, metric_id),
        metric_id);
}

HALA_EXPORT const hala_physics_fv_hardware_promotion_evaluation_t* hala_physics_fv_hardware_promotion_evaluation(
    void)
{
    return &HALA_PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION;
}

HALA_EXPORT size_t hala_physics_fv_hardware_promotion_candidate_count(void)
{
    return sizeof(HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES) /
           sizeof(HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES[0]);
}

HALA_EXPORT const hala_physics_fv_hardware_promotion_candidate_t* hala_physics_fv_hardware_promotion_candidate_at(
    size_t index)
{
    if (index >= hala_physics_fv_hardware_promotion_candidate_count()) {
        return NULL;
    }
    return &HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES[index];
}

HALA_EXPORT const hala_physics_fv_hardware_promotion_candidate_t* hala_physics_fv_hardware_promotion_candidate_find(
    const char* lane)
{
    return (const hala_physics_fv_hardware_promotion_candidate_t*)hala_physics_fv__find_record_by_id(
        HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES,
        hala_physics_fv_hardware_promotion_candidate_count(),
        sizeof(HALA_PHYSICS_FV_HARDWARE_PROMOTION_CANDIDATES[0]),
        offsetof(hala_physics_fv_hardware_promotion_candidate_t, lane),
        lane);
}

HALA_EXPORT hala_status_t hala_physics_fv_run_acceptance_case(
    size_t index,
    hala_physics_fv_interpretation_report_t* out_report)
{
    hala_status_t status;
    hala_physics_fv_control_volume_t control_volume;
    hala_physics_fv_flux_table_t flux_table;
    hala_physics_fv_discretization_record_t record;
    const hala_physics_fv_acceptance_case_t* acceptance_case = hala_physics_fv_acceptance_case_at(index);
    if (acceptance_case == NULL || out_report == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    memset(&control_volume, 0, sizeof(control_volume));
    memset(&flux_table, 0, sizeof(flux_table));
    memset(&record, 0, sizeof(record));

    status = hala_physics_fv_control_volume_init(
        &control_volume,
        acceptance_case->case_id,
        acceptance_case->case_id,
        acceptance_case->model,
        acceptance_case->cell_centers,
        acceptance_case->cell_widths,
        acceptance_case->cell_count,
        acceptance_case->left_boundary,
        acceptance_case->right_boundary);
    if (status == HALA_OK) {
        status = hala_physics_fv_flux_table_build(
            &flux_table,
            &control_volume,
            acceptance_case->initial_field,
            acceptance_case->face_velocity,
            acceptance_case->face_diffusivity);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_discretization_record_build(
            &record,
            &control_volume,
            &flux_table,
            acceptance_case->initial_field,
            acceptance_case->source_term,
            acceptance_case->dt);
    }
    if (status == HALA_OK) {
        status = hala_physics_fv_interpretation_report_build(
            out_report,
            &control_volume,
            &flux_table,
            &record,
            (acceptance_case->workflow_lane_count > 0u) ? acceptance_case->workflow_lanes[0] : "solver_strategy_and_turbulence_configuration",
            acceptance_case->expected_minimum,
            acceptance_case->expected_maximum,
            acceptance_case->expected_max_balance_error,
            acceptance_case->expected_max_overshoot,
            (double)acceptance_case->face_count);
    }
    hala_physics_fv_discretization_record_reset(&record);
    hala_physics_fv_flux_table_reset(&flux_table);
    hala_physics_fv_control_volume_reset(&control_volume);
    return status;
}

HALA_EXPORT hala_status_t hala_physics_fv_run_acceptance_case_by_id(
    const char* case_id,
    hala_physics_fv_interpretation_report_t* out_report)
{
    const hala_physics_fv_acceptance_case_t* acceptance_case;
    size_t i;
    if (case_id == NULL || out_report == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    acceptance_case = hala_physics_fv_acceptance_case_find(case_id);
    if (acceptance_case == NULL) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0u; i < hala_physics_fv_acceptance_case_count(); ++i) {
        if (hala_physics_fv_acceptance_case_at(i) == acceptance_case) {
            return hala_physics_fv_run_acceptance_case(i, out_report);
        }
    }
    return HALA_ERR_INVALID_ARG;
}
