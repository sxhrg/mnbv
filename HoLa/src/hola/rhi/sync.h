#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <chrono>

namespace hola::rhi {

// Pipeline stage flags for barrier synchronization
enum class PipelineStage : u32 {
    None            = 0,
    TopOfPipe       = 1 << 0,
    VertexInput     = 1 << 1,
    VertexShader    = 1 << 2,
    FragmentShader  = 1 << 3,
    EarlyDepthTest  = 1 << 4,
    LateDepthTest   = 1 << 5,
    ColorOutput     = 1 << 6,
    ComputeShader   = 1 << 7,
    Transfer        = 1 << 8,
    BottomOfPipe    = 1 << 9,
    Host            = 1 << 10,
    AllGraphics     = 0x7F,
    AllCommands     = 0xFFFFFFFF,
};

inline PipelineStage operator|(PipelineStage a, PipelineStage b) {
    return static_cast<PipelineStage>(static_cast<u32>(a) | static_cast<u32>(b));
}
inline PipelineStage operator&(PipelineStage a, PipelineStage b) {
    return static_cast<PipelineStage>(static_cast<u32>(a) & static_cast<u32>(b));
}
inline bool has_stage(PipelineStage flags, PipelineStage test) {
    return (static_cast<u32>(flags) & static_cast<u32>(test)) != 0;
}

// Access flags for memory barriers
enum class AccessFlags : u32 {
    None                = 0,
    VertexRead          = 1 << 0,
    IndexRead           = 1 << 1,
    UniformRead         = 1 << 2,
    ShaderRead          = 1 << 3,
    ShaderWrite         = 1 << 4,
    ColorAttachmentRead = 1 << 5,
    ColorAttachmentWrite= 1 << 6,
    DepthStencilRead    = 1 << 7,
    DepthStencilWrite   = 1 << 8,
    TransferRead        = 1 << 9,
    TransferWrite       = 1 << 10,
    HostRead            = 1 << 11,
    HostWrite           = 1 << 12,
    MemoryRead          = 1 << 13,
    MemoryWrite         = 1 << 14,
};

inline AccessFlags operator|(AccessFlags a, AccessFlags b) {
    return static_cast<AccessFlags>(static_cast<u32>(a) | static_cast<u32>(b));
}
inline AccessFlags operator&(AccessFlags a, AccessFlags b) {
    return static_cast<AccessFlags>(static_cast<u32>(a) & static_cast<u32>(b));
}

// Image layout for image barriers
enum class ImageLayout : i32 {
    Undefined,
    General,
    ColorAttachment,
    DepthStencilAttachment,
    ShaderReadOnly,
    TransferSrc,
    TransferDst,
    Present,
};

// --- Fence: CPU-GPU synchronization ---

class Fence {
public:
    explicit Fence(bool signaled = false);
    ~Fence() = default;

    Fence(const Fence&) = delete;
    Fence& operator=(const Fence&) = delete;

    // Signal the fence (GPU side completes)
    void signal();

    // Reset to unsignaled state
    void reset();

    // Wait for the fence to be signaled (blocking)
    Result<void> wait(u64 timeout_ms = 0);

    // Check if signaled without blocking
    bool is_signaled() const;

    // Wait for multiple fences (all must be signaled)
    static Result<void> wait_all(const std::vector<Fence*>& fences, u64 timeout_ms = 0);

    // Wait for any one fence to be signaled, returns index of first signaled
    static Result<i32> wait_any(const std::vector<Fence*>& fences, u64 timeout_ms = 0);

private:
    std::atomic<bool> signaled_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

// --- Semaphore: GPU-GPU synchronization between queues ---

class Semaphore {
public:
    Semaphore();
    ~Semaphore() = default;

    Semaphore(const Semaphore&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    // Signal (increment)
    void signal();

    // Wait (decrement, blocks if count is 0)
    Result<void> wait(u64 timeout_ms = 0);

    // Current signal count
    u64 value() const;

    // Reset to 0
    void reset();

private:
    std::atomic<u64> value_{0};
    mutable std::mutex mutex_;
    std::condition_variable cv_;
};

// --- Memory barrier ---

struct MemoryBarrier {
    AccessFlags src_access = AccessFlags::None;
    AccessFlags dst_access = AccessFlags::None;
};

// --- Buffer barrier ---

struct BufferBarrier {
    AccessFlags src_access = AccessFlags::None;
    AccessFlags dst_access = AccessFlags::None;
    u64 buffer_handle = 0;
    u64 offset = 0;
    u64 size = 0;  // 0 = whole buffer
};

// --- Image barrier ---

struct ImageBarrier {
    AccessFlags src_access = AccessFlags::None;
    AccessFlags dst_access = AccessFlags::None;
    ImageLayout old_layout = ImageLayout::Undefined;
    ImageLayout new_layout = ImageLayout::General;
    u64 image_handle = 0;
};

// --- Pipeline barrier (groups all barrier types) ---

struct PipelineBarrier {
    PipelineStage src_stage = PipelineStage::AllCommands;
    PipelineStage dst_stage = PipelineStage::AllCommands;
    std::vector<MemoryBarrier> memory_barriers;
    std::vector<BufferBarrier> buffer_barriers;
    std::vector<ImageBarrier> image_barriers;

    bool is_empty() const {
        return memory_barriers.empty() && buffer_barriers.empty() && image_barriers.empty();
    }

    i32 total_barrier_count() const {
        return static_cast<i32>(memory_barriers.size() + buffer_barriers.size() + image_barriers.size());
    }
};

} // namespace hola::rhi
