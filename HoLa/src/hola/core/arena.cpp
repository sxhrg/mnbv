// hola/core/arena.cpp - linear arena allocator implementation
#include "hola/core/arena.h"
#include <algorithm>
#include <cstdlib>

namespace hola {

Arena::Arena(size_t initial_capacity)
    : default_block_size_(initial_capacity) {
    Block block;
    block.data = static_cast<u8*>(std::malloc(initial_capacity));
    block.size = initial_capacity;
    block.used = 0;
    blocks_.push_back(block);
}

Arena::~Arena() {
    for (auto& block : blocks_) {
        std::free(block.data);
    }
    blocks_.clear();
}

Arena::Arena(Arena&& other) noexcept
    : blocks_(std::move(other.blocks_))
    , current_block_(other.current_block_)
    , default_block_size_(other.default_block_size_) {
    other.current_block_ = 0;
    other.default_block_size_ = 0;
}

Arena& Arena::operator=(Arena&& other) noexcept {
    if (this != &other) {
        for (auto& block : blocks_) {
            std::free(block.data);
        }
        blocks_ = std::move(other.blocks_);
        current_block_ = other.current_block_;
        default_block_size_ = other.default_block_size_;
        other.current_block_ = 0;
        other.default_block_size_ = 0;
    }
    return *this;
}

size_t Arena::align_up(size_t value, size_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

void* Arena::allocate(size_t size, size_t alignment) {
    // Try current block first
    if (current_block_ < blocks_.size()) {
        Block& block = blocks_[current_block_];
        size_t aligned_offset = align_up(block.used, alignment);
        if (aligned_offset + size <= block.size) {
            block.used = aligned_offset + size;
            return block.data + aligned_offset;
        }
    }

    // Try subsequent existing blocks (available after reset)
    for (size_t i = current_block_ + 1; i < blocks_.size(); ++i) {
        Block& block = blocks_[i];
        size_t aligned_offset = align_up(block.used, alignment);
        if (aligned_offset + size <= block.size) {
            current_block_ = i;
            block.used = aligned_offset + size;
            return block.data + aligned_offset;
        }
    }

    // Allocate a new block
    return allocate_from_new_block(size, alignment);
}

void* Arena::allocate_from_new_block(size_t size, size_t alignment) {
    size_t block_size = std::max(default_block_size_, size + alignment);
    Block block;
    block.data = static_cast<u8*>(std::malloc(block_size));
    block.size = block_size;
    block.used = 0;

    size_t aligned_offset = align_up(block.used, alignment);
    block.used = aligned_offset + size;

    blocks_.push_back(block);
    current_block_ = blocks_.size() - 1;
    return block.data + aligned_offset;
}

void Arena::reset() {
    for (auto& block : blocks_) {
        block.used = 0;
    }
    current_block_ = 0;
}

size_t Arena::used() const {
    size_t total = 0;
    for (auto& block : blocks_) {
        total += block.used;
    }
    return total;
}

size_t Arena::capacity() const {
    size_t total = 0;
    for (auto& block : blocks_) {
        total += block.size;
    }
    return total;
}

size_t Arena::block_count() const {
    return blocks_.size();
}

} // namespace hola
