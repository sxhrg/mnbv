#include "hola/ai/matting.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace hola::ai {

namespace {

inline f32 clampf(f32 v, f32 lo = 0.0f, f32 hi = 1.0f) {
    return v < lo ? lo : (v > hi ? hi : v);
}

struct FloatPixel { f32 r, g, b, a; };

std::vector<FloatPixel> to_float_pixels(const img::Image& image) {
    i32 w = image.width(), h = image.height();
    std::vector<FloatPixel> buf(w * h);
    for (i32 y = 0; y < h; ++y) {
        const u8* row = image.row(y);
        i32 bpp = image.format_info().bytes_per_pixel;
        for (i32 x = 0; x < w; ++x) {
            auto& p = buf[y * w + x];
            img::unpack_pixel(row + x * bpp, image.format(), p.r, p.g, p.b, p.a);
        }
    }
    return buf;
}

Result<std::shared_ptr<img::Image>> from_float_pixels(
    const std::vector<FloatPixel>& buf, i32 w, i32 h, PixelFormat fmt) {
    auto result = img::Image::create(w, h, fmt);
    if (!result.ok()) return result.error();
    auto img = result.value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        i32 bpp = img->format_info().bytes_per_pixel;
        for (i32 x = 0; x < w; ++x) {
            const auto& p = buf[y * w + x];
            img::pack_pixel(clampf(p.r), clampf(p.g), clampf(p.b), clampf(p.a),
                            fmt, row + x * bpp);
        }
    }
    return img;
}

// RGB to HSV conversion
struct HSV { f32 h, s, v; };

HSV rgb_to_hsv(f32 r, f32 g, f32 b) {
    f32 mx = std::max({r, g, b});
    f32 mn = std::min({r, g, b});
    f32 delta = mx - mn;

    HSV hsv;
    hsv.v = mx;
    hsv.s = (mx > 1e-6f) ? (delta / mx) : 0.0f;

    if (delta < 1e-6f) {
        hsv.h = 0.0f;
    } else if (mx == r) {
        hsv.h = 60.0f * std::fmod((g - b) / delta + 6.0f, 6.0f);
    } else if (mx == g) {
        hsv.h = 60.0f * ((b - r) / delta + 2.0f);
    } else {
        hsv.h = 60.0f * ((r - g) / delta + 4.0f);
    }
    return hsv;
}

// Hue distance (circular, 0-360 range)
f32 hue_distance(f32 h1, f32 h2) {
    f32 d = std::abs(h1 - h2);
    return std::min(d, 360.0f - d);
}

// Smoothstep for soft edges
f32 smoothstep(f32 edge0, f32 edge1, f32 x) {
    f32 t = clampf((x - edge0) / (edge1 - edge0 + 1e-10f));
    return t * t * (3.0f - 2.0f * t);
}

} // anonymous namespace

// ---- chroma_key ----
Result<std::shared_ptr<img::Image>> chroma_key(
    const img::Image& input,
    const ChromaKeyParams& params) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("chroma_key: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    f32 inner_range = params.hue_range * (1.0f - params.softness);
    f32 outer_range = params.hue_range;

    for (auto& p : pixels) {
        HSV hsv = rgb_to_hsv(p.r, p.g, p.b);
        f32 hue_dist = hue_distance(hsv.h, params.key_hue);

        // Alpha based on hue distance and saturation
        f32 alpha = 1.0f;
        if (hsv.s >= params.saturation_min) {
            if (hue_dist <= inner_range) {
                alpha = 0.0f;
            } else if (hue_dist <= outer_range) {
                alpha = smoothstep(inner_range, outer_range, hue_dist);
            }
            // Reduce alpha further for highly saturated key-colored pixels
            f32 sat_factor = clampf((hsv.s - params.saturation_min) /
                                    (1.0f - params.saturation_min + 1e-6f));
            alpha = 1.0f - (1.0f - alpha) * sat_factor;
        }

        // Spill suppression: reduce the key color component in foreground
        if (params.spill_suppress && alpha > 0.01f) {
            if (params.key_hue >= 90.0f && params.key_hue <= 150.0f) {
                // Green screen: suppress green
                f32 spill = p.g - std::max(p.r, p.b);
                if (spill > 0.0f) {
                    p.g -= spill * params.spill_amount * (1.0f - alpha + alpha * 0.3f);
                    p.g = std::max(p.g, 0.0f);
                }
            } else if (params.key_hue >= 210.0f && params.key_hue <= 270.0f) {
                // Blue screen: suppress blue
                f32 spill = p.b - std::max(p.r, p.g);
                if (spill > 0.0f) {
                    p.b -= spill * params.spill_amount * (1.0f - alpha + alpha * 0.3f);
                    p.b = std::max(p.b, 0.0f);
                }
            }
        }

        p.a = alpha;
    }

    return from_float_pixels(pixels, w, h, input.format());
}

// ---- luma_key ----
Result<std::shared_ptr<img::Image>> luma_key(
    const img::Image& input,
    f32 threshold,
    f32 softness,
    bool invert) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("luma_key: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    f32 lo = threshold - softness * 0.5f;
    f32 hi = threshold + softness * 0.5f;

    for (auto& p : pixels) {
        f32 lum = 0.2126f * p.r + 0.7152f * p.g + 0.0722f * p.b;
        f32 alpha = smoothstep(lo, hi, lum);
        if (invert) alpha = 1.0f - alpha;
        p.a = alpha;
    }

    return from_float_pixels(pixels, w, h, input.format());
}

// ---- difference_key ----
Result<std::shared_ptr<img::Image>> difference_key(
    const img::Image& input,
    const img::Image& clean_plate,
    f32 threshold,
    f32 softness) {

    if (input.width() != clean_plate.width() || input.height() != clean_plate.height())
        return Status::invalid_argument("difference_key: images must have same dimensions", "ai");
    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("difference_key: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto in_pixels = to_float_pixels(input);
    auto cp_pixels = to_float_pixels(clean_plate);

    f32 lo = threshold;
    f32 hi = threshold + softness;

    for (i32 i = 0; i < w * h; ++i) {
        auto& p = in_pixels[i];
        auto& c = cp_pixels[i];
        f32 diff = std::sqrt((p.r - c.r) * (p.r - c.r) +
                             (p.g - c.g) * (p.g - c.g) +
                             (p.b - c.b) * (p.b - c.b));
        // Pixels similar to clean plate get alpha=0 (background)
        // Pixels different from clean plate get alpha=1 (foreground)
        p.a = smoothstep(lo, hi, diff);
    }

    return from_float_pixels(in_pixels, w, h, input.format());
}

// ---- color_select ----
Result<std::shared_ptr<img::Image>> color_select(
    const img::Image& input,
    f32 sample_r, f32 sample_g, f32 sample_b,
    f32 tolerance,
    f32 softness) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("color_select: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    // Simple perceptual color distance (weighted Euclidean in RGB)
    // Weights approximate perceptual importance
    constexpr f32 wr = 0.3f, wg = 0.59f, wb = 0.11f;

    f32 lo = tolerance;
    f32 hi = tolerance + softness;

    for (auto& p : pixels) {
        f32 dr = (p.r - sample_r);
        f32 dg = (p.g - sample_g);
        f32 db = (p.b - sample_b);
        f32 dist = std::sqrt(wr * dr * dr + wg * dg * dg + wb * db * db);

        // Pixels close to sample color get alpha=1 (selected)
        // Pixels far from sample color get alpha=0
        p.a = 1.0f - smoothstep(lo, hi, dist);
    }

    return from_float_pixels(pixels, w, h, input.format());
}

// ---- refine_matte ----
Result<std::shared_ptr<img::Image>> refine_matte(
    const img::Image& input,
    i32 erode,
    f32 blur,
    f32 contrast) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("refine_matte: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    // Extract alpha channel
    std::vector<f32> alpha(w * h);
    for (i32 i = 0; i < w * h; ++i) alpha[i] = pixels[i].a;

    // Erode/dilate (morphological operations on alpha)
    if (erode != 0) {
        i32 radius = std::abs(erode);
        bool do_erode = (erode > 0);
        std::vector<f32> tmp(w * h);

        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                f32 val = do_erode ? 1.0f : 0.0f;
                for (i32 dy = -radius; dy <= radius; ++dy) {
                    i32 ny = y + dy;
                    if (ny < 0 || ny >= h) continue;
                    for (i32 dx = -radius; dx <= radius; ++dx) {
                        i32 nx = x + dx;
                        if (nx < 0 || nx >= w) continue;
                        // Circular structuring element
                        if (dx * dx + dy * dy > radius * radius) continue;
                        f32 a = alpha[ny * w + nx];
                        if (do_erode) val = std::min(val, a);
                        else          val = std::max(val, a);
                    }
                }
                tmp[y * w + x] = val;
            }
        }
        alpha = std::move(tmp);
    }

    // Gaussian blur on alpha
    if (blur > 0.0f) {
        i32 radius = static_cast<i32>(std::ceil(blur * 2.0f));
        if (radius < 1) radius = 1;
        f32 sigma = blur;
        f32 inv_2s2 = 1.0f / (2.0f * sigma * sigma);

        // Build 1D kernel
        std::vector<f32> kernel(2 * radius + 1);
        f32 ksum = 0.0f;
        for (i32 i = -radius; i <= radius; ++i) {
            kernel[i + radius] = std::exp(-static_cast<f32>(i * i) * inv_2s2);
            ksum += kernel[i + radius];
        }
        for (auto& k : kernel) k /= ksum;

        // Horizontal pass
        std::vector<f32> tmp(w * h);
        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                f32 sum = 0.0f;
                for (i32 dx = -radius; dx <= radius; ++dx) {
                    i32 nx = std::clamp(x + dx, 0, w - 1);
                    sum += alpha[y * w + nx] * kernel[dx + radius];
                }
                tmp[y * w + x] = sum;
            }
        }

        // Vertical pass
        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                f32 sum = 0.0f;
                for (i32 dy = -radius; dy <= radius; ++dy) {
                    i32 ny = std::clamp(y + dy, 0, h - 1);
                    sum += tmp[ny * w + x] * kernel[dy + radius];
                }
                alpha[y * w + x] = sum;
            }
        }
    }

    // Contrast adjustment on alpha (pivot at 0.5)
    if (std::abs(contrast - 1.0f) > 1e-6f) {
        for (auto& a : alpha) {
            a = clampf(0.5f + (a - 0.5f) * contrast);
        }
    }

    // Write alpha back
    for (i32 i = 0; i < w * h; ++i) pixels[i].a = alpha[i];

    return from_float_pixels(pixels, w, h, input.format());
}

} // namespace hola::ai
