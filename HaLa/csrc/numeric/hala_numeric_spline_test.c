#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../include/hala_spline.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double s_cubic(double x) {
    return x * x * x - 2.0 * x * x + x + 1.0;
}

static double s_cubic_deriv(double x) {
    return 3.0 * x * x - 4.0 * x + 1.0;
}

TEST(not_a_knot_reproduces_cubic_reference) {
    double x[4] = {0.0, 1.0, 2.0, 3.0};
    double y[4];
    hala_sp_bc_t bc;
    hala_sp_cubic_t* sp;

    for (int i = 0; i < 4; ++i) {
        y[i] = s_cubic(x[i]);
    }

    memset(&bc, 0, sizeof(bc));
    bc.type = HALA_SP_BC_NOT_A_KNOT;

    sp = hala_sp_cubic_create(x, y, 4, bc);
    ASSERT_NOT_NULL(sp);
    ASSERT_NEAR(hala_sp_cubic_eval(sp, 1.5), s_cubic(1.5), 1e-12);
    ASSERT_NEAR(hala_sp_cubic_deriv(sp, 1.5), s_cubic_deriv(1.5), 1e-11);
    ASSERT_NEAR(hala_sp_cubic_integrate(sp, 0.0, 3.0), 9.75, 1e-10);
    hala_sp_cubic_destroy(sp);
    PASS();
}

TEST(periodic_boundary_closes_value_and_derivative) {
    double x[5] = {0.0, M_PI * 0.5, M_PI, M_PI * 1.5, M_PI * 2.0};
    double y[5] = {0.0, 1.0, 0.0, -1.0, 0.0};
    hala_sp_bc_t bc;
    hala_sp_cubic_t* sp;
    hala_sp_curvature_card_t card;

    memset(&bc, 0, sizeof(bc));
    bc.type = HALA_SP_BC_PERIODIC;

    sp = hala_sp_cubic_create(x, y, 5, bc);
    ASSERT_NOT_NULL(sp);
    ASSERT_NEAR(hala_sp_cubic_eval(sp, 0.0), 0.0, 1e-12);
    ASSERT_NEAR(hala_sp_cubic_eval(sp, 2.0 * M_PI), 0.0, 1e-12);
    ASSERT_NEAR(hala_sp_cubic_deriv(sp, 0.0), hala_sp_cubic_deriv(sp, 2.0 * M_PI), 1e-10);
    ASSERT_EQ(hala_sp_cubic_curvature(sp, &card), HALA_OK);
    ASSERT_TRUE(card.total_arc_length > 0.0);
    hala_sp_cubic_destroy(sp);
    PASS();
}

TEST(bspline_endpoint_and_partition_properties_hold) {
    double knots[8] = {0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0};
    double ctrl[4] = {0.0, 1.0, 2.0, 3.0};
    hala_sp_bspline_t* bs = hala_sp_bspline_create(knots, 8, ctrl, 4, 3);
    double basis_sum = 0.0;

    ASSERT_NOT_NULL(bs);
    ASSERT_NEAR(hala_sp_bspline_eval(bs, 0.0), 0.0, 1e-12);
    ASSERT_NEAR(hala_sp_bspline_eval(bs, 0.5), 1.5, 1e-12);
    ASSERT_NEAR(hala_sp_bspline_eval(bs, 1.0), 3.0, 1e-12);

    for (int i = 0; i < 4; ++i) {
        basis_sum += hala_sp_bspline_basis(knots, 8, i, 3, 0.25);
    }
    ASSERT_NEAR(basis_sum, 1.0, 1e-12);
    hala_sp_bspline_destroy(bs);
    PASS();
}

TEST(bezier_split_matches_original_curve) {
    double cx[4] = {0.0, 1.0, 2.0, 3.0};
    double cy[4] = {0.0, 2.0, 2.0, 0.0};
    hala_sp_bezier_t* curve = hala_sp_bezier_create(cx, cy, 4);
    hala_sp_bezier_t* left = (hala_sp_bezier_t*)hala_calloc(1, sizeof(hala_sp_bezier_t));
    hala_sp_bezier_t* right = (hala_sp_bezier_t*)hala_calloc(1, sizeof(hala_sp_bezier_t));
    double ox = 0.0;
    double oy = 0.0;
    double sx = 0.0;
    double sy = 0.0;

    ASSERT_NOT_NULL(curve);
    ASSERT_NOT_NULL(left);
    ASSERT_NOT_NULL(right);

    hala_sp_bezier_split(curve, 0.5, left, right);
    ASSERT_NOT_NULL(left->cx);
    ASSERT_NOT_NULL(right->cx);

    hala_sp_bezier_eval(curve, 0.25, &ox, &oy);
    hala_sp_bezier_eval(left, 0.5, &sx, &sy);
    ASSERT_NEAR(sx, ox, 1e-12);
    ASSERT_NEAR(sy, oy, 1e-12);

    hala_sp_bezier_eval(curve, 0.75, &ox, &oy);
    hala_sp_bezier_eval(right, 0.5, &sx, &sy);
    ASSERT_NEAR(sx, ox, 1e-12);
    ASSERT_NEAR(sy, oy, 1e-12);

    hala_sp_bezier_destroy(curve);
    hala_sp_bezier_destroy(left);
    hala_sp_bezier_destroy(right);
    PASS();
}

TEST(spline_runtime_allocations_flow_through_shared_memory_stats) {
    double x[4] = {0.0, 1.0, 2.0, 3.0};
    double y[4] = {1.0, 1.0, 3.0, 7.0};
    double cx[4] = {0.0, 1.0, 2.0, 3.0};
    double cy[4] = {0.0, 2.0, 2.0, 0.0};
    double knots[8] = {0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0};
    double ctrl[4] = {0.0, 1.0, 2.0, 3.0};
    hala_sp_bc_t bc;
    hala_sp_cubic_t* cubic;
    hala_sp_bspline_t* bspline;
    hala_sp_bezier_t* curve;
    hala_sp_bezier_t* left;
    hala_sp_bezier_t* right;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    memset(&bc, 0, sizeof(bc));
    bc.type = HALA_SP_BC_NATURAL;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    cubic = hala_sp_cubic_create(x, y, 4, bc);
    bspline = hala_sp_bspline_create(knots, 8, ctrl, 4, 3);
    curve = hala_sp_bezier_create(cx, cy, 4);
    left = (hala_sp_bezier_t*)hala_calloc(1, sizeof(hala_sp_bezier_t));
    right = (hala_sp_bezier_t*)hala_calloc(1, sizeof(hala_sp_bezier_t));

    ASSERT_NOT_NULL(cubic);
    ASSERT_NOT_NULL(bspline);
    ASSERT_NOT_NULL(curve);
    ASSERT_NOT_NULL(left);
    ASSERT_NOT_NULL(right);

    hala_sp_bezier_split(curve, 0.5, left, right);
    ASSERT_NOT_NULL(left->cx);
    ASSERT_NOT_NULL(right->cx);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_sp_cubic_destroy(cubic);
    hala_sp_bspline_destroy(bspline);
    hala_sp_bezier_destroy(curve);
    hala_sp_bezier_destroy(left);
    hala_sp_bezier_destroy(right);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

TEST(invalid_inputs_are_rejected_cleanly) {
    double unsorted_x[4] = {0.0, 1.0, 1.0, 2.0};
    double y[4] = {0.0, 1.0, 2.0, 3.0};
    double periodic_y[4] = {0.0, 1.0, 0.0, 2.0};
    double knots[7] = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0};
    double ctrl[4] = {0.0, 1.0, 2.0, 3.0};
    hala_sp_bc_t bc;

    memset(&bc, 0, sizeof(bc));
    bc.type = HALA_SP_BC_NATURAL;
    ASSERT_TRUE(hala_sp_cubic_create(unsorted_x, y, 4, bc) == NULL);

    bc.type = HALA_SP_BC_NOT_A_KNOT;
    ASSERT_TRUE(hala_sp_cubic_create(y, y, 3, bc) == NULL);

    bc.type = HALA_SP_BC_PERIODIC;
    ASSERT_TRUE(hala_sp_cubic_create(y, periodic_y, 4, bc) == NULL);

    ASSERT_TRUE(hala_sp_bspline_create(knots, 7, ctrl, 4, 3) == NULL);
    ASSERT_EQ(hala_sp_cubic_curvature(NULL, NULL), HALA_ERR_NULL_PTR);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_spline");

    RUN_TEST(not_a_knot_reproduces_cubic_reference);
    RUN_TEST(periodic_boundary_closes_value_and_derivative);
    RUN_TEST(bspline_endpoint_and_partition_properties_hold);
    RUN_TEST(bezier_split_matches_original_curve);
    RUN_TEST(spline_runtime_allocations_flow_through_shared_memory_stats);
    RUN_TEST(invalid_inputs_are_rejected_cleanly);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
