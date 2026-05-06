/**
 * hala_symbolic.h - Unified header for HaLa symbolic computation system
 *
 * Complete symbolic mathematics library including:
 *   - Expression trees and IR
 *   - Parsing and pattern matching
 *   - Differentiation and integration
 *   - Equation solving (algebraic, differential)
 *   - Simplification and rewriting
 *   - Limits and series expansion
 *   - Matrix symbolic operations
 *   - Assumption system
 *   - Code generation
 *
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_H
#define HALA_SYMBOLIC_H

/* Core expression system */
#include "hala_symbolic_expr.h"
#include "hala_symbolic_parser.h"

/* Calculus operations */
#include "hala_symbolic_diff.h"
#include "hala_symbolic_integrate.h"
#include "hala_symbolic_limit.h"

/* Algebraic operations */
#include "hala_symbolic_simplify.h"
#include "hala_symbolic_solve.h"

/* Pattern matching and rewriting */
#include "hala_symbolic_pattern.h"

/* Matrix operations */
#include "hala_symbolic_matrix.h"

/* Assumption system */
#include "hala_symbolic_assume.h"

/* Code generation */
#include "hala_symbolic_codegen.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Library version and initialization
 * ═══════════════════════════════════════════════════════════════════ */

#define HALA_SYMBOLIC_VERSION_MAJOR 1
#define HALA_SYMBOLIC_VERSION_MINOR 0
#define HALA_SYMBOLIC_VERSION_PATCH 0
#define HALA_SYMBOLIC_VERSION_STRING "1.0.0"

/**
 * Get the library version string.
 *
 * @return Version string (e.g., "1.0.0").
 */
HALA_EXPORT const char* hala_symbolic_version(void);

/**
 * Get the library version as integers.
 *
 * @param major Output for major version; may be NULL.
 * @param minor Output for minor version; may be NULL.
 * @param patch Output for patch version; may be NULL.
 */
HALA_EXPORT void hala_symbolic_version_numbers(int* major, int* minor, int* patch);

/**
 * Initialize the symbolic computation library.
 *
 * Must be called before using any symbolic functions.
 * Thread-safe; multiple calls are safe.
 *
 * @return true on success, false on error.
 */
HALA_EXPORT bool hala_symbolic_init(void);

/**
 * Shutdown the symbolic computation library.
 *
 * Releases global resources. Should be called at program exit.
 */
HALA_EXPORT void hala_symbolic_shutdown(void);

/* ═══════════════════════════════════════════════════════════════════
 * High-level convenience API
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Parse and evaluate an expression string.
 *
 * Example: eval(ctx, "2 + 3 * 4") → 14
 *
 * @param ctx   Owning symbolic context; must not be NULL.
 * @param input Expression string; must not be NULL.
 * @return      Result expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_eval(HalaSymContext* ctx,
                                        const char*     input);

/**
 * Parse, simplify, and return a string representation.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param input    Expression string; must not be NULL.
 * @param buf      Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return         Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_eval_string(HalaSymContext* ctx,
                                      const char*     input,
                                      char*           buf,
                                      int             buf_size);

/**
 * Quick differentiation from string.
 *
 * Example: diff_string(ctx, "x^2 + 3*x", "x") → "2*x + 3"
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr_str Expression string; must not be NULL.
 * @param var      Variable name; must not be NULL.
 * @param buf      Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return         Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_diff_string(HalaSymContext* ctx,
                                      const char*     expr_str,
                                      const char*     var,
                                      char*           buf,
                                      int             buf_size);

/**
 * Quick integration from string.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr_str Expression string; must not be NULL.
 * @param var      Variable name; must not be NULL.
 * @param buf      Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return         Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_integrate_string(HalaSymContext* ctx,
                                           const char*     expr_str,
                                           const char*     var,
                                           char*           buf,
                                           int             buf_size);

/**
 * Quick equation solving from string.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param eq_str   Equation string; must not be NULL.
 * @param var      Variable name; must not be NULL.
 * @param buf      Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return         Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_solve_string(HalaSymContext* ctx,
                                       const char*     eq_str,
                                       const char*     var,
                                       char*           buf,
                                       int             buf_size);

/* ═══════════════════════════════════════════════════════════════════
 * Batch operations
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Simplify multiple expressions in parallel.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param exprs      Array of expressions; must not be NULL.
 * @param count      Number of expressions.
 * @param out_result Output array for results; must not be NULL.
 * @return           Number of expressions successfully simplified.
 */
HALA_EXPORT int hala_sym_simplify_batch(HalaSymContext* ctx,
                                         HalaSymExpr**   exprs,
                                         uint32_t        count,
                                         HalaSymExpr**   out_result);

/**
 * Differentiate multiple expressions with respect to the same variable.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param exprs      Array of expressions; must not be NULL.
 * @param count      Number of expressions.
 * @param variable   Variable name; must not be NULL.
 * @param out_result Output array for derivatives; must not be NULL.
 * @return           Number of expressions successfully differentiated.
 */
HALA_EXPORT int hala_sym_diff_batch(HalaSymContext* ctx,
                                     HalaSymExpr**   exprs,
                                     uint32_t        count,
                                     const char*     variable,
                                     HalaSymExpr**   out_result);

/* ═══════════════════════════════════════════════════════════════════
 * Diagnostics and debugging
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Get detailed information about an expression.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression; must not be NULL.
 * @param buf  Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return     Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_info(HalaSymContext* ctx,
                               HalaSymExpr*    expr,
                               char*           buf,
                               int             buf_size);

/**
 * Validate expression tree integrity.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to validate; must not be NULL.
 * @return     true if valid, false if corrupted.
 */
HALA_EXPORT bool hala_sym_validate(HalaSymContext* ctx,
                                    HalaSymExpr*    expr);

/**
 * Get performance statistics for the last operation.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param buf  Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return     Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_perf_stats(HalaSymContext* ctx,
                                     char*           buf,
                                     int             buf_size);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_H */
