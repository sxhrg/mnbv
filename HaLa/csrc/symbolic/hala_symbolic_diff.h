/**
 * hala_symbolic_diff.h - Symbolic differentiation for HaLa
 *
 * Automatic symbolic differentiation with chain rule, product rule,
 * quotient rule, and special function derivatives.
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_DIFF_H
#define HALA_SYMBOLIC_DIFF_H

#include "hala_symbolic_expr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════
 * Symbolic differentiation
 * ═══════════════════════════════════════════════════════════════════ */

/**
 * Compute the symbolic derivative of expr with respect to variable.
 *
 * Implements:
 *   - Power rule: d/dx(x^n) = n*x^(n-1)
 *   - Chain rule: d/dx(f(g(x))) = f'(g(x)) * g'(x)
 *   - Product rule: d/dx(f*g) = f'*g + f*g'
 *   - Quotient rule: d/dx(f/g) = (f'*g - f*g') / g^2
 *   - Trigonometric functions
 *   - Exponential and logarithmic functions
 *   - Special functions
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to differentiate; must not be NULL.
 * @param variable Symbol name to differentiate with respect to; must not be NULL.
 * @return         Derivative expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_diff(HalaSymContext* ctx,
                                        HalaSymExpr*    expr,
                                        const char*     variable);

/**
 * Compute the n-th order derivative.
 *
 * @param ctx      Owning symbolic context; must not be NULL.
 * @param expr     Expression to differentiate; must not be NULL.
 * @param variable Symbol name to differentiate with respect to; must not be NULL.
 * @param order    Order of differentiation (must be >= 1).
 * @return         n-th derivative, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_diff_n(HalaSymContext* ctx,
                                          HalaSymExpr*    expr,
                                          const char*     variable,
                                          uint32_t        order);

/**
 * Compute partial derivative with respect to multiple variables.
 *
 * Example: partial_diff(f, ["x", "y", "x"]) computes ∂³f/∂x²∂y
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Expression to differentiate; must not be NULL.
 * @param variables Array of variable names; must not be NULL when count > 0.
 * @param count     Number of variables (differentiation order).
 * @return          Partial derivative, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_partial_diff(HalaSymContext* ctx,
                                                HalaSymExpr*    expr,
                                                const char**    variables,
                                                uint32_t        count);

/**
 * Compute the gradient (vector of first partial derivatives).
 *
 * Returns a LIST expression containing [∂f/∂x₁, ∂f/∂x₂, ..., ∂f/∂xₙ]
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Scalar expression; must not be NULL.
 * @param variables Array of variable names; must not be NULL when count > 0.
 * @param count     Number of variables.
 * @return          Gradient as LIST expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_gradient(HalaSymContext* ctx,
                                            HalaSymExpr*    expr,
                                            const char**    variables,
                                            uint32_t        count);

/**
 * Compute the Jacobian matrix of a vector-valued function.
 *
 * Given f = [f₁, f₂, ..., fₘ] and variables [x₁, x₂, ..., xₙ],
 * returns MATRIX with J[i][j] = ∂fᵢ/∂xⱼ
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param exprs      Array of expressions (vector components); must not be NULL.
 * @param expr_count Number of expressions (m).
 * @param variables  Array of variable names; must not be NULL when var_count > 0.
 * @param var_count  Number of variables (n).
 * @return           Jacobian as MATRIX expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_jacobian(HalaSymContext* ctx,
                                            HalaSymExpr**   exprs,
                                            uint32_t        expr_count,
                                            const char**    variables,
                                            uint32_t        var_count);

/**
 * Compute the Hessian matrix (matrix of second partial derivatives).
 *
 * Returns MATRIX with H[i][j] = ∂²f/∂xᵢ∂xⱼ
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Scalar expression; must not be NULL.
 * @param variables Array of variable names; must not be NULL when count > 0.
 * @param count     Number of variables.
 * @return          Hessian as MATRIX expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_hessian(HalaSymContext* ctx,
                                           HalaSymExpr*    expr,
                                           const char**    variables,
                                           uint32_t        count);

/**
 * Compute the divergence of a vector field.
 *
 * Given F = [F₁, F₂, ..., Fₙ], returns ∂F₁/∂x₁ + ∂F₂/∂x₂ + ... + ∂Fₙ/∂xₙ
 *
 * @param ctx        Owning symbolic context; must not be NULL.
 * @param exprs      Array of vector field components; must not be NULL.
 * @param count      Number of components (must equal number of variables).
 * @param variables  Array of variable names; must not be NULL when count > 0.
 * @return           Divergence as scalar expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_divergence(HalaSymContext* ctx,
                                              HalaSymExpr**   exprs,
                                              uint32_t        count,
                                              const char**    variables);

/**
 * Compute the curl of a 3D vector field.
 *
 * Given F = [Fₓ, Fᵧ, Fᵤ], returns [∂Fᵤ/∂y - ∂Fᵧ/∂z, ∂Fₓ/∂z - ∂Fᵤ/∂x, ∂Fᵧ/∂x - ∂Fₓ/∂y]
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param exprs     Array of 3 vector field components; must not be NULL.
 * @param variables Array of 3 variable names [x, y, z]; must not be NULL.
 * @return          Curl as LIST expression with 3 components, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_curl(HalaSymContext* ctx,
                                        HalaSymExpr**   exprs,
                                        const char**    variables);

/**
 * Compute the Laplacian (divergence of gradient).
 *
 * Returns ∂²f/∂x₁² + ∂²f/∂x₂² + ... + ∂²f/∂xₙ²
 *
 * @param ctx       Owning symbolic context; must not be NULL.
 * @param expr      Scalar expression; must not be NULL.
 * @param variables Array of variable names; must not be NULL when count > 0.
 * @param count     Number of variables.
 * @return          Laplacian as scalar expression, or NULL on error.
 */
HALA_EXPORT HalaSymExpr* hala_sym_laplacian(HalaSymContext* ctx,
                                             HalaSymExpr*    expr,
                                             const char**    variables,
                                             uint32_t        count);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_DIFF_H */
