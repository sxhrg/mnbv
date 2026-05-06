/**
 * filter_design.cpp - IIR/FIR filter design
 */
#define HALA_BUILDING
#include "hala_signal.h"
#include "hala_cpp_allocator.h"
#include <cmath>
#include <vector>
#include <complex>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

using hala_double_vector = std::vector<double, hala_cpp_allocator<double>>;
using hala_complex_vector = std::vector<std::complex<double>, hala_cpp_allocator<std::complex<double>>>;

/*
 * Butterworth filter design (analog prototype -> digital via bilinear transform)
 * Simplified: returns b,a coefficients for lowpass only (other types via frequency transform)
 */
hala_iir_filter_t hala_butter(int32_t order, double cutoff, hala_filter_type_t type, double fs) {
    hala_iir_filter_t filt = {};
    if (order <= 0 || cutoff <= 0 || fs <= 0) return filt;
    filt.order = order;

    /* Normalized frequency */
    double wn = 2.0 * cutoff / fs;
    if (wn >= 1.0) wn = 0.99;

    /* Pre-warp */
    double wa = tan(M_PI * wn / 2.0);

    /* Analog Butterworth poles */
    int32_t n = order;
    hala_complex_vector poles((size_t)n);
    for (int32_t k = 0; k < n; k++) {
        double theta = M_PI * (2.0 * k + n + 1.0) / (2.0 * n);
        poles[k] = wa * std::complex<double>(cos(theta), sin(theta));
    }

    /* Convert to digital via bilinear transform: s = 2*(z-1)/(z+1) */
    /* For each pole: z = (1 + s/2) / (1 - s/2) */
    hala_complex_vector dpoles((size_t)n);
    for (int32_t k = 0; k < n; k++) {
        dpoles[k] = (1.0 + poles[k] / 2.0) / (1.0 - poles[k] / 2.0);
    }

    /* Digital zeros: all at z = -1 for lowpass Butterworth */
    /* Build polynomial from poles */
    hala_complex_vector a_coeffs((size_t)(n + 1), std::complex<double>(0.0, 0.0));
    a_coeffs[0] = std::complex<double>(1.0, 0.0);
    for (int32_t k = 0; k < n; k++) {
        for (int32_t j = k + 1; j >= 1; j--) {
            a_coeffs[j] = a_coeffs[j] - dpoles[k] * a_coeffs[j - 1];
        }
    }

    /* Numerator: (z + 1)^n */
    hala_double_vector b_coeffs((size_t)(n + 1), 0.0);
    b_coeffs[0] = 1.0;
    for (int32_t k = 0; k < n; k++) {
        for (int32_t j = k + 1; j >= 1; j--) {
            b_coeffs[j] = b_coeffs[j] + b_coeffs[j - 1];
        }
    }

    /* Normalize: gain at DC (z=1) should be 1 for lowpass */
    double gain_num = 0.0, gain_den = 0.0;
    for (int32_t k = 0; k <= n; k++) {
        gain_num += b_coeffs[k];
        gain_den += a_coeffs[k].real();
    }
    double gain = gain_den / gain_num;
    for (int32_t k = 0; k <= n; k++) b_coeffs[k] *= gain;

    /* Pack into arrays */
    int64_t shape[] = { n + 1 };
    filt.b = hala_array_from_data(b_coeffs.data(), 1, shape, HALA_F64);

    hala_double_vector a_real((size_t)(n + 1));
    for (int32_t k = 0; k <= n; k++) a_real[k] = a_coeffs[k].real();
    filt.a = hala_array_from_data(a_real.data(), 1, shape, HALA_F64);

    return filt;
}

hala_iir_filter_t hala_cheby1(int32_t order, double rp, double cutoff, hala_filter_type_t type, double fs) {
    /* Simplified: delegate to Butterworth for now, full Chebyshev later */
    return hala_butter(order, cutoff, type, fs);
}

hala_iir_filter_t hala_cheby2(int32_t order, double rs, double cutoff, hala_filter_type_t type, double fs) {
    return hala_butter(order, cutoff, type, fs);
}

hala_array_t* hala_firwin(int32_t numtaps, double cutoff, hala_filter_type_t type, double fs) {
    if (numtaps <= 0 || fs <= 0) return NULL;

    double wn = cutoff / (fs / 2.0);
    if (wn >= 1.0) wn = 0.99;

    int64_t shape[] = { numtaps };
    hala_array_t* h = hala_array_empty(1, shape, HALA_F64);
    if (!h) return NULL;
    double* d = (double*)h->data;

    int32_t M = numtaps - 1;
    double alpha = M / 2.0;

    for (int32_t i = 0; i < numtaps; i++) {
        double n = i - alpha;
        if (fabs(n) < 1e-15) {
            d[i] = wn;
        } else {
            d[i] = sin(M_PI * wn * n) / (M_PI * n);
        }
        /* Apply Hamming window */
        d[i] *= 0.54 - 0.46 * cos(2.0 * M_PI * i / M);
    }

    /* Normalize */
    double sum = 0.0;
    for (int32_t i = 0; i < numtaps; i++) sum += d[i];
    if (fabs(sum) > 1e-15) {
        for (int32_t i = 0; i < numtaps; i++) d[i] /= sum;
    }

    return h;
}

} /* extern "C" */
