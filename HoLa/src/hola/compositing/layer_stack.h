// hola/compositing/layer_stack.h - Production layer compositing
// Full layer stack with masks, track mattes, transforms, and blend modes.
// Bridges img::Image / img::BlendMode / rhi::Compositor / geo::Path.
#pragma once

#include "hola/img/image.h"
#include "hola/img/blend.h"
#include "hola/rhi/compositor.h"
#include "hola/geo/path.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/stable_id.h"
#include "hola/core/signal.h"
#include <vector>
#include <memory>
#include <string>

namespace hola {

// Mask for a layer
struct LayerMask {
    enum class Type { None, Image, Path } type = Type::None;
    std::shared_ptr<img::Image> mask_image;
    geo::Path mask_path;
    bool inverted = false;
    f32 feather = 0;
};

// A compositing layer with full transform and effects
struct CompLayerDesc {
    StableId id;
    std::string name;
    std::shared_ptr<img::Image> content;

    // Visibility
    bool visible = true;
    bool solo = false;
    f32 opacity = 1.0f;
    img::BlendMode blend_mode = img::BlendMode::Normal;

    // Transform
    f32 position_x = 0, position_y = 0;
    f32 anchor_x = 0.5f, anchor_y = 0.5f;
    f32 scale_x = 1.0f, scale_y = 1.0f;
    f32 rotation_deg = 0;

    // Mask
    LayerMask mask;

    // Motion blur
    bool motion_blur = false;
    f32 shutter_angle = 180.0f;

    // Track matte
    enum class TrackMatte { None, Alpha, Luma, AlphaInverted, LumaInverted } track_matte = TrackMatte::None;
    i32 matte_layer_index = -1;
};

class LayerStack {
public:
    LayerStack(i32 width, i32 height);

    // Layer management
    void add_layer(CompLayerDesc layer);
    void insert_layer(i32 index, CompLayerDesc layer);
    void remove_layer(i32 index);
    void move_layer(i32 from, i32 to);
    CompLayerDesc& layer(i32 index);
    const CompLayerDesc& layer(i32 index) const;
    i32 layer_count() const;

    // Find layer by ID
    CompLayerDesc* find_layer(const StableId& id);
    i32 find_layer_index(const StableId& id) const;

    // Composite all layers
    Result<std::shared_ptr<img::Image>> composite() const;

    // Composite with background color
    Result<std::shared_ptr<img::Image>> composite(f32 bg_r, f32 bg_g, f32 bg_b, f32 bg_a = 1.0f) const;

    // Resolution
    i32 width() const { return width_; }
    i32 height() const { return height_; }

    // Signals
    Signal<> on_changed;

private:
    i32 width_, height_;
    std::vector<CompLayerDesc> layers_;

    std::shared_ptr<img::Image> apply_mask(
        const img::Image& content, const LayerMask& mask) const;
    std::shared_ptr<img::Image> apply_track_matte(
        const img::Image& content, const img::Image& matte, CompLayerDesc::TrackMatte mode) const;
};

} // namespace hola
