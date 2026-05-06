#pragma once

#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/types.h"
#include "hola/timeline/timeline.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola {

class Timecode {
public:
    Timecode();
    Timecode(i32 hours, i32 minutes, i32 seconds, i32 frames, const Rational& fps);

    static Timecode from_string(const std::string& str, const Rational& fps);
    static Timecode from_frame(i64 frame_number, const Rational& fps, bool drop_frame = false);
    static Timecode from_time(const Rational& time, const Rational& fps, bool drop_frame = false);

    std::string to_string() const;
    i64 to_frame() const;
    Rational to_time() const;

    i32 hours() const { return hours_; }
    i32 minutes() const { return minutes_; }
    i32 seconds() const { return seconds_; }
    i32 frames() const { return frames_; }
    bool is_drop_frame() const { return drop_frame_; }
    Rational fps() const { return fps_; }

    Timecode operator+(const Timecode& other) const;
    Timecode operator-(const Timecode& other) const;
    bool operator==(const Timecode& other) const;
    bool operator<(const Timecode& other) const;
    bool operator>(const Timecode& other) const;

private:
    i32 hours_ = 0;
    i32 minutes_ = 0;
    i32 seconds_ = 0;
    i32 frames_ = 0;
    bool drop_frame_ = false;
    Rational fps_{24, 1};
};

class EDLParser {
public:
    struct EDLEvent {
        i32 event_number = 0;
        std::string reel_name;
        std::string track_type;
        std::string edit_type;
        i32 transition_duration = 0;
        Timecode source_in;
        Timecode source_out;
        Timecode record_in;
        Timecode record_out;
        std::string from_clip_name;
        std::string comment;
    };

    struct EDLData {
        std::string title;
        Rational fps;
        bool drop_frame = false;
        std::vector<EDLEvent> events;
    };

    static EDLData parse(const std::string& path, const Rational& fps);
    static bool write(const std::string& path, const EDLData& data);
};

class XMLExchange {
public:
    static bool import_fcp_xml(const std::string& path, TimelineNode& timeline, class MediaPool& pool);
    static bool export_fcp_xml(const std::string& path, const TimelineNode& timeline, const class MediaPool& pool);

    static bool import_fcpxml(const std::string& path, TimelineNode& timeline, class MediaPool& pool);
    static bool export_fcpxml(const std::string& path, const TimelineNode& timeline, const class MediaPool& pool);

    static bool import_resolve_xml(const std::string& path, TimelineNode& timeline, class MediaPool& pool);
};

class AAFExchange {
public:
    static bool import_aaf(const std::string& path, TimelineNode& timeline, class MediaPool& pool);
    static bool export_aaf(const std::string& path, const TimelineNode& timeline, const class MediaPool& pool);
};

class SceneDetector {
public:
    struct CutPoint {
        Rational time;
        i64 frame_number = 0;
        f32 confidence = 0.0f;

        enum class Type : i32 {
            HardCut,
            Dissolve,
            Fade,
        } type = Type::HardCut;
    };

    SceneDetector();

    void set_threshold(f32 t) { threshold_ = t; }
    f32 threshold() const { return threshold_; }
    void set_min_scene_length(i32 frames) { min_scene_frames_ = frames; }

    void analyze_frame(const f32* rgba_data,
                       i32 width,
                       i32 height,
                       i64 frame_number,
                       const Rational& time);

    const std::vector<CutPoint>& cut_points() const { return cuts_; }
    void reset();
    void apply_to_timeline(TimelineNode& timeline, TrackNode* track) const;

    Signal<const CutPoint&> cut_detected;

private:
    f32 compute_frame_difference(const f32* frame_a, const f32* frame_b, i32 width, i32 height);

    f32 threshold_ = 0.3f;
    i32 min_scene_frames_ = 10;
    std::vector<f32> prev_histogram_;
    std::vector<f32> prev_frame_data_;
    i32 prev_width_ = 0;
    i32 prev_height_ = 0;
    std::vector<CutPoint> cuts_;
    bool has_prev_frame_ = false;
};

class ConformEngine {
public:
    struct MatchResult {
        std::string edl_reel_name;
        std::string matched_file_path;
        f32 confidence = 0.0f;
        bool matched = false;
    };

    ConformEngine();

    void add_search_path(const std::string& dir);
    void clear_search_paths();

    std::vector<MatchResult> conform_from_edl(const EDLParser::EDLData& edl,
                                              TimelineNode& timeline,
                                              class MediaPool& pool);

    enum class MatchStrategy : i32 {
        FileName,
        ReelName,
        Timecode,
        FileNameFuzzy,
    };

    void set_strategy(MatchStrategy s) { strategy_ = s; }
    bool relink(const std::string& reel_name, const std::string& file_path);

    Signal<const MatchResult&> match_found;

private:
    std::string find_matching_file(const std::string& reel_name) const;
    f32 filename_similarity(const std::string& a, const std::string& b) const;

    std::vector<std::string> search_paths_;
    MatchStrategy strategy_ = MatchStrategy::FileName;
    std::unordered_map<std::string, std::string> manual_relinks_;
};

} // namespace hola
