#include "hola/audio/audio_transport.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::audio;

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

void require_ok(const Result<void>& result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void require_near(f64 actual, f64 expected, f64 epsilon, const std::string& message) {
    if (std::fabs(actual - expected) > epsilon) {
        fail(message);
    }
}

AudioTimeContext default_time_context() {
    AudioTimeContext context;
    context.sample_rate = 48000;
    context.frame_rate = Rational(24, 1);
    context.session_start_sample = 0;
    return context;
}

void assert_transport_seek_and_latency() {
    AudioTransportClock clock(default_time_context());

    require_ok(clock.set_latency_compensation({512, 128, 64}),
               "latency compensation configuration failed");
    require_ok(clock.seek_to_timecode(Timecode(0, 0, 10, 0, false)),
               "timecode seek failed");

    const AudioTransportSnapshot snapshot =
        require_ok(clock.snapshot(), "transport snapshot failed after timecode seek");

    require(snapshot.transport_sample == 480000, "transport sample mismatch after timecode seek");
    require(snapshot.frame_index == 240, "frame index mismatch after timecode seek");
    require(snapshot.timecode.to_string() == "00:00:10:00",
            "timecode string mismatch after seek");
    require(snapshot.audible_sample == 480000 - (512 + 64),
            "audible sample latency compensation mismatch");
    require(snapshot.capture_sample == 480000 + (128 + 64),
            "capture sample latency compensation mismatch");
}

void assert_transport_loop_and_punch() {
    AudioTransportClock clock(default_time_context());

    require_ok(clock.set_loop_range(48000, 96000), "loop range setup failed");
    require_ok(clock.seek_to_sample(90000), "seek before loop wrap failed");
    require_ok(clock.play(), "transport play failed");

    const AudioTransportSnapshot wrapped =
        require_ok(clock.advance(12000), "transport advance with loop failed");
    require(wrapped.wrapped, "loop wrap should be reported");
    require(wrapped.wrap_count == 1, "loop wrap count mismatch");
    require(wrapped.transport_sample == 54000, "looped transport sample mismatch");

    require_ok(clock.set_punch_range(60000, 72000), "punch range setup failed");
    require_ok(clock.seek_to_sample(71950), "seek into punch range failed");
    const AudioTransportSnapshot record_start =
        require_ok(clock.record(), "transport record failed");
    require(record_start.record_input_active, "record input should be active inside punch range");

    const AudioTransportSnapshot record_end =
        require_ok(clock.advance(100), "transport advance across punch-out failed");
    require(!record_end.record_input_active, "record input should disable after punch-out");
}

void assert_transport_drop_frame_support() {
    AudioTimeContext context;
    context.sample_rate = 48000;
    context.frame_rate = Rational(30000, 1001);
    context.session_start_sample = 0;

    AudioTransportClock clock(context);
    require_ok(clock.set_drop_frame(true), "drop-frame enable failed");
    require_ok(clock.seek_to_timecode(Timecode(0, 1, 0, 2, true)),
               "drop-frame timecode seek failed");

    const AudioTransportSnapshot snapshot =
        require_ok(clock.snapshot(), "drop-frame snapshot failed");
    require(snapshot.drop_frame, "snapshot should preserve drop-frame mode");
    const std::string actual = snapshot.timecode.to_string();
    require(actual == "00:01:00;02",
            "drop-frame timecode string mismatch: " + actual);
}

void assert_sync_calibration() {
    AudioSyncCalibrator calibrator(48000, 8);

    require_ok(calibrator.observe(0, 100), "first sync observation failed");
    require_ok(calibrator.observe(48000, 48120), "second sync observation failed");
    require_ok(calibrator.observe(96000, 96140), "third sync observation failed");
    require_ok(calibrator.observe(144000, 144160), "fourth sync observation failed");

    const AudioSyncCorrection correction =
        require_ok(calibrator.correction_for(192000), "sync correction query failed");
    require(correction.stable, "sync correction should be stable for linear observations");
    require(correction.predicted_reference_sample == 192180,
            "predicted reference sample mismatch");
    require(correction.suggested_nudge_samples == 180,
            "suggested sync nudge mismatch");
    require_near(correction.drift_ppm, 416.6666667, 0.05, "sync drift ppm mismatch");
    require_near(correction.suggested_playback_rate, 1.0004166667, 1e-7,
                 "suggested playback rate mismatch");
}

} // namespace

int main() {
    try {
        assert_transport_seek_and_latency();
        assert_transport_loop_and_punch();
        assert_transport_drop_frame_support();
        assert_sync_calibration();
        std::cout << "audio_transport_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
