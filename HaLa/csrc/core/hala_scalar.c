/**
 * hala_scalar.c - Scalar, Precision Family & Number Domain Implementation
 *
 * Document: HaLa-PLAN-02, Topic 04
 */
#define HALA_BUILDING
#include "hala_scalar.h"
#include "hala_memory.h"

#include <string.h>
#include <math.h>

/* ================================================================
 *  1. Scalar Family Descriptor Table
 * ================================================================ */

static const hala_scalar_desc_t g_scalar_table[HALA_SCALAR_COUNT] = {
    /* HALA_SCALAR_F32 */
    { HALA_SCALAR_F32, HALA_DOMAIN_TAG_REAL, 4, 4, 1, 1, 0, 0,
      "float32", "f32", "R", "f32", "float", "f32", "float32" },
    /* HALA_SCALAR_F64 */
    { HALA_SCALAR_F64, HALA_DOMAIN_TAG_REAL, 8, 8, 1, 1, 0, 0,
      "float64", "f64", "R", "f64", "double", "f64", "float64" },
    /* HALA_SCALAR_C64 */
    { HALA_SCALAR_C64, HALA_DOMAIN_TAG_COMPLEX, 8, 4, 1, 1, 1, 0,
      "complex64", "c64", "C", "c64", "hala_complex64_t", "(f32,f32)", "complex64" },
    /* HALA_SCALAR_C128 */
    { HALA_SCALAR_C128, HALA_DOMAIN_TAG_COMPLEX, 16, 8, 1, 1, 1, 0,
      "complex128", "c128", "C", "c128", "hala_complex128_t", "(f64,f64)", "complex128" },
    /* HALA_SCALAR_I32 */
    { HALA_SCALAR_I32, HALA_DOMAIN_TAG_INTEGER, 4, 4, 1, 0, 0, 1,
      "int32", "i32", "Z", "i32", "int32_t", "i32", "int32" },
    /* HALA_SCALAR_I64 */
    { HALA_SCALAR_I64, HALA_DOMAIN_TAG_INTEGER, 8, 8, 1, 0, 0, 1,
      "int64", "i64", "Z", "i64", "int64_t", "i64", "int64" },
    /* HALA_SCALAR_U8 */
    { HALA_SCALAR_U8, HALA_DOMAIN_TAG_NATURAL, 1, 1, 0, 0, 0, 1,
      "uint8", "u8", "N", "u8", "uint8_t", "u8", "uint8" },
    /* HALA_SCALAR_BOOL */
    { HALA_SCALAR_BOOL, HALA_DOMAIN_TAG_BOOLEAN, 1, 1, 0, 0, 0, 0,
      "bool", "bool", "B", "bool", "_Bool", "bool", "bool" },
    /* HALA_SCALAR_I8 */
    { HALA_SCALAR_I8, HALA_DOMAIN_TAG_INTEGER, 1, 1, 1, 0, 0, 1,
      "int8", "i8", "Z", "i8", "int8_t", "i8", "int8" },
    /* HALA_SCALAR_I16 */
    { HALA_SCALAR_I16, HALA_DOMAIN_TAG_INTEGER, 2, 2, 1, 0, 0, 1,
      "int16", "i16", "Z", "i16", "int16_t", "i16", "int16" },
    /* HALA_SCALAR_U16 */
    { HALA_SCALAR_U16, HALA_DOMAIN_TAG_NATURAL, 2, 2, 0, 0, 0, 1,
      "uint16", "u16", "N", "u16", "uint16_t", "u16", "uint16" },
    /* HALA_SCALAR_U32 */
    { HALA_SCALAR_U32, HALA_DOMAIN_TAG_NATURAL, 4, 4, 0, 0, 0, 1,
      "uint32", "u32", "N", "u32", "uint32_t", "u32", "uint32" },
    /* HALA_SCALAR_U64 */
    { HALA_SCALAR_U64, HALA_DOMAIN_TAG_NATURAL, 8, 8, 0, 0, 0, 1,
      "uint64", "u64", "N", "u64", "uint64_t", "u64", "uint64" },
    /* HALA_SCALAR_F16 */
    { HALA_SCALAR_F16, HALA_DOMAIN_TAG_REAL, 2, 2, 1, 1, 0, 0,
      "float16", "f16", "R", "f16", "uint16_t", "f16", "float16" },
    /* HALA_SCALAR_BF16 */
    { HALA_SCALAR_BF16, HALA_DOMAIN_TAG_REAL, 2, 2, 1, 1, 0, 0,
      "bfloat16", "bf16", "R", "bf16", "uint16_t", "bf16", "bfloat16" },
    /* HALA_SCALAR_F128 */
    { HALA_SCALAR_F128, HALA_DOMAIN_TAG_REAL, 16, 16, 1, 1, 0, 0,
      "float128", "f128", "R", "f128", "long double", "f128", "float128" },
    /* HALA_SCALAR_C256 */
    { HALA_SCALAR_C256, HALA_DOMAIN_TAG_COMPLEX, 32, 16, 1, 1, 1, 0,
      "complex256", "c256", "C", "c256", "long double[2]", "(f128,f128)", "complex256" },
    /* HALA_SCALAR_IF32 */
    { HALA_SCALAR_IF32, HALA_DOMAIN_TAG_INTERVAL, 8, 4, 1, 1, 0, 0,
      "interval_f32", "if32", "I", "if32", "hala_interval_f32_t", "(f32,f32)", "interval_f32" },
    /* HALA_SCALAR_IF64 */
    { HALA_SCALAR_IF64, HALA_DOMAIN_TAG_INTERVAL, 16, 8, 1, 1, 0, 0,
      "interval_f64", "if64", "I", "if64", "hala_interval_f64_t", "(f64,f64)", "interval_f64" },
    /* HALA_SCALAR_RAT64 */
    { HALA_SCALAR_RAT64, HALA_DOMAIN_TAG_RATIONAL, 8, 4, 1, 0, 0, 0,
      "rational32", "rat32", "Q", "rat32", "hala_rational32_t", "(i32,i32)", "rational32" },
    /* HALA_SCALAR_RAT128 */
    { HALA_SCALAR_RAT128, HALA_DOMAIN_TAG_RATIONAL, 16, 8, 1, 0, 0, 0,
      "rational64", "rat64", "Q", "rat64", "hala_rational64_t", "(i64,i64)", "rational64" },
    /* HALA_SCALAR_IDX32 */
    { HALA_SCALAR_IDX32, HALA_DOMAIN_TAG_INDEX, 4, 4, 0, 0, 0, 1,
      "index32", "idx32", "N", "idx32", "uint32_t", "u32", "uint32" },
    /* HALA_SCALAR_IDX64 */
    { HALA_SCALAR_IDX64, HALA_DOMAIN_TAG_INDEX, 8, 8, 0, 0, 0, 1,
      "index64", "idx64", "N", "idx64", "uint64_t", "u64", "uint64" },
};

HALA_EXPORT const hala_scalar_desc_t* hala_scalar_info(hala_scalar_type_t type) {
    if ((int)type < 0 || (int)type >= HALA_SCALAR_COUNT) return NULL;
    return &g_scalar_table[(int)type];
}

HALA_EXPORT int hala_scalar_type_count(void) { return HALA_SCALAR_COUNT; }

static const char* g_domain_tag_names[] = {
    "boolean", "natural", "integer", "rational",
    "real", "complex", "interval", "index"
};

HALA_EXPORT const char* hala_domain_tag_name(hala_domain_tag_t tag) {
    if ((int)tag >= 0 && (int)tag <= 7) return g_domain_tag_names[(int)tag];
    return "unknown";
}

HALA_EXPORT hala_domain_tag_t hala_scalar_domain(hala_scalar_type_t type) {
    const hala_scalar_desc_t* d = hala_scalar_info(type);
    return d ? d->domain : HALA_DOMAIN_TAG_REAL;
}

/* ================================================================
 *  2. Promotion Matrix
 * ================================================================ */

/* Priority rank for promotion (higher = wider type) */
static int scalar_rank(hala_scalar_type_t t) {
    switch (t) {
        case HALA_SCALAR_BOOL:  return 0;
        case HALA_SCALAR_U8:    return 1;
        case HALA_SCALAR_I8:    return 2;
        case HALA_SCALAR_U16:   return 3;
        case HALA_SCALAR_I16:   return 4;
        case HALA_SCALAR_U32:   return 5;
        case HALA_SCALAR_I32:   return 6;
        case HALA_SCALAR_U64:   return 7;
        case HALA_SCALAR_I64:   return 8;
        case HALA_SCALAR_F16:   return 10;
        case HALA_SCALAR_BF16:  return 11;
        case HALA_SCALAR_F32:   return 12;
        case HALA_SCALAR_F64:   return 14;
        case HALA_SCALAR_F128:  return 16;
        case HALA_SCALAR_C64:   return 20;
        case HALA_SCALAR_C128:  return 22;
        case HALA_SCALAR_C256:  return 24;
        case HALA_SCALAR_IF32:  return 30;
        case HALA_SCALAR_IF64:  return 32;
        case HALA_SCALAR_RAT64: return 40;
        case HALA_SCALAR_RAT128:return 42;
        case HALA_SCALAR_IDX32: return 5;
        case HALA_SCALAR_IDX64: return 7;
        default:                return -1;
    }
}

static hala_scalar_type_t real_for_complex(hala_scalar_type_t c) {
    switch (c) {
        case HALA_SCALAR_C64:  return HALA_SCALAR_F32;
        case HALA_SCALAR_C128: return HALA_SCALAR_F64;
        case HALA_SCALAR_C256: return HALA_SCALAR_F128;
        default:               return HALA_SCALAR_F64;
    }
}

static hala_scalar_type_t complex_for_real(hala_scalar_type_t r) {
    switch (r) {
        case HALA_SCALAR_F16:
        case HALA_SCALAR_BF16:
        case HALA_SCALAR_F32:  return HALA_SCALAR_C64;
        case HALA_SCALAR_F64:  return HALA_SCALAR_C128;
        case HALA_SCALAR_F128: return HALA_SCALAR_C256;
        default:               return HALA_SCALAR_C128;
    }
}

HALA_EXPORT hala_scalar_type_t hala_scalar_promote(
    hala_scalar_type_t a, hala_scalar_type_t b)
{
    if (a == b) return a;

    const hala_scalar_desc_t* da = hala_scalar_info(a);
    const hala_scalar_desc_t* db = hala_scalar_info(b);
    if (!da || !db) return HALA_SCALAR_F64;

    /* Index types promote like their unsigned integer equivalents */
    if (a == HALA_SCALAR_IDX32) a = HALA_SCALAR_U32;
    if (a == HALA_SCALAR_IDX64) a = HALA_SCALAR_U64;
    if (b == HALA_SCALAR_IDX32) b = HALA_SCALAR_U32;
    if (b == HALA_SCALAR_IDX64) b = HALA_SCALAR_U64;
    if (a == b) return a;

    /* Complex promotion */
    if (da->is_complex || db->is_complex) {
        hala_scalar_type_t ra = da->is_complex ? real_for_complex(a) : a;
        hala_scalar_type_t rb = db->is_complex ? real_for_complex(b) : b;
        /* Promote the real parts, then complexify */
        hala_scalar_type_t rp = hala_scalar_promote(ra, rb);
        return complex_for_real(rp);
    }

    /* Interval promotion */
    if (da->domain == HALA_DOMAIN_TAG_INTERVAL || db->domain == HALA_DOMAIN_TAG_INTERVAL) {
        if (scalar_rank(a) >= scalar_rank(HALA_SCALAR_F64) ||
            scalar_rank(b) >= scalar_rank(HALA_SCALAR_F64))
            return HALA_SCALAR_IF64;
        return HALA_SCALAR_IF32;
    }

    /* Rational promotion */
    if (da->domain == HALA_DOMAIN_TAG_RATIONAL || db->domain == HALA_DOMAIN_TAG_RATIONAL) {
        /* rational + float -> float (lossy) */
        if (da->is_float || db->is_float) {
            int ra = scalar_rank(a), rb = scalar_rank(b);
            return ra > rb ? a : b;
        }
        /* rational + integer -> rational */
        if (a == HALA_SCALAR_RAT128 || b == HALA_SCALAR_RAT128) return HALA_SCALAR_RAT128;
        return HALA_SCALAR_RAT64;
    }

    /* Float + integer -> float (with precision guard) */
    if ((da->is_float && db->is_integer) || (da->is_integer && db->is_float)) {
        hala_scalar_type_t ft = da->is_float ? a : b;
        hala_scalar_type_t it = da->is_integer ? a : b;
        /* i64/u64 + f32 -> f64 to avoid precision loss */
        if ((it == HALA_SCALAR_I64 || it == HALA_SCALAR_U64) &&
            (ft == HALA_SCALAR_F32 || ft == HALA_SCALAR_F16 || ft == HALA_SCALAR_BF16))
            return HALA_SCALAR_F64;
        /* u32/i32 + f16/bf16 -> f32 */
        if ((it == HALA_SCALAR_I32 || it == HALA_SCALAR_U32) &&
            (ft == HALA_SCALAR_F16 || ft == HALA_SCALAR_BF16))
            return HALA_SCALAR_F32;
        return ft;
    }

    /* Same-family: pick wider */
    int ra = scalar_rank(a), rb = scalar_rank(b);
    return ra >= rb ? a : b;
}

HALA_EXPORT bool hala_scalar_can_safe_cast(
    hala_scalar_type_t from, hala_scalar_type_t to)
{
    if (from == to) return true;
    /* Safe if promotion of (from, to) == to */
    return hala_scalar_promote(from, to) == to;
}

HALA_EXPORT bool hala_scalar_can_cast(
    hala_scalar_type_t from, hala_scalar_type_t to)
{
    /* Can always cast between numeric types (possibly lossy) */
    const hala_scalar_desc_t* df = hala_scalar_info(from);
    const hala_scalar_desc_t* dt = hala_scalar_info(to);
    if (!df || !dt) return false;
    /* Cannot cast complex to non-complex (would lose imaginary) */
    if (df->is_complex && !dt->is_complex) return false;
    return true;
}

/* ================================================================
 *  3. Scalar Conversion
 * ================================================================ */

static double read_scalar_f64(const void* ptr, hala_scalar_type_t type) {
    switch (type) {
        case HALA_SCALAR_BOOL:  return (double)(*(const uint8_t*)ptr != 0);
        case HALA_SCALAR_U8:    return (double)*(const uint8_t*)ptr;
        case HALA_SCALAR_I8:    return (double)*(const int8_t*)ptr;
        case HALA_SCALAR_U16:   return (double)*(const uint16_t*)ptr;
        case HALA_SCALAR_I16:   return (double)*(const int16_t*)ptr;
        case HALA_SCALAR_U32:   return (double)*(const uint32_t*)ptr;
        case HALA_SCALAR_I32:   return (double)*(const int32_t*)ptr;
        case HALA_SCALAR_U64:   return (double)*(const uint64_t*)ptr;
        case HALA_SCALAR_I64:   return (double)*(const int64_t*)ptr;
        case HALA_SCALAR_F32:   return (double)*(const float*)ptr;
        case HALA_SCALAR_F64:   return *(const double*)ptr;
        case HALA_SCALAR_IDX32: return (double)*(const uint32_t*)ptr;
        case HALA_SCALAR_IDX64: return (double)*(const uint64_t*)ptr;
        case HALA_SCALAR_C64:   return (double)((const hala_complex64_t*)ptr)->real;
        case HALA_SCALAR_C128:  return ((const hala_complex128_t*)ptr)->real;
        case HALA_SCALAR_RAT64: {
            const hala_rational32_t* r = (const hala_rational32_t*)ptr;
            return r->den != 0 ? (double)r->num / r->den : 0.0;
        }
        case HALA_SCALAR_RAT128: {
            const hala_rational64_t* r = (const hala_rational64_t*)ptr;
            return r->den != 0 ? (double)r->num / r->den : 0.0;
        }
        case HALA_SCALAR_IF32:  return (double)((const hala_interval_f32_t*)ptr)->lo;
        case HALA_SCALAR_IF64:  return ((const hala_interval_f64_t*)ptr)->lo;
        default: return 0.0;
    }
}

static void write_scalar_f64(void* ptr, hala_scalar_type_t type, double val) {
    switch (type) {
        case HALA_SCALAR_BOOL:  *(uint8_t*)ptr = (val != 0.0) ? 1 : 0; break;
        case HALA_SCALAR_U8:    *(uint8_t*)ptr = (uint8_t)val; break;
        case HALA_SCALAR_I8:    *(int8_t*)ptr = (int8_t)val; break;
        case HALA_SCALAR_U16:   *(uint16_t*)ptr = (uint16_t)val; break;
        case HALA_SCALAR_I16:   *(int16_t*)ptr = (int16_t)val; break;
        case HALA_SCALAR_U32:   *(uint32_t*)ptr = (uint32_t)val; break;
        case HALA_SCALAR_I32:   *(int32_t*)ptr = (int32_t)val; break;
        case HALA_SCALAR_U64:   *(uint64_t*)ptr = (uint64_t)val; break;
        case HALA_SCALAR_I64:   *(int64_t*)ptr = (int64_t)val; break;
        case HALA_SCALAR_F32:   *(float*)ptr = (float)val; break;
        case HALA_SCALAR_F64:   *(double*)ptr = val; break;
        case HALA_SCALAR_IDX32: *(uint32_t*)ptr = (uint32_t)val; break;
        case HALA_SCALAR_IDX64: *(uint64_t*)ptr = (uint64_t)val; break;
        case HALA_SCALAR_C64:
            ((hala_complex64_t*)ptr)->real = (float)val;
            ((hala_complex64_t*)ptr)->imag = 0.0f; break;
        case HALA_SCALAR_C128:
            ((hala_complex128_t*)ptr)->real = val;
            ((hala_complex128_t*)ptr)->imag = 0.0; break;
        case HALA_SCALAR_IF32:
            ((hala_interval_f32_t*)ptr)->lo = (float)val;
            ((hala_interval_f32_t*)ptr)->hi = (float)val; break;
        case HALA_SCALAR_IF64:
            ((hala_interval_f64_t*)ptr)->lo = val;
            ((hala_interval_f64_t*)ptr)->hi = val; break;
        default: break;
    }
}

HALA_EXPORT hala_status_t hala_scalar_convert(
    const void* src, hala_scalar_type_t src_type,
    void* dst, hala_scalar_type_t dst_type)
{
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    if (src_type == dst_type) {
        const hala_scalar_desc_t* d = hala_scalar_info(src_type);
        if (d) memcpy(dst, src, d->size);
        return HALA_OK;
    }
    if (!hala_scalar_can_cast(src_type, dst_type)) return HALA_ERR_DTYPE;

    double val = read_scalar_f64(src, src_type);
    write_scalar_f64(dst, dst_type, val);
    return HALA_OK;
}

/* ================================================================
 *  4. Half-Precision Conversions
 * ================================================================ */

HALA_EXPORT hala_float16_t hala_f32_to_f16(float val) {
    /* IEEE 754 f32 -> f16 conversion */
    uint32_t f;
    memcpy(&f, &val, 4);
    uint32_t sign = (f >> 16) & 0x8000;
    int32_t exp = ((f >> 23) & 0xFF) - 127 + 15;
    uint32_t mant = (f >> 13) & 0x03FF;

    if (exp <= 0) {
        /* Denormal or zero */
        if (exp < -10) return (hala_float16_t)sign;
        mant = (mant | 0x0400) >> (1 - exp);
        return (hala_float16_t)(sign | mant);
    } else if (exp >= 31) {
        /* Overflow -> infinity or NaN */
        if (exp == 31 && mant) return (hala_float16_t)(sign | 0x7C00 | mant);
        return (hala_float16_t)(sign | 0x7C00);
    }
    return (hala_float16_t)(sign | ((uint32_t)exp << 10) | mant);
}

HALA_EXPORT float hala_f16_to_f32(hala_float16_t val) {
    uint32_t sign = ((uint32_t)val & 0x8000) << 16;
    uint32_t exp = (val >> 10) & 0x1F;
    uint32_t mant = val & 0x03FF;

    uint32_t f;
    if (exp == 0) {
        if (mant == 0) { f = sign; }
        else {
            exp = 1;
            while (!(mant & 0x0400)) { mant <<= 1; exp--; }
            mant &= 0x03FF;
            f = sign | ((127 - 15 + exp) << 23) | (mant << 13);
        }
    } else if (exp == 31) {
        f = sign | 0x7F800000 | (mant << 13);
    } else {
        f = sign | ((exp + 127 - 15) << 23) | (mant << 13);
    }

    float result;
    memcpy(&result, &f, 4);
    return result;
}

HALA_EXPORT hala_bfloat16_t hala_f32_to_bf16(float val) {
    uint32_t f;
    memcpy(&f, &val, 4);
    /* Round to nearest even */
    uint32_t rounding = 0x7FFF + ((f >> 16) & 1);
    f += rounding;
    return (hala_bfloat16_t)(f >> 16);
}

HALA_EXPORT float hala_bf16_to_f32(hala_bfloat16_t val) {
    uint32_t f = (uint32_t)val << 16;
    float result;
    memcpy(&result, &f, 4);
    return result;
}

/* ================================================================
 *  5. Rational Arithmetic
 * ================================================================ */

static int32_t gcd32(int32_t a, int32_t b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) { int32_t t = b; b = a % b; a = t; }
    return a;
}

static int64_t gcd64(int64_t a, int64_t b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) { int64_t t = b; b = a % b; a = t; }
    return a;
}

HALA_EXPORT hala_rational32_t hala_rat32_normalize(hala_rational32_t r) {
    if (r.den == 0) { r.num = 0; r.den = 1; return r; }
    if (r.den < 0) { r.num = -r.num; r.den = -r.den; }
    int32_t g = gcd32(r.num, r.den);
    if (g > 1) { r.num /= g; r.den /= g; }
    return r;
}

HALA_EXPORT hala_rational64_t hala_rat64_normalize(hala_rational64_t r) {
    if (r.den == 0) { r.num = 0; r.den = 1; return r; }
    if (r.den < 0) { r.num = -r.num; r.den = -r.den; }
    int64_t g = gcd64(r.num, r.den);
    if (g > 1) { r.num /= g; r.den /= g; }
    return r;
}

HALA_EXPORT double hala_rat32_to_f64(hala_rational32_t r) {
    return r.den != 0 ? (double)r.num / (double)r.den : 0.0;
}

HALA_EXPORT double hala_rat64_to_f64(hala_rational64_t r) {
    return r.den != 0 ? (double)r.num / (double)r.den : 0.0;
}

/* ================================================================
 *  6. Compatibility Bridge
 * ================================================================ */

HALA_EXPORT hala_scalar_type_t hala_dtype_to_scalar(hala_dtype_t dtype) {
    /* First 8 values match exactly */
    if ((int)dtype >= 0 && (int)dtype < 8)
        return (hala_scalar_type_t)(int)dtype;
    return HALA_SCALAR_F64;
}

HALA_EXPORT hala_dtype_t hala_scalar_to_dtype(hala_scalar_type_t stype) {
    if ((int)stype >= 0 && (int)stype < 8)
        return (hala_dtype_t)(int)stype;
    return (hala_dtype_t)-1;
}
