/**
 * hala_lstsq_governance.h - Least Squares & Regularization Governance
 *
 * Document: HaLa-PLAN-04, Topic 04
 * Frozen objects: problem specification, regularization config,
 *                 residual diagnostic card, solution interpretation report.
 *
 * Provides Tikhonov regularization, truncated SVD, and full diagnostics
 * for overdetermined and underdetermined linear systems.
 *
 * Upstream: dense_linalg governance, SVD, QR
 * Downstream: statistics, curve fitting, inverse problems
 */
#ifndef HALA_LSTSQ_GOVERNANCE_H
#define HALA_LSTSQ_GOVERNANCE_H

#include "hala_dense_linalg.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Problem Specification
 *
 *  Describes the least-squares problem: min ||Ax - b||_2 subject to
 *  optional regularization constraints.
 * ════════════════════════════════════════════════════════════════════ */

/** Least-squares problem type. */
typedef enum {
    HALA_LSTSQ_OVERDETERMINED  = 0,  /**< m > n: min ||Ax - b||_2         */
    HALA_LSTSQ_UNDERDETERMINED = 1,  /**< m < n: min ||x||_2 s.t. Ax = b  */
    HALA_LSTSQ_SQUARE          = 2,  /**< m == n: exact solve              */
} hala_lstsq_type_t;

/** Solver method selection. */
typedef enum {
    HALA_LSTSQ_METHOD_AUTO     = 0,  /**< Auto-select based on problem     */
    HALA_LSTSQ_METHOD_QR       = 1,  /**< QR factorization                 */
    HALA_LSTSQ_METHOD_SVD      = 2,  /**< SVD (most robust)                */
    HALA_LSTSQ_METHOD_NORMAL   = 3,  /**< Normal equations A^TAx = A^Tb    */
} hala_lstsq_method_t;

/** Problem specification. */
typedef struct {
    int64_t             m;           /**< Number of rows (equations)        */
    int64_t             n;           /**< Number of columns (unknowns)      */
    int64_t             nrhs;        /**< Number of right-hand sides        */
    hala_lstsq_type_t   type;        /**< Problem classification            */
    hala_lstsq_method_t method;      /**< Solver method                     */
    double              cond_A;      /**< Condition number of A (if known)  */
    int64_t             rank_A;      /**< Numerical rank of A (if known)    */
    bool                rank_deficient; /**< Is A rank-deficient?           */
} hala_lstsq_spec_t;

/** Classify a least-squares problem from matrix dimensions. */
HALA_EXPORT hala_lstsq_spec_t hala_lstsq_spec_create(
    int64_t m, int64_t n, int64_t nrhs);

/* ════════════════════════════════════════════════════════════════════
 *  2. Regularization Configuration
 *
 *  Controls Tikhonov regularization, truncated SVD, and other
 *  regularization strategies.
 * ════════════════════════════════════════════════════════════════════ */

/** Regularization method. */
typedef enum {
    HALA_REG_NONE          = 0,  /**< No regularization                    */
    HALA_REG_TIKHONOV      = 1,  /**< Tikhonov: min ||Ax-b||^2 + α||x||^2 */
    HALA_REG_TRUNCATED_SVD = 2,  /**< Truncated SVD: keep top-k components */
    HALA_REG_RIDGE         = 3,  /**< Ridge (same as Tikhonov L=I)         */
} hala_reg_method_t;

/** Regularization configuration. */
typedef struct {
    hala_reg_method_t   method;
    double              alpha;       /**< Tikhonov/Ridge parameter α        */
    int32_t             truncation_k;/**< SVD truncation rank               */
    double              sv_threshold;/**< Singular value threshold for TSVD */
    bool                auto_alpha;  /**< Auto-select α via GCV/L-curve     */
} hala_reg_config_t;

/** Default regularization config (no regularization). */
HALA_EXPORT hala_reg_config_t hala_reg_config_default(void);

/** Tikhonov regularization config. */
HALA_EXPORT hala_reg_config_t hala_reg_config_tikhonov(double alpha);

/** Truncated SVD config. */
HALA_EXPORT hala_reg_config_t hala_reg_config_tsvd(int32_t k);

/* ════════════════════════════════════════════════════════════════════
 *  3. Residual Diagnostic Card
 *
 *  Comprehensive residual analysis for the least-squares solution.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    double      residual_norm;       /**< ||Ax - b||_2                     */
    double      relative_residual;   /**< ||Ax - b||_2 / ||b||_2           */
    double      solution_norm;       /**< ||x||_2                          */
    double      a_norm;              /**< ||A||_F                          */
    double      b_norm;              /**< ||b||_2                          */
    double      cond_A;              /**< Condition number of A             */
    int64_t     effective_rank;      /**< Effective rank used in solution   */
    int32_t     n_sv_used;           /**< Number of singular values used    */
    double      smallest_sv_used;    /**< Smallest SV above threshold       */
    bool        rank_deficient;      /**< Was rank deficiency detected?     */
} hala_lstsq_diagnostic_t;

/* ════════════════════════════════════════════════════════════════════
 *  4. Solution Interpretation Report
 *
 *  Full result of a regularized least-squares solve.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    hala_status_t           status;
    hala_lstsq_spec_t       spec;        /**< Problem specification        */
    hala_reg_config_t       reg;         /**< Regularization used           */
    hala_lstsq_diagnostic_t diag;        /**< Residual diagnostics          */
    hala_dense_desc_t       x;           /**< Solution vector/matrix        */
    double*                 singular_values; /**< Singular values of A      */
    int32_t                 n_sv;        /**< Number of singular values     */
} hala_lstsq_result_t;

/** Free least-squares result resources. */
HALA_EXPORT void hala_lstsq_result_free(hala_lstsq_result_t* r);

/** Print least-squares result summary. */
HALA_EXPORT void hala_lstsq_result_fprint(const hala_lstsq_result_t* r);

/* ════════════════════════════════════════════════════════════════════
 *  5. High-Level Least-Squares API
 * ════════════════════════════════════════════════════════════════════ */

/** Solve least-squares with full governance and optional regularization. */
HALA_EXPORT hala_lstsq_result_t hala_lstsq_solve(
    const hala_dense_desc_t* A,
    const hala_dense_desc_t* b,
    const hala_reg_config_t* reg,
    const hala_workspace_t*  ws);

#ifdef __cplusplus
}
#endif

#endif /* HALA_LSTSQ_GOVERNANCE_H */
