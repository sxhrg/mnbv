#pragma once

#include "hola/core/signal.h"
#include "hola/core/stable_id.h"
#include "hola/core/status.h"
#include "hola/core/types.h"
#include "hola/expr/dependency.h"
#include "hola/expr/expression.h"
#include "hola/expr/parameter.h"

#include <string>
#include <string_view>
#include <optional>
#include <unordered_map>
#include <vector>

namespace hola::expr {

struct ParameterAddress {
    StableId owner_id;
    std::string scope;
    std::string parameter;

    bool operator==(const ParameterAddress& other) const = default;
};

struct ParameterAddressHash {
    size_t operator()(const ParameterAddress& address) const noexcept;
};

std::string address_to_string(const ParameterAddress& address);
std::string sanitize_alias(std::string_view text);

enum class DiagnosticSeverity : u8 {
    Info = 0,
    Warning = 1,
    Error = 2,
};

enum class BindingFailureReason : u8 {
    None = 0,
    Compile,
    Dependency,
    Resolve,
    Evaluate,
    Recovery,
};

struct RuntimeDiagnostic {
    DiagnosticSeverity severity = DiagnosticSeverity::Info;
    Status status;
    ParameterAddress address;
    std::string alias;
    std::string stage;
    std::string message;
    bool recoverable = false;
    bool recovered = false;
    i64 timestamp_ms = 0;
};

struct RuntimeBinding {
    ParameterAddress address;
    std::string alias;
    std::string expression_text;
    std::optional<Expression> expression;
    ParamType output_type = ParamType::Double;
    ParamValue fallback_value = f64(0.0);
    ParamValue last_value = f64(0.0);
    bool enabled = true;
    bool compiled = false;
    bool needs_recovery = false;
    bool recoverable = true;
    Status last_status;
    std::vector<std::string> variables;
    BindingFailureReason last_failure_reason = BindingFailureReason::None;
    ExpressionContext last_context;
    bool has_last_context = false;
    i64 compiled_at_ms = 0;
    i64 last_evaluated_at_ms = 0;
    i64 last_recovered_at_ms = 0;
    u32 evaluation_count = 0;
    u32 recovery_count = 0;

    RuntimeBinding() = default;
    RuntimeBinding(RuntimeBinding&&) noexcept = default;
    RuntimeBinding& operator=(RuntimeBinding&&) noexcept = default;
    RuntimeBinding(const RuntimeBinding&) = delete;
    RuntimeBinding& operator=(const RuntimeBinding&) = delete;
};

struct BindingStateSnapshot {
    ParameterAddress address;
    std::string alias;
    std::string expression_text;
    ParamType output_type = ParamType::Double;
    ParamValue fallback_value = f64(0.0);
    ParamValue last_value = f64(0.0);
    bool enabled = true;
    bool compiled = false;
    bool needs_recovery = false;
    bool recoverable = true;
    Status last_status;
    std::vector<std::string> variables;
    BindingFailureReason last_failure_reason = BindingFailureReason::None;
    ExpressionContext last_context;
    bool has_last_context = false;
    i64 compiled_at_ms = 0;
    i64 last_evaluated_at_ms = 0;
    i64 last_recovered_at_ms = 0;
    u32 evaluation_count = 0;
    u32 recovery_count = 0;
};

struct RuntimeEvaluationSummary {
    i32 total_bindings = 0;
    i32 evaluated_bindings = 0;
    i32 disabled_bindings = 0;
    i32 failed_bindings = 0;
    i32 recovered_bindings = 0;
    i64 started_at_ms = 0;
    i64 finished_at_ms = 0;
    Status status;
    std::vector<ParameterAddress> order;
};

class RuntimeStore {
public:
    RuntimeStore();

    Result<void> upsert(RuntimeBinding binding);
    void remove(const ParameterAddress& address);
    void clear();

    RuntimeBinding* find(const ParameterAddress& address);
    const RuntimeBinding* find(const ParameterAddress& address) const;

    void set_external_value(std::string name, f64 value);
    bool has_external_value(std::string_view name) const;
    void clear_external_values();
    void set_binding_context(const ParameterAddress& address, ExpressionContext context);
    bool has_binding_context(const ParameterAddress& address) const;
    void clear_binding_contexts();

    Result<ParamValue> evaluate_one(const ParameterAddress& address,
                                    const ExpressionContext& context,
                                    bool recover_on_error = false);
    Result<void> evaluate_all(const ExpressionContext& context,
                              bool recover_on_error = false);
    Result<RuntimeEvaluationSummary> evaluate_all_with_summary(
        const ExpressionContext& context,
        bool recover_on_error = false);

    Result<void> rebuild_graph();

    Result<void> recover(const ParameterAddress& address);
    Result<void> recover_all();

    std::vector<ParameterAddress> addresses() const;
    std::vector<ParameterAddress> evaluation_order() const;

    const std::vector<RuntimeDiagnostic>& diagnostics() const { return diagnostics_; }
    void clear_diagnostics();
    Result<BindingStateSnapshot> snapshot(const ParameterAddress& address) const;
    std::vector<BindingStateSnapshot> snapshots() const;
    Result<void> restore_snapshots(std::vector<BindingStateSnapshot> snapshots);
    const RuntimeEvaluationSummary& last_summary() const { return last_summary_; }

    Signal<const ParameterAddress&, const ParamValue&> on_value_changed;
    Signal<const RuntimeDiagnostic&> on_diagnostic;

private:
    using BindingMap = std::unordered_map<ParameterAddress, RuntimeBinding, ParameterAddressHash>;

    void rebuild_alias_index();
    std::string assign_alias(std::string requested, const ParameterAddress& address) const;
    Result<void> compile_binding(RuntimeBinding& binding);
    Result<void> emit_error(const ParameterAddress& address,
                            std::string alias,
                            std::string stage,
                            Status status,
                            bool recoverable,
                            bool recovered = false);
    bool is_context_variable(std::string_view name) const;
    Result<f64> resolve_variable_value(std::string_view name) const;
    Result<ParamValue> evaluate_binding(RuntimeBinding& binding,
                                        const ExpressionContext& context);

    BindingMap bindings_;
    std::unordered_map<std::string, ParameterAddress> alias_index_;
    std::unordered_map<ParameterAddress, DependencyGraph::NodeId, ParameterAddressHash> node_ids_;
    std::unordered_map<DependencyGraph::NodeId, ParameterAddress> addresses_by_node_;
    std::unordered_map<std::string, f64> external_values_;
    std::unordered_map<ParameterAddress, ExpressionContext, ParameterAddressHash> binding_contexts_;
    DependencyGraph dependency_graph_;
    std::vector<RuntimeDiagnostic> diagnostics_;
    RuntimeEvaluationSummary last_summary_;
    bool graph_dirty_ = true;
};

void register_runtime_types();

} // namespace hola::expr
