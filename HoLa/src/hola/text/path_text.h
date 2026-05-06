// hola/text/path_text.h - Text on a path API
#pragma once

#include "hola/geo/path.h"
#include "hola/img/image.h"
#include "hola/text/layout.h"

#include <memory>
#include <string_view>
#include <vector>

namespace hola::text {

struct PathTextParams {
    enum class Align : i32 {
        Left = 0,
        Center,
        Right,
    };

    Align alignment = Align::Left;
    f32 start_offset = 0.0f;
    f32 perpendicular_offset = 0.0f;
    f32 letter_spacing = 0.0f;
    bool align_to_path = true;
    bool reverse = false;
    bool truncate_to_fit = true;
};

struct PathTextLayout {
    struct PathGlyph {
        u32 codepoint = 0;
        algo::Vec2 position;
        algo::Vec2 tangent{1.0f, 0.0f};
        algo::Vec2 normal{0.0f, 1.0f};
        f32 rotation = 0.0f;
        f32 advance = 0.0f;
        f32 path_offset = 0.0f;
        f32 font_size = 0.0f;
        f32 outline_scale = 1.0f;
        u32 color = 0xFFFFFFFF;
        const GlyphData* glyph_data = nullptr;
    };

    struct BBox {
        f32 x = 0.0f;
        f32 y = 0.0f;
        f32 w = 0.0f;
        f32 h = 0.0f;
    };

    std::vector<PathGlyph> glyphs;
    i32 total_codepoints = 0;
    i32 consumed_codepoints = 0;
    i32 overflow_codepoint = -1;
    f32 total_advance = 0.0f;
    f32 path_length = 0.0f;

    BBox bounding_box() const;
    bool overflowed() const { return overflow_codepoint >= 0; }
};

PathTextLayout layout_on_path(std::string_view text,
                              const TextStyle& style,
                              const geo::Path& path,
                              const PathTextParams& params = {});

Result<std::shared_ptr<img::Image>> render_path_text(std::string_view text,
                                                     const TextStyle& style,
                                                     const geo::Path& path,
                                                     const PathTextParams& params = {},
                                                     i32 width = 0,
                                                     i32 height = 0);

} // namespace hola::text
