/**
 * HaLa Audio I/O Implementation
 *
 * Core audio file I/O with WAV support (native)
 * MP3/FLAC/AAC support via codec abstraction layer
 */

#include "audio_io.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* WAV file header structures */
#pragma pack(push, 1)
typedef struct {
    char riff[4];
    uint32_t file_size;
    char wave[4];
} wav_header_t;

typedef struct {
    char fmt[4];
    uint32_t chunk_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
} wav_fmt_chunk_t;

typedef struct {
    char data[4];
    uint32_t data_size;
} wav_data_chunk_t;
#pragma pack(pop)

/* Helper: detect format from file extension */
HALA_EXPORT hala_audio_format_t hala_audio_detect_format(const char* filepath) {
    if (!filepath) return HALA_AUDIO_FORMAT_UNKNOWN;

    const char* ext = strrchr(filepath, '.');
    if (!ext) return HALA_AUDIO_FORMAT_UNKNOWN;

    ext++; /* Skip the dot */

    if (strcasecmp(ext, "wav") == 0 || strcasecmp(ext, "wave") == 0) {
        return HALA_AUDIO_FORMAT_WAV;
    } else if (strcasecmp(ext, "mp3") == 0) {
        return HALA_AUDIO_FORMAT_MP3;
    } else if (strcasecmp(ext, "flac") == 0) {
        return HALA_AUDIO_FORMAT_FLAC;
    } else if (strcasecmp(ext, "aac") == 0 || strcasecmp(ext, "m4a") == 0) {
        return HALA_AUDIO_FORMAT_AAC;
    } else if (strcasecmp(ext, "ogg") == 0) {
        return HALA_AUDIO_FORMAT_OGG;
    } else if (strcasecmp(ext, "opus") == 0) {
        return HALA_AUDIO_FORMAT_OPUS;
    }

    return HALA_AUDIO_FORMAT_UNKNOWN;
}

/* Create audio buffer */
HALA_EXPORT hala_audio_buffer_t* hala_audio_buffer_create(
    uint32_t sample_rate,
    uint16_t channels,
    uint64_t num_frames,
    hala_audio_sample_format_t sample_format
) {
    if (channels == 0 || num_frames == 0) return NULL;

    hala_audio_buffer_t* buffer = (hala_audio_buffer_t*)calloc(1, sizeof(hala_audio_buffer_t));
    if (!buffer) return NULL;

    buffer->metadata.sample_rate = sample_rate;
    buffer->metadata.channels = channels;
    buffer->metadata.num_frames = num_frames;
    buffer->metadata.sample_format = sample_format;
    buffer->metadata.duration_seconds = (double)num_frames / sample_rate;
    buffer->interleaved = false;

    /* Create data array: [channels, num_frames] for non-interleaved */
    int64_t shape[2] = { channels, (int64_t)num_frames };
    buffer->data = hala_array_zeros(2, shape, HALA_F64);

    if (!buffer->data) {
        free(buffer);
        return NULL;
    }

    return buffer;
}

/* Free audio buffer */
HALA_EXPORT void hala_audio_buffer_free(hala_audio_buffer_t* buffer) {
    if (!buffer) return;

    if (buffer->data) {
        hala_array_decref(buffer->data);
    }

    if (buffer->private_data) {
        free(buffer->private_data);
    }

    free(buffer);
}

/* Clone audio buffer */
HALA_EXPORT hala_audio_buffer_t* hala_audio_buffer_clone(const hala_audio_buffer_t* buffer) {
    if (!buffer) return NULL;

    hala_audio_buffer_t* clone = (hala_audio_buffer_t*)malloc(sizeof(hala_audio_buffer_t));
    if (!clone) return NULL;

    memcpy(clone, buffer, sizeof(hala_audio_buffer_t));
    clone->private_data = NULL;

    if (buffer->data) {
        clone->data = hala_array_copy(buffer->data);
        if (!clone->data) {
            free(clone);
            return NULL;
        }
    }

    return clone;
}

/* Load WAV file */
static hala_audio_buffer_t* load_wav_file(const char* filepath, int* error_code) {
    FILE* fp = fopen(filepath, "rb");
    if (!fp) {
        if (error_code) *error_code = HALA_AUDIO_ERROR_FILE_NOT_FOUND;
        return NULL;
    }

    wav_header_t header;
    if (fread(&header, sizeof(header), 1, fp) != 1) {
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_FORMAT;
        return NULL;
    }

    if (memcmp(header.riff, "RIFF", 4) != 0 || memcmp(header.wave, "WAVE", 4) != 0) {
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_FORMAT;
        return NULL;
    }

    wav_fmt_chunk_t fmt;
    if (fread(&fmt, sizeof(fmt), 1, fp) != 1) {
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_FORMAT;
        return NULL;
    }

    if (memcmp(fmt.fmt, "fmt ", 4) != 0) {
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_FORMAT;
        return NULL;
    }

    /* Skip extra fmt bytes if present */
    if (fmt.chunk_size > 16) {
        fseek(fp, fmt.chunk_size - 16, SEEK_CUR);
    }

    /* Find data chunk */
    wav_data_chunk_t data_chunk;
    while (fread(&data_chunk, sizeof(data_chunk), 1, fp) == 1) {
        if (memcmp(data_chunk.data, "data", 4) == 0) {
            break;
        }
        fseek(fp, data_chunk.data_size, SEEK_CUR);
    }

    if (memcmp(data_chunk.data, "data", 4) != 0) {
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_FORMAT;
        return NULL;
    }

    uint64_t num_frames = data_chunk.data_size / (fmt.num_channels * (fmt.bits_per_sample / 8));

    hala_audio_sample_format_t sample_format;
    if (fmt.audio_format == 1) { /* PCM */
        switch (fmt.bits_per_sample) {
            case 8:  sample_format = HALA_AUDIO_SAMPLE_U8; break;
            case 16: sample_format = HALA_AUDIO_SAMPLE_S16; break;
            case 24: sample_format = HALA_AUDIO_SAMPLE_S24; break;
            case 32: sample_format = HALA_AUDIO_SAMPLE_S32; break;
            default:
                fclose(fp);
                if (error_code) *error_code = HALA_AUDIO_ERROR_UNSUPPORTED;
                return NULL;
        }
    } else if (fmt.audio_format == 3) { /* IEEE float */
        sample_format = HALA_AUDIO_SAMPLE_F32;
    } else {
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_UNSUPPORTED;
        return NULL;
    }

    hala_audio_buffer_t* buffer = hala_audio_buffer_create(
        fmt.sample_rate, fmt.num_channels, num_frames, sample_format
    );

    if (!buffer) {
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_OUT_OF_MEMORY;
        return NULL;
    }

    buffer->metadata.format = HALA_AUDIO_FORMAT_WAV;
    buffer->metadata.bits_per_sample = fmt.bits_per_sample;

    /* Read and convert audio data */
    double* out = (double*)buffer->data->data;
    size_t bytes_per_sample = fmt.bits_per_sample / 8;
    size_t frame_size = fmt.num_channels * bytes_per_sample;

    uint8_t* frame_buffer = (uint8_t*)malloc(frame_size);
    if (!frame_buffer) {
        hala_audio_buffer_free(buffer);
        fclose(fp);
        if (error_code) *error_code = HALA_AUDIO_ERROR_OUT_OF_MEMORY;
        return NULL;
    }

    for (uint64_t i = 0; i < num_frames; i++) {
        if (fread(frame_buffer, frame_size, 1, fp) != 1) {
            free(frame_buffer);
            hala_audio_buffer_free(buffer);
            fclose(fp);
            if (error_code) *error_code = HALA_AUDIO_ERROR_DECODE_FAILED;
            return NULL;
        }

        /* Convert to normalized float64 [-1.0, 1.0] */
        for (uint16_t ch = 0; ch < fmt.num_channels; ch++) {
            double sample = 0.0;
            uint8_t* ptr = frame_buffer + ch * bytes_per_sample;

            switch (sample_format) {
                case HALA_AUDIO_SAMPLE_U8:
                    sample = (ptr[0] - 128) / 128.0;
                    break;
                case HALA_AUDIO_SAMPLE_S16: {
                    int16_t val = (int16_t)(ptr[0] | (ptr[1] << 8));
                    sample = val / 32768.0;
                    break;
                }
                case HALA_AUDIO_SAMPLE_S24: {
                    int32_t val = (ptr[0] | (ptr[1] << 8) | (ptr[2] << 16));
                    if (val & 0x800000) val |= 0xFF000000; /* Sign extend */
                    sample = val / 8388608.0;
                    break;
                }
                case HALA_AUDIO_SAMPLE_S32: {
                    int32_t val = (int32_t)(ptr[0] | (ptr[1] << 8) | (ptr[2] << 16) | (ptr[3] << 24));
                    sample = val / 2147483648.0;
                    break;
                }
                case HALA_AUDIO_SAMPLE_F32: {
                    float val;
                    memcpy(&val, ptr, sizeof(float));
                    sample = (double)val;
                    break;
                }
                default:
                    break;
            }

            /* Store in non-interleaved format: [channels, frames] */
            out[ch * num_frames + i] = sample;
        }
    }

    free(frame_buffer);
    fclose(fp);

    if (error_code) *error_code = HALA_AUDIO_SUCCESS;
    return buffer;
}

/* Load audio file */
HALA_EXPORT hala_audio_buffer_t* hala_audio_load(const char* filepath, int* error_code) {
    if (!filepath) {
        if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_PARAMETER;
        return NULL;
    }

    hala_audio_format_t format = hala_audio_detect_format(filepath);

    switch (format) {
        case HALA_AUDIO_FORMAT_WAV:
            return load_wav_file(filepath, error_code);

        case HALA_AUDIO_FORMAT_MP3:
        case HALA_AUDIO_FORMAT_FLAC:
        case HALA_AUDIO_FORMAT_AAC:
            /* TODO: Implement codec support */
            if (error_code) *error_code = HALA_AUDIO_ERROR_UNSUPPORTED;
            return NULL;

        default:
            if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_FORMAT;
            return NULL;
    }
}

/* Save WAV file */
static int save_wav_file(const char* filepath, const hala_audio_buffer_t* buffer) {
    if (!filepath || !buffer || !buffer->data) {
        return HALA_AUDIO_ERROR_INVALID_PARAMETER;
    }

    FILE* fp = fopen(filepath, "wb");
    if (!fp) {
        return HALA_AUDIO_ERROR_FILE_NOT_FOUND;
    }

    uint16_t bits_per_sample = 16; /* Default to 16-bit PCM */
    uint16_t audio_format = 1; /* PCM */
    uint32_t byte_rate = buffer->metadata.sample_rate * buffer->metadata.channels * (bits_per_sample / 8);
    uint16_t block_align = buffer->metadata.channels * (bits_per_sample / 8);
    uint32_t data_size = (uint32_t)(buffer->metadata.num_frames * block_align);

    /* Write RIFF header */
    wav_header_t header;
    memcpy(header.riff, "RIFF", 4);
    header.file_size = 36 + data_size;
    memcpy(header.wave, "WAVE", 4);
    fwrite(&header, sizeof(header), 1, fp);

    /* Write fmt chunk */
    wav_fmt_chunk_t fmt;
    memcpy(fmt.fmt, "fmt ", 4);
    fmt.chunk_size = 16;
    fmt.audio_format = audio_format;
    fmt.num_channels = buffer->metadata.channels;
    fmt.sample_rate = buffer->metadata.sample_rate;
    fmt.byte_rate = byte_rate;
    fmt.block_align = block_align;
    fmt.bits_per_sample = bits_per_sample;
    fwrite(&fmt, sizeof(fmt), 1, fp);

    /* Write data chunk header */
    wav_data_chunk_t data_chunk;
    memcpy(data_chunk.data, "data", 4);
    data_chunk.data_size = data_size;
    fwrite(&data_chunk, sizeof(data_chunk), 1, fp);

    /* Write audio data */
    const double* in = (const double*)buffer->data->data;

    for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
        for (uint16_t ch = 0; ch < buffer->metadata.channels; ch++) {
            /* Get sample from non-interleaved format */
            double sample = in[ch * buffer->metadata.num_frames + i];

            /* Clamp to [-1.0, 1.0] */
            if (sample > 1.0) sample = 1.0;
            if (sample < -1.0) sample = -1.0;

            /* Convert to 16-bit PCM */
            int16_t pcm_sample = (int16_t)(sample * 32767.0);
            fwrite(&pcm_sample, sizeof(int16_t), 1, fp);
        }
    }

    fclose(fp);
    return HALA_AUDIO_SUCCESS;
}

/* Save audio file */
HALA_EXPORT int hala_audio_save(
    const char* filepath,
    const hala_audio_buffer_t* buffer,
    hala_audio_format_t format,
    int quality
) {
    if (!filepath || !buffer) {
        return HALA_AUDIO_ERROR_INVALID_PARAMETER;
    }

    switch (format) {
        case HALA_AUDIO_FORMAT_WAV:
            return save_wav_file(filepath, buffer);

        case HALA_AUDIO_FORMAT_MP3:
        case HALA_AUDIO_FORMAT_FLAC:
        case HALA_AUDIO_FORMAT_AAC:
            /* TODO: Implement codec support */
            return HALA_AUDIO_ERROR_UNSUPPORTED;

        default:
            return HALA_AUDIO_ERROR_INVALID_FORMAT;
    }
}

/* Get metadata without loading full file */
HALA_EXPORT hala_audio_metadata_t* hala_audio_get_metadata(const char* filepath, int* error_code) {
    if (!filepath) {
        if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_PARAMETER;
        return NULL;
    }

    hala_audio_format_t format = hala_audio_detect_format(filepath);

    if (format == HALA_AUDIO_FORMAT_WAV) {
        FILE* fp = fopen(filepath, "rb");
        if (!fp) {
            if (error_code) *error_code = HALA_AUDIO_ERROR_FILE_NOT_FOUND;
            return NULL;
        }

        wav_header_t header;
        wav_fmt_chunk_t fmt;

        if (fread(&header, sizeof(header), 1, fp) != 1 ||
            fread(&fmt, sizeof(fmt), 1, fp) != 1) {
            fclose(fp);
            if (error_code) *error_code = HALA_AUDIO_ERROR_INVALID_FORMAT;
            return NULL;
        }

        hala_audio_metadata_t* metadata = (hala_audio_metadata_t*)calloc(1, sizeof(hala_audio_metadata_t));
        if (!metadata) {
            fclose(fp);
            if (error_code) *error_code = HALA_AUDIO_ERROR_OUT_OF_MEMORY;
            return NULL;
        }

        metadata->sample_rate = fmt.sample_rate;
        metadata->channels = fmt.num_channels;
        metadata->bits_per_sample = fmt.bits_per_sample;
        metadata->format = HALA_AUDIO_FORMAT_WAV;

        fclose(fp);

        if (error_code) *error_code = HALA_AUDIO_SUCCESS;
        return metadata;
    }

    if (error_code) *error_code = HALA_AUDIO_ERROR_UNSUPPORTED;
    return NULL;
}

/* Convert sample format */
HALA_EXPORT hala_audio_buffer_t* hala_audio_convert_sample_format(
    const hala_audio_buffer_t* buffer,
    hala_audio_sample_format_t target_format
) {
    /* For now, we always work in F64 internally */
    return hala_audio_buffer_clone(buffer);
}

/* Stereo to mono conversion */
HALA_EXPORT hala_audio_buffer_t* hala_audio_stereo_to_mono(const hala_audio_buffer_t* buffer) {
    if (!buffer || buffer->metadata.channels != 2) return NULL;

    hala_audio_buffer_t* mono = hala_audio_buffer_create(
        buffer->metadata.sample_rate, 1, buffer->metadata.num_frames,
        buffer->metadata.sample_format
    );

    if (!mono) return NULL;

    const double* in = (const double*)buffer->data->data;
    double* out = (double*)mono->data->data;

    for (uint64_t i = 0; i < buffer->metadata.num_frames; i++) {
        out[i] = (in[i] + in[buffer->metadata.num_frames + i]) * 0.5;
    }

    return mono;
}

/* Mono to stereo conversion */
HALA_EXPORT hala_audio_buffer_t* hala_audio_mono_to_stereo(const hala_audio_buffer_t* buffer) {
    if (!buffer || buffer->metadata.channels != 1) return NULL;

    hala_audio_buffer_t* stereo = hala_audio_buffer_create(
        buffer->metadata.sample_rate, 2, buffer->metadata.num_frames,
        buffer->metadata.sample_format
    );

    if (!stereo) return NULL;

    const double* in = (const double*)buffer->data->data;
    double* out = (double*)stereo->data->data;

    /* Copy mono to both channels */
    memcpy(out, in, buffer->metadata.num_frames * sizeof(double));
    memcpy(out + buffer->metadata.num_frames, in, buffer->metadata.num_frames * sizeof(double));

    return stereo;
}

/* Extract single channel */
HALA_EXPORT hala_audio_buffer_t* hala_audio_extract_channel(
    const hala_audio_buffer_t* buffer,
    uint16_t channel_index
) {
    if (!buffer || channel_index >= buffer->metadata.channels) return NULL;

    hala_audio_buffer_t* mono = hala_audio_buffer_create(
        buffer->metadata.sample_rate, 1, buffer->metadata.num_frames,
        buffer->metadata.sample_format
    );

    if (!mono) return NULL;

    const double* in = (const double*)buffer->data->data;
    double* out = (double*)mono->data->data;

    memcpy(out, in + channel_index * buffer->metadata.num_frames,
           buffer->metadata.num_frames * sizeof(double));

    return mono;
}
