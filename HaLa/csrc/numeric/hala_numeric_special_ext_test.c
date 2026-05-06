#define HALA_BUILDING
#include "../include/hala_special_ext.h"
#include "../tests/hala_test.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

TEST(airy_zeta_and_catalog_are_exposed) {
    int32_t count = hala_sf_catalog_count();
    const hala_sf_catalog_entry_t* first = hala_sf_catalog_get(0);
    const hala_sf_catalog_entry_t* last = hala_sf_catalog_get(count - 1);

    ASSERT_NEAR(hala_sf_airy_ai(0.0), 0.35502805388781724, 1e-12);
    ASSERT_NEAR(hala_sf_airy_bi(0.0), 0.61492662744600074, 1e-12);
    ASSERT_NEAR(hala_sf_zeta(2.0), 1.6449340668482264, 1e-4);
    ASSERT_NEAR(hala_sf_zeta(4.0), (M_PI * M_PI * M_PI * M_PI) / 90.0, 1e-12);
    ASSERT_NEAR(hala_sf_zeta(-1.0), -1.0 / 12.0, 1e-12);
    ASSERT_NEAR(hala_sf_zeta(-2.0), 0.0, 1e-12);
    ASSERT_NEAR(hala_sf_eta(2.0), 0.8224670334241132, 1e-4);
    ASSERT_NEAR(hala_sf_hurwitz_zeta(2.0, 1.0), hala_sf_zeta(2.0), 1e-10);

    ASSERT_TRUE(count >= 40);
    ASSERT_NOT_NULL(first);
    ASSERT_NOT_NULL(last);
    ASSERT_TRUE(hala_sf_catalog_get(-1) == NULL);
    ASSERT_TRUE(hala_sf_catalog_get(count) == NULL);
    PASS();
}

TEST(expint_and_orthopoly_paths_match_reference_values) {
    ASSERT_NEAR(hala_sf_expint_e1(1.0), 0.21938393439552027, 1e-3);
    ASSERT_NEAR(hala_sf_expint_ei(1.0), 1.8951178163559368, 1e-3);
    ASSERT_NEAR(hala_sf_si(1.0), 0.9460830703671830, 1e-6);
    ASSERT_NEAR(hala_sf_ci(1.0), 0.3374039229009681, 1e-6);

    ASSERT_NEAR(hala_sf_legendre_p(3, 0.5), -0.4375, 1e-12);
    ASSERT_NEAR(hala_sf_chebyshev_t(4, 0.5), -0.5, 1e-12);
    ASSERT_NEAR(hala_sf_hermite(3, 0.5), -5.0, 1e-12);
    ASSERT_NEAR(hala_sf_laguerre(2, 0.5), 0.125, 1e-12);
    ASSERT_NEAR(hala_sf_assoc_laguerre(1, 2.0, 0.5), 2.5, 1e-12);
    ASSERT_NEAR(hala_sf_pochhammer(2.0, 4), 120.0, 1e-12);
    ASSERT_NEAR(hala_sf_binomial(6, 2), 15.0, 1e-12);
    PASS();
}

TEST(elliptic_struve_lambert_and_hypergeom_paths_link) {
    double sn = 0.0;
    double cn = 0.0;
    double dn = 0.0;
    double w0 = hala_sf_lambert_w0(1.0);
    double wm1 = hala_sf_lambert_wm1(-0.1);

    ASSERT_NEAR(hala_sf_ellipf(M_PI / 6.0, 0.0), M_PI / 6.0, 1e-12);
    ASSERT_NEAR(hala_sf_ellipe_inc(M_PI / 6.0, 0.0), M_PI / 6.0, 1e-12);

    hala_sf_jacobi_elliptic(0.7, 0.0, &sn, &cn, &dn);
    ASSERT_NEAR(sn, sin(0.7), 1e-12);
    ASSERT_NEAR(cn, cos(0.7), 1e-12);
    ASSERT_NEAR(dn, 1.0, 1e-12);

    ASSERT_NEAR(hala_sf_struve_h0(0.0), 0.0, 1e-15);
    ASSERT_NEAR(hala_sf_struve_h1(0.0), 0.0, 1e-15);
    ASSERT_NEAR(hala_sf_struve_l0(0.0), 0.0, 1e-15);
    ASSERT_NEAR(hala_sf_struve_l1(0.0), 0.0, 1e-15);

    ASSERT_NEAR(w0 * exp(w0), 1.0, 1e-8);
    ASSERT_TRUE(wm1 <= -1.0);
    ASSERT_NEAR(wm1 * exp(wm1), -0.1, 1e-8);

    ASSERT_NEAR(hala_sf_hyp0f1(2.0, 0.0), 1.0, 1e-15);
    ASSERT_NEAR(hala_sf_hyp1f1(1.0, 2.0, 0.0), 1.0, 1e-15);
    ASSERT_NEAR(hala_sf_hyp2f1(1.0, 2.0, 3.0, 0.0), 1.0, 1e-15);
    ASSERT_NEAR(hala_sf_fresnel_s(0.0), 0.0, 1e-15);
    ASSERT_NEAR(hala_sf_fresnel_c(0.0), 0.0, 1e-15);
    ASSERT_NEAR(hala_sf_dawson(0.0), 0.0, 1e-15);
    ASSERT_NEAR(hala_sf_debye(1, 0.0), 1.0, 1e-15);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_special_ext");

    RUN_TEST(airy_zeta_and_catalog_are_exposed);
    RUN_TEST(expint_and_orthopoly_paths_match_reference_values);
    RUN_TEST(elliptic_struve_lambert_and_hypergeom_paths_link);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
