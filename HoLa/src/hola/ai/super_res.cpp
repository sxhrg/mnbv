#include "hola/ai/super_res.h"
#include "hola/img/convert.h"
#include "hola/img/resize.h"
#include "hola/img/filter.h"
#include <cmath>
#include <algorithm>
#include <vector>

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

// Bicubic upscale using img::resize with Lanczos3, then unsharp mask
Result<std::shared_ptr<img::Image>> bicubic_upscale(
    const img::Image& input, i32 scale, f32 sharpness) {

    i32 new_w = input.width() * scale;
    i32 new_h = input.height() * scale;

    img::ResizeParams rp;
    rp.dst_width = new_w;
    rp.dst_height = new_h;
    rp.filter = img::FilterMode::Lanczos3;
    auto resized = img::resize(input, rp);
    if (!resized.ok()) return resized.error();

    if (sharpness > 0.01f) {
        f32 sigma = static_cast<f32>(scale) * 0.4f;
        f32 amount = sharpness * 0.8f;
        auto sharpened = img::unsharp_mask(*resized.value(), sigma, amount, 0.0f);
        if (!sharpened.ok()) return sharpened.error();
        return sharpened;
    }

    return resized;
}

// Simple bilateral filter for pre-denoise
void bilateral_denoise(std::vector<FloatPixel>& pixels, i32 w, i32 h, f32 strength) {
    if (strength < 0.01f) return;
    i32 radius = 2;
    f32 sigma_s = 2.0f;
    f32 sigma_c = strength * 0.3f;
    f32 inv_2ss = 1.0f / (2.0f * sigma_s * sigma_s);
    f32 inv_2sc = 1.0f / (2.0f * sigma_c * sigma_c);

    std::vector<FloatPixel> tmp(pixels.size());
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 sum_r = 0, sum_g = 0, sum_b = 0, sum_w = 0;
            auto& cp = pixels[y * w + x];
            for (i32 dy = -radius; dy <= radius; ++dy) {
                i32 ny = y + dy;
                if (ny < 0 || ny >= h) continue;
                for (i32 dx = -radius; dx <= radius; ++dx) {
                    i32 nx = x + dx;
                    if (nx < 0 || nx >= w) continue;
                    auto& np = pixels[ny * w + nx];
                    f32 sd = static_cast<f32>(dx * dx + dy * dy);
                    f32 cd = (np.r - cp.r) * (np.r - cp.r) +
                             (np.g - cp.g) * (np.g - cp.g) +
                             (np.b - cp.b) * (np.b - cp.b);
                    f32 weight = std::exp(-sd * inv_2ss - cd * inv_2sc);
                    sum_r += np.r * weight;
                    sum_g += np.g * weight;
                    sum_b += np.b * weight;
                    sum_w += weight;
                }
            }
            auto& tp = tmp[y * w + x];
            if (sum_w > 0.0f) {
                tp.r = sum_r / sum_w;
                tp.g = sum_g / sum_w;
                tp.b = sum_b / sum_w;
            } else {
                tp.r = cp.r; tp.g = cp.g; tp.b = cp.b;
            }
            tp.a = cp.a;
        }
    }
    pixels = std::move(tmp);
}

// Edge-directed upscale: bicubic base + gradient-directed refinement
Result<std::shared_ptr<img::Image>> edge_directed_upscale(
    const img::Image& input, i32 scale, f32 sharpness) {

    // Step 1: bicubic upscale as initial estimate
    auto base_result = bicubic_upscale(input, scale, 0.0f);
    if (!base_result.ok()) return base_result.error();

    i32 new_w = input.width() * scale;
    i32 new_h = input.height() * scale;
    auto pixels = to_float_pixels(*base_result.value());

    // Step 2: compute gradient direction at each pixel
    // Step 3: along edges, interpolate along the edge direction
    std::vector<FloatPixel> output(pixels);

    for (i32 y = 1; y < new_h - 1; ++y) {
        for (i32 x = 1; x < new_w - 1; ++x) {
            // Sobel gradients on luminance
            f32 lum_tl = luminance(pixels[(y-1)*new_w+(x-1)].r, pixels[(y-1)*new_w+(x-1)].g, pixels[(y-1)*new_w+(x-1)].b);
            f32 lum_tc = luminance(pixels[(y-1)*new_w+x].r, pixels[(y-1)*new_w+x].g, pixels[(y-1)*new_w+x].b);
            f32 lum_tr = luminance(pixels[(y-1)*new_w+(x+1)].r, pixels[(y-1)*new_w+(x+1)].g, pixels[(y-1)*new_w+(x+1)].b);
            f32 lum_ml = luminance(pixels[y*new_w+(x-1)].r, pixels[y*new_w+(x-1)].g, pixels[y*new_w+(x-1)].b);
            f32 lum_mr = luminance(pixels[y*new_w+(x+1)].r, pixels[y*new_w+(x+1)].g, pixels[y*new_w+(x+1)].b);
            f32 lum_bl = luminance(pixels[(y+1)*new_w+(x-1)].r, pixels[(y+1)*new_w+(x-1)].g, pixels[(y+1)*new_w+(x-1)].b);
            f32 lum_bc = luminance(pixels[(y+1)*new_w+x].r, pixels[(y+1)*new_w+x].g, pixels[(y+1)*new_w+x].b);
            f32 lum_br = luminance(pixels[(y+1)*new_w+(x+1)].r, pixels[(y+1)*new_w+(x+1)].g, pixels[(y+1)*new_w+(x+1)].b);

            f32 gx = -lum_tl + lum_tr - 2.0f * lum_ml + 2.0f * lum_mr - lum_bl + lum_br;
            f32 gy = -lum_tl - 2.0f * lum_tc - lum_tr + lum_bl + 2.0f * lum_bc + lum_br;

            f32 grad_mag = std::sqrt(gx * gx + gy * gy);

            // Only refine near edges
            if (grad_mag > 0.05f) {
                // Edge direction is perpendicular to gradient
                // Interpolate along edge direction (parallel to edge)
                f32 edge_dx = -gy;
                f32 edge_dy = gx;
                f32 len = std::sqrt(edge_dx * edge_dx + edge_dy * edge_dy);
                if (len > 1e-6f) {
                    edge_dx /= len;
                    edge_dy /= len;
                }

                // Sample along edge direction
                i32 sx1 = x + static_cast<i32>(std::round(edge_dx));
                i32 sy1 = y + static_cast<i32>(std::round(edge_dy));
                i32 sx2 = x - static_cast<i32>(std::round(edge_dx));
                i32 sy2 = y - static_cast<i32>(std::round(edge_dy));

                sx1 = std::clamp(sx1, 0, new_w - 1);
                sy1 = std::clamp(sy1, 0, new_h - 1);
                sx2 = std::clamp(sx2, 0, new_w - 1);
                sy2 = std::clamp(sy2, 0, new_h - 1);

                auto& p1 = pixels[sy1 * new_w + sx1];
                auto& p2 = pixels[sy2 * new_w + sx2];
                auto& pc = pixels[y * new_w + x];

                // Blend: weight edge-directed interpolation by gradient magnitude
                f32 edge_weight = std::min(grad_mag * 2.0f, 0.5f) * sharpness;
                f32 avg_r = (p1.r + p2.r) * 0.5f;
                f32 avg_g = (p1.g + p2.g) * 0.5f;
                f32 avg_b = (p1.b + p2.b) * 0.5f;

                output[y * new_w + x].r = pc.r * (1.0f - edge_weight) + avg_r * edge_weight;
                output[y * new_w + x].g = pc.g * (1.0f - edge_weight) + avg_g * edge_weight;
                output[y * new_w + x].b = pc.b * (1.0f - edge_weight) + avg_b * edge_weight;
            }
        }
    }

    // Apply sharpening
    auto result = from_float_pixels(output, new_w, new_h, input.format());
    if (!result.ok()) return result.error();

    if (sharpness > 0.1f) {
        f32 sigma = static_cast<f32>(scale) * 0.3f;
        f32 amount = sharpness * 0.5f;
        auto sharpened = img::unsharp_mask(*result.value(), sigma, amount, 0.0f);
        if (!sharpened.ok()) return sharpened.error();
        return sharpened;
    }

    return result;
}

// Detail-preserving upscale
Result<std::shared_ptr<img::Image>> detail_preserving_upscale(
    const img::Image& input, i32 scale, f32 sharpness, f32 denoise_strength) {

    i32 w = input.width(), h = input.height();
    auto pixels = to_float_pixels(input);

    // Step 1: optional denoise (bilateral filter)
    if (denoise_strength > 0.01f) {
        bilateral_denoise(pixels, w, h, denoise_strength);
    }

    // Step 2: separate into base (low-freq) and detail (high-freq) layers
    // Base = gaussian blur of input
    std::vector<FloatPixel> base(pixels.size());
    i32 blur_radius = 2;
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 sum_r = 0, sum_g = 0, sum_b = 0, sum_w = 0;
            for (i32 dy = -blur_radius; dy <= blur_radius; ++dy) {
                i32 ny = std::clamp(y + dy, 0, h - 1);
                for (i32 dx = -blur_radius; dx <= blur_radius; ++dx) {
                    i32 nx = std::clamp(x + dx, 0, w - 1);
                    f32 dist = static_cast<f32>(dx * dx + dy * dy);
                    f32 weight = std::exp(-dist * 0.25f);
                    auto& np = pixels[ny * w + nx];
                    sum_r += np.r * weight;
                    sum_g += np.g * weight;
                    sum_b += np.b * weight;
                    sum_w += weight;
                }
            }
            auto& bp = base[y * w + x];
            bp.r = sum_r / sum_w;
            bp.g = sum_g / sum_w;
            bp.b = sum_b / sum_w;
            bp.a = pixels[y * w + x].a;
        }
    }

    // Detail = original - base
    std::vector<FloatPixel> detail(pixels.size());
    for (i32 i = 0; i < w * h; ++i) {
        detail[i].r = pixels[i].r - base[i].r;
        detail[i].g = pixels[i].g - base[i].g;
        detail[i].b = pixels[i].b - base[i].b;
        detail[i].a = 0.0f;
    }

    // Step 3: upscale base with bicubic
    auto base_img = from_float_pixels(base, w, h, input.format());
    if (!base_img.ok()) return base_img.error();

    img::ResizeParams rp;
    rp.dst_width = w * scale;
    rp.dst_height = h * scale;
    rp.filter = img::FilterMode::Lanczos3;
    auto base_up = img::resize(*base_img.value(), rp);
    if (!base_up.ok()) return base_up.error();

    // Step 4: upscale detail with nearest-neighbor (preserves sharpness)
    auto detail_img = from_float_pixels(detail, w, h, input.format());
    if (!detail_img.ok()) return detail_img.error();

    img::ResizeParams rp_nn;
    rp_nn.dst_width = w * scale;
    rp_nn.dst_height = h * scale;
    rp_nn.filter = img::FilterMode::Nearest;
    auto detail_up = img::resize(*detail_img.value(), rp_nn);
    if (!detail_up.ok()) return detail_up.error();

    // Step 5: recombine with sharpness-controlled blending
    i32 nw = w * scale, nh = h * scale;
    auto base_pixels = to_float_pixels(*base_up.value());
    auto detail_pixels = to_float_pixels(*detail_up.value());

    // Compute edge map for adaptive sharpening
    std::vector<f32> edge_strength(nw * nh, 0.0f);
    for (i32 y = 1; y < nh - 1; ++y) {
        for (i32 x = 1; x < nw - 1; ++x) {
            auto& pc = base_pixels[y * nw + x];
            auto& pl = base_pixels[y * nw + (x - 1)];
            auto& pr = base_pixels[y * nw + (x + 1)];
            auto& pt = base_pixels[(y - 1) * nw + x];
            auto& pb = base_pixels[(y + 1) * nw + x];
            f32 lc = luminance(pc.r, pc.g, pc.b);
            f32 gx = luminance(pr.r, pr.g, pr.b) - luminance(pl.r, pl.g, pl.b);
            f32 gy = luminance(pb.r, pb.g, pb.b) - luminance(pt.r, pt.g, pt.b);
            edge_strength[y * nw + x] = std::sqrt(gx * gx + gy * gy);
        }
    }

    // Recombine: stronger detail in flat areas, weaker near edges to avoid halos
    f32 detail_scale = 1.0f + sharpness * 2.0f;
    std::vector<FloatPixel> output(nw * nh);
    for (i32 i = 0; i < nw * nh; ++i) {
        f32 edge = std::min(edge_strength[i] * 5.0f, 1.0f);
        // Reduce detail addition near edges
        f32 local_detail_scale = detail_scale * (1.0f - edge * 0.7f);

        output[i].r = clampf(base_pixels[i].r + detail_pixels[i].r * local_detail_scale);
        output[i].g = clampf(base_pixels[i].g + detail_pixels[i].g * local_detail_scale);
        output[i].b = clampf(base_pixels[i].b + detail_pixels[i].b * local_detail_scale);
        output[i].a = base_pixels[i].a;
    }

    return from_float_pixels(output, nw, nh, input.format());
}

} // anonymous namespace

// ---- super_resolve ----
Result<std::shared_ptr<img::Image>> super_resolve(
    const img::Image& input,
    const SuperResParams& params,
    CancelTokenPtr cancel) {

    if (input.width() <= 0 || input.height() <= 0)
        return Status::invalid_argument("super_resolve: empty image", "ai");
    if (params.scale_factor < 2 || params.scale_factor > 4)
        return Status::invalid_argument("super_resolve: scale_factor must be 2-4", "ai");

    if (cancel && cancel->is_cancelled())
        return Status::cancelled("super_resolve cancelled", "ai");

    Result<std::shared_ptr<img::Image>> result =
        Status::internal("super_resolve: unknown method", "ai");

    switch (params.method) {
    case SuperResMethod::Bicubic:
        result = bicubic_upscale(input, params.scale_factor, params.sharpness);
        break;
    case SuperResMethod::EdgeDirected:
        result = edge_directed_upscale(input, params.scale_factor, params.sharpness);
        break;
    case SuperResMethod::DetailPreserving:
        result = detail_preserving_upscale(input, params.scale_factor,
                                           params.sharpness, params.denoise);
        break;
    }

    if (cancel) cancel->report_progress(1.0f);
    return result;
}

// ---- upscale_2x ----
Result<std::shared_ptr<img::Image>> upscale_2x(const img::Image& input) {
    SuperResParams params;
    params.scale_factor = 2;
    params.method = SuperResMethod::DetailPreserving;
    params.sharpness = 0.5f;
    params.denoise = 0.05f;
    return super_resolve(input, params);
}

// ---- upscale_4x (two passes of 2x) ----
Result<std::shared_ptr<img::Image>> upscale_4x(const img::Image& input) {
    auto first = upscale_2x(input);
    if (!first.ok()) return first.error();
    return upscale_2x(*first.value());
}

} // namespace hola::ai
