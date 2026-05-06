/**
 * hala_symbolic_assume.h - Assumption system and domain management for HaLa
 *
 * Symbolic assumptions about variables (real, positive, integer, etc.)
 * and domain-aware simplification.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_ASSUME_H
#define HALA_SYMBOLIC_ASSUME_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Assumption types
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_ASSUME_REAL        = 0x0001,  /* Variable is real                  */
    HALA_ASSUME_COMPLEX     = 0x0002,  /* Variable is complex               */
    HALA_ASSUME_INTEGER     = 0x0004,  /* Variable is integer               */
    HALA_ASSUME_RATIONAL    = 0x0008,  /* Variable is rational              */
    HALA_ASSUME_POSITIVE    = 0x0010,  /* Variable > 0                      */
    HALA_ASSUME_NEGATIVE    = 0x0020,  /* Variable < 0                      */
    HALA_ASSUME_NONNEGATIVE = 0x0040,  /* Variable >= 0                     */
    HALA_ASSUME_NONPOSITIVE = 0x0080,  /* Variable <= 0                     */
    HALA_ASSUME_NONZERO     = 0x0100,  /* Variable ≠ 0                      */
    HALA_ASSUME_EVEN        = 0x0200,  /* Variable is even integer          */
    HALA_ASSUME_ODD         = 0x0400,  /* Variable is odd integer           */
    HALA_ASSUME_PRIME       = 0x0800,  /* Variable is prime                 */
    HALA_ASSUME_FINITE      = 0x1000,  /* Variable is finite                */
    HALA_ASSUME_ALGEBRAIC   = 0x2000,  /* Variable is algebraic             */
    HALA_ASSUME_TRANSCEND   = 0x4000   /* Variable is transcendental        */
} HalaAssumeFlags;

/* ═══════════════════════════════════════════════════════════════════
 * Assumption management
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Add assumptions about a variable.
 *
 * Example: assume(ctx, "x", HALA_ASSUME_REAL | HALA_ASSUME_POSITIVE)
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param variable Variable name; must not be NULL.
 * @param flags    Bitwise OR of HalaAssumeFlags.
 * @return         true on success, false on error.
 */
HALA_EXPORT bool hala_sym_assume(HalaSymContext* ctx,
                                  const char*     variable,
                                  uint32_t        flags);

/**
 * Add a custom assumption as a predicate.
 *
 * Example: assume_pred(ctx, "x > 0 && x < 1")
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param predicate Assumption expression; must not be NULL.
 * @return          true on success, false on error.
 */
HALA_EXPORT bool hala_sym_assume_pred(HalaSymContext* ctx,
                                       HalaSymExpr*    predicate);

/**
 * Remove assumptions about a variable.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param variable Variable name; must not be NULL.
 * @return         true on success, false if no assumptions existed.
 */
HALA_EXPORT bool hala_sym_forget(HalaSymContext* ctx,
                                  const char*     variable);

/**
 * Clear all assumptions.
 *
 * @param ctx Owning symbolic context; must not be NULL.
 */
HALA_EXPORT void hala_sym_forget_all(HalaSymContext* ctx);

/**
 * Query assumptions about a variable.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param variable Variable name; must not be NULL.
 * @return         Bitwise OR of active HalaAssumeFlags, or 0 if none.
 */
HALA_EXPORT uint32_t hala_sym_get_assumptions(HalaSymContext* ctx,
                                               const char*     variable);

/**
 * Check if a predicate is true under current assumptions.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param predicate Predicate expression; must not be NULL.
 * @return          true if provably true, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_true(HalaSymContext* ctx,
                                   HalaSymExpr*    predicate);

/**
 * Check if a predicate is false under current assumptions.
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param predicate Predicate expression; must not be NULL.
 * @return          true if provably false, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_false(HalaSymContext* ctx,
                                    HalaSymExpr*    predicate);

/* ═══════════════════════════════════════════════════════════════════
 * Domain queries
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Check if an expression is real under current assumptions.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably real, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_real(HalaSymContext* ctx,
                                   HalaSymExpr*    expr);

/**
 * Check if an expression is complex.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if complex (not necessarily real), false otherwise.
 */
HALA_EXPORT bool hala_sym_is_complex(HalaSymContext* ctx,
                                      HalaSymExpr*    expr);

/**
 * Check if an expression is an integer.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably integer, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_integer(HalaSymContext* ctx,
                                      HalaSymExpr*    expr);

/**
 * Check if an expression is positive.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably > 0, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_positive(HalaSymContext* ctx,
                                       HalaSymExpr*    expr);

/**
 * Check if an expression is negative.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably < 0, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_negative(HalaSymContext* ctx,
                                       HalaSymExpr*    expr);

/**
 * Check if an expression is non-negative.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably >= 0, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_nonnegative(HalaSymContext* ctx,
                                          HalaSymExpr*    expr);

/**
 * Check if an expression is non-zero.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably ≠ 0, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_nonzero(HalaSymContext* ctx,
                                      HalaSymExpr*    expr);

/**
 * Check if an expression is even.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably even, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_even(HalaSymContext* ctx,
                                   HalaSymExpr*    expr);

/**
 * Check if an expression is odd.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @return     true if provably odd, false otherwise.
 */
HALA_EXPORT bool hala_sym_is_odd(HalaSymContext* ctx,
                                  HalaSymExpr*    expr);

/* ═══════════════════════════════════════════════════════════════════
 * Assumption contexts (scoped assumptions)
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Opaque assumption context handle.
 */
typedef struct HalaAssumeContext HalaAssumeContext;

/**
 * Create a new assumption context (snapshot of current assumptions).
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    Assumption context handle, or NULL on error.
 */
HALA_EXPORT HalaAssumeContext* hala_sym_assume_context_create(HalaSymContext* ctx);

/**
 * Destroy an assumption context.
 *
 * @param ctx     Owning symbolic context; must not be NULL.
 * @param context Assumption context; may be NULL (no-op).
 */
HALA_EXPORT void hala_sym_assume_context_destroy(HalaSymContext*    ctx,
                                                  HalaAssumeContext* context);

/**
 * Push an assumption context (save current state).
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    true on success, false on error.
 */
HALA_EXPORT bool hala_sym_assume_push(HalaSymContext* ctx);

/**
 * Pop an assumption context (restore previous state).
 *
 * @param ctx Owning symbolic context; must not be NULL.
 * @return    true on success, false if stack is empty.
 */
HALA_EXPORT bool hala_sym_assume_pop(HalaSymContext* ctx);

/* ═══════════════════════════════════════════════════════════════════
 * Domain-aware simplification
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Simplify an expression using current assumptions.
 *
 * Examples with assume(x, REAL | POSITIVE):
 *   - sqrt(x^2) → x  (not |x|, because x > 0)
 *   - abs(x) → x
 *   - sign(x) → 1
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to simplify; must not be NULL.
 * @return     Simplified expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_simplify_assume(HalaSymContext* ctx,
                                                   HalaSymExpr*    expr);

/**
 * Refine an expression based on assumptions.
 *
 * Applies domain-specific transformations.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to refine; must not be NULL.
 * @return     Refined expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_refine(HalaSymContext* ctx,
                                          HalaSymExpr*    expr);

/* ═══════════════════════════════════════════════════════════════════
 * Set operations
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Create an interval [a, b].
 *
 * @param ctx   Owning symbolic context; must not be NULL.
 * @param lower Lower bound; must not be NULL.
 * @param upper Upper bound; must not be NULL.
 * @param left_open  true for (a, b], false for [a, b].
 * @param right_open true for [a, b), false for [a, b].
 * @return      Interval expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_interval(HalaSymContext* ctx,
                                            HalaSymExpr*    lower,
                                            HalaSymExpr*    upper,
                                            bool            left_open,
                                            bool            right_open);

/**
 * Create a union of sets.
 *
 * @param ctx   Owning symbolic context; must not be NULL.
 * @param sets  Array of set expressions; must not be NULL.
 * @param count Number of sets.
 * @return      Union expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_union(HalaSymContext* ctx,
                                         HalaSymExpr**   sets,
                                         uint32_t        count);

/**
 * Create an intersection of sets.
 *
 * @param ctx   Owning symbolic context; must not be NULL.
 * @param sets  Array of set expressions; must not be NULL.
 * @param count Number of sets.
 * @return      Intersection expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_intersect(HalaSymContext* ctx,
                                             HalaSymExpr**   sets,
                                             uint32_t        count);

/**
 * Check if a value is in a set.
 *
 * @param ctx   Owning symbolic context; must not be NULL.
 * @param value Value expression; must not be NULL.
 * @param set   Set expression; must not be NULL.
 * @return      true if provably in set, false otherwise.
 */
HALA_EXPORT bool hala_sym_in_set(HalaSymContext* ctx,
                                  HalaSymExpr*    value,
                                  HalaSymExpr*    set);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_ASSUME_H */
