#pragma once

#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <list>
#include <mutex>
#include <functional>
#include <chrono>

namespace hala {
namespace db {

// 缓存策略
enum class CachePolicy {
    LRU,           // 最近最少使用
    LFU,           // 最不经常使用
    FIFO,          // 先进先出
    WRITE_THROUGH, // 写穿透
    WRITE_BACK     // 写回
};

// 缓存项
template<typename K, typename V>
struct CacheEntry {
    K key;
    V value;
    size_t access_count;
    std::chrono::steady_clock::time_point last_access;
    bool dirty;

    CacheEntry(const K& k, const V& v)
        : key(k), value(v), access_count(0),
          last_access(std::chrono::steady_clock::now()),
          dirty(false) {}
};

// LRU缓存实现
template<typename K, typename V>
class LRUCache {
public:
    using EvictionCallback = std::function<void(const K&, const V&, bool dirty)>;

    explicit LRUCache(size_t capacity)
        : capacity_(capacity), eviction_callback_(nullptr) {}

    void set_eviction_callback(EvictionCallback callback) {
        eviction_callback_ = callback;
    }

    bool put(const K& key, const V& value, bool dirty = false) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_map_.find(key);
        if (it != cache_map_.end()) {
            // 更新现有项
            it->second->value = value;
            it->second->dirty = dirty;
            it->second->last_access = std::chrono::steady_clock::now();

            // 移到列表前端
            cache_list_.splice(cache_list_.begin(), cache_list_, it->second);
            return true;
        }

        // 检查容量
        if (cache_list_.size() >= capacity_) {
            evict_one();
        }

        // 添加新项
        cache_list_.emplace_front(key, value);
        cache_list_.front().dirty = dirty;
        cache_map_[key] = cache_list_.begin();
        return true;
    }

    std::optional<V> get(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_map_.find(key);
        if (it == cache_map_.end()) {
            return std::nullopt;
        }

        // 更新访问时间并移到前端
        it->second->last_access = std::chrono::steady_clock::now();
        it->second->access_count++;
        cache_list_.splice(cache_list_.begin(), cache_list_, it->second);

        return it->second->value;
    }

    bool contains(const K& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_map_.find(key) != cache_map_.end();
    }

    bool remove(const K& key) {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = cache_map_.find(key);
        if (it == cache_map_.end()) {
            return false;
        }

        // 如果有回调且项是脏的，调用回调
        if (eviction_callback_ && it->second->dirty) {
            eviction_callback_(it->second->key, it->second->value, true);
        }

        cache_list_.erase(it->second);
        cache_map_.erase(it);
        return true;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);

        // 刷新所有脏项
        if (eviction_callback_) {
            for (auto& entry : cache_list_) {
                if (entry.dirty) {
                    eviction_callback_(entry.key, entry.value, true);
                }
            }
        }

        cache_list_.clear();
        cache_map_.clear();
    }

    void flush_dirty() {
        std::lock_guard<std::mutex> lock(mutex_);

        if (!eviction_callback_) {
            return;
        }

        for (auto& entry : cache_list_) {
            if (entry.dirty) {
                eviction_callback_(entry.key, entry.value, true);
                entry.dirty = false;
            }
        }
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_list_.size();
    }

    size_t capacity() const {
        return capacity_;
    }

    void set_capacity(size_t new_capacity) {
        std::lock_guard<std::mutex> lock(mutex_);
        capacity_ = new_capacity;

        while (cache_list_.size() > capacity_) {
            evict_one();
        }
    }

    // 统计信息
    struct Stats {
        size_t hits;
        size_t misses;
        size_t evictions;
        size_t dirty_evictions;
    };

    Stats get_stats() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return stats_;
    }

    void reset_stats() {
        std::lock_guard<std::mutex> lock(mutex_);
        stats_ = Stats{0, 0, 0, 0};
    }

private:
    void evict_one() {
        if (cache_list_.empty()) {
            return;
        }

        // 移除最后一个（最久未使用）
        auto& entry = cache_list_.back();

        if (eviction_callback_) {
            eviction_callback_(entry.key, entry.value, entry.dirty);
            if (entry.dirty) {
                stats_.dirty_evictions++;
            }
        }

        cache_map_.erase(entry.key);
        cache_list_.pop_back();
        stats_.evictions++;
    }

    size_t capacity_;
    std::list<CacheEntry<K, V>> cache_list_;
    std::unordered_map<K, typename std::list<CacheEntry<K, V>>::iterator> cache_map_;
    EvictionCallback eviction_callback_;
    mutable std::mutex mutex_;
    Stats stats_;
};

// 写回缓存
template<typename K, typename V>
class WriteBackCache {
public:
    using WriteCallback = std::function<bool(const K&, const V&)>;
    using ReadCallback = std::function<std::optional<V>(const K&)>;

    WriteBackCache(size_t capacity, WriteCallback write_cb, ReadCallback read_cb)
        : cache_(capacity), write_callback_(write_cb), read_callback_(read_cb) {

        cache_.set_eviction_callback([this](const K& key, const V& value, bool dirty) {
            if (dirty && write_callback_) {
                write_callback_(key, value);
            }
        });
    }

    bool put(const K& key, const V& value) {
        return cache_.put(key, value, true);
    }

    std::optional<V> get(const K& key) {
        auto cached = cache_.get(key);
        if (cached) {
            return cached;
        }

        // 缓存未命中，从后端读取
        if (read_callback_) {
            auto value = read_callback_(key);
            if (value) {
                cache_.put(key, *value, false);
            }
            return value;
        }

        return std::nullopt;
    }

    void flush() {
        cache_.flush_dirty();
    }

    void clear() {
        cache_.clear();
    }

    size_t size() const {
        return cache_.size();
    }

private:
    LRUCache<K, V> cache_;
    WriteCallback write_callback_;
    ReadCallback read_callback_;
};

// 分层缓存
template<typename K, typename V>
class TieredCache {
public:
    TieredCache(size_t l1_capacity, size_t l2_capacity)
        : l1_cache_(l1_capacity), l2_cache_(l2_capacity) {

        // L1驱逐时放入L2
        l1_cache_.set_eviction_callback([this](const K& key, const V& value, bool dirty) {
            l2_cache_.put(key, value, dirty);
        });
    }

    bool put(const K& key, const V& value, bool dirty = false) {
        return l1_cache_.put(key, value, dirty);
    }

    std::optional<V> get(const K& key) {
        // 先查L1
        auto result = l1_cache_.get(key);
        if (result) {
            return result;
        }

        // 再查L2
        result = l2_cache_.get(key);
        if (result) {
            // 提升到L1
            l1_cache_.put(key, *result, false);
        }

        return result;
    }

    void flush() {
        l1_cache_.flush_dirty();
        l2_cache_.flush_dirty();
    }

    void clear() {
        l1_cache_.clear();
        l2_cache_.clear();
    }

private:
    LRUCache<K, V> l1_cache_;
    LRUCache<K, V> l2_cache_;
};

} // namespace db
} // namespace hala
