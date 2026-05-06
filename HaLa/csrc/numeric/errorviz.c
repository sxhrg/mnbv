/**
 * errorviz.c - Error visualization data structures
 * Topic 22. Pure C11.
 */
#define HALA_BUILDING
#include "../include/hala_errorviz.h"
#include <string.h>
#include <stdint.h>

static double s_fabs(double x) {
    uint64_t b; memcpy(&b, &x, 8);
    b &= UINT64_C(0x7FFFFFFFFFFFFFFF);
    double r; memcpy(&r, &b, 8); return r;
}
static double s_sqrt(double x) {
    if (x <= 0.0) return 0.0;
    uint64_t bits; memcpy(&bits, &x, 8);
    bits = (bits >> 1) + UINT64_C(0x1FF8000000000000);
    double g; memcpy(&g, &bits, 8);
    for (int i = 0; i < 6; i++) g = 0.5 * (g + x / g);
    return g;
}

hala_status_t hala_ev_error_map_init(hala_ev_error_map_t* m, int32_t dim) {
    if (!m) return HALA_ERR_NULL_PTR;
    memset(m, 0, sizeof(*m));
    m->dim = dim;
    return HALA_OK;
}

hala_status_t hala_ev_error_map_record(hala_ev_error_map_t* m, double error) {
    if (!m) return HALA_ERR_NULL_PTR;
    if (m->count < HALA_EV_MAX_POINTS) {
        m->errors[m->count] = error;
        m->count++;
    }
    return HALA_OK;
}

hala_status_t hala_ev_convergence_init(hala_ev_convergence_t* c) {
    if (!c) return HALA_ERR_NULL_PTR;
    memset(c, 0, sizeof(*c));
    return HALA_OK;
}

hala_status_t hala_ev_convergence_record(hala_ev_convergence_t* c, uint32_t iter, double error) {
    if (!c) return HALA_ERR_NULL_PTR;
    if (c->count < HALA_EV_MAX_POINTS) {
        c->iterations[c->count] = iter;
        c->errors[c->count] = error;
        c->count++;
    }
    return HALA_OK;
}

hala_status_t hala_ev_summary(const double* errors, int32_t n, hala_ev_summary_t* out) {
    if (!errors || !out) return HALA_ERR_NULL_PTR;
    memset(out, 0, sizeof(*out));
    out->total_points = n;

    double max_e = 0.0, sum_e = 0.0;
    int32_t finite_count = 0;
    double sorted[4096];
    int32_t m = n < 4096 ? n : 4096;

    for (int32_t i = 0; i < n; i++) {
        uint64_t bits; memcpy(&bits, &errors[i], 8);
        if (((bits >> 52) & 0x7FF) == 0x7FF) {
            out->failed_points++;
            continue;
        }
        double e = s_fabs(errors[i]);
        if (e > max_e) max_e = e;
        sum_e += e;
        if (finite_count < m) sorted[finite_count] = e;
        finite_count++;
    }

    out->max_error = max_e;
    out->mean_error = (finite_count > 0) ? sum_e / finite_count : 0.0;
    out->failure_rate = (n > 0) ? (double)out->failed_points / n : 0.0;

    /* Simple insertion sort for median */
    int32_t sn = finite_count < m ? finite_count : m;
    for (int32_t i = 1; i < sn; i++) {
        double key = sorted[i];
        int32_t j = i - 1;
        while (j >= 0 && sorted[j] > key) { sorted[j + 1] = sorted[j]; j--; }
        sorted[j + 1] = key;
    }
    out->median_error = (sn > 0) ? sorted[sn / 2] : 0.0;

    return HALA_OK;
}
