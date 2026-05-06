/**
 * hala_pixel.h - Pixel types, color spaces, and color conversion
 *
 * Part of HaLa Image/CV/Video subsystem (Direction 11, Topic 01).
 *
 * Frozen objects:
 *   1. Pixel object (hala_pixel_t)
 *   2. Color space table (hala_colorspace_t / hala_colorspace_info_t)
 *   3. Conversion trace record (hala_color_convert_trace_t)
 *   4. Precision card (hala_precision_card_t)
 *
 * Conventions:
 *   - All color values are stored as double for maximum precision in
 *     intermediate computations. Final output can be quantized to U8/U16/F32.
 *   - Color space conversions go through a canonical intermediate (linear RGB
 *     or XYZ) to avoid O(N^2) converter explosion.
 *   - Every conversion records a trace entry for diagnostics and audit.
 */
#ifndef HALA_PIXEL_H
#define HALA_PIXEL_H

#include "hala_platform.h"
#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ══════════════════════════════════════════════════════════════════
 *  1. Color Space Enumeration & Info Table
 * ══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_CS_GRAY        = 0,   /* Single-channel luminance                */
    HALA_CS_RGB         = 1,   /* Linear RGB  (rec.709 primaries)         */
    HALA_CS_SRGB        = 2,   /* sRGB (gamma-encoded)                    */
    HALA_CS_BGR         = 3,   /* BGR channel order (for interop)         */
    HALA_CS_RGBA        = 4,   /* Linear RGB + alpha                      */
    HALA_CS_BGRA        = 5,   /* BGR + alpha                             */
    HALA_CS_HSV         = 6,   /* Hue-Saturation-Value                    */
    HALA_CS_HSL         = 7,   /* Hue-Saturation-Lightness                */
    HALA_CS_XYZ         = 8,   /* CIE 1931 XYZ (D65 illuminant)          */
    HALA_CS_LAB         = 9,   /* CIE L*a*b* (D65)                       */
    HALA_CS_LUV         = 10,  /* CIE L*u*v* (D65)                       */
    HALA_CS_YCBCR_BT601 = 11,  /* YCbCr BT.601                           */
    HALA_CS_YCBCR_BT709 = 12,  /* YCbCr BT.709                           */
    HALA_CS_YCBCR_BT2020= 13,  /* YCbCr BT.2020                          */
    HALA_CS_YUV         = 14,  /* Analog YUV                              */
    HALA_CS_CMY         = 15,  /* Cyan-Magenta-Yellow                     */
    HALA_CS_CMYK        = 16,  /* Cyan-Magenta-Yellow-Key                 */
    HALA_CS_LCH         = 17,  /* CIE LCH (cylindrical Lab)              */
    HALA_CS_OKLAB       = 18,  /* Oklab perceptual color space            */
    HALA_CS_OKLCH       = 19,  /* Oklch (cylindrical Oklab)               */
    HALA_CS_REC2020     = 20,  /* Rec.2020 linear RGB                     */
    HALA_CS_DISPLAY_P3  = 21,  /* Display P3 linear RGB                   */
    HALA_CS_ADOBE_RGB   = 22,  /* Adobe RGB (1998)                        */
    HALA_CS_PROPHOTO    = 23,  /* ProPhoto RGB (ROMM)                     */
    HALA_CS_COUNT       = 24
} hala_colorspace_t;

/** Static info for each color space. */
typedef struct {
    hala_colorspace_t   id;
    const char*         name;           /* Human-readable name              */
    const char*         short_name;     /* Compact identifier               */
    int32_t             num_channels;   /* Typical channel count             */
    bool                has_alpha;      /* Whether alpha is part of the spec */
    bool                is_linear;      /* Linear light (no gamma)           */
    const char*         illuminant;     /* Reference illuminant (e.g. "D65") */
    double              channel_min[4]; /* Per-channel minimum               */
    double              channel_max[4]; /* Per-channel maximum               */
} hala_colorspace_info_t;

/** Get info for a color space. Returns NULL if id is invalid. */
HALA_EXPORT const hala_colorspace_info_t* hala_colorspace_get_info(hala_colorspace_t cs);

/** Lookup color space by name (case-insensitive). Returns HALA_CS_COUNT on failure. */
HALA_EXPORT hala_colorspace_t hala_colorspace_from_name(const char* name);

/** Get the number of channels for a color space. */
HALA_EXPORT int32_t hala_colorspace_num_channels(hala_colorspace_t cs);

/* ══════════════════════════════════════════════════════════════════
 *  2. Pixel Object
 * ══════════════════════════════════════════════════════════════════ */

/** Maximum channels a pixel can hold. */
#define HALA_PIXEL_MAX_CHANNELS 8

/**
 * A single pixel value with color space metadata.
 * Used for point queries, diagnostics, and conversion tracing.
 */
typedef struct {
    double              ch[HALA_PIXEL_MAX_CHANNELS];
    int32_t             num_channels;
    hala_colorspace_t   colorspace;
    hala_dtype_t        source_dtype;   /* Original storage dtype */
} hala_pixel_t;

/** Create a pixel from channel values. */
HALA_EXPORT hala_pixel_t hala_pixel_create(hala_colorspace_t cs, int32_t nch, const double* values);

/** Create a grayscale pixel. */
HALA_EXPORT hala_pixel_t hala_pixel_gray(double luminance);

/** Create an RGB pixel. */
HALA_EXPORT hala_pixel_t hala_pixel_rgb(double r, double g, double b);

/** Create an RGBA pixel. */
HALA_EXPORT hala_pixel_t hala_pixel_rgba(double r, double g, double b, double a);

/** Compare two pixels for approximate equality. */
HALA_EXPORT bool hala_pixel_approx_equal(const hala_pixel_t* a, const hala_pixel_t* b, double tol);

/** Clamp pixel channels to the valid range of its color space. */
HALA_EXPORT hala_pixel_t hala_pixel_clamp(const hala_pixel_t* px);

/** Blend two pixels (alpha compositing, Porter-Duff over). */
HALA_EXPORT hala_pixel_t hala_pixel_blend_over(const hala_pixel_t* fg, const hala_pixel_t* bg);

/* ══════════════════════════════════════════════════════════════════
 *  3. Color Conversion (pixel-level)
 * ══════════════════════════════════════════════════════════════════ */

/** Convert a single pixel between color spaces. */
HALA_EXPORT hala_pixel_t hala_pixel_convert(const hala_pixel_t* src, hala_colorspace_t dst_cs);

/* ── Core conversion building blocks (all operate on double[3] or double[4]) ── */

HALA_EXPORT void hala_srgb_to_linear(const double* srgb, double* linear);
HALA_EXPORT void hala_linear_to_srgb(const double* linear, double* srgb);

HALA_EXPORT void hala_rgb_to_xyz(const double* rgb, double* xyz);
HALA_EXPORT void hala_xyz_to_rgb(const double* xyz, double* rgb);

HALA_EXPORT void hala_xyz_to_lab(const double* xyz, double* lab);
HALA_EXPORT void hala_lab_to_xyz(const double* lab, double* xyz);

HALA_EXPORT void hala_xyz_to_luv(const double* xyz, double* luv);
HALA_EXPORT void hala_luv_to_xyz(const double* luv, double* xyz);

HALA_EXPORT void hala_lab_to_lch(const double* lab, double* lch);
HALA_EXPORT void hala_lch_to_lab(const double* lch, double* lab);

HALA_EXPORT void hala_rgb_to_hsv(const double* rgb, double* hsv);
HALA_EXPORT void hala_hsv_to_rgb(const double* hsv, double* rgb);

HALA_EXPORT void hala_rgb_to_hsl(const double* rgb, double* hsl);
HALA_EXPORT void hala_hsl_to_rgb(const double* hsl, double* rgb);

HALA_EXPORT void hala_rgb_to_ycbcr_bt601(const double* rgb, double* ycbcr);
HALA_EXPORT void hala_ycbcr_bt601_to_rgb(const double* ycbcr, double* rgb);

HALA_EXPORT void hala_rgb_to_ycbcr_bt709(const double* rgb, double* ycbcr);
HALA_EXPORT void hala_ycbcr_bt709_to_rgb(const double* ycbcr, double* rgb);

HALA_EXPORT void hala_rgb_to_ycbcr_bt2020(const double* rgb, double* ycbcr);
HALA_EXPORT void hala_ycbcr_bt2020_to_rgb(const double* ycbcr, double* rgb);

HALA_EXPORT void hala_rgb_to_cmy(const double* rgb, double* cmy);
HALA_EXPORT void hala_cmy_to_rgb(const double* cmy, double* rgb);

HALA_EXPORT void hala_cmy_to_cmyk(const double* cmy, double* cmyk);
HALA_EXPORT void hala_cmyk_to_cmy(const double* cmyk, double* cmy);

HALA_EXPORT void hala_rgb_to_oklab(const double* rgb, double* oklab);
HALA_EXPORT void hala_oklab_to_rgb(const double* oklab, double* rgb);

HALA_EXPORT void hala_oklab_to_oklch(const double* oklab, double* oklch);
HALA_EXPORT void hala_oklch_to_oklab(const double* oklch, double* oklab);

/* ── Wide-gamut RGB conversions (through XYZ) ── */
HALA_EXPORT void hala_rgb_to_rec2020(const double* rgb, double* rec2020);
HALA_EXPORT void hala_rec2020_to_rgb(const double* rec2020, double* rgb);

HALA_EXPORT void hala_rgb_to_display_p3(const double* rgb, double* p3);
HALA_EXPORT void hala_display_p3_to_rgb(const double* p3, double* rgb);

HALA_EXPORT void hala_rgb_to_adobe_rgb(const double* rgb, double* adobe);
HALA_EXPORT void hala_adobe_rgb_to_rgb(const double* adobe, double* rgb);

HALA_EXPORT void hala_rgb_to_prophoto(const double* rgb, double* prophoto);
HALA_EXPORT void hala_prophoto_to_rgb(const double* prophoto, double* rgb);

/* ══════════════════════════════════════════════════════════════════
 *  4. Image-level Color Conversion
 * ══════════════════════════════════════════════════════════════════ */

/**
 * Convert an entire image between color spaces.
 *
 * @param img       Source image array. Shape: [H, W, C] or [H, W] for gray.
 * @param src_cs    Source color space.
 * @param dst_cs    Destination color space.
 * @return          New array in destination color space, or NULL on error.
 */
HALA_EXPORT hala_array_t* hala_image_convert_colorspace(
    const hala_array_t* img,
    hala_colorspace_t   src_cs,
    hala_colorspace_t   dst_cs
);

/** Convert image to grayscale (luminance). */
HALA_EXPORT hala_array_t* hala_image_to_gray(const hala_array_t* img, hala_colorspace_t src_cs);

/** Split image channels into separate arrays. */
HALA_EXPORT hala_status_t hala_image_split_channels(
    const hala_array_t* img,
    hala_array_t**      channels,   /* Output: array of channel arrays */
    int32_t*            num_channels
);

/** Merge separate channel arrays into a single image. */
HALA_EXPORT hala_array_t* hala_image_merge_channels(
    const hala_array_t** channels,
    int32_t              num_channels
);

/* ══════════════════════════════════════════════════════════════════
 *  5. Conversion Trace Record (diagnostics & audit)
 * ══════════════════════════════════════════════════════════════════ */

#define HALA_COLOR_TRACE_MAX_STEPS 8

typedef struct {
    hala_colorspace_t   from_cs;
    hala_colorspace_t   to_cs;
    double              max_error;      /* Max channel error in this step */
    double              elapsed_us;     /* Microseconds for this step    */
} hala_color_trace_step_t;

typedef struct {
    hala_color_trace_step_t steps[HALA_COLOR_TRACE_MAX_STEPS];
    int32_t                 num_steps;
    hala_colorspace_t       original_cs;
    hala_colorspace_t       final_cs;
    double                  total_elapsed_us;
    bool                    gamut_clipped;   /* True if any value was clamped */
    int64_t                 pixels_processed;
} hala_color_convert_trace_t;

/** Enable/disable conversion tracing (thread-local). */
HALA_EXPORT void hala_color_trace_enable(bool enable);

/** Get the last conversion trace. Returns NULL if tracing is disabled. */
HALA_EXPORT const hala_color_convert_trace_t* hala_color_trace_get_last(void);

/** Reset the trace buffer. */
HALA_EXPORT void hala_color_trace_reset(void);

/* ══════════════════════════════════════════════════════════════════
 *  6. Precision Card
 * ══════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_colorspace_t   src_cs;
    hala_colorspace_t   dst_cs;
    double              max_roundtrip_error;    /* Max |src - roundtrip(src)| */
    double              mean_roundtrip_error;
    double              max_channel_error;
    int32_t             test_sample_count;
    bool                is_lossless;            /* True if conversion is exact */
    const char*         notes;
} hala_precision_card_t;

/**
 * Compute a precision card for a given conversion pair.
 * Runs a battery of test samples and measures roundtrip error.
 */
HALA_EXPORT hala_precision_card_t hala_precision_card_compute(
    hala_colorspace_t src_cs,
    hala_colorspace_t dst_cs,
    int32_t           num_samples
);

/** Print a precision card to stdout. */
HALA_EXPORT void hala_precision_card_print(const hala_precision_card_t* card);

/* ══════════════════════════════════════════════════════════════════
 *  7. Pixel Format Quantization
 * ══════════════════════════════════════════════════════════════════ */

/** Quantize a float64 image to uint8 [0,255]. */
HALA_EXPORT hala_array_t* hala_image_to_u8(const hala_array_t* img);

/** Promote a uint8 image to float64 [0.0, 1.0]. */
HALA_EXPORT hala_array_t* hala_image_from_u8(const hala_array_t* img);

/** Quantize a float64 image to float32. */
HALA_EXPORT hala_array_t* hala_image_to_f32(const hala_array_t* img);

/** Normalize image to [0, 1] range. */
HALA_EXPORT hala_array_t* hala_image_normalize(const hala_array_t* img);

/* ══════════════════════════════════════════════════════════════════
 *  8. Color Distance Metrics
 * ══════════════════════════════════════════════════════════════════ */

/** CIE76 Delta E (Euclidean distance in L*a*b*). */
HALA_EXPORT double hala_delta_e_cie76(const hala_pixel_t* a, const hala_pixel_t* b);

/** CIE94 Delta E. */
HALA_EXPORT double hala_delta_e_cie94(const hala_pixel_t* a, const hala_pixel_t* b);

/** CIEDE2000 Delta E. */
HALA_EXPORT double hala_delta_e_ciede2000(const hala_pixel_t* a, const hala_pixel_t* b);

/** Compute Delta E map between two images (both must be in Lab). */
HALA_EXPORT hala_array_t* hala_delta_e_map(
    const hala_array_t* img_a,
    const hala_array_t* img_b,
    int32_t             method  /* 0=CIE76, 1=CIE94, 2=CIEDE2000 */
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_PIXEL_H */
