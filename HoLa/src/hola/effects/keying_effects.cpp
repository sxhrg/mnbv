// hola/effects/keying_effects.cpp - 抠像/遮罩效果节点实现
#include "hola/effects/keying_effects.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

namespace hola {

// helper: safe param readers (same pattern as blur_effects.cpp)
static f32 read_f32(const Node* node, const char* id, f32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<f32>(); } catch (...) {}
    return def;
}
static bool read_bool(const Node* node, const char* id, bool def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<bool>(); } catch (...) {}
    return def;
}

// ============================================================================
// ChromaKeyNode - 色度抠像 (YCbCr 色度距离, smoothstep 遮罩, 溢色抑制)
// ============================================================================

ChromaKeyNode::ChromaKeyNode() {
    // key_color: RGBA float, default green (0,1,0,1)
    // Stored as 4 separate floats for Vec4 input
    add_input({"key_color_r", "Key Color R", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"key_color_g", "Key Color G", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"key_color_b", "Key Color B", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"key_color_a", "Key Color A", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"tolerance", "Tolerance", ValueType::Float,
               NodeValue(ValueType::Float, 0.3f), false, true, false});
    add_input({"softness", "Softness", ValueType::Float,
               NodeValue(ValueType::Float, 0.1f), false, true, false});
    add_input({"spill_suppression", "Spill Suppression", ValueType::Float,
               NodeValue(ValueType::Float, 0.5f), false, true, false});
}

NodePtr ChromaKeyNode::copy() const {
    return std::make_shared<ChromaKeyNode>();
}

void ChromaKeyNode::value(const NodeValueTable& input_values,
                          const NodeGlobals& globals,
                          NodeValueTable& output) const {
    f32 key_r = fx::clampf(read_f32(this, "key_color_r", 0.0f), 0.0f, 1.0f);
    f32 key_g = fx::clampf(read_f32(this, "key_color_g", 1.0f), 0.0f, 1.0f);
    f32 key_b = fx::clampf(read_f32(this, "key_color_b", 0.0f), 0.0f, 1.0f);
    f32 tolerance = fx::clampf(read_f32(this, "tolerance", 0.3f), 0.0f, 1.0f);
    f32 softness  = fx::clampf(read_f32(this, "softness", 0.1f), 0.0f, 1.0f);
    f32 spill_sup = fx::clampf(read_f32(this, "spill_suppression", 0.5f), 0.0f, 1.0f);

    // Convert key color to YCbCr
    f32 key_y, key_cb, key_cr;
    fx::rgb_to_ycbcr(key_r, key_g, key_b, key_y, key_cb, key_cr);

    GenerateJobData job_data;
    job_data.process_fn = [key_cb, key_cr, key_r, key_g, key_b,
                           tolerance, softness, spill_sup](f32* data, i32 w, i32 h) {
        // Precompute edge thresholds for smoothstep
        f32 inner_edge = tolerance;
        f32 outer_edge = tolerance + softness;

        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            // Convert pixel to YCbCr
            f32 py, pcb, pcr;
            fx::rgb_to_ycbcr(r, g, b, py, pcb, pcr);

            // Chroma distance in CbCr plane (Euclidean)
            f32 dcb = pcb - key_cb;
            f32 dcr = pcr - key_cr;
            f32 chroma_dist = std::sqrt(dcb * dcb + dcr * dcr);

            // Generate matte: 1.0 = fully opaque (keep), 0.0 = fully transparent (remove)
            // Pixels close to key color get low matte, far pixels get high matte
            f32 matte;
            if (outer_edge <= inner_edge) {
                // No softness: hard key
                matte = (chroma_dist <= inner_edge) ? 0.0f : 1.0f;
            } else {
                // smoothstep produces 0 at inner_edge, 1 at outer_edge
                matte = fx::smoothstep(inner_edge, outer_edge, chroma_dist);
            }

            // Spill suppression: reduce the key color component in non-fully-keyed pixels
            if (spill_sup > 0.0f && matte > 0.0f) {
                // Compute how much of the key chroma is present
                f32 spill_amount = 1.0f - fx::clampf(chroma_dist / (outer_edge + 1e-6f), 0.0f, 1.0f);
                f32 suppress = spill_amount * spill_sup;

                // Desaturate toward the luminance to suppress spill
                f32 lum = fx::luminance(r, g, b);
                r = fx::lerpf(r, lum, suppress * (1.0f - matte + matte * 0.3f));
                g = fx::lerpf(g, lum, suppress * (1.0f - matte + matte * 0.3f));
                b = fx::lerpf(b, lum, suppress * (1.0f - matte + matte * 0.3f));
            }

            // Multiply alpha by matte
            a *= matte;
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// LumaKeyNode - 亮度抠像 (基于 BT.709 亮度的阈值遮罩)
// ============================================================================

LumaKeyNode::LumaKeyNode() {
    add_input({"low_threshold", "Low Threshold", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"high_threshold", "High Threshold", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
    add_input({"softness", "Softness", ValueType::Float,
               NodeValue(ValueType::Float, 0.0f), false, true, false});
    add_input({"invert", "Invert", ValueType::Bool,
               NodeValue(ValueType::Bool, false), false, true, false});
}

NodePtr LumaKeyNode::copy() const {
    return std::make_shared<LumaKeyNode>();
}

void LumaKeyNode::value(const NodeValueTable& input_values,
                         const NodeGlobals& globals,
                         NodeValueTable& output) const {
    f32 low_thresh  = fx::clampf(read_f32(this, "low_threshold", 0.0f), 0.0f, 1.0f);
    f32 high_thresh = fx::clampf(read_f32(this, "high_threshold", 1.0f), 0.0f, 1.0f);
    f32 softness    = fx::clampf(read_f32(this, "softness", 0.0f), 0.0f, 1.0f);
    bool invert     = read_bool(this, "invert", false);

    GenerateJobData job_data;
    job_data.process_fn = [low_thresh, high_thresh, softness, invert](f32* data, i32 w, i32 h) {
        // Compute soft edges
        f32 soft_low_inner  = low_thresh;
        f32 soft_low_outer  = low_thresh - softness;   // below low: transparent
        f32 soft_high_inner = high_thresh;
        f32 soft_high_outer = high_thresh + softness;   // above high: transparent

        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            f32 lum = fx::luminance(r, g, b);

            // Matte: 1.0 = keep (luminance within range), 0.0 = remove
            f32 matte = 1.0f;

            // Lower edge: fade out below low_threshold
            if (softness > 0.0f && soft_low_outer < soft_low_inner) {
                matte *= fx::smoothstep(soft_low_outer, soft_low_inner, lum);
            } else {
                if (lum < low_thresh) matte = 0.0f;
            }

            // Upper edge: fade out above high_threshold
            if (softness > 0.0f && soft_high_inner < soft_high_outer) {
                // smoothstep returns 0->1 as lum goes from inner to outer
                // We want 1->0, so invert
                matte *= 1.0f - fx::smoothstep(soft_high_inner, soft_high_outer, lum);
            } else {
                if (lum > high_thresh) matte = 0.0f;
            }

            if (invert) matte = 1.0f - matte;

            a *= matte;
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// DifferenceKeyNode - 差值抠像 (与参考帧的 RGB 欧氏距离)
// ============================================================================

DifferenceKeyNode::DifferenceKeyNode() {
    add_input({"threshold", "Threshold", ValueType::Float,
               NodeValue(ValueType::Float, 0.1f), false, true, false});
    add_input({"softness", "Softness", ValueType::Float,
               NodeValue(ValueType::Float, 0.05f), false, true, false});
}

NodePtr DifferenceKeyNode::copy() const {
    return std::make_shared<DifferenceKeyNode>();
}

void DifferenceKeyNode::value(const NodeValueTable& input_values,
                               const NodeGlobals& globals,
                               NodeValueTable& output) const {
    f32 threshold = fx::clampf(read_f32(this, "threshold", 0.1f), 0.0f, 1.0f);
    f32 softness  = fx::clampf(read_f32(this, "softness", 0.05f), 0.0f, 1.0f);

    GenerateJobData job_data;

    // Grab the input_buffer from the upstream (reference/clean plate)
    job_data.input_buffer = input_values.has("input_buffer")
        ? input_values.get("input_buffer").get<BufferPtr>()
        : nullptr;

    job_data.process_fn = [threshold, softness, ref_buf = job_data.input_buffer](
                              f32* data, i32 w, i32 h) {
        if (!ref_buf) return; // No reference buffer, nothing to diff against

        const f32* ref = reinterpret_cast<const f32*>(ref_buf->data());
        if (!ref) return;

        f32 inner_edge = threshold;
        f32 outer_edge = threshold + softness;

        i64 count = static_cast<i64>(w) * h;
        for (i64 i = 0; i < count; ++i) {
            i64 idx = i * 4;
            f32 r = data[idx];
            f32 g = data[idx + 1];
            f32 b = data[idx + 2];

            f32 rr = ref[idx];
            f32 rg = ref[idx + 1];
            f32 rb = ref[idx + 2];

            // RGB Euclidean distance (normalized: max possible = sqrt(3) ~ 1.732)
            f32 dr = r - rr;
            f32 dg = g - rg;
            f32 db = b - rb;
            f32 dist = std::sqrt(dr * dr + dg * dg + db * db);

            // Matte: pixels similar to reference -> transparent (0), different -> opaque (1)
            f32 matte;
            if (outer_edge <= inner_edge) {
                matte = (dist <= inner_edge) ? 0.0f : 1.0f;
            } else {
                matte = fx::smoothstep(inner_edge, outer_edge, dist);
            }

            data[idx + 3] *= matte;
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// SpillSuppressionNode - 溢色抑制 (HSL 色相范围去饱和)
// ============================================================================

SpillSuppressionNode::SpillSuppressionNode() {
    add_input({"key_hue", "Key Hue", ValueType::Float,
               NodeValue(ValueType::Float, 120.0f), false, true, false});
    add_input({"suppression_range", "Suppression Range", ValueType::Float,
               NodeValue(ValueType::Float, 60.0f), false, true, false});
    add_input({"strength", "Strength", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
}

NodePtr SpillSuppressionNode::copy() const {
    return std::make_shared<SpillSuppressionNode>();
}

void SpillSuppressionNode::value(const NodeValueTable& input_values,
                                  const NodeGlobals& globals,
                                  NodeValueTable& output) const {
    f32 key_hue    = fx::clampf(read_f32(this, "key_hue", 120.0f), 0.0f, 360.0f);
    f32 sup_range  = fx::clampf(read_f32(this, "suppression_range", 60.0f), 0.0f, 180.0f);
    f32 strength   = fx::clampf(read_f32(this, "strength", 1.0f), 0.0f, 1.0f);

    GenerateJobData job_data;
    job_data.process_fn = [key_hue, sup_range, strength](f32* data, i32 w, i32 h) {
        if (strength <= 0.0f || sup_range <= 0.0f) return;

        // Normalize key hue to [0, 1] for fx::rgb_to_hsl (which returns h in [0, 1])
        f32 key_hue_norm = key_hue / 360.0f;
        f32 half_range_norm = (sup_range * 0.5f) / 360.0f;

        fx::for_each_pixel(data, w, h, [&](f32& r, f32& g, f32& b, f32& a) {
            f32 ph, ps, pl;
            fx::rgb_to_hsl(r, g, b, ph, ps, pl);

            // Skip achromatic pixels
            if (ps < 1e-6f) return;

            // Compute angular distance on the hue circle [0, 0.5]
            f32 hue_diff = std::abs(ph - key_hue_norm);
            if (hue_diff > 0.5f) hue_diff = 1.0f - hue_diff;

            // Check if pixel hue falls within suppression range
            if (hue_diff < half_range_norm) {
                // Compute suppression factor: stronger near key hue center
                // At hue_diff == 0 -> full suppression, at hue_diff == half_range -> no suppression
                f32 factor = 1.0f - (hue_diff / half_range_norm);
                factor *= strength;

                // Desaturate by reducing saturation
                f32 new_s = ps * (1.0f - factor);

                // Convert back to RGB
                fx::hsl_to_rgb(ph, new_s, pl, r, g, b);
            }
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
