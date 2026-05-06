#include "hola/timeline/playback.h"
#include "hola/timeline/sequence.h"
#include "hola/timeline/timebase.h"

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

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

void assert_sequence_time_context_normalization() {
    SequenceSettings settings;
    settings.name = "Timebase Sequence";
    settings.frame_rate = Rational::fps_24();
    settings.preview_frame_rate = Rational::fps_24();
    settings.sample_rate = 48000;
    settings.timecode_start_frame = 24 * 60 * 60;

    Sequence sequence(settings);
    const auto context = sequence.time_context();

    require(context.frame_rate == Rational(24, 1), "sequence frame rate should normalize to fps");
    require(sequence.frame_duration() == Rational(1, 24), "frame duration mismatch");
    require(sequence.sample_duration() == Rational(1, 48000), "sample duration mismatch");
    require(sequence.preview_frame_duration() == Rational(1, 24),
            "preview frame duration mismatch");

    require(require_ok(sequence.time_to_frame_index(Rational(1, 4)),
                       "quarter-second frame index conversion failed") == 6,
            "quarter-second should resolve to frame 6");
    require(require_ok(sequence.frame_index_to_time(6),
                       "frame-to-time conversion failed") == Rational(1, 4),
            "frame 6 should resolve to quarter-second");
    require(require_ok(sequence.time_to_sample_index(Rational(1, 4)),
                       "quarter-second sample conversion failed") == 12000,
            "quarter-second should resolve to 12000 samples");
    require(require_ok(sequence.sample_index_to_time(12000),
                       "sample-to-time conversion failed") == Rational(1, 4),
            "sample-to-time quarter-second mismatch");
    require(require_ok(sequence.snap_time_to_frame(Rational(13, 100)),
                       "snap-to-frame conversion failed") == Rational(1, 8),
            "0.13s should snap to frame 3 at 24fps");

    require(require_ok(sequence.format_timecode(Rational(0)),
                       "format timecode at sequence start failed") == "01:00:00:00",
            "sequence start timecode mismatch");
    require(require_ok(sequence.format_timecode(Rational(1, 4)),
                       "format timecode at quarter-second failed") == "01:00:00:06",
            "quarter-second timecode mismatch");

    const Rational parsed =
        require_ok(sequence.parse_timecode("01:00:00:12"), "parse timecode failed");
    require(require_ok(sequence.time_to_frame_index(parsed),
                       "parsed timecode frame conversion failed") == 12,
            "parsed timecode should resolve to frame 12");
}

void assert_drop_frame_sequence_semantics() {
    SequenceManager manager;
    Sequence* sequence = manager.create_from_preset("1080p2997");
    require(sequence != nullptr, "29.97 preset should exist");
    require(sequence->uses_drop_frame_timecode(),
            "29.97 preset should default to drop-frame timecode");

    const auto formatted =
        require_ok(sequence->format_timecode(Rational(600, 1)),
                   "drop-frame 10-minute timecode formatting failed");
    require(formatted == "00:10:00;00", "drop-frame 10-minute boundary mismatch");

    const Rational parsed =
        require_ok(sequence->parse_timecode("00:10:00;00"),
                   "drop-frame timecode parsing failed");
    require(require_ok(sequence->time_to_frame_index(parsed),
                       "drop-frame parsed frame index failed") == 17982,
            "drop-frame 10-minute timecode should resolve to frame 17982");
}

void assert_timebase_helpers() {
    timeline::SequenceTimeContext context;
    context.frame_rate = Rational(30000, 1001);
    context.sample_rate = 48000;
    context.drop_frame_timecode = true;

    require_ok(timeline::validate_time_context(context),
               "drop-frame time context validation failed");
    require(timeline::supports_drop_frame_timecode(context.frame_rate),
            "29.97 frame rate should support drop-frame timecode");

    const auto timecode =
        require_ok(timeline::time_to_timecode(Rational(600, 1), context),
                   "timeline time-to-timecode conversion failed");
    require(timecode.to_string() == "00:10:00;00",
            "timeline drop-frame helper mismatch");
    const Rational roundtrip =
        require_ok(timeline::timecode_to_time(timecode, context),
                   "timeline timecode-to-time conversion failed");
    require(require_ok(timeline::time_to_frame_index(roundtrip, context),
                       "timeline time roundtrip frame conversion failed") == 17982,
            "timeline timecode roundtrip frame mismatch");
}

void assert_playback_engine_uses_frame_timebase() {
    PlaybackEngine playback(Rational::fps_24());
    playback.seek_frame(12);

    require(playback.current_time() == Rational(1, 2), "seek_frame should land on half second");
    require(playback.current_frame() == 12, "current_frame should match seeked frame");

    playback.step_backward(2);
    require(playback.current_frame() == 10, "step_backward should subtract frames");
    require(playback.current_time() == Rational(5, 12),
            "step_backward should reuse exact frame conversion");

    playback.step_forward(3);
    require(playback.current_frame() == 13, "step_forward should add frames");
    require(playback.current_time() == Rational(13, 24),
            "step_forward should reuse exact frame conversion");
}

} // namespace

int main() {
    assert_sequence_time_context_normalization();
    assert_drop_frame_sequence_semantics();
    assert_timebase_helpers();
    assert_playback_engine_uses_frame_timebase();

    std::cout << "timebase_smoke_ok" << std::endl;
    return 0;
}
