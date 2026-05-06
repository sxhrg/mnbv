// tests/test_expr_deep.cpp - Deep tests for hola::expr enhancements
#include "test_framework.h"
#include "hola/expr/parameter.h"
#include "hola/expr/expression.h"
#include "hola/expr/dependency.h"
#include "hola/expr/runtime.h"
#include <cmath>

using namespace hola;
using namespace hola::expr;

// ---- 1. Ternary operator tests ----

TEST(ExprDeep_Ternary_Basic) {
    auto r = Expression::parse("1 > 0 ? 10 : 20");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 10.0, 1e-9);
    return true;
}

TEST(ExprDeep_Ternary_FalseCondition) {
    auto r = Expression::parse("0 > 1 ? 10 : 20");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 20.0, 1e-9);
    return true;
}

TEST(ExprDeep_Ternary_Nested) {
    // nested: (1 > 0) ? ((0 > 1) ? 1 : 2) : 3  => 2
    auto r = Expression::parse("1 > 0 ? (0 > 1 ? 1 : 2) : 3");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 2.0, 1e-9);
    return true;
}

TEST(ExprDeep_Ternary_WithExpression) {
    auto r = Expression::parse("5 == 5 ? 100 + 1 : 0");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 101.0, 1e-9);
    return true;
}

// ---- 2. Comparison operator tests ----

TEST(ExprDeep_Comparison_GreaterThan) {
    auto r = Expression::parse("5 > 3");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Comparison_Equal) {
    auto r = Expression::parse("5 == 5");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Comparison_NotEqual) {
    auto r = Expression::parse("5 != 3");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Comparison_LessThan) {
    auto r = Expression::parse("2 < 7");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Comparison_LessEqual) {
    auto r = Expression::parse("5 <= 5");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Comparison_GreaterEqual) {
    auto r = Expression::parse("5 >= 6");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

TEST(ExprDeep_Comparison_FalseCase) {
    auto r = Expression::parse("3 > 5");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

// ---- 3. Logical operator tests ----

TEST(ExprDeep_Logical_AndTrue) {
    auto r = Expression::parse("1 && 1");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Logical_AndFalse) {
    auto r = Expression::parse("1 && 0");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

TEST(ExprDeep_Logical_OrTrue) {
    auto r = Expression::parse("0 || 1");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Logical_OrFalse) {
    auto r = Expression::parse("0 || 0");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

TEST(ExprDeep_Logical_NotZero) {
    auto r = Expression::parse("!0");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Logical_NotOne) {
    auto r = Expression::parse("!1");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

// ---- 4. New built-in function tests ----

TEST(ExprDeep_Func_Sinh) {
    auto r = Expression::parse("sinh(0)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Cosh) {
    auto r = Expression::parse("cosh(0)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 1.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Tanh) {
    auto r = Expression::parse("tanh(0)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Log2) {
    auto r = Expression::parse("log2(8)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 3.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Log10) {
    auto r = Expression::parse("log10(1000)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 3.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Lerp) {
    auto r = Expression::parse("lerp(0, 10, 0.5)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 5.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Smoothstep) {
    auto r = Expression::parse("smoothstep(0, 1, 0.5)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.5, 1e-2);
    return true;
}

TEST(ExprDeep_Func_Sign) {
    auto r1 = Expression::parse("sign(-5)");
    ASSERT_TRUE(r1.ok());
    ASSERT_NEAR(r1.value().evaluate().value(), -1.0, 1e-9);

    auto r2 = Expression::parse("sign(5)");
    ASSERT_TRUE(r2.ok());
    ASSERT_NEAR(r2.value().evaluate().value(), 1.0, 1e-9);

    auto r3 = Expression::parse("sign(0)");
    ASSERT_TRUE(r3.ok());
    ASSERT_NEAR(r3.value().evaluate().value(), 0.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Fract) {
    auto r = Expression::parse("fract(3.7)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 0.7, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Degrees) {
    auto r = Expression::parse("degrees(3.14159265358979)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 180.0, 1e-4);
    return true;
}

TEST(ExprDeep_Func_Radians) {
    auto r = Expression::parse("radians(180)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 3.14159265358979, 1e-6);
    return true;
}

TEST(ExprDeep_Func_Length) {
    auto r = Expression::parse("length(3, 4)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 5.0, 1e-9);
    return true;
}

TEST(ExprDeep_Func_Noise) {
    // noise should return a deterministic value for a given input
    auto r = Expression::parse("noise(42)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    // Just check it returns a finite number
    ASSERT_TRUE(std::isfinite(val.value()));
    return true;
}

TEST(ExprDeep_Func_Random) {
    auto r = Expression::parse("random(7)");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_TRUE(val.value() >= 0.0);
    return true;
}

// ---- 5. Multi-expression and variable assignment tests ----

TEST(ExprDeep_MultiExpr_Assignment) {
    auto r = Expression::parse("a = 5; b = 3; a + b");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 8.0, 1e-9);
    return true;
}

TEST(ExprDeep_MultiExpr_ChainedAssignment) {
    auto r = Expression::parse("x = 10; y = x * 2; y + 1");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 21.0, 1e-9);
    return true;
}

TEST(ExprDeep_MultiExpr_LastValueReturned) {
    auto r = Expression::parse("1; 2; 3");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 3.0, 1e-9);
    return true;
}

TEST(ExprDeep_MultiExpr_WithTernary) {
    auto r = Expression::parse("x = 10; x > 5 ? 100 : 0");
    ASSERT_TRUE(r.ok());
    auto val = r.value().evaluate();
    ASSERT_TRUE(val.ok());
    ASSERT_NEAR(val.value(), 100.0, 1e-9);
    return true;
}

// ---- 6. Keyframe tests ----

TEST(ExprDeep_Keyframe_LinearInterp) {
    Parameter p("pos", f64(0.0));

    Keyframe kf0;
    kf0.time = 0.0;
    kf0.value = f64(0.0);
    kf0.interpolation = Keyframe::Interp::Linear;

    Keyframe kf1;
    kf1.time = 1.0;
    kf1.value = f64(100.0);
    kf1.interpolation = Keyframe::Interp::Linear;

    p.add_keyframe(kf0);
    p.add_keyframe(kf1);

    ASSERT_TRUE(p.has_keyframes());
    ASSERT_EQ(p.keyframe_count(), 2);

    // At t=0.0 => 0.0
    auto v0 = p.evaluate_at(0.0);
    ASSERT_NEAR(std::get<f64>(v0), 0.0, 1e-9);

    // At t=0.5 => 50.0
    auto v1 = p.evaluate_at(0.5);
    ASSERT_NEAR(std::get<f64>(v1), 50.0, 1e-9);

    // At t=1.0 => 100.0
    auto v2 = p.evaluate_at(1.0);
    ASSERT_NEAR(std::get<f64>(v2), 100.0, 1e-9);

    // At t=0.25 => 25.0
    auto v3 = p.evaluate_at(0.25);
    ASSERT_NEAR(std::get<f64>(v3), 25.0, 1e-9);
    return true;
}

TEST(ExprDeep_Keyframe_ConstantInterp) {
    Parameter p("switch", f64(0.0));

    Keyframe kf0;
    kf0.time = 0.0;
    kf0.value = f64(10.0);
    kf0.interpolation = Keyframe::Interp::Constant;

    Keyframe kf1;
    kf1.time = 1.0;
    kf1.value = f64(20.0);
    kf1.interpolation = Keyframe::Interp::Constant;

    p.add_keyframe(kf0);
    p.add_keyframe(kf1);

    // At t=0.5, constant interp should hold left value
    auto v = p.evaluate_at(0.5);
    ASSERT_NEAR(std::get<f64>(v), 10.0, 1e-9);

    // At t=1.0, should be the second keyframe value
    auto v2 = p.evaluate_at(1.0);
    ASSERT_NEAR(std::get<f64>(v2), 20.0, 1e-9);
    return true;
}

TEST(ExprDeep_Keyframe_EvaluateAt_BeforeAndAfter) {
    Parameter p("val", f64(0.0));

    Keyframe kf0;
    kf0.time = 1.0;
    kf0.value = f64(50.0);
    kf0.interpolation = Keyframe::Interp::Linear;

    Keyframe kf1;
    kf1.time = 3.0;
    kf1.value = f64(150.0);
    kf1.interpolation = Keyframe::Interp::Linear;

    p.add_keyframe(kf0);
    p.add_keyframe(kf1);

    // Before first keyframe
    auto vb = p.evaluate_at(0.0);
    ASSERT_NEAR(std::get<f64>(vb), 50.0, 1e-9);

    // After last keyframe
    auto va = p.evaluate_at(5.0);
    ASSERT_NEAR(std::get<f64>(va), 150.0, 1e-9);
    return true;
}

TEST(ExprDeep_Keyframe_RemoveAndClear) {
    Parameter p("x", f64(0.0));

    Keyframe kf0;
    kf0.time = 0.0;
    kf0.value = f64(0.0);

    Keyframe kf1;
    kf1.time = 1.0;
    kf1.value = f64(100.0);

    p.add_keyframe(kf0);
    p.add_keyframe(kf1);
    ASSERT_EQ(p.keyframe_count(), 2);

    p.remove_keyframe(0.0);
    ASSERT_EQ(p.keyframe_count(), 1);

    p.clear_keyframes();
    ASSERT_TRUE(!p.has_keyframes());
    ASSERT_EQ(p.keyframe_count(), 0);
    return true;
}

TEST(ExprDeep_Keyframe_SortedByTime) {
    Parameter p("x", f64(0.0));

    Keyframe kf2;
    kf2.time = 2.0;
    kf2.value = f64(200.0);

    Keyframe kf0;
    kf0.time = 0.0;
    kf0.value = f64(0.0);

    Keyframe kf1;
    kf1.time = 1.0;
    kf1.value = f64(100.0);

    // Add out of order
    p.add_keyframe(kf2);
    p.add_keyframe(kf0);
    p.add_keyframe(kf1);

    const auto& kfs = p.keyframes();
    ASSERT_EQ(static_cast<i32>(kfs.size()), 3);
    ASSERT_NEAR(kfs[0].time, 0.0, 1e-9);
    ASSERT_NEAR(kfs[1].time, 1.0, 1e-9);
    ASSERT_NEAR(kfs[2].time, 2.0, 1e-9);
    return true;
}

TEST(ExprDeep_Keyframe_BezierInterp) {
    Parameter p("curve", f64(0.0));

    Keyframe kf0;
    kf0.time = 0.0;
    kf0.value = f64(0.0);
    kf0.interpolation = Keyframe::Interp::Bezier;
    kf0.out_tangent_x = 0.33;
    kf0.out_tangent_y = 0.0;

    Keyframe kf1;
    kf1.time = 1.0;
    kf1.value = f64(100.0);
    kf1.interpolation = Keyframe::Interp::Linear;
    kf1.in_tangent_x = -0.33;
    kf1.in_tangent_y = 0.0;

    p.add_keyframe(kf0);
    p.add_keyframe(kf1);

    // At endpoints
    auto v0 = p.evaluate_at(0.0);
    ASSERT_NEAR(std::get<f64>(v0), 0.0, 1e-6);

    auto v1 = p.evaluate_at(1.0);
    ASSERT_NEAR(std::get<f64>(v1), 100.0, 1e-6);

    // At midpoint, bezier with these tangents should be close to 50 (linear-ish)
    auto vm = p.evaluate_at(0.5);
    f64 mid = std::get<f64>(vm);
    ASSERT_TRUE(mid > 10.0 && mid < 90.0); // reasonable range
    return true;
}

// ---- 7. Dependency graph: mark_dirty_recursive tests ----

TEST(ExprDeep_Dependency_MarkDirtyRecursive) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");
    auto d = g.add_node("D");

    // B depends on A, C depends on B, D depends on A
    g.add_edge(b, a);
    g.add_edge(c, b);
    g.add_edge(d, a);

    std::vector<DependencyGraph::NodeId> notified;
    g.on_node_dirty.connect([&](DependencyGraph::NodeId id) {
        notified.push_back(id);
    });

    g.mark_dirty_recursive(a);

    // All 4 nodes should be dirty
    auto dirty = g.dirty_nodes();
    ASSERT_EQ(static_cast<i32>(dirty.size()), 4);

    // Signal should have been emitted for each node
    ASSERT_EQ(static_cast<i32>(notified.size()), 4);

    // A should be in the notified list
    ASSERT_TRUE(std::find(notified.begin(), notified.end(), a) != notified.end());
    ASSERT_TRUE(std::find(notified.begin(), notified.end(), b) != notified.end());
    ASSERT_TRUE(std::find(notified.begin(), notified.end(), c) != notified.end());
    ASSERT_TRUE(std::find(notified.begin(), notified.end(), d) != notified.end());
    return true;
}

TEST(ExprDeep_Dependency_DirtyEvaluationOrder) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");

    // B depends on A, C depends on B
    g.add_edge(b, a);
    g.add_edge(c, b);

    g.mark_dirty_recursive(a);

    auto order = g.dirty_evaluation_order();
    ASSERT_EQ(static_cast<i32>(order.size()), 3);
    // Should be in topological order: A, B, C
    ASSERT_EQ(order[0], a);
    ASSERT_EQ(order[1], b);
    ASSERT_EQ(order[2], c);
    return true;
}

TEST(ExprDeep_Dependency_PartialDirty) {
    DependencyGraph g;
    auto a = g.add_node("A");
    auto b = g.add_node("B");
    auto c = g.add_node("C");

    // B depends on A, C is independent
    g.add_edge(b, a);

    g.mark_dirty_recursive(a);

    auto dirty = g.dirty_evaluation_order();
    // Only A and B should be dirty, not C
    ASSERT_EQ(static_cast<i32>(dirty.size()), 2);
    ASSERT_TRUE(std::find(dirty.begin(), dirty.end(), c) == dirty.end());
    return true;
}

TEST(ExprDeep_RuntimeStore_UsesBindingContextAndDependencies) {
    RuntimeStore store;
    const StableId owner_id = StableId::generate();

    ParameterAddress offset{owner_id, "transform", "offset"};
    RuntimeBinding offset_binding;
    offset_binding.address = offset;
    offset_binding.alias = "offset";
    offset_binding.expression_text = "2";
    offset_binding.output_type = ParamType::Double;
    offset_binding.fallback_value = f64(0.0);
    offset_binding.last_value = f64(0.0);
    ASSERT_TRUE(store.upsert(std::move(offset_binding)).ok());

    ParameterAddress driven{owner_id, "transform", "x"};
    RuntimeBinding driven_binding;
    driven_binding.address = driven;
    driven_binding.alias = "x";
    driven_binding.expression_text = "value + offset";
    driven_binding.output_type = ParamType::Double;
    driven_binding.fallback_value = f64(0.0);
    driven_binding.last_value = f64(0.0);
    ASSERT_TRUE(store.upsert(std::move(driven_binding)).ok());

    ExpressionContext global_ctx;
    global_ctx.time = 0.25;

    ExpressionContext driven_ctx;
    driven_ctx.time = 0.25;
    driven_ctx.value = 10.0;
    store.set_binding_context(driven, driven_ctx);

    ASSERT_TRUE(store.evaluate_all(global_ctx, false).ok());

    const auto order = store.evaluation_order();
    ASSERT_EQ(static_cast<i32>(order.size()), 2);
    ASSERT_EQ(order[0], offset);
    ASSERT_EQ(order[1], driven);

    const auto* offset_state = store.find(offset);
    ASSERT_TRUE(offset_state != nullptr);
    auto offset_value = value_to_f64(offset_state->last_value);
    ASSERT_TRUE(offset_value.ok());
    ASSERT_NEAR(offset_value.value(), 2.0, 1e-9);

    const auto* driven_state = store.find(driven);
    ASSERT_TRUE(driven_state != nullptr);
    auto driven_value = value_to_f64(driven_state->last_value);
    ASSERT_TRUE(driven_value.ok());
    ASSERT_NEAR(driven_value.value(), 12.0, 1e-9);
    return true;
}

TEST(ExprDeep_RuntimeStore_RecoveryDisablesBrokenBinding) {
    RuntimeStore store;

    ParameterAddress broken{StableId::generate(), "transform", "opacity"};
    RuntimeBinding broken_binding;
    broken_binding.address = broken;
    broken_binding.alias = "opacity";
    broken_binding.expression_text = "missing_input + 1";
    broken_binding.output_type = ParamType::Double;
    broken_binding.fallback_value = f64(7.0);
    broken_binding.last_value = f64(3.0);
    ASSERT_TRUE(store.upsert(std::move(broken_binding)).ok());

    ExpressionContext ctx;
    ASSERT_TRUE(store.evaluate_all(ctx, true).ok());

    const auto* state = store.find(broken);
    ASSERT_TRUE(state != nullptr);
    ASSERT_TRUE(!state->enabled);

    const auto recovered_value = value_to_f64(state->last_value);
    ASSERT_TRUE(recovered_value.ok());
    ASSERT_NEAR(recovered_value.value(), 7.0, 1e-9);

    bool saw_resolve_error = false;
    bool saw_recovered = false;
    for (const auto& diagnostic : store.diagnostics()) {
        if (diagnostic.stage == "resolve") {
            saw_resolve_error = true;
        }
        if (diagnostic.recovered) {
            saw_recovered = true;
        }
    }

    ASSERT_TRUE(saw_resolve_error);
    ASSERT_TRUE(saw_recovered);
    return true;
}
