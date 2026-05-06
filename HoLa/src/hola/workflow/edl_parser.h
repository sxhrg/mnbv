#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include "hola/core/timecode.h"
#include <string>
#include <vector>

namespace hola {

struct EdlEvent {
    i32 event_number = 0;
    std::string reel_name;          // source reel/tape name
    enum class TrackType { Video, Audio, AudioVideo } track = TrackType::Video;
    enum class EditType { Cut, Dissolve, Wipe } edit = EditType::Cut;
    i32 wipe_code = 0;              // for wipe transitions

    // Timecodes (source and record)
    Timecode src_in;
    Timecode src_out;
    Timecode rec_in;
    Timecode rec_out;

    // Optional
    f32 speed = 1.0f;              // motion effect speed
    std::string comment;            // from * comments
    std::string clip_name;          // from * FROM CLIP NAME
};

struct EdlDocument {
    std::string title;
    Rational frame_rate;            // typically 24, 25, or 29.97
    bool drop_frame = false;
    std::vector<EdlEvent> events;
};

// Parse CMX 3600 EDL format
Result<EdlDocument> parse_edl(std::string_view content, const Rational& frame_rate = Rational(25, 1));

// Parse EDL from file
Result<EdlDocument> load_edl(std::string_view path, const Rational& frame_rate = Rational(25, 1));

// Export to EDL format
std::string export_edl(const EdlDocument& doc);

// Save EDL to file
Result<void> save_edl(const EdlDocument& doc, std::string_view path);

} // namespace hola
