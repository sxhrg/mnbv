/**
 * hala_symbolic_integrate.h - Symbolic integration for HaLa
 *
 * Symbolic integration with integration tables, substitution,
 * integration by parts, and special techniques.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_INTEGRATE_H
#define HALA_SYMBOLIC_INTEGRATE_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Integration result status
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_INTEGRATE_SUCCESS = 0,      /* Integration succeeded                */
    HALA_INTEGRATE_UNSOLVABLE = 1,   /* Cannot find closed form              */
    HALA_INTEGRATE_TIMEOUT = 2,      /* Exceeded time/complexity limit       */
    HALA_INTEGRATE_ERROR = 3         /* Internal error                       */
} HalaIntegrateStatus;

/* ═══════════════════════════════════════════════════════════════════
 * Integration result
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    HalaSymExpr*        result;      /* Integral result (NULL if failed)     */
    HalaIntegrateStatus status;      /* Status code                          */
    const char*         method;      /* Method used (e.g., "table", "parts") */
    uint32_t            steps;       /* Number of transformation steps       */
} HalaIntegrateResult;

/* ═══════════════════════════════════════════════════════════════════
 * Symbolic integration
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Compute the indefinite integral ∫ expr dx.
 *
 * Implements:
 *   - Integration table lookup for elementary functions
 *   - Linearity: ∫(af + bg)dx = a∫f dx + b∫g dx
 *   - Substitution (u-substitution)
 *   - Integration by parts: ∫u dv = uv - ∫v du
 *   - Trigonometric substitution
 *   - Partial fractions for rational functions
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Integrand expression; must not be NULL.
 * @param variable Integration variable; must not be NULL.
 * @return         Integration result (caller must check status).
 */
HALA_EXPORT HalaIntegrateResult hala_sym_integrate(HalaSymContext* ctx,
                                                    HalaSymExpr*    expr,
                                                    const char*     variable);

/**
 * Compute the definite integral ∫[a,b] expr dx.
 *
 * Uses the fundamental theorem of calculus: ∫[a,b] f dx = F(b) - F(a)
 * where F is an antiderivative of f.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Integrand expression; must not be NULL.
 * @param variable Integration variable; must not be NULL.
 * @param lower    Lower limit of integration; must not be NULL.
 * @param upper    Upper limit of integration; must not be NULL.
 * @return         Integration result (caller must check status).
 */
HALA_EXPORT HalaIntegrateResult hala_sym_integrate_definite(HalaSymContext* ctx,
                                                             HalaSymExpr*    expr,
                                                             const char*     variable,
                                                             HalaSymExpr*    lower,
                                                             HalaSymExpr*    upper);

/**
 * Compute multiple integral (iterated integration).
 *
 * Example: integrate_multi(f, ["x", "y"]) computes ∫∫ f dy dx
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param expr       Integrand expression; must not be NULL.
 * @param variables  Array of integration variables (innermost first); must not be NULL.
 * @param count      Number of variables.
 * @return           Integration result (caller must check status).
 */
HALA_EXPORT HalaIntegrateResult hala_sym_integrate_multi(HalaSymContext* ctx,
                                                          HalaSymExpr*    expr,
                                                          const char**    variables,
                                                          uint32_t        count);

/**
 * Attempt integration using a specific method.
 *
 * Available methods:
 *   - "table"       : Integration table lookup
 *   - "substitution": U-substitution
 *   - "parts"       : Integration by parts
 *   - "partial"     : Partial fractions
 *   - "trig"        : Trigonometric substitution
 *   - "auto"        : Automatic method selection (default)
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Integrand expression; must not be NULL.
 * @param variable Integration variable; must not be NULL.
 * @param method   Method name; must not be NULL.
 * @return         Integration result (caller must check status).
 */
HALA_EXPORT HalaIntegrateResult hala_sym_integrate_method(HalaSymContext* ctx,
                                                           HalaSymExpr*    expr,
                                                           const char*     variable,
                                                           const char*     method);

/**
 * Check if an expression is integrable in closed form.
 *
 * Performs a quick heuristic check without attempting full integration.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Integrand expression; must not be NULL.
 * @param variable Integration variable; must not be NULL.
 * @return         true if likely integrable, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_integrable(HalaSymContext* ctx,
                                         HalaSymExpr*    expr,
                                         const char*     variable);

/**
 * Free resources associated with an integration result.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param result Pointer to result structure; must not be NULL.
 */
HALA_EXPORT void hala_sym_integrate_result_free(HalaSymContext*     ctx,
                                                 HalaIntegrateResult* result);

/* ═══════════════════════════════════════════════════════════════════
 * Integration table management
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Add a custom integration rule to the table.
 *
 * Example: add_rule(ctx, "sin(x)", "-cos(x)", "x")
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param pattern   Pattern to match (integrand); must not be NULL.
 * @param result    Result template; must not be NULL.
 * @param variable  Integration variable; must not be NULL.
 * @return          true on success, false on error.
 */
HALA_EXPORT bool hala_sym_integrate_add_rule(HalaSymContext* ctx,
                                              const char*     pattern,
                                              const char*     result,
                                              const char*     variable);

/**
 * Clear all custom integration rules.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 */
HALA_EXPORT void hala_sym_integrate_clear_rules(HalaSymContext* ctx);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_INTEGRATE_H */
