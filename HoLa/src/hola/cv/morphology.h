#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"

namespace hola::cv {

enum class MorphShape { Rect, Cross, Ellipse };

// Create a structuring element
std::vector<u8> create_structuring_element(MorphShape shape, i32 size);

// Morphological operations (work on grayscale/binary images)
Result<std::shared_ptr<img::Image>> erode(const img::Image& src, i32 kernel_size = 3, MorphShape shape = MorphShape::Rect);
Result<std::shared_ptr<img::Image>> dilate(const img::Image& src, i32 kernel_size = 3, MorphShape shape = MorphShape::Rect);
Result<std::shared_ptr<img::Image>> morph_open(const img::Image& src, i32 kernel_size = 3);
Result<std::shared_ptr<img::Image>> morph_close(const img::Image& src, i32 kernel_size = 3);
Result<std::shared_ptr<img::Image>> morph_gradient(const img::Image& src, i32 kernel_size = 3);
Result<std::shared_ptr<img::Image>> top_hat(const img::Image& src, i32 kernel_size = 3);
Result<std::shared_ptr<img::Image>> black_hat(const img::Image& src, i32 kernel_size = 3);

// Distance transform (distance to nearest zero pixel)
Result<std::shared_ptr<img::Image>> distance_transform(const img::Image& binary);

} // namespace hola::cv
