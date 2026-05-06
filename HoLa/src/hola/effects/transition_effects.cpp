// hola/effects/transition_effects.cpp - Video transition effect nodes
#include "hola/effects/transition_effects.h"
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

// Helper: extract B-source (input_buffer) as f32 RGBA pointer.
// Returns nullptr if no valid B buffer is available.
static const f32* get_b_source(const BufferPtr& input_buf, i32 w, i32 h) {
    if (!input_buf || !input_buf->data()) return nullptr;
    i64 expected_bytes = static_cast<i64>(w) * h * 4 * static_cast<i64>(sizeof(f32));
    if (static_cast<i64>(input_buf->size()) < expected_bytes) return nullptr;
    return reinterpret_cast<const f32*>(input_buf->data());
}

// ============================================================================
// CrossDissolveNode - Simple linear crossfade: output = lerp(A, B, progress)
// If no B buffer, fade A to black.
// ============================================================================

CrossDissolveNode::CrossDissolveNode() {
    add_input({"progress", "Progress", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
}

NodePtr CrossDissolveNode::copy() const {
    return std::make_shared<CrossDissolveNode>();
}

void CrossDissolveNode::value(const NodeValueTable& input_values,
                              const NodeGlobals& globals,
                              NodeValueTable& output) const {
    f32 progress = fx::clampf(read_f32(this, "progress", 0.0f), 0.0f, 1.0f);

    GenerateJobData job_data;
    job_data.input_buffer = input_values.get_buffer("input_buffer");

    job_data.process_fn = [progress, input_buf = job_data.input_buffer](f32* rgba_data, i32 w, i32 h) {
        const f32* b_data = get_b_source(input_buf, w, h);

        i64 pixel_count = static_cast<i64>(w) * h;
        for (i64 i = 0; i < pixel_count; ++i) {
            i64 idx = i * 4;
            if (b_data) {
                // Blend A and B by progress
                rgba_data[idx]     = fx::lerpf(rgba_data[idx],     b_data[idx],     progress);
                rgba_data[idx + 1] = fx::lerpf(rgba_data[idx + 1], b_data[idx + 1], progress);
                rgba_data[idx + 2] = fx::lerpf(rgba_data[idx + 2], b_data[idx + 2], progress);
                rgba_data[idx + 3] = fx::lerpf(rgba_data[idx + 3], b_data[idx + 3], progress);
            } else {
                // No B: fade A to black
                f32 inv = 1.0f - progress;
                rgba_data[idx]     *= inv;
                rgba_data[idx + 1] *= inv;
                rgba_data[idx + 2] *= inv;
                rgba_data[idx + 3] *= inv;
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// WipeNode - Hard or soft edge wipe in 4 directions
// For each pixel, compute position along wipe axis [0,1], use smoothstep
// around progress point with softness to blend A and B.
// ============================================================================

WipeNode::WipeNode() {
    add_input({"progress", "Progress", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"direction", "Direction", ValueType::Int,
               NodeValue(ValueType::Int, 0), false, false, false});
    add_input({"softness", "Softness", ValueType::Float,
               NodeValue(ValueType::Float, 0.02f), false, true, false});
}

NodePtr WipeNode::copy() const {
    return std::make_shared<WipeNode>();
}

void WipeNode::value(const NodeValueTable& input_values,
                     const NodeGlobals& globals,
                     NodeValueTable& output) const {
    f32 progress  = fx::clampf(read_f32(this, "progress", 0.0f), 0.0f, 1.0f);
    i32 direction = std::max(0, std::min(read_i32(this, "direction", 0), 3));
    f32 softness  = fx::clampf(read_f32(this, "softness", 0.02f), 0.0f, 0.5f);

    GenerateJobData job_data;
    job_data.input_buffer = input_values.get_buffer("input_buffer");

    job_data.process_fn = [progress, direction, softness, input_buf = job_data.input_buffer]
                          (f32* rgba_data, i32 w, i32 h) {
        const f32* b_data = get_b_source(input_buf, w, h);

        // Precompute inverse dimensions for normalization
        f32 inv_w = (w > 1) ? 1.0f / static_cast<f32>(w - 1) : 1.0f;
        f32 inv_h = (h > 1) ? 1.0f / static_cast<f32>(h - 1) : 1.0f;

        // Half softness for smoothstep edges around the progress point
        f32 half_soft = softness * 0.5f;

        fx::for_each_pixel_xy(rgba_data, w, h,
            [b_data, progress, direction, half_soft, inv_w, inv_h, w]
            (i32 x, i32 y, f32& r, f32& g, f32& b, f32& a) {
                // Compute normalized position along wipe axis [0,1]
                f32 pos = 0.0f;
                switch (direction) {
                case 0: // left-to-right
                    pos = static_cast<f32>(x) * inv_w;
                    break;
                case 1: // right-to-left
                    pos = 1.0f - static_cast<f32>(x) * inv_w;
                    break;
                case 2: // top-to-bottom
                    pos = static_cast<f32>(y) * inv_h;
                    break;
                case 3: // bottom-to-top
                    pos = 1.0f - static_cast<f32>(y) * inv_h;
                    break;
                }

                // Blend factor: 0 = show A, 1 = show B
                // smoothstep from (progress - half_soft) to (progress + half_soft)
                f32 edge0 = progress - half_soft;
                f32 edge1 = progress + half_soft;
                f32 t = fx::smoothstep(edge0, edge1, pos);

                if (b_data) {
                    i64 idx = (static_cast<i64>(y) * w + x) * 4;
                    r = fx::lerpf(r, b_data[idx],     t);
                    g = fx::lerpf(g, b_data[idx + 1], t);
                    b = fx::lerpf(b, b_data[idx + 2], t);
                    a = fx::lerpf(a, b_data[idx + 3], t);
                } else {
                    // No B: wipe A to black
                    f32 inv = 1.0f - t;
                    r *= inv;
                    g *= inv;
                    b *= inv;
                    a *= inv;
                }
            });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// SlideNode - Source A slides out while B slides in from the opposite side
// Compute offset in pixels = progress * dimension, sample A and B at shifted
// coordinates using fx::sample_bilinear.
// ============================================================================

SlideNode::SlideNode() {
    add_input({"progress", "Progress", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"direction", "Direction", ValueType::Int,
               NodeValue(ValueType::Int, 0), false, false, false});
}

NodePtr SlideNode::copy() const {
    return std::make_shared<SlideNode>();
}

void SlideNode::value(const NodeValueTable& input_values,
                      const NodeGlobals& globals,
                      NodeValueTable& output) const {
    f32 progress  = fx::clampf(read_f32(this, "progress", 0.0f), 0.0f, 1.0f);
    i32 direction = std::max(0, std::min(read_i32(this, "direction", 0), 3));

    GenerateJobData job_data;
    job_data.input_buffer = input_values.get_buffer("input_buffer");

    job_data.process_fn = [progress, direction, input_buf = job_data.input_buffer]
                          (f32* rgba_data, i32 w, i32 h) {
        const f32* b_data = get_b_source(input_buf, w, h);

        // Copy source A for sampling (since we overwrite rgba_data in-place)
        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src_a(rgba_data, rgba_data + pixel_count * 4);

        f32 fw = static_cast<f32>(w);
        f32 fh = static_cast<f32>(h);

        // Compute pixel offset based on direction and progress
        // A slides out in the given direction, B slides in from the opposite side
        f32 offset_x = 0.0f;
        f32 offset_y = 0.0f;
        switch (direction) {
        case 0: // left: A moves left, B enters from right
            offset_x = -progress * fw;
            break;
        case 1: // right: A moves right, B enters from left
            offset_x = progress * fw;
            break;
        case 2: // up: A moves up, B enters from bottom
            offset_y = -progress * fh;
            break;
        case 3: // down: A moves down, B enters from top
            offset_y = progress * fh;
            break;
        }

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                i64 dst_idx = (static_cast<i64>(oy) * w + ox) * 4;

                // Source coordinate for A (shifted by offset)
                f32 a_x = static_cast<f32>(ox) - offset_x;
                f32 a_y = static_cast<f32>(oy) - offset_y;

                // Source coordinate for B (shifted from opposite side)
                // B enters from the opposite direction, so its offset is reversed
                // and shifted by one full dimension
                f32 b_x = a_x;
                f32 b_y = a_y;
                switch (direction) {
                case 0: // B enters from right: shift B by +width
                    b_x = static_cast<f32>(ox) - offset_x - fw;
                    b_y = static_cast<f32>(oy);
                    break;
                case 1: // B enters from left: shift B by -width
                    b_x = static_cast<f32>(ox) - offset_x + fw;
                    b_y = static_cast<f32>(oy);
                    break;
                case 2: // B enters from bottom: shift B by +height
                    b_x = static_cast<f32>(ox);
                    b_y = static_cast<f32>(oy) - offset_y - fh;
                    break;
                case 3: // B enters from top: shift B by -height
                    b_x = static_cast<f32>(ox);
                    b_y = static_cast<f32>(oy) - offset_y + fh;
                    break;
                }

                // Check if A pixel is in bounds
                bool a_visible = (a_x >= 0.0f && a_x <= fw - 1.0f &&
                                  a_y >= 0.0f && a_y <= fh - 1.0f);
                // Check if B pixel is in bounds
                bool b_visible = b_data &&
                                 (b_x >= 0.0f && b_x <= fw - 1.0f &&
                                  b_y >= 0.0f && b_y <= fh - 1.0f);

                f32 pixel[4] = {0.0f, 0.0f, 0.0f, 0.0f};

                if (a_visible) {
                    fx::sample_bilinear(src_a.data(), w, h, a_x, a_y, pixel);
                } else if (b_visible) {
                    fx::sample_bilinear(b_data, w, h, b_x, b_y, pixel);
                }
                // else: transparent black (already zeroed)

                rgba_data[dst_idx]     = pixel[0];
                rgba_data[dst_idx + 1] = pixel[1];
                rgba_data[dst_idx + 2] = pixel[2];
                rgba_data[dst_idx + 3] = pixel[3];
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// ZoomNode - A zooms in (scales up) while fading out, B starts zoomed in and
// scales to normal while fading in. Blend by progress.
// ============================================================================

ZoomNode::ZoomNode() {
    add_input({"progress", "Progress", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"zoom_amount", "Zoom Amount", ValueType::Float,
               NodeValue(ValueType::Float, 2.0f), false, true, false});
}

NodePtr ZoomNode::copy() const {
    return std::make_shared<ZoomNode>();
}

void ZoomNode::value(const NodeValueTable& input_values,
                     const NodeGlobals& globals,
                     NodeValueTable& output) const {
    f32 progress    = fx::clampf(read_f32(this, "progress", 0.0f), 0.0f, 1.0f);
    f32 zoom_amount = fx::clampf(read_f32(this, "zoom_amount", 2.0f), 1.01f, 10.0f);

    GenerateJobData job_data;
    job_data.input_buffer = input_values.get_buffer("input_buffer");

    job_data.process_fn = [progress, zoom_amount, input_buf = job_data.input_buffer]
                          (f32* rgba_data, i32 w, i32 h) {
        const f32* b_data = get_b_source(input_buf, w, h);

        // Copy source A for sampling
        i64 pixel_count = static_cast<i64>(w) * h;
        std::vector<f32> src_a(rgba_data, rgba_data + pixel_count * 4);

        f32 cx = static_cast<f32>(w) * 0.5f;
        f32 cy = static_cast<f32>(h) * 0.5f;

        // A: scales from 1.0 to zoom_amount as progress goes 0 -> 1
        // scale_a > 1 means zooming in (magnifying), so inverse scale < 1
        f32 scale_a = fx::lerpf(1.0f, zoom_amount, progress);
        f32 inv_scale_a = 1.0f / scale_a;

        // B: scales from zoom_amount down to 1.0 as progress goes 0 -> 1
        f32 scale_b = fx::lerpf(zoom_amount, 1.0f, progress);
        f32 inv_scale_b = 1.0f / scale_b;

        // Opacity: A fades out, B fades in
        f32 alpha_a = 1.0f - progress;
        f32 alpha_b = progress;

        for (i32 oy = 0; oy < h; ++oy) {
            for (i32 ox = 0; ox < w; ++ox) {
                i64 dst_idx = (static_cast<i64>(oy) * w + ox) * 4;

                // Inverse map: output pixel -> source pixel for A
                // Zoom from center: src = center + (out - center) / scale
                f32 a_src_x = cx + (static_cast<f32>(ox) - cx) * inv_scale_a;
                f32 a_src_y = cy + (static_cast<f32>(oy) - cy) * inv_scale_a;

                f32 pixel_a[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                if (a_src_x >= 0.0f && a_src_x <= static_cast<f32>(w - 1) &&
                    a_src_y >= 0.0f && a_src_y <= static_cast<f32>(h - 1)) {
                    fx::sample_bilinear(src_a.data(), w, h, a_src_x, a_src_y, pixel_a);
                }

                f32 pixel_b[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                if (b_data) {
                    // Inverse map: output pixel -> source pixel for B
                    f32 b_src_x = cx + (static_cast<f32>(ox) - cx) * inv_scale_b;
                    f32 b_src_y = cy + (static_cast<f32>(oy) - cy) * inv_scale_b;

                    if (b_src_x >= 0.0f && b_src_x <= static_cast<f32>(w - 1) &&
                        b_src_y >= 0.0f && b_src_y <= static_cast<f32>(h - 1)) {
                        fx::sample_bilinear(b_data, w, h, b_src_x, b_src_y, pixel_b);
                    }
                }

                // Blend: weighted sum by opacity
                rgba_data[dst_idx]     = pixel_a[0] * alpha_a + pixel_b[0] * alpha_b;
                rgba_data[dst_idx + 1] = pixel_a[1] * alpha_a + pixel_b[1] * alpha_b;
                rgba_data[dst_idx + 2] = pixel_a[2] * alpha_a + pixel_b[2] * alpha_b;
                rgba_data[dst_idx + 3] = pixel_a[3] * alpha_a + pixel_b[3] * alpha_b;
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// IrisNode - Expanding shape from center reveals B underneath A
// Shape types: 0=circle (Euclidean), 1=diamond (Manhattan), 2=rectangle (Chebyshev)
// Distance is normalized, compared against progress with smoothstep softness.
// ============================================================================

IrisNode::IrisNode() {
    add_input({"progress", "Progress", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"center_x", "Center X", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"center_y", "Center Y", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
    add_input({"shape", "Shape", ValueType::Int,
               NodeValue(ValueType::Int, 0), false, false, false});
    add_input({"softness", "Softness", ValueType::Float,
               NodeValue(ValueType::Float, 0.02f), false, true, false});
}

NodePtr IrisNode::copy() const {
    return std::make_shared<IrisNode>();
}

void IrisNode::value(const NodeValueTable& input_values,
                     const NodeGlobals& globals,
                     NodeValueTable& output) const {
    f32 progress = fx::clampf(read_f32(this, "progress", 0.0f), 0.0f, 1.0f);
    f32 center_x = fx::clampf(read_f32(this, "center_x", 0.5f), 0.0f, 1.0f);
    f32 center_y = fx::clampf(read_f32(this, "center_y", 0.5f), 0.0f, 1.0f);
    i32 shape    = std::max(0, std::min(read_i32(this, "shape", 0), 2));
    f32 softness = fx::clampf(read_f32(this, "softness", 0.02f), 0.0f, 0.5f);

    GenerateJobData job_data;
    job_data.input_buffer = input_values.get_buffer("input_buffer");

    job_data.process_fn = [progress, center_x, center_y, shape, softness,
                           input_buf = job_data.input_buffer]
                          (f32* rgba_data, i32 w, i32 h) {
        const f32* b_data = get_b_source(input_buf, w, h);

        f32 fw = static_cast<f32>(w);
        f32 fh = static_cast<f32>(h);

        // Center in normalized coordinates
        f32 cx = center_x;
        f32 cy = center_y;

        // Compute the maximum possible distance from center to any corner
        // in normalized coordinates, used to normalize distances to [0,1]
        f32 max_dist = 0.0f;
        // Check all four corners
        f32 corners_x[4] = {0.0f, 1.0f, 0.0f, 1.0f};
        f32 corners_y[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        for (i32 i = 0; i < 4; ++i) {
            f32 dx = std::abs(corners_x[i] - cx);
            f32 dy = std::abs(corners_y[i] - cy);
            f32 d = 0.0f;
            switch (shape) {
            case 0: // circle: Euclidean distance
                d = std::sqrt(dx * dx + dy * dy);
                break;
            case 1: // diamond: Manhattan distance
                d = dx + dy;
                break;
            case 2: // rectangle: Chebyshev distance
                d = std::max(dx, dy);
                break;
            }
            if (d > max_dist) max_dist = d;
        }
        if (max_dist < 1e-7f) max_dist = 1.0f;
        f32 inv_max_dist = 1.0f / max_dist;

        f32 half_soft = softness * 0.5f;

        fx::for_each_pixel_xy(rgba_data, w, h,
            [b_data, progress, cx, cy, shape, half_soft, inv_max_dist, fw, fh, w]
            (i32 x, i32 y, f32& r, f32& g, f32& b, f32& a) {
                // Pixel position in normalized [0,1] coordinates
                f32 nx = (fw > 1.0f) ? static_cast<f32>(x) / (fw - 1.0f) : 0.5f;
                f32 ny = (fh > 1.0f) ? static_cast<f32>(y) / (fh - 1.0f) : 0.5f;

                f32 dx = std::abs(nx - cx);
                f32 dy = std::abs(ny - cy);

                // Compute distance based on shape type
                f32 dist = 0.0f;
                switch (shape) {
                case 0: // circle: Euclidean
                    dist = std::sqrt(dx * dx + dy * dy);
                    break;
                case 1: // diamond: Manhattan
                    dist = dx + dy;
                    break;
                case 2: // rectangle: Chebyshev
                    dist = std::max(dx, dy);
                    break;
                }

                // Normalize distance to [0,1]
                f32 norm_dist = dist * inv_max_dist;

                // Blend factor: inside the iris shape = show B, outside = show A
                // As progress increases, the shape expands, revealing more B
                // t = 1 where norm_dist < progress (inside iris -> show B)
                // t = 0 where norm_dist > progress (outside iris -> show A)
                f32 edge0 = progress - half_soft;
                f32 edge1 = progress + half_soft;
                // Invert: pixels closer to center (small dist) should show B first
                f32 t = 1.0f - fx::smoothstep(edge0, edge1, norm_dist);

                if (b_data) {
                    i64 idx = (static_cast<i64>(y) * w + x) * 4;
                    r = fx::lerpf(r, b_data[idx],     t);
                    g = fx::lerpf(g, b_data[idx + 1], t);
                    b = fx::lerpf(b, b_data[idx + 2], t);
                    a = fx::lerpf(a, b_data[idx + 3], t);
                } else {
                    // No B: iris reveals black
                    f32 inv = 1.0f - t;
                    r *= inv;
                    g *= inv;
                    b *= inv;
                    a *= inv;
                }
            });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
