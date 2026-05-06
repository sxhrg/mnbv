/**
 * hala_container.h - Array, Tensor & Sparse Container Governance
 *
 * Document: HaLa-PLAN-02, Topic 05
 * Frozen assets: dense descriptor, sparse descriptor, view object,
 *                device buffer handle, batch layout.
 *
 * Dimension, stride, index width, broadcast, slice and device
 * migration all use the same container language.  No ML, PDE,
 * image or graph direction may maintain a second main container
 * semantic long-term.
 *
 * Upstream: scalar family, allocator, ABI
 * Downstream: linalg, stats, optim, signal, image, ML, simulation
 */
#ifndef HALA_CONTAINER_H
#define HALA_CONTAINER_H

#include "hala_platform.h"
#include "hala_scalar.h"
#include "hala_runtime.h"
#include "hala_abi.h"
#include "hala_mempool.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Dense Descriptor
 *
 *  Lightweight metadata that describes a dense N-d tensor without
 *  owning the data.  Used as the universal exchange format between
 *  all 25 directions.
 * ════════════════════════════════════════════════════════════════════ */

/** Maximum number of dimensions. */
#define HALA_TENSOR_MAX_NDIM 32

/** Memory layout order. */
typedef enum {
    HALA_LAYOUT_ROW_MAJOR = 0,  /**< C order (last dim contiguous)     */
    HALA_LAYOUT_COL_MAJOR = 1,  /**< Fortran order (first dim contig)  */
    HALA_LAYOUT_STRIDED   = 2,  /**< Arbitrary strides                 */
} hala_layout_t;

/** Device location of the buffer. */
typedef enum {
    HALA_DEVICE_CPU     = 0,
    HALA_DEVICE_CUDA    = 1,
    HALA_DEVICE_DIRECTX = 2,
    HALA_DEVICE_VULKAN  = 3,
    HALA_DEVICE_OPENCL  = 4,
} hala_device_kind_t;

/**
 * Dense tensor descriptor.
 *
 * Does NOT own the data pointer.  This is a metadata-only struct
 * that can be passed by value across FFI boundaries.
 * Fixed layout for ABI stability.
 */
typedef struct {
    /* Data pointer */
    void*               data;

    /* Shape & strides */
    int32_t             ndim;
    int64_t             shape[HALA_TENSOR_MAX_NDIM];
    int64_t             strides[HALA_TENSOR_MAX_NDIM];  /**< In bytes */

    /* Type */
    hala_scalar_type_t  scalar_type;
    uint32_t            elem_size;      /**< Cached: scalar size in bytes */

    /* Layout */
    hala_layout_t       layout;

    /* Device */
    hala_device_kind_t  device_kind;
    int32_t             device_id;      /**< -1 = default device          */

    /* Flags */
    uint32_t            flags;          /**< HALA_TFLAG_* bitmask         */

    /* Total element count (cached) */
    int64_t             numel;

    /* Offset from base pointer (for views into larger buffers) */
    int64_t             byte_offset;
} hala_dense_desc_t;

/** Dense descriptor flags. */
#define HALA_TFLAG_CONTIGUOUS   (1u << 0)
#define HALA_TFLAG_F_CONTIGUOUS (1u << 1)
#define HALA_TFLAG_WRITEABLE    (1u << 2)
#define HALA_TFLAG_OWNS_DATA    (1u << 3)
#define HALA_TFLAG_PINNED       (1u << 4)  /**< Pinned host memory        */

/** Create a dense descriptor for a contiguous C-order tensor. */
HALA_EXPORT hala_dense_desc_t hala_dense_desc_create(
    void*              data,
    hala_scalar_type_t scalar_type,
    int32_t            ndim,
    const int64_t*     shape);

/** Create a dense descriptor with explicit strides. */
HALA_EXPORT hala_dense_desc_t hala_dense_desc_strided(
    void*              data,
    hala_scalar_type_t scalar_type,
    int32_t            ndim,
    const int64_t*     shape,
    const int64_t*     strides_bytes);

/** Check if descriptor represents a contiguous buffer. */
HALA_EXPORT bool hala_dense_desc_is_contiguous(
    const hala_dense_desc_t* desc);

/** Check if descriptor represents a Fortran-contiguous buffer. */
HALA_EXPORT bool hala_dense_desc_is_f_contiguous(
    const hala_dense_desc_t* desc);

/** Get total bytes needed for the described tensor. */
HALA_EXPORT int64_t hala_dense_desc_nbytes(
    const hala_dense_desc_t* desc);

/** Get pointer to element at given indices. */
HALA_EXPORT void* hala_dense_desc_ptr_at(
    const hala_dense_desc_t* desc,
    const int64_t*           indices);

/** Create a sub-view descriptor (slice along one axis). */
HALA_EXPORT hala_dense_desc_t hala_dense_desc_slice(
    const hala_dense_desc_t* desc,
    int32_t                  axis,
    int64_t                  start,
    int64_t                  stop,
    int64_t                  step);

/** Create a transposed view descriptor. */
HALA_EXPORT hala_dense_desc_t hala_dense_desc_transpose(
    const hala_dense_desc_t* desc,
    const int32_t*           axes);

/** Create a reshaped view descriptor (only if contiguous). */
HALA_EXPORT hala_status_t hala_dense_desc_reshape(
    const hala_dense_desc_t* src,
    hala_dense_desc_t*       dst,
    int32_t                  new_ndim,
    const int64_t*           new_shape);

/** Print descriptor info to stderr. */
HALA_EXPORT void hala_dense_desc_fprint(
    const hala_dense_desc_t* desc);

/* ════════════════════════════════════════════════════════════════════
 *  2. Sparse Descriptor
 *
 *  Unified sparse matrix/tensor metadata.  Supports CSR, CSC, COO,
 *  BSR and custom formats through a format tag.
 * ════════════════════════════════════════════════════════════════════ */

/** Sparse storage formats. */
typedef enum {
    HALA_SPARSE_COO     = 0,  /**< Coordinate (row, col, val)          */
    HALA_SPARSE_CSR     = 1,  /**< Compressed Sparse Row               */
    HALA_SPARSE_CSC     = 2,  /**< Compressed Sparse Column            */
    HALA_SPARSE_BSR     = 3,  /**< Block Sparse Row                    */
    HALA_SPARSE_DIA     = 4,  /**< Diagonal                            */
    HALA_SPARSE_ELL     = 5,  /**< ELLPACK                             */
    HALA_SPARSE_HYB     = 6,  /**< Hybrid (ELL + COO overflow)         */
} hala_sparse_format_t;

/**
 * Sparse matrix descriptor.
 *
 * Describes a 2D sparse matrix.  The actual index and value arrays
 * are pointed to but not owned.
 */
typedef struct {
    /* Dimensions */
    int64_t             nrows;
    int64_t             ncols;
    int64_t             nnz;            /**< Number of non-zeros          */

    /* Format */
    hala_sparse_format_t format;

    /* Value type */
    hala_scalar_type_t  scalar_type;
    uint32_t            elem_size;

    /* Index type */
    hala_scalar_type_t  index_type;     /**< IDX32 or IDX64               */
    uint32_t            index_size;

    /* Data pointers (not owned) */
    void*               values;         /**< Non-zero values              */

    /* Format-specific index arrays */
    union {
        struct {  /* COO */
            void*   row_indices;
            void*   col_indices;
        } coo;
        struct {  /* CSR */
            void*   row_ptrs;       /**< nrows+1 entries              */
            void*   col_indices;    /**< nnz entries                  */
        } csr;
        struct {  /* CSC */
            void*   col_ptrs;       /**< ncols+1 entries              */
            void*   row_indices;    /**< nnz entries                  */
        } csc;
        struct {  /* BSR */
            void*   row_ptrs;
            void*   col_indices;
            int32_t block_rows;
            int32_t block_cols;
        } bsr;
        struct {  /* DIA */
            void*   offsets;        /**< diagonal offsets, length n_diagonals */
            int32_t n_diagonals;    /**< number of tracked diagonals          */
            int32_t stride;         /**< values stride per diagonal           */
        } dia;
    } idx;

    /* Device */
    hala_device_kind_t  device_kind;
    int32_t             device_id;

    /* Flags */
    uint32_t            flags;
    #define HALA_SFLAG_SORTED       (1u << 0)  /**< Indices sorted       */
    #define HALA_SFLAG_SYMMETRIC    (1u << 1)  /**< Only lower/upper half */
    #define HALA_SFLAG_OWNS_DATA    (1u << 2)
} hala_sparse_desc_t;

/** Get format name string. */
HALA_EXPORT const char* hala_sparse_format_name(hala_sparse_format_t fmt);

/** Validate a sparse descriptor for internal consistency. */
HALA_EXPORT hala_status_t hala_sparse_desc_validate(
    const hala_sparse_desc_t* desc);

/** Print sparse descriptor info to stderr. */
HALA_EXPORT void hala_sparse_desc_fprint(
    const hala_sparse_desc_t* desc);

/* ════════════════════════════════════════════════════════════════════
 *  3. View Object
 *
 *  A view is a non-owning reference to a region of a dense tensor.
 *  Views share the underlying buffer and track the parent.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_dense_desc_t   desc;           /**< The view's descriptor        */
    void*               base_data;      /**< Original buffer base pointer */
    volatile int32_t*   base_refcount;  /**< Shared ref count with parent */
    uint32_t            view_id;        /**< Unique view identifier       */
} hala_view_t;

/** Create a view from a dense descriptor. Increments base refcount. */
HALA_EXPORT hala_view_t hala_view_create(
    const hala_dense_desc_t* desc,
    void*                    base_data,
    volatile int32_t*        base_refcount);

/** Release a view. Decrements base refcount. */
HALA_EXPORT void hala_view_release(hala_view_t* view);

/** Check if a view is still valid (base not freed). */
HALA_EXPORT bool hala_view_is_valid(const hala_view_t* view);

typedef struct hala_device_buffer hala_device_buffer_t;

/* ════════════════════════════════════════════════════════════════════
 *  4. Device Buffer Handle
 *
 *  Wraps a device-side memory allocation with metadata for
 *  cross-device transfer and lifecycle management.
 * ════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_DEVICE_ROUTE_HOST_NATIVE      = 0,  /**< Native host allocation        */
    HALA_DEVICE_ROUTE_BACKEND_NATIVE   = 1,  /**< Native accelerator backend    */
    HALA_DEVICE_ROUTE_STAGING_FALLBACK = 2,  /**< Host-visible staging fallback */
} hala_device_route_t;

typedef enum {
    HALA_DEVICE_BUFFER_POLICY_AUTO             = 0,  /**< Prefer backend, else fallback   */
    HALA_DEVICE_BUFFER_POLICY_REQUIRE_BACKEND  = 1,  /**< Non-CPU route must use backend  */
    HALA_DEVICE_BUFFER_POLICY_FORCE_STAGING    = 2,  /**< Force host-visible staging path */
} hala_device_buffer_policy_t;

typedef struct {
    const char* backend_name;  /**< Stable diagnostic/backend name */
    hala_status_t (*allocate)(
        hala_device_buffer_t* buf,
        size_t                size,
        hala_device_kind_t    device_kind,
        int32_t               device_id,
        void*                 user_data);
    void (*release)(
        hala_device_buffer_t* buf,
        void*                 user_data);
    hala_status_t (*copy)(
        const hala_device_buffer_t* src,
        hala_device_buffer_t*       dst,
        size_t                      size,
        void*                       user_data);
    hala_status_t (*upload)(
        hala_device_buffer_t* dst,
        const void*           src_host,
        size_t                size,
        void*                 user_data);
    hala_status_t (*download)(
        const hala_device_buffer_t* src,
        void*                       dst_host,
        size_t                      size,
        void*                       user_data);
} hala_device_backend_ops_t;

/**
 * Stable ABI-safe backend descriptor.
 *
 * Captures the current registration/draining state for a device kind together
 * with the default AUTO route that new allocations would take right now.
 */
typedef struct {
    hala_device_kind_t  device_kind;
    uint32_t            live_native_buffer_count;
    int32_t             native_backend_registered;
    int32_t             native_backend_draining;
    int32_t             fallback_route_available;
    int32_t             native_copy_supported;
    int32_t             native_upload_supported;
    int32_t             native_download_supported;
    hala_device_route_t auto_route_kind;
    const char*         backend_name;
} hala_device_backend_desc_t;

struct hala_device_buffer {
    void*               ptr;            /**< Device pointer               */
    size_t              size;           /**< Size in bytes                */
    hala_device_kind_t  device_kind;
    int32_t             device_id;
    uint32_t            buffer_id;      /**< Unique buffer identifier     */
    uint32_t            lease_id;       /**< Topic 03 device lease id     */
    hala_device_mem_type_t mem_type;    /**< Lease-visible memory class   */
    hala_device_route_t route_kind;     /**< Native/fallback routing      */
    volatile int32_t    ref_count;
    uint32_t            flags;
    #define HALA_BFLAG_PINNED    (1u << 0)
    #define HALA_BFLAG_MAPPED    (1u << 1)  /**< Host-mapped device mem  */
    #define HALA_BFLAG_STAGING   (1u << 2)
    #define HALA_BFLAG_CPU_FALLBACK (1u << 3)  /**< CPU fallback for non-CPU request */
    #define HALA_BFLAG_HOST_VISIBLE (1u << 4)  /**< Buffer can be dereferenced on host */
    #define HALA_BFLAG_BACKEND_NATIVE (1u << 5) /**< Native backend owns storage */
    const char*         backend_name;   /**< Diagnostic/backend identifier */
    uint32_t            backend_slot;   /**< Internal registry slot        */
    void*               backend_cookie; /**< Backend-private attachment    */
};

/**
 * Stable ABI-safe device buffer descriptor.
 *
 * This struct is metadata-only and intended for FFI inspection.
 * It freezes the lifetime/lease/fallback state of a buffer without
 * exposing compiler-private internals.
 */
typedef struct {
    uint32_t              buffer_id;
    uint32_t              lease_id;
    uint32_t              ref_count;
    uint32_t              flags;
    hala_device_kind_t    device_kind;
    int32_t               device_id;
    hala_device_mem_type_t mem_type;
    hala_device_route_t   route_kind;
    size_t                size;
    int32_t               host_accessible;
    int32_t               cpu_fallback_active;
    const char*           backend_name;
} hala_device_buffer_desc_t;

/**
 * Process-wide device/runtime counters for diagnostics.
 *
 * These counters summarize the live buffer routing mix together with the
 * current backend registry state so runtime and mempool snapshots can expose
 * real GPU/backend usage instead of only generic lease totals.
 */
typedef struct {
    int64_t host_native_buffer_count;
    int64_t host_native_buffer_bytes;
    int64_t backend_native_buffer_count;
    int64_t backend_native_buffer_bytes;
    int64_t staging_fallback_buffer_count;
    int64_t staging_fallback_buffer_bytes;
    int32_t registered_backend_count;
    int32_t draining_backend_count;
} hala_device_runtime_stats_t;

/**
 * Register or reset a native device backend for a non-CPU device kind.
 * Passing NULL for `ops` resets the kind back to the built-in host-staging
 * fallback, but only when no live native buffers still reference that backend.
 */
HALA_EXPORT hala_status_t hala_device_backend_register(
    hala_device_kind_t               device_kind,
    const hala_device_backend_ops_t* ops,
    void*                            user_data);

HALA_EXPORT void hala_device_backend_unregister(
    hala_device_kind_t device_kind);

HALA_EXPORT bool hala_device_backend_is_registered(
    hala_device_kind_t device_kind);

HALA_EXPORT const char* hala_device_backend_name(
    hala_device_kind_t device_kind);

/** Describe current backend/fallback routing state for a device kind. */
HALA_EXPORT hala_status_t hala_device_backend_describe(
    hala_device_kind_t          device_kind,
    hala_device_backend_desc_t* out_desc);

/** Capture process-wide live device-buffer/backend counters for diagnostics. */
HALA_EXPORT void hala_device_runtime_stats_capture(
    hala_device_runtime_stats_t* out_stats);

/** Register the legacy GPU fallback cache as a native backend route. */
HALA_EXPORT hala_status_t hala_device_backend_register_legacy_gpu_fallback(
    hala_device_kind_t device_kind,
    int32_t            device_id,
    size_t             pool_limit);

/** Allocate a device buffer (CPU fallback if no device). */
HALA_EXPORT hala_device_buffer_t* hala_device_buffer_create(
    size_t             size,
    hala_device_kind_t device_kind,
    int32_t            device_id);

/** Allocate a device buffer with an explicit backend/fallback policy. */
HALA_EXPORT hala_device_buffer_t* hala_device_buffer_create_with_policy(
    size_t                      size,
    hala_device_kind_t          device_kind,
    int32_t                     device_id,
    hala_device_buffer_policy_t policy);

/** Allocate a device buffer and export it as an owned ABI handle. */
HALA_EXPORT hala_handle_t hala_device_buffer_new(
    size_t             size,
    hala_device_kind_t device_kind,
    int32_t            device_id);

/** Allocate a device buffer handle with an explicit backend/fallback policy. */
HALA_EXPORT hala_handle_t hala_device_buffer_new_with_policy(
    size_t                      size,
    hala_device_kind_t          device_kind,
    int32_t                     device_id,
    hala_device_buffer_policy_t policy);

/** Increment a device buffer reference count. */
HALA_EXPORT hala_device_buffer_t* hala_device_buffer_ref(
    hala_device_buffer_t* buf);

/** Decrement a device buffer reference count and destroy at zero. */
HALA_EXPORT void hala_device_buffer_unref(hala_device_buffer_t* buf);

/** Free a device buffer. */
HALA_EXPORT void hala_device_buffer_destroy(hala_device_buffer_t* buf);

/** Export a device buffer as a borrowed ABI handle. */
HALA_EXPORT hala_handle_t hala_device_buffer_borrow(
    hala_device_buffer_t* buf);

/** Re-export a device buffer handle as a borrowed ABI handle. */
HALA_EXPORT hala_handle_t hala_device_buffer_borrow_handle(
    const hala_handle_t* handle);

/** Export a device buffer as a shared ABI handle. */
HALA_EXPORT hala_handle_t hala_device_buffer_share(
    hala_device_buffer_t* buf);

/** Re-export a device buffer handle as a shared ABI handle. */
HALA_EXPORT hala_handle_t hala_device_buffer_share_handle(
    const hala_handle_t* handle);

/** Describe a raw device buffer through the stable ABI metadata struct. */
HALA_EXPORT hala_status_t hala_device_buffer_describe(
    const hala_device_buffer_t* buf,
    hala_device_buffer_desc_t*  out_desc);

/** Describe a device buffer referenced through an ABI handle. */
HALA_EXPORT hala_status_t hala_device_buffer_describe_handle(
    const hala_handle_t*        handle,
    hala_device_buffer_desc_t*  out_desc);

/** Copy data between device buffers (or host<->device). */
HALA_EXPORT hala_status_t hala_device_buffer_copy(
    const hala_device_buffer_t* src,
    hala_device_buffer_t*       dst,
    size_t                      size);

/** Handle-based device-buffer copy helper for FFI consumers. */
HALA_EXPORT hala_status_t hala_device_buffer_copy_handle(
    const hala_handle_t* src_handle,
    const hala_handle_t* dst_handle,
    size_t               size);

/** Copy from host memory to device buffer. */
HALA_EXPORT hala_status_t hala_device_buffer_upload(
    hala_device_buffer_t* dst,
    const void*           src_host,
    size_t                size);

/** Handle-based upload helper for FFI consumers. */
HALA_EXPORT hala_status_t hala_device_buffer_upload_handle(
    const hala_handle_t* dst_handle,
    const void*          src_host,
    size_t               size);

/** Copy from device buffer to host memory. */
HALA_EXPORT hala_status_t hala_device_buffer_download(
    const hala_device_buffer_t* src,
    void*                       dst_host,
    size_t                      size);

/** Handle-based download helper for FFI consumers. */
HALA_EXPORT hala_status_t hala_device_buffer_download_handle(
    const hala_handle_t* src_handle,
    void*                dst_host,
    size_t               size);

/* ════════════════════════════════════════════════════════════════════
 *  5. Batch Layout
 *
 *  Describes a batch of tensors with uniform shape, used for
 *  batched BLAS, batched FFT, batched solvers, etc.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_dense_desc_t   element_desc;   /**< Descriptor for one element   */
    int64_t             batch_size;     /**< Number of elements in batch  */
    int64_t             batch_stride;   /**< Byte stride between elements */
    void*               base_data;      /**< Base pointer of batch buffer */
    hala_device_kind_t  device_kind;
    int32_t             device_id;
} hala_batch_layout_t;

/** Create a batch layout for uniform tensors. */
HALA_EXPORT hala_batch_layout_t hala_batch_layout_create(
    hala_scalar_type_t scalar_type,
    int32_t            ndim,
    const int64_t*     shape,
    int64_t            batch_size,
    void*              data);

/** Get pointer to the i-th element in the batch. */
HALA_EXPORT void* hala_batch_layout_get(
    const hala_batch_layout_t* layout,
    int64_t                    index);

/** Get the dense descriptor for the i-th element. */
HALA_EXPORT hala_dense_desc_t hala_batch_layout_desc_at(
    const hala_batch_layout_t* layout,
    int64_t                    index);

/** Validate batch layout consistency. */
HALA_EXPORT hala_status_t hala_batch_layout_validate(
    const hala_batch_layout_t* layout);

/** Print batch layout info. */
HALA_EXPORT void hala_batch_layout_fprint(
    const hala_batch_layout_t* layout);

#ifdef __cplusplus
}
#endif

#endif /* HALA_CONTAINER_H */
