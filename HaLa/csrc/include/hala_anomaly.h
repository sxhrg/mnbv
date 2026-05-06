/**
 * hala_anomaly.h - Anomaly point and singular-behavior detection
 *
 * Topic 19: Abnormal Points and Singular Behavior Detection
 * Frozen objects: anomaly candidate set, singularity classification card,
 * trigger evidence bundle, recovery recommendation record.
 */
#pragma once
#ifndef HALA_ANOMALY_H
#define HALA_ANOMALY_H

#include "hala_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum HalaAnomalyType {
    HALA_ANOMALY_NONE = 0,
    HALA_ANOMALY_POLE = 1,
    HALA_ANOMALY_BRANCH_POINT = 2,
    HALA_ANOMALY_ESSENTIAL_SING = 3,
    HALA_ANOMALY_DISCONTINUITY = 4,
    HALA_ANOMALY_OSCILLATION = 5,
    HALA_ANOMALY_REMOVABLE_SING = 6
} HalaAnomalyType;

typedef enum HalaAnomalyAction {
    HALA_ACTION_IGNORE = 0,
    HALA_ACTION_SUBDIVIDE = 1,
    HALA_ACTION_CAUCHY_PV = 2,
    HALA_ACTION_REGULARIZE = 3,
    HALA_ACTION_WARN_USER = 4
} HalaAnomalyAction;

typedef struct HalaAnomalyRecord {
    double             location;
    HalaAnomalyType    type;
    double             severity;
    double             left_limit;
    double             right_limit;
    double             jump_magnitude;
    int32_t            pole_order;
    HalaAnomalyAction  suggested_action;
    const char*        description;
} HalaAnomalyRecord;

typedef struct HalaAnomalyDetectorConfig {
    int32_t n_samples;
    double  threshold_inf;
    double  threshold_jump;
    double  oscillation_freq_thresh;
    int32_t use_log_spacing;
} HalaAnomalyDetectorConfig;

typedef struct HalaAnomalyReport {
    HalaAnomalyRecord* records;
    size_t             n_records;
    size_t             capacity;
    double             interval_lo;
    double             interval_hi;
    int32_t            n_samples_used;
} HalaAnomalyReport;

typedef double (*HalaRealFn)(double x, void* ctx);

HALA_EXPORT HalaAnomalyDetectorConfig hala_anomaly_config_default(void);
HALA_EXPORT HalaAnomalyReport* hala_anomaly_report_new(size_t capacity);
HALA_EXPORT void hala_anomaly_report_free(HalaAnomalyReport* report);

HALA_EXPORT hala_status_t hala_detect_poles(HalaRealFn f,
                                            void* ctx,
                                            double lo,
                                            double hi,
                                            const HalaAnomalyDetectorConfig* cfg,
                                            HalaAnomalyReport* out);

HALA_EXPORT hala_status_t hala_detect_discontinuity(HalaRealFn f,
                                                    void* ctx,
                                                    double lo,
                                                    double hi,
                                                    const HalaAnomalyDetectorConfig* cfg,
                                                    HalaAnomalyReport* out);

HALA_EXPORT HalaAnomalyType hala_classify_singularity(HalaRealFn f,
                                                      void* ctx,
                                                      double x0,
                                                      double epsilon);

HALA_EXPORT hala_status_t hala_detect_all(HalaRealFn f,
                                          void* ctx,
                                          double lo,
                                          double hi,
                                          const HalaAnomalyDetectorConfig* cfg,
                                          HalaAnomalyReport* out);

HALA_EXPORT const char* hala_anomaly_action_hint(HalaAnomalyAction action);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ANOMALY_H */
