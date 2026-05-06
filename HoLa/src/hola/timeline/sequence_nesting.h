#pragma once

#include "hola/core/rational.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <string>
#include <vector>

namespace hola {
class Sequence;
class SequenceManager;
}

namespace hola::timeline {

enum class SequenceNestingTrackDomain : u8 {
    Video = 0,
    Audio = 1,
};

struct SequenceNestingClipRef {
    SequenceNestingTrackDomain track_domain = SequenceNestingTrackDomain::Video;
    StableId clip_id;
    i32 track_index = -1;
    i32 clip_index = -1;
};

struct SequenceNestingOptions {
    std::string nested_sequence_name;
    std::string nested_clip_label;
};

struct SequenceNestingTrackMap {
    SequenceNestingTrackDomain track_domain = SequenceNestingTrackDomain::Video;
    i32 source_track_index = -1;
    i32 nested_track_index = -1;
    i32 moved_clip_count = 0;
};

struct SequenceNestingResult {
    ::hola::Sequence* nested_sequence = nullptr;
    StableId nested_video_clip_id;
    StableId nested_audio_clip_id;
    Rational range_in;
    Rational range_out;
    i32 moved_clip_count = 0;
    std::vector<SequenceNestingTrackMap> track_map;
};

Result<SequenceNestingResult> nest_clips_into_sequence(
    ::hola::SequenceManager& manager,
    ::hola::Sequence& source_sequence,
    const std::vector<SequenceNestingClipRef>& clip_refs,
    const SequenceNestingOptions& options = {});

} // namespace hola::timeline
