#include "hola/text/text_flow.h"

#include "hola/text/font.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using namespace hola;
using namespace hola::text;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_close(f32 actual,
                   f32 expected,
                   f32 tolerance,
                   const std::string& message) {
    if (std::fabs(actual - expected) > tolerance) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

TextStyle make_style(u32 color = 0xFFFFFFFF, f32 font_size = 10.0f) {
    TextStyle style;
    style.font = Font::create_builtin();
    style.font_size = font_size;
    style.color = color;
    style.line_spacing = 1.2f;
    return style;
}

void assert_plain_flow_across_regions() {
    const TextStyle style = make_style();
    const std::vector<TextFlowRegion> regions = {
        {{0.0f, 0.0f, 15.0f, 12.0f}, {}},
        {{0.0f, 16.0f, 15.0f, 24.0f}, {}}
    };

    const auto flow = layout_text_flow("AB CD EF", style, regions);
    require(!flow.overflowed(), "plain text flow should fit across the provided regions");
    require(flow.region_count_used == 2, "plain text flow should use two regions");
    require(static_cast<i32>(flow.lines.size()) == 3, "plain text flow should produce three lines");
    require(flow.lines[0].region_index == 0, "first line should stay in the first region");
    require(flow.lines[1].region_index == 1 && flow.lines[2].region_index == 1,
            "remaining lines should continue in the second region");
    require(flow.consumed_codepoints == flow.total_codepoints,
            "plain text flow should consume all codepoints when there is no overflow");

    const auto bounds = flow.bounding_rect();
    require(bounds.width > 0.0f && bounds.height > 0.0f,
            "plain text flow should report a visible bounding rect");

    const auto layout = flow.to_text_layout();
    require(layout.line_count == 3, "text flow should convert back to a three-line text layout");
}

void assert_rich_text_wraps_within_runs() {
    const TextStyle base = make_style(0xFFFFFFFF);
    const TextStyle accent = make_style(0x00FF00FF);

    RichText rich_text;
    rich_text.add_run("AB CD", base);
    rich_text.add_run(" EF", accent);

    const auto flow = layout_rich_text_flow(rich_text, geo::LayoutRect{0.0f, 0.0f, 15.0f, 64.0f});
    require(static_cast<i32>(flow.lines.size()) == 3,
            "rich text flow should wrap within runs instead of treating each run as atomic");
    require(!flow.glyphs.empty(), "rich text flow should produce glyphs");
    require(flow.glyphs.front().glyph.color == base.color,
            "rich text flow should preserve the first run color");
    require(flow.glyphs.back().glyph.color == accent.color,
            "rich text flow should preserve the later run color");

    const auto layout = rich_text.layout(15.0f);
    require(layout.line_count == 3,
            "RichText::layout should reuse flow layout and wrap mixed-style text correctly");
}

void assert_rich_text_markup_parses_styles() {
    const TextStyle base = make_style(0xFFFFFFFF, 14.0f);
    const auto rich_text = RichText::from_markup("plain **bold** *italic* __under__", base);
    const auto& runs = rich_text.runs();

    require(rich_text.plain_text() == "plain bold italic under",
            "markup parser should strip style markers from the plain text");
    require(runs.size() == 6,
            "markup parser should keep plain, bold, italic, and underline spans distinct");
    require(runs[0].text == "plain " && !runs[0].style.bold && !runs[0].style.italic &&
                !runs[0].style.underline,
            "markup parser should keep the leading run on the base style");
    require(runs[1].text == "bold" && runs[1].style.bold,
            "markup parser should enable bold inside ** markers");
    require(runs[3].text == "italic" && runs[3].style.italic,
            "markup parser should enable italic inside * markers");
    require(runs[5].text == "under" && runs[5].style.underline,
            "markup parser should enable underline inside __ markers");
}

void assert_rich_text_html_parses_styles() {
    const TextStyle base = make_style(0xFFFFFFFF, 12.0f);
    const auto rich_text = require_ok(
        RichText::from_html("pre <b>bold</b> <color=#112233>tint</color><br><size=24>big</size>",
                            base),
        "HTML-like parser should accept basic style tags");
    const auto& runs = rich_text.runs();

    require(rich_text.plain_text() == "pre bold tint\nbig",
            "HTML-like parser should preserve text content and line breaks");
    require(runs.size() == 6,
            "HTML-like parser should keep parsed style spans distinct");
    require(runs[1].text == "bold" && runs[1].style.bold,
            "HTML-like parser should enable bold inside <b>");
    require(runs[3].text == "tint" && runs[3].style.color == 0x112233FF,
            "HTML-like parser should decode #RRGGBB colors to RGBA");
    require(runs[4].text == "\n",
            "HTML-like parser should emit a newline run for <br>");
    require(runs[5].text == "big",
            "HTML-like parser should keep trailing text after style tags");
    require_close(runs[5].style.font_size, 24.0f, 0.001f,
                  "HTML-like parser should decode numeric <size> tags");
}

void assert_rich_text_html_decodes_entities_in_text_nodes() {
    const TextStyle base = make_style(0xFFFFFFFF, 12.0f);
    const auto rich_text = require_ok(
        RichText::from_html("show &lt;tag&gt; <b>&amp;</b> &quot;quote&quot; &#33; &#x41; &apos;ok&apos;",
                            base),
        "HTML-like parser should decode entities in text nodes");
    const auto& runs = rich_text.runs();

    require(rich_text.plain_text() == "show <tag> & \"quote\" ! A 'ok'",
            "HTML-like parser should decode named and numeric entities without turning them into tags");
    require(runs.size() == 3,
            "entity decoding should preserve run boundaries around actual style tags");
    require(runs[0].text == "show <tag> ",
            "entity decoding should apply to plain text before a style tag");
    require(runs[1].text == "&" && runs[1].style.bold,
            "entity decoding should also apply inside styled runs");
    require(runs[2].text == " \"quote\" ! A 'ok'",
            "entity decoding should continue after styled runs");
}

void assert_rich_text_html_rejects_invalid_markup() {
    const TextStyle base = make_style(0xFFFFFFFF, 12.0f);

    require(!RichText::from_html("<b>bold", base).ok(),
            "HTML-like parser should reject unclosed tags");
    require(!RichText::from_html("<b>bold</i>", base).ok(),
            "HTML-like parser should reject mismatched closing tags");
    require(!RichText::from_html("<color=oops>bad</color>", base).ok(),
            "HTML-like parser should reject invalid color tags");
    require(!RichText::from_html("<color=#11-2233>bad</color>", base).ok(),
            "HTML-like parser should reject punctuated hex colors instead of normalizing them");
    require(!RichText::from_html("<color=#112233zz>bad</color>", base).ok(),
            "HTML-like parser should reject trailing invalid digits in hex color tags");
    require(!RichText::from_html("<span>bad</span>", base).ok(),
            "HTML-like parser should reject unsupported tags");
}

void assert_rich_text_set_style_splits_and_merges_runs() {
    const TextStyle base = make_style(0xFFFFFFFF, 12.0f);
    TextStyle accent = make_style(0x55CCFFFF, 12.0f);
    accent.underline = true;

    RichText rich_text("abcdef", base);
    rich_text.set_style(2, 2, accent);

    const auto& split_runs = rich_text.runs();
    require(split_runs.size() == 3,
            "set_style should split a plain run around the styled range");
    require(rich_text.plain_text() == "abcdef",
            "set_style should preserve the original plain text");
    require(split_runs[0].text == "ab" && split_runs[0].start_index == 0 && split_runs[0].length == 2,
            "set_style should preserve the leading segment metadata");
    require(split_runs[1].text == "cd" && split_runs[1].style.underline &&
                split_runs[1].start_index == 2 && split_runs[1].length == 2,
            "set_style should apply the requested style to the middle segment");
    require(split_runs[2].text == "ef" && split_runs[2].start_index == 4 && split_runs[2].length == 2,
            "set_style should preserve the trailing segment metadata");

    rich_text.set_style(4, 2, accent);
    const auto& merged_runs = rich_text.runs();
    require(merged_runs.size() == 2,
            "set_style should merge adjacent runs when the resulting styles match");
    require(merged_runs[1].text == "cdef" && merged_runs[1].start_index == 2 &&
                merged_runs[1].length == 4 && merged_runs[1].style.underline,
            "set_style should extend the styled span without leaving redundant run boundaries");
}

void assert_overflow_is_reported() {
    const TextStyle style = make_style();
    const auto flow = layout_text_flow("AB CD EF", style, geo::LayoutRect{0.0f, 0.0f, 15.0f, 8.0f});

    require(flow.overflowed(), "small regions should report overflow");
    require(flow.overflow_codepoint >= 0 && flow.overflow_codepoint < flow.total_codepoints,
            "overflow should identify a valid codepoint index");
    require(flow.consumed_codepoints < flow.total_codepoints,
            "overflowing flow should leave some codepoints unconsumed");
}

void assert_baseline_grid_snaps_lines_across_regions() {
    const TextStyle style = make_style();
    const std::vector<TextFlowRegion> regions = {
        {{0.0f, 0.0f, 15.0f, 14.0f}, {}},
        {{0.0f, 16.0f, 15.0f, 30.0f}, {}},
    };

    TextFlowOptions options;
    options.baseline_grid.enabled = true;
    options.baseline_grid.spacing = 14.0f;
    options.baseline_grid.offset = 10.0f;

    const auto flow = layout_text_flow("AB CD EF", style, regions, options);
    require(!flow.overflowed(), "baseline-grid flow should still fit across the provided regions");
    require(static_cast<i32>(flow.lines.size()) == 3,
            "baseline-grid flow should preserve the wrapped line count");
    require(flow.lines[0].region_index == 0, "first baseline-snapped line should stay in region 0");
    require(flow.lines[1].region_index == 1 && flow.lines[2].region_index == 1,
            "later baseline-snapped lines should continue in region 1");

    require_close(flow.lines[0].baseline, 10.0f, 0.001f,
                  "first line baseline should snap to the first grid line");
    require_close(flow.lines[1].baseline, 24.0f, 0.001f,
                  "second line baseline should snap to the next grid line");
    require_close(flow.lines[2].baseline, 38.0f, 0.001f,
                  "third line baseline should keep the same global grid cadence");
    require(flow.lines[0].baseline_index == 0 &&
                flow.lines[1].baseline_index == 1 &&
                flow.lines[2].baseline_index == 2,
            "baseline-snapped lines should expose the resolved grid indexes");
}

void assert_auto_fit_resolves_overflow() {
    const TextStyle style = make_style(0xFFFFFFFF, 24.0f);
    const geo::LayoutRect region{0.0f, 0.0f, 60.0f, 28.0f};

    TextFlowFitOptions options;
    options.min_scale = 0.25f;
    options.max_scale = 1.0f;
    options.precision = 0.02f;

    const auto fit = fit_text_flow("AB CD EF GH", style, region, options);
    require(fit.fit_succeeded, "auto-fit flow should find a fitting scale");
    require(fit.resolved_scale < 1.0f, "auto-fit flow should shrink oversized text");
    require(!fit.layout.overflowed(), "auto-fit flow should clear overflow");
}

void assert_rich_text_auto_fit_preserves_styles_across_generated_columns() {
    const TextStyle base = make_style(0xFFFFFFFF, 20.0f);
    TextStyle accent = make_style(0x22DD88FF, 20.0f);
    accent.bold = true;

    RichText rich_text;
    rich_text.add_run("AB CD", base);
    rich_text.add_run(" EF GH", accent);

    const auto columns = require_ok(
        make_text_flow_column_regions(geo::LayoutRect{0.0f, 0.0f, 38.0f, 28.0f}, 2, 8.0f),
        "building narrow rich-text test columns failed");

    const auto overflow = layout_rich_text_flow(rich_text, columns);
    require(overflow.overflowed(),
            "full-size rich text should overflow narrow generated columns");

    TextFlowFitOptions options;
    options.min_scale = 0.5f;
    options.max_scale = 1.0f;
    options.precision = 0.01f;
    options.max_iterations = 16;

    const auto fit = fit_rich_text_flow(rich_text, columns, options);
    require(fit.fit_succeeded,
            "rich-text auto-fit should find a smaller scale across generated columns");
    require(fit.resolved_scale < 1.0f,
            "rich-text auto-fit across generated columns should shrink text");
    require(!fit.layout.overflowed(), "fitted rich-text column flow should clear overflow");
    require(fit.layout.consumed_codepoints == fit.layout.total_codepoints,
            "fitted rich-text column flow should consume all codepoints");
    require(!fit.layout.glyphs.empty(), "fitted rich-text flow should still emit glyphs");
    require(fit.layout.glyphs.front().glyph.color == base.color,
            "rich-text auto-fit should preserve the leading run style");
    require(fit.layout.glyphs.back().glyph.color == accent.color,
            "rich-text auto-fit should preserve the trailing run style");
}

void assert_column_region_helpers() {
    const auto bounds = geo::make_layout_bounds({0.0f, 0.0f, 210.0f, 297.0f},
                                                {},
                                                geo::LayoutInsets::uniform(12.0f));

    const auto columns = require_ok(
        make_text_flow_column_regions(bounds,
                                      2,
                                      8.0f,
                                      geo::LayoutSurfaceArea::SafeBox,
                                      {},
                                      geo::LayoutInsets::uniform(2.0f)),
        "building text flow columns from safe area failed");

    require(columns.size() == 2, "safe-area helper should yield two columns");
    require_close(columns[0].frame.x, 12.0f, 0.001f,
                  "first column should begin at the safe-area inset");
    require_close(columns[0].frame.width, 89.0f, 0.001f,
                  "safe area should split evenly across two columns");
    require_close(columns[1].frame.x, 109.0f, 0.001f,
                  "second column should account for the gutter");
    require_close(columns[0].content_rect().width, 85.0f, 0.001f,
                  "cell padding should reduce content width");

    geo::LayoutGridSpec grid;
    grid.columns = 2;
    grid.rows = 2;
    grid.column_gutter = 10.0f;
    grid.row_gutter = 6.0f;
    grid.traversal = geo::LayoutTraversal::ColumnMajor;

    const auto grid_regions = require_ok(
        make_text_flow_grid_regions({0.0f, 0.0f, 50.0f, 34.0f},
                                    grid,
                                    geo::LayoutInsets::uniform(1.0f)),
        "building text flow grid regions failed");

    require(grid_regions.size() == 4, "2x2 grid helper should create four regions");
    require_close(grid_regions[0].frame.x, 0.0f, 0.001f,
                  "column-major grid should start in the first column");
    require_close(grid_regions[0].frame.y, 0.0f, 0.001f,
                  "column-major grid should start in the first row");
    require_close(grid_regions[1].frame.x, 0.0f, 0.001f,
                  "column-major ordering should keep the first column first");
    require_close(grid_regions[1].frame.y, 20.0f, 0.001f,
                  "column-major ordering should step to the next row");
    require_close(grid_regions[2].frame.x, 30.0f, 0.001f,
                  "column-major ordering should then advance to the second column");
}

void assert_auto_fit_across_generated_columns() {
    const TextStyle style = make_style();
    const auto columns = require_ok(
        make_text_flow_column_regions(geo::LayoutRect{0.0f, 0.0f, 38.0f, 8.0f}, 2, 8.0f),
        "building narrow test columns failed");

    const auto overflow = layout_text_flow("AB CD EF", style, columns);
    require(overflow.overflowed(), "full-size text should overflow narrow generated columns");

    TextFlowFitOptions options;
    options.min_scale = 0.5f;
    options.max_scale = 1.0f;
    options.precision = 0.01f;
    options.max_iterations = 16;

    const auto fit = fit_text_flow("AB CD EF", style, columns, options);
    require(fit.fit_succeeded, "auto-fit should find a smaller scale across generated columns");
    require(fit.resolved_scale < 1.0f, "auto-fit across generated columns should shrink text");
    require(!fit.layout.overflowed(), "fitted column flow should clear overflow");
    require(fit.layout.consumed_codepoints == fit.layout.total_codepoints,
            "fitted column flow should consume all codepoints");
}

} // namespace

int main() {
    assert_plain_flow_across_regions();
    assert_rich_text_wraps_within_runs();
    assert_rich_text_markup_parses_styles();
    assert_rich_text_html_parses_styles();
    assert_rich_text_html_decodes_entities_in_text_nodes();
    assert_rich_text_html_rejects_invalid_markup();
    assert_rich_text_set_style_splits_and_merges_runs();
    assert_overflow_is_reported();
    assert_baseline_grid_snaps_lines_across_regions();
    assert_auto_fit_resolves_overflow();
    assert_rich_text_auto_fit_preserves_styles_across_generated_columns();
    assert_column_region_helpers();
    assert_auto_fit_across_generated_columns();
    std::cout << "text_flow_smoke_ok" << std::endl;
    return 0;
}
