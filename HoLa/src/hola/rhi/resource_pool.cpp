#include "hola/rhi/resource_pool.h"
#include "hola/img/pixel.h"
#include <algorithm>

namespace hola::rhi {

ResourcePool::ResourcePool(i32 max_pool_size)
    : max_pool_size_(max_pool_size) {}

size_t ResourcePool::PoolKeyHash::operator()(const PoolKey& k) const {
    size_t h = std::hash<i32>{}(k.width);
    h ^= std::hash<i32>{}(k.height) + 0x9e3779b9 + (h << 6) + (h >> 2);
    h ^= std::hash<i32>{}(static_cast<i32>(k.format)) + 0x9e3779b9 + (h << 6) + (h >> 2);
    return h;
}

std::shared_ptr<img::Image> ResourcePool::acquire(i32 width, i32 height, PixelFormat format) {
    std::lock_guard<std::mutex> lock(mutex_);

    PoolKey key{width, height, format};
    auto it = pools_.find(key);
    if (it != pools_.end() && !it->second.empty()) {
        auto img = std::move(it->second.back());
        it->second.pop_back();
        ++active_count_;
        return img;
    }

    // Create new image
    auto result = img::Image::create(width, height, format);
    if (!result.ok()) return nullptr;
    ++active_count_;
    return result.value();
}

void ResourcePool::release(std::shared_ptr<img::Image> image) {
    if (!image) return;

    std::lock_guard<std::mutex> lock(mutex_);
    --active_count_;

    // Count total pooled images
    i32 total_pooled = 0;
    for (const auto& [k, v] : pools_) {
        total_pooled += static_cast<i32>(v.size());
    }

    if (total_pooled >= max_pool_size_) {
        return; // drop the image, pool is full
    }

    PoolKey key{image->width(), image->height(), image->format()};
    pools_[key].push_back(std::move(image));
}

i32 ResourcePool::pool_size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    i32 total = 0;
    for (const auto& [k, v] : pools_) {
        total += static_cast<i32>(v.size());
    }
    return total;
}

i32 ResourcePool::active_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_count_;
}

i64 ResourcePool::total_memory() const {
    std::lock_guard<std::mutex> lock(mutex_);
    i64 total = 0;
    for (const auto& [k, v] : pools_) {
        for (const auto& img : v) {
            total += static_cast<i64>(img->stride()) * img->height();
        }
    }
    return total;
}

void ResourcePool::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    pools_.clear();
}

void ResourcePool::trim(i32 target_size) {
    std::lock_guard<std::mutex> lock(mutex_);

    i32 total = 0;
    for (const auto& [k, v] : pools_) {
        total += static_cast<i32>(v.size());
    }

    while (total > target_size) {
        // Find the bucket with the most entries and remove from it
        auto largest = pools_.end();
        size_t largest_size = 0;
        for (auto it = pools_.begin(); it != pools_.end(); ++it) {
            if (it->second.size() > largest_size) {
                largest_size = it->second.size();
                largest = it;
            }
        }
        if (largest == pools_.end() || largest_size == 0) break;

        largest->second.pop_back();
        --total;

        if (largest->second.empty()) {
            pools_.erase(largest);
        }
    }
}

} // namespace hola::rhi
