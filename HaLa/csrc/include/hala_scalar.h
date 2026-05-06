/**
 * hala_scalar.h - Scalar, Precision Family & Number Domain Governance
 *
 * Document: HaLa-PLAN-02, Topic 04
 * Frozen assets: scalar family, promotion matrix, domain tag,
 *                print symbol, serialization name.
 *
 * Integer, float, complex, high-precision, interval and rational
 * mixed-computation semantics are defined once here.  No solver,
 * binding layer or format codec may define private type-promotion
 * rules.
 *
 * Upstream: runtime, ABI
 * Downstream: containers, numeric core, stats, optim, symbol bridge, GPU
 */
#ifndef HALA_SCALAR_H
#define HALA_SCALAR_H

#include "hala_platform.h"
#include "hala_dtype.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Extended Scalar Type Enum
 *
 *  Extends hala_dtype_t with high-precision, interval, rational
 *  and half-precision types needed by the full 25-direction stack.
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    /* ── Standard types (match hala_dtype_t values) ── */
    HALA_SCALAR_F32     = 0,
    HALA_SCALAR_F64     = 1,
    HALA_SCALAR_C64     = 2,
    HALA_SCALAR_C128    = 3,
    HALA_SCALAR_I32     = 4,
    HALA_SCALAR_I64     = 5,
    HALA_SCALAR_U8      = 6,
    HALA_SCALAR_BOOL    = 7,

    /* ── Extended integer types ── */
    HALA_SCALAR_I8      = 8,
    HALA_SCALAR_I16     = 9,
    HALA_SCALAR_U16     = 10,
    HALA_SCALAR_U32     = 11,
    HALA_SCALAR_U64     = 12,

    /* ── Half precision ── */
    HALA_SCALAR_F16     = 13,   /**< IEEE 754 half-precision           */
    HALA_SCALAR_BF16    = 14,   /**< Brain floating point              */

    /* ── High precision ── */
    HALA_SCALAR_F128    = 15,   /**< Quad precision (software)         */
    HALA_SCALAR_C256    = 16,   /**< Complex quad (2x f128)            */

    /* ── Interval arithmetic ── */
    HALA_SCALAR_IF32    = 17,   /**< Interval [lo, hi] of f32          */
    HALA_SCALAR_IF64    = 18,   /**< Interval [lo, hi] of f64          */

    /* ── Rational ── */
    HALA_SCALAR_RAT64   = 19,   /**< Rational p/q with int32 p,q       */
    HALA_SCALAR_RAT128  = 20,   /**< Rational p/q with int64 p,q       */

    /* ── Index types ── */
    HALA_SCALAR_IDX32   = 21,   /**< 32-bit index (for sparse)         */
    HALA_SCALAR_IDX64   = 22,   /**< 64-bit index (for sparse)         */

    HALA_SCALAR_COUNT   = 23,
} hala_scalar_type_t;

/* ════════════════════════════════════════════════════════════════════
 *  2. Number Domain Tags
 *
 *  Every scalar type belongs to exactly one number domain.
 *  Domain tags drive promotion rules and validation.
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_DOMAIN_TAG_BOOLEAN   = 0,  /**< {true, false}                 */
    HALA_DOMAIN_TAG_NATURAL   = 1,  /**< Non-negative integers         */
    HALA_DOMAIN_TAG_INTEGER   = 2,  /**< Signed integers               */
    HALA_DOMAIN_TAG_RATIONAL  = 3,  /**< Exact rationals               */
    HALA_DOMAIN_TAG_REAL      = 4,  /**< Real floating point           */
    HALA_DOMAIN_TAG_COMPLEX   = 5,  /**< Complex floating point        */
    HALA_DOMAIN_TAG_INTERVAL  = 6,  /**< Interval arithmetic           */
    HALA_DOMAIN_TAG_INDEX     = 7,  /**< Array/sparse index            */
} hala_domain_tag_t;

/* ════════════════════════════════════════════════════════════════════
 *  3. Scalar Family Descriptor
 *
 *  Complete metadata for each scalar type: size, alignment, domain,
 *  print symbol, serialization name, C/Rust/Python type strings.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_scalar_type_t type;
    hala_domain_tag_t  domain;
    uint32_t           size;          /**< sizeof in bytes               */
    uint32_t           alignment;     /**< alignof in bytes              */
    uint8_t            is_signed;     /**< 1 if signed                   */
    uint8_t            is_float;      /**< 1 if floating point           */
    uint8_t            is_complex;    /**< 1 if complex                  */
    uint8_t            is_integer;    /**< 1 if integer family           */
    const char*        name;          /**< Canonical name: "float32"     */
    const char*        short_name;    /**< Short: "f32"                  */
    const char*        print_symbol;  /**< For display: "R" "C" "Z" etc  */
    const char*        serial_name;   /**< Serialization key             */
    const char*        c_type;        /**< C type string                 */
    const char*        rust_type;     /**< Rust type string              */
    const char*        numpy_str;     /**< NumPy dtype string            */
} hala_scalar_desc_t;

/** Get descriptor for a scalar type. Thread-safe. */
HALA_EXPORT const hala_scalar_desc_t* hala_scalar_info(
    hala_scalar_type_t type);

/** Get descriptor count. */
HALA_EXPORT int hala_scalar_type_count(void);

/** Get domain tag name. Thread-safe. */
HALA_EXPORT const char* hala_domain_tag_name(hala_domain_tag_t tag);

/** Get domain tag for a scalar type. */
HALA_EXPORT hala_domain_tag_t hala_scalar_domain(hala_scalar_type_t type);

/* ════════════════════════════════════════════════════════════════════
 *  4. Promotion Matrix
 *
 *  Unified type promotion rules.  Given two scalar types, returns
 *  the result type.  This is the SINGLE source of truth for all
 *  25 directions.
 * ════════════════════════════════════════════════════════════════════ */

/**
 * Promote two scalar types to a common type.
 * Rules:
 *   bool < u8 < i8 < i16 < i32 < i64 < f32 < f64 < f128
 *   complex: c64 = f32+f32, c128 = f64+f64, c256 = f128+f128
 *   any_real + complex -> complex of max precision
 *   integer + float -> float (i64+f32 -> f64 to avoid precision loss)
 *   interval + real -> interval of max precision
 *   rational + integer -> rational
 *   rational + float -> float (lossy, emits warning)
 */
HALA_EXPORT hala_scalar_type_t hala_scalar_promote(
    hala_scalar_type_t a,
    hala_scalar_type_t b);

/**
 * Check if type `from` can be safely cast to type `to` without
 * data loss.  Returns true if safe.
 */
HALA_EXPORT bool hala_scalar_can_safe_cast(
    hala_scalar_type_t from,
    hala_scalar_type_t to);

/**
 * Check if type `from` can be cast to `to` at all (possibly lossy).
 */
HALA_EXPORT bool hala_scalar_can_cast(
    hala_scalar_type_t from,
    hala_scalar_type_t to);

/**
 * Convert a single scalar value from one type to another.
 * Returns HALA_OK on success, HALA_ERR_DTYPE if incompatible.
 */
HALA_EXPORT hala_status_t hala_scalar_convert(
    const void*        src,
    hala_scalar_type_t src_type,
    void*              dst,
    hala_scalar_type_t dst_type);

/* ════════════════════════════════════════════════════════════════════
 *  5. Scalar Arithmetic Helpers
 * ════════════════════════════════════════════════════════════════════ */

/** Interval type (f64 bounds). */
typedef struct {
    double lo;
    double hi;
} hala_interval_f64_t;

/** Interval type (f32 bounds). */
typedef struct {
    float lo;
    float hi;
} hala_interval_f32_t;

/** Rational type (32-bit). */
typedef struct {
    int32_t num;
    int32_t den;
} hala_rational32_t;

/** Rational type (64-bit). */
typedef struct {
    int64_t num;
    int64_t den;
} hala_rational64_t;

/** Half-precision storage (16-bit). */
typedef uint16_t hala_float16_t;
typedef uint16_t hala_bfloat16_t;

/** Convert f32 to f16. */
HALA_EXPORT hala_float16_t hala_f32_to_f16(float val);

/** Convert f16 to f32. */
HALA_EXPORT float hala_f16_to_f32(hala_float16_t val);

/** Convert f32 to bf16. */
HALA_EXPORT hala_bfloat16_t hala_f32_to_bf16(float val);

/** Convert bf16 to f32. */
HALA_EXPORT float hala_bf16_to_f32(hala_bfloat16_t val);

/** Normalize a rational (reduce to lowest terms). */
HALA_EXPORT hala_rational32_t hala_rat32_normalize(hala_rational32_t r);
HALA_EXPORT hala_rational64_t hala_rat64_normalize(hala_rational64_t r);

/** Convert rational to double. */
HALA_EXPORT double hala_rat32_to_f64(hala_rational32_t r);
HALA_EXPORT double hala_rat64_to_f64(hala_rational64_t r);

/* ════════════════════════════════════════════════════════════════════
 *  6. Compatibility bridge: hala_dtype_t <-> hala_scalar_type_t
 * ════════════════════════════════════════════════════════════════════ */

/** Convert legacy dtype to scalar type. */
HALA_EXPORT hala_scalar_type_t hala_dtype_to_scalar(hala_dtype_t dtype);

/** Convert scalar type to legacy dtype. Returns -1 if no mapping. */
HALA_EXPORT hala_dtype_t hala_scalar_to_dtype(hala_scalar_type_t stype);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SCALAR_H */
