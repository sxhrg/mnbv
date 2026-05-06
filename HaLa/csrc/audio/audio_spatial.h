/**
 * HaLa Multi-channel and Spatial Audio Processing
 *
 * Surround sound, 3D audio, binaural processing
 * Channel routing and spatial positioning
 */

#ifndef HALA_AUDIO_SPATIAL_H
#define HALA_AUDIO_SPATIAL_H

#include "audio_io.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Channel layout types */
typedef enum {
    HALA_CHANNEL_LAYOUT_MONO = 0,
    HALA_CHANNEL_LAYOUT_STEREO,
    HALA_CHANNEL_LAYOUT_2_1,        /* L, R, LFE */
    HALA_CHANNEL_LAYOUT_3_0,        /* L, R, C */
    HALA_CHANNEL_LAYOUT_QUAD,       /* L, R, Ls, Rs */
    HALA_CHANNEL_LAYOUT_5_0,        /* L, R, C, Ls, Rs */
    HALA_CHANNEL_LAYOUT_5_1,        /* L, R, C, LFE, Ls, Rs */
    HALA_CHANNEL_LAYOUT_7_1,        /* L, R, C, LFE, Ls, Rs, Lrs, Rrs */
    HALA_CHANNEL_LAYOUT_7_1_4,      /* 7.1 + 4 height channels */
    HALA_CHANNEL_LAYOUT_CUSTOM
} hala_channel_layout_t;

/* 3D position */
typedef struct {
    double x, y, z;  /* Cartesian coordinates */
} hala_position_3d_t;

/* Spherical coordinates */
typedef struct {
    double azimuth;    /* degrees, 0 = front, positive = left */
    double elevation;  /* degrees, 0 = horizontal, positive = up */
    double distance;   /* meters */
} hala_spherical_position_t;

/* Channel remapping */
HALA_EXPORT hala_audio_buffer_t* hala_audio_remap_channels(
    const hala_audio_buffer_t* buffer,
    hala_channel_layout_t source_layout,
    hala_channel_layout_t target_layout
);

/* Upmix/Downmix */
HALA_EXPORT hala_audio_buffer_t* hala_audio_upmix(
    const hala_audio_buffer_t* buffer,
    hala_channel_layout_t target_layout
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_downmix(
    const hala_audio_buffer_t* buffer,
    hala_channel_layout_t target_layout
);

/* Stereo width control */
HALA_EXPORT hala_audio_buffer_t* hala_audio_stereo_width(
    const hala_audio_buffer_t* buffer,
    double width  /* 0.0 = mono, 1.0 = normal, >1.0 = wider */
);

/* Mid-Side processing */
HALA_EXPORT hala_audio_buffer_t* hala_audio_stereo_to_mid_side(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_mid_side_to_stereo(
    const hala_audio_buffer_t* buffer
);

/* Panning */
HALA_EXPORT hala_audio_buffer_t* hala_audio_pan_stereo(
    const hala_audio_buffer_t* buffer,
    double pan  /* -1.0 = left, 0.0 = center, 1.0 = right */
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_pan_3d(
    const hala_audio_buffer_t* buffer,
    const hala_spherical_position_t* position,
    hala_channel_layout_t output_layout
);

/* Binaural audio (HRTF-based) */
typedef struct hala_hrtf_processor hala_hrtf_processor_t;

HALA_EXPORT hala_hrtf_processor_t* hala_hrtf_processor_create(
    uint32_t sample_rate,
    const char* hrtf_dataset_path
);

HALA_EXPORT void hala_hrtf_processor_free(hala_hrtf_processor_t* processor);

HALA_EXPORT hala_audio_buffer_t* hala_hrtf_process(
    hala_hrtf_processor_t* processor,
    const hala_audio_buffer_t* mono_input,
    const hala_spherical_position_t* position
);

/* Ambisonics encoding/decoding */
typedef enum {
    HALA_AMBISONIC_ORDER_1 = 1,  /* 4 channels */
    HALA_AMBISONIC_ORDER_2 = 2,  /* 9 channels */
    HALA_AMBISONIC_ORDER_3 = 3   /* 16 channels */
} hala_ambisonic_order_t;

typedef struct hala_ambisonic_encoder hala_ambisonic_encoder_t;
typedef struct hala_ambisonic_decoder hala_ambisonic_decoder_t;

HALA_EXPORT hala_ambisonic_encoder_t* hala_ambisonic_encoder_create(
    uint32_t sample_rate,
    hala_ambisonic_order_t order
);

HALA_EXPORT void hala_ambisonic_encoder_free(hala_ambisonic_encoder_t* encoder);

HALA_EXPORT hala_audio_buffer_t* hala_ambisonic_encode(
    hala_ambisonic_encoder_t* encoder,
    const hala_audio_buffer_t* mono_input,
    const hala_spherical_position_t* position
);

HALA_EXPORT hala_ambisonic_decoder_t* hala_ambisonic_decoder_create(
    uint32_t sample_rate,
    hala_ambisonic_order_t order,
    hala_channel_layout_t output_layout
);

HALA_EXPORT void hala_ambisonic_decoder_free(hala_ambisonic_decoder_t* decoder);

HALA_EXPORT hala_audio_buffer_t* hala_ambisonic_decode(
    hala_ambisonic_decoder_t* decoder,
    const hala_audio_buffer_t* ambisonic_input
);

/* Distance attenuation */
HALA_EXPORT hala_audio_buffer_t* hala_audio_apply_distance_attenuation(
    const hala_audio_buffer_t* buffer,
    double distance,
    double reference_distance,
    double rolloff_factor
);

/* Doppler effect */
HALA_EXPORT hala_audio_buffer_t* hala_audio_apply_doppler(
    const hala_audio_buffer_t* buffer,
    double source_velocity,  /* m/s, positive = approaching */
    double speed_of_sound    /* m/s, typically 343 */
);

/* Room acoustics simulation */
typedef struct {
    double room_width;
    double room_length;
    double room_height;
    double wall_absorption;
    double air_absorption;
} hala_room_params_t;

typedef struct hala_room_simulator hala_room_simulator_t;

HALA_EXPORT hala_room_simulator_t* hala_room_simulator_create(
    uint32_t sample_rate,
    const hala_room_params_t* room_params
);

HALA_EXPORT void hala_room_simulator_free(hala_room_simulator_t* simulator);

HALA_EXPORT hala_audio_buffer_t* hala_room_simulate(
    hala_room_simulator_t* simulator,
    const hala_audio_buffer_t* input,
    const hala_position_3d_t* source_position,
    const hala_position_3d_t* listener_position
);

/* Coordinate conversion */
HALA_EXPORT hala_spherical_position_t hala_cartesian_to_spherical(
    const hala_position_3d_t* cartesian
);

HALA_EXPORT hala_position_3d_t hala_spherical_to_cartesian(
    const hala_spherical_position_t* spherical
);

/* Channel utilities */
HALA_EXPORT uint16_t hala_channel_layout_get_num_channels(
    hala_channel_layout_t layout
);

HALA_EXPORT const char* hala_channel_layout_get_name(
    hala_channel_layout_t layout
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUDIO_SPATIAL_H */
