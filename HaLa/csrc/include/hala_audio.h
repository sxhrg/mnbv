/**
 * HaLa Audio DSP — Public header
 *
 * Audio processing C kernels: spectrum analysis, biquad filters,
 * effects (gain, normalize, delay, mix), tone generation.
 */

#ifndef HALA_AUDIO_H
#define HALA_AUDIO_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Spectrum analysis ───────────────────────────────────────── */

/** Compute short-time power spectrum (STFT magnitude squared). */
HALA_EXPORT hala_array_t* hala_audio_power_spectrum(
    const hala_array_t* signal,
    int window_size,
    int hop_size
);

/* ── Biquad filters ──────────────────────────────────────────── */

/** Apply biquad filter: y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2] */
HALA_EXPORT hala_array_t* hala_audio_biquad(
    const hala_array_t* signal,
    double b0, double b1, double b2,
    double a1, double a2
);

/** Design biquad lowpass coefficients. Returns [b0,b1,b2,a1,a2]. */
HALA_EXPORT hala_array_t* hala_audio_lowpass_coeffs(double sample_rate, double cutoff, double q);

/** Design biquad highpass coefficients. */
HALA_EXPORT hala_array_t* hala_audio_highpass_coeffs(double sample_rate, double cutoff, double q);

/** Design biquad bandpass coefficients. */
HALA_EXPORT hala_array_t* hala_audio_bandpass_coeffs(double sample_rate, double center, double q);

/* ── Effects ─────────────────────────────────────────────────── */

/** Apply gain in dB. */
HALA_EXPORT hala_array_t* hala_audio_gain(const hala_array_t* signal, double gain_db);

/** Normalize to peak amplitude 1.0. */
HALA_EXPORT hala_array_t* hala_audio_normalize(const hala_array_t* signal);

/** Mix two signals: out = a*weight_a + b*weight_b. */
HALA_EXPORT hala_array_t* hala_audio_mix(
    const hala_array_t* a, const hala_array_t* b,
    double weight_a, double weight_b
);

/** Compute RMS energy. */
HALA_EXPORT double hala_audio_rms(const hala_array_t* signal);

/** Generate sine wave tone. */
HALA_EXPORT hala_array_t* hala_audio_tone(
    double frequency, double duration, double sample_rate, double amplitude
);

/** Apply delay/echo effect. */
HALA_EXPORT hala_array_t* hala_audio_delay(
    const hala_array_t* signal,
    double delay_seconds, double sample_rate,
    double feedback, double mix
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUDIO_H */
