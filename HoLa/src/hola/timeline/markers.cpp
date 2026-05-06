// hola/timeline/markers.cpp - 标记系统实现
#include "hola/timeline/markers.h"
#include <algorithm>

namespace hola {

// 静态原子计数器，用于自动生成唯一标记 ID
std::atomic<u64> MarkerList::s_next_uid_{1};

MarkerList::MarkerList() = default;

// ---- 添加标记 ----

Marker& MarkerList::add(const Rational& time, const std::string& name) {
    Marker m;
    m.uid = s_next_uid_.fetch_add(1, std::memory_order_relaxed);
    m.time = time;
    m.name = name;
    u64 uid = m.uid;
    markers_.push_back(std::move(m));
    sort_markers();

    for (auto& mk : markers_) {
        if (mk.uid == uid) {
            marker_added.emit(mk);
            return mk;
        }
    }
    return markers_.back();
}

Marker& MarkerList::add_range(const Rational& time, const Rational& duration,
                               const std::string& name) {
    Marker m;
    m.uid = s_next_uid_.fetch_add(1, std::memory_order_relaxed);
    m.time = time;
    m.duration = duration;
    m.name = name;
    u64 uid = m.uid;
    markers_.push_back(std::move(m));
    sort_markers();

    for (auto& mk : markers_) {
        if (mk.uid == uid) {
            marker_added.emit(mk);
            return mk;
        }
    }
    return markers_.back();
}

Marker& MarkerList::add_chapter(const Rational& time, const std::string& chapter_name) {
    Marker m;
    m.uid = s_next_uid_.fetch_add(1, std::memory_order_relaxed);
    m.time = time;
    m.name = chapter_name;
    m.type = MarkerType::Chapter;
    m.color = MarkerColor::Green;
    u64 uid = m.uid;
    markers_.push_back(std::move(m));
    sort_markers();

    for (auto& mk : markers_) {
        if (mk.uid == uid) {
            marker_added.emit(mk);
            return mk;
        }
    }
    return markers_.back();
}

// ---- 删除 ----

void MarkerList::remove(u64 uid) {
    auto it = std::find_if(markers_.begin(), markers_.end(),
        [uid](const Marker& m) { return m.uid == uid; });
    if (it != markers_.end()) {
        marker_removed.emit(uid);
        markers_.erase(it);
    }
}

void MarkerList::remove_at(const Rational& time) {
    // 用二分搜索找到 time 位置附近的标记
    auto lower = std::lower_bound(markers_.begin(), markers_.end(), time,
        [](const Marker& m, const Rational& t) { return m.time < t; });

    // 删除所有 time 完全匹配的标记
    while (lower != markers_.end() && lower->time == time) {
        marker_removed.emit(lower->uid);
        lower = markers_.erase(lower);
    }
}

void MarkerList::remove_range(const TimeRange& range) {
    auto it = markers_.begin();
    while (it != markers_.end()) {
        bool overlaps = false;
        if (it->is_range()) {
            // 范围标记：检查是否与 range 重叠
            overlaps = it->time < range.out() && it->end_time() > range.in();
        } else {
            // 点标记：检查是否在 range 内
            overlaps = range.contains(it->time);
        }

        if (overlaps) {
            marker_removed.emit(it->uid);
            it = markers_.erase(it);
        } else {
            ++it;
        }
    }
}

void MarkerList::clear() {
    for (auto& m : markers_) {
        marker_removed.emit(m.uid);
    }
    markers_.clear();
}

// ---- 查找 ----

Marker* MarkerList::find(u64 uid) {
    auto it = std::find_if(markers_.begin(), markers_.end(),
        [uid](const Marker& m) { return m.uid == uid; });
    return it != markers_.end() ? &(*it) : nullptr;
}

const Marker* MarkerList::find(u64 uid) const {
    auto it = std::find_if(markers_.begin(), markers_.end(),
        [uid](const Marker& m) { return m.uid == uid; });
    return it != markers_.end() ? &(*it) : nullptr;
}

Marker* MarkerList::at(const Rational& time) {
    // 二分搜索找到第一个 time >= 目标的标记
    auto it = std::lower_bound(markers_.begin(), markers_.end(), time,
        [](const Marker& m, const Rational& t) { return m.time < t; });

    if (it != markers_.end() && it->time == time) {
        return &(*it);
    }
    return nullptr;
}

const Marker* MarkerList::at(const Rational& time) const {
    auto it = std::lower_bound(markers_.begin(), markers_.end(), time,
        [](const Marker& m, const Rational& t) { return m.time < t; });

    if (it != markers_.end() && it->time == time) {
        return &(*it);
    }
    return nullptr;
}

// ---- 范围查询 ----

std::vector<const Marker*> MarkerList::in_range(const TimeRange& range) const {
    std::vector<const Marker*> result;

    // 用二分搜索找到第一个 time >= range.in() 的标记作为起点
    // 但范围标记可能 time < range.in() 而 end_time > range.in()，所以需要扫描更早的标记
    // 优化：先用 lower_bound 找到 time < range.out() 的上界
    auto upper = std::lower_bound(markers_.begin(), markers_.end(), range.out(),
        [](const Marker& m, const Rational& t) { return m.time < t; });

    // 从头扫描到 upper，检查每个标记是否与 range 重叠
    for (auto it = markers_.begin(); it != upper; ++it) {
        if (it->is_range()) {
            // 范围标记：time < range.out() && end_time > range.in()
            if (it->end_time() > range.in()) {
                result.push_back(&(*it));
            }
        } else {
            // 点标记：time 在 [range.in(), range.out()) 内
            if (it->time >= range.in()) {
                result.push_back(&(*it));
            }
        }
    }

    return result;
}

// ---- 导航 ----

const Marker* MarkerList::next_marker(const Rational& after) const {
    // 二分搜索找到第一个 time > after 的标记
    auto it = std::upper_bound(markers_.begin(), markers_.end(), after,
        [](const Rational& t, const Marker& m) { return t < m.time; });

    return it != markers_.end() ? &(*it) : nullptr;
}

const Marker* MarkerList::prev_marker(const Rational& before) const {
    // 二分搜索找到第一个 time >= before 的标记
    auto it = std::lower_bound(markers_.begin(), markers_.end(), before,
        [](const Marker& m, const Rational& t) { return m.time < t; });

    // 往前退一个就是 time < before 的最后一个标记
    if (it != markers_.begin()) {
        --it;
        return &(*it);
    }
    return nullptr;
}

// ---- 按类型/颜色过滤 ----

std::vector<const Marker*> MarkerList::by_type(MarkerType type) const {
    std::vector<const Marker*> result;
    for (auto& m : markers_) {
        if (m.type == type) {
            result.push_back(&m);
        }
    }
    return result;
}

std::vector<const Marker*> MarkerList::by_color(MarkerColor color) const {
    std::vector<const Marker*> result;
    for (auto& m : markers_) {
        if (m.color == color) {
            result.push_back(&m);
        }
    }
    return result;
}

// ---- 章节列表 ----

std::vector<const Marker*> MarkerList::chapters() const {
    // markers_ 已按 time 排序，直接过滤即可保持排序
    return by_type(MarkerType::Chapter);
}

// ---- 偏移 ----

void MarkerList::offset_after(const Rational& time, const Rational& delta) {
    // 用二分搜索找到第一个 time > 给定 time 的标记
    auto it = std::upper_bound(markers_.begin(), markers_.end(), time,
        [](const Rational& t, const Marker& m) { return t < m.time; });

    for (; it != markers_.end(); ++it) {
        it->time = it->time + delta;
        marker_changed.emit(*it);
    }

    // 偏移后可能破坏排序（delta 为负时），重新排序
    sort_markers();
}

// ---- 排序 ----

void MarkerList::sort_markers() {
    std::stable_sort(markers_.begin(), markers_.end(),
        [](const Marker& a, const Marker& b) {
            if (a.time == b.time) {
                return a.uid < b.uid;  // 同一时间按 uid 保持稳定顺序
            }
            return a.time < b.time;
        });
}

} // namespace hola
