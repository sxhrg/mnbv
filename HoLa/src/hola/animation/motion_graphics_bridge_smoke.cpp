#include "hola/animation/motion_graphics_bridge.h"

#include "hola/animation/motion_graphics_effects_compat.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::animation;

namespace {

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

void require_ok(Result<void> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
}

void require_error(Result<void> result,
                   StatusCode expected_code,
                   std::string_view expected_message_fragment,
                   const std::string& message) {
    if (result.ok()) {
        fail(message + ": expected error");
    }
    if (result.error().code() != expected_code) {
        fail(message + ": unexpected status code");
    }
    if (!expected_message_fragment.empty() &&
        result.error().message().find(expected_message_fragment) == std::string::npos) {
        fail(message + ": unexpected status message");
    }
}

template <typename T>
void require_error(Result<T> result,
                   StatusCode expected_code,
                   std::string_view expected_message_fragment,
                   const std::string& message) {
    if (result.ok()) {
        fail(message + ": expected error");
    }
    if (result.error().code() != expected_code) {
        fail(message + ": unexpected status code");
    }
    if (!expected_message_fragment.empty() &&
        result.error().message().find(expected_message_fragment) == std::string::npos) {
        fail(message + ": unexpected status message");
    }
}

const MotionGraphicsInstanceEntry* find_role(const MotionGraphicsInstanceManifest& manifest,
                                             std::string_view role) {
    const auto it = std::find_if(
        manifest.objects.begin(),
        manifest.objects.end(),
        [&](const MotionGraphicsInstanceEntry& entry) {
            return entry.role == role;
        });
    return it == manifest.objects.end() ? nullptr : &(*it);
}

const MotionGraphicsInstanceEntry::ChannelEntry* find_entry_channel(
    const MotionGraphicsInstanceEntry& entry,
    std::string_view scope,
    std::string_view parameter) {
    const auto it = std::find_if(
        entry.channels.begin(),
        entry.channels.end(),
        [&](const MotionGraphicsInstanceEntry::ChannelEntry& channel) {
            return channel.address.scope == scope && channel.address.parameter == parameter;
        });
    return it == entry.channels.end() ? nullptr : &(*it);
}

const MotionGraphicsInstanceParameterEntry* find_parameter_entry(
    const MotionGraphicsInstanceManifest& manifest,
    std::string_view parameter_name) {
    const auto it = std::find_if(
        manifest.parameters.begin(),
        manifest.parameters.end(),
        [&](const MotionGraphicsInstanceParameterEntry& entry) {
            return entry.address.owner_id == manifest.root_object_id &&
                   entry.address.scope == "template" &&
                   entry.address.parameter == parameter_name;
        });
    return it == manifest.parameters.end() ? nullptr : &(*it);
}

void require_entry_metadata_value(const MotionGraphicsInstanceEntry& entry,
                                  std::string_view key,
                                  std::string_view expected,
                                  const std::string& message) {
    const auto it = entry.metadata.find(std::string(key));
    if (it == entry.metadata.end()) {
        fail(message + ": missing metadata key");
    }
    if (it->second != expected) {
        fail(message + ": unexpected metadata value");
    }
}

void require_entry_metadata_missing(const MotionGraphicsInstanceEntry& entry,
                                    std::string_view key,
                                    const std::string& message) {
    if (entry.metadata.find(std::string(key)) != entry.metadata.end()) {
        fail(message + ": metadata key should be absent");
    }
}

const AnimationObject& require_object(const AnimationDocument& document,
                                      const StableId& object_id,
                                      const std::string& message) {
    const auto* object = document.object_model().find_object(object_id);
    if (object == nullptr) {
        fail(message + ": missing object");
    }
    return *object;
}

void require_metadata_value(const AnimationObject& object,
                            std::string_view key,
                            std::string_view expected,
                            const std::string& message) {
    const auto it = object.metadata.find(std::string(key));
    if (it == object.metadata.end()) {
        fail(message + ": missing metadata key");
    }
    if (it->second != expected) {
        fail(message + ": unexpected metadata value");
    }
}

void require_metadata_missing(const AnimationObject& object,
                              std::string_view key,
                              const std::string& message) {
    if (object.metadata.find(std::string(key)) != object.metadata.end()) {
        fail(message + ": metadata key should be absent");
    }
}

std::string require_string_value(const AnimationDocument& document,
                                 const expr::ParameterAddress& address,
                                 const std::string& message) {
    auto value = require_ok(document.object_model().value_of(address), message);
    auto* text = std::get_if<std::string>(&value);
    if (text == nullptr) {
        fail(message + ": expected string");
    }
    return *text;
}

double require_numeric_value(const AnimationDocument& document,
                             const expr::ParameterAddress& address,
                             const std::string& message) {
    auto value = require_ok(document.object_model().value_of(address), message);
    auto numeric = expr::value_to_f64(value);
    if (!numeric.ok()) {
        fail(message + ": expected numeric");
    }
    return numeric.value();
}

std::string require_channel_string_value(const MotionGraphicsInstanceEntry::ChannelEntry& channel,
                                         const std::string& message) {
    const auto* text = std::get_if<std::string>(&channel.value);
    if (text == nullptr) {
        fail(message + ": expected string");
    }
    return *text;
}

double require_channel_numeric_value(const MotionGraphicsInstanceEntry::ChannelEntry& channel,
                                     const std::string& message) {
    const auto numeric = expr::value_to_f64(channel.value);
    if (!numeric.ok()) {
        fail(message + ": expected numeric");
    }
    return numeric.value();
}

std::string require_parameter_string_value(const MotionGraphicsInstanceParameterEntry& entry,
                                           const std::string& message) {
    const auto* text = std::get_if<std::string>(&entry.value);
    if (text == nullptr) {
        fail(message + ": expected string");
    }
    return *text;
}

double require_parameter_numeric_value(const MotionGraphicsInstanceParameterEntry& entry,
                                       const std::string& message) {
    const auto numeric = expr::value_to_f64(entry.value);
    if (!numeric.ok()) {
        fail(message + ": expected numeric");
    }
    return numeric.value();
}

void require_parameter_rgba(const MotionGraphicsInstanceParameterEntry& entry,
                            double r,
                            double g,
                            double b,
                            double a,
                            const std::string& message) {
    const auto* rgba = std::get_if<std::vector<f64>>(&entry.value);
    if (rgba == nullptr || rgba->size() != 4) {
        fail(message + ": expected rgba vector");
    }
    if (std::abs((*rgba)[0] - r) >= 1e-6 ||
        std::abs((*rgba)[1] - g) >= 1e-6 ||
        std::abs((*rgba)[2] - b) >= 1e-6 ||
        std::abs((*rgba)[3] - a) >= 1e-6) {
        fail(message + ": unexpected rgba value");
    }
}

void require_parameter_display_name(const MotionGraphicsInstanceParameterEntry& entry,
                                    std::string_view expected,
                                    const std::string& message) {
    if (entry.display_name != expected) {
        fail(message + ": unexpected display name");
    }
}

void require_parameter_range(const MotionGraphicsInstanceParameterEntry& entry,
                             std::optional<double> expected_min,
                             std::optional<double> expected_max,
                             const std::string& message) {
    const auto range_mismatch = [](const std::optional<f64>& actual,
                                   const std::optional<double>& expected) {
        if (actual.has_value() != expected.has_value()) {
            return true;
        }
        return actual.has_value() &&
               std::abs(*actual - *expected) >= 1e-6;
    };

    if (range_mismatch(entry.min_value, expected_min) ||
        range_mismatch(entry.max_value, expected_max)) {
        fail(message + ": unexpected numeric range");
    }
}

void require_parameter_choice_values(const MotionGraphicsInstanceParameterEntry& entry,
                                     std::vector<std::string> expected,
                                     const std::string& message) {
    if (entry.choice_values != expected) {
        fail(message + ": unexpected choice values");
    }
}

void require_parameter_choice_display_names(const MotionGraphicsInstanceParameterEntry& entry,
                                            std::vector<std::string> expected,
                                            const std::string& message) {
    if (entry.choice_display_names != expected) {
        fail(message + ": unexpected choice display names");
    }
}

void require_parameter_value_type(const MotionGraphicsInstanceParameterEntry& entry,
                                  expr::ParamType expected,
                                  const std::string& message) {
    if (entry.value_type != expected) {
        fail(message + ": unexpected value type");
    }
}

bool has_parameter_channel(const MotionGraphicsInstanceManifest& manifest,
                           std::string_view parameter_name) {
    return std::any_of(
        manifest.parameter_channels.begin(),
        manifest.parameter_channels.end(),
        [&](const expr::ParameterAddress& address) {
            return address.owner_id == manifest.root_object_id &&
                   address.scope == "template" &&
                   address.parameter == parameter_name;
        });
}

bool has_parameter_component_channel(const MotionGraphicsInstanceManifest& manifest,
                                     std::string_view component_parameter) {
    return std::any_of(
        manifest.parameter_component_channels.begin(),
        manifest.parameter_component_channels.end(),
        [&](const expr::ParameterAddress& address) {
            return address.owner_id == manifest.root_object_id &&
                   address.scope == "template_component" &&
                   address.parameter == component_parameter;
        });
}

bool has_parameter_schema_channel(const MotionGraphicsInstanceManifest& manifest,
                                  std::string_view parameter_name,
                                  std::string_view field) {
    return std::any_of(
        manifest.parameter_schema_channels.begin(),
        manifest.parameter_schema_channels.end(),
        [&](const expr::ParameterAddress& address) {
            return address.owner_id == manifest.root_object_id &&
                   address.scope == "motion_graphics" &&
                   address.parameter ==
                       "parameter|" + expr::sanitize_alias(parameter_name) + "|" + std::string(field);
        });
}

std::string require_root_schema_string_value(const AnimationDocument& document,
                                             const StableId& root_object_id,
                                             std::string_view parameter_name,
                                             std::string_view field,
                                             const std::string& message) {
    return require_string_value(document,
                                {root_object_id,
                                 "motion_graphics",
                                 "parameter|" + expr::sanitize_alias(parameter_name) + "|" +
                                     std::string(field)},
                                message);
}

void assert_generic_motion_template_bridge() {
    AnimationDocument document("Generic Motion Template");

    MotionTemplate motion_template;
    motion_template.name = "MinimalTitle";
    motion_template.category = TemplateCategory::TitleCard;
    motion_template.duration = 4.0;
    motion_template.params.push_back({"title", ParamType::Text, "HELLO", 0.0, 0.0});
    motion_template.params.push_back({"line_color", ParamType::Color, "#FFFFFF", 0.0, 0.0});
    motion_template.params.push_back(
        {"layout_mode", ParamType::Text, "center", 0.0, 0.0, {"center", "left", "right"}});
    motion_template.params.back().choice_display_names = {"Centered", "Left Align", "Right Align"};
    motion_template.node_graph_serialized = "{line:draw_center_out,title:fade_in_up}";
    motion_template.set_param("layout_mode", "left");

    const auto descriptor = describe_motion_template(motion_template);
    require(descriptor.elements.size() == 2, "generic template should produce two elements");
    auto enriched_descriptor = descriptor;
    for (auto& element : enriched_descriptor.elements) {
        element.metadata["template_role"] = element.role;
        element.metadata["template_name"] = enriched_descriptor.template_name;
    }

    const auto manifest = require_ok(
        instantiate_motion_template(document, enriched_descriptor),
        "instantiate generic motion template");
    require(manifest.objects.size() == 2, "generic motion template object count mismatch");
    require(find_role(manifest, "title") != nullptr, "generic title role missing");
    require(has_parameter_channel(manifest, "title"),
            "generic motion template title parameter channel missing");
    require(has_parameter_channel(manifest, "line_color"),
            "generic motion template line_color parameter channel missing");
    require(has_parameter_component_channel(manifest, "line_color_r"),
            "generic motion template line_color_r component helper missing");
    require(has_parameter_component_channel(manifest, "line_color_a"),
            "generic motion template line_color_a component helper missing");
    require(has_parameter_schema_channel(manifest, "layout_mode", "display_name"),
            "generic motion template layout_mode display_name schema channel missing");
    require(has_parameter_schema_channel(manifest, "layout_mode", "choice|1"),
            "generic motion template layout_mode second choice schema channel missing");
    require(has_parameter_schema_channel(manifest, "layout_mode", "choice_display_name|1"),
            "generic motion template layout_mode second choice label schema channel missing");
    const auto* title_parameter = find_parameter_entry(manifest, "title");
    require(title_parameter != nullptr, "generic motion template title parameter summary missing");
    require(require_parameter_string_value(*title_parameter,
                                           "read generic title parameter summary") == "HELLO",
            "generic motion template title parameter summary mismatch");
    require_parameter_display_name(*title_parameter,
                                   "Title",
                                   "generic motion template title parameter display name");
    require_parameter_range(*title_parameter,
                            std::nullopt,
                            std::nullopt,
                            "generic motion template title parameter range");
    const auto* layout_mode_parameter = find_parameter_entry(manifest, "layout_mode");
    require(layout_mode_parameter != nullptr,
            "generic motion template layout_mode parameter summary missing");
    require(require_parameter_string_value(*layout_mode_parameter,
                                           "read generic layout_mode parameter summary") == "left",
            "generic motion template layout_mode parameter summary mismatch");
    require_parameter_display_name(*layout_mode_parameter,
                                   "Layout Mode",
                                   "generic motion template layout_mode parameter display name");
    require_parameter_choice_values(*layout_mode_parameter,
                                    {"center", "left", "right"},
                                    "generic motion template layout_mode choices");
    require_parameter_choice_display_names(*layout_mode_parameter,
                                           {"Centered", "Left Align", "Right Align"},
                                           "generic motion template layout_mode choice labels");
    const auto* line_color_parameter = find_parameter_entry(manifest, "line_color");
    require(line_color_parameter != nullptr,
            "generic motion template line_color parameter summary missing");
    require_parameter_rgba(*line_color_parameter,
                           1.0,
                           1.0,
                           1.0,
                           1.0,
                           "read generic line_color parameter summary");
    require_parameter_display_name(*line_color_parameter,
                                   "Line Color",
                                   "generic motion template line_color parameter display name");
    require(require_root_schema_string_value(document,
                                             manifest.root_object_id,
                                             "layout_mode",
                                             "display_name",
                                             "read root layout_mode display name") == "Layout Mode",
            "generic root layout_mode display name mismatch");
    require(require_root_schema_string_value(document,
                                             manifest.root_object_id,
                                             "layout_mode",
                                             "choice|1",
                                             "read root layout_mode second choice") == "left",
            "generic root layout_mode second choice mismatch");
    require(require_root_schema_string_value(document,
                                             manifest.root_object_id,
                                             "layout_mode",
                                             "choice_display_name|1",
                                             "read root layout_mode second choice label") ==
                "Left Align",
            "generic root layout_mode second choice label mismatch");

    const auto* title_entry = find_role(manifest, "title");
    require(title_entry != nullptr, "generic title entry missing");
    require_entry_metadata_value(*title_entry,
                                 "template_role",
                                 "title",
                                 "generic title manifest metadata template_role");
    require_entry_metadata_value(*title_entry,
                                 "template_name",
                                 "MinimalTitle",
                                 "generic title manifest metadata template_name");
    const auto& title_object =
        require_object(document, title_entry->object_id, "generic title object lookup");
    require_metadata_value(title_object,
                           "template_role",
                           "title",
                           "generic title metadata template_role");
    require_metadata_value(title_object,
                           "template_name",
                           "MinimalTitle",
                           "generic title metadata template_name");

    const auto inspected = require_ok(
        inspect_motion_template_instance(document, manifest.root_object_id),
        "inspect generic motion template");
    const auto* inspected_layout_mode_parameter = find_parameter_entry(inspected, "layout_mode");
    require(inspected_layout_mode_parameter != nullptr,
            "inspected generic motion template layout_mode parameter summary missing");
    require(require_parameter_string_value(*inspected_layout_mode_parameter,
                                           "read inspected generic layout_mode parameter summary") ==
                "left",
            "inspected generic motion template layout_mode parameter summary mismatch");
    require_parameter_choice_values(*inspected_layout_mode_parameter,
                                    {"center", "left", "right"},
                                    "inspected generic motion template layout_mode choices");
    require_parameter_choice_display_names(*inspected_layout_mode_parameter,
                                           {"Centered", "Left Align", "Right Align"},
                                           "inspected generic motion template layout_mode choice labels");
    require(has_parameter_schema_channel(inspected, "layout_mode", "choice_display_name|1"),
            "inspected generic motion template layout_mode second choice label schema channel missing");

    require_error(set_motion_template_parameter(document,
                                                manifest.root_object_id,
                                                "layout_mode",
                                                std::string("diagonal")),
                  StatusCode::InvalidArgument,
                  "allowed choice",
                  "reject invalid generic layout_mode choice");
    require(require_string_value(document,
                                 expr::ParameterAddress{
                                     manifest.root_object_id,
                                     "template",
                                     "layout_mode"},
                                 "read generic layout_mode after invalid choice") == "left",
            "generic layout_mode should remain unchanged after invalid choice");

    require_ok(set_motion_template_parameter(document,
                                             manifest.root_object_id,
                                             "layout_mode",
                                             std::string("Right Align")),
               "set generic layout_mode parameter from display label");
    const auto live_manifest = require_ok(
        inspect_motion_template_instance(document, manifest.root_object_id),
        "inspect live generic motion template");
    const auto* live_layout_mode_parameter = find_parameter_entry(live_manifest, "layout_mode");
    require(live_layout_mode_parameter != nullptr,
            "live generic motion template layout_mode parameter summary missing");
    require(require_parameter_string_value(*live_layout_mode_parameter,
                                           "read live generic layout_mode parameter summary") ==
                "right",
            "live generic motion template layout_mode parameter summary mismatch");
    require_parameter_choice_values(*live_layout_mode_parameter,
                                    {"center", "left", "right"},
                                    "live generic motion template layout_mode choices");
    require_parameter_choice_display_names(*live_layout_mode_parameter,
                                           {"Centered", "Left Align", "Right Align"},
                                           "live generic motion template layout_mode choice labels");
    require(has_parameter_schema_channel(live_manifest, "layout_mode", "choice_display_name|1"),
            "live generic motion template layout_mode second choice label schema channel missing");

    auto invalid_descriptor = enriched_descriptor;
    for (auto& parameter : invalid_descriptor.parameters) {
        if (parameter.name == "layout_mode") {
            parameter.default_value = std::string("diagonal");
        }
    }
    require_error(synchronize_motion_template_instance(document,
                                                       invalid_descriptor,
                                                       manifest.root_object_id),
                  StatusCode::InvalidArgument,
                  "allowed choice",
                  "reject synchronizing invalid generic layout_mode default");
    require(require_string_value(document,
                                 expr::ParameterAddress{
                                     manifest.root_object_id,
                                     "template",
                                     "layout_mode"},
                                 "read generic layout_mode after invalid synchronize") == "right",
            "generic layout_mode should remain unchanged after invalid synchronize");
}

void assert_invalid_choice_schema_rejected() {
    AnimationDocument document("Invalid Choice Schema");

    MotionTemplate motion_template;
    motion_template.name = "BrokenChoices";
    motion_template.category = TemplateCategory::TitleCard;
    motion_template.duration = 2.0;
    motion_template.params.push_back(
        {"layout_mode", ParamType::Text, "center", 0.0, 0.0, {"center", "left", "right"}});
    motion_template.set_param("layout_mode", "diagonal");
    motion_template.node_graph_serialized = "{title:fade_in}";

    require_error(instantiate_motion_template(document, describe_motion_template(motion_template)),
                  StatusCode::InvalidArgument,
                  "allowed choice",
                  "reject instantiating generic template with invalid current choice");
}

void assert_ambiguous_choice_label_schema_rejected() {
    AnimationDocument document("Ambiguous Choice Labels");

    MotionTemplate motion_template;
    motion_template.name = "AmbiguousChoiceLabels";
    motion_template.params.push_back(
        {"layout_mode", ParamType::Text, "fade_box", 0.0, 0.0, {"fade_box", "fade-box"}});
    motion_template.node_graph_serialized = "{title:fade_in}";

    require_error(instantiate_motion_template(document, describe_motion_template(motion_template)),
                  StatusCode::InvalidArgument,
                  "ambiguous choice label",
                  "reject instantiating generic template with ambiguous fallback choice labels");
}

void assert_choice_label_collision_schema_rejected() {
    AnimationDocument document("Choice Label Collision");

    MotionTemplate motion_template;
    motion_template.name = "ChoiceLabelCollision";
    motion_template.params.push_back({"layout_mode",
                                      ParamType::Text,
                                      "left",
                                      0.0,
                                      0.0,
                                      {"left", "right"},
                                      {"right", "Right"}});
    motion_template.node_graph_serialized = "{title:fade_in}";

    require_error(instantiate_motion_template(document, describe_motion_template(motion_template)),
                  StatusCode::InvalidArgument,
                  "collides with canonical choice",
                  "reject instantiating generic template with choice label colliding with a canonical choice");
}

void assert_choice_default_display_label_normalized() {
    AnimationDocument document("Choice Default Display Label");

    MotionTemplate motion_template;
    motion_template.name = "ChoiceDefaultDisplayLabel";
    motion_template.category = TemplateCategory::TitleCard;
    motion_template.duration = 2.0;
    motion_template.params.push_back({"layout_mode",
                                      ParamType::Text,
                                      "Right Align",
                                      0.0,
                                      0.0,
                                      {"center", "left", "right"},
                                      {"Centered", "Left Align", "Right Align"}});
    motion_template.node_graph_serialized = "{title:fade_in}";

    const auto manifest = require_ok(
        instantiate_motion_template(document, describe_motion_template(motion_template)),
        "instantiate generic template with choice default display label");
    const auto* layout_mode_parameter = find_parameter_entry(manifest, "layout_mode");
    require(layout_mode_parameter != nullptr,
            "choice default display label layout_mode parameter summary missing");
    require(require_parameter_string_value(*layout_mode_parameter,
                                           "read choice default display label layout_mode") ==
                "right",
            "choice default display label should normalize to canonical choice");
    require(require_string_value(document,
                                 expr::ParameterAddress{
                                     manifest.root_object_id,
                                     "template",
                                     "layout_mode"},
                                 "read root choice default display label layout_mode") == "right",
            "root choice default display label should store canonical choice");

    const auto inspected = require_ok(
        inspect_motion_template_instance(document, manifest.root_object_id),
        "inspect generic template with choice default display label");
    const auto* inspected_layout_mode_parameter = find_parameter_entry(inspected, "layout_mode");
    require(inspected_layout_mode_parameter != nullptr,
            "inspected choice default display label layout_mode parameter summary missing");
    require(require_parameter_string_value(*inspected_layout_mode_parameter,
                                           "read inspected choice default display label layout_mode") ==
                "right",
            "inspected choice default display label should remain canonical");
}

void assert_inspect_normalizes_legacy_choice_label_value() {
    AnimationDocument document("Inspect Legacy Choice Label");

    MotionTemplate motion_template;
    motion_template.name = "InspectLegacyChoiceLabel";
    motion_template.category = TemplateCategory::TitleCard;
    motion_template.duration = 2.0;
    motion_template.params.push_back({"layout_mode",
                                      ParamType::Text,
                                      "right",
                                      0.0,
                                      0.0,
                                      {"center", "left", "right"},
                                      {"Centered", "Left Align", "Right Align"}});
    motion_template.node_graph_serialized = "{title:fade_in}";

    const auto manifest = require_ok(
        instantiate_motion_template(document, describe_motion_template(motion_template)),
        "instantiate generic template for legacy choice label inspect");
    const expr::ParameterAddress layout_mode_address{
        manifest.root_object_id,
        "template",
        "layout_mode"};
    require_ok(document.object_model().set_static_value(layout_mode_address, std::string("Right Align")),
               "write legacy choice display label to root template parameter");
    require(require_string_value(document,
                                 layout_mode_address,
                                 "read raw legacy choice label from root template parameter") ==
                "Right Align",
            "legacy choice label fixture should keep raw stored display label");

    const auto inspected = require_ok(
        inspect_motion_template_instance(document, manifest.root_object_id),
        "inspect generic template with legacy choice display label");
    const auto* inspected_layout_mode_parameter = find_parameter_entry(inspected, "layout_mode");
    require(inspected_layout_mode_parameter != nullptr,
            "inspected legacy choice label layout_mode parameter summary missing");
    require(require_parameter_string_value(*inspected_layout_mode_parameter,
                                           "read inspected legacy choice label layout_mode") ==
                "right",
            "inspect should normalize legacy choice display label to canonical value");
}

void assert_invalid_color_schema_rejected() {
    AnimationDocument document("Invalid Color Schema");

    LowerThirdGenerator generator;
    auto descriptor = describe_lower_third(generator);
    for (auto& parameter : descriptor.parameters) {
        if (parameter.name == "bg_color") {
            parameter.default_value = std::vector<f64>{0.25, 0.5};
        }
    }

    require_error(instantiate_motion_template(document, descriptor),
                  StatusCode::InvalidArgument,
                  "3 or 4 components",
                  "reject instantiating lower third with malformed color default");
}

void assert_invalid_numeric_range_schema_rejected() {
    AnimationDocument document("Invalid Numeric Range Schema");

    LowerThirdGenerator generator;
    auto invalid_instantiate_descriptor = describe_lower_third(generator);
    for (auto& parameter : invalid_instantiate_descriptor.parameters) {
        if (parameter.name == "anim_duration") {
            parameter.min_value = 1.0;
            parameter.max_value = 0.5;
        }
    }

    require_error(instantiate_motion_template(document, invalid_instantiate_descriptor),
                  StatusCode::InvalidArgument,
                  "minimum exceeds maximum",
                  "reject instantiating lower third with inverted numeric range");

    const auto manifest = require_ok(
        instantiate_lower_third(document, generator),
        "instantiate lower third for invalid numeric synchronize");
    const expr::ParameterAddress anim_duration_address{
        manifest.root_object_id,
        "template",
        "anim_duration"};

    auto invalid_synchronize_descriptor = describe_lower_third(generator);
    for (auto& parameter : invalid_synchronize_descriptor.parameters) {
        if (parameter.name == "anim_duration") {
            parameter.min_value = 0.25;
            parameter.max_value = 1.0;
            parameter.default_value = f64(1.5);
        }
    }

    require_error(synchronize_motion_template_instance(document,
                                                       invalid_synchronize_descriptor,
                                                       manifest.root_object_id),
                  StatusCode::InvalidArgument,
                  "above maximum",
                  "reject synchronizing lower third with out-of-range numeric default");
    require(std::abs(require_numeric_value(document,
                                           anim_duration_address,
                                           "read anim_duration after invalid synchronize") - 0.8) < 1e-6,
            "lower third anim_duration should remain unchanged after invalid synchronize");
}

void assert_lower_third_bridge_lifecycle() {
    AnimationDocument document("Lower Third");

    LowerThirdGenerator generator;
    generator.name_text = "Alice";
    generator.title_text = "Producer";
    generator.style = LowerThirdStyle::FadeBox;
    generator.anim_duration = 1.0;

    const auto manifest = require_ok(
        instantiate_lower_third(document, generator),
        "instantiate lower third");
    const auto initial_descriptor = describe_lower_third(generator);
    require(manifest.template_name == "LowerThird", "unexpected lower third template name");
    require(manifest.objects.size() == 4, "lower third object count mismatch");
    require(has_parameter_channel(manifest, "name_text"),
            "lower third name_text parameter channel missing");
    require(has_parameter_channel(manifest, "title_text"),
            "lower third title_text parameter channel missing");
    require(has_parameter_channel(manifest, "anim_duration"),
            "lower third anim_duration parameter channel missing");
    require(has_parameter_component_channel(manifest, "bg_color_r"),
            "lower third bg_color_r component helper missing");
    require(has_parameter_component_channel(manifest, "bg_color_a"),
            "lower third bg_color_a component helper missing");
    const auto* initial_name_parameter_entry = find_parameter_entry(manifest, "name_text");
    require(initial_name_parameter_entry != nullptr,
            "initial lower third name_text parameter summary missing");
    require(require_parameter_string_value(*initial_name_parameter_entry,
                                           "read initial name_text parameter summary") == "Alice",
            "initial lower third name_text parameter summary mismatch");
    const auto* initial_anim_duration_entry = find_parameter_entry(manifest, "anim_duration");
    require(initial_anim_duration_entry != nullptr,
            "initial lower third anim_duration parameter summary missing");
    require(std::abs(require_parameter_numeric_value(*initial_anim_duration_entry,
                                                     "read initial anim_duration parameter summary") -
                     1.0) < 1e-6,
            "initial lower third anim_duration parameter summary mismatch");
    require_parameter_display_name(*initial_anim_duration_entry,
                                   "Animation Duration",
                                   "initial lower third anim_duration display name");
    require_parameter_range(*initial_anim_duration_entry,
                            0.0,
                            std::nullopt,
                            "initial lower third anim_duration range");
    const auto* initial_style_entry = find_parameter_entry(manifest, "style");
    require(initial_style_entry != nullptr, "initial lower third style parameter summary missing");
    require(require_parameter_string_value(*initial_style_entry,
                                           "read initial style parameter summary") == "fade_box",
            "initial lower third style parameter summary mismatch");
    require_parameter_choice_values(*initial_style_entry,
                                    {"slide_bar", "fade_box", "minimal_line", "bold_block"},
                                    "initial lower third style choices");
    require_parameter_choice_display_names(*initial_style_entry,
                                           {"Slide Bar", "Fade Box", "Minimal Line", "Bold Block"},
                                           "initial lower third style choice labels");

    const auto* name_entry = find_role(manifest, "name");
    require(name_entry != nullptr, "name role missing from lower third manifest");
    const expr::ParameterAddress initial_name_parameter{
        manifest.root_object_id,
        "template",
        "name_text"};
    require(require_string_value(document, initial_name_parameter, "read name_text parameter") == "Alice",
            "initial lower third name_text parameter mismatch");

    const expr::ParameterAddress name_text_address{name_entry->object_id, "properties", "text"};
    require(require_string_value(document, name_text_address, "read name text") == "Alice",
            "initial lower third name text mismatch");

    const auto inspected = require_ok(
        inspect_motion_template_instance(document, manifest.root_object_id),
        "inspect lower third");
    require(inspected.objects.size() == 4, "inspected lower third object count mismatch");
    const auto* inspected_name = find_role(inspected, "name");
    require(inspected_name != nullptr, "inspected lower third name role missing");
    const auto* inspected_name_parameter = find_parameter_entry(inspected, "name_text");
    require(inspected_name_parameter != nullptr,
            "inspected lower third name_text parameter summary missing");
    require(require_parameter_string_value(*inspected_name_parameter,
                                           "read inspected name_text parameter summary") == "Alice",
            "inspected lower third name_text parameter summary mismatch");
    require_entry_metadata_missing(*inspected_name,
                                   "binding",
                                   "inspected lower third name metadata before synchronize");

    auto descriptor = describe_lower_third(generator);
    for (auto& parameter : descriptor.parameters) {
        if (parameter.name == "name_text") {
            parameter.default_value = std::string("Bob");
        }
        if (parameter.name == "anim_duration") {
            parameter.default_value = f64(2.0);
            parameter.display_name = "Reveal Duration";
            parameter.min_value = 0.25;
            parameter.max_value = 12.0;
        }
    }
    for (auto& object : descriptor.elements) {
        if (object.role == "name") {
            object.metadata["binding"] = "headline";
            object.metadata["tracking"] = "tight";
        } else if (object.role == "title") {
            object.metadata["binding"] = "subtitle";
        }
    }
    descriptor.duration = 2.0;
    descriptor.elements.erase(
        std::remove_if(descriptor.elements.begin(),
                       descriptor.elements.end(),
                       [](const MotionGraphicsObjectDescriptor& object) {
                           return object.role == "accent";
                       }),
        descriptor.elements.end());

    const auto synchronized = require_ok(
        synchronize_motion_template_instance(document, descriptor, manifest.root_object_id),
        "synchronize lower third");
    require(synchronized.objects.size() == 3, "lower third synchronize should remove accent");
    require(find_role(synchronized, "accent") == nullptr, "accent role should be removed");
    require(std::abs(synchronized.duration - 2.0) < 1e-6, "synchronized duration mismatch");
    require(has_parameter_channel(synchronized, "name_text"),
            "synchronized lower third name_text parameter channel missing");
    const auto* synchronized_name_parameter_entry = find_parameter_entry(synchronized, "name_text");
    require(synchronized_name_parameter_entry != nullptr,
            "synchronized lower third name_text parameter summary missing");
    require(require_parameter_string_value(*synchronized_name_parameter_entry,
                                           "read synchronized name_text parameter summary") == "Bob",
            "synchronized lower third name_text parameter summary mismatch");
    const auto* synchronized_anim_duration_entry = find_parameter_entry(synchronized, "anim_duration");
    require(synchronized_anim_duration_entry != nullptr,
            "synchronized lower third anim_duration parameter summary missing");
    require(std::abs(require_parameter_numeric_value(*synchronized_anim_duration_entry,
                                                     "read synchronized anim_duration parameter summary") -
                     2.0) < 1e-6,
            "synchronized lower third anim_duration parameter summary mismatch");
    require_parameter_display_name(*synchronized_anim_duration_entry,
                                   "Reveal Duration",
                                   "synchronized lower third anim_duration display name");
    require_parameter_range(*synchronized_anim_duration_entry,
                            0.25,
                            12.0,
                            "synchronized lower third anim_duration range");
    const auto* synchronized_style_entry = find_parameter_entry(synchronized, "style");
    require(synchronized_style_entry != nullptr,
            "synchronized lower third style parameter summary missing");
    require(require_parameter_string_value(*synchronized_style_entry,
                                           "read synchronized style parameter summary") ==
                "fade_box",
            "synchronized lower third style parameter summary mismatch");
    require_parameter_choice_values(*synchronized_style_entry,
                                    {"slide_bar", "fade_box", "minimal_line", "bold_block"},
                                    "synchronized lower third style choices");
    require_parameter_choice_display_names(*synchronized_style_entry,
                                           {"Slide Bar", "Fade Box", "Minimal Line", "Bold Block"},
                                           "synchronized lower third style choice labels");

    const auto* synchronized_name = find_role(synchronized, "name");
    require(synchronized_name != nullptr, "synchronized name role missing");
    const auto* synchronized_name_text_channel =
        find_entry_channel(*synchronized_name, "properties", "text");
    require(synchronized_name_text_channel != nullptr,
            "synchronized name text channel summary missing");
    require_entry_metadata_value(*synchronized_name,
                                 "binding",
                                 "headline",
                                 "synchronized name manifest metadata binding");
    require_entry_metadata_value(*synchronized_name,
                                 "tracking",
                                 "tight",
                                 "synchronized name manifest metadata tracking");
    const expr::ParameterAddress synchronized_name_parameter{
        synchronized.root_object_id,
        "template",
        "name_text"};
    require(require_string_value(document,
                                 synchronized_name_parameter,
                                 "read synchronized name_text parameter") == "Bob",
            "synchronized lower third name_text parameter mismatch");
    const expr::ParameterAddress synchronized_anim_duration{
        synchronized.root_object_id,
        "template",
        "anim_duration"};
    require(std::abs(require_numeric_value(document,
                                           synchronized_anim_duration,
                                           "read synchronized anim_duration parameter") - 2.0) < 1e-6,
            "synchronized lower third anim_duration parameter mismatch");
    require(require_channel_string_value(*synchronized_name_text_channel,
                                         "read synchronized name channel summary text") == "Bob",
            "synchronized name text channel summary mismatch");
    require(synchronized_name_text_channel->source_kind.has_value() &&
                *synchronized_name_text_channel->source_kind == "template_parameter",
            "synchronized name text channel source kind mismatch");
    require(synchronized_name_text_channel->source_parameter.has_value() &&
                *synchronized_name_text_channel->source_parameter == "name_text",
            "synchronized name text channel source parameter mismatch");
    require(synchronized_name_text_channel->expression_text.empty(),
            "synchronized name text channel should stay static");
    require(!synchronized_name_text_channel->expression_enabled,
            "synchronized name text channel expression should stay disabled");
    const expr::ParameterAddress synchronized_text_address{
        synchronized_name->object_id,
        "properties",
        "text"};
    require(require_string_value(document, synchronized_text_address, "read synchronized name text") == "Bob",
            "synchronized lower third name text mismatch");

    const auto& synchronized_name_object =
        require_object(document, synchronized_name->object_id, "synchronized name object lookup");
    require_metadata_value(synchronized_name_object,
                           "binding",
                           "headline",
                           "synchronized name metadata binding");
    require_metadata_value(synchronized_name_object,
                           "tracking",
                           "tight",
                           "synchronized name metadata tracking");

    require_error(set_motion_template_parameter(document,
                                                synchronized.root_object_id,
                                                "anim_duration",
                                                f64(0.1)),
                  StatusCode::InvalidArgument,
                  "below minimum",
                  "reject lower third anim_duration below schema minimum");
    require(std::abs(require_numeric_value(document,
                                           synchronized_anim_duration,
                                           "read synchronized anim_duration after invalid range") - 2.0) <
                1e-6,
            "lower third anim_duration should remain unchanged after invalid range");

    auto updated_descriptor = descriptor;
    for (auto& object : updated_descriptor.elements) {
        if (object.role == "name") {
            object.metadata["binding"] = "display";
            object.metadata.erase("tracking");
            object.metadata["layout"] = "stacked";
        }
    }

    const auto updated = require_ok(
        synchronize_motion_template_instance(document, updated_descriptor, manifest.root_object_id),
        "update lower third metadata");
    const auto* updated_name = find_role(updated, "name");
    require(updated_name != nullptr, "updated name role missing");
    const auto* updated_background = find_role(updated, "background");
    require(updated_background != nullptr, "updated background role missing");
    require_entry_metadata_value(*updated_name,
                                 "binding",
                                 "display",
                                 "updated name manifest metadata binding");
    require_entry_metadata_value(*updated_name,
                                 "layout",
                                 "stacked",
                                 "updated name manifest metadata layout");
    require_entry_metadata_missing(*updated_name,
                                   "tracking",
                                   "updated name manifest metadata tracking cleanup");
    const auto& updated_name_object =
        require_object(document, updated_name->object_id, "updated name object lookup");
    require_metadata_value(updated_name_object,
                           "binding",
                           "display",
                           "updated name metadata binding");
    require_metadata_value(updated_name_object,
                           "layout",
                           "stacked",
                           "updated name metadata layout");
    require_metadata_missing(updated_name_object,
                             "tracking",
                             "updated name metadata tracking cleanup");

    const auto live_anim_duration_status = set_motion_template_parameter(document,
                                                                         updated.root_object_id,
                                                                         "anim_duration",
                                                                         i32(4));
    if (!live_anim_duration_status.ok()) {
        fail("set live anim_duration parameter: " + live_anim_duration_status.error().to_string());
    }
    const auto live_bg_color_status = set_motion_template_parameter(document,
                                                                    updated.root_object_id,
                                                                    "bg_color",
                                                                    std::vector<f64>{0.25, 0.5, 0.75, 0.6});
    if (!live_bg_color_status.ok()) {
        fail("set live bg_color parameter: " + live_bg_color_status.error().to_string());
    }
    const auto live_name_text_status = set_motion_template_parameter(document,
                                                                     updated.root_object_id,
                                                                     "name_text",
                                                                     std::string("Charlie"));
    if (!live_name_text_status.ok()) {
        fail("set live name_text parameter: " + live_name_text_status.error().to_string());
    }
    const auto live_style_status = set_motion_template_parameter(document,
                                                                 updated.root_object_id,
                                                                 "style",
                                                                 std::string("Bold Block"));
    if (!live_style_status.ok()) {
        fail("set live style parameter from display label: " +
             live_style_status.error().to_string());
    }

    require(require_string_value(document,
                                 synchronized_name_parameter,
                                 "read live name_text parameter") == "Charlie",
            "live name_text parameter mismatch");
    require(require_string_value(document,
                                 synchronized_text_address,
                                 "read live name text before evaluate") == "Charlie",
            "live name text should update immediately");
    const expr::ParameterAddress synchronized_style_parameter{
        updated.root_object_id,
        "template",
        "style"};
    require(require_string_value(document,
                                 synchronized_style_parameter,
                                 "read live style parameter") == "bold_block",
            "live style parameter should normalize display label to canonical choice");

    const auto evaluate_live_status = document.object_model().evaluate(EvaluationOptions{});
    if (!evaluate_live_status.ok()) {
        fail("evaluate live motion graphics template updates: " +
             evaluate_live_status.error().to_string());
    }

    const expr::ParameterAddress live_anim_duration{
        updated.root_object_id,
        "template",
        "anim_duration"};
    require(std::abs(require_numeric_value(document,
                                           live_anim_duration,
                                           "read live anim_duration parameter") - 4.0) < 1e-6,
            "live anim_duration parameter mismatch");

    const expr::ParameterAddress live_root_duration{
        updated.root_object_id,
        "motion_graphics",
        "duration"};
    require(std::abs(require_numeric_value(document,
                                           live_root_duration,
                                           "read live root duration") - 4.0) < 1e-6,
            "live root duration mismatch");

    const expr::ParameterAddress live_name_delay{
        updated_name->object_id,
        "animation.0",
        "delay"};
    require(std::abs(require_numeric_value(document,
                                           live_name_delay,
                                           "read live name animation delay") - 1.2) < 1e-6,
            "live name animation delay mismatch");

    const expr::ParameterAddress live_background_r{
        updated_background->object_id,
        "properties",
        "color_r"};
    require(std::abs(require_numeric_value(document,
                                           live_background_r,
                                           "read live background color_r") - 0.25) < 1e-6,
            "live background color_r mismatch");

    const expr::ParameterAddress live_background_a{
        updated_background->object_id,
        "properties",
        "color_a"};
    require(std::abs(require_numeric_value(document,
                                           live_background_a,
                                           "read live background color_a") - 0.6) < 1e-6,
            "live background color_a mismatch");
    require(require_string_value(document,
                                 synchronized_text_address,
                                 "read live name text after evaluate") == "Charlie",
            "live name text mismatch after evaluate");

    require_error(set_motion_template_parameter(document,
                                                updated.root_object_id,
                                                "bg_color",
                                                std::vector<f64>{0.9, 0.1}),
                  StatusCode::InvalidArgument,
                  "3 or 4 components",
                  "reject malformed live bg_color write");
    require(std::abs(require_numeric_value(document,
                                           live_background_r,
                                           "read live background color_r after invalid write") - 0.25) <
                1e-6,
            "live background color_r should remain unchanged after invalid write");
    require(std::abs(require_numeric_value(document,
                                           live_background_a,
                                           "read live background color_a after invalid write") - 0.6) <
                1e-6,
            "live background color_a should remain unchanged after invalid write");

    const auto live_manifest = require_ok(
        inspect_motion_template_instance(document, updated.root_object_id),
        "inspect lower third after live parameter update");
    require(std::abs(live_manifest.duration - 4.0) < 1e-6,
            "live manifest duration mismatch");
    const auto* live_name_parameter_entry = find_parameter_entry(live_manifest, "name_text");
    require(live_name_parameter_entry != nullptr,
            "live lower third name_text parameter summary missing");
    require(require_parameter_string_value(*live_name_parameter_entry,
                                           "read live name_text parameter summary") == "Charlie",
            "live lower third name_text parameter summary mismatch");
    const auto* live_anim_duration_entry = find_parameter_entry(live_manifest, "anim_duration");
    require(live_anim_duration_entry != nullptr,
            "live lower third anim_duration parameter summary missing");
    require(std::abs(require_parameter_numeric_value(*live_anim_duration_entry,
                                                     "read live anim_duration parameter summary") -
                     4.0) < 1e-6,
            "live lower third anim_duration parameter summary mismatch");
    require_parameter_value_type(*live_anim_duration_entry,
                                 expr::ParamType::Double,
                                 "live lower third anim_duration value type");
    require_parameter_display_name(*live_anim_duration_entry,
                                   "Reveal Duration",
                                   "live lower third anim_duration display name");
    require_parameter_range(*live_anim_duration_entry,
                            0.25,
                            12.0,
                            "live lower third anim_duration range");
    const auto* live_bg_color_entry = find_parameter_entry(live_manifest, "bg_color");
    require(live_bg_color_entry != nullptr, "live lower third bg_color parameter summary missing");
    require_parameter_rgba(*live_bg_color_entry,
                           0.25,
                           0.5,
                           0.75,
                           0.6,
                           "read live bg_color parameter summary");
    require(has_parameter_component_channel(live_manifest, "bg_color_r"),
            "live lower third bg_color_r component helper missing");
    require(has_parameter_component_channel(live_manifest, "bg_color_a"),
            "live lower third bg_color_a component helper missing");
    const auto* live_style_entry = find_parameter_entry(live_manifest, "style");
    require(live_style_entry != nullptr, "live lower third style parameter summary missing");
    require(require_parameter_string_value(*live_style_entry,
                                           "read live style parameter summary") == "bold_block",
            "live lower third style parameter summary mismatch");
    require_parameter_choice_values(*live_style_entry,
                                    {"slide_bar", "fade_box", "minimal_line", "bold_block"},
                                    "live lower third style choices");
    require_parameter_choice_display_names(*live_style_entry,
                                           {"Slide Bar", "Fade Box", "Minimal Line", "Bold Block"},
                                           "live lower third style choice labels");
    const auto* live_name = find_role(live_manifest, "name");
    require(live_name != nullptr, "live lower third name role missing");
    const auto* live_background = find_role(live_manifest, "background");
    require(live_background != nullptr, "live lower third background role missing");
    require_entry_metadata_value(*live_name,
                                 "binding",
                                 "display",
                                 "live name manifest metadata binding");
    require_entry_metadata_value(*live_name,
                                 "layout",
                                 "stacked",
                                 "live name manifest metadata layout");
    require_entry_metadata_missing(*live_name,
                                   "tracking",
                                   "live name manifest metadata tracking cleanup");
    const auto* live_name_text_channel = find_entry_channel(*live_name, "properties", "text");
    require(live_name_text_channel != nullptr, "live name text channel summary missing");
    require(require_channel_string_value(*live_name_text_channel,
                                         "read live name channel summary text") == "Charlie",
            "live name text channel summary mismatch");
    require(live_name_text_channel->source_kind.has_value() &&
                *live_name_text_channel->source_kind == "template_parameter",
            "live name text channel source kind mismatch");
    require(live_name_text_channel->source_parameter.has_value() &&
                *live_name_text_channel->source_parameter == "name_text",
            "live name text channel source parameter mismatch");
    require(live_name_text_channel->expression_text.empty(),
            "live name text channel should stay static");
    require(!live_name_text_channel->expression_enabled,
            "live name text channel expression should stay disabled");
    const auto* live_name_delay_channel = find_entry_channel(*live_name, "animation.0", "delay");
    require(live_name_delay_channel != nullptr, "live name delay channel summary missing");
    require(std::abs(require_channel_numeric_value(*live_name_delay_channel,
                                                   "read live name delay channel summary") -
                     1.2) < 1e-6,
            "live name delay channel summary mismatch");
    require(live_name_delay_channel->expression_enabled,
            "live name delay channel expression should stay enabled");
    require(live_name_delay_channel->expression_text == "(mg_param_anim_duration * 0.3)",
            "live name delay channel expression text mismatch");
    require(!live_name_delay_channel->source_kind.has_value(),
            "live name delay channel should not use static binding metadata");
    const auto* live_background_r_channel =
        find_entry_channel(*live_background, "properties", "color_r");
    require(live_background_r_channel != nullptr,
            "live background color_r channel summary missing");
    require(std::abs(require_channel_numeric_value(*live_background_r_channel,
                                                   "read live background color_r summary") -
                     0.25) < 1e-6,
            "live background color_r channel summary mismatch");
    require(live_background_r_channel->expression_enabled,
            "live background color_r expression should stay enabled");
    require(live_background_r_channel->expression_text == "mg_param_bg_color_r",
            "live background color_r expression text mismatch");
    require(!live_background_r_channel->source_kind.has_value(),
            "live background color_r should not use static binding metadata");
}

void assert_synchronize_preserves_live_parameter_values_against_updated_schema() {
    AnimationDocument document("Lower Third Synchronize Preserve");

    LowerThirdGenerator generator;
    generator.name_text = "Alpha";
    generator.title_text = "Director";
    generator.style = LowerThirdStyle::FadeBox;
    generator.anim_duration = 1.0;

    const auto manifest = require_ok(
        instantiate_lower_third(document, generator),
        "instantiate lower third for synchronize preserve");

    require_ok(set_motion_template_parameter(document,
                                             manifest.root_object_id,
                                             "name_text",
                                             std::string("Charlie")),
               "set live lower third name_text before synchronize");
    require_ok(set_motion_template_parameter(document,
                                             manifest.root_object_id,
                                             "anim_duration",
                                             f64(3.5)),
               "set live lower third anim_duration before synchronize");
    require_ok(set_motion_template_parameter(document,
                                             manifest.root_object_id,
                                             "style",
                                             std::string("Bold Block")),
               "set live lower third style before synchronize with display label");

    auto preserve_descriptor = describe_lower_third(generator);
    for (auto& parameter : preserve_descriptor.parameters) {
        if (parameter.name == "name_text") {
            parameter.default_value = std::string("Reset Name");
        } else if (parameter.name == "anim_duration") {
            parameter.default_value = f64(1.25);
            parameter.display_name = "Reveal Duration";
            parameter.min_value = 0.25;
            parameter.max_value = 4.0;
        } else if (parameter.name == "style") {
            parameter.default_value = std::string("fade_box");
        }
    }

    const auto preserved = require_ok(
        synchronize_motion_template_instance(document, preserve_descriptor, manifest.root_object_id),
        "synchronize lower third while preserving valid live parameters");
    const auto* preserved_name_entry = find_parameter_entry(preserved, "name_text");
    require(preserved_name_entry != nullptr,
            "preserved lower third name_text parameter summary missing");
    require(require_parameter_string_value(*preserved_name_entry,
                                           "read preserved lower third name_text summary") ==
                "Charlie",
            "synchronize should preserve valid live name_text");
    const auto* preserved_anim_duration_entry = find_parameter_entry(preserved, "anim_duration");
    require(preserved_anim_duration_entry != nullptr,
            "preserved lower third anim_duration parameter summary missing");
    require(std::abs(require_parameter_numeric_value(*preserved_anim_duration_entry,
                                                     "read preserved lower third anim_duration summary") -
                     3.5) < 1e-6,
            "synchronize should preserve valid live anim_duration");
    require_parameter_display_name(*preserved_anim_duration_entry,
                                   "Reveal Duration",
                                   "preserved lower third anim_duration display name");
    const auto* preserved_style_entry = find_parameter_entry(preserved, "style");
    require(preserved_style_entry != nullptr,
            "preserved lower third style parameter summary missing");
    require(require_parameter_string_value(*preserved_style_entry,
                                           "read preserved lower third style summary") ==
                "bold_block",
            "synchronize should preserve canonicalized live style");

    auto rebase_descriptor = preserve_descriptor;
    for (auto& parameter : rebase_descriptor.parameters) {
        if (parameter.name == "anim_duration") {
            parameter.default_value = f64(1.5);
            parameter.max_value = 2.0;
        } else if (parameter.name == "style") {
            parameter.default_value = std::string("fade_box");
            parameter.choice_values = {"slide_bar", "fade_box"};
            parameter.choice_display_names = {"Slide Bar", "Fade Box"};
        }
    }

    const auto rebased = require_ok(
        synchronize_motion_template_instance(document, rebase_descriptor, manifest.root_object_id),
        "synchronize lower third while rebasing invalid live parameters");
    const auto* rebased_name_entry = find_parameter_entry(rebased, "name_text");
    require(rebased_name_entry != nullptr,
            "rebased lower third name_text parameter summary missing");
    require(require_parameter_string_value(*rebased_name_entry,
                                           "read rebased lower third name_text summary") ==
                "Charlie",
            "rebased synchronize should preserve unaffected live name_text");
    const auto* rebased_anim_duration_entry = find_parameter_entry(rebased, "anim_duration");
    require(rebased_anim_duration_entry != nullptr,
            "rebased lower third anim_duration parameter summary missing");
    require(std::abs(require_parameter_numeric_value(*rebased_anim_duration_entry,
                                                     "read rebased lower third anim_duration summary") -
                     1.5) < 1e-6,
            "rebased synchronize should fall back anim_duration to descriptor default");
    require_parameter_range(*rebased_anim_duration_entry,
                            0.25,
                            2.0,
                            "rebased lower third anim_duration range");
    const auto* rebased_style_entry = find_parameter_entry(rebased, "style");
    require(rebased_style_entry != nullptr,
            "rebased lower third style parameter summary missing");
    require(require_parameter_string_value(*rebased_style_entry,
                                           "read rebased lower third style summary") ==
                "fade_box",
            "rebased synchronize should fall back style to descriptor default");
    require_parameter_choice_values(*rebased_style_entry,
                                    {"slide_bar", "fade_box"},
                                    "rebased lower third style choices");
    require_parameter_choice_display_names(*rebased_style_entry,
                                           {"Slide Bar", "Fade Box"},
                                           "rebased lower third style labels");

    const expr::ParameterAddress name_text_address{
        manifest.root_object_id,
        "template",
        "name_text"};
    require(require_string_value(document,
                                 name_text_address,
                                 "read rebased lower third name_text parameter") == "Charlie",
            "rebased synchronize should keep live root name_text");
    const expr::ParameterAddress anim_duration_address{
        manifest.root_object_id,
        "template",
        "anim_duration"};
    require(std::abs(require_numeric_value(document,
                                           anim_duration_address,
                                           "read rebased lower third anim_duration parameter") -
                     1.5) < 1e-6,
            "rebased synchronize should write fallback root anim_duration");
    const expr::ParameterAddress style_address{
        manifest.root_object_id,
        "template",
        "style"};
    require(require_string_value(document,
                                 style_address,
                                 "read rebased lower third style parameter") == "fade_box",
            "rebased synchronize should write fallback root style");
}

void assert_title_card_choice_schema() {
    AnimationDocument document("Title Card");

    TitleCardGenerator generator;
    generator.title = "Direction 09";
    generator.subtitle = "Choice Schema";
    generator.background_style = BackgroundStyle::Gradient;

    const auto manifest = require_ok(
        instantiate_title_card(document, generator),
        "instantiate title card");
    const auto* initial_background_style_entry = find_parameter_entry(manifest, "background_style");
    require(initial_background_style_entry != nullptr,
            "initial title card background_style parameter summary missing");
    require(require_parameter_string_value(*initial_background_style_entry,
                                           "read initial title card background_style summary") ==
                "gradient",
            "initial title card background_style parameter summary mismatch");
    require_parameter_choice_values(*initial_background_style_entry,
                                    {"solid", "gradient", "blur"},
                                    "initial title card background_style choices");
    require_parameter_choice_display_names(*initial_background_style_entry,
                                           {"Solid", "Gradient", "Blur"},
                                           "initial title card background_style choice labels");

    const auto inspected = require_ok(
        inspect_motion_template_instance(document, manifest.root_object_id),
        "inspect title card");
    const auto* inspected_background_style_entry = find_parameter_entry(inspected, "background_style");
    require(inspected_background_style_entry != nullptr,
            "inspected title card background_style parameter summary missing");
    require(require_parameter_string_value(*inspected_background_style_entry,
                                           "read inspected title card background_style summary") ==
                "gradient",
            "inspected title card background_style parameter summary mismatch");
    require_parameter_choice_values(*inspected_background_style_entry,
                                    {"solid", "gradient", "blur"},
                                    "inspected title card background_style choices");
    require_parameter_choice_display_names(*inspected_background_style_entry,
                                           {"Solid", "Gradient", "Blur"},
                                           "inspected title card background_style choice labels");

    require_ok(set_motion_template_parameter(document,
                                             manifest.root_object_id,
                                             "background_style",
                                             std::string("blur")),
               "set title card background_style");
    const auto live_manifest = require_ok(
        inspect_motion_template_instance(document, manifest.root_object_id),
        "inspect live title card");
    const auto* live_background_style_entry = find_parameter_entry(live_manifest, "background_style");
    require(live_background_style_entry != nullptr,
            "live title card background_style parameter summary missing");
    require(require_parameter_string_value(*live_background_style_entry,
                                           "read live title card background_style summary") ==
                "blur",
            "live title card background_style parameter summary mismatch");
    require_parameter_choice_values(*live_background_style_entry,
                                    {"solid", "gradient", "blur"},
                                    "live title card background_style choices");
    require_parameter_choice_display_names(*live_background_style_entry,
                                           {"Solid", "Gradient", "Blur"},
                                           "live title card background_style choice labels");
}

} // namespace

int main() {
    assert_generic_motion_template_bridge();
    assert_invalid_choice_schema_rejected();
    assert_ambiguous_choice_label_schema_rejected();
    assert_choice_label_collision_schema_rejected();
    assert_choice_default_display_label_normalized();
    assert_inspect_normalizes_legacy_choice_label_value();
    assert_invalid_color_schema_rejected();
    assert_invalid_numeric_range_schema_rejected();
    assert_lower_third_bridge_lifecycle();
    assert_synchronize_preserves_live_parameter_values_against_updated_schema();
    assert_title_card_choice_schema();
    return 0;
}
