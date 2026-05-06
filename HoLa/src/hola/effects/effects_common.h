// hola/effects/effects_common.h
#pragma once

#include "hola/algo/interpolation.h"
#include "hola/core/buffer.h"
#include "hola/core/types.h"
#include "../node/node.h"

// [INTEGRATION] New algorithm library headers for future delegation
#include "hola/colorscience/convert.h"   // rgb_to_hsl, hsl_to_rgb, rgb_to_ycbcr, luminance, etc.
#include "hola/img/filter.h"             // gaussian_blur, box_blur, Kernel::gaussian
#include "hola/img/sampling.h"           // bilinear/bicubic sampling

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace hola {

struct GenerateJobData {
    std::function<void(f32* rgba_data, i32 width, i32 height)> process_fn;
    BufferPtr input_buffer;
};

namespace fx {

inline f32 clampf(f32 v, f32 lo, f32 hi) {
    return algo::clampf(v, lo, hi);
}

inline f32 lerpf(f32 a, f32 b, f32 t) {
    return algo::lerpf(a, b, t);
}

inline f32 smoothstep(f32 edge0, f32 edge1, f32 x) {
    return algo::smoothstep(edge0, edge1, x);
}

inline f32 sign(f32 x) {
    return x > 0.0f ? 1.0f : (x < 0.0f ? -1.0f : 0.0f);
}

inline void for_each_pixel(
    f32* data,
    i32 width,
    i32 height,
    const std::function<void(f32& r, f32& g, f32& b, f32& a)>& fn) {
    i64 count = static_cast<i64>(width) * height;
    for (i64 i = 0; i < count; ++i) {
        fn(data[i * 4], data[i * 4 + 1], data[i * 4 + 2], data[i * 4 + 3]);
    }
}

inline void for_each_pixel_xy(
    f32* data,
    i32 width,
    i32 height,
    const std::function<void(i32 x, i32 y, f32& r, f32& g, f32& b, f32& a)>& fn) {
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            i64 idx = (static_cast<i64>(y) * width + x) * 4;
            fn(x, y, data[idx], data[idx + 1], data[idx + 2], data[idx + 3]);
        }
    }
}

// Legacy compatibility wrappers around hola::img sampling helpers.
void sample_bilinear(const f32* src, i32 w, i32 h, f32 x, f32 y, f32* out_rgba);
void sample_bicubic(const f32* src, i32 w, i32 h, f32 x, f32 y, f32* out_rgba);

inline void sample_nearest(const f32* src, i32 w, i32 h, f32 x, f32 y, f32* out_rgba) {
    i32 ix = static_cast<i32>(clampf(static_cast<f32>(static_cast<i32>(x + 0.5f)), 0.0f, static_cast<f32>(w - 1)));
    i32 iy = static_cast<i32>(clampf(static_cast<f32>(static_cast<i32>(y + 0.5f)), 0.0f, static_cast<f32>(h - 1)));
    i64 idx = (static_cast<i64>(iy) * w + ix) * 4;
    out_rgba[0] = src[idx];
    out_rgba[1] = src[idx + 1];
    out_rgba[2] = src[idx + 2];
    out_rgba[3] = src[idx + 3];
}

// Legacy compatibility wrappers around hola::color HSL conversion.
void rgb_to_hsl(f32 r, f32 g, f32 b, f32& h, f32& s, f32& l);
void hsl_to_rgb(f32 h, f32 s, f32 l, f32& r, f32& g, f32& b);

inline void rgb_to_ycbcr(f32 r, f32 g, f32 b, f32& y, f32& cb, f32& cr) {
    color::rgb_to_ycbcr_709(r, g, b, y, cb, cr);
}

inline void ycbcr_to_rgb(f32 y, f32 cb, f32 cr, f32& r, f32& g, f32& b) {
    color::ycbcr_709_to_rgb(y, cb, cr, r, g, b);
}

inline f32 luminance(f32 r, f32 g, f32 b) {
    return color::luminance_709(r, g, b);
}

inline void mat3_apply(const f32 m[9], f32& r, f32& g, f32& b) {
    f32 nr = m[0] * r + m[1] * g + m[2] * b;
    f32 ng = m[3] * r + m[4] * g + m[5] * b;
    f32 nb = m[6] * r + m[7] * g + m[8] * b;
    r = nr;
    g = ng;
    b = nb;
}

// TODO [INTEGRATION]: build_gaussian_kernel should delegate to hola::img::Kernel::gaussian()
// from hola/img/filter.h instead of its own implementation.
void build_gaussian_kernel(f32 sigma, std::vector<f32>& kernel);
// TODO [INTEGRATION]: gaussian_blur_separable should delegate to hola::img::gaussian_blur()
// from hola/img/filter.h instead of its own implementation.
void gaussian_blur_separable(
    const f32* src,
    f32* dst,
    i32 w,
    i32 h,
    f32 sigma,
    f32* temp_buffer = nullptr);

f32 perlin_noise_2d(f32 x, f32 y);
f32 perlin_fbm_2d(f32 x, f32 y, i32 octaves = 6, f32 lacunarity = 2.0f, f32 persistence = 0.5f);

struct CubicSpline {
    struct Segment {
        f32 a = 0.0f;
        f32 b = 0.0f;
        f32 c = 0.0f;
        f32 d = 0.0f;
        f32 x0 = 0.0f;
    };

    // Legacy compatibility shadow; evaluation delegates to hola::algo.
    std::vector<Segment> segments;
    f32 x_min = 0.0f;
    f32 x_max = 1.0f;

    void build(const std::vector<f32>& xs, const std::vector<f32>& ys);
    f32 evaluate(f32 x) const;
    void build_lut(std::vector<f32>& lut, i32 size = 1024) const;

private:
    algo::NaturalCubicSpline spline_;
};

struct BiquadCoeffs {
    f64 b0;
    f64 b1;
    f64 b2;
    f64 a0;
    f64 a1;
    f64 a2;
};

enum class BiquadType : i32 {
    LowPass,
    HighPass,
    BandPass,
    Notch,
    Peaking,
    LowShelf,
    HighShelf,
};

BiquadCoeffs biquad_calc(BiquadType type, f64 sample_rate, f64 freq, f64 q, f64 gain_db = 0.0);

struct BiquadState {
    f64 x1 = 0.0;
    f64 x2 = 0.0;
    f64 y1 = 0.0;
    f64 y2 = 0.0;

    void reset() {
        x1 = x2 = y1 = y2 = 0.0;
    }

    f64 process(const BiquadCoeffs& c, f64 input) {
        f64 output = (c.b0 * input + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2) / c.a0;
        x2 = x1;
        x1 = input;
        y2 = y1;
        y1 = output;
        return output;
    }
};

} // namespace fx

} // namespace hola
