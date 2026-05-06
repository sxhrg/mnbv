/**
 * hala_test.h - Minimal C test framework for HaLa
 */
#ifndef HALA_TEST_H
#define HALA_TEST_H

#include <stdio.h>
#include <math.h>
#include <string.h>

static int g_tests_run = 0;
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define TEST_SUITE_BEGIN(name) \
    printf("\n=== Test Suite: %s ===\n", name);

#define TEST_SUITE_END() \
    printf("\n--- Results: %d/%d passed, %d failed ---\n\n", \
           g_tests_passed, g_tests_run, g_tests_failed);

#define TEST(name) \
    static void test_##name(void); \
    static void run_test_##name(void) { \
        g_tests_run++; \
        printf("  [TEST] %s ... ", #name); \
        test_##name(); \
    } \
    static void test_##name(void)

#define RUN_TEST(name) run_test_##name()

#define ASSERT_TRUE(expr) do { \
    if (!(expr)) { \
        printf("FAIL\n    %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        g_tests_failed++; return; \
    } \
} while(0)

#define ASSERT_FALSE(expr) ASSERT_TRUE(!(expr))

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("FAIL\n    %s:%d: %s != %s\n", __FILE__, __LINE__, #a, #b); \
        g_tests_failed++; return; \
    } \
} while(0)

#define ASSERT_EQ_I64(a, b) do { \
    int64_t _a = (a), _b = (b); \
    if (_a != _b) { \
        printf("FAIL\n    %s:%d: %lld != %lld\n", __FILE__, __LINE__, \
               (long long)_a, (long long)_b); \
        g_tests_failed++; return; \
    } \
} while(0)

#define ASSERT_NEAR(a, b, tol) do { \
    double _a = (a), _b = (b), _t = (tol); \
    if (fabs(_a - _b) > _t) { \
        printf("FAIL\n    %s:%d: |%.15g - %.15g| = %.15g > %.15g\n", \
               __FILE__, __LINE__, _a, _b, fabs(_a - _b), _t); \
        g_tests_failed++; return; \
    } \
} while(0)

#define ASSERT_NOT_NULL(ptr) do { \
    if ((ptr) == NULL) { \
        printf("FAIL\n    %s:%d: %s is NULL\n", __FILE__, __LINE__, #ptr); \
        g_tests_failed++; return; \
    } \
} while(0)

#define PASS() do { printf("OK\n"); g_tests_passed++; } while(0)

#endif /* HALA_TEST_H */
