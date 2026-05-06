#include "hola/color/grading_engine.h"
#include "hola/colorscience/working_color_pipeline.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace hola {

void GradingStack::add_op(GradeOp op) {
    ops_.push_back(std::move(op));
}

} // namespace hola

namespace hola::color {

Result<WorkingColorExecutionPlan> compile_working_color_graph(const WorkingColorGraph& graph) {
    WorkingColorExecutionPlan plan;
    plan.input_node = graph.input_node;
    plan.output_node = graph.output_node;
    plan.fingerprint = fingerprint_working_color_graph(graph);

    const auto* input = find_working_color_node(graph, graph.input_node);
    if (input != nullptr) {
        if (const auto* settings = std::get_if<WorkingColorEndpointSettings>(&input->settings)) {
            plan.initial_color_space = settings->color_space;
            plan.initial_transfer = settings->transfer;
        }
    }

    const auto* output = find_working_color_node(graph, graph.output_node);
    if (output != nullptr) {
        if (const auto* settings = std::get_if<WorkingColorEndpointSettings>(&output->settings)) {
            plan.final_color_space = settings->color_space;
            plan.final_transfer = settings->transfer;
        }
    }

    plan.steps.reserve(graph.nodes.size());
    plan.bridges.reserve(graph.nodes.size());
    for (const auto& node : graph.nodes) {
        if (node.kind == WorkingColorNodeKind::Bridge) {
            WorkingColorBridgeRecord bridge;
            bridge.source_node = node.id;
            if (const auto* settings = std::get_if<WorkingColorBridgeSettings>(&node.settings)) {
                bridge.bridge_key = settings->bridge_key;
                bridge.source_route = settings->source_route;
                bridge.target_route = settings->target_route;
                bridge.payload = settings->payload;
            }
            plan.bridges.push_back(std::move(bridge));
            continue;
        }

        if (node.kind == WorkingColorNodeKind::InputEndpoint ||
            node.kind == WorkingColorNodeKind::OutputEndpoint) {
            continue;
        }

        WorkingColorExecutionStep step;
        step.source_node = node.id;
        step.kind = node.kind;
        step.mix = node.mix;
        step.settings = node.settings;
        plan.steps.push_back(std::move(step));
    }

    return plan;
}

Result<void> execute_working_color_plan(const WorkingColorExecutionPlan&,
                                        f32* data,
                                        i32 pixel_count,
                                        i32 channels,
                                        const WorkingColorAssetResolver&) {
    if (pixel_count < 0) {
        return Status::invalid_argument(
            "Pixel count must be non-negative",
            "working_color_pipeline_link_shim");
    }
    if (channels <= 0) {
        return Status::invalid_argument(
            "Channel count must be positive",
            "working_color_pipeline_link_shim");
    }
    if (pixel_count > 0 && data == nullptr) {
        return Status::invalid_argument(
            "Pixel buffer must not be null",
            "working_color_pipeline_link_shim");
    }
    return {};
}

WorkingColorBufferStats analyze_working_color_buffer(const f32* data,
                                                     i32 pixel_count,
                                                     i32 channels) {
    WorkingColorBufferStats stats;
    if (data == nullptr || pixel_count <= 0 || channels <= 0) {
        return stats;
    }

    stats.pixel_count = pixel_count;
    stats.min_rgb = {data[0], data[1], data[2]};
    stats.max_rgb = {data[0], data[1], data[2]};

    std::array<f64, 3> sums{0.0, 0.0, 0.0};
    for (i32 i = 0; i < pixel_count; ++i) {
        const i32 base = i * channels;
        for (i32 channel = 0; channel < 3 && channel < channels; ++channel) {
            const f32 sample = data[base + channel];
            if (std::isnan(sample)) {
                ++stats.nan_pixels;
                continue;
            }
            if (std::isinf(sample)) {
                ++stats.inf_pixels;
                continue;
            }
            if (sample < 0.0f) {
                ++stats.negative_pixels;
            }
            if (sample > 1.0f) {
                ++stats.above_unit_pixels;
            }
            stats.min_rgb[static_cast<size_t>(channel)] =
                std::min(stats.min_rgb[static_cast<size_t>(channel)], sample);
            stats.max_rgb[static_cast<size_t>(channel)] =
                std::max(stats.max_rgb[static_cast<size_t>(channel)], sample);
            sums[static_cast<size_t>(channel)] += sample;
        }
    }

    for (size_t channel = 0; channel < 3; ++channel) {
        stats.mean_rgb[channel] = static_cast<f32>(sums[channel] / pixel_count);
    }
    return stats;
}

} // namespace hola::color
