// tests/test_colorscience_deep.cpp - Deep Color Science tests (gamut_map, display, icc)
#include "test_framework.h"
#include "hola/colorscience/gamut_map.h"
#include "hola/colorscience/display.h"
#include "hola/colorscience/icc.h"
#include "hola/colorscience/gamut.h"
#include "hola/colorscience/convert.h"
#include "hola/colorscience/transfer.h"
#include "hola/core/types.h"
#include "hola/core/status.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace hola;
using namespace hola::color;

// ============================================================
// GamutMap tests
// ============================================================

TEST(colorscience_deep_gamut_map_in_gamut_unchanged) {
    f32 r = 0.5f, g = 0.3f, b = 0.8f;
    f32 or_ = r, og = g, ob = b;
    GamutMapParams params;
    params.method = GamutMapMethod::Clip;
    gamut_map_rgb(r, g, b, params);
    ASSERT_NEAR(r, or_, 1e-6f);
    ASSERT_NEAR(g, og, 1e-6f);
    ASSERT_NEAR(b, ob, 1e-6f);
    return true;
}

TEST(colorscience_deep_gamut_map_clip_out_of_gamut) {
    f32 r = 1.5f, g = -0.2f, b = 0.5f;
    GamutMapParams params;
    params.method = GamutMapMethod::Clip;
    gamut_map_rgb(r, g, b, params);
    ASSERT_NEAR(r, 1.0f, 1e-6f);
    ASSERT_NEAR(g, 0.0f, 1e-6f);
    ASSERT_NEAR(b, 0.5f, 1e-6f);
    return true;
}

TEST(colorscience_deep_gamut_map_compress_method) {
    f32 r = 1.1f, g = 0.5f, b = -0.1f;
    GamutMapParams params;
    params.method = GamutMapMethod::Compress;
    params.threshold = 0.8f;
    params.limit = 1.2f;
    gamut_map_rgb(r, g, b, params);
    // After compress, values should be in [0,1]
    ASSERT_TRUE(r >= 0.0f && r <= 1.0f);
    ASSERT_TRUE(g >= 0.0f && g <= 1.0f);
    ASSERT_TRUE(b >= 0.0f && b <= 1.0f);
    return true;
}

TEST(colorscience_deep_gamut_map_compress_preserves_in_gamut) {
    f32 r = 0.3f, g = 0.5f, b = 0.7f;
    f32 or_ = r, og = g, ob = b;
    GamutMapParams params;
    params.method = GamutMapMethod::Compress;
    gamut_map_rgb(r, g, b, params);
    // In-gamut values should be close to original (within threshold they are unchanged)
    ASSERT_NEAR(r, or_, 0.05f);
    ASSERT_NEAR(g, og, 0.05f);
    ASSERT_NEAR(b, ob, 0.05f);
    return true;
}

TEST(colorscience_deep_gamut_map_perceptual) {
    f32 r = 1.3f, g = -0.1f, b = 0.5f;
    GamutMapParams params;
    params.method = GamutMapMethod::Perceptual;
    gamut_map_rgb(r, g, b, params);
    ASSERT_TRUE(r >= 0.0f && r <= 1.0f);
    ASSERT_TRUE(g >= 0.0f && g <= 1.0f);
    ASSERT_TRUE(b >= 0.0f && b <= 1.0f);
    return true;
}

TEST(colorscience_deep_gamut_map_buffer) {
    f32 data[] = {1.5f, 0.5f, 0.5f, 0.3f, 0.3f, 0.3f};
    GamutMapParams params;
    params.method = GamutMapMethod::Clip;
    gamut_map_buffer(data, 2, 3, params);
    ASSERT_NEAR(data[0], 1.0f, 1e-6f);
    ASSERT_NEAR(data[1], 0.5f, 1e-6f);
    ASSERT_NEAR(data[3], 0.3f, 1e-6f);
    return true;
}

TEST(colorscience_deep_is_in_gamut) {
    ASSERT_TRUE(is_in_gamut(0.0f, 0.5f, 1.0f));
    ASSERT_TRUE(!is_in_gamut(1.1f, 0.5f, 0.5f));
    ASSERT_TRUE(!is_in_gamut(0.5f, -0.1f, 0.5f));
    return true;
}

TEST(colorscience_deep_gamut_coverage_same_space) {
    f32 cov = gamut_coverage(ColorSpace::sRGB, ColorSpace::sRGB);
    ASSERT_NEAR(cov, 1.0f, 1e-6f);
    return true;
}

TEST(colorscience_deep_gamut_coverage_srgb_in_rec2020) {
    // sRGB is a subset of Rec2020, so coverage should be 1.0
    f32 cov = gamut_coverage(ColorSpace::sRGB, ColorSpace::Rec2020);
    ASSERT_NEAR(cov, 1.0f, 0.01f);
    return true;
}

TEST(colorscience_deep_gamut_coverage_rec2020_in_srgb) {
    // Rec2020 is larger than sRGB, so coverage should be < 1.0
    f32 cov = gamut_coverage(ColorSpace::Rec2020, ColorSpace::sRGB);
    ASSERT_TRUE(cov < 1.0f);
    ASSERT_TRUE(cov > 0.2f); // but a significant portion still fits
    return true;
}

TEST(colorscience_deep_gamut_boundary_has_points) {
    GamutBoundary boundary = compute_gamut_boundary(ColorSpace::sRGB, 60);
    ASSERT_TRUE(!boundary.points.empty());
    ASSERT_TRUE(boundary.points.size() >= 60);
    // All points should be valid chromaticity coordinates
    for (const auto& [x, y] : boundary.points) {
        ASSERT_TRUE(x >= -0.1f && x <= 1.1f);
        ASSERT_TRUE(y >= -0.1f && y <= 1.1f);
    }
    return true;
}

// ============================================================
// DisplayManager tests
// ============================================================

TEST(colorscience_deep_display_register_builtins) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    mgr.register_builtins();
    auto names = mgr.profile_names();
    ASSERT_TRUE(names.size() >= 7);
    // Check some known names exist
    bool found_srgb = false, found_pq = false;
    for (const auto& n : names) {
        if (n == "SDR sRGB") found_srgb = true;
        if (n == "HDR PQ 1000 nit") found_pq = true;
    }
    ASSERT_TRUE(found_srgb);
    ASSERT_TRUE(found_pq);
    mgr.clear();
    return true;
}

TEST(colorscience_deep_display_set_active) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    mgr.register_builtins();
    mgr.set_active("HDR PQ 1000 nit");
    const auto& prof = mgr.active();
    ASSERT_TRUE(prof.name == "HDR PQ 1000 nit");
    ASSERT_TRUE(prof.is_hdr);
    ASSERT_NEAR(prof.peak_luminance, 1000.0f, 1e-3f);
    mgr.clear();
    return true;
}

TEST(colorscience_deep_display_active_default) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    const auto& prof = mgr.active();
    ASSERT_TRUE(prof.name == "SDR sRGB");
    ASSERT_TRUE(!prof.is_hdr);
    return true;
}

TEST(colorscience_deep_display_find) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    mgr.register_builtins();
    const auto* p = mgr.find("DCI-P3 D65");
    ASSERT_TRUE(p != nullptr);
    ASSERT_TRUE(p->color_space == ColorSpace::DCI_P3);
    const auto* missing = mgr.find("NonExistent");
    ASSERT_TRUE(missing == nullptr);
    mgr.clear();
    return true;
}

TEST(colorscience_deep_display_add_custom) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    DisplayProfile custom;
    custom.name = "My Monitor";
    custom.color_space = ColorSpace::DCI_P3;
    custom.peak_luminance = 350.0f;
    mgr.add_profile(custom);
    const auto* p = mgr.find("My Monitor");
    ASSERT_TRUE(p != nullptr);
    ASSERT_NEAR(p->peak_luminance, 350.0f, 1e-3f);
    mgr.clear();
    return true;
}

TEST(colorscience_deep_display_transform_srgb) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    // Default is SDR sRGB
    f32 data[] = {0.5f, 0.5f, 0.5f};
    auto res = mgr.apply_display_transform(data, 1, 3);
    ASSERT_TRUE(res.ok());
    // sRGB OETF applied: 0.5 linear -> ~0.735 encoded
    ASSERT_TRUE(data[0] > 0.7f && data[0] < 0.8f);
    ASSERT_NEAR(data[0], data[1], 1e-6f);
    ASSERT_NEAR(data[1], data[2], 1e-6f);
    return true;
}

TEST(colorscience_deep_display_transform_roundtrip) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    f32 data[] = {0.3f, 0.6f, 0.9f};
    f32 orig[] = {0.3f, 0.6f, 0.9f};
    auto res1 = mgr.apply_display_transform(data, 1, 3);
    ASSERT_TRUE(res1.ok());
    auto res2 = mgr.apply_inverse_display_transform(data, 1, 3);
    ASSERT_TRUE(res2.ok());
    ASSERT_NEAR(data[0], orig[0], 1e-4f);
    ASSERT_NEAR(data[1], orig[1], 1e-4f);
    ASSERT_NEAR(data[2], orig[2], 1e-4f);
    return true;
}

TEST(colorscience_deep_display_transform_invalid) {
    auto& mgr = DisplayManager::instance();
    mgr.clear();
    auto res = mgr.apply_display_transform(nullptr, 1, 3);
    ASSERT_TRUE(!res.ok());
    return true;
}

// ============================================================
// ICC profile tests
// ============================================================

// Helper: build a minimal valid ICC v2 profile in memory
static std::vector<u8> build_minimal_icc() {
    // We'll build a minimal ICC v2 Display profile with:
    // - 128-byte header
    // - Tag table with: desc, rXYZ, gXYZ, bXYZ, wtpt, rTRC, gTRC, bTRC
    // Total tags: 8

    // Pre-calculate sizes
    constexpr u32 header_size = 128;
    constexpr u32 tag_count = 8;
    constexpr u32 tag_table_size = 4 + tag_count * 12; // 4 for count + 12 per entry
    constexpr u32 xyz_tag_size = 20;  // 'XYZ ' + reserved(4) + 3 x s15Fixed16
    constexpr u32 trc_tag_size = 14;  // 'curv' + reserved(4) + count(4) + u8f8(2) for gamma=1
    constexpr u32 desc_tag_size = 20; // 'desc' + reserved(4) + len(4) + "Test\0" (5 bytes, padded)

    // Offsets
    u32 offset = header_size + tag_table_size;
    u32 desc_offset = offset; offset += desc_tag_size;
    u32 rXYZ_offset = offset; offset += xyz_tag_size;
    u32 gXYZ_offset = offset; offset += xyz_tag_size;
    u32 bXYZ_offset = offset; offset += xyz_tag_size;
    u32 wtpt_offset = offset; offset += xyz_tag_size;
    u32 rTRC_offset = offset; offset += trc_tag_size;
    u32 gTRC_offset = offset; offset += trc_tag_size;
    u32 bTRC_offset = offset; offset += trc_tag_size;
    u32 profile_size = offset;

    std::vector<u8> buf(profile_size, 0);
    auto write_u32_be = [&](u32 off, u32 val) {
        buf[off]     = static_cast<u8>((val >> 24) & 0xFF);
        buf[off + 1] = static_cast<u8>((val >> 16) & 0xFF);
        buf[off + 2] = static_cast<u8>((val >> 8) & 0xFF);
        buf[off + 3] = static_cast<u8>(val & 0xFF);
    };
    auto write_u16_be = [&](u32 off, u16 val) {
        buf[off]     = static_cast<u8>((val >> 8) & 0xFF);
        buf[off + 1] = static_cast<u8>(val & 0xFF);
    };
    auto write_sig = [&](u32 off, const char* s) {
        buf[off] = s[0]; buf[off+1] = s[1]; buf[off+2] = s[2]; buf[off+3] = s[3];
    };
    auto write_s15fixed16 = [&](u32 off, f32 val) {
        i32 fixed = static_cast<i32>(val * 65536.0f);
        write_u32_be(off, static_cast<u32>(fixed));
    };

    // --- Header ---
    write_u32_be(0, profile_size);       // profile size
    write_sig(4, "lcms");                // preferred CMM
    write_u32_be(8, 0x02400000);         // version 2.4.0
    write_sig(12, "mntr");               // device class: Display
    write_sig(16, "RGB ");               // color space
    write_sig(20, "XYZ ");               // PCS
    // date/time at 24-35: leave zeros
    write_sig(36, "acsp");               // signature
    write_sig(40, "MSFT");               // platform
    // flags, manufacturer, model: leave zeros
    write_u32_be(64, 0);                 // rendering intent: perceptual

    // PCS illuminant (D50 in XYZ): X=0.9642, Y=1.0, Z=0.8249
    write_s15fixed16(68, 0.9642f);
    write_s15fixed16(72, 1.0f);
    write_s15fixed16(76, 0.8249f);

    // --- Tag table ---
    u32 tt = header_size;
    write_u32_be(tt, tag_count);

    auto write_tag_entry = [&](u32 idx, const char* sig, u32 tag_off, u32 tag_sz) {
        u32 base = tt + 4 + idx * 12;
        write_sig(base, sig);
        write_u32_be(base + 4, tag_off);
        write_u32_be(base + 8, tag_sz);
    };

    write_tag_entry(0, "desc", desc_offset, desc_tag_size);
    write_tag_entry(1, "rXYZ", rXYZ_offset, xyz_tag_size);
    write_tag_entry(2, "gXYZ", gXYZ_offset, xyz_tag_size);
    write_tag_entry(3, "bXYZ", bXYZ_offset, xyz_tag_size);
    write_tag_entry(4, "wtpt", wtpt_offset, xyz_tag_size);
    write_tag_entry(5, "rTRC", rTRC_offset, trc_tag_size);
    write_tag_entry(6, "gTRC", gTRC_offset, trc_tag_size);
    write_tag_entry(7, "bTRC", bTRC_offset, trc_tag_size);

    // --- desc tag (textDescriptionType) ---
    write_sig(desc_offset, "desc");
    write_u32_be(desc_offset + 4, 0); // reserved
    write_u32_be(desc_offset + 8, 5); // string length including null
    buf[desc_offset + 12] = 'T';
    buf[desc_offset + 13] = 'e';
    buf[desc_offset + 14] = 's';
    buf[desc_offset + 15] = 't';
    buf[desc_offset + 16] = '\0';

    // --- XYZ tags (sRGB primaries in XYZ) ---
    // sRGB red XYZ: X=0.4124, Y=0.2126, Z=0.0193
    auto write_xyz_tag = [&](u32 off, f32 X, f32 Y, f32 Z) {
        write_sig(off, "XYZ ");
        write_u32_be(off + 4, 0); // reserved
        write_s15fixed16(off + 8, X);
        write_s15fixed16(off + 12, Y);
        write_s15fixed16(off + 16, Z);
    };

    write_xyz_tag(rXYZ_offset, 0.4124f, 0.2126f, 0.0193f);
    write_xyz_tag(gXYZ_offset, 0.3576f, 0.7152f, 0.1192f);
    write_xyz_tag(bXYZ_offset, 0.1805f, 0.0722f, 0.9505f);
    // D65 white point in XYZ
    write_xyz_tag(wtpt_offset, 0.9505f, 1.0000f, 1.0890f);

    // --- TRC tags (curv with single gamma value = 2.2 as u8Fixed8) ---
    auto write_trc_tag = [&](u32 off, f32 gamma) {
        write_sig(off, "curv");
        write_u32_be(off + 4, 0); // reserved
        write_u32_be(off + 8, 1); // count = 1 (single gamma)
        u16 gamma_u8f8 = static_cast<u16>(gamma * 256.0f);
        write_u16_be(off + 12, gamma_u8f8);
    };

    write_trc_tag(rTRC_offset, 2.2f);
    write_trc_tag(gTRC_offset, 2.2f);
    write_trc_tag(bTRC_offset, 2.2f);

    return buf;
}

TEST(colorscience_deep_icc_parse_minimal) {
    auto icc_data = build_minimal_icc();
    auto result = parse_icc_bytes(icc_data.data(), icc_data.size());
    ASSERT_TRUE(result.ok());
    const auto& icc = result.value();
    ASSERT_TRUE(icc.description == "Test");
    ASSERT_TRUE(icc.color_space == "RGB ");
    ASSERT_TRUE(icc.pcs == "XYZ ");
    ASSERT_TRUE(icc.profile_class == IccProfile::Class::Display);
    ASSERT_TRUE(icc.rendering_intent == IccProfile::Intent::Perceptual);
    return true;
}

TEST(colorscience_deep_icc_chromaticity) {
    auto icc_data = build_minimal_icc();
    auto result = parse_icc_bytes(icc_data.data(), icc_data.size());
    ASSERT_TRUE(result.ok());
    const auto& icc = result.value();
    // sRGB red primary: xy ~ (0.64, 0.33)
    ASSERT_NEAR(icc.red_x, 0.64f, 0.02f);
    ASSERT_NEAR(icc.red_y, 0.33f, 0.02f);
    // sRGB green primary: xy ~ (0.30, 0.60)
    ASSERT_NEAR(icc.green_x, 0.30f, 0.02f);
    ASSERT_NEAR(icc.green_y, 0.60f, 0.02f);
    // sRGB blue primary: xy ~ (0.15, 0.06)
    ASSERT_NEAR(icc.blue_x, 0.15f, 0.02f);
    ASSERT_NEAR(icc.blue_y, 0.06f, 0.02f);
    // D65 white point: xy ~ (0.3127, 0.3290)
    ASSERT_NEAR(icc.white_x, 0.3127f, 0.02f);
    ASSERT_NEAR(icc.white_y, 0.3290f, 0.02f);
    return true;
}

TEST(colorscience_deep_icc_trc) {
    auto icc_data = build_minimal_icc();
    auto result = parse_icc_bytes(icc_data.data(), icc_data.size());
    ASSERT_TRUE(result.ok());
    const auto& icc = result.value();
    ASSERT_TRUE(icc.has_trc);
    ASSERT_NEAR(icc.red_gamma, 2.2f, 0.1f);
    ASSERT_NEAR(icc.green_gamma, 2.2f, 0.1f);
    ASSERT_NEAR(icc.blue_gamma, 2.2f, 0.1f);
    return true;
}

TEST(colorscience_deep_icc_to_display_profile) {
    auto icc_data = build_minimal_icc();
    auto result = parse_icc_bytes(icc_data.data(), icc_data.size());
    ASSERT_TRUE(result.ok());
    DisplayProfile dp = icc_to_display_profile(result.value());
    ASSERT_TRUE(dp.name == "Test");
    ASSERT_TRUE(dp.color_space == ColorSpace::sRGB);
    ASSERT_TRUE(!dp.is_hdr);
    ASSERT_NEAR(dp.white_point_x, 0.3127f, 0.02f);
    return true;
}

TEST(colorscience_deep_icc_too_small) {
    u8 tiny[64] = {};
    auto result = parse_icc_bytes(tiny, sizeof(tiny));
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(colorscience_deep_icc_bad_signature) {
    auto icc_data = build_minimal_icc();
    // Corrupt the 'acsp' signature
    icc_data[36] = 'X';
    auto result = parse_icc_bytes(icc_data.data(), icc_data.size());
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(colorscience_deep_icc_null_data) {
    auto result = parse_icc_bytes(nullptr, 0);
    ASSERT_TRUE(!result.ok());
    return true;
}
