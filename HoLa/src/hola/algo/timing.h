#pragma once

#include "hola/core/status.h"
#include "hola/core/types.h"

#include <cstddef>
#include <vector>

namespace hola::algo::timing {

struct ClockSample {
    i64 monotonic_ns = 0;
    i64 raw_ticks = 0;
    f64 tick_period_ns = 0.0;
};

class HighResClock {
public:
    static Result<ClockSample> sample();
    static Result<i64> now_ns();
};

struct FrameWaitPlan {
    i64 remaining_ns = 0;
    i64 coarse_sleep_ns = 0;
    i64 yield_ns = 0;
    i64 spin_ns = 0;
    bool overdue = false;
};

struct FramePacerOptions {
    i64 target_interval_ns = 16'666'667;
    i64 sleep_margin_ns = 2'000'000;
    i64 spin_margin_ns = 500'000;
};

class FramePacer {
public:
    explicit FramePacer(FramePacerOptions options = {});

    Result<void> set_options(const FramePacerOptions& options);
    Result<void> set_target_fps(f64 frames_per_second);

    const FramePacerOptions& options() const { return options_; }
    i64 target_interval_ns() const { return options_.target_interval_ns; }

    i64 advance_deadline(i64 deadline_ns) const;
    FrameWaitPlan plan(i64 now_ns, i64 deadline_ns) const;

private:
    FramePacerOptions options_;
};

struct AdaptiveEmaOptions {
    f64 min_alpha = 0.1;
    f64 max_alpha = 0.35;
    f64 target_delta = 1'000'000.0;
};

class AdaptiveEma {
public:
    explicit AdaptiveEma(AdaptiveEmaOptions options = {});

    Result<void> set_options(const AdaptiveEmaOptions& options);
    void reset();

    bool has_value() const { return has_value_; }
    f64 value() const { return value_; }
    f64 jitter() const { return jitter_; }
    f64 last_alpha() const { return last_alpha_; }

    Result<f64> push(f64 sample);

private:
    AdaptiveEmaOptions options_;
    f64 value_ = 0.0;
    f64 jitter_ = 0.0;
    f64 last_alpha_ = 0.0;
    bool has_value_ = false;
};

struct DriftEstimate {
    i64 local_time = 0;
    i64 reference_time = 0;
    i64 predicted_reference_time = 0;
    i64 offset = 0;
    f64 slope = 1.0;
    f64 intercept = 0.0;
    f64 drift_ppm = 0.0;
    f64 rms_error = 0.0;
    size_t observation_count = 0;
    bool stable = false;
};

struct DriftEstimatorOptions {
    size_t max_observations = 32;
    f64 stable_rms_error = 4.0;
};

class DriftEstimator {
public:
    explicit DriftEstimator(DriftEstimatorOptions options = {});

    Result<void> set_options(const DriftEstimatorOptions& options);
    const DriftEstimatorOptions& options() const { return options_; }

    void reset();
    size_t observation_count() const { return observations_.size(); }

    Result<DriftEstimate> observe(i64 local_time, i64 reference_time);
    Result<DriftEstimate> estimate(i64 local_time) const;

private:
    struct Observation {
        i64 local_time = 0;
        i64 reference_time = 0;
    };

    Result<DriftEstimate> compute(i64 local_time) const;

    DriftEstimatorOptions options_;
    std::vector<Observation> observations_;
};

enum class SyncAction : i32 {
    Hold = 0,
    Display,
    Drop,
};

struct SyncPolicy {
    i64 hold_threshold_ns = 1'000'000;
    i64 drop_threshold_ns = 15'000'000;
};

struct SyncDecision {
    SyncAction action = SyncAction::Display;
    i64 master_time_ns = 0;
    i64 frame_pts_ns = 0;
    i64 sync_error_ns = 0;
    i64 recommended_wait_ns = 0;
};

class VideoSyncPlanner {
public:
    explicit VideoSyncPlanner(SyncPolicy policy = {});

    Result<void> set_policy(const SyncPolicy& policy);
    const SyncPolicy& policy() const { return policy_; }

    SyncDecision decide(i64 master_time_ns, i64 frame_pts_ns) const;

private:
    SyncPolicy policy_;
};

} // namespace hola::algo::timing
