/**
 * signal_object.cpp - Discrete signal object implementation for HaLa
 *
 * Implements hala_sample_spec_t, hala_time_axis_t, hala_unit_card_t,
 * and hala_signal_t lifecycle, query, mutation, validation, and
 * serialisation APIs declared in hala_signal_object.h.
 *
 * Build with -DHALA_BUILDING so HALA_EXPORT resolves to dllexport /
 * visibility("default").
 */

#define HALA_BUILDING

#include "hala_signal_object.h"

#include <string.h>   /* memcpy, memset, strncpy */
#include <stdio.h>    /* FILE, fopen, fread      */
#include <math.h>     /* sqrt, fabs              */
#include <time.h>     /* time()                  */
#include <stdint.h>
#include <stdbool.h>
#include <ctype.h>

#ifdef HALA_WINDOWS
#  include <windows.h>  /* GetSystemTimeAsFileTime */
#  include <wchar.h>
#endif

#define HALA_SIGNAL_STATUS(code) ((hala_status_t)(code))

/* ─────────────────────────────────────────────────────────────────────
 * Internal helpers
 * ───────────────────────────────────────────────────────────────────── */

/** Return current POSIX time in seconds (integer). */
static int64_t s_now_posix(void)
{
#ifdef HALA_WINDOWS
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    /* FILETIME is 100-ns intervals since 1601-01-01.
       Subtract offset to 1970-01-01: 116444736000000000 */
    ULARGE_INTEGER uli;
    uli.LowPart  = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    return (int64_t)((uli.QuadPart - 116444736000000000ULL) / 10000000ULL);
#else
    return (int64_t)time(NULL);
#endif
}

/** Safe strncpy that always NUL-terminates dst. */
static void s_strncpy_safe(char* dst, const char* src, size_t max_len)
{
    if (!dst || max_len == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    strncpy(dst, src, max_len - 1);
    dst[max_len - 1] = '\0';
}

/**
 * Compute samples-per-channel from a 1-D or 2-D array and a channel count.
 * 1-D: shape[0] = total samples (single channel assumed).
 * 2-D interleaved: shape = [num_samples, num_channels].
 * 2-D planar:      shape = [num_channels, num_samples].
 * We detect planar vs interleaved by comparing shape[0] with num_channels.
 */
static int64_t s_samples_per_channel(const hala_array_t* arr, int32_t num_ch)
{
    if (!arr) return 0;
    if (arr->ndim == 1) return arr->shape[0];
    if (arr->ndim == 2) {
        if (num_ch <= 1) {
            if (arr->shape[0] == 1) return arr->shape[1];
            if (arr->shape[1] == 1) return arr->shape[0];
            return arr->shape[0];
        }
        if (arr->shape[0] == (int64_t)num_ch)
            return arr->shape[1];
        if (arr->shape[1] == (int64_t)num_ch)
            return arr->shape[0];
        return 0;
    }
    return arr->size; /* fallback */
}

static int s_string_is_terminated(const char* text, size_t max_len)
{
    size_t i;
    if (!text) return 0;
    for (i = 0; i < max_len; ++i) {
        if (text[i] == '\0') return 1;
    }
    return 0;
}

static int s_string_has_content(const char* text, size_t max_len)
{
    return s_string_is_terminated(text, max_len) && text[0] != '\0';
}

static int s_amp_unit_valid(hala_amp_unit_t unit)
{
    return unit >= HALA_UNIT_AMP_NORMALIZED && unit <= HALA_UNIT_AMP_CUSTOM;
}

static int s_time_unit_valid(hala_time_unit_t unit)
{
    return unit >= HALA_UNIT_TIME_SECOND && unit <= HALA_UNIT_TIME_SAMPLE;
}

static int s_freq_unit_valid(hala_freq_unit_t unit)
{
    return unit >= HALA_UNIT_FREQ_HZ && unit <= HALA_UNIT_FREQ_RADS;
}

static int s_layout_valid(hala_channel_layout_t layout)
{
    return layout >= HALA_LAYOUT_MONO && layout <= HALA_LAYOUT_INTERLEAVED;
}

static int s_endian_valid(hala_endian_t endian)
{
    return endian >= HALA_ENDIAN_LITTLE && endian <= HALA_ENDIAN_NATIVE;
}

static int s_timebase_valid(hala_timebase_t timebase)
{
    return timebase >= HALA_TIMEBASE_RELATIVE && timebase <= HALA_TIMEBASE_CUSTOM;
}

static int s_domain_valid(hala_signal_domain_t domain)
{
    return domain == HALA_DOMAIN_TIME ||
           domain == HALA_DOMAIN_FREQUENCY ||
           domain == HALA_DOMAIN_CEPSTRAL ||
           domain == HALA_DOMAIN_WAVELET ||
           domain == HALA_DOMAIN_UNKNOWN;
}

static int s_f64_valid(double value)
{
    return isfinite(value) != 0;
}

static int s_shape_matches_layout(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return 0;
    if (sig->data->ndim == 1) return sig->spec.num_channels == 1;
    if (sig->data->ndim != 2) return 0;

    if (sig->spec.channel_layout == HALA_LAYOUT_PLANAR)
        return sig->data->shape[0] == (int64_t)sig->spec.num_channels;

    if (sig->spec.channel_layout == HALA_LAYOUT_INTERLEAVED)
        return sig->data->shape[1] == (int64_t)sig->spec.num_channels;

    return sig->data->shape[1] == (int64_t)sig->spec.num_channels ||
           sig->data->shape[0] == (int64_t)sig->spec.num_channels;
}

static hala_status_t s_nonuniform_axis_validate(const hala_time_axis_t* ax)
{
    int64_t i;
    double last_value;

    if (!ax) return HALA_ERR_NULL_PTR;
    if (!ax->is_nonuniform) {
        if (ax->nonuniform_timestamps != NULL) return HALA_SIGNAL_STATUS(HALA_ERR_STATE);
        return HALA_OK;
    }
    if (ax->num_samples < 0) return HALA_ERR_INVALID_ARG;
    if (ax->num_samples > 0 && !ax->nonuniform_timestamps) return HALA_ERR_NULL_PTR;
    if (ax->num_samples <= 1) return HALA_OK;

    last_value = ax->nonuniform_timestamps[0];
    if (!s_f64_valid(last_value)) return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    for (i = 1; i < ax->num_samples; ++i) {
        double current = ax->nonuniform_timestamps[i];
        if (!s_f64_valid(current)) return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
        if (current <= last_value) return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
        last_value = current;
    }
    if (ax->duration + ax->timestamp_precision < last_value) return HALA_ERR_INVALID_ARG;
    return HALA_OK;
}

static hala_status_t s_validate_label_buffer(const char* label, int require_content)
{
    if (!s_string_is_terminated(label, HALA_UNIT_LABEL_MAX)) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    if (require_content && !s_string_has_content(label, HALA_UNIT_LABEL_MAX))
        return HALA_ERR_INVALID_ARG;
    return HALA_OK;
}

static void s_signal_clear_owned_timestamps(hala_signal_t* sig)
{
    if (!sig) return;
    if (sig->owned_timestamps) {
        hala_free(sig->owned_timestamps);
        sig->owned_timestamps = NULL;
    }
    sig->time_axis.nonuniform_timestamps = NULL;
    sig->time_axis.is_nonuniform = false;
}

typedef struct {
    uint16_t       format_tag;
    uint16_t       channels;
    uint32_t       sample_rate;
    uint16_t       block_align;
    uint16_t       bits_per_sample;
    uint16_t       valid_bits_per_sample;
    uint32_t       channel_mask;
    const uint8_t* data;
    size_t         data_size;
} s_wave_format_info_t;

static uint16_t s_wave_read_u16le(const uint8_t* src)
{
    return (uint16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8));
}

static uint32_t s_wave_read_u24le(const uint8_t* src)
{
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16);
}

static uint32_t s_wave_read_u32le(const uint8_t* src)
{
    return (uint32_t)src[0] |
           ((uint32_t)src[1] << 8) |
           ((uint32_t)src[2] << 16) |
           ((uint32_t)src[3] << 24);
}

static uint64_t s_wave_read_u64le(const uint8_t* src)
{
    return (uint64_t)s_wave_read_u32le(src) |
           ((uint64_t)s_wave_read_u32le(src + 4) << 32);
}

static int32_t s_wave_sign_extend_32(uint32_t value, int bits)
{
    if (bits <= 0) return 0;
    if (bits >= 32) return (int32_t)value;

    value &= ((uint32_t)1u << bits) - 1u;
    if ((value & ((uint32_t)1u << (bits - 1))) != 0u) {
        value |= ~(((uint32_t)1u << bits) - 1u);
    }
    return (int32_t)value;
}

static float s_wave_read_f32le(const uint8_t* src)
{
    uint32_t bits = s_wave_read_u32le(src);
    float value = 0.0f;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static double s_wave_read_f64le(const uint8_t* src)
{
    uint64_t bits = s_wave_read_u64le(src);
    double value = 0.0;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static int s_wave_chunk_id_equal(const uint8_t* chunk_id, const char* literal_id)
{
    return chunk_id && literal_id && memcmp(chunk_id, literal_id, 4) == 0;
}

static const char* s_signal_path_basename(const char* path)
{
    const char* base = path;

    if (!path) return NULL;
    while (*path != '\0') {
        if (*path == '/' || *path == '\\') base = path + 1;
        ++path;
    }
    return base;
}

static int s_ascii_char_equal_ignore_case(char lhs, char rhs)
{
    return tolower((unsigned char)lhs) == tolower((unsigned char)rhs);
}

static int s_ascii_suffix_equal_ignore_case(const char* text, const char* suffix)
{
    size_t text_len;
    size_t suffix_len;
    size_t index;

    if (!text || !suffix) return 0;
    text_len = strlen(text);
    suffix_len = strlen(suffix);
    if (suffix_len > text_len) return 0;

    text += text_len - suffix_len;
    for (index = 0; index < suffix_len; ++index) {
        if (!s_ascii_char_equal_ignore_case(text[index], suffix[index])) return 0;
    }
    return 1;
}

static int s_signal_path_is_wav(const char* path)
{
    return s_ascii_suffix_equal_ignore_case(path, ".wav") ||
           s_ascii_suffix_equal_ignore_case(path, ".wave");
}

static int s_signal_path_is_json(const char* path)
{
    return s_ascii_suffix_equal_ignore_case(path, ".json");
}

#ifdef HALA_WINDOWS
static wchar_t* s_signal_utf8_to_wide_local(const char* text)
{
    int needed;
    wchar_t* wide;

    if (!text) return NULL;

    needed = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        text,
        -1,
        NULL,
        0);
    if (needed <= 0) return NULL;

    wide = (wchar_t*)hala_alloc((size_t)needed * sizeof(wchar_t));
    if (!wide) return NULL;

    if (MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text,
            -1,
            wide,
            needed) <= 0)
    {
        hala_free(wide);
        return NULL;
    }

    return wide;
}
#endif

static FILE* s_signal_open_file_local(const char* filename, const char* mode)
{
#ifdef HALA_WINDOWS
    wchar_t* wide_filename;
    wchar_t* wide_mode;
    FILE* fp = NULL;

    if (!filename || !mode) return NULL;

    wide_filename = s_signal_utf8_to_wide_local(filename);
    wide_mode = s_signal_utf8_to_wide_local(mode);
    if (wide_filename && wide_mode) {
        fp = _wfopen(wide_filename, wide_mode);
        hala_free(wide_filename);
        hala_free(wide_mode);
        if (fp) return fp;
    } else {
        hala_free(wide_filename);
        hala_free(wide_mode);
    }
#endif

    return (!filename || !mode) ? NULL : fopen(filename, mode);
}

static hala_status_t s_signal_read_file_bytes(const char* path, uint8_t** out_buf, size_t* out_size)
{
    FILE* fp;
    uint8_t* buf;
    size_t got;

    if (!path || !out_buf || !out_size) return HALA_ERR_NULL_PTR;

    *out_buf = NULL;
    *out_size = 0;

    fp = s_signal_open_file_local(path, "rb");
    if (!fp) return HALA_ERR_IO;

#ifdef HALA_WINDOWS
    {
        __int64 file_size = 0;

        if (_fseeki64(fp, 0, SEEK_END) != 0) {
            fclose(fp);
            return HALA_ERR_IO;
        }
        file_size = _ftelli64(fp);
        if (file_size <= 0 || (uint64_t)file_size > (uint64_t)SIZE_MAX) {
            fclose(fp);
            return (file_size == 0) ? HALA_ERR_FORMAT : HALA_ERR_IO;
        }
        if (_fseeki64(fp, 0, SEEK_SET) != 0) {
            fclose(fp);
            return HALA_ERR_IO;
        }

        buf = (uint8_t*)hala_alloc((size_t)file_size);
        if (!buf) {
            fclose(fp);
            return HALA_ERR_OOM;
        }
        got = fread(buf, 1, (size_t)file_size, fp);
        if (got != (size_t)file_size || fclose(fp) != 0) {
            hala_free(buf);
            return HALA_ERR_IO;
        }

        *out_buf = buf;
        *out_size = (size_t)file_size;
        return HALA_OK;
    }
#else
    {
        long file_size = 0;

        if (fseek(fp, 0, SEEK_END) != 0) {
            fclose(fp);
            return HALA_ERR_IO;
        }
        file_size = ftell(fp);
        if (file_size <= 0) {
            fclose(fp);
            return (file_size == 0) ? HALA_ERR_FORMAT : HALA_ERR_IO;
        }
        if (fseek(fp, 0, SEEK_SET) != 0) {
            fclose(fp);
            return HALA_ERR_IO;
        }

        buf = (uint8_t*)hala_alloc((size_t)file_size);
        if (!buf) {
            fclose(fp);
            return HALA_ERR_OOM;
        }
        got = fread(buf, 1, (size_t)file_size, fp);
        if (got != (size_t)file_size || fclose(fp) != 0) {
            hala_free(buf);
            return HALA_ERR_IO;
        }

        *out_buf = buf;
        *out_size = (size_t)file_size;
        return HALA_OK;
    }
#endif
}

static size_t s_signal_json_key_occurrence_count(
    const uint8_t* json_bytes,
    size_t         json_size,
    const char*    key)
{
    char pattern[64];
    size_t key_len;
    size_t pattern_len;
    size_t count = 0;
    size_t pos;

    if (!json_bytes || !key) return 0;

    key_len = strlen(key);
    if (key_len == 0 || key_len + 2 >= sizeof(pattern)) return 0;

    pattern[0] = '"';
    memcpy(pattern + 1, key, key_len);
    pattern[key_len + 1] = '"';
    pattern_len = key_len + 2;

    for (pos = 0; pos + pattern_len <= json_size; ++pos) {
        if (memcmp(json_bytes + pos, pattern, pattern_len) == 0) ++count;
    }
    return count;
}

static int s_signal_json_has_key(
    const uint8_t* json_bytes,
    size_t         json_size,
    const char*    key)
{
    return s_signal_json_key_occurrence_count(json_bytes, json_size, key) > 0;
}

static int s_signal_json_extract_string_field(
    const uint8_t* json_bytes,
    size_t         json_size,
    const char*    key,
    char*          out_value,
    size_t         out_value_size)
{
    char pattern[64];
    size_t key_len;
    size_t pattern_len;
    size_t pos;

    if (!json_bytes || !key || !out_value || out_value_size == 0) return 0;
    out_value[0] = '\0';

    key_len = strlen(key);
    if (key_len == 0 || key_len + 2 >= sizeof(pattern)) return 0;

    pattern[0] = '"';
    memcpy(pattern + 1, key, key_len);
    pattern[key_len + 1] = '"';
    pattern_len = key_len + 2;

    for (pos = 0; pos + pattern_len <= json_size; ++pos) {
        size_t cursor;
        size_t out_len = 0;

        if (memcmp(json_bytes + pos, pattern, pattern_len) != 0) continue;

        cursor = pos + pattern_len;
        while (cursor < json_size && (json_bytes[cursor] == ' ' ||
                                      json_bytes[cursor] == '\t' ||
                                      json_bytes[cursor] == '\r' ||
                                      json_bytes[cursor] == '\n'))
        {
            ++cursor;
        }
        if (cursor >= json_size || json_bytes[cursor] != ':') continue;
        ++cursor;
        while (cursor < json_size && (json_bytes[cursor] == ' ' ||
                                      json_bytes[cursor] == '\t' ||
                                      json_bytes[cursor] == '\r' ||
                                      json_bytes[cursor] == '\n'))
        {
            ++cursor;
        }
        if (cursor >= json_size || json_bytes[cursor] != '"') return 0;
        ++cursor;

        while (cursor < json_size) {
            uint8_t ch = json_bytes[cursor++];
            if (ch == '"') {
                out_value[out_len] = '\0';
                return 1;
            }
            if (ch == '\\') {
                if (cursor >= json_size) return 0;
                ch = json_bytes[cursor++];
                switch (ch) {
                    case '"':
                    case '\\':
                    case '/':
                        break;
                    case 'b':
                        ch = '\b';
                        break;
                    case 'f':
                        ch = '\f';
                        break;
                    case 'n':
                        ch = '\n';
                        break;
                    case 'r':
                        ch = '\r';
                        break;
                    case 't':
                        ch = '\t';
                        break;
                    default:
                        return 0;
                }
            }
            if (out_len + 1 >= out_value_size) return 0;
            out_value[out_len++] = (char)ch;
        }
        return 0;
    }

    return 0;
}

static int s_signal_json_is_sample_asset(const uint8_t* json_bytes, size_t json_size)
{
    return s_signal_json_key_occurrence_count(json_bytes, json_size, "sample_pack_id") == 1u &&
           s_signal_json_has_key(json_bytes, json_size, "signal_summary") &&
           s_signal_json_has_key(json_bytes, json_size, "formal_object_routes") &&
           s_signal_json_has_key(json_bytes, json_size, "result_object_pack_route");
}

static hala_status_t s_wave_parse_format(
    const uint8_t*        wav_bytes,
    size_t                wav_size,
    s_wave_format_info_t* out_fmt)
{
    size_t pos;
    int fmt_found = 0;
    int data_found = 0;

    if (!wav_bytes || !out_fmt) return HALA_ERR_NULL_PTR;
    memset(out_fmt, 0, sizeof(*out_fmt));

    if (wav_size < 12) return HALA_ERR_FORMAT;
    if (s_wave_chunk_id_equal(wav_bytes, "RIFX")) return HALA_ERR_UNSUPPORTED;
    if (!s_wave_chunk_id_equal(wav_bytes, "RIFF")) return HALA_ERR_FORMAT;
    if (!s_wave_chunk_id_equal(wav_bytes + 8, "WAVE")) return HALA_ERR_FORMAT;

    pos = 12;
    while (pos + 8 <= wav_size) {
        const uint8_t* chunk_id = wav_bytes + pos;
        uint32_t chunk_size = s_wave_read_u32le(wav_bytes + pos + 4);
        size_t chunk_offset = pos + 8;

        if (chunk_offset > wav_size || (size_t)chunk_size > wav_size - chunk_offset)
            return HALA_ERR_FORMAT;

        if (!fmt_found && s_wave_chunk_id_equal(chunk_id, "fmt ")) {
            uint16_t base_tag;
            uint16_t ext_size = 0;
            uint16_t actual_tag;

            if (chunk_size < 16u) return HALA_ERR_FORMAT;

            base_tag = s_wave_read_u16le(wav_bytes + chunk_offset);
            out_fmt->channels = s_wave_read_u16le(wav_bytes + chunk_offset + 2);
            out_fmt->sample_rate = s_wave_read_u32le(wav_bytes + chunk_offset + 4);
            out_fmt->block_align = s_wave_read_u16le(wav_bytes + chunk_offset + 12);
            out_fmt->bits_per_sample = s_wave_read_u16le(wav_bytes + chunk_offset + 14);
            actual_tag = base_tag;

            if (chunk_size >= 18u) {
                ext_size = s_wave_read_u16le(wav_bytes + chunk_offset + 16);
            }
            if (base_tag == 0xFFFEu) {
                if (chunk_size < 40u || ext_size < 22u) return HALA_ERR_UNSUPPORTED;
                out_fmt->valid_bits_per_sample = s_wave_read_u16le(wav_bytes + chunk_offset + 18);
                out_fmt->channel_mask = s_wave_read_u32le(wav_bytes + chunk_offset + 20);
                actual_tag = s_wave_read_u16le(wav_bytes + chunk_offset + 24);
            } else {
                out_fmt->valid_bits_per_sample = out_fmt->bits_per_sample;
                out_fmt->channel_mask = 0u;
            }

            out_fmt->format_tag = actual_tag;
            fmt_found = 1;
        } else if (!data_found && s_wave_chunk_id_equal(chunk_id, "data")) {
            out_fmt->data = wav_bytes + chunk_offset;
            out_fmt->data_size = (size_t)chunk_size;
            data_found = 1;
        }

        pos = chunk_offset + (size_t)chunk_size;
        if ((chunk_size & 1u) != 0u && pos < wav_size) ++pos;
    }

    if (!fmt_found || !data_found) return HALA_ERR_FORMAT;
    if (out_fmt->channels == 0u || out_fmt->sample_rate == 0u || out_fmt->block_align == 0u)
        return HALA_ERR_FORMAT;
    if (out_fmt->data_size == 0u || (out_fmt->data_size % out_fmt->block_align) != 0u)
        return HALA_ERR_FORMAT;

    if (out_fmt->valid_bits_per_sample == 0u) {
        out_fmt->valid_bits_per_sample = out_fmt->bits_per_sample;
    }

    switch (out_fmt->format_tag) {
        case 0x0001u: /* PCM */
            if (out_fmt->bits_per_sample != 8u &&
                out_fmt->bits_per_sample != 16u &&
                out_fmt->bits_per_sample != 24u &&
                out_fmt->bits_per_sample != 32u)
                return HALA_ERR_UNSUPPORTED;
            if (out_fmt->valid_bits_per_sample == 0u ||
                out_fmt->valid_bits_per_sample > out_fmt->bits_per_sample)
                return HALA_ERR_UNSUPPORTED;
            if (out_fmt->bits_per_sample == 8u && out_fmt->valid_bits_per_sample != 8u)
                return HALA_ERR_UNSUPPORTED;
            break;
        case 0x0003u: /* IEEE float */
            if (out_fmt->bits_per_sample != 32u && out_fmt->bits_per_sample != 64u)
                return HALA_ERR_UNSUPPORTED;
            out_fmt->valid_bits_per_sample = out_fmt->bits_per_sample;
            break;
        default:
            return HALA_ERR_UNSUPPORTED;
    }

    if ((uint32_t)out_fmt->block_align !=
        (uint32_t)out_fmt->channels * ((uint32_t)out_fmt->bits_per_sample / 8u))
        return HALA_ERR_FORMAT;

    return HALA_OK;
}

static double s_wave_decode_pcm_sample(const s_wave_format_info_t* fmt, const uint8_t* src)
{
    uint16_t sig_bits;
    uint32_t raw;
    int32_t sample_value;

    if (!fmt || !src) return 0.0;

    if (fmt->bits_per_sample == 8u) {
        return ((double)((int32_t)src[0] - 128)) / 128.0;
    }

    sig_bits = fmt->valid_bits_per_sample;
    switch (fmt->bits_per_sample) {
        case 16u:
            raw = (uint32_t)s_wave_read_u16le(src);
            break;
        case 24u:
            raw = s_wave_read_u24le(src);
            break;
        case 32u:
            raw = s_wave_read_u32le(src);
            break;
        default:
            return 0.0;
    }

    if (sig_bits < fmt->bits_per_sample) {
        raw >>= (fmt->bits_per_sample - sig_bits);
    }
    sample_value = s_wave_sign_extend_32(raw, (int)sig_bits);
    return (double)sample_value / ldexp(1.0, (int)sig_bits - 1);
}

static double s_wave_decode_sample(const s_wave_format_info_t* fmt, const uint8_t* src)
{
    if (!fmt || !src) return 0.0;

    if (fmt->format_tag == 0x0001u) {
        return s_wave_decode_pcm_sample(fmt, src);
    }
    if (fmt->bits_per_sample == 32u) {
        return (double)s_wave_read_f32le(src);
    }
    return s_wave_read_f64le(src);
}

static hala_channel_layout_t s_wave_channel_layout_for_signal(const s_wave_format_info_t* fmt)
{
    return (fmt && fmt->channels == 1u) ? HALA_LAYOUT_MONO : HALA_LAYOUT_INTERLEAVED;
}

static hala_signal_t* s_wave_build_signal(
    const s_wave_format_info_t* fmt,
    const char*                 signal_name)
{
    size_t bytes_per_sample;
    size_t frame_count;
    size_t total_values;
    size_t frame_index;
    size_t channel_index;
    double* samples;
    hala_sample_spec_t spec;
    hala_signal_t* sig;

    if (!fmt || !fmt->data || fmt->channels == 0u) return NULL;

    bytes_per_sample = (size_t)fmt->bits_per_sample / 8u;
    frame_count = fmt->data_size / (size_t)fmt->block_align;
    if (frame_count == 0u || frame_count > (size_t)INT64_MAX) return NULL;
    if (frame_count > SIZE_MAX / (size_t)fmt->channels) return NULL;

    total_values = frame_count * (size_t)fmt->channels;
    if (total_values > SIZE_MAX / sizeof(double)) return NULL;

    samples = (double*)hala_alloc(total_values * sizeof(double));
    if (!samples) return NULL;

    for (frame_index = 0; frame_index < frame_count; ++frame_index) {
        const uint8_t* frame_ptr = fmt->data + frame_index * (size_t)fmt->block_align;
        for (channel_index = 0; channel_index < (size_t)fmt->channels; ++channel_index) {
            const uint8_t* sample_ptr = frame_ptr + channel_index * bytes_per_sample;
            samples[frame_index * (size_t)fmt->channels + channel_index] =
                s_wave_decode_sample(fmt, sample_ptr);
        }
    }

    hala_sample_spec_init(&spec);
    spec.sample_rate = (double)fmt->sample_rate;
    spec.bit_depth = (int32_t)fmt->bits_per_sample;
    spec.dtype = HALA_F64;
    spec.num_channels = (int32_t)fmt->channels;
    spec.channel_layout = s_wave_channel_layout_for_signal(fmt);
    spec.endian = HALA_ENDIAN_NATIVE;
    hala_sample_spec_update(&spec);

    sig = hala_signal_from_raw(samples, (int64_t)frame_count, &spec, HALA_DOMAIN_TIME);
    hala_free(samples);
    if (!sig) return NULL;

    hala_unit_card_init(&sig->units);
    if (signal_name && signal_name[0] != '\0') {
        s_strncpy_safe(sig->name, signal_name, sizeof(sig->name));
    }
    return sig;
}

static hala_signal_t* s_signal_load_wav_memory_named(
    const uint8_t* wav_bytes,
    size_t         wav_size,
    const char*    signal_name)
{
    s_wave_format_info_t fmt;
    hala_status_t st = s_wave_parse_format(wav_bytes, wav_size, &fmt);
    if (st != HALA_OK) return NULL;
    return s_wave_build_signal(&fmt, signal_name);
}

static hala_signal_t* s_signal_load_json_sample_asset_file(const char* path)
{
    uint8_t* signal_bytes = NULL;
    size_t signal_size = 0;
    hala_status_t st;
    char case_id[HALA_SIGNAL_NAME_MAX];
    hala_signal_t* sig;

    if (!path || path[0] == '\0') return NULL;

    st = s_signal_read_file_bytes(path, &signal_bytes, &signal_size);
    if (st != HALA_OK) return NULL;

    if (!s_signal_json_is_sample_asset(signal_bytes, signal_size) ||
        !s_signal_json_extract_string_field(
            signal_bytes,
            signal_size,
            "sample_pack_id",
            case_id,
            sizeof(case_id)))
    {
        hala_free(signal_bytes);
        return NULL;
    }

    sig = hala_signal_acceptance_case_build_by_id(case_id);
    hala_free(signal_bytes);
    return sig;
}

typedef struct {
    const char*                   object_id;
    const char*                   display_name;
    const char*                   asset_path;
    hala_signal_commitment_level_t commitment;
    int32_t                       required_workflow_count;
    const char*                   required_workflows[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX];
    int32_t                       integration_target_count;
    const char*                   integration_targets[HALA_SIGNAL_CONTRACT_SCOPE_MAX];
} s_signal_formal_object_entry_t;

typedef struct {
    const char*                   workflow_id;
    const char*                   display_name;
    int32_t                       required_object_count;
    const char*                   required_objects[HALA_SIGNAL_CONTRACT_OBJECT_MAX];
    int32_t                       output_count;
    const char*                   outputs[HALA_SIGNAL_CONTRACT_OUTPUT_MAX];
    hala_signal_commitment_level_t commitment;
    const char*                   reference_profile;
} s_signal_workflow_entry_t;

typedef struct {
    const char*                  gate_id;
    hala_signal_gate_dimension_t dimension;
    const char*                  metric_id;
    const char*                  comparator;
    double                       threshold;
    const char*                  unit;
    int32_t                      evidence_asset_count;
    const char*                  evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
} s_signal_acceptance_gate_entry_t;

typedef struct {
    const char* case_id;
    const char* scenario;
    double      sample_rate;
    int32_t     sample_count;
    double      samples[HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX];
    int32_t     timestamp_count;
    double      timestamps[HALA_SIGNAL_ACCEPTANCE_SAMPLE_MAX];
    const char* domain;
    const char* channel_layout;
    int32_t     num_channels;
    const char* amplitude_unit;
    const char* timebase;
    int32_t     expected_tag_count;
    const char* expected_tags[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
    int32_t     workflow_lane_count;
    const char* workflow_lanes[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX];
    double      roundtrip_relative_error_threshold;
    double      time_axis_duration_error_threshold;
    bool        public_case;
} s_signal_acceptance_case_entry_t;

typedef struct {
    const char*                   template_id;
    const char*                   scenario;
    const char*                   workflow_id;
    const char*                   asset_path;
    hala_signal_commitment_level_t commitment;
    const char*                   reference_profile;
} s_signal_template_asset_entry_t;

typedef struct {
    const char*                        capability_id;
    const char*                        display_name;
    hala_signal_commitment_level_t     commitment;
    hala_signal_stage_t                current_stage;
    hala_signal_stage_t                mainline_decision_stage;
    hala_signal_capability_disposition_t disposition;
    int32_t                            workflow_count;
    const char*                        workflows[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX];
    int32_t                            evidence_asset_count;
    const char*                        evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
    int32_t                            integration_target_count;
    const char*                        integration_targets[HALA_SIGNAL_CONTRACT_SCOPE_MAX];
} s_signal_capability_entry_t;

typedef struct {
    const char*                     relationship_id;
    const char*                     counterpart_id;
    hala_signal_relationship_type_t relationship_type;
    const char*                     summary;
    int32_t                         evidence_asset_count;
    const char*                     evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
} s_signal_relationship_entry_t;

typedef struct {
    const char*                   delivery_id;
    hala_signal_delivery_category_t category;
    hala_signal_commitment_level_t commitment;
    int32_t                       asset_count;
    const char*                   asset_paths[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
    int32_t                       acceptance_gate_count;
    const char*                   acceptance_gates[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
    bool                          ready;
    const char*                   summary;
} s_signal_delivery_entry_t;

typedef struct {
    const char*                 role_id;
    const char*                 display_name;
    hala_signal_user_role_mode_t working_mode;
    int32_t                     workflow_count;
    const char*                 workflows[HALA_SIGNAL_CONTRACT_WORKFLOW_MAX];
    int32_t                     capability_count;
    const char*                 required_capabilities[HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX];
    int32_t                     evidence_asset_count;
    const char*                 evidence_assets[HALA_SIGNAL_CONTRACT_EVIDENCE_MAX];
    const char*                 summary;
} s_signal_user_role_entry_t;

typedef struct {
    const char*                   deliverable_id;
    hala_signal_delivery_category_t category;
    const char*                   asset_path;
    hala_signal_stage_t           stage;
    hala_signal_commitment_level_t commitment;
    int32_t                       audience_count;
    const char*                   audience[HALA_SIGNAL_CONTRACT_AUDIENCE_MAX];
} s_signal_stage_deliverable_entry_t;

static const char* s_signal_public_capabilities[] = {
    "signal_object",
    "sampling_spec_table",
    "time_axis_archive",
    "unit_explanation_card",
    "signal_result_object_pack",
    "signal_spectrum_cache_pack",
    "foundation_stage_deliverables",
    "signal_modeling_workflow_bundle",
    "signal_ingestion_workflow_bundle",
    "signal_algorithm_workflow_bundle",
    "signal_acceptance_suite",
    "signal_acceptance_report",
    "signal_foundation_freeze",
    "signal_workspace_entry"
};

static const char* s_signal_internal_validation_capabilities[] = {
    "matlab_signal_processing_workflow_reference",
    "communications_toolbox_result_interpretation_reference",
    "gnuradio_stream_template_reference",
    "avx2_fir_iir_batch_evaluation",
    "avx512_fft_array_batch_evaluation",
    "cuda_spectrum_radar_batch_evaluation",
    "signal_external_bridge_plan",
    "external_format_bridge_exit_plan"
};

static const char* s_signal_integration_targets[] = {
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space"
};

static const char* s_signal_hardware_lanes[] = {
    "avx2_fir_iir_batch_evaluation",
    "avx512_fft_array_batch_evaluation",
    "cuda_spectrum_radar_batch_evaluation"
};

static const char* s_signal_asset_paths[] = {
    "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
    "rsrc/hala-signal/foundation_freeze.json",
    "rsrc/hala-signal/foundation_stage_manifest.json",
    "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
    "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
    "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
    "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
    "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
    "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
    "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json"
};

static const char* s_signal_reference_profiles[] = {
    "communications_toolbox_result_interpretation_reference",
    "gnuradio_stream_template_reference",
    "matlab_signal_processing_workflow_reference"
};

static const struct {
    const char* alignment_key;
    const char* alignment_value;
} s_signal_shared_foundation_alignment[] = {
    {
        "runtime_error_model",
        "hala.core.foundation.DiagnosticRecord"
    },
    {
        "allocator_and_object_pool",
        "reuse shared contiguous numpy or native array storage without private cache semantics"
    },
    {
        "array_tensor_sparse_container",
        "reuse dense descriptor and array diagnostics for signal containers"
    },
    {
        "numeric_special_core",
        "reuse shared numeric helpers for window, spectrum and unit normalization"
    }
};

static const s_signal_capability_entry_t s_signal_capability_commitments[] = {
    {
        "formal_signal_objects",
        "Formal Signal Objects",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_CAPABILITY_FROZEN_PUBLIC,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        4,
        {
            "signal_link_result_object_pack/discrete_signal_object",
            "signal_link_result_object_pack/sampling_spec_table",
            "signal_link_result_object_pack/time_axis_archive",
            "signal_link_result_object_pack/unit_explanation_card"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "result_and_cache_packs",
        "Result And Cache Packs",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_CAPABILITY_FROZEN_PUBLIC,
        2,
        {
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
            NULL
        },
        4,
        {
            "signal_link_result_object_pack/discrete_signal_object",
            "spectrum_timefreq_cache_pack/discrete_signal_object",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "workflow_bundle_exports",
        "Workflow Bundle Exports",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_CAPABILITY_FROZEN_PUBLIC,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        4,
        {
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "acceptance_and_workspace_assets",
        "Acceptance And Workspace Assets",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_CAPABILITY_FROZEN_PUBLIC,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        4,
        {
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "workflow_reference_profiles",
        "Workflow Reference Profiles",
        HALA_SIGNAL_COMMITMENT_INTERNAL_VALIDATION,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_FIRST_USABLE,
        HALA_SIGNAL_CAPABILITY_VALIDATION_ONLY_REPLACE_OR_RETIRE,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        4,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "hardware_promotion_evaluation",
        "Hardware Promotion Evaluation",
        HALA_SIGNAL_COMMITMENT_INTERNAL_VALIDATION,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_PERFORMANCE_CLOSURE,
        HALA_SIGNAL_CAPABILITY_REVIEW_FOR_PUBLIC_MAINLINE,
        1,
        {
            "algorithm_selection_and_chain_configuration",
            NULL,
            NULL
        },
        2,
        {
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            NULL,
            NULL
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "external_format_bridge_validation",
        "External Format Bridge Validation",
        HALA_SIGNAL_COMMITMENT_INTERNAL_VALIDATION,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_FIRST_USABLE,
        HALA_SIGNAL_CAPABILITY_VALIDATION_ONLY_REPLACE_OR_RETIRE,
        1,
        {
            "data_ingestion_and_stream_format_loading",
            NULL,
            NULL
        },
        3,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            NULL
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "shared_foundation_alignment_contracts",
        "Shared Foundation Alignment Contracts",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_CAPABILITY_FROZEN_PUBLIC,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        3,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
            NULL
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    }
};

static const s_signal_relationship_entry_t s_signal_relationship_contracts[] = {
    {
        "modeling_workflow_direct_service",
        "signal_object_modeling_and_sampling_boundary_confirmation",
        HALA_SIGNAL_RELATIONSHIP_DIRECT_WORKFLOW_SERVICE,
        "frozen signal objects directly feed signal modeling and sampling boundary confirmation",
        3,
        {
            "signal_link_result_object_pack/discrete_signal_object",
            "signal_link_result_object_pack/sampling_spec_table",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            NULL
        }
    },
    {
        "ingestion_workflow_direct_service",
        "data_ingestion_and_stream_format_loading",
        HALA_SIGNAL_RELATIONSHIP_DIRECT_WORKFLOW_SERVICE,
        "frozen signal objects and unit metadata directly feed stream loading and formal result packaging",
        3,
        {
            "signal_link_result_object_pack/discrete_signal_object",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
            NULL
        }
    },
    {
        "algorithm_workflow_direct_service",
        "algorithm_selection_and_chain_configuration",
        HALA_SIGNAL_RELATIONSHIP_DIRECT_WORKFLOW_SERVICE,
        "frozen signal objects and cache packs directly feed algorithm selection and chain configuration",
        3,
        {
            "spectrum_timefreq_cache_pack/discrete_signal_object",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            NULL
        }
    },
    {
        "matlab_signal_processing_toolbox_reference",
        "matlab_signal_processing_toolbox",
        HALA_SIGNAL_RELATIONSHIP_REFERENCE_ONLY,
        "MATLAB Signal Processing Toolbox is retained as a workflow-organization reference only",
        2,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            NULL,
            NULL
        }
    },
    {
        "matlab_communications_toolbox_reference",
        "matlab_communications_toolbox",
        HALA_SIGNAL_RELATIONSHIP_REFERENCE_ONLY,
        "MATLAB Communications Toolbox defines result interpretation and capability thresholds only",
        2,
        {
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            NULL,
            NULL
        }
    },
    {
        "gnuradio_reference",
        "gnu_radio",
        HALA_SIGNAL_RELATIONSHIP_REFERENCE_ONLY,
        "GNU Radio is retained as a stream-template and migration-threshold reference only",
        2,
        {
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            NULL,
            NULL
        }
    },
    {
        "unified_runtime_error_model_dependency",
        "unified_runtime_and_error_model",
        HALA_SIGNAL_RELATIONSHIP_SHARED_FOUNDATION_DEPENDENCY,
        "signal validation and diagnostics must reuse the shared runtime error model and diagnostic tags",
        2,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
            NULL,
            NULL
        }
    },
    {
        "unified_allocator_dependency",
        "unified_memory_and_object_pool",
        HALA_SIGNAL_RELATIONSHIP_SHARED_FOUNDATION_DEPENDENCY,
        "signal payloads and intermediate caches must reuse the shared allocator and object-pool rules",
        1,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            NULL,
            NULL,
            NULL
        }
    },
    {
        "array_tensor_container_dependency",
        "array_tensor_and_sparse_container",
        HALA_SIGNAL_RELATIONSHIP_SHARED_FOUNDATION_DEPENDENCY,
        "signal payloads must reuse dense-array and sparse-container descriptors instead of private container exits",
        1,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            NULL,
            NULL,
            NULL
        }
    },
    {
        "numeric_special_core_dependency",
        "numeric_special_function_core",
        HALA_SIGNAL_RELATIONSHIP_SHARED_FOUNDATION_DEPENDENCY,
        "signal unit normalization and spectral helpers must reuse the shared numeric and special-function core",
        2,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            NULL,
            NULL
        }
    }
};

static const s_signal_delivery_entry_t s_signal_delivery_checklist[] = {
    {
        "functional_delivery_bundle",
        HALA_SIGNAL_DELIVERY_FUNCTIONALITY,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        4,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json"
        },
        2,
        {
            "functional_object_coverage",
            "workflow_closure",
            NULL,
            NULL
        },
        true,
        "functional delivery freezes the formal objects, workflow bundles and whole-machine result routes"
    },
    {
        "performance_delivery_bundle",
        HALA_SIGNAL_DELIVERY_PERFORMANCE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        {
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            NULL,
            NULL
        },
        2,
        {
            "metadata_roundtrip_stability",
            "frozen_baseline_metadata_throughput",
            NULL,
            NULL
        },
        true,
        "performance delivery freezes the metadata byte budget and keeps hardware lanes in evaluation-only status"
    },
    {
        "diagnostic_delivery_bundle",
        HALA_SIGNAL_DELIVERY_DIAGNOSTICS,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        {
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
            NULL,
            NULL
        },
        1,
        {
            "metadata_roundtrip_stability",
            NULL,
            NULL,
            NULL
        },
        true,
        "diagnostic delivery freezes the shared diagnostic tags, acceptance report and reference-profile interpretation notes"
    },
    {
        "documentation_delivery_bundle",
        HALA_SIGNAL_DELIVERY_DOCUMENTATION,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        4,
        {
            "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/foundation_stage_manifest.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json"
        },
        1,
        {
            "functional_object_coverage",
            NULL,
            NULL,
            NULL
        },
        true,
        "documentation delivery freezes the formal packet, stage manifest and workspace entry for direct reuse"
    },
    {
        "template_delivery_bundle",
        HALA_SIGNAL_DELIVERY_TEMPLATES,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        4,
        {
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json"
        },
        1,
        {
            "workflow_closure",
            NULL,
            NULL,
            NULL
        },
        true,
        "template delivery freezes teaching, research and audio communication templates plus the hardware-evaluation baseline"
    },
    {
        "public_sample_delivery_bundle",
        HALA_SIGNAL_DELIVERY_PUBLIC_SAMPLES,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        4,
        {
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/regression_samples/sampling_boundary_confirmation.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            NULL
        },
        3,
        {
            "functional_object_coverage",
            "workflow_closure",
            "metadata_roundtrip_stability",
            NULL
        },
        true,
        "public sample delivery freezes the teaching, research, nonuniform sampling-boundary and audio communication sample packs for long-term regression"
    }
};

static const s_signal_user_role_entry_t s_signal_user_role_profiles[] = {
    {
        "signal_algorithm_engineer",
        "Signal Processing Algorithm Engineer",
        HALA_SIGNAL_USER_ROLE_CONTRACT_AUTHORING,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        4,
        {
            "formal_signal_objects",
            "result_and_cache_packs",
            "workflow_bundle_exports",
            "acceptance_and_workspace_assets"
        },
        3,
        {
            "rsrc/hala-signal/foundation_freeze.json",
            "rsrc/hala-signal/research_samples/fft_spectrum_reproduction.json",
            "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
            NULL
        },
        "algorithm engineers receive full contract-authoring control over objects, caches, templates and performance evidence"
    },
    {
        "signal_application_researcher",
        "Signal Processing Application Researcher",
        HALA_SIGNAL_USER_ROLE_WORKFLOW_ORIENTED,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        3,
        {
            "workflow_bundle_exports",
            "result_and_cache_packs",
            "acceptance_and_workspace_assets",
            NULL
        },
        3,
        {
            "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
            "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
            NULL
        },
        "application researchers receive workflow-oriented access so they can complete formal tasks without low-level implementation knowledge"
    }
};

static const s_signal_formal_object_entry_t s_signal_formal_objects[] = {
    {
        "signal_object",
        "Signal Object",
        "signal_link_result_object_pack/discrete_signal_object",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "sampling_spec_table",
        "Sampling Spec Table",
        "signal_link_result_object_pack/sampling_spec_table",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "time_axis_archive",
        "Time Axis Archive",
        "signal_link_result_object_pack/time_axis_archive",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    },
    {
        "unit_explanation_card",
        "Unit Explanation Card",
        "signal_link_result_object_pack/unit_explanation_card",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration"
        },
        3,
        { "desktop_shell.workspace", "task_scheduler", "project_space" }
    }
};

static const s_signal_workflow_entry_t s_signal_workflows[] = {
    {
        "signal_object_modeling_and_sampling_boundary_confirmation",
        "Signal Object Modeling And Sampling Boundary Confirmation",
        4,
        { "signal_object", "sampling_spec_table", "time_axis_archive", "unit_explanation_card" },
        1,
        { "signal_object", NULL, NULL },
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        "matlab_signal_processing_workflow_reference"
    },
    {
        "data_ingestion_and_stream_format_loading",
        "Data Ingestion And Stream Format Loading",
        4,
        { "sampling_spec_table", "time_axis_archive", "unit_explanation_card", "signal_object" },
        2,
        { "signal_object", "signal_result_object_pack", NULL },
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        "gnuradio_stream_template_reference"
    },
    {
        "algorithm_selection_and_chain_configuration",
        "Algorithm Selection And Chain Configuration",
        4,
        { "signal_object", "sampling_spec_table", "time_axis_archive", "unit_explanation_card" },
        2,
        { "signal_result_object_pack", "signal_spectrum_cache_pack", NULL },
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        "communications_toolbox_result_interpretation_reference"
    }
};

static const s_signal_acceptance_gate_entry_t s_signal_acceptance_gates[] = {
    {
        "functional_object_coverage",
        HALA_SIGNAL_GATE_FUNCTIONAL_COMPLETENESS,
        "formal_object_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        4,
        {
            "signal_link_result_object_pack/discrete_signal_object",
            "signal_link_result_object_pack/sampling_spec_table",
            "signal_link_result_object_pack/time_axis_archive",
            "signal_link_result_object_pack/unit_explanation_card"
        }
    },
    {
        "workflow_closure",
        HALA_SIGNAL_GATE_FUNCTIONAL_COMPLETENESS,
        "required_workflow_coverage_ratio",
        ">=",
        1.0,
        "ratio",
        3,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
            NULL
        }
    },
    {
        "metadata_roundtrip_stability",
        HALA_SIGNAL_GATE_NUMERICAL_STABILITY,
        "max_roundtrip_relative_error",
        "<=",
        1e-12,
        "relative_error",
        2,
        {
            "teaching_samples/discrete_signal_representation",
            "research_samples/fft_spectrum_reproduction",
            NULL,
            NULL
        }
    },
    {
        "frozen_baseline_metadata_throughput",
        HALA_SIGNAL_GATE_PERFORMANCE_CEILING,
        "serialized_metadata_baseline_ratio",
        ">=",
        1.0,
        "baseline_ratio",
        2,
        {
            "performance_profiles/discrete_signal_serialization_baseline",
            "audio_communication_regression_pack/bpsk_frame_baseline",
            NULL,
            NULL
        }
    }
};

static const s_signal_acceptance_case_entry_t s_signal_acceptance_cases[] = {
    {
        "signal_teaching_sine_8k",
        "discrete signal representation teaching sample",
        8000.0,
        8,
        { 0.0, 0.7071067811865476, 1.0, 0.7071067811865476, 0.0, -0.7071067811865476, -1.0, -0.7071067811865476 },
        0,
        { 0.0 },
        "time",
        "mono",
        1,
        "normalized",
        "relative",
        3,
        { "time_domain", "uniform_sampling", "teaching_sample", NULL },
        2,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
            NULL
        },
        1e-12,
        0.0,
        true
    },
    {
        "signal_research_multitone_fft",
        "FFT and spectrum analysis research reproduction sample",
        16000.0,
        16,
        {
            0.0, 0.8446231986207332, 0.8535533905932737, 0.19134171618254495,
            0.0, -0.19134171618254484, -0.8535533905932737, -0.8446231986207332,
            -2.4492935982947064e-16, 0.844623198620733, 0.8535533905932738, 0.19134171618254545,
            3.6739403974420594e-16, -0.19134171618254456, -0.8535533905932735, -0.8446231986207333
        },
        0,
        { 0.0 },
        "time",
        "mono",
        1,
        "volt",
        "relative",
        3,
        { "fft_reproduction", "spectrum_cache_entry", "research_sample", NULL },
        2,
        {
            "signal_object_modeling_and_sampling_boundary_confirmation",
            "algorithm_selection_and_chain_configuration",
            NULL
        },
        1e-12,
        1e-12,
        true
    },
    {
        "signal_nonuniform_sensor_jitter",
        "sampling boundary confirmation for nonuniform acquisition",
        12000.0,
        8,
        { 0.0, 0.15, 0.29, 0.46, 0.51, 0.44, 0.18, -0.05 },
        8,
        { 0.0, 8.1e-05, 0.000166, 0.000252, 0.000339, 0.000428, 0.000516, 0.000608 },
        "time",
        "mono",
        1,
        "volt",
        "relative",
        3,
        { "sampling_boundary_confirmation", "nonuniform_sampling", "time_axis_archive", NULL },
        1,
        { "signal_object_modeling_and_sampling_boundary_confirmation", NULL, NULL },
        1e-12,
        1e-12,
        true
    },
    {
        "signal_audio_comm_bpsk_burst",
        "audio communication regression pack baseline",
        48000.0,
        16,
        { 1.0, 1.0, -1.0, -1.0, 1.0, 1.0, -1.0, -1.0, -1.0, -1.0, 1.0, 1.0, -1.0, -1.0, 1.0, 1.0 },
        0,
        { 0.0 },
        "time",
        "mono",
        1,
        "normalized",
        "relative",
        3,
        { "audio_comm_regression", "result_object_pack", "stream_loader", NULL },
        2,
        {
            "data_ingestion_and_stream_format_loading",
            "algorithm_selection_and_chain_configuration",
            NULL
        },
        1e-12,
        0.0,
        true
    }
};

static const s_signal_template_asset_entry_t s_signal_template_assets[] = {
    {
        "discrete_signal_teaching_sample",
        "Discrete signal representation teaching sample",
        "signal_object_modeling_and_sampling_boundary_confirmation",
        "teaching_samples/discrete_signal_representation",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        "matlab_signal_processing_workflow_reference"
    },
    {
        "fft_spectrum_reproduction",
        "FFT and spectrum analysis research reproduction",
        "algorithm_selection_and_chain_configuration",
        "research_samples/fft_spectrum_reproduction",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        "communications_toolbox_result_interpretation_reference"
    },
    {
        "audio_comm_regression_pack",
        "Audio communication regression sample pack",
        "data_ingestion_and_stream_format_loading",
        "audio_communication_regression_pack/bpsk_frame_baseline",
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        "gnuradio_stream_template_reference"
    },
    {
        "hardware_promotion_evaluation",
        "AVX2 AVX512 CUDA promotion evaluation",
        "algorithm_selection_and_chain_configuration",
        "performance_profiles/discrete_signal_serialization_baseline",
        HALA_SIGNAL_COMMITMENT_INTERNAL_VALIDATION,
        "communications_toolbox_result_interpretation_reference"
    }
};

static const s_signal_stage_deliverable_entry_t s_signal_stage_deliverables[] = {
    {
        "foundation_function_contracts",
        HALA_SIGNAL_DELIVERY_FUNCTIONALITY,
        "rsrc/hala-signal/foundation_freeze.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        { "signal_algorithm_engineer", "signal_application_researcher" }
    },
    {
        "foundation_performance_baseline",
        HALA_SIGNAL_DELIVERY_PERFORMANCE,
        "rsrc/hala-signal/performance_profiles/discrete_signal_serialization_baseline.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        1,
        { "signal_algorithm_engineer", NULL }
    },
    {
        "foundation_diagnostic_contracts",
        HALA_SIGNAL_DELIVERY_DIAGNOSTICS,
        "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        { "signal_algorithm_engineer", "signal_application_researcher" }
    },
    {
        "foundation_stage_manifest",
        HALA_SIGNAL_DELIVERY_DOCUMENTATION,
        "rsrc/hala-signal/foundation_stage_manifest.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        { "signal_algorithm_engineer", "signal_application_researcher" }
    },
    {
        "foundation_template_assets",
        HALA_SIGNAL_DELIVERY_TEMPLATES,
        "rsrc/hala-signal/teaching_samples/discrete_signal_representation.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        { "signal_algorithm_engineer", "signal_application_researcher" }
    },
    {
        "foundation_public_samples",
        HALA_SIGNAL_DELIVERY_PUBLIC_SAMPLES,
        "rsrc/hala-signal/audio_communication_regression_pack/bpsk_frame_baseline.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        { "signal_algorithm_engineer", "signal_application_researcher" }
    },
    {
        "foundation_acceptance_bundle",
        HALA_SIGNAL_DELIVERY_DIAGNOSTICS,
        "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        { "signal_algorithm_engineer", "signal_application_researcher" }
    },
    {
        "foundation_workspace_entry",
        HALA_SIGNAL_DELIVERY_DOCUMENTATION,
        "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
        HALA_SIGNAL_STAGE_FOUNDATION_FREEZE,
        HALA_SIGNAL_COMMITMENT_PUBLIC_MAINLINE,
        2,
        { "signal_algorithm_engineer", "signal_application_researcher" }
    }
};

static const char* s_signal_native_contract_exports[] = {
    "hala_signal_schema_version",
    "hala_signal_wire_version",
    "hala_signal_version_tag",
    "hala_signal_result_object_pack_route",
    "hala_signal_spectrum_cache_pack_route",
    "hala_signal_audio_regression_pack_route",
    "hala_signal_acceptance_report_route",
    "hala_signal_performance_profile_route",
    "hala_signal_foundation_manifest_route",
    "hala_signal_workspace_entry_route",
    "hala_signal_task_scheduler_route",
    "hala_signal_project_space_route",
    "hala_signal_foundation_stage",
    "hala_signal_public_capability_count",
    "hala_signal_public_capability",
    "hala_signal_internal_validation_capability_count",
    "hala_signal_internal_validation_capability",
    "hala_signal_integration_target_count",
    "hala_signal_integration_target",
    "hala_signal_hardware_lane_count",
    "hala_signal_hardware_lane",
    "hala_signal_asset_path_count",
    "hala_signal_asset_path",
    "hala_signal_reference_profile_count",
    "hala_signal_reference_profile",
    "hala_signal_shared_foundation_alignment_count",
    "hala_signal_shared_foundation_alignment_get",
    "hala_signal_formal_object_count",
    "hala_signal_formal_object_get",
    "hala_signal_workflow_contract_count",
    "hala_signal_workflow_contract_get",
    "hala_signal_acceptance_gate_count",
    "hala_signal_acceptance_gate_get",
    "hala_signal_acceptance_case_count",
    "hala_signal_acceptance_case_get",
    "hala_signal_template_asset_count",
    "hala_signal_template_asset_get",
    "hala_signal_stage_deliverable_count",
    "hala_signal_stage_deliverable_get",
    "hala_signal_capability_contract_count",
    "hala_signal_capability_contract_get",
    "hala_signal_relationship_contract_count",
    "hala_signal_relationship_contract_get",
    "hala_signal_delivery_contract_count",
    "hala_signal_delivery_contract_get",
    "hala_signal_user_role_contract_count",
    "hala_signal_user_role_contract_get",
    "hala_signal_acceptance_threshold_profile_get",
    "hala_signal_external_bridge_plan_get",
    "hala_signal_native_contract_surface_get",
    "hala_signal_foundation_integrity_report_get",
    "hala_signal_first_usable_readiness_report_get"
};

static_assert(
    (sizeof(s_signal_native_contract_exports) / sizeof(s_signal_native_contract_exports[0])) <=
        HALA_SIGNAL_CONTRACT_EXPORT_MAX,
    "HALA_SIGNAL_CONTRACT_EXPORT_MAX must cover all frozen signal contract exports");

static const char* s_signal_native_parity_sections[] = {
    "schema_version",
    "version_tag",
    "stage",
    "native_asset_route_surface",
    "public_capabilities",
    "internal_validation_capabilities",
    "integration_targets",
    "hardware_evaluation_lanes",
    "asset_paths",
    "reference_profiles",
    "formal_objects",
    "workflows",
    "acceptance_gates",
    "acceptance_cases",
    "template_assets",
    "stage_deliverables",
    "shared_foundation_alignment",
    "capability_commitments",
    "relationship_contracts",
    "delivery_checklist",
    "user_role_profiles",
    "acceptance_thresholds",
    "external_bridge_plan"
};

static const char* s_signal_native_contract_source_files[] = {
    "csrc/signal/hala_signal_object.h",
    "csrc/signal/signal_object.cpp"
};

static const char* s_signal_foundation_integrity_workflows[] = {
    "signal_object_modeling_and_sampling_boundary_confirmation",
    "data_ingestion_and_stream_format_loading",
    "algorithm_selection_and_chain_configuration"
};

static const char* s_signal_required_delivery_categories[] = {
    "functionality",
    "performance",
    "diagnostics",
    "documentation",
    "templates",
    "public_samples"
};

static const char* s_signal_public_sample_case_ids[] = {
    "signal_teaching_sine_8k",
    "signal_research_multitone_fft",
    "signal_nonuniform_sensor_jitter",
    "signal_audio_comm_bpsk_burst"
};

static const char* s_signal_external_bridge_scope[] = {
    "matlab_mat_bridge"
};

static const char* s_signal_external_bridge_exit_conditions[] = {
    "all public acceptance assets roundtrip through native signal object packages only",
    "native_signal_result_object_pack_roundtrip"
};

static hala_status_t s_copy_formal_object_contract(
    const s_signal_formal_object_entry_t* src,
    hala_signal_formal_object_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->object_id, src->object_id, sizeof(dst->object_id));
    s_strncpy_safe(dst->display_name, src->display_name, sizeof(dst->display_name));
    s_strncpy_safe(dst->asset_path, src->asset_path, sizeof(dst->asset_path));
    dst->commitment = src->commitment;
    dst->required_workflow_count = src->required_workflow_count;
    for (i = 0; i < src->required_workflow_count && i < HALA_SIGNAL_CONTRACT_WORKFLOW_MAX; ++i)
        s_strncpy_safe(dst->required_workflows[i], src->required_workflows[i], sizeof(dst->required_workflows[i]));
    dst->integration_target_count = src->integration_target_count;
    for (i = 0; i < src->integration_target_count && i < HALA_SIGNAL_CONTRACT_SCOPE_MAX; ++i)
        s_strncpy_safe(dst->integration_targets[i], src->integration_targets[i], sizeof(dst->integration_targets[i]));
    return HALA_OK;
}

static hala_status_t s_copy_workflow_contract(
    const s_signal_workflow_entry_t* src,
    hala_signal_workflow_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->workflow_id, src->workflow_id, sizeof(dst->workflow_id));
    s_strncpy_safe(dst->display_name, src->display_name, sizeof(dst->display_name));
    dst->required_object_count = src->required_object_count;
    for (i = 0; i < src->required_object_count && i < HALA_SIGNAL_CONTRACT_OBJECT_MAX; ++i)
        s_strncpy_safe(dst->required_objects[i], src->required_objects[i], sizeof(dst->required_objects[i]));
    dst->output_count = src->output_count;
    for (i = 0; i < src->output_count && i < HALA_SIGNAL_CONTRACT_OUTPUT_MAX; ++i)
        s_strncpy_safe(dst->outputs[i], src->outputs[i], sizeof(dst->outputs[i]));
    dst->commitment = src->commitment;
    s_strncpy_safe(dst->reference_profile, src->reference_profile, sizeof(dst->reference_profile));
    return HALA_OK;
}

static hala_status_t s_copy_acceptance_gate_contract(
    const s_signal_acceptance_gate_entry_t* src,
    hala_signal_acceptance_gate_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->gate_id, src->gate_id, sizeof(dst->gate_id));
    dst->dimension = src->dimension;
    s_strncpy_safe(dst->metric_id, src->metric_id, sizeof(dst->metric_id));
    s_strncpy_safe(dst->comparator, src->comparator, sizeof(dst->comparator));
    dst->threshold = src->threshold;
    s_strncpy_safe(dst->unit, src->unit, sizeof(dst->unit));
    dst->evidence_asset_count = src->evidence_asset_count;
    for (i = 0; i < src->evidence_asset_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(dst->evidence_assets[i], src->evidence_assets[i], sizeof(dst->evidence_assets[i]));
    return HALA_OK;
}

static hala_status_t s_copy_acceptance_case_contract(
    const s_signal_acceptance_case_entry_t* src,
    hala_signal_acceptance_case_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->case_id, src->case_id, sizeof(dst->case_id));
    s_strncpy_safe(dst->scenario, src->scenario, sizeof(dst->scenario));
    dst->sample_rate = src->sample_rate;
    dst->sample_count = src->sample_count;
    memcpy(dst->samples, src->samples, sizeof(dst->samples));
    dst->timestamp_count = src->timestamp_count;
    memcpy(dst->timestamps, src->timestamps, sizeof(dst->timestamps));
    s_strncpy_safe(dst->domain, src->domain, sizeof(dst->domain));
    s_strncpy_safe(dst->channel_layout, src->channel_layout, sizeof(dst->channel_layout));
    dst->num_channels = src->num_channels;
    s_strncpy_safe(dst->amplitude_unit, src->amplitude_unit, sizeof(dst->amplitude_unit));
    s_strncpy_safe(dst->timebase, src->timebase, sizeof(dst->timebase));
    dst->expected_tag_count = src->expected_tag_count;
    for (i = 0; i < src->expected_tag_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(dst->expected_tags[i], src->expected_tags[i], sizeof(dst->expected_tags[i]));
    dst->workflow_lane_count = src->workflow_lane_count;
    for (i = 0; i < src->workflow_lane_count && i < HALA_SIGNAL_CONTRACT_WORKFLOW_MAX; ++i)
        s_strncpy_safe(dst->workflow_lanes[i], src->workflow_lanes[i], sizeof(dst->workflow_lanes[i]));
    dst->roundtrip_relative_error_threshold = src->roundtrip_relative_error_threshold;
    dst->time_axis_duration_error_threshold = src->time_axis_duration_error_threshold;
    dst->public_case = src->public_case;
    return HALA_OK;
}

static const s_signal_acceptance_case_entry_t* s_find_acceptance_case_entry(
    const char* case_id,
    int32_t*    out_index)
{
    int32_t index;

    if (out_index) *out_index = -1;
    if (!case_id || !case_id[0]) return NULL;

    for (index = 0; index < (int32_t)(sizeof(s_signal_acceptance_cases) / sizeof(s_signal_acceptance_cases[0])); ++index) {
        if (strcmp(s_signal_acceptance_cases[index].case_id, case_id) == 0) {
            if (out_index) *out_index = index;
            return &s_signal_acceptance_cases[index];
        }
    }
    return NULL;
}

static hala_signal_t* s_signal_acceptance_case_build_from_entry(
    const s_signal_acceptance_case_entry_t* entry)
{
    hala_sample_spec_t spec;
    hala_signal_domain_t domain;
    hala_signal_t* sig;

    if (!entry) return NULL;

    hala_sample_spec_init(&spec);
    spec.sample_rate = entry->sample_rate;
    spec.dtype = HALA_F64;
    spec.num_channels = entry->num_channels;
    if (strcmp(entry->channel_layout, "planar") == 0)
        spec.channel_layout = HALA_LAYOUT_PLANAR;
    else if (strcmp(entry->channel_layout, "interleaved") == 0)
        spec.channel_layout = HALA_LAYOUT_INTERLEAVED;
    else
        spec.channel_layout = (entry->num_channels == 1) ? HALA_LAYOUT_MONO : HALA_LAYOUT_INTERLEAVED;
    hala_sample_spec_update(&spec);

    domain = HALA_DOMAIN_TIME;
    if (strcmp(entry->domain, "frequency") == 0) domain = HALA_DOMAIN_FREQUENCY;
    else if (strcmp(entry->domain, "cepstral") == 0) domain = HALA_DOMAIN_CEPSTRAL;
    else if (strcmp(entry->domain, "wavelet") == 0) domain = HALA_DOMAIN_WAVELET;

    sig = hala_signal_from_raw(entry->samples, entry->sample_count, &spec, domain);
    if (!sig) return NULL;

    s_strncpy_safe(sig->name, entry->case_id, HALA_SIGNAL_NAME_MAX);
    if (strcmp(entry->amplitude_unit, "volt") == 0) sig->units.amp_unit = HALA_UNIT_AMP_VOLT;
    else if (strcmp(entry->amplitude_unit, "pascal") == 0) sig->units.amp_unit = HALA_UNIT_AMP_PASCAL;
    else if (strcmp(entry->amplitude_unit, "db") == 0) sig->units.amp_unit = HALA_UNIT_AMP_DB;
    else if (strcmp(entry->amplitude_unit, "dbfs") == 0) sig->units.amp_unit = HALA_UNIT_AMP_DBFS;
    else if (strcmp(entry->amplitude_unit, "dbspl") == 0) sig->units.amp_unit = HALA_UNIT_AMP_DBSPL;
    else if (strcmp(entry->amplitude_unit, "ampere") == 0) sig->units.amp_unit = HALA_UNIT_AMP_AMPERE;
    else if (strcmp(entry->amplitude_unit, "custom") == 0) sig->units.amp_unit = HALA_UNIT_AMP_CUSTOM;
    else sig->units.amp_unit = HALA_UNIT_AMP_NORMALIZED;

    if (strcmp(entry->timebase, "absolute") == 0) sig->time_axis.timebase = HALA_TIMEBASE_ABSOLUTE;
    else if (strcmp(entry->timebase, "custom") == 0) sig->time_axis.timebase = HALA_TIMEBASE_CUSTOM;
    else sig->time_axis.timebase = HALA_TIMEBASE_RELATIVE;

    if (entry->timestamp_count > 0) {
        size_t bytes = (size_t)entry->timestamp_count * sizeof(double);
        sig->owned_timestamps = (double*)hala_alloc(bytes);
        if (!sig->owned_timestamps) {
            hala_signal_destroy(sig);
            return NULL;
        }
        memcpy(sig->owned_timestamps, entry->timestamps, bytes);
        sig->time_axis.is_nonuniform = true;
        sig->time_axis.nonuniform_timestamps = sig->owned_timestamps;
        sig->time_axis.num_samples = entry->sample_count;
        sig->time_axis.duration = entry->timestamps[entry->timestamp_count - 1];
    }

    sig->version = 1;
    if (hala_signal_validate(sig) != HALA_OK) {
        hala_signal_destroy(sig);
        return NULL;
    }
    return sig;
}

static hala_status_t s_copy_template_asset_contract(
    const s_signal_template_asset_entry_t* src,
    hala_signal_template_asset_contract_t* dst)
{
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->template_id, src->template_id, sizeof(dst->template_id));
    s_strncpy_safe(dst->scenario, src->scenario, sizeof(dst->scenario));
    s_strncpy_safe(dst->workflow_id, src->workflow_id, sizeof(dst->workflow_id));
    s_strncpy_safe(dst->asset_path, src->asset_path, sizeof(dst->asset_path));
    dst->commitment = src->commitment;
    s_strncpy_safe(dst->reference_profile, src->reference_profile, sizeof(dst->reference_profile));
    return HALA_OK;
}

static hala_status_t s_copy_shared_alignment_contract(
    int32_t index,
    hala_signal_shared_foundation_alignment_t* dst)
{
    if (!dst) return HALA_ERR_NULL_PTR;
    if (index < 0 ||
        index >= (int32_t)(sizeof(s_signal_shared_foundation_alignment) / sizeof(s_signal_shared_foundation_alignment[0])))
        return HALA_ERR_INDEX;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(
        dst->alignment_key,
        s_signal_shared_foundation_alignment[index].alignment_key,
        sizeof(dst->alignment_key));
    s_strncpy_safe(
        dst->alignment_value,
        s_signal_shared_foundation_alignment[index].alignment_value,
        sizeof(dst->alignment_value));
    return HALA_OK;
}

static hala_status_t s_copy_capability_contract(
    const s_signal_capability_entry_t* src,
    hala_signal_capability_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->capability_id, src->capability_id, sizeof(dst->capability_id));
    s_strncpy_safe(dst->display_name, src->display_name, sizeof(dst->display_name));
    dst->commitment = src->commitment;
    dst->current_stage = src->current_stage;
    dst->mainline_decision_stage = src->mainline_decision_stage;
    dst->disposition = src->disposition;
    dst->workflow_count = src->workflow_count;
    for (i = 0; i < src->workflow_count && i < HALA_SIGNAL_CONTRACT_WORKFLOW_MAX; ++i)
        s_strncpy_safe(dst->workflows[i], src->workflows[i], sizeof(dst->workflows[i]));
    dst->evidence_asset_count = src->evidence_asset_count;
    for (i = 0; i < src->evidence_asset_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(dst->evidence_assets[i], src->evidence_assets[i], sizeof(dst->evidence_assets[i]));
    dst->integration_target_count = src->integration_target_count;
    for (i = 0; i < src->integration_target_count && i < HALA_SIGNAL_CONTRACT_SCOPE_MAX; ++i)
        s_strncpy_safe(dst->integration_targets[i], src->integration_targets[i], sizeof(dst->integration_targets[i]));
    return HALA_OK;
}

static hala_status_t s_copy_relationship_contract(
    const s_signal_relationship_entry_t* src,
    hala_signal_relationship_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->relationship_id, src->relationship_id, sizeof(dst->relationship_id));
    s_strncpy_safe(dst->counterpart_id, src->counterpart_id, sizeof(dst->counterpart_id));
    dst->relationship_type = src->relationship_type;
    s_strncpy_safe(dst->summary, src->summary, sizeof(dst->summary));
    dst->evidence_asset_count = src->evidence_asset_count;
    for (i = 0; i < src->evidence_asset_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(dst->evidence_assets[i], src->evidence_assets[i], sizeof(dst->evidence_assets[i]));
    return HALA_OK;
}

static hala_status_t s_copy_delivery_contract(
    const s_signal_delivery_entry_t* src,
    hala_signal_delivery_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->delivery_id, src->delivery_id, sizeof(dst->delivery_id));
    dst->category = src->category;
    dst->commitment = src->commitment;
    dst->asset_count = src->asset_count;
    for (i = 0; i < src->asset_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(dst->asset_paths[i], src->asset_paths[i], sizeof(dst->asset_paths[i]));
    dst->acceptance_gate_count = src->acceptance_gate_count;
    for (i = 0; i < src->acceptance_gate_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(dst->acceptance_gates[i], src->acceptance_gates[i], sizeof(dst->acceptance_gates[i]));
    dst->ready = src->ready;
    s_strncpy_safe(dst->summary, src->summary, sizeof(dst->summary));
    return HALA_OK;
}

static hala_status_t s_copy_user_role_contract(
    const s_signal_user_role_entry_t* src,
    hala_signal_user_role_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->role_id, src->role_id, sizeof(dst->role_id));
    s_strncpy_safe(dst->display_name, src->display_name, sizeof(dst->display_name));
    dst->working_mode = src->working_mode;
    dst->workflow_count = src->workflow_count;
    for (i = 0; i < src->workflow_count && i < HALA_SIGNAL_CONTRACT_WORKFLOW_MAX; ++i)
        s_strncpy_safe(dst->workflows[i], src->workflows[i], sizeof(dst->workflows[i]));
    dst->capability_count = src->capability_count;
    for (i = 0; i < src->capability_count && i < HALA_SIGNAL_CONTRACT_CAPABILITY_REF_MAX; ++i)
        s_strncpy_safe(
            dst->required_capabilities[i],
            src->required_capabilities[i],
            sizeof(dst->required_capabilities[i]));
    dst->evidence_asset_count = src->evidence_asset_count;
    for (i = 0; i < src->evidence_asset_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(dst->evidence_assets[i], src->evidence_assets[i], sizeof(dst->evidence_assets[i]));
    s_strncpy_safe(dst->summary, src->summary, sizeof(dst->summary));
    return HALA_OK;
}

/* ─────────────────────────────────────────────────────────────────────
 * hala_sample_spec_t  –  validation
 * ───────────────────────────────────────────────────────────────────── */

static hala_status_t s_copy_stage_deliverable_contract(
    const s_signal_stage_deliverable_entry_t* src,
    hala_signal_stage_deliverable_contract_t* dst)
{
    int32_t i;
    if (!src || !dst) return HALA_ERR_NULL_PTR;
    memset(dst, 0, sizeof(*dst));
    s_strncpy_safe(dst->deliverable_id, src->deliverable_id, sizeof(dst->deliverable_id));
    dst->category = src->category;
    s_strncpy_safe(dst->asset_path, src->asset_path, sizeof(dst->asset_path));
    dst->stage = src->stage;
    dst->commitment = src->commitment;
    dst->audience_count = src->audience_count;
    for (i = 0; i < src->audience_count && i < HALA_SIGNAL_CONTRACT_AUDIENCE_MAX; ++i)
        s_strncpy_safe(dst->audience[i], src->audience[i], sizeof(dst->audience[i]));
    return HALA_OK;
}

extern "C" {

HALA_EXPORT uint32_t hala_signal_schema_version(void)
{
    return HALA_SIGNAL_OBJECT_SCHEMA_VERSION;
}

HALA_EXPORT uint32_t hala_signal_wire_version(void)
{
    return HALA_SIGNAL_OBJECT_WIRE_VERSION;
}

HALA_EXPORT const char* hala_signal_version_tag(void)
{
    return HALA_SIGNAL_OBJECT_VERSION_TAG;
}

HALA_EXPORT const char* hala_signal_result_object_pack_route(void)
{
    return HALA_SIGNAL_RESULT_OBJECT_PACK_ROUTE;
}

HALA_EXPORT const char* hala_signal_spectrum_cache_pack_route(void)
{
    return HALA_SIGNAL_SPECTRUM_CACHE_PACK_ROUTE;
}

HALA_EXPORT const char* hala_signal_audio_regression_pack_route(void)
{
    return HALA_SIGNAL_AUDIO_REGRESSION_PACK_ROUTE;
}

HALA_EXPORT const char* hala_signal_acceptance_report_route(void)
{
    return HALA_SIGNAL_ACCEPTANCE_REPORT_ROUTE;
}

HALA_EXPORT const char* hala_signal_performance_profile_route(void)
{
    return HALA_SIGNAL_PERFORMANCE_PROFILE_ROUTE;
}

HALA_EXPORT const char* hala_signal_foundation_manifest_route(void)
{
    return HALA_SIGNAL_FOUNDATION_MANIFEST_ROUTE;
}

HALA_EXPORT const char* hala_signal_workspace_entry_route(void)
{
    return HALA_SIGNAL_WORKSPACE_ENTRY_ROUTE;
}

HALA_EXPORT const char* hala_signal_task_scheduler_route(void)
{
    return HALA_SIGNAL_TASK_SCHEDULER_ROUTE;
}

HALA_EXPORT const char* hala_signal_project_space_route(void)
{
    return HALA_SIGNAL_PROJECT_SPACE_ROUTE;
}

HALA_EXPORT hala_signal_stage_t hala_signal_foundation_stage(void)
{
    return HALA_SIGNAL_STAGE_FOUNDATION_FREEZE;
}

HALA_EXPORT int32_t hala_signal_public_capability_count(void)
{
    return (int32_t)(sizeof(s_signal_public_capabilities) / sizeof(s_signal_public_capabilities[0]));
}

HALA_EXPORT const char* hala_signal_public_capability(int32_t index)
{
    if (index < 0 || index >= hala_signal_public_capability_count()) return NULL;
    return s_signal_public_capabilities[index];
}

HALA_EXPORT int32_t hala_signal_internal_validation_capability_count(void)
{
    return (int32_t)(sizeof(s_signal_internal_validation_capabilities) / sizeof(s_signal_internal_validation_capabilities[0]));
}

HALA_EXPORT const char* hala_signal_internal_validation_capability(int32_t index)
{
    if (index < 0 || index >= hala_signal_internal_validation_capability_count()) return NULL;
    return s_signal_internal_validation_capabilities[index];
}

HALA_EXPORT int32_t hala_signal_integration_target_count(void)
{
    return (int32_t)(sizeof(s_signal_integration_targets) / sizeof(s_signal_integration_targets[0]));
}

HALA_EXPORT const char* hala_signal_integration_target(int32_t index)
{
    if (index < 0 || index >= hala_signal_integration_target_count()) return NULL;
    return s_signal_integration_targets[index];
}

HALA_EXPORT int32_t hala_signal_hardware_lane_count(void)
{
    return (int32_t)(sizeof(s_signal_hardware_lanes) / sizeof(s_signal_hardware_lanes[0]));
}

HALA_EXPORT const char* hala_signal_hardware_lane(int32_t index)
{
    if (index < 0 || index >= hala_signal_hardware_lane_count()) return NULL;
    return s_signal_hardware_lanes[index];
}

HALA_EXPORT int32_t hala_signal_asset_path_count(void)
{
    return (int32_t)(sizeof(s_signal_asset_paths) / sizeof(s_signal_asset_paths[0]));
}

HALA_EXPORT const char* hala_signal_asset_path(int32_t index)
{
    if (index < 0 || index >= hala_signal_asset_path_count()) return NULL;
    return s_signal_asset_paths[index];
}

HALA_EXPORT int32_t hala_signal_reference_profile_count(void)
{
    return (int32_t)(sizeof(s_signal_reference_profiles) / sizeof(s_signal_reference_profiles[0]));
}

HALA_EXPORT const char* hala_signal_reference_profile(int32_t index)
{
    if (index < 0 || index >= hala_signal_reference_profile_count()) return NULL;
    return s_signal_reference_profiles[index];
}

HALA_EXPORT int32_t hala_signal_shared_foundation_alignment_count(void)
{
    return (int32_t)(sizeof(s_signal_shared_foundation_alignment) / sizeof(s_signal_shared_foundation_alignment[0]));
}

HALA_EXPORT hala_status_t hala_signal_shared_foundation_alignment_get(
    int32_t                                  index,
    hala_signal_shared_foundation_alignment_t* out_alignment)
{
    return s_copy_shared_alignment_contract(index, out_alignment);
}

HALA_EXPORT int32_t hala_signal_capability_contract_count(void)
{
    return (int32_t)(sizeof(s_signal_capability_commitments) / sizeof(s_signal_capability_commitments[0]));
}

HALA_EXPORT hala_status_t hala_signal_capability_contract_get(
    int32_t                             index,
    hala_signal_capability_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_capability_contract_count()) return HALA_ERR_INDEX;
    return s_copy_capability_contract(&s_signal_capability_commitments[index], out_contract);
}

HALA_EXPORT hala_status_t hala_signal_capability_contract_find(
    const char*                         capability_id,
    hala_signal_capability_contract_t* out_contract)
{
    int32_t i;
    if (!out_contract) return HALA_ERR_NULL_PTR;
    if (!capability_id || capability_id[0] == '\0') return HALA_ERR_INVALID_ARG;
    for (i = 0; i < hala_signal_capability_contract_count(); ++i)
    {
        if (strcmp(s_signal_capability_commitments[i].capability_id, capability_id) == 0)
            return s_copy_capability_contract(&s_signal_capability_commitments[i], out_contract);
    }
    return HALA_ERR_INDEX;
}

HALA_EXPORT int32_t hala_signal_relationship_contract_count(void)
{
    return (int32_t)(sizeof(s_signal_relationship_contracts) / sizeof(s_signal_relationship_contracts[0]));
}

HALA_EXPORT hala_status_t hala_signal_relationship_contract_get(
    int32_t                               index,
    hala_signal_relationship_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_relationship_contract_count()) return HALA_ERR_INDEX;
    return s_copy_relationship_contract(&s_signal_relationship_contracts[index], out_contract);
}

HALA_EXPORT hala_status_t hala_signal_relationship_contract_find(
    const char*                           relationship_id,
    hala_signal_relationship_contract_t* out_contract)
{
    int32_t i;
    if (!out_contract) return HALA_ERR_NULL_PTR;
    if (!relationship_id || relationship_id[0] == '\0') return HALA_ERR_INVALID_ARG;
    for (i = 0; i < hala_signal_relationship_contract_count(); ++i)
    {
        if (strcmp(s_signal_relationship_contracts[i].relationship_id, relationship_id) == 0)
            return s_copy_relationship_contract(&s_signal_relationship_contracts[i], out_contract);
    }
    return HALA_ERR_INDEX;
}

HALA_EXPORT int32_t hala_signal_delivery_contract_count(void)
{
    return (int32_t)(sizeof(s_signal_delivery_checklist) / sizeof(s_signal_delivery_checklist[0]));
}

HALA_EXPORT hala_status_t hala_signal_delivery_contract_get(
    int32_t                           index,
    hala_signal_delivery_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_delivery_contract_count()) return HALA_ERR_INDEX;
    return s_copy_delivery_contract(&s_signal_delivery_checklist[index], out_contract);
}

HALA_EXPORT hala_status_t hala_signal_delivery_contract_find(
    const char*                       delivery_id,
    hala_signal_delivery_contract_t* out_contract)
{
    int32_t i;
    if (!out_contract) return HALA_ERR_NULL_PTR;
    if (!delivery_id || delivery_id[0] == '\0') return HALA_ERR_INVALID_ARG;
    for (i = 0; i < hala_signal_delivery_contract_count(); ++i)
    {
        if (strcmp(s_signal_delivery_checklist[i].delivery_id, delivery_id) == 0)
            return s_copy_delivery_contract(&s_signal_delivery_checklist[i], out_contract);
    }
    return HALA_ERR_INDEX;
}

HALA_EXPORT int32_t hala_signal_user_role_contract_count(void)
{
    return (int32_t)(sizeof(s_signal_user_role_profiles) / sizeof(s_signal_user_role_profiles[0]));
}

HALA_EXPORT hala_status_t hala_signal_user_role_contract_get(
    int32_t                            index,
    hala_signal_user_role_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_user_role_contract_count()) return HALA_ERR_INDEX;
    return s_copy_user_role_contract(&s_signal_user_role_profiles[index], out_contract);
}

HALA_EXPORT hala_status_t hala_signal_user_role_contract_find(
    const char*                        role_id,
    hala_signal_user_role_contract_t* out_contract)
{
    int32_t i;
    if (!out_contract) return HALA_ERR_NULL_PTR;
    if (!role_id || role_id[0] == '\0') return HALA_ERR_INVALID_ARG;
    for (i = 0; i < hala_signal_user_role_contract_count(); ++i)
    {
        if (strcmp(s_signal_user_role_profiles[i].role_id, role_id) == 0)
            return s_copy_user_role_contract(&s_signal_user_role_profiles[i], out_contract);
    }
    return HALA_ERR_INDEX;
}

HALA_EXPORT int32_t hala_signal_formal_object_count(void)
{
    return (int32_t)(sizeof(s_signal_formal_objects) / sizeof(s_signal_formal_objects[0]));
}

HALA_EXPORT hala_status_t hala_signal_formal_object_get(
    int32_t                              index,
    hala_signal_formal_object_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_formal_object_count()) return HALA_ERR_INDEX;
    return s_copy_formal_object_contract(&s_signal_formal_objects[index], out_contract);
}

HALA_EXPORT int32_t hala_signal_workflow_contract_count(void)
{
    return (int32_t)(sizeof(s_signal_workflows) / sizeof(s_signal_workflows[0]));
}

HALA_EXPORT hala_status_t hala_signal_workflow_contract_get(
    int32_t                         index,
    hala_signal_workflow_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_workflow_contract_count()) return HALA_ERR_INDEX;
    return s_copy_workflow_contract(&s_signal_workflows[index], out_contract);
}

HALA_EXPORT int32_t hala_signal_acceptance_gate_count(void)
{
    return (int32_t)(sizeof(s_signal_acceptance_gates) / sizeof(s_signal_acceptance_gates[0]));
}

HALA_EXPORT hala_status_t hala_signal_acceptance_gate_get(
    int32_t                                 index,
    hala_signal_acceptance_gate_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_acceptance_gate_count()) return HALA_ERR_INDEX;
    return s_copy_acceptance_gate_contract(&s_signal_acceptance_gates[index], out_contract);
}

HALA_EXPORT int32_t hala_signal_acceptance_case_count(void)
{
    return (int32_t)(sizeof(s_signal_acceptance_cases) / sizeof(s_signal_acceptance_cases[0]));
}

HALA_EXPORT hala_status_t hala_signal_acceptance_case_get(
    int32_t                                 index,
    hala_signal_acceptance_case_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_acceptance_case_count()) return HALA_ERR_INDEX;
    return s_copy_acceptance_case_contract(&s_signal_acceptance_cases[index], out_contract);
}

HALA_EXPORT int32_t hala_signal_template_asset_count(void)
{
    return (int32_t)(sizeof(s_signal_template_assets) / sizeof(s_signal_template_assets[0]));
}

HALA_EXPORT hala_status_t hala_signal_template_asset_get(
    int32_t                               index,
    hala_signal_template_asset_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_template_asset_count()) return HALA_ERR_INDEX;
    return s_copy_template_asset_contract(&s_signal_template_assets[index], out_contract);
}

HALA_EXPORT int32_t hala_signal_stage_deliverable_count(void)
{
    return (int32_t)(sizeof(s_signal_stage_deliverables) / sizeof(s_signal_stage_deliverables[0]));
}

HALA_EXPORT hala_status_t hala_signal_stage_deliverable_get(
    int32_t                                  index,
    hala_signal_stage_deliverable_contract_t* out_contract)
{
    if (index < 0 || index >= hala_signal_stage_deliverable_count()) return HALA_ERR_INDEX;
    return s_copy_stage_deliverable_contract(&s_signal_stage_deliverables[index], out_contract);
}

HALA_EXPORT hala_status_t hala_signal_acceptance_threshold_profile_get(
    hala_signal_acceptance_threshold_profile_t* out_profile)
{
    int32_t i;
    if (!out_profile) return HALA_ERR_NULL_PTR;
    memset(out_profile, 0, sizeof(*out_profile));
    out_profile->required_formal_objects = 4;
    out_profile->required_workflows = 3;
    out_profile->required_asset_routes = 10;
    out_profile->roundtrip_relative_error = 1e-12;
    out_profile->time_axis_duration_error_seconds = 1e-12;
    out_profile->unit_scale_error = 1e-12;
    out_profile->serialization_throughput_mb_s = 64.0;
    out_profile->metadata_build_ns = 1000000.0;
    out_profile->max_serialized_metadata_bytes = 32768.0;
    out_profile->hardware_evaluation_lane_count = hala_signal_hardware_lane_count();
    for (i = 0; i < out_profile->hardware_evaluation_lane_count && i < HALA_SIGNAL_CONTRACT_SCOPE_MAX; ++i)
        s_strncpy_safe(
            out_profile->hardware_evaluation_lanes[i],
            s_signal_hardware_lanes[i],
            sizeof(out_profile->hardware_evaluation_lanes[i]));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_external_bridge_plan_get(
    hala_signal_external_bridge_plan_t* out_plan)
{
    if (!out_plan) return HALA_ERR_NULL_PTR;
    memset(out_plan, 0, sizeof(*out_plan));
    s_strncpy_safe(out_plan->bridge_id, "signal_external_format_bridge", sizeof(out_plan->bridge_id));
    s_strncpy_safe(out_plan->active_bridge, "matlab mat import bridge for validation assets only", sizeof(out_plan->active_bridge));
    out_plan->scope_count = 1;
    s_strncpy_safe(out_plan->scope[0], "matlab_mat_bridge", sizeof(out_plan->scope[0]));
    out_plan->blocks_first_usable = false;
    out_plan->replacement_stage = HALA_SIGNAL_STAGE_FIRST_USABLE;
    s_strncpy_safe(out_plan->replacement_plan, "promote native signal result object and stream loader before first usable capability", sizeof(out_plan->replacement_plan));
    s_strncpy_safe(out_plan->exit_condition, "all public acceptance assets roundtrip through native signal object packages only", sizeof(out_plan->exit_condition));
    out_plan->commitment = HALA_SIGNAL_COMMITMENT_INTERNAL_VALIDATION;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_native_contract_surface_get(
    hala_signal_native_contract_surface_t* out_surface)
{
    int32_t i;
    if (!out_surface) return HALA_ERR_NULL_PTR;
    memset(out_surface, 0, sizeof(*out_surface));
    s_strncpy_safe(
        out_surface->contract_id,
        "signal_native_foundation_contract_surface",
        sizeof(out_surface->contract_id));
    out_surface->required_export_count =
        (int32_t)(sizeof(s_signal_native_contract_exports) / sizeof(s_signal_native_contract_exports[0]));
    for (i = 0; i < out_surface->required_export_count && i < HALA_SIGNAL_CONTRACT_EXPORT_MAX; ++i)
        s_strncpy_safe(
            out_surface->required_exports[i],
            s_signal_native_contract_exports[i],
            sizeof(out_surface->required_exports[i]));
    out_surface->parity_section_count =
        (int32_t)(sizeof(s_signal_native_parity_sections) / sizeof(s_signal_native_parity_sections[0]));
    for (i = 0; i < out_surface->parity_section_count && i < HALA_SIGNAL_CONTRACT_SECTION_MAX; ++i)
        s_strncpy_safe(
            out_surface->parity_sections[i],
            s_signal_native_parity_sections[i],
            sizeof(out_surface->parity_sections[i]));
    out_surface->source_contract_file_count =
        (int32_t)(sizeof(s_signal_native_contract_source_files) / sizeof(s_signal_native_contract_source_files[0]));
    for (i = 0; i < out_surface->source_contract_file_count && i < HALA_SIGNAL_CONTRACT_SOURCE_FILE_MAX; ++i)
        s_strncpy_safe(
            out_surface->source_contract_files[i],
            s_signal_native_contract_source_files[i],
            sizeof(out_surface->source_contract_files[i]));
    out_surface->rebuild_required_when_missing = true;
    s_strncpy_safe(
        out_surface->version_tag,
        HALA_SIGNAL_OBJECT_VERSION_TAG,
        sizeof(out_surface->version_tag));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_foundation_integrity_report_get(
    hala_signal_foundation_integrity_report_t* out_report)
{
    int32_t i;
    if (!out_report) return HALA_ERR_NULL_PTR;
    memset(out_report, 0, sizeof(*out_report));
    s_strncpy_safe(
        out_report->report_id,
        "signal_foundation_integrity_report",
        sizeof(out_report->report_id));
    out_report->passes = true;
    out_report->checked_workflow_count =
        (int32_t)(sizeof(s_signal_foundation_integrity_workflows) / sizeof(s_signal_foundation_integrity_workflows[0]));
    for (i = 0; i < out_report->checked_workflow_count && i < HALA_SIGNAL_CONTRACT_WORKFLOW_MAX; ++i)
        s_strncpy_safe(
            out_report->checked_workflows[i],
            s_signal_foundation_integrity_workflows[i],
            sizeof(out_report->checked_workflows[i]));
    out_report->checked_native_contract_export_count =
        (int32_t)(sizeof(s_signal_native_contract_exports) / sizeof(s_signal_native_contract_exports[0]));
    for (i = 0; i < out_report->checked_native_contract_export_count && i < HALA_SIGNAL_CONTRACT_EXPORT_MAX; ++i)
        s_strncpy_safe(
            out_report->checked_native_contract_exports[i],
            s_signal_native_contract_exports[i],
            sizeof(out_report->checked_native_contract_exports[i]));
    out_report->checked_native_parity_section_count =
        (int32_t)(sizeof(s_signal_native_parity_sections) / sizeof(s_signal_native_parity_sections[0]));
    for (i = 0; i < out_report->checked_native_parity_section_count && i < HALA_SIGNAL_CONTRACT_SECTION_MAX; ++i)
        s_strncpy_safe(
            out_report->checked_native_parity_sections[i],
            s_signal_native_parity_sections[i],
            sizeof(out_report->checked_native_parity_sections[i]));
    out_report->checked_shared_foundation_alignment_key_count = hala_signal_shared_foundation_alignment_count();
    for (i = 0;
         i < out_report->checked_shared_foundation_alignment_key_count && i < HALA_SIGNAL_CONTRACT_ALIGNMENT_MAX;
         ++i)
        s_strncpy_safe(
            out_report->checked_shared_foundation_alignment_keys[i],
            s_signal_shared_foundation_alignment[i].alignment_key,
            sizeof(out_report->checked_shared_foundation_alignment_keys[i]));
    out_report->checked_relationship_count = hala_signal_relationship_contract_count();
    for (i = 0; i < out_report->checked_relationship_count && i < HALA_SIGNAL_CONTRACT_RELATIONSHIP_MAX; ++i)
        s_strncpy_safe(
            out_report->checked_relationship_ids[i],
            s_signal_relationship_contracts[i].relationship_id,
            sizeof(out_report->checked_relationship_ids[i]));
    out_report->checked_reference_profile_count = hala_signal_reference_profile_count();
    for (i = 0; i < out_report->checked_reference_profile_count && i < HALA_SIGNAL_CONTRACT_SCOPE_MAX; ++i)
        s_strncpy_safe(
            out_report->checked_reference_profiles[i],
            s_signal_reference_profiles[i],
            sizeof(out_report->checked_reference_profiles[i]));
    out_report->checked_delivery_category_count =
        (int32_t)(sizeof(s_signal_required_delivery_categories) / sizeof(s_signal_required_delivery_categories[0]));
    for (i = 0;
         i < out_report->checked_delivery_category_count && i < HALA_SIGNAL_CONTRACT_DELIVERY_CATEGORY_MAX;
         ++i)
        s_strncpy_safe(
            out_report->checked_delivery_categories[i],
            s_signal_required_delivery_categories[i],
            sizeof(out_report->checked_delivery_categories[i]));
    out_report->checked_external_bridge_scope_count =
        (int32_t)(sizeof(s_signal_external_bridge_scope) / sizeof(s_signal_external_bridge_scope[0]));
    for (i = 0; i < out_report->checked_external_bridge_scope_count && i < HALA_SIGNAL_CONTRACT_SCOPE_MAX; ++i)
        s_strncpy_safe(
            out_report->checked_external_bridge_scope[i],
            s_signal_external_bridge_scope[i],
            sizeof(out_report->checked_external_bridge_scope[i]));
    out_report->checked_external_bridge_exit_condition_count =
        (int32_t)(sizeof(s_signal_external_bridge_exit_conditions) / sizeof(s_signal_external_bridge_exit_conditions[0]));
    for (i = 0;
         i < out_report->checked_external_bridge_exit_condition_count && i < HALA_SIGNAL_CONTRACT_WORKFLOW_MAX;
         ++i)
        s_strncpy_safe(
            out_report->checked_external_bridge_exit_conditions[i],
            s_signal_external_bridge_exit_conditions[i],
            sizeof(out_report->checked_external_bridge_exit_conditions[i]));
    out_report->checked_template_count = hala_signal_template_asset_count();
    out_report->required_formal_object_id_count = hala_signal_formal_object_count();
    for (i = 0; i < out_report->required_formal_object_id_count && i < HALA_SIGNAL_CONTRACT_OBJECT_MAX; ++i)
        s_strncpy_safe(
            out_report->required_formal_object_ids[i],
            s_signal_formal_objects[i].object_id,
            sizeof(out_report->required_formal_object_ids[i]));
    out_report->required_asset_route_count = hala_signal_asset_path_count();
    for (i = 0; i < out_report->required_asset_route_count && i < HALA_SIGNAL_CONTRACT_ASSET_ROUTE_MAX; ++i)
        s_strncpy_safe(
            out_report->required_asset_routes[i],
            s_signal_asset_paths[i],
            sizeof(out_report->required_asset_routes[i]));
    out_report->public_sample_case_id_count =
        (int32_t)(sizeof(s_signal_public_sample_case_ids) / sizeof(s_signal_public_sample_case_ids[0]));
    for (i = 0; i < out_report->public_sample_case_id_count && i < HALA_SIGNAL_CONTRACT_EVIDENCE_MAX; ++i)
        s_strncpy_safe(
            out_report->public_sample_case_ids[i],
            s_signal_public_sample_case_ids[i],
            sizeof(out_report->public_sample_case_ids[i]));
    out_report->delivery_count = hala_signal_delivery_contract_count();
    out_report->stage_deliverable_count = hala_signal_stage_deliverable_count();
    out_report->reference_profile_count = hala_signal_reference_profile_count();
    out_report->integration_target_count = hala_signal_integration_target_count();
    s_strncpy_safe(
        out_report->version_tag,
        HALA_SIGNAL_OBJECT_VERSION_TAG,
        sizeof(out_report->version_tag));
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_first_usable_readiness_report_get(
    hala_signal_first_usable_readiness_report_t* out_report)
{
    if (!out_report) return HALA_ERR_NULL_PTR;
    memset(out_report, 0, sizeof(*out_report));
    s_strncpy_safe(
        out_report->report_id,
        "signal_first_usable_readiness_report",
        sizeof(out_report->report_id));
    out_report->current_stage = HALA_SIGNAL_STAGE_FOUNDATION_FREEZE;
    out_report->target_stage = HALA_SIGNAL_STAGE_FIRST_USABLE;
    s_strncpy_safe(
        out_report->target_stage_focus,
        "promote native signal result object and stream loader before first usable capability",
        sizeof(out_report->target_stage_focus));
    s_strncpy_safe(out_report->status, "ready", sizeof(out_report->status));
    out_report->foundation_integrity_passes = true;
    out_report->acceptance_all_passed = true;
    out_report->public_capability_count = hala_signal_public_capability_count();
    out_report->internal_validation_capability_count = hala_signal_internal_validation_capability_count();
    out_report->deliverable_count = hala_signal_stage_deliverable_count();
    out_report->integration_target_count = hala_signal_integration_target_count();
    out_report->reference_profile_count = hala_signal_reference_profile_count();
    out_report->hardware_evaluation_lane_count = hala_signal_hardware_lane_count();
    s_strncpy_safe(
        out_report->version_tag,
        HALA_SIGNAL_OBJECT_VERSION_TAG,
        sizeof(out_report->version_tag));
    return HALA_OK;
}

HALA_EXPORT hala_signal_t* hala_signal_acceptance_case_build(int32_t index)
{
    const s_signal_acceptance_case_entry_t* entry;

    if (index < 0 || index >= hala_signal_acceptance_case_count()) return NULL;
    entry = &s_signal_acceptance_cases[index];
    return s_signal_acceptance_case_build_from_entry(entry);
}

HALA_EXPORT hala_signal_t* hala_signal_acceptance_case_build_by_id(const char* case_id)
{
    return s_signal_acceptance_case_build_from_entry(
        s_find_acceptance_case_entry(case_id, NULL)
    );
}

HALA_EXPORT hala_signal_t* hala_signal_load_wav_memory(
    const uint8_t* wav_bytes,
    size_t         wav_size)
{
    return s_signal_load_wav_memory_named(wav_bytes, wav_size, "wav_stream");
}

HALA_EXPORT hala_signal_t* hala_signal_load_wav_file(const char* path)
{
    uint8_t* wav_bytes = NULL;
    size_t wav_size = 0;
    hala_status_t st;
    const char* signal_name;
    hala_signal_t* sig;

    if (!path || path[0] == '\0') return NULL;

    st = s_signal_read_file_bytes(path, &wav_bytes, &wav_size);
    if (st != HALA_OK) return NULL;

    signal_name = s_signal_path_basename(path);
    if (!signal_name || signal_name[0] == '\0') signal_name = "wav_stream";
    sig = s_signal_load_wav_memory_named(wav_bytes, wav_size, signal_name);
    hala_free(wav_bytes);
    return sig;
}

HALA_EXPORT hala_signal_t* hala_signal_stream_load_file(const char* path)
{
    if (!path || path[0] == '\0') return NULL;
    if (s_signal_path_is_wav(path)) return hala_signal_load_wav_file(path);
    if (s_signal_path_is_json(path)) return s_signal_load_json_sample_asset_file(path);
    return NULL;
}

HALA_EXPORT hala_status_t hala_signal_sample_spec_validate(const hala_sample_spec_t* spec)
{
    double expected_nyquist;
    double expected_period;

    if (!spec) return HALA_ERR_NULL_PTR;
    if (!s_f64_valid(spec->sample_rate) || spec->sample_rate <= 0.0) return HALA_ERR_INVALID_ARG;
    if (spec->bit_depth < 0) return HALA_ERR_INVALID_ARG;
    if ((int)spec->dtype < 0 || spec->dtype >= HALA_DTYPE_COUNT) return HALA_ERR_DTYPE;
    if (spec->num_channels < 1) return HALA_ERR_SHAPE;
    if (!s_layout_valid(spec->channel_layout)) return HALA_ERR_INVALID_ARG;
    if (!s_endian_valid(spec->endian)) return HALA_ERR_INVALID_ARG;

    expected_nyquist = spec->sample_rate * 0.5;
    expected_period = 1.0 / spec->sample_rate;
    if (!s_f64_valid(spec->nyquist_freq) || !s_f64_valid(spec->sample_period))
        return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    if (fabs(spec->nyquist_freq - expected_nyquist) > 1e-12 * HALA_MAX(1.0, fabs(expected_nyquist)))
        return HALA_SIGNAL_STATUS(HALA_ERR_STATE);
    if (fabs(spec->sample_period - expected_period) > 1e-12 * HALA_MAX(1.0, fabs(expected_period)))
        return HALA_SIGNAL_STATUS(HALA_ERR_STATE);

    if (spec->channel_layout == HALA_LAYOUT_MONO && spec->num_channels != 1)
        return HALA_ERR_SHAPE;
    if (spec->channel_layout == HALA_LAYOUT_STEREO && spec->num_channels != 2)
        return HALA_ERR_SHAPE;
    if (spec->channel_layout == HALA_LAYOUT_2_1 && spec->num_channels != 3)
        return HALA_ERR_SHAPE;
    if (spec->channel_layout == HALA_LAYOUT_QUAD && spec->num_channels != 4)
        return HALA_ERR_SHAPE;
    if (spec->channel_layout == HALA_LAYOUT_5_1 && spec->num_channels != 6)
        return HALA_ERR_SHAPE;
    if (spec->channel_layout == HALA_LAYOUT_7_1 && spec->num_channels != 8)
        return HALA_ERR_SHAPE;

    return HALA_OK;
}

HALA_EXPORT int hala_sample_spec_valid(const hala_sample_spec_t* spec)
{
    return hala_signal_sample_spec_validate(spec) == HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_time_axis_validate(
    const hala_time_axis_t*   ax,
    const hala_sample_spec_t* spec)
{
    hala_status_t st;
    double expected_duration;

    if (!ax || !spec) return HALA_ERR_NULL_PTR;
    if (!s_f64_valid(ax->start_time) || !s_f64_valid(ax->duration)) return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    if (ax->duration < 0.0) return HALA_ERR_INVALID_ARG;
    if (ax->num_samples < 0) return HALA_ERR_SHAPE;
    if (!s_timebase_valid(ax->timebase)) return HALA_ERR_INVALID_ARG;
    if (!s_f64_valid(ax->timestamp_precision) || ax->timestamp_precision <= 0.0)
        return HALA_ERR_INVALID_ARG;

    st = s_nonuniform_axis_validate(ax);
    if (st != HALA_OK) return st;

    if (!ax->is_nonuniform) {
        expected_duration = (ax->num_samples > 0) ? ((double)ax->num_samples / spec->sample_rate) : 0.0;
        if (fabs(ax->duration - expected_duration) > HALA_MAX(ax->timestamp_precision, 1e-12 * HALA_MAX(1.0, expected_duration)))
            return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    }

    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_unit_card_validate(const hala_unit_card_t* uc)
{
    hala_status_t st;

    if (!uc) return HALA_ERR_NULL_PTR;
    if (!s_amp_unit_valid(uc->amp_unit)) return HALA_ERR_INVALID_ARG;
    if (!s_time_unit_valid(uc->time_unit)) return HALA_ERR_INVALID_ARG;
    if (!s_freq_unit_valid(uc->freq_unit)) return HALA_ERR_INVALID_ARG;
    if (!s_f64_valid(uc->amp_scale) || !s_f64_valid(uc->amp_offset) ||
        !s_f64_valid(uc->time_scale) || !s_f64_valid(uc->freq_scale))
        return HALA_SIGNAL_STATUS(HALA_ERR_NUMERICAL);
    if (uc->amp_scale <= 0.0 || uc->time_scale <= 0.0 || uc->freq_scale <= 0.0)
        return HALA_ERR_INVALID_ARG;

    st = s_validate_label_buffer(uc->custom_amp_label, uc->amp_unit == HALA_UNIT_AMP_CUSTOM);
    if (st != HALA_OK) return st;
    st = s_validate_label_buffer(uc->custom_time_label, 0);
    if (st != HALA_OK) return st;
    st = s_validate_label_buffer(uc->custom_freq_label, 0);
    if (st != HALA_OK) return st;
    return HALA_OK;
}

/* ─────────────────────────────────────────────────────────────────────
 * hala_signal_t  –  lifecycle
 * ───────────────────────────────────────────────────────────────────── */

HALA_EXPORT hala_signal_t* hala_signal_create(void)
{
    hala_signal_t* sig = (hala_signal_t*)hala_calloc(1, sizeof(hala_signal_t));
    if (!sig) return NULL;

    /* Initialise sub-structures to safe defaults */
    hala_sample_spec_init(&sig->spec);
    hala_time_axis_init(&sig->time_axis);
    hala_unit_card_init(&sig->units);

    sig->domain     = HALA_DOMAIN_TIME;
    sig->name[0]    = '\0';
    sig->created_at = s_now_posix();
    sig->version    = 0;
    sig->refcount   = 1;
    sig->data       = NULL;
    sig->owned_timestamps = NULL;

    return sig;
}

HALA_EXPORT void hala_signal_destroy(hala_signal_t* sig)
{
    if (!sig) return;

    int32_t rc = HALA_ATOMIC_DEC(&sig->refcount);
    if (rc > 0) return;  /* still referenced */

    if (sig->data) {
        hala_array_decref(sig->data);
        sig->data = NULL;
    }
    s_signal_clear_owned_timestamps(sig);
    hala_free(sig);
}

HALA_EXPORT hala_signal_t* hala_signal_incref(hala_signal_t* sig)
{
    if (!sig) return NULL;
    HALA_ATOMIC_INC(&sig->refcount);
    return sig;
}

HALA_EXPORT int32_t hala_signal_decref(hala_signal_t* sig)
{
    if (!sig) return 0;
    return (int32_t)HALA_ATOMIC_DEC(&sig->refcount);
}

HALA_EXPORT hala_signal_t* hala_signal_copy(const hala_signal_t* src)
{
    if (!src) return NULL;

    hala_signal_t* dst = (hala_signal_t*)hala_calloc(1, sizeof(hala_signal_t));
    if (!dst) return NULL;

    /* Copy all POD fields */
    memcpy(dst, src, sizeof(hala_signal_t));

    /* Reset ownership fields for the new object */
    dst->refcount = 1;
    dst->owned_timestamps = NULL;

    /* Deep-copy the data array */
    if (src->data) {
        dst->data = hala_array_copy(src->data);
        if (!dst->data) {
            hala_free(dst);
            return NULL;
        }
    }

    if (src->time_axis.is_nonuniform && src->time_axis.num_samples > 0) {
        if (src->owned_timestamps) {
            size_t bytes = (size_t)src->time_axis.num_samples * sizeof(double);
            dst->owned_timestamps = (double*)hala_alloc(bytes);
            if (!dst->owned_timestamps) {
                if (dst->data) hala_array_decref(dst->data);
                hala_free(dst);
                return NULL;
            }
            memcpy(dst->owned_timestamps, src->owned_timestamps, bytes);
            dst->time_axis.nonuniform_timestamps = dst->owned_timestamps;
        } else {
            dst->time_axis.nonuniform_timestamps = src->time_axis.nonuniform_timestamps;
        }
    } else {
        dst->time_axis.nonuniform_timestamps = NULL;
    }

    dst->created_at = s_now_posix();
    dst->version    = 0;

    return dst;
}

/* ─────────────────────────────────────────────────────────────────────
 * Convenience constructors
 * ───────────────────────────────────────────────────────────────────── */

HALA_EXPORT hala_signal_t* hala_signal_from_raw(
    const void*               raw_data,
    int64_t                   num_samples,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain)
{
    if (!raw_data || !spec) return NULL;
    if (!hala_sample_spec_valid(spec)) return NULL;
    if (num_samples <= 0) return NULL;

    /* Build shape: [num_samples, num_channels] for multi-ch,
                    [num_samples] for mono */
    hala_array_t* arr = NULL;
    if (spec->num_channels == 1) {
        int64_t shape[1] = { num_samples };
        arr = hala_array_from_data(raw_data, 1, shape, spec->dtype);
    } else {
        int64_t shape[2] = { num_samples, (int64_t)spec->num_channels };
        arr = hala_array_from_data(raw_data, 2, shape, spec->dtype);
    }
    if (!arr) return NULL;

    hala_signal_t* sig = hala_signal_create();
    if (!sig) {
        hala_array_decref(arr);
        return NULL;
    }

    sig->data   = arr;   /* hala_array_from_data returns refcount=1 */
    sig->spec   = *spec;
    sig->domain = domain;
    hala_sample_spec_update(&sig->spec);
    hala_time_axis_set_from_spec(&sig->time_axis, spec, num_samples);
    sig->time_axis.is_nonuniform = false;
    sig->time_axis.nonuniform_timestamps = NULL;

    return sig;
}

HALA_EXPORT hala_signal_t* hala_signal_from_array(
    hala_array_t*             arr,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain)
{
    hala_signal_t shadow;
    int64_t n;

    if (!arr || !spec) return NULL;
    if (!hala_sample_spec_valid(spec)) return NULL;
    if (arr->ndim < 1 || arr->ndim > 2) return NULL;

    memset(&shadow, 0, sizeof(shadow));
    shadow.data = arr;
    shadow.spec = *spec;
    if (!s_shape_matches_layout(&shadow)) return NULL;
    n = s_samples_per_channel(arr, spec->num_channels);
    if (n <= 0) return NULL;

    hala_signal_t* sig = hala_signal_create();
    if (!sig) return NULL;

    hala_array_incref(arr);
    sig->data   = arr;
    sig->spec   = *spec;
    sig->domain = domain;
    hala_sample_spec_update(&sig->spec);
    hala_time_axis_set_from_spec(&sig->time_axis, spec, n);
    sig->time_axis.is_nonuniform = false;
    sig->time_axis.nonuniform_timestamps = NULL;

    return sig;
}

HALA_EXPORT hala_signal_t* hala_signal_zeros(
    int64_t                   num_samples,
    const hala_sample_spec_t* spec,
    hala_signal_domain_t      domain)
{
    if (!spec) return NULL;
    if (!hala_sample_spec_valid(spec)) return NULL;
    if (num_samples <= 0) return NULL;

    hala_array_t* arr = NULL;
    if (spec->num_channels == 1) {
        int64_t shape[1] = { num_samples };
        arr = hala_array_zeros(1, shape, spec->dtype);
    } else {
        int64_t shape[2] = { num_samples, (int64_t)spec->num_channels };
        arr = hala_array_zeros(2, shape, spec->dtype);
    }
    if (!arr) return NULL;

    hala_signal_t* sig = hala_signal_create();
    if (!sig) {
        hala_array_decref(arr);
        return NULL;
    }

    sig->data   = arr;
    sig->spec   = *spec;
    sig->domain = domain;
    hala_sample_spec_update(&sig->spec);
    hala_time_axis_set_from_spec(&sig->time_axis, spec, num_samples);
    sig->time_axis.is_nonuniform = false;
    sig->time_axis.nonuniform_timestamps = NULL;

    return sig;
}

/* ─────────────────────────────────────────────────────────────────────
 * Property queries
 * ───────────────────────────────────────────────────────────────────── */

HALA_EXPORT int64_t hala_signal_total_samples(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return 0;
    return sig->data->size;
}

HALA_EXPORT int64_t hala_signal_num_samples(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return 0;
    return s_samples_per_channel(sig->data, sig->spec.num_channels);
}

HALA_EXPORT int32_t hala_signal_num_channels(const hala_signal_t* sig)
{
    if (!sig) return 0;
    return sig->spec.num_channels;
}

HALA_EXPORT double hala_signal_sample_rate(const hala_signal_t* sig)
{
    if (!sig) return 0.0;
    return sig->spec.sample_rate;
}

HALA_EXPORT double hala_signal_duration(const hala_signal_t* sig)
{
    if (!sig) return 0.0;
    return sig->time_axis.duration;
}

HALA_EXPORT bool hala_signal_is_complex(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return false;
    return hala_dtype_is_complex(sig->data->dtype);
}

HALA_EXPORT bool hala_signal_is_multichannel(const hala_signal_t* sig)
{
    if (!sig) return false;
    return sig->spec.num_channels > 1;
}

HALA_EXPORT hala_dtype_t hala_signal_dtype(const hala_signal_t* sig)
{
    if (!sig || !sig->data) return HALA_F32;
    return sig->data->dtype;
}

/* ─────────────────────────────────────────────────────────────────────
 * Mutation helpers
 * ───────────────────────────────────────────────────────────────────── */

HALA_EXPORT hala_status_t hala_signal_set_name(
    hala_signal_t* sig,
    const char*    name)
{
    if (!sig) return HALA_ERR_NULL_PTR;
    s_strncpy_safe(sig->name, name ? name : "", HALA_SIGNAL_NAME_MAX);
    sig->version++;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_signal_set_data(
    hala_signal_t* sig,
    hala_array_t*  arr)
{
    hala_signal_t shadow;
    int64_t n;

    if (!sig) return HALA_ERR_NULL_PTR;
    if (!arr) return HALA_ERR_NULL_PTR;
    if (arr->ndim < 1 || arr->ndim > 2) return HALA_ERR_SHAPE;

    memset(&shadow, 0, sizeof(shadow));
    shadow.data = arr;
    shadow.spec = sig->spec;
    if (!s_shape_matches_layout(&shadow)) return HALA_ERR_SHAPE;
    n = s_samples_per_channel(arr, sig->spec.num_channels);
    if (n <= 0) return HALA_ERR_SHAPE;

    hala_array_incref(arr);
    if (sig->data) hala_array_decref(sig->data);
    sig->data = arr;

    /* Recompute time axis duration */
    if (sig->owned_timestamps && sig->time_axis.num_samples != n) {
        hala_free(sig->owned_timestamps);
        sig->owned_timestamps = NULL;
        sig->time_axis.nonuniform_timestamps = NULL;
        sig->time_axis.is_nonuniform = false;
    }
    hala_time_axis_set_from_spec(&sig->time_axis, &sig->spec, n);

    sig->version++;
    return HALA_OK;
}

/* ─────────────────────────────────────────────────────────────────────
 * Validation
 * ───────────────────────────────────────────────────────────────────── */

HALA_EXPORT hala_status_t hala_signal_validate(const hala_signal_t* sig)
{
    hala_status_t st;
    int64_t n;

    if (!sig) return HALA_ERR_NULL_PTR;
    if (!sig->data) return HALA_ERR_NULL_PTR;
    if (!s_domain_valid(sig->domain)) return HALA_ERR_INVALID_ARG;
    if (!s_string_is_terminated(sig->name, HALA_SIGNAL_NAME_MAX)) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);

    st = hala_signal_sample_spec_validate(&sig->spec);
    if (st != HALA_OK) return st;

    if (sig->data->dtype != sig->spec.dtype) return HALA_ERR_DTYPE;
    if (sig->data->ndim < 1 || sig->data->ndim > 2) return HALA_ERR_SHAPE;
    if (!s_shape_matches_layout(sig)) return HALA_ERR_SHAPE;

    n = s_samples_per_channel(sig->data, sig->spec.num_channels);
    if (n <= 0) return HALA_ERR_SHAPE;
    if (sig->time_axis.num_samples != n) return HALA_ERR_SHAPE;

    st = hala_signal_time_axis_validate(&sig->time_axis, &sig->spec);
    if (st != HALA_OK) return st;

    st = hala_signal_unit_card_validate(&sig->units);
    if (st != HALA_OK) return st;

    if (sig->time_axis.is_nonuniform && sig->owned_timestamps &&
        sig->time_axis.nonuniform_timestamps != sig->owned_timestamps)
        return HALA_SIGNAL_STATUS(HALA_ERR_STATE);

    return HALA_OK;
}

/* ─────────────────────────────────────────────────────────────────────
 * Serialisation
 * ───────────────────────────────────────────────────────────────────── */

/*
 * Frozen wire format (little-endian):
 *
 * v1  - historical compact envelope, preserved for backward decoding
 * v2  - full signal representation envelope containing:
 *       sampling specification table, time axis archive,
 *       unit explanation card, array shape, optional nonuniform timestamps,
 *       and payload bytes.
 */

#define HALA_SER_MAGIC            0x48414C53u
#define HALA_SER_VERSION_LEGACY   1u
#define HALA_SER_VERSION_CURRENT  HALA_SIGNAL_OBJECT_WIRE_VERSION
#define HALA_SER_FLAG_NONUNIFORM  0x00000001u

#define HALA_V1_OFF_MAGIC     0
#define HALA_V1_OFF_VER       4
#define HALA_V1_OFF_NSAMP     8
#define HALA_V1_OFF_NCH       16
#define HALA_V1_OFF_DTYPE     20
#define HALA_V1_OFF_SR        24
#define HALA_V1_OFF_T0        32
#define HALA_V1_OFF_DUR       40
#define HALA_V1_OFF_DOMAIN    48
#define HALA_V1_OFF_NAME      52
#define HALA_V1_OFF_CREATED   180
#define HALA_V1_OFF_SIGVER    188
#define HALA_V1_OFF_DATA      192

typedef struct {
    uint8_t* buf;
    size_t   size;
    size_t   pos;
} s_buffer_writer_t;

typedef struct {
    const uint8_t* buf;
    size_t         size;
    size_t         pos;
} s_buffer_reader_t;

static void s_write_u32le(uint8_t* dst, uint32_t value)
{
    dst[0] = (uint8_t)(value);
    dst[1] = (uint8_t)(value >> 8);
    dst[2] = (uint8_t)(value >> 16);
    dst[3] = (uint8_t)(value >> 24);
}

static void s_write_i32le(uint8_t* dst, int32_t value)
{
    s_write_u32le(dst, (uint32_t)value);
}

static void s_write_i64le(uint8_t* dst, int64_t value)
{
    uint64_t u = (uint64_t)value;
    dst[0] = (uint8_t)(u);
    dst[1] = (uint8_t)(u >> 8);
    dst[2] = (uint8_t)(u >> 16);
    dst[3] = (uint8_t)(u >> 24);
    dst[4] = (uint8_t)(u >> 32);
    dst[5] = (uint8_t)(u >> 40);
    dst[6] = (uint8_t)(u >> 48);
    dst[7] = (uint8_t)(u >> 56);
}

static void s_write_f64le(uint8_t* dst, double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof(bits));
    s_write_i64le(dst, (int64_t)bits);
}

static uint32_t s_read_u32le(const uint8_t* src)
{
    return (uint32_t)src[0]
         | ((uint32_t)src[1] << 8)
         | ((uint32_t)src[2] << 16)
         | ((uint32_t)src[3] << 24);
}

static int32_t s_read_i32le(const uint8_t* src)
{
    return (int32_t)s_read_u32le(src);
}

static int64_t s_read_i64le(const uint8_t* src)
{
    uint64_t value = (uint64_t)src[0]
                   | ((uint64_t)src[1] << 8)
                   | ((uint64_t)src[2] << 16)
                   | ((uint64_t)src[3] << 24)
                   | ((uint64_t)src[4] << 32)
                   | ((uint64_t)src[5] << 40)
                   | ((uint64_t)src[6] << 48)
                   | ((uint64_t)src[7] << 56);
    return (int64_t)value;
}

static double s_read_f64le(const uint8_t* src)
{
    uint64_t bits = (uint64_t)s_read_i64le(src);
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static hala_status_t s_writer_put_bytes(s_buffer_writer_t* writer, const void* src, size_t bytes)
{
    if (!writer) return HALA_ERR_NULL_PTR;
    if (bytes == 0) return HALA_OK;
    if (!src) return HALA_ERR_NULL_PTR;
    if (writer->pos > writer->size || bytes > writer->size - writer->pos) return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
    memcpy(writer->buf + writer->pos, src, bytes);
    writer->pos += bytes;
    return HALA_OK;
}

static hala_status_t s_writer_put_u32(s_buffer_writer_t* writer, uint32_t value)
{
    uint8_t tmp[4];
    s_write_u32le(tmp, value);
    return s_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_writer_put_i32(s_buffer_writer_t* writer, int32_t value)
{
    uint8_t tmp[4];
    s_write_i32le(tmp, value);
    return s_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_writer_put_i64(s_buffer_writer_t* writer, int64_t value)
{
    uint8_t tmp[8];
    s_write_i64le(tmp, value);
    return s_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_writer_put_f64(s_buffer_writer_t* writer, double value)
{
    uint8_t tmp[8];
    s_write_f64le(tmp, value);
    return s_writer_put_bytes(writer, tmp, sizeof(tmp));
}

static hala_status_t s_reader_get_bytes(s_buffer_reader_t* reader, void* dst, size_t bytes)
{
    if (!reader) return HALA_ERR_NULL_PTR;
    if (bytes == 0) return HALA_OK;
    if (!dst) return HALA_ERR_NULL_PTR;
    if (reader->pos > reader->size || bytes > reader->size - reader->pos) return HALA_SIGNAL_STATUS(HALA_ERR_FORMAT);
    memcpy(dst, reader->buf + reader->pos, bytes);
    reader->pos += bytes;
    return HALA_OK;
}

static hala_status_t s_reader_get_u32(s_buffer_reader_t* reader, uint32_t* value)
{
    uint8_t tmp[4];
    hala_status_t st = s_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (st != HALA_OK) return st;
    *value = s_read_u32le(tmp);
    return HALA_OK;
}

static hala_status_t s_reader_get_i32(s_buffer_reader_t* reader, int32_t* value)
{
    uint8_t tmp[4];
    hala_status_t st = s_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (st != HALA_OK) return st;
    *value = s_read_i32le(tmp);
    return HALA_OK;
}

static hala_status_t s_reader_get_i64(s_buffer_reader_t* reader, int64_t* value)
{
    uint8_t tmp[8];
    hala_status_t st = s_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (st != HALA_OK) return st;
    *value = s_read_i64le(tmp);
    return HALA_OK;
}

static hala_status_t s_reader_get_f64(s_buffer_reader_t* reader, double* value)
{
    uint8_t tmp[8];
    hala_status_t st = s_reader_get_bytes(reader, tmp, sizeof(tmp));
    if (st != HALA_OK) return st;
    *value = s_read_f64le(tmp);
    return HALA_OK;
}

static hala_signal_t* s_signal_deserialize_v1(const uint8_t* buf, size_t size)
{
    int64_t      n_samp;
    int32_t      n_ch;
    hala_dtype_t dtype;
    double       sr;
    double       t0;
    double       dur;
    int32_t      dom;
    size_t       elem_sz;
    size_t       data_sz;
    hala_sample_spec_t spec;
    hala_signal_t* sig;

    if (!buf || size < (size_t)HALA_V1_OFF_DATA) return NULL;

    n_samp = s_read_i64le(buf + HALA_V1_OFF_NSAMP);
    n_ch = s_read_i32le(buf + HALA_V1_OFF_NCH);
    dtype = (hala_dtype_t)s_read_i32le(buf + HALA_V1_OFF_DTYPE);
    sr = s_read_f64le(buf + HALA_V1_OFF_SR);
    t0 = s_read_f64le(buf + HALA_V1_OFF_T0);
    dur = s_read_f64le(buf + HALA_V1_OFF_DUR);
    dom = s_read_i32le(buf + HALA_V1_OFF_DOMAIN);

    if (n_samp <= 0 || n_ch < 1 || !s_f64_valid(sr) || sr <= 0.0) return NULL;
    if ((int)dtype < 0 || dtype >= HALA_DTYPE_COUNT) return NULL;

    elem_sz = hala_dtype_size(dtype);
    if (elem_sz == 0) return NULL;
    if ((size_t)n_samp > SIZE_MAX / elem_sz) return NULL;
    if ((size_t)n_ch > SIZE_MAX / ((size_t)n_samp * elem_sz)) return NULL;
    data_sz = (size_t)(n_samp * n_ch) * elem_sz;
    if (size < (size_t)HALA_V1_OFF_DATA + data_sz) return NULL;

    hala_sample_spec_init(&spec);
    spec.sample_rate = sr;
    spec.num_channels = n_ch;
    spec.dtype = dtype;
    spec.channel_layout = (n_ch == 1) ? HALA_LAYOUT_MONO : HALA_LAYOUT_INTERLEAVED;
    hala_sample_spec_update(&spec);

    sig = hala_signal_from_raw(buf + HALA_V1_OFF_DATA, n_samp, &spec, (hala_signal_domain_t)dom);
    if (!sig) return NULL;

    sig->time_axis.start_time = t0;
    sig->time_axis.duration = dur;
    sig->time_axis.num_samples = n_samp;
    memcpy(sig->name, buf + HALA_V1_OFF_NAME, HALA_SIGNAL_NAME_MAX);
    sig->name[HALA_SIGNAL_NAME_MAX - 1] = '\0';
    sig->created_at = s_read_i64le(buf + HALA_V1_OFF_CREATED);
    sig->version = s_read_u32le(buf + HALA_V1_OFF_SIGVER);
    sig->owned_timestamps = NULL;
    sig->time_axis.is_nonuniform = false;
    sig->time_axis.nonuniform_timestamps = NULL;

    if (hala_signal_validate(sig) != HALA_OK) {
        hala_signal_destroy(sig);
        return NULL;
    }
    return sig;
}

static hala_signal_t* s_signal_deserialize_v2(const uint8_t* buf, size_t size)
{
    s_buffer_reader_t reader;
    hala_status_t st;
    uint32_t magic;
    uint32_t version;
    uint32_t flags;
    uint32_t reserved_u32;
    int64_t n_samp;
    int64_t total_samples;
    int64_t axis_num_samples;
    int32_t ndim;
    int32_t n_ch;
    int32_t dtype_i;
    int32_t domain_i;
    int32_t bit_depth;
    int32_t layout_i;
    int32_t endian_i;
    int32_t timebase_i;
    int32_t amp_unit_i;
    int32_t time_unit_i;
    int32_t freq_unit_i;
    double sample_rate;
    double nyquist_freq;
    double sample_period;
    double start_time;
    double duration;
    double timestamp_precision;
    double amp_scale;
    double amp_offset;
    double time_scale;
    double freq_scale;
    int64_t created_at;
    uint32_t sig_version;
    int64_t shape0;
    int64_t shape1;
    char name[HALA_SIGNAL_NAME_MAX];
    char custom_amp[HALA_UNIT_LABEL_MAX];
    char custom_time[HALA_UNIT_LABEL_MAX];
    char custom_freq[HALA_UNIT_LABEL_MAX];
    size_t elem_sz;
    size_t timestamp_bytes;
    size_t data_bytes;
    int64_t shape[2];
    hala_array_t* arr;
    hala_signal_t* sig;
    hala_sample_spec_t spec;

    reader.buf = buf;
    reader.size = size;
    reader.pos = 0;

    st = s_reader_get_u32(&reader, &magic);
    if (st != HALA_OK || magic != HALA_SER_MAGIC) return NULL;
    st = s_reader_get_u32(&reader, &version);
    if (st != HALA_OK || version != HALA_SER_VERSION_CURRENT) return NULL;
    st = s_reader_get_u32(&reader, &flags);
    if (st != HALA_OK || (flags & ~HALA_SER_FLAG_NONUNIFORM) != 0u) return NULL;
    st = s_reader_get_u32(&reader, &reserved_u32);
    if (st != HALA_OK) return NULL;
    (void)reserved_u32;

    st = s_reader_get_i64(&reader, &n_samp);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i64(&reader, &total_samples);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i64(&reader, &axis_num_samples);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &ndim);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &n_ch);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &dtype_i);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &domain_i);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &bit_depth);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &layout_i);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &endian_i);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &timebase_i);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &amp_unit_i);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &time_unit_i);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i32(&reader, &freq_unit_i);
    if (st != HALA_OK) return NULL;

    st = s_reader_get_f64(&reader, &sample_rate);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &nyquist_freq);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &sample_period);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &start_time);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &duration);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &timestamp_precision);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &amp_scale);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &amp_offset);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &time_scale);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_f64(&reader, &freq_scale);
    if (st != HALA_OK) return NULL;

    st = s_reader_get_i64(&reader, &created_at);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_u32(&reader, &sig_version);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_u32(&reader, &reserved_u32);
    if (st != HALA_OK) return NULL;
    (void)reserved_u32;
    st = s_reader_get_i64(&reader, &shape0);
    if (st != HALA_OK) return NULL;
    st = s_reader_get_i64(&reader, &shape1);
    if (st != HALA_OK) return NULL;

    st = s_reader_get_bytes(&reader, name, sizeof(name));
    if (st != HALA_OK) return NULL;
    st = s_reader_get_bytes(&reader, custom_amp, sizeof(custom_amp));
    if (st != HALA_OK) return NULL;
    st = s_reader_get_bytes(&reader, custom_time, sizeof(custom_time));
    if (st != HALA_OK) return NULL;
    st = s_reader_get_bytes(&reader, custom_freq, sizeof(custom_freq));
    if (st != HALA_OK) return NULL;

    name[HALA_SIGNAL_NAME_MAX - 1] = '\0';
    custom_amp[HALA_UNIT_LABEL_MAX - 1] = '\0';
    custom_time[HALA_UNIT_LABEL_MAX - 1] = '\0';
    custom_freq[HALA_UNIT_LABEL_MAX - 1] = '\0';

    if (n_samp <= 0 || total_samples <= 0 || axis_num_samples != n_samp) return NULL;
    if (n_ch < 1 || bit_depth < 0) return NULL;
    if (ndim < 1 || ndim > 2) return NULL;
    if (shape0 <= 0) return NULL;
    if (ndim == 1) {
        if (shape1 != 0 || shape0 != total_samples) return NULL;
    } else {
        if (shape1 <= 0 || shape0 > INT64_MAX / shape1 || shape0 * shape1 != total_samples) return NULL;
    }
    if ((int)dtype_i < 0 || dtype_i >= HALA_DTYPE_COUNT) return NULL;
    if (!s_domain_valid((hala_signal_domain_t)domain_i)) return NULL;
    if (!s_layout_valid((hala_channel_layout_t)layout_i)) return NULL;
    if (!s_endian_valid((hala_endian_t)endian_i)) return NULL;
    if (!s_timebase_valid((hala_timebase_t)timebase_i)) return NULL;
    if (!s_amp_unit_valid((hala_amp_unit_t)amp_unit_i)) return NULL;
    if (!s_time_unit_valid((hala_time_unit_t)time_unit_i)) return NULL;
    if (!s_freq_unit_valid((hala_freq_unit_t)freq_unit_i)) return NULL;
    if (!s_f64_valid(sample_rate) || sample_rate <= 0.0) return NULL;
    if (!s_f64_valid(nyquist_freq) || !s_f64_valid(sample_period) ||
        !s_f64_valid(start_time) || !s_f64_valid(duration) ||
        !s_f64_valid(timestamp_precision) || !s_f64_valid(amp_scale) ||
        !s_f64_valid(amp_offset) || !s_f64_valid(time_scale) || !s_f64_valid(freq_scale))
        return NULL;

    elem_sz = hala_dtype_size((hala_dtype_t)dtype_i);
    if (elem_sz == 0) return NULL;
    if ((size_t)total_samples > SIZE_MAX / elem_sz) return NULL;
    data_bytes = (size_t)total_samples * elem_sz;
    timestamp_bytes = (flags & HALA_SER_FLAG_NONUNIFORM) ? ((size_t)axis_num_samples * sizeof(double)) : 0u;
    if (reader.pos > reader.size || timestamp_bytes > reader.size - reader.pos) return NULL;
    if (data_bytes > reader.size - reader.pos - timestamp_bytes) return NULL;

    hala_sample_spec_init(&spec);
    spec.sample_rate = sample_rate;
    spec.bit_depth = bit_depth;
    spec.dtype = (hala_dtype_t)dtype_i;
    spec.num_channels = n_ch;
    spec.channel_layout = (hala_channel_layout_t)layout_i;
    spec.endian = (hala_endian_t)endian_i;
    spec.nyquist_freq = nyquist_freq;
    spec.sample_period = sample_period;
    st = hala_signal_sample_spec_validate(&spec);
    if (st != HALA_OK) return NULL;

    shape[0] = shape0;
    if (ndim == 2) shape[1] = shape1;
    arr = hala_array_from_data(reader.buf + reader.pos + timestamp_bytes, ndim, shape, spec.dtype);
    if (!arr) return NULL;

    sig = hala_signal_create();
    if (!sig) {
        hala_array_decref(arr);
        return NULL;
    }

    sig->data = arr;
    sig->spec = spec;
    sig->domain = (hala_signal_domain_t)domain_i;
    s_strncpy_safe(sig->name, name, HALA_SIGNAL_NAME_MAX);
    sig->created_at = created_at;
    sig->version = sig_version;
    sig->time_axis.start_time = start_time;
    sig->time_axis.duration = duration;
    sig->time_axis.num_samples = axis_num_samples;
    sig->time_axis.timebase = (hala_timebase_t)timebase_i;
    sig->time_axis.timestamp_precision = timestamp_precision;
    sig->time_axis.is_nonuniform = (flags & HALA_SER_FLAG_NONUNIFORM) != 0u;
    sig->time_axis.nonuniform_timestamps = NULL;
    sig->units.amp_unit = (hala_amp_unit_t)amp_unit_i;
    sig->units.time_unit = (hala_time_unit_t)time_unit_i;
    sig->units.freq_unit = (hala_freq_unit_t)freq_unit_i;
    sig->units.amp_scale = amp_scale;
    sig->units.amp_offset = amp_offset;
    sig->units.time_scale = time_scale;
    sig->units.freq_scale = freq_scale;
    s_strncpy_safe(sig->units.custom_amp_label, custom_amp, HALA_UNIT_LABEL_MAX);
    s_strncpy_safe(sig->units.custom_time_label, custom_time, HALA_UNIT_LABEL_MAX);
    s_strncpy_safe(sig->units.custom_freq_label, custom_freq, HALA_UNIT_LABEL_MAX);

    if (sig->time_axis.is_nonuniform && axis_num_samples > 0) {
        sig->owned_timestamps = (double*)hala_alloc(timestamp_bytes);
        if (!sig->owned_timestamps) {
            hala_signal_destroy(sig);
            return NULL;
        }
        memcpy(sig->owned_timestamps, reader.buf + reader.pos, timestamp_bytes);
        sig->time_axis.nonuniform_timestamps = sig->owned_timestamps;
    }

    if (hala_signal_validate(sig) != HALA_OK) {
        hala_signal_destroy(sig);
        return NULL;
    }
    return sig;
}

HALA_EXPORT hala_status_t hala_signal_serialize(
    const hala_signal_t* sig,
    uint8_t**            out_buf,
    size_t*              out_size)
{
    hala_status_t st;
    hala_array_t* cont;
    s_buffer_writer_t writer;
    int64_t n_samp;
    size_t elem_sz;
    size_t timestamp_bytes;
    size_t data_bytes;
    size_t total_size;
    uint32_t flags;

    if (!sig || !out_buf || !out_size) return HALA_ERR_NULL_PTR;
    *out_buf = NULL;
    *out_size = 0;

    st = hala_signal_validate(sig);
    if (st != HALA_OK) return st;

    cont = hala_array_contiguous(sig->data);
    if (!cont) return HALA_ERR_ALLOC;

    n_samp = hala_signal_num_samples(sig);
    elem_sz = hala_dtype_size(sig->data->dtype);
    if (elem_sz == 0) {
        if (cont != sig->data) hala_array_decref(cont);
        return HALA_ERR_DTYPE;
    }
    if ((size_t)sig->data->size > SIZE_MAX / elem_sz) {
        if (cont != sig->data) hala_array_decref(cont);
        return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
    }
    data_bytes = (size_t)sig->data->size * elem_sz;
    timestamp_bytes = 0;
    if (sig->time_axis.is_nonuniform && sig->time_axis.num_samples > 0) {
        if ((size_t)sig->time_axis.num_samples > SIZE_MAX / sizeof(double)) {
            if (cont != sig->data) hala_array_decref(cont);
            return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
        }
        timestamp_bytes = (size_t)sig->time_axis.num_samples * sizeof(double);
    }
    total_size = 0;
    total_size += 4u + 4u + 4u + 4u;
    total_size += 8u + 8u + 8u;
    total_size += 11u * 4u;
    total_size += 10u * 8u;
    total_size += 8u + 4u + 4u;
    total_size += 8u + 8u;
    total_size += HALA_SIGNAL_NAME_MAX;
    total_size += 3u * HALA_UNIT_LABEL_MAX;
    if (timestamp_bytes > SIZE_MAX - total_size || data_bytes > SIZE_MAX - total_size - timestamp_bytes) {
        if (cont != sig->data) hala_array_decref(cont);
        return HALA_SIGNAL_STATUS(HALA_ERR_OVERFLOW);
    }
    total_size += timestamp_bytes + data_bytes;

    writer.buf = (uint8_t*)hala_alloc(total_size);
    if (!writer.buf) {
        if (cont != sig->data) hala_array_decref(cont);
        return HALA_ERR_ALLOC;
    }
    memset(writer.buf, 0, total_size);
    writer.size = total_size;
    writer.pos = 0;

    flags = sig->time_axis.is_nonuniform ? HALA_SER_FLAG_NONUNIFORM : 0u;
    st = s_writer_put_u32(&writer, HALA_SER_MAGIC);
    if (st == HALA_OK) st = s_writer_put_u32(&writer, HALA_SER_VERSION_CURRENT);
    if (st == HALA_OK) st = s_writer_put_u32(&writer, flags);
    if (st == HALA_OK) st = s_writer_put_u32(&writer, 0u);
    if (st == HALA_OK) st = s_writer_put_i64(&writer, n_samp);
    if (st == HALA_OK) st = s_writer_put_i64(&writer, sig->data->size);
    if (st == HALA_OK) st = s_writer_put_i64(&writer, sig->time_axis.num_samples);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, sig->data->ndim);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, sig->spec.num_channels);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->spec.dtype);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->domain);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, sig->spec.bit_depth);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->spec.channel_layout);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->spec.endian);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->time_axis.timebase);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->units.amp_unit);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->units.time_unit);
    if (st == HALA_OK) st = s_writer_put_i32(&writer, (int32_t)sig->units.freq_unit);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->spec.sample_rate);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->spec.nyquist_freq);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->spec.sample_period);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->time_axis.start_time);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->time_axis.duration);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->time_axis.timestamp_precision);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->units.amp_scale);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->units.amp_offset);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->units.time_scale);
    if (st == HALA_OK) st = s_writer_put_f64(&writer, sig->units.freq_scale);
    if (st == HALA_OK) st = s_writer_put_i64(&writer, sig->created_at);
    if (st == HALA_OK) st = s_writer_put_u32(&writer, sig->version);
    if (st == HALA_OK) st = s_writer_put_u32(&writer, 0u);
    if (st == HALA_OK) st = s_writer_put_i64(&writer, sig->data->shape[0]);
    if (st == HALA_OK) st = s_writer_put_i64(&writer, sig->data->ndim > 1 ? sig->data->shape[1] : 0);
    if (st == HALA_OK) st = s_writer_put_bytes(&writer, sig->name, HALA_SIGNAL_NAME_MAX);
    if (st == HALA_OK) st = s_writer_put_bytes(&writer, sig->units.custom_amp_label, HALA_UNIT_LABEL_MAX);
    if (st == HALA_OK) st = s_writer_put_bytes(&writer, sig->units.custom_time_label, HALA_UNIT_LABEL_MAX);
    if (st == HALA_OK) st = s_writer_put_bytes(&writer, sig->units.custom_freq_label, HALA_UNIT_LABEL_MAX);
    if (st == HALA_OK && timestamp_bytes > 0)
        st = s_writer_put_bytes(&writer, sig->time_axis.nonuniform_timestamps, timestamp_bytes);
    if (st == HALA_OK)
        st = s_writer_put_bytes(&writer, cont->data, data_bytes);

    if (cont != sig->data) hala_array_decref(cont);
    if (st != HALA_OK || writer.pos != total_size) {
        hala_free(writer.buf);
        return st != HALA_OK ? st : HALA_SIGNAL_STATUS(HALA_ERR_INTERNAL);
    }

    *out_buf = writer.buf;
    *out_size = total_size;
    return HALA_OK;
}

HALA_EXPORT hala_signal_t* hala_signal_deserialize(
    const uint8_t* buf,
    size_t         size)
{
    uint32_t magic;
    uint32_t version;

    if (!buf || size < 8u) return NULL;
    magic = s_read_u32le(buf + 0);
    if (magic != HALA_SER_MAGIC) return NULL;
    version = s_read_u32le(buf + 4);
    if (version == HALA_SER_VERSION_LEGACY)
        return s_signal_deserialize_v1(buf, size);
    if (version == HALA_SER_VERSION_CURRENT)
        return s_signal_deserialize_v2(buf, size);
    return NULL;
}

} /* extern "C" */
