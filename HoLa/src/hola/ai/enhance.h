#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include <memory>

namespace hola::ai {

// Auto-adjust levels (stretch histogram to full range)
Result<std::shared_ptr<img::Image>> auto_levels(const img::Image& input, f32 clip_percent = 0.5f);

// Auto white balance (gray world assumption)
Result<std::shared_ptr<img::Image>> auto_white_balance(const img::Image& input);

// Local contrast enhancement (CLAHE - Contrast Limited Adaptive Histogram Equalization)
Result<std::shared_ptr<img::Image>> clahe(const img::Image& input, i32 tile_size = 8, f32 clip_limit = 2.0f);

// Super-resolution (bicubic upscale with sharpening)
Result<std::shared_ptr<img::Image>> upscale(const img::Image& input, i32 scale_factor = 2);

// Automatic crop (detect and remove borders)
struct CropRect { i32 x, y, w, h; };
Result<CropRect> detect_borders(const img::Image& input, f32 threshold = 0.05f);

// Deshake a single frame (simple translation correction)
Result<std::shared_ptr<img::Image>> deshake(
    const img::Image& reference,
    const img::Image& current,
    f32 smoothing = 0.8f);

} // namespace hola::ai
