// tests/test_expr.cpp - Tests for hola::expr (Parameter, Expression, DependencyGraph)
#include "test_framework.h"
#include "hola/expr/parameter.h"
#include "hola/expr/expression.h"
#include "hola/expr/dependency.h"
#include <cmath>

using namespace hola;
using namespace hola::expr;

// ---- Parameter tests ----

TEST(Expr_Parameter_CreateAndGetValue) {
    Parameter p("opacity", f64(0.75));
    ASSERT_EQ(p.name(), "opacity");
    ASSERT_EQ(p.type(), ParamType::Double);
    ASSERT_NEAR(p.get_f64(), 0.75, 1e-9);
    return true;
}

TEST(Expr_Parameter_SetValue) {
    Parameter p("enabled", true);
    ASSERT_TRUE(p.get_bool() == true);
    p.set_value(false);
    ASSERT_TRUE(p.get_bool() == false);
    return true;
}

TEST(Expr_Parameter_TypedGetters) {
    Parameter pi("count", i32(42));
    ASSERT_EQ(pi.get_i32(), 42);
    ASSERT_NEAR(pi.get_f64(), 42.0, 1e-9);

    Parameter ps("label", std::string("hello"));
    ASSERT_EQ(ps.get_string(), "hello");

    Parameter pf("scale", f32(2.5f));
    ASSERT_NEAR(pf.get_f32(), 2.5f, 1e-6f);
    return true;
}

TEST(Expr_Parameter_RangeConstraints) {
    Parameter p("volume", f64(0.5));
    ASSERT_TRUE(!p.has_range());
    p.set_range(0.0, 1.0);
    ASSERT_TRUE(p.has_range());
    ASSERT_NEAR(p.range_min(), 0.0, 1e-9);
    ASSERT_NEAR(p.range_max(), 1.0, 1e-9);
    return true;
}

TEST(Expr_Parameter_OnChanged) {
    Parameter p("x", f64(0.0));
    bool fired = false;
    f64 received = 0.0;
    p.on_changed.connect([&](const ParamValue& v) {
        fired = true;
        if (auto* d = std::get_if<f64>(&v)) received = *d;
    });
    p.set_value(f64(3.14));
    ASSERT_TRUE(fired);
    ASSERT_NEAR(received, 3.14, 1e-9);
    return true;
}

TEST(Expr_Parameter_ResetToDefault) {
    Parameter p("x", f64(1.0));
    p.set_value(f64(99.0));
    ASSERT_NEAR(p.get_f64(), 99.0, 1e-9);
    p.reset_to_default();
    ASSERT_NEAR(p.get_f64(), 1.0, 1e-9);
    return true;
}

TEST(Expr_Parameter_DisplayName) {
    Parameter p("bg_color", f64(0.0));
    ASSERT_EQ(p.display_name(), "bg_color");
    p.set_display_name("Background Color");
    ASSERT_EQ(p.display_name(), "Background Color");
    return true;
}

// ---- ParameterGroup tests ----

TEST(Expr_ParameterGroup_AddAndFind) {
    ParameterGroup group("transform");
    group.add("x", f64(0.0));
    group.add("y", f64(0.0));
    group.add("rotation", f64(0.0));

    ASSERT_EQ(group.count(), 3);
    ASSERT_EQ(group.name(), "transform");

    auto* px = group.find("x");
    ASSERT_TRUE(px != nullptr);
    ASSERT_EQ(px->name(), "x");

    auto* missing = group.find("z");
    ASSERT_TRUE(missing == nullptr);
    return true;
}

// ---- Expression tests ----

TEST(Expr_Expression_SimpleArithmetic) {
    auto r = Expression::parse("2+3");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 5.0, 1e-9);
    return true;
}

TEST(Expr_Expression_Precedence) {
    auto r = Expression::parse("2+3*4");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 14.0, 1e-9);
    return true;
}

TEST(Expr_Expression_Parentheses) {
    auto r = Expression::parse("(2+3)*4");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 20.0, 1e-9);
    return true;
}

TEST(Expr_Expression_UnaryMinus) {
    auto r = Expression::parse("-5+3");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), -2.0, 1e-9);
    return true;
}

TEST(Expr_Expression_Power) {
    auto r = Expression::parse("2^10");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1024.0, 1e-9);
    return true;
}

TEST(Expr_Expression_SinFunction) {
    auto r = Expression::parse("sin(3.14159265358979/2)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-6);
    return true;
}

TEST(Expr_Expression_Variables) {
    auto r = Expression::parse("x*2");
    ASSERT_TRUE(r.ok());
    r.value().set_variable("x", 5.0);
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 10.0, 1e-9);
    return true;
}

TEST(Expr_Expression_NestedSqrt) {
    auto r = Expression::parse("sqrt(x^2+y^2)");
    ASSERT_TRUE(r.ok());
    r.value().set_variable("x", 3.0);
    r.value().set_variable("y", 4.0);
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 5.0, 1e-9);
    return true;
}

TEST(Expr_Expression_ClampFunction) {
    auto r = Expression::parse("clamp(x, 0, 1)");
    ASSERT_TRUE(r.ok());
    r.value().set_variable("x", 2.5);
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);

    r.value().set_variable("x", -0.5);
    val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

TEST(Expr_Expression_InvalidExpression) {
    auto r = Expression::parse("2++3");
    // Should either fail to parse or fail to evaluate
    if (r.ok()) {
        auto val = r.value().evaluate();
        // If it parsed, it might still be valid (unary +), so just check it doesn't crash
    }
    // Empty expression should fail
    auto r2 = Expression::parse("");
    ASSERT_TRUE(!r2.ok());
    return true;
}

TEST(Expr_Expression_UsesVariable) {
    auto r = Expression::parse("x*2 + y");
    ASSERT_TRUE(r.ok());
    ASSERT_TRUE(r.value().uses_variable("x"));
    ASSERT_TRUE(r.value().uses_variable("y"));
    ASSERT_TRUE(!r.value().uses_variable("z"));
    return true;
}

TEST(Expr_Expression_VariablesList) {
    auto r = Expression::parse("sin(x) + y*z");
    ASSERT_TRUE(r.ok());
    auto vars = r.value().variables();
    ASSERT_EQ(static_cast<i32>(vars.size()), 3);
    // sorted: x, y, z
    ASSERT_EQ(vars[0], "x");
    ASSERT_EQ(vars[1], "y");
    ASSERT_EQ(vars[2], "z");
    return true;
}

TEST(Expr_Expression_Modulo) {
    auto r = Expression::parse("7%3");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(Expr_Expression_MultipleBuiltins) {
    // floor, ceil, round, abs, log, exp
    auto r1 = Expression::parse("floor(3.7)");
    ASSERT_TRUE(r1.ok());
    ASSERT_NEAR(r1.value().evaluate().value(), 3.0, 1e-9);

    auto r2 = Expression::parse("ceil(3.2)");
    ASSERT_TRUE(r2.ok());
    ASSERT_NEAR(r2.value().evaluate().value(), 4.0, 1e-9);

    auto r3 = Expression::parse("abs(-5)");
    ASSERT_TRUE(r3.ok());
    ASSERT_NEAR(r3.value().evaluate().value(), 5.0, 1e-9);

    auto r4 = Expression::parse("round(3.5)");
    ASSERT_TRUE(r4.ok());
    ASSERT_NEAR(r4.value().evaluate().value(), 4.0, 1e-9);
    return true;
}

// ---- ExpressionContext tests ----

TEST(Expr_ExpressionContext_BindTo) {
    ExpressionContext ctx;
    ctx.time = 1.5;
    ctx.frame = 36.0;
    ctx.fps = 24.0;
    ctx.duration = 10.0;
    ctx.value = 0.5;
    ctx.speed = 2.0;

    auto r = Expression::parse("time * fps + frame");
    ASSERT_TRUE(r.ok());
    ctx.bind_to(r.value());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    // 1.5 * 24.0 + 36.0 = 36.0 + 36.0 = 72.0
    ASSERT_NEAR(val.value(), 72.0, 1e-9);
    return true;
}

// ---- DependencyGraph tests ----

TEST(Expr_DependencyGraph_AddNodesAndEdges) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");
    ASSERT_EQ(g.node_count(), 3);

    // B depends on A, C depends on B
    auto r1 = g.add_edge(b, a);
    ASSERT_TRUE(r1.ok());
    auto r2 = g.add_edge(c, b);
    ASSERT_TRUE(r2.ok());

    auto deps_b = g.dependencies_of(b);
    ASSERT_EQ(static_cast<i32>(deps_b.size()), 1);
    ASSERT_EQ(deps_b[0], a);
    return true;
}

TEST(Expr_DependencyGraph_EvaluationOrder) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");

    // B depends on A, C depends on B => order: A, B, C
    g.add_edge(b, a);
    g.add_edge(c, b);

    auto order = g.evaluation_order();
    ASSERT_TRUE(order.ok());
    ASSERT_EQ(static_cast<i32>(order.value().size()), 3);
    ASSERT_EQ(order.value()[0], a);
    ASSERT_EQ(order.value()[1], b);
    ASSERT_EQ(order.value()[2], c);
    return true;
}

TEST(Expr_DependencyGraph_CycleDetection) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");

    auto r1 = g.add_edge(b, a); // B depends on A
    ASSERT_TRUE(r1.ok());

    auto r2 = g.add_edge(a, b); // A depends on B => cycle!
    ASSERT_TRUE(!r2.ok());

    // Graph should still be valid (edge was rolled back)
    ASSERT_TRUE(!g.has_cycle());
    return true;
}

TEST(Expr_DependencyGraph_DirtyPropagation) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");
    auto d = g.add_node("D");

    // B depends on A, C depends on A, D depends on B
    g.add_edge(b, a);
    g.add_edge(c, a);
    g.add_edge(d, b);

    g.mark_dirty(a);
    auto dirty = g.dirty_nodes();
    // A, B, C, D should all be dirty (A propagates to B and C, B propagates to D)
    ASSERT_EQ(static_cast<i32>(dirty.size()), 4);

    g.clear_dirty();
    dirty = g.dirty_nodes();
    ASSERT_EQ(static_cast<i32>(dirty.size()), 0);
    return true;
}

TEST(Expr_DependencyGraph_DependentsOf) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");

    g.add_edge(b, a); // B depends on A
    g.add_edge(c, a); // C depends on A

    auto dependents = g.dependents_of(a);
    ASSERT_EQ(static_cast<i32>(dependents.size()), 2);
    return true;
}

TEST(Expr_DependencyGraph_RemoveNode) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");

    g.add_edge(b, a);
    g.add_edge(c, b);

    g.remove_node(b);
    ASSERT_EQ(g.node_count(), 2);

    // C should no longer have dependencies, A should have no dependents
    auto deps_c = g.dependencies_of(c);
    ASSERT_EQ(static_cast<i32>(deps_c.size()), 0);
    auto deps_a = g.dependents_of(a);
    ASSERT_EQ(static_cast<i32>(deps_a.size()), 0);
    return true;
}

TEST(Expr_DependencyGraph_Clear) {
    DependencyGraph g;
    g.add_node("A");
    g.add_node("B");
    ASSERT_EQ(g.node_count(), 2);
    g.clear();
    ASSERT_EQ(g.node_count(), 0);
    return true;
}
