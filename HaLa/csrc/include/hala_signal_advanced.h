/**
 * hala_signal_advanced.h - Advanced Signal Processing API for HaLa
 *
 * Comprehensive signal processing and time-frequency analysis library
 */

#pragma once

#ifndef HALA_SIGNAL_ADVANCED_H
#define HALA_SIGNAL_ADVANCED_H

#include "hala_runtime.h"
#include "hala_array.h"
#include "hala_signal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Adaptive Filtering
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct hala_lms_state hala_lms_state_t;
typedef struct hala_nlms_state hala_nlms_state_t;
typedef struct hala_rls_state hala_rls_state_t;
typedef struct hala_kalman_state hala_kalman_state_t;

// LMS Filter
HALA_EXPORT hala_lms_state_t* hala_lms_create(int32_t order, double mu);
HALA_EXPORT void hala_lms_destroy(hala_lms_state_t* state);
HALA_EXPORT double hala_lms_step(hala_lms_state_t* state, double input, double desired);
HALA_EXPORT hala_array_t* hala_lms_filter(
    const hala_array_t* input,
    const hala_array_t* desired,
    int32_t order,
    double mu);

// NLMS Filter
HALA_EXPORT hala_nlms_state_t* hala_nlms_create(int32_t order, double mu, double epsilon);
HALA_EXPORT void hala_nlms_destroy(hala_nlms_state_t* state);
HALA_EXPORT double hala_nlms_step(hala_nlms_state_t* state, double input, double desired);

// RLS Filter
HALA_EXPORT hala_rls_state_t* hala_rls_create(int32_t order, double lambda, double delta);
HALA_EXPORT void hala_rls_destroy(hala_rls_state_t* state);
HALA_EXPORT double hala_rls_step(hala_rls_state_t* state, double input, double desired);

// Kalman Filter
HALA_EXPORT hala_kalman_state_t* hala_kalman_create(
    double Q, double R, double A, double H, double x0, double P0);
HALA_EXPORT void hala_kalman_destroy(hala_kalman_state_t* state);
HALA_EXPORT double hala_kalman_step(hala_kalman_state_t* state, double measurement);
HALA_EXPORT hala_array_t* hala_kalman_filter(
    const hala_array_t* measurements,
    double Q, double R, double A, double H, double x0, double P0);

// Adaptive Noise Cancellation
HALA_EXPORT hala_array_t* hala_adaptive_noise_cancel(
    const hala_array_t* primary,
    const hala_array_t* reference,
    int32_t order,
    double mu);

/* ═══════════════════════════════════════════════════════════════════
 * Short-Time Fourier Transform (STFT)
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t window_size;
    int64_t hop_size;
    int64_t fft_size;
    hala_window_type_t window_type;
    double window_param;
    bool center;
    bool return_complex;
} hala_stft_config_t;

HALA_EXPORT hala_stft_config_t hala_stft_config_default(int64_t window_size, int64_t hop_size);

HALA_EXPORT hala_array_t* hala_stft(
    const hala_array_t* signal,
    const hala_stft_config_t* config);

HALA_EXPORT hala_array_t* hala_istft(
    const hala_array_t* stft_matrix,
    const hala_stft_config_t* config,
    int64_t length);

HALA_EXPORT hala_array_t* hala_spectrogram(
    const hala_array_t* signal,
    int64_t window_size,
    int64_t hop_size,
    hala_window_type_t window_type);

// Power Spectral Density
HALA_EXPORT hala_array_t* hala_welch_psd(
    const hala_array_t* signal,
    int64_t window_size,
    int64_t hop_size,
    hala_window_type_t window_type,
    double fs);

// Cepstral Analysis
HALA_EXPORT hala_array_t* hala_cepstrum(const hala_array_t* signal);
HALA_EXPORT hala_array_t* hala_real_cepstrum(const hala_array_t* signal);

/* ═══════════════════════════════════════════════════════════════════
 * Wavelet Transform
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_WAVELET_HAAR,
    HALA_WAVELET_DB2,
    HALA_WAVELET_DB4,
    HALA_WAVELET_DB6,
    HALA_WAVELET_DB8,
    HALA_WAVELET_MORLET,
    HALA_WAVELET_MEXICAN_HAT,
    HALA_WAVELET_PAUL,
    HALA_WAVELET_DOG
} hala_wavelet_type_t;

typedef struct hala_wavelet hala_wavelet_t;
typedef struct hala_dwt_result hala_dwt_result_t;

// Wavelet Creation
HALA_EXPORT hala_wavelet_t* hala_wavelet_create(hala_wavelet_type_t type);
HALA_EXPORT void hala_wavelet_destroy(hala_wavelet_t* wavelet);

// Discrete Wavelet Transform
HALA_EXPORT void hala_dwt(
    const hala_array_t* signal,
    hala_wavelet_t* wavelet,
    hala_array_t** approx,
    hala_array_t** detail);

HALA_EXPORT hala_array_t* hala_idwt(
    const hala_array_t* approx,
    const hala_array_t* detail,
    hala_wavelet_t* wavelet,
    int64_t output_length);

// Multi-level DWT
HALA_EXPORT hala_dwt_result_t* hala_wavedec(
    const hala_array_t* signal,
    hala_wavelet_t* wavelet,
    int32_t level);

HALA_EXPORT void hala_dwt_result_destroy(hala_dwt_result_t* result);

// Continuous Wavelet Transform
HALA_EXPORT hala_array_t* hala_cwt(
    const hala_array_t* signal,
    const double* scales,
    int32_t n_scales,
    hala_wavelet_type_t wavelet_type);

/* ═══════════════════════════════════════════════════════════════════
 * Blind Source Separation
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct hala_pca hala_pca_t;
typedef struct hala_ica hala_ica_t;

// PCA
HALA_EXPORT hala_pca_t* hala_pca_create(int32_t n_components);
HALA_EXPORT void hala_pca_destroy(hala_pca_t* pca);
HALA_EXPORT int hala_pca_fit(hala_pca_t* pca, const hala_array_t* X);
HALA_EXPORT hala_array_t* hala_pca_transform(const hala_pca_t* pca, const hala_array_t* X);

// ICA
HALA_EXPORT hala_ica_t* hala_ica_create(int32_t n_components);
HALA_EXPORT void hala_ica_destroy(hala_ica_t* ica);
HALA_EXPORT int hala_ica_fit(hala_ica_t* ica, const hala_array_t* X, int max_iter);
HALA_EXPORT hala_array_t* hala_ica_transform(const hala_ica_t* ica, const hala_array_t* X);

// Whitening
HALA_EXPORT hala_array_t* hala_whiten(const hala_array_t* X);

/* ═══════════════════════════════════════════════════════════════════
 * Advanced Signal Processing
 * ═══════════════════════════════════════════════════════════════════ */

// Hilbert Transform
HALA_EXPORT hala_array_t* hala_hilbert(const hala_array_t* signal);
HALA_EXPORT hala_array_t* hala_analytic_signal(const hala_array_t* signal);
HALA_EXPORT hala_array_t* hala_envelope(const hala_array_t* signal);
HALA_EXPORT hala_array_t* hala_instantaneous_phase(const hala_array_t* signal);
HALA_EXPORT hala_array_t* hala_instantaneous_frequency(
    const hala_array_t* signal,
    double sample_rate);

// Compressed Sensing
HALA_EXPORT hala_array_t* hala_omp(
    const hala_array_t* measurements,
    const hala_array_t* dictionary,
    int32_t sparsity);

HALA_EXPORT hala_array_t* hala_matching_pursuit(
    const hala_array_t* signal,
    const hala_array_t* dictionary,
    int32_t max_iter,
    double tolerance);

// Sparse Representation
HALA_EXPORT hala_array_t* hala_sparse_reconstruct(
    const hala_array_t* coeffs,
    const hala_array_t* dictionary);

/* ═══════════════════════════════════════════════════════════════════
 * Resampling and Interpolation
 * ═══════════════════════════════════════════════════════════════════ */

// Interpolation
HALA_EXPORT hala_array_t* hala_interp_linear(
    const hala_array_t* signal,
    int64_t new_length);

HALA_EXPORT hala_array_t* hala_interp_cubic(
    const hala_array_t* signal,
    int64_t new_length);

HALA_EXPORT hala_array_t* hala_interp_sinc(
    const hala_array_t* signal,
    int64_t new_length,
    int32_t window_size);

// Resampling
HALA_EXPORT hala_array_t* hala_upsample(
    const hala_array_t* signal,
    int32_t factor);

HALA_EXPORT hala_array_t* hala_downsample(
    const hala_array_t* signal,
    int32_t factor);

HALA_EXPORT hala_array_t* hala_resample_rational(
    const hala_array_t* signal,
    int32_t up_factor,
    int32_t down_factor);

HALA_EXPORT hala_array_t* hala_resample(
    const hala_array_t* signal,
    double orig_rate,
    double target_rate);

HALA_EXPORT hala_array_t* hala_decimate(
    const hala_array_t* signal,
    int32_t factor,
    int32_t filter_order);

// Polyphase Filtering
typedef struct hala_polyphase_filter hala_polyphase_filter_t;

HALA_EXPORT hala_polyphase_filter_t* hala_polyphase_create(
    int32_t up_factor,
    int32_t down_factor,
    int32_t filter_len);

HALA_EXPORT void hala_polyphase_destroy(hala_polyphase_filter_t* pf);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SIGNAL_ADVANCED_H */
