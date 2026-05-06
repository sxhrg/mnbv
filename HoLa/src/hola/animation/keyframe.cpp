// hola/animation/keyframe.cpp
#include "hola/animation/keyframe.h"

#include "hola/algo/interpolation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <random>
#include <type_traits>
#include <unordered_map>
#include <utility>

namespace hola {

namespace {

std::optional<f64> key_value_as_f64(const KeyValue& value) {
    if (const auto* scalar = std::get_if<f32>(&value)) {
        return static_cast<f64>(*scalar);
    }
    if (const auto* scalar = std::get_if<f64>(&value)) {
        return *scalar;
    }
    if (const auto* scalar = std::get_if<i32>(&value)) {
        return static_cast<f64>(*scalar);
    }
    if (const auto* scalar = std::get_if<bool>(&value)) {
        return *scalar ? 1.0 : 0.0;
    }
    return std::nullopt;
}

template <size_t N>
const std::array<f32, N>* key_value_as_array(const KeyValue& value) {
    return std::get_if<std::array<f32, N>>(&value);
}

f32 interpolate_scalar_value(const Keyframe& from,
                             const Keyframe& to,
                             f32 start_value,
                             f32 end_value,
                             f32 fraction) {
    switch (from.interp) {
        case InterpMode::Constant:
            return start_value;
        case InterpMode::Linear:
            return start_value + (end_value - start_value) * fraction;
        case InterpMode::Bezier: {
            f32 u = algo::solve_cubic_bezier_parameter(
                algo::clampf(fraction, 0.0f, 1.0f),
                0.0f,
                from.handle_out.x,
                1.0f + to.handle_in.x,
                1.0f);
            return algo::cubic_bezier(start_value,
                                      start_value + from.handle_out.y,
                                      end_value + to.handle_in.y,
                                      end_value,
                                      u);
        }
        case InterpMode::EaseIn:
            return start_value + (end_value - start_value) * algo::ease_in(fraction);
        case InterpMode::EaseOut:
            return start_value + (end_value - start_value) * algo::ease_out(fraction);
        case InterpMode::EaseInOut:
            return start_value + (end_value - start_value) * algo::ease_in_out(fraction);
        case InterpMode::Spring:
            return algo::damped_spring(fraction,
                                       start_value,
                                       end_value,
                                       from.spring_stiffness,
                                       from.spring_damping,
                                       from.spring_mass);
    }

    return start_value;
}

KeyValue cast_numeric_result(const KeyValue& from, const KeyValue& to, f64 value) {
    if (std::holds_alternative<f64>(from) || std::holds_alternative<f64>(to)) {
        return value;
    }
    if (std::holds_alternative<f32>(from) || std::holds_alternative<f32>(to)) {
        return static_cast<f32>(value);
    }
    if (std::holds_alternative<i32>(from) || std::holds_alternative<i32>(to)) {
        return static_cast<i32>(std::lround(value));
    }
    if (std::holds_alternative<bool>(from) || std::holds_alternative<bool>(to)) {
        return value >= 0.5;
    }
    return static_cast<f32>(value);
}

KeyValue step_value(const Keyframe& from, const Keyframe& to, f32 fraction) {
    return fraction >= 1.0f - 1e-6f ? to.value : from.value;
}

template <size_t N>
KeyValue interpolate_array_value(const Keyframe& from, const Keyframe& to, f32 fraction) {
    const auto* start = key_value_as_array<N>(from.value);
    const auto* end = key_value_as_array<N>(to.value);
    if (start == nullptr || end == nullptr) {
        return step_value(from, to, fraction);
    }

    std::array<f32, N> interpolated{};
    for (size_t index = 0; index < N; ++index) {
        interpolated[index] =
            interpolate_scalar_value(from, to, (*start)[index], (*end)[index], fraction);
    }
    return interpolated;
}

KeyValue interpolate_between_keyframes(const Keyframe& from,
                                       const Keyframe& to,
                                       f64 mapped_time) {
    const f64 start_time = from.time.to_double();
    const f64 end_time = to.time.to_double();
    if (std::abs(end_time - start_time) < 1e-9) {
        return to.value;
    }

    const f32 fraction = static_cast<f32>((mapped_time - start_time) / (end_time - start_time));
    if (std::holds_alternative<std::string>(from.value) || std::holds_alternative<std::string>(to.value) ||
        std::holds_alternative<bool>(from.value) || std::holds_alternative<bool>(to.value)) {
        return step_value(from, to, fraction);
    }

    if (const auto start_scalar = key_value_as_f64(from.value)) {
        if (const auto end_scalar = key_value_as_f64(to.value)) {
            const f32 interpolated = interpolate_scalar_value(
                from,
                to,
                static_cast<f32>(*start_scalar),
                static_cast<f32>(*end_scalar),
                fraction);
            return cast_numeric_result(from.value, to.value, static_cast<f64>(interpolated));
        }
    }

    if (std::holds_alternative<std::array<f32, 2>>(from.value) &&
        std::holds_alternative<std::array<f32, 2>>(to.value)) {
        return interpolate_array_value<2>(from, to, fraction);
    }
    if (std::holds_alternative<std::array<f32, 3>>(from.value) &&
        std::holds_alternative<std::array<f32, 3>>(to.value)) {
        return interpolate_array_value<3>(from, to, fraction);
    }
    if (std::holds_alternative<std::array<f32, 4>>(from.value) &&
        std::holds_alternative<std::array<f32, 4>>(to.value)) {
        return interpolate_array_value<4>(from, to, fraction);
    }

    return step_value(from, to, fraction);
}

template <size_t N>
KeyValue continue_array_value(const Keyframe& from, const Keyframe& to, f64 mapped_time) {
    const auto* start = key_value_as_array<N>(from.value);
    const auto* end = key_value_as_array<N>(to.value);
    if (start == nullptr || end == nullptr) {
        return mapped_time <= from.time.to_double() ? from.value : to.value;
    }

    const f64 start_time = from.time.to_double();
    const f64 end_time = to.time.to_double();
    if (std::abs(end_time - start_time) < 1e-9) {
        return mapped_time <= start_time ? from.value : to.value;
    }

    std::array<f32, N> extrapolated{};
    for (size_t index = 0; index < N; ++index) {
        const f64 slope = (static_cast<f64>((*end)[index]) - static_cast<f64>((*start)[index])) /
            (end_time - start_time);
        extrapolated[index] =
            static_cast<f32>(static_cast<f64>((*start)[index]) + slope * (mapped_time - start_time));
    }
    return extrapolated;
}

KeyValue continue_value(const Keyframe& from, const Keyframe& to, f64 mapped_time) {
    if (std::holds_alternative<std::string>(from.value) || std::holds_alternative<std::string>(to.value) ||
        std::holds_alternative<bool>(from.value) || std::holds_alternative<bool>(to.value)) {
        return mapped_time <= from.time.to_double() ? from.value : to.value;
    }

    if (const auto start_scalar = key_value_as_f64(from.value)) {
        if (const auto end_scalar = key_value_as_f64(to.value)) {
            const f64 start_time = from.time.to_double();
            const f64 end_time = to.time.to_double();
            if (std::abs(end_time - start_time) < 1e-9) {
                return cast_numeric_result(from.value, to.value, *start_scalar);
            }
            const f64 slope = (*end_scalar - *start_scalar) / (end_time - start_time);
            return cast_numeric_result(from.value,
                                       to.value,
                                       *start_scalar + slope * (mapped_time - start_time));
        }
    }

    if (std::holds_alternative<std::array<f32, 2>>(from.value) &&
        std::holds_alternative<std::array<f32, 2>>(to.value)) {
        return continue_array_value<2>(from, to, mapped_time);
    }
    if (std::holds_alternative<std::array<f32, 3>>(from.value) &&
        std::holds_alternative<std::array<f32, 3>>(to.value)) {
        return continue_array_value<3>(from, to, mapped_time);
    }
    if (std::holds_alternative<std::array<f32, 4>>(from.value) &&
        std::holds_alternative<std::array<f32, 4>>(to.value)) {
        return continue_array_value<4>(from, to, mapped_time);
    }

    return mapped_time <= from.time.to_double() ? from.value : to.value;
}

std::optional<KeyValue> evaluate_continued_value(const std::vector<Keyframe>& keyframes,
                                                 KeyframeTrack::LoopMode loop_mode,
                                                 bool before_range,
                                                 f64 mapped_time) {
    if (loop_mode != KeyframeTrack::LoopMode::Continue || keyframes.size() < 2) {
        return std::nullopt;
    }

    if (before_range) {
        return continue_value(keyframes[0], keyframes[1], mapped_time);
    }
    return continue_value(keyframes[keyframes.size() - 2], keyframes.back(), mapped_time);
}

} // namespace

KeyframeTrack::KeyframeTrack() = default;

KeyframeTrack::KeyframeTrack(const std::string& name) : name_(name) {}

KeyframeTrack::KeyframeTrack(const KeyframeTrack& other)
    : name_(other.name_),
      keyframes_(other.keyframes_),
      static_value_(other.static_value_),
      pre_loop_(other.pre_loop_),
      post_loop_(other.post_loop_) {}

KeyframeTrack& KeyframeTrack::operator=(const KeyframeTrack& other) {
    if (this == &other) {
        return *this;
    }

    name_ = other.name_;
    keyframes_ = other.keyframes_;
    static_value_ = other.static_value_;
    pre_loop_ = other.pre_loop_;
    post_loop_ = other.post_loop_;
    return *this;
}

KeyframeTrack::KeyframeTrack(KeyframeTrack&& other) noexcept
    : name_(std::move(other.name_)),
      keyframes_(std::move(other.keyframes_)),
      static_value_(std::move(other.static_value_)),
      pre_loop_(other.pre_loop_),
      post_loop_(other.post_loop_) {}

KeyframeTrack& KeyframeTrack::operator=(KeyframeTrack&& other) noexcept {
    if (this == &other) {
        return *this;
    }

    name_ = std::move(other.name_);
    keyframes_ = std::move(other.keyframes_);
    static_value_ = std::move(other.static_value_);
    pre_loop_ = other.pre_loop_;
    post_loop_ = other.post_loop_;
    return *this;
}

i32 KeyframeTrack::add_keyframe(const Keyframe& kf) {
    auto it = std::lower_bound(
        keyframes_.begin(),
        keyframes_.end(),
        kf,
        [](const Keyframe& a, const Keyframe& b) {
            return a.time.to_double() < b.time.to_double();
        });
    i32 index = static_cast<i32>(it - keyframes_.begin());
    keyframes_.insert(it, kf);
    changed.emit();
    return index;
}

void KeyframeTrack::remove_keyframe(i32 index) {
    if (index >= 0 && index < static_cast<i32>(keyframes_.size())) {
        keyframes_.erase(keyframes_.begin() + index);
        changed.emit();
    }
}

void KeyframeTrack::move_keyframe(i32 index, const Rational& new_time) {
    if (index < 0 || index >= static_cast<i32>(keyframes_.size())) {
        return;
    }

    keyframes_[index].time = new_time;
    std::sort(
        keyframes_.begin(),
        keyframes_.end(),
        [](const Keyframe& a, const Keyframe& b) {
            return a.time.to_double() < b.time.to_double();
        });
    changed.emit();
}

i32 KeyframeTrack::keyframe_at(const Rational& time) const {
    f64 t = time.to_double();
    for (i32 i = 0; i < static_cast<i32>(keyframes_.size()); ++i) {
        if (std::abs(keyframes_[i].time.to_double() - t) < 1e-9) {
            return i;
        }
    }
    return -1;
}

i32 KeyframeTrack::nearest_keyframe(const Rational& time) const {
    if (keyframes_.empty()) {
        return -1;
    }

    f64 t = time.to_double();
    i32 best = 0;
    f64 best_dist = std::abs(keyframes_[0].time.to_double() - t);
    for (i32 i = 1; i < static_cast<i32>(keyframes_.size()); ++i) {
        f64 dist = std::abs(keyframes_[i].time.to_double() - t);
        if (dist < best_dist) {
            best_dist = dist;
            best = i;
        }
    }
    return best;
}

i32 KeyframeTrack::prev_keyframe(const Rational& time) const {
    f64 t = time.to_double();
    for (i32 i = static_cast<i32>(keyframes_.size()) - 1; i >= 0; --i) {
        if (keyframes_[i].time.to_double() < t - 1e-9) {
            return i;
        }
    }
    return -1;
}

i32 KeyframeTrack::next_keyframe(const Rational& time) const {
    f64 t = time.to_double();
    for (i32 i = 0; i < static_cast<i32>(keyframes_.size()); ++i) {
        if (keyframes_[i].time.to_double() > t + 1e-9) {
            return i;
        }
    }
    return -1;
}

Rational KeyframeTrack::first_time() const {
    return keyframes_.empty() ? Rational(0, 1) : keyframes_.front().time;
}

Rational KeyframeTrack::last_time() const {
    return keyframes_.empty() ? Rational(0, 1) : keyframes_.back().time;
}

f32 KeyframeTrack::evaluate_float(const Rational& time) const {
    if (keyframes_.empty()) {
        if (const auto scalar = key_value_as_f64(static_value_)) {
            return static_cast<f32>(*scalar);
        }
        return 0.0f;
    }

    Rational mapped = apply_loop(time);
    f64 td = mapped.to_double();
    const f64 first_time = keyframes_.front().time.to_double();
    const f64 last_time = keyframes_.back().time.to_double();

    if (td < first_time) {
        if (const auto continued =
                evaluate_continued_value(keyframes_, pre_loop_, true, td)) {
            if (const auto scalar = key_value_as_f64(*continued)) {
                return static_cast<f32>(*scalar);
            }
        }
    }
    if (td > last_time) {
        if (const auto continued =
                evaluate_continued_value(keyframes_, post_loop_, false, td)) {
            if (const auto scalar = key_value_as_f64(*continued)) {
                return static_cast<f32>(*scalar);
            }
        }
    }

    if (td <= first_time) {
        if (const auto scalar = key_value_as_f64(keyframes_.front().value)) {
            return static_cast<f32>(*scalar);
        }
        return 0.0f;
    }

    if (td >= last_time) {
        if (const auto scalar = key_value_as_f64(keyframes_.back().value)) {
            return static_cast<f32>(*scalar);
        }
        return 0.0f;
    }

    i32 idx = 0;
    for (i32 i = 0; i < static_cast<i32>(keyframes_.size()) - 1; ++i) {
        if (td >= keyframes_[i].time.to_double() &&
            td <= keyframes_[i + 1].time.to_double()) {
            idx = i;
            break;
        }
    }

    const auto& kf0 = keyframes_[idx];
    const auto& kf1 = keyframes_[idx + 1];
    const auto interpolated = interpolate_between_keyframes(kf0, kf1, td);
    if (const auto scalar = key_value_as_f64(interpolated)) {
        return static_cast<f32>(*scalar);
    }
    return 0.0f;
}

f64 KeyframeTrack::evaluate_double(const Rational& time) const {
    if (keyframes_.empty()) {
        return key_value_as_f64(static_value_).value_or(0.0);
    }
    return key_value_as_f64(evaluate(time)).value_or(0.0);
}

KeyValue KeyframeTrack::evaluate(const Rational& time) const {
    if (keyframes_.empty()) {
        return static_value_;
    }

    const Rational mapped = apply_loop(time);
    const f64 td = mapped.to_double();
    const f64 first_time = keyframes_.front().time.to_double();
    const f64 last_time = keyframes_.back().time.to_double();

    if (td < first_time) {
        if (const auto continued = evaluate_continued_value(keyframes_, pre_loop_, true, td)) {
            return *continued;
        }
    }
    if (td > last_time) {
        if (const auto continued = evaluate_continued_value(keyframes_, post_loop_, false, td)) {
            return *continued;
        }
    }

    if (td <= first_time) {
        return keyframes_.front().value;
    }
    if (td >= last_time) {
        return keyframes_.back().value;
    }

    for (i32 i = 0; i < static_cast<i32>(keyframes_.size()) - 1; ++i) {
        const f64 start_time = keyframes_[i].time.to_double();
        const f64 end_time = keyframes_[i + 1].time.to_double();
        if (td >= start_time && td <= end_time) {
            return interpolate_between_keyframes(keyframes_[i], keyframes_[i + 1], td);
        }
    }

    return keyframes_.back().value;
}

f32 KeyframeTrack::bezier_interpolate(
    f32 t,
    f32 v0,
    f32 v1,
    const BezierHandle& out_handle,
    const BezierHandle& in_handle) const {
    f32 u = algo::solve_cubic_bezier_parameter(
        algo::clampf(t, 0.0f, 1.0f),
        0.0f,
        out_handle.x,
        1.0f + in_handle.x,
        1.0f);
    return algo::cubic_bezier(
        v0,
        v0 + out_handle.y,
        v1 + in_handle.y,
        v1,
        u);
}

f32 KeyframeTrack::spring_interpolate(
    f32 t,
    f32 v0,
    f32 v1,
    f32 stiffness,
    f32 damping,
    f32 mass) const {
    return algo::damped_spring(t, v0, v1, stiffness, damping, mass);
}

f32 KeyframeTrack::ease_in(f32 t) {
    return algo::ease_in(t);
}

f32 KeyframeTrack::ease_out(f32 t) {
    return algo::ease_out(t);
}

f32 KeyframeTrack::ease_in_out(f32 t) {
    return algo::ease_in_out(t);
}

Rational KeyframeTrack::apply_loop(const Rational& time) const {
    if (keyframes_.size() < 2) {
        return time;
    }

    f64 t = time.to_double();
    f64 first = keyframes_.front().time.to_double();
    f64 last = keyframes_.back().time.to_double();
    f64 duration = last - first;
    if (duration <= 0.0) {
        return time;
    }

    if (t < first && pre_loop_ != LoopMode::None) {
        f64 offset = first - t;
        switch (pre_loop_) {
            case LoopMode::Repeat: {
                f64 wrapped = std::fmod(offset, duration);
                return Rational(static_cast<i64>((last - wrapped) * 1000), 1000);
            }
            case LoopMode::PingPong: {
                f64 cycles = offset / duration;
                i32 n = static_cast<i32>(cycles);
                f64 frac = cycles - n;
                f64 pos = (n % 2 == 0) ? first + frac * duration : last - frac * duration;
                return Rational(static_cast<i64>(pos * 1000), 1000);
            }
            case LoopMode::Continue:
                return time;
            case LoopMode::None:
                break;
        }
    }

    if (t > last && post_loop_ != LoopMode::None) {
        f64 offset = t - last;
        switch (post_loop_) {
            case LoopMode::Repeat: {
                f64 wrapped = std::fmod(offset, duration);
                return Rational(static_cast<i64>((first + wrapped) * 1000), 1000);
            }
            case LoopMode::PingPong: {
                f64 cycles = offset / duration;
                i32 n = static_cast<i32>(cycles);
                f64 frac = cycles - n;
                f64 pos = (n % 2 == 0) ? last - frac * duration : first + frac * duration;
                return Rational(static_cast<i64>(pos * 1000), 1000);
            }
            case LoopMode::Continue:
                return time;
            case LoopMode::None:
                break;
        }
    }

    return time;
}

AnimationGroup::AnimationGroup() = default;

AnimationGroup::AnimationGroup(const std::string& param_name) : param_name_(param_name) {}

KeyframeTrack& AnimationGroup::add_track(const std::string& name) {
    tracks_.emplace_back(name);
    return tracks_.back();
}

KeyframeTrack* AnimationGroup::track(const std::string& name) {
    for (auto& track : tracks_) {
        if (track.name() == name) {
            return &track;
        }
    }
    return nullptr;
}

const KeyframeTrack* AnimationGroup::track(const std::string& name) const {
    for (const auto& track : tracks_) {
        if (track.name() == name) {
            return &track;
        }
    }
    return nullptr;
}

bool AnimationGroup::is_animated() const {
    for (const auto& track : tracks_) {
        if (track.has_keyframes()) {
            return true;
        }
    }
    return false;
}

void AnimationGroup::set_keyframe_at(const Rational& time, const KeyValue& value) {
    for (auto& track : tracks_) {
        Keyframe kf;
        kf.time = time;
        kf.value = value;
        track.add_keyframe(kf);
    }
}

void AnimationGroup::remove_keyframe_at(const Rational& time) {
    for (auto& track : tracks_) {
        i32 idx = track.keyframe_at(time);
        if (idx >= 0) {
            track.remove_keyframe(idx);
        }
    }
}

AnimationManager::AnimationManager() = default;

AnimationGroup& AnimationManager::get_or_create(const std::string& param_name) {
    for (auto& group : groups_) {
        if (group.param_name() == param_name) {
            return group;
        }
    }
    groups_.emplace_back(param_name);
    return groups_.back();
}

AnimationGroup* AnimationManager::find(const std::string& param_name) {
    for (auto& group : groups_) {
        if (group.param_name() == param_name) {
            return &group;
        }
    }
    return nullptr;
}

const AnimationGroup* AnimationManager::find(const std::string& param_name) const {
    for (const auto& group : groups_) {
        if (group.param_name() == param_name) {
            return &group;
        }
    }
    return nullptr;
}

bool AnimationManager::has_animation() const {
    for (const auto& group : groups_) {
        if (group.is_animated()) {
            return true;
        }
    }
    return false;
}

Rational AnimationManager::animation_start() const {
    Rational earliest(999999, 1);
    for (const auto& group : groups_) {
        for (i32 i = 0; i < group.track_count(); ++i) {
            auto& track = const_cast<AnimationGroup&>(group).track_at(i);
            if (track.has_keyframes() &&
                track.first_time().to_double() < earliest.to_double()) {
                earliest = track.first_time();
            }
        }
    }
    return earliest;
}

Rational AnimationManager::animation_end() const {
    Rational latest(0, 1);
    for (const auto& group : groups_) {
        for (i32 i = 0; i < group.track_count(); ++i) {
            auto& track = const_cast<AnimationGroup&>(group).track_at(i);
            if (track.has_keyframes() &&
                track.last_time().to_double() > latest.to_double()) {
                latest = track.last_time();
            }
        }
    }
    return latest;
}

void AnimationManager::remove_all_keyframes_at(const Rational& time) {
    for (auto& group : groups_) {
        group.remove_keyframe_at(time);
    }
}

void AnimationManager::clear_all() {
    groups_.clear();
    animation_changed.emit();
}

Expression::Expression() = default;

Expression::~Expression() = default;

bool Expression::compile() {
    if (code_.empty()) {
        valid_ = false;
        error_ = "Empty expression";
        return false;
    }

    valid_ = true;
    error_.clear();

    i32 depth = 0;
    for (char c : code_) {
        if (c == '(') {
            ++depth;
        }
        if (c == ')') {
            --depth;
        }
        if (depth < 0) {
            valid_ = false;
            error_ = "Mismatched parentheses";
            return false;
        }
    }

    if (depth != 0) {
        valid_ = false;
        error_ = "Mismatched parentheses";
        return false;
    }

    return true;
}

f32 Expression::evaluate(const Rational& time, f32 current_value) const {
    if (!valid_) {
        return current_value;
    }

    f32 t = static_cast<f32>(time.to_double());

    if (code_.find("wiggle") != std::string::npos) {
        f32 freq = 5.0f;
        f32 amp = 10.0f;
        auto pos = code_.find("wiggle(");
        if (pos != std::string::npos) {
            auto end = code_.find(")", pos);
            auto comma = code_.find(",", pos);
            if (comma != std::string::npos && end != std::string::npos) {
                freq = std::stof(code_.substr(pos + 7, comma - pos - 7));
                amp = std::stof(code_.substr(comma + 1, end - comma - 1));
            }
        }

        f32 noise = std::sin(t * freq * 6.2832f) * 0.5f +
                    std::sin(t * freq * 2.3f * 6.2832f) * 0.3f +
                    std::sin(t * freq * 4.7f * 6.2832f) * 0.2f;
        return current_value + noise * amp;
    }

    if (code_ == "time") {
        return t;
    }
    if (code_ == "value") {
        return current_value;
    }

    if (code_.find("time") != std::string::npos) {
        std::string expr = code_;
        if (expr.find("time *") != std::string::npos ||
            expr.find("time*") != std::string::npos) {
            auto pos = expr.find("time");
            auto after = expr.substr(pos + 4);
            size_t i = 0;
            while (i < after.size() && (after[i] == ' ' || after[i] == '*')) {
                ++i;
            }
            if (i < after.size()) {
                f32 multiplier = std::stof(after.substr(i));
                return t * multiplier;
            }
        }
    }

    return current_value;
}

void Expression::set_variable(const std::string& name, f32 value) {
    variables_[name] = value;
}

std::string Expression::wiggle(f32 freq, f32 amp) {
    return "wiggle(" + std::to_string(freq) + "," + std::to_string(amp) + ")";
}

std::string Expression::loop_out(const std::string& type) {
    return "loopOut(\"" + type + "\")";
}

std::string Expression::time_remap(f32 speed) {
    return "time * " + std::to_string(speed);
}

} // namespace hola
