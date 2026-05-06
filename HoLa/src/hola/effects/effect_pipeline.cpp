// hola/effects/effect_pipeline.cpp - 特效管线实现
// 关键帧插值、节点图拓扑排序、内置效果处理、管线渲染

#include "effect_pipeline.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <queue>
#include <stack>

namespace hola {

// ============================================================
// KeyframeTrack
// ============================================================
void KeyframeTrack::add_keyframe(const Keyframe& kf) {
    // Insert sorted by time
    auto it = std::lower_bound(keyframes_.begin(), keyframes_.end(), kf,
        [](const Keyframe& a, const Keyframe& b) { return a.time < b.time; });

    // If a keyframe at the same time exists, replace it
    if (it != keyframes_.end() && std::abs(it->time - kf.time) < 1e-9) {
        *it = kf;
    } else {
        keyframes_.insert(it, kf);
    }
}

void KeyframeTrack::remove_keyframe(std::size_t index) {
    if (index < keyframes_.size()) {
        keyframes_.erase(keyframes_.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

void KeyframeTrack::clear() {
    keyframes_.clear();
}

f32 KeyframeTrack::lerp_float(f32 a, f32 b, f32 t) {
    return a + (b - a) * t;
}

f32 KeyframeTrack::bezier_eval(f32 p0, f32 p1, f32 p2, f32 p3, f32 t) {
    f32 u  = 1.0f - t;
    f32 u2 = u * u;
    f32 u3 = u2 * u;
    f32 t2 = t * t;
    f32 t3 = t2 * t;
    return u3 * p0 + 3.0f * u2 * t * p1 + 3.0f * u * t2 * p2 + t3 * p3;
}

ParameterValue KeyframeTrack::evaluate(f64 time) const {
    if (keyframes_.empty()) {
        return f32(0.0f);
    }

    if (keyframes_.size() == 1) {
        return keyframes_[0].value;
    }

    // Before first keyframe
    if (time <= keyframes_.front().time) {
        return keyframes_.front().value;
    }

    // After last keyframe
    if (time >= keyframes_.back().time) {
        return keyframes_.back().value;
    }

    // Find the two surrounding keyframes
    std::size_t idx = 0;
    for (std::size_t i = 0; i < keyframes_.size() - 1; ++i) {
        if (time >= keyframes_[i].time && time < keyframes_[i + 1].time) {
            idx = i;
            break;
        }
    }

    const auto& kf0 = keyframes_[idx];
    const auto& kf1 = keyframes_[idx + 1];

    f64 segment_duration = kf1.time - kf0.time;
    f32 t = (segment_duration > 0)
        ? static_cast<f32>((time - kf0.time) / segment_duration)
        : 0.0f;

    // Only interpolate float values for now
    auto get_float = [](const ParameterValue& v) -> f32 {
        if (auto* pf = std::get_if<f32>(&v)) return *pf;
        if (auto* pd = std::get_if<f64>(&v)) return static_cast<f32>(*pd);
        if (auto* pi = std::get_if<i32>(&v)) return static_cast<f32>(*pi);
        return 0.0f;
    };

    f32 v0 = get_float(kf0.value);
    f32 v1 = get_float(kf1.value);

    switch (kf0.interpolation) {
    case InterpolationType::Constant:
    case InterpolationType::Hold:
        return kf0.value;

    case InterpolationType::Linear:
        return lerp_float(v0, v1, t);

    case InterpolationType::Bezier: {
        f32 cp1 = v0 + kf0.tangent_out.y;
        f32 cp2 = v1 + kf1.tangent_in.y;
        return bezier_eval(v0, cp1, cp2, v1, t);
    }
    }

    return lerp_float(v0, v1, t);
}

// ============================================================
// EffectParameter
// ============================================================
ParameterValue EffectParameter::evaluate_at(f64 time) const {
    if (keyframes.count() > 0) {
        return keyframes.evaluate(time);
    }
    return current_value;
}

// ============================================================
// EffectNode
// ============================================================
EffectParameter* EffectNode::find_parameter(const std::string& param_name) {
    for (auto& p : parameters) {
        if (p.name == param_name) return &p;
    }
    return nullptr;
}

const EffectParameter* EffectNode::find_parameter(const std::string& param_name) const {
    for (const auto& p : parameters) {
        if (p.name == param_name) return &p;
    }
    return nullptr;
}

std::string EffectNode::serialize() const {
    // Simplified serialization: name=value pairs
    std::ostringstream oss;
    oss << "node:" << id << '\n';
    oss << "name:" << name << '\n';
    oss << "enabled:" << (enabled ? "1" : "0") << '\n';
    oss << "mix:" << mix << '\n';
    for (const auto& p : parameters) {
        oss << "param:" << p.name << "=";
        if (auto* v = std::get_if<f32>(&p.current_value)) {
            oss << *v;
        } else if (auto* v = std::get_if<i32>(&p.current_value)) {
            oss << *v;
        } else if (auto* v = std::get_if<bool>(&p.current_value)) {
            oss << (*v ? "true" : "false");
        }
        oss << '\n';
    }
    return oss.str();
}

bool EffectNode::deserialize(const std::string& /* data */) {
    // Placeholder - full implementation would parse the serialized format
    return true;
}

// ============================================================
// ColorCorrectionNode
// ============================================================
ColorCorrectionNode::ColorCorrectionNode() {
    id = "color_correction";
    name = "Color Correction";
    display_name = "Color Correction";
    category = EffectCategory::ColorCorrection;

    input_pins.push_back({"input", 0, true});
    output_pins.push_back({"output", 0, true});

    // Parameters: brightness, contrast, saturation, hue_shift
    EffectParameter brightness;
    brightness.name = "brightness";
    brightness.display_name = "Brightness";
    brightness.type = ParameterType::Float;
    brightness.default_value = 0.0f;
    brightness.current_value = 0.0f;
    brightness.range = ParameterRange{-1.0f, 1.0f};
    parameters.push_back(brightness);

    EffectParameter contrast;
    contrast.name = "contrast";
    contrast.display_name = "Contrast";
    contrast.type = ParameterType::Float;
    contrast.default_value = 1.0f;
    contrast.current_value = 1.0f;
    contrast.range = ParameterRange{0.0f, 3.0f};
    parameters.push_back(contrast);

    EffectParameter saturation;
    saturation.name = "saturation";
    saturation.display_name = "Saturation";
    saturation.type = ParameterType::Float;
    saturation.default_value = 1.0f;
    saturation.current_value = 1.0f;
    saturation.range = ParameterRange{0.0f, 3.0f};
    parameters.push_back(saturation);

    EffectParameter hue_shift;
    hue_shift.name = "hue_shift";
    hue_shift.display_name = "Hue Shift";
    hue_shift.type = ParameterType::Float;
    hue_shift.default_value = 0.0f;
    hue_shift.current_value = 0.0f;
    hue_shift.range = ParameterRange{-180.0f, 180.0f};
    parameters.push_back(hue_shift);
}

bool ColorCorrectionNode::initialize(i32 /* width */, i32 /* height */) {
    return true;
}

bool ColorCorrectionNode::process(const uint8_t* input, uint8_t* output,
                                  i32 width, i32 height, i32 channels,
                                  f64 time) {
    if (!input || !output) return false;

    f32 bright = std::get<f32>(find_parameter("brightness")->evaluate_at(time));
    f32 contr  = std::get<f32>(find_parameter("contrast")->evaluate_at(time));
    f32 sat    = std::get<f32>(find_parameter("saturation")->evaluate_at(time));

    i32 pixel_count = width * height;
    for (i32 i = 0; i < pixel_count; ++i) {
        const uint8_t* src = input  + i * channels;
        uint8_t*       dst = output + i * channels;

        // Convert to float [0,1]
        f32 r = src[0] / 255.0f;
        f32 g = src[1] / 255.0f;
        f32 b = src[2] / 255.0f;

        // Brightness
        r += bright;
        g += bright;
        b += bright;

        // Contrast (around 0.5 midpoint)
        r = (r - 0.5f) * contr + 0.5f;
        g = (g - 0.5f) * contr + 0.5f;
        b = (b - 0.5f) * contr + 0.5f;

        // Saturation (luminance-based)
        f32 lum = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        r = lum + (r - lum) * sat;
        g = lum + (g - lum) * sat;
        b = lum + (b - lum) * sat;

        // Clamp and write
        auto clamp01 = [](f32 v) -> uint8_t {
            if (v < 0.0f) v = 0.0f;
            if (v > 1.0f) v = 1.0f;
            return static_cast<uint8_t>(v * 255.0f + 0.5f);
        };

        dst[0] = clamp01(r);
        dst[1] = clamp01(g);
        dst[2] = clamp01(b);
        if (channels >= 4) dst[3] = src[3];  // preserve alpha
    }

    return true;
}

// ============================================================
// GaussianBlurNode
// ============================================================
GaussianBlurNode::GaussianBlurNode() {
    id = "gaussian_blur";
    name = "Gaussian Blur";
    display_name = "Gaussian Blur";
    category = EffectCategory::Blur;

    input_pins.push_back({"input", 0, true});
    output_pins.push_back({"output", 0, true});

    EffectParameter radius;
    radius.name = "radius";
    radius.display_name = "Radius";
    radius.type = ParameterType::Float;
    radius.default_value = 5.0f;
    radius.current_value = 5.0f;
    radius.range = ParameterRange{0.0f, 100.0f};
    parameters.push_back(radius);

    EffectParameter iterations;
    iterations.name = "iterations";
    iterations.display_name = "Iterations";
    iterations.type = ParameterType::Int;
    iterations.default_value = 1;
    iterations.current_value = 1;
    iterations.range = ParameterRange{1, 5};
    parameters.push_back(iterations);
}

bool GaussianBlurNode::initialize(i32 /* width */, i32 /* height */) {
    f32 r = std::get<f32>(find_parameter("radius")->current_value);
    build_kernel(r);
    return true;
}

void GaussianBlurNode::build_kernel(f32 radius) {
    if (radius < 0.5f) {
        kernel_.clear();
        kernel_.push_back(1.0f);
        return;
    }

    i32 size = static_cast<i32>(std::ceil(radius * 3.0f)) * 2 + 1;
    kernel_.resize(static_cast<std::size_t>(size));

    f32 sigma = radius;
    f32 sum = 0.0f;
    i32 half = size / 2;

    for (i32 i = 0; i < size; ++i) {
        f32 x = static_cast<f32>(i - half);
        kernel_[static_cast<std::size_t>(i)] = std::exp(-(x * x) / (2.0f * sigma * sigma));
        sum += kernel_[static_cast<std::size_t>(i)];
    }

    // Normalize
    if (sum > 0.0f) {
        for (auto& v : kernel_) v /= sum;
    }
}

bool GaussianBlurNode::process(const uint8_t* input, uint8_t* output,
                               i32 width, i32 height, i32 channels,
                               f64 time) {
    if (!input || !output) return false;

    f32 radius = std::get<f32>(find_parameter("radius")->evaluate_at(time));
    build_kernel(radius);

    if (kernel_.empty()) {
        std::memcpy(output, input, static_cast<std::size_t>(width * height * channels));
        return true;
    }

    i32 ksize = static_cast<i32>(kernel_.size());
    i32 half  = ksize / 2;

    // Temporary buffer for horizontal pass
    std::vector<uint8_t> temp(static_cast<std::size_t>(width * height * channels));

    // Horizontal pass
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            for (i32 c = 0; c < channels; ++c) {
                f32 sum = 0.0f;
                for (i32 k = 0; k < ksize; ++k) {
                    i32 sx = x + k - half;
                    if (sx < 0) sx = 0;
                    if (sx >= width) sx = width - 1;
                    sum += input[(y * width + sx) * channels + c]
                         * kernel_[static_cast<std::size_t>(k)];
                }
                temp[static_cast<std::size_t>((y * width + x) * channels + c)]
                    = static_cast<uint8_t>(std::min(std::max(sum, 0.0f), 255.0f));
            }
        }
    }

    // Vertical pass
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            for (i32 c = 0; c < channels; ++c) {
                f32 sum = 0.0f;
                for (i32 k = 0; k < ksize; ++k) {
                    i32 sy = y + k - half;
                    if (sy < 0) sy = 0;
                    if (sy >= height) sy = height - 1;
                    sum += temp[static_cast<std::size_t>((sy * width + x) * channels + c)]
                         * kernel_[static_cast<std::size_t>(k)];
                }
                output[(y * width + x) * channels + c]
                    = static_cast<uint8_t>(std::min(std::max(sum, 0.0f), 255.0f));
            }
        }
    }

    return true;
}

// ============================================================
// TransformNode
// ============================================================
TransformNode::TransformNode() {
    id = "transform";
    name = "Transform";
    display_name = "Transform";
    category = EffectCategory::Transform;

    input_pins.push_back({"input", 0, true});
    output_pins.push_back({"output", 0, true});

    EffectParameter pos_x;
    pos_x.name = "position_x";
    pos_x.display_name = "Position X";
    pos_x.type = ParameterType::Float;
    pos_x.default_value = 0.0f;
    pos_x.current_value = 0.0f;
    parameters.push_back(pos_x);

    EffectParameter pos_y;
    pos_y.name = "position_y";
    pos_y.display_name = "Position Y";
    pos_y.type = ParameterType::Float;
    pos_y.default_value = 0.0f;
    pos_y.current_value = 0.0f;
    parameters.push_back(pos_y);

    EffectParameter scale;
    scale.name = "scale";
    scale.display_name = "Scale";
    scale.type = ParameterType::Float;
    scale.default_value = 1.0f;
    scale.current_value = 1.0f;
    scale.range = ParameterRange{0.01f, 10.0f};
    parameters.push_back(scale);

    EffectParameter rotation;
    rotation.name = "rotation";
    rotation.display_name = "Rotation";
    rotation.type = ParameterType::Float;
    rotation.default_value = 0.0f;
    rotation.current_value = 0.0f;
    rotation.range = ParameterRange{-360.0f, 360.0f};
    parameters.push_back(rotation);
}

bool TransformNode::initialize(i32 /* width */, i32 /* height */) {
    return true;
}

bool TransformNode::process(const uint8_t* input, uint8_t* output,
                            i32 width, i32 height, i32 channels,
                            f64 time) {
    if (!input || !output) return false;

    f32 px    = std::get<f32>(find_parameter("position_x")->evaluate_at(time));
    f32 py    = std::get<f32>(find_parameter("position_y")->evaluate_at(time));
    f32 sc    = std::get<f32>(find_parameter("scale")->evaluate_at(time));
    f32 rot   = std::get<f32>(find_parameter("rotation")->evaluate_at(time));

    f32 rad   = rot * 3.14159265f / 180.0f;
    f32 cos_r = std::cos(rad);
    f32 sin_r = std::sin(rad);

    f32 cx = width  * 0.5f;
    f32 cy = height * 0.5f;

    std::memset(output, 0, static_cast<std::size_t>(width * height * channels));

    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            f32 dx = x - cx - px;
            f32 dy = y - cy - py;

            f32 rx = dx * cos_r + dy * sin_r;
            f32 ry = -dx * sin_r + dy * cos_r;

            rx /= sc;
            ry /= sc;

            i32 src_x = static_cast<i32>(rx + cx);
            i32 src_y = static_cast<i32>(ry + cy);

            if (src_x >= 0 && src_x < width && src_y >= 0 && src_y < height) {
                const uint8_t* sp = input  + (src_y * width + src_x) * channels;
                uint8_t*       dp = output + (y * width + x) * channels;
                for (i32 c = 0; c < channels; ++c) {
                    dp[c] = sp[c];
                }
            }
        }
    }

    return true;
}

// ============================================================
// ChromaKeyNode
// ============================================================
ChromaKeyNode::ChromaKeyNode() {
    id = "chroma_key";
    name = "Chroma Key";
    display_name = "Chroma Key";
    category = EffectCategory::Keying;

    input_pins.push_back({"input", 0, true});
    output_pins.push_back({"output", 0, true});

    EffectParameter key_color;
    key_color.name = "key_color";
    key_color.display_name = "Key Color";
    key_color.type = ParameterType::Color;
    key_color.default_value = Color{0.0f, 1.0f, 0.0f, 1.0f};
    key_color.current_value = Color{0.0f, 1.0f, 0.0f, 1.0f};
    key_color.animatable = false;
    parameters.push_back(key_color);

    EffectParameter tolerance;
    tolerance.name = "tolerance";
    tolerance.display_name = "Tolerance";
    tolerance.type = ParameterType::Float;
    tolerance.default_value = 0.3f;
    tolerance.current_value = 0.3f;
    tolerance.range = ParameterRange{0.0f, 1.0f};
    parameters.push_back(tolerance);

    EffectParameter softness;
    softness.name = "softness";
    softness.display_name = "Edge Softness";
    softness.type = ParameterType::Float;
    softness.default_value = 0.1f;
    softness.current_value = 0.1f;
    softness.range = ParameterRange{0.0f, 0.5f};
    parameters.push_back(softness);
}

bool ChromaKeyNode::initialize(i32 /* width */, i32 /* height */) {
    return true;
}

bool ChromaKeyNode::process(const uint8_t* input, uint8_t* output,
                            i32 width, i32 height, i32 channels,
                            f64 time) {
    if (!input || !output || channels < 4) return false;

    Color kc = std::get<Color>(find_parameter("key_color")->current_value);
    f32 tol  = std::get<f32>(find_parameter("tolerance")->evaluate_at(time));
    f32 soft = std::get<f32>(find_parameter("softness")->evaluate_at(time));

    i32 pixel_count = width * height;
    for (i32 i = 0; i < pixel_count; ++i) {
        const uint8_t* src = input  + i * channels;
        uint8_t*       dst = output + i * channels;

        f32 r = src[0] / 255.0f;
        f32 g = src[1] / 255.0f;
        f32 b = src[2] / 255.0f;

        // Color distance in RGB space
        f32 dr = r - kc.r;
        f32 dg = g - kc.g;
        f32 db = b - kc.b;
        f32 dist = std::sqrt(dr * dr + dg * dg + db * db);

        f32 alpha = 1.0f;
        if (dist < tol) {
            alpha = 0.0f;
        } else if (dist < tol + soft) {
            alpha = (dist - tol) / soft;
        }

        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = static_cast<uint8_t>(alpha * src[3]);
    }

    return true;
}

// ============================================================
// EffectGraph
// ============================================================
void EffectGraph::add_node(std::shared_ptr<EffectNode> node) {
    nodes_.push_back(std::move(node));
}

void EffectGraph::remove_node(const std::string& node_id) {
    // Remove connections involving this node
    connections_.erase(
        std::remove_if(connections_.begin(), connections_.end(),
            [&](const NodeConnection& c) {
                return c.source_node_id == node_id || c.target_node_id == node_id;
            }),
        connections_.end());

    // Remove the node
    nodes_.erase(
        std::remove_if(nodes_.begin(), nodes_.end(),
            [&](const std::shared_ptr<EffectNode>& n) { return n->id == node_id; }),
        nodes_.end());
}

EffectNode* EffectGraph::find_node(const std::string& node_id) {
    for (auto& n : nodes_) {
        if (n->id == node_id) return n.get();
    }
    return nullptr;
}

bool EffectGraph::connect(const std::string& src_id, i32 src_pin,
                          const std::string& dst_id, i32 dst_pin) {
    // Verify nodes exist
    if (!find_node(src_id) || !find_node(dst_id)) return false;

    // Check for duplicate connection
    for (const auto& c : connections_) {
        if (c.source_node_id == src_id && c.source_pin == src_pin
            && c.target_node_id == dst_id && c.target_pin == dst_pin) {
            return false;  // already connected
        }
    }

    NodeConnection conn;
    conn.source_node_id = src_id;
    conn.source_pin     = src_pin;
    conn.target_node_id = dst_id;
    conn.target_pin     = dst_pin;

    connections_.push_back(conn);

    // Check for cycles
    if (has_cycle()) {
        connections_.pop_back();
        return false;
    }

    return true;
}

void EffectGraph::disconnect(const std::string& src_id, i32 src_pin,
                             const std::string& dst_id, i32 dst_pin) {
    connections_.erase(
        std::remove_if(connections_.begin(), connections_.end(),
            [&](const NodeConnection& c) {
                return c.source_node_id == src_id && c.source_pin == src_pin
                    && c.target_node_id == dst_id && c.target_pin == dst_pin;
            }),
        connections_.end());
}

bool EffectGraph::has_cycle() const {
    // DFS-based cycle detection
    // visited: 0 = unvisited, 1 = in progress, 2 = done
    std::unordered_map<std::string, i32> visited;
    for (const auto& n : nodes_) {
        visited[n->id] = 0;
    }

    for (const auto& n : nodes_) {
        if (visited[n->id] == 0) {
            if (dfs_has_cycle(n->id, visited)) return true;
        }
    }
    return false;
}

bool EffectGraph::dfs_has_cycle(const std::string& node_id,
                                std::unordered_map<std::string, i32>& visited) const {
    visited[node_id] = 1;  // in progress

    for (const auto& c : connections_) {
        if (c.source_node_id == node_id) {
            if (visited[c.target_node_id] == 1) return true;  // back edge
            if (visited[c.target_node_id] == 0) {
                if (dfs_has_cycle(c.target_node_id, visited)) return true;
            }
        }
    }

    visited[node_id] = 2;  // done
    return false;
}

std::vector<EffectNode*> EffectGraph::topological_sort() const {
    // Kahn's algorithm
    std::unordered_map<std::string, i32> in_degree;
    for (const auto& n : nodes_) {
        in_degree[n->id] = 0;
    }
    for (const auto& c : connections_) {
        in_degree[c.target_node_id]++;
    }

    std::queue<std::string> queue;
    for (const auto& [id, deg] : in_degree) {
        if (deg == 0) queue.push(id);
    }

    std::vector<EffectNode*> result;
    while (!queue.empty()) {
        std::string current = queue.front();
        queue.pop();

        for (const auto& n : nodes_) {
            if (n->id == current) {
                result.push_back(n.get());
                break;
            }
        }

        for (const auto& c : connections_) {
            if (c.source_node_id == current) {
                in_degree[c.target_node_id]--;
                if (in_degree[c.target_node_id] == 0) {
                    queue.push(c.target_node_id);
                }
            }
        }
    }

    return result;
}

std::vector<EffectNode*> EffectGraph::get_inputs_for(const std::string& node_id) const {
    std::vector<EffectNode*> inputs;
    for (const auto& c : connections_) {
        if (c.target_node_id == node_id) {
            for (const auto& n : nodes_) {
                if (n->id == c.source_node_id) {
                    inputs.push_back(n.get());
                    break;
                }
            }
        }
    }
    return inputs;
}

std::string EffectGraph::serialize() const {
    std::ostringstream oss;
    oss << "graph\n";
    for (const auto& n : nodes_) {
        oss << n->serialize();
    }
    for (const auto& c : connections_) {
        oss << "conn:" << c.source_node_id << ":" << c.source_pin
            << "->" << c.target_node_id << ":" << c.target_pin << '\n';
    }
    return oss.str();
}

bool EffectGraph::deserialize(const std::string& /* data */) {
    // Placeholder
    return true;
}

// ============================================================
// EffectPipeline
// ============================================================
EffectPipeline::EffectPipeline() = default;

void EffectPipeline::set_graph(std::shared_ptr<EffectGraph> graph) {
    graph_ = std::move(graph);
    initialized_ = false;
}

bool EffectPipeline::initialize(const RenderContext& ctx) {
    if (!graph_) return false;

    sorted_nodes_ = graph_->topological_sort();

    // Create intermediate buffers for each node
    intermediate_buffers_.clear();
    std::size_t buf_size = static_cast<std::size_t>(ctx.width * ctx.height * ctx.channels);
    for (std::size_t i = 0; i < sorted_nodes_.size(); ++i) {
        intermediate_buffers_.emplace_back(buf_size, 0);
        sorted_nodes_[i]->initialize(ctx.width, ctx.height);
    }

    initialized_ = true;
    return true;
}

bool EffectPipeline::render(const uint8_t* input, uint8_t* output,
                            const RenderContext& ctx) {
    if (!initialized_ || sorted_nodes_.empty()) {
        // Pass through
        if (input && output) {
            std::memcpy(output, input,
                static_cast<std::size_t>(ctx.width * ctx.height * ctx.channels));
        }
        return true;
    }

    const uint8_t* current_input = input;

    for (std::size_t i = 0; i < sorted_nodes_.size(); ++i) {
        auto* node = sorted_nodes_[i];
        if (!node->enabled) {
            // Skip disabled nodes, pass through
            if (i + 1 < sorted_nodes_.size()) {
                std::memcpy(intermediate_buffers_[i].data(), current_input,
                    intermediate_buffers_[i].size());
            }
            continue;
        }

        // Determine output buffer
        uint8_t* node_output = (i + 1 < sorted_nodes_.size())
            ? intermediate_buffers_[i].data()
            : output;

        bool ok = node->process(current_input, node_output,
                                ctx.width, ctx.height, ctx.channels, ctx.time);
        if (!ok) return false;

        // Apply mix (blend with original)
        if (node->mix < 1.0f && node->mix >= 0.0f) {
            std::size_t total = static_cast<std::size_t>(ctx.width * ctx.height * ctx.channels);
            f32 m = node->mix;
            f32 inv_m = 1.0f - m;
            for (std::size_t j = 0; j < total; ++j) {
                node_output[j] = static_cast<uint8_t>(
                    current_input[j] * inv_m + node_output[j] * m);
            }
        }

        current_input = node_output;
    }

    // If last output was not the final output buffer, copy
    if (current_input != output) {
        std::memcpy(output, current_input,
            static_cast<std::size_t>(ctx.width * ctx.height * ctx.channels));
    }

    return true;
}

void EffectPipeline::release() {
    for (auto* node : sorted_nodes_) {
        node->release();
    }
    intermediate_buffers_.clear();
    sorted_nodes_.clear();
    initialized_ = false;
}

bool EffectPipeline::apply_single(EffectNode& node,
                                  const uint8_t* input,
                                  uint8_t* output,
                                  const RenderContext& ctx) {
    node.initialize(ctx.width, ctx.height);
    return node.process(input, output, ctx.width, ctx.height, ctx.channels, ctx.time);
}

// ============================================================
// EffectPreset
// ============================================================
std::string EffectPreset::serialize() const {
    std::ostringstream oss;
    oss << "preset:" << name << '\n';
    oss << "desc:" << description << '\n';
    oss << "type:" << effect_type_id << '\n';
    for (const auto& [pname, pval] : parameter_values) {
        oss << "pval:" << pname << "=";
        if (auto* v = std::get_if<f32>(&pval)) oss << *v;
        else if (auto* v = std::get_if<i32>(&pval)) oss << *v;
        oss << '\n';
    }
    return oss.str();
}

std::optional<EffectPreset> EffectPreset::deserialize(const std::string& /* data */) {
    // Placeholder
    return std::nullopt;
}

// ============================================================
// EffectPresetLibrary
// ============================================================
void EffectPresetLibrary::add_preset(const EffectPreset& preset) {
    presets_.push_back(preset);
}

void EffectPresetLibrary::remove_preset(const std::string& preset_name) {
    presets_.erase(
        std::remove_if(presets_.begin(), presets_.end(),
            [&](const EffectPreset& p) { return p.name == preset_name; }),
        presets_.end());
}

const EffectPreset* EffectPresetLibrary::find_preset(const std::string& preset_name) const {
    for (const auto& p : presets_) {
        if (p.name == preset_name) return &p;
    }
    return nullptr;
}

std::vector<const EffectPreset*> EffectPresetLibrary::list_presets(
        const std::string& effect_type_id) const {
    std::vector<const EffectPreset*> result;
    for (const auto& p : presets_) {
        if (p.effect_type_id == effect_type_id) {
            result.push_back(&p);
        }
    }
    return result;
}

bool EffectPresetLibrary::save_to_file(const std::string& path) const {
    std::ofstream ofs(path);
    if (!ofs.is_open()) return false;
    for (const auto& p : presets_) {
        ofs << p.serialize() << "---\n";
    }
    return ofs.good();
}

bool EffectPresetLibrary::load_from_file(const std::string& /* path */) {
    // Placeholder
    return true;
}

// ============================================================
// EffectRegistry
// ============================================================
EffectRegistry& EffectRegistry::instance() {
    static EffectRegistry reg;
    return reg;
}

void EffectRegistry::register_effect(const std::string& type_id, FactoryFunc factory) {
    factories_[type_id] = std::move(factory);
}

std::shared_ptr<EffectNode> EffectRegistry::create(const std::string& type_id) const {
    auto it = factories_.find(type_id);
    if (it != factories_.end()) {
        return it->second();
    }
    return nullptr;
}

std::vector<std::string> EffectRegistry::registered_types() const {
    std::vector<std::string> types;
    types.reserve(factories_.size());
    for (const auto& [id, _] : factories_) {
        types.push_back(id);
    }
    return types;
}

} // namespace hola
