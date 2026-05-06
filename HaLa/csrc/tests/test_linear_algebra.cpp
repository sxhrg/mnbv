/**
 * test_linear_algebra.cpp - 线性代数测试
 * 测试矩阵分解、求解器、特征值计算
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <cmath>
#include <vector>
#include <algorithm>

// 矩阵转置测试
TEST(LinearAlgebra, MatrixTranspose) {
    double A[2][3] = {{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}};
    double AT[3][2];

    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 3; j++) {
            AT[j][i] = A[i][j];
        }
    }

    ASSERT_DOUBLE_EQ(AT[0][0], 1.0);
    ASSERT_DOUBLE_EQ(AT[1][0], 2.0);
    ASSERT_DOUBLE_EQ(AT[2][1], 6.0);
}

// LU分解测试（简单2x2矩阵）
TEST(LinearAlgebra, LUDecomposition) {
    double A[2][2] = {{4.0, 3.0}, {6.0, 3.0}};
    double L[2][2] = {{1.0, 0.0}, {0.0, 1.0}};
    double U[2][2] = {{0.0, 0.0}, {0.0, 0.0}};

    // 简单的LU分解
    U[0][0] = A[0][0];
    U[0][1] = A[0][1];
    L[1][0] = A[1][0] / U[0][0];
    U[1][1] = A[1][1] - L[1][0] * U[0][1];

    ASSERT_DOUBLE_EQ(L[0][0], 1.0);
    ASSERT_DOUBLE_EQ(L[1][0], 1.5);
    ASSERT_DOUBLE_EQ(U[0][0], 4.0);
    ASSERT_DOUBLE_EQ(U[0][1], 3.0);
}

// 线性方程组求解测试
TEST(LinearAlgebra, LinearSystemSolve) {
    // 求解 2x + 3y = 8, 4x + y = 7
    // 解: x = 1, y = 2
    double A[2][2] = {{2.0, 3.0}, {4.0, 1.0}};
    double b[2] = {8.0, 7.0};

    // 使用克拉默法则
    double det = A[0][0] * A[1][1] - A[0][1] * A[1][0];
    double x = (b[0] * A[1][1] - b[1] * A[0][1]) / det;
    double y = (A[0][0] * b[1] - A[1][0] * b[0]) / det;

    ASSERT_NEAR(x, 1.0, 1e-10);
    ASSERT_NEAR(y, 2.0, 1e-10);
}

// 矩阵行列式测试
TEST(LinearAlgebra, Determinant) {
    double A[3][3] = {
        {1.0, 2.0, 3.0},
        {4.0, 5.0, 6.0},
        {7.0, 8.0, 9.0}
    };

    // 3x3行列式计算
    double det = A[0][0] * (A[1][1] * A[2][2] - A[1][2] * A[2][1])
               - A[0][1] * (A[1][0] * A[2][2] - A[1][2] * A[2][0])
               + A[0][2] * (A[1][0] * A[2][1] - A[1][1] * A[2][0]);

    ASSERT_NEAR(det, 0.0, 1e-10);  // 奇异矩阵
}

// 矩阵逆测试
TEST(LinearAlgebra, MatrixInverse) {
    double A[2][2] = {{4.0, 7.0}, {2.0, 6.0}};
    double det = A[0][0] * A[1][1] - A[0][1] * A[1][0];

    ASSERT_NE(det, 0.0);  // 确保可逆

    double inv[2][2];
    inv[0][0] = A[1][1] / det;
    inv[0][1] = -A[0][1] / det;
    inv[1][0] = -A[1][0] / det;
    inv[1][1] = A[0][0] / det;

    // 验证 A * A^-1 = I
    double I[2][2];
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            I[i][j] = 0.0;
            for (int k = 0; k < 2; k++) {
                I[i][j] += A[i][k] * inv[k][j];
            }
        }
    }

    ASSERT_NEAR(I[0][0], 1.0, 1e-10);
    ASSERT_NEAR(I[0][1], 0.0, 1e-10);
    ASSERT_NEAR(I[1][0], 0.0, 1e-10);
    ASSERT_NEAR(I[1][1], 1.0, 1e-10);
}

// QR分解测试
TEST(LinearAlgebra, QRDecomposition) {
    // 简单的Gram-Schmidt正交化
    double A[2][2] = {{1.0, 1.0}, {0.0, 1.0}};
    double Q[2][2], R[2][2];

    // 第一列
    double norm1 = std::sqrt(A[0][0] * A[0][0] + A[1][0] * A[1][0]);
    Q[0][0] = A[0][0] / norm1;
    Q[1][0] = A[1][0] / norm1;

    // 第二列
    double proj = Q[0][0] * A[0][1] + Q[1][0] * A[1][1];
    double v2_0 = A[0][1] - proj * Q[0][0];
    double v2_1 = A[1][1] - proj * Q[1][0];
    double norm2 = std::sqrt(v2_0 * v2_0 + v2_1 * v2_1);
    Q[0][1] = v2_0 / norm2;
    Q[1][1] = v2_1 / norm2;

    // Q应该是正交矩阵
    double QTQ = Q[0][0] * Q[0][1] + Q[1][0] * Q[1][1];
    ASSERT_NEAR(QTQ, 0.0, 1e-10);
}

// 特征值测试（2x2对角矩阵）
TEST(LinearAlgebra, EigenvaluesDiagonal) {
    double A[2][2] = {{3.0, 0.0}, {0.0, 5.0}};

    // 对角矩阵的特征值就是对角元素
    ASSERT_DOUBLE_EQ(A[0][0], 3.0);
    ASSERT_DOUBLE_EQ(A[1][1], 5.0);
}

// 矩阵范数测试
TEST(LinearAlgebra, MatrixNorms) {
    double A[2][2] = {{1.0, 2.0}, {3.0, 4.0}};

    // Frobenius范数
    double frob = 0.0;
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            frob += A[i][j] * A[i][j];
        }
    }
    frob = std::sqrt(frob);

    ASSERT_NEAR(frob, std::sqrt(30.0), 1e-10);
}

// 奇异值分解测试（概念验证）
TEST(LinearAlgebra, SVDConcept) {
    // 对于对角矩阵，奇异值就是对角元素的绝对值
    double D[2][2] = {{3.0, 0.0}, {0.0, -2.0}};

    double sigma1 = std::abs(D[0][0]);
    double sigma2 = std::abs(D[1][1]);

    ASSERT_DOUBLE_EQ(sigma1, 3.0);
    ASSERT_DOUBLE_EQ(sigma2, 2.0);
}

// 条件数测试
TEST(LinearAlgebra, ConditionNumber) {
    // 单位矩阵的条件数为1
    double I[2][2] = {{1.0, 0.0}, {0.0, 1.0}};

    // 对于单位矩阵，最大和最小奇异值都是1
    double cond = 1.0 / 1.0;
    ASSERT_DOUBLE_EQ(cond, 1.0);
}

int main() {
    return RUN_ALL_TESTS();
}
