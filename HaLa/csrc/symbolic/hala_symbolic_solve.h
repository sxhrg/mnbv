/**
 * hala_symbolic_solve.h - Equation and system solving for HaLa
 *
 * Symbolic equation solving: algebraic, transcendental, differential equations.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_SOLVE_H
#define HALA_SYMBOLIC_SOLVE_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Solution result
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_SOLVE_SUCCESS = 0,        /* Solution found                       */
    HALA_SOLVE_NO_SOLUTION = 1,    /* No solution exists                   */
    HALA_SOLVE_INFINITE = 2,       /* Infinite solutions                   */
    HALA_SOLVE_UNSOLVABLE = 3,     /* Cannot solve symbolically            */
    HALA_SOLVE_TIMEOUT = 4,        /* Exceeded time limit                  */
    HALA_SOLVE_ERROR = 5           /* Internal error                       */
} HalaSolveStatus;

typedef struct {
    HalaSymExpr**   solutions;     /* Array of solution expressions        */
    uint32_t        solution_count;/* Number of solutions                  */
    HalaSolveStatus status;        /* Status code                          */
    const char*     method;        /* Method used                          */
} HalaSolveResult;

/* ═══════════════════════════════════════════════════════════════════
 * Algebraic equation solving
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Solve an equation for a variable.
 *
 * Handles:
 *   - Linear equations: ax + b = 0
 *   - Quadratic equations: ax² + bx + c = 0
 *   - Polynomial equations (up to degree 4)
 *   - Rational equations
 *   - Radical equations
 *   - Simple transcendental equations
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param equation Equation (equality expression); must not be NULL.
 * @param variable Variable to solve for; must not be NULL.
 * @return         Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve(HalaSymContext* ctx,
                                            HalaSymExpr*    equation,
                                            const char*     variable);

/**
 * Solve a system of equations.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param equations  Array of equation expressions; must not be NULL.
 * @param eq_count   Number of equations.
 * @param variables  Array of variable names; must not be NULL.
 * @param var_count  Number of variables.
 * @return           Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_system(HalaSymContext* ctx,
                                                   HalaSymExpr**   equations,
                                                   uint32_t        eq_count,
                                                   const char**    variables,
                                                   uint32_t        var_count);

/**
 * Solve a polynomial equation.
 *
 * Uses specialized polynomial solving algorithms.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param poly     Polynomial expression; must not be NULL.
 * @param variable Variable to solve for; must not be NULL.
 * @return         Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_poly(HalaSymContext* ctx,
                                                 HalaSymExpr*    poly,
                                                 const char*     variable);

/**
 * Free a solve result.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param result Pointer to result; must not be NULL.
 */
HALA_EXPORT void hala_sym_solve_result_free(HalaSymContext* ctx,
                                             HalaSolveResult* result);

/* ═══════════════════════════════════════════════════════════════════
 * Inequality solving
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Solve an inequality.
 *
 * Returns solution as an interval or union of intervals.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param inequality Inequality expression; must not be NULL.
 * @param variable   Variable to solve for; must not be NULL.
 * @return           Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_inequality(HalaSymContext* ctx,
                                                       HalaSymExpr*    inequality,
                                                       const char*     variable);

/**
 * Solve a system of inequalities.
 *
 * @param ctx          Owning symbolic context; must not be NULL.
 * @param inequalities Array of inequality expressions; must not be NULL.
 * @param ineq_count   Number of inequalities.
 * @param variables    Array of variable names; must not be NULL.
 * @param var_count    Number of variables.
 * @return             Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_inequality_system(HalaSymContext* ctx,
                                                              HalaSymExpr**   inequalities,
                                                              uint32_t        ineq_count,
                                                              const char**    variables,
                                                              uint32_t        var_count);

/* ═══════════════════════════════════════════════════════════════════
 * Differential equation solving
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Solve an ordinary differential equation (ODE).
 *
 * Handles:
 *   - First-order ODEs: y' = f(x, y)
 *   - Second-order ODEs: y'' = f(x, y, y')
 *   - Linear ODEs with constant coefficients
 *   - Separable ODEs
 *   - Exact ODEs
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param ode      ODE expression; must not be NULL.
 * @param function Function name (e.g., "y"); must not be NULL.
 * @param variable Independent variable (e.g., "x"); must not be NULL.
 * @return         Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_ode(HalaSymContext* ctx,
                                                HalaSymExpr*    ode,
                                                const char*     function,
                                                const char*     variable);

/**
 * Solve an ODE with initial conditions.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param ode        ODE expression; must not be NULL.
 * @param function   Function name; must not be NULL.
 * @param variable   Independent variable; must not be NULL.
 * @param conditions Array of initial condition expressions; may be NULL.
 * @param cond_count Number of conditions.
 * @return           Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_ode_ivp(HalaSymContext* ctx,
                                                    HalaSymExpr*    ode,
                                                    const char*     function,
                                                    const char*     variable,
                                                    HalaSymExpr**   conditions,
                                                    uint32_t        cond_count);

/**
 * Solve a system of ODEs.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param odes       Array of ODE expressions; must not be NULL.
 * @param ode_count  Number of ODEs.
 * @param functions  Array of function names; must not be NULL.
 * @param func_count Number of functions.
 * @param variable   Independent variable; must not be NULL.
 * @return           Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_ode_system(HalaSymContext* ctx,
                                                       HalaSymExpr**   odes,
                                                       uint32_t        ode_count,
                                                       const char**    functions,
                                                       uint32_t        func_count,
                                                       const char*     variable);

/* ═══════════════════════════════════════════════════════════════════
 * Recurrence relations
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Solve a recurrence relation.
 *
 * Example: a(n) = 2*a(n-1) + 1, a(0) = 1
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param recurrence Recurrence relation; must not be NULL.
 * @param function   Sequence function name; must not be NULL.
 * @param variable   Index variable; must not be NULL.
 * @param conditions Array of initial conditions; may be NULL.
 * @param cond_count Number of conditions.
 * @return           Solution result (caller must free).
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_recurrence(HalaSymContext* ctx,
                                                       HalaSymExpr*    recurrence,
                                                       const char*     function,
                                                       const char*     variable,
                                                       HalaSymExpr**   conditions,
                                                       uint32_t        cond_count);

/* ═══════════════════════════════════════════════════════════════════
 * Root finding and numerical fallback
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Find roots numerically when symbolic solving fails.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to find roots of; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @param lower    Lower bound for search; must not be NULL.
 * @param upper    Upper bound for search; must not be NULL.
 * @param max_roots Maximum number of roots to find.
 * @return         Solution result with numerical approximations.
 */
HALA_EXPORT HalaSolveResult hala_sym_solve_numeric(HalaSymContext* ctx,
                                                    HalaSymExpr*    expr,
                                                    const char*     variable,
                                                    HalaSymExpr*    lower,
                                                    HalaSymExpr*    upper,
                                                    uint32_t        max_roots);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_SOLVE_H */
