/**
 * hala_sparse_linalg.h - Sparse Linear Algebra & Preconditioner Governance
 *
 * Document: HaLa-PLAN-02, Topic 08
 * Frozen assets: sparse storage contract, reordering strategy,
 *                preconditioner family, iteration log, convergence diagnostic.
 *
 * Direct methods, iterative methods, preconditioners and sparse I/O
 * semantics are unified here.  No FEM, CFD, graph or EM direction
 * may maintain an independent sparse solver main interface.
 *
 * Upstream: sparse containers, task scheduler, numeric core
 * Downstream: directions 04,16,17,18,19,23,27
 */
#ifndef HALA_SPARSE_LINALG_H
#define HALA_SPARSE_LINALG_H

#include "hala_platform.h"
#include "hala_container.h"
#include "hala_runtime.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ════════════════════════════════════════════════════════════════════
 *  1. Sparse Storage Contract
 *
 *  Rules that all sparse matrices must obey for interoperability.
 * ════════════════════════════════════════════════════════════════════ */

/** Sparse matrix sort order. */
typedef enum {
    HALA_SPARSE_UNSORTED   = 0,
    HALA_SPARSE_ROW_SORTED = 1,  /**< Within each row, cols ascending  */
    HALA_SPARSE_COL_SORTED = 2,  /**< Within each col, rows ascending  */
    HALA_SPARSE_FULL_SORTED= 3,  /**< Globally sorted (COO)            */
} hala_sparse_sort_t;

/** Sparse storage contract: metadata about a sparse matrix. */
typedef struct {
    hala_sparse_format_t format;
    hala_sparse_sort_t   sort_order;
    bool                 has_duplicates;
    bool                 is_symmetric;     /**< Only lower/upper stored   */
    bool                 is_pattern_only;  /**< No values, just structure */
    hala_scalar_type_t   index_type;       /**< IDX32 or IDX64            */
    hala_scalar_type_t   value_type;
    int64_t              nrows, ncols, nnz;
} hala_sparse_contract_t;

/** Validate a sparse matrix against its contract. */
HALA_EXPORT hala_status_t hala_sparse_validate_contract(
    const hala_sparse_desc_t*     desc,
    const hala_sparse_contract_t* contract);

/** Sort a COO/CSR/CSC matrix in-place. */
HALA_EXPORT hala_status_t hala_sparse_sort(
    hala_sparse_desc_t* desc,
    hala_sparse_sort_t  target_order);

/** Remove duplicate entries (sum values). */
HALA_EXPORT hala_status_t hala_sparse_sum_duplicates(
    hala_sparse_desc_t* desc);

/** Convert between sparse formats. Caller provides output buffers. */
HALA_EXPORT hala_status_t hala_sparse_convert(
    const hala_sparse_desc_t* src,
    hala_sparse_desc_t*       dst,
    hala_sparse_format_t      target_format);

/* ════════════════════════════════════════════════════════════════════
 *  2. Reordering Strategy
 *
 *  Fill-reducing and bandwidth-reducing permutations for
 *  direct and iterative solvers.
 * ════════════════════════════════════════════════════════════════════ */

/** Reordering algorithms. */
typedef enum {
    HALA_REORDER_NONE    = 0,
    HALA_REORDER_RCM     = 1,  /**< Reverse Cuthill-McKee              */
    HALA_REORDER_AMD     = 2,  /**< Approximate Minimum Degree         */
    HALA_REORDER_METIS   = 3,  /**< Nested dissection (self-impl)      */
    HALA_REORDER_COLAMD  = 4,  /**< Column AMD                         */
    HALA_REORDER_SCOTCH  = 5,  /**< Graph partitioning                 */
    HALA_REORDER_AUTO    = 6,  /**< Let solver choose                  */
} hala_reorder_algo_t;

/** Reordering result. */
typedef struct {
    int32_t*            perm;       /**< Permutation vector (owned)     */
    int32_t*            iperm;      /**< Inverse permutation (owned)    */
    int64_t             n;          /**< Size of permutation            */
    hala_reorder_algo_t algo_used;
    double              bandwidth_before;
    double              bandwidth_after;
    int64_t             fill_estimate;  /**< Estimated fill-in for LU   */
} hala_reorder_result_t;

/** Compute a fill-reducing ordering. */
HALA_EXPORT hala_reorder_result_t hala_sparse_reorder(
    const hala_sparse_desc_t* A,
    hala_reorder_algo_t       algo);

/** Free reordering result. */
HALA_EXPORT void hala_reorder_result_free(hala_reorder_result_t* r);

/** Apply permutation to a sparse matrix. */
HALA_EXPORT hala_status_t hala_sparse_permute(
    const hala_sparse_desc_t* A,
    const int32_t*            perm,
    hala_sparse_desc_t*       PA);

/* ════════════════════════════════════════════════════════════════════
 *  3. Preconditioner Family
 * ════════════════════════════════════════════════════════════════════ */

/** Preconditioner types. */
typedef enum {
    HALA_PRECOND_NONE     = 0,
    HALA_PRECOND_JACOBI   = 1,  /**< Diagonal scaling                  */
    HALA_PRECOND_SSOR     = 2,  /**< Symmetric SOR                     */
    HALA_PRECOND_ILU0     = 3,  /**< Incomplete LU, zero fill          */
    HALA_PRECOND_ILUT     = 4,  /**< Incomplete LU with threshold      */
    HALA_PRECOND_IC0      = 5,  /**< Incomplete Cholesky, zero fill    */
    HALA_PRECOND_AMG      = 6,  /**< Algebraic multigrid               */
    HALA_PRECOND_SPAI     = 7,  /**< Sparse approximate inverse        */
    HALA_PRECOND_USER     = 8,  /**< User-provided                     */
} hala_precond_type_t;

/** Preconditioner configuration. */
typedef struct {
    hala_precond_type_t type;
    double              drop_tol;       /**< For ILUT: drop tolerance   */
    int32_t             fill_level;     /**< For ILU(k): fill level     */
    double              omega;          /**< For SSOR: relaxation param */
    int32_t             amg_levels;     /**< For AMG: max levels        */
    int32_t             amg_smoother_iters; /**< Smoother iterations    */
} hala_precond_config_t;

/** Default preconditioner config. */
HALA_EXPORT hala_precond_config_t hala_precond_config_default(
    hala_precond_type_t type);

/** Opaque preconditioner handle. */
typedef struct hala_precond hala_precond_t;

/** User-provided preconditioner: solve M*z = r. */
typedef hala_status_t (*hala_precond_apply_fn)(
    const void* precond_data,
    const double* r, double* z, int64_t n);

/** Build a preconditioner from a sparse matrix. */
HALA_EXPORT hala_precond_t* hala_precond_create(
    const hala_sparse_desc_t*  A,
    const hala_precond_config_t* config);

/** Create a user-defined preconditioner. */
HALA_EXPORT hala_precond_t* hala_precond_create_user(
    hala_precond_apply_fn apply_fn,
    void*                 user_data,
    int64_t               n);

/** Destroy a preconditioner. */
HALA_EXPORT void hala_precond_destroy(hala_precond_t* pc);

/** Apply preconditioner: solve M*z = r. */
HALA_EXPORT hala_status_t hala_precond_apply(
    const hala_precond_t* pc,
    const double*         r,
    double*               z,
    int64_t               n);

/** Get preconditioner type. */
HALA_EXPORT hala_precond_type_t hala_precond_get_type(
    const hala_precond_t* pc);

/** Get preconditioner name. */
HALA_EXPORT const char* hala_precond_type_name(hala_precond_type_t type);

/* ════════════════════════════════════════════════════════════════════
 *  4. Iteration Log
 *
 *  Records the convergence history of iterative solvers.
 * ════════════════════════════════════════════════════════════════════ */

#define HALA_ITER_LOG_MAX 10000

/** Single iteration record. */
typedef struct {
    int32_t iteration;
    double  residual_norm;
    double  relative_residual;
    double  elapsed_us;         /**< Microseconds since solver start   */
} hala_iter_record_t;

/** Iteration log. */
typedef struct {
    hala_iter_record_t* records;
    int32_t             count;
    int32_t             capacity;
    int64_t             start_time_us;
} hala_iter_log_t;

/** Create an iteration log. */
HALA_EXPORT hala_iter_log_t* hala_iter_log_create(int32_t capacity);

/** Destroy an iteration log. */
HALA_EXPORT void hala_iter_log_destroy(hala_iter_log_t* log);

/** Append an iteration record. */
HALA_EXPORT void hala_iter_log_append(
    hala_iter_log_t* log,
    int32_t          iteration,
    double           residual_norm,
    double           relative_residual);

/** Get record by index. */
HALA_EXPORT const hala_iter_record_t* hala_iter_log_get(
    const hala_iter_log_t* log, int32_t index);

/** Print iteration log to stderr. */
HALA_EXPORT void hala_iter_log_fprint(const hala_iter_log_t* log);

/** Clear the log. */
HALA_EXPORT void hala_iter_log_clear(hala_iter_log_t* log);

/* ════════════════════════════════════════════════════════════════════
 *  5. Convergence Diagnostic
 *
 *  Analyzes solver convergence behavior and provides actionable
 *  diagnostics when convergence fails.
 * ════════════════════════════════════════════════════════════════════ */

/** Convergence status. */
typedef enum {
    HALA_CONV_CONVERGED    = 0,
    HALA_CONV_MAX_ITER     = 1,  /**< Hit iteration limit              */
    HALA_CONV_STAGNATED    = 2,  /**< Residual stopped decreasing      */
    HALA_CONV_DIVERGED     = 3,  /**< Residual growing                 */
    HALA_CONV_BREAKDOWN    = 4,  /**< Numerical breakdown (e.g. div/0) */
    HALA_CONV_CANCELLED    = 5,  /**< Cancelled via token              */
} hala_conv_status_t;

/** Convergence diagnostic report. */
typedef struct {
    hala_conv_status_t  status;
    int32_t             iterations;
    double              final_residual;
    double              final_relative;
    double              convergence_rate;  /**< Avg reduction per iter   */
    double              elapsed_us;
    const char*         solver_name;
    const char*         precond_name;
    char                diagnosis[256];    /**< Human-readable diagnosis */
} hala_conv_diagnostic_t;

/** Analyze convergence from an iteration log. */
HALA_EXPORT hala_conv_diagnostic_t hala_conv_analyze(
    const hala_iter_log_t* log,
    double                 tol,
    int32_t                max_iter,
    const char*            solver_name,
    const char*            precond_name);

/** Print convergence diagnostic. */
HALA_EXPORT void hala_conv_diagnostic_fprint(
    const hala_conv_diagnostic_t* diag);

/** Get convergence status name. */
HALA_EXPORT const char* hala_conv_status_name(hala_conv_status_t status);

/* ════════════════════════════════════════════════════════════════════
 *  6. Iterative Solvers (governance-aware)
 * ════════════════════════════════════════════════════════════════════ */

/** Iterative solver types. */
typedef enum {
    HALA_SOLVER_CG       = 0,  /**< Conjugate Gradient (SPD)          */
    HALA_SOLVER_BICGSTAB = 1,  /**< BiCGSTAB (general)                */
    HALA_SOLVER_GMRES    = 2,  /**< GMRES(m) (general)                */
    HALA_SOLVER_MINRES   = 3,  /**< MINRES (symmetric)                */
    HALA_SOLVER_QMR      = 4,  /**< Quasi-Minimal Residual            */
    HALA_SOLVER_TFQMR    = 5,  /**< Transpose-Free QMR                */
    HALA_SOLVER_CGS      = 6,  /**< Conjugate Gradient Squared        */
    HALA_SOLVER_LSQR     = 7,  /**< Least-squares via bidiag          */
    HALA_SOLVER_LSMR     = 8,  /**< Least-squares minimal residual    */
} hala_iter_solver_t;

/** Iterative solver configuration. */
typedef struct {
    hala_iter_solver_t  solver;
    double              atol;           /**< Absolute tolerance         */
    double              rtol;           /**< Relative tolerance         */
    int32_t             max_iter;
    int32_t             gmres_restart;  /**< GMRES restart parameter    */
    bool                log_convergence;/**< Record iteration history   */
} hala_iter_config_t;

/** Default iterative solver config. */
HALA_EXPORT hala_iter_config_t hala_iter_config_default(
    hala_iter_solver_t solver);

/** Iterative solver result. */
typedef struct {
    hala_conv_diagnostic_t diagnostic;
    hala_iter_log_t*       log;         /**< Owned if log_convergence   */
    double*                solution;    /**< Owned solution vector      */
    int64_t                n;
} hala_iter_result_t;

/** Free iterative solver result. */
HALA_EXPORT void hala_iter_result_free(hala_iter_result_t* r);

/**
 * Solve Ax = b iteratively.
 * A: sparse matrix descriptor
 * b: right-hand side (dense, length n)
 * x0: initial guess (NULL for zero)
 * pc: preconditioner (NULL for none)
 */
HALA_EXPORT hala_iter_result_t hala_sparse_solve_iter(
    const hala_sparse_desc_t* A,
    const double*             b,
    const double*             x0,
    const hala_precond_t*     pc,
    const hala_iter_config_t* config);

/** SpMV: y = alpha * A * x + beta * y. */
HALA_EXPORT hala_status_t hala_sparse_spmv(
    const hala_sparse_desc_t* A,
    double                    alpha,
    const double*             x,
    double                    beta,
    double*                   y);

/** Get solver name string. */
HALA_EXPORT const char* hala_iter_solver_name(hala_iter_solver_t solver);

#ifdef __cplusplus
}
#endif

#endif /* HALA_SPARSE_LINALG_H */
