/**
 * window_functions.cpp - Complete window function system for HaLa
 *
 * Implements all standard window functions with hala_window_config_t
 * object model integration. Supports symmetric and periodic modes,
 * and computes coherent_gain, noise_bandwidth, scalloping_loss metrics.
 */

#define HALA_BUILDING
#include "../include/hala_signal.h"
#include <cmath>
#include <cstring>
#include <cstdio>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Internal helpers
 * ═══════════════════════════════════════════════════════════════════ */

/** Modified Bessel function of the first kind, order 0 — 25-term series. */
static double bessel_i0(double x) {
    double sum  = 1.0;
    double term = 1.0;
    double half = x * 0.5;
    for (int k = 1; k <= 25; k++) {
        double r = half / (double)k;
        term *= r * r;
        sum  += term;
        if (term < 1e-16 * sum) break;
    }
    return sum;
}

/**
 * Effective denominator for window formulas.
 * symmetric=true  → denom = N-1  (standard symmetric definition)
 * symmetric=false → denom = N    (periodic, for FFT use)
 */
static inline double win_denom(int64_t N, bool symmetric) {
    return symmetric ? (double)(N - 1) : (double)N;
}

/* ═══════════════════════════════════════════════════════════════════
 * Per-type sample generators
 * ═══════════════════════════════════════════════════════════════════ */

static void gen_rectangular(double* w, int64_t N, double /*param*/, bool /*sym*/) {
    for (int64_t i = 0; i < N; i++) w[i] = 1.0;
}

static void gen_hamming(double* w, int64_t N, double /*param*/, bool sym) {
    double D = win_denom(N, sym);
    for (int64_t i = 0; i < N; i++)
        w[i] = 0.54 - 0.46 * cos(2.0 * M_PI * i / D);
}

static void gen_hanning(double* w, int64_t N, double /*param*/, bool sym) {
    double D = win_denom(N, sym);
    for (int64_t i = 0; i < N; i++)
        w[i] = 0.5 * (1.0 - cos(2.0 * M_PI * i / D));
}

static void gen_blackman(double* w, int64_t N, double /*param*/, bool sym) {
    double D = win_denom(N, sym);
    for (int64_t i = 0; i < N; i++) {
        double x = 2.0 * M_PI * i / D;
        w[i] = 0.42 - 0.5 * cos(x) + 0.08 * cos(2.0 * x);
    }
}

static void gen_blackman_harris(double* w, int64_t N, double /*param*/, bool sym) {
    double D = win_denom(N, sym);
    for (int64_t i = 0; i < N; i++) {
        double x = 2.0 * M_PI * i / D;
        w[i] =  0.35875
               - 0.48829 * cos(x)
               + 0.14128 * cos(2.0 * x)
               - 0.01168 * cos(3.0 * x);
    }
}

static void gen_kaiser(double* w, int64_t N, double beta, bool sym) {
    double D    = win_denom(N, sym);
    double denom = bessel_i0(beta);
    for (int64_t i = 0; i < N; i++) {
        double r = 2.0 * i / D - 1.0;
        double v = 1.0 - r * r;
        w[i] = (v < 0.0) ? 0.0 : bessel_i0(beta * sqrt(v)) / denom;
    }
}

static void gen_gaussian(double* w, int64_t N, double sigma, bool sym) {
    /* sigma is the fractional half-width; default 0.4 if param==0 */
    if (sigma <= 0.0) sigma = 0.4;
    double D    = win_denom(N, sym);
    double half = D * 0.5;
    for (int64_t i = 0; i < N; i++) {
        double x = (i - half) / (sigma * half);
        w[i] = exp(-0.5 * x * x);
    }
}

static void gen_tukey(double* w, int64_t N, double alpha, bool sym) {
    /* alpha: fraction of window inside the cosine taper (0=rect, 1=hann) */
    if (alpha <= 0.0) { gen_rectangular(w, N, 0.0, sym); return; }
    if (alpha >= 1.0) { gen_hanning(w, N, 0.0, sym);     return; }
    double D = win_denom(N, sym);
    double width = alpha * D * 0.5;
    for (int64_t i = 0; i < N; i++) {
        double x = (double)i;
        if (x < width) {
            w[i] = 0.5 * (1.0 - cos(M_PI * x / width));
        } else if (x <= D - width) {
            w[i] = 1.0;
        } else {
            w[i] = 0.5 * (1.0 - cos(M_PI * (D - x) / width));
        }
    }
}

static void gen_flattop(double* w, int64_t N, double /*param*/, bool sym) {
    double D = win_denom(N, sym);
    for (int64_t i = 0; i < N; i++) {
        double x = 2.0 * M_PI * i / D;
        w[i] =  0.21557895
               - 0.41663158 * cos(x)
               + 0.277263158 * cos(2.0 * x)
               - 0.083578947 * cos(3.0 * x)
               + 0.006947368 * cos(4.0 * x);
    }
}

static void gen_nuttall(double* w, int64_t N, double /*param*/, bool sym) {
    double D = win_denom(N, sym);
    for (int64_t i = 0; i < N; i++) {
        double x = 2.0 * M_PI * i / D;
        w[i] =  0.3635819
               - 0.4891775 * cos(x)
               + 0.1365995 * cos(2.0 * x)
               - 0.0106411 * cos(3.0 * x);
    }
}

static void gen_bartlett(double* w, int64_t N, double /*param*/, bool sym) {
    double D = win_denom(N, sym);
    for (int64_t i = 0; i < N; i++) {
        double x = 2.0 * i / D - 1.0;
        w[i] = 1.0 - fabs(x);
    }
}

static void gen_parzen(double* w, int64_t N, double /*param*/, bool /*sym*/) {
    /* Piecewise cubic B-spline window */
    double half = (N - 1) * 0.5;
    for (int64_t i = 0; i < N; i++) {
        double n = fabs((double)i - half);
        double u = n / half;          /* normalised [0,1] */
        if (u <= 0.5) {
            w[i] = 1.0 - 6.0 * u * u * (1.0 - u);
        } else {
            double v = 1.0 - u;
            w[i] = 2.0 * v * v * v;
        }
    }
}

static void gen_bohman(double* w, int64_t N, double /*param*/, bool /*sym*/) {
    double half = (N - 1) * 0.5;
    for (int64_t i = 0; i < N; i++) {
        double x = fabs((double)i - half) / half;   /* |x| in [0,1] */
        if (x >= 1.0) { w[i] = 0.0; continue; }
        w[i] = (1.0 - x) * cos(M_PI * x) + sin(M_PI * x) / M_PI;
    }
}

/**
 * DPSS (Slepian) — simplified via Kaiser approximation.
 * param = time-half-bandwidth product NW (default 4.0).
 * β = π * NW * 2 / N  (Kaiser shape parameter mapping).
 */
static void gen_dpss(double* w, int64_t N, double nw, bool sym) {
    if (nw <= 0.0) nw = 4.0;
    double beta = M_PI * nw;
    gen_kaiser(w, N, beta, sym);
}

/* ═══════════════════════════════════════════════════════════════════
 * Public API
 * ═══════════════════════════════════════════════════════════════════ */

extern "C" {

/* ── hala_window_type_name ──────────────────────────────────────── */

HALA_EXPORT const char* hala_window_type_name(hala_window_type_t type) {
    switch (type) {
        case HALA_WIN_RECTANGULAR:    return "rectangular";
        case HALA_WIN_HAMMING:        return "hamming";
        case HALA_WIN_HANNING:        return "hanning";
        case HALA_WIN_BLACKMAN:       return "blackman";
        case HALA_WIN_BLACKMAN_HARRIS:return "blackman-harris";
        case HALA_WIN_KAISER:         return "kaiser";
        case HALA_WIN_GAUSSIAN:       return "gaussian";
        case HALA_WIN_TUKEY:          return "tukey";
        case HALA_WIN_FLATTOP:        return "flattop";
        case HALA_WIN_NUTTALL:        return "nuttall";
        case HALA_WIN_BARTLETT:       return "bartlett";
        case HALA_WIN_PARZEN:         return "parzen";
        case HALA_WIN_BOHMAN:         return "bohman";
        case HALA_WIN_DPSS:           return "dpss";
        case HALA_WIN_CUSTOM:         return "custom";
        default:                      return "unknown";
    }
}

/* ── hala_window_config_create ──────────────────────────────────── */

HALA_EXPORT hala_window_config_t hala_window_config_create(
        hala_window_type_t type,
        int64_t            length,
        double             param,
        bool               symmetric)
{
    hala_window_config_t cfg;
    cfg.type              = type;
    cfg.length            = length;
    cfg.param             = param;
    cfg.symmetric         = symmetric;
    cfg.coherent_gain     = 0.0;
    cfg.noise_bandwidth   = 0.0;
    cfg.scalloping_loss_db = 0.0;

    /* Build a descriptive name string */
    const char* base = hala_window_type_name(type);
    if (param != 0.0 && (type == HALA_WIN_KAISER   ||
                         type == HALA_WIN_GAUSSIAN  ||
                         type == HALA_WIN_TUKEY     ||
                         type == HALA_WIN_DPSS))
    {
        snprintf(cfg.name, sizeof(cfg.name), "%s(%.4g)", base, param);
    } else {
        snprintf(cfg.name, sizeof(cfg.name), "%s", base);
    }

    return cfg;
}

/* ── hala_window_generate ───────────────────────────────────────── */

HALA_EXPORT hala_array_t* hala_window_generate(const hala_window_config_t* config) {
    if (!config || config->length <= 0) return NULL;

    int64_t N = config->length;
    int64_t shape[] = { N };
    hala_array_t* arr = hala_array_empty(1, shape, HALA_F64);
    if (!arr) return NULL;

    double* w   = (double*)arr->data;
    double  p   = config->param;
    bool    sym = config->symmetric;

    switch (config->type) {
        case HALA_WIN_RECTANGULAR:     gen_rectangular(w, N, p, sym);     break;
        case HALA_WIN_HAMMING:         gen_hamming(w, N, p, sym);         break;
        case HALA_WIN_HANNING:         gen_hanning(w, N, p, sym);         break;
        case HALA_WIN_BLACKMAN:        gen_blackman(w, N, p, sym);        break;
        case HALA_WIN_BLACKMAN_HARRIS: gen_blackman_harris(w, N, p, sym); break;
        case HALA_WIN_KAISER:          gen_kaiser(w, N, p, sym);          break;
        case HALA_WIN_GAUSSIAN:        gen_gaussian(w, N, p, sym);        break;
        case HALA_WIN_TUKEY:           gen_tukey(w, N, p, sym);           break;
        case HALA_WIN_FLATTOP:         gen_flattop(w, N, p, sym);         break;
        case HALA_WIN_NUTTALL:         gen_nuttall(w, N, p, sym);         break;
        case HALA_WIN_BARTLETT:        gen_bartlett(w, N, p, sym);        break;
        case HALA_WIN_PARZEN:          gen_parzen(w, N, p, sym);          break;
        case HALA_WIN_BOHMAN:          gen_bohman(w, N, p, sym);          break;
        case HALA_WIN_DPSS:            gen_dpss(w, N, p, sym);            break;
        case HALA_WIN_CUSTOM:
            /* Custom: caller fills data after generation; default to rect */
            gen_rectangular(w, N, p, sym);
            break;
        default:
            gen_rectangular(w, N, p, sym);
            break;
    }

    return arr;
}

/* ── hala_window_config_compute_metrics ─────────────────────────── */

HALA_EXPORT void hala_window_config_compute_metrics(hala_window_config_t* config) {
    if (!config || config->length <= 0) return;

    hala_array_t* arr = hala_window_generate(config);
    if (!arr) return;

    int64_t N  = config->length;
    double* w  = (double*)arr->data;

    /* coherent_gain = mean(w) = sum(w) / N */
    double sum_w  = 0.0;
    double sum_w2 = 0.0;
    for (int64_t i = 0; i < N; i++) {
        sum_w  += w[i];
        sum_w2 += w[i] * w[i];
    }
    config->coherent_gain = sum_w / (double)N;

    /* noise_bandwidth = N * sum(w²) / sum(w)² */
    if (sum_w != 0.0)
        config->noise_bandwidth = (double)N * sum_w2 / (sum_w * sum_w);
    else
        config->noise_bandwidth = 0.0;

    /*
     * scalloping_loss_db = 20*log10(|sum(w * exp(j*π/N * n))| / sum(w))
     *
     * This measures the worst-case amplitude loss when a sinusoid falls
     * exactly halfway between two FFT bins (frequency offset = 0.5 bins).
     */
    double re = 0.0, im = 0.0;
    for (int64_t i = 0; i < N; i++) {
        double phase = M_PI * (double)i / (double)N;
        re += w[i] * cos(phase);
        im += w[i] * sin(phase);
    }
    double mag = sqrt(re * re + im * im);
    if (sum_w > 0.0 && mag > 0.0)
        config->scalloping_loss_db = 20.0 * log10(mag / sum_w);
    else
        config->scalloping_loss_db = 0.0;

    hala_array_decref(arr);
}

} /* extern "C" */
