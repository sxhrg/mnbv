// hola/diag/leak_detector.h - Memory leak detection
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>

namespace hola::diag {

struct AllocationInfo {
    void* address = nullptr;
    size_t size = 0;
    std::string tag;
    std::string location;       // file:line
    i64 timestamp = 0;
    i64 sequence = 0;           // allocation order
};

class LeakDetector {
public:
    static LeakDetector& instance();

    // Track allocations
    void on_alloc(void* ptr, size_t size, std::string_view tag = "", std::string_view location = "");
    void on_free(void* ptr);

    // Enable/disable tracking
    void set_enabled(bool enabled) { enabled_ = enabled; }
    bool is_enabled() const { return enabled_; }

    // Get current allocations (potential leaks)
    std::vector<AllocationInfo> current_allocations() const;

    // Get allocations by tag
    std::vector<AllocationInfo> allocations_by_tag(std::string_view tag) const;

    // Stats
    i64 total_allocated() const { return total_allocated_; }
    i64 total_freed() const { return total_freed_; }
    i64 current_bytes() const { return current_bytes_; }
    i64 peak_bytes() const { return peak_bytes_; }
    i64 allocation_count() const { return alloc_count_; }

    // Generate leak report
    struct LeakReport {
        std::vector<AllocationInfo> leaks;
        i64 total_leaked_bytes = 0;
        i32 leak_count = 0;
        std::string to_text() const;
        std::string to_json() const;
    };
    LeakReport generate_report() const;

    // Reset
    void reset();

    // Signal on suspicious allocation (very large, etc.)
    Signal<AllocationInfo> on_suspicious_alloc;

private:
    LeakDetector() = default;
    mutable std::mutex mutex_;
    std::unordered_map<uintptr_t, AllocationInfo> allocations_;
    bool enabled_ = false;
    i64 total_allocated_ = 0;
    i64 total_freed_ = 0;
    i64 current_bytes_ = 0;
    i64 peak_bytes_ = 0;
    i64 alloc_count_ = 0;
    i64 next_sequence_ = 0;
};

// RAII scope for leak detection
class LeakCheckScope {
public:
    explicit LeakCheckScope(std::string_view name);
    ~LeakCheckScope();

    // Get leaks detected during this scope
    LeakDetector::LeakReport report() const;

private:
    std::string name_;
    i64 start_sequence_;
};

// Macros for tracked allocation
#define HOLA_TRACK_ALLOC(ptr, size) \
    ::hola::diag::LeakDetector::instance().on_alloc(ptr, size, "", __FILE__ ":" + std::to_string(__LINE__))
#define HOLA_TRACK_FREE(ptr) \
    ::hola::diag::LeakDetector::instance().on_free(ptr)
#define HOLA_TRACK_ALLOC_TAG(ptr, size, tag) \
    ::hola::diag::LeakDetector::instance().on_alloc(ptr, size, tag)

} // namespace hola::diag
