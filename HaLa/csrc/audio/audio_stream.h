/**
 * HaLa Real-time Audio Stream Processing
 *
 * Low-latency audio streaming with ring buffers
 * Windows WASAPI/ASIO support for professional audio
 */

#ifndef HALA_AUDIO_STREAM_H
#define HALA_AUDIO_STREAM_H

#include "audio_io.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Stream callback function type */
typedef int (*hala_audio_stream_callback_t)(
    const double* input,
    double* output,
    uint64_t frame_count,
    void* user_data
);

/* Audio device info */
typedef struct {
    int device_id;
    char name[256];
    uint16_t max_input_channels;
    uint16_t max_output_channels;
    uint32_t default_sample_rate;
    double default_low_latency;
    double default_high_latency;
    bool is_default_input;
    bool is_default_output;
} hala_audio_device_info_t;

/* Stream parameters */
typedef struct {
    int input_device_id;
    int output_device_id;
    uint16_t input_channels;
    uint16_t output_channels;
    uint32_t sample_rate;
    uint32_t frames_per_buffer;
    hala_audio_stream_callback_t callback;
    void* user_data;
} hala_audio_stream_params_t;

/* Audio stream handle */
typedef struct hala_audio_stream hala_audio_stream_t;

/* Device enumeration */
HALA_EXPORT int hala_audio_get_device_count(void);

HALA_EXPORT const hala_audio_device_info_t* hala_audio_get_device_info(int device_id);

HALA_EXPORT int hala_audio_get_default_input_device(void);

HALA_EXPORT int hala_audio_get_default_output_device(void);

/* Stream management */
HALA_EXPORT hala_audio_stream_t* hala_audio_stream_open(
    const hala_audio_stream_params_t* params,
    int* error_code
);

HALA_EXPORT void hala_audio_stream_close(hala_audio_stream_t* stream);

HALA_EXPORT int hala_audio_stream_start(hala_audio_stream_t* stream);

HALA_EXPORT int hala_audio_stream_stop(hala_audio_stream_t* stream);

HALA_EXPORT bool hala_audio_stream_is_active(const hala_audio_stream_t* stream);

HALA_EXPORT double hala_audio_stream_get_latency(const hala_audio_stream_t* stream);

HALA_EXPORT uint64_t hala_audio_stream_get_time(const hala_audio_stream_t* stream);

/* Ring buffer for lock-free audio streaming */
typedef struct hala_ring_buffer hala_ring_buffer_t;

HALA_EXPORT hala_ring_buffer_t* hala_ring_buffer_create(
    uint64_t capacity,
    uint16_t channels
);

HALA_EXPORT void hala_ring_buffer_free(hala_ring_buffer_t* rb);

HALA_EXPORT uint64_t hala_ring_buffer_write(
    hala_ring_buffer_t* rb,
    const double* data,
    uint64_t frames
);

HALA_EXPORT uint64_t hala_ring_buffer_read(
    hala_ring_buffer_t* rb,
    double* data,
    uint64_t frames
);

HALA_EXPORT uint64_t hala_ring_buffer_available_read(const hala_ring_buffer_t* rb);

HALA_EXPORT uint64_t hala_ring_buffer_available_write(const hala_ring_buffer_t* rb);

HALA_EXPORT void hala_ring_buffer_clear(hala_ring_buffer_t* rb);

/* Audio recorder */
typedef struct hala_audio_recorder hala_audio_recorder_t;

HALA_EXPORT hala_audio_recorder_t* hala_audio_recorder_create(
    int device_id,
    uint32_t sample_rate,
    uint16_t channels,
    uint32_t buffer_size_frames
);

HALA_EXPORT void hala_audio_recorder_free(hala_audio_recorder_t* recorder);

HALA_EXPORT int hala_audio_recorder_start(hala_audio_recorder_t* recorder);

HALA_EXPORT int hala_audio_recorder_stop(hala_audio_recorder_t* recorder);

HALA_EXPORT hala_audio_buffer_t* hala_audio_recorder_get_buffer(
    hala_audio_recorder_t* recorder
);

/* Audio player */
typedef struct hala_audio_player hala_audio_player_t;

HALA_EXPORT hala_audio_player_t* hala_audio_player_create(
    int device_id,
    uint32_t sample_rate,
    uint16_t channels
);

HALA_EXPORT void hala_audio_player_free(hala_audio_player_t* player);

HALA_EXPORT int hala_audio_player_play(
    hala_audio_player_t* player,
    const hala_audio_buffer_t* buffer
);

HALA_EXPORT int hala_audio_player_stop(hala_audio_player_t* player);

HALA_EXPORT bool hala_audio_player_is_playing(const hala_audio_player_t* player);

#ifdef __cplusplus
}
#endif

#endif /* HALA_AUDIO_STREAM_H */
