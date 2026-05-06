#include "hola/node/node_registry.h"

#include <algorithm>
#include <cctype>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace hola {
namespace {

struct BuiltinNodeSpec {
    NodeTypeInfo info;
    std::vector<InputDef> node_inputs;
};

std::string to_lower(std::string_view value) {
    std::string lowered;
    lowered.reserve(value.size());
    for (const unsigned char ch : value) {
        lowered.push_back(static_cast<char>(std::tolower(ch)));
    }
    return lowered;
}

bool contains_case_insensitive(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) {
        return true;
    }
    return to_lower(haystack).find(to_lower(needle)) != std::string::npos;
}

NodeTypeInfo::PortDef image_input_port(std::string name,
                                       std::string display_name,
                                       bool required = true) {
    return NodeTypeInfo::PortDef{
        std::move(name),
        std::move(display_name),
        NodeTypeInfo::PortDef::DataType::Image,
        required,
        {},
    };
}

NodeTypeInfo::PortDef image_output_port(std::string name = "output",
                                        std::string display_name = "Output") {
    return NodeTypeInfo::PortDef{
        std::move(name),
        std::move(display_name),
        NodeTypeInfo::PortDef::DataType::Image,
        true,
        {},
    };
}

NodeTypeInfo::ParamDef float_param(std::string name,
                                   std::string display_name,
                                   f64 default_value,
                                   f64 min_value,
                                   f64 max_value) {
    NodeTypeInfo::ParamDef def;
    def.name = std::move(name);
    def.display_name = std::move(display_name);
    def.type = expr::ParamType::Float;
    def.default_value = std::to_string(default_value);
    def.min_val = min_value;
    def.max_val = max_value;
    def.has_range = true;
    return def;
}

NodeTypeInfo::ParamDef int_param(std::string name,
                                 std::string display_name,
                                 i32 default_value,
                                 f64 min_value,
                                 f64 max_value) {
    NodeTypeInfo::ParamDef def;
    def.name = std::move(name);
    def.display_name = std::move(display_name);
    def.type = expr::ParamType::Int;
    def.default_value = std::to_string(default_value);
    def.min_val = min_value;
    def.max_val = max_value;
    def.has_range = true;
    return def;
}

NodeTypeInfo::ParamDef bool_param(std::string name,
                                  std::string display_name,
                                  bool default_value) {
    NodeTypeInfo::ParamDef def;
    def.name = std::move(name);
    def.display_name = std::move(display_name);
    def.type = expr::ParamType::Bool;
    def.default_value = default_value ? "true" : "false";
    return def;
}

InputDef float_input(std::string id,
                     std::string name,
                     f32 default_value,
                     bool keyframable = true) {
    return InputDef{
        std::move(id),
        std::move(name),
        ValueType::Float,
        NodeValue(ValueType::Float, default_value),
        false,
        keyframable,
        false,
    };
}

InputDef int_input(std::string id,
                   std::string name,
                   i32 default_value,
                   bool keyframable = true) {
    return InputDef{
        std::move(id),
        std::move(name),
        ValueType::Int,
        NodeValue(ValueType::Int, default_value),
        false,
        keyframable,
        false,
    };
}

InputDef bool_input(std::string id,
                    std::string name,
                    bool default_value,
                    bool keyframable = false) {
    return InputDef{
        std::move(id),
        std::move(name),
        ValueType::Bool,
        NodeValue(ValueType::Bool, default_value),
        false,
        keyframable,
        false,
    };
}

InputDef image_input(std::string id, std::string name, bool required = false) {
    (void)required;
    return InputDef{
        std::move(id),
        std::move(name),
        ValueType::Texture,
        NodeValue(),
        false,
        false,
        true,
    };
}

class BuiltinNode final : public Node {
public:
    explicit BuiltinNode(std::shared_ptr<const BuiltinNodeSpec> spec)
        : spec_(std::move(spec)) {
        for (const auto& input : spec_->node_inputs) {
            add_input(input);
        }
    }

    std::string id() const override { return spec_->info.type_id; }
    std::string name() const override { return spec_->info.display_name; }
    std::string category() const override { return spec_->info.category; }

    NodePtr copy() const override {
        auto clone = std::make_shared<BuiltinNode>(spec_);
        clone->set_enabled(is_enabled());
        for (const auto& input : inputs()) {
            const NodeValue value = get_value(input.id);
            if (!value.is_null()) {
                clone->set_value(input.id, value);
            }
        }
        return clone;
    }

private:
    std::shared_ptr<const BuiltinNodeSpec> spec_;
};

std::shared_ptr<BuiltinNodeSpec> make_source_solid_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "source.solid";
    spec->info.display_name = "Solid";
    spec->info.category = "Source";
    spec->info.description = "Generates a solid RGBA frame.";
    spec->info.tags = {"source", "solid", "generator", "color"};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("color_r", "Color R", 1.0, 0.0, 1.0),
        float_param("color_g", "Color G", 1.0, 0.0, 1.0),
        float_param("color_b", "Color B", 1.0, 0.0, 1.0),
        float_param("color_a", "Color A", 1.0, 0.0, 1.0),
        int_param("width", "Width", 0, 0, 16384),
        int_param("height", "Height", 0, 0, 16384),
    };
    spec->node_inputs = {
        float_input("color_r", "Color R", 1.0f),
        float_input("color_g", "Color G", 1.0f),
        float_input("color_b", "Color B", 1.0f),
        float_input("color_a", "Color A", 1.0f),
        int_input("width", "Width", 0, false),
        int_input("height", "Height", 0, false),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_source_gradient_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "source.gradient";
    spec->info.display_name = "Gradient";
    spec->info.category = "Source";
    spec->info.description = "Generates a linear gradient that can be rotated by angle.";
    spec->info.tags = {"source", "gradient", "generator", "ramp"};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("start_r", "Start R", 0.0, 0.0, 1.0),
        float_param("start_g", "Start G", 0.0, 0.0, 1.0),
        float_param("start_b", "Start B", 0.0, 0.0, 1.0),
        float_param("end_r", "End R", 1.0, 0.0, 1.0),
        float_param("end_g", "End G", 1.0, 0.0, 1.0),
        float_param("end_b", "End B", 1.0, 0.0, 1.0),
        float_param("angle", "Angle", 0.0, -360.0, 360.0),
        int_param("width", "Width", 0, 0, 16384),
        int_param("height", "Height", 0, 0, 16384),
    };
    spec->node_inputs = {
        float_input("start_r", "Start R", 0.0f),
        float_input("start_g", "Start G", 0.0f),
        float_input("start_b", "Start B", 0.0f),
        float_input("end_r", "End R", 1.0f),
        float_input("end_g", "End G", 1.0f),
        float_input("end_b", "End B", 1.0f),
        float_input("angle", "Angle", 0.0f),
        int_input("width", "Width", 0, false),
        int_input("height", "Height", 0, false),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_filter_gaussian_blur_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "filter.blur.gaussian";
    spec->info.display_name = "Gaussian Blur";
    spec->info.category = "Filter";
    spec->info.description = "Applies a Gaussian blur to the source image.";
    spec->info.tags = {"filter", "blur", "gaussian", "soften"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {float_param("sigma", "Sigma", 3.0, 0.0, 100.0)};
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("sigma", "Sigma", 3.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_filter_box_blur_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "filter.blur.box";
    spec->info.display_name = "Box Blur";
    spec->info.category = "Filter";
    spec->info.description = "Applies a uniform box blur to the source image.";
    spec->info.tags = {"filter", "blur", "box", "soften"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {int_param("radius", "Radius", 3, 0, 128)};
    spec->node_inputs = {
        image_input("input", "Input"),
        int_input("radius", "Radius", 3),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_filter_sharpen_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "filter.sharpen";
    spec->info.display_name = "Sharpen";
    spec->info.category = "Filter";
    spec->info.description = "Enhances local contrast with an unsharp-mask style sharpen.";
    spec->info.tags = {"filter", "sharpen", "detail", "clarity"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {float_param("amount", "Amount", 1.0, 0.0, 10.0)};
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("amount", "Amount", 1.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_color_brightness_contrast_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "color.brightness_contrast";
    spec->info.display_name = "Brightness/Contrast";
    spec->info.category = "Color";
    spec->info.description = "Adjusts overall brightness and contrast.";
    spec->info.tags = {"color", "brightness", "contrast", "grade"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("brightness", "Brightness", 0.0, -1.0, 1.0),
        float_param("contrast", "Contrast", 0.0, -1.0, 1.0),
    };
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("brightness", "Brightness", 0.0f),
        float_input("contrast", "Contrast", 0.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_color_hsl_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "color.hsl";
    spec->info.display_name = "Hue/Saturation";
    spec->info.category = "Color";
    spec->info.description = "Adjusts hue rotation, saturation gain, and lightness offset.";
    spec->info.tags = {"color", "hsl", "hue", "saturation", "lightness"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("hue", "Hue", 0.0, -180.0, 180.0),
        float_param("saturation", "Saturation", 1.0, 0.0, 4.0),
        float_param("lightness", "Lightness", 0.0, -1.0, 1.0),
    };
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("hue", "Hue", 0.0f),
        float_input("saturation", "Saturation", 1.0f),
        float_input("lightness", "Lightness", 0.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_color_levels_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "color.levels";
    spec->info.display_name = "Levels";
    spec->info.category = "Color";
    spec->info.description = "Remaps black, white, gamma, and output range values.";
    spec->info.tags = {"color", "levels", "tone", "range"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("in_black", "Input Black", 0.0, 0.0, 1.0),
        float_param("in_white", "Input White", 1.0, 0.0, 1.0),
        float_param("gamma", "Gamma", 1.0, 0.01, 10.0),
        float_param("out_black", "Output Black", 0.0, 0.0, 1.0),
        float_param("out_white", "Output White", 1.0, 0.0, 1.0),
    };
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("in_black", "Input Black", 0.0f),
        float_input("in_white", "Input White", 1.0f),
        float_input("gamma", "Gamma", 1.0f),
        float_input("out_black", "Output Black", 0.0f),
        float_input("out_white", "Output White", 1.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_color_exposure_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "color.exposure";
    spec->info.display_name = "Exposure";
    spec->info.category = "Color";
    spec->info.description = "Offsets exposure in stops.";
    spec->info.tags = {"color", "exposure", "stops", "grade"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {float_param("exposure", "Exposure", 0.0, -16.0, 16.0)};
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("exposure", "Exposure", 0.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_transform_translate_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "transform.translate";
    spec->info.display_name = "Translate";
    spec->info.category = "Transform";
    spec->info.description = "Offsets the source image in pixel space.";
    spec->info.tags = {"transform", "translate", "move", "position"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("x", "X", 0.0, -8192.0, 8192.0),
        float_param("y", "Y", 0.0, -8192.0, 8192.0),
    };
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("x", "X", 0.0f),
        float_input("y", "Y", 0.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_transform_scale_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "transform.scale";
    spec->info.display_name = "Scale";
    spec->info.category = "Transform";
    spec->info.description = "Scales the source image around a configurable pivot.";
    spec->info.tags = {"transform", "scale", "resize", "pivot"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("scale_x", "Scale X", 1.0, -10.0, 10.0),
        float_param("scale_y", "Scale Y", 1.0, -10.0, 10.0),
        bool_param("uniform", "Uniform", true),
        float_param("center_x", "Center X", 0.5, 0.0, 1.0),
        float_param("center_y", "Center Y", 0.5, 0.0, 1.0),
    };
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("scale_x", "Scale X", 1.0f),
        float_input("scale_y", "Scale Y", 1.0f),
        bool_input("uniform", "Uniform", true),
        float_input("center_x", "Center X", 0.5f),
        float_input("center_y", "Center Y", 0.5f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_transform_rotate_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "transform.rotate";
    spec->info.display_name = "Rotate";
    spec->info.category = "Transform";
    spec->info.description = "Rotates the source image around a configurable pivot.";
    spec->info.tags = {"transform", "rotate", "angle", "pivot"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {
        float_param("angle", "Angle", 0.0, -360.0, 360.0),
        float_param("center_x", "Center X", 0.5, 0.0, 1.0),
        float_param("center_y", "Center Y", 0.5, 0.0, 1.0),
    };
    spec->node_inputs = {
        image_input("input", "Input"),
        float_input("angle", "Angle", 0.0f),
        float_input("center_x", "Center X", 0.5f),
        float_input("center_y", "Center Y", 0.5f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_blend_spec(std::string type_id,
                                                 std::string display_name,
                                                 std::vector<std::string> tags) {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = std::move(type_id);
    spec->info.display_name = std::move(display_name);
    spec->info.category = "Blend";
    spec->info.description = "Composites two image inputs using a blend mode.";
    spec->info.tags = std::move(tags);
    spec->info.inputs = {
        image_input_port("background", "Background"),
        image_input_port("foreground", "Foreground", false),
    };
    spec->info.outputs = {image_output_port()};
    spec->info.parameters = {float_param("opacity", "Opacity", 1.0, 0.0, 1.0)};
    spec->node_inputs = {
        image_input("background", "Background"),
        image_input("foreground", "Foreground"),
        float_input("opacity", "Opacity", 1.0f),
    };
    return spec;
}

std::shared_ptr<BuiltinNodeSpec> make_output_viewer_spec() {
    auto spec = std::make_shared<BuiltinNodeSpec>();
    spec->info.type_id = "output.viewer";
    spec->info.display_name = "Viewer";
    spec->info.category = "Output";
    spec->info.description = "Marks the final image output for graph preview.";
    spec->info.tags = {"output", "viewer", "preview", "display"};
    spec->info.inputs = {image_input_port("input", "Input")};
    spec->info.outputs = {image_output_port("image", "Image")};
    spec->node_inputs = {image_input("input", "Input")};
    return spec;
}

const std::vector<std::shared_ptr<BuiltinNodeSpec>>& builtin_specs() {
    static const std::vector<std::shared_ptr<BuiltinNodeSpec>> specs = {
        make_source_solid_spec(),
        make_source_gradient_spec(),
        make_filter_gaussian_blur_spec(),
        make_filter_box_blur_spec(),
        make_filter_sharpen_spec(),
        make_color_brightness_contrast_spec(),
        make_color_hsl_spec(),
        make_color_levels_spec(),
        make_color_exposure_spec(),
        make_transform_translate_spec(),
        make_transform_scale_spec(),
        make_transform_rotate_spec(),
        make_blend_spec("blend.normal", "Normal Blend", {"blend", "normal", "composite"}),
        make_blend_spec("blend.multiply", "Multiply Blend", {"blend", "multiply", "composite"}),
        make_blend_spec("blend.screen", "Screen Blend", {"blend", "screen", "composite"}),
        make_output_viewer_spec(),
    };
    return specs;
}

} // namespace

NodeRegistry& NodeRegistry::instance() {
    static NodeRegistry registry;
    return registry;
}

void NodeRegistry::register_type(NodeTypeInfo info, NodeFactory factory) {
    if (info.type_id.empty()) {
        return;
    }

    std::string type_id = info.type_id;
    types_.insert_or_assign(std::move(type_id),
                            Entry{std::move(info), std::move(factory)});
}

Result<std::shared_ptr<Node>> NodeRegistry::create(std::string_view type_id) const {
    auto it = types_.find(std::string(type_id));
    if (it == types_.end()) {
        return Status::not_found("Unknown node type: " + std::string(type_id), "node_registry");
    }
    if (!it->second.factory) {
        return Status::failed_precondition("Node type has no factory: " + std::string(type_id),
                                           "node_registry");
    }

    auto node = it->second.factory();
    if (!node) {
        return Status::internal("Node factory returned null: " + std::string(type_id),
                                "node_registry");
    }
    return node;
}

const NodeTypeInfo* NodeRegistry::find_type(std::string_view type_id) const {
    auto it = types_.find(std::string(type_id));
    return it != types_.end() ? &it->second.info : nullptr;
}

std::vector<const NodeTypeInfo*> NodeRegistry::types_in_category(std::string_view category) const {
    std::vector<const NodeTypeInfo*> matches;
    for (const auto& [type_id, entry] : types_) {
        (void)type_id;
        if (entry.info.category == category) {
            matches.push_back(&entry.info);
        }
    }

    std::sort(matches.begin(), matches.end(), [](const NodeTypeInfo* lhs, const NodeTypeInfo* rhs) {
        return lhs->display_name < rhs->display_name;
    });
    return matches;
}

std::vector<const NodeTypeInfo*> NodeRegistry::search(std::string_view query) const {
    std::vector<const NodeTypeInfo*> matches;
    for (const auto& [type_id, entry] : types_) {
        (void)type_id;
        const auto& info = entry.info;
        bool hit = contains_case_insensitive(info.type_id, query) ||
                   contains_case_insensitive(info.display_name, query) ||
                   contains_case_insensitive(info.category, query) ||
                   contains_case_insensitive(info.description, query);

        if (!hit) {
            for (const auto& tag : info.tags) {
                if (contains_case_insensitive(tag, query)) {
                    hit = true;
                    break;
                }
            }
        }

        if (hit) {
            matches.push_back(&info);
        }
    }

    std::sort(matches.begin(), matches.end(), [](const NodeTypeInfo* lhs, const NodeTypeInfo* rhs) {
        if (lhs->category != rhs->category) {
            return lhs->category < rhs->category;
        }
        return lhs->display_name < rhs->display_name;
    });
    return matches;
}

std::vector<std::string> NodeRegistry::categories() const {
    std::set<std::string> unique_categories;
    for (const auto& [type_id, entry] : types_) {
        (void)type_id;
        if (!entry.info.category.empty()) {
            unique_categories.insert(entry.info.category);
        }
    }

    return {unique_categories.begin(), unique_categories.end()};
}

std::vector<const NodeTypeInfo*> NodeRegistry::all_types() const {
    std::vector<const NodeTypeInfo*> all;
    all.reserve(types_.size());
    for (const auto& [type_id, entry] : types_) {
        (void)type_id;
        all.push_back(&entry.info);
    }

    std::sort(all.begin(), all.end(), [](const NodeTypeInfo* lhs, const NodeTypeInfo* rhs) {
        if (lhs->category != rhs->category) {
            return lhs->category < rhs->category;
        }
        return lhs->display_name < rhs->display_name;
    });
    return all;
}

bool NodeRegistry::has_type(std::string_view type_id) const {
    return types_.find(std::string(type_id)) != types_.end();
}

i32 NodeRegistry::type_count() const {
    return static_cast<i32>(types_.size());
}

void NodeRegistry::clear() {
    types_.clear();
}

void register_builtin_nodes() {
    auto& registry = NodeRegistry::instance();
    for (const auto& spec : builtin_specs()) {
        registry.register_type(
            spec->info,
            [spec]() -> std::shared_ptr<Node> {
                return std::make_shared<BuiltinNode>(spec);
            });
    }
}

} // namespace hola
