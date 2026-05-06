// tests/test_expr_deep2.cpp - Deep tests for presets, debugger, editor_model
#include "test_framework.h"
#include "hola/expr/presets.h"
#include "hola/expr/debugger.h"
#include "hola/expr/editor_model.h"
#include "hola/expr/expression.h"
#include <cmath>
#include <algorithm>

using namespace hola;
using namespace hola::expr;

// ============================================================
// 1. ExprPresetLibrary tests
// ============================================================

TEST(ExprDeep2_Presets_RegisterBuiltins) {
    auto& lib = ExprPresetLibrary::instance();
    lib.clear();
    ASSERT_EQ(lib.count(), 0);

    lib.register_builtins();
    ASSERT_TRUE(lib.count() > 0);
    // We registered 14 presets total
    ASSERT_EQ(lib.count(), 14);
    return true;
}

TEST(ExprDeep2_Presets_Find) {
    auto& lib = ExprPresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto* wiggle = lib.find("wiggle");
    ASSERT_TRUE(wiggle != nullptr);
    ASSERT_EQ(wiggle->name, std::string("wiggle"));
    ASSERT_EQ(wiggle->category, std::string("Motion"));
    ASSERT_TRUE(!wiggle->expression.empty());
    ASSERT_EQ(static_cast<i32>(wiggle->required_variables.size()), 2);

    auto* missing = lib.find("nonexistent_preset");
    ASSERT_TRUE(missing == nullptr);
    return true;
}

TEST(ExprDeep2_Presets_Categories) {
    auto& lib = ExprPresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto cats = lib.categories();
    ASSERT_EQ(static_cast<i32>(cats.size()), 4);

    // Check all expected categories exist
    auto has = [&](const std::string& c) {
        return std::find(cats.begin(), cats.end(), c) != cats.end();
    };
    ASSERT_TRUE(has("Motion"));
    ASSERT_TRUE(has("Oscillation"));
    ASSERT_TRUE(has("Random"));
    ASSERT_TRUE(has("Utility"));
    return true;
}

TEST(ExprDeep2_Presets_InCategory) {
    auto& lib = ExprPresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto motion = lib.in_category("Motion");
    ASSERT_EQ(static_cast<i32>(motion.size()), 4);

    auto oscillation = lib.in_category("Oscillation");
    ASSERT_EQ(static_cast<i32>(oscillation.size()), 4);

    auto random_presets = lib.in_category("Random");
    ASSERT_EQ(static_cast<i32>(random_presets.size()), 2);

    auto utility = lib.in_category("Utility");
    ASSERT_EQ(static_cast<i32>(utility.size()), 4);

    auto empty = lib.in_category("NonExistent");
    ASSERT_EQ(static_cast<i32>(empty.size()), 0);
    return true;
}

TEST(ExprDeep2_Presets_AllPresetsParseSuccessfully) {
    auto& lib = ExprPresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto all = lib.all();
    for (auto* preset : all) {
        auto parsed = Expression::parse(preset->expression);
        ASSERT_TRUE(parsed.ok());

        // Bind all required variables so evaluation doesn't fail on undefined var
        auto& expr = parsed.value();
        for (auto& var : preset->required_variables) {
            expr.set_variable(var, 1.0);
        }
        // Also bind common context variables
        expr.set_variable("time", 1.0);
        expr.set_variable("value", 1.0);

        auto val = expr.evaluate();
        ASSERT_TRUE(val.ok());
        ASSERT_TRUE(std::isfinite(val.value()));
    }
    return true;
}

TEST(ExprDeep2_Presets_All) {
    auto& lib = ExprPresetLibrary::instance();
    lib.clear();
    lib.register_builtins();

    auto all = lib.all();
    ASSERT_EQ(static_cast<i32>(all.size()), 14);

    // Verify each pointer is valid
    for (auto* p : all) {
        ASSERT_TRUE(p != nullptr);
        ASSERT_TRUE(!p->name.empty());
        ASSERT_TRUE(!p->category.empty());
        ASSERT_TRUE(!p->expression.empty());
    }
    return true;
}

TEST(ExprDeep2_Presets_Clear) {
    auto& lib = ExprPresetLibrary::instance();
    lib.clear();
    lib.register_builtins();
    ASSERT_TRUE(lib.count() > 0);

    lib.clear();
    ASSERT_EQ(lib.count(), 0);
    ASSERT_TRUE(lib.all().empty());
    ASSERT_TRUE(lib.find("wiggle") == nullptr);
    return true;
}

// ============================================================
// 2. ExprDebugger tests
// ============================================================

TEST(ExprDeep2_Debugger_EvaluateTraced) {
    auto parsed = Expression::parse("2 + 3");
    ASSERT_TRUE(parsed.ok());

    ExprDebugger dbg;
    auto result = dbg.evaluate_traced(parsed.value());
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value(), 5.0, 1e-9);

    auto& trace = dbg.trace();
    ASSERT_TRUE(!trace.empty());
    // First step should be the top-level evaluation
    ASSERT_TRUE(trace[0].node_type == "Expression");
    ASSERT_NEAR(trace[0].result, 5.0, 1e-9);
    return true;
}

TEST(ExprDeep2_Debugger_FormatTrace) {
    auto parsed = Expression::parse("sin(1.0)");
    ASSERT_TRUE(parsed.ok());

    ExprDebugger dbg;
    auto result = dbg.evaluate_traced(parsed.value());
    ASSERT_TRUE(result.ok());

    std::string formatted = dbg.format_trace();
    ASSERT_TRUE(!formatted.empty());
    // Should contain the node type and expression info
    ASSERT_TRUE(formatted.find("Expression") != std::string::npos);
    return true;
}

TEST(ExprDeep2_Debugger_Clear) {
    auto parsed = Expression::parse("1 + 1");
    ASSERT_TRUE(parsed.ok());

    ExprDebugger dbg;
    dbg.evaluate_traced(parsed.value());
    ASSERT_TRUE(!dbg.trace().empty());

    dbg.clear();
    ASSERT_TRUE(dbg.trace().empty());
    return true;
}

TEST(ExprDeep2_Debugger_EvaluateOverTime_SineWave) {
    auto parsed = Expression::parse("sin(time * 6.28318)");
    ASSERT_TRUE(parsed.ok());

    ExprDebugger dbg;
    auto samples = dbg.evaluate_over_time(parsed.value(), 0.0, 1.0, 100);
    ASSERT_EQ(static_cast<i32>(samples.size()), 100);

    // At time=0, sin(0) should be ~0
    ASSERT_NEAR(samples[0].time, 0.0, 1e-9);
    ASSERT_NEAR(samples[0].value, 0.0, 1e-3);

    // At time=0.25, sin(pi/2) should be ~1
    // sample index for t=0.25: index ~25
    i32 quarter_idx = 25;
    ASSERT_NEAR(samples[static_cast<size_t>(quarter_idx)].time, 0.25, 0.02);
    ASSERT_NEAR(samples[static_cast<size_t>(quarter_idx)].value, 1.0, 0.1);

    // At time=0.5, sin(pi) should be ~0
    i32 half_idx = 50;
    ASSERT_NEAR(samples[static_cast<size_t>(half_idx)].time, 0.5, 0.02);
    ASSERT_NEAR(samples[static_cast<size_t>(half_idx)].value, 0.0, 0.1);
    return true;
}

TEST(ExprDeep2_Debugger_Validate_Valid) {
    ExprDebugger dbg;
    auto vr = dbg.validate("sin(x) + cos(y)");
    ASSERT_TRUE(vr.valid);
    ASSERT_TRUE(vr.error_message.empty());

    // Should detect referenced variables
    auto has_var = [&](const std::string& v) {
        return std::find(vr.referenced_variables.begin(), vr.referenced_variables.end(), v)
               != vr.referenced_variables.end();
    };
    ASSERT_TRUE(has_var("x"));
    ASSERT_TRUE(has_var("y"));

    // Should detect referenced functions
    auto has_func = [&](const std::string& f) {
        return std::find(vr.referenced_functions.begin(), vr.referenced_functions.end(), f)
               != vr.referenced_functions.end();
    };
    ASSERT_TRUE(has_func("sin"));
    ASSERT_TRUE(has_func("cos"));
    return true;
}

TEST(ExprDeep2_Debugger_Validate_Invalid) {
    ExprDebugger dbg;
    auto vr = dbg.validate("2 + + +");
    ASSERT_TRUE(!vr.valid);
    ASSERT_TRUE(!vr.error_message.empty());
    return true;
}

TEST(ExprDeep2_Debugger_Validate_Empty) {
    ExprDebugger dbg;
    auto vr = dbg.validate("");
    ASSERT_TRUE(!vr.valid);
    ASSERT_EQ(vr.error_position, 0);
    return true;
}

TEST(ExprDeep2_Debugger_EvaluateTraced_WithVariables) {
    auto parsed = Expression::parse("x + y");
    ASSERT_TRUE(parsed.ok());
    parsed.value().set_variable("x", 10.0);
    parsed.value().set_variable("y", 20.0);

    ExprDebugger dbg;
    auto result = dbg.evaluate_traced(parsed.value());
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value(), 30.0, 1e-9);
    return true;
}

// ============================================================
// 3. ExprEditorModel tests
// ============================================================

TEST(ExprDeep2_Editor_SetText) {
    ExprEditorModel model;
    model.set_text("1 + 2");
    ASSERT_EQ(model.text(), std::string("1 + 2"));
    ASSERT_TRUE(model.is_valid());
    return true;
}

TEST(ExprDeep2_Editor_IsValid) {
    ExprEditorModel model;

    model.set_text("sin(3.14)");
    ASSERT_TRUE(model.is_valid());
    ASSERT_TRUE(model.error_message().empty());

    model.set_text("2 + + +");
    ASSERT_TRUE(!model.is_valid());
    ASSERT_TRUE(!model.error_message().empty());
    return true;
}

TEST(ExprDeep2_Editor_Tokenize) {
    ExprEditorModel model;
    model.set_text("sin(x) + 42");

    auto tokens = model.tokenize();
    ASSERT_TRUE(!tokens.empty());

    // Should have tokens for: sin ( x ) + 42 (plus whitespace)
    // Find a Function token
    bool has_func = false;
    bool has_var = false;
    bool has_num = false;
    bool has_op = false;
    for (auto& t : tokens) {
        if (t.type == SyntaxToken::Type::Function) has_func = true;
        if (t.type == SyntaxToken::Type::Variable) has_var = true;
        if (t.type == SyntaxToken::Type::Number) has_num = true;
        if (t.type == SyntaxToken::Type::Operator) has_op = true;
    }
    ASSERT_TRUE(has_func); // sin
    ASSERT_TRUE(has_var);  // x
    ASSERT_TRUE(has_num);  // 42
    ASSERT_TRUE(has_op);   // +, (, )
    return true;
}

TEST(ExprDeep2_Editor_Tokenize_Keywords) {
    ExprEditorModel model;
    model.set_text("time + pi");

    auto tokens = model.tokenize();
    bool has_keyword = false;
    for (auto& t : tokens) {
        if (t.type == SyntaxToken::Type::Keyword) has_keyword = true;
    }
    ASSERT_TRUE(has_keyword);
    return true;
}

TEST(ExprDeep2_Editor_AutoComplete) {
    ExprEditorModel model;
    model.set_text("si");

    auto suggestions = model.auto_complete(2); // cursor at end of "si"
    ASSERT_TRUE(!suggestions.empty());

    // Should suggest "sin", "sign", "sinh", "smoothstep" etc.
    bool has_sin = false;
    for (auto& s : suggestions) {
        if (s.text == "sin") has_sin = true;
    }
    ASSERT_TRUE(has_sin);
    return true;
}

TEST(ExprDeep2_Editor_AutoComplete_Empty) {
    ExprEditorModel model;
    model.set_text("");

    auto suggestions = model.auto_complete(0);
    // Should return all built-in functions, constants, keywords
    ASSERT_TRUE(!suggestions.empty());
    return true;
}

TEST(ExprDeep2_Editor_SetVariable_Evaluate) {
    ExprEditorModel model;
    model.set_text("x * 2 + y");
    ASSERT_TRUE(model.is_valid());

    model.set_variable("x", 5.0);
    model.set_variable("y", 3.0);

    auto result = model.evaluate();
    ASSERT_TRUE(result.ok());
    ASSERT_NEAR(result.value(), 13.0, 1e-9);
    return true;
}

TEST(ExprDeep2_Editor_ClearVariables) {
    ExprEditorModel model;
    model.set_variable("a", 1.0);
    model.set_variable("b", 2.0);
    ASSERT_EQ(static_cast<i32>(model.variables().size()), 2);

    model.clear_variables();
    ASSERT_EQ(static_cast<i32>(model.variables().size()), 0);
    return true;
}

TEST(ExprDeep2_Editor_UndoRedo) {
    ExprEditorModel model;

    model.set_text("first");
    model.push_undo();
    model.set_text("second");
    model.push_undo();
    model.set_text("third");

    ASSERT_EQ(model.text(), std::string("third"));
    ASSERT_TRUE(model.can_undo());
    ASSERT_TRUE(!model.can_redo());

    // Undo to "second"
    model.undo();
    ASSERT_EQ(model.text(), std::string("second"));
    ASSERT_TRUE(model.can_undo());
    ASSERT_TRUE(model.can_redo());

    // Undo to "first"
    model.undo();
    ASSERT_EQ(model.text(), std::string("first"));

    // Redo to "second"
    model.redo();
    ASSERT_EQ(model.text(), std::string("second"));

    // Redo to "third"
    model.redo();
    ASSERT_EQ(model.text(), std::string("third"));
    ASSERT_TRUE(!model.can_redo());
    return true;
}

TEST(ExprDeep2_Editor_UndoRedo_Empty) {
    ExprEditorModel model;
    ASSERT_TRUE(!model.can_undo());
    ASSERT_TRUE(!model.can_redo());

    // Undo/redo on empty should be no-ops
    model.undo();
    model.redo();
    ASSERT_TRUE(model.text().empty());
    return true;
}

TEST(ExprDeep2_Editor_OnTextChanged_Signal) {
    ExprEditorModel model;
    i32 change_count = 0;
    model.on_text_changed.connect([&]() { ++change_count; });

    model.set_text("1 + 1");
    ASSERT_EQ(change_count, 1);

    model.set_text("2 + 2");
    ASSERT_EQ(change_count, 2);

    // Undo should also fire
    model.push_undo();
    model.set_text("3 + 3");
    ASSERT_EQ(change_count, 3);

    model.undo();
    ASSERT_EQ(change_count, 4);
    return true;
}

TEST(ExprDeep2_Editor_OnValidityChanged_Signal) {
    ExprEditorModel model;
    std::vector<bool> validity_changes;
    model.on_validity_changed.connect([&](bool v) { validity_changes.push_back(v); });

    // Start with valid expression (default valid_ is true)
    model.set_text("1 + 2");
    // valid_ was true, now still true => no signal

    model.set_text("1 + + +");
    // valid_ was true, now false => signal emitted
    ASSERT_TRUE(!validity_changes.empty());
    ASSERT_TRUE(!validity_changes.back());

    model.set_text("1 + 2");
    // valid_ was false, now true => signal emitted
    ASSERT_TRUE(validity_changes.back());
    return true;
}

TEST(ExprDeep2_Editor_Evaluate_NoExpression) {
    ExprEditorModel model;
    // No text set, evaluate should fail
    auto result = model.evaluate();
    ASSERT_TRUE(!result.ok());
    return true;
}

TEST(ExprDeep2_Editor_SetText_ClearsRedo) {
    ExprEditorModel model;
    model.set_text("a");
    model.push_undo();
    model.set_text("b");
    model.push_undo();
    model.set_text("c");

    model.undo();
    ASSERT_TRUE(model.can_redo());

    // Setting new text should clear redo stack
    model.set_text("d");
    ASSERT_TRUE(!model.can_redo());
    return true;
}
