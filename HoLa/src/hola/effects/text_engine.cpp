// hola/effects/text_engine.cpp
#include "hola/effects/text_engine.h"
#include "hola/effects/effects_common.h"
#include <cmath>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <numeric>
#include <regex>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace hola {

// ============================================================
// TextLayout
// ============================================================

TextLayout::TextLayout() = default;

void TextLayout::set_bounds(f32 width, f32 height) {
    bounds_w_ = width;
    bounds_h_ = height;
}

void TextLayout::set_align(TextAlign h, TextVAlign v) {
    align_ = h;
    valign_ = v;
}

void TextLayout::set_text(const std::string& text, const FontStyle& default_style) {
    spans_.clear();
    TextSpan span;
    span.text = text;
    span.style = default_style;
    span.start_index = 0;
    span.length = static_cast<i32>(text.size());
    spans_.push_back(std::move(span));
}

void TextLayout::set_rich_text(const std::vector<TextSpan>& spans) {
    spans_ = spans;
}

f32 TextLayout::measure_char_width(u32 codepoint, const FontStyle& style) const {
    // Approximate character width based on font size
    // In production this queries font metrics via FreeType/HarfBuzz
    f32 base_width = style.size * 0.6f;

    if (codepoint == ' ') return base_width * 0.5f;
    if (codepoint == '\t') return base_width * 2.0f;
    if (codepoint == 'i' || codepoint == 'l' || codepoint == '1' ||
        codepoint == '!' || codepoint == '|' || codepoint == '.' ||
        codepoint == ',' || codepoint == ':' || codepoint == ';')
        return base_width * 0.4f;
    if (codepoint == 'm' || codepoint == 'w' || codepoint == 'M' || codepoint == 'W')
        return base_width * 1.2f;
    // CJK full-width
    if (codepoint >= 0x4E00 && codepoint <= 0x9FFF) return style.size;
    if (codepoint >= 0x3000 && codepoint <= 0x303F) return style.size;

    if (style.weight >= 700.0f) base_width *= 1.05f;
    if (style.italic) base_width *= 1.03f;

    return base_width;
}

void TextLayout::layout() {
    glyphs_.clear();
    lines_.clear();
    content_w_ = 0;
    content_h_ = 0;

    if (spans_.empty()) return;

    // Phase 1: Generate glyph info from spans
    i32 global_char = 0;
    i32 word_idx = 0;
    bool in_word = false;

    for (i32 si = 0; si < static_cast<i32>(spans_.size()); ++si) {
        const auto& span = spans_[si];
        for (i32 ci = 0; ci < static_cast<i32>(span.text.size()); ++ci) {
            u32 cp = static_cast<u32>(static_cast<u8>(span.text[ci]));

            // Simple UTF-8 decode
            i32 bytes = 1;
            if ((cp & 0x80) == 0) {
                // ASCII
            } else if ((cp & 0xE0) == 0xC0 && ci + 1 < static_cast<i32>(span.text.size())) {
                cp = (cp & 0x1F) << 6;
                cp |= static_cast<u32>(static_cast<u8>(span.text[ci + 1])) & 0x3F;
                bytes = 2;
            } else if ((cp & 0xF0) == 0xE0 && ci + 2 < static_cast<i32>(span.text.size())) {
                cp = (cp & 0x0F) << 12;
                cp |= (static_cast<u32>(static_cast<u8>(span.text[ci + 1])) & 0x3F) << 6;
                cp |= static_cast<u32>(static_cast<u8>(span.text[ci + 2])) & 0x3F;
                bytes = 3;
            } else if ((cp & 0xF8) == 0xF0 && ci + 3 < static_cast<i32>(span.text.size())) {
                cp = (cp & 0x07) << 18;
                cp |= (static_cast<u32>(static_cast<u8>(span.text[ci + 1])) & 0x3F) << 12;
                cp |= (static_cast<u32>(static_cast<u8>(span.text[ci + 2])) & 0x3F) << 6;
                cp |= static_cast<u32>(static_cast<u8>(span.text[ci + 3])) & 0x3F;
                bytes = 4;
            }

            // Text case transform
            u32 display_cp = cp;
            switch (span.style.text_case) {
            case TextCase::Upper:
                if (cp >= 'a' && cp <= 'z') display_cp = cp - 32;
                break;
            case TextCase::Lower:
                if (cp >= 'A' && cp <= 'Z') display_cp = cp + 32;
                break;
            default: break;
            }

            bool is_space = (cp == ' ' || cp == '\t' || cp == '\n');
            if (!is_space && !in_word) { word_idx++; in_word = true; }
            if (is_space) in_word = false;

            GlyphInfo gi;
            gi.codepoint = display_cp;
            gi.span_index = si;
            gi.char_index = global_char;
            gi.width = measure_char_width(display_cp, span.style);
            gi.height = span.style.size;
            gi.advance_x = gi.width + span.style.letter_spacing;
            gi.bearing_y = span.style.size * 0.8f;
            gi.word_index = word_idx;
            glyphs_.push_back(gi);

            global_char++;
            ci += bytes - 1;
        }
    }

    // Phase 2: Line breaking
    break_lines();

    // Phase 3: Alignment
    apply_alignment();

    for (const auto& line : lines_) {
        content_w_ = std::max(content_w_, line.width);
        content_h_ = std::max(content_h_, line.y + line.height);
    }
}

void TextLayout::break_lines() {
    lines_.clear();
    if (glyphs_.empty()) return;

    TextLine current_line;
    current_line.first_glyph = 0;
    current_line.glyph_count = 0;
    f32 x = 0;
    f32 y = 0;
    i32 last_break_glyph = -1;
    f32 last_break_x = 0;

    for (i32 i = 0; i < static_cast<i32>(glyphs_.size()); ++i) {
        auto& g = glyphs_[i];
        const auto& style = spans_[g.span_index].style;
        f32 line_h = style.size * style.line_height;

        if (g.codepoint == '\n') {
            current_line.glyph_count = i - current_line.first_glyph;
            current_line.width = x;
            current_line.height = line_h;
            current_line.ascent = style.size * 0.8f;
            current_line.descent = style.size * 0.2f;
            current_line.y = y;
            lines_.push_back(current_line);

            y += line_h + para_spacing_;
            x = 0;
            current_line.first_glyph = i + 1;
            current_line.glyph_count = 0;
            last_break_glyph = -1;
            continue;
        }

        if (g.codepoint == ' ' || g.codepoint == '\t') {
            last_break_glyph = i;
            last_break_x = x;
        }

        if (word_wrap_ && x + g.advance_x > bounds_w_ && current_line.glyph_count > 0) {
            if (max_lines_ > 0 && static_cast<i32>(lines_.size()) >= max_lines_ - 1)
                break;

            i32 break_at;
            f32 break_x;
            if (last_break_glyph > current_line.first_glyph) {
                break_at = last_break_glyph + 1;
                break_x = last_break_x;
            } else {
                break_at = i;
                break_x = x;
            }

            current_line.glyph_count = break_at - current_line.first_glyph;
            current_line.width = break_x;
            current_line.height = line_h;
            current_line.ascent = style.size * 0.8f;
            current_line.descent = style.size * 0.2f;
            current_line.y = y;
            lines_.push_back(current_line);

            y += line_h;
            x = 0;
            current_line.first_glyph = break_at;
            last_break_glyph = -1;

            for (i32 j = break_at; j <= i; ++j) {
                glyphs_[j].x = x;
                glyphs_[j].y = y + glyphs_[j].bearing_y;
                x += glyphs_[j].advance_x;
            }
            current_line.glyph_count = i - break_at + 1;
            continue;
        }

        g.x = x;
        g.y = y + g.bearing_y;
        g.center_x = x + g.width * 0.5f;
        g.center_y = y + line_h * 0.5f;
        g.line_index = static_cast<i32>(lines_.size());
        x += g.advance_x;
        current_line.glyph_count = i - current_line.first_glyph + 1;
    }

    if (current_line.glyph_count > 0) {
        const auto& style = spans_[glyphs_[current_line.first_glyph].span_index].style;
        current_line.width = x;
        current_line.height = style.size * style.line_height;
        current_line.ascent = style.size * 0.8f;
        current_line.descent = style.size * 0.2f;
        current_line.y = y;
        lines_.push_back(current_line);
    }
}

void TextLayout::apply_alignment() {
    for (auto& line : lines_) {
        f32 offset_x = 0;
        switch (align_) {
        case TextAlign::Left: offset_x = 0; break;
        case TextAlign::Center: offset_x = (bounds_w_ - line.width) * 0.5f; break;
        case TextAlign::Right: offset_x = bounds_w_ - line.width; break;
        case TextAlign::Justify:
            if (&line != &lines_.back() && line.glyph_count > 1) {
                f32 extra = bounds_w_ - line.width;
                i32 gaps = line.glyph_count - 1;
                if (gaps > 0) {
                    f32 per_gap = extra / gaps;
                    for (i32 i = 1; i < line.glyph_count; ++i)
                        glyphs_[line.first_glyph + i].x += per_gap * i;
                    line.width = bounds_w_;
                }
            }
            break;
        }
        line.x = offset_x;
        for (i32 i = 0; i < line.glyph_count; ++i) {
            glyphs_[line.first_glyph + i].x += offset_x;
            glyphs_[line.first_glyph + i].center_x += offset_x;
        }
    }

    f32 total_h = 0;
    if (!lines_.empty())
        total_h = lines_.back().y + lines_.back().height;
    f32 offset_y = 0;
    switch (valign_) {
    case TextVAlign::Top: offset_y = 0; break;
    case TextVAlign::Center: offset_y = (bounds_h_ - total_h) * 0.5f; break;
    case TextVAlign::Bottom: offset_y = bounds_h_ - total_h; break;
    }
    if (offset_y != 0) {
        for (auto& g : glyphs_) { g.y += offset_y; g.center_y += offset_y; }
        for (auto& line : lines_) { line.y += offset_y; }
    }
}

i32 TextLayout::hit_test(f32 x, f32 y) const {
    for (const auto& line : lines_) {
        if (y >= line.y && y < line.y + line.height) {
            for (i32 i = 0; i < line.glyph_count; ++i) {
                const auto& g = glyphs_[line.first_glyph + i];
                if (x >= g.x && x < g.x + g.advance_x)
                    return g.char_index;
            }
            if (line.glyph_count > 0)
                return glyphs_[line.first_glyph + line.glyph_count - 1].char_index + 1;
        }
    }
    return -1;
}

void TextLayout::get_caret_position(i32 char_index, f32& x, f32& y) const {
    for (const auto& g : glyphs_) {
        if (g.char_index == char_index) {
            x = g.x;
            y = g.y - g.bearing_y;
            return;
        }
    }
    if (!glyphs_.empty()) {
        const auto& last = glyphs_.back();
        x = last.x + last.advance_x;
        y = last.y - last.bearing_y;
    } else {
        x = 0; y = 0;
    }
}


// ============================================================
// TextOnPath
// ============================================================

TextOnPath::TextOnPath() = default;

void TextOnPath::set_path(const std::vector<TextOnPath::PathVertex>& vertices, bool closed) {
    vertices_ = vertices;
    closed_ = closed;
    build_arc_length_table();
}

void TextOnPath::build_arc_length_table() {
    arc_table_.clear();
    total_length_ = 0;

    if (vertices_.size() < 2) return;

    const i32 samples_per_seg = 64;
    i32 n = static_cast<i32>(vertices_.size());
    i32 segs = closed_ ? n : n - 1;

    arc_table_.push_back({0.0f, 0.0f});
    f32 prev_x = vertices_[0].x, prev_y = vertices_[0].y;

    for (i32 seg = 0; seg < segs; ++seg) {
        const auto& v0 = vertices_[seg];
        const auto& v1 = vertices_[(seg + 1) % n];
        f32 c0x = v0.x + v0.out_tangent_x, c0y = v0.y + v0.out_tangent_y;
        f32 c1x = v1.x + v1.in_tangent_x, c1y = v1.y + v1.in_tangent_y;

        for (i32 s = 1; s <= samples_per_seg; ++s) {
            f32 t = static_cast<f32>(s) / samples_per_seg;
            f32 u = 1.0f - t;
            f32 u2 = u * u, u3 = u2 * u;
            f32 t2 = t * t, t3 = t2 * t;

            f32 px = u3 * v0.x + 3 * u2 * t * c0x + 3 * u * t2 * c1x + t3 * v1.x;
            f32 py = u3 * v0.y + 3 * u2 * t * c0y + 3 * u * t2 * c1y + t3 * v1.y;

            f32 dx = px - prev_x, dy = py - prev_y;
            total_length_ += std::sqrt(dx * dx + dy * dy);

            f32 global_t = (seg + t) / segs;
            arc_table_.push_back({global_t, total_length_});

            prev_x = px;
            prev_y = py;
        }
    }
}

TextOnPath::PathPoint TextOnPath::sample(f32 t) const {
    PathPoint result = {0, 0, 1, 0, t};
    if (vertices_.size() < 2) return result;

    t = std::max(0.0f, std::min(1.0f, t));
    i32 n = static_cast<i32>(vertices_.size());
    i32 segs = closed_ ? n : n - 1;

    f32 seg_f = t * segs;
    i32 seg = std::min(static_cast<i32>(seg_f), segs - 1);
    f32 local_t = seg_f - seg;

    const auto& v0 = vertices_[seg];
    const auto& v1 = vertices_[(seg + 1) % n];
    f32 c0x = v0.x + v0.out_tangent_x, c0y = v0.y + v0.out_tangent_y;
    f32 c1x = v1.x + v1.in_tangent_x, c1y = v1.y + v1.in_tangent_y;

    f32 u = 1.0f - local_t;
    f32 u2 = u * u, u3 = u2 * u;
    f32 t2 = local_t * local_t, t3 = t2 * local_t;

    result.x = u3 * v0.x + 3 * u2 * local_t * c0x + 3 * u * t2 * c1x + t3 * v1.x;
    result.y = u3 * v0.y + 3 * u2 * local_t * c0y + 3 * u * t2 * c1y + t3 * v1.y;

    // Tangent (derivative of cubic bezier)
    f32 tx = 3 * u2 * (c0x - v0.x) + 6 * u * local_t * (c1x - c0x) + 3 * t2 * (v1.x - c1x);
    f32 ty = 3 * u2 * (c0y - v0.y) + 6 * u * local_t * (c1y - c0y) + 3 * t2 * (v1.y - c1y);
    f32 len = std::sqrt(tx * tx + ty * ty);
    if (len > 1e-6f) { result.tangent_x = tx / len; result.tangent_y = ty / len; }

    result.t = t;
    return result;
}

void TextOnPath::apply(std::vector<GlyphInfo>& glyphs) const {
    if (arc_table_.size() < 2 || total_length_ < 1e-6f) return;

    f32 usable_length = total_length_ - first_margin_ - last_margin_;
    if (usable_length <= 0) return;

    // Map arc length to parameter t
    auto arc_to_t = [&](f32 arc) -> f32 {
        if (arc <= 0) return arc_table_.front().t;
        if (arc >= total_length_) return arc_table_.back().t;
        for (i32 i = 1; i < static_cast<i32>(arc_table_.size()); ++i) {
            if (arc_table_[i].arc_length >= arc) {
                f32 frac = (arc - arc_table_[i-1].arc_length) /
                           (arc_table_[i].arc_length - arc_table_[i-1].arc_length);
                return arc_table_[i-1].t + frac * (arc_table_[i].t - arc_table_[i-1].t);
            }
        }
        return arc_table_.back().t;
    };

    for (auto& g : glyphs) {
        f32 char_center = g.center_x;
        f32 arc_pos = first_margin_ + char_center;
        if (reverse_) arc_pos = total_length_ - last_margin_ - char_center;

        f32 t = arc_to_t(arc_pos);
        PathPoint pt = sample(t);

        // Rotate glyph to follow path tangent
        f32 angle = std::atan2(pt.tangent_y, pt.tangent_x);

        g.x = pt.x - g.width * 0.5f;
        g.y = pt.y - g.height * 0.5f;

        // Apply perpendicular offset
        g.x += -pt.tangent_y * perp_offset_;
        g.y += pt.tangent_x * perp_offset_;

        g.center_x = pt.x;
        g.center_y = pt.y;
    }
}

// ============================================================
// TextAnimator
// ============================================================

TextAnimator::TextAnimator() : name_("Animator") {}
TextAnimator::TextAnimator(const std::string& name) : name_(name) {}

f32 TextAnimator::selector_value(f32 normalized_pos) const {
    f32 range_start = selector_.start;
    f32 range_end = selector_.end;
    f32 offset = selector_.offset;

    // Apply offset
    f32 pos = normalized_pos - offset;
    // Wrap to [0,1]
    pos = pos - std::floor(pos);

    // Check if in range
    if (pos < range_start || pos > range_end) return 0.0f;

    // Normalize within range
    f32 range_size = range_end - range_start;
    if (range_size < 1e-6f) return 1.0f;
    f32 t = (pos - range_start) / range_size;

    // Apply shape
    f32 value = 0.0f;
    switch (selector_.shape) {
    case Selector::Shape::Square:
        value = 1.0f;
        break;
    case Selector::Shape::RampUp:
        value = t;
        break;
    case Selector::Shape::RampDown:
        value = 1.0f - t;
        break;
    case Selector::Shape::Triangle:
        value = (t < 0.5f) ? t * 2.0f : (1.0f - t) * 2.0f;
        break;
    case Selector::Shape::Round:
        value = std::sin(t * static_cast<f32>(M_PI));
        break;
    case Selector::Shape::Smooth:
        value = t * t * (3.0f - 2.0f * t);  // smoothstep
        break;
    }

    // Apply ease
    if (selector_.ease_high > 0 && value > 0.5f) {
        f32 ease_t = (value - 0.5f) * 2.0f;
        ease_t = std::pow(ease_t, 1.0f + selector_.ease_high * 0.01f);
        value = 0.5f + ease_t * 0.5f;
    }
    if (selector_.ease_low > 0 && value < 0.5f) {
        f32 ease_t = value * 2.0f;
        ease_t = std::pow(ease_t, 1.0f + selector_.ease_low * 0.01f);
        value = ease_t * 0.5f;
    }

    return value * selector_.amount;
}

void TextAnimator::compute_weights(const std::vector<GlyphInfo>& glyphs,
                                    std::vector<f32>& weights) const {
    weights.resize(glyphs.size(), 0.0f);
    if (glyphs.empty()) return;

    // Determine total count based on selector type
    i32 total = 0;
    switch (selector_.based) {
    case Selector::Based::Characters:
        total = static_cast<i32>(glyphs.size());
        break;
    case Selector::Based::Words:
        for (const auto& g : glyphs)
            total = std::max(total, g.word_index + 1);
        break;
    case Selector::Based::Lines:
        for (const auto& g : glyphs)
            total = std::max(total, g.line_index + 1);
        break;
    }
    if (total == 0) return;

    for (i32 i = 0; i < static_cast<i32>(glyphs.size()); ++i) {
        i32 index = 0;
        switch (selector_.based) {
        case Selector::Based::Characters: index = i; break;
        case Selector::Based::Words: index = glyphs[i].word_index; break;
        case Selector::Based::Lines: index = glyphs[i].line_index; break;
        }

        f32 normalized = static_cast<f32>(index) / std::max(1, total - 1);

        if (selector_.randomize) {
            // Simple hash-based randomization
            u32 seed = static_cast<u32>(index + selector_.random_seed * 1337);
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            normalized = static_cast<f32>(seed & 0xFFFF) / 65535.0f;
        }

        weights[i] = selector_value(normalized);
    }
}

void TextAnimator::apply(std::vector<GlyphInfo>& glyphs, const Rational& /*time*/) const {
    std::vector<f32> weights;
    compute_weights(glyphs, weights);

    for (i32 i = 0; i < static_cast<i32>(glyphs.size()); ++i) {
        f32 w = weights[i];
        if (w < 1e-6f) continue;

        auto& g = glyphs[i];

        // Apply position offset
        g.x += props_.position_x * w;
        g.y += props_.position_y * w;
        g.center_x += props_.position_x * w;
        g.center_y += props_.position_y * w;

        // Apply tracking (letter spacing)
        if (std::abs(props_.tracking) > 1e-6f) {
            g.advance_x += props_.tracking * w;
        }
    }
}

// ============================================================
// SubtitleIO
// ============================================================

// Helper: parse SRT timestamp "HH:MM:SS,mmm"
static Rational parse_srt_time(const std::string& s) {
    i32 h = 0, m = 0, sec = 0, ms = 0;
    if (s.size() >= 12) {
        h = std::stoi(s.substr(0, 2));
        m = std::stoi(s.substr(3, 2));
        sec = std::stoi(s.substr(6, 2));
        ms = std::stoi(s.substr(9, 3));
    }
    i64 total_ms = static_cast<i64>(h) * 3600000 + m * 60000 + sec * 1000 + ms;
    return Rational(total_ms, 1000);
}

static std::string format_srt_time(const Rational& t) {
    f64 seconds = t.to_double();
    i32 h = static_cast<i32>(seconds / 3600);
    i32 m = static_cast<i32>(std::fmod(seconds, 3600) / 60);
    i32 s = static_cast<i32>(std::fmod(seconds, 60));
    i32 ms = static_cast<i32>(std::fmod(seconds * 1000, 1000));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d,%03d", h, m, s, ms);
    return buf;
}

bool SubtitleIO::import_srt(const std::string& path, std::vector<SubtitleEntry>& entries) {
    std::ifstream file(path);
    if (!file.is_open()) return false;

    entries.clear();
    std::string line;
    enum State { INDEX, TIME, TEXT, BLANK };
    State state = INDEX;
    SubtitleEntry current;
    std::string text_accum;

    while (std::getline(file, line)) {
        // Remove \r
        if (!line.empty() && line.back() == '\r') line.pop_back();

        switch (state) {
        case INDEX:
            if (!line.empty() && std::isdigit(line[0])) {
                state = TIME;
            }
            break;

        case TIME: {
            auto arrow = line.find("-->");
            if (arrow != std::string::npos) {
                std::string start_str = line.substr(0, arrow);
                std::string end_str = line.substr(arrow + 3);
                // Trim whitespace
                while (!start_str.empty() && start_str.back() == ' ') start_str.pop_back();
                while (!end_str.empty() && end_str.front() == ' ') end_str.erase(0, 1);

                current.start_time = parse_srt_time(start_str);
                current.end_time = parse_srt_time(end_str);
                text_accum.clear();
                state = TEXT;
            }
            break;
        }

        case TEXT:
            if (line.empty()) {
                current.text = text_accum;
                entries.push_back(current);
                current = SubtitleEntry();
                state = INDEX;
            } else {
                if (!text_accum.empty()) text_accum += "\n";
                text_accum += line;
            }
            break;

        default: break;
        }
    }

    // Handle last entry without trailing blank line
    if (state == TEXT && !text_accum.empty()) {
        current.text = text_accum;
        entries.push_back(current);
    }

    return true;
}

bool SubtitleIO::export_srt(const std::string& path, const std::vector<SubtitleEntry>& entries) {
    std::ofstream file(path);
    if (!file.is_open()) return false;

    for (i32 i = 0; i < static_cast<i32>(entries.size()); ++i) {
        const auto& e = entries[i];
        file << (i + 1) << "\n";
        file << format_srt_time(e.start_time) << " --> " << format_srt_time(e.end_time) << "\n";
        file << e.text << "\n\n";
    }

    return true;
}

// Helper: parse VTT timestamp "HH:MM:SS.mmm"
static Rational parse_vtt_time(const std::string& s) {
    i32 h = 0, m = 0, sec = 0, ms = 0;
    if (s.size() >= 12) {
        h = std::stoi(s.substr(0, 2));
        m = std::stoi(s.substr(3, 2));
        sec = std::stoi(s.substr(6, 2));
        ms = std::stoi(s.substr(9, 3));
    } else if (s.size() >= 9) {
        // MM:SS.mmm format
        m = std::stoi(s.substr(0, 2));
        sec = std::stoi(s.substr(3, 2));
        ms = std::stoi(s.substr(6, 3));
    }
    i64 total_ms = static_cast<i64>(h) * 3600000 + m * 60000 + sec * 1000 + ms;
    return Rational(total_ms, 1000);
}

static std::string format_vtt_time(const Rational& t) {
    f64 seconds = t.to_double();
    i32 h = static_cast<i32>(seconds / 3600);
    i32 m = static_cast<i32>(std::fmod(seconds, 3600) / 60);
    i32 s = static_cast<i32>(std::fmod(seconds, 60));
    i32 ms = static_cast<i32>(std::fmod(seconds * 1000, 1000));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%03d", h, m, s, ms);
    return buf;
}

bool SubtitleIO::import_vtt(const std::string& path, std::vector<SubtitleEntry>& entries) {
    std::ifstream file(path);
    if (!file.is_open()) return false;

    entries.clear();
    std::string line;

    // Skip WEBVTT header
    std::getline(file, line);
    if (line.find("WEBVTT") == std::string::npos) return false;

    SubtitleEntry current;
    std::string text_accum;
    bool in_cue = false;

    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (line.find("-->") != std::string::npos) {
            auto arrow = line.find("-->");
            std::string start_str = line.substr(0, arrow);
            std::string end_str = line.substr(arrow + 3);
            while (!start_str.empty() && start_str.back() == ' ') start_str.pop_back();
            while (!end_str.empty() && end_str.front() == ' ') end_str.erase(0, 1);
            // Remove position settings after timestamp
            auto space = end_str.find(' ');
            if (space != std::string::npos) end_str = end_str.substr(0, space);

            current.start_time = parse_vtt_time(start_str);
            current.end_time = parse_vtt_time(end_str);
            text_accum.clear();
            in_cue = true;
        } else if (in_cue) {
            if (line.empty()) {
                current.text = text_accum;
                entries.push_back(current);
                current = SubtitleEntry();
                in_cue = false;
            } else {
                if (!text_accum.empty()) text_accum += "\n";
                text_accum += line;
            }
        }
    }

    if (in_cue && !text_accum.empty()) {
        current.text = text_accum;
        entries.push_back(current);
    }

    return true;
}

bool SubtitleIO::export_vtt(const std::string& path, const std::vector<SubtitleEntry>& entries) {
    std::ofstream file(path);
    if (!file.is_open()) return false;

    file << "WEBVTT\n\n";

    for (i32 i = 0; i < static_cast<i32>(entries.size()); ++i) {
        const auto& e = entries[i];
        file << format_vtt_time(e.start_time) << " --> " << format_vtt_time(e.end_time) << "\n";
        file << e.text << "\n\n";
    }

    return true;
}

// Helper: parse ASS timestamp "H:MM:SS.cc" (centiseconds)
static Rational parse_ass_time(const std::string& s) {
    i32 h = 0, m = 0, sec = 0, cs = 0;
    if (s.size() >= 10) {
        h = std::stoi(s.substr(0, 1));
        m = std::stoi(s.substr(2, 2));
        sec = std::stoi(s.substr(5, 2));
        cs = std::stoi(s.substr(8, 2));
    }
    i64 total_cs = static_cast<i64>(h) * 360000 + m * 6000 + sec * 100 + cs;
    return Rational(total_cs, 100);
}

static std::string format_ass_time(const Rational& t) {
    f64 seconds = t.to_double();
    i32 h = static_cast<i32>(seconds / 3600);
    i32 m = static_cast<i32>(std::fmod(seconds, 3600) / 60);
    i32 s = static_cast<i32>(std::fmod(seconds, 60));
    i32 cs = static_cast<i32>(std::fmod(seconds * 100, 100));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d:%02d:%02d.%02d", h, m, s, cs);
    return buf;
}

bool SubtitleIO::import_ass(const std::string& path, std::vector<SubtitleEntry>& entries) {
    std::ifstream file(path);
    if (!file.is_open()) return false;

    entries.clear();
    std::string line;
    bool in_events = false;

    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (line == "[Events]") { in_events = true; continue; }
        if (line.empty() || line[0] == '[') { if (in_events) break; continue; }

        if (in_events && line.substr(0, 9) == "Dialogue:") {
            // Format: Dialogue: Layer,Start,End,Style,Name,MarginL,MarginR,MarginV,Effect,Text
            std::string data = line.substr(9);
            while (!data.empty() && data[0] == ' ') data.erase(0, 1);

            std::vector<std::string> fields;
            i32 comma_count = 0;
            std::string field;
            for (char c : data) {
                if (c == ',' && comma_count < 9) {
                    fields.push_back(field);
                    field.clear();
                    comma_count++;
                } else {
                    field += c;
                }
            }
            fields.push_back(field);  // Text field (may contain commas)

            if (fields.size() >= 10) {
                SubtitleEntry entry;
                entry.start_time = parse_ass_time(fields[1]);
                entry.end_time = parse_ass_time(fields[2]);
                // Strip ASS override tags {\...}
                std::string text = fields[9];
                std::string clean;
                bool in_tag = false;
                for (char c : text) {
                    if (c == '{') in_tag = true;
                    else if (c == '}') in_tag = false;
                    else if (!in_tag) {
                        if (c == '\\' && !clean.empty() && clean.back() != '\n')
                            clean += '\n';  // \N -> newline
                        else
                            clean += c;
                    }
                }
                entry.text = clean;
                entries.push_back(entry);
            }
        }
    }

    return true;
}

bool SubtitleIO::export_ass(const std::string& path, const std::vector<SubtitleEntry>& entries,
                             i32 video_width, i32 video_height) {
    std::ofstream file(path);
    if (!file.is_open()) return false;

    // Script Info
    file << "[Script Info]\n";
    file << "Title: Hola Export\n";
    file << "ScriptType: v4.00+\n";
    file << "PlayResX: " << video_width << "\n";
    file << "PlayResY: " << video_height << "\n";
    file << "WrapStyle: 0\n\n";

    // Styles
    file << "[V4+ Styles]\n";
    file << "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, "
         << "OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, "
         << "ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, "
         << "Alignment, MarginL, MarginR, MarginV, Encoding\n";
    file << "Style: Default,Arial,48,&H00FFFFFF,&H000000FF,&H00000000,&H80000000,"
         << "0,0,0,0,100,100,0,0,1,2,1,2,10,10,30,1\n\n";

    // Events
    file << "[Events]\n";
    file << "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";

    for (const auto& e : entries) {
        // Replace newlines with \N
        std::string text = e.text;
        std::string ass_text;
        for (char c : text) {
            if (c == '\n') ass_text += "\\N";
            else ass_text += c;
        }
        file << "Dialogue: 0," << format_ass_time(e.start_time) << ","
             << format_ass_time(e.end_time) << ",Default,,0,0,0,,"
             << ass_text << "\n";
    }

    return true;
}


// ============================================================
// TextRasterizer
// ============================================================

TextRasterizer::TextRasterizer() = default;

void TextRasterizer::render_fill(const GlyphInfo& glyph, const FontStyle& style,
                                  f32* rgba, i32 w, i32 h) const {
    if (!style.fill_enabled) return;

    // Rasterize glyph shape as a filled rectangle approximation
    // In production, this uses FreeType glyph outlines + SDF
    i32 gx = static_cast<i32>(glyph.x);
    i32 gy = static_cast<i32>(glyph.y - glyph.bearing_y);
    i32 gw = static_cast<i32>(glyph.width);
    i32 gh = static_cast<i32>(glyph.height);

    for (i32 py = std::max(0, gy); py < std::min(h, gy + gh); ++py) {
        for (i32 px = std::max(0, gx); px < std::min(w, gx + gw); ++px) {
            i64 idx = (static_cast<i64>(py) * w + px) * 4;
            f32 alpha = style.fill_color[3];

            // SDF-based anti-aliasing at edges
            if (sdf_enabled_) {
                f32 dx = 0, dy = 0;
                if (px < gx + 1) dx = static_cast<f32>(gx + 1 - px);
                else if (px > gx + gw - 2) dx = static_cast<f32>(px - (gx + gw - 2));
                if (py < gy + 1) dy = static_cast<f32>(gy + 1 - py);
                else if (py > gy + gh - 2) dy = static_cast<f32>(py - (gy + gh - 2));
                f32 dist = std::sqrt(dx * dx + dy * dy);
                if (dist > 0) alpha *= std::max(0.0f, 1.0f - dist / sdf_spread_);
            }

            // Alpha composite
            f32 src_a = alpha;
            f32 dst_a = rgba[idx + 3];
            f32 out_a = src_a + dst_a * (1.0f - src_a);
            if (out_a > 1e-6f) {
                f32 inv = 1.0f / out_a;
                rgba[idx + 0] = (style.fill_color[0] * src_a + rgba[idx + 0] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 1] = (style.fill_color[1] * src_a + rgba[idx + 1] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 2] = (style.fill_color[2] * src_a + rgba[idx + 2] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 3] = out_a;
            }
        }
    }
}

void TextRasterizer::render_stroke(const GlyphInfo& glyph, const FontStyle& style,
                                    f32* rgba, i32 w, i32 h) const {
    if (style.stroke_width < 0.5f) return;

    i32 gx = static_cast<i32>(glyph.x);
    i32 gy = static_cast<i32>(glyph.y - glyph.bearing_y);
    i32 gw = static_cast<i32>(glyph.width);
    i32 gh = static_cast<i32>(glyph.height);
    i32 sw = static_cast<i32>(std::ceil(style.stroke_width));

    // Stroke = dilated outline minus interior
    for (i32 py = std::max(0, gy - sw); py < std::min(h, gy + gh + sw); ++py) {
        for (i32 px = std::max(0, gx - sw); px < std::min(w, gx + gw + sw); ++px) {
            // Distance to glyph rectangle edge
            f32 dx = 0, dy = 0;
            if (px < gx) dx = static_cast<f32>(gx - px);
            else if (px >= gx + gw) dx = static_cast<f32>(px - gx - gw + 1);
            if (py < gy) dy = static_cast<f32>(gy - py);
            else if (py >= gy + gh) dy = static_cast<f32>(py - gy - gh + 1);

            f32 dist = std::sqrt(dx * dx + dy * dy);
            bool is_interior = (px >= gx && px < gx + gw && py >= gy && py < gy + gh);

            // Only draw stroke region
            if (is_interior) continue;
            if (dist > style.stroke_width) continue;

            f32 alpha = style.stroke_color[3];
            // Anti-alias outer edge
            if (dist > style.stroke_width - 1.0f)
                alpha *= style.stroke_width - dist;

            i64 idx = (static_cast<i64>(py) * w + px) * 4;
            f32 src_a = alpha;
            f32 dst_a = rgba[idx + 3];
            f32 out_a = src_a + dst_a * (1.0f - src_a);
            if (out_a > 1e-6f) {
                f32 inv = 1.0f / out_a;
                rgba[idx + 0] = (style.stroke_color[0] * src_a + rgba[idx + 0] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 1] = (style.stroke_color[1] * src_a + rgba[idx + 1] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 2] = (style.stroke_color[2] * src_a + rgba[idx + 2] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 3] = out_a;
            }
        }
    }
}

void TextRasterizer::render_shadow(const GlyphInfo& glyph, const FontStyle& style,
                                    f32* rgba, i32 w, i32 h) const {
    if (!style.shadow_enabled) return;

    // Render shadow as offset + blurred fill
    GlyphInfo shadow_glyph = glyph;
    shadow_glyph.x += style.shadow_offset_x;
    shadow_glyph.y += style.shadow_offset_y;

    i32 gx = static_cast<i32>(shadow_glyph.x);
    i32 gy = static_cast<i32>(shadow_glyph.y - shadow_glyph.bearing_y);
    i32 gw = static_cast<i32>(shadow_glyph.width);
    i32 gh = static_cast<i32>(shadow_glyph.height);
    i32 blur = static_cast<i32>(std::ceil(style.shadow_blur));

    for (i32 py = std::max(0, gy - blur); py < std::min(h, gy + gh + blur); ++py) {
        for (i32 px = std::max(0, gx - blur); px < std::min(w, gx + gw + blur); ++px) {
            f32 dx = 0, dy = 0;
            if (px < gx) dx = static_cast<f32>(gx - px);
            else if (px >= gx + gw) dx = static_cast<f32>(px - gx - gw + 1);
            if (py < gy) dy = static_cast<f32>(gy - py);
            else if (py >= gy + gh) dy = static_cast<f32>(py - gy - gh + 1);

            f32 dist = std::sqrt(dx * dx + dy * dy);
            if (dist > style.shadow_blur) continue;

            // Gaussian falloff
            f32 sigma = style.shadow_blur * 0.5f;
            f32 alpha = style.shadow_color[3];
            if (dist > 0 && sigma > 0.1f)
                alpha *= std::exp(-(dist * dist) / (2.0f * sigma * sigma));

            i64 idx = (static_cast<i64>(py) * w + px) * 4;
            f32 src_a = alpha;
            f32 dst_a = rgba[idx + 3];
            f32 out_a = src_a + dst_a * (1.0f - src_a);
            if (out_a > 1e-6f) {
                f32 inv = 1.0f / out_a;
                rgba[idx + 0] = (style.shadow_color[0] * src_a + rgba[idx + 0] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 1] = (style.shadow_color[1] * src_a + rgba[idx + 1] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 2] = (style.shadow_color[2] * src_a + rgba[idx + 2] * dst_a * (1.0f - src_a)) * inv;
                rgba[idx + 3] = out_a;
            }
        }
    }
}

void TextRasterizer::rasterize_glyph(u32 /*codepoint*/, const FontStyle& /*style*/,
                                      f32* alpha_data, i32 buf_w, i32 buf_h,
                                      f32 /*x*/, f32 /*y*/) const {
    // Placeholder: In production, query FreeType for glyph bitmap
    // and convert to SDF or direct alpha coverage
    std::memset(alpha_data, 0, buf_w * buf_h * sizeof(f32));
}

void TextRasterizer::rasterize(const TextLayout& layout,
                                const std::vector<TextSpan>& spans,
                                f32* rgba_data, i32 width, i32 height) const {
    std::memset(rgba_data, 0, static_cast<i64>(width) * height * 4 * sizeof(f32));

    const auto& glyphs = layout.glyphs();

    for (const auto& glyph : glyphs) {
        if (glyph.codepoint == ' ' || glyph.codepoint == '\t' || glyph.codepoint == '\n')
            continue;

        const auto& style = spans[glyph.span_index].style;

        // Render order: shadow -> stroke (if under fill) -> fill -> stroke (if over fill)
        render_shadow(glyph, style, rgba_data, width, height);

        if (!style.stroke_over_fill)
            render_stroke(glyph, style, rgba_data, width, height);

        render_fill(glyph, style, rgba_data, width, height);

        if (style.stroke_over_fill)
            render_stroke(glyph, style, rgba_data, width, height);

        // Background box
        if (style.bg_enabled) {
            i32 gx = static_cast<i32>(glyph.x - style.bg_padding);
            i32 gy = static_cast<i32>(glyph.y - glyph.bearing_y - style.bg_padding);
            i32 gw = static_cast<i32>(glyph.width + style.bg_padding * 2);
            i32 gh = static_cast<i32>(glyph.height + style.bg_padding * 2);

            for (i32 py = std::max(0, gy); py < std::min(height, gy + gh); ++py) {
                for (i32 px = std::max(0, gx); px < std::min(width, gx + gw); ++px) {
                    i64 idx = (static_cast<i64>(py) * width + px) * 4;
                    // Draw behind existing content
                    if (rgba_data[idx + 3] < 0.01f) {
                        rgba_data[idx + 0] = style.bg_color[0];
                        rgba_data[idx + 1] = style.bg_color[1];
                        rgba_data[idx + 2] = style.bg_color[2];
                        rgba_data[idx + 3] = style.bg_color[3];
                    }
                }
            }
        }
    }
}

// ============================================================
// TextTemplateManager
// ============================================================

TextTemplateManager::TextTemplateManager() = default;

void TextTemplateManager::add_search_path(const std::string& dir) {
    search_paths_.push_back(dir);
}

void TextTemplateManager::scan() {
    namespace fs = std::filesystem;
    templates_.clear();

    for (const auto& dir : search_paths_) {
        if (!fs::exists(dir)) continue;
        for (const auto& entry : fs::recursive_directory_iterator(dir)) {
            if (!entry.is_regular_file()) continue;
            if (entry.path().extension() != ".htt") continue;  // Hola Text Template

            // Load template metadata from file
            std::ifstream file(entry.path().string());
            if (!file.is_open()) continue;

            TextTemplate tmpl;
            tmpl.name = entry.path().stem().string();

            std::string line;
            while (std::getline(file, line)) {
                if (line.substr(0, 9) == "category:") {
                    tmpl.category = line.substr(9);
                    while (!tmpl.category.empty() && tmpl.category[0] == ' ')
                        tmpl.category.erase(0, 1);
                } else if (line.substr(0, 8) == "preview:") {
                    tmpl.preview_path = line.substr(8);
                    while (!tmpl.preview_path.empty() && tmpl.preview_path[0] == ' ')
                        tmpl.preview_path.erase(0, 1);
                } else if (line.substr(0, 6) == "param:") {
                    // param: id|label|type|default
                    std::string pdata = line.substr(6);
                    while (!pdata.empty() && pdata[0] == ' ') pdata.erase(0, 1);
                    TextTemplate::Param param;
                    std::istringstream ss(pdata);
                    std::string token;
                    if (std::getline(ss, token, '|')) param.id = token;
                    if (std::getline(ss, token, '|')) param.label = token;
                    if (std::getline(ss, token, '|')) {
                        if (token == "text") param.type = TextTemplate::Param::Type::Text;
                        else if (token == "font") param.type = TextTemplate::Param::Type::Font;
                        else if (token == "color") param.type = TextTemplate::Param::Type::Color;
                        else if (token == "number") param.type = TextTemplate::Param::Type::Number;
                        else if (token == "toggle") param.type = TextTemplate::Param::Type::Toggle;
                    }
                    if (std::getline(ss, token, '|')) param.default_value = token;
                    tmpl.params.push_back(param);
                } else if (line == "---") {
                    // Rest is template data
                    std::string data((std::istreambuf_iterator<char>(file)),
                                     std::istreambuf_iterator<char>());
                    tmpl.template_data = data;
                    break;
                }
            }

            templates_.push_back(std::move(tmpl));
        }
    }
}

std::vector<TextTemplate> TextTemplateManager::templates_in_category(const std::string& cat) const {
    std::vector<TextTemplate> result;
    for (const auto& t : templates_)
        if (t.category == cat) result.push_back(t);
    return result;
}

const TextTemplate* TextTemplateManager::find(const std::string& name) const {
    for (const auto& t : templates_)
        if (t.name == name) return &t;
    return nullptr;
}

NodePtr TextTemplateManager::instantiate(const TextTemplate& /*tmpl*/,
                                          const std::unordered_map<std::string, std::string>& /*params*/) const {
    // In full implementation:
    // 1. Deserialize template_data to create TextNode
    // 2. Apply user params (replace text, colors, fonts)
    // 3. Return configured node
    auto node = std::make_shared<TextNode>();
    return node;
}

// ============================================================
// TextNode
// ============================================================

TextNode::TextNode() {
    add_input({"source", "Source", ValueType::Texture, {}, false, false, true});
}

NodePtr TextNode::copy() const {
    auto c = std::make_shared<TextNode>();
    c->text_ = text_;
    c->default_style_ = default_style_;
    c->spans_ = spans_;
    c->path_text_enabled_ = path_text_enabled_;
    c->transform_ = transform_;
    return c;
}

void TextNode::set_text(const std::string& text) {
    text_ = text;
    layout_.set_text(text, default_style_);
}

void TextNode::set_rich_text(const std::vector<TextSpan>& spans) {
    spans_ = spans;
    layout_.set_rich_text(spans);
}

TextAnimator& TextNode::add_animator(const std::string& name) {
    animators_.emplace_back(name);
    return animators_.back();
}

void TextNode::remove_animator(i32 index) {
    if (index >= 0 && index < static_cast<i32>(animators_.size()))
        animators_.erase(animators_.begin() + index);
}

void TextNode::value(const NodeValueTable& /*input_values*/,
                      const NodeGlobals& globals,
                      NodeValueTable& output) const {
    i32 w = globals.video_params.width;
    i32 h = globals.video_params.height;
    if (w <= 0 || h <= 0) return;

    // Create a mutable copy of layout for animation
    TextLayout layout_copy = layout_;
    layout_copy.set_bounds(static_cast<f32>(w), static_cast<f32>(h));
    layout_copy.layout();

    // Apply path text
    auto glyphs = layout_copy.glyphs();
    if (path_text_enabled_) {
        path_text_.apply(glyphs);
    }

    // Apply animators
    for (const auto& animator : animators_) {
        animator.apply(glyphs, globals.time);
    }

    // Rasterize
    std::vector<f32> buffer(static_cast<i64>(w) * h * 4, 0.0f);
    const auto& spans = spans_.empty()
        ? std::vector<TextSpan>{{text_, default_style_, 0, static_cast<i32>(text_.size())}}
        : spans_;
    rasterizer_.rasterize(layout_copy, spans, buffer.data(), w, h);

    output.push("texture", NodeValue(ValueType::Texture, std::move(buffer)));
}

} // namespace hola
