#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include <vector>
#include <memory>

namespace hola::cv {

// Simple threshold segmentation
Result<std::shared_ptr<img::Image>> threshold(
    const img::Image& grayscale, f32 thresh, bool invert = false);

// Otsu's automatic threshold
Result<f32> otsu_threshold(const img::Image& grayscale);

// Connected components labeling
struct ConnectedComponent {
    i32 label = 0;
    i32 pixel_count = 0;
    f32 center_x = 0, center_y = 0;
    i32 bbox_x = 0, bbox_y = 0, bbox_w = 0, bbox_h = 0;
};

Result<std::vector<ConnectedComponent>> find_connected_components(
    const img::Image& binary_mask, i32 min_size = 1);

// Edge detection (Canny-like simplified)
Result<std::shared_ptr<img::Image>> detect_edges(
    const img::Image& grayscale, f32 low_threshold = 0.1f, f32 high_threshold = 0.3f);

} // namespace hola::cv
