#ifndef HALA_NUMERIC_REDUCTION_H
#define HALA_NUMERIC_REDUCTION_H

#include "../include/hala_platform.h"
#include "../include/hala_dtype.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hala_dense_vector_view {
    const double* data;
    int64_t length;
    hala_dtype_t dtype;
} hala_dense_vector_view_t;

typedef struct hala_dense_vector_view_mut {
    double* data;
    int64_t length;
    hala_dtype_t dtype;
} hala_dense_vector_view_mut_t;

HALA_EXPORT hala_status_t hala_dense_vector_sum(
    const hala_dense_vector_view_t* x,
    double* out_value
);

HALA_EXPORT hala_status_t hala_dense_vector_asum(
    const hala_dense_vector_view_t* x,
    double* out_value
);

HALA_EXPORT hala_status_t hala_dense_vector_nrm2(
    const hala_dense_vector_view_t* x,
    double* out_value
);

HALA_EXPORT hala_status_t hala_dense_vector_dot(
    const hala_dense_vector_view_t* x,
    const hala_dense_vector_view_t* y,
    double* out_value
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_NUMERIC_REDUCTION_H */
