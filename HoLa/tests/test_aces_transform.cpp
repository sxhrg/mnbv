// tests/test_aces_transform.cpp - ACES类参考变换测试
#include "test_framework.h"
#include "hola/color/aces_transform.h"
#include "hola/color/color_space_registry.h"

using namespace hola;
using namespace hola::color;

// ============================================================================
// Mat3x3 运算
// ============================================================================

TEST(mat3x3_identity) {
    auto I = Mat3x3::identity();
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            ASSERT_NEAR(I(i, j), (i == j) ? 1.0 : 0.0, 1e-15);
    return true;
}

TEST(mat3x3_multiply_identity) {
    auto I = Mat3x3::identity();
    auto R = I * I;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            ASSERT_NEAR(R(i, j), (i == j) ? 1.0 : 0.0, 1e-15);
    return true;
}

TEST(mat3x3_mul_vec) {
    auto I = Mat3x3::identity();
    f64 ox, oy, oz;
    I.mul_vec(1.0, 2.0, 3.0, ox, oy, oz);
    ASSERT_NEAR(ox, 1.0, 1e-15);
    ASSERT_NEAR(oy, 2.0, 1e-15);
    ASSERT_NEAR(oz, 3.0, 1e-15);
    return true;
}

TEST(mat3x3_transpose) {
    Mat3x3 A(1, 2, 3, 4, 5, 6, 7, 8, 9);
    auto T = A.transpose();
    ASSERT_NEAR(T(0, 0), 1.0, 1e-15);
    ASSERT_NEAR(T(0, 1), 4.0, 1e-15);
    ASSERT_NEAR(T(0, 2), 7.0, 1e-15);
    ASSERT_NEAR(T(1, 0), 2.0, 1e-15);
    ASSERT_NEAR(T(1, 1), 5.0, 1e-15);
    ASSERT_NEAR(T(2, 2), 9.0, 1e-15);
    return true;
}

TEST(mat3x3_inverse) {
    Mat3x3 A(2, 1, 0, 0, 3, 1, 0, 0, 4);
    auto Ai = A.inverse();
    auto I = A * Ai;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            ASSERT_NEAR(I(i, j), (i == j) ? 1.0 : 0.0, 1e-10);
    return true;
}

TEST(mat3x3_determinant) {
    auto I = Mat3x3::identity();
    ASSERT_NEAR(I.determinant(), 1.0, 1e-15);

    Mat3x3 A(2, 0, 0, 0, 3, 0, 0, 0, 4);
    ASSERT_NEAR(A.determinant(), 24.0, 1e-12);
    return true;
}

TEST(mat3x3_diagonal) {
    auto D = Mat3x3::diagonal(2.0, 3.0, 4.0);
    ASSERT_NEAR(D(0, 0), 2.0, 1e-15);
    ASSERT_NEAR(D(1, 1), 3.0, 1e-15);
    ASSERT_NEAR(D(2, 2), 4.0, 1e-15);
    ASSERT_NEAR(D(0, 1), 0.0, 1e-15);
    return true;
}

TEST(mat3x3_multiply_general) {
    Mat3x3 A(1, 2, 3, 4, 5, 6, 7, 8, 9);
    auto D = Mat3x3::diagonal(2.0, 1.0, 0.5);
    auto R = A * D;
    ASSERT_NEAR(R(0, 0), 2.0, 1e-12);
    ASSERT_NEAR(R(0, 1), 2.0, 1e-12);
    ASSERT_NEAR(R(0, 2), 1.5, 1e-12);
    ASSERT_NEAR(R(1, 0), 8.0, 1e-12);
    ASSERT_NEAR(R(1, 1), 5.0, 1e-12);
    ASSERT_NEAR(R(1, 2), 3.0, 1e-12);
    return true;
}

// ============================================================================
// RGB <-> XYZ 往返
// ============================================================================

TEST(aces_rgb_xyz_roundtrip_srgb) {
    Mat3x3 to_xyz = rgb_to_xyz_matrix(primaries_srgb);
    Mat3x3 to_rgb = xyz_to_rgb_matrix(primaries_srgb);

    f64 r = 0.5, g = 0.3, b = 0.8;
    f64 X, Y, Z;
    to_xyz.mul_vec(r, g, b, X, Y, Z);

    f64 rr, gg, bb;
    to_rgb.mul_vec(X, Y, Z, rr, gg, bb);

    ASSERT_NEAR(rr, r, 1e-10);
    ASSERT_NEAR(gg, g, 1e-10);
    ASSERT_NEAR(bb, b, 1e-10);
    return true;
}

TEST(aces_rgb_xyz_roundtrip_rec2020) {
    Mat3x3 to_xyz = rgb_to_xyz_matrix(primaries_rec2020);
    Mat3x3 to_rgb = xyz_to_rgb_matrix(primaries_rec2020);

    f64 r = 0.2, g = 0.7, b = 0.1;
    f64 X, Y, Z;
    to_xyz.mul_vec(r, g, b, X, Y, Z);

    f64 rr, gg, bb;
    to_rgb.mul_vec(X, Y, Z, rr, gg, bb);

    ASSERT_NEAR(rr, r, 1e-10);
    ASSERT_NEAR(gg, g, 1e-10);
    ASSERT_NEAR(bb, b, 1e-10);
    return true;
}

TEST(aces_rgb_xyz_roundtrip_aces) {
    Mat3x3 to_xyz = rgb_to_xyz_matrix(primaries_aces);
    Mat3x3 to_rgb = xyz_to_rgb_matrix(primaries_aces);

    f64 r = 0.4, g = 0.5, b = 0.6;
    f64 X, Y, Z;
    to_xyz.mul_vec(r, g, b, X, Y, Z);

    f64 rr, gg, bb;
    to_rgb.mul_vec(X, Y, Z, rr, gg, bb);

    ASSERT_NEAR(rr, r, 1e-10);
    ASSERT_NEAR(gg, g, 1e-10);
    ASSERT_NEAR(bb, b, 1e-10);
    return true;
}

// sRGB白点 (1,1,1) -> XYZ 应接近 D65
TEST(aces_srgb_white_to_xyz) {
    Mat3x3 to_xyz = rgb_to_xyz_matrix(primaries_srgb);
    f64 X, Y, Z;
    to_xyz.mul_vec(1.0, 1.0, 1.0, X, Y, Z);

    // D65白点: x=0.3127, y=0.3290 => X/Y = x/y, Z/Y = (1-x-y)/y
    // Y should be ~1.0
    ASSERT_NEAR(Y, 1.0, 1e-6);
    // X/Y ≈ 0.3127/0.3290 ≈ 0.9505
    ASSERT_NEAR(X / Y, 0.3127 / 0.3290, 1e-3);
    return true;
}

// ============================================================================
// 传递函数往返
// ============================================================================

TEST(aces_tf_srgb_roundtrip) {
    for (f64 v = 0.0; v <= 1.0; v += 0.05) {
        f64 lin = transfer_to_linear(v, TransferFunction::sRGB);
        f64 back = linear_to_transfer(lin, TransferFunction::sRGB);
        ASSERT_NEAR(back, v, 1e-10);
    }
    return true;
}

TEST(aces_tf_gamma22_roundtrip) {
    for (f64 v = 0.01; v <= 1.0; v += 0.05) {
        f64 lin = transfer_to_linear(v, TransferFunction::Gamma22);
        f64 back = linear_to_transfer(lin, TransferFunction::Gamma22);
        ASSERT_NEAR(back, v, 1e-10);
    }
    return true;
}

TEST(aces_tf_gamma26_roundtrip) {
    for (f64 v = 0.01; v <= 1.0; v += 0.05) {
        f64 lin = transfer_to_linear(v, TransferFunction::Gamma26);
        f64 back = linear_to_transfer(lin, TransferFunction::Gamma26);
        ASSERT_NEAR(back, v, 1e-10);
    }
    return true;
}

TEST(aces_tf_pq_roundtrip) {
    for (f64 v = 0.01; v <= 1.0; v += 0.05) {
        f64 lin = transfer_to_linear(v, TransferFunction::PQ);
        f64 back = linear_to_transfer(lin, TransferFunction::PQ);
        ASSERT_NEAR(back, v, 1e-8);
    }
    return true;
}

TEST(aces_tf_hlg_roundtrip) {
    for (f64 v = 0.01; v <= 1.0; v += 0.05) {
        f64 lin = transfer_to_linear(v, TransferFunction::HLG);
        f64 back = linear_to_transfer(lin, TransferFunction::HLG);
        ASSERT_NEAR(back, v, 1e-10);
    }
    return true;
}

TEST(aces_tf_log_roundtrip) {
    for (f64 v = 0.1; v <= 0.9; v += 0.05) {
        f64 lin = transfer_to_linear(v, TransferFunction::Log);
        f64 back = linear_to_transfer(lin, TransferFunction::Log);
        ASSERT_NEAR(back, v, 1e-8);
    }
    return true;
}

TEST(aces_tf_linear_passthrough) {
    f64 v = 0.42;
    ASSERT_NEAR(transfer_to_linear(v, TransferFunction::Linear), v, 1e-15);
    ASSERT_NEAR(linear_to_transfer(v, TransferFunction::Linear), v, 1e-15);
    return true;
}

// ============================================================================
// sRGB <-> ACEScg 转换验证
// ============================================================================

TEST(aces_srgb_to_acescg_roundtrip) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* srgb = reg.find(ColorSpace::sRGB);
    auto* acescg = reg.find(ColorSpace::ACEScg);
    ASSERT_TRUE(srgb != nullptr);
    ASSERT_TRUE(acescg != nullptr);

    f64 r = 0.5, g = 0.3, b = 0.8;
    f64 ar, ag, ab;
    convert_rgb(r, g, b, *srgb, *acescg, ar, ag, ab);

    f64 rr, gg, bb;
    convert_rgb(ar, ag, ab, *acescg, *srgb, rr, gg, bb);

    ASSERT_NEAR(rr, r, 1e-6);
    ASSERT_NEAR(gg, g, 1e-6);
    ASSERT_NEAR(bb, b, 1e-6);
    return true;
}

TEST(aces_srgb_to_acescg_white) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* srgb = reg.find(ColorSpace::sRGB);
    auto* acescg = reg.find(ColorSpace::ACEScg);

    // sRGB白 -> ACEScg 应接近 (1,1,1) 因为白点相近
    f64 ar, ag, ab;
    convert_rgb(1.0, 1.0, 1.0, *srgb, *acescg, ar, ag, ab);

    // ACEScg线性空间中白色应接近 (1,1,1)
    ASSERT_NEAR(ar, 1.0, 0.05);
    ASSERT_NEAR(ag, 1.0, 0.05);
    ASSERT_NEAR(ab, 1.0, 0.05);
    return true;
}

TEST(aces_chromatic_adapt_same_white) {
    // 相同白点的色适应应接近单位矩阵
    auto M = chromatic_adapt(primaries_srgb, primaries_srgb);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            ASSERT_NEAR(M(i, j), (i == j) ? 1.0 : 0.0, 1e-8);
    return true;
}

TEST(aces_convert_identity) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* srgb = reg.find(ColorSpace::sRGB);

    f64 r = 0.6, g = 0.4, b = 0.2;
    f64 or_, og, ob;
    convert_rgb(r, g, b, *srgb, *srgb, or_, og, ob);

    ASSERT_NEAR(or_, r, 1e-10);
    ASSERT_NEAR(og, g, 1e-10);
    ASSERT_NEAR(ob, b, 1e-10);
    return true;
}
