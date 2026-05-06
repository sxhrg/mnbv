// hola/color/aces_transform.cpp - ACES类参考变换实现
#include "hola/color/aces_transform.h"

#include <cmath>
#include <algorithm>

namespace hola::color {

// ============================================================================
// Mat3x3
// ============================================================================

Mat3x3 Mat3x3::operator*(const Mat3x3& rhs) const {
    Mat3x3 r;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            r.data[i * 3 + j] =
                data[i * 3 + 0] * rhs.data[0 * 3 + j] +
                data[i * 3 + 1] * rhs.data[1 * 3 + j] +
                data[i * 3 + 2] * rhs.data[2 * 3 + j];
        }
    }
    return r;
}

void Mat3x3::mul_vec(f64 x, f64 y, f64 z, f64& ox, f64& oy, f64& oz) const {
    ox = data[0] * x + data[1] * y + data[2] * z;
    oy = data[3] * x + data[4] * y + data[5] * z;
    oz = data[6] * x + data[7] * y + data[8] * z;
}

Mat3x3 Mat3x3::transpose() const {
    return {
        data[0], data[3], data[6],
        data[1], data[4], data[7],
        data[2], data[5], data[8]
    };
}

f64 Mat3x3::determinant() const {
    return data[0] * (data[4] * data[8] - data[5] * data[7])
         - data[1] * (data[3] * data[8] - data[5] * data[6])
         + data[2] * (data[3] * data[7] - data[4] * data[6]);
}

Mat3x3 Mat3x3::inverse() const {
    f64 det = determinant();
    if (std::abs(det) < 1e-15) return identity();

    f64 inv_det = 1.0 / det;
    Mat3x3 r;
    r.data[0] = (data[4] * data[8] - data[5] * data[7]) * inv_det;
    r.data[1] = (data[2] * data[7] - data[1] * data[8]) * inv_det;
    r.data[2] = (data[1] * data[5] - data[2] * data[4]) * inv_det;
    r.data[3] = (data[5] * data[6] - data[3] * data[8]) * inv_det;
    r.data[4] = (data[0] * data[8] - data[2] * data[6]) * inv_det;
    r.data[5] = (data[2] * data[3] - data[0] * data[5]) * inv_det;
    r.data[6] = (data[3] * data[7] - data[4] * data[6]) * inv_det;
    r.data[7] = (data[1] * data[6] - data[0] * data[7]) * inv_det;
    r.data[8] = (data[0] * data[4] - data[1] * data[3]) * inv_det;
    return r;
}

Mat3x3 Mat3x3::identity() {
    return {1, 0, 0, 0, 1, 0, 0, 0, 1};
}

Mat3x3 Mat3x3::diagonal(f64 a, f64 b, f64 c) {
    return {a, 0, 0, 0, b, 0, 0, 0, c};
}

// ============================================================================
// RGB <-> XYZ 矩阵计算
// ============================================================================

Mat3x3 rgb_to_xyz_matrix(const CsPrimaries& p) {
    // 从CIE xy坐标计算XYZ三刺激值
    // X = x/y, Y = 1, Z = (1-x-y)/y
    f64 Xr = p.rx / p.ry, Yr = 1.0, Zr = (1.0 - p.rx - p.ry) / p.ry;
    f64 Xg = p.gx / p.gy, Yg = 1.0, Zg = (1.0 - p.gx - p.gy) / p.gy;
    f64 Xb = p.bx / p.by, Yb = 1.0, Zb = (1.0 - p.bx - p.by) / p.by;

    // 白点XYZ
    f64 Xw = p.wx / p.wy;
    f64 Yw = 1.0;
    f64 Zw = (1.0 - p.wx - p.wy) / p.wy;

    // 求解 S = [Sr, Sg, Sb] 使得 M * S = W
    // M = [[Xr, Xg, Xb], [Yr, Yg, Yb], [Zr, Zg, Zb]]
    Mat3x3 M(Xr, Xg, Xb,
             Yr, Yg, Yb,
             Zr, Zg, Zb);
    Mat3x3 Mi = M.inverse();

    f64 Sr, Sg, Sb;
    Mi.mul_vec(Xw, Yw, Zw, Sr, Sg, Sb);

    // RGB->XYZ = M * diag(S)
    return {
        Sr * Xr, Sg * Xg, Sb * Xb,
        Sr * Yr, Sg * Yg, Sb * Yb,
        Sr * Zr, Sg * Zg, Sb * Zb
    };
}

Mat3x3 xyz_to_rgb_matrix(const CsPrimaries& p) {
    return rgb_to_xyz_matrix(p).inverse();
}

// ============================================================================
// Bradford 色适应
// ============================================================================

// Bradford矩阵 (XYZ -> LMS cone response)
static const Mat3x3 bradford_m(
     0.8951,  0.2664, -0.1614,
    -0.7502,  1.7135,  0.0367,
     0.0389, -0.0685,  1.0296
);

static const Mat3x3 bradford_m_inv(
     0.9869929, -0.1470543,  0.1599627,
     0.4323053,  0.5183603,  0.0492912,
    -0.0085287,  0.0400428,  0.9684867
);

Mat3x3 chromatic_adapt(const CsPrimaries& src, const CsPrimaries& dst) {
    // 源白点和目标白点的XYZ
    f64 src_X = src.wx / src.wy;
    f64 src_Y = 1.0;
    f64 src_Z = (1.0 - src.wx - src.wy) / src.wy;

    f64 dst_X = dst.wx / dst.wy;
    f64 dst_Y = 1.0;
    f64 dst_Z = (1.0 - dst.wx - dst.wy) / dst.wy;

    // 转换到LMS
    f64 src_L, src_M, src_S;
    bradford_m.mul_vec(src_X, src_Y, src_Z, src_L, src_M, src_S);

    f64 dst_L, dst_M, dst_S;
    bradford_m.mul_vec(dst_X, dst_Y, dst_Z, dst_L, dst_M, dst_S);

    // 缩放矩阵
    Mat3x3 scale = Mat3x3::diagonal(
        dst_L / src_L,
        dst_M / src_M,
        dst_S / src_S
    );

    // M_adapt = M_inv * scale * M
    return bradford_m_inv * scale * bradford_m;
}

// ============================================================================
// 传递函数
// ============================================================================

// ARRI LogC (EI 800) 常量
static constexpr f64 LOGC_CUT   = 0.010591;
static constexpr f64 LOGC_A     = 5.555556;
static constexpr f64 LOGC_B     = 0.052272;
static constexpr f64 LOGC_C     = 0.247190;
static constexpr f64 LOGC_D     = 0.385537;
static constexpr f64 LOGC_E     = 5.367655;
static constexpr f64 LOGC_F     = 0.092809;

// Sony S-Log3 常量
static constexpr f64 SLOG3_A    = 0.432699;
static constexpr f64 SLOG3_B    = 0.01125;
static constexpr f64 SLOG3_C    = 0.0105;
static constexpr f64 SLOG3_D    = 0.616596;
static constexpr f64 SLOG3_E    = 0.03;
static constexpr f64 SLOG3_F    = 155.0 / 1023.0;

// Panasonic V-Log 常量
static constexpr f64 VLOG_CUT   = 0.01;
static constexpr f64 VLOG_B     = 0.00873;
static constexpr f64 VLOG_C     = 0.241514;
static constexpr f64 VLOG_D     = 0.598206;

f64 transfer_to_linear(f64 v, TransferFunction tf) {
    switch (tf) {
    case TransferFunction::Linear:
        return v;

    case TransferFunction::sRGB:
        if (v <= 0.04045)
            return v / 12.92;
        return std::pow((v + 0.055) / 1.055, 2.4);

    case TransferFunction::Gamma22:
        return std::pow(std::max(v, 0.0), 2.2);

    case TransferFunction::Gamma26:
        return std::pow(std::max(v, 0.0), 2.6);

    case TransferFunction::PQ: {
        f64 Np = std::pow(std::max(v, 0.0), 1.0 / 78.84375);
        f64 num = std::max(Np - 0.8359375, 0.0);
        f64 den = 18.8515625 - 18.6875 * Np;
        if (den <= 0.0) return 0.0;
        return std::pow(num / den, 1.0 / 0.1593017578125);
    }

    case TransferFunction::HLG:
        if (v <= 0.5)
            return (v * v) / 3.0;
        return (std::exp((v - 0.55991073) / 0.17883277) + 0.28466892) / 12.0;

    case TransferFunction::Log:
        // 默认使用ARRI LogC解码
        if (v <= LOGC_E * LOGC_CUT + LOGC_F)
            return (v - LOGC_F) / LOGC_E;
        return (std::pow(10.0, (v - LOGC_D) / LOGC_C) - LOGC_B) / LOGC_A;

    default:
        return v;
    }
}

f64 linear_to_transfer(f64 v, TransferFunction tf) {
    switch (tf) {
    case TransferFunction::Linear:
        return v;

    case TransferFunction::sRGB:
        if (v <= 0.0031308)
            return v * 12.92;
        return 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;

    case TransferFunction::Gamma22:
        return std::pow(std::max(v, 0.0), 1.0 / 2.2);

    case TransferFunction::Gamma26:
        return std::pow(std::max(v, 0.0), 1.0 / 2.6);

    case TransferFunction::PQ: {
        f64 Ym = std::pow(std::max(v, 0.0), 0.1593017578125);
        f64 num = 0.8359375 + 18.8515625 * Ym;
        f64 den = 1.0 + 18.6875 * Ym;
        return std::pow(num / den, 78.84375);
    }

    case TransferFunction::HLG:
        if (v <= 1.0 / 12.0)
            return std::sqrt(3.0 * v);
        return 0.17883277 * std::log(12.0 * v - 0.28466892) + 0.55991073;

    case TransferFunction::Log:
        // ARRI LogC编码
        if (v <= LOGC_CUT)
            return LOGC_E * v + LOGC_F;
        return LOGC_C * std::log10(LOGC_A * v + LOGC_B) + LOGC_D;

    default:
        return v;
    }
}

// ============================================================================
// 完整色彩空间转换
// ============================================================================

void convert_rgb(f64 r, f64 g, f64 b,
                 const ColorSpaceInfo& src, const ColorSpaceInfo& dst,
                 f64& out_r, f64& out_g, f64& out_b) {
    // 1. 源传递函数 -> 线性
    f64 lr = transfer_to_linear(r, src.transfer);
    f64 lg = transfer_to_linear(g, src.transfer);
    f64 lb = transfer_to_linear(b, src.transfer);

    // 2. 源线性RGB -> XYZ
    Mat3x3 src_to_xyz = rgb_to_xyz_matrix(src.primaries);
    f64 X, Y, Z;
    src_to_xyz.mul_vec(lr, lg, lb, X, Y, Z);

    // 3. 色适应（如果白点不同）
    f64 dwx = src.primaries.wx - dst.primaries.wx;
    f64 dwy = src.primaries.wy - dst.primaries.wy;
    if (dwx * dwx + dwy * dwy > 1e-10) {
        Mat3x3 adapt = chromatic_adapt(src.primaries, dst.primaries);
        f64 aX, aY, aZ;
        adapt.mul_vec(X, Y, Z, aX, aY, aZ);
        X = aX; Y = aY; Z = aZ;
    }

    // 4. XYZ -> 目标线性RGB
    Mat3x3 xyz_to_dst = xyz_to_rgb_matrix(dst.primaries);
    f64 dr, dg, db;
    xyz_to_dst.mul_vec(X, Y, Z, dr, dg, db);

    // 5. 线性 -> 目标传递函数
    out_r = linear_to_transfer(dr, dst.transfer);
    out_g = linear_to_transfer(dg, dst.transfer);
    out_b = linear_to_transfer(db, dst.transfer);
}

} // namespace hola::color
