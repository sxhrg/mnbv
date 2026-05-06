#include "hola/timeline/timebase.h"

#include <cmath>
#include <limits>
#include <numeric>

namespace hola::timeline {
namespace {

constexpr const char* kDomain = "timeline.timebase";

u64 abs_u64(i64 value) {
    return value < 0 ? static_cast<u64>(-(value + 1)) + 1u : static_cast<u64>(value);
}

Result<i64> checked_mul(i64 lhs, i64 rhs) {
    if (lhs == 0 || rhs == 0) {
        return i64{0};
    }
    if (lhs == -1 && rhs == std::numeric_limits<i64>::min()) {
        return Status(StatusCode::ResourceExhausted,
                      "Timeline numeric multiplication overflow",
                      kDomain);
    }
    if (rhs == -1 && lhs == std::numeric_limits<i64>::min()) {
        return Status(StatusCode::ResourceExhausted,
                      "Timeline numeric multiplication overflow",
                      kDomain);
    }

    const i64 max = std::numeric_limits<i64>::max();
    const i64 min = std::numeric_limits<i64>::min();
    if (lhs > 0) {
        if (rhs > 0) {
            if (lhs > max / rhs) {
                return Status(StatusCode::ResourceExhausted,
                              "Timeline numeric multiplication overflow",
                              kDomain);
            }
        } else if (rhs < min / lhs) {
            return Status(StatusCode::ResourceExhausted,
                          "Timeline numeric multiplication overflow",
                          kDomain);
        }
    } else if (rhs > 0) {
        if (lhs < min / rhs) {
            return Status(StatusCode::ResourceExhausted,
                          "Timeline numeric multiplication overflow",
                          kDomain);
        }
    } else if (lhs != 0 && rhs < max / lhs) {
        return Status(StatusCode::ResourceExhausted,
                      "Timeline numeric multiplication overflow",
                      kDomain);
    }

    return lhs * rhs;
}

Result<i64> checked_add(i64 lhs, i64 rhs) {
    const i64 max = std::numeric_limits<i64>::max();
    const i64 min = std::numeric_limits<i64>::min();
    if ((rhs > 0 && lhs > max - rhs) || (rhs < 0 && lhs < min - rhs)) {
        return Status(StatusCode::ResourceExhausted,
                      "Timeline numeric addition overflow",
                      kDomain);
    }
    return lhs + rhs;
}

Result<i64> checked_sub(i64 lhs, i64 rhs) {
    if (rhs == std::numeric_limits<i64>::min()) {
        auto plus_max = checked_add(lhs, std::numeric_limits<i64>::max());
        if (!plus_max.ok()) {
            return plus_max.error();
        }
        return checked_add(plus_max.value(), 1);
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

Result<i64> round_div(i64 numerator, i64 denominator, TimeRounding rounding) {
    if (denominator <= 0) {
        return Status::invalid_argument("Timeline division denominator must be positive",
                                        kDomain);
    }

    i64 quotient = numerator / denominator;
    const i64 remainder = numerator % denominator;
    if (remainder == 0) {
        return quotient;
    }

    switch (rounding) {
    case TimeRounding::Floor:
        if (numerator < 0) {
            --quotient;
        }
        return quotient;
    case TimeRounding::Ceil:
        if (numerator > 0) {
            ++quotient;
        }
        return quotient;
    case TimeRounding::Nearest: {
        const u64 remainder_abs = abs_u64(remainder);
        const u64 threshold = (static_cast<u64>(denominator) + 1u) / 2u;
        if (remainder_abs >= threshold) {
            quotient += numerator >= 0 ? 1 : -1;
        }
        return quotient;
    }
    }

    return Status::invalid_argument("Unsupported timeline rounding mode", kDomain);
}

Result<i64> multiply_ratio(i64 numerator_factor,
                           i64 multiplier,
                           i64 denominator,
                           TimeRounding rounding) {
    if (denominator <= 0) {
        return Status::invalid_argument("Timeline ratio denominator must be positive",
                                        kDomain);
    }

    reduce_pair(numerator_factor, denominator);
    reduce_pair(multiplier, denominator);

    auto product = checked_mul(numerator_factor, multiplier);
    if (!product.ok()) {
        return product.error();
    }
    return round_div(product.value(), denominator, rounding);
}

Result<Rational> normalized_frame_rate_or_error(const Rational& frame_rate) {
    auto normalized = normalize_frame_rate(frame_rate);
    if (!normalized.ok()) {
        return normalized.error();
    }
    return normalized.value();
}

} // namespace

bool SequenceTimeContext::is_valid() const {
    return validate_time_context(*this).ok();
}

Rational SequenceTimeContext::frame_duration() const {
    auto normalized = normalize_frame_rate(frame_rate);
    if (!normalized.ok()) {
        return Rational(1, 24);
    }
    return Rational(normalized.value().den(), normalized.value().num());
}

Rational SequenceTimeContext::sample_duration() const {
    return sample_rate > 0 ? Rational(1, sample_rate) : Rational();
}

Result<void> validate_time_context(const SequenceTimeContext& context) {
    auto normalized = normalize_frame_rate(context.frame_rate);
    if (!normalized.ok()) {
        return normalized.error();
    }
    if (context.sample_rate <= 0) {
        return Status::invalid_argument("Timeline sample rate must be positive", kDomain);
    }
    if (context.drop_frame_timecode &&
        !supports_drop_frame_timecode(normalized.value())) {
        return Status::invalid_argument(
            "Drop-frame timecode requires a 30000/1001 or 60000/1001 frame rate",
            kDomain);
    }
    return {};
}

Result<Rational> normalize_frame_rate(const Rational& frame_rate) {
    if (frame_rate.is_null() || frame_rate.num() == 0) {
        return Status::invalid_argument("Timeline frame rate must be non-zero", kDomain);
    }
    const f64 value = frame_rate.to_double();
    if (!std::isfinite(value) || value <= 0.0) {
        return Status::invalid_argument("Timeline frame rate must be positive", kDomain);
    }
    if (value < 1.0) {
        return Rational(frame_rate.den(), frame_rate.num());
    }
    return frame_rate;
}

bool supports_drop_frame_timecode(const Rational& frame_rate) {
    auto normalized = normalize_frame_rate(frame_rate);
    if (!normalized.ok()) {
        return false;
    }
    return normalized.value() == Rational(30000, 1001) ||
           normalized.value() == Rational(60000, 1001);
}

Result<Rational> frame_index_to_time(i64 frame_index, const SequenceTimeContext& context) {
    HOLA_TRY(validate_time_context(context));
    auto fps = normalized_frame_rate_or_error(context.frame_rate);
    if (!fps.ok()) {
        return fps.error();
    }
    auto numerator = checked_mul(frame_index, fps.value().den());
    if (!numerator.ok()) {
        return numerator.error();
    }
    return Rational(numerator.value(), fps.value().num());
}

Result<i64> time_to_frame_index(const Rational& time,
                                const SequenceTimeContext& context,
                                TimeRounding rounding) {
    HOLA_TRY(validate_time_context(context));
    if (time.is_null()) {
        return Status::invalid_argument("Timeline time value must be valid", kDomain);
    }

    auto fps = normalized_frame_rate_or_error(context.frame_rate);
    if (!fps.ok()) {
        return fps.error();
    }

    i64 time_num = time.num();
    i64 time_den = time.den();
    i64 fps_num = fps.value().num();
    i64 fps_den = fps.value().den();

    reduce_pair(time_num, fps_den);
    reduce_pair(fps_num, time_den);

    auto numerator = checked_mul(time_num, fps_num);
    if (!numerator.ok()) {
        return numerator.error();
    }
    auto denominator = checked_mul(time_den, fps_den);
    if (!denominator.ok()) {
        return denominator.error();
    }
    return round_div(numerator.value(), denominator.value(), rounding);
}

Result<Rational> sample_index_to_time(i64 sample_index, const SequenceTimeContext& context) {
    HOLA_TRY(validate_time_context(context));
    return Rational(sample_index, context.sample_rate);
}

Result<i64> time_to_sample_index(const Rational& time,
                                 const SequenceTimeContext& context,
                                 TimeRounding rounding) {
    HOLA_TRY(validate_time_context(context));
    if (time.is_null()) {
        return Status::invalid_argument("Timeline time value must be valid", kDomain);
    }
    return multiply_ratio(time.num(), context.sample_rate, time.den(), rounding);
}

Result<Rational> sample_index_to_frame(i64 sample_index, const SequenceTimeContext& context) {
    HOLA_TRY(validate_time_context(context));

    auto fps = normalized_frame_rate_or_error(context.frame_rate);
    if (!fps.ok()) {
        return fps.error();
    }

    i64 sample_num = sample_index;
    i64 sample_den = context.sample_rate;
    i64 fps_num = fps.value().num();
    i64 fps_den = fps.value().den();

    reduce_pair(sample_num, fps_den);
    reduce_pair(fps_num, sample_den);

    auto numerator = checked_mul(sample_num, fps_num);
    if (!numerator.ok()) {
        return numerator.error();
    }
    auto denominator = checked_mul(sample_den, fps_den);
    if (!denominator.ok()) {
        return denominator.error();
    }
    return Rational(numerator.value(), denominator.value());
}

Result<i64> frame_index_to_sample_index(i64 frame_index,
                                        const SequenceTimeContext& context,
                                        TimeRounding rounding) {
    HOLA_TRY(validate_time_context(context));

    auto fps = normalized_frame_rate_or_error(context.frame_rate);
    if (!fps.ok()) {
        return fps.error();
    }

    i64 frame_factor = frame_index;
    i64 sample_factor = context.sample_rate;
    i64 fps_num = fps.value().num();
    i64 fps_den = fps.value().den();

    reduce_pair(frame_factor, fps_num);
    reduce_pair(sample_factor, fps_num);

    auto numerator = checked_mul(frame_factor, sample_factor);
    if (!numerator.ok()) {
        return numerator.error();
    }
    auto numerator2 = checked_mul(numerator.value(), fps_den);
    if (!numerator2.ok()) {
        return numerator2.error();
    }
    return round_div(numerator2.value(), fps_num, rounding);
}

Result<Rational> snap_time_to_frame(const Rational& time,
                                    const SequenceTimeContext& context,
                                    TimeRounding rounding) {
    auto frame_index = time_to_frame_index(time, context, rounding);
    if (!frame_index.ok()) {
        return frame_index.error();
    }
    return frame_index_to_time(frame_index.value(), context);
}

Result<Rational> snap_time_to_sample(const Rational& time,
                                     const SequenceTimeContext& context,
                                     TimeRounding rounding) {
    auto sample_index = time_to_sample_index(time, context, rounding);
    if (!sample_index.ok()) {
        return sample_index.error();
    }
    return sample_index_to_time(sample_index.value(), context);
}

Result<Timecode> time_to_timecode(const Rational& time,
                                  const SequenceTimeContext& context,
                                  TimeRounding rounding) {
    HOLA_TRY(validate_time_context(context));

    auto frame_index = time_to_frame_index(time, context, rounding);
    if (!frame_index.ok()) {
        return frame_index.error();
    }

    auto display_frame = checked_add(frame_index.value(), context.timecode_start_frame);
    if (!display_frame.ok()) {
        return display_frame.error();
    }
    if (display_frame.value() < 0) {
        return Status::failed_precondition(
            "Timeline time resolves to a negative timecode frame number",
            kDomain);
    }

    auto fps = normalized_frame_rate_or_error(context.frame_rate);
    if (!fps.ok()) {
        return fps.error();
    }
    return Timecode::from_frame_number(display_frame.value(),
                                       fps.value(),
                                       context.drop_frame_timecode);
}

Result<Rational> timecode_to_time(const Timecode& timecode,
                                  const SequenceTimeContext& context) {
    HOLA_TRY(validate_time_context(context));

    auto fps = normalized_frame_rate_or_error(context.frame_rate);
    if (!fps.ok()) {
        return fps.error();
    }
    if (timecode.is_drop_frame() && !supports_drop_frame_timecode(fps.value())) {
        return Status::invalid_argument(
            "Drop-frame timecode requires a 30000/1001 or 60000/1001 frame rate",
            kDomain);
    }

    const i64 display_frame = timecode.to_frame_number(fps.value());
    auto local_frame = checked_sub(display_frame, context.timecode_start_frame);
    if (!local_frame.ok()) {
        return local_frame.error();
    }
    return frame_index_to_time(local_frame.value(), context);
}

} // namespace hola::timeline
