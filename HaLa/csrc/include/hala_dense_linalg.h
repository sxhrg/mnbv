/**
 * hala_dense_linalg.h - Dense Linear Algebra Governance
 *
 * Document: HaLa-PLAN-02, Topic 07
 * Frozen assets: matrix property tags, decomposition result objects,
 *                workspace strategy, mixed-precision threshold,
 *                benchmark matrix library.
 *
 * Decomposition, inversion, least-squares, eigendecomposition and
 * batched small-matrix strategies are maintained by a single mainline.
 * No ML, image, quantum or optimization direction may privately build
 * a conflicting dense linalg kernel.
 *
 * Upstream: containers, scalar family, allocator, SIMD micro-kernels
 * Downstream: direction 04 and nearly all higher-level directions
 */
#ifndef HALA_DENSE_LINALG_H
#define HALA_DENSE_LINALG_H

#include "hala_platform.h"
#include "hala_scalar.h"
#include "hala_container.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Matrix Property Tags
 *
 *  Every matrix operation can query/assert properties to select
 *  the optimal algorithm path.  Tags are bitmask flags.
 * ════════════════════════════════════════════════════════════════════ */

typedef uint32_t hala_mat_props_t;

#define HALA_MAT_GENERAL        (0u)
#define HALA_MAT_SYMMETRIC      (1u << 0)
#define HALA_MAT_HERMITIAN      (1u << 1)
#define HALA_MAT_POSITIVE_DEF   (1u << 2)
#define HALA_MAT_UPPER_TRI      (1u << 3)
#define HALA_MAT_LOWER_TRI      (1u << 4)
#define HALA_MAT_DIAGONAL       (1u << 5)
#define HALA_MAT_ORTHOGONAL     (1u << 6)
#define HALA_MAT_UNITARY        (1u << 7)
#define HALA_MAT_BAND           (1u << 8)
#define HALA_MAT_TRIDIAGONAL    (1u << 9)
#define HALA_MAT_HESSENBERG     (1u << 10)
#define HALA_MAT_SPARSE_STORED  (1u << 11)  /**< Dense storage of sparse */
#define HALA_MAT_SINGULAR       (1u << 12)
#define HALA_MAT_ILL_COND       (1u << 13)
#define HALA_MAT_SQUARE         (1u << 14)
#define HALA_MAT_TALL           (1u << 15)  /**< m > n */
#define HALA_MAT_WIDE           (1u << 16)  /**< m < n */

/** Detect matrix properties from data. */
HALA_EXPORT hala_mat_props_t hala_mat_detect_props(
    const hala_dense_desc_t* desc,
    double                   tol);

/** Get human-readable property string. Writes to buf. */
HALA_EXPORT int hala_mat_props_format(
    hala_mat_props_t props,
    char*            buf,
    size_t           buf_size);

/** Check if a specific property is set. */
#define HALA_MAT_HAS(props, flag) (((props) & (flag)) != 0)

/* ════════════════════════════════════════════════════════════════════
 *  2. Decomposition Result Objects
 *
 *  Unified result types for all dense decompositions.
 *  Each carries the factored matrices plus metadata (properties,
 *  condition estimate, workspace used).
 * ════════════════════════════════════════════════════════════════════ */

/** Decomposition type tag. */
typedef enum {
    HALA_DECOMP_LU       = 0,
    HALA_DECOMP_QR       = 1,
    HALA_DECOMP_CHOLESKY = 2,
    HALA_DECOMP_SVD      = 3,
    HALA_DECOMP_EIG      = 4,
    HALA_DECOMP_SCHUR    = 5,
    HALA_DECOMP_HESSENBERG = 6,
    HALA_DECOMP_LDL      = 7,
} hala_decomp_type_t;

/** Unified decomposition result. */
typedef struct {
    hala_decomp_type_t  type;
    hala_status_t       status;         /**< HALA_OK or error code        */
    hala_mat_props_t    input_props;    /**< Detected input properties    */
    hala_scalar_type_t  scalar_type;    /**< Scalar type of factors       */
    int64_t             m, n;           /**< Original matrix dimensions   */
    double              cond_estimate;  /**< Condition number estimate    */
    int64_t             workspace_bytes;/**< Workspace memory used        */
    int64_t             flop_count;     /**< Estimated FLOPs performed    */

    /* Factor storage (type-dependent) */
    union {
        struct {  /* LU */
            hala_dense_desc_t L;
            hala_dense_desc_t U;
            int32_t*          pivots;
            int32_t           n_pivots;
            int32_t           sign;     /**< Determinant sign from pivots */
        } lu;

        struct {  /* QR */
            hala_dense_desc_t Q;
            hala_dense_desc_t R;
            double*           tau;      /**< Householder reflectors       */
        } qr;

        struct {  /* Cholesky */
            hala_dense_desc_t L;        /**< Lower triangular factor      */
            bool              is_lower; /**< true=L*L^T, false=U^T*U     */
        } chol;

        struct {  /* SVD */
            hala_dense_desc_t U;
            double*           sigma;    /**< Singular values              */
            int32_t           n_sigma;
            hala_dense_desc_t Vt;
            int64_t           rank;     /**< Numerical rank               */
        } svd;

        struct {  /* Eigendecomposition */
            double*           eigenvalues_re;
            double*           eigenvalues_im;
            hala_dense_desc_t eigenvectors;
            int32_t           n_eig;
            bool              is_symmetric;
        } eig;

        struct {  /* Schur */
            hala_dense_desc_t T;        /**< Schur form                   */
            hala_dense_desc_t Z;        /**< Unitary factor               */
        } schur;

        struct {  /* LDL */
            hala_dense_desc_t L;
            double*           D;        /**< Diagonal entries             */
            int32_t*          pivots;
        } ldl;
    } factors;
} hala_decomp_result_t;

/** Free all resources in a decomposition result. */
HALA_EXPORT void hala_decomp_result_free(hala_decomp_result_t* result);

/** Print decomposition result summary. */
HALA_EXPORT void hala_decomp_result_fprint(
    const hala_decomp_result_t* result);

/* ════════════════════════════════════════════════════════════════════
 *  3. Workspace Strategy
 *
 *  Dense linalg operations need temporary workspace.  The strategy
 *  system manages workspace allocation, reuse and sizing.
 * ════════════════════════════════════════════════════════════════════ */

/** Workspace allocation strategy. */
typedef enum {
    HALA_WS_AUTO       = 0,  /**< Let the library decide              */
    HALA_WS_MINIMAL    = 1,  /**< Minimum memory, possibly slower     */
    HALA_WS_OPTIMAL    = 2,  /**< Optimal for performance             */
    HALA_WS_USER       = 3,  /**< User-provided buffer                */
} hala_workspace_strategy_t;

/** Workspace descriptor. */
typedef struct {
    hala_workspace_strategy_t strategy;
    void*                     buffer;       /**< NULL for auto-alloc  */
    size_t                    buffer_size;  /**< 0 for auto-size      */
    size_t                    used;         /**< Actual bytes used    */
    bool                      owns_buffer;  /**< true if we allocated */
} hala_workspace_t;

/** Query workspace size needed for an operation. */
HALA_EXPORT size_t hala_linalg_workspace_query(
    hala_decomp_type_t type,
    int64_t            m,
    int64_t            n,
    hala_scalar_type_t scalar_type,
    hala_workspace_strategy_t strategy);

/** Create a workspace. */
HALA_EXPORT hala_workspace_t hala_workspace_create(
    hala_workspace_strategy_t strategy,
    size_t                    size);

/** Create workspace from user buffer. */
HALA_EXPORT hala_workspace_t hala_workspace_from_buffer(
    void*  buffer,
    size_t size);

/** Free workspace (only if we own the buffer). */
HALA_EXPORT void hala_workspace_free(hala_workspace_t* ws);

/* ════════════════════════════════════════════════════════════════════
 *  4. Mixed-Precision Threshold
 *
 *  Rules for when to use mixed-precision (e.g. f32 compute with
 *  f64 accumulation) and iterative refinement.
 * ════════════════════════════════════════════════════════════════════ */

/** Mixed-precision mode. */
typedef enum {
    HALA_MIXPREC_OFF       = 0,  /**< No mixed precision               */
    HALA_MIXPREC_AUTO      = 1,  /**< Auto-detect based on cond number */
    HALA_MIXPREC_REFINE    = 2,  /**< Always use iterative refinement  */
    HALA_MIXPREC_HALF_ACC  = 3,  /**< f16 compute, f32 accumulate      */
    HALA_MIXPREC_SINGLE_ACC= 4,  /**< f32 compute, f64 accumulate      */
} hala_mixprec_mode_t;

/** Mixed-precision configuration. */
typedef struct {
    hala_mixprec_mode_t mode;
    double              cond_threshold;   /**< Switch to refinement above this */
    int32_t             max_refine_iters; /**< Max iterative refinement steps  */
    double              refine_tol;       /**< Refinement convergence tol      */
} hala_mixprec_config_t;

/** Default mixed-precision configuration. */
HALA_EXPORT hala_mixprec_config_t hala_mixprec_config_default(void);

/**
 * Decide mixed-precision strategy for a given matrix.
 * Returns recommended mode based on condition estimate.
 */
HALA_EXPORT hala_mixprec_mode_t hala_mixprec_recommend(
    double              cond_estimate,
    hala_scalar_type_t  scalar_type,
    int64_t             n);

/* ════════════════════════════════════════════════════════════════════
 *  5. Benchmark Matrix Library
 *
 *  Standard test matrices for validation and performance benchmarking.
 * ════════════════════════════════════════════════════════════════════ */

/** Benchmark matrix types. */
typedef enum {
    HALA_BENCH_HILBERT     = 0,  /**< Hilbert matrix (ill-conditioned) */
    HALA_BENCH_VANDERMONDE = 1,  /**< Vandermonde matrix               */
    HALA_BENCH_TOEPLITZ    = 2,  /**< Toeplitz matrix                  */
    HALA_BENCH_FRANK       = 3,  /**< Frank matrix                     */
    HALA_BENCH_PASCAL      = 4,  /**< Pascal matrix                    */
    HALA_BENCH_LEHMER      = 5,  /**< Lehmer matrix (SPD)              */
    HALA_BENCH_LOTKIN      = 6,  /**< Lotkin matrix                    */
    HALA_BENCH_MOLER       = 7,  /**< Moler matrix (SPD)               */
    HALA_BENCH_RANDOM_SPD  = 8,  /**< Random symmetric positive def    */
    HALA_BENCH_RANDOM_ORTH = 9,  /**< Random orthogonal matrix         */
    HALA_BENCH_IDENTITY    = 10, /**< Identity matrix                  */
    HALA_BENCH_ONES        = 11, /**< All-ones matrix                  */
    HALA_BENCH_TRIDIAG     = 12, /**< Tridiagonal (-1, 2, -1)          */
    HALA_BENCH_COUNT       = 13,
} hala_bench_matrix_t;

/** Generate a benchmark matrix. Caller must free the returned data. */
HALA_EXPORT double* hala_bench_matrix_create(
    hala_bench_matrix_t type,
    int64_t             n,
    int64_t*            out_m,
    int64_t*            out_n);

/** Get the known condition number of a benchmark matrix (if available). */
HALA_EXPORT double hala_bench_matrix_cond(
    hala_bench_matrix_t type,
    int64_t             n);

/** Get benchmark matrix name. */
HALA_EXPORT const char* hala_bench_matrix_name(hala_bench_matrix_t type);

/** Get known eigenvalues (if analytically available). Returns count. */
HALA_EXPORT int hala_bench_matrix_eigenvalues(
    hala_bench_matrix_t type,
    int64_t             n,
    double*             eigenvalues,
    int                 max_count);

/* ════════════════════════════════════════════════════════════════════
 *  6. Enhanced Dense Operations (using governance types)
 * ════════════════════════════════════════════════════════════════════ */

/**
 * LU decomposition with full governance.
 * Uses property detection, workspace strategy, mixed-precision.
 */
HALA_EXPORT hala_decomp_result_t hala_dense_lu(
    const hala_dense_desc_t*   A,
    const hala_workspace_t*    ws,
    const hala_mixprec_config_t* mp);

/** QR decomposition with full governance. */
HALA_EXPORT hala_decomp_result_t hala_dense_qr(
    const hala_dense_desc_t*   A,
    const hala_workspace_t*    ws);

/** Cholesky decomposition with full governance. */
HALA_EXPORT hala_decomp_result_t hala_dense_cholesky(
    const hala_dense_desc_t*   A,
    const hala_workspace_t*    ws);

/** SVD with full governance. */
HALA_EXPORT hala_decomp_result_t hala_dense_svd(
    const hala_dense_desc_t*   A,
    const hala_workspace_t*    ws);

/** Eigendecomposition with full governance. */
HALA_EXPORT hala_decomp_result_t hala_dense_eig(
    const hala_dense_desc_t*   A,
    hala_mat_props_t           hints,
    const hala_workspace_t*    ws);

/** Solve A*x = b with automatic algorithm selection. */
HALA_EXPORT hala_status_t hala_dense_solve(
    const hala_dense_desc_t*     A,
    const hala_dense_desc_t*     b,
    hala_dense_desc_t*           x,
    hala_mat_props_t             hints,
    const hala_workspace_t*      ws,
    const hala_mixprec_config_t* mp);

/** Least-squares solve min||Ax-b||_2. */
HALA_EXPORT hala_status_t hala_dense_lstsq(
    const hala_dense_desc_t* A,
    const hala_dense_desc_t* b,
    hala_dense_desc_t*       x,
    double*                  residual,
    const hala_workspace_t*  ws);

/** Matrix determinant via LU. */
HALA_EXPORT double hala_dense_det(
    const hala_dense_desc_t* A);

/** Matrix inverse. Caller provides output buffer. */
HALA_EXPORT hala_status_t hala_dense_inv(
    const hala_dense_desc_t* A,
    hala_dense_desc_t*       A_inv,
    const hala_workspace_t*  ws);

/** Condition number estimate. */
HALA_EXPORT double hala_dense_cond(
    const hala_dense_desc_t* A,
    int                      norm_type);

/** Numerical rank via SVD. */
HALA_EXPORT int64_t hala_dense_rank(
    const hala_dense_desc_t* A,
    double                   tol);

/** Matrix norm: 1, 2 (spectral), inf, or 'F' (Frobenius). */
HALA_EXPORT double hala_dense_norm(
    const hala_dense_desc_t* A,
    int                      norm_type);

/** LDL decomposition with full governance (symmetric indefinite). */
HALA_EXPORT hala_decomp_result_t hala_dense_ldl(
    const hala_dense_desc_t*   A,
    const hala_workspace_t*    ws);

/** Schur decomposition with full governance. */
HALA_EXPORT hala_decomp_result_t hala_dense_schur(
    const hala_dense_desc_t*   A,
    const hala_workspace_t*    ws);

#ifdef __cplusplus
}
#endif

#endif /* HALA_DENSE_LINALG_H */
