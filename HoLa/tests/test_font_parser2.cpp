// tests/test_font_parser2.cpp - FontRegistry CRUD 测试
#include "test_framework.h"
#include "hola/core/font_parser.h"

using namespace hola;
using namespace hola::text;

static FontInfo make_font(const std::string& family, const std::string& style_name,
                          FontStyle style, i32 glyph_count = 256) {
    FontInfo info;
    info.family_name = family;
    info.style_name  = style_name;
    info.style       = style;
    info.glyph_count = glyph_count;
    info.is_variable = false;
    info.metrics.ascent       = 0.8f;
    info.metrics.descent      = -0.2f;
    info.metrics.line_gap     = 0.1f;
    info.metrics.units_per_em = 1000.0f;
    info.metrics.cap_height   = 0.7f;
    info.metrics.x_height     = 0.5f;
    return info;
}

TEST(font_registry_register_and_size) {
    auto& reg = FontRegistry::instance();
    reg.clear();
    ASSERT_EQ(reg.size(), 0);

    auto s1 = reg.register_font(make_font("Noto Sans", "Regular", FontStyle::Regular));
    ASSERT_TRUE(s1.ok());
    ASSERT_EQ(reg.size(), 1);

    auto s2 = reg.register_font(make_font("Noto Sans", "Bold", FontStyle::Bold));
    ASSERT_TRUE(s2.ok());
    ASSERT_EQ(reg.size(), 2);

    reg.clear();
    ASSERT_EQ(reg.size(), 0);
    return true;
}

TEST(font_registry_reject_empty_family) {
    auto& reg = FontRegistry::instance();
    reg.clear();

    FontInfo info;
    info.family_name = "";
    auto s = reg.register_font(info);
    ASSERT_TRUE(!s.ok());
    ASSERT_EQ(s.code(), StatusCode::InvalidArgument);
    ASSERT_EQ(reg.size(), 0);
    return true;
}

TEST(font_registry_reject_duplicate) {
    auto& reg = FontRegistry::instance();
    reg.clear();

    auto s1 = reg.register_font(make_font("Arial", "Regular", FontStyle::Regular));
    ASSERT_TRUE(s1.ok());

    auto s2 = reg.register_font(make_font("Arial", "Regular", FontStyle::Regular));
    ASSERT_TRUE(!s2.ok());
    ASSERT_EQ(s2.code(), StatusCode::AlreadyExists);
    ASSERT_EQ(reg.size(), 1);
    return true;
}

TEST(font_registry_find_by_family) {
    auto& reg = FontRegistry::instance();
    reg.clear();

    reg.register_font(make_font("Roboto", "Regular", FontStyle::Regular));
    reg.register_font(make_font("Roboto", "Bold", FontStyle::Bold));
    reg.register_font(make_font("Roboto", "Italic", FontStyle::Italic));
    reg.register_font(make_font("Noto Serif", "Regular", FontStyle::Regular));

    auto roboto = reg.find_by_family("Roboto");
    ASSERT_EQ(static_cast<i32>(roboto.size()), 3);

    auto noto = reg.find_by_family("Noto Serif");
    ASSERT_EQ(static_cast<i32>(noto.size()), 1);

    auto missing = reg.find_by_family("Comic Sans");
    ASSERT_EQ(static_cast<i32>(missing.size()), 0);

    reg.clear();
    return true;
}

TEST(font_registry_find_best_match) {
    auto& reg = FontRegistry::instance();
    reg.clear();

    reg.register_font(make_font("Source", "Regular", FontStyle::Regular));
    reg.register_font(make_font("Source", "Bold", FontStyle::Bold));

    // 精确匹配
    auto* bold = reg.find_best_match("Source", FontStyle::Bold);
    ASSERT_TRUE(bold != nullptr);
    ASSERT_TRUE(bold->style == FontStyle::Bold);

    // 无精确匹配时回退到第一个同族字体
    auto* italic = reg.find_best_match("Source", FontStyle::Italic);
    ASSERT_TRUE(italic != nullptr);
    ASSERT_TRUE(italic->style == FontStyle::Regular);

    // 不存在的族
    auto* none = reg.find_best_match("Missing", FontStyle::Regular);
    ASSERT_TRUE(none == nullptr);

    reg.clear();
    return true;
}

TEST(font_registry_enumerate) {
    auto& reg = FontRegistry::instance();
    reg.clear();

    reg.register_font(make_font("A", "Regular", FontStyle::Regular));
    reg.register_font(make_font("B", "Regular", FontStyle::Regular));
    reg.register_font(make_font("C", "Regular", FontStyle::Regular));

    auto all = reg.enumerate();
    ASSERT_EQ(static_cast<i32>(all.size()), 3);
    ASSERT_TRUE(all[0]->family_name == "A");
    ASSERT_TRUE(all[1]->family_name == "B");
    ASSERT_TRUE(all[2]->family_name == "C");

    reg.clear();
    return true;
}

TEST(font_registry_metrics_preserved) {
    auto& reg = FontRegistry::instance();
    reg.clear();

    FontInfo info = make_font("Test", "Regular", FontStyle::Regular, 512);
    info.is_variable = true;
    info.metrics.ascent = 0.9f;
    info.metrics.cap_height = 0.75f;
    reg.register_font(info);

    auto* found = reg.find_best_match("Test", FontStyle::Regular);
    ASSERT_TRUE(found != nullptr);
    ASSERT_NEAR(found->metrics.ascent, 0.9f, 1e-5f);
    ASSERT_NEAR(found->metrics.cap_height, 0.75f, 1e-5f);
    ASSERT_EQ(found->glyph_count, 512);
    ASSERT_TRUE(found->is_variable);

    reg.clear();
    return true;
}
