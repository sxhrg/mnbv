#pragma once
#include "hola/img/image.h"
#include <string_view>

namespace hola::img {

// Load image from file (auto-detect format)
Result<std::shared_ptr<Image>> load_image(std::string_view path);

// Save image to file (format from extension)
Result<void> save_image(const Image& image, std::string_view path);

// BMP I/O (24-bit and 32-bit)
Result<std::shared_ptr<Image>> load_bmp(std::string_view path);
Result<void> save_bmp(const Image& image, std::string_view path);

// TGA I/O (uncompressed 24/32-bit)
Result<std::shared_ptr<Image>> load_tga(std::string_view path);
Result<void> save_tga(const Image& image, std::string_view path);

// PPM I/O (simple text/binary format, useful for debugging)
Result<std::shared_ptr<Image>> load_ppm(std::string_view path);
Result<void> save_ppm(const Image& image, std::string_view path);

} // namespace hola::img
