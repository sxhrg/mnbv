// hola/colorscience/gamut_map.cpp - Gamut mapping implementations
#include "hola/colorscience/gamut_map.h"
#include "hola/colorscience/gamut.h"
#include "hola/colorscience/convert.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>

namespace hola::color {

// ============================================================
// In-gamut check
// ============================================================

bool is_in_gamut(f32 r, f32 g, f32 b) {
    return r >= 0.0f && r <= 1.0f &&
           g >= 0.0f && g <= 1.0f &&
           b >= 0.0f && b <= 1.0f;
}

// ============================================================
// Clip method
// ============================================================

static void gamut_map_clip(f32& r, f32& g, f32& b) {
    r = algo::clamp(r, 0.0f, 1.0f);
    g = algo::clamp(g, 0.0f, 1.0f);
    b = algo::clamp(b, 0.0f, 1.0f);
}

static void mat3_apply(const algo::Mat3& m,
                       f32 in_r,
                       f32 in_g,
                       f32 in_b,
                       f32& out_r,
                       f32& out_g,
                       f32& out_b) {
    out_r = m.at(0, 0) * in_r + m.at(0, 1) * in_g + m.at(0, 2) * in_b;
    out_g = m.at(1, 0) * in_r + m.at(1, 1) * in_g + m.at(1, 2) * in_b;
    out_b = m.at(2, 0) * in_r + m.at(2, 1) * in_g + m.at(2, 2) * in_b;
}

static f32 smoothstep01(f32 value) {
    value = algo::clamp(value, 0.0f, 1.0f);
    return value * value * (3.0f - 2.0f * value);
}

static f32 compress_reference_excursion(f32 excursion, const GamutMapParams& params) {
    const f32 threshold = std::max(params.reference_threshold, 0.0f);
    const f32 limit = std::max(params.reference_limit, threshold + 1.0e-6f);
    if (excursion <= threshold) {
        return excursion;
    }
    if (excursion >= limit) {
        return 0.0f;
    }

    const f32 t = (excursion - threshold) / (limit - threshold);
    return excursion * (1.0f - smoothstep01(t));
}

static void fit_rgb_to_unit_cube_preserve_hue(f32& r, f32& g, f32& b) {
    if (!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b)) {
        gamut_map_clip(r, g, b);
        return;
    }

    f32 peak = std::max({r, g, b});
    if (peak > 1.0f) {
        const f32 scale = 1.0f / peak;
        r *= scale;
        g *= scale;
        b *= scale;
        peak = 1.0f;
    }

    const f32 floor = std::min({r, g, b});
    if (floor < 0.0f) {
        const f32 anchor = std::max(peak, 0.0f);
        if (anchor > 1.0e-6f) {
            const f32 t = anchor / (anchor - floor);
            r = anchor + (r - anchor) * t;
            g = anchor + (g - anchor) * t;
            b = anchor + (b - anchor) * t;
        } else {
            r = 0.0f;
            g = 0.0f;
            b = 0.0f;
        }
    }

    gamut_map_clip(r, g, b);
}

// ============================================================
// Compress method
// ============================================================

// Smooth compression curve based on tanh
// Maps [threshold, limit] -> [threshold, 1.0] smoothly
static f32 compress_channel(f32 v, f32 threshold, f32 limit) {
    if (v <= threshold) return v;
    if (v >= limit) return 1.0f;

    // Normalize the out-of-threshold range
    f32 range_in = limit - threshold;
    f32 range_out = 1.0f - threshold;
    if (range_in < 1e-7f) return threshold;

    f32 t = (v - threshold) / range_in;  // [0, 1]
    // tanh-based smooth compression
    f32 compressed = std::tanh(t * 1.5f) / std::tanh(1.5f);
    return threshold + compressed * range_out;
}

// Compress negative values symmetrically
static f32 compress_channel_neg(f32 v, f32 threshold, f32 limit) {
    if (v < 0.0f) {
        // Mirror: compress the negative side toward 0
        f32 neg_limit = limit - 1.0f; // how far negative we handle
        if (neg_limit < 1e-7f) return 0.0f;
        f32 t = std::min(-v / neg_limit, 1.0f);
        f32 compressed = std::tanh(t * 1.5f) / std::tanh(1.5f);
        return -compressed * threshold * 0.1f; // small negative allowed, then clamp
    }
    return compress_channel(v, threshold, limit);
}

static void gamut_map_compress(f32& r, f32& g, f32& b, const GamutMapParams& params) {
    f32 threshold = params.threshold;
    f32 limit = params.limit;

    if (params.protect_neutrals) {
        // Compute luminance as neutral axis reference
        f32 lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        lum = algo::clamp(lum, 0.0f, 1.0f);

        // Compress each channel's distance from the neutral axis
        auto compress_toward_neutral = [&](f32 v) -> f32 {
            f32 dist = v - lum;
            if (std::abs(dist) < 1e-7f) return algo::clamp(v, 0.0f, 1.0f);

            f32 abs_dist = std::abs(dist);
            f32 sign = (dist > 0.0f) ? 1.0f : -1.0f;

            // Threshold and limit in terms of distance from neutral
            f32 dist_threshold = threshold * (1.0f - lum);
            if (sign < 0.0f) dist_threshold = threshold * lum;

            f32 dist_limit = limit * (1.0f - lum);
            if (sign < 0.0f) dist_limit = limit * lum;

            if (dist_limit < 1e-7f) return algo::clamp(v, 0.0f, 1.0f);

            if (abs_dist <= dist_threshold) return v;

            f32 range_in = dist_limit - dist_threshold;
            f32 range_out = dist_limit - dist_threshold;
            if (range_in < 1e-7f) return algo::clamp(v, 0.0f, 1.0f);

            // Compress excess beyond threshold
            f32 excess = abs_dist - dist_threshold;
            f32 t = std::min(excess / range_in, 1.0f);
            f32 compressed = std::tanh(t * 1.5f) / std::tanh(1.5f);
            f32 new_dist = dist_threshold + compressed * range_out;

            f32 result = lum + sign * new_dist;
            return algo::clamp(result, 0.0f, 1.0f);
        };

        r = compress_toward_neutral(r);
        g = compress_toward_neutral(g);
        b = compress_toward_neutral(b);
    } else {
        // Simple per-channel compression
        r = compress_channel_neg(r, threshold, limit);
        g = compress_channel_neg(g, threshold, limit);
        b = compress_channel_neg(b, threshold, limit);
        r = algo::clamp(r, 0.0f, 1.0f);
        g = algo::clamp(g, 0.0f, 1.0f);
        b = algo::clamp(b, 0.0f, 1.0f);
    }
}

// ============================================================
// Perceptual method
// ============================================================

static void gamut_map_perceptual(f32& r, f32& g, f32& b, const GamutMapParams& params) {
    // Convert to Lab for perceptual uniformity
    f32 L, a, lab_b;
    rgb_to_lab(r, g, b, L, a, lab_b, ColorSpace::sRGB);

    // Preserve lightness, reduce chroma until in gamut
    // Binary search approach
    f32 chroma = std::sqrt(a * a + lab_b * lab_b);
    if (chroma < 1e-7f) {
        // Achromatic - just clamp
        lab_to_rgb(L, 0.0f, 0.0f, r, g, b, ColorSpace::sRGB);
        gamut_map_clip(r, g, b);
        return;
    }

    f32 hue_angle = std::atan2(lab_b, a);

    // If already in gamut, done
    if (is_in_gamut(r, g, b)) return;

    // Binary search: reduce chroma until in gamut
    f32 lo = 0.0f;
    f32 hi = chroma;
    for (i32 iter = 0; iter < 32; ++iter) {
        f32 mid = (lo + hi) * 0.5f;
        f32 test_a = mid * std::cos(hue_angle);
        f32 test_b = mid * std::sin(hue_angle);
        f32 tr, tg, tb;
        lab_to_rgb(L, test_a, test_b, tr, tg, tb, ColorSpace::sRGB);
        if (is_in_gamut(tr, tg, tb)) {
            lo = mid;
        } else {
            hi = mid;
        }
    }

    f32 final_chroma = lo;
    a = final_chroma * std::cos(hue_angle);
    lab_b = final_chroma * std::sin(hue_angle);
    lab_to_rgb(L, a, lab_b, r, g, b, ColorSpace::sRGB);
    gamut_map_clip(r, g, b); // final safety clamp
}

static void gamut_map_aces_reference(
    f32& r,
    f32& g,
    f32& b,
    const GamutMapParams& params,
    const algo::Mat3* to_acescg = nullptr,
    const algo::Mat3* from_acescg = nullptr) {
    if (is_in_gamut(r, g, b)) {
        return;
    }

    f32 aces_r = r;
    f32 aces_g = g;
    f32 aces_b = b;
    if (to_acescg) {
        mat3_apply(*to_acescg, r, g, b, aces_r, aces_g, aces_b);
    }

    const f32 peak = std::max({aces_r, aces_g, aces_b});
    if (!std::isfinite(peak) || peak <= 1.0e-6f) {
        gamut_map_clip(r, g, b);
        return;
    }

    const f32 inv_peak = 1.0f / peak;
    auto compress_channel = [&](f32 value) -> f32 {
        if (!std::isfinite(value)) {
            return 0.0f;
        }
        const f32 normalized = value * inv_peak;
        if (normalized >= 0.0f) {
            return value;
        }

        const f32 excursion = -normalized;
        const f32 compressed = compress_reference_excursion(excursion, params);
        return -compressed * peak;
    };

    aces_r = compress_channel(aces_r);
    aces_g = compress_channel(aces_g);
    aces_b = compress_channel(aces_b);

    if (from_acescg) {
        mat3_apply(*from_acescg, aces_r, aces_g, aces_b, r, g, b);
    } else {
        r = aces_r;
        g = aces_g;
        b = aces_b;
    }

    if (params.protect_neutrals) {
        fit_rgb_to_unit_cube_preserve_hue(r, g, b);
    } else {
        gamut_map_clip(r, g, b);
    }
}

// ============================================================
// Public API
// ============================================================

void gamut_map_rgb(f32& r, f32& g, f32& b, const GamutMapParams& params) {
    switch (params.method) {
        case GamutMapMethod::Clip:
            gamut_map_clip(r, g, b);
            break;
        case GamutMapMethod::Compress:
            gamut_map_compress(r, g, b, params);
            break;
        case GamutMapMethod::Perceptual:
            gamut_map_perceptual(r, g, b, params);
            break;
        case GamutMapMethod::AcesReferenceCompression: {
            if (params.input_color_space == ColorSpace::ACEScg) {
                gamut_map_aces_reference(r, g, b, params);
                break;
            }

            const algo::Mat3 to_acescg =
                compute_conversion_matrix(params.input_color_space, ColorSpace::ACEScg);
            const algo::Mat3 from_acescg =
                compute_conversion_matrix(ColorSpace::ACEScg, params.input_color_space);
            gamut_map_aces_reference(r, g, b, params, &to_acescg, &from_acescg);
            break;
        }
    }
}

void gamut_map_buffer(f32* data, i32 pixel_count, i32 channels, const GamutMapParams& params) {
    if (params.method == GamutMapMethod::AcesReferenceCompression) {
        const bool use_reference_space = params.input_color_space != ColorSpace::ACEScg;
        algo::Mat3 to_acescg;
        algo::Mat3 from_acescg;
        if (use_reference_space) {
            to_acescg = compute_conversion_matrix(params.input_color_space, ColorSpace::ACEScg);
            from_acescg = compute_conversion_matrix(ColorSpace::ACEScg, params.input_color_space);
        }

        for (i32 i = 0; i < pixel_count; ++i) {
            const i32 off = i * channels;
            gamut_map_aces_reference(
                data[off],
                data[off + 1],
                data[off + 2],
                params,
                use_reference_space ? &to_acescg : nullptr,
                use_reference_space ? &from_acescg : nullptr);
        }
        return;
    }

    for (i32 i = 0; i < pixel_count; ++i) {
        i32 off = i * channels;
        gamut_map_rgb(data[off], data[off + 1], data[off + 2], params);
    }
}

// ============================================================
// Gamut coverage
// ============================================================

f32 gamut_coverage(ColorSpace src, ColorSpace dst) {
    if (src == dst) return 1.0f;

    algo::Mat3 M = compute_conversion_matrix(src, dst);

    // Sample a grid of colors in the source gamut
    constexpr i32 steps = 16;
    i32 total = 0;
    i32 in_count = 0;

    for (i32 ri = 0; ri <= steps; ++ri) {
        for (i32 gi = 0; gi <= steps; ++gi) {
            for (i32 bi = 0; bi <= steps; ++bi) {
                f32 sr = static_cast<f32>(ri) / static_cast<f32>(steps);
                f32 sg = static_cast<f32>(gi) / static_cast<f32>(steps);
                f32 sb = static_cast<f32>(bi) / static_cast<f32>(steps);

                // Convert to destination
                f32 dr = M.at(0, 0) * sr + M.at(0, 1) * sg + M.at(0, 2) * sb;
                f32 dg = M.at(1, 0) * sr + M.at(1, 1) * sg + M.at(1, 2) * sb;
                f32 db = M.at(2, 0) * sr + M.at(2, 1) * sg + M.at(2, 2) * sb;

                if (is_in_gamut(dr, dg, db)) {
                    ++in_count;
                }
                ++total;
            }
        }
    }

    return (total > 0) ? static_cast<f32>(in_count) / static_cast<f32>(total) : 0.0f;
}

// ============================================================
// Gamut boundary
// ============================================================

GamutBoundary compute_gamut_boundary(ColorSpace cs, i32 num_points) {
    GamutBoundary boundary;
    boundary.points.reserve(static_cast<size_t>(num_points));

    const Primaries& p = get_primaries(cs);

    // Helper: convert xy chromaticity from RGB via XYZ
    auto rgb_to_xy = [&](f32 r, f32 g, f32 b) -> std::pair<f32, f32> {
        f32 X, Y, Z;
        rgb_to_xyz(r, g, b, X, Y, Z, cs);
        f32 sum = X + Y + Z;
        if (sum < 1e-10f) return {p.white.x, p.white.y};
        return {X / sum, Y / sum};
    };

    // Sample the edges of the RGB cube (boundary faces)
    // Walk along 6 edges of the gamut triangle in RGB space:
    // R->G, G->B, B->R at max and min intensity
    i32 edge_points = std::max(num_points / 6, 2);
    f32 step = 1.0f / static_cast<f32>(edge_points - 1);

    // Edge: R=1, G varies, B=0
    for (i32 i = 0; i < edge_points; ++i) {
        f32 t = static_cast<f32>(i) * step;
        boundary.points.push_back(rgb_to_xy(1.0f, t, 0.0f));
    }
    // Edge: R varies (1->0), G=1, B=0
    for (i32 i = 0; i < edge_points; ++i) {
        f32 t = static_cast<f32>(i) * step;
        boundary.points.push_back(rgb_to_xy(1.0f - t, 1.0f, 0.0f));
    }
    // Edge: R=0, G=1, B varies
    for (i32 i = 0; i < edge_points; ++i) {
        f32 t = static_cast<f32>(i) * step;
        boundary.points.push_back(rgb_to_xy(0.0f, 1.0f, t));
    }
    // Edge: R=0, G varies (1->0), B=1
    for (i32 i = 0; i < edge_points; ++i) {
        f32 t = static_cast<f32>(i) * step;
        boundary.points.push_back(rgb_to_xy(0.0f, 1.0f - t, 1.0f));
    }
    // Edge: R varies, G=0, B=1
    for (i32 i = 0; i < edge_points; ++i) {
        f32 t = static_cast<f32>(i) * step;
        boundary.points.push_back(rgb_to_xy(t, 0.0f, 1.0f));
    }
    // Edge: R=1, G=0, B varies (1->0)
    for (i32 i = 0; i < edge_points; ++i) {
        f32 t = static_cast<f32>(i) * step;
        boundary.points.push_back(rgb_to_xy(1.0f, 0.0f, 1.0f - t));
    }

    return boundary;
}

} // namespace hola::color
