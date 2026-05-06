// hola/text/rasterizer.h - Text rasterization to image
#pragma once

#include "hola/text/layout.h"
#include "hola/text/font.h"
#include "hola/img/image.h"
#include "hola/core/status.h"
#include <memory>

namespace hola::text {

struct RenderTextParams {
    TextStyle style;
    f32 max_width = 0;          // 0 = no wrapping
    u32 background_color = 0;   // 0 = transparent
    i32 padding = 4;            // pixels of padding around text
    bool anti_alias = true;
};

// Render text to an RGBA image
Result<std::shared_ptr<img::Image>> render_text(
    std::string_view text,
    const RenderTextParams& params);

// Render a TextLayout to an image (for pre-computed layouts)
Result<std::shared_ptr<img::Image>> render_layout(
    const TextLayout& layout,
    const TextStyle& style,
    i32 padding = 4,
    u32 background_color = 0);

// Render text as an overlay on an existing image
Result<std::shared_ptr<img::Image>> render_text_overlay(
    const img::Image& background,
    std::string_view text,
    const TextStyle& style,
    f32 x, f32 y);

// Render a single glyph to an image (for glyph atlas building)
Result<std::shared_ptr<img::Image>> render_glyph(
    const GlyphData& glyph,
    f32 font_size,
    u32 color = 0xFFFFFFFF,
    bool anti_alias = true);

} // namespace hola::text
