#ifndef HALA_BUILDING
#define HALA_BUILDING 1
#endif

#include "blas1.h"

#include "dense_vector_internal.h"
#include "simd/dispatch.h"

#include <cstring>

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_copy(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_mut_t* y
) {
    const hala_status_t x_status = hala::numeric::detail::validate_const_view(x);
    if (x_status != HALA_OK) {
        return x_status;
    }
    const hala_status_t y_status = hala::numeric::detail::validate_mut_view(y);
    if (y_status != HALA_OK) {
        return y_status;
    }
    if (x->length != y->length) {
        return HALA_ERR_INVALID_ARG;
    }
    if (x->length == 0) {
        return HALA_OK;
    }
    if (hala::numeric::detail::has_partial_overlap(x->data, y->data, x->length)) {
        return HALA_ERR_INVALID_ARG;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->copy_f64 != nullptr) {
        dispatch->copy_f64(x->data, y->data, x->length);
        return HALA_OK;
    }

    std::memmove(y->data, x->data, sizeof(double) * static_cast<size_t>(x->length));
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_fill(
    double value,
    const hala_dense_vector_view_mut_t* x
) {
    const hala_status_t status = hala::numeric::detail::validate_mut_view(x);
    if (status != HALA_OK) {
        return status;
    }
    if (x->length == 0) {
        return HALA_OK;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->fill_f64 != nullptr) {
        dispatch->fill_f64(value, x->data, x->length);
        return HALA_OK;
    }

    for (int64_t i = 0; i < x->length; ++i) {
        x->data[i] = value;
    }
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_scal(
    double alpha,
    const hala_dense_vector_view_mut_t* x
) {
    const hala_status_t status = hala::numeric::detail::validate_mut_view(x);
    if (status != HALA_OK) {
        return status;
    }
    if (x->length == 0) {
        return HALA_OK;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->scal_f64 != nullptr) {
        dispatch->scal_f64(alpha, x->data, x->length);
        return HALA_OK;
    }

    for (int64_t i = 0; i < x->length; ++i) {
        x->data[i] *= alpha;
    }
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_axpy(
    double alpha,
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_mut_t* y
) {
    const hala_status_t x_status = hala::numeric::detail::validate_const_view(x);
    if (x_status != HALA_OK) {
        return x_status;
    }
    const hala_status_t y_status = hala::numeric::detail::validate_mut_view(y);
    if (y_status != HALA_OK) {
        return y_status;
    }
    if (x->length != y->length) {
        return HALA_ERR_INVALID_ARG;
    }
    if (x->length == 0) {
        return HALA_OK;
    }
    if (hala::numeric::detail::has_partial_overlap(x->data, y->data, x->length)) {
        return HALA_ERR_INVALID_ARG;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->axpy_f64 != nullptr) {
        dispatch->axpy_f64(alpha, x->data, y->data, x->length);
        return HALA_OK;
    }

    for (int64_t i = 0; i < x->length; ++i) {
        y->data[i] += alpha * x->data[i];
    }
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_vadd(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    const hala_dense_vector_view_mut_t* out
) {
    const hala_status_t x_status = hala::numeric::detail::validate_const_view(x);
    if (x_status != HALA_OK) {
        return x_status;
    }
    const hala_status_t y_status = hala::numeric::detail::validate_const_view(y);
    if (y_status != HALA_OK) {
        return y_status;
    }
    const hala_status_t out_status = hala::numeric::detail::validate_mut_view(out);
    if (out_status != HALA_OK) {
        return out_status;
    }
    if (x->length != y->length || x->length != out->length) {
        return HALA_ERR_INVALID_ARG;
    }
    if (x->length == 0) {
        return HALA_OK;
    }
    if (hala::numeric::detail::has_partial_overlap(x->data, out->data, x->length) ||
        hala::numeric::detail::has_partial_overlap(y->data, out->data, x->length)) {
        return HALA_ERR_INVALID_ARG;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->vadd_f64 != nullptr) {
        dispatch->vadd_f64(x->data, y->data, out->data, x->length);
        return HALA_OK;
    }

    for (int64_t i = 0; i < x->length; ++i) {
        out->data[i] = x->data[i] + y->data[i];
    }
    return HALA_OK;
}

extern "C" HALA_EXPORT hala_status_t hala_dense_vector_vmul(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    const hala_dense_vector_view_mut_t* out
) {
    const hala_status_t x_status = hala::numeric::detail::validate_const_view(x);
    if (x_status != HALA_OK) {
        return x_status;
    }
    const hala_status_t y_status = hala::numeric::detail::validate_const_view(y);
    if (y_status != HALA_OK) {
        return y_status;
    }
    const hala_status_t out_status = hala::numeric::detail::validate_mut_view(out);
    if (out_status != HALA_OK) {
        return out_status;
    }
    if (x->length != y->length || x->length != out->length) {
        return HALA_ERR_INVALID_ARG;
    }
    if (x->length == 0) {
        return HALA_OK;
    }
    if (hala::numeric::detail::has_partial_overlap(x->data, out->data, x->length) ||
        hala::numeric::detail::has_partial_overlap(y->data, out->data, x->length)) {
        return HALA_ERR_INVALID_ARG;
    }

    const hala_numeric_simd_dispatch_t* dispatch = hala_numeric_get_simd_dispatch();
    if (dispatch != nullptr && dispatch->vmul_f64 != nullptr) {
        dispatch->vmul_f64(x->data, y->data, out->data, x->length);
        return HALA_OK;
    }

    for (int64_t i = 0; i < x->length; ++i) {
        out->data[i] = x->data[i] * y->data[i];
    }
    return HALA_OK;
}
