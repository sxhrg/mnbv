// hola/text/font.cpp - Font loading and glyph access implementation
#include "hola/text/font.h"

namespace hola::text {

std::shared_ptr<Font> Font::create_builtin() {
    auto font = std::shared_ptr<Font>(new Font());
    font->metrics_.family_name = "Builtin Mono";
    font->metrics_.style_name = "Regular";
    font->metrics_.ascender = 0.8f;
    font->metrics_.descender = -0.2f;
    font->metrics_.line_height = 1.2f;
    font->metrics_.units_per_em = 1.0f;

    // Create basic ASCII glyphs (32-126) as simple rectangle outlines
    for (u32 cp = 32; cp <= 126; ++cp) {
        GlyphData gd;
        gd.codepoint = cp;
        gd.metrics.advance_x = 0.6f;
        gd.metrics.advance_y = 0.0f;
        gd.metrics.bearing_x = 0.05f;
        gd.metrics.bearing_y = 0.8f;
        gd.metrics.width = 0.5f;
        gd.metrics.height = 0.8f;

        // Space has no outline
        if (cp != 32) {
            gd.outline = geo::Path::rect(0.05f, 0.0f, 0.5f, 0.8f);
        }

        font->glyphs_[cp] = std::move(gd);
    }

    return font;
}

Result<std::shared_ptr<Font>> Font::create(std::string family, f32 units_per_em) {
    if (units_per_em <= 0.0f) {
        return Status::invalid_argument("units_per_em must be positive", "text");
    }

    auto font = std::shared_ptr<Font>(new Font());
    font->metrics_.family_name = std::move(family);
    font->metrics_.style_name = "Regular";
    font->metrics_.units_per_em = units_per_em;
    font->metrics_.ascender = units_per_em * 0.8f;
    font->metrics_.descender = units_per_em * -0.2f;
    font->metrics_.line_height = units_per_em * 1.2f;

    return font;
}

const GlyphData* Font::glyph(u32 codepoint) const {
    auto it = glyphs_.find(codepoint);
    if (it == glyphs_.end()) return nullptr;
    return &it->second;
}

void Font::set_glyph(u32 codepoint, GlyphData data) {
    data.codepoint = codepoint;
    glyphs_[codepoint] = std::move(data);
}

f32 Font::kerning(u32 left, u32 right) const {
    u64 key = (static_cast<u64>(left) << 32) | static_cast<u64>(right);
    auto it = kerning_.find(key);
    if (it == kerning_.end()) return 0.0f;
    return it->second;
}

void Font::set_kerning(u32 left, u32 right, f32 value) {
    u64 key = (static_cast<u64>(left) << 32) | static_cast<u64>(right);
    kerning_[key] = value;
}

bool Font::has_glyph(u32 codepoint) const {
    return glyphs_.find(codepoint) != glyphs_.end();
}

} // namespace hola::text
