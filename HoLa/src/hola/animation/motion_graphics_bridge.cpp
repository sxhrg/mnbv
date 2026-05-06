#include "hola/animation/motion_graphics_bridge.h"

#include "hola/animation/motion_graphics_effects_compat.h"
#include "hola/core/type_meta.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace hola::animation {
namespace {

constexpr std::string_view kDomain = "animation.motion_graphics_bridge";
constexpr std::string_view kInternalScope = "motion_graphics";
constexpr std::string_view kPropertyScope = "properties";
constexpr std::string_view kTemplateScope = "template";
constexpr std::string_view kTemplateComponentScope = "template_component";
constexpr std::string_view kAnimationScopePrefix = "animation.";
constexpr std::string_view kRootKindValue = "motion_template_instance";
constexpr std::string_view kRootTypeId = "hola.animation.motion_graphics.instance";
constexpr std::string_view kRootBridgeDisplayName = "Motion Graphics Root";
constexpr std::string_view kBindingPrefix = "binding|";
constexpr std::string_view kBindingFieldSourceKind = "source_kind";
constexpr std::string_view kBindingFieldSourceParameter = "source_parameter";
constexpr std::string_view kParameterSchemaPrefix = "parameter|";
constexpr std::string_view kParameterSchemaFieldDisplayName = "display_name";
constexpr std::string_view kParameterSchemaFieldMinValue = "min_value";
constexpr std::string_view kParameterSchemaFieldMaxValue = "max_value";
constexpr std::string_view kParameterSchemaFieldChoicePrefix = "choice|";
constexpr std::string_view kParameterSchemaFieldChoiceDisplayNamePrefix = "choice_display_name|";
const SemanticVersion kMotionGraphicsTypeVersion{1, 2, 0};

Result<expr::ParamValue> normalize_template_parameter_value(const AnimationObject& root,
                                                            std::string_view parameter_name,
                                                            expr::ParamValue value);

template <typename T>
void register_motion_graphics_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name), kMotionGraphicsTypeVersion));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Runtime metadata registration is best-effort for motion graphics contracts.
    }
}

std::string trim_copy(std::string_view text) {
    size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start])) != 0) {
        ++start;
    }

    size_t end = text.size();
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }

    return std::string(text.substr(start, end - start));
}

bool starts_with(std::string_view text, std::string_view prefix) {
    return text.size() >= prefix.size() &&
           text.substr(0, prefix.size()) == prefix;
}

bool contains_token(std::string_view haystack, std::string_view needle) {
    const auto haystack_key = expr::sanitize_alias(haystack);
    const auto needle_key = expr::sanitize_alias(needle);
    return !needle_key.empty() && haystack_key.find(needle_key) != std::string::npos;
}

std::string title_case(std::string_view text) {
    std::string result;
    result.reserve(text.size());

    bool capitalize = true;
    for (const char ch : text) {
        if (ch == '_' || ch == '-' || ch == '.') {
            result.push_back(' ');
            capitalize = true;
            continue;
        }

        if (capitalize) {
            result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
            capitalize = false;
        } else {
            result.push_back(ch);
        }
    }

    return result.empty() ? std::string("Element") : result;
}

std::vector<std::string> choice_display_names_with_fallbacks(
    const std::vector<std::string>& choice_values,
    std::vector<std::string> choice_display_names = {}) {
    if (choice_display_names.size() < choice_values.size()) {
        choice_display_names.resize(choice_values.size());
    } else if (choice_display_names.size() > choice_values.size()) {
        choice_display_names.resize(choice_values.size());
    }

    for (size_t index = 0; index < choice_values.size(); ++index) {
        if (choice_display_names[index].empty()) {
            choice_display_names[index] = title_case(choice_values[index]);
        }
    }
    return choice_display_names;
}

Result<void> validate_choice_display_names(std::string_view parameter_name,
                                           const std::vector<std::string>& choice_values,
                                           const std::vector<std::string>& choice_display_names) {
    const auto effective_display_names =
        choice_display_names_with_fallbacks(choice_values, choice_display_names);
    std::unordered_map<std::string, std::string> label_to_choice;
    std::unordered_set<std::string> canonical_choices(choice_values.begin(), choice_values.end());
    for (size_t index = 0; index < choice_values.size() && index < effective_display_names.size();
         ++index) {
        const auto& canonical_choice = choice_values[index];
        const auto& display_name = effective_display_names[index];
        if (canonical_choices.contains(display_name) && display_name != canonical_choice) {
            return Status::invalid_argument(
                "motion graphics choice parameter choice label collides with canonical choice: " +
                    std::string(parameter_name),
                std::string(kDomain));
        }

        const auto [it, inserted] = label_to_choice.emplace(display_name, canonical_choice);
        if (!inserted && it->second != canonical_choice) {
            return Status::invalid_argument(
                "motion graphics choice parameter contains ambiguous choice label: " +
                    std::string(parameter_name),
                std::string(kDomain));
        }
    }
    return {};
}

Result<expr::ParamValue> normalize_parameter_value_against_schema(
    std::string_view parameter_name,
    expr::ParamType expected_type,
    std::optional<f64> min_value,
    std::optional<f64> max_value,
    const std::vector<std::string>& choice_values,
    const std::vector<std::string>& choice_display_names,
    expr::ParamValue value) {
    switch (expected_type) {
    case expr::ParamType::Bool:
    case expr::ParamType::Int:
    case expr::ParamType::Int64:
    case expr::ParamType::Float:
    case expr::ParamType::Double: {
        const auto numeric = expr::value_to_f64(value);
        if (!numeric.ok()) {
            return Status::invalid_argument("motion graphics template parameter expects numeric value: " +
                                                std::string(parameter_name),
                                            std::string(kDomain));
        }

        if (min_value.has_value() && numeric.value() + 1e-9 < *min_value) {
            return Status::invalid_argument(
                "motion graphics template parameter value is below minimum: " +
                    std::string(parameter_name),
                std::string(kDomain));
        }

        if (max_value.has_value() && numeric.value() - 1e-9 > *max_value) {
            return Status::invalid_argument(
                "motion graphics template parameter value is above maximum: " +
                    std::string(parameter_name),
                std::string(kDomain));
        }

        return expr::cast_numeric_value(numeric.value(), expected_type);
    }
    case expr::ParamType::String: {
        const auto* text = std::get_if<std::string>(&value);
        if (text == nullptr) {
            return Status::invalid_argument("motion graphics template parameter expects string value: " +
                                                std::string(parameter_name),
                                            std::string(kDomain));
        }

        if (!choice_values.empty()) {
            const auto choice_it = std::find(choice_values.begin(), choice_values.end(), *text);
            if (choice_it != choice_values.end()) {
                return expr::ParamValue(*text);
            }

            const auto display_names =
                choice_display_names_with_fallbacks(choice_values, choice_display_names);
            std::optional<size_t> matched_choice_index;
            for (size_t index = 0; index < display_names.size() && index < choice_values.size();
                 ++index) {
                if (display_names[index] != *text) {
                    continue;
                }
                if (matched_choice_index.has_value() &&
                    choice_values[*matched_choice_index] != choice_values[index]) {
                    return Status::invalid_argument(
                        "motion graphics template parameter choice label is ambiguous: " +
                            std::string(parameter_name),
                        std::string(kDomain));
                }
                matched_choice_index = index;
            }
            if (matched_choice_index.has_value()) {
                return expr::ParamValue(choice_values[*matched_choice_index]);
            }

            return Status::invalid_argument(
                "motion graphics template parameter value is not an allowed choice: " +
                    std::string(parameter_name),
                std::string(kDomain));
        }

        return value;
    }
    case expr::ParamType::FloatArray: {
        if (const auto* values = std::get_if<std::vector<f32>>(&value); values != nullptr) {
            if (values->size() != 3 && values->size() != 4) {
                return Status::invalid_argument(
                    "motion graphics template parameter array value must contain 3 or 4 components: " +
                        std::string(parameter_name),
                    std::string(kDomain));
            }
            return expr::ParamValue(*values);
        }
        if (const auto* values = std::get_if<std::vector<f64>>(&value); values != nullptr) {
            if (values->size() != 3 && values->size() != 4) {
                return Status::invalid_argument(
                    "motion graphics template parameter array value must contain 3 or 4 components: " +
                        std::string(parameter_name),
                    std::string(kDomain));
            }
            std::vector<f32> normalized;
            normalized.reserve(values->size());
            for (const auto component : *values) {
                normalized.push_back(static_cast<f32>(component));
            }
            return expr::ParamValue(std::move(normalized));
        }
        return Status::invalid_argument("motion graphics template parameter expects array value: " +
                                            std::string(parameter_name),
                                        std::string(kDomain));
    }
    case expr::ParamType::DoubleArray: {
        if (const auto* values = std::get_if<std::vector<f64>>(&value); values != nullptr) {
            if (values->size() != 3 && values->size() != 4) {
                return Status::invalid_argument(
                    "motion graphics template parameter array value must contain 3 or 4 components: " +
                        std::string(parameter_name),
                    std::string(kDomain));
            }
            return expr::ParamValue(*values);
        }
        if (const auto* values = std::get_if<std::vector<f32>>(&value); values != nullptr) {
            if (values->size() != 3 && values->size() != 4) {
                return Status::invalid_argument(
                    "motion graphics template parameter array value must contain 3 or 4 components: " +
                        std::string(parameter_name),
                    std::string(kDomain));
            }
            std::vector<f64> normalized;
            normalized.reserve(values->size());
            for (const auto component : *values) {
                normalized.push_back(static_cast<f64>(component));
            }
            return expr::ParamValue(std::move(normalized));
        }
        return Status::invalid_argument("motion graphics template parameter expects array value: " +
                                            std::string(parameter_name),
                                        std::string(kDomain));
    }
    case expr::ParamType::None:
        return value;
    }

    return value;
}

std::optional<f64> parse_number(std::string_view text) {
    const std::string trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return std::nullopt;
    }

    char* end = nullptr;
    const double value = std::strtod(trimmed.c_str(), &end);
    if (end == nullptr || *end != '\0') {
        return std::nullopt;
    }
    return value;
}

std::optional<int> parse_hex_digit(char ch) {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return 10 + (ch - 'a');
    }
    if (ch >= 'A' && ch <= 'F') {
        return 10 + (ch - 'A');
    }
    return std::nullopt;
}

std::optional<size_t> parse_non_negative_index(std::string_view text) {
    const std::string trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return std::nullopt;
    }

    char* end = nullptr;
    const auto value = std::strtoll(trimmed.c_str(), &end, 10);
    if (end == nullptr || *end != '\0' || value < 0) {
        return std::nullopt;
    }
    return static_cast<size_t>(value);
}

Result<std::vector<f64>> parse_color_value(std::string_view text) {
    const std::string trimmed = trim_copy(text);
    if (trimmed.empty()) {
        return Status::invalid_argument("empty motion graphics color value", std::string(kDomain));
    }

    if (trimmed[0] == '#') {
        if (trimmed.size() != 7 && trimmed.size() != 9) {
            return Status::invalid_argument("hex color must use #RRGGBB or #RRGGBBAA",
                                            std::string(kDomain));
        }

        std::vector<f64> rgba;
        rgba.reserve(4);
        for (size_t index = 1; index + 1 < trimmed.size(); index += 2) {
            const auto high = parse_hex_digit(trimmed[index]);
            const auto low = parse_hex_digit(trimmed[index + 1]);
            if (!high.has_value() || !low.has_value()) {
                return Status::invalid_argument("invalid motion graphics color component",
                                                std::string(kDomain));
            }
            rgba.push_back(static_cast<f64>((*high * 16) + *low) / 255.0);
        }
        if (rgba.size() == 3) {
            rgba.push_back(1.0);
        }
        return rgba;
    }

    std::vector<f64> rgba;
    std::string token;
    for (size_t index = 0; index <= trimmed.size(); ++index) {
        const bool at_end = index == trimmed.size();
        const char ch = at_end ? ',' : trimmed[index];
        if (ch == ',' || ch == ' ' || ch == '\t') {
            if (!token.empty()) {
                const auto numeric = parse_number(token);
                if (!numeric.has_value()) {
                    return Status::invalid_argument("invalid motion graphics numeric color component",
                                                    std::string(kDomain));
                }
                rgba.push_back(*numeric);
                token.clear();
            }
            continue;
        }
        token.push_back(ch);
    }

    if (rgba.size() == 3) {
        rgba.push_back(1.0);
    }
    if (rgba.size() != 4) {
        return Status::invalid_argument("motion graphics color must contain 3 or 4 components",
                                        std::string(kDomain));
    }
    return rgba;
}

std::vector<f64> rgba_from_f32(const f32 rgba[4]) {
    return {static_cast<f64>(rgba[0]),
            static_cast<f64>(rgba[1]),
            static_cast<f64>(rgba[2]),
            static_cast<f64>(rgba[3])};
}

std::optional<std::array<f64, 4>> rgba_from_value(const expr::ParamValue& value) {
    if (const auto* values = std::get_if<std::vector<f64>>(&value); values != nullptr) {
        if (values->size() == 4) {
            return std::array<f64, 4>{(*values)[0], (*values)[1], (*values)[2], (*values)[3]};
        }
        if (values->size() == 3) {
            return std::array<f64, 4>{(*values)[0], (*values)[1], (*values)[2], 1.0};
        }
    }

    if (const auto* values = std::get_if<std::vector<f32>>(&value); values != nullptr) {
        if (values->size() == 4) {
            return std::array<f64, 4>{static_cast<f64>((*values)[0]),
                                      static_cast<f64>((*values)[1]),
                                      static_cast<f64>((*values)[2]),
                                      static_cast<f64>((*values)[3])};
        }
        if (values->size() == 3) {
            return std::array<f64, 4>{static_cast<f64>((*values)[0]),
                                      static_cast<f64>((*values)[1]),
                                      static_cast<f64>((*values)[2]),
                                      1.0};
        }
    }

    return std::nullopt;
}

expr::ParamType map_template_param_type(::hola::ParamType type) {
    switch (type) {
    case ::hola::ParamType::Text:
    case ::hola::ParamType::Font:
    case ::hola::ParamType::Image:
        return expr::ParamType::String;
    case ::hola::ParamType::Color:
        return expr::ParamType::DoubleArray;
    case ::hola::ParamType::Number:
        return expr::ParamType::Double;
    }
    return expr::ParamType::String;
}

expr::ParamValue parse_template_default_value(const ::hola::TemplateParam& param) {
    switch (param.type) {
    case ::hola::ParamType::Text:
    case ::hola::ParamType::Font:
    case ::hola::ParamType::Image:
        return param.default_value;
    case ::hola::ParamType::Number: {
        const auto numeric = parse_number(param.default_value);
        return numeric.has_value() ? expr::ParamValue(*numeric) : expr::ParamValue(f64(0.0));
    }
    case ::hola::ParamType::Color: {
        const auto color = parse_color_value(param.default_value);
        return color.ok()
            ? expr::ParamValue(color.value())
            : expr::ParamValue(std::vector<f64>{0.0, 0.0, 0.0, 1.0});
    }
    }
    return param.default_value;
}

expr::ParameterAddress make_address(const StableId& object_id,
                                    std::string_view scope,
                                    std::string_view parameter) {
    return {object_id, std::string(scope), std::string(parameter)};
}

expr::ParameterAddress make_internal_address(const StableId& object_id, std::string_view parameter) {
    return make_address(object_id, kInternalScope, parameter);
}

expr::ParameterAddress make_property_address(const StableId& object_id, std::string_view parameter) {
    return make_address(object_id, kPropertyScope, parameter);
}

expr::ParameterAddress make_template_address(const StableId& object_id, std::string_view parameter) {
    return make_address(object_id, kTemplateScope, parameter);
}

std::string_view color_component_name(i32 component) {
    switch (component) {
    case 0: return "r";
    case 1: return "g";
    case 2: return "b";
    case 3: return "a";
    }
    return "x";
}

expr::ParameterAddress make_template_component_address(const StableId& object_id,
                                                       std::string_view parameter,
                                                       i32 component) {
    return make_address(object_id,
                        kTemplateComponentScope,
                        expr::sanitize_alias(parameter) + "_" +
                            std::string(color_component_name(component)));
}

std::string template_parameter_alias(std::string_view parameter_name) {
    return "mg_param_" + expr::sanitize_alias(parameter_name);
}

std::string template_component_alias(std::string_view parameter_name, i32 component) {
    return template_parameter_alias(parameter_name) + "_" + std::string(color_component_name(component));
}

bool is_numeric_type(expr::ParamType type) {
    switch (type) {
    case expr::ParamType::Bool:
    case expr::ParamType::Int:
    case expr::ParamType::Int64:
    case expr::ParamType::Float:
    case expr::ParamType::Double:
        return true;
    default:
        return false;
    }
}

bool is_array_type(expr::ParamType type) {
    return type == expr::ParamType::FloatArray || type == expr::ParamType::DoubleArray;
}

std::string make_scaled_expression(std::string alias, f64 scale, f64 offset) {
    if (std::abs(scale - 1.0) <= 1e-9 && std::abs(offset) <= 1e-9) {
        return alias;
    }

    std::ostringstream expression;
    expression << "(" << alias;
    if (std::abs(scale - 1.0) > 1e-9) {
        expression << " * " << scale;
    }
    if (std::abs(offset) > 1e-9) {
        expression << (offset >= 0.0 ? " + " : " - ") << std::abs(offset);
    }
    expression << ")";
    return expression.str();
}

std::string channel_key(const expr::ParameterAddress& address) {
    return address.scope.empty() ? address.parameter : address.scope + ":" + address.parameter;
}

AnimationChannel* find_channel(AnimationObject& object, const expr::ParameterAddress& address) {
    const auto it = object.channels.find(channel_key(address));
    return it == object.channels.end() ? nullptr : &it->second;
}

const AnimationChannel* find_channel(const AnimationObject& object,
                                     const expr::ParameterAddress& address) {
    const auto it = object.channels.find(channel_key(address));
    return it == object.channels.end() ? nullptr : &it->second;
}

std::string animation_scope(size_t index) {
    return std::string(kAnimationScopePrefix) + std::to_string(index);
}

MotionGraphicsTemplateParameter make_parameter(std::string name,
                                               std::string display_name,
                                               expr::ParamType type,
                                               expr::ParamValue default_value,
                                               std::optional<f64> min_value = std::nullopt,
                                               std::optional<f64> max_value = std::nullopt,
                                               std::vector<std::string> choice_values = {},
                                               std::vector<std::string> choice_display_names = {}) {
    MotionGraphicsTemplateParameter parameter;
    parameter.name = std::move(name);
    parameter.display_name = std::move(display_name);
    parameter.value_type = type;
    parameter.default_value = std::move(default_value);
    parameter.min_value = min_value;
    parameter.max_value = max_value;
    parameter.choice_values = std::move(choice_values);
    parameter.choice_display_names =
        choice_display_names_with_fallbacks(parameter.choice_values, std::move(choice_display_names));
    return parameter;
}

const MotionGraphicsTemplateParameter* find_parameter(const MotionGraphicsTemplateDescriptor& descriptor,
                                                      std::string_view name) {
    const auto target = expr::sanitize_alias(name);
    for (const auto& parameter : descriptor.parameters) {
        if (expr::sanitize_alias(parameter.name) == target) {
            return &parameter;
        }
    }
    return nullptr;
}

const MotionGraphicsTemplateParameter* first_parameter_of_type(
    const MotionGraphicsTemplateDescriptor& descriptor,
    expr::ParamType value_type) {
    const auto it = std::find_if(
        descriptor.parameters.begin(),
        descriptor.parameters.end(),
        [&](const MotionGraphicsTemplateParameter& parameter) {
            return parameter.value_type == value_type;
        });
    return it == descriptor.parameters.end() ? nullptr : &(*it);
}

const MotionGraphicsTemplateParameter* find_text_parameter(const MotionGraphicsTemplateDescriptor& descriptor,
                                                           std::string_view role) {
    if (const auto* parameter = find_parameter(descriptor, role); parameter != nullptr &&
        parameter->value_type == expr::ParamType::String) {
        return parameter;
    }

    const std::string role_key = expr::sanitize_alias(role);
    const std::string role_text = role_key + "_text";
    if (const auto* parameter = find_parameter(descriptor, role_text); parameter != nullptr &&
        parameter->value_type == expr::ParamType::String) {
        return parameter;
    }

    if (contains_token(role, "title")) {
        if (const auto* parameter = find_parameter(descriptor, "title_text"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "title"); parameter != nullptr) return parameter;
    }
    if (contains_token(role, "subtitle")) {
        if (const auto* parameter = find_parameter(descriptor, "subtitle_text"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "subtitle"); parameter != nullptr) return parameter;
    }
    if (contains_token(role, "name")) {
        if (const auto* parameter = find_parameter(descriptor, "name_text"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "name"); parameter != nullptr) return parameter;
    }

    return first_parameter_of_type(descriptor, expr::ParamType::String);
}

const MotionGraphicsTemplateParameter* find_color_parameter(const MotionGraphicsTemplateDescriptor& descriptor,
                                                            std::string_view role) {
    if (contains_token(role, "background") || contains_token(role, "bg")) {
        if (const auto* parameter = find_parameter(descriptor, "bg_color"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "background_color"); parameter != nullptr) return parameter;
    }
    if (contains_token(role, "accent") || contains_token(role, "bar") || contains_token(role, "line") ||
        contains_token(role, "fill") || contains_token(role, "block")) {
        if (const auto* parameter = find_parameter(descriptor, "accent_color"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "bar_color"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "line_color"); parameter != nullptr) return parameter;
    }
    if (contains_token(role, "title") || contains_token(role, "subtitle") ||
        contains_token(role, "name") || contains_token(role, "text") ||
        contains_token(role, "label")) {
        if (const auto* parameter = find_parameter(descriptor, "text_color"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "title_color"); parameter != nullptr) return parameter;
        if (const auto* parameter = find_parameter(descriptor, "sub_color"); parameter != nullptr) return parameter;
    }
    return first_parameter_of_type(descriptor, expr::ParamType::DoubleArray);
}

void add_color_channels(MotionGraphicsObjectDescriptor& object,
                        std::string_view parameter_name,
                        std::array<f64, 4> fallback = {0.0, 0.0, 0.0, 1.0},
                        f64 rgb_scale = 1.0,
                        f64 alpha_scale = 1.0) {
    object.channels.push_back({"color_r",
                               expr::ParamType::Double,
                               MotionGraphicsValueSource::template_color_component(
                                   std::string(parameter_name), 0, fallback[0], rgb_scale)});
    object.channels.push_back({"color_g",
                               expr::ParamType::Double,
                               MotionGraphicsValueSource::template_color_component(
                                   std::string(parameter_name), 1, fallback[1], rgb_scale)});
    object.channels.push_back({"color_b",
                               expr::ParamType::Double,
                               MotionGraphicsValueSource::template_color_component(
                                   std::string(parameter_name), 2, fallback[2], rgb_scale)});
    object.channels.push_back({"color_a",
                               expr::ParamType::Double,
                               MotionGraphicsValueSource::template_color_component(
                                   std::string(parameter_name), 3, fallback[3], alpha_scale)});
}

MotionGraphicsValueSource duration_source(const MotionGraphicsTemplateDescriptor& descriptor,
                                          f64 fallback_duration,
                                          f64 scale = 1.0) {
    if (const auto* parameter = find_parameter(descriptor, "anim_duration"); parameter != nullptr) {
        return MotionGraphicsValueSource::template_parameter(parameter->name, fallback_duration, scale);
    }
    return MotionGraphicsValueSource::literal(fallback_duration * scale);
}

enum class GenericElementKind : u8 {
    Shape = 0,
    Text,
    Image,
    Generic,
};

GenericElementKind classify_generic_element(std::string_view role) {
    if (contains_token(role, "title") || contains_token(role, "subtitle") ||
        contains_token(role, "name") || contains_token(role, "text") ||
        contains_token(role, "label") || contains_token(role, "handle")) {
        return GenericElementKind::Text;
    }
    if (contains_token(role, "logo") || contains_token(role, "image") || contains_token(role, "icon")) {
        return GenericElementKind::Image;
    }
    if (contains_token(role, "bg") || contains_token(role, "background") || contains_token(role, "bar") ||
        contains_token(role, "line") || contains_token(role, "mask") || contains_token(role, "bubble") ||
        contains_token(role, "block") || contains_token(role, "track") || contains_token(role, "fill")) {
        return GenericElementKind::Shape;
    }
    return GenericElementKind::Generic;
}

std::string generic_type_id(GenericElementKind kind) {
    switch (kind) {
    case GenericElementKind::Shape:
        return "hola.animation.motion_graphics.shape";
    case GenericElementKind::Text:
        return "hola.animation.motion_graphics.text";
    case GenericElementKind::Image:
        return "hola.animation.motion_graphics.image";
    case GenericElementKind::Generic:
        return "hola.animation.motion_graphics.object";
    }
    return "hola.animation.motion_graphics.object";
}

std::vector<std::pair<std::string, std::string>> parse_template_graph(std::string_view serialized_graph) {
    std::string working = trim_copy(serialized_graph);
    if (!working.empty() && working.front() == '{' && working.back() == '}') {
        working = trim_copy(std::string_view(working).substr(1, working.size() - 2));
    }

    std::vector<std::pair<std::string, std::string>> entries;
    std::string token;
    for (size_t index = 0; index <= working.size(); ++index) {
        const bool at_end = index == working.size();
        const char ch = at_end ? ',' : working[index];
        if (ch != ',') {
            token.push_back(ch);
            continue;
        }

        const std::string trimmed = trim_copy(token);
        token.clear();
        if (trimmed.empty()) {
            continue;
        }

        const size_t separator = trimmed.find(':');
        if (separator == std::string::npos) {
            entries.emplace_back(trimmed, std::string("static"));
            continue;
        }

        entries.emplace_back(trim_copy(std::string_view(trimmed).substr(0, separator)),
                             trim_copy(std::string_view(trimmed).substr(separator + 1)));
    }

    if (entries.empty()) {
        entries.emplace_back("content", "static");
    }
    return entries;
}

MotionGraphicsObjectDescriptor make_generic_element_descriptor(
    const MotionGraphicsTemplateDescriptor& descriptor,
    std::string role,
    std::string animation_style) {
    MotionGraphicsObjectDescriptor object;
    object.role = std::move(role);
    object.object_name = title_case(object.role);

    const auto kind = classify_generic_element(object.role);
    object.type_id = generic_type_id(kind);

    if (const auto* text_parameter = find_text_parameter(descriptor, object.role);
        text_parameter != nullptr &&
        (kind == GenericElementKind::Text || kind == GenericElementKind::Generic)) {
        object.channels.push_back({"text",
                                   expr::ParamType::String,
                                   MotionGraphicsValueSource::template_parameter(text_parameter->name,
                                                                                 text_parameter->default_value)});
    }

    if (const auto* color_parameter = find_color_parameter(descriptor, object.role);
        color_parameter != nullptr &&
        kind != GenericElementKind::Image) {
        const auto fallback = rgba_from_value(color_parameter->default_value)
            .value_or(std::array<f64, 4>{0.0, 0.0, 0.0, 1.0});
        add_color_channels(object, color_parameter->name, fallback);
    }

    MotionGraphicsAnimationDescriptor animation;
    animation.style = animation_style.empty() ? std::string("static") : std::move(animation_style);
    animation.delay = MotionGraphicsValueSource::literal(f64(0.0));
    animation.duration = duration_source(descriptor,
                                         descriptor.duration > 0.0 ? descriptor.duration : 1.0);
    object.animations.push_back(std::move(animation));
    return object;
}

std::string lower_third_style_name(::hola::LowerThirdStyle style) {
    switch (style) {
    case ::hola::LowerThirdStyle::SlideBar:
        return "slide_bar";
    case ::hola::LowerThirdStyle::FadeBox:
        return "fade_box";
    case ::hola::LowerThirdStyle::MinimalLine:
        return "minimal_line";
    case ::hola::LowerThirdStyle::BoldBlock:
        return "bold_block";
    }
    return "slide_bar";
}

std::string title_card_background_name(::hola::BackgroundStyle style) {
    switch (style) {
    case ::hola::BackgroundStyle::Solid:
        return "solid";
    case ::hola::BackgroundStyle::Gradient:
        return "gradient";
    case ::hola::BackgroundStyle::Blur:
        return "blur";
    }
    return "solid";
}

std::vector<std::string> lower_third_style_choices() {
    return {"slide_bar", "fade_box", "minimal_line", "bold_block"};
}

std::vector<std::string> title_card_background_choices() {
    return {"solid", "gradient", "blur"};
}

} // namespace

MotionGraphicsValueSource MotionGraphicsValueSource::literal(expr::ParamValue value) {
    MotionGraphicsValueSource source;
    source.kind = MotionGraphicsValueSourceKind::Literal;
    source.literal_value = std::move(value);
    return source;
}

MotionGraphicsValueSource MotionGraphicsValueSource::template_parameter(std::string parameter_name,
                                                                        expr::ParamValue fallback_value,
                                                                        f64 scale,
                                                                        f64 offset) {
    MotionGraphicsValueSource source;
    source.kind = MotionGraphicsValueSourceKind::TemplateParameter;
    source.literal_value = std::move(fallback_value);
    source.parameter_name = std::move(parameter_name);
    source.scale = scale;
    source.offset = offset;
    return source;
}

MotionGraphicsValueSource MotionGraphicsValueSource::template_color_component(
    std::string parameter_name,
    i32 color_component,
    expr::ParamValue fallback_value,
    f64 scale,
    f64 offset) {
    MotionGraphicsValueSource source;
    source.kind = MotionGraphicsValueSourceKind::TemplateColorComponent;
    source.literal_value = std::move(fallback_value);
    source.parameter_name = std::move(parameter_name);
    source.color_component = color_component;
    source.scale = scale;
    source.offset = offset;
    return source;
}

void register_animation_motion_graphics_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_motion_graphics_named_type<MotionGraphicsTemplateParameter>(
            "hola.animation.MotionGraphicsTemplateParameter");
        register_motion_graphics_named_type<MotionGraphicsValueSourceKind>(
            "hola.animation.MotionGraphicsValueSourceKind");
        register_motion_graphics_named_type<MotionGraphicsValueSource>(
            "hola.animation.MotionGraphicsValueSource");
        register_motion_graphics_named_type<MotionGraphicsChannelDescriptor>(
            "hola.animation.MotionGraphicsChannelDescriptor");
        register_motion_graphics_named_type<MotionGraphicsAnimationDescriptor>(
            "hola.animation.MotionGraphicsAnimationDescriptor");
        register_motion_graphics_named_type<MotionGraphicsObjectDescriptor>(
            "hola.animation.MotionGraphicsObjectDescriptor");
        register_motion_graphics_named_type<MotionGraphicsTemplateDescriptor>(
            "hola.animation.MotionGraphicsTemplateDescriptor");
        register_motion_graphics_named_type<MotionGraphicsInstanceEntry::ChannelEntry>(
            "hola.animation.MotionGraphicsInstanceEntry.ChannelEntry");
        register_motion_graphics_named_type<MotionGraphicsInstanceEntry>(
            "hola.animation.MotionGraphicsInstanceEntry");
        register_motion_graphics_named_type<MotionGraphicsInstanceParameterEntry>(
            "hola.animation.MotionGraphicsInstanceParameterEntry");
        register_motion_graphics_named_type<MotionGraphicsInstanceManifest>(
            "hola.animation.MotionGraphicsInstanceManifest");
        register_motion_graphics_named_type<MotionGraphicsInstantiationOptions>(
            "hola.animation.MotionGraphicsInstantiationOptions");
    });
}

MotionGraphicsTemplateDescriptor describe_motion_template(const ::hola::MotionTemplate& motion_template) {
    MotionGraphicsTemplateDescriptor descriptor;
    descriptor.template_name = motion_template.name.empty() ? std::string("MotionTemplate")
                                                            : motion_template.name;
    descriptor.category = ::hola::template_category_name(motion_template.category);
    descriptor.duration = motion_template.duration;

    for (const auto& parameter : motion_template.params) {
        auto template_parameter = make_parameter(parameter.name,
                                                 title_case(parameter.name),
                                                 map_template_param_type(parameter.type),
                                                 parse_template_default_value(parameter),
                                                 std::nullopt,
                                                 std::nullopt,
                                                 parameter.choice_values,
                                                 parameter.choice_display_names);
        if (parameter.type == ::hola::ParamType::Number) {
            template_parameter.min_value = parameter.min_value;
            template_parameter.max_value = parameter.max_value;
        }

        const std::string current_value = motion_template.get_param(parameter.name);
        if (!current_value.empty()) {
            switch (parameter.type) {
            case ::hola::ParamType::Text:
            case ::hola::ParamType::Font:
            case ::hola::ParamType::Image:
                template_parameter.default_value = current_value;
                break;
            case ::hola::ParamType::Number: {
                const auto numeric = parse_number(current_value);
                if (numeric.has_value()) {
                    template_parameter.default_value = *numeric;
                }
                break;
            }
            case ::hola::ParamType::Color: {
                const auto color = parse_color_value(current_value);
                if (color.ok()) {
                    template_parameter.default_value = color.value();
                }
                break;
            }
            }
        }

        descriptor.parameters.push_back(std::move(template_parameter));
    }

    for (const auto& [role, style] : parse_template_graph(motion_template.node_graph_serialized)) {
        descriptor.elements.push_back(make_generic_element_descriptor(descriptor, role, style));
    }

    return descriptor;
}

MotionGraphicsTemplateDescriptor describe_lower_third(const ::hola::LowerThirdGenerator& generator) {
    MotionGraphicsTemplateDescriptor descriptor;
    descriptor.template_name = "LowerThird";
    descriptor.category = "LowerThird";
    descriptor.duration = generator.anim_duration;
    descriptor.parameters.push_back(make_parameter("name_text", "Name", expr::ParamType::String, generator.name_text));
    descriptor.parameters.push_back(make_parameter("title_text", "Title", expr::ParamType::String, generator.title_text));
    descriptor.parameters.push_back(make_parameter("bar_color",
                                                   "Accent Color",
                                                   expr::ParamType::DoubleArray,
                                                   rgba_from_f32(generator.bar_color)));
    descriptor.parameters.push_back(make_parameter("text_color",
                                                   "Text Color",
                                                   expr::ParamType::DoubleArray,
                                                   rgba_from_f32(generator.text_color)));
    descriptor.parameters.push_back(make_parameter("bg_color",
                                                   "Background Color",
                                                   expr::ParamType::DoubleArray,
                                                   rgba_from_f32(generator.bg_color)));
    descriptor.parameters.push_back(make_parameter("anim_duration",
                                                   "Animation Duration",
                                                   expr::ParamType::Double,
                                                   generator.anim_duration,
                                                   0.0));
    descriptor.parameters.push_back(make_parameter("style",
                                                   "Style",
                                                   expr::ParamType::String,
                                                   lower_third_style_name(generator.style),
                                                   std::nullopt,
                                                   std::nullopt,
                                                   lower_third_style_choices()));

    MotionGraphicsObjectDescriptor background;
    background.role = "background";
    background.object_name = "Lower Third Background";
    background.type_id = "hola.animation.motion_graphics.shape";
    background.channels.push_back({"shape", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("rectangle"))});
    background.channels.push_back({"width", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(400.0))});
    background.channels.push_back({"height",
                                   expr::ParamType::Double,
                                   MotionGraphicsValueSource::literal(
                                       generator.style == ::hola::LowerThirdStyle::BoldBlock ? f64(100.0) : f64(80.0))});
    background.channels.push_back({"position_x", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(200.0))});
    background.channels.push_back({"position_y", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(620.0))});
    add_color_channels(background,
                       "bg_color",
                       {static_cast<f64>(generator.bg_color[0]),
                        static_cast<f64>(generator.bg_color[1]),
                        static_cast<f64>(generator.bg_color[2]),
                        static_cast<f64>(generator.bg_color[3])},
                       1.0,
                       generator.style == ::hola::LowerThirdStyle::MinimalLine
                           ? 0.0
                           : (generator.style == ::hola::LowerThirdStyle::BoldBlock ? 0.9 : 1.0));
    MotionGraphicsAnimationDescriptor background_animation;
    background_animation.style = generator.style == ::hola::LowerThirdStyle::FadeBox ? "fade_in" : "slide_in_left";
    background_animation.delay = MotionGraphicsValueSource::literal(f64(0.0));
    background_animation.duration = duration_source(descriptor, generator.anim_duration);
    background.animations.push_back(std::move(background_animation));
    descriptor.elements.push_back(std::move(background));

    MotionGraphicsObjectDescriptor accent;
    accent.role = "accent";
    accent.object_name = "Lower Third Accent";
    accent.type_id = "hola.animation.motion_graphics.shape";
    accent.channels.push_back({"shape", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("rectangle"))});
    accent.channels.push_back({"width",
                               expr::ParamType::Double,
                               MotionGraphicsValueSource::literal(
                                   generator.style == ::hola::LowerThirdStyle::BoldBlock ? f64(10.0) :
                                   generator.style == ::hola::LowerThirdStyle::MinimalLine ? f64(400.0) :
                                                                                              f64(6.0))});
    accent.channels.push_back({"height",
                               expr::ParamType::Double,
                               MotionGraphicsValueSource::literal(
                                   generator.style == ::hola::LowerThirdStyle::MinimalLine ? f64(2.0) : f64(80.0))});
    accent.channels.push_back({"position_x", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(0.0))});
    accent.channels.push_back({"position_y",
                               expr::ParamType::Double,
                               MotionGraphicsValueSource::literal(
                                   generator.style == ::hola::LowerThirdStyle::MinimalLine ? f64(655.0) : f64(620.0))});
    add_color_channels(accent,
                       "bar_color",
                       {static_cast<f64>(generator.bar_color[0]),
                        static_cast<f64>(generator.bar_color[1]),
                        static_cast<f64>(generator.bar_color[2]),
                        static_cast<f64>(generator.bar_color[3])});
    MotionGraphicsAnimationDescriptor accent_animation;
    accent_animation.style = generator.style == ::hola::LowerThirdStyle::FadeBox
        ? "fade_in"
        : (generator.style == ::hola::LowerThirdStyle::MinimalLine ? "draw_in_left" : "slide_in_left");
    accent_animation.delay = MotionGraphicsValueSource::literal(f64(0.0));
    accent_animation.duration = duration_source(descriptor, generator.anim_duration * 0.8, 0.8);
    accent.animations.push_back(std::move(accent_animation));
    descriptor.elements.push_back(std::move(accent));

    MotionGraphicsObjectDescriptor name;
    name.role = "name";
    name.object_name = "Lower Third Name";
    name.type_id = "hola.animation.motion_graphics.text";
    name.channels.push_back({"text",
                             expr::ParamType::String,
                             MotionGraphicsValueSource::template_parameter("name_text", generator.name_text)});
    name.channels.push_back({"font_size",
                             expr::ParamType::Double,
                             MotionGraphicsValueSource::literal(
                                 generator.style == ::hola::LowerThirdStyle::BoldBlock ? f64(34.0) : f64(28.0))});
    name.channels.push_back({"font_weight", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("bold"))});
    name.channels.push_back({"position_x", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(20.0))});
    name.channels.push_back({"position_y", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(630.0))});
    add_color_channels(name,
                       "text_color",
                       {static_cast<f64>(generator.text_color[0]),
                        static_cast<f64>(generator.text_color[1]),
                        static_cast<f64>(generator.text_color[2]),
                        static_cast<f64>(generator.text_color[3])});
    MotionGraphicsAnimationDescriptor name_animation;
    name_animation.style = generator.style == ::hola::LowerThirdStyle::FadeBox ? "fade_in" : "fade_slide_in";
    name_animation.delay = MotionGraphicsValueSource::template_parameter("anim_duration",
                                                                         f64(generator.anim_duration * 0.3),
                                                                         0.3);
    name_animation.duration = MotionGraphicsValueSource::template_parameter("anim_duration",
                                                                            f64(generator.anim_duration * 0.5),
                                                                            0.5);
    name.animations.push_back(std::move(name_animation));
    descriptor.elements.push_back(std::move(name));

    MotionGraphicsObjectDescriptor title;
    title.role = "title";
    title.object_name = "Lower Third Title";
    title.type_id = "hola.animation.motion_graphics.text";
    title.channels.push_back({"text",
                              expr::ParamType::String,
                              MotionGraphicsValueSource::template_parameter("title_text", generator.title_text)});
    title.channels.push_back({"font_size", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(18.0))});
    title.channels.push_back({"font_weight", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("normal"))});
    title.channels.push_back({"position_x", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(20.0))});
    title.channels.push_back({"position_y", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(662.0))});
    add_color_channels(title,
                       "text_color",
                       {static_cast<f64>(generator.text_color[0] * 0.8f),
                        static_cast<f64>(generator.text_color[1] * 0.8f),
                        static_cast<f64>(generator.text_color[2] * 0.8f),
                        static_cast<f64>(generator.text_color[3])},
                       0.8,
                       1.0);
    MotionGraphicsAnimationDescriptor title_animation;
    title_animation.style = generator.style == ::hola::LowerThirdStyle::FadeBox ? "fade_in" : "fade_slide_in";
    title_animation.delay = MotionGraphicsValueSource::template_parameter("anim_duration",
                                                                          f64(generator.anim_duration * 0.5),
                                                                          0.5);
    title_animation.duration = MotionGraphicsValueSource::template_parameter("anim_duration",
                                                                             f64(generator.anim_duration * 0.5),
                                                                             0.5);
    title.animations.push_back(std::move(title_animation));
    descriptor.elements.push_back(std::move(title));

    return descriptor;
}

MotionGraphicsTemplateDescriptor describe_title_card(const ::hola::TitleCardGenerator& generator) {
    MotionGraphicsTemplateDescriptor descriptor;
    descriptor.template_name = "TitleCard";
    descriptor.category = "TitleCard";
    descriptor.duration = generator.anim_duration;
    descriptor.parameters.push_back(make_parameter("title", "Title", expr::ParamType::String, generator.title));
    descriptor.parameters.push_back(make_parameter("subtitle", "Subtitle", expr::ParamType::String, generator.subtitle));
    descriptor.parameters.push_back(make_parameter("bg_color",
                                                   "Background Color",
                                                   expr::ParamType::DoubleArray,
                                                   rgba_from_f32(generator.bg_color)));
    descriptor.parameters.push_back(make_parameter("title_color",
                                                   "Title Color",
                                                   expr::ParamType::DoubleArray,
                                                   rgba_from_f32(generator.title_color)));
    descriptor.parameters.push_back(make_parameter("sub_color",
                                                   "Subtitle Color",
                                                   expr::ParamType::DoubleArray,
                                                   rgba_from_f32(generator.sub_color)));
    descriptor.parameters.push_back(make_parameter("anim_duration",
                                                   "Animation Duration",
                                                   expr::ParamType::Double,
                                                   generator.anim_duration,
                                                   0.0));
    descriptor.parameters.push_back(make_parameter("background_style",
                                                   "Background Style",
                                                   expr::ParamType::String,
                                                   title_card_background_name(generator.background_style),
                                                   std::nullopt,
                                                   std::nullopt,
                                                   title_card_background_choices()));

    MotionGraphicsObjectDescriptor background;
    background.role = "background";
    background.object_name = "Title Card Background";
    background.type_id = "hola.animation.motion_graphics.shape";
    background.channels.push_back({"shape", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("fullscreen_rect"))});
    add_color_channels(background,
                       "bg_color",
                       {static_cast<f64>(generator.bg_color[0]),
                        static_cast<f64>(generator.bg_color[1]),
                        static_cast<f64>(generator.bg_color[2]),
                        static_cast<f64>(generator.bg_color[3])});
    MotionGraphicsAnimationDescriptor background_animation;
    background_animation.style = "fade_in";
    background_animation.delay = MotionGraphicsValueSource::literal(f64(0.0));
    background_animation.duration = MotionGraphicsValueSource::template_parameter("anim_duration",
                                                                                  f64(generator.anim_duration * 0.4),
                                                                                  0.4);
    background.animations.push_back(std::move(background_animation));
    descriptor.elements.push_back(std::move(background));

    MotionGraphicsObjectDescriptor title;
    title.role = "title";
    title.object_name = "Title Card Title";
    title.type_id = "hola.animation.motion_graphics.text";
    title.channels.push_back({"text",
                              expr::ParamType::String,
                              MotionGraphicsValueSource::template_parameter("title", generator.title)});
    title.channels.push_back({"font_size", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(72.0))});
    title.channels.push_back({"font_weight", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("bold"))});
    title.channels.push_back({"text_align", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("center"))});
    title.channels.push_back({"position_x", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("center"))});
    title.channels.push_back({"position_y", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("center"))});
    add_color_channels(title,
                       "title_color",
                       {static_cast<f64>(generator.title_color[0]),
                        static_cast<f64>(generator.title_color[1]),
                        static_cast<f64>(generator.title_color[2]),
                        static_cast<f64>(generator.title_color[3])});
    MotionGraphicsAnimationDescriptor title_animation;
    title_animation.style = generator.background_style == ::hola::BackgroundStyle::Solid ? "scale_fade_in" : "fade_in";
    title_animation.delay = MotionGraphicsValueSource::literal(f64(0.0));
    title_animation.duration = MotionGraphicsValueSource::template_parameter(
        "anim_duration",
        f64(generator.anim_duration * (generator.background_style == ::hola::BackgroundStyle::Solid ? 0.6 : 0.5)),
        generator.background_style == ::hola::BackgroundStyle::Solid ? 0.6 : 0.5);
    title.animations.push_back(std::move(title_animation));
    descriptor.elements.push_back(std::move(title));

    MotionGraphicsObjectDescriptor subtitle;
    subtitle.role = "subtitle";
    subtitle.object_name = "Title Card Subtitle";
    subtitle.type_id = "hola.animation.motion_graphics.text";
    subtitle.channels.push_back({"text",
                                 expr::ParamType::String,
                                 MotionGraphicsValueSource::template_parameter("subtitle", generator.subtitle)});
    subtitle.channels.push_back({"font_size", expr::ParamType::Double, MotionGraphicsValueSource::literal(f64(36.0))});
    subtitle.channels.push_back({"font_weight", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("normal"))});
    subtitle.channels.push_back({"text_align", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("center"))});
    subtitle.channels.push_back({"position_x", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("center"))});
    subtitle.channels.push_back({"position_y", expr::ParamType::String, MotionGraphicsValueSource::literal(std::string("center_below"))});
    add_color_channels(subtitle,
                       "sub_color",
                       {static_cast<f64>(generator.sub_color[0]),
                        static_cast<f64>(generator.sub_color[1]),
                        static_cast<f64>(generator.sub_color[2]),
                        static_cast<f64>(generator.sub_color[3])});
    MotionGraphicsAnimationDescriptor subtitle_animation;
    subtitle_animation.style = generator.background_style == ::hola::BackgroundStyle::Blur ? "fade_in_up" : "fade_in";
    subtitle_animation.delay = MotionGraphicsValueSource::template_parameter(
        "anim_duration",
        f64(generator.anim_duration *
            (generator.background_style == ::hola::BackgroundStyle::Solid ? 0.4 :
             generator.background_style == ::hola::BackgroundStyle::Gradient ? 0.3 : 0.5)),
        generator.background_style == ::hola::BackgroundStyle::Solid ? 0.4 :
        generator.background_style == ::hola::BackgroundStyle::Gradient ? 0.3 : 0.5);
    subtitle_animation.duration = MotionGraphicsValueSource::template_parameter(
        "anim_duration",
        f64(generator.anim_duration *
            (generator.background_style == ::hola::BackgroundStyle::Solid ? 0.4 :
             generator.background_style == ::hola::BackgroundStyle::Gradient ? 0.5 : 0.4)),
        generator.background_style == ::hola::BackgroundStyle::Solid ? 0.4 :
        generator.background_style == ::hola::BackgroundStyle::Gradient ? 0.5 : 0.4);
    subtitle.animations.push_back(std::move(subtitle_animation));
    descriptor.elements.push_back(std::move(subtitle));

    return descriptor;
}

namespace {

Result<void> validate_descriptor(const MotionGraphicsTemplateDescriptor& descriptor);
bool is_motion_graphics_root(const AnimationObject& object);
Result<void> sync_template_parameter_helpers(ObjectModel& model,
                                             const StableId& root_object_id,
                                             std::string_view parameter_name);
Result<void> sync_static_template_parameter_consumers(AnimationDocument& document,
                                                      const StableId& root_object_id,
                                                      std::string_view parameter_name);
Result<AnimationObject*> ensure_root_object(AnimationDocument& document,
                                            const MotionGraphicsTemplateDescriptor& descriptor,
                                            StableId root_object_id,
                                            bool allow_existing);
Result<void> apply_object_descriptor(AnimationDocument& document,
                                     const MotionGraphicsTemplateDescriptor& descriptor,
                                     const StableId& object_id,
                                     const StableId& root_object_id,
                                     const MotionGraphicsObjectDescriptor& object_descriptor);
MotionGraphicsInstanceManifest build_manifest(const AnimationDocument& document,
                                              const StableId& root_object_id);
expr::ParameterAddress make_binding_metadata_address(const StableId& object_id,
                                                     std::string_view target_scope,
                                                     std::string_view target_parameter,
                                                     std::string_view field);
std::optional<std::string> read_binding_metadata(const AnimationObject& object,
                                                 const expr::ParameterAddress& target,
                                                 std::string_view field);
Result<void> sync_static_binding_metadata(ObjectModel& model,
                                          const StableId& object_id,
                                          const expr::ParameterAddress& target,
                                          const MotionGraphicsValueSource& source,
                                          std::unordered_set<expr::ParameterAddress,
                                                             expr::ParameterAddressHash>& desired);

} // namespace

Result<MotionGraphicsInstanceManifest> instantiate_motion_template(
    AnimationDocument& document,
    const MotionGraphicsTemplateDescriptor& descriptor,
    MotionGraphicsInstantiationOptions options) {
    HOLA_TRY(validate_descriptor(descriptor));

    auto root = ensure_root_object(document, descriptor, options.root_object_id, false);
    if (!root.ok()) {
        return root.error();
    }

    for (const auto& object_descriptor : descriptor.elements) {
        auto created = document.create_object(object_descriptor.object_name, object_descriptor.type_id);
        if (!created.ok()) {
            return created.error();
        }

        HOLA_TRY(apply_object_descriptor(document,
                                         descriptor,
                                         created.value()->object_id,
                                         root.value()->object_id,
                                         object_descriptor));
    }

    return build_manifest(document, root.value()->object_id);
}

Result<MotionGraphicsInstanceManifest> instantiate_lower_third(
    AnimationDocument& document,
    const ::hola::LowerThirdGenerator& generator,
    MotionGraphicsInstantiationOptions options) {
    return instantiate_motion_template(document, describe_lower_third(generator), std::move(options));
}

Result<MotionGraphicsInstanceManifest> instantiate_title_card(
    AnimationDocument& document,
    const ::hola::TitleCardGenerator& generator,
    MotionGraphicsInstantiationOptions options) {
    return instantiate_motion_template(document, describe_title_card(generator), std::move(options));
}

Result<MotionGraphicsInstanceManifest> inspect_motion_template_instance(
    const AnimationDocument& document,
    const StableId& root_object_id) {
    const auto* root = document.object_model().find_object(root_object_id);
    if (root == nullptr) {
        return Status::not_found("motion graphics root object not found", std::string(kDomain));
    }
    if (!is_motion_graphics_root(*root)) {
        return Status::failed_precondition("root object is not a motion graphics instance",
                                           std::string(kDomain));
    }
    return build_manifest(document, root_object_id);
}

Result<MotionGraphicsInstanceManifest> synchronize_motion_template_instance(
    AnimationDocument& document,
    const MotionGraphicsTemplateDescriptor& descriptor,
    const StableId& root_object_id) {
    HOLA_TRY(validate_descriptor(descriptor));

    auto root = ensure_root_object(document, descriptor, root_object_id, true);
    if (!root.ok()) {
        return root.error();
    }

    const auto inspected = inspect_motion_template_instance(document, root.value()->object_id);
    if (!inspected.ok()) {
        return inspected.error();
    }

    std::unordered_map<std::string, std::vector<StableId>> existing_by_role;
    for (const auto& entry : inspected.value().objects) {
        existing_by_role[expr::sanitize_alias(entry.role)].push_back(entry.object_id);
    }

    std::unordered_set<StableId, StableIdHash> retained;
    for (const auto& object_descriptor : descriptor.elements) {
        const auto role_key = expr::sanitize_alias(object_descriptor.role);

        StableId object_id;
        auto role_it = existing_by_role.find(role_key);
        if (role_it != existing_by_role.end() && !role_it->second.empty()) {
            object_id = role_it->second.front();
            role_it->second.erase(role_it->second.begin());

            const auto* object = document.object_model().find_object(object_id);
            if (object == nullptr) {
                return Status::not_found("motion graphics object disappeared during synchronize",
                                         std::string(kDomain));
            }

            if (object->name != object_descriptor.object_name ||
                object->type_id != object_descriptor.type_id) {
                HOLA_TRY(document.object_model().remove_object(object_id));
                object_id = {};
            }
        }

        if (object_id.is_nil()) {
            auto created = document.create_object(object_descriptor.object_name, object_descriptor.type_id);
            if (!created.ok()) {
                return created.error();
            }
            object_id = created.value()->object_id;
        }

        HOLA_TRY(apply_object_descriptor(document,
                                         descriptor,
                                         object_id,
                                         root.value()->object_id,
                                         object_descriptor));
        retained.insert(object_id);
    }

    for (auto& [_, leftovers] : existing_by_role) {
        for (const auto& object_id : leftovers) {
            if (retained.find(object_id) == retained.end()) {
                HOLA_TRY(document.object_model().remove_object(object_id));
            }
        }
    }

    return build_manifest(document, root.value()->object_id);
}

Result<void> set_motion_template_parameter(AnimationDocument& document,
                                           const StableId& root_object_id,
                                           std::string_view parameter_name,
                                           expr::ParamValue value) {
    const auto* root = document.object_model().find_object(root_object_id);
    if (root == nullptr) {
        return Status::not_found("motion graphics root object not found", std::string(kDomain));
    }
    if (!is_motion_graphics_root(*root)) {
        return Status::failed_precondition("root object is not a motion graphics instance",
                                           std::string(kDomain));
    }

    auto& model = document.object_model();
    const auto address = make_template_address(root_object_id, parameter_name);
    if (!model.has_channel(address)) {
        return Status::not_found("motion graphics template parameter not found: " +
                                     std::string(parameter_name),
                                 std::string(kDomain));
    }

    auto normalized_value = normalize_template_parameter_value(*root,
                                                               parameter_name,
                                                               std::move(value));
    if (!normalized_value.ok()) {
        return normalized_value.error();
    }

    auto normalized = std::move(normalized_value).value();
    HOLA_TRY(model.set_static_value(address, std::move(normalized)));
    HOLA_TRY(sync_template_parameter_helpers(model, root_object_id, parameter_name));
    HOLA_TRY(sync_static_template_parameter_consumers(document, root_object_id, parameter_name));
    return {};
}

namespace {

std::optional<std::string> read_string_channel(const AnimationObject& object,
                                               std::string_view scope,
                                               std::string_view parameter) {
    const auto key = std::string(scope) + ":" + std::string(parameter);
    const auto it = object.channels.find(key);
    if (it == object.channels.end()) {
        return std::nullopt;
    }
    if (const auto* value = std::get_if<std::string>(&it->second.evaluated_value); value != nullptr) {
        return *value;
    }
    if (const auto* value = std::get_if<std::string>(&it->second.base_value); value != nullptr) {
        return *value;
    }
    return std::nullopt;
}

std::optional<f64> read_numeric_channel(const AnimationObject& object,
                                        std::string_view scope,
                                        std::string_view parameter) {
    const auto key = std::string(scope) + ":" + std::string(parameter);
    const auto it = object.channels.find(key);
    if (it == object.channels.end()) {
        return std::nullopt;
    }

    const auto numeric = expr::value_to_f64(it->second.evaluated_value);
    if (numeric.ok()) {
        return numeric.value();
    }

    const auto fallback = expr::value_to_f64(it->second.base_value);
    if (fallback.ok()) {
        return fallback.value();
    }
    return std::nullopt;
}

std::optional<expr::ParamValue> read_channel_value(const AnimationObject& object,
                                                   std::string_view scope,
                                                   std::string_view parameter) {
    const auto key = std::string(scope) + ":" + std::string(parameter);
    const auto it = object.channels.find(key);
    if (it == object.channels.end()) {
        return std::nullopt;
    }
    return it->second.evaluated_value;
}

expr::ParameterAddress make_binding_metadata_address(const StableId& object_id,
                                                     std::string_view target_scope,
                                                     std::string_view target_parameter,
                                                     std::string_view field) {
    return make_internal_address(object_id,
                                 std::string(kBindingPrefix) + std::string(target_scope) + "|" +
                                     std::string(target_parameter) + "|" + std::string(field));
}

expr::ParameterAddress make_parameter_schema_address(const StableId& object_id,
                                                     std::string_view parameter_name,
                                                     std::string_view field) {
    return make_internal_address(object_id,
                                 std::string(kParameterSchemaPrefix) +
                                     expr::sanitize_alias(parameter_name) + "|" +
                                     std::string(field));
}

expr::ParameterAddress make_parameter_choice_schema_address(const StableId& object_id,
                                                            std::string_view parameter_name,
                                                            size_t index) {
    return make_parameter_schema_address(object_id,
                                         parameter_name,
                                         std::string(kParameterSchemaFieldChoicePrefix) +
                                             std::to_string(index));
}

expr::ParameterAddress make_parameter_choice_display_name_schema_address(const StableId& object_id,
                                                                         std::string_view parameter_name,
                                                                         size_t index) {
    return make_parameter_schema_address(object_id,
                                         parameter_name,
                                         std::string(kParameterSchemaFieldChoiceDisplayNamePrefix) +
                                             std::to_string(index));
}

std::string parameter_choice_schema_prefix(std::string_view parameter_name) {
    return std::string(kParameterSchemaPrefix) +
           expr::sanitize_alias(parameter_name) + "|" +
           std::string(kParameterSchemaFieldChoicePrefix);
}

std::string parameter_choice_display_name_schema_prefix(std::string_view parameter_name) {
    return std::string(kParameterSchemaPrefix) +
           expr::sanitize_alias(parameter_name) + "|" +
           std::string(kParameterSchemaFieldChoiceDisplayNamePrefix);
}

std::vector<std::pair<size_t, std::string>> collect_indexed_schema_values(
    const AnimationObject& object,
    std::string_view prefix) {
    std::vector<std::pair<size_t, std::string>> indexed_values;
    for (const auto& [_, schema_channel] : object.channels) {
        if (schema_channel.address.scope != kInternalScope ||
            !starts_with(schema_channel.address.parameter, prefix)) {
            continue;
        }

        const auto value_index =
            parse_non_negative_index(std::string_view(schema_channel.address.parameter)
                                         .substr(prefix.size()));
        const auto* value = std::get_if<std::string>(&schema_channel.evaluated_value);
        if (!value_index.has_value() || value == nullptr) {
            continue;
        }
        indexed_values.emplace_back(*value_index, *value);
    }

    std::sort(indexed_values.begin(),
              indexed_values.end(),
              [](const auto& lhs, const auto& rhs) {
                  return lhs.first < rhs.first;
              });
    indexed_values.erase(
        std::unique(indexed_values.begin(),
                    indexed_values.end(),
                    [](const auto& lhs, const auto& rhs) {
                        return lhs.first == rhs.first;
                    }),
        indexed_values.end());
    return indexed_values;
}

std::vector<std::string> read_parameter_choice_values(const AnimationObject& object,
                                                      std::string_view parameter_name) {
    std::vector<std::string> choices;
    for (const auto& [_, choice_value] :
         collect_indexed_schema_values(object, parameter_choice_schema_prefix(parameter_name))) {
        choices.push_back(choice_value);
    }
    return choices;
}

std::vector<std::string> read_parameter_choice_display_names(const AnimationObject& object,
                                                             std::string_view parameter_name) {
    const auto choices = read_parameter_choice_values(object, parameter_name);
    auto display_names = choice_display_names_with_fallbacks(choices);
    for (const auto& [choice_index, choice_display_name] :
         collect_indexed_schema_values(object,
                                       parameter_choice_display_name_schema_prefix(parameter_name))) {
        if (choice_index >= display_names.size()) {
            continue;
        }
        display_names[choice_index] = choice_display_name;
    }
    return display_names;
}

Result<expr::ParamValue> normalize_template_parameter_value(const AnimationObject& root,
                                                            std::string_view parameter_name,
                                                            expr::ParamValue value) {
    const auto address = make_template_address(root.object_id, parameter_name);
    const auto* channel = find_channel(root, address);
    if (channel == nullptr) {
        return Status::not_found("motion graphics template parameter not found: " +
                                     std::string(parameter_name),
                                 std::string(kDomain));
    }

    const auto expected_type = channel->value_type == expr::ParamType::None
                                   ? expr::value_type(channel->base_value)
                                   : channel->value_type;
    const auto min_value =
        read_numeric_channel(root,
                             kInternalScope,
                             make_parameter_schema_address(root.object_id,
                                                           parameter_name,
                                                           kParameterSchemaFieldMinValue)
                                 .parameter);
    const auto max_value =
        read_numeric_channel(root,
                             kInternalScope,
                             make_parameter_schema_address(root.object_id,
                                                           parameter_name,
                                                           kParameterSchemaFieldMaxValue)
                                 .parameter);
    return normalize_parameter_value_against_schema(parameter_name,
                                                    expected_type,
                                                    min_value,
                                                    max_value,
                                                    read_parameter_choice_values(root, parameter_name),
                                                    read_parameter_choice_display_names(root, parameter_name),
                                                    std::move(value));
}

std::optional<std::string> read_binding_metadata(const AnimationObject& object,
                                                 const expr::ParameterAddress& target,
                                                 std::string_view field) {
    return read_string_channel(object,
                               kInternalScope,
                               make_binding_metadata_address(object.object_id,
                                                             target.scope,
                                                             target.parameter,
                                                             field)
                                   .parameter);
}

bool is_motion_graphics_root(const AnimationObject& object) {
    const auto kind = read_string_channel(object, kInternalScope, "kind");
    return kind.has_value() && *kind == kRootKindValue;
}

Result<void> validate_descriptor(const MotionGraphicsTemplateDescriptor& descriptor) {
    if (descriptor.template_name.empty()) {
        return Status::invalid_argument("motion graphics template name is empty",
                                        std::string(kDomain));
    }
    if (descriptor.duration < 0.0) {
        return Status::invalid_argument("motion graphics template duration must be non-negative",
                                        std::string(kDomain));
    }

    std::unordered_set<std::string> parameter_names;
    for (const auto& parameter : descriptor.parameters) {
        if (parameter.name.empty()) {
            return Status::invalid_argument("motion graphics parameter name is empty",
                                            std::string(kDomain));
        }
        if (!parameter_names.insert(expr::sanitize_alias(parameter.name)).second) {
            return Status::invalid_argument("duplicate motion graphics parameter: " + parameter.name,
                                            std::string(kDomain));
        }

        if (parameter.min_value.has_value() && parameter.max_value.has_value() &&
            *parameter.min_value > *parameter.max_value) {
            return Status::invalid_argument(
                "motion graphics parameter minimum exceeds maximum: " + parameter.name,
                std::string(kDomain));
        }

        if (!parameter.choice_values.empty()) {
            if (parameter.value_type != expr::ParamType::String) {
                return Status::invalid_argument(
                    "motion graphics choice parameter must use string values: " + parameter.name,
                    std::string(kDomain));
            }

            std::unordered_set<std::string> choice_values;
            for (const auto& choice_value : parameter.choice_values) {
                if (choice_value.empty()) {
                    return Status::invalid_argument(
                        "motion graphics choice parameter contains empty choice value: " +
                            parameter.name,
                        std::string(kDomain));
                }
                if (!choice_values.insert(choice_value).second) {
                    return Status::invalid_argument(
                        "duplicate motion graphics choice value for parameter: " + parameter.name,
                        std::string(kDomain));
                }
            }

            const auto* default_value = std::get_if<std::string>(&parameter.default_value);
            if (default_value == nullptr) {
                return Status::invalid_argument(
                    "motion graphics choice parameter default must be a string: " +
                        parameter.name,
                    std::string(kDomain));
            }
            const auto effective_choice_display_names =
                choice_display_names_with_fallbacks(parameter.choice_values,
                                                    parameter.choice_display_names);
            if (std::find(parameter.choice_values.begin(),
                          parameter.choice_values.end(),
                          *default_value) == parameter.choice_values.end() &&
                std::find(effective_choice_display_names.begin(),
                          effective_choice_display_names.end(),
                          *default_value) == effective_choice_display_names.end()) {
                return Status::invalid_argument(
                    "motion graphics choice parameter default is not an allowed choice: " +
                        parameter.name,
                    std::string(kDomain));
            }

            HOLA_TRY(validate_choice_display_names(parameter.name,
                                                   parameter.choice_values,
                                                   parameter.choice_display_names));
        }

        if (is_numeric_type(parameter.value_type) &&
            !std::holds_alternative<std::monostate>(parameter.default_value)) {
            const auto numeric = expr::value_to_f64(parameter.default_value);
            if (!numeric.ok()) {
                return Status::invalid_argument(
                    "motion graphics numeric parameter default must be numeric: " +
                        parameter.name,
                    std::string(kDomain));
            }

            if (parameter.min_value.has_value() && numeric.value() + 1e-9 < *parameter.min_value) {
                return Status::invalid_argument(
                    "motion graphics parameter default is below minimum: " + parameter.name,
                    std::string(kDomain));
            }
            if (parameter.max_value.has_value() && numeric.value() - 1e-9 > *parameter.max_value) {
                return Status::invalid_argument(
                    "motion graphics parameter default is above maximum: " + parameter.name,
                    std::string(kDomain));
            }
        }

        if (is_array_type(parameter.value_type) &&
            !std::holds_alternative<std::monostate>(parameter.default_value) &&
            !rgba_from_value(parameter.default_value).has_value()) {
            return Status::invalid_argument(
                "motion graphics array parameter default must contain 3 or 4 components: " +
                    parameter.name,
                std::string(kDomain));
        }
    }

    std::unordered_set<std::string> roles;
    for (const auto& object : descriptor.elements) {
        if (object.role.empty()) {
            return Status::invalid_argument("motion graphics object role is empty",
                                            std::string(kDomain));
        }
        if (object.object_name.empty()) {
            return Status::invalid_argument("motion graphics object name is empty",
                                            std::string(kDomain));
        }
        if (object.type_id.empty()) {
            return Status::invalid_argument("motion graphics object type is empty",
                                            std::string(kDomain));
        }
        if (!roles.insert(expr::sanitize_alias(object.role)).second) {
            return Status::invalid_argument("duplicate motion graphics role: " + object.role,
                                            std::string(kDomain));
        }
    }

    return {};
}

std::optional<expr::ParamValue> read_template_parameter_value(const AnimationDocument& document,
                                                              const StableId& root_object_id,
                                                              std::string_view parameter_name) {
    const auto* root = document.object_model().find_object(root_object_id);
    if (root == nullptr) {
        return std::nullopt;
    }
    return read_channel_value(*root, kTemplateScope, parameter_name);
}

Result<expr::ParamValue> resolve_source_value(const AnimationDocument& document,
                                              const MotionGraphicsTemplateDescriptor& descriptor,
                                              const StableId& root_object_id,
                                              const MotionGraphicsValueSource& source) {
    switch (source.kind) {
    case MotionGraphicsValueSourceKind::Literal:
        return source.literal_value;
    case MotionGraphicsValueSourceKind::TemplateParameter: {
        const auto* parameter = find_parameter(descriptor, source.parameter_name);
        expr::ParamValue value = source.literal_value;
        if (const auto root_value =
                read_template_parameter_value(document, root_object_id, source.parameter_name);
            root_value.has_value()) {
            value = *root_value;
        } else if (parameter != nullptr) {
            value = parameter->default_value;
        }
        if (parameter != nullptr && (std::abs(source.scale - 1.0) > 1e-9 || std::abs(source.offset) > 1e-9)) {
            const auto numeric = expr::value_to_f64(value);
            if (numeric.ok()) {
                return expr::cast_numeric_value((numeric.value() * source.scale) + source.offset,
                                                parameter->value_type);
            }
        }
        return value;
    }
    case MotionGraphicsValueSourceKind::TemplateColorComponent: {
        const auto* parameter = find_parameter(descriptor, source.parameter_name);
        if (parameter == nullptr) {
            return source.literal_value;
        }

        expr::ParamValue value = parameter->default_value;
        if (const auto root_value =
                read_template_parameter_value(document, root_object_id, source.parameter_name);
            root_value.has_value()) {
            value = *root_value;
        }

        const auto rgba = rgba_from_value(value);
        if (!rgba.has_value() || source.color_component < 0 || source.color_component >= 4) {
            return source.literal_value;
        }

        return expr::ParamValue(((*rgba)[static_cast<size_t>(source.color_component)] * source.scale) +
                                source.offset);
    }
    }

    return Status::invalid_argument("unknown motion graphics value source", std::string(kDomain));
}

std::optional<std::string> source_expression(const MotionGraphicsTemplateDescriptor& descriptor,
                                             expr::ParamType target_type,
                                             const MotionGraphicsValueSource& source) {
    if (!is_numeric_type(target_type)) {
        return std::nullopt;
    }

    switch (source.kind) {
    case MotionGraphicsValueSourceKind::Literal:
        return std::nullopt;
    case MotionGraphicsValueSourceKind::TemplateParameter: {
        const auto* parameter = find_parameter(descriptor, source.parameter_name);
        if (parameter == nullptr || !is_numeric_type(parameter->value_type)) {
            return std::nullopt;
        }
        return make_scaled_expression(template_parameter_alias(parameter->name),
                                      source.scale,
                                      source.offset);
    }
    case MotionGraphicsValueSourceKind::TemplateColorComponent:
        if (source.color_component < 0 || source.color_component >= 4) {
            return std::nullopt;
        }
        return make_scaled_expression(template_component_alias(source.parameter_name,
                                                               source.color_component),
                                      source.scale,
                                      source.offset);
    }
    return std::nullopt;
}

Result<void> upsert_static_channel(ObjectModel& model,
                                   const expr::ParameterAddress& address,
                                   expr::ParamValue value,
                                   expr::ParamType value_type = expr::ParamType::None,
                                   std::string alias = {}) {
    if (model.has_channel(address)) {
        const auto current = model.value_of(address);
        if (current.ok() && expr::values_equal(current.value(), value)) {
            return {};
        }
    } else {
        HOLA_TRY(model.ensure_channel(address, value, value_type, std::move(alias)));
    }

    return model.set_static_value(address, std::move(value));
}

Result<void> sync_template_parameter_helpers(ObjectModel& model,
                                             const StableId& root_object_id,
                                             std::string_view parameter_name) {
    const auto current_value = model.value_of(make_template_address(root_object_id, parameter_name));
    const auto rgba = current_value.ok() ? rgba_from_value(current_value.value()) : std::nullopt;

    for (i32 component = 0; component < 4; ++component) {
        const auto address = make_template_component_address(root_object_id, parameter_name, component);
        if (rgba.has_value()) {
            HOLA_TRY(upsert_static_channel(model,
                                           address,
                                           (*rgba)[static_cast<size_t>(component)],
                                           expr::ParamType::Double,
                                           template_component_alias(parameter_name, component)));
        } else if (model.has_channel(address)) {
            HOLA_TRY(model.remove_channel(address));
        }
    }

    return {};
}

Result<void> sync_static_template_parameter_consumers(AnimationDocument& document,
                                                      const StableId& root_object_id,
                                                      std::string_view parameter_name) {
    auto& model = document.object_model();
    const auto current_value = model.value_of(make_template_address(root_object_id, parameter_name));
    if (!current_value.ok()) {
        return current_value.error();
    }

    const auto root_ref = model.object_ref(root_object_id);
    if (!root_ref.ok()) {
        return root_ref.error();
    }

    const auto parameter_key = expr::sanitize_alias(parameter_name);
    const auto child_ids = model.find_bridged_objects(root_ref.value());
    for (const auto& object_id : child_ids) {
        const auto* object = model.find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        std::vector<expr::ParameterAddress> targets;
        for (const auto& [_, channel] : object->channels) {
            const bool eligible_scope =
                channel.address.scope == kPropertyScope ||
                starts_with(channel.address.scope, kAnimationScopePrefix);
            if (!eligible_scope) {
                continue;
            }

            const auto source_kind =
                read_binding_metadata(*object, channel.address, kBindingFieldSourceKind);
            const auto source_parameter =
                read_binding_metadata(*object, channel.address, kBindingFieldSourceParameter);
            if (!source_kind.has_value() ||
                *source_kind != "template_parameter" ||
                !source_parameter.has_value() ||
                expr::sanitize_alias(*source_parameter) != parameter_key) {
                continue;
            }

            targets.push_back(channel.address);
        }

        std::sort(targets.begin(), targets.end(), [](const auto& lhs, const auto& rhs) {
            return expr::address_to_string(lhs) < expr::address_to_string(rhs);
        });
        targets.erase(std::unique(targets.begin(), targets.end()), targets.end());

        for (const auto& target : targets) {
            HOLA_TRY(model.set_static_value(target, current_value.value()));
        }
    }

    return {};
}

Result<void> apply_resolved_channel(ObjectModel& model,
                                    AnimationObject& object,
                                    const expr::ParameterAddress& address,
                                    expr::ParamValue value,
                                    expr::ParamType value_type,
                                    std::string alias,
                                    std::optional<std::string> expression_text) {
    if (!expression_text.has_value()) {
        return upsert_static_channel(model,
                                     address,
                                     std::move(value),
                                     value_type,
                                     std::move(alias));
    }

    const auto resolved_type =
        value_type == expr::ParamType::None ? expr::value_type(value) : value_type;
    if (auto* channel = find_channel(object, address);
        channel != nullptr &&
        channel->value_type == resolved_type &&
        expr::values_equal(channel->base_value, value) &&
        expr::values_equal(channel->evaluated_value, value) &&
        channel->expression_text == *expression_text &&
        channel->expression_enabled) {
        return {};
    }

    HOLA_TRY(upsert_static_channel(model, address, value, resolved_type, std::move(alias)));
    HOLA_TRY(model.set_expression(address, *expression_text));
    return {};
}

Result<void> sync_static_binding_metadata(
    ObjectModel& model,
    const StableId& object_id,
    const expr::ParameterAddress& target,
    const MotionGraphicsValueSource& source,
    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash>& desired) {
    if (source.kind != MotionGraphicsValueSourceKind::TemplateParameter) {
        return {};
    }

    const auto source_kind_address = make_binding_metadata_address(object_id,
                                                                   target.scope,
                                                                   target.parameter,
                                                                   kBindingFieldSourceKind);
    desired.insert(source_kind_address);
    HOLA_TRY(upsert_static_channel(model,
                                   source_kind_address,
                                   std::string("template_parameter"),
                                   expr::ParamType::String));

    const auto source_parameter_address = make_binding_metadata_address(object_id,
                                                                        target.scope,
                                                                        target.parameter,
                                                                        kBindingFieldSourceParameter);
    desired.insert(source_parameter_address);
    HOLA_TRY(upsert_static_channel(model,
                                   source_parameter_address,
                                   source.parameter_name,
                                   expr::ParamType::String));
    return {};
}

Result<void> remove_managed_channels(
    ObjectModel& model,
    const AnimationObject& object,
    const std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash>& desired) {
    std::vector<expr::ParameterAddress> to_remove;
    for (const auto& [_, channel] : object.channels) {
        const bool managed = channel.address.scope == kInternalScope ||
                             channel.address.scope == kPropertyScope ||
                             starts_with(channel.address.scope, kAnimationScopePrefix);
        if (managed && desired.find(channel.address) == desired.end()) {
            to_remove.push_back(channel.address);
        }
    }

    for (const auto& address : to_remove) {
        HOLA_TRY(model.remove_channel(address));
    }
    return {};
}

Result<void> attach_root_bridge(AnimationDocument& document,
                                const StableId& object_id,
                                const StableId& root_object_id) {
    const auto root_ref = document.object_model().object_ref(root_object_id);
    if (!root_ref.ok()) {
        return root_ref.error();
    }

    HOLA_TRY(document.attach_bridge(
        object_id,
        bridge_from_object_ref(root_ref.value(),
                               BridgeDescriptor::Kind::Generic,
                               std::string(kRootBridgeDisplayName))));
    return {};
}

Result<void> sync_object_metadata(AnimationDocument& document,
                                  const StableId& object_id,
                                  const MotionGraphicsObjectDescriptor& object_descriptor) {
    return document.object_model().set_object_metadata(object_id, object_descriptor.metadata);
}

Result<void> ensure_root_channels(AnimationDocument& document,
                                  const StableId& root_object_id,
                                  const MotionGraphicsTemplateDescriptor& descriptor) {
    auto& model = document.object_model();
    HOLA_TRY(upsert_static_channel(model,
                                   make_internal_address(root_object_id, "kind"),
                                   std::string(kRootKindValue),
                                   expr::ParamType::String,
                                   "mg_kind"));
    HOLA_TRY(upsert_static_channel(model,
                                   make_internal_address(root_object_id, "template_name"),
                                   descriptor.template_name,
                                   expr::ParamType::String,
                                   "mg_template_name"));
    HOLA_TRY(upsert_static_channel(model,
                                   make_internal_address(root_object_id, "category"),
                                   descriptor.category,
                                   expr::ParamType::String,
                                   "mg_category"));

    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> desired_parameters;
    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> desired_components;
    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> desired_parameter_schema;
    for (const auto& parameter : descriptor.parameters) {
        const auto address = make_template_address(root_object_id, parameter.name);
        desired_parameters.insert(address);

        auto normalized_default = normalize_parameter_value_against_schema(parameter.name,
                                                                           parameter.value_type,
                                                                           parameter.min_value,
                                                                           parameter.max_value,
                                                                           parameter.choice_values,
                                                                           parameter.choice_display_names,
                                                                           parameter.default_value);
        HOLA_TRY(normalized_default);
        auto parameter_value = std::move(normalized_default).value();
        if (const auto current_value = model.value_of(address); current_value.ok()) {
            const auto normalized_current =
                normalize_parameter_value_against_schema(parameter.name,
                                                         parameter.value_type,
                                                         parameter.min_value,
                                                         parameter.max_value,
                                                         parameter.choice_values,
                                                         parameter.choice_display_names,
                                                         current_value.value());
            if (normalized_current.ok()) {
                parameter_value = std::move(normalized_current).value();
            }
        }

        HOLA_TRY(upsert_static_channel(model,
                                       address,
                                       std::move(parameter_value),
                                       parameter.value_type,
                                       template_parameter_alias(parameter.name)));
        HOLA_TRY(sync_template_parameter_helpers(model, root_object_id, parameter.name));

        const auto display_name_address = make_parameter_schema_address(root_object_id,
                                                                        parameter.name,
                                                                        kParameterSchemaFieldDisplayName);
        desired_parameter_schema.insert(display_name_address);
        HOLA_TRY(upsert_static_channel(model,
                                       display_name_address,
                                       parameter.display_name,
                                       expr::ParamType::String));

        if (parameter.min_value.has_value()) {
            const auto min_value_address = make_parameter_schema_address(root_object_id,
                                                                         parameter.name,
                                                                         kParameterSchemaFieldMinValue);
            desired_parameter_schema.insert(min_value_address);
            HOLA_TRY(upsert_static_channel(model,
                                           min_value_address,
                                           *parameter.min_value,
                                           expr::ParamType::Double));
        }

        if (parameter.max_value.has_value()) {
            const auto max_value_address = make_parameter_schema_address(root_object_id,
                                                                         parameter.name,
                                                                         kParameterSchemaFieldMaxValue);
            desired_parameter_schema.insert(max_value_address);
            HOLA_TRY(upsert_static_channel(model,
                                           max_value_address,
                                           *parameter.max_value,
                                           expr::ParamType::Double));
        }

        for (size_t choice_index = 0; choice_index < parameter.choice_values.size(); ++choice_index) {
            const auto choice_address =
                make_parameter_choice_schema_address(root_object_id, parameter.name, choice_index);
            desired_parameter_schema.insert(choice_address);
            HOLA_TRY(upsert_static_channel(model,
                                           choice_address,
                                           parameter.choice_values[choice_index],
                                           expr::ParamType::String));

            const auto choice_display_name_address = make_parameter_choice_display_name_schema_address(
                root_object_id,
                parameter.name,
                choice_index);
            desired_parameter_schema.insert(choice_display_name_address);
            HOLA_TRY(upsert_static_channel(model,
                                           choice_display_name_address,
                                           choice_display_names_with_fallbacks(
                                               parameter.choice_values,
                                               parameter.choice_display_names)[choice_index],
                                           expr::ParamType::String));
        }

        const auto current_value = model.value_of(address);
        if ((parameter.value_type == expr::ParamType::DoubleArray ||
             parameter.value_type == expr::ParamType::FloatArray) &&
            current_value.ok() &&
            rgba_from_value(current_value.value()).has_value()) {
            for (i32 component = 0; component < 4; ++component) {
                desired_components.insert(
                    make_template_component_address(root_object_id, parameter.name, component));
            }
        }
    }

    const auto duration_address = make_internal_address(root_object_id, "duration");
    const auto duration_value = resolve_source_value(document,
                                                     descriptor,
                                                     root_object_id,
                                                     duration_source(descriptor, descriptor.duration));
    if (!duration_value.ok()) {
        return duration_value.error();
    }
    AnimationObject* root_object = model.find_object(root_object_id);
    if (root_object == nullptr) {
        return Status::not_found("motion graphics root object not found", std::string(kDomain));
    }
    HOLA_TRY(apply_resolved_channel(model,
                                    *root_object,
                                    duration_address,
                                    duration_value.value(),
                                    expr::ParamType::Double,
                                    "mg_duration",
                                    source_expression(descriptor,
                                                      expr::ParamType::Double,
                                                      duration_source(descriptor,
                                                                      descriptor.duration))));

    const auto* root = model.find_object(root_object_id);
    if (root != nullptr) {
        std::vector<expr::ParameterAddress> stale_addresses;
        for (const auto& [_, channel] : root->channels) {
            if (channel.address.scope == kTemplateScope &&
                desired_parameters.find(channel.address) == desired_parameters.end()) {
                stale_addresses.push_back(channel.address);
            }
            if (channel.address.scope == kTemplateComponentScope &&
                desired_components.find(channel.address) == desired_components.end()) {
                stale_addresses.push_back(channel.address);
            }
            if (channel.address.scope == kInternalScope &&
                starts_with(channel.address.parameter, kParameterSchemaPrefix) &&
                desired_parameter_schema.find(channel.address) == desired_parameter_schema.end()) {
                stale_addresses.push_back(channel.address);
            }
        }

        std::sort(stale_addresses.begin(),
                  stale_addresses.end(),
                  [](const auto& lhs, const auto& rhs) {
                      return expr::address_to_string(lhs) < expr::address_to_string(rhs);
                  });
        stale_addresses.erase(std::unique(stale_addresses.begin(), stale_addresses.end()),
                              stale_addresses.end());

        for (const auto& address : stale_addresses) {
            HOLA_TRY(model.remove_channel(address));
        }
    }
    return {};
}

Result<AnimationObject*> ensure_root_object(AnimationDocument& document,
                                            const MotionGraphicsTemplateDescriptor& descriptor,
                                            StableId root_object_id,
                                            bool allow_existing) {
    if (root_object_id.is_nil()) {
        root_object_id = StableId::generate();
    }

    auto* existing = document.object_model().find_object(root_object_id);
    if (existing != nullptr) {
        if (!allow_existing) {
            return Status::already_exists("motion graphics root object already exists",
                                          std::string(kDomain));
        }
        if (!is_motion_graphics_root(*existing) && existing->type_id != kRootTypeId) {
            return Status::failed_precondition(
                "root object id is already bound to a non-motion-graphics object",
                std::string(kDomain));
        }
        HOLA_TRY(ensure_root_channels(document, root_object_id, descriptor));
        return existing;
    }

    auto created = document.create_object(descriptor.template_name,
                                          std::string(kRootTypeId),
                                          root_object_id);
    if (!created.ok()) {
        return created.error();
    }

    HOLA_TRY(ensure_root_channels(document, root_object_id, descriptor));
    return created.value();
}

Result<void> apply_object_descriptor(AnimationDocument& document,
                                     const MotionGraphicsTemplateDescriptor& descriptor,
                                     const StableId& object_id,
                                     const StableId& root_object_id,
                                     const MotionGraphicsObjectDescriptor& object_descriptor) {
    auto* object = document.object_model().find_object(object_id);
    if (object == nullptr) {
        return Status::not_found("motion graphics object not found", std::string(kDomain));
    }

    HOLA_TRY(attach_root_bridge(document, object_id, root_object_id));
    HOLA_TRY(sync_object_metadata(document, object_id, object_descriptor));

    auto& model = document.object_model();
    std::unordered_set<expr::ParameterAddress, expr::ParameterAddressHash> desired;

    const auto role_address = make_internal_address(object_id, "role");
    desired.insert(role_address);
    HOLA_TRY(upsert_static_channel(model,
                                   role_address,
                                   object_descriptor.role,
                                   expr::ParamType::String,
                                   "mg_role"));

    for (const auto& channel_descriptor : object_descriptor.channels) {
        const auto resolved = resolve_source_value(document,
                                                   descriptor,
                                                   root_object_id,
                                                   channel_descriptor.value);
        if (!resolved.ok()) {
            return resolved.error();
        }
        if (std::holds_alternative<std::monostate>(resolved.value())) {
            continue;
        }

        const auto address = make_property_address(object_id, channel_descriptor.name);
        desired.insert(address);
        const auto expression_text = source_expression(descriptor,
                                                       channel_descriptor.value_type,
                                                       channel_descriptor.value);
        HOLA_TRY(apply_resolved_channel(model,
                                        *object,
                                        address,
                                        resolved.value(),
                                        channel_descriptor.value_type,
                                        channel_descriptor.name,
                                        expression_text));
        if (!expression_text.has_value()) {
            HOLA_TRY(sync_static_binding_metadata(model,
                                                  object_id,
                                                  address,
                                                  channel_descriptor.value,
                                                  desired));
        }
    }

    for (size_t index = 0; index < object_descriptor.animations.size(); ++index) {
        const auto& animation = object_descriptor.animations[index];
        const auto scope = animation_scope(index);

        const auto style_address = make_address(object_id, scope, "style");
        desired.insert(style_address);
        HOLA_TRY(upsert_static_channel(model,
                                       style_address,
                                       animation.style,
                                       expr::ParamType::String,
                                       object_descriptor.role + "_anim_style_" + std::to_string(index)));

        const auto delay_value = resolve_source_value(document,
                                                      descriptor,
                                                      root_object_id,
                                                      animation.delay);
        if (!delay_value.ok()) {
            return delay_value.error();
        }
        if (!std::holds_alternative<std::monostate>(delay_value.value())) {
            const auto delay_address = make_address(object_id, scope, "delay");
            desired.insert(delay_address);
            const auto delay_expression =
                source_expression(descriptor, expr::ParamType::Double, animation.delay);
            HOLA_TRY(apply_resolved_channel(
                model,
                *object,
                delay_address,
                delay_value.value(),
                expr::ParamType::Double,
                object_descriptor.role + "_anim_delay_" + std::to_string(index),
                delay_expression));
            if (!delay_expression.has_value()) {
                HOLA_TRY(sync_static_binding_metadata(model,
                                                      object_id,
                                                      delay_address,
                                                      animation.delay,
                                                      desired));
            }
        }

        const auto duration_value = resolve_source_value(document,
                                                         descriptor,
                                                         root_object_id,
                                                         animation.duration);
        if (!duration_value.ok()) {
            return duration_value.error();
        }
        if (!std::holds_alternative<std::monostate>(duration_value.value())) {
            const auto duration_address = make_address(object_id, scope, "duration");
            desired.insert(duration_address);
            const auto duration_expression =
                source_expression(descriptor, expr::ParamType::Double, animation.duration);
            HOLA_TRY(apply_resolved_channel(
                model,
                *object,
                duration_address,
                duration_value.value(),
                expr::ParamType::Double,
                object_descriptor.role + "_anim_duration_" + std::to_string(index),
                duration_expression));
            if (!duration_expression.has_value()) {
                HOLA_TRY(sync_static_binding_metadata(model,
                                                      object_id,
                                                      duration_address,
                                                      animation.duration,
                                                      desired));
            }
        }
    }

    HOLA_TRY(remove_managed_channels(model, *object, desired));
    return {};
}

std::vector<expr::ParameterAddress> template_parameter_channels(const AnimationObject& object) {
    std::vector<expr::ParameterAddress> addresses;
    for (const auto& [_, channel] : object.channels) {
        if (channel.address.scope == kTemplateScope) {
            addresses.push_back(channel.address);
        }
    }

    std::sort(addresses.begin(), addresses.end(), [](const auto& lhs, const auto& rhs) {
        return expr::address_to_string(lhs) < expr::address_to_string(rhs);
    });
    return addresses;
}

std::vector<expr::ParameterAddress> template_parameter_component_channels(
    const AnimationObject& object) {
    std::vector<expr::ParameterAddress> addresses;
    for (const auto& [_, channel] : object.channels) {
        if (channel.address.scope == kTemplateComponentScope) {
            addresses.push_back(channel.address);
        }
    }

    std::sort(addresses.begin(), addresses.end(), [](const auto& lhs, const auto& rhs) {
        return expr::address_to_string(lhs) < expr::address_to_string(rhs);
    });
    return addresses;
}

std::vector<expr::ParameterAddress> template_parameter_schema_channels(const AnimationObject& object) {
    std::vector<expr::ParameterAddress> addresses;
    for (const auto& [_, channel] : object.channels) {
        if (channel.address.scope != kInternalScope ||
            !starts_with(channel.address.parameter, kParameterSchemaPrefix)) {
            continue;
        }
        addresses.push_back(channel.address);
    }

    std::sort(addresses.begin(), addresses.end(), [](const auto& lhs, const auto& rhs) {
        return expr::address_to_string(lhs) < expr::address_to_string(rhs);
    });
    return addresses;
}

std::vector<MotionGraphicsInstanceParameterEntry> template_parameter_entries(
    const AnimationObject& object) {
    std::vector<MotionGraphicsInstanceParameterEntry> entries;
    for (const auto& [_, channel] : object.channels) {
        if (channel.address.scope != kTemplateScope) {
            continue;
        }

        MotionGraphicsInstanceParameterEntry entry;
        entry.address = channel.address;
        entry.value_type = channel.value_type;
        auto normalized_value =
            normalize_template_parameter_value(object,
                                               channel.address.parameter,
                                               channel.evaluated_value);
        entry.value = normalized_value.ok()
                          ? std::move(normalized_value).value()
                          : channel.evaluated_value;
        entry.display_name =
            read_string_channel(object,
                                kInternalScope,
                                make_parameter_schema_address(object.object_id,
                                                              channel.address.parameter,
                                                              kParameterSchemaFieldDisplayName)
                                    .parameter)
                .value_or(std::string{});
        entry.min_value =
            read_numeric_channel(object,
                                 kInternalScope,
                                 make_parameter_schema_address(object.object_id,
                                                               channel.address.parameter,
                                                               kParameterSchemaFieldMinValue)
                                     .parameter);
        entry.max_value =
            read_numeric_channel(object,
                                 kInternalScope,
                                 make_parameter_schema_address(object.object_id,
                                                               channel.address.parameter,
                                                               kParameterSchemaFieldMaxValue)
                                     .parameter);
        const auto indexed_choices =
            collect_indexed_schema_values(object,
                                          parameter_choice_schema_prefix(channel.address.parameter));
        const auto indexed_choice_display_names = collect_indexed_schema_values(
            object,
            parameter_choice_display_name_schema_prefix(channel.address.parameter));
        entry.choice_values.reserve(indexed_choices.size());
        for (const auto& [__, choice_value] : indexed_choices) {
            entry.choice_values.push_back(choice_value);
        }
        entry.choice_display_names = choice_display_names_with_fallbacks(entry.choice_values);
        for (const auto& [choice_index, choice_display_name] : indexed_choice_display_names) {
            if (choice_index >= entry.choice_display_names.size()) {
                continue;
            }
            entry.choice_display_names[choice_index] = choice_display_name;
        }
        entries.push_back(std::move(entry));
    }

    std::sort(entries.begin(),
              entries.end(),
              [](const MotionGraphicsInstanceParameterEntry& lhs,
                 const MotionGraphicsInstanceParameterEntry& rhs) {
                  return expr::address_to_string(lhs.address) <
                         expr::address_to_string(rhs.address);
              });
    entries.erase(
        std::unique(entries.begin(),
                    entries.end(),
                    [](const MotionGraphicsInstanceParameterEntry& lhs,
                       const MotionGraphicsInstanceParameterEntry& rhs) {
                        return lhs.address == rhs.address;
                    }),
        entries.end());
    return entries;
}

bool is_manifest_channel_scope(std::string_view scope) {
    return scope == kPropertyScope || starts_with(scope, kAnimationScopePrefix);
}

std::vector<MotionGraphicsInstanceEntry::ChannelEntry> instance_channels(const AnimationObject& object) {
    std::vector<MotionGraphicsInstanceEntry::ChannelEntry> channels;
    for (const auto& [_, channel] : object.channels) {
        if (!is_manifest_channel_scope(channel.address.scope)) {
            continue;
        }

        MotionGraphicsInstanceEntry::ChannelEntry entry;
        entry.address = channel.address;
        entry.value_type = channel.value_type;
        entry.value = channel.evaluated_value;
        entry.expression_text = channel.expression_text;
        entry.expression_enabled = channel.expression_enabled;
        entry.source_kind =
            read_binding_metadata(object, channel.address, kBindingFieldSourceKind);
        entry.source_parameter =
            read_binding_metadata(object, channel.address, kBindingFieldSourceParameter);
        channels.push_back(std::move(entry));
    }

    std::sort(channels.begin(),
              channels.end(),
              [](const MotionGraphicsInstanceEntry::ChannelEntry& lhs,
                 const MotionGraphicsInstanceEntry::ChannelEntry& rhs) {
                  return expr::address_to_string(lhs.address) <
                         expr::address_to_string(rhs.address);
              });
    return channels;
}

MotionGraphicsInstanceManifest build_manifest(const AnimationDocument& document,
                                              const StableId& root_object_id) {
    MotionGraphicsInstanceManifest manifest;
    manifest.root_object_id = root_object_id;

    const auto* root = document.object_model().find_object(root_object_id);
    if (root == nullptr) {
        return manifest;
    }

    manifest.template_name =
        read_string_channel(*root, kInternalScope, "template_name").value_or(root->name);
    manifest.category =
        read_string_channel(*root, kInternalScope, "category").value_or(std::string{});
    manifest.duration =
        read_numeric_channel(*root, kInternalScope, "duration").value_or(0.0);
    manifest.parameters = template_parameter_entries(*root);
    manifest.parameter_channels = template_parameter_channels(*root);
    manifest.parameter_schema_channels = template_parameter_schema_channels(*root);
    manifest.parameter_component_channels = template_parameter_component_channels(*root);

    const auto root_ref = document.object_model().object_ref(root_object_id);
    if (!root_ref.ok()) {
        return manifest;
    }

    const auto child_ids = document.object_model().find_bridged_objects(root_ref.value());
    for (const auto& object_id : child_ids) {
        const auto* object = document.object_model().find_object(object_id);
        if (object == nullptr) {
            continue;
        }

        const auto role = read_string_channel(*object, kInternalScope, "role");
        if (!role.has_value() || role->empty()) {
            continue;
        }

        MotionGraphicsInstanceEntry entry;
        entry.object_id = object_id;
        entry.role = *role;
        entry.object_name = object->name;
        entry.type_id = object->type_id;
        entry.metadata = object->metadata;
        entry.channels = instance_channels(*object);
        manifest.objects.push_back(std::move(entry));
    }

    std::sort(manifest.objects.begin(),
              manifest.objects.end(),
              [](const MotionGraphicsInstanceEntry& lhs, const MotionGraphicsInstanceEntry& rhs) {
                  if (lhs.role != rhs.role) {
                      return lhs.role < rhs.role;
                  }
                  if (lhs.object_name != rhs.object_name) {
                      return lhs.object_name < rhs.object_name;
                  }
                  return lhs.object_id < rhs.object_id;
              });

    std::sort(manifest.parameter_channels.begin(),
              manifest.parameter_channels.end(),
              [](const expr::ParameterAddress& lhs, const expr::ParameterAddress& rhs) {
                  return expr::address_to_string(lhs) < expr::address_to_string(rhs);
              });
    manifest.parameter_channels.erase(
        std::unique(manifest.parameter_channels.begin(), manifest.parameter_channels.end()),
        manifest.parameter_channels.end());

    std::sort(manifest.parameter_component_channels.begin(),
              manifest.parameter_component_channels.end(),
              [](const expr::ParameterAddress& lhs, const expr::ParameterAddress& rhs) {
                  return expr::address_to_string(lhs) < expr::address_to_string(rhs);
              });
    manifest.parameter_component_channels.erase(
        std::unique(manifest.parameter_component_channels.begin(),
                    manifest.parameter_component_channels.end()),
        manifest.parameter_component_channels.end());

    std::sort(manifest.parameter_schema_channels.begin(),
              manifest.parameter_schema_channels.end(),
              [](const expr::ParameterAddress& lhs, const expr::ParameterAddress& rhs) {
                  return expr::address_to_string(lhs) < expr::address_to_string(rhs);
              });
    manifest.parameter_schema_channels.erase(
        std::unique(manifest.parameter_schema_channels.begin(),
                    manifest.parameter_schema_channels.end()),
        manifest.parameter_schema_channels.end());
    return manifest;
}

} // namespace
} // namespace hola::animation
