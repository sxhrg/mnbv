#pragma once

#include "hola/expr/runtime.h"

#include <string_view>
#include <vector>

namespace hola::expr {

const char* binding_failure_reason_name(BindingFailureReason reason);

struct RuntimeBindingHealth {
    ParameterAddress address;
    std::string alias;
    Status status;
    BindingFailureReason last_failure_reason = BindingFailureReason::None;
    bool enabled = true;
    bool compiled = false;
    bool needs_recovery = false;
    bool recoverable = true;
    bool has_last_context = false;
    u32 evaluation_count = 0;
    u32 recovery_count = 0;
};

struct RuntimeHealthReport {
    std::vector<RuntimeBindingHealth> bindings;
    std::vector<RuntimeDiagnostic> diagnostics;
    RuntimeEvaluationSummary last_summary;
    i32 total_bindings = 0;
    i32 compiled_bindings = 0;
    i32 disabled_bindings = 0;
    i32 bindings_needing_recovery = 0;
    i32 failed_bindings = 0;
    i32 recovered_bindings = 0;
    u32 total_recovery_count = 0;
    bool has_errors = false;
    bool recovery_required = false;
    Status status;
};

RuntimeHealthReport make_runtime_health_report(const RuntimeStore& store);

} // namespace hola::expr
