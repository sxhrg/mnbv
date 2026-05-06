#ifndef HALA_NUMERIC_BLAS1_H
#define HALA_NUMERIC_BLAS1_H

#include "reduction.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Phase 1 contract:
 * - x == y exact alias is allowed and behaves like a no-op.
 * - partial overlap is rejected so scalar and SIMD paths keep one contract.
 */
HALA_EXPORT hala_status_t hala_dense_vector_copy(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_mut_t* y
);

HALA_EXPORT hala_status_t hala_dense_vector_fill(
    double value,
    const hala_dense_vector_view_mut_t* x
);

HALA_EXPORT hala_status_t hala_dense_vector_scal(
    double alpha,
    const hala_dense_vector_view_mut_t* x
);

/*
 * Phase 1 contract:
 * - x == y exact alias is allowed and behaves like y <- (1 + alpha) * y.
 * - partial overlap is rejected.
 */
HALA_EXPORT hala_status_t hala_dense_vector_axpy(
    double alpha,
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_mut_t* y
);

/*
 * Phase 1 contract:
 * - out may exact-alias x or y.
 * - partial overlap between out and either input is rejected.
 */
HALA_EXPORT hala_status_t hala_dense_vector_vadd(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    const hala_dense_vector_view_mut_t* out
);

/*
 * Phase 1 contract:
 * - out may exact-alias x or y.
 * - partial overlap between out and either input is rejected.
 */
HALA_EXPORT hala_status_t hala_dense_vector_vmul(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    const hala_dense_vector_view_mut_t* out
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NUMERIC_BLAS1_H */
