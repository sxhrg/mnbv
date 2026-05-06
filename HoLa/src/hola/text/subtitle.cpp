// hola/text/subtitle.cpp - Subtitle parsing and rendering implementation
#include "hola/text/subtitle.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace hola::text {

// ---- time parsing helpers ----

static std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
        s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
        s.remove_suffix(1);
    return s;
}

static i32 sv_to_int(std::string_view s) {
    i32 val = 0;
    for (auto c : s) {
        if (c >= '0' && c <= '9') val = val * 10 + (c - '0');
    }
    return val;
}

// Parse SRT time: HH:MM:SS,mmm
f64 SubtitleTrack::parse_srt_time(std::string_view time_str) {
    time_str = trim(time_str);
    // Expected format: HH:MM:SS,mmm
    // Find colons and comma
    auto c1 = time_str.find(':');
    if (c1 == std::string_view::npos) return 0.0;
    auto c2 = time_str.find(':', c1 + 1);
    if (c2 == std::string_view::npos) return 0.0;
    auto comma = time_str.find(',', c2 + 1);
    if (comma == std::string_view::npos) {
        // Try dot as fallback
        comma = time_str.find('.', c2 + 1);
    }

    i32 hours   = sv_to_int(time_str.substr(0, c1));
    i32 minutes = sv_to_int(time_str.substr(c1 + 1, c2 - c1 - 1));

    i32 seconds = 0;
    i32 millis  = 0;
    if (comma != std::string_view::npos) {
        seconds = sv_to_int(time_str.substr(c2 + 1, comma - c2 - 1));
        millis  = sv_to_int(time_str.substr(comma + 1));
    } else {
        seconds = sv_to_int(time_str.substr(c2 + 1));
    }

    return static_cast<f64>(hours) * 3600.0
         + static_cast<f64>(minutes) * 60.0
         + static_cast<f64>(seconds)
         + static_cast<f64>(millis) / 1000.0;
}

std::string SubtitleTrack::format_srt_time(f64 seconds) {
    if (seconds < 0) seconds = 0;
    i32 total_ms = static_cast<i32>(std::round(seconds * 1000.0));
    i32 ms = total_ms % 1000;
    i32 total_s = total_ms / 1000;
    i32 s = total_s % 60;
    i32 total_m = total_s / 60;
    i32 m = total_m % 60;
    i32 h = total_m / 60;

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d,%03d", h, m, s, ms);
    return buf;
}

// Parse VTT time: HH:MM:SS.mmm or MM:SS.mmm
f64 SubtitleTrack::parse_vtt_time(std::string_view time_str) {
    time_str = trim(time_str);

    // Count colons to determine format
    i32 colon_count = 0;
    for (auto c : time_str) {
        if (c == ':') ++colon_count;
    }

    auto c1 = time_str.find(':');
    if (c1 == std::string_view::npos) return 0.0;

    i32 hours = 0;
    i32 minutes = 0;
    i32 seconds = 0;
    i32 millis = 0;

    if (colon_count >= 2) {
        // HH:MM:SS.mmm
        auto c2 = time_str.find(':', c1 + 1);
        auto dot = time_str.find('.', c2 + 1);

        hours   = sv_to_int(time_str.substr(0, c1));
        minutes = sv_to_int(time_str.substr(c1 + 1, c2 - c1 - 1));

        if (dot != std::string_view::npos) {
            seconds = sv_to_int(time_str.substr(c2 + 1, dot - c2 - 1));
            millis  = sv_to_int(time_str.substr(dot + 1));
        } else {
            seconds = sv_to_int(time_str.substr(c2 + 1));
        }
    } else {
        // MM:SS.mmm
        auto dot = time_str.find('.', c1 + 1);
        minutes = sv_to_int(time_str.substr(0, c1));

        if (dot != std::string_view::npos) {
            seconds = sv_to_int(time_str.substr(c1 + 1, dot - c1 - 1));
            millis  = sv_to_int(time_str.substr(dot + 1));
        } else {
            seconds = sv_to_int(time_str.substr(c1 + 1));
        }
    }

    return static_cast<f64>(hours) * 3600.0
         + static_cast<f64>(minutes) * 60.0
         + static_cast<f64>(seconds)
         + static_cast<f64>(millis) / 1000.0;
}

std::string SubtitleTrack::format_vtt_time(f64 seconds) {
    if (seconds < 0) seconds = 0;
    i32 total_ms = static_cast<i32>(std::round(seconds * 1000.0));
    i32 ms = total_ms % 1000;
    i32 total_s = total_ms / 1000;
    i32 s = total_s % 60;
    i32 total_m = total_s / 60;
    i32 m = total_m % 60;
    i32 h = total_m / 60;

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%03d", h, m, s, ms);
    return buf;
}

// ---- line splitting helper ----

static std::vector<std::string_view> split_lines(std::string_view text) {
    std::vector<std::string_view> lines;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            auto line = text.substr(start, i - start);
            // Strip trailing \r
            if (!line.empty() && line.back() == '\r') {
                line.remove_suffix(1);
            }
            lines.push_back(line);
            start = i + 1;
        }
    }
    if (start <= text.size()) {
        auto line = text.substr(start);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        lines.push_back(line);
    }
    return lines;
}

// ---- SRT parsing ----

Result<SubtitleTrack> SubtitleTrack::parse_srt(std::string_view content) {
    SubtitleTrack track;
    auto lines = split_lines(content);

    enum class State { Index, Time, Text };
    State state = State::Index;
    SubtitleEntry current;
    std::string text_accum;

    auto flush_entry = [&]() {
        if (!text_accum.empty()) {
            // Remove trailing newline
            if (!text_accum.empty() && text_accum.back() == '\n') {
                text_accum.pop_back();
            }
            current.text = std::move(text_accum);
            text_accum.clear();
            track.add_entry(std::move(current));
            current = SubtitleEntry{};
        }
    };

    for (size_t i = 0; i < lines.size(); ++i) {
        auto line = trim(lines[i]);

        switch (state) {
        case State::Index: {
            if (line.empty()) continue;
            // Try to parse as index number
            current.index = sv_to_int(line);
            state = State::Time;
            break;
        }
        case State::Time: {
            // Find the arrow -->
            auto arrow = line.find("-->");
            if (arrow == std::string_view::npos) {
                return Status::parse_error("Expected time range with -->", "text");
            }
            auto start_str = trim(line.substr(0, arrow));
            auto end_str   = trim(line.substr(arrow + 3));
            current.start_time = parse_srt_time(start_str);
            current.end_time   = parse_srt_time(end_str);
            state = State::Text;
            break;
        }
        case State::Text: {
            if (line.empty()) {
                flush_entry();
                state = State::Index;
            } else {
                if (!text_accum.empty()) text_accum += '\n';
                text_accum += std::string(line);
            }
            break;
        }
        }
    }

    // Flush last entry
    flush_entry();

    return track;
}

// ---- VTT parsing ----

Result<SubtitleTrack> SubtitleTrack::parse_vtt(std::string_view content) {
    SubtitleTrack track;
    auto lines = split_lines(content);

    if (lines.empty()) {
        return Status::parse_error("Empty VTT content", "text");
    }

    // First non-empty line should be WEBVTT
    size_t start_line = 0;
    while (start_line < lines.size() && trim(lines[start_line]).empty()) {
        ++start_line;
    }

    if (start_line >= lines.size()) {
        return Status::parse_error("Empty VTT content", "text");
    }

    auto header = trim(lines[start_line]);
    if (header.substr(0, 6) != "WEBVTT") {
        return Status::parse_error("Missing WEBVTT header", "text");
    }
    ++start_line;

    // Parse cues
    i32 cue_index = 1;
    SubtitleEntry current;
    std::string text_accum;
    bool in_cue = false;

    auto flush_entry = [&]() {
        if (!text_accum.empty()) {
            if (!text_accum.empty() && text_accum.back() == '\n') {
                text_accum.pop_back();
            }
            current.text = std::move(text_accum);
            text_accum.clear();
            if (current.index == 0) current.index = cue_index++;
            track.add_entry(std::move(current));
            current = SubtitleEntry{};
            in_cue = false;
        }
    };

    for (size_t i = start_line; i < lines.size(); ++i) {
        auto line = trim(lines[i]);

        if (line.empty()) {
            if (in_cue) flush_entry();
            continue;
        }

        // Check if this is a time line
        if (line.find("-->") != std::string_view::npos) {
            auto arrow = line.find("-->");
            auto start_str = trim(line.substr(0, arrow));
            auto end_str   = trim(line.substr(arrow + 3));

            // end_str may have position settings after the time, strip them
            auto space = end_str.find(' ');
            if (space != std::string_view::npos) {
                end_str = end_str.substr(0, space);
            }

            current.start_time = parse_vtt_time(start_str);
            current.end_time   = parse_vtt_time(end_str);
            in_cue = true;
            continue;
        }

        if (in_cue) {
            if (!text_accum.empty()) text_accum += '\n';
            text_accum += std::string(line);
        }
        // else: could be a cue identifier (optional), or NOTE, STYLE blocks - skip
    }

    flush_entry();

    return track;
}

// ---- Export ----

std::string SubtitleTrack::to_srt() const {
    std::string result;
    for (size_t i = 0; i < entries_.size(); ++i) {
        auto& e = entries_[i];
        result += std::to_string(e.index > 0 ? e.index : static_cast<i32>(i + 1));
        result += '\n';
        result += format_srt_time(e.start_time);
        result += " --> ";
        result += format_srt_time(e.end_time);
        result += '\n';
        result += e.text;
        result += '\n';
        result += '\n';
    }
    return result;
}

std::string SubtitleTrack::to_vtt() const {
    std::string result = "WEBVTT\n\n";
    for (size_t i = 0; i < entries_.size(); ++i) {
        auto& e = entries_[i];
        result += format_vtt_time(e.start_time);
        result += " --> ";
        result += format_vtt_time(e.end_time);
        result += '\n';
        result += e.text;
        result += '\n';
        result += '\n';
    }
    return result;
}

// ---- Query ----

const SubtitleEntry* SubtitleTrack::entry_at(f64 time_seconds) const {
    for (auto& e : entries_) {
        if (time_seconds >= e.start_time && time_seconds < e.end_time) {
            return &e;
        }
    }
    return nullptr;
}

// ---- Mutation ----

void SubtitleTrack::add_entry(SubtitleEntry entry) {
    // Insert sorted by start_time
    auto it = std::lower_bound(entries_.begin(), entries_.end(), entry,
        [](const SubtitleEntry& a, const SubtitleEntry& b) {
            return a.start_time < b.start_time;
        });
    entries_.insert(it, std::move(entry));
}

void SubtitleTrack::remove_entry(i32 index) {
    auto it = std::remove_if(entries_.begin(), entries_.end(),
        [index](const SubtitleEntry& e) { return e.index == index; });
    entries_.erase(it, entries_.end());
}

void SubtitleTrack::clear() {
    entries_.clear();
}

void SubtitleTrack::shift_time(f64 offset_seconds) {
    for (auto& e : entries_) {
        e.start_time += offset_seconds;
        e.end_time   += offset_seconds;
        if (e.start_time < 0) e.start_time = 0;
        if (e.end_time < 0)   e.end_time = 0;
    }
}

void SubtitleTrack::scale_time(f64 factor) {
    if (factor <= 0) return;
    for (auto& e : entries_) {
        e.start_time *= factor;
        e.end_time   *= factor;
    }
}

} // namespace hola::text
