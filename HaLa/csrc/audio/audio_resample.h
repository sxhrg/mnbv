/**
 * HaLa Audio Resampling and Format Conversion
 *
 * High-quality audio resampling using sinc interpolation
 * Sample rate conversion with anti-aliasing filters
 */

#ifndef HALA_AUDIO_RESAMPLE_H
#define HALA_AUDIO_RESAMPLE_H

#include "audio_io.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Resampling quality levels */
typedef enum {
    HALA_RESAMPLE_QUALITY_FAST = 0,      /* Linear interpolation */
    HALA_RESAMPLE_QUALITY_MEDIUM,        /* Sinc interpolation, 16 taps */
    HALA_RESAMPLE_QUALITY_HIGH,          /* Sinc interpolation, 64 taps */
    HALA_RESAMPLE_QUALITY_BEST           /* Sinc interpolation, 256 taps */
} hala_resample_quality_t;

/* Resampler state for streaming */
typedef struct hala_resampler_state hala_resampler_state_t;

/* Resampling operations */
HALA_EXPORT hala_audio_buffer_t* hala_audio_resample(
    const hala_audio_buffer_t* buffer,
    uint32_t target_sample_rate,
    hala_resample_quality_t quality
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_resample_ratio(
    const hala_audio_buffer_t* buffer,
    double ratio,  /* output_rate / input_rate */
    hala_resample_quality_t quality
);

/* Streaming resampler */
HALA_EXPORT hala_resampler_state_t* hala_resampler_create(
    uint32_t input_rate,
    uint32_t output_rate,
    uint16_t channels,
    hala_resample_quality_t quality
);

HALA_EXPORT void hala_resampler_free(hala_resampler_state_t* state);

HALA_EXPORT hala_audio_buffer_t* hala_resampler_process(
    hala_resampler_state_t* state,
    const hala_audio_buffer_t* input
);

HALA_EXPORT void hala_resampler_reset(hala_resampler_state_t* state);

/* Pitch shifting (time-domain) */
HALA_EXPORT hala_audio_buffer_t* hala_audio_pitch_shift(
    const hala_audio_buffer_t* buffer,
    double semitones
);

/* Time stretching (preserve pitch) */
HALA_EXPORT hala_audio_buffer_t* hala_audio_time_stretch(
    const hala_audio_buffer_t* buffer,
    double ratio  /* output_duration / input_duration */
);

/* Bit depth conversion */
HALA_EXPORT hala_audio_buffer_t* hala_audio_convert_bit_depth(
    const hala_audio_buffer_t* buffer,
    uint16_t target_bits,
    bool dither
);

/* Dithering for bit depth reduction */
HALA_EXPORT hala_audio_buffer_t* hala_audio_apply_dither(
    const hala_audio_buffer_t* buffer,
    uint16_t target_bits
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUDIO_RESAMPLE_H */
