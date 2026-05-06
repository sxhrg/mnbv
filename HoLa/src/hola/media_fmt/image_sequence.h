// hola/media_fmt/image_sequence.h - image sequence detection
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>

namespace hola::media_fmt {

struct ImageSequence {
    std::string directory;
    std::string pattern;        // e.g., "frame_%04d.exr"
    std::string prefix;         // e.g., "frame_"
    std::string extension;      // e.g., ".exr"
    i32 padding = 0;            // number of digits
    i32 first_frame = 0;
    i32 last_frame = 0;
    i32 frame_count = 0;
    std::vector<i32> missing_frames; // gaps in sequence

    // Get the file path for a specific frame number
    std::string frame_path(i32 frame) const;
};

// Detect image sequence from a single file path
// e.g., given "render_0042.exr", detect the full sequence
Result<ImageSequence> detect_sequence(std::string_view sample_path);

// List all sequences in a directory
Result<std::vector<ImageSequence>> scan_directory(std::string_view dir_path);

} // namespace hola::media_fmt
