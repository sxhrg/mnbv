#include "test_framework.h"

#include "hola/algo/timing.h"

using namespace hola;

TEST(algo_timing_clock_is_monotonic) {
    auto first_res = algo::timing::HighResClock::now_ns();
    ASSERT_TRUE(first_res.ok());
    auto second_res = algo::timing::HighResClock::now_ns();
    ASSERT_TRUE(second_res.ok());
    ASSERT_TRUE(second_res.value() >= first_res.value());
    return true;
}

TEST(algo_timing_frame_pacer_splits_wait_budget) {
    algo::timing::FramePacer pacer;
    ASSERT_TRUE(pacer.set_options({16'666'667, 2'000'000, 500'000}).ok());

    const auto plan = pacer.plan(10'000'000, 20'000'000);
    ASSERT_EQ(plan.remaining_ns, 10'000'000);
    ASSERT_EQ(plan.coarse_sleep_ns, 8'000'000);
    ASSERT_EQ(plan.yield_ns, 1'500'000);
    ASSERT_EQ(plan.spin_ns, 500'000);
    ASSERT_TRUE(!plan.overdue);
    return true;
}

TEST(algo_timing_adaptive_ema_responds_more_to_large_deltas) {
    algo::timing::AdaptiveEma ema({0.1, 0.4, 10.0});
    ASSERT_TRUE(ema.push(100.0).ok());
    ASSERT_TRUE(ema.push(101.0).ok());
    const auto small_alpha = ema.last_alpha();
    const auto after_small_delta = ema.value();

    ASSERT_TRUE(ema.push(140.0).ok());
    ASSERT_TRUE(ema.last_alpha() > small_alpha);
    ASSERT_TRUE(ema.value() > after_small_delta);
    return true;
}

TEST(algo_timing_drift_estimator_matches_linear_sync_trace) {
    algo::timing::DriftEstimator estimator({8, 12.0});
    ASSERT_TRUE(estimator.observe(0, 100).ok());
    ASSERT_TRUE(estimator.observe(48'000, 48'120).ok());
    ASSERT_TRUE(estimator.observe(96'000, 96'140).ok());
    ASSERT_TRUE(estimator.observe(144'000, 144'160).ok());

    auto estimate_res = estimator.estimate(192'000);
    ASSERT_TRUE(estimate_res.ok());
    const auto& estimate = estimate_res.value();
    ASSERT_TRUE(estimate.stable);
    ASSERT_EQ(estimate.predicted_reference_time, 192'180);
    ASSERT_NEAR(estimate.drift_ppm, 416.6666667, 0.05);
    return true;
}

TEST(algo_timing_video_sync_planner_selects_hold_display_drop) {
    algo::timing::VideoSyncPlanner planner({1'000'000, 15'000'000});

    const auto hold = planner.decide(10'000'000, 12'500'000);
    ASSERT_EQ(static_cast<i32>(hold.action), static_cast<i32>(algo::timing::SyncAction::Hold));
    ASSERT_EQ(hold.recommended_wait_ns, 2'500'000);

    const auto display = planner.decide(10'000'000, 10'500'000);
    ASSERT_EQ(static_cast<i32>(display.action),
              static_cast<i32>(algo::timing::SyncAction::Display));

    const auto drop = planner.decide(20'000'000, 3'000'000);
    ASSERT_EQ(static_cast<i32>(drop.action), static_cast<i32>(algo::timing::SyncAction::Drop));
    return true;
}
