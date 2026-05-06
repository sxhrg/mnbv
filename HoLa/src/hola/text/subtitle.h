// hola/text/subtitle.h - Subtitle parsing and rendering
#pragma once

#include "hola/text/rich_text.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include <string>
#include <vector>

namespace hola::text {

struct SubtitleEntry {
    i32 index = 0;
    f64 start_time = 0;    // seconds
    f64 end_time = 0;       // seconds
    std::string text;       // may contain basic formatting tags

    // Style overrides
    std::string font_name;
    f32 font_size = 0;      // 0 = use default
    u32 color = 0;          // 0 = use default
    enum class Position { Bottom, Top, Middle } position = Position::Bottom;
};

class SubtitleTrack {
public:
    SubtitleTrack() = default;

    // Parse from SRT format
    static Result<SubtitleTrack> parse_srt(std::string_view content);

    // Parse from WebVTT format
    static Result<SubtitleTrack> parse_vtt(std::string_view content);

    // Export to SRT
    std::string to_srt() const;

    // Export to WebVTT
    std::string to_vtt() const;

    // Get subtitle at a specific time
    const SubtitleEntry* entry_at(f64 time_seconds) const;

    // Get all entries
    const std::vector<SubtitleEntry>& entries() const { return entries_; }

    // Add/remove entries
    void add_entry(SubtitleEntry entry);
    void remove_entry(i32 index);
    void clear();

    // Shift all timings by offset
    void shift_time(f64 offset_seconds);

    // Scale all timings by factor
    void scale_time(f64 factor);

    i32 entry_count() const { return static_cast<i32>(entries_.size()); }

private:
    std::vector<SubtitleEntry> entries_;

    static f64 parse_srt_time(std::string_view time_str);
    static std::string format_srt_time(f64 seconds);
    static f64 parse_vtt_time(std::string_view time_str);
    static std::string format_vtt_time(f64 seconds);
};

} // namespace hola::text
