/**
 * hala_array.c - N-dimensional array implementation
 *
 * The core data structure replacing numpy.ndarray.
 */
#define HALA_BUILDING
#include "hala_array.h"
#include "hala_simd.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── Internal helpers ───────────────────────────────────────────── */

/** Compute C-contiguous strides from shape */
static void compute_strides(int32_t ndim, const int64_t* shape, size_t elem_size, int64_t* strides) {
    if (ndim == 0) return;
    strides[ndim - 1] = (int64_t)elem_size;
    for (int32_t i = ndim - 2; i >= 0; i--) {
        strides[i] = strides[i + 1] * shape[i + 1];
    }
}

/** Compute total element count from shape */
static int64_t compute_size(int32_t ndim, const int64_t* shape) {
    if (ndim == 0) return 1; /* scalar */
    int64_t size = 1;
    for (int32_t i = 0; i < ndim; i++) {
        size *= shape[i];
    }
    return size;
}

/** Allocate the array struct itself */
static hala_array_t* alloc_array_struct(void) {
    hala_array_t* arr = (hala_array_t*)hala_calloc(1, sizeof(hala_array_t));
    return arr;
}

/** Initialize common fields */
static void init_array(hala_array_t* arr, int32_t ndim, const int64_t* shape, hala_dtype_t dtype) {
    arr->ndim = ndim;
    arr->dtype = dtype;
    arr->size = compute_size(ndim, shape);
    arr->refcount = 1;
    arr->base = NULL;
    arr->flags = HALA_FLAG_OWNS_DATA | HALA_FLAG_CONTIGUOUS | HALA_FLAG_WRITEABLE;

    memcpy(arr->shape, shape, ndim * sizeof(int64_t));
    compute_strides(ndim, shape, hala_dtype_size(dtype), arr->strides);
}

/* ── Lifecycle ──────────────────────────────────────────────────── */

hala_array_t* hala_array_empty(int32_t ndim, const int64_t* shape, hala_dtype_t dtype) {
    if (ndim < 0 || ndim > HALA_MAX_NDIM || !shape) return NULL;
    for (int32_t i = 0; i < ndim; i++) {
        if (shape[i] < 0) return NULL;
    }

    hala_array_t* arr = alloc_array_struct();
    if (!arr) return NULL;

    init_array(arr, ndim, shape, dtype);

    size_t nbytes = (size_t)arr->size * hala_dtype_size(dtype);
    if (nbytes == 0) nbytes = hala_dtype_size(dtype); /* at least 1 element */
    arr->data = hala_alloc(nbytes);
    if (!arr->data) {
        hala_free(arr);
        return NULL;
    }
    return arr;
}

hala_array_t* hala_array_zeros(int32_t ndim, const int64_t* shape, hala_dtype_t dtype) {
    hala_array_t* arr = hala_array_empty(ndim, shape, dtype);
    if (arr) {
        memset(arr->data, 0, (size_t)arr->size * hala_dtype_size(dtype));
    }
    return arr;
}

hala_array_t* hala_array_ones(int32_t ndim, const int64_t* shape, hala_dtype_t dtype) {
    hala_array_t* arr = hala_array_empty(ndim, shape, dtype);
    if (!arr) return NULL;

    size_t esz = hala_dtype_size(dtype);
    uint8_t* p = (uint8_t*)arr->data;
    for (int64_t i = 0; i < arr->size; i++) {
        switch (dtype) {
            case HALA_F32:  *(float*)(p + i*esz)   = 1.0f; break;
            case HALA_F64:  *(double*)(p + i*esz)   = 1.0;  break;
            case HALA_I32:  *(int32_t*)(p + i*esz)  = 1;    break;
            case HALA_I64:  *(int64_t*)(p + i*esz)  = 1;    break;
            case HALA_U8:   *(uint8_t*)(p + i*esz)  = 1;    break;
            case HALA_BOOL: *(uint8_t*)(p + i*esz)  = 1;    break;
            case HALA_C64:  ((hala_complex64_t*)(p + i*esz))->real = 1.0f;
                            ((hala_complex64_t*)(p + i*esz))->imag = 0.0f; break;
            case HALA_C128: ((hala_complex128_t*)(p + i*esz))->real = 1.0;
                            ((hala_complex128_t*)(p + i*esz))->imag = 0.0; break;
            default: break;
        }
    }
    return arr;
}

hala_array_t* hala_array_full(int32_t ndim, const int64_t* shape, hala_dtype_t dtype, const void* value) {
    hala_array_t* arr = hala_array_empty(ndim, shape, dtype);
    if (!arr || !value) return arr;

    size_t esz = hala_dtype_size(dtype);
    uint8_t* p = (uint8_t*)arr->data;
    for (int64_t i = 0; i < arr->size; i++) {
        memcpy(p + i * esz, value, esz);
    }
    return arr;
}

hala_array_t* hala_array_from_data(const void* data, int32_t ndim, const int64_t* shape, hala_dtype_t dtype) {
    if (!data) return NULL;
    hala_array_t* arr = hala_array_empty(ndim, shape, dtype);
    if (arr) {
        memcpy(arr->data, data, (size_t)arr->size * hala_dtype_size(dtype));
    }
    return arr;
}

hala_array_t* hala_array_arange(double start, double stop, double step, hala_dtype_t dtype) {
    if (step == 0.0) return NULL;
    int64_t n = (int64_t)ceil((stop - start) / step);
    if (n <= 0) n = 0;

    int64_t shape[1] = { n };
    hala_array_t* arr = hala_array_empty(1, shape, dtype);
    if (!arr) return NULL;

    size_t esz = hala_dtype_size(dtype);
    uint8_t* p = (uint8_t*)arr->data;
    for (int64_t i = 0; i < n; i++) {
        double val = start + i * step;
        switch (dtype) {
            case HALA_F32:  *(float*)(p + i*esz)   = (float)val; break;
            case HALA_F64:  *(double*)(p + i*esz)   = val; break;
            case HALA_I32:  *(int32_t*)(p + i*esz)  = (int32_t)val; break;
            case HALA_I64:  *(int64_t*)(p + i*esz)  = (int64_t)val; break;
            default: break;
        }
    }
    return arr;
}

hala_array_t* hala_array_linspace(double start, double stop, int64_t num, hala_dtype_t dtype) {
    if (num < 0) return NULL;
    if (num == 0) {
        int64_t shape[1] = { 0 };
        return hala_array_empty(1, shape, dtype);
    }

    int64_t shape[1] = { num };
    hala_array_t* arr = hala_array_empty(1, shape, dtype);
    if (!arr) return NULL;

    double step = (num > 1) ? (stop - start) / (double)(num - 1) : 0.0;
    size_t esz = hala_dtype_size(dtype);
    uint8_t* p = (uint8_t*)arr->data;
    for (int64_t i = 0; i < num; i++) {
        double val = start + i * step;
        if (i == num - 1) val = stop; /* exact endpoint */
        switch (dtype) {
            case HALA_F32: *(float*)(p + i*esz)  = (float)val; break;
            case HALA_F64: *(double*)(p + i*esz)  = val; break;
            default: break;
        }
    }
    return arr;
}

hala_array_t* hala_array_eye(int64_t n, hala_dtype_t dtype) {
    int64_t shape[2] = { n, n };
    hala_array_t* arr = hala_array_zeros(2, shape, dtype);
    if (!arr) return NULL;

    size_t esz = hala_dtype_size(dtype);
    uint8_t* p = (uint8_t*)arr->data;
    for (int64_t i = 0; i < n; i++) {
        int64_t offset = i * n + i;
        switch (dtype) {
            case HALA_F32:  *(float*)(p + offset*esz)  = 1.0f; break;
            case HALA_F64:  *(double*)(p + offset*esz)  = 1.0;  break;
            case HALA_I32:  *(int32_t*)(p + offset*esz) = 1;    break;
            case HALA_I64:  *(int64_t*)(p + offset*esz) = 1;    break;
            default: break;
        }
    }
    return arr;
}

hala_array_t* hala_array_copy(const hala_array_t* arr) {
    if (!arr) return NULL;

    hala_array_t* out = hala_array_empty(arr->ndim, arr->shape, arr->dtype);
    if (!out) return NULL;

    if (hala_array_is_contiguous(arr)) {
        memcpy(out->data, arr->data, (size_t)arr->size * hala_dtype_size(arr->dtype));
    } else {
        /* Copy element by element for non-contiguous arrays */
        size_t esz = hala_dtype_size(arr->dtype);
        int64_t indices[HALA_MAX_NDIM] = {0};
        for (int64_t i = 0; i < arr->size; i++) {
            void* src = hala_array_ptr_at(arr, indices);
            memcpy((uint8_t*)out->data + i * esz, src, esz);

            /* Increment indices (row-major order) */
            for (int32_t d = arr->ndim - 1; d >= 0; d--) {
                indices[d]++;
                if (indices[d] < arr->shape[d]) break;
                indices[d] = 0;
            }
        }
    }
    return out;
}

hala_array_t* hala_array_astype(const hala_array_t* arr, hala_dtype_t dtype) {
    if (!arr) return NULL;
    if (arr->dtype == dtype) return hala_array_copy(arr);

    hala_array_t* out = hala_array_empty(arr->ndim, arr->shape, dtype);
    if (!out) return NULL;

    /* Need contiguous source for cast_buffer */
    if (hala_array_is_contiguous(arr)) {
        hala_cast_buffer(arr->data, arr->dtype, out->data, dtype, arr->size);
    } else {
        hala_array_t* tmp = hala_array_copy(arr);
        if (tmp) {
            hala_cast_buffer(tmp->data, tmp->dtype, out->data, dtype, arr->size);
            hala_array_decref(tmp);
        }
    }
    return out;
}

/* ── Reference counting ─────────────────────────────────────────── */

void hala_array_incref(hala_array_t* arr) {
    if (arr) HALA_ATOMIC_INC(&arr->refcount);
}

void hala_array_decref(hala_array_t* arr) {
    if (!arr) return;
    int32_t rc = HALA_ATOMIC_DEC(&arr->refcount);
    if (rc <= 0) {
        if (arr->base) {
            /* This is a view; decref the base */
            hala_array_decref(arr->base);
        } else if (arr->flags & HALA_FLAG_OWNS_DATA) {
            hala_free(arr->data);
        }
        hala_free(arr);
    }
}

hala_handle_t hala_array_borrow(hala_array_t* arr) {
    if (!arr) return HALA_HANDLE_NULL;
    return hala_handle_borrow(HALA_HANDLE_ARRAY, arr);
}

hala_handle_t hala_array_share(hala_array_t* arr) {
    if (!arr) return HALA_HANDLE_NULL;
    return hala_handle_share(HALA_HANDLE_ARRAY, arr, &arr->refcount);
}

hala_handle_t hala_array_borrow_handle(const hala_handle_t* handle) {
    hala_array_t* arr = (hala_array_t*)hala_handle_deref(handle, HALA_HANDLE_ARRAY);
    if (!arr) return HALA_HANDLE_NULL;
    return hala_array_borrow(arr);
}

hala_handle_t hala_array_share_handle(const hala_handle_t* handle) {
    hala_array_t* arr = (hala_array_t*)hala_handle_deref(handle, HALA_HANDLE_ARRAY);
    if (!arr) return HALA_HANDLE_NULL;
    return hala_array_share(arr);
}

/* ── Views and reshaping ────────────────────────────────────────── */

hala_array_t* hala_array_view(hala_array_t* arr) {
    if (!arr) return NULL;

    hala_array_t* v = alloc_array_struct();
    if (!v) return NULL;

    memcpy(v, arr, sizeof(hala_array_t));
    v->refcount = 1;
    v->flags &= ~HALA_FLAG_OWNS_DATA;

    /* Track the base array for refcounting */
    if (arr->base) {
        v->base = arr->base;
    } else {
        v->base = arr;
    }
    hala_array_incref(v->base);

    return v;
}

hala_array_t* hala_array_reshape(hala_array_t* arr, int32_t ndim, const int64_t* new_shape) {
    if (!arr || !new_shape || ndim < 0 || ndim > HALA_MAX_NDIM) return NULL;

    /* Handle -1 in shape (infer one dimension) */
    int32_t neg_idx = -1;
    int64_t known_size = 1;
    int64_t final_shape[HALA_MAX_NDIM];
    int64_t new_size;
    for (int32_t i = 0; i < ndim; i++) {
        final_shape[i] = new_shape[i];
        if (new_shape[i] == -1) {
            if (neg_idx >= 0) return NULL; /* only one -1 allowed */
            neg_idx = i;
        } else if (new_shape[i] < 0) {
            return NULL;
        } else {
            known_size *= new_shape[i];
        }
    }
    if (neg_idx >= 0) {
        if (known_size == 0) return NULL;
        if (arr->size % known_size != 0) return NULL;
        final_shape[neg_idx] = arr->size / known_size;
    }

    new_size = compute_size(ndim, final_shape);
    if (new_size != arr->size) return NULL;

    if (hala_array_is_contiguous(arr)) {
        /* Return a view with new shape */
        hala_array_t* v = hala_array_view(arr);
        if (!v) return NULL;
        v->ndim = ndim;
        memcpy(v->shape, final_shape, ndim * sizeof(int64_t));
        compute_strides(ndim, final_shape, hala_dtype_size(arr->dtype), v->strides);
        return v;
    } else {
        /* Must copy */
        hala_array_t* c = hala_array_copy(arr);
        if (!c) return NULL;
        c->ndim = ndim;
        memcpy(c->shape, final_shape, ndim * sizeof(int64_t));
        compute_strides(ndim, final_shape, hala_dtype_size(arr->dtype), c->strides);
        return c;
    }
}

hala_array_t* hala_array_transpose(hala_array_t* arr, const int32_t* axes) {
    if (!arr) return NULL;

    hala_array_t* v = hala_array_view(arr);
    if (!v) return NULL;

    if (axes) {
        /* Custom axis permutation */
        int64_t tmp_shape[HALA_MAX_NDIM];
        int64_t tmp_strides[HALA_MAX_NDIM];
        for (int32_t i = 0; i < arr->ndim; i++) {
            tmp_shape[i] = arr->shape[axes[i]];
            tmp_strides[i] = arr->strides[axes[i]];
        }
        memcpy(v->shape, tmp_shape, arr->ndim * sizeof(int64_t));
        memcpy(v->strides, tmp_strides, arr->ndim * sizeof(int64_t));
    } else {
        /* Default: reverse all axes */
        for (int32_t i = 0; i < arr->ndim / 2; i++) {
            int32_t j = arr->ndim - 1 - i;
            int64_t ts = v->shape[i]; v->shape[i] = v->shape[j]; v->shape[j] = ts;
            int64_t tt = v->strides[i]; v->strides[i] = v->strides[j]; v->strides[j] = tt;
        }
    }

    v->flags &= ~HALA_FLAG_CONTIGUOUS;
    return v;
}

hala_array_t* hala_array_slice(hala_array_t* arr, int32_t axis, int64_t start, int64_t stop, int64_t step) {
    if (!arr || axis < 0 || axis >= arr->ndim) return NULL;
    if (step == 0) return NULL;

    /* Normalize negative indices */
    int64_t dim = arr->shape[axis];
    if (start < 0) start += dim;
    if (stop < 0) stop += dim;
    if (start < 0) start = 0;
    if (stop > dim) stop = dim;

    int64_t new_len = 0;
    if (step > 0) {
        new_len = (stop - start + step - 1) / step;
    } else {
        new_len = (start - stop - step - 1) / (-step);
    }
    if (new_len < 0) new_len = 0;

    hala_array_t* v = hala_array_view(arr);
    if (!v) return NULL;

    /* Adjust data pointer to start */
    v->data = (uint8_t*)arr->data + start * arr->strides[axis];
    v->shape[axis] = new_len;
    v->strides[axis] = arr->strides[axis] * step;
    v->size = compute_size(v->ndim, v->shape);

    if (step != 1) v->flags &= ~HALA_FLAG_CONTIGUOUS;
    return v;
}

hala_array_t* hala_array_flatten(const hala_array_t* arr) {
    if (!arr) return NULL;
    int64_t shape[1] = { arr->size };
    hala_array_t* out = hala_array_empty(1, shape, arr->dtype);
    if (!out) return NULL;

    if (hala_array_is_contiguous(arr)) {
        memcpy(out->data, arr->data, (size_t)arr->size * hala_dtype_size(arr->dtype));
    } else {
        size_t esz = hala_dtype_size(arr->dtype);
        int64_t indices[HALA_MAX_NDIM] = {0};
        for (int64_t i = 0; i < arr->size; i++) {
            void* src = hala_array_ptr_at(arr, indices);
            memcpy((uint8_t*)out->data + i * esz, src, esz);
            for (int32_t d = arr->ndim - 1; d >= 0; d--) {
                indices[d]++;
                if (indices[d] < arr->shape[d]) break;
                indices[d] = 0;
            }
        }
    }
    return out;
}

hala_array_t* hala_array_squeeze(hala_array_t* arr) {
    if (!arr) return NULL;

    int64_t new_shape[HALA_MAX_NDIM];
    int32_t new_ndim = 0;
    for (int32_t i = 0; i < arr->ndim; i++) {
        if (arr->shape[i] != 1) {
            new_shape[new_ndim++] = arr->shape[i];
        }
    }
    if (new_ndim == 0) {
        new_shape[0] = 1;
        new_ndim = 1;
    }
    return hala_array_reshape(arr, new_ndim, new_shape);
}

/* ── Data access ────────────────────────────────────────────────── */

void* hala_array_ptr_at(const hala_array_t* arr, const int64_t* indices) {
    if (!arr || !indices) return NULL;
    uint8_t* ptr = (uint8_t*)arr->data;
    for (int32_t i = 0; i < arr->ndim; i++) {
        ptr += indices[i] * arr->strides[i];
    }
    return ptr;
}

hala_status_t hala_array_get_scalar(const hala_array_t* arr, const int64_t* indices, void* out) {
    void* ptr = hala_array_ptr_at(arr, indices);
    if (!ptr || !out) return HALA_ERR_NULL_PTR;
    memcpy(out, ptr, hala_dtype_size(arr->dtype));
    return HALA_OK;
}

hala_status_t hala_array_set_scalar(hala_array_t* arr, const int64_t* indices, const void* value) {
    if (!(arr->flags & HALA_FLAG_WRITEABLE)) return HALA_ERR_INVALID_ARG;
    void* ptr = hala_array_ptr_at(arr, indices);
    if (!ptr || !value) return HALA_ERR_NULL_PTR;
    memcpy(ptr, value, hala_dtype_size(arr->dtype));
    return HALA_OK;
}

double hala_array_get_f64(const hala_array_t* arr, int64_t flat_idx) {
    if (!arr || flat_idx < 0 || flat_idx >= arr->size) return 0.0;

    if (hala_array_is_contiguous(arr)) {
        size_t esz = hala_dtype_size(arr->dtype);
        uint8_t* p = (uint8_t*)arr->data + flat_idx * esz;
        switch (arr->dtype) {
            case HALA_F32:  return (double)*(float*)p;
            case HALA_F64:  return *(double*)p;
            case HALA_I32:  return (double)*(int32_t*)p;
            case HALA_I64:  return (double)*(int64_t*)p;
            case HALA_U8:   return (double)*(uint8_t*)p;
            case HALA_BOOL: return (double)*(uint8_t*)p;
            default: return 0.0;
        }
    } else {
        /* Convert flat index to multi-index */
        int64_t indices[HALA_MAX_NDIM];
        int64_t rem = flat_idx;
        for (int32_t d = arr->ndim - 1; d >= 0; d--) {
            indices[d] = rem % arr->shape[d];
            rem /= arr->shape[d];
        }
        uint8_t* p = (uint8_t*)hala_array_ptr_at(arr, indices);
        switch (arr->dtype) {
            case HALA_F32:  return (double)*(float*)p;
            case HALA_F64:  return *(double*)p;
            case HALA_I32:  return (double)*(int32_t*)p;
            case HALA_I64:  return (double)*(int64_t*)p;
            case HALA_U8:   return (double)*(uint8_t*)p;
            case HALA_BOOL: return (double)*(uint8_t*)p;
            default: return 0.0;
        }
    }
}

void hala_array_set_f64(hala_array_t* arr, int64_t flat_idx, double value) {
    if (!arr || flat_idx < 0 || flat_idx >= arr->size) return;

    size_t esz = hala_dtype_size(arr->dtype);
    uint8_t* p;

    if (hala_array_is_contiguous(arr)) {
        p = (uint8_t*)arr->data + flat_idx * esz;
    } else {
        int64_t indices[HALA_MAX_NDIM];
        int64_t rem = flat_idx;
        for (int32_t d = arr->ndim - 1; d >= 0; d--) {
            indices[d] = rem % arr->shape[d];
            rem /= arr->shape[d];
        }
        p = (uint8_t*)hala_array_ptr_at(arr, indices);
    }

    switch (arr->dtype) {
        case HALA_F32:  *(float*)p   = (float)value; break;
        case HALA_F64:  *(double*)p   = value; break;
        case HALA_I32:  *(int32_t*)p  = (int32_t)value; break;
        case HALA_I64:  *(int64_t*)p  = (int64_t)value; break;
        case HALA_U8:   *(uint8_t*)p  = (uint8_t)value; break;
        case HALA_BOOL: *(uint8_t*)p  = (value != 0.0) ? 1 : 0; break;
        default: break;
    }
}

/* ── Properties ─────────────────────────────────────────────────── */

bool hala_array_is_contiguous(const hala_array_t* arr) {
    if (!arr) return false;
    if (arr->flags & HALA_FLAG_CONTIGUOUS) return true;

    /* Check manually */
    size_t esz = hala_dtype_size(arr->dtype);
    int64_t expected = (int64_t)esz;
    for (int32_t i = arr->ndim - 1; i >= 0; i--) {
        if (arr->shape[i] == 1) continue;
        if (arr->strides[i] != expected) return false;
        expected *= arr->shape[i];
    }
    return true;
}

bool hala_array_is_f_contiguous(const hala_array_t* arr) {
    if (!arr) return false;
    size_t esz = hala_dtype_size(arr->dtype);
    int64_t expected = (int64_t)esz;
    for (int32_t i = 0; i < arr->ndim; i++) {
        if (arr->shape[i] == 1) continue;
        if (arr->strides[i] != expected) return false;
        expected *= arr->shape[i];
    }
    return true;
}

int64_t hala_array_nbytes(const hala_array_t* arr) {
    if (!arr) return 0;
    return arr->size * (int64_t)hala_dtype_size(arr->dtype);
}

static hala_status_t hala_array_write_row_major_payload(
    hala_array_t*  arr,
    const uint8_t* src_bytes,
    size_t         nbytes)
{
    size_t esz;
    int64_t indices[HALA_MAX_NDIM] = {0};
    if (!arr || !src_bytes) return HALA_ERR_NULL_PTR;

    esz = hala_dtype_size(arr->dtype);
    if (nbytes != (size_t)hala_array_nbytes(arr)) return HALA_ERR_SHAPE;

    if (hala_array_is_contiguous(arr)) {
        memcpy(arr->data, src_bytes, nbytes);
        return HALA_OK;
    }

    for (int64_t i = 0; i < arr->size; ++i) {
        void* dst = hala_array_ptr_at(arr, indices);
        memcpy(dst, src_bytes + i * esz, esz);
        for (int32_t d = arr->ndim - 1; d >= 0; --d) {
            indices[d]++;
            if (indices[d] < arr->shape[d]) break;
            indices[d] = 0;
        }
    }
    return HALA_OK;
}

hala_handle_t hala_array_to_device_buffer_with_policy(
    const hala_array_t*         arr,
    hala_device_kind_t          device_kind,
    int32_t                     device_id,
    hala_device_buffer_policy_t policy)
{
    hala_handle_t handle = HALA_HANDLE_NULL;
    hala_status_t status = HALA_OK;
    hala_array_t* tmp = NULL;
    int64_t nbytes_i64;
    if (!arr) return HALA_HANDLE_NULL;

    nbytes_i64 = hala_array_nbytes(arr);
    if (nbytes_i64 < 0) return HALA_HANDLE_NULL;

    handle = hala_device_buffer_new_with_policy(
        (size_t)nbytes_i64,
        device_kind,
        device_id,
        policy);
    if (hala_handle_is_null(&handle)) return HALA_HANDLE_NULL;

    if (hala_array_is_contiguous(arr)) {
        status = hala_device_buffer_upload_handle(&handle, arr->data, (size_t)nbytes_i64);
    } else {
        tmp = hala_array_copy(arr);
        if (!tmp) {
            hala_handle_release(&handle);
            return HALA_HANDLE_NULL;
        }
        status = hala_device_buffer_upload_handle(&handle, tmp->data, (size_t)nbytes_i64);
        hala_array_decref(tmp);
    }

    if (status != HALA_OK) {
        hala_handle_release(&handle);
        return HALA_HANDLE_NULL;
    }
    return handle;
}

hala_handle_t hala_array_to_device_buffer(
    const hala_array_t* arr,
    hala_device_kind_t  device_kind,
    int32_t             device_id)
{
    return hala_array_to_device_buffer_with_policy(
        arr,
        device_kind,
        device_id,
        HALA_DEVICE_BUFFER_POLICY_AUTO);
}

hala_status_t hala_array_upload_to_device_buffer(
    const hala_array_t*  arr,
    const hala_handle_t* dst_handle)
{
    hala_array_t* tmp = NULL;
    int64_t nbytes_i64;
    if (!arr || !dst_handle) return HALA_ERR_NULL_PTR;

    nbytes_i64 = hala_array_nbytes(arr);
    if (nbytes_i64 < 0) return HALA_ERR_SHAPE;

    if (hala_array_is_contiguous(arr)) {
        return hala_device_buffer_upload_handle(dst_handle, arr->data, (size_t)nbytes_i64);
    }

    tmp = hala_array_copy(arr);
    if (!tmp) return HALA_ERR_ALLOC;
    hala_status_t status = hala_device_buffer_upload_handle(dst_handle, tmp->data, (size_t)nbytes_i64);
    hala_array_decref(tmp);
    return status;
}

hala_status_t hala_array_download_from_device_buffer(
    hala_array_t*        arr,
    const hala_handle_t* src_handle)
{
    hala_array_t* tmp = NULL;
    int64_t nbytes_i64;
    hala_status_t status;
    if (!arr || !src_handle) return HALA_ERR_NULL_PTR;

    nbytes_i64 = hala_array_nbytes(arr);
    if (nbytes_i64 < 0) return HALA_ERR_SHAPE;

    if (hala_array_is_contiguous(arr)) {
        return hala_device_buffer_download_handle(src_handle, arr->data, (size_t)nbytes_i64);
    }

    tmp = hala_array_empty(arr->ndim, arr->shape, arr->dtype);
    if (!tmp) return HALA_ERR_ALLOC;
    status = hala_device_buffer_download_handle(src_handle, tmp->data, (size_t)nbytes_i64);
    if (status == HALA_OK) {
        status = hala_array_write_row_major_payload(arr, (const uint8_t*)tmp->data, (size_t)nbytes_i64);
    }
    hala_array_decref(tmp);
    return status;
}

hala_array_t* hala_array_from_device_buffer(
    const hala_handle_t* src_handle,
    int32_t              ndim,
    const int64_t*       shape,
    hala_dtype_t         dtype)
{
    hala_array_t* arr = NULL;
    hala_status_t status;
    if (!src_handle || !shape) return NULL;

    arr = hala_array_empty(ndim, shape, dtype);
    if (!arr) return NULL;

    status = hala_array_download_from_device_buffer(arr, src_handle);
    if (status != HALA_OK) {
        hala_array_decref(arr);
        return NULL;
    }
    return arr;
}

hala_array_t* hala_array_contiguous(hala_array_t* arr) {
    if (!arr) return NULL;
    if (hala_array_is_contiguous(arr)) {
        hala_array_incref(arr);
        return arr;
    }
    return hala_array_copy(arr);
}

/* ── Print ──────────────────────────────────────────────────────── */

void hala_array_print(const hala_array_t* arr) {
    if (!arr) { printf("NULL\n"); return; }

    printf("hala_array(shape=[");
    for (int32_t i = 0; i < arr->ndim; i++) {
        printf("%lld%s", (long long)arr->shape[i], i < arr->ndim-1 ? ", " : "");
    }
    printf("], dtype=%s, ", hala_dtype_name(arr->dtype));

    /* Print first few elements */
    printf("data=[");
    int64_t max_print = arr->size < 10 ? arr->size : 10;
    for (int64_t i = 0; i < max_print; i++) {
        double v = hala_array_get_f64(arr, i);
        if (hala_dtype_is_integer(arr->dtype)) {
            printf("%lld", (long long)(int64_t)v);
        } else {
            printf("%.6g", v);
        }
        if (i < max_print - 1) printf(", ");
    }
    if (arr->size > 10) printf(", ...");
    printf("])\n");
}
