#include "hola/rhi/compositor.h"
#include "hola/img/blend.h"
#include "hola/img/convert.h"
#include "hola/img/resize.h"
#include "hola/algo/math_utils.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace hola::rhi {

Compositor::Compositor(i32 width, i32 height, ResourcePool* pool)
    : width_(width), height_(height), pool_(pool) {}

void Compositor::set_background(f32 r, f32 g, f32 b, f32 a) {
    bg_r_ = r; bg_g_ = g; bg_b_ = b; bg_a_ = a;
}

void Compositor::add_layer(CompositeLayer layer) {
    layers_.push_back(std::move(layer));
}

void Compositor::clear_layers() {
    layers_.clear();
}

i32 Compositor::layer_count() const {
    return static_cast<i32>(layers_.size());
}

Result<std::shared_ptr<img::Image>> Compositor::composite(CancelTokenPtr cancel) {
    // Create canvas
    std::shared_ptr<img::Image> canvas;
    if (pool_) {
        canvas = pool_->acquire(width_, height_, PixelFormat::RGBA8);
    } else {
        auto r = img::Image::create(width_, height_, PixelFormat::RGBA8);
        if (!r.ok()) return r.error();
        canvas = r.value();
    }
    if (!canvas) {
        return Status::internal("Failed to create compositor canvas", "rhi");
    }

    // Fill background
    canvas->fill(bg_r_, bg_g_, bg_b_, bg_a_);

    // Composite layers bottom to top
    for (const auto& layer : layers_) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Compositing cancelled", "rhi");
        }
        if (!layer.visible || !layer.image) continue;
        HOLA_TRY(composite_layer(*canvas, layer));
    }

    return canvas;
}

Result<void> Compositor::composite_layer(img::Image& canvas, const CompositeLayer& layer) {
    const auto& src = *layer.image;
    i32 src_w = src.width();
    i32 src_h = src.height();

    // Compute the 3x3 affine transform for this layer
    // Steps: translate anchor to origin, scale, rotate, translate to position
    f32 ax = layer.anchor_x * src_w;
    f32 ay = layer.anchor_y * src_h;

    // Build forward transform: source pixel -> canvas pixel
    // T_pos * R * S * T_anchor_inv
    f32 cos_a = std::cos(algo::deg_to_rad_f(layer.rotation_deg));
    f32 sin_a = std::sin(algo::deg_to_rad_f(layer.rotation_deg));

    // Combined forward matrix elements (row-major 2x3 affine)
    // First: translate by -anchor, then scale, then rotate, then translate by position
    f32 sx = layer.scale_x;
    f32 sy = layer.scale_y;

    // After centering at anchor: (x - ax, y - ay)
    // After scale: (sx*(x-ax), sy*(y-ay))
    // After rotate: (cos*sx*(x-ax) - sin*sy*(y-ay), sin*sx*(x-ax) + cos*sy*(y-ay))
    // After translate: + (tx + ax, ty + ay) to place back
    f32 tx = layer.translate_x;
    f32 ty = layer.translate_y;

    // Forward: canvas_pos = M * src_pos
    // m00 = cos*sx, m01 = -sin*sy, m02 = -cos*sx*ax + sin*sy*ay + ax + tx
    // m10 = sin*sx, m11 =  cos*sy, m12 = -sin*sx*ax - cos*sy*ay + ay + ty
    f32 m00 = cos_a * sx;
    f32 m01 = -sin_a * sy;
    f32 m02 = -cos_a * sx * ax + sin_a * sy * ay + ax + tx;
    f32 m10 = sin_a * sx;
    f32 m11 = cos_a * sy;
    f32 m12 = -sin_a * sx * ax - cos_a * sy * ay + ay + ty;

    // We need the inverse transform: src_pos = M_inv * canvas_pos
    // For a 2x3 affine [a b c; d e f], inverse is:
    // det = a*e - b*d
    f32 det = m00 * m11 - m01 * m10;
    if (std::fabs(det) < 1e-12f) {
        return {}; // degenerate transform, skip
    }
    f32 inv_det = 1.0f / det;
    f32 i00 =  m11 * inv_det;
    f32 i01 = -m01 * inv_det;
    f32 i02 = (m01 * m12 - m02 * m11) * inv_det;
    f32 i10 = -m10 * inv_det;
    f32 i11 =  m00 * inv_det;
    f32 i12 = (m02 * m10 - m00 * m12) * inv_det;

    // Determine bounding box on canvas of the transformed source
    // Transform the 4 corners of the source
    auto xform_fwd = [&](f32 x, f32 y, f32& ox, f32& oy) {
        ox = m00 * x + m01 * y + m02;
        oy = m10 * x + m11 * y + m12;
    };

    f32 cx[4], cy[4];
    xform_fwd(0, 0, cx[0], cy[0]);
    xform_fwd(static_cast<f32>(src_w), 0, cx[1], cy[1]);
    xform_fwd(0, static_cast<f32>(src_h), cx[2], cy[2]);
    xform_fwd(static_cast<f32>(src_w), static_cast<f32>(src_h), cx[3], cy[3]);

    f32 min_x = *std::min_element(cx, cx + 4);
    f32 max_x = *std::max_element(cx, cx + 4);
    f32 min_y = *std::min_element(cy, cy + 4);
    f32 max_y = *std::max_element(cy, cy + 4);

    i32 x0 = std::max(0, static_cast<i32>(std::floor(min_x)));
    i32 y0 = std::max(0, static_cast<i32>(std::floor(min_y)));
    i32 x1 = std::min(width_, static_cast<i32>(std::ceil(max_x)));
    i32 y1 = std::min(height_, static_cast<i32>(std::ceil(max_y)));

    if (x0 >= x1 || y0 >= y1) return {}; // off-screen

    // Prepare source pixel access
    const auto& src_info = src.format_info();
    i32 src_bpp = src_info.bytes_per_pixel;
    const auto& canvas_info = canvas.format_info();
    i32 canvas_bpp = canvas_info.bytes_per_pixel;

    auto blend_mode = static_cast<img::BlendMode>(layer.blend_mode);

    // Per-pixel compositing with inverse transform sampling
    for (i32 dy = y0; dy < y1; ++dy) {
        u8* canvas_row = canvas.row(dy);
        for (i32 dx = x0; dx < x1; ++dx) {
            // Inverse transform to find source coordinate
            f32 fdx = static_cast<f32>(dx) + 0.5f;
            f32 fdy = static_cast<f32>(dy) + 0.5f;
            f32 src_x = i00 * fdx + i01 * fdy + i02;
            f32 src_y = i10 * fdx + i11 * fdy + i12;

            // Check bounds
            if (src_x < 0 || src_x >= src_w || src_y < 0 || src_y >= src_h) continue;

            // Apply crop if present
            if (layer.has_crop) {
                if (src_x < layer.crop_left || src_x >= src_w - layer.crop_right ||
                    src_y < layer.crop_top || src_y >= src_h - layer.crop_bottom) {
                    continue;
                }
            }

            // Nearest-neighbor sample from source
            i32 ix = algo::clamp(static_cast<i32>(src_x), 0, src_w - 1);
            i32 iy = algo::clamp(static_cast<i32>(src_y), 0, src_h - 1);

            f32 sr, sg, sb, sa;
            img::unpack_pixel(src.row(iy) + ix * src_bpp, src.format(), sr, sg, sb, sa);

            // Read canvas pixel
            f32 dr, dg, db, da;
            img::unpack_pixel(canvas_row + dx * canvas_bpp, canvas.format(), dr, dg, db, da);

            // Blend
            auto blend_ch = [](f32 d, f32 s, img::BlendMode mode) -> f32 {
                switch (mode) {
                case img::BlendMode::Normal:   return s;
                case img::BlendMode::Multiply: return d * s;
                case img::BlendMode::Screen:   return 1.0f - (1.0f - d) * (1.0f - s);
                case img::BlendMode::Overlay:
                    return d < 0.5f ? 2.0f * d * s : 1.0f - 2.0f * (1.0f - d) * (1.0f - s);
                case img::BlendMode::Add:      return std::min(d + s, 1.0f);
                case img::BlendMode::Subtract: return std::max(d - s, 0.0f);
                }
                return s;
            };

            f32 br = blend_ch(dr, sr, blend_mode);
            f32 bg = blend_ch(dg, sg, blend_mode);
            f32 bb = blend_ch(db, sb, blend_mode);

            f32 factor = sa * layer.opacity;
            f32 or_ = dr + (br - dr) * factor;
            f32 og = dg + (bg - dg) * factor;
            f32 ob = db + (bb - db) * factor;
            f32 oa = da + (1.0f - da) * factor;

            img::pack_pixel(or_, og, ob, oa, canvas.format(), canvas_row + dx * canvas_bpp);
        }
    }

    return {};
}

} // namespace hola::rhi
