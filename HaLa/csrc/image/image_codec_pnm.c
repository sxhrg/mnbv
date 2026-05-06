/**
 * image_codec_pnm.c - Netpbm family (PPM/PGM/PBM) image format reader/writer
 *
 * Supports:
 *   - PPM: P3 (ASCII) and P6 (binary), 1-2 bytes per channel
 *   - PGM: P2 (ASCII) and P5 (binary), 1-2 bytes per channel
 *   - PBM: P1 (ASCII) and P4 (binary, MSB first)
 *   - Comment lines (# ...)
 */
#define HALA_BUILDING
#include "hala_image_io.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>

/* ══════════════════════════════════════════════════════════════════
 *  Static helpers
 * ══════════════════════════════════════════════════════════════════ */

/**
 * Skip whitespace and comment lines (lines starting with '#').
 * Advances *pos past all whitespace/comments.
 */
static void pnm_skip_ws_comments(const uint8_t* data, size_t* pos, size_t len)
{
    while (*pos < len) {
        uint8_t c = data[*pos];
        if (c == '#') {
            /* Skip until end of line */
            while (*pos < len && data[*pos] != '\n' && data[*pos] != '\r')
                (*pos)++;
            /* Skip the newline itself */
            if (*pos < len && data[*pos] == '\r') (*pos)++;
            if (*pos < len && data[*pos] == '\n') (*pos)++;
        } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            (*pos)++;
        } else {
            break;
        }
    }
}

/**
 * Read a non-negative ASCII integer from data at *pos.
 * Returns the integer value, or -1 on failure.
 * Advances *pos past the integer digits.
 */
static int64_t pnm_read_int(const uint8_t* data, size_t* pos, size_t len)
{
    pnm_skip_ws_comments(data, pos, len);

    if (*pos >= len) return -1;

    /* Must start with a digit */
    if (!isdigit(data[*pos])) return -1;

    int64_t val = 0;
    while (*pos < len && isdigit(data[*pos])) {
        val = val * 10 + (data[*pos] - '0');
        (*pos)++;
        /* Guard against overflow */
        if (val > 0x7FFFFFFF) return -1;
    }

    return val;
}

static double pnm_sample_unit_channel(const hala_array_t* arr, int64_t flat_idx)
{
    double v = hala_array_get_f64(arr, flat_idx);
    if (arr->dtype == HALA_U8)
        return v / 255.0;
    return v;
}

/* ══════════════════════════════════════════════════════════════════
 *  PPM reader (P3 / P6)
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_image_obj_t* hala_image_read_ppm(const uint8_t* data, size_t len)
{
    if (!data || len < 7) return NULL; /* Minimum: "P6\nW H\nM\n" */

    /* Check magic */
    if (data[0] != 'P') return NULL;
    bool is_ascii;
    if (data[1] == '3')      is_ascii = true;
    else if (data[1] == '6') is_ascii = false;
    else return NULL;

    size_t pos = 2;

    int64_t w      = pnm_read_int(data, &pos, len);
    int64_t h      = pnm_read_int(data, &pos, len);
    int64_t maxval = pnm_read_int(data, &pos, len);

    if (w <= 0 || h <= 0 || maxval <= 0 || maxval > 65535)
        return NULL;

    int bytes_per_channel = (maxval > 255) ? 2 : 1;
    double scale = 1.0 / (double)maxval;

    /* For binary format, skip exactly one whitespace character after maxval */
    if (!is_ascii) {
        if (pos >= len) return NULL;
        pos++; /* Skip the single whitespace delimiter */
    }

    /* Create output array [H, W, 3] */
    int64_t shape[3] = { h, w, 3 };
    hala_array_t* arr = hala_array_empty(3, shape, HALA_F64);
    if (!arr) return NULL;

    double* out = (double*)arr->data;
    size_t total_pixels = (size_t)w * (size_t)h;

    if (is_ascii) {
        /* P3: ASCII values */
        for (size_t i = 0; i < total_pixels * 3; i++) {
            int64_t v = pnm_read_int(data, &pos, len);
            if (v < 0) {
                hala_array_decref(arr);
                return NULL;
            }
            out[i] = (double)v * scale;
        }
    } else {
        /* P6: Binary data */
        if (bytes_per_channel == 1) {
            size_t needed = total_pixels * 3;
            if (pos + needed > len) {
                hala_array_decref(arr);
                return NULL;
            }
            for (size_t i = 0; i < needed; i++) {
                out[i] = (double)data[pos++] * scale;
            }
        } else {
            /* 2 bytes per channel, big-endian */
            size_t needed = total_pixels * 3 * 2;
            if (pos + needed > len) {
                hala_array_decref(arr);
                return NULL;
            }
            for (size_t i = 0; i < total_pixels * 3; i++) {
                uint16_t v = (uint16_t)((data[pos] << 8) | data[pos + 1]);
                pos += 2;
                out[i] = (double)v * scale;
            }
        }
    }

    hala_image_obj_t* img = hala_image_obj_create(arr, HALA_CS_SRGB);
    if (!img) {
        hala_array_decref(arr);
        return NULL;
    }

    img->metadata.width            = w;
    img->metadata.height           = h;
    img->metadata.channels         = 3;
    img->metadata.bits_per_channel = bytes_per_channel * 8;
    img->metadata.pixel_dtype      = HALA_F64;
    img->metadata.source_format    = HALA_IMG_FMT_PPM;
    hala_image_metadata_set(&img->metadata, "format", "PPM");
    hala_image_metadata_set(&img->metadata, "variant", is_ascii ? "P3" : "P6");

    return img;
}

/* ══════════════════════════════════════════════════════════════════
 *  PGM reader (P2 / P5)
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_image_obj_t* hala_image_read_pgm(const uint8_t* data, size_t len)
{
    if (!data || len < 7) return NULL;

    if (data[0] != 'P') return NULL;
    bool is_ascii;
    if (data[1] == '2')      is_ascii = true;
    else if (data[1] == '5') is_ascii = false;
    else return NULL;

    size_t pos = 2;

    int64_t w      = pnm_read_int(data, &pos, len);
    int64_t h      = pnm_read_int(data, &pos, len);
    int64_t maxval = pnm_read_int(data, &pos, len);

    if (w <= 0 || h <= 0 || maxval <= 0 || maxval > 65535)
        return NULL;

    int bytes_per_channel = (maxval > 255) ? 2 : 1;
    double scale = 1.0 / (double)maxval;

    if (!is_ascii) {
        if (pos >= len) return NULL;
        pos++;
    }

    /* Create output array [H, W] */
    int64_t shape[2] = { h, w };
    hala_array_t* arr = hala_array_empty(2, shape, HALA_F64);
    if (!arr) return NULL;

    double* out = (double*)arr->data;
    size_t total_pixels = (size_t)w * (size_t)h;

    if (is_ascii) {
        for (size_t i = 0; i < total_pixels; i++) {
            int64_t v = pnm_read_int(data, &pos, len);
            if (v < 0) {
                hala_array_decref(arr);
                return NULL;
            }
            out[i] = (double)v * scale;
        }
    } else {
        if (bytes_per_channel == 1) {
            if (pos + total_pixels > len) {
                hala_array_decref(arr);
                return NULL;
            }
            for (size_t i = 0; i < total_pixels; i++) {
                out[i] = (double)data[pos++] * scale;
            }
        } else {
            if (pos + total_pixels * 2 > len) {
                hala_array_decref(arr);
                return NULL;
            }
            for (size_t i = 0; i < total_pixels; i++) {
                uint16_t v = (uint16_t)((data[pos] << 8) | data[pos + 1]);
                pos += 2;
                out[i] = (double)v * scale;
            }
        }
    }

    hala_image_obj_t* img = hala_image_obj_create(arr, HALA_CS_GRAY);
    if (!img) {
        hala_array_decref(arr);
        return NULL;
    }

    img->metadata.width            = w;
    img->metadata.height           = h;
    img->metadata.channels         = 1;
    img->metadata.bits_per_channel = bytes_per_channel * 8;
    img->metadata.pixel_dtype      = HALA_F64;
    img->metadata.source_format    = HALA_IMG_FMT_PGM;
    hala_image_metadata_set(&img->metadata, "format", "PGM");
    hala_image_metadata_set(&img->metadata, "variant", is_ascii ? "P2" : "P5");

    return img;
}

/* ══════════════════════════════════════════════════════════════════
 *  PBM reader (P1 / P4)
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_image_obj_t* hala_image_read_pbm(const uint8_t* data, size_t len)
{
    if (!data || len < 5) return NULL;

    if (data[0] != 'P') return NULL;
    bool is_ascii;
    if (data[1] == '1')      is_ascii = true;
    else if (data[1] == '4') is_ascii = false;
    else return NULL;

    size_t pos = 2;

    int64_t w = pnm_read_int(data, &pos, len);
    int64_t h = pnm_read_int(data, &pos, len);

    /* PBM has no maxval field */

    if (w <= 0 || h <= 0) return NULL;

    if (!is_ascii) {
        if (pos >= len) return NULL;
        pos++;
    }

    /* Create output array [H, W] */
    int64_t shape[2] = { h, w };
    hala_array_t* arr = hala_array_empty(2, shape, HALA_F64);
    if (!arr) return NULL;

    double* out = (double*)arr->data;

    if (is_ascii) {
        /* P1: ASCII '0' and '1', whitespace separated.
         * PBM convention: 1 = black, 0 = white */
        size_t total_pixels = (size_t)w * (size_t)h;
        for (size_t i = 0; i < total_pixels; i++) {
            pnm_skip_ws_comments(data, &pos, len);
            if (pos >= len) {
                hala_array_decref(arr);
                return NULL;
            }
            uint8_t c = data[pos++];
            if (c == '0')      out[i] = 0.0;
            else if (c == '1') out[i] = 1.0;
            else {
                hala_array_decref(arr);
                return NULL;
            }
        }
    } else {
        /* P4: Binary, each byte holds 8 pixels, MSB first.
         * Each row is padded to a full byte boundary. */
        size_t row_bytes = ((size_t)w + 7) / 8;
        size_t needed = row_bytes * (size_t)h;
        if (pos + needed > len) {
            hala_array_decref(arr);
            return NULL;
        }

        for (int64_t y = 0; y < h; y++) {
            const uint8_t* row = data + pos + (size_t)y * row_bytes;
            for (int64_t x = 0; x < w; x++) {
                size_t byte_idx = (size_t)x / 8;
                int bit_idx = 7 - ((int)x % 8); /* MSB first */
                int bit = (row[byte_idx] >> bit_idx) & 1;
                out[(size_t)y * (size_t)w + (size_t)x] = (double)bit;
            }
        }
    }

    hala_image_obj_t* img = hala_image_obj_create(arr, HALA_CS_GRAY);
    if (!img) {
        hala_array_decref(arr);
        return NULL;
    }

    img->metadata.width            = w;
    img->metadata.height           = h;
    img->metadata.channels         = 1;
    img->metadata.bits_per_channel = 1;
    img->metadata.pixel_dtype      = HALA_F64;
    img->metadata.source_format    = HALA_IMG_FMT_PBM;
    hala_image_metadata_set(&img->metadata, "format", "PBM");
    hala_image_metadata_set(&img->metadata, "variant", is_ascii ? "P1" : "P4");

    return img;
}

/* ══════════════════════════════════════════════════════════════════
 *  PPM writer (P6 binary)
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_image_write_ppm(const hala_image_obj_t* img,
                                               uint8_t** out, size_t* len)
{
    if (!img || !img->data || !out || !len) return HALA_ERR_NULL_PTR;

    const hala_array_t* arr = img->data;
    int64_t h, w;
    int32_t channels;

    if (arr->ndim == 3) {
        h = arr->shape[0]; w = arr->shape[1]; channels = (int32_t)arr->shape[2];
    } else if (arr->ndim == 2) {
        /* Grayscale: replicate to 3 channels */
        h = arr->shape[0]; w = arr->shape[1]; channels = 1;
    } else {
        return HALA_ERR_SHAPE;
    }

    if (w <= 0 || h <= 0) return HALA_ERR_SHAPE;

    /* PPM requires 3 channels; we accept 1 (replicate) or 3+ (take first 3) */
    if (channels != 1 && channels < 3)
        return HALA_ERR_SHAPE;

    /* Build header: "P6\n{width} {height}\n255\n" */
    char header[64];
    int header_len = snprintf(header, sizeof(header),
                              "P6\n%lld %lld\n255\n",
                              (long long)w, (long long)h);
    if (header_len <= 0 || header_len >= (int)sizeof(header))
        return HALA_ERR_INVALID_ARG;

    size_t pixel_count = (size_t)w * (size_t)h;
    size_t data_size = pixel_count * 3;
    size_t total_size = (size_t)header_len + data_size;

    uint8_t* output = (uint8_t*)hala_alloc(total_size);
    if (!output) return HALA_ERR_ALLOC;

    memcpy(output, header, (size_t)header_len);

    uint8_t* dst = output + header_len;

    for (size_t i = 0; i < pixel_count; i++) {
        double r, g, b;
        if (channels == 1) {
            /* Single channel: replicate to RGB */
            double v = pnm_sample_unit_channel(arr, (int64_t)i);
            if (v < 0.0) v = 0.0; if (v > 1.0) v = 1.0;
            r = g = b = v;
        } else {
            /* channels >= 3, take first 3 */
            int64_t idx = (int64_t)(i * (size_t)channels);
            r = pnm_sample_unit_channel(arr, idx + 0);
            g = pnm_sample_unit_channel(arr, idx + 1);
            b = pnm_sample_unit_channel(arr, idx + 2);
            if (r < 0.0) r = 0.0; if (r > 1.0) r = 1.0;
            if (g < 0.0) g = 0.0; if (g > 1.0) g = 1.0;
            if (b < 0.0) b = 0.0; if (b > 1.0) b = 1.0;
        }
        dst[i * 3 + 0] = (uint8_t)(r * 255.0 + 0.5);
        dst[i * 3 + 1] = (uint8_t)(g * 255.0 + 0.5);
        dst[i * 3 + 2] = (uint8_t)(b * 255.0 + 0.5);
    }

    *out = output;
    *len = total_size;
    return HALA_OK;
}

/* ══════════════════════════════════════════════════════════════════
 *  PGM writer (P5 binary)
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_image_write_pgm(const hala_image_obj_t* img,
                                               uint8_t** out, size_t* len)
{
    if (!img || !img->data || !out || !len) return HALA_ERR_NULL_PTR;

    const hala_array_t* arr = img->data;
    int64_t h, w;
    int32_t channels;

    if (arr->ndim == 2) {
        h = arr->shape[0]; w = arr->shape[1]; channels = 1;
    } else if (arr->ndim == 3) {
        h = arr->shape[0]; w = arr->shape[1]; channels = (int32_t)arr->shape[2];
    } else {
        return HALA_ERR_SHAPE;
    }

    if (w <= 0 || h <= 0) return HALA_ERR_SHAPE;

    /* Build header: "P5\n{width} {height}\n255\n" */
    char header[64];
    int header_len = snprintf(header, sizeof(header),
                              "P5\n%lld %lld\n255\n",
                              (long long)w, (long long)h);
    if (header_len <= 0 || header_len >= (int)sizeof(header))
        return HALA_ERR_INVALID_ARG;

    size_t pixel_count = (size_t)w * (size_t)h;
    size_t total_size = (size_t)header_len + pixel_count;

    uint8_t* output = (uint8_t*)hala_alloc(total_size);
    if (!output) return HALA_ERR_ALLOC;

    memcpy(output, header, (size_t)header_len);

    uint8_t* dst = output + header_len;

    for (size_t i = 0; i < pixel_count; i++) {
        double v;
        if (channels == 1) {
            v = pnm_sample_unit_channel(arr, (int64_t)i);
        } else if (channels >= 3) {
            /* Rec.601 luminance: Y = 0.299*R + 0.587*G + 0.114*B */
            int64_t idx = (int64_t)(i * (size_t)channels);
            double r = pnm_sample_unit_channel(arr, idx + 0);
            double g = pnm_sample_unit_channel(arr, idx + 1);
            double b = pnm_sample_unit_channel(arr, idx + 2);
            v = 0.299 * r + 0.587 * g + 0.114 * b;
        } else {
            /* 2-channel: take first channel */
            v = pnm_sample_unit_channel(arr, (int64_t)(i * (size_t)channels));
        }
        if (v < 0.0) v = 0.0;
        if (v > 1.0) v = 1.0;
        dst[i] = (uint8_t)(v * 255.0 + 0.5);
    }

    *out = output;
    *len = total_size;
    return HALA_OK;
}

/* ══════════════════════════════════════════════════════════════════
 *  PBM writer (P4 binary)
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_image_write_pbm(const hala_image_obj_t* img,
                                               uint8_t** out, size_t* len)
{
    if (!img || !img->data || !out || !len) return HALA_ERR_NULL_PTR;

    const hala_array_t* arr = img->data;
    int64_t h, w;
    int32_t channels;

    if (arr->ndim == 2) {
        h = arr->shape[0];
        w = arr->shape[1];
        channels = 1;
    } else if (arr->ndim == 3) {
        h = arr->shape[0];
        w = arr->shape[1];
        channels = (int32_t)arr->shape[2];
    } else {
        return HALA_ERR_SHAPE;
    }

    if (w <= 0 || h <= 0) return HALA_ERR_SHAPE;

    char header[64];
    int header_len = snprintf(header, sizeof(header),
                              "P4\n%lld %lld\n",
                              (long long)w, (long long)h);
    if (header_len <= 0 || header_len >= (int)sizeof(header))
        return HALA_ERR_INVALID_ARG;

    size_t row_bytes = ((size_t)w + 7u) / 8u;
    size_t payload_size = row_bytes * (size_t)h;
    size_t total_size = (size_t)header_len + payload_size;

    uint8_t* output = (uint8_t*)hala_alloc(total_size);
    if (!output) return HALA_ERR_ALLOC;

    memcpy(output, header, (size_t)header_len);
    memset(output + header_len, 0, payload_size);

    for (int64_t y = 0; y < h; y++) {
        uint8_t* row = output + header_len + (size_t)y * row_bytes;
        for (int64_t x = 0; x < w; x++) {
            size_t pixel_idx = (size_t)y * (size_t)w + (size_t)x;
            double v;

            if (channels == 1) {
                v = pnm_sample_unit_channel(arr, (int64_t)pixel_idx);
            } else if (channels >= 3) {
                int64_t idx = (int64_t)(pixel_idx * (size_t)channels);
                double r = pnm_sample_unit_channel(arr, idx + 0);
                double g = pnm_sample_unit_channel(arr, idx + 1);
                double b = pnm_sample_unit_channel(arr, idx + 2);
                v = 0.299 * r + 0.587 * g + 0.114 * b;
            } else {
                v = pnm_sample_unit_channel(arr, (int64_t)(pixel_idx * (size_t)channels));
            }

            if (v < 0.0) v = 0.0;
            if (v > 1.0) v = 1.0;

            if (v >= 0.5) {
                row[(size_t)x / 8u] |= (uint8_t)(1u << (7 - ((unsigned)x & 7u)));
            }
        }
    }

    *out = output;
    *len = total_size;
    return HALA_OK;
}
