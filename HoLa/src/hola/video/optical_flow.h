#pragma once
#include "hola/img/image.h"
#include "hola/algo/vec.h"
#include "hola/core/status.h"
#include <memory>

namespace hola::video {

// Dense optical flow field (one Vec2 per pixel)
class FlowField {
public:
    static std::shared_ptr<FlowField> create(i32 width, i32 height);

    i32 width() const { return width_; }
    i32 height() const { return height_; }

    algo::Vec2 at(i32 x, i32 y) const;
    void set(i32 x, i32 y, algo::Vec2 flow);

    // Bilinear sample at fractional position
    algo::Vec2 sample(f32 x, f32 y) const;

    // Get magnitude image (for visualization)
    std::shared_ptr<img::Image> to_magnitude_image() const;

    // Get color-coded visualization (HSV: hue=direction, value=magnitude)
    std::shared_ptr<img::Image> to_color_image() const;

    // Scale flow vectors (for pyramid upsampling)
    std::shared_ptr<FlowField> scale(i32 new_width, i32 new_height) const;

    f32* data() { return data_.data(); }
    const f32* data() const { return data_.data(); }

private:
    FlowField() = default;
    std::vector<f32> data_; // interleaved [dx, dy, dx, dy, ...]
    i32 width_ = 0;
    i32 height_ = 0;
};

struct OpticalFlowParams {
    i32 pyramid_levels = 4;
    i32 window_size = 15;
    i32 iterations = 5;
    f32 epsilon = 0.01f;
    f32 smoothness = 0.1f;  // regularization weight
};

// Compute dense optical flow between two frames (Lucas-Kanade pyramidal)
Result<std::shared_ptr<FlowField>> compute_optical_flow(
    const img::Image& prev,
    const img::Image& next,
    const OpticalFlowParams& params = {});

// Warp an image using a flow field
Result<std::shared_ptr<img::Image>> warp_with_flow(
    const img::Image& src,
    const FlowField& flow);

} // namespace hola::video
