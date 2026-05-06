// hola/media_fmt/exif.h - EXIF metadata parsing
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace hola::media_fmt {

using ExifValue = std::variant<std::string, i32, i64, f64, std::vector<u8>>;

struct ExifData {
    std::unordered_map<std::string, ExifValue> tags;

    // Common accessors
    std::string camera_make() const;
    std::string camera_model() const;
    std::string date_time() const;
    i32 image_width() const;
    i32 image_height() const;
    i32 orientation() const;        // 1-8 EXIF orientation
    f64 exposure_time() const;      // seconds
    f64 f_number() const;
    i32 iso_speed() const;
    f64 focal_length() const;       // mm
    std::string lens_model() const;
    f64 gps_latitude() const;       // decimal degrees, 0 if not present
    f64 gps_longitude() const;

    bool has(std::string_view tag_name) const;
    std::string get_string(std::string_view tag_name, std::string_view default_val = "") const;
    i32 get_int(std::string_view tag_name, i32 default_val = 0) const;
    f64 get_double(std::string_view tag_name, f64 default_val = 0.0) const;
};

// Parse EXIF from JPEG file (reads APP1 marker)
Result<ExifData> parse_exif_jpeg(std::string_view path);

// Parse EXIF from TIFF file
Result<ExifData> parse_exif_tiff(std::string_view path);

// Parse EXIF from raw bytes (TIFF-structured EXIF data)
Result<ExifData> parse_exif_bytes(const u8* data, size_t size);

} // namespace hola::media_fmt
