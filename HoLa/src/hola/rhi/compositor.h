#pragma once
#include "hola/img/image.h"
#include "hola/rhi/resource_pool.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include "hola/algo/matrix.h"
#include <vector>
#include <memory>

namespace hola::rhi {

// A layer in the compositor
struct CompositeLayer {
    std::shared_ptr<img::Image> image;
    f32 opacity = 1.0f;
    i32 blend_mode = 0;        // 0=Normal, 1=Multiply, 2=Screen, etc.
    bool visible = true;

    // Transform
    f32 translate_x = 0, translate_y = 0;
    f32 scale_x = 1.0f, scale_y = 1.0f;
    f32 rotation_deg = 0;
    f32 anchor_x = 0.5f, anchor_y = 0.5f; // normalized anchor point

    // Crop/mask
    bool has_crop = false;
    f32 crop_left = 0, crop_top = 0, crop_right = 0, crop_bottom = 0;
};

// Composites multiple layers into a single output
class Compositor {
public:
    explicit Compositor(i32 width, i32 height, ResourcePool* pool = nullptr);

    // Set background color
    void set_background(f32 r, f32 g, f32 b, f32 a = 1.0f);

    // Add a layer (bottom to top order)
    void add_layer(CompositeLayer layer);

    // Execute compositing
    Result<std::shared_ptr<img::Image>> composite(CancelTokenPtr cancel = nullptr);

    // Clear layers
    void clear_layers();

    i32 layer_count() const;
    i32 width() const { return width_; }
    i32 height() const { return height_; }

private:
    i32 width_, height_;
    f32 bg_r_ = 0, bg_g_ = 0, bg_b_ = 0, bg_a_ = 1;
    std::vector<CompositeLayer> layers_;
    ResourcePool* pool_;

    // Apply transform to layer and composite onto canvas
    Result<void> composite_layer(img::Image& canvas, const CompositeLayer& layer);
};

} // namespace hola::rhi
