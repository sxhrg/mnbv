// tests/test_timecode.cpp
#include "test_framework.h"
#include "hola/core/timecode.h"

using namespace hola;

// ---- 1. Construction and accessors ----

TEST(timecode_construction) {
    Timecode tc(1, 23, 45, 12, false);
    ASSERT_EQ(tc.hours(), 1);
    ASSERT_EQ(tc.minutes(), 23);
    ASSERT_EQ(tc.seconds(), 45);
    ASSERT_EQ(tc.frames(), 12);
    ASSERT_TRUE(!tc.is_drop_frame());
    return true;
}

TEST(timecode_default) {
    Timecode tc;
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 0);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(), 0);
    ASSERT_TRUE(!tc.is_drop_frame());
    return true;
}

// ---- 2. 24fps frame conversions ----

TEST(timecode_24fps_frame0) {
    Rational fps(24, 1);
    auto tc = Timecode::from_frame_number(0, fps);
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 0);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(), 0);
    return true;
}

TEST(timecode_24fps_frame24) {
    Rational fps(24, 1);
    auto tc = Timecode::from_frame_number(24, fps);
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 0);
    ASSERT_EQ(tc.seconds(), 1);
    ASSERT_EQ(tc.frames(), 0);
    return true;
}

TEST(timecode_24fps_frame86400) {
    Rational fps(24, 1);
    auto tc = Timecode::from_frame_number(86400, fps);
    ASSERT_EQ(tc.hours(), 1);
    ASSERT_EQ(tc.minutes(), 0);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(), 0);
    return true;
}

// ---- 3. 25fps ----

TEST(timecode_25fps_frame25) {
    Rational fps(25, 1);
    auto tc = Timecode::from_frame_number(25, fps);
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 0);
    ASSERT_EQ(tc.seconds(), 1);
    ASSERT_EQ(tc.frames(), 0);
    return true;
}

// ---- 4. 29.97 drop-frame ----

TEST(timecode_2997df_frame0) {
    Rational fps(30000, 1001);
    auto tc = Timecode::from_frame_number(0, fps, true);
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 0);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(), 0);
    ASSERT_TRUE(tc.is_drop_frame());
    ASSERT_EQ(tc.to_string(), std::string("00:00:00;00"));
    return true;
}

TEST(timecode_2997df_frame1798) {
    // At minute 1, frames 0 and 1 are skipped, so frame 1798 = 00:01:00;02
    Rational fps(30000, 1001);
    auto tc = Timecode::from_frame_number(1798, fps, true);
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 1);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(), 2);
    ASSERT_TRUE(tc.is_drop_frame());
    ASSERT_EQ(tc.to_string(), std::string("00:01:00;02"));
    return true;
}

TEST(timecode_2997df_frame17982) {
    // 10-minute mark: 00:10:00;00
    Rational fps(30000, 1001);
    auto tc = Timecode::from_frame_number(17982, fps, true);
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 10);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(), 0);
    ASSERT_TRUE(tc.is_drop_frame());
    ASSERT_EQ(tc.to_string(), std::string("00:10:00;00"));
    return true;
}

// ---- 5. Round-trip: from_frame_number -> to_frame_number ----

TEST(timecode_roundtrip_nondrop) {
    Rational fps(24, 1);
    for (i64 f = 0; f < 86400; f += 1000) {
        auto tc = Timecode::from_frame_number(f, fps);
        i64 back = tc.to_frame_number(fps);
        ASSERT_EQ(back, f);
    }
    return true;
}

TEST(timecode_roundtrip_dropframe) {
    Rational fps(30000, 1001);
    for (i64 f = 0; f < 17982 * 2; f += 100) {
        auto tc = Timecode::from_frame_number(f, fps, true);
        i64 back = tc.to_frame_number(fps);
        ASSERT_EQ(back, f);
    }
    return true;
}

// ---- 6. Round-trip: from_rational -> to_rational ----

TEST(timecode_roundtrip_rational) {
    Rational fps(24, 1);
    // 5 seconds = frame 120
    Rational time(5, 1);
    auto tc = Timecode::from_rational(time, fps);
    Rational back = tc.to_rational(fps);
    ASSERT_NEAR(back.to_double(), time.to_double(), 1.0 / 24.0);
    return true;
}

// ---- 7. Parse non-drop ----

TEST(timecode_parse_nondrop) {
    Rational fps(24, 1);
    auto result = Timecode::parse("01:23:45:12", fps);
    ASSERT_TRUE(result.ok());
    auto tc = result.value();
    ASSERT_EQ(tc.hours(), 1);
    ASSERT_EQ(tc.minutes(), 23);
    ASSERT_EQ(tc.seconds(), 45);
    ASSERT_EQ(tc.frames(), 12);
    ASSERT_TRUE(!tc.is_drop_frame());
    return true;
}

// ---- 8. Parse drop-frame ----

TEST(timecode_parse_dropframe) {
    Rational fps(30000, 1001);
    auto result = Timecode::parse("00:01:00;02", fps);
    ASSERT_TRUE(result.ok());
    auto tc = result.value();
    ASSERT_EQ(tc.hours(), 0);
    ASSERT_EQ(tc.minutes(), 1);
    ASSERT_EQ(tc.seconds(), 0);
    ASSERT_EQ(tc.frames(), 2);
    ASSERT_TRUE(tc.is_drop_frame());
    return true;
}

// ---- 9. Comparison operators ----

TEST(timecode_comparison) {
    Timecode a(0, 0, 0, 0);
    Timecode b(0, 0, 0, 1);
    Timecode c(0, 0, 1, 0);
    Timecode d(0, 1, 0, 0);
    Timecode e(1, 0, 0, 0);

    ASSERT_TRUE(a < b);
    ASSERT_TRUE(b < c);
    ASSERT_TRUE(c < d);
    ASSERT_TRUE(d < e);
    ASSERT_TRUE(a == a);
    ASSERT_TRUE(!(a == b));
    ASSERT_TRUE(a <= b);
    ASSERT_TRUE(b >= a);
    ASSERT_TRUE(e > a);
    return true;
}

TEST(timecode_to_string_nondrop) {
    Timecode tc(1, 2, 3, 4);
    ASSERT_EQ(tc.to_string(), std::string("01:02:03:04"));
    return true;
}

TEST(timecode_to_string_dropframe) {
    Timecode tc(0, 1, 0, 2, true);
    ASSERT_EQ(tc.to_string(), std::string("00:01:00;02"));
    return true;
}
