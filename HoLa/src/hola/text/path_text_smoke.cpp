#include "hola/text/path_text.h"

#include "hola/img/convert.h"
#include "hola/text/font.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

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

TextStyle make_style(u32 color = 0xFFFFFFFF, f32 font_size = 10.0f) {
    TextStyle style;
    style.font = Font::create_builtin();
    style.font_size = font_size;
    style.color = color;
    return style;
}

geo::Path make_horizontal_path(f32 width, f32 y = 10.0f) {
    geo::Path path;
    path.move_to(0.0f, y);
    path.line_to(width, y);
    return path;
}

geo::Path make_vertical_path(f32 height, f32 x = 10.0f) {
    geo::Path path;
    path.move_to(x, 0.0f);
    path.line_to(x, height);
    return path;
}

bool has_nonzero_alpha(const img::Image& image) {
    if (image.format() != PixelFormat::RGBA8) {
        return false;
    }

    for (i32 y = 0; y < image.height(); ++y) {
        const u8* row = image.row(y);
        for (i32 x = 0; x < image.width(); ++x) {
            f32 r = 0.0f;
            f32 g = 0.0f;
            f32 b = 0.0f;
            f32 a = 0.0f;
            img::unpack_pixel(row + x * 4, image.format(), r, g, b, a);
            if (a > 0.0f) {
                return true;
            }
        }
    }

    return false;
}

void assert_horizontal_path_layout() {
    const TextStyle style = make_style();
    const auto layout = layout_on_path("AB", style, make_horizontal_path(60.0f));

    require(layout.total_codepoints == 2, "path text should count both codepoints");
    require(layout.consumed_codepoints == 2, "path text should place both codepoints on a long path");
    require(!layout.overflowed(), "path text should not overflow when the contour is long enough");
    require_close(layout.total_advance, 12.0f, 0.001f,
                  "path text should accumulate the logical advances");
    require_close(layout.path_length, 60.0f, 0.001f,
                  "path text should measure the selected contour length");
    require(layout.glyphs.size() == 2, "path text should emit one glyph entry per visible codepoint");
    require_close(layout.glyphs[0].position.x, 0.0f, 0.001f,
                  "left-aligned path text should start at the contour origin");
    require_close(layout.glyphs[0].position.y, 10.0f, 0.001f,
                  "horizontal path text should preserve the path y position");
    require_close(layout.glyphs[1].position.x, 6.0f, 0.001f,
                  "the second glyph should advance by one builtin glyph width");
    require_close(layout.glyphs[1].path_offset, 6.0f, 0.001f,
                  "path offsets should track the glyph origin distance");
    require_close(layout.glyphs[0].rotation, 0.0f, 0.001f,
                  "horizontal path text should not rotate glyphs");

    const auto bounds = layout.bounding_box();
    require(bounds.w > 0.0f && bounds.h > 0.0f,
            "path text bounding boxes should be non-empty when glyph outlines exist");
}

void assert_alignment_and_reverse_layout() {
    const TextStyle style = make_style();

    PathTextParams centered;
    centered.alignment = PathTextParams::Align::Center;
    const auto centered_layout = layout_on_path("AB", style, make_horizontal_path(60.0f), centered);
    require_close(centered_layout.glyphs[0].position.x, 24.0f, 0.001f,
                  "center alignment should shift the first glyph origin to the middle of the contour");
    require_close(centered_layout.glyphs[1].position.x, 30.0f, 0.001f,
                  "center alignment should preserve glyph spacing after the shift");

    PathTextParams reversed;
    reversed.reverse = true;
    const auto reversed_layout = layout_on_path("AB", style, make_horizontal_path(60.0f), reversed);
    require_close(reversed_layout.glyphs[0].position.x, 60.0f, 0.001f,
                  "reversed path text should anchor the first glyph at the contour end");
    require_close(reversed_layout.glyphs[1].position.x, 54.0f, 0.001f,
                  "reversed path text should march backward along the contour");
    require(std::fabs(std::fabs(reversed_layout.glyphs[0].rotation) - 180.0f) <= 0.001f,
            "reversed path text should rotate glyphs to face the reverse tangent");
}

void assert_right_alignment_and_unrotated_path_layout() {
    const TextStyle style = make_style();

    PathTextParams right_aligned;
    right_aligned.alignment = PathTextParams::Align::Right;
    const auto right_layout = layout_on_path("AB", style, make_horizontal_path(60.0f), right_aligned);
    require_close(right_layout.glyphs[0].position.x, 48.0f, 0.001f,
                  "right alignment should shift the first glyph origin to the contour end band");
    require_close(right_layout.glyphs[1].position.x, 54.0f, 0.001f,
                  "right alignment should preserve glyph spacing after the shift");

    PathTextParams unrotated;
    unrotated.align_to_path = false;
    const auto unrotated_layout = layout_on_path("AB", style, make_vertical_path(60.0f), unrotated);
    require(unrotated_layout.glyphs.size() == 2,
            "unrotated path text should still emit glyphs along the contour");
    require_close(unrotated_layout.glyphs[0].position.x, 10.0f, 0.001f,
                  "unrotated path text should still sample positions on the underlying path");
    require_close(unrotated_layout.glyphs[0].position.y, 0.0f, 0.001f,
                  "unrotated path text should place the first glyph at the contour origin");
    require_close(unrotated_layout.glyphs[1].position.y, 6.0f, 0.001f,
                  "unrotated path text should keep advancing along the contour");
    require_close(unrotated_layout.glyphs[0].rotation, 0.0f, 0.001f,
                  "align_to_path=false should suppress tangent-based glyph rotation");
    require_close(unrotated_layout.glyphs[1].rotation, 0.0f, 0.001f,
                  "align_to_path=false should keep later glyphs upright as well");
}

void assert_letter_spacing_affects_path_layout() {
    TextStyle style = make_style();
    style.letter_spacing = 1.0f;

    PathTextParams spaced;
    spaced.letter_spacing = 2.0f;
    const auto layout = layout_on_path("AB", style, make_horizontal_path(60.0f), spaced);

    require(layout.glyphs.size() == 2,
            "letter-spaced path text should still emit every glyph on a long path");
    require_close(layout.total_advance, 18.0f, 0.001f,
                  "path text total advance should include both style and path-specific letter spacing");
    require_close(layout.glyphs[0].position.x, 0.0f, 0.001f,
                  "letter spacing should not move the first glyph off the contour origin");
    require_close(layout.glyphs[1].position.x, 9.0f, 0.001f,
                  "path-specific letter spacing should widen later glyph placement");
    require_close(layout.glyphs[1].path_offset, 9.0f, 0.001f,
                  "path offsets should reflect the widened glyph origin distance");
}

void assert_longest_contour_offset_and_overflow() {
    const TextStyle style = make_style();

    geo::Path multi_contour;
    multi_contour.move_to(0.0f, 0.0f);
    multi_contour.line_to(10.0f, 0.0f);
    multi_contour.move_to(100.0f, 20.0f);
    multi_contour.line_to(160.0f, 20.0f);

    PathTextParams offset;
    offset.perpendicular_offset = 5.0f;
    const auto layout = layout_on_path("AB", style, multi_contour, offset);
    require_close(layout.path_length, 60.0f, 0.001f,
                  "path text should select the longest drawable contour");
    require_close(layout.glyphs[0].position.x, 100.0f, 0.001f,
                  "path text should place glyphs on the selected contour");
    require_close(layout.glyphs[0].position.y, 25.0f, 0.001f,
                  "perpendicular offsets should move glyphs along the contour normal");

    const auto overflow = layout_on_path("ABCD", style, make_horizontal_path(12.0f));
    require(overflow.overflowed(), "short contours should report path overflow");
    require(overflow.overflow_codepoint == 2,
            "path overflow should identify the first codepoint that does not fit");
    require(overflow.consumed_codepoints == 2,
            "path overflow should keep only the glyphs that fully fit");
    require(overflow.glyphs.size() == 2,
            "path overflow should truncate trailing glyphs instead of stacking them at the end");
}

void assert_non_truncating_layout_extrapolates_past_contour_endpoints() {
    const TextStyle style = make_style();

    PathTextParams leading;
    leading.start_offset = -6.0f;
    leading.truncate_to_fit = false;
    const auto before_start = layout_on_path("ABC", style, make_horizontal_path(60.0f), leading);
    require(!before_start.overflowed(),
            "non-truncating path text should not report overflow before the contour start");
    require(before_start.consumed_codepoints == 3 && before_start.glyphs.size() == 3,
            "non-truncating path text should place every glyph even when starting before the path");
    require_close(before_start.glyphs[0].position.x, -6.0f, 0.001f,
                  "non-truncating path text should extrapolate before the contour start");
    require_close(before_start.glyphs[1].position.x, 0.0f, 0.001f,
                  "non-truncating path text should re-enter the contour at the start point");
    require_close(before_start.glyphs[2].position.x, 6.0f, 0.001f,
                  "non-truncating path text should continue advancing after re-entering the contour");

    PathTextParams trailing;
    trailing.start_offset = 54.0f;
    trailing.truncate_to_fit = false;
    const auto beyond_end = layout_on_path("ABC", style, make_horizontal_path(60.0f), trailing);
    require(!beyond_end.overflowed(),
            "non-truncating path text should not report overflow past the contour end");
    require(beyond_end.consumed_codepoints == 3 && beyond_end.glyphs.size() == 3,
            "non-truncating path text should keep every glyph beyond the contour end");
    require_close(beyond_end.glyphs[0].position.x, 54.0f, 0.001f,
                  "non-truncating path text should preserve on-contour placement near the end");
    require_close(beyond_end.glyphs[1].position.x, 60.0f, 0.001f,
                  "non-truncating path text should still place the boundary glyph at the contour end");
    require_close(beyond_end.glyphs[2].position.x, 66.0f, 0.001f,
                  "non-truncating path text should extrapolate past the contour end");
    require_close(beyond_end.glyphs[2].path_offset, 66.0f, 0.001f,
                  "path offsets should preserve the true extrapolated glyph origin");
}

void assert_path_text_rendering() {
    const TextStyle style = make_style(0xFFFFFFFF, 12.0f);

    geo::Path path;
    path.move_to(8.0f, 30.0f);
    path.quad_to(32.0f, 8.0f, 56.0f, 30.0f);

    PathTextParams params;
    params.perpendicular_offset = -2.0f;

    const auto rendered = render_path_text("Curve", style, path, params, 80, 48);
    require(rendered.ok(), "render_path_text should succeed for builtin font outlines");
    require(rendered.value() != nullptr, "render_path_text should return an image");
    require(rendered.value()->width() == 80 && rendered.value()->height() == 48,
            "render_path_text should preserve the requested output size");
    require(has_nonzero_alpha(*rendered.value()),
            "render_path_text should draw visible pixels for outlined glyphs");
}

} // namespace

int main() {
    assert_horizontal_path_layout();
    assert_alignment_and_reverse_layout();
    assert_right_alignment_and_unrotated_path_layout();
    assert_letter_spacing_affects_path_layout();
    assert_longest_contour_offset_and_overflow();
    assert_non_truncating_layout_extrapolates_past_contour_endpoints();
    assert_path_text_rendering();
    std::cout << "path_text_smoke_ok" << std::endl;
    return 0;
}
