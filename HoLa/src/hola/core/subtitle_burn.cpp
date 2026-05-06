// hola/core/subtitle_burn.cpp - simple subtitle burn-in helpers
#include "hola/core/subtitle_burn.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace hola::video {

namespace {

std::array<u8, 4> unpack_rgba(u32 color_rgba) {
    return {
        static_cast<u8>((color_rgba >> 24) & 0xFF),
        static_cast<u8>((color_rgba >> 16) & 0xFF),
        static_cast<u8>((color_rgba >> 8) & 0xFF),
        static_cast<u8>(color_rgba & 0xFF),
    };
}

void blend_pixel(VideoFrame& frame, i32 x, i32 y, const std::array<u8, 4>& rgba) {
    u8* pixel = frame.pixel_ptr(x, y);
    if (pixel == nullptr) {
        return;
    }

    const u32 alpha = rgba[3];
    if (alpha == 0) {
        return;
    }

    const auto blend = [alpha](u8 dst, u8 src) -> u8 {
        const u32 inv_alpha = 255u - alpha;
        return static_cast<u8>((static_cast<u32>(dst) * inv_alpha +
                                static_cast<u32>(src) * alpha + 127u) / 255u);
    };

    switch (frame.format()) {
        case PixelFormat::RGBA8:
            pixel[0] = blend(pixel[0], rgba[0]);
            pixel[1] = blend(pixel[1], rgba[1]);
            pixel[2] = blend(pixel[2], rgba[2]);
            pixel[3] = std::max(pixel[3], rgba[3]);
            break;
        case PixelFormat::BGRA8:
            pixel[0] = blend(pixel[0], rgba[2]);
            pixel[1] = blend(pixel[1], rgba[1]);
            pixel[2] = blend(pixel[2], rgba[0]);
            pixel[3] = std::max(pixel[3], rgba[3]);
            break;
        case PixelFormat::RGB8:
            pixel[0] = blend(pixel[0], rgba[0]);
            pixel[1] = blend(pixel[1], rgba[1]);
            pixel[2] = blend(pixel[2], rgba[2]);
            break;
        default:
            break;
    }
}

void draw_glyph(VideoFrame& frame,
                i32 origin_x,
                i32 origin_y,
                i32 glyph_w,
                i32 glyph_h,
                const std::array<u8, 4>& rgba,
                char ch) {
    if (ch == ' ') {
        return;
    }

    const i32 inset = std::max(1, glyph_w / 6);
    const i32 inner_left = origin_x + inset;
    const i32 inner_top = origin_y + inset;
    const i32 inner_right = origin_x + glyph_w - inset;
    const i32 inner_bottom = origin_y + glyph_h - inset;
    const i32 mid_x = origin_x + glyph_w / 2;
    const i32 mid_y = origin_y + glyph_h / 2;

    for (i32 y = origin_y; y < origin_y + glyph_h; ++y) {
        for (i32 x = origin_x; x < origin_x + glyph_w; ++x) {
            const bool border = x == origin_x || x == origin_x + glyph_w - 1 ||
                                y == origin_y || y == origin_y + glyph_h - 1;
            const bool inner_bar = x >= inner_left && x < inner_right &&
                                   y >= inner_top && y < inner_bottom &&
                                   ((x == mid_x) || (y == mid_y));
            const bool diagonal = ((static_cast<i32>(ch) + x + y) & 0x7) == 0;
            if (border || inner_bar || diagonal) {
                blend_pixel(frame, x, y, rgba);
            }
        }
    }
}

} // namespace

Status burn_subtitle_simple(VideoFrame& frame, const SubtitleEntry& sub) {
    if (!frame.is_valid()) {
        return Status::invalid_argument("subtitle target frame is invalid", "video.subtitle_burn");
    }

    if (frame.format() != PixelFormat::RGBA8 &&
        frame.format() != PixelFormat::BGRA8 &&
        frame.format() != PixelFormat::RGB8) {
        return Status::unsupported("subtitle burn supports only packed RGB frames",
                                   "video.subtitle_burn");
    }

    if (sub.text.empty()) {
        return {};
    }

    const auto rgba = unpack_rgba(sub.color_rgba);
    if (rgba[3] == 0) {
        return {};
    }

    const i32 glyph_h = std::max<i32>(6, static_cast<i32>(std::lround(std::max(1.0f, sub.font_size))));
    const i32 glyph_w = std::max<i32>(4, static_cast<i32>(std::lround(static_cast<f32>(glyph_h) * 0.6f)));
    const i32 spacing = std::max<i32>(1, glyph_w / 5);

    i32 pen_x = sub.x;
    for (char ch : sub.text) {
        draw_glyph(frame, pen_x, sub.y, glyph_w, glyph_h, rgba, ch);
        pen_x += glyph_w + spacing;
    }

    return {};
}

void SubtitleTrack::add(SubtitleEntry entry) {
    entries_.push_back(std::move(entry));
}

std::vector<const SubtitleEntry*> SubtitleTrack::entries_at(i64 time_us) const {
    std::vector<const SubtitleEntry*> matches;
    matches.reserve(entries_.size());
    for (const auto& entry : entries_) {
        if (entry.start_us <= time_us && time_us < entry.end_us) {
            matches.push_back(&entry);
        }
    }
    return matches;
}

void SubtitleTrack::clear() {
    entries_.clear();
}

i32 SubtitleTrack::size() const {
    return static_cast<i32>(entries_.size());
}

} // namespace hola::video
