/**
 * hala_array.h - N-dimensional array type for HaLa
 *
 * The core data structure replacing numpy.ndarray.
 */
#ifndef HALA_ARRAY_H
#define HALA_ARRAY_H

#include "hala_platform.h"
#include "hala_dtype.h"
#include "hala_abi.h"
#include "hala_container.h"
#include "hala_memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Array flags ────────────────────────────────────────────────── */
#define HALA_FLAG_OWNS_DATA   (1u << 0)
#define HALA_FLAG_CONTIGUOUS  (1u << 1)  /* C-contiguous (row-major) */
#define HALA_FLAG_F_CONTIG    (1u << 2)  /* Fortran-contiguous (col-major) */
#define HALA_FLAG_WRITEABLE   (1u << 3)
#define HALA_FLAG_COW         (1u << 4)  /* Copy-on-write */

#define HALA_MAX_NDIM 32

/* Legacy constant spelling kept for older native modules. */
#ifndef HALA_MAX_DIMS
#define HALA_MAX_DIMS HALA_MAX_NDIM
#endif

/* ── The array structure ────────────────────────────────────────── */
typedef struct hala_array {
    void*           data;
    int64_t         shape[HALA_MAX_NDIM];
    int64_t         strides[HALA_MAX_NDIM];   /* In bytes */
    int32_t         ndim;
    int64_t         size;                      /* Total element count */
    hala_dtype_t    dtype;
    int32_t         refcount;                  /* Atomic ref count */
    uint32_t        flags;
    struct hala_array* base;                   /* Non-NULL if this is a view */
} hala_array_t;

/* ── Lifecycle ──────────────────────────────────────────────────── */

/** Create a new array with uninitialized data */
HALA_EXPORT hala_array_t* hala_array_empty(int32_t ndim, const int64_t* shape, hala_dtype_t dtype);

/** Create a new array filled with zeros */
HALA_EXPORT hala_array_t* hala_array_zeros(int32_t ndim, const int64_t* shape, hala_dtype_t dtype);

/** Create a new array filled with ones */
HALA_EXPORT hala_array_t* hala_array_ones(int32_t ndim, const int64_t* shape, hala_dtype_t dtype);

/** Create a new array filled with a scalar value */
HALA_EXPORT hala_array_t* hala_array_full(int32_t ndim, const int64_t* shape, hala_dtype_t dtype, const void* value);

/** Create array from existing data (copies data) */
HALA_EXPORT hala_array_t* hala_array_from_data(const void* data, int32_t ndim, const int64_t* shape, hala_dtype_t dtype);

/** Create 1D array: arange(start, stop, step) */
HALA_EXPORT hala_array_t* hala_array_arange(double start, double stop, double step, hala_dtype_t dtype);

/** Create 1D array: linspace(start, stop, num) */
HALA_EXPORT hala_array_t* hala_array_linspace(double start, double stop, int64_t num, hala_dtype_t dtype);

/** Create identity matrix */
HALA_EXPORT hala_array_t* hala_array_eye(int64_t n, hala_dtype_t dtype);

/** Deep copy */
HALA_EXPORT hala_array_t* hala_array_copy(const hala_array_t* arr);

/** Cast to a different dtype */
HALA_EXPORT hala_array_t* hala_array_astype(const hala_array_t* arr, hala_dtype_t dtype);

/* ── Reference counting ─────────────────────────────────────────── */
HALA_EXPORT void hala_array_incref(hala_array_t* arr);
HALA_EXPORT void hala_array_decref(hala_array_t* arr);
HALA_EXPORT hala_handle_t hala_array_borrow(hala_array_t* arr);
HALA_EXPORT hala_handle_t hala_array_share(hala_array_t* arr);
HALA_EXPORT hala_handle_t hala_array_borrow_handle(const hala_handle_t* handle);
HALA_EXPORT hala_handle_t hala_array_share_handle(const hala_handle_t* handle);

/* ── Views and reshaping ────────────────────────────────────────── */

/** Create a view (shared data, no copy) */
HALA_EXPORT hala_array_t* hala_array_view(hala_array_t* arr);

/** Reshape (returns view if possible, copy otherwise) */
HALA_EXPORT hala_array_t* hala_array_reshape(hala_array_t* arr, int32_t ndim, const int64_t* new_shape);

/** Transpose (returns view with swapped strides) */
HALA_EXPORT hala_array_t* hala_array_transpose(hala_array_t* arr, const int32_t* axes);

/** Slice along one axis: arr[start:stop:step] on given axis */
HALA_EXPORT hala_array_t* hala_array_slice(hala_array_t* arr, int32_t axis, int64_t start, int64_t stop, int64_t step);

/** Flatten to 1D (always copies) */
HALA_EXPORT hala_array_t* hala_array_flatten(const hala_array_t* arr);

/** Squeeze: remove axes of length 1 */
HALA_EXPORT hala_array_t* hala_array_squeeze(hala_array_t* arr);

/* ── Data access ────────────────────────────────────────────────── */

/** Get pointer to element at given indices */
HALA_EXPORT void* hala_array_ptr_at(const hala_array_t* arr, const int64_t* indices);

/** Get/set scalar value (type-generic via void*) */
HALA_EXPORT hala_status_t hala_array_get_scalar(const hala_array_t* arr, const int64_t* indices, void* out);
HALA_EXPORT hala_status_t hala_array_set_scalar(hala_array_t* arr, const int64_t* indices, const void* value);

/** Get double value at flat index (convenience, auto-casts) */
HALA_EXPORT double hala_array_get_f64(const hala_array_t* arr, int64_t flat_idx);
HALA_EXPORT void   hala_array_set_f64(hala_array_t* arr, int64_t flat_idx, double value);

/* ── Properties ─────────────────────────────────────────────────── */
HALA_EXPORT bool hala_array_is_contiguous(const hala_array_t* arr);
HALA_EXPORT bool hala_array_is_f_contiguous(const hala_array_t* arr);
HALA_EXPORT int64_t hala_array_nbytes(const hala_array_t* arr);
HALA_EXPORT hala_handle_t hala_array_to_device_buffer(
    const hala_array_t* arr,
    hala_device_kind_t  device_kind,
    int32_t             device_id);
HALA_EXPORT hala_handle_t hala_array_to_device_buffer_with_policy(
    const hala_array_t*          arr,
    hala_device_kind_t           device_kind,
    int32_t                      device_id,
    hala_device_buffer_policy_t  policy);
HALA_EXPORT hala_status_t hala_array_upload_to_device_buffer(
    const hala_array_t*  arr,
    const hala_handle_t* dst_handle);
HALA_EXPORT hala_status_t hala_array_download_from_device_buffer(
    hala_array_t*        arr,
    const hala_handle_t* src_handle);
HALA_EXPORT hala_array_t* hala_array_from_device_buffer(
    const hala_handle_t* src_handle,
    int32_t              ndim,
    const int64_t*       shape,
    hala_dtype_t         dtype);

/* ── Contiguous data access ─────────────────────────────────────── */
/** Ensure array is contiguous (returns self or copy) */
HALA_EXPORT hala_array_t* hala_array_contiguous(hala_array_t* arr);

/* ── Print ──────────────────────────────────────────────────────── */
HALA_EXPORT void hala_array_print(const hala_array_t* arr);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ARRAY_H */
