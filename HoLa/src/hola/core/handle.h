// hola/core/handle.h - generational typed resource handle
#pragma once

#include "hola/core/types.h"
#include <vector>
#include <cassert>

namespace hola {

// Handle is a lightweight reference to a resource in a HandlePool.
// The generation counter prevents use-after-free.
template <typename Tag>
struct Handle {
    u32 index = 0;
    u32 generation = 0;

    bool is_valid() const { return generation != 0; }
    bool operator==(const Handle&) const = default;
};

// HandlePool manages a set of resources accessed via Handles.
template <typename Tag, typename T>
class HandlePool {
public:
    Handle<Tag> insert(T value) {
        if (!free_list_.empty()) {
            u32 idx = free_list_.back();
            free_list_.pop_back();
            entries_[idx].value = std::move(value);
            entries_[idx].alive = true;
            return {idx, entries_[idx].generation};
        }
        u32 idx = static_cast<u32>(entries_.size());
        entries_.push_back({std::move(value), 1, true});
        return {idx, 1};
    }

    void remove(Handle<Tag> h) {
        if (!is_valid(h)) return;
        entries_[h.index].alive = false;
        entries_[h.index].generation++;
        entries_[h.index].value = T{};
        free_list_.push_back(h.index);
    }

    T* get(Handle<Tag> h) {
        if (!is_valid(h)) return nullptr;
        return &entries_[h.index].value;
    }

    const T* get(Handle<Tag> h) const {
        if (!is_valid(h)) return nullptr;
        return &entries_[h.index].value;
    }

    bool is_valid(Handle<Tag> h) const {
        return h.index < static_cast<u32>(entries_.size())
            && entries_[h.index].generation == h.generation
            && entries_[h.index].alive;
    }

    size_t size() const {
        size_t count = 0;
        for (auto& e : entries_) if (e.alive) ++count;
        return count;
    }

    size_t capacity() const { return entries_.size(); }

    void clear() {
        entries_.clear();
        free_list_.clear();
    }

private:
    struct Entry {
        T value{};
        u32 generation = 0;
        bool alive = false;
    };

    std::vector<Entry> entries_;
    std::vector<u32> free_list_;
};

} // namespace hola
