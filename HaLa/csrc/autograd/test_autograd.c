/**
 * test_autograd.c - Unit tests for HaLa autograd engine
 *
 * Tests tensor creation, forward ops, backward propagation,
 * and gradient correctness via numerical gradient checking.
 *
 * Compile: cl /std:c11 /I../include test_autograd.c hala_autograd.c hala_ops.c
 *          ../core/*.c /Fe:test_autograd.exe
 */
#define HALA_BUILDING
#include "hala_ops.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

/* ================================================================== */
/*  Test infrastructure                                                */
/* ================================================================== */

static int g_tests_run    = 0;
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define ASSERT_TRUE(cond, msg) do { \
    g_tests_run++; \
    if (cond) { g_tests_passed++; } \
    else { g_tests_failed++; printf("  FAIL: %s (line %d)\n", msg, __LINE__); } \
} while(0)

#define ASSERT_NEAR(a, b, tol, msg) do { \
    g_tests_run++; \
    double _a = (double)(a), _b = (double)(b); \
    if (fabs(_a - _b) <= (tol)) { g_tests_passed++; } \
    else { g_tests_failed++; \
        printf("  FAIL: %s: expected %.8f, got %.8f (diff=%.2e, line %d)\n", \
               msg, _b, _a, fabs(_a-_b), __LINE__); } \
} while(0)

/* Numerical gradient via central differences */
static double numerical_grad_scalar(
    HalaTensor* (*op)(HalaTensor*),
    double x_val, double eps)
{
    int64_t shape[] = {1};

    HalaTensor* xp = hala_tensor_scalar(x_val + eps, HALA_F64);
    HalaTensor* xm = hala_tensor_scalar(x_val - eps, HALA_F64);

    HalaTensor* fp = op(xp);
    HalaTensor* fm = op(xm);

    double vp = hala_array_get_f64(fp->data, 0);
    double vm = hala_array_get_f64(fm->data, 0);
    double grad = (vp - vm) / (2.0 * eps);

    hala_tensor_decref(xp);
    hala_tensor_decref(xm);
    hala_tensor_decref(fp);
    hala_tensor_decref(fm);

    return grad;
}

/* ================================================================== */
/*  Test: Tensor creation and basic properties                         */
/* ================================================================== */

static void test_tensor_creation(void) {
    printf("== test_tensor_creation ==\n");

    int64_t shape[] = {2, 3};

    HalaTensor* t = hala_tensor_zeros(2, shape, HALA_F64);
    ASSERT_TRUE(t != NULL, "zeros creates non-null tensor");
    ASSERT_TRUE(hala_tensor_ndim(t) == 2, "ndim == 2");
    ASSERT_TRUE(hala_tensor_numel(t) == 6, "numel == 6");
    ASSERT_TRUE(hala_tensor_dtype(t) == HALA_F64, "dtype == F64");
    ASSERT_TRUE(t->is_leaf, "new tensor is leaf");
    ASSERT_TRUE(!t->requires_grad, "default requires_grad is false");

    hala_tensor_requires_grad_(t, true);
    ASSERT_TRUE(t->requires_grad, "requires_grad set to true");

    hala_tensor_decref(t);

    HalaTensor* s = hala_tensor_scalar(3.14, HALA_F64);
    ASSERT_NEAR(hala_array_get_f64(s->data, 0), 3.14, 1e-10, "scalar value");
    hala_tensor_decref(s);

    HalaTensor* r = hala_tensor_randn(2, shape, HALA_F64, 42);
    ASSERT_TRUE(r != NULL, "randn creates non-null tensor");
    ASSERT_TRUE(hala_tensor_numel(r) == 6, "randn numel == 6");
    hala_tensor_decref(r);

    printf("\n");
}

/* ================================================================== */
/*  Test: Add backward                                                 */
/* ================================================================== */

static void test_add_backward(void) {
    printf("== test_add_backward ==\n");

    int64_t shape[] = {3};
    double a_data[] = {1.0, 2.0, 3.0};
    double b_data[] = {4.0, 5.0, 6.0};

    HalaTensor* a = hala_tensor_from_data(a_data, 1, shape, HALA_F64);
    HalaTensor* b = hala_tensor_from_data(b_data, 1, shape, HALA_F64);
    hala_tensor_requires_grad_(a, true);
    hala_tensor_requires_grad_(b, true);

    HalaTensor* c = hala_tensor_add(a, b);
    ASSERT_TRUE(c != NULL, "add result non-null");
    ASSERT_NEAR(hala_array_get_f64(c->data, 0), 5.0, 1e-10, "add[0]=5");
    ASSERT_NEAR(hala_array_get_f64(c->data, 1), 7.0, 1e-10, "add[1]=7");
    ASSERT_NEAR(hala_array_get_f64(c->data, 2), 9.0, 1e-10, "add[2]=9");

    /* sum to scalar for backward */
    HalaTensor* loss = hala_tensor_sum(c, -1, false);
    hala_tensor_backward(loss, NULL, false);

    ASSERT_TRUE(a->grad != NULL, "a has grad after backward");
    ASSERT_TRUE(b->grad != NULL, "b has grad after backward");

    /* d(sum(a+b))/da = [1,1,1], d(sum(a+b))/db = [1,1,1] */
    for (int i = 0; i < 3; i++) {
        ASSERT_NEAR(hala_array_get_f64(a->grad, i), 1.0, 1e-10, "grad_a=1");
        ASSERT_NEAR(hala_array_get_f64(b->grad, i), 1.0, 1e-10, "grad_b=1");
    }

    hala_tensor_decref(loss);
    hala_tensor_decref(c);
    hala_tensor_decref(a);
    hala_tensor_decref(b);
    printf("\n");
}

/* ================================================================== */
/*  Test: Mul backward                                                 */
/* ================================================================== */

static void test_mul_backward(void) {
    printf("== test_mul_backward ==\n");

    int64_t shape[] = {3};
    double a_data[] = {2.0, 3.0, 4.0};
    double b_data[] = {5.0, 6.0, 7.0};

    HalaTensor* a = hala_tensor_from_data(a_data, 1, shape, HALA_F64);
    HalaTensor* b = hala_tensor_from_data(b_data, 1, shape, HALA_F64);
    hala_tensor_requires_grad_(a, true);
    hala_tensor_requires_grad_(b, true);

    HalaTensor* c = hala_tensor_mul(a, b);
    HalaTensor* loss = hala_tensor_sum(c, -1, false);
    hala_tensor_backward(loss, NULL, false);

    /* d(sum(a*b))/da = b, d(sum(a*b))/db = a */
    ASSERT_NEAR(hala_array_get_f64(a->grad, 0), 5.0, 1e-10, "grad_a[0]=b[0]");
    ASSERT_NEAR(hala_array_get_f64(a->grad, 1), 6.0, 1e-10, "grad_a[1]=b[1]");
    ASSERT_NEAR(hala_array_get_f64(b->grad, 0), 2.0, 1e-10, "grad_b[0]=a[0]");
    ASSERT_NEAR(hala_array_get_f64(b->grad, 1), 3.0, 1e-10, "grad_b[1]=a[1]");

    hala_tensor_decref(loss);
    hala_tensor_decref(c);
    hala_tensor_decref(a);
    hala_tensor_decref(b);
    printf("\n");
}

/* ================================================================== */
/*  Test: Matmul backward                                              */
/* ================================================================== */

static void test_matmul_backward(void) {
    printf("== test_matmul_backward ==\n");

    /* A: 2x3, B: 3x2 */
    int64_t sa[] = {2, 3};
    int64_t sb[] = {3, 2};
    double ad[] = {1,2,3, 4,5,6};
    double bd[] = {1,2, 3,4, 5,6};

    HalaTensor* a = hala_tensor_from_data(ad, 2, sa, HALA_F64);
    HalaTensor* b = hala_tensor_from_data(bd, 2, sb, HALA_F64);
    hala_tensor_requires_grad_(a, true);
    hala_tensor_requires_grad_(b, true);

    HalaTensor* c = hala_tensor_matmul(a, b);
    ASSERT_TRUE(c != NULL, "matmul result non-null");
    /* C should be 2x2: [[22,28],[49,64]] */
    ASSERT_NEAR(hala_array_get_f64(c->data, 0), 22.0, 1e-10, "C[0,0]=22");
    ASSERT_NEAR(hala_array_get_f64(c->data, 1), 28.0, 1e-10, "C[0,1]=28");
    ASSERT_NEAR(hala_array_get_f64(c->data, 2), 49.0, 1e-10, "C[1,0]=49");
    ASSERT_NEAR(hala_array_get_f64(c->data, 3), 64.0, 1e-10, "C[1,1]=64");

    HalaTensor* loss = hala_tensor_sum(c, -1, false);
    hala_tensor_backward(loss, NULL, false);

    ASSERT_TRUE(a->grad != NULL, "a has grad");
    ASSERT_TRUE(b->grad != NULL, "b has grad");

    /* grad_a = ones(2,2) @ B^T = [[3,7,11],[3,7,11]] */
    ASSERT_NEAR(hala_array_get_f64(a->grad, 0), 3.0, 1e-10, "grad_a[0,0]=3");
    ASSERT_NEAR(hala_array_get_f64(a->grad, 1), 7.0, 1e-10, "grad_a[0,1]=7");
    ASSERT_NEAR(hala_array_get_f64(a->grad, 2), 11.0, 1e-10, "grad_a[0,2]=11");

    /* grad_b = A^T @ ones(2,2) = [[5,5],[7,7],[9,9]] */
    ASSERT_NEAR(hala_array_get_f64(b->grad, 0), 5.0, 1e-10, "grad_b[0,0]=5");
    ASSERT_NEAR(hala_array_get_f64(b->grad, 1), 5.0, 1e-10, "grad_b[0,1]=5");
    ASSERT_NEAR(hala_array_get_f64(b->grad, 2), 7.0, 1e-10, "grad_b[1,0]=7");
    ASSERT_NEAR(hala_array_get_f64(b->grad, 3), 7.0, 1e-10, "grad_b[1,1]=7");

    hala_tensor_decref(loss);
    hala_tensor_decref(c);
    hala_tensor_decref(a);
    hala_tensor_decref(b);
    printf("\n");
}

/* ================================================================== */
/*  Test: Sigmoid backward                                             */
/* ================================================================== */

static void test_sigmoid_backward(void) {
    printf("== test_sigmoid_backward ==\n");

    double xv = 0.5;
    HalaTensor* x = hala_tensor_scalar(xv, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_sigmoid(x);
    hala_tensor_backward(y, NULL, false);

    double sig = 1.0 / (1.0 + exp(-xv));
    double expected_grad = sig * (1.0 - sig);

    ASSERT_TRUE(x->grad != NULL, "x has grad");
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), expected_grad, 1e-8,
                "sigmoid grad matches analytic");

    /* Also check against numerical gradient */
    double num_grad = numerical_grad_scalar(hala_tensor_sigmoid, xv, 1e-5);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), num_grad, 1e-5,
                "sigmoid grad matches numerical");

    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: Tanh backward                                                */
/* ================================================================== */

static void test_tanh_backward(void) {
    printf("== test_tanh_backward ==\n");

    double xv = 0.7;
    HalaTensor* x = hala_tensor_scalar(xv, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_tanh_act(x);
    hala_tensor_backward(y, NULL, false);

    double th = tanh(xv);
    double expected_grad = 1.0 - th * th;

    ASSERT_TRUE(x->grad != NULL, "x has grad");
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), expected_grad, 1e-8,
                "tanh grad matches analytic");

    double num_grad = numerical_grad_scalar(hala_tensor_tanh_act, xv, 1e-5);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), num_grad, 1e-5,
                "tanh grad matches numerical");

    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: ReLU backward                                                */
/* ================================================================== */

static void test_relu_backward(void) {
    printf("== test_relu_backward ==\n");

    int64_t shape[] = {4};
    double xd[] = {-1.0, 0.5, -0.3, 2.0};

    HalaTensor* x = hala_tensor_from_data(xd, 1, shape, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_relu(x);
    HalaTensor* loss = hala_tensor_sum(y, -1, false);
    hala_tensor_backward(loss, NULL, false);

    /* relu grad: 0 where x<=0, 1 where x>0 */
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), 0.0, 1e-10, "relu grad[-1]=0");
    ASSERT_NEAR(hala_array_get_f64(x->grad, 1), 1.0, 1e-10, "relu grad[0.5]=1");
    ASSERT_NEAR(hala_array_get_f64(x->grad, 2), 0.0, 1e-10, "relu grad[-0.3]=0");
    ASSERT_NEAR(hala_array_get_f64(x->grad, 3), 1.0, 1e-10, "relu grad[2]=1");

    hala_tensor_decref(loss);
    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: Exp backward                                                 */
/* ================================================================== */

static void test_exp_backward(void) {
    printf("== test_exp_backward ==\n");

    double xv = 1.5;
    HalaTensor* x = hala_tensor_scalar(xv, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_exp(x);
    hala_tensor_backward(y, NULL, false);

    double expected = exp(xv);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), expected, 1e-8,
                "exp grad = exp(x)");

    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: Log backward                                                 */
/* ================================================================== */

static void test_log_backward(void) {
    printf("== test_log_backward ==\n");

    double xv = 2.0;
    HalaTensor* x = hala_tensor_scalar(xv, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_log(x);
    hala_tensor_backward(y, NULL, false);

    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), 1.0 / xv, 1e-8,
                "log grad = 1/x");

    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: Pow backward                                                 */
/* ================================================================== */

static void test_pow_backward(void) {
    printf("== test_pow_backward ==\n");

    double xv = 3.0;
    double exponent = 2.5;
    HalaTensor* x = hala_tensor_scalar(xv, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_pow_scalar(x, exponent);
    hala_tensor_backward(y, NULL, false);

    double expected = exponent * pow(xv, exponent - 1.0);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), expected, 1e-6,
                "pow grad = exp * x^(exp-1)");

    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: Chain rule (composition)                                     */
/* ================================================================== */

static void test_chain_rule(void) {
    printf("== test_chain_rule ==\n");

    /* f(x) = sigmoid(x^2), df/dx = sigmoid'(x^2) * 2x */
    double xv = 1.0;
    HalaTensor* x = hala_tensor_scalar(xv, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* x2 = hala_tensor_mul(x, x);
    HalaTensor* y = hala_tensor_sigmoid(x2);
    hala_tensor_backward(y, NULL, false);

    double x2v = xv * xv;
    double sig = 1.0 / (1.0 + exp(-x2v));
    double expected = sig * (1.0 - sig) * 2.0 * xv;

    ASSERT_TRUE(x->grad != NULL, "x has grad");
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), expected, 1e-7,
                "chain rule: sigmoid(x^2)");

    hala_tensor_decref(y);
    hala_tensor_decref(x2);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: No-grad context                                              */
/* ================================================================== */

static void test_no_grad(void) {
    printf("== test_no_grad ==\n");

    HalaTensor* x = hala_tensor_scalar(2.0, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    hala_no_grad_begin();
    HalaTensor* y = hala_tensor_mul(x, x);
    hala_no_grad_end();

    ASSERT_TRUE(y->grad_fn == NULL, "no grad_fn in no_grad context");
    ASSERT_TRUE(!y->requires_grad, "no requires_grad in no_grad context");

    /* Also test the new API */
    hala_tensor_no_grad_begin();
    ASSERT_TRUE(!hala_tensor_is_grad_enabled(), "grad disabled via new API");
    ASSERT_TRUE(hala_no_grad_active(), "legacy API also sees disabled");
    hala_tensor_no_grad_end();

    ASSERT_TRUE(hala_tensor_is_grad_enabled(), "grad re-enabled");

    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: Detach                                                       */
/* ================================================================== */

static void test_detach(void) {
    printf("== test_detach ==\n");

    HalaTensor* x = hala_tensor_scalar(3.0, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_mul(x, x);
    HalaTensor* d = hala_tensor_detach(y);

    ASSERT_TRUE(d->is_leaf, "detached is leaf");
    ASSERT_TRUE(!d->requires_grad, "detached has no requires_grad");
    ASSERT_TRUE(d->grad_fn == NULL, "detached has no grad_fn");
    ASSERT_NEAR(hala_array_get_f64(d->data, 0), 9.0, 1e-10, "detached value=9");

    hala_tensor_decref(d);
    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: Zero grad                                                    */
/* ================================================================== */

static void test_zero_grad(void) {
    printf("== test_zero_grad ==\n");

    HalaTensor* x = hala_tensor_scalar(2.0, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    /* First backward */
    HalaTensor* y1 = hala_tensor_mul(x, x);
    hala_tensor_backward(y1, NULL, false);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), 4.0, 1e-10, "first grad=4");

    /* Zero grad and do another backward */
    hala_tensor_zero_grad(x);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), 0.0, 1e-10, "zeroed grad=0");

    HalaTensor* y2 = hala_tensor_exp(x);
    hala_tensor_backward(y2, NULL, false);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), exp(2.0), 1e-8,
                "second grad=exp(2)");

    hala_tensor_decref(y2);
    hala_tensor_decref(y1);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Test: GELU backward (numerical check)                              */
/* ================================================================== */

static void test_gelu_backward(void) {
    printf("== test_gelu_backward ==\n");

    double xv = 0.8;
    HalaTensor* x = hala_tensor_scalar(xv, HALA_F64);
    hala_tensor_requires_grad_(x, true);

    HalaTensor* y = hala_tensor_gelu(x);
    hala_tensor_backward(y, NULL, false);

    double num_grad = numerical_grad_scalar(hala_tensor_gelu, xv, 1e-5);
    ASSERT_NEAR(hala_array_get_f64(x->grad, 0), num_grad, 1e-4,
                "gelu grad matches numerical");

    hala_tensor_decref(y);
    hala_tensor_decref(x);
    printf("\n");
}

/* ================================================================== */
/*  Main                                                               */
/* ================================================================== */

int main(void) {
    printf("=== HaLa Autograd Test Suite ===\n\n");

    hala_init();

    test_tensor_creation();
    test_add_backward();
    test_mul_backward();
    test_matmul_backward();
    test_sigmoid_backward();
    test_tanh_backward();
    test_relu_backward();
    test_exp_backward();
    test_log_backward();
    test_pow_backward();
    test_chain_rule();
    test_no_grad();
    test_detach();
    test_zero_grad();
    test_gelu_backward();

    printf("=== Results: %d/%d passed, %d failed ===\n",
           g_tests_passed, g_tests_run, g_tests_failed);

    return g_tests_failed > 0 ? 1 : 0;
}
