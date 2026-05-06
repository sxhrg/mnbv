// hola/img/blend_mode.h - 图层混合与通道合成
#pragma once

#include "hola/core/types.h"

namespace hola::img {

enum class BlendModeEx : i32 {
    Normal,
    Multiply,
    Screen,
    Overlay,
    SoftLight,
    HardLight,
    Darken,
    Lighten,
    ColorDodge,
    ColorBurn,
    Difference,
    Exclusion,
    Add,
    Subtract,
};

enum class ChannelOp : i32 {
    Copy,
    Invert,
    Fill,
    Swap,
};

f32 blend_pixel(f32 base, f32 blend, BlendModeEx mode);

void blend_rgba(const f32* base, const f32* blend, f32* out,
                BlendModeEx mode, f32 opacity = 1.0f);

void blend_scanline(const f32* base, const f32* blend, f32* out,
                    i32 pixel_count, i32 channels,
                    BlendModeEx mode, f32 opacity = 1.0f);

void channel_op_scanline(f32* data, i32 count, ChannelOp op,
                         f32 fill_value = 0.0f);

} // namespace hola::img
