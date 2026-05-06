// hola/text/rasterizer.cpp - Text rasterization to RGBA images
#include "hola/text/rasterizer.h"

#include "hola/img/convert.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace hola::text {

namespace {

constexpr char kTextRasterizerDomain[] = "text.rasterizer";

struct Edge {
    f32 x0 = 0.0f;
    f32 y0 = 0.0f;
    f32 x1 = 0.0f;
    f32 y1 = 0.0f;
};

void unpack_color(u32 color, f32& r, f32& g, f32& b, f32& a) {
    r = static_cast<f32>((color >> 24) & 0xFFu) / 255.0f;
    g = static_cast<f32>((color >> 16) & 0xFFu) / 255.0f;
    b = static_cast<f32>((color >> 8) & 0xFFu) / 255.0f;
    a = static_cast<f32>(color & 0xFFu) / 255.0f;
}

void fill_image(img::Image& image, u32 color) {
    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    f32 a = 0.0f;
    unpack_color(color, r, g, b, a);
    image.fill(r, g, b, a);
}

f32 resolve_outline_scale(const LayoutGlyph& glyph, const TextStyle& style) {
    if (glyph.outline_scale > 0.0f) {
        return glyph.outline_scale;
    }
    if (style.font && style.font->metrics().units_per_em > 0.0f) {
        return glyph.font_size / style.font->metrics().units_per_em;
    }
    return glyph.font_size > 0.0f ? glyph.font_size : 1.0f;
}

geo::Path::BBox scaled_outline_bounds(const geo::Path& outline, f32 scale, algo::Vec2 offset) {
    const auto bbox = outline.bounding_box();
    return {
        bbox.min_x * scale + offset.x,
        bbox.min_y * scale + offset.y,
        bbox.max_x * scale + offset.x,
        bbox.max_y * scale + offset.y,
    };
}

void append_outline_edges(const geo::Path& outline,
                          f32 scale,
                          algo::Vec2 offset,
                          f32 tolerance,
                          std::vector<Edge>& edges) {
    if (outline.empty()) {
        return;
    }

    const geo::Path flattened = outline.flatten(tolerance);
    const auto& commands = flattened.commands();
    const auto& points = flattened.points();

    algo::Vec2 current{0.0f, 0.0f};
    algo::Vec2 subpath_start{0.0f, 0.0f};
    i32 point_index = 0;

    auto transform_point = [scale, offset](const algo::Vec2& point) {
        return algo::Vec2{point.x * scale + offset.x, point.y * scale + offset.y};
    };

    for (const auto cmd : commands) {
        switch (cmd) {
        case geo::PathCmd::MoveTo:
            current = transform_point(points[point_index++]);
            subpath_start = current;
            break;
        case geo::PathCmd::LineTo: {
            const auto next = transform_point(points[point_index++]);
            if (std::abs(next.y - current.y) > 1.0e-6f) {
                edges.push_back({current.x, current.y, next.x, next.y});
            }
            current = next;
            break;
        }
        case geo::PathCmd::Close:
            if (std::abs(subpath_start.y - current.y) > 1.0e-6f) {
                edges.push_back({current.x, current.y, subpath_start.x, subpath_start.y});
            }
            current = subpath_start;
            break;
        case geo::PathCmd::QuadTo:
            point_index += 2;
            break;
        case geo::PathCmd::CubicTo:
            point_index += 3;
            break;
        }
    }
}

void blend_pixel(img::Image& image, i32 x, i32 y, u32 color, f32 coverage) {
    if (coverage <= 0.0f ||
        x < 0 || x >= image.width() ||
        y < 0 || y >= image.height()) {
        return;
    }

    coverage = std::clamp(coverage, 0.0f, 1.0f);

    f32 src_r = 0.0f;
    f32 src_g = 0.0f;
    f32 src_b = 0.0f;
    f32 src_a = 0.0f;
    unpack_color(color, src_r, src_g, src_b, src_a);
    src_a *= coverage;

    u8* pixel = image.row(y) + x * 4;

    f32 dst_r = 0.0f;
    f32 dst_g = 0.0f;
    f32 dst_b = 0.0f;
    f32 dst_a = 0.0f;
    img::unpack_pixel(pixel, PixelFormat::RGBA8, dst_r, dst_g, dst_b, dst_a);

    const f32 out_a = src_a + dst_a * (1.0f - src_a);
    const f32 out_r = out_a > 0.0f
                        ? (src_r * src_a + dst_r * dst_a * (1.0f - src_a)) / out_a
                        : 0.0f;
    const f32 out_g = out_a > 0.0f
                        ? (src_g * src_a + dst_g * dst_a * (1.0f - src_a)) / out_a
                        : 0.0f;
    const f32 out_b = out_a > 0.0f
                        ? (src_b * src_a + dst_b * dst_a * (1.0f - src_a)) / out_a
                        : 0.0f;

    img::pack_pixel(out_r, out_g, out_b, out_a, PixelFormat::RGBA8, pixel);
}

void rasterize_edges(img::Image& image, const std::vector<Edge>& edges, u32 color, bool anti_alias) {
    if (edges.empty()) {
        return;
    }

    f32 min_y = std::numeric_limits<f32>::max();
    f32 max_y = std::numeric_limits<f32>::lowest();
    for (const auto& edge : edges) {
        min_y = std::min(min_y, std::min(edge.y0, edge.y1));
        max_y = std::max(max_y, std::max(edge.y0, edge.y1));
    }

    const i32 begin_y = std::max(0, static_cast<i32>(std::floor(min_y)));
    const i32 end_y = std::min(image.height(), static_cast<i32>(std::ceil(max_y)));

    std::vector<f32> crossings;
    for (i32 y = begin_y; y < end_y; ++y) {
        const f32 scanline = static_cast<f32>(y) + 0.5f;
        crossings.clear();

        for (const auto& edge : edges) {
            const f32 edge_min_y = std::min(edge.y0, edge.y1);
            const f32 edge_max_y = std::max(edge.y0, edge.y1);
            if (scanline < edge_min_y || scanline >= edge_max_y) {
                continue;
            }

            const f32 dy = edge.y1 - edge.y0;
            if (std::abs(dy) < 1.0e-6f) {
                continue;
            }

            const f32 t = (scanline - edge.y0) / dy;
            crossings.push_back(edge.x0 + t * (edge.x1 - edge.x0));
        }

        if (crossings.size() < 2) {
            continue;
        }

        std::sort(crossings.begin(), crossings.end());
        for (size_t i = 0; i + 1 < crossings.size(); i += 2) {
            const f32 left = crossings[i];
            const f32 right = crossings[i + 1];
            if (right <= left) {
                continue;
            }

            if (!anti_alias) {
                const i32 fill_begin = std::max(0, static_cast<i32>(std::ceil(left)));
                const i32 fill_end = std::min(image.width(), static_cast<i32>(std::floor(right)));
                for (i32 x = fill_begin; x < fill_end; ++x) {
                    blend_pixel(image, x, y, color, 1.0f);
                }
                continue;
            }

            const i32 pixel_begin = std::max(0, static_cast<i32>(std::floor(left)));
            const i32 pixel_end = std::min(image.width(), static_cast<i32>(std::ceil(right)));
            for (i32 x = pixel_begin; x < pixel_end; ++x) {
                const f32 pixel_left = static_cast<f32>(x);
                const f32 pixel_right = pixel_left + 1.0f;
                const f32 overlap_left = std::max(pixel_left, left);
                const f32 overlap_right = std::min(pixel_right, right);
                const f32 coverage = std::max(0.0f, overlap_right - overlap_left);
                blend_pixel(image, x, y, color, coverage);
            }
        }
    }
}

Result<void> rasterize_layout_into_image(const TextLayout& layout,
                                         const TextStyle& style,
                                         img::Image& image,
                                         algo::Vec2 translation,
                                         bool anti_alias) {
    if (image.format() != PixelFormat::RGBA8) {
        return Status::invalid_argument("text rasterizer requires RGBA8 image output",
                                        kTextRasterizerDomain);
    }

    std::vector<Edge> edges;
    for (const auto& glyph : layout.glyphs) {
        if (!glyph.glyph_data || glyph.glyph_data->outline.empty()) {
            continue;
        }

        edges.clear();
        const f32 scale = resolve_outline_scale(glyph, style);
        append_outline_edges(glyph.glyph_data->outline,
                             scale,
                             glyph.position + translation,
                             anti_alias ? 0.1f : 0.25f,
                             edges);
        rasterize_edges(image, edges, glyph.color, anti_alias);
    }

    return {};
}

Result<std::shared_ptr<img::Image>> create_rgba_image(i32 width, i32 height, u32 background_color) {
    auto image_result = img::Image::create(width, height, PixelFormat::RGBA8);
    if (!image_result.ok()) {
        return image_result.error();
    }

    auto image = image_result.value();
    fill_image(*image, background_color);
    return image;
}

Result<std::shared_ptr<img::Image>> render_layout_internal(const TextLayout& layout,
                                                           const TextStyle& style,
                                                           i32 padding,
                                                           u32 background_color,
                                                           bool anti_alias) {
    const i32 clamped_padding = std::max(0, padding);
    const auto bbox = layout.bounding_box();

    const f32 raw_width = bbox.w > 0.0f ? bbox.w : std::max(layout.total_width, 1.0f);
    const f32 raw_height = bbox.h > 0.0f ? bbox.h : std::max(layout.total_height, 1.0f);
    const i32 width = std::max(1, static_cast<i32>(std::ceil(raw_width)) + clamped_padding * 2);
    const i32 height = std::max(1, static_cast<i32>(std::ceil(raw_height)) + clamped_padding * 2);

    auto image_result = create_rgba_image(width, height, background_color);
    if (!image_result.ok()) {
        return image_result.error();
    }

    auto image = image_result.value();
    if (layout.glyphs.empty()) {
        return image;
    }

    const algo::Vec2 translation{
        static_cast<f32>(clamped_padding) - bbox.x,
        static_cast<f32>(clamped_padding) - bbox.y
    };
    HOLA_TRY(rasterize_layout_into_image(layout, style, *image, translation, anti_alias));
    return image;
}

} // namespace

Result<std::shared_ptr<img::Image>> render_text(std::string_view text,
                                                const RenderTextParams& params) {
    if (text.empty()) {
        return Status::invalid_argument("text cannot be empty", kTextRasterizerDomain);
    }
    if (!params.style.font) {
        return Status::invalid_argument("text style must include a font", kTextRasterizerDomain);
    }
    if (params.style.font_size <= 0.0f) {
        return Status::invalid_argument("font size must be positive", kTextRasterizerDomain);
    }

    const TextLayout layout = layout_text(text, params.style, params.max_width);
    return render_layout_internal(layout,
                                  params.style,
                                  params.padding,
                                  params.background_color,
                                  params.anti_alias);
}

Result<std::shared_ptr<img::Image>> render_layout(const TextLayout& layout,
                                                  const TextStyle& style,
                                                  i32 padding,
                                                  u32 background_color) {
    return render_layout_internal(layout, style, padding, background_color, true);
}

Result<std::shared_ptr<img::Image>> render_text_overlay(const img::Image& background,
                                                        std::string_view text,
                                                        const TextStyle& style,
                                                        f32 x,
                                                        f32 y) {
    if (text.empty()) {
        return Status::invalid_argument("text cannot be empty", kTextRasterizerDomain);
    }
    if (!style.font) {
        return Status::invalid_argument("text style must include a font", kTextRasterizerDomain);
    }

    std::shared_ptr<img::Image> working;
    if (background.format() == PixelFormat::RGBA8) {
        working = background.clone();
    } else {
        auto converted = img::convert(background, PixelFormat::RGBA8);
        if (!converted.ok()) {
            return converted.error();
        }
        working = converted.value();
    }

    const f32 max_width = std::max(0.0f, static_cast<f32>(working->width()) - x);
    const TextLayout layout = layout_text(text, style, max_width);
    HOLA_TRY(rasterize_layout_into_image(layout, style, *working, {x, y}, true));

    if (background.format() == PixelFormat::RGBA8) {
        return working;
    }
    return img::convert(*working, background.format());
}

Result<std::shared_ptr<img::Image>> render_glyph(const GlyphData& glyph,
                                                 f32 font_size,
                                                 u32 color,
                                                 bool anti_alias) {
    if (font_size <= 0.0f) {
        return Status::invalid_argument("font size must be positive", kTextRasterizerDomain);
    }

    if (glyph.outline.empty()) {
        return Status::invalid_argument("glyph has no outline", kTextRasterizerDomain);
    }

    const f32 scale = font_size;
    const auto bbox = scaled_outline_bounds(glyph.outline, scale, {0.0f, 0.0f});
    const i32 padding = 1;
    const i32 width = std::max(1, static_cast<i32>(std::ceil(bbox.max_x - bbox.min_x)) + padding * 2);
    const i32 height = std::max(1, static_cast<i32>(std::ceil(bbox.max_y - bbox.min_y)) + padding * 2);

    auto image_result = create_rgba_image(width, height, 0);
    if (!image_result.ok()) {
        return image_result.error();
    }

    auto image = image_result.value();
    std::vector<Edge> edges;
    append_outline_edges(glyph.outline,
                         scale,
                         {static_cast<f32>(padding) - bbox.min_x,
                          static_cast<f32>(padding) - bbox.min_y},
                         anti_alias ? 0.1f : 0.25f,
                         edges);
    rasterize_edges(*image, edges, color, anti_alias);
    return image;
}

} // namespace hola::text
