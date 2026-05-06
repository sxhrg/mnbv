// hola/core/timecode.h - timecode representation (HH:MM:SS:FF)
#pragma once

#include "hola/core/types.h"
#include "hola/core/rational.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <compare>

namespace hola {

class Timecode {
public:
    Timecode() = default;
    Timecode(i32 hours, i32 minutes, i32 seconds, i32 frames, bool drop_frame = false);

    // Conversion from/to Rational time position
    static Timecode from_rational(const Rational& time, const Rational& frame_rate, bool drop_frame = false);
    Rational to_rational(const Rational& frame_rate) const;

    // Conversion from/to absolute frame number
    static Timecode from_frame_number(i64 frame, const Rational& frame_rate, bool drop_frame = false);
    i64 to_frame_number(const Rational& frame_rate) const;

    // Parse from string "HH:MM:SS:FF" (non-drop) or "HH:MM:SS;FF" (drop-frame)
    static Result<Timecode> parse(std::string_view text, const Rational& frame_rate);

    // Format to string
    std::string to_string() const;

    // Accessors
    i32 hours() const { return hours_; }
    i32 minutes() const { return minutes_; }
    i32 seconds() const { return seconds_; }
    i32 frames() const { return frames_; }
    bool is_drop_frame() const { return drop_frame_; }

    bool operator==(const Timecode&) const = default;
    auto operator<=>(const Timecode& other) const;

private:
    i32 hours_ = 0;
    i32 minutes_ = 0;
    i32 seconds_ = 0;
    i32 frames_ = 0;
    bool drop_frame_ = false;
};

} // namespace hola
