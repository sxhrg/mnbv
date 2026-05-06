/**
 * pixel.c - Color space info table and pixel object operations
 *
 * Implements the interfaces declared in hala_pixel.h:
 *   - Static color space information table (24 entries)
 *   - Color space query functions
 *   - Pixel creation, comparison, clamping, and blending
 */
#define HALA_BUILDING
#include "hala_pixel.h"
#include <string.h>
#include <ctype.h>
#include <math.h>

/* ══════════════════════════════════════════════════════════════════
 *  Color Space Information Table
 * ══════════════════════════════════════════════════════════════════ */

static const hala_colorspace_info_t s_colorspace_table[HALA_CS_COUNT] = {
    /* HALA_CS_GRAY (0) */
    {
        HALA_CS_GRAY, "Grayscale", "gray",
        1, false, true, NULL,
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 0.0, 0.0, 0.0}
    },
    /* HALA_CS_RGB (1) */
    {
        HALA_CS_RGB, "Linear RGB", "rgb",
        3, false, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_SRGB (2) */
    {
        HALA_CS_SRGB, "sRGB", "srgb",
        3, false, false, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_BGR (3) */
    {
        HALA_CS_BGR, "BGR", "bgr",
        3, false, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_RGBA (4) */
    {
        HALA_CS_RGBA, "Linear RGBA", "rgba",
        4, true, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 1.0}
    },
    /* HALA_CS_BGRA (5) */
    {
        HALA_CS_BGRA, "BGRA", "bgra",
        4, true, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 1.0}
    },
    /* HALA_CS_HSV (6) */
    {
        HALA_CS_HSV, "HSV", "hsv",
        3, false, false, NULL,
        {0.0, 0.0, 0.0, 0.0},
        {360.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_HSL (7) */
    {
        HALA_CS_HSL, "HSL", "hsl",
        3, false, false, NULL,
        {0.0, 0.0, 0.0, 0.0},
        {360.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_XYZ (8) */
    {
        HALA_CS_XYZ, "CIE XYZ", "xyz",
        3, false, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_LAB (9) */
    {
        HALA_CS_LAB, "CIE Lab", "lab",
        3, false, false, "D65",
        {0.0, -128.0, -128.0, 0.0},
        {100.0, 127.0, 127.0, 0.0}
    },
    /* HALA_CS_LUV (10) */
    {
        HALA_CS_LUV, "CIE Luv", "luv",
        3, false, false, "D65",
        {0.0, -134.0, -140.0, 0.0},
        {100.0, 220.0, 122.0, 0.0}
    },
    /* HALA_CS_YCBCR_BT601 (11) */
    {
        HALA_CS_YCBCR_BT601, "YCbCr BT.601", "ycbcr601",
        3, false, false, NULL,
        {0.0, -0.5, -0.5, 0.0},
        {1.0,  0.5,  0.5, 0.0}
    },
    /* HALA_CS_YCBCR_BT709 (12) */
    {
        HALA_CS_YCBCR_BT709, "YCbCr BT.709", "ycbcr709",
        3, false, false, NULL,
        {0.0, -0.5, -0.5, 0.0},
        {1.0,  0.5,  0.5, 0.0}
    },
    /* HALA_CS_YCBCR_BT2020 (13) */
    {
        HALA_CS_YCBCR_BT2020, "YCbCr BT.2020", "ycbcr2020",
        3, false, false, NULL,
        {0.0, -0.5, -0.5, 0.0},
        {1.0,  0.5,  0.5, 0.0}
    },
    /* HALA_CS_YUV (14) */
    {
        HALA_CS_YUV, "YUV", "yuv",
        3, false, false, NULL,
        {0.0, -0.5, -0.5, 0.0},
        {1.0,  0.5,  0.5, 0.0}
    },
    /* HALA_CS_CMY (15) */
    {
        HALA_CS_CMY, "CMY", "cmy",
        3, false, false, NULL,
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_CMYK (16) */
    {
        HALA_CS_CMYK, "CMYK", "cmyk",
        4, false, false, NULL,
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 1.0}
    },
    /* HALA_CS_LCH (17) */
    {
        HALA_CS_LCH, "CIE LCH", "lch",
        3, false, false, NULL,
        {0.0, 0.0, 0.0, 0.0},
        {100.0, 181.0, 360.0, 0.0}
    },
    /* HALA_CS_OKLAB (18) */
    {
        HALA_CS_OKLAB, "Oklab", "oklab",
        3, false, false, NULL,
        {0.0, -0.5, -0.5, 0.0},
        {1.0,  0.5,  0.5, 0.0}
    },
    /* HALA_CS_OKLCH (19) */
    {
        HALA_CS_OKLCH, "Oklch", "oklch",
        3, false, false, NULL,
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 0.5, 360.0, 0.0}
    },
    /* HALA_CS_REC2020 (20) */
    {
        HALA_CS_REC2020, "Rec.2020", "rec2020",
        3, false, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_DISPLAY_P3 (21) */
    {
        HALA_CS_DISPLAY_P3, "Display P3", "displayp3",
        3, false, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_ADOBE_RGB (22) */
    {
        HALA_CS_ADOBE_RGB, "Adobe RGB", "adobergb",
        3, false, true, "D65",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
    /* HALA_CS_PROPHOTO (23) */
    {
        HALA_CS_PROPHOTO, "ProPhoto RGB", "prophoto",
        3, false, true, "D50",
        {0.0, 0.0, 0.0, 0.0},
        {1.0, 1.0, 1.0, 0.0}
    },
};

/* ══════════════════════════════════════════════════════════════════
 *  Color Space Query Functions
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT const hala_colorspace_info_t*
hala_colorspace_get_info(hala_colorspace_t cs)
{
    if (cs < 0 || cs >= HALA_CS_COUNT)
        return NULL;
    return &s_colorspace_table[cs];
}

typedef struct {
    const char* alias;
    hala_colorspace_t colorspace;
} hala_colorspace_alias_t;

static bool
s_hala_colorspace_name_matches(const char* input, const char* candidate);

static const hala_colorspace_alias_t s_hala_colorspace_aliases[] = {
    { "grey", HALA_CS_GRAY },
    { "grayscale", HALA_CS_GRAY },
    { "greyscale", HALA_CS_GRAY },
    { "linear_rgb", HALA_CS_RGB },
    { "standard_rgb", HALA_CS_SRGB },
    { "s_rgb", HALA_CS_SRGB },
    { "linear_rgba", HALA_CS_RGBA },
    { "bgra8888", HALA_CS_BGRA },
    { "cie_xyz", HALA_CS_XYZ },
    { "cielab", HALA_CS_LAB },
    { "cie_lab", HALA_CS_LAB },
    { "cieluv", HALA_CS_LUV },
    { "cie_luv", HALA_CS_LUV },
    { "ycbcr_bt601", HALA_CS_YCBCR_BT601 },
    { "ycbcr_bt_601", HALA_CS_YCBCR_BT601 },
    { "bt601", HALA_CS_YCBCR_BT601 },
    { "ycbcr_bt709", HALA_CS_YCBCR_BT709 },
    { "ycbcr_bt_709", HALA_CS_YCBCR_BT709 },
    { "bt709", HALA_CS_YCBCR_BT709 },
    { "ycbcr_bt2020", HALA_CS_YCBCR_BT2020 },
    { "ycbcr_bt_2020", HALA_CS_YCBCR_BT2020 },
    { "bt2020", HALA_CS_YCBCR_BT2020 },
    { "cielch", HALA_CS_LCH },
    { "cie_lch", HALA_CS_LCH },
    { "ok_lab", HALA_CS_OKLAB },
    { "ok_lch", HALA_CS_OKLCH },
    { "rec_2020", HALA_CS_REC2020 },
    { "bt_2020", HALA_CS_REC2020 },
    { "display_p3", HALA_CS_DISPLAY_P3 },
    { "p3", HALA_CS_DISPLAY_P3 },
    { "adobe_rgb", HALA_CS_ADOBE_RGB },
    { "prophoto_rgb", HALA_CS_PROPHOTO },
};

HALA_EXPORT hala_colorspace_t
hala_colorspace_from_name(const char* name)
{
    if (!name)
        return HALA_CS_COUNT;

    for (int i = 0; i < HALA_CS_COUNT; ++i) {
        const hala_colorspace_info_t* info = &s_colorspace_table[i];

        /* Compare against both the human-readable name and the short name */
        const char* candidates[2] = { info->name, info->short_name };
        for (int c = 0; c < 2; ++c) {
            const char* candidate = candidates[c];
            if (!candidate)
                continue;
            if (s_hala_colorspace_name_matches(name, candidate))
                return (hala_colorspace_t)i;
        }
    }

    for (int i = 0; i < (int)(sizeof(s_hala_colorspace_aliases) / sizeof(s_hala_colorspace_aliases[0])); ++i) {
        if (s_hala_colorspace_name_matches(name, s_hala_colorspace_aliases[i].alias))
            return s_hala_colorspace_aliases[i].colorspace;
    }

    return HALA_CS_COUNT;
}

HALA_EXPORT int32_t
hala_colorspace_num_channels(hala_colorspace_t cs)
{
    if (cs < 0 || cs >= HALA_CS_COUNT)
        return 0;
    return s_colorspace_table[cs].num_channels;
}

static int32_t
s_hala_pixel_expected_channels(hala_colorspace_t cs, int32_t nch)
{
    const hala_colorspace_info_t* info = hala_colorspace_get_info(cs);
    if (info && info->num_channels > 0)
        return info->num_channels;

    if (nch > HALA_PIXEL_MAX_CHANNELS)
        nch = HALA_PIXEL_MAX_CHANNELS;
    if (nch < 0)
        nch = 0;
    return nch;
}

static bool
s_hala_colorspace_name_matches(const char* input, const char* candidate)
{
    const char* a;
    const char* b;
    bool match = true;

    if (!input || !candidate)
        return false;

    a = input;
    b = candidate;
    while (*a || *b) {
        while (*a && !isalnum((unsigned char)*a))
            ++a;
        while (*b && !isalnum((unsigned char)*b))
            ++b;
        if (*a == '\0' || *b == '\0')
            break;
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            match = false;
            break;
        }
        ++a;
        ++b;
    }
    while (*a && !isalnum((unsigned char)*a))
        ++a;
    while (*b && !isalnum((unsigned char)*b))
        ++b;
    return match && *a == '\0' && *b == '\0';
}

static double
s_hala_pixel_default_channel(const hala_colorspace_info_t* info, int32_t index)
{
    if (!info || index < 0 || index >= HALA_PIXEL_MAX_CHANNELS)
        return 0.0;

    if (info->has_alpha && index == info->num_channels - 1)
        return info->channel_max[index];

    if (index < info->num_channels)
        return info->channel_min[index];

    return 0.0;
}

/* ══════════════════════════════════════════════════════════════════
 *  Pixel Object Functions
 * ══════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_pixel_t
hala_pixel_create(hala_colorspace_t cs, int32_t nch, const double* values)
{
    hala_pixel_t px;
    const hala_colorspace_info_t* info;
    int32_t expected_nch;
    int32_t copy_nch;

    memset(&px, 0, sizeof(px));
    px.colorspace = cs;
    px.source_dtype = HALA_F64;
    info = hala_colorspace_get_info(cs);
    expected_nch = s_hala_pixel_expected_channels(cs, nch);
    copy_nch = nch;

    if (copy_nch > HALA_PIXEL_MAX_CHANNELS)
        copy_nch = HALA_PIXEL_MAX_CHANNELS;
    if (copy_nch < 0)
        copy_nch = 0;

    px.num_channels = expected_nch;
    for (int32_t i = 0; i < px.num_channels; ++i)
        px.ch[i] = s_hala_pixel_default_channel(info, i);

    if (values) {
        if (copy_nch > px.num_channels)
            copy_nch = px.num_channels;
        for (int32_t i = 0; i < copy_nch; ++i)
            px.ch[i] = values[i];
    }

    return info ? hala_pixel_clamp(&px) : px;
}

HALA_EXPORT hala_pixel_t
hala_pixel_gray(double luminance)
{
    double v = luminance;
    return hala_pixel_create(HALA_CS_GRAY, 1, &v);
}

HALA_EXPORT hala_pixel_t
hala_pixel_rgb(double r, double g, double b)
{
    double v[3] = { r, g, b };
    return hala_pixel_create(HALA_CS_RGB, 3, v);
}

HALA_EXPORT hala_pixel_t
hala_pixel_rgba(double r, double g, double b, double a)
{
    double v[4] = { r, g, b, a };
    return hala_pixel_create(HALA_CS_RGBA, 4, v);
}

HALA_EXPORT bool
hala_pixel_approx_equal(const hala_pixel_t* a, const hala_pixel_t* b, double tol)
{
    if (!a || !b)
        return false;
    if (tol < 0.0)
        tol = -tol;
    if (a->colorspace != b->colorspace)
        return false;
    if (a->num_channels != b->num_channels)
        return false;

    for (int32_t i = 0; i < a->num_channels; ++i) {
        if (fabs(a->ch[i] - b->ch[i]) > tol)
            return false;
    }
    return true;
}

HALA_EXPORT hala_pixel_t
hala_pixel_clamp(const hala_pixel_t* px)
{
    hala_pixel_t out;
    int32_t nch;
    memset(&out, 0, sizeof(out));

    if (!px)
        return out;

    out = *px;

    const hala_colorspace_info_t* info = hala_colorspace_get_info(px->colorspace);
    if (!info)
        return out;

    nch = s_hala_pixel_expected_channels(px->colorspace, px->num_channels);
    out.num_channels = nch;

    for (int32_t i = 0; i < nch; ++i) {
        double lo = info->channel_min[i];
        double hi = info->channel_max[i];
        if (!isfinite(out.ch[i])) {
            out.ch[i] = s_hala_pixel_default_channel(info, i);
            continue;
        }
        if (out.ch[i] < lo) out.ch[i] = lo;
        if (out.ch[i] > hi) out.ch[i] = hi;
    }
    return out;
}

HALA_EXPORT hala_pixel_t
hala_pixel_blend_over(const hala_pixel_t* fg, const hala_pixel_t* bg)
{
    hala_pixel_t out;
    hala_pixel_t fg_work;
    hala_pixel_t bg_work;
    memset(&out, 0, sizeof(out));

    if (!fg || !bg)
        return out;

    /*
     * Porter-Duff "over" compositing:
     *   out_a = fg_a + bg_a * (1 - fg_a)
     *   out_c = (fg_c * fg_a + bg_c * bg_a * (1 - fg_a)) / out_a
     *
     * We require both pixels to be in the same color space.
     * Alpha is expected in the last channel for spaces that have it,
     * otherwise we treat alpha as 1.0 (fully opaque).
     */

    fg_work = hala_pixel_clamp(fg);
    if (!hala_colorspace_get_info(fg_work.colorspace))
        return out;

    if (bg->colorspace != fg_work.colorspace)
        bg_work = hala_pixel_convert(bg, fg_work.colorspace);
    else
        bg_work = hala_pixel_clamp(bg);

    const hala_colorspace_info_t* fg_info = hala_colorspace_get_info(fg_work.colorspace);
    const hala_colorspace_info_t* bg_info = hala_colorspace_get_info(bg_work.colorspace);
    if (!fg_info || !bg_info)
        return out;

    /* Determine alpha values */
    double fg_a = 1.0;
    double bg_a = 1.0;
    int32_t color_channels = fg_work.num_channels;

    if (fg_info->has_alpha && fg_work.num_channels >= 2) {
        fg_a = fg_work.ch[fg_work.num_channels - 1];
        color_channels = fg_work.num_channels - 1;
    }
    if (bg_info->has_alpha && bg_work.num_channels >= 2) {
        bg_a = bg_work.ch[bg_work.num_channels - 1];
    }

    if (fg_a < 0.0) fg_a = 0.0;
    if (fg_a > 1.0) fg_a = 1.0;
    if (bg_a < 0.0) bg_a = 0.0;
    if (bg_a > 1.0) bg_a = 1.0;

    double out_a = fg_a + bg_a * (1.0 - fg_a);

    out.colorspace = fg_work.colorspace;
    out.source_dtype = fg_work.source_dtype;
    out.num_channels = fg_work.num_channels;

    if (out_a < 1e-12) {
        /* Fully transparent result */
        for (int32_t i = 0; i < out.num_channels; ++i)
            out.ch[i] = 0.0;
        return out;
    }

    /* Blend color channels */
    for (int32_t i = 0; i < color_channels; ++i) {
        out.ch[i] = (fg_work.ch[i] * fg_a + bg_work.ch[i] * bg_a * (1.0 - fg_a)) / out_a;
    }

    /* Set output alpha if the color space has it */
    if (fg_info->has_alpha && fg_work.num_channels >= 2) {
        out.ch[fg_work.num_channels - 1] = out_a;
    }

    return hala_pixel_clamp(&out);
}
