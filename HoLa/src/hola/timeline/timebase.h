#pragma once

#include "hola/core/rational.h"
#include "hola/core/status.h"
#include "hola/core/timecode.h"

namespace hola::timeline {

enum class TimeRounding : i32 {
    Floor = 0,
    Nearest,
    Ceil,
};

struct SequenceTimeContext {
    Rational frame_rate{24, 1};
    i32 sample_rate = 48000;
    bool drop_frame_timecode = false;
    i64 timecode_start_frame = 0;

    bool is_valid() const;
    Rational frame_duration() const;
    Rational sample_duration() const;
};

Result<void> validate_time_context(const SequenceTimeContext& context);
Result<Rational> normalize_frame_rate(const Rational& frame_rate);
bool supports_drop_frame_timecode(const Rational& frame_rate);

Result<Rational> frame_index_to_time(i64 frame_index, const SequenceTimeContext& context);
Result<i64> time_to_frame_index(const Rational& time,
                                const SequenceTimeContext& context,
                                TimeRounding rounding = TimeRounding::Nearest);

Result<Rational> sample_index_to_time(i64 sample_index, const SequenceTimeContext& context);
Result<i64> time_to_sample_index(const Rational& time,
                                 const SequenceTimeContext& context,
                                 TimeRounding rounding = TimeRounding::Nearest);

Result<Rational> sample_index_to_frame(i64 sample_index, const SequenceTimeContext& context);
Result<i64> frame_index_to_sample_index(i64 frame_index,
                                        const SequenceTimeContext& context,
                                        TimeRounding rounding = TimeRounding::Nearest);

Result<Rational> snap_time_to_frame(const Rational& time,
                                    const SequenceTimeContext& context,
                                    TimeRounding rounding = TimeRounding::Nearest);
Result<Rational> snap_time_to_sample(const Rational& time,
                                     const SequenceTimeContext& context,
                                     TimeRounding rounding = TimeRounding::Nearest);

Result<Timecode> time_to_timecode(const Rational& time,
                                  const SequenceTimeContext& context,
                                  TimeRounding rounding = TimeRounding::Floor);
Result<Rational> timecode_to_time(const Timecode& timecode,
                                  const SequenceTimeContext& context);

} // namespace hola::timeline
