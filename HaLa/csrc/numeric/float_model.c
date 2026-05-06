/**
 * float_model.c - IEEE 754 floating-point model implementation
 *
 * Topic 01: Float Model & Rounding Behavior
 * Implements precision families, rounding mode, exception tracking,
 * reference comparison, and environment context.
 *
 * Pure C11, Windows-first, no external dependencies.
 * All types and signatures match hala_float_model.h.
 */
#define HALA_BUILDING
#include "float_model_bridge.h"
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

#ifdef _WIN32
#  include <float.h>
#  include <windows.h>
#  ifndef _SW_INVALID
#    define _SW_INVALID    0x0001
#  endif
#  ifndef _SW_ZERODIVIDE
#    define _SW_ZERODIVIDE 0x0004
#  endif
#  ifndef _SW_OVERFLOW
#    define _SW_OVERFLOW   0x0008
#  endif
#  ifndef _SW_UNDERFLOW
#    define _SW_UNDERFLOW  0x0010
#  endif
#  ifndef _SW_INEXACT
#    define _SW_INEXACT    0x0020
#  endif
#else
#  include <fenv.h>
#  include <time.h>
#  pragma STDC FENV_ACCESS ON
#endif

/* ── Timestamp helper ──────────────────────────────────────────── */
static uint64_t s_get_timestamp_ns(void)
{
#ifdef _WIN32
    LARGE_INTEGER freq, cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cnt);
    if (freq.QuadPart <= 0 || cnt.QuadPart < 0) {
        return 0;
    }
    {
        uint64_t whole = (uint64_t)(cnt.QuadPart / freq.QuadPart);
        uint64_t rem = (uint64_t)(cnt.QuadPart % freq.QuadPart);
        return whole * UINT64_C(1000000000)
             + (rem * UINT64_C(1000000000)) / (uint64_t)freq.QuadPart;
    }
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

static double s_positive_inf(void)
{
    const union {
        uint64_t u;
        double d;
    } value = { UINT64_C(0x7FF0000000000000) };
    return value.d;
}

static const char* s_bridge_version_tag(void)
{
    return "hala.numeric.float_model.foundation.v1";
}

static const hala_fp_formal_object_carrier_route_t s_foundation_routes[] = {
    {
        "precision_family_declaration",
        "numeric_result_object_pack/float_model/precision_family_declaration",
        "error_diagnostic_cache_pack/float_model/precision_family_declaration",
        "hala://desktop/numeric/float-model/result-object/precision_family_declaration",
        "hala://scheduler/numeric/float-model/diagnostic-batch/precision_family_declaration",
        "hala://project/numeric/float-model-assets/precision_family_declaration"
    },
    {
        "rounding_mode_snapshot",
        "numeric_result_object_pack/float_model/rounding_mode_snapshot",
        "error_diagnostic_cache_pack/float_model/rounding_mode_snapshot",
        "hala://desktop/numeric/float-model/result-object/rounding_mode_snapshot",
        "hala://scheduler/numeric/float-model/diagnostic-batch/rounding_mode_snapshot",
        "hala://project/numeric/float-model-assets/rounding_mode_snapshot"
    },
    {
        "exception_flag_record",
        "numeric_result_object_pack/float_model/exception_flag_record",
        "error_diagnostic_cache_pack/float_model/exception_flag_record",
        "hala://desktop/numeric/float-model/result-object/exception_flag_record",
        "hala://scheduler/numeric/float-model/diagnostic-batch/exception_flag_record",
        "hala://project/numeric/float-model-assets/exception_flag_record"
    },
    {
        "reference_comparison_archive",
        "numeric_result_object_pack/float_model/reference_comparison_archive",
        "error_diagnostic_cache_pack/float_model/reference_comparison_archive",
        "hala://desktop/numeric/float-model/result-object/reference_comparison_archive",
        "hala://scheduler/numeric/float-model/diagnostic-batch/reference_comparison_archive",
        "hala://project/numeric/float-model-assets/reference_comparison_archive"
    }
};

static const hala_fp_foundation_carrier_t s_foundation_carrier = {
    "P1-FLOAT-MODEL-001",
    "foundation_freeze",
    "semantic_frozen_pending_capability_promotion",
    "hala.numeric.float_model.foundation.v1",
    "float_model_result_object_pack",
    "float_model_diagnostic_cache_pack",
    "workspace_entry.numeric_float_model",
    { "runtime.error_model", "runtime.diagnostic_tags", "numeric.float_model" },
    s_foundation_routes,
    (uint32_t)(sizeof(s_foundation_routes) / sizeof(s_foundation_routes[0]))
};

static hala_fp_round_mode_t s_hw_to_hala_round(void);

typedef struct {
    char*  buffer;
    size_t capacity;
    size_t length;
    int    overflow;
} s_json_buffer_t;

static void s_json_terminate(s_json_buffer_t* json)
{
    size_t index;
    if (!json || !json->buffer || json->capacity == 0u) {
        return;
    }
    index = (json->length < json->capacity) ? json->length : (json->capacity - 1u);
    json->buffer[index] = '\0';
}

static void s_json_append_raw(s_json_buffer_t* json, const char* text, size_t text_len)
{
    size_t writable = 0u;
    if (!json || !text) {
        return;
    }
    if (json->buffer && json->capacity > 0u && json->length < (json->capacity - 1u)) {
        writable = (json->capacity - 1u) - json->length;
        if (writable > text_len) {
            writable = text_len;
        }
        if (writable > 0u) {
            memcpy(json->buffer + json->length, text, writable);
        }
    }
    if ((json->capacity > 0u && json->length + text_len >= json->capacity) ||
        (!json->buffer && json->capacity != 0u && text_len > 0u)) {
        json->overflow = 1;
    }
    json->length += text_len;
    s_json_terminate(json);
}

static void s_json_append_cstr(s_json_buffer_t* json, const char* text)
{
    s_json_append_raw(json, text, text ? strlen(text) : 0u);
}

static void s_json_append_char(s_json_buffer_t* json, char ch)
{
    s_json_append_raw(json, &ch, 1u);
}

static void s_json_append_fmt(s_json_buffer_t* json, const char* fmt, ...)
{
    char tmp[128];
    int count;
    va_list args;
    if (!json || !fmt) {
        return;
    }
    va_start(args, fmt);
    count = vsnprintf(tmp, sizeof(tmp), fmt, args);
    va_end(args);
    if (count <= 0) {
        return;
    }
    if ((size_t)count >= sizeof(tmp)) {
        json->overflow = 1;
        count = (int)(sizeof(tmp) - 1u);
    }
    s_json_append_raw(json, tmp, (size_t)count);
}

static void s_json_append_escaped_string(s_json_buffer_t* json, const char* text)
{
    const unsigned char* cursor;
    if (!text) {
        s_json_append_cstr(json, "null");
        return;
    }
    s_json_append_char(json, '"');
    for (cursor = (const unsigned char*)text; *cursor != '\0'; ++cursor) {
        switch (*cursor) {
            case '\\':
                s_json_append_cstr(json, "\\\\");
                break;
            case '"':
                s_json_append_cstr(json, "\\\"");
                break;
            case '\b':
                s_json_append_cstr(json, "\\b");
                break;
            case '\f':
                s_json_append_cstr(json, "\\f");
                break;
            case '\n':
                s_json_append_cstr(json, "\\n");
                break;
            case '\r':
                s_json_append_cstr(json, "\\r");
                break;
            case '\t':
                s_json_append_cstr(json, "\\t");
                break;
            default:
                if (*cursor < 0x20u) {
                    s_json_append_fmt(json, "\\u%04x", (unsigned int)*cursor);
                } else {
                    s_json_append_char(json, (char)*cursor);
                }
                break;
        }
    }
    s_json_append_char(json, '"');
}

static void s_json_append_bool(s_json_buffer_t* json, int value)
{
    s_json_append_cstr(json, value ? "true" : "false");
}

static hala_status_t s_json_finish(
    s_json_buffer_t* json,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length)
{
    if (!out_length) {
        return HALA_ERR_NULL_PTR;
    }
    if ((buffer == NULL && buffer_capacity != 0u) ||
        (buffer != NULL && buffer_capacity == 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (buffer && buffer_capacity > 0u) {
        s_json_terminate(json);
    }
    *out_length = json ? json->length : 0u;
    if (json && json->overflow) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static const char* s_round_mode_name(hala_fp_round_mode_t mode)
{
    switch (mode) {
        case HALA_FP_ROUND_NEAREST_EVEN: return "nearest_even";
        case HALA_FP_ROUND_TOWARD_ZERO: return "toward_zero";
        case HALA_FP_ROUND_TOWARD_POS_INF: return "toward_pos_inf";
        case HALA_FP_ROUND_TOWARD_NEG_INF: return "toward_neg_inf";
        case HALA_FP_ROUND_NEAREST_AWAY: return "nearest_away";
        default: return "unknown";
    }
}

static const char* s_exception_name(uint32_t exc)
{
    switch (exc) {
        case HALA_FP_EXC_INVALID: return "invalid";
        case HALA_FP_EXC_DIVBYZERO: return "division_by_zero";
        case HALA_FP_EXC_OVERFLOW: return "overflow";
        case HALA_FP_EXC_UNDERFLOW: return "underflow";
        case HALA_FP_EXC_INEXACT: return "inexact";
        default: return "unknown";
    }
}

static void s_json_append_exception_detail(
    s_json_buffer_t* json,
    const hala_fp_exception_detail_t* detail)
{
    s_json_append_cstr(json, "{");
    s_json_append_cstr(json, "\"trigger_count\":");
    s_json_append_fmt(json, "%lld", (long long)(detail ? detail->trigger_count : 0));
    s_json_append_cstr(json, ",\"first_trigger_val\":");
    s_json_append_fmt(json, "%.17g", detail ? detail->first_trigger_val : 0.0);
    s_json_append_cstr(json, ",\"last_trigger_val\":");
    s_json_append_fmt(json, "%.17g", detail ? detail->last_trigger_val : 0.0);
    s_json_append_cstr(json, ",\"first_trigger_loc\":");
    s_json_append_escaped_string(json, detail ? detail->first_trigger_loc : NULL);
    s_json_append_cstr(json, ",\"first_trigger_ns\":");
    s_json_append_fmt(json, "%llu", (unsigned long long)(detail ? detail->first_trigger_ns : 0u));
    s_json_append_cstr(json, ",\"last_trigger_ns\":");
    s_json_append_fmt(json, "%llu", (unsigned long long)(detail ? detail->last_trigger_ns : 0u));
    s_json_append_cstr(json, "}");
}

static void s_json_append_active_flags(s_json_buffer_t* json, uint32_t mask)
{
    uint32_t exc;
    int first = 1;
    s_json_append_char(json, '[');
    for (exc = HALA_FP_EXC_INVALID; exc <= HALA_FP_EXC_INEXACT; exc <<= 1u) {
        if ((mask & exc) == 0u) {
            continue;
        }
        if (!first) {
            s_json_append_char(json, ',');
        }
        s_json_append_escaped_string(json, s_exception_name(exc));
        first = 0;
    }
    s_json_append_char(json, ']');
}

static const char* s_reference_compare_interpretation(
    const hala_fp_reference_compare_t* value)
{
    if (!value) {
        return "reference comparison archive is unavailable";
    }
    if (value->both_nan) {
        return "paired NaN inputs pass by the shared reference-comparison policy";
    }
    if (value->both_inf) {
        return "paired infinity passes only when the sign matches";
    }
    if (hala_fp_ref_passed(value)) {
        return "comparison passes only when abs, rel, and ulp gates all pass";
    }
    return "comparison fails because one or more frozen tolerance gates were exceeded";
}

static uint32_t s_exception_mask(uint32_t mask)
{
    return mask & (uint32_t)HALA_FP_EXC_ALL;
}

static int s_is_valid_round_mode(hala_fp_round_mode_t mode)
{
    switch (mode) {
        case HALA_FP_ROUND_NEAREST_EVEN:
        case HALA_FP_ROUND_TOWARD_ZERO:
        case HALA_FP_ROUND_TOWARD_POS_INF:
        case HALA_FP_ROUND_TOWARD_NEG_INF:
        case HALA_FP_ROUND_NEAREST_AWAY:
            return 1;
        default:
            return 0;
    }
}

static int s_is_single_exception(uint32_t exc)
{
    exc = s_exception_mask(exc);
    return exc != 0u && (exc & (exc - 1u)) == 0u;
}

/* ═══════════════════════════════════════════════════════════════════
 * Precision family static descriptors
 * ═══════════════════════════════════════════════════════════════════ */

static const hala_fp_precision_family_t s_family_f32 = {
    "float32", 32, 23, 8, 127, 2,
    1.1920928955078125e-7,
    1.401298464324817e-45,
    1.1754943508222875e-38,
    3.4028234663852886e+38,
    1, 1, 1, 1
};

static const hala_fp_precision_family_t s_family_f64 = {
    "float64", 64, 52, 11, 1023, 2,
    2.220446049250313e-16,
    5e-324,
    2.2250738585072014e-308,
    1.7976931348623157e+308,
    1, 1, 1, 1
};

static const hala_fp_precision_family_t s_family_f80 = {
    "float80", 80, 63, 15, 16383, 2,
    1.0842021724855044e-19,
    0.0,
    0.0,
    INFINITY,
    1, 1, 1, 1
};

static const hala_fp_precision_family_t s_family_f128 = {
    "float128", 128, 112, 15, 16383, 2,
    1.9259299443872358e-34,
    0.0,
    0.0,
    INFINITY,
    1, 1, 1, 1
};

static const hala_fp_native_wide_precision_desc_t s_native_wide_f80 = {
    "float80", 80, 63, 15, 16383, 2,
    HALA_MP_PREC_DD,
    1,
    1,
    -16445,
    -16382,
    16383,
    { 1.0842021724855044e-19, 0.0 }
};

static const hala_fp_native_wide_precision_desc_t s_native_wide_f128 = {
    "float128", 128, 112, 15, 16383, 2,
    HALA_MP_PREC_QD,
    0,
    1,
    -16494,
    -16382,
    16383,
    { 1.9259299443872358e-34, 0.0 }
};

/* ═══════════════════════════════════════════════════════════════════
 * API: Precision family queries
 * ═══════════════════════════════════════════════════════════════════ */

hala_status_t hala_fp_get_family_f32(hala_fp_precision_family_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    *out = s_family_f32;
    return HALA_OK;
}

hala_status_t hala_fp_get_family_f64(hala_fp_precision_family_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    *out = s_family_f64;
    return HALA_OK;
}

hala_status_t hala_fp_get_family_f80(hala_fp_precision_family_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    *out = s_family_f80;
    out->max_finite = s_positive_inf();
    return HALA_OK;
}

hala_status_t hala_fp_get_family_f128(hala_fp_precision_family_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    *out = s_family_f128;
    out->max_finite = s_positive_inf();
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fp_get_native_wide_family_f80(
    hala_fp_native_wide_precision_desc_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    *out = s_native_wide_f80;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fp_get_native_wide_family_f128(
    hala_fp_native_wide_precision_desc_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    *out = s_native_wide_f128;
    return HALA_OK;
}

hala_status_t hala_fp_get_family_by_dtype(hala_dtype_t dtype,
                                          hala_fp_precision_family_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    if (dtype == HALA_F32 || dtype == HALA_C64)  { *out = s_family_f32; return HALA_OK; }
    if (dtype == HALA_F64 || dtype == HALA_C128) { *out = s_family_f64; return HALA_OK; }
    return HALA_ERR_DTYPE;
}

/* ═══════════════════════════════════════════════════════════════════
 * Rounding mode - thread-local snapshot
 * ═══════════════════════════════════════════════════════════════════ */

static HALA_THREAD_LOCAL hala_fp_round_snapshot_t tls_round_snap;
static HALA_THREAD_LOCAL int tls_round_init = 0;

static void s_ensure_round_init(void)
{
    if (!tls_round_init) {
        hala_fp_round_mode_t mode = s_hw_to_hala_round();
        tls_round_snap.current_mode  = mode;
        tls_round_snap.previous_mode = mode;
        tls_round_snap.timestamp_ns  = 0;
        tls_round_snap.switch_count  = 0;
        tls_round_init = 1;
    }
}

static hala_fp_round_mode_t s_hw_to_hala_round(void)
{
#ifdef _WIN32
    unsigned int cw = 0;
    _controlfp_s(&cw, 0, 0);
    unsigned int rc = cw & _MCW_RC;
    if (rc == _RC_DOWN) return HALA_FP_ROUND_TOWARD_NEG_INF;
    if (rc == _RC_UP)   return HALA_FP_ROUND_TOWARD_POS_INF;
    if (rc == _RC_CHOP) return HALA_FP_ROUND_TOWARD_ZERO;
    return HALA_FP_ROUND_NEAREST_EVEN;
#else
    int r = fegetround();
    if (r == FE_DOWNWARD)   return HALA_FP_ROUND_TOWARD_NEG_INF;
    if (r == FE_UPWARD)     return HALA_FP_ROUND_TOWARD_POS_INF;
    if (r == FE_TOWARDZERO) return HALA_FP_ROUND_TOWARD_ZERO;
    return HALA_FP_ROUND_NEAREST_EVEN;
#endif
}

static void s_hala_round_to_hw(hala_fp_round_mode_t mode)
{
#ifdef _WIN32
    unsigned int rc;
    switch (mode) {
        case HALA_FP_ROUND_TOWARD_NEG_INF: rc = _RC_DOWN; break;
        case HALA_FP_ROUND_TOWARD_POS_INF: rc = _RC_UP;   break;
        case HALA_FP_ROUND_TOWARD_ZERO:    rc = _RC_CHOP; break;
        default:                           rc = _RC_NEAR;  break;
    }
    unsigned int cw = 0;
    _controlfp_s(&cw, rc, _MCW_RC);
#else
    int r;
    switch (mode) {
        case HALA_FP_ROUND_TOWARD_NEG_INF: r = FE_DOWNWARD;   break;
        case HALA_FP_ROUND_TOWARD_POS_INF: r = FE_UPWARD;     break;
        case HALA_FP_ROUND_TOWARD_ZERO:    r = FE_TOWARDZERO; break;
        default:                           r = FE_TONEAREST;  break;
    }
    fesetround(r);
#endif
}

static hala_fp_round_mode_t s_effective_round_mode(void)
{
    hala_fp_round_mode_t hw_mode;

    s_ensure_round_init();
    if (tls_round_snap.current_mode == HALA_FP_ROUND_NEAREST_AWAY) {
        return tls_round_snap.current_mode;
    }

    hw_mode = s_hw_to_hala_round();
    if (hw_mode != tls_round_snap.current_mode) {
        tls_round_snap.previous_mode = tls_round_snap.current_mode;
        tls_round_snap.current_mode = hw_mode;
        tls_round_snap.switch_count += 1;
        tls_round_snap.timestamp_ns = s_get_timestamp_ns();
    }
    return tls_round_snap.current_mode;
}

hala_status_t hala_fp_get_round_mode(hala_fp_round_mode_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    *out = s_effective_round_mode();
    return HALA_OK;
}

hala_status_t hala_fp_set_round_mode(hala_fp_round_mode_t mode)
{
    uint64_t now = 0;
    hala_fp_round_mode_t prev = HALA_FP_ROUND_NEAREST_EVEN;

    if (!s_is_valid_round_mode(mode)) return HALA_ERR_INVALID_ARG;
    s_ensure_round_init();
    prev = s_effective_round_mode();
    s_hala_round_to_hw(mode == HALA_FP_ROUND_NEAREST_AWAY
                       ? HALA_FP_ROUND_NEAREST_EVEN
                       : mode);
    now = s_get_timestamp_ns();
    tls_round_snap.previous_mode = prev;
    tls_round_snap.current_mode  = mode;
    if (mode != prev) {
        tls_round_snap.switch_count += 1;
    }
    tls_round_snap.timestamp_ns  = now;
    return HALA_OK;
}

hala_status_t hala_fp_save_round_snapshot(hala_fp_round_snapshot_t* snap)
{
    if (!snap) return HALA_ERR_NULL_PTR;
    s_ensure_round_init();
    *snap = tls_round_snap;
    snap->current_mode = s_effective_round_mode();
    snap->timestamp_ns = s_get_timestamp_ns();
    return HALA_OK;
}

hala_status_t hala_fp_restore_round_snapshot(const hala_fp_round_snapshot_t* snap)
{
    if (!snap) return HALA_ERR_NULL_PTR;
    if (!s_is_valid_round_mode(snap->current_mode) ||
        !s_is_valid_round_mode(snap->previous_mode)) {
        return HALA_ERR_INVALID_ARG;
    }
    s_hala_round_to_hw(snap->current_mode == HALA_FP_ROUND_NEAREST_AWAY
                       ? HALA_FP_ROUND_NEAREST_EVEN
                       : snap->current_mode);
    tls_round_snap = *snap;
    tls_round_init = 1;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fp_benchmark_round_snapshot(uint32_t iterations,
                                                           uint64_t* out_average_ns)
{
    hala_fp_round_snapshot_t baseline;
    hala_fp_round_snapshot_t sample;
    hala_fp_round_mode_t next_mode = HALA_FP_ROUND_TOWARD_ZERO;
    uint64_t start_ns = 0;
    uint64_t end_ns = 0;
    uint64_t elapsed_ns = 0;
    uint64_t operation_count = 0;
    uint32_t index = 0;

    if (!out_average_ns) {
        return HALA_ERR_NULL_PTR;
    }
    if (iterations == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_save_round_snapshot(&baseline) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    start_ns = s_get_timestamp_ns();
    for (index = 0; index < iterations; ++index) {
        if (hala_fp_set_round_mode(next_mode) != HALA_OK) {
            (void)hala_fp_restore_round_snapshot(&baseline);
            return HALA_ERR_INVALID_ARG;
        }
        if (hala_fp_save_round_snapshot(&sample) != HALA_OK) {
            (void)hala_fp_restore_round_snapshot(&baseline);
            return HALA_ERR_INVALID_ARG;
        }
        next_mode = (next_mode == HALA_FP_ROUND_TOWARD_ZERO)
                  ? HALA_FP_ROUND_NEAREST_EVEN
                  : HALA_FP_ROUND_TOWARD_ZERO;
    }
    end_ns = s_get_timestamp_ns();

    if (hala_fp_restore_round_snapshot(&baseline) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }

    elapsed_ns = (end_ns >= start_ns) ? (end_ns - start_ns) : 0u;
    operation_count = (uint64_t)iterations * UINT64_C(2);
    *out_average_ns = (elapsed_ns + operation_count - UINT64_C(1)) / operation_count;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Exception flag management
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fp_replay_exception_batch(uint32_t iterations,
                                                         hala_fp_exception_flags_t* out_flags)
{
    static const struct {
        hala_fp_exception_t exc;
        double start_value;
        double step_value;
        const char* location;
    } replay_script[] = {
        { HALA_FP_EXC_INVALID,   0.5,       1.0,       "batch-invalid" },
        { HALA_FP_EXC_DIVBYZERO, 1.0,       1.0,       "batch-divzero" },
        { HALA_FP_EXC_OVERFLOW,  8.0,       2.0,       "batch-overflow" },
        { HALA_FP_EXC_UNDERFLOW, 1.0e-308, -1.0e-309, "batch-underflow" },
        { HALA_FP_EXC_INEXACT,   0.125,     0.125,     "batch-inexact" },
    };
    hala_fp_env_t baseline;
    uint32_t iteration = 0;
    size_t step = 0u;

    if (!out_flags) {
        return HALA_ERR_NULL_PTR;
    }
    if (iterations == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_env_create(&baseline) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_reset_exception_flags(out_flags) != HALA_OK) {
        (void)hala_fp_env_restore(&baseline);
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_AWAY) != HALA_OK) {
        (void)hala_fp_env_restore(&baseline);
        return HALA_ERR_INVALID_ARG;
    }

    for (iteration = 0; iteration < iterations; ++iteration) {
        for (step = 0u; step < sizeof(replay_script) / sizeof(replay_script[0]); ++step) {
            double trigger_value = replay_script[step].start_value
                                 + replay_script[step].step_value * (double)iteration;
            if (hala_fp_raise_exception(
                    replay_script[step].exc,
                    trigger_value,
                    replay_script[step].location
                ) != HALA_OK) {
                (void)hala_fp_env_restore(&baseline);
                return HALA_ERR_INVALID_ARG;
            }
        }
    }

    if (hala_fp_get_exception_flags(out_flags) != HALA_OK) {
        (void)hala_fp_env_restore(&baseline);
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_env_restore(&baseline) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fp_probe_reference_compare_batch(
    uint32_t iterations,
    hala_fp_reference_compare_batch_probe_t* out_probe)
{
    static const double s_sqrt2_reference = 1.4142135623730951;
    hala_fp_env_t baseline;
    hala_fp_reference_compare_t compare;
    hala_fp_exception_flags_t cleared_flags;
    uint32_t pass_count = 0u;
    int64_t worst_ulp_error = 0;
    uint32_t iteration = 0u;

    if (!out_probe) {
        return HALA_ERR_NULL_PTR;
    }
    if (iterations == 0u) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_env_create(&baseline) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_set_round_mode(HALA_FP_ROUND_NEAREST_EVEN) != HALA_OK) {
        (void)hala_fp_env_restore(&baseline);
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_reset_exception_flags(&cleared_flags) != HALA_OK) {
        (void)hala_fp_env_restore(&baseline);
        return HALA_ERR_INVALID_ARG;
    }

    memset(out_probe, 0, sizeof(*out_probe));
    out_probe->batch_size = iterations;
    out_probe->formal_object_batch_size = 256u;

    for (iteration = 0u; iteration < iterations; ++iteration) {
        double computed = ((iteration & 1u) != 0u)
                        ? 1.414213562373095
                        : s_sqrt2_reference;
        int64_t abs_ulp = 0;

        if (hala_fp_reference_compare(
                computed,
                s_sqrt2_reference,
                1.0e-15,
                1.0e-15,
                4,
                &compare
            ) != HALA_OK) {
            (void)hala_fp_env_restore(&baseline);
            return HALA_ERR_INVALID_ARG;
        }
        if (hala_fp_ref_passed(&compare)) {
            pass_count += 1u;
        }
        abs_ulp = compare.ulp_error;
        if (abs_ulp < 0) {
            abs_ulp = (abs_ulp == INT64_MIN) ? INT64_MAX : -abs_ulp;
        }
        if (abs_ulp > worst_ulp_error) {
            worst_ulp_error = abs_ulp;
        }
    }

    out_probe->passed_count = pass_count;
    out_probe->worst_ulp_error = worst_ulp_error;
    if (hala_fp_env_restore(&baseline) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static HALA_THREAD_LOCAL hala_fp_exception_flags_t tls_exc;
static HALA_THREAD_LOCAL int tls_exc_init = 0;

static void s_ensure_exc_init(void)
{
    if (!tls_exc_init) {
#ifdef _WIN32
        _clearfp();
#else
        feclearexcept(FE_ALL_EXCEPT);
#endif
        memset(&tls_exc, 0, sizeof(tls_exc));
        tls_exc_init = 1;
    }
}

static void s_clear_exception_detail(hala_fp_exception_detail_t* detail)
{
    if (detail) {
        memset(detail, 0, sizeof(*detail));
    }
}

static void s_clear_exception_details(hala_fp_exception_flags_t* flags, uint32_t mask)
{
    if (!flags) {
        return;
    }
    mask = s_exception_mask(mask);
    if (mask & (uint32_t)HALA_FP_EXC_INVALID) {
        s_clear_exception_detail(&flags->invalid);
    }
    if (mask & (uint32_t)HALA_FP_EXC_DIVBYZERO) {
        s_clear_exception_detail(&flags->divbyzero);
    }
    if (mask & (uint32_t)HALA_FP_EXC_OVERFLOW) {
        s_clear_exception_detail(&flags->overflow);
    }
    if (mask & (uint32_t)HALA_FP_EXC_UNDERFLOW) {
        s_clear_exception_detail(&flags->underflow);
    }
    if (mask & (uint32_t)HALA_FP_EXC_INEXACT) {
        s_clear_exception_detail(&flags->inexact);
    }
    flags->active_flags &= ~mask;
}

static uint32_t s_hw_except_flags(void)
{
    uint32_t flags = 0;
#ifdef _WIN32
    unsigned int sw = _statusfp();
    if (sw & _SW_INVALID)    flags |= HALA_FP_EXC_INVALID;
    if (sw & _SW_ZERODIVIDE) flags |= HALA_FP_EXC_DIVBYZERO;
    if (sw & _SW_OVERFLOW)   flags |= HALA_FP_EXC_OVERFLOW;
    if (sw & _SW_UNDERFLOW)  flags |= HALA_FP_EXC_UNDERFLOW;
    if (sw & _SW_INEXACT)    flags |= HALA_FP_EXC_INEXACT;
#else
    if (fetestexcept(FE_INVALID))   flags |= HALA_FP_EXC_INVALID;
    if (fetestexcept(FE_DIVBYZERO)) flags |= HALA_FP_EXC_DIVBYZERO;
    if (fetestexcept(FE_OVERFLOW))  flags |= HALA_FP_EXC_OVERFLOW;
    if (fetestexcept(FE_UNDERFLOW)) flags |= HALA_FP_EXC_UNDERFLOW;
    if (fetestexcept(FE_INEXACT))   flags |= HALA_FP_EXC_INEXACT;
#endif
    return flags;
}

hala_status_t hala_fp_clear_exceptions(uint32_t mask)
{
    s_ensure_exc_init();
    mask = s_exception_mask(mask);
#ifdef _WIN32
    (void)mask;
    _clearfp();
#else
    int hw = 0;
    if (mask & HALA_FP_EXC_INVALID)   hw |= FE_INVALID;
    if (mask & HALA_FP_EXC_DIVBYZERO) hw |= FE_DIVBYZERO;
    if (mask & HALA_FP_EXC_OVERFLOW)  hw |= FE_OVERFLOW;
    if (mask & HALA_FP_EXC_UNDERFLOW) hw |= FE_UNDERFLOW;
    if (mask & HALA_FP_EXC_INEXACT)   hw |= FE_INEXACT;
    feclearexcept(hw);
#endif
    s_clear_exception_details(&tls_exc, mask);
    return HALA_OK;
}

hala_status_t hala_fp_test_exceptions(uint32_t mask, uint32_t* result)
{
    if (!result) return HALA_ERR_NULL_PTR;
    s_ensure_exc_init();
    *result = (tls_exc.active_flags | s_hw_except_flags()) & s_exception_mask(mask);
    return HALA_OK;
}

static hala_fp_exception_detail_t* s_get_detail(hala_fp_exception_flags_t* f,
                                                 hala_fp_exception_t exc)
{
    switch ((uint32_t)exc) {
        case HALA_FP_EXC_INVALID:   return &f->invalid;
        case HALA_FP_EXC_DIVBYZERO: return &f->divbyzero;
        case HALA_FP_EXC_OVERFLOW:  return &f->overflow;
        case HALA_FP_EXC_UNDERFLOW: return &f->underflow;
        case HALA_FP_EXC_INEXACT:   return &f->inexact;
        default: return NULL;
    }
}

hala_status_t hala_fp_raise_exception(hala_fp_exception_t exc,
                                      double trigger_val,
                                      const char* location)
{
    uint32_t exc_mask = (uint32_t)exc;
    s_ensure_exc_init();
    if (!s_is_single_exception(exc_mask)) return HALA_ERR_INVALID_ARG;
    hala_fp_exception_detail_t* d = s_get_detail(&tls_exc, exc);
    if (!d) return HALA_ERR_INVALID_ARG;

    uint64_t now = s_get_timestamp_ns();

    if (d->trigger_count == 0) {
        d->first_trigger_val = trigger_val;
        d->first_trigger_loc = location;
        d->first_trigger_ns  = now;
    }
    d->last_trigger_val = trigger_val;
    d->last_trigger_ns  = now;
    d->trigger_count++;

    tls_exc.active_flags |= exc_mask;
    return HALA_OK;
}

hala_status_t hala_fp_get_exception_flags(hala_fp_exception_flags_t* out)
{
    if (!out) return HALA_ERR_NULL_PTR;
    s_ensure_exc_init();
    tls_exc.active_flags |= s_hw_except_flags();
    *out = tls_exc;
    return HALA_OK;
}

hala_status_t hala_fp_reset_exception_flags(hala_fp_exception_flags_t* flags)
{
    if (!flags) return HALA_ERR_NULL_PTR;
#ifdef _WIN32
    _clearfp();
#else
    feclearexcept(FE_ALL_EXCEPT);
#endif
    s_ensure_exc_init();
    memset(&tls_exc, 0, sizeof(tls_exc));
    *flags = tls_exc;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Error metrics
 * ═══════════════════════════════════════════════════════════════════ */

double hala_fp_abs_error(double a, double b)
{
    double diff = a - b;
    uint64_t bits;
    memcpy(&bits, &diff, 8);
    bits &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double result;
    memcpy(&result, &bits, 8);
    return result;
}

double hala_fp_rel_error(double computed, double reference)
{
    uint64_t rb;
    memcpy(&rb, &reference, 8);
    rb &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double abs_ref;
    memcpy(&abs_ref, &rb, 8);

    if (abs_ref == 0.0) {
        uint64_t cb;
        memcpy(&cb, &computed, 8);
        cb &= UINT64_C(0x7FFFFFFFFFFFFFFF);
        double abs_cmp;
        memcpy(&abs_cmp, &cb, 8);
        return (abs_cmp == 0.0) ? 0.0 : INFINITY;
    }
    return hala_fp_abs_error(computed, reference) / abs_ref;
}

/* ═══════════════════════════════════════════════════════════════════
 * Reference comparison archive
 * ═══════════════════════════════════════════════════════════════════ */

/* Forward declarations from float_utils.c */
extern hala_fp_class_t hala_fp_classify_f64(double x);
extern int64_t         hala_fp_ulp_dist_f64(double a, double b);

static int64_t s_sat_i64_from_f64(double value)
{
    if (!(value >= 0.0)) {
        return 0;
    }
    if (value >= (double)INT64_MAX) {
        return INT64_MAX;
    }
    return (int64_t)(value + 0.5);
}

static double s_f80_ulp_at(double value)
{
    int exponent = 0;
    if (!(value > 0.0) || !isfinite(value)) {
        return 0.0;
    }
    (void)frexp(value, &exponent);
    return ldexp(1.0, exponent - 64);
}

static double s_f128_ulp_at(double value)
{
    int exponent = 0;
    if (!(value > 0.0) || !isfinite(value)) {
        return 0.0;
    }
    (void)frexp(value, &exponent);
    return ldexp(1.0, exponent - 113);
}

static long double s_qd_sum(hala_fp_qd_t value)
{
    return (long double)value.c0
         + (long double)value.c1
         + (long double)value.c2
         + (long double)value.c3;
}

static long double s_qd_abs_diff(hala_fp_qd_t left, hala_fp_qd_t right)
{
    long double delta = (long double)(left.c0 - right.c0)
                      + (long double)(left.c1 - right.c1)
                      + (long double)(left.c2 - right.c2)
                      + (long double)(left.c3 - right.c3);
    return fabsl(delta);
}

hala_status_t hala_fp_reference_compare(double computed,
                                        double reference,
                                        double tol_abs,
                                        double tol_rel,
                                        int64_t tol_ulp,
                                        hala_fp_reference_compare_t* out)
{
    double abs_tol;
    double rel_tol;
    int64_t ulp_tol;

    if (!out) return HALA_ERR_NULL_PTR;
    memset(out, 0, sizeof(*out));

    abs_tol = (tol_abs < 0.0) ? -tol_abs : tol_abs;
    rel_tol = (tol_rel < 0.0) ? -tol_rel : tol_rel;
    ulp_tol = (tol_ulp == INT64_MIN) ? INT64_MAX : ((tol_ulp < 0) ? -tol_ulp : tol_ulp);

    out->reference     = reference;
    out->computed      = computed;
    out->tolerance_abs = abs_tol;
    out->tolerance_rel = rel_tol;
    out->tolerance_ulp = ulp_tol;

    hala_fp_class_t rc = hala_fp_classify_f64(reference);
    hala_fp_class_t cc = hala_fp_classify_f64(computed);

    /* NaN handling */
    int ref_nan = (rc == HALA_FP_QUIET_NAN || rc == HALA_FP_SIGNALING_NAN);
    int cmp_nan = (cc == HALA_FP_QUIET_NAN || cc == HALA_FP_SIGNALING_NAN);
    if (ref_nan && cmp_nan) {
        out->both_nan       = 1;
        out->within_abs_tol = 1;
        out->within_rel_tol = 1;
        out->within_ulp_tol = 1;
        return HALA_OK;
    }
    if (ref_nan || cmp_nan) {
        out->absolute_error = INFINITY;
        out->relative_error = INFINITY;
        out->ulp_error      = INT64_MAX;
        return HALA_OK;
    }

    /* Inf handling */
    int ref_inf = (rc == HALA_FP_INFINITE || rc == HALA_FP_NEGATIVE_INFINITE);
    int cmp_inf = (cc == HALA_FP_INFINITE || cc == HALA_FP_NEGATIVE_INFINITE);
    if (ref_inf && cmp_inf) {
        int same_sign = ((reference > 0.0) == (computed > 0.0));
        out->both_inf = same_sign;
        if (same_sign) {
            out->within_abs_tol = 1;
            out->within_rel_tol = 1;
            out->within_ulp_tol = 1;
            return HALA_OK;
        }
    }
    if (ref_inf || cmp_inf) {
        out->absolute_error = INFINITY;
        out->relative_error = INFINITY;
        out->ulp_error      = INT64_MAX;
        return HALA_OK;
    }

    /* Normal comparison */
    out->absolute_error = hala_fp_abs_error(computed, reference);
    out->relative_error = hala_fp_rel_error(computed, reference);
    out->ulp_error      = hala_fp_ulp_dist_f64(computed, reference);

    int64_t abs_ulp = out->ulp_error;
    if (abs_ulp < 0) {
        abs_ulp = (abs_ulp == INT64_MIN) ? INT64_MAX : -abs_ulp;
    }

    out->within_abs_tol = (out->absolute_error <= abs_tol) ? 1 : 0;
    out->within_rel_tol = (out->relative_error <= rel_tol) ? 1 : 0;
    out->within_ulp_tol = (abs_ulp <= ulp_tol) ? 1 : 0;

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fp_reference_compare_f80_dd(
    hala_mp_dd_t computed,
    hala_mp_dd_t reference,
    double tol_abs,
    double tol_rel,
    int64_t tol_ulp,
    hala_fp_reference_compare_t* out)
{
    hala_mp_dd_t diff;
    hala_mp_dd_t abs_diff_dd;
    hala_mp_dd_t abs_ref_dd;
    double computed_f64;
    double reference_f64;
    double abs_error;
    double abs_ref;
    double ulp_size;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    computed_f64 = hala_mp_dd_to_f64(computed);
    reference_f64 = hala_mp_dd_to_f64(reference);
    status = hala_fp_reference_compare(
        computed_f64,
        reference_f64,
        tol_abs,
        tol_rel,
        tol_ulp,
        out
    );
    if (status != HALA_OK) {
        return status;
    }
    if (out->both_nan || out->both_inf) {
        return HALA_OK;
    }
    if (!isfinite(out->absolute_error) || !isfinite(out->relative_error)) {
        return HALA_OK;
    }

    diff = hala_mp_dd_sub(computed, reference);
    abs_diff_dd = hala_mp_dd_abs(diff);
    abs_ref_dd = hala_mp_dd_abs(reference);
    abs_error = hala_mp_dd_to_f64(abs_diff_dd);
    abs_ref = hala_mp_dd_to_f64(abs_ref_dd);

    out->computed = computed_f64;
    out->reference = reference_f64;
    out->absolute_error = abs_error;
    if (abs_ref == 0.0) {
        out->relative_error = (abs_error == 0.0) ? 0.0 : HUGE_VAL;
    } else {
        out->relative_error = hala_mp_dd_to_f64(hala_mp_dd_div_f64(abs_diff_dd, abs_ref));
    }

    ulp_size = s_f80_ulp_at(abs_ref);
    if (ulp_size == 0.0) {
        out->ulp_error = (abs_error == 0.0) ? 0 : INT64_MAX;
    } else {
        out->ulp_error = s_sat_i64_from_f64(abs_error / ulp_size);
    }

    out->within_abs_tol = (out->absolute_error <= out->tolerance_abs) ? 1 : 0;
    out->within_rel_tol = (out->relative_error <= out->tolerance_rel) ? 1 : 0;
    out->within_ulp_tol = (out->ulp_error <= out->tolerance_ulp) ? 1 : 0;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fp_reference_compare_f128_qd(
    hala_fp_qd_t computed,
    hala_fp_qd_t reference,
    double tol_abs,
    double tol_rel,
    int64_t tol_ulp,
    hala_fp_reference_compare_t* out)
{
    long double computed_ld;
    long double reference_ld;
    long double abs_diff_ld;
    long double abs_ref_ld;
    double computed_f64;
    double reference_f64;
    double abs_error;
    double abs_ref;
    double ulp_size;
    hala_status_t status;

    if (!out) {
        return HALA_ERR_NULL_PTR;
    }

    computed_ld = s_qd_sum(computed);
    reference_ld = s_qd_sum(reference);
    computed_f64 = (double)computed_ld;
    reference_f64 = (double)reference_ld;
    status = hala_fp_reference_compare(
        computed_f64,
        reference_f64,
        tol_abs,
        tol_rel,
        tol_ulp,
        out
    );
    if (status != HALA_OK) {
        return status;
    }
    if (out->both_nan || out->both_inf) {
        return HALA_OK;
    }
    if (!isfinite(out->absolute_error) || !isfinite(out->relative_error)) {
        return HALA_OK;
    }

    abs_diff_ld = s_qd_abs_diff(computed, reference);
    abs_ref_ld = fabsl(reference_ld);
    abs_error = (double)abs_diff_ld;
    abs_ref = (double)abs_ref_ld;

    out->computed = computed_f64;
    out->reference = reference_f64;
    out->absolute_error = abs_error;
    if (abs_ref == 0.0) {
        out->relative_error = (abs_error == 0.0) ? 0.0 : HUGE_VAL;
    } else {
        out->relative_error = (double)(abs_diff_ld / abs_ref_ld);
    }

    ulp_size = s_f128_ulp_at(abs_ref);
    if (ulp_size == 0.0) {
        out->ulp_error = (abs_error == 0.0) ? 0 : INT64_MAX;
    } else {
        out->ulp_error = s_sat_i64_from_f64(abs_error / ulp_size);
    }

    out->within_abs_tol = (out->absolute_error <= out->tolerance_abs) ? 1 : 0;
    out->within_rel_tol = (out->relative_error <= out->tolerance_rel) ? 1 : 0;
    out->within_ulp_tol = (out->ulp_error <= out->tolerance_ulp) ? 1 : 0;
    return HALA_OK;
}

bool hala_fp_ref_passed(const hala_fp_reference_compare_t* arch)
{
    if (!arch) return false;
    if (arch->both_nan || arch->both_inf) return true;
    return arch->within_abs_tol && arch->within_rel_tol && arch->within_ulp_tol;
}

/* ═══════════════════════════════════════════════════════════════════
 * Environment context
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fp_export_precision_family_json(
    const hala_fp_precision_family_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length)
{
    s_json_buffer_t json = { buffer, buffer_capacity, 0u, 0 };
    if (!value) return HALA_ERR_NULL_PTR;

    s_json_append_cstr(&json, "{");
    s_json_append_cstr(&json, "\"object_id\":\"precision_family_declaration\"");
    s_json_append_cstr(&json, ",\"version_tag\":");
    s_json_append_escaped_string(&json, s_bridge_version_tag());
    s_json_append_cstr(&json, ",\"name\":");
    s_json_append_escaped_string(&json, value->name);
    s_json_append_cstr(&json, ",\"total_bits\":");
    s_json_append_fmt(&json, "%d", value->total_bits);
    s_json_append_cstr(&json, ",\"mantissa_bits\":");
    s_json_append_fmt(&json, "%d", value->mantissa_bits);
    s_json_append_cstr(&json, ",\"exponent_bits\":");
    s_json_append_fmt(&json, "%d", value->exponent_bits);
    s_json_append_cstr(&json, ",\"exponent_bias\":");
    s_json_append_fmt(&json, "%d", value->exponent_bias);
    s_json_append_cstr(&json, ",\"radix\":");
    s_json_append_fmt(&json, "%d", value->radix);
    s_json_append_cstr(&json, ",\"epsilon\":");
    s_json_append_fmt(&json, "%.17g", value->epsilon);
    s_json_append_cstr(&json, ",\"min_positive\":");
    s_json_append_fmt(&json, "%.17g", value->min_positive);
    s_json_append_cstr(&json, ",\"min_normal\":");
    s_json_append_fmt(&json, "%.17g", value->min_normal);
    s_json_append_cstr(&json, ",\"max_finite\":");
    s_json_append_fmt(&json, "%.17g", value->max_finite);
    s_json_append_cstr(&json, "}");

    return s_json_finish(&json, buffer, buffer_capacity, out_length);
}

HALA_EXPORT hala_status_t hala_fp_export_round_snapshot_json(
    const hala_fp_round_snapshot_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length)
{
    s_json_buffer_t json = { buffer, buffer_capacity, 0u, 0 };
    if (!value) return HALA_ERR_NULL_PTR;

    s_json_append_cstr(&json, "{");
    s_json_append_cstr(&json, "\"object_id\":\"rounding_mode_snapshot\"");
    s_json_append_cstr(&json, ",\"version_tag\":");
    s_json_append_escaped_string(&json, s_bridge_version_tag());
    s_json_append_cstr(&json, ",\"current_mode\":");
    s_json_append_escaped_string(&json, s_round_mode_name(value->current_mode));
    s_json_append_cstr(&json, ",\"previous_mode\":");
    s_json_append_escaped_string(&json, s_round_mode_name(value->previous_mode));
    s_json_append_cstr(&json, ",\"timestamp_ns\":");
    s_json_append_fmt(&json, "%llu", (unsigned long long)value->timestamp_ns);
    s_json_append_cstr(&json, ",\"switch_count\":");
    s_json_append_fmt(&json, "%u", value->switch_count);
    s_json_append_cstr(&json, ",\"thread_local\":true");
    s_json_append_cstr(&json, "}");

    return s_json_finish(&json, buffer, buffer_capacity, out_length);
}

HALA_EXPORT hala_status_t hala_fp_export_exception_flags_json(
    const hala_fp_exception_flags_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length)
{
    s_json_buffer_t json = { buffer, buffer_capacity, 0u, 0 };
    if (!value) return HALA_ERR_NULL_PTR;

    s_json_append_cstr(&json, "{");
    s_json_append_cstr(&json, "\"object_id\":\"exception_flag_record\"");
    s_json_append_cstr(&json, ",\"version_tag\":");
    s_json_append_escaped_string(&json, s_bridge_version_tag());
    s_json_append_cstr(&json, ",\"diagnostic_tags\":[\"runtime.error_model\",\"runtime.diagnostic_tags\",\"numeric.float_model\"]");
    s_json_append_cstr(&json, ",\"active_flags\":");
    s_json_append_active_flags(&json, value->active_flags);
    s_json_append_cstr(&json, ",\"invalid\":");
    s_json_append_exception_detail(&json, &value->invalid);
    s_json_append_cstr(&json, ",\"division_by_zero\":");
    s_json_append_exception_detail(&json, &value->divbyzero);
    s_json_append_cstr(&json, ",\"overflow\":");
    s_json_append_exception_detail(&json, &value->overflow);
    s_json_append_cstr(&json, ",\"underflow\":");
    s_json_append_exception_detail(&json, &value->underflow);
    s_json_append_cstr(&json, ",\"inexact\":");
    s_json_append_exception_detail(&json, &value->inexact);
    s_json_append_cstr(&json, "}");

    return s_json_finish(&json, buffer, buffer_capacity, out_length);
}

HALA_EXPORT hala_status_t hala_fp_export_reference_compare_json(
    const hala_fp_reference_compare_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length)
{
    s_json_buffer_t json = { buffer, buffer_capacity, 0u, 0 };
    if (!value) return HALA_ERR_NULL_PTR;

    s_json_append_cstr(&json, "{");
    s_json_append_cstr(&json, "\"object_id\":\"reference_comparison_archive\"");
    s_json_append_cstr(&json, ",\"version_tag\":");
    s_json_append_escaped_string(&json, s_bridge_version_tag());
    s_json_append_cstr(&json, ",\"diagnostic_tags\":[\"runtime.error_model\",\"runtime.diagnostic_tags\",\"array.tensor_sparse_container\",\"numeric.special_function_core\"]");
    s_json_append_cstr(&json, ",\"computed\":");
    s_json_append_fmt(&json, "%.17g", value->computed);
    s_json_append_cstr(&json, ",\"reference\":");
    s_json_append_fmt(&json, "%.17g", value->reference);
    s_json_append_cstr(&json, ",\"absolute_error\":");
    s_json_append_fmt(&json, "%.17g", value->absolute_error);
    s_json_append_cstr(&json, ",\"relative_error\":");
    s_json_append_fmt(&json, "%.17g", value->relative_error);
    s_json_append_cstr(&json, ",\"ulp_error\":");
    s_json_append_fmt(&json, "%lld", (long long)value->ulp_error);
    s_json_append_cstr(&json, ",\"tolerance_abs\":");
    s_json_append_fmt(&json, "%.17g", value->tolerance_abs);
    s_json_append_cstr(&json, ",\"tolerance_rel\":");
    s_json_append_fmt(&json, "%.17g", value->tolerance_rel);
    s_json_append_cstr(&json, ",\"tolerance_ulp\":");
    s_json_append_fmt(&json, "%lld", (long long)value->tolerance_ulp);
    s_json_append_cstr(&json, ",\"within_abs_tol\":");
    s_json_append_bool(&json, value->within_abs_tol != 0);
    s_json_append_cstr(&json, ",\"within_rel_tol\":");
    s_json_append_bool(&json, value->within_rel_tol != 0);
    s_json_append_cstr(&json, ",\"within_ulp_tol\":");
    s_json_append_bool(&json, value->within_ulp_tol != 0);
    s_json_append_cstr(&json, ",\"both_nan\":");
    s_json_append_bool(&json, value->both_nan != 0);
    s_json_append_cstr(&json, ",\"both_inf\":");
    s_json_append_bool(&json, value->both_inf != 0);
    s_json_append_cstr(&json, ",\"passed\":");
    s_json_append_bool(&json, hala_fp_ref_passed(value));
    s_json_append_cstr(&json, ",\"interpretation\":");
    s_json_append_escaped_string(&json, s_reference_compare_interpretation(value));
    s_json_append_cstr(&json, "}");

    return s_json_finish(&json, buffer, buffer_capacity, out_length);
}

HALA_EXPORT hala_status_t hala_fp_get_foundation_carrier(
    hala_fp_foundation_carrier_t* out)
{
    if (!out) {
        return HALA_ERR_NULL_PTR;
    }
    *out = s_foundation_carrier;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fp_export_foundation_carrier_json(
    const hala_fp_foundation_carrier_t* value,
    char* buffer,
    size_t buffer_capacity,
    size_t* out_length)
{
    s_json_buffer_t json = { buffer, buffer_capacity, 0u, 0 };
    uint32_t index = 0u;

    if (!value) {
        return HALA_ERR_NULL_PTR;
    }

    s_json_append_cstr(&json, "{");
    s_json_append_cstr(&json, "\"object_id\":\"float_model_foundation_carrier\"");
    s_json_append_cstr(&json, ",\"packet_id\":");
    s_json_append_escaped_string(&json, value->packet_id);
    s_json_append_cstr(&json, ",\"stage\":");
    s_json_append_escaped_string(&json, value->stage);
    s_json_append_cstr(&json, ",\"freeze_status\":");
    s_json_append_escaped_string(&json, value->freeze_status);
    s_json_append_cstr(&json, ",\"version_tag\":");
    s_json_append_escaped_string(&json, value->version_tag);
    s_json_append_cstr(&json, ",\"result_object_pack_id\":");
    s_json_append_escaped_string(&json, value->result_object_pack_id);
    s_json_append_cstr(&json, ",\"diagnostic_cache_pack_id\":");
    s_json_append_escaped_string(&json, value->diagnostic_cache_pack_id);
    s_json_append_cstr(&json, ",\"workspace_entry_id\":");
    s_json_append_escaped_string(&json, value->workspace_entry_id);
    s_json_append_cstr(&json, ",\"diagnostic_tags\":[");
    for (index = 0u; index < 3u; ++index) {
        if (index != 0u) {
            s_json_append_char(&json, ',');
        }
        s_json_append_escaped_string(&json, value->diagnostic_tags[index]);
    }
    s_json_append_cstr(&json, "]");
    s_json_append_cstr(&json, ",\"formal_objects\":[");
    for (index = 0u; index < value->formal_object_count; ++index) {
        const hala_fp_formal_object_carrier_route_t* route =
            value->formal_object_routes ? &value->formal_object_routes[index] : NULL;
        if (index != 0u) {
            s_json_append_char(&json, ',');
        }
        s_json_append_cstr(&json, "{");
        s_json_append_cstr(&json, "\"object_id\":");
        s_json_append_escaped_string(&json, route ? route->object_id : NULL);
        s_json_append_cstr(&json, ",\"result_object_route\":");
        s_json_append_escaped_string(&json, route ? route->result_object_route : NULL);
        s_json_append_cstr(&json, ",\"diagnostic_cache_route\":");
        s_json_append_escaped_string(&json, route ? route->diagnostic_cache_route : NULL);
        s_json_append_cstr(&json, ",\"workspace_entry_routes\":{");
        s_json_append_cstr(&json, "\"desktop_shell_workspace\":");
        s_json_append_escaped_string(&json, route ? route->desktop_workspace_route : NULL);
        s_json_append_cstr(&json, ",\"task_scheduler\":");
        s_json_append_escaped_string(&json, route ? route->task_scheduler_route : NULL);
        s_json_append_cstr(&json, ",\"project_space\":");
        s_json_append_escaped_string(&json, route ? route->project_space_route : NULL);
        s_json_append_cstr(&json, "}}");
    }
    s_json_append_cstr(&json, "]}");

    return s_json_finish(&json, buffer, buffer_capacity, out_length);
}

hala_status_t hala_fp_env_create(hala_fp_env_t* env)
{
    if (!env) return HALA_ERR_NULL_PTR;
    memset(env, 0, sizeof(*env));
    env->precision = s_family_f64;
    if (hala_fp_save_round_snapshot(&env->rounding) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_get_exception_flags(&env->exceptions) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

hala_status_t hala_fp_env_save(hala_fp_env_t* env)
{
    if (!env) return HALA_ERR_NULL_PTR;
    if (hala_fp_save_round_snapshot(&env->rounding) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (hala_fp_get_exception_flags(&env->exceptions) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

hala_status_t hala_fp_env_restore(const hala_fp_env_t* env)
{
    if (!env) return HALA_ERR_NULL_PTR;
    if (hala_fp_restore_round_snapshot(&env->rounding) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    s_ensure_exc_init();
#ifdef _WIN32
    _clearfp();
#else
    feclearexcept(FE_ALL_EXCEPT);
#endif
    tls_exc = env->exceptions;
    tls_exc_init = 1;
    return HALA_OK;
}

hala_status_t hala_fp_env_destroy(hala_fp_env_t* env)
{
    if (!env) return HALA_ERR_NULL_PTR;
    memset(env, 0, sizeof(*env));
    return HALA_OK;
}
