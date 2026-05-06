// hola/timeline/markers.h - 标记系统
// 对标 Premiere Pro 标记功能：
// - 时间线标记 / 片段标记
// - 章节标记（用于导出章节信息）
// - 颜色分类
// - 注释/评论
#pragma once

#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/core/time_range.h"
#include "hola/core/signal.h"
#include <vector>
#include <string>
#include <memory>

namespace hola {

// ---- 标记颜色 ----
enum class MarkerColor : i32 {
    Red = 0,
    Orange,
    Yellow,
    Green,
    Cyan,
    Blue,
    Purple,
    Pink,
    White,
};

// ---- 标记类型 ----
enum class MarkerType : i32 {
    Comment,        // 普通注释
    Chapter,        // 章节标记（导出时生成章节信息）
    Sync,           // 同步标记（多机位同步用）
    ToDo,           // 待办事项
    FlashCue,       // 闪光提示（用于音乐视频等）
    Segmentation,   // 分段标记
};

// ---- 标记 ----
struct Marker {
    u64             uid = 0;
    Rational        time;               // 标记位置
    Rational        duration;           // 标记时长（0 = 点标记，>0 = 范围标记）
    std::string     name;
    std::string     comment;
    MarkerColor     color = MarkerColor::Blue;
    MarkerType      type = MarkerType::Comment;

    bool is_range() const { return !duration.is_zero(); }
    Rational end_time() const { return time + duration; }
    TimeRange range() const { return TimeRange(time, duration); }
};

// ---- 标记列表 ----
class MarkerList {
public:
    MarkerList();

    // 添加标记
    Marker& add(const Rational& time, const std::string& name = "");
    Marker& add_range(const Rational& time, const Rational& duration, const std::string& name = "");
    Marker& add_chapter(const Rational& time, const std::string& chapter_name);

    // 删除
    void remove(u64 uid);
    void remove_at(const Rational& time);
    void remove_range(const TimeRange& range);
    void clear();

    // 查找
    Marker* find(u64 uid);
    const Marker* find(u64 uid) const;
    Marker* at(const Rational& time);
    const Marker* at(const Rational& time) const;

    // 范围查询
    std::vector<const Marker*> in_range(const TimeRange& range) const;

    // 导航
    const Marker* next_marker(const Rational& after) const;
    const Marker* prev_marker(const Rational& before) const;

    // 按类型过滤
    std::vector<const Marker*> by_type(MarkerType type) const;
    std::vector<const Marker*> by_color(MarkerColor color) const;

    // 章节列表（按时间排序）
    std::vector<const Marker*> chapters() const;

    // 所有标记
    const std::vector<Marker>& all() const { return markers_; }
    i32 count() const { return static_cast<i32>(markers_.size()); }
    bool empty() const { return markers_.empty(); }

    // 偏移所有标记（用于插入/删除操作后调整）
    void offset_after(const Rational& time, const Rational& delta);

    // 信号
    Signal<const Marker&> marker_added;
    Signal<u64>           marker_removed;
    Signal<const Marker&> marker_changed;

private:
    void sort_markers();

    std::vector<Marker> markers_;
    static std::atomic<u64> s_next_uid_;
};

} // namespace hola
