#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "dispatch.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

#ifndef HALA_NUMERIC_COMPILE_AVX2
#define HALA_NUMERIC_COMPILE_AVX2 1
#endif

#ifndef HALA_NUMERIC_COMPILE_AVX512
#define HALA_NUMERIC_COMPILE_AVX512 0
#endif

#if defined(HALA_X86_64) || defined(HALA_X86)
#if HALA_NUMERIC_COMPILE_AVX2 || defined(HALA_X86_64) || defined(__SSE2__) || (defined(HALA_MSVC) && !defined(HALA_X86))
#include <emmintrin.h>
#endif
#if HALA_NUMERIC_COMPILE_AVX2 && (defined(HALA_GCC) || defined(HALA_CLANG) || defined(__AVX2__))
#include <immintrin.h>
#define HALA_NUMERIC_AVX2_INTRINSICS 1
#else
#define HALA_NUMERIC_AVX2_INTRINSICS 0
#endif
#if defined(HALA_X86_64) || defined(__SSE2__) || (defined(HALA_MSVC) && !defined(HALA_X86))
#define HALA_NUMERIC_SSE2_INTRINSICS 1
#else
#define HALA_NUMERIC_SSE2_INTRINSICS 0
#endif
#else
#define HALA_NUMERIC_AVX2_INTRINSICS 0
#define HALA_NUMERIC_SSE2_INTRINSICS 0
#endif

#if defined(HALA_ARM64)
#include <arm_neon.h>
#define HALA_NUMERIC_NEON_F64_INTRINSICS 1
#else
#define HALA_NUMERIC_NEON_F64_INTRINSICS 0
#endif

#if HALA_NUMERIC_AVX2_INTRINSICS && (defined(HALA_GCC) || defined(HALA_CLANG)) && !defined(__AVX2__)
#define HALA_NUMERIC_AVX2_TARGET __attribute__((target("avx2")))
#else
#define HALA_NUMERIC_AVX2_TARGET
#endif

namespace {

enum class inf_state_t {
    none,
    pos,
    neg,
    mixed,
};

class kahan_accumulator_t {
public:
    void add(double value) {
        const double next = sum_ + value;
        if (std::fabs(sum_) >= std::fabs(value)) {
            compensation_ += (sum_ - next) + value;
        } else {
            compensation_ += (value - next) + sum_;
        }
        sum_ = next;
    }

    double value() const {
        return sum_ + compensation_;
    }

private:
    double sum_ = 0.0;
    double compensation_ = 0.0;
};

void update_inf_state(double value, inf_state_t* state) {
    if (!std::isinf(value) || state == nullptr) {
        return;
    }

    if (value > 0.0) {
        if (*state == inf_state_t::neg) {
            *state = inf_state_t::mixed;
        } else if (*state == inf_state_t::none) {
            *state = inf_state_t::pos;
        }
    } else {
        if (*state == inf_state_t::pos) {
            *state = inf_state_t::mixed;
        } else if (*state == inf_state_t::none) {
            *state = inf_state_t::neg;
        }
    }
}

double finalize_inf_state(inf_state_t state, double finite_value) {
    switch (state) {
        case inf_state_t::pos:
            return std::numeric_limits<double>::infinity();
        case inf_state_t::neg:
            return -std::numeric_limits<double>::infinity();
        case inf_state_t::mixed:
            return std::numeric_limits<double>::quiet_NaN();
        case inf_state_t::none:
        default:
            return finite_value;
    }
}

double stable_sum_f64(const double* data, int64_t length) {
    if (data == nullptr || length <= 0) {
        return 0.0;
    }

    inf_state_t inf_state = inf_state_t::none;
    kahan_accumulator_t accumulator;
    for (int64_t i = 0; i < length; ++i) {
        const double value = data[i];
        if (std::isnan(value)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        if (std::isinf(value)) {
            update_inf_state(value, &inf_state);
            continue;
        }
        accumulator.add(value);
    }
    return finalize_inf_state(inf_state, accumulator.value());
}

double stable_asum_f64(const double* data, int64_t length) {
    if (data == nullptr || length <= 0) {
        return 0.0;
    }

    kahan_accumulator_t accumulator;
    for (int64_t i = 0; i < length; ++i) {
        const double value = data[i];
        if (std::isnan(value)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        if (std::isinf(value)) {
            return std::numeric_limits<double>::infinity();
        }
        accumulator.add(std::fabs(value));
    }
    return accumulator.value();
}

double stable_dot_f64(const double* x, const double* y, int64_t length) {
    if (x == nullptr || y == nullptr || length <= 0) {
        return 0.0;
    }

    inf_state_t inf_state = inf_state_t::none;
    kahan_accumulator_t accumulator;
    for (int64_t i = 0; i < length; ++i) {
        const double product = x[i] * y[i];
        if (std::isnan(product)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        if (std::isinf(product)) {
            update_inf_state(product, &inf_state);
            continue;
        }
        accumulator.add(product);
    }
    return finalize_inf_state(inf_state, accumulator.value());
}

double stable_nrm2_f64(const double* data, int64_t length) {
    if (data == nullptr || length <= 0) {
        return 0.0;
    }

    double scale = 0.0;
    double sumsq = 1.0;
    for (int64_t i = 0; i < length; ++i) {
        const double value = data[i];
        if (std::isnan(value)) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        if (std::isinf(value)) {
            return std::numeric_limits<double>::infinity();
        }

        const double abs_value = std::fabs(value);
        if (abs_value == 0.0) {
            continue;
        }

        if (scale < abs_value) {
            const double ratio = (scale == 0.0) ? 0.0 : (scale / abs_value);
            sumsq = 1.0 + (sumsq * ratio * ratio);
            scale = abs_value;
        } else {
            const double ratio = abs_value / scale;
            sumsq += ratio * ratio;
        }
    }
    return (scale == 0.0) ? 0.0 : (scale * std::sqrt(sumsq));
}

void scalar_copy_f64(const double* x, double* y, int64_t length) {
    if (x == nullptr || y == nullptr || length <= 0) {
        return;
    }
    std::memmove(y, x, sizeof(double) * static_cast<size_t>(length));
}

void scalar_fill_f64(double value, double* x, int64_t length) {
    if (x == nullptr || length <= 0) {
        return;
    }
    for (int64_t i = 0; i < length; ++i) {
        x[i] = value;
    }
}

void scalar_scal_f64(double alpha, double* x, int64_t length) {
    if (x == nullptr || length <= 0) {
        return;
    }
    for (int64_t i = 0; i < length; ++i) {
        x[i] *= alpha;
    }
}

void scalar_axpy_f64(double alpha, const double* x, double* y, int64_t length) {
    if (x == nullptr || y == nullptr || length <= 0) {
        return;
    }
    for (int64_t i = 0; i < length; ++i) {
        y[i] += alpha * x[i];
    }
}

void scalar_vadd_f64(const double* x, const double* y, double* out, int64_t length) {
    if (x == nullptr || y == nullptr || out == nullptr || length <= 0) {
        return;
    }
    for (int64_t i = 0; i < length; ++i) {
        out[i] = x[i] + y[i];
    }
}

void scalar_vmul_f64(const double* x, const double* y, double* out, int64_t length) {
    if (x == nullptr || y == nullptr || out == nullptr || length <= 0) {
        return;
    }
    for (int64_t i = 0; i < length; ++i) {
        out[i] = x[i] * y[i];
    }
}

#if HALA_NUMERIC_SSE2_INTRINSICS
void sse2_scal_f64(double alpha, double* x, int64_t length) {
    if (x == nullptr || length <= 0) {
        return;
    }

    const __m128d alpha_vec = _mm_set1_pd(alpha);
    int64_t i = 0;
    for (; i + 2 <= length; i += 2) {
        const __m128d x_vec = _mm_loadu_pd(x + i);
        _mm_storeu_pd(x + i, _mm_mul_pd(x_vec, alpha_vec));
    }
    for (; i < length; ++i) {
        x[i] *= alpha;
    }
}

void sse2_axpy_f64(double alpha, const double* x, double* y, int64_t length) {
    if (x == nullptr || y == nullptr || length <= 0) {
        return;
    }
    if (x == y) {
        sse2_scal_f64(alpha + 1.0, y, length);
        return;
    }

    const __m128d alpha_vec = _mm_set1_pd(alpha);
    int64_t i = 0;
    for (; i + 2 <= length; i += 2) {
        const __m128d x_vec = _mm_loadu_pd(x + i);
        const __m128d y_vec = _mm_loadu_pd(y + i);
        const __m128d scaled = _mm_mul_pd(alpha_vec, x_vec);
        _mm_storeu_pd(y + i, _mm_add_pd(y_vec, scaled));
    }
    for (; i < length; ++i) {
        y[i] += alpha * x[i];
    }
}
#endif

#if HALA_NUMERIC_AVX2_INTRINSICS
HALA_NUMERIC_AVX2_TARGET void avx2_scal_f64(double alpha, double* x, int64_t length) {
    if (x == nullptr || length <= 0) {
        return;
    }

    const __m256d alpha_vec = _mm256_set1_pd(alpha);
    int64_t i = 0;
    for (; i + 4 <= length; i += 4) {
        const __m256d x_vec = _mm256_loadu_pd(x + i);
        _mm256_storeu_pd(x + i, _mm256_mul_pd(x_vec, alpha_vec));
    }
    for (; i < length; ++i) {
        x[i] *= alpha;
    }
}

HALA_NUMERIC_AVX2_TARGET void avx2_axpy_f64(double alpha, const double* x, double* y, int64_t length) {
    if (x == nullptr || y == nullptr || length <= 0) {
        return;
    }
    if (x == y) {
        avx2_scal_f64(alpha + 1.0, y, length);
        return;
    }

    const __m256d alpha_vec = _mm256_set1_pd(alpha);
    int64_t i = 0;
    for (; i + 4 <= length; i += 4) {
        const __m256d x_vec = _mm256_loadu_pd(x + i);
        const __m256d y_vec = _mm256_loadu_pd(y + i);
        const __m256d scaled = _mm256_mul_pd(alpha_vec, x_vec);
        _mm256_storeu_pd(y + i, _mm256_add_pd(y_vec, scaled));
    }
    for (; i < length; ++i) {
        y[i] += alpha * x[i];
    }
}
#endif

#if HALA_NUMERIC_NEON_F64_INTRINSICS
void neon_scal_f64(double alpha, double* x, int64_t length) {
    if (x == nullptr || length <= 0) {
        return;
    }

    const float64x2_t alpha_vec = vdupq_n_f64(alpha);
    int64_t i = 0;
    for (; i + 2 <= length; i += 2) {
        const float64x2_t x_vec = vld1q_f64(x + i);
        vst1q_f64(x + i, vmulq_f64(x_vec, alpha_vec));
    }
    for (; i < length; ++i) {
        x[i] *= alpha;
    }
}

void neon_axpy_f64(double alpha, const double* x, double* y, int64_t length) {
    if (x == nullptr || y == nullptr || length <= 0) {
        return;
    }
    if (x == y) {
        neon_scal_f64(alpha + 1.0, y, length);
        return;
    }

    const float64x2_t alpha_vec = vdupq_n_f64(alpha);
    int64_t i = 0;
    for (; i + 2 <= length; i += 2) {
        const float64x2_t x_vec = vld1q_f64(x + i);
        const float64x2_t y_vec = vld1q_f64(y + i);
        vst1q_f64(y + i, vaddq_f64(y_vec, vmulq_f64(alpha_vec, x_vec)));
    }
    for (; i < length; ++i) {
        y[i] += alpha * x[i];
    }
}
#endif

hala_accel_cpu_isa_t resolve_dispatch_isa(hala_accel_cpu_isa_t detected_isa) {
    switch (detected_isa) {
        case HALA_ACCEL_CPU_ISA_AVX512F:
        case HALA_ACCEL_CPU_ISA_AVX2:
#if HALA_NUMERIC_AVX2_INTRINSICS
            return HALA_ACCEL_CPU_ISA_AVX2;
#elif HALA_NUMERIC_SSE2_INTRINSICS
            return HALA_ACCEL_CPU_ISA_SSE2;
#else
            return HALA_ACCEL_CPU_ISA_SCALAR;
#endif
        case HALA_ACCEL_CPU_ISA_SSE2:
#if HALA_NUMERIC_SSE2_INTRINSICS
            return HALA_ACCEL_CPU_ISA_SSE2;
#else
            return HALA_ACCEL_CPU_ISA_SCALAR;
#endif
        case HALA_ACCEL_CPU_ISA_NEON:
#if HALA_NUMERIC_NEON_F64_INTRINSICS
            return HALA_ACCEL_CPU_ISA_NEON;
#else
            return HALA_ACCEL_CPU_ISA_SCALAR;
#endif
        case HALA_ACCEL_CPU_ISA_SCALAR:
        default:
            return HALA_ACCEL_CPU_ISA_SCALAR;
    }
}

hala_numeric_simd_dispatch_t make_dispatch(hala_accel_cpu_isa_t detected_isa) {
    hala_numeric_simd_dispatch_t dispatch = {};
    dispatch.isa = resolve_dispatch_isa(detected_isa);
    dispatch.sum_f64 = stable_sum_f64;
    dispatch.asum_f64 = stable_asum_f64;
    dispatch.dot_f64 = stable_dot_f64;
    dispatch.nrm2_f64 = stable_nrm2_f64;
    dispatch.copy_f64 = scalar_copy_f64;
    dispatch.fill_f64 = scalar_fill_f64;
    dispatch.scal_f64 = scalar_scal_f64;
    dispatch.axpy_f64 = scalar_axpy_f64;
    dispatch.vadd_f64 = scalar_vadd_f64;
    dispatch.vmul_f64 = scalar_vmul_f64;

    switch (dispatch.isa) {
        case HALA_ACCEL_CPU_ISA_AVX2:
#if HALA_NUMERIC_AVX2_INTRINSICS
            dispatch.scal_f64 = avx2_scal_f64;
            dispatch.axpy_f64 = avx2_axpy_f64;
#endif
            break;
        case HALA_ACCEL_CPU_ISA_SSE2:
#if HALA_NUMERIC_SSE2_INTRINSICS
            dispatch.scal_f64 = sse2_scal_f64;
            dispatch.axpy_f64 = sse2_axpy_f64;
#endif
            break;
        case HALA_ACCEL_CPU_ISA_NEON:
#if HALA_NUMERIC_NEON_F64_INTRINSICS
            dispatch.scal_f64 = neon_scal_f64;
            dispatch.axpy_f64 = neon_axpy_f64;
#endif
            break;
        case HALA_ACCEL_CPU_ISA_AVX512F:
        case HALA_ACCEL_CPU_ISA_SCALAR:
        default:
            break;
    }
    return dispatch;
}

const hala_numeric_simd_dispatch_t& scalar_dispatch() {
    static const hala_numeric_simd_dispatch_t dispatch =
        make_dispatch(HALA_ACCEL_CPU_ISA_SCALAR);
    return dispatch;
}

const hala_numeric_simd_dispatch_t& auto_dispatch() {
    static const hala_numeric_simd_dispatch_t dispatch =
        make_dispatch(hala_accel_detect_cpu_isa());
    return dispatch;
}

std::atomic<hala_numeric_simd_mode_t> g_simd_mode(HALA_NUMERIC_SIMD_MODE_AUTO);

}  // namespace

extern "C" HALA_EXPORT hala_accel_cpu_isa_t hala_numeric_active_cpu_isa(void) {
    if (g_simd_mode.load() == HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR) {
        return scalar_dispatch().isa;
    }
    return auto_dispatch().isa;
}

extern "C" HALA_EXPORT hala_numeric_simd_mode_t hala_numeric_get_simd_mode(void) {
    return g_simd_mode.load();
}

extern "C" HALA_EXPORT void hala_numeric_set_simd_mode(hala_numeric_simd_mode_t mode) {
    switch (mode) {
        case HALA_NUMERIC_SIMD_MODE_AUTO:
        case HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR:
            g_simd_mode.store(mode);
            break;
        default:
            g_simd_mode.store(HALA_NUMERIC_SIMD_MODE_AUTO);
            break;
    }
}

extern "C" HALA_EXPORT const hala_numeric_simd_dispatch_t* hala_numeric_get_simd_dispatch(void) {
    if (g_simd_mode.load() == HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR) {
        return &scalar_dispatch();
    }
    return &auto_dispatch();
}
