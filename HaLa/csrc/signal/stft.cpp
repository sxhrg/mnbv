/**
 * stft.cpp - Short-Time Fourier Transform for HaLa
 *
 * Implements:
 *   - STFT (Short-Time Fourier Transform)
 *   - Inverse STFT
 *   - Spectrogram computation
 *   - Phase vocoder utilities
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
 * STFT Configuration
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t window_size;     // FFT window size
    int64_t hop_size;        // Hop size between frames
    int64_t fft_size;        // FFT size (>= window_size, power of 2)
    hala_window_type_t window_type;
    double window_param;
    bool center;             // Center the signal
    bool return_complex;     // Return complex STFT or magnitude
} hala_stft_config_t;

HALA_EXPORT hala_stft_config_t hala_stft_config_default(int64_t window_size, int64_t hop_size) {
    hala_stft_config_t cfg;
    cfg.window_size = window_size;
    cfg.hop_size = hop_size;

    // Find next power of 2 >= window_size
    cfg.fft_size = 1;
    while (cfg.fft_size < window_size) {
        cfg.fft_size <<= 1;
    }

    cfg.window_type = HALA_WIN_HANNING;
    cfg.window_param = 0.0;
    cfg.center = true;
    cfg.return_complex = true;

    return cfg;
}

/* ═══════════════════════════════════════════════════════════════════
 * STFT Implementation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_stft(
    const hala_array_t* signal,
    const hala_stft_config_t* config)
{
    if (!signal || !config || signal->ndim != 1) return NULL;
    if (config->window_size <= 0 || config->hop_size <= 0) return NULL;

    int64_t n_samples = signal->shape[0];
    int64_t win_size = config->window_size;
    int64_t hop_size = config->hop_size;
    int64_t fft_size = config->fft_size;

    // Generate window
    hala_window_config_t win_cfg = hala_window_config_create(
        config->window_type, win_size, config->window_param, false);
    hala_array_t* window = hala_window_generate(&win_cfg);
    if (!window) return NULL;

    double* win_data = (double*)window->data;

    // Calculate number of frames
    int64_t n_frames;
    if (config->center) {
        int64_t pad = win_size / 2;
        n_frames = (n_samples + 2 * pad - win_size) / hop_size + 1;
    } else {
        n_frames = (n_samples - win_size) / hop_size + 1;
    }

    if (n_frames <= 0) {
        hala_array_decref(window);
        return NULL;
    }

    // Output shape: [n_frames, fft_size/2 + 1] for real input
    int64_t n_freqs = fft_size / 2 + 1;
    int64_t out_shape[2] = { n_frames, n_freqs };
    hala_dtype_t out_dtype = config->return_complex ? HALA_C128 : HALA_F64;
    hala_array_t* output = hala_array_empty(2, out_shape, out_dtype);
    if (!output) {
        hala_array_decref(window);
        return NULL;
    }

    // Allocate FFT buffer
    int64_t fft_shape[1] = { fft_size };
    hala_array_t* fft_buf = hala_array_empty(1, fft_shape, HALA_F64);
    if (!fft_buf) {
        hala_array_decref(window);
        hala_array_decref(output);
        return NULL;
    }

    double* fft_data = (double*)fft_buf->data;

    // Process each frame
    for (int64_t frame = 0; frame < n_frames; frame++) {
        int64_t start;
        if (config->center) {
            start = frame * hop_size - win_size / 2;
        } else {
            start = frame * hop_size;
        }

        // Zero the FFT buffer
        memset(fft_data, 0, fft_size * sizeof(double));

        // Copy windowed signal
        for (int64_t i = 0; i < win_size; i++) {
            int64_t sig_idx = start + i;
            double val = 0.0;

            if (sig_idx >= 0 && sig_idx < n_samples) {
                val = hala_array_get_f64(signal, sig_idx);
            }

            fft_data[i] = val * win_data[i];
        }

        // Compute FFT
        hala_array_t* fft_result = hala_fft(fft_buf);
        if (!fft_result) continue;

        // Copy to output (only positive frequencies)
        if (config->return_complex) {
            hala_complex128_t* out_ptr = (hala_complex128_t*)output->data + frame * n_freqs;
            hala_complex128_t* fft_ptr = (hala_complex128_t*)fft_result->data;
            memcpy(out_ptr, fft_ptr, n_freqs * sizeof(hala_complex128_t));
        } else {
            double* out_ptr = (double*)output->data + frame * n_freqs;
            hala_complex128_t* fft_ptr = (hala_complex128_t*)fft_result->data;
            for (int64_t i = 0; i < n_freqs; i++) {
                out_ptr[i] = sqrt(fft_ptr[i].real * fft_ptr[i].real +
                                 fft_ptr[i].imag * fft_ptr[i].imag);
            }
        }

        hala_array_decref(fft_result);
    }

    hala_array_decref(window);
    hala_array_decref(fft_buf);

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Inverse STFT
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_istft(
    const hala_array_t* stft_matrix,
    const hala_stft_config_t* config,
    int64_t length)
{
    if (!stft_matrix || !config || stft_matrix->ndim != 2) return NULL;

    int64_t n_frames = stft_matrix->shape[0];
    int64_t n_freqs = stft_matrix->shape[1];
    int64_t win_size = config->window_size;
    int64_t hop_size = config->hop_size;
    int64_t fft_size = config->fft_size;

    if (n_freqs != fft_size / 2 + 1) return NULL;

    // Generate window
    hala_window_config_t win_cfg = hala_window_config_create(
        config->window_type, win_size, config->window_param, false);
    hala_array_t* window = hala_window_generate(&win_cfg);
    if (!window) return NULL;

    double* win_data = (double*)window->data;

    // Calculate output length
    int64_t out_length;
    if (length > 0) {
        out_length = length;
    } else {
        out_length = n_frames * hop_size + win_size;
    }

    // Allocate output and normalization buffers
    int64_t out_shape[1] = { out_length };
    hala_array_t* output = hala_array_zeros(1, out_shape, HALA_F64);
    if (!output) {
        hala_array_decref(window);
        return NULL;
    }

    double* out_data = (double*)output->data;
    double* norm = (double*)hala_alloc(out_length * sizeof(double));
    if (!norm) {
        hala_array_decref(window);
        hala_array_decref(output);
        return NULL;
    }
    memset(norm, 0, out_length * sizeof(double));

    // Reconstruct full FFT spectrum for IFFT
    int64_t full_fft_shape[1] = { fft_size };
    hala_array_t* full_spectrum = hala_array_empty(1, full_fft_shape, HALA_C128);
    if (!full_spectrum) {
        hala_array_decref(window);
        hala_array_decref(output);
        hala_free(norm);
        return NULL;
    }

    hala_complex128_t* full_spec_data = (hala_complex128_t*)full_spectrum->data;

    // Process each frame
    for (int64_t frame = 0; frame < n_frames; frame++) {
        // Copy positive frequencies
        for (int64_t i = 0; i < n_freqs; i++) {
            int64_t idx = frame * n_freqs + i;
            if (stft_matrix->dtype == HALA_C128) {
                hala_complex128_t* stft_data = (hala_complex128_t*)stft_matrix->data;
                full_spec_data[i] = stft_data[idx];
            } else {
                double mag = hala_array_get_f64(stft_matrix, idx);
                full_spec_data[i].real = mag;
                full_spec_data[i].imag = 0.0;
            }
        }

        // Mirror for negative frequencies (conjugate symmetry)
        for (int64_t i = 1; i < n_freqs - 1; i++) {
            full_spec_data[fft_size - i].real = full_spec_data[i].real;
            full_spec_data[fft_size - i].imag = -full_spec_data[i].imag;
        }

        // Compute IFFT
        hala_array_t* ifft_result = hala_ifft(full_spectrum);
        if (!ifft_result) continue;

        hala_complex128_t* ifft_data = (hala_complex128_t*)ifft_result->data;

        // Overlap-add
        int64_t start = frame * hop_size;
        if (config->center) {
            start -= win_size / 2;
        }

        for (int64_t i = 0; i < win_size; i++) {
            int64_t out_idx = start + i;
            if (out_idx >= 0 && out_idx < out_length) {
                out_data[out_idx] += ifft_data[i].real * win_data[i];
                norm[out_idx] += win_data[i] * win_data[i];
            }
        }

        hala_array_decref(ifft_result);
    }

    // Normalize
    for (int64_t i = 0; i < out_length; i++) {
        if (norm[i] > 1e-10) {
            out_data[i] /= norm[i];
        }
    }

    hala_array_decref(window);
    hala_array_decref(full_spectrum);
    hala_free(norm);

    return output;
}

/* ═══════════════════════════════════════════════════════════════════
 * Spectrogram
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_spectrogram(
    const hala_array_t* signal,
    int64_t window_size,
    int64_t hop_size,
    hala_window_type_t window_type)
{
    if (!signal) return NULL;

    hala_stft_config_t cfg = hala_stft_config_default(window_size, hop_size);
    cfg.window_type = window_type;
    cfg.return_complex = false;  // Return magnitude

    return hala_stft(signal, &cfg);
}

/* ═══════════════════════════════════════════════════════════════════
 * Power Spectral Density Estimation
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_welch_psd(
    const hala_array_t* signal,
    int64_t window_size,
    int64_t hop_size,
    hala_window_type_t window_type,
    double fs)
{
    if (!signal || signal->ndim != 1) return NULL;

    // Compute STFT magnitude
    hala_stft_config_t cfg = hala_stft_config_default(window_size, hop_size);
    cfg.window_type = window_type;
    cfg.return_complex = false;

    hala_array_t* spec = hala_stft(signal, &cfg);
    if (!spec) return NULL;

    int64_t n_frames = spec->shape[0];
    int64_t n_freqs = spec->shape[1];

    // Average power across frames
    int64_t psd_shape[1] = { n_freqs };
    hala_array_t* psd = hala_array_zeros(1, psd_shape, HALA_F64);
    if (!psd) {
        hala_array_decref(spec);
        return NULL;
    }

    double* psd_data = (double*)psd->data;
    double* spec_data = (double*)spec->data;

    for (int64_t f = 0; f < n_freqs; f++) {
        double sum = 0.0;
        for (int64_t t = 0; t < n_frames; t++) {
            double mag = spec_data[t * n_freqs + f];
            sum += mag * mag;  // Power
        }
        psd_data[f] = sum / (double)n_frames;
    }

    // Scale by sampling frequency
    if (fs > 0.0) {
        double scale = 1.0 / (fs * window_size);
        for (int64_t f = 0; f < n_freqs; f++) {
            psd_data[f] *= scale;
        }
    }

    hala_array_decref(spec);
    return psd;
}

/* ═══════════════════════════════════════════════════════════════════
 * Cepstral Analysis
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_array_t* hala_cepstrum(const hala_array_t* signal) {
    if (!signal || signal->ndim != 1) return NULL;

    // Compute FFT
    hala_array_t* spectrum = hala_fft(signal);
    if (!spectrum) return NULL;

    int64_t n = spectrum->shape[0];
    hala_complex128_t* spec_data = (hala_complex128_t*)spectrum->data;

    // Compute log magnitude
    int64_t log_shape[1] = { n };
    hala_array_t* log_mag = hala_array_empty(1, log_shape, HALA_F64);
    if (!log_mag) {
        hala_array_decref(spectrum);
        return NULL;
    }

    double* log_data = (double*)log_mag->data;
    for (int64_t i = 0; i < n; i++) {
        double mag = sqrt(spec_data[i].real * spec_data[i].real +
                         spec_data[i].imag * spec_data[i].imag);
        log_data[i] = log(mag + 1e-10);  // Add small value to avoid log(0)
    }

    // Compute IFFT of log magnitude
    hala_array_t* cepstrum = hala_ifft(log_mag);

    hala_array_decref(spectrum);
    hala_array_decref(log_mag);

    return cepstrum;
}

HALA_EXPORT hala_array_t* hala_real_cepstrum(const hala_array_t* signal) {
    hala_array_t* ceps = hala_cepstrum(signal);
    if (!ceps) return NULL;

    // Extract real part
    int64_t n = ceps->shape[0];
    int64_t real_shape[1] = { n };
    hala_array_t* real_ceps = hala_array_empty(1, real_shape, HALA_F64);
    if (!real_ceps) {
        hala_array_decref(ceps);
        return NULL;
    }

    hala_complex128_t* ceps_data = (hala_complex128_t*)ceps->data;
    double* real_data = (double*)real_ceps->data;

    for (int64_t i = 0; i < n; i++) {
        real_data[i] = ceps_data[i].real;
    }

    hala_array_decref(ceps);
    return real_ceps;
}

} /* extern "C" */
