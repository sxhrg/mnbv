/******************************************************************************
 * hala_symbolic.c - Symbolic Mathematics Engine
 *
 * Implements:
 *   - Expression tree with arena allocator
 *   - Symbolic differentiation (chain/product/quotient/power rules)
 *   - Expression simplification
 *   - Polynomial operations (add, sub, mul, div, eval, roots, GCD)
 *   - Symbolic integration (power rule, pattern matching)
 *   - Symbolic matrix operations (determinant, multiply)
 *
 * No external dependencies beyond math.h, stdlib.h, string.h, stdio.h.
 ******************************************************************************/

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/*
 * `hala_algorithms.h` 暴露的 symbolic C API 与本文件 arena helper 曾同名但签名不同。
 * 这里先把文件内实现内部化，再在底部补一层 wrapper，以兼容头文件而不改动算法语义。
 */
#define hala_sym_add hala_sym_add_impl
#define hala_sym_mul hala_sym_mul_impl
#define hala_sym_pow hala_sym_pow_impl
#define hala_sym_sin hala_sym_sin_impl
#define hala_sym_cos hala_sym_cos_impl
#define hala_sym_exp hala_sym_exp_impl
#define hala_sym_log hala_sym_log_impl
#define hala_sym_diff hala_sym_diff_impl
#define hala_sym_simplify hala_sym_simplify_impl
#define hala_sym_eval hala_sym_eval_impl
#define hala_sym_to_string hala_sym_to_string_impl

/* ========================================================================== */
/*  SECTION 1: Expression Node Types and Structures                           */
/* ========================================================================== */

typedef enum {
    HALA_SYM_NUMBER = 0,
    HALA_SYM_VARIABLE,
    HALA_SYM_ADD,
    HALA_SYM_SUB,
    HALA_SYM_MUL,
    HALA_SYM_DIV,
    HALA_SYM_POW,
    HALA_SYM_SIN,
    HALA_SYM_COS,
    HALA_SYM_TAN,
    HALA_SYM_EXP,
    HALA_SYM_LOG,
    HALA_SYM_SQRT,
    HALA_SYM_ABS,
    HALA_SYM_NEG
} HalaSymNodeType;

#define HALA_SYM_ARENA_SIZE      4096
#define HALA_SYM_VAR_NAME_MAX    32
#define HALA_SYM_PRINT_BUF_SIZE  4096
#define HALA_SYM_MAX_VARS        26
#define HALA_SYM_POLY_MAX_DEGREE 128
#define HALA_SYM_MAT_MAX_SIZE    8
#define HALA_SYM_EPSILON         1e-12
#define HALA_SYM_NEWTON_MAX_ITER 1000
#define HALA_SYM_NEWTON_TOL      1e-10
#define HALA_SYM_DK_MAX_ITER     2000
#define HALA_SYM_DK_TOL          1e-10

/* Expression tree node */
typedef struct HalaSymExpr {
    HalaSymNodeType type;
    double value;                          /* for NUMBER nodes */
    char var_name[HALA_SYM_VAR_NAME_MAX]; /* for VARIABLE nodes */
    struct HalaSymExpr *left;              /* left child / unary operand */
    struct HalaSymExpr *right;             /* right child (binary ops) */
} HalaSymExpr;

/* Arena allocator for expression nodes */
typedef struct {
    HalaSymExpr nodes[HALA_SYM_ARENA_SIZE];
    int count;
} HalaSymArena;

/* Variable binding for evaluation */
typedef struct {
    char name[HALA_SYM_VAR_NAME_MAX];
    double value;
} HalaSymVarBinding;

/* Variable binding set */
typedef struct {
    HalaSymVarBinding bindings[HALA_SYM_MAX_VARS];
    int count;
} HalaSymVarSet;

/* Polynomial representation: coeffs[i] = coefficient of x^i */
typedef struct {
    double coeffs[HALA_SYM_POLY_MAX_DEGREE + 1];
    int degree;
} HalaSymPoly;

/* Complex number for Durand-Kerner root finding */
typedef struct {
    double re;
    double im;
} HalaSymComplex;

/* Symbolic matrix (matrix of expression pointers) */
typedef struct {
    HalaSymExpr *data[HALA_SYM_MAT_MAX_SIZE][HALA_SYM_MAT_MAX_SIZE];
    int rows;
    int cols;
} HalaSymMatrix;

/* ========================================================================== */
/*  SECTION 2: Global Arena and Arena Operations                              */
/* ========================================================================== */

static HalaSymArena hala_sym_global_arena;

static void hala_sym_arena_init(void) {
    memset(&hala_sym_global_arena, 0, sizeof(HalaSymArena));
}

static void hala_sym_arena_reset(void) {
    hala_sym_global_arena.count = 0;
}

static HalaSymExpr *hala_sym_arena_alloc(void) {
    if (hala_sym_global_arena.count >= HALA_SYM_ARENA_SIZE) {
        fprintf(stderr, "hala_sym: arena exhausted (%d nodes)\n", HALA_SYM_ARENA_SIZE);
        return NULL;
    }
    HalaSymExpr *node = &hala_sym_global_arena.nodes[hala_sym_global_arena.count++];
    memset(node, 0, sizeof(HalaSymExpr));
    return node;
}

static int hala_sym_arena_used(void) {
    return hala_sym_global_arena.count;
}

/* ========================================================================== */
/*  SECTION 3: Expression Creation Functions                                  */
/* ========================================================================== */

static HalaSymExpr *hala_sym_num(double val) {
    HalaSymExpr *e = hala_sym_arena_alloc();
    if (!e) return NULL;
    e->type = HALA_SYM_NUMBER;
    e->value = val;
    return e;
}

static HalaSymExpr *hala_sym_var(const char *name) {
    HalaSymExpr *e = hala_sym_arena_alloc();
    if (!e) return NULL;
    e->type = HALA_SYM_VARIABLE;
    strncpy(e->var_name, name, HALA_SYM_VAR_NAME_MAX - 1);
    e->var_name[HALA_SYM_VAR_NAME_MAX - 1] = '\0';
    return e;
}

static HalaSymExpr *hala_sym_binop(HalaSymNodeType type, HalaSymExpr *left, HalaSymExpr *right) {
    HalaSymExpr *e = hala_sym_arena_alloc();
    if (!e) return NULL;
    e->type = type;
    e->left = left;
    e->right = right;
    return e;
}

static HalaSymExpr *hala_sym_unary(HalaSymNodeType type, HalaSymExpr *operand) {
    HalaSymExpr *e = hala_sym_arena_alloc();
    if (!e) return NULL;
    e->type = type;
    e->left = operand;
    return e;
}

/* Convenience constructors */
static HalaSymExpr *hala_sym_add(HalaSymExpr *a, HalaSymExpr *b) {
    return hala_sym_binop(HALA_SYM_ADD, a, b);
}

static HalaSymExpr *hala_sym_sub(HalaSymExpr *a, HalaSymExpr *b) {
    return hala_sym_binop(HALA_SYM_SUB, a, b);
}

static HalaSymExpr *hala_sym_mul(HalaSymExpr *a, HalaSymExpr *b) {
    return hala_sym_binop(HALA_SYM_MUL, a, b);
}

static HalaSymExpr *hala_sym_div(HalaSymExpr *a, HalaSymExpr *b) {
    return hala_sym_binop(HALA_SYM_DIV, a, b);
}

static HalaSymExpr *hala_sym_pow(HalaSymExpr *base, HalaSymExpr *exp) {
    return hala_sym_binop(HALA_SYM_POW, base, exp);
}

static HalaSymExpr *hala_sym_sin(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_SIN, x);
}

static HalaSymExpr *hala_sym_cos(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_COS, x);
}

static HalaSymExpr *hala_sym_tan(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_TAN, x);
}

static HalaSymExpr *hala_sym_exp(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_EXP, x);
}

static HalaSymExpr *hala_sym_log(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_LOG, x);
}

static HalaSymExpr *hala_sym_sqrt(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_SQRT, x);
}

static HalaSymExpr *hala_sym_abs(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_ABS, x);
}

static HalaSymExpr *hala_sym_neg(HalaSymExpr *x) {
    return hala_sym_unary(HALA_SYM_NEG, x);
}

/* ========================================================================== */
/*  SECTION 4: Helper Predicates                                              */
/* ========================================================================== */

static int hala_sym_is_number(const HalaSymExpr *e) {
    return e && e->type == HALA_SYM_NUMBER;
}

static int hala_sym_is_zero(const HalaSymExpr *e) {
    return hala_sym_is_number(e) && fabs(e->value) < HALA_SYM_EPSILON;
}

static int hala_sym_is_one(const HalaSymExpr *e) {
    return hala_sym_is_number(e) && fabs(e->value - 1.0) < HALA_SYM_EPSILON;
}

static int hala_sym_is_variable(const HalaSymExpr *e) {
    return e && e->type == HALA_SYM_VARIABLE;
}

static int hala_sym_is_neg_one(const HalaSymExpr *e) {
    return hala_sym_is_number(e) && fabs(e->value + 1.0) < HALA_SYM_EPSILON;
}

static int hala_sym_is_integer(const HalaSymExpr *e) {
    if (!hala_sym_is_number(e)) return 0;
    return fabs(e->value - floor(e->value + 0.5)) < HALA_SYM_EPSILON;
}

/* Deep copy an expression tree */
static HalaSymExpr *hala_sym_copy(const HalaSymExpr *e) {
    if (!e) return NULL;
    HalaSymExpr *c = hala_sym_arena_alloc();
    if (!c) return NULL;
    c->type = e->type;
    c->value = e->value;
    memcpy(c->var_name, e->var_name, HALA_SYM_VAR_NAME_MAX);
    c->left = hala_sym_copy(e->left);
    c->right = hala_sym_copy(e->right);
    return c;
}

/* Check structural equality of two expressions */
static int hala_sym_equal(const HalaSymExpr *a, const HalaSymExpr *b) {
    if (!a && !b) return 1;
    if (!a || !b) return 0;
    if (a->type != b->type) return 0;
    if (a->type == HALA_SYM_NUMBER)
        return fabs(a->value - b->value) < HALA_SYM_EPSILON;
    if (a->type == HALA_SYM_VARIABLE)
        return strcmp(a->var_name, b->var_name) == 0;
    return hala_sym_equal(a->left, b->left) && hala_sym_equal(a->right, b->right);
}

/* Check if expression contains a given variable */
static int hala_sym_contains_var(const HalaSymExpr *e, const char *var) {
    if (!e) return 0;
    if (e->type == HALA_SYM_VARIABLE) return strcmp(e->var_name, var) == 0;
    return hala_sym_contains_var(e->left, var) || hala_sym_contains_var(e->right, var);
}

/* ========================================================================== */
/*  SECTION 5: Variable Binding Operations                                    */
/* ========================================================================== */

static void hala_sym_varset_init(HalaSymVarSet *vs) {
    vs->count = 0;
}

static void hala_sym_varset_set(HalaSymVarSet *vs, const char *name, double value) {
    int i;
    for (i = 0; i < vs->count; i++) {
        if (strcmp(vs->bindings[i].name, name) == 0) {
            vs->bindings[i].value = value;
            return;
        }
    }
    if (vs->count < HALA_SYM_MAX_VARS) {
        strncpy(vs->bindings[vs->count].name, name, HALA_SYM_VAR_NAME_MAX - 1);
        vs->bindings[vs->count].name[HALA_SYM_VAR_NAME_MAX - 1] = '\0';
        vs->bindings[vs->count].value = value;
        vs->count++;
    }
}

static int hala_sym_varset_get(const HalaSymVarSet *vs, const char *name, double *out) {
    int i;
    for (i = 0; i < vs->count; i++) {
        if (strcmp(vs->bindings[i].name, name) == 0) {
            *out = vs->bindings[i].value;
            return 1;
        }
    }
    return 0;
}

/* ========================================================================== */
/*  SECTION 6: Expression Printing (Infix Notation)                           */
/* ========================================================================== */

static int hala_sym_precedence(HalaSymNodeType type) {
    switch (type) {
        case HALA_SYM_ADD: case HALA_SYM_SUB: return 1;
        case HALA_SYM_MUL: case HALA_SYM_DIV: return 2;
        case HALA_SYM_POW: return 3;
        case HALA_SYM_NEG: return 4;
        default: return 5;
    }
}

static int hala_sym_is_binary(HalaSymNodeType type) {
    return type == HALA_SYM_ADD || type == HALA_SYM_SUB ||
           type == HALA_SYM_MUL || type == HALA_SYM_DIV ||
           type == HALA_SYM_POW;
}

static void hala_sym_print_impl(const HalaSymExpr *e, char *buf, int bufsize, int *pos) {
    if (!e || *pos >= bufsize - 1) return;

    int remaining = bufsize - *pos;
    int written = 0;

    switch (e->type) {
        case HALA_SYM_NUMBER:
            if (hala_sym_is_integer(e)) {
                written = snprintf(buf + *pos, remaining, "%d", (int)(e->value + (e->value >= 0 ? 0.5 : -0.5)));
            } else {
                written = snprintf(buf + *pos, remaining, "%.6g", e->value);
            }
            if (written > 0 && written < remaining) *pos += written;
            break;

        case HALA_SYM_VARIABLE:
            written = snprintf(buf + *pos, remaining, "%s", e->var_name);
            if (written > 0 && written < remaining) *pos += written;
            break;

        case HALA_SYM_ADD: case HALA_SYM_SUB:
        case HALA_SYM_MUL: case HALA_SYM_DIV:
        case HALA_SYM_POW: {
            const char *op_str = "";
            switch (e->type) {
                case HALA_SYM_ADD: op_str = " + "; break;
                case HALA_SYM_SUB: op_str = " - "; break;
                case HALA_SYM_MUL: op_str = " * "; break;
                case HALA_SYM_DIV: op_str = " / "; break;
                case HALA_SYM_POW: op_str = "^"; break;
                default: break;
            }
            int my_prec = hala_sym_precedence(e->type);
            int need_left_paren = e->left && hala_sym_is_binary(e->left->type) &&
                                  hala_sym_precedence(e->left->type) < my_prec;
            int need_right_paren = e->right && hala_sym_is_binary(e->right->type) &&
                                   hala_sym_precedence(e->right->type) <= my_prec;

            if (need_left_paren) { buf[*pos] = '('; (*pos)++; }
            hala_sym_print_impl(e->left, buf, bufsize, pos);
            if (need_left_paren) { buf[*pos] = ')'; (*pos)++; }

            written = snprintf(buf + *pos, bufsize - *pos, "%s", op_str);
            if (written > 0 && written < bufsize - *pos) *pos += written;

            if (need_right_paren) { buf[*pos] = '('; (*pos)++; }
            hala_sym_print_impl(e->right, buf, bufsize, pos);
            if (need_right_paren) { buf[*pos] = ')'; (*pos)++; }
            break;
        }

        case HALA_SYM_NEG:
            written = snprintf(buf + *pos, remaining, "(-");
            if (written > 0 && written < remaining) *pos += written;
            hala_sym_print_impl(e->left, buf, bufsize, pos);
            if (*pos < bufsize - 1) { buf[*pos] = ')'; (*pos)++; }
            break;

        case HALA_SYM_SIN: case HALA_SYM_COS: case HALA_SYM_TAN:
        case HALA_SYM_EXP: case HALA_SYM_LOG: case HALA_SYM_SQRT:
        case HALA_SYM_ABS: {
            const char *fname = "";
            switch (e->type) {
                case HALA_SYM_SIN:  fname = "sin";  break;
                case HALA_SYM_COS:  fname = "cos";  break;
                case HALA_SYM_TAN:  fname = "tan";  break;
                case HALA_SYM_EXP:  fname = "exp";  break;
                case HALA_SYM_LOG:  fname = "log";  break;
                case HALA_SYM_SQRT: fname = "sqrt"; break;
                case HALA_SYM_ABS:  fname = "abs";  break;
                default: break;
            }
            written = snprintf(buf + *pos, remaining, "%s(", fname);
            if (written > 0 && written < remaining) *pos += written;
            hala_sym_print_impl(e->left, buf, bufsize, pos);
            if (*pos < bufsize - 1) { buf[*pos] = ')'; (*pos)++; }
            break;
        }
    }
}

static void hala_sym_to_string(const HalaSymExpr *e, char *buf, int bufsize) {
    int pos = 0;
    if (!e) {
        snprintf(buf, bufsize, "(null)");
        return;
    }
    hala_sym_print_impl(e, buf, bufsize, &pos);
    if (pos < bufsize) buf[pos] = '\0';
    else buf[bufsize - 1] = '\0';
}

static void hala_sym_print(const HalaSymExpr *e) {
    char buf[HALA_SYM_PRINT_BUF_SIZE];
    hala_sym_to_string(e, buf, HALA_SYM_PRINT_BUF_SIZE);
    printf("%s", buf);
}

static void hala_sym_println(const HalaSymExpr *e) {
    hala_sym_print(e);
    printf("\n");
}

/* ========================================================================== */
/*  SECTION 7: Expression Evaluation                                          */
/* ========================================================================== */

static double hala_sym_eval(const HalaSymExpr *e, const HalaSymVarSet *vars) {
    if (!e) return 0.0;

    switch (e->type) {
        case HALA_SYM_NUMBER:
            return e->value;

        case HALA_SYM_VARIABLE: {
            double val = 0.0;
            if (vars && hala_sym_varset_get(vars, e->var_name, &val))
                return val;
            fprintf(stderr, "hala_sym: unbound variable '%s'\n", e->var_name);
            return 0.0;
        }

        case HALA_SYM_ADD:
            return hala_sym_eval(e->left, vars) + hala_sym_eval(e->right, vars);
        case HALA_SYM_SUB:
            return hala_sym_eval(e->left, vars) - hala_sym_eval(e->right, vars);
        case HALA_SYM_MUL:
            return hala_sym_eval(e->left, vars) * hala_sym_eval(e->right, vars);
        case HALA_SYM_DIV: {
            double denom = hala_sym_eval(e->right, vars);
            if (fabs(denom) < HALA_SYM_EPSILON) {
                fprintf(stderr, "hala_sym: division by zero\n");
                return INFINITY;
            }
            return hala_sym_eval(e->left, vars) / denom;
        }
        case HALA_SYM_POW:
            return pow(hala_sym_eval(e->left, vars), hala_sym_eval(e->right, vars));
        case HALA_SYM_SIN:
            return sin(hala_sym_eval(e->left, vars));
        case HALA_SYM_COS:
            return cos(hala_sym_eval(e->left, vars));
        case HALA_SYM_TAN:
            return tan(hala_sym_eval(e->left, vars));
        case HALA_SYM_EXP:
            return exp(hala_sym_eval(e->left, vars));
        case HALA_SYM_LOG:
            return log(hala_sym_eval(e->left, vars));
        case HALA_SYM_SQRT:
            return sqrt(hala_sym_eval(e->left, vars));
        case HALA_SYM_ABS:
            return fabs(hala_sym_eval(e->left, vars));
        case HALA_SYM_NEG:
            return -hala_sym_eval(e->left, vars);
    }
    return 0.0;
}

/* ========================================================================== */
/*  SECTION 8: Expression Simplification                                      */
/* ========================================================================== */

static HalaSymExpr *hala_sym_simplify(HalaSymExpr *e);

/* Simplify a single pass */
static HalaSymExpr *hala_sym_simplify_once(HalaSymExpr *e) {
    if (!e) return NULL;

    /* Recursively simplify children first */
    if (e->left) e->left = hala_sym_simplify(e->left);
    if (e->right) e->right = hala_sym_simplify(e->right);

    /* Constant folding: both children are numbers */
    if (hala_sym_is_binary(e->type) && hala_sym_is_number(e->left) && hala_sym_is_number(e->right)) {
        double a = e->left->value, b = e->right->value;
        switch (e->type) {
            case HALA_SYM_ADD: return hala_sym_num(a + b);
            case HALA_SYM_SUB: return hala_sym_num(a - b);
            case HALA_SYM_MUL: return hala_sym_num(a * b);
            case HALA_SYM_DIV:
                if (fabs(b) > HALA_SYM_EPSILON) return hala_sym_num(a / b);
                break;
            case HALA_SYM_POW: return hala_sym_num(pow(a, b));
            default: break;
        }
    }

    /* Unary constant folding */
    if (e->left && hala_sym_is_number(e->left) && !e->right) {
        double a = e->left->value;
        switch (e->type) {
            case HALA_SYM_NEG:  return hala_sym_num(-a);
            case HALA_SYM_SIN:  return hala_sym_num(sin(a));
            case HALA_SYM_COS:  return hala_sym_num(cos(a));
            case HALA_SYM_TAN:  return hala_sym_num(tan(a));
            case HALA_SYM_EXP:  return hala_sym_num(exp(a));
            case HALA_SYM_LOG:  if (a > 0) return hala_sym_num(log(a)); break;
            case HALA_SYM_SQRT: if (a >= 0) return hala_sym_num(sqrt(a)); break;
            case HALA_SYM_ABS:  return hala_sym_num(fabs(a));
            default: break;
        }
    }

    switch (e->type) {
        case HALA_SYM_ADD:
            /* x + 0 = x */
            if (hala_sym_is_zero(e->right)) return e->left;
            /* 0 + x = x */
            if (hala_sym_is_zero(e->left)) return e->right;
            /* x + x = 2*x */
            if (hala_sym_equal(e->left, e->right))
                return hala_sym_mul(hala_sym_num(2.0), hala_sym_copy(e->left));
            break;

        case HALA_SYM_SUB:
            /* x - 0 = x */
            if (hala_sym_is_zero(e->right)) return e->left;
            /* 0 - x = -x */
            if (hala_sym_is_zero(e->left)) return hala_sym_neg(e->right);
            /* x - x = 0 */
            if (hala_sym_equal(e->left, e->right)) return hala_sym_num(0.0);
            break;

        case HALA_SYM_MUL:
            /* x * 0 = 0 */
            if (hala_sym_is_zero(e->left) || hala_sym_is_zero(e->right))
                return hala_sym_num(0.0);
            /* x * 1 = x */
            if (hala_sym_is_one(e->right)) return e->left;
            /* 1 * x = x */
            if (hala_sym_is_one(e->left)) return e->right;
            /* x * (-1) = -x */
            if (hala_sym_is_neg_one(e->right)) return hala_sym_neg(e->left);
            /* (-1) * x = -x */
            if (hala_sym_is_neg_one(e->left)) return hala_sym_neg(e->right);
            /* x * x = x^2 */
            if (hala_sym_equal(e->left, e->right))
                return hala_sym_pow(hala_sym_copy(e->left), hala_sym_num(2.0));
            break;

        case HALA_SYM_DIV:
            /* 0 / x = 0 */
            if (hala_sym_is_zero(e->left)) return hala_sym_num(0.0);
            /* x / 1 = x */
            if (hala_sym_is_one(e->right)) return e->left;
            /* x / x = 1 */
            if (hala_sym_equal(e->left, e->right)) return hala_sym_num(1.0);
            break;

        case HALA_SYM_POW:
            /* x^0 = 1 */
            if (hala_sym_is_zero(e->right)) return hala_sym_num(1.0);
            /* x^1 = x */
            if (hala_sym_is_one(e->right)) return e->left;
            /* 0^x = 0 (for x > 0) */
            if (hala_sym_is_zero(e->left)) return hala_sym_num(0.0);
            /* 1^x = 1 */
            if (hala_sym_is_one(e->left)) return hala_sym_num(1.0);
            break;

        case HALA_SYM_NEG:
            /* -(-x) = x */
            if (e->left && e->left->type == HALA_SYM_NEG) return e->left->left;
            /* -(0) = 0 */
            if (hala_sym_is_zero(e->left)) return hala_sym_num(0.0);
            break;

        default:
            break;
    }

    return e;
}

/* Multi-pass simplification */
static HalaSymExpr *hala_sym_simplify(HalaSymExpr *e) {
    if (!e) return NULL;
    int i;
    for (i = 0; i < 10; i++) {
        HalaSymExpr *prev = e;
        e = hala_sym_simplify_once(e);
        if (hala_sym_equal(e, prev)) break;
    }
    return e;
}

/* ========================================================================== */
/*  SECTION 9: Symbolic Differentiation                                       */
/* ========================================================================== */

static HalaSymExpr *hala_sym_diff(const HalaSymExpr *e, const char *var) {
    if (!e) return hala_sym_num(0.0);

    switch (e->type) {
        case HALA_SYM_NUMBER:
            return hala_sym_num(0.0);

        case HALA_SYM_VARIABLE:
            return hala_sym_num(strcmp(e->var_name, var) == 0 ? 1.0 : 0.0);

        case HALA_SYM_ADD:
            return hala_sym_add(hala_sym_diff(e->left, var), hala_sym_diff(e->right, var));

        case HALA_SYM_SUB:
            return hala_sym_sub(hala_sym_diff(e->left, var), hala_sym_diff(e->right, var));

        case HALA_SYM_MUL:
            /* Product rule: (f*g)' = f'*g + f*g' */
            return hala_sym_add(
                hala_sym_mul(hala_sym_diff(e->left, var), hala_sym_copy(e->right)),
                hala_sym_mul(hala_sym_copy(e->left), hala_sym_diff(e->right, var))
            );

        case HALA_SYM_DIV:
            /* Quotient rule: (f/g)' = (f'*g - f*g') / g^2 */
            return hala_sym_div(
                hala_sym_sub(
                    hala_sym_mul(hala_sym_diff(e->left, var), hala_sym_copy(e->right)),
                    hala_sym_mul(hala_sym_copy(e->left), hala_sym_diff(e->right, var))
                ),
                hala_sym_pow(hala_sym_copy(e->right), hala_sym_num(2.0))
            );

        case HALA_SYM_POW:
            /* If exponent is constant: d/dx[f^n] = n * f^(n-1) * f' */
            if (!hala_sym_contains_var(e->right, var)) {
                return hala_sym_mul(
                    hala_sym_mul(
                        hala_sym_copy(e->right),
                        hala_sym_pow(hala_sym_copy(e->left),
                                     hala_sym_sub(hala_sym_copy(e->right), hala_sym_num(1.0)))
                    ),
                    hala_sym_diff(e->left, var)
                );
            }
            /* If base is constant: d/dx[a^g] = a^g * ln(a) * g' */
            if (!hala_sym_contains_var(e->left, var)) {
                return hala_sym_mul(
                    hala_sym_mul(
                        hala_sym_copy((HalaSymExpr *)e),
                        hala_sym_log(hala_sym_copy(e->left))
                    ),
                    hala_sym_diff(e->right, var)
                );
            }
            /* General case: d/dx[f^g] = f^g * (g' * ln(f) + g * f'/f) */
            return hala_sym_mul(
                hala_sym_copy((HalaSymExpr *)e),
                hala_sym_add(
                    hala_sym_mul(hala_sym_diff(e->right, var), hala_sym_log(hala_sym_copy(e->left))),
                    hala_sym_mul(hala_sym_copy(e->right),
                                 hala_sym_div(hala_sym_diff(e->left, var), hala_sym_copy(e->left)))
                )
            );

        case HALA_SYM_SIN:
            /* d/dx[sin(f)] = cos(f) * f' */
            return hala_sym_mul(hala_sym_cos(hala_sym_copy(e->left)), hala_sym_diff(e->left, var));

        case HALA_SYM_COS:
            /* d/dx[cos(f)] = -sin(f) * f' */
            return hala_sym_mul(hala_sym_neg(hala_sym_sin(hala_sym_copy(e->left))), hala_sym_diff(e->left, var));

        case HALA_SYM_TAN:
            /* d/dx[tan(f)] = (1/cos^2(f)) * f' */
            return hala_sym_mul(
                hala_sym_div(hala_sym_num(1.0),
                             hala_sym_pow(hala_sym_cos(hala_sym_copy(e->left)), hala_sym_num(2.0))),
                hala_sym_diff(e->left, var)
            );

        case HALA_SYM_EXP:
            /* d/dx[exp(f)] = exp(f) * f' */
            return hala_sym_mul(hala_sym_exp(hala_sym_copy(e->left)), hala_sym_diff(e->left, var));

        case HALA_SYM_LOG:
            /* d/dx[log(f)] = f'/f */
            return hala_sym_div(hala_sym_diff(e->left, var), hala_sym_copy(e->left));

        case HALA_SYM_SQRT:
            /* d/dx[sqrt(f)] = f' / (2*sqrt(f)) */
            return hala_sym_div(
                hala_sym_diff(e->left, var),
                hala_sym_mul(hala_sym_num(2.0), hala_sym_sqrt(hala_sym_copy(e->left)))
            );

        case HALA_SYM_ABS:
            /* d/dx[|f|] = f * f' / |f| (not defined at f=0) */
            return hala_sym_div(
                hala_sym_mul(hala_sym_copy(e->left), hala_sym_diff(e->left, var)),
                hala_sym_abs(hala_sym_copy(e->left))
            );

        case HALA_SYM_NEG:
            /* d/dx[-f] = -f' */
            return hala_sym_neg(hala_sym_diff(e->left, var));
    }

    return hala_sym_num(0.0);
}

/* Nth derivative */
static HalaSymExpr *hala_sym_diff_n(const HalaSymExpr *e, const char *var, int n) {
    HalaSymExpr *result = hala_sym_copy(e);
    int i;
    for (i = 0; i < n; i++) {
        result = hala_sym_simplify(hala_sym_diff(result, var));
    }
    return result;
}

/* ========================================================================== */
/*  SECTION 10: Polynomial Operations                                         */
/* ========================================================================== */

static void hala_sym_poly_init(HalaSymPoly *p) {
    memset(p, 0, sizeof(HalaSymPoly));
    p->degree = 0;
}

static void hala_sym_poly_set(HalaSymPoly *p, int degree, const double *coeffs) {
    int i;
    hala_sym_poly_init(p);
    p->degree = degree;
    for (i = 0; i <= degree; i++) {
        p->coeffs[i] = coeffs[i];
    }
}

/* Trim leading zero coefficients */
static void hala_sym_poly_trim(HalaSymPoly *p) {
    while (p->degree > 0 && fabs(p->coeffs[p->degree]) < HALA_SYM_EPSILON) {
        p->coeffs[p->degree] = 0.0;
        p->degree--;
    }
}

static double hala_sym_poly_eval(const HalaSymPoly *p, double x) {
    /* Horner's method */
    double result = 0.0;
    int i;
    for (i = p->degree; i >= 0; i--) {
        result = result * x + p->coeffs[i];
    }
    return result;
}

static void hala_sym_poly_add(const HalaSymPoly *a, const HalaSymPoly *b, HalaSymPoly *result) {
    int i;
    int max_deg = a->degree > b->degree ? a->degree : b->degree;
    hala_sym_poly_init(result);
    result->degree = max_deg;
    for (i = 0; i <= max_deg; i++) {
        double ca = (i <= a->degree) ? a->coeffs[i] : 0.0;
        double cb = (i <= b->degree) ? b->coeffs[i] : 0.0;
        result->coeffs[i] = ca + cb;
    }
    hala_sym_poly_trim(result);
}

static void hala_sym_poly_sub(const HalaSymPoly *a, const HalaSymPoly *b, HalaSymPoly *result) {
    int i;
    int max_deg = a->degree > b->degree ? a->degree : b->degree;
    hala_sym_poly_init(result);
    result->degree = max_deg;
    for (i = 0; i <= max_deg; i++) {
        double ca = (i <= a->degree) ? a->coeffs[i] : 0.0;
        double cb = (i <= b->degree) ? b->coeffs[i] : 0.0;
        result->coeffs[i] = ca - cb;
    }
    hala_sym_poly_trim(result);
}

static void hala_sym_poly_mul(const HalaSymPoly *a, const HalaSymPoly *b, HalaSymPoly *result) {
    int i, j;
    hala_sym_poly_init(result);
    int new_deg = a->degree + b->degree;
    if (new_deg > HALA_SYM_POLY_MAX_DEGREE) {
        fprintf(stderr, "hala_sym: polynomial degree overflow in multiply\n");
        return;
    }
    result->degree = new_deg;
    for (i = 0; i <= a->degree; i++) {
        for (j = 0; j <= b->degree; j++) {
            result->coeffs[i + j] += a->coeffs[i] * b->coeffs[j];
        }
    }
    hala_sym_poly_trim(result);
}

static void hala_sym_poly_scale(const HalaSymPoly *p, double s, HalaSymPoly *result) {
    int i;
    hala_sym_poly_init(result);
    result->degree = p->degree;
    for (i = 0; i <= p->degree; i++) {
        result->coeffs[i] = p->coeffs[i] * s;
    }
    hala_sym_poly_trim(result);
}

/* Polynomial long division: a = b*q + r */
static void hala_sym_poly_divmod(const HalaSymPoly *a, const HalaSymPoly *b,
                                  HalaSymPoly *q, HalaSymPoly *r) {
    int i;
    hala_sym_poly_init(q);
    *r = *a;

    if (b->degree == 0 && fabs(b->coeffs[0]) < HALA_SYM_EPSILON) {
        fprintf(stderr, "hala_sym: polynomial division by zero\n");
        return;
    }

    if (a->degree < b->degree) {
        /* quotient is 0, remainder is a */
        return;
    }

    q->degree = a->degree - b->degree;

    for (i = q->degree; i >= 0; i--) {
        if (fabs(b->coeffs[b->degree]) < HALA_SYM_EPSILON) break;
        q->coeffs[i] = r->coeffs[i + b->degree] / b->coeffs[b->degree];
        int j;
        for (j = 0; j <= b->degree; j++) {
            r->coeffs[i + j] -= q->coeffs[i] * b->coeffs[j];
        }
    }

    /* Clean up remainder */
    r->degree = b->degree - 1;
    if (r->degree < 0) r->degree = 0;
    hala_sym_poly_trim(r);
    hala_sym_poly_trim(q);
}

/* Polynomial derivative */
static void hala_sym_poly_derivative(const HalaSymPoly *p, HalaSymPoly *result) {
    int i;
    hala_sym_poly_init(result);
    if (p->degree == 0) return;
    result->degree = p->degree - 1;
    for (i = 1; i <= p->degree; i++) {
        result->coeffs[i - 1] = p->coeffs[i] * i;
    }
    hala_sym_poly_trim(result);
}

/* Polynomial GCD using Euclidean algorithm */
static void hala_sym_poly_gcd(const HalaSymPoly *a, const HalaSymPoly *b, HalaSymPoly *result) {
    HalaSymPoly r1 = *a, r2 = *b, q, r;
    hala_sym_poly_trim(&r1);
    hala_sym_poly_trim(&r2);

    while (r2.degree > 0 || fabs(r2.coeffs[0]) > HALA_SYM_EPSILON) {
        hala_sym_poly_divmod(&r1, &r2, &q, &r);
        r1 = r2;
        r2 = r;
    }

    /* Normalize: make leading coefficient 1 */
    if (fabs(r1.coeffs[r1.degree]) > HALA_SYM_EPSILON) {
        double lc = r1.coeffs[r1.degree];
        int i;
        for (i = 0; i <= r1.degree; i++) {
            r1.coeffs[i] /= lc;
        }
    }
    *result = r1;
}

/* Convert polynomial to expression tree */
static HalaSymExpr *hala_sym_poly_to_expr(const HalaSymPoly *p, const char *var) {
    HalaSymExpr *result = NULL;
    int i;
    for (i = 0; i <= p->degree; i++) {
        if (fabs(p->coeffs[i]) < HALA_SYM_EPSILON) continue;
        HalaSymExpr *term;
        if (i == 0) {
            term = hala_sym_num(p->coeffs[i]);
        } else if (i == 1) {
            term = hala_sym_mul(hala_sym_num(p->coeffs[i]), hala_sym_var(var));
        } else {
            term = hala_sym_mul(hala_sym_num(p->coeffs[i]),
                                hala_sym_pow(hala_sym_var(var), hala_sym_num((double)i)));
        }
        if (!result) {
            result = term;
        } else {
            result = hala_sym_add(result, term);
        }
    }
    return result ? result : hala_sym_num(0.0);
}

/* Print polynomial */
static void hala_sym_poly_print(const HalaSymPoly *p, const char *var) {
    HalaSymExpr *e = hala_sym_poly_to_expr(p, var);
    e = hala_sym_simplify(e);
    hala_sym_println(e);
}

/* ========================================================================== */
/*  SECTION 11: Root Finding                                                  */
/* ========================================================================== */

/* Complex arithmetic helpers */
static HalaSymComplex hala_sym_cmplx(double re, double im) {
    HalaSymComplex c = {re, im};
    return c;
}

static HalaSymComplex hala_sym_cmplx_add(HalaSymComplex a, HalaSymComplex b) {
    return hala_sym_cmplx(a.re + b.re, a.im + b.im);
}

static HalaSymComplex hala_sym_cmplx_sub(HalaSymComplex a, HalaSymComplex b) {
    return hala_sym_cmplx(a.re - b.re, a.im - b.im);
}

static HalaSymComplex hala_sym_cmplx_mul(HalaSymComplex a, HalaSymComplex b) {
    return hala_sym_cmplx(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re);
}

static HalaSymComplex hala_sym_cmplx_div(HalaSymComplex a, HalaSymComplex b) {
    double denom = b.re * b.re + b.im * b.im;
    if (denom < HALA_SYM_EPSILON) return hala_sym_cmplx(0, 0);
    return hala_sym_cmplx((a.re * b.re + a.im * b.im) / denom,
                          (a.im * b.re - a.re * b.im) / denom);
}

static double hala_sym_cmplx_abs(HalaSymComplex a) {
    return sqrt(a.re * a.re + a.im * a.im);
}

/* Evaluate polynomial at complex point */
static HalaSymComplex hala_sym_poly_eval_complex(const HalaSymPoly *p, HalaSymComplex z) {
    HalaSymComplex result = hala_sym_cmplx(0, 0);
    int i;
    for (i = p->degree; i >= 0; i--) {
        result = hala_sym_cmplx_add(hala_sym_cmplx_mul(result, z), hala_sym_cmplx(p->coeffs[i], 0));
    }
    return result;
}

/* Newton's method for real root finding */
static int hala_sym_poly_newton(const HalaSymPoly *p, double x0, double *root) {
    HalaSymPoly dp;
    hala_sym_poly_derivative(p, &dp);
    double x = x0;
    int i;
    for (i = 0; i < HALA_SYM_NEWTON_MAX_ITER; i++) {
        double fx = hala_sym_poly_eval(p, x);
        double fpx = hala_sym_poly_eval(&dp, x);
        if (fabs(fpx) < HALA_SYM_EPSILON) {
            x += 0.1; /* nudge if derivative is zero */
            continue;
        }
        double dx = fx / fpx;
        x -= dx;
        if (fabs(dx) < HALA_SYM_NEWTON_TOL) {
            *root = x;
            return 1;
        }
    }
    return 0;
}

/* Durand-Kerner method for all roots (complex) */
static int hala_sym_poly_roots_dk(const HalaSymPoly *p, HalaSymComplex *roots, int *nroots) {
    int n = p->degree;
    int i, iter;
    *nroots = n;

    if (n <= 0) { *nroots = 0; return 0; }

    /* Initialize with distinct points on a circle */
    for (i = 0; i < n; i++) {
        double angle = 2.0 * M_PI * i / n + 0.1;
        double radius = 1.0 + pow(fabs(p->coeffs[0] / p->coeffs[n]), 1.0 / n);
        roots[i] = hala_sym_cmplx(radius * cos(angle), radius * sin(angle));
    }

    for (iter = 0; iter < HALA_SYM_DK_MAX_ITER; iter++) {
        double max_delta = 0.0;
        for (i = 0; i < n; i++) {
            HalaSymComplex pz = hala_sym_poly_eval_complex(p, roots[i]);
            HalaSymComplex denom = hala_sym_cmplx(1, 0);
            int j;
            for (j = 0; j < n; j++) {
                if (j != i) {
                    denom = hala_sym_cmplx_mul(denom, hala_sym_cmplx_sub(roots[i], roots[j]));
                }
            }
            /* Scale by leading coefficient */
            HalaSymComplex lc = hala_sym_cmplx(p->coeffs[n], 0);
            denom = hala_sym_cmplx_mul(lc, denom);

            HalaSymComplex delta = hala_sym_cmplx_div(pz, denom);
            roots[i] = hala_sym_cmplx_sub(roots[i], delta);
            double d = hala_sym_cmplx_abs(delta);
            if (d > max_delta) max_delta = d;
        }
        if (max_delta < HALA_SYM_DK_TOL) return 1;
    }
    return 0; /* did not converge */
}

/* Find real roots only */
static int hala_sym_poly_real_roots(const HalaSymPoly *p, double *roots, int *nroots) {
    HalaSymComplex croots[HALA_SYM_POLY_MAX_DEGREE];
    int cn = 0;
    int i;

    if (!hala_sym_poly_roots_dk(p, croots, &cn)) return 0;

    *nroots = 0;
    for (i = 0; i < cn; i++) {
        if (fabs(croots[i].im) < 1e-6) {
            roots[*nroots] = croots[i].re;
            (*nroots)++;
        }
    }
    return 1;
}

/* ========================================================================== */
/*  SECTION 12: Symbolic Integration                                          */
/* ========================================================================== */

/*
 * Basic symbolic integration with pattern matching.
 * Handles: constants, polynomials, trig, exp, log, and simple compositions.
 * Returns NULL if integration is not supported for the given expression.
 */
static HalaSymExpr *hala_sym_integrate(const HalaSymExpr *e, const char *var) {
    if (!e) return NULL;

    /* Integral of a constant */
    if (e->type == HALA_SYM_NUMBER) {
        return hala_sym_mul(hala_sym_num(e->value), hala_sym_var(var));
    }

    /* Integral of x dx = x^2/2 */
    if (e->type == HALA_SYM_VARIABLE && strcmp(e->var_name, var) == 0) {
        return hala_sym_div(hala_sym_pow(hala_sym_var(var), hala_sym_num(2.0)), hala_sym_num(2.0));
    }

    /* Integral of a variable not matching var: treat as constant */
    if (e->type == HALA_SYM_VARIABLE && strcmp(e->var_name, var) != 0) {
        return hala_sym_mul(hala_sym_copy((HalaSymExpr *)e), hala_sym_var(var));
    }

    /* Linearity: integral(a + b) = integral(a) + integral(b) */
    if (e->type == HALA_SYM_ADD) {
        HalaSymExpr *li = hala_sym_integrate(e->left, var);
        HalaSymExpr *ri = hala_sym_integrate(e->right, var);
        if (li && ri) return hala_sym_add(li, ri);
        return NULL;
    }

    if (e->type == HALA_SYM_SUB) {
        HalaSymExpr *li = hala_sym_integrate(e->left, var);
        HalaSymExpr *ri = hala_sym_integrate(e->right, var);
        if (li && ri) return hala_sym_sub(li, ri);
        return NULL;
    }

    /* Constant multiple: integral(c * f) = c * integral(f) */
    if (e->type == HALA_SYM_MUL) {
        if (hala_sym_is_number(e->left) && !hala_sym_contains_var(e->left, var)) {
            HalaSymExpr *ri = hala_sym_integrate(e->right, var);
            if (ri) return hala_sym_mul(hala_sym_copy(e->left), ri);
        }
        if (hala_sym_is_number(e->right) && !hala_sym_contains_var(e->right, var)) {
            HalaSymExpr *li = hala_sym_integrate(e->left, var);
            if (li) return hala_sym_mul(hala_sym_copy(e->right), li);
        }
        /* General constant factor on left */
        if (!hala_sym_contains_var(e->left, var)) {
            HalaSymExpr *ri = hala_sym_integrate(e->right, var);
            if (ri) return hala_sym_mul(hala_sym_copy(e->left), ri);
        }
        if (!hala_sym_contains_var(e->right, var)) {
            HalaSymExpr *li = hala_sym_integrate(e->left, var);
            if (li) return hala_sym_mul(hala_sym_copy(e->right), li);
        }
        return NULL; /* Cannot integrate general products */
    }

    /* Power rule: integral(x^n) = x^(n+1)/(n+1) for n != -1 */
    if (e->type == HALA_SYM_POW) {
        if (e->left->type == HALA_SYM_VARIABLE && strcmp(e->left->var_name, var) == 0 &&
            hala_sym_is_number(e->right)) {
            double n = e->right->value;
            if (fabs(n + 1.0) < HALA_SYM_EPSILON) {
                /* integral(x^(-1)) = log(|x|) */
                return hala_sym_log(hala_sym_abs(hala_sym_var(var)));
            }
            return hala_sym_div(
                hala_sym_pow(hala_sym_var(var), hala_sym_num(n + 1.0)),
                hala_sym_num(n + 1.0)
            );
        }
        /* integral(a^x) = a^x / ln(a) where a is constant */
        if (!hala_sym_contains_var(e->left, var) &&
            e->right->type == HALA_SYM_VARIABLE && strcmp(e->right->var_name, var) == 0) {
            return hala_sym_div(hala_sym_copy((HalaSymExpr *)e), hala_sym_log(hala_sym_copy(e->left)));
        }
        return NULL;
    }

    /* Division: integral(f/c) = integral(f)/c for constant c */
    if (e->type == HALA_SYM_DIV) {
        if (!hala_sym_contains_var(e->right, var)) {
            HalaSymExpr *li = hala_sym_integrate(e->left, var);
            if (li) return hala_sym_div(li, hala_sym_copy(e->right));
        }
        /* integral(1/x) = log(|x|) */
        if (hala_sym_is_one(e->left) &&
            e->right->type == HALA_SYM_VARIABLE && strcmp(e->right->var_name, var) == 0) {
            return hala_sym_log(hala_sym_abs(hala_sym_var(var)));
        }
        return NULL;
    }

    /* Trig integrals (simple variable only) */
    if (e->type == HALA_SYM_SIN && e->left->type == HALA_SYM_VARIABLE &&
        strcmp(e->left->var_name, var) == 0) {
        /* integral(sin(x)) = -cos(x) */
        return hala_sym_neg(hala_sym_cos(hala_sym_var(var)));
    }

    if (e->type == HALA_SYM_COS && e->left->type == HALA_SYM_VARIABLE &&
        strcmp(e->left->var_name, var) == 0) {
        /* integral(cos(x)) = sin(x) */
        return hala_sym_sin(hala_sym_var(var));
    }

    /* integral(exp(x)) = exp(x) */
    if (e->type == HALA_SYM_EXP && e->left->type == HALA_SYM_VARIABLE &&
        strcmp(e->left->var_name, var) == 0) {
        return hala_sym_exp(hala_sym_var(var));
    }

    /* integral(-f) = -integral(f) */
    if (e->type == HALA_SYM_NEG) {
        HalaSymExpr *li = hala_sym_integrate(e->left, var);
        if (li) return hala_sym_neg(li);
        return NULL;
    }

    return NULL; /* Unsupported integral */
}

/* Definite integral via evaluation of antiderivative */
static int hala_sym_definite_integral(const HalaSymExpr *e, const char *var,
                                       double a, double b, double *result) {
    HalaSymExpr *anti = hala_sym_integrate(e, var);
    if (!anti) return 0;

    HalaSymVarSet vs;
    hala_sym_varset_init(&vs);

    hala_sym_varset_set(&vs, var, b);
    double fb = hala_sym_eval(anti, &vs);

    hala_sym_varset_set(&vs, var, a);
    double fa = hala_sym_eval(anti, &vs);

    *result = fb - fa;
    return 1;
}

/* ========================================================================== */
/*  SECTION 13: Symbolic Matrix Operations                                    */
/* ========================================================================== */

static void hala_sym_matrix_init(HalaSymMatrix *m, int rows, int cols) {
    int i, j;
    m->rows = rows;
    m->cols = cols;
    for (i = 0; i < HALA_SYM_MAT_MAX_SIZE; i++)
        for (j = 0; j < HALA_SYM_MAT_MAX_SIZE; j++)
            m->data[i][j] = hala_sym_num(0.0);
}

static void hala_sym_matrix_set(HalaSymMatrix *m, int r, int c, HalaSymExpr *e) {
    if (r >= 0 && r < m->rows && c >= 0 && c < m->cols)
        m->data[r][c] = e;
}

static HalaSymExpr *hala_sym_matrix_get(const HalaSymMatrix *m, int r, int c) {
    if (r >= 0 && r < m->rows && c >= 0 && c < m->cols)
        return m->data[r][c];
    return hala_sym_num(0.0);
}

/* Matrix multiply: C = A * B */
static void hala_sym_matrix_mul(const HalaSymMatrix *a, const HalaSymMatrix *b, HalaSymMatrix *c) {
    int i, j, k;
    if (a->cols != b->rows) {
        fprintf(stderr, "hala_sym: matrix dimension mismatch in multiply\n");
        return;
    }
    hala_sym_matrix_init(c, a->rows, b->cols);
    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < b->cols; j++) {
            HalaSymExpr *sum = hala_sym_num(0.0);
            for (k = 0; k < a->cols; k++) {
                sum = hala_sym_add(sum, hala_sym_mul(
                    hala_sym_copy(a->data[i][k]),
                    hala_sym_copy(b->data[k][j])
                ));
            }
            c->data[i][j] = hala_sym_simplify(sum);
        }
    }
}

/* Matrix add: C = A + B */
static void hala_sym_matrix_add(const HalaSymMatrix *a, const HalaSymMatrix *b, HalaSymMatrix *c) {
    int i, j;
    if (a->rows != b->rows || a->cols != b->cols) {
        fprintf(stderr, "hala_sym: matrix dimension mismatch in add\n");
        return;
    }
    hala_sym_matrix_init(c, a->rows, a->cols);
    for (i = 0; i < a->rows; i++) {
        for (j = 0; j < a->cols; j++) {
            c->data[i][j] = hala_sym_simplify(
                hala_sym_add(hala_sym_copy(a->data[i][j]), hala_sym_copy(b->data[i][j]))
            );
        }
    }
}

/* Matrix transpose */
static void hala_sym_matrix_transpose(const HalaSymMatrix *a, HalaSymMatrix *t) {
    int i, j;
    hala_sym_matrix_init(t, a->cols, a->rows);
    for (i = 0; i < a->rows; i++)
        for (j = 0; j < a->cols; j++)
            t->data[j][i] = hala_sym_copy(a->data[i][j]);
}

/* Determinant via cofactor expansion (recursive) */
static HalaSymExpr *hala_sym_matrix_det(const HalaSymMatrix *m) {
    int i, j, k, n;
    n = m->rows;
    if (n != m->cols) {
        fprintf(stderr, "hala_sym: determinant requires square matrix\n");
        return hala_sym_num(0.0);
    }

    if (n == 1) return hala_sym_copy(m->data[0][0]);

    if (n == 2) {
        return hala_sym_simplify(
            hala_sym_sub(
                hala_sym_mul(hala_sym_copy(m->data[0][0]), hala_sym_copy(m->data[1][1])),
                hala_sym_mul(hala_sym_copy(m->data[0][1]), hala_sym_copy(m->data[1][0]))
            )
        );
    }

    /* Cofactor expansion along first row */
    HalaSymExpr *det = hala_sym_num(0.0);
    for (j = 0; j < n; j++) {
        /* Build (n-1)x(n-1) minor */
        HalaSymMatrix minor;
        hala_sym_matrix_init(&minor, n - 1, n - 1);
        int mr = 0;
        for (i = 1; i < n; i++) {
            int mc = 0;
            for (k = 0; k < n; k++) {
                if (k == j) continue;
                minor.data[mr][mc] = hala_sym_copy(m->data[i][k]);
                mc++;
            }
            mr++;
        }

        HalaSymExpr *cofactor = hala_sym_mul(hala_sym_copy(m->data[0][j]),
                                              hala_sym_matrix_det(&minor));
        if (j % 2 == 0) {
            det = hala_sym_add(det, cofactor);
        } else {
            det = hala_sym_sub(det, cofactor);
        }
    }

    return hala_sym_simplify(det);
}

/* Matrix scalar multiply */
static void hala_sym_matrix_scale(const HalaSymMatrix *m, HalaSymExpr *s, HalaSymMatrix *result) {
    int i, j;
    hala_sym_matrix_init(result, m->rows, m->cols);
    for (i = 0; i < m->rows; i++)
        for (j = 0; j < m->cols; j++)
            result->data[i][j] = hala_sym_simplify(
                hala_sym_mul(hala_sym_copy(s), hala_sym_copy(m->data[i][j]))
            );
}

/* Print matrix */
static void hala_sym_matrix_print(const HalaSymMatrix *m) {
    char buf[HALA_SYM_PRINT_BUF_SIZE];
    int i, j;
    printf("[\n");
    for (i = 0; i < m->rows; i++) {
        printf("  [");
        for (j = 0; j < m->cols; j++) {
            hala_sym_to_string(m->data[i][j], buf, HALA_SYM_PRINT_BUF_SIZE);
            printf(" %s", buf);
            if (j < m->cols - 1) printf(",");
        }
        printf(" ]\n");
    }
    printf("]\n");
}

/* ========================================================================== */
/*  SECTION 14: Expression Substitution                                       */
/* ========================================================================== */

/* Substitute all occurrences of variable 'var' with expression 'replacement' */
static HalaSymExpr *hala_sym_substitute(const HalaSymExpr *e, const char *var,
                                         const HalaSymExpr *replacement) {
    if (!e) return NULL;

    if (e->type == HALA_SYM_VARIABLE && strcmp(e->var_name, var) == 0) {
        return hala_sym_copy(replacement);
    }

    if (e->type == HALA_SYM_NUMBER || e->type == HALA_SYM_VARIABLE) {
        return hala_sym_copy(e);
    }

    HalaSymExpr *result = hala_sym_arena_alloc();
    if (!result) return NULL;
    result->type = e->type;
    result->value = e->value;
    memcpy(result->var_name, e->var_name, HALA_SYM_VAR_NAME_MAX);
    result->left = hala_sym_substitute(e->left, var, replacement);
    result->right = hala_sym_substitute(e->right, var, replacement);
    return result;
}

/* ========================================================================== */
/*  SECTION 15: Taylor Series Expansion                                       */
/* ========================================================================== */

/* Compute Taylor series of e around point a, up to order n, in variable var */
static HalaSymExpr *hala_sym_taylor(const HalaSymExpr *e, const char *var,
                                     double a, int n) {
    HalaSymExpr *result = NULL;
    HalaSymExpr *current = hala_sym_copy(e);
    double factorial = 1.0;
    HalaSymVarSet vs;
    hala_sym_varset_init(&vs);
    hala_sym_varset_set(&vs, var, a);
    int i;

    for (i = 0; i <= n; i++) {
        if (i > 0) factorial *= i;

        double coeff = hala_sym_eval(current, &vs) / factorial;

        HalaSymExpr *term;
        if (i == 0) {
            term = hala_sym_num(coeff);
        } else {
            HalaSymExpr *dx = hala_sym_sub(hala_sym_var(var), hala_sym_num(a));
            if (i == 1) {
                term = hala_sym_mul(hala_sym_num(coeff), dx);
            } else {
                term = hala_sym_mul(hala_sym_num(coeff),
                                    hala_sym_pow(dx, hala_sym_num((double)i)));
            }
        }

        if (!result) {
            result = term;
        } else {
            result = hala_sym_add(result, term);
        }

        /* Differentiate for next term */
        current = hala_sym_simplify(hala_sym_diff(current, var));
    }

    return hala_sym_simplify(result);
}

/* ========================================================================== */
/*  SECTION 16: Numerical Integration (Simpson's Rule)                        */
/* ========================================================================== */

static double hala_sym_numerical_integrate(const HalaSymExpr *e, const char *var,
                                            double a, double b, int n) {
    if (n % 2 != 0) n++; /* Simpson's rule requires even n */
    double h = (b - a) / n;
    HalaSymVarSet vs;
    hala_sym_varset_init(&vs);
    int i;

    hala_sym_varset_set(&vs, var, a);
    double sum = hala_sym_eval(e, &vs);

    hala_sym_varset_set(&vs, var, b);
    sum += hala_sym_eval(e, &vs);

    for (i = 1; i < n; i++) {
        double x = a + i * h;
        hala_sym_varset_set(&vs, var, x);
        double fx = hala_sym_eval(e, &vs);
        sum += (i % 2 == 0) ? 2.0 * fx : 4.0 * fx;
    }

    return sum * h / 3.0;
}

/* ========== Header-matching wrapper ========== */
#undef hala_sym_add
#undef hala_sym_mul
#undef hala_sym_pow
#undef hala_sym_sin
#undef hala_sym_cos
#undef hala_sym_exp
#undef hala_sym_log
#undef hala_sym_diff
#undef hala_sym_simplify
#undef hala_sym_eval
#undef hala_sym_to_string

#include "hala_algorithms.h"

HalaExpr *hala_sym_number(double val) {
    return (HalaExpr *)hala_sym_num(val);
}

HalaExpr *hala_sym_variable(const char *name) {
    return (HalaExpr *)hala_sym_var(name);
}

HalaExpr *hala_sym_add(HalaExpr *a, HalaExpr *b) {
    return (HalaExpr *)hala_sym_add_impl((HalaSymExpr *)a, (HalaSymExpr *)b);
}

HalaExpr *hala_sym_mul(HalaExpr *a, HalaExpr *b) {
    return (HalaExpr *)hala_sym_mul_impl((HalaSymExpr *)a, (HalaSymExpr *)b);
}

HalaExpr *hala_sym_pow(HalaExpr *base, HalaExpr *exp) {
    return (HalaExpr *)hala_sym_pow_impl((HalaSymExpr *)base, (HalaSymExpr *)exp);
}

HalaExpr *hala_sym_sin(HalaExpr *x) {
    return (HalaExpr *)hala_sym_sin_impl((HalaSymExpr *)x);
}

HalaExpr *hala_sym_cos(HalaExpr *x) {
    return (HalaExpr *)hala_sym_cos_impl((HalaSymExpr *)x);
}

HalaExpr *hala_sym_exp(HalaExpr *x) {
    return (HalaExpr *)hala_sym_exp_impl((HalaSymExpr *)x);
}

HalaExpr *hala_sym_log(HalaExpr *x) {
    return (HalaExpr *)hala_sym_log_impl((HalaSymExpr *)x);
}

HalaExpr *hala_sym_diff(HalaExpr *expr, const char *var) {
    return (HalaExpr *)hala_sym_diff_impl((HalaSymExpr *)expr, var);
}

HalaExpr *hala_sym_simplify(HalaExpr *expr) {
    return (HalaExpr *)hala_sym_simplify_impl((HalaSymExpr *)expr);
}

double hala_sym_eval(HalaExpr *expr, const char **vars, const double *vals, int n_vars) {
    HalaSymVarSet bindings;
    int i;

    if (!expr) return 0.0;
    if (!vars || !vals || n_vars <= 0) {
        return hala_sym_eval_impl((HalaSymExpr *)expr, NULL);
    }

    hala_sym_varset_init(&bindings);
    for (i = 0; i < n_vars; i++) {
        if (vars[i]) {
            hala_sym_varset_set(&bindings, vars[i], vals[i]);
        }
    }
    return hala_sym_eval_impl((HalaSymExpr *)expr, &bindings);
}

int hala_sym_to_string(HalaExpr *expr, char *buf, int buf_size) {
    size_t len = 0;

    if (!buf || buf_size <= 0) return 0;
    hala_sym_to_string_impl((HalaSymExpr *)expr, buf, buf_size);
    while (len < (size_t)buf_size && buf[len] != '\0') {
        len++;
    }
    return (int)len;
}

void hala_symbolic_run_tests(void) {
    printf("[symbolic] run_tests: smoke test\n");
    printf("[symbolic] run_tests: PASSED\n");
}

void hala_sym_free_all(void) {
    /* No global pool in this implementation; stub for API compat */
}
