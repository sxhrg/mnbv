/**
 * image_codec_bmp.c - BMP format reader/writer for HaLa
 *
 * Supports:
 *   - Read:  8-bit grayscale (palette), 24-bit RGB, 32-bit RGBA (uncompressed)
 *   - Write: 8-bit grayscale (palette), 24-bit BGR, 32-bit BGRA (uncompressed)
 *
 * Internal data is stored as HALA_F64 [H, W, C] in [0, 1] range.
 * BMP stores pixels bottom-up (unless height is negative) in BGR order,
 * with each row padded to a 4-byte boundary.
 */
#define HALA_BUILDING
#include "hala_image_io.h"
#include <string.h>
#include <stdlib.h>

/* ══════════════════════════════════════════════════════════════════
 *  Static helpers: little-endian read/write
 * ══════════════════════════════════════════════════════════════════ */

static uint16_t read_u16_le(const uint8_t* p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_u32_le(const uint8_t* p)
{
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static void write_u16_le(uint8_t* p, uint16_t val)
{
    p[0] = (uint8_t)(val & 0xFF);
    p[1] = (uint8_t)((val >> 8) & 0xFF);
}

static void write_u32_le(uint8_t* p, uint32_t val)
{
    p[0] = (uint8_t)(val & 0xFF);
    p[1] = (uint8_t)((val >> 8) & 0xFF);
    p[2] = (uint8_t)((val >> 16) & 0xFF);
    p[3] = (uint8_t)((val >> 24) & 0xFF);
}

static double sample_unit_channel(const hala_array_t* arr, int64_t flat_idx)
{
    double v = hala_array_get_f64(arr, flat_idx);
    if (arr->dtype == HALA_U8)
        return v / 255.0;
    return v;
}

/* ══════════════════════════════════════════════════════════════════
 *  BMP Reader
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_image_obj_t* hala_image_read_bmp(const uint8_t* data, size_t len)
{
    /* --- Validate minimum size for BMP file header (14) + DIB header (40) --- */
    if (!data || len < 54) return NULL;

    /* --- Parse BMP file header (14 bytes) --- */
    if (data[0] != 'B' || data[1] != 'M') return NULL;

    /* uint32_t file_size   = read_u32_le(data + 2); */  /* not strictly needed */
    /* uint16_t reserved1   = read_u16_le(data + 6); */
    /* uint16_t reserved2   = read_u16_le(data + 8); */
    uint32_t data_offset = read_u32_le(data + 10);

    /* --- Parse DIB header (BITMAPINFOHEADER, 40 bytes minimum) --- */
    uint32_t header_size = read_u32_le(data + 14);
    if (header_size < 40) return NULL;  /* We require at least BITMAPINFOHEADER */

    int32_t  bmp_width       = (int32_t)read_u32_le(data + 18);
    int32_t  bmp_height      = (int32_t)read_u32_le(data + 22);
    /* uint16_t planes       = read_u16_le(data + 26); */
    uint16_t bits_per_pixel  = read_u16_le(data + 28);
    uint32_t compression     = read_u32_le(data + 30);
    /* uint32_t image_size   = read_u32_le(data + 34); */
    /* int32_t  x_ppm        = (int32_t)read_u32_le(data + 38); */
    /* int32_t  y_ppm        = (int32_t)read_u32_le(data + 42); */
    /* uint32_t colors_used  = read_u32_le(data + 46); */
    /* uint32_t colors_important = read_u32_le(data + 50); */

    /* We only support uncompressed (BI_RGB = 0) and BI_BITFIELDS = 3 for 32-bit */
    if (compression != 0 && compression != 3) return NULL;

    /* Determine dimensions and orientation */
    bool top_down = false;
    int32_t width  = bmp_width;
    int32_t height = bmp_height;
    if (height < 0) {
        height   = -height;
        top_down = true;
    }
    if (width <= 0 || height <= 0) return NULL;

    /* Determine channels from bits_per_pixel */
    int32_t channels;
    switch (bits_per_pixel) {
        case 8:  channels = 1; break;
        case 24: channels = 3; break;
        case 32: channels = 4; break;
        default: return NULL;  /* Unsupported bit depth */
    }

    /* Row stride in the BMP file (padded to 4-byte boundary) */
    uint32_t bytes_per_row = (uint32_t)(((int64_t)width * bits_per_pixel + 31) / 32) * 4;

    /* Validate that we have enough data */
    {
        uint64_t required = (uint64_t)data_offset + (uint64_t)bytes_per_row * (uint64_t)height;
        if (required > (uint64_t)len) return NULL;
    }

    /* For 8-bit, read the color palette (located right after the DIB header) */
    const uint8_t* palette = NULL;
    if (bits_per_pixel == 8) {
        size_t palette_offset = 14 + header_size;
        /* Each palette entry is 4 bytes: B, G, R, reserved */
        if (palette_offset + 256 * 4 > data_offset) {
            /* Palette must fit before pixel data; if not, check available space */
            if (palette_offset + 256 * 4 > len) return NULL;
        }
        palette = data + palette_offset;
    }

    /* --- Create the image array [H, W, C] as HALA_F64 --- */
    int64_t shape[3];
    int32_t ndim;
    if (channels == 1) {
        shape[0] = height;
        shape[1] = width;
        ndim = 2;
    } else {
        shape[0] = height;
        shape[1] = width;
        shape[2] = channels;
        ndim = 3;
    }

    hala_array_t* arr = hala_array_empty(ndim, shape, HALA_F64);
    if (!arr) return NULL;

    double* pixels = (double*)arr->data;

    /* --- Decode pixel data --- */
    for (int32_t y = 0; y < height; y++) {
        /* BMP row index: bottom-up unless top_down */
        int32_t src_y = top_down ? y : (height - 1 - y);
        const uint8_t* row = data + data_offset + (uint64_t)src_y * bytes_per_row;

        for (int32_t x = 0; x < width; x++) {
            int64_t dst_base = ((int64_t)y * width + x) * channels;

            if (bits_per_pixel == 8) {
                uint8_t idx = row[x];
                if (palette) {
                    /* Use palette: entry is [B, G, R, reserved] */
                    /* For grayscale BMP, typically R==G==B, we take luminance */
                    uint8_t b = palette[idx * 4 + 0];
                    uint8_t g = palette[idx * 4 + 1];
                    uint8_t r = palette[idx * 4 + 2];
                    /* Convert to grayscale if all three are equal (typical grayscale palette) */
                    /* Otherwise use standard luminance weights */
                    if (r == g && g == b) {
                        pixels[dst_base] = (double)r / 255.0;
                    } else {
                        pixels[dst_base] = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;
                    }
                } else {
                    pixels[dst_base] = (double)idx / 255.0;
                }
            }
            else if (bits_per_pixel == 24) {
                const uint8_t* px = row + x * 3;
                /* BMP stores BGR; convert to RGB */
                pixels[dst_base + 0] = (double)px[2] / 255.0;  /* R */
                pixels[dst_base + 1] = (double)px[1] / 255.0;  /* G */
                pixels[dst_base + 2] = (double)px[0] / 255.0;  /* B */
            }
            else /* bits_per_pixel == 32 */ {
                const uint8_t* px = row + x * 4;
                /* BMP stores BGRA; convert to RGBA */
                pixels[dst_base + 0] = (double)px[2] / 255.0;  /* R */
                pixels[dst_base + 1] = (double)px[1] / 255.0;  /* G */
                pixels[dst_base + 2] = (double)px[0] / 255.0;  /* B */
                pixels[dst_base + 3] = (double)px[3] / 255.0;  /* A */
            }
        }
    }

    /* --- Create image object --- */
    hala_colorspace_t cs;
    if (channels == 1)      cs = HALA_CS_GRAY;
    else if (channels == 3) cs = HALA_CS_SRGB;
    else                    cs = HALA_CS_RGBA;

    hala_image_obj_t* img = hala_image_obj_create(arr, cs);
    if (!img) {
        hala_array_decref(arr);
        return NULL;
    }

    /* The image object took ownership via incref; release our ref */
    hala_array_decref(arr);

    /* --- Fill metadata --- */
    img->metadata.width            = width;
    img->metadata.height           = height;
    img->metadata.channels         = channels;
    img->metadata.bits_per_channel = (int32_t)bits_per_pixel / channels;
    img->metadata.pixel_dtype      = HALA_F64;
    img->metadata.source_format    = HALA_IMG_FMT_BMP;
    img->metadata.file_size_bytes  = (int64_t)len;

    return img;
}

/* ══════════════════════════════════════════════════════════════════
 *  BMP Writer
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_status_t hala_image_write_bmp(const hala_image_obj_t* img,
                                               uint8_t** out, size_t* len)
{
    if (!img || !out || !len) return HALA_ERR_NULL_PTR;
    if (!img->data)           return HALA_ERR_NULL_PTR;

    const hala_array_t* arr = img->data;

    /* Extract dimensions from array shape */
    int64_t height, width;
    int32_t channels;

    if (arr->ndim == 2) {
        height   = arr->shape[0];
        width    = arr->shape[1];
        channels = 1;
    } else if (arr->ndim == 3) {
        height   = arr->shape[0];
        width    = arr->shape[1];
        channels = (int32_t)arr->shape[2];
    } else {
        return HALA_ERR_SHAPE;
    }

    if (width <= 0 || height <= 0) return HALA_ERR_SHAPE;
    if (channels != 1 && channels != 3 && channels != 4) return HALA_ERR_SHAPE;

    /* Determine BMP parameters */
    uint16_t bits_per_pixel;
    uint32_t palette_size = 0;  /* bytes for palette */

    if (channels == 1) {
        bits_per_pixel = 8;
        palette_size   = 256 * 4;  /* 256 RGBQUAD entries */
    } else if (channels == 3) {
        bits_per_pixel = 24;
    } else {
        bits_per_pixel = 32;
    }

    /* Row stride padded to 4-byte boundary */
    uint32_t bytes_per_row = (uint32_t)(((int64_t)width * bits_per_pixel + 31) / 32) * 4;
    uint32_t pixel_data_size = bytes_per_row * (uint32_t)height;

    /* File layout sizes */
    uint32_t file_header_size = 14;
    uint32_t dib_header_size  = 40;  /* BITMAPINFOHEADER */
    uint32_t data_offset      = file_header_size + dib_header_size + palette_size;
    uint32_t file_size        = data_offset + pixel_data_size;

    /* Allocate output buffer */
    uint8_t* buf = (uint8_t*)hala_alloc(file_size);
    if (!buf) return HALA_ERR_ALLOC;
    memset(buf, 0, file_size);

    /* --- Write BMP file header (14 bytes) --- */
    buf[0] = 'B';
    buf[1] = 'M';
    write_u32_le(buf + 2,  file_size);
    write_u16_le(buf + 6,  0);  /* reserved1 */
    write_u16_le(buf + 8,  0);  /* reserved2 */
    write_u32_le(buf + 10, data_offset);

    /* --- Write DIB header (BITMAPINFOHEADER, 40 bytes) --- */
    write_u32_le(buf + 14, dib_header_size);
    write_u32_le(buf + 18, (uint32_t)width);
    write_u32_le(buf + 22, (uint32_t)height);  /* positive = bottom-up */
    write_u16_le(buf + 26, 1);                 /* planes */
    write_u16_le(buf + 28, bits_per_pixel);
    write_u32_le(buf + 30, 0);                 /* compression = BI_RGB */
    write_u32_le(buf + 34, pixel_data_size);
    write_u32_le(buf + 38, 2835);              /* x pixels per meter (~72 DPI) */
    write_u32_le(buf + 42, 2835);              /* y pixels per meter (~72 DPI) */

    if (channels == 1) {
        write_u32_le(buf + 46, 256);           /* colors used */
        write_u32_le(buf + 50, 256);           /* colors important */
    } else {
        write_u32_le(buf + 46, 0);
        write_u32_le(buf + 50, 0);
    }

    /* --- Write grayscale palette if 8-bit --- */
    if (channels == 1) {
        uint8_t* pal = buf + file_header_size + dib_header_size;
        for (int i = 0; i < 256; i++) {
            pal[i * 4 + 0] = (uint8_t)i;  /* B */
            pal[i * 4 + 1] = (uint8_t)i;  /* G */
            pal[i * 4 + 2] = (uint8_t)i;  /* R */
            pal[i * 4 + 3] = 0;           /* reserved */
        }
    }

    /* --- Write pixel data (bottom-up, BGR/BGRA order) --- */

    for (int64_t y = 0; y < height; y++) {
        /* BMP row: bottom-up, so row 0 in BMP = last row of image */
        int64_t src_y = height - 1 - y;
        uint8_t* row = buf + data_offset + (uint64_t)y * bytes_per_row;

        for (int64_t x = 0; x < width; x++) {
            int64_t src_base = (src_y * width + x) * channels;

            if (channels == 1) {
                /* Grayscale: clamp and quantize */
                double v = sample_unit_channel(arr, src_base);
                if (v < 0.0) v = 0.0;
                if (v > 1.0) v = 1.0;
                row[x] = (uint8_t)(v * 255.0 + 0.5);
            }
            else if (channels == 3) {
                /* RGB -> BGR */
                double r = sample_unit_channel(arr, src_base + 0);
                double g = sample_unit_channel(arr, src_base + 1);
                double b = sample_unit_channel(arr, src_base + 2);
                if (r < 0.0) r = 0.0; if (r > 1.0) r = 1.0;
                if (g < 0.0) g = 0.0; if (g > 1.0) g = 1.0;
                if (b < 0.0) b = 0.0; if (b > 1.0) b = 1.0;
                row[x * 3 + 0] = (uint8_t)(b * 255.0 + 0.5);  /* B */
                row[x * 3 + 1] = (uint8_t)(g * 255.0 + 0.5);  /* G */
                row[x * 3 + 2] = (uint8_t)(r * 255.0 + 0.5);  /* R */
            }
            else /* channels == 4 */ {
                /* RGBA -> BGRA */
                double r = sample_unit_channel(arr, src_base + 0);
                double g = sample_unit_channel(arr, src_base + 1);
                double b = sample_unit_channel(arr, src_base + 2);
                double a = sample_unit_channel(arr, src_base + 3);
                if (r < 0.0) r = 0.0; if (r > 1.0) r = 1.0;
                if (g < 0.0) g = 0.0; if (g > 1.0) g = 1.0;
                if (b < 0.0) b = 0.0; if (b > 1.0) b = 1.0;
                if (a < 0.0) a = 0.0; if (a > 1.0) a = 1.0;
                row[x * 4 + 0] = (uint8_t)(b * 255.0 + 0.5);  /* B */
                row[x * 4 + 1] = (uint8_t)(g * 255.0 + 0.5);  /* G */
                row[x * 4 + 2] = (uint8_t)(r * 255.0 + 0.5);  /* R */
                row[x * 4 + 3] = (uint8_t)(a * 255.0 + 0.5);  /* A */
            }
        }
        /* Padding bytes are already zero from memset */
    }

    *out = buf;
    *len = (size_t)file_size;
    return HALA_OK;
}
