// hola/text/shaper.h - Basic text shaping
#pragma once

#include "hola/text/font.h"
#include <string>
#include <vector>

namespace hola::text {

struct ShapedGlyph {
    u32 codepoint = 0;
    u32 glyph_index = 0;
    f32 x_advance = 0;
    f32 y_advance = 0;
    f32 x_offset = 0;
    f32 y_offset = 0;
    i32 cluster = 0;
};

std::vector<ShapedGlyph> shape_text(std::string_view text, const Font& font, f32 font_size);

std::vector<u32> utf8_to_codepoints(std::string_view text);
std::string codepoints_to_utf8(const std::vector<u32>& codepoints);

enum class BidiDirection { LTR, RTL };

struct BidiRun {
    i32 start = 0;
    i32 length = 0;
    BidiDirection direction = BidiDirection::LTR;
};

std::vector<BidiRun> analyze_bidi(const std::vector<u32>& codepoints);

} // namespace hola::text
