// hola/core/arena.h - linear arena allocator for per-frame temporary allocations
#pragma once

#include "hola/core/types.h"
#include <cstddef>
#include <vector>
#include <new>
#include <utility>

namespace hola {

class Arena {
public:
    explicit Arena(size_t initial_capacity = 64 * 1024);
    ~Arena();

    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;
    Arena(Arena&&) noexcept;
    Arena& operator=(Arena&&) noexcept;

    // Allocate raw memory with alignment
    void* allocate(size_t size, size_t alignment = alignof(std::max_align_t));

    // Construct an object in arena memory
    template <typename T, typename... Args>
    T* create(Args&&... args) {
        void* mem = allocate(sizeof(T), alignof(T));
        if (!mem) return nullptr;
        return new (mem) T(std::forward<Args>(args)...);
    }

    // Reset arena - reuse memory without freeing
    void reset();

    size_t used() const;
    size_t capacity() const;
    size_t block_count() const;

private:
    struct Block {
        u8* data = nullptr;
        size_t size = 0;
        size_t used = 0;
    };

    void* allocate_from_new_block(size_t size, size_t alignment);
    static size_t align_up(size_t value, size_t alignment);

    std::vector<Block> blocks_;
    size_t current_block_ = 0;
    size_t default_block_size_;
};

} // namespace hola
