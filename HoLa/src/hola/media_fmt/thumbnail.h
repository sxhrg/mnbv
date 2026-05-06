// hola/media_fmt/thumbnail.h - Thumbnail generation
#pragma once

#include "hola/img/image.h"
#include "hola/core/status.h"
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace hola::media_fmt {

struct ThumbnailParams {
    i32 max_width = 256;
    i32 max_height = 256;
    bool maintain_aspect = true;
    bool apply_orientation = true;  // apply EXIF orientation
};

// Generate thumbnail from an image file.
// Native image I/O currently handles BMP/TGA/PPM. Windows builds also fall back
// to WIC-backed decoding for common still formats such as JPEG/PNG/TIFF/WebP.
Result<std::shared_ptr<img::Image>> load_still_image(
    std::string_view image_path,
    bool apply_orientation = true);

Result<std::shared_ptr<img::Image>> generate_thumbnail(
    std::string_view image_path,
    const ThumbnailParams& params = {});

// Generate thumbnail from an existing image.
Result<std::shared_ptr<img::Image>> generate_thumbnail_from_image(
    const img::Image& source,
    const ThumbnailParams& params = {});

// Extract an embedded EXIF thumbnail from a JPEG file when present.
Result<std::shared_ptr<img::Image>> extract_exif_thumbnail(std::string_view jpeg_path);

// Generate a filmstrip thumbnail (multiple frames from video)
struct FilmstripParams {
    i32 frame_count = 8;
    i32 frame_width = 160;
    i32 frame_height = 90;
    i32 spacing = 2;
};

// Generate filmstrip from a sequence of images
Result<std::shared_ptr<img::Image>> generate_filmstrip(
    const std::vector<std::shared_ptr<img::Image>>& frames,
    const FilmstripParams& params = {});

// Apply EXIF orientation transform to an image
Result<std::shared_ptr<img::Image>> apply_orientation(
    const img::Image& image, i32 exif_orientation);

} // namespace hola::media_fmt
