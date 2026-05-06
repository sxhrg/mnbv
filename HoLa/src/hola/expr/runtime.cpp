#include "hola/expr/runtime.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <mutex>
#include <sstream>

namespace hola::expr {

namespace {

size_t hash_combine(size_t seed, size_t value) noexcept {
    return seed ^ (value + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2));
}

i64 current_time_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

bool status_is_ok(const Status& status) {
    return status.ok();
}

BindingStateSnapshot make_snapshot(const RuntimeBinding& binding) {
    BindingStateSnapshot snapshot;
    snapshot.address = binding.address;
    snapshot.alias = binding.alias;
    snapshot.expression_text = binding.expression_text;
    snapshot.output_type = binding.output_type;
    snapshot.fallback_value = binding.fallback_value;
    snapshot.last_value = binding.last_value;
    snapshot.enabled = binding.enabled;
    snapshot.compiled = binding.compiled;
    snapshot.needs_recovery = binding.needs_recovery;
    snapshot.recoverable = binding.recoverable;
    snapshot.last_status = binding.last_status;
    snapshot.variables = binding.variables;
    snapshot.last_failure_reason = binding.last_failure_reason;
    snapshot.last_context = binding.last_context;
    snapshot.has_last_context = binding.has_last_context;
    snapshot.compiled_at_ms = binding.compiled_at_ms;
    snapshot.last_evaluated_at_ms = binding.last_evaluated_at_ms;
    snapshot.last_recovered_at_ms = binding.last_recovered_at_ms;
    snapshot.evaluation_count = binding.evaluation_count;
    snapshot.recovery_count = binding.recovery_count;
    return snapshot;
}

} // namespace

size_t ParameterAddressHash::operator()(const ParameterAddress& address) const noexcept {
    size_t seed = StableIdHash{}(address.owner_id);
    seed = hash_combine(seed, std::hash<std::string>{}(address.scope));
    seed = hash_combine(seed, std::hash<std::string>{}(address.parameter));
    return seed;
}

std::string address_to_string(const ParameterAddress& address) {
    std::ostringstream oss;
    oss << address.owner_id.to_string() << "/" << address.scope << "." << address.parameter;
    return oss.str();
}

std::string sanitize_alias(std::string_view text) {
    std::string alias;
    alias.reserve(text.size());

    for (char ch : text) {
        const unsigned char uch = static_cast<unsigned char>(ch);
        if (std::isalnum(uch) != 0) {
            alias.push_back(static_cast<char>(std::tolower(uch)));
        } else if (ch == '_') {
            alias.push_back(ch);
        } else {
            alias.push_back('_');
        }
    }

    while (!alias.empty() && alias.front() == '_') {
        alias.erase(alias.begin());
    }
    while (!alias.empty() && alias.back() == '_') {
        alias.pop_back();
    }

    if (alias.empty()) {
        alias = "value";
    }
    if (std::isdigit(static_cast<unsigned char>(alias.front())) != 0) {
        alias.insert(alias.begin(), '_');
    }
    return alias;
}

RuntimeStore::RuntimeStore() {
    register_runtime_types();
}

Result<void> RuntimeStore::upsert(RuntimeBinding binding) {
    if (binding.address.owner_id.is_nil()) {
        return Status::invalid_argument("binding owner_id is nil", "expr_runtime");
    }
    if (binding.address.parameter.empty()) {
        return Status::invalid_argument("binding parameter is empty", "expr_runtime");
    }

    rebuild_alias_index();
    const std::string requested_alias =
        binding.alias.empty() ? sanitize_alias(binding.address.parameter) : sanitize_alias(binding.alias);

    auto existing = bindings_.find(binding.address);
    if (existing != bindings_.end()) {
        alias_index_.erase(existing->second.alias);
    }

    binding.alias = assign_alias(requested_alias, binding.address);
    const auto compile_result = compile_binding(binding);

    alias_index_[binding.alias] = binding.address;
    bindings_[binding.address] = std::move(binding);
    graph_dirty_ = true;

    if (!compile_result.ok()) {
        return compile_result.error();
    }
    return {};
}

void RuntimeStore::remove(const ParameterAddress& address) {
    auto it = bindings_.find(address);
    if (it == bindings_.end()) {
        return;
    }

    alias_index_.erase(it->second.alias);
    binding_contexts_.erase(address);
    bindings_.erase(it);
    graph_dirty_ = true;
}

void RuntimeStore::clear() {
    bindings_.clear();
    alias_index_.clear();
    node_ids_.clear();
    addresses_by_node_.clear();
    external_values_.clear();
    binding_contexts_.clear();
    dependency_graph_.clear();
    diagnostics_.clear();
    last_summary_ = {};
    graph_dirty_ = true;
}

RuntimeBinding* RuntimeStore::find(const ParameterAddress& address) {
    auto it = bindings_.find(address);
    return it == bindings_.end() ? nullptr : &it->second;
}

const RuntimeBinding* RuntimeStore::find(const ParameterAddress& address) const {
    auto it = bindings_.find(address);
    return it == bindings_.end() ? nullptr : &it->second;
}

void RuntimeStore::set_external_value(std::string name, f64 value) {
    external_values_[sanitize_alias(name)] = value;
}

bool RuntimeStore::has_external_value(std::string_view name) const {
    return external_values_.find(sanitize_alias(name)) != external_values_.end();
}

void RuntimeStore::clear_external_values() {
    external_values_.clear();
}

void RuntimeStore::set_binding_context(const ParameterAddress& address, ExpressionContext context) {
    binding_contexts_[address] = std::move(context);
}

bool RuntimeStore::has_binding_context(const ParameterAddress& address) const {
    return binding_contexts_.find(address) != binding_contexts_.end();
}

void RuntimeStore::clear_binding_contexts() {
    binding_contexts_.clear();
}

Result<ParamValue> RuntimeStore::evaluate_one(const ParameterAddress& address,
                                              const ExpressionContext& context,
                                              bool recover_on_error) {
    if (graph_dirty_) {
        HOLA_TRY(rebuild_graph());
    }

    auto* binding = find(address);
    if (binding == nullptr) {
        return Status::not_found("binding not found: " + address_to_string(address), "expr_runtime");
    }
    if (!binding->enabled) {
        if (recover_on_error && binding->needs_recovery && binding->recoverable) {
            HOLA_TRY(recover(address));
        } else if (binding->needs_recovery) {
            return binding->last_status.ok()
                ? Status::failed_precondition(
                    "binding requires manual recovery: " + address_to_string(address),
                    "expr_runtime")
                : binding->last_status;
        }
        return binding->last_value;
    }

    auto result = evaluate_binding(*binding, context);
    if (!result.ok() && recover_on_error && binding->recoverable) {
        HOLA_TRY(recover(address));
        return binding->last_value;
    }
    return result;
}

Result<void> RuntimeStore::evaluate_all(const ExpressionContext& context, bool recover_on_error) {
    auto summary = evaluate_all_with_summary(context, recover_on_error);
    if (!summary.ok()) {
        return summary.error();
    }
    return summary.value().status;
}

Result<RuntimeEvaluationSummary> RuntimeStore::evaluate_all_with_summary(
    const ExpressionContext& context,
    bool recover_on_error) {
    clear_diagnostics();

    if (graph_dirty_) {
        HOLA_TRY(rebuild_graph());
    }

    RuntimeEvaluationSummary summary;
    summary.started_at_ms = current_time_ms();
    summary.order = evaluation_order();
    summary.total_bindings = static_cast<i32>(summary.order.size());

    bool had_error = false;
    for (const auto& address : summary.order) {
        auto* binding = find(address);
        if (binding == nullptr) {
            continue;
        }

        if (!binding->enabled) {
            if (binding->needs_recovery) {
                had_error = true;
                ++summary.failed_bindings;
                if (recover_on_error && binding->recoverable) {
                    HOLA_TRY(recover(address));
                    ++summary.recovered_bindings;
                }
            }
            continue;
        }

        auto result = evaluate_binding(*binding, context);
        if (!result.ok()) {
            had_error = true;
            ++summary.failed_bindings;
            if (recover_on_error && binding->recoverable) {
                HOLA_TRY(recover(address));
                ++summary.recovered_bindings;
            }
            continue;
        }

        ++summary.evaluated_bindings;
    }

    for (const auto& address : addresses()) {
        const auto* binding = find(address);
        if (binding != nullptr && !binding->enabled) {
            ++summary.disabled_bindings;
        }
    }

    summary.finished_at_ms = current_time_ms();
    if (had_error && (!recover_on_error || summary.failed_bindings != summary.recovered_bindings)) {
        summary.status = Status::failed_precondition(
            "one or more runtime bindings failed to evaluate",
            "expr_runtime");
        last_summary_ = summary;
        return summary.status;
    }

    last_summary_ = summary;
    return summary;
}

Result<void> RuntimeStore::rebuild_graph() {
    dependency_graph_.clear();
    node_ids_.clear();
    addresses_by_node_.clear();
    rebuild_alias_index();

    for (const auto& [address, binding] : bindings_) {
        const auto node_id = dependency_graph_.add_node(binding.alias);
        node_ids_[address] = node_id;
        addresses_by_node_[node_id] = address;
    }

    for (const auto& [address, binding] : bindings_) {
        const auto from_it = node_ids_.find(address);
        if (from_it == node_ids_.end()) {
            continue;
        }

        for (const auto& variable : binding.variables) {
            const std::string sanitized = sanitize_alias(variable);
            const auto dep_it = alias_index_.find(sanitized);
            if (dep_it == alias_index_.end() || dep_it->second == address) {
                continue;
            }

            const auto to_it = node_ids_.find(dep_it->second);
            if (to_it == node_ids_.end()) {
                continue;
            }

            auto edge_result = dependency_graph_.add_edge(from_it->second, to_it->second);
            if (!edge_result.ok()) {
                HOLA_TRY(emit_error(
                    address,
                    binding.alias,
                    "dependency",
                    edge_result.error(),
                    binding.recoverable));
                auto* mutable_binding = find(address);
                if (mutable_binding != nullptr) {
                    mutable_binding->needs_recovery = true;
                    mutable_binding->last_status = edge_result.error();
                    mutable_binding->last_failure_reason = BindingFailureReason::Dependency;
                }
            }
        }
    }

    graph_dirty_ = false;
    return {};
}

Result<void> RuntimeStore::recover(const ParameterAddress& address) {
    auto* binding = find(address);
    if (binding == nullptr) {
        return Status::not_found("binding not found: " + address_to_string(address), "expr_runtime");
    }

    if (!binding->recoverable) {
        return binding->last_status.ok()
            ? Status::failed_precondition(
                "binding is marked non-recoverable: " + address_to_string(address),
                "expr_runtime")
            : binding->last_status;
    }

    if (!binding->needs_recovery && !binding->compiled) {
        binding->needs_recovery = true;
    }

    if (!binding->needs_recovery) {
        return {};
    }

    const ParamValue previous = binding->last_value;
    binding->last_value = binding->fallback_value;
    binding->enabled = false;
    binding->needs_recovery = false;
    binding->last_recovered_at_ms = current_time_ms();
    ++binding->recovery_count;
    if (binding->last_failure_reason == BindingFailureReason::None) {
        binding->last_failure_reason = BindingFailureReason::Recovery;
    }

    HOLA_TRY(emit_error(
        address,
        binding->alias,
        "recover",
        status_is_ok(binding->last_status)
            ? Status::failed_precondition("binding recovered with fallback value", "expr_runtime")
            : binding->last_status,
        binding->recoverable,
        true));

    if (!values_equal(previous, binding->last_value)) {
        on_value_changed.emit(address, binding->last_value);
    }
    return {};
}

Result<void> RuntimeStore::recover_all() {
    for (auto& [address, binding] : bindings_) {
        if (binding.recoverable && (binding.needs_recovery || !binding.compiled)) {
            HOLA_TRY(recover(address));
        }
    }
    return {};
}

std::vector<ParameterAddress> RuntimeStore::addresses() const {
    std::vector<ParameterAddress> result;
    result.reserve(bindings_.size());
    for (const auto& [address, _] : bindings_) {
        result.push_back(address);
    }
    std::sort(result.begin(), result.end(), [](const ParameterAddress& lhs, const ParameterAddress& rhs) {
        return address_to_string(lhs) < address_to_string(rhs);
    });
    return result;
}

std::vector<ParameterAddress> RuntimeStore::evaluation_order() const {
    std::vector<ParameterAddress> result;
    const auto order = dependency_graph_.evaluation_order();
    if (!order.ok()) {
        return addresses();
    }

    result.reserve(order.value().size());
    for (const auto node_id : order.value()) {
        const auto it = addresses_by_node_.find(node_id);
        if (it != addresses_by_node_.end()) {
            result.push_back(it->second);
        }
    }
    return result;
}

void RuntimeStore::clear_diagnostics() {
    diagnostics_.clear();
}

Result<BindingStateSnapshot> RuntimeStore::snapshot(const ParameterAddress& address) const {
    const auto* binding = find(address);
    if (binding == nullptr) {
        return Status::not_found("binding not found: " + address_to_string(address), "expr_runtime");
    }
    return make_snapshot(*binding);
}

std::vector<BindingStateSnapshot> RuntimeStore::snapshots() const {
    std::vector<BindingStateSnapshot> result;
    const auto ordered = addresses();
    result.reserve(ordered.size());
    for (const auto& address : ordered) {
        const auto* binding = find(address);
        if (binding != nullptr) {
            result.push_back(make_snapshot(*binding));
        }
    }
    return result;
}

Result<void> RuntimeStore::restore_snapshots(std::vector<BindingStateSnapshot> snapshots) {
    clear();

    for (auto& snapshot : snapshots) {
        RuntimeBinding binding;
        binding.address = snapshot.address;
        binding.alias = assign_alias(snapshot.alias, snapshot.address);
        binding.expression_text = snapshot.expression_text;
        binding.output_type = snapshot.output_type;
        binding.fallback_value = snapshot.fallback_value;
        binding.last_value = snapshot.last_value;
        binding.enabled = snapshot.enabled;
        binding.compiled = snapshot.compiled;
        binding.needs_recovery = snapshot.needs_recovery;
        binding.recoverable = snapshot.recoverable;
        binding.last_status = snapshot.last_status;
        binding.variables = snapshot.variables;
        binding.last_failure_reason = snapshot.last_failure_reason;
        binding.last_context = snapshot.last_context;
        binding.has_last_context = snapshot.has_last_context;
        binding.compiled_at_ms = snapshot.compiled_at_ms;
        binding.last_evaluated_at_ms = snapshot.last_evaluated_at_ms;
        binding.last_recovered_at_ms = snapshot.last_recovered_at_ms;
        binding.evaluation_count = snapshot.evaluation_count;
        binding.recovery_count = snapshot.recovery_count;

        if (snapshot.compiled) {
            auto parsed = Expression::parse(snapshot.expression_text);
            if (!parsed.ok()) {
                return parsed.error();
            }
            binding.expression.emplace(std::move(parsed).value());
        }

        alias_index_[binding.alias] = binding.address;
        bindings_[binding.address] = std::move(binding);
    }

    graph_dirty_ = true;
    last_summary_ = {};
    return {};
}

void RuntimeStore::rebuild_alias_index() {
    alias_index_.clear();
    for (const auto& [address, binding] : bindings_) {
        alias_index_[binding.alias] = address;
    }
}

std::string RuntimeStore::assign_alias(std::string requested, const ParameterAddress& address) const {
    std::string base = requested.empty() ? sanitize_alias(address.parameter) : sanitize_alias(requested);
    std::string candidate = base;
    i32 suffix = 1;

    while (true) {
        const auto it = alias_index_.find(candidate);
        if (it == alias_index_.end() || it->second == address) {
            return candidate;
        }
        candidate = base + "_" + std::to_string(++suffix);
    }
}

Result<void> RuntimeStore::compile_binding(RuntimeBinding& binding) {
    auto parsed = Expression::parse(binding.expression_text);
    if (!parsed.ok()) {
        const Status compile_error = parsed.error();
        binding.compiled = false;
        binding.enabled = false;
        binding.needs_recovery = true;
        binding.variables.clear();
        binding.last_status = compile_error;
        binding.last_failure_reason = BindingFailureReason::Compile;
        HOLA_TRY(emit_error(
            binding.address,
            binding.alias,
            "compile",
            compile_error,
            binding.recoverable));
        return compile_error;
    }

    binding.expression.emplace(std::move(parsed).value());
    binding.variables = binding.expression->variables();
    binding.compiled = true;
    binding.enabled = true;
    binding.needs_recovery = false;
    binding.last_status = Status{};
    binding.last_failure_reason = BindingFailureReason::None;
    binding.compiled_at_ms = current_time_ms();
    return {};
}

Result<void> RuntimeStore::emit_error(const ParameterAddress& address,
                                      std::string alias,
                                      std::string stage,
                                      Status status,
                                      bool recoverable,
                                      bool recovered) {
    RuntimeDiagnostic diagnostic;
    diagnostic.severity = DiagnosticSeverity::Error;
    diagnostic.status = status.ok()
        ? Status::failed_precondition("runtime diagnostic with OK status", "expr_runtime")
        : std::move(status);
    diagnostic.address = address;
    diagnostic.alias = std::move(alias);
    diagnostic.stage = std::move(stage);
    diagnostic.message = diagnostic.status.to_string();
    diagnostic.recoverable = recoverable;
    diagnostic.recovered = recovered;
    diagnostic.timestamp_ms = current_time_ms();
    diagnostics_.push_back(diagnostic);
    on_diagnostic.emit(diagnostic);
    return {};
}

bool RuntimeStore::is_context_variable(std::string_view name) const {
    return name == "time" ||
           name == "frame" ||
           name == "fps" ||
           name == "duration" ||
           name == "container_duration" ||
           name == "source_duration" ||
           name == "value" ||
           name == "speed";
}

Result<f64> RuntimeStore::resolve_variable_value(std::string_view name) const {
    const std::string alias = sanitize_alias(name);

    if (const auto external_it = external_values_.find(alias); external_it != external_values_.end()) {
        return external_it->second;
    }

    if (const auto dep_it = alias_index_.find(alias); dep_it != alias_index_.end()) {
        const auto binding_it = bindings_.find(dep_it->second);
        if (binding_it == bindings_.end()) {
            return Status::not_found("binding missing for alias: " + alias, "expr_runtime");
        }
        return value_to_f64(binding_it->second.last_value);
    }

    return Status::not_found("missing input variable: " + std::string(name), "expr_runtime");
}

Result<ParamValue> RuntimeStore::evaluate_binding(RuntimeBinding& binding,
                                                  const ExpressionContext& context) {
    if (!binding.compiled || !binding.expression.has_value()) {
        binding.needs_recovery = true;
        binding.last_failure_reason = BindingFailureReason::Compile;
        return binding.last_status.ok()
            ? Status::failed_precondition("binding is not compiled", "expr_runtime")
            : binding.last_status;
    }

    ExpressionContext binding_context = context;
    if (const auto context_it = binding_contexts_.find(binding.address);
        context_it != binding_contexts_.end()) {
        binding_context = context_it->second;
    } else {
        const auto current_value = value_to_f64(binding.last_value);
        if (current_value.ok()) {
            binding_context.value = current_value.value();
        } else {
            const auto fallback_value = value_to_f64(binding.fallback_value);
            binding_context.value = fallback_value.ok() ? fallback_value.value() : 0.0;
        }
    }

    binding.last_context = binding_context;
    binding.has_last_context = true;

    binding_context.bind_to(*binding.expression);

    for (const auto& variable : binding.variables) {
        if (is_context_variable(variable)) {
            continue;
        }
        const auto resolved = resolve_variable_value(variable);
        if (!resolved.ok()) {
            binding.needs_recovery = true;
            binding.last_status = resolved.error();
            binding.last_failure_reason = BindingFailureReason::Resolve;
            HOLA_TRY(emit_error(
                binding.address,
                binding.alias,
                "resolve",
                resolved.error(),
                binding.recoverable));
            return resolved.error();
        }
        binding.expression->set_variable(variable, resolved.value());
    }

    auto evaluated = binding.expression->evaluate();
    if (!evaluated.ok()) {
        binding.needs_recovery = true;
        binding.last_status = evaluated.error();
        binding.last_failure_reason = BindingFailureReason::Evaluate;
        HOLA_TRY(emit_error(
            binding.address,
            binding.alias,
            "evaluate",
            evaluated.error(),
            binding.recoverable));
        return evaluated.error();
    }

    const ParamValue value = cast_numeric_value(
        evaluated.value(),
        binding.output_type == ParamType::None ? ParamType::Double : binding.output_type);

    if (!values_equal(binding.last_value, value)) {
        binding.last_value = value;
        on_value_changed.emit(binding.address, binding.last_value);
    } else {
        binding.last_value = value;
    }

    binding.last_status = Status{};
    binding.needs_recovery = false;
    binding.last_failure_reason = BindingFailureReason::None;
    binding.last_evaluated_at_ms = current_time_ms();
    ++binding.evaluation_count;
    return binding.last_value;
}

} // namespace hola::expr
