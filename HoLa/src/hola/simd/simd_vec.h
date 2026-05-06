// hola/simd/simd_vec.h - SIMD向量抽象（标量回退实现）
#pragma once

#include "hola/core/types.h"

#include <cmath>
#include <algorithm>

namespace hola::simd {

// ============================================================
// SimdVec4f — 4xf32向量
// ============================================================

struct SimdVec4f {
    f32 v[4];

    SimdVec4f() : v{0.0f, 0.0f, 0.0f, 0.0f} {}
    explicit SimdVec4f(f32 s) : v{s, s, s, s} {}
    SimdVec4f(f32 x, f32 y, f32 z, f32 w) : v{x, y, z, w} {}

    // 元素访问
    f32  operator[](i32 i) const { return v[i]; }
    f32& operator[](i32 i)       { return v[i]; }

    // 向量 + 向量
    SimdVec4f operator+(const SimdVec4f& o) const {
        return {v[0]+o.v[0], v[1]+o.v[1], v[2]+o.v[2], v[3]+o.v[3]};
    }
    SimdVec4f operator-(const SimdVec4f& o) const {
        return {v[0]-o.v[0], v[1]-o.v[1], v[2]-o.v[2], v[3]-o.v[3]};
    }
    SimdVec4f operator*(const SimdVec4f& o) const {
        return {v[0]*o.v[0], v[1]*o.v[1], v[2]*o.v[2], v[3]*o.v[3]};
    }
    SimdVec4f operator/(const SimdVec4f& o) const {
        return {v[0]/o.v[0], v[1]/o.v[1], v[2]/o.v[2], v[3]/o.v[3]};
    }

    // 向量 op 标量
    SimdVec4f operator+(f32 s) const { return {v[0]+s, v[1]+s, v[2]+s, v[3]+s}; }
    SimdVec4f operator-(f32 s) const { return {v[0]-s, v[1]-s, v[2]-s, v[3]-s}; }
    SimdVec4f operator*(f32 s) const { return {v[0]*s, v[1]*s, v[2]*s, v[3]*s}; }
    SimdVec4f operator/(f32 s) const { return {v[0]/s, v[1]/s, v[2]/s, v[3]/s}; }

    // 点积
    f32 dot(const SimdVec4f& o) const {
        return v[0]*o.v[0] + v[1]*o.v[1] + v[2]*o.v[2] + v[3]*o.v[3];
    }

    // 逐元素min/max
    SimdVec4f min(const SimdVec4f& o) const {
        return {std::min(v[0],o.v[0]), std::min(v[1],o.v[1]),
                std::min(v[2],o.v[2]), std::min(v[3],o.v[3])};
    }
    SimdVec4f max(const SimdVec4f& o) const {
        return {std::max(v[0],o.v[0]), std::max(v[1],o.v[1]),
                std::max(v[2],o.v[2]), std::max(v[3],o.v[3])};
    }

    // sqrt / abs
    SimdVec4f sqrt() const {
        return {std::sqrt(v[0]), std::sqrt(v[1]), std::sqrt(v[2]), std::sqrt(v[3])};
    }
    SimdVec4f abs() const {
        return {std::abs(v[0]), std::abs(v[1]), std::abs(v[2]), std::abs(v[3])};
    }

    // 水平求和
    f32 sum() const { return v[0] + v[1] + v[2] + v[3]; }

    // load / store
    static SimdVec4f load(const f32* ptr) {
        return {ptr[0], ptr[1], ptr[2], ptr[3]};
    }
    void store(f32* ptr) const {
        ptr[0] = v[0]; ptr[1] = v[1]; ptr[2] = v[2]; ptr[3] = v[3];
    }
};

// ============================================================
// SimdVec8f — 8xf32向量
// ============================================================

struct SimdVec8f {
    f32 v[8];

    SimdVec8f() : v{0,0,0,0,0,0,0,0} {}
    explicit SimdVec8f(f32 s) : v{s,s,s,s,s,s,s,s} {}
    SimdVec8f(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f, f32 g, f32 h)
        : v{a,b,c,d,e,f,g,h} {}

    f32  operator[](i32 i) const { return v[i]; }
    f32& operator[](i32 i)       { return v[i]; }

    SimdVec8f operator+(const SimdVec8f& o) const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = v[i] + o.v[i];
        return r;
    }
    SimdVec8f operator-(const SimdVec8f& o) const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = v[i] - o.v[i];
        return r;
    }
    SimdVec8f operator*(const SimdVec8f& o) const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = v[i] * o.v[i];
        return r;
    }
    SimdVec8f operator/(const SimdVec8f& o) const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = v[i] / o.v[i];
        return r;
    }

    SimdVec8f operator+(f32 s) const { SimdVec8f r; for (i32 i=0;i<8;++i) r.v[i]=v[i]+s; return r; }
    SimdVec8f operator-(f32 s) const { SimdVec8f r; for (i32 i=0;i<8;++i) r.v[i]=v[i]-s; return r; }
    SimdVec8f operator*(f32 s) const { SimdVec8f r; for (i32 i=0;i<8;++i) r.v[i]=v[i]*s; return r; }
    SimdVec8f operator/(f32 s) const { SimdVec8f r; for (i32 i=0;i<8;++i) r.v[i]=v[i]/s; return r; }

    f32 dot(const SimdVec8f& o) const {
        f32 s = 0;
        for (i32 i = 0; i < 8; ++i) s += v[i] * o.v[i];
        return s;
    }

    SimdVec8f min(const SimdVec8f& o) const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = std::min(v[i], o.v[i]);
        return r;
    }
    SimdVec8f max(const SimdVec8f& o) const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = std::max(v[i], o.v[i]);
        return r;
    }

    SimdVec8f sqrt() const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = std::sqrt(v[i]);
        return r;
    }
    SimdVec8f abs() const {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = std::abs(v[i]);
        return r;
    }

    f32 sum() const {
        f32 s = 0;
        for (i32 i = 0; i < 8; ++i) s += v[i];
        return s;
    }

    static SimdVec8f load(const f32* ptr) {
        SimdVec8f r;
        for (i32 i = 0; i < 8; ++i) r.v[i] = ptr[i];
        return r;
    }
    void store(f32* ptr) const {
        for (i32 i = 0; i < 8; ++i) ptr[i] = v[i];
    }
};

// ============================================================
// 数组操作（标量回退）
// ============================================================

inline void simd_add_array(const f32* a, const f32* b, f32* out, i32 count) {
    for (i32 i = 0; i < count; ++i) {
        out[i] = a[i] + b[i];
    }
}

inline void simd_mul_array(const f32* a, const f32* b, f32* out, i32 count) {
    for (i32 i = 0; i < count; ++i) {
        out[i] = a[i] * b[i];
    }
}

inline f32 simd_dot_array(const f32* a, const f32* b, i32 count) {
    f32 s = 0.0f;
    for (i32 i = 0; i < count; ++i) {
        s += a[i] * b[i];
    }
    return s;
}

} // namespace hola::simd
