// hola/colorscience/tonemap.h - HDR tone mapping
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

namespace hola::color {

enum class ToneMapOperator {
    Reinhard,           // simple Reinhard
    ReinhardExtended,   // extended Reinhard with white point
    ACES,               // ACES filmic (approximate RRT+ODT)
    Filmic,             // Hable/Uncharted 2 filmic
    AgX,                // AgX (modern filmic)
    Linear,             // simple exposure + clamp
};

struct ToneMapParams {
    ToneMapOperator op = ToneMapOperator::ACES;
    f32 exposure = 0.0f;       // EV adjustment before tone mapping
    f32 white_point = 1.0f;    // for ReinhardExtended
    f32 contrast = 1.0f;       // post-tonemap contrast
    f32 saturation = 1.0f;     // post-tonemap saturation
};

// Tone map a single RGB triplet (scene-linear input, display-linear output)
void tonemap_rgb(f32& r, f32& g, f32& b, const ToneMapParams& params);

// Tone map a pixel buffer (interleaved RGB or RGBA f32, scene-linear)
void tonemap_buffer(f32* data, i32 pixel_count, i32 channels, const ToneMapParams& params);

// Individual operators (for direct use)
f32 tonemap_reinhard(f32 x);
f32 tonemap_reinhard_extended(f32 x, f32 white_point);
void tonemap_aces(f32& r, f32& g, f32& b);  // ACES approximate
void tonemap_filmic(f32& r, f32& g, f32& b); // Hable curve
void tonemap_agx(f32& r, f32& g, f32& b);    // AgX

// Inverse tone map (for HDR reconstruction, approximate)
void inverse_tonemap_reinhard(f32& r, f32& g, f32& b);

} // namespace hola::color
