// hola/core/rational.cpp
#include "hola/core/rational.h"
#include <cmath>

namespace hola {

Rational Rational::from_double(f64 val, i64 max_den) {
    if (val == 0.0) return {0, 1};

    bool neg = val < 0;
    val = std::abs(val);

    // 连分数逼近
    i64 a = static_cast<i64>(val);
    f64 frac = val - a;

    i64 p0 = a, q0 = 1;
    i64 p1 = 1, q1 = 0;

    while (frac > 1e-10 && q0 <= max_den) {
        frac = 1.0 / frac;
        a = static_cast<i64>(frac);
        frac -= a;

        i64 p2 = a * p0 + p1;
        i64 q2 = a * q0 + q1;

        if (q2 > max_den) break;

        p1 = p0; q1 = q0;
        p0 = p2; q0 = q2;
    }

    return {neg ? -p0 : p0, q0};
}

Rational Rational::operator+(const Rational& o) const {
    return {num_ * o.den_ + o.num_ * den_, den_ * o.den_};
}

Rational Rational::operator-(const Rational& o) const {
    return {num_ * o.den_ - o.num_ * den_, den_ * o.den_};
}

Rational Rational::operator*(const Rational& o) const {
    return {num_ * o.num_, den_ * o.den_};
}

Rational Rational::operator/(const Rational& o) const {
    return {num_ * o.den_, den_ * o.num_};
}

i64 Rational::to_frame(const Rational& timebase) const {
    if (timebase.is_null() || is_null()) return 0;
    // frame = time / timebase
    Rational result = *this / timebase;
    // 向下取整
    return result.num() / result.den();
}

Rational Rational::from_frame(i64 frame, const Rational& timebase) {
    return Rational(frame) * timebase;
}

} // namespace hola
