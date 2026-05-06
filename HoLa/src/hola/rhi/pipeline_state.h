#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/rhi/descriptor.h"
#include <string>
#include <vector>
#include <memory>
#include <array>

namespace hola::rhi {

// --- Shader stage ---

enum class ShaderStage : i32 {
    Vertex,
    Fragment,
    Compute,
    Geometry,
};

const char* shader_stage_name(ShaderStage stage);

struct ShaderModule {
    ShaderStage stage = ShaderStage::Vertex;
    std::string entry_point = "main";
    std::vector<u8> bytecode;       // SPIR-V or equivalent
    std::string name;               // debug name
};

// Specialization constant for compute pipelines
struct SpecializationConstant {
    u32 constant_id = 0;
    u32 offset = 0;
    u32 size = 0;
    std::vector<u8> data;
};

// --- Vertex input ---

enum class VertexFormat : i32 {
    Float,
    Float2,
    Float3,
    Float4,
    Int,
    Int2,
    Int3,
    Int4,
    UNorm8x4,
};

i32 vertex_format_size(VertexFormat fmt);

enum class VertexInputRate : i32 {
    Vertex,
    Instance,
};

struct VertexBinding {
    u32 binding = 0;
    u32 stride = 0;
    VertexInputRate input_rate = VertexInputRate::Vertex;
};

struct VertexAttribute {
    u32 location = 0;
    u32 binding = 0;
    VertexFormat format = VertexFormat::Float3;
    u32 offset = 0;
};

struct VertexInputState {
    std::vector<VertexBinding> bindings;
    std::vector<VertexAttribute> attributes;
};

// --- Rasterization ---

enum class PolygonMode : i32 { Fill, Line, Point };
enum class CullMode : i32 { None, Front, Back, FrontAndBack };
enum class FrontFace : i32 { CounterClockwise, Clockwise };

struct RasterizationState {
    PolygonMode polygon_mode = PolygonMode::Fill;
    CullMode cull_mode = CullMode::Back;
    FrontFace front_face = FrontFace::CounterClockwise;
    bool depth_clamp_enable = false;
    bool rasterizer_discard = false;
    f32 line_width = 1.0f;
    f32 depth_bias_constant = 0.0f;
    f32 depth_bias_slope = 0.0f;
    f32 depth_bias_clamp = 0.0f;
};

// --- Depth/stencil ---

enum class CompareOp : i32 {
    Never, Less, Equal, LessOrEqual,
    Greater, NotEqual, GreaterOrEqual, Always,
};

enum class StencilOp : i32 {
    Keep, Zero, Replace, IncrementClamp,
    DecrementClamp, Invert, IncrementWrap, DecrementWrap,
};

struct StencilOpState {
    StencilOp fail_op = StencilOp::Keep;
    StencilOp pass_op = StencilOp::Keep;
    StencilOp depth_fail_op = StencilOp::Keep;
    CompareOp compare_op = CompareOp::Always;
    u32 compare_mask = 0xFF;
    u32 write_mask = 0xFF;
    u32 reference = 0;
};

struct DepthStencilState {
    bool depth_test_enable = true;
    bool depth_write_enable = true;
    CompareOp depth_compare_op = CompareOp::Less;
    bool stencil_test_enable = false;
    StencilOpState front;
    StencilOpState back;
    f32 min_depth = 0.0f;
    f32 max_depth = 1.0f;
};

// --- Blend ---

enum class BlendFactor : i32 {
    Zero, One,
    SrcColor, OneMinusSrcColor,
    DstColor, OneMinusDstColor,
    SrcAlpha, OneMinusSrcAlpha,
    DstAlpha, OneMinusDstAlpha,
};

enum class BlendOp : i32 {
    Add, Subtract, ReverseSubtract, Min, Max,
};

struct ColorBlendAttachment {
    bool blend_enable = false;
    BlendFactor src_color = BlendFactor::SrcAlpha;
    BlendFactor dst_color = BlendFactor::OneMinusSrcAlpha;
    BlendOp color_op = BlendOp::Add;
    BlendFactor src_alpha = BlendFactor::One;
    BlendFactor dst_alpha = BlendFactor::Zero;
    BlendOp alpha_op = BlendOp::Add;
    u32 write_mask = 0xF; // RGBA
};

struct ColorBlendState {
    bool logic_op_enable = false;
    std::vector<ColorBlendAttachment> attachments;
    std::array<f32, 4> blend_constants = {0, 0, 0, 0};
};

// --- Push constants ---

struct PushConstantRange {
    ShaderStageFlags stage_flags = ShaderStageFlags::All;
    u32 offset = 0;
    u32 size = 0;
};

// --- Pipeline layout ---

class PipelineLayout {
public:
    PipelineLayout() = default;

    void add_descriptor_set_layout(const DescriptorSetLayout* layout);
    void add_push_constant_range(PushConstantRange range);

    const std::vector<const DescriptorSetLayout*>& descriptor_set_layouts() const { return set_layouts_; }
    const std::vector<PushConstantRange>& push_constant_ranges() const { return push_ranges_; }

    i32 set_layout_count() const { return static_cast<i32>(set_layouts_.size()); }

    // Validate: no overlapping push constant ranges, etc.
    Result<void> validate() const;

private:
    std::vector<const DescriptorSetLayout*> set_layouts_;
    std::vector<PushConstantRange> push_ranges_;
};

// --- Topology ---

enum class PrimitiveTopology : i32 {
    PointList, LineList, LineStrip,
    TriangleList, TriangleStrip, TriangleFan,
};

// --- Graphics pipeline descriptor ---

struct GraphicsPipelineDesc {
    std::string name;
    std::vector<ShaderModule> shader_stages;
    VertexInputState vertex_input;
    PrimitiveTopology topology = PrimitiveTopology::TriangleList;
    RasterizationState rasterization;
    DepthStencilState depth_stencil;
    ColorBlendState color_blend;
    PipelineLayout* layout = nullptr;

    // Validate the descriptor
    Result<void> validate() const;
};

// --- Compute pipeline descriptor ---

struct ComputePipelineDesc {
    std::string name;
    ShaderModule compute_shader;
    std::vector<SpecializationConstant> specialization_constants;
    PipelineLayout* layout = nullptr;

    Result<void> validate() const;
};

// --- Pipeline object ---

enum class PipelineType : i32 { Graphics, Compute };

class Pipeline {
public:
    Pipeline(PipelineType type, std::string name);
    ~Pipeline();

    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;
    Pipeline(Pipeline&&) noexcept;
    Pipeline& operator=(Pipeline&&) noexcept;

    // Create from descriptors
    static Result<std::unique_ptr<Pipeline>> create_graphics(const GraphicsPipelineDesc& desc);
    static Result<std::unique_ptr<Pipeline>> create_compute(const ComputePipelineDesc& desc);

    PipelineType type() const { return type_; }
    const std::string& name() const { return name_; }
    bool is_valid() const { return valid_; }

    // Access the stored descriptors
    const GraphicsPipelineDesc* graphics_desc() const;
    const ComputePipelineDesc* compute_desc() const;

    void destroy();

private:
    PipelineType type_;
    std::string name_;
    bool valid_ = false;

    // Store the full desc for introspection
    std::unique_ptr<GraphicsPipelineDesc> graphics_desc_;
    std::unique_ptr<ComputePipelineDesc> compute_desc_;
};

} // namespace hola::rhi
