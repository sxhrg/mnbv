// hola/diag/metrics.h - Runtime metrics collection
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <vector>
#include <memory>

namespace hola::diag {

// A named counter metric
class Counter {
public:
    explicit Counter(std::string name);
    void increment(i64 amount = 1);
    void reset();
    i64 value() const;
    const std::string& name() const { return name_; }
private:
    std::string name_;
    std::atomic<i64> value_{0};
};

// A named gauge metric (can go up and down)
class Gauge {
public:
    explicit Gauge(std::string name);
    void set(f64 value);
    void increment(f64 amount = 1.0);
    void decrement(f64 amount = 1.0);
    f64 value() const;
    const std::string& name() const { return name_; }
private:
    std::string name_;
    std::atomic<f64> value_{0.0};
};

// A histogram for tracking value distributions
class Histogram {
public:
    explicit Histogram(std::string name, std::vector<f64> bucket_boundaries = {});
    void observe(f64 value);
    i64 count() const;
    f64 sum() const;
    f64 mean() const;
    f64 min() const;
    f64 max() const;
    const std::string& name() const { return name_; }

    struct Bucket {
        f64 upper_bound;
        i64 count;
    };
    std::vector<Bucket> buckets() const;

private:
    std::string name_;
    std::vector<f64> boundaries_;
    mutable std::mutex mutex_;
    std::vector<i64> bucket_counts_;
    i64 count_ = 0;
    f64 sum_ = 0.0;
    f64 min_ = 1e300;
    f64 max_ = -1e300;
};

// Central metrics registry
class MetricsRegistry {
public:
    static MetricsRegistry& instance();

    Counter& counter(std::string_view name);
    Gauge& gauge(std::string_view name);
    Histogram& histogram(std::string_view name, std::vector<f64> boundaries = {});

    // Export all metrics as JSON
    Result<void> export_json(std::string_view path) const;

    // Get all metric names
    std::vector<std::string> counter_names() const;
    std::vector<std::string> gauge_names() const;
    std::vector<std::string> histogram_names() const;

    void clear();

private:
    MetricsRegistry() = default;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::unique_ptr<Counter>> counters_;
    std::unordered_map<std::string, std::unique_ptr<Gauge>> gauges_;
    std::unordered_map<std::string, std::unique_ptr<Histogram>> histograms_;
};

} // namespace hola::diag
