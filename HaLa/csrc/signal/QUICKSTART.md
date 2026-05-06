# Quick Start Guide - HaLa Signal Processing

## Installation

```bash
cd /f/xunlie/xunlie/backstage-master/HaLa/csrc
mkdir -p build && cd build
cmake .. -DENABLE_SIMD=ON
make -j8
```

## Basic Usage

### 1. Include Headers

```c
#include "hala_signal.h"
#include "hala_signal_advanced.h"
```

### 2. Adaptive Noise Cancellation (Quick Example)

```c
// Load signals
hala_array_t* noisy = load_signal("noisy.wav");
hala_array_t* noise_ref = load_signal("noise.wav");

// Apply adaptive filter
hala_array_t* clean = hala_adaptive_noise_cancel(
    noisy,      // Primary input (signal + noise)
    noise_ref,  // Reference noise
    32,         // Filter order
    0.01        // Step size (mu)
);

// Save result
save_signal("clean.wav", clean);

// Cleanup
hala_array_decref(noisy);
hala_array_decref(noise_ref);
hala_array_decref(clean);
```

### 3. Time-Frequency Analysis

```c
// Create signal
int64_t n = 2048;
int64_t shape[1] = { n };
hala_array_t* signal = hala_array_empty(1, shape, HALA_F64);

// Fill with data...

// Compute spectrogram
hala_array_t* spec = hala_spectrogram(
    signal,
    256,                // Window size
    128,                // Hop size
    HALA_WIN_HANNING   // Window type
);

// Result: spec->shape = [n_frames, n_freqs]
printf("Spectrogram: %ld frames × %ld frequencies\n", 
       spec->shape[0], spec->shape[1]);

hala_array_decref(signal);
hala_array_decref(spec);
```

### 4. Wavelet Decomposition

```c
// Create wavelet
hala_wavelet_t* wavelet = hala_wavelet_create(HALA_WAVELET_DB4);

// Multi-level decomposition
hala_dwt_result_t* dwt = hala_wavedec(signal, wavelet, 5);

// Access coefficients
for (int i = 0; i < dwt->level; i++) {
    printf("Level %d detail: %ld coefficients\n", 
           i, dwt->detail_coeffs[i]->shape[0]);
}

// Cleanup
hala_dwt_result_destroy(dwt);
hala_wavelet_destroy(wavelet);
```

### 5. Source Separation with ICA

```c
// Mixed signals: [n_samples × n_sources]
hala_ica_t* ica = hala_ica_create(3);  // 3 sources

// Fit ICA model
hala_ica_fit(ica, mixed_signals, 200);  // 200 iterations

// Separate sources
hala_array_t* sources = hala_ica_transform(ica, mixed_signals);

// Cleanup
hala_ica_destroy(ica);
hala_array_decref(sources);
```

### 6. Signal Resampling

```c
// Resample from 1000 Hz to 2000 Hz
hala_array_t* resampled = hala_resample(
    signal,
    1000.0,  // Original rate
    2000.0   // Target rate
);

// Or use interpolation
hala_array_t* interpolated = hala_interp_sinc(
    signal,
    new_length,
    32  // Window size
);

hala_array_decref(resampled);
hala_array_decref(interpolated);
```

### 7. Envelope Detection

```c
// Compute envelope using Hilbert transform
hala_array_t* envelope = hala_envelope(signal);

// Compute instantaneous frequency
hala_array_t* inst_freq = hala_instantaneous_frequency(
    signal,
    sample_rate
);

hala_array_decref(envelope);
hala_array_decref(inst_freq);
```

## Common Patterns

### Pattern 1: Real-time Adaptive Filtering

```c
// Create filter state
hala_lms_state_t* lms = hala_lms_create(32, 0.01);

// Process samples one by one
for (int i = 0; i < n_samples; i++) {
    double input = get_input_sample(i);
    double desired = get_desired_sample(i);
    double output = hala_lms_step(lms, input, desired);
    send_output_sample(output);
}

hala_lms_destroy(lms);
```

### Pattern 2: Batch Processing with STFT

```c
// Configure STFT
hala_stft_config_t cfg = hala_stft_config_default(1024, 512);
cfg.window_type = HALA_WIN_HANNING;
cfg.return_complex = true;

// Forward transform
hala_array_t* stft = hala_stft(signal, &cfg);

// Process in frequency domain...
// (e.g., apply spectral filtering)

// Inverse transform
hala_array_t* reconstructed = hala_istft(stft, &cfg, signal->shape[0]);

hala_array_decref(stft);
hala_array_decref(reconstructed);
```

### Pattern 3: Multi-scale Analysis

```c
// Define scales for CWT
double scales[32];
for (int i = 0; i < 32; i++) {
    scales[i] = pow(2.0, i / 4.0);  // Logarithmic spacing
}

// Compute CWT
hala_array_t* cwt = hala_cwt(
    signal,
    scales,
    32,
    HALA_WAVELET_MORLET
);

// Result: cwt->shape = [n_scales, n_samples]
// Analyze time-frequency content...

hala_array_decref(cwt);
```

## Performance Tips

1. **Use SIMD**: Compile with `-DENABLE_SIMD=ON`
2. **Batch Processing**: Process multiple samples at once when possible
3. **Reuse State**: Keep filter states alive for streaming
4. **Choose Right Algorithm**:
   - LMS: Fast, simple
   - NLMS: Better convergence
   - RLS: Fastest convergence, higher cost
   - Kalman: Optimal for Gaussian noise

## Troubleshooting

### Issue: Poor adaptive filter performance
**Solution**: Adjust step size (mu). Start with 0.01, increase for faster convergence, decrease for stability.

### Issue: STFT artifacts
**Solution**: Increase overlap (decrease hop size). Use 50-75% overlap.

### Issue: Wavelet reconstruction error
**Solution**: Ensure output_length matches original signal length in `hala_idwt()`.

### Issue: ICA not converging
**Solution**: Increase max_iter, check data centering, try whitening first.

## Next Steps

- Read full documentation: `README.md`
- Run examples: `./signal_examples`
- Check implementation details: `IMPLEMENTATION_SUMMARY.md`
- Explore API: `hala_signal_advanced.h`

## Support

For issues or questions:
1. Check documentation in `signal/README.md`
2. Review examples in `signal_processing_examples.cpp`
3. Consult API reference in header files
