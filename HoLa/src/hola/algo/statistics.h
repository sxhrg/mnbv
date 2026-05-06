#pragma once

#include "hola/algo/types.h"

#include <span>

namespace hola::algo {

class RunningMoments {
public:
    void reset();
    void push(f64 value);

    bool empty() const { return count_ == 0; }
    i64 count() const { return count_; }

    f64 mean() const;
    f64 mean_square() const;
    f64 variance_population() const;
    f64 variance_sample() const;
    f64 stddev_population() const;
    f64 stddev_sample() const;
    f64 rms() const;

private:
    i64 count_ = 0;
    f64 mean_ = 0.0;
    f64 m2_ = 0.0;
    f64 sum_squares_ = 0.0;
};

f64 mean(std::span<const f32> values);
f64 mean(std::span<const f64> values);

f64 mean_square(std::span<const f32> values);
f64 mean_square(std::span<const f64> values);

f64 variance_population(std::span<const f32> values);
f64 variance_population(std::span<const f64> values);

f64 rms(std::span<const f32> values);
f64 rms(std::span<const f64> values);

f64 percentile(std::span<const f32> values, f64 fraction);
f64 percentile(std::span<const f64> values, f64 fraction);

f64 median(std::span<const f32> values);
f64 median(std::span<const f64> values);

f64 median_absolute_deviation(std::span<const f32> values);
f64 median_absolute_deviation(std::span<const f64> values);

f64 gaussian_sigma_from_mad(std::span<const f32> values);
f64 gaussian_sigma_from_mad(std::span<const f64> values);

} // namespace hola::algo
