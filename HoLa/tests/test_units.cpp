// tests/test_units.cpp - 单位制、标尺与测量测试
#include "test_framework.h"
#include "hola/core/units.h"

using namespace hola;
using namespace hola::units;

static constexpr f64 EPS = 1e-6;

// ============================================================
// 长度转换
// ============================================================

TEST(units_length_pixel_inch) {
    // 96 dpi: 96 pixels = 1 inch
    f64 result = convert_length(96.0, LengthUnit::Pixel, LengthUnit::Inch, 96.0);
    ASSERT_NEAR(result, 1.0, EPS);

    result = convert_length(1.0, LengthUnit::Inch, LengthUnit::Pixel, 96.0);
    ASSERT_NEAR(result, 96.0, EPS);
    return true;
}

TEST(units_length_pixel_point) {
    // 96 dpi: 1 point = 96/72 pixels = 1.333... px
    f64 result = convert_length(1.0, LengthUnit::Point, LengthUnit::Pixel, 96.0);
    ASSERT_NEAR(result, 96.0 / 72.0, EPS);

    result = convert_length(96.0 / 72.0, LengthUnit::Pixel, LengthUnit::Point, 96.0);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_length_mm_cm) {
    f64 result = convert_length(10.0, LengthUnit::Millimeter, LengthUnit::Centimeter);
    ASSERT_NEAR(result, 1.0, EPS);

    result = convert_length(1.0, LengthUnit::Centimeter, LengthUnit::Millimeter);
    ASSERT_NEAR(result, 10.0, EPS);
    return true;
}

TEST(units_length_inch_cm) {
    f64 result = convert_length(1.0, LengthUnit::Inch, LengthUnit::Centimeter);
    ASSERT_NEAR(result, 2.54, EPS);

    result = convert_length(2.54, LengthUnit::Centimeter, LengthUnit::Inch);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_length_meter_mm) {
    f64 result = convert_length(1.0, LengthUnit::Meter, LengthUnit::Millimeter);
    ASSERT_NEAR(result, 1000.0, EPS);

    result = convert_length(1000.0, LengthUnit::Millimeter, LengthUnit::Meter);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_length_same_unit) {
    f64 result = convert_length(42.0, LengthUnit::Pixel, LengthUnit::Pixel);
    ASSERT_NEAR(result, 42.0, EPS);
    return true;
}

// ============================================================
// 角度转换
// ============================================================

TEST(units_angle_deg_rad) {
    f64 result = convert_angle(180.0, AngleUnit::Degree, AngleUnit::Radian);
    ASSERT_NEAR(result, std::numbers::pi, EPS);

    result = convert_angle(std::numbers::pi, AngleUnit::Radian, AngleUnit::Degree);
    ASSERT_NEAR(result, 180.0, EPS);
    return true;
}

TEST(units_angle_turn_deg) {
    f64 result = convert_angle(1.0, AngleUnit::Turn, AngleUnit::Degree);
    ASSERT_NEAR(result, 360.0, EPS);

    result = convert_angle(360.0, AngleUnit::Degree, AngleUnit::Turn);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_angle_gradian_deg) {
    // 400 gradian = 360 degrees
    f64 result = convert_angle(400.0, AngleUnit::Gradian, AngleUnit::Degree);
    ASSERT_NEAR(result, 360.0, EPS);

    result = convert_angle(90.0, AngleUnit::Degree, AngleUnit::Gradian);
    ASSERT_NEAR(result, 100.0, EPS);
    return true;
}

TEST(units_angle_turn_rad) {
    f64 result = convert_angle(1.0, AngleUnit::Turn, AngleUnit::Radian);
    ASSERT_NEAR(result, 2.0 * std::numbers::pi, EPS);

    result = convert_angle(0.5, AngleUnit::Turn, AngleUnit::Radian);
    ASSERT_NEAR(result, std::numbers::pi, EPS);
    return true;
}

TEST(units_angle_gradian_rad) {
    // 200 gradian = pi radians
    f64 result = convert_angle(200.0, AngleUnit::Gradian, AngleUnit::Radian);
    ASSERT_NEAR(result, std::numbers::pi, EPS);
    return true;
}

TEST(units_angle_same_unit) {
    f64 result = convert_angle(1.5, AngleUnit::Radian, AngleUnit::Radian);
    ASSERT_NEAR(result, 1.5, EPS);
    return true;
}

// ============================================================
// 时间转换
// ============================================================

TEST(units_time_sec_ms) {
    f64 result = convert_time(1.0, TimeUnit::Second, TimeUnit::Millisecond);
    ASSERT_NEAR(result, 1000.0, EPS);

    result = convert_time(1000.0, TimeUnit::Millisecond, TimeUnit::Second);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_time_sec_us) {
    f64 result = convert_time(1.0, TimeUnit::Second, TimeUnit::Microsecond);
    ASSERT_NEAR(result, 1e6, EPS);

    result = convert_time(1e6, TimeUnit::Microsecond, TimeUnit::Second);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_time_sec_frame) {
    // 24 fps: 1 second = 24 frames
    f64 result = convert_time(1.0, TimeUnit::Second, TimeUnit::Frame, 24.0);
    ASSERT_NEAR(result, 24.0, EPS);

    result = convert_time(24.0, TimeUnit::Frame, TimeUnit::Second, 24.0);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_time_frame_ms) {
    // 30 fps: 1 frame = 1000/30 ms
    f64 result = convert_time(1.0, TimeUnit::Frame, TimeUnit::Millisecond, 30.0);
    ASSERT_NEAR(result, 1000.0 / 30.0, EPS);
    return true;
}

TEST(units_time_same_unit) {
    f64 result = convert_time(5.0, TimeUnit::Frame, TimeUnit::Frame);
    ASSERT_NEAR(result, 5.0, EPS);
    return true;
}

// ============================================================
// DPI 影响
// ============================================================

TEST(units_dpi_72) {
    // 72 dpi: 72 pixels = 1 inch
    f64 result = convert_length(72.0, LengthUnit::Pixel, LengthUnit::Inch, 72.0);
    ASSERT_NEAR(result, 1.0, EPS);

    // 72 dpi: 1 point = 1 pixel (因为 1 point = 1/72 inch)
    result = convert_length(1.0, LengthUnit::Point, LengthUnit::Pixel, 72.0);
    ASSERT_NEAR(result, 1.0, EPS);
    return true;
}

TEST(units_dpi_144) {
    // 144 dpi (2x retina): 144 pixels = 1 inch
    f64 result = convert_length(1.0, LengthUnit::Inch, LengthUnit::Pixel, 144.0);
    ASSERT_NEAR(result, 144.0, EPS);

    // 1 point = 144/72 = 2 pixels
    result = convert_length(1.0, LengthUnit::Point, LengthUnit::Pixel, 144.0);
    ASSERT_NEAR(result, 2.0, EPS);
    return true;
}

// ============================================================
// FPS 影响
// ============================================================

TEST(units_fps_24) {
    f64 result = convert_time(48.0, TimeUnit::Frame, TimeUnit::Second, 24.0);
    ASSERT_NEAR(result, 2.0, EPS);
    return true;
}

TEST(units_fps_60) {
    f64 result = convert_time(1.0, TimeUnit::Second, TimeUnit::Frame, 60.0);
    ASSERT_NEAR(result, 60.0, EPS);

    result = convert_time(60.0, TimeUnit::Frame, TimeUnit::Millisecond, 60.0);
    ASSERT_NEAR(result, 1000.0, EPS);
    return true;
}

// ============================================================
// Ruler
// ============================================================

TEST(units_ruler_to_from_pixels) {
    // Ruler in millimeters, 96 dpi, scale 1.0
    Ruler ruler(LengthUnit::Millimeter, 96.0, 1.0);

    // 25.4 mm = 1 inch = 96 pixels
    f64 px = ruler.to_pixels(25.4);
    ASSERT_NEAR(px, 96.0, 1e-4);

    f64 mm = ruler.from_pixels(96.0);
    ASSERT_NEAR(mm, 25.4, 1e-4);
    return true;
}

TEST(units_ruler_scale) {
    // scale 2.0: 值先乘以2再转换
    Ruler ruler(LengthUnit::Inch, 96.0, 2.0);

    // 1 inch at scale 2.0 = 2 inches = 192 pixels
    f64 px = ruler.to_pixels(1.0);
    ASSERT_NEAR(px, 192.0, EPS);

    // 192 pixels -> 2 inches -> / scale 2.0 = 1.0
    f64 val = ruler.from_pixels(192.0);
    ASSERT_NEAR(val, 1.0, EPS);
    return true;
}

TEST(units_ruler_snap_to_grid) {
    Ruler ruler(LengthUnit::Pixel, 96.0, 1.0);

    ASSERT_NEAR(ruler.snap_to_grid(7.3, 5.0), 5.0, EPS);
    ASSERT_NEAR(ruler.snap_to_grid(7.6, 5.0), 10.0, EPS);
    ASSERT_NEAR(ruler.snap_to_grid(10.0, 5.0), 10.0, EPS);
    ASSERT_NEAR(ruler.snap_to_grid(12.5, 5.0), 15.0, EPS);
    ASSERT_NEAR(ruler.snap_to_grid(0.0, 5.0), 0.0, EPS);

    // grid_size <= 0 返回原值
    ASSERT_NEAR(ruler.snap_to_grid(7.3, 0.0), 7.3, EPS);
    ASSERT_NEAR(ruler.snap_to_grid(7.3, -1.0), 7.3, EPS);
    return true;
}

// ============================================================
// 往返转换精度
// ============================================================

TEST(units_roundtrip_length) {
    f64 original = 123.456;
    f64 dpi = 96.0;

    // pixel -> inch -> pixel
    f64 inches = convert_length(original, LengthUnit::Pixel, LengthUnit::Inch, dpi);
    f64 back = convert_length(inches, LengthUnit::Inch, LengthUnit::Pixel, dpi);
    ASSERT_NEAR(back, original, 1e-10);

    // mm -> meter -> mm
    f64 meters = convert_length(original, LengthUnit::Millimeter, LengthUnit::Meter);
    back = convert_length(meters, LengthUnit::Meter, LengthUnit::Millimeter);
    ASSERT_NEAR(back, original, 1e-10);

    // cm -> point -> cm
    f64 points = convert_length(original, LengthUnit::Centimeter, LengthUnit::Point, dpi);
    back = convert_length(points, LengthUnit::Point, LengthUnit::Centimeter, dpi);
    ASSERT_NEAR(back, original, 1e-10);
    return true;
}

TEST(units_roundtrip_angle) {
    f64 original = 1.2345;

    // rad -> deg -> rad
    f64 deg = convert_angle(original, AngleUnit::Radian, AngleUnit::Degree);
    f64 back = convert_angle(deg, AngleUnit::Degree, AngleUnit::Radian);
    ASSERT_NEAR(back, original, 1e-12);

    // turn -> gradian -> turn
    f64 grad = convert_angle(original, AngleUnit::Turn, AngleUnit::Gradian);
    back = convert_angle(grad, AngleUnit::Gradian, AngleUnit::Turn);
    ASSERT_NEAR(back, original, 1e-12);
    return true;
}

TEST(units_roundtrip_time) {
    f64 original = 3.14159;
    f64 fps = 24.0;

    // sec -> frame -> sec
    f64 frames = convert_time(original, TimeUnit::Second, TimeUnit::Frame, fps);
    f64 back = convert_time(frames, TimeUnit::Frame, TimeUnit::Second, fps);
    ASSERT_NEAR(back, original, 1e-12);

    // ms -> us -> ms
    f64 us = convert_time(original, TimeUnit::Millisecond, TimeUnit::Microsecond);
    back = convert_time(us, TimeUnit::Microsecond, TimeUnit::Millisecond);
    ASSERT_NEAR(back, original, 1e-10);
    return true;
}

// ============================================================
// Measurement 便捷转换
// ============================================================

TEST(units_measurement_convert) {
    LengthMeasurement lm{1.0, LengthUnit::Inch};
    auto px = convert(lm, LengthUnit::Pixel, 96.0);
    ASSERT_NEAR(px.value, 96.0, EPS);
    ASSERT_TRUE(px.unit == LengthUnit::Pixel);

    AngleMeasurement am{180.0, AngleUnit::Degree};
    auto rad = convert(am, AngleUnit::Radian);
    ASSERT_NEAR(rad.value, std::numbers::pi, EPS);
    ASSERT_TRUE(rad.unit == AngleUnit::Radian);

    TimeMeasurement tm{24.0, TimeUnit::Frame};
    auto sec = convert(tm, TimeUnit::Second, 24.0);
    ASSERT_NEAR(sec.value, 1.0, EPS);
    ASSERT_TRUE(sec.unit == TimeUnit::Second);
    return true;
}
