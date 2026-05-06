#include "hola/node/node_evaluator.h"

#include "hola/core/logger.h"
#include "hola/img/adjust.h"
#include "hola/img/blend.h"
#include "hola/img/filter.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace hola {
namespace {

constexpr f32 kIdentityEpsilon = 1.0e-4f;

struct AffineSampleTransform {
    f32 m00 = 1.0f;
    f32 m01 = 0.0f;
    f32 m02 = 0.0f;
    f32 m10 = 0.0f;
    f32 m11 = 1.0f;
    f32 m12 = 0.0f;

    [[nodiscard]] std::pair<f32, f32> map(f32 x, f32 y) const {
        return {
            m00 * x + m01 * y + m02,
            m10 * x + m11 * y + m12,
        };
    }
};

bool can_affine_sample(const img::PixelFormatInfo& format_info) {
    return !format_info.is_planar &&
           !format_info.is_float &&
           format_info.bits_per_channel == 8 &&
           format_info.channels > 0 &&
           format_info.bytes_per_pixel == format_info.channels;
}

std::shared_ptr<img::Image> duplicate_input_image(const img::Image& src) {
    return src.clone();
}

void bilinear_sample_into(const img::Image& src,
                          const img::PixelFormatInfo& format_info,
                          f32 sample_x,
                          f32 sample_y,
                          u8* dst_pixel) {
    const i32 width = src.width();
    const i32 height = src.height();
    const i32 channels = format_info.channels;

    std::fill(dst_pixel, dst_pixel + format_info.bytes_per_pixel, static_cast<u8>(0));
    if (width <= 0 || height <= 0) {
        return;
    }

    if (sample_x < 0.0f || sample_y < 0.0f ||
        sample_x > static_cast<f32>(width - 1) ||
        sample_y > static_cast<f32>(height - 1)) {
        return;
    }

    const i32 x0 = static_cast<i32>(std::floor(sample_x));
    const i32 y0 = static_cast<i32>(std::floor(sample_y));
    const i32 x1 = std::min(x0 + 1, width - 1);
    const i32 y1 = std::min(y0 + 1, height - 1);
    const f32 fx = sample_x - static_cast<f32>(x0);
    const f32 fy = sample_y - static_cast<f32>(y0);

    const f32 w00 = (1.0f - fx) * (1.0f - fy);
    const f32 w10 = fx * (1.0f - fy);
    const f32 w01 = (1.0f - fx) * fy;
    const f32 w11 = fx * fy;

    const u8* row0 = src.row(y0);
    const u8* row1 = src.row(y1);
    const u8* p00 = row0 + x0 * format_info.bytes_per_pixel;
    const u8* p10 = row0 + x1 * format_info.bytes_per_pixel;
    const u8* p01 = row1 + x0 * format_info.bytes_per_pixel;
    const u8* p11 = row1 + x1 * format_info.bytes_per_pixel;

    for (i32 channel = 0; channel < channels; ++channel) {
        const f32 accum =
            w00 * static_cast<f32>(p00[channel]) +
            w10 * static_cast<f32>(p10[channel]) +
            w01 * static_cast<f32>(p01[channel]) +
            w11 * static_cast<f32>(p11[channel]);
        dst_pixel[channel] = static_cast<u8>(std::clamp(accum, 0.0f, 255.0f) + 0.5f);
    }
}

Result<std::shared_ptr<img::Image>> apply_affine_transform(const img::Image& src,
                                                           const AffineSampleTransform& inverse_transform) {
    const auto& format_info = src.format_info();
    if (!can_affine_sample(format_info)) {
        return Status(
            StatusCode::Unimplemented,
            std::string("node transform sampling only supports interleaved 8-bit images: ") +
                format_info.name,
            "node_evaluator");
    }

    auto image_result = img::Image::create(src.width(), src.height(), src.format());
    if (!image_result.ok()) {
        return image_result.error();
    }

    auto dst = std::move(image_result.value());
    for (i32 y = 0; y < dst->height(); ++y) {
        u8* dst_row = dst->row(y);
        for (i32 x = 0; x < dst->width(); ++x) {
            auto [sample_x, sample_y] = inverse_transform.map(static_cast<f32>(x),
                                                              static_cast<f32>(y));
            bilinear_sample_into(src,
                                 format_info,
                                 sample_x,
                                 sample_y,
                                 dst_row + x * format_info.bytes_per_pixel);
        }
    }

    return dst;
}

i32 find_node_index(const NodeGraph& graph, const Node* node) {
    if (!node) {
        return -1;
    }

    for (i32 i = 0; i < static_cast<i32>(graph.nodes().size()); ++i) {
        if (graph.nodes()[i].get() == node) {
            return i;
        }
    }
    return -1;
}

} // namespace

NodeEvaluator::NodeEvaluator(NodeGraph& graph)
    : graph_(graph) {
    sync_node_observers();
    structure_changed_connection_ = graph_.structure_changed.connect([this]() {
        sync_node_observers();
        clear_cache();
        rebuild_dep_graph();
    });
    rebuild_dep_graph();
}

NodeEvaluator::~NodeEvaluator() {
    if (structure_changed_connection_ != 0) {
        graph_.structure_changed.disconnect(structure_changed_connection_);
    }
    reset_node_observers();
}

void NodeEvaluator::observe_node(Node* node) {
    if (!node || node_observers_.count(node) > 0) {
        return;
    }

    NodeObserver observer;
    observer.graph_changed = node->graph_changed.connect([this]() {
        clear_cache();
        rebuild_dep_graph();
    });
    observer.value_changed = node->value_changed.connect([this, node](const std::string&) {
        const i32 index = find_node_index(graph_, node);
        if (index >= 0) {
            invalidate(index);
            return;
        }

        clear_cache();
        rebuild_dep_graph();
    });
    node_observers_.emplace(node, observer);
}

void NodeEvaluator::sync_node_observers() {
    std::unordered_set<Node*> live_nodes;
    live_nodes.reserve(graph_.nodes().size());

    for (const auto& node : graph_.nodes()) {
        Node* raw = node.get();
        live_nodes.insert(raw);
        observe_node(raw);
    }

    for (auto it = node_observers_.begin(); it != node_observers_.end();) {
        if (live_nodes.count(it->first) > 0) {
            ++it;
            continue;
        }

        // Removed nodes own the signal storage, so once they leave the graph
        // we only need to forget the stale observer bookkeeping here.
        it = node_observers_.erase(it);
    }
}

void NodeEvaluator::reset_node_observers() {
    for (auto& [node, observer] : node_observers_) {
        if (!node) {
            continue;
        }
        if (observer.graph_changed != 0) {
            node->graph_changed.disconnect(observer.graph_changed);
        }
        if (observer.value_changed != 0) {
            node->value_changed.disconnect(observer.value_changed);
        }
    }
    node_observers_.clear();
}

void NodeEvaluator::rebuild_dep_graph() {
    dep_graph_.clear();
    dep_id_map_.clear();

    for (const auto& node : graph_.nodes()) {
        auto dep_id = dep_graph_.add_node(node->id());
        dep_id_map_[node->instance_id()] = dep_id;
    }

    for (const auto& node : graph_.nodes()) {
        const auto dst_it = dep_id_map_.find(node->instance_id());
        if (dst_it == dep_id_map_.end()) {
            continue;
        }

        for (const auto& input : node->inputs()) {
            Node* src = node->input_connection(input.id);
            if (!src) {
                continue;
            }

            const auto src_it = dep_id_map_.find(src->instance_id());
            if (src_it == dep_id_map_.end()) {
                continue;
            }

            dep_graph_.add_edge(dst_it->second, src_it->second);
        }
    }
}

f32 NodeEvaluator::read_float_param(Node& node, const std::string& param_id, f32 fallback) const {
    const NodeValue value = node.get_value(param_id);
    if (value.is_null()) {
        return fallback;
    }

    try {
        if (value.type == ValueType::Float) {
            return value.get<f32>();
        }
        if (value.type == ValueType::Int) {
            return static_cast<f32>(value.get<i32>());
        }
    } catch (...) {
    }
    return fallback;
}

i32 NodeEvaluator::read_int_param(Node& node, const std::string& param_id, i32 fallback) const {
    const NodeValue value = node.get_value(param_id);
    if (value.is_null()) {
        return fallback;
    }

    try {
        if (value.type == ValueType::Int) {
            return value.get<i32>();
        }
        if (value.type == ValueType::Float) {
            return static_cast<i32>(value.get<f32>());
        }
    } catch (...) {
    }
    return fallback;
}

bool NodeEvaluator::read_bool_param(Node& node, const std::string& param_id, bool fallback) const {
    const NodeValue value = node.get_value(param_id);
    if (value.is_null()) {
        return fallback;
    }

    try {
        if (value.type == ValueType::Bool) {
            return value.get<bool>();
        }
        if (value.type == ValueType::Int) {
            return value.get<i32>() != 0;
        }
        if (value.type == ValueType::Float) {
            return std::abs(value.get<f32>()) >= 0.5f;
        }
    } catch (...) {
    }
    return fallback;
}

Result<NodeResult> NodeEvaluator::evaluate(i32 node_id, CancelTokenPtr cancel) {
    if (node_id < 0 || node_id >= static_cast<i32>(graph_.nodes().size())) {
        return Status::not_found("Node index out of range", "node_evaluator");
    }

    Node* target = graph_.nodes()[node_id].get();
    const auto topo = graph_.topological_order();
    for (Node* node : topo) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Evaluation cancelled", "node_evaluator");
        }

        const i32 index = find_node_index(graph_, node);
        if (index < 0 || cache_.count(index) > 0) {
            if (node == target) {
                break;
            }
            continue;
        }

        auto result = evaluate_node(node, cancel);
        if (result.ok()) {
            cache_[index] = std::move(result.value());
        }

        if (node == target) {
            break;
        }
    }

    const auto it = cache_.find(node_id);
    if (it != cache_.end()) {
        return it->second;
    }
    return Status::internal("Failed to evaluate node", "node_evaluator");
}

Result<std::unordered_map<i32, NodeResult>> NodeEvaluator::evaluate_all(CancelTokenPtr cancel) {
    const auto topo = graph_.topological_order();
    for (Node* node : topo) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Evaluation cancelled", "node_evaluator");
        }

        const i32 index = find_node_index(graph_, node);
        if (index < 0 || cache_.count(index) > 0) {
            continue;
        }

        auto result = evaluate_node(node, cancel);
        if (result.ok()) {
            cache_[index] = std::move(result.value());
        }
    }

    return cache_;
}

Result<NodeResult> NodeEvaluator::evaluate_node(Node* node, CancelTokenPtr cancel) {
    if (!node || !node->is_enabled()) {
        return NodeResult{};
    }

    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("Evaluation cancelled", "node_evaluator");
    }

    const std::string type_id = node->id();
    std::vector<NodeResult> inputs;
    inputs.reserve(node->inputs().size());

    for (const auto& input : node->inputs()) {
        Node* src = node->input_connection(input.id);
        if (!src) {
            inputs.push_back(NodeResult{});
            continue;
        }

        const i32 src_index = find_node_index(graph_, src);
        if (src_index >= 0) {
            const auto cache_it = cache_.find(src_index);
            if (cache_it != cache_.end()) {
                inputs.push_back(cache_it->second);
                continue;
            }
        }

        inputs.push_back(NodeResult{});
    }

    if (type_id.starts_with("source.")) {
        return process_source_node(*node);
    }
    if (type_id.starts_with("filter.") || type_id.starts_with("color.")) {
        return process_filter_node(*node, inputs);
    }
    if (type_id.starts_with("transform.")) {
        return process_transform_node(*node, inputs);
    }
    if (type_id.starts_with("blend.")) {
        return process_blend_node(*node, inputs);
    }
    if (type_id.starts_with("output.")) {
        return process_output_node(*node, inputs);
    }

    if (!inputs.empty() && inputs.front().image) {
        return NodeResult{inputs.front().image};
    }

    return NodeResult{};
}

Result<NodeResult> NodeEvaluator::process_source_node(Node& node) {
    const std::string type_id = node.id();
    i32 w = read_int_param(node, "width", output_width_);
    i32 h = read_int_param(node, "height", output_height_);
    if (w <= 0) {
        w = output_width_;
    }
    if (h <= 0) {
        h = output_height_;
    }

    auto image_result = img::Image::create(w, h, PixelFormat::RGBA8);
    if (!image_result.ok()) {
        return image_result.error();
    }
    auto image = std::move(image_result.value());

    if (type_id == "source.solid") {
        const f32 r = read_float_param(node, "color_r", 1.0f);
        const f32 g = read_float_param(node, "color_g", 1.0f);
        const f32 b = read_float_param(node, "color_b", 1.0f);
        const f32 a = read_float_param(node, "color_a", 1.0f);
        image->fill(r, g, b, a);
    } else if (type_id == "source.gradient") {
        const f32 sr = read_float_param(node, "start_r", 0.0f);
        const f32 sg = read_float_param(node, "start_g", 0.0f);
        const f32 sb = read_float_param(node, "start_b", 0.0f);
        const f32 er = read_float_param(node, "end_r", 1.0f);
        const f32 eg = read_float_param(node, "end_g", 1.0f);
        const f32 eb = read_float_param(node, "end_b", 1.0f);
        const f32 angle_degrees = read_float_param(node, "angle", 0.0f);
        const f32 radians = angle_degrees * (std::numbers::pi_v<f32> / 180.0f);
        const f32 axis_x = std::sin(radians);
        const f32 axis_y = std::cos(radians);

        for (i32 y = 0; y < h; ++y) {
            u8* row = image->row(y);
            for (i32 x = 0; x < w; ++x) {
                const f32 nx = (w > 1)
                    ? (static_cast<f32>(x) / static_cast<f32>(w - 1)) - 0.5f
                    : 0.0f;
                const f32 ny = (h > 1)
                    ? (static_cast<f32>(y) / static_cast<f32>(h - 1)) - 0.5f
                    : 0.0f;
                const f32 t = std::clamp((nx * axis_x) + (ny * axis_y) + 0.5f, 0.0f, 1.0f);
                const f32 cr = sr + (er - sr) * t;
                const f32 cg = sg + (eg - sg) * t;
                const f32 cb = sb + (eb - sb) * t;

                row[x * 4 + 0] = static_cast<u8>(std::clamp(cr, 0.0f, 1.0f) * 255.0f);
                row[x * 4 + 1] = static_cast<u8>(std::clamp(cg, 0.0f, 1.0f) * 255.0f);
                row[x * 4 + 2] = static_cast<u8>(std::clamp(cb, 0.0f, 1.0f) * 255.0f);
                row[x * 4 + 3] = 255;
            }
        }
    } else {
        image->fill(0.0f, 0.0f, 0.0f, 1.0f);
    }

    return NodeResult{std::move(image)};
}

Result<NodeResult> NodeEvaluator::process_filter_node(Node& node,
                                                      const std::vector<NodeResult>& inputs) {
    if (inputs.empty() || !inputs.front().image) {
        return NodeResult{};
    }

    const auto& src = *inputs.front().image;
    const std::string type_id = node.id();

    if (type_id == "filter.blur.gaussian") {
        auto result = img::gaussian_blur(src, read_float_param(node, "sigma", 3.0f));
        if (!result.ok()) {
            return result.error();
        }
        return NodeResult{std::move(result.value())};
    }

    if (type_id == "filter.blur.box") {
        auto result = img::box_blur(src, read_int_param(node, "radius", 3));
        if (!result.ok()) {
            return result.error();
        }
        return NodeResult{std::move(result.value())};
    }

    if (type_id == "filter.sharpen") {
        auto result = img::sharpen(src, read_float_param(node, "amount", 1.0f));
        if (!result.ok()) {
            return result.error();
        }
        return NodeResult{std::move(result.value())};
    }

    if (type_id == "color.brightness_contrast") {
        auto result = img::adjust_brightness_contrast(src,
                                                      read_float_param(node, "brightness", 0.0f),
                                                      read_float_param(node, "contrast", 0.0f));
        if (!result.ok()) {
            return result.error();
        }
        return NodeResult{std::move(result.value())};
    }

    if (type_id == "color.hsl") {
        auto result = img::adjust_hsl(src,
                                      read_float_param(node, "hue", 0.0f),
                                      read_float_param(node, "saturation", 1.0f),
                                      read_float_param(node, "lightness", 0.0f));
        if (!result.ok()) {
            return result.error();
        }
        return NodeResult{std::move(result.value())};
    }

    if (type_id == "color.levels") {
        auto result = img::adjust_levels(src,
                                         read_float_param(node, "in_black", 0.0f),
                                         read_float_param(node, "in_white", 1.0f),
                                         read_float_param(node, "gamma", 1.0f),
                                         read_float_param(node, "out_black", 0.0f),
                                         read_float_param(node, "out_white", 1.0f));
        if (!result.ok()) {
            return result.error();
        }
        return NodeResult{std::move(result.value())};
    }

    if (type_id == "color.exposure") {
        auto result = img::adjust_exposure(src, read_float_param(node, "exposure", 0.0f));
        if (!result.ok()) {
            return result.error();
        }
        return NodeResult{std::move(result.value())};
    }

    return NodeResult{inputs.front().image};
}

Result<NodeResult> NodeEvaluator::process_transform_node(Node& node,
                                                         const std::vector<NodeResult>& inputs) {
    if (inputs.empty() || !inputs.front().image) {
        return NodeResult{};
    }

    const auto& src = *inputs.front().image;
    const std::string type_id = node.id();
    const f32 cx = read_float_param(node, "center_x", 0.5f) * static_cast<f32>(src.width() - 1);
    const f32 cy = read_float_param(node, "center_y", 0.5f) * static_cast<f32>(src.height() - 1);

    if (type_id == "transform.translate") {
        const f32 tx = read_float_param(node, "x", 0.0f);
        const f32 ty = read_float_param(node, "y", 0.0f);
        if (std::abs(tx) < kIdentityEpsilon && std::abs(ty) < kIdentityEpsilon) {
            return NodeResult{inputs.front().image};
        }

        auto transformed = apply_affine_transform(src, {
            1.0f, 0.0f, -tx,
            0.0f, 1.0f, -ty,
        });
        if (!transformed.ok()) {
            HOLA_WARN("Transform node '%s' fell back to passthrough: %s",
                      type_id.c_str(),
                      transformed.error().message().c_str());
            return NodeResult{duplicate_input_image(src)};
        }
        return NodeResult{std::move(transformed.value())};
    }

    if (type_id == "transform.scale") {
        f32 sx = read_float_param(node, "scale_x", 1.0f);
        f32 sy = read_float_param(node, "scale_y", 1.0f);
        if (read_bool_param(node, "uniform", true)) {
            sy = sx;
        }

        sx = std::max(std::abs(sx), 1.0e-3f);
        sy = std::max(std::abs(sy), 1.0e-3f);
        if (std::abs(sx - 1.0f) < kIdentityEpsilon && std::abs(sy - 1.0f) < kIdentityEpsilon) {
            return NodeResult{inputs.front().image};
        }

        auto transformed = apply_affine_transform(src, {
            1.0f / sx, 0.0f, cx - (cx / sx),
            0.0f, 1.0f / sy, cy - (cy / sy),
        });
        if (!transformed.ok()) {
            HOLA_WARN("Transform node '%s' fell back to passthrough: %s",
                      type_id.c_str(),
                      transformed.error().message().c_str());
            return NodeResult{duplicate_input_image(src)};
        }
        return NodeResult{std::move(transformed.value())};
    }

    if (type_id == "transform.rotate") {
        const f32 angle_degrees = read_float_param(node, "angle", 0.0f);
        if (std::abs(angle_degrees) < kIdentityEpsilon) {
            return NodeResult{inputs.front().image};
        }

        const f32 radians = angle_degrees * (std::numbers::pi_v<f32> / 180.0f);
        const f32 cos_theta = std::cos(radians);
        const f32 sin_theta = std::sin(radians);
        auto transformed = apply_affine_transform(src, {
            cos_theta,  sin_theta, cx - (cos_theta * cx) - (sin_theta * cy),
            -sin_theta, cos_theta, cy + (sin_theta * cx) - (cos_theta * cy),
        });
        if (!transformed.ok()) {
            HOLA_WARN("Transform node '%s' fell back to passthrough: %s",
                      type_id.c_str(),
                      transformed.error().message().c_str());
            return NodeResult{duplicate_input_image(src)};
        }
        return NodeResult{std::move(transformed.value())};
    }

    return NodeResult{inputs.front().image};
}

Result<NodeResult> NodeEvaluator::process_blend_node(Node& node,
                                                     const std::vector<NodeResult>& inputs) {
    if (inputs.size() < 2 || !inputs[0].image || !inputs[1].image) {
        if (!inputs.empty() && inputs[0].image) {
            return NodeResult{inputs[0].image};
        }
        if (inputs.size() >= 2 && inputs[1].image) {
            return NodeResult{inputs[1].image};
        }
        return NodeResult{};
    }

    const f32 opacity = read_float_param(node, "opacity", 1.0f);
    const std::string type_id = node.id();

    img::BlendMode mode = img::BlendMode::Normal;
    if (type_id == "blend.multiply") {
        mode = img::BlendMode::Multiply;
    } else if (type_id == "blend.screen") {
        mode = img::BlendMode::Screen;
    }

    auto result = img::blend(*inputs[0].image, *inputs[1].image, mode, opacity);
    if (!result.ok()) {
        return result.error();
    }
    return NodeResult{std::move(result.value())};
}

Result<NodeResult> NodeEvaluator::process_output_node(Node& node,
                                                      const std::vector<NodeResult>& inputs) {
    (void)node;
    if (!inputs.empty() && inputs.front().image) {
        return NodeResult{inputs.front().image};
    }
    return NodeResult{};
}

void NodeEvaluator::invalidate(i32 node_id) {
    cache_.erase(node_id);

    if (node_id < 0 || node_id >= static_cast<i32>(graph_.nodes().size())) {
        return;
    }

    auto* node = graph_.nodes()[node_id].get();
    const auto dep_it = dep_id_map_.find(node->instance_id());
    if (dep_it == dep_id_map_.end()) {
        return;
    }

    dep_graph_.mark_dirty_recursive(dep_it->second);
    for (const auto dirty_dep : dep_graph_.dirty_evaluation_order()) {
        for (const auto& [instance_id, dep_id] : dep_id_map_) {
            if (dep_id != dirty_dep) {
                continue;
            }

            for (i32 i = 0; i < static_cast<i32>(graph_.nodes().size()); ++i) {
                if (graph_.nodes()[i]->instance_id() == instance_id) {
                    cache_.erase(i);
                    break;
                }
            }
        }
    }
    dep_graph_.clear_dirty();
}

void NodeEvaluator::clear_cache() {
    cache_.clear();
}

void NodeEvaluator::set_time(f64 time) {
    if (current_time_ != time) {
        current_time_ = time;
        clear_cache();
    }
}

void NodeEvaluator::set_resolution(i32 width, i32 height) {
    if (output_width_ != width || output_height_ != height) {
        output_width_ = width;
        output_height_ = height;
        clear_cache();
    }
}

} // namespace hola
