#pragma once

#include "hola/ai/content_detect.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/img/image.h"

#include <span>
#include <vector>

namespace hola::ai {

struct VideoAnalysisFrame {
    const img::Image* image = nullptr;
    i64 frame_number = 0;
    f64 timestamp_seconds = 0.0;
    StableId source_id;
};

enum class ShotBoundaryKind : u8 {
    HardCut = 0,
    GradualTransition = 1,
};

struct ShotBoundary {
    ShotBoundaryKind kind = ShotBoundaryKind::HardCut;
    i32 transition_start_frame_index = 0;
    i32 transition_end_frame_index = 0;
    i32 before_frame_index = 0;
    i32 after_frame_index = 0;
    i64 before_frame_number = 0;
    i64 after_frame_number = 0;
    f32 score = 0.0f;
    f32 confidence = 0.0f;
};

struct ShotSegment {
    StableId source_id;
    i32 shot_index = 0;
    i32 start_frame_index = 0;
    i32 end_frame_index = 0;
    i64 start_frame_number = 0;
    i64 end_frame_number = 0;
    f64 start_timestamp_seconds = 0.0;
    f64 end_timestamp_seconds = 0.0;
    i32 keyframe_index = 0;
    i64 keyframe_number = 0;
    f64 keyframe_timestamp_seconds = 0.0;
    f32 average_quality = 0.0f;
    f32 average_motion = 0.0f;
    ContentTags summary;
};

struct SceneSegment {
    StableId source_id;
    i32 scene_index = 0;
    i32 start_shot_index = 0;
    i32 end_shot_index = 0;
    i32 start_frame_index = 0;
    i32 end_frame_index = 0;
    i64 start_frame_number = 0;
    i64 end_frame_number = 0;
    f64 start_timestamp_seconds = 0.0;
    f64 end_timestamp_seconds = 0.0;
    i32 representative_shot_index = 0;
    i32 representative_frame_index = 0;
    i64 representative_frame_number = 0;
    f32 average_quality = 0.0f;
    f32 confidence = 0.0f;
    ContentTags summary;
};

struct VideoAnalysisOptions {
    i32 descriptor_grid_size = 16;
    i32 histogram_bins = 16;
    i32 minimum_shot_length = 6;
    i32 maximum_transition_span = 6;
    f32 hard_cut_threshold = 0.42f;
    f32 gradual_transition_threshold = 0.22f;
    f32 scene_similarity_threshold = 0.66f;
};

struct VideoAnalysisResult {
    std::vector<ShotBoundary> shot_boundaries;
    std::vector<ShotSegment> shots;
    std::vector<SceneSegment> scenes;
};

Result<VideoAnalysisResult> analyze_video_sequence(
    std::span<const VideoAnalysisFrame> frames,
    const VideoAnalysisOptions& options = {});

} // namespace hola::ai
