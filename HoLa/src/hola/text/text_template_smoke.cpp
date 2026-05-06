#include "hola/text/text_animation.h"
#include "hola/text/text_template.h"

#include "hola/text/font.h"
#include "hola/text/layout.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <unordered_map>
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
    i32 height() const { return valid ? bottom - top + 1 : 0; }
    f32 center_x() const { return valid ? (static_cast<f32>(left) + static_cast<f32>(right)) * 0.5f : 0.0f; }
    f32 center_y() const { return valid ? (static_cast<f32>(top) + static_cast<f32>(bottom)) * 0.5f : 0.0f; }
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

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

TextStyle make_style(u32 color = 0xFFFFFFFF, f32 font_size = 18.0f) {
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

bool has_nonzero_alpha(const img::Image& image) {
    return alpha_bounds(image).valid;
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

void reset_template_library_to_builtins() {
    auto& library = TextTemplateLibrary::instance();
    library.clear();
    library.register_builtins();
}

void assert_template_resolution_uses_defaults_and_overrides() {
    TextTemplate tmpl;
    tmpl.template_text = "{{name}} - {{title}}";
    tmpl.fields = {
        {"name", "Ada", "Person name", TextTemplate::Field::Type::Text},
        {"title", "Engineer", "Role", TextTemplate::Field::Type::Text},
    };

    const std::string resolved = resolve_template(
        tmpl,
        std::unordered_map<std::string, std::string>{{"name", "Grace"}});
    require(resolved == "Grace - Engineer",
            "template resolution should use overrides and field defaults");
}

void assert_centered_template_layout_respects_anchor_and_width() {
    TextTemplate tmpl;
    tmpl.template_text = "{{text}}";
    tmpl.fields = {
        {"text", "Template layout verification smoke", "Body", TextTemplate::Field::Type::Text},
    };
    tmpl.base_style = make_style(0xFFFFFFFF, 20.0f);
    tmpl.x = 0.5f;
    tmpl.y = 0.5f;
    tmpl.max_width = 0.35f;
    tmpl.alignment = TextAlign::Center;
    tmpl.hold_duration = 1.0;

    const auto image = require_ok(
        render_template(tmpl, {}, 0.5, 240, 160),
        "rendering centered template failed");
    const auto bounds = alpha_bounds(*image);

    require(bounds.valid, "centered template should render visible pixels");
    require(std::abs(bounds.center_x() - 120.0f) <= 18.0f,
            "centered template should stay centered around its horizontal anchor");
    require(std::abs(bounds.center_y() - 80.0f) <= 18.0f,
            "centered template should stay centered around its vertical anchor");
    require(bounds.width() <= 96,
            "centered template should stay within the requested width band");
}

void assert_left_anchored_template_layout_respects_anchor() {
    TextTemplate tmpl;
    tmpl.template_text = "{{name}}\n{{title}}";
    tmpl.fields = {
        {"name", "Hola Layout", "Name", TextTemplate::Field::Type::Text},
        {"title", "Template Smoke", "Title", TextTemplate::Field::Type::Text},
    };
    tmpl.base_style = make_style(0x00FFAAFF, 16.0f);
    tmpl.x = 0.10f;
    tmpl.y = 0.80f;
    tmpl.max_width = 0.35f;
    tmpl.alignment = TextAlign::Left;
    tmpl.hold_duration = 1.0;

    const auto image = require_ok(
        render_template(tmpl, {}, 0.5, 240, 160),
        "rendering left-anchored template failed");
    const auto bounds = alpha_bounds(*image);

    require(bounds.valid, "left-anchored template should render visible pixels");
    require(bounds.left >= 10,
            "left-anchored template should stay near its left anchor");
    require(bounds.right <= 24 + 84 + 12,
            "left-anchored template should not exceed its requested width band");
    require(bounds.center_y() >= 110.0f,
            "left-anchored template should stay near its lower vertical anchor");
}

void assert_template_animation_phases_change_visibility() {
    TextTemplate tmpl;
    tmpl.template_text = "{{text}}";
    tmpl.fields = {
        {"text", "Fade In", "Body", TextTemplate::Field::Type::Text},
    };
    tmpl.base_style = make_style(0xFFFFFFFF, 22.0f);
    tmpl.in_animation = "fade_in";
    tmpl.in_duration = 0.8;
    tmpl.hold_duration = 0.5;
    tmpl.out_duration = 0.0;
    tmpl.x = 0.5f;
    tmpl.y = 0.5f;
    tmpl.max_width = 0.5f;
    tmpl.alignment = TextAlign::Center;

    const auto entering = require_ok(
        render_template(tmpl, {}, 0.0, 220, 120),
        "rendering template entering phase failed");
    const auto visible = require_ok(
        render_template(tmpl, {}, 0.8, 220, 120),
        "rendering template visible phase failed");

    require(!has_nonzero_alpha(*entering),
            "fade-in templates should start fully transparent at time zero");
    require(has_nonzero_alpha(*visible),
            "fade-in templates should become visible once the entrance finishes");
}

void assert_template_library_registers_and_discovers_builtins() {
    auto& library = TextTemplateLibrary::instance();
    library.clear();
    require(library.count() == 0,
            "cleared template library should report zero templates");

    library.register_builtins();
    require(library.count() == 4,
            "builtin registration should populate the four default templates");

    const auto* lower_third = library.find("lower_third");
    const auto* title_card = library.find("title_card");
    const auto* subtitle = library.find("subtitle");
    const auto* credits = library.find("credits");
    require(lower_third != nullptr && title_card != nullptr &&
                subtitle != nullptr && credits != nullptr,
            "builtin registration should make every default template discoverable by name");
    require(subtitle->category == "Subtitle" &&
                subtitle->alignment == TextAlign::Center &&
                std::abs(subtitle->y - 0.88f) <= 0.0001f,
            "subtitle builtin should preserve its published category and layout defaults");

    const auto subtitle_templates = library.in_category("Subtitle");
    require(subtitle_templates.size() == 1 &&
                subtitle_templates.front()->name == "subtitle",
            "category lookup should return the expected builtin template");

    const auto categories = library.categories();
    require(categories.size() == 4,
            "builtin categories should stay unique");
    require(std::find(categories.begin(), categories.end(), "Lower Third") != categories.end() &&
                std::find(categories.begin(), categories.end(), "Title") != categories.end() &&
                std::find(categories.begin(), categories.end(), "Subtitle") != categories.end() &&
                std::find(categories.begin(), categories.end(), "Credits") != categories.end(),
            "builtin categories should enumerate all default template groups");

    const auto all_templates = library.all();
    require(static_cast<i32>(all_templates.size()) == library.count(),
            "all() should surface every registered builtin template exactly once");
}

void assert_template_library_replaces_same_named_templates_without_duplication() {
    auto& library = TextTemplateLibrary::instance();
    library.clear();

    TextTemplate subtitle_variant;
    subtitle_variant.name = "subtitle";
    subtitle_variant.category = "Subtitle";
    subtitle_variant.template_text = "{{text}}";
    subtitle_variant.fields = {
        {"text", "First", "Subtitle line", TextTemplate::Field::Type::Text},
    };
    subtitle_variant.base_style = make_style(0xFFFFFFFF, 20.0f);
    subtitle_variant.hold_duration = 2.0;

    library.add(subtitle_variant);
    require(library.count() == 1,
            "adding a new template should increase library size");

    TextTemplate replacement = subtitle_variant;
    replacement.template_text = "Updated {{text}}";
    replacement.hold_duration = 6.5;
    library.add(std::move(replacement));

    require(library.count() == 1,
            "adding a template with the same name should replace instead of duplicate");
    const auto* resolved = library.find("subtitle");
    require(resolved != nullptr &&
                resolved->template_text == "Updated {{text}}" &&
                std::abs(resolved->hold_duration - 6.5) <= 0.0001,
            "same-name template replacement should update the stored definition");

    reset_template_library_to_builtins();
}

void assert_typed_fields_override_template_render_style() {
    TextTemplate tmpl;
    tmpl.template_text = "{{text}}";
    tmpl.fields = {
        {"text", "Typed fields render", "Body", TextTemplate::Field::Type::Text},
        {"font_family", "Template Sans", "Font family", TextTemplate::Field::Type::Font},
        {"font_size", "18", "Font size", TextTemplate::Field::Type::Number},
        {"color", "#3366CC", "Tint", TextTemplate::Field::Type::Color},
    };
    tmpl.base_style.font_size = 0.0f;
    tmpl.alignment = TextAlign::Center;
    tmpl.x = 0.5f;
    tmpl.y = 0.5f;
    tmpl.max_width = 0.6f;
    tmpl.hold_duration = 1.0;

    const auto base = require_ok(
        render_template(tmpl, {}, 0.25, 240, 120),
        "typed field defaults should satisfy template render style requirements");
    const auto base_bounds = alpha_bounds(*base);
    const auto base_color = find_opaque_pixel_color(*base);

    require(base_bounds.valid,
            "typed font and font_size fields should make rendering visible even without a base font");
    require(base_color.has_value() && base_color.value() == 0x3366CCFFu,
            "typed color defaults should override the rendered glyph color");

    const auto overridden = require_ok(
        render_template(tmpl,
                        {{"font_size", "30"}, {"color", "#CC5522"}},
                        0.25,
                        240,
                        120),
        "typed field overrides should update the template render style");
    const auto override_bounds = alpha_bounds(*overridden);
    const auto override_color = find_opaque_pixel_color(*overridden);

    require(override_bounds.valid && override_bounds.height() > base_bounds.height(),
            "typed number overrides should update the rendered glyph size");
    require(override_color.has_value() && override_color.value() == 0xCC5522FFu,
            "typed color overrides should replace the default glyph tint");
}

void assert_invalid_typed_field_values_fail_fast() {
    TextTemplate tmpl;
    tmpl.template_text = "{{text}}";
    tmpl.fields = {
        {"text", "Typed fields render", "Body", TextTemplate::Field::Type::Text},
        {"font_family", "Template Sans", "Font family", TextTemplate::Field::Type::Font},
        {"font_size", "18", "Font size", TextTemplate::Field::Type::Number},
        {"color", "#3366CC", "Tint", TextTemplate::Field::Type::Color},
    };
    tmpl.base_style.font_size = 0.0f;
    tmpl.hold_duration = 1.0;

    require(!render_template(tmpl, {{"font_size", "oops"}}, 0.25, 240, 120).ok(),
            "typed number overrides should reject non-numeric font_size values");
    require(!render_template(tmpl, {{"color", "#bad"}}, 0.25, 240, 120).ok(),
            "typed color overrides should reject malformed hex colors");
    require(!render_template(tmpl, {{"color", "#33-66-CC"}}, 0.25, 240, 120).ok(),
            "typed color overrides should reject punctuated hex colors instead of normalizing them");
    require(!render_template(tmpl, {{"color", "#3366CCzz"}}, 0.25, 240, 120).ok(),
            "typed color overrides should reject partial hex parses with trailing invalid digits");
}

void assert_rotation_transform_affects_rendered_bounds() {
    const TextStyle style = make_style(0xFFFFFFFF, 28.0f);
    const TextLayout layout = layout_text("L", style, 0.0f);

    const auto base = require_ok(
        render_animated_layout(layout,
                               [](i32, i32, f64) -> CharTransform { return {}; },
                               0.0,
                               96,
                               96,
                               {24.0f, 24.0f}),
        "rendering base animated layout failed");
    const auto rotated = require_ok(
        render_animated_layout(layout,
                               [](i32, i32, f64) -> CharTransform {
                                   CharTransform transform;
                                   transform.rotation_deg = 90.0f;
                                   return transform;
                               },
                               0.0,
                               96,
                               96,
                               {24.0f, 24.0f}),
        "rendering rotated animated layout failed");

    const auto base_bounds = alpha_bounds(*base);
    const auto rotated_bounds = alpha_bounds(*rotated);
    require(base_bounds.valid && rotated_bounds.valid,
            "animated layout renders should both contain visible pixels");
    require(std::abs(base_bounds.width() - rotated_bounds.width()) >= 2 ||
                std::abs(base_bounds.height() - rotated_bounds.height()) >= 2,
            "rotation should change the rendered alpha bounds for an asymmetric glyph");
}

} // namespace

int main() {
    reset_template_library_to_builtins();
    assert_template_resolution_uses_defaults_and_overrides();
    assert_centered_template_layout_respects_anchor_and_width();
    assert_left_anchored_template_layout_respects_anchor();
    assert_template_animation_phases_change_visibility();
    assert_template_library_registers_and_discovers_builtins();
    assert_template_library_replaces_same_named_templates_without_duplication();
    assert_typed_fields_override_template_render_style();
    assert_invalid_typed_field_values_fail_fast();
    assert_rotation_transform_affects_rendered_bounds();
    std::cout << "text_template_smoke_ok" << std::endl;
    return 0;
}
