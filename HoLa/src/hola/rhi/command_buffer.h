#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/rhi/pipeline_state.h"
#include "hola/rhi/descriptor.h"
#include "hola/rhi/sync.h"
#include <vector>
#include <memory>
#include <functional>
#include <mutex>
#include <string>

namespace hola::rhi {

// --- Command types recorded into a command buffer ---

enum class CommandType : i32 {
    BeginRenderPass,
    EndRenderPass,
    BindPipeline,
    BindDescriptorSet,
    BindVertexBuffer,
    BindIndexBuffer,
    Draw,
    DrawIndexed,
    Dispatch,
    CopyBuffer,
    CopyImage,
    PipelineBarrierCmd,
    PushConstants,
    SetViewport,
    SetScissor,
};

struct Viewport {
    f32 x = 0, y = 0;
    f32 width = 0, height = 0;
    f32 min_depth = 0, max_depth = 1;
};

struct Scissor {
    i32 x = 0, y = 0;
    i32 width = 0, height = 0;
};

struct RenderPassBeginInfo {
    u64 framebuffer_handle = 0;
    i32 render_area_x = 0, render_area_y = 0;
    i32 render_area_width = 0, render_area_height = 0;
    std::array<f32, 4> clear_color = {0, 0, 0, 1};
    f32 clear_depth = 1.0f;
    u32 clear_stencil = 0;
};

// Recorded command (variant-like via tagged union)
struct RecordedCommand {
    CommandType type;

    // Shared fields
    u64 handle_a = 0;
    u64 handle_b = 0;
    u64 offset = 0;
    u64 size = 0;

    // Draw/dispatch params
    u32 count = 0;
    u32 instance_count = 1;
    u32 first = 0;
    u32 first_instance = 0;
    i32 vertex_offset = 0;

    // Dispatch groups
    u32 group_x = 0, group_y = 0, group_z = 0;

    // Descriptor set binding
    u32 set_index = 0;

    // Push constants
    u32 push_offset = 0;
    u32 push_size = 0;
    std::vector<u8> push_data;

    // Pipeline barrier
    PipelineBarrier barrier;

    // Render pass
    RenderPassBeginInfo render_pass_info;

    // Viewport / scissor
    Viewport viewport;
    Scissor scissor;

    // Pipeline pointer (non-owning)
    const Pipeline* pipeline = nullptr;

    // Descriptor set pointer (non-owning)
    const DescriptorSet* descriptor_set = nullptr;
};

// --- Command buffer states ---

enum class CommandBufferState : i32 {
    Initial,
    Recording,
    Executable,
};

// --- Command buffer ---

class CommandBuffer {
public:
    CommandBuffer();
    ~CommandBuffer() = default;

    CommandBuffer(const CommandBuffer&) = delete;
    CommandBuffer& operator=(const CommandBuffer&) = delete;
    CommandBuffer(CommandBuffer&&) noexcept = default;
    CommandBuffer& operator=(CommandBuffer&&) noexcept = default;

    // Recording lifecycle
    Result<void> begin();
    Result<void> end();
    void reset();

    CommandBufferState state() const { return state_; }

    // Render pass
    Result<void> begin_render_pass(const RenderPassBeginInfo& info);
    Result<void> end_render_pass();

    // Pipeline binding
    Result<void> bind_pipeline(const Pipeline& pipeline);

    // Descriptor set binding
    Result<void> bind_descriptor_set(u32 set_index, const DescriptorSet& set);

    // Vertex/index buffer binding
    Result<void> bind_vertex_buffer(u32 binding, u64 buffer_handle, u64 offset = 0);
    Result<void> bind_index_buffer(u64 buffer_handle, u64 offset = 0);

    // Draw commands
    Result<void> draw(u32 vertex_count, u32 instance_count = 1, u32 first_vertex = 0, u32 first_instance = 0);
    Result<void> draw_indexed(u32 index_count, u32 instance_count = 1, u32 first_index = 0, i32 vertex_offset = 0, u32 first_instance = 0);

    // Compute dispatch
    Result<void> dispatch(u32 group_x, u32 group_y, u32 group_z);

    // Transfer commands
    Result<void> copy_buffer(u64 src, u64 dst, u64 src_offset, u64 dst_offset, u64 size);
    Result<void> copy_image(u64 src, u64 dst);

    // Synchronization
    Result<void> pipeline_barrier(const PipelineBarrier& barrier);

    // Push constants
    Result<void> push_constants(ShaderStageFlags stages, u32 offset, u32 size, const void* data);

    // Dynamic state
    Result<void> set_viewport(const Viewport& vp);
    Result<void> set_scissor(const Scissor& sc);

    // Introspection
    i32 command_count() const { return static_cast<i32>(commands_.size()); }
    const std::vector<RecordedCommand>& commands() const { return commands_; }
    bool in_render_pass() const { return in_render_pass_; }

private:
    CommandBufferState state_ = CommandBufferState::Initial;
    std::vector<RecordedCommand> commands_;
    bool in_render_pass_ = false;

    Result<void> check_recording() const;
};

// --- Command pool ---

class CommandPool {
public:
    explicit CommandPool(u32 initial_capacity = 8);

    // Allocate a command buffer from the pool
    Result<std::unique_ptr<CommandBuffer>> allocate();

    // Free a command buffer back to the pool
    void free(std::unique_ptr<CommandBuffer> cmd);

    // Reset all command buffers in the pool
    void reset_all();

    u32 allocated_count() const;
    u32 available_count() const;

private:
    std::vector<std::unique_ptr<CommandBuffer>> free_list_;
    u32 total_allocated_ = 0;
    mutable std::mutex mutex_;
};

// --- Command queue ---

struct SubmitInfo {
    std::vector<const CommandBuffer*> command_buffers;
    std::vector<Semaphore*> wait_semaphores;
    std::vector<Semaphore*> signal_semaphores;
    Fence* signal_fence = nullptr;
};

class CommandQueue {
public:
    CommandQueue() = default;

    // Submit command buffers for execution
    Result<void> submit(const SubmitInfo& info);

    // Submit a single command buffer
    Result<void> submit(const CommandBuffer& cmd, Fence* fence = nullptr);

    // Wait for all submitted work to complete
    Result<void> wait_idle();

    // Stats
    u64 total_submits() const { return total_submits_; }
    u64 total_commands_executed() const { return total_commands_; }

private:
    u64 total_submits_ = 0;
    u64 total_commands_ = 0;
    mutable std::mutex mutex_;

    // Simulate execution of recorded commands
    Result<void> execute_commands(const CommandBuffer& cmd);
};

} // namespace hola::rhi
