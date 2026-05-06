#pragma once
#include "hola/img/image.h"

namespace hola::img {

enum class FilterMode {
    Nearest,
    Bilinear,
    Bicubic,    // Mitchell-Netravali
    Lanczos3,
};

struct ResizeParams {
    i32 dst_width = 0;
    i32 dst_height = 0;
    FilterMode filter = FilterMode::Bilinear;
};

Result<std::shared_ptr<Image>> resize(const Image& src, const ResizeParams& params);

} // namespace hola::img
