// hola/diag/metrics.cpp - Runtime metrics implementation
#include "hola/diag/metrics.h"
#include "hola/core/json_writer.h"

#include <fstream>
#include <algorithm>

namespace hola::diag {

// ============================================================
// Counter
// ============================================================

Counter::Counter(std::string name) : name_(std::move(name)) {}

void Counter::increment(i64 amount) {
    value_.fetch_add(amount, std::memory_order_relaxed);
}

void Counter::reset() {
    value_.store(0, std::memory_order_relaxed);
}

i64 Counter::value() const {
    return value_.load(std::memory_order_relaxed);
}

// ============================================================
// Gauge
// ============================================================

Gauge::Gauge(std::string name) : name_(std::move(name)) {}

void Gauge::set(f64 value) {
    value_.store(value, std::memory_order_relaxed);
}

void Gauge::increment(f64 amount) {
    f64 old = value_.load(std::memory_order_relaxed);
    while (!value_.compare_exchange_weak(old, old + amount, std::memory_order_relaxed)) {}
}

void Gauge::decrement(f64 amount) {
    f64 old = value_.load(std::memory_order_relaxed);
    while (!value_.compare_exchange_weak(old, old - amount, std::memory_order_relaxed)) {}
}

f64 Gauge::value() const {
    return value_.load(std::memory_order_relaxed);
}

// ============================================================
// Histogram
// ============================================================

Histogram::Histogram(std::string name, std::vector<f64> bucket_boundaries)
    : name_(std::move(name))
    , boundaries_(std::move(bucket_boundaries))
{
    std::sort(boundaries_.begin(), boundaries_.end());
    bucket_counts_.resize(boundaries_.size() + 1, 0); // +1 for the +Inf bucket
}

void Histogram::observe(f64 value) {
    std::lock_guard<std::mutex> lock(mutex_);
    ++count_;
    sum_ += value;
    if (value < min_) min_ = value;
    if (value > max_) max_ = value;

    // Find the bucket this value falls into
    bool placed = false;
    for (size_t i = 0; i < boundaries_.size(); ++i) {
        if (value <= boundaries_[i]) {
            ++bucket_counts_[i];
            placed = true;
            break;
        }
    }
    if (!placed) {
        ++bucket_counts_.back(); // +Inf bucket
    }
}

i64 Histogram::count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return count_;
}

f64 Histogram::sum() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sum_;
}

f64 Histogram::mean() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (count_ == 0) return 0.0;
    return sum_ / static_cast<f64>(count_);
}

f64 Histogram::min() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (count_ == 0) return 0.0;
    return min_;
}

f64 Histogram::max() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (count_ == 0) return 0.0;
    return max_;
}

std::vector<Histogram::Bucket> Histogram::buckets() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Bucket> result;
    result.reserve(boundaries_.size() + 1);
    for (size_t i = 0; i < boundaries_.size(); ++i) {
        result.push_back({boundaries_[i], bucket_counts_[i]});
    }
    result.push_back({1e300, bucket_counts_.back()}); // +Inf
    return result;
}

// ============================================================
// MetricsRegistry
// ============================================================

MetricsRegistry& MetricsRegistry::instance() {
    static MetricsRegistry inst;
    return inst;
}

Counter& MetricsRegistry::counter(std::string_view name) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string key(name);
    auto it = counters_.find(key);
    if (it == counters_.end()) {
        auto [inserted, _] = counters_.emplace(key, std::make_unique<Counter>(key));
        return *inserted->second;
    }
    return *it->second;
}

Gauge& MetricsRegistry::gauge(std::string_view name) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string key(name);
    auto it = gauges_.find(key);
    if (it == gauges_.end()) {
        auto [inserted, _] = gauges_.emplace(key, std::make_unique<Gauge>(key));
        return *inserted->second;
    }
    return *it->second;
}

Histogram& MetricsRegistry::histogram(std::string_view name, std::vector<f64> boundaries) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string key(name);
    auto it = histograms_.find(key);
    if (it == histograms_.end()) {
        auto [inserted, _] = histograms_.emplace(key, std::make_unique<Histogram>(key, std::move(boundaries)));
        return *inserted->second;
    }
    return *it->second;
}

Result<void> MetricsRegistry::export_json(std::string_view path) const {
    std::lock_guard<std::mutex> lock(mutex_);

    JsonWriter jw;
    jw.begin_object();

    // Counters
    jw.key("counters");
    jw.begin_object();
    for (auto& [name, c] : counters_) {
        jw.write(name, c->value());
    }
    jw.end_object();

    // Gauges
    jw.key("gauges");
    jw.begin_object();
    for (auto& [name, g] : gauges_) {
        jw.write(name, g->value());
    }
    jw.end_object();

    // Histograms
    jw.key("histograms");
    jw.begin_object();
    for (auto& [name, h] : histograms_) {
        jw.key(name);
        jw.begin_object();
        jw.write("count", h->count());
        jw.write("sum", h->sum());
        jw.write("mean", h->mean());
        jw.write("min", h->min());
        jw.write("max", h->max());
        jw.key("buckets");
        jw.begin_array();
        for (auto& b : h->buckets()) {
            jw.begin_object();
            jw.write("upper_bound", b.upper_bound);
            jw.write("count", b.count);
            jw.end_object();
        }
        jw.end_array();
        jw.end_object();
    }
    jw.end_object();

    jw.end_object();

    std::ofstream out(std::string(path), std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        return Status::io_error("Failed to open file for metrics export", "diag");
    }
    out << jw.to_string();
    out.close();

    return Result<void>{};
}

std::vector<std::string> MetricsRegistry::counter_names() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> names;
    names.reserve(counters_.size());
    for (auto& [k, _] : counters_) names.push_back(k);
    return names;
}

std::vector<std::string> MetricsRegistry::gauge_names() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> names;
    names.reserve(gauges_.size());
    for (auto& [k, _] : gauges_) names.push_back(k);
    return names;
}

std::vector<std::string> MetricsRegistry::histogram_names() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> names;
    names.reserve(histograms_.size());
    for (auto& [k, _] : histograms_) names.push_back(k);
    return names;
}

void MetricsRegistry::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    counters_.clear();
    gauges_.clear();
    histograms_.clear();
}

} // namespace hola::diag
