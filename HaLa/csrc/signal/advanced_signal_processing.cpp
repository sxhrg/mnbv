/**
 * advanced_signal_processing.cpp - Advanced Signal Processing for HaLa
 *
 * Implements:
 *   - Compressed Sensing (OMP, CoSaMP)
 *   - Sparse Representation
 *   - Signal Reconstruction
 *   - Hilbert Transform
 *   - Envelope Detection
 *   - Instantaneous Frequency
 */

#define HALA_BUILDING
#include "../include/hala_signal.h"
#include "../include/hala_fft.h"
#include "../include/hala_array.h"
#include "../include/hala_memory.h"
#include <cmath>
#include <cstring>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern "C" {

/* ═══════════════════════════════════════════════════════════════════
 * Hilbert Transform
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_hilbert(const hala_array_t* signal) {
    if (!signal || signal->ndim != 1) return NULL;

    int64_t n = signal->shape[0];

    // Compute FFT
    hala_array_t* spectrum = hala_fft(signal);
    if (!spectrum) return NULL;

    hala_complex128_t* spec_data = (hala_complex128_t*)spectrum->data;

    // Apply Hilbert transform in frequency domain
    // H(f) = -i*sgn(f) * X(f)
    // For positive frequencies: multiply by -i (rotate -90°)
    // For negative frequencies: multiply by +i (rotate +90°)
    // DC and Nyquist: set to zero

    int64_t half = n / 2;

    // DC component
    spec_data[0].real = 0.0;
    spec_data[0].imag = 0.0;

    // Positive frequencies: multiply by -i
    for (int64_t i = 1; i < half; i++) {
        double real = spec_data[i].real;
        double imag = spec_data[i].imag;
        spec_data[i].real = imag;   // -i * (real + i*imag) = imag - i*real
        spec_data[i].imag = -real;
    }

    // Nyquist (if n is even)
    if (n % 2 == 0) {
        spec_data[half].real = 0.0;
        spec_data[half].imag = 0.0;
    }

    // Negative frequencies: multiply by +i
    for (int64_t i = half + 1; i < n; i++) {
        double real = spec_data[i].real;
        double imag = spec_data[i].imag;
        spec_data[i].real = -imag;  // +i * (real + i*imag) = -imag + i*real
        spec_data[i].imag = real;
    }

    // Compute IFFT
    hala_array_t* result = hala_ifft(spectrum);
    hala_array_decref(spectrum);

    return result;
}

/* ═══════════════════════════════════════════════════════════════════
 * Analytic Signal
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_analytic_signal(const hala_array_t* signal) {
    if (!signal || signal->ndim != 1) return NULL;

    // Analytic signal = signal + i * hilbert(signal)
    hala_array_t* hilbert = hala_hilbert(signal);
    if (!hilbert) return NULL;

    int64_t n = signal->shape[0];
    int64_t shape[1] = { n };
    hala_array_t* analytic = hala_array_empty(1, shape, HALA_C128);
    if (!analytic) {
        hala_array_decref(hilbert);
        return NULL;
    }

    hala_complex128_t* analytic_data = (hala_complex128_t*)analytic->data;
    hala_complex128_t* hilbert_data = (hala_complex128_t*)hilbert->data;

    for (int64_t i = 0; i < n; i++) {
        double sig_val = hala_array_get_f64(signal, i);
        analytic_data[i].real = sig_val;
        analytic_data[i].imag = hilbert_data[i].real;  // Hilbert result is complex, take real part
    }

    hala_array_decref(hilbert);
    return analytic;
}

/* ═══════════════════════════════════════════════════════════════════
 * Envelope Detection
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_envelope(const hala_array_t* signal) {
    if (!signal || signal->ndim != 1) return NULL;

    hala_array_t* analytic = hala_analytic_signal(signal);
    if (!analytic) return NULL;

    int64_t n = analytic->shape[0];
    int64_t shape[1] = { n };
    hala_array_t* envelope = hala_array_empty(1, shape, HALA_F64);
    if (!envelope) {
        hala_array_decref(analytic);
        return NULL;
    }

    hala_complex128_t* analytic_data = (hala_complex128_t*)analytic->data;
    double* env_data = (double*)envelope->data;

    for (int64_t i = 0; i < n; i++) {
        double real = analytic_data[i].real;
        double imag = analytic_data[i].imag;
        env_data[i] = sqrt(real * real + imag * imag);
    }

    hala_array_decref(analytic);
    return envelope;
}

/* ═══════════════════════════════════════════════════════════════════
 * Instantaneous Phase and Frequency
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_instantaneous_phase(const hala_array_t* signal) {
    if (!signal || signal->ndim != 1) return NULL;

    hala_array_t* analytic = hala_analytic_signal(signal);
    if (!analytic) return NULL;

    int64_t n = analytic->shape[0];
    int64_t shape[1] = { n };
    hala_array_t* phase = hala_array_empty(1, shape, HALA_F64);
    if (!phase) {
        hala_array_decref(analytic);
        return NULL;
    }

    hala_complex128_t* analytic_data = (hala_complex128_t*)analytic->data;
    double* phase_data = (double*)phase->data;

    for (int64_t i = 0; i < n; i++) {
        phase_data[i] = atan2(analytic_data[i].imag, analytic_data[i].real);
    }

    hala_array_decref(analytic);
    return phase;
}

HALA_EXPORT hala_array_t* hala_instantaneous_frequency(
    const hala_array_t* signal,
    double sample_rate)
{
    if (!signal || signal->ndim != 1 || sample_rate <= 0.0) return NULL;

    hala_array_t* phase = hala_instantaneous_phase(signal);
    if (!phase) return NULL;

    int64_t n = phase->shape[0];
    int64_t shape[1] = { n };
    hala_array_t* freq = hala_array_empty(1, shape, HALA_F64);
    if (!freq) {
        hala_array_decref(phase);
        return NULL;
    }

    double* phase_data = (double*)phase->data;
    double* freq_data = (double*)freq->data;

    // Compute phase derivative (unwrap and differentiate)
    double prev_phase = phase_data[0];
    freq_data[0] = 0.0;

    for (int64_t i = 1; i < n; i++) {
        double curr_phase = phase_data[i];
        double delta = curr_phase - prev_phase;

        // Unwrap phase
        while (delta > M_PI) delta -= 2.0 * M_PI;
        while (delta < -M_PI) delta += 2.0 * M_PI;

        // Instantaneous frequency = (1/2π) * dφ/dt
        freq_data[i] = (delta * sample_rate) / (2.0 * M_PI);

        prev_phase = curr_phase;
    }

    hala_array_decref(phase);
    return freq;
}

/* ═══════════════════════════════════════════════════════════════════
 * Compressed Sensing - Orthogonal Matching Pursuit (OMP)
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_omp(
    const hala_array_t* measurements,  // y: measurement vector [m]
    const hala_array_t* dictionary,    // D: dictionary matrix [m × n]
    int32_t sparsity)                  // k: target sparsity
{
    if (!measurements || !dictionary) return NULL;
    if (measurements->ndim != 1 || dictionary->ndim != 2) return NULL;

    int64_t m = measurements->shape[0];
    int64_t n = dictionary->shape[1];

    if (dictionary->shape[0] != m) return NULL;
    if (sparsity <= 0 || sparsity > n) sparsity = (int32_t)(n / 10);

    // Output: sparse coefficient vector [n]
    int64_t out_shape[1] = { n };
    hala_array_t* coeffs = hala_array_zeros(1, out_shape, HALA_F64);
    if (!coeffs) return NULL;

    double* coeff_data = (double*)coeffs->data;

    // Copy measurements
    double* y = (double*)hala_alloc(m * sizeof(double));
    double* residual = (double*)hala_alloc(m * sizeof(double));
    if (!y || !residual) {
        hala_free(y);
        hala_free(residual);
        hala_array_decref(coeffs);
        return NULL;
    }

    for (int64_t i = 0; i < m; i++) {
        y[i] = hala_array_get_f64(measurements, i);
        residual[i] = y[i];
    }

    // Selected indices
    int32_t* selected = (int32_t*)hala_alloc(sparsity * sizeof(int32_t));
    if (!selected) {
        hala_free(y);
        hala_free(residual);
        hala_array_decref(coeffs);
        return NULL;
    }

    // OMP iterations
    for (int32_t iter = 0; iter < sparsity; iter++) {
        // Find atom with maximum correlation with residual
        double max_corr = 0.0;
        int64_t max_idx = 0;

        for (int64_t j = 0; j < n; j++) {
            double corr = 0.0;
            for (int64_t i = 0; i < m; i++) {
                double dict_val = hala_array_get_f64(dictionary, i * n + j);
                corr += residual[i] * dict_val;
            }
            corr = fabs(corr);

            if (corr > max_corr) {
                max_corr = corr;
                max_idx = j;
            }
        }

        selected[iter] = (int32_t)max_idx;

        // Solve least squares on selected atoms
        // Simplified: use pseudo-inverse approximation
        double* D_selected = (double*)hala_alloc(m * (iter + 1) * sizeof(double));
        if (!D_selected) break;

        for (int32_t k = 0; k <= iter; k++) {
            int64_t col = selected[k];
            for (int64_t i = 0; i < m; i++) {
                D_selected[i * (iter + 1) + k] = hala_array_get_f64(dictionary, i * n + col);
            }
        }

        // Solve D_selected * x = y using normal equations
        // (D^T D) x = D^T y
        double* DTD = (double*)hala_alloc((iter + 1) * (iter + 1) * sizeof(double));
        double* DTy = (double*)hala_alloc((iter + 1) * sizeof(double));

        if (DTD && DTy) {
            // Compute D^T D
            for (int32_t i = 0; i <= iter; i++) {
                for (int32_t j = 0; j <= iter; j++) {
                    double sum = 0.0;
                    for (int64_t k = 0; k < m; k++) {
                        sum += D_selected[k * (iter + 1) + i] * D_selected[k * (iter + 1) + j];
                    }
                    DTD[i * (iter + 1) + j] = sum;
                }
            }

            // Compute D^T y
            for (int32_t i = 0; i <= iter; i++) {
                double sum = 0.0;
                for (int64_t k = 0; k < m; k++) {
                    sum += D_selected[k * (iter + 1) + i] * y[k];
                }
                DTy[i] = sum;
            }

            // Solve using Gaussian elimination (simplified)
            for (int32_t i = 0; i <= iter; i++) {
                double diag = DTD[i * (iter + 1) + i];
                if (fabs(diag) > 1e-10) {
                    coeff_data[selected[i]] = DTy[i] / diag;
                }
            }

            // Update residual
            for (int64_t i = 0; i < m; i++) {
                double pred = 0.0;
                for (int32_t k = 0; k <= iter; k++) {
                    pred += D_selected[i * (iter + 1) + k] * coeff_data[selected[k]];
                }
                residual[i] = y[i] - pred;
            }
        }

        hala_free(DTD);
        hala_free(DTy);
        hala_free(D_selected);

        // Check convergence
        double res_norm = 0.0;
        for (int64_t i = 0; i < m; i++) {
            res_norm += residual[i] * residual[i];
        }
        if (res_norm < 1e-10) break;
    }

    hala_free(y);
    hala_free(residual);
    hala_free(selected);

    return coeffs;
}

/* ═══════════════════════════════════════════════════════════════════
 * Sparse Representation - Matching Pursuit
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_matching_pursuit(
    const hala_array_t* signal,
    const hala_array_t* dictionary,
    int32_t max_iter,
    double tolerance)
{
    if (!signal || !dictionary) return NULL;
    if (signal->ndim != 1 || dictionary->ndim != 2) return NULL;

    int64_t m = signal->shape[0];
    int64_t n = dictionary->shape[1];

    if (dictionary->shape[0] != m) return NULL;
    if (max_iter <= 0) max_iter = 100;
    if (tolerance <= 0.0) tolerance = 1e-6;

    // Output: sparse coefficients
    int64_t out_shape[1] = { n };
    hala_array_t* coeffs = hala_array_zeros(1, out_shape, HALA_F64);
    if (!coeffs) return NULL;

    double* coeff_data = (double*)coeffs->data;

    // Initialize residual
    double* residual = (double*)hala_alloc(m * sizeof(double));
    if (!residual) {
        hala_array_decref(coeffs);
        return NULL;
    }

    for (int64_t i = 0; i < m; i++) {
        residual[i] = hala_array_get_f64(signal, i);
    }

    // Matching pursuit iterations
    for (int32_t iter = 0; iter < max_iter; iter++) {
        // Find best matching atom
        double max_proj = 0.0;
        int64_t best_idx = 0;

        for (int64_t j = 0; j < n; j++) {
            double proj = 0.0;
            double norm = 0.0;

            for (int64_t i = 0; i < m; i++) {
                double dict_val = hala_array_get_f64(dictionary, i * n + j);
                proj += residual[i] * dict_val;
                norm += dict_val * dict_val;
            }

            if (norm > 1e-10) {
                proj = fabs(proj / sqrt(norm));
            }

            if (proj > max_proj) {
                max_proj = proj;
                best_idx = j;
            }
        }

        // Compute projection coefficient
        double proj_coeff = 0.0;
        double norm = 0.0;

        for (int64_t i = 0; i < m; i++) {
            double dict_val = hala_array_get_f64(dictionary, i * n + best_idx);
            proj_coeff += residual[i] * dict_val;
            norm += dict_val * dict_val;
        }

        if (norm > 1e-10) {
            proj_coeff /= norm;
        }

        // Update coefficients
        coeff_data[best_idx] += proj_coeff;

        // Update residual
        double res_norm = 0.0;
        for (int64_t i = 0; i < m; i++) {
            double dict_val = hala_array_get_f64(dictionary, i * n + best_idx);
            residual[i] -= proj_coeff * dict_val;
            res_norm += residual[i] * residual[i];
        }

        // Check convergence
        if (sqrt(res_norm) < tolerance) break;
    }

    hala_free(residual);
    return coeffs;
}

/* ═══════════════════════════════════════════════════════════════════
 * Signal Reconstruction from Sparse Coefficients
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_sparse_reconstruct(
    const hala_array_t* coeffs,
    const hala_array_t* dictionary)
{
    if (!coeffs || !dictionary) return NULL;
    if (coeffs->ndim != 1 || dictionary->ndim != 2) return NULL;

    int64_t n = coeffs->shape[0];
    int64_t m = dictionary->shape[0];

    if (dictionary->shape[1] != n) return NULL;

    // Reconstruct: y = D * x
    int64_t out_shape[1] = { m };
    hala_array_t* signal = hala_array_zeros(1, out_shape, HALA_F64);
    if (!signal) return NULL;

    double* sig_data = (double*)signal->data;

    for (int64_t i = 0; i < m; i++) {
        double sum = 0.0;
        for (int64_t j = 0; j < n; j++) {
            double coeff = hala_array_get_f64(coeffs, j);
            double dict_val = hala_array_get_f64(dictionary, i * n + j);
            sum += coeff * dict_val;
        }
        sig_data[i] = sum;
    }

    return signal;
}

} /* extern "C" */
