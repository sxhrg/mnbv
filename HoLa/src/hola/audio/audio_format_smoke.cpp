#include "hola/audio/audio_format.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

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

void assert_audio_format_time_semantics() {
    AudioFormatDescriptor format;
    format.sample_rate = 48000;
    format.channel_count = 6;
    format.sample_format = SampleFormat::S16P;
    format.channel_layout = AudioChannelLayout::Surround_5_1;

    require_ok(validate_audio_format(format), "audio format validation failed");
    require(format.is_valid(), "audio format should be valid");
    require(format.bits_per_sample() == 16, "unexpected bits per sample");
    require(format.bytes_per_sample() == 2, "unexpected bytes per sample");
    require(format.is_planar(), "audio format should report planar storage");
    require(channel_count(AudioChannelLayout::Surround_5_1) == 6, "5.1 channel count mismatch");
    require(infer_channel_layout(6) == AudioChannelLayout::Surround_5_1,
            "channel layout inference mismatch");
    require(channel_layout_name(AudioChannelLayout::Stereo) == std::string_view("stereo"),
            "channel layout name mismatch");
    require(default_channel_label(AudioChannelLayout::Surround_5_1, 3) == std::string_view("LFE"),
            "channel label mismatch");

    const Rational normalized_24 =
        require_ok(normalize_frame_rate(Rational::fps_24()), "24fps normalization failed");
    require(normalized_24 == Rational(24, 1), "24fps should normalize to frames-per-second");
    const Rational normalized_2997 =
        require_ok(normalize_frame_rate(Rational::fps_30()), "29.97fps normalization failed");
    require(normalized_2997 == Rational(30000, 1001), "29.97fps normalization mismatch");
    require(supports_drop_frame_timecode(normalized_2997),
            "29.97fps should support drop-frame timecode");
    require(!supports_drop_frame_timecode(Rational(24, 1)),
            "24fps should not support drop-frame timecode");

    AudioTimeContext context;
    context.sample_rate = 48000;
    context.frame_rate = Rational(24, 1);
    context.session_start_sample = 96000;

    require_ok(validate_audio_time_context(context), "audio time context validation failed");
    require_near(samples_to_seconds(24000, context.sample_rate),
                 0.5,
                 1e-12,
                 "samples-to-seconds mismatch");
    const i64 quarter_second_samples =
        require_ok(seconds_to_samples(0.25, context.sample_rate), "seconds-to-samples failed");
    require(quarter_second_samples == 12000, "quarter-second sample count mismatch");

    const i64 sample_position = context.session_start_sample + quarter_second_samples;
    const Rational time =
        require_ok(sample_position_to_time(sample_position, context), "sample-to-time failed");
    require(time == Rational(1, 4), "sample-to-time rational mismatch");
    const Rational frame =
        require_ok(sample_position_to_frame(sample_position, context), "sample-to-frame failed");
    require(frame == Rational(6, 1), "sample-to-frame rational mismatch");
    require(require_ok(time_to_sample_position(Rational(1, 4), context), "time-to-sample failed") ==
                sample_position,
            "time-to-sample roundtrip mismatch");
    require(require_ok(frame_to_sample_position(Rational(6, 1), context), "frame-to-sample failed") ==
                sample_position,
            "frame-to-sample roundtrip mismatch");
    require(require_ok(sample_position_to_frame_index(sample_position, context),
                       "sample-to-frame-index failed") == 6,
            "sample-to-frame-index mismatch");

    const Timecode timecode =
        require_ok(sample_position_to_timecode(sample_position, context),
                   "sample-to-timecode failed");
    require(timecode.to_string() == "00:00:00:06", "non-drop timecode mismatch");
    require(require_ok(timecode_to_frame_index(timecode, context), "timecode-to-frame failed") == 6,
            "timecode-to-frame index mismatch");
    require(require_ok(timecode_to_sample_position(timecode, context),
                       "timecode-to-sample failed") == sample_position,
            "timecode-to-sample roundtrip mismatch");

    const i64 half_frame_position = context.session_start_sample + 13000;
    const Timecode floor_timecode =
        require_ok(sample_position_to_timecode(half_frame_position,
                                               context,
                                               false,
                                               AudioTimeRounding::Floor),
                   "floor timecode conversion failed");
    const Timecode ceil_timecode =
        require_ok(sample_position_to_timecode(half_frame_position,
                                               context,
                                               false,
                                               AudioTimeRounding::Ceil),
                   "ceil timecode conversion failed");
    require(floor_timecode.to_string() == "00:00:00:06", "floor timecode rounding mismatch");
    require(ceil_timecode.to_string() == "00:00:00:07", "ceil timecode rounding mismatch");

    auto negative_timecode_res = sample_position_to_timecode(context.session_start_sample - 1, context);
    require(!negative_timecode_res.ok(), "negative timeline offset should not produce timecode");
    require(negative_timecode_res.error().code() == StatusCode::FailedPrecondition,
            "negative timecode failure code mismatch");

    AudioTimeContext drop_frame_context;
    drop_frame_context.sample_rate = 48000;
    drop_frame_context.frame_rate = Rational(30000, 1001);
    drop_frame_context.session_start_sample = 0;

    const Timecode drop_frame_timecode =
        require_ok(frame_index_to_timecode(17982, drop_frame_context, true),
                   "drop-frame frame-to-timecode failed");
    require(drop_frame_timecode.to_string() == "00:10:00;00",
            "drop-frame 10-minute boundary mismatch");
    require(require_ok(timecode_to_frame_index(drop_frame_timecode, drop_frame_context),
                       "drop-frame timecode-to-frame failed") == 17982,
            "drop-frame frame roundtrip mismatch");

    const i64 drop_frame_sample =
        require_ok(frame_index_to_sample_position(17982,
                                                  drop_frame_context,
                                                  AudioTimeRounding::Nearest),
                   "drop-frame frame-to-sample failed");
    const Timecode drop_frame_sample_timecode =
        require_ok(sample_position_to_timecode(drop_frame_sample,
                                               drop_frame_context,
                                               true,
                                               AudioTimeRounding::Nearest),
                   "drop-frame sample-to-timecode failed");
    require(drop_frame_sample_timecode.to_string() == "00:10:00;00",
            "drop-frame sample timecode mismatch");
    require(require_ok(timecode_to_sample_position(drop_frame_timecode,
                                                   drop_frame_context,
                                                   AudioTimeRounding::Nearest),
                       "drop-frame timecode-to-sample failed") == drop_frame_sample,
            "drop-frame sample roundtrip mismatch");

    auto invalid_drop_frame_res = frame_index_to_timecode(0, context, true);
    require(!invalid_drop_frame_res.ok(), "24fps drop-frame conversion should fail");
    require(invalid_drop_frame_res.error().code() == StatusCode::InvalidArgument,
            "24fps drop-frame conversion failure code mismatch");
}

} // namespace

int main() {
    try {
        assert_audio_format_time_semantics();
        std::cout << "audio_format_smoke_ok" << std::endl;
        return 0;
    } catch (const std::exception& exception) {
        fail(std::string("unexpected exception: ") + exception.what());
    }
}
