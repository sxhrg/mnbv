// hola/text/layout.h - Text layout engine
#pragma once

#include "hola/text/font.h"
#include "hola/algo/vec.h"
#include <string>
#include <vector>

namespace hola::text {

enum class TextAlign { Left, Center, Right, Justify };
enum class TextBaseline { Top, Middle, Bottom, Alphabetic };

struct TextStyle {
    std::shared_ptr<Font> font;
    f32 font_size = 16.0f;
    u32 color = 0xFFFFFFFF;
    f32 letter_spacing = 0.0f;
    f32 line_spacing = 1.2f;
    TextAlign align = TextAlign::Left;
    TextBaseline baseline = TextBaseline::Alphabetic;
    bool bold = false;
    bool italic = false;
    bool underline = false;
};

struct LayoutGlyph {
    u32 codepoint = 0;
    algo::Vec2 position;
    f32 advance = 0;
    f32 font_size = 0;
    f32 outline_scale = 1.0f;
    u32 color = 0xFFFFFFFF;
    const GlyphData* glyph_data = nullptr;
};

struct TextLayout {
    std::vector<LayoutGlyph> glyphs;
    f32 total_width = 0;
    f32 total_height = 0;
    i32 line_count = 0;

    struct BBox { f32 x, y, w, h; };
    BBox bounding_box() const;
};

TextLayout layout_line(std::string_view text, const TextStyle& style);
TextLayout layout_text(std::string_view text, const TextStyle& style, f32 max_width = 0);
algo::Vec2 measure_text(std::string_view text, const TextStyle& style);
i32 hit_test(const TextLayout& layout, algo::Vec2 point);

} // namespace hola::text
