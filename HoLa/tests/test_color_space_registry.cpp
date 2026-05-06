// tests/test_color_space_registry.cpp - 色彩空间注册表测试
#include "test_framework.h"
#include "hola/color/color_space_registry.h"

using namespace hola;
using namespace hola::color;

// ---- 预注册空间查询 ----

TEST(csreg_find_srgb) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* info = reg.find(ColorSpace::sRGB);
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(info->name == "sRGB");
    ASSERT_TRUE(info->id == ColorSpace::sRGB);
    ASSERT_TRUE(info->transfer == TransferFunction::sRGB);
    ASSERT_TRUE(!info->is_linear);
    ASSERT_TRUE(!info->is_scene_referred);
    return true;
}

TEST(csreg_find_linear_srgb) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* info = reg.find(ColorSpace::Linear);
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(info->name == "Linear sRGB");
    ASSERT_TRUE(info->is_linear);
    ASSERT_TRUE(info->transfer == TransferFunction::Linear);
    return true;
}

TEST(csreg_find_acescg) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* info = reg.find(ColorSpace::ACEScg);
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(info->name == "ACEScg");
    ASSERT_TRUE(info->is_linear);
    ASSERT_TRUE(info->is_scene_referred);
    return true;
}

TEST(csreg_find_aces2065) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* info = reg.find(ColorSpace::ACES2065_1);
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(info->name == "ACES2065-1");
    ASSERT_TRUE(info->is_scene_referred);
    return true;
}

TEST(csreg_find_rec2020) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* info = reg.find(ColorSpace::Rec2020);
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(info->name == "Rec.2020");
    ASSERT_NEAR(info->primaries.rx, 0.708, 1e-6);
    return true;
}

TEST(csreg_find_dci_p3) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* info = reg.find(ColorSpace::DCI_P3);
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(info->name == "DCI-P3");
    ASSERT_TRUE(info->transfer == TransferFunction::Gamma26);
    return true;
}

TEST(csreg_find_log_spaces) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* logc = reg.find(ColorSpace::Log_C);
    ASSERT_TRUE(logc != nullptr);
    ASSERT_TRUE(logc->name == "Log C");
    ASSERT_TRUE(logc->transfer == TransferFunction::Log);

    auto* slog = reg.find(ColorSpace::S_Log3);
    ASSERT_TRUE(slog != nullptr);
    ASSERT_TRUE(slog->name == "S-Log3");

    auto* vlog = reg.find(ColorSpace::V_Log);
    ASSERT_TRUE(vlog != nullptr);
    ASSERT_TRUE(vlog->name == "V-Log");
    return true;
}

// ---- 按名称查找 ----

TEST(csreg_find_by_name) {
    auto& reg = ColorSpaceRegistry::instance();
    auto* info = reg.find_by_name("sRGB");
    ASSERT_TRUE(info != nullptr);
    ASSERT_TRUE(info->id == ColorSpace::sRGB);

    auto* acescg = reg.find_by_name("ACEScg");
    ASSERT_TRUE(acescg != nullptr);
    ASSERT_TRUE(acescg->id == ColorSpace::ACEScg);

    auto* missing = reg.find_by_name("NonExistent");
    ASSERT_TRUE(missing == nullptr);
    return true;
}

// ---- enumerate ----

TEST(csreg_enumerate) {
    auto& reg = ColorSpaceRegistry::instance();
    auto all = reg.enumerate();
    ASSERT_TRUE(all.size() >= 10);

    bool found_srgb = false;
    bool found_acescg = false;
    for (auto* s : all) {
        if (s->name == "sRGB") found_srgb = true;
        if (s->name == "ACEScg") found_acescg = true;
    }
    ASSERT_TRUE(found_srgb);
    ASSERT_TRUE(found_acescg);
    return true;
}

// ---- size ----

TEST(csreg_size) {
    auto& reg = ColorSpaceRegistry::instance();
    ASSERT_TRUE(reg.size() >= 10);
    return true;
}

// ---- 自定义注册 ----

TEST(csreg_custom_register) {
    auto& reg = ColorSpaceRegistry::instance();
    size_t before = reg.size();

    ColorSpaceInfo custom;
    custom.name = "TestCustomSpace";
    custom.id = ColorSpace::Custom;
    custom.primaries = primaries_srgb;
    custom.transfer = TransferFunction::Linear;
    custom.is_linear = true;
    custom.is_scene_referred = false;

    auto status = reg.register_space(custom);
    ASSERT_TRUE(status.ok());
    ASSERT_TRUE(reg.size() == before + 1);

    auto* found = reg.find_by_name("TestCustomSpace");
    ASSERT_TRUE(found != nullptr);
    ASSERT_TRUE(found->id == ColorSpace::Custom);
    ASSERT_TRUE(found->is_linear);
    return true;
}

// ---- 重复注册 ----

TEST(csreg_duplicate_register) {
    auto& reg = ColorSpaceRegistry::instance();

    // 尝试注册已存在的sRGB id
    ColorSpaceInfo dup;
    dup.name = "DuplicateTest";
    dup.id = ColorSpace::sRGB;
    dup.primaries = primaries_srgb;
    dup.transfer = TransferFunction::sRGB;
    dup.is_linear = false;
    dup.is_scene_referred = false;

    auto status = reg.register_space(dup);
    ASSERT_TRUE(!status.ok());
    ASSERT_TRUE(status.code() == StatusCode::AlreadyExists);
    return true;
}

// ---- 原色常量验证 ----

TEST(csreg_primaries_constants) {
    // sRGB/Rec.709 primaries
    ASSERT_NEAR(primaries_srgb.rx, 0.64, 1e-6);
    ASSERT_NEAR(primaries_srgb.gy, 0.60, 1e-6);
    ASSERT_NEAR(primaries_srgb.wx, 0.3127, 1e-6);

    // Rec.2020
    ASSERT_NEAR(primaries_rec2020.rx, 0.708, 1e-6);
    ASSERT_NEAR(primaries_rec2020.gy, 0.797, 1e-6);

    // DCI-P3
    ASSERT_NEAR(primaries_dci_p3.rx, 0.680, 1e-6);

    // ACES AP0
    ASSERT_NEAR(primaries_aces.rx, 0.7347, 1e-6);
    ASSERT_NEAR(primaries_aces.gy, 1.0000, 1e-6);
    return true;
}
