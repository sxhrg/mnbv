#include "hola/img/brush.h"
#include "hola/img/convert.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>

namespace hola::img {

namespace {

constexpr f32 kBrushEpsilon = 1.0e-6f;

BrushParams normalize_brush_params(BrushParams params) {
    params.size = std::max(0.0f, params.size);
    params.hardness = algo::clamp(params.hardness, 0.0f, 1.0f);
    params.opacity = algo::clamp(params.opacity, 0.0f, 1.0f);
    params.flow = algo::clamp(params.flow, 0.0f, 1.0f);
    params.spacing = std::max(0.0f, params.spacing);
    params.r = algo::clamp(params.r, 0.0f, 1.0f);
    params.g = algo::clamp(params.g, 0.0f, 1.0f);
    params.b = algo::clamp(params.b, 0.0f, 1.0f);
    params.a = algo::clamp(params.a, 0.0f, 1.0f);
    return params;
}

bool brush_has_coverage(const BrushParams& params) {
    return params.size > kBrushEpsilon
        && params.opacity > kBrushEpsilon
        && params.flow > kBrushEpsilon
        && params.a > kBrushEpsilon;
}

i32 brush_tip_diameter(f32 size) {
    i32 diameter = std::max(1, static_cast<i32>(std::ceil(size)));
    if ((diameter & 1) == 0) {
        ++diameter;
    }
    return diameter;
}

f32 stroke_spacing_px(const BrushParams& params) {
    return std::max(1.0f, params.size * params.spacing);
}

template <typename Fn>
Result<void> walk_stroke_samples(const std::vector<StrokePoint>& points,
                                 f32 spacing_px,
                                 Fn&& fn) {
    if (points.empty()) {
        return {};
    }

    const f32 normalized_spacing = std::max(spacing_px, 1.0e-3f);
    auto clamp_pressure = [](f32 pressure) {
        return algo::clamp(pressure, 0.0f, 1.0f);
    };

    HOLA_TRY(fn(points.front().position, clamp_pressure(points.front().pressure)));

    algo::Vec2 last_emitted = points.front().position;
    f32 distance_since_last = 0.0f;

    for (size_t i = 1; i < points.size(); ++i) {
        const algo::Vec2 from = points[i - 1].position;
        const algo::Vec2 to = points[i].position;
        const f32 seg_len = from.distance(to);
        if (seg_len <= kBrushEpsilon) {
            continue;
        }

        f32 cursor = 0.0f;
        while (distance_since_last + (seg_len - cursor) >= normalized_spacing) {
            const f32 step = normalized_spacing - distance_since_last;
            cursor += step;

            const f32 t = algo::clamp(cursor / seg_len, 0.0f, 1.0f);
            const algo::Vec2 sample = from.lerp(to, t);
            const f32 pressure = points[i - 1].pressure
                + (points[i].pressure - points[i - 1].pressure) * t;

            HOLA_TRY(fn(sample, clamp_pressure(pressure)));
            last_emitted = sample;
            distance_since_last = 0.0f;
        }

        distance_since_last += seg_len - cursor;
    }

    const algo::Vec2 last_point = points.back().position;
    if (last_emitted.distance(last_point) > 1.0e-3f) {
        HOLA_TRY(fn(last_point, clamp_pressure(points.back().pressure)));
    }

    return {};
}

} // namespace

std::shared_ptr<Image> generate_brush_tip(const BrushParams& params) {
    const BrushParams normalized = normalize_brush_params(params);
    const i32 diameter = brush_tip_diameter(normalized.size);

    auto res = Image::create(diameter, diameter, PixelFormat::RGBA8);
    if (!res.ok()) return nullptr;
    auto img = res.value();

    if (!brush_has_coverage(normalized)) {
        img->fill(0.0f, 0.0f, 0.0f, 0.0f);
        return img;
    }

    const f32 radius = normalized.size * 0.5f;
    f32 center = static_cast<f32>(diameter) * 0.5f;
    const auto& info = img->format_info();
    i32 bpp = info.bytes_per_pixel;

    for (i32 y = 0; y < diameter; ++y) {
        u8* row = img->row(y);
        for (i32 x = 0; x < diameter; ++x) {
            f32 dx = (static_cast<f32>(x) + 0.5f) - center;
            f32 dy = (static_cast<f32>(y) + 0.5f) - center;
            f32 dist = std::sqrt(dx * dx + dy * dy);

            f32 alpha = 0.0f;
            if (dist <= radius) {
                f32 norm_dist = dist / radius; // 0 at center, 1 at edge
                // Hardness controls falloff: hard=1 means sharp edge, hard=0 means linear falloff
                f32 inner_radius = normalized.hardness; // fraction where full opacity starts falling
                if (norm_dist <= inner_radius) {
                    alpha = 1.0f;
                } else {
                    // Smooth falloff from inner_radius to 1.0
                    f32 t = (norm_dist - inner_radius) / (1.0f - inner_radius + 1e-6f);
                    alpha = 1.0f - t * t; // quadratic falloff
                }
                alpha *= normalized.opacity * normalized.flow;
            }

            pack_pixel(normalized.r, normalized.g, normalized.b, alpha * normalized.a,
                       img->format(), row + x * bpp);
        }
    }
    return img;
}

// Stamp a brush dab onto target at given position
static void stamp_dab(Image& target, const std::shared_ptr<Image>& tip,
                       i32 cx, i32 cy, f32 opacity_mult) {
    if (!tip) return;
    i32 tw = tip->width();
    i32 th = tip->height();
    i32 half_w = tw / 2;
    i32 half_h = th / 2;

    const auto& info = target.format_info();
    i32 bpp = info.bytes_per_pixel;
    const auto& tip_info = tip->format_info();
    i32 tip_bpp = tip_info.bytes_per_pixel;

    for (i32 ty = 0; ty < th; ++ty) {
        i32 dy = cy - half_h + ty;
        if (dy < 0 || dy >= target.height()) continue;

        const u8* tip_row = tip->row(ty);
        u8* dst_row = target.row(dy);

        for (i32 tx = 0; tx < tw; ++tx) {
            i32 dx = cx - half_w + tx;
            if (dx < 0 || dx >= target.width()) continue;

            f32 sr, sg, sb, sa;
            unpack_pixel(tip_row + tx * tip_bpp, tip->format(), sr, sg, sb, sa);
            sa *= opacity_mult;
            if (sa < 1e-6f) continue;

            f32 dr, dg, db, da;
            unpack_pixel(dst_row + dx * bpp, target.format(), dr, dg, db, da);

            // Alpha compositing (src over dst)
            f32 out_a = sa + da * (1.0f - sa);
            f32 out_r, out_g, out_b;
            if (out_a > 1e-6f) {
                out_r = (sr * sa + dr * da * (1.0f - sa)) / out_a;
                out_g = (sg * sa + dg * da * (1.0f - sa)) / out_a;
                out_b = (sb * sa + db * da * (1.0f - sa)) / out_a;
            } else {
                out_r = out_g = out_b = 0.0f;
            }

            pack_pixel(out_r, out_g, out_b, out_a, target.format(), dst_row + dx * bpp);
        }
    }
}

Result<void> paint_dab(
    Image& target,
    algo::Vec2 position,
    const BrushParams& params,
    f32 pressure)
{
    BrushParams adjusted = normalize_brush_params(params);
    const f32 clamped_pressure = algo::clamp(pressure, 0.0f, 1.0f);

    if (adjusted.pressure_size) {
        adjusted.size *= clamped_pressure;
    }
    if (adjusted.pressure_opacity) {
        adjusted.opacity *= clamped_pressure;
    }

    if (!brush_has_coverage(adjusted)) {
        return {};
    }

    auto tip = generate_brush_tip(adjusted);
    if (!tip) return Status::internal("Failed to generate brush tip", "img");

    i32 cx = static_cast<i32>(std::round(position.x));
    i32 cy = static_cast<i32>(std::round(position.y));
    stamp_dab(target, tip, cx, cy, 1.0f);
    return {};
}

Result<void> paint_stroke(
    Image& target,
    const std::vector<StrokePoint>& points,
    const BrushParams& params)
{
    const BrushParams normalized = normalize_brush_params(params);
    if (points.empty() || !brush_has_coverage(normalized)) {
        return {};
    }

    return walk_stroke_samples(
        points,
        stroke_spacing_px(normalized),
        [&](algo::Vec2 sample, f32 sample_pressure) {
            return paint_dab(target, sample, normalized, sample_pressure);
        });
}

Result<void> erase_stroke(
    Image& target,
    const std::vector<StrokePoint>& points,
    f32 size, f32 hardness)
{
    if (points.empty()) return {};

    BrushParams eraser;
    eraser.size = size;
    eraser.hardness = hardness;
    eraser.opacity = 1.0f;
    eraser.flow = 1.0f;
    eraser.spacing = 0.25f;
    eraser.r = 0; eraser.g = 0; eraser.b = 0; eraser.a = 1;
    eraser.pressure_size = false;
    eraser.pressure_opacity = false;

    eraser = normalize_brush_params(eraser);
    if (!brush_has_coverage(eraser)) {
        return {};
    }

    auto tip = generate_brush_tip(eraser);
    if (!tip) {
        return Status::internal("Failed to generate eraser tip", "img");
    }

    const i32 diameter = tip->width();
    const i32 half_w = diameter / 2;
    const i32 half_h = tip->height() / 2;
    const auto& tip_info = tip->format_info();
    const i32 tip_bpp = tip_info.bytes_per_pixel;
    const auto& tgt_info = target.format_info();
    const i32 tgt_bpp = tgt_info.bytes_per_pixel;

    auto erase_at = [&](algo::Vec2 pos) {
        i32 cx = static_cast<i32>(std::round(pos.x));
        i32 cy = static_cast<i32>(std::round(pos.y));
        for (i32 ty = 0; ty < diameter; ++ty) {
            i32 dy = cy - half_h + ty;
            if (dy < 0 || dy >= target.height()) continue;
            const u8* tip_row = tip->row(ty);
            u8* dst_row = target.row(dy);
            for (i32 tx = 0; tx < diameter; ++tx) {
                i32 dxx = cx - half_w + tx;
                if (dxx < 0 || dxx >= target.width()) continue;
                f32 sr, sg, sb, sa;
                unpack_pixel(tip_row + tx * tip_bpp, tip->format(), sr, sg, sb, sa);
                if (sa < 1e-6f) continue;
                f32 dr, dg, db, da;
                unpack_pixel(dst_row + dxx * tgt_bpp, target.format(), dr, dg, db, da);
                da *= (1.0f - sa);
                pack_pixel(dr, dg, db, da, target.format(), dst_row + dxx * tgt_bpp);
            }
        }
    };

    return walk_stroke_samples(
        points,
        stroke_spacing_px(eraser),
        [&](algo::Vec2 sample, f32) -> Result<void> {
            erase_at(sample);
            return {};
        });
}

} // namespace hola::img
