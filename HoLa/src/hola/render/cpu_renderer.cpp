// hola/render/cpu_renderer.cpp - CPU fallback render processor
#include "hola/render/cpu_renderer.h"
#include "hola/img/blend.h"
#include "hola/img/pixel.h"
#include "hola/colorscience/convert.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace hola {

// ---- Built-in 5x7 bitmap font glyphs (ASCII 32-127) ----
namespace {

// Each glyph is 5 columns x 7 rows, stored as 7 bytes (one per row, 5 LSBs used)
// clang-format off
const u8 kFontGlyphs[][7] = {
    // ' ' (32)
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    // '!' (33)
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04},
    // '"' (34)
    {0x0A,0x0A,0x00,0x00,0x00,0x00,0x00},
    // '#' (35)
    {0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x00},
    // '$' (36)
    {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04},
    // '%' (37)
    {0x19,0x19,0x02,0x04,0x08,0x13,0x13},
    // '&' (38)
    {0x08,0x14,0x14,0x08,0x15,0x12,0x0D},
    // '\'' (39)
    {0x04,0x04,0x00,0x00,0x00,0x00,0x00},
    // '(' (40)
    {0x02,0x04,0x08,0x08,0x08,0x04,0x02},
    // ')' (41)
    {0x08,0x04,0x02,0x02,0x02,0x04,0x08},
    // '*' (42)
    {0x00,0x04,0x15,0x0E,0x15,0x04,0x00},
    // '+' (43)
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00},
    // ',' (44)
    {0x00,0x00,0x00,0x00,0x00,0x04,0x08},
    // '-' (45)
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00},
    // '.' (46)
    {0x00,0x00,0x00,0x00,0x00,0x00,0x04},
    // '/' (47)
    {0x01,0x01,0x02,0x04,0x08,0x10,0x10},
    // '0' (48)
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},
    // '1' (49)
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    // '2' (50)
    {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F},
    // '3' (51)
    {0x0E,0x11,0x01,0x06,0x01,0x11,0x0E},
    // '4' (52)
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},
    // '5' (53)
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    // '6' (54)
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},
    // '7' (55)
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
    // '8' (56)
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
    // '9' (57)
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    // ':' (58)
    {0x00,0x00,0x04,0x00,0x00,0x04,0x00},
    // ';' (59)
    {0x00,0x00,0x04,0x00,0x00,0x04,0x08},
    // '<' (60)
    {0x02,0x04,0x08,0x10,0x08,0x04,0x02},
    // '=' (61)
    {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00},
    // '>' (62)
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08},
    // '?' (63)
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04},
    // '@' (64)
    {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E},
    // 'A' (65)
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},
    // 'B' (66)
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E},
    // 'C' (67)
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},
    // 'D' (68)
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},
    // 'E' (69)
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},
    // 'F' (70)
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10},
    // 'G' (71)
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0E},
    // 'H' (72)
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
    // 'I' (73)
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},
    // 'J' (74)
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C},
    // 'K' (75)
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11},
    // 'L' (76)
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
    // 'M' (77)
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11},
    // 'N' (78)
    {0x11,0x19,0x15,0x13,0x11,0x11,0x11},
    // 'O' (79)
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},
    // 'P' (80)
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},
    // 'Q' (81)
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D},
    // 'R' (82)
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},
    // 'S' (83)
    {0x0E,0x11,0x10,0x0E,0x01,0x11,0x0E},
    // 'T' (84)
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},
    // 'U' (85)
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E},
    // 'V' (86)
    {0x11,0x11,0x11,0x11,0x0A,0x0A,0x04},
    // 'W' (87)
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11},
    // 'X' (88)
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
    // 'Y' (89)
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04},
    // 'Z' (90)
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
};
// clang-format on

constexpr i32 kGlyphW = 5;
constexpr i32 kGlyphH = 7;

const u8* get_glyph(char c) {
    if (c >= '0' && c <= '9') return kFontGlyphs[c - '0' + 16]; // '0' is index 16
    if (c >= 'A' && c <= 'Z') return kFontGlyphs[c - 'A' + 33]; // 'A' is index 33
    if (c >= 'a' && c <= 'z') return kFontGlyphs[c - 'a' + 33]; // map lowercase to uppercase
    if (c >= ' ' && c <= '?') return kFontGlyphs[c - ' '];
    return kFontGlyphs[0]; // space fallback
}

// Helper: clamp float to [0,1]
inline f32 clampf(f32 v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// Helper: get bytes per pixel for RGBA8
inline i32 bpp_for_format(PixelFormat fmt) {
    return img::get_format_info(fmt).bytes_per_pixel;
}

} // anonymous namespace

// ---- render_solid ----
Result<std::shared_ptr<img::Image>> CpuRenderer::render_solid(i32 width, i32 height, f32 r, f32 g, f32 b, f32 a) {
    auto img_result = img::Image::create(width, height, PixelFormat::RGBA8);
    if (!img_result) return img_result.error();

    auto image = std::move(img_result).value();
    image->fill(r, g, b, a);
    return image;
}

// ---- render_color_bars ----
Result<std::shared_ptr<img::Image>> CpuRenderer::render_color_bars(i32 width, i32 height) {
    auto img_result = img::Image::create(width, height, PixelFormat::RGBA8);
    if (!img_result) return img_result.error();

    auto image = std::move(img_result).value();

    // 8 bars: white, yellow, cyan, green, magenta, red, blue, black
    static const u8 bars[8][3] = {
        {255,255,255}, {255,255,0}, {0,255,255}, {0,255,0},
        {255,0,255},   {255,0,0},   {0,0,255},   {0,0,0},
    };

    i32 bar_width = width / 8;

    for (i32 y = 0; y < height; ++y) {
        u8* row = image->row(y);
        for (i32 x = 0; x < width; ++x) {
            i32 bar_idx = std::min(x / std::max(bar_width, 1), 7);
            u8* px = row + x * 4;
            px[0] = bars[bar_idx][0];
            px[1] = bars[bar_idx][1];
            px[2] = bars[bar_idx][2];
            px[3] = 255;
        }
    }

    return image;
}

// ---- render_gradient ----
Result<std::shared_ptr<img::Image>> CpuRenderer::render_gradient(i32 width, i32 height,
                                                                   f32 r1, f32 g1, f32 b1,
                                                                   f32 r2, f32 g2, f32 b2) {
    auto img_result = img::Image::create(width, height, PixelFormat::RGBA8);
    if (!img_result) return img_result.error();

    auto image = std::move(img_result).value();

    for (i32 y = 0; y < height; ++y) {
        u8* row = image->row(y);
        for (i32 x = 0; x < width; ++x) {
            f32 t = (width > 1) ? static_cast<f32>(x) / (width - 1) : 0.0f;
            u8* px = row + x * 4;
            px[0] = static_cast<u8>(clampf(r1 + (r2 - r1) * t) * 255.0f);
            px[1] = static_cast<u8>(clampf(g1 + (g2 - g1) * t) * 255.0f);
            px[2] = static_cast<u8>(clampf(b1 + (b2 - b1) * t) * 255.0f);
            px[3] = 255;
        }
    }

    return image;
}

// ---- composite (src over dst) ----
Result<std::shared_ptr<img::Image>> CpuRenderer::composite(
    const img::Image& dst, const img::Image& src,
    i32 x_offset, i32 y_offset, f32 opacity) {

    // Clone dst as output
    auto output = dst.clone();
    if (!output) return Status::internal("Failed to clone destination image", "cpu_renderer.composite");

    i32 dst_w = dst.width();
    i32 dst_h = dst.height();
    i32 src_w = src.width();
    i32 src_h = src.height();

    // Compute overlapping region
    i32 x_start = std::max(0, x_offset);
    i32 y_start = std::max(0, y_offset);
    i32 x_end = std::min(dst_w, x_offset + src_w);
    i32 y_end = std::min(dst_h, y_offset + src_h);

    if (x_start >= x_end || y_start >= y_end) return output; // no overlap

    for (i32 y = y_start; y < y_end; ++y) {
        u8* dst_row = output->row(y);
        const u8* src_row = src.row(y - y_offset);

        for (i32 x = x_start; x < x_end; ++x) {
            i32 sx = x - x_offset;
            const u8* sp = src_row + sx * 4;
            u8* dp = dst_row + x * 4;

            f32 sa = (sp[3] / 255.0f) * opacity;
            f32 inv_sa = 1.0f - sa;

            dp[0] = static_cast<u8>(clampf(sp[0] / 255.0f * sa + dp[0] / 255.0f * inv_sa) * 255.0f);
            dp[1] = static_cast<u8>(clampf(sp[1] / 255.0f * sa + dp[1] / 255.0f * inv_sa) * 255.0f);
            dp[2] = static_cast<u8>(clampf(sp[2] / 255.0f * sa + dp[2] / 255.0f * inv_sa) * 255.0f);
            dp[3] = static_cast<u8>(clampf(sa + dp[3] / 255.0f * inv_sa) * 255.0f);
        }
    }

    return output;
}

// ---- render_text_overlay ----
Result<std::shared_ptr<img::Image>> CpuRenderer::render_text_overlay(
    const img::Image& background,
    std::string_view text,
    i32 x, i32 y, f32 font_size,
    f32 r, f32 g, f32 b, f32 a) {

    auto output = background.clone();
    if (!output) return Status::internal("Failed to clone background", "cpu_renderer.render_text_overlay");

    // Scale factor: font_size relative to base glyph height (7px)
    i32 scale = std::max(1, static_cast<i32>(font_size / kGlyphH));

    u8 cr = static_cast<u8>(clampf(r) * 255.0f);
    u8 cg = static_cast<u8>(clampf(g) * 255.0f);
    u8 cb = static_cast<u8>(clampf(b) * 255.0f);

    i32 cursor_x = x;
    i32 img_w = output->width();
    i32 img_h = output->height();

    for (char c : text) {
        const u8* glyph = get_glyph(c);

        for (i32 gy = 0; gy < kGlyphH; ++gy) {
            u8 row_bits = glyph[gy];
            for (i32 gx = 0; gx < kGlyphW; ++gx) {
                if (!(row_bits & (1 << (kGlyphW - 1 - gx)))) continue;

                // Draw scaled pixel block
                for (i32 sy = 0; sy < scale; ++sy) {
                    for (i32 sx = 0; sx < scale; ++sx) {
                        i32 px = cursor_x + gx * scale + sx;
                        i32 py = y + gy * scale + sy;
                        if (px < 0 || px >= img_w || py < 0 || py >= img_h) continue;

                        u8* dp = output->row(py) + px * 4;
                        f32 inv_a = 1.0f - a;
                        dp[0] = static_cast<u8>(cr * a + dp[0] * inv_a);
                        dp[1] = static_cast<u8>(cg * a + dp[1] * inv_a);
                        dp[2] = static_cast<u8>(cb * a + dp[2] * inv_a);
                        dp[3] = static_cast<u8>(clampf(a + dp[3] / 255.0f * inv_a) * 255.0f);
                    }
                }
            }
        }

        cursor_x += (kGlyphW + 1) * scale; // 1px spacing between chars
    }

    return output;
}

// ---- fit_to_size (letterbox/pillarbox) ----
Result<std::shared_ptr<img::Image>> CpuRenderer::fit_to_size(
    const img::Image& src, i32 target_width, i32 target_height) {

    // Create black target
    auto img_result = img::Image::create(target_width, target_height, PixelFormat::RGBA8);
    if (!img_result) return img_result.error();

    auto output = std::move(img_result).value();
    output->fill(0.0f, 0.0f, 0.0f, 1.0f);

    i32 src_w = src.width();
    i32 src_h = src.height();

    // Compute scale to fit
    f32 scale_x = static_cast<f32>(target_width) / src_w;
    f32 scale_y = static_cast<f32>(target_height) / src_h;
    f32 scale = std::min(scale_x, scale_y);

    i32 dst_w = static_cast<i32>(src_w * scale);
    i32 dst_h = static_cast<i32>(src_h * scale);
    i32 off_x = (target_width - dst_w) / 2;
    i32 off_y = (target_height - dst_h) / 2;

    // Nearest-neighbor scale (simple but functional)
    for (i32 y = 0; y < dst_h; ++y) {
        i32 sy = static_cast<i32>(y / scale);
        if (sy >= src_h) sy = src_h - 1;

        u8* dst_row = output->row(y + off_y);
        const u8* src_row = src.row(sy);

        for (i32 x = 0; x < dst_w; ++x) {
            i32 sx = static_cast<i32>(x / scale);
            if (sx >= src_w) sx = src_w - 1;

            const u8* sp = src_row + sx * 4;
            u8* dp = dst_row + (x + off_x) * 4;
            dp[0] = sp[0];
            dp[1] = sp[1];
            dp[2] = sp[2];
            dp[3] = sp[3];
        }
    }

    return output;
}

// ---- apply_color_correction ----
Result<std::shared_ptr<img::Image>> CpuRenderer::apply_color_correction(
    const img::Image& src, f32 brightness, f32 contrast, f32 saturation) {

    auto output = src.clone();
    if (!output) return Status::internal("Failed to clone source", "cpu_renderer.apply_color_correction");

    i32 w = output->width();
    i32 h = output->height();

    for (i32 y = 0; y < h; ++y) {
        u8* row = output->row(y);
        for (i32 x = 0; x < w; ++x) {
            u8* px = row + x * 4;

            // Normalize to [0,1]
            f32 r = px[0] / 255.0f;
            f32 g = px[1] / 255.0f;
            f32 b = px[2] / 255.0f;

            // Brightness (additive)
            r += brightness;
            g += brightness;
            b += brightness;

            // Contrast (around 0.5 midpoint)
            r = (r - 0.5f) * contrast + 0.5f;
            g = (g - 0.5f) * contrast + 0.5f;
            b = (b - 0.5f) * contrast + 0.5f;

            // Saturation (BT.709 luminance)
            f32 lum = color::luminance_709(clampf(r), clampf(g), clampf(b));
            r = lum + (r - lum) * saturation;
            g = lum + (g - lum) * saturation;
            b = lum + (b - lum) * saturation;

            px[0] = static_cast<u8>(clampf(r) * 255.0f);
            px[1] = static_cast<u8>(clampf(g) * 255.0f);
            px[2] = static_cast<u8>(clampf(b) * 255.0f);
            // alpha unchanged
        }
    }

    return output;
}

} // namespace hola
