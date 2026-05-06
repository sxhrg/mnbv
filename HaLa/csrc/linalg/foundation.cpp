#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_linalg_foundation.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <mutex>
#include <string>

typedef struct hala_linalg_metric_tracker {
    double delta_sum;
    double reference_sum;
    double max_abs_delta;
} hala_linalg_metric_tracker_t;

typedef struct hala_linalg_complex_value {
    double real;
    double imag;
} hala_linalg_complex_value_t;

static const char* HALA_LINALG_DENSE_TASK_SHEET_JSONL_ASSET =
    "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl";
static const char* HALA_LINALG_DENSE_FOUNDATION_PACKET_JSON_ASSET =
    "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json";
static const char* HALA_LINALG_DENSE_ACCEPTANCE_REPORT_JSON_ASSET =
    "rsrc/hala-linalg/assets/dense_linalg_acceptance_report.json";
static const char* HALA_LINALG_DENSE_FOUNDATION_READINESS_JSON_ASSET =
    "rsrc/hala-linalg/assets/dense_linalg_foundation_readiness.json";
static const char* HALA_LINALG_DENSE_WORKSPACE_ENTRY_JSON_ASSET =
    "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json";
static const char* HALA_LINALG_DENSE_ASSET_FOUNDATION_PACKET = "foundation_packet";
static const char* HALA_LINALG_DENSE_ASSET_TASK_SHEET = "task_sheet";
static const char* HALA_LINALG_DENSE_ASSET_ACCEPTANCE_REPORT = "acceptance_report";
static const char* HALA_LINALG_DENSE_ASSET_FOUNDATION_READINESS = "foundation_readiness";
static const char* HALA_LINALG_DENSE_ASSET_WORKSPACE_ENTRY = "workspace_entry";

typedef struct hala_linalg_frozen_asset_descriptor {
    const char* asset_name;
    const char* asset_path;
} hala_linalg_frozen_asset_descriptor_t;

static const hala_linalg_frozen_asset_descriptor_t HALA_LINALG_FROZEN_ASSET_DESCRIPTORS[] = {
    {
        HALA_LINALG_DENSE_ASSET_FOUNDATION_PACKET,
        HALA_LINALG_DENSE_FOUNDATION_PACKET_JSON_ASSET,
    },
    {
        HALA_LINALG_DENSE_ASSET_TASK_SHEET,
        HALA_LINALG_DENSE_TASK_SHEET_JSONL_ASSET,
    },
    {
        HALA_LINALG_DENSE_ASSET_ACCEPTANCE_REPORT,
        HALA_LINALG_DENSE_ACCEPTANCE_REPORT_JSON_ASSET,
    },
    {
        HALA_LINALG_DENSE_ASSET_FOUNDATION_READINESS,
        HALA_LINALG_DENSE_FOUNDATION_READINESS_JSON_ASSET,
    },
    {
        HALA_LINALG_DENSE_ASSET_WORKSPACE_ENTRY,
        HALA_LINALG_DENSE_WORKSPACE_ENTRY_JSON_ASSET,
    },
};

static int64_t hala_linalg_min_i64(int64_t left, int64_t right) {
    return left < right ? left : right;
}

static uint64_t hala_linalg_max_u64(uint64_t left, uint64_t right) {
    return left > right ? left : right;
}

static void hala_linalg_copy_tag(char* dst, const char* src) {
    if (!dst) {
        return;
    }
    memset(dst, 0, HALA_LINALG_FOUNDATION_TAG_CAPACITY);
    if (!src) {
        return;
    }
    strncpy(dst, src, HALA_LINALG_FOUNDATION_TAG_CAPACITY - 1);
}

static void hala_linalg_metric_tracker_init(hala_linalg_metric_tracker_t* tracker) {
    if (!tracker) {
        return;
    }
    tracker->delta_sum = 0.0;
    tracker->reference_sum = 0.0;
    tracker->max_abs_delta = 0.0;
}

static void hala_linalg_metric_tracker_accumulate(
    hala_linalg_metric_tracker_t* tracker,
    double actual,
    double reference)
{
    if (!tracker) {
        return;
    }
    {
        const double delta = actual - reference;
        const double abs_delta = fabs(delta);
        tracker->delta_sum += delta * delta;
        tracker->reference_sum += reference * reference;
        if (abs_delta > tracker->max_abs_delta) {
            tracker->max_abs_delta = abs_delta;
        }
    }
}

static double hala_linalg_complex_norm_sq(hala_linalg_complex_value_t value) {
    return value.real * value.real + value.imag * value.imag;
}

static double hala_linalg_complex_abs(hala_linalg_complex_value_t value) {
    return hypot(value.real, value.imag);
}

static hala_linalg_complex_value_t hala_linalg_complex_sub(
    hala_linalg_complex_value_t left,
    hala_linalg_complex_value_t right)
{
    hala_linalg_complex_value_t result;
    result.real = left.real - right.real;
    result.imag = left.imag - right.imag;
    return result;
}

static hala_linalg_complex_value_t hala_linalg_complex_mul(
    hala_linalg_complex_value_t left,
    hala_linalg_complex_value_t right)
{
    hala_linalg_complex_value_t result;
    result.real = left.real * right.real - left.imag * right.imag;
    result.imag = left.real * right.imag + left.imag * right.real;
    return result;
}

static hala_linalg_complex_value_t hala_linalg_complex_conj(hala_linalg_complex_value_t value) {
    hala_linalg_complex_value_t result;
    result.real = value.real;
    result.imag = -value.imag;
    return result;
}

static void hala_linalg_metric_tracker_accumulate_complex(
    hala_linalg_metric_tracker_t* tracker,
    hala_linalg_complex_value_t actual,
    hala_linalg_complex_value_t reference)
{
    const hala_linalg_complex_value_t delta = hala_linalg_complex_sub(actual, reference);
    const double abs_delta = hala_linalg_complex_abs(delta);

    if (!tracker) {
        return;
    }
    tracker->delta_sum += hala_linalg_complex_norm_sq(delta);
    tracker->reference_sum += hala_linalg_complex_norm_sq(reference);
    if (abs_delta > tracker->max_abs_delta) {
        tracker->max_abs_delta = abs_delta;
    }
}

static double hala_linalg_metric_tracker_relative(const hala_linalg_metric_tracker_t* tracker) {
    if (!tracker) {
        return INFINITY;
    }
    if (tracker->reference_sum <= 0.0) {
        return sqrt(tracker->delta_sum);
    }
    return sqrt(tracker->delta_sum / tracker->reference_sum);
}

static bool hala_linalg_same_shape(const hala_array_t* left, const hala_array_t* right) {
    int32_t axis;
    if (!left || !right || left->ndim != right->ndim || left->size != right->size) {
        return false;
    }
    for (axis = 0; axis < left->ndim; ++axis) {
        if (left->shape[axis] != right->shape[axis]) {
            return false;
        }
    }
    return true;
}

static bool hala_linalg_is_supported_real_dtype(hala_dtype_t dtype) {
    switch (dtype) {
        case HALA_F32:
        case HALA_F64:
        case HALA_I32:
        case HALA_I64:
        case HALA_U8:
        case HALA_BOOL:
            return true;
        default:
            return false;
    }
}

static bool hala_linalg_is_supported_numeric_dtype(hala_dtype_t dtype) {
    switch (dtype) {
        case HALA_F32:
        case HALA_F64:
        case HALA_C64:
        case HALA_C128:
        case HALA_I32:
        case HALA_I64:
        case HALA_U8:
        case HALA_BOOL:
            return true;
        default:
            return false;
    }
}

static hala_linalg_complex_value_t hala_linalg_array_value_complex(
    const hala_array_t* value,
    int64_t flat_index)
{
    hala_linalg_complex_value_t result;
    uint8_t* ptr;

    result.real = 0.0;
    result.imag = 0.0;
    if (!value || flat_index < 0 || flat_index >= value->size) {
        return result;
    }

    if (hala_array_is_contiguous(value)) {
        ptr = (uint8_t*)value->data + flat_index * hala_dtype_size(value->dtype);
    } else {
        int64_t indices[HALA_MAX_NDIM] = {0};
        int64_t remainder = flat_index;
        int32_t axis;
        for (axis = value->ndim - 1; axis >= 0; --axis) {
            indices[axis] = remainder % value->shape[axis];
            remainder /= value->shape[axis];
        }
        ptr = (uint8_t*)hala_array_ptr_at(value, indices);
    }

    switch (value->dtype) {
        case HALA_F32:
            result.real = (double)*(float*)ptr;
            break;
        case HALA_F64:
            result.real = *(double*)ptr;
            break;
        case HALA_C64:
            result.real = (double)((hala_complex64_t*)ptr)->real;
            result.imag = (double)((hala_complex64_t*)ptr)->imag;
            break;
        case HALA_C128:
            result.real = ((hala_complex128_t*)ptr)->real;
            result.imag = ((hala_complex128_t*)ptr)->imag;
            break;
        case HALA_I32:
            result.real = (double)*(int32_t*)ptr;
            break;
        case HALA_I64:
            result.real = (double)*(int64_t*)ptr;
            break;
        case HALA_U8:
            result.real = (double)*(uint8_t*)ptr;
            break;
        case HALA_BOOL:
            result.real = (double)*(uint8_t*)ptr;
            break;
        default:
            break;
    }
    return result;
}

static bool hala_linalg_has_nonfinite_values(const hala_array_t* value) {
    int64_t index;
    if (!value || !hala_linalg_is_supported_numeric_dtype(value->dtype)) {
        return false;
    }
    for (index = 0; index < value->size; ++index) {
        const hala_linalg_complex_value_t sample = hala_linalg_array_value_complex(value, index);
        if (!isfinite(sample.real) || !isfinite(sample.imag)) {
            return true;
        }
    }
    return false;
}

static int64_t hala_linalg_matrix_rows(const hala_array_t* value) {
    if (!value || value->ndim < 2) {
        return 0;
    }
    return value->shape[value->ndim - 2];
}

static int64_t hala_linalg_matrix_cols(const hala_array_t* value) {
    if (!value || value->ndim < 2) {
        return 0;
    }
    return value->shape[value->ndim - 1];
}

static int64_t hala_linalg_matrix_flat_index(
    int64_t row,
    int64_t col,
    int64_t cols)
{
    return row * cols + col;
}

static double hala_linalg_matrix_value(const hala_array_t* value, int64_t row, int64_t col) {
    const int64_t cols = hala_linalg_matrix_cols(value);
    return hala_array_get_f64(value, hala_linalg_matrix_flat_index(row, col, cols));
}

static hala_linalg_complex_value_t hala_linalg_matrix_value_complex(
    const hala_array_t* value,
    int64_t row,
    int64_t col)
{
    const int64_t cols = hala_linalg_matrix_cols(value);
    return hala_linalg_array_value_complex(value, hala_linalg_matrix_flat_index(row, col, cols));
}

static int64_t hala_linalg_rhs_columns(const hala_array_t* value) {
    if (!value) {
        return 0;
    }
    if (value->ndim == 1) {
        return value->size > 0 ? 1 : 0;
    }
    if (value->ndim >= 2) {
        return value->shape[value->ndim - 1];
    }
    return 0;
}

static int64_t hala_linalg_rhs_rows(const hala_array_t* value) {
    if (!value) {
        return 0;
    }
    if (value->ndim == 1) {
        return value->size;
    }
    if (value->ndim >= 2) {
        return value->shape[value->ndim - 2];
    }
    return 0;
}

static double hala_linalg_rhs_value(const hala_array_t* value, int64_t row, int64_t col) {
    if (!value) {
        return 0.0;
    }
    if (value->ndim == 1) {
        return hala_array_get_f64(value, row);
    }
    return hala_array_get_f64(value, hala_linalg_matrix_flat_index(row, col, hala_linalg_rhs_columns(value)));
}

static hala_array_t* hala_linalg_matrix_sample_view(const hala_array_t* value) {
    hala_array_t* view;
    if (!value || value->ndim < 2) {
        return NULL;
    }
    if (value->ndim == 2) {
        hala_array_incref((hala_array_t*)value);
        return (hala_array_t*)value;
    }

    view = hala_array_view((hala_array_t*)value);
    if (!view) {
        return NULL;
    }

    view->ndim = 2;
    view->shape[0] = value->shape[value->ndim - 2];
    view->shape[1] = value->shape[value->ndim - 1];
    view->strides[0] = value->strides[value->ndim - 2];
    view->strides[1] = value->strides[value->ndim - 1];
    view->size = view->shape[0] * view->shape[1];
    return view;
}

static void hala_linalg_layout_descriptor_reset(hala_linalg_layout_descriptor_t* out) {
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out));
    hala_linalg_copy_tag(out->version_tag, "dense-layout-descriptor.v1");
}

static void hala_linalg_matrix_property_archive_reset(hala_linalg_matrix_property_archive_t* out) {
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out));
    hala_linalg_copy_tag(out->version_tag, "dense-matrix-property-archive.v1");
    hala_linalg_layout_descriptor_reset(&out->layout);
}

static void hala_linalg_workspace_budget_table_reset(hala_linalg_workspace_budget_table_t* out) {
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out));
    hala_linalg_copy_tag(out->version_tag, "dense-workspace-budget-table.v1");
}

static void hala_linalg_result_validation_report_reset(
    hala_linalg_result_validation_report_t* out,
    int32_t operation,
    int32_t validation_mode)
{
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out));
    hala_linalg_copy_tag(out->version_tag, "dense-result-validation-report.v1");
    out->operation = operation;
    out->validation_mode = validation_mode;
}

static void hala_linalg_result_validation_report_fail_all(hala_linalg_result_validation_report_t* out) {
    if (!out) {
        return;
    }
    out->passed = 0;
    out->max_abs_diff = INFINITY;
    out->relative_diff = INFINITY;
    out->reconstruction_error = INFINITY;
    out->residual_norm = INFINITY;
    out->reference_error = INFINITY;
    out->eigen_residual = INFINITY;
    out->orthogonality_error = INFINITY;
    out->left_orthogonality_error = INFINITY;
    out->right_orthogonality_error = INFINITY;
    out->vector_orthogonality_error = INFINITY;
    out->triangular_error = INFINITY;
    out->lower_unit_diagonal_error = INFINITY;
    out->upper_triangle_error = INFINITY;
    out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_VALIDATION_FAILED;
}

static void hala_linalg_result_validation_report_set_passed(
    hala_linalg_result_validation_report_t* out,
    bool passed)
{
    if (!out) {
        return;
    }
    out->passed = passed ? 1 : 0;
    out->diagnostic_flags &= ~((uint32_t)HALA_LINALG_DIAGNOSTIC_VALIDATION_PASSED);
    out->diagnostic_flags &= ~((uint32_t)HALA_LINALG_DIAGNOSTIC_VALIDATION_FAILED);
    out->diagnostic_flags |= passed
        ? HALA_LINALG_DIAGNOSTIC_VALIDATION_PASSED
        : HALA_LINALG_DIAGNOSTIC_VALIDATION_FAILED;
}

static uint64_t hala_linalg_workspace_elements(
    int32_t operation,
    int64_t m,
    int64_t n,
    int64_t nrhs,
    int32_t strategy)
{
    const int64_t rhs_count = nrhs > 0 ? nrhs : 1;
    const int64_t k_value = hala_linalg_min_i64(m, n);
    int64_t base_elements = m * n;

    switch (operation) {
        case HALA_LINALG_BUDGET_LU:
            base_elements = m * n;
            break;
        case HALA_LINALG_BUDGET_QR:
            base_elements = m * n + k_value;
            break;
        case HALA_LINALG_BUDGET_CHOLESKY:
            base_elements = n * n;
            break;
        case HALA_LINALG_BUDGET_LDL_LOCAL:
            base_elements = n * n + n;
            break;
        case HALA_LINALG_BUDGET_SVD:
            base_elements = m * n + m * m + n * n;
            break;
        case HALA_LINALG_BUDGET_EIG:
            base_elements = 3 * n * n;
            break;
        case HALA_LINALG_BUDGET_SOLVE:
            base_elements = m * n + n * rhs_count;
            break;
        case HALA_LINALG_BUDGET_LSTSQ:
            base_elements = m * n + k_value + n * rhs_count;
            break;
        default:
            break;
    }

    if (strategy == HALA_LINALG_BUDGET_STRATEGY_OPTIMAL) {
        base_elements *= 2;
    }

    return base_elements > 0 ? (uint64_t)base_elements : 0u;
}

static uint64_t hala_linalg_result_storage_elements(
    int32_t operation,
    int64_t m,
    int64_t n,
    int64_t nrhs)
{
    const int64_t rhs_count = nrhs > 0 ? nrhs : 1;
    const int64_t k_value = hala_linalg_min_i64(m, n);
    int64_t result_elements = m * n;

    switch (operation) {
        case HALA_LINALG_BUDGET_LU:
            result_elements = m * n + m * n + m * m + k_value;
            break;
        case HALA_LINALG_BUDGET_QR:
            result_elements = m * m + m * n;
            break;
        case HALA_LINALG_BUDGET_CHOLESKY:
            result_elements = n * n;
            break;
        case HALA_LINALG_BUDGET_LDL_LOCAL:
            result_elements = n * n + n;
            break;
        case HALA_LINALG_BUDGET_SVD:
            result_elements = m * m + k_value + n * n;
            break;
        case HALA_LINALG_BUDGET_EIG:
            result_elements = 2 * n + n * n;
            break;
        case HALA_LINALG_BUDGET_SOLVE:
            result_elements = n * rhs_count;
            break;
        case HALA_LINALG_BUDGET_LSTSQ:
            result_elements = n * rhs_count + rhs_count + k_value;
            break;
        default:
            break;
    }

    return result_elements > 0 ? (uint64_t)result_elements : 0u;
}

static bool hala_linalg_check_square_matrix(
    const hala_array_t* value,
    uint32_t* diagnostic_flags)
{
    if (!value) {
        if (diagnostic_flags) {
            *diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        }
        return false;
    }
    if (value->ndim < 2) {
        if (diagnostic_flags) {
            *diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        }
        return false;
    }
    if (hala_linalg_matrix_rows(value) != hala_linalg_matrix_cols(value)) {
        if (diagnostic_flags) {
            *diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        }
        return false;
    }
    return true;
}

static double hala_linalg_default_relative_tolerance(void) {
    return 1e-8;
}

static double hala_linalg_default_structure_tolerance(void) {
    return 1e-10;
}

static double hala_linalg_condition_warning_threshold(void) {
    return 1e12;
}

static std::string hala_linalg_directory_name(const char* path) {
    std::string value(path ? path : "");
    const size_t slash = value.find_last_of("/\\");
    if (slash == std::string::npos) {
        return std::string();
    }
    return value.substr(0, slash);
}

static bool hala_linalg_read_text_file(const char* path, std::string* out) {
    FILE* handle;
    long size;
    size_t read_size;

    if (!path || !out) {
        return false;
    }

    handle = fopen(path, "rb");
    if (!handle) {
        return false;
    }
    if (fseek(handle, 0, SEEK_END) != 0) {
        fclose(handle);
        return false;
    }
    size = ftell(handle);
    if (size < 0) {
        fclose(handle);
        return false;
    }
    if (fseek(handle, 0, SEEK_SET) != 0) {
        fclose(handle);
        return false;
    }

    out->assign((size_t)size, '\0');
    read_size = size > 0 ? fread(&(*out)[0], 1u, (size_t)size, handle) : 0u;
    fclose(handle);
    if (read_size != (size_t)size) {
        out->clear();
        return false;
    }
    return true;
}

static bool hala_linalg_load_frozen_asset_text(const char* relative_path, std::string* out) {
    const std::string source_dir = hala_linalg_directory_name(__FILE__);
    const std::string relative = relative_path ? relative_path : "";
    const std::string candidates[] = {
        relative,
        std::string("../") + relative,
        source_dir.empty() ? relative : source_dir + "/../../" + relative,
    };
    size_t index;

    if (relative.empty() || !out) {
        return false;
    }

    for (index = 0; index < sizeof(candidates) / sizeof(candidates[0]); ++index) {
        if (hala_linalg_read_text_file(candidates[index].c_str(), out)) {
            return true;
        }
    }
    return false;
}

static const char* hala_linalg_cached_frozen_asset_text(
    const char* relative_path,
    std::once_flag* once,
    std::string* storage)
{
    if (!relative_path || !once || !storage) {
        return NULL;
    }

    std::call_once(*once, [relative_path, storage]() {
        if (!hala_linalg_load_frozen_asset_text(relative_path, storage)) {
            storage->clear();
        }
    });
    return storage->empty() ? NULL : storage->c_str();
}

static const hala_linalg_frozen_asset_descriptor_t* hala_linalg_find_frozen_asset_descriptor(
    const char* asset_name)
{
    size_t index;
    if (!asset_name) {
        return NULL;
    }
    for (index = 0; index < sizeof(HALA_LINALG_FROZEN_ASSET_DESCRIPTORS)
        / sizeof(HALA_LINALG_FROZEN_ASSET_DESCRIPTORS[0]); ++index) {
        if (strcmp(HALA_LINALG_FROZEN_ASSET_DESCRIPTORS[index].asset_name, asset_name) == 0) {
            return &HALA_LINALG_FROZEN_ASSET_DESCRIPTORS[index];
        }
    }
    return NULL;
}

extern "C" {
HALA_EXPORT const char* hala_linalg_foundation_version(void) {
    return "dense-linalg.foundation.v1";
}

HALA_EXPORT const char* hala_linalg_dense_task_sheet_jsonl(void) {
    static std::once_flag once;
    static std::string storage;
    return hala_linalg_cached_frozen_asset_text(
        HALA_LINALG_DENSE_TASK_SHEET_JSONL_ASSET,
        &once,
        &storage);
}

HALA_EXPORT const char* hala_linalg_dense_foundation_packet_json(void) {
    static std::once_flag once;
    static std::string storage;
    return hala_linalg_cached_frozen_asset_text(
        HALA_LINALG_DENSE_FOUNDATION_PACKET_JSON_ASSET,
        &once,
        &storage);
}

HALA_EXPORT const char* hala_linalg_dense_acceptance_report_json(void) {
    static std::once_flag once;
    static std::string storage;
    return hala_linalg_cached_frozen_asset_text(
        HALA_LINALG_DENSE_ACCEPTANCE_REPORT_JSON_ASSET,
        &once,
        &storage);
}

HALA_EXPORT const char* hala_linalg_dense_foundation_readiness_json(void) {
    static std::once_flag once;
    static std::string storage;
    return hala_linalg_cached_frozen_asset_text(
        HALA_LINALG_DENSE_FOUNDATION_READINESS_JSON_ASSET,
        &once,
        &storage);
}

HALA_EXPORT const char* hala_linalg_dense_workspace_entry_json(void) {
    static std::once_flag once;
    static std::string storage;
    return hala_linalg_cached_frozen_asset_text(
        HALA_LINALG_DENSE_WORKSPACE_ENTRY_JSON_ASSET,
        &once,
        &storage);
}

HALA_EXPORT int32_t hala_linalg_dense_asset_count(void) {
    return (int32_t)(sizeof(HALA_LINALG_FROZEN_ASSET_DESCRIPTORS)
        / sizeof(HALA_LINALG_FROZEN_ASSET_DESCRIPTORS[0]));
}

HALA_EXPORT const char* hala_linalg_dense_asset_name_at(int32_t index) {
    const size_t count = sizeof(HALA_LINALG_FROZEN_ASSET_DESCRIPTORS)
        / sizeof(HALA_LINALG_FROZEN_ASSET_DESCRIPTORS[0]);
    if (index < 0 || (size_t)index >= count) {
        return NULL;
    }
    return HALA_LINALG_FROZEN_ASSET_DESCRIPTORS[index].asset_name;
}

HALA_EXPORT const char* hala_linalg_dense_asset_path(const char* asset_name) {
    const hala_linalg_frozen_asset_descriptor_t* descriptor =
        hala_linalg_find_frozen_asset_descriptor(asset_name);
    return descriptor ? descriptor->asset_path : NULL;
}

HALA_EXPORT const char* hala_linalg_dense_asset_text(const char* asset_name) {
    if (!asset_name) {
        return NULL;
    }
    if (strcmp(asset_name, HALA_LINALG_DENSE_ASSET_FOUNDATION_PACKET) == 0) {
        return hala_linalg_dense_foundation_packet_json();
    }
    if (strcmp(asset_name, HALA_LINALG_DENSE_ASSET_TASK_SHEET) == 0) {
        return hala_linalg_dense_task_sheet_jsonl();
    }
    if (strcmp(asset_name, HALA_LINALG_DENSE_ASSET_ACCEPTANCE_REPORT) == 0) {
        return hala_linalg_dense_acceptance_report_json();
    }
    if (strcmp(asset_name, HALA_LINALG_DENSE_ASSET_FOUNDATION_READINESS) == 0) {
        return hala_linalg_dense_foundation_readiness_json();
    }
    if (strcmp(asset_name, HALA_LINALG_DENSE_ASSET_WORKSPACE_ENTRY) == 0) {
        return hala_linalg_dense_workspace_entry_json();
    }
    return NULL;
}

HALA_EXPORT const char* hala_linalg_budget_operation_name(int32_t operation) {
    switch (operation) {
        case HALA_LINALG_BUDGET_LU:
            return "lu";
        case HALA_LINALG_BUDGET_QR:
            return "qr";
        case HALA_LINALG_BUDGET_CHOLESKY:
            return "cholesky";
        case HALA_LINALG_BUDGET_LDL_LOCAL:
            return "ldl";
        case HALA_LINALG_BUDGET_SVD:
            return "svd";
        case HALA_LINALG_BUDGET_EIG:
            return "eig";
        case HALA_LINALG_BUDGET_SOLVE:
            return "solve";
        case HALA_LINALG_BUDGET_LSTSQ:
            return "lstsq";
        default:
            return "unknown";
    }
}

HALA_EXPORT const char* hala_linalg_layout_kind_name(int32_t layout_kind) {
    switch (layout_kind) {
        case HALA_LINALG_LAYOUT_ROW_MAJOR:
            return "row_major";
        case HALA_LINALG_LAYOUT_COLUMN_MAJOR:
            return "column_major";
        case HALA_LINALG_LAYOUT_STRIDED:
            return "strided";
        default:
            return "invalid";
    }
}

HALA_EXPORT const char* hala_linalg_validation_mode_name(int32_t validation_mode) {
    switch (validation_mode) {
        case HALA_LINALG_VALIDATION_RECONSTRUCTION:
            return "reconstruction";
        case HALA_LINALG_VALIDATION_DIRECT_REFERENCE:
            return "direct_reference";
        case HALA_LINALG_VALIDATION_RESIDUAL:
            return "residual";
        default:
            return "unknown";
    }
}

HALA_EXPORT const char* hala_linalg_diagnostic_flag_name(uint32_t diagnostic_flag) {
    switch (diagnostic_flag) {
        case HALA_LINALG_DIAGNOSTIC_EMPTY:
            return "empty_input";
        case HALA_LINALG_DIAGNOSTIC_NONFINITE:
            return "nonfinite_input";
        case HALA_LINALG_DIAGNOSTIC_BATCH_SAMPLE:
            return "batch_sample";
        case HALA_LINALG_DIAGNOSTIC_ILL_CONDITIONED:
            return "ill_conditioned";
        case HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH:
            return "dimension_mismatch";
        case HALA_LINALG_DIAGNOSTIC_UNSUPPORTED_DTYPE:
            return "unsupported_dtype";
        case HALA_LINALG_DIAGNOSTIC_VALIDATION_FAILED:
            return "validation_failed";
        case HALA_LINALG_DIAGNOSTIC_VALIDATION_PASSED:
            return "validation_passed";
        case HALA_LINALG_DIAGNOSTIC_RECOMMENDED_WORKSPACE:
            return "recommended_workspace";
        case HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT:
            return "non_matrix_input";
        case HALA_LINALG_DIAGNOSTIC_NULL_INPUT:
            return "null_input";
        default:
            return "none";
    }
}

HALA_EXPORT const char* hala_linalg_property_flag_name(uint64_t property_flag) {
    switch (property_flag) {
        case HALA_LINALG_PROPERTY_SQUARE:
            return "square";
        case HALA_LINALG_PROPERTY_TALL:
            return "tall";
        case HALA_LINALG_PROPERTY_WIDE:
            return "wide";
        case HALA_LINALG_PROPERTY_SYMMETRIC:
            return "symmetric";
        case HALA_LINALG_PROPERTY_HERMITIAN:
            return "hermitian";
        case HALA_LINALG_PROPERTY_UPPER_TRIANGULAR:
            return "upper_triangular";
        case HALA_LINALG_PROPERTY_LOWER_TRIANGULAR:
            return "lower_triangular";
        case HALA_LINALG_PROPERTY_DIAGONAL:
            return "diagonal";
        case HALA_LINALG_PROPERTY_ORTHOGONAL_OR_UNITARY:
            return "orthogonal_or_unitary";
        case HALA_LINALG_PROPERTY_POSITIVE_DEFINITE:
            return "positive_definite";
        case HALA_LINALG_PROPERTY_SINGULAR_OR_RANK_DEFICIENT:
            return "singular_or_rank_deficient";
        case HALA_LINALG_PROPERTY_ILL_CONDITIONED:
            return "ill_conditioned";
        case HALA_LINALG_PROPERTY_BATCHED:
            return "batched";
        default:
            return "none";
    }
}

HALA_EXPORT uint64_t hala_linalg_workspace_budget_bytes(
    int32_t operation,
    int64_t m,
    int64_t n,
    int64_t nrhs,
    int32_t strategy)
{
    if (m <= 0 || n <= 0) {
        return 0;
    }
    return hala_linalg_workspace_elements(operation, m, n, nrhs, strategy) * (uint64_t)sizeof(double);
}

HALA_EXPORT uint64_t hala_linalg_result_storage_bytes(
    int32_t operation,
    int64_t m,
    int64_t n,
    int64_t nrhs,
    uint64_t itemsize)
{
    const uint64_t unit_size = hala_linalg_max_u64(itemsize, 1u);
    if (m <= 0 || n <= 0) {
        return 0;
    }
    return hala_linalg_result_storage_elements(operation, m, n, nrhs) * unit_size;
}

HALA_EXPORT double hala_linalg_validation_max_abs_diff(
    const hala_array_t* left,
    const hala_array_t* right)
{
    int64_t index;
    double maximum;

    if (!hala_linalg_same_shape(left, right)) {
        return INFINITY;
    }

    maximum = 0.0;
    for (index = 0; index < left->size; ++index) {
        if (!hala_linalg_is_supported_numeric_dtype(left->dtype)
            || !hala_linalg_is_supported_numeric_dtype(right->dtype)) {
            return INFINITY;
        }
        {
            const hala_linalg_complex_value_t delta = hala_linalg_complex_sub(
                hala_linalg_array_value_complex(left, index),
                hala_linalg_array_value_complex(right, index));
            const double delta_abs = hala_linalg_complex_abs(delta);
            if (delta_abs > maximum) {
                maximum = delta_abs;
            }
        }
    }
    return maximum;
}

HALA_EXPORT double hala_linalg_validation_relative_diff(
    const hala_array_t* left,
    const hala_array_t* right)
{
    hala_linalg_metric_tracker_t tracker;
    int64_t index;

    if (!hala_linalg_same_shape(left, right)) {
        return INFINITY;
    }

    hala_linalg_metric_tracker_init(&tracker);
    for (index = 0; index < left->size; ++index) {
        if (!hala_linalg_is_supported_numeric_dtype(left->dtype)
            || !hala_linalg_is_supported_numeric_dtype(right->dtype)) {
            return INFINITY;
        }
        hala_linalg_metric_tracker_accumulate_complex(
            &tracker,
            hala_linalg_array_value_complex(left, index),
            hala_linalg_array_value_complex(right, index));
    }
    return hala_linalg_metric_tracker_relative(&tracker);
}

HALA_EXPORT hala_status_t hala_linalg_layout_descriptor_init(
    const hala_array_t* value,
    hala_linalg_layout_descriptor_t* out)
{
    int32_t batch_axis;
    int64_t row_stride_elements;
    int64_t column_stride_elements;
    uint64_t itemsize;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_layout_descriptor_reset(out);

    if (!value) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        return HALA_ERR_NULL_PTR;
    }
    if (value->ndim < 2) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        return HALA_ERR_INVALID_ARG;
    }

    itemsize = (uint64_t)hala_dtype_size(value->dtype);
    out->ndim = value->ndim;
    out->batch_ndim = value->ndim > 2 ? value->ndim - 2 : 0;
    for (batch_axis = 0; batch_axis < out->batch_ndim; ++batch_axis) {
        out->batch_shape[batch_axis] = value->shape[batch_axis];
    }
    out->rows = hala_linalg_matrix_rows(value);
    out->cols = hala_linalg_matrix_cols(value);
    out->size = value->size;
    out->dtype = value->dtype;
    out->device_kind = 0;
    out->device_id = 0;
    out->array_flags = value->flags;
    row_stride_elements =
        (int64_t)(llabs(value->strides[value->ndim - 2]) / (int64_t)hala_linalg_max_u64(itemsize, 1u));
    column_stride_elements =
        (int64_t)(llabs(value->strides[value->ndim - 1]) / (int64_t)hala_linalg_max_u64(itemsize, 1u));
    out->element_stride_bytes = (uint64_t)llabs(value->strides[value->ndim - 1]);
    out->row_stride_bytes = (uint64_t)llabs(value->strides[value->ndim - 2]);
    out->column_stride_bytes = out->element_stride_bytes;
    out->nbytes = (uint64_t)hala_array_nbytes(value);
    out->transpose_ready = (hala_array_is_contiguous(value) || hala_array_is_f_contiguous(value)) ? 1 : 0;
    out->layout_kind = hala_array_is_contiguous(value)
        ? HALA_LINALG_LAYOUT_ROW_MAJOR
        : (hala_array_is_f_contiguous(value) ? HALA_LINALG_LAYOUT_COLUMN_MAJOR : HALA_LINALG_LAYOUT_STRIDED);
    out->leading_dimension = out->layout_kind == HALA_LINALG_LAYOUT_COLUMN_MAJOR
        ? column_stride_elements
        : (out->layout_kind == HALA_LINALG_LAYOUT_ROW_MAJOR
            ? row_stride_elements
            : (row_stride_elements > column_stride_elements
                ? row_stride_elements
                : column_stride_elements));

    if (value->size == 0) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_EMPTY;
    }
    if (value->ndim > 2) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_BATCH_SAMPLE;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_matrix_property_archive_init(
    const hala_array_t* value,
    double tol,
    hala_linalg_matrix_property_archive_t* out)
{
    hala_array_t* sample;
    hala_array_t* cholesky_factor;
    int64_t row;
    int64_t col;
    int64_t rows;
    int64_t cols;
    int64_t diagonal_count;
    bool square;
    double strict_lower;
    double strict_upper;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_matrix_property_archive_reset(out);

    if (!value) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        return HALA_ERR_NULL_PTR;
    }
    if (value->ndim < 2) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        return HALA_ERR_INVALID_ARG;
    }

    hala_linalg_layout_descriptor_init(value, &out->layout);
    out->diagnostic_flags |= out->layout.diagnostic_flags;

    if (!hala_linalg_is_supported_real_dtype(value->dtype)) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_UNSUPPORTED_DTYPE;
        return HALA_ERR_DTYPE;
    }

    sample = hala_linalg_matrix_sample_view(value);
    if (!sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        return HALA_ERR_NULL_PTR;
    }

    rows = hala_linalg_matrix_rows(sample);
    cols = hala_linalg_matrix_cols(sample);
    diagonal_count = hala_linalg_min_i64(rows, cols);
    square = rows == cols;
    strict_lower = 0.0;
    strict_upper = 0.0;

    if (tol <= 0.0) {
        tol = 1e-12;
    }

    out->property_flags |= value->ndim > 2 ? HALA_LINALG_PROPERTY_BATCHED : 0ull;
    if (square) {
        out->property_flags |= HALA_LINALG_PROPERTY_SQUARE;
    } else if (rows > cols) {
        out->property_flags |= HALA_LINALG_PROPERTY_TALL;
    } else {
        out->property_flags |= HALA_LINALG_PROPERTY_WIDE;
    }

    if (value->size == 0) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_EMPTY;
    }
    if (hala_linalg_has_nonfinite_values(sample)) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NONFINITE;
    }

    out->diagonal_min_abs = diagonal_count > 0 ? INFINITY : 0.0;
    out->diagonal_max_abs = 0.0;
    out->lower_bandwidth = 0;
    out->upper_bandwidth = 0;
    out->frobenius_norm = 0.0;
    out->one_norm = 0.0;
    out->infinity_norm = 0.0;

    {
        hala_linalg_metric_tracker_t symmetry_tracker;
        hala_linalg_metric_tracker_t orthogonality_tracker;

        hala_linalg_metric_tracker_init(&symmetry_tracker);
        hala_linalg_metric_tracker_init(&orthogonality_tracker);

        for (row = 0; row < rows; ++row) {
            double row_abs_sum = 0.0;
            for (col = 0; col < cols; ++col) {
                const double value_ij = hala_linalg_matrix_value(sample, row, col);
                const double abs_value = fabs(value_ij);
                row_abs_sum += abs_value;
                if (abs_value > tol) {
                    const int32_t lower_delta = (int32_t)(row - col);
                    const int32_t upper_delta = (int32_t)(col - row);
                    if (lower_delta > out->lower_bandwidth) {
                        out->lower_bandwidth = lower_delta;
                    }
                    if (upper_delta > out->upper_bandwidth) {
                        out->upper_bandwidth = upper_delta;
                    }
                }
                out->frobenius_norm += value_ij * value_ij;
                if (square) {
                    hala_linalg_metric_tracker_accumulate(
                        &symmetry_tracker,
                        value_ij,
                        hala_linalg_matrix_value(sample, col, row));
                }
                if (row > col && abs_value > strict_lower) {
                    strict_lower = abs_value;
                }
                if (col > row && abs_value > strict_upper) {
                    strict_upper = abs_value;
                }
            }
            if (row_abs_sum > out->infinity_norm) {
                out->infinity_norm = row_abs_sum;
            }
        }

        for (col = 0; col < cols; ++col) {
            double col_abs_sum = 0.0;
            for (row = 0; row < rows; ++row) {
                col_abs_sum += fabs(hala_linalg_matrix_value(sample, row, col));
            }
            if (col_abs_sum > out->one_norm) {
                out->one_norm = col_abs_sum;
            }
        }

        out->frobenius_norm = sqrt(out->frobenius_norm);

        if (square) {
            out->symmetry_error = hala_linalg_metric_tracker_relative(&symmetry_tracker);
            out->hermitian_error = out->symmetry_error;
            if (out->symmetry_error <= tol) {
                out->property_flags |= HALA_LINALG_PROPERTY_SYMMETRIC;
                out->property_flags |= HALA_LINALG_PROPERTY_HERMITIAN;
            }

            for (row = 0; row < diagonal_count; ++row) {
                const double diagonal_abs = fabs(hala_linalg_matrix_value(sample, row, row));
                if (diagonal_abs < out->diagonal_min_abs) {
                    out->diagonal_min_abs = diagonal_abs;
                }
                if (diagonal_abs > out->diagonal_max_abs) {
                    out->diagonal_max_abs = diagonal_abs;
                }
            }
            if (strict_lower <= tol) {
                out->property_flags |= HALA_LINALG_PROPERTY_UPPER_TRIANGULAR;
            }
            if (strict_upper <= tol) {
                out->property_flags |= HALA_LINALG_PROPERTY_LOWER_TRIANGULAR;
            }
            if (strict_lower <= tol && strict_upper <= tol) {
                out->property_flags |= HALA_LINALG_PROPERTY_DIAGONAL;
            }

            for (row = 0; row < cols; ++row) {
                for (col = 0; col < cols; ++col) {
                    double gram = 0.0;
                    const double identity = row == col ? 1.0 : 0.0;
                    int64_t inner;
                    for (inner = 0; inner < rows; ++inner) {
                        gram += hala_linalg_matrix_value(sample, inner, row)
                            * hala_linalg_matrix_value(sample, inner, col);
                    }
                    hala_linalg_metric_tracker_accumulate(&orthogonality_tracker, gram, identity);
                }
            }
            out->orthogonality_error = hala_linalg_metric_tracker_relative(&orthogonality_tracker);
            if (out->orthogonality_error <= tol) {
                out->property_flags |= HALA_LINALG_PROPERTY_ORTHOGONAL_OR_UNITARY;
            }
        } else {
            out->symmetry_error = INFINITY;
            out->hermitian_error = INFINITY;
            out->orthogonality_error = INFINITY;
        }
    }

    out->numerical_rank = hala_rank(sample, tol);
    out->condition_estimate = hala_cond(sample);
    if (out->numerical_rank < hala_linalg_min_i64(rows, cols)) {
        out->property_flags |= HALA_LINALG_PROPERTY_SINGULAR_OR_RANK_DEFICIENT;
    }
    if (!isfinite(out->condition_estimate) || out->condition_estimate > hala_linalg_condition_warning_threshold()) {
        out->property_flags |= HALA_LINALG_PROPERTY_ILL_CONDITIONED;
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_ILL_CONDITIONED;
    }

    cholesky_factor = square ? hala_cholesky(sample) : NULL;
    if (cholesky_factor) {
        out->property_flags |= HALA_LINALG_PROPERTY_POSITIVE_DEFINITE;
        hala_array_decref(cholesky_factor);
    }

    if (out->diagonal_min_abs == INFINITY) {
        out->diagonal_min_abs = 0.0;
    }

    hala_array_decref(sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_workspace_budget_table_init(
    int32_t operation,
    const hala_array_t* matrix,
    const hala_array_t* rhs,
    int32_t strategy,
    hala_linalg_workspace_budget_table_t* out)
{
    int64_t rows;
    int64_t cols;
    int64_t nrhs;
    uint64_t itemsize;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_workspace_budget_table_reset(out);

    if (!matrix) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        return HALA_ERR_NULL_PTR;
    }
    if (matrix->ndim < 2) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        return HALA_ERR_INVALID_ARG;
    }

    rows = hala_linalg_matrix_rows(matrix);
    cols = hala_linalg_matrix_cols(matrix);
    nrhs = rhs ? hala_linalg_rhs_columns(rhs) : 0;
    itemsize = hala_linalg_max_u64((uint64_t)hala_dtype_size(matrix->dtype), 1u);

    out->operation = operation;
    out->strategy = strategy;
    out->rows = rows;
    out->cols = cols;
    out->nrhs = nrhs;
    out->input_matrix_bytes = (uint64_t)(rows * cols) * itemsize;
    out->rhs_bytes = rhs ? (uint64_t)hala_array_nbytes(rhs) : 0u;
    out->result_storage_bytes = hala_linalg_result_storage_bytes(operation, rows, cols, nrhs, itemsize);
    out->minimal_workspace_bytes = hala_linalg_workspace_budget_bytes(
        operation,
        rows,
        cols,
        nrhs,
        HALA_LINALG_BUDGET_STRATEGY_MINIMAL);
    out->recommended_workspace_bytes = hala_linalg_workspace_budget_bytes(
        operation,
        rows,
        cols,
        nrhs,
        strategy);
    out->peak_workspace_bytes = out->input_matrix_bytes
        + out->rhs_bytes
        + out->result_storage_bytes
        + out->recommended_workspace_bytes;
    out->reusable_workspace_bytes = out->recommended_workspace_bytes;

    if (matrix->size == 0) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_EMPTY;
    }
    if (matrix->ndim > 2) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_BATCH_SAMPLE;
    }
    if (out->recommended_workspace_bytes > out->minimal_workspace_bytes) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_RECOMMENDED_WORKSPACE;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_reference_init(
    int32_t operation,
    const hala_array_t* actual,
    const hala_array_t* reference,
    hala_linalg_result_validation_report_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, operation, HALA_LINALG_VALIDATION_DIRECT_REFERENCE);
    if (!actual || !reference) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }
    if (!hala_linalg_same_shape(actual, reference)) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_SHAPE;
    }

    out->input_rows = hala_linalg_matrix_rows(reference);
    out->input_cols = hala_linalg_matrix_cols(reference);
    out->max_abs_diff = hala_linalg_validation_max_abs_diff(actual, reference);
    out->relative_diff = hala_linalg_validation_relative_diff(actual, reference);
    out->reference_error = out->relative_diff;
    hala_linalg_result_validation_report_set_passed(
        out,
        out->relative_diff <= hala_linalg_default_relative_tolerance()
            && out->max_abs_diff <= hala_linalg_default_structure_tolerance());
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_lu_init(
    const hala_array_t* input,
    const hala_array_t* permutation,
    const hala_array_t* lower,
    const hala_array_t* upper,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t tracker;
    hala_array_t* input_sample;
    hala_array_t* permutation_sample;
    hala_array_t* lower_sample;
    hala_array_t* upper_sample;
    int64_t n;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, HALA_LINALG_BUDGET_LU, HALA_LINALG_VALIDATION_RECONSTRUCTION);
    if (!input || !permutation || !lower || !upper) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    permutation_sample = hala_linalg_matrix_sample_view(permutation);
    lower_sample = hala_linalg_matrix_sample_view(lower);
    upper_sample = hala_linalg_matrix_sample_view(upper);
    if (!input_sample || !permutation_sample || !lower_sample || !upper_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        if (input_sample) hala_array_decref(input_sample);
        if (permutation_sample) hala_array_decref(permutation_sample);
        if (lower_sample) hala_array_decref(lower_sample);
        if (upper_sample) hala_array_decref(upper_sample);
        return HALA_ERR_INVALID_ARG;
    }

    n = hala_linalg_matrix_rows(input_sample);
    out->input_rows = n;
    out->input_cols = hala_linalg_matrix_cols(input_sample);
    if (!hala_linalg_check_square_matrix(input_sample, &out->diagnostic_flags)
        || hala_linalg_matrix_rows(permutation_sample) != n
        || hala_linalg_matrix_cols(permutation_sample) != n
        || hala_linalg_matrix_rows(lower_sample) != n
        || hala_linalg_matrix_cols(lower_sample) != n
        || hala_linalg_matrix_rows(upper_sample) != n
        || hala_linalg_matrix_cols(upper_sample) != n) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        hala_array_decref(permutation_sample);
        hala_array_decref(lower_sample);
        hala_array_decref(upper_sample);
        return HALA_ERR_SHAPE;
    }

    hala_linalg_metric_tracker_init(&tracker);
    out->lower_unit_diagonal_error = 0.0;
    out->upper_triangle_error = 0.0;
    for (row = 0; row < n; ++row) {
        const double diagonal_error = fabs(hala_linalg_matrix_value(lower_sample, row, row) - 1.0);
        if (diagonal_error > out->lower_unit_diagonal_error) {
            out->lower_unit_diagonal_error = diagonal_error;
        }
        for (col = 0; col < n; ++col) {
            double left_value = 0.0;
            double right_value = 0.0;
            int64_t inner;
            for (inner = 0; inner < n; ++inner) {
                left_value += hala_linalg_matrix_value(permutation_sample, row, inner)
                    * hala_linalg_matrix_value(input_sample, inner, col);
                right_value += hala_linalg_matrix_value(lower_sample, row, inner)
                    * hala_linalg_matrix_value(upper_sample, inner, col);
            }
            hala_linalg_metric_tracker_accumulate(&tracker, right_value, left_value);
            if (row > col) {
                const double triangle_error = fabs(hala_linalg_matrix_value(upper_sample, row, col));
                if (triangle_error > out->upper_triangle_error) {
                    out->upper_triangle_error = triangle_error;
                }
            }
        }
    }

    out->max_abs_diff = tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&tracker);
    out->reconstruction_error = out->relative_diff;
    hala_linalg_result_validation_report_set_passed(
        out,
        out->reconstruction_error <= hala_linalg_default_relative_tolerance()
            && out->lower_unit_diagonal_error <= hala_linalg_default_structure_tolerance()
            && out->upper_triangle_error <= hala_linalg_default_structure_tolerance());

    hala_array_decref(input_sample);
    hala_array_decref(permutation_sample);
    hala_array_decref(lower_sample);
    hala_array_decref(upper_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_qr_init(
    const hala_array_t* input,
    const hala_array_t* q,
    const hala_array_t* r,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t reconstruction_tracker;
    hala_linalg_metric_tracker_t orthogonality_tracker;
    hala_array_t* input_sample;
    hala_array_t* q_sample;
    hala_array_t* r_sample;
    int64_t rows;
    int64_t cols;
    int64_t q_cols;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, HALA_LINALG_BUDGET_QR, HALA_LINALG_VALIDATION_RECONSTRUCTION);
    if (!input || !q || !r) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    q_sample = hala_linalg_matrix_sample_view(q);
    r_sample = hala_linalg_matrix_sample_view(r);
    if (!input_sample || !q_sample || !r_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        if (input_sample) hala_array_decref(input_sample);
        if (q_sample) hala_array_decref(q_sample);
        if (r_sample) hala_array_decref(r_sample);
        return HALA_ERR_INVALID_ARG;
    }

    rows = hala_linalg_matrix_rows(input_sample);
    cols = hala_linalg_matrix_cols(input_sample);
    q_cols = hala_linalg_matrix_cols(q_sample);
    out->input_rows = rows;
    out->input_cols = cols;

    if (hala_linalg_matrix_rows(q_sample) != rows
        || hala_linalg_matrix_rows(r_sample) != q_cols
        || hala_linalg_matrix_cols(r_sample) != cols) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        hala_array_decref(q_sample);
        hala_array_decref(r_sample);
        return HALA_ERR_SHAPE;
    }

    hala_linalg_metric_tracker_init(&reconstruction_tracker);
    hala_linalg_metric_tracker_init(&orthogonality_tracker);
    for (row = 0; row < rows; ++row) {
        for (col = 0; col < cols; ++col) {
            double reconstructed = 0.0;
            int64_t inner;
            for (inner = 0; inner < q_cols; ++inner) {
                reconstructed += hala_linalg_matrix_value(q_sample, row, inner)
                    * hala_linalg_matrix_value(r_sample, inner, col);
            }
            hala_linalg_metric_tracker_accumulate(
                &reconstruction_tracker,
                reconstructed,
                hala_linalg_matrix_value(input_sample, row, col));
        }
    }
    for (row = 0; row < q_cols; ++row) {
        for (col = 0; col < q_cols; ++col) {
            double gram = 0.0;
            const double identity = row == col ? 1.0 : 0.0;
            int64_t inner;
            for (inner = 0; inner < rows; ++inner) {
                gram += hala_linalg_matrix_value(q_sample, inner, row)
                    * hala_linalg_matrix_value(q_sample, inner, col);
            }
            hala_linalg_metric_tracker_accumulate(&orthogonality_tracker, gram, identity);
        }
    }

    out->max_abs_diff = reconstruction_tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&reconstruction_tracker);
    out->reconstruction_error = out->relative_diff;
    out->orthogonality_error = hala_linalg_metric_tracker_relative(&orthogonality_tracker);
    hala_linalg_result_validation_report_set_passed(
        out,
        out->reconstruction_error <= hala_linalg_default_relative_tolerance()
            && out->orthogonality_error <= hala_linalg_default_relative_tolerance());

    hala_array_decref(input_sample);
    hala_array_decref(q_sample);
    hala_array_decref(r_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_cholesky_init(
    const hala_array_t* input,
    const hala_array_t* factor,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t tracker;
    hala_array_t* input_sample;
    hala_array_t* factor_sample;
    int64_t n;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, HALA_LINALG_BUDGET_CHOLESKY, HALA_LINALG_VALIDATION_RECONSTRUCTION);
    if (!input || !factor) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    factor_sample = hala_linalg_matrix_sample_view(factor);
    if (!input_sample || !factor_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        if (input_sample) hala_array_decref(input_sample);
        if (factor_sample) hala_array_decref(factor_sample);
        return HALA_ERR_INVALID_ARG;
    }

    n = hala_linalg_matrix_rows(input_sample);
    out->input_rows = n;
    out->input_cols = hala_linalg_matrix_cols(input_sample);
    if (!hala_linalg_check_square_matrix(input_sample, &out->diagnostic_flags)
        || hala_linalg_matrix_rows(factor_sample) != n
        || hala_linalg_matrix_cols(factor_sample) != n) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        hala_array_decref(factor_sample);
        return HALA_ERR_SHAPE;
    }

    hala_linalg_metric_tracker_init(&tracker);
    out->triangular_error = 0.0;
    for (row = 0; row < n; ++row) {
        for (col = 0; col < n; ++col) {
            double reconstructed = 0.0;
            int64_t inner;
            for (inner = 0; inner < n; ++inner) {
                reconstructed += hala_linalg_matrix_value(factor_sample, row, inner)
                    * hala_linalg_matrix_value(factor_sample, col, inner);
            }
            hala_linalg_metric_tracker_accumulate(
                &tracker,
                reconstructed,
                hala_linalg_matrix_value(input_sample, row, col));
            if (col > row) {
                const double triangle_error = fabs(hala_linalg_matrix_value(factor_sample, row, col));
                if (triangle_error > out->triangular_error) {
                    out->triangular_error = triangle_error;
                }
            }
        }
    }

    out->max_abs_diff = tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&tracker);
    out->reconstruction_error = out->relative_diff;
    hala_linalg_result_validation_report_set_passed(
        out,
        out->reconstruction_error <= hala_linalg_default_relative_tolerance()
            && out->triangular_error <= hala_linalg_default_structure_tolerance());

    hala_array_decref(input_sample);
    hala_array_decref(factor_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_ldl_init(
    const hala_array_t* input,
    const hala_array_t* lower,
    const hala_array_t* diagonal,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t tracker;
    hala_array_t* input_sample;
    hala_array_t* lower_sample;
    int64_t n;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(
        out,
        HALA_LINALG_BUDGET_LDL_LOCAL,
        HALA_LINALG_VALIDATION_RECONSTRUCTION);
    if (!input || !lower || !diagonal) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    lower_sample = hala_linalg_matrix_sample_view(lower);
    if (!input_sample || !lower_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        if (input_sample) hala_array_decref(input_sample);
        if (lower_sample) hala_array_decref(lower_sample);
        return HALA_ERR_INVALID_ARG;
    }

    n = hala_linalg_matrix_rows(input_sample);
    out->input_rows = n;
    out->input_cols = hala_linalg_matrix_cols(input_sample);
    if (!hala_linalg_check_square_matrix(input_sample, &out->diagnostic_flags)
        || hala_linalg_matrix_rows(lower_sample) != n
        || hala_linalg_matrix_cols(lower_sample) != n
        || ((diagonal->ndim == 1 && diagonal->size != n)
            || (diagonal->ndim == 2
                && (hala_linalg_matrix_rows(diagonal) != n
                    || hala_linalg_matrix_cols(diagonal) != n))
            || (diagonal->ndim != 1 && diagonal->ndim != 2))) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        hala_array_decref(lower_sample);
        return HALA_ERR_SHAPE;
    }

    hala_linalg_metric_tracker_init(&tracker);
    out->lower_unit_diagonal_error = 0.0;
    out->triangular_error = 0.0;
    for (row = 0; row < n; ++row) {
        const double diagonal_error = fabs(hala_linalg_matrix_value(lower_sample, row, row) - 1.0);
        if (diagonal_error > out->lower_unit_diagonal_error) {
            out->lower_unit_diagonal_error = diagonal_error;
        }
        for (col = 0; col < n; ++col) {
            double reconstructed = 0.0;
            int64_t inner;
            for (inner = 0; inner < n; ++inner) {
                const double diagonal_value = diagonal->ndim == 1
                    ? hala_array_get_f64(diagonal, inner)
                    : hala_linalg_matrix_value(diagonal, inner, inner);
                reconstructed += hala_linalg_matrix_value(lower_sample, row, inner)
                    * diagonal_value
                    * hala_linalg_matrix_value(lower_sample, col, inner);
            }
            hala_linalg_metric_tracker_accumulate(
                &tracker,
                reconstructed,
                hala_linalg_matrix_value(input_sample, row, col));
            if (col > row) {
                const double triangle_error = fabs(hala_linalg_matrix_value(lower_sample, row, col));
                if (triangle_error > out->triangular_error) {
                    out->triangular_error = triangle_error;
                }
            }
        }
    }

    out->max_abs_diff = tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&tracker);
    out->reconstruction_error = out->relative_diff;
    hala_linalg_result_validation_report_set_passed(
        out,
        out->reconstruction_error <= hala_linalg_default_relative_tolerance()
            && out->lower_unit_diagonal_error <= hala_linalg_default_structure_tolerance()
            && out->triangular_error <= hala_linalg_default_structure_tolerance());

    hala_array_decref(input_sample);
    hala_array_decref(lower_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_svd_init(
    const hala_array_t* input,
    const hala_array_t* u,
    const hala_array_t* s,
    const hala_array_t* vt,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t reconstruction_tracker;
    hala_linalg_metric_tracker_t left_tracker;
    hala_linalg_metric_tracker_t right_tracker;
    hala_array_t* input_sample;
    hala_array_t* u_sample;
    hala_array_t* vt_sample;
    int64_t rows;
    int64_t cols;
    int64_t k_value;
    int64_t left_cols;
    int64_t right_rows;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, HALA_LINALG_BUDGET_SVD, HALA_LINALG_VALIDATION_RECONSTRUCTION);
    if (!input || !u || !s || !vt) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    u_sample = hala_linalg_matrix_sample_view(u);
    vt_sample = hala_linalg_matrix_sample_view(vt);
    if (!input_sample || !u_sample || !vt_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        if (input_sample) hala_array_decref(input_sample);
        if (u_sample) hala_array_decref(u_sample);
        if (vt_sample) hala_array_decref(vt_sample);
        return HALA_ERR_INVALID_ARG;
    }

    rows = hala_linalg_matrix_rows(input_sample);
    cols = hala_linalg_matrix_cols(input_sample);
    left_cols = hala_linalg_matrix_cols(u_sample);
    right_rows = hala_linalg_matrix_rows(vt_sample);
    k_value = s->ndim == 1 ? s->size : hala_linalg_min_i64(hala_linalg_matrix_rows(s), hala_linalg_matrix_cols(s));
    out->input_rows = rows;
    out->input_cols = cols;

    if (hala_linalg_matrix_rows(u_sample) != rows
        || hala_linalg_matrix_cols(vt_sample) != cols
        || left_cols < k_value
        || right_rows < k_value) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        hala_array_decref(u_sample);
        hala_array_decref(vt_sample);
        return HALA_ERR_SHAPE;
    }

    hala_linalg_metric_tracker_init(&reconstruction_tracker);
    hala_linalg_metric_tracker_init(&left_tracker);
    hala_linalg_metric_tracker_init(&right_tracker);
    for (row = 0; row < rows; ++row) {
        for (col = 0; col < cols; ++col) {
            double reconstructed = 0.0;
            int64_t inner;
            for (inner = 0; inner < k_value; ++inner) {
                const double singular_value = s->ndim == 1
                    ? hala_array_get_f64(s, inner)
                    : hala_linalg_matrix_value(s, inner, inner);
                reconstructed += hala_linalg_matrix_value(u_sample, row, inner)
                    * singular_value
                    * hala_linalg_matrix_value(vt_sample, inner, col);
            }
            hala_linalg_metric_tracker_accumulate(
                &reconstruction_tracker,
                reconstructed,
                hala_linalg_matrix_value(input_sample, row, col));
        }
    }
    for (row = 0; row < left_cols; ++row) {
        for (col = 0; col < left_cols; ++col) {
            double gram = 0.0;
            const double identity = row == col ? 1.0 : 0.0;
            int64_t inner;
            for (inner = 0; inner < rows; ++inner) {
                gram += hala_linalg_matrix_value(u_sample, inner, row)
                    * hala_linalg_matrix_value(u_sample, inner, col);
            }
            hala_linalg_metric_tracker_accumulate(&left_tracker, gram, identity);
        }
    }
    for (row = 0; row < right_rows; ++row) {
        for (col = 0; col < right_rows; ++col) {
            double gram = 0.0;
            const double identity = row == col ? 1.0 : 0.0;
            int64_t inner;
            for (inner = 0; inner < cols; ++inner) {
                gram += hala_linalg_matrix_value(vt_sample, row, inner)
                    * hala_linalg_matrix_value(vt_sample, col, inner);
            }
            hala_linalg_metric_tracker_accumulate(&right_tracker, gram, identity);
        }
    }

    out->max_abs_diff = reconstruction_tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&reconstruction_tracker);
    out->reconstruction_error = out->relative_diff;
    out->left_orthogonality_error = hala_linalg_metric_tracker_relative(&left_tracker);
    out->right_orthogonality_error = hala_linalg_metric_tracker_relative(&right_tracker);
    hala_linalg_result_validation_report_set_passed(
        out,
        out->reconstruction_error <= hala_linalg_default_relative_tolerance()
            && out->left_orthogonality_error <= hala_linalg_default_relative_tolerance()
            && out->right_orthogonality_error <= hala_linalg_default_relative_tolerance());

    hala_array_decref(input_sample);
    hala_array_decref(u_sample);
    hala_array_decref(vt_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_eig_init(
    const hala_array_t* input,
    const hala_array_t* values,
    const hala_array_t* vectors,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t tracker;
    hala_array_t* input_sample;
    hala_array_t* vectors_sample;
    int64_t n;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, HALA_LINALG_BUDGET_EIG, HALA_LINALG_VALIDATION_RESIDUAL);
    if (!input || !values || !vectors) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    vectors_sample = hala_linalg_matrix_sample_view(vectors);
    if (!input_sample || !vectors_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        if (input_sample) hala_array_decref(input_sample);
        if (vectors_sample) hala_array_decref(vectors_sample);
        return HALA_ERR_INVALID_ARG;
    }

    n = hala_linalg_matrix_rows(input_sample);
    out->input_rows = n;
    out->input_cols = hala_linalg_matrix_cols(input_sample);
    if (!hala_linalg_check_square_matrix(input_sample, &out->diagnostic_flags)
        || hala_linalg_matrix_rows(vectors_sample) != n
        || hala_linalg_matrix_cols(vectors_sample) != n
        || (values->ndim == 1 ? values->size != n : (hala_linalg_matrix_rows(values) != n || hala_linalg_matrix_cols(values) != n))) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        hala_array_decref(vectors_sample);
        return HALA_ERR_SHAPE;
    }
    if (!hala_linalg_is_supported_numeric_dtype(input_sample->dtype)
        || !hala_linalg_is_supported_numeric_dtype(values->dtype)
        || !hala_linalg_is_supported_numeric_dtype(vectors_sample->dtype)) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_UNSUPPORTED_DTYPE;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        hala_array_decref(vectors_sample);
        return HALA_ERR_DTYPE;
    }

    hala_linalg_metric_tracker_init(&tracker);
    for (row = 0; row < n; ++row) {
        for (col = 0; col < n; ++col) {
            hala_linalg_complex_value_t left_value;
            hala_linalg_complex_value_t right_value;
            int64_t inner;
            left_value.real = 0.0;
            left_value.imag = 0.0;
            for (inner = 0; inner < n; ++inner) {
                const hala_linalg_complex_value_t matrix_value = hala_linalg_matrix_value_complex(
                    input_sample,
                    row,
                    inner);
                const hala_linalg_complex_value_t vector_value = hala_linalg_matrix_value_complex(
                    vectors_sample,
                    inner,
                    col);
                const hala_linalg_complex_value_t product = hala_linalg_complex_mul(matrix_value, vector_value);
                left_value.real += product.real;
                left_value.imag += product.imag;
            }
            right_value = hala_linalg_complex_mul(
                hala_linalg_matrix_value_complex(vectors_sample, row, col),
                values->ndim == 1
                    ? hala_linalg_array_value_complex(values, col)
                    : hala_linalg_matrix_value_complex(values, col, col));
            hala_linalg_metric_tracker_accumulate_complex(&tracker, left_value, right_value);
        }
    }

    out->max_abs_diff = tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&tracker);
    out->eigen_residual = out->relative_diff;
    hala_linalg_result_validation_report_set_passed(
        out,
        out->eigen_residual <= hala_linalg_default_relative_tolerance());

    hala_array_decref(input_sample);
    hala_array_decref(vectors_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_eigh_init(
    const hala_array_t* input,
    const hala_array_t* values,
    const hala_array_t* vectors,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t tracker;
    hala_array_t* vectors_sample;
    hala_status_t status;
    int64_t n;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    status = hala_linalg_validation_report_eig_init(input, values, vectors, out);
    if (status != HALA_OK) {
        return status;
    }

    vectors_sample = hala_linalg_matrix_sample_view(vectors);
    if (!vectors_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_INVALID_ARG;
    }

    n = hala_linalg_matrix_cols(vectors_sample);
    hala_linalg_metric_tracker_init(&tracker);
    for (row = 0; row < n; ++row) {
        for (col = 0; col < n; ++col) {
            hala_linalg_complex_value_t gram;
            hala_linalg_complex_value_t identity;
            int64_t inner;
            gram.real = 0.0;
            gram.imag = 0.0;
            identity.real = row == col ? 1.0 : 0.0;
            identity.imag = 0.0;
            for (inner = 0; inner < hala_linalg_matrix_rows(vectors_sample); ++inner) {
                const hala_linalg_complex_value_t left_value = hala_linalg_complex_conj(
                    hala_linalg_matrix_value_complex(vectors_sample, inner, row));
                const hala_linalg_complex_value_t right_value = hala_linalg_matrix_value_complex(
                    vectors_sample,
                    inner,
                    col);
                const hala_linalg_complex_value_t product = hala_linalg_complex_mul(left_value, right_value);
                gram.real += product.real;
                gram.imag += product.imag;
            }
            hala_linalg_metric_tracker_accumulate_complex(&tracker, gram, identity);
        }
    }
    out->vector_orthogonality_error = hala_linalg_metric_tracker_relative(&tracker);
    hala_linalg_result_validation_report_set_passed(
        out,
        out->eigen_residual <= hala_linalg_default_relative_tolerance()
            && out->vector_orthogonality_error <= hala_linalg_default_relative_tolerance());

    hala_array_decref(vectors_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_solve_init(
    const hala_array_t* input,
    const hala_array_t* rhs,
    const hala_array_t* solution,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t tracker;
    hala_array_t* input_sample;
    int64_t n;
    int64_t nrhs;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, HALA_LINALG_BUDGET_SOLVE, HALA_LINALG_VALIDATION_RESIDUAL);
    if (!input || !rhs || !solution) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    if (!input_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_INVALID_ARG;
    }

    n = hala_linalg_matrix_rows(input_sample);
    nrhs = hala_linalg_rhs_columns(rhs);
    out->input_rows = n;
    out->input_cols = hala_linalg_matrix_cols(input_sample);
    out->rhs_cols = nrhs;

    if (!hala_linalg_check_square_matrix(input_sample, &out->diagnostic_flags)
        || hala_linalg_rhs_rows(rhs) != n
        || hala_linalg_rhs_rows(solution) != n
        || hala_linalg_rhs_columns(solution) != nrhs) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        return HALA_ERR_SHAPE;
    }

    hala_linalg_metric_tracker_init(&tracker);
    for (row = 0; row < n; ++row) {
        for (col = 0; col < nrhs; ++col) {
            double projected = 0.0;
            int64_t inner;
            for (inner = 0; inner < n; ++inner) {
                projected += hala_linalg_matrix_value(input_sample, row, inner)
                    * hala_linalg_rhs_value(solution, inner, col);
            }
            hala_linalg_metric_tracker_accumulate(
                &tracker,
                projected,
                hala_linalg_rhs_value(rhs, row, col));
        }
    }

    out->max_abs_diff = tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&tracker);
    out->residual_norm = out->relative_diff;
    hala_linalg_result_validation_report_set_passed(
        out,
        out->residual_norm <= hala_linalg_default_relative_tolerance());

    hala_array_decref(input_sample);
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_linalg_validation_report_lstsq_init(
    const hala_array_t* input,
    const hala_array_t* rhs,
    const hala_array_t* solution,
    hala_linalg_result_validation_report_t* out)
{
    hala_linalg_metric_tracker_t tracker;
    hala_array_t* input_sample;
    int64_t rows;
    int64_t cols;
    int64_t nrhs;
    int64_t row;
    int64_t col;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    hala_linalg_result_validation_report_reset(out, HALA_LINALG_BUDGET_LSTSQ, HALA_LINALG_VALIDATION_RESIDUAL);
    if (!input || !rhs || !solution) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NULL_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_NULL_PTR;
    }

    input_sample = hala_linalg_matrix_sample_view(input);
    if (!input_sample) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT;
        hala_linalg_result_validation_report_fail_all(out);
        return HALA_ERR_INVALID_ARG;
    }

    rows = hala_linalg_matrix_rows(input_sample);
    cols = hala_linalg_matrix_cols(input_sample);
    nrhs = hala_linalg_rhs_columns(rhs);
    out->input_rows = rows;
    out->input_cols = cols;
    out->rhs_cols = nrhs;

    if (rows <= 0 || cols <= 0
        || hala_linalg_rhs_rows(rhs) != rows
        || hala_linalg_rhs_rows(solution) != cols
        || hala_linalg_rhs_columns(solution) != nrhs) {
        out->diagnostic_flags |= HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH;
        hala_linalg_result_validation_report_fail_all(out);
        hala_array_decref(input_sample);
        return HALA_ERR_SHAPE;
    }

    hala_linalg_metric_tracker_init(&tracker);
    for (row = 0; row < rows; ++row) {
        for (col = 0; col < nrhs; ++col) {
            double projected = 0.0;
            int64_t inner;
            for (inner = 0; inner < cols; ++inner) {
                projected += hala_linalg_matrix_value(input_sample, row, inner)
                    * hala_linalg_rhs_value(solution, inner, col);
            }
            hala_linalg_metric_tracker_accumulate(
                &tracker,
                projected,
                hala_linalg_rhs_value(rhs, row, col));
        }
    }

    out->max_abs_diff = tracker.max_abs_delta;
    out->relative_diff = hala_linalg_metric_tracker_relative(&tracker);
    out->residual_norm = out->relative_diff;
    hala_linalg_result_validation_report_set_passed(
        out,
        out->residual_norm <= hala_linalg_default_relative_tolerance());

    hala_array_decref(input_sample);
    return HALA_OK;
}

} /* extern "C" */
