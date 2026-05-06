#include "hola/expr/runtime.h"

#include "hola/core/type_meta.h"
#include "hola/expr/runtime_report.h"

#include <mutex>
#include <string_view>

namespace hola::expr {
namespace {

const SemanticVersion kExprRuntimeTypeVersion{1, 2, 0};

template <typename T>
void register_named_type(std::string_view name) {
    auto status = TypeRegistry::instance().register_type(
        make_type_meta<T>(std::string(name), kExprRuntimeTypeVersion));
    if (!status.ok() && status.code() != StatusCode::AlreadyExists) {
        // Runtime metadata registration is best-effort for expr runtime contracts.
    }
}

} // namespace

void register_runtime_types() {
    static std::once_flag once;
    std::call_once(once, []() {
        register_named_type<ParameterAddress>("hola.expr.ParameterAddress");
        register_named_type<DiagnosticSeverity>("hola.expr.DiagnosticSeverity");
        register_named_type<BindingFailureReason>("hola.expr.BindingFailureReason");
        register_named_type<RuntimeDiagnostic>("hola.expr.RuntimeDiagnostic");
        register_named_type<RuntimeBinding>("hola.expr.RuntimeBinding");
        register_named_type<BindingStateSnapshot>("hola.expr.BindingStateSnapshot");
        register_named_type<RuntimeEvaluationSummary>("hola.expr.RuntimeEvaluationSummary");
        register_named_type<RuntimeBindingHealth>("hola.expr.RuntimeBindingHealth");
        register_named_type<RuntimeHealthReport>("hola.expr.RuntimeHealthReport");
    });
}

} // namespace hola::expr
