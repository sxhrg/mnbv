#include "hola/expr/debugger.h"
#include <sstream>
#include <cctype>
#include <algorithm>

namespace hola::expr {

Result<f64> ExprDebugger::evaluate_traced(const Expression& expr) {
    trace_.clear();

    // Record a pre-evaluation step
    EvalStep step;
    step.description = "evaluate: " + expr.text();
    step.depth = 0;
    step.node_type = "Expression";

    auto result = expr.evaluate();
    if (result.ok()) {
        step.result = result.value();
        trace_.push_back(std::move(step));

        // Record variable references
        auto vars = expr.variables();
        for (auto& v : vars) {
            EvalStep var_step;
            var_step.description = "variable: " + v;
            var_step.depth = 1;
            var_step.node_type = "Variable";
            var_step.result = 0;
            trace_.push_back(std::move(var_step));
        }
    } else {
        step.result = 0;
        step.description = "error: " + result.error().message();
        trace_.push_back(std::move(step));
        return result.error();
    }

    return result;
}

std::unordered_map<std::string, f64> ExprDebugger::variable_snapshot() const {
    std::unordered_map<std::string, f64> snapshot;
    for (auto& step : trace_) {
        if (step.node_type == "Variable") {
            snapshot[step.description.substr(10)] = step.result; // skip "variable: "
        }
    }
    return snapshot;
}

std::string ExprDebugger::format_trace() const {
    std::ostringstream oss;
    for (auto& step : trace_) {
        for (i32 i = 0; i < step.depth; ++i) {
            oss << "  ";
        }
        oss << "[" << step.node_type << "] " << step.description
            << " => " << step.result << "\n";
    }
    return oss.str();
}

void ExprDebugger::clear() {
    trace_.clear();
}

std::vector<ExprDebugger::TimeSample> ExprDebugger::evaluate_over_time(
    const Expression& expr,
    f64 start_time, f64 end_time, i32 num_samples)
{
    std::vector<TimeSample> samples;
    if (num_samples < 2) num_samples = 2;
    samples.reserve(static_cast<size_t>(num_samples));

    f64 dt = (end_time - start_time) / static_cast<f64>(num_samples - 1);

    // We need a mutable copy to set time variable
    // Since Expression is non-copyable, re-parse for each sample
    for (i32 i = 0; i < num_samples; ++i) {
        f64 t = start_time + dt * static_cast<f64>(i);

        auto parsed = Expression::parse(expr.text());
        if (!parsed.ok()) break;

        auto& e = parsed.value();
        e.set_variable("time", t);

        // Copy over any existing variable bindings from the original expression's text
        // The caller should set variables on the original; we re-bind time here
        auto result = e.evaluate();
        TimeSample sample;
        sample.time = t;
        sample.value = result.ok() ? result.value() : 0.0;
        samples.push_back(sample);
    }

    return samples;
}

ExprDebugger::ValidationResult ExprDebugger::validate(std::string_view expression_text) {
    ValidationResult vr;

    if (expression_text.empty()) {
        vr.valid = false;
        vr.error_message = "Empty expression";
        vr.error_position = 0;
        return vr;
    }

    auto parsed = Expression::parse(expression_text);
    if (!parsed.ok()) {
        vr.valid = false;
        vr.error_message = parsed.error().message();
        // Try to find error position from message
        vr.error_position = -1;
        return vr;
    }

    vr.valid = true;
    vr.referenced_variables = parsed.value().variables();

    // Extract function names by scanning the expression text for ident( patterns
    std::string text(expression_text);
    size_t pos = 0;
    while (pos < text.size()) {
        if (std::isalpha(static_cast<unsigned char>(text[pos])) || text[pos] == '_') {
            size_t start = pos;
            while (pos < text.size() &&
                   (std::isalnum(static_cast<unsigned char>(text[pos])) || text[pos] == '_')) {
                ++pos;
            }
            std::string ident = text.substr(start, pos - start);
            // Skip whitespace
            size_t check = pos;
            while (check < text.size() && std::isspace(static_cast<unsigned char>(text[check]))) {
                ++check;
            }
            if (check < text.size() && text[check] == '(') {
                if (std::find(vr.referenced_functions.begin(), vr.referenced_functions.end(), ident)
                    == vr.referenced_functions.end()) {
                    vr.referenced_functions.push_back(ident);
                }
            }
        } else {
            ++pos;
        }
    }

    return vr;
}

} // namespace hola::expr
