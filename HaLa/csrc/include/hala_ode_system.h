/**
 * hala_ode_system.h - Unified ODE dynamical system framework
 *
 * Provides a complete type system and API for defining, configuring,
 * solving, and analyzing ordinary differential equations, differential-
 * algebraic equations (DAE), delay differential equations (DDE),
 * stochastic differential equations (SDE), and Hamiltonian systems.
 */
#ifndef HALA_ODE_SYSTEM_H
#define HALA_ODE_SYSTEM_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Constants ─────────────────────────────────────────────────── */
#define HALA_ODE_MAX_EVENTS      64
#define HALA_ODE_MAX_VARS        100000
#define HALA_ODE_EVENT_SNAP_DIM  64      /* Max vars captured per event record */
#define HALA_ODE_MAX_NAME        128
#define HALA_ODE_MAX_TAG         64
#define HALA_ODE_MAX_MSG         256
#define HALA_ODE_SYSTEM_OBJECT_SCHEMA_VERSION 1

/* ── System type enumeration ───────────────────────────────────── */
typedef enum {
    HALA_ODE_EXPLICIT     = 0,   /* dy/dt = f(t, y)                */
    HALA_ODE_IMPLICIT     = 1,   /* F(t, y, y') = 0                */
    HALA_ODE_DAE_INDEX1   = 2,   /* M(t)*y' = f(t, y), index-1     */
    HALA_ODE_DAE_INDEX2   = 3,   /* index-2 DAE                    */
    HALA_ODE_DAE_INDEX3   = 4,   /* index-3 DAE                    */
    HALA_ODE_DDE          = 5,   /* delay differential equation     */
    HALA_ODE_SDE          = 6,   /* stochastic differential eq.     */
    HALA_ODE_HAMILTONIAN  = 7,   /* symplectic / Hamiltonian        */
    HALA_ODE_HYBRID       = 8    /* hybrid continuous-discrete      */
} hala_ode_system_type_t;

/* ── Solver type enumeration ───────────────────────────────────── */
typedef enum {
    HALA_SOLVER_RK4        = 0,  /* Classic Runge-Kutta 4           */
    HALA_SOLVER_DOPRI5     = 1,  /* Dormand-Prince 5(4)             */
    HALA_SOLVER_DOPRI853   = 2,  /* Dormand-Prince 8(5,3)           */
    HALA_SOLVER_VERNER65   = 3,  /* Verner 6(5) efficient           */
    HALA_SOLVER_BDF        = 4,  /* BDF (stiff)                     */
    HALA_SOLVER_RADAU      = 5,  /* Radau IIA (stiff, DAE)          */
    HALA_SOLVER_SDIRK      = 6,  /* Singly-diag implicit RK         */
    HALA_SOLVER_ROSENBROCK = 7,  /* Rosenbrock (mildly stiff)       */
    HALA_SOLVER_ADAMS      = 8,  /* Adams-Bashforth-Moulton         */
    HALA_SOLVER_AUTO       = 9   /* Auto-select based on system     */
} hala_ode_solver_type_t;

typedef struct {
    hala_ode_solver_type_t solver;
    const char*            name;
    int32_t                order;
    int32_t                embedded_order;
    bool                   adaptive;
    bool                   implicit;
    bool                   supports_events;
    bool                   supports_dense_output;
    bool                   supports_stiff;
    bool                   supports_dae;
} hala_ode_stepper_asset_t;

/* ── Solution status enumeration ───────────────────────────────── */
typedef enum {
    HALA_ODE_SUCCESS        =  0,
    HALA_ODE_MAX_STEPS      = -1,  /* Max step count exceeded       */
    HALA_ODE_STIFF_DETECTED = -2,  /* Stiffness detected            */
    HALA_ODE_SINGULAR       = -3,  /* Singular Jacobian / matrix    */
    HALA_ODE_EVENT_TERMINAL = -4,  /* Terminal event triggered       */
    HALA_ODE_DIVERGED       = -5,  /* Solution diverged             */
    HALA_ODE_INVALID_INPUT  = -6   /* Bad input parameters          */
} hala_ode_sol_status_t;

/* ── Function pointer types ────────────────────────────────────── */

/** Right-hand side: dy/dt = f(t, y, dydt, n, ctx) */
typedef void (*hala_ode_rhs_fn)(
    double t, const double* y, double* dydt, int64_t n, void* ctx);

/** Jacobian: J[i*n+j] = df_i/dy_j, dense row-major */
typedef void (*hala_ode_jac_fn)(
    double t, const double* y, double* jac, int64_t n, void* ctx);

/** Mass matrix: M[i*n+j], dense row-major */
typedef void (*hala_ode_mass_fn)(
    double t, double* mass, int64_t n, void* ctx);

/** Diagonal diffusion term for SDE: sigma_i(t, y). */
typedef void (*hala_ode_diffusion_fn)(
    double t, const double* y, double* diffusion, int64_t n, void* ctx);

/** Event function: g(t, y) — zero-crossing triggers event */
typedef double (*hala_ode_event_fn)(
    double t, const double* y, int64_t n, void* ctx);

typedef struct hala_ode_event_hook hala_ode_event_hook_t;
typedef struct hala_ode_event_detector hala_ode_event_detector_t;

/* ── Sparsity pattern descriptor ───────────────────────────────── */
typedef struct {
    int64_t  nnz;           /* Number of non-zeros                  */
    int64_t* row_idx;       /* Row indices    [nnz]                 */
    int64_t* col_idx;       /* Column indices [nnz]                 */
} hala_ode_sparsity_t;

/* ══════════════════════════════════════════════════════════════════
 * 1. ODE System Definition
 * ══════════════════════════════════════════════════════════════════ */
typedef struct {
    int64_t                 n_vars;         /* System dimension              */
    hala_ode_rhs_fn         rhs;            /* dy/dt = f(t, y)               */
    hala_ode_jac_fn         jacobian;       /* Optional: df/dy               */
    hala_ode_mass_fn        mass;           /* Optional: M(t) for DAE        */
    hala_ode_diffusion_fn   diffusion;      /* Optional: sigma(t, y) for SDE */
    hala_ode_event_fn*      events;         /* Event function array           */
    int32_t                 n_events;       /* Number of event functions      */
    void*                   user_ctx;       /* User context pointer           */
    char                    name[HALA_ODE_MAX_NAME];
    hala_ode_system_type_t  type;           /* System classification          */
    double*                 params;         /* Parameter vector               */
    int32_t                 n_params;       /* Number of parameters           */
    bool                    is_autonomous;  /* true if f independent of t     */
    hala_ode_sparsity_t*    sparsity_pattern; /* Optional Jacobian sparsity  */
} hala_ode_system_t;

/* ══════════════════════════════════════════════════════════════════
 * 2. Initial Conditions
 * ══════════════════════════════════════════════════════════════════ */
typedef struct {
    double   t0;                            /* Initial time                  */
    double*  y0;                            /* Initial state [n_vars]        */
    double*  yp0;                           /* Initial derivatives [n_vars]  */
    bool*    algebraic_mask;                /* true = algebraic variable     */
    bool     is_consistent;                 /* IC consistency verified?      */
    char     source_tag[HALA_ODE_MAX_TAG];  /* Origin label                  */
    int64_t  n_vars;                        /* Dimension (for validation)    */
} hala_ode_ic_t;

typedef struct {
    double        t0;                            /* Initialization time         */
    int64_t       n_vars;                        /* Dimension                    */
    int64_t       n_algebraic_vars;              /* Count of algebraic vars      */
    int64_t       first_algebraic_violation_index; /* -1 if none                 */
    double        tolerance;                     /* Validation threshold         */
    double        max_abs_residual;              /* max_i |r_i|                  */
    double        algebraic_max_abs_residual;    /* max algebraic |r_i|          */
    double        rms_residual;                  /* sqrt(sum(r_i^2)/n)           */
    bool          has_mass_matrix;               /* true if record used M(t)     */
    bool          has_user_jacobian;             /* Whether J was user supplied  */
    bool          is_consistent;                 /* true if no algebraic violation */
    hala_array_t* y0_snapshot;                   /* [n_vars]                     */
    hala_array_t* yp0_snapshot;                  /* [n_vars]                     */
    hala_array_t* algebraic_mask_snapshot;       /* [n_vars] uint8               */
    hala_array_t* residual_vector;               /* [n_vars]                     */
    char          source_tag[HALA_ODE_MAX_TAG];  /* Origin label                 */
    char          system_name[HALA_ODE_MAX_NAME];
    char          version_tag[HALA_ODE_MAX_TAG];
} hala_ode_consistent_initialization_record_t;

typedef struct {
    hala_array_t* residual_vector;               /* Residual r = f - M y'       */
    int64_t       n_vars;                        /* Dimension                    */
    int64_t       n_algebraic_vars;              /* Count of algebraic vars      */
    int64_t       max_residual_index;            /* argmax_i |r_i|               */
    int64_t       first_algebraic_violation_index; /* first algebraic |r_i| > tol */
    double        max_abs_residual;              /* max_i |r_i|                  */
    double        rms_residual;                  /* sqrt(sum(r_i^2)/n)           */
    double        algebraic_max_abs_residual;    /* max algebraic |r_i|          */
    double        tolerance;                     /* Consistency threshold        */
    bool          has_mass_matrix;               /* true if report used M(t)     */
    bool          is_consistent;                 /* true if no algebraic violation */
} hala_ode_constraint_residual_report_t;

typedef struct {
    hala_ode_system_type_t system_type;          /* System classification        */
    int32_t                declared_index;       /* Index encoded by system type */
    int32_t                estimated_index;      /* Conservative runtime index   */
    int64_t                n_vars;               /* Dimension                    */
    int64_t                n_algebraic_vars;     /* Count of algebraic vars      */
    bool                   has_mass_matrix;      /* Whether system carries M(t)  */
    bool                   has_user_jacobian;    /* Whether J was user supplied  */
    bool                   has_algebraic_variables; /* algebraic mask contains true */
    bool                   requires_consistent_initialization;
    bool                   uses_descriptor_form; /* mass-matrix driven path      */
    char                   classification_basis[HALA_ODE_MAX_TAG];
    char                   system_name[HALA_ODE_MAX_NAME];
    char                   version_tag[HALA_ODE_MAX_TAG];
} hala_ode_index_determination_card_t;

typedef struct {
    hala_array_t* event_times;                   /* [n_events]                   */
    hala_array_t* event_indices;                 /* [n_events] int32             */
    hala_array_t* event_directions;              /* [n_events] int32             */
    hala_array_t* terminal_flags;                /* [n_events] uint8             */
    hala_array_t* state_before;                  /* [n_events, n_vars]           */
    hala_array_t* state_at_event;                /* [n_events, n_vars]           */
    hala_array_t* state_after;                   /* [n_events, n_vars]           */
    int32_t       n_events;                      /* Number of event records      */
    int32_t       terminal_event_count;          /* Number of terminal events    */
    int64_t       n_vars;                        /* State dimension              */
    int32_t       first_terminal_index;          /* First terminal event index   */
    double        first_event_time;              /* Earliest event time          */
    double        last_event_time;               /* Latest event time            */
    bool          has_terminal_event;            /* Whether any event is terminal */
} hala_ode_event_audit_report_t;

typedef struct {
    hala_array_t* event_times;                   /* [n_events]                   */
    hala_array_t* event_indices;                 /* [n_events] int32             */
    hala_array_t* event_directions;              /* [n_events] int32             */
    hala_array_t* terminal_flags;                /* [n_events] uint8             */
    hala_array_t* bracket_t_left;                /* [n_events]                   */
    hala_array_t* bracket_t_right;               /* [n_events]                   */
    hala_array_t* bracket_g_left;                /* [n_events]                   */
    hala_array_t* bracket_g_right;               /* [n_events]                   */
    hala_array_t* root_residuals;                /* [n_events]                   */
    hala_array_t* locate_iterations;             /* [n_events] int32             */
    hala_array_t* locate_tolerances;             /* [n_events]                   */
    hala_array_t* locate_methods;                /* [n_events] int32             */
    hala_array_t* converged_flags;               /* [n_events] uint8             */
    int32_t       n_records;                     /* Number of root-location records */
    int32_t       terminal_record_count;         /* Number of terminal roots     */
    int32_t       converged_record_count;        /* Number of converged roots    */
    int32_t       first_terminal_index;          /* First terminal root index    */
    int32_t       max_locate_iterations;         /* Brent iteration ceiling      */
    double        first_event_time;              /* Earliest root time           */
    double        last_event_time;               /* Latest root time             */
    bool          has_terminal_event;            /* Whether any root is terminal */
    bool          all_records_converged;         /* Whether every root converged */
    char          interpolation_mode[HALA_ODE_MAX_TAG];
    char          system_name[HALA_ODE_MAX_NAME];
    char          version_tag[HALA_ODE_MAX_TAG];
} hala_ode_root_location_record_t;

typedef struct {
    hala_array_t* event_times;                   /* [n_events]                   */
    hala_array_t* event_indices;                 /* [n_events] int32             */
    hala_array_t* event_directions;              /* [n_events] int32             */
    hala_array_t* terminal_flags;                /* [n_events] uint8             */
    hala_array_t* state_before;                  /* [n_events, n_vars]           */
    hala_array_t* state_at_event;                /* [n_events, n_vars]           */
    hala_array_t* state_after;                   /* [n_events, n_vars]           */
    int32_t       n_events;                      /* Number of jump snapshots     */
    int64_t       n_vars;                        /* State dimension              */
    int32_t       first_terminal_index;          /* First terminal event index   */
    double        first_event_time;              /* Earliest jump time           */
    double        last_event_time;               /* Latest jump time             */
    bool          has_terminal_event;            /* Whether any jump is terminal */
    char          system_name[HALA_ODE_MAX_NAME];
    char          version_tag[HALA_ODE_MAX_TAG];
} hala_ode_jump_state_package_t;

typedef struct {
    hala_ode_solver_type_t solver;               /* Resolved solver               */
    int64_t                n_newton_iter;        /* Total Newton iterations       */
    int64_t                n_jac_eval;           /* Jacobian evaluations          */
    int64_t                n_lu_decomp;          /* Linear factorizations         */
    int64_t                n_accepted_steps;     /* Accepted steps                */
    int64_t                n_rejected_steps;     /* Rejected steps                */
    int32_t                max_newton_iter;      /* Configured Newton ceiling     */
    double                 newton_tol;           /* Configured Newton tolerance   */
    double                 avg_newton_iter_per_step; /* Newton iters / step attempt */
    double                 avg_jacobian_eval_per_step; /* Jacobian eval / step attempt */
    bool                   implicit_solver;      /* Whether resolved solver is implicit */
    bool                   has_user_jacobian;    /* User supplied Jacobian        */
    bool                   uses_fd_jacobian;     /* Runtime finite-difference Jacobian */
    bool                   converged;            /* Success or terminal event     */
} hala_ode_nonlinear_solve_log_t;

typedef struct {
    hala_ode_solver_type_t solver;               /* Resolved solver               */
    int64_t                n_jac_eval;           /* Jacobian evaluations          */
    int64_t                n_lu_decomp;          /* Linear factorizations         */
    int64_t                n_accepted_steps;     /* Accepted steps                */
    int64_t                n_rejected_steps;     /* Rejected steps                */
    int64_t                n_reused_linearizations; /* LU - Jacobian refreshes    */
    double                 jacobian_refresh_ratio;   /* Jacobian eval / step attempt */
    double                 jacobian_reuse_ratio;     /* Reused linearizations / LU */
    bool                   implicit_solver;      /* Whether resolved solver is implicit */
    bool                   has_user_jacobian;    /* User supplied Jacobian        */
    bool                   uses_fd_jacobian;     /* Runtime finite-difference Jacobian */
} hala_ode_jacobian_reuse_record_t;

typedef struct {
    hala_ode_solver_type_t solver;               /* Resolved solver               */
    hala_ode_system_type_t system_type;          /* System classification         */
    int64_t                n_vars;               /* State dimension               */
    int64_t                n_accepted_steps;     /* Accepted steps                */
    int64_t                n_rejected_steps;     /* Rejected steps                */
    int64_t                n_newton_iter;        /* Total Newton iterations       */
    int64_t                n_jac_eval;           /* Jacobian evaluations          */
    int64_t                n_lu_decomp;          /* Linear factorizations         */
    double                 t_start;              /* First archived time           */
    double                 t_end;                /* Last archived time            */
    double                 min_step_size;        /* Minimum positive step size    */
    double                 max_step_size;        /* Maximum positive step size    */
    double                 avg_step_size;        /* Mean positive step size       */
    double                 step_span_ratio;      /* max_step_size / min_step_size */
    double                 rejection_ratio;      /* Rejected / attempted steps    */
    double                 avg_newton_iter_per_step; /* Newton iters / step attempt */
    double                 jacobian_refresh_ratio;   /* Jacobian eval / step attempt */
    double                 jacobian_reuse_ratio;     /* Reused linearizations / LU  */
    bool                   implicit_solver;      /* Whether resolved solver is implicit */
    bool                   stiff_capable_solver; /* Whether solver is marked stiff-capable */
    bool                   has_mass_matrix;      /* Whether system carries M(t)   */
    bool                   has_user_jacobian;    /* User supplied Jacobian        */
    bool                   uses_fd_jacobian;     /* Runtime finite-difference Jacobian */
    bool                   stiff_workflow_active;/* Implicit/stiff workflow engaged */
    bool                   experienced_step_rejections; /* Any rejected steps       */
    char                   system_name[HALA_ODE_MAX_NAME];
    char                   stepper_name[HALA_ODE_MAX_NAME];
    char                   version_tag[HALA_ODE_MAX_TAG];
} hala_ode_stiffness_diagnostic_card_t;

typedef struct {
    hala_ode_solver_type_t solver;               /* Resolved solver               */
    hala_ode_system_type_t system_type;          /* System classification         */
    int64_t                n_vars;               /* State dimension               */
    int64_t                n_step_records;       /* Number of archived states     */
    int64_t                n_dense_segments;     /* Dense-output segment count    */
    int64_t                n_error_records;      /* Error estimate entry count    */
    int64_t                n_accepted_steps;     /* Accepted steps                */
    int64_t                n_rejected_steps;     /* Rejected steps                */
    int64_t                checkpoint_interval;  /* Configured checkpoint spacing */
    int64_t                planned_checkpoint_count; /* floor(accepted / interval) */
    double                 t_start;              /* First archived time           */
    double                 t_end;                /* Last archived time            */
    double                 min_step_size;        /* Minimum positive step size    */
    double                 max_step_size;        /* Maximum positive step size    */
    double                 avg_step_size;        /* Mean positive step size       */
    double                 max_error_estimate;   /* Maximum archived error value  */
    double                 avg_error_estimate;   /* Mean archived error value     */
    bool                   implicit_solver;      /* Whether resolved solver is implicit */
    bool                   has_dense_output;     /* Dense coefficients archived   */
    bool                   has_error_estimates;  /* Error estimates archived      */
    bool                   has_step_sizes;       /* Step sizes archived           */
    bool                   checkpointing_enabled;/* checkpoint_interval > 0       */
    hala_array_t*          step_times;           /* [n_steps]                     */
    hala_array_t*          state_samples;        /* [n_steps, n_vars]             */
    hala_array_t*          step_sizes;           /* Optional [n_steps]            */
    hala_array_t*          error_estimates;      /* Optional [n_steps]            */
    hala_array_t*          dense_coeffs;         /* Optional [n_steps-1,n,4]      */
    char                   system_name[HALA_ODE_MAX_NAME];
    char                   stepper_name[HALA_ODE_MAX_NAME];
    char                   version_tag[HALA_ODE_MAX_TAG];
} hala_ode_implicit_step_object_t;

/* ══════════════════════════════════════════════════════════════════
 * 3. Solver Configuration
 * ══════════════════════════════════════════════════════════════════ */
typedef struct {
    hala_ode_solver_type_t  solver;         /* Solver algorithm              */

    /* ── Tolerances ────────────────────────────────────────────── */
    double   rtol;                          /* Scalar relative tolerance     */
    double   atol;                          /* Scalar absolute tolerance     */
    double*  atol_vec;                      /* Per-component atol [n_vars]   */
    double*  rtol_vec;                      /* Per-component rtol [n_vars]   */

    /* ── Step control ──────────────────────────────────────────── */
    int64_t  max_steps;                     /* Maximum number of steps       */
    double   h0;                            /* Initial step size (0=auto)    */
    double   h_min;                         /* Minimum step size             */
    double   h_max;                         /* Maximum step size             */

    /* ── Output control ────────────────────────────────────────── */
    double*  t_eval;                        /* Requested output times        */
    int64_t  n_t_eval;                      /* Length of t_eval              */
    bool     dense_output;                  /* Store dense interpolant?      */

    /* ── Event handling ────────────────────────────────────────── */
    bool     event_terminal[HALA_ODE_MAX_EVENTS];    /* Stop on event?      */
    int32_t  event_direction[HALA_ODE_MAX_EVENTS];   /* -1, 0, +1           */

    /* ── Implicit solver options ───────────────────────────────── */
    int32_t  jac_lower_bw;                  /* Banded Jacobian lower bw      */
    int32_t  jac_upper_bw;                  /* Banded Jacobian upper bw      */
    int32_t  max_newton_iter;               /* Max Newton iterations         */
    double   newton_tol;                    /* Newton convergence tol        */
    bool     use_fd_jacobian;               /* Finite-diff Jacobian?         */
    uint64_t stochastic_seed;               /* Fixed seed for SDE runtime    */

    /* ── Adjoint / checkpointing ───────────────────────────────── */
    int64_t  checkpoint_interval;           /* Steps between checkpoints     */
} hala_ode_config_t;

typedef struct {
    int32_t                schema_version;
    hala_ode_system_type_t system_type;
    hala_ode_solver_type_t solver;
    int64_t                n_vars;
    int32_t                n_events;
    int32_t                n_params;
    int32_t                stepper_order;
    int32_t                stepper_embedded_order;
    int64_t                max_steps;
    double                 rtol;
    double                 atol;
    double                 h0;
    double                 h_min;
    double                 h_max;
    bool                   has_rhs;
    bool                   has_jacobian;
    bool                   has_mass;
    bool                   has_diffusion;
    bool                   has_sparsity;
    bool                   is_autonomous;
    bool                   dense_output;
    bool                   stepper_adaptive;
    bool                   stepper_implicit;
    bool                   stepper_supports_events;
    bool                   stepper_supports_dense_output;
    bool                   stepper_supports_stiff;
    bool                   stepper_supports_dae;
    char                   system_name[HALA_ODE_MAX_NAME];
    char                   stepper_name[HALA_ODE_MAX_NAME];
    char                   version_tag[HALA_ODE_MAX_TAG];
} hala_ode_system_object_t;

typedef struct {
    int64_t       n_vars;
    double        rtol;
    double        atol;
    const double* rtol_vec;
    const double* atol_vec;
    double        last_error_norm;
    double        worst_component_ratio;
    int64_t       worst_component_index;
    double        last_step;
    double        proposed_step;
    double        safety;
    int64_t       accepted_steps;
    int64_t       rejected_steps;
} hala_ode_error_control_record_t;

/* ══════════════════════════════════════════════════════════════════
 * 4. Step Trajectory Record
 * ══════════════════════════════════════════════════════════════════ */
typedef struct {
    hala_array_t*  t_data;          /* Time points [n_steps]                */
    hala_array_t*  y_data;          /* States [n_steps x n_vars]            */
    hala_array_t*  dydt_data;       /* Optional: derivatives [n_steps x n]  */
    hala_array_t*  h_data;          /* Optional: step sizes [n_steps]       */
    hala_array_t*  err_data;        /* Optional: error estimates [n_steps]  */
    int64_t        n_steps;         /* Actual number of stored steps        */
    int64_t        capacity;        /* Allocated capacity                   */
    hala_array_t*  dense_coeffs;    /* Optional: dense output coefficients  */
} hala_ode_trajectory_t;

/* ══════════════════════════════════════════════════════════════════
 * 5. Event Record
 * ══════════════════════════════════════════════════════════════════ */
typedef enum {
    HALA_ODE_EVENT_LOCATE_ENDPOINT = 0,
    HALA_ODE_EVENT_LOCATE_BRENT = 1,
    HALA_ODE_EVENT_LOCATE_MIDPOINT_FALLBACK = 2
} hala_ode_event_locate_method_t;

typedef struct {
    double   t_event;                       /* Time of event                 */
    double   y_event[HALA_ODE_EVENT_SNAP_DIM];
                                            /* State snapshot at event       */
    int64_t  captured_n_vars;               /* Readable state snapshot width */
    double   bracket_t_left;                /* Left time bound used for root */
    double   bracket_t_right;               /* Right time bound used for root */
    double   bracket_g_left;                /* Event value at left bound     */
    double   bracket_g_right;               /* Event value at right bound    */
    double   g_event;                       /* Event value at located root   */
    int32_t  locate_iterations;             /* Root-location iteration count */
    double   locate_tolerance;              /* Root-location tolerance       */
    int32_t  locate_method;                 /* See hala_ode_event_locate_method_t */
    bool     locate_converged;              /* Root location converged       */
    int32_t  event_idx;                     /* Which event function fired    */
    int32_t  direction;                     /* +1 rising, -1 falling         */
    bool     is_terminal;                   /* Did this stop integration?    */
} hala_ode_event_record_t;

typedef hala_status_t (*hala_ode_event_action_fn)(
    const hala_ode_event_record_t* record, int64_t n_vars, void* user_ctx);

struct hala_ode_event_hook {
    hala_ode_event_fn        evaluate;
    hala_ode_event_action_fn on_trigger;
    void*                    user_ctx;
    char                     name[HALA_ODE_MAX_NAME];
    int32_t                  direction;
    bool                     terminal;
    bool                     enabled;
};

/* ══════════════════════════════════════════════════════════════════
 * 6. Solver Statistics
 * ══════════════════════════════════════════════════════════════════ */
typedef struct {
    int64_t  n_rhs_eval;            /* RHS function evaluations             */
    int64_t  n_jac_eval;            /* Jacobian evaluations                 */
    int64_t  n_lu_decomp;           /* LU decompositions                    */
    int64_t  n_accepted;            /* Accepted steps                       */
    int64_t  n_rejected;            /* Rejected steps                       */
    int64_t  n_event_detect;        /* Event detection calls                */
    int64_t  n_newton_iter;         /* Total Newton iterations              */
    double   wall_time_ms;          /* Wall-clock time in milliseconds      */
    int64_t  peak_memory_bytes;     /* Peak memory usage                    */
} hala_ode_stats_t;

/* ══════════════════════════════════════════════════════════════════
 * 7. Unified Solution Archive
 * ══════════════════════════════════════════════════════════════════ */
typedef struct {
    hala_ode_sol_status_t       status;         /* Solve outcome             */
    hala_ode_trajectory_t       trajectory;     /* Full trajectory           */
    hala_ode_event_record_t*    events;         /* Detected events array     */
    int32_t                     n_events_found; /* Number of events found    */
    hala_ode_stats_t            stats;          /* Solver statistics          */
    hala_ode_solver_type_t      resolved_solver;/* Actual runtime dispatch    */
    char                        message[HALA_ODE_MAX_MSG];
    const hala_ode_system_t*    system;         /* Back-reference to system  */
    const hala_ode_config_t*    config;         /* Back-reference to config  */
} hala_ode_solution_t;

/* ══════════════════════════════════════════════════════════════════
 * 8. API Functions
 * ══════════════════════════════════════════════════════════════════ */

/* ── System lifecycle ──────────────────────────────────────────── */

HALA_EXPORT int32_t hala_ode_stepper_asset_count(void);
HALA_EXPORT const hala_ode_stepper_asset_t* hala_ode_stepper_asset_at(int32_t index);
HALA_EXPORT const hala_ode_stepper_asset_t* hala_ode_stepper_asset_for_solver(
    hala_ode_solver_type_t solver);
HALA_EXPORT hala_status_t hala_ode_system_object_init(
    hala_ode_system_object_t* obj,
    const hala_ode_system_t*  sys,
    const hala_ode_config_t*  cfg);
HALA_EXPORT hala_status_t hala_ode_system_object_validate(
    const hala_ode_system_object_t* obj);

HALA_EXPORT hala_status_t hala_ode_event_hook_init(
    hala_ode_event_hook_t*   hook,
    const char*              name,
    hala_ode_event_fn        evaluate,
    hala_ode_event_action_fn on_trigger,
    void*                    user_ctx,
    int32_t                  direction,
    bool                     terminal);
HALA_EXPORT hala_status_t hala_ode_event_hook_fire(
    const hala_ode_event_hook_t*   hook,
    const hala_ode_event_record_t* record,
    int64_t                        n_vars);
HALA_EXPORT hala_status_t hala_ode_system_bind_event_hooks(
    hala_ode_system_t*           sys,
    const hala_ode_event_hook_t* hooks,
    int32_t                      n_hooks);
HALA_EXPORT void hala_ode_system_clear_bound_event_hooks(
    hala_ode_system_t* sys);
HALA_EXPORT const hala_ode_event_hook_t* hala_ode_system_bound_event_hooks(
    const hala_ode_system_t* sys,
    int32_t*                 n_hooks);
HALA_EXPORT hala_status_t hala_ode_system_fire_bound_event_hooks(
    const hala_ode_system_t*        sys,
    const hala_ode_event_record_t*  records,
    int32_t                         n_records,
    int64_t                         n_vars);
HALA_EXPORT hala_status_t hala_ode_event_hooks_apply_config(
    const hala_ode_event_hook_t* hooks,
    int32_t                      n_hooks,
    hala_ode_config_t*           cfg);
HALA_EXPORT hala_ode_event_detector_t* hala_ode_event_detector_create(
    const hala_ode_system_t* sys,
    const hala_ode_config_t* cfg);
HALA_EXPORT void hala_ode_event_detector_destroy(hala_ode_event_detector_t* det);
HALA_EXPORT hala_status_t hala_ode_event_detector_init(
    hala_ode_event_detector_t* det,
    double                     t0,
    const double*              y0);
HALA_EXPORT bool hala_ode_event_detector_check(
    hala_ode_event_detector_t* det,
    double                     t_prev,
    const double*              y_prev,
    double                     t_curr,
    const double*              y_curr);
HALA_EXPORT void hala_ode_event_detector_update(hala_ode_event_detector_t* det);
HALA_EXPORT int32_t hala_ode_event_detector_num_records(
    const hala_ode_event_detector_t* det);
HALA_EXPORT const hala_ode_event_record_t* hala_ode_event_detector_get_records(
    const hala_ode_event_detector_t* det);
HALA_EXPORT int32_t hala_ode_event_detector_copy_records(
    const hala_ode_event_detector_t* det,
    hala_ode_event_record_t*         out_buf,
    int32_t                          buf_capacity);
HALA_EXPORT void hala_ode_event_detector_reset(hala_ode_event_detector_t* det);
HALA_EXPORT double hala_ode_event_locate(
    hala_ode_event_fn event_fn,
    int64_t           n_vars,
    const double*     y_prev,
    const double*     y_curr,
    double            t_a,
    double            t_b,
    void*             ctx,
    double*           y_out);

HALA_EXPORT hala_status_t hala_ode_error_control_init(
    hala_ode_error_control_record_t* rec,
    const hala_ode_config_t*         cfg,
    int64_t                          n_vars);
HALA_EXPORT double hala_ode_error_control_norm(
    hala_ode_error_control_record_t* rec,
    const double*                    y_curr,
    const double*                    y_next,
    const double*                    err);
HALA_EXPORT double hala_ode_error_control_suggest_step(
    hala_ode_error_control_record_t* rec,
    int32_t                          method_order,
    double                           h_current,
    bool                             accepted);
HALA_EXPORT void hala_ode_error_control_accept(
    hala_ode_error_control_record_t* rec,
    double                           h_next);
HALA_EXPORT void hala_ode_error_control_reject(
    hala_ode_error_control_record_t* rec,
    double                           h_next);

/** Create an ODE system with the given dimension and RHS function */
HALA_EXPORT hala_ode_system_t* hala_ode_system_create(
    int64_t n_vars, hala_ode_rhs_fn rhs, void* user_ctx);

/** Destroy an ODE system and free associated resources */
HALA_EXPORT void hala_ode_system_destroy(hala_ode_system_t* sys);
HALA_EXPORT hala_status_t hala_ode_system_set_jacobian(
    hala_ode_system_t* sys, hala_ode_jac_fn jac_func);
HALA_EXPORT hala_status_t hala_ode_system_set_mass(
    hala_ode_system_t* sys, hala_ode_mass_fn mass_func);
HALA_EXPORT hala_status_t hala_ode_system_set_diffusion(
    hala_ode_system_t* sys, hala_ode_diffusion_fn diffusion_func);
HALA_EXPORT hala_status_t hala_ode_system_set_events(
    hala_ode_system_t* sys, const hala_ode_event_fn* events, int32_t n_events);
HALA_EXPORT hala_status_t hala_ode_system_set_params(
    hala_ode_system_t* sys, const double* params, int32_t n_params);
HALA_EXPORT hala_status_t hala_ode_system_set_sparsity(
    hala_ode_system_t* sys, const hala_ode_sparsity_t* sparsity);

/* ── Initial conditions ────────────────────────────────────────── */

/** Create initial conditions for a system of given dimension */
HALA_EXPORT hala_ode_ic_t* hala_ode_ic_create(
    int64_t n_vars, double t0, const double* y0);

/** Destroy initial conditions */
HALA_EXPORT void hala_ode_ic_destroy(hala_ode_ic_t* ic);

/** Reset and release a consistent-initialization record */
HALA_EXPORT void hala_ode_consistent_initialization_record_reset(
    hala_ode_consistent_initialization_record_t* record);

/** Build a consistent-initialization record for the supplied system and IC */
HALA_EXPORT hala_status_t hala_ode_consistent_initialization_record_build(
    hala_ode_consistent_initialization_record_t* record,
    const hala_ode_ic_t*                         ic,
    const hala_ode_system_t*                     sys,
    double                                       tolerance);

/** Reset and release a constraint residual report */
HALA_EXPORT void hala_ode_constraint_residual_report_reset(
    hala_ode_constraint_residual_report_t* report);

/** Build a constraint residual report for the supplied system and IC */
HALA_EXPORT hala_status_t hala_ode_constraint_residual_report_build(
    hala_ode_constraint_residual_report_t* report,
    const hala_ode_ic_t*                   ic,
    const hala_ode_system_t*               sys,
    double                                 tolerance);

/** Reset an index-determination card */
HALA_EXPORT void hala_ode_index_determination_card_reset(
    hala_ode_index_determination_card_t* card);

/** Build an index-determination card for the supplied system and IC */
HALA_EXPORT hala_status_t hala_ode_index_determination_card_build(
    hala_ode_index_determination_card_t* card,
    const hala_ode_ic_t*                 ic,
    const hala_ode_system_t*             sys);

/** Reset and release an event audit report */
HALA_EXPORT void hala_ode_event_audit_report_reset(
    hala_ode_event_audit_report_t* report);

/** Build an event audit report from a solved ODE/DAE archive */
HALA_EXPORT hala_status_t hala_ode_event_audit_report_build(
    hala_ode_event_audit_report_t*   report,
    const hala_ode_solution_t*       sol);

/** Reset and release a root-location record */
HALA_EXPORT void hala_ode_root_location_record_reset(
    hala_ode_root_location_record_t* record);

/** Build a root-location record from a solved ODE/DAE archive */
HALA_EXPORT hala_status_t hala_ode_root_location_record_build(
    hala_ode_root_location_record_t* record,
    const hala_ode_solution_t*       sol);

/** Reset and release a jump state package */
HALA_EXPORT void hala_ode_jump_state_package_reset(
    hala_ode_jump_state_package_t* package);

/** Build a jump state package from a solved ODE/DAE archive */
HALA_EXPORT hala_status_t hala_ode_jump_state_package_build(
    hala_ode_jump_state_package_t* package,
    const hala_ode_solution_t*     sol);

/** Reset a nonlinear solve log object */
HALA_EXPORT void hala_ode_nonlinear_solve_log_reset(
    hala_ode_nonlinear_solve_log_t* log);

/** Build a nonlinear solve log from a solved ODE/DAE archive */
HALA_EXPORT hala_status_t hala_ode_nonlinear_solve_log_build(
    hala_ode_nonlinear_solve_log_t* log,
    const hala_ode_solution_t*      sol);

/** Reset a Jacobian reuse record object */
HALA_EXPORT void hala_ode_jacobian_reuse_record_reset(
    hala_ode_jacobian_reuse_record_t* record);

/** Build a Jacobian reuse record from a solved ODE/DAE archive */
HALA_EXPORT hala_status_t hala_ode_jacobian_reuse_record_build(
    hala_ode_jacobian_reuse_record_t* record,
    const hala_ode_solution_t*        sol);

/** Reset a stiffness diagnostic card object */
HALA_EXPORT void hala_ode_stiffness_diagnostic_card_reset(
    hala_ode_stiffness_diagnostic_card_t* card);

/** Build a stiffness diagnostic card from a solved ODE/DAE archive */
HALA_EXPORT hala_status_t hala_ode_stiffness_diagnostic_card_build(
    hala_ode_stiffness_diagnostic_card_t* card,
    const hala_ode_solution_t*            sol);

/** Reset and release an implicit step object */
HALA_EXPORT void hala_ode_implicit_step_object_reset(
    hala_ode_implicit_step_object_t* step_obj);

/** Build an implicit step object from a solved implicit ODE/DAE archive */
HALA_EXPORT hala_status_t hala_ode_implicit_step_object_build(
    hala_ode_implicit_step_object_t* step_obj,
    const hala_ode_solution_t*       sol);

/** Validate IC consistency (especially for DAE systems) */
HALA_EXPORT hala_status_t hala_ode_ic_validate(
    hala_ode_ic_t* ic, const hala_ode_system_t* sys);
HALA_EXPORT hala_status_t hala_ode_ic_set_derivatives(
    hala_ode_ic_t* ic, const double* yp0, int64_t n_vars);
HALA_EXPORT hala_status_t hala_ode_ic_set_algebraic_mask(
    hala_ode_ic_t* ic, const bool* mask, int64_t n_vars);

/* ── Solver configuration ──────────────────────────────────────── */

/** Create a config with sensible defaults for the given solver type */
HALA_EXPORT hala_ode_config_t* hala_ode_config_default(
    hala_ode_solver_type_t solver);

/** Destroy a solver configuration */
HALA_EXPORT void hala_ode_config_destroy(hala_ode_config_t* cfg);
HALA_EXPORT hala_status_t hala_ode_config_set_tolerances(
    hala_ode_config_t* cfg, double rtol, double atol);
HALA_EXPORT hala_status_t hala_ode_config_set_step_limits(
    hala_ode_config_t* cfg, double h0, double h_min, double h_max);
HALA_EXPORT hala_status_t hala_ode_config_set_stochastic_seed(
    hala_ode_config_t* cfg, uint64_t seed);
HALA_EXPORT hala_status_t hala_ode_config_set_output_times(
    hala_ode_config_t* cfg, const double* times, int64_t n);

/* ── Trajectory ────────────────────────────────────────────────── */

/** Create a trajectory buffer with given initial capacity */
HALA_EXPORT hala_ode_trajectory_t* hala_ode_trajectory_create(
    int64_t n_vars, int64_t initial_capacity);

/** Destroy a trajectory and free all internal arrays */
HALA_EXPORT void hala_ode_trajectory_destroy(hala_ode_trajectory_t* traj);

/** Append a time-state pair to the trajectory */
HALA_EXPORT hala_status_t hala_ode_trajectory_append(
    hala_ode_trajectory_t* traj, double t, const double* y, int64_t n_vars);

/** Attach per-step metadata to an already appended trajectory sample.
 *
 *  @param step_index  Sample index in [0, n_steps)
 *  @param dydt        Optional derivative snapshot [n_vars] (may be NULL)
 *  @param h_value     Step size that produced this sample
 *  @param err_value   Error estimate associated with this sample
 */
HALA_EXPORT hala_status_t hala_ode_trajectory_set_step_metadata(
    hala_ode_trajectory_t* traj,
    int64_t                step_index,
    const double*          dydt,
    int64_t                n_vars,
    double                 h_value,
    double                 err_value);

/** Finalize raw trajectory buffers into hala_array_t views */
HALA_EXPORT hala_status_t hala_ode_trajectory_finalize(hala_ode_trajectory_t* traj);

/** Interpolate state at arbitrary time within trajectory span */
HALA_EXPORT hala_status_t hala_ode_trajectory_get_state_at(
    const hala_ode_trajectory_t* traj, double t,
    double* y_out, int64_t n_vars);

/* ── Solution ──────────────────────────────────────────────────── */

/** Create an empty solution object */
HALA_EXPORT hala_ode_solution_t* hala_ode_solution_create(void);

/** Destroy a solution and all owned resources */
HALA_EXPORT void hala_ode_solution_destroy(hala_ode_solution_t* sol);

/** Interpolate solution at arbitrary time (uses dense output if available) */
HALA_EXPORT hala_status_t hala_ode_solution_interpolate(
    const hala_ode_solution_t* sol, double t,
    double* y_out, int64_t n_vars);

/* ── Unified solve entry point ─────────────────────────────────── */

/** Solve an ODE/DAE system from t0 to t_end.
 *
 *  @param sys    System definition (must have rhs set)
 *  @param ic     Initial conditions
 *  @param cfg    Solver configuration
 *  @param t_end  Final integration time
 *  @return       Heap-allocated solution; caller owns, free with _destroy
 */
HALA_EXPORT hala_ode_solution_t* hala_ode_solve(
    const hala_ode_system_t* sys,
    const hala_ode_ic_t*     ic,
    const hala_ode_config_t* cfg,
    double                   t_end);

#ifdef __cplusplus
}
#endif

#endif /* HALA_ODE_SYSTEM_H */
