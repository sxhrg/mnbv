// tests/test_colorscience.cpp - Color Science Library tests
#include "test_framework.h"
#include "hola/colorscience/transfer.h"
#include "hola/colorscience/gamut.h"
#include "hola/colorscience/lut.h"
#include "hola/core/types.h"
#include "hola/core/status.h"

#include <cmath>
#include <filesystem>
#include <string>

using namespace hola;
using namespace hola::color;

// ============================================================
// Transfer function tests
// ============================================================

TEST(colorscience_transfer_linear_identity) {
    for (f32 v : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        ASSERT_NEAR(apply_oetf(v, TransferFunction::Linear), v, 1e-6f);
        ASSERT_NEAR(apply_eotf(v, TransferFunction::Linear), v, 1e-6f);
    }
    return true;
}

TEST(colorscience_transfer_srgb_roundtrip) {
    for (f32 v : {0.0f, 0.001f, 0.01f, 0.1f, 0.5f, 0.9f, 1.0f}) {
        f32 encoded = apply_oetf(v, TransferFunction::sRGB);
        f32 decoded = apply_eotf(encoded, TransferFunction::sRGB);
        ASSERT_NEAR(v, decoded, 1e-5f);
    }
    return true;
}

TEST(colorscience_transfer_gamma22_roundtrip) {
    for (f32 v : {0.0f, 0.1f, 0.5f, 0.9f, 1.0f}) {
        f32 encoded = apply_oetf(v, TransferFunction::Gamma22);
        f32 decoded = apply_eotf(encoded, TransferFunction::Gamma22);
        ASSERT_NEAR(v, decoded, 1e-5f);
    }
    return true;
}

TEST(colorscience_transfer_pq_roundtrip) {
    for (f32 v : {0.0f, 0.001f, 0.01f, 0.1f, 0.5f, 1.0f}) {
        f32 encoded = apply_oetf(v, TransferFunction::PQ);
        f32 decoded = apply_eotf(encoded, TransferFunction::PQ);
        ASSERT_NEAR(v, decoded, 1e-4f);
    }
    return true;
}

TEST(colorscience_transfer_hlg_roundtrip) {
    for (f32 v : {0.0f, 0.01f, 0.05f, 0.1f, 0.5f, 1.0f}) {
        f32 encoded = apply_oetf(v, TransferFunction::HLG);
        f32 decoded = apply_eotf(encoded, TransferFunction::HLG);
        ASSERT_NEAR(v, decoded, 1e-4f);
    }
    return true;
}

TEST(colorscience_transfer_batch_roundtrip) {
    f32 data[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    f32 orig[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    apply_oetf_batch(data, 5, TransferFunction::sRGB);
    apply_eotf_batch(data, 5, TransferFunction::sRGB);
    for (int i = 0; i < 5; ++i)
        ASSERT_NEAR(data[i], orig[i], 1e-5f);
    return true;
}

// ============================================================
// Gamut tests
// ============================================================

TEST(colorscience_gamut_identity_conversion) {
    f32 src[] = {0.5f, 0.3f, 0.8f};
    f32 dst[3];
    convert_rgb(src, dst, 1, ColorSpace::sRGB, ColorSpace::sRGB);
    ASSERT_NEAR(dst[0], 0.5f, 1e-4f);
    ASSERT_NEAR(dst[1], 0.3f, 1e-4f);
    ASSERT_NEAR(dst[2], 0.8f, 1e-4f);
    return true;
}

TEST(colorscience_gamut_srgb_to_rec2020) {
    // Pure sRGB red (1,0,0) in Rec2020 should have reduced red
    f32 src[] = {1.0f, 0.0f, 0.0f};
    f32 dst[3];
    convert_rgb(src, dst, 1, ColorSpace::sRGB, ColorSpace::Rec2020);
    ASSERT_TRUE(dst[0] > 0.4f && dst[0] < 1.0f);
    ASSERT_TRUE(dst[1] > -0.1f && dst[1] < 0.3f);
    ASSERT_TRUE(dst[2] > -0.1f && dst[2] < 0.1f);
    return true;
}

TEST(colorscience_gamut_srgb_rec709_same_primaries) {
    const Primaries& sp = get_primaries(ColorSpace::sRGB);
    const Primaries& rp = get_primaries(ColorSpace::Rec709);
    ASSERT_NEAR(sp.red.x, rp.red.x, 1e-6f);
    ASSERT_NEAR(sp.red.y, rp.red.y, 1e-6f);
    ASSERT_NEAR(sp.white.x, rp.white.x, 1e-6f);
    ASSERT_NEAR(sp.white.y, rp.white.y, 1e-6f);
    return true;
}

TEST(colorscience_gamut_acescg_to_srgb_white) {
    f32 src[] = {1.0f, 1.0f, 1.0f};
    f32 dst[3];
    convert_rgb(src, dst, 1, ColorSpace::ACEScg, ColorSpace::sRGB);
    ASSERT_NEAR(dst[0], 1.0f, 0.05f);
    ASSERT_NEAR(dst[1], 1.0f, 0.05f);
    ASSERT_NEAR(dst[2], 1.0f, 0.05f);
    return true;
}

TEST(colorscience_gamut_roundtrip) {
    f32 src[] = {0.4f, 0.6f, 0.2f};
    f32 mid[3], dst[3];
    convert_rgb(src, mid, 1, ColorSpace::sRGB, ColorSpace::Rec2020);
    convert_rgb(mid, dst, 1, ColorSpace::Rec2020, ColorSpace::sRGB);
    ASSERT_NEAR(dst[0], src[0], 1e-3f);
    ASSERT_NEAR(dst[1], src[1], 1e-3f);
    ASSERT_NEAR(dst[2], src[2], 1e-3f);
    return true;
}

TEST(colorscience_bradford_d65_identity) {
    algo::Vec2 d65{0.3127f, 0.3290f};
    algo::Mat3 m = bradford_adaptation(d65, d65);
    algo::Mat3 id = algo::Mat3::identity();
    for (int i = 0; i < 9; ++i)
        ASSERT_NEAR(m.m[i], id.m[i], 1e-4f);
    return true;
}

// ============================================================
// Lut1D tests
// ============================================================

TEST(colorscience_lut1d_identity) {
    auto result = Lut1D::create(256);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    for (f32 v : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        ASSERT_NEAR(lut.apply(v, 0), v, 1e-3f);
        ASSERT_NEAR(lut.apply(v, 1), v, 1e-3f);
        ASSERT_NEAR(lut.apply(v, 2), v, 1e-3f);
    }
    return true;
}

TEST(colorscience_lut1d_custom_inversion) {
    auto result = Lut1D::create(2);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    // Inversion LUT: 0->1, 1->0
    lut.channel(0)[0] = 1.0f; lut.channel(0)[1] = 0.0f;
    lut.channel(1)[0] = 1.0f; lut.channel(1)[1] = 0.0f;
    lut.channel(2)[0] = 1.0f; lut.channel(2)[1] = 0.0f;
    ASSERT_NEAR(lut.apply(0.0f, 0), 1.0f, 1e-5f);
    ASSERT_NEAR(lut.apply(1.0f, 0), 0.0f, 1e-5f);
    ASSERT_NEAR(lut.apply(0.5f, 0), 0.5f, 1e-5f);
    return true;
}

TEST(colorscience_lut1d_interpolation) {
    auto result = Lut1D::create(3);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    // Identity for 3 entries: [0.0, 0.5, 1.0]
    ASSERT_NEAR(lut.apply(0.25f, 0), 0.25f, 1e-4f);
    ASSERT_NEAR(lut.apply(0.75f, 0), 0.75f, 1e-4f);
    return true;
}

TEST(colorscience_lut1d_buffer) {
    auto result = Lut1D::create(256);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    f32 pixels[] = {0.2f, 0.4f, 0.6f, 1.0f, 0.8f, 0.1f, 0.3f, 1.0f};
    f32 orig[]   = {0.2f, 0.4f, 0.6f, 1.0f, 0.8f, 0.1f, 0.3f, 1.0f};
    lut.apply_buffer(pixels, 2, 4);
    for (int i = 0; i < 8; ++i)
        ASSERT_NEAR(pixels[i], orig[i], 1e-3f);
    return true;
}

// ============================================================
// Lut3D tests
// ============================================================

TEST(colorscience_lut3d_identity) {
    auto result = Lut3D::create(17);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    f32 r = 0.3f, g = 0.6f, b = 0.9f;
    lut.apply_rgb(r, g, b);
    ASSERT_NEAR(r, 0.3f, 1e-3f);
    ASSERT_NEAR(g, 0.6f, 1e-3f);
    ASSERT_NEAR(b, 0.9f, 1e-3f);
    return true;
}

TEST(colorscience_lut3d_set_get) {
    auto result = Lut3D::create(4);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    lut.set(1, 2, 3, 0.11f, 0.22f, 0.33f);
    f32 r, g, b;
    lut.get(1, 2, 3, r, g, b);
    ASSERT_NEAR(r, 0.11f, 1e-6f);
    ASSERT_NEAR(g, 0.22f, 1e-6f);
    ASSERT_NEAR(b, 0.33f, 1e-6f);
    return true;
}

TEST(colorscience_lut3d_trilinear) {
    auto result = Lut3D::create(2);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    f32 r = 0.5f, g = 0.5f, b = 0.5f;
    lut.apply_rgb(r, g, b);
    ASSERT_NEAR(r, 0.5f, 1e-3f);
    ASSERT_NEAR(g, 0.5f, 1e-3f);
    ASSERT_NEAR(b, 0.5f, 1e-3f);
    return true;
}

TEST(colorscience_lut3d_cube_roundtrip) {
    auto result = Lut3D::create(5);
    ASSERT_TRUE(result.ok());
    auto lut = std::move(result.value());
    lut.set(1, 2, 3, 0.12f, 0.34f, 0.56f);
    lut.set(0, 0, 0, 0.01f, 0.02f, 0.03f);

    std::string path = "test_lut3d_roundtrip.cube";
    auto save_res = lut.save_cube(path);
    ASSERT_TRUE(save_res.ok());

    auto load_res = Lut3D::load_cube(path);
    ASSERT_TRUE(load_res.ok());
    auto loaded = std::move(load_res.value());
    ASSERT_EQ(loaded.size(), 5);

    f32 r, g, b;
    loaded.get(1, 2, 3, r, g, b);
    ASSERT_NEAR(r, 0.12f, 1e-3f);
    ASSERT_NEAR(g, 0.34f, 1e-3f);
    ASSERT_NEAR(b, 0.56f, 1e-3f);

    loaded.get(0, 0, 0, r, g, b);
    ASSERT_NEAR(r, 0.01f, 1e-3f);
    ASSERT_NEAR(g, 0.02f, 1e-3f);
    ASSERT_NEAR(b, 0.03f, 1e-3f);

    std::filesystem::remove(path);
    return true;
}

TEST(colorscience_lut3d_invalid_size) {
    auto r1 = Lut3D::create(1);
    ASSERT_TRUE(!r1.ok());
    auto r2 = Lut3D::create(300);
    ASSERT_TRUE(!r2.ok());
    return true;
}
