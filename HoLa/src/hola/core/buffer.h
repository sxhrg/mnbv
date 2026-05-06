#pragma once

#include "hola/algo/descriptors.h"
#include "hola/core/types.h"

#include <functional>
#include <memory>
#include <mutex>

namespace hola {

class Buffer : public std::enable_shared_from_this<Buffer> {
public:
    using FreeFunc = std::function<void(u8* data, void* opaque)>;

    static BufferPtr Alloc(size_t size);
    static BufferPtr Wrap(u8* data, size_t size, FreeFunc free_fn, void* opaque = nullptr);

    BufferPtr slice(size_t offset, size_t length) const;

    ~Buffer();

    u8* data() const;
    size_t size() const { return size_; }
    size_t byte_offset() const { return offset_; }
    bool writable() const;
    algo::BufferViewDesc describe_view(size_t offset = 0, size_t length = 0) const;

    BufferPtr make_writable();
    void set_readonly(bool v);

private:
    struct Storage {
        u8* data = nullptr;
        size_t size = 0;
        bool owned = false;
        bool readonly = false;
        FreeFunc free_fn;
        void* opaque = nullptr;

        ~Storage();
    };

    Buffer(std::shared_ptr<Storage> storage, size_t offset, size_t size);

    std::shared_ptr<Storage> storage_;
    size_t size_ = 0;
    size_t offset_ = 0;
    bool readonly_ = false;

    friend class BufferPool;
};

class BufferPool {
public:
    explicit BufferPool(size_t buffer_size, i32 max_count = 64);
    ~BufferPool();

    BufferPtr get();
    i32 available() const;
    void flush();

    size_t buffer_size() const { return state_ ? state_->buffer_size : 0; }

private:
    struct Entry {
        u8* data = nullptr;
        Entry* next = nullptr;
    };

    struct State {
        explicit State(size_t buffer_size, i32 max_count);
        ~State();

        u8* acquire();
        void recycle(u8* data);
        i32 available() const;
        void flush();

        size_t buffer_size = 0;
        i32 max_count = 0;
        mutable std::mutex mutex;
        Entry* free_list = nullptr;
        i32 free_count = 0;
        i32 total_count = 0;
    };

    std::shared_ptr<State> state_;
};

} // namespace hola
