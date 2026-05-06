#include "hola/audio/audio_format.h"

#include "hola/audio/audio_mixer.h"

#include <array>
#include <cmath>
#include <limits>
#include <numeric>

namespace hola::audio {
namespace {

constexpr std::string_view kDomain = "audio_format";

u64 abs_u64(i64 value) {
    return value < 0 ? static_cast<u64>(-(value + 1)) + 1u : static_cast<u64>(value);
}

Result<i64> checked_mul(i64 lhs, i64 rhs) {
    if (lhs == 0 || rhs == 0) {
        return i64{0};
    }
    if (lhs == -1 && rhs == std::numeric_limits<i64>::min()) {
        return Status(StatusCode::ResourceExhausted,
                      "Audio numeric multiplication overflow",
                      std::string(kDomain));
    }
    if (rhs == -1 && lhs == std::numeric_limits<i64>::min()) {
        return Status(StatusCode::ResourceExhausted,
                      "Audio numeric multiplication overflow",
                      std::string(kDomain));
    }
    const i64 max = std::numeric_limits<i64>::max();
    const i64 min = std::numeric_limits<i64>::min();
    if (lhs > 0) {
        if (rhs > 0) {
            if (lhs > max / rhs) {
                return Status(StatusCode::ResourceExhausted,
                              "Audio numeric multiplication overflow",
                              std::string(kDomain));
            }
        } else {
            if (rhs < min / lhs) {
                return Status(StatusCode::ResourceExhausted,
                              "Audio numeric multiplication overflow",
                              std::string(kDomain));
            }
        }
    } else {
        if (rhs > 0) {
            if (lhs < min / rhs) {
                return Status(StatusCode::ResourceExhausted,
                              "Audio numeric multiplication overflow",
                              std::string(kDomain));
            }
        } else {
            if (lhs != 0 && rhs < max / lhs) {
                return Status(StatusCode::ResourceExhausted,
                              "Audio numeric multiplication overflow",
                              std::string(kDomain));
            }
        }
    }
    return lhs * rhs;
}

Result<i64> checked_add(i64 lhs, i64 rhs) {
    const i64 max = std::numeric_limits<i64>::max();
    const i64 min = std::numeric_limits<i64>::min();
    if ((rhs > 0 && lhs > max - rhs) || (rhs < 0 && lhs < min - rhs)) {
        return Status(StatusCode::ResourceExhausted,
                      "Audio numeric addition overflow",
                      std::string(kDomain));
    }
    return lhs + rhs;
}

Result<i64> checked_sub(i64 lhs, i64 rhs) {
    if (rhs == std::numeric_limits<i64>::min()) {
        auto plus_one_res = checked_add(lhs, std::numeric_limits<i64>::max());
        if (!plus_one_res.ok()) {
            return plus_one_res.error();
        }
        return checked_add(plus_one_res.value(), 1);
    }
    return checked_add(lhs, -rhs);
}

void reduce_pair(i64& numerator_factor, i64& denominator_factor) {
    const i64 divisor =
        static_cast<i64>(std::gcd(abs_u64(numerator_factor), abs_u64(denominator_factor)));
    if (divisor > 1) {
        numerator_factor /= divisor;
        denominator_factor /= divisor;
    }
}

Result<i64> round_div(i64 numerator, i64 denominator, AudioTimeRounding rounding) {
    if (denominator <= 0) {
        return Status::invalid_argument("Audio division denominator must be positive",
                                        std::string(kDomain));
    }
    i64 quotient = numerator / denominator;
    const i64 remainder = numerator % denominator;
    if (remainder == 0) {
        return quotient;
    }
    switch (rounding) {
    case AudioTimeRounding::Floor:
        if (numerator < 0) {
            --quotient;
        }
        return quotient;
    case AudioTimeRounding::Ceil:
        if (numerator > 0) {
            ++quotient;
        }
        return quotient;
    case AudioTimeRounding::Nearest: {
        const u64 remainder_abs = abs_u64(remainder);
        const u64 threshold = (static_cast<u64>(denominator) + 1u) / 2u;
        if (remainder_abs >= threshold) {
            quotient += numerator >= 0 ? 1 : -1;
        }
        return quotient;
    }
    }
    return Status::invalid_argument("Unsupported audio rounding mode", std::string(kDomain));
}

Result<i64> multiply_ratio(i64 numerator_factor,
                           i64 multiplier,
                           i64 denominator,
                           AudioTimeRounding rounding) {
    if (denominator <= 0) {
        return Status::invalid_argument("Audio ratio denominator must be positive",
                                        std::string(kDomain));
    }
    reduce_pair(numerator_factor, denominator);
    reduce_pair(multiplier, denominator);
    auto product_res = checked_mul(numerator_factor, multiplier);
    if (!product_res.ok()) {
        return product_res.error();
    }
    return round_div(product_res.value(), denominator, rounding);
}

constexpr std::array<std::string_view, 1> kMonoLabels{"M"};
constexpr std::array<std::string_view, 2> kStereoLabels{"L", "R"};
constexpr std::array<std::string_view, 3> kLcrLabels{"L", "C", "R"};
constexpr std::array<std::string_view, 4> kQuadLabels{"L", "R", "Ls", "Rs"};
constexpr std::array<std::string_view, 6> kSurround51Labels{"L", "R", "C", "LFE", "Ls", "Rs"};
constexpr std::array<std::string_view, 8> kSurround71Labels{
    "L", "R", "C", "LFE", "Lss", "Rss", "Lrs", "Rrs"};

} // namespace

bool AudioFormatDescriptor::is_valid() const {
    return validate_audio_format(*this).ok();
}

i32 AudioFormatDescriptor::bits_per_sample() const {
    return audio::bits_per_sample(sample_format);
}

i32 AudioFormatDescriptor::bytes_per_sample() const {
    return audio::bytes_per_sample(sample_format);
}

bool AudioFormatDescriptor::is_planar() const {
    return audio::is_planar(sample_format);
}

bool AudioTimeContext::is_valid() const {
    return validate_audio_time_context(*this).ok();
}

Result<void> validate_audio_format(const AudioFormatDescriptor& format) {
    if (format.sample_rate <= 0) {
        return Status::invalid_argument("Audio sample rate must be positive", std::string(kDomain));
    }
    if (format.channel_count <= 0) {
        return Status::invalid_argument("Audio channel count must be positive",
                                        std::string(kDomain));
    }
    if (format.sample_format == SampleFormat::None) {
        return Status::invalid_argument("Audio sample format must be specified",
                                        std::string(kDomain));
    }
    if (bits_per_sample(format.sample_format) <= 0 || bytes_per_sample(format.sample_format) <= 0) {
        return Status::invalid_argument("Audio sample format is unsupported", std::string(kDomain));
    }
    if (format.channel_layout == AudioChannelLayout::Unknown) {
        return Status::invalid_argument("Audio channel layout must be specified",
                                        std::string(kDomain));
    }
    if (has_known_channel_count(format.channel_layout) &&
        audio::channel_count(format.channel_layout) != format.channel_count) {
        return Status::invalid_argument("Audio channel layout does not match the channel count",
                                        std::string(kDomain));
    }
    return {};
}

Result<void> validate_audio_time_context(const AudioTimeContext& context) {
    if (context.sample_rate <= 0) {
        return Status::invalid_argument("Audio time context sample rate must be positive",
                                        std::string(kDomain));
    }
    auto normalized_res = normalize_frame_rate(context.frame_rate);
    if (!normalized_res.ok()) {
        return normalized_res.error();
    }
    return {};
}

i32 channel_count(AudioChannelLayout layout) {
    switch (layout) {
    case AudioChannelLayout::Mono: return 1;
    case AudioChannelLayout::Stereo: return 2;
    case AudioChannelLayout::LCR: return 3;
    case AudioChannelLayout::Quad: return 4;
    case AudioChannelLayout::Surround_5_1: return 6;
    case AudioChannelLayout::Surround_7_1: return 8;
    case AudioChannelLayout::Unknown:
    case AudioChannelLayout::Custom: return 0;
    }
    return 0;
}

AudioChannelLayout infer_channel_layout(i32 channel_count_value) {
    switch (channel_count_value) {
    case 1: return AudioChannelLayout::Mono;
    case 2: return AudioChannelLayout::Stereo;
    case 3: return AudioChannelLayout::LCR;
    case 4: return AudioChannelLayout::Quad;
    case 6: return AudioChannelLayout::Surround_5_1;
    case 8: return AudioChannelLayout::Surround_7_1;
    default:
        return channel_count_value > 0 ? AudioChannelLayout::Custom : AudioChannelLayout::Unknown;
    }
}

bool has_known_channel_count(AudioChannelLayout layout) {
    return layout != AudioChannelLayout::Unknown && layout != AudioChannelLayout::Custom;
}

std::string_view channel_layout_name(AudioChannelLayout layout) {
    switch (layout) {
    case AudioChannelLayout::Unknown: return "unknown";
    case AudioChannelLayout::Mono: return "mono";
    case AudioChannelLayout::Stereo: return "stereo";
    case AudioChannelLayout::LCR: return "lcr";
    case AudioChannelLayout::Quad: return "quad";
    case AudioChannelLayout::Surround_5_1: return "5.1";
    case AudioChannelLayout::Surround_7_1: return "7.1";
    case AudioChannelLayout::Custom: return "custom";
    }
    return "unknown";
}

std::string_view default_channel_label(AudioChannelLayout layout, i32 channel_index) {
    if (channel_index < 0) {
        return {};
    }
    switch (layout) {
    case AudioChannelLayout::Mono:
        return channel_index < static_cast<i32>(kMonoLabels.size()) ? kMonoLabels[channel_index] : "";
    case AudioChannelLayout::Stereo:
        return channel_index < static_cast<i32>(kStereoLabels.size()) ? kStereoLabels[channel_index]
                                                                      : "";
    case AudioChannelLayout::LCR:
        return channel_index < static_cast<i32>(kLcrLabels.size()) ? kLcrLabels[channel_index] : "";
    case AudioChannelLayout::Quad:
        return channel_index < static_cast<i32>(kQuadLabels.size()) ? kQuadLabels[channel_index]
                                                                    : "";
    case AudioChannelLayout::Surround_5_1:
        return channel_index < static_cast<i32>(kSurround51Labels.size())
                   ? kSurround51Labels[channel_index]
                   : "";
    case AudioChannelLayout::Surround_7_1:
        return channel_index < static_cast<i32>(kSurround71Labels.size())
                   ? kSurround71Labels[channel_index]
                   : "";
    case AudioChannelLayout::Unknown:
    case AudioChannelLayout::Custom:
        return {};
    }
    return {};
}

i32 bits_per_sample(SampleFormat format) {
    switch (format) {
    case SampleFormat::U8:
    case SampleFormat::U8P: return 8;
    case SampleFormat::S16:
    case SampleFormat::S16P: return 16;
    case SampleFormat::S32:
    case SampleFormat::S32P:
    case SampleFormat::F32:
    case SampleFormat::F32P: return 32;
    case SampleFormat::F64:
    case SampleFormat::F64P: return 64;
    case SampleFormat::None:
    case SampleFormat::Count: return 0;
    }
    return 0;
}

i32 bytes_per_sample(SampleFormat format) {
    const i32 bits = bits_per_sample(format);
    return bits > 0 ? bits / 8 : 0;
}

bool is_planar(SampleFormat format) {
    switch (format) {
    case SampleFormat::U8P:
    case SampleFormat::S16P:
    case SampleFormat::S32P:
    case SampleFormat::F32P:
    case SampleFormat::F64P:
        return true;
    default:
        return false;
    }
}

bool is_floating_point(SampleFormat format) {
    switch (format) {
    case SampleFormat::F32:
    case SampleFormat::F64:
    case SampleFormat::F32P:
    case SampleFormat::F64P:
        return true;
    default:
        return false;
    }
}

bool is_integer_pcm(SampleFormat format) {
    switch (format) {
    case SampleFormat::U8:
    case SampleFormat::S16:
    case SampleFormat::S32:
    case SampleFormat::U8P:
    case SampleFormat::S16P:
    case SampleFormat::S32P:
        return true;
    default:
        return false;
    }
}

Result<::hola::ChannelLayout> to_mixer_layout(AudioChannelLayout layout) {
    switch (layout) {
    case AudioChannelLayout::Mono: return ::hola::ChannelLayout::Mono;
    case AudioChannelLayout::Stereo: return ::hola::ChannelLayout::Stereo;
    case AudioChannelLayout::Surround_5_1: return ::hola::ChannelLayout::Surround_5_1;
    case AudioChannelLayout::Surround_7_1: return ::hola::ChannelLayout::Surround_7_1;
    case AudioChannelLayout::Unknown:
    case AudioChannelLayout::LCR:
    case AudioChannelLayout::Quad:
    case AudioChannelLayout::Custom:
        return Status::invalid_argument("Audio channel layout is not supported by the mixer layout",
                                        std::string(kDomain));
    }
    return Status::invalid_argument("Audio channel layout is not supported by the mixer layout",
                                    std::string(kDomain));
}

AudioChannelLayout from_mixer_layout(::hola::ChannelLayout layout) {
    switch (layout) {
    case ::hola::ChannelLayout::Mono: return AudioChannelLayout::Mono;
    case ::hola::ChannelLayout::Stereo: return AudioChannelLayout::Stereo;
    case ::hola::ChannelLayout::Surround_5_1: return AudioChannelLayout::Surround_5_1;
    case ::hola::ChannelLayout::Surround_7_1: return AudioChannelLayout::Surround_7_1;
    }
    return AudioChannelLayout::Custom;
}

Result<Rational> normalize_frame_rate(const Rational& frame_rate) {
    if (frame_rate.is_null() || frame_rate.num() == 0) {
        return Status::invalid_argument("Audio frame rate must be non-zero", std::string(kDomain));
    }
    const f64 value = frame_rate.to_double();
    if (!std::isfinite(value) || value <= 0.0) {
        return Status::invalid_argument("Audio frame rate must be positive", std::string(kDomain));
    }
    if (value < 1.0) {
        return Rational(frame_rate.den(), frame_rate.num());
    }
    return frame_rate;
}

bool supports_drop_frame_timecode(const Rational& frame_rate) {
    auto normalized_res = normalize_frame_rate(frame_rate);
    if (!normalized_res.ok()) {
        return false;
    }
    const Rational normalized = normalized_res.value();
    return normalized == Rational(30000, 1001) || normalized == Rational(60000, 1001);
}

f64 samples_to_seconds(i64 sample_count, i32 sample_rate) {
    if (sample_rate <= 0) {
        return 0.0;
    }
    return static_cast<f64>(sample_count) / static_cast<f64>(sample_rate);
}

Result<i64> seconds_to_samples(f64 seconds, i32 sample_rate, AudioTimeRounding rounding) {
    if (sample_rate <= 0) {
        return Status::invalid_argument("Audio sample rate must be positive", std::string(kDomain));
    }
    if (!std::isfinite(seconds)) {
        return Status::invalid_argument("Audio seconds value must be finite", std::string(kDomain));
    }
    const f64 scaled = seconds * static_cast<f64>(sample_rate);
    if (!std::isfinite(scaled) ||
        scaled < static_cast<f64>(std::numeric_limits<i64>::min()) ||
        scaled > static_cast<f64>(std::numeric_limits<i64>::max())) {
        return Status(StatusCode::ResourceExhausted,
                      "Audio seconds-to-samples conversion overflow",
                      std::string(kDomain));
    }
    switch (rounding) {
    case AudioTimeRounding::Floor: return static_cast<i64>(std::floor(scaled));
    case AudioTimeRounding::Nearest: return static_cast<i64>(std::llround(scaled));
    case AudioTimeRounding::Ceil: return static_cast<i64>(std::ceil(scaled));
    }
    return Status::invalid_argument("Unsupported audio rounding mode", std::string(kDomain));
}

Result<Rational> sample_position_to_time(i64 sample_position, const AudioTimeContext& context) {
    HOLA_TRY(validate_audio_time_context(context));
    auto offset_res = checked_sub(sample_position, context.session_start_sample);
    if (!offset_res.ok()) {
        return offset_res.error();
    }
    return Rational(offset_res.value(), context.sample_rate);
}

Result<i64> time_to_sample_position(const Rational& time,
                                    const AudioTimeContext& context,
                                    AudioTimeRounding rounding) {
    HOLA_TRY(validate_audio_time_context(context));
    if (time.is_null()) {
        return Status::invalid_argument("Audio time value must be valid", std::string(kDomain));
    }
    auto offset_res = multiply_ratio(time.num(), context.sample_rate, time.den(), rounding);
    if (!offset_res.ok()) {
        return offset_res.error();
    }
    return checked_add(context.session_start_sample, offset_res.value());
}

Result<Rational> sample_position_to_frame(i64 sample_position, const AudioTimeContext& context) {
    HOLA_TRY(validate_audio_time_context(context));
    auto fps_res = normalize_frame_rate(context.frame_rate);
    if (!fps_res.ok()) {
        return fps_res.error();
    }
    auto offset_res = checked_sub(sample_position, context.session_start_sample);
    if (!offset_res.ok()) {
        return offset_res.error();
    }

    i64 sample_numerator = offset_res.value();
    i64 sample_denominator = context.sample_rate;
    i64 fps_numerator = fps_res.value().num();
    i64 fps_denominator = fps_res.value().den();
    reduce_pair(sample_numerator, fps_denominator);
    reduce_pair(fps_numerator, sample_denominator);

    auto numerator_res = checked_mul(sample_numerator, fps_numerator);
    if (!numerator_res.ok()) {
        return numerator_res.error();
    }
    auto denominator_res = checked_mul(sample_denominator, fps_denominator);
    if (!denominator_res.ok()) {
        return denominator_res.error();
    }
    return Rational(numerator_res.value(), denominator_res.value());
}

Result<i64> frame_to_sample_position(const Rational& frame_position,
                                     const AudioTimeContext& context,
                                     AudioTimeRounding rounding) {
    HOLA_TRY(validate_audio_time_context(context));
    if (frame_position.is_null()) {
        return Status::invalid_argument("Audio frame position must be valid", std::string(kDomain));
    }
    auto fps_res = normalize_frame_rate(context.frame_rate);
    if (!fps_res.ok()) {
        return fps_res.error();
    }

    i64 frame_numerator = frame_position.num();
    i64 frame_denominator = frame_position.den();
    i64 sample_rate_factor = context.sample_rate;
    i64 fps_numerator = fps_res.value().num();
    i64 fps_denominator = fps_res.value().den();

    reduce_pair(frame_numerator, frame_denominator);
    reduce_pair(frame_numerator, fps_numerator);
    reduce_pair(sample_rate_factor, frame_denominator);
    reduce_pair(sample_rate_factor, fps_numerator);
    reduce_pair(fps_denominator, frame_denominator);
    reduce_pair(fps_denominator, fps_numerator);

    auto numerator_res = checked_mul(frame_numerator, sample_rate_factor);
    if (!numerator_res.ok()) {
        return numerator_res.error();
    }
    auto numerator2_res = checked_mul(numerator_res.value(), fps_denominator);
    if (!numerator2_res.ok()) {
        return numerator2_res.error();
    }
    auto denominator_res = checked_mul(frame_denominator, fps_numerator);
    if (!denominator_res.ok()) {
        return denominator_res.error();
    }

    auto offset_res = round_div(numerator2_res.value(), denominator_res.value(), rounding);
    if (!offset_res.ok()) {
        return offset_res.error();
    }
    return checked_add(context.session_start_sample, offset_res.value());
}

Result<i64> sample_position_to_frame_index(i64 sample_position,
                                           const AudioTimeContext& context,
                                           AudioTimeRounding rounding) {
    auto frame_res = sample_position_to_frame(sample_position, context);
    if (!frame_res.ok()) {
        return frame_res.error();
    }
    return round_div(frame_res.value().num(), frame_res.value().den(), rounding);
}

Result<i64> frame_index_to_sample_position(i64 frame_index,
                                           const AudioTimeContext& context,
                                           AudioTimeRounding rounding) {
    return frame_to_sample_position(Rational(frame_index, 1), context, rounding);
}

Result<Timecode> frame_index_to_timecode(i64 frame_index,
                                         const AudioTimeContext& context,
                                         bool drop_frame) {
    HOLA_TRY(validate_audio_time_context(context));
    if (drop_frame && !supports_drop_frame_timecode(context.frame_rate)) {
        return Status::invalid_argument(
            "Audio drop-frame timecode requires a 30000/1001 or 60000/1001 frame rate",
            std::string(kDomain));
    }
    if (frame_index < 0) {
        return Status::invalid_argument("Audio frame index must not be negative for timecode conversion",
                                        std::string(kDomain));
    }
    auto fps_res = normalize_frame_rate(context.frame_rate);
    if (!fps_res.ok()) {
        return fps_res.error();
    }
    return Timecode::from_frame_number(frame_index, fps_res.value(), drop_frame);
}

Result<i64> timecode_to_frame_index(const Timecode& timecode, const AudioTimeContext& context) {
    HOLA_TRY(validate_audio_time_context(context));
    if (timecode.is_drop_frame() && !supports_drop_frame_timecode(context.frame_rate)) {
        return Status::invalid_argument(
            "Audio drop-frame timecode requires a 30000/1001 or 60000/1001 frame rate",
            std::string(kDomain));
    }
    auto fps_res = normalize_frame_rate(context.frame_rate);
    if (!fps_res.ok()) {
        return fps_res.error();
    }
    return timecode.to_frame_number(fps_res.value());
}

Result<Timecode> sample_position_to_timecode(i64 sample_position,
                                             const AudioTimeContext& context,
                                             bool drop_frame,
                                             AudioTimeRounding rounding) {
    auto frame_index_res = sample_position_to_frame_index(sample_position, context, rounding);
    if (!frame_index_res.ok()) {
        return frame_index_res.error();
    }
    if (frame_index_res.value() < 0) {
        return Status::failed_precondition(
            "Audio sample position resolves to a negative frame index and cannot be represented as timecode",
            std::string(kDomain));
    }
    return frame_index_to_timecode(frame_index_res.value(), context, drop_frame);
}

Result<i64> timecode_to_sample_position(const Timecode& timecode,
                                        const AudioTimeContext& context,
                                        AudioTimeRounding rounding) {
    auto frame_index_res = timecode_to_frame_index(timecode, context);
    if (!frame_index_res.ok()) {
        return frame_index_res.error();
    }
    return frame_index_to_sample_position(frame_index_res.value(), context, rounding);
}

} // namespace hola::audio
