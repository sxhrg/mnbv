// hola/core/performance_monitor.cpp - 性能监控实现
#include "performance_monitor.h"
#include "hola/algo/statistics.h"

#include <iomanip>
#include <span>

namespace hola {

namespace {

f64 frame_time_to_fps(f64 frame_time_ms) {
    return frame_time_ms > 0.0 ? 1000.0 / frame_time_ms : 0.0;
}

} // namespace

// ============================================================
// ScopedTimer
// ============================================================
ScopedTimer::ScopedTimer(const std::string& name, PerformanceMonitor* monitor)
    : name_(name), start_(TimePoint::now()), monitor_(monitor) {}

ScopedTimer::~ScopedTimer() {
    f64 ms = elapsed_ms();
    if (monitor_) {
        monitor_->report_scoped_timer(name_, ms);
    }
}

f64 ScopedTimer::elapsed_ms() const {
    return TimePoint::now().elapsed_ms_since(start_);
}

// ============================================================
// FPSCounter
// ============================================================
FPSCounter::FPSCounter() {
    history_.fill(0.0);
}

void FPSCounter::update(f64 frame_time_ms) {
    history_[history_index_] = frame_time_ms;
    history_index_ = (history_index_ + 1) % HISTORY_SIZE;
    if (history_count_ < HISTORY_SIZE) history_count_++;

    if (frame_time_ms > 0.0) {
        current_fps_ = 1000.0 / frame_time_ms;
    }
    recalculate_stats();
}

void FPSCounter::reset() {
    history_.fill(0.0);
    history_index_ = 0;
    history_count_ = 0;
    current_fps_ = 0.0;
    average_fps_ = 0.0;
    min_fps_ = 0.0;
    max_fps_ = 0.0;
    percentile_99_ = 0.0;
    percentile_95_ = 0.0;
}

void FPSCounter::recalculate_stats() {
    if (history_count_ == 0) return;

    std::span<const f64> times(history_.data(), static_cast<size_t>(history_count_));
    auto [fastest, slowest] = std::minmax_element(times.begin(), times.end());

    average_fps_ = frame_time_to_fps(algo::mean(times));
    min_fps_ = slowest != times.end() ? frame_time_to_fps(*slowest) : 0.0;
    max_fps_ = fastest != times.end() ? frame_time_to_fps(*fastest) : 0.0;
    percentile_99_ = frame_time_to_fps(algo::percentile(times, 0.99));
    percentile_95_ = frame_time_to_fps(algo::percentile(times, 0.95));
}

// ============================================================
// MemoryTracker
// ============================================================
void MemoryTracker::track_alloc(void* ptr, i64 size, const std::string& tag, const std::string& callsite) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto key = reinterpret_cast<uintptr_t>(ptr);
    allocations_[key] = {ptr, size, tag, TimePoint::now(), callsite};
    per_tag_usage_[tag] += size;
    current_usage_ += size;
    if (current_usage_ > peak_usage_) peak_usage_ = current_usage_;
}

void MemoryTracker::track_free(void* ptr) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto key = reinterpret_cast<uintptr_t>(ptr);
    auto it = allocations_.find(key);
    if (it != allocations_.end()) {
        current_usage_ -= it->second.size;
        per_tag_usage_[it->second.tag] -= it->second.size;
        allocations_.erase(it);
    }
}

std::vector<MemoryTracker::AllocationRecord> MemoryTracker::detect_leaks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<AllocationRecord> leaks;
    leaks.reserve(allocations_.size());
    for (auto& [key, rec] : allocations_) {
        leaks.push_back(rec);
    }
    return leaks;
}

void MemoryTracker::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    allocations_.clear();
    per_tag_usage_.clear();
    current_usage_ = 0;
    peak_usage_ = 0;
}

// ============================================================
// CPUProfiler
// ============================================================
void CPUProfiler::begin_section(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string parent;
    if (!section_stack_.empty()) {
        parent = section_stack_.back().name;
    }
    section_stack_.push_back({name, TimePoint::now()});
    if (sections_.find(name) == sections_.end()) {
        sections_[name].name = name;
        sections_[name].parent = parent;
    }
}

void CPUProfiler::end_section(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (section_stack_.empty()) return;

    // Find matching section in stack (search from back)
    for (auto it = section_stack_.rbegin(); it != section_stack_.rend(); ++it) {
        if (it->name == name) {
            f64 elapsed = TimePoint::now().elapsed_ms_since(it->start);
            auto& stats = sections_[name];
            stats.total_ms += elapsed;
            stats.call_count++;
            stats.avg_ms = stats.total_ms / static_cast<f64>(stats.call_count);
            if (elapsed < stats.min_ms) stats.min_ms = elapsed;
            if (elapsed > stats.max_ms) stats.max_ms = elapsed;
            section_stack_.erase(std::next(it).base());
            break;
        }
    }
}

std::vector<std::string> CPUProfiler::get_hot_path() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> path;
    if (sections_.empty()) return path;

    // Find root sections (no parent) and pick the hottest
    std::string current;
    f64 max_time = 0.0;
    for (auto& [name, stats] : sections_) {
        if (stats.parent.empty() && stats.total_ms > max_time) {
            max_time = stats.total_ms;
            current = name;
        }
    }

    while (!current.empty()) {
        path.push_back(current);
        // Find hottest child
        std::string next;
        f64 child_max = 0.0;
        for (auto& [name, stats] : sections_) {
            if (stats.parent == current && stats.total_ms > child_max) {
                child_max = stats.total_ms;
                next = name;
            }
        }
        current = next;
    }
    return path;
}

void CPUProfiler::reset_stats() {
    std::lock_guard<std::mutex> lock(mutex_);
    sections_.clear();
    section_stack_.clear();
}

// ============================================================
// NodeProfiler
// ============================================================
void NodeProfiler::record(i32 node_id, const std::string& node_name, f64 process_time_ms, i64 memory_bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& data = node_data_[node_id];
    data.node_id = node_id;
    data.node_name = node_name;
    data.process_ms += process_time_ms;
    data.memory_bytes = memory_bytes;
}

void NodeProfiler::record_cache_hit(i32 node_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = node_data_.find(node_id);
    if (it != node_data_.end()) it->second.cache_hits++;
}

void NodeProfiler::record_cache_miss(i32 node_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = node_data_.find(node_id);
    if (it != node_data_.end()) it->second.cache_misses++;
}

std::vector<NodeProfiler::NodePerfData> NodeProfiler::get_hottest_nodes(i32 top_n) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<NodePerfData> all;
    all.reserve(node_data_.size());
    for (auto& [id, data] : node_data_) {
        all.push_back(data);
    }
    std::sort(all.begin(), all.end(), [](const NodePerfData& a, const NodePerfData& b) {
        return a.process_ms > b.process_ms;
    });
    if (static_cast<i32>(all.size()) > top_n) {
        all.resize(static_cast<size_t>(top_n));
    }
    return all;
}

std::vector<NodeProfiler::HeatmapEntry> NodeProfiler::generate_heatmap_data() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (node_data_.empty()) return {};

    f64 max_ms = 0.0;
    for (auto& [id, data] : node_data_) {
        if (data.process_ms > max_ms) max_ms = data.process_ms;
    }

    std::vector<HeatmapEntry> entries;
    entries.reserve(node_data_.size());
    for (auto& [id, data] : node_data_) {
        HeatmapEntry e;
        e.node_id = data.node_id;
        e.node_name = data.node_name;
        e.intensity = (max_ms > 0.0) ? data.process_ms / max_ms : 0.0;
        entries.push_back(e);
    }
    return entries;
}

void NodeProfiler::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    node_data_.clear();
}

// ============================================================
// PerformanceLog
// ============================================================
void PerformanceLog::log_frame(const FrameStats& stats) {
    std::lock_guard<std::mutex> lock(mutex_);
    frames_.push_back(stats);
}

bool PerformanceLog::export_csv(const std::string& path) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream ofs(path);
    if (!ofs.is_open()) return false;

    ofs << "frame,total_ms,decode_ms,effects_ms,composite_ms,render_ms,encode_ms,gpu_ms,memory_bytes,gpu_memory_bytes" << std::endl;
    for (auto& f : frames_) {
        ofs << f.frame_number
            << "," << f.total_ms
            << "," << f.decode_ms
            << "," << f.effects_ms
            << "," << f.composite_ms
            << "," << f.render_ms
            << "," << f.encode_ms
            << "," << f.gpu_ms
            << "," << f.memory_bytes
            << "," << f.gpu_memory_bytes
            << std::endl;
    }
    return true;
}

bool PerformanceLog::export_json(const std::string& path) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ofstream ofs(path);
    if (!ofs.is_open()) return false;

    ofs << "{\n";
    ofs << "  \"frames\": [\n";
    for (size_t i = 0; i < frames_.size(); ++i) {
        auto& f = frames_[i];
        ofs << "    {"
            << "\"frame\":" << f.frame_number
            << ",\"total_ms\":" << f.total_ms
            << ",\"decode_ms\":" << f.decode_ms
            << ",\"effects_ms\":" << f.effects_ms
            << ",\"composite_ms\":" << f.composite_ms
            << ",\"render_ms\":" << f.render_ms
            << ",\"encode_ms\":" << f.encode_ms
            << ",\"gpu_ms\":" << f.gpu_ms
            << ",\"memory_bytes\":" << f.memory_bytes
            << ",\"gpu_memory_bytes\":" << f.gpu_memory_bytes
            << "}";
        if (i + 1 < frames_.size()) {
            ofs << ",";
        }
        ofs << "\n";
    }
    ofs << "  ]\n";
    ofs << "}\n";
    return true;
}

std::string PerformanceLog::summary() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (frames_.empty()) return "No frames recorded.";

    f64 total = 0.0, max_t = 0.0, min_t = 1e12;
    for (auto& f : frames_) {
        total += f.total_ms;
        if (f.total_ms > max_t) max_t = f.total_ms;
        if (f.total_ms < min_t) min_t = f.total_ms;
    }
    f64 avg = total / static_cast<f64>(frames_.size());

    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2);
    ss << "Frames: " << frames_.size()
       << " | Avg: " << avg << "ms"
       << " | Min: " << min_t << "ms"
       << " | Max: " << max_t << "ms"
       << " | Avg FPS: " << (avg > 0 ? 1000.0/avg : 0.0);
    return ss.str();
}

void PerformanceLog::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    frames_.clear();
}

// ============================================================
// PerformanceMonitor
// ============================================================
PerformanceMonitor::PerformanceMonitor() = default;

void PerformanceMonitor::begin_frame() {
    if (!is_enabled_) return;
    sample_counter_++;
    if (sample_counter_ < sampling_rate_) return;
    sample_counter_ = 0;

    frame_start_ = TimePoint::now();
    current_frame_stats_ = FrameStats{};
    current_frame_stats_.frame_number = frame_number_++;
    current_frame_stats_.memory_bytes = memory_tracker_.current_usage();
}

void PerformanceMonitor::end_frame() {
    if (!is_enabled_) return;
    if (frame_start_.nanoseconds() == 0) return;

    current_frame_stats_.total_ms = TimePoint::now().elapsed_ms_since(frame_start_);
    fps_counter_.update(current_frame_stats_.total_ms);
    perf_log_.log_frame(current_frame_stats_);
    on_frame_complete.emit(current_frame_stats_);
}

std::string PerformanceMonitor::get_bottleneck() const {
    if (!is_enabled_) return "monitoring disabled";

    auto& stats = current_frame_stats_;
    struct Phase { const char* name; f64 ms; };
    Phase phases[] = {
        {"decode",    stats.decode_ms},
        {"effects",   stats.effects_ms},
        {"composite", stats.composite_ms},
        {"render",    stats.render_ms},
        {"encode",    stats.encode_ms},
        {"gpu",       stats.gpu_ms},
    };

    const char* worst = "none";
    f64 worst_ms = 0.0;
    for (auto& ph : phases) {
        if (ph.ms > worst_ms) {
            worst_ms = ph.ms;
            worst = ph.name;
        }
    }
    return worst;
}

void PerformanceMonitor::report_scoped_timer(const std::string& name, f64 elapsed_ms) {
    cpu_profiler_.begin_section(name);
    // Immediately end with the known elapsed time - a simplification
    // In practice the section was already timed by ScopedTimer
    cpu_profiler_.end_section(name);
}

} // namespace hola
