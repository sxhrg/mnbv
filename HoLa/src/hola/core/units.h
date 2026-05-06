// hola/core/units.h - 单位制、标尺与测量 (header-only)
// 长度/角度/时间单位转换，Ruler标尺，Measurement带单位量值
#pragma once

#include "hola/core/types.h"

#include <cmath>
#include <numbers>

namespace hola::units {

// ---- 长度单位 ----
enum class LengthUnit : i32 {
    Pixel,
    Point,
    Millimeter,
    Centimeter,
    Inch,
    Meter
};

// ---- 角度单位 ----
enum class AngleUnit : i32 {
    Radian,
    Degree,
    Turn,
    Gradian
};

// ---- 时间单位 ----
enum class TimeUnit : i32 {
    Second,
    Millisecond,
    Microsecond,
    Frame
};

// ---- 带单位的量值模板 ----
template <typename UnitEnum>
struct Measurement {
    f64 value = 0.0;
    UnitEnum unit{};

    constexpr Measurement() = default;
    constexpr Measurement(f64 v, UnitEnum u) : value(v), unit(u) {}
};

using LengthMeasurement = Measurement<LengthUnit>;
using AngleMeasurement  = Measurement<AngleUnit>;
using TimeMeasurement   = Measurement<TimeUnit>;

// ============================================================
// 长度转换
// ============================================================

// 将长度值转换为英寸（中间单位）
// dpi: 每英寸像素数，影响 Pixel 和 Point 的转换
inline f64 length_to_inches(f64 value, LengthUnit unit, f64 dpi = 96.0) {
    switch (unit) {
        case LengthUnit::Pixel:      return value / dpi;
        case LengthUnit::Point:      return value / 72.0;
        case LengthUnit::Millimeter: return value / 25.4;
        case LengthUnit::Centimeter: return value / 2.54;
        case LengthUnit::Inch:       return value;
        case LengthUnit::Meter:      return value / 0.0254;
    }
    return value;
}

// 将英寸转换为目标长度单位
inline f64 inches_to_length(f64 inches, LengthUnit unit, f64 dpi = 96.0) {
    switch (unit) {
        case LengthUnit::Pixel:      return inches * dpi;
        case LengthUnit::Point:      return inches * 72.0;
        case LengthUnit::Millimeter: return inches * 25.4;
        case LengthUnit::Centimeter: return inches * 2.54;
        case LengthUnit::Inch:       return inches;
        case LengthUnit::Meter:      return inches * 0.0254;
    }
    return inches;
}

inline f64 convert_length(f64 value, LengthUnit from, LengthUnit to, f64 dpi = 96.0) {
    if (from == to) return value;
    f64 inches = length_to_inches(value, from, dpi);
    return inches_to_length(inches, to, dpi);
}

// ============================================================
// 角度转换
// ============================================================

// 将角度值转换为弧度（中间单位）
inline f64 angle_to_radians(f64 value, AngleUnit unit) {
    switch (unit) {
        case AngleUnit::Radian:  return value;
        case AngleUnit::Degree:  return value * std::numbers::pi / 180.0;
        case AngleUnit::Turn:    return value * 2.0 * std::numbers::pi;
        case AngleUnit::Gradian: return value * std::numbers::pi / 200.0;
    }
    return value;
}

// 将弧度转换为目标角度单位
inline f64 radians_to_angle(f64 radians, AngleUnit unit) {
    switch (unit) {
        case AngleUnit::Radian:  return radians;
        case AngleUnit::Degree:  return radians * 180.0 / std::numbers::pi;
        case AngleUnit::Turn:    return radians / (2.0 * std::numbers::pi);
        case AngleUnit::Gradian: return radians * 200.0 / std::numbers::pi;
    }
    return radians;
}

inline f64 convert_angle(f64 value, AngleUnit from, AngleUnit to) {
    if (from == to) return value;
    f64 radians = angle_to_radians(value, from);
    return radians_to_angle(radians, to);
}

// ============================================================
// 时间转换
// ============================================================

// 将时间值转换为秒（中间单位）
// fps: 每秒帧数，影响 Frame 的转换
inline f64 time_to_seconds(f64 value, TimeUnit unit, f64 fps = 24.0) {
    switch (unit) {
        case TimeUnit::Second:      return value;
        case TimeUnit::Millisecond: return value * 1e-3;
        case TimeUnit::Microsecond: return value * 1e-6;
        case TimeUnit::Frame:       return value / fps;
    }
    return value;
}

// 将秒转换为目标时间单位
inline f64 seconds_to_time(f64 seconds, TimeUnit unit, f64 fps = 24.0) {
    switch (unit) {
        case TimeUnit::Second:      return seconds;
        case TimeUnit::Millisecond: return seconds * 1e3;
        case TimeUnit::Microsecond: return seconds * 1e6;
        case TimeUnit::Frame:       return seconds * fps;
    }
    return seconds;
}

inline f64 convert_time(f64 value, TimeUnit from, TimeUnit to, f64 fps = 24.0) {
    if (from == to) return value;
    f64 seconds = time_to_seconds(value, from, fps);
    return seconds_to_time(seconds, to, fps);
}

// ============================================================
// Measurement 转换便捷方法
// ============================================================

inline LengthMeasurement convert(LengthMeasurement m, LengthUnit to, f64 dpi = 96.0) {
    return {convert_length(m.value, m.unit, to, dpi), to};
}

inline AngleMeasurement convert(AngleMeasurement m, AngleUnit to) {
    return {convert_angle(m.value, m.unit, to), to};
}

inline TimeMeasurement convert(TimeMeasurement m, TimeUnit to, f64 fps = 24.0) {
    return {convert_time(m.value, m.unit, to, fps), to};
}

// ============================================================
// Ruler — 标尺
// ============================================================

class Ruler {
public:
    constexpr Ruler(LengthUnit unit, f64 dpi, f64 scale)
        : unit_(unit), dpi_(dpi), scale_(scale) {}

    // 将标尺单位的值转换为像素
    f64 to_pixels(f64 value) const {
        f64 scaled = value * scale_;
        return convert_length(scaled, unit_, LengthUnit::Pixel, dpi_);
    }

    // 将像素值转换为标尺单位
    f64 from_pixels(f64 pixels) const {
        f64 in_unit = convert_length(pixels, LengthUnit::Pixel, unit_, dpi_);
        return in_unit / scale_;
    }

    // 吸附到网格
    f64 snap_to_grid(f64 value, f64 grid_size) const {
        if (grid_size <= 0.0) return value;
        return std::round(value / grid_size) * grid_size;
    }

    LengthUnit unit() const { return unit_; }
    f64 dpi() const { return dpi_; }
    f64 scale() const { return scale_; }

private:
    LengthUnit unit_;
    f64 dpi_;
    f64 scale_;
};

} // namespace hola::units
