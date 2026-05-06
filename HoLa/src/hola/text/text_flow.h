// hola/text/text_flow.h - Flow rich text through one or more layout regions
#pragma once

#include "hola/geo/layout_region.h"
#include "hola/text/rich_text.h"

#include <vector>

namespace hola::text {

struct TextFlowRegion {
    geo::LayoutRect frame;
    geo::LayoutInsets padding;

    geo::LayoutRect content_rect() const {
        return geo::inset_rect(frame, padding);
    }
};

struct TextFlowBaselineGrid {
    bool enabled = false;
    f32 spacing = 0.0f;
    f32 offset = 0.0f;
};

struct TextFlowOptions {
    bool trim_leading_whitespace = true;
    TextFlowBaselineGrid baseline_grid;
};

struct TextFlowFitOptions {
    TextFlowOptions flow;
    f32 min_scale = 0.25f;
    f32 max_scale = 1.0f;
    f32 precision = 0.01f;
    i32 max_iterations = 24;
};

struct TextFlowGlyph {
    LayoutGlyph glyph;
    i32 region_index = -1;
    i32 line_index = -1;
    i32 run_index = -1;
    i32 codepoint_index = -1;
};

struct TextFlowLine {
    i32 region_index = -1;
    i32 line_index = -1;
    size_t glyph_begin = 0;
    size_t glyph_end = 0;
    f32 width = 0.0f;
    f32 height = 0.0f;
    f32 baseline = 0.0f;
    i32 baseline_index = -1;
    geo::LayoutRect bounds;
    TextAlign align = TextAlign::Left;
};

struct TextFlowLayout {
    std::vector<TextFlowGlyph> glyphs;
    std::vector<TextFlowLine> lines;
    i32 region_count_used = 0;
    i32 consumed_codepoints = 0;
    i32 total_codepoints = 0;
    i32 overflow_codepoint = -1;

    bool overflowed() const { return overflow_codepoint >= 0; }
    geo::LayoutRect bounding_rect() const;
    TextLayout to_text_layout() const;
};

struct TextFlowFitResult {
    TextFlowLayout layout;
    f32 resolved_scale = 1.0f;
    bool fit_succeeded = false;
};

TextFlowLayout layout_text_flow(std::string_view text,
                                const TextStyle& style,
                                const geo::LayoutRect& region,
                                const TextFlowOptions& options = {});

TextFlowLayout layout_text_flow(std::string_view text,
                                const TextStyle& style,
                                const std::vector<TextFlowRegion>& regions,
                                const TextFlowOptions& options = {});

TextFlowLayout layout_rich_text_flow(const RichText& text,
                                     const geo::LayoutRect& region,
                                     const TextFlowOptions& options = {});

TextFlowLayout layout_rich_text_flow(const RichText& text,
                                     const std::vector<TextFlowRegion>& regions,
                                     const TextFlowOptions& options = {});

TextFlowFitResult fit_text_flow(std::string_view text,
                                const TextStyle& style,
                                const geo::LayoutRect& region,
                                const TextFlowFitOptions& options = {});

TextFlowFitResult fit_text_flow(std::string_view text,
                                const TextStyle& style,
                                const std::vector<TextFlowRegion>& regions,
                                const TextFlowFitOptions& options = {});

TextFlowFitResult fit_rich_text_flow(const RichText& text,
                                     const geo::LayoutRect& region,
                                     const TextFlowFitOptions& options = {});

TextFlowFitResult fit_rich_text_flow(const RichText& text,
                                     const std::vector<TextFlowRegion>& regions,
                                     const TextFlowFitOptions& options = {});

Result<std::vector<TextFlowRegion>> make_text_flow_regions(
    const std::vector<geo::LayoutRect>& frames,
    const geo::LayoutInsets& padding = {});

Result<std::vector<TextFlowRegion>> make_text_flow_grid_regions(
    const geo::LayoutRect& frame,
    const geo::LayoutGridSpec& spec,
    const geo::LayoutInsets& cell_padding = {});

Result<std::vector<TextFlowRegion>> make_text_flow_column_regions(
    const geo::LayoutRect& frame,
    i32 column_count,
    f32 gutter = 0.0f,
    const geo::LayoutInsets& frame_padding = {},
    const geo::LayoutInsets& cell_padding = {});

Result<std::vector<TextFlowRegion>> make_text_flow_column_regions(
    const geo::LayoutBounds& bounds,
    i32 column_count,
    f32 gutter = 0.0f,
    geo::LayoutSurfaceArea area = geo::LayoutSurfaceArea::SafeBox,
    const geo::LayoutInsets& frame_padding = {},
    const geo::LayoutInsets& cell_padding = {});

} // namespace hola::text
