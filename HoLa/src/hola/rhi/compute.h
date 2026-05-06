#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/thread_pool.h"
#include "hola/core/cancel_token.h"
#include <functional>
#include <vector>

namespace hola::rhi {

// Represents a 2D compute dispatch (like GPU compute shaders but on CPU)
struct ComputeDispatch {
    using KernelFunc = std::function<void(i32 x, i32 y, i32 thread_id)>;

    i32 width = 0;          // total work items X
    i32 height = 0;         // total work items Y
    i32 tile_size = 32;     // tile size for work distribution
    KernelFunc kernel;
};

// Execute a compute dispatch on the CPU thread pool
Result<void> dispatch_compute(
    const ComputeDispatch& dispatch,
    ThreadPool* pool = nullptr,
    CancelTokenPtr cancel = nullptr);

// Execute a 1D compute dispatch
Result<void> dispatch_1d(
    i32 count,
    std::function<void(i32 index, i32 thread_id)> kernel,
    i32 tile_size = 256,
    ThreadPool* pool = nullptr,
    CancelTokenPtr cancel = nullptr);

// Parallel for-each over a range
template <typename Func>
Result<void> parallel_for(i32 begin, i32 end, Func&& func, ThreadPool* pool = nullptr) {
    return dispatch_1d(end - begin, [&](i32 i, i32) { func(begin + i); }, 256, pool);
}

} // namespace hola::rhi
