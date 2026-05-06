#include "subtitle.h"
#include <sstream>
#include <algorithm>
#include <cstring>
#include <cmath>
#include <cctype>

namespace hola {

// ===========================================================================
// SRTParser
// ===========================================================================

i64 SRTParser::parse_timestamp(const std::string& ts) {
    // Format: HH:MM:SS,mmm
    i64 h = 0, m = 0, s = 0, ms = 0;
    char sep1, sep2, sep3;
    std::istringstream iss(ts);
    iss >> h >> sep1 >> m >> sep2 >> s >> sep3 >> ms;
    return h * 3600000 + m * 60000 + s * 1000 + ms;
}

std::string SRTParser::format_timestamp(i64 ms) {
    i64 h = ms / 3600000; ms %= 3600000;
    i64 m = ms / 60000;   ms %= 60000;
    i64 s = ms / 1000;    ms %= 1000;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld,%03lld",
                  (long long)h, (long long)m, (long long)s, (long long)ms);
    return std::string(buf);
}

SubtitleTrack SRTParser::parse(const std::string& content) {
    SubtitleTrack track;
    std::istringstream stream(content);
    std::string line;
    
    while (std::getline(stream, line)) {
        // Trim CR
        if (!line.empty() && line.back() == '\r') line.pop_back();
        
        // Skip empty lines and sequence numbers
        if (line.empty()) continue;
        bool all_digits = true;
        for (char c : line) if (!std::isdigit(c)) { all_digits = false; break; }
        if (all_digits) continue;
        
        // Look for timestamp line: HH:MM:SS,mmm --> HH:MM:SS,mmm
        auto arrow_pos = line.find(" --> ");
        if (arrow_pos != std::string::npos) {
            SubtitleEvent event;
            event.start_time = parse_timestamp(line.substr(0, arrow_pos));
            event.end_time = parse_timestamp(line.substr(arrow_pos + 5));
            
            // Read text lines until empty line
            std::string text;
            while (std::getline(stream, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) break;
                if (!text.empty()) text += '\n';
                text += line;
            }
            event.text = text;
            track.events.push_back(event);
        }
    }
    return track;
}

std::string SRTParser::write(const SubtitleTrack& track) {
    std::ostringstream out;
    for (size_t i = 0; i < track.events.size(); ++i) {
        const auto& e = track.events[i];
        out << (i + 1) << "\n";
        out << format_timestamp(e.start_time) << " --> "
            << format_timestamp(e.end_time) << "\n";
        // Replace internal newlines
        for (char c : e.text) {
            out << c;
        }
        out << "\n\n";
    }
    return out.str();
}

// ===========================================================================
// VTTParser
// ===========================================================================

i64 VTTParser::parse_vtt_time(const std::string& ts) {
    // Format: HH:MM:SS.mmm or MM:SS.mmm
    i64 h = 0, m = 0, s = 0, ms = 0;
    auto parts_count = std::count(ts.begin(), ts.end(), ':');
    std::istringstream iss(ts);
    char sep;
    if (parts_count >= 2) {
        iss >> h >> sep >> m >> sep >> s >> sep >> ms;
    } else {
        iss >> m >> sep >> s >> sep >> ms;
    }
    return h * 3600000 + m * 60000 + s * 1000 + ms;
}

std::string VTTParser::format_vtt_time(i64 ms) {
    i64 h = ms / 3600000; ms %= 3600000;
    i64 m = ms / 60000;   ms %= 60000;
    i64 s = ms / 1000;    ms %= 1000;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld.%03lld",
                  (long long)h, (long long)m, (long long)s, (long long)ms);
    return std::string(buf);
}

SubtitleTrack VTTParser::parse(const std::string& content) {
    SubtitleTrack track;
    std::istringstream stream(content);
    std::string line;
    // Skip WEBVTT header
    std::getline(stream, line);

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        auto arrow_pos = line.find(" --> ");
        if (arrow_pos != std::string::npos) {
            SubtitleEvent event;
            event.start_time = parse_vtt_time(line.substr(0, arrow_pos));
            event.end_time = parse_vtt_time(line.substr(arrow_pos + 5));

            std::string text;
            while (std::getline(stream, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) break;
                if (!text.empty()) text += '\n';
                text += line;
            }
            event.text = text;
            track.events.push_back(event);
        }
    }
    return track;
}

std::string VTTParser::write(const SubtitleTrack& track) {
    std::ostringstream out;
    out << "WEBVTT" << "\n\n";
    for (size_t i = 0; i < track.events.size(); ++i) {
        const auto& e = track.events[i];
        out << format_vtt_time(e.start_time) << " --> "
            << format_vtt_time(e.end_time) << "\n";
        for (char c : e.text) out << c;
        out << "\n\n";
    }
    return out.str();
}

// ===========================================================================
// ASSParser
// ===========================================================================

i64 ASSParser::parse_ass_time(const std::string& ts) {
    // Format: H:MM:SS.cc (centiseconds)
    i64 h = 0, m = 0, s = 0, cs = 0;
    char sep;
    std::istringstream iss(ts);
    iss >> h >> sep >> m >> sep >> s >> sep >> cs;
    return h * 3600000 + m * 60000 + s * 1000 + cs * 10;
}

std::string ASSParser::format_ass_time(i64 ms) {
    i64 h = ms / 3600000; ms %= 3600000;
    i64 m = ms / 60000;   ms %= 60000;
    i64 s = ms / 1000;    ms %= 1000;
    i64 cs = ms / 10;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%lld:%02lld:%02lld.%02lld",
                  (long long)h, (long long)m, (long long)s, (long long)cs);
    return std::string(buf);
}

SubtitleStyle ASSParser::parse_style_line(const std::string& line) {
    SubtitleStyle style;
    // Format: Style: Name,Fontname,Fontsize,PrimaryColour,...
    auto colon_pos = line.find(':');
    if (colon_pos == std::string::npos) return style;
    std::string data = line.substr(colon_pos + 1);
    // Trim leading space
    if (!data.empty() && data[0] == ' ') data = data.substr(1);

    std::vector<std::string> fields;
    std::istringstream ss(data);
    std::string field;
    while (std::getline(ss, field, ',')) {
        fields.push_back(field);
    }

    if (fields.size() >= 3) {
        style.name = fields[0];
        style.font_family = fields[1];
        style.font_size = std::stof(fields[2]);
    }
    if (fields.size() >= 7) {
        style.bold = (fields[6].find('1') != std::string::npos);
    }
    return style;
}

SubtitleEvent ASSParser::parse_dialogue_line(const std::string& line) {
    SubtitleEvent event;
    auto colon_pos = line.find(':');
    if (colon_pos == std::string::npos) return event;
    std::string data = line.substr(colon_pos + 1);
    if (!data.empty() && data[0] == ' ') data = data.substr(1);

    // Split into fields (first 9 are fixed, rest is text)
    std::vector<std::string> fields;
    size_t pos = 0;
    for (i32 i = 0; i < 9 && pos < data.size(); ++i) {
        auto comma = data.find(',', pos);
        if (comma == std::string::npos) comma = data.size();
        fields.push_back(data.substr(pos, comma - pos));
        pos = comma + 1;
    }
    if (pos < data.size()) {
        fields.push_back(data.substr(pos));
    }

    if (fields.size() >= 10) {
        event.start_time = parse_ass_time(fields[1]);
        event.end_time   = parse_ass_time(fields[2]);
        event.style_name = fields[3];
        event.text       = fields[9];
    }
    return event;
}

SubtitleTrack ASSParser::parse(const std::string& content) {
    SubtitleTrack track;
    std::istringstream stream(content);
    std::string line;

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();

        if (line.substr(0, 6) == "Style:") {
            auto style = parse_style_line(line);
            track.styles[style.name] = style;
        }
        else if (line.substr(0, 9) == "Dialogue:") {
            track.events.push_back(parse_dialogue_line(line));
        }
    }
    return track;
}

std::string ASSParser::write(const SubtitleTrack& track) {
    std::ostringstream out;
    out << "[Script Info]\n";
    out << "ScriptType: v4.00+\n";
    out << "\n[V4+ Styles]\n";
    out << "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, "
       << "OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, "
       << "ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, "
       << "Alignment, MarginL, MarginR, MarginV, Encoding\n";

    for (auto& [name, style] : track.styles) {
        out << "Style: " << name << "," << style.font_family
            << "," << style.font_size
            << ",&H00FFFFFF,&H000000FF,&H00000000,&H80000000"
            << "," << (style.bold ? "-1" : "0")
            << ",0,0,0,100,100,0,0,1,"
            << style.outline_width << "," << style.shadow_offset
            << "," << static_cast<i32>(style.alignment)
            << "," << style.margin_l << "," << style.margin_r
            << "," << style.margin_v << ",1\n";
    }

    out << "\n[Events]\n";
    out << "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
    for (auto& e : track.events) {
        out << "Dialogue: 0," << format_ass_time(e.start_time)
            << "," << format_ass_time(e.end_time)
            << "," << e.style_name
            << ",,0,0,0,," << e.text << "\n";
    }
    return out.str();
}

// ===========================================================================
// TTMLParser (simplified)
// ===========================================================================

i64 TTMLParser::parse_ttml_time(const std::string& ts) {
    // Supports HH:MM:SS.mmm and HH:MM:SS:FF formats
    i64 h = 0, m = 0, s = 0, ms = 0;
    char sep;
    std::istringstream iss(ts);
    iss >> h >> sep >> m >> sep >> s;
    if (iss.peek() == '.') {
        iss >> sep >> ms;
    } else if (iss.peek() == ':') {
        i64 frames;
        iss >> sep >> frames;
        ms = frames * 33; // ~30fps approximation
    }
    return h * 3600000 + m * 60000 + s * 1000 + ms;
}

std::string TTMLParser::format_ttml_time(i64 ms) {
    i64 h = ms / 3600000; ms %= 3600000;
    i64 m = ms / 60000;   ms %= 60000;
    i64 s = ms / 1000;    ms %= 1000;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld.%03lld",
                  (long long)h, (long long)m, (long long)s, (long long)ms);
    return std::string(buf);
}

SubtitleTrack TTMLParser::parse(const std::string& content) {
    SubtitleTrack track;
    // Simplified XML-like parsing for <p begin= end=> tags
    size_t pos = 0;
    std::string begin_attr = "begin=";
    std::string end_attr = "end=";

    while (pos < content.size()) {
        auto p_start = content.find("<p ", pos);
        if (p_start == std::string::npos) break;

        auto p_end = content.find('>', p_start);
        if (p_end == std::string::npos) break;

        std::string tag = content.substr(p_start, p_end - p_start + 1);

        auto get_attr = [&](const std::string& attr) -> std::string {
            auto apos = tag.find(attr);
            if (apos == std::string::npos) return "";
            apos += attr.size();
            char delim = tag[apos];
            auto epos = tag.find(delim, apos + 1);
            if (epos == std::string::npos) return "";
            return tag.substr(apos + 1, epos - apos - 1);
        };

        SubtitleEvent event;
        event.start_time = parse_ttml_time(get_attr(begin_attr));
        event.end_time   = parse_ttml_time(get_attr(end_attr));

        // Extract text between > and </p>
        auto text_start = p_end + 1;
        auto text_end = content.find("</p>", text_start);
        if (text_end != std::string::npos) {
            event.text = content.substr(text_start, text_end - text_start);
            pos = text_end + 4;
        } else {
            pos = p_end + 1;
        }
        track.events.push_back(event);
    }
    return track;
}

std::string TTMLParser::write(const SubtitleTrack& track) {
    std::ostringstream out;
    std::string q(1, char(34));
    out << "<?xml version=" + q + "1.0" + q + "?>" << "\n";
    out << "<tt xmlns=" + q + "http://www.w3.org/ns/ttml" + q + ">" << "\n";
    out << "<body><div>" << "\n";
    for (auto& e : track.events) {
        out << "<p begin=" + q + format_ttml_time(e.start_time) + q
            + " end=" + q + format_ttml_time(e.end_time) + q + ">"
            + e.text + "</p>" << "\n";
    }
    out << "</div></body></tt>" << "\n";
    return out.str();
}

// ===========================================================================
// SubtitleRenderer
// ===========================================================================

SubtitleRenderer::SubtitleRenderer() {}
SubtitleRenderer::~SubtitleRenderer() {}

f32 SubtitleRenderer::char_width(char ch, f32 size) {
    (void)ch;
    return size * 0.6f;
}

void SubtitleRenderer::render_char(uint8_t* buffer, i32 buf_w, i32 buf_h,
                                   char ch, f32 x, f32 y, f32 size, const SubColor& color) {
    if (ch < 32 || ch > 126) return;
    i32 cx = static_cast<i32>(x);
    i32 cy = static_cast<i32>(y);
    i32 cw = static_cast<i32>(size * 0.55f);
    i32 ch_h = static_cast<i32>(size * 0.85f);

    for (i32 dy = 0; dy < ch_h; ++dy) {
        for (i32 dx = 0; dx < cw; ++dx) {
            i32 px = cx + dx;
            i32 py = cy + dy;
            if (px < 0 || px >= buf_w || py < 0 || py >= buf_h) continue;
            i32 idx = (py * buf_w + px) * 4;
            f32 src_a = color.a / 255.0f;
            f32 dst_a = buffer[idx + 3] / 255.0f;
            f32 out_a = src_a + dst_a * (1.0f - src_a);
            if (out_a > 0.001f) {
                buffer[idx+0] = static_cast<uint8_t>((color.r*src_a + buffer[idx+0]*dst_a*(1-src_a)) / out_a);
                buffer[idx+1] = static_cast<uint8_t>((color.g*src_a + buffer[idx+1]*dst_a*(1-src_a)) / out_a);
                buffer[idx+2] = static_cast<uint8_t>((color.b*src_a + buffer[idx+2]*dst_a*(1-src_a)) / out_a);
                buffer[idx+3] = static_cast<uint8_t>(out_a * 255.0f);
            }
        }
    }
}

std::vector<SubtitleRenderer::TextLine> SubtitleRenderer::layout_text(
        const std::string& text, const SubtitleStyle& style, i32 w, i32 h) {
    std::vector<TextLine> result;
    std::vector<std::string> raw_lines;
    std::string current;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == 10) {
            raw_lines.push_back(current);
            current.clear();
        } else {
            current += text[i];
        }
    }
    if (!current.empty()) raw_lines.push_back(current);

    f32 line_height = style.font_size * 1.2f;
    f32 total_height = raw_lines.size() * line_height;
    f32 start_y;
    i32 align = static_cast<i32>(style.alignment);
    if (align <= 3) start_y = style.margin_v;
    else if (align <= 6) start_y = (h - total_height) * 0.5f;
    else start_y = h - total_height - style.margin_v;

    for (size_t i = 0; i < raw_lines.size(); ++i) {
        TextLine tl;
        tl.text = raw_lines[i];
        tl.width = 0;
        for (char c : tl.text) tl.width += char_width(c, style.font_size);
        i32 h_align = (align - 1) % 3;
        if (h_align == 0) tl.x = static_cast<f32>(style.margin_l);
        else if (h_align == 1) tl.x = (w - tl.width) * 0.5f;
        else tl.x = w - tl.width - style.margin_r;
        tl.y = start_y + i * line_height;
        result.push_back(tl);
    }
    return result;
}

f32 SubtitleRenderer::compute_fade_alpha(const SubtitleEvent& event, i64 current_time_ms) {
    f32 alpha = 1.0f;
    if (event.fade_in_ms > 0) {
        i64 elapsed = current_time_ms - event.start_time;
        if (elapsed < event.fade_in_ms)
            alpha = std::min(alpha, static_cast<f32>(elapsed) / event.fade_in_ms);
    }
    if (event.fade_out_ms > 0) {
        i64 remaining = event.end_time - current_time_ms;
        if (remaining < event.fade_out_ms)
            alpha = std::min(alpha, static_cast<f32>(remaining) / event.fade_out_ms);
    }
    return std::clamp(alpha, 0.0f, 1.0f);
}

void SubtitleRenderer::render_outline(uint8_t* buffer, i32 w, i32 h,
                                      const SubColor& color, f32 width) {
    if (width <= 0) return;
    i32 r = static_cast<i32>(std::ceil(width));
    std::vector<uint8_t> mask(w * h * 4);
    std::memcpy(mask.data(), buffer, w * h * 4);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            if (mask[(y * w + x) * 4 + 3] > 0) continue;
            bool near_text = false;
            for (i32 dy = -r; dy <= r && !near_text; ++dy) {
                for (i32 dx = -r; dx <= r && !near_text; ++dx) {
                    i32 nx = x + dx, ny = y + dy;
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                    if (dx*dx + dy*dy > r*r) continue;
                    if (mask[(ny * w + nx) * 4 + 3] > 0) near_text = true;
                }
            }
            if (near_text) {
                i32 idx = (y * w + x) * 4;
                buffer[idx+0] = color.r;
                buffer[idx+1] = color.g;
                buffer[idx+2] = color.b;
                buffer[idx+3] = color.a;
            }
        }
    }
}

void SubtitleRenderer::render_shadow(uint8_t* buffer, i32 w, i32 h,
                                     const SubColor& color, f32 ox, f32 oy) {
    if (ox == 0 && oy == 0) return;
    i32 iox = static_cast<i32>(ox);
    i32 ioy = static_cast<i32>(oy);
    std::vector<uint8_t> orig(w * h * 4);
    std::memcpy(orig.data(), buffer, w * h * 4);

    for (i32 y = 0; y < h; ++y) {
        for (i32 x = 0; x < w; ++x) {
            i32 sx = x - iox, sy = y - ioy;
            if (sx < 0 || sx >= w || sy < 0 || sy >= h) continue;
            if (orig[(sy*w+sx)*4+3] > 0 && buffer[(y*w+x)*4+3] == 0) {
                i32 idx = (y * w + x) * 4;
                buffer[idx+0] = color.r;
                buffer[idx+1] = color.g;
                buffer[idx+2] = color.b;
                buffer[idx+3] = color.a;
            }
        }
    }
}

void SubtitleRenderer::render_karaoke(const SubtitleEvent& event, const SubtitleStyle& style,
                                      i64 current_time_ms, uint8_t* buffer, i32 w, i32 h) {
    if (event.karaoke_timings.empty()) return;
    auto text_lines = layout_text(event.text, style, w, h);
    i64 elapsed = current_time_ms - event.start_time;
    i64 accum = 0;
    size_t highlight_chars = 0;
    for (auto& syl : event.karaoke_timings) {
        if (elapsed >= accum + syl.duration_ms) {
            highlight_chars += syl.text.size();
        } else if (elapsed >= accum) {
            f32 frac = static_cast<f32>(elapsed - accum) / syl.duration_ms;
            highlight_chars += static_cast<size_t>(frac * syl.text.size());
            break;
        } else {
            break;
        }
        accum += syl.duration_ms;
    }

    SubColor highlight_color(255, 255, 0, 255);
    size_t char_idx = 0;
    for (auto& tl : text_lines) {
        f32 cx = tl.x;
        for (char c : tl.text) {
            SubColor col = (char_idx < highlight_chars) ? highlight_color : style.primary_color;
            render_char(buffer, w, h, c, cx, tl.y, style.font_size, col);
            cx += char_width(c, style.font_size);
            ++char_idx;
        }
    }
}

void SubtitleRenderer::render_event(const SubtitleEvent& event, const SubtitleStyle& style,
                                    i64 current_time_ms, uint8_t* buffer, i32 w, i32 h) {
    if (current_time_ms < event.start_time || current_time_ms > event.end_time) return;

    f32 fade_alpha = compute_fade_alpha(event, current_time_ms);

    if (event.effect == SubEffect::Karaoke && !event.karaoke_timings.empty()) {
        render_karaoke(event, style, current_time_ms, buffer, w, h);
        return;
    }

    auto text_lines = layout_text(event.text, style, w, h);

    f32 offset_x = 0, offset_y = 0;
    if (event.effect == SubEffect::Move) {
        f32 t = static_cast<f32>(current_time_ms - event.start_time) /
                static_cast<f32>(event.end_time - event.start_time);
        t = std::clamp(t, 0.0f, 1.0f);
        offset_x = event.move_x1 + (event.move_x2 - event.move_x1) * t;
        offset_y = event.move_y1 + (event.move_y2 - event.move_y1) * t;
    }

    if (style.shadow_offset > 0) {
        for (auto& tl : text_lines) {
            f32 cx = tl.x + offset_x + style.shadow_offset;
            f32 cy_pos = tl.y + offset_y + style.shadow_offset;
            for (char c : tl.text) {
                SubColor sc = style.shadow_color;
                sc.a = static_cast<uint8_t>(sc.a * fade_alpha);
                render_char(buffer, w, h, c, cx, cy_pos, style.font_size, sc);
                cx += char_width(c, style.font_size);
            }
        }
    }

    for (auto& tl : text_lines) {
        f32 cx = tl.x + offset_x;
        f32 cy_pos = tl.y + offset_y;
        for (char c : tl.text) {
            SubColor pc = style.primary_color;
            pc.a = static_cast<uint8_t>(pc.a * fade_alpha);
            render_char(buffer, w, h, c, cx, cy_pos, style.font_size, pc);
            cx += char_width(c, style.font_size);
        }
    }
}

// ===========================================================================
// SubtitleEditor
// ===========================================================================

SubtitleEditor::SubtitleEditor() {}
SubtitleEditor::~SubtitleEditor() {}

void SubtitleEditor::add_event(const SubtitleEvent& event) {
    if (!track_) return;
    track_->events.push_back(event);
    track_->sort_by_time();
}

void SubtitleEditor::remove_event(i32 index) {
    if (!track_ || index < 0 || index >= static_cast<i32>(track_->events.size())) return;
    track_->events.erase(track_->events.begin() + index);
}

void SubtitleEditor::split_event(i32 index, i64 split_time_ms) {
    if (!track_ || index < 0 || index >= static_cast<i32>(track_->events.size())) return;
    auto& orig = track_->events[index];
    if (split_time_ms <= orig.start_time || split_time_ms >= orig.end_time) return;
    SubtitleEvent second = orig;
    second.start_time = split_time_ms;
    orig.end_time = split_time_ms;
    track_->events.insert(track_->events.begin() + index + 1, second);
}

void SubtitleEditor::merge_events(i32 index_a, i32 index_b) {
    if (!track_) return;
    i32 n = static_cast<i32>(track_->events.size());
    if (index_a < 0 || index_a >= n || index_b < 0 || index_b >= n) return;
    if (index_a == index_b) return;
    if (index_a > index_b) std::swap(index_a, index_b);
    auto& ea = track_->events[index_a];
    auto& eb = track_->events[index_b];
    ea.end_time = std::max(ea.end_time, eb.end_time);
    ea.start_time = std::min(ea.start_time, eb.start_time);
    ea.text += char(10);
    ea.text += eb.text;
    track_->events.erase(track_->events.begin() + index_b);
}

void SubtitleEditor::shift_times(i64 offset_ms) {
    if (!track_) return;
    for (auto& e : track_->events) {
        e.start_time = std::max(i64(0), e.start_time + offset_ms);
        e.end_time   = std::max(e.start_time, e.end_time + offset_ms);
    }
}

void SubtitleEditor::scale_times(f64 factor, i64 pivot_ms) {
    if (!track_) return;
    for (auto& e : track_->events) {
        e.start_time = pivot_ms + static_cast<i64>((e.start_time - pivot_ms) * factor);
        e.end_time   = pivot_ms + static_cast<i64>((e.end_time - pivot_ms) * factor);
        if (e.start_time < 0) e.start_time = 0;
        if (e.end_time < e.start_time) e.end_time = e.start_time;
    }
}

std::vector<i32> SubtitleEditor::search(const std::string& query) {
    std::vector<i32> results;
    if (!track_) return results;
    for (i32 i = 0; i < static_cast<i32>(track_->events.size()); ++i) {
        if (track_->events[i].text.find(query) != std::string::npos)
            results.push_back(i);
    }
    return results;
}

i32 SubtitleEditor::search_replace(const std::string& query, const std::string& replacement) {
    if (!track_) return 0;
    i32 count = 0;
    for (auto& e : track_->events) {
        size_t pos = 0;
        while ((pos = e.text.find(query, pos)) != std::string::npos) {
            e.text.replace(pos, query.size(), replacement);
            pos += replacement.size();
            ++count;
        }
    }
    return count;
}

void SubtitleEditor::snap_to_audio(AudioBoundaryDetector detector) {
    if (!track_ || !detector) return;
    for (auto& e : track_->events) {
        auto boundaries = detector(e.start_time - 500, e.end_time + 500);
        if (boundaries.empty()) continue;
        i64 best_start = e.start_time, best_start_dist = 500;
        for (auto b : boundaries) {
            i64 d = std::abs(b - e.start_time);
            if (d < best_start_dist) { best_start_dist = d; best_start = b; }
        }
        i64 best_end = e.end_time, best_end_dist = 500;
        for (auto b : boundaries) {
            i64 d = std::abs(b - e.end_time);
            if (d < best_end_dist) { best_end_dist = d; best_end = b; }
        }
        e.start_time = best_start;
        e.end_time = best_end;
    }
}

// ===========================================================================
// SubtitleNode
// ===========================================================================

SubtitleNode::SubtitleNode() {
    editor.set_track(&track);
}
SubtitleNode::~SubtitleNode() {}

void SubtitleNode::process(uint8_t* rgba_buffer, i32 w, i32 h, i64 time_ms) {
    if (!visible) return;
    for (auto& event : track.events) {
        if (time_ms < event.start_time || time_ms > event.end_time) continue;
        auto it = track.styles.find(event.style_name);
        const SubtitleStyle& style = (it != track.styles.end()) ? it->second : track.default_style;
        renderer.render_event(event, style, time_ms, rgba_buffer, w, h);
    }
}

} // namespace hola