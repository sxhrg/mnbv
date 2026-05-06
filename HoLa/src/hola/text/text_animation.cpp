// hola/text/text_animation.cpp - Per-character text animation implementation
#include "hola/text/text_animation.h"
#include "hola/text/rasterizer.h"
#include "hola/text/shaper.h"
#include "hola/img/convert.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace hola::text {

// ---- easing helpers ----

namespace {

constexpr char kTextAnimationDomain[] = "text.animation";
constexpr f32 kPi = 3.14159265358979323846f;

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

void rasterize_edges(img::Image& image, const std::vector<Edge>& edges, u32 color) {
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

f32 resolve_outline_scale(const LayoutGlyph& glyph) {
    if (glyph.outline_scale > 0.0f) {
        return glyph.outline_scale;
    }
    if (glyph.font_size > 0.0f) {
        return glyph.font_size;
    }
    return 1.0f;
}

u32 resolve_glyph_color(const LayoutGlyph& glyph, const CharTransform& transform) {
    const u32 base_color = transform.override_color ? transform.color : glyph.color;
    const f32 alpha = std::clamp(static_cast<f32>(base_color & 0xFFu) * transform.opacity,
                                 0.0f,
                                 255.0f);
    return (base_color & 0xFFFFFF00u) | static_cast<u32>(std::round(alpha));
}

void append_transformed_outline_edges(const geo::Path& outline,
                                      f32 scale,
                                      f32 rotation_deg,
                                      algo::Vec2 origin,
                                      std::vector<Edge>& edges) {
    if (outline.empty() || scale <= 0.0f) {
        return;
    }

    const auto bbox = outline.bounding_box();
    const algo::Vec2 pivot{
        (bbox.min_x + bbox.max_x) * 0.5f * scale,
        (bbox.min_y + bbox.max_y) * 0.5f * scale
    };
    const f32 radians = rotation_deg * (kPi / 180.0f);
    const f32 cos_theta = std::cos(radians);
    const f32 sin_theta = std::sin(radians);

    const geo::Path flattened = outline.flatten(0.1f);
    const auto& commands = flattened.commands();
    const auto& points = flattened.points();

    auto transform_point = [&](const algo::Vec2& point) {
        const algo::Vec2 scaled{point.x * scale, point.y * scale};
        const algo::Vec2 delta = scaled - pivot;
        return algo::Vec2{
            origin.x + pivot.x + delta.x * cos_theta - delta.y * sin_theta,
            origin.y + pivot.y + delta.x * sin_theta + delta.y * cos_theta
        };
    };

    algo::Vec2 current{0.0f, 0.0f};
    algo::Vec2 subpath_start{0.0f, 0.0f};
    i32 point_index = 0;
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

static f64 clamp01(f64 v) { return std::clamp(v, 0.0, 1.0); }

static f64 ease_out_bounce(f64 t) {
    if (t < 1.0 / 2.75) {
        return 7.5625 * t * t;
    } else if (t < 2.0 / 2.75) {
        t -= 1.5 / 2.75;
        return 7.5625 * t * t + 0.75;
    } else if (t < 2.5 / 2.75) {
        t -= 2.25 / 2.75;
        return 7.5625 * t * t + 0.9375;
    } else {
        t -= 2.625 / 2.75;
        return 7.5625 * t * t + 0.984375;
    }
}

static f64 ease_out_cubic(f64 t) {
    t = 1.0 - t;
    return 1.0 - t * t * t;
}

// Simple hash for deterministic per-character randomness
static f32 char_hash(i32 index, f32 seed) {
    auto n = static_cast<u32>(index * 73856093 + static_cast<i32>(seed * 19349663.0f));
    n = (n ^ (n >> 13)) * 0x5bd1e995;
    n = n ^ (n >> 15);
    return static_cast<f32>(n & 0xFFFF) / 65535.0f;
}

} // namespace

// ---- built-in animation presets ----

namespace text_anims {

CharAnimFunc typewriter(f64 chars_per_second) {
    return [chars_per_second](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 reveal_time = static_cast<f64>(char_index) / chars_per_second;
        ct.opacity = (time >= reveal_time) ? 1.0f : 0.0f;
        return ct;
    };
}

CharAnimFunc fade_in(f64 duration, f64 stagger) {
    return [duration, stagger](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 start = static_cast<f64>(char_index) * stagger;
        f64 t = clamp01((time - start) / duration);
        ct.opacity = static_cast<f32>(t);
        return ct;
    };
}

CharAnimFunc fade_out(f64 duration, f64 stagger) {
    return [duration, stagger](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 start = static_cast<f64>(char_index) * stagger;
        f64 t = clamp01((time - start) / duration);
        ct.opacity = static_cast<f32>(1.0 - t);
        return ct;
    };
}

CharAnimFunc scale_up(f64 duration, f64 stagger) {
    return [duration, stagger](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 start = static_cast<f64>(char_index) * stagger;
        f64 t = clamp01((time - start) / duration);
        t = ease_out_cubic(t);
        ct.scale = static_cast<f32>(t);
        ct.opacity = static_cast<f32>(std::min(1.0, t * 2.0));
        return ct;
    };
}

CharAnimFunc bounce_in(f64 duration, f64 stagger, f32 height) {
    return [duration, stagger, height](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 start = static_cast<f64>(char_index) * stagger;
        f64 t = clamp01((time - start) / duration);
        f64 bounce = ease_out_bounce(t);
        ct.offset.y = -height * static_cast<f32>(1.0 - bounce);
        ct.opacity = (t > 0.0) ? 1.0f : 0.0f;
        return ct;
    };
}

CharAnimFunc wave(f32 amplitude, f32 frequency, f32 speed) {
    return [amplitude, frequency, speed](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 phase = static_cast<f64>(char_index) * static_cast<f64>(frequency)
                  + time * static_cast<f64>(speed);
        ct.offset.y = amplitude * static_cast<f32>(std::sin(phase));
        return ct;
    };
}

CharAnimFunc shake(f32 intensity, f32 speed) {
    return [intensity, speed](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f32 t = static_cast<f32>(time) * speed;
        ct.offset.x = (char_hash(char_index, t) * 2.0f - 1.0f) * intensity;
        ct.offset.y = (char_hash(char_index + 1000, t) * 2.0f - 1.0f) * intensity;
        return ct;
    };
}

CharAnimFunc rotate_in(f64 duration, f64 stagger, f32 start_angle) {
    return [duration, stagger, start_angle](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 start = static_cast<f64>(char_index) * stagger;
        f64 t = clamp01((time - start) / duration);
        t = ease_out_cubic(t);
        ct.rotation_deg = start_angle * static_cast<f32>(1.0 - t);
        ct.opacity = static_cast<f32>(std::min(1.0, t * 2.0));
        return ct;
    };
}

CharAnimFunc color_cycle(f32 speed) {
    return [speed](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 hue = std::fmod(static_cast<f64>(char_index) * 0.1 + time * static_cast<f64>(speed), 1.0);
        if (hue < 0.0) hue += 1.0;

        // HSV to RGB (S=1, V=1)
        f64 h6 = hue * 6.0;
        i32 hi = static_cast<i32>(h6) % 6;
        f64 f = h6 - std::floor(h6);
        f64 q = 1.0 - f;

        f32 r = 0, g = 0, b = 0;
        switch (hi) {
            case 0: r = 1.0f; g = static_cast<f32>(f);   b = 0.0f;                  break;
            case 1: r = static_cast<f32>(q); g = 1.0f;   b = 0.0f;                  break;
            case 2: r = 0.0f; g = 1.0f;                  b = static_cast<f32>(f);   break;
            case 3: r = 0.0f; g = static_cast<f32>(q);   b = 1.0f;                  break;
            case 4: r = static_cast<f32>(f); g = 0.0f;   b = 1.0f;                  break;
            case 5: r = 1.0f; g = 0.0f;                  b = static_cast<f32>(q);   break;
        }

        ct.color = (static_cast<u32>(r * 255.0f) << 24)
                 | (static_cast<u32>(g * 255.0f) << 16)
                 | (static_cast<u32>(b * 255.0f) << 8)
                 | 0xFF;
        ct.override_color = true;
        return ct;
    };
}

CharAnimFunc karaoke(f64 chars_per_second, u32 highlight_color) {
    return [chars_per_second, highlight_color](i32 char_index, i32 /*total_chars*/, f64 time) -> CharTransform {
        CharTransform ct;
        f64 reveal_time = static_cast<f64>(char_index) / chars_per_second;
        ct.color = (time >= reveal_time) ? highlight_color : 0xFFFFFFFF;
        ct.override_color = true;
        return ct;
    };
}

} // namespace text_anims

// ---- public API ----

std::vector<CharTransform> compute_char_transforms(
    const TextLayout& layout,
    const CharAnimFunc& anim,
    f64 time)
{
    i32 total = static_cast<i32>(layout.glyphs.size());
    std::vector<CharTransform> result;
    result.reserve(static_cast<size_t>(total));
    const CharAnimFunc resolved_anim = anim
        ? anim
        : [](i32, i32, f64) -> CharTransform { return {}; };

    for (i32 i = 0; i < total; ++i) {
        result.push_back(resolved_anim(i, total, time));
    }

    return result;
}

Result<std::shared_ptr<img::Image>> render_animated_layout(
    const TextLayout& layout,
    const CharAnimFunc& anim,
    f64 time,
    i32 width, i32 height,
    algo::Vec2 translation)
{
    if (width <= 0 || height <= 0) {
        return Status::invalid_argument("Invalid image dimensions", kTextAnimationDomain);
    }

    auto image_result = img::Image::create(width, height, PixelFormat::RGBA8);
    if (!image_result.ok()) {
        return image_result.error();
    }
    auto image = image_result.value();
    image->fill(0.0f, 0.0f, 0.0f, 0.0f);

    if (layout.glyphs.empty()) {
        return image;
    }

    const CharAnimFunc resolved_anim = anim
        ? anim
        : [](i32, i32, f64) -> CharTransform { return {}; };
    const auto transforms = compute_char_transforms(layout, resolved_anim, time);

    std::vector<Edge> edges;
    for (size_t i = 0; i < layout.glyphs.size(); ++i) {
        const auto& glyph = layout.glyphs[i];
        const auto& transform = transforms[i];

        if (transform.opacity <= 0.0f || transform.scale <= 0.0f) {
            continue;
        }
        if (!glyph.glyph_data || glyph.glyph_data->outline.empty()) {
            continue;
        }

        edges.clear();
        append_transformed_outline_edges(glyph.glyph_data->outline,
                                         resolve_outline_scale(glyph) * transform.scale,
                                         transform.rotation_deg,
                                         glyph.position + translation + transform.offset,
                                         edges);
        rasterize_edges(*image, edges, resolve_glyph_color(glyph, transform));
    }

    return image;
}

Result<std::shared_ptr<img::Image>> render_animated_text(
    std::string_view text,
    const TextStyle& style,
    const CharAnimFunc& anim,
    f64 time,
    i32 width, i32 height)
{
    if (text.empty() || !style.font) {
        return Status::invalid_argument("Empty text or null font", "text");
    }
    if (style.font_size <= 0.0f) {
        return Status::invalid_argument("Font size must be positive", "text");
    }
    const auto layout = layout_text(text, style, static_cast<f32>(width));
    const f32 y_base = (static_cast<f32>(height) - layout.total_height) * 0.5f;
    return render_animated_layout(layout, anim, time, width, height, {0.0f, y_base});
}

} // namespace hola::text
