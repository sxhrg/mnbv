#include "hola/rhi/descriptor.h"
#include <algorithm>
#include <unordered_set>

namespace hola::rhi {

const char* descriptor_type_name(DescriptorType type) {
    switch (type) {
    case DescriptorType::UniformBuffer:        return "UniformBuffer";
    case DescriptorType::StorageBuffer:        return "StorageBuffer";
    case DescriptorType::SampledImage:         return "SampledImage";
    case DescriptorType::StorageImage:         return "StorageImage";
    case DescriptorType::Sampler:              return "Sampler";
    case DescriptorType::CombinedImageSampler: return "CombinedImageSampler";
    }
    return "Unknown";
}

// --- DescriptorSetLayout ---

void DescriptorSetLayout::add_binding(DescriptorBinding binding) {
    bindings_.push_back(std::move(binding));
}

const DescriptorBinding* DescriptorSetLayout::find_binding(u32 binding_index) const {
    for (const auto& b : bindings_) {
        if (b.binding == binding_index) return &b;
    }
    return nullptr;
}

Result<void> DescriptorSetLayout::validate() const {
    std::unordered_set<u32> seen;
    for (const auto& b : bindings_) {
        if (b.count == 0) {
            return Status::invalid_argument(
                "Binding " + std::to_string(b.binding) + " has count 0", "rhi");
        }
        if (!seen.insert(b.binding).second) {
            return Status::invalid_argument(
                "Duplicate binding index " + std::to_string(b.binding), "rhi");
        }
    }
    return {};
}

u32 DescriptorSetLayout::total_descriptor_count() const {
    u32 total = 0;
    for (const auto& b : bindings_) {
        total += b.count;
    }
    return total;
}

// --- DescriptorSet ---

DescriptorSet::DescriptorSet(const DescriptorSetLayout* layout)
    : layout_(layout) {}

Result<void> DescriptorSet::bind_buffer(u32 binding, u64 buffer_handle, u64 offset, u64 size) {
    auto* b = layout_->find_binding(binding);
    if (!b) {
        return Status::not_found("Binding " + std::to_string(binding) + " not in layout", "rhi");
    }
    if (b->type != DescriptorType::UniformBuffer && b->type != DescriptorType::StorageBuffer) {
        return Status::invalid_argument(
            "Binding " + std::to_string(binding) + " is not a buffer type", "rhi");
    }
    BoundResource res;
    res.kind = BoundResource::Kind::Buffer;
    res.handle = buffer_handle;
    res.offset = offset;
    res.size = size;
    resources_[binding] = res;
    return {};
}

Result<void> DescriptorSet::bind_image(u32 binding, u64 image_handle) {
    auto* b = layout_->find_binding(binding);
    if (!b) {
        return Status::not_found("Binding " + std::to_string(binding) + " not in layout", "rhi");
    }
    if (b->type != DescriptorType::SampledImage && b->type != DescriptorType::StorageImage) {
        return Status::invalid_argument(
            "Binding " + std::to_string(binding) + " is not an image type", "rhi");
    }
    BoundResource res;
    res.kind = BoundResource::Kind::Image;
    res.handle = image_handle;
    resources_[binding] = res;
    return {};
}

Result<void> DescriptorSet::bind_sampler(u32 binding, u64 sampler_handle) {
    auto* b = layout_->find_binding(binding);
    if (!b) {
        return Status::not_found("Binding " + std::to_string(binding) + " not in layout", "rhi");
    }
    if (b->type != DescriptorType::Sampler) {
        return Status::invalid_argument(
            "Binding " + std::to_string(binding) + " is not a sampler type", "rhi");
    }
    BoundResource res;
    res.kind = BoundResource::Kind::Sampler;
    res.handle = sampler_handle;
    resources_[binding] = res;
    return {};
}

Result<void> DescriptorSet::bind_combined_image_sampler(u32 binding, u64 image_handle, u64 sampler_handle) {
    auto* b = layout_->find_binding(binding);
    if (!b) {
        return Status::not_found("Binding " + std::to_string(binding) + " not in layout", "rhi");
    }
    if (b->type != DescriptorType::CombinedImageSampler) {
        return Status::invalid_argument(
            "Binding " + std::to_string(binding) + " is not CombinedImageSampler", "rhi");
    }
    BoundResource res;
    res.kind = BoundResource::Kind::Image;
    res.handle = image_handle;
    res.offset = sampler_handle; // store sampler in offset field for combined
    resources_[binding] = res;
    return {};
}

const BoundResource* DescriptorSet::get_binding(u32 binding) const {
    auto it = resources_.find(binding);
    if (it == resources_.end()) return nullptr;
    return &it->second;
}

bool DescriptorSet::is_complete() const {
    for (const auto& b : layout_->bindings()) {
        if (resources_.find(b.binding) == resources_.end()) return false;
    }
    return true;
}

// --- DescriptorSetWriter ---

void DescriptorSetWriter::write_buffer(DescriptorSet& set, u32 binding, u64 buffer_handle, u64 offset, u64 size) {
    WriteEntry e;
    e.set = &set;
    e.binding = binding;
    e.resource.kind = BoundResource::Kind::Buffer;
    e.resource.handle = buffer_handle;
    e.resource.offset = offset;
    e.resource.size = size;
    writes_.push_back(e);
}

void DescriptorSetWriter::write_image(DescriptorSet& set, u32 binding, u64 image_handle) {
    WriteEntry e;
    e.set = &set;
    e.binding = binding;
    e.resource.kind = BoundResource::Kind::Image;
    e.resource.handle = image_handle;
    writes_.push_back(e);
}

void DescriptorSetWriter::write_sampler(DescriptorSet& set, u32 binding, u64 sampler_handle) {
    WriteEntry e;
    e.set = &set;
    e.binding = binding;
    e.resource.kind = BoundResource::Kind::Sampler;
    e.resource.handle = sampler_handle;
    writes_.push_back(e);
}

void DescriptorSetWriter::write_combined_image_sampler(DescriptorSet& set, u32 binding, u64 image_handle, u64 sampler_handle) {
    WriteEntry e;
    e.set = &set;
    e.binding = binding;
    e.resource.kind = BoundResource::Kind::Image;
    e.resource.handle = image_handle;
    e.resource.offset = sampler_handle;
    writes_.push_back(e);
}

Result<void> DescriptorSetWriter::flush() {
    for (const auto& w : writes_) {
        if (!w.set) {
            return Status::invalid_argument("Write entry has null descriptor set", "rhi");
        }
        switch (w.resource.kind) {
        case BoundResource::Kind::Buffer:
            HOLA_TRY(w.set->bind_buffer(w.binding, w.resource.handle, w.resource.offset, w.resource.size));
            break;
        case BoundResource::Kind::Image: {
            // Check if this is a combined image sampler (sampler stored in offset)
            auto* b = w.set->layout()->find_binding(w.binding);
            if (b && b->type == DescriptorType::CombinedImageSampler) {
                HOLA_TRY(w.set->bind_combined_image_sampler(w.binding, w.resource.handle, w.resource.offset));
            } else {
                HOLA_TRY(w.set->bind_image(w.binding, w.resource.handle));
            }
            break;
        }
        case BoundResource::Kind::Sampler:
            HOLA_TRY(w.set->bind_sampler(w.binding, w.resource.handle));
            break;
        default:
            return Status::invalid_argument("Write entry has invalid resource kind", "rhi");
        }
    }
    writes_.clear();
    return {};
}

void DescriptorSetWriter::clear() {
    writes_.clear();
}

// --- DescriptorPool ---

DescriptorPool::DescriptorPool(PoolSizes sizes)
    : sizes_(sizes) {}

Result<void> DescriptorPool::check_capacity(const DescriptorSetLayout& layout) const {
    if (used_sets_ >= sizes_.max_sets) {
        return Status::failed_precondition("Descriptor pool is full (max sets reached)", "rhi");
    }

    u32 need_ub = 0, need_sb = 0, need_si = 0, need_sti = 0, need_samp = 0;
    for (const auto& b : layout.bindings()) {
        switch (b.type) {
        case DescriptorType::UniformBuffer:        need_ub += b.count; break;
        case DescriptorType::StorageBuffer:        need_sb += b.count; break;
        case DescriptorType::SampledImage:         need_si += b.count; break;
        case DescriptorType::StorageImage:         need_sti += b.count; break;
        case DescriptorType::Sampler:              need_samp += b.count; break;
        case DescriptorType::CombinedImageSampler: need_si += b.count; need_samp += b.count; break;
        }
    }

    if (used_uniform_buffers_ + need_ub > sizes_.max_uniform_buffers)
        return Status::failed_precondition("Pool exhausted: uniform buffers", "rhi");
    if (used_storage_buffers_ + need_sb > sizes_.max_storage_buffers)
        return Status::failed_precondition("Pool exhausted: storage buffers", "rhi");
    if (used_sampled_images_ + need_si > sizes_.max_sampled_images)
        return Status::failed_precondition("Pool exhausted: sampled images", "rhi");
    if (used_storage_images_ + need_sti > sizes_.max_storage_images)
        return Status::failed_precondition("Pool exhausted: storage images", "rhi");
    if (used_samplers_ + need_samp > sizes_.max_samplers)
        return Status::failed_precondition("Pool exhausted: samplers", "rhi");

    return {};
}

void DescriptorPool::account_layout(const DescriptorSetLayout& layout, bool allocating) {
    i32 sign = allocating ? 1 : -1;
    for (const auto& b : layout.bindings()) {
        switch (b.type) {
        case DescriptorType::UniformBuffer:
            used_uniform_buffers_ = static_cast<u32>(static_cast<i32>(used_uniform_buffers_) + sign * static_cast<i32>(b.count));
            break;
        case DescriptorType::StorageBuffer:
            used_storage_buffers_ = static_cast<u32>(static_cast<i32>(used_storage_buffers_) + sign * static_cast<i32>(b.count));
            break;
        case DescriptorType::SampledImage:
            used_sampled_images_ = static_cast<u32>(static_cast<i32>(used_sampled_images_) + sign * static_cast<i32>(b.count));
            break;
        case DescriptorType::StorageImage:
            used_storage_images_ = static_cast<u32>(static_cast<i32>(used_storage_images_) + sign * static_cast<i32>(b.count));
            break;
        case DescriptorType::Sampler:
            used_samplers_ = static_cast<u32>(static_cast<i32>(used_samplers_) + sign * static_cast<i32>(b.count));
            break;
        case DescriptorType::CombinedImageSampler:
            used_sampled_images_ = static_cast<u32>(static_cast<i32>(used_sampled_images_) + sign * static_cast<i32>(b.count));
            used_samplers_ = static_cast<u32>(static_cast<i32>(used_samplers_) + sign * static_cast<i32>(b.count));
            break;
        }
    }
}

Result<std::unique_ptr<DescriptorSet>> DescriptorPool::allocate(const DescriptorSetLayout& layout) {
    std::lock_guard<std::mutex> lock(mutex_);

    HOLA_TRY(layout.validate());
    HOLA_TRY(check_capacity(layout));

    auto set = std::make_unique<DescriptorSet>(&layout);
    account_layout(layout, true);
    ++used_sets_;
    return set;
}

void DescriptorPool::free(std::unique_ptr<DescriptorSet> set) {
    if (!set || !set->layout()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    account_layout(*set->layout(), false);
    --used_sets_;
}

void DescriptorPool::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    used_sets_ = 0;
    used_uniform_buffers_ = 0;
    used_storage_buffers_ = 0;
    used_sampled_images_ = 0;
    used_storage_images_ = 0;
    used_samplers_ = 0;
}

u32 DescriptorPool::allocated_sets() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return used_sets_;
}

bool DescriptorPool::is_full() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return used_sets_ >= sizes_.max_sets;
}

u32 DescriptorPool::remaining_uniform_buffers() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sizes_.max_uniform_buffers - used_uniform_buffers_;
}

u32 DescriptorPool::remaining_storage_buffers() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sizes_.max_storage_buffers - used_storage_buffers_;
}

u32 DescriptorPool::remaining_sampled_images() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sizes_.max_sampled_images - used_sampled_images_;
}

} // namespace hola::rhi
