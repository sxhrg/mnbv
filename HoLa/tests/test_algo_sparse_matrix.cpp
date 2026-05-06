#include "test_framework.h"

#include "hola/algo/dense_matrix.h"
#include "hola/algo/matrix_io.h"
#include "hola/algo/sparse_matrix.h"

#include <vector>

using namespace hola::algo;

namespace {

DenseMatrix<f64> dense_multiply(const DenseMatrix<f64>& a, const DenseMatrix<f64>& b) {
    DenseMatrix<f64> out = DenseMatrix<f64>::zeros(a.rows(), b.cols());
    for (i64 r = 0; r < a.rows(); ++r) {
        for (i64 c = 0; c < b.cols(); ++c) {
            f64 sum = 0.0;
            for (i64 k = 0; k < a.cols(); ++k) {
                sum += a(r, k) * b(k, c);
            }
            out(r, c) = sum;
        }
    }
    return out;
}

bool dense_near(const DenseMatrix<f64>& a, const DenseMatrix<f64>& b, f64 eps) {
    if (a.rows() != b.rows() || a.cols() != b.cols()) {
        return false;
    }
    for (i64 r = 0; r < a.rows(); ++r) {
        for (i64 c = 0; c < a.cols(); ++c) {
            if (std::abs(a(r, c) - b(r, c)) > eps) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

TEST(algo_sparse_from_triplets_merges_duplicates_and_preserves_values_across_formats) {
    const std::vector<i64> rows = {0, 0, 1, 2, 2, 2};
    const std::vector<i64> cols = {0, 0, 1, 0, 2, 2};
    const std::vector<f64> vals = {1.0, 2.0, 3.0, 4.0, 5.5, -1.5};

    const auto csr = UnifiedSparseMatrix<f64>::from_triplets(
        3, 3, rows, cols, vals, SparseFormat::Csr);
    ASSERT_TRUE(csr.is_valid());
    ASSERT_TRUE(csr.is_sorted());
    ASSERT_EQ(csr.nnz(), 4);

    const auto v00 = csr.get(0, 0);
    const auto v11 = csr.get(1, 1);
    const auto v20 = csr.get(2, 0);
    const auto v22 = csr.get(2, 2);
    ASSERT_TRUE(v00.ok());
    ASSERT_TRUE(v11.ok());
    ASSERT_TRUE(v20.ok());
    ASSERT_TRUE(v22.ok());
    ASSERT_NEAR(v00.value(), 3.0, 1e-12);
    ASSERT_NEAR(v11.value(), 3.0, 1e-12);
    ASSERT_NEAR(v20.value(), 4.0, 1e-12);
    ASSERT_NEAR(v22.value(), 4.0, 1e-12);

    const auto csc = csr.to_csc();
    const auto coo = csc.to_coo();
    ASSERT_TRUE(csc.is_valid());
    ASSERT_TRUE(csc.is_sorted());
    ASSERT_TRUE(coo.is_valid());
    ASSERT_TRUE(coo.is_sorted());
    ASSERT_TRUE(dense_near(csr.to_dense(), csc.to_dense(), 1e-12));
    ASSERT_TRUE(dense_near(csr.to_dense(), coo.to_dense(), 1e-12));
    return true;
}

TEST(algo_sparse_set_updates_and_inserts_in_csr_and_csc) {
    auto csr = UnifiedSparseMatrix<f64>::zeros(3, 3, SparseFormat::Csr);
    csr.set(0, 2, 2.5);
    csr.set(1, 1, -3.0);
    csr.set(0, 2, 5.0);
    csr.set(2, 0, 7.5);

    ASSERT_TRUE(csr.is_valid());
    ASSERT_TRUE(csr.is_sorted());
    ASSERT_EQ(csr.nnz(), 3);

    const auto csr_02 = csr.get(0, 2);
    const auto csr_11 = csr.get(1, 1);
    const auto csr_20 = csr.get(2, 0);
    ASSERT_TRUE(csr_02.ok());
    ASSERT_TRUE(csr_11.ok());
    ASSERT_TRUE(csr_20.ok());
    ASSERT_NEAR(csr_02.value(), 5.0, 1e-12);
    ASSERT_NEAR(csr_11.value(), -3.0, 1e-12);
    ASSERT_NEAR(csr_20.value(), 7.5, 1e-12);

    auto csc = csr.to_csc();
    csc.set(1, 2, 9.0);
    csc.set(1, 2, 4.5);
    ASSERT_TRUE(csc.is_valid());
    ASSERT_TRUE(csc.is_sorted());
    ASSERT_EQ(csc.nnz(), 4);

    const auto csc_12 = csc.get(1, 2);
    ASSERT_TRUE(csc_12.ok());
    ASSERT_NEAR(csc_12.value(), 4.5, 1e-12);
    ASSERT_TRUE(dense_near(
        csc.to_dense(),
        UnifiedSparseMatrix<f64>::from_triplets(
            3,
            3,
            std::vector<i64>{0, 1, 1, 2},
            std::vector<i64>{2, 1, 2, 0},
            std::vector<f64>{5.0, -3.0, 4.5, 7.5},
            SparseFormat::Csr)
            .to_dense(),
        1e-12));
    return true;
}

TEST(algo_sparse_spmm_matches_dense_reference) {
    DenseMatrix<f64> lhs(3, 4, {
        1.0, 0.0, 2.0, 0.0,
        0.0, 3.0, 0.0, 4.0,
        5.0, 0.0, 6.0, 0.0
    });
    DenseMatrix<f64> rhs(4, 2, {
        1.0, 2.0,
        0.0, 3.0,
        4.0, 0.0,
        5.0, 6.0
    });

    const auto lhs_sparse = UnifiedSparseMatrix<f64>::from_dense(lhs, SparseFormat::Csr);
    const auto rhs_sparse = UnifiedSparseMatrix<f64>::from_dense(rhs, SparseFormat::Csc);
    const auto product_sparse = lhs_sparse.spmm(rhs_sparse);

    ASSERT_TRUE(product_sparse.is_valid());
    ASSERT_TRUE(product_sparse.is_sorted());
    ASSERT_TRUE(dense_near(product_sparse.to_dense(), dense_multiply(lhs, rhs), 1e-12));
    return true;
}

TEST(algo_sparse_matrix_market_roundtrip_preserves_sparse_payload) {
    const auto sparse = UnifiedSparseMatrix<f64>::from_triplets(
        4,
        4,
        std::vector<i64>{0, 0, 1, 2, 3},
        std::vector<i64>{0, 3, 1, 2, 0},
        std::vector<f64>{2.0, -1.0, 5.0, 7.0, 9.0},
        SparseFormat::Csr);

    const auto mm = MatrixMarketIO<f64>::write_sparse(sparse, "sparse bridge smoke");
    ASSERT_TRUE(mm.ok());
    ASSERT_TRUE(mm.value().find("%%MatrixMarket matrix coordinate double general") == 0);

    const auto roundtrip = MatrixMarketIO<f64>::read_sparse(mm.value());
    ASSERT_TRUE(roundtrip.ok());
    ASSERT_TRUE(roundtrip.value().is_valid());
    ASSERT_TRUE(dense_near(roundtrip.value().to_dense(), sparse.to_dense(), 1e-12));
    return true;
}
