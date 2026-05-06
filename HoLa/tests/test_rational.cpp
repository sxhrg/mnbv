// tests/test_rational.cpp
#include "test_framework.h"
#include "hola/core/rational.h"
#include "hola/core/time_range.h"

using namespace hola;

TEST(rational_basic) {
    Rational r(3, 6);
    ASSERT_EQ(r.num(), 1);
    ASSERT_EQ(r.den(), 2);
    ASSERT_NEAR(r.to_double(), 0.5, 1e-10);
    return true;
}

TEST(rational_arithmetic) {
    Rational a(1, 3);
    Rational b(1, 6);
    auto sum = a + b;
    ASSERT_EQ(sum, Rational(1, 2));

    auto diff = a - b;
    ASSERT_EQ(diff, Rational(1, 6));

    auto prod = a * b;
    ASSERT_EQ(prod, Rational(1, 18));

    auto quot = a / b;
    ASSERT_EQ(quot, Rational(2, 1));
    return true;
}

TEST(rational_comparison) {
    ASSERT_TRUE(Rational(1, 3) < Rational(1, 2));
    ASSERT_TRUE(Rational(1, 2) > Rational(1, 3));
    ASSERT_TRUE(Rational(2, 4) == Rational(1, 2));
    ASSERT_TRUE(Rational(-1, 2) < Rational(0));
    return true;
}

TEST(rational_frame_conversion) {
    Rational timebase = Rational::fps_24();  // 1/24
    Rational time(5, 1);  // 5 seconds
    i64 frame = time.to_frame(timebase);
    ASSERT_EQ(frame, 120);  // 5 * 24 = 120

    Rational back = Rational::from_frame(120, timebase);
    ASSERT_EQ(back, Rational(5, 1));
    return true;
}

TEST(rational_from_double) {
    auto r = Rational::from_double(0.333333, 1000);
    ASSERT_NEAR(r.to_double(), 1.0 / 3.0, 0.001);

    auto fps = Rational::from_double(29.97, 100000);
    ASSERT_NEAR(fps.to_double(), 29.97, 0.001);
    return true;
}

TEST(time_range_basic) {
    TimeRange r(Rational(1), Rational(3));
    ASSERT_EQ(r.in(), Rational(1));
    ASSERT_EQ(r.out(), Rational(4));
    ASSERT_EQ(r.duration(), Rational(3));
    ASSERT_TRUE(r.contains(Rational(2)));
    ASSERT_TRUE(!r.contains(Rational(4)));
    return true;
}

TEST(time_range_overlap) {
    TimeRange a(Rational(0), Rational(5));
    TimeRange b(Rational(3), Rational(5));
    ASSERT_TRUE(a.overlaps(b));

    auto inter = a.intersected(b);
    ASSERT_EQ(inter.in(), Rational(3));
    ASSERT_EQ(inter.out(), Rational(5));

    auto merged = a.merged(b);
    ASSERT_EQ(merged.in(), Rational(0));
    ASSERT_EQ(merged.out(), Rational(8));
    return true;
}
