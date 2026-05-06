#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_complex.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

static const double HALA_COMPLEX_TEST_PI = 3.14159265358979323846264338327950288;

#define ASSERT_COMPLEX_NEAR(actual, expected_re, expected_im, tol) do { \
    hala_complex64_t hala_complex_value = (actual); \
    ASSERT_NEAR(hala_complex_value.re, (expected_re), (tol)); \
    ASSERT_NEAR(hala_complex_value.im, (expected_im), (tol)); \
} while (0)

TEST(arithmetic_and_polar_basics) {
    const hala_complex64_t a = hala_complex(1.5, -2.0);
    const hala_complex64_t b = hala_complex(-0.5, 4.0);
    const hala_complex64_t quotient = hala_cdiv(hala_complex(1.0, 2.0), hala_complex(3.0, -4.0));
    const hala_complex64_t polar = hala_cpolar(2.0, HALA_COMPLEX_TEST_PI / 6.0);

    ASSERT_COMPLEX_NEAR(hala_cadd(a, b), 1.0, 2.0, 1e-15);
    ASSERT_COMPLEX_NEAR(hala_csub(a, b), 2.0, -6.0, 1e-15);
    ASSERT_COMPLEX_NEAR(hala_cmul(a, b), 7.25, 7.0, 1e-15);
    ASSERT_COMPLEX_NEAR(quotient, -0.2, 0.4, 1e-15);
    ASSERT_COMPLEX_NEAR(hala_cconj(a), 1.5, 2.0, 1e-15);

    ASSERT_NEAR(hala_cabs(hala_complex(3.0, 4.0)), 5.0, 1e-15);
    ASSERT_NEAR(hala_carg(hala_complex(-1.0, 1.0)), 3.0 * HALA_COMPLEX_TEST_PI / 4.0, 1e-15);
    ASSERT_NEAR(hala_carg(hala_complex(-2.0, 0.0)), HALA_COMPLEX_TEST_PI, 1e-15);
    ASSERT_COMPLEX_NEAR(polar, sqrt(3.0), 1.0, 1e-12);
    PASS();
}

TEST(elementary_functions_follow_known_identities) {
    const hala_complex64_t imag_unit = hala_complex(0.0, 1.0);
    const hala_complex64_t exp_pi_i = hala_cexp(hala_complex(0.0, HALA_COMPLEX_TEST_PI));
    const hala_complex64_t principal_log = hala_clog(hala_complex_real(exp(2.0)));
    const hala_complex64_t principal_sqrt = hala_csqrt(hala_complex(-4.0, 0.0));
    const hala_complex64_t power = hala_cpow(hala_complex(-1.0, 0.0), hala_complex_real(0.5));
    const hala_complex64_t sine = hala_csin(imag_unit);
    const hala_complex64_t cosine = hala_ccos(imag_unit);
    const hala_complex64_t tangent_zero = hala_ctan(hala_complex(0.0, 0.0));
    const hala_complex64_t sinh_value = hala_csinh(hala_complex(0.0, HALA_COMPLEX_TEST_PI / 2.0));
    const hala_complex64_t cosh_value = hala_ccosh(hala_complex(0.0, HALA_COMPLEX_TEST_PI));
    const hala_complex64_t tanh_zero = hala_ctanh(hala_complex(0.0, 0.0));

    ASSERT_COMPLEX_NEAR(exp_pi_i, -1.0, 0.0, 1e-12);
    ASSERT_COMPLEX_NEAR(principal_log, 2.0, 0.0, 1e-12);
    ASSERT_COMPLEX_NEAR(principal_sqrt, 0.0, 2.0, 1e-12);
    ASSERT_COMPLEX_NEAR(power, 0.0, 1.0, 1e-12);
    ASSERT_COMPLEX_NEAR(sine, 0.0, sinh(1.0), 1e-12);
    ASSERT_COMPLEX_NEAR(cosine, cosh(1.0), 0.0, 1e-12);
    ASSERT_COMPLEX_NEAR(tangent_zero, 0.0, 0.0, 1e-15);
    ASSERT_COMPLEX_NEAR(sinh_value, 0.0, 1.0, 1e-12);
    ASSERT_COMPLEX_NEAR(cosh_value, -1.0, 0.0, 1e-12);
    ASSERT_COMPLEX_NEAR(tanh_zero, 0.0, 0.0, 1e-15);
    PASS();
}

TEST(branch_switches_drive_argument_sqrt_and_power) {
    const hala_complex64_t upper_sheet = hala_clog_branch(hala_complex(-1.0, -1.0), HALA_BRANCH_UPPER);
    const hala_complex64_t lower_sheet = hala_clog_branch(hala_complex(-1.0, 1.0), HALA_BRANCH_LOWER);
    const hala_complex64_t explicit_offset = hala_clog_branch(hala_complex(1.0, 1.0), 3);
    const hala_complex64_t lower_sqrt = hala_csqrt_branch(hala_complex(-4.0, 0.0), HALA_BRANCH_LOWER);
    const hala_complex64_t lower_power = hala_cpow_branch(hala_complex(-1.0, 0.0),
                                                          hala_complex_real(0.5),
                                                          HALA_BRANCH_LOWER);

    ASSERT_NEAR(hala_carg_branch(hala_complex(-1.0, -1.0), HALA_BRANCH_UPPER),
                5.0 * HALA_COMPLEX_TEST_PI / 4.0,
                1e-12);
    ASSERT_NEAR(hala_carg_branch(hala_complex(-1.0, 1.0), HALA_BRANCH_LOWER),
                -5.0 * HALA_COMPLEX_TEST_PI / 4.0,
                1e-12);

    ASSERT_NEAR(upper_sheet.re, log(sqrt(2.0)), 1e-12);
    ASSERT_NEAR(upper_sheet.im, 5.0 * HALA_COMPLEX_TEST_PI / 4.0, 1e-12);

    ASSERT_NEAR(lower_sheet.re, log(sqrt(2.0)), 1e-12);
    ASSERT_NEAR(lower_sheet.im, -5.0 * HALA_COMPLEX_TEST_PI / 4.0, 1e-12);

    ASSERT_NEAR(explicit_offset.re, log(sqrt(2.0)), 1e-12);
    ASSERT_NEAR(explicit_offset.im, HALA_COMPLEX_TEST_PI / 4.0 + 6.0 * HALA_COMPLEX_TEST_PI, 1e-12);

    ASSERT_COMPLEX_NEAR(lower_sqrt, 0.0, -2.0, 1e-12);
    ASSERT_COMPLEX_NEAR(lower_power, 0.0, -1.0, 1e-12);
    PASS();
}

TEST(frozen_objects_capture_domain_branch_and_singularity_state) {
    const hala_complex64_t input = hala_complex(-2.0, 1e-8);
    const hala_complex64_t value = hala_clog_branch(input, HALA_BRANCH_PRINCIPAL);
    hala_cx_domain_descriptor_t descriptor;
    hala_cx_branch_archive_t archive;
    hala_cx_singularity_record_t singularity;
    hala_cx_result_card_t card;

    ASSERT_EQ(hala_cx_get_domain_descriptor(&descriptor), HALA_OK);
    ASSERT_TRUE(strcmp(descriptor.domain_name, "complex64_principal_negative_real_cut") == 0);
    ASSERT_TRUE(strcmp(descriptor.branch_cut_name, "negative_real_axis") == 0);
    ASSERT_NEAR(descriptor.principal_arg_min, -HALA_COMPLEX_TEST_PI, 1e-15);
    ASSERT_NEAR(descriptor.principal_arg_max, HALA_COMPLEX_TEST_PI, 1e-15);
    ASSERT_NEAR(descriptor.sheet_period, 2.0 * HALA_COMPLEX_TEST_PI, 1e-15);
    ASSERT_TRUE(descriptor.supports_upper_lower);
    ASSERT_TRUE(descriptor.supports_sheet_offset);

    ASSERT_EQ(hala_cx_capture_branch_archive(HALA_CX_FUNCTION_LOG,
                                             input,
                                             HALA_BRANCH_PRINCIPAL,
                                             1e-6,
                                             &archive),
              HALA_OK);
    ASSERT_EQ(archive.effective_sheet_index, 0);
    ASSERT_FALSE(archive.on_branch_cut);
    ASSERT_TRUE(archive.near_branch_cut);
    ASSERT_NEAR(archive.argument_delta, 0.0, 1e-12);

    ASSERT_EQ(hala_cx_capture_singularity_record(HALA_CX_FUNCTION_LOG,
                                                 hala_complex(1e-8, -1e-8),
                                                 1e-6,
                                                 &singularity),
              HALA_OK);
    ASSERT_FALSE(singularity.is_singular);
    ASSERT_TRUE(singularity.near_singularity);
    ASSERT_NEAR(singularity.distance_to_singularity, sqrt(2.0) * 1e-8, 1e-20);

    ASSERT_EQ(hala_cx_build_result_card(HALA_CX_FUNCTION_LOG,
                                        input,
                                        value,
                                        HALA_BRANCH_PRINCIPAL,
                                        1e-6,
                                        1e-4,
                                        &card),
              HALA_OK);
    ASSERT_NEAR(card.output_magnitude, hala_cabs(value), 1e-15);
    ASSERT_EQ(card.effective_sheet_index, 0);
    ASSERT_TRUE(card.is_finite);
    ASSERT_FALSE(card.on_branch_cut);
    ASSERT_FALSE(card.near_singularity);
    ASSERT_TRUE(strcmp(card.summary, "input_near_branch_cut") == 0);
    PASS();
}

TEST(classification_handles_tolerance_and_nonfinite_values) {
    const hala_complex64_t near_real = hala_complex(2.0, 1e-9);
    const hala_complex64_t near_imag = hala_complex(1e-9, -3.0);
    const hala_complex64_t finite_value = hala_complex(-2.5, 7.0);
    const hala_complex64_t infinite_value = hala_complex(1.0 / 0.0, 0.0);
    const hala_complex64_t nan_value = hala_complex(0.0 / 0.0, 1.0);

    ASSERT_TRUE(hala_cis_real(near_real, 1e-8));
    ASSERT_FALSE(hala_cis_real(near_real, 1e-10));
    ASSERT_TRUE(hala_cis_imaginary(near_imag, 1e-8));
    ASSERT_FALSE(hala_cis_imaginary(near_imag, 1e-10));
    ASSERT_TRUE(hala_cis_real(hala_complex(1.0, 0.0), -1.0));

    ASSERT_TRUE(hala_cis_finite(finite_value));
    ASSERT_FALSE(hala_cis_finite(infinite_value));
    ASSERT_FALSE(hala_cis_nan(finite_value));
    ASSERT_TRUE(hala_cis_nan(nan_value));
    PASS();
}

TEST(object_api_rejects_invalid_arguments) {
    hala_cx_branch_archive_t archive;
    hala_cx_singularity_record_t singularity;
    hala_cx_result_card_t card;

    ASSERT_EQ(hala_cx_get_domain_descriptor(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_cx_capture_branch_archive((hala_cx_function_kind_t)77,
                                             hala_complex_real(1.0),
                                             HALA_BRANCH_PRINCIPAL,
                                             0.0,
                                             &archive),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_cx_capture_branch_archive(HALA_CX_FUNCTION_LOG,
                                             hala_complex_real(1.0),
                                             HALA_BRANCH_PRINCIPAL,
                                             0.0,
                                             NULL),
              HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_cx_capture_singularity_record((hala_cx_function_kind_t)-1,
                                                 hala_complex_real(1.0),
                                                 0.0,
                                                 &singularity),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_cx_capture_singularity_record(HALA_CX_FUNCTION_LOG,
                                                 hala_complex_real(1.0),
                                                 0.0,
                                                 NULL),
              HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_cx_build_result_card((hala_cx_function_kind_t)99,
                                        hala_complex_real(1.0),
                                        hala_complex_real(1.0),
                                        HALA_BRANCH_PRINCIPAL,
                                        0.0,
                                        0.0,
                                        &card),
              HALA_ERR_INVALID_ARG);
    ASSERT_EQ(hala_cx_build_result_card(HALA_CX_FUNCTION_LOG,
                                        hala_complex_real(1.0),
                                        hala_complex_real(1.0),
                                        HALA_BRANCH_PRINCIPAL,
                                        0.0,
                                        0.0,
                                        NULL),
              HALA_ERR_NULL_PTR);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_complex");

    RUN_TEST(arithmetic_and_polar_basics);
    RUN_TEST(elementary_functions_follow_known_identities);
    RUN_TEST(branch_switches_drive_argument_sqrt_and_power);
    RUN_TEST(frozen_objects_capture_domain_branch_and_singularity_state);
    RUN_TEST(classification_handles_tolerance_and_nonfinite_values);
    RUN_TEST(object_api_rejects_invalid_arguments);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
