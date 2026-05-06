#include "hola/text/text_animation.h"

#include "hola/text/font.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <utility>

using namespace hola;
using namespace hola::text;

namespace {

struct AlphaBounds {
    bool valid = false;
    i32 left = 0;
    i32 top = 0;
    i32 right = -1;
    i32 bottom = -1;

    i32 width() const { return valid ? right - left + 1 : 0; }
};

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

TextStyle make_style(u32 color = 0xFFFFFFFF, f32 font_size = 14.0f) {
    TextStyle style;
    style.font = Font::create_builtin();
    style.font_size = font_size;
    style.color = color;
    style.line_spacing = 1.2f;
    return style;
}

AlphaBounds alpha_bounds(const img::Image& image) {
    AlphaBounds bounds;
    for (i32 y = 0; y < image.height(); ++y) {
        const u8* row = image.row(y);
        for (i32 x = 0; x < image.width(); ++x) {
            if (row[x * 4 + 3] == 0) {
                continue;
            }

            if (!bounds.valid) {
                bounds.valid = true;
                bounds.left = bounds.right = x;
                bounds.top = bounds.bottom = y;
            } else {
                bounds.left = std::min(bounds.left, x);
                bounds.right = std::max(bounds.right, x);
                bounds.top = std::min(bounds.top, y);
                bounds.bottom = std::max(bounds.bottom, y);
            }
        }
    }
    return bounds;
}

std::optional<u32> find_opaque_pixel_color(const img::Image& image) {
    for (i32 y = 0; y < image.height(); ++y) {
        const u8* row = image.row(y);
        for (i32 x = 0; x < image.width(); ++x) {
            const u8* pixel = row + x * 4;
            if (pixel[3] == 0xFFu) {
                return (static_cast<u32>(pixel[0]) << 24) |
                       (static_cast<u32>(pixel[1]) << 16) |
                       (static_cast<u32>(pixel[2]) << 8) |
                       static_cast<u32>(pixel[3]);
            }
        }
    }
    return std::nullopt;
}

TextLayout make_layout(std::string_view text = "ABC") {
    return layout_text(text, make_style(), 0.0f);
}

void assert_compute_char_transforms_accepts_empty_animation() {
    const auto layout = make_layout("AB");
    const auto transforms = compute_char_transforms(layout, {}, 0.25);

    require(transforms.size() == 2,
            "compute_char_transforms should still return one transform per glyph without an animation");
    require_close(transforms[0].opacity, 1.0f, 0.001f,
                  "empty animations should fall back to fully visible glyphs");
    require_close(transforms[0].scale, 1.0f, 0.001f,
                  "empty animations should fall back to unit scale");
    require_close(transforms[1].offset.x, 0.0f, 0.001f,
                  "empty animations should fall back to zero x offset");
    require_close(transforms[1].offset.y, 0.0f, 0.001f,
                  "empty animations should fall back to zero y offset");
    require(!transforms[0].override_color && !transforms[1].override_color,
            "empty animations should not request color overrides");
}

void assert_typewriter_and_fade_timings() {
    const auto layout = make_layout();

    const auto typewriter = compute_char_transforms(layout, text_anims::typewriter(2.0), 0.40);
    require(typewriter.size() == 3,
            "typewriter transforms should match the glyph count");
    require_close(typewriter[0].opacity, 1.0f, 0.001f,
                  "typewriter should reveal the first glyph immediately");
    require_close(typewriter[1].opacity, 0.0f, 0.001f,
                  "typewriter should keep later glyphs hidden until their reveal time");
    require_close(typewriter[2].opacity, 0.0f, 0.001f,
                  "typewriter should keep unrevealed trailing glyphs hidden");

    const auto fade_in = compute_char_transforms(layout, text_anims::fade_in(1.0, 0.25), 0.50);
    require_close(fade_in[0].opacity, 0.50f, 0.001f,
                  "fade_in should advance the leading glyph opacity");
    require_close(fade_in[1].opacity, 0.25f, 0.001f,
                  "fade_in should stagger later glyph opacity");
    require_close(fade_in[2].opacity, 0.0f, 0.001f,
                  "fade_in should keep not-yet-started glyphs transparent");

    const auto fade_out = compute_char_transforms(layout, text_anims::fade_out(1.0, 0.25), 0.50);
    require_close(fade_out[0].opacity, 0.50f, 0.001f,
                  "fade_out should reduce the leading glyph opacity over time");
    require_close(fade_out[1].opacity, 0.75f, 0.001f,
                  "fade_out should stagger trailing glyph fade timing");
    require_close(fade_out[2].opacity, 1.0f, 0.001f,
                  "fade_out should leave not-yet-started glyphs fully visible");
}

void assert_scale_rotate_and_bounce_presets_progress_sequentially() {
    const auto layout = make_layout();

    const auto scale_up = compute_char_transforms(layout, text_anims::scale_up(1.0, 0.25), 0.50);
    require(scale_up[0].scale > scale_up[1].scale &&
                scale_up[1].scale > scale_up[2].scale,
            "scale_up should advance glyph scales in staggered order");
    require(scale_up[0].opacity >= scale_up[1].opacity &&
                scale_up[1].opacity >= scale_up[2].opacity,
            "scale_up should advance opacity in the same staggered order");

    const auto rotate_in = compute_char_transforms(layout, text_anims::rotate_in(1.0, 0.25, 90.0f), 0.50);
    require(rotate_in[0].rotation_deg < rotate_in[1].rotation_deg &&
                rotate_in[1].rotation_deg < rotate_in[2].rotation_deg,
            "rotate_in should unwind earlier glyphs sooner than later glyphs");
    require(rotate_in[2].rotation_deg >= 89.0f,
            "rotate_in should keep an unreached trailing glyph near its start angle");

    const auto bounce_in = compute_char_transforms(layout, text_anims::bounce_in(1.0, 0.25, 30.0f), 0.50);
    require(bounce_in[0].offset.y > bounce_in[1].offset.y &&
                bounce_in[1].offset.y > bounce_in[2].offset.y,
            "bounce_in should settle earlier glyphs closer to the baseline");
    require(bounce_in[0].opacity == 1.0f && bounce_in[1].opacity == 1.0f,
            "bounce_in should mark started glyphs as visible");
    require_close(bounce_in[2].opacity, 0.0f, 0.001f,
                  "bounce_in should keep not-yet-started glyphs hidden");
}

void assert_wave_shake_color_cycle_and_karaoke_surface_transforms() {
    const auto layout = make_layout();

    const auto wave = compute_char_transforms(layout, text_anims::wave(10.0f, 2.0f, 3.0f), 0.25);
    require(std::fabs(wave[0].offset.y - wave[1].offset.y) > 0.01f,
            "wave should vary per-glyph offsets along the string");

    const auto shake_a = compute_char_transforms(layout, text_anims::shake(5.0f, 10.0f), 0.25);
    const auto shake_b = compute_char_transforms(layout, text_anims::shake(5.0f, 10.0f), 0.25);
    require_close(shake_a[0].offset.x, shake_b[0].offset.x, 0.001f,
                  "shake should stay deterministic for the same glyph and time");
    require_close(shake_a[1].offset.y, shake_b[1].offset.y, 0.001f,
                  "shake should stay deterministic across repeated evaluation");

    const auto cycle = compute_char_transforms(layout, text_anims::color_cycle(1.0f), 0.25);
    require(cycle[0].override_color && cycle[1].override_color,
            "color_cycle should request per-glyph color overrides");
    require(cycle[0].color != cycle[1].color,
            "color_cycle should vary colors across glyphs");

    const auto karaoke = compute_char_transforms(layout,
                                                 text_anims::karaoke(2.0, 0xFF8800FFu),
                                                 0.60);
    require(karaoke[0].override_color && karaoke[1].override_color &&
                karaoke[2].override_color,
            "karaoke should publish explicit colors for every glyph");
    require(karaoke[0].color == 0xFF8800FFu && karaoke[1].color == 0xFF8800FFu,
            "karaoke should highlight glyphs whose reveal time has passed");
    require(karaoke[2].color == 0xFFFFFFFFu,
            "karaoke should leave trailing glyphs at the default color before reveal");
}

void assert_render_animated_text_surfaces_visibility_and_color_overrides() {
    const TextStyle style = make_style();

    const auto early = require_ok(
        render_animated_text("AB", style, text_anims::typewriter(20.0), 0.0, 96, 48),
        "typewriter render at time zero failed");
    const auto later = require_ok(
        render_animated_text("AB", style, text_anims::typewriter(20.0), 0.10, 96, 48),
        "typewriter render after the second reveal failed");

    const auto early_bounds = alpha_bounds(*early);
    const auto later_bounds = alpha_bounds(*later);
    require(early_bounds.valid && later_bounds.valid,
            "typewriter render should produce visible pixels once the first glyph is available");
    require(later_bounds.width() > early_bounds.width(),
            "typewriter render should widen after later glyphs become visible");

    const auto highlighted = require_ok(
        render_animated_text("A",
                             style,
                             text_anims::karaoke(2.0, 0xFF8800FFu),
                             1.0,
                             64,
                             64),
        "karaoke render should succeed for a highlighted glyph");
    const auto highlighted_color = find_opaque_pixel_color(*highlighted);
    require(highlighted_color.has_value() && highlighted_color.value() == 0xFF8800FFu,
            "karaoke render should apply the highlight color override to rasterized glyphs");

    const auto static_render = require_ok(
        render_animated_text("A", style, {}, 0.0, 64, 64),
        "render_animated_text should accept an empty animation function");
    require(alpha_bounds(*static_render).valid,
            "render_animated_text should still render glyphs when no animation is provided");
}

void assert_render_animated_layout_applies_translation() {
    const TextStyle style = make_style();
    const auto layout = layout_text("A", style, 96.0f);
    require(!layout.glyphs.empty(),
            "render_animated_layout translation smoke requires at least one laid-out glyph");
    require(layout.glyphs[0].glyph_data != nullptr,
            "render_animated_layout translation smoke requires a glyph outline");
    require(!layout.glyphs[0].glyph_data->outline.empty(),
            "render_animated_layout translation smoke requires a non-empty glyph outline");
    const f32 y_base = (96.0f - layout.total_height) * 0.5f;
    const algo::Vec2 baseline_translation{0.0f, y_base};
    const algo::Vec2 shifted_translation{12.0f, y_base + 8.0f};

    const auto baseline = require_ok(
        render_animated_layout(layout, {}, 0.0, 96, 96, baseline_translation),
        "render_animated_layout baseline render failed");
    const auto shifted = require_ok(
        render_animated_layout(layout, {}, 0.0, 96, 96, shifted_translation),
        "render_animated_layout translated render failed");

    const auto baseline_bounds = alpha_bounds(*baseline);
    const auto shifted_bounds = alpha_bounds(*shifted);
    require(baseline_bounds.valid,
            "render_animated_layout should produce visible pixels for the baseline translated layout");
    require(shifted_bounds.valid,
            "render_animated_layout should produce visible pixels for the shifted translated layout");
    require(shifted_bounds.left - baseline_bounds.left == 12,
            "render_animated_layout should shift glyph rasterization horizontally by the requested translation");
    require(shifted_bounds.top - baseline_bounds.top == 8,
            "render_animated_layout should shift glyph rasterization vertically by the requested translation");
}

void assert_invalid_render_arguments_fail_fast() {
    const TextStyle style = make_style();

    require(!render_animated_text("", style, {}, 0.0, 64, 64).ok(),
            "render_animated_text should reject empty text");

    TextStyle missing_font = style;
    missing_font.font.reset();
    require(!render_animated_text("A", missing_font, {}, 0.0, 64, 64).ok(),
            "render_animated_text should reject missing fonts");

    TextStyle zero_font_size = style;
    zero_font_size.font_size = 0.0f;
    require(!render_animated_text("A", zero_font_size, {}, 0.0, 64, 64).ok(),
            "render_animated_text should reject non-positive font sizes");

    require(!render_animated_layout(make_layout("A"), {}, 0.0, 0, 48).ok(),
            "render_animated_layout should reject non-positive output widths");
}

} // namespace

int main() {
    assert_compute_char_transforms_accepts_empty_animation();
    assert_typewriter_and_fade_timings();
    assert_scale_rotate_and_bounce_presets_progress_sequentially();
    assert_wave_shake_color_cycle_and_karaoke_surface_transforms();
    assert_render_animated_text_surfaces_visibility_and_color_overrides();
    assert_render_animated_layout_applies_translation();
    assert_invalid_render_arguments_fail_fast();
    std::cout << "text_animation_smoke_ok" << std::endl;
    return 0;
}
