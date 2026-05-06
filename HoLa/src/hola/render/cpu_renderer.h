#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/buffer.h"
#include "hola/core/rational.h"
#include "hola/img/image.h"
#include <memory>
#include <string>

namespace hola {

class CpuRenderer {
public:
    CpuRenderer() = default;

    // Render a solid color frame
    Result<std::shared_ptr<img::Image>> render_solid(i32 width, i32 height, f32 r, f32 g, f32 b, f32 a = 1.0f);

    // Render a color bars test pattern (8 vertical bars: white, yellow, cyan, green, magenta, red, blue, black)
    Result<std::shared_ptr<img::Image>> render_color_bars(i32 width, i32 height);

    // Render a horizontal gradient between two colors
    Result<std::shared_ptr<img::Image>> render_gradient(i32 width, i32 height, f32 r1, f32 g1, f32 b1, f32 r2, f32 g2, f32 b2);

    // Composite two images (src over dst) with offset and opacity
    Result<std::shared_ptr<img::Image>> composite(
        const img::Image& dst, const img::Image& src,
        i32 x_offset, i32 y_offset, f32 opacity = 1.0f);

    // Render text overlay (simple built-in 5x7 bitmap font)
    Result<std::shared_ptr<img::Image>> render_text_overlay(
        const img::Image& background,
        std::string_view text,
        i32 x, i32 y, f32 font_size,
        f32 r, f32 g, f32 b, f32 a = 1.0f);

    // Scale image to fit target dimensions (letterbox/pillarbox)
    Result<std::shared_ptr<img::Image>> fit_to_size(
        const img::Image& src, i32 target_width, i32 target_height);

    // Apply basic color correction (brightness/contrast/saturation)
    Result<std::shared_ptr<img::Image>> apply_color_correction(
        const img::Image& src, f32 brightness, f32 contrast, f32 saturation);
};

} // namespace hola
