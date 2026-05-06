#include "../../csrc/numeric/blas1.h"
#include "../../csrc/numeric/reduction.h"
#include "../../csrc/tests/hala_test.h"

#include <cblas.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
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

bool nearly_equal(double lhs, double rhs, double tolerance) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void fill_adversarial_inputs(
    std::vector<double>* x,
    std::vector<double>* y
) {
    if (x == nullptr || y == nullptr) {
        return;
    }

    x->assign({
        1.0e12,
        -1.0e12,
        3.0,
        -4.0,
        5.0e-9,
        -7.0e-9,
        2.0e6,
        -2.0e6,
        0.75,
        -1.25,
        8.0,
        -13.0,
        21.0,
        -34.0,
        55.0,
        -89.0,
    });
    y->assign({
        -2.0,
        1.5,
        -3.5,
        4.25,
        -6.0,
        8.0,
        -10.0,
        12.0,
        -14.0,
        16.0,
        -18.0,
        20.0,
        -22.0,
        24.0,
        -26.0,
        28.0,
    });
}

void fill_random_inputs(
    std::mt19937_64* rng,
    std::vector<double>* x,
    std::vector<double>* y
) {
    if (rng == nullptr || x == nullptr || y == nullptr) {
        return;
    }

    std::uniform_real_distribution<double> dist(-1.0e5, 1.0e5);
    for (size_t i = 0; i < x->size(); ++i) {
        (*x)[i] = dist(*rng);
        (*y)[i] = dist(*rng);
    }
}

bool verify_blas_parity_for_dataset(
    const std::vector<double>& x_data,
    const std::vector<double>& y_data
) {
    if (x_data.size() != y_data.size()) {
        return false;
    }

    const hala_dense_vector_view_t x = make_view(x_data.data(), static_cast<int64_t>(x_data.size()));
    const hala_dense_vector_view_t y = make_view(y_data.data(), static_cast<int64_t>(y_data.size()));

    double hala_asum = 0.0;
    double hala_dot = 0.0;
    double hala_nrm2 = 0.0;

    if (hala_dense_vector_asum(&x, &hala_asum) != HALA_OK
        || hala_dense_vector_dot(&x, &y, &hala_dot) != HALA_OK
        || hala_dense_vector_nrm2(&x, &hala_nrm2) != HALA_OK) {
        return false;
    }

    const int n = static_cast<int>(x_data.size());
    const double blas_asum = cblas_dasum(n, x_data.data(), 1);
    const double blas_dot = cblas_ddot(n, x_data.data(), 1, y_data.data(), 1);
    const double blas_nrm2 = cblas_dnrm2(n, x_data.data(), 1);

    if (!nearly_equal(hala_asum, blas_asum, scaled_tolerance(blas_asum))
        || !nearly_equal(hala_dot, blas_dot, scaled_tolerance(blas_dot, 1e-11))
        || !nearly_equal(hala_nrm2, blas_nrm2, scaled_tolerance(blas_nrm2))) {
        return false;
    }

    std::vector<double> hala_copy_out(y_data.size(), 0.0);
    std::vector<double> blas_copy_out(y_data.size(), 0.0);
    const hala_dense_vector_view_mut_t hala_copy_view =
        make_mut_view(hala_copy_out.data(), static_cast<int64_t>(hala_copy_out.size()));

    if (hala_dense_vector_copy(&x, &hala_copy_view) != HALA_OK) {
        return false;
    }
    cblas_dcopy(n, x_data.data(), 1, blas_copy_out.data(), 1);
    for (size_t i = 0; i < hala_copy_out.size(); ++i) {
        if (!nearly_equal(hala_copy_out[i], blas_copy_out[i], 0.0)) {
            return false;
        }
    }

    std::vector<double> hala_scal_out = x_data;
    std::vector<double> blas_scal_out = x_data;
    const hala_dense_vector_view_mut_t hala_scal_view =
        make_mut_view(hala_scal_out.data(), static_cast<int64_t>(hala_scal_out.size()));
    const double alpha_scal = -1.125;
    if (hala_dense_vector_scal(alpha_scal, &hala_scal_view) != HALA_OK) {
        return false;
    }
    cblas_dscal(n, alpha_scal, blas_scal_out.data(), 1);
    for (size_t i = 0; i < hala_scal_out.size(); ++i) {
        if (!nearly_equal(hala_scal_out[i], blas_scal_out[i], scaled_tolerance(blas_scal_out[i]))) {
            return false;
        }
    }

    std::vector<double> hala_axpy_out = y_data;
    std::vector<double> blas_axpy_out = y_data;
    const hala_dense_vector_view_mut_t hala_axpy_view =
        make_mut_view(hala_axpy_out.data(), static_cast<int64_t>(hala_axpy_out.size()));
    const double alpha_axpy = 0.375;
    if (hala_dense_vector_axpy(alpha_axpy, &x, &hala_axpy_view) != HALA_OK) {
        return false;
    }
    cblas_daxpy(n, alpha_axpy, x_data.data(), 1, blas_axpy_out.data(), 1);
    for (size_t i = 0; i < hala_axpy_out.size(); ++i) {
        if (!nearly_equal(hala_axpy_out[i], blas_axpy_out[i], scaled_tolerance(blas_axpy_out[i], 1e-11))) {
            return false;
        }
    }

    return true;
}

}  // namespace

TEST(adversarial_blas_parity) {
    std::vector<double> x_data;
    std::vector<double> y_data;
    fill_adversarial_inputs(&x_data, &y_data);
    ASSERT_TRUE(verify_blas_parity_for_dataset(x_data, y_data));
    PASS();
}

TEST(random_blas_parity) {
    std::mt19937_64 rng(20260322ULL);
    const size_t sizes[] = {1, 16, 64, 257, 4096};

    for (size_t size : sizes) {
        std::vector<double> x_data(size);
        std::vector<double> y_data(size);
        fill_random_inputs(&rng, &x_data, &y_data);
        ASSERT_TRUE(verify_blas_parity_for_dataset(x_data, y_data));
    }

    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_trusted_blas_parity");

    RUN_TEST(adversarial_blas_parity);
    RUN_TEST(random_blas_parity);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
