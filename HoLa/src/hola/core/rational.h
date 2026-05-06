// hola/core/rational.h - 有理数时间表示
// 视频编辑中时间必须用有理数精确表示，避免浮点累积误差
// 例如 24fps 的一帧 = 1/24 秒，不能用 0.041666... 表示
#pragma once

#include "hola/core/types.h"
#include <numeric>
#include <compare>

namespace hola {

class Rational {
public:
    constexpr Rational() = default;
    constexpr Rational(i64 num, i64 den = 1) : num_(num), den_(den) { reduce(); }

    constexpr i64 num() const { return num_; }
    constexpr i64 den() const { return den_; }

    constexpr bool is_null() const { return den_ == 0; }
    constexpr bool is_zero() const { return num_ == 0 && den_ != 0; }

    f64 to_double() const { return den_ ? static_cast<f64>(num_) / den_ : 0.0; }
    i64 to_ms() const { return den_ ? (num_ * 1000) / den_ : 0; }

    // 从浮点数近似构造（用于导入外部时间戳）
    static Rational from_double(f64 val, i64 max_den = 1000000);

    // 常用帧率
    static constexpr Rational fps_24()    { return {1, 24}; }
    static constexpr Rational fps_25()    { return {1, 25}; }
    static constexpr Rational fps_30()    { return {1001, 30000}; }  // 29.97 drop
    static constexpr Rational fps_30_nd() { return {1, 30}; }       // 30 non-drop
    static constexpr Rational fps_60()    { return {1001, 60000}; }

    // 算术
    Rational operator+(const Rational& o) const;
    Rational operator-(const Rational& o) const;
    Rational operator*(const Rational& o) const;
    Rational operator/(const Rational& o) const;
    Rational operator-() const { return {-num_, den_}; }

    Rational& operator+=(const Rational& o) { *this = *this + o; return *this; }
    Rational& operator-=(const Rational& o) { *this = *this - o; return *this; }

    // 比较
    auto operator<=>(const Rational& o) const {
        return num_ * o.den_ <=> o.num_ * den_;
    }
    bool operator==(const Rational& o) const {
        return num_ * o.den_ == o.num_ * den_;
    }

    // 帧号转换
    i64 to_frame(const Rational& timebase) const;
    static Rational from_frame(i64 frame, const Rational& timebase);

private:
    i64 num_ = 0;
    i64 den_ = 1;

    constexpr void reduce() {
        if (den_ == 0) return;
        if (den_ < 0) { num_ = -num_; den_ = -den_; }
        if (num_ == 0) { den_ = 1; return; }
        i64 g = std::gcd(num_ < 0 ? -num_ : num_, den_);
        num_ /= g;
        den_ /= g;
    }
};

} // namespace hola
