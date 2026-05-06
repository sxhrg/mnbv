#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include <string>
#include <vector>

namespace hola {

// Simplified FCP XML representation
struct XmlClip {
    std::string name;
    std::string file_path;
    Rational start;             // in timeline
    Rational duration;
    Rational in_point;          // source in
    Rational out_point;         // source out
    i32 track_index = 0;
    f32 opacity = 1.0f;
    f32 speed = 1.0f;
};

struct XmlSequence {
    std::string name;
    Rational frame_rate;
    i32 width = 1920;
    i32 height = 1080;
    Rational duration;
    std::vector<XmlClip> video_clips;
    std::vector<XmlClip> audio_clips;
};

struct XmlProject {
    std::string name;
    std::vector<XmlSequence> sequences;
    std::vector<std::string> media_files;   // referenced media
};

// Parse FCP XML (simplified - handles basic structure)
Result<XmlProject> parse_fcpxml(std::string_view content);
Result<XmlProject> load_fcpxml(std::string_view path);

// Export to simplified XML
std::string export_fcpxml(const XmlProject& project);
Result<void> save_fcpxml(const XmlProject& project, std::string_view path);

} // namespace hola
