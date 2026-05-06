/**
 * hala_quality.h - Numeric regression baseline and quality evidence
 *
 * Frozen objects: baseline case table, per-case evidence row,
 * aggregate regression report.
 */
#pragma once
#ifndef HALA_QUALITY_H
#define HALA_QUALITY_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char* name;
    double      input;
    double      expected;
    int64_t     tolerance_ulp;
} hala_qb_case_t;

typedef struct {
    const char* name;
    double      computed;
    double      expected;
    double      abs_error;
    double      rel_error;
    int64_t     ulp_error;
    int32_t     passed;
} hala_qb_result_t;

typedef struct {
    int32_t total;
    int32_t passed;
    int32_t failed;
    int64_t worst_ulp;
    double  mean_ulp;
} hala_qb_report_t;

typedef double (*hala_qb_compute_t)(const char* case_name, double input);

HALA_EXPORT hala_status_t hala_qb_run(const hala_qb_case_t* cases, int32_t n,
                                      hala_qb_compute_t compute,
                                      hala_qb_result_t* results,
                                      hala_qb_report_t* report);
HALA_EXPORT int32_t hala_qb_regression_check(const hala_qb_report_t* baseline,
                                             const hala_qb_report_t* current);

#ifdef __cplusplus
}
#endif

#endif /* HALA_QUALITY_H */
