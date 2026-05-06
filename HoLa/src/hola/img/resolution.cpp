#include "hola/img/resolution.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

namespace hola::img {

namespace {

constexpr f64 kEpsilon = 1e-6;

Result<void> validate_resolution(const DocumentResolution& resolution) {
    if (!resolution.is_valid()) {
        return Status::invalid_argument("DocumentResolution is invalid", "img.resolution");
    }
    return {};
}

Result<void> validate_finite_value(f64 value, std::string_view label) {
    if (!std::isfinite(value)) {
        return Status::invalid_argument(
            std::string(label) + " must be finite",
            "img.resolution");
    }
    return {};
}

Result<void> validate_size(const PixelSize& size) {
    if (!size.is_valid()) {
        return Status::invalid_argument("PixelSize must use non-negative extents", "img.resolution");
    }
    if (size.is_empty()) {
        return Status::invalid_argument("PixelSize must be non-empty", "img.resolution");
    }
    return {};
}

Result<void> validate_measured_size(const MeasuredSize& size) {
    if (!size.is_valid()) {
        return Status::invalid_argument("MeasuredSize is invalid", "img.resolution");
    }
    if (size.is_empty()) {
        return Status::invalid_argument("MeasuredSize must be non-empty", "img.resolution");
    }
    return {};
}

f64 axis_dpi(const DocumentResolution& resolution, RulerAxis axis) {
    return axis == RulerAxis::Horizontal
        ? static_cast<f64>(resolution.dpi_x)
        : static_cast<f64>(resolution.dpi_y);
}

f64 geometry_scale(const DocumentResolution& resolution,
                   RulerAxis axis,
                   PixelGeometry geometry) {
    if (geometry == PixelGeometry::Display && axis == RulerAxis::Horizontal) {
        return pixel_aspect_ratio(resolution);
    }
    return 1.0;
}

f64 nice_step(f64 target) {
    if (!(target > 0.0) || !std::isfinite(target)) {
        return 1.0;
    }

    const f64 magnitude = std::pow(10.0, std::floor(std::log10(target)));
    const f64 normalized = target / magnitude;

    f64 step = 1.0;
    if (normalized <= 1.0) {
        step = 1.0;
    } else if (normalized <= 2.0) {
        step = 2.0;
    } else if (normalized <= 5.0) {
        step = 5.0;
    } else {
        step = 10.0;
    }

    return step * magnitude;
}

f64 minor_step_for_major(f64 major_step) {
    if (!(major_step > 0.0) || !std::isfinite(major_step)) {
        return 1.0;
    }

    f64 magnitude = std::pow(10.0, std::floor(std::log10(major_step)));
    f64 normalized = major_step / magnitude;
    if (normalized >= 9.5) {
        magnitude *= 10.0;
        normalized = 1.0;
    }

    if (normalized <= 1.0 + kEpsilon) {
        return major_step / 5.0;
    }
    if (normalized <= 2.0 + kEpsilon) {
        return major_step / 4.0;
    }
    return major_step / 5.0;
}

i32 decimals_for_step(f64 step) {
    if (!(step > 0.0) || !std::isfinite(step)) {
        return 0;
    }

    for (i32 decimals = 0; decimals <= 6; ++decimals) {
        const f64 scale = std::pow(10.0, static_cast<f64>(decimals));
        const f64 scaled = step * scale;
        if (std::abs(scaled - std::round(scaled)) < 1e-6) {
            return decimals;
        }
    }
    return 6;
}

std::string trim_numeric_text(std::string text) {
    auto dot = text.find('.');
    if (dot == std::string::npos) {
        if (text == "-0") {
            return "0";
        }
        return text;
    }

    while (!text.empty() && text.back() == '0') {
        text.pop_back();
    }
    if (!text.empty() && text.back() == '.') {
        text.pop_back();
    }
    if (text.empty() || text == "-0") {
        return "0";
    }
    return text;
}

std::string format_tick_value(f64 value, f64 step) {
    const i32 decimals = decimals_for_step(step);
    char buffer[64] = {};
    std::snprintf(buffer, sizeof(buffer), "%.*f", decimals, value);
    return trim_numeric_text(buffer);
}

Result<PixelRect> document_bounds_for_kind(const ImageDocument& document,
                                           DocumentExtentKind kind) {
    auto bounds = document.extent_bounds(kind);
    if (!bounds.ok()) {
        return bounds.error().with_context("document_bounds_for_kind");
    }
    return bounds.value();
}

Result<PixelRect> canvas_bounds_for_kind(const CanvasRegion& canvas,
                                         DocumentExtentKind kind) {
    auto bounds = canvas.boundaries.extent_bounds(kind);
    if (!bounds.ok()) {
        return bounds.error().with_context("canvas_bounds_for_kind");
    }
    return bounds.value();
}

} // namespace

const char* pixel_geometry_name(PixelGeometry geometry) {
    switch (geometry) {
        case PixelGeometry::Stored: return "stored";
        case PixelGeometry::Display: return "display";
        default: return "unknown";
    }
}

const char* ruler_axis_name(RulerAxis axis) {
    switch (axis) {
        case RulerAxis::Horizontal: return "horizontal";
        case RulerAxis::Vertical: return "vertical";
        default: return "unknown";
    }
}

const char* document_extent_kind_name(DocumentExtentKind kind) {
    switch (kind) {
        case DocumentExtentKind::Canvas: return "canvas";
        case DocumentExtentKind::Crop: return "crop";
        case DocumentExtentKind::Visible: return "visible";
        case DocumentExtentKind::Export: return "export";
        default: return "unknown";
    }
}

PixelSize pixel_size_from_rect(const PixelRect& rect) {
    return PixelSize{rect.width, rect.height};
}

f64 pixel_aspect_ratio(const DocumentResolution& resolution) {
    if (resolution.pixel_aspect_den <= 0) {
        return 1.0;
    }
    return static_cast<f64>(resolution.pixel_aspect_num) /
           static_cast<f64>(resolution.pixel_aspect_den);
}

Result<f64> axis_pixels_to_units(f64 pixels,
                                 const DocumentResolution& resolution,
                                 RulerAxis axis,
                                 units::LengthUnit unit,
                                 PixelGeometry geometry) {
    HOLA_TRY(validate_resolution(resolution));
    HOLA_TRY(validate_finite_value(pixels, "pixels"));

    const f64 scale = geometry_scale(resolution, axis, geometry);
    if (unit == units::LengthUnit::Pixel) {
        return pixels * scale;
    }

    const f64 inches = (pixels / axis_dpi(resolution, axis)) * scale;
    return units::convert_length(inches, units::LengthUnit::Inch, unit, axis_dpi(resolution, axis));
}

Result<f64> axis_units_to_pixels(f64 value,
                                 const DocumentResolution& resolution,
                                 RulerAxis axis,
                                 units::LengthUnit unit,
                                 PixelGeometry geometry) {
    HOLA_TRY(validate_resolution(resolution));
    HOLA_TRY(validate_finite_value(value, "value"));

    const f64 scale = geometry_scale(resolution, axis, geometry);
    if (unit == units::LengthUnit::Pixel) {
        return value / scale;
    }

    const f64 inches = units::convert_length(value, unit, units::LengthUnit::Inch, axis_dpi(resolution, axis));
    return inches * axis_dpi(resolution, axis) / scale;
}

Result<MeasuredSize> measure_pixels(const PixelSize& size,
                                    const DocumentResolution& resolution,
                                    units::LengthUnit unit,
                                    PixelGeometry geometry) {
    HOLA_TRY(validate_size(size));

    auto width = axis_pixels_to_units(
        static_cast<f64>(size.width), resolution, RulerAxis::Horizontal, unit, geometry);
    if (!width.ok()) {
        return width.error();
    }

    auto height = axis_pixels_to_units(
        static_cast<f64>(size.height), resolution, RulerAxis::Vertical, unit, geometry);
    if (!height.ok()) {
        return height.error();
    }

    return MeasuredSize{width.value(), height.value(), unit};
}

Result<PixelSize> measured_size_to_pixels(const MeasuredSize& size,
                                          const DocumentResolution& resolution,
                                          PixelGeometry geometry) {
    HOLA_TRY(validate_measured_size(size));

    auto width = axis_units_to_pixels(
        size.width, resolution, RulerAxis::Horizontal, size.unit, geometry);
    if (!width.ok()) {
        return width.error();
    }

    auto height = axis_units_to_pixels(
        size.height, resolution, RulerAxis::Vertical, size.unit, geometry);
    if (!height.ok()) {
        return height.error();
    }

    const auto rounded_width = std::llround(width.value());
    const auto rounded_height = std::llround(height.value());
    if (rounded_width <= 0 || rounded_height <= 0 ||
        rounded_width > std::numeric_limits<i32>::max() ||
        rounded_height > std::numeric_limits<i32>::max()) {
        return Status::invalid_argument(
            "MeasuredSize cannot be represented as a non-empty PixelSize",
            "img.resolution");
    }

    return PixelSize{
        static_cast<i32>(rounded_width),
        static_cast<i32>(rounded_height),
    };
}

Result<PixelSize> document_extent_size(const ImageDocument& document,
                                       DocumentExtentKind kind) {
    auto bounds = document_bounds_for_kind(document, kind);
    if (!bounds.ok()) {
        return bounds.error();
    }

    const auto size = pixel_size_from_rect(bounds.value());
    if (!size.is_valid() || size.is_empty()) {
        return Status::invalid_argument(
            "ImageDocument " + std::string(document_extent_kind_name(kind)) +
                " extent is empty",
            "img.resolution");
    }
    return size;
}

Result<MeasuredSize> measure_document_extent(const ImageDocument& document,
                                             DocumentExtentKind kind,
                                             units::LengthUnit unit,
                                             PixelGeometry geometry) {
    auto size = document_extent_size(document, kind);
    if (!size.ok()) {
        return size.error();
    }
    return measure_pixels(size.value(), document.resolution(), unit, geometry);
}

Result<PixelSize> canvas_extent_size(const CanvasRegion& canvas,
                                     DocumentExtentKind kind) {
    auto bounds = canvas_bounds_for_kind(canvas, kind);
    if (!bounds.ok()) {
        return bounds.error();
    }

    const auto size = pixel_size_from_rect(bounds.value());
    if (!size.is_valid() || size.is_empty()) {
        return Status::invalid_argument(
            "CanvasRegion " + std::string(document_extent_kind_name(kind)) +
                " extent is empty",
            "img.resolution");
    }
    return size;
}

Result<MeasuredSize> measure_canvas_extent(const CanvasRegion& canvas,
                                           const DocumentResolution& resolution,
                                           DocumentExtentKind kind,
                                           units::LengthUnit unit,
                                           PixelGeometry geometry) {
    auto size = canvas_extent_size(canvas, kind);
    if (!size.ok()) {
        return size.error();
    }
    return measure_pixels(size.value(), resolution, unit, geometry);
}

Result<ResolutionMetrics> summarize_resolution(const PixelSize& size,
                                               const DocumentResolution& resolution,
                                               units::LengthUnit unit) {
    HOLA_TRY(validate_size(size));
    HOLA_TRY(validate_resolution(resolution));

    auto stored_size = measure_pixels(size, resolution, unit, PixelGeometry::Stored);
    if (!stored_size.ok()) {
        return stored_size.error();
    }

    auto display_size = measure_pixels(size, resolution, unit, PixelGeometry::Display);
    if (!display_size.ok()) {
        return display_size.error();
    }

    ResolutionMetrics metrics;
    metrics.stored_size = size;
    metrics.display_width_pixels =
        static_cast<f64>(size.width) * geometry_scale(
            resolution, RulerAxis::Horizontal, PixelGeometry::Display);
    metrics.display_height_pixels = static_cast<f64>(size.height);
    metrics.pixel_aspect_ratio = img::pixel_aspect_ratio(resolution);
    metrics.storage_aspect_ratio = static_cast<f64>(size.width) / static_cast<f64>(size.height);
    metrics.display_aspect_ratio = metrics.display_width_pixels / metrics.display_height_pixels;
    metrics.megapixels = static_cast<f64>(size.area()) / 1'000'000.0;
    metrics.bytes_per_pixel = resolution.bytes_per_pixel_estimate();
    metrics.estimated_bytes = size.area() * metrics.bytes_per_pixel;
    metrics.tiled_storage = resolution.tiled_storage;
    metrics.premultiplied_alpha = resolution.premultiplied_alpha;
    metrics.stored_size_in_unit = stored_size.value();
    metrics.display_size_in_unit = display_size.value();
    return metrics;
}

Result<ResolutionMetrics> summarize_document_resolution(const ImageDocument& document,
                                                        DocumentExtentKind kind,
                                                        units::LengthUnit unit) {
    auto size = document_extent_size(document, kind);
    if (!size.ok()) {
        return size.error();
    }
    return summarize_resolution(size.value(), document.resolution(), unit);
}

Result<ResolutionMetrics> summarize_canvas_resolution(const CanvasRegion& canvas,
                                                      const DocumentResolution& resolution,
                                                      DocumentExtentKind kind,
                                                      units::LengthUnit unit) {
    auto size = canvas_extent_size(canvas, kind);
    if (!size.ok()) {
        return size.error();
    }
    return summarize_resolution(size.value(), resolution, unit);
}

Result<RulerLayout> build_ruler_layout(const RulerLayoutRequest& request) {
    HOLA_TRY(validate_resolution(request.resolution));
    HOLA_TRY(validate_finite_value(request.viewport_origin_pixels, "viewport_origin_pixels"));
    HOLA_TRY(validate_finite_value(request.viewport_span_pixels, "viewport_span_pixels"));
    HOLA_TRY(validate_finite_value(request.ruler_length_pixels, "ruler_length_pixels"));
    HOLA_TRY(validate_finite_value(request.minimum_major_tick_spacing,
                                   "minimum_major_tick_spacing"));

    if (request.viewport_span_pixels <= 0.0) {
        return Status::invalid_argument("viewport_span_pixels must be positive", "img.resolution");
    }
    if (request.ruler_length_pixels <= 0.0) {
        return Status::invalid_argument("ruler_length_pixels must be positive", "img.resolution");
    }
    if (request.minimum_major_tick_spacing <= 0.0) {
        return Status::invalid_argument(
            "minimum_major_tick_spacing must be positive",
            "img.resolution");
    }
    if (request.max_major_ticks <= 0) {
        return Status::invalid_argument("max_major_ticks must be positive", "img.resolution");
    }

    auto start = axis_pixels_to_units(
        request.viewport_origin_pixels,
        request.resolution,
        request.axis,
        request.unit,
        request.geometry);
    if (!start.ok()) {
        return start.error();
    }

    auto end = axis_pixels_to_units(
        request.viewport_origin_pixels + request.viewport_span_pixels,
        request.resolution,
        request.axis,
        request.unit,
        request.geometry);
    if (!end.ok()) {
        return end.error();
    }

    const f64 units_span = end.value() - start.value();
    if (!(units_span > 0.0)) {
        return Status::invalid_argument("Computed ruler span must be positive", "img.resolution");
    }

    RulerLayout layout;
    layout.request = request;
    layout.start_value = start.value();
    layout.end_value = end.value();
    layout.pixels_per_unit_on_screen = request.ruler_length_pixels / units_span;

    layout.major_step = nice_step(
        request.minimum_major_tick_spacing / layout.pixels_per_unit_on_screen);
    while ((units_span / layout.major_step) > static_cast<f64>(request.max_major_ticks)) {
        layout.major_step = nice_step(layout.major_step * 1.5);
    }
    layout.minor_step = minor_step_for_major(layout.major_step);

    const f64 first_tick = std::floor(layout.start_value / layout.minor_step) * layout.minor_step;
    const i64 tick_limit = std::max<i64>(1024, static_cast<i64>(request.max_major_ticks) * 16LL);

    for (i64 i = 0; i < tick_limit; ++i) {
        const f64 tick_value = first_tick + layout.minor_step * static_cast<f64>(i);
        if (tick_value > layout.end_value + kEpsilon) {
            break;
        }
        if (tick_value < layout.start_value - kEpsilon) {
            continue;
        }

        auto absolute_pixels = axis_units_to_pixels(
            tick_value,
            request.resolution,
            request.axis,
            request.unit,
            request.geometry);
        if (!absolute_pixels.ok()) {
            return absolute_pixels.error();
        }

        const f64 position = (absolute_pixels.value() - request.viewport_origin_pixels) *
                             request.ruler_length_pixels / request.viewport_span_pixels;
        if (position < -1.0 || position > request.ruler_length_pixels + 1.0) {
            continue;
        }

        const f64 major_index = tick_value / layout.major_step;
        const bool is_major =
            std::abs(major_index - std::round(major_index)) < 1e-4;

        RulerTick tick;
        tick.position_pixels = position;
        tick.value = tick_value;
        tick.major = is_major;
        if (tick.major) {
            tick.label = format_tick_value(tick_value, layout.major_step);
        }
        layout.ticks.push_back(std::move(tick));
    }

    return layout;
}

} // namespace hola::img
