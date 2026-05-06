/**
 * winsimd.c - Windows SIMD friendly implementations
 * Topic 23. Scalar fallback with frozen evidence objects. Pure C11.
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_winsimd.h"

#include <stdint.h>
#include <string.h>

typedef struct {
    double sum;
    double correction;
} s_accum_t;

typedef enum {
    S_INF_NONE = 0,
    S_INF_POS = 1,
    S_INF_NEG = 2,
    S_INF_MIXED = 3
} s_inf_state_t;

static double s_make_special(uint64_t bits) {
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static uint64_t s_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static double s_absd(double x) {
    uint64_t bits = s_bits(x) & UINT64_C(0x7FFFFFFFFFFFFFFF);
    return s_make_special(bits);
}

static double s_fmax(double a, double b) {
    return (a > b) ? a : b;
}

static double s_nan(void) {
    return s_make_special(UINT64_C(0x7FF8000000000000));
}

static double s_pos_inf(void) {
    return s_make_special(UINT64_C(0x7FF0000000000000));
}

static double s_neg_inf(void) {
    return s_make_special(UINT64_C(0xFFF0000000000000));
}

static int s_is_nan(double x) {
    uint64_t bits = s_bits(x);
    return ((bits & UINT64_C(0x7FF0000000000000)) == UINT64_C(0x7FF0000000000000))
        && ((bits & UINT64_C(0x000FFFFFFFFFFFFF)) != 0u);
}

static int s_is_inf(double x) {
    uint64_t bits = s_bits(x);
    return ((bits & UINT64_C(0x7FFFFFFFFFFFFFFF)) == UINT64_C(0x7FF0000000000000));
}

static int s_is_finite(double x) {
    return !s_is_nan(x) && !s_is_inf(x);
}

static int s_signbit(double x) {
    return (int)(s_bits(x) >> 63);
}

static double s_sqrt_nr(double x) {
    double guess;

    if (x <= 0.0) return 0.0;
    {
        uint64_t bits = s_bits(x);
        bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
        guess = s_make_special(bits);
    }
    for (int i = 0; i < 6; ++i) {
        guess = 0.5 * (guess + x / guess);
    }
    return guess;
}

static void s_accum_add(s_accum_t* acc, double value) {
    double next;

    if (!acc) return;
    next = acc->sum + value;
    if (s_absd(acc->sum) >= s_absd(value)) {
        acc->correction += (acc->sum - next) + value;
    } else {
        acc->correction += (value - next) + acc->sum;
    }
    acc->sum = next;
}

static double s_accum_total(const s_accum_t* acc) {
    if (!acc) return 0.0;
    return acc->sum + acc->correction;
}

static void s_update_inf_state(double value, s_inf_state_t* state) {
    if (!state || !s_is_inf(value)) return;

    if (value > 0.0) {
        if (*state == S_INF_NEG) {
            *state = S_INF_MIXED;
        } else if (*state == S_INF_NONE) {
            *state = S_INF_POS;
        }
    } else {
        if (*state == S_INF_POS) {
            *state = S_INF_MIXED;
        } else if (*state == S_INF_NONE) {
            *state = S_INF_NEG;
        }
    }
}

static double s_finalize_inf_state(s_inf_state_t state, double finite_value) {
    switch (state) {
        case S_INF_POS:
            return s_pos_inf();
        case S_INF_NEG:
            return s_neg_inf();
        case S_INF_MIXED:
            return s_nan();
        case S_INF_NONE:
        default:
            return finite_value;
    }
}

static const char* s_os_name(void) {
#if defined(HALA_WINDOWS)
    return "windows";
#elif defined(HALA_LINUX)
    return "linux";
#elif defined(HALA_MACOS)
    return "macos";
#else
    return "portable";
#endif
}

static const char* s_resolved_isa_name(void) {
#if defined(HALA_X86_64)
    return "x86_64-scalar";
#elif defined(HALA_X86)
    return "x86-scalar";
#elif defined(HALA_ARM64)
    return "arm64-scalar";
#elif defined(HALA_ARM32)
    return "arm32-scalar";
#else
    return "generic-scalar";
#endif
}

static const hala_simd_vector_path_asset_t s_asset_table[] = {
    {HALA_SIMD_KERNEL_SUM_F64, "sum_f64", HALA_SIMD_PATH_SCALAR_COMPENSATED, "scalar_compensated_reduce", 1, 4, 0, 0, 1, "abs+rel against compensated reference"},
    {HALA_SIMD_KERNEL_DOT_F64, "dot_f64", HALA_SIMD_PATH_SCALAR_COMPENSATED, "scalar_compensated_dot", 1, 4, 0, 0, 1, "abs+rel against compensated reference"},
    {HALA_SIMD_KERNEL_AXPY_F64, "axpy_f64", HALA_SIMD_PATH_SCALAR_UNROLLED, "scalar_inplace_axpy", 1, 1, 0, 1, 1, "elementwise abs+rel"},
    {HALA_SIMD_KERNEL_NRM2_F64, "nrm2_f64", HALA_SIMD_PATH_SCALAR_STABLE_NORM, "scalar_scaled_norm", 1, 1, 0, 0, 1, "abs+rel against scaled reference"},
    {HALA_SIMD_KERNEL_SCAL_F64, "scal_f64", HALA_SIMD_PATH_SCALAR_UNROLLED, "scalar_inplace_scale", 1, 1, 0, 1, 1, "elementwise abs+rel"},
    {HALA_SIMD_KERNEL_COPY_F64, "copy_f64", HALA_SIMD_PATH_MEMORY_FALLBACK, "scalar_memmove_copy", 1, 1, 0, 1, 1, "bitwise stable copy"},
    {HALA_SIMD_KERNEL_ASUM_F64, "asum_f64", HALA_SIMD_PATH_SCALAR_COMPENSATED, "scalar_compensated_abs_sum", 1, 4, 0, 0, 1, "abs+rel against compensated reference"},
    {HALA_SIMD_KERNEL_MAX_F64, "max_f64", HALA_SIMD_PATH_SCALAR_REFERENCE, "scalar_scan_max", 1, 1, 0, 0, 1, "exact compare for finite inputs"},
    {HALA_SIMD_KERNEL_MIN_F64, "min_f64", HALA_SIMD_PATH_SCALAR_REFERENCE, "scalar_scan_min", 1, 1, 0, 0, 1, "exact compare for finite inputs"},
    {HALA_SIMD_KERNEL_VMUL_F64, "vmul_f64", HALA_SIMD_PATH_SCALAR_UNROLLED, "scalar_elementwise_mul", 1, 1, 0, 1, 1, "elementwise abs+rel"},
    {HALA_SIMD_KERNEL_VADD_F64, "vadd_f64", HALA_SIMD_PATH_SCALAR_UNROLLED, "scalar_elementwise_add", 1, 1, 0, 1, 1, "elementwise abs+rel"},
    {HALA_SIMD_KERNEL_FILL_F64, "fill_f64", HALA_SIMD_PATH_MEMORY_FALLBACK, "scalar_fill_loop", 1, 1, 0, 1, 1, "exact compare for finite inputs"},
    {HALA_SIMD_KERNEL_KAHAN_SUM_F64, "kahan_sum_f64", HALA_SIMD_PATH_SCALAR_REFERENCE, "scalar_reference_reduce", 1, 1, 0, 0, 1, "reference path"}
};

static const hala_simd_vector_path_asset_t* s_asset_for_kernel(hala_simd_kernel_t kernel) {
    int32_t count = (int32_t)(sizeof(s_asset_table) / sizeof(s_asset_table[0]));
    for (int32_t i = 0; i < count; ++i) {
        if (s_asset_table[i].kernel == kernel) {
            return &s_asset_table[i];
        }
    }
    return NULL;
}

static double s_ref_sum_f64(const double* data, int64_t n) {
    return hala_simd_kahan_sum_f64(data, n);
}

static double s_ref_asum_f64(const double* data, int64_t n) {
    s_accum_t acc = {0.0, 0.0};

    if (!data || n <= 0) return 0.0;
    for (int64_t i = 0; i < n; ++i) {
        if (s_is_nan(data[i])) return s_nan();
        if (s_is_inf(data[i])) return s_pos_inf();
        s_accum_add(&acc, s_absd(data[i]));
    }
    return s_accum_total(&acc);
}

static double s_ref_dot_f64(const double* a, const double* b, int64_t n) {
    s_accum_t acc = {0.0, 0.0};
    s_inf_state_t inf_state = S_INF_NONE;

    if (!a || !b || n <= 0) return 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double product = a[i] * b[i];
        if (s_is_nan(product)) return s_nan();
        if (s_is_inf(product)) {
            s_update_inf_state(product, &inf_state);
            continue;
        }
        s_accum_add(&acc, product);
    }
    return s_finalize_inf_state(inf_state, s_accum_total(&acc));
}

static double s_ref_nrm2_f64(const double* data, int64_t n) {
    double scale = 0.0;
    double sumsq = 1.0;

    if (!data || n <= 0) return 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double value = data[i];
        double abs_value;
        double ratio;

        if (s_is_nan(value)) return s_nan();
        if (s_is_inf(value)) return s_pos_inf();

        abs_value = s_absd(value);
        if (abs_value == 0.0) continue;

        if (scale < abs_value) {
            ratio = (scale == 0.0) ? 0.0 : (scale / abs_value);
            sumsq = 1.0 + (sumsq * ratio * ratio);
            scale = abs_value;
        } else {
            ratio = abs_value / scale;
            sumsq += ratio * ratio;
        }
    }
    return (scale == 0.0) ? 0.0 : (scale * s_sqrt_nr(sumsq));
}

static double s_ref_max_f64(const double* data, int64_t n) {
    double best;

    if (!data || n <= 0) return -1.0e308;
    best = data[0];
    if (s_is_nan(best)) return s_nan();
    for (int64_t i = 1; i < n; ++i) {
        if (s_is_nan(data[i])) return s_nan();
        if (data[i] > best) best = data[i];
    }
    return best;
}

static double s_ref_min_f64(const double* data, int64_t n) {
    double best;

    if (!data || n <= 0) return 1.0e308;
    best = data[0];
    if (s_is_nan(best)) return s_nan();
    for (int64_t i = 1; i < n; ++i) {
        if (s_is_nan(data[i])) return s_nan();
        if (data[i] < best) best = data[i];
    }
    return best;
}

static void s_ref_copy_f64(const double* src, double* dst, int64_t n) {
    if (!src || !dst || n <= 0) return;
    memmove(dst, src, (size_t)n * sizeof(double));
}

static void s_ref_scal_f64(double alpha, double* x, int64_t n) {
    if (!x || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) x[i] *= alpha;
}

static void s_ref_axpy_f64(double alpha, const double* x, double* y, int64_t n) {
    if (!x || !y || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) y[i] += alpha * x[i];
}

static void s_ref_vmul_f64(const double* a, const double* b, double* c, int64_t n) {
    if (!a || !b || !c || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) c[i] = a[i] * b[i];
}

static void s_ref_vadd_f64(const double* a, const double* b, double* c, int64_t n) {
    if (!a || !b || !c || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) c[i] = a[i] + b[i];
}

static void s_ref_fill_f64(double value, double* x, int64_t n) {
    if (!x || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) x[i] = value;
}

static int s_same_nonfinite(double a, double b) {
    if (s_is_nan(a) && s_is_nan(b)) return 1;
    if (s_is_inf(a) && s_is_inf(b) && (s_signbit(a) == s_signbit(b))) return 1;
    return 0;
}

static double s_abs_diff(double a, double b) {
    if (s_same_nonfinite(a, b)) return 0.0;
    if (!s_is_finite(a) || !s_is_finite(b)) return s_pos_inf();
    return s_absd(a - b);
}

static double s_rel_diff(double a, double b) {
    double denom;
    double diff;

    if (s_same_nonfinite(a, b)) return 0.0;
    if (!s_is_finite(a) || !s_is_finite(b)) return s_pos_inf();
    diff = s_absd(a - b);
    denom = 1.0 + s_fmax(s_absd(a), s_absd(b));
    return diff / denom;
}

static int s_within_limit(double a, double b, double tol_abs, double tol_rel) {
    double abs_diff;
    double rel_diff;

    if (tol_abs < 0.0 || tol_rel < 0.0) return 0;
    if (s_same_nonfinite(a, b)) return 1;
    abs_diff = s_abs_diff(a, b);
    rel_diff = s_rel_diff(a, b);
    return (abs_diff <= tol_abs) || (rel_diff <= tol_rel);
}

static double* s_alloc_buffer(int64_t n) {
    size_t bytes;

    if (n <= 0) return NULL;
    if ((uint64_t)n > (SIZE_MAX / sizeof(double))) return NULL;
    bytes = (size_t)n * sizeof(double);
    return (double*)HALA_ALIGNED_ALLOC(bytes, HALA_ALIGNMENT);
}

static hala_status_t s_drift_init(hala_simd_kernel_t kernel,
                                  int64_t n,
                                  double tol_abs,
                                  double tol_rel,
                                  hala_simd_numeric_drift_t* out) {
    const hala_simd_vector_path_asset_t* asset;

    if (!out) return HALA_ERR_NULL_PTR;
    asset = s_asset_for_kernel(kernel);
    if (!asset) return HALA_ERR_INVALID_ARG;

    memset(out, 0, sizeof(*out));
    out->kernel = kernel;
    out->kernel_name = asset->kernel_name;
    out->sample_count = n;
    out->tolerance_abs = tol_abs;
    out->tolerance_rel = tol_rel;
    out->within_tolerance = 1;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_simd_fallback_statement_init(hala_simd_fallback_statement_t* out) {
    if (!out) return HALA_ERR_NULL_PTR;

    memset(out, 0, sizeof(*out));
    out->backend_name = "hala.windows.scalar";
    out->os_name = s_os_name();
    out->compiler_name = HALA_COMPILER;
    out->enabled = 1;
    out->lane_width = 1;
    out->max_unroll_factor = 4;
    out->supports_unaligned_access = 1;
    out->overlap_safe_copy = 1;
    out->deterministic_reduction = 1;
    out->supports_low_end_cpu = 1;
    out->statement = "Scalar fallback preserves functional coverage and deterministic behavior on low-end CPUs.";
    return HALA_OK;
}

HALA_EXPORT int32_t hala_simd_vector_path_asset_count(void) {
    return (int32_t)(sizeof(s_asset_table) / sizeof(s_asset_table[0]));
}

HALA_EXPORT const hala_simd_vector_path_asset_t* hala_simd_vector_path_asset_get(int32_t index) {
    if (index < 0 || index >= hala_simd_vector_path_asset_count()) return NULL;
    return &s_asset_table[index];
}

HALA_EXPORT hala_status_t hala_simd_dispatch_record_init(hala_simd_isa_dispatch_record_t* out) {
    if (!out) return HALA_ERR_NULL_PTR;

    memset(out, 0, sizeof(*out));
    out->requested_isa = "auto";
    out->resolved_isa = s_resolved_isa_name();
    out->compiler_name = HALA_COMPILER;
    out->os_name = s_os_name();
    out->lane_width = 1;
    out->uses_scalar_fallback = 1;
    out->supports_unaligned_access = 1;
    out->overlap_safe_copy = 1;
    out->prefers_compensated_reduction = 1;
    out->asset_count = hala_simd_vector_path_asset_count();
    return HALA_OK;
}

HALA_EXPORT double hala_simd_sum_f64(const double* data, int64_t n) {
    s_accum_t lanes[4] = {{0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}};
    s_accum_t total = {0.0, 0.0};
    s_inf_state_t inf_state = S_INF_NONE;
    int64_t i;

    if (!data || n <= 0) return 0.0;
    for (i = 0; i + 4 <= n; i += 4) {
        for (int lane = 0; lane < 4; ++lane) {
            double value = data[i + lane];
            if (s_is_nan(value)) return s_nan();
            if (s_is_inf(value)) {
                s_update_inf_state(value, &inf_state);
                continue;
            }
            s_accum_add(&lanes[lane], value);
        }
    }
    for (; i < n; ++i) {
        double value = data[i];
        if (s_is_nan(value)) return s_nan();
        if (s_is_inf(value)) {
            s_update_inf_state(value, &inf_state);
            continue;
        }
        s_accum_add(&total, value);
    }
    for (int lane = 0; lane < 4; ++lane) {
        s_accum_add(&total, s_accum_total(&lanes[lane]));
    }
    return s_finalize_inf_state(inf_state, s_accum_total(&total));
}

HALA_EXPORT double hala_simd_dot_f64(const double* a, const double* b, int64_t n) {
    s_accum_t lanes[4] = {{0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}};
    s_accum_t total = {0.0, 0.0};
    s_inf_state_t inf_state = S_INF_NONE;
    int64_t i;

    if (!a || !b || n <= 0) return 0.0;
    for (i = 0; i + 4 <= n; i += 4) {
        for (int lane = 0; lane < 4; ++lane) {
            double product = a[i + lane] * b[i + lane];
            if (s_is_nan(product)) return s_nan();
            if (s_is_inf(product)) {
                s_update_inf_state(product, &inf_state);
                continue;
            }
            s_accum_add(&lanes[lane], product);
        }
    }
    for (; i < n; ++i) {
        double product = a[i] * b[i];
        if (s_is_nan(product)) return s_nan();
        if (s_is_inf(product)) {
            s_update_inf_state(product, &inf_state);
            continue;
        }
        s_accum_add(&total, product);
    }
    for (int lane = 0; lane < 4; ++lane) {
        s_accum_add(&total, s_accum_total(&lanes[lane]));
    }
    return s_finalize_inf_state(inf_state, s_accum_total(&total));
}

HALA_EXPORT void hala_simd_axpy_f64(double alpha, const double* x, double* y, int64_t n) {
    if (!x || !y || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) y[i] += alpha * x[i];
}

HALA_EXPORT double hala_simd_nrm2_f64(const double* data, int64_t n) {
    return s_ref_nrm2_f64(data, n);
}

HALA_EXPORT void hala_simd_scal_f64(double alpha, double* x, int64_t n) {
    if (!x || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) x[i] *= alpha;
}

HALA_EXPORT void hala_simd_copy_f64(const double* src, double* dst, int64_t n) {
    if (!src || !dst || n <= 0) return;
    memmove(dst, src, (size_t)n * sizeof(double));
}

HALA_EXPORT double hala_simd_asum_f64(const double* data, int64_t n) {
    s_accum_t lanes[4] = {{0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}, {0.0, 0.0}};
    s_accum_t total = {0.0, 0.0};
    int64_t i;

    if (!data || n <= 0) return 0.0;
    for (i = 0; i + 4 <= n; i += 4) {
        for (int lane = 0; lane < 4; ++lane) {
            double value = data[i + lane];
            if (s_is_nan(value)) return s_nan();
            if (s_is_inf(value)) return s_pos_inf();
            s_accum_add(&lanes[lane], s_absd(value));
        }
    }
    for (; i < n; ++i) {
        double value = data[i];
        if (s_is_nan(value)) return s_nan();
        if (s_is_inf(value)) return s_pos_inf();
        s_accum_add(&total, s_absd(value));
    }
    for (int lane = 0; lane < 4; ++lane) {
        s_accum_add(&total, s_accum_total(&lanes[lane]));
    }
    return s_accum_total(&total);
}

HALA_EXPORT double hala_simd_max_f64(const double* data, int64_t n) {
    return s_ref_max_f64(data, n);
}

HALA_EXPORT double hala_simd_min_f64(const double* data, int64_t n) {
    return s_ref_min_f64(data, n);
}

HALA_EXPORT void hala_simd_vmul_f64(const double* a, const double* b, double* c, int64_t n) {
    if (!a || !b || !c || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) c[i] = a[i] * b[i];
}

HALA_EXPORT void hala_simd_vadd_f64(const double* a, const double* b, double* c, int64_t n) {
    if (!a || !b || !c || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) c[i] = a[i] + b[i];
}

HALA_EXPORT void hala_simd_fill_f64(double value, double* x, int64_t n) {
    if (!x || n <= 0) return;
    for (int64_t i = 0; i < n; ++i) x[i] = value;
}

HALA_EXPORT double hala_simd_kahan_sum_f64(const double* data, int64_t n) {
    s_accum_t acc = {0.0, 0.0};
    s_inf_state_t inf_state = S_INF_NONE;

    if (!data || n <= 0) return 0.0;
    for (int64_t i = 0; i < n; ++i) {
        double value = data[i];
        if (s_is_nan(value)) return s_nan();
        if (s_is_inf(value)) {
            s_update_inf_state(value, &inf_state);
            continue;
        }
        s_accum_add(&acc, value);
    }
    return s_finalize_inf_state(inf_state, s_accum_total(&acc));
}

HALA_EXPORT hala_status_t hala_simd_numeric_drift_compare(hala_simd_kernel_t kernel,
                                                          double scalar_param,
                                                          const double* a,
                                                          const double* b,
                                                          int64_t n,
                                                          double tol_abs,
                                                          double tol_rel,
                                                          hala_simd_numeric_drift_t* out) {
    double* ref_buf = NULL;
    double* cand_buf = NULL;
    hala_status_t status;

    if (!out) return HALA_ERR_NULL_PTR;
    if (n < 0 || tol_abs < 0.0 || tol_rel < 0.0) return HALA_ERR_INVALID_ARG;

    status = s_drift_init(kernel, n, tol_abs, tol_rel, out);
    if (status != HALA_OK) return status;

    switch (kernel) {
        case HALA_SIMD_KERNEL_SUM_F64:
            if (!a && n > 0) return HALA_ERR_NULL_PTR;
            out->reference_metric = s_ref_sum_f64(a, n);
            out->candidate_metric = hala_simd_sum_f64(a, n);
            break;
        case HALA_SIMD_KERNEL_DOT_F64:
            if ((!a || !b) && n > 0) return HALA_ERR_NULL_PTR;
            out->reference_metric = s_ref_dot_f64(a, b, n);
            out->candidate_metric = hala_simd_dot_f64(a, b, n);
            break;
        case HALA_SIMD_KERNEL_NRM2_F64:
            if (!a && n > 0) return HALA_ERR_NULL_PTR;
            out->reference_metric = s_ref_nrm2_f64(a, n);
            out->candidate_metric = hala_simd_nrm2_f64(a, n);
            break;
        case HALA_SIMD_KERNEL_ASUM_F64:
            if (!a && n > 0) return HALA_ERR_NULL_PTR;
            out->reference_metric = s_ref_asum_f64(a, n);
            out->candidate_metric = hala_simd_asum_f64(a, n);
            break;
        case HALA_SIMD_KERNEL_MAX_F64:
            if (!a && n > 0) return HALA_ERR_NULL_PTR;
            out->reference_metric = s_ref_max_f64(a, n);
            out->candidate_metric = hala_simd_max_f64(a, n);
            break;
        case HALA_SIMD_KERNEL_MIN_F64:
            if (!a && n > 0) return HALA_ERR_NULL_PTR;
            out->reference_metric = s_ref_min_f64(a, n);
            out->candidate_metric = hala_simd_min_f64(a, n);
            break;
        case HALA_SIMD_KERNEL_KAHAN_SUM_F64:
            if (!a && n > 0) return HALA_ERR_NULL_PTR;
            out->reference_metric = s_ref_sum_f64(a, n);
            out->candidate_metric = hala_simd_kahan_sum_f64(a, n);
            break;
        case HALA_SIMD_KERNEL_COPY_F64:
        case HALA_SIMD_KERNEL_SCAL_F64:
        case HALA_SIMD_KERNEL_AXPY_F64:
        case HALA_SIMD_KERNEL_VMUL_F64:
        case HALA_SIMD_KERNEL_VADD_F64:
        case HALA_SIMD_KERNEL_FILL_F64: {
            s_accum_t ref_metric = {0.0, 0.0};
            s_accum_t cand_metric = {0.0, 0.0};

            if ((kernel != HALA_SIMD_KERNEL_FILL_F64) && !a && n > 0) return HALA_ERR_NULL_PTR;
            if ((kernel == HALA_SIMD_KERNEL_AXPY_F64 || kernel == HALA_SIMD_KERNEL_VMUL_F64 || kernel == HALA_SIMD_KERNEL_VADD_F64) && !b && n > 0) {
                return HALA_ERR_NULL_PTR;
            }

            if (n == 0) {
                out->compared_as_vector = 1;
                return HALA_OK;
            }

            ref_buf = s_alloc_buffer(n);
            cand_buf = s_alloc_buffer(n);
            if (!ref_buf || !cand_buf) {
                HALA_ALIGNED_FREE(ref_buf);
                HALA_ALIGNED_FREE(cand_buf);
                return HALA_ERR_ALLOC;
            }

            switch (kernel) {
                case HALA_SIMD_KERNEL_COPY_F64:
                    s_ref_copy_f64(a, ref_buf, n);
                    hala_simd_copy_f64(a, cand_buf, n);
                    break;
                case HALA_SIMD_KERNEL_SCAL_F64:
                    s_ref_copy_f64(a, ref_buf, n);
                    s_ref_copy_f64(a, cand_buf, n);
                    s_ref_scal_f64(scalar_param, ref_buf, n);
                    hala_simd_scal_f64(scalar_param, cand_buf, n);
                    break;
                case HALA_SIMD_KERNEL_AXPY_F64:
                    s_ref_copy_f64(b, ref_buf, n);
                    s_ref_copy_f64(b, cand_buf, n);
                    s_ref_axpy_f64(scalar_param, a, ref_buf, n);
                    hala_simd_axpy_f64(scalar_param, a, cand_buf, n);
                    break;
                case HALA_SIMD_KERNEL_VMUL_F64:
                    s_ref_vmul_f64(a, b, ref_buf, n);
                    hala_simd_vmul_f64(a, b, cand_buf, n);
                    break;
                case HALA_SIMD_KERNEL_VADD_F64:
                    s_ref_vadd_f64(a, b, ref_buf, n);
                    hala_simd_vadd_f64(a, b, cand_buf, n);
                    break;
                case HALA_SIMD_KERNEL_FILL_F64:
                    s_ref_fill_f64(scalar_param, ref_buf, n);
                    hala_simd_fill_f64(scalar_param, cand_buf, n);
                    break;
                default:
                    break;
            }

            out->compared_as_vector = 1;
            out->within_tolerance = 1;
            for (int64_t i = 0; i < n; ++i) {
                double abs_diff = s_abs_diff(ref_buf[i], cand_buf[i]);
                double rel_diff = s_rel_diff(ref_buf[i], cand_buf[i]);

                if (s_is_finite(ref_buf[i])) s_accum_add(&ref_metric, s_absd(ref_buf[i]));
                if (s_is_finite(cand_buf[i])) s_accum_add(&cand_metric, s_absd(cand_buf[i]));

                out->aggregate_abs_diff += abs_diff;
                if (abs_diff > out->max_abs_diff) out->max_abs_diff = abs_diff;
                if (rel_diff > out->max_rel_diff) out->max_rel_diff = rel_diff;
                if (!s_within_limit(ref_buf[i], cand_buf[i], tol_abs, tol_rel)) {
                    out->within_tolerance = 0;
                }
            }
            out->reference_metric = s_accum_total(&ref_metric);
            out->candidate_metric = s_accum_total(&cand_metric);

            HALA_ALIGNED_FREE(ref_buf);
            HALA_ALIGNED_FREE(cand_buf);
            return HALA_OK;
        }
        default:
            return HALA_ERR_INVALID_ARG;
    }

    out->aggregate_abs_diff = s_abs_diff(out->reference_metric, out->candidate_metric);
    out->max_abs_diff = out->aggregate_abs_diff;
    out->max_rel_diff = s_rel_diff(out->reference_metric, out->candidate_metric);
    out->within_tolerance = s_within_limit(out->reference_metric, out->candidate_metric, tol_abs, tol_rel);
    return HALA_OK;
}
