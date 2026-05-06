/**
 * formatbridge.c - Data format bridge (CSV, binary)
 * Topic 24. Pure C11.
 */
#define HALA_BUILDING
#include "../include/hala_formatbridge.h"
#include "../include/hala_error_macros.h"
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

static int s_is_horizontal_space(char ch) {
    return ch == ' ' || ch == '\t' || ch == '\f' || ch == '\v';
}

static int s_is_padding_space(char ch, char delimiter) {
    return ch != delimiter && s_is_horizontal_space(ch);
}

static void s_skip_horizontal_space(const char** cursor) {
    if (!cursor || !*cursor) {
        return;
    }
    while (s_is_horizontal_space(**cursor)) {
        ++(*cursor);
    }
}

static void s_skip_padding_space(const char** cursor, char delimiter) {
    if (!cursor || !*cursor) {
        return;
    }
    while (s_is_padding_space(**cursor, delimiter)) {
        ++(*cursor);
    }
}

static void s_skip_line_ending(const char** cursor) {
    if (!cursor || !*cursor) {
        return;
    }
    if (**cursor == '\r') {
        ++(*cursor);
    }
    if (**cursor == '\n') {
        ++(*cursor);
    }
}

static void s_skip_to_next_line(const char** cursor) {
    if (!cursor || !*cursor) {
        return;
    }
    while (**cursor != '\0' && **cursor != '\r' && **cursor != '\n') {
        ++(*cursor);
    }
    s_skip_line_ending(cursor);
}

static void s_skip_utf8_bom(const char** cursor) {
    if (!cursor || !*cursor) {
        return;
    }
    if (strncmp(*cursor, "\xEF\xBB\xBF", 3) == 0) {
        *cursor += 3;
    }
}

static int s_parse_int32_span(const char* begin, const char* end, int32_t* value) {
    char* parse_end = (char*)begin;
    long parsed = 0;
    if (!begin || !end || !value || begin > end) {
        return 0;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    if (begin == end) {
        return 0;
    }
    errno = 0;
    parsed = strtol(begin, &parse_end, 10);
    if (parse_end == begin || errno == ERANGE || parsed < 0 || parsed > INT32_MAX) {
        return 0;
    }
    while (parse_end < end && s_is_horizontal_space(*parse_end)) {
        ++parse_end;
    }
    if (parse_end != end) {
        return 0;
    }
    *value = (int32_t)parsed;
    return 1;
}

static hala_status_t s_copy_trimmed_text(const char* begin, const char* end,
                                         char* dst, int32_t dst_size) {
    size_t len = 0;
    if (!begin || !end || begin > end) {
        return HALA_ERR_INVALID_ARG;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    if (!dst) {
        return HALA_OK;
    }
    if (dst_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    len = (size_t)(end - begin);
    if (len >= (size_t)dst_size) {
        dst[0] = '\0';
        return HALA_ERR_INVALID_ARG;
    }
    if (len > 0) {
        memcpy(dst, begin, len);
    }
    dst[len] = '\0';
    return HALA_OK;
}

#define HALA_FMT_MP_SCHEMA_VERSION 1
#define HALA_FMT_MP_PACK_ID "multiprecision_result_object_pack"
#define HALA_FMT_MP_VERSION_TAG "hala.numeric.multiprecision.foundation.v1"
#define HALA_FMT_MP_ASSET_BUNDLE "project_package.multiprecision_foundation"
#define HALA_FMT_MP_ENCODING "utf-8"
#define HALA_FMT_MP_DEFAULT_UNIT "dimensionless"
#define HALA_FMT_MP_SESSION_ROUTE "hala://project/numeric/multiprecision/result-pack/multiprecision_session_summary"
#define HALA_FMT_MP_TRACE_ROUTE "hala://project/numeric/multiprecision/result-pack/precision_switch_trace_archive"
#define HALA_FMT_MP_PROMOTION_ROUTE "hala://project/numeric/multiprecision/result-pack/promotion_strategy_card_record"
#define HALA_FMT_MP_TRUSTED_ROUTE "hala://project/numeric/multiprecision/result-pack/trusted_result_archive"
#define HALA_FMT_IV_SCHEMA_VERSION 1
#define HALA_FMT_IV_PACK_ID "interval_result_object_pack"
#define HALA_FMT_IV_VERSION_TAG "hala.numeric.interval.foundation.v1"
#define HALA_FMT_IV_ASSET_BUNDLE "project_package.interval_foundation"
#define HALA_FMT_IV_ENCODING "utf-8"
#define HALA_FMT_IV_DEFAULT_UNIT "dimensionless"
#define HALA_FMT_IV_DECLARED_PRECISION "F64"
#define HALA_FMT_IV_INTERVAL_ROUTE "hala://data/numeric/interval/result-pack/interval_object"
#define HALA_FMT_IV_EVIDENCE_ROUTE "hala://data/numeric/interval/result-pack/bounding_error_evidence"
#define HALA_FMT_IV_CONTRACTION_ROUTE "hala://data/numeric/interval/result-pack/range_contraction_record"
#define HALA_FMT_IV_ASSERTION_ROUTE "hala://data/numeric/interval/result-pack/trusted_assertion_card"
#define HALA_FMT_FM_SCHEMA_VERSION 1
#define HALA_FMT_FM_PACK_ID "float_model_result_object_pack"
#define HALA_FMT_FM_VERSION_TAG "hala.numeric.float_model.foundation.v1"
#define HALA_FMT_FM_ASSET_BUNDLE "workspace_entry.numeric_float_model"
#define HALA_FMT_FM_ENCODING "utf-8"
#define HALA_FMT_FM_DEFAULT_UNIT "dimensionless"
#define HALA_FMT_FM_PRECISION_ROUTE "hala://project/numeric/float-model-assets/precision_family_declaration"
#define HALA_FMT_FM_ROUNDING_ROUTE "hala://project/numeric/float-model-assets/rounding_mode_snapshot"
#define HALA_FMT_FM_EXCEPTION_ROUTE "hala://project/numeric/float-model-assets/exception_flag_record"
#define HALA_FMT_FM_COMPARISON_ROUTE "hala://project/numeric/float-model-assets/reference_comparison_archive"
#define HALA_FMT_FM_PRECISION_OBJECT_ID "precision_family_declaration"
#define HALA_FMT_FM_ROUNDING_OBJECT_ID "rounding_mode_snapshot"
#define HALA_FMT_FM_EXCEPTION_OBJECT_ID "exception_flag_record"
#define HALA_FMT_FM_REFERENCE_OBJECT_ID "reference_comparison_archive"
#define HALA_FMT_FM_EXCEPTION_ASSET_PATH "\xE6\x95\xB0\xE5\x80\xBC\xE5\x86\x85\xE6\xA0\xB8\xE7\xBB\x93\xE6\x9E\x9C\xE5\xAF\xB9\xE8\xB1\xA1\xE5\x8C\x85\x2F\x65\x78\x63\x65\x70\x74\x69\x6F\x6E\x5F\x66\x6C\x61\x67\x5F\x72\x65\x63\x6F\x72\x64"
#define HALA_FMT_FM_REFERENCE_ASSET_PATH "\xE6\x95\xB0\xE5\x80\xBC\xE5\x86\x85\xE6\xA0\xB8\xE7\xBB\x93\xE6\x9E\x9C\xE5\xAF\xB9\xE8\xB1\xA1\xE5\x8C\x85\x2F\x72\x65\x66\x65\x72\x65\x6E\x63\x65\x5F\x63\x6F\x6D\x70\x61\x72\x69\x73\x6F\x6E\x5F\x61\x72\x63\x68\x69\x76\x65"
#define HALA_FMT_FM_DIAGNOSTIC_TAG0 "runtime.error_model"
#define HALA_FMT_FM_DIAGNOSTIC_TAG1 "runtime.diagnostic_tags"

static int s_parse_uint32_span(const char* begin, const char* end, uint32_t* value) {
    char* parse_end = (char*)begin;
    unsigned long parsed = 0;
    if (!begin || !end || !value || begin > end) {
        return 0;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    if (begin == end) {
        return 0;
    }
    errno = 0;
    parsed = strtoul(begin, &parse_end, 10);
    if (parse_end == begin || errno == ERANGE || parsed > UINT32_MAX) {
        return 0;
    }
    while (parse_end < end && s_is_horizontal_space(*parse_end)) {
        ++parse_end;
    }
    if (parse_end != end) {
        return 0;
    }
    *value = (uint32_t)parsed;
    return 1;
}

static int s_parse_uint64_span(const char* begin, const char* end, uint64_t* value) {
    char* parse_end = (char*)begin;
    unsigned long long parsed = 0;
    if (!begin || !end || !value || begin > end) {
        return 0;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    if (begin == end) {
        return 0;
    }
    errno = 0;
    parsed = strtoull(begin, &parse_end, 10);
    if (parse_end == begin ||
        (errno == ERANGE && (parsed == HUGE_VAL || parsed == -HUGE_VAL))) {
        return 0;
    }
    while (parse_end < end && s_is_horizontal_space(*parse_end)) {
        ++parse_end;
    }
    if (parse_end != end) {
        return 0;
    }
    *value = (uint64_t)parsed;
    return 1;
}

static int s_parse_int64_span(const char* begin, const char* end, int64_t* value) {
    char* parse_end = (char*)begin;
    long long parsed = 0;
    if (!begin || !end || !value || begin > end) {
        return 0;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    if (begin == end) {
        return 0;
    }
    errno = 0;
    parsed = strtoll(begin, &parse_end, 10);
    if (parse_end == begin) {
        return 0;
    }
    if (errno == ERANGE && (isinf(parsed) || parsed == 0.0)) {
        return 0;
    }
    while (parse_end < end && s_is_horizontal_space(*parse_end)) {
        ++parse_end;
    }
    if (parse_end != end) {
        return 0;
    }
    *value = (int64_t)parsed;
    return 1;
}

static int s_parse_double_span(const char* begin, const char* end, double* value) {
    char* parse_end = (char*)begin;
    double parsed = 0.0;
    if (!begin || !end || !value || begin > end) {
        return 0;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    if (begin == end) {
        return 0;
    }
    errno = 0;
    parsed = strtod(begin, &parse_end);
    if (parse_end == begin) {
        return 0;
    }
    if (errno == ERANGE && (parsed == HUGE_VAL || parsed == -HUGE_VAL)) {
        return 0;
    }
    while (parse_end < end && s_is_horizontal_space(*parse_end)) {
        ++parse_end;
    }
    if (parse_end != end) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int s_parse_fp_double_span(const char* begin, const char* end, double* value) {
    char* parse_end = (char*)begin;
    double parsed = 0.0;
    if (!begin || !end || !value || begin > end) {
        return 0;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    if (begin == end) {
        return 0;
    }
    errno = 0;
    parsed = strtod(begin, &parse_end);
    if (parse_end == begin) {
        return 0;
    }
    while (parse_end < end && s_is_horizontal_space(*parse_end)) {
        ++parse_end;
    }
    if (parse_end != end) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static const char* s_precision_name(hala_mp_precision_t prec) {
    switch (prec) {
        case HALA_MP_PREC_F64: return "F64";
        case HALA_MP_PREC_DD:  return "DD";
        case HALA_MP_PREC_QD:  return "QD";
        case HALA_MP_PREC_ARB: return "ARB";
        default: return NULL;
    }
}

static int s_parse_precision_span(const char* begin,
                                  const char* end,
                                  hala_mp_precision_t* value) {
    char text[32];
    hala_status_t status = s_copy_trimmed_text(begin, end, text, (int32_t)sizeof(text));
    if (status != HALA_OK) {
        return 0;
    }
    if (strcmp(text, "F64") == 0) {
        *value = HALA_MP_PREC_F64;
        return 1;
    }
    if (strcmp(text, "DD") == 0) {
        *value = HALA_MP_PREC_DD;
        return 1;
    }
    if (strcmp(text, "QD") == 0) {
        *value = HALA_MP_PREC_QD;
        return 1;
    }
    if (strcmp(text, "ARB") == 0 || strcmp(text, "Arbitrary") == 0) {
        *value = HALA_MP_PREC_ARB;
        return 1;
    }
    return 0;
}

static const char* s_promote_policy_name(hala_mp_promote_policy_t policy) {
    switch (policy) {
        case HALA_MP_PROMOTE_NEVER:   return "NEVER";
        case HALA_MP_PROMOTE_ON_LOSS: return "ON_LOSS";
        case HALA_MP_PROMOTE_ON_ILL:  return "ON_ILL";
        case HALA_MP_PROMOTE_ALWAYS:  return "ALWAYS";
        default: return NULL;
    }
}

static int s_parse_promote_policy_span(const char* begin,
                                       const char* end,
                                       hala_mp_promote_policy_t* value) {
    char text[32];
    hala_status_t status = s_copy_trimmed_text(begin, end, text, (int32_t)sizeof(text));
    if (status != HALA_OK) {
        return 0;
    }
    if (strcmp(text, "NEVER") == 0) {
        *value = HALA_MP_PROMOTE_NEVER;
        return 1;
    }
    if (strcmp(text, "ON_LOSS") == 0) {
        *value = HALA_MP_PROMOTE_ON_LOSS;
        return 1;
    }
    if (strcmp(text, "ON_ILL") == 0) {
        *value = HALA_MP_PROMOTE_ON_ILL;
        return 1;
    }
    if (strcmp(text, "ALWAYS") == 0) {
        *value = HALA_MP_PROMOTE_ALWAYS;
        return 1;
    }
    return 0;
}

static hala_status_t s_parse_key_value_line(const char* begin,
                                            const char* end,
                                            char* key,
                                            int32_t key_size,
                                            char* value,
                                            int32_t value_size) {
    const char* colon = begin;
    if (!begin || !end || !key || !value || begin > end || key_size <= 0 || value_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    while (begin < end && s_is_horizontal_space(*begin)) {
        ++begin;
    }
    while (end > begin && s_is_horizontal_space(end[-1])) {
        --end;
    }
    while (colon < end && *colon != ':') {
        ++colon;
    }
    if (colon == end || colon == begin) {
        return HALA_ERR_INVALID_ARG;
    }
    if (s_copy_trimmed_text(begin, colon, key, key_size) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (s_copy_trimmed_text(colon + 1, end, value, value_size) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static hala_status_t s_appendf(char* buf, int32_t buf_size, int32_t* pos, const char* fmt, ...) {
    va_list args;
    int written = 0;
    if (!buf || !pos || !fmt || buf_size <= 0 || *pos < 0 || *pos >= buf_size) {
        return HALA_ERR_INVALID_ARG;
    }
    va_start(args, fmt);
    written = vsnprintf(buf + *pos, (size_t)(buf_size - *pos), fmt, args);
    va_end(args);
    if (written < 0 || *pos + written >= buf_size) {
        buf[buf_size - 1] = '\0';
        return HALA_ERR_INVALID_ARG;
    }
    *pos += written;
    return HALA_OK;
}

static hala_status_t s_copy_trace_reason(char* dst, int32_t dst_size, const char* src) {
    size_t len = 0;
    if (!dst || dst_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!src) {
        dst[0] = '\0';
        return HALA_OK;
    }
    len = strlen(src);
    if (len >= (size_t)dst_size) {
        dst[0] = '\0';
        return HALA_ERR_INVALID_ARG;
    }
    memcpy(dst, src, len + 1u);
    return HALA_OK;
}

static hala_status_t s_copy_optional_text(char* dst, int32_t dst_size, const char* src) {
    return s_copy_trace_reason(dst, dst_size, src);
}

static uint64_t s_timestamp_ns_now(void) {
    time_t seconds = time(NULL);
    if (seconds < 0) {
        return 0u;
    }
    return (uint64_t)seconds * 1000000000ull;
}

static const char* s_interval_class_name(hala_iv_class_t cls) {
    switch (cls) {
        case HALA_IV_PROPER:   return "PROPER";
        case HALA_IV_EMPTY:    return "EMPTY";
        case HALA_IV_ENTIRE:   return "ENTIRE";
        case HALA_IV_HALF_INF: return "HALF_INF";
        case HALA_IV_POINT:    return "POINT";
        case HALA_IV_INVALID:  return "INVALID";
        default: return NULL;
    }
}

static int s_parse_interval_class_span(const char* begin,
                                       const char* end,
                                       hala_iv_class_t* value) {
    char text[32];
    hala_status_t status = s_copy_trimmed_text(begin, end, text, (int32_t)sizeof(text));
    if (status != HALA_OK) {
        return 0;
    }
    if (strcmp(text, "PROPER") == 0) {
        *value = HALA_IV_PROPER;
        return 1;
    }
    if (strcmp(text, "EMPTY") == 0) {
        *value = HALA_IV_EMPTY;
        return 1;
    }
    if (strcmp(text, "ENTIRE") == 0) {
        *value = HALA_IV_ENTIRE;
        return 1;
    }
    if (strcmp(text, "HALF_INF") == 0) {
        *value = HALA_IV_HALF_INF;
        return 1;
    }
    if (strcmp(text, "POINT") == 0) {
        *value = HALA_IV_POINT;
        return 1;
    }
    if (strcmp(text, "INVALID") == 0) {
        *value = HALA_IV_INVALID;
        return 1;
    }
    return 0;
}

static const char* s_interval_assert_type_name(hala_iv_assert_type_t type) {
    switch (type) {
        case HALA_IV_ASSERT_CONTAINS: return "CONTAINS";
        case HALA_IV_ASSERT_EXCLUDES: return "EXCLUDES";
        case HALA_IV_ASSERT_POSITIVE: return "POSITIVE";
        case HALA_IV_ASSERT_NEGATIVE: return "NEGATIVE";
        case HALA_IV_ASSERT_BOUNDED:  return "BOUNDED";
        case HALA_IV_ASSERT_MONOTONE: return "MONOTONE";
        default: return NULL;
    }
}

static int s_parse_interval_assert_type_span(const char* begin,
                                             const char* end,
                                             hala_iv_assert_type_t* value) {
    char text[32];
    hala_status_t status = s_copy_trimmed_text(begin, end, text, (int32_t)sizeof(text));
    if (status != HALA_OK) {
        return 0;
    }
    if (strcmp(text, "CONTAINS") == 0) {
        *value = HALA_IV_ASSERT_CONTAINS;
        return 1;
    }
    if (strcmp(text, "EXCLUDES") == 0) {
        *value = HALA_IV_ASSERT_EXCLUDES;
        return 1;
    }
    if (strcmp(text, "POSITIVE") == 0) {
        *value = HALA_IV_ASSERT_POSITIVE;
        return 1;
    }
    if (strcmp(text, "NEGATIVE") == 0) {
        *value = HALA_IV_ASSERT_NEGATIVE;
        return 1;
    }
    if (strcmp(text, "BOUNDED") == 0) {
        *value = HALA_IV_ASSERT_BOUNDED;
        return 1;
    }
    if (strcmp(text, "MONOTONE") == 0) {
        *value = HALA_IV_ASSERT_MONOTONE;
        return 1;
    }
    return 0;
}

static const char* s_fp_round_mode_name(hala_fp_round_mode_t mode) {
    switch (mode) {
        case HALA_FP_ROUND_NEAREST_EVEN:   return "nearest_even";
        case HALA_FP_ROUND_TOWARD_ZERO:    return "toward_zero";
        case HALA_FP_ROUND_TOWARD_POS_INF: return "toward_pos_inf";
        case HALA_FP_ROUND_TOWARD_NEG_INF: return "toward_neg_inf";
        case HALA_FP_ROUND_NEAREST_AWAY:   return "nearest_away";
        default: return NULL;
    }
}

static int s_parse_fp_round_mode_span(const char* begin,
                                      const char* end,
                                      hala_fp_round_mode_t* value) {
    char text[32];
    hala_status_t status = s_copy_trimmed_text(begin, end, text, (int32_t)sizeof(text));
    if (status != HALA_OK) {
        return 0;
    }
    if (strcmp(text, "nearest_even") == 0 || strcmp(text, "NEAREST_EVEN") == 0) {
        *value = HALA_FP_ROUND_NEAREST_EVEN;
        return 1;
    }
    if (strcmp(text, "toward_zero") == 0 || strcmp(text, "TOWARD_ZERO") == 0) {
        *value = HALA_FP_ROUND_TOWARD_ZERO;
        return 1;
    }
    if (strcmp(text, "toward_pos_inf") == 0 || strcmp(text, "TOWARD_POS_INF") == 0) {
        *value = HALA_FP_ROUND_TOWARD_POS_INF;
        return 1;
    }
    if (strcmp(text, "toward_neg_inf") == 0 || strcmp(text, "TOWARD_NEG_INF") == 0) {
        *value = HALA_FP_ROUND_TOWARD_NEG_INF;
        return 1;
    }
    if (strcmp(text, "nearest_away") == 0 || strcmp(text, "NEAREST_AWAY") == 0) {
        *value = HALA_FP_ROUND_NEAREST_AWAY;
        return 1;
    }
    return 0;
}

static int s_parse_bool01_span(const char* begin, const char* end, int32_t* value)
{
    int32_t parsed = 0;
    if (!value) {
        return 0;
    }
    if (!s_parse_int32_span(begin, end, &parsed)) {
        return 0;
    }
    if (parsed != 0 && parsed != 1) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int32_t s_float_model_precision_is_proxy(const hala_fp_precision_family_t* family)
{
    if (!family || !family->name) {
        return 0;
    }
    if (strcmp(family->name, "float80") == 0 || strcmp(family->name, "float128") == 0) {
        return 1;
    }
    return family->total_bits > 64 ? 1 : 0;
}

static const char* s_fp_exception_name(hala_fp_exception_t exception)
{
    switch ((uint32_t)exception) {
        case HALA_FP_EXC_INVALID:   return "invalid";
        case HALA_FP_EXC_DIVBYZERO: return "division_by_zero";
        case HALA_FP_EXC_OVERFLOW:  return "overflow";
        case HALA_FP_EXC_UNDERFLOW: return "underflow";
        case HALA_FP_EXC_INEXACT:   return "inexact";
        default: return NULL;
    }
}

static int s_parse_fp_exception_name_span(const char* begin,
                                          const char* end,
                                          uint32_t* mask)
{
    char text[32];
    hala_status_t status = HALA_OK;

    if (!mask) {
        return 0;
    }
    status = s_copy_trimmed_text(begin, end, text, (int32_t)sizeof(text));
    if (status != HALA_OK) {
        return 0;
    }
    if (strcmp(text, "invalid") == 0) {
        *mask = HALA_FP_EXC_INVALID;
        return 1;
    }
    if (strcmp(text, "division_by_zero") == 0 || strcmp(text, "divbyzero") == 0) {
        *mask = HALA_FP_EXC_DIVBYZERO;
        return 1;
    }
    if (strcmp(text, "overflow") == 0) {
        *mask = HALA_FP_EXC_OVERFLOW;
        return 1;
    }
    if (strcmp(text, "underflow") == 0) {
        *mask = HALA_FP_EXC_UNDERFLOW;
        return 1;
    }
    if (strcmp(text, "inexact") == 0) {
        *mask = HALA_FP_EXC_INEXACT;
        return 1;
    }
    return 0;
}

static uint32_t s_fp_exception_active_count(uint32_t mask)
{
    uint32_t count = 0u;
    mask &= (uint32_t)HALA_FP_EXC_ALL;
    while (mask != 0u) {
        count += (mask & 1u);
        mask >>= 1u;
    }
    return count;
}

static int s_float_model_detail_fields_complete(const hala_fp_exception_detail_t* detail,
                                                uint8_t fields)
{
    if (!detail) {
        return 0;
    }
    if (detail->trigger_count == 0u) {
        return fields == 0x31u || fields == 0x3Fu;
    }
    return fields == 0x3Fu;
}

static const char* s_reference_compare_interpretation(
    const hala_fp_reference_compare_t* compare)
{
    if (!compare) {
        return "";
    }
    if (compare->both_nan) {
        return "comparison passes because both values are NaN under the frozen archive policy";
    }
    if (compare->both_inf) {
        return "comparison passes because both values are same-sign infinity under the frozen archive policy";
    }
    if (hala_fp_ref_passed(compare)) {
        return "comparison passes only when abs, rel, and ulp gates all pass";
    }
    return "comparison fails because one or more gates exceeded the frozen archive policy";
}

static int s_fill_precision_family_by_name(const char* name,
                                           hala_fp_precision_family_t* out) {
    if (!name || !out) {
        return 0;
    }
    if (strcmp(name, "float32") == 0) {
        return hala_fp_get_family_f32(out) == HALA_OK;
    }
    if (strcmp(name, "float64") == 0) {
        return hala_fp_get_family_f64(out) == HALA_OK;
    }
    if (strcmp(name, "float80") == 0) {
        return hala_fp_get_family_f80(out) == HALA_OK;
    }
    if (strcmp(name, "float128") == 0) {
        return hala_fp_get_family_f128(out) == HALA_OK;
    }
    return 0;
}

static hala_status_t s_bind_pack_trace_storage(hala_fmt_multiprecision_pack_t* pack) {
    uint32_t i = 0;
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    if (pack->session.trace.count > HALA_MP_MAX_SWITCHES) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < pack->session.trace.count; ++i) {
        hala_status_t status = s_copy_trace_reason(
            pack->trace_reason_storage[i],
            HALA_FMT_MP_REASON_CAP,
            pack->session.trace.events[i].reason);
        if (status != HALA_OK) {
            return status;
        }
        pack->session.trace.events[i].reason = pack->trace_reason_storage[i];
    }
    for (; i < HALA_MP_MAX_SWITCHES; ++i) {
        pack->trace_reason_storage[i][0] = '\0';
        pack->session.trace.events[i].reason = pack->trace_reason_storage[i];
    }
    return HALA_OK;
}

static hala_status_t s_validate_multiprecision_pack(const hala_fmt_multiprecision_pack_t* pack) {
    uint32_t i = 0;
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    if (pack->schema_version != HALA_FMT_MP_SCHEMA_VERSION) {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->pack_id, HALA_FMT_MP_PACK_ID) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->pack_id[0] == '\0' || pack->version_tag[0] == '\0' ||
        pack->asset_bundle[0] == '\0' ||
        pack->encoding[0] == '\0' || pack->unit[0] == '\0' ||
        pack->session_route[0] == '\0' || pack->trace_route[0] == '\0' ||
        pack->promotion_route[0] == '\0' || pack->trusted_route[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->asset_bundle, HALA_FMT_MP_ASSET_BUNDLE) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->encoding, HALA_FMT_MP_ENCODING) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->session_route, HALA_FMT_MP_SESSION_ROUTE) != 0 ||
        strcmp(pack->trace_route, HALA_FMT_MP_TRACE_ROUTE) != 0 ||
        strcmp(pack->promotion_route, HALA_FMT_MP_PROMOTION_ROUTE) != 0 ||
        strcmp(pack->trusted_route, HALA_FMT_MP_TRUSTED_ROUTE) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_precision_name(pack->declared_precision) ||
        !s_precision_name(pack->session.active_prec) ||
        !s_promote_policy_name(pack->session.promote.policy) ||
        !s_precision_name(pack->session.promote.max_prec) ||
        !s_precision_name(pack->session.trace.current_prec) ||
        !s_precision_name(pack->trusted.computed_at)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->session.trace.count > HALA_MP_MAX_SWITCHES) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < pack->session.trace.count; ++i) {
        if (!s_precision_name(pack->session.trace.events[i].from_prec) ||
            !s_precision_name(pack->session.trace.events[i].to_prec)) {
            return HALA_ERR_INVALID_ARG;
        }
        if (!pack->session.trace.events[i].reason) {
            return HALA_ERR_INVALID_ARG;
        }
    }
    return HALA_OK;
}

static hala_status_t s_bind_interval_pack_storage(hala_fmt_interval_pack_t* pack) {
    uint32_t i = 0;
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    if (pack->contraction_log.count > HALA_IV_MAX_CONTRACTIONS) {
        return HALA_ERR_INVALID_ARG;
    }
    HALA_CHECK(s_copy_optional_text(pack->evidence_source_storage,
                                    HALA_FMT_IV_SOURCE_CAP,
                                    pack->evidence.source));
    pack->evidence.source = pack->evidence_source_storage;
    HALA_CHECK(s_copy_optional_text(pack->assertion_desc_storage,
                                    HALA_FMT_IV_DESC_CAP,
                                    pack->assertion.description));
    pack->assertion.description = pack->assertion_desc_storage;
    for (i = 0; i < pack->contraction_log.count; ++i) {
        HALA_CHECK(s_copy_optional_text(pack->contraction_method_storage[i],
                                        HALA_FMT_IV_METHOD_CAP,
                                        pack->contraction_log.items[i].method));
        pack->contraction_log.items[i].method = pack->contraction_method_storage[i];
    }
    for (; i < HALA_IV_MAX_CONTRACTIONS; ++i) {
        pack->contraction_method_storage[i][0] = '\0';
        pack->contraction_log.items[i].method = pack->contraction_method_storage[i];
    }
    return HALA_OK;
}

static int s_interval_equal(hala_iv_t a, hala_iv_t b) {
    return a.lo == b.lo && a.hi == b.hi;
}

static hala_status_t s_validate_interval_pack(const hala_fmt_interval_pack_t* pack) {
    hala_iv_class_t actual_class = HALA_IV_INVALID;
    uint32_t i = 0;
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    if (pack->schema_version != HALA_FMT_IV_SCHEMA_VERSION) {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->pack_id, HALA_FMT_IV_PACK_ID) != 0 ||
        strcmp(pack->version_tag, HALA_FMT_IV_VERSION_TAG) != 0 ||
        strcmp(pack->asset_bundle, HALA_FMT_IV_ASSET_BUNDLE) != 0 ||
        strcmp(pack->encoding, HALA_FMT_IV_ENCODING) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->label[0] == '\0' || pack->unit[0] == '\0' ||
        pack->declared_precision[0] == '\0' ||
        pack->interval_route[0] == '\0' || pack->evidence_route[0] == '\0' ||
        pack->contraction_route[0] == '\0' || pack->assertion_route[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->declared_precision, HALA_FMT_IV_DECLARED_PRECISION) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->interval_route, HALA_FMT_IV_INTERVAL_ROUTE) != 0 ||
        strcmp(pack->evidence_route, HALA_FMT_IV_EVIDENCE_ROUTE) != 0 ||
        strcmp(pack->contraction_route, HALA_FMT_IV_CONTRACTION_ROUTE) != 0 ||
        strcmp(pack->assertion_route, HALA_FMT_IV_ASSERTION_ROUTE) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_interval_class_name(pack->interval_class) ||
        !s_interval_assert_type_name(pack->assertion.type)) {
        return HALA_ERR_INVALID_ARG;
    }
    actual_class = hala_iv_classify(pack->interval);
    if (pack->interval_class != actual_class) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->contraction_log.count > HALA_IV_MAX_CONTRACTIONS) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!pack->evidence.source || !pack->assertion.description) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_interval_equal(pack->evidence.interval, pack->interval) ||
        !s_interval_equal(pack->assertion.interval, pack->interval)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->evidence.width < 0.0 || pack->evidence.radius < 0.0 ||
        pack->evidence.relative_width < 0.0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->assertion.passed != 0 && pack->assertion.passed != 1) {
        return HALA_ERR_INVALID_ARG;
    }
    for (i = 0; i < pack->contraction_log.count; ++i) {
        if (!pack->contraction_log.items[i].method) {
            return HALA_ERR_INVALID_ARG;
        }
        if (pack->contraction_log.items[i].contraction_ratio < 0.0) {
            return HALA_ERR_INVALID_ARG;
        }
    }
    if (pack->contraction_log.count > 0u &&
        !s_interval_equal(pack->contraction_log.items[pack->contraction_log.count - 1u].after,
                          pack->interval)) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static hala_status_t s_bind_float_model_pack_storage(hala_fmt_float_model_pack_t* pack) {
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    HALA_CHECK(s_copy_optional_text(pack->precision_name_storage,
                                    HALA_FMT_FM_NAME_CAP,
                                    pack->precision_family.name));
    pack->precision_family.name = pack->precision_name_storage;
    HALA_CHECK(s_copy_optional_text(pack->invalid_location_storage,
                                    HALA_FMT_FM_LOCATION_CAP,
                                    pack->exception_flags.invalid.first_trigger_loc));
    pack->exception_flags.invalid.first_trigger_loc = pack->invalid_location_storage;
    HALA_CHECK(s_copy_optional_text(pack->divzero_location_storage,
                                    HALA_FMT_FM_LOCATION_CAP,
                                    pack->exception_flags.divbyzero.first_trigger_loc));
    pack->exception_flags.divbyzero.first_trigger_loc = pack->divzero_location_storage;
    HALA_CHECK(s_copy_optional_text(pack->overflow_location_storage,
                                    HALA_FMT_FM_LOCATION_CAP,
                                    pack->exception_flags.overflow.first_trigger_loc));
    pack->exception_flags.overflow.first_trigger_loc = pack->overflow_location_storage;
    HALA_CHECK(s_copy_optional_text(pack->underflow_location_storage,
                                    HALA_FMT_FM_LOCATION_CAP,
                                    pack->exception_flags.underflow.first_trigger_loc));
    pack->exception_flags.underflow.first_trigger_loc = pack->underflow_location_storage;
    HALA_CHECK(s_copy_optional_text(pack->inexact_location_storage,
                                    HALA_FMT_FM_LOCATION_CAP,
                                    pack->exception_flags.inexact.first_trigger_loc));
    pack->exception_flags.inexact.first_trigger_loc = pack->inexact_location_storage;
    return HALA_OK;
}

static int s_fp_bool_flag_valid(int32_t value) {
    return value == 0 || value == 1;
}

static int s_fp_exception_mask_valid(uint32_t flags) {
    return (flags & ~((uint32_t)HALA_FP_EXC_ALL)) == 0u;
}

static hala_status_t s_validate_exception_detail(const hala_fp_exception_detail_t* detail) {
    if (!detail || !detail->first_trigger_loc) {
        return HALA_ERR_INVALID_ARG;
    }
    if (detail->trigger_count == 0u) {
        return HALA_OK;
    }
    if (detail->first_trigger_loc[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (detail->last_trigger_ns < detail->first_trigger_ns) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static hala_status_t s_validate_float_model_pack(const hala_fmt_float_model_pack_t* pack) {
    hala_fp_precision_family_t canonical_family;
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    if (pack->schema_version != HALA_FMT_FM_SCHEMA_VERSION) {
        return HALA_ERR_INVALID_ARG;
    }
    if (strcmp(pack->pack_id, HALA_FMT_FM_PACK_ID) != 0 ||
        strcmp(pack->version_tag, HALA_FMT_FM_VERSION_TAG) != 0 ||
        strcmp(pack->asset_bundle, HALA_FMT_FM_ASSET_BUNDLE) != 0 ||
        strcmp(pack->encoding, HALA_FMT_FM_ENCODING) != 0 ||
        strcmp(pack->precision_route, HALA_FMT_FM_PRECISION_ROUTE) != 0 ||
        strcmp(pack->rounding_route, HALA_FMT_FM_ROUNDING_ROUTE) != 0 ||
        strcmp(pack->exception_route, HALA_FMT_FM_EXCEPTION_ROUTE) != 0 ||
        strcmp(pack->comparison_route, HALA_FMT_FM_COMPARISON_ROUTE) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->label[0] == '\0' || pack->unit[0] == '\0' ||
        pack->precision_family.name == NULL || pack->precision_family.name[0] == '\0') {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_fill_precision_family_by_name(pack->precision_family.name, &canonical_family)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (pack->precision_family.total_bits <= 0 ||
        pack->precision_family.mantissa_bits <= 0 ||
        pack->precision_family.exponent_bits <= 0 ||
        pack->precision_family.exponent_bias <= 0 ||
        pack->precision_family.radix != canonical_family.radix ||
        pack->precision_family.has_infinity != canonical_family.has_infinity ||
        pack->precision_family.has_quiet_nan != canonical_family.has_quiet_nan ||
        pack->precision_family.has_signaling_nan != canonical_family.has_signaling_nan ||
        pack->precision_family.has_denorm != canonical_family.has_denorm) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_fp_round_mode_name(pack->rounding_snapshot.current_mode) ||
        !s_fp_round_mode_name(pack->rounding_snapshot.previous_mode)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_fp_exception_mask_valid(pack->exception_flags.active_flags)) {
        return HALA_ERR_INVALID_ARG;
    }
    HALA_CHECK(s_validate_exception_detail(&pack->exception_flags.invalid));
    HALA_CHECK(s_validate_exception_detail(&pack->exception_flags.divbyzero));
    HALA_CHECK(s_validate_exception_detail(&pack->exception_flags.overflow));
    HALA_CHECK(s_validate_exception_detail(&pack->exception_flags.underflow));
    HALA_CHECK(s_validate_exception_detail(&pack->exception_flags.inexact));
    if (!s_fp_bool_flag_valid(pack->reference_compare.within_abs_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_rel_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_ulp_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.both_nan) ||
        !s_fp_bool_flag_valid(pack->reference_compare.both_inf)) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static uint64_t s_exception_flags_last_timestamp(const hala_fp_exception_flags_t* flags) {
    uint64_t ts = 0u;
    if (!flags) {
        return 0u;
    }
    if (flags->invalid.last_trigger_ns > ts) ts = flags->invalid.last_trigger_ns;
    if (flags->divbyzero.last_trigger_ns > ts) ts = flags->divbyzero.last_trigger_ns;
    if (flags->overflow.last_trigger_ns > ts) ts = flags->overflow.last_trigger_ns;
    if (flags->underflow.last_trigger_ns > ts) ts = flags->underflow.last_trigger_ns;
    if (flags->inexact.last_trigger_ns > ts) ts = flags->inexact.last_trigger_ns;
    return ts;
}

static hala_status_t s_parse_delimited_text(const char* text, char delimiter,
                                            int32_t* rows, int32_t* cols,
                                            double* data,
                                            int32_t expected_rows,
                                            int32_t expected_cols) {
    const char* cursor = text;
    int32_t detected_rows = 0;
    int32_t detected_cols = 0;

    if (!text || !rows || !cols) {
        return HALA_ERR_NULL_PTR;
    }

    s_skip_utf8_bom(&cursor);
    while (*cursor != '\0') {
        const char* line = cursor;
        int32_t row_cols = 0;

        s_skip_horizontal_space(&line);
        if (*line == '\0') {
            break;
        }
        if (*line == '#') {
            cursor = line;
            s_skip_to_next_line(&cursor);
            continue;
        }
        if (*line == '\r' || *line == '\n') {
            cursor = line;
            s_skip_line_ending(&cursor);
            continue;
        }

        cursor = line;
        for (;;) {
            char* parse_end = (char*)cursor;
            double value = 0.0;

            s_skip_padding_space(&cursor, delimiter);
            if (*cursor == delimiter || *cursor == '\r' || *cursor == '\n' || *cursor == '\0') {
                return HALA_ERR_INVALID_ARG;
            }

            value = strtod(cursor, &parse_end);
            if (parse_end == cursor) {
                return HALA_ERR_INVALID_ARG;
            }

            if (data) {
                if (detected_rows >= expected_rows || row_cols >= expected_cols) {
                    return HALA_ERR_INVALID_ARG;
                }
                data[(int64_t)detected_rows * expected_cols + row_cols] = value;
            }

            ++row_cols;
            cursor = parse_end;
            s_skip_padding_space(&cursor, delimiter);
            if (*cursor == delimiter) {
                ++cursor;
                continue;
            }
            if (*cursor == '\0' || *cursor == '\r' || *cursor == '\n') {
                break;
            }
            return HALA_ERR_INVALID_ARG;
        }

        if (detected_cols == 0) {
            detected_cols = row_cols;
        } else if (row_cols != detected_cols) {
            return HALA_ERR_INVALID_ARG;
        }
        ++detected_rows;
        s_skip_line_ending(&cursor);
    }

    *rows = detected_rows;
    *cols = detected_cols;
    if (data && (detected_rows != expected_rows || detected_cols != expected_cols)) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static hala_status_t s_validate_matrix_shape(int32_t rows, int32_t cols,
                                             int64_t* element_count,
                                             int64_t* bytes_needed) {
    if (!element_count || !bytes_needed || rows < 0 || cols < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    *element_count = (int64_t)rows * (int64_t)cols;
    *bytes_needed = HALA_FMT_MATRIX_BINARY_HEADER_BYTES + (*element_count) * (int64_t)sizeof(double);
    if (*bytes_needed < HALA_FMT_MATRIX_BINARY_HEADER_BYTES || *bytes_needed > INT32_MAX) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

static hala_status_t s_validate_vector_shape(int32_t n, int64_t* bytes_needed) {
    if (!bytes_needed || n < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    *bytes_needed = HALA_FMT_VECTOR_BINARY_HEADER_BYTES + (int64_t)n * (int64_t)sizeof(double);
    if (*bytes_needed < HALA_FMT_VECTOR_BINARY_HEADER_BYTES || *bytes_needed > INT32_MAX) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

HALA_EXPORT int32_t hala_fmt_matrix_binary_size(int32_t rows, int32_t cols) {
    int64_t element_count = 0;
    int64_t bytes_needed = 0;
    if (s_validate_matrix_shape(rows, cols, &element_count, &bytes_needed) != HALA_OK) {
        return -1;
    }
    (void)element_count;
    return (int32_t)bytes_needed;
}

HALA_EXPORT int32_t hala_fmt_vector_binary_size(int32_t n) {
    int64_t bytes_needed = 0;
    if (s_validate_vector_shape(n, &bytes_needed) != HALA_OK) {
        return -1;
    }
    return (int32_t)bytes_needed;
}

HALA_EXPORT hala_status_t hala_fmt_write_csv(const double* data, int32_t rows, int32_t cols,
                                             char* buf, int32_t buf_size, int32_t* written) {
    int64_t element_count = 0;
    int64_t bytes_needed = 0;
    hala_status_t status = s_validate_matrix_shape(rows, cols, &element_count, &bytes_needed);
    if ((!data && element_count > 0) || !buf || !written) return HALA_ERR_NULL_PTR;
    if (status != HALA_OK || buf_size <= 0) return HALA_ERR_INVALID_ARG;
    int32_t pos = 0;
    *written = 0;
    for (int32_t r = 0; r < rows; r++) {
        for (int32_t c = 0; c < cols; c++) {
            int n = snprintf(buf + pos, buf_size - pos, "%s%.15e",
                             c > 0 ? "," : "", data[r * cols + c]);
            if (n < 0 || pos + n >= buf_size) {
                buf[buf_size - 1] = '\0';
                *written = pos;
                return HALA_ERR_INVALID_ARG;
            }
            pos += n;
        }
        if (pos >= buf_size - 1) {
            buf[buf_size - 1] = '\0';
            *written = pos;
            return HALA_ERR_INVALID_ARG;
        }
        buf[pos++] = '\n';
    }
    buf[pos] = '\0';
    *written = pos;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_write_binary(const double* data, int32_t rows, int32_t cols,
                                                uint8_t* buf, int32_t buf_size, int32_t* written) {
    int64_t element_count = 0;
    int64_t bytes_needed = 0;
    hala_status_t status = s_validate_matrix_shape(rows, cols, &element_count, &bytes_needed);
    if ((!data && element_count > 0) || !buf || !written) return HALA_ERR_NULL_PTR;
    if (status != HALA_OK || buf_size < bytes_needed) return HALA_ERR_INVALID_ARG;
    uint64_t r64 = (uint64_t)rows, c64 = (uint64_t)cols;
    memcpy(buf, &r64, 8);
    memcpy(buf + 8, &c64, 8);
    if (element_count > 0) {
        memcpy(buf + HALA_FMT_MATRIX_BINARY_HEADER_BYTES, data, (size_t)element_count * sizeof(double));
    }
    *written = (int32_t)bytes_needed;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_read_binary(const uint8_t* buf, int32_t buf_size,
                                               double* data, int32_t* rows, int32_t* cols) {
    int64_t element_count = 0;
    int64_t bytes_needed = 0;
    if (!buf || !rows || !cols) return HALA_ERR_NULL_PTR;
    if (buf_size < HALA_FMT_MATRIX_BINARY_HEADER_BYTES) return HALA_ERR_INVALID_ARG;
    uint64_t r64, c64;
    memcpy(&r64, buf, 8);
    memcpy(&c64, buf + 8, 8);
    if (r64 > INT32_MAX || c64 > INT32_MAX) return HALA_ERR_INVALID_ARG;
    *rows = (int32_t)r64;
    *cols = (int32_t)c64;
    if (s_validate_matrix_shape(*rows, *cols, &element_count, &bytes_needed) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (buf_size < bytes_needed) return HALA_ERR_INVALID_ARG;
    if (data && element_count > 0) {
        memcpy(data, buf + HALA_FMT_MATRIX_BINARY_HEADER_BYTES, (size_t)element_count * sizeof(double));
    }
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * TSV (Tab-Separated Values) output
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fmt_write_tsv(const double* data, int32_t rows, int32_t cols,
                                             char* buf, int32_t buf_size, int32_t* written) {
    int64_t element_count = 0;
    int64_t bytes_needed = 0;
    hala_status_t status = s_validate_matrix_shape(rows, cols, &element_count, &bytes_needed);
    if ((!data && element_count > 0) || !buf || !written) return HALA_ERR_NULL_PTR;
    if (status != HALA_OK || buf_size <= 0) return HALA_ERR_INVALID_ARG;
    int32_t pos = 0;
    *written = 0;
    for (int32_t r = 0; r < rows; r++) {
        for (int32_t c = 0; c < cols; c++) {
            int n = snprintf(buf + pos, buf_size - pos, "%s%.15e",
                             c > 0 ? "\t" : "", data[r * cols + c]);
            if (n < 0 || pos + n >= buf_size) {
                buf[buf_size - 1] = '\0';
                *written = pos;
                return HALA_ERR_INVALID_ARG;
            }
            pos += n;
        }
        if (pos >= buf_size - 1) {
            buf[buf_size - 1] = '\0';
            *written = pos;
            return HALA_ERR_INVALID_ARG;
        }
        buf[pos++] = '\n';
    }
    buf[pos] = '\0';
    *written = pos;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * Simple key-value text format for metadata
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fmt_write_header(int32_t rows, int32_t cols, const char* label,
                                                char* buf, int32_t buf_size, int32_t* written) {
    if (!buf || !written) return HALA_ERR_NULL_PTR;
    if (rows < 0 || cols < 0 || buf_size <= 0) return HALA_ERR_INVALID_ARG;
    int n = snprintf(buf, buf_size,
        "# HaLa numeric data\n# rows: %d\n# cols: %d\n# label: %s\n",
        rows, cols, label ? label : "unnamed");
    if (n < 0 || n >= buf_size) {
        buf[buf_size - 1] = '\0';
        *written = 0;
        return HALA_ERR_INVALID_ARG;
    }
    *written = n;
    return HALA_OK;
}

/* ═══════════════════════════════════════════════════════════════════
 * 1D vector serialization (compact binary: count + data)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_fmt_probe_csv_shape(const char* text,
                                                   int32_t* rows,
                                                   int32_t* cols) {
    return s_parse_delimited_text(text, ',', rows, cols, NULL, 0, 0);
}

HALA_EXPORT hala_status_t hala_fmt_probe_tsv_shape(const char* text,
                                                   int32_t* rows,
                                                   int32_t* cols) {
    return s_parse_delimited_text(text, '\t', rows, cols, NULL, 0, 0);
}

HALA_EXPORT hala_status_t hala_fmt_read_csv(const char* text,
                                            double* data,
                                            int32_t rows,
                                            int32_t cols) {
    int32_t detected_rows = 0;
    int32_t detected_cols = 0;
    int64_t element_count = 0;
    int64_t bytes_needed = 0;
    hala_status_t status = s_validate_matrix_shape(rows, cols, &element_count, &bytes_needed);
    (void)bytes_needed;
    if (!text || (!data && element_count > 0)) return HALA_ERR_NULL_PTR;
    if (status != HALA_OK) return HALA_ERR_INVALID_ARG;
    return s_parse_delimited_text(text, ',', &detected_rows, &detected_cols, data, rows, cols);
}

HALA_EXPORT hala_status_t hala_fmt_read_tsv(const char* text,
                                            double* data,
                                            int32_t rows,
                                            int32_t cols) {
    int32_t detected_rows = 0;
    int32_t detected_cols = 0;
    int64_t element_count = 0;
    int64_t bytes_needed = 0;
    hala_status_t status = s_validate_matrix_shape(rows, cols, &element_count, &bytes_needed);
    (void)bytes_needed;
    if (!text || (!data && element_count > 0)) return HALA_ERR_NULL_PTR;
    if (status != HALA_OK) return HALA_ERR_INVALID_ARG;
    return s_parse_delimited_text(text, '\t', &detected_rows, &detected_cols, data, rows, cols);
}

HALA_EXPORT hala_status_t hala_fmt_parse_header(const char* text,
                                                int32_t* rows,
                                                int32_t* cols,
                                                char* label,
                                                int32_t label_size) {
    const char* cursor = text;
    int have_rows = 0;
    int have_cols = 0;

    if (!text || !rows || !cols) return HALA_ERR_NULL_PTR;
    if (label && label_size <= 0) return HALA_ERR_INVALID_ARG;

    *rows = 0;
    *cols = 0;
    if (label && label_size > 0) {
        label[0] = '\0';
    }

    s_skip_utf8_bom(&cursor);
    while (*cursor != '\0') {
        const char* content = cursor;
        const char* line_end = cursor;

        s_skip_horizontal_space(&content);
        while (*line_end != '\0' && *line_end != '\r' && *line_end != '\n') {
            ++line_end;
        }

        if (*content != '#') {
            break;
        }

        ++content;
        s_skip_horizontal_space(&content);
        if ((size_t)(line_end - content) >= 5 && strncmp(content, "rows:", 5) == 0) {
            if (!s_parse_int32_span(content + 5, line_end, rows)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_rows = 1;
        } else if ((size_t)(line_end - content) >= 5 && strncmp(content, "cols:", 5) == 0) {
            if (!s_parse_int32_span(content + 5, line_end, cols)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_cols = 1;
        } else if ((size_t)(line_end - content) >= 6 && strncmp(content, "label:", 6) == 0) {
            hala_status_t status = s_copy_trimmed_text(content + 6, line_end, label, label_size);
            if (status != HALA_OK) {
                return status;
            }
        }

        cursor = line_end;
        s_skip_line_ending(&cursor);
    }

    if (!have_rows || !have_cols) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_write_vec(const double* data, int32_t n,
                                             uint8_t* buf, int32_t buf_size, int32_t* written) {
    int64_t bytes_needed = 0;
    hala_status_t status = s_validate_vector_shape(n, &bytes_needed);
    if ((!data && n > 0) || !buf || !written) return HALA_ERR_NULL_PTR;
    if (status != HALA_OK || buf_size < bytes_needed) return HALA_ERR_INVALID_ARG;
    uint64_t n64 = (uint64_t)n;
    memcpy(buf, &n64, 8);
    if (n > 0) {
        memcpy(buf + HALA_FMT_VECTOR_BINARY_HEADER_BYTES, data, (size_t)n * sizeof(double));
    }
    *written = (int32_t)bytes_needed;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_read_vec(const uint8_t* buf, int32_t buf_size,
                                            double* data, int32_t* n) {
    int64_t bytes_needed = 0;
    if (!buf || !n) return HALA_ERR_NULL_PTR;
    if (buf_size < HALA_FMT_VECTOR_BINARY_HEADER_BYTES) return HALA_ERR_INVALID_ARG;
    uint64_t n64;
    memcpy(&n64, buf, 8);
    if (n64 > INT32_MAX) return HALA_ERR_INVALID_ARG;
    *n = (int32_t)n64;
    if (s_validate_vector_shape(*n, &bytes_needed) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    if (buf_size < bytes_needed) return HALA_ERR_INVALID_ARG;
    if (data && *n > 0) {
        memcpy(data, buf + HALA_FMT_VECTOR_BINARY_HEADER_BYTES, (size_t)(*n) * sizeof(double));
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_multiprecision_pack_init(
    hala_fmt_multiprecision_pack_t* pack) {
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    memset(pack, 0, sizeof(*pack));
    pack->schema_version = HALA_FMT_MP_SCHEMA_VERSION;
    memcpy(pack->pack_id, HALA_FMT_MP_PACK_ID, sizeof(HALA_FMT_MP_PACK_ID));
    memcpy(pack->version_tag, HALA_FMT_MP_VERSION_TAG, sizeof(HALA_FMT_MP_VERSION_TAG));
    memcpy(pack->asset_bundle, HALA_FMT_MP_ASSET_BUNDLE, sizeof(HALA_FMT_MP_ASSET_BUNDLE));
    memcpy(pack->encoding, HALA_FMT_MP_ENCODING, sizeof(HALA_FMT_MP_ENCODING));
    memcpy(pack->unit, HALA_FMT_MP_DEFAULT_UNIT, sizeof(HALA_FMT_MP_DEFAULT_UNIT));
    memcpy(pack->session_route, HALA_FMT_MP_SESSION_ROUTE, sizeof(HALA_FMT_MP_SESSION_ROUTE));
    memcpy(pack->trace_route, HALA_FMT_MP_TRACE_ROUTE, sizeof(HALA_FMT_MP_TRACE_ROUTE));
    memcpy(pack->promotion_route, HALA_FMT_MP_PROMOTION_ROUTE, sizeof(HALA_FMT_MP_PROMOTION_ROUTE));
    memcpy(pack->trusted_route, HALA_FMT_MP_TRUSTED_ROUTE, sizeof(HALA_FMT_MP_TRUSTED_ROUTE));
    pack->declared_precision = HALA_MP_PREC_F64;
    pack->session.active_prec = HALA_MP_PREC_F64;
    pack->session.promote.policy = HALA_MP_PROMOTE_NEVER;
    pack->session.promote.max_prec = HALA_MP_PREC_ARB;
    pack->session.trace.current_prec = HALA_MP_PREC_F64;
    pack->trusted.computed_at = HALA_MP_PREC_F64;
    return s_bind_pack_trace_storage(pack);
}

HALA_EXPORT hala_status_t hala_fmt_multiprecision_pack_from_parts(
    hala_fmt_multiprecision_pack_t* pack,
    const hala_mp_session_t* session,
    const hala_mp_trusted_result_t* trusted,
    const char* label) {
    hala_status_t status = HALA_OK;
    if (!pack || !session || !trusted) {
        return HALA_ERR_NULL_PTR;
    }
    if (label && strlen(label) >= HALA_FMT_MP_LABEL_CAP) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fmt_multiprecision_pack_init(pack);
    if (status != HALA_OK) {
        return status;
    }
    memcpy(&pack->session, session, sizeof(*session));
    memcpy(&pack->trusted, trusted, sizeof(*trusted));
    pack->declared_precision = session->active_prec;
    if (session->trace.count > 0u) {
        pack->package_timestamp_ns =
            session->trace.events[session->trace.count - 1u].timestamp_ns;
    }
    if (label) {
        memcpy(pack->label, label, strlen(label) + 1u);
    }
    status = s_bind_pack_trace_storage(pack);
    if (status != HALA_OK) {
        return status;
    }
    return s_validate_multiprecision_pack(pack);
}

HALA_EXPORT hala_status_t hala_fmt_write_multiprecision_pack(
    const hala_fmt_multiprecision_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written) {
    int32_t pos = 0;
    uint32_t i = 0;
    hala_status_t status = HALA_OK;
    if (!pack || !buf || !written) {
        return HALA_ERR_NULL_PTR;
    }
    *written = 0;
    if (buf_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (s_validate_multiprecision_pack(pack) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    status = s_appendf(buf, buf_size, &pos, "# HaLa multiprecision result pack\n");
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "pack_id: %s\n", pack->pack_id);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "schema_version: %d\n", pack->schema_version);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "version_tag: %s\n", pack->version_tag);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "asset_bundle: %s\n", pack->asset_bundle);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "label: %s\n", pack->label[0] ? pack->label : "unnamed");
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "encoding: %s\n", pack->encoding);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "unit: %s\n", pack->unit);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "package_timestamp_ns: %llu\n",
                       (unsigned long long)pack->package_timestamp_ns);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "declared_precision: %s\n",
                       s_precision_name(pack->declared_precision));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.multiprecision_session_summary: %s\n",
                       pack->session_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.precision_switch_trace_archive: %s\n",
                       pack->trace_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.promotion_strategy_card_record: %s\n",
                       pack->promotion_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.trusted_result_archive: %s\n",
                       pack->trusted_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "session.active_prec: %s\n",
                       s_precision_name(pack->session.active_prec));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "session.operation_count: %u\n",
                       pack->session.operation_count);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "promote.policy: %s\n",
                       s_promote_policy_name(pack->session.promote.policy));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "promote.max_prec: %s\n",
                       s_precision_name(pack->session.promote.max_prec));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "promote.loss_threshold: %.17g\n",
                       pack->session.promote.loss_threshold);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "promote.condition_threshold: %.17g\n",
                       pack->session.promote.condition_threshold);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "promote.promotions_done: %u\n",
                       pack->session.promote.promotions_done);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "promote.demotions_done: %u\n",
                       pack->session.promote.demotions_done);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trace.count: %u\n", pack->session.trace.count);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trace.current_prec: %s\n",
                       s_precision_name(pack->session.trace.current_prec));
    if (status != HALA_OK) return status;
    for (i = 0; i < pack->session.trace.count; ++i) {
        const hala_mp_switch_event_t* event = &pack->session.trace.events[i];
        status = s_appendf(buf, buf_size, &pos, "trace.%u.from: %s\n",
                           i, s_precision_name(event->from_prec));
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "trace.%u.to: %s\n",
                           i, s_precision_name(event->to_prec));
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "trace.%u.timestamp_ns: %llu\n",
                           i, (unsigned long long)event->timestamp_ns);
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "trace.%u.reason: %s\n",
                           i, event->reason ? event->reason : "");
        if (status != HALA_OK) return status;
    }
    status = s_appendf(buf, buf_size, &pos, "trusted.value_f64: %.17g\n",
                       pack->trusted.value_f64);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trusted.value_dd_hi: %.17g\n",
                       pack->trusted.value_dd.hi);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trusted.value_dd_lo: %.17g\n",
                       pack->trusted.value_dd.lo);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trusted.computed_at: %s\n",
                       s_precision_name(pack->trusted.computed_at));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trusted.estimated_error: %.17g\n",
                       pack->trusted.estimated_error);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trusted.reliable_digits: %d\n",
                       pack->trusted.reliable_digits);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "trusted.verified: %d\n",
                       pack->trusted.verified);
    if (status != HALA_OK) return status;
    *written = pos;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_read_multiprecision_pack(
    const char* text,
    hala_fmt_multiprecision_pack_t* pack) {
    const char* cursor = text;
    hala_status_t status = HALA_OK;
    uint8_t trace_fields[HALA_MP_MAX_SWITCHES];
    int have_pack_id = 0;
    int have_schema_version = 0;
    int have_version_tag = 0;
    int have_asset_bundle = 0;
    int have_label = 0;
    int have_encoding = 0;
    int have_unit = 0;
    int have_package_timestamp = 0;
    int have_declared_precision = 0;
    int have_session_route = 0;
    int have_trace_route = 0;
    int have_promotion_route = 0;
    int have_trusted_route = 0;
    int have_session_active = 0;
    int have_session_ops = 0;
    int have_policy = 0;
    int have_max_prec = 0;
    int have_loss_threshold = 0;
    int have_condition_threshold = 0;
    int have_promotions_done = 0;
    int have_demotions_done = 0;
    int have_trace_count = 0;
    int have_trace_current = 0;
    int have_trusted_value_f64 = 0;
    int have_trusted_hi = 0;
    int have_trusted_lo = 0;
    int have_trusted_prec = 0;
    int have_trusted_error = 0;
    int have_trusted_digits = 0;
    int have_trusted_verified = 0;

    if (!text || !pack) {
        return HALA_ERR_NULL_PTR;
    }
    status = hala_fmt_multiprecision_pack_init(pack);
    if (status != HALA_OK) return status;
    memset(trace_fields, 0, sizeof(trace_fields));

    s_skip_utf8_bom(&cursor);
    while (*cursor != '\0') {
        const char* line_begin = cursor;
        const char* line_end = cursor;
        const char* content = cursor;
        char key[96];
        char value[160];

        while (*line_end != '\0' && *line_end != '\r' && *line_end != '\n') {
            ++line_end;
        }
        s_skip_horizontal_space(&content);
        if (*content == '\0' || *content == '#') {
            cursor = line_end;
            s_skip_line_ending(&cursor);
            continue;
        }
        status = s_parse_key_value_line(line_begin, line_end,
                                        key, (int32_t)sizeof(key),
                                        value, (int32_t)sizeof(value));
        if (status != HALA_OK) return status;

        if (strcmp(key, "pack_id") == 0) {
            if (strlen(value) >= HALA_FMT_MP_PACK_ID_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->pack_id, value, strlen(value) + 1u);
            have_pack_id = 1;
        } else if (strcmp(key, "schema_version") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->schema_version = parsed;
            have_schema_version = 1;
        } else if (strcmp(key, "version_tag") == 0) {
            if (strlen(value) >= HALA_FMT_MP_VERSION_TAG_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->version_tag, value, strlen(value) + 1u);
            have_version_tag = 1;
        } else if (strcmp(key, "asset_bundle") == 0) {
            if (strlen(value) >= HALA_FMT_MP_ASSET_BUNDLE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->asset_bundle, value, strlen(value) + 1u);
            have_asset_bundle = 1;
        } else if (strcmp(key, "label") == 0) {
            if (strlen(value) >= HALA_FMT_MP_LABEL_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->label, value, strlen(value) + 1u);
            have_label = 1;
        } else if (strcmp(key, "encoding") == 0) {
            if (strlen(value) >= HALA_FMT_MP_ENCODING_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->encoding, value, strlen(value) + 1u);
            have_encoding = 1;
        } else if (strcmp(key, "unit") == 0) {
            if (strlen(value) >= HALA_FMT_MP_UNIT_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->unit, value, strlen(value) + 1u);
            have_unit = 1;
        } else if (strcmp(key, "package_timestamp_ns") == 0) {
            uint64_t parsed = 0;
            if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->package_timestamp_ns = parsed;
            have_package_timestamp = 1;
        } else if (strcmp(key, "declared_precision") == 0) {
            if (!s_parse_precision_span(value, value + strlen(value), &pack->declared_precision)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_declared_precision = 1;
        } else if (strcmp(key, "route.multiprecision_session_summary") == 0) {
            if (strlen(value) >= HALA_FMT_MP_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->session_route, value, strlen(value) + 1u);
            have_session_route = 1;
        } else if (strcmp(key, "route.precision_switch_trace_archive") == 0) {
            if (strlen(value) >= HALA_FMT_MP_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->trace_route, value, strlen(value) + 1u);
            have_trace_route = 1;
        } else if (strcmp(key, "route.promotion_strategy_card_record") == 0) {
            if (strlen(value) >= HALA_FMT_MP_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->promotion_route, value, strlen(value) + 1u);
            have_promotion_route = 1;
        } else if (strcmp(key, "route.trusted_result_archive") == 0) {
            if (strlen(value) >= HALA_FMT_MP_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->trusted_route, value, strlen(value) + 1u);
            have_trusted_route = 1;
        } else if (strcmp(key, "session.active_prec") == 0) {
            if (!s_parse_precision_span(value, value + strlen(value), &pack->session.active_prec)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_session_active = 1;
        } else if (strcmp(key, "session.operation_count") == 0) {
            uint32_t parsed = 0;
            if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->session.operation_count = parsed;
            have_session_ops = 1;
        } else if (strcmp(key, "promote.policy") == 0) {
            if (!s_parse_promote_policy_span(value, value + strlen(value), &pack->session.promote.policy)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_policy = 1;
        } else if (strcmp(key, "promote.max_prec") == 0) {
            if (!s_parse_precision_span(value, value + strlen(value), &pack->session.promote.max_prec)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_max_prec = 1;
        } else if (strcmp(key, "promote.loss_threshold") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->session.promote.loss_threshold)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_loss_threshold = 1;
        } else if (strcmp(key, "promote.condition_threshold") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->session.promote.condition_threshold)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_condition_threshold = 1;
        } else if (strcmp(key, "promote.promotions_done") == 0) {
            uint32_t parsed = 0;
            if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->session.promote.promotions_done = parsed;
            have_promotions_done = 1;
        } else if (strcmp(key, "promote.demotions_done") == 0) {
            uint32_t parsed = 0;
            if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->session.promote.demotions_done = parsed;
            have_demotions_done = 1;
        } else if (strcmp(key, "trace.count") == 0) {
            uint32_t parsed = 0;
            if (!s_parse_uint32_span(value, value + strlen(value), &parsed) || parsed > HALA_MP_MAX_SWITCHES) {
                return HALA_ERR_INVALID_ARG;
            }
            pack->session.trace.count = parsed;
            have_trace_count = 1;
        } else if (strcmp(key, "trace.current_prec") == 0) {
            if (!s_parse_precision_span(value, value + strlen(value), &pack->session.trace.current_prec)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_trace_current = 1;
        } else if (strncmp(key, "trace.", 6) == 0) {
            const char* field = key + 6;
            const char* dot = strchr(field, '.');
            int32_t index = -1;
            if (!dot || !s_parse_int32_span(field, dot, &index) ||
                index < 0 || index >= (int32_t)HALA_MP_MAX_SWITCHES) {
                return HALA_ERR_INVALID_ARG;
            }
            field = dot + 1;
            if (strcmp(field, "from") == 0) {
                if (!s_parse_precision_span(value, value + strlen(value),
                                            &pack->session.trace.events[index].from_prec)) {
                    return HALA_ERR_INVALID_ARG;
                }
                trace_fields[index] |= 0x1u;
            } else if (strcmp(field, "to") == 0) {
                if (!s_parse_precision_span(value, value + strlen(value),
                                            &pack->session.trace.events[index].to_prec)) {
                    return HALA_ERR_INVALID_ARG;
                }
                trace_fields[index] |= 0x2u;
            } else if (strcmp(field, "timestamp_ns") == 0) {
                uint64_t parsed = 0;
                if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) {
                    return HALA_ERR_INVALID_ARG;
                }
                pack->session.trace.events[index].timestamp_ns = parsed;
                trace_fields[index] |= 0x4u;
            } else if (strcmp(field, "reason") == 0) {
                if (strlen(value) >= HALA_FMT_MP_REASON_CAP) {
                    return HALA_ERR_INVALID_ARG;
                }
                memcpy(pack->trace_reason_storage[index], value, strlen(value) + 1u);
                pack->session.trace.events[index].reason = pack->trace_reason_storage[index];
                trace_fields[index] |= 0x8u;
            } else {
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(key, "trusted.value_f64") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->trusted.value_f64)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_trusted_value_f64 = 1;
        } else if (strcmp(key, "trusted.value_dd_hi") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->trusted.value_dd.hi)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_trusted_hi = 1;
        } else if (strcmp(key, "trusted.value_dd_lo") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->trusted.value_dd.lo)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_trusted_lo = 1;
        } else if (strcmp(key, "trusted.computed_at") == 0) {
            if (!s_parse_precision_span(value, value + strlen(value), &pack->trusted.computed_at)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_trusted_prec = 1;
        } else if (strcmp(key, "trusted.estimated_error") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->trusted.estimated_error)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_trusted_error = 1;
        } else if (strcmp(key, "trusted.reliable_digits") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->trusted.reliable_digits = parsed;
            have_trusted_digits = 1;
        } else if (strcmp(key, "trusted.verified") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed) ||
                (parsed != 0 && parsed != 1)) {
                return HALA_ERR_INVALID_ARG;
            }
            pack->trusted.verified = parsed;
            have_trusted_verified = 1;
        } else {
            return HALA_ERR_INVALID_ARG;
        }

        cursor = line_end;
        s_skip_line_ending(&cursor);
    }

    if (!have_pack_id || !have_schema_version || !have_version_tag || !have_asset_bundle || !have_label ||
        !have_encoding || !have_unit || !have_package_timestamp || !have_declared_precision ||
        !have_session_route || !have_trace_route || !have_promotion_route || !have_trusted_route ||
        !have_session_active || !have_session_ops || !have_policy || !have_max_prec ||
        !have_loss_threshold || !have_condition_threshold ||
        !have_promotions_done || !have_demotions_done ||
        !have_trace_count || !have_trace_current ||
        !have_trusted_value_f64 || !have_trusted_hi || !have_trusted_lo ||
        !have_trusted_prec || !have_trusted_error ||
        !have_trusted_digits || !have_trusted_verified) {
        return HALA_ERR_INVALID_ARG;
    }

    for (uint32_t i = 0; i < pack->session.trace.count; ++i) {
        if (trace_fields[i] != 0xFu) {
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (uint32_t i = pack->session.trace.count; i < HALA_MP_MAX_SWITCHES; ++i) {
        pack->session.trace.events[i].reason = pack->trace_reason_storage[i];
    }
    return s_validate_multiprecision_pack(pack);
}

HALA_EXPORT hala_status_t hala_fmt_interval_pack_init(
    hala_fmt_interval_pack_t* pack) {
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    memset(pack, 0, sizeof(*pack));
    pack->schema_version = HALA_FMT_IV_SCHEMA_VERSION;
    memcpy(pack->pack_id, HALA_FMT_IV_PACK_ID, sizeof(HALA_FMT_IV_PACK_ID));
    memcpy(pack->version_tag, HALA_FMT_IV_VERSION_TAG, sizeof(HALA_FMT_IV_VERSION_TAG));
    memcpy(pack->asset_bundle, HALA_FMT_IV_ASSET_BUNDLE, sizeof(HALA_FMT_IV_ASSET_BUNDLE));
    memcpy(pack->encoding, HALA_FMT_IV_ENCODING, sizeof(HALA_FMT_IV_ENCODING));
    memcpy(pack->unit, HALA_FMT_IV_DEFAULT_UNIT, sizeof(HALA_FMT_IV_DEFAULT_UNIT));
    memcpy(pack->declared_precision, HALA_FMT_IV_DECLARED_PRECISION, sizeof(HALA_FMT_IV_DECLARED_PRECISION));
    memcpy(pack->interval_route, HALA_FMT_IV_INTERVAL_ROUTE, sizeof(HALA_FMT_IV_INTERVAL_ROUTE));
    memcpy(pack->evidence_route, HALA_FMT_IV_EVIDENCE_ROUTE, sizeof(HALA_FMT_IV_EVIDENCE_ROUTE));
    memcpy(pack->contraction_route, HALA_FMT_IV_CONTRACTION_ROUTE, sizeof(HALA_FMT_IV_CONTRACTION_ROUTE));
    memcpy(pack->assertion_route, HALA_FMT_IV_ASSERTION_ROUTE, sizeof(HALA_FMT_IV_ASSERTION_ROUTE));
    pack->interval.lo = 0.0;
    pack->interval.hi = 0.0;
    pack->interval_class = HALA_IV_POINT;
    pack->evidence.interval = pack->interval;
    pack->evidence.source = pack->evidence_source_storage;
    pack->assertion.type = HALA_IV_ASSERT_CONTAINS;
    pack->assertion.interval = pack->interval;
    pack->assertion.description = pack->assertion_desc_storage;
    return s_bind_interval_pack_storage(pack);
}

HALA_EXPORT hala_status_t hala_fmt_interval_pack_from_parts(
    hala_fmt_interval_pack_t* pack,
    const hala_iv_t* interval,
    const hala_iv_bound_evidence_t* evidence,
    const hala_iv_contraction_log_t* log,
    const hala_iv_assertion_t* assertion,
    const char* label) {
    const char* effective_label = label ? label : "unnamed";
    hala_status_t status = HALA_OK;
    if (!pack || !interval || !evidence || !log || !assertion) {
        return HALA_ERR_NULL_PTR;
    }
    if (strlen(effective_label) >= HALA_FMT_IV_LABEL_CAP) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fmt_interval_pack_init(pack);
    if (status != HALA_OK) {
        return status;
    }
    memcpy(pack->label, effective_label, strlen(effective_label) + 1u);
    memcpy(&pack->interval, interval, sizeof(*interval));
    pack->interval_class = hala_iv_classify(*interval);
    memcpy(&pack->evidence, evidence, sizeof(*evidence));
    memcpy(&pack->contraction_log, log, sizeof(*log));
    memcpy(&pack->assertion, assertion, sizeof(*assertion));
    pack->package_timestamp_ns = s_timestamp_ns_now();
    status = s_bind_interval_pack_storage(pack);
    if (status != HALA_OK) {
        return status;
    }
    return s_validate_interval_pack(pack);
}

HALA_EXPORT hala_status_t hala_fmt_write_interval_pack(
    const hala_fmt_interval_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written) {
    int32_t pos = 0;
    uint32_t i = 0;
    hala_status_t status = HALA_OK;
    if (!pack || !buf || !written) {
        return HALA_ERR_NULL_PTR;
    }
    *written = 0;
    if (buf_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (s_validate_interval_pack(pack) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    status = s_appendf(buf, buf_size, &pos, "# HaLa interval result pack\n");
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "pack_id: %s\n", pack->pack_id);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "schema_version: %d\n", pack->schema_version);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "version_tag: %s\n", pack->version_tag);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "asset_bundle: %s\n", pack->asset_bundle);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "label: %s\n", pack->label);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "encoding: %s\n", pack->encoding);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "unit: %s\n", pack->unit);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "declared_precision: %s\n", pack->declared_precision);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "package_timestamp_ns: %llu\n",
                       (unsigned long long)pack->package_timestamp_ns);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.interval_object: %s\n", pack->interval_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.bounding_error_evidence: %s\n", pack->evidence_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.range_contraction_record: %s\n", pack->contraction_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.trusted_assertion_card: %s\n", pack->assertion_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "interval.lo: %.17g\n", pack->interval.lo);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "interval.hi: %.17g\n", pack->interval.hi);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "interval.class: %s\n",
                       s_interval_class_name(pack->interval_class));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "evidence.interval.lo: %.17g\n", pack->evidence.interval.lo);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "evidence.interval.hi: %.17g\n", pack->evidence.interval.hi);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "evidence.width: %.17g\n", pack->evidence.width);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "evidence.midpoint: %.17g\n", pack->evidence.midpoint);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "evidence.radius: %.17g\n", pack->evidence.radius);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "evidence.relative_width: %.17g\n", pack->evidence.relative_width);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "evidence.source: %s\n",
                       pack->evidence.source ? pack->evidence.source : "");
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "contractions.count: %u\n", pack->contraction_log.count);
    if (status != HALA_OK) return status;
    for (i = 0; i < pack->contraction_log.count; ++i) {
        const hala_iv_contraction_t* item = &pack->contraction_log.items[i];
        status = s_appendf(buf, buf_size, &pos, "contractions.%u.before.lo: %.17g\n", i, item->before.lo);
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "contractions.%u.before.hi: %.17g\n", i, item->before.hi);
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "contractions.%u.after.lo: %.17g\n", i, item->after.lo);
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "contractions.%u.after.hi: %.17g\n", i, item->after.hi);
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "contractions.%u.ratio: %.17g\n", i, item->contraction_ratio);
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "contractions.%u.method: %s\n", i,
                           item->method ? item->method : "");
        if (status != HALA_OK) return status;
        status = s_appendf(buf, buf_size, &pos, "contractions.%u.iteration: %u\n", i, item->iteration);
        if (status != HALA_OK) return status;
    }
    status = s_appendf(buf, buf_size, &pos, "assertion.type: %s\n",
                       s_interval_assert_type_name(pack->assertion.type));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "assertion.interval.lo: %.17g\n", pack->assertion.interval.lo);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "assertion.interval.hi: %.17g\n", pack->assertion.interval.hi);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "assertion.test_value: %.17g\n", pack->assertion.test_value);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "assertion.threshold: %.17g\n", pack->assertion.threshold);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "assertion.passed: %d\n", pack->assertion.passed);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "assertion.description: %s\n",
                       pack->assertion.description ? pack->assertion.description : "");
    if (status != HALA_OK) return status;
    *written = pos;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_read_interval_pack(
    const char* text,
    hala_fmt_interval_pack_t* pack) {
    const char* cursor = text;
    hala_status_t status = HALA_OK;
    uint8_t contraction_fields[HALA_IV_MAX_CONTRACTIONS];
    int have_pack_id = 0;
    int have_schema_version = 0;
    int have_version_tag = 0;
    int have_asset_bundle = 0;
    int have_label = 0;
    int have_encoding = 0;
    int have_unit = 0;
    int have_declared_precision = 0;
    int have_package_timestamp = 0;
    int have_interval_route = 0;
    int have_evidence_route = 0;
    int have_contraction_route = 0;
    int have_assertion_route = 0;
    int have_interval_lo = 0;
    int have_interval_hi = 0;
    int have_interval_class = 0;
    int have_evidence_interval_lo = 0;
    int have_evidence_interval_hi = 0;
    int have_evidence_width = 0;
    int have_evidence_midpoint = 0;
    int have_evidence_radius = 0;
    int have_evidence_relative_width = 0;
    int have_evidence_source = 0;
    int have_contraction_count = 0;
    int have_assertion_type = 0;
    int have_assertion_interval_lo = 0;
    int have_assertion_interval_hi = 0;
    int have_assertion_test_value = 0;
    int have_assertion_threshold = 0;
    int have_assertion_passed = 0;
    int have_assertion_description = 0;

    if (!text || !pack) {
        return HALA_ERR_NULL_PTR;
    }
    status = hala_fmt_interval_pack_init(pack);
    if (status != HALA_OK) return status;
    memset(contraction_fields, 0, sizeof(contraction_fields));

    s_skip_utf8_bom(&cursor);
    while (*cursor != '\0') {
        const char* line_begin = cursor;
        const char* line_end = cursor;
        const char* content = cursor;
        char key[96];
        char value[160];

        while (*line_end != '\0' && *line_end != '\r' && *line_end != '\n') {
            ++line_end;
        }
        s_skip_horizontal_space(&content);
        if (*content == '\0' || *content == '#') {
            cursor = line_end;
            s_skip_line_ending(&cursor);
            continue;
        }
        status = s_parse_key_value_line(line_begin, line_end,
                                        key, (int32_t)sizeof(key),
                                        value, (int32_t)sizeof(value));
        if (status != HALA_OK) return status;

        if (strcmp(key, "pack_id") == 0) {
            if (strlen(value) >= HALA_FMT_IV_PACK_ID_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->pack_id, value, strlen(value) + 1u);
            have_pack_id = 1;
        } else if (strcmp(key, "schema_version") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->schema_version = parsed;
            have_schema_version = 1;
        } else if (strcmp(key, "version_tag") == 0) {
            if (strlen(value) >= HALA_FMT_IV_VERSION_TAG_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->version_tag, value, strlen(value) + 1u);
            have_version_tag = 1;
        } else if (strcmp(key, "asset_bundle") == 0) {
            if (strlen(value) >= HALA_FMT_IV_ASSET_BUNDLE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->asset_bundle, value, strlen(value) + 1u);
            have_asset_bundle = 1;
        } else if (strcmp(key, "label") == 0) {
            if (strlen(value) >= HALA_FMT_IV_LABEL_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->label, value, strlen(value) + 1u);
            have_label = 1;
        } else if (strcmp(key, "encoding") == 0) {
            if (strlen(value) >= HALA_FMT_IV_ENCODING_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->encoding, value, strlen(value) + 1u);
            have_encoding = 1;
        } else if (strcmp(key, "unit") == 0) {
            if (strlen(value) >= HALA_FMT_IV_UNIT_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->unit, value, strlen(value) + 1u);
            have_unit = 1;
        } else if (strcmp(key, "declared_precision") == 0) {
            if (strlen(value) >= HALA_FMT_IV_PRECISION_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->declared_precision, value, strlen(value) + 1u);
            have_declared_precision = 1;
        } else if (strcmp(key, "package_timestamp_ns") == 0) {
            uint64_t parsed = 0;
            if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->package_timestamp_ns = parsed;
            have_package_timestamp = 1;
        } else if (strcmp(key, "route.interval_object") == 0) {
            if (strlen(value) >= HALA_FMT_IV_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->interval_route, value, strlen(value) + 1u);
            have_interval_route = 1;
        } else if (strcmp(key, "route.bounding_error_evidence") == 0) {
            if (strlen(value) >= HALA_FMT_IV_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->evidence_route, value, strlen(value) + 1u);
            have_evidence_route = 1;
        } else if (strcmp(key, "route.range_contraction_record") == 0) {
            if (strlen(value) >= HALA_FMT_IV_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->contraction_route, value, strlen(value) + 1u);
            have_contraction_route = 1;
        } else if (strcmp(key, "route.trusted_assertion_card") == 0) {
            if (strlen(value) >= HALA_FMT_IV_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->assertion_route, value, strlen(value) + 1u);
            have_assertion_route = 1;
        } else if (strcmp(key, "interval.lo") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->interval.lo)) return HALA_ERR_INVALID_ARG;
            have_interval_lo = 1;
        } else if (strcmp(key, "interval.hi") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->interval.hi)) return HALA_ERR_INVALID_ARG;
            have_interval_hi = 1;
        } else if (strcmp(key, "interval.class") == 0) {
            if (!s_parse_interval_class_span(value, value + strlen(value), &pack->interval_class)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_interval_class = 1;
        } else if (strcmp(key, "evidence.interval.lo") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->evidence.interval.lo)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_evidence_interval_lo = 1;
        } else if (strcmp(key, "evidence.interval.hi") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->evidence.interval.hi)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_evidence_interval_hi = 1;
        } else if (strcmp(key, "evidence.width") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->evidence.width)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_evidence_width = 1;
        } else if (strcmp(key, "evidence.midpoint") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->evidence.midpoint)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_evidence_midpoint = 1;
        } else if (strcmp(key, "evidence.radius") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->evidence.radius)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_evidence_radius = 1;
        } else if (strcmp(key, "evidence.relative_width") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->evidence.relative_width)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_evidence_relative_width = 1;
        } else if (strcmp(key, "evidence.source") == 0) {
            if (strlen(value) >= HALA_FMT_IV_SOURCE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->evidence_source_storage, value, strlen(value) + 1u);
            pack->evidence.source = pack->evidence_source_storage;
            have_evidence_source = 1;
        } else if (strcmp(key, "contractions.count") == 0) {
            uint32_t parsed = 0;
            if (!s_parse_uint32_span(value, value + strlen(value), &parsed) ||
                parsed > HALA_IV_MAX_CONTRACTIONS) {
                return HALA_ERR_INVALID_ARG;
            }
            pack->contraction_log.count = parsed;
            have_contraction_count = 1;
        } else if (strncmp(key, "contractions.", 13) == 0) {
            const char* field = key + 13;
            const char* dot = strchr(field, '.');
            int32_t index = -1;
            if (!dot || !s_parse_int32_span(field, dot, &index) ||
                index < 0 || index >= (int32_t)HALA_IV_MAX_CONTRACTIONS) {
                return HALA_ERR_INVALID_ARG;
            }
            field = dot + 1;
            if (strcmp(field, "before.lo") == 0) {
                if (!s_parse_double_span(value, value + strlen(value),
                                         &pack->contraction_log.items[index].before.lo)) {
                    return HALA_ERR_INVALID_ARG;
                }
                contraction_fields[index] |= 0x1u;
            } else if (strcmp(field, "before.hi") == 0) {
                if (!s_parse_double_span(value, value + strlen(value),
                                         &pack->contraction_log.items[index].before.hi)) {
                    return HALA_ERR_INVALID_ARG;
                }
                contraction_fields[index] |= 0x2u;
            } else if (strcmp(field, "after.lo") == 0) {
                if (!s_parse_double_span(value, value + strlen(value),
                                         &pack->contraction_log.items[index].after.lo)) {
                    return HALA_ERR_INVALID_ARG;
                }
                contraction_fields[index] |= 0x4u;
            } else if (strcmp(field, "after.hi") == 0) {
                if (!s_parse_double_span(value, value + strlen(value),
                                         &pack->contraction_log.items[index].after.hi)) {
                    return HALA_ERR_INVALID_ARG;
                }
                contraction_fields[index] |= 0x8u;
            } else if (strcmp(field, "ratio") == 0) {
                if (!s_parse_double_span(value, value + strlen(value),
                                         &pack->contraction_log.items[index].contraction_ratio)) {
                    return HALA_ERR_INVALID_ARG;
                }
                contraction_fields[index] |= 0x10u;
            } else if (strcmp(field, "method") == 0) {
                if (strlen(value) >= HALA_FMT_IV_METHOD_CAP) return HALA_ERR_INVALID_ARG;
                memcpy(pack->contraction_method_storage[index], value, strlen(value) + 1u);
                pack->contraction_log.items[index].method = pack->contraction_method_storage[index];
                contraction_fields[index] |= 0x20u;
            } else if (strcmp(field, "iteration") == 0) {
                uint32_t parsed = 0;
                if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) {
                    return HALA_ERR_INVALID_ARG;
                }
                pack->contraction_log.items[index].iteration = parsed;
                contraction_fields[index] |= 0x40u;
            } else {
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(key, "assertion.type") == 0) {
            if (!s_parse_interval_assert_type_span(value, value + strlen(value), &pack->assertion.type)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_assertion_type = 1;
        } else if (strcmp(key, "assertion.interval.lo") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->assertion.interval.lo)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_assertion_interval_lo = 1;
        } else if (strcmp(key, "assertion.interval.hi") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->assertion.interval.hi)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_assertion_interval_hi = 1;
        } else if (strcmp(key, "assertion.test_value") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->assertion.test_value)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_assertion_test_value = 1;
        } else if (strcmp(key, "assertion.threshold") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->assertion.threshold)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_assertion_threshold = 1;
        } else if (strcmp(key, "assertion.passed") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed) ||
                (parsed != 0 && parsed != 1)) {
                return HALA_ERR_INVALID_ARG;
            }
            pack->assertion.passed = parsed;
            have_assertion_passed = 1;
        } else if (strcmp(key, "assertion.description") == 0) {
            if (strlen(value) >= HALA_FMT_IV_DESC_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->assertion_desc_storage, value, strlen(value) + 1u);
            pack->assertion.description = pack->assertion_desc_storage;
            have_assertion_description = 1;
        } else {
            return HALA_ERR_INVALID_ARG;
        }

        cursor = line_end;
        s_skip_line_ending(&cursor);
    }

    if (!have_pack_id || !have_schema_version || !have_version_tag || !have_asset_bundle || !have_label ||
        !have_encoding || !have_unit || !have_declared_precision || !have_package_timestamp ||
        !have_interval_route || !have_evidence_route || !have_contraction_route || !have_assertion_route ||
        !have_interval_lo || !have_interval_hi || !have_interval_class ||
        !have_evidence_interval_lo || !have_evidence_interval_hi ||
        !have_evidence_width || !have_evidence_midpoint || !have_evidence_radius ||
        !have_evidence_relative_width || !have_evidence_source || !have_contraction_count ||
        !have_assertion_type || !have_assertion_interval_lo || !have_assertion_interval_hi ||
        !have_assertion_test_value || !have_assertion_threshold || !have_assertion_passed ||
        !have_assertion_description) {
        return HALA_ERR_INVALID_ARG;
    }

    for (uint32_t i = 0; i < pack->contraction_log.count; ++i) {
        if (contraction_fields[i] != 0x7Fu) {
            return HALA_ERR_INVALID_ARG;
        }
    }
    for (uint32_t i = pack->contraction_log.count; i < HALA_IV_MAX_CONTRACTIONS; ++i) {
        pack->contraction_log.items[i].method = pack->contraction_method_storage[i];
    }
    return s_validate_interval_pack(pack);
}

/* #if 0
HALA_EXPORT hala_status_t hala_fmt_float_model_pack_init(
    hala_fmt_float_model_pack_t* pack) {
    hala_status_t status = HALA_OK;
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    memset(pack, 0, sizeof(*pack));
    pack->schema_version = HALA_FMT_FM_SCHEMA_VERSION;
    memcpy(pack->pack_id, HALA_FMT_FM_PACK_ID, sizeof(HALA_FMT_FM_PACK_ID));
    memcpy(pack->version_tag, HALA_FMT_FM_VERSION_TAG, sizeof(HALA_FMT_FM_VERSION_TAG));
    memcpy(pack->asset_bundle, HALA_FMT_FM_ASSET_BUNDLE, sizeof(HALA_FMT_FM_ASSET_BUNDLE));
    memcpy(pack->encoding, HALA_FMT_FM_ENCODING, sizeof(HALA_FMT_FM_ENCODING));
    memcpy(pack->unit, HALA_FMT_FM_DEFAULT_UNIT, sizeof(HALA_FMT_FM_DEFAULT_UNIT));
    memcpy(pack->precision_route, HALA_FMT_FM_PRECISION_ROUTE, sizeof(HALA_FMT_FM_PRECISION_ROUTE));
    memcpy(pack->rounding_route, HALA_FMT_FM_ROUNDING_ROUTE, sizeof(HALA_FMT_FM_ROUNDING_ROUTE));
    memcpy(pack->exception_route, HALA_FMT_FM_EXCEPTION_ROUTE, sizeof(HALA_FMT_FM_EXCEPTION_ROUTE));
    memcpy(pack->comparison_route, HALA_FMT_FM_COMPARISON_ROUTE, sizeof(HALA_FMT_FM_COMPARISON_ROUTE));
    status = hala_fp_get_family_f64(&pack->precision_family);
    if (status != HALA_OK) return status;
    pack->rounding_snapshot.current_mode = HALA_FP_ROUND_NEAREST_EVEN;
    pack->rounding_snapshot.previous_mode = HALA_FP_ROUND_NEAREST_EVEN;
    return s_bind_float_model_pack_storage(pack);
}

HALA_EXPORT hala_status_t hala_fmt_float_model_pack_from_parts(
    hala_fmt_float_model_pack_t* pack,
    const hala_fp_precision_family_t* family,
    const hala_fp_round_snapshot_t* rounding,
    const hala_fp_exception_flags_t* exceptions,
    const hala_fp_reference_compare_t* compare,
    const char* label) {
    hala_status_t status = HALA_OK;
    const char* effective_label = label ? label : "unnamed";
    if (!pack || !family || !rounding || !exceptions || !compare) {
        return HALA_ERR_NULL_PTR;
    }
    if (strlen(effective_label) >= HALA_FMT_FM_LABEL_CAP) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fmt_float_model_pack_init(pack);
    if (status != HALA_OK) {
        return status;
    }
    memcpy(pack->label, effective_label, strlen(effective_label) + 1u);
    memcpy(&pack->precision_family, family, sizeof(*family));
    memcpy(&pack->rounding_snapshot, rounding, sizeof(*rounding));
    memcpy(&pack->exception_flags, exceptions, sizeof(*exceptions));
    memcpy(&pack->reference_compare, compare, sizeof(*compare));
    pack->package_timestamp_ns = rounding->timestamp_ns;
    if (s_exception_flags_last_timestamp(exceptions) > pack->package_timestamp_ns) {
        pack->package_timestamp_ns = s_exception_flags_last_timestamp(exceptions);
    }
    if (pack->package_timestamp_ns == 0u) {
        pack->package_timestamp_ns = s_timestamp_ns_now();
    }
    status = s_bind_float_model_pack_storage(pack);
    if (status != HALA_OK) {
        return status;
    }
    return s_validate_float_model_pack(pack);
}

HALA_EXPORT hala_status_t hala_fmt_write_float_model_pack(
    const hala_fmt_float_model_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written) {
    hala_status_t status = HALA_OK;
    int32_t pos = 0;
    if (!pack || !buf || !written) {
        return HALA_ERR_NULL_PTR;
    }
    *written = 0;
    if (buf_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (s_validate_float_model_pack(pack) != HALA_OK) {
        return HALA_ERR_INVALID_ARG;
    }
    status = s_appendf(buf, buf_size, &pos, "# HaLa float_model result pack\n");
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "pack_id: %s\n", pack->pack_id);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "schema_version: %d\n", pack->schema_version);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "version_tag: %s\n", pack->version_tag);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "asset_bundle: %s\n", pack->asset_bundle);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "label: %s\n", pack->label[0] ? pack->label : "unnamed");
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "encoding: %s\n", pack->encoding);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "unit: %s\n", pack->unit);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "package_timestamp_ns: %llu\n",
                       (unsigned long long)pack->package_timestamp_ns);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.precision_family_declaration: %s\n", pack->precision_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.rounding_mode_snapshot: %s\n", pack->rounding_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.exception_flag_record: %s\n", pack->exception_route);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "route.reference_comparison_archive: %s\n", pack->comparison_route);
    if (status != HALA_OK) return status;

    status = s_appendf(buf, buf_size, &pos, "precision.name: %s\n", pack->precision_family.name);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.total_bits: %d\n", pack->precision_family.total_bits);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.mantissa_bits: %d\n", pack->precision_family.mantissa_bits);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.exponent_bits: %d\n", pack->precision_family.exponent_bits);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.exponent_bias: %d\n", pack->precision_family.exponent_bias);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.radix: %d\n", pack->precision_family.radix);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.epsilon: %.17g\n", pack->precision_family.epsilon);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.min_positive: %.17g\n", pack->precision_family.min_positive);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.min_normal: %.17g\n", pack->precision_family.min_normal);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.max_finite: %.17g\n", pack->precision_family.max_finite);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.has_infinity: %d\n", pack->precision_family.has_infinity);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.has_quiet_nan: %d\n", pack->precision_family.has_quiet_nan);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.has_signaling_nan: %d\n", pack->precision_family.has_signaling_nan);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "precision.has_denorm: %d\n", pack->precision_family.has_denorm);
    if (status != HALA_OK) return status;

    status = s_appendf(buf, buf_size, &pos, "rounding.current_mode: %s\n",
                       s_fp_round_mode_name(pack->rounding_snapshot.current_mode));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "rounding.previous_mode: %s\n",
                       s_fp_round_mode_name(pack->rounding_snapshot.previous_mode));
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "rounding.timestamp_ns: %llu\n",
                       (unsigned long long)pack->rounding_snapshot.timestamp_ns);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "rounding.switch_count: %u\n", pack->rounding_snapshot.switch_count);
    if (status != HALA_OK) return status;

#define HALA_FMT_WRITE_FP_DETAIL(prefix, detail) \
    status = s_appendf(buf, buf_size, &pos, prefix ".trigger_count: %llu\n", \
                       (unsigned long long)(detail).trigger_count); \
    if (status != HALA_OK) return status; \
    status = s_appendf(buf, buf_size, &pos, prefix ".first_trigger_val: %.17g\n", (detail).first_trigger_val); \
    if (status != HALA_OK) return status; \
    status = s_appendf(buf, buf_size, &pos, prefix ".last_trigger_val: %.17g\n", (detail).last_trigger_val); \
    if (status != HALA_OK) return status; \
    status = s_appendf(buf, buf_size, &pos, prefix ".first_trigger_loc: %s\n", \
                       (detail).first_trigger_loc ? (detail).first_trigger_loc : ""); \
    if (status != HALA_OK) return status; \
    status = s_appendf(buf, buf_size, &pos, prefix ".first_trigger_ns: %llu\n", \
                       (unsigned long long)(detail).first_trigger_ns); \
    if (status != HALA_OK) return status; \
    status = s_appendf(buf, buf_size, &pos, prefix ".last_trigger_ns: %llu\n", \
                       (unsigned long long)(detail).last_trigger_ns); \
    if (status != HALA_OK) return status

    status = s_appendf(buf, buf_size, &pos, "exceptions.active_flags: %u\n", pack->exception_flags.active_flags);
    if (status != HALA_OK) return status;
    HALA_FMT_WRITE_FP_DETAIL("exceptions.invalid", pack->exception_flags.invalid);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.divbyzero", pack->exception_flags.divbyzero);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.overflow", pack->exception_flags.overflow);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.underflow", pack->exception_flags.underflow);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.inexact", pack->exception_flags.inexact);
#undef HALA_FMT_WRITE_FP_DETAIL

    status = s_appendf(buf, buf_size, &pos, "comparison.computed: %.17g\n", pack->reference_compare.computed);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.reference: %.17g\n", pack->reference_compare.reference);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.absolute_error: %.17g\n", pack->reference_compare.absolute_error);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.relative_error: %.17g\n", pack->reference_compare.relative_error);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.ulp_error: %lld\n", (long long)pack->reference_compare.ulp_error);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.tolerance_abs: %.17g\n", pack->reference_compare.tolerance_abs);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.tolerance_rel: %.17g\n", pack->reference_compare.tolerance_rel);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.tolerance_ulp: %lld\n", (long long)pack->reference_compare.tolerance_ulp);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.within_abs_tol: %d\n", pack->reference_compare.within_abs_tol);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.within_rel_tol: %d\n", pack->reference_compare.within_rel_tol);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.within_ulp_tol: %d\n", pack->reference_compare.within_ulp_tol);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.both_nan: %d\n", pack->reference_compare.both_nan);
    if (status != HALA_OK) return status;
    status = s_appendf(buf, buf_size, &pos, "comparison.both_inf: %d\n", pack->reference_compare.both_inf);
    if (status != HALA_OK) return status;
    *written = pos;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_read_float_model_pack(
    const char* text,
    hala_fmt_float_model_pack_t* pack) {
    const char* cursor = text;
    hala_status_t status = HALA_OK;
    int have_pack_id = 0;
    int have_schema_version = 0;
    int have_version_tag = 0;
    int have_asset_bundle = 0;
    int have_label = 0;
    int have_encoding = 0;
    int have_unit = 0;
    int have_package_timestamp = 0;
    int have_precision_route = 0;
    int have_rounding_route = 0;
    int have_exception_route = 0;
    int have_comparison_route = 0;
    int have_precision_name = 0;
    int have_total_bits = 0;
    int have_mantissa_bits = 0;
    int have_exponent_bits = 0;
    int have_exponent_bias = 0;
    int have_radix = 0;
    int have_epsilon = 0;
    int have_min_positive = 0;
    int have_min_normal = 0;
    int have_max_finite = 0;
    int have_has_infinity = 0;
    int have_has_quiet_nan = 0;
    int have_has_signaling_nan = 0;
    int have_has_denorm = 0;
    int have_rounding_current = 0;
    int have_rounding_previous = 0;
    int have_rounding_timestamp = 0;
    int have_rounding_switch_count = 0;
    uint32_t detail_fields[5] = {0u, 0u, 0u, 0u, 0u};
    int have_active_flags = 0;
    int have_cmp_computed = 0;
    int have_cmp_reference = 0;
    int have_cmp_abs = 0;
    int have_cmp_rel = 0;
    int have_cmp_ulp = 0;
    int have_cmp_tol_abs = 0;
    int have_cmp_tol_rel = 0;
    int have_cmp_tol_ulp = 0;
    int have_cmp_within_abs = 0;
    int have_cmp_within_rel = 0;
    int have_cmp_within_ulp = 0;
    int have_cmp_both_nan = 0;
    int have_cmp_both_inf = 0;
    if (!text || !pack) {
        return HALA_ERR_NULL_PTR;
    }
    status = hala_fmt_float_model_pack_init(pack);
    if (status != HALA_OK) return status;

    s_skip_utf8_bom(&cursor);
    while (*cursor != '\0') {
        const char* line_begin = cursor;
        const char* line_end = cursor;
        const char* content = cursor;
        char key[96];
        char value[160];

        while (*line_end != '\0' && *line_end != '\r' && *line_end != '\n') {
            ++line_end;
        }
        s_skip_horizontal_space(&content);
        if (*content == '\0' || *content == '#') {
            cursor = line_end;
            s_skip_line_ending(&cursor);
            continue;
        }
        status = s_parse_key_value_line(line_begin, line_end,
                                        key, (int32_t)sizeof(key),
                                        value, (int32_t)sizeof(value));
        if (status != HALA_OK) return status;

        if (strcmp(key, "pack_id") == 0) {
            if (strlen(value) >= HALA_FMT_FM_PACK_ID_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->pack_id, value, strlen(value) + 1u);
            have_pack_id = 1;
        } else if (strcmp(key, "schema_version") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->schema_version = parsed;
            have_schema_version = 1;
        } else if (strcmp(key, "version_tag") == 0) {
            if (strlen(value) >= HALA_FMT_FM_VERSION_TAG_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->version_tag, value, strlen(value) + 1u);
            have_version_tag = 1;
        } else if (strcmp(key, "asset_bundle") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ASSET_BUNDLE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->asset_bundle, value, strlen(value) + 1u);
            have_asset_bundle = 1;
        } else if (strcmp(key, "label") == 0) {
            if (strlen(value) >= HALA_FMT_FM_LABEL_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->label, value, strlen(value) + 1u);
            have_label = 1;
        } else if (strcmp(key, "encoding") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ENCODING_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->encoding, value, strlen(value) + 1u);
            have_encoding = 1;
        } else if (strcmp(key, "unit") == 0) {
            if (strlen(value) >= HALA_FMT_FM_UNIT_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->unit, value, strlen(value) + 1u);
            have_unit = 1;
        } else if (strcmp(key, "package_timestamp_ns") == 0) {
            uint64_t parsed = 0;
            if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->package_timestamp_ns = parsed;
            have_package_timestamp = 1;
        } else if (strcmp(key, "route.precision_family_declaration") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->precision_route, value, strlen(value) + 1u);
            have_precision_route = 1;
        } else if (strcmp(key, "route.rounding_mode_snapshot") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->rounding_route, value, strlen(value) + 1u);
            have_rounding_route = 1;
        } else if (strcmp(key, "route.exception_flag_record") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->exception_route, value, strlen(value) + 1u);
            have_exception_route = 1;
        } else if (strcmp(key, "route.reference_comparison_archive") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->comparison_route, value, strlen(value) + 1u);
            have_comparison_route = 1;
        } else if (strcmp(key, "precision.name") == 0) {
            if (strlen(value) >= HALA_FMT_FM_NAME_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->precision_name_storage, value, strlen(value) + 1u);
            pack->precision_family.name = pack->precision_name_storage;
            have_precision_name = 1;
        } else if (strcmp(key, "precision.total_bits") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.total_bits)) return HALA_ERR_INVALID_ARG;
            have_total_bits = 1;
        } else if (strcmp(key, "precision.mantissa_bits") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.mantissa_bits)) return HALA_ERR_INVALID_ARG;
            have_mantissa_bits = 1;
        } else if (strcmp(key, "precision.exponent_bits") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.exponent_bits)) return HALA_ERR_INVALID_ARG;
            have_exponent_bits = 1;
        } else if (strcmp(key, "precision.exponent_bias") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.exponent_bias)) return HALA_ERR_INVALID_ARG;
            have_exponent_bias = 1;
        } else if (strcmp(key, "precision.radix") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.radix)) return HALA_ERR_INVALID_ARG;
            have_radix = 1;
        } else if (strcmp(key, "precision.epsilon") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->precision_family.epsilon)) return HALA_ERR_INVALID_ARG;
            have_epsilon = 1;
        } else if (strcmp(key, "precision.min_positive") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->precision_family.min_positive)) return HALA_ERR_INVALID_ARG;
            have_min_positive = 1;
        } else if (strcmp(key, "precision.min_normal") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->precision_family.min_normal)) return HALA_ERR_INVALID_ARG;
            have_min_normal = 1;
        } else if (strcmp(key, "precision.max_finite") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->precision_family.max_finite)) return HALA_ERR_INVALID_ARG;
            have_max_finite = 1;
        } else if (strcmp(key, "precision.has_infinity") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.has_infinity)) return HALA_ERR_INVALID_ARG;
            have_has_infinity = 1;
        } else if (strcmp(key, "precision.has_quiet_nan") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.has_quiet_nan)) return HALA_ERR_INVALID_ARG;
            have_has_quiet_nan = 1;
        } else if (strcmp(key, "precision.has_signaling_nan") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.has_signaling_nan)) return HALA_ERR_INVALID_ARG;
            have_has_signaling_nan = 1;
        } else if (strcmp(key, "precision.has_denorm") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->precision_family.has_denorm)) return HALA_ERR_INVALID_ARG;
            have_has_denorm = 1;
        } else if (strcmp(key, "rounding.current_mode") == 0) {
            if (!s_parse_fp_round_mode_span(value, value + strlen(value), &pack->rounding_snapshot.current_mode)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_rounding_current = 1;
        } else if (strcmp(key, "rounding.previous_mode") == 0) {
            if (!s_parse_fp_round_mode_span(value, value + strlen(value), &pack->rounding_snapshot.previous_mode)) {
                return HALA_ERR_INVALID_ARG;
            }
            have_rounding_previous = 1;
        } else if (strcmp(key, "rounding.timestamp_ns") == 0) {
            uint64_t parsed = 0;
            if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->rounding_snapshot.timestamp_ns = parsed;
            have_rounding_timestamp = 1;
        } else if (strcmp(key, "rounding.switch_count") == 0) {
            uint32_t parsed = 0;
            if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->rounding_snapshot.switch_count = parsed;
            have_rounding_switch_count = 1;
        } else if (strcmp(key, "exceptions.active_flags") == 0) {
            uint32_t parsed = 0;
            if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->exception_flags.active_flags = parsed;
            have_active_flags = 1;
        } else if (strncmp(key, "exceptions.", 11) == 0) {
            const char* field = key + 11;
            const char* dot = strchr(field, '.');
            hala_fp_exception_detail_t* detail = NULL;
            uint32_t* seen = NULL;
            if (!dot) return HALA_ERR_INVALID_ARG;
            if ((size_t)(dot - field) == 7u && strncmp(field, "invalid", 7u) == 0) {
                detail = &pack->exception_flags.invalid;
                seen = &detail_fields[0];
            } else if ((size_t)(dot - field) == 9u && strncmp(field, "divbyzero", 9u) == 0) {
                detail = &pack->exception_flags.divbyzero;
                seen = &detail_fields[1];
            } else if ((size_t)(dot - field) == 8u && strncmp(field, "overflow", 8u) == 0) {
                detail = &pack->exception_flags.overflow;
                seen = &detail_fields[2];
            } else if ((size_t)(dot - field) == 9u && strncmp(field, "underflow", 9u) == 0) {
                detail = &pack->exception_flags.underflow;
                seen = &detail_fields[3];
            } else if ((size_t)(dot - field) == 7u && strncmp(field, "inexact", 7u) == 0) {
                detail = &pack->exception_flags.inexact;
                seen = &detail_fields[4];
            } else {
                return HALA_ERR_INVALID_ARG;
            }
            field = dot + 1;
            if (strcmp(field, "trigger_count") == 0) {
                uint64_t parsed = 0;
                if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
                detail->trigger_count = parsed;
                *seen |= 0x01u;
            } else if (strcmp(field, "first_trigger_val") == 0) {
                if (!s_parse_double_span(value, value + strlen(value), &detail->first_trigger_val)) return HALA_ERR_INVALID_ARG;
                *seen |= 0x02u;
            } else if (strcmp(field, "last_trigger_val") == 0) {
                if (!s_parse_double_span(value, value + strlen(value), &detail->last_trigger_val)) return HALA_ERR_INVALID_ARG;
                *seen |= 0x04u;
            } else if (strcmp(field, "first_trigger_loc") == 0) {
                char* dst = NULL;
                if (detail == &pack->exception_flags.invalid) dst = pack->invalid_location_storage;
                else if (detail == &pack->exception_flags.divbyzero) dst = pack->divzero_location_storage;
                else if (detail == &pack->exception_flags.overflow) dst = pack->overflow_location_storage;
                else if (detail == &pack->exception_flags.underflow) dst = pack->underflow_location_storage;
                else dst = pack->inexact_location_storage;
                if (strlen(value) >= HALA_FMT_FM_LOCATION_CAP) return HALA_ERR_INVALID_ARG;
                memcpy(dst, value, strlen(value) + 1u);
                detail->first_trigger_loc = dst;
                *seen |= 0x08u;
            } else if (strcmp(field, "first_trigger_ns") == 0) {
                uint64_t parsed = 0;
                if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
                detail->first_trigger_ns = parsed;
                *seen |= 0x10u;
            } else if (strcmp(field, "last_trigger_ns") == 0) {
                uint64_t parsed = 0;
                if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
                detail->last_trigger_ns = parsed;
                *seen |= 0x20u;
            } else {
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(key, "comparison.computed") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->reference_compare.computed)) return HALA_ERR_INVALID_ARG;
            have_cmp_computed = 1;
        } else if (strcmp(key, "comparison.reference") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->reference_compare.reference)) return HALA_ERR_INVALID_ARG;
            have_cmp_reference = 1;
        } else if (strcmp(key, "comparison.absolute_error") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->reference_compare.absolute_error)) return HALA_ERR_INVALID_ARG;
            have_cmp_abs = 1;
        } else if (strcmp(key, "comparison.relative_error") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->reference_compare.relative_error)) return HALA_ERR_INVALID_ARG;
            have_cmp_rel = 1;
        } else if (strcmp(key, "comparison.ulp_error") == 0) {
            if (!s_parse_int64_span(value, value + strlen(value), &pack->reference_compare.ulp_error)) return HALA_ERR_INVALID_ARG;
            have_cmp_ulp = 1;
        } else if (strcmp(key, "comparison.tolerance_abs") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->reference_compare.tolerance_abs)) return HALA_ERR_INVALID_ARG;
            have_cmp_tol_abs = 1;
        } else if (strcmp(key, "comparison.tolerance_rel") == 0) {
            if (!s_parse_double_span(value, value + strlen(value), &pack->reference_compare.tolerance_rel)) return HALA_ERR_INVALID_ARG;
            have_cmp_tol_rel = 1;
        } else if (strcmp(key, "comparison.tolerance_ulp") == 0) {
            if (!s_parse_int64_span(value, value + strlen(value), &pack->reference_compare.tolerance_ulp)) return HALA_ERR_INVALID_ARG;
            have_cmp_tol_ulp = 1;
        } else if (strcmp(key, "comparison.within_abs_tol") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->reference_compare.within_abs_tol)) return HALA_ERR_INVALID_ARG;
            have_cmp_within_abs = 1;
        } else if (strcmp(key, "comparison.within_rel_tol") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->reference_compare.within_rel_tol)) return HALA_ERR_INVALID_ARG;
            have_cmp_within_rel = 1;
        } else if (strcmp(key, "comparison.within_ulp_tol") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->reference_compare.within_ulp_tol)) return HALA_ERR_INVALID_ARG;
            have_cmp_within_ulp = 1;
        } else if (strcmp(key, "comparison.both_nan") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->reference_compare.both_nan)) return HALA_ERR_INVALID_ARG;
            have_cmp_both_nan = 1;
        } else if (strcmp(key, "comparison.both_inf") == 0) {
            if (!s_parse_int32_span(value, value + strlen(value), &pack->reference_compare.both_inf)) return HALA_ERR_INVALID_ARG;
            have_cmp_both_inf = 1;
        } else {
            return HALA_ERR_INVALID_ARG;
        }

        cursor = line_end;
        s_skip_line_ending(&cursor);
    }

    if (!have_pack_id || !have_schema_version || !have_version_tag || !have_asset_bundle ||
        !have_label || !have_encoding || !have_unit || !have_package_timestamp ||
        !have_precision_route || !have_rounding_route || !have_exception_route || !have_comparison_route ||
        !have_precision_name || !have_total_bits || !have_mantissa_bits || !have_exponent_bits ||
        !have_exponent_bias || !have_radix || !have_epsilon || !have_min_positive ||
        !have_min_normal || !have_max_finite || !have_has_infinity || !have_has_quiet_nan ||
        !have_has_signaling_nan || !have_has_denorm || !have_rounding_current ||
        !have_rounding_previous || !have_rounding_timestamp || !have_rounding_switch_count ||
        !have_active_flags || !have_cmp_computed || !have_cmp_reference || !have_cmp_abs ||
        !have_cmp_rel || !have_cmp_ulp || !have_cmp_tol_abs || !have_cmp_tol_rel ||
        !have_cmp_tol_ulp || !have_cmp_within_abs || !have_cmp_within_rel ||
        !have_cmp_within_ulp || !have_cmp_both_nan || !have_cmp_both_inf) {
        return HALA_ERR_INVALID_ARG;
    }
    for (int i = 0; i < 5; ++i) {
        if (detail_fields[i] != 0x3Fu) {
            return HALA_ERR_INVALID_ARG;
        }
    }
    HALA_CHECK(s_bind_float_model_pack_storage(pack));
    if (strcmp(pack->pack_id, HALA_FMT_FM_PACK_ID) != 0 ||
        strcmp(pack->version_tag, HALA_FMT_FM_VERSION_TAG) != 0 ||
        strcmp(pack->asset_bundle, HALA_FMT_FM_ASSET_BUNDLE) != 0 ||
        strcmp(pack->encoding, HALA_FMT_FM_ENCODING) != 0 ||
        strcmp(pack->precision_route, HALA_FMT_FM_PRECISION_ROUTE) != 0 ||
        strcmp(pack->rounding_route, HALA_FMT_FM_ROUNDING_ROUTE) != 0 ||
        strcmp(pack->exception_route, HALA_FMT_FM_EXCEPTION_ROUTE) != 0 ||
        strcmp(pack->comparison_route, HALA_FMT_FM_COMPARISON_ROUTE) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_fp_round_mode_name(pack->rounding_snapshot.current_mode) ||
        !s_fp_round_mode_name(pack->rounding_snapshot.previous_mode) ||
        !s_fp_exception_mask_valid(pack->exception_flags.active_flags) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_abs_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_rel_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_ulp_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.both_nan) ||
        !s_fp_bool_flag_valid(pack->reference_compare.both_inf)) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}
#endif */

HALA_EXPORT hala_status_t hala_fmt_float_model_pack_init(
    hala_fmt_float_model_pack_t* pack) {
    if (!pack) {
        return HALA_ERR_NULL_PTR;
    }
    memset(pack, 0, sizeof(*pack));
    pack->schema_version = HALA_FMT_FM_SCHEMA_VERSION;
    memcpy(pack->pack_id, HALA_FMT_FM_PACK_ID, sizeof(HALA_FMT_FM_PACK_ID));
    memcpy(pack->version_tag, HALA_FMT_FM_VERSION_TAG, sizeof(HALA_FMT_FM_VERSION_TAG));
    memcpy(pack->asset_bundle, HALA_FMT_FM_ASSET_BUNDLE, sizeof(HALA_FMT_FM_ASSET_BUNDLE));
    memcpy(pack->encoding, HALA_FMT_FM_ENCODING, sizeof(HALA_FMT_FM_ENCODING));
    memcpy(pack->unit, HALA_FMT_FM_DEFAULT_UNIT, sizeof(HALA_FMT_FM_DEFAULT_UNIT));
    memcpy(pack->precision_route, HALA_FMT_FM_PRECISION_ROUTE, sizeof(HALA_FMT_FM_PRECISION_ROUTE));
    memcpy(pack->rounding_route, HALA_FMT_FM_ROUNDING_ROUTE, sizeof(HALA_FMT_FM_ROUNDING_ROUTE));
    memcpy(pack->exception_route, HALA_FMT_FM_EXCEPTION_ROUTE, sizeof(HALA_FMT_FM_EXCEPTION_ROUTE));
    memcpy(pack->comparison_route, HALA_FMT_FM_COMPARISON_ROUTE, sizeof(HALA_FMT_FM_COMPARISON_ROUTE));
    HALA_CHECK(hala_fp_get_family_f64(&pack->precision_family));
    pack->rounding_snapshot.current_mode = HALA_FP_ROUND_NEAREST_EVEN;
    pack->rounding_snapshot.previous_mode = HALA_FP_ROUND_NEAREST_EVEN;
    return s_bind_float_model_pack_storage(pack);
}

HALA_EXPORT hala_status_t hala_fmt_float_model_pack_from_parts(
    hala_fmt_float_model_pack_t* pack,
    const hala_fp_precision_family_t* family,
    const hala_fp_round_snapshot_t* rounding,
    const hala_fp_exception_flags_t* exceptions,
    const hala_fp_reference_compare_t* compare,
    const char* label) {
    hala_status_t status = HALA_OK;
    const char* effective_label = label ? label : "unnamed";
    if (!pack || !family || !rounding || !exceptions || !compare) {
        return HALA_ERR_NULL_PTR;
    }
    if (strlen(effective_label) >= HALA_FMT_FM_LABEL_CAP) {
        return HALA_ERR_INVALID_ARG;
    }
    status = hala_fmt_float_model_pack_init(pack);
    if (status != HALA_OK) {
        return status;
    }
    memcpy(pack->label, effective_label, strlen(effective_label) + 1u);
    memcpy(&pack->precision_family, family, sizeof(*family));
    memcpy(&pack->rounding_snapshot, rounding, sizeof(*rounding));
    memcpy(&pack->exception_flags, exceptions, sizeof(*exceptions));
    memcpy(&pack->reference_compare, compare, sizeof(*compare));
    pack->package_timestamp_ns = rounding->timestamp_ns;
    if (s_exception_flags_last_timestamp(exceptions) > pack->package_timestamp_ns) {
        pack->package_timestamp_ns = s_exception_flags_last_timestamp(exceptions);
    }
    if (pack->package_timestamp_ns == 0u) {
        pack->package_timestamp_ns = s_timestamp_ns_now();
    }
    HALA_CHECK(s_bind_float_model_pack_storage(pack));
    return s_validate_float_model_pack(pack);
}

HALA_EXPORT hala_status_t hala_fmt_write_float_model_pack(
    const hala_fmt_float_model_pack_t* pack,
    char* buf,
    int32_t buf_size,
    int32_t* written) {
    int32_t pos = 0;
    if (!pack || !buf || !written) {
        return HALA_ERR_NULL_PTR;
    }
    *written = 0;
    if (buf_size <= 0) {
        return HALA_ERR_INVALID_ARG;
    }
    HALA_CHECK(s_validate_float_model_pack(pack));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "# HaLa float_model result pack\n"));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "pack_id: %s\n", pack->pack_id));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "schema_version: %d\n", pack->schema_version));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "version_tag: %s\n", pack->version_tag));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "asset_bundle: %s\n", pack->asset_bundle));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "label: %s\n", pack->label));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "encoding: %s\n", pack->encoding));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "unit: %s\n", pack->unit));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "package_timestamp_ns: %llu\n",
                         (unsigned long long)pack->package_timestamp_ns));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.object_id: %s\n",
                         HALA_FMT_FM_PRECISION_OBJECT_ID));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.project_route: %s\n",
                         pack->precision_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "route.precision_family_declaration: %s\n",
                         pack->precision_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "route.rounding_mode_snapshot: %s\n",
                         pack->rounding_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "route.exception_flag_record: %s\n",
                         pack->exception_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "route.reference_comparison_archive: %s\n",
                         pack->comparison_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.name: %s\n", pack->precision_family.name));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.total_bits: %d\n", pack->precision_family.total_bits));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.mantissa_bits: %d\n", pack->precision_family.mantissa_bits));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.exponent_bits: %d\n", pack->precision_family.exponent_bits));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.exponent_bias: %d\n", pack->precision_family.exponent_bias));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.radix: %d\n", pack->precision_family.radix));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.epsilon: %.17g\n", pack->precision_family.epsilon));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.min_positive: %.17g\n", pack->precision_family.min_positive));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.min_normal: %.17g\n", pack->precision_family.min_normal));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.max_finite: %.17g\n", pack->precision_family.max_finite));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.has_infinity: %d\n", pack->precision_family.has_infinity));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.has_quiet_nan: %d\n", pack->precision_family.has_quiet_nan));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.has_signaling_nan: %d\n", pack->precision_family.has_signaling_nan));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.has_denorm: %d\n", pack->precision_family.has_denorm));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "precision.proxy_declaration: %d\n",
                         s_float_model_precision_is_proxy(&pack->precision_family)));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "rounding.object_id: %s\n",
                         HALA_FMT_FM_ROUNDING_OBJECT_ID));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "rounding.project_route: %s\n",
                         pack->rounding_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "rounding.current_mode: %s\n",
                         s_fp_round_mode_name(pack->rounding_snapshot.current_mode)));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "rounding.previous_mode: %s\n",
                         s_fp_round_mode_name(pack->rounding_snapshot.previous_mode)));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "rounding.timestamp_ns: %llu\n",
                         (unsigned long long)pack->rounding_snapshot.timestamp_ns));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "rounding.switch_count: %u\n",
                         pack->rounding_snapshot.switch_count));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "rounding.thread_local: 1\n"));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "exception.project_route: %s\n",
                         pack->exception_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "exceptions.active_flags: %u\n",
                         pack->exception_flags.active_flags));
#define HALA_FMT_WRITE_FP_DETAIL(prefix, detail) \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".trigger_count: %llu\n", (unsigned long long)(detail).trigger_count)); \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".first_trigger_val: %.17g\n", (detail).first_trigger_val)); \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".last_trigger_val: %.17g\n", (detail).last_trigger_val)); \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".first_trigger_loc: %s\n", (detail).first_trigger_loc ? (detail).first_trigger_loc : "")); \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".first_trigger_ns: %llu\n", (unsigned long long)(detail).first_trigger_ns)); \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".last_trigger_ns: %llu\n", (unsigned long long)(detail).last_trigger_ns))
    HALA_FMT_WRITE_FP_DETAIL("exceptions.invalid", pack->exception_flags.invalid);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.divbyzero", pack->exception_flags.divbyzero);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.overflow", pack->exception_flags.overflow);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.underflow", pack->exception_flags.underflow);
    HALA_FMT_WRITE_FP_DETAIL("exceptions.inexact", pack->exception_flags.inexact);
#undef HALA_FMT_WRITE_FP_DETAIL
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "exception.archive.object_id: %s\n",
                         HALA_FMT_FM_EXCEPTION_OBJECT_ID));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "exception.archive.asset_path: %s\n",
                         HALA_FMT_FM_EXCEPTION_ASSET_PATH));
    {
        static const struct {
            hala_fp_exception_t exc;
            const char* name;
        } s_exception_order[] = {
            { HALA_FP_EXC_INVALID, "invalid" },
            { HALA_FP_EXC_DIVBYZERO, "division_by_zero" },
            { HALA_FP_EXC_OVERFLOW, "overflow" },
            { HALA_FP_EXC_UNDERFLOW, "underflow" },
            { HALA_FP_EXC_INEXACT, "inexact" },
        };
        uint32_t active_index = 0u;
        size_t i = 0u;

        HALA_CHECK(s_appendf(buf, buf_size, &pos,
                             "exception.archive.active_flags.count: %u\n",
                             s_fp_exception_active_count(pack->exception_flags.active_flags)));
        for (i = 0u; i < sizeof(s_exception_order) / sizeof(s_exception_order[0]); ++i) {
            if ((pack->exception_flags.active_flags & (uint32_t)s_exception_order[i].exc) == 0u) {
                continue;
            }
            HALA_CHECK(s_appendf(buf, buf_size, &pos,
                                 "exception.archive.active_flags.%u: %s\n",
                                 active_index,
                                 s_exception_order[i].name));
            active_index += 1u;
        }
    }
#define HALA_FMT_WRITE_FP_DETAIL_ARCHIVE(prefix, detail) \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".trigger_count: %llu\n", (unsigned long long)(detail).trigger_count)); \
    if ((detail).trigger_count > 0u) { \
        HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".first_trigger_value: %.17g\n", (detail).first_trigger_val)); \
        HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".last_trigger_value: %.17g\n", (detail).last_trigger_val)); \
        HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".first_trigger_location: %s\n", (detail).first_trigger_loc ? (detail).first_trigger_loc : "")); \
    } \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".first_trigger_ns: %llu\n", (unsigned long long)(detail).first_trigger_ns)); \
    HALA_CHECK(s_appendf(buf, buf_size, &pos, prefix ".last_trigger_ns: %llu\n", (unsigned long long)(detail).last_trigger_ns))
    HALA_FMT_WRITE_FP_DETAIL_ARCHIVE("exception.archive.invalid", pack->exception_flags.invalid);
    HALA_FMT_WRITE_FP_DETAIL_ARCHIVE("exception.archive.division_by_zero", pack->exception_flags.divbyzero);
    HALA_FMT_WRITE_FP_DETAIL_ARCHIVE("exception.archive.overflow", pack->exception_flags.overflow);
    HALA_FMT_WRITE_FP_DETAIL_ARCHIVE("exception.archive.underflow", pack->exception_flags.underflow);
    HALA_FMT_WRITE_FP_DETAIL_ARCHIVE("exception.archive.inexact", pack->exception_flags.inexact);
#undef HALA_FMT_WRITE_FP_DETAIL_ARCHIVE
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "exception.archive.diagnostic_tags.count: 2\n"));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "exception.archive.diagnostic_tags.0: %s\n",
                         HALA_FMT_FM_DIAGNOSTIC_TAG0));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "exception.archive.diagnostic_tags.1: %s\n",
                         HALA_FMT_FM_DIAGNOSTIC_TAG1));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.project_route: %s\n",
                         pack->comparison_route));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.computed: %.17g\n", pack->reference_compare.computed));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.reference: %.17g\n", pack->reference_compare.reference));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.absolute_error: %.17g\n", pack->reference_compare.absolute_error));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.relative_error: %.17g\n", pack->reference_compare.relative_error));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.ulp_error: %lld\n", (long long)pack->reference_compare.ulp_error));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.tolerance_abs: %.17g\n", pack->reference_compare.tolerance_abs));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.tolerance_rel: %.17g\n", pack->reference_compare.tolerance_rel));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.tolerance_ulp: %lld\n", (long long)pack->reference_compare.tolerance_ulp));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.within_abs_tol: %d\n", pack->reference_compare.within_abs_tol));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.within_rel_tol: %d\n", pack->reference_compare.within_rel_tol));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.within_ulp_tol: %d\n", pack->reference_compare.within_ulp_tol));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.both_nan: %d\n", pack->reference_compare.both_nan));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "comparison.both_inf: %d\n", pack->reference_compare.both_inf));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.object_id: %s\n",
                         HALA_FMT_FM_REFERENCE_OBJECT_ID));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.asset_path: %s\n",
                         HALA_FMT_FM_REFERENCE_ASSET_PATH));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.diagnostic_tags.count: 2\n"));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.diagnostic_tags.0: %s\n",
                         HALA_FMT_FM_DIAGNOSTIC_TAG0));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.diagnostic_tags.1: %s\n",
                         HALA_FMT_FM_DIAGNOSTIC_TAG1));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.computed: %.17g\n",
                         pack->reference_compare.computed));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.reference: %.17g\n",
                         pack->reference_compare.reference));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.absolute_error: %.17g\n",
                         pack->reference_compare.absolute_error));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.relative_error: %.17g\n",
                         pack->reference_compare.relative_error));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.ulp_error: %lld\n",
                         (long long)pack->reference_compare.ulp_error));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.tolerance_abs: %.17g\n",
                         pack->reference_compare.tolerance_abs));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.tolerance_rel: %.17g\n",
                         pack->reference_compare.tolerance_rel));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.tolerance_ulp: %lld\n",
                         (long long)pack->reference_compare.tolerance_ulp));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.within_abs_tol: %d\n",
                         pack->reference_compare.within_abs_tol));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.within_rel_tol: %d\n",
                         pack->reference_compare.within_rel_tol));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.within_ulp_tol: %d\n",
                         pack->reference_compare.within_ulp_tol));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.both_nan: %d\n",
                         pack->reference_compare.both_nan));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.both_inf: %d\n",
                         pack->reference_compare.both_inf));
    HALA_CHECK(s_appendf(buf, buf_size, &pos, "reference.archive.comparison.passed: %d\n",
                         hala_fp_ref_passed(&pack->reference_compare) ? 1 : 0));
    HALA_CHECK(s_appendf(buf, buf_size, &pos,
                         "reference.archive.comparison.within_tolerance: %d\n",
                         hala_fp_ref_passed(&pack->reference_compare) ? 1 : 0));
    HALA_CHECK(s_appendf(buf, buf_size, &pos,
                         "reference.archive.comparison.interpretation: %s\n",
                         s_reference_compare_interpretation(&pack->reference_compare)));
    *written = pos;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_fmt_read_float_model_pack(
    const char* text,
    hala_fmt_float_model_pack_t* pack) {
    const char* cursor = text;
    int have_pack_id = 0, have_schema = 0, have_version = 0, have_asset = 0;
    int have_label = 0, have_encoding = 0, have_unit = 0, have_timestamp = 0;
    int have_precision_route = 0, have_rounding_route = 0, have_exception_route = 0, have_compare_route = 0;
    int have_precision_object_id = 0, have_rounding_object_id = 0;
    int have_precision_project_route = 0, have_rounding_project_route = 0;
    int have_exception_project_route = 0, have_reference_project_route = 0;
    int have_precision_name = 0, have_rounding_current = 0, have_rounding_previous = 0;
    int have_rounding_ts = 0, have_rounding_count = 0, have_rounding_thread_local = 0, have_active_flags = 0;
    int have_compare_computed = 0, have_compare_reference = 0, have_compare_abs = 0, have_compare_rel = 0;
    int have_compare_ulp = 0, have_compare_tol_abs = 0, have_compare_tol_rel = 0, have_compare_tol_ulp = 0;
    int have_compare_abs_flag = 0, have_compare_rel_flag = 0, have_compare_ulp_flag = 0, have_compare_nan = 0, have_compare_inf = 0;
    uint8_t detail_fields[5] = {0};
    int archived_flag_count = -1;
    uint8_t archived_flag_seen = 0u;
    uint32_t archived_flag_mask = 0u;

    if (!text || !pack) {
        return HALA_ERR_NULL_PTR;
    }
    HALA_CHECK(hala_fmt_float_model_pack_init(pack));
    s_skip_utf8_bom(&cursor);
    while (*cursor != '\0') {
        const char* line_begin = cursor;
        const char* line_end = cursor;
        const char* content = cursor;
        char key[96];
        char value[192];

        while (*line_end != '\0' && *line_end != '\r' && *line_end != '\n') {
            ++line_end;
        }
        s_skip_horizontal_space(&content);
        if (*content == '\0' || *content == '#') {
            cursor = line_end;
            s_skip_line_ending(&cursor);
            continue;
        }
        HALA_CHECK(s_parse_key_value_line(line_begin, line_end,
                                          key, (int32_t)sizeof(key),
                                          value, (int32_t)sizeof(value)));
        if (strcmp(key, "pack_id") == 0) {
            if (strlen(value) >= HALA_FMT_FM_PACK_ID_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->pack_id, value, strlen(value) + 1u);
            have_pack_id = 1;
        } else if (strcmp(key, "schema_version") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->schema_version = parsed;
            have_schema = 1;
        } else if (strcmp(key, "version_tag") == 0) {
            if (strlen(value) >= HALA_FMT_FM_VERSION_TAG_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->version_tag, value, strlen(value) + 1u);
            have_version = 1;
        } else if (strcmp(key, "asset_bundle") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ASSET_BUNDLE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->asset_bundle, value, strlen(value) + 1u);
            have_asset = 1;
        } else if (strcmp(key, "label") == 0) {
            if (strlen(value) >= HALA_FMT_FM_LABEL_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->label, value, strlen(value) + 1u);
            have_label = 1;
        } else if (strcmp(key, "encoding") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ENCODING_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->encoding, value, strlen(value) + 1u);
            have_encoding = 1;
        } else if (strcmp(key, "unit") == 0) {
            if (strlen(value) >= HALA_FMT_FM_UNIT_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->unit, value, strlen(value) + 1u);
            have_unit = 1;
        } else if (strcmp(key, "package_timestamp_ns") == 0) {
            uint64_t parsed = 0;
            if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->package_timestamp_ns = parsed;
            have_timestamp = 1;
        } else if (strcmp(key, "precision.object_id") == 0) {
            if (strcmp(value, HALA_FMT_FM_PRECISION_OBJECT_ID) != 0) return HALA_ERR_INVALID_ARG;
            have_precision_object_id = 1;
        } else if (strcmp(key, "route.precision_family_declaration") == 0 ||
                   strcmp(key, "precision.project_route") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->precision_route, value, strlen(value) + 1u);
            have_precision_route = 1;
            if (strcmp(key, "precision.project_route") == 0) {
                have_precision_project_route = 1;
            }
        } else if (strcmp(key, "precision.proxy_declaration") == 0) {
            int32_t parsed = 0;
            if (!s_parse_bool01_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "rounding.object_id") == 0) {
            if (strcmp(value, HALA_FMT_FM_ROUNDING_OBJECT_ID) != 0) return HALA_ERR_INVALID_ARG;
            have_rounding_object_id = 1;
        } else if (strcmp(key, "route.rounding_mode_snapshot") == 0 ||
                   strcmp(key, "rounding.project_route") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->rounding_route, value, strlen(value) + 1u);
            have_rounding_route = 1;
            if (strcmp(key, "rounding.project_route") == 0) {
                have_rounding_project_route = 1;
            }
        } else if (strcmp(key, "route.exception_flag_record") == 0 ||
                   strcmp(key, "exception.project_route") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->exception_route, value, strlen(value) + 1u);
            have_exception_route = 1;
            if (strcmp(key, "exception.project_route") == 0) {
                have_exception_project_route = 1;
            }
        } else if (strcmp(key, "route.reference_comparison_archive") == 0 ||
                   strcmp(key, "reference.project_route") == 0) {
            if (strlen(value) >= HALA_FMT_FM_ROUTE_CAP) return HALA_ERR_INVALID_ARG;
            memcpy(pack->comparison_route, value, strlen(value) + 1u);
            have_compare_route = 1;
            if (strcmp(key, "reference.project_route") == 0) {
                have_reference_project_route = 1;
            }
        } else if (strcmp(key, "precision.name") == 0) {
            if (!s_fill_precision_family_by_name(value, &pack->precision_family)) return HALA_ERR_INVALID_ARG;
            have_precision_name = 1;
        } else if (strcmp(key, "precision.total_bits") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.total_bits = parsed;
        } else if (strcmp(key, "precision.mantissa_bits") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.mantissa_bits = parsed;
        } else if (strcmp(key, "precision.exponent_bits") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.exponent_bits = parsed;
        } else if (strcmp(key, "precision.exponent_bias") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.exponent_bias = parsed;
        } else if (strcmp(key, "precision.radix") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.radix = parsed;
        } else if (strcmp(key, "precision.epsilon") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->precision_family.epsilon)) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "precision.min_positive") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->precision_family.min_positive)) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "precision.min_normal") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->precision_family.min_normal)) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "precision.max_finite") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->precision_family.max_finite)) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "precision.has_infinity") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.has_infinity = parsed;
        } else if (strcmp(key, "precision.has_quiet_nan") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.has_quiet_nan = parsed;
        } else if (strcmp(key, "precision.has_signaling_nan") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.has_signaling_nan = parsed;
        } else if (strcmp(key, "precision.has_denorm") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->precision_family.has_denorm = parsed;
        } else if (strcmp(key, "rounding.current_mode") == 0) {
            if (!s_parse_fp_round_mode_span(value, value + strlen(value), &pack->rounding_snapshot.current_mode)) return HALA_ERR_INVALID_ARG;
            have_rounding_current = 1;
        } else if (strcmp(key, "rounding.previous_mode") == 0) {
            if (!s_parse_fp_round_mode_span(value, value + strlen(value), &pack->rounding_snapshot.previous_mode)) return HALA_ERR_INVALID_ARG;
            have_rounding_previous = 1;
        } else if (strcmp(key, "rounding.timestamp_ns") == 0) {
            uint64_t parsed = 0; if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->rounding_snapshot.timestamp_ns = parsed;
            have_rounding_ts = 1;
        } else if (strcmp(key, "rounding.switch_count") == 0) {
            uint32_t parsed = 0; if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->rounding_snapshot.switch_count = parsed;
            have_rounding_count = 1;
        } else if (strcmp(key, "rounding.thread_local") == 0) {
            int32_t parsed = 0;
            if (!s_parse_bool01_span(value, value + strlen(value), &parsed) || parsed != 1) {
                return HALA_ERR_INVALID_ARG;
            }
            have_rounding_thread_local = 1;
        } else if (strcmp(key, "exceptions.active_flags") == 0) {
            uint32_t parsed = 0; if (!s_parse_uint32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->exception_flags.active_flags = parsed;
            have_active_flags = 1;
        } else if (strcmp(key, "exception.archive.object_id") == 0) {
            if (strcmp(value, HALA_FMT_FM_EXCEPTION_OBJECT_ID) != 0) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "exception.archive.asset_path") == 0) {
            if (value[0] == '\0') return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "exception.archive.active_flags.count") == 0) {
            int32_t parsed = 0;
            if (!s_parse_int32_span(value, value + strlen(value), &parsed) ||
                parsed < 0 || parsed > 5) {
                return HALA_ERR_INVALID_ARG;
            }
            archived_flag_count = parsed;
        } else if (strncmp(key, "exception.archive.active_flags.", 29) == 0) {
            const char* index_text = key + 29;
            char* index_end = NULL;
            long parsed_index = strtol(index_text, &index_end, 10);
            uint32_t flag_mask = 0u;

            if (*index_text == '\0' || *index_end != '\0' ||
                parsed_index < 0 || parsed_index >= 5) {
                return HALA_ERR_INVALID_ARG;
            }
            if (!s_parse_fp_exception_name_span(value, value + strlen(value), &flag_mask)) {
                return HALA_ERR_INVALID_ARG;
            }
            if ((archived_flag_mask & flag_mask) != 0u ||
                (archived_flag_seen & (uint8_t)(1u << parsed_index)) != 0u) {
                return HALA_ERR_INVALID_ARG;
            }
            archived_flag_mask |= flag_mask;
            archived_flag_seen |= (uint8_t)(1u << parsed_index);
        } else if (strncmp(key, "exception.archive.", 18) == 0 ||
                   strncmp(key, "exceptions.", 11) == 0) {
            const char* field = (strncmp(key, "exception.archive.", 18) == 0) ? key + 18 : key + 11;
            hala_fp_exception_detail_t* detail = NULL;
            char* loc_storage = NULL;
            int idx = -1;
            if (strncmp(field, "invalid.", 8) == 0) { detail = &pack->exception_flags.invalid; loc_storage = pack->invalid_location_storage; field += 8; idx = 0; }
            else if (strncmp(field, "divbyzero.", 10) == 0) { detail = &pack->exception_flags.divbyzero; loc_storage = pack->divzero_location_storage; field += 10; idx = 1; }
            else if (strncmp(field, "division_by_zero.", 17) == 0) { detail = &pack->exception_flags.divbyzero; loc_storage = pack->divzero_location_storage; field += 17; idx = 1; }
            else if (strncmp(field, "overflow.", 9) == 0) { detail = &pack->exception_flags.overflow; loc_storage = pack->overflow_location_storage; field += 9; idx = 2; }
            else if (strncmp(field, "underflow.", 10) == 0) { detail = &pack->exception_flags.underflow; loc_storage = pack->underflow_location_storage; field += 10; idx = 3; }
            else if (strncmp(field, "inexact.", 8) == 0) { detail = &pack->exception_flags.inexact; loc_storage = pack->inexact_location_storage; field += 8; idx = 4; }
            else { return HALA_ERR_INVALID_ARG; }
            if (strcmp(field, "trigger_count") == 0) {
                uint64_t parsed = 0; if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
                detail->trigger_count = parsed; detail_fields[idx] |= 0x01u;
            } else if (strcmp(field, "first_trigger_val") == 0 ||
                       strcmp(field, "first_trigger_value") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &detail->first_trigger_val)) return HALA_ERR_INVALID_ARG;
                detail_fields[idx] |= 0x02u;
            } else if (strcmp(field, "last_trigger_val") == 0 ||
                       strcmp(field, "last_trigger_value") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &detail->last_trigger_val)) return HALA_ERR_INVALID_ARG;
                detail_fields[idx] |= 0x04u;
            } else if (strcmp(field, "first_trigger_loc") == 0 ||
                       strcmp(field, "first_trigger_location") == 0) {
                if (strlen(value) >= HALA_FMT_FM_LOCATION_CAP) return HALA_ERR_INVALID_ARG;
                memcpy(loc_storage, value, strlen(value) + 1u);
                detail->first_trigger_loc = loc_storage; detail_fields[idx] |= 0x08u;
            } else if (strcmp(field, "first_trigger_ns") == 0) {
                uint64_t parsed = 0; if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
                detail->first_trigger_ns = parsed; detail_fields[idx] |= 0x10u;
            } else if (strcmp(field, "last_trigger_ns") == 0) {
                uint64_t parsed = 0; if (!s_parse_uint64_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
                detail->last_trigger_ns = parsed; detail_fields[idx] |= 0x20u;
            } else if (strncmp(field, "diagnostic_tags.", 16) == 0) {
                /* Rust bridge metadata; no native slot is needed here. */
            } else {
                return HALA_ERR_INVALID_ARG;
            }
        } else if (strcmp(key, "reference.archive.object_id") == 0) {
            if (strcmp(value, HALA_FMT_FM_REFERENCE_OBJECT_ID) != 0) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "reference.archive.asset_path") == 0) {
            if (value[0] == '\0') return HALA_ERR_INVALID_ARG;
        } else if (strncmp(key, "reference.archive.diagnostic_tags.", 34) == 0) {
            /* Rust bridge metadata; no native slot is needed here. */
        } else if (strcmp(key, "reference.archive.comparison.passed") == 0 ||
                   strcmp(key, "reference.archive.comparison.within_tolerance") == 0) {
            int32_t parsed = 0;
            if (!s_parse_bool01_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "reference.archive.comparison.interpretation") == 0) {
            if (value[0] == '\0') return HALA_ERR_INVALID_ARG;
        } else if (strcmp(key, "comparison.computed") == 0 ||
                   strcmp(key, "compare.computed") == 0 ||
                   strcmp(key, "reference.archive.comparison.computed") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->reference_compare.computed)) return HALA_ERR_INVALID_ARG;
            have_compare_computed = 1;
        } else if (strcmp(key, "comparison.reference") == 0 ||
                   strcmp(key, "compare.reference") == 0 ||
                   strcmp(key, "reference.archive.comparison.reference") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->reference_compare.reference)) return HALA_ERR_INVALID_ARG;
            have_compare_reference = 1;
        } else if (strcmp(key, "comparison.absolute_error") == 0 ||
                   strcmp(key, "compare.absolute_error") == 0 ||
                   strcmp(key, "reference.archive.comparison.absolute_error") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->reference_compare.absolute_error)) return HALA_ERR_INVALID_ARG;
            have_compare_abs = 1;
        } else if (strcmp(key, "comparison.relative_error") == 0 ||
                   strcmp(key, "compare.relative_error") == 0 ||
                   strcmp(key, "reference.archive.comparison.relative_error") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->reference_compare.relative_error)) return HALA_ERR_INVALID_ARG;
            have_compare_rel = 1;
        } else if (strcmp(key, "comparison.ulp_error") == 0 ||
                   strcmp(key, "compare.ulp_error") == 0 ||
                   strcmp(key, "reference.archive.comparison.ulp_error") == 0) {
            if (!s_parse_int64_span(value, value + strlen(value), &pack->reference_compare.ulp_error)) return HALA_ERR_INVALID_ARG;
            have_compare_ulp = 1;
        } else if (strcmp(key, "comparison.tolerance_abs") == 0 ||
                   strcmp(key, "compare.tolerance_abs") == 0 ||
                   strcmp(key, "reference.archive.comparison.tolerance_abs") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->reference_compare.tolerance_abs)) return HALA_ERR_INVALID_ARG;
            have_compare_tol_abs = 1;
        } else if (strcmp(key, "comparison.tolerance_rel") == 0 ||
                   strcmp(key, "compare.tolerance_rel") == 0 ||
                   strcmp(key, "reference.archive.comparison.tolerance_rel") == 0) {
            if (!s_parse_fp_double_span(value, value + strlen(value), &pack->reference_compare.tolerance_rel)) return HALA_ERR_INVALID_ARG;
            have_compare_tol_rel = 1;
        } else if (strcmp(key, "comparison.tolerance_ulp") == 0 ||
                   strcmp(key, "compare.tolerance_ulp") == 0 ||
                   strcmp(key, "reference.archive.comparison.tolerance_ulp") == 0) {
            if (!s_parse_int64_span(value, value + strlen(value), &pack->reference_compare.tolerance_ulp)) return HALA_ERR_INVALID_ARG;
            have_compare_tol_ulp = 1;
        } else if (strcmp(key, "comparison.within_abs_tol") == 0 ||
                   strcmp(key, "compare.within_abs_tol") == 0 ||
                   strcmp(key, "reference.archive.comparison.within_abs_tol") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->reference_compare.within_abs_tol = parsed; have_compare_abs_flag = 1;
        } else if (strcmp(key, "comparison.within_rel_tol") == 0 ||
                   strcmp(key, "compare.within_rel_tol") == 0 ||
                   strcmp(key, "reference.archive.comparison.within_rel_tol") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->reference_compare.within_rel_tol = parsed; have_compare_rel_flag = 1;
        } else if (strcmp(key, "comparison.within_ulp_tol") == 0 ||
                   strcmp(key, "compare.within_ulp_tol") == 0 ||
                   strcmp(key, "reference.archive.comparison.within_ulp_tol") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->reference_compare.within_ulp_tol = parsed; have_compare_ulp_flag = 1;
        } else if (strcmp(key, "comparison.both_nan") == 0 ||
                   strcmp(key, "compare.both_nan") == 0 ||
                   strcmp(key, "reference.archive.comparison.both_nan") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->reference_compare.both_nan = parsed; have_compare_nan = 1;
        } else if (strcmp(key, "comparison.both_inf") == 0 ||
                   strcmp(key, "compare.both_inf") == 0 ||
                   strcmp(key, "reference.archive.comparison.both_inf") == 0) {
            int32_t parsed = 0; if (!s_parse_int32_span(value, value + strlen(value), &parsed)) return HALA_ERR_INVALID_ARG;
            pack->reference_compare.both_inf = parsed; have_compare_inf = 1;
        } else {
            return HALA_ERR_INVALID_ARG;
        }
        cursor = line_end;
        s_skip_line_ending(&cursor);
    }
    if (!have_active_flags && archived_flag_count >= 0) {
        pack->exception_flags.active_flags = archived_flag_mask;
        have_active_flags = 1;
    }
    if (!have_pack_id || !have_schema || !have_version || !have_asset || !have_label ||
        !have_encoding || !have_unit || !have_timestamp || !have_precision_object_id ||
        !have_rounding_object_id || !have_precision_route || !have_rounding_route ||
        !have_exception_route || !have_compare_route || !have_precision_project_route ||
        !have_rounding_project_route || !have_exception_project_route || !have_reference_project_route ||
        !have_precision_name || !have_rounding_current || !have_rounding_previous ||
        !have_rounding_ts || !have_rounding_count || !have_rounding_thread_local || !have_active_flags ||
        !have_compare_computed || !have_compare_reference || !have_compare_abs || !have_compare_rel ||
        !have_compare_ulp || !have_compare_tol_abs || !have_compare_tol_rel || !have_compare_tol_ulp ||
        !have_compare_abs_flag || !have_compare_rel_flag || !have_compare_ulp_flag ||
        !have_compare_nan || !have_compare_inf) {
        return HALA_ERR_INVALID_ARG;
    }
    if (archived_flag_count >= 0) {
        uint8_t expected_seen = (archived_flag_count == 0)
                              ? 0u
                              : (uint8_t)((1u << archived_flag_count) - 1u);
        if (archived_flag_seen != expected_seen) {
            return HALA_ERR_INVALID_ARG;
        }
        if (pack->exception_flags.active_flags != archived_flag_mask) {
            return HALA_ERR_INVALID_ARG;
        }
    }
    if (!s_float_model_detail_fields_complete(&pack->exception_flags.invalid, detail_fields[0]) ||
        !s_float_model_detail_fields_complete(&pack->exception_flags.divbyzero, detail_fields[1]) ||
        !s_float_model_detail_fields_complete(&pack->exception_flags.overflow, detail_fields[2]) ||
        !s_float_model_detail_fields_complete(&pack->exception_flags.underflow, detail_fields[3]) ||
        !s_float_model_detail_fields_complete(&pack->exception_flags.inexact, detail_fields[4])) {
        return HALA_ERR_INVALID_ARG;
    }
    HALA_CHECK(s_bind_float_model_pack_storage(pack));
    if (strcmp(pack->pack_id, HALA_FMT_FM_PACK_ID) != 0 ||
        strcmp(pack->version_tag, HALA_FMT_FM_VERSION_TAG) != 0 ||
        strcmp(pack->asset_bundle, HALA_FMT_FM_ASSET_BUNDLE) != 0 ||
        strcmp(pack->encoding, HALA_FMT_FM_ENCODING) != 0 ||
        strcmp(pack->precision_route, HALA_FMT_FM_PRECISION_ROUTE) != 0 ||
        strcmp(pack->rounding_route, HALA_FMT_FM_ROUNDING_ROUTE) != 0 ||
        strcmp(pack->exception_route, HALA_FMT_FM_EXCEPTION_ROUTE) != 0 ||
        strcmp(pack->comparison_route, HALA_FMT_FM_COMPARISON_ROUTE) != 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!s_fp_round_mode_name(pack->rounding_snapshot.current_mode) ||
        !s_fp_round_mode_name(pack->rounding_snapshot.previous_mode) ||
        !s_fp_exception_mask_valid(pack->exception_flags.active_flags) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_abs_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_rel_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.within_ulp_tol) ||
        !s_fp_bool_flag_valid(pack->reference_compare.both_nan) ||
        !s_fp_bool_flag_valid(pack->reference_compare.both_inf)) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}
