/**
 * HaLa Audio Analysis
 *
 * Spectrum analysis, loudness measurement, feature extraction
 * Optimized FFT-based analysis with SIMD support
 */

#ifndef HALA_AUDIO_ANALYSIS_H
#define HALA_AUDIO_ANALYSIS_H

#include "audio_io.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Spectrum analysis */
typedef struct {
    uint64_t num_frames;
    uint32_t fft_size;
    uint32_t hop_size;
    uint32_t num_bins;
    double* frequencies;  /* [num_bins] */
    double* magnitudes;   /* [num_frames * num_bins] */
    double* phases;       /* [num_frames * num_bins] */
} hala_spectrum_t;

HALA_EXPORT hala_spectrum_t* hala_audio_compute_spectrum(
    const hala_audio_buffer_t* buffer,
    uint32_t fft_size,
    uint32_t hop_size,
    const char* window_type  /* "hann", "hamming", "blackman", "rectangular" */
);

HALA_EXPORT void hala_spectrum_free(hala_spectrum_t* spectrum);

HALA_EXPORT hala_array_t* hala_spectrum_to_db(const hala_spectrum_t* spectrum);

HALA_EXPORT hala_array_t* hala_spectrum_to_power(const hala_spectrum_t* spectrum);

/* Mel spectrogram */
typedef struct {
    uint64_t num_frames;
    uint32_t num_mels;
    double* mel_frequencies;  /* [num_mels] */
    double* mel_spectrogram;  /* [num_frames * num_mels] */
} hala_mel_spectrum_t;

HALA_EXPORT hala_mel_spectrum_t* hala_audio_compute_mel_spectrum(
    const hala_audio_buffer_t* buffer,
    uint32_t fft_size,
    uint32_t hop_size,
    uint32_t num_mels,
    double fmin,
    double fmax
);

HALA_EXPORT void hala_mel_spectrum_free(hala_mel_spectrum_t* mel_spec);

/* MFCC (Mel-Frequency Cepstral Coefficients) */
HALA_EXPORT hala_array_t* hala_audio_compute_mfcc(
    const hala_audio_buffer_t* buffer,
    uint32_t num_mfcc,
    uint32_t fft_size,
    uint32_t hop_size,
    uint32_t num_mels
);

/* Chroma features */
HALA_EXPORT hala_array_t* hala_audio_compute_chroma(
    const hala_audio_buffer_t* buffer,
    uint32_t fft_size,
    uint32_t hop_size
);

/* Spectral features */
HALA_EXPORT double hala_audio_spectral_centroid(
    const hala_spectrum_t* spectrum,
    uint64_t frame_index
);

HALA_EXPORT double hala_audio_spectral_rolloff(
    const hala_spectrum_t* spectrum,
    uint64_t frame_index,
    double percentile
);

HALA_EXPORT double hala_audio_spectral_flux(
    const hala_spectrum_t* spectrum,
    uint64_t frame_index
);

HALA_EXPORT double hala_audio_spectral_flatness(
    const hala_spectrum_t* spectrum,
    uint64_t frame_index
);

/* Loudness measurement */
typedef struct {
    double integrated_loudness;  /* LUFS */
    double loudness_range;       /* LU */
    double true_peak;            /* dBTP */
    double momentary_max;        /* LUFS */
    double short_term_max;       /* LUFS */
} hala_loudness_result_t;

HALA_EXPORT hala_loudness_result_t hala_audio_measure_loudness(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT double hala_audio_measure_rms(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT double hala_audio_measure_peak(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT double hala_audio_measure_crest_factor(
    const hala_audio_buffer_t* buffer
);

/* Zero-crossing rate */
HALA_EXPORT hala_array_t* hala_audio_zero_crossing_rate(
    const hala_audio_buffer_t* buffer,
    uint32_t frame_length,
    uint32_t hop_length
);

/* Onset detection */
HALA_EXPORT hala_array_t* hala_audio_detect_onsets(
    const hala_audio_buffer_t* buffer,
    double threshold
);

/* Beat tracking */
typedef struct {
    double* beat_times;
    uint64_t num_beats;
    double tempo_bpm;
} hala_beat_track_result_t;

HALA_EXPORT hala_beat_track_result_t* hala_audio_track_beats(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT void hala_beat_track_result_free(hala_beat_track_result_t* result);

/* Pitch detection */
typedef struct {
    double* frequencies;  /* [num_frames] */
    double* confidences;  /* [num_frames] */
    uint64_t num_frames;
} hala_pitch_track_result_t;

HALA_EXPORT hala_pitch_track_result_t* hala_audio_track_pitch(
    const hala_audio_buffer_t* buffer,
    double fmin,
    double fmax
);

HALA_EXPORT void hala_pitch_track_result_free(hala_pitch_track_result_t* result);

/* Autocorrelation */
HALA_EXPORT hala_array_t* hala_audio_autocorrelation(
    const hala_audio_buffer_t* buffer,
    uint32_t max_lag
);

/* Cross-correlation */
HALA_EXPORT hala_array_t* hala_audio_cross_correlation(
    const hala_audio_buffer_t* buffer1,
    const hala_audio_buffer_t* buffer2
);

/* Silence detection */
typedef struct {
    uint64_t start_frame;
    uint64_t end_frame;
} hala_silence_region_t;

HALA_EXPORT hala_silence_region_t* hala_audio_detect_silence(
    const hala_audio_buffer_t* buffer,
    double threshold_db,
    uint32_t min_silence_frames,
    uint64_t* num_regions
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUDIO_ANALYSIS_H */
