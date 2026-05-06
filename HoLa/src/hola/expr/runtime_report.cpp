#include "hola/expr/runtime_report.h"

#include <algorithm>

namespace hola::expr {

namespace {

Status first_failing_status(const RuntimeHealthReport& report) {
    for (const auto& diagnostic : report.diagnostics) {
        if (!diagnostic.status.ok()) {
            return diagnostic.status;
        }
    }

    for (const auto& binding : report.bindings) {
        if (!binding.status.ok()) {
            return binding.status;
        }
    }

    if (!report.last_summary.status.ok()) {
        return report.last_summary.status;
    }

    if (report.bindings_needing_recovery > 0) {
        return Status::failed_precondition(
            "one or more runtime bindings require recovery",
            "expr_runtime");
    }

    if (report.failed_bindings > 0) {
        return Status::failed_precondition(
            "one or more runtime bindings failed",
            "expr_runtime");
    }

    return {};
}

} // namespace

const char* binding_failure_reason_name(BindingFailureReason reason) {
    switch (reason) {
    case BindingFailureReason::None: return "none";
    case BindingFailureReason::Compile: return "compile";
    case BindingFailureReason::Dependency: return "dependency";
    case BindingFailureReason::Resolve: return "resolve";
    case BindingFailureReason::Evaluate: return "evaluate";
    case BindingFailureReason::Recovery: return "recovery";
    }
    return "unknown";
}

RuntimeHealthReport make_runtime_health_report(const RuntimeStore& store) {
    RuntimeHealthReport report;
    report.last_summary = store.last_summary();
    report.diagnostics = store.diagnostics();

    auto snapshots = store.snapshots();
    std::sort(snapshots.begin(),
              snapshots.end(),
              [](const BindingStateSnapshot& lhs, const BindingStateSnapshot& rhs) {
                  return address_to_string(lhs.address) < address_to_string(rhs.address);
              });

    report.bindings.reserve(snapshots.size());
    report.total_bindings = static_cast<i32>(snapshots.size());

    for (const auto& snapshot : snapshots) {
        RuntimeBindingHealth binding;
        binding.address = snapshot.address;
        binding.alias = snapshot.alias;
        binding.status = snapshot.last_status;
        binding.last_failure_reason = snapshot.last_failure_reason;
        binding.enabled = snapshot.enabled;
        binding.compiled = snapshot.compiled;
        binding.needs_recovery = snapshot.needs_recovery;
        binding.recoverable = snapshot.recoverable;
        binding.has_last_context = snapshot.has_last_context;
        binding.evaluation_count = snapshot.evaluation_count;
        binding.recovery_count = snapshot.recovery_count;

        if (binding.compiled) {
            ++report.compiled_bindings;
        }
        if (!binding.enabled) {
            ++report.disabled_bindings;
        }
        if (binding.needs_recovery) {
            ++report.bindings_needing_recovery;
        }
        if (!binding.status.ok() || binding.last_failure_reason != BindingFailureReason::None) {
            ++report.failed_bindings;
        }
        if (binding.recovery_count > 0) {
            ++report.recovered_bindings;
            report.total_recovery_count += binding.recovery_count;
        }

        report.bindings.push_back(std::move(binding));
    }

    for (const auto& diagnostic : report.diagnostics) {
        if (!diagnostic.status.ok() || diagnostic.severity == DiagnosticSeverity::Error) {
            report.has_errors = true;
            break;
        }
    }

    if (!report.has_errors) {
        report.has_errors =
            report.failed_bindings > 0 || !report.last_summary.status.ok();
    }
    report.recovery_required = report.bindings_needing_recovery > 0;
    report.status = first_failing_status(report);
    return report;
}

} // namespace hola::expr
