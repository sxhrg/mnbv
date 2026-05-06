// hola/diag/leak_detector.cpp - Memory leak detection implementation
#include "hola/diag/leak_detector.h"
#include "hola/core/json_writer.h"

#include <algorithm>
#include <chrono>
#include <sstream>

namespace hola::diag {

// ============================================================================
// LeakDetector
// ============================================================================

LeakDetector& LeakDetector::instance() {
    static LeakDetector inst;
    return inst;
}

void LeakDetector::on_alloc(void* ptr, size_t size, std::string_view tag, std::string_view location) {
    if (!enabled_ || !ptr) return;

    std::lock_guard<std::mutex> lock(mutex_);

    AllocationInfo info;
    info.address = ptr;
    info.size = size;
    info.tag = std::string(tag);
    info.location = std::string(location);
    info.timestamp = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    info.sequence = next_sequence_++;

    allocations_[reinterpret_cast<uintptr_t>(ptr)] = info;

    total_allocated_ += static_cast<i64>(size);
    current_bytes_ += static_cast<i64>(size);
    alloc_count_++;

    if (current_bytes_ > peak_bytes_) {
        peak_bytes_ = current_bytes_;
    }

    // Fire suspicious allocation signal for very large allocations (>100MB)
    constexpr size_t suspicious_threshold = 100 * 1024 * 1024;
    if (size > suspicious_threshold) {
        on_suspicious_alloc.emit(info);
    }
}

void LeakDetector::on_free(void* ptr) {
    if (!enabled_ || !ptr) return;

    std::lock_guard<std::mutex> lock(mutex_);

    auto it = allocations_.find(reinterpret_cast<uintptr_t>(ptr));
    if (it != allocations_.end()) {
        i64 sz = static_cast<i64>(it->second.size);
        total_freed_ += sz;
        current_bytes_ -= sz;
        allocations_.erase(it);
    }
}

std::vector<AllocationInfo> LeakDetector::current_allocations() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<AllocationInfo> result;
    result.reserve(allocations_.size());
    for (const auto& [addr, info] : allocations_) {
        result.push_back(info);
    }
    // Sort by sequence for deterministic output
    std::sort(result.begin(), result.end(),
        [](const AllocationInfo& a, const AllocationInfo& b) {
            return a.sequence < b.sequence;
        });
    return result;
}

std::vector<AllocationInfo> LeakDetector::allocations_by_tag(std::string_view tag) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<AllocationInfo> result;
    for (const auto& [addr, info] : allocations_) {
        if (info.tag == tag) {
            result.push_back(info);
        }
    }
    std::sort(result.begin(), result.end(),
        [](const AllocationInfo& a, const AllocationInfo& b) {
            return a.sequence < b.sequence;
        });
    return result;
}

LeakDetector::LeakReport LeakDetector::generate_report() const {
    std::lock_guard<std::mutex> lock(mutex_);

    LeakReport report;
    report.leak_count = static_cast<i32>(allocations_.size());
    report.total_leaked_bytes = 0;

    for (const auto& [addr, info] : allocations_) {
        report.leaks.push_back(info);
        report.total_leaked_bytes += static_cast<i64>(info.size);
    }

    std::sort(report.leaks.begin(), report.leaks.end(),
        [](const AllocationInfo& a, const AllocationInfo& b) {
            return a.sequence < b.sequence;
        });

    return report;
}

void LeakDetector::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    allocations_.clear();
    total_allocated_ = 0;
    total_freed_ = 0;
    current_bytes_ = 0;
    peak_bytes_ = 0;
    alloc_count_ = 0;
    next_sequence_ = 0;
}

// ============================================================================
// LeakReport serialization
// ============================================================================

std::string LeakDetector::LeakReport::to_text() const {
    std::ostringstream ss;
    ss << "=== Leak Report ===\n";
    ss << "Leak count: " << leak_count << "\n";
    ss << "Total leaked: " << total_leaked_bytes << " bytes\n";
    ss << "\n";

    for (const auto& leak : leaks) {
        ss << "  [#" << leak.sequence << "] "
           << leak.size << " bytes at " << leak.address;
        if (!leak.tag.empty()) {
            ss << " tag=\"" << leak.tag << "\"";
        }
        if (!leak.location.empty()) {
            ss << " at " << leak.location;
        }
        ss << "\n";
    }

    ss << "===================\n";
    return ss.str();
}

std::string LeakDetector::LeakReport::to_json() const {
    JsonWriter jw;
    jw.begin_object();
    jw.write("leak_count", static_cast<i64>(leak_count));
    jw.write("total_leaked_bytes", total_leaked_bytes);

    jw.key("leaks");
    jw.begin_array();
    for (const auto& leak : leaks) {
        jw.begin_object();
        jw.write("sequence", leak.sequence);
        jw.write("size", static_cast<i64>(leak.size));
        jw.write("tag", leak.tag);
        jw.write("location", leak.location);
        jw.write("timestamp", leak.timestamp);
        jw.end_object();
    }
    jw.end_array();

    jw.end_object();
    return jw.to_string();
}

// ============================================================================
// LeakCheckScope
// ============================================================================

LeakCheckScope::LeakCheckScope(std::string_view name)
    : name_(name)
{
    auto& ld = LeakDetector::instance();
    start_sequence_ = ld.allocation_count();
}

LeakCheckScope::~LeakCheckScope() {
    // Destructor intentionally does not auto-report; use report() explicitly
}

LeakDetector::LeakReport LeakCheckScope::report() const {
    auto all = LeakDetector::instance().current_allocations();

    LeakDetector::LeakReport rpt;
    for (const auto& info : all) {
        if (info.sequence >= start_sequence_) {
            rpt.leaks.push_back(info);
            rpt.total_leaked_bytes += static_cast<i64>(info.size);
        }
    }
    rpt.leak_count = static_cast<i32>(rpt.leaks.size());
    return rpt;
}

} // namespace hola::diag
