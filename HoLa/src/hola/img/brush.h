#pragma once
#include "hola/img/image.h"
#include "hola/algo/vec.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <memory>

namespace hola::img {

struct BrushParams {
    f32 size = 10.0f;           // diameter in pixels
    f32 hardness = 0.8f;        // 0 = soft, 1 = hard edge
    f32 opacity = 1.0f;
    f32 flow = 1.0f;            // paint flow rate
    f32 spacing = 0.25f;        // spacing as fraction of size
    f32 r = 1, g = 1, b = 1, a = 1; // brush color
    bool pressure_size = true;  // pen pressure affects size
    bool pressure_opacity = false;
};

// Generate a circular brush tip image
std::shared_ptr<Image> generate_brush_tip(const BrushParams& params);

// A brush stroke (sequence of points with pressure)
struct StrokePoint {
    algo::Vec2 position;
    f32 pressure = 1.0f;        // 0-1 pen pressure
    f32 tilt_x = 0, tilt_y = 0;
};

// Paint a stroke onto an image
Result<void> paint_stroke(
    Image& target,
    const std::vector<StrokePoint>& points,
    const BrushParams& params);

// Paint a single dab at a position
Result<void> paint_dab(
    Image& target,
    algo::Vec2 position,
    const BrushParams& params,
    f32 pressure = 1.0f);

// Erase stroke (paint with alpha = 0)
Result<void> erase_stroke(
    Image& target,
    const std::vector<StrokePoint>& points,
    f32 size, f32 hardness = 0.8f);

} // namespace hola::img
