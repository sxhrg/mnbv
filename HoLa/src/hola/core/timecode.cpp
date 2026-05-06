// hola/core/timecode.cpp - timecode implementation
#include "hola/core/timecode.h"
#include <cmath>
#include <cstdio>
#include <charconv>
#include <array>
#include <tuple>

namespace hola {

namespace {

// Determine the nominal integer fps from a rational frame rate.
// e.g. 24/1 -> 24, 30000/1001 -> 30, 60000/1001 -> 60
i32 nominal_fps(const Rational& frame_rate) {
    f64 fps = frame_rate.den() != 0
        ? static_cast<f64>(frame_rate.num()) / static_cast<f64>(frame_rate.den())
        : 0.0;
    // frame_rate stored as duration-per-frame (1/24) or as fps (24/1)?
    // In rational.h the fps helpers return duration-per-frame: fps_24() = 1/24.
    // But the Timecode API takes "frame_rate" which should be frames-per-second.
    // We handle both: if the value is < 1 it's a timebase, otherwise it's fps.
    if (fps > 0.0 && fps < 1.0) {
        fps = 1.0 / fps;
    }
    return static_cast<i32>(std::round(fps));
}

// Number of drop-frames per minute boundary for a given nominal fps.
// 29.97 (nom 30) -> 2, 59.94 (nom 60) -> 4
i32 drop_count(i32 nom_fps) {
    if (nom_fps == 30) return 2;
    if (nom_fps == 60) return 4;
    return 0;
}

// Convert a Rational frame_rate to a proper fps Rational (num=fps_num, den=fps_den).
// If the input looks like a timebase (value < 1), invert it.
Rational as_fps_rational(const Rational& frame_rate) {
    f64 val = frame_rate.to_double();
    if (val > 0.0 && val < 1.0) {
        return Rational(frame_rate.den(), frame_rate.num());
    }
    return frame_rate;
}

} // anonymous namespace

// ---- Constructor ----

Timecode::Timecode(i32 hours, i32 minutes, i32 seconds, i32 frames, bool drop_frame)
    : hours_(hours), minutes_(minutes), seconds_(seconds), frames_(frames), drop_frame_(drop_frame) {}

// ---- operator<=> ----

auto Timecode::operator<=>(const Timecode& other) const {
    auto lhs = std::tie(hours_, minutes_, seconds_, frames_);
    auto rhs = std::tie(other.hours_, other.minutes_, other.seconds_, other.frames_);
    if (lhs < rhs) return std::strong_ordering::less;
    if (lhs > rhs) return std::strong_ordering::greater;
    return std::strong_ordering::equal;
}

// ---- to_frame_number ----

i64 Timecode::to_frame_number(const Rational& frame_rate) const {
    i32 fps = nominal_fps(frame_rate);

    if (drop_frame_) {
        i32 dc = drop_count(fps);
        if (dc > 0) {
            i64 total_minutes = static_cast<i64>(hours_) * 60 + minutes_;
            i64 frame_num = static_cast<i64>(fps) * 3600 * hours_
                          + static_cast<i64>(fps) * 60 * minutes_
                          + static_cast<i64>(fps) * seconds_
                          + frames_
                          - dc * (total_minutes - total_minutes / 10);
            return frame_num;
        }
    }

    // Non-drop
    i64 frame_num = static_cast<i64>(fps) * 3600 * hours_
                  + static_cast<i64>(fps) * 60 * minutes_
                  + static_cast<i64>(fps) * seconds_
                  + frames_;
    return frame_num;
}

// ---- from_frame_number ----

Timecode Timecode::from_frame_number(i64 frame, const Rational& frame_rate, bool drop_frame) {
    i32 fps = nominal_fps(frame_rate);

    if (drop_frame) {
        i32 dc = drop_count(fps);
        if (dc > 0) {
            // Standard drop-frame algorithm
            i64 frames_per_10min = static_cast<i64>(fps) * 60 * 10
                                 - 9 * dc;  // 17982 for 30fps, 35964 for 60fps
            i64 frames_per_min = static_cast<i64>(fps) * 60 - dc; // 1798 for 30fps

            i64 d = frame / frames_per_10min;
            i64 m = frame % frames_per_10min;

            i64 adjusted;
            if (m < static_cast<i64>(fps) * 60) {
                // First minute of the 10-minute block (no drop at minute 0,10,20...)
                adjusted = frame + dc * (d * 9);
            } else {
                adjusted = frame + dc * (d * 9 + (m - static_cast<i64>(fps) * 60) / frames_per_min + 1);
            }

            // Now convert adjusted as non-drop at nominal fps
            i64 fps64 = fps;
            i32 ff = static_cast<i32>(adjusted % fps64);
            adjusted /= fps64;
            i32 ss = static_cast<i32>(adjusted % 60);
            adjusted /= 60;
            i32 mm = static_cast<i32>(adjusted % 60);
            i32 hh = static_cast<i32>(adjusted / 60);

            return Timecode(hh, mm, ss, ff, true);
        }
    }

    // Non-drop
    i64 fps64 = fps;
    i64 frames_per_second = fps64;
    i64 frames_per_minute = fps64 * 60;
    i64 frames_per_hour = fps64 * 3600;

    i32 hh = static_cast<i32>(frame / frames_per_hour);
    i64 remaining = frame % frames_per_hour;
    i32 mm = static_cast<i32>(remaining / frames_per_minute);
    remaining = remaining % frames_per_minute;
    i32 ss = static_cast<i32>(remaining / frames_per_second);
    i32 ff = static_cast<i32>(remaining % frames_per_second);

    return Timecode(hh, mm, ss, ff, false);
}

// ---- from_rational ----

Timecode Timecode::from_rational(const Rational& time, const Rational& frame_rate, bool drop_frame) {
    Rational fps_r = as_fps_rational(frame_rate);
    // frame_number = time * fps  (time in seconds, fps in frames/sec)
    Rational frame_r = time * fps_r;
    i64 frame_num = static_cast<i64>(std::floor(frame_r.to_double()));
    if (frame_num < 0) frame_num = 0;
    return from_frame_number(frame_num, fps_r, drop_frame);
}

// ---- to_rational ----

Rational Timecode::to_rational(const Rational& frame_rate) const {
    Rational fps_r = as_fps_rational(frame_rate);
    i64 frame_num = to_frame_number(fps_r);
    // time = frame_number / fps = frame_number * (1/fps)
    return Rational(frame_num, 1) / fps_r;
}

// ---- parse ----

Result<Timecode> Timecode::parse(std::string_view text, const Rational& frame_rate) {
    // Expected format: HH:MM:SS:FF or HH:MM:SS;FF
    if (text.size() < 11) {
        return Status::parse_error("Timecode string too short", "timecode");
    }

    // Find the separator before frames (last ':' or ';')
    bool df = false;
    auto last_sep = text.rfind(';');
    if (last_sep != std::string_view::npos) {
        df = true;
    } else {
        last_sep = text.rfind(':');
        if (last_sep == std::string_view::npos) {
            return Status::parse_error("Invalid timecode format", "timecode");
        }
    }

    // Parse the four components
    // We expect exactly: HH:MM:SS[:;]FF
    // Find all separators
    std::array<i32, 4> values{};
    size_t pos = 0;
    for (int i = 0; i < 4; ++i) {
        // Skip leading whitespace
        while (pos < text.size() && text[pos] == ' ') ++pos;

        size_t end = pos;
        while (end < text.size() && text[end] >= '0' && text[end] <= '9') ++end;

        if (end == pos) {
            return Status::parse_error("Expected digit in timecode", "timecode");
        }

        i32 val = 0;
        for (size_t j = pos; j < end; ++j) {
            val = val * 10 + (text[j] - '0');
        }
        values[i] = val;
        pos = end;

        // Skip separator
        if (i < 3 && pos < text.size()) {
            if (text[pos] == ':' || text[pos] == ';') {
                if (i == 2 && text[pos] == ';') df = true;
                ++pos;
            }
        }
    }

    i32 hh = values[0];
    i32 mm = values[1];
    i32 ss = values[2];
    i32 ff = values[3];

    // Validate ranges
    if (mm < 0 || mm >= 60) {
        return Status::parse_error("Minutes out of range [0,59]", "timecode");
    }
    if (ss < 0 || ss >= 60) {
        return Status::parse_error("Seconds out of range [0,59]", "timecode");
    }
    i32 fps = nominal_fps(frame_rate);
    if (ff < 0 || ff >= fps) {
        return Status::parse_error("Frames out of range", "timecode");
    }

    return Timecode(hh, mm, ss, ff, df);
}

// ---- to_string ----

std::string Timecode::to_string() const {
    char buf[16];
    char sep = drop_frame_ ? ';' : ':';
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d%c%02d",
                  hours_, minutes_, seconds_, sep, frames_);
    return std::string(buf);
}

} // namespace hola
