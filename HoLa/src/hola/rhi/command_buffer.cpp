#include "hola/rhi/command_buffer.h"
#include <algorithm>
#include <cstring>

namespace hola::rhi {

// --- CommandBuffer ---

CommandBuffer::CommandBuffer() = default;

Result<void> CommandBuffer::check_recording() const {
    if (state_ != CommandBufferState::Recording) {
        return Status::failed_precondition("Command buffer is not in recording state", "rhi");
    }
    return {};
}

Result<void> CommandBuffer::begin() {
    if (state_ == CommandBufferState::Recording) {
        return Status::failed_precondition("Command buffer already recording", "rhi");
    }
    commands_.clear();
    in_render_pass_ = false;
    state_ = CommandBufferState::Recording;
    return {};
}

Result<void> CommandBuffer::end() {
    HOLA_TRY(check_recording());
    if (in_render_pass_) {
        return Status::failed_precondition("Cannot end command buffer inside a render pass", "rhi");
    }
    state_ = CommandBufferState::Executable;
    return {};
}

void CommandBuffer::reset() {
    commands_.clear();
    state_ = CommandBufferState::Initial;
    in_render_pass_ = false;
}

Result<void> CommandBuffer::begin_render_pass(const RenderPassBeginInfo& info) {
    HOLA_TRY(check_recording());
    if (in_render_pass_) {
        return Status::failed_precondition("Already inside a render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::BeginRenderPass;
    cmd.render_pass_info = info;
    commands_.push_back(std::move(cmd));
    in_render_pass_ = true;
    return {};
}

Result<void> CommandBuffer::end_render_pass() {
    HOLA_TRY(check_recording());
    if (!in_render_pass_) {
        return Status::failed_precondition("Not inside a render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::EndRenderPass;
    commands_.push_back(std::move(cmd));
    in_render_pass_ = false;
    return {};
}

Result<void> CommandBuffer::bind_pipeline(const Pipeline& pipeline) {
    HOLA_TRY(check_recording());
    if (!pipeline.is_valid()) {
        return Status::invalid_argument("Cannot bind invalid pipeline", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::BindPipeline;
    cmd.pipeline = &pipeline;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::bind_descriptor_set(u32 set_index, const DescriptorSet& set) {
    HOLA_TRY(check_recording());
    RecordedCommand cmd;
    cmd.type = CommandType::BindDescriptorSet;
    cmd.set_index = set_index;
    cmd.descriptor_set = &set;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::bind_vertex_buffer(u32 binding, u64 buffer_handle, u64 offset) {
    HOLA_TRY(check_recording());
    if (!in_render_pass_) {
        return Status::failed_precondition("bind_vertex_buffer requires active render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::BindVertexBuffer;
    cmd.handle_a = buffer_handle;
    cmd.offset = offset;
    cmd.set_index = binding;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::bind_index_buffer(u64 buffer_handle, u64 offset) {
    HOLA_TRY(check_recording());
    if (!in_render_pass_) {
        return Status::failed_precondition("bind_index_buffer requires active render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::BindIndexBuffer;
    cmd.handle_a = buffer_handle;
    cmd.offset = offset;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::draw(u32 vertex_count, u32 instance_count, u32 first_vertex, u32 first_instance) {
    HOLA_TRY(check_recording());
    if (!in_render_pass_) {
        return Status::failed_precondition("draw requires active render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::Draw;
    cmd.count = vertex_count;
    cmd.instance_count = instance_count;
    cmd.first = first_vertex;
    cmd.first_instance = first_instance;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::draw_indexed(u32 index_count, u32 instance_count, u32 first_index, i32 vertex_offset, u32 first_instance) {
    HOLA_TRY(check_recording());
    if (!in_render_pass_) {
        return Status::failed_precondition("draw_indexed requires active render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::DrawIndexed;
    cmd.count = index_count;
    cmd.instance_count = instance_count;
    cmd.first = first_index;
    cmd.vertex_offset = vertex_offset;
    cmd.first_instance = first_instance;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::dispatch(u32 group_x, u32 group_y, u32 group_z) {
    HOLA_TRY(check_recording());
    if (in_render_pass_) {
        return Status::failed_precondition("dispatch cannot be called inside a render pass", "rhi");
    }
    if (group_x == 0 || group_y == 0 || group_z == 0) {
        return Status::invalid_argument("Dispatch group dimensions must be > 0", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::Dispatch;
    cmd.group_x = group_x;
    cmd.group_y = group_y;
    cmd.group_z = group_z;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::copy_buffer(u64 src, u64 dst, u64 src_offset, u64 dst_offset, u64 size) {
    HOLA_TRY(check_recording());
    if (in_render_pass_) {
        return Status::failed_precondition("copy_buffer cannot be called inside a render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::CopyBuffer;
    cmd.handle_a = src;
    cmd.handle_b = dst;
    cmd.offset = src_offset;
    cmd.size = size;
    // Store dst_offset in push_offset (reuse field)
    cmd.push_offset = static_cast<u32>(dst_offset);
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::copy_image(u64 src, u64 dst) {
    HOLA_TRY(check_recording());
    if (in_render_pass_) {
        return Status::failed_precondition("copy_image cannot be called inside a render pass", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::CopyImage;
    cmd.handle_a = src;
    cmd.handle_b = dst;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::pipeline_barrier(const PipelineBarrier& barrier) {
    HOLA_TRY(check_recording());
    RecordedCommand cmd;
    cmd.type = CommandType::PipelineBarrierCmd;
    cmd.barrier = barrier;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::push_constants(ShaderStageFlags stages, u32 offset, u32 size, const void* data) {
    HOLA_TRY(check_recording());
    if (size == 0 || !data) {
        return Status::invalid_argument("Push constants: invalid size or null data", "rhi");
    }
    RecordedCommand cmd;
    cmd.type = CommandType::PushConstants;
    cmd.push_offset = offset;
    cmd.push_size = size;
    cmd.push_data.resize(size);
    std::memcpy(cmd.push_data.data(), data, size);
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::set_viewport(const Viewport& vp) {
    HOLA_TRY(check_recording());
    RecordedCommand cmd;
    cmd.type = CommandType::SetViewport;
    cmd.viewport = vp;
    commands_.push_back(std::move(cmd));
    return {};
}

Result<void> CommandBuffer::set_scissor(const Scissor& sc) {
    HOLA_TRY(check_recording());
    RecordedCommand cmd;
    cmd.type = CommandType::SetScissor;
    cmd.scissor = sc;
    commands_.push_back(std::move(cmd));
    return {};
}

// --- CommandPool ---

CommandPool::CommandPool(u32 initial_capacity) {
    free_list_.reserve(initial_capacity);
}

Result<std::unique_ptr<CommandBuffer>> CommandPool::allocate() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!free_list_.empty()) {
        auto cmd = std::move(free_list_.back());
        free_list_.pop_back();
        cmd->reset();
        return cmd;
    }
    ++total_allocated_;
    return std::make_unique<CommandBuffer>();
}

void CommandPool::free(std::unique_ptr<CommandBuffer> cmd) {
    if (!cmd) return;
    std::lock_guard<std::mutex> lock(mutex_);
    cmd->reset();
    free_list_.push_back(std::move(cmd));
}

void CommandPool::reset_all() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& cmd : free_list_) {
        cmd->reset();
    }
}

u32 CommandPool::allocated_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return total_allocated_;
}

u32 CommandPool::available_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<u32>(free_list_.size());
}

// --- CommandQueue ---

Result<void> CommandQueue::execute_commands(const CommandBuffer& cmd) {
    // Simulated execution: walk through recorded commands and validate sequence
    bool in_rp = false;
    for (const auto& c : cmd.commands()) {
        switch (c.type) {
        case CommandType::BeginRenderPass:
            if (in_rp) return Status::internal("Nested render pass in execution", "rhi");
            in_rp = true;
            break;
        case CommandType::EndRenderPass:
            if (!in_rp) return Status::internal("EndRenderPass without begin", "rhi");
            in_rp = false;
            break;
        case CommandType::Draw:
        case CommandType::DrawIndexed:
        case CommandType::BindVertexBuffer:
        case CommandType::BindIndexBuffer:
            if (!in_rp) return Status::internal("Draw/bind command outside render pass", "rhi");
            break;
        case CommandType::Dispatch:
        case CommandType::CopyBuffer:
        case CommandType::CopyImage:
            if (in_rp) return Status::internal("Transfer/dispatch inside render pass", "rhi");
            break;
        default:
            break;
        }
    }
    if (in_rp) {
        return Status::internal("Render pass not ended at command buffer end", "rhi");
    }
    return {};
}

Result<void> CommandQueue::submit(const SubmitInfo& info) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Wait on wait semaphores
    for (auto* sem : info.wait_semaphores) {
        if (sem) {
            HOLA_TRY(sem->wait(5000));
        }
    }

    // Execute all command buffers
    for (const auto* cmd : info.command_buffers) {
        if (!cmd) continue;
        if (cmd->state() != CommandBufferState::Executable) {
            return Status::failed_precondition("Command buffer not in executable state", "rhi");
        }
        HOLA_TRY(execute_commands(*cmd));
        total_commands_ += static_cast<u64>(cmd->command_count());
    }

    // Signal signal semaphores
    for (auto* sem : info.signal_semaphores) {
        if (sem) sem->signal();
    }

    // Signal fence
    if (info.signal_fence) {
        info.signal_fence->signal();
    }

    ++total_submits_;
    return {};
}

Result<void> CommandQueue::submit(const CommandBuffer& cmd, Fence* fence) {
    SubmitInfo info;
    info.command_buffers.push_back(&cmd);
    info.signal_fence = fence;
    return submit(info);
}

Result<void> CommandQueue::wait_idle() {
    // In this CPU simulation, all work is synchronous, so nothing to wait for
    return {};
}

} // namespace hola::rhi
