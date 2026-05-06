/**
 * hala_symbolic_expr.c - Symbolic expression tree engine implementation
 *
 * Full implementation of hala_symbolic_expr.h API.
 * No external dependencies beyond standard C library + HaLa platform/memory.
 */

#define HALA_BUILDING
#include "hala_symbolic_expr.h"
#include "hala_symbolic_parser.h"
#include "../include/hala_mempool.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <inttypes.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>

/* Internal constants */
#define SYM_POOL_BLOCK_SIZE   (64u * 1024u)
#define SYM_STR_TABLE_INIT    256u
#define SYM_INTERN_TABLE_INIT 512u
#define SYM_LOAD_FACTOR_NUM   7u
#define SYM_LOAD_FACTOR_DEN   10u
#define SYM_EXPR_POOL_SLAB_CAPACITY 256u

typedef struct HalaSymArenaPage {
    uint8_t* data;
    size_t used;
    struct HalaSymArenaPage* next;
} HalaSymArenaPage;

typedef struct HalaSymArenaLargeAlloc {
    void* ptr;
    size_t size;
    struct HalaSymArenaLargeAlloc* next;
} HalaSymArenaLargeAlloc;

/* Context definition (opaque in header) */
struct HalaSymContext {
    hala_page_pool_t* page_pool;
    hala_obj_pool_t* expr_pool;
    HalaSymArenaPage* arena_pages;
    HalaSymArenaLargeAlloc* arena_large_allocs;
    size_t arena_page_size;
    size_t arena_bytes_used;
    size_t arena_oversize_bytes;
    size_t expr_slot_size;
    struct {
        const char** entries;
        uint32_t     capacity;
        uint32_t     count;
    } strings;
    struct {
        HalaSymExpr** entries;
        uint32_t      capacity;
        uint32_t      count;
    } interns;
    uint32_t expr_count;
};

static size_t sym_align_up(size_t value, size_t alignment) {
    return (value + alignment - 1u) & ~(alignment - 1u);
}

static void hala_sym_context_arena_release(HalaSymContext* ctx) {
    if (!ctx) return;

    while (ctx->arena_pages) {
        HalaSymArenaPage* page = ctx->arena_pages;
        ctx->arena_pages = page->next;
        hala_page_pool_release(ctx->page_pool, page->data);
        hala_free(page);
    }

    while (ctx->arena_large_allocs) {
        HalaSymArenaLargeAlloc* allocation = ctx->arena_large_allocs;
        ctx->arena_large_allocs = allocation->next;
        hala_free(allocation->ptr);
        hala_free(allocation);
    }

    ctx->arena_bytes_used = 0u;
    ctx->arena_oversize_bytes = 0u;
}

static bool hala_sym_context_allocator_init(HalaSymContext* ctx) {
    hala_page_pool_config_t page_config;
    hala_obj_pool_config_t expr_config;

    if (!ctx) return false;

    page_config = hala_page_pool_config_default();
    page_config.page_size = SYM_POOL_BLOCK_SIZE;
    page_config.max_pages = 16u;
    page_config.zero_on_alloc = false;

    ctx->page_pool = hala_page_pool_create(&page_config);
    if (!ctx->page_pool) return false;

    memset(&expr_config, 0, sizeof(expr_config));
    expr_config.object_size = sizeof(HalaSymExpr);
    expr_config.alignment = HALA_ALIGNMENT;
    expr_config.slab_capacity = SYM_EXPR_POOL_SLAB_CAPACITY;
    expr_config.zero_on_alloc = true;
    expr_config.name = "symbolic.expr.node";

    ctx->expr_pool = hala_obj_pool_create(&expr_config);
    if (!ctx->expr_pool) {
        hala_page_pool_destroy(ctx->page_pool);
        ctx->page_pool = NULL;
        return false;
    }

    ctx->arena_page_size = page_config.page_size;
    ctx->expr_slot_size = sym_align_up(sizeof(HalaSymExpr), HALA_ALIGNMENT);
    return true;
}

static void* hala_sym_context_arena_alloc(HalaSymContext* ctx, size_t size, size_t alignment) {
    HalaSymArenaPage* page;
    size_t aligned_used;
    size_t padding;

    if (!ctx) return NULL;
    if (size == 0u) size = 1u;
    if (alignment == 0u || (alignment & (alignment - 1u)) != 0u) {
        alignment = sizeof(void*);
    }
    if (alignment < sizeof(void*)) alignment = sizeof(void*);
    if (size > SIZE_MAX - alignment) return NULL;

    if (size > ctx->arena_page_size) {
        void* ptr = hala_alloc(size);
        HalaSymArenaLargeAlloc* allocation;
        if (!ptr) return NULL;
        allocation = (HalaSymArenaLargeAlloc*)hala_alloc(sizeof(*allocation));
        if (!allocation) {
            hala_free(ptr);
            return NULL;
        }
        allocation->ptr = ptr;
        allocation->size = size;
        allocation->next = ctx->arena_large_allocs;
        ctx->arena_large_allocs = allocation;
        ctx->arena_bytes_used += size;
        ctx->arena_oversize_bytes += size;
        return ptr;
    }

    page = ctx->arena_pages;
    if (!page) {
        void* raw_page = hala_page_pool_acquire(ctx->page_pool);
        HalaSymArenaPage* page_header;
        if (!raw_page) return NULL;
        page_header = (HalaSymArenaPage*)hala_alloc(sizeof(*page_header));
        if (!page_header) {
            hala_page_pool_release(ctx->page_pool, raw_page);
            return NULL;
        }
        page_header->data = (uint8_t*)raw_page;
        page_header->used = 0u;
        page_header->next = NULL;
        ctx->arena_pages = page_header;
        page = page_header;
    }

    aligned_used = sym_align_up(page->used, alignment);
    if (aligned_used + size > ctx->arena_page_size) {
        void* raw_page = hala_page_pool_acquire(ctx->page_pool);
        HalaSymArenaPage* page_header;
        if (!raw_page) return NULL;
        page_header = (HalaSymArenaPage*)hala_alloc(sizeof(*page_header));
        if (!page_header) {
            hala_page_pool_release(ctx->page_pool, raw_page);
            return NULL;
        }
        page_header->data = (uint8_t*)raw_page;
        page_header->used = 0u;
        page_header->next = ctx->arena_pages;
        ctx->arena_pages = page_header;
        page = page_header;
        aligned_used = 0u;
    }

    padding = aligned_used - page->used;
    page->used = aligned_used + size;
    ctx->arena_bytes_used += padding + size;
    return page->data + aligned_used;
}

static void hala_sym_context_intern_remove(HalaSymContext* ctx, HalaSymExpr* expr) {
    uint32_t mask;
    uint32_t index;

    if (!ctx || !expr || !ctx->interns.entries || ctx->interns.count == 0u) return;
    if ((expr->flags & HALA_SYM_FLAG_HASHED) == 0u) return;

    mask = ctx->interns.capacity - 1u;
    index = expr->hash & mask;
    while (ctx->interns.entries[index]) {
        if (ctx->interns.entries[index] == expr) {
            uint32_t next = (index + 1u) & mask;
            ctx->interns.entries[index] = NULL;
            if (ctx->interns.count > 0u) ctx->interns.count--;
            while (ctx->interns.entries[next]) {
                HalaSymExpr* displaced = ctx->interns.entries[next];
                uint32_t home = displaced->hash & mask;
                ctx->interns.entries[next] = NULL;
                while (ctx->interns.entries[home]) {
                    home = (home + 1u) & mask;
                }
                ctx->interns.entries[home] = displaced;
                next = (next + 1u) & mask;
            }
            return;
        }
        index = (index + 1u) & mask;
    }
}

/* FNV-1a 32-bit hash for strings */
static uint32_t hash_mem(const char* s, size_t len) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint32_t)(unsigned char)s[i];
        h *= 16777619u;
    }
    return h;
}

static uint32_t hash_str(const char* s) {
    return hash_mem(s, strlen(s));
}

/* Hash combine (boost-style) */
static uint32_t hash_combine(uint32_t seed, uint32_t v) {
    seed ^= v + 0x9e3779b9u + (seed << 6) + (seed >> 2);
    return seed;
}

/* GCD for rational reduction */
static int64_t gcd_i64(int64_t a, int64_t b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) { int64_t t = b; b = a % b; a = t; }
    return a;
}

/* Allocate an expression node from the pool */
static HalaSymExpr* alloc_expr(HalaSymContext* ctx) {
    HalaSymExpr* e = (HalaSymExpr*)hala_obj_pool_alloc(ctx->expr_pool);
    if (!e) return NULL;
    memset(e, 0, sizeof(HalaSymExpr));
    e->ref_count = 1;
    ctx->expr_count++;
    return e;
}

/* Allocate a children pointer array from the pool */
static HalaSymExpr** alloc_children(HalaSymContext* ctx, uint32_t count) {
    if (count == 0) return NULL;
    HalaSymExpr** c = (HalaSymExpr**)hala_sym_context_arena_alloc(
        ctx,
        sizeof(HalaSymExpr*) * count,
        HALA_ALIGNMENT);
    if (c) memset(c, 0, sizeof(HalaSymExpr*) * count);
    return c;
}

/* String intern table grow */
static void grow_string_table(HalaSymContext* ctx) {
    uint32_t old_cap = ctx->strings.capacity;
    uint32_t new_cap = old_cap * 2;
    const char** new_entries = (const char**)hala_calloc(new_cap, sizeof(const char*));
    if (!new_entries) return;
    for (uint32_t i = 0; i < old_cap; i++) {
        const char* s = ctx->strings.entries[i];
        if (!s) continue;
        uint32_t idx = hash_str(s) & (new_cap - 1);
        while (new_entries[idx]) idx = (idx + 1) & (new_cap - 1);
        new_entries[idx] = s;
    }
    hala_free(ctx->strings.entries);
    ctx->strings.entries  = new_entries;
    ctx->strings.capacity = new_cap;
}

static const char* intern_string_len(HalaSymContext* ctx, const char* str, uint32_t len) {
    if (!str) return NULL;
    if (ctx->strings.count * SYM_LOAD_FACTOR_DEN >= ctx->strings.capacity * SYM_LOAD_FACTOR_NUM)
        grow_string_table(ctx);
    uint32_t mask = ctx->strings.capacity - 1;
    uint32_t idx  = hash_mem(str, len) & mask;
    while (ctx->strings.entries[idx]) {
        const char* existing = ctx->strings.entries[idx];
        if (strlen(existing) == (size_t)len && memcmp(existing, str, len) == 0)
            return existing;
        idx = (idx + 1) & mask;
    }
    char* copy = (char*)hala_sym_context_arena_alloc(ctx, len + 1u, sizeof(char));
    if (!copy) return NULL;
    memcpy(copy, str, len);
    copy[len] = '\0';
    ctx->strings.entries[idx] = copy;
    ctx->strings.count++;
    return copy;
}

static const char* intern_string(HalaSymContext* ctx, const char* str) {
    if (!str) return NULL;
    return intern_string_len(ctx, str, (uint32_t)strlen(str));
}

/* CSE intern table grow */
static void grow_intern_table(HalaSymContext* ctx) {
    uint32_t old_cap = ctx->interns.capacity;
    uint32_t new_cap = old_cap * 2;
    HalaSymExpr** new_entries = (HalaSymExpr**)hala_calloc(new_cap, sizeof(HalaSymExpr*));
    if (!new_entries) return;
    for (uint32_t i = 0; i < old_cap; i++) {
        HalaSymExpr* e = ctx->interns.entries[i];
        if (!e) continue;
        uint32_t idx = e->hash & (new_cap - 1);
        while (new_entries[idx]) idx = (idx + 1) & (new_cap - 1);
        new_entries[idx] = e;
    }
    hala_free(ctx->interns.entries);
    ctx->interns.entries  = new_entries;
    ctx->interns.capacity = new_cap;
}


/* ===================================================================
 * Context management
 * =================================================================== */

HALA_EXPORT HalaSymContext* hala_sym_context_create(void) {
    HalaSymContext* ctx = (HalaSymContext*)hala_calloc(1, sizeof(HalaSymContext));
    if (!ctx) return NULL;
    if (!hala_sym_context_allocator_init(ctx)) { hala_free(ctx); return NULL; }
    ctx->strings.capacity = SYM_STR_TABLE_INIT;
    ctx->strings.entries  = (const char**)hala_calloc(SYM_STR_TABLE_INIT, sizeof(const char*));
    ctx->interns.capacity = SYM_INTERN_TABLE_INIT;
    ctx->interns.entries  = (HalaSymExpr**)hala_calloc(SYM_INTERN_TABLE_INIT, sizeof(HalaSymExpr*));
    if (!ctx->strings.entries || !ctx->interns.entries) {
        hala_free(ctx->strings.entries);
        hala_free(ctx->interns.entries);
        hala_obj_pool_destroy(ctx->expr_pool);
        hala_page_pool_destroy(ctx->page_pool);
        hala_free(ctx);
        return NULL;
    }
    return ctx;
}

HALA_EXPORT void hala_sym_context_destroy(HalaSymContext* ctx) {
    if (!ctx) return;
    hala_sym_context_arena_release(ctx);
    hala_obj_pool_reset(ctx->expr_pool);
    hala_obj_pool_destroy(ctx->expr_pool);
    hala_page_pool_destroy(ctx->page_pool);
    hala_free(ctx->strings.entries);
    hala_free(ctx->interns.entries);
    hala_free(ctx);
}

HALA_EXPORT void hala_sym_context_reset(HalaSymContext* ctx) {
    if (!ctx) return;
    hala_sym_context_arena_release(ctx);
    hala_obj_pool_reset(ctx->expr_pool);
    memset(ctx->strings.entries, 0, ctx->strings.capacity * sizeof(const char*));
    ctx->strings.count = 0;
    memset(ctx->interns.entries, 0, ctx->interns.capacity * sizeof(HalaSymExpr*));
    ctx->interns.count = 0;
    ctx->expr_count = 0;
}

HALA_EXPORT HalaSymContextStats hala_sym_context_stats(const HalaSymContext* ctx) {
    HalaSymContextStats s;
    memset(&s, 0, sizeof(s));
    if (!ctx) return s;
    if (ctx->page_pool || ctx->expr_pool) {
        s.pool_bytes_alloc =
            (ctx->page_pool ? hala_page_pool_total_bytes(ctx->page_pool) : 0u) +
            (ctx->expr_pool ? hala_obj_pool_capacity(ctx->expr_pool) * ctx->expr_slot_size : 0u) +
            ctx->arena_oversize_bytes;
        s.pool_bytes_used =
            ctx->arena_bytes_used +
            (ctx->expr_count * ctx->expr_slot_size);
    }
    s.intern_count = ctx->interns.count;
    s.symbol_count = ctx->strings.count;
    s.expr_count   = ctx->expr_count;
    return s;
}

/* ===================================================================
 * Atom constructors
 * =================================================================== */

HALA_EXPORT HalaSymExpr* hala_sym_integer(HalaSymContext* ctx, int64_t value) {
    if (!ctx) return NULL;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_INTEGER;
    e->data.ival = value;
    e->flags = HALA_SYM_FLAG_NUMERIC;
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_rational(HalaSymContext* ctx, int64_t num, int64_t den) {
    if (!ctx || den == 0) return NULL;
    if (den < 0) { num = -num; den = -den; }
    int64_t g = gcd_i64(num, den);
    num /= g; den /= g;
    if (den == 1) return hala_sym_integer(ctx, num);
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_RATIONAL;
    e->data.rational.num = num;
    e->data.rational.den = den;
    e->flags = HALA_SYM_FLAG_NUMERIC;
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_float(HalaSymContext* ctx, double value) {
    if (!ctx) return NULL;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_FLOAT;
    e->data.fval = value;
    e->flags = HALA_SYM_FLAG_NUMERIC;
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_complex(HalaSymContext* ctx, double re, double im) {
    if (!ctx) return NULL;
    if (im == 0.0) return hala_sym_float(ctx, re);
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_COMPLEX;
    e->data.complex_value.re = re;
    e->data.complex_value.im = im;
    e->flags = HALA_SYM_FLAG_NUMERIC;
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_symbol(HalaSymContext* ctx, const char* name) {
    if (!ctx || !name) return NULL;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_SYMBOL;
    e->data.symbol = intern_string(ctx, name);
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_string(HalaSymContext* ctx, const char* str) {
    if (!ctx || !str) return NULL;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_STRING;
    e->data.symbol = intern_string(ctx, str);
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_boolean(HalaSymContext* ctx, bool value) {
    if (!ctx) return NULL;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_BOOLEAN;
    e->data.bval = value;
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_undefined(HalaSymContext* ctx) {
    if (!ctx) return NULL;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_UNDEFINED;
    return e;
}


/* ===================================================================
 * Compound expression constructors
 * =================================================================== */

HALA_EXPORT HalaSymExpr* hala_sym_make(HalaSymContext* ctx, HalaSymTag tag,
                                        HalaSymExpr** children, uint32_t child_count) {
    if (!ctx) return NULL;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = tag;
    e->child_count = child_count;
    e->child_capacity = child_count;
    if (child_count > 0) {
        e->children = alloc_children(ctx, child_count);
        if (!e->children) return NULL;
        for (uint32_t i = 0; i < child_count; i++) {
            e->children[i] = children[i];
            if (children[i]) hala_sym_retain(children[i]);
        }
    }
    /* Set commutative/associative flags for ADD and MUL */
    if (tag == HALA_SYM_ADD || tag == HALA_SYM_MUL) {
        e->flags |= HALA_SYM_FLAG_COMMUTATIVE | HALA_SYM_FLAG_ASSOCIATIVE;
    }
    return e;
}

HALA_EXPORT HalaSymExpr* hala_sym_make1(HalaSymContext* ctx, HalaSymTag tag,
                                         HalaSymExpr* child) {
    if (!ctx || !child) return NULL;
    HalaSymExpr* arr[1] = { child };
    return hala_sym_make(ctx, tag, arr, 1);
}

HALA_EXPORT HalaSymExpr* hala_sym_make2(HalaSymContext* ctx, HalaSymTag tag,
                                         HalaSymExpr* left, HalaSymExpr* right) {
    if (!ctx || !left || !right) return NULL;
    HalaSymExpr* arr[2] = { left, right };
    return hala_sym_make(ctx, tag, arr, 2);
}

HALA_EXPORT HalaSymExpr* hala_sym_make3(HalaSymContext* ctx, HalaSymTag tag,
                                         HalaSymExpr* a, HalaSymExpr* b, HalaSymExpr* c) {
    if (!ctx || !a || !b || !c) return NULL;
    HalaSymExpr* arr[3] = { a, b, c };
    return hala_sym_make(ctx, tag, arr, 3);
}

/* ===================================================================
 * Arithmetic convenience constructors
 * =================================================================== */

HALA_EXPORT HalaSymExpr* hala_sym_add(HalaSymContext* ctx, HalaSymExpr* a, HalaSymExpr* b) {
    return hala_sym_make2(ctx, HALA_SYM_ADD, a, b);
}

HALA_EXPORT HalaSymExpr* hala_sym_mul(HalaSymContext* ctx, HalaSymExpr* a, HalaSymExpr* b) {
    return hala_sym_make2(ctx, HALA_SYM_MUL, a, b);
}

HALA_EXPORT HalaSymExpr* hala_sym_pow(HalaSymContext* ctx, HalaSymExpr* base, HalaSymExpr* exp) {
    return hala_sym_make2(ctx, HALA_SYM_POW, base, exp);
}

HALA_EXPORT HalaSymExpr* hala_sym_neg(HalaSymContext* ctx, HalaSymExpr* a) {
    return hala_sym_make1(ctx, HALA_SYM_NEG, a);
}

HALA_EXPORT HalaSymExpr* hala_sym_sub(HalaSymContext* ctx, HalaSymExpr* a, HalaSymExpr* b) {
    if (!ctx || !a || !b) return NULL;
    HalaSymExpr* neg_b = hala_sym_neg(ctx, b);
    if (!neg_b) return NULL;
    return hala_sym_add(ctx, a, neg_b);
}

HALA_EXPORT HalaSymExpr* hala_sym_div(HalaSymContext* ctx, HalaSymExpr* a, HalaSymExpr* b) {
    if (!ctx || !a || !b) return NULL;
    HalaSymExpr* neg1 = hala_sym_integer(ctx, -1);
    if (!neg1) return NULL;
    HalaSymExpr* inv_b = hala_sym_pow(ctx, b, neg1);
    if (!inv_b) return NULL;
    return hala_sym_mul(ctx, a, inv_b);
}

/* ===================================================================
 * Built-in function convenience constructors
 * =================================================================== */

HALA_EXPORT HalaSymExpr* hala_sym_sin(HalaSymContext* ctx, HalaSymExpr* arg) {
    return hala_sym_make1(ctx, HALA_SYM_SIN, arg);
}

HALA_EXPORT HalaSymExpr* hala_sym_cos(HalaSymContext* ctx, HalaSymExpr* arg) {
    return hala_sym_make1(ctx, HALA_SYM_COS, arg);
}

HALA_EXPORT HalaSymExpr* hala_sym_tan(HalaSymContext* ctx, HalaSymExpr* arg) {
    return hala_sym_make1(ctx, HALA_SYM_TAN, arg);
}

HALA_EXPORT HalaSymExpr* hala_sym_exp(HalaSymContext* ctx, HalaSymExpr* arg) {
    return hala_sym_make1(ctx, HALA_SYM_EXP, arg);
}

HALA_EXPORT HalaSymExpr* hala_sym_log(HalaSymContext* ctx, HalaSymExpr* arg) {
    return hala_sym_make1(ctx, HALA_SYM_LOG, arg);
}

HALA_EXPORT HalaSymExpr* hala_sym_sqrt(HalaSymContext* ctx, HalaSymExpr* arg) {
    return hala_sym_make1(ctx, HALA_SYM_SQRT, arg);
}

HALA_EXPORT HalaSymExpr* hala_sym_abs(HalaSymContext* ctx, HalaSymExpr* arg) {
    return hala_sym_make1(ctx, HALA_SYM_ABS, arg);
}

HALA_EXPORT HalaSymExpr* hala_sym_func(HalaSymContext* ctx, const char* name,
                                        HalaSymExpr** args, uint32_t arg_count) {
    if (!ctx || !name) return NULL;
    /* FUNC_CALL: children[0] = symbol(name), children[1..] = args */
    uint32_t total = 1 + arg_count;
    HalaSymExpr* e = alloc_expr(ctx);
    if (!e) return NULL;
    e->tag = HALA_SYM_FUNC_CALL;
    e->child_count = total;
    e->child_capacity = total;
    e->children = alloc_children(ctx, total);
    if (!e->children) return NULL;

    HalaSymExpr* name_sym = hala_sym_symbol(ctx, name);
    if (!name_sym) return NULL;
    e->children[0] = name_sym;
    hala_sym_retain(name_sym);

    for (uint32_t i = 0; i < arg_count; i++) {
        e->children[1 + i] = args ? args[i] : NULL;
        if (args && args[i]) hala_sym_retain(args[i]);
    }
    return e;
}

/* ===================================================================
 * Reference counting
 * =================================================================== */

HALA_EXPORT HalaSymExpr* hala_sym_retain(HalaSymExpr* expr) {
    if (expr) expr->ref_count++;
    return expr;
}

HALA_EXPORT void hala_sym_release(HalaSymContext* ctx, HalaSymExpr* expr) {
    if (!ctx || !expr) return;
    if (expr->ref_count > 1) {
        expr->ref_count--;
        return;
    }
    for (uint32_t i = 0; i < expr->child_count; i++) {
        if (expr->children[i])
            hala_sym_release(ctx, expr->children[i]);
    }
    hala_sym_context_intern_remove(ctx, expr);
    if (ctx->expr_count > 0) ctx->expr_count--;
    hala_obj_pool_free(ctx->expr_pool, expr);
}

/* ===================================================================
 * Query / inspection
 * =================================================================== */

HALA_EXPORT HalaSymTag hala_sym_tag(const HalaSymExpr* expr) {
    return expr ? expr->tag : HALA_SYM_UNDEFINED;
}

static const char* s_tag_names[HALA_SYM_TAG_COUNT];
static char s_reserved_tag_names[HALA_SYM_TAG_COUNT][16];
static int s_tag_names_init = 0;

static void init_tag_names(void) {
    uint32_t index;
    if (s_tag_names_init) return;
    s_tag_names_init = 1;
    memset(s_tag_names, 0, sizeof(s_tag_names));
    memset(s_reserved_tag_names, 0, sizeof(s_reserved_tag_names));
    s_tag_names[HALA_SYM_INTEGER]       = "INTEGER";
    s_tag_names[HALA_SYM_RATIONAL]      = "RATIONAL";
    s_tag_names[HALA_SYM_FLOAT]         = "FLOAT";
    s_tag_names[HALA_SYM_COMPLEX]       = "COMPLEX";
    s_tag_names[HALA_SYM_SYMBOL]        = "SYMBOL";
    s_tag_names[HALA_SYM_STRING]        = "STRING";
    s_tag_names[HALA_SYM_BOOLEAN]       = "BOOLEAN";
    s_tag_names[HALA_SYM_UNDEFINED]     = "UNDEFINED";
    s_tag_names[HALA_SYM_ADD]           = "ADD";
    s_tag_names[HALA_SYM_MUL]           = "MUL";
    s_tag_names[HALA_SYM_POW]           = "POW";
    s_tag_names[HALA_SYM_NEG]           = "NEG";
    s_tag_names[HALA_SYM_EQ]            = "EQ";
    s_tag_names[HALA_SYM_NE]            = "NE";
    s_tag_names[HALA_SYM_LT]            = "LT";
    s_tag_names[HALA_SYM_LE]            = "LE";
    s_tag_names[HALA_SYM_GT]            = "GT";
    s_tag_names[HALA_SYM_GE]            = "GE";
    s_tag_names[HALA_SYM_AND]           = "AND";
    s_tag_names[HALA_SYM_OR]            = "OR";
    s_tag_names[HALA_SYM_NOT]           = "NOT";
    s_tag_names[HALA_SYM_IMPLIES]       = "IMPLIES";
    s_tag_names[HALA_SYM_FUNC_CALL]     = "FUNC_CALL";
    s_tag_names[HALA_SYM_SIN]           = "SIN";
    s_tag_names[HALA_SYM_COS]           = "COS";
    s_tag_names[HALA_SYM_TAN]           = "TAN";
    s_tag_names[HALA_SYM_ASIN]          = "ASIN";
    s_tag_names[HALA_SYM_ACOS]          = "ACOS";
    s_tag_names[HALA_SYM_ATAN]          = "ATAN";
    s_tag_names[HALA_SYM_SINH]          = "SINH";
    s_tag_names[HALA_SYM_COSH]          = "COSH";
    s_tag_names[HALA_SYM_TANH]          = "TANH";
    s_tag_names[HALA_SYM_EXP]           = "EXP";
    s_tag_names[HALA_SYM_LOG]           = "LOG";
    s_tag_names[HALA_SYM_LOG2]          = "LOG2";
    s_tag_names[HALA_SYM_LOG10]         = "LOG10";
    s_tag_names[HALA_SYM_SQRT]          = "SQRT";
    s_tag_names[HALA_SYM_CBRT]          = "CBRT";
    s_tag_names[HALA_SYM_ABS]           = "ABS";
    s_tag_names[HALA_SYM_SIGN]          = "SIGN";
    s_tag_names[HALA_SYM_FLOOR]         = "FLOOR";
    s_tag_names[HALA_SYM_CEIL]          = "CEIL";
    s_tag_names[HALA_SYM_ROUND]         = "ROUND";
    s_tag_names[HALA_SYM_DERIVATIVE]    = "DERIVATIVE";
    s_tag_names[HALA_SYM_INTEGRAL]      = "INTEGRAL";
    s_tag_names[HALA_SYM_LIMIT]         = "LIMIT";
    s_tag_names[HALA_SYM_SUM]           = "SUM";
    s_tag_names[HALA_SYM_PRODUCT]       = "PRODUCT";
    s_tag_names[HALA_SYM_LIST]          = "LIST";
    s_tag_names[HALA_SYM_SET]           = "SET";
    s_tag_names[HALA_SYM_TUPLE]         = "TUPLE";
    s_tag_names[HALA_SYM_RANGE]         = "RANGE";
    s_tag_names[HALA_SYM_MATRIX]        = "MATRIX";
    s_tag_names[HALA_SYM_VECTOR]        = "VECTOR";
    s_tag_names[HALA_SYM_EQUATION]      = "EQUATION";
    s_tag_names[HALA_SYM_INEQUALITY]    = "INEQUALITY";
    s_tag_names[HALA_SYM_ASSIGN]        = "ASSIGN";
    s_tag_names[HALA_SYM_RULE]          = "RULE";
    s_tag_names[HALA_SYM_RULE_DELAYED]  = "RULE_DELAYED";
    s_tag_names[HALA_SYM_SEQUENCE]      = "SEQUENCE";
    s_tag_names[HALA_SYM_COMPOUND]      = "COMPOUND";
    s_tag_names[HALA_SYM_PATTERN]       = "PATTERN";
    s_tag_names[HALA_SYM_PATTERN_TEST]  = "PATTERN_TEST";
    s_tag_names[HALA_SYM_BLANK]         = "BLANK";
    s_tag_names[HALA_SYM_BLANK_SEQ]     = "BLANK_SEQ";
    s_tag_names[HALA_SYM_BLANK_NULL_SEQ]= "BLANK_NULL_SEQ";
    s_tag_names[HALA_SYM_PIECEWISE]     = "PIECEWISE";
    s_tag_names[HALA_SYM_CONDITIONAL]   = "CONDITIONAL";
    s_tag_names[HALA_SYM_LAMBDA]        = "LAMBDA";
    for (index = 0u; index < HALA_SYM_TAG_COUNT; ++index) {
        if (!s_tag_names[index]) {
            snprintf(
                s_reserved_tag_names[index],
                sizeof(s_reserved_tag_names[index]),
                "RESERVED_%03u",
                index);
            s_tag_names[index] = s_reserved_tag_names[index];
        }
    }
}

HALA_EXPORT const char* hala_sym_tag_name(HalaSymTag tag) {
    init_tag_names();
    if ((int)tag >= 0 && (int)tag < HALA_SYM_TAG_COUNT && s_tag_names[tag])
        return s_tag_names[tag];
    return "RESERVED_OUT_OF_RANGE";
}

HALA_EXPORT HalaSymExpr* hala_sym_child(const HalaSymExpr* expr, uint32_t index) {
    if (!expr || index >= expr->child_count) return NULL;
    return expr->children[index];
}

HALA_EXPORT uint32_t hala_sym_child_count(const HalaSymExpr* expr) {
    return expr ? expr->child_count : 0;
}

HALA_EXPORT bool hala_sym_is_atom(const HalaSymExpr* expr) {
    if (!expr) return false;
    return (int)expr->tag <= (int)HALA_SYM_UNDEFINED;
}

HALA_EXPORT bool hala_sym_is_number(const HalaSymExpr* expr) {
    if (!expr) return false;
    return (int)expr->tag <= (int)HALA_SYM_COMPLEX;
}

HALA_EXPORT bool hala_sym_is_zero(const HalaSymExpr* expr) {
    if (!expr) return false;
    switch (expr->tag) {
        case HALA_SYM_INTEGER:  return expr->data.ival == 0;
        case HALA_SYM_FLOAT:    return expr->data.fval == 0.0;
        case HALA_SYM_RATIONAL: return expr->data.rational.num == 0;
        case HALA_SYM_COMPLEX:  return expr->data.complex_value.re == 0.0 &&
                                       expr->data.complex_value.im == 0.0;
        default: return false;
    }
}

HALA_EXPORT bool hala_sym_is_one(const HalaSymExpr* expr) {
    if (!expr) return false;
    switch (expr->tag) {
        case HALA_SYM_INTEGER:  return expr->data.ival == 1;
        case HALA_SYM_FLOAT:    return expr->data.fval == 1.0;
        case HALA_SYM_RATIONAL: return expr->data.rational.num == expr->data.rational.den;
        default: return false;
    }
}

HALA_EXPORT bool hala_sym_is_neg_one(const HalaSymExpr* expr) {
    if (!expr) return false;
    switch (expr->tag) {
        case HALA_SYM_INTEGER:  return expr->data.ival == -1;
        case HALA_SYM_FLOAT:    return expr->data.fval == -1.0;
        case HALA_SYM_RATIONAL: return expr->data.rational.num == -expr->data.rational.den;
        default: return false;
    }
}

/* ===================================================================
 * Structural equality
 * =================================================================== */

HALA_EXPORT bool hala_sym_equal(const HalaSymExpr* a, const HalaSymExpr* b) {
    if (a == b) return true;
    if (!a || !b) return false;
    if (a->tag != b->tag) return false;

    switch (a->tag) {
        case HALA_SYM_INTEGER:  return a->data.ival == b->data.ival;
        case HALA_SYM_RATIONAL: return a->data.rational.num == b->data.rational.num &&
                                       a->data.rational.den == b->data.rational.den;
        case HALA_SYM_FLOAT:    return a->data.fval == b->data.fval;
        case HALA_SYM_COMPLEX:  return a->data.complex_value.re == b->data.complex_value.re &&
                                       a->data.complex_value.im == b->data.complex_value.im;
        case HALA_SYM_SYMBOL:
        case HALA_SYM_STRING:
            if (a->data.symbol == b->data.symbol) return true;
            if (!a->data.symbol || !b->data.symbol) return false;
            return strcmp(a->data.symbol, b->data.symbol) == 0;
        case HALA_SYM_BOOLEAN:  return a->data.bval == b->data.bval;
        case HALA_SYM_UNDEFINED: return true;
        default: break;
    }
    if (a->child_count != b->child_count) return false;
    for (uint32_t i = 0; i < a->child_count; i++) {
        if (!hala_sym_equal(a->children[i], b->children[i]))
            return false;
    }
    return true;
}

/* ===================================================================
 * Canonical ordering
 * =================================================================== */

HALA_EXPORT int hala_sym_compare(const HalaSymExpr* a, const HalaSymExpr* b) {
    if (a == b) return 0;
    if (!a) return -1;
    if (!b) return 1;
    if ((int)a->tag != (int)b->tag)
        return ((int)a->tag < (int)b->tag) ? -1 : 1;

    switch (a->tag) {
        case HALA_SYM_INTEGER:
            if (a->data.ival < b->data.ival) return -1;
            if (a->data.ival > b->data.ival) return 1;
            return 0;
        case HALA_SYM_RATIONAL: {
            int64_t lhs = a->data.rational.num * b->data.rational.den;
            int64_t rhs = b->data.rational.num * a->data.rational.den;
            if (lhs < rhs) return -1;
            if (lhs > rhs) return 1;
            return 0;
        }
        case HALA_SYM_FLOAT:
            if (a->data.fval < b->data.fval) return -1;
            if (a->data.fval > b->data.fval) return 1;
            return 0;
        case HALA_SYM_COMPLEX:
            if (a->data.complex_value.re != b->data.complex_value.re)
                return a->data.complex_value.re < b->data.complex_value.re ? -1 : 1;
            if (a->data.complex_value.im != b->data.complex_value.im)
                return a->data.complex_value.im < b->data.complex_value.im ? -1 : 1;
            return 0;
        case HALA_SYM_SYMBOL:
        case HALA_SYM_STRING:
            if (a->data.symbol == b->data.symbol) return 0;
            if (!a->data.symbol) return -1;
            if (!b->data.symbol) return 1;
            return strcmp(a->data.symbol, b->data.symbol);
        case HALA_SYM_BOOLEAN:
            return (int)a->data.bval - (int)b->data.bval;
        case HALA_SYM_UNDEFINED:
            return 0;
        default: break;
    }
    if (a->child_count != b->child_count)
        return (a->child_count < b->child_count) ? -1 : 1;
    for (uint32_t i = 0; i < a->child_count; i++) {
        int c = hala_sym_compare(a->children[i], b->children[i]);
        if (c != 0) return c;
    }
    return 0;
}

/* ===================================================================
 * Hash computation
 * =================================================================== */

HALA_EXPORT uint32_t hala_sym_hash(HalaSymExpr* expr) {
    if (!expr) return 0;
    if (expr->flags & HALA_SYM_FLAG_HASHED) return expr->hash;

    uint32_t h = 2166136261u;
    h = hash_combine(h, (uint32_t)expr->tag);

    switch (expr->tag) {
        case HALA_SYM_INTEGER:
            h = hash_combine(h, (uint32_t)(expr->data.ival & 0xFFFFFFFF));
            h = hash_combine(h, (uint32_t)((uint64_t)expr->data.ival >> 32));
            break;
        case HALA_SYM_RATIONAL:
            h = hash_combine(h, (uint32_t)(expr->data.rational.num & 0xFFFFFFFF));
            h = hash_combine(h, (uint32_t)(expr->data.rational.den & 0xFFFFFFFF));
            break;
        case HALA_SYM_FLOAT: {
            uint64_t bits;
            memcpy(&bits, &expr->data.fval, sizeof(bits));
            h = hash_combine(h, (uint32_t)(bits & 0xFFFFFFFF));
            h = hash_combine(h, (uint32_t)(bits >> 32));
            break;
        }
        case HALA_SYM_COMPLEX: {
            uint64_t br, bi;
            memcpy(&br, &expr->data.complex_value.re, sizeof(br));
            memcpy(&bi, &expr->data.complex_value.im, sizeof(bi));
            h = hash_combine(h, (uint32_t)(br & 0xFFFFFFFF));
            h = hash_combine(h, (uint32_t)(br >> 32));
            h = hash_combine(h, (uint32_t)(bi & 0xFFFFFFFF));
            h = hash_combine(h, (uint32_t)(bi >> 32));
            break;
        }
        case HALA_SYM_SYMBOL:
        case HALA_SYM_STRING:
            if (expr->data.symbol) h = hash_combine(h, hash_str(expr->data.symbol));
            break;
        case HALA_SYM_BOOLEAN:
            h = hash_combine(h, expr->data.bval ? 1u : 0u);
            break;
        default:
            break;
    }

    for (uint32_t i = 0; i < expr->child_count; i++) {
        h = hash_combine(h, hala_sym_hash(expr->children[i]));
    }

    expr->hash = h;
    expr->flags |= HALA_SYM_FLAG_HASHED;
    return h;
}

/* ===================================================================
 * CSE interning
 * =================================================================== */

HALA_EXPORT HalaSymExpr* hala_sym_intern(HalaSymContext* ctx, HalaSymExpr* expr) {
    if (!ctx || !expr) return expr;

    uint32_t h = hala_sym_hash(expr);

    if (ctx->interns.count * SYM_LOAD_FACTOR_DEN >=
        ctx->interns.capacity * SYM_LOAD_FACTOR_NUM) {
        grow_intern_table(ctx);
    }

    uint32_t mask = ctx->interns.capacity - 1;
    uint32_t idx  = h & mask;

    while (ctx->interns.entries[idx]) {
        HalaSymExpr* existing = ctx->interns.entries[idx];
        if (existing->hash == h && hala_sym_equal(existing, expr)) {
            /* Found duplicate: release the new one, return existing */
            if (expr != existing) {
                hala_sym_retain(existing);
                hala_sym_release(ctx, expr);
            }
            return existing;
        }
        idx = (idx + 1) & mask;
    }

    /* Not found: insert */
    ctx->interns.entries[idx] = expr;
    ctx->interns.count++;
    return expr;
}

/* ===================================================================
 * Serialization helpers
 * =================================================================== */

typedef struct {
    char*  buf;
    int    size;
    int    pos;
} StrBuf;

static void sb_init(StrBuf* sb, char* buf, int size) {
    sb->buf  = buf;
    sb->size = size;
    sb->pos  = 0;
}

static void sb_putc(StrBuf* sb, char c) {
    if (sb->pos < sb->size - 1) sb->buf[sb->pos] = c;
    sb->pos++;
}

static void sb_puts(StrBuf* sb, const char* s) {
    while (*s) { sb_putc(sb, *s); s++; }
}

static void sb_printf(StrBuf* sb, const char* fmt, ...) {
    char tmp[128];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    for (int i = 0; i < n; i++) sb_putc(sb, tmp[i]);
}

static void sb_finish(StrBuf* sb) {
    if (sb->size > 0) {
        int end = sb->pos < sb->size - 1 ? sb->pos : sb->size - 1;
        sb->buf[end] = '\0';
    }
}

/* Forward declaration */
static void to_string_impl(StrBuf* sb, const HalaSymExpr* expr, int parent_prec);
static void to_sexp_impl(StrBuf* sb, const HalaSymExpr* expr);

/* Operator precedence for infix printing */
static int op_prec(HalaSymTag tag) {
    switch (tag) {
        case HALA_SYM_COMPOUND: return 0;
        case HALA_SYM_ASSIGN:
        case HALA_SYM_RULE:
        case HALA_SYM_RULE_DELAYED:
        case HALA_SYM_LAMBDA: return 10;
        case HALA_SYM_OR: return 20;
        case HALA_SYM_AND: return 30;
        case HALA_SYM_EQ:
        case HALA_SYM_NE:
        case HALA_SYM_LT:
        case HALA_SYM_LE:
        case HALA_SYM_GT:
        case HALA_SYM_GE: return 40;
        case HALA_SYM_RANGE: return 45;
        case HALA_SYM_ADD: return 50;
        case HALA_SYM_MUL: return 60;
        case HALA_SYM_POW: return 70;
        case HALA_SYM_NEG:
        case HALA_SYM_NOT: return 80;
        default: return 100;
    }
}

static const char* builtin_func_name(HalaSymTag tag) {
    switch (tag) {
        case HALA_SYM_SIN:  return "sin";
        case HALA_SYM_COS:  return "cos";
        case HALA_SYM_TAN:  return "tan";
        case HALA_SYM_ASIN: return "asin";
        case HALA_SYM_ACOS: return "acos";
        case HALA_SYM_ATAN: return "atan";
        case HALA_SYM_SINH: return "sinh";
        case HALA_SYM_COSH: return "cosh";
        case HALA_SYM_TANH: return "tanh";
        case HALA_SYM_EXP:  return "exp";
        case HALA_SYM_LOG:  return "log";
        case HALA_SYM_LOG2: return "log2";
        case HALA_SYM_LOG10:return "log10";
        case HALA_SYM_SQRT: return "sqrt";
        case HALA_SYM_CBRT: return "cbrt";
        case HALA_SYM_ABS:  return "abs";
        case HALA_SYM_SIGN: return "sign";
        case HALA_SYM_FLOOR:return "floor";
        case HALA_SYM_CEIL: return "ceil";
        case HALA_SYM_ROUND:return "round";
        default: return NULL;
    }
}

static void to_string_impl(StrBuf* sb, const HalaSymExpr* expr, int parent_prec) {
    if (!expr) { sb_puts(sb, "NULL"); return; }

    switch (expr->tag) {
        case HALA_SYM_INTEGER:
            sb_printf(sb, "%" PRId64, expr->data.ival);
            return;
        case HALA_SYM_RATIONAL:
            sb_printf(sb, "%" PRId64 "/%" PRId64,
                      expr->data.rational.num, expr->data.rational.den);
            return;
        case HALA_SYM_FLOAT:
            sb_printf(sb, "%.17g", expr->data.fval);
            return;
        case HALA_SYM_COMPLEX:
            sb_putc(sb, '(');
            sb_printf(sb, "%.17g", expr->data.complex_value.re);
            if (expr->data.complex_value.im >= 0) sb_puts(sb, " + ");
            else sb_puts(sb, " - ");
            sb_printf(sb, "%.17g", expr->data.complex_value.im >= 0 ?
                      expr->data.complex_value.im : -expr->data.complex_value.im);
            sb_puts(sb, "*I)");
            return;
        case HALA_SYM_SYMBOL:
            sb_puts(sb, expr->data.symbol ? expr->data.symbol : "?");
            return;
        case HALA_SYM_STRING:
            sb_putc(sb, '"');
            sb_puts(sb, expr->data.symbol ? expr->data.symbol : "");
            sb_putc(sb, '"');
            return;
        case HALA_SYM_BOOLEAN:
            sb_puts(sb, expr->data.bval ? "True" : "False");
            return;
        case HALA_SYM_UNDEFINED:
            sb_puts(sb, "Undefined");
            return;
        default:
            break;
    }

    /* Built-in unary functions */
    const char* fname = builtin_func_name(expr->tag);
    if (fname && expr->child_count == 1) {
        sb_puts(sb, fname);
        sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], 0);
        sb_putc(sb, ')');
        return;
    }

    /* Subscript encoded as FUNC_CALL("Subscript", base, index) */
    if (expr->tag == HALA_SYM_FUNC_CALL &&
        expr->child_count == 3 &&
        expr->children[0] &&
        expr->children[0]->tag == HALA_SYM_SYMBOL &&
        expr->children[0]->data.symbol &&
        strcmp(expr->children[0]->data.symbol, "Subscript") == 0) {
        to_string_impl(sb, expr->children[1], 10);
        sb_putc(sb, '[');
        to_string_impl(sb, expr->children[2], 0);
        sb_putc(sb, ']');
        return;
    }

    /* FUNC_CALL: children[0]=name, children[1..]=args */
    if (expr->tag == HALA_SYM_FUNC_CALL && expr->child_count >= 1) {
        to_string_impl(sb, expr->children[0], 0);
        sb_putc(sb, '(');
        for (uint32_t i = 1; i < expr->child_count; i++) {
            if (i > 1) sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[i], 0);
        }
        sb_putc(sb, ')');
        return;
    }

    /* NOT */
    if (expr->tag == HALA_SYM_NOT && expr->child_count == 1) {
        int prec = op_prec(HALA_SYM_NOT);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        sb_putc(sb, '!');
        to_string_impl(sb, expr->children[0], prec);
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* NEG */
    if (expr->tag == HALA_SYM_NEG && expr->child_count == 1) {
        int prec = op_prec(HALA_SYM_NEG);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        sb_putc(sb, '-');
        to_string_impl(sb, expr->children[0], prec);
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* ADD */
    if (expr->tag == HALA_SYM_ADD && expr->child_count >= 2) {
        int prec = op_prec(HALA_SYM_ADD);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec);
        for (uint32_t i = 1; i < expr->child_count; i++) {
            sb_puts(sb, " + ");
            to_string_impl(sb, expr->children[i], prec);
        }
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* MUL */
    if (expr->tag == HALA_SYM_MUL && expr->child_count >= 2) {
        int prec = op_prec(HALA_SYM_MUL);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec);
        for (uint32_t i = 1; i < expr->child_count; i++) {
            sb_puts(sb, " * ");
            to_string_impl(sb, expr->children[i], prec);
        }
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* POW */
    if (expr->tag == HALA_SYM_POW && expr->child_count == 2) {
        int prec = op_prec(HALA_SYM_POW);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec + 1);
        sb_putc(sb, '^');
        to_string_impl(sb, expr->children[1], prec);
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* Relational */
    if (expr->tag >= HALA_SYM_EQ && expr->tag <= HALA_SYM_GE && expr->child_count == 2) {
        const char* ops[] = { " == ", " != ", " < ", " <= ", " > ", " >= " };
        int idx = (int)expr->tag - (int)HALA_SYM_EQ;
        int prec = op_prec(expr->tag);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec + 1);
        sb_puts(sb, ops[idx]);
        to_string_impl(sb, expr->children[1], prec);
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* Logical infix operators */
    if ((expr->tag == HALA_SYM_AND || expr->tag == HALA_SYM_OR) && expr->child_count >= 2) {
        int prec = op_prec(expr->tag);
        int need_paren = prec < parent_prec;
        const char* op = expr->tag == HALA_SYM_AND ? " && " : " || ";
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec);
        for (uint32_t i = 1; i < expr->child_count; i++) {
            sb_puts(sb, op);
            to_string_impl(sb, expr->children[i], prec);
        }
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    if (expr->tag == HALA_SYM_RANGE && expr->child_count == 2) {
        int prec = op_prec(expr->tag);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec);
        sb_puts(sb, " .. ");
        to_string_impl(sb, expr->children[1], prec);
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* Assignment / rewrite forms */
    if ((expr->tag == HALA_SYM_ASSIGN ||
         expr->tag == HALA_SYM_RULE ||
         expr->tag == HALA_SYM_RULE_DELAYED) &&
        expr->child_count == 2) {
        int prec = op_prec(expr->tag);
        int need_paren = prec < parent_prec;
        const char* op = " = ";
        if (expr->tag == HALA_SYM_RULE) op = " -> ";
        else if (expr->tag == HALA_SYM_RULE_DELAYED) op = " := ";
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec + 1);
        sb_puts(sb, op);
        to_string_impl(sb, expr->children[1], prec);
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    if (expr->tag == HALA_SYM_COMPOUND && expr->child_count >= 1) {
        int prec = op_prec(expr->tag);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        for (uint32_t i = 0; i < expr->child_count; i++) {
            if (i > 0) sb_puts(sb, "; ");
            to_string_impl(sb, expr->children[i], prec);
        }
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* Lambda */
    if (expr->tag == HALA_SYM_LAMBDA && expr->child_count == 2) {
        int prec = op_prec(expr->tag);
        int need_paren = prec < parent_prec;
        if (need_paren) sb_putc(sb, '(');
        to_string_impl(sb, expr->children[0], prec + 1);
        sb_puts(sb, " |-> ");
        to_string_impl(sb, expr->children[1], prec);
        if (need_paren) sb_putc(sb, ')');
        return;
    }

    /* LIST / SET / TUPLE / SEQUENCE */
    if (expr->tag == HALA_SYM_LIST ||
        expr->tag == HALA_SYM_SET ||
        expr->tag == HALA_SYM_TUPLE ||
        expr->tag == HALA_SYM_SEQUENCE) {
        const char* prefix = "";
        char open = '{';
        char close = '}';
        if (expr->tag == HALA_SYM_TUPLE) {
            open = '(';
            close = ')';
        } else if (expr->tag == HALA_SYM_SEQUENCE) {
            open = '[';
            close = ']';
        } else if (expr->tag == HALA_SYM_SET) {
            prefix = "set";
            open = '(';
            close = ')';
        }
        if (*prefix) sb_puts(sb, prefix);
        sb_putc(sb, open);
        for (uint32_t i = 0; i < expr->child_count; i++) {
            if (i > 0) sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[i], 0);
        }
        sb_putc(sb, close);
        return;
    }

    if (expr->tag == HALA_SYM_PIECEWISE) {
        sb_puts(sb, "Piecewise(");
        for (uint32_t i = 0; i < expr->child_count; i++) {
            if (i > 0) sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[i], 0);
        }
        sb_putc(sb, ')');
        return;
    }

    if (expr->tag == HALA_SYM_DERIVATIVE) {
        sb_puts(sb, "Derivative(");
        for (uint32_t i = 0; i < expr->child_count; i++) {
            if (i > 0) sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[i], 0);
        }
        sb_putc(sb, ')');
        return;
    }

    if (expr->tag == HALA_SYM_INTEGRAL) {
        sb_puts(sb, "Integrate(");
        for (uint32_t i = 0; i < expr->child_count; i++) {
            if (i > 0) sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[i], 0);
        }
        sb_putc(sb, ')');
        return;
    }

    if (expr->tag == HALA_SYM_LIMIT) {
        sb_puts(sb, "Limit(");
        for (uint32_t i = 0; i < expr->child_count; i++) {
            if (i > 0) sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[i], 0);
        }
        sb_putc(sb, ')');
        return;
    }

    if ((expr->tag == HALA_SYM_SUM || expr->tag == HALA_SYM_PRODUCT) &&
        expr->child_count >= 1) {
        sb_puts(sb, expr->tag == HALA_SYM_SUM ? "Sum(" : "Product(");
        to_string_impl(sb, expr->children[0], 0);
        if (expr->child_count == 4) {
            sb_puts(sb, ", {");
            to_string_impl(sb, expr->children[1], 0);
            sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[2], 0);
            sb_puts(sb, ", ");
            to_string_impl(sb, expr->children[3], 0);
            sb_putc(sb, '}');
        } else {
            for (uint32_t i = 1; i < expr->child_count; i++) {
                sb_puts(sb, ", ");
                to_string_impl(sb, expr->children[i], 0);
            }
        }
        sb_putc(sb, ')');
        return;
    }

    if (expr->tag == HALA_SYM_IMPLIES && expr->child_count == 2) {
        sb_puts(sb, "Implies(");
        to_string_impl(sb, expr->children[0], 0);
        sb_puts(sb, ", ");
        to_string_impl(sb, expr->children[1], 0);
        sb_putc(sb, ')');
        return;
    }

    if (expr->tag == HALA_SYM_CONDITIONAL && expr->child_count == 2) {
        sb_puts(sb, "Conditional(");
        to_string_impl(sb, expr->children[0], 0);
        sb_puts(sb, ", ");
        to_string_impl(sb, expr->children[1], 0);
        sb_putc(sb, ')');
        return;
    }

    if ((expr->tag == HALA_SYM_PATTERN || expr->tag == HALA_SYM_PATTERN_TEST) &&
        expr->child_count == 2) {
        sb_puts(sb, expr->tag == HALA_SYM_PATTERN ? "Pattern(" : "PatternTest(");
        to_string_impl(sb, expr->children[0], 0);
        sb_puts(sb, ", ");
        to_string_impl(sb, expr->children[1], 0);
        sb_putc(sb, ')');
        return;
    }

    if ((expr->tag == HALA_SYM_BLANK ||
         expr->tag == HALA_SYM_BLANK_SEQ ||
         expr->tag == HALA_SYM_BLANK_NULL_SEQ) &&
        expr->child_count == 1) {
        const char* name = "Blank";
        if (expr->tag == HALA_SYM_BLANK_SEQ) {
            name = "BlankSequence";
        } else if (expr->tag == HALA_SYM_BLANK_NULL_SEQ) {
            name = "BlankNullSequence";
        }
        sb_puts(sb, name);
        sb_putc(sb, '(');
        if (expr->children[0] && expr->children[0]->tag != HALA_SYM_UNDEFINED) {
            to_string_impl(sb, expr->children[0], 0);
        }
        sb_putc(sb, ')');
        return;
    }

    /* Fallback: S-expression style */
    init_tag_names();
    sb_putc(sb, '(');
    sb_puts(sb, hala_sym_tag_name(expr->tag));
    for (uint32_t i = 0; i < expr->child_count; i++) {
        sb_putc(sb, ' ');
        to_string_impl(sb, expr->children[i], 0);
    }
    sb_putc(sb, ')');
}

static void to_sexp_impl(StrBuf* sb, const HalaSymExpr* expr) {
    if (!expr) { sb_puts(sb, "NULL"); return; }

    if (hala_sym_is_atom(expr)) {
        to_string_impl(sb, expr, 0);
        return;
    }

    sb_putc(sb, '(');
    init_tag_names();
    sb_puts(sb, hala_sym_tag_name(expr->tag));
    for (uint32_t i = 0; i < expr->child_count; i++) {
        sb_putc(sb, ' ');
        to_sexp_impl(sb, expr->children[i]);
    }
    sb_putc(sb, ')');
}

/* ===================================================================
 * Public serialization API
 * =================================================================== */

HALA_EXPORT int hala_sym_to_string(HalaSymContext* ctx, const HalaSymExpr* expr,
                                    char* buf, int buf_size) {
    (void)ctx;
    if (!expr) return -1;
    StrBuf sb;
    sb_init(&sb, buf, buf_size);
    to_string_impl(&sb, expr, 0);
    sb_finish(&sb);
    if (sb.pos >= buf_size && buf_size > 0) return -1;
    return sb.pos;
}

HALA_EXPORT int hala_sym_to_sexp(HalaSymContext* ctx, const HalaSymExpr* expr,
                                  char* buf, int buf_size) {
    (void)ctx;
    if (!expr) return -1;
    StrBuf sb;
    sb_init(&sb, buf, buf_size);
    to_sexp_impl(&sb, expr);
    sb_finish(&sb);
    if (sb.pos >= buf_size && buf_size > 0) return -1;
    return sb.pos;
}

HALA_EXPORT void hala_sym_print(HalaSymContext* ctx, const HalaSymExpr* expr, FILE* out) {
    if (!ctx || !expr) return;
    if (!out) out = stdout;
    char buf[4096];
    int n = hala_sym_to_string(ctx, expr, buf, sizeof(buf));
    if (n > 0) fprintf(out, "%s", buf);
    else fprintf(out, "<expr>");
}

/* ===================================================================
 * Tree traversal
 * =================================================================== */

HALA_EXPORT int hala_sym_walk_pre(HalaSymExpr* expr, HalaSymVisitor visitor, void* ud) {
    if (!expr || !visitor) return 0;
    int rc = visitor(expr, ud);
    if (rc != 0) return rc;
    for (uint32_t i = 0; i < expr->child_count; i++) {
        rc = hala_sym_walk_pre(expr->children[i], visitor, ud);
        if (rc != 0) return rc;
    }
    return 0;
}

HALA_EXPORT int hala_sym_walk_post(HalaSymExpr* expr, HalaSymVisitor visitor, void* ud) {
    if (!expr || !visitor) return 0;
    for (uint32_t i = 0; i < expr->child_count; i++) {
        int rc = hala_sym_walk_post(expr->children[i], visitor, ud);
        if (rc != 0) return rc;
    }
    return visitor(expr, ud);
}

HALA_EXPORT HalaSymExpr* hala_sym_map(HalaSymContext* ctx, HalaSymExpr* expr,
                                       HalaSymVisitor visitor, void* ud) {
    if (!ctx || !expr || !visitor) return expr;

    /* First, recursively map children */
    int changed = 0;
    HalaSymExpr** new_children = NULL;
    if (expr->child_count > 0) {
        new_children = alloc_children(ctx, expr->child_count);
        if (!new_children) return expr;
        for (uint32_t i = 0; i < expr->child_count; i++) {
            new_children[i] = hala_sym_map(ctx, expr->children[i], visitor, ud);
            if (new_children[i] != expr->children[i]) changed = 1;
        }
    }

    HalaSymExpr* target = expr;
    if (changed) {
        target = hala_sym_make(ctx, expr->tag, new_children, expr->child_count);
        if (!target) return expr;
    }

    /* Apply visitor to the (possibly rebuilt) node.
       Visitor returns 0 to keep, non-zero is treated as "replaced" signal.
       For map, we abuse the visitor: it should store the replacement in ud. */
    /* Simple approach: visitor returns 0 = no change, we return target as-is */
    (void)visitor(target, ud);
    return target;
}

/* ===================================================================
 * Substitution
 * =================================================================== */

HALA_EXPORT HalaSymExpr* hala_sym_substitute(HalaSymContext* ctx, HalaSymExpr* expr,
                                              const char* symbol, HalaSymExpr* replacement) {
    if (!ctx || !expr || !symbol || !replacement) return expr;

    /* If this is the target symbol, return replacement */
    if (expr->tag == HALA_SYM_SYMBOL && expr->data.symbol &&
        strcmp(expr->data.symbol, symbol) == 0) {
        return hala_sym_retain(replacement);
    }

    /* Atom with no match: return as-is */
    if (hala_sym_is_atom(expr)) return hala_sym_retain(expr);

    /* Recurse into children */
    int changed = 0;
    HalaSymExpr** new_children = alloc_children(ctx, expr->child_count);
    if (!new_children) return hala_sym_retain(expr);

    for (uint32_t i = 0; i < expr->child_count; i++) {
        new_children[i] = hala_sym_substitute(ctx, expr->children[i], symbol, replacement);
        if (new_children[i] != expr->children[i]) changed = 1;
    }

    if (!changed) {
        /* Release the retained copies */
        for (uint32_t i = 0; i < expr->child_count; i++)
            hala_sym_release(ctx, new_children[i]);
        return hala_sym_retain(expr);
    }

    return hala_sym_make(ctx, expr->tag, new_children, expr->child_count);
}

HALA_EXPORT HalaSymExpr* hala_sym_substitute_many(HalaSymContext* ctx, HalaSymExpr* expr,
                                                   const char** symbols,
                                                   HalaSymExpr** replacements,
                                                   uint32_t count) {
    if (!ctx || !expr || !symbols || !replacements || count == 0) return expr;

    /* Check if this is a matching symbol */
    if (expr->tag == HALA_SYM_SYMBOL && expr->data.symbol) {
        for (uint32_t k = 0; k < count; k++) {
            if (symbols[k] && strcmp(expr->data.symbol, symbols[k]) == 0)
                return hala_sym_retain(replacements[k]);
        }
    }

    if (hala_sym_is_atom(expr)) return hala_sym_retain(expr);

    int changed = 0;
    HalaSymExpr** new_children = alloc_children(ctx, expr->child_count);
    if (!new_children) return hala_sym_retain(expr);

    for (uint32_t i = 0; i < expr->child_count; i++) {
        new_children[i] = hala_sym_substitute_many(ctx, expr->children[i],
                                                    symbols, replacements, count);
        if (new_children[i] != expr->children[i]) changed = 1;
    }

    if (!changed) {
        for (uint32_t i = 0; i < expr->child_count; i++)
            hala_sym_release(ctx, new_children[i]);
        return hala_sym_retain(expr);
    }

    return hala_sym_make(ctx, expr->tag, new_children, expr->child_count);
}

/* ===================================================================
 * Variable / symbol collection
 * =================================================================== */

typedef struct {
    HalaSymExpr** out;
    int           max;
    int           count;
} FreeSymCtx;

static int collect_free_sym(HalaSymExpr* expr, void* ud) {
    FreeSymCtx* fs = (FreeSymCtx*)ud;
    if (!expr || expr->tag != HALA_SYM_SYMBOL) return 0;

    /* Check for duplicates */
    for (int i = 0; i < fs->count; i++) {
        if (fs->out && fs->out[i] && fs->out[i]->data.symbol == expr->data.symbol)
            return 0;
    }

    if (fs->out && fs->count < fs->max) {
        fs->out[fs->count] = expr;
    }
    fs->count++;
    return 0;
}

HALA_EXPORT int hala_sym_free_symbols(HalaSymContext* ctx, const HalaSymExpr* expr,
                                       HalaSymExpr** out_symbols, int max_count) {
    (void)ctx;
    if (!expr) return 0;
    FreeSymCtx fs;
    fs.out   = out_symbols;
    fs.max   = max_count;
    fs.count = 0;
    hala_sym_walk_pre((HalaSymExpr*)expr, collect_free_sym, &fs);
    return fs.count;
}

HALA_EXPORT bool hala_sym_contains_symbol(const HalaSymExpr* expr, const char* name) {
    if (!expr || !name) return false;
    if (expr->tag == HALA_SYM_SYMBOL && expr->data.symbol &&
        strcmp(expr->data.symbol, name) == 0)
        return true;
    for (uint32_t i = 0; i < expr->child_count; i++) {
        if (hala_sym_contains_symbol(expr->children[i], name))
            return true;
    }
    return false;
}

/* ===================================================================
 * IR versioning
 * =================================================================== */

HALA_EXPORT uint32_t hala_sym_ir_version(void) {
    return HALA_SYM_IR_VERSION;
}

HALA_EXPORT const char* hala_sym_ir_version_string(void) {
    return HALA_SYM_IR_VERSION_STR;
}

/* ===================================================================
 * Lexer and parser implementation
 * =================================================================== */

typedef struct {
    uint32_t index;
    uint32_t line;
    uint32_t col;
} HalaSymLexerCursor;

struct HalaSymLexer {
    HalaSymContext*    ctx;
    const char*        input;
    uint32_t           input_len;
    HalaSymLexerCursor cursor;
    int                has_peek;
    HalaSymToken       peek_token;
    HalaSymLexerCursor peek_cursor;
    char               last_error_message[128];
    char               peek_error_message[128];
};

typedef struct {
    HalaSymExpr** data;
    uint32_t      count;
    uint32_t      capacity;
} HalaSymExprVec;

typedef struct {
    char*    data;
    uint32_t length;
    uint32_t capacity;
} HalaSymCharVec;

typedef struct {
    HalaSymContext*    ctx;
    HalaSymLexer*      lexer;
    HalaSymParseResult result;
} HalaSymParser;

static const char* parser_token_name(HalaSymTokenKind kind) {
    switch (kind) {
        case TOK_EOF: return "end of input";
        case TOK_INTEGER: return "integer";
        case TOK_FLOAT: return "float";
        case TOK_IDENT: return "identifier";
        case TOK_STRING: return "string";
        case TOK_PLUS: return "'+'";
        case TOK_MINUS: return "'-'";
        case TOK_STAR: return "'*'";
        case TOK_SLASH: return "'/'";
        case TOK_CARET: return "'^'";
        case TOK_BANG: return "'!'";
        case TOK_EQ: return "'=='";
        case TOK_NE: return "'!='";
        case TOK_LT: return "'<'";
        case TOK_LE: return "'<='";
        case TOK_GT: return "'>'";
        case TOK_GE: return "'>='";
        case TOK_AND: return "'&&'";
        case TOK_OR: return "'||'";
        case TOK_ASSIGN: return "'='";
        case TOK_ARROW: return "'->'";
        case TOK_COLON_EQ: return "':='";
        case TOK_LPAREN: return "'('";
        case TOK_RPAREN: return "')'";
        case TOK_LBRACKET: return "'['";
        case TOK_RBRACKET: return "']'";
        case TOK_LBRACE: return "'{'";
        case TOK_RBRACE: return "'}'";
        case TOK_COMMA: return "','";
        case TOK_SEMICOLON: return "';'";
        case TOK_COLON: return "':'";
        case TOK_DOT: return "'.'";
        case TOK_DOTDOT: return "'..'";
        case TOK_UNDERSCORE: return "'_'";
        case TOK_HASH: return "'#'";
        case TOK_AT: return "'@'";
        case TOK_PIPE: return "'|'";
        case TOK_QUESTION: return "'?'";
        case TOK_ERROR: return "invalid token";
        default: return "token";
    }
}

static bool sym_ascii_ieq(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        unsigned char ca = (unsigned char)*a;
        unsigned char cb = (unsigned char)*b;
        if ((unsigned char)tolower(ca) != (unsigned char)tolower(cb)) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static HalaSymSourceLoc lexer_loc_from_cursor(HalaSymLexerCursor cursor) {
    HalaSymSourceLoc loc;
    loc.line = cursor.line;
    loc.col = cursor.col;
    loc.offset = cursor.index;
    return loc;
}

static char lexer_char_at_cursor(const HalaSymLexer* lexer,
                                 HalaSymLexerCursor cursor,
                                 uint32_t lookahead) {
    uint32_t pos = cursor.index + lookahead;
    if (!lexer || pos >= lexer->input_len) return '\0';
    return lexer->input[pos];
}

static void lexer_advance_cursor(HalaSymLexer* lexer, HalaSymLexerCursor* cursor) {
    char ch;
    if (!lexer || !cursor) return;
    ch = lexer_char_at_cursor(lexer, *cursor, 0);
    if (ch == '\0') return;
    if (ch == '\r') {
        cursor->index++;
        if (lexer_char_at_cursor(lexer, *cursor, 0) == '\n') {
            cursor->index++;
        }
        cursor->line++;
        cursor->col = 1;
        return;
    }
    if (ch == '\n') {
        cursor->index++;
        cursor->line++;
        cursor->col = 1;
        return;
    }
    cursor->index++;
    cursor->col++;
}

static void lexer_skip_whitespace(HalaSymLexer* lexer, HalaSymLexerCursor* cursor) {
    for (;;) {
        unsigned char ch = (unsigned char)lexer_char_at_cursor(lexer, *cursor, 0);
        if (ch == '\0' || !isspace(ch)) return;
        lexer_advance_cursor(lexer, cursor);
    }
}

static void lexer_set_error_message(char* buffer, size_t buffer_size,
                                    const char* fmt, ...) {
    va_list args;
    if (!buffer || buffer_size == 0 || !fmt) return;
    va_start(args, fmt);
    vsnprintf(buffer, buffer_size, fmt, args);
    va_end(args);
    buffer[buffer_size - 1] = '\0';
}

static HalaSymToken lexer_make_simple_token(HalaSymTokenKind kind,
                                            HalaSymSourceLoc loc,
                                            uint32_t length) {
    HalaSymToken token;
    memset(&token, 0, sizeof(token));
    token.kind = kind;
    token.loc = loc;
    token.length = length;
    return token;
}

static HalaSymToken lexer_make_error_token(HalaSymSourceLoc loc,
                                           uint32_t length,
                                           char* error_buffer,
                                           size_t error_buffer_size,
                                           const char* fmt, ...) {
    HalaSymToken token;
    va_list args;
    memset(&token, 0, sizeof(token));
    token.kind = TOK_ERROR;
    token.loc = loc;
    token.length = length == 0 ? 1u : length;
    if (error_buffer && error_buffer_size > 0 && fmt) {
        va_start(args, fmt);
        vsnprintf(error_buffer, error_buffer_size, fmt, args);
        va_end(args);
        error_buffer[error_buffer_size - 1] = '\0';
    }
    return token;
}

static bool expr_vec_reserve(HalaSymExprVec* vec, uint32_t min_capacity) {
    HalaSymExpr** new_data;
    uint32_t new_capacity;
    if (!vec) return false;
    if (vec->capacity >= min_capacity) return true;
    new_capacity = vec->capacity == 0 ? 4u : vec->capacity;
    while (new_capacity < min_capacity) {
        uint32_t grown = new_capacity * 2u;
        if (grown < new_capacity) {
            new_capacity = min_capacity;
            break;
        }
        new_capacity = grown;
    }
    new_data = (HalaSymExpr**)hala_calloc(new_capacity, sizeof(HalaSymExpr*));
    if (!new_data) return false;
    if (vec->data && vec->count > 0) {
        memcpy(new_data, vec->data, vec->count * sizeof(HalaSymExpr*));
    }
    hala_free(vec->data);
    vec->data = new_data;
    vec->capacity = new_capacity;
    return true;
}

static bool expr_vec_push(HalaSymExprVec* vec, HalaSymExpr* expr) {
    if (!vec) return false;
    if (!expr_vec_reserve(vec, vec->count + 1u)) return false;
    vec->data[vec->count++] = expr;
    return true;
}

static void expr_vec_free(HalaSymExprVec* vec) {
    if (!vec) return;
    hala_free(vec->data);
    vec->data = NULL;
    vec->count = 0;
    vec->capacity = 0;
}

static bool char_vec_reserve(HalaSymCharVec* vec, uint32_t min_capacity) {
    char* new_data;
    uint32_t new_capacity;
    if (!vec) return false;
    if (vec->capacity >= min_capacity) return true;
    new_capacity = vec->capacity == 0 ? 16u : vec->capacity;
    while (new_capacity < min_capacity) {
        uint32_t grown = new_capacity * 2u;
        if (grown < new_capacity) {
            new_capacity = min_capacity;
            break;
        }
        new_capacity = grown;
    }
    new_data = (char*)hala_calloc(new_capacity, sizeof(char));
    if (!new_data) return false;
    if (vec->data && vec->length > 0) {
        memcpy(new_data, vec->data, vec->length);
    }
    hala_free(vec->data);
    vec->data = new_data;
    vec->capacity = new_capacity;
    return true;
}

static bool char_vec_push(HalaSymCharVec* vec, char ch) {
    if (!vec) return false;
    if (!char_vec_reserve(vec, vec->length + 2u)) return false;
    vec->data[vec->length++] = ch;
    vec->data[vec->length] = '\0';
    return true;
}

static void char_vec_free(HalaSymCharVec* vec) {
    if (!vec) return;
    hala_free(vec->data);
    vec->data = NULL;
    vec->length = 0;
    vec->capacity = 0;
}

static bool parse_slice_i64(const char* start, uint32_t len,
                            int base, int64_t* out_value) {
    char stack_buf[128];
    char* buffer = stack_buf;
    char* end_ptr = NULL;
    long long value;
    bool ok = false;
    if (!start || !out_value) return false;
    if (len + 1u > (uint32_t)sizeof(stack_buf)) {
        buffer = (char*)hala_alloc(len + 1u);
        if (!buffer) return false;
    }
    memcpy(buffer, start, len);
    buffer[len] = '\0';
    errno = 0;
    value = strtoll(buffer, &end_ptr, base);
    if (errno == 0 && end_ptr == buffer + len) {
        *out_value = (int64_t)value;
        ok = true;
    }
    if (buffer != stack_buf) hala_free(buffer);
    return ok;
}

static bool parse_slice_double(const char* start, uint32_t len, double* out_value) {
    char stack_buf[128];
    char* buffer = stack_buf;
    char* end_ptr = NULL;
    bool ok = false;
    if (!start || !out_value) return false;
    if (len + 1u > (uint32_t)sizeof(stack_buf)) {
        buffer = (char*)hala_alloc(len + 1u);
        if (!buffer) return false;
    }
    memcpy(buffer, start, len);
    buffer[len] = '\0';
    errno = 0;
    *out_value = strtod(buffer, &end_ptr);
    if (errno == 0 && end_ptr == buffer + len) {
        ok = true;
    }
    if (buffer != stack_buf) hala_free(buffer);
    return ok;
}

static bool parse_binary_slice_i64(const char* start, uint32_t len, int64_t* out_value) {
    uint64_t value = 0u;
    uint64_t limit = (uint64_t)INT64_MAX;
    if (!start || !out_value || len < 3u || start[0] != '0' ||
        (start[1] != 'b' && start[1] != 'B')) {
        return false;
    }
    for (uint32_t i = 2u; i < len; ++i) {
        char ch = start[i];
        if (ch != '0' && ch != '1') return false;
        if (value > (limit >> 1u)) return false;
        value = (value << 1u) | (uint64_t)(ch - '0');
    }
    *out_value = (int64_t)value;
    return true;
}

static HalaSymToken lexer_scan_identifier(HalaSymLexer* lexer,
                                          HalaSymLexerCursor* cursor,
                                          HalaSymSourceLoc start_loc,
                                          char* error_buffer,
                                          size_t error_buffer_size) {
    uint32_t start_index = cursor->index;
    uint32_t len;
    HalaSymToken token;
    lexer_advance_cursor(lexer, cursor);
    while (1) {
        unsigned char ch = (unsigned char)lexer_char_at_cursor(lexer, *cursor, 0);
        if (!(isalnum(ch) || ch == '_')) break;
        lexer_advance_cursor(lexer, cursor);
    }
    len = cursor->index - start_index;
    token = lexer_make_simple_token(TOK_IDENT, start_loc, len);
    if (len == 1u && lexer->input[start_index] == '_') {
        token.kind = TOK_UNDERSCORE;
        return token;
    }
    token.data.sval = intern_string_len(lexer->ctx, lexer->input + start_index, len);
    if (!token.data.sval) {
        return lexer_make_error_token(start_loc, len, error_buffer, error_buffer_size,
                                      "out of memory interning identifier");
    }
    return token;
}

static HalaSymToken lexer_scan_string(HalaSymLexer* lexer,
                                      HalaSymLexerCursor* cursor,
                                      HalaSymSourceLoc start_loc,
                                      char* error_buffer,
                                      size_t error_buffer_size) {
    HalaSymCharVec buffer;
    char quote = lexer_char_at_cursor(lexer, *cursor, 0);
    uint32_t start_index = cursor->index;
    memset(&buffer, 0, sizeof(buffer));
    lexer_advance_cursor(lexer, cursor);
    while (cursor->index < lexer->input_len) {
        char ch = lexer_char_at_cursor(lexer, *cursor, 0);
        if (ch == quote) {
            HalaSymToken token;
            const char* interned;
            lexer_advance_cursor(lexer, cursor);
            token = lexer_make_simple_token(TOK_STRING, start_loc, cursor->index - start_index);
            interned = intern_string_len(lexer->ctx, buffer.data ? buffer.data : "", buffer.length);
            char_vec_free(&buffer);
            if (!interned) {
                return lexer_make_error_token(start_loc, cursor->index - start_index,
                                              error_buffer, error_buffer_size,
                                              "out of memory interning string literal");
            }
            token.data.sval = interned;
            return token;
        }
        if (ch == '\r' || ch == '\n' || ch == '\0') {
            char_vec_free(&buffer);
            return lexer_make_error_token(start_loc, cursor->index - start_index,
                                          error_buffer, error_buffer_size,
                                          "unterminated string literal");
        }
        lexer_advance_cursor(lexer, cursor);
        if (ch == '\\') {
            char esc = lexer_char_at_cursor(lexer, *cursor, 0);
            char value = esc;
            if (esc == '\0') {
                char_vec_free(&buffer);
                return lexer_make_error_token(start_loc, cursor->index - start_index,
                                              error_buffer, error_buffer_size,
                                              "unterminated escape sequence");
            }
            lexer_advance_cursor(lexer, cursor);
            switch (esc) {
                case 'n': value = '\n'; break;
                case 'r': value = '\r'; break;
                case 't': value = '\t'; break;
                case '\\': value = '\\'; break;
                case '"': value = '"'; break;
                case '\'': value = '\''; break;
                case '0': value = '\0'; break;
                default: value = esc; break;
            }
            if (!char_vec_push(&buffer, value)) {
                char_vec_free(&buffer);
                return lexer_make_error_token(start_loc, cursor->index - start_index,
                                              error_buffer, error_buffer_size,
                                              "out of memory decoding string literal");
            }
            continue;
        }
        if (!char_vec_push(&buffer, ch)) {
            char_vec_free(&buffer);
            return lexer_make_error_token(start_loc, cursor->index - start_index,
                                          error_buffer, error_buffer_size,
                                          "out of memory decoding string literal");
        }
    }
    char_vec_free(&buffer);
    return lexer_make_error_token(start_loc, cursor->index - start_index,
                                  error_buffer, error_buffer_size,
                                  "unterminated string literal");
}

static HalaSymToken lexer_scan_number(HalaSymLexer* lexer,
                                      HalaSymLexerCursor* cursor,
                                      HalaSymSourceLoc start_loc,
                                      char* error_buffer,
                                      size_t error_buffer_size) {
    uint32_t start_index = cursor->index;
    char first = lexer_char_at_cursor(lexer, *cursor, 0);
    char second = lexer_char_at_cursor(lexer, *cursor, 1);
    HalaSymToken token;
    int64_t int_value;
    double float_value;
    bool has_decimal = false;
    bool has_exponent = false;

    if (first == '0' && (second == 'x' || second == 'X')) {
        lexer_advance_cursor(lexer, cursor);
        lexer_advance_cursor(lexer, cursor);
        if (!isxdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 0))) {
            return lexer_make_error_token(start_loc, cursor->index - start_index,
                                          error_buffer, error_buffer_size,
                                          "invalid hexadecimal literal");
        }
        while (isxdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 0))) {
            lexer_advance_cursor(lexer, cursor);
        }
        token = lexer_make_simple_token(TOK_INTEGER, start_loc, cursor->index - start_index);
        if (!parse_slice_i64(lexer->input + start_index, token.length, 0, &int_value)) {
            return lexer_make_error_token(start_loc, token.length,
                                          error_buffer, error_buffer_size,
                                          "invalid hexadecimal literal");
        }
        token.data.ival = int_value;
        return token;
    }

    if (first == '0' && (second == 'b' || second == 'B')) {
        lexer_advance_cursor(lexer, cursor);
        lexer_advance_cursor(lexer, cursor);
        if (lexer_char_at_cursor(lexer, *cursor, 0) != '0' &&
            lexer_char_at_cursor(lexer, *cursor, 0) != '1') {
            return lexer_make_error_token(start_loc, cursor->index - start_index,
                                          error_buffer, error_buffer_size,
                                          "invalid binary literal");
        }
        while (lexer_char_at_cursor(lexer, *cursor, 0) == '0' ||
               lexer_char_at_cursor(lexer, *cursor, 0) == '1') {
            lexer_advance_cursor(lexer, cursor);
        }
        token = lexer_make_simple_token(TOK_INTEGER, start_loc, cursor->index - start_index);
        if (!parse_binary_slice_i64(lexer->input + start_index, token.length, &int_value)) {
            return lexer_make_error_token(start_loc, token.length,
                                          error_buffer, error_buffer_size,
                                          "invalid binary literal");
        }
        token.data.ival = int_value;
        return token;
    }

    if (first == '.') {
        has_decimal = true;
        lexer_advance_cursor(lexer, cursor);
        while (isdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 0))) {
            lexer_advance_cursor(lexer, cursor);
        }
    } else {
        while (isdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 0))) {
            lexer_advance_cursor(lexer, cursor);
        }
        if (lexer_char_at_cursor(lexer, *cursor, 0) == '.' &&
            lexer_char_at_cursor(lexer, *cursor, 1) != '.') {
            has_decimal = true;
            lexer_advance_cursor(lexer, cursor);
            while (isdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 0))) {
                lexer_advance_cursor(lexer, cursor);
            }
        }
    }

    if (lexer_char_at_cursor(lexer, *cursor, 0) == 'e' ||
        lexer_char_at_cursor(lexer, *cursor, 0) == 'E') {
        has_exponent = true;
        lexer_advance_cursor(lexer, cursor);
        if (lexer_char_at_cursor(lexer, *cursor, 0) == '+' ||
            lexer_char_at_cursor(lexer, *cursor, 0) == '-') {
            lexer_advance_cursor(lexer, cursor);
        }
        if (!isdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 0))) {
            return lexer_make_error_token(start_loc, cursor->index - start_index,
                                          error_buffer, error_buffer_size,
                                          "invalid exponent in floating-point literal");
        }
        while (isdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 0))) {
            lexer_advance_cursor(lexer, cursor);
        }
    }

    token = lexer_make_simple_token(has_decimal || has_exponent ? TOK_FLOAT : TOK_INTEGER,
                                    start_loc, cursor->index - start_index);
    if (token.kind == TOK_FLOAT) {
        if (!parse_slice_double(lexer->input + start_index, token.length, &float_value)) {
            return lexer_make_error_token(start_loc, token.length,
                                          error_buffer, error_buffer_size,
                                          "invalid floating-point literal");
        }
        token.data.fval = float_value;
        return token;
    }

    if (!parse_slice_i64(lexer->input + start_index, token.length, 10, &int_value)) {
        return lexer_make_error_token(start_loc, token.length,
                                      error_buffer, error_buffer_size,
                                      "invalid integer literal");
    }
    token.data.ival = int_value;
    return token;
}

static HalaSymToken lexer_scan_token_at(HalaSymLexer* lexer,
                                        HalaSymLexerCursor* cursor,
                                        char* error_buffer,
                                        size_t error_buffer_size) {
    HalaSymSourceLoc start_loc;
    char ch;
    if (!lexer || !cursor) return lexer_make_simple_token(TOK_EOF, (HalaSymSourceLoc){1u, 1u, 0u}, 0u);
    if (error_buffer && error_buffer_size > 0) error_buffer[0] = '\0';
    lexer_skip_whitespace(lexer, cursor);
    start_loc = lexer_loc_from_cursor(*cursor);
    ch = lexer_char_at_cursor(lexer, *cursor, 0);

    if (ch == '\0') {
        return lexer_make_simple_token(TOK_EOF, start_loc, 0u);
    }

    if (isalpha((unsigned char)ch) || ch == '_') {
        return lexer_scan_identifier(lexer, cursor, start_loc, error_buffer, error_buffer_size);
    }

    if (isdigit((unsigned char)ch) ||
        (ch == '.' && isdigit((unsigned char)lexer_char_at_cursor(lexer, *cursor, 1)))) {
        return lexer_scan_number(lexer, cursor, start_loc, error_buffer, error_buffer_size);
    }

    if (ch == '"' || ch == '\'') {
        return lexer_scan_string(lexer, cursor, start_loc, error_buffer, error_buffer_size);
    }

    switch (ch) {
        case '+':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_PLUS, start_loc, 1u);
        case '-':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '>') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_ARROW, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_MINUS, start_loc, 1u);
        case '*':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_STAR, start_loc, 1u);
        case '/':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_SLASH, start_loc, 1u);
        case '^':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_CARET, start_loc, 1u);
        case '!':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '=') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_NE, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_BANG, start_loc, 1u);
        case '=':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '=') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_EQ, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_ASSIGN, start_loc, 1u);
        case '<':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '=') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_LE, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_LT, start_loc, 1u);
        case '>':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '=') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_GE, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_GT, start_loc, 1u);
        case '&':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '&') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_AND, start_loc, 2u);
            }
            return lexer_make_error_token(start_loc, 1u, error_buffer, error_buffer_size,
                                          "unexpected character '&'");
        case '|':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '|') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_OR, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_PIPE, start_loc, 1u);
        case ':':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '=') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_COLON_EQ, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_COLON, start_loc, 1u);
        case '(':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_LPAREN, start_loc, 1u);
        case ')':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_RPAREN, start_loc, 1u);
        case '[':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_LBRACKET, start_loc, 1u);
        case ']':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_RBRACKET, start_loc, 1u);
        case '{':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_LBRACE, start_loc, 1u);
        case '}':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_RBRACE, start_loc, 1u);
        case ',':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_COMMA, start_loc, 1u);
        case ';':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_SEMICOLON, start_loc, 1u);
        case '.':
            lexer_advance_cursor(lexer, cursor);
            if (lexer_char_at_cursor(lexer, *cursor, 0) == '.') {
                lexer_advance_cursor(lexer, cursor);
                return lexer_make_simple_token(TOK_DOTDOT, start_loc, 2u);
            }
            return lexer_make_simple_token(TOK_DOT, start_loc, 1u);
        case '#':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_HASH, start_loc, 1u);
        case '@':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_AT, start_loc, 1u);
        case '?':
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_simple_token(TOK_QUESTION, start_loc, 1u);
        default:
            lexer_advance_cursor(lexer, cursor);
            return lexer_make_error_token(start_loc, 1u, error_buffer, error_buffer_size,
                                          "unsupported character '%c'", ch);
    }
}

static const char* lexer_current_error_message(const HalaSymLexer* lexer) {
    if (!lexer) return "";
    return lexer->has_peek ? lexer->peek_error_message : lexer->last_error_message;
}

HALA_EXPORT HalaSymLexer* hala_sym_lexer_create(HalaSymContext* ctx,
                                                  const char*     input,
                                                  uint32_t        input_len) {
    HalaSymLexer* lexer;
    if (!ctx || !input) return NULL;
    lexer = (HalaSymLexer*)hala_calloc(1u, sizeof(HalaSymLexer));
    if (!lexer) return NULL;
    lexer->ctx = ctx;
    lexer->input = input;
    lexer->input_len = (input_len == (uint32_t)-1) ? (uint32_t)strlen(input) : input_len;
    lexer->cursor.index = 0u;
    lexer->cursor.line = 1u;
    lexer->cursor.col = 1u;
    lexer->peek_cursor = lexer->cursor;
    return lexer;
}

HALA_EXPORT void hala_sym_lexer_destroy(HalaSymLexer* lexer) {
    if (!lexer) return;
    hala_free(lexer);
}

HALA_EXPORT HalaSymToken hala_sym_lexer_peek(HalaSymLexer* lexer) {
    HalaSymToken token;
    if (!lexer) return lexer_make_simple_token(TOK_EOF, (HalaSymSourceLoc){1u, 1u, 0u}, 0u);
    if (!lexer->has_peek) {
        lexer->peek_cursor = lexer->cursor;
        token = lexer_scan_token_at(lexer, &lexer->peek_cursor,
                                    lexer->peek_error_message,
                                    sizeof(lexer->peek_error_message));
        lexer->peek_token = token;
        lexer->has_peek = 1;
    }
    return lexer->peek_token;
}

HALA_EXPORT HalaSymToken hala_sym_lexer_next(HalaSymLexer* lexer) {
    HalaSymToken token;
    if (!lexer) return lexer_make_simple_token(TOK_EOF, (HalaSymSourceLoc){1u, 1u, 0u}, 0u);
    if (lexer->has_peek) {
        lexer->cursor = lexer->peek_cursor;
        token = lexer->peek_token;
        memcpy(lexer->last_error_message, lexer->peek_error_message,
               sizeof(lexer->last_error_message));
        lexer->has_peek = 0;
        return token;
    }
    token = lexer_scan_token_at(lexer, &lexer->cursor,
                                lexer->last_error_message,
                                sizeof(lexer->last_error_message));
    return token;
}

HALA_EXPORT HalaSymSourceLoc hala_sym_lexer_loc(const HalaSymLexer* lexer) {
    if (!lexer) return (HalaSymSourceLoc){1u, 1u, 0u};
    return lexer_loc_from_cursor(lexer->cursor);
}

static bool parser_reserve_errors(HalaSymParseResult* result, uint32_t min_capacity) {
    HalaSymParseError* new_errors;
    uint32_t new_capacity;
    if (!result) return false;
    if (result->error_capacity >= min_capacity) return true;
    new_capacity = result->error_capacity == 0u ? 4u : result->error_capacity;
    while (new_capacity < min_capacity) {
        uint32_t grown = new_capacity * 2u;
        if (grown < new_capacity) {
            new_capacity = min_capacity;
            break;
        }
        new_capacity = grown;
    }
    new_errors = (HalaSymParseError*)hala_calloc(new_capacity, sizeof(HalaSymParseError));
    if (!new_errors) return false;
    if (result->errors && result->error_count > 0u) {
        memcpy(new_errors, result->errors, result->error_count * sizeof(HalaSymParseError));
    }
    hala_free(result->errors);
    result->errors = new_errors;
    result->error_capacity = new_capacity;
    return true;
}

static void parser_add_error_v(HalaSymParser* parser,
                               HalaSymSourceLoc loc,
                               const char* fmt,
                               va_list args) {
    HalaSymParseError* error;
    if (!parser || !fmt) return;
    if (!parser_reserve_errors(&parser->result, parser->result.error_count + 1u)) return;
    error = &parser->result.errors[parser->result.error_count++];
    error->loc = loc;
    vsnprintf(error->message, sizeof(error->message), fmt, args);
    error->message[sizeof(error->message) - 1] = '\0';
}

static void parser_add_error_at(HalaSymParser* parser,
                                HalaSymSourceLoc loc,
                                const char* fmt,
                                ...) {
    va_list args;
    va_start(args, fmt);
    parser_add_error_v(parser, loc, fmt, args);
    va_end(args);
}

static void parser_set_expr_loc(HalaSymExpr* expr, HalaSymSourceLoc loc) {
    if (!expr) return;
    expr->source_line = loc.line;
    expr->source_col = loc.col;
}

static HalaSymExpr* parser_make_undefined(HalaSymParser* parser, HalaSymSourceLoc loc) {
    HalaSymExpr* expr;
    if (!parser) return NULL;
    expr = hala_sym_undefined(parser->ctx);
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymExpr* parser_make_tag(HalaSymParser* parser,
                                    HalaSymTag tag,
                                    HalaSymExpr** children,
                                    uint32_t child_count,
                                    HalaSymSourceLoc loc) {
    HalaSymExpr* expr;
    if (!parser) return NULL;
    expr = hala_sym_make(parser->ctx, tag, children, child_count);
    if (!expr) {
        parser_add_error_at(parser, loc, "out of memory building expression");
        return parser_make_undefined(parser, loc);
    }
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymExpr* parser_make_func(HalaSymParser* parser,
                                     const char* name,
                                     HalaSymExpr** args,
                                     uint32_t arg_count,
                                     HalaSymSourceLoc loc) {
    HalaSymExpr* expr;
    if (!parser || !name) return NULL;
    expr = hala_sym_func(parser->ctx, name, args, arg_count);
    if (!expr) {
        parser_add_error_at(parser, loc, "out of memory building function call");
        return parser_make_undefined(parser, loc);
    }
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymExpr* parser_make_integer(HalaSymParser* parser,
                                        int64_t value,
                                        HalaSymSourceLoc loc) {
    HalaSymExpr* expr = parser ? hala_sym_integer(parser->ctx, value) : NULL;
    if (!expr && parser) {
        parser_add_error_at(parser, loc, "out of memory building integer literal");
        return parser_make_undefined(parser, loc);
    }
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymExpr* parser_make_float(HalaSymParser* parser,
                                      double value,
                                      HalaSymSourceLoc loc) {
    HalaSymExpr* expr = parser ? hala_sym_float(parser->ctx, value) : NULL;
    if (!expr && parser) {
        parser_add_error_at(parser, loc, "out of memory building floating-point literal");
        return parser_make_undefined(parser, loc);
    }
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymExpr* parser_make_symbol(HalaSymParser* parser,
                                       const char* name,
                                       HalaSymSourceLoc loc) {
    HalaSymExpr* expr = (parser && name) ? hala_sym_symbol(parser->ctx, name) : NULL;
    if (!expr && parser) {
        parser_add_error_at(parser, loc, "out of memory building symbol");
        return parser_make_undefined(parser, loc);
    }
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymExpr* parser_make_string(HalaSymParser* parser,
                                       const char* value,
                                       HalaSymSourceLoc loc) {
    HalaSymExpr* expr = (parser && value) ? hala_sym_string(parser->ctx, value) : NULL;
    if (!expr && parser) {
        parser_add_error_at(parser, loc, "out of memory building string literal");
        return parser_make_undefined(parser, loc);
    }
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymExpr* parser_make_boolean(HalaSymParser* parser,
                                        bool value,
                                        HalaSymSourceLoc loc) {
    HalaSymExpr* expr = parser ? hala_sym_boolean(parser->ctx, value) : NULL;
    if (!expr && parser) {
        parser_add_error_at(parser, loc, "out of memory building boolean literal");
        return parser_make_undefined(parser, loc);
    }
    parser_set_expr_loc(expr, loc);
    return expr;
}

static HalaSymToken parser_peek_token(HalaSymParser* parser) {
    return hala_sym_lexer_peek(parser->lexer);
}

static HalaSymToken parser_advance_token(HalaSymParser* parser) {
    return hala_sym_lexer_next(parser->lexer);
}

static bool parser_match_kind(HalaSymParser* parser,
                              HalaSymTokenKind kind,
                              HalaSymToken* out_token) {
    HalaSymToken token = parser_peek_token(parser);
    if (token.kind != kind) return false;
    token = parser_advance_token(parser);
    if (out_token) *out_token = token;
    return true;
}

static bool parser_expect_kind(HalaSymParser* parser,
                               HalaSymTokenKind kind,
                               const char* expected,
                               HalaSymToken* out_token) {
    HalaSymToken token = parser_peek_token(parser);
    if (token.kind == kind) {
        token = parser_advance_token(parser);
        if (out_token) *out_token = token;
        return true;
    }
    parser_add_error_at(parser, token.loc, "expected %s, got %s",
                        expected ? expected : parser_token_name(kind),
                        parser_token_name(token.kind));
    if (out_token) memset(out_token, 0, sizeof(*out_token));
    if (token.kind != TOK_EOF) parser_advance_token(parser);
    return false;
}

static bool expr_is_list_like(const HalaSymExpr* expr) {
    return expr &&
           (expr->tag == HALA_SYM_LIST ||
            expr->tag == HALA_SYM_SET ||
            expr->tag == HALA_SYM_TUPLE ||
            expr->tag == HALA_SYM_SEQUENCE);
}

static HalaSymTag parser_builtin_tag(const char* name) {
    if (sym_ascii_ieq(name, "sin")) return HALA_SYM_SIN;
    if (sym_ascii_ieq(name, "cos")) return HALA_SYM_COS;
    if (sym_ascii_ieq(name, "tan")) return HALA_SYM_TAN;
    if (sym_ascii_ieq(name, "asin")) return HALA_SYM_ASIN;
    if (sym_ascii_ieq(name, "acos")) return HALA_SYM_ACOS;
    if (sym_ascii_ieq(name, "atan")) return HALA_SYM_ATAN;
    if (sym_ascii_ieq(name, "sinh")) return HALA_SYM_SINH;
    if (sym_ascii_ieq(name, "cosh")) return HALA_SYM_COSH;
    if (sym_ascii_ieq(name, "tanh")) return HALA_SYM_TANH;
    if (sym_ascii_ieq(name, "exp")) return HALA_SYM_EXP;
    if (sym_ascii_ieq(name, "log")) return HALA_SYM_LOG;
    if (sym_ascii_ieq(name, "log2")) return HALA_SYM_LOG2;
    if (sym_ascii_ieq(name, "log10")) return HALA_SYM_LOG10;
    if (sym_ascii_ieq(name, "sqrt")) return HALA_SYM_SQRT;
    if (sym_ascii_ieq(name, "cbrt")) return HALA_SYM_CBRT;
    if (sym_ascii_ieq(name, "abs")) return HALA_SYM_ABS;
    if (sym_ascii_ieq(name, "sign")) return HALA_SYM_SIGN;
    if (sym_ascii_ieq(name, "floor")) return HALA_SYM_FLOOR;
    if (sym_ascii_ieq(name, "ceil")) return HALA_SYM_CEIL;
    if (sym_ascii_ieq(name, "round")) return HALA_SYM_ROUND;
    return HALA_SYM_TAG_COUNT;
}

static HalaSymExpr* parser_build_symbolic_call(HalaSymParser* parser,
                                               const char* name,
                                               HalaSymExpr** args,
                                               uint32_t arg_count,
                                               HalaSymSourceLoc loc) {
    HalaSymTag builtin_tag;
    HalaSymExpr* children[4];
    if (!parser || !name) return NULL;

    if (strcmp(name, "Piecewise") == 0) {
        return parser_make_tag(parser, HALA_SYM_PIECEWISE, args, arg_count, loc);
    }

    if (strcmp(name, "D") == 0 || strcmp(name, "Derivative") == 0) {
        if (arg_count >= 2u) {
            uint32_t count = arg_count > 3u ? 3u : arg_count;
            return parser_make_tag(parser, HALA_SYM_DERIVATIVE, args, count, loc);
        }
        parser_add_error_at(parser, loc, "%s expects at least 2 arguments", name);
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (strcmp(name, "Integrate") == 0 || strcmp(name, "Integral") == 0) {
        if (arg_count == 2u && expr_is_list_like(args[1]) && args[1]->child_count == 3u) {
            children[0] = args[0];
            children[1] = args[1]->children[0];
            children[2] = args[1]->children[1];
            children[3] = args[1]->children[2];
            return parser_make_tag(parser, HALA_SYM_INTEGRAL, children, 4u, loc);
        }
        if (arg_count == 2u || arg_count == 4u) {
            return parser_make_tag(parser, HALA_SYM_INTEGRAL, args, arg_count, loc);
        }
        parser_add_error_at(parser, loc, "%s expects 2 or 4 arguments", name);
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (strcmp(name, "Limit") == 0) {
        if (arg_count >= 3u) {
            return parser_make_tag(parser, HALA_SYM_LIMIT, args, 3u, loc);
        }
        parser_add_error_at(parser, loc, "Limit expects at least 3 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (strcmp(name, "Sum") == 0 || strcmp(name, "Product") == 0) {
        HalaSymTag tag = strcmp(name, "Sum") == 0 ? HALA_SYM_SUM : HALA_SYM_PRODUCT;
        if (arg_count == 2u && expr_is_list_like(args[1]) && args[1]->child_count == 3u) {
            children[0] = args[0];
            children[1] = args[1]->children[0];
            children[2] = args[1]->children[1];
            children[3] = args[1]->children[2];
            return parser_make_tag(parser, tag, children, 4u, loc);
        }
        if (arg_count == 4u) {
            return parser_make_tag(parser, tag, args, 4u, loc);
        }
        parser_add_error_at(parser, loc, "%s expects (expr, {var, a, b}) or 4 arguments", name);
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (strcmp(name, "Lambda") == 0) {
        if (arg_count == 2u) {
            return parser_make_tag(parser, HALA_SYM_LAMBDA, args, 2u, loc);
        }
        parser_add_error_at(parser, loc, "Lambda expects exactly 2 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (strcmp(name, "Eq") == 0) {
        if (arg_count == 2u) {
            return parser_make_tag(parser, HALA_SYM_EQ, args, 2u, loc);
        }
        parser_add_error_at(parser, loc, "Eq expects exactly 2 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "set")) {
        return parser_make_tag(parser, HALA_SYM_SET, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "sequence")) {
        return parser_make_tag(parser, HALA_SYM_SEQUENCE, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "compound")) {
        return parser_make_tag(parser, HALA_SYM_COMPOUND, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "range")) {
        if (arg_count == 2u) {
            return parser_make_tag(parser, HALA_SYM_RANGE, args, 2u, loc);
        }
        parser_add_error_at(parser, loc, "Range expects exactly 2 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "implies")) {
        if (arg_count == 2u) {
            return parser_make_tag(parser, HALA_SYM_IMPLIES, args, 2u, loc);
        }
        parser_add_error_at(parser, loc, "Implies expects exactly 2 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "conditional")) {
        if (arg_count == 2u) {
            return parser_make_tag(parser, HALA_SYM_CONDITIONAL, args, 2u, loc);
        }
        parser_add_error_at(parser, loc, "Conditional expects exactly 2 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "blank") ||
        sym_ascii_ieq(name, "blanksequence") ||
        sym_ascii_ieq(name, "blanknullsequence")) {
        HalaSymTag tag = HALA_SYM_BLANK;
        HalaSymExpr* child;
        if (sym_ascii_ieq(name, "blanksequence")) {
            tag = HALA_SYM_BLANK_SEQ;
        } else if (sym_ascii_ieq(name, "blanknullsequence")) {
            tag = HALA_SYM_BLANK_NULL_SEQ;
        }
        if (arg_count > 1u) {
            parser_add_error_at(parser, loc, "%s expects zero or one argument", name);
            return parser_make_func(parser, name, args, arg_count, loc);
        }
        child = arg_count == 1u ? args[0] : parser_make_undefined(parser, loc);
        return parser_make_tag(parser, tag, &child, 1u, loc);
    }

    if (sym_ascii_ieq(name, "pattern")) {
        if (arg_count == 2u) {
            return parser_make_tag(parser, HALA_SYM_PATTERN, args, 2u, loc);
        }
        parser_add_error_at(parser, loc, "Pattern expects exactly 2 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    if (sym_ascii_ieq(name, "patterntest")) {
        if (arg_count == 2u) {
            return parser_make_tag(parser, HALA_SYM_PATTERN_TEST, args, 2u, loc);
        }
        parser_add_error_at(parser, loc, "PatternTest expects exactly 2 arguments");
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    builtin_tag = parser_builtin_tag(name);
    if (builtin_tag != HALA_SYM_TAG_COUNT) {
        if (arg_count == 1u) {
            return parser_make_tag(parser, builtin_tag, args, 1u, loc);
        }
        parser_add_error_at(parser, loc, "%s expects exactly 1 argument", name);
        return parser_make_func(parser, name, args, arg_count, loc);
    }

    return parser_make_func(parser, name, args, arg_count, loc);
}

static HalaSymExpr* parser_make_subscript(HalaSymParser* parser,
                                          HalaSymExpr* base,
                                          HalaSymExpr* index,
                                          HalaSymSourceLoc loc) {
    HalaSymExpr* args[2];
    args[0] = base;
    args[1] = index;
    return parser_make_func(parser, "Subscript", args, 2u, loc);
}

static HalaSymExpr* parser_parse_expression(HalaSymParser* parser);
static HalaSymExpr* parser_parse_assignment(HalaSymParser* parser);
static HalaSymExpr* parser_parse_compound(HalaSymParser* parser);
static HalaSymExpr* parser_parse_unary(HalaSymParser* parser);
static HalaSymExpr* parser_parse_range(HalaSymParser* parser);

static HalaSymExpr* parser_parse_primary(HalaSymParser* parser) {
    HalaSymToken token = parser_peek_token(parser);
    HalaSymExprVec items;
    HalaSymExpr* expr;
    memset(&items, 0, sizeof(items));

    if (token.kind == TOK_ERROR) {
        const char* message = lexer_current_error_message(parser->lexer);
        parser_add_error_at(parser, token.loc, "%s",
                            (message && *message) ? message : "invalid token");
        parser_advance_token(parser);
        return parser_make_undefined(parser, token.loc);
    }

    if (token.kind == TOK_INTEGER) {
        parser_advance_token(parser);
        return parser_make_integer(parser, token.data.ival, token.loc);
    }

    if (token.kind == TOK_FLOAT) {
        parser_advance_token(parser);
        return parser_make_float(parser, token.data.fval, token.loc);
    }

    if (token.kind == TOK_STRING) {
        parser_advance_token(parser);
        return parser_make_string(parser, token.data.sval, token.loc);
    }

    if (token.kind == TOK_IDENT) {
        parser_advance_token(parser);
        if (strcmp(token.data.sval, "True") == 0) {
            return parser_make_boolean(parser, true, token.loc);
        }
        if (strcmp(token.data.sval, "False") == 0) {
            return parser_make_boolean(parser, false, token.loc);
        }
        if (strcmp(token.data.sval, "Undefined") == 0) {
            return parser_make_undefined(parser, token.loc);
        }
        return parser_make_symbol(parser, token.data.sval, token.loc);
    }

    if (parser_match_kind(parser, TOK_LPAREN, &token)) {
        HalaSymSourceLoc loc = token.loc;
        if (parser_match_kind(parser, TOK_RPAREN, NULL)) {
            return parser_make_tag(parser, HALA_SYM_TUPLE, NULL, 0u, loc);
        }
        expr = parser_parse_expression(parser);
        if (!parser_match_kind(parser, TOK_COMMA, NULL)) {
            parser_expect_kind(parser, TOK_RPAREN, "')'", NULL);
            return expr;
        }
        if (!expr_vec_push(&items, expr)) {
            expr_vec_free(&items);
            parser_add_error_at(parser, loc, "out of memory building tuple literal");
            return parser_make_undefined(parser, loc);
        }
        do {
            HalaSymExpr* item = parser_parse_expression(parser);
            if (!expr_vec_push(&items, item)) {
                expr_vec_free(&items);
                parser_add_error_at(parser, loc, "out of memory building tuple literal");
                return parser_make_undefined(parser, loc);
            }
        } while (parser_match_kind(parser, TOK_COMMA, NULL));
        parser_expect_kind(parser, TOK_RPAREN, "')'", NULL);
        expr = parser_make_tag(parser, HALA_SYM_TUPLE, items.data, items.count, loc);
        expr_vec_free(&items);
        return expr;
    }

    if (parser_match_kind(parser, TOK_LBRACKET, &token)) {
        HalaSymSourceLoc loc = token.loc;
        if (parser_match_kind(parser, TOK_RBRACKET, NULL)) {
            return parser_make_tag(parser, HALA_SYM_SEQUENCE, NULL, 0u, loc);
        }
        do {
            HalaSymExpr* item = parser_parse_expression(parser);
            if (!expr_vec_push(&items, item)) {
                expr_vec_free(&items);
                parser_add_error_at(parser, loc, "out of memory building sequence literal");
                return parser_make_undefined(parser, loc);
            }
        } while (parser_match_kind(parser, TOK_COMMA, NULL));
        parser_expect_kind(parser, TOK_RBRACKET, "']'", NULL);
        expr = parser_make_tag(parser, HALA_SYM_SEQUENCE, items.data, items.count, loc);
        expr_vec_free(&items);
        return expr;
    }

    if (parser_match_kind(parser, TOK_LBRACE, &token)) {
        HalaSymSourceLoc loc = token.loc;
        if (parser_match_kind(parser, TOK_RBRACE, NULL)) {
            return parser_make_tag(parser, HALA_SYM_LIST, NULL, 0u, loc);
        }
        do {
            HalaSymExpr* item = parser_parse_expression(parser);
            if (!expr_vec_push(&items, item)) {
                expr_vec_free(&items);
                parser_add_error_at(parser, loc, "out of memory building list literal");
                return parser_make_undefined(parser, loc);
            }
        } while (parser_match_kind(parser, TOK_COMMA, NULL));
        parser_expect_kind(parser, TOK_RBRACE, "'}'", NULL);
        expr = parser_make_tag(parser, HALA_SYM_LIST, items.data, items.count, loc);
        expr_vec_free(&items);
        return expr;
    }

    parser_add_error_at(parser, token.loc, "unexpected %s in expression", parser_token_name(token.kind));
    if (token.kind != TOK_EOF) parser_advance_token(parser);
    return parser_make_undefined(parser, token.loc);
}

static HalaSymExpr* parser_parse_postfix(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_primary(parser);
    for (;;) {
        HalaSymToken token = parser_peek_token(parser);
        if (token.kind == TOK_LPAREN) {
            HalaSymExprVec args;
            HalaSymSourceLoc loc = token.loc;
            memset(&args, 0, sizeof(args));
            parser_advance_token(parser);
            if (!parser_match_kind(parser, TOK_RPAREN, NULL)) {
                do {
                    HalaSymExpr* arg = parser_parse_expression(parser);
                    if (!expr_vec_push(&args, arg)) {
                        expr_vec_free(&args);
                        parser_add_error_at(parser, loc, "out of memory building call arguments");
                        return parser_make_undefined(parser, loc);
                    }
                } while (parser_match_kind(parser, TOK_COMMA, NULL));
                parser_expect_kind(parser, TOK_RPAREN, "')'", NULL);
            }
            if (!expr || expr->tag != HALA_SYM_SYMBOL || !expr->data.symbol) {
                parser_add_error_at(parser, loc, "function call target must be a symbol");
                expr = parser_make_undefined(parser, loc);
            } else {
                expr = parser_build_symbolic_call(parser, expr->data.symbol,
                                                  args.data, args.count, loc);
            }
            expr_vec_free(&args);
            continue;
        }
        if (token.kind == TOK_LBRACKET) {
            HalaSymExprVec indices;
            HalaSymSourceLoc loc = token.loc;
            HalaSymExpr* index_expr;
            memset(&indices, 0, sizeof(indices));
            parser_advance_token(parser);
            if (parser_match_kind(parser, TOK_RBRACKET, NULL)) {
                parser_add_error_at(parser, loc, "subscript requires at least one index");
                index_expr = parser_make_undefined(parser, loc);
            } else {
                do {
                    HalaSymExpr* index_item = parser_parse_expression(parser);
                    if (!expr_vec_push(&indices, index_item)) {
                        expr_vec_free(&indices);
                        parser_add_error_at(parser, loc, "out of memory building subscript");
                        return parser_make_undefined(parser, loc);
                    }
                } while (parser_match_kind(parser, TOK_COMMA, NULL));
                parser_expect_kind(parser, TOK_RBRACKET, "']'", NULL);
                if (indices.count == 1u) {
                    index_expr = indices.data[0];
                } else {
                    index_expr = parser_make_tag(parser, HALA_SYM_TUPLE,
                                                 indices.data, indices.count, loc);
                }
            }
            expr = parser_make_subscript(parser, expr, index_expr, loc);
            expr_vec_free(&indices);
            continue;
        }
        break;
    }
    return expr;
}

static HalaSymExpr* parser_parse_power(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_postfix(parser);
    HalaSymToken token;
    if (parser_match_kind(parser, TOK_CARET, &token)) {
        /* `^` binds tighter than additive/logical/assignment operators and
           remains right-associative by parsing the exponent as a unary expr. */
        HalaSymExpr* rhs = parser_parse_unary(parser);
        HalaSymExpr* children[2];
        children[0] = expr;
        children[1] = rhs;
        return parser_make_tag(parser, HALA_SYM_POW, children, 2u, token.loc);
    }
    return expr;
}

static HalaSymExpr* parser_parse_unary(HalaSymParser* parser) {
    HalaSymToken token;
    if (parser_match_kind(parser, TOK_MINUS, &token)) {
        HalaSymExpr* child = parser_parse_unary(parser);
        return parser_make_tag(parser, HALA_SYM_NEG, &child, 1u, token.loc);
    }
    if (parser_match_kind(parser, TOK_BANG, &token)) {
        HalaSymExpr* child = parser_parse_unary(parser);
        return parser_make_tag(parser, HALA_SYM_NOT, &child, 1u, token.loc);
    }
    return parser_parse_power(parser);
}

static HalaSymExpr* parser_parse_multiplicative(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_unary(parser);
    HalaSymToken token;
    while (1) {
        if (parser_match_kind(parser, TOK_STAR, &token)) {
            HalaSymExpr* rhs = parser_parse_unary(parser);
            HalaSymExpr* children[2];
            children[0] = expr;
            children[1] = rhs;
            expr = parser_make_tag(parser, HALA_SYM_MUL, children, 2u, token.loc);
            continue;
        }
        if (parser_match_kind(parser, TOK_SLASH, &token)) {
            HalaSymExpr* rhs = parser_parse_unary(parser);
            HalaSymExpr* neg_one = parser_make_integer(parser, -1, token.loc);
            HalaSymExpr* pow_children[2];
            HalaSymExpr* mul_children[2];
            pow_children[0] = rhs;
            pow_children[1] = neg_one;
            rhs = parser_make_tag(parser, HALA_SYM_POW, pow_children, 2u, token.loc);
            mul_children[0] = expr;
            mul_children[1] = rhs;
            expr = parser_make_tag(parser, HALA_SYM_MUL, mul_children, 2u, token.loc);
            continue;
        }
        break;
    }
    return expr;
}

static HalaSymExpr* parser_parse_additive(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_multiplicative(parser);
    HalaSymToken token;
    while (1) {
        if (parser_match_kind(parser, TOK_PLUS, &token)) {
            HalaSymExpr* rhs = parser_parse_multiplicative(parser);
            HalaSymExpr* children[2];
            children[0] = expr;
            children[1] = rhs;
            expr = parser_make_tag(parser, HALA_SYM_ADD, children, 2u, token.loc);
            continue;
        }
        if (parser_match_kind(parser, TOK_MINUS, &token)) {
            HalaSymExpr* rhs = parser_parse_multiplicative(parser);
            HalaSymExpr* neg_child = parser_make_tag(parser, HALA_SYM_NEG, &rhs, 1u, token.loc);
            HalaSymExpr* children[2];
            children[0] = expr;
            children[1] = neg_child;
            expr = parser_make_tag(parser, HALA_SYM_ADD, children, 2u, token.loc);
            continue;
        }
        break;
    }
    return expr;
}

static HalaSymExpr* parser_parse_range(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_additive(parser);
    HalaSymToken token;
    if (parser_match_kind(parser, TOK_DOTDOT, &token)) {
        HalaSymExpr* rhs = parser_parse_additive(parser);
        HalaSymExpr* children[2];
        children[0] = expr;
        children[1] = rhs;
        return parser_make_tag(parser, HALA_SYM_RANGE, children, 2u, token.loc);
    }
    return expr;
}

static HalaSymExpr* parser_parse_comparison(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_range(parser);
    HalaSymToken token;
    while (1) {
        HalaSymTag tag;
        if (parser_match_kind(parser, TOK_EQ, &token)) tag = HALA_SYM_EQ;
        else if (parser_match_kind(parser, TOK_NE, &token)) tag = HALA_SYM_NE;
        else if (parser_match_kind(parser, TOK_LT, &token)) tag = HALA_SYM_LT;
        else if (parser_match_kind(parser, TOK_LE, &token)) tag = HALA_SYM_LE;
        else if (parser_match_kind(parser, TOK_GT, &token)) tag = HALA_SYM_GT;
        else if (parser_match_kind(parser, TOK_GE, &token)) tag = HALA_SYM_GE;
        else break;
        {
            HalaSymExpr* rhs = parser_parse_range(parser);
            HalaSymExpr* children[2];
            children[0] = expr;
            children[1] = rhs;
            expr = parser_make_tag(parser, tag, children, 2u, token.loc);
        }
    }
    return expr;
}

static HalaSymExpr* parser_parse_and(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_comparison(parser);
    HalaSymToken token;
    while (parser_match_kind(parser, TOK_AND, &token)) {
        HalaSymExpr* rhs = parser_parse_comparison(parser);
        HalaSymExpr* children[2];
        children[0] = expr;
        children[1] = rhs;
        expr = parser_make_tag(parser, HALA_SYM_AND, children, 2u, token.loc);
    }
    return expr;
}

static HalaSymExpr* parser_parse_or(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_and(parser);
    HalaSymToken token;
    while (parser_match_kind(parser, TOK_OR, &token)) {
        HalaSymExpr* rhs = parser_parse_and(parser);
        HalaSymExpr* children[2];
        children[0] = expr;
        children[1] = rhs;
        expr = parser_make_tag(parser, HALA_SYM_OR, children, 2u, token.loc);
    }
    return expr;
}

static HalaSymExpr* parser_parse_compound(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_assignment(parser);
    HalaSymToken token;
    HalaSymExprVec items;
    memset(&items, 0, sizeof(items));
    if (!parser_match_kind(parser, TOK_SEMICOLON, &token)) {
        return expr;
    }
    if (!expr_vec_push(&items, expr)) {
        expr_vec_free(&items);
        parser_add_error_at(parser, token.loc, "out of memory building compound expression");
        return parser_make_undefined(parser, token.loc);
    }
    for (;;) {
        HalaSymToken next = parser_peek_token(parser);
        if (next.kind == TOK_EOF ||
            next.kind == TOK_RPAREN ||
            next.kind == TOK_RBRACE ||
            next.kind == TOK_RBRACKET ||
            next.kind == TOK_COMMA) {
            break;
        }
        expr = parser_parse_assignment(parser);
        if (!expr_vec_push(&items, expr)) {
            expr_vec_free(&items);
            parser_add_error_at(parser, token.loc, "out of memory building compound expression");
            return parser_make_undefined(parser, token.loc);
        }
        if (!parser_match_kind(parser, TOK_SEMICOLON, &token)) {
            break;
        }
    }
    expr = parser_make_tag(parser, HALA_SYM_COMPOUND, items.data, items.count, token.loc);
    expr_vec_free(&items);
    return expr;
}

static HalaSymExpr* parser_parse_expression(HalaSymParser* parser) {
    return parser_parse_compound(parser);
}

static HalaSymExpr* parser_parse_assignment(HalaSymParser* parser) {
    HalaSymExpr* expr = parser_parse_or(parser);
    HalaSymToken token = parser_peek_token(parser);
    if (token.kind == TOK_PIPE) {
        HalaSymExpr* rhs;
        parser_advance_token(parser);
        if (!parser_expect_kind(parser, TOK_ARROW, "'->'", NULL)) {
            return expr;
        }
        rhs = parser_parse_assignment(parser);
        {
            HalaSymExpr* children[2];
            children[0] = expr;
            children[1] = rhs;
            return parser_make_tag(parser, HALA_SYM_LAMBDA, children, 2u, token.loc);
        }
    }
    if (token.kind == TOK_ASSIGN || token.kind == TOK_COLON_EQ || token.kind == TOK_ARROW) {
        HalaSymTag tag;
        HalaSymExpr* rhs;
        parser_advance_token(parser);
        rhs = parser_parse_assignment(parser);
        tag = (token.kind == TOK_ASSIGN) ? HALA_SYM_ASSIGN :
              (token.kind == TOK_COLON_EQ) ? HALA_SYM_RULE_DELAYED :
              HALA_SYM_RULE;
        {
            HalaSymExpr* children[2];
            children[0] = expr;
            children[1] = rhs;
            return parser_make_tag(parser, tag, children, 2u, token.loc);
        }
    }
    return expr;
}

static HalaSymParseResult make_immediate_parse_error(const char* message) {
    HalaSymParseResult result;
    memset(&result, 0, sizeof(result));
    result.errors = (HalaSymParseError*)hala_calloc(1u, sizeof(HalaSymParseError));
    if (result.errors) {
        result.error_count = 1u;
        result.error_capacity = 1u;
        result.errors[0].loc.line = 1u;
        result.errors[0].loc.col = 1u;
        result.errors[0].loc.offset = 0u;
        snprintf(result.errors[0].message, sizeof(result.errors[0].message),
                 "%s", message ? message : "parse error");
    }
    return result;
}

HALA_EXPORT HalaSymParseResult hala_sym_parse(HalaSymContext* ctx,
                                               const char*     input) {
    HalaSymParser parser;
    HalaSymToken trailing;
    if (!ctx) return make_immediate_parse_error("symbolic context is NULL");
    if (!input) return make_immediate_parse_error("input expression is NULL");
    memset(&parser, 0, sizeof(parser));
    parser.ctx = ctx;
    parser.lexer = hala_sym_lexer_create(ctx, input, (uint32_t)-1);
    if (!parser.lexer) {
        return make_immediate_parse_error("failed to create lexer");
    }
    parser.result.expr = parser_parse_expression(&parser);
    trailing = parser_peek_token(&parser);
    while (trailing.kind != TOK_EOF) {
        if (trailing.kind == TOK_ERROR) {
            const char* message = lexer_current_error_message(parser.lexer);
            parser_add_error_at(&parser, trailing.loc, "%s",
                                (message && *message) ? message : "invalid token");
        } else {
            parser_add_error_at(&parser, trailing.loc,
                                "unexpected trailing %s", parser_token_name(trailing.kind));
        }
        parser_advance_token(&parser);
        trailing = parser_peek_token(&parser);
    }
    hala_sym_lexer_destroy(parser.lexer);
    return parser.result;
}

HALA_EXPORT void hala_sym_parse_result_free(HalaSymContext* ctx,
                                             HalaSymParseResult* result) {
    (void)ctx;
    if (!result) return;
    hala_free(result->errors);
    result->errors = NULL;
    result->error_count = 0u;
    result->error_capacity = 0u;
}
