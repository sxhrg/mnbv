/**
 * image_codec_qoi.c - QOI (Quite OK Image) format encoder/decoder
 *
 * Self-contained implementation of the QOI specification.
 * https://qoiformat.org/qoi-specification.pdf
 *
 * QOI header (14 bytes):
 *   magic "qoif" (4), width (4 BE), height (4 BE),
 *   channels (1: 3=RGB, 4=RGBA), colorspace (1: 0=sRGB, 1=linear)
 *
 * QOI end marker (8 bytes):
 *   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01
 */
#define HALA_BUILDING
#include "hala_image_io.h"
#include <string.h>
#include <stdlib.h>

/* ── QOI constants ─────────────────────────────────────────────── */
#define QOI_MAGIC_SIZE    4
#define QOI_HEADER_SIZE   14
#define QOI_END_SIZE      8
#define QOI_INDEX_SIZE    64

#define QOI_OP_INDEX  0x00  /* 00xxxxxx */
#define QOI_OP_DIFF   0x40  /* 01xxxxxx */
#define QOI_OP_LUMA   0x80  /* 10xxxxxx */
#define QOI_OP_RUN    0xC0  /* 11xxxxxx */
#define QOI_OP_RGB    0xFE  /* 11111110 */
#define QOI_OP_RGBA   0xFF  /* 11111111 */

#define QOI_MASK_2    0xC0  /* Top 2 bits */

static const uint8_t qoi_magic[4] = { 'q', 'o', 'i', 'f' };
static const uint8_t qoi_end[8]   = { 0,0,0,0,0,0,0,1 };

/* ── Pixel type for internal use ───────────────────────────────── */
typedef struct {
    uint8_t r, g, b, a;
} qoi_rgba_t;

/* ── Static helpers ────────────────────────────────────────────── */

static uint32_t read_u32_be(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] <<  8) |
           ((uint32_t)p[3]);
}

static void write_u32_be(uint8_t* p, uint32_t val) {
    p[0] = (uint8_t)(val >> 24);
    p[1] = (uint8_t)(val >> 16);
    p[2] = (uint8_t)(val >>  8);
    p[3] = (uint8_t)(val);
}

static int qoi_hash(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return (r * 3 + g * 5 + b * 7 + a * 11) % QOI_INDEX_SIZE;
}

static uint8_t clamp_f64_to_u8(double v) {
    double scaled = v * 255.0 + 0.5;
    if (scaled < 0.0)   return 0;
    if (scaled > 255.0)  return 255;
    return (uint8_t)scaled;
}

static double qoi_sample_unit_channel(const hala_array_t* arr, int64_t flat_idx) {
    double v = hala_array_get_f64(arr, flat_idx);
    if (arr->dtype == HALA_U8)
        return v / 255.0;
    return v;
}

/* ══════════════════════════════════════════════════════════════════
 *  QOI Decoder
 * ══════════════════════════════════════════════════════════════════ */

hala_image_obj_t* hala_image_read_qoi(const uint8_t* data, size_t len) {
    if (!data || len < QOI_HEADER_SIZE + QOI_END_SIZE) {
        return NULL;
    }

    /* Verify magic */
    if (memcmp(data, qoi_magic, QOI_MAGIC_SIZE) != 0) {
        return NULL;
    }

    /* Parse header */
    uint32_t width      = read_u32_be(data + 4);
    uint32_t height     = read_u32_be(data + 8);
    uint8_t  channels   = data[12];
    uint8_t  colorspace = data[13];

    /* Validate */
    if (width == 0 || height == 0) return NULL;
    if (channels != 3 && channels != 4) return NULL;
    if (colorspace > 1) return NULL;

    /* Guard against overflow */
    uint64_t total_pixels = (uint64_t)width * (uint64_t)height;
    if (total_pixels > (uint64_t)400000000) return NULL;  /* ~400M pixel limit */

    /* Create output array: [H, W, C] as HALA_F64 */
    int64_t shape[3] = { (int64_t)height, (int64_t)width, (int64_t)channels };
    hala_array_t* arr = hala_array_empty(3, shape, HALA_F64);
    if (!arr) return NULL;

    double* out_data = (double*)arr->data;

    /* Initialize decoder state */
    qoi_rgba_t index[QOI_INDEX_SIZE];
    memset(index, 0, sizeof(index));

    qoi_rgba_t prev;
    prev.r = 0;
    prev.g = 0;
    prev.b = 0;
    prev.a = 255;

    size_t pos = QOI_HEADER_SIZE;
    size_t data_end = len - QOI_END_SIZE;  /* Don't read into end marker */
    uint64_t pixel_idx = 0;
    int run = 0;

    while (pixel_idx < total_pixels) {
        if (run > 0) {
            /* Still in a run, repeat previous pixel */
            run--;
        } else if (pos < data_end) {
            uint8_t b1 = data[pos++];

            if (b1 == QOI_OP_RGB) {
                /* QOI_OP_RGB: tag + r + g + b */
                if (pos + 3 > data_end) goto fail;
                prev.r = data[pos++];
                prev.g = data[pos++];
                prev.b = data[pos++];
            } else if (b1 == QOI_OP_RGBA) {
                /* QOI_OP_RGBA: tag + r + g + b + a */
                if (pos + 4 > data_end) goto fail;
                prev.r = data[pos++];
                prev.g = data[pos++];
                prev.b = data[pos++];
                prev.a = data[pos++];
            } else if ((b1 & QOI_MASK_2) == QOI_OP_INDEX) {
                /* QOI_OP_INDEX: 6-bit index */
                prev = index[b1 & 0x3F];
            } else if ((b1 & QOI_MASK_2) == QOI_OP_DIFF) {
                /* QOI_OP_DIFF: 2-bit dr, dg, db with bias +2 */
                prev.r += ((b1 >> 4) & 0x03) - 2;
                prev.g += ((b1 >> 2) & 0x03) - 2;
                prev.b += ( b1       & 0x03) - 2;
            } else if ((b1 & QOI_MASK_2) == QOI_OP_LUMA) {
                /* QOI_OP_LUMA: 6-bit dg + 1 byte (4-bit dr-dg, 4-bit db-dg) */
                if (pos >= data_end) goto fail;
                uint8_t b2 = data[pos++];
                int vg = (b1 & 0x3F) - 32;
                int vr = vg + ((b2 >> 4) & 0x0F) - 8;
                int vb = vg + ( b2       & 0x0F) - 8;
                prev.r += (uint8_t)vr;
                prev.g += (uint8_t)vg;
                prev.b += (uint8_t)vb;
            } else if ((b1 & QOI_MASK_2) == QOI_OP_RUN) {
                /* QOI_OP_RUN: 6-bit run length, bias -1 (1..62) */
                run = (b1 & 0x3F);  /* This gives 0..61, representing run of 1..62 */
                /* run variable holds remaining repeats after the first pixel write below */
            }

            /* Update index table */
            index[qoi_hash(prev.r, prev.g, prev.b, prev.a)] = prev;
        } else {
            /* Ran out of data before all pixels decoded */
            break;
        }

        /* Write pixel to output array */
        size_t base = (size_t)(pixel_idx * channels);
        out_data[base + 0] = prev.r / 255.0;
        out_data[base + 1] = prev.g / 255.0;
        out_data[base + 2] = prev.b / 255.0;
        if (channels == 4) {
            out_data[base + 3] = prev.a / 255.0;
        }
        pixel_idx++;
    }

    /* Create image object */
    hala_colorspace_t cs = (channels == 4) ? HALA_CS_RGBA : HALA_CS_SRGB;
    if (colorspace == 1) {
        cs = (channels == 4) ? HALA_CS_RGBA : HALA_CS_RGB;
    }

    hala_image_obj_t* img = hala_image_obj_create(arr, cs);
    if (!img) {
        hala_array_decref(arr);
        return NULL;
    }

    /* Fill metadata */
    img->metadata.width            = width;
    img->metadata.height           = height;
    img->metadata.channels         = channels;
    img->metadata.bits_per_channel = 8;
    img->metadata.pixel_dtype      = HALA_F64;
    img->metadata.source_format    = HALA_IMG_FMT_QOI;

    hala_array_decref(arr);  /* img holds a ref now */
    return img;

fail:
    hala_array_decref(arr);
    return NULL;
}

/* ══════════════════════════════════════════════════════════════════
 *  QOI Encoder
 * ══════════════════════════════════════════════════════════════════ */

hala_status_t hala_image_write_qoi(const hala_image_obj_t* img,
                                   uint8_t** out, size_t* out_len) {
    if (!img || !out || !out_len) return HALA_ERR_NULL_PTR;
    if (!img->data) return HALA_ERR_NULL_PTR;

    const hala_array_t* arr = img->data;

    /* Determine dimensions */
    int64_t height, width;
    int32_t channels;

    if (arr->ndim == 3) {
        height   = arr->shape[0];
        width    = arr->shape[1];
        channels = (int32_t)arr->shape[2];
    } else if (arr->ndim == 2) {
        /* Grayscale: treat as 3-channel (R=G=B) */
        height   = arr->shape[0];
        width    = arr->shape[1];
        channels = 3;
    } else {
        return HALA_ERR_SHAPE;
    }

    if (channels != 3 && channels != 4) {
        return HALA_ERR_SHAPE;
    }
    if (width <= 0 || height <= 0) return HALA_ERR_SHAPE;
    if (width > 0x7FFFFFFF || height > 0x7FFFFFFF) return HALA_ERR_SHAPE;

    uint64_t total_pixels = (uint64_t)width * (uint64_t)height;

    /* Worst case: header + every pixel as QOI_OP_RGBA (5 bytes) + end marker */
    size_t max_size = QOI_HEADER_SIZE
                    + (size_t)(total_pixels * 5)
                    + QOI_END_SIZE
                    + 1;  /* safety */

    uint8_t* buf = (uint8_t*)hala_alloc(max_size);
    if (!buf) return HALA_ERR_ALLOC;

    /* Write header */
    memcpy(buf, qoi_magic, QOI_MAGIC_SIZE);
    write_u32_be(buf + 4, (uint32_t)width);
    write_u32_be(buf + 8, (uint32_t)height);
    buf[12] = (uint8_t)channels;

    /* Determine colorspace byte */
    uint8_t cs_byte = 0;  /* sRGB with linear alpha */
    if (img->colorspace == HALA_CS_RGB || img->colorspace == HALA_CS_RGBA) {
        cs_byte = 1;  /* all channels linear */
    }
    buf[13] = cs_byte;

    size_t pos = QOI_HEADER_SIZE;

    /* Encoder state */
    qoi_rgba_t index[QOI_INDEX_SIZE];
    memset(index, 0, sizeof(index));

    qoi_rgba_t prev;
    prev.r = 0;
    prev.g = 0;
    prev.b = 0;
    prev.a = 255;

    int run = 0;
    int src_channels = (arr->ndim == 3) ? (int)arr->shape[2] : 1;

    for (uint64_t px = 0; px < total_pixels; px++) {
        /* Read current pixel from array */
        qoi_rgba_t cur;
        if (src_channels == 1) {
            /* Grayscale -> replicate to RGB */
            uint8_t v = clamp_f64_to_u8(qoi_sample_unit_channel(arr, (int64_t)px));
            cur.r = v;
            cur.g = v;
            cur.b = v;
            cur.a = 255;
        } else {
            int64_t base = (int64_t)(px * (uint64_t)src_channels);
            cur.r = clamp_f64_to_u8(qoi_sample_unit_channel(arr, base + 0));
            cur.g = clamp_f64_to_u8(qoi_sample_unit_channel(arr, base + 1));
            cur.b = clamp_f64_to_u8(qoi_sample_unit_channel(arr, base + 2));
            cur.a = (src_channels >= 4)
                ? clamp_f64_to_u8(qoi_sample_unit_channel(arr, base + 3))
                : 255;
        }

        /* Check for run */
        if (cur.r == prev.r && cur.g == prev.g &&
            cur.b == prev.b && cur.a == prev.a) {
            run++;
            if (run == 62 || px == total_pixels - 1) {
                /* Flush run */
                buf[pos++] = (uint8_t)(QOI_OP_RUN | (run - 1));
                run = 0;
            }
            prev = cur;
            continue;
        }

        /* Flush any pending run before encoding a different pixel */
        if (run > 0) {
            buf[pos++] = (uint8_t)(QOI_OP_RUN | (run - 1));
            run = 0;
        }

        /* Check index */
        int hash = qoi_hash(cur.r, cur.g, cur.b, cur.a);
        if (index[hash].r == cur.r && index[hash].g == cur.g &&
            index[hash].b == cur.b && index[hash].a == cur.a) {
            buf[pos++] = (uint8_t)(QOI_OP_INDEX | hash);
            prev = cur;
            index[hash] = cur;
            continue;
        }

        /* Update index */
        index[hash] = cur;

        if (cur.a != prev.a) {
            /* Alpha changed: must use QOI_OP_RGBA */
            buf[pos++] = QOI_OP_RGBA;
            buf[pos++] = cur.r;
            buf[pos++] = cur.g;
            buf[pos++] = cur.b;
            buf[pos++] = cur.a;
            prev = cur;
            continue;
        }

        /* Alpha unchanged: try diff/luma/rgb */
        int8_t dr = (int8_t)cur.r - (int8_t)prev.r;
        int8_t dg = (int8_t)cur.g - (int8_t)prev.g;
        int8_t db = (int8_t)cur.b - (int8_t)prev.b;

        if (dr >= -2 && dr <= 1 &&
            dg >= -2 && dg <= 1 &&
            db >= -2 && db <= 1) {
            /* QOI_OP_DIFF */
            buf[pos++] = (uint8_t)(QOI_OP_DIFF |
                                   ((dr + 2) << 4) |
                                   ((dg + 2) << 2) |
                                   ( db + 2));
        } else {
            int8_t dr_dg = dr - dg;
            int8_t db_dg = db - dg;

            if (dg >= -32 && dg <= 31 &&
                dr_dg >= -8 && dr_dg <= 7 &&
                db_dg >= -8 && db_dg <= 7) {
                /* QOI_OP_LUMA */
                buf[pos++] = (uint8_t)(QOI_OP_LUMA | (dg + 32));
                buf[pos++] = (uint8_t)(((dr_dg + 8) << 4) | (db_dg + 8));
            } else {
                /* QOI_OP_RGB */
                buf[pos++] = QOI_OP_RGB;
                buf[pos++] = cur.r;
                buf[pos++] = cur.g;
                buf[pos++] = cur.b;
            }
        }

        prev = cur;
    }

    /* Write end marker */
    memcpy(buf + pos, qoi_end, QOI_END_SIZE);
    pos += QOI_END_SIZE;

    *out     = buf;
    *out_len = pos;
    return HALA_OK;
}
