/**
 * signal_processing_examples.cpp - Usage examples for HaLa signal processing
 *
 * Demonstrates various signal processing capabilities
 */

#include "../include/hala_signal.h"
#include "../include/hala_signal_advanced.h"
#include "../include/hala_array.h"
#include <cmath>
#include <cstdio>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Example 1: Adaptive Noise Cancellation
 * ═══════════════════════════════════════════════════════════════════ */

void example_adaptive_noise_cancellation() {
    printf("\n=== Example 1: Adaptive Noise Cancellation ===\n");

    int64_t n = 1000;
    double fs = 1000.0;

    // Create clean signal (sine wave)
    int64_t shape[1] = { n };
    hala_array_t* clean_signal = hala_array_empty(1, shape, HALA_F64);
    double* clean_data = (double*)clean_signal->data;

    for (int64_t i = 0; i < n; i++) {
        double t = i / fs;
        clean_data[i] = sin(2.0 * M_PI * 10.0 * t);  // 10 Hz sine
    }

    // Create noise
    hala_array_t* noise = hala_array_empty(1, shape, HALA_F64);
    double* noise_data = (double*)noise->data;

    for (int64_t i = 0; i < n; i++) {
        double t = i / fs;
        noise_data[i] = 0.5 * sin(2.0 * M_PI * 60.0 * t);  // 60 Hz interference
    }

    // Create noisy signal
    hala_array_t* noisy = hala_array_empty(1, shape, HALA_F64);
    double* noisy_data = (double*)noisy->data;

    for (int64_t i = 0; i < n; i++) {
        noisy_data[i] = clean_data[i] + noise_data[i];
    }

    // Apply adaptive noise cancellation
    hala_array_t* filtered = hala_adaptive_noise_cancel(
        noisy,
        noise,
        32,    // Filter order
        0.01   // Step size
    );

    // Compute SNR improvement
    double noise_power = 0.0, error_power = 0.0;
    double* filtered_data = (double*)filtered->data;

    for (int64_t i = 0; i < n; i++) {
        noise_power += noise_data[i] * noise_data[i];
        double error = filtered_data[i] - clean_data[i];
        error_power += error * error;
    }

    double snr_improvement = 10.0 * log10(noise_power / error_power);
    printf("SNR Improvement: %.2f dB\n", snr_improvement);

    hala_array_decref(clean_signal);
    hala_array_decref(noise);
    hala_array_decref(noisy);
    hala_array_decref(filtered);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 2: Time-Frequency Analysis with STFT
 * ═══════════════════════════════════════════════════════════════════ */

void example_stft_analysis() {
    printf("\n=== Example 2: STFT Time-Frequency Analysis ===\n");

    int64_t n = 2048;
    double fs = 1000.0;

    // Create chirp signal (frequency sweep)
    int64_t shape[1] = { n };
    hala_array_t* signal = hala_array_empty(1, shape, HALA_F64);
    double* sig_data = (double*)signal->data;

    for (int64_t i = 0; i < n; i++) {
        double t = i / fs;
        double f = 10.0 + 100.0 * t;  // Frequency sweep from 10 to 110 Hz
        sig_data[i] = sin(2.0 * M_PI * f * t);
    }

    // Compute STFT
    hala_stft_config_t cfg = hala_stft_config_default(256, 128);
    cfg.window_type = HALA_WIN_HANNING;
    cfg.return_complex = false;  // Return magnitude

    hala_array_t* stft = hala_stft(signal, &cfg);

    printf("STFT shape: [%ld, %ld]\n", stft->shape[0], stft->shape[1]);
    printf("Time frames: %ld\n", stft->shape[0]);
    printf("Frequency bins: %ld\n", stft->shape[1]);

    // Compute spectrogram
    hala_array_t* spec = hala_spectrogram(signal, 256, 128, HALA_WIN_HANNING);
    printf("Spectrogram computed successfully\n");

    hala_array_decref(signal);
    hala_array_decref(stft);
    hala_array_decref(spec);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 3: Wavelet Decomposition
 * ═══════════════════════════════════════════════════════════════════ */

void example_wavelet_decomposition() {
    printf("\n=== Example 3: Wavelet Decomposition ===\n");

    int64_t n = 1024;

    // Create test signal with multiple frequency components
    int64_t shape[1] = { n };
    hala_array_t* signal = hala_array_empty(1, shape, HALA_F64);
    double* sig_data = (double*)signal->data;

    for (int64_t i = 0; i < n; i++) {
        double t = (double)i / n;
        sig_data[i] = sin(2.0 * M_PI * 10.0 * t) +
                      0.5 * sin(2.0 * M_PI * 50.0 * t) +
                      0.25 * sin(2.0 * M_PI * 100.0 * t);
    }

    // Create Daubechies-4 wavelet
    hala_wavelet_t* wavelet = hala_wavelet_create(HALA_WAVELET_DB4);

    // Multi-level decomposition
    int32_t level = 5;
    hala_dwt_result_t* result = hala_wavedec(signal, wavelet, level);

    if (result) {
        printf("Wavelet decomposition successful\n");
        printf("Decomposition levels: %d\n", result->level);

        for (int32_t i = 0; i <= level; i++) {
            if (result->approx_coeffs[i]) {
                printf("Level %d approximation: %ld coefficients\n",
                       i, result->approx_coeffs[i]->shape[0]);
            }
            if (i < level && result->detail_coeffs[i]) {
                printf("Level %d detail: %ld coefficients\n",
                       i, result->detail_coeffs[i]->shape[0]);
            }
        }

        hala_dwt_result_destroy(result);
    }

    // Continuous Wavelet Transform
    double scales[8] = {1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0};
    hala_array_t* cwt = hala_cwt(signal, scales, 8, HALA_WAVELET_MORLET);

    if (cwt) {
        printf("CWT shape: [%ld, %ld]\n", cwt->shape[0], cwt->shape[1]);
        hala_array_decref(cwt);
    }

    hala_wavelet_destroy(wavelet);
    hala_array_decref(signal);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 4: Blind Source Separation with ICA
 * ═══════════════════════════════════════════════════════════════════ */

void example_blind_source_separation() {
    printf("\n=== Example 4: Blind Source Separation (ICA) ===\n");

    int64_t n_samples = 1000;
    int32_t n_sources = 3;

    // Create independent sources
    int64_t src_shape[2] = { n_samples, n_sources };
    hala_array_t* sources = hala_array_empty(2, src_shape, HALA_F64);
    double* src_data = (double*)sources->data;

    for (int64_t i = 0; i < n_samples; i++) {
        double t = (double)i / 100.0;
        // Source 1: Sine wave
        src_data[i * n_sources + 0] = sin(2.0 * M_PI * 1.0 * t);
        // Source 2: Square wave
        src_data[i * n_sources + 1] = (sin(2.0 * M_PI * 2.0 * t) > 0) ? 1.0 : -1.0;
        // Source 3: Sawtooth wave
        src_data[i * n_sources + 2] = 2.0 * (t - floor(t)) - 1.0;
    }

    // Create mixing matrix (simulate sensor measurements)
    hala_array_t* mixed = hala_array_empty(2, src_shape, HALA_F64);
    double* mixed_data = (double*)mixed->data;

    double mixing[3][3] = {
        {0.8, 0.3, 0.5},
        {0.4, 0.9, 0.2},
        {0.6, 0.1, 0.7}
    };

    for (int64_t i = 0; i < n_samples; i++) {
        for (int32_t j = 0; j < n_sources; j++) {
            double sum = 0.0;
            for (int32_t k = 0; k < n_sources; k++) {
                sum += mixing[j][k] * src_data[i * n_sources + k];
            }
            mixed_data[i * n_sources + j] = sum;
        }
    }

    // Apply ICA
    hala_ica_t* ica = hala_ica_create(n_sources);
    int status = hala_ica_fit(ica, mixed, 200);

    if (status == 0) {
        printf("ICA fitting successful\n");

        hala_array_t* separated = hala_ica_transform(ica, mixed);
        if (separated) {
            printf("Separated sources shape: [%ld, %ld]\n",
                   separated->shape[0], separated->shape[1]);
            hala_array_decref(separated);
        }
    }

    hala_ica_destroy(ica);
    hala_array_decref(sources);
    hala_array_decref(mixed);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 5: Hilbert Transform and Envelope Detection
 * ═══════════════════════════════════════════════════════════════════ */

void example_hilbert_envelope() {
    printf("\n=== Example 5: Hilbert Transform and Envelope Detection ===\n");

    int64_t n = 1000;
    double fs = 1000.0;

    // Create amplitude-modulated signal
    int64_t shape[1] = { n };
    hala_array_t* signal = hala_array_empty(1, shape, HALA_F64);
    double* sig_data = (double*)signal->data;

    for (int64_t i = 0; i < n; i++) {
        double t = i / fs;
        double carrier = sin(2.0 * M_PI * 100.0 * t);
        double envelope = 1.0 + 0.5 * sin(2.0 * M_PI * 5.0 * t);
        sig_data[i] = envelope * carrier;
    }

    // Compute envelope
    hala_array_t* envelope = hala_envelope(signal);
    printf("Envelope computed: %ld samples\n", envelope->shape[0]);

    // Compute instantaneous frequency
    hala_array_t* inst_freq = hala_instantaneous_frequency(signal, fs);
    printf("Instantaneous frequency computed: %ld samples\n", inst_freq->shape[0]);

    // Compute mean frequency
    double* freq_data = (double*)inst_freq->data;
    double mean_freq = 0.0;
    for (int64_t i = 100; i < n - 100; i++) {  // Skip edges
        mean_freq += freq_data[i];
    }
    mean_freq /= (n - 200);
    printf("Mean instantaneous frequency: %.2f Hz (expected: 100 Hz)\n", mean_freq);

    hala_array_decref(signal);
    hala_array_decref(envelope);
    hala_array_decref(inst_freq);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 6: Signal Resampling
 * ═══════════════════════════════════════════════════════════════════ */

void example_resampling() {
    printf("\n=== Example 6: Signal Resampling ===\n");

    int64_t n = 1000;
    double orig_fs = 1000.0;
    double target_fs = 2000.0;

    // Create test signal
    int64_t shape[1] = { n };
    hala_array_t* signal = hala_array_empty(1, shape, HALA_F64);
    double* sig_data = (double*)signal->data;

    for (int64_t i = 0; i < n; i++) {
        double t = i / orig_fs;
        sig_data[i] = sin(2.0 * M_PI * 50.0 * t);
    }

    // Resample to higher rate
    hala_array_t* upsampled = hala_resample(signal, orig_fs, target_fs);
    printf("Original: %ld samples at %.0f Hz\n", n, orig_fs);
    printf("Upsampled: %ld samples at %.0f Hz\n", upsampled->shape[0], target_fs);

    // Resample to lower rate
    hala_array_t* downsampled = hala_resample(signal, orig_fs, 500.0);
    printf("Downsampled: %ld samples at 500 Hz\n", downsampled->shape[0]);

    // Interpolation comparison
    int64_t new_len = 2000;
    hala_array_t* linear = hala_interp_linear(signal, new_len);
    hala_array_t* cubic = hala_interp_cubic(signal, new_len);
    hala_array_t* sinc = hala_interp_sinc(signal, new_len, 32);

    printf("Linear interpolation: %ld samples\n", linear->shape[0]);
    printf("Cubic interpolation: %ld samples\n", cubic->shape[0]);
    printf("Sinc interpolation: %ld samples\n", sinc->shape[0]);

    hala_array_decref(signal);
    hala_array_decref(upsampled);
    hala_array_decref(downsampled);
    hala_array_decref(linear);
    hala_array_decref(cubic);
    hala_array_decref(sinc);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 7: Kalman Filtering
 * ═══════════════════════════════════════════════════════════════════ */

void example_kalman_filter() {
    printf("\n=== Example 7: Kalman Filtering ===\n");

    int64_t n = 500;

    // Create noisy measurements
    int64_t shape[1] = { n };
    hala_array_t* measurements = hala_array_empty(1, shape, HALA_F64);
    double* meas_data = (double*)measurements->data;

    double true_value = 10.0;
    for (int64_t i = 0; i < n; i++) {
        // Add Gaussian noise (simplified)
        double noise = 0.5 * (((double)rand() / RAND_MAX) - 0.5);
        meas_data[i] = true_value + noise;
    }

    // Apply Kalman filter
    double Q = 0.001;  // Process noise
    double R = 0.1;    // Measurement noise
    double A = 1.0;    // State transition
    double H = 1.0;    // Measurement matrix
    double x0 = 0.0;   // Initial state
    double P0 = 1.0;   // Initial covariance

    hala_array_t* filtered = hala_kalman_filter(measurements, Q, R, A, H, x0, P0);

    // Compute estimation error
    double* filt_data = (double*)filtered->data;
    double mse = 0.0;
    for (int64_t i = 100; i < n; i++) {  // Skip initial convergence
        double error = filt_data[i] - true_value;
        mse += error * error;
    }
    mse /= (n - 100);

    printf("True value: %.2f\n", true_value);
    printf("Final estimate: %.2f\n", filt_data[n - 1]);
    printf("MSE: %.6f\n", mse);

    hala_array_decref(measurements);
    hala_array_decref(filtered);
}

/* ═══════════════════════════════════════════════════════════════════
 * Main
 * ═══════════════════════════════════════════════════════════════════ */

int main() {
    printf("HaLa Signal Processing Examples\n");
    printf("================================\n");

    example_adaptive_noise_cancellation();
    example_stft_analysis();
    example_wavelet_decomposition();
    example_blind_source_separation();
    example_hilbert_envelope();
    example_resampling();
    example_kalman_filter();

    printf("\n=== All examples completed successfully ===\n");

    return 0;
}
