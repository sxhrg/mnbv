/**
 * hala_symbolic_codegen.h - Code generation from symbolic expressions for HaLa
 *
 * Generate C/C++/Python/CUDA code from symbolic expressions for numerical evaluation.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_CODEGEN_H
#define HALA_SYMBOLIC_CODEGEN_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Target languages
 * ═══════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_CODEGEN_C = 0,           /* C99 code                             */
    HALA_CODEGEN_CPP = 1,         /* C++11 code                           */
    HALA_CODEGEN_PYTHON = 2,      /* Python 3 code                        */
    HALA_CODEGEN_CUDA = 3,        /* CUDA C++ code                        */
    HALA_CODEGEN_FORTRAN = 4,     /* Fortran 90 code                      */
    HALA_CODEGEN_JULIA = 5,       /* Julia code                           */
    HALA_CODEGEN_RUST = 6,        /* Rust code                            */
    HALA_CODEGEN_JAVASCRIPT = 7   /* JavaScript code                      */
} HalaCodegenTarget;

/* ═══════════════════════════════════════════════════════════════════
 * Code generation options
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    HalaCodegenTarget target;         /* Target language                  */
    bool              optimize;       /* Apply optimizations              */
    bool              vectorize;      /* Generate SIMD code               */
    bool              inline_funcs;   /* Inline function calls            */
    bool              use_math_h;     /* Use <math.h> functions           */
    bool              add_comments;   /* Add explanatory comments         */
    const char*       function_name;  /* Generated function name          */
    const char*       namespace_name; /* Namespace/module name (optional) */
} HalaCodegenOptions;

/* ═══════════════════════════════════════════════════════════════════
 * Code generation
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Generate code for an expression.
 *
 * @param ctx     Owning symbolic context; must not be NULL.
 * @param expr    Expression to generate code for; must not be NULL.
 * @param options Code generation options; may be NULL for defaults.
 * @param buf     Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return        Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_codegen(HalaSymContext*          ctx,
                                  HalaSymExpr*             expr,
                                  const HalaCodegenOptions* options,
                                  char*                    buf,
                                  int                      buf_size);

/**
 * Generate a function that evaluates an expression.
 *
 * Creates a complete function definition with signature:
 *   double func_name(double x, double y, ...)
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression to evaluate; must not be NULL.
 * @param variables Array of input variable names; must not be NULL.
 * @param var_count Number of variables.
 * @param options   Code generation options; may be NULL for defaults.
 * @param buf       Output buffer; may be NULL to query required size.
 * @param buf_size  Buffer size in bytes.
 * @return          Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_codegen_function(HalaSymContext*           ctx,
                                           HalaSymExpr*              expr,
                                           const char**              variables,
                                           uint32_t                  var_count,
                                           const HalaCodegenOptions* options,
                                           char*                     buf,
                                           int                       buf_size);

/**
 * Generate code for multiple expressions (vectorized output).
 *
 * Creates a function with signature:
 *   void func_name(double* out, double x, double y, ...)
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param exprs      Array of expressions; must not be NULL.
 * @param expr_count Number of expressions.
 * @param variables  Array of input variable names; must not be NULL.
 * @param var_count  Number of variables.
 * @param options    Code generation options; may be NULL for defaults.
 * @param buf        Output buffer; may be NULL to query required size.
 * @param buf_size   Buffer size in bytes.
 * @return           Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_codegen_multi(HalaSymContext*           ctx,
                                        HalaSymExpr**             exprs,
                                        uint32_t                  expr_count,
                                        const char**              variables,
                                        uint32_t                  var_count,
                                        const HalaCodegenOptions* options,
                                        char*                     buf,
                                        int                       buf_size);

/* ═══════════════════════════════════════════════════════════════════
 * Specialized code generation
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Generate code for gradient computation.
 *
 * Creates a function that computes both value and gradient:
 *   void func_name(double* value, double* grad, double x, double y, ...)
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression; must not be NULL.
 * @param variables Array of variable names; must not be NULL.
 * @param var_count Number of variables.
 * @param options   Code generation options; may be NULL for defaults.
 * @param buf       Output buffer; may be NULL to query required size.
 * @param buf_size  Buffer size in bytes.
 * @return          Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_codegen_gradient(HalaSymContext*           ctx,
                                           HalaSymExpr*              expr,
                                           const char**              variables,
                                           uint32_t                  var_count,
                                           const HalaCodegenOptions* options,
                                           char*                     buf,
                                           int                       buf_size);

/**
 * Generate code for Jacobian computation.
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param exprs      Array of expressions; must not be NULL.
 * @param expr_count Number of expressions.
 * @param variables  Array of variable names; must not be NULL.
 * @param var_count  Number of variables.
 * @param options    Code generation options; may be NULL for defaults.
 * @param buf        Output buffer; may be NULL to query required size.
 * @param buf_size   Buffer size in bytes.
 * @return           Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_codegen_jacobian(HalaSymContext*           ctx,
                                           HalaSymExpr**             exprs,
                                           uint32_t                  expr_count,
                                           const char**              variables,
                                           uint32_t                  var_count,
                                           const HalaCodegenOptions* options,
                                           char*                     buf,
                                           int                       buf_size);

/* ═══════════════════════════════════════════════════════════════════
 * Lambda/callable generation
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Opaque compiled function handle.
 */
typedef struct HalaCompiledFunc HalaCompiledFunc;

/**
 * Compile an expression to a callable function (JIT).
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression to compile; must not be NULL.
 * @param variables Array of variable names; must not be NULL.
 * @param var_count Number of variables.
 * @return          Compiled function handle, or NULL on error.
 */
HALA_EXPORT HalaCompiledFunc* hala_sym_compile(HalaSymContext* ctx,
                                                HalaSymExpr*    expr,
                                                const char**    variables,
                                                uint32_t        var_count);

/**
 * Evaluate a compiled function.
 *
 * @param func   Compiled function; must not be NULL.
 * @param inputs Array of input values; must not be NULL.
 * @param count  Number of inputs (must match variable count).
 * @return       Function value.
 */
HALA_EXPORT double hala_sym_compiled_eval(HalaCompiledFunc* func,
                                           const double*     inputs,
                                           uint32_t          count);

/**
 * Destroy a compiled function.
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param func Compiled function; may be NULL (no-op).
 */
HALA_EXPORT void hala_sym_compiled_destroy(HalaSymContext*   ctx,
                                            HalaCompiledFunc* func);

/* ═══════════════════════════════════════════════════════════════════
 * Optimization and CSE
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Optimize an expression for code generation.
 *
 * Applies:
 *   - Common subexpression elimination (CSE)
 *   - Constant folding
 *   - Strength reduction
 *   - Dead code elimination
 *
 * @param ctx  Owning symbolic context; must not be NULL.
 * @param expr Expression to optimize; must not be NULL.
 * @return     Optimized expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_optimize_codegen(HalaSymContext* ctx,
                                                    HalaSymExpr*    expr);

/**
 * Extract common subexpressions for code generation.
 *
 * Returns a list of (temp_var, subexpr) pairs.
 *
 * @param ctx           Owning symbolic context; must not be NULL.
 * @param expr          Expression to analyze; must not be NULL.
 * @param out_subexprs  Output array for subexpressions; may be NULL to query count.
 * @param max_count     Maximum subexpressions to return.
 * @return              Number of common subexpressions found.
 */
HALA_EXPORT int hala_sym_extract_cse(HalaSymContext* ctx,
                                      HalaSymExpr*    expr,
                                      HalaSymExpr**   out_subexprs,
                                      int             max_count);

/* ═══════════════════════════════════════════════════════════════════
 * Format conversion
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Convert expression to LaTeX format.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression; must not be NULL.
 * @param buf      Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return         Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_to_latex(HalaSymContext* ctx,
                                   HalaSymExpr*    expr,
                                   char*           buf,
                                   int             buf_size);

/**
 * Convert expression to MathML format.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression; must not be NULL.
 * @param buf      Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return         Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_to_mathml(HalaSymContext* ctx,
                                    HalaSymExpr*    expr,
                                    char*           buf,
                                    int             buf_size);

/**
 * Convert expression to Mathematica format.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression; must not be NULL.
 * @param buf      Output buffer; may be NULL to query required size.
 * @param buf_size Buffer size in bytes.
 * @return         Number of bytes written (excluding NUL), or -1 on error.
 */
HALA_EXPORT int hala_sym_to_mathematica(HalaSymContext* ctx,
                                         HalaSymExpr*    expr,
                                         char*           buf,
                                         int             buf_size);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_CODEGEN_H */
