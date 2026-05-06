/**
 * test_sparse_matrix.cpp - 稀疏矩阵测试
 * 测试稀疏矩阵格式转换、存储、求解器
 */
#include "hala_test_framework.hpp"
#include "hala_numerical_test.hpp"
#include <vector>
#include <map>

// COO格式（坐标格式）
struct COOMatrix {
    std::vector<int> rows;
    std::vector<int> cols;
    std::vector<double> vals;
    int nrows, ncols;
};

// CSR格式（压缩稀疏行）
struct CSRMatrix {
    std::vector<int> row_ptr;
    std::vector<int> col_idx;
    std::vector<double> vals;
    int nrows, ncols;
};

TEST(SparseMatrix, COOCreation) {
    COOMatrix mat;
    mat.nrows = 3;
    mat.ncols = 3;

    // 创建稀疏矩阵
    // [1 0 2]
    // [0 3 0]
    // [4 0 5]
    mat.rows = {0, 0, 1, 2, 2};
    mat.cols = {0, 2, 1, 0, 2};
    mat.vals = {1.0, 2.0, 3.0, 4.0, 5.0};

    ASSERT_EQ(mat.rows.size(), 5);
    ASSERT_EQ(mat.cols.size(), 5);
    ASSERT_EQ(mat.vals.size(), 5);
}

TEST(SparseMatrix, COOToCSRConversion) {
    COOMatrix coo;
    coo.nrows = 3;
    coo.ncols = 3;
    coo.rows = {0, 0, 1, 2, 2};
    coo.cols = {0, 2, 1, 0, 2};
    coo.vals = {1.0, 2.0, 3.0, 4.0, 5.0};

    CSRMatrix csr;
    csr.nrows = coo.nrows;
    csr.ncols = coo.ncols;
    csr.row_ptr.resize(coo.nrows + 1, 0);

    // 计算每行的非零元素数量
    for (size_t i = 0; i < coo.rows.size(); i++) {
        csr.row_ptr[coo.rows[i] + 1]++;
    }

    // 累加得到行指针
    for (int i = 0; i < coo.nrows; i++) {
        csr.row_ptr[i + 1] += csr.row_ptr[i];
    }

    ASSERT_EQ(csr.row_ptr[0], 0);
    ASSERT_EQ(csr.row_ptr[1], 2);
    ASSERT_EQ(csr.row_ptr[2], 3);
    ASSERT_EQ(csr.row_ptr[3], 5);
}

TEST(SparseMatrix, SparseMatrixVectorMultiply) {
    // 稀疏矩阵-向量乘法
    CSRMatrix A;
    A.nrows = 3;
    A.ncols = 3;
    A.row_ptr = {0, 2, 3, 5};
    A.col_idx = {0, 2, 1, 0, 2};
    A.vals = {1.0, 2.0, 3.0, 4.0, 5.0};

    std::vector<double> x = {1.0, 2.0, 3.0};
    std::vector<double> y(3, 0.0);

    for (int i = 0; i < A.nrows; i++) {
        for (int j = A.row_ptr[i]; j < A.row_ptr[i + 1]; j++) {
            y[i] += A.vals[j] * x[A.col_idx[j]];
        }
    }

    ASSERT_DOUBLE_EQ(y[0], 7.0);   // 1*1 + 2*3 = 7
    ASSERT_DOUBLE_EQ(y[1], 6.0);   // 3*2 = 6
    ASSERT_DOUBLE_EQ(y[2], 19.0);  // 4*1 + 5*3 = 19
}

TEST(SparseMatrix, SparseMatrixTranspose) {
    COOMatrix A;
    A.nrows = 2;
    A.ncols = 3;
    A.rows = {0, 0, 1};
    A.cols = {0, 2, 1};
    A.vals = {1.0, 2.0, 3.0};

    COOMatrix AT;
    AT.nrows = A.ncols;
    AT.ncols = A.nrows;

    for (size_t i = 0; i < A.rows.size(); i++) {
        AT.rows.push_back(A.cols[i]);
        AT.cols.push_back(A.rows[i]);
        AT.vals.push_back(A.vals[i]);
    }

    ASSERT_EQ(AT.nrows, 3);
    ASSERT_EQ(AT.ncols, 2);
    ASSERT_EQ(AT.rows.size(), 3);
}

TEST(SparseMatrix, SparseMatrixAddition) {
    // 使用map存储稀疏矩阵
    std::map<std::pair<int, int>, double> A, B, C;

    A[{0, 0}] = 1.0;
    A[{0, 2}] = 2.0;
    B[{0, 0}] = 3.0;
    B[{1, 1}] = 4.0;

    // C = A + B
    for (auto& p : A) C[p.first] += p.second;
    for (auto& p : B) C[p.first] += p.second;

    ASSERT_DOUBLE_EQ(C[{0, 0}], 4.0);
    ASSERT_DOUBLE_EQ(C[{0, 2}], 2.0);
    ASSERT_DOUBLE_EQ(C[{1, 1}], 4.0);
}

TEST(SparseMatrix, DiagonalMatrix) {
    // 对角矩阵的稀疏表示
    CSRMatrix D;
    D.nrows = 4;
    D.ncols = 4;
    D.row_ptr = {0, 1, 2, 3, 4};
    D.col_idx = {0, 1, 2, 3};
    D.vals = {1.0, 2.0, 3.0, 4.0};

    // 验证每行只有一个元素
    for (int i = 0; i < D.nrows; i++) {
        ASSERT_EQ(D.row_ptr[i + 1] - D.row_ptr[i], 1);
    }
}

TEST(SparseMatrix, IdentityMatrix) {
    // 单位矩阵
    CSRMatrix I;
    I.nrows = 3;
    I.ncols = 3;
    I.row_ptr = {0, 1, 2, 3};
    I.col_idx = {0, 1, 2};
    I.vals = {1.0, 1.0, 1.0};

    std::vector<double> x = {5.0, 6.0, 7.0};
    std::vector<double> y(3, 0.0);

    for (int i = 0; i < I.nrows; i++) {
        for (int j = I.row_ptr[i]; j < I.row_ptr[i + 1]; j++) {
            y[i] += I.vals[j] * x[I.col_idx[j]];
        }
    }

    // I * x = x
    ASSERT_DOUBLE_EQ(y[0], x[0]);
    ASSERT_DOUBLE_EQ(y[1], x[1]);
    ASSERT_DOUBLE_EQ(y[2], x[2]);
}

TEST(SparseMatrix, SparsityPattern) {
    COOMatrix mat;
    mat.nrows = 100;
    mat.ncols = 100;

    // 创建三对角矩阵
    for (int i = 0; i < 100; i++) {
        mat.rows.push_back(i);
        mat.cols.push_back(i);
        mat.vals.push_back(2.0);

        if (i > 0) {
            mat.rows.push_back(i);
            mat.cols.push_back(i - 1);
            mat.vals.push_back(-1.0);
        }

        if (i < 99) {
            mat.rows.push_back(i);
            mat.cols.push_back(i + 1);
            mat.vals.push_back(-1.0);
        }
    }

    // 三对角矩阵应该有 3*100 - 2 = 298 个非零元素
    ASSERT_EQ(mat.vals.size(), 298);
}

TEST(SparseMatrix, EmptySparseMatrix) {
    CSRMatrix empty;
    empty.nrows = 5;
    empty.ncols = 5;
    empty.row_ptr = {0, 0, 0, 0, 0, 0};

    ASSERT_EQ(empty.col_idx.size(), 0);
    ASSERT_EQ(empty.vals.size(), 0);
}

int main() {
    return RUN_ALL_TESTS();
}
