// hola/algo/half_float.cpp - IEEE 754 half-precision implementation
#include "hola/algo/half_float.h"
#include <cstring>
#include <cmath>

namespace hola::algo {

namespace {

// LUT for mantissa conversion (half -> float)
struct HalfToFloatTables {
    u32 mantissa_table[2048];
    u32 exponent_table[64];
    u32 offset_table[64];

    // LUT for float -> half
    u16 base_table[512];
    u8  shift_table[512];

    HalfToFloatTables() {
        // Build mantissa table
        mantissa_table[0] = 0;
        for (u32 i = 1; i < 1024; ++i) {
            // denormalized half -> float
            u32 m = i << 13;
            u32 e = 0;
            while ((m & 0x00800000) == 0) {
                e -= 0x00800000;
                m <<= 1;
            }
            m &= ~0x00800000u;
            e += 0x38800000;
            mantissa_table[i] = m | e;
        }
        for (u32 i = 1024; i < 2048; ++i) {
            mantissa_table[i] = 0x38000000 + ((i - 1024) << 13);
        }

        // Build exponent table
        exponent_table[0] = 0;
        for (u32 i = 1; i < 31; ++i) {
            exponent_table[i] = i << 23;
        }
        exponent_table[31] = 0x47800000;
        exponent_table[32] = 0x80000000;
        for (u32 i = 33; i < 63; ++i) {
            exponent_table[i] = 0x80000000 + ((i - 32) << 23);
        }
        exponent_table[63] = 0xC7800000;

        // Build offset table
        offset_table[0] = 0;
        for (u32 i = 1; i < 32; ++i) {
            offset_table[i] = 1024;
        }
        offset_table[32] = 0;
        for (u32 i = 33; i < 64; ++i) {
            offset_table[i] = 1024;
        }

        // Build float-to-half base and shift tables
        for (u32 i = 0; i < 256; ++i) {
            i32 e = static_cast<i32>(i) - 127;
            if (e < -24) {
                // Very small: flush to zero
                base_table[i | 0x000] = 0x0000;
                base_table[i | 0x100] = 0x8000;
                shift_table[i | 0x000] = 24;
                shift_table[i | 0x100] = 24;
            } else if (e < -14) {
                // Denormalized half
                base_table[i | 0x000] = (0x0400 >> (-e - 14));
                base_table[i | 0x100] = (0x0400 >> (-e - 14)) | 0x8000;
                shift_table[i | 0x000] = static_cast<u8>(-e - 1);
                shift_table[i | 0x100] = static_cast<u8>(-e - 1);
            } else if (e <= 15) {
                // Normal half
                base_table[i | 0x000] = static_cast<u16>((e + 15) << 10);
                base_table[i | 0x100] = static_cast<u16>(((e + 15) << 10) | 0x8000);
                shift_table[i | 0x000] = 13;
                shift_table[i | 0x100] = 13;
            } else if (e < 128) {
                // Overflow: infinity
                base_table[i | 0x000] = 0x7C00;
                base_table[i | 0x100] = 0xFC00;
                shift_table[i | 0x000] = 24;
                shift_table[i | 0x100] = 24;
            } else {
                // NaN / Inf
                base_table[i | 0x000] = 0x7C00;
                base_table[i | 0x100] = 0xFC00;
                shift_table[i | 0x000] = 13;
                shift_table[i | 0x100] = 13;
            }
        }
    }
};

const HalfToFloatTables& tables() {
    static const HalfToFloatTables t;
    return t;
}

} // anonymous namespace

f32 HalfFloat::half_to_float(u16 h) {
    auto& t = tables();
    u32 bits = t.mantissa_table[t.offset_table[h >> 10] + (h & 0x03FF)]
             + t.exponent_table[h >> 10];
    f32 result;
    std::memcpy(&result, &bits, sizeof(f32));
    return result;
}

u16 HalfFloat::float_to_half(f32 f) {
    auto& t = tables();
    u32 bits;
    std::memcpy(&bits, &f, sizeof(u32));
    u16 h = t.base_table[(bits >> 23) & 0x1FF]
          + static_cast<u16>((bits & 0x007FFFFF) >> t.shift_table[(bits >> 23) & 0x1FF]);
    return h;
}

HalfFloat::HalfFloat(f32 value) : bits_(float_to_half(value)) {}

HalfFloat::operator f32() const {
    return half_to_float(bits_);
}

bool HalfFloat::operator<(const HalfFloat& r) const {
    return static_cast<f32>(*this) < static_cast<f32>(r);
}

bool HalfFloat::operator<=(const HalfFloat& r) const {
    return static_cast<f32>(*this) <= static_cast<f32>(r);
}

bool HalfFloat::operator>(const HalfFloat& r) const {
    return static_cast<f32>(*this) > static_cast<f32>(r);
}

bool HalfFloat::operator>=(const HalfFloat& r) const {
    return static_cast<f32>(*this) >= static_cast<f32>(r);
}

bool HalfFloat::is_nan() const {
    return ((bits_ & 0x7C00) == 0x7C00) && ((bits_ & 0x03FF) != 0);
}

bool HalfFloat::is_inf() const {
    return ((bits_ & 0x7C00) == 0x7C00) && ((bits_ & 0x03FF) == 0);
}

bool HalfFloat::is_zero() const {
    return (bits_ & 0x7FFF) == 0;
}

bool HalfFloat::is_denormal() const {
    return ((bits_ & 0x7C00) == 0) && ((bits_ & 0x03FF) != 0);
}

} // namespace hola::algo
