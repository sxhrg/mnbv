// tests/test_sparse_matrix.cpp - 稀疏结构桥接测试
#include "test_framework.h"
#include "hola/core/sparse_matrix.h"
#include <cmath>
#include <vector>
#include <utility>

using namespace hola::math;

// ============================================================================
// from_triplets 构建正确性
// ============================================================================

TEST(sparse_from_triplets_basic) {
    // 3x3 矩阵:
    // [1 0 2]
    // [0 3 0]
    // [4 0 5]
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 2, 2.0},
        {1, 1, 3.0},
        {2, 0, 4.0}, {2, 2, 5.0}
    };
    auto m = SparseMatrix::from_triplets(3, 3, trips);

    ASSERT_EQ(m.rows(), 3);
    ASSERT_EQ(m.cols(), 3);
    ASSERT_EQ(m.nnz(), 5);
    ASSERT_NEAR(m.get(0, 0), 1.0, 1e-15);
    ASSERT_NEAR(m.get(0, 2), 2.0, 1e-15);
    ASSERT_NEAR(m.get(1, 1), 3.0, 1e-15);
    ASSERT_NEAR(m.get(2, 0), 4.0, 1e-15);
    ASSERT_NEAR(m.get(2, 2), 5.0, 1e-15);
    return true;
}

// ============================================================================
// 重复位置三元组求和
// ============================================================================

TEST(sparse_duplicate_triplets_sum) {
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 0, 2.0}, {0, 0, 3.0},
        {1, 1, 10.0}, {1, 1, -4.0}
    };
    auto m = SparseMatrix::from_triplets(2, 2, trips);

    ASSERT_NEAR(m.get(0, 0), 6.0, 1e-15);
    ASSERT_NEAR(m.get(1, 1), 6.0, 1e-15);
    ASSERT_EQ(m.nnz(), 2);
    return true;
}

// ============================================================================
// get 访问（存在/不存在）
// ============================================================================

TEST(sparse_get_existing_and_missing) {
    Triplet trips[] = {{0, 1, 7.0}, {2, 3, 9.0}};
    auto m = SparseMatrix::from_triplets(4, 4, trips);

    ASSERT_NEAR(m.get(0, 1), 7.0, 1e-15);
    ASSERT_NEAR(m.get(2, 3), 9.0, 1e-15);
    // 不存在的位置返回0
    ASSERT_NEAR(m.get(0, 0), 0.0, 1e-15);
    ASSERT_NEAR(m.get(1, 1), 0.0, 1e-15);
    ASSERT_NEAR(m.get(3, 3), 0.0, 1e-15);
    // 越界返回0
    ASSERT_NEAR(m.get(-1, 0), 0.0, 1e-15);
    ASSERT_NEAR(m.get(0, 4), 0.0, 1e-15);
    return true;
}

// ============================================================================
// mul_vec 正确性（与稠密乘法对比）
// ============================================================================

TEST(sparse_mul_vec) {
    // [1 2]   [3]   [1*3+2*4]   [11]
    // [3 4] * [4] = [3*3+4*4] = [25]
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 1, 2.0},
        {1, 0, 3.0}, {1, 1, 4.0}
    };
    auto m = SparseMatrix::from_triplets(2, 2, trips);
    std::vector<f64> x = {3.0, 4.0};
    auto y = m.mul_vec(x);

    ASSERT_EQ(static_cast<int>(y.size()), 2);
    ASSERT_NEAR(y[0], 11.0, 1e-15);
    ASSERT_NEAR(y[1], 25.0, 1e-15);
    return true;
}

TEST(sparse_mul_vec_nonsquare) {
    // 2x3 矩阵:
    // [1 0 2]   [1]   [1+4]   [5]
    // [0 3 0] * [2] = [6]   = [6]
    //            [2]
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 2, 2.0},
        {1, 1, 3.0}
    };
    auto m = SparseMatrix::from_triplets(2, 3, trips);
    std::vector<f64> x = {1.0, 2.0, 2.0};
    auto y = m.mul_vec(x);

    ASSERT_EQ(static_cast<int>(y.size()), 2);
    ASSERT_NEAR(y[0], 5.0, 1e-15);
    ASSERT_NEAR(y[1], 6.0, 1e-15);
    return true;
}

// ============================================================================
// transpose 正确性
// ============================================================================

TEST(sparse_transpose) {
    // [1 2]T   [1 3]
    // [3 4]  = [2 4]
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 1, 2.0},
        {1, 0, 3.0}, {1, 1, 4.0}
    };
    auto m = SparseMatrix::from_triplets(2, 2, trips);
    auto t = m.transpose();

    ASSERT_EQ(t.rows(), 2);
    ASSERT_EQ(t.cols(), 2);
    ASSERT_NEAR(t.get(0, 0), 1.0, 1e-15);
    ASSERT_NEAR(t.get(0, 1), 3.0, 1e-15);
    ASSERT_NEAR(t.get(1, 0), 2.0, 1e-15);
    ASSERT_NEAR(t.get(1, 1), 4.0, 1e-15);
    return true;
}

TEST(sparse_transpose_nonsquare) {
    // 2x3 -> 3x2
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 2, 2.0},
        {1, 1, 3.0}
    };
    auto m = SparseMatrix::from_triplets(2, 3, trips);
    auto t = m.transpose();

    ASSERT_EQ(t.rows(), 3);
    ASSERT_EQ(t.cols(), 2);
    ASSERT_NEAR(t.get(0, 0), 1.0, 1e-15);
    ASSERT_NEAR(t.get(2, 0), 2.0, 1e-15);
    ASSERT_NEAR(t.get(1, 1), 3.0, 1e-15);
    ASSERT_NEAR(t.get(0, 1), 0.0, 1e-15);
    return true;
}

// ============================================================================
// add 正确性
// ============================================================================

TEST(sparse_add) {
    Triplet ta[] = {{0, 0, 1.0}, {0, 1, 2.0}, {1, 1, 3.0}};
    Triplet tb[] = {{0, 0, 10.0}, {1, 0, 20.0}, {1, 1, -3.0}};
    auto a = SparseMatrix::from_triplets(2, 2, ta);
    auto b = SparseMatrix::from_triplets(2, 2, tb);
    auto c = a.add(b);

    ASSERT_NEAR(c.get(0, 0), 11.0, 1e-15);
    ASSERT_NEAR(c.get(0, 1), 2.0, 1e-15);
    ASSERT_NEAR(c.get(1, 0), 20.0, 1e-15);
    // 3 + (-3) = 0, 应被消除
    ASSERT_NEAR(c.get(1, 1), 0.0, 1e-15);
    return true;
}

// ============================================================================
// scale 正确性
// ============================================================================

TEST(sparse_scale) {
    Triplet trips[] = {{0, 0, 2.0}, {0, 1, -3.0}, {1, 1, 4.0}};
    auto m = SparseMatrix::from_triplets(2, 2, trips);
    auto s = m.scale(0.5);

    ASSERT_NEAR(s.get(0, 0), 1.0, 1e-15);
    ASSERT_NEAR(s.get(0, 1), -1.5, 1e-15);
    ASSERT_NEAR(s.get(1, 1), 2.0, 1e-15);
    ASSERT_EQ(s.nnz(), 3);
    return true;
}

// ============================================================================
// diagonal 提取
// ============================================================================

TEST(sparse_diagonal) {
    Triplet trips[] = {
        {0, 0, 5.0}, {0, 1, 1.0},
        {1, 0, 2.0}, {1, 1, 7.0},
        {2, 2, 9.0}
    };
    auto m = SparseMatrix::from_triplets(3, 3, trips);
    auto d = m.diagonal();

    ASSERT_EQ(static_cast<int>(d.size()), 3);
    ASSERT_NEAR(d[0], 5.0, 1e-15);
    ASSERT_NEAR(d[1], 7.0, 1e-15);
    ASSERT_NEAR(d[2], 9.0, 1e-15);
    return true;
}

TEST(sparse_diagonal_nonsquare) {
    // 2x3 矩阵，对角线长度 = min(2,3) = 2
    Triplet trips[] = {{0, 0, 3.0}, {1, 1, 6.0}, {1, 2, 9.0}};
    auto m = SparseMatrix::from_triplets(2, 3, trips);
    auto d = m.diagonal();

    ASSERT_EQ(static_cast<int>(d.size()), 2);
    ASSERT_NEAR(d[0], 3.0, 1e-15);
    ASSERT_NEAR(d[1], 6.0, 1e-15);
    return true;
}

// ============================================================================
// row 迭代
// ============================================================================

TEST(sparse_row_iteration) {
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 2, 2.0}, {0, 4, 3.0},
        {1, 1, 4.0},
        {2, 3, 5.0}
    };
    auto m = SparseMatrix::from_triplets(3, 5, trips);

    // 行0: 3个非零元素
    auto* b0 = m.row_begin(0);
    auto* e0 = m.row_end(0);
    ASSERT_EQ(static_cast<int>(e0 - b0), 3);
    ASSERT_EQ(b0[0].col, 0);
    ASSERT_NEAR(b0[0].value, 1.0, 1e-15);
    ASSERT_EQ(b0[1].col, 2);
    ASSERT_NEAR(b0[1].value, 2.0, 1e-15);
    ASSERT_EQ(b0[2].col, 4);
    ASSERT_NEAR(b0[2].value, 3.0, 1e-15);

    // 行1: 1个非零元素
    auto* b1 = m.row_begin(1);
    auto* e1 = m.row_end(1);
    ASSERT_EQ(static_cast<int>(e1 - b1), 1);
    ASSERT_EQ(b1[0].col, 1);
    ASSERT_NEAR(b1[0].value, 4.0, 1e-15);

    // 行2: 1个非零元素
    auto* b2 = m.row_begin(2);
    auto* e2 = m.row_end(2);
    ASSERT_EQ(static_cast<int>(e2 - b2), 1);
    ASSERT_EQ(b2[0].col, 3);
    return true;
}

// ============================================================================
// to_dense / to_triplets 往返
// ============================================================================

TEST(sparse_to_dense) {
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 1, 2.0},
        {1, 0, 3.0}, {1, 1, 4.0}
    };
    auto m = SparseMatrix::from_triplets(2, 2, trips);
    auto dense = m.to_dense();

    ASSERT_EQ(static_cast<int>(dense.size()), 2);
    ASSERT_EQ(static_cast<int>(dense[0].size()), 2);
    ASSERT_NEAR(dense[0][0], 1.0, 1e-15);
    ASSERT_NEAR(dense[0][1], 2.0, 1e-15);
    ASSERT_NEAR(dense[1][0], 3.0, 1e-15);
    ASSERT_NEAR(dense[1][1], 4.0, 1e-15);
    return true;
}

TEST(sparse_roundtrip_triplets) {
    Triplet trips[] = {
        {0, 0, 1.0}, {0, 2, 2.0},
        {1, 1, 3.0},
        {2, 0, 4.0}, {2, 2, 5.0}
    };
    auto m = SparseMatrix::from_triplets(3, 3, trips);
    auto out = m.to_triplets();

    ASSERT_EQ(static_cast<int>(out.size()), 5);
    // 重建并验证
    auto m2 = SparseMatrix::from_triplets(3, 3, out);
    ASSERT_NEAR(m2.get(0, 0), 1.0, 1e-15);
    ASSERT_NEAR(m2.get(0, 2), 2.0, 1e-15);
    ASSERT_NEAR(m2.get(1, 1), 3.0, 1e-15);
    ASSERT_NEAR(m2.get(2, 0), 4.0, 1e-15);
    ASSERT_NEAR(m2.get(2, 2), 5.0, 1e-15);
    return true;
}

// ============================================================================
// identity_sparse / diagonal_sparse 辅助函数
// ============================================================================

TEST(sparse_identity) {
    auto I = identity_sparse(4);
    ASSERT_EQ(I.rows(), 4);
    ASSERT_EQ(I.cols(), 4);
    ASSERT_EQ(I.nnz(), 4);

    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            f64 expected = (i == j) ? 1.0 : 0.0;
            ASSERT_NEAR(I.get(i, j), expected, 1e-15);
        }
    }

    // I * x = x
    std::vector<f64> x = {1.0, 2.0, 3.0, 4.0};
    auto y = I.mul_vec(x);
    for (int i = 0; i < 4; ++i) {
        ASSERT_NEAR(y[static_cast<size_t>(i)], x[static_cast<size_t>(i)], 1e-15);
    }
    return true;
}

TEST(sparse_diagonal_matrix) {
    std::vector<f64> d = {2.0, 0.0, 5.0, -1.0};
    auto D = diagonal_sparse(d);

    ASSERT_EQ(D.rows(), 4);
    ASSERT_EQ(D.cols(), 4);
    ASSERT_EQ(D.nnz(), 3); // 0.0被跳过

    ASSERT_NEAR(D.get(0, 0), 2.0, 1e-15);
    ASSERT_NEAR(D.get(1, 1), 0.0, 1e-15);
    ASSERT_NEAR(D.get(2, 2), 5.0, 1e-15);
    ASSERT_NEAR(D.get(3, 3), -1.0, 1e-15);

    // D * x
    std::vector<f64> x = {1.0, 2.0, 3.0, 4.0};
    auto y = D.mul_vec(x);
    ASSERT_NEAR(y[0], 2.0, 1e-15);
    ASSERT_NEAR(y[1], 0.0, 1e-15);
    ASSERT_NEAR(y[2], 15.0, 1e-15);
    ASSERT_NEAR(y[3], -4.0, 1e-15);
    return true;
}

// ============================================================================
// SparseVector 基本操作
// ============================================================================

TEST(sparse_vector_basic) {
    std::vector<std::pair<i32, f64>> pairs = {{0, 1.0}, {3, 2.0}, {7, 3.0}};
    auto v = SparseVector::from_pairs(10, pairs);

    ASSERT_EQ(v.size(), 10);
    ASSERT_EQ(v.nnz(), 3);
    ASSERT_NEAR(v.get(0), 1.0, 1e-15);
    ASSERT_NEAR(v.get(3), 2.0, 1e-15);
    ASSERT_NEAR(v.get(7), 3.0, 1e-15);
    ASSERT_NEAR(v.get(1), 0.0, 1e-15);
    ASSERT_NEAR(v.get(9), 0.0, 1e-15);
    return true;
}

TEST(sparse_vector_dot_dense) {
    std::vector<std::pair<i32, f64>> pairs = {{0, 2.0}, {2, 3.0}};
    auto v = SparseVector::from_pairs(4, pairs);
    std::vector<f64> dense = {1.0, 10.0, 100.0, 1000.0};

    f64 result = v.dot(std::span<const f64>(dense));
    // 2*1 + 3*100 = 302
    ASSERT_NEAR(result, 302.0, 1e-15);
    return true;
}

TEST(sparse_vector_dot_sparse) {
    std::vector<std::pair<i32, f64>> pa = {{0, 2.0}, {2, 3.0}, {5, 4.0}};
    std::vector<std::pair<i32, f64>> pb = {{1, 10.0}, {2, 20.0}, {5, 30.0}};
    auto a = SparseVector::from_pairs(10, pa);
    auto b = SparseVector::from_pairs(10, pb);

    f64 result = a.dot(b);
    // 只有索引2和5重叠: 3*20 + 4*30 = 180
    ASSERT_NEAR(result, 180.0, 1e-15);
    return true;
}

TEST(sparse_vector_to_dense) {
    std::vector<std::pair<i32, f64>> pairs = {{1, 5.0}, {3, 7.0}};
    auto v = SparseVector::from_pairs(5, pairs);
    auto d = v.to_dense();

    ASSERT_EQ(static_cast<int>(d.size()), 5);
    ASSERT_NEAR(d[0], 0.0, 1e-15);
    ASSERT_NEAR(d[1], 5.0, 1e-15);
    ASSERT_NEAR(d[2], 0.0, 1e-15);
    ASSERT_NEAR(d[3], 7.0, 1e-15);
    ASSERT_NEAR(d[4], 0.0, 1e-15);
    return true;
}

// ============================================================================
// 空矩阵/向量边界
// ============================================================================

TEST(sparse_empty_matrix) {
    auto m = SparseMatrix::from_triplets(3, 3, {});
    ASSERT_EQ(m.rows(), 3);
    ASSERT_EQ(m.cols(), 3);
    ASSERT_EQ(m.nnz(), 0);
    ASSERT_NEAR(m.get(0, 0), 0.0, 1e-15);

    // mul_vec 应返回全零
    std::vector<f64> x = {1.0, 2.0, 3.0};
    auto y = m.mul_vec(x);
    for (int i = 0; i < 3; ++i) {
        ASSERT_NEAR(y[static_cast<size_t>(i)], 0.0, 1e-15);
    }

    // transpose 空矩阵
    auto t = m.transpose();
    ASSERT_EQ(t.rows(), 3);
    ASSERT_EQ(t.cols(), 3);
    ASSERT_EQ(t.nnz(), 0);

    // to_dense 空矩阵
    auto dense = m.to_dense();
    ASSERT_EQ(static_cast<int>(dense.size()), 3);
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            ASSERT_NEAR(dense[static_cast<size_t>(i)][static_cast<size_t>(j)], 0.0, 1e-15);
        }
    }

    // to_triplets 空矩阵
    auto trips = m.to_triplets();
    ASSERT_EQ(static_cast<int>(trips.size()), 0);
    return true;
}

TEST(sparse_empty_vector) {
    auto v = SparseVector::from_pairs(5, {});
    ASSERT_EQ(v.size(), 5);
    ASSERT_EQ(v.nnz(), 0);
    ASSERT_NEAR(v.get(0), 0.0, 1e-15);

    auto d = v.to_dense();
    ASSERT_EQ(static_cast<int>(d.size()), 5);
    for (int i = 0; i < 5; ++i) {
        ASSERT_NEAR(d[static_cast<size_t>(i)], 0.0, 1e-15);
    }
    return true;
}

// ============================================================================
// 大规模稀疏矩阵（1000x1000，稀疏度~1%）
// ============================================================================

TEST(sparse_large_scale) {
    const i32 n = 1000;
    const i32 target_nnz = n * n / 100; // 1% = 10000

    // 确定性伪随机生成三元组
    std::vector<Triplet> trips;
    trips.reserve(static_cast<size_t>(target_nnz));
    unsigned seed = 12345;
    for (i32 k = 0; k < target_nnz; ++k) {
        seed = seed * 1103515245u + 12345u;
        i32 r = static_cast<i32>((seed >> 16) % static_cast<unsigned>(n));
        seed = seed * 1103515245u + 12345u;
        i32 c = static_cast<i32>((seed >> 16) % static_cast<unsigned>(n));
        seed = seed * 1103515245u + 12345u;
        f64 v = static_cast<f64>((seed >> 16) % 1000u) / 100.0 - 5.0;
        trips.push_back({r, c, v});
    }

    auto m = SparseMatrix::from_triplets(n, n, trips);
    ASSERT_EQ(m.rows(), n);
    ASSERT_EQ(m.cols(), n);
    ASSERT_TRUE(m.nnz() > 0);
    ASSERT_TRUE(m.nnz() <= target_nnz);

    // mul_vec: 与稠密逐行计算对比
    std::vector<f64> x(static_cast<size_t>(n));
    for (i32 i = 0; i < n; ++i) {
        x[static_cast<size_t>(i)] = static_cast<f64>(i) * 0.01;
    }
    auto y = m.mul_vec(x);
    ASSERT_EQ(static_cast<int>(y.size()), n);

    // 用to_dense验证几行
    auto dense = m.to_dense();
    for (i32 row = 0; row < 5; ++row) {
        f64 expected = 0.0;
        for (i32 j = 0; j < n; ++j) {
            expected += dense[static_cast<size_t>(row)][static_cast<size_t>(j)]
                      * x[static_cast<size_t>(j)];
        }
        ASSERT_NEAR(y[static_cast<size_t>(row)], expected, 1e-8);
    }

    // transpose 往返: (A^T)^T == A
    auto t = m.transpose();
    ASSERT_EQ(t.rows(), n);
    ASSERT_EQ(t.cols(), n);
    ASSERT_EQ(t.nnz(), m.nnz());
    auto tt = t.transpose();
    ASSERT_EQ(tt.nnz(), m.nnz());
    // 抽查几个元素
    for (i32 k = 0; k < 20; ++k) {
        i32 r = (k * 47) % n;
        i32 c = (k * 73) % n;
        ASSERT_NEAR(tt.get(r, c), m.get(r, c), 1e-15);
    }

    return true;
}
