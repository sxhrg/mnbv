/**
 * hala_symbolic_simplify.h - Algebraic simplification for HaLa
 *
 * Expression simplification, canonical forms, and algebraic transformations.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_SIMPLIFY_H
#define HALA_SYMBOLIC_SIMPLIFY_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Simplification options
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_SIMPLIFY_BASIC       = 0x01,  /* Basic arithmetic simplification    */
    HALA_SIMPLIFY_ALGEBRAIC   = 0x02,  /* Algebraic identities               */
    HALA_SIMPLIFY_TRIG        = 0x04,  /* Trigonometric identities           */
    HALA_SIMPLIFY_EXPAND      = 0x08,  /* Expand products and powers         */
    HALA_SIMPLIFY_FACTOR      = 0x10,  /* Factor expressions                 */
    HALA_SIMPLIFY_RATIONAL    = 0x20,  /* Rationalize denominators           */
    HALA_SIMPLIFY_LOGARITHM   = 0x40,  /* Logarithm identities               */
    HALA_SIMPLIFY_POWER       = 0x80,  /* Power and exponential identities   */
    HALA_SIMPLIFY_ALL         = 0xFF   /* All simplifications                */
} HalaSimplifyFlags;

/* ═══════════════════════════════════════════════════════════════════
 * Basic simplification
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Simplify an expression using default rules.
 *
 * Applies:
 *   - Constant folding: 2+3 → 5
 *   - Identity elimination: x+0 → x, x*1 → x
 *   - Zero propagation: x*0 → 0
 *   - Algebraic identities: x-x → 0, x/x → 1
 *   - Associativity and commutativity normalization
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to simplify; must not be NULL.
 * @return     Simplified expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_simplify(HalaSymContext* ctx,
                                            HalaSymExpr*    expr);

/**
 * Simplify with specific options.
 *
 * @param ctx   Owning symbolic context; must not be NULL.
 * @param expr  Expression to simplify; must not be NULL.
 * @param flags Bitwise OR of HalaSimplifyFlags.
 * @return      Simplified expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_simplify_ex(HalaSymContext* ctx,
                                               HalaSymExpr*    expr,
                                               uint32_t        flags);

/**
 * Simplify and return canonical form.
 *
 * Produces a unique representation for mathematically equivalent expressions.
 * Useful for equality testing and caching.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to canonicalize; must not be NULL.
 * @return     Canonical form, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_canonical(HalaSymContext* ctx,
                                             HalaSymExpr*    expr);

/* ═══════════════════════════════════════════════════════════════════
 * Expansion and factorization
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Expand products and powers.
 *
 * Examples:
 *   - (x+1)*(x+2) → x² + 3x + 2
 *   - (x+y)² → x² + 2xy + y²
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to expand; must not be NULL.
 * @return     Expanded expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_expand(HalaSymContext* ctx,
                                          HalaSymExpr*    expr);

/**
 * Expand with respect to specific variables.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression to expand; must not be NULL.
 * @param variables Array of variable names; may be NULL for all variables.
 * @param count     Number of variables (0 for all).
 * @return          Expanded expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_expand_vars(HalaSymContext* ctx,
                                               HalaSymExpr*    expr,
                                               const char**    variables,
                                               uint32_t        count);

/**
 * Factor a polynomial or expression.
 *
 * Examples:
 *   - x² - 1 → (x-1)*(x+1)
 *   - x² + 3x + 2 → (x+1)*(x+2)
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to factor; must not be NULL.
 * @return     Factored expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_factor(HalaSymContext* ctx,
                                          HalaSymExpr*    expr);

/**
 * Factor with respect to specific variables.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression to factor; must not be NULL.
 * @param variables Array of variable names; may be NULL for all variables.
 * @param count     Number of variables (0 for all).
 * @return          Factored expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_factor_vars(HalaSymContext* ctx,
                                               HalaSymExpr*    expr,
                                               const char**    variables,
                                               uint32_t        count);

/**
 * Collect terms with respect to a variable.
 *
 * Example: collect(a*x + b*x + c, "x") → (a+b)*x + c
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to collect; must not be NULL.
 * @param variable Variable to collect; must not be NULL.
 * @return         Collected expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_collect(HalaSymContext* ctx,
                                           HalaSymExpr*    expr,
                                           const char*     variable);

/* ═══════════════════════════════════════════════════════════════════
 * Rational expression manipulation
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Convert to a common denominator and simplify.
 *
 * Example: 1/x + 1/y → (x+y)/(xy)
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to rationalize; must not be NULL.
 * @return     Rationalized expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_together(HalaSymContext* ctx,
                                            HalaSymExpr*    expr);

/**
 * Separate into partial fractions.
 *
 * Example: (x+1)/((x-1)*(x+2)) → A/(x-1) + B/(x+2)
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Rational expression; must not be NULL.
 * @param variable Variable for decomposition; must not be NULL.
 * @return         Partial fraction decomposition, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_apart(HalaSymContext* ctx,
                                         HalaSymExpr*    expr,
                                         const char*     variable);

/**
 * Cancel common factors in numerator and denominator.
 *
 * Example: (x²-1)/(x-1) → x+1
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to cancel; must not be NULL.
 * @return     Cancelled expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_cancel(HalaSymContext* ctx,
                                          HalaSymExpr*    expr);

/* ═══════════════════════════════════════════════════════════════════
 * Trigonometric simplification
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Simplify trigonometric expressions.
 *
 * Applies identities like:
 *   - sin²(x) + cos²(x) → 1
 *   - tan(x) → sin(x)/cos(x)
 *   - sin(2x) → 2*sin(x)*cos(x)
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to simplify; must not be NULL.
 * @return     Simplified expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_trigsimp(HalaSymContext* ctx,
                                            HalaSymExpr*    expr);

/**
 * Expand trigonometric functions of sums.
 *
 * Example: sin(x+y) → sin(x)*cos(y) + cos(x)*sin(y)
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to expand; must not be NULL.
 * @return     Expanded expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_expand_trig(HalaSymContext* ctx,
                                               HalaSymExpr*    expr);

/* ═══════════════════════════════════════════════════════════════════
 * Polynomial operations
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Get the degree of a polynomial in a variable.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Polynomial expression; must not be NULL.
 * @param variable Variable name; must not be NULL.
 * @return         Degree, or -1 if not a polynomial.
 */
HALA_EXPORT int hala_sym_degree(HalaSymContext* ctx,
                                 HalaSymExpr*    expr,
                                 const char*     variable);

/**
 * Extract the coefficient of a term.
 *
 * Example: coeff(a*x² + b*x + c, "x", 2) → a
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression; must not be NULL.
 * @param variable Variable name; must not be NULL.
 * @param power    Power of the term.
 * @return         Coefficient expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_coeff(HalaSymContext* ctx,
                                         HalaSymExpr*    expr,
                                         const char*     variable,
                                         int             power);

/**
 * Compute the greatest common divisor of two polynomials.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @param a   First polynomial; must not be NULL.
 * @param b   Second polynomial; must not be NULL.
 * @return    GCD expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_gcd(HalaSymContext* ctx,
                                       HalaSymExpr*    a,
                                       HalaSymExpr*    b);

/**
 * Compute the least common multiple of two polynomials.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @param a   First polynomial; must not be NULL.
 * @param b   Second polynomial; must not be NULL.
 * @return    LCM expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_lcm(HalaSymContext* ctx,
                                       HalaSymExpr*    a,
                                       HalaSymExpr*    b);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_SIMPLIFY_H */
