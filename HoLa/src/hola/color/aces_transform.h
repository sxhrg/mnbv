// hola/color/aces_transform.h - ACES类参考变换
// 家族10 色彩科学库 - 组件B
#pragma once

#include "hola/core/types.h"
#include "hola/color/color_space_registry.h"

#include <array>

namespace hola::color {

// 3x3矩阵（行优先 f64[9]）
struct Mat3x3 {
    f64 data[9] = {};

    constexpr Mat3x3() = default;
    constexpr Mat3x3(f64 m00, f64 m01, f64 m02,
                     f64 m10, f64 m11, f64 m12,
                     f64 m20, f64 m21, f64 m22)
        : data{m00, m01, m02, m10, m11, m12, m20, m21, m22} {}

    // 元素访问 (row, col)
    f64& operator()(int r, int c) { return data[r * 3 + c]; }
    const f64& operator()(int r, int c) const { return data[r * 3 + c]; }

    // 矩阵乘法
    Mat3x3 operator*(const Mat3x3& rhs) const;

    // 矩阵 * 向量 (RGB)
    void mul_vec(f64 x, f64 y, f64 z, f64& ox, f64& oy, f64& oz) const;

    // 转置
    Mat3x3 transpose() const;

    // 逆矩阵 (Cramer法则)
    Mat3x3 inverse() const;

    // 行列式
    f64 determinant() const;

    // 静态工厂
    static Mat3x3 identity();
    static Mat3x3 diagonal(f64 a, f64 b, f64 c);
};

// 从原色计算 RGB->XYZ 矩阵
Mat3x3 rgb_to_xyz_matrix(const CsPrimaries& p);

// XYZ->RGB 矩阵
Mat3x3 xyz_to_rgb_matrix(const CsPrimaries& p);

// Bradford 色适应矩阵
Mat3x3 chromatic_adapt(const CsPrimaries& src, const CsPrimaries& dst);

// 传递函数转线性
f64 transfer_to_linear(f64 v, TransferFunction tf);

// 线性转传递函数
f64 linear_to_transfer(f64 v, TransferFunction tf);

// 完整色彩空间转换
void convert_rgb(f64 r, f64 g, f64 b,
                 const ColorSpaceInfo& src, const ColorSpaceInfo& dst,
                 f64& out_r, f64& out_g, f64& out_b);

} // namespace hola::color
