// hola/core/time_range.h - time range
#pragma once

#include "hola/core/rational.h"

namespace hola {

// Represents the half-open interval [in, out).
class TimeRange {
public:
    constexpr TimeRange() = default;
    TimeRange(const Rational& in, const Rational& duration)
        : in_(in), out_(in + duration) {}

    static TimeRange from_in_out(const Rational& in, const Rational& out) {
        TimeRange r;
        r.in_ = in;
        r.out_ = out;
        return r;
    }

    const Rational& in() const { return in_; }
    const Rational& out() const { return out_; }
    Rational duration() const { return out_ - in_; }
    Rational mid() const { return in_ + (out_ - in_) / Rational(2); }

    bool is_null() const { return in_.is_null() || out_.is_null(); }
    bool is_empty() const { return out_ <= in_; }

    bool contains(const Rational& t) const { return t >= in_ && t < out_; }
    bool contains(const TimeRange& o) const { return o.in_ >= in_ && o.out_ <= out_; }
    bool overlaps(const TimeRange& o) const { return in_ < o.out_ && o.in_ < out_; }

    TimeRange merged(const TimeRange& o) const {
        return from_in_out(
            in_ < o.in_ ? in_ : o.in_,
            out_ > o.out_ ? out_ : o.out_);
    }

    TimeRange intersected(const TimeRange& o) const {
        auto new_in = in_ > o.in_ ? in_ : o.in_;
        auto new_out = out_ < o.out_ ? out_ : o.out_;
        if (new_out <= new_in) {
            return {};
        }
        return from_in_out(new_in, new_out);
    }

    TimeRange offset(const Rational& delta) const {
        return from_in_out(in_ + delta, out_ + delta);
    }

    bool operator==(const TimeRange& o) const { return in_ == o.in_ && out_ == o.out_; }
    bool operator!=(const TimeRange& o) const { return !(*this == o); }

private:
    Rational in_;
    Rational out_;
};

} // namespace hola
