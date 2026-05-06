#pragma once

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: geo/ (or new text/)
//   Target direction: Direction 05 - Text
// Dependencies on this file should gradually shift to the new location.

// hola/editing/subtitle.h

#include <vector>
#include <string>
#include <cstdint>
#include <map>
#include <functional>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace hola {

using i32 = int32_t;
using i64 = int64_t;
using f32 = float;
using f64 = double;

struct SubColor {
    uint8_t r, g, b, a;
    SubColor() : r(255), g(255), b(255), a(255) {}
    SubColor(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255)
        : r(r_), g(g_), b(b_), a(a_) {}
};

enum class SubAlignment : i32 {
    TopLeft = 1, TopCenter = 2, TopRight = 3,
    MiddleLeft = 4, MiddleCenter = 5, MiddleRight = 6,
    BottomLeft = 7, BottomCenter = 8, BottomRight = 9
};

enum class BorderStyle : i32 {
    Outline = 1,
    OpaqueBox = 3
};

struct SubtitleStyle {
    std::string name;
    std::string font_family      = "Arial";
    f32 font_size                = 24.0f;
    bool bold                    = false;
    bool italic                  = false;
    bool underline               = false;
    SubColor primary_color;
    SubColor outline_color       = SubColor(0, 0, 0, 255);
    SubColor shadow_color        = SubColor(0, 0, 0, 128);
    f32 outline_width            = 2.0f;
    f32 shadow_offset            = 2.0f;
    SubAlignment alignment       = SubAlignment::BottomCenter;
    i32 margin_l                 = 10;
    i32 margin_r                 = 10;
    i32 margin_v                 = 10;
    BorderStyle border_style     = BorderStyle::Outline;
};

enum class SubEffect : i32 {
    None = 0, FadeIn, FadeOut, Move, Karaoke
};

struct KaraokeSyllable {
    std::string text;
    i64 duration_ms;
};

struct SubtitleEvent {
    i64 start_time;
    i64 end_time;
    std::string text;
    std::string style_name    = "Default";
    i32 layer                 = 0;
    f32 pos_x                 = -1;
    f32 pos_y                 = -1;
    SubEffect effect          = SubEffect::None;
    i64 fade_in_ms            = 0;
    i64 fade_out_ms           = 0;
    f32 move_x1 = 0, move_y1 = 0, move_x2 = 0, move_y2 = 0;
    std::vector<KaraokeSyllable> karaoke_timings;
};

struct SubtitleTrack {
    std::string name;
    std::vector<SubtitleEvent> events;
    SubtitleStyle default_style;
    std::map<std::string, SubtitleStyle> styles;
    std::string language;
    bool is_default = false;
    bool is_forced  = false;
    void sort_by_time() {
        std::sort(events.begin(), events.end(),
                  [](const SubtitleEvent& a, const SubtitleEvent& b) {
                      return a.start_time < b.start_time;
                  });
    }
};

class SRTParser {
public:
    static SubtitleTrack parse(const std::string& content);
    static std::string write(const SubtitleTrack& track);
    static i64 parse_timestamp(const std::string& ts);
    static std::string format_timestamp(i64 ms);
};

class ASSParser {
public:
    static SubtitleTrack parse(const std::string& content);
    static std::string write(const SubtitleTrack& track);
    static i64 parse_ass_time(const std::string& ts);
    static std::string format_ass_time(i64 ms);
    static SubtitleStyle parse_style_line(const std::string& line);
    static SubtitleEvent parse_dialogue_line(const std::string& line);
};

class VTTParser {
public:
    static SubtitleTrack parse(const std::string& content);
    static std::string write(const SubtitleTrack& track);
    static i64 parse_vtt_time(const std::string& ts);
    static std::string format_vtt_time(i64 ms);
};

class TTMLParser {
public:
    static SubtitleTrack parse(const std::string& content);
    static std::string write(const SubtitleTrack& track);
    static i64 parse_ttml_time(const std::string& ts);
    static std::string format_ttml_time(i64 ms);
};

class SubtitleRenderer {
public:
    SubtitleRenderer();
    ~SubtitleRenderer();
    void render_event(const SubtitleEvent& event, const SubtitleStyle& style,
                      i64 current_time_ms, uint8_t* buffer, i32 w, i32 h);
    struct TextLine { std::string text; f32 x, y, width; };
    std::vector<TextLine> layout_text(const std::string& text, const SubtitleStyle& style,
                                      i32 w, i32 h);
    void render_outline(uint8_t* buffer, i32 w, i32 h, const SubColor& color, f32 width);
    void render_shadow(uint8_t* buffer, i32 w, i32 h, const SubColor& color, f32 ox, f32 oy);
    void render_karaoke(const SubtitleEvent& event, const SubtitleStyle& style,
                        i64 current_time_ms, uint8_t* buffer, i32 w, i32 h);
    f32 compute_fade_alpha(const SubtitleEvent& event, i64 current_time_ms);
private:
    void render_char(uint8_t* buffer, i32 buf_w, i32 buf_h,
                     char ch, f32 x, f32 y, f32 size, const SubColor& color);
    f32 char_width(char ch, f32 size);
};

class SubtitleEditor {
public:
    SubtitleEditor();
    ~SubtitleEditor();
    void set_track(SubtitleTrack* track) { track_ = track; }
    SubtitleTrack* get_track() const { return track_; }
    void add_event(const SubtitleEvent& event);
    void remove_event(i32 index);
    void split_event(i32 index, i64 split_time_ms);
    void merge_events(i32 index_a, i32 index_b);
    void shift_times(i64 offset_ms);
    void scale_times(f64 factor, i64 pivot_ms = 0);
    std::vector<i32> search(const std::string& query);
    i32 search_replace(const std::string& query, const std::string& replacement);
    using AudioBoundaryDetector = std::function<std::vector<i64>(i64 start, i64 end)>;
    void snap_to_audio(AudioBoundaryDetector detector);
private:
    SubtitleTrack* track_ = nullptr;
};

class SubtitleNode {
public:
    SubtitleNode();
    ~SubtitleNode();
    void process(uint8_t* rgba_buffer, i32 w, i32 h, i64 time_ms);
    SubtitleTrack track;
    SubtitleRenderer renderer;
    SubtitleEditor editor;
    bool visible = true;
};

} // namespace hola