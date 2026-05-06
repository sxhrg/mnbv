#include "hola/ai/denoise.h"
#include "hola/img/convert.h"
#include <cmath>
#include <algorithm>
#include <numeric>
#include <vector>

namespace hola::ai {

namespace {

// Helper: clamp value to [0, 1]
inline f32 clampf(f32 v, f32 lo = 0.0f, f32 hi = 1.0f) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// Helper: convert RGBA8 image to float buffer (4 channels, interleaved)
std::vector<f32> to_float_buffer(const img::Image& image) {
    i32 w = image.width(), h = image.height();
    std::vector<f32> buf(w * h * 4);
    for (i32 y = 0; y < h; ++y) {
        const u8* row = image.row(y);
        for (i32 x = 0; x < w; ++x) {
            f32 r, g, b, a;
            img::unpack_pixel(row + x * image.format_info().bytes_per_pixel,
                              image.format(), r, g, b, a);
            i32 idx = (y * w + x) * 4;
            buf[idx + 0] = r;
            buf[idx + 1] = g;
            buf[idx + 2] = b;
            buf[idx + 3] = a;
        }
    }
    return buf;
}

// Helper: write float buffer back to an RGBA8 image
Result<std::shared_ptr<img::Image>> from_float_buffer(
    const std::vector<f32>& buf, i32 w, i32 h, PixelFormat fmt) {
    auto result = img::Image::create(w, h, fmt);
    if (!result.ok()) return result.error();
    auto img = result.value();
    for (i32 y = 0; y < h; ++y) {
        u8* row = img->row(y);
        i32 bpp = img->format_info().bytes_per_pixel;
        for (i32 x = 0; x < w; ++x) {
            i32 idx = (y * w + x) * 4;
            img::pack_pixel(
                clampf(buf[idx + 0]), clampf(buf[idx + 1]),
                clampf(buf[idx + 2]), clampf(buf[idx + 3]),
                fmt, row + x * bpp);
        }
    }
    return img;
}

// Luminance from RGB
inline f32 luminance(f32 r, f32 g, f32 b) {
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

// ---- Bilateral filter ----
void bilateral_filter(const std::vector<f32>& src, std::vector<f32>& dst,
                      i32 w, i32 h, f32 sigma_spatial, f32 sigma_color) {
    i32 radius = static_cast<i32>(std::ceil(sigma_spatial * 2.0f));
    f32 inv_2ss = 1.0f / (2.0f * sigma_spatial * sigma_spatial);
    f32 inv_2sc = 1.0f / (2.0f * sigma_color * sigma_color);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 sum_r = 0, sum_g = 0, sum_b = 0, sum_w = 0;
            i32 ci = (y * w + x) * 4;
            f32 cr = src[ci], cg = src[ci + 1], cb = src[ci + 2];

            for (i32 dy = -radius; dy <= radius; ++dy) {
                i32 ny = y + dy;
                if (ny < 0 || ny >= h) continue;
                for (i32 dx = -radius; dx <= radius; ++dx) {
                    i32 nx = x + dx;
                    if (nx < 0 || nx >= w) continue;

                    i32 ni = (ny * w + nx) * 4;
                    f32 nr = src[ni], ng = src[ni + 1], nb = src[ni + 2];

                    f32 spatial_dist = static_cast<f32>(dx * dx + dy * dy);
                    f32 color_dist = (nr - cr) * (nr - cr) +
                                     (ng - cg) * (ng - cg) +
                                     (nb - cb) * (nb - cb);

                    f32 weight = std::exp(-spatial_dist * inv_2ss - color_dist * inv_2sc);
                    sum_r += nr * weight;
                    sum_g += ng * weight;
                    sum_b += nb * weight;
                    sum_w += weight;
                }
            }

            i32 oi = (y * w + x) * 4;
            if (sum_w > 0.0f) {
                dst[oi + 0] = sum_r / sum_w;
                dst[oi + 1] = sum_g / sum_w;
                dst[oi + 2] = sum_b / sum_w;
            } else {
                dst[oi + 0] = cr;
                dst[oi + 1] = cg;
                dst[oi + 2] = cb;
            }
            dst[oi + 3] = src[ci + 3]; // preserve alpha
        }
    }
}

// ---- Non-Local Means ----
void nlm_denoise(const std::vector<f32>& src, std::vector<f32>& dst,
                 i32 w, i32 h, const DenoiseParams& params) {
    i32 half_search = params.search_window / 2;
    i32 half_patch = params.patch_size / 2;
    // h parameter controls decay: higher = more smoothing
    // Scale strength from user range (0-100) to internal (0-1 range pixel values)
    f32 h_param = params.strength / 255.0f;
    f32 inv_h2 = 1.0f / (h_param * h_param + 1e-10f);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 sum_r = 0, sum_g = 0, sum_b = 0, sum_w = 0;

            for (i32 sy = -half_search; sy <= half_search; ++sy) {
                i32 cy = y + sy;
                if (cy < 0 || cy >= h) continue;
                for (i32 sx = -half_search; sx <= half_search; ++sx) {
                    i32 cx = x + sx;
                    if (cx < 0 || cx >= w) continue;

                    // Compute patch distance
                    f32 patch_dist = 0.0f;
                    i32 count = 0;
                    for (i32 py = -half_patch; py <= half_patch; ++py) {
                        i32 y1 = y + py, y2 = cy + py;
                        if (y1 < 0 || y1 >= h || y2 < 0 || y2 >= h) continue;
                        for (i32 px = -half_patch; px <= half_patch; ++px) {
                            i32 x1 = x + px, x2 = cx + px;
                            if (x1 < 0 || x1 >= w || x2 < 0 || x2 >= w) continue;

                            i32 i1 = (y1 * w + x1) * 4;
                            i32 i2 = (y2 * w + x2) * 4;
                            f32 dr = src[i1] - src[i2];
                            f32 dg = src[i1 + 1] - src[i2 + 1];
                            f32 db = src[i1 + 2] - src[i2 + 2];
                            patch_dist += dr * dr + dg * dg + db * db;
                            ++count;
                        }
                    }

                    if (count > 0) patch_dist /= static_cast<f32>(count);
                    f32 weight = std::exp(-patch_dist * inv_h2);

                    i32 ci = (cy * w + cx) * 4;
                    sum_r += src[ci + 0] * weight;
                    sum_g += src[ci + 1] * weight;
                    sum_b += src[ci + 2] * weight;
                    sum_w += weight;
                }
            }

            i32 oi = (y * w + x) * 4;
            if (sum_w > 0.0f) {
                dst[oi + 0] = sum_r / sum_w;
                dst[oi + 1] = sum_g / sum_w;
                dst[oi + 2] = sum_b / sum_w;
            } else {
                i32 si = (y * w + x) * 4;
                dst[oi + 0] = src[si + 0];
                dst[oi + 1] = src[si + 1];
                dst[oi + 2] = src[si + 2];
            }
            dst[oi + 3] = src[(y * w + x) * 4 + 3];
        }
    }
}

// ---- Wavelet (Haar) denoising ----
// 1D Haar forward transform in-place
void haar_forward(std::vector<f32>& data, i32 n) {
    std::vector<f32> tmp(n);
    i32 half = n / 2;
    for (i32 i = 0; i < half; ++i) {
        tmp[i]        = (data[2 * i] + data[2 * i + 1]) * 0.5f;
        tmp[half + i] = (data[2 * i] - data[2 * i + 1]) * 0.5f;
    }
    for (i32 i = 0; i < n; ++i) data[i] = tmp[i];
}

// 1D Haar inverse transform in-place
void haar_inverse(std::vector<f32>& data, i32 n) {
    std::vector<f32> tmp(n);
    i32 half = n / 2;
    for (i32 i = 0; i < half; ++i) {
        tmp[2 * i]     = data[i] + data[half + i];
        tmp[2 * i + 1] = data[i] - data[half + i];
    }
    for (i32 i = 0; i < n; ++i) data[i] = tmp[i];
}

// Soft threshold
inline f32 soft_threshold(f32 v, f32 t) {
    if (v > t) return v - t;
    if (v < -t) return v + t;
    return 0.0f;
}

void wavelet_denoise_channel(std::vector<f32>& channel, i32 w, i32 h,
                             f32 threshold, i32 levels) {
    // Row transforms
    for (i32 level = 0; level < levels; ++level) {
        i32 cw = w >> level;
        i32 ch = h >> level;
        if (cw < 2 || ch < 2) break;

        // Transform rows
        std::vector<f32> row_buf(cw);
        for (i32 y = 0; y < ch; ++y) {
            for (i32 x = 0; x < cw; ++x) row_buf[x] = channel[y * w + x];
            haar_forward(row_buf, cw);
            for (i32 x = 0; x < cw; ++x) channel[y * w + x] = row_buf[x];
        }

        // Transform columns
        std::vector<f32> col_buf(ch);
        for (i32 x = 0; x < cw; ++x) {
            for (i32 y = 0; y < ch; ++y) col_buf[y] = channel[y * w + x];
            haar_forward(col_buf, ch);
            for (i32 y = 0; y < ch; ++y) channel[y * w + x] = col_buf[y];
        }
    }

    // Soft-threshold detail coefficients (skip the top-left approximation)
    i32 approx_w = w >> levels;
    i32 approx_h = h >> levels;
    if (approx_w < 1) approx_w = 1;
    if (approx_h < 1) approx_h = 1;
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (x < approx_w && y < approx_h) continue;
            channel[y * w + x] = soft_threshold(channel[y * w + x], threshold);
        }
    }

    // Inverse transforms
    for (i32 level = levels - 1; level >= 0; --level) {
        i32 cw = w >> level;
        i32 ch = h >> level;
        if (cw < 2 || ch < 2) continue;

        // Inverse columns
        std::vector<f32> col_buf(ch);
        for (i32 x = 0; x < cw; ++x) {
            for (i32 y = 0; y < ch; ++y) col_buf[y] = channel[y * w + x];
            haar_inverse(col_buf, ch);
            for (i32 y = 0; y < ch; ++y) channel[y * w + x] = col_buf[y];
        }

        // Inverse rows
        std::vector<f32> row_buf(cw);
        for (i32 y = 0; y < ch; ++y) {
            for (i32 x = 0; x < cw; ++x) row_buf[x] = channel[y * w + x];
            haar_inverse(row_buf, cw);
            for (i32 x = 0; x < cw; ++x) channel[y * w + x] = row_buf[x];
        }
    }
}

void wavelet_denoise(const std::vector<f32>& src, std::vector<f32>& dst,
                     i32 w, i32 h, f32 strength) {
    // Wavelet needs power-of-2 dimensions; work on each channel separately
    f32 threshold = strength / 255.0f;
    i32 levels = 3;

    // Process R, G, B channels independently
    for (i32 c = 0; c < 3; ++c) {
        std::vector<f32> channel(w * h);
        for (i32 i = 0; i < w * h; ++i) channel[i] = src[i * 4 + c];
        wavelet_denoise_channel(channel, w, h, threshold, levels);
        for (i32 i = 0; i < w * h; ++i) dst[i * 4 + c] = channel[i];
    }
    // Copy alpha
    for (i32 i = 0; i < w * h; ++i) dst[i * 4 + 3] = src[i * 4 + 3];
}

} // anonymous namespace

Result<std::shared_ptr<img::Image>> denoise(
    const img::Image& input,
    const DenoiseParams& params,
    CancelTokenPtr cancel) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("denoise: empty image", "ai");

    i32 w = input.width(), h = input.height();
    auto src = to_float_buffer(input);
    std::vector<f32> dst(src.size());

    if (cancel && cancel->is_cancelled())
        return Status::cancelled("denoise cancelled", "ai");

    switch (params.method) {
    case DenoiseMethod::Bilateral: {
        f32 sigma_spatial = params.strength * 0.3f;
        f32 sigma_color = (1.0f - params.detail_preservation) * 0.5f + 0.01f;
        bilateral_filter(src, dst, w, h, sigma_spatial, sigma_color);
        break;
    }
    case DenoiseMethod::NonLocalMeans: {
        nlm_denoise(src, dst, w, h, params);
        break;
    }
    case DenoiseMethod::Wavelet: {
        wavelet_denoise(src, dst, w, h, params.strength);
        break;
    }
    case DenoiseMethod::Temporal:
        // Temporal requires multiple frames; fall back to NLM for single frame
        nlm_denoise(src, dst, w, h, params);
        break;
    }

    // Blend with original based on detail_preservation
    f32 mix = 1.0f - params.detail_preservation;
    for (i32 i = 0; i < w * h * 4; ++i) {
        dst[i] = src[i] * (1.0f - mix) + dst[i] * mix;
    }

    if (cancel) cancel->report_progress(1.0f);
    return from_float_buffer(dst, w, h, input.format());
}

Result<std::shared_ptr<img::Image>> denoise_temporal(
    const std::vector<std::shared_ptr<img::Image>>& frames,
    i32 target_frame_index,
    f32 strength,
    CancelTokenPtr cancel) {

    if (frames.empty())
        return Status::invalid_argument("denoise_temporal: no frames", "ai");
    if (target_frame_index < 0 || target_frame_index >= static_cast<i32>(frames.size()))
        return Status::invalid_argument("denoise_temporal: target index out of range", "ai");

    auto& target = *frames[target_frame_index];
    i32 w = target.width(), h = target.height();
    auto target_buf = to_float_buffer(target);

    // Accumulate weighted average across frames
    std::vector<f32> accum(w * h * 4, 0.0f);
    std::vector<f32> weights(w * h, 0.0f);
    f32 h_param = strength / 255.0f;
    f32 inv_h2 = 1.0f / (h_param * h_param + 1e-10f);

    for (i32 fi = 0; fi < static_cast<i32>(frames.size()); ++fi) {
        if (cancel && cancel->is_cancelled())
            return Status::cancelled("denoise_temporal cancelled", "ai");

        auto& frame = *frames[fi];
        if (frame.width() != w || frame.height() != h) continue;

        auto frame_buf = to_float_buffer(frame);

        // Weight each pixel by similarity to target frame
        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                i32 idx = (y * w + x) * 4;
                f32 dr = frame_buf[idx] - target_buf[idx];
                f32 dg = frame_buf[idx + 1] - target_buf[idx + 1];
                f32 db = frame_buf[idx + 2] - target_buf[idx + 2];
                f32 dist = dr * dr + dg * dg + db * db;
                f32 weight = std::exp(-dist * inv_h2);

                accum[idx + 0] += frame_buf[idx + 0] * weight;
                accum[idx + 1] += frame_buf[idx + 1] * weight;
                accum[idx + 2] += frame_buf[idx + 2] * weight;
                accum[idx + 3] += frame_buf[idx + 3] * weight;
                weights[y * w + x] += weight;
            }
        }
    }

    // Normalize
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32 idx = (y * w + x) * 4;
            f32 wt = weights[y * w + x];
            if (wt > 0.0f) {
                accum[idx + 0] /= wt;
                accum[idx + 1] /= wt;
                accum[idx + 2] /= wt;
                accum[idx + 3] /= wt;
            } else {
                accum[idx + 0] = target_buf[idx + 0];
                accum[idx + 1] = target_buf[idx + 1];
                accum[idx + 2] = target_buf[idx + 2];
                accum[idx + 3] = target_buf[idx + 3];
            }
        }
    }

    if (cancel) cancel->report_progress(1.0f);
    return from_float_buffer(accum, w, h, target.format());
}

f32 estimate_noise(const img::Image& image) {
    // Robust noise estimation using Median Absolute Deviation of Laplacian
    // sigma = MAD(Laplacian) * 1.4826 / sqrt(20/6)
    i32 w = image.width(), h = image.height();
    if (w < 3 || h < 3) return 0.0f;

    auto buf = to_float_buffer(image);
    std::vector<f32> laplacian_vals;
    laplacian_vals.reserve((w - 2) * (h - 2));

    // Compute Laplacian on luminance channel
    for (i32 y = 1; y < h - 1; ++y) {
        for (i32 x = 1; x < w - 1; ++x) {
            auto lum = [&](i32 px, i32 py) {
                i32 idx = (py * w + px) * 4;
                return luminance(buf[idx], buf[idx + 1], buf[idx + 2]);
            };
            // 3x3 Laplacian kernel: [0 1 0; 1 -4 1; 0 1 0]
            f32 lap = lum(x - 1, y) + lum(x + 1, y) +
                      lum(x, y - 1) + lum(x, y + 1) -
                      4.0f * lum(x, y);
            laplacian_vals.push_back(std::abs(lap));
        }
    }

    if (laplacian_vals.empty()) return 0.0f;

    // Compute median
    auto mid = laplacian_vals.begin() + laplacian_vals.size() / 2;
    std::nth_element(laplacian_vals.begin(), mid, laplacian_vals.end());
    f32 median = *mid;

    // sigma = median * 1.4826 / sqrt(20/6)
    // sqrt(20/6) ≈ 1.8257
    f32 sigma = median * 1.4826f / 1.8257f;
    return sigma;
}

} // namespace hola::ai
