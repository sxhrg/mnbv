// hola/text/rich_text.cpp - RichText implementation
#include "hola/text/rich_text.h"

#include "hola/text/shaper.h"
#include "hola/text/text_flow.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hola::text {

namespace {

constexpr char kRichTextDomain[] = "text.rich_text";
constexpr f32 kFlowLayoutUnboundedHeight = 1.0e9f;

bool styles_equal(const TextStyle& lhs, const TextStyle& rhs) {
    return lhs.font.get() == rhs.font.get() &&
           lhs.font_size == rhs.font_size &&
           lhs.color == rhs.color &&
           lhs.letter_spacing == rhs.letter_spacing &&
           lhs.line_spacing == rhs.line_spacing &&
           lhs.align == rhs.align &&
           lhs.baseline == rhs.baseline &&
           lhs.bold == rhs.bold &&
           lhs.italic == rhs.italic &&
           lhs.underline == rhs.underline;
}

std::string to_lower_copy(std::string_view text) {
    std::string lowered;
    lowered.reserve(text.size());
    for (const unsigned char ch : text) {
        lowered.push_back(static_cast<char>(std::tolower(ch)));
    }
    return lowered;
}

std::string trim_copy(std::string_view text) {
    size_t begin = 0;
    while (begin < text.size() &&
           std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }

    size_t end = text.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }

    return std::string(text.substr(begin, end - begin));
}

std::string strip_quotes_copy(std::string_view text) {
    if (text.size() >= 2) {
        const char first = text.front();
        const char last = text.back();
        if ((first == '"' && last == '"') || (first == '\'' && last == '\'')) {
            return std::string(text.substr(1, text.size() - 2));
        }
    }
    return std::string(text);
}

size_t utf8_next_offset(std::string_view text, size_t offset) {
    if (offset >= text.size()) {
        return text.size();
    }

    const unsigned char lead = static_cast<unsigned char>(text[offset]);
    size_t width = 1;
    if ((lead & 0x80u) == 0x00u) {
        width = 1;
    } else if ((lead & 0xE0u) == 0xC0u) {
        width = 2;
    } else if ((lead & 0xF0u) == 0xE0u) {
        width = 3;
    } else if ((lead & 0xF8u) == 0xF0u) {
        width = 4;
    }

    return std::min(text.size(), offset + width);
}

std::vector<size_t> utf8_boundaries(std::string_view text) {
    std::vector<size_t> boundaries;
    boundaries.reserve(text.size() + 1);
    boundaries.push_back(0);

    size_t offset = 0;
    while (offset < text.size()) {
        offset = utf8_next_offset(text, offset);
        boundaries.push_back(offset);
    }
    return boundaries;
}

i32 utf8_codepoint_count(std::string_view text) {
    return static_cast<i32>(utf8_to_codepoints(text).size());
}

std::string utf8_slice(std::string_view text, i32 begin_codepoint, i32 codepoint_count) {
    if (codepoint_count <= 0) {
        return {};
    }

    const auto boundaries = utf8_boundaries(text);
    const i32 total_codepoints = static_cast<i32>(boundaries.size()) - 1;
    const i32 begin = std::clamp(begin_codepoint, 0, total_codepoints);
    const i32 end = std::clamp(begin + codepoint_count, 0, total_codepoints);
    if (end <= begin) {
        return {};
    }

    const size_t byte_begin = boundaries[static_cast<size_t>(begin)];
    const size_t byte_end = boundaries[static_cast<size_t>(end)];
    return std::string(text.substr(byte_begin, byte_end - byte_begin));
}

void reindex_runs(std::vector<StyledRun>& runs) {
    i32 cursor = 0;
    for (auto& run : runs) {
        run.start_index = cursor;
        run.length = utf8_codepoint_count(run.text);
        cursor += run.length;
    }
}

void append_run(std::vector<StyledRun>& runs, std::string text, const TextStyle& style) {
    if (text.empty()) {
        return;
    }

    if (!runs.empty() && styles_equal(runs.back().style, style)) {
        runs.back().text += text;
        return;
    }

    StyledRun run;
    run.text = std::move(text);
    run.style = style;
    runs.push_back(std::move(run));
}

std::optional<u32> parse_color(std::string_view value) {
    const std::string normalized = strip_quotes_copy(trim_copy(value));
    if (normalized.empty() || normalized.front() != '#') {
        return std::nullopt;
    }

    const std::string digits = std::string(std::string_view(normalized).substr(1));
    if ((digits.size() != 6 && digits.size() != 8) ||
        !std::all_of(digits.begin(), digits.end(), [](unsigned char ch) {
            return std::isxdigit(ch) != 0;
        })) {
        return std::nullopt;
    }

    try {
        size_t consumed = 0;
        const u32 parsed = static_cast<u32>(std::stoul(digits, &consumed, 16));
        if (consumed != digits.size()) {
            return std::nullopt;
        }
        if (digits.size() == 6) {
            return (parsed << 8) | 0xFFu;
        }
        return parsed;
    } catch (...) {
        return std::nullopt;
    }
}

Status parse_error(std::string message) {
    return Status::parse_error(std::move(message), kRichTextDomain);
}

bool is_valid_unicode_scalar(u32 codepoint) {
    return codepoint <= 0x10FFFFu &&
           !(codepoint >= 0xD800u && codepoint <= 0xDFFFu);
}

void append_utf8_codepoint(std::string& output, u32 codepoint) {
    if (codepoint <= 0x7Fu) {
        output.push_back(static_cast<char>(codepoint));
        return;
    }
    if (codepoint <= 0x7FFu) {
        output.push_back(static_cast<char>(0xC0u | ((codepoint >> 6) & 0x1Fu)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
        return;
    }
    if (codepoint <= 0xFFFFu) {
        output.push_back(static_cast<char>(0xE0u | ((codepoint >> 12) & 0x0Fu)));
        output.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
        return;
    }

    output.push_back(static_cast<char>(0xF0u | ((codepoint >> 18) & 0x07u)));
    output.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
    output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
}

std::optional<std::string> decode_numeric_html_entity(std::string_view entity) {
    if (entity.size() < 2 || entity.front() != '#') {
        return std::nullopt;
    }

    int base = 10;
    std::string digits;
    if (entity[1] == 'x' || entity[1] == 'X') {
        base = 16;
        digits = std::string(entity.substr(2));
    } else {
        digits = std::string(entity.substr(1));
    }

    if (digits.empty()) {
        return std::nullopt;
    }

    try {
        const auto parsed = std::stoul(digits, nullptr, base);
        if (!is_valid_unicode_scalar(static_cast<u32>(parsed))) {
            return std::nullopt;
        }

        std::string decoded;
        append_utf8_codepoint(decoded, static_cast<u32>(parsed));
        return decoded;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> decode_named_html_entity(std::string_view entity) {
    const std::string normalized = to_lower_copy(entity);
    if (normalized == "amp") {
        return std::string("&");
    }
    if (normalized == "lt") {
        return std::string("<");
    }
    if (normalized == "gt") {
        return std::string(">");
    }
    if (normalized == "quot") {
        return std::string("\"");
    }
    if (normalized == "apos") {
        return std::string("'");
    }
    return std::nullopt;
}

std::string decode_html_entities(std::string_view text) {
    std::string decoded;
    decoded.reserve(text.size());

    for (size_t i = 0; i < text.size();) {
        if (text[i] != '&') {
            decoded.push_back(text[i]);
            ++i;
            continue;
        }

        const size_t semicolon = text.find(';', i + 1);
        if (semicolon == std::string_view::npos) {
            decoded.push_back(text[i]);
            ++i;
            continue;
        }

        const std::string_view entity = text.substr(i + 1, semicolon - i - 1);
        std::optional<std::string> entity_value = decode_named_html_entity(entity);
        if (!entity_value.has_value()) {
            entity_value = decode_numeric_html_entity(entity);
        }

        if (!entity_value.has_value()) {
            decoded.append(text.substr(i, semicolon - i + 1));
            i = semicolon + 1;
            continue;
        }

        decoded += entity_value.value();
        i = semicolon + 1;
    }

    return decoded;
}

} // namespace

RichText::RichText(std::string_view plain_text, const TextStyle& default_style) {
    add_run(std::string(plain_text), default_style);
}

void RichText::add_run(std::string text, const TextStyle& style) {
    append_run(runs_, std::move(text), style);
    reindex_runs(runs_);
}

void RichText::set_style(i32 start, i32 length_value, const TextStyle& style) {
    if (start < 0 || length_value <= 0 || runs_.empty()) {
        return;
    }

    const i32 end = start + length_value;
    std::vector<StyledRun> updated;
    updated.reserve(runs_.size() + 2);

    for (const auto& run : runs_) {
        const i32 run_start = run.start_index;
        const i32 run_end = run_start + run.length;

        if (end <= run_start || start >= run_end) {
            append_run(updated, run.text, run.style);
            continue;
        }

        const i32 overlap_begin = std::max(start, run_start);
        const i32 overlap_end = std::min(end, run_end);
        const i32 before_count = overlap_begin - run_start;
        const i32 middle_count = overlap_end - overlap_begin;
        const i32 after_count = run_end - overlap_end;

        append_run(updated, utf8_slice(run.text, 0, before_count), run.style);
        append_run(updated,
                   utf8_slice(run.text, before_count, middle_count),
                   style);
        append_run(updated,
                   utf8_slice(run.text, before_count + middle_count, after_count),
                   run.style);
    }

    runs_ = std::move(updated);
    reindex_runs(runs_);
}

std::string RichText::plain_text() const {
    std::string text;
    size_t byte_count = 0;
    for (const auto& run : runs_) {
        byte_count += run.text.size();
    }
    text.reserve(byte_count);

    for (const auto& run : runs_) {
        text += run.text;
    }
    return text;
}

TextLayout RichText::layout(f32 max_width) const {
    if (runs_.empty()) {
        return {};
    }

    const geo::LayoutRect region{
        0.0f,
        0.0f,
        max_width > 0.0f ? max_width : 0.0f,
        kFlowLayoutUnboundedHeight
    };
    return layout_rich_text_flow(*this, region).to_text_layout();
}

RichText RichText::from_markup(std::string_view markup, const TextStyle& base_style) {
    RichText rich_text;
    TextStyle current_style = base_style;
    std::string buffer;

    auto flush = [&]() {
        rich_text.add_run(buffer, current_style);
        buffer.clear();
    };

    for (size_t i = 0; i < markup.size();) {
        if (i + 1 < markup.size() && markup.substr(i, 2) == "**") {
            flush();
            current_style.bold = !current_style.bold;
            i += 2;
            continue;
        }
        if (i + 1 < markup.size() && markup.substr(i, 2) == "__") {
            flush();
            current_style.underline = !current_style.underline;
            i += 2;
            continue;
        }
        if (markup[i] == '*') {
            flush();
            current_style.italic = !current_style.italic;
            ++i;
            continue;
        }

        buffer.push_back(markup[i]);
        ++i;
    }

    flush();
    return rich_text;
}

Result<RichText> RichText::from_html(std::string_view html, const TextStyle& base_style) {
    RichText rich_text;
    std::vector<TextStyle> style_stack{base_style};
    std::vector<std::string> tag_stack;
    std::string buffer;

    auto flush = [&]() {
        rich_text.add_run(decode_html_entities(buffer), style_stack.back());
        buffer.clear();
    };

    for (size_t i = 0; i < html.size();) {
        if (html[i] != '<') {
            buffer.push_back(html[i]);
            ++i;
            continue;
        }

        const size_t close = html.find('>', i + 1);
        if (close == std::string_view::npos) {
            return parse_error("Unclosed HTML-like tag");
        }

        flush();

        const std::string token = trim_copy(html.substr(i + 1, close - i - 1));
        if (token.empty()) {
            return parse_error("Empty HTML-like tag");
        }

        if (token.front() == '/') {
            const std::string close_tag =
                to_lower_copy(trim_copy(std::string_view(token).substr(1)));
            if (tag_stack.empty() || tag_stack.back() != close_tag) {
                return parse_error("Mismatched closing tag: " + close_tag);
            }
            tag_stack.pop_back();
            style_stack.pop_back();
            i = close + 1;
            continue;
        }

        const std::string normalized_token = to_lower_copy(trim_copy(token));
        if (normalized_token == "br" || normalized_token == "br/" || normalized_token == "br /") {
            rich_text.add_run("\n", style_stack.back());
            i = close + 1;
            continue;
        }

        TextStyle next_style = style_stack.back();
        std::string tag_name;
        std::string tag_value;

        const size_t equals = token.find('=');
        if (equals == std::string::npos) {
            tag_name = to_lower_copy(token);
        } else {
            tag_name = to_lower_copy(trim_copy(std::string_view(token).substr(0, equals)));
            tag_value = strip_quotes_copy(trim_copy(std::string_view(token).substr(equals + 1)));
        }

        if (tag_name == "b") {
            next_style.bold = true;
        } else if (tag_name == "i") {
            next_style.italic = true;
        } else if (tag_name == "u") {
            next_style.underline = true;
        } else if (tag_name == "size") {
            try {
                next_style.font_size = std::stof(tag_value);
            } catch (...) {
                return parse_error("Invalid size tag value");
            }
        } else if (tag_name == "color") {
            const auto parsed = parse_color(tag_value);
            if (!parsed.has_value()) {
                return parse_error("Invalid color tag value");
            }
            next_style.color = parsed.value();
        } else {
            return parse_error("Unsupported tag: " + tag_name);
        }

        style_stack.push_back(next_style);
        tag_stack.push_back(tag_name);
        i = close + 1;
    }

    if (!tag_stack.empty()) {
        return parse_error("Unclosed HTML-like tag");
    }

    flush();
    return rich_text;
}

i32 RichText::length() const {
    i32 total = 0;
    for (const auto& run : runs_) {
        total += run.length;
    }
    return total;
}

bool RichText::empty() const {
    return runs_.empty() || length() == 0;
}

void RichText::clear() {
    runs_.clear();
}

} // namespace hola::text
