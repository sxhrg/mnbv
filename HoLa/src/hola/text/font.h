// hola/text/font.h - Font loading and glyph access
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/geo/path.h"
#include "hola/img/image.h"
#include <string>
#include <memory>
#include <unordered_map>
#include <vector>

namespace hola::text {

struct GlyphMetrics {
    f32 advance_x = 0;
    f32 advance_y = 0;
    f32 bearing_x = 0;
    f32 bearing_y = 0;
    f32 width = 0;
    f32 height = 0;
};

struct GlyphData {
    u32 codepoint = 0;
    GlyphMetrics metrics;
    geo::Path outline;
};

struct FontMetrics {
    f32 ascender = 0;
    f32 descender = 0;
    f32 line_height = 0;
    f32 units_per_em = 0;
    std::string family_name;
    std::string style_name;
};

class Font {
public:
    static std::shared_ptr<Font> create_builtin();
    static Result<std::shared_ptr<Font>> create(std::string family, f32 units_per_em);

    const FontMetrics& metrics() const { return metrics_; }

    const GlyphData* glyph(u32 codepoint) const;
    void set_glyph(u32 codepoint, GlyphData data);

    f32 kerning(u32 left, u32 right) const;
    void set_kerning(u32 left, u32 right, f32 value);

    bool has_glyph(u32 codepoint) const;

private:
    Font() = default;
    FontMetrics metrics_;
    std::unordered_map<u32, GlyphData> glyphs_;
    std::unordered_map<u64, f32> kerning_;
};

} // namespace hola::text
