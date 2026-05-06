// hola/effects/time_effects.h
#pragma once

#include "../node/node.h"

#include "hola/animation/keyframe.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace hola {

enum class RetimeInterp : i32 {
    Nearest,
    FrameBlend,
    OpticalFlow,
};

struct SpeedPoint {
    Rational time;
    f32 speed = 1.0f;
    InterpMode interp = InterpMode::Bezier;
    BezierHandle handle_in;
    BezierHandle handle_out;
};

class SpeedRamp {
public:
    SpeedRamp();
    SpeedRamp(const SpeedRamp& other) : points_(other.points_) {}
    SpeedRamp& operator=(const SpeedRamp& other) {
        if (this != &other) {
            points_ = other.points_;
        }
        return *this;
    }
    SpeedRamp(SpeedRamp&& other) noexcept : points_(std::move(other.points_)) {}
    SpeedRamp& operator=(SpeedRamp&& other) noexcept {
        if (this != &other) {
            points_ = std::move(other.points_);
        }
        return *this;
    }

    i32 add_point(const SpeedPoint& point);
    void remove_point(i32 index);
    void move_point(i32 index, const Rational& new_time);
    SpeedPoint& point(i32 index) { return points_[index]; }
    const SpeedPoint& point(i32 index) const { return points_[index]; }
    i32 point_count() const { return static_cast<i32>(points_.size()); }

    f32 speed_at(const Rational& time) const;
    Rational source_time(const Rational& timeline_time) const;
    Rational timeline_time(const Rational& source_time) const;
    Rational output_duration(const Rational& input_duration) const;

    static SpeedRamp constant(f32 speed);
    static SpeedRamp ease_in(f32 from_speed, f32 to_speed, const Rational& duration);
    static SpeedRamp ease_out(f32 from_speed, f32 to_speed, const Rational& duration);
    static SpeedRamp speed_ramp(
        f32 normal_speed,
        f32 slow_speed,
        const Rational& ramp_in,
        const Rational& hold,
        const Rational& ramp_out);

    Signal<> changed;

private:
    f32 interpolate_speed(const SpeedPoint& a, const SpeedPoint& b, f32 t) const;

    std::vector<SpeedPoint> points_;
};

struct OpticalFlowField {
    i32 width = 0;
    i32 height = 0;
    std::vector<f32> flow_x;
    std::vector<f32> flow_y;
    std::vector<f32> confidence;
};

class OpticalFlowEngine {
public:
    enum class Quality : i32 { Fast, Good, Best };

    OpticalFlowEngine();

    void set_pyramid_levels(i32 levels) { pyramid_levels_ = levels; }
    void set_window_size(i32 size) { window_size_ = size; }
    void set_iterations(i32 iterations) { iterations_ = iterations; }
    void set_poly_n(i32 n) { poly_n_ = n; }
    void set_poly_sigma(f32 sigma) { poly_sigma_ = sigma; }
    void set_quality(Quality quality);

    OpticalFlowField compute_flow(
        const f32* frame_a,
        const f32* frame_b,
        i32 width,
        i32 height) const;

    void interpolate_frame(
        const f32* frame_a,
        const f32* frame_b,
        const OpticalFlowField& flow_ab,
        const OpticalFlowField& flow_ba,
        f32 t,
        f32* output,
        i32 width,
        i32 height) const;

    void generate_intermediate(
        const f32* frame_a,
        const f32* frame_b,
        f32 t,
        f32* output,
        i32 width,
        i32 height) const;

private:
    void compute_flow_pyramid(
        const f32* gray_a,
        const f32* gray_b,
        i32 width,
        i32 height,
        f32* flow_x,
        f32* flow_y) const;

    void compute_flow_level(
        const f32* gray_a,
        const f32* gray_b,
        i32 width,
        i32 height,
        f32* flow_x,
        f32* flow_y) const;

    void downsample(const f32* src, f32* dst, i32 src_w, i32 src_h) const;
    void upsample_flow(
        const f32* src_x,
        const f32* src_y,
        f32* dst_x,
        f32* dst_y,
        i32 src_w,
        i32 src_h) const;

    void detect_occlusions(
        const OpticalFlowField& flow_ab,
        const OpticalFlowField& flow_ba,
        std::vector<f32>& occlusion_mask,
        i32 width,
        i32 height) const;

    i32 pyramid_levels_ = 4;
    i32 window_size_ = 15;
    i32 iterations_ = 3;
    i32 poly_n_ = 5;
    f32 poly_sigma_ = 1.1f;
};

class TimeRemapNode : public Node {
public:
    TimeRemapNode();

    std::string id() const override { return "hola.time_remap"; }
    std::string name() const override { return "Time Remap"; }
    std::string category() const override { return "Time"; }
    NodePtr copy() const override;

    void value(
        const NodeValueTable& input_values,
        const NodeGlobals& globals,
        NodeValueTable& output) const override;

    Rational adjust_input_time(const Rational& time) const override;

    KeyframeTrack& time_curve() { return time_curve_; }
    const KeyframeTrack& time_curve() const { return time_curve_; }

    RetimeInterp interpolation() const { return interp_; }
    void set_interpolation(RetimeInterp mode) { interp_ = mode; }

    OpticalFlowEngine& flow_engine() { return flow_engine_; }
    const OpticalFlowEngine& flow_engine() const { return flow_engine_; }

private:
    KeyframeTrack time_curve_;
    RetimeInterp interp_ = RetimeInterp::FrameBlend;
    OpticalFlowEngine flow_engine_;
};

class SpeedEffectNode : public Node {
public:
    SpeedEffectNode();

    std::string id() const override { return "hola.speed_effect"; }
    std::string name() const override { return "Speed Effect"; }
    std::string category() const override { return "Time"; }
    NodePtr copy() const override;

    void value(
        const NodeValueTable& input_values,
        const NodeGlobals& globals,
        NodeValueTable& output) const override;

    Rational adjust_input_time(const Rational& time) const override;

    SpeedRamp& speed_ramp() { return speed_ramp_; }
    const SpeedRamp& speed_ramp() const { return speed_ramp_; }

    RetimeInterp interpolation() const { return interp_; }
    void set_interpolation(RetimeInterp mode) { interp_ = mode; }

    bool reverse() const { return reverse_; }
    void set_reverse(bool value) { reverse_ = value; }

    OpticalFlowEngine& flow_engine() { return flow_engine_; }
    const OpticalFlowEngine& flow_engine() const { return flow_engine_; }

private:
    SpeedRamp speed_ramp_;
    RetimeInterp interp_ = RetimeInterp::FrameBlend;
    bool reverse_ = false;
    OpticalFlowEngine flow_engine_;
};

class FreezeFrameNode : public Node {
public:
    FreezeFrameNode();

    std::string id() const override { return "hola.freeze_frame"; }
    std::string name() const override { return "Freeze Frame"; }
    std::string category() const override { return "Time"; }
    NodePtr copy() const override;

    void value(
        const NodeValueTable& input_values,
        const NodeGlobals& globals,
        NodeValueTable& output) const override;

    Rational adjust_input_time(const Rational& time) const override;

    Rational freeze_time() const { return freeze_time_; }
    void set_freeze_time(const Rational& time) { freeze_time_ = time; }

private:
    Rational freeze_time_;
};

class StrobeNode : public Node {
public:
    enum class StrobeMode : i32 {
        MakeTransparent,
        FreezeAndBlend,
        ColorOnly,
    };

    StrobeNode();

    std::string id() const override { return "hola.strobe"; }
    std::string name() const override { return "Strobe"; }
    std::string category() const override { return "Time"; }
    NodePtr copy() const override;

    void value(
        const NodeValueTable& input_values,
        const NodeGlobals& globals,
        NodeValueTable& output) const override;

    f32 strobe_interval() const { return interval_; }
    void set_strobe_interval(f32 frames) { interval_ = std::max(1.0f, frames); }

    bool random_phase() const { return random_phase_; }
    void set_random_phase(bool value) { random_phase_ = value; }

    StrobeMode mode() const { return mode_; }
    void set_mode(StrobeMode mode) { mode_ = mode; }

    f32 strobe_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};

private:
    f32 interval_ = 5.0f;
    bool random_phase_ = false;
    StrobeMode mode_ = StrobeMode::MakeTransparent;
};

} // namespace hola
