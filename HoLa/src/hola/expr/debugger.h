#pragma once
#include "hola/expr/expression.h"
#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace hola::expr {

// Debug info for a single evaluation step
struct EvalStep {
    std::string description;    // e.g., "evaluate: 2 + 3"
    f64 result = 0;
    i32 depth = 0;              // nesting depth
    std::string node_type;      // "BinaryOp", "FuncCall", etc.
};

// Expression debugger - traces evaluation steps
class ExprDebugger {
public:
    ExprDebugger() = default;

    // Evaluate with full trace
    Result<f64> evaluate_traced(const Expression& expr);

    // Get evaluation trace
    const std::vector<EvalStep>& trace() const { return trace_; }

    // Get variable values at each step
    std::unordered_map<std::string, f64> variable_snapshot() const;

    // Format trace as readable text
    std::string format_trace() const;

    // Clear trace
    void clear();

    // Evaluate expression at multiple time values (for graphing)
    struct TimeSample {
        f64 time;
        f64 value;
    };
    std::vector<TimeSample> evaluate_over_time(
        const Expression& expr,
        f64 start_time, f64 end_time, i32 num_samples);

    // Validate expression (check for errors without evaluating)
    struct ValidationResult {
        bool valid = false;
        std::string error_message;
        i32 error_position = -1;
        std::vector<std::string> referenced_variables;
        std::vector<std::string> referenced_functions;
    };
    ValidationResult validate(std::string_view expression_text);

private:
    std::vector<EvalStep> trace_;
};

} // namespace hola::expr
