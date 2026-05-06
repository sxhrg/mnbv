// hola/core/subtitle_burn.h - 字幕烧录与混排
#pragma once

#include "hola/core/video_frame.h"
#include "hola/core/status.h"

#include <string>
#include <vector>

namespace hola::video {

struct SubtitleEntry {
    std::string text;
    i64 start_us = 0;
    i64 end_us = 0;
    i32 x = 0;
    i32 y = 0;
    f32 font_size = 16.0f;
    u32 color_rgba = 0xFFFFFFFF;
};

// 简单字幕烧录（用像素块模拟文字，不依赖字体库）
Status burn_subtitle_simple(VideoFrame& frame, const SubtitleEntry& sub);

class SubtitleTrack {
public:
    void add(SubtitleEntry entry);
    std::vector<const SubtitleEntry*> entries_at(i64 time_us) const;
    void clear();
    i32 size() const;

private:
    std::vector<SubtitleEntry> entries_;
};

} // namespace hola::video
