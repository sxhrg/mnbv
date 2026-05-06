#include "../../csrc/numeric/blas1.h"
#include "../../csrc/numeric/simd/dispatch.h"
#include "../../csrc/tests/hala_test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

namespace {

hala_dense_vector_view_t make_view(
    const double* data,
    int64_t length,
    hala_dtype_t dtype = HALA_F64
) {
    hala_dense_vector_view_t view = {data, length, dtype};
    return view;
}

hala_dense_vector_view_mut_t make_mut_view(
    double* data,
    int64_t length,
    hala_dtype_t dtype = HALA_F64
) {
    hala_dense_vector_view_mut_t view = {data, length, dtype};
    return view;
}

double scaled_tolerance(double expected, double factor = 1e-12) {
    return std::max(1.0, std::fabs(expected)) * factor;
}

struct blas1_public_api_snapshot_t {
    hala_numeric_simd_mode_t mode;
    std::vector<double> copied;
    std::vector<double> scaled;
    std::vector<double> axpy;
};

bool capture_public_blas1_snapshot(
    hala_numeric_simd_mode_t mode,
    blas1_public_api_snapshot_t* snapshot
) {
    if (snapshot == nullptr) {
        return false;
    }

    snapshot->mode = mode;
    snapshot->copied = {0.0, 0.0, 0.0, 0.0};
    snapshot->scaled = {1.5, -2.0, 3.25, -4.5};
    snapshot->axpy = {4.0, 5.0, 6.0, 7.0};

    const double x_data[] = {1.0, -2.0, 3.5, 4.0};
    const hala_dense_vector_view_t x = make_view(x_data, 4);
    const hala_dense_vector_view_mut_t copied = make_mut_view(snapshot->copied.data(), 4);
    const hala_dense_vector_view_mut_t scaled = make_mut_view(snapshot->scaled.data(), 4);
    const hala_dense_vector_view_mut_t axpy = make_mut_view(snapshot->axpy.data(), 4);

    hala_numeric_set_simd_mode(mode);
    return hala_dense_vector_copy(&x, &copied) == HALA_OK
        && hala_dense_vector_scal(-2.0, &scaled) == HALA_OK
        && hala_dense_vector_axpy(0.5, &x, &axpy) == HALA_OK;
}

}  // namespace

TEST(copy_basic) {
    const double x_data[] = {1.0, -2.0, 3.0, -4.0};
    double y_data[] = {0.0, 0.0, 0.0, 0.0};
    const hala_dense_vector_view_t x = make_view(x_data, 4);
    const hala_dense_vector_view_mut_t y = make_mut_view(y_data, 4);

    ASSERT_EQ(hala_dense_vector_copy(&x, &y), HALA_OK);

    for (int i = 0; i < 4; ++i) {
        ASSERT_NEAR(y_data[i], x_data[i], 0.0);
    }
    PASS();
}

TEST(copy_overlap_policy) {
    double alias_data[] = {1.0, 2.0, 3.0};
    const hala_dense_vector_view_t alias_x = make_view(alias_data, 3);
    const hala_dense_vector_view_mut_t alias_y = make_mut_view(alias_data, 3);

    ASSERT_EQ(hala_dense_vector_copy(&alias_x, &alias_y), HALA_OK);
    ASSERT_NEAR(alias_data[0], 1.0, 0.0);
    ASSERT_NEAR(alias_data[1], 2.0, 0.0);
    ASSERT_NEAR(alias_data[2], 3.0, 0.0);

    double overlap_data[] = {1.0, 2.0, 3.0, 4.0};
    const hala_dense_vector_view_t overlap_x = make_view(overlap_data, 3);
    const hala_dense_vector_view_mut_t overlap_y = make_mut_view(overlap_data + 1, 3);

    ASSERT_EQ(hala_dense_vector_copy(&overlap_x, &overlap_y), HALA_ERR_INVALID_ARG);
    ASSERT_NEAR(overlap_data[0], 1.0, 0.0);
    ASSERT_NEAR(overlap_data[1], 2.0, 0.0);
    ASSERT_NEAR(overlap_data[2], 3.0, 0.0);
    ASSERT_NEAR(overlap_data[3], 4.0, 0.0);
    PASS();
}

TEST(scal_basic) {
    double data[] = {1.0, -2.0, 3.5};
    const hala_dense_vector_view_mut_t view = make_mut_view(data, 3);

    ASSERT_EQ(hala_dense_vector_scal(-2.0, &view), HALA_OK);
    ASSERT_NEAR(data[0], -2.0, 1e-12);
    ASSERT_NEAR(data[1], 4.0, 1e-12);
    ASSERT_NEAR(data[2], -7.0, 1e-12);
    PASS();
}

TEST(axpy_basic) {
    const double x_data[] = {1.0, 2.0, 3.0};
    double y_data[] = {4.0, 5.0, 6.0};
    const hala_dense_vector_view_t x = make_view(x_data, 3);
    const hala_dense_vector_view_mut_t y = make_mut_view(y_data, 3);

    ASSERT_EQ(hala_dense_vector_axpy(-0.5, &x, &y), HALA_OK);

    ASSERT_NEAR(y_data[0], 3.5, 1e-12);
    ASSERT_NEAR(y_data[1], 4.0, 1e-12);
    ASSERT_NEAR(y_data[2], 4.5, 1e-12);
    PASS();
}

TEST(singleton_ops) {
    const double x_data[] = {-2.0};
    double copy_data[] = {0.0};
    double scal_data[] = {-3.0};
    double axpy_data[] = {5.0};

    const hala_dense_vector_view_t x = make_view(x_data, 1);
    const hala_dense_vector_view_mut_t copied = make_mut_view(copy_data, 1);
    const hala_dense_vector_view_mut_t scaled = make_mut_view(scal_data, 1);
    const hala_dense_vector_view_mut_t axpy = make_mut_view(axpy_data, 1);

    ASSERT_EQ(hala_dense_vector_copy(&x, &copied), HALA_OK);
    ASSERT_NEAR(copy_data[0], -2.0, 0.0);

    ASSERT_EQ(hala_dense_vector_scal(-4.0, &scaled), HALA_OK);
    ASSERT_NEAR(scal_data[0], 12.0, 0.0);

    ASSERT_EQ(hala_dense_vector_axpy(0.5, &x, &axpy), HALA_OK);
    ASSERT_NEAR(axpy_data[0], 4.0, 0.0);
    PASS();
}

TEST(axpy_overlap_policy) {
    double alias_data[] = {1.0, 2.0, 3.0};
    const hala_dense_vector_view_t alias_x = make_view(alias_data, 3);
    const hala_dense_vector_view_mut_t alias_y = make_mut_view(alias_data, 3);

    ASSERT_EQ(hala_dense_vector_axpy(2.0, &alias_x, &alias_y), HALA_OK);
    ASSERT_NEAR(alias_data[0], 3.0, 1e-12);
    ASSERT_NEAR(alias_data[1], 6.0, 1e-12);
    ASSERT_NEAR(alias_data[2], 9.0, 1e-12);

    double overlap_data[] = {1.0, 2.0, 3.0, 4.0};
    const hala_dense_vector_view_t overlap_x = make_view(overlap_data, 3);
    const hala_dense_vector_view_mut_t overlap_y = make_mut_view(overlap_data + 1, 3);

    ASSERT_EQ(hala_dense_vector_axpy(1.0, &overlap_x, &overlap_y), HALA_ERR_INVALID_ARG);
    ASSERT_NEAR(overlap_data[0], 1.0, 0.0);
    ASSERT_NEAR(overlap_data[1], 2.0, 0.0);
    ASSERT_NEAR(overlap_data[2], 3.0, 0.0);
    ASSERT_NEAR(overlap_data[3], 4.0, 0.0);
    PASS();
}

TEST(public_api_blas1_matches_between_auto_and_force_scalar) {
    blas1_public_api_snapshot_t auto_snapshot = {};
    blas1_public_api_snapshot_t scalar_snapshot = {};

    ASSERT_TRUE(capture_public_blas1_snapshot(HALA_NUMERIC_SIMD_MODE_AUTO, &auto_snapshot));
    ASSERT_TRUE(capture_public_blas1_snapshot(HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR, &scalar_snapshot));

    for (size_t i = 0; i < auto_snapshot.copied.size(); ++i) {
        ASSERT_NEAR(auto_snapshot.copied[i], scalar_snapshot.copied[i], 0.0);
        ASSERT_NEAR(auto_snapshot.scaled[i], scalar_snapshot.scaled[i], 1e-12);
        ASSERT_NEAR(auto_snapshot.axpy[i], scalar_snapshot.axpy[i], 1e-12);
    }

    hala_numeric_set_simd_mode(HALA_NUMERIC_SIMD_MODE_AUTO);
    PASS();
}

TEST(public_api_overlap_policy_is_mode_invariant) {
    const hala_numeric_simd_mode_t modes[] = {
        HALA_NUMERIC_SIMD_MODE_AUTO,
        HALA_NUMERIC_SIMD_MODE_FORCE_SCALAR,
    };

    for (hala_numeric_simd_mode_t mode : modes) {
        hala_numeric_set_simd_mode(mode);

        double copy_overlap_data[] = {1.0, 2.0, 3.0, 4.0};
        const hala_dense_vector_view_t copy_x = make_view(copy_overlap_data, 3);
        const hala_dense_vector_view_mut_t copy_y = make_mut_view(copy_overlap_data + 1, 3);
        ASSERT_EQ(hala_dense_vector_copy(&copy_x, &copy_y), HALA_ERR_INVALID_ARG);
        ASSERT_NEAR(copy_overlap_data[0], 1.0, 0.0);
        ASSERT_NEAR(copy_overlap_data[1], 2.0, 0.0);
        ASSERT_NEAR(copy_overlap_data[2], 3.0, 0.0);
        ASSERT_NEAR(copy_overlap_data[3], 4.0, 0.0);

        double axpy_overlap_data[] = {1.0, 2.0, 3.0, 4.0};
        const hala_dense_vector_view_t axpy_x = make_view(axpy_overlap_data, 3);
        const hala_dense_vector_view_mut_t axpy_y = make_mut_view(axpy_overlap_data + 1, 3);
        ASSERT_EQ(hala_dense_vector_axpy(1.0, &axpy_x, &axpy_y), HALA_ERR_INVALID_ARG);
        ASSERT_NEAR(axpy_overlap_data[0], 1.0, 0.0);
        ASSERT_NEAR(axpy_overlap_data[1], 2.0, 0.0);
        ASSERT_NEAR(axpy_overlap_data[2], 3.0, 0.0);
        ASSERT_NEAR(axpy_overlap_data[3], 4.0, 0.0);
    }

    hala_numeric_set_simd_mode(HALA_NUMERIC_SIMD_MODE_AUTO);
    PASS();
}

TEST(empty_ops_are_noops) {
    const hala_dense_vector_view_t empty = make_view(nullptr, 0);
    const hala_dense_vector_view_mut_t empty_mut = make_mut_view(nullptr, 0);

    ASSERT_EQ(hala_dense_vector_copy(&empty, &empty_mut), HALA_OK);
    ASSERT_EQ(hala_dense_vector_scal(3.0, &empty_mut), HALA_OK);
    ASSERT_EQ(hala_dense_vector_axpy(2.0, &empty, &empty_mut), HALA_OK);
    PASS();
}

TEST(special_values_follow_ieee_arithmetic) {
    double data[] = {
        std::numeric_limits<double>::infinity(),
        -2.0,
    };
    const double x_data[] = {
        0.0,
        1.0,
    };
    double y_data[] = {1.0, 1.0};

    const hala_dense_vector_view_mut_t scal_view = make_mut_view(data, 2);
    const hala_dense_vector_view_t axpy_x = make_view(x_data, 2);
    const hala_dense_vector_view_mut_t axpy_y = make_mut_view(y_data, 2);

    ASSERT_EQ(hala_dense_vector_scal(0.0, &scal_view), HALA_OK);
    ASSERT_TRUE(std::isnan(data[0]));
    ASSERT_NEAR(data[1], 0.0, 0.0);

    ASSERT_EQ(
        hala_dense_vector_axpy(
            std::numeric_limits<double>::infinity(),
            &axpy_x,
            &axpy_y
        ),
        HALA_OK
    );
    ASSERT_TRUE(std::isnan(y_data[0]));
    ASSERT_TRUE(std::isinf(y_data[1]) && y_data[1] > 0.0);
    PASS();
}

TEST(random_oracle_checks) {
    std::mt19937_64 rng(424242ULL);
    std::uniform_real_distribution<double> dist(-1.0e4, 1.0e4);

    std::vector<double> x_data(129);
    std::vector<double> y_data(129);
    std::vector<double> y_expected(129);

    for (size_t i = 0; i < x_data.size(); ++i) {
        x_data[i] = dist(rng);
        y_data[i] = dist(rng);
    }

    const hala_dense_vector_view_t x = make_view(x_data.data(), static_cast<int64_t>(x_data.size()));
    const hala_dense_vector_view_mut_t y = make_mut_view(y_data.data(), static_cast<int64_t>(y_data.size()));

    ASSERT_EQ(hala_dense_vector_copy(&x, &y), HALA_OK);
    for (size_t i = 0; i < x_data.size(); ++i) {
        ASSERT_NEAR(y_data[i], x_data[i], 0.0);
    }

    std::memcpy(y_expected.data(), x_data.data(), sizeof(double) * x_data.size());
    const double alpha_scal = -1.25;
    ASSERT_EQ(hala_dense_vector_scal(alpha_scal, &y), HALA_OK);
    for (size_t i = 0; i < y_expected.size(); ++i) {
        y_expected[i] *= alpha_scal;
        ASSERT_NEAR(y_data[i], y_expected[i], scaled_tolerance(y_expected[i]));
    }

    for (size_t i = 0; i < y_data.size(); ++i) {
        y_data[i] = dist(rng);
        y_expected[i] = y_data[i];
    }

    const hala_dense_vector_view_mut_t y_axpy = make_mut_view(y_data.data(), static_cast<int64_t>(y_data.size()));
    const double alpha_axpy = 0.375;
    ASSERT_EQ(hala_dense_vector_axpy(alpha_axpy, &x, &y_axpy), HALA_OK);
    for (size_t i = 0; i < y_expected.size(); ++i) {
        y_expected[i] += alpha_axpy * x_data[i];
        ASSERT_NEAR(y_data[i], y_expected[i], scaled_tolerance(y_expected[i], 1e-11));
    }
    PASS();
}

TEST(error_paths) {
    const double data[] = {1.0, 2.0};
    double mutable_data[] = {0.0, 0.0};

    const hala_dense_vector_view_t valid = make_view(data, 2);
    const hala_dense_vector_view_t wrong_dtype = make_view(data, 2, HALA_F32);
    const hala_dense_vector_view_t null_data = make_view(nullptr, 2);
    const hala_dense_vector_view_t shorter = make_view(data, 1);

    const hala_dense_vector_view_mut_t valid_mut = make_mut_view(mutable_data, 2);
    const hala_dense_vector_view_mut_t wrong_dtype_mut = make_mut_view(mutable_data, 2, HALA_F32);
    const hala_dense_vector_view_mut_t null_data_mut = make_mut_view(nullptr, 2);
    const hala_dense_vector_view_mut_t shorter_mut = make_mut_view(mutable_data, 1);

    ASSERT_EQ(hala_dense_vector_copy(nullptr, &valid_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_copy(&valid, nullptr), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_copy(&wrong_dtype, &valid_mut), HALA_ERR_DTYPE);
    ASSERT_EQ(hala_dense_vector_copy(&valid, &wrong_dtype_mut), HALA_ERR_DTYPE);
    ASSERT_EQ(hala_dense_vector_copy(&null_data, &valid_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_copy(&valid, &null_data_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_copy(&shorter, &valid_mut), HALA_ERR_INVALID_ARG);

    ASSERT_EQ(hala_dense_vector_scal(2.0, nullptr), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_scal(2.0, &wrong_dtype_mut), HALA_ERR_DTYPE);
    ASSERT_EQ(hala_dense_vector_scal(2.0, &null_data_mut), HALA_ERR_NULL_PTR);

    ASSERT_EQ(hala_dense_vector_axpy(1.0, nullptr, &valid_mut), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_axpy(1.0, &valid, nullptr), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_axpy(1.0, &valid, &shorter_mut), HALA_ERR_INVALID_ARG);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_blas1");

    RUN_TEST(copy_basic);
    RUN_TEST(copy_overlap_policy);
    RUN_TEST(scal_basic);
    RUN_TEST(axpy_basic);
    RUN_TEST(singleton_ops);
    RUN_TEST(axpy_overlap_policy);
    RUN_TEST(public_api_blas1_matches_between_auto_and_force_scalar);
    RUN_TEST(public_api_overlap_policy_is_mode_invariant);
    RUN_TEST(empty_ops_are_noops);
    RUN_TEST(special_values_follow_ieee_arithmetic);
    RUN_TEST(random_oracle_checks);
    RUN_TEST(error_paths);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
