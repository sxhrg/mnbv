// hola/core/sparse_set.h - 稀疏集合与槽位映射
#pragma once

#include "hola/core/types.h"
#include <cassert>
#include <type_traits>
#include <utility>
#include <vector>

namespace hola {

// SparseSet — ECS风格稀疏集合
// 稠密数组存储实际数据（缓存友好连续内存），稀疏数组存储索引映射（O(1)查找）
// 删除使用swap-and-pop保持稠密数组紧凑
// 单线程容器，不提供线程安全
template <typename T>
class SparseSet {
public:
    using iterator = T*;
    using const_iterator = const T*;

    SparseSet() = default;

    // 插入元素，id为外部标识符。若id已存在则覆盖值。
    void insert(u32 id, T value) {
        ensure_sparse(id);
        if (sparse_[id] != null_index_) {
            // 已存在，覆盖
            dense_values_[sparse_[id]] = std::move(value);
            return;
        }
        sparse_[id] = static_cast<u32>(dense_ids_.size());
        dense_ids_.push_back(id);
        dense_values_.push_back(std::move(value));
    }

    // 删除元素，swap-and-pop保持稠密数组紧凑
    void remove(u32 id) {
        if (!contains(id)) return;

        u32 dense_idx = sparse_[id];
        u32 last_dense = static_cast<u32>(dense_ids_.size()) - 1;

        if (dense_idx != last_dense) {
            // 把最后一个元素交换到被删除的位置
            u32 last_id = dense_ids_[last_dense];
            dense_ids_[dense_idx] = last_id;
            dense_values_[dense_idx] = std::move(dense_values_[last_dense]);
            sparse_[last_id] = dense_idx;
        }

        dense_ids_.pop_back();
        dense_values_.pop_back();
        sparse_[id] = null_index_;
    }

    bool contains(u32 id) const {
        return id < static_cast<u32>(sparse_.size())
            && sparse_[id] != null_index_;
    }

    T* get(u32 id) {
        if (!contains(id)) return nullptr;
        return &dense_values_[sparse_[id]];
    }

    const T* get(u32 id) const {
        if (!contains(id)) return nullptr;
        return &dense_values_[sparse_[id]];
    }

    // 通过id获取在稠密数组中的索引，不存在返回null_index
    u32 dense_index(u32 id) const {
        if (!contains(id)) return null_index_;
        return sparse_[id];
    }

    // 获取稠密数组中第i个元素的外部id
    u32 id_at(u32 dense_idx) const {
        assert(dense_idx < static_cast<u32>(dense_ids_.size()));
        return dense_ids_[dense_idx];
    }

    i32 size() const { return static_cast<i32>(dense_ids_.size()); }
    i32 capacity() const { return static_cast<i32>(sparse_.size()); }
    bool empty() const { return dense_ids_.empty(); }

    void clear() {
        sparse_.clear();
        dense_ids_.clear();
        dense_values_.clear();
    }

    // 遍历稠密数组（缓存友好）
    iterator begin() { return dense_values_.data(); }
    iterator end() { return dense_values_.data() + dense_values_.size(); }
    const_iterator begin() const { return dense_values_.data(); }
    const_iterator end() const { return dense_values_.data() + dense_values_.size(); }

    T* data() { return dense_values_.data(); }
    const T* data() const { return dense_values_.data(); }

    static constexpr u32 null_index_ = ~u32(0);

private:
    void ensure_sparse(u32 id) {
        if (id >= static_cast<u32>(sparse_.size())) {
            sparse_.resize(static_cast<size_t>(id) + 1, null_index_);
        }
    }

    std::vector<u32> sparse_;        // id -> dense index
    std::vector<u32> dense_ids_;     // dense index -> id
    std::vector<T>   dense_values_;  // dense index -> value
};

// SlotKey — 槽位键，index + generation
struct SlotKey {
    u32 index = 0;
    u32 generation = 0;

    bool is_valid() const { return generation != 0; }
    bool operator==(const SlotKey&) const = default;
};

// SlotMap — 带代际验证的槽位映射
// 基于SparseSet思想，加入generation计数防止use-after-free
// 返回SlotKey（index + generation），槽位可复用
// 单线程容器，不提供线程安全
// 注意：insert/remove 操作会使所有迭代器失效，不要在遍历中修改容器
// generation溢出保护：溢出到0的槽位永久退役，不再复用
template <typename T>
class SlotMap {
    static_assert(std::is_default_constructible_v<T>,
        "SlotMap requires DefaultConstructible type");

public:
    SlotMap() = default;

    SlotKey insert(T value) {
        u32 idx;
        if (!free_list_.empty()) {
            idx = free_list_.back();
            free_list_.pop_back();
            slots_[idx].value = std::move(value);
            slots_[idx].alive = true;
            slots_[idx].dense_idx = static_cast<u32>(dense_indices_.size());
        } else {
            idx = static_cast<u32>(slots_.size());
            Slot s;
            s.value = std::move(value);
            s.generation = 1;
            s.alive = true;
            s.dense_idx = static_cast<u32>(dense_indices_.size());
            slots_.push_back(std::move(s));
        }
        dense_indices_.push_back(idx);
        return {idx, slots_[idx].generation};
    }

    bool remove(SlotKey key) {
        if (!is_valid(key)) return false;

        u32 idx = key.index;
        u32 dense_idx = slots_[idx].dense_idx;
        u32 last_dense = static_cast<u32>(dense_indices_.size()) - 1;

        if (dense_idx != last_dense) {
            u32 last_slot_idx = dense_indices_[last_dense];
            dense_indices_[dense_idx] = last_slot_idx;
            slots_[last_slot_idx].dense_idx = dense_idx;
        }

        dense_indices_.pop_back();

        slots_[idx].alive = false;
        slots_[idx].generation++;
        slots_[idx].value = T{};
        // generation溢出保护：回绕到0时槽位永久退役
        if (slots_[idx].generation != 0) {
            free_list_.push_back(idx);
        }
        return true;
    }

    T* get(SlotKey key) {
        if (!is_valid(key)) return nullptr;
        return &slots_[key.index].value;
    }

    const T* get(SlotKey key) const {
        if (!is_valid(key)) return nullptr;
        return &slots_[key.index].value;
    }

    bool is_valid(SlotKey key) const {
        return key.index < static_cast<u32>(slots_.size())
            && slots_[key.index].generation == key.generation
            && slots_[key.index].alive;
    }

    i32 size() const { return static_cast<i32>(dense_indices_.size()); }
    i32 capacity() const { return static_cast<i32>(slots_.size()); }
    bool empty() const { return dense_indices_.empty(); }

    void clear() {
        slots_.clear();
        free_list_.clear();
        dense_indices_.clear();
    }

    // 遍历所有活跃元素
    // 通过 dense_indices_ 索引间接访问 slots_，避免指针悬空问题
    i32 active_count() const { return static_cast<i32>(dense_indices_.size()); }

    T& value_at(i32 i) {
        assert(i >= 0 && i < active_count());
        return slots_[dense_indices_[static_cast<size_t>(i)]].value;
    }

    const T& value_at(i32 i) const {
        assert(i >= 0 && i < active_count());
        return slots_[dense_indices_[static_cast<size_t>(i)]].value;
    }

    SlotKey key_at(i32 i) const {
        assert(i >= 0 && i < active_count());
        u32 slot_idx = dense_indices_[static_cast<size_t>(i)];
        return {slot_idx, slots_[slot_idx].generation};
    }

    // 迭代器：通过索引间接访问，slots_ realloc后仍安全
    class Iterator {
    public:
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = T*;
        using reference = T&;
        using iterator_category = std::forward_iterator_tag;

        Iterator(SlotMap* map, i32 idx) : map_(map), idx_(idx) {}
        T& operator*() const { return map_->value_at(idx_); }
        T* operator->() const { return &map_->value_at(idx_); }
        Iterator& operator++() { ++idx_; return *this; }
        Iterator operator++(int) { Iterator tmp = *this; ++idx_; return tmp; }
        bool operator==(const Iterator& o) const { return idx_ == o.idx_; }
        bool operator!=(const Iterator& o) const { return idx_ != o.idx_; }
    private:
        SlotMap* map_;
        i32 idx_;
    };

    class ConstIterator {
    public:
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = const T*;
        using reference = const T&;
        using iterator_category = std::forward_iterator_tag;

        ConstIterator(const SlotMap* map, i32 idx) : map_(map), idx_(idx) {}
        const T& operator*() const { return map_->value_at(idx_); }
        const T* operator->() const { return &map_->value_at(idx_); }
        ConstIterator& operator++() { ++idx_; return *this; }
        ConstIterator operator++(int) { ConstIterator tmp = *this; ++idx_; return tmp; }
        bool operator==(const ConstIterator& o) const { return idx_ == o.idx_; }
        bool operator!=(const ConstIterator& o) const { return idx_ != o.idx_; }
    private:
        const SlotMap* map_;
        i32 idx_;
    };

    Iterator begin() { return Iterator(this, 0); }
    Iterator end() { return Iterator(this, active_count()); }
    ConstIterator begin() const { return ConstIterator(this, 0); }
    ConstIterator end() const { return ConstIterator(this, active_count()); }

private:
    struct Slot {
        T value{};
        u32 generation = 0;
        u32 dense_idx = 0;
        bool alive = false;
    };

    std::vector<Slot> slots_;
    std::vector<u32> free_list_;
    std::vector<u32> dense_indices_;  // 活跃slot的索引（不存指针，避免realloc悬空）
};

} // namespace hola
