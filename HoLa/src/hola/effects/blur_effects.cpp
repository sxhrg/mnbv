// hola/effects/blur_effects.cpp - 模糊效果节点实现
#include "hola/effects/blur_effects.h"
#include "hola/effects/effects_common.h"

// [INTEGRATION] New algorithm library headers for future delegation
#include "hola/img/filter.h"   // gaussian_blur, box_blur, motion_blur

#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

namespace hola {

// helper: safe float param read
static f32 read_f32(const Node* node, const char* id, f32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<f32>(); } catch (...) {}
    return def;
}
static i32 read_i32(const Node* node, const char* id, i32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<i32>(); } catch (...) {}
    return def;
}

namespace {

template <typename FilterFn>
void run_filter_job(f32* data, i32 w, i32 h, FilterFn&& filter) {
    if (data == nullptr || w <= 0 || h <= 0) {
        return;
    }

    const size_t byte_count =
        static_cast<size_t>(w) * static_cast<size_t>(h) * 4 * sizeof(f32);
    auto src_result = img::Image::create(w, h, PixelFormat::RGBA32F);
    if (!src_result.ok()) {
        return;
    }

    auto src = src_result.value();
    std::memcpy(src->data(), data, byte_count);

    auto filtered = filter(*src);
    if (!filtered.ok()) {
        return;
    }

    auto dst = filtered.value();
    if (!dst || dst->width() != w || dst->height() != h || dst->format() != PixelFormat::RGBA32F) {
        return;
    }

    std::memcpy(data, dst->data(), byte_count);
}

inline i32 quantize_blur_distance(f32 distance) {
    return std::max(1, static_cast<i32>(std::lround(distance)));
}

} // namespace

// ============================================================================
// GaussianBlurNode - 高斯模糊 (独立 X/Y sigma, 可分离卷积)
// TODO [INTEGRATION]: This entire implementation should delegate to
// hola::img::gaussian_blur() from hola/img/filter.h.
// ============================================================================

GaussianBlurNode::GaussianBlurNode() {
    add_input({"sigma_x", "Sigma X", ValueType::Float,
               NodeValue(ValueType::Float, 5.0f), false, true, false});
    add_input({"sigma_y", "Sigma Y", ValueType::Float,
               NodeValue(ValueType::Float, 5.0f), false, true, false});
}

NodePtr GaussianBlurNode::copy() const {
    return std::make_shared<GaussianBlurNode>();
}

void GaussianBlurNode::value(const NodeValueTable& input_values,
                             const NodeGlobals& globals,
                             NodeValueTable& output) const {
    f32 sigma_x = fx::clampf(read_f32(this, "sigma_x", 5.0f), 0.0f, 100.0f);
    f32 sigma_y = fx::clampf(read_f32(this, "sigma_y", 5.0f), 0.0f, 100.0f);

    GenerateJobData job_data;
    job_data.process_fn = [sigma_x, sigma_y](f32* data, i32 w, i32 h) {
        if (sigma_x <= 0.0f && sigma_y <= 0.0f) return;
        run_filter_job(data, w, h, [sigma_x, sigma_y](const img::Image& src) {
            return img::gaussian_blur(src, sigma_x, sigma_y);
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// BoxBlurNode - 方框模糊 (滑动窗口 O(1)/像素, 多次迭代逼近高斯)
// TODO [INTEGRATION]: This entire implementation should delegate to
// hola::img::box_blur() from hola/img/filter.h.
// ============================================================================

BoxBlurNode::BoxBlurNode() {
    add_input({"radius_x", "Radius X", ValueType::Int,
               NodeValue(ValueType::Int, 5), false, true, false});
    add_input({"radius_y", "Radius Y", ValueType::Int,
               NodeValue(ValueType::Int, 5), false, true, false});
    add_input({"iterations", "Iterations", ValueType::Int,
               NodeValue(ValueType::Int, 1), false, true, false});
}

NodePtr BoxBlurNode::copy() const {
    return std::make_shared<BoxBlurNode>();
}

void BoxBlurNode::value(const NodeValueTable& input_values,
                        const NodeGlobals& globals,
                        NodeValueTable& output) const {
    i32 radius_x   = std::max(0, std::min(read_i32(this, "radius_x", 5), 50));
    i32 radius_y   = std::max(0, std::min(read_i32(this, "radius_y", 5), 50));
    i32 iterations = std::max(1, std::min(read_i32(this, "iterations", 1), 5));

    GenerateJobData job_data;
    job_data.process_fn = [radius_x, radius_y, iterations](f32* data, i32 w, i32 h) {
        if (radius_x <= 0 && radius_y <= 0) return;

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> temp(pixel_count * 4);

        // Pointers that swap between passes
        f32* src = data;
        f32* dst = temp.data();

        for (i32 iter = 0; iter < iterations; ++iter) {
            // --- Horizontal pass (running sum, O(1) per pixel) ---
            if (radius_x > 0) {
                i32 span = radius_x * 2 + 1;
                f32 inv_span = 1.0f / static_cast<f32>(span);

                for (i32 y = 0; y < h; ++y) {
                    i64 row = static_cast<i64>(y) * w;

                    // Initialize running sum with clamped left edge
                    f32 sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f, sum_a = 0.0f;
                    for (i32 k = -radius_x; k <= radius_x; ++k) {
                        i32 sx = std::max(0, std::min(k, w - 1));
                        i64 idx = (row + sx) * 4;
                        sum_r += src[idx];
                        sum_g += src[idx + 1];
                        sum_b += src[idx + 2];
                        sum_a += src[idx + 3];
                    }

                    i64 dst_idx = row * 4;
                    dst[dst_idx]     = sum_r * inv_span;
                    dst[dst_idx + 1] = sum_g * inv_span;
                    dst[dst_idx + 2] = sum_b * inv_span;
                    dst[dst_idx + 3] = sum_a * inv_span;

                    for (i32 x = 1; x < w; ++x) {
                        // Add new right pixel, remove old left pixel
                        i32 add_x = std::min(x + radius_x, w - 1);
                        i32 rem_x = std::max(x - radius_x - 1, 0);
                        i64 add_idx = (row + add_x) * 4;
                        i64 rem_idx = (row + rem_x) * 4;

                        sum_r += src[add_idx]     - src[rem_idx];
                        sum_g += src[add_idx + 1] - src[rem_idx + 1];
                        sum_b += src[add_idx + 2] - src[rem_idx + 2];
                        sum_a += src[add_idx + 3] - src[rem_idx + 3];

                        dst_idx = (row + x) * 4;
                        dst[dst_idx]     = sum_r * inv_span;
                        dst[dst_idx + 1] = sum_g * inv_span;
                        dst[dst_idx + 2] = sum_b * inv_span;
                        dst[dst_idx + 3] = sum_a * inv_span;
                    }
                }
            } else {
                // No horizontal blur, just copy
                std::memcpy(dst, src, pixel_count * 4 * sizeof(f32));
            }

            // Swap for vertical pass: dst becomes src
            std::swap(src, dst);

            // --- Vertical pass (running sum, O(1) per pixel) ---
            if (radius_y > 0) {
                i32 span = radius_y * 2 + 1;
                f32 inv_span = 1.0f / static_cast<f32>(span);

                for (i32 x = 0; x < w; ++x) {
                    // Initialize running sum with clamped top edge
                    f32 sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f, sum_a = 0.0f;
                    for (i32 k = -radius_y; k <= radius_y; ++k) {
                        i32 sy = std::max(0, std::min(k, h - 1));
                        i64 idx = (static_cast<i64>(sy) * w + x) * 4;
                        sum_r += src[idx];
                        sum_g += src[idx + 1];
                        sum_b += src[idx + 2];
                        sum_a += src[idx + 3];
                    }

                    i64 dst_idx = static_cast<i64>(x) * 4;
                    dst[dst_idx]     = sum_r * inv_span;
                    dst[dst_idx + 1] = sum_g * inv_span;
                    dst[dst_idx + 2] = sum_b * inv_span;
                    dst[dst_idx + 3] = sum_a * inv_span;

                    for (i32 y = 1; y < h; ++y) {
                        i32 add_y = std::min(y + radius_y, h - 1);
                        i32 rem_y = std::max(y - radius_y - 1, 0);
                        i64 add_idx = (static_cast<i64>(add_y) * w + x) * 4;
                        i64 rem_idx = (static_cast<i64>(rem_y) * w + x) * 4;

                        sum_r += src[add_idx]     - src[rem_idx];
                        sum_g += src[add_idx + 1] - src[rem_idx + 1];
                        sum_b += src[add_idx + 2] - src[rem_idx + 2];
                        sum_a += src[add_idx + 3] - src[rem_idx + 3];

                        dst_idx = (static_cast<i64>(y) * w + x) * 4;
                        dst[dst_idx]     = sum_r * inv_span;
                        dst[dst_idx + 1] = sum_g * inv_span;
                        dst[dst_idx + 2] = sum_b * inv_span;
                        dst[dst_idx + 3] = sum_a * inv_span;
                    }
                }
            } else {
                std::memcpy(dst, src, pixel_count * 4 * sizeof(f32));
            }

            // Swap so src points to latest result for next iteration
            std::swap(src, dst);
        }

        // If final result is not in data, copy it back
        if (src != data) {
            std::memcpy(data, src, pixel_count * 4 * sizeof(f32));
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// DirectionalBlurNode - 方向模糊 (沿指定角度的运动模糊)
// TODO [INTEGRATION]: This entire implementation should delegate to
// hola::img::motion_blur() from hola/img/filter.h.
// ============================================================================

DirectionalBlurNode::DirectionalBlurNode() {
    add_input({"angle", "Angle", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"distance", "Distance", ValueType::Float,
               NodeValue(ValueType::Float, 10.0f), false, true, false});
}

NodePtr DirectionalBlurNode::copy() const {
    return std::make_shared<DirectionalBlurNode>();
}

void DirectionalBlurNode::value(const NodeValueTable& input_values,
                                const NodeGlobals& globals,
                                NodeValueTable& output) const {
    f32 angle    = fx::clampf(read_f32(this, "angle", 0.0f), 0.0f, 360.0f);
    f32 distance = fx::clampf(read_f32(this, "distance", 10.0f), 0.0f, 100.0f);

    GenerateJobData job_data;
    job_data.process_fn = [angle, distance](f32* data, i32 w, i32 h) {
        if (distance <= 0.0f) return;

        constexpr f32 PI = 3.14159265358979f;
        f32 rad = angle * PI / 180.0f;
        f32 dx = std::cos(rad);
        f32 dy = std::sin(rad);

        // Number of samples along the direction (at least 3)
        i32 samples = std::max(3, static_cast<i32>(distance * 2.0f + 1.0f));
        // Make odd for symmetric sampling
        if (samples % 2 == 0) samples += 1;
        i32 half = samples / 2;
        f32 inv_samples = 1.0f / static_cast<f32>(samples);

        // Step size: total distance spread across samples
        f32 step = distance / static_cast<f32>(half);

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> dst(pixel_count * 4);

        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                f32 sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f, sum_a = 0.0f;

                for (i32 s = -half; s <= half; ++s) {
                    f32 sx = static_cast<f32>(x) + dx * step * static_cast<f32>(s);
                    f32 sy = static_cast<f32>(y) + dy * step * static_cast<f32>(s);

                    f32 sample[4];
                    fx::sample_bilinear(data, w, h, sx, sy, sample);

                    sum_r += sample[0];
                    sum_g += sample[1];
                    sum_b += sample[2];
                    sum_a += sample[3];
                }

                i64 idx = (static_cast<i64>(y) * w + x) * 4;
                dst[idx]     = sum_r * inv_samples;
                dst[idx + 1] = sum_g * inv_samples;
                dst[idx + 2] = sum_b * inv_samples;
                dst[idx + 3] = sum_a * inv_samples;
            }
        }

        std::memcpy(data, dst.data(), pixel_count * 4 * sizeof(f32));
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// RadialBlurNode - 径向模糊 (从中心点向外的缩放模糊)
// TODO [INTEGRATION]: No direct counterpart in hola/img/filter.h yet.
// Consider adding hola::img::radial_blur() to the new library, then delegate.
// ============================================================================

RadialBlurNode::RadialBlurNode() {
    add_input({"center_x", "Center X", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"center_y", "Center Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"strength", "Strength", ValueType::Float,
               NodeValue(ValueType::Float, 10.0f), false, true, false});
}

NodePtr RadialBlurNode::copy() const {
    return std::make_shared<RadialBlurNode>();
}

void RadialBlurNode::value(const NodeValueTable& input_values,
                           const NodeGlobals& globals,
                           NodeValueTable& output) const {
    f32 center_x = fx::clampf(read_f32(this, "center_x", 0.5f), 0.0f, 1.0f);
    f32 center_y = fx::clampf(read_f32(this, "center_y", 0.5f), 0.0f, 1.0f);
    f32 strength = fx::clampf(read_f32(this, "strength", 10.0f), 0.0f, 100.0f);

    GenerateJobData job_data;
    job_data.process_fn = [center_x, center_y, strength](f32* data, i32 w, i32 h) {
        if (strength <= 0.0f) return;

        // Center in pixel coordinates
        f32 cx = center_x * static_cast<f32>(w - 1);
        f32 cy = center_y * static_cast<f32>(h - 1);

        // Maximum possible distance from center to corner (for normalizing)
        f32 max_dist = std::sqrt(static_cast<f32>(w * w + h * h)) * 0.5f;

        // Number of samples scales with strength
        i32 samples = std::max(3, static_cast<i32>(strength * 0.6f + 3.0f));
        f32 inv_samples = 1.0f / static_cast<f32>(samples);

        // Strength factor: how far along the radial line to sample
        // At strength=100, the outermost sample offset is ~5% of the distance to center
        f32 blur_factor = strength * 0.001f;

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> dst(pixel_count * 4);

        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                f32 px = static_cast<f32>(x);
                f32 py = static_cast<f32>(y);

                // Direction vector from center to this pixel
                f32 dir_x = px - cx;
                f32 dir_y = py - cy;

                f32 sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f, sum_a = 0.0f;

                for (i32 s = 0; s < samples; ++s) {
                    // Sample along the radial line, from slightly inward to slightly outward
                    f32 t = (static_cast<f32>(s) / static_cast<f32>(samples - 1) - 0.5f) * 2.0f;
                    f32 offset = t * blur_factor;

                    f32 sx = px + dir_x * offset;
                    f32 sy = py + dir_y * offset;

                    f32 sample[4];
                    fx::sample_bilinear(data, w, h, sx, sy, sample);

                    sum_r += sample[0];
                    sum_g += sample[1];
                    sum_b += sample[2];
                    sum_a += sample[3];
                }

                i64 idx = (static_cast<i64>(y) * w + x) * 4;
                dst[idx]     = sum_r * inv_samples;
                dst[idx + 1] = sum_g * inv_samples;
                dst[idx + 2] = sum_b * inv_samples;
                dst[idx + 3] = sum_a * inv_samples;
            }
        }

        std::memcpy(data, dst.data(), pixel_count * 4 * sizeof(f32));
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// BilateralBlurNode - 双边模糊 (空间距离 + 色彩相似度加权, 保边)
// TODO [INTEGRATION]: No direct counterpart in hola/img/filter.h yet.
// Consider adding hola::img::bilateral_filter() to the new library, then delegate.
// ============================================================================

BilateralBlurNode::BilateralBlurNode() {
    add_input({"spatial_sigma", "Spatial Sigma", ValueType::Float,
               NodeValue(ValueType::Float, 5.0f), false, true, false});
    add_input({"range_sigma", "Range Sigma", ValueType::Float,
               NodeValue(ValueType::Float, 0.1f), false, true, false});
}

NodePtr BilateralBlurNode::copy() const {
    return std::make_shared<BilateralBlurNode>();
}

void BilateralBlurNode::value(const NodeValueTable& input_values,
                              const NodeGlobals& globals,
                              NodeValueTable& output) const {
    f32 spatial_sigma = fx::clampf(read_f32(this, "spatial_sigma", 5.0f), 0.0f, 50.0f);
    f32 range_sigma   = fx::clampf(read_f32(this, "range_sigma", 0.1f), 0.0f, 1.0f);

    GenerateJobData job_data;
    job_data.process_fn = [spatial_sigma, range_sigma](f32* data, i32 w, i32 h) {
        if (spatial_sigma <= 0.0f || range_sigma <= 0.0f) return;

        // Kernel radius: 3 * sigma covers ~99.7% of the Gaussian
        i32 radius = std::max(1, static_cast<i32>(std::ceil(spatial_sigma * 3.0f)));
        // Cap radius to avoid extreme computation
        if (radius > 50) radius = 50;

        // Precompute spatial Gaussian weights (only need 1D distances, combine as r^2)
        f32 spatial_inv_2sigma2 = -1.0f / (2.0f * spatial_sigma * spatial_sigma);
        f32 range_inv_2sigma2   = -1.0f / (2.0f * range_sigma * range_sigma);

        // Precompute spatial weight table for offset distances [0..radius]
        // spatial_weight[dx][dy] = exp(-(dx^2+dy^2) / (2*sigma_s^2))
        // Store as 1D: index = dy * (radius+1) + dx, since symmetric
        i32 table_size = radius + 1;
        std::vector<f32> spatial_table(table_size * table_size);
        for (i32 dy = 0; dy < table_size; ++dy) {
            for (i32 dx = 0; dx < table_size; ++dx) {
                f32 dist2 = static_cast<f32>(dx * dx + dy * dy);
                spatial_table[dy * table_size + dx] = std::exp(dist2 * spatial_inv_2sigma2);
            }
        }

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> dst(pixel_count * 4);

        for (i32 y = 0; y < h; ++y) {
            for (i32 x = 0; x < w; ++x) {
                i64 center_idx = (static_cast<i64>(y) * w + x) * 4;
                f32 cr = data[center_idx];
                f32 cg = data[center_idx + 1];
                f32 cb = data[center_idx + 2];
                f32 ca = data[center_idx + 3];

                f32 sum_r = 0.0f, sum_g = 0.0f, sum_b = 0.0f, sum_a = 0.0f;
                f32 weight_sum = 0.0f;

                // Iterate over the kernel window
                i32 y_start = std::max(0, y - radius);
                i32 y_end   = std::min(h - 1, y + radius);
                i32 x_start = std::max(0, x - radius);
                i32 x_end   = std::min(w - 1, x + radius);

                for (i32 ny = y_start; ny <= y_end; ++ny) {
                    i32 dy = std::abs(ny - y);
                    for (i32 nx = x_start; nx <= x_end; ++nx) {
                        i32 dx = std::abs(nx - x);

                        i64 n_idx = (static_cast<i64>(ny) * w + nx) * 4;
                        f32 nr = data[n_idx];
                        f32 ng = data[n_idx + 1];
                        f32 nb = data[n_idx + 2];
                        f32 na = data[n_idx + 3];

                        // Spatial weight (from precomputed table)
                        f32 w_spatial = spatial_table[dy * table_size + dx];

                        // Range weight: based on color difference (Euclidean in RGB)
                        f32 dr = nr - cr;
                        f32 dg = ng - cg;
                        f32 db = nb - cb;
                        f32 color_dist2 = dr * dr + dg * dg + db * db;
                        f32 w_range = std::exp(color_dist2 * range_inv_2sigma2);

                        f32 weight = w_spatial * w_range;
                        weight_sum += weight;

                        sum_r += nr * weight;
                        sum_g += ng * weight;
                        sum_b += nb * weight;
                        sum_a += na * weight;
                    }
                }

                // Normalize
                if (weight_sum > 0.0f) {
                    f32 inv_w = 1.0f / weight_sum;
                    dst[center_idx]     = sum_r * inv_w;
                    dst[center_idx + 1] = sum_g * inv_w;
                    dst[center_idx + 2] = sum_b * inv_w;
                    dst[center_idx + 3] = sum_a * inv_w;
                } else {
                    dst[center_idx]     = cr;
                    dst[center_idx + 1] = cg;
                    dst[center_idx + 2] = cb;
                    dst[center_idx + 3] = ca;
                }
            }
        }

        std::memcpy(data, dst.data(), pixel_count * 4 * sizeof(f32));
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
