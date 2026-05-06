/**
 * hala_c_api.h - Stable C API for HaLa
 *
 * Pure C interface for FFI bindings to other languages (Julia, R, MATLAB, etc.)
 * Provides stable ABI with version management.
 */

#ifndef HALA_C_API_H
#define HALA_C_API_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// ══════════════════════════════════════════════════════════════════
//  Version and ABI Management
// ══════════════════════════════════════════════════════════════════

#define HALA_C_API_VERSION_MAJOR 0
#define HALA_C_API_VERSION_MINOR 2
#define HALA_C_API_VERSION_PATCH 0

typedef struct {
    int major;
    int minor;
    int patch;
    const char* git_hash;
    const char* build_date;
} hala_c_api_version_t;

/**
 * Get C API version information
 */
hala_c_api_version_t hala_c_api_version(void);

/**
 * Check if C API version is compatible
 * Returns 1 if compatible, 0 otherwise
 */
int hala_c_api_is_compatible(int major, int minor);

// ══════════════════════════════════════════════════════════════════
//  Error Handling
// ══════════════════════════════════════════════════════════════════

typedef enum {
    HALA_SUCCESS = 0,
    HALA_ERROR_INVALID_ARGUMENT = 1,
    HALA_ERROR_OUT_OF_MEMORY = 2,
    HALA_ERROR_DIMENSION_MISMATCH = 3,
    HALA_ERROR_NOT_IMPLEMENTED = 4,
    HALA_ERROR_NUMERICAL = 5,
    HALA_ERROR_IO = 6,
    HALA_ERROR_RUNTIME = 7,
    HALA_ERROR_UNKNOWN = 99
} hala_error_code_t;

typedef struct {
    hala_error_code_t code;
    char message[256];
    const char* file;
    int line;
} hala_error_t;

/**
 * Get last error
 */
hala_error_t hala_get_last_error(void);

/**
 * Clear last error
 */
void hala_clear_error(void);

/**
 * Set error handler callback
 */
typedef void (*hala_error_handler_t)(const hala_error_t* error, void* user_data);
void hala_set_error_handler(hala_error_handler_t handler, void* user_data);

// ══════════════════════════════════════════════════════════════════
//  Data Types
// ══════════════════════════════════════════════════════════════════

typedef enum {
    HALA_DTYPE_F32 = 0,
    HALA_DTYPE_F64 = 1,
    HALA_DTYPE_I8 = 2,
    HALA_DTYPE_I16 = 3,
    HALA_DTYPE_I32 = 4,
    HALA_DTYPE_I64 = 5,
    HALA_DTYPE_U8 = 6,
    HALA_DTYPE_U16 = 7,
    HALA_DTYPE_U32 = 8,
    HALA_DTYPE_U64 = 9,
    HALA_DTYPE_BOOL = 10,
    HALA_DTYPE_C64 = 11,
    HALA_DTYPE_C128 = 12
} hala_c_dtype_t;

/**
 * Get size of dtype in bytes
 */
size_t hala_c_dtype_size(hala_c_dtype_t dtype);

/**
 * Get name of dtype
 */
const char* hala_c_dtype_name(hala_c_dtype_t dtype);

// ══════════════════════════════════════════════════════════════════
//  Array Handle (Opaque)
// ══════════════════════════════════════════════════════════════════

typedef struct hala_c_array_opaque* hala_c_array_t;

/**
 * Create array from data (copies data)
 */
hala_c_array_t hala_c_array_create(
    const void* data,
    int32_t ndim,
    const int64_t* shape,
    hala_c_dtype_t dtype
);

/**
 * Create array from data without copying (caller retains ownership)
 */
hala_c_array_t hala_c_array_from_ptr(
    void* data,
    int32_t ndim,
    const int64_t* shape,
    const int64_t* strides,
    hala_c_dtype_t dtype
);

/**
 * Create array filled with zeros
 */
hala_c_array_t hala_c_array_zeros(
    int32_t ndim,
    const int64_t* shape,
    hala_c_dtype_t dtype
);

/**
 * Create array filled with ones
 */
hala_c_array_t hala_c_array_ones(
    int32_t ndim,
    const int64_t* shape,
    hala_c_dtype_t dtype
);

/**
 * Create identity matrix
 */
hala_c_array_t hala_c_array_eye(int64_t n, hala_c_dtype_t dtype);

/**
 * Create array with evenly spaced values
 */
hala_c_array_t hala_c_array_arange(
    double start,
    double stop,
    double step,
    hala_c_dtype_t dtype
);

/**
 * Create array with linearly spaced values
 */
hala_c_array_t hala_c_array_linspace(
    double start,
    double stop,
    int64_t num,
    hala_c_dtype_t dtype
);

/**
 * Increment reference count
 */
void hala_c_array_incref(hala_c_array_t array);

/**
 * Decrement reference count and free if zero
 */
void hala_c_array_decref(hala_c_array_t array);

/**
 * Get array properties
 */
int32_t hala_c_array_ndim(hala_c_array_t array);
int64_t hala_c_array_size(hala_c_array_t array);
int64_t hala_c_array_nbytes(hala_c_array_t array);
hala_c_dtype_t hala_c_array_dtype(hala_c_array_t array);

/**
 * Get array shape (caller must provide buffer of size ndim)
 */
void hala_c_array_shape(hala_c_array_t array, int64_t* shape_out);

/**
 * Get array strides (caller must provide buffer of size ndim)
 */
void hala_c_array_strides(hala_c_array_t array, int64_t* strides_out);

/**
 * Get pointer to array data
 */
void* hala_c_array_data(hala_c_array_t array);

/**
 * Check if array is contiguous
 */
bool hala_c_array_is_contiguous(hala_c_array_t array);

/**
 * Make array contiguous (returns new array if needed)
 */
hala_c_array_t hala_c_array_contiguous(hala_c_array_t array);

/**
 * Copy array
 */
hala_c_array_t hala_c_array_copy(hala_c_array_t array);

/**
 * Convert array to different dtype
 */
hala_c_array_t hala_c_array_astype(hala_c_array_t array, hala_c_dtype_t dtype);

// ══════════════════════════════════════════════════════════════════
//  Array Operations
// ══════════════════════════════════════════════════════════════════

/**
 * Reshape array
 */
hala_c_array_t hala_c_array_reshape(
    hala_c_array_t array,
    int32_t ndim,
    const int64_t* shape
);

/**
 * Transpose array
 */
hala_c_array_t hala_c_array_transpose(hala_c_array_t array, const int32_t* axes);

/**
 * Flatten array to 1D
 */
hala_c_array_t hala_c_array_flatten(hala_c_array_t array);

/**
 * Squeeze array (remove dimensions of size 1)
 */
hala_c_array_t hala_c_array_squeeze(hala_c_array_t array);

// ══════════════════════════════════════════════════════════════════
//  Element Access
// ══════════════════════════════════════════════════════════════════

/**
 * Get element as double
 */
double hala_c_array_get_f64(hala_c_array_t array, int64_t index);

/**
 * Set element from double
 */
void hala_c_array_set_f64(hala_c_array_t array, int64_t index, double value);

// ══════════════════════════════════════════════════════════════════
//  Arithmetic Operations
// ══════════════════════════════════════════════════════════════════

hala_c_array_t hala_c_add(hala_c_array_t a, hala_c_array_t b);
hala_c_array_t hala_c_sub(hala_c_array_t a, hala_c_array_t b);
hala_c_array_t hala_c_mul(hala_c_array_t a, hala_c_array_t b);
hala_c_array_t hala_c_div(hala_c_array_t a, hala_c_array_t b);
hala_c_array_t hala_c_matmul(hala_c_array_t a, hala_c_array_t b);
hala_c_array_t hala_c_dot(hala_c_array_t a, hala_c_array_t b);

// ══════════════════════════════════════════════════════════════════
//  Unary Operations
// ══════════════════════════════════════════════════════════════════

hala_c_array_t hala_c_neg(hala_c_array_t array);
hala_c_array_t hala_c_abs(hala_c_array_t array);
hala_c_array_t hala_c_sqrt(hala_c_array_t array);
hala_c_array_t hala_c_exp(hala_c_array_t array);
hala_c_array_t hala_c_log(hala_c_array_t array);
hala_c_array_t hala_c_sin(hala_c_array_t array);
hala_c_array_t hala_c_cos(hala_c_array_t array);
hala_c_array_t hala_c_tan(hala_c_array_t array);

// ══════════════════════════════════════════════════════════════════
//  Reduction Operations
// ══════════════════════════════════════════════════════════════════

double hala_c_sum_all(hala_c_array_t array);
double hala_c_mean_all(hala_c_array_t array);
double hala_c_min_all(hala_c_array_t array);
double hala_c_max_all(hala_c_array_t array);

hala_c_array_t hala_c_sum(hala_c_array_t array, int32_t axis, bool keepdims);
hala_c_array_t hala_c_mean(hala_c_array_t array, int32_t axis, bool keepdims);
hala_c_array_t hala_c_min(hala_c_array_t array, int32_t axis, bool keepdims);
hala_c_array_t hala_c_max(hala_c_array_t array, int32_t axis, bool keepdims);

// ══════════════════════════════════════════════════════════════════
//  Linear Algebra
// ══════════════════════════════════════════════════════════════════

hala_c_array_t hala_c_solve(hala_c_array_t A, hala_c_array_t b);
hala_c_array_t hala_c_inv(hala_c_array_t A);
double hala_c_det(hala_c_array_t A);
double hala_c_norm(hala_c_array_t A, int ord);
hala_c_array_t hala_c_cholesky(hala_c_array_t A);

typedef struct {
    hala_c_array_t Q;
    hala_c_array_t R;
} hala_c_qr_result_t;

hala_c_qr_result_t hala_c_qr(hala_c_array_t A);

typedef struct {
    hala_c_array_t U;
    hala_c_array_t S;
    hala_c_array_t Vt;
} hala_c_svd_result_t;

hala_c_svd_result_t hala_c_svd(hala_c_array_t A);

typedef struct {
    hala_c_array_t values;
    hala_c_array_t vectors;
} hala_c_eig_result_t;

hala_c_eig_result_t hala_c_eig(hala_c_array_t A);
hala_c_eig_result_t hala_c_eigh(hala_c_array_t A);

hala_c_array_t hala_c_lstsq(hala_c_array_t A, hala_c_array_t b);

// ══════════════════════════════════════════════════════════════════
//  FFT
// ══════════════════════════════════════════════════════════════════

hala_c_array_t hala_c_fft(hala_c_array_t x);
hala_c_array_t hala_c_ifft(hala_c_array_t x);
hala_c_array_t hala_c_rfft(hala_c_array_t x);
hala_c_array_t hala_c_irfft(hala_c_array_t x);
hala_c_array_t hala_c_fft2(hala_c_array_t x);
hala_c_array_t hala_c_ifft2(hala_c_array_t x);

// ══════════════════════════════════════════════════════════════════
//  Special Functions
// ══════════════════════════════════════════════════════════════════

double hala_c_gamma(double x);
double hala_c_lgamma(double x);
double hala_c_digamma(double x);
double hala_c_beta(double a, double b);
double hala_c_erf(double x);
double hala_c_erfc(double x);
double hala_c_erfinv(double x);

// ══════════════════════════════════════════════════════════════════
//  Statistics
// ══════════════════════════════════════════════════════════════════

double hala_c_median(hala_c_array_t x);
double hala_c_percentile(hala_c_array_t x, double q);
double hala_c_skewness(hala_c_array_t x);
double hala_c_kurtosis(hala_c_array_t x);
hala_c_array_t hala_c_cov(hala_c_array_t X);
hala_c_array_t hala_c_corrcoef(hala_c_array_t X);

// ══════════════════════════════════════════════════════════════════
//  Memory Management
// ══════════════════════════════════════════════════════════════════

/**
 * Get current memory usage in bytes
 */
size_t hala_c_memory_usage(void);

/**
 * Get peak memory usage in bytes
 */
size_t hala_c_peak_memory_usage(void);

/**
 * Reset peak memory counter
 */
void hala_c_reset_peak_memory(void);

// ══════════════════════════════════════════════════════════════════
//  Runtime Configuration
// ══════════════════════════════════════════════════════════════════

/**
 * Initialize HaLa runtime
 */
void hala_c_init(void);

/**
 * Finalize HaLa runtime
 */
void hala_c_finalize(void);

/**
 * Get version string
 */
const char* hala_c_version(void);

/**
 * Get SIMD instruction set name
 */
const char* hala_c_simd_name(void);

/**
 * Set number of threads for parallel operations
 */
void hala_c_set_num_threads(int num_threads);

/**
 * Get number of threads
 */
int hala_c_get_num_threads(void);

#ifdef __cplusplus
}
#endif

#endif // HALA_C_API_H
