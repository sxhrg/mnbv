// hola/text/text_template.h - Text template system
#pragma once

#include "hola/text/rich_text.h"
#include "hola/text/text_animation.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

namespace hola::text {

// A text template with replaceable fields and animation
struct TextTemplate {
    std::string name;
    std::string category;       // "Lower Third", "Title", "Credits", "Subtitle"

    // Template text with {{field_name}} placeholders
    std::string template_text;

    // Field definitions
    struct Field {
        std::string name;
        std::string default_value;
        std::string description;
        enum class Type { Text, Number, Color, Font } type = Type::Text;
    };
    std::vector<Field> fields;

    // Style
    TextStyle base_style;

    // Animation
    std::string in_animation;       // preset name for entrance
    std::string out_animation;      // preset name for exit
    f64 in_duration = 0.5;
    f64 out_duration = 0.5;
    f64 hold_duration = 3.0;

    // Layout
    // `x` is an alignment-aware horizontal anchor in normalized canvas space.
    // `y` is the vertical center of the laid-out text block in normalized canvas space.
    f32 x = 0, y = 0;
    f32 max_width = 0.8f;          // max width (normalized)
    TextAlign alignment = TextAlign::Left;
};

class TextTemplateLibrary {
public:
    static TextTemplateLibrary& instance();

    void add(TextTemplate tmpl);
    const TextTemplate* find(std::string_view name) const;
    std::vector<const TextTemplate*> in_category(std::string_view category) const;
    std::vector<std::string> categories() const;
    std::vector<const TextTemplate*> all() const;

    // Register built-in templates
    void register_builtins();

    i32 count() const;
    void clear();

private:
    TextTemplateLibrary() = default;
    std::vector<TextTemplate> templates_;
};

// Resolve a template with field values
std::string resolve_template(const TextTemplate& tmpl,
                             const std::unordered_map<std::string, std::string>& values);

// Render a resolved template at a specific time
Result<std::shared_ptr<img::Image>> render_template(
    const TextTemplate& tmpl,
    const std::unordered_map<std::string, std::string>& values,
    f64 time,
    i32 width, i32 height);

} // namespace hola::text
