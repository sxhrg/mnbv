/**
 * sparse_gpu.h - GPU acceleration interface for sparse operations
 */
#ifndef HALA_SPARSE_GPU_H
#define HALA_SPARSE_GPU_H

#include "hala_sparse.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── GPU Device Management ──────────────────────────────────────── */
typedef struct hala_gpu_device_t hala_gpu_device_t;

HALA_EXPORT hala_gpu_device_t* hala_gpu_device_create(int32_t device_id);
HALA_EXPORT void hala_gpu_device_destroy(hala_gpu_device_t* device);
HALA_EXPORT int32_t hala_gpu_device_count(void);
HALA_EXPORT const char* hala_gpu_device_name(hala_gpu_device_t* device);

/* ── GPU Sparse Matrix ──────────────────────────────────────────── */
typedef struct hala_sparse_gpu_t hala_sparse_gpu_t;

HALA_EXPORT hala_sparse_gpu_t* hala_sparse_to_gpu(const hala_sparse_t* A, hala_gpu_device_t* device);
HALA_EXPORT hala_sparse_t* hala_sparse_from_gpu(const hala_sparse_gpu_t* A_gpu);
HALA_EXPORT void hala_sparse_gpu_free(hala_sparse_gpu_t* A_gpu);

/* ── GPU Operations ─────────────────────────────────────────────── */
HALA_EXPORT hala_array_t* hala_spmv_gpu(const hala_sparse_gpu_t* A, const hala_array_t* x,
                                         hala_gpu_device_t* device);
HALA_EXPORT hala_array_t* hala_spmm_gpu(const hala_sparse_gpu_t* A, const hala_array_t* B,
                                         hala_gpu_device_t* device);

/* ── GPU Iterative Solvers ──────────────────────────────────────── */
HALA_EXPORT hala_sparse_solve_result_t hala_sparse_cg_gpu(const hala_sparse_gpu_t* A,
                                                            const hala_array_t* b,
                                                            hala_gpu_device_t* device,
                                                            double tol, int32_t maxiter);

HALA_EXPORT hala_sparse_solve_result_t hala_sparse_bicgstab_gpu(const hala_sparse_gpu_t* A,
                                                                  const hala_array_t* b,
                                                                  hala_gpu_device_t* device,
                                                                  double tol, int32_t maxiter);

/* ── GPU Preconditioners ────────────────────────────────────────── */
typedef struct hala_sparse_precond_gpu_t hala_sparse_precond_gpu_t;

HALA_EXPORT hala_sparse_precond_gpu_t* hala_sparse_precond_jacobi_gpu(const hala_sparse_gpu_t* A,
                                                                        hala_gpu_device_t* device);
HALA_EXPORT hala_sparse_precond_gpu_t* hala_sparse_precond_ilu0_gpu(const hala_sparse_gpu_t* A,
                                                                      hala_gpu_device_t* device);
HALA_EXPORT hala_array_t* hala_sparse_precond_apply_gpu(const hala_sparse_precond_gpu_t* pc,
                                                          const hala_array_t* r,
                                                          hala_gpu_device_t* device);
HALA_EXPORT void hala_sparse_precond_gpu_free(hala_sparse_precond_gpu_t* pc);

/* ── GPU Format Conversions ─────────────────────────────────────── */
HALA_EXPORT hala_sparse_gpu_t* hala_sparse_gpu_convert_to_ell(const hala_sparse_gpu_t* A,
                                                                hala_gpu_device_t* device);
HALA_EXPORT hala_sparse_gpu_t* hala_sparse_gpu_convert_to_hyb(const hala_sparse_gpu_t* A,
                                                                hala_gpu_device_t* device);

/* ── GPU Performance Hints ──────────────────────────────────────── */
typedef enum {
    HALA_GPU_HINT_AUTO,
    HALA_GPU_HINT_CSR,
    HALA_GPU_HINT_ELL,
    HALA_GPU_HINT_HYB
} hala_gpu_format_hint_t;

HALA_EXPORT void hala_sparse_gpu_set_format_hint(hala_sparse_gpu_t* A, hala_gpu_format_hint_t hint);
HALA_EXPORT hala_gpu_format_hint_t hala_sparse_gpu_get_format_hint(const hala_sparse_gpu_t* A);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SPARSE_GPU_H */