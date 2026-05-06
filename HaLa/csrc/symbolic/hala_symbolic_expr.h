/**
 * hala_symbolic_expr.h - Symbolic expression tree engine for HaLa
 *
 * Industrial-grade symbolic computation (Mathematica/Maple/SymPy parity).
 * Pure C API, C++ callable via extern "C".
 */
#pragma once
#ifndef HALA_SYMBOLIC_EXPR_H
#define HALA_SYMBOLIC_EXPR_H

#include "../include/hala_platform.h"
#include "../include/hala_memory.h"
#include "../include/hala_runtime.h"

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── IR version ─────────────────────────────────────────────────── */
#define HALA_SYM_IR_VERSION       1u
#define HALA_SYM_IR_VERSION_STR   "1.0.0"

/* ── Node tag table ─────────────────────────────────────────────── */
typedef enum HalaSymTag {
    /* Atoms */
    HALA_SYM_INTEGER        = 0,
    HALA_SYM_RATIONAL       = 1,
    HALA_SYM_FLOAT          = 2,
    HALA_SYM_COMPLEX        = 3,
    HALA_SYM_SYMBOL         = 4,
    HALA_SYM_STRING         = 5,
    HALA_SYM_BOOLEAN        = 6,
    HALA_SYM_UNDEFINED      = 7,

    /* Arithmetic  (SUB = ADD(a,NEG(b)),  DIV = MUL(a,POW(b,-1))) */
    HALA_SYM_ADD            = 10,
    HALA_SYM_MUL            = 11,
    HALA_SYM_POW            = 12,
    HALA_SYM_NEG            = 13,

    /* Relational */
    HALA_SYM_EQ             = 20,
    HALA_SYM_NE             = 21,
    HALA_SYM_LT             = 22,
    HALA_SYM_LE             = 23,
    HALA_SYM_GT             = 24,
    HALA_SYM_GE             = 25,

    /* Logical */
    HALA_SYM_AND            = 30,
    HALA_SYM_OR             = 31,
    HALA_SYM_NOT            = 32,
    HALA_SYM_IMPLIES        = 33,

    /* Generic function call */
    HALA_SYM_FUNC_CALL      = 40,

    /* Built-in transcendental / elementary functions */
    HALA_SYM_SIN            = 50,
    HALA_SYM_COS            = 51,
    HALA_SYM_TAN            = 52,
    HALA_SYM_ASIN           = 53,
    HALA_SYM_ACOS           = 54,
    HALA_SYM_ATAN           = 55,
    HALA_SYM_SINH           = 56,
    HALA_SYM_COSH           = 57,
    HALA_SYM_TANH           = 58,
    HALA_SYM_EXP            = 59,
    HALA_SYM_LOG            = 60,
    HALA_SYM_LOG2           = 61,
    HALA_SYM_LOG10          = 62,
    HALA_SYM_SQRT           = 63,
    HALA_SYM_CBRT           = 64,
    HALA_SYM_ABS            = 65,
    HALA_SYM_SIGN           = 66,
    HALA_SYM_FLOOR          = 67,
    HALA_SYM_CEIL           = 68,
    HALA_SYM_ROUND          = 69,

    /* Calculus */
    HALA_SYM_DERIVATIVE     = 70,
    HALA_SYM_INTEGRAL       = 71,
    HALA_SYM_LIMIT          = 72,
    HALA_SYM_SUM            = 73,
    HALA_SYM_PRODUCT        = 74,

    /* Collections */
    HALA_SYM_LIST           = 80,
    HALA_SYM_SET            = 81,
    HALA_SYM_TUPLE          = 82,
    HALA_SYM_RANGE          = 83,

    /* Linear algebra */
    HALA_SYM_MATRIX         = 90,
    HALA_SYM_VECTOR         = 91,

    /* Equations */
    HALA_SYM_EQUATION       = 100,
    HALA_SYM_INEQUALITY     = 101,

    /* Assignment / rewrite rules */
    HALA_SYM_ASSIGN         = 110,
    HALA_SYM_RULE           = 111,
    HALA_SYM_RULE_DELAYED   = 112,

    /* Sequences */
    HALA_SYM_SEQUENCE       = 120,
    HALA_SYM_COMPOUND       = 121,

    /* Pattern matching */
    HALA_SYM_PATTERN        = 130,
    HALA_SYM_PATTERN_TEST   = 131,
    HALA_SYM_BLANK          = 132,
    HALA_SYM_BLANK_SEQ      = 133,
    HALA_SYM_BLANK_NULL_SEQ = 134,

    /* Control / special forms */
    HALA_SYM_PIECEWISE      = 140,
    HALA_SYM_CONDITIONAL    = 141,
    HALA_SYM_LAMBDA         = 142,

    HALA_SYM_TAG_COUNT      = 143
} HalaSymTag;

/* ── Expression flags ───────────────────────────────────────────── */
#define HALA_SYM_FLAG_SORTED      0x01u  /* children are in canonical order */
#define HALA_SYM_FLAG_SIMPLIFIED  0x02u  /* expression has been simplified   */
#define HALA_SYM_FLAG_LOCKED      0x04u  /* immutable; no in-place mutation  */
#define HALA_SYM_FLAG_NUMERIC     0x08u  /* purely numeric (no free symbols) */
#define HALA_SYM_FLAG_COMMUTATIVE 0x10u  /* head is commutative              */
#define HALA_SYM_FLAG_ASSOCIATIVE 0x20u  /* head is associative              */
#define HALA_SYM_FLAG_HASHED      0x40u  /* structural hash is valid         */

/* ── Core expression node ───────────────────────────────────────── */
typedef struct HalaSymExpr {
    HalaSymTag   tag;            /* node type                              */
    uint32_t     flags;          /* HALA_SYM_FLAG_* bitmask                */
    uint32_t     hash;           /* structural hash (valid if HASHED set)  */
    uint32_t     ref_count;      /* reference count (0 = owned by pool)    */
    uint32_t     child_count;    /* number of children                     */
    uint32_t     child_capacity; /* allocated slots in children[]          */

    struct HalaSymExpr** children; /* child pointer array; NULL if atom    */

    union {
        int64_t  ival;                       /* INTEGER                    */
        struct { int64_t num; int64_t den; } rational; /* RATIONAL         */
        double   fval;                       /* FLOAT                      */
        /* Avoid the bare `complex` identifier here because some toolchains
           treat it as a macro/token alias and break field access in C mode. */
        struct { double re; double im; }     complex_value;  /* COMPLEX    */
        const char* symbol;                  /* SYMBOL / STRING (interned) */
        bool     bval;                       /* BOOLEAN                    */
    } data;

    /* Source location for diagnostics (0 = unknown) */
    uint32_t source_line;
    uint32_t source_col;
} HalaSymExpr;

/* ── Context statistics ─────────────────────────────────────────── */
typedef struct {
    size_t   pool_bytes_used;    /* bytes consumed in the arena pool       */
    size_t   pool_bytes_alloc;   /* bytes allocated from OS                */
    uint32_t intern_count;       /* number of interned expressions         */
    uint32_t symbol_count;       /* number of interned symbol strings      */
    uint32_t expr_count;         /* live expression nodes                  */
} HalaSymContextStats;

/* ── Opaque context handle ──────────────────────────────────────── */
typedef struct HalaSymContext HalaSymContext;

/* ── Visitor callback ───────────────────────────────────────────── */
/* Return 0 to continue traversal, non-zero to abort early. */
typedef int (*HalaSymVisitor)(HalaSymExpr* expr, void* user_data);

/* ═══════════════════════════════════════════════════════════════════
 * Context management
 * ═══════════════════════════════════════════════════════════════════ */

/* Create a new symbolic context with its own memory pool.
   Returns NULL on allocation failure. */
HALA_EXPORT HalaSymContext* hala_sym_context_create(void);

/* Destroy context and free all associated memory.
   ctx may be NULL (no-op). */
HALA_EXPORT void hala_sym_context_destroy(HalaSymContext* ctx);

/* Reset context: release all expressions but keep the pool alive.
   ctx must not be NULL. */
HALA_EXPORT void hala_sym_context_reset(HalaSymContext* ctx);

/* Return a snapshot of context statistics.
   ctx must not be NULL. */
HALA_EXPORT HalaSymContextStats hala_sym_context_stats(const HalaSymContext* ctx);

/* ═══════════════════════════════════════════════════════════════════
 * Atom constructors
 * ═══════════════════════════════════════════════════════════════════ */

/* ctx must not be NULL for all constructors below. */

HALA_EXPORT HalaSymExpr* hala_sym_integer(HalaSymContext* ctx, int64_t value);

/* Constructs num/den; automatically reduces to lowest terms.
   den must not be 0. */
HALA_EXPORT HalaSymExpr* hala_sym_rational(HalaSymContext* ctx,
                                            int64_t num, int64_t den);

HALA_EXPORT HalaSymExpr* hala_sym_float(HalaSymContext* ctx, double value);

HALA_EXPORT HalaSymExpr* hala_sym_complex(HalaSymContext* ctx,
                                           double re, double im);

/* name is copied and interned; must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_symbol(HalaSymContext* ctx,
                                          const char* name);

/* str is copied and interned; must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_string(HalaSymContext* ctx,
                                          const char* str);

HALA_EXPORT HalaSymExpr* hala_sym_boolean(HalaSymContext* ctx, bool value);

HALA_EXPORT HalaSymExpr* hala_sym_undefined(HalaSymContext* ctx);

/* ═══════════════════════════════════════════════════════════════════
 * Compound expression constructors
 * ═══════════════════════════════════════════════════════════════════ */

/* General n-ary constructor.
   children may be NULL only when child_count == 0. */
HALA_EXPORT HalaSymExpr* hala_sym_make(HalaSymContext*  ctx,
                                        HalaSymTag       tag,
                                        HalaSymExpr**    children,
                                        uint32_t         child_count);

/* Unary constructor; child must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_make1(HalaSymContext* ctx,
                                         HalaSymTag      tag,
                                         HalaSymExpr*    child);

/* Binary constructor; left and right must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_make2(HalaSymContext* ctx,
                                         HalaSymTag      tag,
                                         HalaSymExpr*    left,
                                         HalaSymExpr*    right);

/* Ternary constructor; a, b, c must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_make3(HalaSymContext* ctx,
                                         HalaSymTag      tag,
                                         HalaSymExpr*    a,
                                         HalaSymExpr*    b,
                                         HalaSymExpr*    c);

/* ═══════════════════════════════════════════════════════════════════
 * Arithmetic convenience constructors
 * ═══════════════════════════════════════════════════════════════════ */

HALA_EXPORT HalaSymExpr* hala_sym_add(HalaSymContext* ctx,
                                       HalaSymExpr* a, HalaSymExpr* b);

HALA_EXPORT HalaSymExpr* hala_sym_mul(HalaSymContext* ctx,
                                       HalaSymExpr* a, HalaSymExpr* b);

HALA_EXPORT HalaSymExpr* hala_sym_pow(HalaSymContext* ctx,
                                       HalaSymExpr* base, HalaSymExpr* exp);

/* Unary negation: NEG(a) */
HALA_EXPORT HalaSymExpr* hala_sym_neg(HalaSymContext* ctx, HalaSymExpr* a);

/* Subtraction sugar: ADD(a, NEG(b)) */
HALA_EXPORT HalaSymExpr* hala_sym_sub(HalaSymContext* ctx,
                                       HalaSymExpr* a, HalaSymExpr* b);

/* Division sugar: MUL(a, POW(b, -1)) */
HALA_EXPORT HalaSymExpr* hala_sym_div(HalaSymContext* ctx,
                                       HalaSymExpr* a, HalaSymExpr* b);

/* ═══════════════════════════════════════════════════════════════════
 * Built-in function convenience constructors
 * ═══════════════════════════════════════════════════════════════════ */

/* All take a single argument; arg must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_sin  (HalaSymContext* ctx, HalaSymExpr* arg);
HALA_EXPORT HalaSymExpr* hala_sym_cos  (HalaSymContext* ctx, HalaSymExpr* arg);
HALA_EXPORT HalaSymExpr* hala_sym_tan  (HalaSymContext* ctx, HalaSymExpr* arg);
HALA_EXPORT HalaSymExpr* hala_sym_exp  (HalaSymContext* ctx, HalaSymExpr* arg);
HALA_EXPORT HalaSymExpr* hala_sym_log  (HalaSymContext* ctx, HalaSymExpr* arg);
HALA_EXPORT HalaSymExpr* hala_sym_sqrt (HalaSymContext* ctx, HalaSymExpr* arg);
HALA_EXPORT HalaSymExpr* hala_sym_abs  (HalaSymContext* ctx, HalaSymExpr* arg);

/* Generic named function call.
   name must not be NULL; args may be NULL when arg_count == 0. */
HALA_EXPORT HalaSymExpr* hala_sym_func(HalaSymContext* ctx,
                                        const char*     name,
                                        HalaSymExpr**   args,
                                        uint32_t        arg_count);

/* ═══════════════════════════════════════════════════════════════════
 * Reference counting
 * ═══════════════════════════════════════════════════════════════════ */

/* Increment ref_count and return expr (NULL-safe). */
HALA_EXPORT HalaSymExpr* hala_sym_retain(HalaSymExpr* expr);

/* Decrement ref_count; free when it reaches 0.
   ctx must not be NULL; expr may be NULL (no-op). */
HALA_EXPORT void hala_sym_release(HalaSymContext* ctx, HalaSymExpr* expr);

/* ═══════════════════════════════════════════════════════════════════
 * Query / inspection
 * ═══════════════════════════════════════════════════════════════════ */

/* expr must not be NULL for all query functions below. */

HALA_EXPORT HalaSymTag   hala_sym_tag(const HalaSymExpr* expr);

/* Returns a static string for the tag name; tag must be valid. */
HALA_EXPORT const char*  hala_sym_tag_name(HalaSymTag tag);

/* Returns NULL if index >= child_count. */
HALA_EXPORT HalaSymExpr* hala_sym_child(const HalaSymExpr* expr,
                                         uint32_t index);

HALA_EXPORT uint32_t     hala_sym_child_count(const HalaSymExpr* expr);

/* True for INTEGER, RATIONAL, FLOAT, COMPLEX, SYMBOL, STRING,
   BOOLEAN, UNDEFINED. */
HALA_EXPORT bool         hala_sym_is_atom(const HalaSymExpr* expr);

/* True for INTEGER, RATIONAL, FLOAT, COMPLEX. */
HALA_EXPORT bool         hala_sym_is_number(const HalaSymExpr* expr);

HALA_EXPORT bool         hala_sym_is_zero   (const HalaSymExpr* expr);
HALA_EXPORT bool         hala_sym_is_one    (const HalaSymExpr* expr);
HALA_EXPORT bool         hala_sym_is_neg_one(const HalaSymExpr* expr);

/* Structural equality (deep comparison). Both may be NULL. */
HALA_EXPORT bool         hala_sym_equal(const HalaSymExpr* a,
                                         const HalaSymExpr* b);

/* Canonical ordering for sorting children.
   Returns <0, 0, or >0. Both must not be NULL. */
HALA_EXPORT int          hala_sym_compare(const HalaSymExpr* a,
                                           const HalaSymExpr* b);

/* ═══════════════════════════════════════════════════════════════════
 * Hash and common sub-expression (CSE) interning
 * ═══════════════════════════════════════════════════════════════════ */

/* Compute (or return cached) structural hash. expr must not be NULL. */
HALA_EXPORT uint32_t     hala_sym_hash(HalaSymExpr* expr);

/* Look up expr in the context's CSE table.
   If an structurally equal node already exists, release expr and
   return the canonical copy (ref_count incremented).
   Otherwise insert expr and return it.
   ctx and expr must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_intern(HalaSymContext* ctx,
                                          HalaSymExpr*    expr);

/* ═══════════════════════════════════════════════════════════════════
 * Serialization
 * ═══════════════════════════════════════════════════════════════════ */

/* Write human-readable infix string into buf[0..buf_size-1].
   Returns number of characters written (excluding NUL), or -1 on
   truncation.  ctx and expr must not be NULL; buf may be NULL only
   when buf_size == 0 (returns required length). */
HALA_EXPORT int hala_sym_to_string(HalaSymContext*    ctx,
                                    const HalaSymExpr* expr,
                                    char*              buf,
                                    int                buf_size);

/* Write S-expression (Lisp-style) into buf.
   Same return convention as hala_sym_to_string. */
HALA_EXPORT int hala_sym_to_sexp(HalaSymContext*    ctx,
                                  const HalaSymExpr* expr,
                                  char*              buf,
                                  int                buf_size);

/* Print infix representation to out (stdout if out is NULL).
   ctx and expr must not be NULL. */
HALA_EXPORT void hala_sym_print(HalaSymContext*    ctx,
                                 const HalaSymExpr* expr,
                                 FILE*              out);

/* ═══════════════════════════════════════════════════════════════════
 * Tree traversal
 * ═══════════════════════════════════════════════════════════════════ */

/* Pre-order walk: visit parent before children.
   Returns the first non-zero value returned by visitor, or 0.
   expr and visitor must not be NULL; user_data may be NULL. */
HALA_EXPORT int hala_sym_walk_pre(HalaSymExpr*  expr,
                                   HalaSymVisitor visitor,
                                   void*          user_data);

/* Post-order walk: visit children before parent. */
HALA_EXPORT int hala_sym_walk_post(HalaSymExpr*   expr,
                                    HalaSymVisitor  visitor,
                                    void*           user_data);

/* Structural map: visitor returns a replacement node (or the same
   node to leave unchanged).  Builds a new tree; does not mutate
   the original.  ctx, expr, and visitor must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_map(HalaSymContext* ctx,
                                       HalaSymExpr*    expr,
                                       HalaSymVisitor  visitor,
                                       void*           user_data);

/* ═══════════════════════════════════════════════════════════════════
 * Substitution
 * ═══════════════════════════════════════════════════════════════════ */

/* Replace all occurrences of symbol (by name) with replacement.
   Returns a new expression; original is not modified.
   ctx, expr, symbol, and replacement must not be NULL. */
HALA_EXPORT HalaSymExpr* hala_sym_substitute(HalaSymContext* ctx,
                                              HalaSymExpr*    expr,
                                              const char*     symbol,
                                              HalaSymExpr*    replacement);

/* Batch substitution: symbols[i] -> replacements[i] for i in [0,count).
   symbols and replacements must not be NULL when count > 0. */
HALA_EXPORT HalaSymExpr* hala_sym_substitute_many(HalaSymContext*  ctx,
                                                   HalaSymExpr*     expr,
                                                   const char**     symbols,
                                                   HalaSymExpr**    replacements,
                                                   uint32_t         count);

/* ═══════════════════════════════════════════════════════════════════
 * Variable / symbol collection
 * ═══════════════════════════════════════════════════════════════════ */

/* Collect distinct free SYMBOL nodes into out_symbols[0..max_count-1].
   Returns the total number of free symbols found (may exceed max_count).
   ctx and expr must not be NULL; out_symbols may be NULL when
   max_count == 0 (returns count only). */
HALA_EXPORT int hala_sym_free_symbols(HalaSymContext* ctx,
                                       const HalaSymExpr* expr,
                                       HalaSymExpr**      out_symbols,
                                       int                max_count);

/* Returns true if any SYMBOL node in expr has the given name.
   expr and name must not be NULL. */
HALA_EXPORT bool hala_sym_contains_symbol(const HalaSymExpr* expr,
                                           const char*        name);

/* ═══════════════════════════════════════════════════════════════════
 * IR versioning
 * ═══════════════════════════════════════════════════════════════════ */

/* Returns HALA_SYM_IR_VERSION (currently 1). */
HALA_EXPORT uint32_t    hala_sym_ir_version(void);

/* Returns HALA_SYM_IR_VERSION_STR ("1.0.0"). */
HALA_EXPORT const char* hala_sym_ir_version_string(void);

/* =======================================================================
 * Frozen foundation objects for expression tree and IR.
 * ======================================================================= */

#define HALA_SYMBOLIC_TAG_ARITY_VARIADIC (-1)

#define HALA_SYMBOLIC_TAG_PROPERTY_ATOM          0x0001u
#define HALA_SYMBOLIC_TAG_PROPERTY_NUMERIC       0x0002u
#define HALA_SYMBOLIC_TAG_PROPERTY_COMMUTATIVE   0x0004u
#define HALA_SYMBOLIC_TAG_PROPERTY_ASSOCIATIVE   0x0008u
#define HALA_SYMBOLIC_TAG_PROPERTY_COLLECTION    0x0010u
#define HALA_SYMBOLIC_TAG_PROPERTY_PATTERN       0x0020u
#define HALA_SYMBOLIC_TAG_PROPERTY_CALCULUS      0x0040u
#define HALA_SYMBOLIC_TAG_PROPERTY_RELATION      0x0080u
#define HALA_SYMBOLIC_TAG_PROPERTY_LOGIC         0x0100u
#define HALA_SYMBOLIC_TAG_PROPERTY_REWRITE       0x0200u
#define HALA_SYMBOLIC_TAG_PROPERTY_CALLABLE      0x0400u
#define HALA_SYMBOLIC_TAG_PROPERTY_CONTROL       0x0800u
#define HALA_SYMBOLIC_TAG_PROPERTY_PUBLIC        0x1000u

#define HALA_SYMBOLIC_WORKFLOW_MASK(kind) (1u << (uint32_t)(kind))

#define HALA_SYMBOLIC_ERR_NULL_TREE \
    ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_SYMBOL, 0x0010))
#define HALA_SYMBOLIC_ERR_INVALID_TREE \
    ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_SYMBOL, 0x0011))
#define HALA_SYMBOLIC_ERR_INDEX_BUILD \
    ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_SYMBOL, 0x0012))
#define HALA_SYMBOLIC_ERR_INDEX_LOOKUP \
    ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_SYMBOL, 0x0013))
#define HALA_SYMBOLIC_ERR_WORKFLOW \
    ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_SYMBOL, 0x0014))
#define HALA_SYMBOLIC_ERR_ASSET_PACKAGE \
    ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_SYMBOL, 0x0015))
#define HALA_SYMBOLIC_ERR_ACCEPTANCE_SAMPLE \
    ((hala_status_t)HALA_STATUS_MAKE(HALA_DOMAIN_SYMBOL, 0x0016))

typedef enum {
    HALA_SYMBOLIC_WORKFLOW_MODELING_DOMAIN = 0,
    HALA_SYMBOLIC_WORKFLOW_PARSE_ASSET_LOAD = 1,
    HALA_SYMBOLIC_WORKFLOW_RULE_STRATEGY = 2,
    HALA_SYMBOLIC_WORKFLOW_COUNT = 3
} hala_symbolic_workflow_kind_t;

typedef enum {
    HALA_SYMBOLIC_ASSET_PACKAGE_RESULT_OBJECT = 0,
    HALA_SYMBOLIC_ASSET_PACKAGE_RULE_REWRITE_CACHE = 1,
    HALA_SYMBOLIC_ASSET_PACKAGE_HYBRID_SAMPLE = 2,
    HALA_SYMBOLIC_ASSET_PACKAGE_COUNT = 3
} hala_symbolic_asset_package_kind_t;

typedef enum {
    HALA_SYMBOLIC_HARDWARE_PATH_AVX2_TOKEN_SCAN = 0,
    HALA_SYMBOLIC_HARDWARE_PATH_AVX512_PATTERN_BATCH = 1,
    HALA_SYMBOLIC_HARDWARE_PATH_CUDA_HYBRID_SUBTASK = 2,
    HALA_SYMBOLIC_HARDWARE_PATH_COUNT = 3
} hala_symbolic_hardware_path_kind_t;

typedef enum {
    HALA_SYMBOLIC_COMMITMENT_PUBLIC_MAINLINE = 0,
    HALA_SYMBOLIC_COMMITMENT_INTERNAL_VALIDATION = 1,
    HALA_SYMBOLIC_COMMITMENT_COUNT = 2
} hala_symbolic_commitment_level_t;

typedef enum {
    HALA_SYMBOLIC_STAGE_ID_FOUNDATION_FREEZE = 0,
    HALA_SYMBOLIC_STAGE_ID_FIRST_USABLE = 1,
    HALA_SYMBOLIC_STAGE_ID_CROSS_MODULE = 2,
    HALA_SYMBOLIC_STAGE_ID_PERFORMANCE_CLOSURE = 3,
    HALA_SYMBOLIC_STAGE_ID_COUNT = 4
} hala_symbolic_stage_t;

typedef enum {
    HALA_SYMBOLIC_DELIVERY_CATEGORY_FUNCTIONALITY = 0,
    HALA_SYMBOLIC_DELIVERY_CATEGORY_PERFORMANCE = 1,
    HALA_SYMBOLIC_DELIVERY_CATEGORY_DIAGNOSTICS = 2,
    HALA_SYMBOLIC_DELIVERY_CATEGORY_DOCUMENTATION = 3,
    HALA_SYMBOLIC_DELIVERY_CATEGORY_TEMPLATES = 4,
    HALA_SYMBOLIC_DELIVERY_CATEGORY_PUBLIC_SAMPLES = 5,
    HALA_SYMBOLIC_DELIVERY_CATEGORY_COUNT = 6
} hala_symbolic_delivery_category_t;

#define HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION 1u
#define HALA_SYMBOLIC_OBJECT_VERSION_TAG "hala.symbolic.foundation.v1"
#define HALA_SYMBOLIC_FOUNDATION_PACKET_ID "P1-SYMBOLIC-FOUNDATION-001"
#define HALA_SYMBOLIC_FIRST_USABLE_PACKET_ID "P1-SYMBOLIC-FIRST-USABLE-001"
#define HALA_SYMBOLIC_CROSS_MODULE_PACKET_ID "P1-SYMBOLIC-CROSS-MODULE-001"
#define HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ID \
    "P1-SYMBOLIC-PERFORMANCE-CLOSURE-001"
#define HALA_SYMBOLIC_STAGE_FOUNDATION_FREEZE "foundation_freeze"
#define HALA_SYMBOLIC_STAGE_FIRST_USABLE "first_usable_capability"
#define HALA_SYMBOLIC_STAGE_CROSS_MODULE "cross_module_coordination"
#define HALA_SYMBOLIC_STAGE_PERFORMANCE_CLOSURE "performance_closure"

#define HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET_PATH "foundation_packet.json"
#define HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET_PATH \
    "acceptance_reports/foundation_freeze_snapshot.json"
#define HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET_PATH \
    "acceptance_reports/foundation_delivery_audit.json"
#define HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET_PATH \
    "first_usable_packet.json"
#define HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET_PATH \
    "cross_module_packet.json"
#define HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET_PATH \
    "performance_closure_packet.json"
#define HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET_PATH "workspace_entry.json"
#define HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET_PATH \
    "packages/symbolic-result-object-package/shared_binomial_result_object.json"
#define HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET_PATH \
    "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json"
#define HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET_PATH \
    "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json"
#define HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET_PATH \
    "teaching_samples/expression_tree_ir_teaching_sample.json"
#define HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET_PATH \
    "research_samples/lexer_parser_reproduction_sample.json"
#define HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET_PATH \
    "performance_profiles/hardware_promotion_evaluation.json"
#define HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET_PATH \
    "capabilities/formal_modeling_domain_capability.json"
#define HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET_PATH \
    "capabilities/formal_parser_asset_load_capability.json"
#define HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET_PATH \
    "capabilities/formal_rule_strategy_capability.json"

#define HALA_SYMBOLIC_INTEGRATION_TARGET_DESKTOP_SHELL 0x0001u
#define HALA_SYMBOLIC_INTEGRATION_TARGET_SCHEDULER     0x0002u
#define HALA_SYMBOLIC_INTEGRATION_TARGET_PROJECT_SPACE 0x0004u

#define HALA_SYMBOLIC_DELIVERY_CATEGORY_MASK(kind) (1u << (uint32_t)(kind))

#define HALA_SYMBOLIC_FORMAL_OBJECT_EXPRESSION_OBJECT        0x0001u
#define HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE          0x0002u
#define HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_INDEX    0x0004u
#define HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_DESCRIPTOR   0x0008u

typedef struct {
    hala_status_t status_code;
    const char* status_name;
    const char* diagnostic_tag;
    const char* severity_name;
    const char* default_message;
} hala_symbolic_status_descriptor_t;

typedef struct {
    uint32_t api_version;
    uint32_t abi_revision;
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
    const char* version_string;
    const char* object_name;
    const char* stage_name;
    const char* version_semantics;
} hala_symbolic_ir_version_descriptor_t;

typedef struct {
    HalaSymTag tag;
    const char* tag_name;
    const char* family_name;
    int32_t min_arity;
    int32_t max_arity;
    uint32_t property_flags;
} hala_symbolic_node_tag_table_entry_t;

typedef struct {
    const HalaSymExpr* expr;
    uint32_t structural_hash;
    uint32_t occurrence_count;
    uint32_t subtree_node_count;
    uint32_t first_postorder_index;
} hala_symbolic_shared_subexpression_entry_t;

typedef struct {
    hala_symbolic_shared_subexpression_entry_t* entries;
    int32_t* bucket_to_entry;
    uint32_t entry_count;
    uint32_t entry_capacity;
    uint32_t bucket_capacity;
    uint32_t shared_entry_count;
    uint32_t total_occurrences;
    uint32_t max_probe_distance;
    hala_status_t status;
} hala_symbolic_shared_subexpression_index_t;

typedef struct {
    const HalaSymExpr* root;
    HalaSymTag root_tag;
    uint32_t ir_version;
    uint32_t structural_hash;
    uint32_t node_count;
    uint32_t edge_count;
    uint32_t max_depth;
    uint32_t symbol_node_count;
    uint32_t numeric_leaf_count;
    uint32_t function_node_count;
    uint32_t validation_issue_count;
    uint32_t undefined_node_count;
    uint32_t nonfinite_numeric_count;
    uint32_t repeated_subexpression_count;
    uint32_t repeated_occurrence_count;
    uint32_t accumulated_flags;
    hala_status_t status;
    const char* object_name;
    const char* node_tag_table_name;
    const char* shared_subexpression_index_name;
    const char* ir_version_name;
} hala_symbolic_expression_object_t;

typedef struct {
    hala_symbolic_workflow_kind_t kind;
    const char* workflow_name;
    const char* public_scope;
    const char* upstream_dependency;
    const char* downstream_consumer;
    const char* benchmark_reference;
    uint32_t public_commitment;
} hala_symbolic_workflow_contract_t;

typedef struct {
    hala_symbolic_asset_package_kind_t kind;
    const char* package_name;
    const char* canonical_path;
    const char* description;
    uint32_t workflow_mask;
    uint32_t desktop_shell_visible;
    uint32_t scheduler_visible;
    uint32_t project_space_visible;
} hala_symbolic_asset_package_t;

typedef struct {
    const char* sample_name;
    const char* scenario_name;
    const char* expression_text;
    uint32_t workflow_mask;
    uint32_t minimum_node_count;
    uint32_t minimum_shared_subexpression_count;
    double minimum_functionality_score;
    double minimum_stability_score;
    double minimum_performance_score;
    const char* expected_interpretation;
} hala_symbolic_acceptance_sample_t;

typedef struct {
    const char* gate_name;
    double functionality_floor;
    double stability_floor;
    double performance_floor;
    uint32_t long_regression_window;
    uint32_t requires_engineer_workflow;
    uint32_t requires_researcher_workflow;
} hala_symbolic_acceptance_gate_t;

typedef struct {
    double functionality_score;
    double stability_score;
    double performance_score;
    uint32_t functionality_pass;
    uint32_t stability_pass;
    uint32_t performance_pass;
    hala_status_t status;
} hala_symbolic_acceptance_report_t;

typedef struct {
    hala_symbolic_hardware_path_kind_t kind;
    const char* path_name;
    const char* scope_name;
    const char* promotion_rule;
    uint32_t promoted_to_mainline;
    uint32_t workflow_mask;
} hala_symbolic_hardware_path_t;

typedef struct {
    const char* object_id;
    const char* display_name;
    const char* asset_path;
    hala_symbolic_commitment_level_t commitment;
    uint32_t object_mask;
    uint32_t workflow_mask;
    uint32_t integration_target_mask;
    uint32_t schema_version;
    const char* version_tag;
} hala_symbolic_formal_object_t;

typedef struct {
    hala_symbolic_asset_package_kind_t kind;
    const char* display_name;
    const char* asset_path;
    hala_symbolic_commitment_level_t commitment;
    uint32_t included_object_mask;
    uint32_t workflow_mask;
    uint32_t integration_target_mask;
    uint32_t schema_version;
    const char* version_tag;
} hala_symbolic_formal_asset_pack_t;

typedef struct {
    const char* asset_id;
    const char* display_name;
    const char* asset_path;
    const char* scenario_name;
    hala_symbolic_commitment_level_t commitment;
    uint32_t workflow_mask;
} hala_symbolic_template_asset_t;

typedef struct {
    const char* bridge_id;
    const char* upstream_name;
    const char* scope_name;
    const char* replacement_plan;
    const char* exit_condition;
    hala_symbolic_commitment_level_t commitment;
} hala_symbolic_external_bridge_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    hala_symbolic_commitment_level_t commitment;
    hala_symbolic_stage_t current_stage;
    hala_symbolic_stage_t review_stage;
    uint32_t workflow_mask;
    uint32_t frozen_object_mask;
    const char* const* supporting_assets;
    uint32_t supporting_asset_count;
    uint32_t integration_target_mask;
    const char* const* user_roles;
    uint32_t user_role_count;
    uint32_t delivery_category_mask;
    const char* review_rule;
} hala_symbolic_capability_commitment_t;

typedef struct {
    hala_symbolic_stage_t stage;
    const char* focus;
    const char* const* exit_criteria;
    uint32_t exit_criteria_count;
    const char* const* blocked_by;
    uint32_t blocked_by_count;
    const char* const* promotion_targets;
    uint32_t promotion_target_count;
} hala_symbolic_stage_milestone_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    hala_symbolic_stage_t stage;
    hala_symbolic_workflow_kind_t workflow_kind;
    hala_symbolic_asset_package_kind_t primary_asset_kind;
    const char* primary_asset_path;
    const char* acceptance_sample_name;
    const char* capability_asset_path;
    const char* const* reusable_asset_paths;
    uint32_t reusable_asset_path_count;
    const char* const* supporting_asset_paths;
    uint32_t supporting_asset_path_count;
    const char* review_rule;
} hala_symbolic_first_usable_workflow_profile_t;

typedef struct {
    const char* packet_id;
    const char* stage_name;
    const char* const* frozen_objects;
    uint32_t frozen_object_count;
    const char* const* public_capabilities;
    uint32_t public_capability_count;
    const char* const* internal_validation_capabilities;
    uint32_t internal_validation_capability_count;
    const char* const* runtime_alignment;
    uint32_t runtime_alignment_count;
    const char* const* integration_targets;
    uint32_t integration_target_count;
    const char* const* reference_profiles;
    uint32_t reference_profile_count;
    const hala_symbolic_ir_version_descriptor_t* ir_version_descriptor;
    const hala_symbolic_formal_object_t* formal_objects;
    uint32_t formal_object_count;
    const hala_symbolic_formal_asset_pack_t* formal_asset_packs;
    uint32_t formal_asset_pack_count;
    const hala_symbolic_workflow_contract_t* workflow_contracts;
    uint32_t workflow_contract_count;
    const hala_symbolic_acceptance_gate_t* acceptance_gate;
    const hala_symbolic_acceptance_sample_t* acceptance_samples;
    uint32_t acceptance_sample_count;
    const hala_symbolic_template_asset_t* template_assets;
    uint32_t template_asset_count;
    const hala_symbolic_hardware_path_t* hardware_paths;
    uint32_t hardware_path_count;
    const hala_symbolic_external_bridge_t* external_bridges;
    uint32_t external_bridge_count;
    const hala_symbolic_capability_commitment_t* capability_commitments;
    uint32_t capability_commitment_count;
    const hala_symbolic_stage_milestone_t* stage_milestones;
    uint32_t stage_milestone_count;
    const char* const* workspace_targets;
    uint32_t workspace_target_count;
    const char* delivery_audit_asset_path;
} hala_symbolic_foundation_packet_t;

typedef struct {
    hala_symbolic_asset_package_kind_t package_kind;
    const char* package_name;
    const char* asset_path;
    const char* const* frozen_objects;
    uint32_t frozen_object_count;
    char* expression_text;
    char* normalized_expression_text;
    hala_symbolic_expression_object_t expression_object;
    const hala_symbolic_node_tag_table_entry_t* node_tag_table;
    uint32_t node_tag_table_count;
    hala_symbolic_shared_subexpression_index_t shared_subexpression_index;
    const hala_symbolic_ir_version_descriptor_t* ir_version_descriptor;
    const hala_symbolic_asset_package_t* asset_package;
    const hala_symbolic_formal_asset_pack_t* formal_asset_pack;
    const char* const* workspace_targets;
    uint32_t workspace_target_count;
    hala_status_t status;
} hala_symbolic_result_object_package_t;

typedef struct {
    hala_symbolic_asset_package_kind_t package_kind;
    const char* package_name;
    const char* asset_path;
    const char* const* frozen_objects;
    uint32_t frozen_object_count;
    char* expression_text;
    char* normalized_expression_text;
    hala_symbolic_expression_object_t expression_object;
    const hala_symbolic_node_tag_table_entry_t* node_tag_table;
    uint32_t node_tag_table_count;
    hala_symbolic_shared_subexpression_index_t shared_subexpression_index;
    const hala_symbolic_ir_version_descriptor_t* ir_version_descriptor;
    char* selected_strategy;
    const char** rewrite_rules;
    uint32_t rewrite_rule_count;
    const char** reusable_cache_keys;
    uint32_t reusable_cache_key_count;
    const hala_symbolic_asset_package_t* asset_package;
    const hala_symbolic_formal_asset_pack_t* formal_asset_pack;
    const char* const* workspace_targets;
    uint32_t workspace_target_count;
    hala_status_t status;
} hala_symbolic_rule_rewrite_cache_package_t;

typedef struct {
    hala_symbolic_asset_package_kind_t package_kind;
    const char* package_name;
    const char* asset_path;
    const char* const* frozen_objects;
    uint32_t frozen_object_count;
    char* expression_text;
    char* normalized_expression_text;
    hala_symbolic_expression_object_t expression_object;
    const hala_symbolic_node_tag_table_entry_t* node_tag_table;
    uint32_t node_tag_table_count;
    hala_symbolic_shared_subexpression_index_t shared_subexpression_index;
    const hala_symbolic_ir_version_descriptor_t* ir_version_descriptor;
    const char** numeric_binding_names;
    double* numeric_binding_values;
    uint32_t numeric_binding_count;
    uint32_t has_numeric_preview;
    double numeric_preview;
    const hala_symbolic_acceptance_sample_t* acceptance_sample;
    const char* acceptance_sample_name;
    const hala_symbolic_asset_package_t* asset_package;
    const hala_symbolic_formal_asset_pack_t* formal_asset_pack;
    const char* const* workspace_targets;
    uint32_t workspace_target_count;
    hala_status_t status;
} hala_symbolic_hybrid_sample_package_t;

typedef struct {
    hala_symbolic_expression_object_t expression_object;
    const hala_symbolic_node_tag_table_entry_t* node_tag_table;
    uint32_t node_tag_table_count;
    hala_symbolic_shared_subexpression_index_t shared_subexpression_index;
    const hala_symbolic_ir_version_descriptor_t* ir_version_descriptor;
    const char* const* frozen_objects;
    uint32_t frozen_object_count;
    hala_symbolic_acceptance_gate_t acceptance_gate;
    hala_symbolic_acceptance_report_t acceptance_report;
    const hala_symbolic_acceptance_sample_t* acceptance_sample;
    const char* acceptance_sample_name;
    const hala_symbolic_workflow_contract_t* workflow_contract;
    const hala_symbolic_asset_package_t* primary_asset_package;
    const hala_symbolic_formal_asset_pack_t* primary_formal_asset_pack;
    const hala_symbolic_foundation_packet_t* foundation_packet;
    const char* desktop_shell_entry;
    const char* scheduler_entry;
    const char* project_space_entry;
    const char* const* workspace_targets;
    uint32_t workspace_target_count;
    hala_status_t status;
} hala_symbolic_workspace_entry_t;

typedef struct {
    const char* capability_id;
    const char* display_name;
    const char* asset_path;
    hala_symbolic_stage_t stage;
    hala_symbolic_workflow_kind_t workflow_kind;
    hala_symbolic_asset_package_kind_t primary_asset_kind;
    const hala_symbolic_acceptance_sample_t* acceptance_sample;
    const hala_symbolic_formal_asset_pack_t* primary_asset_pack;
    const char* const* reusable_asset_paths;
    uint32_t reusable_asset_path_count;
    const char* const* supporting_asset_paths;
    uint32_t supporting_asset_path_count;
    const char* review_rule;
    HalaSymContext* owned_context;
    const HalaSymExpr* root;
    hala_symbolic_result_object_package_t result_object_package;
    hala_symbolic_rule_rewrite_cache_package_t rule_rewrite_cache_package;
    hala_symbolic_hybrid_sample_package_t hybrid_sample_package;
    hala_symbolic_workspace_entry_t workspace_entry;
    uint32_t acceptance_passed;
    hala_status_t status;
} hala_symbolic_first_usable_workflow_capability_t;

typedef struct {
    const char* packet_id;
    hala_symbolic_stage_t stage;
    uint32_t schema_version;
    const char* version_tag;
    uint32_t foundation_ready;
    uint32_t first_usable_ready;
    uint32_t cross_module_ready;
    uint32_t review_ready;
    uint32_t performance_closure_ready;
    uint32_t evaluation_count;
    uint32_t performance_pass_count;
    double minimum_performance_score;
    uint32_t review_commitment_count;
    uint32_t hardware_path_count;
    uint32_t evaluation_ready_path_count;
    uint32_t gain_evidence_path_count;
    uint32_t promotion_ready_path_count;
    uint32_t promoted_path_count;
    uint32_t deferred_path_count;
    uint32_t workflow_count;
    uint32_t long_regression_window;
    uint32_t regression_window_green;
    uint32_t user_visible_gain_evidence;
    const char* performance_profile_asset_path;
    const hala_symbolic_stage_milestone_t* stage_milestone;
    hala_status_t status;
} hala_symbolic_performance_closure_packet_t;

HALA_EXPORT const hala_symbolic_ir_version_descriptor_t* hala_symbolic_ir_version_descriptor_get(void);
HALA_EXPORT const char* hala_symbolic_commitment_level_name(
    hala_symbolic_commitment_level_t level);
HALA_EXPORT const char* hala_symbolic_stage_name(hala_symbolic_stage_t stage);
HALA_EXPORT const char* hala_symbolic_delivery_category_name(
    hala_symbolic_delivery_category_t category);
HALA_EXPORT int32_t hala_symbolic_status_descriptor_count(void);
HALA_EXPORT const hala_symbolic_status_descriptor_t* hala_symbolic_status_descriptor_get(
    int32_t index);
HALA_EXPORT const hala_symbolic_status_descriptor_t* hala_symbolic_status_descriptor_find(
    hala_status_t status_code);
HALA_EXPORT const char* hala_symbolic_status_name(hala_status_t status_code);
HALA_EXPORT const char* hala_symbolic_status_diagnostic_tag(
    hala_status_t status_code);
HALA_EXPORT const char* hala_symbolic_status_message(hala_status_t status_code);

HALA_EXPORT int32_t hala_symbolic_node_tag_table_count(void);
HALA_EXPORT const hala_symbolic_node_tag_table_entry_t* hala_symbolic_node_tag_table_get(int32_t index);
HALA_EXPORT const hala_symbolic_node_tag_table_entry_t* hala_symbolic_node_tag_table_find(HalaSymTag tag);

HALA_EXPORT hala_status_t hala_symbolic_expression_object_init(
    hala_symbolic_expression_object_t* out,
    const HalaSymExpr* root);

HALA_EXPORT hala_status_t hala_symbolic_shared_subexpression_index_init(
    hala_symbolic_shared_subexpression_index_t* out);
HALA_EXPORT hala_status_t hala_symbolic_shared_subexpression_index_build(
    hala_symbolic_shared_subexpression_index_t* out,
    const HalaSymExpr* root);
HALA_EXPORT void hala_symbolic_shared_subexpression_index_destroy(
    hala_symbolic_shared_subexpression_index_t* index);
HALA_EXPORT const hala_symbolic_shared_subexpression_entry_t* hala_symbolic_shared_subexpression_index_get(
    const hala_symbolic_shared_subexpression_index_t* index,
    int32_t entry_index);
HALA_EXPORT const hala_symbolic_shared_subexpression_entry_t* hala_symbolic_shared_subexpression_index_find(
    const hala_symbolic_shared_subexpression_index_t* index,
    const HalaSymExpr* expr);

HALA_EXPORT hala_status_t hala_symbolic_result_object_package_init(
    hala_symbolic_result_object_package_t* out);
HALA_EXPORT hala_status_t hala_symbolic_result_object_package_build(
    hala_symbolic_result_object_package_t* out,
    const HalaSymExpr* root,
    const char* expression_text);
HALA_EXPORT void hala_symbolic_result_object_package_destroy(
    hala_symbolic_result_object_package_t* package);

HALA_EXPORT hala_status_t hala_symbolic_rule_rewrite_cache_package_init(
    hala_symbolic_rule_rewrite_cache_package_t* out);
HALA_EXPORT hala_status_t hala_symbolic_rule_rewrite_cache_package_build(
    hala_symbolic_rule_rewrite_cache_package_t* out,
    const HalaSymExpr* root,
    const char* expression_text,
    const char* selected_strategy,
    const char* const* rewrite_rules,
    uint32_t rewrite_rule_count);
HALA_EXPORT void hala_symbolic_rule_rewrite_cache_package_destroy(
    hala_symbolic_rule_rewrite_cache_package_t* package);

HALA_EXPORT hala_status_t hala_symbolic_hybrid_sample_package_init(
    hala_symbolic_hybrid_sample_package_t* out);
HALA_EXPORT hala_status_t hala_symbolic_hybrid_sample_package_build(
    hala_symbolic_hybrid_sample_package_t* out,
    const HalaSymExpr* root,
    const char* expression_text,
    const char* sample_name,
    const char* const* numeric_binding_names,
    const double* numeric_binding_values,
    uint32_t numeric_binding_count);
HALA_EXPORT void hala_symbolic_hybrid_sample_package_destroy(
    hala_symbolic_hybrid_sample_package_t* package);

HALA_EXPORT int32_t hala_symbolic_workflow_contract_count(void);
HALA_EXPORT const hala_symbolic_workflow_contract_t* hala_symbolic_workflow_contract_get(int32_t index);
HALA_EXPORT const hala_symbolic_workflow_contract_t* hala_symbolic_workflow_contract_find(
    hala_symbolic_workflow_kind_t kind);

HALA_EXPORT int32_t hala_symbolic_asset_package_count(void);
HALA_EXPORT const hala_symbolic_asset_package_t* hala_symbolic_asset_package_get(int32_t index);
HALA_EXPORT const hala_symbolic_asset_package_t* hala_symbolic_asset_package_find(
    hala_symbolic_asset_package_kind_t kind);

HALA_EXPORT int32_t hala_symbolic_frozen_object_count(void);
HALA_EXPORT const char* hala_symbolic_frozen_object_get(int32_t index);
HALA_EXPORT int32_t hala_symbolic_public_capability_count(void);
HALA_EXPORT const char* hala_symbolic_public_capability_get(int32_t index);
HALA_EXPORT int32_t hala_symbolic_internal_validation_capability_count(void);
HALA_EXPORT const char* hala_symbolic_internal_validation_capability_get(int32_t index);
HALA_EXPORT int32_t hala_symbolic_runtime_alignment_count(void);
HALA_EXPORT const char* hala_symbolic_runtime_alignment_get(int32_t index);
HALA_EXPORT int32_t hala_symbolic_integration_target_count(void);
HALA_EXPORT const char* hala_symbolic_integration_target_get(int32_t index);
HALA_EXPORT int32_t hala_symbolic_reference_profile_count(void);
HALA_EXPORT const char* hala_symbolic_reference_profile_get(int32_t index);

HALA_EXPORT int32_t hala_symbolic_formal_object_count(void);
HALA_EXPORT const hala_symbolic_formal_object_t* hala_symbolic_formal_object_get(int32_t index);
HALA_EXPORT const hala_symbolic_formal_object_t* hala_symbolic_formal_object_find(
    const char* object_id);

HALA_EXPORT int32_t hala_symbolic_formal_asset_pack_count(void);
HALA_EXPORT const hala_symbolic_formal_asset_pack_t* hala_symbolic_formal_asset_pack_get(
    int32_t index);
HALA_EXPORT const hala_symbolic_formal_asset_pack_t* hala_symbolic_formal_asset_pack_find(
    hala_symbolic_asset_package_kind_t kind);

HALA_EXPORT int32_t hala_symbolic_acceptance_sample_count(void);
HALA_EXPORT const hala_symbolic_acceptance_sample_t* hala_symbolic_acceptance_sample_get(int32_t index);
HALA_EXPORT const hala_symbolic_acceptance_sample_t* hala_symbolic_acceptance_sample_find(
    const char* sample_name);

HALA_EXPORT hala_status_t hala_symbolic_acceptance_gate_default(
    hala_symbolic_acceptance_gate_t* out);
HALA_EXPORT hala_status_t hala_symbolic_acceptance_report_build(
    const hala_symbolic_expression_object_t* object,
    const hala_symbolic_shared_subexpression_index_t* index,
    const hala_symbolic_acceptance_gate_t* gate,
    hala_symbolic_acceptance_report_t* out);
HALA_EXPORT hala_status_t hala_symbolic_acceptance_report_build_for_sample(
    const hala_symbolic_expression_object_t* object,
    const hala_symbolic_shared_subexpression_index_t* index,
    const hala_symbolic_acceptance_gate_t* gate,
    const hala_symbolic_acceptance_sample_t* sample,
    hala_symbolic_acceptance_report_t* out);

HALA_EXPORT int32_t hala_symbolic_hardware_path_count(void);
HALA_EXPORT const hala_symbolic_hardware_path_t* hala_symbolic_hardware_path_get(int32_t index);
HALA_EXPORT const hala_symbolic_hardware_path_t* hala_symbolic_hardware_path_find(
    hala_symbolic_hardware_path_kind_t kind);

HALA_EXPORT int32_t hala_symbolic_template_asset_count(void);
HALA_EXPORT const hala_symbolic_template_asset_t* hala_symbolic_template_asset_get(int32_t index);
HALA_EXPORT const hala_symbolic_template_asset_t* hala_symbolic_template_asset_find(
    const char* asset_id);

HALA_EXPORT int32_t hala_symbolic_external_bridge_count(void);
HALA_EXPORT const hala_symbolic_external_bridge_t* hala_symbolic_external_bridge_get(int32_t index);
HALA_EXPORT const hala_symbolic_external_bridge_t* hala_symbolic_external_bridge_find(
    const char* bridge_id);

HALA_EXPORT int32_t hala_symbolic_capability_commitment_count(void);
HALA_EXPORT const hala_symbolic_capability_commitment_t* hala_symbolic_capability_commitment_get(
    int32_t index);
HALA_EXPORT const hala_symbolic_capability_commitment_t* hala_symbolic_capability_commitment_find(
    const char* capability_id);

HALA_EXPORT int32_t hala_symbolic_stage_milestone_count(void);
HALA_EXPORT const hala_symbolic_stage_milestone_t* hala_symbolic_stage_milestone_get(
    int32_t index);
HALA_EXPORT const hala_symbolic_stage_milestone_t* hala_symbolic_stage_milestone_find(
    hala_symbolic_stage_t stage);

HALA_EXPORT int32_t hala_symbolic_first_usable_workflow_profile_count(void);
HALA_EXPORT const hala_symbolic_first_usable_workflow_profile_t* hala_symbolic_first_usable_workflow_profile_get(
    int32_t index);
HALA_EXPORT const hala_symbolic_first_usable_workflow_profile_t* hala_symbolic_first_usable_workflow_profile_find(
    const char* capability_id);
HALA_EXPORT const hala_symbolic_first_usable_workflow_profile_t* hala_symbolic_first_usable_workflow_profile_find_by_workflow(
    hala_symbolic_workflow_kind_t workflow_kind);
HALA_EXPORT const char* hala_symbolic_first_usable_packet_asset_path(void);
HALA_EXPORT const char* hala_symbolic_cross_module_packet_asset_path(void);
HALA_EXPORT const char* hala_symbolic_performance_closure_packet_asset_path(void);

HALA_EXPORT int32_t hala_symbolic_workspace_target_count(void);
HALA_EXPORT const char* hala_symbolic_workspace_target_get(int32_t index);
HALA_EXPORT const char* hala_symbolic_foundation_delivery_audit_asset_path(void);

HALA_EXPORT const hala_symbolic_foundation_packet_t* hala_symbolic_foundation_packet_get(void);
HALA_EXPORT hala_status_t hala_symbolic_first_usable_workflow_capability_init(
    hala_symbolic_first_usable_workflow_capability_t* out);
HALA_EXPORT hala_status_t hala_symbolic_first_usable_workflow_capability_build(
    hala_symbolic_first_usable_workflow_capability_t* out,
    const char* capability_id);
HALA_EXPORT hala_status_t hala_symbolic_first_usable_workflow_capability_build_by_workflow(
    hala_symbolic_first_usable_workflow_capability_t* out,
    hala_symbolic_workflow_kind_t workflow_kind);
HALA_EXPORT void hala_symbolic_first_usable_workflow_capability_destroy(
    hala_symbolic_first_usable_workflow_capability_t* capability);

HALA_EXPORT hala_status_t hala_symbolic_workspace_entry_init(
    hala_symbolic_workspace_entry_t* out);
HALA_EXPORT hala_status_t hala_symbolic_workspace_entry_build(
    hala_symbolic_workspace_entry_t* out,
    const HalaSymExpr* root,
    hala_symbolic_workflow_kind_t workflow_kind,
    hala_symbolic_asset_package_kind_t asset_kind);
HALA_EXPORT hala_status_t hala_symbolic_workspace_entry_build_for_sample(
    hala_symbolic_workspace_entry_t* out,
    const HalaSymExpr* root,
    hala_symbolic_workflow_kind_t workflow_kind,
    hala_symbolic_asset_package_kind_t asset_kind,
    const char* sample_name);
HALA_EXPORT void hala_symbolic_workspace_entry_destroy(
    hala_symbolic_workspace_entry_t* entry);

HALA_EXPORT hala_status_t hala_symbolic_performance_closure_packet_init(
    hala_symbolic_performance_closure_packet_t* out);
HALA_EXPORT hala_status_t hala_symbolic_performance_closure_packet_build(
    hala_symbolic_performance_closure_packet_t* out);
HALA_EXPORT void hala_symbolic_performance_closure_packet_destroy(
    hala_symbolic_performance_closure_packet_t* packet);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* HALA_SYMBOLIC_EXPR_H */
