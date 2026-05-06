/**
 * hala_image_io.h - Image I/O and metadata management
 *
 * Part of HaLa Image/CV/Video subsystem (Direction 11, Topic 02).
 *
 * Frozen objects:
 *   1. Image object (hala_image_obj_t)
 *   2. Metadata archive (hala_image_metadata_t)
 *   3. Read/Write mapping table (hala_image_format_t / hala_image_codec_info_t)
 *   4. Compatibility report (hala_image_compat_report_t)
 *
 * Supported formats (self-implemented, no external dependencies):
 *   - BMP (read/write, 8/24/32-bit, uncompressed)
 *   - TGA (read/write, 8/24/32-bit, uncompressed + RLE)
 *   - PPM/PGM/PBM (Netpbm family, read/write, ASCII + binary)
 *   - QOI (Quite OK Image, read/write)
 *   - Raw pixel data (read/write with explicit format descriptor)
 *
 * Future (planned but not yet implemented):
 *   - PNG (self-implemented deflate/inflate)
 *   - JPEG (self-implemented DCT codec)
 *   - TIFF (baseline)
 *   - EXR (OpenEXR-compatible, half-float HDR)
 */
#ifndef HALA_IMAGE_IO_H
#define HALA_IMAGE_IO_H

#include "hala_platform.h"
#include "hala_array.h"
#include "hala_pixel.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════════
 *  1. Image Format Enumeration & Codec Info (Read/Write Mapping Table)
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_IMG_FMT_UNKNOWN = 0,
    HALA_IMG_FMT_BMP     = 1,
    HALA_IMG_FMT_TGA     = 2,
    HALA_IMG_FMT_PPM     = 3,   /* PPM (P3/P6) */
    HALA_IMG_FMT_PGM     = 4,   /* PGM (P2/P5) */
    HALA_IMG_FMT_PBM     = 5,   /* PBM (P1/P4) */
    HALA_IMG_FMT_QOI     = 6,   /* Quite OK Image */
    HALA_IMG_FMT_RAW     = 7,   /* Raw pixel data */
    HALA_IMG_FMT_PNG     = 8,   /* Planned */
    HALA_IMG_FMT_JPEG    = 9,   /* Planned */
    HALA_IMG_FMT_TIFF    = 10,  /* Planned */
    HALA_IMG_FMT_EXR     = 11,  /* Planned */
    HALA_IMG_FMT_COUNT   = 12
} hala_image_format_t;

typedef struct {
    hala_image_format_t id;
    const char*         name;
    const char*         extension;      /* Primary file extension */
    const char*         mime_type;
    bool                can_read;
    bool                can_write;
    bool                supports_alpha;
    bool                supports_16bit;
    bool                supports_float;
    bool                supports_hdr;
    int32_t             max_channels;
} hala_image_codec_info_t;

/** Get codec info for a format. */
HALA_EXPORT const hala_image_codec_info_t* hala_image_codec_get_info(hala_image_format_t fmt);

/** Detect format from file extension (case-insensitive). */
HALA_EXPORT hala_image_format_t hala_image_detect_format_ext(const char* filename);

/** Detect format from file header (magic bytes). */
HALA_EXPORT hala_image_format_t hala_image_detect_format_magic(const uint8_t* data, size_t len);

/* ══════════════════════════════════════════════════════════════════
 *  2. Image Metadata Archive
 * ══════════════════════════════════════════════════════════════════ */

#define HALA_METADATA_MAX_ENTRIES 64
#define HALA_METADATA_KEY_LEN    64
#define HALA_METADATA_VAL_LEN    256

typedef struct {
    char key[HALA_METADATA_KEY_LEN];
    char value[HALA_METADATA_VAL_LEN];
} hala_metadata_entry_t;

typedef struct {
    /* Core image properties */
    int64_t             width;
    int64_t             height;
    int32_t             channels;
    int32_t             bits_per_channel;
    hala_dtype_t        pixel_dtype;
    hala_colorspace_t   colorspace;
    hala_image_format_t source_format;

    /* File info */
    int64_t             file_size_bytes;
    char                filename[512];

    /* DPI / physical size */
    double              dpi_x;
    double              dpi_y;

    /* Extended key-value metadata */
    hala_metadata_entry_t entries[HALA_METADATA_MAX_ENTRIES];
    int32_t               num_entries;
} hala_image_metadata_t;

/** Create empty metadata. */
HALA_EXPORT hala_image_metadata_t hala_image_metadata_create(void);

/** Add a key-value entry. Returns HALA_OK or error. */
HALA_EXPORT hala_status_t hala_image_metadata_set(
    hala_image_metadata_t* meta,
    const char* key,
    const char* value
);

/** Get a value by key. Returns NULL if not found. */
HALA_EXPORT const char* hala_image_metadata_get(
    const hala_image_metadata_t* meta,
    const char* key
);

/** Remove a key-value entry. */
HALA_EXPORT hala_status_t hala_image_metadata_remove(
    hala_image_metadata_t* meta,
    const char* key
);

/** Print metadata to stdout. */
HALA_EXPORT void hala_image_metadata_print(const hala_image_metadata_t* meta);

/* ══════════════════════════════════════════════════════════════════
 *  3. Image Object
 * ══════════════════════════════════════════════════════════════════ */

/**
 * High-level image object that bundles pixel data with metadata.
 * This is the primary interchange type for the image subsystem.
 */
typedef struct {
    hala_array_t*           data;       /* Pixel data [H, W] or [H, W, C] */
    hala_image_metadata_t   metadata;
    hala_colorspace_t       colorspace;
    int32_t                 refcount;
} hala_image_obj_t;

/** Create an image object from an array (takes ownership via incref). */
HALA_EXPORT hala_image_obj_t* hala_image_obj_create(
    hala_array_t*     data,
    hala_colorspace_t cs
);

/** Create an empty image object with given dimensions. */
HALA_EXPORT hala_image_obj_t* hala_image_obj_empty(
    int64_t width,
    int64_t height,
    int32_t channels,
    hala_dtype_t dtype,
    hala_colorspace_t cs
);

/** Increment reference count. */
HALA_EXPORT void hala_image_obj_incref(hala_image_obj_t* img);

/** Decrement reference count (frees when zero). */
HALA_EXPORT void hala_image_obj_decref(hala_image_obj_t* img);

/** Deep copy. */
HALA_EXPORT hala_image_obj_t* hala_image_obj_copy(const hala_image_obj_t* img);

/** Get image dimensions. */
HALA_EXPORT int64_t hala_image_obj_width(const hala_image_obj_t* img);
HALA_EXPORT int64_t hala_image_obj_height(const hala_image_obj_t* img);
HALA_EXPORT int32_t hala_image_obj_channels(const hala_image_obj_t* img);

/* ══════════════════════════════════════════════════════════════════
 *  4. Image Read/Write
 * ══════════════════════════════════════════════════════════════════ */

/**
 * Read an image from file.
 * Format is auto-detected from extension and magic bytes.
 */
HALA_EXPORT hala_image_obj_t* hala_image_read(const char* filename);

/**
 * Read an image from memory buffer.
 */
HALA_EXPORT hala_image_obj_t* hala_image_read_memory(
    const uint8_t* data,
    size_t         len,
    hala_image_format_t fmt_hint
);

/**
 * Write an image to file.
 * Format is determined from extension or explicit format parameter.
 */
HALA_EXPORT hala_status_t hala_image_write(
    const hala_image_obj_t* img,
    const char*             filename,
    hala_image_format_t     fmt   /* HALA_IMG_FMT_UNKNOWN = auto-detect */
);

/**
 * Write an image to memory buffer.
 * Caller must free the returned buffer with hala_free().
 */
HALA_EXPORT hala_status_t hala_image_write_memory(
    const hala_image_obj_t* img,
    hala_image_format_t     fmt,
    uint8_t**               out_data,
    size_t*                 out_len
);

/* ── Format-specific readers ── */
HALA_EXPORT hala_image_obj_t* hala_image_read_bmp(const uint8_t* data, size_t len);
HALA_EXPORT hala_image_obj_t* hala_image_read_tga(const uint8_t* data, size_t len);
HALA_EXPORT hala_image_obj_t* hala_image_read_ppm(const uint8_t* data, size_t len);
HALA_EXPORT hala_image_obj_t* hala_image_read_pgm(const uint8_t* data, size_t len);
HALA_EXPORT hala_image_obj_t* hala_image_read_pbm(const uint8_t* data, size_t len);
HALA_EXPORT hala_image_obj_t* hala_image_read_qoi(const uint8_t* data, size_t len);

/* ── Format-specific writers ── */
HALA_EXPORT hala_status_t hala_image_write_bmp(const hala_image_obj_t* img, uint8_t** out, size_t* len);
HALA_EXPORT hala_status_t hala_image_write_tga(const hala_image_obj_t* img, uint8_t** out, size_t* len);
HALA_EXPORT hala_status_t hala_image_write_ppm(const hala_image_obj_t* img, uint8_t** out, size_t* len);
HALA_EXPORT hala_status_t hala_image_write_pgm(const hala_image_obj_t* img, uint8_t** out, size_t* len);
HALA_EXPORT hala_status_t hala_image_write_qoi(const hala_image_obj_t* img, uint8_t** out, size_t* len);

/* ══════════════════════════════════════════════════════════════════
 *  5. Compatibility Report
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_image_format_t format;
    bool                can_encode;         /* Can this image be encoded? */
    bool                alpha_preserved;    /* Will alpha survive? */
    bool                precision_loss;     /* Will bit depth be reduced? */
    bool                colorspace_loss;    /* Will colorspace info be lost? */
    int32_t             max_width;
    int32_t             max_height;
    int32_t             max_channels;
    const char*         notes;
} hala_image_compat_report_t;

/**
 * Check compatibility of an image with a target format.
 */
HALA_EXPORT hala_image_compat_report_t hala_image_check_compat(
    const hala_image_obj_t* img,
    hala_image_format_t     target_fmt
);

/** Print compatibility report. */
HALA_EXPORT void hala_image_compat_report_print(const hala_image_compat_report_t* report);

/* ══════════════════════════════════════════════════════════════════
 *  6. Image Creation Utilities
 * ══════════════════════════════════════════════════════════════════ */

/** Create a solid color image. */
HALA_EXPORT hala_image_obj_t* hala_image_create_solid(
    int64_t width, int64_t height,
    const hala_pixel_t* color
);

/** Create a checkerboard test pattern. */
HALA_EXPORT hala_image_obj_t* hala_image_create_checkerboard(
    int64_t width, int64_t height,
    int32_t tile_size,
    const hala_pixel_t* color_a,
    const hala_pixel_t* color_b
);

/** Create a gradient test image (horizontal). */
HALA_EXPORT hala_image_obj_t* hala_image_create_gradient(
    int64_t width, int64_t height,
    const hala_pixel_t* from,
    const hala_pixel_t* to
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_IMAGE_IO_H */
