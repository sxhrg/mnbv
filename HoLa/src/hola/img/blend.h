#pragma once
#include "hola/img/image.h"

namespace hola::img {

enum class BlendMode {
    Normal,
    Multiply,
    Screen,
    Overlay,
    Add,
    Subtract,
};

// Blend src over dst with given blend mode and opacity
// Both images must be same size and format
Result<std::shared_ptr<Image>> blend(const Image& dst, const Image& src, BlendMode mode, f32 opacity = 1.0f);

} // namespace hola::img
