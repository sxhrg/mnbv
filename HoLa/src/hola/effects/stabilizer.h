#pragma once
// hola/effects/stabilizer.h - 视频稳定器
// 对标 Premiere Warp Stabilizer / AE 稳定器 / DaVinci 稳定器：
// - 运动分析（特征点跟踪）
// - 平滑算法（高斯/样条/无抖动）
// - 裁剪与缩放补偿
// - 滚动快门校正
// - 合成稳定（保持地平线）

// MIGRATION NOTE: This file is currently in the wrong module.
// Per the HoLa restructuring plan, it should be migrated to:
//   Target module: ai/video/
//   Target direction: Direction 11 - AI
// Dependencies on this file should gradually shift to the new location.

#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <functional>
#include <string>

namespace hola {

using i32 = int32_t;
using i64 = int64_t;
using f32 = float;
using f64 = double;

struct Rational {
    i64 num;
    i64 den;
    f64 to_double() const { return den != 0 ? static_cast<f64>(num) / den : 0.0; }
};

// ---------------------------------------------------------------------------
// FeaturePoint - tracked feature point
// ---------------------------------------------------------------------------
struct FeaturePoint {
    f32 x;
    f32 y;
    f32 prev_x;
    f32 prev_y;
    f32 strength;       // corner response strength
    i32 track_id;
    bool lost;

    FeaturePoint()
        : x(0), y(0), prev_x(0), prev_y(0), strength(0), track_id(-1), lost(false) {}
    FeaturePoint(f32 x_, f32 y_, f32 str, i32 id = -1)
        : x(x_), y(y_), prev_x(x_), prev_y(y_), strength(str), track_id(id), lost(false) {}
};

// ---------------------------------------------------------------------------
// FrameMotion - per-frame motion estimate
// ---------------------------------------------------------------------------
struct FrameMotion {
    f64 dx;             // translation x
    f64 dy;             // translation y
    f64 rotation;       // radians
    f64 scale;          // uniform scale factor
    f64 confidence;     // 0..1
    f64 timestamp;      // seconds

    FrameMotion()
        : dx(0), dy(0), rotation(0), scale(1.0), confidence(0), timestamp(0) {}
};

// ---------------------------------------------------------------------------
// MotionAnalyzer - analyze motion from video frames
// ---------------------------------------------------------------------------
class MotionAnalyzer {
public:
    MotionAnalyzer();
    ~MotionAnalyzer();

    // Harris corner detection on grayscale frame
    std::vector<FeaturePoint> detect_features(const uint8_t* frame, i32 w, i32 h);

    // Lucas-Kanade optical flow tracking
    void track_features(const uint8_t* prev_frame, const uint8_t* curr_frame,
                        std::vector<FeaturePoint>& features, i32 w, i32 h);

    // RANSAC + affine fit to estimate inter-frame motion
    FrameMotion estimate_motion(const std::vector<FeaturePoint>& prev_features,
                                const std::vector<FeaturePoint>& curr_features);

    // Full analysis over a sequence of frames
    std::vector<FrameMotion> full_analysis(const std::vector<const uint8_t*>& frames,
                                           i32 w, i32 h);

    // Parameters
    i32 max_features        = 500;
    f32 harris_k            = 0.04f;
    f32 harris_threshold    = 1000.0f;
    i32 nms_radius          = 8;
    i32 lk_window_size      = 15;
    i32 lk_max_iterations   = 20;
    f32 lk_epsilon          = 0.01f;
    i32 ransac_iterations   = 200;
    f32 ransac_threshold    = 3.0f;

private:
    i32 next_track_id_ = 0;
    void compute_gradients_(const uint8_t* img, i32 w, i32 h,
                            std::vector<f32>& Ix, std::vector<f32>& Iy);
    f32  harris_response_(const std::vector<f32>& Ix, const std::vector<f32>& Iy,
                          i32 w, i32 h, i32 cx, i32 cy);
};

// ---------------------------------------------------------------------------
// MotionSmoother - smooth motion trajectory
// ---------------------------------------------------------------------------
class MotionSmoother {
public:
    enum class SmoothMethod : i32 {
        Gaussian    = 0,
        Spline      = 1,
        NoMotion    = 2,
        SubspaceStab = 3
    };

    MotionSmoother();
    ~MotionSmoother();

    // Smooth raw motion trajectory
    std::vector<FrameMotion> smooth(const std::vector<FrameMotion>& raw_motions);

    // Compute per-frame correction (difference between raw and smoothed)
    std::vector<FrameMotion> compute_correction(const std::vector<FrameMotion>& raw,
                                                const std::vector<FrameMotion>& smoothed);

    SmoothMethod method   = SmoothMethod::Gaussian;
    i32 smoothness        = 50;   // 0-100, maps to filter kernel width

private:
    std::vector<f64> gaussian_kernel_(i32 radius);
    void smooth_gaussian_(const std::vector<FrameMotion>& in, std::vector<FrameMotion>& out);
    void smooth_spline_(const std::vector<FrameMotion>& in, std::vector<FrameMotion>& out);
    void smooth_no_motion_(const std::vector<FrameMotion>& in, std::vector<FrameMotion>& out);
};

// ---------------------------------------------------------------------------
// RollingShutterCorrector - fix rolling shutter wobble
// ---------------------------------------------------------------------------
class RollingShutterCorrector {
public:
    RollingShutterCorrector();
    ~RollingShutterCorrector();

    // Correct a single frame for rolling shutter
    void correct(uint8_t* frame, const FrameMotion& motion, i32 w, i32 h);

    f32 readout_time          = 0.5f;   // fraction of frame duration for sensor readout
    f32 correction_strength   = 1.0f;   // 0..1

private:
    // Per-scanline motion interpolation
    FrameMotion interpolate_scanline_(const FrameMotion& motion, f32 scanline_frac);
};

// ---------------------------------------------------------------------------
// StabilizerNode - compositing node for stabilization
// ---------------------------------------------------------------------------
class StabilizerNode {
public:
    enum class SynthesisBorder : i32 {
        Crop   = 0,
        Zoom   = 1,
        Mirror = 2,
        Smear  = 3
    };

    StabilizerNode();
    ~StabilizerNode();

    // First pass: analyze all frames and build motion trajectory
    void analyze_pass(const std::vector<const uint8_t*>& frames, i32 w, i32 h);

    // Second pass: apply correction to a single frame by index
    void stabilize_frame(const uint8_t* input, uint8_t* output,
                         i32 frame_index, i32 w, i32 h);

    // Components
    MotionAnalyzer           analyzer;
    MotionSmoother           smoother;
    RollingShutterCorrector  rs_corrector;

    // Settings
    f32 crop_ratio            = 0.9f;   // usable frame area after stabilization
    bool zoom_to_fill         = true;
    SynthesisBorder border_mode = SynthesisBorder::Zoom;
    bool enable_rolling_shutter = false;

    // Signal for progress reporting
    std::function<void(f32)> on_progress;

private:
    std::vector<FrameMotion> raw_motions_;
    std::vector<FrameMotion> corrections_;
    bool analyzed_ = false;

    void apply_affine_transform_(const uint8_t* src, uint8_t* dst,
                                 i32 w, i32 h,
                                 f64 dx, f64 dy, f64 rotation, f64 scale);
    uint8_t sample_border_(const uint8_t* src, i32 w, i32 h,
                           i32 x, i32 y, i32 ch);
};

} // namespace hola
