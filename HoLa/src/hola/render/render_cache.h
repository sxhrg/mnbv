// hola/render/render_cache.h - 分层缓存系统
// 借鉴 Natron 的分层缓存: 内存/磁盘 + LRU 驱逐 + Tile 缓存
#pragma once

#include "hola/core/types.h"
#include "hola/core/buffer.h"
#include "hola/core/time_range.h"
#include "hola/core/rational.h"
#include "hola/core/signal.h"
#include <unordered_map>
#include <list>
#include <mutex>
#include <string>
#include <filesystem>

namespace hola {

// ---- 缓存键 ----
struct CacheKey {
    u64         node_id = 0;        // 节点实例 ID
    i64         time_num = 0;       // 时间分子
    i64         time_den = 1;       // 时间分母
    u64         params_hash = 0;    // 渲染参数哈希

    bool operator==(const CacheKey& o) const {
        return node_id == o.node_id && time_num == o.time_num &&
               time_den == o.time_den && params_hash == o.params_hash;
    }
};

struct CacheKeyHash {
    size_t operator()(const CacheKey& k) const {
        size_t h = std::hash<u64>{}(k.node_id);
        h ^= std::hash<i64>{}(k.time_num) + 0x9e3779b9 + (h << 6) + (h >> 2);
        h ^= std::hash<i64>{}(k.time_den) + 0x9e3779b9 + (h << 6) + (h >> 2);
        h ^= std::hash<u64>{}(k.params_hash) + 0x9e3779b9 + (h << 6) + (h >> 2);
        return h;
    }
};

// ---- 缓存条目 ----
struct CacheEntry {
    CacheKey    key;
    BufferPtr   data;
    size_t      size_bytes = 0;
    bool        on_disk = false;
    std::string disk_path;
};

// ---- RenderCache: 分层缓存 ----
class RenderCache {
public:
    RenderCache();
    ~RenderCache();

    // 配置
    void set_memory_limit(size_t bytes) { memory_limit_ = bytes; }
    void set_disk_cache_path(const std::string& path);
    void set_disk_limit(size_t bytes) { disk_limit_ = bytes; }

    // 查询
    bool has(const CacheKey& key) const;
    BufferPtr get(const CacheKey& key);

    // 存入
    void put(const CacheKey& key, BufferPtr data);

    // 失效
    void invalidate(u64 node_id, const TimeRange& range);
    void invalidate_all(u64 node_id);
    void clear();

    // 统计
    size_t memory_usage() const { return memory_used_; }
    size_t disk_usage() const { return disk_used_; }
    i32 entry_count() const;

    // 信号
    Signal<const CacheKey&> entry_added;
    Signal<const CacheKey&> entry_removed;

private:
    void evict_memory();
    void evict_disk();
    bool save_to_disk(CacheEntry& entry);
    BufferPtr load_from_disk(const CacheEntry& entry);

    mutable std::mutex mutex_;

    // LRU 链表 + 哈希表
    using LruList = std::list<CacheKey>;
    LruList lru_;
    std::unordered_map<CacheKey, std::pair<CacheEntry, LruList::iterator>, CacheKeyHash> entries_;

    size_t memory_limit_ = 2ULL * 1024 * 1024 * 1024;  // 2 GB
    size_t memory_used_ = 0;
    size_t disk_limit_ = 20ULL * 1024 * 1024 * 1024;   // 20 GB
    size_t disk_used_ = 0;
    std::string disk_path_;
};

} // namespace hola
