/**
 * hala_modeling.h - Constraint modeling language interface
 *
 * Provides high-level algebraic modeling capabilities similar to AMPL/GAMS:
 * - Variable and constraint declaration
 * - Expression building
 * - Automatic differentiation integration
 * - Model export/import
 */
#ifndef HALA_MODELING_H
#define HALA_MODELING_H

#include "hala_optim_base.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ═══════════════════════════════════════════════════════════════════════════
 * Expression types
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef enum {
    HALA_EXPR_CONSTANT,
    HALA_EXPR_VARIABLE,
    HALA_EXPR_ADD,
    HALA_EXPR_SUB,
    HALA_EXPR_MUL,
    HALA_EXPR_DIV,
    HALA_EXPR_POW,
    HALA_EXPR_NEG,
    HALA_EXPR_SUM,
    HALA_EXPR_PROD
} hala_expr_type_t;

typedef struct hala_expr_t hala_expr_t;

struct hala_expr_t {
    hala_expr_type_t type;
    union {
        double          constant;
        int64_t         var_index;
        struct {
            hala_expr_t* left;
            hala_expr_t* right;
        } binary;
        struct {
            hala_expr_t** terms;
            int64_t       n_terms;
        } nary;
    } data;
    hala_pool_t* _pool;
};

/* ═══════════════════════════════════════════════════════════════════════════
 * Model builder
 * ═══════════════════════════════════════════════════════════════════════════ */

typedef struct {
    int64_t             n_vars;
    int64_t             n_constraints;
    hala_expr_t*        objective;
    hala_expr_t**       constraints;
    hala_constraint_type_t* con_types;
    double*             con_rhs;
    hala_var_bounds_t*  var_bounds;
    const char**        var_names;
    const char**        con_names;
    hala_pool_t*        _pool;
} hala_model_builder_t;

/* ═══════════════════════════════════════════════════════════════════════════
 * Model builder API
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_model_builder_t* hala_model_builder_create(void);
HALA_EXPORT void hala_model_builder_free(hala_model_builder_t* builder);

/**
 * Add a variable to the model
 */
HALA_EXPORT int64_t hala_model_add_var(
    hala_model_builder_t* builder,
    double                lower,
    double                upper,
    hala_var_type_t       type,
    const char*           name
);

/**
 * Add a constraint to the model
 */
HALA_EXPORT hala_status_t hala_model_add_constraint(
    hala_model_builder_t*   builder,
    hala_expr_t*            expr,
    hala_constraint_type_t  type,
    double                  rhs,
    const char*             name
);

/**
 * Set objective function
 */
HALA_EXPORT hala_status_t hala_model_set_objective(
    hala_model_builder_t* builder,
    hala_expr_t*          expr,
    int32_t               sense  /* 1 = minimize, -1 = maximize */
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Expression building
 * ═══════════════════════════════════════════════════════════════════════════ */

HALA_EXPORT hala_expr_t* hala_expr_constant(double value);
HALA_EXPORT hala_expr_t* hala_expr_variable(int64_t var_index);
HALA_EXPORT hala_expr_t* hala_expr_add(hala_expr_t* left, hala_expr_t* right);
HALA_EXPORT hala_expr_t* hala_expr_sub(hala_expr_t* left, hala_expr_t* right);
HALA_EXPORT hala_expr_t* hala_expr_mul(hala_expr_t* left, hala_expr_t* right);
HALA_EXPORT hala_expr_t* hala_expr_div(hala_expr_t* left, hala_expr_t* right);
HALA_EXPORT hala_expr_t* hala_expr_pow(hala_expr_t* base, hala_expr_t* exponent);
HALA_EXPORT hala_expr_t* hala_expr_neg(hala_expr_t* expr);
HALA_EXPORT hala_expr_t* hala_expr_sum(hala_expr_t** terms, int64_t n_terms);

HALA_EXPORT void hala_expr_free(hala_expr_t* expr);

/**
 * Evaluate expression at given point
 */
HALA_EXPORT double hala_expr_eval(const hala_expr_t* expr, const double* x);

/**
 * Compute gradient of expression
 */
HALA_EXPORT hala_status_t hala_expr_gradient(
    const hala_expr_t* expr,
    const double*      x,
    int64_t            n,
    double*            grad
);

/* ═══════════════════════════════════════════════════════════════════════════
 * Model compilation
 * ═══════════════════════════════════════════════════════════════════════════ */

/**
 * Compile model to LP
 */
HALA_EXPORT hala_lp_model_t* hala_model_compile_to_lp(
    const hala_model_builder_t* builder
);

/**
 * Compile model to QP
 */
HALA_EXPORT hala_qp_model_t* hala_model_compile_to_qp(
    const hala_model_builder_t* builder
);

/**
 * Compile model to NLP
 */
HALA_EXPORT hala_nlp_problem_t* hala_model_compile_to_nlp(
    const hala_model_builder_t* builder
);

#ifdef __cplusplus
}
#endif

#endif /* HALA_MODELING_H */
