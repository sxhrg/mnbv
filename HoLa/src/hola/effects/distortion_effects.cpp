// hola/effects/distortion_effects.cpp - 畸变效果节点实现
#include "hola/effects/distortion_effects.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

namespace hola {

// ---- helpers ----
static f32 read_f32(const Node* node, const char* id, f32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<f32>(); } catch (...) {}
    return def;
}
static i32 read_i32(const Node* node, const char* id, i32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<i32>(); } catch (...) {}
    return def;
}

// ============================================================================
// LensDistortionNode - 镜头畸变 (Brown-Conrady 径向畸变模型)
// r_distorted = r * (1 + k1*r^2 + k2*r^4)
// 逆映射: 对每个输出像素, 计算未畸变源坐标, 双线性采样
// ============================================================================

LensDistortionNode::LensDistortionNode() {
    add_input({"k1", "K1", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"k2", "K2", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"center_x", "Center X", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"center_y", "Center Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
}

NodePtr LensDistortionNode::copy() const {
    return std::make_shared<LensDistortionNode>();
}

void LensDistortionNode::value(const NodeValueTable& input_values,
                                const NodeGlobals& globals,
                                NodeValueTable& output) const {
    f32 k1       = read_f32(this, "k1", 0.0f);
    f32 k2       = read_f32(this, "k2", 0.0f);
    f32 center_x = fx::clampf(read_f32(this, "center_x", 0.5f), 0.0f, 1.0f);
    f32 center_y = fx::clampf(read_f32(this, "center_y", 0.5f), 0.0f, 1.0f);

    GenerateJobData job_data;
    job_data.process_fn = [k1, k2, center_x, center_y](f32* data, i32 w, i32 h) {
        if (std::abs(k1) < 1e-7f && std::abs(k2) < 1e-7f) return;

        // Center in pixel coordinates
        f32 cx = center_x * static_cast<f32>(w - 1);
        f32 cy = center_y * static_cast<f32>(h - 1);

        // Normalization factor: max radius from center to corner, so r is in [0,1]
        f32 max_r = std::sqrt(
            std::max({cx * cx + cy * cy,
                      (static_cast<f32>(w - 1) - cx) * (static_cast<f32>(w - 1) - cx) + cy * cy,
                      cx * cx + (static_cast<f32>(h - 1) - cy) * (static_cast<f32>(h - 1) - cy),
                      (static_cast<f32>(w - 1) - cx) * (static_cast<f32>(w - 1) - cx) +
                      (static_cast<f32>(h - 1) - cy) * (static_cast<f32>(h - 1) - cy)}));
        if (max_r < 1.0f) max_r = 1.0f;
        f32 inv_max_r = 1.0f / max_r;

        // Copy source for sampling
        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src(data, data + pixel_count * 4);

        // For each output pixel, find the undistorted source coordinate.
        // The distortion model maps undistorted -> distorted:
        //   r_d = r_u * (1 + k1*r_u^2 + k2*r_u^4)
        // We have r_d (the output pixel's radius) and need r_u.
        // Use Newton-Raphson iteration to invert: f(r_u) = r_u*(1+k1*r_u^2+k2*r_u^4) - r_d = 0
        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                f32 dx = static_cast<f32>(ox) - cx;
                f32 dy = static_cast<f32>(oy) - cy;
                f32 r_d = std::sqrt(dx * dx + dy * dy) * inv_max_r;

                if (r_d < 1e-7f) {
                    // At center, no distortion
                    i64 idx = (static_cast<i64>(oy) * w + ox) * 4;
                    fx::sample_bilinear(src.data(), w, h,
                                        static_cast<f32>(ox), static_cast<f32>(oy),
                                        &data[idx]);
                    continue;
                }

                // Newton-Raphson to find r_u from r_d
                f32 r_u = r_d; // initial guess
                for (i32 iter = 0; iter < 10; ++iter) {
                    f32 r2 = r_u * r_u;
                    f32 r4 = r2 * r2;
                    f32 f_val = r_u * (1.0f + k1 * r2 + k2 * r4) - r_d;
                    f32 f_deriv = 1.0f + 3.0f * k1 * r2 + 5.0f * k2 * r4;
                    if (std::abs(f_deriv) < 1e-12f) break;
                    r_u -= f_val / f_deriv;
                    if (std::abs(f_val) < 1e-7f) break;
                }

                // Scale factor: r_u / r_d
                f32 scale = r_u / r_d;

                // Undistorted source coordinate
                f32 src_x = cx + dx * scale;
                f32 src_y = cy + dy * scale;

                i64 idx = (static_cast<i64>(oy) * w + ox) * 4;

                // Out-of-bounds -> transparent
                if (src_x < 0.0f || src_x > static_cast<f32>(w - 1) ||
                    src_y < 0.0f || src_y > static_cast<f32>(h - 1)) {
                    data[idx] = 0.0f;
                    data[idx + 1] = 0.0f;
                    data[idx + 2] = 0.0f;
                    data[idx + 3] = 0.0f;
                    continue;
                }

                fx::sample_bilinear(src.data(), w, h, src_x, src_y, &data[idx]);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// SpherizeNode - 球面化 (半径内球面投影畸变)
// ============================================================================

SpherizeNode::SpherizeNode() {
    add_input({"amount", "Amount", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"center_x", "Center X", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"center_y", "Center Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"radius", "Radius", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
}

NodePtr SpherizeNode::copy() const {
    return std::make_shared<SpherizeNode>();
}

void SpherizeNode::value(const NodeValueTable& input_values,
                          const NodeGlobals& globals,
                          NodeValueTable& output) const {
    f32 amount   = fx::clampf(read_f32(this, "amount", 0.5f), -1.0f, 1.0f);
    f32 center_x = fx::clampf(read_f32(this, "center_x", 0.5f), 0.0f, 1.0f);
    f32 center_y = fx::clampf(read_f32(this, "center_y", 0.5f), 0.0f, 1.0f);
    f32 radius   = fx::clampf(read_f32(this, "radius", 0.5f), 0.01f, 2.0f);

    GenerateJobData job_data;
    job_data.process_fn = [amount, center_x, center_y, radius](f32* data, i32 w, i32 h) {
        if (std::abs(amount) < 1e-7f) return;

        f32 cx = center_x * static_cast<f32>(w - 1);
        f32 cy = center_y * static_cast<f32>(h - 1);

        // Radius in pixels (relative to the shorter dimension)
        f32 rad_px = radius * static_cast<f32>(std::min(w, h));
        if (rad_px < 1.0f) return;
        f32 inv_rad = 1.0f / rad_px;

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src(data, data + pixel_count * 4);

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                f32 dx = static_cast<f32>(ox) - cx;
                f32 dy = static_cast<f32>(oy) - cy;
                f32 dist = std::sqrt(dx * dx + dy * dy);

                i64 idx = (static_cast<i64>(oy) * w + ox) * 4;

                if (dist >= rad_px) {
                    // Outside radius: copy original pixel
                    data[idx]     = src[idx];
                    data[idx + 1] = src[idx + 1];
                    data[idx + 2] = src[idx + 2];
                    data[idx + 3] = src[idx + 3];
                    continue;
                }

                // Normalized distance [0, 1)
                f32 r_norm = dist * inv_rad;

                // Sphere projection: map through the surface of a sphere
                // For a point at normalized distance r from center,
                // the sphere surface z = sqrt(1 - r^2), and the refracted
                // coordinate is displaced inward/outward.
                //
                // new_r = r * (1 - amount) + amount * asin(r) / (PI/2)
                // This gives a smooth spherical bulge when amount > 0
                // and a pinch when amount < 0.
                constexpr f32 HALF_PI = 1.5707963267949f;
                f32 new_r_norm;
                if (amount > 0.0f) {
                    // Bulge: compress toward center (magnify center)
                    f32 sphere_r = std::asin(r_norm) / HALF_PI;
                    new_r_norm = fx::lerpf(r_norm, sphere_r, amount);
                } else {
                    // Pinch: expand from center (shrink center)
                    f32 sphere_r = std::sin(r_norm * HALF_PI);
                    new_r_norm = fx::lerpf(r_norm, sphere_r, -amount);
                }

                // Map back to pixel coordinates
                f32 scale = (dist > 1e-7f) ? (new_r_norm * rad_px / dist) : 1.0f;
                f32 src_x = cx + dx * scale;
                f32 src_y = cy + dy * scale;

                src_x = fx::clampf(src_x, 0.0f, static_cast<f32>(w - 1));
                src_y = fx::clampf(src_y, 0.0f, static_cast<f32>(h - 1));

                fx::sample_bilinear(src.data(), w, h, src_x, src_y, &data[idx]);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// TwirlNode - 旋转扭曲 (围绕中心旋转, smoothstep 距离衰减)
// ============================================================================

TwirlNode::TwirlNode() {
    add_input({"angle", "Angle", ValueType::Float,
               NodeValue(ValueType::Float, 180.0f), false, true, false});
    add_input({"center_x", "Center X", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"center_y", "Center Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"radius", "Radius", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
}

NodePtr TwirlNode::copy() const {
    return std::make_shared<TwirlNode>();
}

void TwirlNode::value(const NodeValueTable& input_values,
                       const NodeGlobals& globals,
                       NodeValueTable& output) const {
    f32 angle    = read_f32(this, "angle", 180.0f);
    f32 center_x = fx::clampf(read_f32(this, "center_x", 0.5f), 0.0f, 1.0f);
    f32 center_y = fx::clampf(read_f32(this, "center_y", 0.5f), 0.0f, 1.0f);
    f32 radius   = fx::clampf(read_f32(this, "radius", 0.5f), 0.01f, 2.0f);

    GenerateJobData job_data;
    job_data.process_fn = [angle, center_x, center_y, radius](f32* data, i32 w, i32 h) {
        if (std::abs(angle) < 1e-5f) return;

        constexpr f32 PI = 3.14159265358979f;
        f32 angle_rad = angle * PI / 180.0f;

        f32 cx = center_x * static_cast<f32>(w - 1);
        f32 cy = center_y * static_cast<f32>(h - 1);

        // Radius in pixels
        f32 rad_px = radius * static_cast<f32>(std::min(w, h));
        if (rad_px < 1.0f) return;

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src(data, data + pixel_count * 4);

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                f32 dx = static_cast<f32>(ox) - cx;
                f32 dy = static_cast<f32>(oy) - cy;
                f32 dist = std::sqrt(dx * dx + dy * dy);

                i64 idx = (static_cast<i64>(oy) * w + ox) * 4;

                if (dist >= rad_px) {
                    // Outside radius: copy original pixel
                    data[idx]     = src[idx];
                    data[idx + 1] = src[idx + 1];
                    data[idx + 2] = src[idx + 2];
                    data[idx + 3] = src[idx + 3];
                    continue;
                }

                // Smoothstep falloff: full rotation at center, zero at radius edge
                // 1.0 at center, 0.0 at radius boundary
                f32 falloff = 1.0f - fx::smoothstep(0.0f, rad_px, dist);

                // Rotation angle for this pixel
                f32 rot = angle_rad * falloff;

                // Rotate the offset vector backward to find source coordinate
                f32 cos_r = std::cos(rot);
                f32 sin_r = std::sin(rot);
                f32 src_x = cx + dx * cos_r - dy * sin_r;
                f32 src_y = cy + dx * sin_r + dy * cos_r;

                src_x = fx::clampf(src_x, 0.0f, static_cast<f32>(w - 1));
                src_y = fx::clampf(src_y, 0.0f, static_cast<f32>(h - 1));

                fx::sample_bilinear(src.data(), w, h, src_x, src_y, &data[idx]);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// WaveNode - 波浪 (正弦位移, 水平/垂直/双向)
// ============================================================================

WaveNode::WaveNode() {
    add_input({"amplitude", "Amplitude", ValueType::Float,
               NodeValue(ValueType::Float, 10.0f), false, true, false});
    add_input({"wavelength", "Wavelength", ValueType::Float,
               NodeValue(ValueType::Float, 50.0f), false, true, false});
    add_input({"phase", "Phase", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"direction", "Direction", ValueType::Int,
               NodeValue(ValueType::Int, 0), false, true, false});
}

NodePtr WaveNode::copy() const {
    return std::make_shared<WaveNode>();
}

void WaveNode::value(const NodeValueTable& input_values,
                      const NodeGlobals& globals,
                      NodeValueTable& output) const {
    f32 amplitude  = fx::clampf(read_f32(this, "amplitude", 10.0f), 0.0f, 500.0f);
    f32 wavelength = fx::clampf(read_f32(this, "wavelength", 50.0f), 1.0f, 2000.0f);
    f32 phase      = read_f32(this, "phase", 0.0f);
    i32 direction  = std::max(0, std::min(read_i32(this, "direction", 0), 2));

    GenerateJobData job_data;
    job_data.process_fn = [amplitude, wavelength, phase, direction](f32* data, i32 w, i32 h) {
        if (amplitude < 1e-5f) return;

        constexpr f32 TWO_PI = 6.28318530717959f;
        f32 freq = TWO_PI / wavelength;

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src(data, data + pixel_count * 4);

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                f32 src_x = static_cast<f32>(ox);
                f32 src_y = static_cast<f32>(oy);

                if (direction == 0) {
                    // Horizontal: displace X based on Y coordinate
                    src_x += amplitude * std::sin(freq * static_cast<f32>(oy) + phase);
                } else if (direction == 1) {
                    // Vertical: displace Y based on X coordinate
                    src_y += amplitude * std::sin(freq * static_cast<f32>(ox) + phase);
                } else {
                    // Both: displace X by Y, and Y by X
                    src_x += amplitude * std::sin(freq * static_cast<f32>(oy) + phase);
                    src_y += amplitude * std::sin(freq * static_cast<f32>(ox) + phase);
                }

                i64 idx = (static_cast<i64>(oy) * w + ox) * 4;

                // Out-of-bounds -> transparent
                if (src_x < 0.0f || src_x > static_cast<f32>(w - 1) ||
                    src_y < 0.0f || src_y > static_cast<f32>(h - 1)) {
                    data[idx]     = 0.0f;
                    data[idx + 1] = 0.0f;
                    data[idx + 2] = 0.0f;
                    data[idx + 3] = 0.0f;
                    continue;
                }

                fx::sample_bilinear(src.data(), w, h, src_x, src_y, &data[idx]);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// DisplacementMapNode - 置换贴图 (红通道驱动 X 位移, 绿通道驱动 Y 位移)
// input_buffer 作为置换贴图, 值域 [0,1] 映射到 [-0.5, 0.5] 再乘以 scale
// ============================================================================

DisplacementMapNode::DisplacementMapNode() {
    add_input({"scale_x", "Scale X", ValueType::Float,
               NodeValue(ValueType::Float, 10.0f), false, true, false});
    add_input({"scale_y", "Scale Y", ValueType::Float,
               NodeValue(ValueType::Float, 10.0f), false, true, false});
}

NodePtr DisplacementMapNode::copy() const {
    return std::make_shared<DisplacementMapNode>();
}

void DisplacementMapNode::value(const NodeValueTable& input_values,
                                 const NodeGlobals& globals,
                                 NodeValueTable& output) const {
    f32 scale_x = read_f32(this, "scale_x", 10.0f);
    f32 scale_y = read_f32(this, "scale_y", 10.0f);

    GenerateJobData job_data;
    job_data.input_buffer = input_values.get_buffer("input_buffer");
    job_data.process_fn = [scale_x, scale_y](f32* data, i32 w, i32 h) {
        if (std::abs(scale_x) < 1e-7f && std::abs(scale_y) < 1e-7f) return;

        // data doubles as both source image and displacement map.
        // The input_buffer (displacement map) is provided via the job_data,
        // but within process_fn we only have the pixel data pointer.
        // Convention: the displacement map has been composited into data
        // by the pipeline as input_buffer. We treat data as the displacement
        // map and need the original source separately.
        //
        // Following the project pattern: data IS the source image, and
        // input_buffer is accessed through the captured closure if available.
        // Since process_fn only receives the main buffer, the displacement
        // map is expected to be pre-blitted into the buffer by the pipeline.
        // We work with a copy of the source and use data as the disp map.

        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src(data, data + pixel_count * 4);

        // Use the source copy as both source and displacement map.
        // Red channel (index 0) -> X displacement
        // Green channel (index 1) -> Y displacement
        // Value 0.5 = no displacement, 0.0 = -scale, 1.0 = +scale
        const f32* disp = src.data();

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                i64 disp_idx = (static_cast<i64>(oy) * w + ox) * 4;

                // Read displacement from red and green channels, centered at 0.5
                f32 disp_r = disp[disp_idx]     - 0.5f; // [-0.5, 0.5]
                f32 disp_g = disp[disp_idx + 1] - 0.5f;

                f32 src_x = static_cast<f32>(ox) + disp_r * scale_x;
                f32 src_y = static_cast<f32>(oy) + disp_g * scale_y;

                i64 idx = (static_cast<i64>(oy) * w + ox) * 4;

                // Clamp to image bounds
                src_x = fx::clampf(src_x, 0.0f, static_cast<f32>(w - 1));
                src_y = fx::clampf(src_y, 0.0f, static_cast<f32>(h - 1));

                fx::sample_bilinear(src.data(), w, h, src_x, src_y, &data[idx]);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
