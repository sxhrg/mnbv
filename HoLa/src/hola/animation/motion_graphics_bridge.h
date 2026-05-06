#pragma once

#include "hola/animation/document.h"
#include "hola/expr/parameter.h"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace hola {

class MotionTemplate;
class LowerThirdGenerator;
class TitleCardGenerator;

} // namespace hola

namespace hola::animation {

struct MotionGraphicsTemplateParameter {
    std::string name;
    std::string display_name;
    expr::ParamType value_type = expr::ParamType::String;
    expr::ParamValue default_value = std::string{};
    std::optional<f64> min_value;
    std::optional<f64> max_value;
    std::vector<std::string> choice_values;
    std::vector<std::string> choice_display_names;
};

enum class MotionGraphicsValueSourceKind : u8 {
    Literal = 0,
    TemplateParameter,
    TemplateColorComponent,
};

struct MotionGraphicsValueSource {
    MotionGraphicsValueSourceKind kind = MotionGraphicsValueSourceKind::Literal;
    expr::ParamValue literal_value = std::monostate{};
    std::string parameter_name;
    i32 color_component = -1;
    f64 scale = 1.0;
    f64 offset = 0.0;

    static MotionGraphicsValueSource literal(expr::ParamValue value);
    static MotionGraphicsValueSource template_parameter(std::string parameter_name,
                                                        expr::ParamValue fallback_value = std::monostate{},
                                                        f64 scale = 1.0,
                                                        f64 offset = 0.0);
    static MotionGraphicsValueSource template_color_component(std::string parameter_name,
                                                              i32 color_component,
                                                              expr::ParamValue fallback_value = f64(0.0),
                                                              f64 scale = 1.0,
                                                              f64 offset = 0.0);
};

struct MotionGraphicsChannelDescriptor {
    std::string name;
    expr::ParamType value_type = expr::ParamType::Double;
    MotionGraphicsValueSource value;
};

struct MotionGraphicsAnimationDescriptor {
    std::string style;
    MotionGraphicsValueSource delay;
    MotionGraphicsValueSource duration;
};

struct MotionGraphicsObjectDescriptor {
    std::string role;
    std::string object_name;
    std::string type_id;
    std::vector<MotionGraphicsChannelDescriptor> channels;
    std::vector<MotionGraphicsAnimationDescriptor> animations;
    std::unordered_map<std::string, std::string> metadata;
};

struct MotionGraphicsTemplateDescriptor {
    std::string template_name;
    std::string category;
    f64 duration = 0.0;
    std::vector<MotionGraphicsTemplateParameter> parameters;
    std::vector<MotionGraphicsObjectDescriptor> elements;
};

struct MotionGraphicsInstanceEntry {
    StableId object_id;
    std::string role;
    std::string object_name;
    std::string type_id;
    std::unordered_map<std::string, std::string> metadata;
    struct ChannelEntry {
        expr::ParameterAddress address;
        expr::ParamType value_type = expr::ParamType::None;
        expr::ParamValue value = std::monostate{};
        std::string expression_text;
        bool expression_enabled = false;
        std::optional<std::string> source_kind;
        std::optional<std::string> source_parameter;
    };
    std::vector<ChannelEntry> channels;
};

struct MotionGraphicsInstanceParameterEntry {
    expr::ParameterAddress address;
    expr::ParamType value_type = expr::ParamType::None;
    expr::ParamValue value = std::monostate{};
    std::string display_name;
    std::optional<f64> min_value;
    std::optional<f64> max_value;
    std::vector<std::string> choice_values;
    std::vector<std::string> choice_display_names;
};

struct MotionGraphicsInstanceManifest {
    StableId root_object_id;
    std::string template_name;
    std::string category;
    f64 duration = 0.0;
    std::vector<MotionGraphicsInstanceEntry> objects;
    std::vector<MotionGraphicsInstanceParameterEntry> parameters;
    std::vector<expr::ParameterAddress> parameter_channels;
    std::vector<expr::ParameterAddress> parameter_schema_channels;
    std::vector<expr::ParameterAddress> parameter_component_channels;
};

struct MotionGraphicsInstantiationOptions {
    StableId root_object_id;
};

MotionGraphicsTemplateDescriptor describe_motion_template(const ::hola::MotionTemplate& motion_template);
MotionGraphicsTemplateDescriptor describe_lower_third(const ::hola::LowerThirdGenerator& generator);
MotionGraphicsTemplateDescriptor describe_title_card(const ::hola::TitleCardGenerator& generator);

Result<MotionGraphicsInstanceManifest> instantiate_motion_template(
    AnimationDocument& document,
    const MotionGraphicsTemplateDescriptor& descriptor,
    MotionGraphicsInstantiationOptions options = {});

Result<MotionGraphicsInstanceManifest> instantiate_lower_third(
    AnimationDocument& document,
    const ::hola::LowerThirdGenerator& generator,
    MotionGraphicsInstantiationOptions options = {});

Result<MotionGraphicsInstanceManifest> instantiate_title_card(
    AnimationDocument& document,
    const ::hola::TitleCardGenerator& generator,
    MotionGraphicsInstantiationOptions options = {});

Result<MotionGraphicsInstanceManifest> inspect_motion_template_instance(
    const AnimationDocument& document,
    const StableId& root_object_id);

Result<MotionGraphicsInstanceManifest> synchronize_motion_template_instance(
    AnimationDocument& document,
    const MotionGraphicsTemplateDescriptor& descriptor,
    const StableId& root_object_id);

void register_animation_motion_graphics_types();

Result<void> set_motion_template_parameter(AnimationDocument& document,
                                           const StableId& root_object_id,
                                           std::string_view parameter_name,
                                           expr::ParamValue value);

} // namespace hola::animation
