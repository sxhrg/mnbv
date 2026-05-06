#include "../../csrc/numeric/reduction.h"
#include "../../csrc/tests/hala_test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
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

double scaled_tolerance(long double expected, double factor = 1e-12) {
    const long double magnitude = std::max(1.0L, std::fabs(expected));
    return static_cast<double>(magnitude * static_cast<long double>(factor));
}

}  // namespace

TEST(empty_vector_returns_zero) {
    const hala_dense_vector_view_t empty = make_view(nullptr, 0);
    double value = -1.0;

    ASSERT_EQ(hala_dense_vector_sum(&empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);

    ASSERT_EQ(hala_dense_vector_asum(&empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);

    ASSERT_EQ(hala_dense_vector_nrm2(&empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);

    ASSERT_EQ(hala_dense_vector_dot(&empty, &empty, &value), HALA_OK);
    ASSERT_NEAR(value, 0.0, 0.0);
    PASS();
}

TEST(fixed_small_values) {
    const double x_data[] = {1.0, -2.0, 3.5, 4.5};
    const double y_data[] = {2.0, 1.0, -1.0, 0.5};
    const hala_dense_vector_view_t x = make_view(x_data, 4);
    const hala_dense_vector_view_t y = make_view(y_data, 4);
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(&x, &value), HALA_OK);
    ASSERT_NEAR(value, 7.0, 1e-12);

    ASSERT_EQ(hala_dense_vector_asum(&x, &value), HALA_OK);
    ASSERT_NEAR(value, 11.0, 1e-12);

    ASSERT_EQ(hala_dense_vector_nrm2(&x, &value), HALA_OK);
    ASSERT_NEAR(value, std::sqrt(37.5), 1e-12);

    ASSERT_EQ(hala_dense_vector_dot(&x, &y, &value), HALA_OK);
    ASSERT_NEAR(value, -1.25, 1e-12);
    PASS();
}

TEST(singleton_values) {
    const double x_data[] = {-3.5};
    const double y_data[] = {2.0};
    const hala_dense_vector_view_t x = make_view(x_data, 1);
    const hala_dense_vector_view_t y = make_view(y_data, 1);
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(&x, &value), HALA_OK);
    ASSERT_NEAR(value, -3.5, 0.0);

    ASSERT_EQ(hala_dense_vector_asum(&x, &value), HALA_OK);
    ASSERT_NEAR(value, 3.5, 0.0);

    ASSERT_EQ(hala_dense_vector_nrm2(&x, &value), HALA_OK);
    ASSERT_NEAR(value, 3.5, 0.0);

    ASSERT_EQ(hala_dense_vector_dot(&x, &y, &value), HALA_OK);
    ASSERT_NEAR(value, -7.0, 0.0);
    PASS();
}

TEST(compensated_sum_and_dot) {
    const double x_data[] = {1.0e16, 1.0, -1.0e16, 3.0};
    const double ones[] = {1.0, 1.0, 1.0, 1.0};
    const hala_dense_vector_view_t x = make_view(x_data, 4);
    const hala_dense_vector_view_t y = make_view(ones, 4);
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(&x, &value), HALA_OK);
    ASSERT_NEAR(value, 4.0, 0.0);

    ASSERT_EQ(hala_dense_vector_dot(&x, &y, &value), HALA_OK);
    ASSERT_NEAR(value, 4.0, 0.0);
    PASS();
}

TEST(stable_nrm2_large_magnitude) {
    const double data[] = {1.0e200, 3.0, 4.0};
    const hala_dense_vector_view_t view = make_view(data, 3);
    const long double expected = std::sqrt(
        (1.0e200L * 1.0e200L) + (3.0L * 3.0L) + (4.0L * 4.0L)
    );
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_nrm2(&view, &value), HALA_OK);
    ASSERT_TRUE(std::isfinite(value));
    ASSERT_NEAR(value / static_cast<double>(expected), 1.0, 1e-12);
    PASS();
}

TEST(nan_and_inf_semantics) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const double neg_inf = -std::numeric_limits<double>::infinity();

    double sum_nan_data[] = {1.0, nan, 2.0};
    double sum_inf_data[] = {1.0, inf, 2.0};
    double sum_mixed_inf_data[] = {inf, neg_inf};
    double asum_inf_data[] = {-3.0, neg_inf};
    double dot_nan_x[] = {0.0, 1.0};
    double dot_nan_y[] = {inf, 1.0};
    double norm_inf_data[] = {2.0, neg_inf};
    double norm_nan_data[] = {2.0, nan};

    const hala_dense_vector_view_t sum_nan = make_view(sum_nan_data, 3);
    const hala_dense_vector_view_t sum_inf = make_view(sum_inf_data, 3);
    const hala_dense_vector_view_t sum_mixed_inf = make_view(sum_mixed_inf_data, 2);
    const hala_dense_vector_view_t asum_inf = make_view(asum_inf_data, 2);
    const hala_dense_vector_view_t dot_x = make_view(dot_nan_x, 2);
    const hala_dense_vector_view_t dot_y = make_view(dot_nan_y, 2);
    const hala_dense_vector_view_t norm_inf = make_view(norm_inf_data, 2);
    const hala_dense_vector_view_t norm_nan = make_view(norm_nan_data, 2);
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(&sum_nan, &value), HALA_OK);
    ASSERT_TRUE(std::isnan(value));

    ASSERT_EQ(hala_dense_vector_sum(&sum_inf, &value), HALA_OK);
    ASSERT_TRUE(std::isinf(value) && value > 0.0);

    ASSERT_EQ(hala_dense_vector_sum(&sum_mixed_inf, &value), HALA_OK);
    ASSERT_TRUE(std::isnan(value));

    ASSERT_EQ(hala_dense_vector_asum(&asum_inf, &value), HALA_OK);
    ASSERT_TRUE(std::isinf(value) && value > 0.0);

    ASSERT_EQ(hala_dense_vector_dot(&dot_x, &dot_y, &value), HALA_OK);
    ASSERT_TRUE(std::isnan(value));

    ASSERT_EQ(hala_dense_vector_nrm2(&norm_inf, &value), HALA_OK);
    ASSERT_TRUE(std::isinf(value) && value > 0.0);

    ASSERT_EQ(hala_dense_vector_nrm2(&norm_nan, &value), HALA_OK);
    ASSERT_TRUE(std::isnan(value));
    PASS();
}

TEST(random_oracle_checks) {
    std::mt19937_64 rng(123456789ULL);
    std::uniform_real_distribution<double> dist(-1.0e6, 1.0e6);
    std::vector<double> x_data(257);
    std::vector<double> y_data(257);

    for (size_t i = 0; i < x_data.size(); ++i) {
        x_data[i] = dist(rng);
        y_data[i] = dist(rng);
    }

    const hala_dense_vector_view_t x = make_view(x_data.data(), static_cast<int64_t>(x_data.size()));
    const hala_dense_vector_view_t y = make_view(y_data.data(), static_cast<int64_t>(y_data.size()));

    long double sum_expected = 0.0L;
    long double asum_expected = 0.0L;
    long double dot_expected = 0.0L;
    long double nrm2_expected = 0.0L;
    for (size_t i = 0; i < x_data.size(); ++i) {
        const long double x_value = static_cast<long double>(x_data[i]);
        const long double y_value = static_cast<long double>(y_data[i]);
        sum_expected += x_value;
        asum_expected += std::fabs(x_value);
        dot_expected += x_value * y_value;
        nrm2_expected += x_value * x_value;
    }
    nrm2_expected = std::sqrt(nrm2_expected);

    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(&x, &value), HALA_OK);
    ASSERT_NEAR(value, static_cast<double>(sum_expected), scaled_tolerance(sum_expected));

    ASSERT_EQ(hala_dense_vector_asum(&x, &value), HALA_OK);
    ASSERT_NEAR(value, static_cast<double>(asum_expected), scaled_tolerance(asum_expected));

    ASSERT_EQ(hala_dense_vector_dot(&x, &y, &value), HALA_OK);
    ASSERT_NEAR(value, static_cast<double>(dot_expected), scaled_tolerance(dot_expected, 1e-11));

    ASSERT_EQ(hala_dense_vector_nrm2(&x, &value), HALA_OK);
    ASSERT_NEAR(value, static_cast<double>(nrm2_expected), scaled_tolerance(nrm2_expected, 1e-12));
    PASS();
}

TEST(error_paths) {
    const double data[] = {1.0, 2.0};
    const hala_dense_vector_view_t valid = make_view(data, 2);
    const hala_dense_vector_view_t wrong_dtype = make_view(data, 2, HALA_F32);
    const hala_dense_vector_view_t null_data = make_view(nullptr, 2);
    const hala_dense_vector_view_t negative_length = make_view(data, -1);
    const hala_dense_vector_view_t shorter = make_view(data, 1);
    double value = 0.0;

    ASSERT_EQ(hala_dense_vector_sum(nullptr, &value), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_sum(&valid, nullptr), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_sum(&wrong_dtype, &value), HALA_ERR_DTYPE);
    ASSERT_EQ(hala_dense_vector_sum(&null_data, &value), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_dense_vector_sum(&negative_length, &value), HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_dense_vector_dot(&valid, &shorter, &value), HALA_ERR_INVALID_ARG);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_reduction");

    RUN_TEST(empty_vector_returns_zero);
    RUN_TEST(fixed_small_values);
    RUN_TEST(singleton_values);
    RUN_TEST(compensated_sum_and_dot);
    RUN_TEST(stable_nrm2_large_magnitude);
    RUN_TEST(nan_and_inf_semantics);
    RUN_TEST(random_oracle_checks);
    RUN_TEST(error_paths);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
