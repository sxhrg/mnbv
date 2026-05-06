/**
 * test_symbolic_expr.c - Tests for HaLa symbolic expression engine
 */
#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "../symbolic/hala_symbolic_expr.h"
#include "hala_test.h"
#include <stdint.h>
#include <stdbool.h>

/* Group 1: Context */
TEST(context_create_destroy) {
    HalaSymContext* ctx = hala_sym_context_create();
    ASSERT_NOT_NULL(ctx);
    hala_sym_context_destroy(ctx);
    hala_sym_context_destroy(NULL);
    PASS();
}

TEST(context_reset) {
    HalaSymContext* ctx = hala_sym_context_create();
    hala_sym_symbol(ctx, "x");
    hala_sym_context_reset(ctx);
    HalaSymContextStats s = hala_sym_context_stats(ctx);
    ASSERT_EQ(s.expr_count, 0u);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(context_stats_follow_topic03_allocator_path) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* expr;
    HalaSymContextStats stats;

    ASSERT_NOT_NULL(ctx);
    expr = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_NOT_NULL(expr);

    stats = hala_sym_context_stats(ctx);
    ASSERT_TRUE(stats.pool_bytes_alloc > 0u);
    ASSERT_TRUE(stats.pool_bytes_used > 0u);
    ASSERT_TRUE(stats.expr_count >= 3u);

    hala_sym_release(ctx, expr);
    stats = hala_sym_context_stats(ctx);
    ASSERT_TRUE(stats.expr_count < 3u);

    hala_sym_context_reset(ctx);
    stats = hala_sym_context_stats(ctx);
    ASSERT_EQ(stats.expr_count, 0u);
    ASSERT_EQ(stats.pool_bytes_used, 0u);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 2: Atoms */
TEST(integer) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_integer(ctx, 42);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_INTEGER);
    ASSERT_EQ_I64(e->data.ival, 42);
    ASSERT_TRUE(hala_sym_is_atom(e));
    ASSERT_TRUE(hala_sym_is_number(e));
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(rational) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_rational(ctx, 6, 4);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_RATIONAL);
    ASSERT_EQ_I64(e->data.rational.num, 3);
    ASSERT_EQ_I64(e->data.rational.den, 2);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(rational_to_integer) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_rational(ctx, 6, 3);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_INTEGER);
    ASSERT_EQ_I64(e->data.ival, 2);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(float_val) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_float(ctx, 3.14);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_FLOAT);
    ASSERT_NEAR(e->data.fval, 3.14, 1e-12);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(complex_val) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_complex(ctx, 1.0, 2.0);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_COMPLEX);
    HalaSymExpr* r = hala_sym_complex(ctx, 2.5, 0.0);
    ASSERT_EQ(hala_sym_tag(r), HALA_SYM_FLOAT);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(symbol) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_symbol(ctx, "myvar");
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_SYMBOL);
    ASSERT_TRUE(strcmp(e->data.symbol, "myvar") == 0);
    ASSERT_TRUE(hala_sym_is_atom(e));
    ASSERT_FALSE(hala_sym_is_number(e));
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(boolean_val) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* t = hala_sym_boolean(ctx, true);
    HalaSymExpr* f = hala_sym_boolean(ctx, false);
    ASSERT_EQ(hala_sym_tag(t), HALA_SYM_BOOLEAN);
    ASSERT_TRUE(t->data.bval == true);
    ASSERT_TRUE(f->data.bval == false);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(undefined_val) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_undefined(ctx);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_UNDEFINED);
    ASSERT_TRUE(hala_sym_is_atom(e));
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 3: Compound */
TEST(make_add) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* x = hala_sym_symbol(ctx, "x");
    HalaSymExpr* y = hala_sym_symbol(ctx, "y");
    HalaSymExpr* e = hala_sym_add(ctx, x, y);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_ADD);
    ASSERT_EQ(hala_sym_child_count(e), 2u);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(make_mul) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_mul(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_MUL);
    ASSERT_EQ(hala_sym_child_count(e), 2u);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(make_pow) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_pow(ctx, hala_sym_symbol(ctx, "x"), hala_sym_integer(ctx, 2));
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_POW);
    ASSERT_EQ(hala_sym_child_count(e), 2u);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(sub_sugar) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_sub(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_ADD);
    ASSERT_EQ(hala_sym_child_count(e), 2u);
    /* second child should be NEG */
    ASSERT_EQ(hala_sym_tag(hala_sym_child(e, 1)), HALA_SYM_NEG);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(div_sugar) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_div(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_MUL);
    ASSERT_EQ(hala_sym_tag(hala_sym_child(e, 1)), HALA_SYM_POW);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 4: Functions */
TEST(sin_cos) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* s = hala_sym_sin(ctx, hala_sym_symbol(ctx, "x"));
    HalaSymExpr* c = hala_sym_cos(ctx, hala_sym_symbol(ctx, "x"));
    ASSERT_EQ(hala_sym_tag(s), HALA_SYM_SIN);
    ASSERT_EQ(hala_sym_tag(c), HALA_SYM_COS);
    ASSERT_EQ(hala_sym_child_count(s), 1u);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(func_call) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* args[2] = { hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y") };
    HalaSymExpr* e = hala_sym_func(ctx, "f", args, 2);
    ASSERT_EQ(hala_sym_tag(e), HALA_SYM_FUNC_CALL);
    ASSERT_TRUE(hala_sym_child_count(e) >= 2u);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 5: Query */
TEST(is_zero_one) {
    HalaSymContext* ctx = hala_sym_context_create();
    ASSERT_TRUE(hala_sym_is_zero(hala_sym_integer(ctx, 0)));
    ASSERT_TRUE(hala_sym_is_zero(hala_sym_float(ctx, 0.0)));
    ASSERT_FALSE(hala_sym_is_zero(hala_sym_integer(ctx, 1)));
    ASSERT_TRUE(hala_sym_is_one(hala_sym_integer(ctx, 1)));
    ASSERT_TRUE(hala_sym_is_one(hala_sym_float(ctx, 1.0)));
    ASSERT_TRUE(hala_sym_is_neg_one(hala_sym_integer(ctx, -1)));
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(child_access) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_NOT_NULL(hala_sym_child(e, 0));
    ASSERT_NOT_NULL(hala_sym_child(e, 1));
    ASSERT_TRUE(hala_sym_child(e, 2) == NULL);
    ASSERT_TRUE(hala_sym_child(hala_sym_symbol(ctx, "x"), 0) == NULL);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 6: Equality */
TEST(equal_integers) {
    HalaSymContext* ctx = hala_sym_context_create();
    ASSERT_TRUE(hala_sym_equal(hala_sym_integer(ctx, 7), hala_sym_integer(ctx, 7)));
    ASSERT_FALSE(hala_sym_equal(hala_sym_integer(ctx, 7), hala_sym_integer(ctx, 8)));
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(equal_compound) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e1 = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    HalaSymExpr* e2 = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_TRUE(hala_sym_equal(e1, e2));
    HalaSymExpr* e3 = hala_sym_mul(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_FALSE(hala_sym_equal(e1, e3));
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(compare_ordering) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* a = hala_sym_symbol(ctx, "a");
    HalaSymExpr* b = hala_sym_symbol(ctx, "b");
    int ab = hala_sym_compare(a, b);
    int ba = hala_sym_compare(b, a);
    ASSERT_TRUE((ab < 0 && ba > 0) || (ab > 0 && ba < 0));
    ASSERT_EQ(hala_sym_compare(a, a), 0);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 7: Hash & CSE */
TEST(hash_consistency) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e1 = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    HalaSymExpr* e2 = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_EQ(hala_sym_hash(e1), hala_sym_hash(e2));
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(hash_different) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* add = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    HalaSymExpr* mul = hala_sym_mul(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_TRUE(hala_sym_hash(add) != hala_sym_hash(mul));
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(intern_dedup) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e1 = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    HalaSymExpr* e2 = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    HalaSymExpr* i1 = hala_sym_intern(ctx, e1);
    HalaSymExpr* i2 = hala_sym_intern(ctx, e2);
    ASSERT_EQ(i1, i2);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 8: Serialization */
TEST(to_string_integer) {
    HalaSymContext* ctx = hala_sym_context_create();
    char buf[64];
    hala_sym_to_string(ctx, hala_sym_integer(ctx, 42), buf, sizeof(buf));
    ASSERT_TRUE(strstr(buf, "42") != NULL);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(to_string_add) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    char buf[128];
    hala_sym_to_string(ctx, e, buf, sizeof(buf));
    ASSERT_TRUE(strstr(buf, "x") != NULL);
    ASSERT_TRUE(strstr(buf, "+") != NULL);
    ASSERT_TRUE(strstr(buf, "y") != NULL);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(to_sexp) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    char buf[128];
    hala_sym_to_sexp(ctx, e, buf, sizeof(buf));
    ASSERT_TRUE(strstr(buf, "ADD") != NULL);
    ASSERT_TRUE(strstr(buf, "x") != NULL);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 9: Traversal */
static int count_visitor(HalaSymExpr* e, void* ud) {
    (void)e;
    (*(int*)ud)++;
    return 0;
}

TEST(walk_pre) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    int count = 0;
    hala_sym_walk_pre(e, count_visitor, &count);
    ASSERT_EQ(count, 3); /* ADD, x, y */
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(walk_post) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    int count = 0;
    hala_sym_walk_post(e, count_visitor, &count);
    ASSERT_EQ(count, 3);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 10: Substitution */
TEST(substitute_simple) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* x = hala_sym_symbol(ctx, "x");
    HalaSymExpr* two = hala_sym_integer(ctx, 2);
    HalaSymExpr* r = hala_sym_substitute(ctx, x, "x", two);
    ASSERT_NOT_NULL(r);
    ASSERT_EQ(hala_sym_tag(r), HALA_SYM_INTEGER);
    ASSERT_EQ_I64(r->data.ival, 2);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(substitute_nested) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    HalaSymExpr* three = hala_sym_integer(ctx, 3);
    HalaSymExpr* r = hala_sym_substitute(ctx, e, "x", three);
    ASSERT_NOT_NULL(r);
    ASSERT_EQ(hala_sym_tag(r), HALA_SYM_ADD);
    ASSERT_EQ(hala_sym_tag(hala_sym_child(r, 0)), HALA_SYM_INTEGER);
    ASSERT_EQ(hala_sym_tag(hala_sym_child(r, 1)), HALA_SYM_SYMBOL);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(substitute_many) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    const char* syms[2] = { "x", "y" };
    HalaSymExpr* repls[2] = { hala_sym_integer(ctx, 1), hala_sym_integer(ctx, 2) };
    HalaSymExpr* r = hala_sym_substitute_many(ctx, e, syms, repls, 2);
    ASSERT_NOT_NULL(r);
    ASSERT_EQ(hala_sym_tag(hala_sym_child(r, 0)), HALA_SYM_INTEGER);
    ASSERT_EQ(hala_sym_tag(hala_sym_child(r, 1)), HALA_SYM_INTEGER);
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 11: Free symbols */
TEST(free_symbols) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx,
        hala_sym_symbol(ctx, "x"),
        hala_sym_mul(ctx, hala_sym_symbol(ctx, "y"), hala_sym_symbol(ctx, "z")));
    HalaSymExpr* out[8];
    int n = hala_sym_free_symbols(ctx, e, out, 8);
    ASSERT_EQ(n, 3);
    hala_sym_context_destroy(ctx);
    PASS();
}

TEST(contains_symbol) {
    HalaSymContext* ctx = hala_sym_context_create();
    HalaSymExpr* e = hala_sym_add(ctx, hala_sym_symbol(ctx, "x"), hala_sym_symbol(ctx, "y"));
    ASSERT_TRUE(hala_sym_contains_symbol(e, "x"));
    ASSERT_TRUE(hala_sym_contains_symbol(e, "y"));
    ASSERT_FALSE(hala_sym_contains_symbol(e, "z"));
    hala_sym_context_destroy(ctx);
    PASS();
}

/* Group 12: IR version */
TEST(ir_version) {
    ASSERT_EQ(hala_sym_ir_version(), 1u);
    ASSERT_TRUE(strcmp(hala_sym_ir_version_string(), "1.0.0") == 0);
    PASS();
}

/* ===================================================================
 * Main
 * =================================================================== */

int main(void) {
    TEST_SUITE_BEGIN("Symbolic Expression Engine");

    RUN_TEST(context_create_destroy);
    RUN_TEST(context_reset);
    RUN_TEST(context_stats_follow_topic03_allocator_path);
    RUN_TEST(integer);
    RUN_TEST(rational);
    RUN_TEST(rational_to_integer);
    RUN_TEST(float_val);
    RUN_TEST(complex_val);
    RUN_TEST(symbol);
    RUN_TEST(boolean_val);
    RUN_TEST(undefined_val);
    RUN_TEST(make_add);
    RUN_TEST(make_mul);
    RUN_TEST(make_pow);
    RUN_TEST(sub_sugar);
    RUN_TEST(div_sugar);
    RUN_TEST(sin_cos);
    RUN_TEST(func_call);
    RUN_TEST(is_zero_one);
    RUN_TEST(child_access);
    RUN_TEST(equal_integers);
    RUN_TEST(equal_compound);
    RUN_TEST(compare_ordering);
    RUN_TEST(hash_consistency);
    RUN_TEST(hash_different);
    RUN_TEST(intern_dedup);
    RUN_TEST(to_string_integer);
    RUN_TEST(to_string_add);
    RUN_TEST(to_sexp);
    RUN_TEST(walk_pre);
    RUN_TEST(walk_post);
    RUN_TEST(substitute_simple);
    RUN_TEST(substitute_nested);
    RUN_TEST(substitute_many);
    RUN_TEST(free_symbols);
    RUN_TEST(contains_symbol);
    RUN_TEST(ir_version);

    TEST_SUITE_END();
    return g_tests_failed;
}
