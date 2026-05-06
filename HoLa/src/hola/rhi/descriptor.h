#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <mutex>

namespace hola::rhi {

// Descriptor types matching GPU resource binding model
enum class DescriptorType : i32 {
    UniformBuffer,
    StorageBuffer,
    SampledImage,
    StorageImage,
    Sampler,
    CombinedImageSampler,
};

const char* descriptor_type_name(DescriptorType type);

// Shader stage flags for visibility
enum class ShaderStageFlags : u32 {
    None     = 0,
    Vertex   = 1 << 0,
    Fragment = 1 << 1,
    Compute  = 1 << 2,
    Geometry = 1 << 3,
    All      = 0xFFFFFFFF,
};

inline ShaderStageFlags operator|(ShaderStageFlags a, ShaderStageFlags b) {
    return static_cast<ShaderStageFlags>(static_cast<u32>(a) | static_cast<u32>(b));
}
inline ShaderStageFlags operator&(ShaderStageFlags a, ShaderStageFlags b) {
    return static_cast<ShaderStageFlags>(static_cast<u32>(a) & static_cast<u32>(b));
}
inline bool has_flag(ShaderStageFlags flags, ShaderStageFlags test) {
    return (static_cast<u32>(flags) & static_cast<u32>(test)) != 0;
}

// A single binding within a descriptor set layout
struct DescriptorBinding {
    u32 binding = 0;
    DescriptorType type = DescriptorType::UniformBuffer;
    u32 count = 1;                                  // array count
    ShaderStageFlags stage_flags = ShaderStageFlags::All;
};

// Layout describing the shape of a descriptor set
class DescriptorSetLayout {
public:
    DescriptorSetLayout() = default;

    void add_binding(DescriptorBinding binding);
    const std::vector<DescriptorBinding>& bindings() const { return bindings_; }
    i32 binding_count() const { return static_cast<i32>(bindings_.size()); }

    // Find binding by index, returns nullptr if not found
    const DescriptorBinding* find_binding(u32 binding_index) const;

    // Validate layout (no duplicate bindings, counts > 0)
    Result<void> validate() const;

    // Total descriptor count across all bindings
    u32 total_descriptor_count() const;

private:
    std::vector<DescriptorBinding> bindings_;
};

// Opaque handle for a bound resource
struct BoundResource {
    enum class Kind : i32 { None, Buffer, Image, Sampler };

    Kind kind = Kind::None;
    u64 handle = 0;         // opaque handle (simulated)
    u64 offset = 0;
    u64 size = 0;

    bool is_valid() const { return kind != Kind::None && handle != 0; }
};

// A descriptor set holds actual resource bindings matching a layout
class DescriptorSet {
public:
    explicit DescriptorSet(const DescriptorSetLayout* layout);

    // Bind a buffer resource to a binding slot
    Result<void> bind_buffer(u32 binding, u64 buffer_handle, u64 offset, u64 size);

    // Bind an image resource
    Result<void> bind_image(u32 binding, u64 image_handle);

    // Bind a sampler
    Result<void> bind_sampler(u32 binding, u64 sampler_handle);

    // Bind combined image+sampler
    Result<void> bind_combined_image_sampler(u32 binding, u64 image_handle, u64 sampler_handle);

    // Get bound resource at a binding slot
    const BoundResource* get_binding(u32 binding) const;

    // Check if all bindings are satisfied
    bool is_complete() const;

    const DescriptorSetLayout* layout() const { return layout_; }

private:
    const DescriptorSetLayout* layout_;
    std::unordered_map<u32, BoundResource> resources_;
};

// Batch writer for updating multiple descriptor sets efficiently
class DescriptorSetWriter {
public:
    struct WriteEntry {
        DescriptorSet* set = nullptr;
        u32 binding = 0;
        BoundResource resource;
    };

    void write_buffer(DescriptorSet& set, u32 binding, u64 buffer_handle, u64 offset, u64 size);
    void write_image(DescriptorSet& set, u32 binding, u64 image_handle);
    void write_sampler(DescriptorSet& set, u32 binding, u64 sampler_handle);
    void write_combined_image_sampler(DescriptorSet& set, u32 binding, u64 image_handle, u64 sampler_handle);

    // Apply all pending writes
    Result<void> flush();

    // Number of pending writes
    i32 pending_count() const { return static_cast<i32>(writes_.size()); }

    // Clear without applying
    void clear();

private:
    std::vector<WriteEntry> writes_;
};

// Pool for allocating descriptor sets
class DescriptorPool {
public:
    struct PoolSizes {
        u32 max_sets = 64;
        u32 max_uniform_buffers = 128;
        u32 max_storage_buffers = 64;
        u32 max_sampled_images = 128;
        u32 max_storage_images = 32;
        u32 max_samplers = 64;
    };

    explicit DescriptorPool(PoolSizes sizes = {});

    // Allocate a descriptor set from the pool
    Result<std::unique_ptr<DescriptorSet>> allocate(const DescriptorSetLayout& layout);

    // Free a descriptor set back to the pool
    void free(std::unique_ptr<DescriptorSet> set);

    // Reset the pool (free all allocated sets)
    void reset();

    // Stats
    u32 allocated_sets() const;
    u32 max_sets() const { return sizes_.max_sets; }
    bool is_full() const;

    // Remaining capacity per descriptor type
    u32 remaining_uniform_buffers() const;
    u32 remaining_storage_buffers() const;
    u32 remaining_sampled_images() const;

private:
    PoolSizes sizes_;

    // Track usage
    u32 used_sets_ = 0;
    u32 used_uniform_buffers_ = 0;
    u32 used_storage_buffers_ = 0;
    u32 used_sampled_images_ = 0;
    u32 used_storage_images_ = 0;
    u32 used_samplers_ = 0;

    mutable std::mutex mutex_;

    // Check if pool has capacity for a layout
    Result<void> check_capacity(const DescriptorSetLayout& layout) const;
    void account_layout(const DescriptorSetLayout& layout, bool allocating);
};

} // namespace hola::rhi
