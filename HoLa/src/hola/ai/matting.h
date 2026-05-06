#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include <memory>

namespace hola::ai {

struct ChromaKeyParams {
    f32 key_hue = 120.0f;      // green = 120, blue = 240
    f32 hue_range = 40.0f;     // range of hues to key
    f32 saturation_min = 0.2f; // minimum saturation to key
    f32 softness = 0.1f;       // edge softness (0 = hard, 1 = very soft)
    bool spill_suppress = true;
    f32 spill_amount = 0.5f;
};

// Chroma key (green/blue screen removal)
Result<std::shared_ptr<img::Image>> chroma_key(
    const img::Image& input,
    const ChromaKeyParams& params = {});

// Luminance key
Result<std::shared_ptr<img::Image>> luma_key(
    const img::Image& input,
    f32 threshold = 0.5f,
    f32 softness = 0.1f,
    bool invert = false);

// Difference key (compare with clean plate)
Result<std::shared_ptr<img::Image>> difference_key(
    const img::Image& input,
    const img::Image& clean_plate,
    f32 threshold = 0.1f,
    f32 softness = 0.05f);

// Color-based selection (select pixels similar to a sample color)
Result<std::shared_ptr<img::Image>> color_select(
    const img::Image& input,
    f32 sample_r, f32 sample_g, f32 sample_b,
    f32 tolerance = 0.2f,
    f32 softness = 0.1f);

// Refine matte edges (erode/dilate/blur the alpha channel)
Result<std::shared_ptr<img::Image>> refine_matte(
    const img::Image& input,
    i32 erode = 0,      // pixels to erode (negative = dilate)
    f32 blur = 0.0f,    // blur radius for alpha
    f32 contrast = 1.0f // alpha contrast
);

} // namespace hola::ai
