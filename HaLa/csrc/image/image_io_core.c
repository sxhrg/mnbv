/**
 * image_io_core.c - Image I/O core: codec table, metadata, image object,
 *                   read/write dispatch, compatibility, creation utilities.
 */
#define HALA_BUILDING
#include "hala_image_io.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>

HALA_EXPORT hala_status_t hala_image_write_pbm(const hala_image_obj_t* img,
                                               uint8_t** out_data,
                                               size_t* out_len);

/* ══════════════════════════════════════════════════════════════════
 *  A. Codec Info Table
 * ══════════════════════════════════════════════════════════════════ */

static const hala_image_codec_info_t s_codec_table[HALA_IMG_FMT_COUNT] = {
    /* UNKNOWN */
    { HALA_IMG_FMT_UNKNOWN, "Unknown", "", "",
      false, false, false, false, false, false, 0 },
    /* BMP */
    { HALA_IMG_FMT_BMP, "BMP", ".bmp", "image/bmp",
      true, true, true, false, false, false, 4 },
    /* TGA */
    { HALA_IMG_FMT_TGA, "TGA", ".tga", "image/x-tga",
      true, true, true, false, false, false, 4 },
    /* PPM */
    { HALA_IMG_FMT_PPM, "PPM", ".ppm", "image/x-portable-pixmap",
      true, true, false, false, false, false, 3 },
    /* PGM */
    { HALA_IMG_FMT_PGM, "PGM", ".pgm", "image/x-portable-graymap",
      true, true, false, false, false, false, 1 },
    /* PBM */
    { HALA_IMG_FMT_PBM, "PBM", ".pbm", "image/x-portable-bitmap",
      true, true, false, false, false, false, 1 },
    /* QOI */
    { HALA_IMG_FMT_QOI, "QOI", ".qoi", "image/qoi",
      true, true, true, false, false, false, 4 },
    /* RAW */
    { HALA_IMG_FMT_RAW, "Raw", ".raw", "application/octet-stream",
      true, true, true, true, true, false, 8 },
    /* PNG (planned) */
    { HALA_IMG_FMT_PNG, "PNG", ".png", "image/png",
      false, false, true, true, false, false, 4 },
    /* JPEG (planned) */
    { HALA_IMG_FMT_JPEG, "JPEG", ".jpg", "image/jpeg",
      false, false, false, false, false, false, 3 },
    /* TIFF (planned) */
    { HALA_IMG_FMT_TIFF, "TIFF", ".tiff", "image/tiff",
      false, false, true, true, true, false, 8 },
    /* EXR (planned) */
    { HALA_IMG_FMT_EXR, "EXR", ".exr", "image/x-exr",
      false, false, true, true, true, true, 4 },
};

/* ══════════════════════════════════════════════════════════════════
 *  B. hala_image_codec_get_info
 * ══════════════════════════════════════════════════════════════════ */

const hala_image_codec_info_t* hala_image_codec_get_info(hala_image_format_t fmt)
{
    if (fmt < 0 || fmt >= HALA_IMG_FMT_COUNT)
        return NULL;
    return &s_codec_table[fmt];
}

/* ══════════════════════════════════════════════════════════════════
 *  C. hala_image_detect_format_ext
 * ══════════════════════════════════════════════════════════════════ */

hala_image_format_t hala_image_detect_format_ext(const char* filename)
{
    if (!filename) return HALA_IMG_FMT_UNKNOWN;

    const char* dot = NULL;
    for (const char* p = filename; *p; ++p) {
        if (*p == '.') dot = p;
    }
    if (!dot) return HALA_IMG_FMT_UNKNOWN;

    /* Lower-case copy of extension (max 15 chars) */
    char ext[16];
    int i = 0;
    for (const char* p = dot; *p && i < 15; ++p, ++i)
        ext[i] = (char)tolower((unsigned char)*p);
    ext[i] = '\0';

    if (strcmp(ext, ".bmp")  == 0) return HALA_IMG_FMT_BMP;
    if (strcmp(ext, ".tga")  == 0) return HALA_IMG_FMT_TGA;
    if (strcmp(ext, ".ppm")  == 0) return HALA_IMG_FMT_PPM;
    if (strcmp(ext, ".pgm")  == 0) return HALA_IMG_FMT_PGM;
    if (strcmp(ext, ".pbm")  == 0) return HALA_IMG_FMT_PBM;
    if (strcmp(ext, ".qoi")  == 0) return HALA_IMG_FMT_QOI;
    if (strcmp(ext, ".raw")  == 0) return HALA_IMG_FMT_RAW;
    if (strcmp(ext, ".png")  == 0) return HALA_IMG_FMT_PNG;
    if (strcmp(ext, ".jpg")  == 0) return HALA_IMG_FMT_JPEG;
    if (strcmp(ext, ".jpeg") == 0) return HALA_IMG_FMT_JPEG;
    if (strcmp(ext, ".tiff") == 0) return HALA_IMG_FMT_TIFF;
    if (strcmp(ext, ".tif")  == 0) return HALA_IMG_FMT_TIFF;
    if (strcmp(ext, ".exr")  == 0) return HALA_IMG_FMT_EXR;

    return HALA_IMG_FMT_UNKNOWN;
}

/* ══════════════════════════════════════════════════════════════════
 *  D. hala_image_detect_format_magic
 * ══════════════════════════════════════════════════════════════════ */

hala_image_format_t hala_image_detect_format_magic(const uint8_t* data, size_t len)
{
    if (!data || len < 2) return HALA_IMG_FMT_UNKNOWN;

    /* BMP: 'BM' */
    if (len >= 2 && data[0] == 'B' && data[1] == 'M')
        return HALA_IMG_FMT_BMP;

    /* PNG: 0x89 'P' 'N' 'G' */
    if (len >= 4 && data[0] == 0x89 && data[1] == 'P' &&
        data[2] == 'N' && data[3] == 'G')
        return HALA_IMG_FMT_PNG;

    /* JPEG: FF D8 FF */
    if (len >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF)
        return HALA_IMG_FMT_JPEG;

    /* QOI: "qoif" */
    if (len >= 4 && memcmp(data, "qoif", 4) == 0)
        return HALA_IMG_FMT_QOI;

    /* PPM: P3 or P6 */
    if (len >= 2 && data[0] == 'P' && (data[1] == '3' || data[1] == '6'))
        return HALA_IMG_FMT_PPM;

    /* PGM: P2 or P5 */
    if (len >= 2 && data[0] == 'P' && (data[1] == '2' || data[1] == '5'))
        return HALA_IMG_FMT_PGM;

    /* PBM: P1 or P4 */
    if (len >= 2 && data[0] == 'P' && (data[1] == '1' || data[1] == '4'))
        return HALA_IMG_FMT_PBM;

    /* TIFF: II*\0 (little-endian) or MM\0* (big-endian) */
    if (len >= 4) {
        if (data[0] == 'I' && data[1] == 'I' && data[2] == 42 && data[3] == 0)
            return HALA_IMG_FMT_TIFF;
        if (data[0] == 'M' && data[1] == 'M' && data[2] == 0 && data[3] == 42)
            return HALA_IMG_FMT_TIFF;
    }

    return HALA_IMG_FMT_UNKNOWN;
}

/* ══════════════════════════════════════════════════════════════════
 *  E. Metadata Functions
 * ══════════════════════════════════════════════════════════════════ */

hala_image_metadata_t hala_image_metadata_create(void)
{
    hala_image_metadata_t meta;
    memset(&meta, 0, sizeof(meta));
    return meta;
}

hala_status_t hala_image_metadata_set(
    hala_image_metadata_t* meta,
    const char* key,
    const char* value)
{
    if (!meta || !key || !value) return HALA_ERR_NULL_PTR;

    /* Search for existing key and update */
    for (int32_t i = 0; i < meta->num_entries; ++i) {
        if (strcmp(meta->entries[i].key, key) == 0) {
            strncpy(meta->entries[i].value, value, HALA_METADATA_VAL_LEN - 1);
            meta->entries[i].value[HALA_METADATA_VAL_LEN - 1] = '\0';
            return HALA_OK;
        }
    }

    /* Add new entry */
    if (meta->num_entries >= HALA_METADATA_MAX_ENTRIES)
        return HALA_ERR_OUT_OF_MEMORY;

    hala_metadata_entry_t* e = &meta->entries[meta->num_entries];
    strncpy(e->key, key, HALA_METADATA_KEY_LEN - 1);
    e->key[HALA_METADATA_KEY_LEN - 1] = '\0';
    strncpy(e->value, value, HALA_METADATA_VAL_LEN - 1);
    e->value[HALA_METADATA_VAL_LEN - 1] = '\0';
    meta->num_entries++;
    return HALA_OK;
}

const char* hala_image_metadata_get(
    const hala_image_metadata_t* meta,
    const char* key)
{
    if (!meta || !key) return NULL;
    for (int32_t i = 0; i < meta->num_entries; ++i) {
        if (strcmp(meta->entries[i].key, key) == 0)
            return meta->entries[i].value;
    }
    return NULL;
}

hala_status_t hala_image_metadata_remove(
    hala_image_metadata_t* meta,
    const char* key)
{
    if (!meta || !key) return HALA_ERR_NULL_PTR;
    for (int32_t i = 0; i < meta->num_entries; ++i) {
        if (strcmp(meta->entries[i].key, key) == 0) {
            /* Move last entry into this slot */
            if (i < meta->num_entries - 1)
                meta->entries[i] = meta->entries[meta->num_entries - 1];
            meta->num_entries--;
            return HALA_OK;
        }
    }
    return HALA_ERR_INVALID_ARG;
}

void hala_image_metadata_print(const hala_image_metadata_t* meta)
{
    if (!meta) { printf("(null metadata)\n"); return; }

    printf("=== Image Metadata ===\n");
    printf("  Size:       %lld x %lld\n", (long long)meta->width, (long long)meta->height);
    printf("  Channels:   %d\n", meta->channels);
    printf("  BPC:        %d\n", meta->bits_per_channel);
    printf("  Dtype:      %d\n", (int)meta->pixel_dtype);
    printf("  Colorspace: %d\n", (int)meta->colorspace);
    printf("  Format:     %d\n", (int)meta->source_format);
    printf("  File size:  %lld bytes\n", (long long)meta->file_size_bytes);
    if (meta->filename[0])
        printf("  Filename:   %s\n", meta->filename);
    if (meta->dpi_x > 0.0 || meta->dpi_y > 0.0)
        printf("  DPI:        %.1f x %.1f\n", meta->dpi_x, meta->dpi_y);
    if (meta->num_entries > 0) {
        printf("  Extended entries (%d):\n", meta->num_entries);
        for (int32_t i = 0; i < meta->num_entries; ++i)
            printf("    [%s] = %s\n", meta->entries[i].key, meta->entries[i].value);
    }
    printf("======================\n");
}

static int32_t s_hala_bits_per_channel(hala_dtype_t dtype)
{
    switch (dtype) {
        case HALA_U8:   return 8;
        case HALA_F32:  return 32;
        case HALA_I32:  return 32;
        case HALA_F64:  return 64;
        case HALA_C64:  return 32;
        case HALA_C128: return 64;
        case HALA_I64:  return 64;
        case HALA_BOOL: return 1;
        default:        return 0;
    }
}

static void s_hala_metadata_set_literal(
    hala_image_metadata_t* meta,
    const char*            key,
    const char*            value)
{
    if (!meta || !key || !value)
        return;
    (void)hala_image_metadata_set(meta, key, value);
}

static void s_hala_image_apply_contract_metadata(hala_image_obj_t* img)
{
    const hala_colorspace_info_t* cs_info;

    if (!img)
        return;

    cs_info = hala_colorspace_get_info(img->colorspace);

    s_hala_metadata_set_literal(&img->metadata, "hala.object.schema", "hala.image.image_object.v1");
    s_hala_metadata_set_literal(&img->metadata, "hala.object.version", "foundation_frozen.v1");
    s_hala_metadata_set_literal(&img->metadata, "hala.foundation.stage", "foundation_frozen");
    s_hala_metadata_set_literal(&img->metadata, "hala.foundation.next_stage", "first_usable_capability");
    s_hala_metadata_set_literal(&img->metadata, "hala.topic", "pixel_and_colorspace");
    s_hala_metadata_set_literal(&img->metadata, "hala.pixel.object", "hala_pixel_t");
    s_hala_metadata_set_literal(&img->metadata, "hala.colorspace.table.object", "hala_colorspace_info_t");
    s_hala_metadata_set_literal(&img->metadata, "hala.trace.object", "hala_color_convert_trace_t");
    s_hala_metadata_set_literal(&img->metadata, "hala.precision.object", "hala_precision_card_t");
    s_hala_metadata_set_literal(&img->metadata, "hala.workflow.visual_modeling", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.workflow.dataset_asset_loading", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.workflow.algorithm_chain_config", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.package.visual_result_object", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.package.processing_cache", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.package.dataset_eval_sample", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.integration.desktop_workspace", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.integration.task_scheduler", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.integration.project_space", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.precision.contract", "double_intermediate");
    s_hala_metadata_set_literal(&img->metadata, "hala.reference.opencv", "workflow_reference_only");
    s_hala_metadata_set_literal(&img->metadata, "hala.reference.matlab_ipt", "capability_threshold_only");
    s_hala_metadata_set_literal(&img->metadata, "hala.reference.matlab_cv_toolbox", "result_interpretation_threshold_only");
    s_hala_metadata_set_literal(&img->metadata, "hala.hardware.avx2", "evaluation_only");
    s_hala_metadata_set_literal(&img->metadata, "hala.hardware.avx512", "evaluation_only");
    s_hala_metadata_set_literal(&img->metadata, "hala.hardware.cuda", "evaluation_only");
    s_hala_metadata_set_literal(&img->metadata, "hala.template.teaching_sample", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.template.io_metadata_repro", "ready");
    s_hala_metadata_set_literal(&img->metadata, "hala.external_bridge.opencv_exit", "public_workflows_must_use_self_developed_paths");
    if (cs_info && cs_info->short_name) {
        s_hala_metadata_set_literal(&img->metadata, "hala.colorspace.name", cs_info->short_name);
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  F. Image Object Functions
 * ══════════════════════════════════════════════════════════════════ */

hala_image_obj_t* hala_image_obj_create(
    hala_array_t*     data,
    hala_colorspace_t cs)
{
    if (!data) return NULL;

    hala_image_obj_t* img = (hala_image_obj_t*)hala_calloc(1, sizeof(hala_image_obj_t));
    if (!img) return NULL;

    hala_array_incref(data);
    img->data       = data;
    img->colorspace = cs;
    img->refcount   = 1;

    /* Populate metadata from array shape */
    img->metadata = hala_image_metadata_create();
    if (data->ndim >= 2) {
        img->metadata.height   = data->shape[0];
        img->metadata.width    = data->shape[1];
    } else {
        img->metadata.height   = data->shape[0];
        img->metadata.width    = data->shape[0];
    }
    img->metadata.channels     = (data->ndim >= 3) ? (int32_t)data->shape[2] : 1;
    img->metadata.pixel_dtype  = data->dtype;
    img->metadata.colorspace   = cs;
    img->metadata.bits_per_channel = s_hala_bits_per_channel(data->dtype);
    s_hala_image_apply_contract_metadata(img);

    return img;
}

hala_image_obj_t* hala_image_obj_empty(
    int64_t width,
    int64_t height,
    int32_t channels,
    hala_dtype_t dtype,
    hala_colorspace_t cs)
{
    hala_array_t* arr;
    if (channels == 1) {
        int64_t shape[2] = { height, width };
        arr = hala_array_zeros(2, shape, dtype);
    } else {
        int64_t shape[3] = { height, width, (int64_t)channels };
        arr = hala_array_zeros(3, shape, dtype);
    }
    if (!arr) return NULL;

    hala_image_obj_t* img = hala_image_obj_create(arr, cs);
    hala_array_decref(arr);  /* create did incref */
    return img;
}

void hala_image_obj_incref(hala_image_obj_t* img)
{
    if (img) HALA_ATOMIC_INC(&img->refcount);
}

void hala_image_obj_decref(hala_image_obj_t* img)
{
    if (!img) return;
    int32_t rc = HALA_ATOMIC_DEC(&img->refcount);
    if (rc <= 0) {
        if (img->data) hala_array_decref(img->data);
        hala_free(img);
    }
}

hala_image_obj_t* hala_image_obj_copy(const hala_image_obj_t* img)
{
    if (!img || !img->data) return NULL;

    hala_array_t* data_copy = hala_array_copy(img->data);
    if (!data_copy) return NULL;

    hala_image_obj_t* copy = hala_image_obj_create(data_copy, img->colorspace);
    hala_array_decref(data_copy);  /* create did incref */
    if (!copy) return NULL;

    /* Copy metadata */
    copy->metadata = img->metadata;
    return copy;
}

int64_t hala_image_obj_width(const hala_image_obj_t* img)
{
    if (!img || !img->data) return 0;
    return (img->data->ndim >= 2) ? img->data->shape[1] : 0;
}

int64_t hala_image_obj_height(const hala_image_obj_t* img)
{
    if (!img || !img->data) return 0;
    return img->data->shape[0];
}

int32_t hala_image_obj_channels(const hala_image_obj_t* img)
{
    if (!img || !img->data) return 0;
    return (img->data->ndim >= 3) ? (int32_t)img->data->shape[2] : 1;
}

/* ══════════════════════════════════════════════════════════════════
 *  G. File Read/Write Entry Points
 * ══════════════════════════════════════════════════════════════════ */

hala_image_obj_t* hala_image_read(const char* filename)
{
    if (!filename) return NULL;

    FILE* fp = fopen(filename, "rb");
    if (!fp) return NULL;

    /* Get file size */
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (file_size <= 0) {
        fclose(fp);
        return NULL;
    }

    uint8_t* buffer = (uint8_t*)hala_alloc((size_t)file_size);
    if (!buffer) {
        fclose(fp);
        return NULL;
    }

    size_t read_bytes = fread(buffer, 1, (size_t)file_size, fp);
    fclose(fp);

    if ((long)read_bytes != file_size) {
        hala_free(buffer);
        return NULL;
    }

    /* Detect format: try extension first, then magic bytes */
    hala_image_format_t fmt = hala_image_detect_format_ext(filename);
    if (fmt == HALA_IMG_FMT_UNKNOWN)
        fmt = hala_image_detect_format_magic(buffer, (size_t)file_size);

    hala_image_obj_t* img = hala_image_read_memory(buffer, (size_t)file_size, fmt);

    if (img) {
        /* Record filename in metadata */
        strncpy(img->metadata.filename, filename, sizeof(img->metadata.filename) - 1);
        img->metadata.filename[sizeof(img->metadata.filename) - 1] = '\0';
        img->metadata.file_size_bytes = (int64_t)file_size;
        img->metadata.source_format = fmt;
    }

    hala_free(buffer);
    return img;
}

hala_image_obj_t* hala_image_read_memory(
    const uint8_t* data,
    size_t         len,
    hala_image_format_t fmt_hint)
{
    if (!data || len == 0) return NULL;

    /* If hint is unknown, try magic detection */
    if (fmt_hint == HALA_IMG_FMT_UNKNOWN)
        fmt_hint = hala_image_detect_format_magic(data, len);

    switch (fmt_hint) {
        case HALA_IMG_FMT_BMP: return hala_image_read_bmp(data, len);
        case HALA_IMG_FMT_TGA: return hala_image_read_tga(data, len);
        case HALA_IMG_FMT_PPM: return hala_image_read_ppm(data, len);
        case HALA_IMG_FMT_PGM: return hala_image_read_pgm(data, len);
        case HALA_IMG_FMT_PBM: return hala_image_read_pbm(data, len);
        case HALA_IMG_FMT_QOI: return hala_image_read_qoi(data, len);
        default: return NULL;
    }
}

hala_status_t hala_image_write(
    const hala_image_obj_t* img,
    const char*             filename,
    hala_image_format_t     fmt)
{
    if (!img || !filename) return HALA_ERR_NULL_PTR;

    /* Auto-detect format from extension */
    if (fmt == HALA_IMG_FMT_UNKNOWN)
        fmt = hala_image_detect_format_ext(filename);

    if (fmt == HALA_IMG_FMT_UNKNOWN)
        return HALA_ERR_INVALID_ARG;

    uint8_t* out_data = NULL;
    size_t   out_len  = 0;

    hala_status_t st = hala_image_write_memory(img, fmt, &out_data, &out_len);
    if (st != HALA_OK) return st;

    FILE* fp = fopen(filename, "wb");
    if (!fp) {
        hala_free(out_data);
        return HALA_ERR_INVALID_ARG;
    }

    size_t written = fwrite(out_data, 1, out_len, fp);
    fclose(fp);
    hala_free(out_data);

    return (written == out_len) ? HALA_OK : HALA_ERR_INVALID_ARG;
}

hala_status_t hala_image_write_memory(
    const hala_image_obj_t* img,
    hala_image_format_t     fmt,
    uint8_t**               out_data,
    size_t*                 out_len)
{
    if (!img || !out_data || !out_len) return HALA_ERR_NULL_PTR;

    *out_data = NULL;
    *out_len  = 0;

    switch (fmt) {
        case HALA_IMG_FMT_BMP: return hala_image_write_bmp(img, out_data, out_len);
        case HALA_IMG_FMT_TGA: return hala_image_write_tga(img, out_data, out_len);
        case HALA_IMG_FMT_PPM: return hala_image_write_ppm(img, out_data, out_len);
        case HALA_IMG_FMT_PGM: return hala_image_write_pgm(img, out_data, out_len);
        case HALA_IMG_FMT_PBM: return hala_image_write_pbm(img, out_data, out_len);
        case HALA_IMG_FMT_QOI: return hala_image_write_qoi(img, out_data, out_len);
        default: return HALA_ERR_NOT_IMPLEMENTED;
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  H. Compatibility Report
 * ══════════════════════════════════════════════════════════════════ */

hala_image_compat_report_t hala_image_check_compat(
    const hala_image_obj_t* img,
    hala_image_format_t     target_fmt)
{
    hala_image_compat_report_t report;
    memset(&report, 0, sizeof(report));
    report.format = target_fmt;

    if (!img || !img->data) {
        report.can_encode = false;
        report.notes = "Null image";
        return report;
    }

    const hala_image_codec_info_t* info = hala_image_codec_get_info(target_fmt);
    if (!info) {
        report.can_encode = false;
        report.notes = "Unknown format";
        return report;
    }

    report.can_encode = info->can_write;

    /* Alpha check */
    int32_t ch = hala_image_obj_channels(img);
    bool has_alpha = (ch == 2 || ch == 4);
    report.alpha_preserved = (!has_alpha) || info->supports_alpha;

    /* Precision check: if source is not U8, and format doesn't support higher */
    bool is_u8 = (img->data->dtype == HALA_U8);
    report.precision_loss = !is_u8;

    /* Colorspace: simple formats always lose colorspace info */
    report.colorspace_loss = true;

    /* Max channels */
    report.max_channels = info->max_channels;

    /* Max dimensions: most bitmap formats use 32-bit signed dimensions */
    report.max_width  = 32767;
    report.max_height = 32767;

    if (target_fmt == HALA_IMG_FMT_BMP || target_fmt == HALA_IMG_FMT_TGA) {
        report.max_width  = 32767;
        report.max_height = 32767;
    } else if (target_fmt == HALA_IMG_FMT_QOI) {
        /* QOI uses 32-bit unsigned for dimensions */
        report.max_width  = (int32_t)0x7FFFFFFF;
        report.max_height = (int32_t)0x7FFFFFFF;
    }

    if (!report.can_encode)
        report.notes = "Format writer not implemented";
    else if (report.precision_loss && !report.alpha_preserved)
        report.notes = "Precision loss and alpha will be discarded";
    else if (report.precision_loss)
        report.notes = "Precision may be reduced to 8-bit";
    else if (!report.alpha_preserved)
        report.notes = "Alpha channel will be discarded";
    else
        report.notes = "Compatible";

    return report;
}

void hala_image_compat_report_print(const hala_image_compat_report_t* report)
{
    if (!report) { printf("(null report)\n"); return; }

    const hala_image_codec_info_t* info = hala_image_codec_get_info(report->format);
    const char* fmt_name = info ? info->name : "Unknown";

    printf("=== Compatibility Report ===\n");
    printf("  Target format:    %s\n", fmt_name);
    printf("  Can encode:       %s\n", report->can_encode       ? "yes" : "no");
    printf("  Alpha preserved:  %s\n", report->alpha_preserved  ? "yes" : "no");
    printf("  Precision loss:   %s\n", report->precision_loss   ? "yes" : "no");
    printf("  Colorspace loss:  %s\n", report->colorspace_loss  ? "yes" : "no");
    printf("  Max dimensions:   %d x %d\n", report->max_width, report->max_height);
    printf("  Max channels:     %d\n", report->max_channels);
    if (report->notes)
        printf("  Notes:            %s\n", report->notes);
    printf("============================\n");
}

static double s_hala_clamp_unit(double v)
{
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

/* ══════════════════════════════════════════════════════════════════
 *  I. Image Creation Utilities
 * ══════════════════════════════════════════════════════════════════ */

hala_image_obj_t* hala_image_create_solid(
    int64_t width, int64_t height,
    const hala_pixel_t* color)
{
    if (width <= 0 || height <= 0 || !color) return NULL;

    int32_t nch = color->num_channels;
    if (nch <= 0) nch = 1;

    hala_array_t* arr;
    if (nch == 1) {
        int64_t shape[2] = { height, width };
        arr = hala_array_empty(2, shape, HALA_F64);
    } else {
        int64_t shape[3] = { height, width, (int64_t)nch };
        arr = hala_array_empty(3, shape, HALA_F64);
    }
    if (!arr) return NULL;

    /* Fill pixel data in canonical [0,1] F64 form. */
    double* ptr = (double*)arr->data;
    int64_t total_pixels = height * width;

    if (nch == 1) {
        double val = s_hala_clamp_unit(color->ch[0]);
        for (int64_t i = 0; i < total_pixels; ++i)
            ptr[i] = val;
    } else {
        double pixel[HALA_PIXEL_MAX_CHANNELS];
        for (int32_t k = 0; k < nch; ++k) {
            pixel[k] = s_hala_clamp_unit(color->ch[k]);
        }
        for (int64_t i = 0; i < total_pixels; ++i) {
            memcpy(ptr + i * nch, pixel, (size_t)nch * sizeof(double));
        }
    }

    hala_image_obj_t* img = hala_image_obj_create(arr, color->colorspace);
    hala_array_decref(arr);
    return img;
}

hala_image_obj_t* hala_image_create_checkerboard(
    int64_t width, int64_t height,
    int32_t tile_size,
    const hala_pixel_t* color_a,
    const hala_pixel_t* color_b)
{
    if (width <= 0 || height <= 0 || tile_size <= 0 || !color_a || !color_b)
        return NULL;

    int32_t nch = color_a->num_channels;
    if (nch <= 0) nch = 1;

    hala_array_t* arr;
    if (nch == 1) {
        int64_t shape[2] = { height, width };
        arr = hala_array_empty(2, shape, HALA_F64);
    } else {
        int64_t shape[3] = { height, width, (int64_t)nch };
        arr = hala_array_empty(3, shape, HALA_F64);
    }
    if (!arr) return NULL;

    /* Precompute clamped pixel values in canonical [0,1] F64 form. */
    double pa[HALA_PIXEL_MAX_CHANNELS];
    double pb[HALA_PIXEL_MAX_CHANNELS];
    for (int32_t k = 0; k < nch; ++k) {
        pa[k] = s_hala_clamp_unit(color_a->ch[k]);
        pb[k] = s_hala_clamp_unit(color_b->ch[k]);
    }

    double* ptr = (double*)arr->data;

    for (int64_t i = 0; i < height; ++i) {
        for (int64_t j = 0; j < width; ++j) {
            int checker = ((int)(i / tile_size) + (int)(j / tile_size)) % 2;
            const double* src = checker ? pb : pa;
            if (nch == 1) {
                ptr[i * width + j] = src[0];
            } else {
                memcpy(ptr + (i * width + j) * nch, src, (size_t)nch * sizeof(double));
            }
        }
    }

    hala_image_obj_t* img = hala_image_obj_create(arr, color_a->colorspace);
    hala_array_decref(arr);
    return img;
}

hala_image_obj_t* hala_image_create_gradient(
    int64_t width, int64_t height,
    const hala_pixel_t* from,
    const hala_pixel_t* to)
{
    if (width <= 0 || height <= 0 || !from || !to) return NULL;

    int32_t nch = from->num_channels;
    if (nch <= 0) nch = 1;

    hala_array_t* arr;
    if (nch == 1) {
        int64_t shape[2] = { height, width };
        arr = hala_array_empty(2, shape, HALA_F64);
    } else {
        int64_t shape[3] = { height, width, (int64_t)nch };
        arr = hala_array_empty(3, shape, HALA_F64);
    }
    if (!arr) return NULL;

    double* ptr = (double*)arr->data;
    double inv_w = (width > 1) ? 1.0 / (double)(width - 1) : 0.0;

    for (int64_t i = 0; i < height; ++i) {
        for (int64_t j = 0; j < width; ++j) {
            double t = (double)j * inv_w;
            if (nch == 1) {
                double v = from->ch[0] * (1.0 - t) + to->ch[0] * t;
                ptr[i * width + j] = s_hala_clamp_unit(v);
            } else {
                int64_t offset = (i * width + j) * nch;
                for (int32_t k = 0; k < nch; ++k) {
                    double v = from->ch[k] * (1.0 - t) + to->ch[k] * t;
                    ptr[offset + k] = s_hala_clamp_unit(v);
                }
            }
        }
    }

    hala_image_obj_t* img = hala_image_obj_create(arr, from->colorspace);
    hala_array_decref(arr);
    return img;
}
