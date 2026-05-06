#include "hola/algo/timing.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>

#if defined(HOLA_PLATFORM_WINDOWS)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(HOLA_PLATFORM_MACOS)
#include <mach/mach_time.h>
#else
#include <time.h>
#endif

namespace hola::algo::timing {

namespace {

constexpr std::string_view kDomain = "algo_timing";

bool is_finite_number(f64 value) {
    return std::isfinite(value) != 0;
}

Result<i64> round_to_i64(long double value) {
    if (!std::isfinite(static_cast<double>(value))) {
        return Status::data_loss("Timing computation produced a non-finite value",
                                 std::string(kDomain));
    }

    constexpr long double kI64Min = static_cast<long double>(std::numeric_limits<i64>::min());
    constexpr long double kI64Max = static_cast<long double>(std::numeric_limits<i64>::max());
    if (value < kI64Min || value > kI64Max) {
        return Status::data_loss("Timing computation overflowed int64 range",
                                 std::string(kDomain));
    }
    return static_cast<i64>(std::llround(value));
}

} // namespace

Result<ClockSample> HighResClock::sample() {
#if defined(HOLA_PLATFORM_WINDOWS)
    LARGE_INTEGER frequency{};
    LARGE_INTEGER counter{};
    if (QueryPerformanceFrequency(&frequency) == 0 || frequency.QuadPart <= 0) {
        return Status::internal("QueryPerformanceFrequency failed", std::string(kDomain));
    }
    if (QueryPerformanceCounter(&counter) == 0) {
        return Status::internal("QueryPerformanceCounter failed", std::string(kDomain));
    }

    const long double tick_period =
        1'000'000'000.0L / static_cast<long double>(frequency.QuadPart);
    auto ns_res = round_to_i64(static_cast<long double>(counter.QuadPart) * tick_period);
    if (!ns_res.ok()) {
        return ns_res.error();
    }

    return ClockSample{ns_res.value(),
                       static_cast<i64>(counter.QuadPart),
                       static_cast<f64>(tick_period)};
#elif defined(HOLA_PLATFORM_MACOS)
    static mach_timebase_info_data_t timebase = [] {
        mach_timebase_info_data_t info{};
        (void)mach_timebase_info(&info);
        return info;
    }();

    const u64 ticks = mach_absolute_time();
    const long double scale =
        static_cast<long double>(timebase.numer) / static_cast<long double>(timebase.denom);
    auto ns_res = round_to_i64(static_cast<long double>(ticks) * scale);
    if (!ns_res.ok()) {
        return ns_res.error();
    }

    return ClockSample{ns_res.value(), static_cast<i64>(ticks), static_cast<f64>(scale)};
#else
    timespec ts{};
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return Status::internal("clock_gettime(CLOCK_MONOTONIC) failed", std::string(kDomain));
    }

    const long double ns = static_cast<long double>(ts.tv_sec) * 1'000'000'000.0L +
                           static_cast<long double>(ts.tv_nsec);
    auto ns_res = round_to_i64(ns);
    if (!ns_res.ok()) {
        return ns_res.error();
    }

    return ClockSample{ns_res.value(), ns_res.value(), 1.0};
#endif
}

Result<i64> HighResClock::now_ns() {
    auto sample_res = sample();
    if (!sample_res.ok()) {
        return sample_res.error();
    }
    return sample_res.value().monotonic_ns;
}

FramePacer::FramePacer(FramePacerOptions options) {
    (void)set_options(options);
}

Result<void> FramePacer::set_options(const FramePacerOptions& options) {
    if (options.target_interval_ns <= 0) {
        return Status::invalid_argument("Frame target interval must be positive",
                                        std::string(kDomain));
    }
    if (options.spin_margin_ns < 0 || options.sleep_margin_ns < 0) {
        return Status::invalid_argument("Frame pacing margins must be non-negative",
                                        std::string(kDomain));
    }
    if (options.sleep_margin_ns < options.spin_margin_ns) {
        return Status::invalid_argument("Sleep margin must be at least the spin margin",
                                        std::string(kDomain));
    }

    options_ = options;
    return {};
}

Result<void> FramePacer::set_target_fps(f64 frames_per_second) {
    if (!is_finite_number(frames_per_second) || frames_per_second <= 0.0) {
        return Status::invalid_argument("Target FPS must be finite and positive",
                                        std::string(kDomain));
    }

    const auto interval_res =
        round_to_i64(1'000'000'000.0L / static_cast<long double>(frames_per_second));
    if (!interval_res.ok()) {
        return interval_res.error();
    }

    FramePacerOptions updated = options_;
    updated.target_interval_ns = interval_res.value();
    return set_options(updated);
}

i64 FramePacer::advance_deadline(i64 deadline_ns) const {
    return deadline_ns + options_.target_interval_ns;
}

FrameWaitPlan FramePacer::plan(i64 now_ns, i64 deadline_ns) const {
    FrameWaitPlan wait_plan;
    if (now_ns >= deadline_ns) {
        wait_plan.overdue = true;
        return wait_plan;
    }

    wait_plan.remaining_ns = deadline_ns - now_ns;
    if (wait_plan.remaining_ns <= options_.spin_margin_ns) {
        wait_plan.spin_ns = wait_plan.remaining_ns;
        return wait_plan;
    }

    wait_plan.spin_ns = options_.spin_margin_ns;
    const i64 coarse_budget = wait_plan.remaining_ns - wait_plan.spin_ns;

    if (wait_plan.remaining_ns <= options_.sleep_margin_ns) {
        wait_plan.yield_ns = coarse_budget;
        return wait_plan;
    }

    wait_plan.coarse_sleep_ns = wait_plan.remaining_ns - options_.sleep_margin_ns;
    wait_plan.yield_ns = options_.sleep_margin_ns - wait_plan.spin_ns;
    return wait_plan;
}

AdaptiveEma::AdaptiveEma(AdaptiveEmaOptions options) {
    (void)set_options(options);
}

Result<void> AdaptiveEma::set_options(const AdaptiveEmaOptions& options) {
    if (!is_finite_number(options.min_alpha) || !is_finite_number(options.max_alpha) ||
        !is_finite_number(options.target_delta)) {
        return Status::invalid_argument("Adaptive EMA options must be finite",
                                        std::string(kDomain));
    }
    if (options.min_alpha <= 0.0 || options.max_alpha <= 0.0 || options.max_alpha > 1.0 ||
        options.min_alpha > options.max_alpha) {
        return Status::invalid_argument("Adaptive EMA alpha range is invalid",
                                        std::string(kDomain));
    }
    if (options.target_delta <= 0.0) {
        return Status::invalid_argument("Adaptive EMA target delta must be positive",
                                        std::string(kDomain));
    }

    options_ = options;
    return {};
}

void AdaptiveEma::reset() {
    value_ = 0.0;
    jitter_ = 0.0;
    last_alpha_ = 0.0;
    has_value_ = false;
}

Result<f64> AdaptiveEma::push(f64 sample) {
    if (!is_finite_number(sample)) {
        return Status::invalid_argument("Adaptive EMA sample must be finite",
                                        std::string(kDomain));
    }

    if (!has_value_) {
        has_value_ = true;
        value_ = sample;
        jitter_ = 0.0;
        last_alpha_ = 1.0;
        return value_;
    }

    const f64 delta = std::abs(sample - value_);
    const f64 normalized = std::clamp(delta / options_.target_delta, 0.0, 1.0);
    last_alpha_ =
        options_.min_alpha + (options_.max_alpha - options_.min_alpha) * normalized;
    value_ = last_alpha_ * sample + (1.0 - last_alpha_) * value_;
    jitter_ = 0.2 * delta + 0.8 * jitter_;
    return value_;
}

DriftEstimator::DriftEstimator(DriftEstimatorOptions options) {
    (void)set_options(options);
}

Result<void> DriftEstimator::set_options(const DriftEstimatorOptions& options) {
    if (options.max_observations == 0) {
        return Status::invalid_argument("Drift estimator requires at least one observation slot",
                                        std::string(kDomain));
    }
    if (!is_finite_number(options.stable_rms_error) || options.stable_rms_error < 0.0) {
        return Status::invalid_argument("Stable RMS error threshold must be finite and non-negative",
                                        std::string(kDomain));
    }

    options_ = options;
    if (observations_.size() > options_.max_observations) {
        observations_.erase(observations_.begin(),
                            observations_.begin() +
                                static_cast<std::ptrdiff_t>(observations_.size() -
                                                            options_.max_observations));
    }
    return {};
}

void DriftEstimator::reset() {
    observations_.clear();
}

Result<DriftEstimate> DriftEstimator::observe(i64 local_time, i64 reference_time) {
    if (!observations_.empty()) {
        const Observation& last = observations_.back();
        if (local_time <= last.local_time) {
            return Status::invalid_argument(
                "Drift observations must advance monotonically in local time",
                std::string(kDomain));
        }
        if (reference_time <= last.reference_time) {
            return Status::invalid_argument(
                "Drift observations must advance monotonically in reference time",
                std::string(kDomain));
        }
    }

    observations_.push_back({local_time, reference_time});
    if (observations_.size() > options_.max_observations) {
        observations_.erase(observations_.begin());
    }
    return compute(local_time);
}

Result<DriftEstimate> DriftEstimator::estimate(i64 local_time) const {
    return compute(local_time);
}

Result<DriftEstimate> DriftEstimator::compute(i64 local_time) const {
    if (observations_.empty()) {
        return Status::failed_precondition("Drift estimation requires at least one observation",
                                           std::string(kDomain));
    }

    DriftEstimate estimate;
    estimate.local_time = local_time;
    estimate.reference_time = observations_.back().reference_time;
    estimate.observation_count = observations_.size();

    long double slope = 1.0L;
    long double intercept = static_cast<long double>(observations_.front().reference_time) -
                            static_cast<long double>(observations_.front().local_time);

    if (observations_.size() >= 2) {
        const long double n = static_cast<long double>(observations_.size());
        long double sum_x = 0.0L;
        long double sum_y = 0.0L;
        long double sum_xx = 0.0L;
        long double sum_xy = 0.0L;

        for (const Observation& observation : observations_) {
            const long double x = static_cast<long double>(observation.local_time);
            const long double y = static_cast<long double>(observation.reference_time);
            sum_x += x;
            sum_y += y;
            sum_xx += x * x;
            sum_xy += x * y;
        }

        const long double denominator = n * sum_xx - sum_x * sum_x;
        if (std::abs(denominator) > std::numeric_limits<long double>::epsilon()) {
            slope = (n * sum_xy - sum_x * sum_y) / denominator;
            intercept = (sum_y - slope * sum_x) / n;
        }
    }

    if (!std::isfinite(static_cast<double>(slope)) ||
        !std::isfinite(static_cast<double>(intercept)) || slope <= 0.0L) {
        return Status::data_loss("Drift regression produced an invalid solution",
                                 std::string(kDomain));
    }

    const long double predicted_reference =
        intercept + slope * static_cast<long double>(local_time);
    auto predicted_res = round_to_i64(predicted_reference);
    if (!predicted_res.ok()) {
        return predicted_res.error();
    }

    estimate.predicted_reference_time = predicted_res.value();
    estimate.offset = estimate.predicted_reference_time - local_time;
    estimate.slope = static_cast<f64>(slope);
    estimate.intercept = static_cast<f64>(intercept);
    estimate.drift_ppm = (estimate.slope - 1.0) * 1'000'000.0;

    long double residual_sq_sum = 0.0L;
    for (const Observation& observation : observations_) {
        const long double predicted =
            intercept + slope * static_cast<long double>(observation.local_time);
        const long double residual =
            predicted - static_cast<long double>(observation.reference_time);
        residual_sq_sum += residual * residual;
    }

    estimate.rms_error =
        std::sqrt(static_cast<f64>(residual_sq_sum /
                                   static_cast<long double>(observations_.size())));
    estimate.stable = observations_.size() >= 4 &&
                      estimate.rms_error <= options_.stable_rms_error;
    return estimate;
}

VideoSyncPlanner::VideoSyncPlanner(SyncPolicy policy) {
    (void)set_policy(policy);
}

Result<void> VideoSyncPlanner::set_policy(const SyncPolicy& policy) {
    if (policy.hold_threshold_ns < 0 || policy.drop_threshold_ns < 0) {
        return Status::invalid_argument("Sync policy thresholds must be non-negative",
                                        std::string(kDomain));
    }
    if (policy.hold_threshold_ns > policy.drop_threshold_ns) {
        return Status::invalid_argument("Hold threshold must not exceed drop threshold",
                                        std::string(kDomain));
    }

    policy_ = policy;
    return {};
}

SyncDecision VideoSyncPlanner::decide(i64 master_time_ns, i64 frame_pts_ns) const {
    SyncDecision decision;
    decision.master_time_ns = master_time_ns;
    decision.frame_pts_ns = frame_pts_ns;
    decision.sync_error_ns = frame_pts_ns - master_time_ns;

    if (decision.sync_error_ns > policy_.hold_threshold_ns) {
        decision.action = SyncAction::Hold;
        decision.recommended_wait_ns = decision.sync_error_ns;
        return decision;
    }

    if (decision.sync_error_ns < -policy_.drop_threshold_ns) {
        decision.action = SyncAction::Drop;
        return decision;
    }

    decision.action = SyncAction::Display;
    return decision;
}

} // namespace hola::algo::timing
