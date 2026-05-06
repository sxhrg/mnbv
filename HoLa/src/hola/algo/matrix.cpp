// hola/algo/matrix.cpp - Mat3 and Mat4 implementations
#include "hola/algo/matrix.h"
#include "hola/algo/math_utils.h"
#include <cmath>

namespace hola::algo {

// ============================================================
// Mat3
// ============================================================

Mat3 Mat3::identity() {
    Mat3 r;
    r.m = {1,0,0, 0,1,0, 0,0,1};
    return r;
}

Mat3 Mat3::rotation(f32 radians) {
    f32 c = std::cos(radians);
    f32 s = std::sin(radians);
    Mat3 r;
    r.m = {c, -s, 0,
            s,  c, 0,
            0,  0, 1};
    return r;
}

Mat3 Mat3::scale(f32 sx, f32 sy) {
    Mat3 r;
    r.m = {sx, 0, 0,
            0, sy, 0,
            0,  0, 1};
    return r;
}

Mat3 Mat3::translation(f32 tx, f32 ty) {
    Mat3 r;
    r.m = {1, 0, tx,
            0, 1, ty,
            0, 0,  1};
    return r;
}

Mat3 Mat3::operator*(const Mat3& b) const {
    Mat3 r;
    for (i32 row = 0; row < 3; ++row) {
        for (i32 col = 0; col < 3; ++col) {
            f32 sum = 0.0f;
            for (i32 k = 0; k < 3; ++k) {
                sum += at(row, k) * b.at(k, col);
            }
            r.at(row, col) = sum;
        }
    }
    return r;
}

Vec2 Mat3::transform_point(Vec2 p) const {
    f32 rx = at(0,0)*p.x + at(0,1)*p.y + at(0,2);
    f32 ry = at(1,0)*p.x + at(1,1)*p.y + at(1,2);
    return {rx, ry};
}

Vec2 Mat3::transform_vector(Vec2 v) const {
    f32 rx = at(0,0)*v.x + at(0,1)*v.y;
    f32 ry = at(1,0)*v.x + at(1,1)*v.y;
    return {rx, ry};
}

f32 Mat3::determinant() const {
    return at(0,0) * (at(1,1)*at(2,2) - at(1,2)*at(2,1))
         - at(0,1) * (at(1,0)*at(2,2) - at(1,2)*at(2,0))
         + at(0,2) * (at(1,0)*at(2,1) - at(1,1)*at(2,0));
}

Mat3 Mat3::inverse() const {
    f32 det = determinant();
    if (std::abs(det) < 1e-12f) return identity();

    f32 inv_det = 1.0f / det;
    Mat3 r;
    r.at(0,0) =  (at(1,1)*at(2,2) - at(1,2)*at(2,1)) * inv_det;
    r.at(0,1) = -(at(0,1)*at(2,2) - at(0,2)*at(2,1)) * inv_det;
    r.at(0,2) =  (at(0,1)*at(1,2) - at(0,2)*at(1,1)) * inv_det;
    r.at(1,0) = -(at(1,0)*at(2,2) - at(1,2)*at(2,0)) * inv_det;
    r.at(1,1) =  (at(0,0)*at(2,2) - at(0,2)*at(2,0)) * inv_det;
    r.at(1,2) = -(at(0,0)*at(1,2) - at(0,2)*at(1,0)) * inv_det;
    r.at(2,0) =  (at(1,0)*at(2,1) - at(1,1)*at(2,0)) * inv_det;
    r.at(2,1) = -(at(0,0)*at(2,1) - at(0,1)*at(2,0)) * inv_det;
    r.at(2,2) =  (at(0,0)*at(1,1) - at(0,1)*at(1,0)) * inv_det;
    return r;
}

Mat3 Mat3::transpose() const {
    Mat3 r;
    for (i32 row = 0; row < 3; ++row)
        for (i32 col = 0; col < 3; ++col)
            r.at(row, col) = at(col, row);
    return r;
}

// ============================================================
// Mat4
// ============================================================

Mat4 Mat4::identity() {
    Mat4 r;
    r.m = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    return r;
}

Mat4 Mat4::perspective(f32 fov_y, f32 aspect, f32 near_plane, f32 far_plane) {
    f32 tan_half = std::tan(fov_y * 0.5f);
    Mat4 r;
    r.at(0,0) = 1.0f / (aspect * tan_half);
    r.at(1,1) = 1.0f / tan_half;
    r.at(2,2) = -(far_plane + near_plane) / (far_plane - near_plane);
    r.at(2,3) = -(2.0f * far_plane * near_plane) / (far_plane - near_plane);
    r.at(3,2) = -1.0f;
    return r;
}

Mat4 Mat4::ortho(f32 left, f32 right, f32 bottom, f32 top, f32 near_plane, f32 far_plane) {
    Mat4 r;
    r.at(0,0) =  2.0f / (right - left);
    r.at(1,1) =  2.0f / (top - bottom);
    r.at(2,2) = -2.0f / (far_plane - near_plane);
    r.at(0,3) = -(right + left) / (right - left);
    r.at(1,3) = -(top + bottom) / (top - bottom);
    r.at(2,3) = -(far_plane + near_plane) / (far_plane - near_plane);
    r.at(3,3) =  1.0f;
    return r;
}

Mat4 Mat4::look_at(Vec3 eye, Vec3 center, Vec3 up) {
    Vec3 f = (center - eye).normalize();
    Vec3 s = f.cross(up).normalize();
    Vec3 u = s.cross(f);

    Mat4 r = identity();
    r.at(0,0) =  s.x;  r.at(0,1) =  s.y;  r.at(0,2) =  s.z;
    r.at(1,0) =  u.x;  r.at(1,1) =  u.y;  r.at(1,2) =  u.z;
    r.at(2,0) = -f.x;  r.at(2,1) = -f.y;  r.at(2,2) = -f.z;
    r.at(0,3) = -s.dot(eye);
    r.at(1,3) = -u.dot(eye);
    r.at(2,3) =  f.dot(eye);
    return r;
}

Mat4 Mat4::rotation_x(f32 radians) {
    f32 c = std::cos(radians);
    f32 s = std::sin(radians);
    Mat4 r = identity();
    r.at(1,1) =  c;  r.at(1,2) = -s;
    r.at(2,1) =  s;  r.at(2,2) =  c;
    return r;
}

Mat4 Mat4::rotation_y(f32 radians) {
    f32 c = std::cos(radians);
    f32 s = std::sin(radians);
    Mat4 r = identity();
    r.at(0,0) =  c;  r.at(0,2) =  s;
    r.at(2,0) = -s;  r.at(2,2) =  c;
    return r;
}

Mat4 Mat4::rotation_z(f32 radians) {
    f32 c = std::cos(radians);
    f32 s = std::sin(radians);
    Mat4 r = identity();
    r.at(0,0) =  c;  r.at(0,1) = -s;
    r.at(1,0) =  s;  r.at(1,1) =  c;
    return r;
}

Mat4 Mat4::scale(f32 sx, f32 sy, f32 sz) {
    Mat4 r;
    r.at(0,0) = sx;
    r.at(1,1) = sy;
    r.at(2,2) = sz;
    r.at(3,3) = 1.0f;
    return r;
}

Mat4 Mat4::translation(f32 tx, f32 ty, f32 tz) {
    Mat4 r = identity();
    r.at(0,3) = tx;
    r.at(1,3) = ty;
    r.at(2,3) = tz;
    return r;
}

Mat4 Mat4::from_mat3(const Mat3& src) {
    Mat4 r = identity();
    for (i32 row = 0; row < 3; ++row)
        for (i32 col = 0; col < 3; ++col)
            r.at(row, col) = src.at(row, col);
    return r;
}

Mat4 Mat4::operator*(const Mat4& b) const {
    Mat4 r;
    for (i32 row = 0; row < 4; ++row) {
        for (i32 col = 0; col < 4; ++col) {
            f32 sum = 0.0f;
            for (i32 k = 0; k < 4; ++k) {
                sum += at(row, k) * b.at(k, col);
            }
            r.at(row, col) = sum;
        }
    }
    return r;
}

Vec3 Mat4::transform_point(Vec3 p) const {
    f32 rx = at(0,0)*p.x + at(0,1)*p.y + at(0,2)*p.z + at(0,3);
    f32 ry = at(1,0)*p.x + at(1,1)*p.y + at(1,2)*p.z + at(1,3);
    f32 rz = at(2,0)*p.x + at(2,1)*p.y + at(2,2)*p.z + at(2,3);
    f32 rw = at(3,0)*p.x + at(3,1)*p.y + at(3,2)*p.z + at(3,3);
    if (rw != 0.0f && rw != 1.0f) {
        rx /= rw; ry /= rw; rz /= rw;
    }
    return {rx, ry, rz};
}

Vec3 Mat4::transform_vector(Vec3 v) const {
    f32 rx = at(0,0)*v.x + at(0,1)*v.y + at(0,2)*v.z;
    f32 ry = at(1,0)*v.x + at(1,1)*v.y + at(1,2)*v.z;
    f32 rz = at(2,0)*v.x + at(2,1)*v.y + at(2,2)*v.z;
    return {rx, ry, rz};
}

f32 Mat4::determinant() const {
    // Cofactor expansion along first row
    f32 a00 = at(0,0), a01 = at(0,1), a02 = at(0,2), a03 = at(0,3);
    f32 a10 = at(1,0), a11 = at(1,1), a12 = at(1,2), a13 = at(1,3);
    f32 a20 = at(2,0), a21 = at(2,1), a22 = at(2,2), a23 = at(2,3);
    f32 a30 = at(3,0), a31 = at(3,1), a32 = at(3,2), a33 = at(3,3);

    f32 s0 = a00*a11 - a10*a01;
    f32 s1 = a00*a12 - a10*a02;
    f32 s2 = a00*a13 - a10*a03;
    f32 s3 = a01*a12 - a11*a02;
    f32 s4 = a01*a13 - a11*a03;
    f32 s5 = a02*a13 - a12*a03;

    f32 c5 = a22*a33 - a32*a23;
    f32 c4 = a21*a33 - a31*a23;
    f32 c3 = a21*a32 - a31*a22;
    f32 c2 = a20*a33 - a30*a23;
    f32 c1 = a20*a32 - a30*a22;
    f32 c0 = a20*a31 - a30*a21;

    return s0*c5 - s1*c4 + s2*c3 + s3*c2 - s4*c1 + s5*c0;
}

Mat4 Mat4::inverse() const {
    f32 a00 = at(0,0), a01 = at(0,1), a02 = at(0,2), a03 = at(0,3);
    f32 a10 = at(1,0), a11 = at(1,1), a12 = at(1,2), a13 = at(1,3);
    f32 a20 = at(2,0), a21 = at(2,1), a22 = at(2,2), a23 = at(2,3);
    f32 a30 = at(3,0), a31 = at(3,1), a32 = at(3,2), a33 = at(3,3);

    f32 s0 = a00*a11 - a10*a01;
    f32 s1 = a00*a12 - a10*a02;
    f32 s2 = a00*a13 - a10*a03;
    f32 s3 = a01*a12 - a11*a02;
    f32 s4 = a01*a13 - a11*a03;
    f32 s5 = a02*a13 - a12*a03;

    f32 c5 = a22*a33 - a32*a23;
    f32 c4 = a21*a33 - a31*a23;
    f32 c3 = a21*a32 - a31*a22;
    f32 c2 = a20*a33 - a30*a23;
    f32 c1 = a20*a32 - a30*a22;
    f32 c0 = a20*a31 - a30*a21;

    f32 det = s0*c5 - s1*c4 + s2*c3 + s3*c2 - s4*c1 + s5*c0;
    if (std::abs(det) < 1e-12f) return identity();

    f32 inv = 1.0f / det;
    Mat4 r;
    r.at(0,0) = ( a11*c5 - a12*c4 + a13*c3) * inv;
    r.at(0,1) = (-a01*c5 + a02*c4 - a03*c3) * inv;
    r.at(0,2) = ( a31*s5 - a32*s4 + a33*s3) * inv;
    r.at(0,3) = (-a21*s5 + a22*s4 - a23*s3) * inv;

    r.at(1,0) = (-a10*c5 + a12*c2 - a13*c1) * inv;
    r.at(1,1) = ( a00*c5 - a02*c2 + a03*c1) * inv;
    r.at(1,2) = (-a30*s5 + a32*s2 - a33*s1) * inv;
    r.at(1,3) = ( a20*s5 - a22*s2 + a23*s1) * inv;

    r.at(2,0) = ( a10*c4 - a11*c2 + a13*c0) * inv;
    r.at(2,1) = (-a00*c4 + a01*c2 - a03*c0) * inv;
    r.at(2,2) = ( a30*s4 - a31*s2 + a33*s0) * inv;
    r.at(2,3) = (-a20*s4 + a21*s2 - a23*s0) * inv;

    r.at(3,0) = (-a10*c3 + a11*c1 - a12*c0) * inv;
    r.at(3,1) = ( a00*c3 - a01*c1 + a02*c0) * inv;
    r.at(3,2) = (-a30*s3 + a31*s1 - a32*s0) * inv;
    r.at(3,3) = ( a20*s3 - a21*s1 + a22*s0) * inv;
    return r;
}

Mat4 Mat4::transpose() const {
    Mat4 r;
    for (i32 row = 0; row < 4; ++row)
        for (i32 col = 0; col < 4; ++col)
            r.at(row, col) = at(col, row);
    return r;
}

} // namespace hola::algo
