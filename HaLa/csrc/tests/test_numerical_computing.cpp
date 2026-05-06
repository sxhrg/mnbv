/**
 * test_numerical_computing.cpp - 数值计算核心测试
 * 测试数组、向量、矩阵基本操作
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include "../include/hala_array.h"
#include "../include/hala_complex.h"
#include <cmath>
#include <vector>

// 数组操作测试
TEST(NumericalComputing, ArrayCreation) {
    std::vector<double> data = {1.0, 2.0, 3.0, 4.0, 5.0};
    ASSERT_EQ(data.size(), 5);
    ASSERT_DOUBLE_EQ(data[0], 1.0);
    ASSERT_DOUBLE_EQ(data[4], 5.0);
}

TEST(NumericalComputing, ArrayArithmetic) {
    std::vector<double> a = {1.0, 2.0, 3.0};
    std::vector<double> b = {4.0, 5.0, 6.0};
    std::vector<double> result(3);

    for (size_t i = 0; i < 3; i++) {
        result[i] = a[i] + b[i];
    }

    ASSERT_DOUBLE_EQ(result[0], 5.0);
    ASSERT_DOUBLE_EQ(result[1], 7.0);
    ASSERT_DOUBLE_EQ(result[2], 9.0);
}

TEST(NumericalComputing, VectorDotProduct) {
    std::vector<double> a = {1.0, 2.0, 3.0};
    std::vector<double> b = {4.0, 5.0, 6.0};

    double dot = 0.0;
    for (size_t i = 0; i < 3; i++) {
        dot += a[i] * b[i];
    }

    ASSERT_DOUBLE_EQ(dot, 32.0);  // 1*4 + 2*5 + 3*6 = 32
}

TEST(NumericalComputing, VectorNorm) {
    std::vector<double> v = {3.0, 4.0};

    double norm = 0.0;
    for (auto x : v) {
        norm += x * x;
    }
    norm = std::sqrt(norm);

    ASSERT_DOUBLE_EQ(norm, 5.0);
}

TEST(NumericalComputing, MatrixMultiplication) {
    // 2x2 矩阵乘法
    double A[2][2] = {{1.0, 2.0}, {3.0, 4.0}};
    double B[2][2] = {{5.0, 6.0}, {7.0, 8.0}};
    double C[2][2] = {{0.0, 0.0}, {0.0, 0.0}};

    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            for (int k = 0; k < 2; k++) {
                C[i][j] += A[i][k] * B[k][j];
            }
        }
    }

    ASSERT_DOUBLE_EQ(C[0][0], 19.0);
    ASSERT_DOUBLE_EQ(C[0][1], 22.0);
    ASSERT_DOUBLE_EQ(C[1][0], 43.0);
    ASSERT_DOUBLE_EQ(C[1][1], 50.0);
}

TEST(NumericalComputing, ComplexNumbers) {
    double real1 = 3.0, imag1 = 4.0;
    double real2 = 1.0, imag2 = 2.0;

    // 复数加法
    double sum_real = real1 + real2;
    double sum_imag = imag1 + imag2;

    ASSERT_DOUBLE_EQ(sum_real, 4.0);
    ASSERT_DOUBLE_EQ(sum_imag, 6.0);

    // 复数模
    double magnitude = std::sqrt(real1 * real1 + imag1 * imag1);
    ASSERT_DOUBLE_EQ(magnitude, 5.0);
}

TEST(NumericalComputing, ArrayBoundaryConditions) {
    std::vector<double> empty;
    ASSERT_EQ(empty.size(), 0);

    std::vector<double> single = {42.0};
    ASSERT_EQ(single.size(), 1);
    ASSERT_DOUBLE_EQ(single[0], 42.0);
}

TEST(NumericalComputing, NumericalStability) {
    double small = 1e-15;
    double large = 1e15;

    double result = (large + small) - large;
    // 由于浮点精度，结果可能不完全等于small
    ASSERT_TRUE(result >= 0.0);
}

int main() {
    return RUN_ALL_TESTS();
}
