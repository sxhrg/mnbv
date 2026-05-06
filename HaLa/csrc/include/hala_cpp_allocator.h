#ifndef HALA_CPP_ALLOCATOR_H
#define HALA_CPP_ALLOCATOR_H

#include "hala_memory.h"

#ifdef __cplusplus

#include <cstddef>
#include <limits>
#include <new>
#include <type_traits>

template <class T>
class hala_cpp_allocator {
public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using pointer = T*;
    using const_pointer = const T*;
    using reference = T&;
    using const_reference = const T&;
    using is_always_equal = std::true_type;
    using propagate_on_container_move_assignment = std::true_type;
    using propagate_on_container_swap = std::true_type;

    template <class U>
    struct rebind {
        using other = hala_cpp_allocator<U>;
    };

    hala_cpp_allocator() noexcept = default;

    template <class U>
    hala_cpp_allocator(const hala_cpp_allocator<U>&) noexcept {}

    [[nodiscard]] pointer allocate(size_type n) {
        if (n == 0) {
            return nullptr;
        }
        if (n > max_size()) {
            throw std::bad_alloc();
        }

        void* ptr = hala_alloc(n * sizeof(T));
        if (!ptr) {
            throw std::bad_alloc();
        }
        return static_cast<pointer>(ptr);
    }

    void deallocate(pointer ptr, size_type) noexcept {
        hala_free(ptr);
    }

    constexpr size_type max_size() const noexcept {
        return std::numeric_limits<size_type>::max() / sizeof(T);
    }
};

template <class T, class U>
constexpr bool operator==(const hala_cpp_allocator<T>&,
                          const hala_cpp_allocator<U>&) noexcept {
    return true;
}

template <class T, class U>
constexpr bool operator!=(const hala_cpp_allocator<T>& lhs,
                          const hala_cpp_allocator<U>& rhs) noexcept {
    return !(lhs == rhs);
}

#endif

#endif /* HALA_CPP_ALLOCATOR_H */
