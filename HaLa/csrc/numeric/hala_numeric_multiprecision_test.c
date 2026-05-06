#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_multiprecision.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <string.h>

TEST(dd_arithmetic_preserves_low_order_information) {
    hala_mp_dd_t large = hala_mp_dd_from_f64(1.0e16);
    hala_mp_dd_t one = hala_mp_dd_from_f64(1.0);
    hala_mp_dd_t delta = hala_mp_dd_sub(hala_mp_dd_add(large, one), large);
    hala_mp_dd_t product = hala_mp_dd_mul(hala_mp_dd_from_f64(1.5), hala_mp_dd_from_f64(2.0));
    hala_mp_dd_t quotient = hala_mp_dd_div(hala_mp_dd_from_f64(1.0), hala_mp_dd_from_f64(10.0));
    hala_mp_dd_t root = hala_mp_dd_sqrt(hala_mp_dd_from_f64(2.0));
    hala_mp_dd_t neg = hala_mp_dd_neg(hala_mp_dd_from_f64(3.25));

    ASSERT_NEAR(hala_mp_dd_to_f64(delta), 1.0, 1e-30);
    ASSERT_NEAR(hala_mp_dd_to_f64(product), 3.0, 1e-30);
    ASSERT_NEAR(hala_mp_dd_to_f64(quotient), 0.1, 1e-30);
    ASSERT_NEAR(hala_mp_dd_to_f64(root), sqrt(2.0), 1e-15);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_abs(neg)), 3.25, 1e-30);
    ASSERT_EQ(hala_mp_dd_cmp(hala_mp_dd_one(), hala_mp_dd_zero()), 1);
    ASSERT_EQ(hala_mp_dd_is_zero(hala_mp_dd_zero()), 1);
    PASS();
}

TEST(transcendentals_and_constants_match_reference_values) {
    hala_mp_dd_t pi = hala_mp_dd_pi();
    hala_mp_dd_t e = hala_mp_dd_e();
    hala_mp_dd_t ln2 = hala_mp_dd_ln2();
    hala_mp_dd_t exp1 = hala_mp_dd_exp(hala_mp_dd_one());
    hala_mp_dd_t log2 = hala_mp_dd_log(hala_mp_dd_from_f64(2.0));
    hala_mp_dd_t sinv = hala_mp_dd_sin(hala_mp_dd_from_f64(0.5));
    hala_mp_dd_t cosv = hala_mp_dd_cos(hala_mp_dd_from_f64(0.5));
    hala_mp_dd_t powv = hala_mp_dd_pow(hala_mp_dd_from_f64(9.0), hala_mp_dd_from_f64(0.5));

    ASSERT_NEAR(hala_mp_dd_to_f64(pi), acos(-1.0), 5e-16);
    ASSERT_NEAR(hala_mp_dd_to_f64(e), exp(1.0), 5e-16);
    ASSERT_NEAR(hala_mp_dd_to_f64(ln2), log(2.0), 5e-16);
    ASSERT_NEAR(hala_mp_dd_to_f64(exp1), exp(1.0), 1e-15);
    ASSERT_NEAR(hala_mp_dd_to_f64(log2), log(2.0), 1e-15);
    ASSERT_NEAR(hala_mp_dd_to_f64(sinv), sin(0.5), 1e-15);
    ASSERT_NEAR(hala_mp_dd_to_f64(cosv), cos(0.5), 1e-15);
    ASSERT_NEAR(hala_mp_dd_to_f64(powv), 3.0, 1e-14);
    PASS();
}

TEST(advanced_transcendentals_match_standard_library_reference_values) {
    hala_mp_dd_t quarter = hala_mp_dd_from_f64(0.25);
    hala_mp_dd_t half = hala_mp_dd_from_f64(0.5);
    hala_mp_dd_t three_quarters = hala_mp_dd_from_f64(0.75);
    hala_mp_dd_t one = hala_mp_dd_one();
    hala_mp_dd_t minus_one = hala_mp_dd_neg(one);

    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_atan(one)), atan(1.0), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_atan2(one, minus_one)), atan2(1.0, -1.0), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_tan(quarter)), tan(0.25), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_sinh(half)), sinh(0.5), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_cosh(half)), cosh(0.5), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_tanh(half)), tanh(0.5), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_asin(quarter)), asin(0.25), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_acos(quarter)), acos(0.25), 1e-12);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_gamma(half)), tgamma(0.5), 1e-11);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_lgamma(half)), lgamma(0.5), 1e-11);
    ASSERT_NEAR(hala_mp_dd_to_f64(hala_mp_dd_erf(three_quarters)), erf(0.75), 1e-11);
    PASS();
}

TEST(trace_promotion_and_session_objects_record_state) {
    hala_mp_switch_trace_t trace;
    hala_mp_promote_card_t card;
    hala_mp_session_t session;

    ASSERT_EQ(hala_mp_trace_init(&trace), HALA_OK);
    ASSERT_EQ(trace.current_prec, HALA_MP_PREC_F64);
    ASSERT_EQ(hala_mp_trace_record(&trace, HALA_MP_PREC_F64, HALA_MP_PREC_DD, "loss_of_digits"), HALA_OK);
    ASSERT_EQ_I64((int64_t)trace.count, 1);
    ASSERT_EQ(trace.current_prec, HALA_MP_PREC_DD);
    ASSERT_TRUE(strcmp(trace.events[0].reason, "loss_of_digits") == 0);

    ASSERT_EQ(hala_mp_promote_init(&card, HALA_MP_PROMOTE_ON_LOSS, HALA_MP_PREC_DD), HALA_OK);
    ASSERT_EQ(hala_mp_promote_check(&card, 2.0, 1.0), HALA_MP_PREC_F64);
    ASSERT_EQ(hala_mp_promote_check(&card, 6.0, 1.0), HALA_MP_PREC_DD);
    ASSERT_EQ_I64((int64_t)card.promotions_done, 1);

    ASSERT_EQ(hala_mp_session_init(&session, HALA_MP_PREC_F64, HALA_MP_PROMOTE_ALWAYS), HALA_OK);
    ASSERT_EQ(session.trace.current_prec, HALA_MP_PREC_F64);
    ASSERT_EQ(hala_mp_session_promote(&session, "ill_conditioned"), HALA_MP_PREC_DD);
    ASSERT_EQ(hala_mp_session_demote(&session, "stabilized"), HALA_MP_PREC_F64);
    ASSERT_EQ_I64((int64_t)session.trace.count, 2);
    ASSERT_EQ_I64((int64_t)session.promote.promotions_done, 1);
    ASSERT_EQ_I64((int64_t)session.promote.demotions_done, 1);
    ASSERT_EQ_I64((int64_t)session.operation_count, 2);
    PASS();
}

TEST(promotion_ladders_reach_qd_and_arb_when_requested) {
    hala_mp_promote_card_t card;
    hala_mp_session_t session;

    ASSERT_EQ(hala_mp_promote_init(&card, HALA_MP_PROMOTE_ON_ILL, HALA_MP_PREC_ARB), HALA_OK);
    ASSERT_EQ(hala_mp_promote_check(&card, 0.0, 1.0), HALA_MP_PREC_F64);
    ASSERT_EQ(hala_mp_promote_check(&card, 5.0, 1.0), HALA_MP_PREC_DD);
    ASSERT_EQ(hala_mp_promote_check(&card, 0.0, 1e12), HALA_MP_PREC_QD);
    ASSERT_EQ(hala_mp_promote_check(&card, 8.0, 1e12), HALA_MP_PREC_ARB);
    ASSERT_EQ(hala_mp_promote_check(&card, 8.0, 1e12), HALA_MP_PREC_ARB);
    ASSERT_EQ_I64((int64_t)card.promotions_done, 3);

    ASSERT_EQ(hala_mp_session_init(&session, HALA_MP_PREC_F64, HALA_MP_PROMOTE_ALWAYS), HALA_OK);
    ASSERT_EQ(session.promote.max_prec, HALA_MP_PREC_ARB);
    ASSERT_EQ(hala_mp_session_promote(&session, "loss_of_digits"), HALA_MP_PREC_DD);
    ASSERT_EQ(hala_mp_session_promote(&session, "ill_conditioned"), HALA_MP_PREC_QD);
    ASSERT_EQ(hala_mp_session_promote(&session, "catastrophic"), HALA_MP_PREC_ARB);
    ASSERT_EQ(hala_mp_session_promote(&session, "capped"), HALA_MP_PREC_ARB);
    ASSERT_EQ(hala_mp_session_demote(&session, "stabilized"), HALA_MP_PREC_QD);
    ASSERT_EQ(hala_mp_session_demote(&session, "stable"), HALA_MP_PREC_DD);
    ASSERT_EQ(hala_mp_session_demote(&session, "restored"), HALA_MP_PREC_F64);
    ASSERT_EQ(hala_mp_session_demote(&session, "at_floor"), HALA_MP_PREC_F64);
    ASSERT_EQ_I64((int64_t)session.promote.promotions_done, 3);
    ASSERT_EQ_I64((int64_t)session.promote.demotions_done, 3);
    ASSERT_EQ_I64((int64_t)session.operation_count, 6);
    ASSERT_EQ_I64((int64_t)session.trace.count, 6);
    ASSERT_EQ(session.trace.current_prec, HALA_MP_PREC_F64);
    ASSERT_TRUE(strcmp(session.trace.events[1].reason, "ill_conditioned") == 0);
    ASSERT_TRUE(strcmp(session.trace.events[5].reason, "restored") == 0);
    PASS();
}

TEST(trusted_results_and_error_paths_work) {
    hala_mp_trusted_result_t trusted_f64 = hala_mp_trusted_from_f64(1.0, 1e-6);
    hala_mp_trusted_result_t trusted_dd = hala_mp_trusted_from_dd(hala_mp_dd_pi(), 1e-20);
    hala_mp_trusted_result_t mismatch = hala_mp_trusted_from_f64(1.0, 0.0);
    hala_mp_dd_t exact_one = hala_mp_dd_one();

    ASSERT_EQ(trusted_f64.computed_at, HALA_MP_PREC_F64);
    ASSERT_TRUE(trusted_f64.reliable_digits >= 5);
    ASSERT_EQ(trusted_dd.computed_at, HALA_MP_PREC_DD);
    ASSERT_TRUE(trusted_dd.reliable_digits >= 19);

    ASSERT_EQ(hala_mp_trusted_verify(&trusted_f64, exact_one), HALA_OK);
    ASSERT_EQ(trusted_f64.verified, 1);
    ASSERT_NEAR(trusted_f64.estimated_error, 0.0, 0.0);
    ASSERT_TRUE(trusted_f64.reliable_digits >= 15);

    ASSERT_EQ(hala_mp_trusted_verify(&mismatch, hala_mp_dd_from_f64(2.0)), HALA_OK);
    ASSERT_EQ(mismatch.verified, 0);
    ASSERT_TRUE(mismatch.estimated_error > 0.0);
    ASSERT_EQ_I64((int64_t)mismatch.reliable_digits, 0);

    ASSERT_EQ(hala_mp_trace_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_mp_trace_record(NULL, HALA_MP_PREC_F64, HALA_MP_PREC_DD, "x"), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_mp_promote_init(NULL, HALA_MP_PROMOTE_ALWAYS, HALA_MP_PREC_DD), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_mp_trusted_verify(NULL, exact_one), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_mp_session_init(NULL, HALA_MP_PREC_F64, HALA_MP_PROMOTE_ALWAYS), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_mp_promote_check(NULL, 10.0, 10.0), HALA_MP_PREC_F64);
    ASSERT_EQ(hala_mp_session_promote(NULL, "x"), HALA_MP_PREC_F64);
    ASSERT_EQ(hala_mp_session_demote(NULL, "x"), HALA_MP_PREC_F64);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_multiprecision");

    RUN_TEST(dd_arithmetic_preserves_low_order_information);
    RUN_TEST(transcendentals_and_constants_match_reference_values);
    RUN_TEST(advanced_transcendentals_match_standard_library_reference_values);
    RUN_TEST(trace_promotion_and_session_objects_record_state);
    RUN_TEST(promotion_ladders_reach_qd_and_arb_when_requested);
    RUN_TEST(trusted_results_and_error_paths_work);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
