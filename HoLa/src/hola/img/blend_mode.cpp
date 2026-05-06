// hola/img/blend_mode.cpp - 图层混合与通道合成实现
#include "hola/img/blend_mode.h"

#include <algorithm>
#include <cmath>

namespace hola::img {

namespace {

inline f32 clamp01(f32 v) {
    return std::max(0.0f, std::min(1.0f, v));
}

} // anonymous namespace

f32 blend_pixel(f32 base, f32 blend, BlendModeEx mode) {
    switch (mode) {
    case BlendModeEx::Normal:
        return blend;
    case BlendModeEx::Multiply:
        return base * blend;
    case BlendModeEx::Screen:
        return 1.0f - (1.0f - base) * (1.0f - blend);
    case BlendModeEx::Overlay:
        return base < 0.5f
            ? 2.0f * base * blend
            : 1.0f - 2.0f * (1.0f - base) * (1.0f - blend);
    case BlendModeEx::SoftLight: {
        // Pegtop formula
        return (1.0f - 2.0f * blend) * base * base + 2.0f * blend * base;
    }
    case BlendModeEx::HardLight:
        return blend < 0.5f
            ? 2.0f * base * blend
            : 1.0f - 2.0f * (1.0f - base) * (1.0f - blend);
    case BlendModeEx::Darken:
        return std::min(base, blend);
    case BlendModeEx::Lighten:
        return std::max(base, blend);
    case BlendModeEx::ColorDodge:
        if (blend >= 1.0f) return 1.0f;
        return clamp01(base / (1.0f - blend));
    case BlendModeEx::ColorBurn:
        if (blend <= 0.0f) return 0.0f;
        return clamp01(1.0f - (1.0f - base) / blend);
    case BlendModeEx::Difference:
        return std::abs(base - blend);
    case BlendModeEx::Exclusion:
        return base + blend - 2.0f * base * blend;
    case BlendModeEx::Add:
        return clamp01(base + blend);
    case BlendModeEx::Subtract:
        return clamp01(base - blend);
    }
    return blend;
}

void blend_rgba(const f32* base, const f32* blend, f32* out,
                BlendModeEx mode, f32 opacity) {
    f32 src_a = blend[3] * opacity;
    f32 dst_a = base[3];

    // Porter-Duff src-over compositing
    f32 out_a = src_a + dst_a * (1.0f - src_a);

    if (out_a < 1e-6f) {
        out[0] = out[1] = out[2] = 0.0f;
        out[3] = 0.0f;
        return;
    }

    for (i32 c = 0; c < 3; ++c) {
        f32 blended = blend_pixel(base[c], blend[c], mode);
        // 混合后与base按opacity插值，再做alpha合成
        f32 mixed = base[c] * (1.0f - src_a) + blended * src_a;
        out[c] = clamp01(mixed / out_a * out_a); // simplified: just mixed
        out[c] = clamp01(mixed);
    }
    out[3] = clamp01(out_a);
}

void blend_scanline(const f32* base, const f32* blend, f32* out,
                    i32 pixel_count, i32 channels,
                    BlendModeEx mode, f32 opacity) {
    if (channels == 4) {
        for (i32 i = 0; i < pixel_count; ++i) {
            blend_rgba(base + i * 4, blend + i * 4, out + i * 4, mode, opacity);
        }
    } else {
        // 无alpha通道：直接逐通道混合
        for (i32 i = 0; i < pixel_count; ++i) {
            for (i32 c = 0; c < channels; ++c) {
                i32 idx = i * channels + c;
                f32 blended = blend_pixel(base[idx], blend[idx], mode);
                out[idx] = clamp01(blended * opacity + base[idx] * (1.0f - opacity));
            }
        }
    }
}

void channel_op_scanline(f32* data, i32 count, ChannelOp op, f32 fill_value) {
    switch (op) {
    case ChannelOp::Copy:
        // no-op: data already in place
        break;
    case ChannelOp::Invert:
        for (i32 i = 0; i < count; ++i) {
            data[i] = 1.0f - data[i];
        }
        break;
    case ChannelOp::Fill:
        for (i32 i = 0; i < count; ++i) {
            data[i] = fill_value;
        }
        break;
    case ChannelOp::Swap:
        // 交换相邻对
        for (i32 i = 0; i + 1 < count; i += 2) {
            f32 tmp = data[i];
            data[i] = data[i + 1];
            data[i + 1] = tmp;
        }
        break;
    }
}

} // namespace hola::img
