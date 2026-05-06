#include "hola/text/text_template.h"

#include "hola/text/font.h"
#include "hola/text/layout.h"

#include <algorithm>
#include <cctype>
#include <optional>
#include <utility>

namespace hola::text {

namespace {

constexpr char kTextTemplateDomain[] = "text.template";
constexpr f64 kDefaultStaggerSeconds = 0.04;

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

std::string normalize_animation_name(std::string_view name) {
    std::string normalized;
    normalized.reserve(name.size());
    for (const unsigned char ch : name) {
        if (std::isalnum(ch) != 0) {
            normalized.push_back(static_cast<char>(std::tolower(ch)));
        }
    }
    return normalized;
}

std::string normalize_field_key(std::string_view name) {
    std::string normalized;
    normalized.reserve(name.size());
    for (const unsigned char ch : name) {
        if (std::isalnum(ch) != 0) {
            normalized.push_back(static_cast<char>(std::tolower(ch)));
        }
    }
    return normalized;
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

bool is_strict_hex_color(std::string_view digits) {
    if (digits.size() != 6 && digits.size() != 8) {
        return false;
    }

    return std::all_of(digits.begin(), digits.end(), [](unsigned char ch) {
        return std::isxdigit(ch) != 0;
    });
}

const TextTemplate::Field* find_field(const TextTemplate& tmpl, std::string_view name) {
    const auto it = std::find_if(tmpl.fields.begin(),
                                 tmpl.fields.end(),
                                 [name](const TextTemplate::Field& field) {
                                     return field.name == name;
                                 });
    return it != tmpl.fields.end() ? &(*it) : nullptr;
}

std::string resolve_field_value(const TextTemplate::Field& field,
                                const std::unordered_map<std::string, std::string>& values) {
    const auto value_it = values.find(field.name);
    if (value_it != values.end()) {
        return value_it->second;
    }
    return field.default_value;
}

std::optional<f32> parse_number_override(std::string_view value) {
    const std::string normalized = trim_copy(strip_quotes_copy(value));
    if (normalized.empty()) {
        return std::nullopt;
    }

    try {
        size_t consumed = 0;
        const f32 parsed = std::stof(normalized, &consumed);
        if (consumed != normalized.size()) {
            return std::nullopt;
        }
        return parsed;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<u32> parse_color_override(std::string_view value) {
    const std::string normalized = strip_quotes_copy(trim_copy(value));
    if (normalized.empty() || normalized.front() != '#') {
        return std::nullopt;
    }

    const std::string digits = std::string(std::string_view(normalized).substr(1));
    if (!is_strict_hex_color(digits)) {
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

Result<std::shared_ptr<Font>> make_font_override(std::string_view family_name) {
    const std::string family = trim_copy(strip_quotes_copy(family_name));
    if (family.empty()) {
        return Status::invalid_argument("template font field must not be empty",
                                        kTextTemplateDomain);
    }

    auto font_result = Font::create(family, 1.0f);
    if (!font_result.ok()) {
        return font_result.error();
    }

    std::shared_ptr<Font> font = std::move(font_result).value();
    const std::shared_ptr<Font> builtin = Font::create_builtin();
    for (u32 codepoint = 32; codepoint <= 126; ++codepoint) {
        if (const GlyphData* glyph = builtin->glyph(codepoint)) {
            font->set_glyph(codepoint, *glyph);
        }
    }
    return font;
}

Result<TextStyle> resolve_template_style(const TextTemplate& tmpl,
                                         const std::unordered_map<std::string, std::string>& values) {
    TextStyle style = tmpl.base_style;

    for (const auto& field : tmpl.fields) {
        const std::string value = resolve_field_value(field, values);
        if (value.empty()) {
            continue;
        }

        const std::string key = normalize_field_key(field.name);
        switch (field.type) {
        case TextTemplate::Field::Type::Number: {
            const auto parsed = parse_number_override(value);
            if (!parsed.has_value()) {
                return Status::invalid_argument("template number field '" + field.name +
                                                    "' must resolve to a numeric value",
                                                kTextTemplateDomain);
            }

            if (key == "fontsize" || key == "size") {
                if (parsed.value() <= 0.0f) {
                    return Status::invalid_argument("template font_size override must be positive",
                                                    kTextTemplateDomain);
                }
                style.font_size = parsed.value();
            } else if (key == "letterspacing") {
                style.letter_spacing = parsed.value();
            } else if (key == "linespacing") {
                if (parsed.value() <= 0.0f) {
                    return Status::invalid_argument("template line_spacing override must be positive",
                                                    kTextTemplateDomain);
                }
                style.line_spacing = parsed.value();
            }
            break;
        }
        case TextTemplate::Field::Type::Color: {
            if (key == "color" || key == "fontcolor" || key == "textcolor") {
                const auto parsed = parse_color_override(value);
                if (!parsed.has_value()) {
                    return Status::invalid_argument("template color field '" + field.name +
                                                        "' must resolve to #RRGGBB or #RRGGBBAA",
                                                    kTextTemplateDomain);
                }
                style.color = parsed.value();
            }
            break;
        }
        case TextTemplate::Field::Type::Font: {
            if (key == "font" || key == "fontfamily" || key == "fontname") {
                auto font_result = make_font_override(value);
                if (!font_result.ok()) {
                    return font_result.error();
                }
                style.font = std::move(font_result).value();
            }
            break;
        }
        case TextTemplate::Field::Type::Text:
        default:
            break;
        }
    }

    return style;
}

f32 resolve_max_width(const TextTemplate& tmpl, i32 width) {
    if (tmpl.max_width <= 0.0f) {
        return 0.0f;
    }

    const f32 pixel_width = tmpl.max_width * static_cast<f32>(width);
    return std::max(pixel_width, 1.0f);
}

algo::Vec2 resolve_layout_anchor_translation(const TextTemplate& tmpl,
                                             const TextLayout& layout,
                                             i32 width,
                                             i32 height) {
    const auto bbox = layout.bounding_box();

    const f32 anchor_x = tmpl.x * static_cast<f32>(width);
    const f32 anchor_y = tmpl.y * static_cast<f32>(height);

    f32 aligned_x = bbox.x;
    switch (tmpl.alignment) {
    case TextAlign::Center:
        aligned_x = bbox.x + bbox.w * 0.5f;
        break;
    case TextAlign::Right:
        aligned_x = bbox.x + bbox.w;
        break;
    case TextAlign::Left:
    case TextAlign::Justify:
    default:
        break;
    }

    const f32 aligned_y = bbox.y + bbox.h * 0.5f;
    return {anchor_x - aligned_x, anchor_y - aligned_y};
}

CharAnimFunc resolve_animation_preset(std::string_view name, f64 duration_seconds) {
    const std::string normalized = normalize_animation_name(name);
    const f64 duration = std::max(duration_seconds, 1.0e-6);

    if (normalized.empty()) {
        return {};
    }
    if (normalized == "typewriter") {
        return text_anims::typewriter();
    }
    if (normalized == "fadein") {
        return text_anims::fade_in(duration, kDefaultStaggerSeconds);
    }
    if (normalized == "fadeout") {
        return text_anims::fade_out(duration, kDefaultStaggerSeconds);
    }
    if (normalized == "scaleup") {
        return text_anims::scale_up(duration, kDefaultStaggerSeconds);
    }
    if (normalized == "bouncein") {
        return text_anims::bounce_in(duration, kDefaultStaggerSeconds, 32.0f);
    }
    if (normalized == "wave") {
        return text_anims::wave();
    }
    if (normalized == "shake") {
        return text_anims::shake();
    }
    if (normalized == "rotatein") {
        return text_anims::rotate_in(duration, kDefaultStaggerSeconds, 90.0f);
    }
    if (normalized == "colorcycle") {
        return text_anims::color_cycle();
    }
    if (normalized == "karaoke") {
        return text_anims::karaoke();
    }
    return {};
}

struct TemplateAnimationPhase {
    CharAnimFunc animation;
    f64 local_time = 0.0;
};

TemplateAnimationPhase resolve_template_animation(const TextTemplate& tmpl, f64 time) {
    const f64 clamped_time = std::max(time, 0.0);
    const f64 in_duration = std::max(tmpl.in_duration, 0.0);
    const f64 hold_duration = std::max(tmpl.hold_duration, 0.0);
    const f64 out_duration = std::max(tmpl.out_duration, 0.0);

    if (in_duration > 0.0 && clamped_time < in_duration) {
        return {resolve_animation_preset(tmpl.in_animation, in_duration), clamped_time};
    }

    const f64 out_start = in_duration + hold_duration;
    if (out_duration > 0.0 && clamped_time >= out_start) {
        return {resolve_animation_preset(tmpl.out_animation, out_duration),
                std::min(clamped_time - out_start, out_duration)};
    }

    return {};
}

TextStyle make_builtin_style(f32 font_size,
                             u32 color,
                             TextAlign align,
                             TextBaseline baseline = TextBaseline::Alphabetic) {
    TextStyle style;
    style.font = Font::create_builtin();
    style.font_size = font_size;
    style.color = color;
    style.align = align;
    style.baseline = baseline;
    style.line_spacing = 1.2f;
    return style;
}

void append_builtin(TextTemplateLibrary& library, TextTemplate tmpl) {
    library.add(std::move(tmpl));
}

} // namespace

TextTemplateLibrary& TextTemplateLibrary::instance() {
    static TextTemplateLibrary library;
    static bool initialized = false;
    if (!initialized) {
        library.register_builtins();
        initialized = true;
    }
    return library;
}

void TextTemplateLibrary::add(TextTemplate tmpl) {
    auto it = std::find_if(templates_.begin(),
                           templates_.end(),
                           [&tmpl](const TextTemplate& existing) {
                               return existing.name == tmpl.name;
                           });
    if (it != templates_.end()) {
        *it = std::move(tmpl);
        return;
    }

    templates_.push_back(std::move(tmpl));
}

const TextTemplate* TextTemplateLibrary::find(std::string_view name) const {
    const auto it = std::find_if(templates_.begin(),
                                 templates_.end(),
                                 [name](const TextTemplate& tmpl) {
                                     return tmpl.name == name;
                                 });
    return it != templates_.end() ? &(*it) : nullptr;
}

std::vector<const TextTemplate*> TextTemplateLibrary::in_category(std::string_view category) const {
    std::vector<const TextTemplate*> matches;
    for (const auto& tmpl : templates_) {
        if (tmpl.category == category) {
            matches.push_back(&tmpl);
        }
    }
    return matches;
}

std::vector<std::string> TextTemplateLibrary::categories() const {
    std::vector<std::string> categories;
    for (const auto& tmpl : templates_) {
        const auto it = std::find(categories.begin(), categories.end(), tmpl.category);
        if (it == categories.end()) {
            categories.push_back(tmpl.category);
        }
    }
    return categories;
}

std::vector<const TextTemplate*> TextTemplateLibrary::all() const {
    std::vector<const TextTemplate*> result;
    result.reserve(templates_.size());
    for (const auto& tmpl : templates_) {
        result.push_back(&tmpl);
    }
    return result;
}

void TextTemplateLibrary::register_builtins() {
    TextTemplate lower_third;
    lower_third.name = "lower_third";
    lower_third.category = "Lower Third";
    lower_third.template_text = "{{name}}\n{{title}}";
    lower_third.fields = {
        {"name", "Hola Speaker", "Primary name", TextTemplate::Field::Type::Text},
        {"title", "Producer", "Secondary line", TextTemplate::Field::Type::Text},
    };
    lower_third.base_style = make_builtin_style(24.0f, 0xFFFFFFFF, TextAlign::Left);
    lower_third.in_animation = "fade_in";
    lower_third.out_animation = "fade_out";
    lower_third.in_duration = 0.35;
    lower_third.out_duration = 0.35;
    lower_third.hold_duration = 4.0;
    lower_third.x = 0.08f;
    lower_third.y = 0.82f;
    lower_third.max_width = 0.38f;
    lower_third.alignment = TextAlign::Left;
    append_builtin(*this, std::move(lower_third));

    TextTemplate title_card;
    title_card.name = "title_card";
    title_card.category = "Title";
    title_card.template_text = "{{title}}";
    title_card.fields = {
        {"title", "Hola Project", "Main title", TextTemplate::Field::Type::Text},
    };
    title_card.base_style = make_builtin_style(34.0f, 0xFFFFFFFF, TextAlign::Center);
    title_card.in_animation = "scale_up";
    title_card.out_animation = "fade_out";
    title_card.in_duration = 0.45;
    title_card.out_duration = 0.3;
    title_card.hold_duration = 3.0;
    title_card.x = 0.5f;
    title_card.y = 0.48f;
    title_card.max_width = 0.72f;
    title_card.alignment = TextAlign::Center;
    append_builtin(*this, std::move(title_card));

    TextTemplate subtitle;
    subtitle.name = "subtitle";
    subtitle.category = "Subtitle";
    subtitle.template_text = "{{text}}";
    subtitle.fields = {
        {"text", "Subtitle line", "Subtitle body", TextTemplate::Field::Type::Text},
    };
    subtitle.base_style = make_builtin_style(20.0f, 0xFFFFFFFF, TextAlign::Center);
    subtitle.in_animation = "fade_in";
    subtitle.out_animation = "fade_out";
    subtitle.in_duration = 0.15;
    subtitle.out_duration = 0.15;
    subtitle.hold_duration = 2.0;
    subtitle.x = 0.5f;
    subtitle.y = 0.88f;
    subtitle.max_width = 0.82f;
    subtitle.alignment = TextAlign::Center;
    append_builtin(*this, std::move(subtitle));

    TextTemplate credits;
    credits.name = "credits";
    credits.category = "Credits";
    credits.template_text = "{{names}}";
    credits.fields = {
        {"names", "Design\nEngineering\nProduction", "Credit lines", TextTemplate::Field::Type::Text},
    };
    credits.base_style = make_builtin_style(18.0f, 0xFFFFFFFF, TextAlign::Center);
    credits.in_animation = "fade_in";
    credits.out_animation = "fade_out";
    credits.in_duration = 0.4;
    credits.out_duration = 0.4;
    credits.hold_duration = 5.0;
    credits.x = 0.5f;
    credits.y = 0.5f;
    credits.max_width = 0.6f;
    credits.alignment = TextAlign::Center;
    append_builtin(*this, std::move(credits));
}

i32 TextTemplateLibrary::count() const {
    return static_cast<i32>(templates_.size());
}

void TextTemplateLibrary::clear() {
    templates_.clear();
}

std::string resolve_template(const TextTemplate& tmpl,
                             const std::unordered_map<std::string, std::string>& values) {
    std::string resolved;
    resolved.reserve(tmpl.template_text.size());

    size_t cursor = 0;
    while (cursor < tmpl.template_text.size()) {
        const size_t open = tmpl.template_text.find("{{", cursor);
        if (open == std::string::npos) {
            resolved.append(tmpl.template_text, cursor, std::string::npos);
            break;
        }

        resolved.append(tmpl.template_text, cursor, open - cursor);
        const size_t close = tmpl.template_text.find("}}", open + 2);
        if (close == std::string::npos) {
            resolved.append(tmpl.template_text, open, std::string::npos);
            break;
        }

        const std::string field_name = trim_copy(
            std::string_view(tmpl.template_text).substr(open + 2, close - open - 2));

        if (!field_name.empty()) {
            const auto value_it = values.find(field_name);
            if (value_it != values.end()) {
                resolved += value_it->second;
            } else if (const auto* field = find_field(tmpl, field_name)) {
                resolved += field->default_value;
            }
        }

        cursor = close + 2;
    }

    return resolved;
}

Result<std::shared_ptr<img::Image>> render_template(
    const TextTemplate& tmpl,
    const std::unordered_map<std::string, std::string>& values,
    f64 time,
    i32 width,
    i32 height) {
    if (width <= 0 || height <= 0) {
        return Status::invalid_argument("template render target dimensions must be positive",
                                        kTextTemplateDomain);
    }

    auto style_result = resolve_template_style(tmpl, values);
    if (!style_result.ok()) {
        return style_result.error();
    }

    TextStyle style = std::move(style_result).value();
    style.align = tmpl.alignment;

    if (!style.font) {
        return Status::invalid_argument("template render style must include a font",
                                        kTextTemplateDomain);
    }
    if (style.font_size <= 0.0f) {
        return Status::invalid_argument("template render font size must be positive",
                                        kTextTemplateDomain);
    }

    const std::string resolved_text = resolve_template(tmpl, values);
    const f32 max_width = resolve_max_width(tmpl, width);
    const TextLayout layout = layout_text(resolved_text, style, max_width);
    const algo::Vec2 translation =
        resolve_layout_anchor_translation(tmpl, layout, width, height);

    const auto animation = resolve_template_animation(tmpl, time);
    return render_animated_layout(layout,
                                  animation.animation,
                                  animation.local_time,
                                  width,
                                  height,
                                  translation);
}

} // namespace hola::text
