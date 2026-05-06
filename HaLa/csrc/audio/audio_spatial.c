/**
 * HaLa Multi-channel and Spatial Audio Implementation
 */

#include "audio_spatial.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Get number of channels for layout */
HALA_EXPORT uint16_t hala_channel_layout_get_num_channels(hala_channel_layout_t layout) {
    switch (layout) {
        case HALA_CHANNEL_LAYOUT_MONO: return 1;
        case HALA_CHANNEL_LAYOUT_STEREO: return 2;
        case HALA_CHANNEL_LAYOUT_2_1: return 3;
        case HALA_CHANNEL_LAYOUT_3_0: return 3;
        case HALA_CHANNEL_LAYOUT_QUAD: return 4;
        case HALA_CHANNEL_LAYOUT_5_0: return 5;
        case HALA_CHANNEL_LAYOUT_5_1: return 6;
        case HALA_CHANNEL_LAYOUT_7_1: return 8;
        case HALA_CHANNEL_LAYOUT_7_1_4: return 12;
        default: return 0;
    }
}

/* Get layout name */
HALA_EXPORT const char* hala_channel_layout_get_name(hala_channel_layout_t layout) {
    switch (layout) {
        case HALA_CHANNEL_LAYOUT_MONO: return "Mono";
        case HALA_CHANNEL_LAYOUT_STEREO: return "Stereo";
        case HALA_CHANNEL_LAYOUT_2_1: return "2.1";
        case HALA_CHANNEL_LAYOUT_3_0: return "3.0";
        case HALA_CHANNEL_LAYOUT_QUAD: return "Quad";
        case HALA_CHANNEL_LAYOUT_5_0: return "5.0";
        case HALA_CHANNEL_LAYOUT_5_1: return "5.1";
        case HALA_CHANNEL_LAYOUT_7_1: return "7.1";
        case HALA_CHANNEL_LAYOUT_7_1_4: return "7.1.4";
        default: return "Unknown";
    }
}

/* Stereo width control */
HALA_EXPORT hala_audio_buffer_t* hala_audio_stereo_width(
    const hala_audio_buffer_t* buffer, double width
) {
    if (!buffer || buffer->metadata.channels != 2) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(buffer);
    if (!output) return NULL;

    const double* in = (const double*)buffer->data->data;
    double* out = (double*)output->data->data;

    uint64_t num_frames = buffer->metadata.num_frames;

    for (uint64_t i = 0; i < num_frames; i++) {
        double left = in[i];
        double right = in[num_frames + i];

        /* Convert to mid-side */
        double mid = (left + right) * 0.5;
        double side = (left - right) * 0.5;

        /* Apply width */
        side *= width;

        /* Convert back to stereo */
        out[i] = mid + side;
        out[num_frames + i] = mid - side;
    }

    return output;
}

/* Stereo to Mid-Side */
HALA_EXPORT hala_audio_buffer_t* hala_audio_stereo_to_mid_side(
    const hala_audio_buffer_t* buffer
) {
    if (!buffer || buffer->metadata.channels != 2) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(buffer);
    if (!output) return NULL;

    const double* in = (const double*)buffer->data->data;
    double* out = (double*)output->data->data;

    uint64_t num_frames = buffer->metadata.num_frames;

    for (uint64_t i = 0; i < num_frames; i++) {
        double left = in[i];
        double right = in[num_frames + i];

        out[i] = (left + right) * 0.5;              /* Mid */
        out[num_frames + i] = (left - right) * 0.5; /* Side */
    }

    return output;
}

/* Mid-Side to Stereo */
HALA_EXPORT hala_audio_buffer_t* hala_audio_mid_side_to_stereo(
    const hala_audio_buffer_t* buffer
) {
    if (!buffer || buffer->metadata.channels != 2) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(buffer);
    if (!output) return NULL;

    const double* in = (const double*)buffer->data->data;
    double* out = (double*)output->data->data;

    uint64_t num_frames = buffer->metadata.num_frames;

    for (uint64_t i = 0; i < num_frames; i++) {
        double mid = in[i];
        double side = in[num_frames + i];

        out[i] = mid + side;              /* Left */
        out[num_frames + i] = mid - side; /* Right */
    }

    return output;
}

/* Stereo panning */
HALA_EXPORT hala_audio_buffer_t* hala_audio_pan_stereo(
    const hala_audio_buffer_t* buffer, double pan
) {
    if (!buffer) return NULL;

    /* Clamp pan to [-1, 1] */
    if (pan < -1.0) pan = -1.0;
    if (pan > 1.0) pan = 1.0;

    /* Constant power panning */
    double angle = (pan + 1.0) * M_PI / 4.0;
    double left_gain = cos(angle);
    double right_gain = sin(angle);

    hala_audio_buffer_t* output;

    if (buffer->metadata.channels == 1) {
        /* Mono to stereo with panning */
        output = hala_audio_buffer_create(
            buffer->metadata.sample_rate, 2,
            buffer->metadata.num_frames,
            buffer->metadata.sample_format
        );
        if (!output) return NULL;

        const double* in = (const double*)buffer->data->data;
        double* out = (double*)output->data->data;

        for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
            out[i] = in[i] * left_gain;
            out[buffer->metadata.num_frames + i] = in[i] * right_gain;
        }
    } else if (buffer->metadata.channels == 2) {
        /* Stereo panning */
        output = hala_audio_buffer_clone(buffer);
        if (!output) return NULL;

        double* out = (double*)output->data->data;

        for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
            out[i] *= left_gain;
            out[buffer->metadata.num_frames + i] *= right_gain;
        }
    } else {
        return NULL;
    }

    return output;
}

/* 3D panning (simplified VBAP for stereo) */
HALA_EXPORT hala_audio_buffer_t* hala_audio_pan_3d(
    const hala_audio_buffer_t* buffer,
    const hala_spherical_position_t* position,
    hala_channel_layout_t output_layout
) {
    if (!buffer || !position) return NULL;

    /* For now, only support stereo output */
    if (output_layout != HALA_CHANNEL_LAYOUT_STEREO) return NULL;

    /* Convert azimuth to stereo pan (-1 to 1) */
    double pan = sin(position->azimuth * M_PI / 180.0);

    /* Apply distance attenuation */
    double distance_gain = 1.0 / (1.0 + position->distance);

    hala_audio_buffer_t* panned = hala_audio_pan_stereo(buffer, pan);
    if (!panned) return NULL;

    /* Apply distance gain */
    double* data = (double*)panned->data->data;
    uint64_t total_samples = panned->metadata.num_frames * panned->metadata.channels;

    for (uint64_t i = 0; i < total_samples; i++) {
        data[i] *= distance_gain;
    }

    return panned;
}

/* Distance attenuation */
HALA_EXPORT hala_audio_buffer_t* hala_audio_apply_distance_attenuation(
    const hala_audio_buffer_t* buffer,
    double distance, double reference_distance, double rolloff_factor
) {
    if (!buffer || distance <= 0.0 || reference_distance <= 0.0) return NULL;

    hala_audio_buffer_t* output = hala_audio_buffer_clone(buffer);
    if (!output) return NULL;

    /* Inverse distance law with rolloff */
    double gain = reference_distance / (reference_distance + rolloff_factor * (distance - reference_distance));

    if (gain < 0.0) gain = 0.0;
    if (gain > 1.0) gain = 1.0;

    double* data = (double*)output->data->data;
    uint64_t total_samples = output->metadata.num_frames * output->metadata.channels;

    for (uint64_t i = 0; i < total_samples; i++) {
        data[i] *= gain;
    }

    return output;
}

/* Doppler effect */
HALA_EXPORT hala_audio_buffer_t* hala_audio_apply_doppler(
    const hala_audio_buffer_t* buffer,
    double source_velocity, double speed_of_sound
) {
    if (!buffer || speed_of_sound <= 0.0) return NULL;

    /* Doppler frequency shift */
    double doppler_factor = speed_of_sound / (speed_of_sound - source_velocity);

    /* Clamp to reasonable range */
    if (doppler_factor < 0.5) doppler_factor = 0.5;
    if (doppler_factor > 2.0) doppler_factor = 2.0;

    /* Apply pitch shift (simplified - would need proper resampling) */
    hala_audio_buffer_t* output = hala_audio_buffer_clone(buffer);
    if (!output) return NULL;

    /* For now, just apply gain based on doppler factor */
    double* data = (double*)output->data->data;
    uint64_t total_samples = output->metadata.num_frames * output->metadata.channels;

    for (uint64_t i = 0; i < total_samples; i++) {
        data[i] *= doppler_factor;
    }

    return output;
}

/* Coordinate conversion */
HALA_EXPORT hala_spherical_position_t hala_cartesian_to_spherical(
    const hala_position_3d_t* cartesian
) {
    hala_spherical_position_t spherical;

    spherical.distance = sqrt(cartesian->x * cartesian->x +
                             cartesian->y * cartesian->y +
                             cartesian->z * cartesian->z);

    if (spherical.distance > 1e-10) {
        spherical.azimuth = atan2(cartesian->x, cartesian->y) * 180.0 / M_PI;
        spherical.elevation = asin(cartesian->z / spherical.distance) * 180.0 / M_PI;
    } else {
        spherical.azimuth = 0.0;
        spherical.elevation = 0.0;
    }

    return spherical;
}

HALA_EXPORT hala_position_3d_t hala_spherical_to_cartesian(
    const hala_spherical_position_t* spherical
) {
    hala_position_3d_t cartesian;

    double azimuth_rad = spherical->azimuth * M_PI / 180.0;
    double elevation_rad = spherical->elevation * M_PI / 180.0;

    double r_horizontal = spherical->distance * cos(elevation_rad);

    cartesian.x = r_horizontal * sin(azimuth_rad);
    cartesian.y = r_horizontal * cos(azimuth_rad);
    cartesian.z = spherical->distance * sin(elevation_rad);

    return cartesian;
}

/* Simple downmix */
HALA_EXPORT hala_audio_buffer_t* hala_audio_downmix(
    const hala_audio_buffer_t* buffer,
    hala_channel_layout_t target_layout
) {
    if (!buffer) return NULL;

    uint16_t target_channels = hala_channel_layout_get_num_channels(target_layout);
    if (target_channels == 0 || target_channels >= buffer->metadata.channels) {
        return hala_audio_buffer_clone(buffer);
    }

    /* Simple downmix to mono or stereo */
    if (target_layout == HALA_CHANNEL_LAYOUT_MONO) {
        hala_audio_buffer_t* mono = hala_audio_buffer_create(
            buffer->metadata.sample_rate, 1,
            buffer->metadata.num_frames,
            buffer->metadata.sample_format
        );
        if (!mono) return NULL;

        const double* in = (const double*)buffer->data->data;
        double* out = (double*)mono->data->data;

        /* Average all channels */
        for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
            double sum = 0.0;
            for (uint16_t ch = 0; ch < buffer->metadata.channels; ch++) {
                sum += in[ch * buffer->metadata.num_frames + i];
            }
            out[i] = sum / buffer->metadata.channels;
        }

        return mono;
    } else if (target_layout == HALA_CHANNEL_LAYOUT_STEREO && buffer->metadata.channels > 2) {
        /* Downmix to stereo */
        hala_audio_buffer_t* stereo = hala_audio_buffer_create(
            buffer->metadata.sample_rate, 2,
            buffer->metadata.num_frames,
            buffer->metadata.sample_format
        );
        if (!stereo) return NULL;

        const double* in = (const double*)buffer->data->data;
        double* out = (double*)stereo->data->data;

        /* Simple downmix: average left channels to left, right channels to right */
        for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
            out[i] = in[i];  /* Left */
            out[buffer->metadata.num_frames + i] = in[buffer->metadata.num_frames + i];  /* Right */

            /* Add center channel to both if present */
            if (buffer->metadata.channels >= 3) {
                double center = in[2 * buffer->metadata.num_frames + i];
                out[i] += center * 0.707;
                out[buffer->metadata.num_frames + i] += center * 0.707;
            }
        }

        return stereo;
    }

    return hala_audio_buffer_clone(buffer);
}

/* Simple upmix */
HALA_EXPORT hala_audio_buffer_t* hala_audio_upmix(
    const hala_audio_buffer_t* buffer,
    hala_channel_layout_t target_layout
) {
    if (!buffer) return NULL;

    uint16_t target_channels = hala_channel_layout_get_num_channels(target_layout);
    if (target_channels == 0 || target_channels <= buffer->metadata.channels) {
        return hala_audio_buffer_clone(buffer);
    }

    /* Simple upmix: duplicate channels */
    if (buffer->metadata.channels == 1 && target_layout == HALA_CHANNEL_LAYOUT_STEREO) {
        return hala_audio_mono_to_stereo(buffer);
    }

    /* For other cases, just clone */
    return hala_audio_buffer_clone(buffer);
}
