#pragma once
#include "hola/img/image.h"
#include "hola/algo/vec.h"
#include "hola/core/status.h"
#include <vector>
#include <memory>

namespace hola::cv {

struct Feature {
    algo::Vec2 position;
    f32 response = 0;       // corner/feature strength
    f32 scale = 1.0f;
    f32 orientation = 0;    // in radians
};

struct FeatureParams {
    i32 max_features = 500;
    f32 quality_level = 0.01f;  // minimum quality as fraction of best
    f32 min_distance = 10.0f;   // minimum distance between features
};

// Detect Harris corners
Result<std::vector<Feature>> detect_harris(const img::Image& image, const FeatureParams& params = {});

// Detect Shi-Tomasi (Good Features to Track) corners
Result<std::vector<Feature>> detect_shi_tomasi(const img::Image& image, const FeatureParams& params = {});

// Compute image gradients (Sobel)
Result<std::shared_ptr<img::Image>> sobel_x(const img::Image& image);
Result<std::shared_ptr<img::Image>> sobel_y(const img::Image& image);

// Compute gradient magnitude
Result<std::shared_ptr<img::Image>> gradient_magnitude(const img::Image& image);

// Gaussian blur (for pre-processing)
Result<std::shared_ptr<img::Image>> gaussian_blur(const img::Image& image, f32 sigma);

// Convert to grayscale (single channel f32)
Result<std::shared_ptr<img::Image>> to_grayscale(const img::Image& image);

} // namespace hola::cv
