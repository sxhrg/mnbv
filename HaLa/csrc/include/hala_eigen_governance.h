/**
 * hala_eigen_governance.h - Eigenvalue Governance Objects
 *
 * Document: HaLa-PLAN-04, Topic 03
 * Frozen objects: spectral object, convergence trace, eigensubspace descriptor,
 *                 residual audit package.
 *
 * Provides governance-level eigenvalue analysis with full diagnostics,
 * convergence tracking, and residual verification.
 *
 * Upstream: dense_linalg governance, containers, runtime
 * Downstream: ODE stability, control systems, vibration analysis
 */
#ifndef HALA_EIGEN_GOVERNANCE_H
#define HALA_EIGEN_GOVERNANCE_H

#include "hala_dense_linalg.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Spectral Object
 *
 *  Unified container for eigenvalue decomposition results with
 *  full metadata: real/imaginary parts, eigenvectors, multiplicity,
 *  condition numbers per eigenvalue, and classification.
 * ════════════════════════════════════════════════════════════════════ */

/** Classification of an eigenvalue. */
typedef enum {
    HALA_EIG_REAL_SIMPLE     = 0,  /**< Real, algebraic multiplicity 1    */
    HALA_EIG_REAL_REPEATED   = 1,  /**< Real, algebraic multiplicity > 1  */
    HALA_EIG_COMPLEX_PAIR    = 2,  /**< Complex conjugate pair            */
    HALA_EIG_ZERO            = 3,  /**< Zero eigenvalue (singular matrix) */
    HALA_EIG_INFINITE        = 4,  /**< For generalized eigenproblems     */
} hala_eig_class_t;

/** Per-eigenvalue metadata. */
typedef struct {
    double          re;             /**< Real part                         */
    double          im;             /**< Imaginary part                    */
    double          abs_value;      /**< |lambda|                          */
    double          cond_number;    /**< Condition number of this eigenvalue */
    double          residual_norm;  /**< ||Av - lambda*v||_2               */
    hala_eig_class_t classification;
    int32_t         algebraic_mult; /**< Algebraic multiplicity            */
    int32_t         geometric_mult; /**< Geometric multiplicity (dim eigenspace) */
    int32_t         pair_index;     /**< Index of conjugate pair (-1 if real) */
} hala_spectral_entry_t;

/** Spectral object: complete eigenvalue analysis result. */
typedef struct {
    hala_status_t           status;
    int64_t                 n;              /**< Matrix dimension              */
    int32_t                 n_eigenvalues;  /**< Number of eigenvalues found   */
    hala_spectral_entry_t*  entries;        /**< Array of per-eigenvalue data  */
    hala_dense_desc_t       eigenvectors;   /**< Eigenvector matrix (n x n)    */
    hala_mat_props_t        input_props;    /**< Detected input properties     */
    bool                    is_symmetric;   /**< Was symmetric path used?      */
    double                  spectral_radius;/**< max |lambda_i|               */
    double                  spectral_gap;   /**< |lambda_1| - |lambda_2|      */
} hala_spectral_object_t;

/** Free all resources in a spectral object. */
HALA_EXPORT void hala_spectral_object_free(hala_spectral_object_t* obj);

/** Print spectral object summary. */
HALA_EXPORT void hala_spectral_object_fprint(const hala_spectral_object_t* obj);

/* ════════════════════════════════════════════════════════════════════
 *  2. Convergence Trace
 *
 *  Records the convergence history of iterative eigenvalue algorithms
 *  (QR iteration, Lanczos, Arnoldi, etc.).
 * ════════════════════════════════════════════════════════════════════ */

/** Single convergence step record. */
typedef struct {
    int32_t         iteration;      /**< Iteration number                  */
    int32_t         n_converged;    /**< Eigenvalues converged so far      */
    double          max_offdiag;    /**< Max off-diagonal element (QR)     */
    double          shift_value;    /**< Shift used in this step           */
    double          residual_norm;  /**< Current residual norm             */
} hala_convergence_step_t;

/** Convergence trace: full iteration history. */
typedef struct {
    int32_t                 total_iterations;
    int32_t                 max_iterations;
    int32_t                 n_steps_recorded; /**< Actual steps in trace    */
    int32_t                 capacity;         /**< Allocated capacity       */
    hala_convergence_step_t* steps;           /**< Array of step records    */
    bool                    converged;        /**< Did algorithm converge?  */
    double                  final_residual;   /**< Final residual norm      */
    double                  elapsed_flops;    /**< Estimated FLOPs used     */
} hala_convergence_trace_t;

/** Create a convergence trace with given capacity. */
HALA_EXPORT hala_convergence_trace_t hala_convergence_trace_create(int32_t capacity);

/** Append a step to the convergence trace. */
HALA_EXPORT void hala_convergence_trace_append(
    hala_convergence_trace_t* trace,
    const hala_convergence_step_t* step);

/** Free convergence trace resources. */
HALA_EXPORT void hala_convergence_trace_free(hala_convergence_trace_t* trace);

/** Print convergence trace summary. */
HALA_EXPORT void hala_convergence_trace_fprint(const hala_convergence_trace_t* trace);

/* ════════════════════════════════════════════════════════════════════
 *  3. Eigensubspace Descriptor
 *
 *  Describes an invariant subspace associated with a subset of
 *  eigenvalues: basis vectors, dimension, angles, gaps.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t             n;              /**< Full matrix dimension         */
    int32_t             dim;            /**< Subspace dimension            */
    hala_dense_desc_t   basis;          /**< Orthonormal basis (n x dim)   */
    double*             eigenvalues_re; /**< Real parts of associated eigs */
    double*             eigenvalues_im; /**< Imag parts of associated eigs */
    double              gap;            /**< Spectral gap to complement    */
    double              angle;          /**< Max principal angle to approx */
    double              orthogonality;  /**< ||Q^T*Q - I||_F              */
} hala_eigensubspace_t;

/** Free eigensubspace resources. */
HALA_EXPORT void hala_eigensubspace_free(hala_eigensubspace_t* sub);

/* ════════════════════════════════════════════════════════════════════
 *  4. Residual Audit Package
 *
 *  Verifies eigenvalue decomposition quality by computing
 *  per-eigenvalue residuals ||Av - lambda*v||.
 * ════════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t     n;                  /**< Matrix dimension                  */
    int32_t     n_eigenvalues;      /**< Number of eigenvalues audited     */
    double*     residuals;          /**< Per-eigenvalue ||Av - λv||_2      */
    double*     relative_residuals; /**< Per-eigenvalue ||Av-λv||/(||A||*||v||) */
    double      max_residual;       /**< Worst absolute residual           */
    double      max_relative;       /**< Worst relative residual           */
    double      matrix_norm;        /**< ||A||_F used for normalization    */
    bool        passed;             /**< All residuals below threshold?    */
    double      threshold;          /**< Threshold used for pass/fail      */
} hala_residual_audit_t;

/** Compute residual audit for an eigendecomposition.
 *  A: original matrix, eig_re/eig_im: eigenvalues, V: eigenvectors.
 *  threshold: pass/fail threshold (0 = use default n*eps*||A||). */
HALA_EXPORT hala_residual_audit_t hala_residual_audit_compute(
    const hala_dense_desc_t* A,
    const double* eig_re,
    const double* eig_im,
    const hala_dense_desc_t* V,
    int32_t n_eig,
    double threshold);

/** Free residual audit resources. */
HALA_EXPORT void hala_residual_audit_free(hala_residual_audit_t* audit);

/** Print residual audit summary. */
HALA_EXPORT void hala_residual_audit_fprint(const hala_residual_audit_t* audit);

/* ════════════════════════════════════════════════════════════════════
 *  5. High-Level Eigenvalue Analysis API
 *
 *  Combines decomposition + governance objects into a single call.
 * ════════════════════════════════════════════════════════════════════ */

/** Full eigenvalue analysis with all governance objects. */
HALA_EXPORT hala_spectral_object_t hala_eigen_analyze(
    const hala_dense_desc_t* A,
    const hala_workspace_t* ws);

#ifdef __cplusplus
}
#endif

#endif /* HALA_EIGEN_GOVERNANCE_H */
