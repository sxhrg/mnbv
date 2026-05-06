// hola/colorscience/gamut_map.h - Gamut mapping
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <vector>
#include <utility>

namespace hola::color {

enum class GamutMapMethod {
    Clip,           // simple clip to destination gamut
    Compress,       // compress out-of-gamut colors toward neutral axis
    Perceptual,     // perceptual intent (preserve relationships)
    AcesReferenceCompression, // ACES-style reference gamut compression
};

struct GamutMapParams {
    GamutMapMethod method = GamutMapMethod::Compress;
    f32 threshold = 0.8f;      // start compressing at this % of gamut boundary
    f32 limit = 1.2f;          // maximum input gamut extent to handle
    bool protect_neutrals = true;
    ColorSpace input_color_space = ColorSpace::sRGB; // used by ACES reference compression
    f32 reference_threshold = 0.02f; // normalized negative excursion before ACES compression starts
    f32 reference_limit = 0.35f;     // excursion fully compressed back to the gamut edge
};

// Check if an RGB value is within the [0,1] gamut
bool is_in_gamut(f32 r, f32 g, f32 b);

// Map a single RGB value into gamut
void gamut_map_rgb(f32& r, f32& g, f32& b, const GamutMapParams& params = {});

// Map a pixel buffer into gamut
void gamut_map_buffer(f32* data, i32 pixel_count, i32 channels, const GamutMapParams& params = {});

// Compute gamut coverage (what % of source gamut fits in destination)
f32 gamut_coverage(ColorSpace src, ColorSpace dst);

// Visualize gamut boundary as CIE xy coordinates (for gamut diagram)
struct GamutBoundary {
    std::vector<std::pair<f32, f32>> points; // xy chromaticity
};
GamutBoundary compute_gamut_boundary(ColorSpace cs, i32 num_points = 100);

} // namespace hola::color
