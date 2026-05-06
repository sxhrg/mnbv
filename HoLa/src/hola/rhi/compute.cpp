#include "hola/rhi/compute.h"
#include <thread>
#include <vector>
#include <future>

namespace hola::rhi {

Result<void> dispatch_compute(
    const ComputeDispatch& dispatch,
    ThreadPool* pool,
    CancelTokenPtr cancel)
{
    if (!dispatch.kernel) {
        return Status::invalid_argument("Compute dispatch has no kernel", "rhi");
    }
    if (dispatch.width <= 0 || dispatch.height <= 0) {
        return Status::invalid_argument("Compute dispatch dimensions must be positive", "rhi");
    }

    const i32 tile = std::max(dispatch.tile_size, 1);
    const i32 tiles_x = (dispatch.width + tile - 1) / tile;
    const i32 tiles_y = (dispatch.height + tile - 1) / tile;
    const i32 total_tiles = tiles_x * tiles_y;

    auto process_tile = [&](i32 tile_idx, i32 thread_id) {
        i32 ty = tile_idx / tiles_x;
        i32 tx = tile_idx % tiles_x;
        i32 x0 = tx * tile;
        i32 y0 = ty * tile;
        i32 x1 = std::min(x0 + tile, dispatch.width);
        i32 y1 = std::min(y0 + tile, dispatch.height);

        for (i32 y = y0; y < y1; ++y) {
            for (i32 x = x0; x < x1; ++x) {
                if (cancel && cancel->is_cancelled()) return;
                dispatch.kernel(x, y, thread_id);
            }
        }
    };

    if (pool) {
        std::vector<std::future<void>> futures;
        futures.reserve(total_tiles);

        for (i32 t = 0; t < total_tiles; ++t) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled("Compute dispatch cancelled", "rhi");
            }
            futures.push_back(pool->submit([&process_tile, t](){ process_tile(t, 0); }));
        }

        for (auto& f : futures) {
            f.get();
        }
    } else {
        for (i32 t = 0; t < total_tiles; ++t) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled("Compute dispatch cancelled", "rhi");
            }
            process_tile(t, 0);
        }
    }

    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("Compute dispatch cancelled", "rhi");
    }

    return {};
}

Result<void> dispatch_1d(
    i32 count,
    std::function<void(i32 index, i32 thread_id)> kernel,
    i32 tile_size,
    ThreadPool* pool,
    CancelTokenPtr cancel)
{
    if (!kernel) {
        return Status::invalid_argument("1D dispatch has no kernel", "rhi");
    }
    if (count <= 0) {
        return {};
    }

    const i32 tile = std::max(tile_size, 1);
    const i32 num_tiles = (count + tile - 1) / tile;

    auto process_tile = [&](i32 tile_idx, i32 thread_id) {
        i32 start = tile_idx * tile;
        i32 end = std::min(start + tile, count);
        for (i32 i = start; i < end; ++i) {
            if (cancel && cancel->is_cancelled()) return;
            kernel(i, thread_id);
        }
    };

    if (pool) {
        std::vector<std::future<void>> futures;
        futures.reserve(num_tiles);

        for (i32 t = 0; t < num_tiles; ++t) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled("1D dispatch cancelled", "rhi");
            }
            futures.push_back(pool->submit([&process_tile, t](){ process_tile(t, 0); }));
        }

        for (auto& f : futures) {
            f.get();
        }
    } else {
        for (i32 t = 0; t < num_tiles; ++t) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled("1D dispatch cancelled", "rhi");
            }
            process_tile(t, 0);
        }
    }

    if (cancel && cancel->is_cancelled()) {
        return Status::cancelled("1D dispatch cancelled", "rhi");
    }

    return {};
}

} // namespace hola::rhi
