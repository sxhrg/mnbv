// tests/test_text_style.cpp - TextStyle 默认值与 StyleStack 级联测试
#include "test_framework.h"
#include "hola/core/text_style.h"

using namespace hola;
using namespace hola::text;

static constexpr f32 EPS = 1e-5f;

TEST(text_style_defaults) {
    TextStyle s;
    ASSERT_TRUE(s.font_family.empty());
    ASSERT_NEAR(s.font_size, 12.0f, EPS);
    ASSERT_TRUE(s.font_style == FontStyle::Regular);
    ASSERT_EQ(s.color_rgba, 0x000000FFu);
    ASSERT_TRUE(s.align == TextAlign::Left);
    ASSERT_TRUE(s.direction == TextDirection::LTR);
    ASSERT_TRUE(s.decoration == TextDecoration::None);
    ASSERT_NEAR(s.line_height, 1.2f, EPS);
    ASSERT_NEAR(s.letter_spacing, 0.0f, EPS);
    ASSERT_NEAR(s.word_spacing, 0.0f, EPS);
    return true;
}

TEST(style_stack_empty_resolve) {
    StyleStack stack;
    ASSERT_EQ(stack.depth(), 0);
    auto resolved = stack.resolve();
    ASSERT_TRUE(resolved.font_family.empty());
    ASSERT_NEAR(resolved.font_size, 12.0f, EPS);
    return true;
}

TEST(style_stack_single_push) {
    StyleStack stack;
    TextStyle s;
    s.font_family = "Roboto";
    s.font_size = 24.0f;
    s.color_rgba = 0xFF0000FF;
    stack.push(s);

    ASSERT_EQ(stack.depth(), 1);
    auto resolved = stack.resolve();
    ASSERT_TRUE(resolved.font_family == "Roboto");
    ASSERT_NEAR(resolved.font_size, 24.0f, EPS);
    ASSERT_EQ(resolved.color_rgba, 0xFF0000FFu);
    return true;
}

TEST(style_stack_cascade_override) {
    StyleStack stack;

    // 基础层
    TextStyle base;
    base.font_family = "Noto Sans";
    base.font_size = 16.0f;
    base.color_rgba = 0x333333FF;
    base.align = TextAlign::Left;
    stack.push(base);

    // 覆盖层：只改 font_size 和 align
    TextStyle overlay;
    overlay.font_size = 20.0f;
    overlay.align = TextAlign::Center;
    stack.push(overlay);

    ASSERT_EQ(stack.depth(), 2);
    auto resolved = stack.resolve();
    ASSERT_TRUE(resolved.font_family == "Noto Sans");  // 来自 base
    ASSERT_NEAR(resolved.font_size, 20.0f, EPS);       // 被 overlay 覆盖
    ASSERT_TRUE(resolved.align == TextAlign::Center);   // 被 overlay 覆盖
    ASSERT_EQ(resolved.color_rgba, 0x333333FFu);        // 来自 base
    return true;
}

TEST(style_stack_three_layers) {
    StyleStack stack;

    TextStyle s1;
    s1.font_family = "Arial";
    s1.font_size = 14.0f;
    stack.push(s1);

    TextStyle s2;
    s2.font_style = FontStyle::Bold;
    s2.decoration = TextDecoration::Underline;
    stack.push(s2);

    TextStyle s3;
    s3.font_family = "Helvetica";
    s3.letter_spacing = 1.5f;
    stack.push(s3);

    ASSERT_EQ(stack.depth(), 3);
    auto resolved = stack.resolve();
    ASSERT_TRUE(resolved.font_family == "Helvetica");          // s3 覆盖 s1
    ASSERT_NEAR(resolved.font_size, 14.0f, EPS);              // s1
    ASSERT_TRUE(resolved.font_style == FontStyle::Bold);       // s2
    ASSERT_TRUE(resolved.decoration == TextDecoration::Underline); // s2
    ASSERT_NEAR(resolved.letter_spacing, 1.5f, EPS);          // s3
    return true;
}

TEST(style_stack_pop) {
    StyleStack stack;

    TextStyle s1;
    s1.font_family = "Base";
    stack.push(s1);

    TextStyle s2;
    s2.font_family = "Override";
    stack.push(s2);

    ASSERT_EQ(stack.depth(), 2);
    auto r1 = stack.resolve();
    ASSERT_TRUE(r1.font_family == "Override");

    stack.pop();
    ASSERT_EQ(stack.depth(), 1);
    auto r2 = stack.resolve();
    ASSERT_TRUE(r2.font_family == "Base");

    stack.pop();
    ASSERT_EQ(stack.depth(), 0);

    // pop on empty is safe
    stack.pop();
    ASSERT_EQ(stack.depth(), 0);
    return true;
}

TEST(style_stack_clear) {
    StyleStack stack;
    TextStyle s;
    s.font_family = "Test";
    stack.push(s);
    stack.push(s);
    stack.push(s);
    ASSERT_EQ(stack.depth(), 3);

    stack.clear();
    ASSERT_EQ(stack.depth(), 0);
    return true;
}

TEST(style_stack_direction_and_word_spacing) {
    StyleStack stack;

    TextStyle s;
    s.direction = TextDirection::RTL;
    s.word_spacing = 3.0f;
    stack.push(s);

    auto resolved = stack.resolve();
    ASSERT_TRUE(resolved.direction == TextDirection::RTL);
    ASSERT_NEAR(resolved.word_spacing, 3.0f, EPS);
    return true;
}
