/**
 * example_framework_test.cpp - Example using the new test framework
 *
 * Demonstrates:
 * - Basic tests with TEST macro
 * - Test fixtures with TEST_F
 * - Rich assertions
 * - Automatic test discovery
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>

// Basic tests
TEST(MathTests, Addition) {
    ASSERT_EQ(2 + 2, 4);
    ASSERT_EQ(10 + 5, 15);
}

TEST(MathTests, Subtraction) {
    ASSERT_EQ(10 - 5, 5);
    ASSERT_NE(10 - 5, 6);
}

TEST(MathTests, Multiplication) {
    ASSERT_EQ(3 * 4, 12);
    ASSERT_GT(5 * 5, 20);
}

// Floating-point tests
TEST(FloatTests, BasicComparison) {
    double a = 0.1 + 0.2;
    double b = 0.3;
    ASSERT_NEAR(a, b, 1e-10);
}

TEST(FloatTests, NumericalPrecision) {
    float x = 1.0f / 3.0f;
    float y = 0.333333f;
    ASSERT_FLOAT_EQ(x, y);
}

TEST(FloatTests, DoubleComparison) {
    double pi = 3.141592653589793;
    double approx_pi = std::acos(-1.0);
    ASSERT_DOUBLE_EQ(pi, approx_pi);
}

// Array tests
TEST(ArrayTests, CompareArrays) {
    double expected[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double actual[] = {1.0, 2.0, 3.0, 4.0, 5.0};
    ASSERT_ARRAY_NEAR(expected, actual, 5, 1e-10);
}

TEST(ArrayTests, ULPComparison) {
    double a = 1.0;
    double b = 1.0 + std::numeric_limits<double>::epsilon();
    ASSERT_ULP_NEAR(a, b, 2);
}

// Test fixture example
class VectorFixture : public hala::test::TestCase {
protected:
    void SetUp() override {
        vec.push_back(1);
        vec.push_back(2);
        vec.push_back(3);
    }

    void TearDown() override {
        vec.clear();
    }

    std::vector<int> vec;
};

TEST_F(VectorFixture, Size) {
    ASSERT_EQ(vec.size(), 3);
}

TEST_F(VectorFixture, Elements) {
    ASSERT_EQ(vec[0], 1);
    ASSERT_EQ(vec[1], 2);
    ASSERT_EQ(vec[2], 3);
}

TEST_F(VectorFixture, PushBack) {
    vec.push_back(4);
    ASSERT_EQ(vec.size(), 4);
    ASSERT_EQ(vec[3], 4);
}

// Comparison tests
TEST(ComparisonTests, LessThan) {
    ASSERT_LT(5, 10);
    ASSERT_LE(5, 5);
    ASSERT_LE(5, 10);
}

TEST(ComparisonTests, GreaterThan) {
    ASSERT_GT(10, 5);
    ASSERT_GE(10, 10);
    ASSERT_GE(10, 5);
}

// Pointer tests
TEST(PointerTests, NullCheck) {
    int* ptr = nullptr;
    ASSERT_NULL(ptr);

    int value = 42;
    ptr = &value;
    ASSERT_NOT_NULL(ptr);
}

// Boolean tests
TEST(BooleanTests, TrueFalse) {
    ASSERT_TRUE(true);
    ASSERT_FALSE(false);
    ASSERT_TRUE(1 == 1);
    ASSERT_FALSE(1 == 2);
}

int main() {
    return RUN_ALL_TESTS();
}
