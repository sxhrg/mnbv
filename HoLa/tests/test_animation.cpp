// tests/test_animation.cpp
#include "test_framework.h"
#include "hola/animation/expression_engine.h"

using namespace hola;

// --- ExprLexer tests ---

TEST(lexer_simple_arithmetic) {
    ExprLexer lexer("1 + 2");
    auto tokens = lexer.tokenize();
    ASSERT_EQ(tokens.size(), 4u);
    ASSERT_EQ(tokens[0].type, TokenType::Number);
    ASSERT_EQ(tokens[1].type, TokenType::Operator);
    ASSERT_EQ(tokens[2].type, TokenType::Number);
    ASSERT_EQ(tokens[3].type, TokenType::EndOfInput);
    return true;
}

TEST(lexer_function_call) {
    ExprLexer lexer("sin(x)");
    auto tokens = lexer.tokenize();
    ASSERT_EQ(tokens.size(), 5u);
    ASSERT_EQ(tokens[0].type, TokenType::Identifier);
    ASSERT_EQ(tokens[1].type, TokenType::LeftParen);
    ASSERT_EQ(tokens[2].type, TokenType::Identifier);
    ASSERT_EQ(tokens[3].type, TokenType::RightParen);
    ASSERT_EQ(tokens[4].type, TokenType::EndOfInput);
    return true;
}

// --- ExprParser + ExprEvaluator tests ---

TEST(eval_addition) {
    ExprLexer lexer("2 + 3");
    auto tokens = lexer.tokenize();
    ExprParser parser(tokens);
    auto ast = parser.parse();

    ExprBuiltins builtins;
    ExprEvaluator evaluator(builtins);
    ExprContext ctx;
    ExprValue result = evaluator.evaluate(ast, ctx);
    ASSERT_NEAR(std::get<f64>(result), 5.0, 1e-9);
    return true;
}

TEST(eval_precedence) {
    ExprLexer lexer("2 * 3 + 1");
    auto tokens = lexer.tokenize();
    ExprParser parser(tokens);
    auto ast = parser.parse();

    ExprBuiltins builtins;
    ExprEvaluator evaluator(builtins);
    ExprContext ctx;
    ExprValue result = evaluator.evaluate(ast, ctx);
    ASSERT_NEAR(std::get<f64>(result), 7.0, 1e-9);
    return true;
}

TEST(eval_power) {
    ExprLexer lexer("2 ** 3");
    auto tokens = lexer.tokenize();
    ExprParser parser(tokens);
    auto ast = parser.parse();

    ExprBuiltins builtins;
    ExprEvaluator evaluator(builtins);
    ExprContext ctx;
    ExprValue result = evaluator.evaluate(ast, ctx);
    ASSERT_NEAR(std::get<f64>(result), 8.0, 1e-9);
    return true;
}

// --- Expression class tests ---

TEST(expression_compile_valid) {
    Expression expr;
    bool ok = expr.compile("1 + 1");
    ASSERT_TRUE(ok);
    ASSERT_TRUE(expr.is_valid());

    ExprContext ctx;
    ExprValue result = expr.evaluate(ctx);
    ASSERT_NEAR(std::get<f64>(result), 2.0, 1e-9);
    return true;
}

TEST(expression_sin_zero) {
    Expression expr;
    expr.compile("sin(0)");
    ASSERT_TRUE(expr.is_valid());

    ExprContext ctx;
    ExprValue result = expr.evaluate(ctx);
    ASSERT_NEAR(std::get<f64>(result), 0.0, 1e-9);
    return true;
}

TEST(expression_compile_error) {
    Expression expr;
    bool ok = expr.compile("1 + + +");
    ASSERT_TRUE(!ok);
    ASSERT_TRUE(!expr.is_valid());
    return true;
}

// --- ExprContext tests ---

TEST(context_variables) {
    ExprContext ctx;
    ASSERT_TRUE(!ctx.has_variable("x"));

    ctx.set_variable("x", ExprValue{42.0});
    ASSERT_TRUE(ctx.has_variable("x"));

    ExprValue val = ctx.get_variable("x");
    ASSERT_NEAR(std::get<f64>(val), 42.0, 1e-9);
    return true;
}

// --- ExprBuiltins tests ---

TEST(builtins_has_function) {
    ExprBuiltins builtins;
    ASSERT_TRUE(builtins.has_function("sin"));
    ASSERT_TRUE(!builtins.has_function("nonexistent"));
    return true;
}

// --- Expression with variables ---

TEST(expression_with_variable) {
    Expression expr;
    expr.compile("x * 2");
    ASSERT_TRUE(expr.is_valid());

    ExprContext ctx;
    ctx.set_variable("x", ExprValue{5.0});
    ExprValue result = expr.evaluate(ctx);
    ASSERT_NEAR(std::get<f64>(result), 10.0, 1e-9);
    return true;
}

TEST(expression_seed_random_makes_random_repeatable) {
    Expression expr;
    expr.compile("seedRandom(123) + random(0, 1) + random(0, 1)");
    ASSERT_TRUE(expr.is_valid());

    ExprContext ctx;
    ExprValue first = expr.evaluate(ctx);
    ExprValue second = expr.evaluate(ctx);
    ASSERT_NEAR(std::get<f64>(first), std::get<f64>(second), 1e-12);
    ASSERT_TRUE(std::get<f64>(first) >= 0.0);
    ASSERT_TRUE(std::get<f64>(first) <= 2.0);
    return true;
}

TEST(expression_seed_random_makes_gaussian_repeatable) {
    Expression expr;
    expr.compile("seedRandom(77) + gaussRandom(2, 0.5)");
    ASSERT_TRUE(expr.is_valid());

    ExprContext ctx;
    ExprValue first = expr.evaluate(ctx);
    ExprValue second = expr.evaluate(ctx);
    ASSERT_NEAR(std::get<f64>(first), std::get<f64>(second), 1e-12);
    return true;
}

TEST(expression_vector_builtins_use_shared_numeric_kernel_contracts) {
    Expression length_expr;
    length_expr.compile("length(3, 4)");
    ASSERT_TRUE(length_expr.is_valid());

    Expression dot_expr;
    dot_expr.compile("dot(1, 2, 3, 4)");
    ASSERT_TRUE(dot_expr.is_valid());

    Expression normalize_expr;
    normalize_expr.compile("normalize(3, 4)");
    ASSERT_TRUE(normalize_expr.is_valid());

    ExprContext ctx;
    ASSERT_NEAR(std::get<f64>(length_expr.evaluate(ctx)), 5.0, 1e-12);
    ASSERT_NEAR(std::get<f64>(dot_expr.evaluate(ctx)), 11.0, 1e-12);
    ASSERT_NEAR(std::get<f64>(normalize_expr.evaluate(ctx)), 0.6, 1e-12);
    return true;
}

TEST(expression_vector_builtins_cover_zero_length_and_distance_edges) {
    Expression normalize_expr;
    normalize_expr.compile("normalize(0, 0)");
    ASSERT_TRUE(normalize_expr.is_valid());

    Expression distance_expr;
    distance_expr.compile("distance(0, 0, 3, 4)");
    ASSERT_TRUE(distance_expr.is_valid());

    ExprContext ctx;
    ASSERT_NEAR(std::get<f64>(normalize_expr.evaluate(ctx)), 0.0, 1e-12);
    ASSERT_NEAR(std::get<f64>(distance_expr.evaluate(ctx)), 5.0, 1e-12);
    return true;
}

TEST(expression_vector_dot_rejects_invalid_arity) {
    Expression expr;
    expr.compile("dot(1, 2, 3)");
    ASSERT_TRUE(expr.is_valid());

    ExprContext ctx;
    bool threw = false;
    try {
        (void)expr.evaluate(ctx);
    } catch (const std::runtime_error&) {
        threw = true;
    }

    ASSERT_TRUE(threw);
    return true;
}

TEST(expression_distance_two_args_uses_scalar_absolute_difference) {
    Expression expr;
    expr.compile("distance(7, 2)");
    ASSERT_TRUE(expr.is_valid());

    ExprContext ctx;
    ASSERT_NEAR(std::get<f64>(expr.evaluate(ctx)), 5.0, 1e-12);
    return true;
}

// --- Dependency tracking ---

TEST(expression_depends_on) {
    Expression expr;
    expr.compile("node1.opacity + 1");
    ASSERT_TRUE(expr.is_valid());

    auto deps = expr.depends_on();
    ASSERT_EQ(deps.size(), 1u);
    ASSERT_EQ(deps[0].first, "node1");
    ASSERT_EQ(deps[0].second, "opacity");
    return true;
}

// --- ExpressionManager tests ---

TEST(manager_add_find_remove) {
    ExpressionManager mgr;

    ExpressionLink link;
    link.target_node_id = "node1";
    link.target_property = "opacity";
    link.expression.compile("1 + 1");
    link.enabled = true;
    mgr.add_link(std::move(link));

    auto* found = mgr.find_link("node1", "opacity");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->target_node_id, "node1");

    ASSERT_TRUE(mgr.find_link("node1", "scale") == nullptr);

    mgr.remove_link("node1", "opacity");
    ASSERT_TRUE(mgr.find_link("node1", "opacity") == nullptr);
    return true;
}

TEST(manager_no_cycles) {
    ExpressionManager mgr;

    ExpressionLink link1;
    link1.target_node_id = "nodeB";
    link1.target_property = "opacity";
    link1.expression.compile("nodeA.opacity * 2");
    link1.enabled = true;
    mgr.add_link(std::move(link1));

    ExpressionLink link2;
    link2.target_node_id = "nodeC";
    link2.target_property = "opacity";
    link2.expression.compile("nodeB.opacity + 1");
    link2.enabled = true;
    mgr.add_link(std::move(link2));

    ASSERT_TRUE(!mgr.detect_cycles());
    return true;
}
