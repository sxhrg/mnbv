// hola/text/text_flow.cpp - Flow rich text through layout regions
#include "hola/text/text_flow.h"

#include "hola/text/shaper.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace hola::text {

namespace {

constexpr char kTextFlowDomain[] = "text.text_flow";

struct ResolvedLineMetrics {
    f32 ascent = 0.0f;
    f32 descent = 0.0f;
    f32 line_height = 0.0f;
    f32 outline_scale = 1.0f;
};

struct PendingFlowGlyph {
    u32 codepoint = 0;
    i32 run_index = -1;
    i32 codepoint_index = -1;
    TextStyle style;
    ResolvedLineMetrics metrics;
    f32 x_offset = 0.0f;
    f32 advance = 0.0f;
    const GlyphData* glyph_data = nullptr;

    bool whitespace() const {
        return codepoint == ' ' || codepoint == '\t';
    }
};

struct PendingFlowLine {
    std::vector<PendingFlowGlyph> glyphs;
    f32 pen_advance = 0.0f;
    f32 ascent = 0.0f;
    f32 descent = 0.0f;
    f32 line_height = 0.0f;
    TextAlign align = TextAlign::Left;
};

ResolvedLineMetrics resolve_line_metrics(const TextStyle& style) {
    ResolvedLineMetrics metrics;
    metrics.outline_scale = style.font_size;

    if (!style.font) {
        metrics.ascent = style.font_size * 0.8f;
        metrics.descent = style.font_size * 0.2f;
        metrics.line_height = std::max(style.font_size * style.line_spacing,
                                       metrics.ascent + metrics.descent);
        return metrics;
    }

    const auto& font_metrics = style.font->metrics();
    if (font_metrics.units_per_em > 0.0f) {
        metrics.outline_scale = style.font_size / font_metrics.units_per_em;
    }

    metrics.ascent = font_metrics.ascender * metrics.outline_scale;
    metrics.descent = -font_metrics.descender * metrics.outline_scale;
    if (metrics.ascent <= 0.0f) {
        metrics.ascent = style.font_size * 0.8f;
    }
    if (metrics.descent <= 0.0f) {
        metrics.descent = style.font_size * 0.2f;
    }

    metrics.line_height = std::max(style.font_size * style.line_spacing,
                                   metrics.ascent + metrics.descent);
    if (metrics.line_height <= 0.0f) {
        metrics.line_height = metrics.ascent + metrics.descent;
    }
    return metrics;
}

f32 resolve_space_advance(const TextStyle& style, const ResolvedLineMetrics& metrics) {
    if (style.font) {
        if (const auto* glyph = style.font->glyph(' ')) {
            if (glyph->metrics.advance_x > 0.0f) {
                return glyph->metrics.advance_x * metrics.outline_scale + style.letter_spacing;
            }
        }
    }
    return style.font_size * 0.5f + style.letter_spacing;
}

void recompute_pen_advance(PendingFlowLine& line) {
    f32 pen = 0.0f;
    for (const auto& glyph : line.glyphs) {
        pen += glyph.x_offset;
        pen += glyph.advance;
    }
    line.pen_advance = std::max(0.0f, pen);
}

void recompute_line_metrics(PendingFlowLine& line) {
    line.ascent = 0.0f;
    line.descent = 0.0f;
    line.line_height = 0.0f;
    if (!line.glyphs.empty()) {
        line.align = line.glyphs.front().style.align;
    }

    for (const auto& glyph : line.glyphs) {
        line.ascent = std::max(line.ascent, glyph.metrics.ascent);
        line.descent = std::max(line.descent, glyph.metrics.descent);
        line.line_height = std::max(line.line_height, glyph.metrics.line_height);
    }

    if (line.line_height <= 0.0f) {
        line.line_height = std::max(line.ascent + line.descent, 1.0f);
    }
}

PendingFlowLine trim_leading_whitespace(PendingFlowLine line) {
    while (!line.glyphs.empty() && line.glyphs.front().whitespace()) {
        line.glyphs.erase(line.glyphs.begin());
    }
    recompute_pen_advance(line);
    recompute_line_metrics(line);
    return line;
}

PendingFlowLine split_after_wrap(PendingFlowLine& line, size_t break_index) {
    PendingFlowLine carry;
    if (break_index + 1 < line.glyphs.size()) {
        carry.glyphs.assign(line.glyphs.begin() + static_cast<std::ptrdiff_t>(break_index + 1),
                            line.glyphs.end());
    }

    line.glyphs.erase(line.glyphs.begin() + static_cast<std::ptrdiff_t>(break_index),
                      line.glyphs.end());
    recompute_pen_advance(line);
    recompute_line_metrics(line);
    return trim_leading_whitespace(std::move(carry));
}

f32 glyph_vertical_offset(const PendingFlowLine& line, const PendingFlowGlyph& glyph) {
    f32 min_y = 0.0f;
    f32 glyph_height = std::max(glyph.style.font_size, 1.0f);
    f32 bearing_y = glyph.metrics.ascent;

    if (glyph.glyph_data) {
        bearing_y = glyph.glyph_data->metrics.bearing_y * glyph.metrics.outline_scale;
        if (!glyph.glyph_data->outline.empty()) {
            const auto bbox = glyph.glyph_data->outline.bounding_box();
            min_y = bbox.min_y * glyph.metrics.outline_scale;
            glyph_height = std::max((bbox.max_y - bbox.min_y) * glyph.metrics.outline_scale, 1.0f);
        }
    }

    switch (glyph.style.baseline) {
    case TextBaseline::Top:
        return -min_y;
    case TextBaseline::Middle:
        return (line.line_height - glyph_height) * 0.5f - min_y;
    case TextBaseline::Bottom:
        return line.line_height - glyph_height - min_y;
    case TextBaseline::Alphabetic:
    default:
        return std::max(0.0f, line.ascent - bearing_y) - min_y;
    }
}

struct ResolvedFlowLinePlacement {
    f32 top = 0.0f;
    f32 baseline = 0.0f;
    i32 baseline_index = -1;
};

bool baseline_grid_active(const TextFlowBaselineGrid& grid) {
    return grid.enabled && std::isfinite(grid.spacing) && grid.spacing > 1.0e-4f &&
           std::isfinite(grid.offset);
}

ResolvedFlowLinePlacement resolve_line_placement(const PendingFlowLine& line,
                                                 f32 min_top,
                                                 const TextFlowBaselineGrid& grid) {
    ResolvedFlowLinePlacement placement;
    if (!baseline_grid_active(grid)) {
        placement.top = min_top;
        placement.baseline = min_top + line.ascent;
        return placement;
    }

    const f32 min_baseline = min_top + line.ascent;
    i32 baseline_index =
        static_cast<i32>(std::ceil((min_baseline - grid.offset) / grid.spacing));
    f32 baseline = grid.offset + static_cast<f32>(baseline_index) * grid.spacing;
    if (baseline < min_baseline - 1.0e-4f) {
        ++baseline_index;
        baseline += grid.spacing;
    }

    placement.top = baseline - line.ascent;
    placement.baseline = baseline;
    placement.baseline_index = baseline_index;
    return placement;
}

TextFlowLayout flow_runs(const std::vector<StyledRun>& runs,
                         const std::vector<TextFlowRegion>& regions,
                         const TextFlowOptions& options) {
    TextFlowLayout layout;
    if (regions.empty()) {
        return layout;
    }

    std::vector<geo::LayoutRect> region_rects;
    region_rects.reserve(regions.size());
    for (const auto& region : regions) {
        region_rects.push_back(geo::inset_rect(region.frame, region.padding));
    }

    for (const auto& run : runs) {
        layout.total_codepoints += static_cast<i32>(utf8_to_codepoints(run.text).size());
    }
    if (runs.empty() || layout.total_codepoints == 0) {
        return layout;
    }

    i32 region_index = 0;
    i32 line_index = 0;
    i32 global_codepoint_index = 0;
    f32 cursor_y = region_rects.front().y;

    PendingFlowLine current_line;
    bool skip_lf_after_cr = false;
    bool drop_leading_wrap_whitespace = false;
    auto advance_region = [&]() -> bool {
        ++region_index;
        line_index = 0;
        if (region_index >= static_cast<i32>(region_rects.size())) {
            return false;
        }
        cursor_y = region_rects[static_cast<size_t>(region_index)].y;
        return true;
    };

    auto place_line = [&](PendingFlowLine& line) -> bool {
        if (line.glyphs.empty()) {
            return true;
        }

        recompute_pen_advance(line);
        recompute_line_metrics(line);

        ResolvedFlowLinePlacement placement;
        while (true) {
            const auto& region = region_rects[static_cast<size_t>(region_index)];
            placement = resolve_line_placement(line, cursor_y, options.baseline_grid);
            if (placement.top + line.line_height <= region.bottom() + 1e-4f) {
                break;
            }
            if (!advance_region()) {
                layout.overflow_codepoint = line.glyphs.front().codepoint_index;
                return false;
            }
        }

        const auto& region = region_rects[static_cast<size_t>(region_index)];
        const f32 available_width = region.width;
        const f32 raw_width = line.pen_advance;
        f32 offset_x = 0.0f;
        f32 line_width = raw_width;

        f32 extra_gap = 0.0f;
        if (line.align == TextAlign::Justify && raw_width < available_width) {
            i32 gap_count = 0;
            for (const auto& glyph : line.glyphs) {
                if (glyph.whitespace()) {
                    ++gap_count;
                }
            }
            if (gap_count > 0) {
                extra_gap = (available_width - raw_width) / static_cast<f32>(gap_count);
                line_width = available_width;
            }
        }

        switch (line.align) {
        case TextAlign::Center:
            offset_x = std::max(0.0f, (available_width - raw_width) * 0.5f);
            break;
        case TextAlign::Right:
            offset_x = std::max(0.0f, available_width - raw_width);
            break;
        case TextAlign::Justify:
        case TextAlign::Left:
        default:
            break;
        }

        TextFlowLine placed_line;
        placed_line.region_index = region_index;
        placed_line.line_index = line_index;
        placed_line.glyph_begin = layout.glyphs.size();
        placed_line.width = line_width;
        placed_line.height = line.line_height;
        placed_line.baseline = placement.baseline;
        placed_line.baseline_index = placement.baseline_index;
        placed_line.align = line.align;
        placed_line.bounds = {region.x + offset_x, placement.top, line_width, line.line_height};

        f32 pen_x = region.x + offset_x;
        for (const auto& glyph : line.glyphs) {
            pen_x += glyph.x_offset;

            TextFlowGlyph placed;
            placed.region_index = region_index;
            placed.line_index = line_index;
            placed.run_index = glyph.run_index;
            placed.codepoint_index = glyph.codepoint_index;
            placed.glyph.codepoint = glyph.codepoint;
            placed.glyph.position = {pen_x, placement.top + glyph_vertical_offset(line, glyph)};
            placed.glyph.advance = glyph.advance + (glyph.whitespace() ? extra_gap : 0.0f);
            placed.glyph.font_size = glyph.style.font_size;
            placed.glyph.outline_scale = glyph.metrics.outline_scale;
            placed.glyph.color = glyph.style.color;
            placed.glyph.glyph_data = glyph.glyph_data;
            layout.glyphs.push_back(std::move(placed));

            pen_x += glyph.advance + (glyph.whitespace() ? extra_gap : 0.0f);
        }

        placed_line.glyph_end = layout.glyphs.size();
        if (placed_line.glyph_end > placed_line.glyph_begin) {
            layout.lines.push_back(std::move(placed_line));
        }

        layout.consumed_codepoints = std::max(layout.consumed_codepoints,
                                              line.glyphs.back().codepoint_index + 1);
        layout.region_count_used = std::max(layout.region_count_used, region_index + 1);
        cursor_y = placement.top + line.line_height;
        ++line_index;
        return true;
    };

    for (i32 run_index = 0; run_index < static_cast<i32>(runs.size()); ++run_index) {
        const auto& run = runs[static_cast<size_t>(run_index)];
        if (run.text.empty() || !run.style.font) {
            continue;
        }

        const auto metrics = resolve_line_metrics(run.style);
        const f32 space_advance = resolve_space_advance(run.style, metrics);
        const auto shaped = shape_text(run.text, *run.style.font, run.style.font_size);

        for (const auto& shaped_glyph : shaped) {
            const u32 codepoint = shaped_glyph.codepoint;

            if (skip_lf_after_cr && codepoint == '\n') {
                skip_lf_after_cr = false;
                continue;
            }
            skip_lf_after_cr = false;

            if (codepoint == '\r' || codepoint == '\n') {
                if (!place_line(current_line)) {
                    return layout;
                }
                current_line = {};
                skip_lf_after_cr = codepoint == '\r';
                drop_leading_wrap_whitespace = false;
                ++global_codepoint_index;
                layout.consumed_codepoints = std::max(layout.consumed_codepoints,
                                                      global_codepoint_index);
                continue;
            }

            PendingFlowGlyph glyph;
            glyph.codepoint = codepoint;
            glyph.run_index = run_index;
            glyph.codepoint_index = global_codepoint_index;
            glyph.style = run.style;
            glyph.metrics = metrics;
            glyph.x_offset = shaped_glyph.x_offset;
            glyph.advance = shaped_glyph.x_advance + run.style.letter_spacing;
            glyph.glyph_data = run.style.font->glyph(codepoint);

            if (codepoint == '\t') {
                glyph.advance = space_advance * 4.0f;
                glyph.x_offset = 0.0f;
            } else if (codepoint == ' ' && glyph.advance <= 0.0f) {
                glyph.advance = space_advance;
            } else if (glyph.advance <= 0.0f && glyph.glyph_data) {
                glyph.advance =
                    glyph.glyph_data->metrics.advance_x * glyph.metrics.outline_scale +
                    run.style.letter_spacing;
            }

            if (drop_leading_wrap_whitespace &&
                options.trim_leading_whitespace &&
                glyph.whitespace()) {
                ++global_codepoint_index;
                layout.consumed_codepoints = std::max(layout.consumed_codepoints,
                                                      global_codepoint_index);
                continue;
            }
            drop_leading_wrap_whitespace = false;

            const auto& region = region_rects[static_cast<size_t>(region_index)];
            const f32 available_width = region.width;
            const f32 next_pen = current_line.pen_advance + glyph.x_offset + glyph.advance;
            if (available_width > 0.0f &&
                !current_line.glyphs.empty() &&
                next_pen > available_width) {
                size_t break_index = std::numeric_limits<size_t>::max();
                for (size_t i = current_line.glyphs.size(); i > 0; --i) {
                    if (current_line.glyphs[i - 1].whitespace()) {
                        break_index = i - 1;
                        break;
                    }
                }

                if (break_index != std::numeric_limits<size_t>::max()) {
                    auto carry = split_after_wrap(current_line, break_index);
                    if (!place_line(current_line)) {
                        return layout;
                    }
                    current_line = std::move(carry);
                    drop_leading_wrap_whitespace =
                        options.trim_leading_whitespace && current_line.glyphs.empty();
                    continue;
                }

                if (!place_line(current_line)) {
                    return layout;
                }
                current_line = {};
                drop_leading_wrap_whitespace = options.trim_leading_whitespace;
                continue;
            }

            current_line.glyphs.push_back(std::move(glyph));
            current_line.pen_advance = std::max(0.0f, next_pen);
            current_line.align = run.style.align;
            current_line.ascent = std::max(current_line.ascent, metrics.ascent);
            current_line.descent = std::max(current_line.descent, metrics.descent);
            current_line.line_height = std::max(current_line.line_height, metrics.line_height);

            ++global_codepoint_index;
        }
    }

    if (!current_line.glyphs.empty()) {
        place_line(current_line);
    } else {
        layout.region_count_used = std::max(layout.region_count_used, region_index + 1);
    }

    if (!layout.overflowed()) {
        layout.consumed_codepoints = layout.total_codepoints;
    }
    return layout;
}

TextStyle scale_style(const TextStyle& style, f32 scale) {
    TextStyle scaled = style;
    scaled.font_size = std::max(0.0f, style.font_size * scale);
    scaled.letter_spacing = style.letter_spacing * scale;
    return scaled;
}

RichText scale_rich_text(const RichText& text, f32 scale) {
    RichText scaled;
    for (const auto& run : text.runs()) {
        scaled.add_run(run.text, scale_style(run.style, scale));
    }
    return scaled;
}

bool layout_fits_regions(const TextFlowLayout& layout,
                         const std::vector<TextFlowRegion>& regions) {
    if (layout.total_codepoints == 0) {
        return true;
    }
    if (layout.overflowed() || layout.consumed_codepoints < layout.total_codepoints) {
        return false;
    }

    constexpr f32 kTolerance = 1.0e-3f;
    for (const auto& line : layout.lines) {
        if (line.region_index < 0 ||
            line.region_index >= static_cast<i32>(regions.size())) {
            return false;
        }

        const auto content = regions[static_cast<size_t>(line.region_index)].content_rect();
        if (content.empty()) {
            return false;
        }

        if (line.bounds.x < content.x - kTolerance ||
            line.bounds.y < content.y - kTolerance ||
            line.bounds.right() > content.right() + kTolerance ||
            line.bounds.bottom() > content.bottom() + kTolerance) {
            return false;
        }
    }
    return true;
}

TextFlowFitResult fit_scaled_rich_text(const RichText& text,
                                       const std::vector<TextFlowRegion>& regions,
                                       const TextFlowFitOptions& options) {
    TextFlowFitResult result;
    if (regions.empty()) {
        return result;
    }

    const f32 min_scale = std::max(options.min_scale, 0.01f);
    const f32 max_scale = std::max(options.max_scale, min_scale);
    const f32 precision = std::max(options.precision, 1.0e-3f);
    const i32 max_iterations = std::max(options.max_iterations, 1);

    auto evaluate = [&](f32 scale) {
        TextFlowFitResult candidate;
        candidate.resolved_scale = scale;
        candidate.layout = layout_rich_text_flow(scale_rich_text(text, scale), regions, options.flow);
        candidate.fit_succeeded = layout_fits_regions(candidate.layout, regions);
        return candidate;
    };

    auto best = evaluate(min_scale);
    if (!best.fit_succeeded || min_scale == max_scale) {
        return best;
    }

    auto upper = evaluate(max_scale);
    if (upper.fit_succeeded) {
        return upper;
    }

    f32 low = min_scale;
    f32 high = max_scale;
    for (i32 iteration = 0;
         iteration < max_iterations && (high - low) > precision;
         ++iteration) {
        const f32 mid = low + (high - low) * 0.5f;
        auto candidate = evaluate(mid);
        if (candidate.fit_succeeded) {
            best = std::move(candidate);
            low = mid;
        } else {
            high = mid;
        }
    }

    return best;
}

} // namespace

geo::LayoutRect TextFlowLayout::bounding_rect() const {
    if (lines.empty()) {
        return {};
    }

    geo::LayoutRect bounds = lines.front().bounds;
    for (size_t i = 1; i < lines.size(); ++i) {
        bounds = geo::union_rect(bounds, lines[i].bounds);
    }
    return bounds;
}

TextLayout TextFlowLayout::to_text_layout() const {
    TextLayout layout;
    layout.glyphs.reserve(glyphs.size());
    for (const auto& glyph : glyphs) {
        layout.glyphs.push_back(glyph.glyph);
    }
    layout.line_count = static_cast<i32>(lines.size());

    const auto bounds = bounding_rect();
    layout.total_width = bounds.width;
    layout.total_height = bounds.height;
    return layout;
}

TextFlowLayout layout_text_flow(std::string_view text,
                                const TextStyle& style,
                                const geo::LayoutRect& region,
                                const TextFlowOptions& options) {
    return layout_text_flow(text, style, std::vector<TextFlowRegion>{{region, {}}}, options);
}

TextFlowLayout layout_text_flow(std::string_view text,
                                const TextStyle& style,
                                const std::vector<TextFlowRegion>& regions,
                                const TextFlowOptions& options) {
    RichText rich_text(text, style);
    return layout_rich_text_flow(rich_text, regions, options);
}

TextFlowLayout layout_rich_text_flow(const RichText& text,
                                     const geo::LayoutRect& region,
                                     const TextFlowOptions& options) {
    return layout_rich_text_flow(text, std::vector<TextFlowRegion>{{region, {}}}, options);
}

TextFlowLayout layout_rich_text_flow(const RichText& text,
                                     const std::vector<TextFlowRegion>& regions,
                                     const TextFlowOptions& options) {
    return flow_runs(text.runs(), regions, options);
}

TextFlowFitResult fit_text_flow(std::string_view text,
                                const TextStyle& style,
                                const geo::LayoutRect& region,
                                const TextFlowFitOptions& options) {
    return fit_text_flow(text, style, std::vector<TextFlowRegion>{{region, {}}}, options);
}

TextFlowFitResult fit_text_flow(std::string_view text,
                                const TextStyle& style,
                                const std::vector<TextFlowRegion>& regions,
                                const TextFlowFitOptions& options) {
    RichText rich_text(text, style);
    return fit_rich_text_flow(rich_text, regions, options);
}

TextFlowFitResult fit_rich_text_flow(const RichText& text,
                                     const geo::LayoutRect& region,
                                     const TextFlowFitOptions& options) {
    return fit_rich_text_flow(text, std::vector<TextFlowRegion>{{region, {}}}, options);
}

TextFlowFitResult fit_rich_text_flow(const RichText& text,
                                     const std::vector<TextFlowRegion>& regions,
                                     const TextFlowFitOptions& options) {
    return fit_scaled_rich_text(text, regions, options);
}

Result<std::vector<TextFlowRegion>> make_text_flow_regions(
    const std::vector<geo::LayoutRect>& frames,
    const geo::LayoutInsets& padding) {
    if (!padding.valid()) {
        return Status::invalid_argument("text flow region padding must be non-negative",
                                        kTextFlowDomain);
    }

    std::vector<TextFlowRegion> regions;
    regions.reserve(frames.size());
    for (const auto& frame : frames) {
        const auto normalized = geo::normalize_rect(frame);
        if (normalized.empty()) {
            return Status::invalid_argument("text flow region frames must be non-empty",
                                            kTextFlowDomain);
        }
        regions.push_back({normalized, padding});
    }
    return regions;
}

Result<std::vector<TextFlowRegion>> make_text_flow_grid_regions(
    const geo::LayoutRect& frame,
    const geo::LayoutGridSpec& spec,
    const geo::LayoutInsets& cell_padding) {
    if (!cell_padding.valid()) {
        return Status::invalid_argument("text flow cell padding must be non-negative",
                                        kTextFlowDomain);
    }

    auto cells = geo::build_layout_grid(frame, spec);
    if (!cells.ok()) {
        return cells.error();
    }

    std::vector<TextFlowRegion> regions;
    regions.reserve(cells.value().size());
    for (const auto& cell : cells.value()) {
        regions.push_back({cell.frame, cell_padding});
    }
    return regions;
}

Result<std::vector<TextFlowRegion>> make_text_flow_column_regions(
    const geo::LayoutRect& frame,
    i32 column_count,
    f32 gutter,
    const geo::LayoutInsets& frame_padding,
    const geo::LayoutInsets& cell_padding) {
    if (!cell_padding.valid()) {
        return Status::invalid_argument("text flow cell padding must be non-negative",
                                        kTextFlowDomain);
    }

    auto columns = geo::build_layout_columns(frame, column_count, gutter, frame_padding);
    if (!columns.ok()) {
        return columns.error();
    }
    return make_text_flow_regions(columns.value(), cell_padding);
}

Result<std::vector<TextFlowRegion>> make_text_flow_column_regions(
    const geo::LayoutBounds& bounds,
    i32 column_count,
    f32 gutter,
    geo::LayoutSurfaceArea area,
    const geo::LayoutInsets& frame_padding,
    const geo::LayoutInsets& cell_padding) {
    if (!cell_padding.valid()) {
        return Status::invalid_argument("text flow cell padding must be non-negative",
                                        kTextFlowDomain);
    }

    auto columns = geo::build_layout_columns(bounds, column_count, gutter, area, frame_padding);
    if (!columns.ok()) {
        return columns.error();
    }
    return make_text_flow_regions(columns.value(), cell_padding);
}

} // namespace hola::text
