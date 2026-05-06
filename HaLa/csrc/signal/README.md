# HaLa Signal Processing Module

Complete signal processing and time-frequency analysis library for HaLa.

## Overview

This module provides comprehensive signal processing capabilities including:

- **Basic Signal Processing**: Filtering, windowing, convolution, resampling
- **Frequency Domain Analysis**: FFT/IFFT, STFT, power spectral density
- **Time-Frequency Analysis**: Wavelets, spectrograms, Gabor transforms
- **Adaptive Filtering**: LMS, NLMS, RLS, Kalman filtering
- **Advanced Processing**: Compressed sensing, blind source separation, Hilbert transforms

## Module Structure

```
signal/
├── adaptive_filter.cpp          # Adaptive filtering algorithms
├── advanced_signal_processing.cpp # Compressed sensing, Hilbert transform
├── blind_source_separation.cpp  # ICA, PCA, whitening
├── convolution.cpp              # Convolution and correlation
├── filter_design.cpp            # IIR/FIR filter design
├── resampling.cpp               # Interpolation and resampling
├── signal_generators.cpp        # Signal generation utilities
├── signal_object.cpp            # Signal object model
├── signal_ops.cpp               # Basic signal operations
├── spectral.cpp                 # Spectral analysis
├── stft.cpp                     # Short-Time Fourier Transform
├── wavelet.cpp                  # Wavelet transforms
├── window.cpp                   # Window functions
└── window_functions.cpp         # Complete window system
```

## Features

### 1. Adaptive Filtering

#### LMS (Least Mean Squares)
```c
hala_lms_state_t* lms = hala_lms_create(order, mu);
double output = hala_lms_step(lms, input, desired);
hala_lms_destroy(lms);
```

#### NLMS (Normalized LMS)
```c
hala_nlms_state_t* nlms = hala_nlms_create(order, mu, epsilon);
double output = hala_nlms_step(nlms, input, desired);
hala_nlms_destroy(nlms);
```

#### RLS (Recursive Least Squares)
```c
hala_rls_state_t* rls = hala_rls_create(order, lambda, delta);
double output = hala_rls_step(rls, input, desired);
hala_rls_destroy(rls);
```

#### Kalman Filter
```c
hala_kalman_state_t* kf = hala_kalman_create(Q, R, A, H, x0, P0);
double estimate = hala_kalman_step(kf, measurement);
hala_kalman_destroy(kf);
```

#### Adaptive Noise Cancellation
```c
hala_array_t* clean = hala_adaptive_noise_cancel(
    primary,    // Signal + noise
    reference,  // Noise reference
    order,
    mu
);
```

### 2. Short-Time Fourier Transform (STFT)

```c
// Configure STFT
hala_stft_config_t cfg = hala_stft_config_default(window_size, hop_size);
cfg.window_type = HALA_WIN_HANNING;
cfg.return_complex = true;

// Compute STFT
hala_array_t* stft = hala_stft(signal, &cfg);

// Inverse STFT
hala_array_t* reconstructed = hala_istft(stft, &cfg, original_length);

// Spectrogram
hala_array_t* spec = hala_spectrogram(signal, window_size, hop_size, HALA_WIN_HANNING);
```

### 3. Power Spectral Density

```c
// Welch's method
hala_array_t* psd = hala_welch_psd(
    signal,
    window_size,
    hop_size,
    HALA_WIN_HANNING,
    sample_rate
);
```

### 4. Cepstral Analysis

```c
// Complex cepstrum
hala_array_t* ceps = hala_cepstrum(signal);

// Real cepstrum
hala_array_t* real_ceps = hala_real_cepstrum(signal);
```

### 5. Wavelet Transform

#### Discrete Wavelet Transform (DWT)
```c
// Create wavelet
hala_wavelet_t* wavelet = hala_wavelet_create(HALA_WAVELET_DB4);

// Single-level DWT
hala_array_t* approx = NULL;
hala_array_t* detail = NULL;
hala_dwt(signal, wavelet, &approx, &detail);

// Inverse DWT
hala_array_t* reconstructed = hala_idwt(approx, detail, wavelet, original_length);

// Multi-level DWT
hala_dwt_result_t* result = hala_wavedec(signal, wavelet, level);
hala_dwt_result_destroy(result);

hala_wavelet_destroy(wavelet);
```

#### Continuous Wavelet Transform (CWT)
```c
double scales[] = {1.0, 2.0, 4.0, 8.0, 16.0};
hala_array_t* cwt = hala_cwt(signal, scales, 5, HALA_WAVELET_MORLET);
```

#### Supported Wavelets
- Haar
- Daubechies (DB2, DB4, DB6, DB8)
- Morlet
- Mexican Hat
- Paul
- DOG (Derivative of Gaussian)

### 6. Blind Source Separation

#### PCA (Principal Component Analysis)
```c
hala_pca_t* pca = hala_pca_create(n_components);
hala_pca_fit(pca, X);
hala_array_t* transformed = hala_pca_transform(pca, X);
hala_pca_destroy(pca);
```

#### ICA (Independent Component Analysis)
```c
hala_ica_t* ica = hala_ica_create(n_components);
hala_ica_fit(ica, X, max_iter);
hala_array_t* sources = hala_ica_transform(ica, X);
hala_ica_destroy(ica);
```

#### Whitening
```c
hala_array_t* whitened = hala_whiten(X);
```

### 7. Hilbert Transform and Analytic Signal

```c
// Hilbert transform
hala_array_t* hilbert = hala_hilbert(signal);

// Analytic signal
hala_array_t* analytic = hala_analytic_signal(signal);

// Envelope detection
hala_array_t* envelope = hala_envelope(signal);

// Instantaneous phase
hala_array_t* phase = hala_instantaneous_phase(signal);

// Instantaneous frequency
hala_array_t* freq = hala_instantaneous_frequency(signal, sample_rate);
```

### 8. Compressed Sensing

#### Orthogonal Matching Pursuit (OMP)
```c
hala_array_t* sparse_coeffs = hala_omp(
    measurements,  // Compressed measurements
    dictionary,    // Sensing dictionary
    sparsity       // Target sparsity level
);
```

#### Matching Pursuit
```c
hala_array_t* coeffs = hala_matching_pursuit(
    signal,
    dictionary,
    max_iter,
    tolerance
);
```

#### Signal Reconstruction
```c
hala_array_t* reconstructed = hala_sparse_reconstruct(coeffs, dictionary);
```

### 9. Resampling and Interpolation

#### Interpolation Methods
```c
// Linear interpolation
hala_array_t* interp = hala_interp_linear(signal, new_length);

// Cubic interpolation
hala_array_t* interp = hala_interp_cubic(signal, new_length);

// Sinc interpolation (band-limited)
hala_array_t* interp = hala_interp_sinc(signal, new_length, window_size);
```

#### Resampling
```c
// Upsampling
hala_array_t* upsampled = hala_upsample(signal, factor);

// Downsampling
hala_array_t* downsampled = hala_downsample(signal, factor);

// Rational resampling (L/M)
hala_array_t* resampled = hala_resample_rational(signal, up_factor, down_factor);

// Resample to target rate
hala_array_t* resampled = hala_resample(signal, orig_rate, target_rate);

// Decimation with anti-aliasing
hala_array_t* decimated = hala_decimate(signal, factor, filter_order);
```

### 10. Filter Design

#### IIR Filters
```c
// Butterworth filter
hala_iir_filter_t filt = hala_butter(order, cutoff, HALA_FILTER_LOWPASS, fs);

// Chebyshev Type I
hala_iir_filter_t filt = hala_cheby1(order, ripple, cutoff, HALA_FILTER_LOWPASS, fs);

// Chebyshev Type II
hala_iir_filter_t filt = hala_cheby2(order, stopband_atten, cutoff, HALA_FILTER_LOWPASS, fs);
```

#### FIR Filters
```c
// FIR filter design using windowing
hala_array_t* fir = hala_firwin(numtaps, cutoff, HALA_FILTER_LOWPASS, fs);
```

### 11. Window Functions

Supported window types:
- Rectangular
- Hamming
- Hanning
- Blackman
- Blackman-Harris
- Kaiser
- Gaussian
- Tukey
- Flat-top
- Nuttall
- Bartlett
- Parzen
- Bohman
- DPSS (Slepian)

```c
hala_window_config_t cfg = hala_window_config_create(
    HALA_WIN_KAISER,
    length,
    beta,      // Kaiser parameter
    symmetric
);

hala_array_t* window = hala_window_generate(&cfg);
hala_window_config_compute_metrics(&cfg);
```

## Performance Optimizations

### SIMD Support
The module includes SIMD optimizations for:
- Convolution operations
- FFT computations
- Filter applications
- Vector operations

### Real-time Processing
- Streaming API for continuous processing
- Low-latency filter implementations
- Efficient memory management
- Cache-friendly algorithms

### Integration with FFT Module
- Seamless integration with HaLa's optimized FFT
- Automatic selection of Cooley-Tukey or Bluestein algorithms
- Support for arbitrary-length transforms

## Usage Examples

### Example 1: Adaptive Noise Cancellation
```c
// Load noisy signal and noise reference
hala_array_t* noisy_signal = load_signal("noisy.wav");
hala_array_t* noise_ref = load_signal("noise_ref.wav");

// Apply adaptive noise cancellation
hala_array_t* clean = hala_adaptive_noise_cancel(
    noisy_signal,
    noise_ref,
    32,    // Filter order
    0.01   // Step size
);

save_signal("clean.wav", clean);
```

### Example 2: Time-Frequency Analysis
```c
// Compute spectrogram
hala_array_t* spec = hala_spectrogram(
    signal,
    1024,              // Window size
    512,               // Hop size
    HALA_WIN_HANNING
);

// Compute wavelet transform
hala_wavelet_t* wavelet = hala_wavelet_create(HALA_WAVELET_MORLET);
double scales[64];
for (int i = 0; i < 64; i++) scales[i] = pow(2.0, i / 8.0);

hala_array_t* cwt = hala_cwt(signal, scales, 64, HALA_WAVELET_MORLET);
```

### Example 3: Source Separation
```c
// Mixed signals: X = [n_samples × n_sources]
hala_ica_t* ica = hala_ica_create(n_sources);
hala_ica_fit(ica, mixed_signals, 200);

// Extract independent sources
hala_array_t* sources = hala_ica_transform(ica, mixed_signals);
```

### Example 4: Compressed Sensing
```c
// Create random sensing matrix
hala_array_t* sensing_matrix = create_random_matrix(m, n);

// Compressed measurements
hala_array_t* measurements = matrix_multiply(sensing_matrix, sparse_signal);

// Reconstruct using OMP
hala_array_t* reconstructed = hala_omp(measurements, sensing_matrix, sparsity);
```

## Building

The signal processing module is automatically built as part of HaLa:

```bash
cd csrc
mkdir build
cd build
cmake ..
make
```

## Testing

Run the signal processing tests:

```bash
./build/test_signal
./build/test_adaptive_filter
./build/test_wavelet
./build/test_stft
```

## Dependencies

- HaLa core (array, memory, runtime)
- HaLa FFT module
- Standard math library

## Performance Notes

- STFT: O(N log N) per frame
- DWT: O(N) per level
- CWT: O(N × M) where M is number of scales
- ICA: O(N² × iterations)
- OMP: O(M × N × K) where K is sparsity

## References

1. Adaptive Filtering: Haykin, S. "Adaptive Filter Theory"
2. Wavelets: Mallat, S. "A Wavelet Tour of Signal Processing"
3. ICA: Hyvärinen, A. "Independent Component Analysis"
4. Compressed Sensing: Candès, E. & Wakin, M. "An Introduction to Compressive Sampling"
5. Time-Frequency: Cohen, L. "Time-Frequency Analysis"

## License

Part of the HaLa project. See main LICENSE file.
