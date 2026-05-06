#pragma once
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <string_view>
#include <unordered_map>
#include <functional>
#include <memory>
#include <vector>

namespace hola::expr {

class Parser;

// Production-ready math expression evaluator (After Effects-style)
// Supports: +, -, *, /, %, ^, parentheses, unary minus, unary !
// Comparison: ==, !=, <, >, <=, >=
// Logical: &&, ||, !
// Ternary: condition ? true_val : false_val
// Assignment: var = expr
// Multiple expressions: expr ; expr ; expr (last value returned)
// Built-in functions: sin, cos, tan, asin, acos, atan, abs, sqrt, pow, min, max,
//   clamp, floor, ceil, round, log, exp, sinh, cosh, tanh, asinh, acosh, atanh,
//   log2, log10, fmod, lerp, smoothstep, step, sign, fract, degrees, radians,
//   length, length3, distance, dot2, noise, random
// Constants: pi, e, time (from context)
// Variables: can be bound before evaluation or assigned within expressions
class Expression {
public:
    // Parse an expression string
    static Result<Expression> parse(std::string_view text);

    // Evaluate with current variable bindings
    Result<f64> evaluate() const;

    // Set a variable value
    void set_variable(std::string_view name, f64 value);

    // Get the expression text
    const std::string& text() const { return text_; }

    // Check if expression references a variable
    bool uses_variable(std::string_view name) const;

    // List all referenced variables
    std::vector<std::string> variables() const;

    // Move/copy support
    Expression(Expression&&) = default;
    Expression& operator=(Expression&&) = default;
    Expression(const Expression&) = delete;
    Expression& operator=(const Expression&) = delete;

private:
    friend class Parser;

    Expression() = default;

    // AST node types
    enum class NodeType {
        Number, Variable, UnaryOp, BinaryOp, FuncCall,
        Ternary,    // condition ? true_branch : false_branch
        Assignment, // variable = expr
        Sequence    // expr ; expr ; ... (last value is result)
    };

    // Operator tag for multi-char operators stored in 'name' field
    // Single-char ops still use 'op' field: +, -, *, /, %, ^
    // Multi-char comparison/logical ops use 'name': "==","!=","<",">","<=",">=","&&","||"

    struct AstNode {
        NodeType type;
        f64 number = 0.0;
        std::string name;          // variable/function name, or multi-char operator
        char op = 0;               // single-char operator
        std::unique_ptr<AstNode> left;
        std::unique_ptr<AstNode> right;
        std::unique_ptr<AstNode> condition; // for Ternary
        std::vector<std::unique_ptr<AstNode>> args; // for function calls or Sequence
    };

    Result<f64> eval_node(const AstNode& node) const;
    static void collect_variables(const AstNode& node, std::vector<std::string>& out);

    std::string text_;
    std::unique_ptr<AstNode> root_;
    mutable std::unordered_map<std::string, f64> variables_;
};

// Common expression variables for animation
struct ExpressionContext {
    f64 time = 0.0;         // current time in seconds
    f64 frame = 0.0;        // current frame number
    f64 fps = 24.0;         // frame rate
    f64 duration = 0.0;     // total duration
    f64 container_duration = 0.0; // bridged container duration
    f64 source_duration = 0.0;    // bridged source duration
    f64 value = 0.0;        // current parameter value
    f64 speed = 1.0;        // playback speed

    void bind_to(Expression& expr) const;
};

} // namespace hola::expr
