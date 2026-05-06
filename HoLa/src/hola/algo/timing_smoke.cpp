#include "hola/algo/timing.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::algo::timing;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

void require_near(f64 actual, f64 expected, f64 epsilon, const std::string& message) {
    if (std::fabs(actual - expected) > epsilon) {
        fail(message);
    }
}

void assert_clock_is_monotonic() {
    const i64 first = require_ok(HighResClock::now_ns(), "clock sample 1 failed");
    const i64 second = require_ok(HighResClock::now_ns(), "clock sample 2 failed");
    require(second >= first, "high-resolution clock must be monotonic");
}

void assert_frame_pacer_plan() {
    FramePacer pacer;
    require_ok(pacer.set_options({16'666'667, 2'000'000, 500'000}),
               "frame pacer option setup failed");
    const FrameWaitPlan plan = pacer.plan(10'000'000, 20'000'000);
    require(plan.remaining_ns == 10'000'000, "frame pacer remaining budget mismatch");
    require(plan.coarse_sleep_ns == 8'000'000, "frame pacer coarse sleep budget mismatch");
    require(plan.yield_ns == 1'500'000, "frame pacer yield budget mismatch");
    require(plan.spin_ns == 500'000, "frame pacer spin budget mismatch");

    const FrameWaitPlan overdue = pacer.plan(21'000'000, 20'000'000);
    require(overdue.overdue, "frame pacer should report overdue deadlines");
}

void assert_adaptive_ema_behavior() {
    AdaptiveEma ema({0.1, 0.4, 10.0});
    require_ok(ema.push(100.0), "ema seed failed");
    require_ok(ema.push(101.0), "ema small delta update failed");
    const f64 small_alpha = ema.last_alpha();
    const f64 value_after_small_delta = ema.value();

    require_ok(ema.push(140.0), "ema large delta update failed");
    require(ema.last_alpha() > small_alpha, "large deltas should produce a larger alpha");
    require(ema.value() > value_after_small_delta, "ema should move toward the new sample");
}

void assert_drift_estimator_behavior() {
    DriftEstimator estimator({8, 12.0});
    require_ok(estimator.observe(0, 100), "drift observation 1 failed");
    require_ok(estimator.observe(48'000, 48'120), "drift observation 2 failed");
    require_ok(estimator.observe(96'000, 96'140), "drift observation 3 failed");
    require_ok(estimator.observe(144'000, 144'160), "drift observation 4 failed");

    const DriftEstimate estimate =
        require_ok(estimator.estimate(192'000), "drift estimate query failed");
    require(estimate.stable, "drift estimate should be stable for linear observations");
    require(estimate.predicted_reference_time == 192'180,
            "drift estimate predicted reference mismatch");
    require_near(estimate.drift_ppm, 416.6666667, 0.05, "drift estimate ppm mismatch");
}

void assert_video_sync_planner_behavior() {
    VideoSyncPlanner planner({1'000'000, 15'000'000});

    const SyncDecision hold = planner.decide(10'000'000, 12'500'000);
    require(hold.action == SyncAction::Hold, "video sync planner should hold early frames");
    require(hold.recommended_wait_ns == 2'500'000, "video sync hold wait mismatch");

    const SyncDecision display = planner.decide(10'000'000, 10'500'000);
    require(display.action == SyncAction::Display,
            "video sync planner should display in-threshold frames");

    const SyncDecision drop = planner.decide(20'000'000, 3'000'000);
    require(drop.action == SyncAction::Drop, "video sync planner should drop stale frames");
}

} // namespace

int main() {
    assert_clock_is_monotonic();
    assert_frame_pacer_plan();
    assert_adaptive_ema_behavior();
    assert_drift_estimator_behavior();
    assert_video_sync_planner_behavior();

    std::cout << "algo_timing_smoke_ok" << std::endl;
    return 0;
}
