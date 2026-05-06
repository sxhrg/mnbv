/**
 * color_convert_image.c - Image-level color space conversion, quantization,
 *                         channel ops, tracing, precision cards, and Delta E.
 *
 * Part of HaLa Image/CV/Video subsystem.
 */
#define HALA_BUILDING
#include "hala_pixel.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ==================================================================
 *  F. Conversion Tracing (thread-local)
 * ================================================================== */

static HALA_THREAD_LOCAL bool s_trace_enabled = false;
static HALA_THREAD_LOCAL hala_color_convert_trace_t s_last_trace;

HALA_EXPORT void hala_color_trace_enable(bool enable) {
    s_trace_enabled = enable;
    if (enable) {
        memset(&s_last_trace, 0, sizeof(s_last_trace));
    }
}

HALA_EXPORT const hala_color_convert_trace_t* hala_color_trace_get_last(void) {
    return s_trace_enabled ? &s_last_trace : NULL;
}

HALA_EXPORT void hala_color_trace_reset(void) {
    memset(&s_last_trace, 0, sizeof(s_last_trace));
}

static double s_hala_now_us(void) {
    return (double)clock() * 1000000.0 / (double)CLOCKS_PER_SEC;
}

static bool s_hala_colorspace_is_valid(hala_colorspace_t cs) {
    return hala_colorspace_get_info(cs) != NULL;
}

static double s_hala_pixel_max_abs_diff(const hala_pixel_t* a, const hala_pixel_t* b) {
    double max_err = 0.0;
    int32_t nch;

    if (!a || !b) {
        return 0.0;
    }

    nch = a->num_channels;
    if (b->num_channels < nch) {
        nch = b->num_channels;
    }

    for (int32_t i = 0; i < nch; ++i) {
        double err = fabs(a->ch[i] - b->ch[i]);
        if (err > max_err) {
            max_err = err;
        }
    }

    return max_err;
}

static bool s_hala_image_layout(
    const hala_array_t* img,
    int64_t*            out_h,
    int64_t*            out_w,
    int64_t*            out_c)
{
    if (!img || !out_h || !out_w || !out_c) {
        return false;
    }

    if (img->ndim == 3) {
        *out_h = img->shape[0];
        *out_w = img->shape[1];
        *out_c = img->shape[2];
        return true;
    }

    if (img->ndim == 2) {
        *out_h = img->shape[0];
        *out_w = img->shape[1];
        *out_c = 1;
        return true;
    }

    return false;
}

static void s_hala_trace_fill(
    hala_colorspace_t src_cs,
    hala_colorspace_t dst_cs,
    double            final_step_error,
    bool              gamut_clipped,
    int64_t           pixels_processed,
    double            elapsed_us)
{
    double step0_us;
    double step1_us;

    memset(&s_last_trace, 0, sizeof(s_last_trace));
    s_last_trace.original_cs = src_cs;
    s_last_trace.final_cs = dst_cs;
    s_last_trace.total_elapsed_us = elapsed_us;
    s_last_trace.gamut_clipped = gamut_clipped;
    s_last_trace.pixels_processed = pixels_processed;

    if (src_cs == dst_cs) {
        return;
    }

    if (src_cs == HALA_CS_RGB || dst_cs == HALA_CS_RGB) {
        s_last_trace.num_steps = 1;
        s_last_trace.steps[0].from_cs = src_cs;
        s_last_trace.steps[0].to_cs = dst_cs;
        s_last_trace.steps[0].max_error = final_step_error;
        s_last_trace.steps[0].elapsed_us = elapsed_us;
        return;
    }

    step0_us = elapsed_us * 0.5;
    step1_us = elapsed_us - step0_us;

    s_last_trace.num_steps = 2;
    s_last_trace.steps[0].from_cs = src_cs;
    s_last_trace.steps[0].to_cs = HALA_CS_RGB;
    s_last_trace.steps[0].elapsed_us = step0_us;
    s_last_trace.steps[1].from_cs = HALA_CS_RGB;
    s_last_trace.steps[1].to_cs = dst_cs;
    s_last_trace.steps[1].max_error = final_step_error;
    s_last_trace.steps[1].elapsed_us = step1_us;
}

/* ==================================================================
 *  A. Single-pixel conversion helpers
 * ================================================================== */

static void pixel_to_linear_rgb(const hala_pixel_t* px, double out_rgb[3]) {
    const double* ch = px->ch;
    double tmp[4];

    switch (px->colorspace) {
    case HALA_CS_GRAY:
        out_rgb[0] = out_rgb[1] = out_rgb[2] = ch[0];
        break;
    case HALA_CS_RGB:
        out_rgb[0] = ch[0]; out_rgb[1] = ch[1]; out_rgb[2] = ch[2];
        break;
    case HALA_CS_SRGB:
        hala_srgb_to_linear(ch, out_rgb);
        break;
    case HALA_CS_BGR:
        out_rgb[0] = ch[2]; out_rgb[1] = ch[1]; out_rgb[2] = ch[0];
        break;
    case HALA_CS_RGBA:
        out_rgb[0] = ch[0]; out_rgb[1] = ch[1]; out_rgb[2] = ch[2];
        break;
    case HALA_CS_BGRA:
        out_rgb[0] = ch[2]; out_rgb[1] = ch[1]; out_rgb[2] = ch[0];
        break;
    case HALA_CS_HSV:
        hala_hsv_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_HSL:
        hala_hsl_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_XYZ:
        hala_xyz_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_LAB:
        hala_lab_to_xyz(ch, tmp);
        hala_xyz_to_rgb(tmp, out_rgb);
        break;
    case HALA_CS_LUV:
        hala_luv_to_xyz(ch, tmp);
        hala_xyz_to_rgb(tmp, out_rgb);
        break;
    case HALA_CS_YCBCR_BT601:
        hala_ycbcr_bt601_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_YCBCR_BT709:
        hala_ycbcr_bt709_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_YCBCR_BT2020:
        hala_ycbcr_bt2020_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_YUV:
        hala_ycbcr_bt601_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_CMY:
        hala_cmy_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_CMYK: {
        double cmy[3];
        hala_cmyk_to_cmy(ch, cmy);
        hala_cmy_to_rgb(cmy, out_rgb);
        break;
    }
    case HALA_CS_LCH: {
        double lab[3], xyz[3];
        hala_lch_to_lab(ch, lab);
        hala_lab_to_xyz(lab, xyz);
        hala_xyz_to_rgb(xyz, out_rgb);
        break;
    }
    case HALA_CS_OKLAB:
        hala_oklab_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_OKLCH: {
        double oklab[3];
        hala_oklch_to_oklab(ch, oklab);
        hala_oklab_to_rgb(oklab, out_rgb);
        break;
    }
    case HALA_CS_REC2020:
        hala_rec2020_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_DISPLAY_P3:
        hala_display_p3_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_ADOBE_RGB:
        hala_adobe_rgb_to_rgb(ch, out_rgb);
        break;
    case HALA_CS_PROPHOTO:
        hala_prophoto_to_rgb(ch, out_rgb);
        break;
    default:
        out_rgb[0] = out_rgb[1] = out_rgb[2] = 0.0;
        break;
    }
}

static hala_pixel_t linear_rgb_to_pixel(const double rgb[3], hala_colorspace_t dst_cs) {
    hala_pixel_t result;
    memset(&result, 0, sizeof(result));
    result.colorspace = dst_cs;
    result.source_dtype = HALA_F64;

    double tmp[4], tmp2[4];

    switch (dst_cs) {
    case HALA_CS_GRAY:
        result.num_channels = 1;
        result.ch[0] = 0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2];
        break;
    case HALA_CS_RGB:
        result.num_channels = 3;
        result.ch[0] = rgb[0]; result.ch[1] = rgb[1]; result.ch[2] = rgb[2];
        break;
    case HALA_CS_SRGB:
        result.num_channels = 3;
        hala_linear_to_srgb(rgb, result.ch);
        break;
    case HALA_CS_BGR:
        result.num_channels = 3;
        result.ch[0] = rgb[2]; result.ch[1] = rgb[1]; result.ch[2] = rgb[0];
        break;
    case HALA_CS_RGBA:
        result.num_channels = 4;
        result.ch[0] = rgb[0]; result.ch[1] = rgb[1]; result.ch[2] = rgb[2];
        result.ch[3] = 1.0;
        break;
    case HALA_CS_BGRA:
        result.num_channels = 4;
        result.ch[0] = rgb[2]; result.ch[1] = rgb[1]; result.ch[2] = rgb[0];
        result.ch[3] = 1.0;
        break;
    case HALA_CS_HSV:
        result.num_channels = 3;
        hala_rgb_to_hsv(rgb, result.ch);
        break;
    case HALA_CS_HSL:
        result.num_channels = 3;
        hala_rgb_to_hsl(rgb, result.ch);
        break;
    case HALA_CS_XYZ:
        result.num_channels = 3;
        hala_rgb_to_xyz(rgb, result.ch);
        break;
    case HALA_CS_LAB:
        result.num_channels = 3;
        hala_rgb_to_xyz(rgb, tmp);
        hala_xyz_to_lab(tmp, result.ch);
        break;
    case HALA_CS_LUV:
        result.num_channels = 3;
        hala_rgb_to_xyz(rgb, tmp);
        hala_xyz_to_luv(tmp, result.ch);
        break;
    case HALA_CS_YCBCR_BT601:
        result.num_channels = 3;
        hala_rgb_to_ycbcr_bt601(rgb, result.ch);
        break;
    case HALA_CS_YCBCR_BT709:
        result.num_channels = 3;
        hala_rgb_to_ycbcr_bt709(rgb, result.ch);
        break;
    case HALA_CS_YCBCR_BT2020:
        result.num_channels = 3;
        hala_rgb_to_ycbcr_bt2020(rgb, result.ch);
        break;
    case HALA_CS_YUV:
        result.num_channels = 3;
        hala_rgb_to_ycbcr_bt601(rgb, result.ch);
        break;
    case HALA_CS_CMY:
        result.num_channels = 3;
        hala_rgb_to_cmy(rgb, result.ch);
        break;
    case HALA_CS_CMYK:
        result.num_channels = 4;
        hala_rgb_to_cmy(rgb, tmp);
        hala_cmy_to_cmyk(tmp, result.ch);
        break;
    case HALA_CS_LCH:
        result.num_channels = 3;
        hala_rgb_to_xyz(rgb, tmp);
        hala_xyz_to_lab(tmp, tmp2);
        hala_lab_to_lch(tmp2, result.ch);
        break;
    case HALA_CS_OKLAB:
        result.num_channels = 3;
        hala_rgb_to_oklab(rgb, result.ch);
        break;
    case HALA_CS_OKLCH:
        result.num_channels = 3;
        hala_rgb_to_oklab(rgb, tmp);
        hala_oklab_to_oklch(tmp, result.ch);
        break;
    case HALA_CS_REC2020:
        result.num_channels = 3;
        hala_rgb_to_rec2020(rgb, result.ch);
        break;
    case HALA_CS_DISPLAY_P3:
        result.num_channels = 3;
        hala_rgb_to_display_p3(rgb, result.ch);
        break;
    case HALA_CS_ADOBE_RGB:
        result.num_channels = 3;
        hala_rgb_to_adobe_rgb(rgb, result.ch);
        break;
    case HALA_CS_PROPHOTO:
        result.num_channels = 3;
        hala_rgb_to_prophoto(rgb, result.ch);
        break;
    default:
        result.num_channels = 3;
        result.ch[0] = rgb[0]; result.ch[1] = rgb[1]; result.ch[2] = rgb[2];
        break;
    }

    return result;
}

/* ==================================================================
 *  A. hala_pixel_convert
 * ================================================================== */

HALA_EXPORT hala_pixel_t hala_pixel_convert(const hala_pixel_t* src, hala_colorspace_t dst_cs) {
    hala_pixel_t empty;
    hala_pixel_t src_px;
    hala_pixel_t raw_result;
    hala_pixel_t result;
    double linear_rgb[3];
    double start_us;
    double elapsed_us;
    double clip_err;
    bool gamut_clipped = false;

    memset(&empty, 0, sizeof(empty));
    if (!src || !s_hala_colorspace_is_valid(dst_cs)) {
        return empty;
    }

    src_px = hala_pixel_clamp(src);
    if (!s_hala_colorspace_is_valid(src_px.colorspace)) {
        return empty;
    }

    start_us = s_hala_now_us();

    if (src_px.colorspace == dst_cs) {
        elapsed_us = s_hala_now_us() - start_us;
        if (s_trace_enabled) {
            s_hala_trace_fill(src_px.colorspace, dst_cs, 0.0, false, 1, elapsed_us);
        }
        return src_px;
    }

    pixel_to_linear_rgb(&src_px, linear_rgb);
    raw_result = linear_rgb_to_pixel(linear_rgb, dst_cs);

    /* Preserve alpha if source had it and destination supports it. */
    if ((dst_cs == HALA_CS_RGBA || dst_cs == HALA_CS_BGRA) &&
        (src_px.colorspace == HALA_CS_RGBA || src_px.colorspace == HALA_CS_BGRA)) {
        raw_result.ch[3] = src_px.ch[3];
    }

    raw_result.source_dtype = src_px.source_dtype;
    result = hala_pixel_clamp(&raw_result);
    result.source_dtype = src_px.source_dtype;

    clip_err = s_hala_pixel_max_abs_diff(&raw_result, &result);
    gamut_clipped = (clip_err > 1e-12);
    elapsed_us = s_hala_now_us() - start_us;

    if (s_trace_enabled) {
        s_hala_trace_fill(src_px.colorspace, dst_cs, clip_err, gamut_clipped, 1, elapsed_us);
    }

    return result;
}

/* ==================================================================
 *  B. hala_image_convert_colorspace
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_convert_colorspace(
    const hala_array_t* img,
    hala_colorspace_t   src_cs,
    hala_colorspace_t   dst_cs)
{
    hala_array_t* out;
    int64_t H;
    int64_t W;
    int64_t C_src;
    int64_t out_shape[3];
    int32_t out_ndim;
    int32_t src_nch;
    int32_t dst_nch;
    double start_us;
    double elapsed_us;
    double max_clip_err = 0.0;
    bool any_gamut_clipped = false;

    if (!img || !s_hala_colorspace_is_valid(src_cs) || !s_hala_colorspace_is_valid(dst_cs))
        return NULL;
    if (!s_hala_image_layout(img, &H, &W, &C_src))
        return NULL;

    src_nch = hala_colorspace_num_channels(src_cs);
    dst_nch = hala_colorspace_num_channels(dst_cs);
    if (src_nch <= 0 || dst_nch <= 0)
        return NULL;
    if ((img->ndim == 2 && src_nch != 1) || (img->ndim == 3 && C_src != src_nch))
        return NULL;
    if (src_cs == dst_cs) {
        hala_array_t* copy = hala_array_copy(img);
        if (s_trace_enabled && copy) {
            s_hala_trace_fill(src_cs, dst_cs, 0.0, false, H * W, 0.0);
        }
        return copy;
    }

    if (dst_nch == 1) {
        out_shape[0] = H;
        out_shape[1] = W;
        out_ndim = 2;
    } else {
        out_shape[0] = H;
        out_shape[1] = W;
        out_shape[2] = (int64_t)dst_nch;
        out_ndim = 3;
    }

    out = hala_array_zeros(out_ndim, out_shape, HALA_F64);
    if (!out) return NULL;

    start_us = s_hala_now_us();

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            hala_pixel_t px;
            memset(&px, 0, sizeof(px));
            px.colorspace = src_cs;
            px.num_channels = src_nch;
            px.source_dtype = HALA_F64;

            for (int32_t c = 0; c < src_nch && c < (int32_t)C_src; c++) {
                int64_t flat;
                if (img->ndim == 3) {
                    flat = y * W * C_src + x * C_src + c;
                } else {
                    flat = y * W + x;
                }
                px.ch[c] = hala_array_get_f64(img, flat);
            }

            hala_pixel_t dst_px = hala_pixel_convert(&px, dst_cs);
            if (s_trace_enabled) {
                double step_err = 0.0;
                if (s_last_trace.num_steps > 0) {
                    step_err = s_last_trace.steps[s_last_trace.num_steps - 1].max_error;
                }
                if (step_err > max_clip_err) {
                    max_clip_err = step_err;
                }
                if (s_last_trace.gamut_clipped) {
                    any_gamut_clipped = true;
                }
            }

            for (int32_t c = 0; c < dst_nch; c++) {
                int64_t flat;
                if (out_ndim == 3) {
                    flat = y * W * dst_nch + x * dst_nch + c;
                } else {
                    flat = y * W + x;
                }
                hala_array_set_f64(out, flat, dst_px.ch[c]);
            }
        }
    }

    if (s_trace_enabled) {
        elapsed_us = s_hala_now_us() - start_us;
        s_hala_trace_fill(src_cs, dst_cs, max_clip_err, any_gamut_clipped, H * W, elapsed_us);
    }

    return out;
}

/* ==================================================================
 *  C. hala_image_to_gray
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_to_gray(const hala_array_t* img, hala_colorspace_t src_cs) {
    int64_t H;
    int64_t W;
    int64_t C_src;
    int64_t out_shape[2];
    hala_array_t* out;
    int32_t src_nch;
    double start_us;

    if (!img || !s_hala_colorspace_is_valid(src_cs))
        return NULL;
    if (!s_hala_image_layout(img, &H, &W, &C_src))
        return NULL;

    src_nch = hala_colorspace_num_channels(src_cs);
    if (src_nch <= 0)
        return NULL;
    if ((img->ndim == 2 && src_nch != 1) || (img->ndim == 3 && C_src != src_nch))
        return NULL;

    out_shape[0] = H;
    out_shape[1] = W;
    out = hala_array_zeros(2, out_shape, HALA_F64);
    if (!out) return NULL;

    start_us = s_hala_now_us();

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            hala_pixel_t px;
            memset(&px, 0, sizeof(px));
            px.colorspace = src_cs;
            px.num_channels = src_nch;
            px.source_dtype = HALA_F64;

            for (int32_t c = 0; c < src_nch && c < (int32_t)C_src; c++) {
                int64_t flat;
                if (img->ndim == 3) {
                    flat = y * W * C_src + x * C_src + c;
                } else {
                    flat = y * W + x;
                }
                px.ch[c] = hala_array_get_f64(img, flat);
            }

            double linear_rgb[3];
            pixel_to_linear_rgb(&px, linear_rgb);
            double gray = 0.2126 * linear_rgb[0] + 0.7152 * linear_rgb[1] + 0.0722 * linear_rgb[2];

            int64_t flat_out = y * W + x;
            hala_array_set_f64(out, flat_out, gray);
        }
    }

    if (s_trace_enabled) {
        s_hala_trace_fill(src_cs, HALA_CS_GRAY, 0.0, false, H * W, s_hala_now_us() - start_us);
    }

    return out;
}

/* ==================================================================
 *  D. hala_image_split_channels
 * ================================================================== */

HALA_EXPORT hala_status_t hala_image_split_channels(
    const hala_array_t* img,
    hala_array_t**      channels,
    int32_t*            num_channels)
{
    if (!img || !channels || !num_channels) return HALA_ERR_NULL_PTR;
    if (img->ndim != 3) return HALA_ERR_SHAPE;

    int64_t H = img->shape[0];
    int64_t W = img->shape[1];
    int64_t C = img->shape[2];

    *num_channels = (int32_t)C;
    int64_t ch_shape[2] = { H, W };

    for (int32_t c = 0; c < (int32_t)C; c++) {
        channels[c] = hala_array_empty(2, ch_shape, img->dtype);
        if (!channels[c]) {
            for (int32_t j = 0; j < c; j++) {
                hala_array_decref(channels[j]);
                channels[j] = NULL;
            }
            return HALA_ERR_ALLOC;
        }

        for (int64_t y = 0; y < H; y++) {
            for (int64_t x = 0; x < W; x++) {
                int64_t src_flat = y * W * C + x * C + c;
                int64_t dst_flat = y * W + x;
                double val = hala_array_get_f64(img, src_flat);
                hala_array_set_f64(channels[c], dst_flat, val);
            }
        }
    }

    return HALA_OK;
}

/* ==================================================================
 *  E. hala_image_merge_channels
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_merge_channels(
    const hala_array_t** channels,
    int32_t              num_channels)
{
    if (!channels || num_channels <= 0) return NULL;
    if (!channels[0]) return NULL;
    if (channels[0]->ndim != 2) return NULL;

    int64_t H = channels[0]->shape[0];
    int64_t W = channels[0]->shape[1];

    for (int32_t c = 1; c < num_channels; c++) {
        if (!channels[c] || channels[c]->ndim != 2) return NULL;
        if (channels[c]->shape[0] != H || channels[c]->shape[1] != W) return NULL;
    }

    int64_t out_shape[3] = { H, W, (int64_t)num_channels };
    hala_array_t* out = hala_array_empty(3, out_shape, channels[0]->dtype);
    if (!out) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            for (int32_t c = 0; c < num_channels; c++) {
                int64_t src_flat = y * W + x;
                int64_t dst_flat = y * W * num_channels + x * num_channels + c;
                double val = hala_array_get_f64(channels[c], src_flat);
                hala_array_set_f64(out, dst_flat, val);
            }
        }
    }

    return out;
}

/* ==================================================================
 *  G. Precision Card
 * ================================================================== */

static double s_hala_unit_from_seed(uint32_t seed) {
    return (double)(seed & 0x00FFFFFFu) / 16777215.0;
}

static double s_hala_precision_sample_value(
    const hala_colorspace_info_t* info,
    int32_t                       channel,
    int32_t                       sample_index)
{
    double lo;
    double hi;
    double t;
    uint32_t seed;

    if (!info || channel < 0 || channel >= info->num_channels) {
        return 0.0;
    }

    lo = info->channel_min[channel];
    hi = info->channel_max[channel];

    if (sample_index == 0) return lo;
    if (sample_index == 1) return hi;
    if (sample_index == 2) return 0.5 * (lo + hi);

    seed = (uint32_t)(sample_index * 2654435761u) ^ (uint32_t)(channel * 2246822519u);
    t = s_hala_unit_from_seed(seed);
    return lo + (hi - lo) * t;
}

static const char* s_hala_precision_note(double max_rt_err, double mean_rt_err) {
    if (max_rt_err < 1e-12) {
        return "formal_external_contract;functional_complete;numeric_stable;performance_path=scalar;stage=foundation_frozen";
    }
    if (max_rt_err <= 5e-3 && mean_rt_err <= 5e-4) {
        return "formal_external_contract;bounded_loss;numeric_stable;performance_path=scalar;stage=foundation_frozen";
    }
    if (max_rt_err <= 5e-2 && mean_rt_err <= 5e-3) {
        return "internal_validation_only;numeric_watch;performance_path=scalar;stage=foundation_frozen";
    }
    return "internal_validation_only;numeric_risk;performance_path=scalar;stage=foundation_frozen";
}

HALA_EXPORT hala_precision_card_t hala_precision_card_compute(
    hala_colorspace_t src_cs,
    hala_colorspace_t dst_cs,
    int32_t           num_samples)
{
    hala_precision_card_t card;
    const hala_colorspace_info_t* src_info;
    int32_t actual_samples;
    int32_t src_nch;
    memset(&card, 0, sizeof(card));
    card.src_cs = src_cs;
    card.dst_cs = dst_cs;
    card.test_sample_count = num_samples;
    card.notes = "";

    src_info = hala_colorspace_get_info(src_cs);
    if (!src_info || !s_hala_colorspace_is_valid(dst_cs)) {
        card.notes = "invalid_colorspace";
        return card;
    }

    actual_samples = num_samples;
    if (actual_samples <= 0) {
        actual_samples = 256;
    }
    src_nch = hala_colorspace_num_channels(src_cs);
    if (src_nch <= 0) src_nch = src_info->num_channels;
    card.test_sample_count = actual_samples;

    double max_rt_err = 0.0;
    double sum_rt_err = 0.0;
    double max_ch_err = 0.0;

    for (int32_t i = 0; i < actual_samples; i++) {
        hala_pixel_t src_px;
        memset(&src_px, 0, sizeof(src_px));
        src_px.colorspace = src_cs;
        src_px.num_channels = src_nch;
        src_px.source_dtype = HALA_F64;

        for (int32_t c = 0; c < src_nch; c++) {
            src_px.ch[c] = s_hala_precision_sample_value(src_info, c, i);
        }
        src_px = hala_pixel_clamp(&src_px);

        /* Forward: src -> dst */
        hala_pixel_t dst_px = hala_pixel_convert(&src_px, dst_cs);

        /* Backward: dst -> src */
        hala_pixel_t rt_px = hala_pixel_convert(&dst_px, src_cs);

        /* Compute max channel error for this sample */
        double sample_max_err = 0.0;
        for (int32_t c = 0; c < src_nch; c++) {
            double err = fabs(src_px.ch[c] - rt_px.ch[c]);
            if (err > sample_max_err) sample_max_err = err;
            if (err > max_ch_err) max_ch_err = err;
        }

        if (sample_max_err > max_rt_err) max_rt_err = sample_max_err;
        sum_rt_err += sample_max_err;
    }

    card.max_roundtrip_error = max_rt_err;
    card.mean_roundtrip_error = (actual_samples > 0) ? sum_rt_err / actual_samples : 0.0;
    card.max_channel_error = max_ch_err;
    card.is_lossless = (max_rt_err < 1e-12);
    card.notes = s_hala_precision_note(card.max_roundtrip_error, card.mean_roundtrip_error);

    return card;
}

HALA_EXPORT void hala_precision_card_print(const hala_precision_card_t* card) {
    if (!card) return;

    const hala_colorspace_info_t* src_info = hala_colorspace_get_info(card->src_cs);
    const hala_colorspace_info_t* dst_info = hala_colorspace_get_info(card->dst_cs);

    const char* src_name = src_info ? src_info->name : "unknown";
    const char* dst_name = dst_info ? dst_info->name : "unknown";

    printf("=== Precision Card ===\n");
    printf("  Source:              %s\n", src_name);
    printf("  Destination:         %s\n", dst_name);
    printf("  Samples:             %d\n", card->test_sample_count);
    printf("  Max roundtrip error: %.15e\n", card->max_roundtrip_error);
    printf("  Mean roundtrip error:%.15e\n", card->mean_roundtrip_error);
    printf("  Max channel error:   %.15e\n", card->max_channel_error);
    printf("  Lossless:            %s\n", card->is_lossless ? "yes" : "no");
    if (card->notes && card->notes[0]) {
        printf("  Notes:               %s\n", card->notes);
    }
    printf("======================\n");
}

/* ==================================================================
 *  H. Quantization Functions
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_image_to_u8(const hala_array_t* img) {
    if (!img) return NULL;

    hala_array_t* out = hala_array_empty(img->ndim, img->shape, HALA_U8);
    if (!out) return NULL;

    int64_t total = img->size;
    uint8_t* dst = (uint8_t*)out->data;

    for (int64_t i = 0; i < total; i++) {
        double val = hala_array_get_f64(img, i);
        /* Clamp to [0, 1] */
        if (val < 0.0) val = 0.0;
        if (val > 1.0) val = 1.0;
        dst[i] = (uint8_t)(val * 255.0 + 0.5);
    }

    return out;
}

HALA_EXPORT hala_array_t* hala_image_from_u8(const hala_array_t* img) {
    if (!img) return NULL;
    if (img->dtype != HALA_U8) return NULL;

    hala_array_t* out = hala_array_empty(img->ndim, img->shape, HALA_F64);
    if (!out) return NULL;

    int64_t total = img->size;
    const uint8_t* src = (const uint8_t*)img->data;
    double* dst = (double*)out->data;

    for (int64_t i = 0; i < total; i++) {
        dst[i] = (double)src[i] / 255.0;
    }

    return out;
}

HALA_EXPORT hala_array_t* hala_image_to_f32(const hala_array_t* img) {
    if (!img) return NULL;
    return hala_array_astype(img, HALA_F32);
}

HALA_EXPORT hala_array_t* hala_image_normalize(const hala_array_t* img) {
    if (!img) return NULL;

    int64_t total = img->size;
    if (total == 0) return hala_array_copy(img);

    /* Find min and max */
    double vmin = hala_array_get_f64(img, 0);
    double vmax = vmin;

    for (int64_t i = 1; i < total; i++) {
        double val = hala_array_get_f64(img, i);
        if (val < vmin) vmin = val;
        if (val > vmax) vmax = val;
    }

    hala_array_t* out = hala_array_empty(img->ndim, img->shape, HALA_F64);
    if (!out) return NULL;

    double range = vmax - vmin;
    if (range < 1e-15) {
        /* All values are the same, output zeros */
        for (int64_t i = 0; i < total; i++) {
            hala_array_set_f64(out, i, 0.0);
        }
    } else {
        double inv_range = 1.0 / range;
        for (int64_t i = 0; i < total; i++) {
            double val = hala_array_get_f64(img, i);
            hala_array_set_f64(out, i, (val - vmin) * inv_range);
        }
    }

    return out;
}

/* ==================================================================
 *  I. Delta E Color Distance Metrics
 * ================================================================== */

HALA_EXPORT double hala_delta_e_cie76(const hala_pixel_t* a, const hala_pixel_t* b) {
    if (!a || !b) return -1.0;

    double dL = a->ch[0] - b->ch[0];
    double da = a->ch[1] - b->ch[1];
    double db = a->ch[2] - b->ch[2];

    return sqrt(dL * dL + da * da + db * db);
}

HALA_EXPORT double hala_delta_e_cie94(const hala_pixel_t* a, const hala_pixel_t* b) {
    if (!a || !b) return -1.0;

    double L1 = a->ch[0], a1 = a->ch[1], b1 = a->ch[2];
    double L2 = b->ch[0], a2 = b->ch[1], b2 = b->ch[2];

    double kL = 1.0;
    double K1 = 0.045;
    double K2 = 0.015;

    double dL = L1 - L2;
    double da = a1 - a2;
    double db = b1 - b2;

    double C1 = sqrt(a1 * a1 + b1 * b1);
    double C2 = sqrt(a2 * a2 + b2 * b2);
    double dC = C1 - C2;

    double dH_sq = da * da + db * db - dC * dC;
    if (dH_sq < 0.0) dH_sq = 0.0;
    double dH = sqrt(dH_sq);

    double SL = 1.0;
    double SC = 1.0 + K1 * C1;
    double SH = 1.0 + K2 * C1;

    double t1 = dL / (kL * SL);
    double t2 = dC / SC;
    double t3 = dH / SH;

    return sqrt(t1 * t1 + t2 * t2 + t3 * t3);
}

static double deg2rad(double deg) { return deg * M_PI / 180.0; }
static double rad2deg(double rad) { return rad * 180.0 / M_PI; }

HALA_EXPORT double hala_delta_e_ciede2000(const hala_pixel_t* a, const hala_pixel_t* b) {
    if (!a || !b) return -1.0;

    double L1 = a->ch[0], a1 = a->ch[1], b1_val = a->ch[2];
    double L2 = b->ch[0], a2 = b->ch[1], b2_val = b->ch[2];

    double kL = 1.0, kC = 1.0, kH = 1.0;

    /* Step 1: Calculate Cab, hab */
    double C1_ab = sqrt(a1 * a1 + b1_val * b1_val);
    double C2_ab = sqrt(a2 * a2 + b2_val * b2_val);
    double C_bar_ab = (C1_ab + C2_ab) / 2.0;

    double C_bar_ab_7 = pow(C_bar_ab, 7.0);
    double twenty_five_7 = pow(25.0, 7.0);
    double G = 0.5 * (1.0 - sqrt(C_bar_ab_7 / (C_bar_ab_7 + twenty_five_7)));

    double a1_prime = a1 * (1.0 + G);
    double a2_prime = a2 * (1.0 + G);

    double C1_prime = sqrt(a1_prime * a1_prime + b1_val * b1_val);
    double C2_prime = sqrt(a2_prime * a2_prime + b2_val * b2_val);

    double h1_prime = rad2deg(atan2(b1_val, a1_prime));
    if (h1_prime < 0.0) h1_prime += 360.0;
    double h2_prime = rad2deg(atan2(b2_val, a2_prime));
    if (h2_prime < 0.0) h2_prime += 360.0;

    /* Step 2: Calculate dL, dC, dH */
    double dL_prime = L2 - L1;
    double dC_prime = C2_prime - C1_prime;

    double dh_prime;
    if (C1_prime * C2_prime == 0.0) {
        dh_prime = 0.0;
    } else if (fabs(h2_prime - h1_prime) <= 180.0) {
        dh_prime = h2_prime - h1_prime;
    } else if (h2_prime - h1_prime > 180.0) {
        dh_prime = h2_prime - h1_prime - 360.0;
    } else {
        dh_prime = h2_prime - h1_prime + 360.0;
    }

    double dH_prime = 2.0 * sqrt(C1_prime * C2_prime) * sin(deg2rad(dh_prime / 2.0));

    /* Step 3: Calculate CIEDE2000 */
    double L_bar_prime = (L1 + L2) / 2.0;
    double C_bar_prime = (C1_prime + C2_prime) / 2.0;

    double h_bar_prime;
    if (C1_prime * C2_prime == 0.0) {
        h_bar_prime = h1_prime + h2_prime;
    } else if (fabs(h1_prime - h2_prime) <= 180.0) {
        h_bar_prime = (h1_prime + h2_prime) / 2.0;
    } else if (h1_prime + h2_prime < 360.0) {
        h_bar_prime = (h1_prime + h2_prime + 360.0) / 2.0;
    } else {
        h_bar_prime = (h1_prime + h2_prime - 360.0) / 2.0;
    }

    double T = 1.0
        - 0.17 * cos(deg2rad(h_bar_prime - 30.0))
        + 0.24 * cos(deg2rad(2.0 * h_bar_prime))
        + 0.32 * cos(deg2rad(3.0 * h_bar_prime + 6.0))
        - 0.20 * cos(deg2rad(4.0 * h_bar_prime - 63.0));

    double L_bar_minus_50_sq = (L_bar_prime - 50.0) * (L_bar_prime - 50.0);
    double SL = 1.0 + 0.015 * L_bar_minus_50_sq / sqrt(20.0 + L_bar_minus_50_sq);
    double SC = 1.0 + 0.045 * C_bar_prime;
    double SH = 1.0 + 0.015 * C_bar_prime * T;

    double dtheta = 30.0 * exp(-((h_bar_prime - 275.0) / 25.0) * ((h_bar_prime - 275.0) / 25.0));
    double C_bar_prime_7 = pow(C_bar_prime, 7.0);
    double RC = 2.0 * sqrt(C_bar_prime_7 / (C_bar_prime_7 + twenty_five_7));
    double RT = -sin(deg2rad(2.0 * dtheta)) * RC;

    double term_L = dL_prime / (kL * SL);
    double term_C = dC_prime / (kC * SC);
    double term_H = dH_prime / (kH * SH);

    double dE = sqrt(term_L * term_L + term_C * term_C + term_H * term_H + RT * term_C * term_H);

    return dE;
}

/* ==================================================================
 *  I (cont). Delta E Map
 * ================================================================== */

HALA_EXPORT hala_array_t* hala_delta_e_map(
    const hala_array_t* img_a,
    const hala_array_t* img_b,
    int32_t             method)
{
    if (!img_a || !img_b) return NULL;
    if (img_a->ndim != 3 || img_b->ndim != 3) return NULL;

    int64_t H = img_a->shape[0];
    int64_t W = img_a->shape[1];
    int64_t C = img_a->shape[2];

    /* Both images must have same shape */
    if (img_b->shape[0] != H || img_b->shape[1] != W || img_b->shape[2] != C) return NULL;
    if (C < 3) return NULL;

    int64_t out_shape[2] = { H, W };
    hala_array_t* out = hala_array_zeros(2, out_shape, HALA_F64);
    if (!out) return NULL;

    for (int64_t y = 0; y < H; y++) {
        for (int64_t x = 0; x < W; x++) {
            int64_t base = y * W * C + x * C;

            hala_pixel_t pa;
            memset(&pa, 0, sizeof(pa));
            pa.colorspace = HALA_CS_LAB;
            pa.num_channels = 3;
            pa.source_dtype = HALA_F64;
            pa.ch[0] = hala_array_get_f64(img_a, base + 0);
            pa.ch[1] = hala_array_get_f64(img_a, base + 1);
            pa.ch[2] = hala_array_get_f64(img_a, base + 2);

            hala_pixel_t pb;
            memset(&pb, 0, sizeof(pb));
            pb.colorspace = HALA_CS_LAB;
            pb.num_channels = 3;
            pb.source_dtype = HALA_F64;
            pb.ch[0] = hala_array_get_f64(img_b, base + 0);
            pb.ch[1] = hala_array_get_f64(img_b, base + 1);
            pb.ch[2] = hala_array_get_f64(img_b, base + 2);

            double de;
            switch (method) {
            case 1:
                de = hala_delta_e_cie94(&pa, &pb);
                break;
            case 2:
                de = hala_delta_e_ciede2000(&pa, &pb);
                break;
            default:
                de = hala_delta_e_cie76(&pa, &pb);
                break;
            }

            int64_t out_flat = y * W + x;
            hala_array_set_f64(out, out_flat, de);
        }
    }

    return out;
}
