#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include <memory>

namespace hola::ai {

enum class SuperResMethod {
    Bicubic,            // enhanced bicubic (baseline)
    EdgeDirected,       // edge-directed interpolation (NEDI-like)
    DetailPreserving,   // detail-preserving upscale (sharpening + edge enhancement)
};

struct SuperResParams {
    i32 scale_factor = 2;       // 2x, 3x, or 4x
    SuperResMethod method = SuperResMethod::DetailPreserving;
    f32 sharpness = 0.5f;       // 0 = soft, 1 = maximum sharpness
    f32 denoise = 0.1f;         // denoise before upscale
    bool preserve_edges = true;
};

// Upscale an image using enhanced algorithms
Result<std::shared_ptr<img::Image>> super_resolve(
    const img::Image& input,
    const SuperResParams& params = {},
    CancelTokenPtr cancel = nullptr);

// Quick 2x upscale with edge enhancement
Result<std::shared_ptr<img::Image>> upscale_2x(const img::Image& input);

// Quick 4x upscale (two passes of 2x)
Result<std::shared_ptr<img::Image>> upscale_4x(const img::Image& input);

} // namespace hola::ai
