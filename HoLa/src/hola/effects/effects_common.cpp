// hola/effects/effects_common.cpp
#include "hola/effects/effects_common.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace hola {
namespace fx {

namespace {

constexpr i32 kRgbaChannels = 4;

inline void clear_rgba(f32* out_rgba) {
    if (out_rgba == nullptr) {
        return;
    }
    out_rgba[0] = 0.0f;
    out_rgba[1] = 0.0f;
    out_rgba[2] = 0.0f;
    out_rgba[3] = 0.0f;
}

static const i32 kPermTable[512] = {
    151, 160, 137, 91, 90, 15, 131, 13, 201, 95, 96, 53, 194, 233, 7, 225,
    140, 36, 103, 30, 69, 142, 8, 99, 37, 240, 21, 10, 23, 190, 6, 148,
    247, 120, 234, 75, 0, 26, 197, 62, 94, 252, 219, 203, 117, 35, 11, 32,
    57, 177, 33, 88, 237, 149, 56, 87, 174, 20, 125, 136, 171, 168, 68, 175,
    74, 165, 71, 134, 139, 48, 27, 166, 77, 146, 158, 231, 83, 111, 229, 122,
    60, 211, 133, 230, 220, 105, 92, 41, 55, 46, 245, 40, 244, 102, 143, 54,
    65, 25, 63, 161, 1, 216, 80, 73, 209, 76, 132, 187, 208, 89, 18, 169,
    200, 196, 135, 130, 116, 188, 159, 86, 164, 100, 109, 198, 173, 186, 3, 64,
    52, 217, 226, 250, 124, 123, 5, 202, 38, 147, 118, 126, 255, 82, 85, 212,
    207, 206, 59, 227, 47, 16, 58, 17, 182, 189, 28, 42, 223, 183, 170, 213,
    119, 248, 152, 2, 44, 154, 163, 70, 221, 153, 101, 155, 167, 43, 172, 9,
    129, 22, 39, 253, 19, 98, 108, 110, 79, 113, 224, 232, 178, 185, 112, 104,
    218, 246, 97, 228, 251, 34, 242, 193, 238, 210, 144, 12, 191, 179, 162, 241,
    81, 51, 145, 235, 249, 14, 239, 107, 49, 192, 214, 31, 181, 199, 106, 157,
    184, 84, 204, 176, 115, 121, 50, 45, 127, 4, 150, 254, 138, 236, 205, 93,
    222, 114, 67, 29, 24, 72, 243, 141, 128, 195, 78, 66, 215, 61, 156, 180,
    151, 160, 137, 91, 90, 15, 131, 13, 201, 95, 96, 53, 194, 233, 7, 225,
    140, 36, 103, 30, 69, 142, 8, 99, 37, 240, 21, 10, 23, 190, 6, 148,
    247, 120, 234, 75, 0, 26, 197, 62, 94, 252, 219, 203, 117, 35, 11, 32,
    57, 177, 33, 88, 237, 149, 56, 87, 174, 20, 125, 136, 171, 168, 68, 175,
    74, 165, 71, 134, 139, 48, 27, 166, 77, 146, 158, 231, 83, 111, 229, 122,
    60, 211, 133, 230, 220, 105, 92, 41, 55, 46, 245, 40, 244, 102, 143, 54,
    65, 25, 63, 161, 1, 216, 80, 73, 209, 76, 132, 187, 208, 89, 18, 169,
    200, 196, 135, 130, 116, 188, 159, 86, 164, 100, 109, 198, 173, 186, 3, 64,
    52, 217, 226, 250, 124, 123, 5, 202, 38, 147, 118, 126, 255, 82, 85, 212,
    207, 206, 59, 227, 47, 16, 58, 17, 182, 189, 28, 42, 223, 183, 170, 213,
    119, 248, 152, 2, 44, 154, 163, 70, 221, 153, 101, 155, 167, 43, 172, 9,
    129, 22, 39, 253, 19, 98, 108, 110, 79, 113, 224, 232, 178, 185, 112, 104,
    218, 246, 97, 228, 251, 34, 242, 193, 238, 210, 144, 12, 191, 179, 162, 241,
    81, 51, 145, 235, 249, 14, 239, 107, 49, 192, 214, 31, 181, 199, 106, 157,
    184, 84, 204, 176, 115, 121, 50, 45, 127, 4, 150, 254, 138, 236, 205, 93,
    222, 114, 67, 29, 24, 72, 243, 141, 128, 195, 78, 66, 215, 61, 156, 180,
};

f32 fade(f32 t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

f32 grad2(i32 hash, f32 x, f32 y) {
    switch (hash & 3) {
    case 0:
        return x + y;
    case 1:
        return -x + y;
    case 2:
        return x - y;
    case 3:
        return -x - y;
    default:
        return 0.0f;
    }
}

} // namespace

void sample_bilinear(const f32* src, i32 w, i32 h, f32 x, f32 y, f32* out_rgba) {
    if (src == nullptr || out_rgba == nullptr || w <= 0 || h <= 0) {
        clear_rgba(out_rgba);
        return;
    }
    img::sample_bilinear(src, w, h, x, y, out_rgba, img::SampleBorderMode::Clamp);
}

void sample_bicubic(const f32* src, i32 w, i32 h, f32 x, f32 y, f32* out_rgba) {
    if (src == nullptr || out_rgba == nullptr || w <= 0 || h <= 0) {
        clear_rgba(out_rgba);
        return;
    }
    img::sample_bicubic(src, w, h, x, y, out_rgba, img::SampleBorderMode::Clamp);
}

void rgb_to_hsl(f32 r, f32 g, f32 b, f32& h, f32& s, f32& l) {
    f32 hue_degrees = 0.0f;
    color::rgb_to_hsl(r, g, b, hue_degrees, s, l);
    h = std::fmod(hue_degrees, 360.0f) / 360.0f;
    if (h < 0.0f) {
        h += 1.0f;
    }
}

void hsl_to_rgb(f32 h, f32 s, f32 l, f32& r, f32& g, f32& b) {
    f32 wrapped_hue = std::fmod(h, 1.0f);
    if (wrapped_hue < 0.0f) {
        wrapped_hue += 1.0f;
    }
    color::hsl_to_rgb(wrapped_hue * 360.0f, s, l, r, g, b);
}

void build_gaussian_kernel(f32 sigma, std::vector<f32>& kernel) {
    kernel = img::gaussian_kernel_1d(sigma);
}

void gaussian_blur_separable(
    const f32* src,
    f32* dst,
    i32 w,
    i32 h,
    f32 sigma,
    f32* temp_buffer) {
    if (src == nullptr || dst == nullptr || w <= 0 || h <= 0) {
        return;
    }
    (void)temp_buffer;

    if (sigma < 0.1f) {
        std::memcpy(dst, src, static_cast<size_t>(w) * h * kRgbaChannels * sizeof(f32));
        return;
    }

    auto image_result = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!image_result.ok()) {
        return;
    }
    auto image = image_result.value();
    std::memcpy(image->data(), src, static_cast<size_t>(w) * h * kRgbaChannels * sizeof(f32));

    auto blurred = img::gaussian_blur(*image, sigma, sigma);
    if (!blurred.ok()) {
        return;
    }

    std::memcpy(dst,
                blurred.value()->data(),
                static_cast<size_t>(w) * h * kRgbaChannels * sizeof(f32));
}

f32 perlin_noise_2d(f32 x, f32 y) {
    const i32 xi = static_cast<i32>(std::floor(x)) & 255;
    const i32 yi = static_cast<i32>(std::floor(y)) & 255;
    const f32 xf = x - std::floor(x);
    const f32 yf = y - std::floor(y);

    const f32 u = fade(xf);
    const f32 v = fade(yf);

    const i32 aa = kPermTable[kPermTable[xi] + yi];
    const i32 ab = kPermTable[kPermTable[xi] + yi + 1];
    const i32 ba = kPermTable[kPermTable[xi + 1] + yi];
    const i32 bb = kPermTable[kPermTable[xi + 1] + yi + 1];

    const f32 x1 = lerpf(grad2(aa, xf, yf), grad2(ba, xf - 1.0f, yf), u);
    const f32 x2 = lerpf(grad2(ab, xf, yf - 1.0f), grad2(bb, xf - 1.0f, yf - 1.0f), u);
    return lerpf(x1, x2, v);
}

f32 perlin_fbm_2d(f32 x, f32 y, i32 octaves, f32 lacunarity, f32 persistence) {
    f32 total = 0.0f;
    f32 amplitude = 1.0f;
    f32 frequency = 1.0f;
    f32 max_value = 0.0f;

    for (i32 i = 0; i < octaves; ++i) {
        total += perlin_noise_2d(x * frequency, y * frequency) * amplitude;
        max_value += amplitude;
        amplitude *= persistence;
        frequency *= lacunarity;
    }

    return (max_value > 0.0f) ? total / max_value : 0.0f;
}

void CubicSpline::build(const std::vector<f32>& xs, const std::vector<f32>& ys) {
    segments.clear();
    x_min = 0.0f;
    x_max = 1.0f;

    if (!xs.empty()) {
        x_min = xs.front();
        x_max = xs.back();
    }

    spline_.build(xs, ys);
}

f32 CubicSpline::evaluate(f32 x) const {
    return spline_.evaluate(x);
}

void CubicSpline::build_lut(std::vector<f32>& lut, i32 size) const {
    spline_.build_lut(lut, size);
}

BiquadCoeffs biquad_calc(BiquadType type, f64 sample_rate, f64 freq, f64 q, f64 gain_db) {
    BiquadCoeffs coeffs{};
    constexpr f64 kPi = 3.14159265358979323846;

    const f64 a = std::pow(10.0, gain_db / 40.0);
    const f64 w0 = 2.0 * kPi * freq / sample_rate;
    const f64 cos_w0 = std::cos(w0);
    const f64 sin_w0 = std::sin(w0);
    const f64 alpha = sin_w0 / (2.0 * q);

    switch (type) {
    case BiquadType::LowPass:
        coeffs.b0 = (1.0 - cos_w0) / 2.0;
        coeffs.b1 = 1.0 - cos_w0;
        coeffs.b2 = (1.0 - cos_w0) / 2.0;
        coeffs.a0 = 1.0 + alpha;
        coeffs.a1 = -2.0 * cos_w0;
        coeffs.a2 = 1.0 - alpha;
        break;

    case BiquadType::HighPass:
        coeffs.b0 = (1.0 + cos_w0) / 2.0;
        coeffs.b1 = -(1.0 + cos_w0);
        coeffs.b2 = (1.0 + cos_w0) / 2.0;
        coeffs.a0 = 1.0 + alpha;
        coeffs.a1 = -2.0 * cos_w0;
        coeffs.a2 = 1.0 - alpha;
        break;

    case BiquadType::BandPass:
        coeffs.b0 = alpha;
        coeffs.b1 = 0.0;
        coeffs.b2 = -alpha;
        coeffs.a0 = 1.0 + alpha;
        coeffs.a1 = -2.0 * cos_w0;
        coeffs.a2 = 1.0 - alpha;
        break;

    case BiquadType::Notch:
        coeffs.b0 = 1.0;
        coeffs.b1 = -2.0 * cos_w0;
        coeffs.b2 = 1.0;
        coeffs.a0 = 1.0 + alpha;
        coeffs.a1 = -2.0 * cos_w0;
        coeffs.a2 = 1.0 - alpha;
        break;

    case BiquadType::Peaking:
        coeffs.b0 = 1.0 + alpha * a;
        coeffs.b1 = -2.0 * cos_w0;
        coeffs.b2 = 1.0 - alpha * a;
        coeffs.a0 = 1.0 + alpha / a;
        coeffs.a1 = -2.0 * cos_w0;
        coeffs.a2 = 1.0 - alpha / a;
        break;

    case BiquadType::LowShelf: {
        const f64 sqrt_a = std::sqrt(a);
        coeffs.b0 = a * ((a + 1.0) - (a - 1.0) * cos_w0 + 2.0 * sqrt_a * alpha);
        coeffs.b1 = 2.0 * a * ((a - 1.0) - (a + 1.0) * cos_w0);
        coeffs.b2 = a * ((a + 1.0) - (a - 1.0) * cos_w0 - 2.0 * sqrt_a * alpha);
        coeffs.a0 = (a + 1.0) + (a - 1.0) * cos_w0 + 2.0 * sqrt_a * alpha;
        coeffs.a1 = -2.0 * ((a - 1.0) + (a + 1.0) * cos_w0);
        coeffs.a2 = (a + 1.0) + (a - 1.0) * cos_w0 - 2.0 * sqrt_a * alpha;
        break;
    }

    case BiquadType::HighShelf: {
        const f64 sqrt_a = std::sqrt(a);
        coeffs.b0 = a * ((a + 1.0) + (a - 1.0) * cos_w0 + 2.0 * sqrt_a * alpha);
        coeffs.b1 = -2.0 * a * ((a - 1.0) + (a + 1.0) * cos_w0);
        coeffs.b2 = a * ((a + 1.0) + (a - 1.0) * cos_w0 - 2.0 * sqrt_a * alpha);
        coeffs.a0 = (a + 1.0) - (a - 1.0) * cos_w0 + 2.0 * sqrt_a * alpha;
        coeffs.a1 = 2.0 * ((a - 1.0) - (a + 1.0) * cos_w0);
        coeffs.a2 = (a + 1.0) - (a - 1.0) * cos_w0 - 2.0 * sqrt_a * alpha;
        break;
    }
    }

    return coeffs;
}

} // namespace fx
} // namespace hola
