#pragma once

#include "hola/core/rational.h"
#include "hola/core/status.h"
#include "hola/core/timecode.h"
#include "hola/core/types.h"

#include <string_view>

namespace hola {
enum class ChannelLayout : i32;
}

namespace hola::audio {

enum class AudioChannelLayout : i32 {
    Unknown = 0,
    Mono = 1,
    Stereo = 2,
    LCR = 3,
    Quad = 4,
    Surround_5_1 = 6,
    Surround_7_1 = 8,
    Custom = 1000,
};

enum class AudioTimeRounding : i32 {
    Floor = 0,
    Nearest,
    Ceil,
};

struct AudioFormatDescriptor {
    i32 sample_rate = 48000;
    i32 channel_count = 2;
    SampleFormat sample_format = SampleFormat::F32P;
    AudioChannelLayout channel_layout = AudioChannelLayout::Stereo;

    bool is_valid() const;
    i32 bits_per_sample() const;
    i32 bytes_per_sample() const;
    bool is_planar() const;
};

struct AudioTimeContext {
    i32 sample_rate = 48000;
    Rational frame_rate{24, 1};
    i64 session_start_sample = 0;

    bool is_valid() const;
};

Result<void> validate_audio_format(const AudioFormatDescriptor& format);
Result<void> validate_audio_time_context(const AudioTimeContext& context);

i32 channel_count(AudioChannelLayout layout);
AudioChannelLayout infer_channel_layout(i32 channel_count);
bool has_known_channel_count(AudioChannelLayout layout);
std::string_view channel_layout_name(AudioChannelLayout layout);
std::string_view default_channel_label(AudioChannelLayout layout, i32 channel_index);

i32 bits_per_sample(SampleFormat format);
i32 bytes_per_sample(SampleFormat format);
bool is_planar(SampleFormat format);
bool is_floating_point(SampleFormat format);
bool is_integer_pcm(SampleFormat format);

Result<::hola::ChannelLayout> to_mixer_layout(AudioChannelLayout layout);
AudioChannelLayout from_mixer_layout(::hola::ChannelLayout layout);

Result<Rational> normalize_frame_rate(const Rational& frame_rate);
bool supports_drop_frame_timecode(const Rational& frame_rate);

f64 samples_to_seconds(i64 sample_count, i32 sample_rate);
Result<i64> seconds_to_samples(f64 seconds,
                               i32 sample_rate,
                               AudioTimeRounding rounding = AudioTimeRounding::Nearest);
Result<Rational> sample_position_to_time(i64 sample_position, const AudioTimeContext& context);
Result<i64> time_to_sample_position(const Rational& time,
                                    const AudioTimeContext& context,
                                    AudioTimeRounding rounding = AudioTimeRounding::Nearest);
Result<Rational> sample_position_to_frame(i64 sample_position, const AudioTimeContext& context);
Result<i64> frame_to_sample_position(const Rational& frame_position,
                                     const AudioTimeContext& context,
                                     AudioTimeRounding rounding = AudioTimeRounding::Nearest);
Result<i64> sample_position_to_frame_index(i64 sample_position,
                                           const AudioTimeContext& context,
                                           AudioTimeRounding rounding = AudioTimeRounding::Nearest);
Result<i64> frame_index_to_sample_position(i64 frame_index,
                                           const AudioTimeContext& context,
                                           AudioTimeRounding rounding = AudioTimeRounding::Nearest);
Result<Timecode> frame_index_to_timecode(i64 frame_index,
                                         const AudioTimeContext& context,
                                         bool drop_frame = false);
Result<i64> timecode_to_frame_index(const Timecode& timecode, const AudioTimeContext& context);
Result<Timecode> sample_position_to_timecode(i64 sample_position,
                                             const AudioTimeContext& context,
                                             bool drop_frame = false,
                                             AudioTimeRounding rounding = AudioTimeRounding::Floor);
Result<i64> timecode_to_sample_position(const Timecode& timecode,
                                        const AudioTimeContext& context,
                                        AudioTimeRounding rounding = AudioTimeRounding::Nearest);

} // namespace hola::audio
