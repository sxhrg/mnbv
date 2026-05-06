#include "hola/rhi/pipeline_state.h"
#include <unordered_set>

namespace hola::rhi {

const char* shader_stage_name(ShaderStage stage) {
    switch (stage) {
    case ShaderStage::Vertex:   return "Vertex";
    case ShaderStage::Fragment: return "Fragment";
    case ShaderStage::Compute:  return "Compute";
    case ShaderStage::Geometry: return "Geometry";
    }
    return "Unknown";
}

i32 vertex_format_size(VertexFormat fmt) {
    switch (fmt) {
    case VertexFormat::Float:    return 4;
    case VertexFormat::Float2:   return 8;
    case VertexFormat::Float3:   return 12;
    case VertexFormat::Float4:   return 16;
    case VertexFormat::Int:      return 4;
    case VertexFormat::Int2:     return 8;
    case VertexFormat::Int3:     return 12;
    case VertexFormat::Int4:     return 16;
    case VertexFormat::UNorm8x4: return 4;
    }
    return 0;
}

// --- PipelineLayout ---

void PipelineLayout::add_descriptor_set_layout(const DescriptorSetLayout* layout) {
    set_layouts_.push_back(layout);
}

void PipelineLayout::add_push_constant_range(PushConstantRange range) {
    push_ranges_.push_back(range);
}

Result<void> PipelineLayout::validate() const {
    // Check for overlapping push constant ranges
    for (size_t i = 0; i < push_ranges_.size(); ++i) {
        const auto& a = push_ranges_[i];
        if (a.size == 0) {
            return Status::invalid_argument("Push constant range has size 0", "rhi");
        }
        for (size_t j = i + 1; j < push_ranges_.size(); ++j) {
            const auto& b = push_ranges_[j];
            u32 a_end = a.offset + a.size;
            u32 b_end = b.offset + b.size;
            if (a.offset < b_end && b.offset < a_end) {
                return Status::invalid_argument(
                    "Overlapping push constant ranges at offsets " +
                    std::to_string(a.offset) + " and " + std::to_string(b.offset), "rhi");
            }
        }
    }
    // Validate descriptor set layouts
    for (const auto* sl : set_layouts_) {
        if (!sl) {
            return Status::invalid_argument("Null descriptor set layout in pipeline layout", "rhi");
        }
        HOLA_TRY(sl->validate());
    }
    return {};
}

// --- GraphicsPipelineDesc ---

Result<void> GraphicsPipelineDesc::validate() const {
    if (shader_stages.empty()) {
        return Status::invalid_argument("Graphics pipeline has no shader stages", "rhi");
    }

    bool has_vertex = false;
    bool has_fragment = false;
    std::unordered_set<i32> seen_stages;
    for (const auto& s : shader_stages) {
        if (s.stage == ShaderStage::Compute) {
            return Status::invalid_argument("Compute shader in graphics pipeline", "rhi");
        }
        if (!seen_stages.insert(static_cast<i32>(s.stage)).second) {
            return Status::invalid_argument(
                "Duplicate shader stage: " + std::string(shader_stage_name(s.stage)), "rhi");
        }
        if (s.stage == ShaderStage::Vertex) has_vertex = true;
        if (s.stage == ShaderStage::Fragment) has_fragment = true;
    }

    if (!has_vertex) {
        return Status::invalid_argument("Graphics pipeline missing vertex shader", "rhi");
    }
    if (!has_fragment) {
        return Status::invalid_argument("Graphics pipeline missing fragment shader", "rhi");
    }

    // Validate vertex input: check attribute bindings reference valid bindings
    std::unordered_set<u32> binding_set;
    for (const auto& vb : vertex_input.bindings) {
        if (vb.stride == 0) {
            return Status::invalid_argument(
                "Vertex binding " + std::to_string(vb.binding) + " has stride 0", "rhi");
        }
        binding_set.insert(vb.binding);
    }
    for (const auto& attr : vertex_input.attributes) {
        if (binding_set.find(attr.binding) == binding_set.end()) {
            return Status::invalid_argument(
                "Vertex attribute at location " + std::to_string(attr.location) +
                " references non-existent binding " + std::to_string(attr.binding), "rhi");
        }
    }

    // Validate rasterization
    if (rasterization.line_width <= 0.0f) {
        return Status::invalid_argument("Line width must be positive", "rhi");
    }

    // Validate depth range
    if (depth_stencil.min_depth > depth_stencil.max_depth) {
        return Status::invalid_argument("min_depth > max_depth", "rhi");
    }

    if (layout) {
        HOLA_TRY(layout->validate());
    }

    return {};
}

// --- ComputePipelineDesc ---

Result<void> ComputePipelineDesc::validate() const {
    if (compute_shader.stage != ShaderStage::Compute) {
        return Status::invalid_argument("Compute pipeline shader must be Compute stage", "rhi");
    }
    if (compute_shader.entry_point.empty()) {
        return Status::invalid_argument("Compute shader has no entry point", "rhi");
    }
    if (layout) {
        HOLA_TRY(layout->validate());
    }
    return {};
}

// --- Pipeline ---

Pipeline::Pipeline(PipelineType type, std::string name)
    : type_(type), name_(std::move(name)) {}

Pipeline::~Pipeline() {
    destroy();
}

Pipeline::Pipeline(Pipeline&& other) noexcept
    : type_(other.type_)
    , name_(std::move(other.name_))
    , valid_(other.valid_)
    , graphics_desc_(std::move(other.graphics_desc_))
    , compute_desc_(std::move(other.compute_desc_))
{
    other.valid_ = false;
}

Pipeline& Pipeline::operator=(Pipeline&& other) noexcept {
    if (this != &other) {
        destroy();
        type_ = other.type_;
        name_ = std::move(other.name_);
        valid_ = other.valid_;
        graphics_desc_ = std::move(other.graphics_desc_);
        compute_desc_ = std::move(other.compute_desc_);
        other.valid_ = false;
    }
    return *this;
}

Result<std::unique_ptr<Pipeline>> Pipeline::create_graphics(const GraphicsPipelineDesc& desc) {
    HOLA_TRY(desc.validate());

    auto pipeline = std::make_unique<Pipeline>(PipelineType::Graphics, desc.name);
    pipeline->graphics_desc_ = std::make_unique<GraphicsPipelineDesc>(desc);
    pipeline->valid_ = true;
    return pipeline;
}

Result<std::unique_ptr<Pipeline>> Pipeline::create_compute(const ComputePipelineDesc& desc) {
    HOLA_TRY(desc.validate());

    auto pipeline = std::make_unique<Pipeline>(PipelineType::Compute, desc.name);
    pipeline->compute_desc_ = std::make_unique<ComputePipelineDesc>(desc);
    pipeline->valid_ = true;
    return pipeline;
}

const GraphicsPipelineDesc* Pipeline::graphics_desc() const {
    return graphics_desc_.get();
}

const ComputePipelineDesc* Pipeline::compute_desc() const {
    return compute_desc_.get();
}

void Pipeline::destroy() {
    valid_ = false;
    graphics_desc_.reset();
    compute_desc_.reset();
}

} // namespace hola::rhi
