// tests/test_text.cpp - Text, Font & Layout library tests
#include "test_framework.h"
#include "hola/text/font.h"
#include "hola/text/layout.h"
#include "hola/text/shaper.h"

using namespace hola;
using namespace hola::text;
using namespace hola::algo;

static constexpr f32 EPS = 1e-3f;

// ============================================================
// Font tests
// ============================================================

TEST(text_font_builtin_create) {
    auto font = Font::create_builtin();
    ASSERT_TRUE(font != nullptr);
    ASSERT_TRUE(font->metrics().family_name == "Builtin Mono");
    ASSERT_TRUE(font->metrics().style_name == "Regular");
    ASSERT_NEAR(font->metrics().ascender, 0.8f, EPS);
    ASSERT_NEAR(font->metrics().descender, -0.2f, EPS);
    ASSERT_NEAR(font->metrics().line_height, 1.2f, EPS);
    ASSERT_NEAR(font->metrics().units_per_em, 1.0f, EPS);
    return true;
}

TEST(text_font_has_glyph_ascii) {
    auto font = Font::create_builtin();
    // Space through tilde should exist
    ASSERT_TRUE(font->has_glyph(32));   // space
    ASSERT_TRUE(font->has_glyph('A'));
    ASSERT_TRUE(font->has_glyph('z'));
    ASSERT_TRUE(font->has_glyph(126));  // tilde
    // Outside range should not exist
    ASSERT_TRUE(!font->has_glyph(0));
    ASSERT_TRUE(!font->has_glyph(31));
    ASSERT_TRUE(!font->has_glyph(127));
    ASSERT_TRUE(!font->has_glyph(0x4E2D)); // Chinese char
    return true;
}

TEST(text_font_glyph_metrics) {
    auto font = Font::create_builtin();
    const GlyphData* gd = font->glyph('A');
    ASSERT_TRUE(gd != nullptr);
    ASSERT_EQ(gd->codepoint, static_cast<u32>('A'));
    ASSERT_NEAR(gd->metrics.advance_x, 0.6f, EPS);
    ASSERT_NEAR(gd->metrics.width, 0.5f, EPS);
    ASSERT_NEAR(gd->metrics.height, 0.8f, EPS);

    // Space has no outline
    const GlyphData* sp = font->glyph(' ');
    ASSERT_TRUE(sp != nullptr);
    ASSERT_TRUE(sp->outline.empty());

    // Non-space has outline
    ASSERT_TRUE(!gd->outline.empty());
    return true;
}

TEST(text_font_set_glyph) {
    auto result = Font::create("TestFont", 1000.0f);
    ASSERT_TRUE(result.ok());
    auto font = result.value();

    ASSERT_TRUE(!font->has_glyph('X'));

    GlyphData gd;
    gd.metrics.advance_x = 500.0f;
    gd.metrics.width = 450.0f;
    gd.metrics.height = 700.0f;
    font->set_glyph('X', gd);

    ASSERT_TRUE(font->has_glyph('X'));
    const GlyphData* fetched = font->glyph('X');
    ASSERT_TRUE(fetched != nullptr);
    ASSERT_NEAR(fetched->metrics.advance_x, 500.0f, EPS);
    ASSERT_NEAR(fetched->metrics.width, 450.0f, EPS);
    return true;
}

TEST(text_font_kerning) {
    auto font = Font::create_builtin();
    // Default kerning is 0
    ASSERT_NEAR(font->kerning('A', 'V'), 0.0f, EPS);

    font->set_kerning('A', 'V', -0.05f);
    ASSERT_NEAR(font->kerning('A', 'V'), -0.05f, EPS);

    // Other pairs still 0
    ASSERT_NEAR(font->kerning('A', 'B'), 0.0f, EPS);
    return true;
}

TEST(text_font_create_invalid) {
    auto result = Font::create("Bad", -1.0f);
    ASSERT_TRUE(!result.ok());
    return true;
}

// ============================================================
// Layout tests
// ============================================================

TEST(text_layout_single_line) {
    auto font = Font::create_builtin();
    TextStyle style;
    style.font = font;
    style.font_size = 16.0f;

    auto layout = layout_line("Hello", style);
    ASSERT_EQ(static_cast<i32>(layout.glyphs.size()), 5);
    ASSERT_EQ(layout.line_count, 1);
    ASSERT_TRUE(layout.total_width > 0);

    // Glyphs should be positioned left to right
    for (i32 i = 1; i < static_cast<i32>(layout.glyphs.size()); ++i) {
        ASSERT_TRUE(layout.glyphs[i].position.x > layout.glyphs[i - 1].position.x);
    }
    return true;
}

TEST(text_layout_measure) {
    auto font = Font::create_builtin();
    TextStyle style;
    style.font = font;
    style.font_size = 16.0f;

    Vec2 size = measure_text("Test", style);
    ASSERT_TRUE(size.x > 0);
    ASSERT_TRUE(size.y > 0);

    // Longer text should be wider
    Vec2 size2 = measure_text("Test longer", style);
    ASSERT_TRUE(size2.x > size.x);
    return true;
}

TEST(text_layout_wrapping) {
    auto font = Font::create_builtin();
    TextStyle style;
    style.font = font;
    style.font_size = 10.0f;

    // Each char is 0.6 * 10 = 6 units wide. "Hello World" = 11 chars ~66 units
    // With max_width=40, should wrap
    auto layout = layout_text("Hello World", style, 40.0f);
    ASSERT_TRUE(layout.line_count >= 2);
    ASSERT_TRUE(layout.total_height > style.font_size * style.line_spacing);
    return true;
}

TEST(text_layout_alignment_center) {
    auto font = Font::create_builtin();
    TextStyle style;
    style.font = font;
    style.font_size = 16.0f;
    style.align = TextAlign::Center;

    auto layout = layout_line("AB", style);
    ASSERT_EQ(static_cast<i32>(layout.glyphs.size()), 2);

    // Center alignment: first glyph should be at negative x
    ASSERT_TRUE(layout.glyphs[0].position.x < 0);
    return true;
}

TEST(text_layout_hit_test) {
    auto font = Font::create_builtin();
    TextStyle style;
    style.font = font;
    style.font_size = 16.0f;

    auto layout = layout_line("ABCDE", style);
    ASSERT_EQ(static_cast<i32>(layout.glyphs.size()), 5);

    // Hit near the start should return index 0
    i32 idx0 = hit_test(layout, Vec2(1.0f, 0.0f));
    ASSERT_EQ(idx0, 0);

    // Hit near the last glyph
    f32 last_x = layout.glyphs[4].position.x;
    i32 idx4 = hit_test(layout, Vec2(last_x + 1.0f, 0.0f));
    ASSERT_EQ(idx4, 4);

    // Empty layout
    TextLayout empty_layout;
    ASSERT_EQ(hit_test(empty_layout, Vec2(0, 0)), -1);
    return true;
}

// ============================================================
// Shaper tests
// ============================================================

TEST(text_shaper_utf8_ascii) {
    auto cps = utf8_to_codepoints("Hello");
    ASSERT_EQ(static_cast<i32>(cps.size()), 5);
    ASSERT_EQ(cps[0], static_cast<u32>('H'));
    ASSERT_EQ(cps[1], static_cast<u32>('e'));
    ASSERT_EQ(cps[2], static_cast<u32>('l'));
    ASSERT_EQ(cps[3], static_cast<u32>('l'));
    ASSERT_EQ(cps[4], static_cast<u32>('o'));
    return true;
}

TEST(text_shaper_utf8_multibyte) {
    // Chinese character U+4E2D (middle) is 3 bytes in UTF-8: E4 B8 AD
    std::string input = "\xE4\xB8\xAD";
    auto cps = utf8_to_codepoints(input);
    ASSERT_EQ(static_cast<i32>(cps.size()), 1);
    ASSERT_EQ(cps[0], static_cast<u32>(0x4E2D));
    return true;
}

TEST(text_shaper_utf8_roundtrip) {
    // ASCII round-trip
    std::string original = "Hello, World!";
    auto cps = utf8_to_codepoints(original);
    std::string back = codepoints_to_utf8(cps);
    ASSERT_TRUE(original == back);

    // Multi-byte round-trip (U+4E2D U+6587 = two Chinese chars)
    std::string mb = "\xE4\xB8\xAD\xE6\x96\x87";
    auto cps2 = utf8_to_codepoints(mb);
    ASSERT_EQ(static_cast<i32>(cps2.size()), 2);
    std::string back2 = codepoints_to_utf8(cps2);
    ASSERT_TRUE(mb == back2);

    // 4-byte character round-trip (U+1F600 grinning face)
    std::string emoji = "\xF0\x9F\x98\x80";
    auto cps3 = utf8_to_codepoints(emoji);
    ASSERT_EQ(static_cast<i32>(cps3.size()), 1);
    ASSERT_EQ(cps3[0], static_cast<u32>(0x1F600));
    std::string back3 = codepoints_to_utf8(cps3);
    ASSERT_TRUE(emoji == back3);
    return true;
}

TEST(text_shaper_shape_basic) {
    auto font = Font::create_builtin();
    auto shaped = shape_text("AB", *font, 16.0f);
    ASSERT_EQ(static_cast<i32>(shaped.size()), 2);
    ASSERT_EQ(shaped[0].codepoint, static_cast<u32>('A'));
    ASSERT_EQ(shaped[1].codepoint, static_cast<u32>('B'));
    // Advance should be scaled: 0.6 * 16.0 / 1.0 = 9.6
    ASSERT_NEAR(shaped[0].x_advance, 9.6f, EPS);
    ASSERT_NEAR(shaped[1].x_advance, 9.6f, EPS);
    return true;
}

TEST(text_shaper_bidi_all_ltr) {
    auto cps = utf8_to_codepoints("Hello");
    auto runs = analyze_bidi(cps);
    ASSERT_EQ(static_cast<i32>(runs.size()), 1);
    ASSERT_TRUE(runs[0].direction == BidiDirection::LTR);
    ASSERT_EQ(runs[0].start, 0);
    ASSERT_EQ(runs[0].length, 5);
    return true;
}

TEST(text_shaper_bidi_mixed) {
    // Hebrew character U+05D0 (Alef) followed by Latin
    std::vector<u32> cps = {0x05D0, 0x05D1, 'A', 'B'};
    auto runs = analyze_bidi(cps);
    ASSERT_EQ(static_cast<i32>(runs.size()), 2);
    ASSERT_TRUE(runs[0].direction == BidiDirection::RTL);
    ASSERT_EQ(runs[0].start, 0);
    ASSERT_EQ(runs[0].length, 2);
    ASSERT_TRUE(runs[1].direction == BidiDirection::LTR);
    ASSERT_EQ(runs[1].start, 2);
    ASSERT_EQ(runs[1].length, 2);
    return true;
}

TEST(text_shaper_bidi_empty) {
    std::vector<u32> cps;
    auto runs = analyze_bidi(cps);
    ASSERT_EQ(static_cast<i32>(runs.size()), 0);
    return true;
}
