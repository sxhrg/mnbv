#include "hola/core/buffer.h"

#include <cstdlib>
#include <cstring>

namespace hola {

Buffer::Storage::~Storage() {
    if (free_fn) {
        free_fn(data, opaque);
    } else if (owned && data) {
        std::free(data);
    }
}

Buffer::Buffer(std::shared_ptr<Storage> storage, size_t offset, size_t size)
    : storage_(std::move(storage)), size_(size), offset_(offset) {}

Buffer::~Buffer() = default;

BufferPtr Buffer::Alloc(size_t size) {
    auto storage = std::make_shared<Storage>();
    storage->data = static_cast<u8*>(std::malloc(size));
    if (!storage->data) {
        return nullptr;
    }
    storage->size = size;
    storage->owned = true;
    return BufferPtr(new Buffer(std::move(storage), 0, size));
}

BufferPtr Buffer::Wrap(u8* data, size_t size, FreeFunc free_fn, void* opaque) {
    auto storage = std::make_shared<Storage>();
    storage->data = data;
    storage->size = size;
    storage->free_fn = std::move(free_fn);
    storage->opaque = opaque;
    return BufferPtr(new Buffer(std::move(storage), 0, size));
}

u8* Buffer::data() const {
    return storage_ ? storage_->data + offset_ : nullptr;
}

bool Buffer::writable() const {
    return storage_ && !readonly_ && storage_.use_count() == 1 && !storage_->readonly;
}

BufferPtr Buffer::slice(size_t offset, size_t length) const {
    if (!storage_ || offset > size_ || length > size_ - offset) {
        return nullptr;
    }

    return BufferPtr(new Buffer(storage_, offset_ + offset, length));
}

algo::BufferViewDesc Buffer::describe_view(size_t offset, size_t length) const {
    algo::BufferViewDesc view;
    if (offset > size_) {
        view.byte_offset = -1;
        view.byte_size = -1;
        return view;
    }

    const size_t resolved_length = (length == 0) ? (size_ - offset) : length;
    if (resolved_length > size_ - offset) {
        view.byte_offset = -1;
        view.byte_size = -1;
        return view;
    }

    view.device = algo::DeviceType::Host;
    view.access = (readonly_ || (storage_ && storage_->readonly)) ? algo::AccessMode::ReadOnly
                                                                  : algo::AccessMode::ReadWrite;
    view.byte_offset = static_cast<i64>(offset_ + offset);
    view.byte_size = static_cast<i64>(resolved_length);
    return view;
}

BufferPtr Buffer::make_writable() {
    if (writable()) {
        return shared_from_this();
    }

    auto copy = Alloc(size_);
    if (!copy) {
        return nullptr;
    }

    if (size_ > 0 && data()) {
        std::memcpy(copy->data(), data(), size_);
    }
    return copy;
}

void Buffer::set_readonly(bool v) {
    readonly_ = v;
}

BufferPool::State::State(size_t buffer_size_in, i32 max_count_in)
    : buffer_size(buffer_size_in), max_count(max_count_in) {}

BufferPool::State::~State() {
    flush();
}

u8* BufferPool::State::acquire() {
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (free_list) {
            Entry* entry = free_list;
            free_list = entry->next;
            u8* data = entry->data;
            delete entry;
            --free_count;
            return data;
        }
    }

    u8* data = static_cast<u8*>(std::malloc(buffer_size));
    if (!data) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(mutex);
    ++total_count;
    return data;
}

void BufferPool::State::recycle(u8* data) {
    if (!data) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex);
    if (free_count < max_count) {
        free_list = new Entry{data, free_list};
        ++free_count;
    } else {
        std::free(data);
        --total_count;
    }
}

i32 BufferPool::State::available() const {
    std::lock_guard<std::mutex> lock(mutex);
    return free_count;
}

void BufferPool::State::flush() {
    std::lock_guard<std::mutex> lock(mutex);
    while (free_list) {
        Entry* entry = free_list;
        free_list = entry->next;
        std::free(entry->data);
        delete entry;
        --free_count;
        --total_count;
    }
}

BufferPool::BufferPool(size_t buffer_size, i32 max_count)
    : state_(std::make_shared<State>(buffer_size, max_count)) {}

BufferPool::~BufferPool() {
    flush();
}

BufferPtr BufferPool::get() {
    if (!state_) {
        return nullptr;
    }

    u8* data = state_->acquire();
    if (!data) {
        return nullptr;
    }

    auto state = state_;
    const size_t buffer_size = state->buffer_size;
    return Buffer::Wrap(
        data,
        buffer_size,
        [state](u8* recycled, void*) { state->recycle(recycled); },
        nullptr);
}

i32 BufferPool::available() const {
    return state_ ? state_->available() : 0;
}

void BufferPool::flush() {
    if (state_) {
        state_->flush();
    }
}

} // namespace hola
