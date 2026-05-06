/**
 * window.cpp - Window functions for signal processing
 */
#define HALA_BUILDING
#include "hala_signal.h"
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

hala_array_t* hala_window_hamming(int64_t n) {
    int64_t shape[] = { n };
    hala_array_t* w = hala_array_empty(1, shape, HALA_F64);
    if (!w) return NULL;
    double* d = (double*)w->data;
    for (int64_t i = 0; i < n; i++)
        d[i] = 0.54 - 0.46 * cos(2.0 * M_PI * i / (double)(n - 1));
    return w;
}

hala_array_t* hala_window_hanning(int64_t n) {
    int64_t shape[] = { n };
    hala_array_t* w = hala_array_empty(1, shape, HALA_F64);
    if (!w) return NULL;
    double* d = (double*)w->data;
    for (int64_t i = 0; i < n; i++)
        d[i] = 0.5 * (1.0 - cos(2.0 * M_PI * i / (double)(n - 1)));
    return w;
}

hala_array_t* hala_window_blackman(int64_t n) {
    int64_t shape[] = { n };
    hala_array_t* w = hala_array_empty(1, shape, HALA_F64);
    if (!w) return NULL;
    double* d = (double*)w->data;
    for (int64_t i = 0; i < n; i++) {
        double x = 2.0 * M_PI * i / (double)(n - 1);
        d[i] = 0.42 - 0.5 * cos(x) + 0.08 * cos(2.0 * x);
    }
    return w;
}

hala_array_t* hala_window_kaiser(int64_t n, double beta) {
    int64_t shape[] = { n };
    hala_array_t* w = hala_array_empty(1, shape, HALA_F64);
    if (!w) return NULL;
    double* d = (double*)w->data;

    /* I0 approximation (modified Bessel) */
    auto bessel_i0 = [](double x) -> double {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k <= 25; k++) {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1e-16 * sum) break;
        }
        return sum;
    };

    double denom = bessel_i0(beta);
    for (int64_t i = 0; i < n; i++) {
        double r = 2.0 * i / (double)(n - 1) - 1.0;
        d[i] = bessel_i0(beta * sqrt(1.0 - r * r)) / denom;
    }
    return w;
}

} /* extern "C" */
