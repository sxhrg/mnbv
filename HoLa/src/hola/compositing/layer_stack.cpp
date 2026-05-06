// hola/compositing/layer_stack.cpp - Production layer compositing implementation
#include "hola/compositing/layer_stack.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace hola {

// ============================================================
// LayerStack
// ============================================================

LayerStack::LayerStack(i32 width, i32 height)
    : width_(width), height_(height) {}

void LayerStack::add_layer(CompLayerDesc layer) {
    layers_.push_back(std::move(layer));
    on_changed.emit();
}

void LayerStack::insert_layer(i32 index, CompLayerDesc layer) {
    if (index < 0) index = 0;
    if (index > static_cast<i32>(layers_.size()))
        index = static_cast<i32>(layers_.size());
    layers_.insert(layers_.begin() + index, std::move(layer));
    on_changed.emit();
}

void LayerStack::remove_layer(i32 index) {
    if (index < 0 || index >= static_cast<i32>(layers_.size())) return;
    layers_.erase(layers_.begin() + index);
    on_changed.emit();
}

void LayerStack::move_layer(i32 from, i32 to) {
    const i32 n = static_cast<i32>(layers_.size());
    if (from < 0 || from >= n || to < 0 || to >= n || from == to) return;
    auto tmp = std::move(layers_[from]);
    layers_.erase(layers_.begin() + from);
    layers_.insert(layers_.begin() + to, std::move(tmp));
    on_changed.emit();
}

CompLayerDesc& LayerStack::layer(i32 index) {
    return layers_[index];
}

const CompLayerDesc& LayerStack::layer(i32 index) const {
    return layers_[index];
}

i32 LayerStack::layer_count() const {
    return static_cast<i32>(layers_.size());
}

CompLayerDesc* LayerStack::find_layer(const StableId& id) {
    for (auto& l : layers_)
        if (l.id == id) return &l;
    return nullptr;
}

i32 LayerStack::find_layer_index(const StableId& id) const {
    for (i32 i = 0; i < static_cast<i32>(layers_.size()); ++i)
        if (layers_[i].id == id) return i;
    return -1;
}

// ------------------------------------------------------------
// Blend mode mapping: img::BlendMode -> rhi::CompositeLayer blend_mode int
// ------------------------------------------------------------
namespace {

i32 blend_mode_to_rhi(img::BlendMode mode) {
    switch (mode) {
        case img::BlendMode::Normal:   return 0;
        case img::BlendMode::Multiply: return 1;
        case img::BlendMode::Screen:   return 2;
        case img::BlendMode::Overlay:  return 3;
        case img::BlendMode::Add:      return 4;
        case img::BlendMode::Subtract: return 5;
        default: return 0;
    }
}

// Rasterize a geo::Path into a single-channel f32 mask image (RGBA32F, alpha only used)
std::shared_ptr<img::Image> rasterize_path_mask(const geo::Path& path, i32 width, i32 height) {
    auto result = img::Image::create(width, height, PixelFormat::RGBA32F);
    if (!result.ok()) return nullptr;
    auto img = result.value();
    img->fill(0, 0, 0, 0);

    // Flatten path to line segments
    geo::Path flat = path.flatten(0.5f);
    const auto& pts = flat.points();
    const auto& cmds = flat.commands();

    if (pts.empty()) return img;

    // Scanline fill using winding number rule on the flattened polygon
    // Collect line segments from the flattened path
    struct Seg { f32 x0, y0, x1, y1; };
    std::vector<Seg> segs;
    algo::Vec2 cursor{0, 0};
    algo::Vec2 subpath_start{0, 0};
    i32 pt_idx = 0;

    for (i32 ci = 0; ci < static_cast<i32>(cmds.size()); ++ci) {
        switch (cmds[ci]) {
            case geo::PathCmd::MoveTo:
                cursor = pts[pt_idx++];
                subpath_start = cursor;
                break;
            case geo::PathCmd::LineTo: {
                auto next = pts[pt_idx++];
                segs.push_back({cursor.x, cursor.y, next.x, next.y});
                cursor = next;
                break;
            }
            case geo::PathCmd::QuadTo: {
                // After flatten, quads become lines, but handle gracefully
                pt_idx += 2; // skip control + end
                break;
            }
            case geo::PathCmd::CubicTo: {
                pt_idx += 3;
                break;
            }
            case geo::PathCmd::Close:
                if (cursor.x != subpath_start.x || cursor.y != subpath_start.y)
                    segs.push_back({cursor.x, cursor.y, subpath_start.x, subpath_start.y});
                cursor = subpath_start;
                break;
        }
    }

    // Scanline winding-number fill
    f32* data = reinterpret_cast<f32*>(img->data());
    for (i32 py = 0; py < height; ++py) {
        f32 fy = static_cast<f32>(py) + 0.5f;
        for (i32 px = 0; px < width; ++px) {
            f32 fx = static_cast<f32>(px) + 0.5f;
            i32 winding = 0;
            for (const auto& s : segs) {
                f32 y0 = s.y0, y1 = s.y1;
                f32 x0 = s.x0, x1 = s.x1;
                if (y0 <= fy) {
                    if (y1 > fy) {
                        f32 cross = (x1 - x0) * (fy - y0) - (fx - x0) * (y1 - y0);
                        if (cross > 0) ++winding;
                    }
                } else {
                    if (y1 <= fy) {
                        f32 cross = (x1 - x0) * (fy - y0) - (fx - x0) * (y1 - y0);
                        if (cross < 0) --winding;
                    }
                }
            }
            i64 idx = (static_cast<i64>(py) * width + px) * 4;
            f32 val = (winding != 0) ? 1.0f : 0.0f;
            data[idx + 0] = 0;
            data[idx + 1] = 0;
            data[idx + 2] = 0;
            data[idx + 3] = val;
        }
    }

    return img;
}

// Simple box-blur on a single-channel buffer (operates on alpha of RGBA32F)
void blur_alpha_channel(f32* data, i32 width, i32 height, f32 radius) {
    if (radius < 0.5f) return;
    i32 r = std::max(1, static_cast<i32>(std::ceil(radius)));
    f32 sigma = radius * 0.5f;
    if (sigma < 0.1f) sigma = 0.1f;

    std::vector<f32> alpha(width * height);
    std::vector<f32> temp(width * height);

    // Extract alpha
    for (i32 i = 0; i < width * height; ++i)
        alpha[i] = data[i * 4 + 3];

    // Horizontal gaussian pass
    for (i32 py = 0; py < height; ++py) {
        for (i32 px = 0; px < width; ++px) {
            f32 sum = 0, wt = 0;
            for (i32 k = -r; k <= r; ++k) {
                i32 sx = std::clamp(px + k, 0, width - 1);
                f32 g = std::exp(-static_cast<f32>(k * k) / (2.0f * sigma * sigma));
                sum += alpha[py * width + sx] * g;
                wt += g;
            }
            temp[py * width + px] = sum / wt;
        }
    }

    // Vertical gaussian pass
    for (i32 py = 0; py < height; ++py) {
        for (i32 px = 0; px < width; ++px) {
            f32 sum = 0, wt = 0;
            for (i32 k = -r; k <= r; ++k) {
                i32 sy = std::clamp(py + k, 0, height - 1);
                f32 g = std::exp(-static_cast<f32>(k * k) / (2.0f * sigma * sigma));
                sum += temp[sy * width + px] * g;
                wt += g;
            }
            alpha[py * width + px] = sum / wt;
        }
    }

    // Write back
    for (i32 i = 0; i < width * height; ++i)
        data[i * 4 + 3] = alpha[i];
}

} // anonymous namespace

// ------------------------------------------------------------
// apply_mask
// ------------------------------------------------------------

std::shared_ptr<img::Image> LayerStack::apply_mask(
    const img::Image& content, const LayerMask& mask) const
{
    if (mask.type == LayerMask::Type::None) return content.clone();

    auto out = content.clone();
    if (!out) return nullptr;

    const i32 w = out->width();
    const i32 h = out->height();

    // Build mask alpha buffer
    std::shared_ptr<img::Image> mask_img;

    if (mask.type == LayerMask::Type::Image && mask.mask_image) {
        mask_img = mask.mask_image;
    } else if (mask.type == LayerMask::Type::Path) {
        mask_img = rasterize_path_mask(mask.mask_path, w, h);
    }

    if (!mask_img) return out;

    // Apply feather (blur) on the mask
    if (mask.feather > 0 && mask_img->format() == PixelFormat::RGBA32F) {
        mask_img = mask_img->clone();
        blur_alpha_channel(reinterpret_cast<f32*>(mask_img->data()), w, h, mask.feather);
    }

    // Multiply content alpha by mask alpha (handle both RGBA32F and RGBA8)
    if (out->format() == PixelFormat::RGBA32F && mask_img->format() == PixelFormat::RGBA32F) {
        f32* out_data = reinterpret_cast<f32*>(out->data());
        const f32* mask_data = reinterpret_cast<const f32*>(mask_img->data());
        for (i64 i = 0; i < static_cast<i64>(w) * h; ++i) {
            f32 ma = mask_data[i * 4 + 3];
            if (mask.inverted) ma = 1.0f - ma;
            out_data[i * 4 + 3] *= ma;
        }
    } else if (out->format() == PixelFormat::RGBA8 && mask_img->format() == PixelFormat::RGBA8) {
        u8* out_data = out->data();
        const u8* mask_data = mask_img->data();
        for (i64 i = 0; i < static_cast<i64>(w) * h; ++i) {
            f32 ma = mask_data[i * 4 + 3] / 255.0f;
            if (mask.inverted) ma = 1.0f - ma;
            out_data[i * 4 + 3] = static_cast<u8>(out_data[i * 4 + 3] * ma);
        }
    } else if (out->format() == PixelFormat::RGBA32F && mask_img->format() == PixelFormat::RGBA8) {
        f32* out_data = reinterpret_cast<f32*>(out->data());
        const u8* mask_data = mask_img->data();
        for (i64 i = 0; i < static_cast<i64>(w) * h; ++i) {
            f32 ma = mask_data[i * 4 + 3] / 255.0f;
            if (mask.inverted) ma = 1.0f - ma;
            out_data[i * 4 + 3] *= ma;
        }
    }

    return out;
}

// ------------------------------------------------------------
// apply_track_matte
// ------------------------------------------------------------

std::shared_ptr<img::Image> LayerStack::apply_track_matte(
    const img::Image& content, const img::Image& matte,
    CompLayerDesc::TrackMatte mode) const
{
    if (mode == CompLayerDesc::TrackMatte::None) return content.clone();

    auto out = content.clone();
    if (!out) return nullptr;

    const i32 w = out->width();
    const i32 h = out->height();

    if (out->format() == PixelFormat::RGBA32F && matte.format() == PixelFormat::RGBA32F) {
        f32* out_data = reinterpret_cast<f32*>(out->data());
        const f32* matte_data = reinterpret_cast<const f32*>(matte.data());

        for (i64 i = 0; i < static_cast<i64>(w) * h; ++i) {
            f32 matte_val = 0;
            switch (mode) {
                case CompLayerDesc::TrackMatte::Alpha:
                    matte_val = matte_data[i * 4 + 3];
                    break;
                case CompLayerDesc::TrackMatte::AlphaInverted:
                    matte_val = 1.0f - matte_data[i * 4 + 3];
                    break;
                case CompLayerDesc::TrackMatte::Luma:
                    matte_val = 0.299f * matte_data[i * 4 + 0]
                              + 0.587f * matte_data[i * 4 + 1]
                              + 0.114f * matte_data[i * 4 + 2];
                    break;
                case CompLayerDesc::TrackMatte::LumaInverted:
                    matte_val = 1.0f - (0.299f * matte_data[i * 4 + 0]
                                      + 0.587f * matte_data[i * 4 + 1]
                                      + 0.114f * matte_data[i * 4 + 2]);
                    break;
                default:
                    matte_val = 1.0f;
                    break;
            }
            out_data[i * 4 + 3] *= std::max(0.0f, std::min(1.0f, matte_val));
        }
    } else if (out->format() == PixelFormat::RGBA8 && matte.format() == PixelFormat::RGBA8) {
        u8* out_data = out->data();
        const u8* matte_data = matte.data();

        for (i64 i = 0; i < static_cast<i64>(w) * h; ++i) {
            f32 matte_val = 0;
            switch (mode) {
                case CompLayerDesc::TrackMatte::Alpha:
                    matte_val = matte_data[i * 4 + 3] / 255.0f;
                    break;
                case CompLayerDesc::TrackMatte::AlphaInverted:
                    matte_val = 1.0f - matte_data[i * 4 + 3] / 255.0f;
                    break;
                case CompLayerDesc::TrackMatte::Luma:
                    matte_val = (0.299f * matte_data[i * 4 + 0]
                               + 0.587f * matte_data[i * 4 + 1]
                               + 0.114f * matte_data[i * 4 + 2]) / 255.0f;
                    break;
                case CompLayerDesc::TrackMatte::LumaInverted:
                    matte_val = 1.0f - (0.299f * matte_data[i * 4 + 0]
                                      + 0.587f * matte_data[i * 4 + 1]
                                      + 0.114f * matte_data[i * 4 + 2]) / 255.0f;
                    break;
                default:
                    matte_val = 1.0f;
                    break;
            }
            matte_val = std::max(0.0f, std::min(1.0f, matte_val));
            out_data[i * 4 + 3] = static_cast<u8>(out_data[i * 4 + 3] * matte_val);
        }
    }

    return out;
}

// ------------------------------------------------------------
// composite (no background)
// ------------------------------------------------------------

Result<std::shared_ptr<img::Image>> LayerStack::composite() const {
    return composite(0, 0, 0, 0);
}

// ------------------------------------------------------------
// composite (with background)
// ------------------------------------------------------------

Result<std::shared_ptr<img::Image>> LayerStack::composite(
    f32 bg_r, f32 bg_g, f32 bg_b, f32 bg_a) const
{
    rhi::Compositor comp(width_, height_);
    comp.set_background(bg_r, bg_g, bg_b, bg_a);

    // Check for solo mode
    bool has_solo = false;
    for (const auto& l : layers_)
        if (l.solo) { has_solo = true; break; }

    // Process layers bottom-to-top (index 0 = bottom)
    for (i32 i = 0; i < static_cast<i32>(layers_.size()); ++i) {
        const auto& l = layers_[i];

        // Visibility check
        if (!l.visible) continue;
        if (has_solo && !l.solo) continue;
        if (!l.content) continue;

        // Start with the layer content
        std::shared_ptr<img::Image> processed = l.content;

        // Apply mask
        if (l.mask.type != LayerMask::Type::None) {
            processed = apply_mask(*processed, l.mask);
            if (!processed) continue;
        }

        // Apply track matte
        if (l.track_matte != CompLayerDesc::TrackMatte::None &&
            l.matte_layer_index >= 0 &&
            l.matte_layer_index < static_cast<i32>(layers_.size()))
        {
            const auto& matte_layer = layers_[l.matte_layer_index];
            if (matte_layer.content) {
                processed = apply_track_matte(*processed, *matte_layer.content, l.track_matte);
                if (!processed) continue;
            }
        }

        // Build rhi::CompositeLayer
        rhi::CompositeLayer cl;
        cl.image = processed;
        cl.opacity = l.opacity;
        cl.blend_mode = blend_mode_to_rhi(l.blend_mode);
        cl.visible = true;
        cl.translate_x = l.position_x;
        cl.translate_y = l.position_y;
        cl.scale_x = l.scale_x;
        cl.scale_y = l.scale_y;
        cl.rotation_deg = l.rotation_deg;
        cl.anchor_x = l.anchor_x;
        cl.anchor_y = l.anchor_y;

        comp.add_layer(std::move(cl));
    }

    return comp.composite();
}

} // namespace hola
