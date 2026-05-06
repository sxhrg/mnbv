// hola/render/render_cache.cpp
#include "hola/render/render_cache.h"
#include "hola/core/logger.h"
#include <fstream>

namespace hola {

RenderCache::RenderCache() {
    // 默认磁盘缓存路径
#ifdef HOLA_PLATFORM_WINDOWS
    disk_path_ = std::string(std::getenv("TEMP") ? std::getenv("TEMP") : ".") + "/hola_cache";
#else
    disk_path_ = "/tmp/hola_cache";
#endif
}

RenderCache::~RenderCache() {
    clear();
}

void RenderCache::set_disk_cache_path(const std::string& path) {
    disk_path_ = path;
}

bool RenderCache::has(const CacheKey& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.count(key) > 0;
}

BufferPtr RenderCache::get(const CacheKey& key) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(key);
    if (it == entries_.end()) return nullptr;

    auto& [entry, lru_it] = it->second;

    // 更新 LRU 位置
    lru_.erase(lru_it);
    lru_.push_front(key);
    lru_it = lru_.begin();

    // 如果在磁盘上，加载到内存
    if (entry.on_disk && !entry.data) {
        entry.data = load_from_disk(entry);
        if (entry.data) {
            memory_used_ += entry.size_bytes;
        }
    }

    return entry.data;
}

void RenderCache::put(const CacheKey& key, BufferPtr data) {
    if (!data) return;

    std::lock_guard<std::mutex> lock(mutex_);

    // 如果已存在，先移除
    auto it = entries_.find(key);
    if (it != entries_.end()) {
        auto& [old_entry, old_lru_it] = it->second;
        if (old_entry.data) memory_used_ -= old_entry.size_bytes;
        lru_.erase(old_lru_it);
        entries_.erase(it);
    }

    // 检查内存限制，必要时驱逐
    size_t new_size = data->size();
    while (memory_used_ + new_size > memory_limit_ && !lru_.empty()) {
        // 驱逐最旧的
        auto& oldest_key = lru_.back();
        auto oit = entries_.find(oldest_key);
        if (oit != entries_.end()) {
            auto& [old_entry, _] = oit->second;
            // 尝试写入磁盘
            if (!old_entry.on_disk && disk_used_ < disk_limit_) {
                save_to_disk(old_entry);
            }
            if (old_entry.data) {
                memory_used_ -= old_entry.size_bytes;
                old_entry.data = nullptr;
            }
            if (!old_entry.on_disk) {
                entries_.erase(oit);
            }
        }
        lru_.pop_back();
    }

    // 插入新条目
    CacheEntry entry;
    entry.key = key;
    entry.data = data;
    entry.size_bytes = new_size;

    lru_.push_front(key);
    entries_[key] = {entry, lru_.begin()};
    memory_used_ += new_size;

    entry_added.emit(key);
}

void RenderCache::invalidate(u64 node_id, const TimeRange& range) {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<CacheKey> to_remove;
    for (auto& [key, pair] : entries_) {
        if (key.node_id == node_id) {
            Rational entry_time(key.time_num, key.time_den);
            if (range.contains(entry_time)) {
                to_remove.push_back(key);
            }
        }
    }

    for (auto& key : to_remove) {
        auto it = entries_.find(key);
        if (it != entries_.end()) {
            auto& [entry, lru_it] = it->second;
            if (entry.data) memory_used_ -= entry.size_bytes;
            lru_.erase(lru_it);
            entries_.erase(it);
            entry_removed.emit(key);
        }
    }
}

void RenderCache::invalidate_all(u64 node_id) {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<CacheKey> to_remove;
    for (auto& [key, _] : entries_) {
        if (key.node_id == node_id) to_remove.push_back(key);
    }

    for (auto& key : to_remove) {
        auto it = entries_.find(key);
        if (it != entries_.end()) {
            auto& [entry, lru_it] = it->second;
            if (entry.data) memory_used_ -= entry.size_bytes;
            lru_.erase(lru_it);
            entries_.erase(it);
            entry_removed.emit(key);
        }
    }
}

void RenderCache::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
    lru_.clear();
    memory_used_ = 0;
}

i32 RenderCache::entry_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<i32>(entries_.size());
}

bool RenderCache::save_to_disk(CacheEntry& entry) {
    if (disk_path_.empty() || !entry.data) return false;

    try {
        std::filesystem::create_directories(disk_path_);

        // 生成文件名
        char filename[256];
        std::snprintf(filename, sizeof(filename), "%llu_%lld_%lld_%llu.cache",
                      static_cast<unsigned long long>(entry.key.node_id),
                      static_cast<long long>(entry.key.time_num),
                      static_cast<long long>(entry.key.time_den),
                      static_cast<unsigned long long>(entry.key.params_hash));

        entry.disk_path = disk_path_ + "/" + filename;

        std::ofstream file(entry.disk_path, std::ios::binary);
        if (!file) return false;

        file.write(reinterpret_cast<const char*>(entry.data->data()), entry.data->size());
        entry.on_disk = true;
        disk_used_ += entry.size_bytes;
        return true;
    } catch (...) {
        return false;
    }
}

BufferPtr RenderCache::load_from_disk(const CacheEntry& entry) {
    if (entry.disk_path.empty()) return nullptr;

    try {
        std::ifstream file(entry.disk_path, std::ios::binary | std::ios::ate);
        if (!file) return nullptr;

        auto size = file.tellg();
        file.seekg(0);

        auto buf = Buffer::Alloc(static_cast<size_t>(size));
        if (!buf) return nullptr;

        file.read(reinterpret_cast<char*>(buf->data()), size);
        return buf;
    } catch (...) {
        return nullptr;
    }
}

} // namespace hola
