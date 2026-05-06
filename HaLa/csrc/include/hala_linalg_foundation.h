/**
 * hala_linalg_foundation.h - Dense linalg foundation helpers
 *
 * Stable dense-linalg diagnostics, workspace budgeting, and validation
 * contracts shared across the native ABI, Python bridge, and asset freeze.
 */
#ifndef HALA_LINALG_FOUNDATION_H
#define HALA_LINALG_FOUNDATION_H

#include "hala_linalg.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HALA_LINALG_FOUNDATION_TAG_CAPACITY 48

typedef enum hala_linalg_budget_operation_t {
    HALA_LINALG_BUDGET_LU = 0,
    HALA_LINALG_BUDGET_QR = 1,
    HALA_LINALG_BUDGET_CHOLESKY = 2,
    HALA_LINALG_BUDGET_SVD = 3,
    HALA_LINALG_BUDGET_EIG = 4,
    HALA_LINALG_BUDGET_SOLVE = 5,
    HALA_LINALG_BUDGET_LSTSQ = 6,
    HALA_LINALG_BUDGET_LDL_LOCAL = 7
} hala_linalg_budget_operation_t;

typedef enum hala_linalg_budget_strategy_t {
    HALA_LINALG_BUDGET_STRATEGY_AUTO = 0,
    HALA_LINALG_BUDGET_STRATEGY_MINIMAL = 1,
    HALA_LINALG_BUDGET_STRATEGY_OPTIMAL = 2,
    HALA_LINALG_BUDGET_STRATEGY_USER = 3
} hala_linalg_budget_strategy_t;

typedef enum hala_linalg_layout_kind_t {
    HALA_LINALG_LAYOUT_INVALID = 0,
    HALA_LINALG_LAYOUT_ROW_MAJOR = 1,
    HALA_LINALG_LAYOUT_COLUMN_MAJOR = 2,
    HALA_LINALG_LAYOUT_STRIDED = 3
} hala_linalg_layout_kind_t;

typedef enum hala_linalg_validation_mode_t {
    HALA_LINALG_VALIDATION_RECONSTRUCTION = 0,
    HALA_LINALG_VALIDATION_DIRECT_REFERENCE = 1,
    HALA_LINALG_VALIDATION_RESIDUAL = 2
} hala_linalg_validation_mode_t;

typedef enum hala_linalg_diagnostic_flag_t {
    HALA_LINALG_DIAGNOSTIC_NONE = 0u,
    HALA_LINALG_DIAGNOSTIC_EMPTY = 1u << 0,
    HALA_LINALG_DIAGNOSTIC_NONFINITE = 1u << 1,
    HALA_LINALG_DIAGNOSTIC_BATCH_SAMPLE = 1u << 2,
    HALA_LINALG_DIAGNOSTIC_ILL_CONDITIONED = 1u << 3,
    HALA_LINALG_DIAGNOSTIC_DIMENSION_MISMATCH = 1u << 4,
    HALA_LINALG_DIAGNOSTIC_UNSUPPORTED_DTYPE = 1u << 5,
    HALA_LINALG_DIAGNOSTIC_VALIDATION_FAILED = 1u << 6,
    HALA_LINALG_DIAGNOSTIC_VALIDATION_PASSED = 1u << 7,
    HALA_LINALG_DIAGNOSTIC_RECOMMENDED_WORKSPACE = 1u << 8,
    HALA_LINALG_DIAGNOSTIC_NON_MATRIX_INPUT = 1u << 9,
    HALA_LINALG_DIAGNOSTIC_NULL_INPUT = 1u << 10
} hala_linalg_diagnostic_flag_t;

typedef enum hala_linalg_property_flag_t {
    HALA_LINALG_PROPERTY_NONE = 0ull,
    HALA_LINALG_PROPERTY_SQUARE = 1ull << 0,
    HALA_LINALG_PROPERTY_TALL = 1ull << 1,
    HALA_LINALG_PROPERTY_WIDE = 1ull << 2,
    HALA_LINALG_PROPERTY_SYMMETRIC = 1ull << 3,
    HALA_LINALG_PROPERTY_HERMITIAN = 1ull << 4,
    HALA_LINALG_PROPERTY_UPPER_TRIANGULAR = 1ull << 5,
    HALA_LINALG_PROPERTY_LOWER_TRIANGULAR = 1ull << 6,
    HALA_LINALG_PROPERTY_DIAGONAL = 1ull << 7,
    HALA_LINALG_PROPERTY_ORTHOGONAL_OR_UNITARY = 1ull << 8,
    HALA_LINALG_PROPERTY_POSITIVE_DEFINITE = 1ull << 9,
    HALA_LINALG_PROPERTY_SINGULAR_OR_RANK_DEFICIENT = 1ull << 10,
    HALA_LINALG_PROPERTY_ILL_CONDITIONED = 1ull << 11,
    HALA_LINALG_PROPERTY_BATCHED = 1ull << 12
} hala_linalg_property_flag_t;

typedef struct hala_linalg_layout_descriptor {
    char version_tag[HALA_LINALG_FOUNDATION_TAG_CAPACITY];
    int32_t ndim;
    int32_t batch_ndim;
    int64_t batch_shape[HALA_MAX_NDIM];
    int64_t rows;
    int64_t cols;
    int64_t size;
    hala_dtype_t dtype;
    int32_t layout_kind;
    int32_t device_kind;
    int32_t device_id;
    int32_t transpose_ready;
    int64_t leading_dimension;
    uint64_t element_stride_bytes;
    uint64_t row_stride_bytes;
    uint64_t column_stride_bytes;
    uint64_t nbytes;
    uint32_t array_flags;
    uint32_t diagnostic_flags;
} hala_linalg_layout_descriptor_t;

typedef struct hala_linalg_matrix_property_archive {
    char version_tag[HALA_LINALG_FOUNDATION_TAG_CAPACITY];
    hala_linalg_layout_descriptor_t layout;
    uint64_t property_flags;
    uint32_t diagnostic_flags;
    int64_t numerical_rank;
    int32_t lower_bandwidth;
    int32_t upper_bandwidth;
    double symmetry_error;
    double hermitian_error;
    double orthogonality_error;
    double diagonal_min_abs;
    double diagonal_max_abs;
    double condition_estimate;
    double frobenius_norm;
    double one_norm;
    double infinity_norm;
} hala_linalg_matrix_property_archive_t;

typedef struct hala_linalg_workspace_budget_table {
    char version_tag[HALA_LINALG_FOUNDATION_TAG_CAPACITY];
    int32_t operation;
    int32_t strategy;
    int64_t rows;
    int64_t cols;
    int64_t nrhs;
    uint64_t input_matrix_bytes;
    uint64_t rhs_bytes;
    uint64_t result_storage_bytes;
    uint64_t minimal_workspace_bytes;
    uint64_t recommended_workspace_bytes;
    uint64_t peak_workspace_bytes;
    uint64_t reusable_workspace_bytes;
    uint32_t diagnostic_flags;
} hala_linalg_workspace_budget_table_t;

typedef struct hala_linalg_result_validation_report {
    char version_tag[HALA_LINALG_FOUNDATION_TAG_CAPACITY];
    int32_t operation;
    int32_t validation_mode;
    uint32_t diagnostic_flags;
    int32_t passed;
    int64_t input_rows;
    int64_t input_cols;
    int64_t rhs_cols;
    double max_abs_diff;
    double relative_diff;
    double reconstruction_error;
    double residual_norm;
    double reference_error;
    double eigen_residual;
    double orthogonality_error;
    double left_orthogonality_error;
    double right_orthogonality_error;
    double vector_orthogonality_error;
    double triangular_error;
    double lower_unit_diagonal_error;
    double upper_triangle_error;
} hala_linalg_result_validation_report_t;

HALA_EXPORT const char* hala_linalg_foundation_version(void);
HALA_EXPORT const char* hala_linalg_dense_task_sheet_jsonl(void);
HALA_EXPORT const char* hala_linalg_dense_workspace_entry_json(void);
HALA_EXPORT const char* hala_linalg_budget_operation_name(int32_t operation);
HALA_EXPORT const char* hala_linalg_layout_kind_name(int32_t layout_kind);
HALA_EXPORT const char* hala_linalg_validation_mode_name(int32_t validation_mode);
HALA_EXPORT const char* hala_linalg_diagnostic_flag_name(uint32_t diagnostic_flag);
HALA_EXPORT const char* hala_linalg_property_flag_name(uint64_t property_flag);

HALA_EXPORT uint64_t hala_linalg_workspace_budget_bytes(
    int32_t operation,
    int64_t m,
    int64_t n,
    int64_t nrhs,
    int32_t strategy);

HALA_EXPORT uint64_t hala_linalg_result_storage_bytes(
    int32_t operation,
    int64_t m,
    int64_t n,
    int64_t nrhs,
    uint64_t itemsize);

HALA_EXPORT double hala_linalg_validation_max_abs_diff(
    const hala_array_t* left,
    const hala_array_t* right);

HALA_EXPORT double hala_linalg_validation_relative_diff(
    const hala_array_t* left,
    const hala_array_t* right);

HALA_EXPORT hala_status_t hala_linalg_layout_descriptor_init(
    const hala_array_t* value,
    hala_linalg_layout_descriptor_t* out);

HALA_EXPORT hala_status_t hala_linalg_matrix_property_archive_init(
    const hala_array_t* value,
    double tol,
    hala_linalg_matrix_property_archive_t* out);

HALA_EXPORT hala_status_t hala_linalg_workspace_budget_table_init(
    int32_t operation,
    const hala_array_t* matrix,
    const hala_array_t* rhs,
    int32_t strategy,
    hala_linalg_workspace_budget_table_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_reference_init(
    int32_t operation,
    const hala_array_t* actual,
    const hala_array_t* reference,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_lu_init(
    const hala_array_t* input,
    const hala_array_t* permutation,
    const hala_array_t* lower,
    const hala_array_t* upper,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_qr_init(
    const hala_array_t* input,
    const hala_array_t* q,
    const hala_array_t* r,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_cholesky_init(
    const hala_array_t* input,
    const hala_array_t* factor,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_svd_init(
    const hala_array_t* input,
    const hala_array_t* u,
    const hala_array_t* s,
    const hala_array_t* vt,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_eig_init(
    const hala_array_t* input,
    const hala_array_t* values,
    const hala_array_t* vectors,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_eigh_init(
    const hala_array_t* input,
    const hala_array_t* values,
    const hala_array_t* vectors,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_solve_init(
    const hala_array_t* input,
    const hala_array_t* rhs,
    const hala_array_t* solution,
    hala_linalg_result_validation_report_t* out);

HALA_EXPORT hala_status_t hala_linalg_validation_report_lstsq_init(
    const hala_array_t* input,
    const hala_array_t* rhs,
    const hala_array_t* solution,
    hala_linalg_result_validation_report_t* out);

#ifdef __cplusplus
}
#endif

#endif /* HALA_LINALG_FOUNDATION_H */
