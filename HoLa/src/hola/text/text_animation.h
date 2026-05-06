// hola/text/text_animation.h - Per-character text animation
#pragma once

#include "hola/text/layout.h"
#include "hola/text/font.h"
#include "hola/algo/vec.h"
#include "hola/core/types.h"
#include <string>
#include <vector>
#include <functional>

namespace hola::text {

// Per-character transform
struct CharTransform {
    algo::Vec2 offset{0, 0};       // position offset
    f32 rotation_deg = 0;
    f32 scale = 1.0f;
    f32 opacity = 1.0f;
    u32 color = 0xFFFFFFFF;        // used only when override_color is true
    bool override_color = false;
};

// Animation function: given char index, total chars, and time, returns transform
using CharAnimFunc = std::function<CharTransform(i32 char_index, i32 total_chars, f64 time)>;

// Built-in text animation presets
namespace text_anims {
    // Typewriter: characters appear one by one
    CharAnimFunc typewriter(f64 chars_per_second = 20.0);

    // Fade in: characters fade in sequentially
    CharAnimFunc fade_in(f64 duration = 1.0, f64 stagger = 0.05);

    // Fade out: characters fade out sequentially
    CharAnimFunc fade_out(f64 duration = 1.0, f64 stagger = 0.05);

    // Scale up: characters scale from 0 to 1 sequentially
    CharAnimFunc scale_up(f64 duration = 0.5, f64 stagger = 0.03);

    // Bounce in: characters bounce in from above
    CharAnimFunc bounce_in(f64 duration = 0.5, f64 stagger = 0.04, f32 height = 50.0f);

    // Wave: characters move in a sine wave pattern
    CharAnimFunc wave(f32 amplitude = 10.0f, f32 frequency = 2.0f, f32 speed = 3.0f);

    // Shake: random jitter per character
    CharAnimFunc shake(f32 intensity = 5.0f, f32 speed = 10.0f);

    // Rotate in: characters rotate from angle to 0
    CharAnimFunc rotate_in(f64 duration = 0.5, f64 stagger = 0.03, f32 start_angle = 90.0f);

    // Color cycle: characters cycle through colors
    CharAnimFunc color_cycle(f32 speed = 1.0f);

    // Karaoke: highlight characters as they're "sung"
    CharAnimFunc karaoke(f64 chars_per_second = 5.0, u32 highlight_color = 0xFFFF00FF);
}

// Apply animation to a text layout, producing per-character transforms
std::vector<CharTransform> compute_char_transforms(
    const TextLayout& layout,
    const CharAnimFunc& anim,
    f64 time);

// Render an already-laid-out text block into a canvas at a specific translation.
Result<std::shared_ptr<img::Image>> render_animated_layout(
    const TextLayout& layout,
    const CharAnimFunc& anim,
    f64 time,
    i32 width, i32 height,
    algo::Vec2 translation = {});

// Render animated text to image
Result<std::shared_ptr<img::Image>> render_animated_text(
    std::string_view text,
    const TextStyle& style,
    const CharAnimFunc& anim,
    f64 time,
    i32 width, i32 height);

} // namespace hola::text
