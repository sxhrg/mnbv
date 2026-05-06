// hola/algo/half_float.h - IEEE 754 half-precision floating point
#pragma once

#include "hola/algo/types.h"

namespace hola::algo {

class HalfFloat {
public:
    struct RawTag {};

    constexpr HalfFloat() : bits_(0) {}
    constexpr explicit HalfFloat(u16 raw_bits, RawTag) : bits_(raw_bits) {}

    explicit HalfFloat(f32 value);
    explicit operator f32() const;

    constexpr u16 raw() const { return bits_; }

    constexpr bool operator==(const HalfFloat& r) const { return bits_ == r.bits_; }
    constexpr bool operator!=(const HalfFloat& r) const { return bits_ != r.bits_; }
    bool operator<(const HalfFloat& r) const;
    bool operator<=(const HalfFloat& r) const;
    bool operator>(const HalfFloat& r) const;
    bool operator>=(const HalfFloat& r) const;

    bool is_nan() const;
    bool is_inf() const;
    bool is_zero() const;
    bool is_denormal() const;

    static constexpr HalfFloat from_raw(u16 bits) { return HalfFloat(bits, RawTag{}); }
    static constexpr HalfFloat zero()         { return from_raw(0x0000); }
    static constexpr HalfFloat one()          { return from_raw(0x3C00); }
    static constexpr HalfFloat infinity()     { return from_raw(0x7C00); }
    static constexpr HalfFloat nan()          { return from_raw(0x7E00); }
    static constexpr HalfFloat max()          { return from_raw(0x7BFF); }
    static constexpr HalfFloat min_positive() { return from_raw(0x0400); }

    // LUT-based fast conversion
    static f32 half_to_float(u16 h);
    static u16 float_to_half(f32 f);

private:
    u16 bits_;
};

using f16 = HalfFloat;

} // namespace hola::algo
