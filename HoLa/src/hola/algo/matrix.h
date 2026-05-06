// hola/algo/matrix.h - Mat3 and Mat4 matrix types
#pragma once

#include "hola/algo/types.h"
#include "hola/algo/vec.h"
#include <array>

namespace hola::algo {

// Row-major 3x3 matrix
struct Mat3 {
    std::array<f32, 9> m = {};

    static Mat3 identity();
    static Mat3 rotation(f32 radians);
    static Mat3 scale(f32 sx, f32 sy);
    static Mat3 translation(f32 tx, f32 ty);

    Mat3 operator*(const Mat3& r) const;
    Vec2 transform_point(Vec2 p) const;
    Vec2 transform_vector(Vec2 v) const;

    f32 determinant() const;
    Mat3 inverse() const;
    Mat3 transpose() const;

    f32& at(i32 row, i32 col) { return m[row * 3 + col]; }
    f32 at(i32 row, i32 col) const { return m[row * 3 + col]; }
};

// Row-major 4x4 matrix
struct Mat4 {
    std::array<f32, 16> m = {};

    static Mat4 identity();
    static Mat4 perspective(f32 fov_y, f32 aspect, f32 near_plane, f32 far_plane);
    static Mat4 ortho(f32 left, f32 right, f32 bottom, f32 top, f32 near_plane, f32 far_plane);
    static Mat4 look_at(Vec3 eye, Vec3 center, Vec3 up);
    static Mat4 rotation_x(f32 radians);
    static Mat4 rotation_y(f32 radians);
    static Mat4 rotation_z(f32 radians);
    static Mat4 scale(f32 sx, f32 sy, f32 sz);
    static Mat4 translation(f32 tx, f32 ty, f32 tz);
    static Mat4 from_mat3(const Mat3& src);

    Mat4 operator*(const Mat4& r) const;
    Vec3 transform_point(Vec3 p) const;
    Vec3 transform_vector(Vec3 v) const;

    f32 determinant() const;
    Mat4 inverse() const;
    Mat4 transpose() const;

    f32& at(i32 row, i32 col) { return m[row * 4 + col]; }
    f32 at(i32 row, i32 col) const { return m[row * 4 + col]; }
};

} // namespace hola::algo
