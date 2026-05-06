#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_numeric.h"
#include "../tests/hala_test.h"

#include <math.h>

static hala_iv_t s_poly_iv(hala_iv_t x) {
    return hala_iv_sub(hala_iv_sqr(x), hala_iv_from_f64(2.0));
}

static hala_iv_t s_poly_iv_df(hala_iv_t x) {
    return hala_iv_mul_f64(x, 2.0);
}

TEST(construction_and_classification_work) {
    hala_iv_t point = hala_iv_from_f64(3.0);
    hala_iv_t bounds = hala_iv_from_bounds(-1.0, 2.0);
    hala_iv_t midrad = hala_iv_from_midrad(1.0, 0.25);
    hala_iv_t empty = hala_iv_empty();
    hala_iv_t entire = hala_iv_entire();

    ASSERT_EQ(hala_iv_classify(point), HALA_IV_POINT);
    ASSERT_EQ(hala_iv_classify(bounds), HALA_IV_PROPER);
    ASSERT_EQ(hala_iv_classify(empty), HALA_IV_EMPTY);
    ASSERT_EQ(hala_iv_classify(entire), HALA_IV_ENTIRE);

    ASSERT_TRUE(hala_iv_contains(bounds, 0.5));
    ASSERT_TRUE(hala_iv_contains_iv(bounds, hala_iv_from_bounds(0.0, 1.0)));
    ASSERT_TRUE(hala_iv_overlaps(bounds, midrad));
    ASSERT_FALSE(hala_iv_is_empty(bounds));
    ASSERT_TRUE(hala_iv_is_empty(empty));
    ASSERT_TRUE(hala_iv_is_entire(entire));
    ASSERT_TRUE(midrad.lo <= 0.75);
    ASSERT_TRUE(midrad.hi >= 1.25);
    PASS();
}

TEST(arithmetic_and_set_ops_work) {
    hala_iv_t a = hala_iv_from_bounds(1.0, 2.0);
    hala_iv_t b = hala_iv_from_bounds(3.0, 4.0);
    hala_iv_t denom = hala_iv_from_bounds(2.0, 4.0);
    hala_iv_t zero_span = hala_iv_from_bounds(-1.0, 1.0);
    hala_iv_t sum = hala_iv_add(a, b);
    hala_iv_t diff = hala_iv_sub(a, b);
    hala_iv_t prod = hala_iv_mul(a, b);
    hala_iv_t quot = hala_iv_div(a, denom);
    hala_iv_t entire = hala_iv_div(a, zero_span);
    hala_iv_t recip = hala_iv_recip(denom);
    hala_iv_t sq = hala_iv_sqr(hala_iv_from_bounds(-2.0, 3.0));
    hala_iv_t root = hala_iv_sqrt(hala_iv_from_bounds(4.0, 9.0));
    hala_iv_t abs_iv = hala_iv_abs(hala_iv_from_bounds(-3.0, 2.0));
    hala_iv_t overlap = hala_iv_intersect(hala_iv_from_bounds(0.0, 3.0),
                                          hala_iv_from_bounds(2.0, 5.0));
    hala_iv_t hull = hala_iv_hull(hala_iv_from_bounds(0.0, 3.0),
                                  hala_iv_from_bounds(2.0, 5.0));

    ASSERT_TRUE(hala_iv_contains(sum, 4.0));
    ASSERT_TRUE(hala_iv_contains(sum, 6.0));
    ASSERT_TRUE(hala_iv_contains(diff, -3.0));
    ASSERT_TRUE(hala_iv_contains(diff, -1.0));
    ASSERT_TRUE(hala_iv_contains(prod, 3.0));
    ASSERT_TRUE(hala_iv_contains(prod, 8.0));
    ASSERT_TRUE(hala_iv_contains(quot, 0.25));
    ASSERT_TRUE(hala_iv_contains(quot, 1.0));
    ASSERT_TRUE(hala_iv_is_entire(entire));
    ASSERT_TRUE(hala_iv_contains(recip, 0.25));
    ASSERT_TRUE(hala_iv_contains(recip, 0.5));
    ASSERT_TRUE(hala_iv_contains(sq, 0.0));
    ASSERT_TRUE(hala_iv_contains(sq, 9.0));
    ASSERT_TRUE(hala_iv_contains(root, 2.0));
    ASSERT_TRUE(hala_iv_contains(root, 3.0));
    ASSERT_TRUE(hala_iv_contains(abs_iv, 0.0));
    ASSERT_TRUE(hala_iv_contains(abs_iv, 3.0));
    ASSERT_NEAR(overlap.lo, 2.0, 0.0);
    ASSERT_NEAR(overlap.hi, 3.0, 0.0);
    ASSERT_NEAR(hull.lo, 0.0, 0.0);
    ASSERT_NEAR(hull.hi, 5.0, 0.0);
    PASS();
}

TEST(evidence_logs_and_assertions_work) {
    hala_iv_t before = hala_iv_from_bounds(1.0, 2.0);
    hala_iv_t after = hala_iv_from_bounds(1.25, 1.5);
    hala_iv_bound_evidence_t evidence;
    hala_iv_contraction_log_t log;
    hala_iv_assertion_t contains;
    hala_iv_assertion_t positive;
    hala_iv_assertion_t bounded;

    ASSERT_EQ(hala_iv_bound_evidence(before, "seed", &evidence), HALA_OK);
    ASSERT_NEAR(evidence.width, hala_iv_width(before), 0.0);
    ASSERT_NEAR(evidence.midpoint, hala_iv_midpoint(before), 0.0);
    ASSERT_NEAR(evidence.radius, hala_iv_radius(before), 0.0);
    ASSERT_TRUE(evidence.relative_width > 0.0);

    ASSERT_EQ(hala_iv_contraction_log_init(&log), HALA_OK);
    ASSERT_EQ(hala_iv_contraction_record(&log, before, after, "newton", 1), HALA_OK);
    ASSERT_EQ(log.count, 1u);
    ASSERT_TRUE(log.items[0].contraction_ratio < 1.0);

    contains = hala_iv_assert_contains(before, 1.5, "contains midpoint");
    positive = hala_iv_assert_positive(after, "positive after contraction");
    bounded = hala_iv_assert_bounded(after, 0.5, "width bound");

    ASSERT_EQ(contains.passed, 1);
    ASSERT_EQ(positive.passed, 1);
    ASSERT_EQ(bounded.passed, 1);

    ASSERT_EQ(hala_iv_bound_evidence(before, "seed", NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_iv_contraction_log_init(NULL), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_iv_contraction_record(NULL, before, after, "newton", 1), HALA_ERR_NULL_PTR);
    PASS();
}

TEST(interval_newton_contracts_root_bracket) {
    const double sqrt2 = sqrt(2.0);
    hala_iv_t x = hala_iv_from_bounds(1.0, 2.0);
    hala_iv_t contracted;

    ASSERT_EQ(hala_iv_newton_step(s_poly_iv, s_poly_iv_df, x, &contracted), HALA_OK);
    ASSERT_TRUE(hala_iv_contains(contracted, sqrt2));
    ASSERT_TRUE(hala_iv_width(contracted) < hala_iv_width(x));
    ASSERT_TRUE(contracted.lo >= x.lo);
    ASSERT_TRUE(contracted.hi <= x.hi);

    ASSERT_EQ(hala_iv_newton_step(NULL, s_poly_iv_df, x, &contracted), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_iv_newton_step(s_poly_iv, NULL, x, &contracted), HALA_ERR_NULL_PTR);
    ASSERT_EQ(hala_iv_newton_step(s_poly_iv, s_poly_iv_df, x, NULL), HALA_ERR_NULL_PTR);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_interval");

    RUN_TEST(construction_and_classification_work);
    RUN_TEST(arithmetic_and_set_ops_work);
    RUN_TEST(evidence_logs_and_assertions_work);
    RUN_TEST(interval_newton_contracts_root_bracket);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
