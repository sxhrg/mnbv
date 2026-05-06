// hola/color/scope_renderer.h - Waveform/Vectorscope/Histogram renderer
// Renders scope images using the img::Image pipeline and colorscience conversions
#pragma once

#include "hola/img/image.h"
#include "hola/core/status.h"
#include <memory>

namespace hola {

struct ScopeSettings {
    i32 width = 256;
    i32 height = 256;
    f32 brightness = 1.0f;
    bool parade = false;        // RGB parade mode for waveform
    u32 background_color = 0xFF1A1A1A; // dark gray (ABGR)
};

// Render a waveform scope (luminance or RGB parade)
Result<std::shared_ptr<img::Image>> render_waveform(
    const img::Image& input, const ScopeSettings& settings = {});

// Render a vectorscope (chrominance display)
Result<std::shared_ptr<img::Image>> render_vectorscope(
    const img::Image& input, const ScopeSettings& settings = {});

// Render an RGB histogram
Result<std::shared_ptr<img::Image>> render_histogram(
    const img::Image& input, const ScopeSettings& settings = {});

// Render a parade scope (R, G, B side by side)
Result<std::shared_ptr<img::Image>> render_parade(
    const img::Image& input, const ScopeSettings& settings = {});

} // namespace hola
