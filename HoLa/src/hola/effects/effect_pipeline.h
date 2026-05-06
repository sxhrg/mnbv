// hola/effects/effect_pipeline.h - 特效管线与节点图
// 对标 Premiere 效果控件 / Resolve 节点编辑器：
// - 效果节点图（DAG）
// - 参数系统（关键帧、表达式）
// - GPU 加速渲染管线
// - 内置效果（色彩校正、模糊、变换等）
// - 效果预设与序列化

#pragma once

#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <functional>
#include <variant>
#include <optional>
#include <cstdint>

namespace hola {

// Forward declarations from other modules
using i32 = std::int32_t;
using i64 = std::int64_t;
using u32 = std::uint32_t;
using f32 = float;
using f64 = double;

// ============================================================
// ParameterValue - variant type for effect parameters
// ============================================================
struct Vec2 { f32 x = 0, y = 0; };
struct Vec3 { f32 x = 0, y = 0, z = 0; };
struct Vec4 { f32 x = 0, y = 0, z = 0, w = 0; };
struct Color { f32 r = 0, g = 0, b = 0, a = 1.0f; };

using ParameterValue = std::variant<
    bool,
    i32,
    f32,
    f64,
    Vec2,
    Vec3,
    Vec4,
    Color,
    std::string
>;

enum class ParameterType : i32 {
    Bool    = 0,
    Int     = 1,
    Float   = 2,
    Double  = 3,
    Vec2    = 4,
    Vec3    = 5,
    Vec4    = 6,
    Color   = 7,
    String  = 8
};

// ============================================================
// Keyframe & KeyframeTrack
// ============================================================
enum class InterpolationType : i32 {
    Constant = 0,
    Linear   = 1,
    Bezier   = 2,
    Hold     = 3
};

struct Keyframe {
    f64            time  = 0.0;
    ParameterValue value;
    InterpolationType interpolation = InterpolationType::Linear;

    // Bezier tangent handles (normalized)
    Vec2 tangent_in  = {-0.25f, 0.0f};
    Vec2 tangent_out = { 0.25f, 0.0f};
};

class KeyframeTrack {
public:
    void add_keyframe(const Keyframe& kf);
    void remove_keyframe(std::size_t index);
    void clear();

    ParameterValue evaluate(f64 time) const;

    std::size_t           count() const { return keyframes_.size(); }
    const Keyframe&       at(std::size_t i) const { return keyframes_[i]; }
    Keyframe&             at(std::size_t i) { return keyframes_[i]; }
    const std::vector<Keyframe>& keyframes() const { return keyframes_; }

private:
    std::vector<Keyframe> keyframes_;  // sorted by time

    static f32 lerp_float(f32 a, f32 b, f32 t);
    static f32 bezier_eval(f32 p0, f32 p1, f32 p2, f32 p3, f32 t);
};

// ============================================================
// EffectParameter
// ============================================================
struct ParameterRange {
    ParameterValue min_value;
    ParameterValue max_value;
};

class EffectParameter {
public:
    std::string    name;
    std::string    display_name;
    ParameterType  type          = ParameterType::Float;
    ParameterValue default_value;
    ParameterValue current_value;
    std::optional<ParameterRange> range;
    bool           animatable    = true;
    bool           visible       = true;

    KeyframeTrack  keyframes;

    ParameterValue evaluate_at(f64 time) const;
    bool           is_animated() const { return keyframes.count() > 0; }
};

// ============================================================
// EffectNode - base class for all effect nodes
// ============================================================
enum class EffectCategory : i32 {
    ColorCorrection = 0,
    Blur            = 1,
    Transform       = 2,
    Keying          = 3,
    Stylize         = 4,
    Generate        = 5,
    Transition      = 6,
    Audio           = 7,
    Custom          = 8
};

struct PinDescriptor {
    std::string name;
    i32         index    = 0;
    bool        required = true;
};

class EffectNode {
public:
    virtual ~EffectNode() = default;

    // Identity
    std::string     id;
    std::string     name;
    std::string     display_name;
    EffectCategory  category = EffectCategory::Custom;
    bool            enabled  = true;
    f32             mix      = 1.0f;  // dry/wet mix

    // Parameters
    std::vector<EffectParameter> parameters;
    EffectParameter*       find_parameter(const std::string& name);
    const EffectParameter* find_parameter(const std::string& name) const;

    // Node graph pins
    std::vector<PinDescriptor> input_pins;
    std::vector<PinDescriptor> output_pins;

    // Processing
    virtual bool initialize(i32 width, i32 height) = 0;
    virtual bool process(const uint8_t* input, uint8_t* output,
                         i32 width, i32 height, i32 channels,
                         f64 time) = 0;
    virtual void release() {}

    // Serialization
    virtual std::string serialize() const;
    virtual bool deserialize(const std::string& data);
};

// ============================================================
// Built-in effect nodes
// ============================================================
class ColorCorrectionNode : public EffectNode {
public:
    ColorCorrectionNode();
    bool initialize(i32 width, i32 height) override;
    bool process(const uint8_t* input, uint8_t* output,
                 i32 width, i32 height, i32 channels,
                 f64 time) override;
};

class GaussianBlurNode : public EffectNode {
public:
    GaussianBlurNode();
    bool initialize(i32 width, i32 height) override;
    bool process(const uint8_t* input, uint8_t* output,
                 i32 width, i32 height, i32 channels,
                 f64 time) override;
private:
    std::vector<f32> kernel_;
    void build_kernel(f32 radius);
};

class TransformNode : public EffectNode {
public:
    TransformNode();
    bool initialize(i32 width, i32 height) override;
    bool process(const uint8_t* input, uint8_t* output,
                 i32 width, i32 height, i32 channels,
                 f64 time) override;
};

class ChromaKeyNode : public EffectNode {
public:
    ChromaKeyNode();
    bool initialize(i32 width, i32 height) override;
    bool process(const uint8_t* input, uint8_t* output,
                 i32 width, i32 height, i32 channels,
                 f64 time) override;
};

// ============================================================
// NodeConnection - edge in the effect graph
// ============================================================
struct NodeConnection {
    std::string source_node_id;
    i32         source_pin = 0;
    std::string target_node_id;
    i32         target_pin = 0;
};

// ============================================================
// EffectGraph - DAG of effect nodes
// ============================================================
class EffectGraph {
public:
    // Node management
    void add_node(std::shared_ptr<EffectNode> node);
    void remove_node(const std::string& node_id);
    EffectNode* find_node(const std::string& node_id);
    const std::vector<std::shared_ptr<EffectNode>>& nodes() const { return nodes_; }

    // Connection management
    bool connect(const std::string& src_id, i32 src_pin,
                 const std::string& dst_id, i32 dst_pin);
    void disconnect(const std::string& src_id, i32 src_pin,
                    const std::string& dst_id, i32 dst_pin);
    const std::vector<NodeConnection>& connections() const { return connections_; }

    // Topology
    std::vector<EffectNode*> topological_sort() const;
    bool has_cycle() const;
    std::vector<EffectNode*> get_inputs_for(const std::string& node_id) const;

    // Serialization
    std::string serialize() const;
    bool deserialize(const std::string& data);

private:
    std::vector<std::shared_ptr<EffectNode>> nodes_;
    std::vector<NodeConnection>              connections_;

    bool dfs_has_cycle(const std::string& node_id,
                       std::unordered_map<std::string, i32>& visited) const;
};

// ============================================================
// EffectPipeline - processes a graph for a clip
// ============================================================
struct RenderContext {
    i32 width    = 1920;
    i32 height   = 1080;
    i32 channels = 4;
    f64 time     = 0.0;
    f64 duration = 0.0;
    bool use_gpu = false;
};

class EffectPipeline {
public:
    EffectPipeline();

    void set_graph(std::shared_ptr<EffectGraph> graph);
    EffectGraph* graph() { return graph_.get(); }

    bool initialize(const RenderContext& ctx);
    bool render(const uint8_t* input, uint8_t* output, const RenderContext& ctx);
    void release();

    // Quick single-effect apply
    static bool apply_single(EffectNode& node,
                             const uint8_t* input,
                             uint8_t* output,
                             const RenderContext& ctx);

private:
    std::shared_ptr<EffectGraph>  graph_;
    std::vector<EffectNode*>      sorted_nodes_;
    std::vector<std::vector<uint8_t>> intermediate_buffers_;
    bool initialized_ = false;
};

// ============================================================
// EffectPreset - saved parameter configurations
// ============================================================
struct EffectPreset {
    std::string name;
    std::string description;
    std::string effect_type_id;
    std::vector<std::pair<std::string, ParameterValue>> parameter_values;

    std::string serialize() const;
    static std::optional<EffectPreset> deserialize(const std::string& data);
};

class EffectPresetLibrary {
public:
    void add_preset(const EffectPreset& preset);
    void remove_preset(const std::string& name);
    const EffectPreset* find_preset(const std::string& name) const;
    std::vector<const EffectPreset*> list_presets(const std::string& effect_type_id) const;

    bool save_to_file(const std::string& path) const;
    bool load_from_file(const std::string& path);

private:
    std::vector<EffectPreset> presets_;
};

// ============================================================
// EffectRegistry - factory for effect nodes
// ============================================================
class EffectRegistry {
public:
    using FactoryFunc = std::function<std::shared_ptr<EffectNode>()>;

    static EffectRegistry& instance();

    void register_effect(const std::string& type_id, FactoryFunc factory);
    std::shared_ptr<EffectNode> create(const std::string& type_id) const;
    std::vector<std::string> registered_types() const;

private:
    EffectRegistry() = default;
    std::unordered_map<std::string, FactoryFunc> factories_;
};

} // namespace hola
