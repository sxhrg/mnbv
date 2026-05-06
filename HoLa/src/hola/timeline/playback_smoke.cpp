#include "hola/timeline/playback.h"

#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

std::string rational_string(const Rational& value) {
    return std::to_string(value.num()) + "/" + std::to_string(value.den());
}

void require_rational_eq(const Rational& actual,
                         const Rational& expected,
                         const std::string& message) {
    if (!(actual == expected)) {
        fail(message + " expected=" + rational_string(expected)
             + " actual=" + rational_string(actual));
    }
}

} // namespace

int main() {
    PlaybackEngine engine(Rational(24, 1));

    i32 play_events = 0;
    i32 pause_events = 0;
    i32 stop_events = 0;
    i32 time_events = 0;
    i32 loop_events = 0;

    engine.on_play.connect([&]() { ++play_events; });
    engine.on_pause.connect([&]() { ++pause_events; });
    engine.on_stop.connect([&]() { ++stop_events; });
    engine.on_time_changed.connect([&](const Rational&) { ++time_events; });
    engine.on_loop_point.connect([&]() { ++loop_events; });

    require(!engine.is_playing(), "engine should start paused");
    require(engine.current_frame() == 0, "engine should start at frame zero");

    engine.play();
    require(engine.is_playing(), "play should enable playback");
    require(play_events == 1, "play signal should fire once");
    require(engine.advance(Rational(1, 2)), "advance should move time while playing");
    require_rational_eq(engine.current_time(), Rational(1, 2),
                        "advance should move by the supplied delta");
    require(engine.current_frame() == 12, "half second at 24fps should land on frame 12");

    engine.pause();
    require(!engine.is_playing(), "pause should disable playback");
    require(pause_events == 1, "pause signal should fire once");
    require(!engine.advance(Rational(1, 4)),
            "advance should be ignored while playback is paused");
    require_rational_eq(engine.current_time(), Rational(1, 2),
                        "paused advance must not change the playhead");

    engine.set_speed(-4.0);
    require(engine.speed() == 0.0, "negative playback speeds should clamp to zero");
    engine.play();
    require(!engine.advance(Rational(1, 4)),
            "zero playback speed should not advance the playhead");
    require_rational_eq(engine.current_time(), Rational(1, 2),
                        "zero-speed advance must preserve the playhead");
    engine.pause();

    engine.set_speed(2.0);
    engine.seek(Rational(0));
    engine.play();
    require(engine.advance(Rational(1, 4)),
            "positive playback speed should resume deterministic advancement");
    require_rational_eq(engine.current_time(), Rational(1, 2),
                        "2x speed should double the explicit delta");
    engine.pause();

    engine.seek_frame(10);
    require(engine.current_frame() == 10, "seek_frame should land on the requested frame");
    engine.step_forward(5);
    require(engine.current_frame() == 15, "step_forward should move in whole frames");
    engine.step_backward(30);
    require(engine.current_frame() == 0, "step_backward should clamp at frame zero");

    engine.set_speed(1.0);
    engine.set_loop(true);
    engine.set_loop_range(Rational(2), Rational(1));
    engine.seek(Rational(3, 2));
    engine.play();
    require(engine.advance(Rational(11, 4)),
            "looped advance should handle large overshoot");
    require_rational_eq(engine.current_time(), Rational(5, 4),
                        "loop wrap should preserve overshoot modulo the loop duration");
    require(loop_events == 1, "loop signal should fire on wrap");

    engine.stop();
    require(!engine.is_playing(), "stop should leave playback paused");
    require(stop_events == 1, "stop signal should fire once");
    require_rational_eq(engine.current_time(), Rational(0),
                        "stop should reset the playhead to zero");
    require(time_events >= 5, "time change signal should fire for seek/advance operations");

    return 0;
}
