// hola/effects/blend_effects.cpp - Blend/compositing effect nodes
#include "hola/effects/blend_effects.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <cstring>
#include <algorithm>

namespace hola {

// helper: safe param reads
static f32 read_f32(const Node* node, const char* id, f32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<f32>(); } catch (...) {}
    return def;
}
static i32 read_i32(const Node* node, const char* id, i32 def) {
    try { auto v = node->get_value(id); if (!v.is_null()) return v.get<i32>(); } catch (...) {}
    return def;
}

// ============================================================================
// Blend mode math helpers (all per-channel, inputs in [0,1])
// ============================================================================

namespace blend {

inline f32 normal(f32 /*a*/, f32 b) {
    return b;
}

inline f32 multiply(f32 a, f32 b) {
    return a * b;
}

inline f32 screen(f32 a, f32 b) {
    return 1.0f - (1.0f - a) * (1.0f - b);
}

inline f32 overlay(f32 a, f32 b) {
    // base = a, blend = b
    return (a < 0.5f) ? (2.0f * a * b) : (1.0f - 2.0f * (1.0f - a) * (1.0f - b));
}

inline f32 soft_light(f32 a, f32 b) {
    // Pegtop formula: (1 - 2b)*a^2 + 2b*a
    return (1.0f - 2.0f * b) * a * a + 2.0f * b * a;
}

inline f32 hard_light(f32 a, f32 b) {
    // overlay with layers swapped: base=b, blend=a -> overlay(b, a)
    return (b < 0.5f) ? (2.0f * a * b) : (1.0f - 2.0f * (1.0f - a) * (1.0f - b));
}

inline f32 color_dodge(f32 a, f32 b) {
    if (b >= 1.0f) return 1.0f;
    return fx::clampf(a / (1.0f - b), 0.0f, 1.0f);
}

inline f32 color_burn(f32 a, f32 b) {
    if (b <= 0.0f) return 0.0f;
    return fx::clampf(1.0f - (1.0f - a) / b, 0.0f, 1.0f);
}

inline f32 darken(f32 a, f32 b) {
    return std::min(a, b);
}

inline f32 lighten(f32 a, f32 b) {
    return std::max(a, b);
}

inline f32 difference(f32 a, f32 b) {
    return std::abs(a - b);
}

inline f32 exclusion(f32 a, f32 b) {
    return a + b - 2.0f * a * b;
}

inline f32 add(f32 a, f32 b) {
    return fx::clampf(a + b, 0.0f, 1.0f);
}

inline f32 subtract(f32 a, f32 b) {
    return fx::clampf(a - b, 0.0f, 1.0f);
}

// Apply a per-channel blend function
using BlendFn = f32(*)(f32, f32);

inline BlendFn get_channel_fn(i32 mode) {
    switch (mode) {
    case 0:  return normal;
    case 1:  return multiply;
    case 2:  return screen;
    case 3:  return overlay;
    case 4:  return soft_light;
    case 5:  return hard_light;
    case 6:  return color_dodge;
    case 7:  return color_burn;
    case 8:  return darken;
    case 9:  return lighten;
    case 10: return difference;
    case 11: return exclusion;
    case 12: return add;
    case 13: return subtract;
    default: return normal;
    }
}

} // namespace blend

// ============================================================================
// BlendNode - 16 blend modes
// ============================================================================

BlendNode::BlendNode() {
    // Connectable input: the foreground (blend) layer
    add_input({"input", "Input", ValueType::None,
               NodeValue(), false, false, true});
    // Blend mode selector (0-15)
    add_input({"mode", "Mode", ValueType::Int,
               NodeValue(ValueType::Int, 0), false, false, false});
    // Opacity [0, 1]
    add_input({"opacity", "Opacity", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
}

NodePtr BlendNode::copy() const {
    return std::make_shared<BlendNode>();
}

void BlendNode::value(const NodeValueTable& input_values,
                      const NodeGlobals& globals,
                      NodeValueTable& output) const {
    i32 mode = read_i32(this, "mode", 0);
    f32 opacity = fx::clampf(read_f32(this, "opacity", 1.0f), 0.0f, 1.0f);

    // Clamp mode to valid range
    if (mode < 0 || mode > 15) mode = 0;

    GenerateJobData job_data;

    // Try to get the input buffer (foreground/blend layer) from the connected node
    auto input_val = input_values.get("input");
    if (!input_val.is_null()) {
        try {
            auto input_job = input_val.get<RenderJob>();
            if (input_job.type == JobType::Generate) {
                auto input_gen = std::any_cast<GenerateJobData>(input_job.data);
                job_data.input_buffer = input_gen.input_buffer;
            }
        } catch (...) {}
    }

    job_data.process_fn = [mode, opacity, input_buf = job_data.input_buffer](f32* rgba_data, i32 w, i32 h) {
        i64 pixel_count = static_cast<i64>(w) * h;
        i64 buf_size = pixel_count * 4;

        // Blend layer data: from input_buffer, or transparent black
        const f32* blend_data = nullptr;
        std::vector<f32> blend_fallback;

        if (input_buf && input_buf->data()) {
            // Interpret input_buffer as f32 RGBA
            i64 expected_bytes = buf_size * static_cast<i64>(sizeof(f32));
            if (static_cast<i64>(input_buf->size()) >= expected_bytes) {
                blend_data = reinterpret_cast<const f32*>(input_buf->data());
            }
        }

        if (!blend_data) {
            // No blend layer: transparent black
            blend_fallback.resize(static_cast<size_t>(buf_size), 0.0f);
            blend_data = blend_fallback.data();
        }

        // HSL-based modes (14: Hue, 15: Saturation) need special handling
        bool is_hsl_mode = (mode == 14 || mode == 15);

        if (is_hsl_mode) {
            for (i64 i = 0; i < pixel_count; ++i) {
                i64 idx = i * 4;
                f32 base_r = rgba_data[idx];
                f32 base_g = rgba_data[idx + 1];
                f32 base_b = rgba_data[idx + 2];
                f32 base_a = rgba_data[idx + 3];

                f32 bld_r = blend_data[idx];
                f32 bld_g = blend_data[idx + 1];
                f32 bld_b = blend_data[idx + 2];
                f32 bld_a = blend_data[idx + 3];

                // Convert both to HSL
                f32 base_h, base_s, base_l;
                f32 bld_h, bld_s, bld_l;
                fx::rgb_to_hsl(base_r, base_g, base_b, base_h, base_s, base_l);
                fx::rgb_to_hsl(bld_r, bld_g, bld_b, bld_h, bld_s, bld_l);

                f32 out_h, out_s, out_l;
                if (mode == 14) {
                    // Hue: take hue from blend, sat+lum from base
                    out_h = bld_h;
                    out_s = base_s;
                    out_l = base_l;
                } else {
                    // Saturation: take sat from blend, hue+lum from base
                    out_h = base_h;
                    out_s = bld_s;
                    out_l = base_l;
                }

                f32 res_r, res_g, res_b;
                fx::hsl_to_rgb(out_h, out_s, out_l, res_r, res_g, res_b);

                // Final composite: lerp(base, blended, opacity * blend_alpha)
                f32 factor = opacity * bld_a;
                rgba_data[idx]     = fx::lerpf(base_r, res_r, factor);
                rgba_data[idx + 1] = fx::lerpf(base_g, res_g, factor);
                rgba_data[idx + 2] = fx::lerpf(base_b, res_b, factor);
                // Alpha: Porter-Duff "over"
                rgba_data[idx + 3] = base_a + bld_a * opacity * (1.0f - base_a);
            }
        } else {
            // Channel-based blend modes (0-13)
            blend::BlendFn fn = blend::get_channel_fn(mode);

            for (i64 i = 0; i < pixel_count; ++i) {
                i64 idx = i * 4;
                f32 base_r = rgba_data[idx];
                f32 base_g = rgba_data[idx + 1];
                f32 base_b = rgba_data[idx + 2];
                f32 base_a = rgba_data[idx + 3];

                f32 bld_r = blend_data[idx];
                f32 bld_g = blend_data[idx + 1];
                f32 bld_b = blend_data[idx + 2];
                f32 bld_a = blend_data[idx + 3];

                // Apply blend function per channel
                f32 res_r = fn(base_r, bld_r);
                f32 res_g = fn(base_g, bld_g);
                f32 res_b = fn(base_b, bld_b);

                // Final composite: lerp(base, blended, opacity * blend_alpha)
                f32 factor = opacity * bld_a;
                rgba_data[idx]     = fx::lerpf(base_r, res_r, factor);
                rgba_data[idx + 1] = fx::lerpf(base_g, res_g, factor);
                rgba_data[idx + 2] = fx::lerpf(base_b, res_b, factor);
                // Alpha: Porter-Duff "over"
                rgba_data[idx + 3] = base_a + bld_a * opacity * (1.0f - base_a);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

// ============================================================================
// OpacityNode - simple alpha multiplier
// ============================================================================

OpacityNode::OpacityNode() {
    add_input({"opacity", "Opacity", ValueType::Float,
               NodeValue(ValueType::Float, 1.0f), false, true, false});
}

NodePtr OpacityNode::copy() const {
    return std::make_shared<OpacityNode>();
}

void OpacityNode::value(const NodeValueTable& input_values,
                        const NodeGlobals& globals,
                        NodeValueTable& output) const {
    f32 opacity = fx::clampf(read_f32(this, "opacity", 1.0f), 0.0f, 1.0f);

    GenerateJobData job_data;
    job_data.process_fn = [opacity](f32* rgba_data, i32 w, i32 h) {
        fx::for_each_pixel(rgba_data, w, h, [opacity](f32& r, f32& g, f32& b, f32& a) {
            a *= opacity;
        });
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
