// tests/test_rhi_deep3.cpp - Tests for descriptor, pipeline_state, command_buffer, sync
#include "test_framework.h"
#include "hola/rhi/descriptor.h"
#include "hola/rhi/pipeline_state.h"
#include "hola/rhi/command_buffer.h"
#include "hola/rhi/sync.h"
#include <thread>
#include <cstring>

using namespace hola;
using namespace hola::rhi;

// ============================================================
// Descriptor tests
// ============================================================

TEST(rhi_deep3_descriptor_layout_validate) {
    DescriptorSetLayout layout;
    layout.add_binding({0, DescriptorType::UniformBuffer, 1, ShaderStageFlags::Vertex});
    layout.add_binding({1, DescriptorType::SampledImage, 1, ShaderStageFlags::Fragment});

    auto r = layout.validate();
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(layout.binding_count(), 2);
    ASSERT_EQ(layout.total_descriptor_count(), 2u);

    // Duplicate binding should fail
    DescriptorSetLayout bad;
    bad.add_binding({0, DescriptorType::UniformBuffer, 1, ShaderStageFlags::All});
    bad.add_binding({0, DescriptorType::StorageBuffer, 1, ShaderStageFlags::All});
    ASSERT_TRUE(!bad.validate().ok());

    // Zero count should fail
    DescriptorSetLayout bad2;
    bad2.add_binding({0, DescriptorType::UniformBuffer, 0, ShaderStageFlags::All});
    ASSERT_TRUE(!bad2.validate().ok());

    return true;
}

TEST(rhi_deep3_descriptor_set_bind_and_complete) {
    DescriptorSetLayout layout;
    layout.add_binding({0, DescriptorType::UniformBuffer, 1, ShaderStageFlags::All});
    layout.add_binding({1, DescriptorType::SampledImage, 1, ShaderStageFlags::Fragment});
    layout.add_binding({2, DescriptorType::Sampler, 1, ShaderStageFlags::Fragment});

    DescriptorSet set(&layout);
    ASSERT_TRUE(!set.is_complete());

    // Bind buffer
    auto r1 = set.bind_buffer(0, 100, 0, 256);
    ASSERT_TRUE(r1.ok());

    // Bind image
    auto r2 = set.bind_image(1, 200);
    ASSERT_TRUE(r2.ok());

    // Still not complete (missing sampler at binding 2)
    ASSERT_TRUE(!set.is_complete());

    // Bind sampler
    auto r3 = set.bind_sampler(2, 300);
    ASSERT_TRUE(r3.ok());

    ASSERT_TRUE(set.is_complete());

    // Verify bound resources
    auto* b0 = set.get_binding(0);
    ASSERT_TRUE(b0 != nullptr);
    ASSERT_EQ(b0->handle, 100u);
    ASSERT_EQ(b0->kind, BoundResource::Kind::Buffer);

    auto* b1 = set.get_binding(1);
    ASSERT_TRUE(b1 != nullptr);
    ASSERT_EQ(b1->kind, BoundResource::Kind::Image);

    // Non-existent binding
    ASSERT_TRUE(set.get_binding(99) == nullptr);

    return true;
}

TEST(rhi_deep3_descriptor_set_type_mismatch) {
    DescriptorSetLayout layout;
    layout.add_binding({0, DescriptorType::UniformBuffer, 1, ShaderStageFlags::All});

    DescriptorSet set(&layout);

    // Binding an image to a buffer slot should fail
    auto r = set.bind_image(0, 100);
    ASSERT_TRUE(!r.ok());

    // Binding to non-existent slot should fail
    auto r2 = set.bind_buffer(5, 100, 0, 64);
    ASSERT_TRUE(!r2.ok());

    return true;
}

TEST(rhi_deep3_descriptor_pool_allocate_free) {
    DescriptorPool::PoolSizes sizes;
    sizes.max_sets = 4;
    sizes.max_uniform_buffers = 8;
    sizes.max_sampled_images = 8;
    DescriptorPool pool(sizes);

    DescriptorSetLayout layout;
    layout.add_binding({0, DescriptorType::UniformBuffer, 2, ShaderStageFlags::All});

    ASSERT_EQ(pool.allocated_sets(), 0u);
    ASSERT_TRUE(!pool.is_full());

    auto r1 = pool.allocate(layout);
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(pool.allocated_sets(), 1u);

    auto r2 = pool.allocate(layout);
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(pool.allocated_sets(), 2u);

    // Free one
    pool.free(std::move(r1.value()));
    ASSERT_EQ(pool.allocated_sets(), 1u);

    // Remaining capacity
    ASSERT_TRUE(pool.remaining_uniform_buffers() > 0);

    return true;
}

TEST(rhi_deep3_descriptor_pool_exhaustion) {
    DescriptorPool::PoolSizes sizes;
    sizes.max_sets = 2;
    sizes.max_uniform_buffers = 4;
    DescriptorPool pool(sizes);

    DescriptorSetLayout layout;
    layout.add_binding({0, DescriptorType::UniformBuffer, 1, ShaderStageFlags::All});

    auto r1 = pool.allocate(layout);
    ASSERT_TRUE(r1.ok());
    auto r2 = pool.allocate(layout);
    ASSERT_TRUE(r2.ok());

    // Pool is full
    ASSERT_TRUE(pool.is_full());
    auto r3 = pool.allocate(layout);
    ASSERT_TRUE(!r3.ok());

    // Reset frees everything
    pool.reset();
    ASSERT_EQ(pool.allocated_sets(), 0u);
    ASSERT_TRUE(!pool.is_full());

    return true;
}

TEST(rhi_deep3_descriptor_writer_batch) {
    DescriptorSetLayout layout;
    layout.add_binding({0, DescriptorType::UniformBuffer, 1, ShaderStageFlags::All});
    layout.add_binding({1, DescriptorType::StorageBuffer, 1, ShaderStageFlags::Compute});

    DescriptorSet set(&layout);
    DescriptorSetWriter writer;

    writer.write_buffer(set, 0, 100, 0, 256);
    writer.write_buffer(set, 1, 200, 0, 512);
    ASSERT_EQ(writer.pending_count(), 2);

    auto r = writer.flush();
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(writer.pending_count(), 0);
    ASSERT_TRUE(set.is_complete());

    return true;
}

// ============================================================
// Pipeline state tests
// ============================================================

TEST(rhi_deep3_pipeline_layout_validate) {
    DescriptorSetLayout dsl;
    dsl.add_binding({0, DescriptorType::UniformBuffer, 1, ShaderStageFlags::All});

    PipelineLayout layout;
    layout.add_descriptor_set_layout(&dsl);
    layout.add_push_constant_range({ShaderStageFlags::Vertex, 0, 64});

    auto r = layout.validate();
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(layout.set_layout_count(), 1);

    // Overlapping push constant ranges should fail
    PipelineLayout bad;
    bad.add_push_constant_range({ShaderStageFlags::Vertex, 0, 64});
    bad.add_push_constant_range({ShaderStageFlags::Fragment, 32, 64});
    ASSERT_TRUE(!bad.validate().ok());

    return true;
}

TEST(rhi_deep3_graphics_pipeline_create) {
    ShaderModule vs;
    vs.stage = ShaderStage::Vertex;
    vs.entry_point = "main";
    vs.bytecode = {0x03, 0x02, 0x23, 0x07}; // fake SPIR-V magic

    ShaderModule fs;
    fs.stage = ShaderStage::Fragment;
    fs.entry_point = "main";
    fs.bytecode = {0x03, 0x02, 0x23, 0x07};

    GraphicsPipelineDesc desc;
    desc.name = "test_graphics";
    desc.shader_stages = {vs, fs};
    desc.vertex_input.bindings.push_back({0, 32, VertexInputRate::Vertex});
    desc.vertex_input.attributes.push_back({0, 0, VertexFormat::Float3, 0});
    desc.vertex_input.attributes.push_back({1, 0, VertexFormat::Float2, 12});

    auto result = Pipeline::create_graphics(desc);
    ASSERT_TRUE(result.ok());

    auto& pipeline = result.value();
    ASSERT_TRUE(pipeline->is_valid());
    ASSERT_EQ(pipeline->type(), PipelineType::Graphics);
    ASSERT_EQ(pipeline->name(), "test_graphics");
    ASSERT_TRUE(pipeline->graphics_desc() != nullptr);
    ASSERT_TRUE(pipeline->compute_desc() == nullptr);

    return true;
}

TEST(rhi_deep3_graphics_pipeline_validation_errors) {
    // No shader stages
    GraphicsPipelineDesc empty;
    empty.name = "empty";
    ASSERT_TRUE(!Pipeline::create_graphics(empty).ok());

    // Missing fragment shader
    ShaderModule vs;
    vs.stage = ShaderStage::Vertex;
    vs.entry_point = "main";
    GraphicsPipelineDesc no_fs;
    no_fs.name = "no_fs";
    no_fs.shader_stages = {vs};
    ASSERT_TRUE(!Pipeline::create_graphics(no_fs).ok());

    // Compute shader in graphics pipeline
    ShaderModule cs;
    cs.stage = ShaderStage::Compute;
    cs.entry_point = "main";
    ShaderModule fs;
    fs.stage = ShaderStage::Fragment;
    fs.entry_point = "main";
    GraphicsPipelineDesc with_compute;
    with_compute.name = "bad";
    with_compute.shader_stages = {vs, fs, cs};
    ASSERT_TRUE(!Pipeline::create_graphics(with_compute).ok());

    return true;
}

TEST(rhi_deep3_compute_pipeline_create) {
    ShaderModule cs;
    cs.stage = ShaderStage::Compute;
    cs.entry_point = "main";
    cs.bytecode = {0x03, 0x02, 0x23, 0x07};

    ComputePipelineDesc desc;
    desc.name = "test_compute";
    desc.compute_shader = cs;

    auto result = Pipeline::create_compute(desc);
    ASSERT_TRUE(result.ok());

    auto& pipeline = result.value();
    ASSERT_TRUE(pipeline->is_valid());
    ASSERT_EQ(pipeline->type(), PipelineType::Compute);
    ASSERT_TRUE(pipeline->compute_desc() != nullptr);

    // Destroy
    pipeline->destroy();
    ASSERT_TRUE(!pipeline->is_valid());

    return true;
}

TEST(rhi_deep3_vertex_format_sizes) {
    ASSERT_EQ(vertex_format_size(VertexFormat::Float), 4);
    ASSERT_EQ(vertex_format_size(VertexFormat::Float2), 8);
    ASSERT_EQ(vertex_format_size(VertexFormat::Float3), 12);
    ASSERT_EQ(vertex_format_size(VertexFormat::Float4), 16);
    ASSERT_EQ(vertex_format_size(VertexFormat::Int4), 16);
    ASSERT_EQ(vertex_format_size(VertexFormat::UNorm8x4), 4);
    return true;
}

// ============================================================
// Command buffer tests
// ============================================================

TEST(rhi_deep3_command_buffer_lifecycle) {
    CommandBuffer cmd;
    ASSERT_EQ(cmd.state(), CommandBufferState::Initial);

    // Can't end before begin
    ASSERT_TRUE(!cmd.end().ok());

    auto r = cmd.begin();
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(cmd.state(), CommandBufferState::Recording);

    // Can't begin again while recording
    ASSERT_TRUE(!cmd.begin().ok());

    auto r2 = cmd.end();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(cmd.state(), CommandBufferState::Executable);

    // Reset
    cmd.reset();
    ASSERT_EQ(cmd.state(), CommandBufferState::Initial);
    ASSERT_EQ(cmd.command_count(), 0);

    return true;
}

TEST(rhi_deep3_command_buffer_render_pass) {
    CommandBuffer cmd;
    cmd.begin();

    RenderPassBeginInfo rp_info;
    rp_info.render_area_width = 1920;
    rp_info.render_area_height = 1080;
    rp_info.clear_color = {0.1f, 0.2f, 0.3f, 1.0f};

    auto r = cmd.begin_render_pass(rp_info);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(cmd.in_render_pass());

    // Nested render pass should fail
    ASSERT_TRUE(!cmd.begin_render_pass(rp_info).ok());

    // Dispatch inside render pass should fail
    ASSERT_TRUE(!cmd.dispatch(1, 1, 1).ok());

    // Draw is OK inside render pass
    ASSERT_TRUE(cmd.draw(3).ok());

    auto r2 = cmd.end_render_pass();
    ASSERT_TRUE(r2.ok());
    ASSERT_TRUE(!cmd.in_render_pass());

    // Can't end command buffer inside render pass
    cmd.begin_render_pass(rp_info);
    ASSERT_TRUE(!cmd.end().ok());
    cmd.end_render_pass();

    cmd.end();
    ASSERT_EQ(cmd.state(), CommandBufferState::Executable);

    return true;
}

TEST(rhi_deep3_command_buffer_draw_commands) {
    // Create a valid pipeline for binding
    ShaderModule vs;
    vs.stage = ShaderStage::Vertex;
    vs.entry_point = "main";
    ShaderModule fs;
    fs.stage = ShaderStage::Fragment;
    fs.entry_point = "main";

    GraphicsPipelineDesc desc;
    desc.name = "draw_test";
    desc.shader_stages = {vs, fs};
    desc.vertex_input.bindings.push_back({0, 32, VertexInputRate::Vertex});
    desc.vertex_input.attributes.push_back({0, 0, VertexFormat::Float3, 0});
    auto pipeline = Pipeline::create_graphics(desc).value();

    CommandBuffer cmd;
    cmd.begin();

    // Bind pipeline outside render pass is OK
    ASSERT_TRUE(cmd.bind_pipeline(*pipeline).ok());

    RenderPassBeginInfo rp_info;
    rp_info.render_area_width = 800;
    rp_info.render_area_height = 600;
    cmd.begin_render_pass(rp_info);

    // Bind vertex buffer
    ASSERT_TRUE(cmd.bind_vertex_buffer(0, 1000, 0).ok());
    ASSERT_TRUE(cmd.bind_index_buffer(2000, 0).ok());

    // Draw
    ASSERT_TRUE(cmd.draw(36, 1, 0, 0).ok());
    ASSERT_TRUE(cmd.draw_indexed(36, 1, 0, 0, 0).ok());

    cmd.end_render_pass();
    cmd.end();

    // Verify command count
    ASSERT_TRUE(cmd.command_count() >= 6); // pipeline + rp_begin + vb + ib + draw + draw_indexed + rp_end

    return true;
}

TEST(rhi_deep3_command_buffer_compute_dispatch) {
    ShaderModule cs;
    cs.stage = ShaderStage::Compute;
    cs.entry_point = "main";
    ComputePipelineDesc desc;
    desc.name = "compute_test";
    desc.compute_shader = cs;
    auto pipeline = Pipeline::create_compute(desc).value();

    CommandBuffer cmd;
    cmd.begin();

    cmd.bind_pipeline(*pipeline);
    ASSERT_TRUE(cmd.dispatch(4, 4, 1).ok());

    // Zero dispatch should fail
    ASSERT_TRUE(!cmd.dispatch(0, 1, 1).ok());

    cmd.end();
    ASSERT_TRUE(cmd.command_count() >= 2);

    return true;
}

TEST(rhi_deep3_command_buffer_push_constants) {
    CommandBuffer cmd;
    cmd.begin();

    struct PushData {
        f32 time;
        f32 scale;
    };
    PushData data{1.5f, 2.0f};

    auto r = cmd.push_constants(ShaderStageFlags::Vertex, 0, sizeof(data), &data);
    ASSERT_TRUE(r.ok());

    // Null data should fail
    ASSERT_TRUE(!cmd.push_constants(ShaderStageFlags::Vertex, 0, 4, nullptr).ok());

    // Zero size should fail
    ASSERT_TRUE(!cmd.push_constants(ShaderStageFlags::Vertex, 0, 0, &data).ok());

    cmd.end();

    // Verify push data was recorded
    const auto& cmds = cmd.commands();
    bool found_push = false;
    for (const auto& c : cmds) {
        if (c.type == CommandType::PushConstants) {
            ASSERT_EQ(c.push_size, static_cast<u32>(sizeof(PushData)));
            ASSERT_EQ(c.push_data.size(), sizeof(PushData));
            PushData recovered;
            std::memcpy(&recovered, c.push_data.data(), sizeof(PushData));
            ASSERT_NEAR(recovered.time, 1.5f, 0.001f);
            ASSERT_NEAR(recovered.scale, 2.0f, 0.001f);
            found_push = true;
        }
    }
    ASSERT_TRUE(found_push);

    return true;
}

TEST(rhi_deep3_command_pool_allocate_free) {
    CommandPool pool(4);

    auto r1 = pool.allocate();
    ASSERT_TRUE(r1.ok());
    ASSERT_EQ(pool.allocated_count(), 1u);

    auto r2 = pool.allocate();
    ASSERT_TRUE(r2.ok());
    ASSERT_EQ(pool.allocated_count(), 2u);

    // Free one back
    pool.free(std::move(r1.value()));
    ASSERT_EQ(pool.available_count(), 1u);

    // Allocate again should reuse
    auto r3 = pool.allocate();
    ASSERT_TRUE(r3.ok());
    ASSERT_EQ(pool.available_count(), 0u);

    return true;
}

TEST(rhi_deep3_command_queue_submit) {
    CommandQueue queue;

    CommandBuffer cmd;
    cmd.begin();
    cmd.dispatch(2, 2, 1);
    cmd.end();

    Fence fence;
    auto r = queue.submit(cmd, &fence);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(fence.is_signaled());
    ASSERT_EQ(queue.total_submits(), 1u);
    ASSERT_TRUE(queue.total_commands_executed() > 0);

    return true;
}

TEST(rhi_deep3_command_queue_submit_with_semaphores) {
    CommandQueue queue;

    // First submission signals a semaphore
    Semaphore sem;

    CommandBuffer cmd1;
    cmd1.begin();
    cmd1.dispatch(1, 1, 1);
    cmd1.end();

    SubmitInfo info1;
    info1.command_buffers.push_back(&cmd1);
    info1.signal_semaphores.push_back(&sem);
    ASSERT_TRUE(queue.submit(info1).ok());

    ASSERT_EQ(sem.value(), 1u);

    // Second submission waits on that semaphore
    CommandBuffer cmd2;
    cmd2.begin();
    cmd2.dispatch(1, 1, 1);
    cmd2.end();

    Fence done_fence;
    SubmitInfo info2;
    info2.command_buffers.push_back(&cmd2);
    info2.wait_semaphores.push_back(&sem);
    info2.signal_fence = &done_fence;
    ASSERT_TRUE(queue.submit(info2).ok());

    ASSERT_TRUE(done_fence.is_signaled());
    ASSERT_EQ(sem.value(), 0u); // consumed by wait
    ASSERT_EQ(queue.total_submits(), 2u);

    return true;
}

// ============================================================
// Sync tests
// ============================================================

TEST(rhi_deep3_fence_signal_wait) {
    Fence fence;
    ASSERT_TRUE(!fence.is_signaled());

    fence.signal();
    ASSERT_TRUE(fence.is_signaled());

    // Wait on already-signaled fence should succeed immediately
    auto r = fence.wait(100);
    ASSERT_TRUE(r.ok());

    // Reset
    fence.reset();
    ASSERT_TRUE(!fence.is_signaled());

    return true;
}

TEST(rhi_deep3_fence_threaded_wait) {
    Fence fence;

    // Signal from another thread after a short delay
    std::thread t([&fence]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        fence.signal();
    });

    auto r = fence.wait(5000);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(fence.is_signaled());

    t.join();
    return true;
}

TEST(rhi_deep3_fence_wait_all) {
    Fence f1, f2, f3;
    f1.signal();
    f2.signal();
    f3.signal();

    std::vector<Fence*> fences = {&f1, &f2, &f3};
    auto r = Fence::wait_all(fences, 100);
    ASSERT_TRUE(r.ok());

    return true;
}

TEST(rhi_deep3_semaphore_signal_wait) {
    Semaphore sem;
    ASSERT_EQ(sem.value(), 0u);

    sem.signal();
    ASSERT_EQ(sem.value(), 1u);

    sem.signal();
    ASSERT_EQ(sem.value(), 2u);

    auto r = sem.wait(100);
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(sem.value(), 1u);

    sem.reset();
    ASSERT_EQ(sem.value(), 0u);

    return true;
}

TEST(rhi_deep3_pipeline_barrier_construction) {
    PipelineBarrier barrier;
    barrier.src_stage = PipelineStage::ComputeShader;
    barrier.dst_stage = PipelineStage::Transfer;

    ASSERT_TRUE(barrier.is_empty());
    ASSERT_EQ(barrier.total_barrier_count(), 0);

    barrier.memory_barriers.push_back({AccessFlags::ShaderWrite, AccessFlags::TransferRead});
    ASSERT_TRUE(!barrier.is_empty());
    ASSERT_EQ(barrier.total_barrier_count(), 1);

    barrier.buffer_barriers.push_back({AccessFlags::ShaderWrite, AccessFlags::TransferRead, 100, 0, 1024});
    barrier.image_barriers.push_back({
        AccessFlags::ShaderWrite, AccessFlags::ShaderRead,
        ImageLayout::General, ImageLayout::ShaderReadOnly, 200
    });
    ASSERT_EQ(barrier.total_barrier_count(), 3);

    return true;
}

TEST(rhi_deep3_combined_image_sampler) {
    DescriptorSetLayout layout;
    layout.add_binding({0, DescriptorType::CombinedImageSampler, 1, ShaderStageFlags::Fragment});

    DescriptorSet set(&layout);
    auto r = set.bind_combined_image_sampler(0, 100, 200);
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(set.is_complete());

    auto* bound = set.get_binding(0);
    ASSERT_TRUE(bound != nullptr);
    ASSERT_EQ(bound->handle, 100u);

    return true;
}
