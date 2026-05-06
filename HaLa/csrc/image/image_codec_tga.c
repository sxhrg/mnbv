/**
 * image_codec_tga.c - TGA (Targa) image format reader/writer
 *
 * Supports:
 *   - Uncompressed true-color (type 2), grayscale (type 3)
 *   - RLE-compressed true-color (type 10), grayscale (type 11)
 *   - 8-bit (gray), 24-bit (RGB), 32-bit (RGBA)
 *   - Bottom-up and top-down orientation
 *   - BGR/BGRA storage order
 */
#define HALA_BUILDING
#include "hala_image_io.h"
#include <string.h>
#include <stdlib.h>

/* ── TGA header layout (18 bytes) ─────────────────────────────── */
typedef struct {
    uint8_t  id_length;
    uint8_t  colormap_type;
    uint8_t  image_type;
    /* colormap spec (5 bytes) */
    uint16_t cm_first_entry;
    uint16_t cm_length;
    uint8_t  cm_entry_size;
    /* image spec */
    uint16_t x_origin;
    uint16_t y_origin;
    uint16_t width;
    uint16_t height;
    uint8_t  pixel_depth;
    uint8_t  image_descriptor;
} tga_header_t;

static bool tga_parse_header(const uint8_t* data, size_t len, tga_header_t* hdr)
{
    if (len < 18) return false;

    hdr->id_length        = data[0];
    hdr->colormap_type    = data[1];
    hdr->image_type       = data[2];
    hdr->cm_first_entry   = (uint16_t)(data[3] | (data[4] << 8));
    hdr->cm_length        = (uint16_t)(data[5] | (data[6] << 8));
    hdr->cm_entry_size    = data[7];
    hdr->x_origin         = (uint16_t)(data[8]  | (data[9]  << 8));
    hdr->y_origin         = (uint16_t)(data[10] | (data[11] << 8));
    hdr->width            = (uint16_t)(data[12] | (data[13] << 8));
    hdr->height           = (uint16_t)(data[14] | (data[15] << 8));
    hdr->pixel_depth      = data[16];
    hdr->image_descriptor = data[17];

    return true;
}

/* ── RLE decoder ──────────────────────────────────────────────── */
static bool tga_decode_rle(const uint8_t* src, size_t src_len,
                           uint8_t* dst, size_t pixel_count, int bpp)
{
    size_t sp = 0;
    size_t dp = 0;
    size_t total_bytes = pixel_count * (size_t)bpp;

    while (dp < total_bytes) {
        if (sp >= src_len) return false;
        uint8_t packet = src[sp++];
        int count = (packet & 0x7F) + 1;

        if (packet & 0x80) {
            /* Run-length packet: one pixel repeated 'count' times */
            if (sp + (size_t)bpp > src_len) return false;
            for (int i = 0; i < count; i++) {
                if (dp + (size_t)bpp > total_bytes) return false;
                memcpy(dst + dp, src + sp, (size_t)bpp);
                dp += (size_t)bpp;
            }
            sp += (size_t)bpp;
        } else {
            /* Raw packet: 'count' literal pixels */
            size_t raw_bytes = (size_t)count * (size_t)bpp;
            if (sp + raw_bytes > src_len) return false;
            if (dp + raw_bytes > total_bytes) return false;
            memcpy(dst + dp, src + sp, raw_bytes);
            sp += raw_bytes;
            dp += raw_bytes;
        }
    }
    return true;
}

/* ── Reader ───────────────────────────────────────────────────── */
HALA_EXPORT hala_image_obj_t* hala_image_read_tga(const uint8_t* data, size_t len)
{
    if (!data || len < 18) return NULL;

    tga_header_t hdr;
    if (!tga_parse_header(data, len, &hdr)) return NULL;

    /* Validate image type */
    bool is_rle = false;
    bool is_gray = false;
    switch (hdr.image_type) {
        case 2:  is_rle = false; is_gray = false; break;
        case 3:  is_rle = false; is_gray = true;  break;
        case 10: is_rle = true;  is_gray = false; break;
        case 11: is_rle = true;  is_gray = true;  break;
        default: return NULL; /* Unsupported type */
    }

    /* Validate pixel depth */
    int channels;
    switch (hdr.pixel_depth) {
        case 8:  channels = 1; break;
        case 24: channels = 3; break;
        case 32: channels = 4; break;
        default: return NULL;
    }

    /* Grayscale must be 8-bit */
    if (is_gray && hdr.pixel_depth != 8) return NULL;

    /* No colormap support */
    if (hdr.colormap_type != 0) return NULL;

    int w = hdr.width;
    int h = hdr.height;
    if (w <= 0 || h <= 0) return NULL;

    int bpp = hdr.pixel_depth / 8;
    size_t pixel_count = (size_t)w * (size_t)h;
    size_t raw_size = pixel_count * (size_t)bpp;

    /* Skip past header + image ID */
    size_t data_offset = 18 + (size_t)hdr.id_length;
    if (data_offset >= len) return NULL;

    const uint8_t* pixel_src = data + data_offset;
    size_t pixel_src_len = len - data_offset;

    /* Decode pixel data */
    uint8_t* raw_pixels = (uint8_t*)hala_alloc(raw_size);
    if (!raw_pixels) return NULL;

    if (is_rle) {
        if (!tga_decode_rle(pixel_src, pixel_src_len, raw_pixels, pixel_count, bpp)) {
            hala_free(raw_pixels);
            return NULL;
        }
    } else {
        if (pixel_src_len < raw_size) {
            hala_free(raw_pixels);
            return NULL;
        }
        memcpy(raw_pixels, pixel_src, raw_size);
    }

    /* Create output array: [H, W, C] or [H, W] for grayscale */
    int64_t shape[3];
    int32_t ndim;
    if (channels == 1) {
        shape[0] = h; shape[1] = w;
        ndim = 2;
    } else {
        shape[0] = h; shape[1] = w; shape[2] = channels;
        ndim = 3;
    }

    hala_array_t* arr = hala_array_empty(ndim, shape, HALA_F64);
    if (!arr) {
        hala_free(raw_pixels);
        return NULL;
    }

    double* out = (double*)arr->data;

    /* Determine if image is top-down (bit 5 of image_descriptor) */
    bool top_down = (hdr.image_descriptor & 0x20) != 0;

    /* Convert pixels: BGR(A) -> RGB(A), uint8 -> [0,1] */
    for (int y = 0; y < h; y++) {
        /* TGA default is bottom-up; flip if not top-down */
        int src_row = top_down ? y : (h - 1 - y);
        const uint8_t* row_ptr = raw_pixels + (size_t)src_row * (size_t)w * (size_t)bpp;

        for (int x = 0; x < w; x++) {
            const uint8_t* px = row_ptr + (size_t)x * (size_t)bpp;
            size_t out_idx = ((size_t)y * (size_t)w + (size_t)x) * (size_t)channels;

            if (channels == 1) {
                out_idx = (size_t)y * (size_t)w + (size_t)x;
                out[out_idx] = px[0] / 255.0;
            } else if (channels == 3) {
                /* BGR -> RGB */
                out[out_idx + 0] = px[2] / 255.0;
                out[out_idx + 1] = px[1] / 255.0;
                out[out_idx + 2] = px[0] / 255.0;
            } else { /* channels == 4 */
                /* BGRA -> RGBA */
                out[out_idx + 0] = px[2] / 255.0;
                out[out_idx + 1] = px[1] / 255.0;
                out[out_idx + 2] = px[0] / 255.0;
                out[out_idx + 3] = px[3] / 255.0;
            }
        }
    }

    hala_free(raw_pixels);

    hala_colorspace_t cs;
    if (channels == 1) cs = HALA_CS_GRAY;
    else if (channels == 4) cs = HALA_CS_RGBA;
    else cs = HALA_CS_SRGB;

    hala_image_obj_t* img = hala_image_obj_create(arr, cs);
    if (!img) {
        hala_array_decref(arr);
        return NULL;
    }
    hala_array_decref(arr);  /* img holds a ref now */

    img->metadata.width           = w;
    img->metadata.height          = h;
    img->metadata.channels        = channels;
    img->metadata.bits_per_channel = 8;
    img->metadata.pixel_dtype     = HALA_F64;
    img->metadata.source_format   = HALA_IMG_FMT_TGA;

    return img;
}

/* ── RLE encoder ──────────────────────────────────────────────── */
static size_t tga_encode_rle(const uint8_t* src, size_t pixel_count, int bpp,
                             uint8_t* dst, size_t dst_cap)
{
    size_t sp = 0;
    size_t dp = 0;
    size_t total_src = pixel_count * (size_t)bpp;

    while (sp < total_src) {
        size_t remaining = (total_src - sp) / (size_t)bpp;
        if (remaining == 0) break;

        /* Try to find a run */
        size_t run_len = 1;
        while (run_len < remaining && run_len < 128) {
            if (memcmp(src + sp, src + sp + run_len * (size_t)bpp, (size_t)bpp) != 0)
                break;
            run_len++;
        }

        if (run_len > 1) {
            /* RLE packet */
            if (dp + 1 + (size_t)bpp > dst_cap) return 0;
            dst[dp++] = (uint8_t)(0x80 | (run_len - 1));
            memcpy(dst + dp, src + sp, (size_t)bpp);
            dp += (size_t)bpp;
            sp += run_len * (size_t)bpp;
        } else {
            /* Raw packet: count consecutive non-repeating pixels */
            size_t raw_len = 1;
            while (raw_len < remaining && raw_len < 128) {
                if (raw_len + 1 < remaining &&
                    memcmp(src + sp + raw_len * (size_t)bpp,
                           src + sp + (raw_len + 1) * (size_t)bpp,
                           (size_t)bpp) == 0) {
                    break;
                }
                raw_len++;
            }
            size_t raw_bytes = raw_len * (size_t)bpp;
            if (dp + 1 + raw_bytes > dst_cap) return 0;
            dst[dp++] = (uint8_t)(raw_len - 1);
            memcpy(dst + dp, src + sp, raw_bytes);
            dp += raw_bytes;
            sp += raw_bytes;
        }
    }
    return dp;
}

static double tga_sample_unit_channel(const hala_array_t* arr, int64_t flat_idx)
{
    double v = hala_array_get_f64(arr, flat_idx);
    if (arr->dtype == HALA_U8)
        return v / 255.0;
    return v;
}

/* ── Writer ───────────────────────────────────────────────────── */
HALA_EXPORT hala_status_t hala_image_write_tga(const hala_image_obj_t* img,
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

    if (channels != 1 && channels != 3 && channels != 4)
        return HALA_ERR_SHAPE;

    if (w <= 0 || h <= 0 || w > 65535 || h > 65535)
        return HALA_ERR_SHAPE;

    int bpp = channels;
    size_t pixel_count = (size_t)w * (size_t)h;
    size_t raw_size = pixel_count * (size_t)bpp;

    /* Build raw pixel buffer in BGR(A) bottom-up order */
    uint8_t* raw_pixels = (uint8_t*)hala_alloc(raw_size);
    if (!raw_pixels) return HALA_ERR_ALLOC;

    for (int64_t y = 0; y < h; y++) {
        /* Write bottom-up: output row 0 = source row (h-1) */
        int64_t src_y = h - 1 - y;
        uint8_t* row_dst = raw_pixels + (size_t)y * (size_t)w * (size_t)bpp;

        for (int64_t x = 0; x < w; x++) {
            size_t src_idx = ((size_t)src_y * (size_t)w + (size_t)x) * (size_t)channels;
            uint8_t* px = row_dst + (size_t)x * (size_t)bpp;

            if (channels == 1) {
                src_idx = (size_t)src_y * (size_t)w + (size_t)x;
                double v = tga_sample_unit_channel(arr, (int64_t)src_idx);
                if (v < 0.0) v = 0.0; if (v > 1.0) v = 1.0;
                px[0] = (uint8_t)(v * 255.0 + 0.5);
            } else if (channels == 3) {
                double r = tga_sample_unit_channel(arr, (int64_t)src_idx + 0);
                double g = tga_sample_unit_channel(arr, (int64_t)src_idx + 1);
                double b = tga_sample_unit_channel(arr, (int64_t)src_idx + 2);
                if (r < 0.0) r = 0.0; if (r > 1.0) r = 1.0;
                if (g < 0.0) g = 0.0; if (g > 1.0) g = 1.0;
                if (b < 0.0) b = 0.0; if (b > 1.0) b = 1.0;
                /* RGB -> BGR */
                px[0] = (uint8_t)(b * 255.0 + 0.5);
                px[1] = (uint8_t)(g * 255.0 + 0.5);
                px[2] = (uint8_t)(r * 255.0 + 0.5);
            } else { /* channels == 4 */
                double r = tga_sample_unit_channel(arr, (int64_t)src_idx + 0);
                double g = tga_sample_unit_channel(arr, (int64_t)src_idx + 1);
                double b = tga_sample_unit_channel(arr, (int64_t)src_idx + 2);
                double a = tga_sample_unit_channel(arr, (int64_t)src_idx + 3);
                if (r < 0.0) r = 0.0; if (r > 1.0) r = 1.0;
                if (g < 0.0) g = 0.0; if (g > 1.0) g = 1.0;
                if (b < 0.0) b = 0.0; if (b > 1.0) b = 1.0;
                if (a < 0.0) a = 0.0; if (a > 1.0) a = 1.0;
                /* RGBA -> BGRA */
                px[0] = (uint8_t)(b * 255.0 + 0.5);
                px[1] = (uint8_t)(g * 255.0 + 0.5);
                px[2] = (uint8_t)(r * 255.0 + 0.5);
                px[3] = (uint8_t)(a * 255.0 + 0.5);
            }
        }
    }

    /* RLE encode */
    size_t rle_cap = raw_size + raw_size / 2 + 1024; /* Worst case */
    uint8_t* rle_buf = (uint8_t*)hala_alloc(rle_cap);
    if (!rle_buf) {
        hala_free(raw_pixels);
        return HALA_ERR_ALLOC;
    }

    size_t rle_size = tga_encode_rle(raw_pixels, pixel_count, bpp, rle_buf, rle_cap);
    hala_free(raw_pixels);

    if (rle_size == 0) {
        hala_free(rle_buf);
        return HALA_ERR_ALLOC;
    }

    /* Build output: 18-byte header + RLE data */
    size_t total_size = 18 + rle_size;
    uint8_t* output = (uint8_t*)hala_alloc(total_size);
    if (!output) {
        hala_free(rle_buf);
        return HALA_ERR_ALLOC;
    }

    memset(output, 0, 18);

    /* image_type: RLE grayscale (11) or RLE true-color (10) */
    output[2] = (channels == 1) ? 11 : 10;

    /* width (little-endian) */
    output[12] = (uint8_t)(w & 0xFF);
    output[13] = (uint8_t)((w >> 8) & 0xFF);

    /* height (little-endian) */
    output[14] = (uint8_t)(h & 0xFF);
    output[15] = (uint8_t)((h >> 8) & 0xFF);

    /* pixel depth */
    output[16] = (uint8_t)(bpp * 8);

    /* image descriptor: attribute bits for alpha */
    if (channels == 4) {
        output[17] = 8; /* 8 alpha bits */
    }

    memcpy(output + 18, rle_buf, rle_size);
    hala_free(rle_buf);

    *out = output;
    *len = total_size;
    return HALA_OK;
}
