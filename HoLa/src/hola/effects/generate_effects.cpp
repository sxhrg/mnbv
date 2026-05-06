#include "hola/effects/generate_effects.h"

#include "hola/effects/effects_common.h"

#include <algorithm>
#include <any>
#include <array>
#include <cmath>

namespace hola {
namespace {

template <typename T>
T node_value_or_default(const Node& node, const std::string& id, const T& fallback) {
    try {
        auto value = node.get_value(id);
        if (!value.is_null()) {
            return value.get<T>();
        }
    } catch (...) {
    }
    return fallback;
}

} // namespace

SolidColorNode::SolidColorNode() {
    add_input({"color",
               "Color",
               ValueType::Color,
               NodeValue(ValueType::Color, std::array<f32, 4>{0.0f, 0.0f, 0.0f, 1.0f}),
               false,
               true,
               false});
}

NodePtr SolidColorNode::copy() const {
    return std::make_shared<SolidColorNode>();
}

void SolidColorNode::value(const NodeValueTable&, const NodeGlobals&, NodeValueTable& output) const {
    const auto color = node_value_or_default(*this,
                                             "color",
                                             std::array<f32, 4>{0.0f, 0.0f, 0.0f, 1.0f});

    GenerateJobData job_data;
    job_data.process_fn = [color](f32* data, i32 width, i32 height) {
        const i64 pixel_count = static_cast<i64>(width) * height;
        for (i64 i = 0; i < pixel_count; ++i) {
            const i64 idx = i * 4;
            data[idx] = color[0];
            data[idx + 1] = color[1];
            data[idx + 2] = color[2];
            data[idx + 3] = color[3];
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

GradientNode::GradientNode() {
    add_input({"color_a",
               "Color A",
               ValueType::Color,
               NodeValue(ValueType::Color, std::array<f32, 4>{0.0f, 0.0f, 0.0f, 1.0f}),
               false,
               true,
               false});
    add_input({"color_b",
               "Color B",
               ValueType::Color,
               NodeValue(ValueType::Color, std::array<f32, 4>{1.0f, 1.0f, 1.0f, 1.0f}),
               false,
               true,
               false});
    add_input({"type", "Type", ValueType::Int, NodeValue(ValueType::Int, 0), false, false, false});
    add_input({"angle",
               "Angle",
               ValueType::Float,
               NodeValue(ValueType::Float, 0.0f),
               false,
               true,
               false});
    add_input({"center_x",
               "Center X",
               ValueType::Float,
               NodeValue(ValueType::Float, 0.5f),
               false,
               true,
               false});
    add_input({"center_y",
               "Center Y",
               ValueType::Float,
               NodeValue(ValueType::Float, 0.5f),
               false,
               true,
               false});
}

NodePtr GradientNode::copy() const {
    return std::make_shared<GradientNode>();
}

void GradientNode::value(const NodeValueTable&, const NodeGlobals&, NodeValueTable& output) const {
    const auto color_a = node_value_or_default(*this,
                                               "color_a",
                                               std::array<f32, 4>{0.0f, 0.0f, 0.0f, 1.0f});
    const auto color_b = node_value_or_default(*this,
                                               "color_b",
                                               std::array<f32, 4>{1.0f, 1.0f, 1.0f, 1.0f});
    const i32 gradient_type = node_value_or_default(*this, "type", 0);
    const f32 angle = node_value_or_default(*this, "angle", 0.0f);
    const f32 center_x = node_value_or_default(*this, "center_x", 0.5f);
    const f32 center_y = node_value_or_default(*this, "center_y", 0.5f);

    GenerateJobData job_data;
    job_data.process_fn = [color_a, color_b, gradient_type, angle, center_x, center_y](
                              f32* data, i32 width, i32 height) {
        constexpr f32 kPi = 3.14159265358979323846f;
        const f32 radians = angle * kPi / 180.0f;
        const f32 cos_angle = std::cos(radians);
        const f32 sin_angle = std::sin(radians);
        const f32 inv_w = width > 1 ? 1.0f / static_cast<f32>(width - 1) : 0.0f;
        const f32 inv_h = height > 1 ? 1.0f / static_cast<f32>(height - 1) : 0.0f;

        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x) {
                const f32 u = static_cast<f32>(x) * inv_w;
                const f32 v = static_cast<f32>(y) * inv_h;
                f32 t = 0.0f;

                switch (gradient_type) {
                case 0: {
                    const f32 du = u - center_x;
                    const f32 dv = v - center_y;
                    t = (du * cos_angle + dv * sin_angle) + 0.5f;
                    break;
                }
                case 1: {
                    const f32 du = u - center_x;
                    const f32 dv = v - center_y;
                    t = std::sqrt(du * du + dv * dv) * 2.0f;
                    break;
                }
                case 2: {
                    const f32 du = u - center_x;
                    const f32 dv = v - center_y;
                    t = (std::atan2(dv, du) + kPi) / (2.0f * kPi);
                    t = std::fmod(t + angle / 360.0f, 1.0f);
                    break;
                }
                default:
                    break;
                }

                t = fx::clampf(t, 0.0f, 1.0f);
                const i64 idx = (static_cast<i64>(y) * width + x) * 4;
                data[idx] = fx::lerpf(color_a[0], color_b[0], t);
                data[idx + 1] = fx::lerpf(color_a[1], color_b[1], t);
                data[idx + 2] = fx::lerpf(color_a[2], color_b[2], t);
                data[idx + 3] = fx::lerpf(color_a[3], color_b[3], t);
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

CheckerboardNode::CheckerboardNode() {
    add_input({"color_a",
               "Color A",
               ValueType::Color,
               NodeValue(ValueType::Color, std::array<f32, 4>{1.0f, 1.0f, 1.0f, 1.0f}),
               false,
               true,
               false});
    add_input({"color_b",
               "Color B",
               ValueType::Color,
               NodeValue(ValueType::Color, std::array<f32, 4>{0.5f, 0.5f, 0.5f, 1.0f}),
               false,
               true,
               false});
    add_input({"size", "Size", ValueType::Int, NodeValue(ValueType::Int, 64), false, true, false});
}

NodePtr CheckerboardNode::copy() const {
    return std::make_shared<CheckerboardNode>();
}

void CheckerboardNode::value(const NodeValueTable&, const NodeGlobals&, NodeValueTable& output) const {
    const auto color_a = node_value_or_default(*this,
                                               "color_a",
                                               std::array<f32, 4>{1.0f, 1.0f, 1.0f, 1.0f});
    const auto color_b = node_value_or_default(*this,
                                               "color_b",
                                               std::array<f32, 4>{0.5f, 0.5f, 0.5f, 1.0f});
    const i32 cell_size = std::max(1, node_value_or_default(*this, "size", 64));

    GenerateJobData job_data;
    job_data.process_fn = [color_a, color_b, cell_size](f32* data, i32 width, i32 height) {
        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x) {
                const bool use_a = ((x / cell_size) + (y / cell_size)) % 2 == 0;
                const auto& color = use_a ? color_a : color_b;
                const i64 idx = (static_cast<i64>(y) * width + x) * 4;
                data[idx] = color[0];
                data[idx + 1] = color[1];
                data[idx + 2] = color[2];
                data[idx + 3] = color[3];
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

ColorBarsNode::ColorBarsNode() = default;

NodePtr ColorBarsNode::copy() const {
    return std::make_shared<ColorBarsNode>();
}

void ColorBarsNode::value(const NodeValueTable&, const NodeGlobals&, NodeValueTable& output) const {
    GenerateJobData job_data;
    job_data.process_fn = [](f32* data, i32 width, i32 height) {
        static constexpr f32 kTopBars[7][3] = {
            {0.75f, 0.75f, 0.75f},
            {0.75f, 0.75f, 0.00f},
            {0.00f, 0.75f, 0.75f},
            {0.00f, 0.75f, 0.00f},
            {0.75f, 0.00f, 0.75f},
            {0.75f, 0.00f, 0.00f},
            {0.00f, 0.00f, 0.75f},
        };
        static constexpr f32 kMidBars[7][3] = {
            {0.00f, 0.00f, 0.75f},
            {0.00f, 0.00f, 0.00f},
            {0.75f, 0.00f, 0.75f},
            {0.00f, 0.00f, 0.00f},
            {0.00f, 0.75f, 0.75f},
            {0.00f, 0.00f, 0.00f},
            {0.75f, 0.75f, 0.75f},
        };

        const i32 top_height = height * 2 / 3;
        const i32 mid_height = height / 12;

        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x) {
                f32 r = 0.0f;
                f32 g = 0.0f;
                f32 b = 0.0f;

                if (y < top_height) {
                    const i32 bar = std::min(6, x * 7 / std::max(1, width));
                    r = kTopBars[bar][0];
                    g = kTopBars[bar][1];
                    b = kTopBars[bar][2];
                } else if (y < top_height + mid_height) {
                    const i32 bar = std::min(6, x * 7 / std::max(1, width));
                    r = kMidBars[bar][0];
                    g = kMidBars[bar][1];
                    b = kMidBars[bar][2];
                } else {
                    const f32 u = width > 0 ? static_cast<f32>(x) / static_cast<f32>(width) : 0.0f;
                    if (u < 1.0f / 6.0f) {
                        r = 0.0f;
                        g = 0.133f;
                        b = 0.298f;
                    } else if (u < 2.0f / 6.0f) {
                        r = g = b = 1.0f;
                    } else if (u < 3.0f / 6.0f) {
                        r = 0.196f;
                        g = 0.0f;
                        b = 0.298f;
                    } else if (u < 4.0f / 6.0f) {
                        r = g = b = 0.0f;
                    } else {
                        const f32 sub_u = (u - 4.0f / 6.0f) / (2.0f / 6.0f);
                        if (sub_u < 0.33f) {
                            r = g = b = 0.0f;
                        } else if (sub_u < 0.66f) {
                            r = g = b = 0.0f;
                        } else {
                            r = g = b = 0.035f;
                        }
                    }
                }

                const i64 idx = (static_cast<i64>(y) * width + x) * 4;
                data[idx] = r;
                data[idx + 1] = g;
                data[idx + 2] = b;
                data[idx + 3] = 1.0f;
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

NoiseNode::NoiseNode() {
    add_input({"scale",
               "Scale",
               ValueType::Float,
               NodeValue(ValueType::Float, 4.0f),
               false,
               true,
               false});
    add_input({"octaves",
               "Octaves",
               ValueType::Int,
               NodeValue(ValueType::Int, 6),
               false,
               true,
               false});
    add_input({"persistence",
               "Persistence",
               ValueType::Float,
               NodeValue(ValueType::Float, 0.5f),
               false,
               true,
               false});
    add_input({"lacunarity",
               "Lacunarity",
               ValueType::Float,
               NodeValue(ValueType::Float, 2.0f),
               false,
               true,
               false});
    add_input({"seed",
               "Seed",
               ValueType::Float,
               NodeValue(ValueType::Float, 0.0f),
               false,
               true,
               false});
    add_input({"colored",
               "Colored",
               ValueType::Bool,
               NodeValue(ValueType::Bool, false),
               false,
               false,
               false});
}

NodePtr NoiseNode::copy() const {
    return std::make_shared<NoiseNode>();
}

void NoiseNode::value(const NodeValueTable&, const NodeGlobals&, NodeValueTable& output) const {
    const f32 scale = node_value_or_default(*this, "scale", 4.0f);
    const i32 octaves = std::clamp(node_value_or_default(*this, "octaves", 6), 1, 16);
    const f32 persistence = node_value_or_default(*this, "persistence", 0.5f);
    const f32 lacunarity = node_value_or_default(*this, "lacunarity", 2.0f);
    const f32 seed = node_value_or_default(*this, "seed", 0.0f);
    const bool colored = node_value_or_default(*this, "colored", false);

    GenerateJobData job_data;
    job_data.process_fn = [scale, octaves, persistence, lacunarity, seed, colored](
                              f32* data, i32 width, i32 height) {
        const f32 inv_w = width > 0 ? 1.0f / static_cast<f32>(width) : 0.0f;
        const f32 inv_h = height > 0 ? 1.0f / static_cast<f32>(height) : 0.0f;

        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x) {
                const f32 u = static_cast<f32>(x) * inv_w * scale;
                const f32 v = static_cast<f32>(y) * inv_h * scale;
                const i64 idx = (static_cast<i64>(y) * width + x) * 4;

                if (colored) {
                    const f32 r =
                        fx::perlin_fbm_2d(u + seed, v, octaves, lacunarity, persistence) * 0.5f +
                        0.5f;
                    const f32 g = fx::perlin_fbm_2d(
                                      u + seed + 100.0f,
                                      v + 50.0f,
                                      octaves,
                                      lacunarity,
                                      persistence) *
                                      0.5f +
                                  0.5f;
                    const f32 b = fx::perlin_fbm_2d(
                                      u + seed + 200.0f,
                                      v + 100.0f,
                                      octaves,
                                      lacunarity,
                                      persistence) *
                                      0.5f +
                                  0.5f;
                    data[idx] = r;
                    data[idx + 1] = g;
                    data[idx + 2] = b;
                } else {
                    const f32 value =
                        fx::perlin_fbm_2d(u + seed, v, octaves, lacunarity, persistence) * 0.5f +
                        0.5f;
                    data[idx] = value;
                    data[idx + 1] = value;
                    data[idx + 2] = value;
                }

                data[idx + 3] = 1.0f;
            }
        }
    };

    RenderJob job;
    job.type = JobType::Generate;
    job.data = std::any(job_data);
    output.push("_job", NodeValue(ValueType::None, job));
}

} // namespace hola
