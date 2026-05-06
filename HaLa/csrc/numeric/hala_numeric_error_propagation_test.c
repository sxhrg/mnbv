#include "../include/hala_error_propagation.h"
#include "../include/hala_memory.h"
#include "../tests/hala_test.h"

#include <stdint.h>
#include <string.h>

TEST(budget_and_condition_tracking) {
    hala_ep_error_budget_t budget;
    hala_ep_condition_record_t record;

    ASSERT_EQ(hala_ep_budget_init(&budget, 1.0e-15, 1.0e-12), HALA_OK);
    ASSERT_EQ(hala_ep_budget_add_roundoff(&budget, 2.0e-13), HALA_OK);
    ASSERT_EQ(hala_ep_budget_add_truncation(&budget, 3.0e-13), HALA_OK);
    ASSERT_EQ(hala_ep_budget_add_cancellation(&budget, 6.0e-13), HALA_OK);

    ASSERT_EQ_I64(budget.operation_count, 3);
    ASSERT_TRUE(budget.total_error > budget.relative_budget);
    ASSERT_EQ(hala_ep_budget_check(&budget), 1);

    ASSERT_EQ(hala_ep_condition_eval(1.0, 1.0 + 4.0e-8, 1.0, 1.0 + 2.0e-8,
                                     "scaled_square", &record), HALA_OK);
    ASSERT_NEAR(record.condition_number, 2.0, 1.0e-6);
    ASSERT_NEAR(record.amplification, 2.0, 1.0e-6);
    ASSERT_EQ(record.is_ill_conditioned, 0);
    ASSERT_TRUE(strcmp(record.operation_name, "scaled_square") == 0);
    PASS();
}

TEST(jacobian_and_distortion_evidence) {
    const double jacobian[4] = {
        1.0, 0.0,
        0.0, 1.0e-9
    };
    const double x[2] = {1.0, 1.0};
    hala_ep_condition_record_t record;
    hala_ep_distortion_pack_t pack;

    ASSERT_EQ(hala_ep_condition_eval_jacobian(jacobian, 2, 2, x, &record), HALA_OK);
    ASSERT_TRUE(record.condition_number >= 1.0e8);
    ASSERT_EQ(record.is_ill_conditioned, 1);
    ASSERT_TRUE(record.output_perturbation > record.input_perturbation);

    ASSERT_EQ(hala_ep_distortion_pack_init(&pack), HALA_OK);
    ASSERT_EQ(hala_ep_distortion_record(&pack, 1.0, -1.0, "sign_flip"), HALA_OK);
    ASSERT_EQ(pack.count, 1);
    ASSERT_EQ(pack.items[0].digits_lost, 15);
    ASSERT_EQ(pack.items[0].original_class, HALA_FP_NORMAL);
    ASSERT_EQ(pack.items[0].distorted_class, HALA_FP_NEGATIVE_NORMAL);
    ASSERT_TRUE(strcmp(pack.items[0].cause, "sign_flip") == 0);
    PASS();
}

TEST(stability_finalize_assigns_level) {
    hala_ep_stability_card_t card;

    ASSERT_EQ(hala_ep_stability_init(&card), HALA_OK);
    ASSERT_EQ(hala_ep_stability_record_op(&card, 1.0e-8, 1.0e-8, 2.0), HALA_OK);
    ASSERT_EQ(hala_ep_stability_record_op(&card, 1.0e-6, 1.0e-8, 1.0e4), HALA_OK);
    ASSERT_EQ(hala_ep_stability_finalize(&card), HALA_OK);

    ASSERT_TRUE(card.growth_factor >= 100.0);
    ASSERT_TRUE(card.significant_digits_lost >= 1);
    ASSERT_EQ(card.level, HALA_EP_UNSTABLE);
    ASSERT_NEAR(card.worst_condition, 1.0e4, 1.0);
    PASS();
}

TEST(tracker_records_cancellation_and_division_risks) {
    const double a = 1.0 + 1.0e-12;
    const double b = 1.0;
    const double result = a - b;
    hala_ep_tracker_t* tracker = hala_ep_tracker_create(1.0e-15, 1.0e-12);
    hala_ep_stability_card_t stability;

    ASSERT_NOT_NULL(tracker);
    ASSERT_EQ(hala_ep_tracker_record_add(tracker, 1.0, 2.0, 3.0), HALA_OK);
    ASSERT_EQ(hala_ep_tracker_record_sub(tracker, a, b, result), HALA_OK);
    ASSERT_EQ(hala_ep_tracker_record_div(tracker, 1.0, 1.0e-20, 1.0e20), HALA_OK);
    ASSERT_EQ(hala_ep_tracker_get_stability(tracker, &stability), HALA_OK);

    ASSERT_TRUE(tracker->budget.roundoff_error > 0.0);
    ASSERT_TRUE(tracker->budget.cancellation_error > 0.0);
    ASSERT_EQ(stability.cancellation_events, 1);
    ASSERT_EQ_I64(stability.total_operations, 3);
    ASSERT_EQ(tracker->evidence.count, 2);
    ASSERT_TRUE(tracker->evidence.items[0].digits_lost >= 10);
    ASSERT_TRUE(strcmp(tracker->evidence.items[0].cause, "subtraction_cancellation") == 0);
    ASSERT_TRUE(tracker->worst_condition.condition_number >= 1.0e15);
    ASSERT_TRUE(strcmp(tracker->worst_condition.operation_name, "div") == 0);
    ASSERT_EQ(stability.level, HALA_EP_CATASTROPHIC);

    hala_ep_tracker_destroy(tracker);
    PASS();
}

TEST(tracker_flows_through_shared_memory_stats) {
    hala_ep_tracker_t* tracker;
    hala_mem_stats_t before;
    hala_mem_stats_t during;
    hala_mem_stats_t after;

    hala_mem_reset_stats();
    before = hala_mem_get_stats();
    ASSERT_EQ_I64(before.bytes_allocated, 0);

    tracker = hala_ep_tracker_create(1.0e-15, 1.0e-12);
    ASSERT_NOT_NULL(tracker);

    during = hala_mem_get_stats();
    ASSERT_TRUE(during.alloc_count > before.alloc_count);
    ASSERT_TRUE(during.bytes_allocated > 0);
    ASSERT_TRUE(during.peak_bytes >= during.bytes_allocated);

    hala_ep_tracker_destroy(tracker);

    after = hala_mem_get_stats();
    ASSERT_EQ_I64(after.bytes_allocated, 0);
    PASS();
}

int main(void) {
    TEST_SUITE_BEGIN("hala_numeric_error_propagation");

    RUN_TEST(budget_and_condition_tracking);
    RUN_TEST(jacobian_and_distortion_evidence);
    RUN_TEST(stability_finalize_assigns_level);
    RUN_TEST(tracker_records_cancellation_and_division_risks);
    RUN_TEST(tracker_flows_through_shared_memory_stats);

    TEST_SUITE_END();
    return g_tests_failed > 0 ? 1 : 0;
}
