#pragma once

#include "hola/core/units.h"
#include "hola/img/document.h"

#include <cmath>
#include <string>
#include <vector>

namespace hola::img {

enum class RulerAxis : i32 {
    Horizontal = 0,
    Vertical,
};

const char* pixel_geometry_name(PixelGeometry geometry);
const char* ruler_axis_name(RulerAxis axis);
const char* document_extent_kind_name(DocumentExtentKind kind);

struct PixelSize {
    i32 width = 0;
    i32 height = 0;

    bool is_valid() const { return width >= 0 && height >= 0; }
    bool is_empty() const { return width == 0 || height == 0; }
    i64 area() const {
        if (!is_valid() || is_empty()) {
            return 0;
        }
        return static_cast<i64>(width) * static_cast<i64>(height);
    }
};

struct MeasuredSize {
    f64 width = 0.0;
    f64 height = 0.0;
    units::LengthUnit unit = units::LengthUnit::Pixel;

    bool is_valid() const {
        return std::isfinite(width) && std::isfinite(height) &&
               width >= 0.0 && height >= 0.0;
    }
    bool is_empty() const { return width == 0.0 || height == 0.0; }
};

struct ResolutionMetrics {
    PixelSize stored_size;
    f64 display_width_pixels = 0.0;
    f64 display_height_pixels = 0.0;
    f64 pixel_aspect_ratio = 1.0;
    f64 storage_aspect_ratio = 0.0;
    f64 display_aspect_ratio = 0.0;
    f64 megapixels = 0.0;
    i64 bytes_per_pixel = 0;
    i64 estimated_bytes = 0;
    bool tiled_storage = false;
    bool premultiplied_alpha = true;
    MeasuredSize stored_size_in_unit;
    MeasuredSize display_size_in_unit;
};

struct RulerTick {
    f64 position_pixels = 0.0;
    f64 value = 0.0;
    bool major = false;
    std::string label;
};

struct RulerLayoutRequest {
    DocumentResolution resolution;
    RulerAxis axis = RulerAxis::Horizontal;
    units::LengthUnit unit = units::LengthUnit::Pixel;
    PixelGeometry geometry = PixelGeometry::Stored;
    f64 viewport_origin_pixels = 0.0;
    f64 viewport_span_pixels = 0.0;
    f64 ruler_length_pixels = 0.0;
    f64 minimum_major_tick_spacing = 64.0;
    i32 max_major_ticks = 512;
};

struct RulerLayout {
    RulerLayoutRequest request;
    f64 start_value = 0.0;
    f64 end_value = 0.0;
    f64 major_step = 0.0;
    f64 minor_step = 0.0;
    f64 pixels_per_unit_on_screen = 0.0;
    std::vector<RulerTick> ticks;
};

PixelSize pixel_size_from_rect(const PixelRect& rect);
f64 pixel_aspect_ratio(const DocumentResolution& resolution);

Result<f64> axis_pixels_to_units(f64 pixels,
                                 const DocumentResolution& resolution,
                                 RulerAxis axis,
                                 units::LengthUnit unit,
                                 PixelGeometry geometry = PixelGeometry::Stored);

Result<f64> axis_units_to_pixels(f64 value,
                                 const DocumentResolution& resolution,
                                 RulerAxis axis,
                                 units::LengthUnit unit,
                                 PixelGeometry geometry = PixelGeometry::Stored);

Result<MeasuredSize> measure_pixels(const PixelSize& size,
                                    const DocumentResolution& resolution,
                                    units::LengthUnit unit,
                                    PixelGeometry geometry = PixelGeometry::Stored);

Result<PixelSize> measured_size_to_pixels(const MeasuredSize& size,
                                          const DocumentResolution& resolution,
                                          PixelGeometry geometry = PixelGeometry::Stored);

Result<PixelSize> document_extent_size(const ImageDocument& document,
                                       DocumentExtentKind kind = DocumentExtentKind::Canvas);

Result<MeasuredSize> measure_document_extent(const ImageDocument& document,
                                             DocumentExtentKind kind,
                                             units::LengthUnit unit,
                                             PixelGeometry geometry = PixelGeometry::Stored);

Result<PixelSize> canvas_extent_size(const CanvasRegion& canvas,
                                     DocumentExtentKind kind = DocumentExtentKind::Canvas);

Result<MeasuredSize> measure_canvas_extent(const CanvasRegion& canvas,
                                           const DocumentResolution& resolution,
                                           DocumentExtentKind kind,
                                           units::LengthUnit unit,
                                           PixelGeometry geometry = PixelGeometry::Stored);

Result<ResolutionMetrics> summarize_resolution(const PixelSize& size,
                                               const DocumentResolution& resolution,
                                               units::LengthUnit unit = units::LengthUnit::Inch);

Result<ResolutionMetrics> summarize_document_resolution(
    const ImageDocument& document,
    DocumentExtentKind kind = DocumentExtentKind::Canvas,
    units::LengthUnit unit = units::LengthUnit::Inch);

Result<ResolutionMetrics> summarize_canvas_resolution(
    const CanvasRegion& canvas,
    const DocumentResolution& resolution,
    DocumentExtentKind kind = DocumentExtentKind::Canvas,
    units::LengthUnit unit = units::LengthUnit::Inch);

Result<RulerLayout> build_ruler_layout(const RulerLayoutRequest& request);

} // namespace hola::img
