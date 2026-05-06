#include "hola/algo/statistics.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace hola::algo {

namespace {

constexpr f64 kGaussianMadScale = 0.6744897501960817;

template <typename T>
f64 accumulate_mean(std::span<const T> values) {
    RunningMoments moments;
    for (T value : values) {
        moments.push(static_cast<f64>(value));
    }
    return moments.mean();
}

template <typename T>
f64 accumulate_mean_square(std::span<const T> values) {
    RunningMoments moments;
    for (T value : values) {
        moments.push(static_cast<f64>(value));
    }
    return moments.mean_square();
}

template <typename T>
f64 accumulate_variance_population(std::span<const T> values) {
    RunningMoments moments;
    for (T value : values) {
        moments.push(static_cast<f64>(value));
    }
    return moments.variance_population();
}

template <typename T>
f64 compute_percentile(std::span<const T> values, f64 fraction) {
    if (values.empty()) {
        return 0.0;
    }

    fraction = std::clamp(fraction, 0.0, 1.0);

    std::vector<f64> sorted;
    sorted.reserve(values.size());
    for (T value : values) {
        sorted.push_back(static_cast<f64>(value));
    }
    std::sort(sorted.begin(), sorted.end());

    if (sorted.size() == 1) {
        return sorted.front();
    }

    f64 index = fraction * static_cast<f64>(sorted.size() - 1);
    size_t lo = static_cast<size_t>(std::floor(index));
    size_t hi = static_cast<size_t>(std::ceil(index));
    if (lo == hi) {
        return sorted[lo];
    }

    f64 t = index - static_cast<f64>(lo);
    return sorted[lo] + (sorted[hi] - sorted[lo]) * t;
}

template <typename T>
f64 compute_mad(std::span<const T> values) {
    if (values.empty()) {
        return 0.0;
    }

    f64 center = compute_percentile(values, 0.5);
    std::vector<f64> deviations;
    deviations.reserve(values.size());
    for (T value : values) {
        deviations.push_back(std::abs(static_cast<f64>(value) - center));
    }
    return compute_percentile<f64>(std::span<const f64>(deviations.data(), deviations.size()), 0.5);
}

} // namespace

void RunningMoments::reset() {
    count_ = 0;
    mean_ = 0.0;
    m2_ = 0.0;
    sum_squares_ = 0.0;
}

void RunningMoments::push(f64 value) {
    ++count_;
    f64 delta = value - mean_;
    mean_ += delta / static_cast<f64>(count_);
    f64 delta2 = value - mean_;
    m2_ += delta * delta2;
    sum_squares_ += value * value;
}

f64 RunningMoments::mean() const {
    return count_ > 0 ? mean_ : 0.0;
}

f64 RunningMoments::mean_square() const {
    return count_ > 0 ? sum_squares_ / static_cast<f64>(count_) : 0.0;
}

f64 RunningMoments::variance_population() const {
    return count_ > 0 ? std::max(m2_ / static_cast<f64>(count_), 0.0) : 0.0;
}

f64 RunningMoments::variance_sample() const {
    return count_ > 1 ? std::max(m2_ / static_cast<f64>(count_ - 1), 0.0) : 0.0;
}

f64 RunningMoments::stddev_population() const {
    return std::sqrt(variance_population());
}

f64 RunningMoments::stddev_sample() const {
    return std::sqrt(variance_sample());
}

f64 RunningMoments::rms() const {
    return std::sqrt(mean_square());
}

f64 mean(std::span<const f32> values) {
    return accumulate_mean(values);
}

f64 mean(std::span<const f64> values) {
    return accumulate_mean(values);
}

f64 mean_square(std::span<const f32> values) {
    return accumulate_mean_square(values);
}

f64 mean_square(std::span<const f64> values) {
    return accumulate_mean_square(values);
}

f64 variance_population(std::span<const f32> values) {
    return accumulate_variance_population(values);
}

f64 variance_population(std::span<const f64> values) {
    return accumulate_variance_population(values);
}

f64 rms(std::span<const f32> values) {
    return std::sqrt(mean_square(values));
}

f64 rms(std::span<const f64> values) {
    return std::sqrt(mean_square(values));
}

f64 percentile(std::span<const f32> values, f64 fraction) {
    return compute_percentile(values, fraction);
}

f64 percentile(std::span<const f64> values, f64 fraction) {
    return compute_percentile(values, fraction);
}

f64 median(std::span<const f32> values) {
    return percentile(values, 0.5);
}

f64 median(std::span<const f64> values) {
    return percentile(values, 0.5);
}

f64 median_absolute_deviation(std::span<const f32> values) {
    return compute_mad(values);
}

f64 median_absolute_deviation(std::span<const f64> values) {
    return compute_mad(values);
}

f64 gaussian_sigma_from_mad(std::span<const f32> values) {
    f64 mad = median_absolute_deviation(values);
    return mad > 0.0 ? mad / kGaussianMadScale : 0.0;
}

f64 gaussian_sigma_from_mad(std::span<const f64> values) {
    f64 mad = median_absolute_deviation(values);
    return mad > 0.0 ? mad / kGaussianMadScale : 0.0;
}

} // namespace hola::algo
