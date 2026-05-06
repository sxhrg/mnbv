// hola/color/scopes.cpp - scopes implementation
#include "hola/color/scopes.h"

#include "hola/algo/statistics.h"
#include "hola/effects/effects_common.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace hola {

namespace {

constexpr f32 kPi = 3.14159265358979323846f;

void draw_line(ScopeImage& image, i32 x0, i32 y0, i32 x1, i32 y1, u8 r, u8 g, u8 b, u8 a = 255) {
    i32 dx = std::abs(x1 - x0);
    i32 dy = std::abs(y1 - y0);
    i32 sx = x0 < x1 ? 1 : -1;
    i32 sy = y0 < y1 ? 1 : -1;
    i32 err = dx - dy;

    while (true) {
        image.set_pixel(x0, y0, r, g, b, a);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        i32 e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

} // namespace

// ============================================================================
// ScopeImage
// ============================================================================

void ScopeImage::resize(i32 w, i32 h) {
    width = w;
    height = h;
    pixels.assign(static_cast<size_t>(std::max(0, w * h * 4)), 0);
}

void ScopeImage::clear(u8 r, u8 g, u8 b, u8 a) {
    for (i32 i = 0; i < width * height; ++i) {
        const size_t offset = static_cast<size_t>(i * 4);
        pixels[offset + 0] = r;
        pixels[offset + 1] = g;
        pixels[offset + 2] = b;
        pixels[offset + 3] = a;
    }
}

void ScopeImage::set_pixel(i32 x, i32 y, u8 r, u8 g, u8 b, u8 a) {
    if (x < 0 || x >= width || y < 0 || y >= height) {
        return;
    }

    const size_t offset = static_cast<size_t>((y * width + x) * 4);
    pixels[offset + 0] = r;
    pixels[offset + 1] = g;
    pixels[offset + 2] = b;
    pixels[offset + 3] = a;
}

void ScopeImage::add_pixel(i32 x, i32 y, u8 r, u8 g, u8 b, u8 intensity) {
    if (x < 0 || x >= width || y < 0 || y >= height) {
        return;
    }

    const size_t offset = static_cast<size_t>((y * width + x) * 4);
    pixels[offset + 0] = static_cast<u8>(std::min(255, pixels[offset + 0] + r));
    pixels[offset + 1] = static_cast<u8>(std::min(255, pixels[offset + 1] + g));
    pixels[offset + 2] = static_cast<u8>(std::min(255, pixels[offset + 2] + b));
    pixels[offset + 3] = static_cast<u8>(std::min(255, pixels[offset + 3] + intensity));
}

// ============================================================================
// WaveformScope
// ============================================================================

WaveformScope::WaveformScope() {
    image_.resize(256, 256);
}

void WaveformScope::set_size(i32 width, i32 height) {
    image_.resize(width, height);
}

void WaveformScope::analyze(const f32* rgba_data, i32 frame_width, i32 frame_height) {
    image_.clear(0, 0, 0, 255);
    if (!rgba_data || frame_width <= 0 || frame_height <= 0 || image_.width <= 0 || image_.height <= 0) {
        return;
    }

    const i32 scope_width = image_.width;
    const i32 scope_height = image_.height;
    const i32 row_stride = std::max(1, frame_height / std::max(1, scope_height));

    for (i32 col = 0; col < scope_width; ++col) {
        const i32 src_x = std::min(frame_width - 1, col * frame_width / std::max(1, scope_width));
        for (i32 row = 0; row < frame_height; row += row_stride) {
            const i64 offset = (static_cast<i64>(row) * frame_width + src_x) * 4;
            const f32 r = rgba_data[offset + 0];
            const f32 g = rgba_data[offset + 1];
            const f32 b = rgba_data[offset + 2];

            auto plot_component = [&](f32 value, u8 cr, u8 cg, u8 cb) {
                const i32 y = scope_height - 1 -
                    static_cast<i32>(fx::clampf(value, 0.0f, 1.0f) * (scope_height - 1));
                image_.add_pixel(col, y, cr, cg, cb, static_cast<u8>(brightness_ * 8.0f));
            };

            switch (mode_) {
            case WaveformMode::Luma:
                plot_component(fx::luminance(r, g, b), 8, 8, 8);
                break;
            case WaveformMode::RGB:
                plot_component(r, 8, 0, 0);
                plot_component(g, 0, 8, 0);
                plot_component(b, 0, 0, 8);
                break;
            case WaveformMode::YCbCr: {
                const f32 y = 0.2126f * r + 0.7152f * g + 0.0722f * b;
                const f32 cb = -0.1146f * r - 0.3854f * g + 0.5f * b + 0.5f;
                const f32 cr = 0.5f * r - 0.4542f * g - 0.0458f * b + 0.5f;
                plot_component(y, 8, 8, 8);
                plot_component(cb, 0, 8, 8);
                plot_component(cr, 8, 0, 8);
                break;
            }
            }
        }
    }

    if (show_graticule_) {
        draw_graticule();
    }
}

void WaveformScope::draw_graticule() {
    const i32 scope_width = image_.width;
    const i32 scope_height = image_.height;

    for (f32 level : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const i32 y = scope_height - 1 - static_cast<i32>(level * (scope_height - 1));
        for (i32 x = 0; x < scope_width; x += 4) {
            image_.set_pixel(x, y, 60, 60, 60, 255);
        }
    }
}

// ============================================================================
// VectorscopeDisplay
// ============================================================================

VectorscopeDisplay::VectorscopeDisplay() {
    image_.resize(256, 256);
}

void VectorscopeDisplay::set_size(i32 size) {
    image_.resize(size, size);
}

void VectorscopeDisplay::analyze(const f32* rgba_data, i32 frame_width, i32 frame_height) {
    image_.clear(0, 0, 0, 255);
    if (!rgba_data || frame_width <= 0 || frame_height <= 0 || image_.width <= 0) {
        return;
    }

    const i32 size = image_.width;
    const i32 center_x = size / 2;
    const i32 center_y = size / 2;
    const f32 radius = size * 0.45f * zoom_;
    const i64 total_pixels = static_cast<i64>(frame_width) * frame_height;
    const i32 stride = std::max<i32>(1, static_cast<i32>(total_pixels / std::max(1, size * size)));

    for (i64 i = 0; i < total_pixels; i += stride) {
        const f32 r = rgba_data[i * 4 + 0];
        const f32 g = rgba_data[i * 4 + 1];
        const f32 b = rgba_data[i * 4 + 2];
        const f32 cb = -0.169f * r - 0.331f * g + 0.5f * b;
        const f32 cr = 0.5f * r - 0.419f * g - 0.081f * b;
        const i32 px = center_x + static_cast<i32>(cb * radius * 2.0f);
        const i32 py = center_y - static_cast<i32>(cr * radius * 2.0f);
        image_.add_pixel(px, py, 4, 4, 4, static_cast<u8>(brightness_ * 6.0f));
    }

    if (show_graticule_) {
        draw_graticule();
    }
    if (show_skin_tone_) {
        draw_skin_tone_line();
    }
    if (show_targets_) {
        draw_color_targets();
    }
}

void VectorscopeDisplay::draw_graticule() {
    const i32 size = image_.width;
    const i32 center_x = size / 2;
    const i32 center_y = size / 2;
    const f32 radius = size * 0.45f;

    for (i32 degrees = 0; degrees < 360; ++degrees) {
        const f32 radians = degrees * kPi / 180.0f;
        const i32 x = center_x + static_cast<i32>(radius * std::cos(radians));
        const i32 y = center_y - static_cast<i32>(radius * std::sin(radians));
        image_.set_pixel(x, y, 40, 40, 40, 255);
    }

    for (i32 i = -static_cast<i32>(radius); i <= static_cast<i32>(radius); i += 3) {
        image_.set_pixel(center_x + i, center_y, 30, 30, 30, 255);
        image_.set_pixel(center_x, center_y + i, 30, 30, 30, 255);
    }
}

void VectorscopeDisplay::draw_skin_tone_line() {
    const i32 size = image_.width;
    const i32 center_x = size / 2;
    const i32 center_y = size / 2;
    const f32 radius = size * 0.45f;
    const f32 angle = 123.0f * kPi / 180.0f;

    for (f32 r = 0.0f; r < radius; r += 1.0f) {
        const i32 x = center_x + static_cast<i32>(r * std::cos(angle));
        const i32 y = center_y - static_cast<i32>(r * std::sin(angle));
        image_.set_pixel(x, y, 80, 60, 40, 255);
    }
}

void VectorscopeDisplay::draw_color_targets() {
    struct Target {
        f32 cb;
        f32 cr;
        u8 r;
        u8 g;
        u8 b;
    };

    const i32 size = image_.width;
    const i32 center_x = size / 2;
    const i32 center_y = size / 2;
    const f32 radius = size * 0.45f * zoom_;
    const Target targets[] = {
        {0.5f, -0.081f, 255, 0, 0},
        {-0.331f, -0.419f, 0, 255, 0},
        {0.5f, 0.5f, 0, 0, 255},
        {-0.169f, 0.081f, 0, 255, 255},
        {0.331f, 0.419f, 255, 0, 255},
        {-0.5f, 0.5f, 255, 255, 0},
    };

    for (const auto& target : targets) {
        const i32 px = center_x + static_cast<i32>(target.cb * radius * 2.0f);
        const i32 py = center_y - static_cast<i32>(target.cr * radius * 2.0f);
        for (i32 dx = -2; dx <= 2; ++dx) {
            for (i32 dy = -2; dy <= 2; ++dy) {
                if (std::abs(dx) == 2 || std::abs(dy) == 2) {
                    image_.set_pixel(px + dx, py + dy, target.r, target.g, target.b, 255);
                }
            }
        }
    }
}

// ============================================================================
// HistogramScope
// ============================================================================

HistogramScope::HistogramScope() {
    image_.resize(256, 200);
}

void HistogramScope::set_size(i32 width, i32 height) {
    image_.resize(width, height);
}

void HistogramScope::analyze(const f32* rgba_data, i32 frame_width, i32 frame_height) {
    image_.clear(0, 0, 0, 255);
    stats_ = Stats{};
    if (!rgba_data || frame_width <= 0 || frame_height <= 0 || image_.width <= 0 || image_.height <= 0) {
        return;
    }

    const i64 total_pixels = static_cast<i64>(frame_width) * frame_height;
    f64 luma_sum = 0.0;
    std::vector<f32> luma_values;
    if (total_pixels < 1000000) {
        luma_values.reserve(static_cast<size_t>(total_pixels));
    }

    for (i64 i = 0; i < total_pixels; ++i) {
        const f32 r = rgba_data[i * 4 + 0];
        const f32 g = rgba_data[i * 4 + 1];
        const f32 b = rgba_data[i * 4 + 2];

        const i32 r_bin = static_cast<i32>(fx::clampf(r, 0.0f, 1.0f) * 255.0f);
        const i32 g_bin = static_cast<i32>(fx::clampf(g, 0.0f, 1.0f) * 255.0f);
        const i32 b_bin = static_cast<i32>(fx::clampf(b, 0.0f, 1.0f) * 255.0f);
        const f32 luma = fx::luminance(r, g, b);
        const i32 luma_bin = static_cast<i32>(fx::clampf(luma, 0.0f, 1.0f) * 255.0f);

        ++stats_.r_hist[static_cast<size_t>(r_bin)];
        ++stats_.g_hist[static_cast<size_t>(g_bin)];
        ++stats_.b_hist[static_cast<size_t>(b_bin)];
        ++stats_.luma_hist[static_cast<size_t>(luma_bin)];
        luma_sum += luma;

        if (total_pixels < 1000000) {
            luma_values.push_back(luma);
        }
    }

    stats_.mean_luma = static_cast<f32>(luma_sum / static_cast<f64>(total_pixels));
    if (!luma_values.empty()) {
        stats_.median_luma = static_cast<f32>(
            algo::median(std::span<const f32>(luma_values.data(), luma_values.size())));
    }

    stats_.max_count = 1;
    for (i32 i = 0; i < 256; ++i) {
        stats_.max_count = std::max(
            stats_.max_count,
            std::max({stats_.r_hist[static_cast<size_t>(i)],
                      stats_.g_hist[static_cast<size_t>(i)],
                      stats_.b_hist[static_cast<size_t>(i)],
                      stats_.luma_hist[static_cast<size_t>(i)]}));
    }

    const i32 scope_width = image_.width;
    const i32 scope_height = image_.height;
    const i32 max_count = std::max(1, stats_.max_count);

    auto draw_histogram = [&](const std::array<i32, 256>& histogram, u8 r, u8 g, u8 b) {
        for (i32 x = 0; x < scope_width; ++x) {
            const i32 bin = x * 256 / std::max(1, scope_width);
            f32 value = 0.0f;
            if (log_scale_) {
                value = std::log(1.0f + histogram[static_cast<size_t>(bin)]) /
                    std::log(1.0f + max_count);
            } else {
                value = static_cast<f32>(histogram[static_cast<size_t>(bin)]) /
                    static_cast<f32>(max_count);
            }

            const i32 height = static_cast<i32>(value * (scope_height - 1));
            for (i32 y = scope_height - 1; y >= scope_height - 1 - height; --y) {
                image_.add_pixel(x, y, r / 4, g / 4, b / 4, 0);
            }
        }
    };

    if (show_rgb_) {
        draw_histogram(stats_.r_hist, 255, 0, 0);
        draw_histogram(stats_.g_hist, 0, 255, 0);
        draw_histogram(stats_.b_hist, 0, 0, 255);
    }
    if (show_luma_) {
        draw_histogram(stats_.luma_hist, 200, 200, 200);
    }
}

// ============================================================================
// ParadeScope
// ============================================================================

ParadeScope::ParadeScope() {
    image_.resize(384, 256);
}

void ParadeScope::set_size(i32 width, i32 height) {
    image_.resize(width, height);
}

void ParadeScope::analyze(const f32* rgba_data, i32 frame_width, i32 frame_height) {
    image_.clear(0, 0, 0, 255);
    if (!rgba_data || frame_width <= 0 || frame_height <= 0 || image_.width <= 0 || image_.height <= 0) {
        return;
    }

    const i32 scope_width = image_.width;
    const i32 scope_height = image_.height;
    const i32 panel_width = std::max(1, scope_width / 3);
    const i32 row_stride = std::max(1, frame_height / std::max(1, scope_height));

    for (i32 col = 0; col < panel_width; ++col) {
        const i32 src_x = std::min(frame_width - 1, col * frame_width / panel_width);
        for (i32 row = 0; row < frame_height; row += row_stride) {
            const i64 offset = (static_cast<i64>(row) * frame_width + src_x) * 4;
            const f32 r = rgba_data[offset + 0];
            const f32 g = rgba_data[offset + 1];
            const f32 b = rgba_data[offset + 2];

            const i32 y_r = scope_height - 1 - static_cast<i32>(fx::clampf(r, 0.0f, 1.0f) * (scope_height - 1));
            const i32 y_g = scope_height - 1 - static_cast<i32>(fx::clampf(g, 0.0f, 1.0f) * (scope_height - 1));
            const i32 y_b = scope_height - 1 - static_cast<i32>(fx::clampf(b, 0.0f, 1.0f) * (scope_height - 1));

            image_.add_pixel(col, y_r, 8, 0, 0, static_cast<u8>(brightness_ * 6.0f));
            image_.add_pixel(panel_width + col, y_g, 0, 8, 0, static_cast<u8>(brightness_ * 6.0f));
            image_.add_pixel(panel_width * 2 + col, y_b, 0, 0, 8, static_cast<u8>(brightness_ * 6.0f));
        }
    }
}

// ============================================================================
// CIEScope
// ============================================================================

CIEScope::CIEScope() {
    image_.resize(300, 300);
}

void CIEScope::set_size(i32 size) {
    image_.resize(size, size);
}

void CIEScope::analyze(const f32* rgba_data, i32 frame_width, i32 frame_height) {
    image_.clear(16, 16, 16, 255);
    draw_cie_background();
    if (show_gamut_) {
        draw_gamut_triangle();
    }

    if (!rgba_data || frame_width <= 0 || frame_height <= 0 || image_.width <= 0) {
        return;
    }

    const i32 size = image_.width;
    const i64 total_pixels = static_cast<i64>(frame_width) * frame_height;
    const i32 stride = std::max<i32>(1, static_cast<i32>(total_pixels / std::max(1, size * size)));

    for (i64 i = 0; i < total_pixels; i += stride) {
        const f32 r = rgba_data[i * 4 + 0];
        const f32 g = rgba_data[i * 4 + 1];
        const f32 b = rgba_data[i * 4 + 2];

        const f32 x = 0.4124f * r + 0.3576f * g + 0.1805f * b;
        const f32 y = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        const f32 z = 0.0193f * r + 0.1192f * g + 0.9505f * b;
        const f32 sum = x + y + z;
        if (sum < 1e-6f) {
            continue;
        }

        const f32 chroma_x = x / sum;
        const f32 chroma_y = y / sum;
        const i32 px = static_cast<i32>(chroma_x / 0.8f * size);
        const i32 py = size - 1 - static_cast<i32>(chroma_y / 0.9f * size);
        image_.add_pixel(px, py, 4, 4, 4, 0);
    }
}

void CIEScope::draw_cie_background() {
    static const f32 locus[][2] = {
        {0.175f, 0.005f}, {0.174f, 0.005f}, {0.174f, 0.010f}, {0.171f, 0.018f},
        {0.160f, 0.027f}, {0.144f, 0.046f}, {0.124f, 0.082f}, {0.109f, 0.133f},
        {0.091f, 0.209f}, {0.068f, 0.320f}, {0.045f, 0.468f}, {0.023f, 0.588f},
        {0.008f, 0.690f}, {0.004f, 0.755f}, {0.014f, 0.812f}, {0.039f, 0.845f},
        {0.074f, 0.862f}, {0.115f, 0.862f}, {0.168f, 0.844f}, {0.230f, 0.808f},
        {0.305f, 0.754f}, {0.390f, 0.690f}, {0.470f, 0.620f}, {0.545f, 0.545f},
        {0.607f, 0.475f}, {0.655f, 0.407f}, {0.690f, 0.345f}, {0.715f, 0.285f},
        {0.735f, 0.265f}, {0.735f, 0.265f},
    };

    const i32 size = image_.width;
    const i32 count = static_cast<i32>(std::size(locus));
    for (i32 i = 0; i < count - 1; ++i) {
        const i32 x0 = static_cast<i32>(locus[i][0] / 0.8f * size);
        const i32 y0 = size - 1 - static_cast<i32>(locus[i][1] / 0.9f * size);
        const i32 x1 = static_cast<i32>(locus[i + 1][0] / 0.8f * size);
        const i32 y1 = size - 1 - static_cast<i32>(locus[i + 1][1] / 0.9f * size);
        draw_line(image_, x0, y0, x1, y1, 40, 40, 40, 255);
    }
}

void CIEScope::draw_gamut_triangle() {
    struct Point {
        f32 x;
        f32 y;
    };

    const Point rec709[] = {
        {0.64f, 0.33f},
        {0.30f, 0.60f},
        {0.15f, 0.06f},
    };

    const i32 size = image_.width;
    auto to_pixel = [size](Point point) {
        return std::pair<i32, i32>(
            static_cast<i32>(point.x / 0.8f * size),
            size - 1 - static_cast<i32>(point.y / 0.9f * size));
    };

    for (i32 edge = 0; edge < 3; ++edge) {
        const auto [x0, y0] = to_pixel(rec709[edge]);
        const auto [x1, y1] = to_pixel(rec709[(edge + 1) % 3]);
        draw_line(image_, x0, y0, x1, y1, 80, 80, 80, 255);
    }
}

// ============================================================================
// ScopeManager
// ============================================================================

ScopeManager::ScopeManager() = default;
ScopeManager::~ScopeManager() = default;

void ScopeManager::update(const f32* rgba_data, i32 width, i32 height) {
    std::lock_guard<std::mutex> lock(update_mutex_);
    if (waveform_enabled_) {
        waveform_.analyze(rgba_data, width, height);
    }
    if (vectorscope_enabled_) {
        vectorscope_.analyze(rgba_data, width, height);
    }
    if (histogram_enabled_) {
        histogram_.analyze(rgba_data, width, height);
    }
    if (parade_enabled_) {
        parade_.analyze(rgba_data, width, height);
    }
    if (cie_enabled_) {
        cie_.analyze(rgba_data, width, height);
    }
}

} // namespace hola
