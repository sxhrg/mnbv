/**
 * test_special.cpp - Tests for hala_special
 */
#include "hala_test.h"
#include "hala.h"
#include "hala_special.h"
#include "hala_special_ext.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

TEST(gamma_integers) {
    /* gamma(n) = (n-1)! for positive integers */
    ASSERT_NEAR(hala_gamma(1.0), 1.0, 1e-12);
    ASSERT_NEAR(hala_gamma(2.0), 1.0, 1e-12);
    ASSERT_NEAR(hala_gamma(3.0), 2.0, 1e-12);
    ASSERT_NEAR(hala_gamma(4.0), 6.0, 1e-12);
    ASSERT_NEAR(hala_gamma(5.0), 24.0, 1e-10);
    ASSERT_NEAR(hala_gamma(6.0), 120.0, 1e-8);
    PASS();
}

TEST(gamma_half) {
    /* gamma(0.5) = sqrt(pi) */
    ASSERT_NEAR(hala_gamma(0.5), sqrt(M_PI), 1e-10);
    PASS();
}

TEST(lgamma_basic) {
    ASSERT_NEAR(hala_lgamma(1.0), 0.0, 1e-12);
    ASSERT_NEAR(hala_lgamma(2.0), 0.0, 1e-12);
    ASSERT_NEAR(exp(hala_lgamma(5.0)), 24.0, 1e-8);
    PASS();
}

TEST(beta_function) {
    /* beta(a,b) = gamma(a)*gamma(b)/gamma(a+b) */
    double b = hala_beta(2.0, 3.0);
    double expected = hala_gamma(2.0) * hala_gamma(3.0) / hala_gamma(5.0);
    ASSERT_NEAR(b, expected, 1e-10);
    PASS();
}

TEST(erf_values) {
    ASSERT_NEAR(hala_erf(0.0), 0.0, 1e-15);
    ASSERT_NEAR(hala_erf(1.0), 0.8427007929497149, 1e-10);
    ASSERT_NEAR(hala_erf(-1.0), -0.8427007929497149, 1e-10);
    /* erf(inf) -> 1 */
    ASSERT_NEAR(hala_erf(5.0), 1.0, 1e-10);
    PASS();
}

TEST(erfc_values) {
    ASSERT_NEAR(hala_erfc(0.0), 1.0, 1e-15);
    ASSERT_NEAR(hala_erfc(1.0), 1.0 - 0.8427007929497149, 1e-10);
    PASS();
}

TEST(erfinv_roundtrip) {
    /* erfinv(erf(x)) should return x */
    double vals[] = {0.0, 0.1, 0.5, 0.9, -0.3, -0.8};
    for (int i = 0; i < 6; i++) {
        double x = vals[i];
        double y = hala_erfinv(hala_erf(x));
        ASSERT_NEAR(y, x, 1e-6);
    }
    PASS();
}

TEST(bessel_j0) {
    /* J0(0) = 1 */
    ASSERT_NEAR(hala_j0(0.0), 1.0, 1e-12);
    /* J0(2.4048) ≈ 0 (first zero) */
    ASSERT_NEAR(hala_j0(2.4048255577), 0.0, 1e-6);
    PASS();
}

TEST(bessel_j1) {
    /* J1(0) = 0 */
    ASSERT_NEAR(hala_j1(0.0), 0.0, 1e-12);
    PASS();
}

TEST(bessel_i0) {
    /* I0(0) = 1 */
    ASSERT_NEAR(hala_i0(0.0), 1.0, 1e-12);
    PASS();
}

TEST(airy_basic_values) {
    ASSERT_NEAR(hala_sf_airy_ai(0.0), 0.35502805388781724, 1e-12);
    ASSERT_NEAR(hala_sf_airy_bi(0.0), 0.61492662744600074, 1e-12);
    PASS();
}

TEST(airy_derivative_values) {
    ASSERT_NEAR(hala_sf_airy_ai_prime(0.0), -0.25881940379280680, 1e-12);
    ASSERT_NEAR(hala_sf_airy_bi_prime(0.0), 0.44828835735382635, 1e-12);
    PASS();
}

TEST(airy_wronskian_identity_midrange) {
    const double x_vals[] = {-2.0, 0.0, 2.0};
    const double inv_pi = 1.0 / M_PI;
    for (int i = 0; i < 3; ++i) {
        double x = x_vals[i];
        double ai = hala_sf_airy_ai(x);
        double bi = hala_sf_airy_bi(x);
        double aip = hala_sf_airy_ai_prime(x);
        double bip = hala_sf_airy_bi_prime(x);
        double wronskian = ai * bip - aip * bi;
        ASSERT_NEAR(wronskian, inv_pi, 3e-3);
    }
    PASS();
}

TEST(airy_positive_branch_preserves_expected_signs) {
    double ai = hala_sf_airy_ai(6.0);
    double bi = hala_sf_airy_bi(6.0);
    double aip = hala_sf_airy_ai_prime(6.0);
    double bip = hala_sf_airy_bi_prime(6.0);
    ASSERT_TRUE(ai > 0.0);
    ASSERT_TRUE(bi > 0.0);
    ASSERT_TRUE(aip < 0.0);
    ASSERT_TRUE(bip > 0.0);
    PASS();
}

TEST(airy_large_positive_wronskian_identity) {
    double x = 6.0;
    double ai = hala_sf_airy_ai(x);
    double bi = hala_sf_airy_bi(x);
    double aip = hala_sf_airy_ai_prime(x);
    double bip = hala_sf_airy_bi_prime(x);
    double wronskian = ai * bip - aip * bi;
    ASSERT_NEAR(wronskian, 1.0 / M_PI, 2e-2);
    PASS();
}

int main(void) {
    hala_init();
    TEST_SUITE_BEGIN("hala_special");

    RUN_TEST(gamma_integers);
    RUN_TEST(gamma_half);
    RUN_TEST(lgamma_basic);
    RUN_TEST(beta_function);
    RUN_TEST(erf_values);
    RUN_TEST(erfc_values);
    RUN_TEST(erfinv_roundtrip);
    RUN_TEST(bessel_j0);
    RUN_TEST(bessel_j1);
    RUN_TEST(bessel_i0);
    RUN_TEST(airy_basic_values);
    RUN_TEST(airy_derivative_values);
    RUN_TEST(airy_wronskian_identity_midrange);
    RUN_TEST(airy_positive_branch_preserves_expected_signs);
    RUN_TEST(airy_large_positive_wronskian_identity);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
