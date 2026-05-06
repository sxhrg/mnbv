#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_anomaly.h"
#include "../include/hala_memory.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct s_scan_buffer {
    double* xs;
    double* ys;
    int32_t n;
    double spacing_hint;
    HalaAnomalyDetectorConfig cfg;
} s_scan_buffer_t;

static double s_abs(double x) {
    return fabs(x);
}

static double s_max3(double a, double b, double c) {
    double result = a;
    if (b > result) {
        result = b;
    }
    if (c > result) {
        result = c;
    }
    return result;
}

static double s_clamp01(double x) {
    if (x <= 0.0) {
        return 0.0;
    }
    if (x >= 1.0) {
        return 1.0;
    }
    return x;
}

static int s_same_sign(double a, double b) {
    return (a < 0.0 && b < 0.0) || (a > 0.0 && b > 0.0);
}

static int s_value_sign(double x) {
    if (x > 0.0) {
        return 1;
    }
    if (x < 0.0) {
        return -1;
    }
    return 0;
}

static HalaAnomalyDetectorConfig s_normalize_config(const HalaAnomalyDetectorConfig* cfg) {
    HalaAnomalyDetectorConfig out;

    if (cfg != NULL) {
        out = *cfg;
    } else {
        out = hala_anomaly_config_default();
    }

    if (out.n_samples < 5) {
        out.n_samples = 5;
    }
    if (!(out.threshold_inf > 0.0)) {
        out.threshold_inf = 1.0e6;
    }
    if (!(out.threshold_jump > 0.0)) {
        out.threshold_jump = 0.5;
    }
    if (!(out.oscillation_freq_thresh > 0.0)) {
        out.oscillation_freq_thresh = 0.6;
    }
    if (out.oscillation_freq_thresh > 1.0) {
        out.oscillation_freq_thresh = 1.0;
    }
    out.use_log_spacing = out.use_log_spacing ? 1 : 0;
    return out;
}

static double s_sample_position(const HalaAnomalyDetectorConfig* cfg,
                                double lo,
                                double hi,
                                int32_t index) {
    double t = 0.0;

    if (cfg->n_samples > 1) {
        t = (double)index / (double)(cfg->n_samples - 1);
    }

    if (cfg->use_log_spacing &&
        lo != 0.0 &&
        hi != 0.0 &&
        s_same_sign(lo, hi)) {
        double sign = lo < 0.0 ? -1.0 : 1.0;
        double abs_lo = s_abs(lo);
        double abs_hi = s_abs(hi);
        double log_lo;
        double log_hi;

        if (abs_lo > 0.0 && abs_hi > 0.0) {
            log_lo = log(abs_lo);
            log_hi = log(abs_hi);
            return sign * exp(log_lo + (log_hi - log_lo) * t);
        }
    }

    return lo + (hi - lo) * t;
}

static void s_release_scan_buffer(s_scan_buffer_t* scan) {
    if (scan == NULL) {
        return;
    }
    hala_free(scan->xs);
    hala_free(scan->ys);
    memset(scan, 0, sizeof(*scan));
}

static hala_status_t s_build_scan_buffer(HalaRealFn f,
                                         void* ctx,
                                         double lo,
                                         double hi,
                                         const HalaAnomalyDetectorConfig* cfg,
                                         s_scan_buffer_t* out) {
    int32_t i;

    if (f == NULL || out == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (!isfinite(lo) || !isfinite(hi) || hi <= lo) {
        return HALA_ERR_INVALID_ARG;
    }

    memset(out, 0, sizeof(*out));
    out->cfg = s_normalize_config(cfg);
    out->n = out->cfg.n_samples;
    out->xs = (double*)hala_alloc((size_t)out->n * sizeof(double));
    out->ys = (double*)hala_alloc((size_t)out->n * sizeof(double));
    if (out->xs == NULL || out->ys == NULL) {
        s_release_scan_buffer(out);
        return HALA_ERR_OUT_OF_MEMORY;
    }

    out->spacing_hint = (hi - lo) / (double)(out->n - 1);
    for (i = 0; i < out->n; ++i) {
        out->xs[i] = s_sample_position(&out->cfg, lo, hi, i);
        out->ys[i] = f(out->xs[i], ctx);
        if (i > 0) {
            double dx = s_abs(out->xs[i] - out->xs[i - 1]);
            if (dx > 0.0 && dx < out->spacing_hint) {
                out->spacing_hint = dx;
            }
        }
    }

    if (!(out->spacing_hint > 0.0)) {
        out->spacing_hint = hi - lo;
    }
    return HALA_OK;
}

static hala_status_t s_prepare_report(HalaAnomalyReport* out,
                                      double lo,
                                      double hi,
                                      int32_t n_samples,
                                      int append) {
    if (out == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (out->capacity == 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (out->records == NULL) {
        return HALA_ERR_NULL_PTR;
    }
    if (!append) {
        out->n_records = 0;
    }
    out->interval_lo = lo;
    out->interval_hi = hi;
    out->n_samples_used = n_samples;
    return HALA_OK;
}

static void s_write_record(HalaAnomalyRecord* dst,
                           double location,
                           HalaAnomalyType type,
                           double severity,
                           double left_limit,
                           double right_limit,
                           double jump_magnitude,
                           int32_t pole_order,
                           HalaAnomalyAction action,
                           const char* description) {
    dst->location = location;
    dst->type = type;
    dst->severity = s_clamp01(severity);
    dst->left_limit = left_limit;
    dst->right_limit = right_limit;
    dst->jump_magnitude = jump_magnitude;
    dst->pole_order = pole_order;
    dst->suggested_action = action;
    dst->description = description;
}

static void s_append_record(HalaAnomalyReport* report,
                            double spacing_hint,
                            double location,
                            HalaAnomalyType type,
                            double severity,
                            double left_limit,
                            double right_limit,
                            double jump_magnitude,
                            int32_t pole_order,
                            HalaAnomalyAction action,
                            const char* description) {
    size_t i;

    for (i = 0; i < report->n_records; ++i) {
        HalaAnomalyRecord* current = &report->records[i];
        if (current->type == type &&
            s_abs(current->location - location) <= spacing_hint * 1.25) {
            if (severity > current->severity) {
                s_write_record(current,
                               location,
                               type,
                               severity,
                               left_limit,
                               right_limit,
                               jump_magnitude,
                               pole_order,
                               action,
                               description);
            }
            return;
        }
    }

    if (report->n_records >= report->capacity) {
        return;
    }

    s_write_record(&report->records[report->n_records],
                   location,
                   type,
                   severity,
                   left_limit,
                   right_limit,
                   jump_magnitude,
                   pole_order,
                   action,
                   description);
    report->n_records += 1;
}

static HalaAnomalyType s_classify_from_values(double center,
                                              double left,
                                              double right,
                                              double left_half,
                                              double right_half,
                                              double eps) {
    double huge = 1.0 / (eps + 1.0e-12);
    double scale = s_max3(s_abs(left), s_abs(right), 1.0);
    double same_limit_tol = scale * 1.0e-3 + eps * 10.0;
    int signs[4];
    int sign_flips = 0;
    int i;

    if ((!isfinite(center) || s_abs(center) >= huge) &&
        (( !isfinite(left) || s_abs(left) >= huge) ||
         ( !isfinite(right) || s_abs(right) >= huge))) {
        return HALA_ANOMALY_POLE;
    }

    if (isfinite(left) &&
        isfinite(right) &&
        s_abs(left - right) <= same_limit_tol &&
        !isfinite(center)) {
        return HALA_ANOMALY_REMOVABLE_SING;
    }

    if (isfinite(left) &&
        isfinite(right) &&
        isfinite(center) &&
        s_abs(left - right) <= same_limit_tol &&
        s_abs(center - 0.5 * (left + right)) > scale * 0.25) {
        return HALA_ANOMALY_REMOVABLE_SING;
    }

    if (isfinite(left) &&
        isfinite(right) &&
        s_abs(left - right) > scale * 0.5) {
        return HALA_ANOMALY_DISCONTINUITY;
    }

    signs[0] = isfinite(left) ? s_value_sign(left) : 0;
    signs[1] = isfinite(left_half) ? s_value_sign(left_half) : 0;
    signs[2] = isfinite(right_half) ? s_value_sign(right_half) : 0;
    signs[3] = isfinite(right) ? s_value_sign(right) : 0;

    for (i = 1; i < 4; ++i) {
        if (signs[i - 1] != 0 &&
            signs[i] != 0 &&
            signs[i - 1] != signs[i]) {
            sign_flips += 1;
        }
    }

    if (sign_flips >= 2 &&
        isfinite(left) &&
        isfinite(right) &&
        isfinite(left_half) &&
        isfinite(right_half)) {
        return HALA_ANOMALY_OSCILLATION;
    }

    if (!isfinite(center) || !isfinite(left_half) || !isfinite(right_half)) {
        return HALA_ANOMALY_ESSENTIAL_SING;
    }

    return HALA_ANOMALY_NONE;
}

static hala_status_t s_detect_poles_scan(const s_scan_buffer_t* scan,
                                         HalaRealFn f,
                                         void* ctx,
                                         HalaAnomalyReport* out,
                                         int append) {
    int32_t i;
    hala_status_t status;

    status = s_prepare_report(out, scan->xs[0], scan->xs[scan->n - 1], scan->n, append);
    if (status != HALA_OK) {
        return status;
    }

    for (i = 1; i < scan->n - 1; ++i) {
        double left = scan->ys[i - 1];
        double center = scan->ys[i];
        double right = scan->ys[i + 1];
        double max_mag = s_max3(s_abs(left), s_abs(center), s_abs(right));
        int center_high = !isfinite(center) || s_abs(center) >= scan->cfg.threshold_inf;
        int edge_high = (!isfinite(left) || s_abs(left) >= scan->cfg.threshold_inf) &&
                        (!isfinite(right) || s_abs(right) >= scan->cfg.threshold_inf);
        HalaAnomalyType type;
        double eps;

        if (!center_high && !edge_high) {
            continue;
        }

        eps = scan->spacing_hint * 0.5;
        type = hala_classify_singularity(f, ctx, scan->xs[i], eps);
        if (type != HALA_ANOMALY_POLE) {
            continue;
        }

        s_append_record(out,
                        scan->spacing_hint,
                        scan->xs[i],
                        HALA_ANOMALY_POLE,
                        s_clamp01(max_mag / scan->cfg.threshold_inf),
                        left,
                        right,
                        isfinite(left) && isfinite(right) ? s_abs(right - left) : max_mag,
                        1,
                        (isfinite(left) && isfinite(right) && !s_same_sign(left, right))
                            ? HALA_ACTION_CAUCHY_PV
                            : HALA_ACTION_SUBDIVIDE,
                        "pole_candidate");
    }

    return HALA_OK;
}

static hala_status_t s_detect_discontinuity_scan(const s_scan_buffer_t* scan,
                                                 HalaRealFn f,
                                                 void* ctx,
                                                 HalaAnomalyReport* out,
                                                 int append) {
    int32_t i;
    hala_status_t status;

    status = s_prepare_report(out, scan->xs[0], scan->xs[scan->n - 1], scan->n, append);
    if (status != HALA_OK) {
        return status;
    }

    for (i = 1; i < scan->n; ++i) {
        double left = scan->ys[i - 1];
        double right = scan->ys[i];
        double jump;
        double midpoint;
        double eps;
        HalaAnomalyType type;

        if (!isfinite(left) || !isfinite(right)) {
            continue;
        }
        if (s_abs(left) >= scan->cfg.threshold_inf || s_abs(right) >= scan->cfg.threshold_inf) {
            continue;
        }

        jump = s_abs(right - left);
        if (jump <= scan->cfg.threshold_jump) {
            continue;
        }

        midpoint = 0.5 * (scan->xs[i - 1] + scan->xs[i]);
        eps = s_abs(scan->xs[i] - scan->xs[i - 1]) * 0.25;
        type = hala_classify_singularity(f, ctx, midpoint, eps);
        if (type == HALA_ANOMALY_POLE || type == HALA_ANOMALY_REMOVABLE_SING) {
            continue;
        }

        s_append_record(out,
                        scan->spacing_hint,
                        midpoint,
                        HALA_ANOMALY_DISCONTINUITY,
                        s_clamp01(jump / scan->cfg.threshold_jump),
                        left,
                        right,
                        jump,
                        0,
                        HALA_ACTION_SUBDIVIDE,
                        "discontinuity_candidate");
    }

    return HALA_OK;
}

static hala_status_t s_detect_removable_scan(const s_scan_buffer_t* scan,
                                             HalaAnomalyReport* out,
                                             int append) {
    int32_t i;
    hala_status_t status;

    status = s_prepare_report(out, scan->xs[0], scan->xs[scan->n - 1], scan->n, append);
    if (status != HALA_OK) {
        return status;
    }

    for (i = 1; i < scan->n - 1; ++i) {
        double left = scan->ys[i - 1];
        double center = scan->ys[i];
        double right = scan->ys[i + 1];
        double scale;
        double diff;

        if (isfinite(center) || !isfinite(left) || !isfinite(right)) {
            continue;
        }

        scale = s_max3(s_abs(left), s_abs(right), 1.0);
        diff = s_abs(left - right);
        if (diff > scale * 1.0e-3 + scan->spacing_hint * 10.0) {
            continue;
        }

        s_append_record(out,
                        scan->spacing_hint,
                        scan->xs[i],
                        HALA_ANOMALY_REMOVABLE_SING,
                        s_clamp01(1.0 - diff / scale),
                        left,
                        right,
                        diff,
                        0,
                        HALA_ACTION_REGULARIZE,
                        "removable_singularity_candidate");
    }

    return HALA_OK;
}

static hala_status_t s_detect_oscillation_scan(const s_scan_buffer_t* scan,
                                               HalaAnomalyReport* out,
                                               int append) {
    const int32_t window_radius = 3;
    int32_t i;
    hala_status_t status;

    status = s_prepare_report(out, scan->xs[0], scan->xs[scan->n - 1], scan->n, append);
    if (status != HALA_OK) {
        return status;
    }

    for (i = window_radius; i < scan->n - window_radius; ++i) {
        int32_t j;
        int transitions = 0;
        int sign_flips = 0;
        int prev_sign = 0;
        double min_value = 0.0;
        double max_value = 0.0;
        double first_value = 0.0;
        double last_value = 0.0;
        int have_first = 0;
        double density;

        for (j = i - window_radius; j <= i + window_radius; ++j) {
            double value = scan->ys[j];
            int sign;

            if (!isfinite(value) || s_abs(value) >= scan->cfg.threshold_inf) {
                transitions = 0;
                sign_flips = 0;
                have_first = 0;
                break;
            }

            if (!have_first) {
                min_value = value;
                max_value = value;
                first_value = value;
                have_first = 1;
            } else {
                if (value < min_value) {
                    min_value = value;
                }
                if (value > max_value) {
                    max_value = value;
                }
            }
            last_value = value;

            sign = s_value_sign(value);
            if (sign == 0) {
                continue;
            }
            if (prev_sign != 0) {
                transitions += 1;
                if (sign != prev_sign) {
                    sign_flips += 1;
                }
            }
            prev_sign = sign;
        }

        if (!have_first || transitions < 3) {
            continue;
        }

        density = (double)sign_flips / (double)transitions;
        if (density < scan->cfg.oscillation_freq_thresh) {
            continue;
        }

        s_append_record(out,
                        scan->spacing_hint,
                        scan->xs[i],
                        HALA_ANOMALY_OSCILLATION,
                        density,
                        first_value,
                        last_value,
                        max_value - min_value,
                        0,
                        HALA_ACTION_SUBDIVIDE,
                        "oscillation_candidate");
    }

    return HALA_OK;
}

HALA_EXPORT HalaAnomalyDetectorConfig hala_anomaly_config_default(void) {
    HalaAnomalyDetectorConfig cfg;
    cfg.n_samples = 257;
    cfg.threshold_inf = 1.0e6;
    cfg.threshold_jump = 0.5;
    cfg.oscillation_freq_thresh = 0.6;
    cfg.use_log_spacing = 0;
    return cfg;
}

HALA_EXPORT HalaAnomalyReport* hala_anomaly_report_new(size_t capacity) {
    HalaAnomalyReport* report;

    if (capacity == 0) {
        return NULL;
    }

    report = (HalaAnomalyReport*)hala_calloc(1, sizeof(*report));
    if (report == NULL) {
        return NULL;
    }

    report->records = (HalaAnomalyRecord*)hala_calloc(capacity, sizeof(*report->records));
    if (report->records == NULL) {
        hala_free(report);
        return NULL;
    }

    report->capacity = capacity;
    return report;
}

HALA_EXPORT void hala_anomaly_report_free(HalaAnomalyReport* report) {
    if (report == NULL) {
        return;
    }
    hala_free(report->records);
    hala_free(report);
}

HALA_EXPORT hala_status_t hala_detect_poles(HalaRealFn f,
                                            void* ctx,
                                            double lo,
                                            double hi,
                                            const HalaAnomalyDetectorConfig* cfg,
                                            HalaAnomalyReport* out) {
    hala_status_t status;
    s_scan_buffer_t scan;

    status = s_build_scan_buffer(f, ctx, lo, hi, cfg, &scan);
    if (status != HALA_OK) {
        return status;
    }

    status = s_detect_poles_scan(&scan, f, ctx, out, 0);
    s_release_scan_buffer(&scan);
    return status;
}

HALA_EXPORT hala_status_t hala_detect_discontinuity(HalaRealFn f,
                                                    void* ctx,
                                                    double lo,
                                                    double hi,
                                                    const HalaAnomalyDetectorConfig* cfg,
                                                    HalaAnomalyReport* out) {
    hala_status_t status;
    s_scan_buffer_t scan;

    status = s_build_scan_buffer(f, ctx, lo, hi, cfg, &scan);
    if (status != HALA_OK) {
        return status;
    }

    status = s_detect_discontinuity_scan(&scan, f, ctx, out, 0);
    s_release_scan_buffer(&scan);
    return status;
}

HALA_EXPORT HalaAnomalyType hala_classify_singularity(HalaRealFn f,
                                                      void* ctx,
                                                      double x0,
                                                      double epsilon) {
    double eps;
    double center;
    double left;
    double right;
    double left_half;
    double right_half;

    if (f == NULL || !isfinite(x0) || !isfinite(epsilon) || epsilon <= 0.0) {
        return HALA_ANOMALY_NONE;
    }

    eps = epsilon;
    center = f(x0, ctx);
    left = f(x0 - eps, ctx);
    right = f(x0 + eps, ctx);
    left_half = f(x0 - 0.5 * eps, ctx);
    right_half = f(x0 + 0.5 * eps, ctx);

    return s_classify_from_values(center, left, right, left_half, right_half, eps);
}

HALA_EXPORT hala_status_t hala_detect_all(HalaRealFn f,
                                          void* ctx,
                                          double lo,
                                          double hi,
                                          const HalaAnomalyDetectorConfig* cfg,
                                          HalaAnomalyReport* out) {
    hala_status_t status;
    s_scan_buffer_t scan;

    status = s_build_scan_buffer(f, ctx, lo, hi, cfg, &scan);
    if (status != HALA_OK) {
        return status;
    }

    status = s_detect_poles_scan(&scan, f, ctx, out, 0);
    if (status == HALA_OK) {
        status = s_detect_removable_scan(&scan, out, 1);
    }
    if (status == HALA_OK) {
        status = s_detect_discontinuity_scan(&scan, f, ctx, out, 1);
    }
    if (status == HALA_OK) {
        status = s_detect_oscillation_scan(&scan, out, 1);
    }

    s_release_scan_buffer(&scan);
    return status;
}

HALA_EXPORT const char* hala_anomaly_action_hint(HalaAnomalyAction action) {
    switch (action) {
        case HALA_ACTION_IGNORE:
            return "ignore_candidate";
        case HALA_ACTION_SUBDIVIDE:
            return "subdivide_interval";
        case HALA_ACTION_CAUCHY_PV:
            return "use_cauchy_principal_value";
        case HALA_ACTION_REGULARIZE:
            return "regularize_expression";
        case HALA_ACTION_WARN_USER:
            return "warn_user_and_collect_more_evidence";
        default:
            return "unknown_action";
    }
}
