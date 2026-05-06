#include "hola/core/type_meta.h"
#include "hola/expr/runtime.h"
#include "hola/expr/runtime_report.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

using namespace hola;
using namespace hola::expr;

namespace {

[[noreturn]] void fail(const std::string& message) {
    std::cerr << message << std::endl;
    std::exit(1);
}

void require(bool condition, const std::string& message) {
    if (!condition) {
        fail(message);
    }
}

void require_registered(std::string_view name) {
    const auto* meta = TypeRegistry::instance().find_by_name(name);
    require(meta != nullptr, "missing registered type: " + std::string(name));
    require(meta->version.to_string() == "1.2.0",
            "unexpected schema version for: " + std::string(name));
}

void assert_runtime_types_registered() {
    auto& registry = TypeRegistry::instance();

    RuntimeStore store;
    const size_t size_after_first_runtime = registry.size();

    require_registered("hola.expr.ParameterAddress");
    require_registered("hola.expr.DiagnosticSeverity");
    require_registered("hola.expr.BindingFailureReason");
    require_registered("hola.expr.RuntimeDiagnostic");
    require_registered("hola.expr.RuntimeBinding");
    require_registered("hola.expr.BindingStateSnapshot");
    require_registered("hola.expr.RuntimeEvaluationSummary");
    require_registered("hola.expr.RuntimeBindingHealth");
    require_registered("hola.expr.RuntimeHealthReport");

    RuntimeStore second_store;
    (void)store;
    (void)second_store;
    require(registry.size() == size_after_first_runtime,
            "runtime store auto-registration must be idempotent");

    register_runtime_types();
    require(registry.size() == size_after_first_runtime,
            "explicit expr runtime type registration must be idempotent");
}

} // namespace

int main() {
    assert_runtime_types_registered();
    return 0;
}
