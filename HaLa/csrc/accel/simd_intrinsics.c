#include "simd_intrinsics.h"
#include <string.h>

static hala_simd_capabilities_t g_simd_caps = {0};
static bool g_simd_caps_initialized = false;

hala_simd_capabilities_t hala_simd_detect_capabilities(void) {
    if (g_simd_caps_initialized) {
        return g_simd_caps;
    }

    memset(&g_simd_caps, 0, sizeof(hala_simd_capabilities_t));

    hala_accel_cpu_isa_t isa = hala_accel_detect_cpu_isa();
    g_simd_caps.best_isa = isa;

#ifdef HALA_SIMD_X86
    g_simd_caps.has_sse2 = (isa >= HALA_ACCEL_CPU_ISA_SSE2);
    g_simd_caps.has_avx2 = (isa >= HALA_ACCEL_CPU_ISA_AVX2);
    g_simd_caps.has_avx512f = (isa >= HALA_ACCEL_CPU_ISA_AVX512F);

#ifdef __SSE3__
    g_simd_caps.has_sse3 = true;
#endif
#ifdef __SSSE3__
    g_simd_caps.has_ssse3 = true;
#endif
#ifdef __SSE4_1__
    g_simd_caps.has_sse41 = true;
#endif
#ifdef __SSE4_2__
    g_simd_caps.has_sse42 = true;
#endif
#ifdef __AVX__
    g_simd_caps.has_avx = true;
#endif
#ifdef __FMA__
    g_simd_caps.has_fma = true;
#endif
#ifdef __AVX512DQ__
    g_simd_caps.has_avx512dq = true;
#endif
#ifdef __AVX512BW__
    g_simd_caps.has_avx512bw = true;
#endif
#endif

#ifdef HALA_SIMD_NEON
    g_simd_caps.has_neon = true;
#endif

    g_simd_caps_initialized = true;
    return g_simd_caps;
}

const char* hala_simd_capabilities_string(void) {
    hala_simd_capabilities_t caps = hala_simd_detect_capabilities();

    if (caps.has_avx512f) return "AVX-512";
    if (caps.has_avx2) return "AVX2";
    if (caps.has_avx) return "AVX";
    if (caps.has_sse42) return "SSE4.2";
    if (caps.has_sse41) return "SSE4.1";
    if (caps.has_ssse3) return "SSSE3";
    if (caps.has_sse3) return "SSE3";
    if (caps.has_sse2) return "SSE2";
    if (caps.has_neon) return "NEON";
    return "Scalar";
}

void hala_simd_add_f32(const float* a, const float* b, float* c, size_t n) {
    if (!a || !b || !c || n == 0) return;

    hala_simd_capabilities_t caps = hala_simd_detect_capabilities();

#ifdef HALA_SIMD_AVX512
    if (caps.has_avx512f) {
        hala_simd_add_f32_avx512(a, b, c, n);
        return;
    }
#endif

#ifdef HALA_SIMD_AVX2
    if (caps.has_avx2) {
        hala_simd_add_f32_avx2(a, b, c, n);
        return;
    }
#endif

#ifdef HALA_SIMD_NEON
    if (caps.has_neon) {
        hala_simd_add_f32_neon(a, b, c, n);
        return;
    }
#endif

    for (size_t i = 0; i < n; ++i) {
        c[i] = a[i] + b[i];
    }
}

void hala_simd_mul_f32(const float* a, const float* b, float* c, size_t n) {
    if (!a || !b || !c || n == 0) return;

    hala_simd_capabilities_t caps = hala_simd_detect_capabilities();

#ifdef HALA_SIMD_AVX512
    if (caps.has_avx512f) {
        hala_simd_mul_f32_avx512(a, b, c, n);
        return;
    }
#endif

#ifdef HALA_SIMD_AVX2
    if (caps.has_avx2) {
        hala_simd_mul_f32_avx2(a, b, c, n);
        return;
    }
#endif

#ifdef HALA_SIMD_NEON
    if (caps.has_neon) {
        hala_simd_mul_f32_neon(a, b, c, n);
        return;
    }
#endif

    for (size_t i = 0; i < n; ++i) {
        c[i] = a[i] * b[i];
    }
}

float hala_simd_dot_f32(const float* a, const float* b, size_t n) {
    if (!a || !b || n == 0) return 0.0f;

    hala_simd_capabilities_t caps = hala_simd_detect_capabilities();

#ifdef HALA_SIMD_AVX512
    if (caps.has_avx512f) {
        return hala_simd_dot_f32_avx512(a, b, n);
    }
#endif

#ifdef HALA_SIMD_AVX2
    if (caps.has_avx2) {
        return hala_simd_dot_f32_avx2(a, b, n);
    }
#endif

#ifdef HALA_SIMD_NEON
    if (caps.has_neon) {
        return hala_simd_dot_f32_neon(a, b, n);
    }
#endif

    float sum = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        sum += a[i] * b[i];
    }
    return sum;
}

void hala_simd_add_f64(const double* a, const double* b, double* c, size_t n) {
    if (!a || !b || !c || n == 0) return;

    for (size_t i = 0; i < n; ++i) {
        c[i] = a[i] + b[i];
    }
}

void hala_simd_mul_f64(const double* a, const double* b, double* c, size_t n) {
    if (!a || !b || !c || n == 0) return;

    for (size_t i = 0; i < n; ++i) {
        c[i] = a[i] * b[i];
    }
}

double hala_simd_dot_f64(const double* a, const double* b, size_t n) {
    if (!a || !b || n == 0) return 0.0;

    double sum = 0.0;
    for (size_t i = 0; i < n; ++i) {
        sum += a[i] * b[i];
    }
    return sum;
}
