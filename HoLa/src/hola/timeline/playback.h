#pragma once
#include "hola/timeline/timeline.h"
#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include <chrono>

namespace hola {

class PlaybackEngine {
public:
    explicit PlaybackEngine(const Rational& frame_rate = Rational(24, 1));

    // Transport controls
    void play();
    void pause();
    void stop();                    // stop and return to start
    void toggle_play_pause();

    // Seek
    void seek(const Rational& time);
    void seek_frame(i64 frame);
    void step_forward(i32 frames = 1);
    void step_backward(i32 frames = 1);
    void goto_start();
    void goto_end(const Rational& duration);

    // Loop
    void set_loop(bool enabled) { loop_ = enabled; }
    bool is_looping() const { return loop_; }
    void set_loop_range(const Rational& in, const Rational& out);

    // Speed
    void set_speed(f64 speed);
    f64 speed() const { return speed_; }

    // State
    bool is_playing() const { return playing_; }
    Rational current_time() const { return current_time_; }
    i64 current_frame() const;
    const Rational& frame_rate() const { return frame_rate_; }

    // Advance with a caller-supplied wall-clock delta.
    // Useful for deterministic tests and external transport clocks.
    bool advance(const Rational& elapsed);

    // Call this every frame to advance playback from the local steady clock.
    // Returns true if the current time changed
    bool tick();

    // Signals
    Signal<Rational> on_time_changed;
    Signal<> on_play;
    Signal<> on_pause;
    Signal<> on_stop;
    Signal<> on_loop_point;

private:
    Rational frame_rate_;
    Rational current_time_;
    Rational loop_in_;
    Rational loop_out_;
    f64 speed_ = 1.0;
    bool playing_ = false;
    bool loop_ = false;
    std::chrono::steady_clock::time_point last_tick_;
};

} // namespace hola
