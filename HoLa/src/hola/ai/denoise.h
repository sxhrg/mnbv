#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include <memory>
#include <vector>

namespace hola::ai {

enum class DenoiseMethod {
    Bilateral,      // edge-preserving bilateral filter
    NonLocalMeans,  // NLM denoising
    Wavelet,        // wavelet-based denoising
    Temporal,       // temporal denoising (multi-frame)
};

struct DenoiseParams {
    DenoiseMethod method = DenoiseMethod::NonLocalMeans;
    f32 strength = 10.0f;       // denoising strength (higher = more smoothing)
    f32 detail_preservation = 0.5f; // 0 = max smooth, 1 = preserve all detail
    i32 search_window = 21;     // NLM search window
    i32 patch_size = 7;         // NLM patch size
    bool denoise_chroma_only = false; // only denoise color, preserve luminance detail
};

// Single-frame denoising
Result<std::shared_ptr<img::Image>> denoise(
    const img::Image& input,
    const DenoiseParams& params = {},
    CancelTokenPtr cancel = nullptr);

// Temporal denoising (uses multiple frames)
Result<std::shared_ptr<img::Image>> denoise_temporal(
    const std::vector<std::shared_ptr<img::Image>>& frames,
    i32 target_frame_index,
    f32 strength = 10.0f,
    CancelTokenPtr cancel = nullptr);

// Estimate noise level of an image (returns sigma)
f32 estimate_noise(const img::Image& image);

} // namespace hola::ai
