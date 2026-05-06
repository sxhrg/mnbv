// hola/text/path_text.cpp - Text on a path implementation
#include "hola/text/path_text.h"

#include "hola/img/convert.h"
#include "hola/text/rasterizer.h"
#include "hola/text/shaper.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace hola::text {

namespace {

constexpr f32 kPathFlattenTolerance = 0.25f;
constexpr f32 kRasterFlattenTolerance = 0.1f;
constexpr f32 kPathTextEpsilon = 1.0e-4f;
constexpr f32 kRadiansToDegrees = 57.29577951308232f;
constexpr f32 kDegreesToRadians = 0.017453292519943295f;

struct PathSegment {
    algo::Vec2 p0;
    algo::Vec2 p1;
    f32 length = 0.0f;
    f32 cumulative_length = 0.0f; // distance from contour start to the end of this segment
};

struct PathContour {
    std::vector<PathSegment> segments;
    f32 total_length = 0.0f;

    bool empty() const {
        return segments.empty() || total_length <= kPathTextEpsilon;
    }
};

struct PathSample {
    algo::Vec2 position;
    algo::Vec2 tangent;
};

void append_segment(std::vector<PathSegment>& segments,
                    algo::Vec2 p0,
                    algo::Vec2 p1,
                    f32& cumulative_length) {
    const f32 length = p0.distance(p1);
    if (length <= kPathTextEpsilon) {
        return;
    }

    cumulative_length += length;
    segments.push_back({p0, p1, length, cumulative_length});
}

PathContour select_longest_contour(const geo::Path& path) {
    const geo::Path flattened = path.flatten(kPathFlattenTolerance);
    const auto& commands = flattened.commands();
    const auto& points = flattened.points();

    PathContour best;
    std::vector<PathSegment> current_segments;
    algo::Vec2 current{0.0f, 0.0f};
    algo::Vec2 subpath_start{0.0f, 0.0f};
    i32 point_index = 0;
    f32 cumulative_length = 0.0f;
    bool has_current_point = false;

    auto finalize_contour = [&]() {
        if (current_segments.empty()) {
            cumulative_length = 0.0f;
            return;
        }

        PathContour contour;
        contour.segments = std::move(current_segments);
        contour.total_length = cumulative_length;
        if (contour.total_length > best.total_length) {
            best = std::move(contour);
        }

        current_segments.clear();
        cumulative_length = 0.0f;
    };

    for (const auto cmd : commands) {
        switch (cmd) {
        case geo::PathCmd::MoveTo:
            finalize_contour();
            current = points[point_index++];
            subpath_start = current;
            has_current_point = true;
            break;
        case geo::PathCmd::LineTo: {
            if (!has_current_point) {
                current = points[point_index++];
                subpath_start = current;
                has_current_point = true;
                break;
            }

            const algo::Vec2 next = points[point_index++];
            append_segment(current_segments, current, next, cumulative_length);
            current = next;
            break;
        }
        case geo::PathCmd::Close:
            if (has_current_point) {
                append_segment(current_segments, current, subpath_start, cumulative_length);
                current = subpath_start;
            }
            break;
        case geo::PathCmd::QuadTo:
            point_index += 2;
            break;
        case geo::PathCmd::CubicTo:
            point_index += 3;
            break;
        }
    }

    finalize_contour();
    return best;
}

PathSample sample_at_distance(const PathContour& contour, f32 distance) {
    if (contour.empty()) {
        return {{0.0f, 0.0f}, {1.0f, 0.0f}};
    }

    const f32 clamped_distance = std::clamp(distance, 0.0f, contour.total_length);

    size_t low = 0;
    size_t high = contour.segments.size();
    while (low + 1 < high) {
        const size_t mid = (low + high) / 2;
        const f32 segment_start = contour.segments[mid].cumulative_length - contour.segments[mid].length;
        if (clamped_distance < segment_start) {
            high = mid;
        } else {
            low = mid;
        }
    }

    const PathSegment& segment = contour.segments[low];
    const f32 segment_start = segment.cumulative_length - segment.length;
    const f32 local_t = segment.length > kPathTextEpsilon
        ? std::clamp((clamped_distance - segment_start) / segment.length, 0.0f, 1.0f)
        : 0.0f;

    algo::Vec2 tangent = segment.p1 - segment.p0;
    const f32 tangent_length = tangent.length();
    if (tangent_length > kPathTextEpsilon) {
        tangent = tangent / tangent_length;
    } else {
        tangent = {1.0f, 0.0f};
    }

    return {segment.p0.lerp(segment.p1, local_t), tangent};
}

PathSample sample_at_extended_distance(const PathContour& contour, f32 distance) {
    if (contour.empty()) {
        return {{0.0f, 0.0f}, {1.0f, 0.0f}};
    }

    if (distance < 0.0f) {
        const PathSegment& segment = contour.segments.front();
        algo::Vec2 tangent = segment.p1 - segment.p0;
        const f32 tangent_length = tangent.length();
        if (tangent_length > kPathTextEpsilon) {
            tangent = tangent / tangent_length;
        } else {
            tangent = {1.0f, 0.0f};
        }
        return {segment.p0 + tangent * distance, tangent};
    }

    if (distance > contour.total_length) {
        const PathSegment& segment = contour.segments.back();
        algo::Vec2 tangent = segment.p1 - segment.p0;
        const f32 tangent_length = tangent.length();
        if (tangent_length > kPathTextEpsilon) {
            tangent = tangent / tangent_length;
        } else {
            tangent = {1.0f, 0.0f};
        }
        return {segment.p1 + tangent * (distance - contour.total_length), tangent};
    }

    return sample_at_distance(contour, distance);
}

f32 resolve_outline_scale(const TextStyle& style) {
    if (!style.font) {
        return style.font_size > 0.0f ? style.font_size : 1.0f;
    }

    const f32 units_per_em = style.font->metrics().units_per_em;
    if (units_per_em > 0.0f) {
        return style.font_size / units_per_em;
    }
    return style.font_size > 0.0f ? style.font_size : 1.0f;
}

f32 resolve_space_advance(const TextStyle& style, f32 outline_scale) {
    if (style.font) {
        if (const auto* glyph = style.font->glyph(' ')) {
            if (glyph->metrics.advance_x > 0.0f) {
                return glyph->metrics.advance_x * outline_scale + style.letter_spacing;
            }
        }
    }
    return style.font_size * 0.5f + style.letter_spacing;
}

f32 resolve_glyph_advance(const ShapedGlyph& shaped_glyph,
                          const TextStyle& style,
                          const PathTextParams& params,
                          f32 outline_scale,
                          f32 space_advance) {
    f32 advance = shaped_glyph.x_advance + style.letter_spacing + params.letter_spacing;

    if (shaped_glyph.codepoint == '\t') {
        return space_advance * 4.0f;
    }
    if (shaped_glyph.codepoint == ' ' && advance <= 0.0f) {
        return space_advance;
    }

    if (advance <= 0.0f && style.font) {
        if (const auto* glyph = style.font->glyph(shaped_glyph.codepoint)) {
            if (glyph->metrics.advance_x > 0.0f) {
                advance = glyph->metrics.advance_x * outline_scale +
                          style.letter_spacing +
                          params.letter_spacing;
            }
        }
    }

    if (advance <= 0.0f) {
        advance = std::max(style.font_size * 0.3f + params.letter_spacing, 0.0f);
    }
    return advance;
}

void expand_bounds(PathTextLayout::BBox& bounds,
                   bool& has_bounds,
                   const algo::Vec2& point) {
    if (!has_bounds) {
        bounds.x = point.x;
        bounds.y = point.y;
        bounds.w = 0.0f;
        bounds.h = 0.0f;
        has_bounds = true;
        return;
    }

    const f32 min_x = std::min(bounds.x, point.x);
    const f32 min_y = std::min(bounds.y, point.y);
    const f32 max_x = std::max(bounds.x + bounds.w, point.x);
    const f32 max_y = std::max(bounds.y + bounds.h, point.y);

    bounds.x = min_x;
    bounds.y = min_y;
    bounds.w = max_x - min_x;
    bounds.h = max_y - min_y;
}

void expand_transformed_rect(PathTextLayout::BBox& bounds,
                             bool& has_bounds,
                             const PathTextLayout::PathGlyph& glyph,
                             f32 min_x,
                             f32 min_y,
                             f32 max_x,
                             f32 max_y) {
    const f32 radians = glyph.rotation * kDegreesToRadians;
    const f32 cos_r = std::cos(radians);
    const f32 sin_r = std::sin(radians);

    const algo::Vec2 corners[4] = {
        {min_x, min_y},
        {max_x, min_y},
        {max_x, max_y},
        {min_x, max_y},
    };

    for (const auto& corner : corners) {
        const algo::Vec2 transformed{
            corner.x * cos_r - corner.y * sin_r + glyph.position.x,
            corner.x * sin_r + corner.y * cos_r + glyph.position.y,
        };
        expand_bounds(bounds, has_bounds, transformed);
    }
}

} // namespace

PathTextLayout::BBox PathTextLayout::bounding_box() const {
    PathTextLayout::BBox bounds;
    bool has_bounds = false;

    for (const auto& glyph : glyphs) {
        if (glyph.glyph_data && !glyph.glyph_data->outline.empty()) {
            const auto bbox = glyph.glyph_data->outline.bounding_box();
            expand_transformed_rect(bounds,
                                    has_bounds,
                                    glyph,
                                    bbox.min_x * glyph.outline_scale,
                                    bbox.min_y * glyph.outline_scale,
                                    bbox.max_x * glyph.outline_scale,
                                    bbox.max_y * glyph.outline_scale);
            continue;
        }

        const f32 fallback_width = std::max(glyph.advance, glyph.font_size * 0.3f);
        const f32 fallback_height = std::max(glyph.font_size, 1.0f);
        expand_transformed_rect(bounds,
                                has_bounds,
                                glyph,
                                0.0f,
                                0.0f,
                                fallback_width,
                                fallback_height);
    }

    if (!has_bounds) {
        return {};
    }
    return bounds;
}

PathTextLayout layout_on_path(std::string_view text,
                              const TextStyle& style,
                              const geo::Path& path,
                              const PathTextParams& params) {
    PathTextLayout result;
    const auto codepoints = utf8_to_codepoints(text);
    result.total_codepoints = static_cast<i32>(codepoints.size());

    if (codepoints.empty() || !style.font || style.font_size <= 0.0f || path.empty()) {
        return result;
    }

    const PathContour contour = select_longest_contour(path);
    if (contour.empty()) {
        return result;
    }

    result.path_length = contour.total_length;

    const auto shaped = shape_text(text, *style.font, style.font_size);
    if (shaped.empty()) {
        return result;
    }

    const f32 outline_scale = resolve_outline_scale(style);
    const f32 space_advance = resolve_space_advance(style, outline_scale);

    f32 total_advance = 0.0f;
    f32 measure_cursor = 0.0f;
    for (const auto& shaped_glyph : shaped) {
        measure_cursor += shaped_glyph.x_offset;
        measure_cursor += resolve_glyph_advance(shaped_glyph, style, params, outline_scale, space_advance);
        total_advance = std::max(total_advance, measure_cursor);
    }
    result.total_advance = std::max(total_advance, 0.0f);

    f32 cursor = params.start_offset;
    switch (params.alignment) {
    case PathTextParams::Align::Center:
        cursor += (result.path_length - result.total_advance) * 0.5f;
        break;
    case PathTextParams::Align::Right:
        cursor += result.path_length - result.total_advance;
        break;
    case PathTextParams::Align::Left:
    default:
        break;
    }

    for (size_t glyph_index = 0; glyph_index < shaped.size(); ++glyph_index) {
        const auto& shaped_glyph = shaped[glyph_index];
        const f32 advance = resolve_glyph_advance(shaped_glyph,
                                                  style,
                                                  params,
                                                  outline_scale,
                                                  space_advance);

        cursor += shaped_glyph.x_offset;
        const f32 origin_distance = cursor;
        const f32 end_distance = origin_distance + advance;

        const bool before_start = end_distance <= kPathTextEpsilon;
        const bool beyond_end = origin_distance >= result.path_length - kPathTextEpsilon;
        const bool would_overflow = end_distance > result.path_length + kPathTextEpsilon;

        if (params.truncate_to_fit && before_start) {
            if (result.overflow_codepoint < 0) {
                result.overflow_codepoint = static_cast<i32>(glyph_index);
            }
            cursor = end_distance;
            continue;
        }

        if (params.truncate_to_fit && (beyond_end || would_overflow)) {
            if (result.overflow_codepoint < 0) {
                result.overflow_codepoint = static_cast<i32>(glyph_index);
            }
            break;
        }

        const f32 sample_distance = params.reverse
            ? result.path_length - origin_distance
            : origin_distance;

        const auto sample = sample_at_extended_distance(contour, sample_distance);
        algo::Vec2 tangent = params.reverse
            ? algo::Vec2{-sample.tangent.x, -sample.tangent.y}
            : sample.tangent;
        if (tangent.length() <= kPathTextEpsilon) {
            tangent = {1.0f, 0.0f};
        }

        const algo::Vec2 normal{-tangent.y, tangent.x};
        const algo::Vec2 normal_offset{
            normal.x * params.perpendicular_offset,
            normal.y * params.perpendicular_offset,
        };

        PathTextLayout::PathGlyph placed;
        placed.codepoint = shaped_glyph.codepoint;
        placed.position = sample.position + normal_offset;
        placed.tangent = tangent;
        placed.normal = normal;
        placed.rotation = params.align_to_path
            ? std::atan2(tangent.y, tangent.x) * kRadiansToDegrees
            : 0.0f;
        placed.advance = advance;
        placed.path_offset = origin_distance;
        placed.font_size = style.font_size;
        placed.outline_scale = outline_scale;
        placed.color = style.color;
        placed.glyph_data = style.font->glyph(shaped_glyph.codepoint);

        result.glyphs.push_back(placed);
        cursor = end_distance;
    }

    result.consumed_codepoints = static_cast<i32>(result.glyphs.size());
    return result;
}

Result<std::shared_ptr<img::Image>> render_path_text(std::string_view text,
                                                     const TextStyle& style,
                                                     const geo::Path& path,
                                                     const PathTextParams& params,
                                                     i32 width,
                                                     i32 height) {
    if (text.empty() || !style.font) {
        return Status::invalid_argument("Empty text or null font", "text");
    }
    if (style.font_size <= 0.0f) {
        return Status::invalid_argument("Font size must be positive", "text");
    }
    if (width <= 0 || height <= 0) {
        return Status::invalid_argument("Invalid image dimensions", "text");
    }

    auto image_result = img::Image::create(width, height, PixelFormat::RGBA8);
    if (!image_result.ok()) {
        return image_result.error();
    }
    auto image = image_result.value();

    const auto layout = layout_on_path(text, style, path, params);

    for (const auto& glyph : layout.glyphs) {
        if (!glyph.glyph_data || glyph.glyph_data->outline.empty()) {
            continue;
        }

        const auto flattened = glyph.glyph_data->outline.flatten(kRasterFlattenTolerance);
        const auto& commands = flattened.commands();
        const auto& points = flattened.points();

        const f32 radians = glyph.rotation * kDegreesToRadians;
        const f32 cos_r = std::cos(radians);
        const f32 sin_r = std::sin(radians);

        struct Edge {
            f32 x0 = 0.0f;
            f32 y0 = 0.0f;
            f32 x1 = 0.0f;
            f32 y1 = 0.0f;
        };

        std::vector<Edge> edges;
        f32 current_x = 0.0f;
        f32 current_y = 0.0f;
        f32 subpath_x = 0.0f;
        f32 subpath_y = 0.0f;
        i32 point_index = 0;

        auto transform_point = [&](f32 local_x, f32 local_y) -> std::pair<f32, f32> {
            const f32 scaled_x = local_x * glyph.outline_scale;
            const f32 scaled_y = local_y * glyph.outline_scale;
            return {
                scaled_x * cos_r - scaled_y * sin_r + glyph.position.x,
                scaled_x * sin_r + scaled_y * cos_r + glyph.position.y,
            };
        };

        for (const auto cmd : commands) {
            switch (cmd) {
            case geo::PathCmd::MoveTo: {
                const auto [next_x, next_y] = transform_point(points[point_index].x,
                                                              points[point_index].y);
                current_x = next_x;
                current_y = next_y;
                subpath_x = next_x;
                subpath_y = next_y;
                ++point_index;
                break;
            }
            case geo::PathCmd::LineTo: {
                const auto [next_x, next_y] = transform_point(points[point_index].x,
                                                              points[point_index].y);
                if (std::abs(current_y - next_y) > kPathTextEpsilon) {
                    edges.push_back({current_x, current_y, next_x, next_y});
                }
                current_x = next_x;
                current_y = next_y;
                ++point_index;
                break;
            }
            case geo::PathCmd::Close:
                if (std::abs(current_y - subpath_y) > kPathTextEpsilon) {
                    edges.push_back({current_x, current_y, subpath_x, subpath_y});
                }
                current_x = subpath_x;
                current_y = subpath_y;
                break;
            case geo::PathCmd::QuadTo:
                point_index += 2;
                break;
            case geo::PathCmd::CubicTo:
                point_index += 3;
                break;
            }
        }

        if (edges.empty()) {
            continue;
        }

        const f32 src_r = static_cast<f32>((glyph.color >> 24) & 0xFFu) / 255.0f;
        const f32 src_g = static_cast<f32>((glyph.color >> 16) & 0xFFu) / 255.0f;
        const f32 src_b = static_cast<f32>((glyph.color >> 8) & 0xFFu) / 255.0f;
        const f32 src_a = static_cast<f32>(glyph.color & 0xFFu) / 255.0f;

        for (i32 y = 0; y < image->height(); ++y) {
            const f32 scanline = static_cast<f32>(y) + 0.5f;
            std::vector<f32> crossings;
            crossings.reserve(edges.size());

            for (const auto& edge : edges) {
                const f32 min_y = std::min(edge.y0, edge.y1);
                const f32 max_y = std::max(edge.y0, edge.y1);
                if (scanline < min_y || scanline >= max_y) {
                    continue;
                }

                const f32 dy = edge.y1 - edge.y0;
                if (std::abs(dy) < kPathTextEpsilon) {
                    continue;
                }

                const f32 t = (scanline - edge.y0) / dy;
                crossings.push_back(edge.x0 + t * (edge.x1 - edge.x0));
            }

            if (crossings.size() < 2) {
                continue;
            }

            std::sort(crossings.begin(), crossings.end());

            u8* row = image->row(y);
            for (size_t crossing_index = 0; crossing_index + 1 < crossings.size(); crossing_index += 2) {
                const f32 left = crossings[crossing_index];
                const f32 right = crossings[crossing_index + 1];
                const i32 begin_x = std::max(0, static_cast<i32>(std::floor(left)));
                const i32 end_x = std::min(image->width(), static_cast<i32>(std::ceil(right)));

                for (i32 x = begin_x; x < end_x; ++x) {
                    const f32 pixel_left = static_cast<f32>(x);
                    const f32 pixel_right = pixel_left + 1.0f;
                    const f32 overlap = std::max(0.0f,
                                                 std::min(pixel_right, right) -
                                                 std::max(pixel_left, left));
                    if (overlap <= 0.0f) {
                        continue;
                    }

                    const f32 alpha = src_a * std::clamp(overlap, 0.0f, 1.0f);
                    f32 dst_r = 0.0f;
                    f32 dst_g = 0.0f;
                    f32 dst_b = 0.0f;
                    f32 dst_a = 0.0f;
                    img::unpack_pixel(row + x * 4, PixelFormat::RGBA8, dst_r, dst_g, dst_b, dst_a);

                    const f32 out_a = alpha + dst_a * (1.0f - alpha);
                    const f32 out_r = out_a > 0.0f
                        ? (src_r * alpha + dst_r * dst_a * (1.0f - alpha)) / out_a
                        : 0.0f;
                    const f32 out_g = out_a > 0.0f
                        ? (src_g * alpha + dst_g * dst_a * (1.0f - alpha)) / out_a
                        : 0.0f;
                    const f32 out_b = out_a > 0.0f
                        ? (src_b * alpha + dst_b * dst_a * (1.0f - alpha)) / out_a
                        : 0.0f;

                    img::pack_pixel(out_r, out_g, out_b, out_a, PixelFormat::RGBA8, row + x * 4);
                }
            }
        }
    }

    return image;
}

} // namespace hola::text
