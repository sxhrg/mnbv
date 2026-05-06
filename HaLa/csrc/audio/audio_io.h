/**
 * HaLa Audio I/O and Format Support
 *
 * Provides unified audio file I/O for WAV, MP3, FLAC, AAC formats
 * Windows-first implementation with cross-platform compatibility
 */

#ifndef HALA_AUDIO_IO_H
#define HALA_AUDIO_IO_H

#include "hala.h"
#include "hala_array.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Audio format types */
typedef enum {
    HALA_AUDIO_FORMAT_UNKNOWN = 0,
    HALA_AUDIO_FORMAT_WAV,
    HALA_AUDIO_FORMAT_MP3,
    HALA_AUDIO_FORMAT_FLAC,
    HALA_AUDIO_FORMAT_AAC,
    HALA_AUDIO_FORMAT_OGG,
    HALA_AUDIO_FORMAT_OPUS
} hala_audio_format_t;

/* Audio sample format */
typedef enum {
    HALA_AUDIO_SAMPLE_U8 = 0,
    HALA_AUDIO_SAMPLE_S16,
    HALA_AUDIO_SAMPLE_S24,
    HALA_AUDIO_SAMPLE_S32,
    HALA_AUDIO_SAMPLE_F32,
    HALA_AUDIO_SAMPLE_F64
} hala_audio_sample_format_t;

/* Audio metadata */
typedef struct {
    uint32_t sample_rate;
    uint16_t channels;
    uint16_t bits_per_sample;
    hala_audio_sample_format_t sample_format;
    hala_audio_format_t format;
    uint64_t num_frames;
    double duration_seconds;
    char title[256];
    char artist[256];
    char album[256];
} hala_audio_metadata_t;

/* Audio buffer structure */
typedef struct {
    hala_audio_metadata_t metadata;
    hala_array_t* data;  /* Shape: [num_frames, channels] or [channels, num_frames] */
    bool interleaved;
    void* private_data;
} hala_audio_buffer_t;

/* Audio I/O operations */
HALA_EXPORT hala_audio_buffer_t* hala_audio_load(
    const char* filepath,
    int* error_code
);

HALA_EXPORT int hala_audio_save(
    const char* filepath,
    const hala_audio_buffer_t* buffer,
    hala_audio_format_t format,
    int quality  /* 0-100, format-specific */
);

HALA_EXPORT hala_audio_metadata_t* hala_audio_get_metadata(
    const char* filepath,
    int* error_code
);

HALA_EXPORT hala_audio_format_t hala_audio_detect_format(
    const char* filepath
);

/* Buffer management */
HALA_EXPORT hala_audio_buffer_t* hala_audio_buffer_create(
    uint32_t sample_rate,
    uint16_t channels,
    uint64_t num_frames,
    hala_audio_sample_format_t sample_format
);

HALA_EXPORT void hala_audio_buffer_free(hala_audio_buffer_t* buffer);

HALA_EXPORT hala_audio_buffer_t* hala_audio_buffer_clone(
    const hala_audio_buffer_t* buffer
);

/* Format conversion */
HALA_EXPORT hala_audio_buffer_t* hala_audio_convert_sample_format(
    const hala_audio_buffer_t* buffer,
    hala_audio_sample_format_t target_format
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_interleave(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_deinterleave(
    const hala_audio_buffer_t* buffer
);

/* Channel operations */
HALA_EXPORT hala_audio_buffer_t* hala_audio_mono_to_stereo(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_stereo_to_mono(
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT hala_audio_buffer_t* hala_audio_extract_channel(
    const hala_audio_buffer_t* buffer,
    uint16_t channel_index
);

/* Error codes */
#define HALA_AUDIO_SUCCESS           0
#define HALA_AUDIO_ERROR_FILE_NOT_FOUND    -1
#define HALA_AUDIO_ERROR_INVALID_FORMAT    -2
#define HALA_AUDIO_ERROR_UNSUPPORTED       -3
#define HALA_AUDIO_ERROR_DECODE_FAILED     -4
#define HALA_AUDIO_ERROR_ENCODE_FAILED     -5
#define HALA_AUDIO_ERROR_OUT_OF_MEMORY     -6
#define HALA_AUDIO_ERROR_INVALID_PARAMETER -7

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUDIO_IO_H */
