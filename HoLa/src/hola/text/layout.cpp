#include "hola/text/layout.h"

#include "hola/text/shaper.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace hola::text {

namespace {

struct ResolvedLineMetrics {
    f32 ascent = 0.0f;
    f32 descent = 0.0f;
    f32 line_height = 0.0f;
    f32 outline_scale = 1.0f;
};

struct PendingGlyph {
    u32 codepoint = 0;
    f32 x_offset = 0.0f;
    f32 advance = 0.0f;
    f32 outline_scale = 1.0f;
    const GlyphData* glyph_data = nullptr;

    bool whitespace() const {
        return codepoint == ' ' || codepoint == '\t';
    }
};

struct PendingLine {
    std::vector<PendingGlyph> glyphs;
    f32 pen_advance = 0.0f;
};

struct VisualBox {
    f32 left = 0.0f;
    f32 top = 0.0f;
    f32 right = 0.0f;
    f32 bottom = 0.0f;
};

ResolvedLineMetrics resolve_line_metrics(const TextStyle& style) {
    ResolvedLineMetrics metrics;
    if (!style.font) {
        metrics.ascent = style.font_size * 0.8f;
        metrics.descent = style.font_size * 0.2f;
        metrics.line_height = std::max(style.font_size * style.line_spacing,
                                       metrics.ascent + metrics.descent);
        metrics.outline_scale = style.font_size;
        return metrics;
    }

    const auto& font_metrics = style.font->metrics();
    metrics.outline_scale = style.font_size;
    if (font_metrics.units_per_em > 0.0f) {
        metrics.outline_scale = style.font_size / font_metrics.units_per_em;
    }

    metrics.ascent = font_metrics.ascender * metrics.outline_scale;
    metrics.descent = -font_metrics.descender * metrics.outline_scale;
    if (metrics.ascent <= 0.0f) {
        metrics.ascent = style.font_size * 0.8f;
    }
    if (metrics.descent < 0.0f) {
        metrics.descent = 0.0f;
    }
    if (metrics.descent == 0.0f) {
        metrics.descent = style.font_size * 0.2f;
    }

    const f32 requested_line_height = style.font_size * style.line_spacing;
    metrics.line_height = std::max(requested_line_height, metrics.ascent + metrics.descent);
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

void recompute_pen_advance(PendingLine& line) {
    f32 pen = 0.0f;
    for (const auto& glyph : line.glyphs) {
        pen += glyph.x_offset;
        pen += glyph.advance;
    }
    line.pen_advance = std::max(0.0f, pen);
}

PendingLine trim_leading_whitespace(PendingLine line) {
    while (!line.glyphs.empty() && line.glyphs.front().whitespace()) {
        line.glyphs.erase(line.glyphs.begin());
    }
    recompute_pen_advance(line);
    return line;
}

PendingLine split_after_wrap(PendingLine& line, size_t break_index) {
    PendingLine carry;
    if (break_index + 1 < line.glyphs.size()) {
        carry.glyphs.assign(line.glyphs.begin() + static_cast<std::ptrdiff_t>(break_index + 1),
                            line.glyphs.end());
    }

    line.glyphs.erase(line.glyphs.begin() + static_cast<std::ptrdiff_t>(break_index),
                      line.glyphs.end());
    recompute_pen_advance(line);
    return trim_leading_whitespace(std::move(carry));
}

VisualBox approximate_visual_box(const LayoutGlyph& glyph) {
    if (glyph.glyph_data && !glyph.glyph_data->outline.empty()) {
        const auto bbox = glyph.glyph_data->outline.bounding_box();
        const f32 scale = glyph.outline_scale > 0.0f ? glyph.outline_scale : glyph.font_size;
        return {
            glyph.position.x + bbox.min_x * scale,
            glyph.position.y + bbox.min_y * scale,
            glyph.position.x + bbox.max_x * scale,
            glyph.position.y + bbox.max_y * scale,
        };
    }

    const f32 width = std::max(glyph.advance, glyph.font_size * 0.3f);
    const f32 height = std::max(glyph.font_size, 1.0f);
    return {
        glyph.position.x,
        glyph.position.y,
        glyph.position.x + width,
        glyph.position.y + height,
    };
}

f32 glyph_vertical_offset(const TextStyle& style,
                          const ResolvedLineMetrics& metrics,
                          const PendingGlyph& glyph) {
    f32 min_y = 0.0f;
    f32 glyph_height = std::max(style.font_size, 1.0f);
    f32 bearing_y = metrics.ascent;

    if (glyph.glyph_data) {
        bearing_y = glyph.glyph_data->metrics.bearing_y * glyph.outline_scale;
        if (!glyph.glyph_data->outline.empty()) {
            const auto bbox = glyph.glyph_data->outline.bounding_box();
            min_y = bbox.min_y * glyph.outline_scale;
            glyph_height = std::max((bbox.max_y - bbox.min_y) * glyph.outline_scale, 1.0f);
        }
    }

    switch (style.baseline) {
    case TextBaseline::Top:
        return -min_y;
    case TextBaseline::Middle:
        return (metrics.line_height - glyph_height) * 0.5f - min_y;
    case TextBaseline::Bottom:
        return metrics.line_height - glyph_height - min_y;
    case TextBaseline::Alphabetic:
    default:
        return std::max(0.0f, metrics.ascent - bearing_y) - min_y;
    }
}

TextLayout build_layout_from_lines(const std::vector<PendingLine>& lines,
                                   const TextStyle& style,
                                   f32 max_width) {
    TextLayout result;
    if (lines.empty()) {
        return result;
    }

    const auto metrics = resolve_line_metrics(style);
    f32 cursor_y = 0.0f;
    f32 max_visual_width = 0.0f;

    result.line_count = static_cast<i32>(lines.size());

    for (size_t line_index = 0; line_index < lines.size(); ++line_index) {
        const auto& line = lines[line_index];
        const bool has_container = max_width > 0.0f;
        const bool is_last_line = line_index + 1 == lines.size();

        const f32 raw_width = line.pen_advance;
        f32 line_width = raw_width;
        f32 align_offset = 0.0f;

        if (has_container) {
            switch (style.align) {
            case TextAlign::Center:
                align_offset = std::max(0.0f, (max_width - raw_width) * 0.5f);
                break;
            case TextAlign::Right:
                align_offset = std::max(0.0f, max_width - raw_width);
                break;
            case TextAlign::Justify:
                if (!is_last_line) {
                    line_width = std::max(raw_width, max_width);
                }
                break;
            case TextAlign::Left:
            default:
                break;
            }
        }

        f32 extra_gap = 0.0f;
        if (has_container && style.align == TextAlign::Justify && !is_last_line && raw_width < max_width) {
            i32 gap_count = 0;
            for (const auto& glyph : line.glyphs) {
                if (glyph.whitespace()) {
                    ++gap_count;
                }
            }
            if (gap_count > 0) {
                extra_gap = (max_width - raw_width) / static_cast<f32>(gap_count);
            }
        }

        f32 pen_x = align_offset;
        for (const auto& glyph : line.glyphs) {
            pen_x += glyph.x_offset;

            LayoutGlyph placed;
            placed.codepoint = glyph.codepoint;
            placed.position = {pen_x, cursor_y + glyph_vertical_offset(style, metrics, glyph)};
            placed.advance = glyph.advance + (glyph.whitespace() ? extra_gap : 0.0f);
            placed.font_size = style.font_size;
            placed.outline_scale = glyph.outline_scale;
            placed.color = style.color;
            placed.glyph_data = glyph.glyph_data;
            result.glyphs.push_back(placed);

            pen_x += placed.advance;
        }

        max_visual_width = std::max(max_visual_width, line_width);
        cursor_y += metrics.line_height;
    }

    result.total_width = max_visual_width;
    result.total_height = cursor_y;
    return result;
}

std::string_view trim_to_single_line(std::string_view text) {
    const size_t lf = text.find('\n');
    const size_t cr = text.find('\r');

    size_t end = std::string_view::npos;
    if (lf != std::string_view::npos) {
        end = lf;
    }
    if (cr != std::string_view::npos) {
        end = end == std::string_view::npos ? cr : std::min(end, cr);
    }

    if (end == std::string_view::npos) {
        return text;
    }
    return text.substr(0, end);
}

} // namespace

TextLayout::BBox TextLayout::bounding_box() const {
    if (glyphs.empty()) {
        return {0.0f, 0.0f, total_width, total_height};
    }

    f32 min_x = std::numeric_limits<f32>::max();
    f32 min_y = std::numeric_limits<f32>::max();
    f32 max_x = std::numeric_limits<f32>::lowest();
    f32 max_y = std::numeric_limits<f32>::lowest();
    bool has_visual_bounds = false;

    for (const auto& glyph : glyphs) {
        if (!glyph.glyph_data || glyph.glyph_data->outline.empty()) {
            continue;
        }

        const auto box = approximate_visual_box(glyph);
        min_x = std::min(min_x, box.left);
        min_y = std::min(min_y, box.top);
        max_x = std::max(max_x, box.right);
        max_y = std::max(max_y, box.bottom);
        has_visual_bounds = true;
    }

    if (!has_visual_bounds) {
        return {0.0f, 0.0f, total_width, total_height};
    }

    return {min_x, min_y, max_x - min_x, max_y - min_y};
}

TextLayout layout_line(std::string_view text, const TextStyle& style) {
    return layout_text(trim_to_single_line(text), style, 0.0f);
}

TextLayout layout_text(std::string_view text, const TextStyle& style, f32 max_width) {
    TextLayout result;
    if (text.empty() || !style.font || style.font_size <= 0.0f) {
        return result;
    }

    const auto metrics = resolve_line_metrics(style);
    const f32 space_advance = resolve_space_advance(style, metrics);
    const auto shaped = shape_text(text, *style.font, style.font_size);

    std::vector<PendingLine> lines;
    PendingLine current_line;
    bool skip_lf_after_cr = false;
    bool drop_leading_wrap_whitespace = false;

    auto finalize_line = [&lines](PendingLine& line) {
        lines.push_back(std::move(line));
        line = {};
    };

    size_t index = 0;
    while (index < shaped.size()) {
        const auto& sg = shaped[index];
        const u32 codepoint = sg.codepoint;

        if (skip_lf_after_cr && codepoint == '\n') {
            skip_lf_after_cr = false;
            ++index;
            continue;
        }
        skip_lf_after_cr = false;

        if (codepoint == '\r' || codepoint == '\n') {
            finalize_line(current_line);
            skip_lf_after_cr = codepoint == '\r';
            drop_leading_wrap_whitespace = false;
            ++index;
            continue;
        }

        PendingGlyph glyph;
        glyph.codepoint = codepoint;
        glyph.x_offset = sg.x_offset;
        glyph.advance = sg.x_advance + style.letter_spacing;
        glyph.outline_scale = metrics.outline_scale;
        glyph.glyph_data = style.font->glyph(codepoint);

        if (codepoint == '\t') {
            glyph.advance = space_advance * 4.0f;
            glyph.x_offset = 0.0f;
        } else if (codepoint == ' ' && glyph.advance <= 0.0f) {
            glyph.advance = space_advance;
        } else if (glyph.advance <= 0.0f && glyph.glyph_data) {
            glyph.advance = glyph.glyph_data->metrics.advance_x * glyph.outline_scale + style.letter_spacing;
        }

        if (drop_leading_wrap_whitespace && glyph.whitespace()) {
            ++index;
            continue;
        }
        drop_leading_wrap_whitespace = false;

        const f32 next_pen = current_line.pen_advance + glyph.x_offset + glyph.advance;
        if (max_width > 0.0f && !current_line.glyphs.empty() && next_pen > max_width) {
            size_t break_index = std::numeric_limits<size_t>::max();
            for (size_t i = current_line.glyphs.size(); i > 0; --i) {
                if (current_line.glyphs[i - 1].whitespace()) {
                    break_index = i - 1;
                    break;
                }
            }

            if (break_index != std::numeric_limits<size_t>::max()) {
                auto carry = split_after_wrap(current_line, break_index);
                finalize_line(current_line);
                current_line = std::move(carry);
                drop_leading_wrap_whitespace = current_line.glyphs.empty();
                continue;
            }

            finalize_line(current_line);
            drop_leading_wrap_whitespace = true;
            continue;
        }

        current_line.glyphs.push_back(glyph);
        current_line.pen_advance = std::max(0.0f, next_pen);
        ++index;
    }

    if (!current_line.glyphs.empty() || lines.empty()) {
        finalize_line(current_line);
    }

    return build_layout_from_lines(lines, style, max_width);
}

algo::Vec2 measure_text(std::string_view text, const TextStyle& style) {
    const auto layout = layout_text(text, style, 0.0f);
    return {layout.total_width, layout.total_height};
}

i32 hit_test(const TextLayout& layout, algo::Vec2 point) {
    if (layout.glyphs.empty()) {
        return -1;
    }

    struct LineSpan {
        size_t start = 0;
        size_t end = 0;
        f32 top = 0.0f;
        f32 bottom = 0.0f;
    };

    std::vector<LineSpan> lines;
    lines.reserve(static_cast<size_t>(layout.line_count > 0 ? layout.line_count : 1));

    for (size_t i = 0; i < layout.glyphs.size(); ++i) {
        const auto box = approximate_visual_box(layout.glyphs[i]);
        if (lines.empty()) {
            lines.push_back({i, i, box.top, box.bottom});
            continue;
        }

        auto& line = lines.back();
        const auto& previous = layout.glyphs[line.end];
        const f32 y_delta = std::abs(layout.glyphs[i].position.y - previous.position.y);
        if (y_delta > std::max(layout.glyphs[i].font_size, previous.font_size) * 0.35f) {
            lines.push_back({i, i, box.top, box.bottom});
            continue;
        }

        line.end = i;
        line.top = std::min(line.top, box.top);
        line.bottom = std::max(line.bottom, box.bottom);
    }

    for (const auto& line : lines) {
        if (point.y < line.top) {
            return static_cast<i32>(line.start);
        }
        if (point.y > line.bottom) {
            continue;
        }

        for (size_t i = line.start; i <= line.end; ++i) {
            const auto& glyph = layout.glyphs[i];
            const auto box = approximate_visual_box(glyph);
            const f32 cell_width = std::max(glyph.advance, box.right - box.left);
            const f32 left = std::min(glyph.position.x, box.left);
            const f32 midpoint = left + cell_width * 0.5f;
            if (point.x < midpoint) {
                return static_cast<i32>(i);
            }
        }

        return static_cast<i32>(line.end + 1);
    }

    return static_cast<i32>(layout.glyphs.size());
}

} // namespace hola::text
