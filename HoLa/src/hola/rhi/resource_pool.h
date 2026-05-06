#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/img/image.h"
#include <memory>
#include <vector>
#include <mutex>
#include <unordered_map>

namespace hola::rhi {

// Pool of reusable image resources to avoid repeated allocation
class ResourcePool {
public:
    explicit ResourcePool(i32 max_pool_size = 64);

    // Acquire an image from the pool (or create new if none available)
    std::shared_ptr<img::Image> acquire(i32 width, i32 height, PixelFormat format);

    // Return an image to the pool for reuse
    void release(std::shared_ptr<img::Image> image);

    // Get pool statistics
    i32 pool_size() const;
    i32 active_count() const;
    i64 total_memory() const;

    // Clear all pooled resources
    void clear();

    // Trim pool to target size
    void trim(i32 target_size);

private:
    struct PoolKey {
        i32 width, height;
        PixelFormat format;
        bool operator==(const PoolKey&) const = default;
    };

    struct PoolKeyHash {
        size_t operator()(const PoolKey& k) const;
    };

    std::unordered_map<PoolKey, std::vector<std::shared_ptr<img::Image>>, PoolKeyHash> pools_;
    i32 max_pool_size_;
    i32 active_count_ = 0;
    mutable std::mutex mutex_;
};

} // namespace hola::rhi
