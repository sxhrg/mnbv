// tests/test_text_deep.cpp - Rasterizer, RichText & Subtitle tests
#include "test_framework.h"
#include "hola/text/rasterizer.h"
#include "hola/text/rich_text.h"
#include "hola/text/subtitle.h"
#include "hola/text/font.h"
#include "hola/text/layout.h"
#include "hola/img/image.h"

using namespace hola;
using namespace hola::text;
using namespace hola::algo;

static constexpr f32 EPS = 1e-3f;

// ============================================================
// Rasterizer tests
// ============================================================

TEST(text_rasterizer_render_text_produces_image) {
    auto font = Font::create_builtin();
    RenderTextParams params;
    params.style.font = font;
    params.style.font_size = 16.0f;
    params.style.color = 0xFFFFFFFF;
    params.padding = 4;

    auto result = render_text("Hello", params);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    ASSERT_TRUE(img != nullptr);
    ASSERT_TRUE(img->width() > 0);
    ASSERT_TRUE(img->height() > 0);
    return true;
}

TEST(text_rasterizer_render_glyph_nonzero_pixels) {
    auto font = Font::create_builtin();
    const GlyphData* gd = font->glyph('A');
    ASSERT_TRUE(gd != nullptr);
    ASSERT_TRUE(!gd->outline.empty());

    auto result = render_glyph(*gd, 16.0f, 0xFFFFFFFF, true);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    ASSERT_TRUE(img != nullptr);
    ASSERT_TRUE(img->width() > 0);
    ASSERT_TRUE(img->height() > 0);

    // Check that at least some pixels are non-zero
    bool has_nonzero = false;
    for (i32 y = 0; y < img->height() && !has_nonzero; ++y) {
        const u8* row = img->row(y);
        for (i32 x = 0; x < img->width() * 4; ++x) {
            if (row[x] != 0) { has_nonzero = true; break; }
        }
    }
    ASSERT_TRUE(has_nonzero);
    return true;
}

TEST(text_rasterizer_render_glyph_no_aa) {
    auto font = Font::create_builtin();
    const GlyphData* gd = font->glyph('X');
    ASSERT_TRUE(gd != nullptr);

    auto result = render_glyph(*gd, 20.0f, 0xFF0000FF, false);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    ASSERT_TRUE(img != nullptr);
    ASSERT_TRUE(img->width() > 0);
    ASSERT_TRUE(img->height() > 0);
    return true;
}

TEST(text_rasterizer_render_text_overlay) {
    // Create a small background image
    auto bg_result = img::Image::create(100, 50, PixelFormat::RGBA8);
    ASSERT_TRUE(bg_result.ok());
    auto bg = bg_result.value();
    bg->fill(0.0f, 0.0f, 0.0f, 1.0f); // black background

    auto font = Font::create_builtin();
    TextStyle style;
    style.font = font;
    style.font_size = 10.0f;
    style.color = 0xFFFFFFFF;

    auto result = render_text_overlay(*bg, "Hi", style, 5.0f, 10.0f);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    ASSERT_TRUE(img != nullptr);
    ASSERT_EQ(img->width(), 100);
    ASSERT_EQ(img->height(), 50);
    return true;
}

TEST(text_rasterizer_render_layout_precomputed) {
    auto font = Font::create_builtin();
    TextStyle style;
    style.font = font;
    style.font_size = 16.0f;
    style.color = 0xFFFFFFFF;

    auto layout = layout_text("Test", style, 0);
    ASSERT_TRUE(!layout.glyphs.empty());

    auto result = render_layout(layout, style, 2, 0);
    ASSERT_TRUE(result.ok());
    auto img = result.value();
    ASSERT_TRUE(img != nullptr);
    ASSERT_TRUE(img->width() > 0);
    ASSERT_TRUE(img->height() > 0);
    return true;
}

TEST(text_rasterizer_empty_text_fails) {
    auto font = Font::create_builtin();
    RenderTextParams params;
    params.style.font = font;
    params.style.font_size = 16.0f;

    auto result = render_text("", params);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(text_rasterizer_render_glyph_space_fails) {
    auto font = Font::create_builtin();
    const GlyphData* sp = font->glyph(' ');
    ASSERT_TRUE(sp != nullptr);
    ASSERT_TRUE(sp->outline.empty());

    auto result = render_glyph(*sp, 16.0f);
    ASSERT_TRUE(!result.ok()); // space has no outline
    return true;
}

// ============================================================
// RichText tests
// ============================================================

TEST(text_richtext_add_run) {
    RichText rt;
    TextStyle s1;
    s1.font_size = 12.0f;
    TextStyle s2;
    s2.font_size = 24.0f;

    rt.add_run("Hello ", s1);
    rt.add_run("World", s2);

    ASSERT_EQ(static_cast<i32>(rt.runs().size()), 2);
    ASSERT_TRUE(rt.runs()[0].text == "Hello ");
    ASSERT_TRUE(rt.runs()[1].text == "World");
    ASSERT_NEAR(rt.runs()[0].style.font_size, 12.0f, EPS);
    ASSERT_NEAR(rt.runs()[1].style.font_size, 24.0f, EPS);
    return true;
}

TEST(text_richtext_plain_text) {
    RichText rt;
    TextStyle s;
    rt.add_run("Hello ", s);
    rt.add_run("World", s);

    ASSERT_TRUE(rt.plain_text() == "Hello World");
    ASSERT_EQ(rt.length(), 11);
    return true;
}

TEST(text_richtext_empty) {
    RichText rt;
    ASSERT_TRUE(rt.empty());
    ASSERT_EQ(rt.length(), 0);
    ASSERT_TRUE(rt.plain_text().empty());

    TextStyle s;
    rt.add_run("x", s);
    ASSERT_TRUE(!rt.empty());

    rt.clear();
    ASSERT_TRUE(rt.empty());
    return true;
}

TEST(text_richtext_constructor_with_text) {
    TextStyle s;
    s.font_size = 20.0f;
    RichText rt("Hello", s);

    ASSERT_EQ(static_cast<i32>(rt.runs().size()), 1);
    ASSERT_TRUE(rt.plain_text() == "Hello");
    ASSERT_NEAR(rt.runs()[0].style.font_size, 20.0f, EPS);
    return true;
}

TEST(text_richtext_from_markup_bold) {
    TextStyle base;
    base.bold = false;

    auto rt = RichText::from_markup("normal **bold** end", base);
    ASSERT_TRUE(rt.runs().size() >= 3);

    // Find the bold run
    bool found_bold = false;
    bool found_normal = false;
    for (auto& r : rt.runs()) {
        if (r.text == "bold") {
            ASSERT_TRUE(r.style.bold);
            found_bold = true;
        }
        if (r.text == "normal ") {
            ASSERT_TRUE(!r.style.bold);
            found_normal = true;
        }
    }
    ASSERT_TRUE(found_bold);
    ASSERT_TRUE(found_normal);
    return true;
}

TEST(text_richtext_from_markup_italic) {
    TextStyle base;
    base.italic = false;

    auto rt = RichText::from_markup("normal *italic* end", base);

    bool found_italic = false;
    for (auto& r : rt.runs()) {
        if (r.text == "italic") {
            ASSERT_TRUE(r.style.italic);
            found_italic = true;
        }
    }
    ASSERT_TRUE(found_italic);
    return true;
}

TEST(text_richtext_from_markup_underline) {
    TextStyle base;
    base.underline = false;

    auto rt = RichText::from_markup("normal __underline__ end", base);

    bool found_ul = false;
    for (auto& r : rt.runs()) {
        if (r.text == "underline") {
            ASSERT_TRUE(r.style.underline);
            found_ul = true;
        }
    }
    ASSERT_TRUE(found_ul);
    return true;
}

TEST(text_richtext_from_html_bold) {
    TextStyle base;
    base.bold = false;

    auto result = RichText::from_html("normal <b>bold</b> end", base);
    ASSERT_TRUE(result.ok());
    auto rt = result.value();

    bool found_bold = false;
    for (auto& r : rt.runs()) {
        if (r.text == "bold") {
            ASSERT_TRUE(r.style.bold);
            found_bold = true;
        }
    }
    ASSERT_TRUE(found_bold);
    return true;
}

TEST(text_richtext_from_html_italic) {
    TextStyle base;
    auto result = RichText::from_html("<i>italic</i>", base);
    ASSERT_TRUE(result.ok());
    auto rt = result.value();

    ASSERT_TRUE(!rt.empty());
    ASSERT_TRUE(rt.runs()[0].style.italic);
    ASSERT_TRUE(rt.runs()[0].text == "italic");
    return true;
}

TEST(text_richtext_from_html_nested) {
    TextStyle base;
    auto result = RichText::from_html("<b>bold <i>bolditalic</i></b>", base);
    ASSERT_TRUE(result.ok());
    auto rt = result.value();

    bool found_bi = false;
    for (auto& r : rt.runs()) {
        if (r.text == "bolditalic") {
            ASSERT_TRUE(r.style.bold);
            ASSERT_TRUE(r.style.italic);
            found_bi = true;
        }
    }
    ASSERT_TRUE(found_bi);
    return true;
}

TEST(text_richtext_from_html_size) {
    TextStyle base;
    base.font_size = 12.0f;
    auto result = RichText::from_html("<size=24>big</size>", base);
    ASSERT_TRUE(result.ok());
    auto rt = result.value();

    ASSERT_TRUE(!rt.empty());
    ASSERT_NEAR(rt.runs()[0].style.font_size, 24.0f, EPS);
    return true;
}

TEST(text_richtext_from_html_unclosed_tag) {
    TextStyle base;
    auto result = RichText::from_html("text <b unclosed", base);
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(text_richtext_layout_produces_glyphs) {
    auto font = Font::create_builtin();
    TextStyle s;
    s.font = font;
    s.font_size = 16.0f;

    RichText rt;
    rt.add_run("Hello", s);

    auto layout = rt.layout(0);
    ASSERT_EQ(static_cast<i32>(layout.glyphs.size()), 5);
    ASSERT_TRUE(layout.total_width > 0);
    ASSERT_TRUE(layout.total_height > 0);
    return true;
}

TEST(text_richtext_set_style) {
    auto font = Font::create_builtin();
    TextStyle base;
    base.font = font;
    base.font_size = 12.0f;
    base.bold = false;

    RichText rt("Hello World", base);

    TextStyle bold_style = base;
    bold_style.bold = true;
    rt.set_style(6, 5, bold_style); // "World" becomes bold

    ASSERT_TRUE(rt.plain_text() == "Hello World");

    bool found_bold = false;
    for (auto& r : rt.runs()) {
        if (r.text == "World") {
            ASSERT_TRUE(r.style.bold);
            found_bold = true;
        }
    }
    ASSERT_TRUE(found_bold);
    return true;
}

// ============================================================
// Subtitle tests
// ============================================================

static const char* SAMPLE_SRT =
    "1\n"
    "00:00:01,000 --> 00:00:04,000\n"
    "Hello world\n"
    "\n"
    "2\n"
    "00:00:05,000 --> 00:00:08,000\n"
    "Second subtitle\n"
    "\n";

TEST(text_subtitle_parse_srt) {
    auto result = SubtitleTrack::parse_srt(SAMPLE_SRT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    ASSERT_EQ(track.entry_count(), 2);
    ASSERT_TRUE(track.entries()[0].text == "Hello world");
    ASSERT_TRUE(track.entries()[1].text == "Second subtitle");
    ASSERT_NEAR(track.entries()[0].start_time, 1.0, 0.01);
    ASSERT_NEAR(track.entries()[0].end_time, 4.0, 0.01);
    ASSERT_NEAR(track.entries()[1].start_time, 5.0, 0.01);
    ASSERT_NEAR(track.entries()[1].end_time, 8.0, 0.01);
    return true;
}

TEST(text_subtitle_entry_at) {
    auto result = SubtitleTrack::parse_srt(SAMPLE_SRT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    // At 2.0s should find first entry
    auto* e1 = track.entry_at(2.0);
    ASSERT_TRUE(e1 != nullptr);
    ASSERT_TRUE(e1->text == "Hello world");

    // At 6.0s should find second entry
    auto* e2 = track.entry_at(6.0);
    ASSERT_TRUE(e2 != nullptr);
    ASSERT_TRUE(e2->text == "Second subtitle");

    // At 4.5s should find nothing (gap between entries)
    auto* e3 = track.entry_at(4.5);
    ASSERT_TRUE(e3 == nullptr);

    // At 0.0s should find nothing
    auto* e4 = track.entry_at(0.0);
    ASSERT_TRUE(e4 == nullptr);

    // At 10.0s should find nothing
    auto* e5 = track.entry_at(10.0);
    ASSERT_TRUE(e5 == nullptr);
    return true;
}

TEST(text_subtitle_to_srt_roundtrip) {
    auto result = SubtitleTrack::parse_srt(SAMPLE_SRT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    std::string exported = track.to_srt();

    // Re-parse
    auto result2 = SubtitleTrack::parse_srt(exported);
    ASSERT_TRUE(result2.ok());
    auto track2 = result2.value();

    ASSERT_EQ(track2.entry_count(), 2);
    ASSERT_TRUE(track2.entries()[0].text == "Hello world");
    ASSERT_TRUE(track2.entries()[1].text == "Second subtitle");
    ASSERT_NEAR(track2.entries()[0].start_time, 1.0, 0.01);
    ASSERT_NEAR(track2.entries()[1].end_time, 8.0, 0.01);
    return true;
}

static const char* SAMPLE_VTT =
    "WEBVTT\n"
    "\n"
    "00:00:01.000 --> 00:00:04.000\n"
    "Hello world\n"
    "\n"
    "00:00:05.000 --> 00:00:08.000\n"
    "Second subtitle\n"
    "\n";

TEST(text_subtitle_parse_vtt) {
    auto result = SubtitleTrack::parse_vtt(SAMPLE_VTT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    ASSERT_EQ(track.entry_count(), 2);
    ASSERT_TRUE(track.entries()[0].text == "Hello world");
    ASSERT_TRUE(track.entries()[1].text == "Second subtitle");
    ASSERT_NEAR(track.entries()[0].start_time, 1.0, 0.01);
    ASSERT_NEAR(track.entries()[0].end_time, 4.0, 0.01);
    return true;
}

TEST(text_subtitle_to_vtt) {
    auto result = SubtitleTrack::parse_srt(SAMPLE_SRT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    std::string vtt = track.to_vtt();
    ASSERT_TRUE(vtt.find("WEBVTT") != std::string::npos);
    ASSERT_TRUE(vtt.find("Hello world") != std::string::npos);
    ASSERT_TRUE(vtt.find("-->") != std::string::npos);
    return true;
}

TEST(text_subtitle_shift_time) {
    auto result = SubtitleTrack::parse_srt(SAMPLE_SRT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    track.shift_time(2.0);
    ASSERT_NEAR(track.entries()[0].start_time, 3.0, 0.01);
    ASSERT_NEAR(track.entries()[0].end_time, 6.0, 0.01);
    ASSERT_NEAR(track.entries()[1].start_time, 7.0, 0.01);
    ASSERT_NEAR(track.entries()[1].end_time, 10.0, 0.01);

    // Shift negative, clamped to 0
    track.shift_time(-100.0);
    ASSERT_NEAR(track.entries()[0].start_time, 0.0, 0.01);
    ASSERT_NEAR(track.entries()[0].end_time, 0.0, 0.01);
    return true;
}

TEST(text_subtitle_scale_time) {
    auto result = SubtitleTrack::parse_srt(SAMPLE_SRT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    track.scale_time(2.0);
    ASSERT_NEAR(track.entries()[0].start_time, 2.0, 0.01);
    ASSERT_NEAR(track.entries()[0].end_time, 8.0, 0.01);
    ASSERT_NEAR(track.entries()[1].start_time, 10.0, 0.01);
    ASSERT_NEAR(track.entries()[1].end_time, 16.0, 0.01);
    return true;
}

TEST(text_subtitle_scale_time_zero_noop) {
    auto result = SubtitleTrack::parse_srt(SAMPLE_SRT);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    f64 orig_start = track.entries()[0].start_time;
    track.scale_time(0.0); // should be no-op
    ASSERT_NEAR(track.entries()[0].start_time, orig_start, 0.01);
    return true;
}

TEST(text_subtitle_empty_track) {
    SubtitleTrack track;
    ASSERT_EQ(track.entry_count(), 0);
    ASSERT_TRUE(track.entry_at(1.0) == nullptr);
    ASSERT_TRUE(track.to_srt().empty());

    std::string vtt = track.to_vtt();
    ASSERT_TRUE(vtt.find("WEBVTT") != std::string::npos);
    return true;
}

TEST(text_subtitle_add_remove) {
    SubtitleTrack track;

    SubtitleEntry e1;
    e1.index = 1;
    e1.start_time = 1.0;
    e1.end_time = 3.0;
    e1.text = "First";
    track.add_entry(e1);

    SubtitleEntry e2;
    e2.index = 2;
    e2.start_time = 5.0;
    e2.end_time = 7.0;
    e2.text = "Second";
    track.add_entry(e2);

    ASSERT_EQ(track.entry_count(), 2);

    track.remove_entry(1);
    ASSERT_EQ(track.entry_count(), 1);
    ASSERT_TRUE(track.entries()[0].text == "Second");

    track.clear();
    ASSERT_EQ(track.entry_count(), 0);
    return true;
}

TEST(text_subtitle_add_sorted) {
    SubtitleTrack track;

    SubtitleEntry e2;
    e2.index = 2;
    e2.start_time = 5.0;
    e2.end_time = 7.0;
    e2.text = "Second";
    track.add_entry(e2);

    SubtitleEntry e1;
    e1.index = 1;
    e1.start_time = 1.0;
    e1.end_time = 3.0;
    e1.text = "First";
    track.add_entry(e1);

    // Should be sorted by start_time
    ASSERT_EQ(track.entry_count(), 2);
    ASSERT_TRUE(track.entries()[0].text == "First");
    ASSERT_TRUE(track.entries()[1].text == "Second");
    return true;
}

TEST(text_subtitle_multiline_srt) {
    const char* srt =
        "1\n"
        "00:00:01,000 --> 00:00:04,000\n"
        "Line one\n"
        "Line two\n"
        "\n";

    auto result = SubtitleTrack::parse_srt(srt);
    ASSERT_TRUE(result.ok());
    auto track = result.value();

    ASSERT_EQ(track.entry_count(), 1);
    ASSERT_TRUE(track.entries()[0].text == "Line one\nLine two");
    return true;
}

TEST(text_subtitle_vtt_missing_header) {
    auto result = SubtitleTrack::parse_vtt("not a vtt file\n");
    ASSERT_TRUE(!result.ok());
    return true;
}
