/**
 * hala_dtype.c - Data type system implementation
 */
#define HALA_BUILDING
#include "hala_dtype.h"
#include <string.h>
#include <math.h>

/* ── Size table ─────────────────────────────────────────────────── */
static const size_t dtype_sizes[HALA_DTYPE_COUNT] = {
    [HALA_F32]  = sizeof(float),
    [HALA_F64]  = sizeof(double),
    [HALA_C64]  = sizeof(hala_complex64_t),
    [HALA_C128] = sizeof(hala_complex128_t),
    [HALA_I32]  = sizeof(int32_t),
    [HALA_I64]  = sizeof(int64_t),
    [HALA_U8]   = sizeof(uint8_t),
    [HALA_BOOL] = sizeof(uint8_t),
};

static const char* dtype_names[HALA_DTYPE_COUNT] = {
    [HALA_F32]  = "float32",
    [HALA_F64]  = "float64",
    [HALA_C64]  = "complex64",
    [HALA_C128] = "complex128",
    [HALA_I32]  = "int32",
    [HALA_I64]  = "int64",
    [HALA_U8]   = "uint8",
    [HALA_BOOL] = "bool",
};

size_t hala_dtype_size(hala_dtype_t dtype) {
    if (dtype >= 0 && dtype < HALA_DTYPE_COUNT)
        return dtype_sizes[dtype];
    return 0;
}

const char* hala_dtype_name(hala_dtype_t dtype) {
    if (dtype >= 0 && dtype < HALA_DTYPE_COUNT)
        return dtype_names[dtype];
    return "unknown";
}

bool hala_dtype_is_float(hala_dtype_t dtype) {
    return dtype == HALA_F32 || dtype == HALA_F64;
}

bool hala_dtype_is_complex(hala_dtype_t dtype) {
    return dtype == HALA_C64 || dtype == HALA_C128;
}

bool hala_dtype_is_integer(hala_dtype_t dtype) {
    return dtype == HALA_I32 || dtype == HALA_I64 || dtype == HALA_U8 || dtype == HALA_BOOL;
}

/* ── Type promotion table ───────────────────────────────────────── */
/*
 * Promotion rules (numpy-like):
 *   bool < u8 < i32 < i64 < f32 < f64
 *   complex: c64 = f32+f32, c128 = f64+f64
 *   any_float + complex -> complex
 *   i64 + f32 -> f64 (to avoid precision loss)
 */
hala_dtype_t hala_dtype_promote(hala_dtype_t a, hala_dtype_t b) {
    if (a == b) return a;

    /* Complex promotion */
    if (a == HALA_C128 || b == HALA_C128) return HALA_C128;
    if (a == HALA_C64 || b == HALA_C64) {
        if (a == HALA_F64 || b == HALA_F64) return HALA_C128;
        if (a == HALA_I64 || b == HALA_I64) return HALA_C128;
        return HALA_C64;
    }

    /* Float promotion */
    if (a == HALA_F64 || b == HALA_F64) return HALA_F64;
    if (a == HALA_F32 || b == HALA_F32) {
        /* i64 + f32 -> f64 to preserve precision */
        if (a == HALA_I64 || b == HALA_I64) return HALA_F64;
        return HALA_F32;
    }

    /* Integer promotion */
    if (a == HALA_I64 || b == HALA_I64) return HALA_I64;
    if (a == HALA_I32 || b == HALA_I32) return HALA_I32;
    if (a == HALA_U8  || b == HALA_U8)  return HALA_U8;

    return HALA_F64; /* fallback */
}

/* ── Helper: read value as double ───────────────────────────────── */
static double read_as_f64(const void* ptr, hala_dtype_t dtype) {
    switch (dtype) {
        case HALA_F32:  return (double)(*(const float*)ptr);
        case HALA_F64:  return *(const double*)ptr;
        case HALA_I32:  return (double)(*(const int32_t*)ptr);
        case HALA_I64:  return (double)(*(const int64_t*)ptr);
        case HALA_U8:   return (double)(*(const uint8_t*)ptr);
        case HALA_BOOL: return (double)(*(const uint8_t*)ptr);
        case HALA_C64:  return (double)((const hala_complex64_t*)ptr)->real;
        case HALA_C128: return ((const hala_complex128_t*)ptr)->real;
        default: return 0.0;
    }
}

static void write_from_f64(void* ptr, hala_dtype_t dtype, double val) {
    switch (dtype) {
        case HALA_F32:  *(float*)ptr    = (float)val; break;
        case HALA_F64:  *(double*)ptr   = val; break;
        case HALA_I32:  *(int32_t*)ptr  = (int32_t)val; break;
        case HALA_I64:  *(int64_t*)ptr  = (int64_t)val; break;
        case HALA_U8:   *(uint8_t*)ptr  = (uint8_t)val; break;
        case HALA_BOOL: *(uint8_t*)ptr  = (val != 0.0) ? 1 : 0; break;
        case HALA_C64:  ((hala_complex64_t*)ptr)->real  = (float)val;
                        ((hala_complex64_t*)ptr)->imag  = 0.0f; break;
        case HALA_C128: ((hala_complex128_t*)ptr)->real = val;
                        ((hala_complex128_t*)ptr)->imag = 0.0; break;
        default: break;
    }
}

/* ── Buffer casting ─────────────────────────────────────────────── */
hala_status_t hala_cast_buffer(
    const void* src, hala_dtype_t src_dtype,
    void* dst, hala_dtype_t dst_dtype,
    int64_t count)
{
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    if (src_dtype == dst_dtype) {
        memcpy(dst, src, (size_t)count * hala_dtype_size(src_dtype));
        return HALA_OK;
    }

    size_t src_sz = hala_dtype_size(src_dtype);
    size_t dst_sz = hala_dtype_size(dst_dtype);
    const uint8_t* sp = (const uint8_t*)src;
    uint8_t* dp = (uint8_t*)dst;

    for (int64_t i = 0; i < count; i++) {
        double val = read_as_f64(sp + i * src_sz, src_dtype);
        write_from_f64(dp + i * dst_sz, dst_dtype, val);
    }
    return HALA_OK;
}
