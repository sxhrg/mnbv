// hola/core/small_vector.h - small buffer optimized vector
#pragma once

#include "hola/core/types.h"
#include <cstring>
#include <new>
#include <utility>
#include <initializer_list>
#include <algorithm>
#include <cassert>

namespace hola {

template <typename T, i32 N = 8>
class SmallVector {
public:
    using value_type = T;
    using iterator = T*;
    using const_iterator = const T*;

    SmallVector() : data_(inline_ptr()), size_(0), capacity_(N) {}

    SmallVector(std::initializer_list<T> init) : SmallVector() {
        reserve(static_cast<i32>(init.size()));
        for (auto& v : init) push_back(v);
    }

    ~SmallVector() { destroy_all(); free_heap(); }

    SmallVector(const SmallVector& other) : SmallVector() {
        reserve(other.size_);
        for (i32 i = 0; i < other.size_; ++i) {
            new (data_ + i) T(other.data_[i]);
        }
        size_ = other.size_;
    }

    SmallVector& operator=(const SmallVector& other) {
        if (this != &other) {
            clear();
            reserve(other.size_);
            for (i32 i = 0; i < other.size_; ++i) {
                new (data_ + i) T(other.data_[i]);
            }
            size_ = other.size_;
        }
        return *this;
    }

    SmallVector(SmallVector&& other) noexcept : SmallVector() {
        if (other.is_inline()) {
            for (i32 i = 0; i < other.size_; ++i) {
                new (data_ + i) T(std::move(other.data_[i]));
            }
            size_ = other.size_;
        } else {
            data_ = other.data_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.data_ = other.inline_ptr();
            other.size_ = 0;
            other.capacity_ = N;
        }
    }

    SmallVector& operator=(SmallVector&& other) noexcept {
        if (this != &other) {
            destroy_all();
            free_heap();
            data_ = inline_ptr();
            size_ = 0;
            capacity_ = N;
            if (other.is_inline()) {
                for (i32 i = 0; i < other.size_; ++i) {
                    new (data_ + i) T(std::move(other.data_[i]));
                }
                size_ = other.size_;
            } else {
                data_ = other.data_;
                size_ = other.size_;
                capacity_ = other.capacity_;
                other.data_ = other.inline_ptr();
                other.size_ = 0;
                other.capacity_ = N;
            }
        }
        return *this;
    }

    void push_back(const T& v) {
        if (size_ >= capacity_) grow();
        new (data_ + size_) T(v);
        ++size_;
    }

    void push_back(T&& v) {
        if (size_ >= capacity_) grow();
        new (data_ + size_) T(std::move(v));
        ++size_;
    }

    template <typename... Args>
    T& emplace_back(Args&&... args) {
        if (size_ >= capacity_) grow();
        T* p = new (data_ + size_) T(std::forward<Args>(args)...);
        ++size_;
        return *p;
    }

    void pop_back() {
        assert(size_ > 0);
        --size_;
        data_[size_].~T();
    }

    void clear() { destroy_all(); size_ = 0; }

    void reserve(i32 new_cap) {
        if (new_cap <= capacity_) return;
        realloc_to(new_cap);
    }

    T& operator[](i32 i) { return data_[i]; }
    const T& operator[](i32 i) const { return data_[i]; }

    T& front() { return data_[0]; }
    const T& front() const { return data_[0]; }
    T& back() { return data_[size_ - 1]; }
    const T& back() const { return data_[size_ - 1]; }

    T* data() { return data_; }
    const T* data() const { return data_; }
    i32 size() const { return size_; }
    bool empty() const { return size_ == 0; }
    i32 capacity() const { return capacity_; }

    iterator begin() { return data_; }
    iterator end() { return data_ + size_; }
    const_iterator begin() const { return data_; }
    const_iterator end() const { return data_ + size_; }

private:
    T* inline_ptr() { return reinterpret_cast<T*>(inline_storage_); }
    const T* inline_ptr() const { return reinterpret_cast<const T*>(inline_storage_); }
    bool is_inline() const { return data_ == inline_ptr(); }

    void destroy_all() {
        for (i32 i = 0; i < size_; ++i) data_[i].~T();
    }

    void free_heap() {
        if (!is_inline()) {
            ::operator delete(data_);
            data_ = inline_ptr();
            capacity_ = N;
        }
    }

    void grow() {
        i32 new_cap = capacity_ < 8 ? 8 : capacity_ + capacity_ / 2;
        realloc_to(new_cap);
    }

    void realloc_to(i32 new_cap) {
        T* new_data = static_cast<T*>(::operator new(sizeof(T) * static_cast<size_t>(new_cap)));
        for (i32 i = 0; i < size_; ++i) {
            new (new_data + i) T(std::move(data_[i]));
            data_[i].~T();
        }
        free_heap();
        data_ = new_data;
        capacity_ = new_cap;
    }

    alignas(T) u8 inline_storage_[sizeof(T) * N];
    T* data_;
    i32 size_;
    i32 capacity_;
};

} // namespace hola
