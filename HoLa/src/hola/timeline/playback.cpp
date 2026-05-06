// hola/timeline/playback.cpp - Playback engine implementation
#include "hola/timeline/playback.h"
#include "hola/timeline/timebase.h"
#include <cmath>

namespace hola {
namespace {

timeline::SequenceTimeContext make_playback_context(const Rational& frame_rate) {
    timeline::SequenceTimeContext context;
    context.frame_rate = frame_rate;
    context.sample_rate = 48000;
    return context;
}

Rational normalize_playback_frame_rate(const Rational& frame_rate) {
    auto normalized = timeline::normalize_frame_rate(frame_rate);
    return normalized.ok() ? normalized.value() : Rational(24, 1);
}

Rational clamp_non_negative_time(const Rational& time) {
    return time < Rational(0) ? Rational(0) : time;
}

Rational speed_ratio(f64 speed) {
    if (!std::isfinite(speed) || speed <= 0.0) {
        return Rational(0);
    }
    return Rational::from_double(speed, 1000000);
}

Rational wrap_loop_time(const Rational& time, const Rational& loop_in, const Rational& loop_out) {
    const Rational loop_duration = loop_out - loop_in;
    if (loop_duration <= Rational(0)) {
        return loop_in;
    }

    Rational relative = time - loop_in;
    if (relative < Rational(0)) {
        return loop_in;
    }

    const f64 loop_duration_seconds = loop_duration.to_double();
    if (loop_duration_seconds <= 0.0) {
        return loop_in;
    }

    const i64 loops = static_cast<i64>(
        std::floor(relative.to_double() / loop_duration_seconds));
    if (loops > 0) {
        relative -= loop_duration * Rational(loops);
    }

    while (relative >= loop_duration) {
        relative -= loop_duration;
    }
    while (relative < Rational(0)) {
        relative += loop_duration;
    }
    return loop_in + relative;
}

} // namespace

PlaybackEngine::PlaybackEngine(const Rational& frame_rate)
    : frame_rate_(normalize_playback_frame_rate(frame_rate))
    , current_time_(0)
    , loop_in_(0)
    , loop_out_(0)
    , last_tick_(std::chrono::steady_clock::now())
{
}

void PlaybackEngine::play() {
    if (playing_) return;
    playing_ = true;
    last_tick_ = std::chrono::steady_clock::now();
    on_play.emit();
}

void PlaybackEngine::pause() {
    if (!playing_) return;
    playing_ = false;
    on_pause.emit();
}

void PlaybackEngine::stop() {
    playing_ = false;
    current_time_ = Rational(0);
    on_stop.emit();
    on_time_changed.emit(current_time_);
}

void PlaybackEngine::toggle_play_pause() {
    if (playing_) {
        pause();
    } else {
        play();
    }
}

void PlaybackEngine::seek(const Rational& time) {
    current_time_ = time;
    if (current_time_ < Rational(0)) {
        current_time_ = Rational(0);
    }
    last_tick_ = std::chrono::steady_clock::now();
    on_time_changed.emit(current_time_);
}

void PlaybackEngine::seek_frame(i64 frame) {
    auto time = timeline::frame_index_to_time(frame, make_playback_context(frame_rate_));
    if (!time.ok()) {
        return;
    }
    seek(time.value());
}

void PlaybackEngine::step_forward(i32 frames) {
    const i64 next_frame = current_frame() + static_cast<i64>(frames);
    seek_frame(next_frame);
}

void PlaybackEngine::step_backward(i32 frames) {
    i64 next_frame = current_frame() - static_cast<i64>(frames);
    if (next_frame < 0) {
        next_frame = 0;
    }
    seek_frame(next_frame);
}

void PlaybackEngine::goto_start() {
    seek(Rational(0));
}

void PlaybackEngine::goto_end(const Rational& duration) {
    seek(duration);
}

void PlaybackEngine::set_loop_range(const Rational& in, const Rational& out) {
    loop_in_ = clamp_non_negative_time(in < out ? in : out);
    loop_out_ = clamp_non_negative_time(in < out ? out : in);
}

void PlaybackEngine::set_speed(f64 speed) {
    speed_ = std::isfinite(speed) && speed > 0.0 ? speed : 0.0;
    last_tick_ = std::chrono::steady_clock::now();
}

i64 PlaybackEngine::current_frame() const {
    auto frame = timeline::time_to_frame_index(current_time_,
                                               make_playback_context(frame_rate_),
                                               timeline::TimeRounding::Floor);
    return frame.ok() ? frame.value() : 0;
}

bool PlaybackEngine::advance(const Rational& elapsed) {
    if (!playing_) return false;

    const Rational clamped_elapsed = clamp_non_negative_time(elapsed);
    if (clamped_elapsed.is_zero()) {
        return false;
    }

    const Rational rate = speed_ratio(speed_);
    if (rate.is_zero()) {
        return false;
    }

    const Rational old_time = current_time_;
    current_time_ = clamp_non_negative_time(current_time_ + clamped_elapsed * rate);

    bool looped = false;
    if (loop_ && loop_out_ > loop_in_ && current_time_ >= loop_out_) {
        current_time_ = wrap_loop_time(current_time_, loop_in_, loop_out_);
        looped = true;
    }

    if (looped) {
        on_loop_point.emit();
    }
    if (current_time_ != old_time) {
        on_time_changed.emit(current_time_);
        return true;
    }
    return false;
}

bool PlaybackEngine::tick() {
    if (!playing_) return false;

    auto now = std::chrono::steady_clock::now();
    std::chrono::duration<f64> elapsed = now - last_tick_;
    last_tick_ = now;

    // Advance by elapsed real time * speed
    f64 delta_seconds = elapsed.count() * speed_;

    // Convert to Rational: use microsecond precision
    i64 delta_us = static_cast<i64>(delta_seconds * 1000000.0);
    if (delta_us <= 0) return false;

    return advance(Rational(delta_us, 1000000));
}

} // namespace hola
