#ifndef HALA_NUMERIC_DENSE_VECTOR_INTERNAL_H
#define HALA_NUMERIC_DENSE_VECTOR_INTERNAL_H

#include "reduction.h"

#include <cstdint>

namespace hala::numeric::detail {

inline hala_status_t validate_const_view(const hala_dense_vector_view_t* view) {
    if (view == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    if (view->length < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (view->dtype != HALA_F64) {
        return HALA_ERR_DTYPE;
    }
    if (view->length > 0 && view->data == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    return HALA_OK;
}

inline hala_status_t validate_mut_view(const hala_dense_vector_view_mut_t* view) {
    if (view == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    if (view->length < 0) {
        return HALA_ERR_INVALID_ARG;
    }
    if (view->dtype != HALA_F64) {
        return HALA_ERR_DTYPE;
    }
    if (view->length > 0 && view->data == nullptr) {
        return HALA_ERR_NULL_PTR;
    }
    return HALA_OK;
}

inline bool has_partial_overlap(const double* x, const double* y, int64_t length) {
    if (x == nullptr || y == nullptr || length <= 0 || x == y) {
        return false;
    }

    const uintptr_t x_begin = reinterpret_cast<uintptr_t>(x);
    const uintptr_t y_begin = reinterpret_cast<uintptr_t>(y);
    const uintptr_t byte_count = sizeof(double) * static_cast<uintptr_t>(length);
    const uintptr_t x_end = x_begin + byte_count;
    const uintptr_t y_end = y_begin + byte_count;
    return x_begin < y_end && y_begin < x_end;
}

}  // namespace hala::numeric::detail

#endif /* HALA_NUMERIC_DENSE_VECTOR_INTERNAL_H */
