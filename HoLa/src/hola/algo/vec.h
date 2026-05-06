// hola/algo/vec.h - vector types with full operator support
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/math_utils.h"
#include <cmath>

namespace hola::algo {

struct Vec2 {
    f32 x = 0.0f;
    f32 y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(f32 x, f32 y) : x(x), y(y) {}
    constexpr explicit Vec2(f32 v) : x(v), y(v) {}

    constexpr Vec2 operator+(const Vec2& r) const { return {x + r.x, y + r.y}; }
    constexpr Vec2 operator-(const Vec2& r) const { return {x - r.x, y - r.y}; }
    constexpr Vec2 operator*(const Vec2& r) const { return {x * r.x, y * r.y}; }
    constexpr Vec2 operator/(const Vec2& r) const { return {x / r.x, y / r.y}; }

    constexpr Vec2 operator+(f32 s) const { return {x + s, y + s}; }
    constexpr Vec2 operator-(f32 s) const { return {x - s, y - s}; }
    constexpr Vec2 operator*(f32 s) const { return {x * s, y * s}; }
    constexpr Vec2 operator/(f32 s) const { return {x / s, y / s}; }

    constexpr Vec2& operator+=(const Vec2& r) { x += r.x; y += r.y; return *this; }
    constexpr Vec2& operator-=(const Vec2& r) { x -= r.x; y -= r.y; return *this; }
    constexpr Vec2& operator*=(f32 s) { x *= s; y *= s; return *this; }
    constexpr Vec2& operator/=(f32 s) { x /= s; y /= s; return *this; }

    constexpr Vec2 operator-() const { return {-x, -y}; }

    constexpr bool operator==(const Vec2& r) const { return x == r.x && y == r.y; }
    constexpr bool operator!=(const Vec2& r) const { return !(*this == r); }

    constexpr f32 length_sq() const { return x * x + y * y; }
    f32 length() const { return std::sqrt(length_sq()); }

    Vec2 normalize() const {
        f32 len = length();
        return len > 0.0f ? Vec2{x / len, y / len} : Vec2{0.0f, 0.0f};
    }

    constexpr f32 dot(const Vec2& r) const { return x * r.x + y * r.y; }

    f32 distance(const Vec2& r) const { return (*this - r).length(); }

    constexpr Vec2 lerp(const Vec2& r, f32 t) const {
        return {x + (r.x - x) * t, y + (r.y - y) * t};
    }
};

inline constexpr Vec2 operator*(f32 s, const Vec2& v) { return {s * v.x, s * v.y}; }

struct Vec3 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(f32 x, f32 y, f32 z) : x(x), y(y), z(z) {}
    constexpr explicit Vec3(f32 v) : x(v), y(v), z(v) {}

    constexpr Vec3 operator+(const Vec3& r) const { return {x + r.x, y + r.y, z + r.z}; }
    constexpr Vec3 operator-(const Vec3& r) const { return {x - r.x, y - r.y, z - r.z}; }
    constexpr Vec3 operator*(const Vec3& r) const { return {x * r.x, y * r.y, z * r.z}; }
    constexpr Vec3 operator/(const Vec3& r) const { return {x / r.x, y / r.y, z / r.z}; }

    constexpr Vec3 operator+(f32 s) const { return {x + s, y + s, z + s}; }
    constexpr Vec3 operator-(f32 s) const { return {x - s, y - s, z - s}; }
    constexpr Vec3 operator*(f32 s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(f32 s) const { return {x / s, y / s, z / s}; }

    constexpr Vec3& operator+=(const Vec3& r) { x += r.x; y += r.y; z += r.z; return *this; }
    constexpr Vec3& operator-=(const Vec3& r) { x -= r.x; y -= r.y; z -= r.z; return *this; }
    constexpr Vec3& operator*=(f32 s) { x *= s; y *= s; z *= s; return *this; }
    constexpr Vec3& operator/=(f32 s) { x /= s; y /= s; z /= s; return *this; }

    constexpr Vec3 operator-() const { return {-x, -y, -z}; }

    constexpr bool operator==(const Vec3& r) const { return x == r.x && y == r.y && z == r.z; }
    constexpr bool operator!=(const Vec3& r) const { return !(*this == r); }

    constexpr f32 length_sq() const { return x * x + y * y + z * z; }
    f32 length() const { return std::sqrt(length_sq()); }

    Vec3 normalize() const {
        f32 len = length();
        return len > 0.0f ? Vec3{x / len, y / len, z / len} : Vec3{0.0f, 0.0f, 0.0f};
    }

    constexpr f32 dot(const Vec3& r) const { return x * r.x + y * r.y + z * r.z; }

    constexpr Vec3 cross(const Vec3& r) const {
        return {y * r.z - z * r.y,
                z * r.x - x * r.z,
                x * r.y - y * r.x};
    }

    f32 distance(const Vec3& r) const { return (*this - r).length(); }

    constexpr Vec3 lerp(const Vec3& r, f32 t) const {
        return {x + (r.x - x) * t, y + (r.y - y) * t, z + (r.z - z) * t};
    }
};

inline constexpr Vec3 operator*(f32 s, const Vec3& v) { return {s * v.x, s * v.y, s * v.z}; }

struct Vec4 {
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    f32 w = 0.0f;

    constexpr Vec4() = default;
    constexpr Vec4(f32 x, f32 y, f32 z, f32 w) : x(x), y(y), z(z), w(w) {}
    constexpr explicit Vec4(f32 v) : x(v), y(v), z(v), w(v) {}
    constexpr Vec4(const Vec3& v, f32 w) : x(v.x), y(v.y), z(v.z), w(w) {}

    constexpr Vec4 operator+(const Vec4& r) const { return {x + r.x, y + r.y, z + r.z, w + r.w}; }
    constexpr Vec4 operator-(const Vec4& r) const { return {x - r.x, y - r.y, z - r.z, w - r.w}; }
    constexpr Vec4 operator*(const Vec4& r) const { return {x * r.x, y * r.y, z * r.z, w * r.w}; }
    constexpr Vec4 operator/(const Vec4& r) const { return {x / r.x, y / r.y, z / r.z, w / r.w}; }

    constexpr Vec4 operator+(f32 s) const { return {x + s, y + s, z + s, w + s}; }
    constexpr Vec4 operator-(f32 s) const { return {x - s, y - s, z - s, w - s}; }
    constexpr Vec4 operator*(f32 s) const { return {x * s, y * s, z * s, w * s}; }
    constexpr Vec4 operator/(f32 s) const { return {x / s, y / s, z / s, w / s}; }

    constexpr Vec4& operator+=(const Vec4& r) { x += r.x; y += r.y; z += r.z; w += r.w; return *this; }
    constexpr Vec4& operator-=(const Vec4& r) { x -= r.x; y -= r.y; z -= r.z; w -= r.w; return *this; }
    constexpr Vec4& operator*=(f32 s) { x *= s; y *= s; z *= s; w *= s; return *this; }
    constexpr Vec4& operator/=(f32 s) { x /= s; y /= s; z /= s; w /= s; return *this; }

    constexpr Vec4 operator-() const { return {-x, -y, -z, -w}; }

    constexpr bool operator==(const Vec4& r) const { return x == r.x && y == r.y && z == r.z && w == r.w; }
    constexpr bool operator!=(const Vec4& r) const { return !(*this == r); }

    constexpr f32 dot(const Vec4& r) const { return x * r.x + y * r.y + z * r.z + w * r.w; }

    constexpr f32 length_sq() const { return x * x + y * y + z * z + w * w; }
    f32 length() const { return std::sqrt(length_sq()); }

    Vec4 normalize() const {
        f32 len = length();
        return len > 0.0f ? Vec4{x / len, y / len, z / len, w / len} : Vec4{0.0f, 0.0f, 0.0f, 0.0f};
    }

    constexpr Vec3 xyz() const { return {x, y, z}; }
};

inline constexpr Vec4 operator*(f32 s, const Vec4& v) { return {s * v.x, s * v.y, s * v.z, s * v.w}; }

} // namespace hola::algo
