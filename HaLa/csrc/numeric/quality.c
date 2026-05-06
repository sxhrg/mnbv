/**
 * quality.c - Quality baseline and regression testing
 * Topic 26. Pure C11.
 */
#define HALA_BUILDING
#include "../include/hala_quality.h"
#include <string.h>
#include <stdint.h>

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

static double s_fabs(double x) {
    uint64_t b = s_bits(x) & UINT64_C(0x7FFFFFFFFFFFFFFF);
    return s_make_special(b);
}

static double s_nan(void) {
    return s_make_special(UINT64_C(0x7FF8000000000000));
}

static int s_is_nan(double x) {
    uint64_t bits = s_bits(x);
    return ((bits & UINT64_C(0x7FF0000000000000)) == UINT64_C(0x7FF0000000000000))
        && ((bits & UINT64_C(0x000FFFFFFFFFFFFF)) != 0u);
}

static int64_t s_ulp_distance(double a, double b) {
    if (s_is_nan(a) || s_is_nan(b)) return INT64_MAX;
    uint64_t ba, bb;
    memcpy(&ba, &a, 8);
    memcpy(&bb, &b, 8);
    int64_t ia, ib;
    memcpy(&ia, &ba, 8);
    memcpy(&ib, &bb, 8);
    if (ia < 0) ia = (int64_t)0x8000000000000000LL - ia;
    if (ib < 0) ib = (int64_t)0x8000000000000000LL - ib;
    int64_t d = ia - ib;
    return d < 0 ? -d : d;
}

HALA_EXPORT hala_status_t hala_qb_run(const hala_qb_case_t* cases, int32_t n,
                                      hala_qb_compute_t compute,
                                      hala_qb_result_t* results,
                                      hala_qb_report_t* report) {
    if (!cases || !compute || !results || !report) return HALA_ERR_NULL_PTR;
    if (n < 0) return HALA_ERR_INVALID_ARG;
    memset(report, 0, sizeof(*report));
    report->total = n;

    int64_t total_ulp = 0;
    for (int32_t i = 0; i < n; i++) {
        double computed = compute(cases[i].name, cases[i].input);
        double abs_err;
        double rel_err;
        int64_t ulp = s_ulp_distance(computed, cases[i].expected);
        int32_t passed;

        if (s_is_nan(computed) || s_is_nan(cases[i].expected)) {
            abs_err = s_nan();
            rel_err = s_nan();
            passed = 0;
        } else {
            abs_err = s_fabs(computed - cases[i].expected);
            rel_err = (s_fabs(cases[i].expected) > 0.0)
                   ? abs_err / s_fabs(cases[i].expected) : abs_err;
            passed = (ulp <= cases[i].tolerance_ulp) ? 1 : 0;
        }

        results[i].name = cases[i].name;
        results[i].computed = computed;
        results[i].expected = cases[i].expected;
        results[i].abs_error = abs_err;
        results[i].rel_error = rel_err;
        results[i].ulp_error = ulp;
        results[i].passed = passed;

        if (passed) report->passed++;
        else report->failed++;

        if (ulp < INT64_MAX) total_ulp += ulp;
        if (ulp > report->worst_ulp && ulp < INT64_MAX)
            report->worst_ulp = ulp;
    }

    report->mean_ulp = (n > 0) ? (double)total_ulp / n : 0.0;
    return HALA_OK;
}

HALA_EXPORT int32_t hala_qb_regression_check(const hala_qb_report_t* baseline,
                                             const hala_qb_report_t* current) {
    if (!baseline || !current) return -1;
    int32_t issues = 0;
    if (current->failed > baseline->failed) issues++;
    if (current->worst_ulp > baseline->worst_ulp * 2) issues++;
    if (current->mean_ulp > baseline->mean_ulp * 1.5) issues++;
    return issues;
}
