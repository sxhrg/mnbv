// hola/text/shaper.cpp - Basic text shaping implementation
#include "hola/text/shaper.h"

namespace hola::text {

std::vector<u32> utf8_to_codepoints(std::string_view text) {
    std::vector<u32> result;
    result.reserve(text.size());

    for (size_t i = 0; i < text.size(); ) {
        u32 cp = 0;
        auto byte = static_cast<u8>(text[i]);

        if (byte < 0x80) {
            cp = byte;
            i += 1;
        } else if ((byte & 0xE0) == 0xC0) {
            if (i + 1 >= text.size()) break;
            cp = (static_cast<u32>(byte & 0x1F) << 6)
               | (static_cast<u32>(static_cast<u8>(text[i + 1]) & 0x3F));
            i += 2;
        } else if ((byte & 0xF0) == 0xE0) {
            if (i + 2 >= text.size()) break;
            cp = (static_cast<u32>(byte & 0x0F) << 12)
               | (static_cast<u32>(static_cast<u8>(text[i + 1]) & 0x3F) << 6)
               | (static_cast<u32>(static_cast<u8>(text[i + 2]) & 0x3F));
            i += 3;
        } else if ((byte & 0xF8) == 0xF0) {
            if (i + 3 >= text.size()) break;
            cp = (static_cast<u32>(byte & 0x07) << 18)
               | (static_cast<u32>(static_cast<u8>(text[i + 1]) & 0x3F) << 12)
               | (static_cast<u32>(static_cast<u8>(text[i + 2]) & 0x3F) << 6)
               | (static_cast<u32>(static_cast<u8>(text[i + 3]) & 0x3F));
            i += 4;
        } else {
            // Invalid byte, skip
            i += 1;
            continue;
        }

        result.push_back(cp);
    }

    return result;
}

std::string codepoints_to_utf8(const std::vector<u32>& codepoints) {
    std::string result;
    result.reserve(codepoints.size() * 2);

    for (u32 cp : codepoints) {
        if (cp < 0x80) {
            result.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            result.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            result.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x110000) {
            result.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            result.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    return result;
}

std::vector<ShapedGlyph> shape_text(std::string_view text, const Font& font, f32 font_size) {
    auto codepoints = utf8_to_codepoints(text);
    f32 scale = (font.metrics().units_per_em > 0.0f)
              ? font_size / font.metrics().units_per_em
              : font_size;

    std::vector<ShapedGlyph> result;
    result.reserve(codepoints.size());

    for (size_t i = 0; i < codepoints.size(); ++i) {
        u32 cp = codepoints[i];
        ShapedGlyph sg;
        sg.codepoint = cp;
        sg.glyph_index = cp; // simplified: glyph index == codepoint
        sg.cluster = static_cast<i32>(i);

        const GlyphData* gd = font.glyph(cp);
        if (gd) {
            sg.x_advance = gd->metrics.advance_x * scale;
            sg.y_advance = gd->metrics.advance_y * scale;
        }

        // Apply kerning with previous glyph
        if (i > 0) {
            f32 kern = font.kerning(codepoints[i - 1], cp);
            sg.x_offset = kern * scale;
        }

        result.push_back(sg);
    }

    return result;
}

std::vector<BidiRun> analyze_bidi(const std::vector<u32>& codepoints) {
    std::vector<BidiRun> runs;
    if (codepoints.empty()) return runs;

    auto direction_of = [](u32 cp) -> BidiDirection {
        // Arabic: 0x0600-0x06FF, 0x0750-0x077F, 0x08A0-0x08FF
        // Hebrew: 0x0590-0x05FF
        if ((cp >= 0x0590 && cp <= 0x05FF) ||
            (cp >= 0x0600 && cp <= 0x06FF) ||
            (cp >= 0x0750 && cp <= 0x077F) ||
            (cp >= 0x08A0 && cp <= 0x08FF)) {
            return BidiDirection::RTL;
        }
        return BidiDirection::LTR;
    };

    BidiRun current;
    current.start = 0;
    current.length = 1;
    current.direction = direction_of(codepoints[0]);

    for (size_t i = 1; i < codepoints.size(); ++i) {
        BidiDirection dir = direction_of(codepoints[i]);
        if (dir == current.direction) {
            current.length++;
        } else {
            runs.push_back(current);
            current.start = static_cast<i32>(i);
            current.length = 1;
            current.direction = dir;
        }
    }

    runs.push_back(current);
    return runs;
}

} // namespace hola::text
