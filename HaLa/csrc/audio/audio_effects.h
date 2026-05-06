/**
 * HaLa Audio Effects Processing
 *
 * Professional audio effects: EQ, compressor, reverb, delay, etc.
 * Optimized for real-time processing with SIMD support
 */

#ifndef HALA_AUDIO_EFFECTS_H
#define HALA_AUDIO_EFFECTS_H

#include "audio_io.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Equalizer types */
typedef enum {
    HALA_EQ_LOWPASS = 0,
    HALA_EQ_HIGHPASS,
    HALA_EQ_BANDPASS,
    HALA_EQ_NOTCH,
    HALA_EQ_PEAK,
    HALA_EQ_LOWSHELF,
    HALA_EQ_HIGHSHELF
} hala_eq_type_t;

/* EQ band configuration */
typedef struct {
    hala_eq_type_t type;
    double frequency;
    double gain_db;
    double q_factor;
} hala_eq_band_t;

/* Multi-band equalizer */
typedef struct hala_equalizer hala_equalizer_t;

HALA_EXPORT hala_equalizer_t* hala_equalizer_create(
    uint32_t sample_rate,
    uint16_t channels,
    const hala_eq_band_t* bands,
    int num_bands
);

HALA_EXPORT void hala_equalizer_free(hala_equalizer_t* eq);

HALA_EXPORT hala_audio_buffer_t* hala_equalizer_process(
    hala_equalizer_t* eq,
    const hala_audio_buffer_t* input
);

HALA_EXPORT void hala_equalizer_update_band(
    hala_equalizer_t* eq,
    int band_index,
    const hala_eq_band_t* band
);

/* Dynamic range compressor */
typedef struct {
    double threshold_db;
    double ratio;
    double attack_ms;
    double release_ms;
    double knee_db;
    double makeup_gain_db;
} hala_compressor_params_t;

typedef struct hala_compressor hala_compressor_t;

HALA_EXPORT hala_compressor_t* hala_compressor_create(
    uint32_t sample_rate,
    uint16_t channels,
    const hala_compressor_params_t* params
);

HALA_EXPORT void hala_compressor_free(hala_compressor_t* comp);

HALA_EXPORT hala_audio_buffer_t* hala_compressor_process(
    hala_compressor_t* comp,
    const hala_audio_buffer_t* input
);

HALA_EXPORT void hala_compressor_update_params(
    hala_compressor_t* comp,
    const hala_compressor_params_t* params
);

/* Limiter (special case of compressor) */
HALA_EXPORT hala_audio_buffer_t* hala_audio_limiter(
    const hala_audio_buffer_t* buffer,
    double threshold_db,
    double release_ms
);

/* Gate/Expander */
typedef struct {
    double threshold_db;
    double ratio;
    double attack_ms;
    double release_ms;
    double hold_ms;
} hala_gate_params_t;

typedef struct hala_gate hala_gate_t;

HALA_EXPORT hala_gate_t* hala_gate_create(
    uint32_t sample_rate,
    uint16_t channels,
    const hala_gate_params_t* params
);

HALA_EXPORT void hala_gate_free(hala_gate_t* gate);

HALA_EXPORT hala_audio_buffer_t* hala_gate_process(
    hala_gate_t* gate,
    const hala_audio_buffer_t* input
);

/* Reverb */
typedef struct {
    double room_size;      /* 0.0 - 1.0 */
    double damping;        /* 0.0 - 1.0 */
    double wet_level;      /* 0.0 - 1.0 */
    double dry_level;      /* 0.0 - 1.0 */
    double width;          /* 0.0 - 1.0, stereo width */
    double pre_delay_ms;
} hala_reverb_params_t;

typedef struct hala_reverb hala_reverb_t;

HALA_EXPORT hala_reverb_t* hala_reverb_create(
    uint32_t sample_rate,
    uint16_t channels,
    const hala_reverb_params_t* params
);

HALA_EXPORT void hala_reverb_free(hala_reverb_t* reverb);

HALA_EXPORT hala_audio_buffer_t* hala_reverb_process(
    hala_reverb_t* reverb,
    const hala_audio_buffer_t* input
);

HALA_EXPORT void hala_reverb_update_params(
    hala_reverb_t* reverb,
    const hala_reverb_params_t* params
);

/* Delay/Echo */
typedef struct {
    double delay_ms;
    double feedback;
    double wet_level;
    double dry_level;
    bool ping_pong;  /* Stereo ping-pong delay */
} hala_delay_params_t;

typedef struct hala_delay hala_delay_t;

HALA_EXPORT hala_delay_t* hala_delay_create(
    uint32_t sample_rate,
    uint16_t channels,
    const hala_delay_params_t* params
);

HALA_EXPORT void hala_delay_free(hala_delay_t* delay);

HALA_EXPORT hala_audio_buffer_t* hala_delay_process(
    hala_delay_t* delay,
    const hala_audio_buffer_t* input
);

/* Chorus */
typedef struct {
    double rate_hz;
    double depth;
    double mix;
    int num_voices;
} hala_chorus_params_t;

HALA_EXPORT hala_audio_buffer_t* hala_audio_chorus(
    const hala_audio_buffer_t* buffer,
    const hala_chorus_params_t* params
);

/* Flanger */
typedef struct {
    double rate_hz;
    double depth_ms;
    double feedback;
    double mix;
} hala_flanger_params_t;

HALA_EXPORT hala_audio_buffer_t* hala_audio_flanger(
    const hala_audio_buffer_t* buffer,
    const hala_flanger_params_t* params
);

/* Phaser */
typedef struct {
    double rate_hz;
    double depth;
    double feedback;
    double mix;
    int num_stages;
} hala_phaser_params_t;

HALA_EXPORT hala_audio_buffer_t* hala_audio_phaser(
    const hala_audio_buffer_t* buffer,
    const hala_phaser_params_t* params
);

/* Distortion/Overdrive */
typedef enum {
    HALA_DISTORTION_SOFT_CLIP = 0,
    HALA_DISTORTION_HARD_CLIP,
    HALA_DISTORTION_FUZZ,
    HALA_DISTORTION_TUBE,
    HALA_DISTORTION_BITCRUSH
} hala_distortion_type_t;

HALA_EXPORT hala_audio_buffer_t* hala_audio_distortion(
    const hala_audio_buffer_t* buffer,
    hala_distortion_type_t type,
    double drive,
    double mix
);

/* Tremolo */
HALA_EXPORT hala_audio_buffer_t* hala_audio_tremolo(
    const hala_audio_buffer_t* buffer,
    double rate_hz,
    double depth
);

/* Vibrato */
HALA_EXPORT hala_audio_buffer_t* hala_audio_vibrato(
    const hala_audio_buffer_t* buffer,
    double rate_hz,
    double depth_cents
);

/* Auto-pan */
HALA_EXPORT hala_audio_buffer_t* hala_audio_autopan(
    const hala_audio_buffer_t* buffer,
    double rate_hz,
    double depth
);

/* De-esser */
HALA_EXPORT hala_audio_buffer_t* hala_audio_deesser(
    const hala_audio_buffer_t* buffer,
    double frequency,
    double threshold_db,
    double ratio
);

/* Exciter/Enhancer */
HALA_EXPORT hala_audio_buffer_t* hala_audio_exciter(
    const hala_audio_buffer_t* buffer,
    double frequency,
    double amount,
    double mix
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUDIO_EFFECTS_H */
