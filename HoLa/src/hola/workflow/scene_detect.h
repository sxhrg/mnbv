#pragma once
#include "hola/img/image.h"
#include "hola/core/status.h"
#include "hola/core/rational.h"
#include <vector>
#include <memory>

namespace hola {

struct SceneCut {
    i64 frame_number = 0;
    f64 time_seconds = 0;
    f32 confidence = 0;         // 0-1, how confident this is a real cut
    enum class Type { HardCut, Dissolve, Fade } type = Type::HardCut;
};

struct SceneDetectParams {
    f32 threshold = 30.0f;          // difference threshold for hard cuts
    f32 dissolve_threshold = 10.0f; // for dissolve detection
    i32 min_scene_length = 15;      // minimum frames between cuts
    bool detect_dissolves = true;
    bool detect_fades = true;
};

// Detect scene changes between consecutive frames
// Returns list of cut points
Result<std::vector<SceneCut>> detect_scenes(
    const std::vector<std::shared_ptr<img::Image>>& frames,
    const Rational& frame_rate,
    const SceneDetectParams& params = {});

// Compute frame difference (histogram-based)
f32 compute_frame_difference(const img::Image& a, const img::Image& b);

// Compute histogram difference
f32 histogram_difference(const img::Image& a, const img::Image& b);

// Detect fade in/out (average brightness approaching 0 or 1)
bool is_fade(const img::Image& frame, f32 threshold = 0.05f);

} // namespace hola
