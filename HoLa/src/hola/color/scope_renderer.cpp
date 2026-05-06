// hola/color/scope_renderer.cpp - Scope renderer implementation
#include "hola/color/scope_renderer.h"
#include "hola/colorscience/convert.h"
#include "hola/img/convert.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace hola {

namespace {

constexpr f32 kPi = 3.14159265358979323846f;

// Extract background RGBA from packed u32 (ABGR layout)
void unpack_bg(u32 bg, u8& r, u8& g, u8& b, u8& a) {
    r = static_cast<u8>((bg >>  0) & 0xFF);
    g = static_cast<u8>((bg >>  8) & 0xFF);
    b = static_cast<u8>((bg >> 16) & 0xFF);
    a = static_cast<u8>((bg >> 24) & 0xFF);
}

// Get f32 RGBA pixel data from an image (converts if needed)
struct F32Pixels {
    std::shared_ptr<img::Image> converted;
    const f32* data = nullptr;
    i32 width = 0;
    i32 height = 0;
    i32 pixel_count = 0;
};

Result<F32Pixels> get_f32_pixels(const img::Image& input) {
    F32Pixels out;
    if (input.format() == PixelFormat::RGBAF32) {
        out.data = reinterpret_cast<const f32*>(input.data());
    } else {
        auto conv = img::convert(input, PixelFormat::RGBAF32);
        if (!conv.ok()) return conv.error();
        out.converted = conv.value();
        out.data = reinterpret_cast<const f32*>(out.converted->data());
    }
    out.width = input.width();
    out.height = input.height();
    out.pixel_count = out.width * out.height;
    return out;
}

// Create an RGBA8 scope image filled with background color
Result<std::shared_ptr<img::Image>> create_scope_image(const ScopeSettings& s) {
    auto img_result = img::Image::create(s.width, s.height, PixelFormat::RGBA8);
    if (!img_result.ok()) return img_result.error();
    auto& image = img_result.value();

    u8 bg_r, bg_g, bg_b, bg_a;
    unpack_bg(s.background_color, bg_r, bg_g, bg_b, bg_a);

    u8* pixels = image->data();
    i32 total = s.width * s.height;
    for (i32 i = 0; i < total; ++i) {
        pixels[i * 4 + 0] = bg_r;
        pixels[i * 4 + 1] = bg_g;
        pixels[i * 4 + 2] = bg_b;
        pixels[i * 4 + 3] = bg_a;
    }
    return image;
}

// Additive blend a pixel onto the scope image
void add_pixel(u8* pixels, i32 w, i32 h, i32 x, i32 y, u8 r, u8 g, u8 b, u8 intensity) {
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    i32 idx = (y * w + x) * 4;
    pixels[idx + 0] = static_cast<u8>(std::min(255, pixels[idx + 0] + r));
    pixels[idx + 1] = static_cast<u8>(std::min(255, pixels[idx + 1] + g));
    pixels[idx + 2] = static_cast<u8>(std::min(255, pixels[idx + 2] + b));
    pixels[idx + 3] = static_cast<u8>(std::min(255, pixels[idx + 3] + intensity));
}

void set_pixel(u8* pixels, i32 w, i32 h, i32 x, i32 y, u8 r, u8 g, u8 b, u8 a = 255) {
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    i32 idx = (y * w + x) * 4;
    pixels[idx + 0] = r;
    pixels[idx + 1] = g;
    pixels[idx + 2] = b;
    pixels[idx + 3] = a;
}

f32 clamp01(f32 v) { return std::max(0.0f, std::min(1.0f, v)); }

} // namespace

// ============================================================================
// Waveform
// ============================================================================

Result<std::shared_ptr<img::Image>> render_waveform(
    const img::Image& input, const ScopeSettings& settings)
{
    auto px_result = get_f32_pixels(input);
    if (!px_result.ok()) return px_result.error();
    const auto& px = px_result.value();

    auto img_result = create_scope_image(settings);
    if (!img_result.ok()) return img_result.error();
    auto& scope = img_result.value();
    u8* out = scope->data();

    const i32 sw = settings.width;
    const i32 sh = settings.height;
    const i32 row_stride = std::max(1, px.height / std::max(1, sh));
    const u8 intensity = static_cast<u8>(std::clamp(settings.brightness * 8.0f, 1.0f, 255.0f));

    for (i32 col = 0; col < sw; ++col) {
        i32 src_x = std::min(px.width - 1, col * px.width / std::max(1, sw));
        for (i32 row = 0; row < px.height; row += row_stride) {
            i64 offset = (static_cast<i64>(row) * px.width + src_x) * 4;
            f32 r = px.data[offset + 0];
            f32 g = px.data[offset + 1];
            f32 b = px.data[offset + 2];
            f32 luma = color::luminance_709(r, g, b);
            i32 y = sh - 1 - static_cast<i32>(clamp01(luma) * (sh - 1));
            add_pixel(out, sw, sh, col, y, intensity, intensity, intensity, intensity);
        }
    }

    return scope;
}

// ============================================================================
// Vectorscope
// ============================================================================

Result<std::shared_ptr<img::Image>> render_vectorscope(
    const img::Image& input, const ScopeSettings& settings)
{
    auto px_result = get_f32_pixels(input);
    if (!px_result.ok()) return px_result.error();
    const auto& px = px_result.value();

    // Force square output
    ScopeSettings sq = settings;
    sq.height = sq.width;

    auto img_result = create_scope_image(sq);
    if (!img_result.ok()) return img_result.error();
    auto& scope = img_result.value();
    u8* out = scope->data();

    const i32 size = sq.width;
    const i32 cx = size / 2;
    const i32 cy = size / 2;
    const f32 radius = size * 0.45f;
    const u8 intensity = static_cast<u8>(std::clamp(settings.brightness * 6.0f, 1.0f, 255.0f));

    // Subsample for performance
    i32 stride = std::max<i32>(1, px.pixel_count / std::max(1, size * size));

    for (i32 i = 0; i < px.pixel_count; i += stride) {
        f32 r = px.data[i * 4 + 0];
        f32 g = px.data[i * 4 + 1];
        f32 b = px.data[i * 4 + 2];

        // BT.709 YCbCr
        f32 y_val, cb, cr;
        color::rgb_to_ycbcr_709(r, g, b, y_val, cb, cr);

        // cb, cr are centered around 0.5 in the colorscience lib; remap to [-0.5, 0.5]
        f32 cb_centered = cb - 0.5f;
        f32 cr_centered = cr - 0.5f;

        i32 plot_x = cx + static_cast<i32>(cb_centered * radius * 2.0f);
        i32 plot_y = cy - static_cast<i32>(cr_centered * radius * 2.0f);
        add_pixel(out, size, size, plot_x, plot_y, 4, 4, 4, intensity);
    }

    // Draw graticule circle
    for (i32 deg = 0; deg < 360; ++deg) {
        f32 rad = deg * kPi / 180.0f;
        i32 gx = cx + static_cast<i32>(radius * std::cos(rad));
        i32 gy = cy - static_cast<i32>(radius * std::sin(rad));
        set_pixel(out, size, size, gx, gy, 40, 40, 40);
    }

    // Draw crosshair
    for (i32 d = -static_cast<i32>(radius); d <= static_cast<i32>(radius); d += 3) {
        set_pixel(out, size, size, cx + d, cy, 30, 30, 30);
        set_pixel(out, size, size, cx, cy + d, 30, 30, 30);
    }

    // Draw skin tone line (~123 degrees)
    constexpr f32 skin_angle = 123.0f * kPi / 180.0f;
    for (f32 t = 0.0f; t < radius; t += 1.0f) {
        i32 sx = cx + static_cast<i32>(t * std::cos(skin_angle));
        i32 sy = cy - static_cast<i32>(t * std::sin(skin_angle));
        set_pixel(out, size, size, sx, sy, 80, 60, 40);
    }

    // Draw color target markers (RGBCMY at 75% bars positions)
    struct Target { f32 cb; f32 cr; u8 r; u8 g; u8 b; };
    const Target targets[] = {
        { 0.5f, -0.081f, 255, 0, 0},     // Red
        {-0.331f, -0.419f, 0, 255, 0},   // Green
        { 0.5f,  0.5f, 0, 0, 255},       // Blue
        {-0.169f, 0.081f, 0, 255, 255},   // Cyan
        { 0.331f, 0.419f, 255, 0, 255},   // Magenta
        {-0.5f,  0.5f, 255, 255, 0},     // Yellow
    };
    for (const auto& tgt : targets) {
        i32 tx = cx + static_cast<i32>(tgt.cb * radius * 2.0f);
        i32 ty = cy - static_cast<i32>(tgt.cr * radius * 2.0f);
        for (i32 dx = -2; dx <= 2; ++dx)
            for (i32 dy = -2; dy <= 2; ++dy)
                if (std::abs(dx) == 2 || std::abs(dy) == 2)
                    set_pixel(out, size, size, tx + dx, ty + dy, tgt.r, tgt.g, tgt.b);
    }

    return scope;
}

// ============================================================================
// Histogram
// ============================================================================

Result<std::shared_ptr<img::Image>> render_histogram(
    const img::Image& input, const ScopeSettings& settings)
{
    auto px_result = get_f32_pixels(input);
    if (!px_result.ok()) return px_result.error();
    const auto& px = px_result.value();

    auto img_result = create_scope_image(settings);
    if (!img_result.ok()) return img_result.error();
    auto& scope = img_result.value();
    u8* out = scope->data();

    const i32 sw = settings.width;
    const i32 sh = settings.height;

    // Compute histograms (256 bins per channel)
    std::vector<i32> hist_r(256, 0), hist_g(256, 0), hist_b(256, 0);

    for (i32 i = 0; i < px.pixel_count; ++i) {
        f32 r = clamp01(px.data[i * 4 + 0]);
        f32 g = clamp01(px.data[i * 4 + 1]);
        f32 b = clamp01(px.data[i * 4 + 2]);
        ++hist_r[static_cast<i32>(r * 255.0f)];
        ++hist_g[static_cast<i32>(g * 255.0f)];
        ++hist_b[static_cast<i32>(b * 255.0f)];
    }

    // Find max count for normalization
    i32 max_count = 1;
    for (i32 i = 0; i < 256; ++i) {
        max_count = std::max(max_count, std::max({hist_r[i], hist_g[i], hist_b[i]}));
    }

    // Render each channel as overlapping colored bars
    auto draw_hist = [&](const std::vector<i32>& hist, u8 cr, u8 cg, u8 cb) {
        for (i32 x = 0; x < sw; ++x) {
            i32 bin = x * 256 / std::max(1, sw);
            bin = std::clamp(bin, 0, 255);
            f32 value = static_cast<f32>(hist[bin]) / static_cast<f32>(max_count);
            i32 bar_h = static_cast<i32>(value * (sh - 1));
            for (i32 y = sh - 1; y >= sh - 1 - bar_h; --y) {
                add_pixel(out, sw, sh, x, y, cr / 4, cg / 4, cb / 4, 0);
            }
        }
    };

    draw_hist(hist_r, 255, 0, 0);
    draw_hist(hist_g, 0, 255, 0);
    draw_hist(hist_b, 0, 0, 255);

    return scope;
}

// ============================================================================
// Parade (R, G, B side by side waveforms)
// ============================================================================

Result<std::shared_ptr<img::Image>> render_parade(
    const img::Image& input, const ScopeSettings& settings)
{
    auto px_result = get_f32_pixels(input);
    if (!px_result.ok()) return px_result.error();
    const auto& px = px_result.value();

    auto img_result = create_scope_image(settings);
    if (!img_result.ok()) return img_result.error();
    auto& scope = img_result.value();
    u8* out = scope->data();

    const i32 sw = settings.width;
    const i32 sh = settings.height;
    const i32 panel_w = std::max(1, sw / 3);
    const i32 row_stride = std::max(1, px.height / std::max(1, sh));
    const u8 intensity = static_cast<u8>(std::clamp(settings.brightness * 6.0f, 1.0f, 255.0f));

    for (i32 col = 0; col < panel_w; ++col) {
        i32 src_x = std::min(px.width - 1, col * px.width / std::max(1, panel_w));
        for (i32 row = 0; row < px.height; row += row_stride) {
            i64 offset = (static_cast<i64>(row) * px.width + src_x) * 4;
            f32 r = px.data[offset + 0];
            f32 g = px.data[offset + 1];
            f32 b = px.data[offset + 2];

            i32 y_r = sh - 1 - static_cast<i32>(clamp01(r) * (sh - 1));
            i32 y_g = sh - 1 - static_cast<i32>(clamp01(g) * (sh - 1));
            i32 y_b = sh - 1 - static_cast<i32>(clamp01(b) * (sh - 1));

            add_pixel(out, sw, sh, col, y_r, intensity, 0, 0, intensity);
            add_pixel(out, sw, sh, panel_w + col, y_g, 0, intensity, 0, intensity);
            add_pixel(out, sw, sh, panel_w * 2 + col, y_b, 0, 0, intensity, intensity);
        }
    }

    return scope;
}

} // namespace hola
