#include "hola/ai/enhance.h"
#include "hola/img/convert.h"
#include "hola/img/filter.h"
#include "hola/img/resize.h"
#include <cmath>
#include <algorithm>
#include <vector>
#include <array>

namespace hola::ai {

namespace {

inline f32 clampf(f32 v, f32 lo = 0.0f, f32 hi = 1.0f) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline f32 luminance(f32 r, f32 g, f32 b) {
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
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

} // anonymous namespace

// ---- auto_levels ----
Result<std::shared_ptr<img::Image>> auto_levels(const img::Image& input, f32 clip_percent) {
    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("auto_levels: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);
    i32 total = w * h;

    // Build luminance histogram (1024 bins for precision)
    constexpr i32 kBins = 1024;
    std::array<i32, kBins> hist{};
    for (auto& p : pixels) {
        f32 lum = luminance(p.r, p.g, p.b);
        i32 bin = static_cast<i32>(clampf(lum) * (kBins - 1));
        hist[bin]++;
    }

    // Find clip_percent percentile for black and white points
    i32 clip_count = static_cast<i32>(total * clip_percent / 100.0f);
    f32 black_point = 0.0f, white_point = 1.0f;

    i32 accum = 0;
    for (i32 i = 0; i < kBins; ++i) {
        accum += hist[i];
        if (accum >= clip_count) {
            black_point = static_cast<f32>(i) / (kBins - 1);
            break;
        }
    }

    accum = 0;
    for (i32 i = kBins - 1; i >= 0; --i) {
        accum += hist[i];
        if (accum >= clip_count) {
            white_point = static_cast<f32>(i) / (kBins - 1);
            break;
        }
    }

    if (white_point <= black_point) white_point = black_point + 0.001f;
    f32 range = white_point - black_point;

    // Stretch each channel
    for (auto& p : pixels) {
        p.r = clampf((p.r - black_point) / range);
        p.g = clampf((p.g - black_point) / range);
        p.b = clampf((p.b - black_point) / range);
    }

    return from_float_pixels(pixels, w, h, input.format());
}

// ---- auto_white_balance (gray world) ----
Result<std::shared_ptr<img::Image>> auto_white_balance(const img::Image& input) {
    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("auto_white_balance: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);
    i32 total = w * h;

    // Compute average R, G, B
    f64 sum_r = 0, sum_g = 0, sum_b = 0;
    for (auto& p : pixels) {
        sum_r += p.r;
        sum_g += p.g;
        sum_b += p.b;
    }
    f32 avg_r = static_cast<f32>(sum_r / total);
    f32 avg_g = static_cast<f32>(sum_g / total);
    f32 avg_b = static_cast<f32>(sum_b / total);

    // Target: make all averages equal to the overall average
    f32 avg_all = (avg_r + avg_g + avg_b) / 3.0f;
    if (avg_all < 1e-6f) avg_all = 1e-6f;

    f32 scale_r = (avg_r > 1e-6f) ? avg_all / avg_r : 1.0f;
    f32 scale_g = (avg_g > 1e-6f) ? avg_all / avg_g : 1.0f;
    f32 scale_b = (avg_b > 1e-6f) ? avg_all / avg_b : 1.0f;

    for (auto& p : pixels) {
        p.r = clampf(p.r * scale_r);
        p.g = clampf(p.g * scale_g);
        p.b = clampf(p.b * scale_b);
    }

    return from_float_pixels(pixels, w, h, input.format());
}

// ---- CLAHE ----
Result<std::shared_ptr<img::Image>> clahe(const img::Image& input, i32 tile_size, f32 clip_limit) {
    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("clahe: empty image", "ai");
    if (tile_size < 2) tile_size = 2;

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    // Number of tiles
    i32 tiles_x = (w + tile_size - 1) / tile_size;
    i32 tiles_y = (h + tile_size - 1) / tile_size;
    if (tiles_x < 1) tiles_x = 1;
    if (tiles_y < 1) tiles_y = 1;

    constexpr i32 kBins = 256;

    // Compute CDF for each tile
    // cdf[ty][tx][bin] = cumulative distribution
    std::vector<std::vector<std::vector<f32>>> cdfs(
        tiles_y, std::vector<std::vector<f32>>(tiles_x, std::vector<f32>(kBins, 0.0f)));

    for (i32 ty = 0; ty < tiles_y; ++ty) {
        for (i32 tx = 0; tx < tiles_x; ++tx) {
            i32 x0 = tx * tile_size, y0 = ty * tile_size;
            i32 x1 = std::min(x0 + tile_size, w);
            i32 y1 = std::min(y0 + tile_size, h);
            i32 tile_pixels = (x1 - x0) * (y1 - y0);
            if (tile_pixels <= 0) continue;

            // Build histogram on luminance
            std::array<i32, kBins> hist{};
            for (i32 y = y0; y < y1; ++y) {
                for (i32 x = x0; x < x1; ++x) {
                    auto& p = pixels[y * w + x];
                    f32 lum = luminance(p.r, p.g, p.b);
                    i32 bin = static_cast<i32>(clampf(lum) * (kBins - 1));
                    hist[bin]++;
                }
            }

            // Clip histogram
            i32 clip_val = static_cast<i32>(clip_limit * tile_pixels / kBins);
            if (clip_val < 1) clip_val = 1;
            i32 excess = 0;
            for (i32 i = 0; i < kBins; ++i) {
                if (hist[i] > clip_val) {
                    excess += hist[i] - clip_val;
                    hist[i] = clip_val;
                }
            }
            // Redistribute excess evenly
            i32 per_bin = excess / kBins;
            for (i32 i = 0; i < kBins; ++i) hist[i] += per_bin;

            // Build CDF
            auto& cdf = cdfs[ty][tx];
            cdf[0] = static_cast<f32>(hist[0]) / tile_pixels;
            for (i32 i = 1; i < kBins; ++i) {
                cdf[i] = cdf[i - 1] + static_cast<f32>(hist[i]) / tile_pixels;
            }
        }
    }

    // Apply with bilinear interpolation between tile CDFs
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            auto& p = pixels[y * w + x];
            f32 lum = luminance(p.r, p.g, p.b);
            i32 bin = static_cast<i32>(clampf(lum) * (kBins - 1));

            // Find surrounding tile centers
            f32 fx = (static_cast<f32>(x) / tile_size) - 0.5f;
            f32 fy = (static_cast<f32>(y) / tile_size) - 0.5f;
            i32 tx0 = static_cast<i32>(std::floor(fx));
            i32 ty0 = static_cast<i32>(std::floor(fy));
            i32 tx1 = tx0 + 1, ty1 = ty0 + 1;
            f32 ax = fx - tx0, ay = fy - ty0;

            tx0 = std::clamp(tx0, 0, tiles_x - 1);
            tx1 = std::clamp(tx1, 0, tiles_x - 1);
            ty0 = std::clamp(ty0, 0, tiles_y - 1);
            ty1 = std::clamp(ty1, 0, tiles_y - 1);

            // Bilinear interpolation of CDF values
            f32 c00 = cdfs[ty0][tx0][bin];
            f32 c10 = cdfs[ty0][tx1][bin];
            f32 c01 = cdfs[ty1][tx0][bin];
            f32 c11 = cdfs[ty1][tx1][bin];
            f32 new_lum = c00 * (1 - ax) * (1 - ay) + c10 * ax * (1 - ay) +
                          c01 * (1 - ax) * ay + c11 * ax * ay;

            // Scale RGB proportionally
            if (lum > 1e-6f) {
                f32 scale = new_lum / lum;
                p.r = clampf(p.r * scale);
                p.g = clampf(p.g * scale);
                p.b = clampf(p.b * scale);
            } else {
                p.r = p.g = p.b = new_lum;
            }
        }
    }

    return from_float_pixels(pixels, w, h, input.format());
}

// ---- upscale (bicubic + sharpening) ----
Result<std::shared_ptr<img::Image>> upscale(const img::Image& input, i32 scale_factor) {
    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("upscale: empty image", "ai");
    if (scale_factor < 1 || scale_factor > 8)
        return Status::invalid_argument("upscale: scale_factor must be 1-8", "ai");

    i32 new_w = input.width() * scale_factor;
    i32 new_h = input.height() * scale_factor;

    // Bicubic resize
    img::ResizeParams rp;
    rp.dst_width = new_w;
    rp.dst_height = new_h;
    rp.filter = img::FilterMode::Bicubic;
    auto resized = img::resize(input, rp);
    if (!resized.ok()) return resized.error();

    // Apply unsharp mask for sharpening
    f32 sigma = static_cast<f32>(scale_factor) * 0.5f;
    f32 amount = 0.5f;
    auto sharpened = img::unsharp_mask(*resized.value(), sigma, amount, 0.0f);
    if (!sharpened.ok()) return sharpened.error();

    return sharpened;
}

// ---- detect_borders ----
Result<CropRect> detect_borders(const img::Image& input, f32 threshold) {
    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("detect_borders: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    auto is_border_pixel = [&](i32 x, i32 y) {
        auto& p = pixels[y * w + x];
        f32 lum = luminance(p.r, p.g, p.b);
        return lum < threshold;
    };

    // Scan from top
    i32 top = 0;
    for (i32 y = 0; y < h; ++y) {
        bool all_border = true;
        for (i32 x = 0; x < w; ++x) {
            if (!is_border_pixel(x, y)) { all_border = false; break; }
        }
        if (!all_border) break;
        top = y + 1;
    }

    // Scan from bottom
    i32 bottom = h;
    for (i32 y = h - 1; y >= top; --y) {
        bool all_border = true;
        for (i32 x = 0; x < w; ++x) {
            if (!is_border_pixel(x, y)) { all_border = false; break; }
        }
        if (!all_border) break;
        bottom = y;
    }

    // Scan from left
    i32 left = 0;
    for (i32 x = 0; x < w; ++x) {
        bool all_border = true;
        for (i32 y = top; y <= bottom; ++y) {
            if (!is_border_pixel(x, y)) { all_border = false; break; }
        }
        if (!all_border) break;
        left = x + 1;
    }

    // Scan from right
    i32 right = w;
    for (i32 x = w - 1; x >= left; --x) {
        bool all_border = true;
        for (i32 y = top; y <= bottom; ++y) {
            if (!is_border_pixel(x, y)) { all_border = false; break; }
        }
        if (!all_border) break;
        right = x;
    }

    CropRect rect;
    rect.x = left;
    rect.y = top;
    rect.w = (right >= left) ? (right - left + 1) : 0;
    rect.h = (bottom >= top) ? (bottom - top + 1) : 0;
    return rect;
}

// ---- deshake ----
Result<std::shared_ptr<img::Image>> deshake(
    const img::Image& reference,
    const img::Image& current,
    f32 smoothing) {

    if (reference.width() != current.width() || reference.height() != current.height())
        return Status::invalid_argument("deshake: images must have same dimensions", "ai");

    i32 w = current.width(), h = current.height();
    auto ref_buf = to_float_pixels(reference);
    auto cur_buf = to_float_pixels(current);

    // Simple block matching to find global translation
    // Search in a +-16 pixel range, using 8x8 blocks sampled across the image
    constexpr i32 kSearchRange = 16;
    constexpr i32 kBlockSize = 8;
    i32 best_dx = 0, best_dy = 0;
    f32 best_sad = std::numeric_limits<f32>::max();

    for (i32 dy = -kSearchRange; dy <= kSearchRange; ++dy) {
        for (i32 dx = -kSearchRange; dx <= kSearchRange; ++dx) {
            f32 sad = 0.0f;
            i32 count = 0;

            // Sample blocks across the image
            for (i32 by = kBlockSize; by < h - kBlockSize; by += h / 4) {
                for (i32 bx = kBlockSize; bx < w - kBlockSize; bx += w / 4) {
                    for (i32 py = 0; py < kBlockSize; ++py) {
                        for (i32 px = 0; px < kBlockSize; ++px) {
                            i32 rx = bx + px, ry = by + py;
                            i32 cx = rx + dx, cy = ry + dy;
                            if (cx < 0 || cx >= w || cy < 0 || cy >= h) continue;

                            auto& rp = ref_buf[ry * w + rx];
                            auto& cp = cur_buf[cy * w + cx];
                            sad += std::abs(luminance(rp.r, rp.g, rp.b) -
                                            luminance(cp.r, cp.g, cp.b));
                            ++count;
                        }
                    }
                }
            }

            if (count > 0) sad /= count;
            if (sad < best_sad) {
                best_sad = sad;
                best_dx = dx;
                best_dy = dy;
            }
        }
    }

    // Apply smoothed inverse translation
    f32 shift_x = -best_dx * smoothing;
    f32 shift_y = -best_dy * smoothing;
    i32 sx = static_cast<i32>(std::round(shift_x));
    i32 sy = static_cast<i32>(std::round(shift_y));

    // Create output with translation applied
    std::vector<FloatPixel> out(w * h);
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32 src_x = x - sx, src_y = y - sy;
            if (src_x >= 0 && src_x < w && src_y >= 0 && src_y < h) {
                out[y * w + x] = cur_buf[src_y * w + src_x];
            } else {
                out[y * w + x] = {0.0f, 0.0f, 0.0f, 1.0f};
            }
        }
    }

    return from_float_pixels(out, w, h, current.format());
}

} // namespace hola::ai
