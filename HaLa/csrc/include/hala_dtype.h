/**
 * hala_dtype.h - Data type system for HaLa arrays
 */
#ifndef HALA_DTYPE_H
#define HALA_DTYPE_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Data types ─────────────────────────────────────────────────── */
typedef enum {
    HALA_F32  = 0,   /* float32  */
    HALA_F64  = 1,   /* float64  */
    HALA_C64  = 2,   /* complex64  (2x float32) */
    HALA_C128 = 3,   /* complex128 (2x float64) */
    HALA_I32  = 4,   /* int32   */
    HALA_I64  = 5,   /* int64   */
    HALA_U8   = 6,   /* uint8   */
    HALA_BOOL = 7,   /* bool    */
    HALA_DTYPE_COUNT = 8
} hala_dtype_t;

/* Legacy dtype spellings kept as compatibility aliases for older native modules. */
#ifndef HALA_FLOAT32
#define HALA_FLOAT32 HALA_F32
#endif
#ifndef HALA_FLOAT64
#define HALA_FLOAT64 HALA_F64
#endif

/* ── Complex types ──────────────────────────────────────────────── */
typedef struct { float  real, imag; } hala_complex64_t;
typedef struct { double real, imag; } hala_complex128_t;

/* ── Dtype info ─────────────────────────────────────────────────── */
HALA_EXPORT size_t      hala_dtype_size(hala_dtype_t dtype);
HALA_EXPORT const char* hala_dtype_name(hala_dtype_t dtype);
HALA_EXPORT bool        hala_dtype_is_float(hala_dtype_t dtype);
HALA_EXPORT bool        hala_dtype_is_complex(hala_dtype_t dtype);
HALA_EXPORT bool        hala_dtype_is_integer(hala_dtype_t dtype);
HALA_EXPORT hala_dtype_t hala_dtype_promote(hala_dtype_t a, hala_dtype_t b);

/* ── Type casting ───────────────────────────────────────────────── */
HALA_EXPORT hala_status_t hala_cast_buffer(
    const void* src, hala_dtype_t src_dtype,
    void* dst, hala_dtype_t dst_dtype,
    int64_t count
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DTYPE_H */
