/**
 * symbolic_examples.c - Usage examples for HaLa symbolic computation system
 *
 * Demonstrates the major features of the extended symbolic system.
 */

#include "hala_symbolic.h"
#include <stdio.h>
#include <stdlib.h>

/* ═══════════════════════════════════════════════════════════════════
 * Example 1: Basic differentiation and simplification
 * ═══════════════════════════════════════════════════════════════════ */
void example_differentiation(void) {
    printf("\n=== Example 1: Differentiation ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Parse expression: x^3 + 2*x^2 - 5*x + 3
    HalaSymParseResult parse = hala_sym_parse(ctx, "x^3 + 2*x^2 - 5*x + 3");
    if (parse.error_count > 0) {
        printf("Parse error!\n");
        hala_sym_context_destroy(ctx);
        return;
    }

    HalaSymExpr* expr = parse.expr;
    char buf[256];

    // Print original
    hala_sym_to_string(ctx, expr, buf, sizeof(buf));
    printf("f(x) = %s\n", buf);

    // First derivative
    HalaSymExpr* deriv1 = hala_sym_diff(ctx, expr, "x");
    hala_sym_to_string(ctx, deriv1, buf, sizeof(buf));
    printf("f'(x) = %s\n", buf);

    // Second derivative
    HalaSymExpr* deriv2 = hala_sym_diff(ctx, deriv1, "x");
    hala_sym_to_string(ctx, deriv2, buf, sizeof(buf));
    printf("f''(x) = %s\n", buf);

    // Simplify
    HalaSymExpr* simplified = hala_sym_simplify(ctx, deriv2);
    hala_sym_to_string(ctx, simplified, buf, sizeof(buf));
    printf("f''(x) simplified = %s\n", buf);

    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 2: Integration
 * ═══════════════════════════════════════════════════════════════════ */
void example_integration(void) {
    printf("\n=== Example 2: Integration ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Integrate: ∫ x*sin(x) dx
    HalaSymParseResult parse = hala_sym_parse(ctx, "x * sin(x)");
    HalaSymExpr* expr = parse.expr;

    char buf[256];
    hala_sym_to_string(ctx, expr, buf, sizeof(buf));
    printf("Integrand: %s\n", buf);

    HalaIntegrateResult result = hala_sym_integrate(ctx, expr, "x");

    if (result.status == HALA_INTEGRATE_SUCCESS) {
        hala_sym_to_string(ctx, result.result, buf, sizeof(buf));
        printf("∫ %s dx = %s + C\n", "x*sin(x)", buf);
        printf("Method used: %s\n", result.method);
        printf("Steps: %u\n", result.steps);
    } else {
        printf("Integration failed: status %d\n", result.status);
    }

    hala_sym_integrate_result_free(ctx, &result);
    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 3: Equation solving
 * ═══════════════════════════════════════════════════════════════════ */
void example_solving(void) {
    printf("\n=== Example 3: Equation Solving ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Solve: x^2 - 5*x + 6 = 0
    HalaSymParseResult parse = hala_sym_parse(ctx, "x^2 - 5*x + 6 == 0");
    HalaSymExpr* equation = parse.expr;

    char buf[256];
    hala_sym_to_string(ctx, equation, buf, sizeof(buf));
    printf("Equation: %s\n", buf);

    HalaSolveResult result = hala_sym_solve(ctx, equation, "x");

    if (result.status == HALA_SOLVE_SUCCESS) {
        printf("Solutions (%u found):\n", result.solution_count);
        for (uint32_t i = 0; i < result.solution_count; i++) {
            hala_sym_to_string(ctx, result.solutions[i], buf, sizeof(buf));
            printf("  x_%u = %s\n", i+1, buf);
        }
        printf("Method: %s\n", result.method);
    } else {
        printf("Solving failed: status %d\n", result.status);
    }

    hala_sym_solve_result_free(ctx, &result);
    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 4: Pattern matching and rewriting
 * ═══════════════════════════════════════════════════════════════════ */
void example_pattern_matching(void) {
    printf("\n=== Example 4: Pattern Matching ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Expression: x + 0
    HalaSymExpr* expr = hala_sym_parse(ctx, "x + 0").expr;

    // Pattern: _a + 0
    HalaSymExpr* pattern = hala_sym_parse(ctx, "_a + 0").expr;

    // Match
    HalaMatchResult match = hala_sym_match(ctx, expr, pattern);

    if (match.matched) {
        printf("Pattern matched!\n");
        printf("Bindings:\n");
        for (uint32_t i = 0; i < match.var_count; i++) {
            char buf[256];
            hala_sym_to_string(ctx, match.var_values[i], buf, sizeof(buf));
            printf("  %s = %s\n", match.var_names[i], buf);
        }
    }

    // Create rewrite rule: _x + 0 → _x
    HalaRewriteRule* rule = hala_sym_rule_create(ctx,
        hala_sym_parse(ctx, "_x + 0").expr,
        hala_sym_parse(ctx, "_x").expr);

    // Apply rule
    HalaSymExpr* rewritten = hala_sym_rewrite_once(ctx, expr, rule);

    char buf[256];
    hala_sym_to_string(ctx, rewritten, buf, sizeof(buf));
    printf("After rewrite: %s\n", buf);

    hala_sym_match_result_free(ctx, &match);
    hala_sym_rule_destroy(ctx, rule);
    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 5: Limits and series expansion
 * ═══════════════════════════════════════════════════════════════════ */
void example_limits_series(void) {
    printf("\n=== Example 5: Limits and Series ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Limit: lim(x→0) sin(x)/x
    HalaSymExpr* expr = hala_sym_parse(ctx, "sin(x) / x").expr;
    HalaSymExpr* point = hala_sym_integer(ctx, 0);

    HalaSymExpr* limit = hala_sym_limit_at(ctx, expr, "x", point);

    char buf[256];
    if (limit) {
        hala_sym_to_string(ctx, limit, buf, sizeof(buf));
        printf("lim(x→0) sin(x)/x = %s\n", buf);
    }

    // Taylor series: sin(x) around x=0
    HalaSymExpr* sin_x = hala_sym_sin(ctx, hala_sym_symbol(ctx, "x"));
    HalaSymExpr* series = hala_sym_series(ctx, sin_x, "x", point, 6);

    if (series) {
        hala_sym_to_string(ctx, series, buf, sizeof(buf));
        printf("sin(x) ≈ %s\n", buf);
    }

    // Sum: Σ(i=1 to n) i = n(n+1)/2
    HalaSymExpr* sum = hala_sym_sum(ctx,
        hala_sym_symbol(ctx, "i"),
        "i",
        hala_sym_integer(ctx, 1),
        hala_sym_symbol(ctx, "n"));

    if (sum) {
        hala_sym_to_string(ctx, sum, buf, sizeof(buf));
        printf("Σ(i=1 to n) i = %s\n", buf);
    }

    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 6: Matrix operations
 * ═══════════════════════════════════════════════════════════════════ */
void example_matrix(void) {
    printf("\n=== Example 6: Matrix Operations ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Create 2x2 symbolic matrix: [[a, b], [c, d]]
    HalaSymExpr* entries[] = {
        hala_sym_symbol(ctx, "a"), hala_sym_symbol(ctx, "b"),
        hala_sym_symbol(ctx, "c"), hala_sym_symbol(ctx, "d")
    };
    HalaSymExpr* matrix = hala_sym_matrix(ctx, entries, 2, 2);

    // Compute determinant
    HalaSymExpr* det = hala_sym_matrix_det(ctx, matrix);

    char buf[256];
    hala_sym_to_string(ctx, det, buf, sizeof(buf));
    printf("det([[a,b],[c,d]]) = %s\n", buf);

    // Compute trace
    HalaSymExpr* trace = hala_sym_matrix_trace(ctx, matrix);
    hala_sym_to_string(ctx, trace, buf, sizeof(buf));
    printf("trace([[a,b],[c,d]]) = %s\n", buf);

    // Compute inverse (symbolically)
    HalaSymExpr* inv = hala_sym_matrix_inv(ctx, matrix);
    if (inv) {
        printf("Inverse computed successfully\n");
    }

    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 7: Assumptions and domain-aware simplification
 * ═══════════════════════════════════════════════════════════════════ */
void example_assumptions(void) {
    printf("\n=== Example 7: Assumptions ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Expression: sqrt(x^2)
    HalaSymExpr* expr = hala_sym_parse(ctx, "sqrt(x^2)").expr;

    char buf[256];

    // Without assumptions
    HalaSymExpr* simp1 = hala_sym_simplify(ctx, expr);
    hala_sym_to_string(ctx, simp1, buf, sizeof(buf));
    printf("sqrt(x^2) = %s (no assumptions)\n", buf);

    // With assumption: x is positive
    hala_sym_assume(ctx, "x", HALA_ASSUME_REAL | HALA_ASSUME_POSITIVE);

    HalaSymExpr* simp2 = hala_sym_simplify_assume(ctx, expr);
    hala_sym_to_string(ctx, simp2, buf, sizeof(buf));
    printf("sqrt(x^2) = %s (x > 0)\n", buf);

    // Query assumptions
    bool is_positive = hala_sym_is_positive(ctx, hala_sym_symbol(ctx, "x"));
    printf("Is x positive? %s\n", is_positive ? "yes" : "no");

    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 8: Code generation
 * ═══════════════════════════════════════════════════════════════════ */
void example_codegen(void) {
    printf("\n=== Example 8: Code Generation ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Expression: x^2 + y^2
    HalaSymExpr* expr = hala_sym_parse(ctx, "x^2 + y^2").expr;

    // Generate C function
    HalaCodegenOptions opts = {
        .target = HALA_CODEGEN_C,
        .optimize = true,
        .function_name = "compute_sum_of_squares",
        .add_comments = true
    };

    const char* vars[] = {"x", "y"};
    char code[2048];

    int len = hala_sym_codegen_function(ctx, expr, vars, 2, &opts, code, sizeof(code));

    if (len > 0) {
        printf("Generated C code:\n%s\n", code);
    }

    // Generate LaTeX
    char latex[256];
    hala_sym_to_latex(ctx, expr, latex, sizeof(latex));
    printf("LaTeX: %s\n", latex);

    // JIT compile and evaluate
    HalaCompiledFunc* func = hala_sym_compile(ctx, expr, vars, 2);
    if (func) {
        double inputs[] = {3.0, 4.0};
        double result = hala_sym_compiled_eval(func, inputs, 2);
        printf("Compiled evaluation: f(3, 4) = %.2f\n", result);
        hala_sym_compiled_destroy(ctx, func);
    }

    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Example 9: Complete workflow - finding critical points
 * ═══════════════════════════════════════════════════════════════════ */
void example_complete_workflow(void) {
    printf("\n=== Example 9: Complete Workflow - Critical Points ===\n");

    HalaSymContext* ctx = hala_sym_context_create();

    // Function: f(x) = x^3 - 3*x^2 + 2*x
    HalaSymExpr* f = hala_sym_parse(ctx, "x^3 - 3*x^2 + 2*x").expr;

    char buf[256];
    hala_sym_to_string(ctx, f, buf, sizeof(buf));
    printf("Function: f(x) = %s\n", buf);

    // Step 1: Find first derivative
    HalaSymExpr* f_prime = hala_sym_diff(ctx, f, "x");
    hala_sym_to_string(ctx, f_prime, buf, sizeof(buf));
    printf("f'(x) = %s\n", buf);

    // Step 2: Simplify
    f_prime = hala_sym_simplify(ctx, f_prime);
    hala_sym_to_string(ctx, f_prime, buf, sizeof(buf));
    printf("f'(x) simplified = %s\n", buf);

    // Step 3: Solve f'(x) = 0 for critical points
    HalaSymExpr* eq = hala_sym_make2(ctx, HALA_SYM_EQ, f_prime,
                                      hala_sym_integer(ctx, 0));
    HalaSolveResult solve = hala_sym_solve(ctx, eq, "x");

    printf("Critical points:\n");
    for (uint32_t i = 0; i < solve.solution_count; i++) {
        hala_sym_to_string(ctx, solve.solutions[i], buf, sizeof(buf));
        printf("  x_%u = %s\n", i+1, buf);
    }

    // Step 4: Find second derivative for classification
    HalaSymExpr* f_double_prime = hala_sym_diff(ctx, f_prime, "x");
    hala_sym_to_string(ctx, f_double_prime, buf, sizeof(buf));
    printf("f''(x) = %s\n", buf);

    // Step 5: Evaluate second derivative at critical points
    printf("Classification:\n");
    for (uint32_t i = 0; i < solve.solution_count; i++) {
        HalaSymExpr* subst = hala_sym_substitute(ctx, f_double_prime, "x",
                                                  solve.solutions[i]);
        HalaSymExpr* value = hala_sym_simplify(ctx, subst);

        hala_sym_to_string(ctx, solve.solutions[i], buf, sizeof(buf));
        printf("  At x = %s: ", buf);

        if (hala_sym_is_positive(ctx, value)) {
            printf("local minimum\n");
        } else if (hala_sym_is_negative(ctx, value)) {
            printf("local maximum\n");
        } else {
            printf("inflection point\n");
        }
    }

    hala_sym_solve_result_free(ctx, &solve);
    hala_sym_context_destroy(ctx);
}

/* ═══════════════════════════════════════════════════════════════════
 * Main
 * ═══════════════════════════════════════════════════════════════════ */
int main(void) {
    printf("HaLa Symbolic Computation System - Examples\n");
    printf("============================================\n");

    // Initialize library
    if (!hala_symbolic_init()) {
        fprintf(stderr, "Failed to initialize symbolic library\n");
        return 1;
    }

    // Run examples
    example_differentiation();
    example_integration();
    example_solving();
    example_pattern_matching();
    example_limits_series();
    example_matrix();
    example_assumptions();
    example_codegen();
    example_complete_workflow();

    // Shutdown
    hala_symbolic_shutdown();

    printf("\n=== All examples completed ===\n");
    return 0;
}
