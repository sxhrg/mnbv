#include "hola/video/optical_flow.h"
#include "hola/img/pixel.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace hola::video {

// ---- FlowField implementation ----

std::shared_ptr<FlowField> FlowField::create(i32 width, i32 height) {
    if (width <= 0 || height <= 0) return nullptr;
    auto ff = std::shared_ptr<FlowField>(new FlowField());
    ff->width_ = width;
    ff->height_ = height;
    ff->data_.resize(static_cast<size_t>(width) * height * 2, 0.0f);
    return ff;
}

algo::Vec2 FlowField::at(i32 x, i32 y) const {
    if (x < 0 || x >= width_ || y < 0 || y >= height_)
        return algo::Vec2(0.0f, 0.0f);
    size_t idx = (static_cast<size_t>(y) * width_ + x) * 2;
    return algo::Vec2(data_[idx], data_[idx + 1]);
}

void FlowField::set(i32 x, i32 y, algo::Vec2 flow) {
    if (x < 0 || x >= width_ || y < 0 || y >= height_) return;
    size_t idx = (static_cast<size_t>(y) * width_ + x) * 2;
    data_[idx] = flow.x;
    data_[idx + 1] = flow.y;
}

algo::Vec2 FlowField::sample(f32 x, f32 y) const {
    i32 x0 = static_cast<i32>(std::floor(x));
    i32 y0 = static_cast<i32>(std::floor(y));
    i32 x1 = x0 + 1;
    i32 y1 = y0 + 1;

    f32 fx = x - static_cast<f32>(x0);
    f32 fy = y - static_cast<f32>(y0);

    auto v00 = at(x0, y0);
    auto v10 = at(x1, y0);
    auto v01 = at(x0, y1);
    auto v11 = at(x1, y1);

    f32 w00 = (1.0f - fx) * (1.0f - fy);
    f32 w10 = fx * (1.0f - fy);
    f32 w01 = (1.0f - fx) * fy;
    f32 w11 = fx * fy;

    return algo::Vec2(
        v00.x * w00 + v10.x * w10 + v01.x * w01 + v11.x * w11,
        v00.y * w00 + v10.y * w10 + v01.y * w01 + v11.y * w11);
}

std::shared_ptr<img::Image> FlowField::to_magnitude_image() const {
    auto result = img::Image::create(width_, height_, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();

    f32 max_mag = 0.0f;
    for (i32 y = 0; y < height_; ++y) {
        for (i32 x = 0; x < width_; ++x) {
            auto v = at(x, y);
            f32 mag = v.length();
            if (mag > max_mag) max_mag = mag;
        }
    }

    f32 scale = (max_mag > 0.0f) ? 255.0f / max_mag : 0.0f;

    for (i32 y = 0; y < height_; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < width_; ++x) {
            auto v = at(x, y);
            f32 mag = v.length();
            u8 val = static_cast<u8>(algo::clamp(mag * scale, 0.0f, 255.0f));
            u8* p = row + x * 4;
            p[0] = val; p[1] = val; p[2] = val; p[3] = 255;
        }
    }
    return img;
}

// HSV to RGB helper (h in [0,360), s,v in [0,1])
static void hsv_to_rgb(f32 h, f32 s, f32 v, u8& r, u8& g, u8& b) {
    f32 c = v * s;
    f32 hp = h / 60.0f;
    f32 x = c * (1.0f - std::abs(std::fmod(hp, 2.0f) - 1.0f));
    f32 r1 = 0, g1 = 0, b1 = 0;

    if (hp < 1)      { r1 = c; g1 = x; }
    else if (hp < 2) { r1 = x; g1 = c; }
    else if (hp < 3) { g1 = c; b1 = x; }
    else if (hp < 4) { g1 = x; b1 = c; }
    else if (hp < 5) { r1 = x; b1 = c; }
    else              { r1 = c; b1 = x; }

    f32 m = v - c;
    r = static_cast<u8>(algo::clamp((r1 + m) * 255.0f, 0.0f, 255.0f));
    g = static_cast<u8>(algo::clamp((g1 + m) * 255.0f, 0.0f, 255.0f));
    b = static_cast<u8>(algo::clamp((b1 + m) * 255.0f, 0.0f, 255.0f));
}

std::shared_ptr<img::Image> FlowField::to_color_image() const {
    auto result = img::Image::create(width_, height_, PixelFormat::RGBA8);
    if (!result.ok()) return nullptr;
    auto img = result.value();

    f32 max_mag = 0.0f;
    for (i32 y = 0; y < height_; ++y)
        for (i32 x = 0; x < width_; ++x) {
            f32 mag = at(x, y).length();
            if (mag > max_mag) max_mag = mag;
        }

    for (i32 y = 0; y < height_; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < width_; ++x) {
            auto v = at(x, y);
            f32 mag = v.length();
            f32 angle = std::atan2(v.y, v.x); // [-pi, pi]
            f32 hue = algo::wrap(angle * 180.0f / algo::pi_f + 180.0f, 0.0f, 360.0f);
            f32 val = (max_mag > 0.0f) ? mag / max_mag : 0.0f;

            u8* p = row + x * 4;
            hsv_to_rgb(hue, 1.0f, val, p[0], p[1], p[2]);
            p[3] = 255;
        }
    }
    return img;
}

std::shared_ptr<FlowField> FlowField::scale(i32 new_width, i32 new_height) const {
    if (new_width <= 0 || new_height <= 0) return nullptr;
    auto out = FlowField::create(new_width, new_height);
    if (!out) return nullptr;

    f32 sx = static_cast<f32>(width_) / static_cast<f32>(new_width);
    f32 sy = static_cast<f32>(height_) / static_cast<f32>(new_height);
    f32 scale_x = static_cast<f32>(new_width) / static_cast<f32>(width_);
    f32 scale_y = static_cast<f32>(new_height) / static_cast<f32>(height_);

    for (i32 y = 0; y < new_height; ++y) {
        for (i32 x = 0; x < new_width; ++x) {
            f32 src_x = (static_cast<f32>(x) + 0.5f) * sx - 0.5f;
            f32 src_y = (static_cast<f32>(y) + 0.5f) * sy - 0.5f;
            auto v = sample(src_x, src_y);
            // Scale the flow vectors proportionally
            out->set(x, y, algo::Vec2(v.x * scale_x, v.y * scale_y));
        }
    }
    return out;
}

// ---- Internal helpers for optical flow computation ----

// Convert image to single-channel float grayscale
static std::vector<f32> to_grayscale_float(const img::Image& img) {
    i32 w = img.width();
    i32 h = img.height();
    const auto& info = img.format_info();
    std::vector<f32> gray(static_cast<size_t>(w) * h);

    for (i32 y = 0; y < h; ++y) {
        const u8* row = img.row(y);
        for (i32 x = 0; x < w; ++x) {
            f32 val = 0.0f;
            if (info.is_float && info.bits_per_channel == 32) {
                const f32* fp = reinterpret_cast<const f32*>(row) + x * info.channels;
                if (info.channels >= 3)
                    val = 0.299f * fp[0] + 0.587f * fp[1] + 0.114f * fp[2];
                else
                    val = fp[0];
            } else {
                const u8* p = row + x * info.bytes_per_pixel;
                if (info.channels >= 3)
                    val = (0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]) / 255.0f;
                else
                    val = static_cast<f32>(p[0]) / 255.0f;
            }
            gray[static_cast<size_t>(y) * w + x] = val;
        }
    }
    return gray;
}

// Downsample a grayscale image by 2x with Gaussian-like averaging
static std::vector<f32> downsample_2x(const std::vector<f32>& src, i32 w, i32 h, i32& out_w, i32& out_h) {
    out_w = std::max(w / 2, 1);
    out_h = std::max(h / 2, 1);
    std::vector<f32> dst(static_cast<size_t>(out_w) * out_h);

    for (i32 y = 0; y < out_h; ++y) {
        for (i32 x = 0; x < out_w; ++x) {
            i32 sx = x * 2;
            i32 sy = y * 2;
            f32 sum = 0.0f;
            i32 count = 0;
            for (i32 dy = 0; dy < 2; ++dy) {
                for (i32 dx = 0; dx < 2; ++dx) {
                    i32 px = algo::clamp(sx + dx, 0, w - 1);
                    i32 py = algo::clamp(sy + dy, 0, h - 1);
                    sum += src[static_cast<size_t>(py) * w + px];
                    ++count;
                }
            }
            dst[static_cast<size_t>(y) * out_w + x] = sum / static_cast<f32>(count);
        }
    }
    return dst;
}

// Sample grayscale image with bilinear interpolation
static f32 sample_gray(const std::vector<f32>& img, i32 w, i32 h, f32 x, f32 y) {
    i32 x0 = static_cast<i32>(std::floor(x));
    i32 y0 = static_cast<i32>(std::floor(y));
    i32 x1 = x0 + 1;
    i32 y1 = y0 + 1;
    f32 fx = x - static_cast<f32>(x0);
    f32 fy = y - static_cast<f32>(y0);

    x0 = algo::clamp(x0, 0, w - 1);
    x1 = algo::clamp(x1, 0, w - 1);
    y0 = algo::clamp(y0, 0, h - 1);
    y1 = algo::clamp(y1, 0, h - 1);

    f32 v00 = img[static_cast<size_t>(y0) * w + x0];
    f32 v10 = img[static_cast<size_t>(y0) * w + x1];
    f32 v01 = img[static_cast<size_t>(y1) * w + x0];
    f32 v11 = img[static_cast<size_t>(y1) * w + x1];

    return v00 * (1 - fx) * (1 - fy) + v10 * fx * (1 - fy)
         + v01 * (1 - fx) * fy + v11 * fx * fy;
}

// Gaussian blur a flow field (for regularization)
static void blur_flow(std::shared_ptr<FlowField>& flow, i32 radius) {
    if (radius <= 0) return;
    i32 w = flow->width();
    i32 h = flow->height();
    auto tmp = FlowField::create(w, h);

    // Horizontal pass
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 sx = 0, sy = 0, sw = 0;
            for (i32 k = -radius; k <= radius; ++k) {
                i32 nx = algo::clamp(x + k, 0, w - 1);
                f32 wt = 1.0f; // box filter for simplicity
                auto v = flow->at(nx, y);
                sx += v.x * wt;
                sy += v.y * wt;
                sw += wt;
            }
            tmp->set(x, y, algo::Vec2(sx / sw, sy / sw));
        }
    }

    // Vertical pass
    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            f32 sx = 0, sy = 0, sw = 0;
            for (i32 k = -radius; k <= radius; ++k) {
                i32 ny = algo::clamp(y + k, 0, h - 1);
                f32 wt = 1.0f;
                auto v = tmp->at(x, ny);
                sx += v.x * wt;
                sy += v.y * wt;
                sw += wt;
            }
            flow->set(x, y, algo::Vec2(sx / sw, sy / sw));
        }
    }
}

// ---- Main optical flow computation ----

Result<std::shared_ptr<FlowField>> compute_optical_flow(
    const img::Image& prev,
    const img::Image& next,
    const OpticalFlowParams& params)
{
    if (prev.width() != next.width() || prev.height() != next.height())
        return Status::invalid_argument("Images must have same dimensions", "video.optical_flow");

    i32 w = prev.width();
    i32 h = prev.height();

    if (w <= 0 || h <= 0)
        return Status::invalid_argument("Images must have positive dimensions", "video.optical_flow");

    // Convert to grayscale float
    auto gray_prev = to_grayscale_float(prev);
    auto gray_next = to_grayscale_float(next);

    // Build Gaussian pyramids
    i32 levels = algo::clamp(params.pyramid_levels, 1, 8);
    // Limit levels so smallest dimension >= 8
    while (levels > 1) {
        i32 min_dim = std::min(w, h);
        if ((min_dim >> (levels - 1)) >= 8) break;
        --levels;
    }

    struct PyramidLevel {
        std::vector<f32> prev;
        std::vector<f32> next;
        i32 w, h;
    };

    std::vector<PyramidLevel> pyramid(static_cast<size_t>(levels));
    pyramid[0] = {gray_prev, gray_next, w, h};

    for (i32 l = 1; l < levels; ++l) {
        i32 pw = pyramid[l - 1].w;
        i32 ph = pyramid[l - 1].h;
        i32 nw, nh;
        pyramid[l].prev = downsample_2x(pyramid[l - 1].prev, pw, ph, nw, nh);
        pyramid[l].next = downsample_2x(pyramid[l - 1].next, pw, ph, nw, nh);
        pyramid[l].w = nw;
        pyramid[l].h = nh;
    }

    // Start from coarsest level
    i32 cw = pyramid[levels - 1].w;
    i32 ch = pyramid[levels - 1].h;
    auto flow = FlowField::create(cw, ch);

    i32 half_win = params.window_size / 2;

    // Coarse-to-fine
    for (i32 l = levels - 1; l >= 0; --l) {
        i32 lw = pyramid[l].w;
        i32 lh = pyramid[l].h;
        const auto& img_prev = pyramid[l].prev;
        const auto& img_next = pyramid[l].next;

        // Upsample flow from previous level if not the coarsest
        if (l < levels - 1) {
            flow = flow->scale(lw, lh);
        }

        // Iterative refinement at this level
        for (i32 iter = 0; iter < params.iterations; ++iter) {
            auto delta_flow = FlowField::create(lw, lh);

            for (i32 y = 0; y < lh; ++y) {
                for (i32 x = 0; x < lw; ++x) {
                    auto cur_flow = flow->at(x, y);

                    // Compute image gradients and temporal derivative
                    // using a window around (x, y)
                    f64 sum_IxIx = 0, sum_IxIy = 0, sum_IyIy = 0;
                    f64 sum_IxIt = 0, sum_IyIt = 0;

                    for (i32 wy = -half_win; wy <= half_win; ++wy) {
                        for (i32 wx = -half_win; wx <= half_win; ++wx) {
                            i32 px = x + wx;
                            i32 py = y + wy;
                            if (px < 1 || px >= lw - 1 || py < 1 || py >= lh - 1)
                                continue;

                            // Spatial gradients from prev image (central differences)
                            f32 Ix = (img_prev[static_cast<size_t>(py) * lw + px + 1]
                                    - img_prev[static_cast<size_t>(py) * lw + px - 1]) * 0.5f;
                            f32 Iy = (img_prev[static_cast<size_t>((py + 1)) * lw + px]
                                    - img_prev[static_cast<size_t>((py - 1)) * lw + px]) * 0.5f;

                            // Temporal derivative: warped next - prev
                            f32 warped_x = static_cast<f32>(px) + cur_flow.x;
                            f32 warped_y = static_cast<f32>(py) + cur_flow.y;
                            f32 next_val = sample_gray(img_next, lw, lh, warped_x, warped_y);
                            f32 prev_val = img_prev[static_cast<size_t>(py) * lw + px];
                            f32 It = next_val - prev_val;

                            sum_IxIx += static_cast<f64>(Ix) * Ix;
                            sum_IxIy += static_cast<f64>(Ix) * Iy;
                            sum_IyIy += static_cast<f64>(Iy) * Iy;
                            sum_IxIt += static_cast<f64>(Ix) * It;
                            sum_IyIt += static_cast<f64>(Iy) * It;
                        }
                    }

                    // Solve 2x2 system: A * d = b
                    // A = [[sum_IxIx, sum_IxIy], [sum_IxIy, sum_IyIy]]
                    // b = [-sum_IxIt, -sum_IyIt]
                    f64 det = sum_IxIx * sum_IyIy - sum_IxIy * sum_IxIy;
                    f32 dx = 0.0f, dy = 0.0f;

                    if (std::abs(det) > 1e-10) {
                        dx = static_cast<f32>((-sum_IxIt * sum_IyIy + sum_IyIt * sum_IxIy) / det);
                        dy = static_cast<f32>((-sum_IyIt * sum_IxIx + sum_IxIt * sum_IxIy) / det);
                    }

                    delta_flow->set(x, y, algo::Vec2(dx, dy));
                }
            }

            // Update flow with delta
            for (i32 y = 0; y < lh; ++y) {
                for (i32 x = 0; x < lw; ++x) {
                    auto cur = flow->at(x, y);
                    auto delta = delta_flow->at(x, y);
                    flow->set(x, y, cur + delta);
                }
            }

            // Regularization: smooth the flow field
            if (params.smoothness > 0.0f) {
                i32 blur_radius = std::max(1, static_cast<i32>(params.smoothness * 3.0f));
                blur_flow(flow, blur_radius);
            }

            // Check convergence
            f64 max_delta = 0.0;
            for (i32 y = 0; y < lh; ++y)
                for (i32 x = 0; x < lw; ++x) {
                    auto d = delta_flow->at(x, y);
                    f64 mag = std::sqrt(static_cast<f64>(d.x) * d.x + static_cast<f64>(d.y) * d.y);
                    if (mag > max_delta) max_delta = mag;
                }
            if (max_delta < static_cast<f64>(params.epsilon))
                break;
        }
    }

    return flow;
}

// ---- Warp with flow ----

Result<std::shared_ptr<img::Image>> warp_with_flow(
    const img::Image& src,
    const FlowField& flow)
{
    i32 w = flow.width();
    i32 h = flow.height();

    if (src.width() != w || src.height() != h)
        return Status::invalid_argument("Image and flow field must have same dimensions", "video.optical_flow");

    auto result = img::Image::create(w, h, src.format());
    if (!result.ok()) return result.error();
    auto dst = result.value();

    const auto& info = src.format_info();
    i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < h; ++y) {
        u8* dst_row = dst->row(y);
        for (i32 x = 0; x < w; ++x) {
            auto v = flow.at(x, y);
            f32 sx = static_cast<f32>(x) + v.x;
            f32 sy = static_cast<f32>(y) + v.y;

            // Bilinear interpolation from source
            i32 x0 = static_cast<i32>(std::floor(sx));
            i32 y0 = static_cast<i32>(std::floor(sy));
            i32 x1 = x0 + 1;
            i32 y1 = y0 + 1;
            f32 fx = sx - static_cast<f32>(x0);
            f32 fy = sy - static_cast<f32>(y0);

            x0 = algo::clamp(x0, 0, w - 1);
            x1 = algo::clamp(x1, 0, w - 1);
            y0 = algo::clamp(y0, 0, h - 1);
            y1 = algo::clamp(y1, 0, h - 1);

            const u8* p00 = src.row(y0) + x0 * bpp;
            const u8* p10 = src.row(y0) + x1 * bpp;
            const u8* p01 = src.row(y1) + x0 * bpp;
            const u8* p11 = src.row(y1) + x1 * bpp;

            f32 w00 = (1.0f - fx) * (1.0f - fy);
            f32 w10 = fx * (1.0f - fy);
            f32 w01 = (1.0f - fx) * fy;
            f32 w11 = fx * fy;

            u8* dp = dst_row + x * bpp;
            if (info.is_float && info.bits_per_channel == 32) {
                const f32* f00 = reinterpret_cast<const f32*>(p00);
                const f32* f10 = reinterpret_cast<const f32*>(p10);
                const f32* f01 = reinterpret_cast<const f32*>(p01);
                const f32* f11 = reinterpret_cast<const f32*>(p11);
                f32* fd = reinterpret_cast<f32*>(dp);
                for (i32 c = 0; c < info.channels; ++c) {
                    fd[c] = f00[c] * w00 + f10[c] * w10 + f01[c] * w01 + f11[c] * w11;
                }
            } else {
                for (i32 c = 0; c < bpp; ++c) {
                    f32 val = static_cast<f32>(p00[c]) * w00
                            + static_cast<f32>(p10[c]) * w10
                            + static_cast<f32>(p01[c]) * w01
                            + static_cast<f32>(p11[c]) * w11;
                    dp[c] = static_cast<u8>(algo::clamp(val + 0.5f, 0.0f, 255.0f));
                }
            }
        }
    }

    return dst;
}

} // namespace hola::video
