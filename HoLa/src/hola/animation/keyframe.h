#pragma once

#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include "hola/core/types.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace hola {

enum class InterpMode : i32 {
    Constant,
    Linear,
    Bezier,
    EaseIn,
    EaseOut,
    EaseInOut,
    Spring,
};

struct BezierHandle {
    f32 x = 0.0f;
    f32 y = 0.0f;
    bool linked = true;
};

using KeyValue = std::variant<
    f32,
    f64,
    i32,
    bool,
    std::array<f32, 2>,
    std::array<f32, 3>,
    std::array<f32, 4>,
    std::string>;

struct Keyframe {
    Rational time;
    KeyValue value;
    InterpMode interp = InterpMode::Bezier;
    BezierHandle handle_in;
    BezierHandle handle_out;
    f32 spring_stiffness = 200.0f;
    f32 spring_damping = 10.0f;
    f32 spring_mass = 1.0f;
};

class KeyframeTrack {
public:
    enum class LoopMode : i32 {
        None,
        Repeat,
        PingPong,
        Continue,
    };

    KeyframeTrack();
    explicit KeyframeTrack(const std::string& name);
    KeyframeTrack(const KeyframeTrack& other);
    KeyframeTrack& operator=(const KeyframeTrack& other);
    KeyframeTrack(KeyframeTrack&& other) noexcept;
    KeyframeTrack& operator=(KeyframeTrack&& other) noexcept;

    const std::string& name() const { return name_; }
    void set_name(const std::string& name) { name_ = name; }

    i32 add_keyframe(const Keyframe& kf);
    void remove_keyframe(i32 index);
    void move_keyframe(i32 index, const Rational& new_time);
    Keyframe& keyframe(i32 index) { return keyframes_[index]; }
    const Keyframe& keyframe(i32 index) const { return keyframes_[index]; }
    i32 keyframe_count() const { return static_cast<i32>(keyframes_.size()); }
    bool has_keyframes() const { return !keyframes_.empty(); }

    i32 keyframe_at(const Rational& time) const;
    i32 nearest_keyframe(const Rational& time) const;
    i32 prev_keyframe(const Rational& time) const;
    i32 next_keyframe(const Rational& time) const;

    Rational first_time() const;
    Rational last_time() const;

    f32 evaluate_float(const Rational& time) const;
    f64 evaluate_double(const Rational& time) const;
    KeyValue evaluate(const Rational& time) const;

    void set_static_value(const KeyValue& value) { static_value_ = value; }
    const KeyValue& static_value() const { return static_value_; }

    void set_pre_loop(LoopMode mode) { pre_loop_ = mode; }
    void set_post_loop(LoopMode mode) { post_loop_ = mode; }
    LoopMode pre_loop() const { return pre_loop_; }
    LoopMode post_loop() const { return post_loop_; }

    Signal<> changed;

private:
    f32 bezier_interpolate(
        f32 t,
        f32 v0,
        f32 v1,
        const BezierHandle& out_handle,
        const BezierHandle& in_handle) const;
    f32 spring_interpolate(f32 t, f32 v0, f32 v1, f32 stiffness, f32 damping, f32 mass) const;
    static f32 ease_in(f32 t);
    static f32 ease_out(f32 t);
    static f32 ease_in_out(f32 t);
    Rational apply_loop(const Rational& time) const;

    std::string name_;
    std::vector<Keyframe> keyframes_;
    KeyValue static_value_;
    LoopMode pre_loop_ = LoopMode::None;
    LoopMode post_loop_ = LoopMode::None;
};

class AnimationGroup {
public:
    AnimationGroup();
    explicit AnimationGroup(const std::string& param_name);

    const std::string& param_name() const { return param_name_; }

    KeyframeTrack& add_track(const std::string& name);
    KeyframeTrack* track(const std::string& name);
    const KeyframeTrack* track(const std::string& name) const;
    KeyframeTrack& track_at(i32 index) { return tracks_[index]; }
    const KeyframeTrack& track_at(i32 index) const { return tracks_[index]; }
    i32 track_count() const { return static_cast<i32>(tracks_.size()); }

    bool is_animated() const;
    void set_keyframe_at(const Rational& time, const KeyValue& value);
    void remove_keyframe_at(const Rational& time);

private:
    std::string param_name_;
    std::vector<KeyframeTrack> tracks_;
};

class AnimationManager {
public:
    AnimationManager();

    AnimationGroup& get_or_create(const std::string& param_name);
    AnimationGroup* find(const std::string& param_name);
    const AnimationGroup* find(const std::string& param_name) const;

    const std::vector<AnimationGroup>& groups() const { return groups_; }

    bool has_animation() const;
    Rational animation_start() const;
    Rational animation_end() const;

    void remove_all_keyframes_at(const Rational& time);
    void clear_all();

    Signal<> animation_changed;

private:
    std::vector<AnimationGroup> groups_;
};

class Expression {
public:
    Expression();
    ~Expression();

    void set_code(const std::string& code) { code_ = code; }
    const std::string& code() const { return code_; }

    bool compile();
    bool is_valid() const { return valid_; }
    const std::string& error() const { return error_; }

    f32 evaluate(const Rational& time, f32 current_value) const;
    void set_variable(const std::string& name, f32 value);

    static std::string wiggle(f32 freq, f32 amp);
    static std::string loop_out(const std::string& type = "cycle");
    static std::string time_remap(f32 speed);

private:
    std::string code_;
    bool valid_ = false;
    std::string error_;
    std::unordered_map<std::string, f32> variables_;
};

} // namespace hola
