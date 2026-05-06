/**
 * hala_symbolic_limit.h - Limits and series expansion for HaLa
 *
 * Symbolic limit computation and series expansion (Taylor, Laurent, etc.).
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_LIMIT_H
#define HALA_SYMBOLIC_LIMIT_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Limit computation
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_LIMIT_BOTH = 0,      /* Two-sided limit                        */
    HALA_LIMIT_LEFT = 1,      /* Left-hand limit (x → a⁻)               */
    HALA_LIMIT_RIGHT = 2      /* Right-hand limit (x → a⁺)              */
} HalaLimitDirection;

/**
 * Compute the limit of an expression.
 *
 * Handles:
 *   - Polynomial limits
 *   - Rational function limits
 *   - Trigonometric limits
 *   - Exponential and logarithmic limits
 *   - L'Hôpital's rule for indeterminate forms
 *   - Limits at infinity
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression; must not be NULL.
 * @param variable  Variable approaching the limit; must not be NULL.
 * @param point     Point to approach; must not be NULL.
 * @param direction Limit direction.
 * @return          Limit value, or NULL if limit does not exist.
 */
HALA_EXPORT HalaSymExpr* hala_sym_limit(HalaSymContext*   ctx,
                                         HalaSymExpr*      expr,
                                         const char*       variable,
                                         HalaSymExpr*      point,
                                         HalaLimitDirection direction);

/**
 * Compute a two-sided limit (convenience function).
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @param point    Point to approach; must not be NULL.
 * @return         Limit value, or NULL if limit does not exist.
 */
HALA_EXPORT HalaSymExpr* hala_sym_limit_at(HalaSymContext* ctx,
                                            HalaSymExpr*    expr,
                                            const char*     variable,
                                            HalaSymExpr*    point);

/**
 * Compute limit as variable approaches infinity.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @param positive true for +∞, false for -∞.
 * @return         Limit value, or NULL if limit does not exist.
 */
HALA_EXPORT HalaSymExpr* hala_sym_limit_inf(HalaSymContext* ctx,
                                             HalaSymExpr*    expr,
                                             const char*     variable,
                                             bool            positive);

/* ═══════════════════════════════════════════════════════════════════
 * Series expansion
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Compute Taylor series expansion around a point.
 *
 * Returns: f(a) + f'(a)(x-a) + f''(a)(x-a)²/2! + ... + O((x-a)ⁿ)
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to expand; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @param point    Expansion point; must not be NULL.
 * @param order    Number of terms (degree + 1).
 * @return         Series expansion, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_series(HalaSymContext* ctx,
                                          HalaSymExpr*    expr,
                                          const char*     variable,
                                          HalaSymExpr*    point,
                                          uint32_t        order);

/**
 * Compute Maclaurin series (Taylor series around 0).
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to expand; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @param order    Number of terms.
 * @return         Series expansion, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_series_maclaurin(HalaSymContext* ctx,
                                                    HalaSymExpr*    expr,
                                                    const char*     variable,
                                                    uint32_t        order);

/**
 * Compute Laurent series expansion (allows negative powers).
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to expand; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @param point    Expansion point; must not be NULL.
 * @param order    Number of terms.
 * @return         Laurent series, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_series_laurent(HalaSymContext* ctx,
                                                  HalaSymExpr*    expr,
                                                  const char*     variable,
                                                  HalaSymExpr*    point,
                                                  uint32_t        order);

/**
 * Compute asymptotic expansion as variable → ∞.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to expand; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @param order    Number of terms.
 * @return         Asymptotic series, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_series_asymptotic(HalaSymContext* ctx,
                                                     HalaSymExpr*    expr,
                                                     const char*     variable,
                                                     uint32_t        order);

/**
 * Remove the O(...) term from a series.
 *
 * @param ctx    Owning symbolic context; must not be NULL.
 * @param series Series expression; must not be NULL.
 * @return       Series without O term, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_series_remove_o(HalaSymContext* ctx,
                                                   HalaSymExpr*    series);

/* ═══════════════════════════════════════════════════════════════════
 * Summation and products
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Compute symbolic sum: Σ(expr, variable, lower, upper).
 *
 * Handles:
 *   - Arithmetic series
 *   - Geometric series
 *   - Power series
 *   - Telescoping series
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Summand expression; must not be NULL.
 * @param variable Summation variable; must not be NULL.
 * @param lower    Lower bound; must not be NULL.
 * @param upper    Upper bound; must not be NULL.
 * @return         Sum result, or unevaluated SUM node if cannot simplify.
 */
HALA_EXPORT HalaSymExpr* hala_sym_sum(HalaSymContext* ctx,
                                       HalaSymExpr*    expr,
                                       const char*     variable,
                                       HalaSymExpr*    lower,
                                       HalaSymExpr*    upper);

/**
 * Compute infinite sum: Σ(expr, variable, lower, ∞).
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Summand expression; must not be NULL.
 * @param variable Summation variable; must not be NULL.
 * @param lower    Lower bound; must not be NULL.
 * @return         Sum result, or NULL if divergent.
 */
HALA_EXPORT HalaSymExpr* hala_sym_sum_infinite(HalaSymContext* ctx,
                                                HalaSymExpr*    expr,
                                                const char*     variable,
                                                HalaSymExpr*    lower);

/**
 * Compute symbolic product: Π(expr, variable, lower, upper).
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Factor expression; must not be NULL.
 * @param variable Product variable; must not be NULL.
 * @param lower    Lower bound; must not be NULL.
 * @param upper    Upper bound; must not be NULL.
 * @return         Product result, or unevaluated PRODUCT node.
 */
HALA_EXPORT HalaSymExpr* hala_sym_product(HalaSymContext* ctx,
                                           HalaSymExpr*    expr,
                                           const char*     variable,
                                           HalaSymExpr*    lower,
                                           HalaSymExpr*    upper);

/**
 * Compute infinite product: Π(expr, variable, lower, ∞).
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Factor expression; must not be NULL.
 * @param variable Product variable; must not be NULL.
 * @param lower    Lower bound; must not be NULL.
 * @return         Product result, or NULL if divergent.
 */
HALA_EXPORT HalaSymExpr* hala_sym_product_infinite(HalaSymContext* ctx,
                                                    HalaSymExpr*    expr,
                                                    const char*     variable,
                                                    HalaSymExpr*    lower);

/* ═══════════════════════════════════════════════════════════════════
 * Convergence testing
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Test if a series converges.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Series term; must not be NULL.
 * @param variable Summation variable; must not be NULL.
 * @return         true if convergent, false if divergent or unknown.
 */
HALA_EXPORT bool hala_sym_is_convergent(HalaSymContext* ctx,
                                         HalaSymExpr*    expr,
                                         const char*     variable);

/**
 * Compute the radius of convergence for a power series.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Series term; must not be NULL.
 * @param variable Variable; must not be NULL.
 * @return         Radius of convergence, or NULL if infinite.
 */
HALA_EXPORT HalaSymExpr* hala_sym_radius_of_convergence(HalaSymContext* ctx,
                                                         HalaSymExpr*    expr,
                                                         const char*     variable);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_LIMIT_H */
