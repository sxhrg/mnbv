#include "hola/automation/script_api.h"
#include "hola/automation/script_engine.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace hola;
using namespace hola::automation;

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

void require_close(f64 actual,
                   f64 expected,
                   f64 tolerance,
                   const std::string& message) {
    if (std::fabs(actual - expected) > tolerance) {
        fail(message + ": expected " + std::to_string(expected) +
             ", got " + std::to_string(actual));
    }
}

template <typename T>
T require_ok(Result<T> result, const std::string& message) {
    if (!result.ok()) {
        fail(message + ": " + result.error().to_string());
    }
    return std::move(result).value();
}

void assert_basic_execution() {
    ScriptEngine engine;
    engine.set_variable("seed", 3.0);

    const auto result = require_ok(
        engine.execute("var total = seed + 4; print(total); total;"),
        "basic execution");

    require_close(value_to_number(result), 7.0, 1e-9, "basic expression result mismatch");
    require(engine.output().size() == 1, "print should capture one output line");
    require(engine.output().front() == "7", "print output mismatch");

    const auto total = require_ok(engine.get_variable("total"), "read top-level variable");
    require_close(value_to_number(total), 7.0, 1e-9, "stored top-level variable mismatch");
}

void assert_native_registration() {
    ScriptEngine engine;
    engine.register_function("native.double", [](const std::vector<Value>& args) -> Result<Value> {
        if (args.empty()) {
            return Status::invalid_argument("native.double expects one argument", "script_engine_smoke");
        }
        return Value{value_to_number(args[0]) * 2.0};
    });

    const auto result = require_ok(engine.execute("native.double(21) + 1;"), "native function call");
    require_close(value_to_number(result), 43.0, 1e-9, "native function result mismatch");
}

void assert_string_helpers() {
    ScriptEngine engine;

    const auto len_result = require_ok(engine.execute("len(\"hola\") + 2;"), "len helper");
    require_close(value_to_number(len_result), 6.0, 1e-9, "len helper mismatch");

    const auto type_result = require_ok(engine.execute("type(\"hola\");"), "type helper");
    require(value_is_string(type_result), "type helper should return a string");
    require(value_to_string(type_result) == "string", "type helper result mismatch");
}

void assert_control_flow_and_scope() {
    ScriptEngine engine;

    const auto result = require_ok(
        engine.execute("var sum = 0; var i = 0; while (i < 4) { sum = sum + i; i = i + 1; } sum;"),
        "while loop execution");

    require_close(value_to_number(result), 6.0, 1e-9, "while loop result mismatch");
    const auto stored_sum = require_ok(engine.get_variable("sum"), "read while loop sum");
    require_close(value_to_number(stored_sum), 6.0, 1e-9, "while loop sum persistence mismatch");
}

void assert_functions_and_arrays() {
    ScriptEngine engine;

    const auto result = require_ok(
        engine.execute("fn twice(v) { return v * 2; } var items = [1, 2, 3]; twice(items[1]) + len(items);"),
        "function and array execution");

    require_close(value_to_number(result), 7.0, 1e-9, "function and array result mismatch");

    const auto top_level_return = require_ok(engine.execute("return 9;"), "top-level return");
    require_close(value_to_number(top_level_return), 9.0, 1e-9, "top-level return mismatch");
}

void assert_script_api_bridge() {
    ScriptAPI::instance().clear();
    ScriptAPI::instance().register_builtins();
    ScriptAPI::instance().register_function({
        "math.double",
        "Double an integer value",
        "math",
        {"value"},
        {"int"},
        "int",
        [](const std::vector<ScriptValue>& args) -> Result<ScriptValue> {
            return ScriptValue{static_cast<i64>(script_to_int(args.empty() ? ScriptValue{} : args[0]) * 2)};
        }
    });

    ScriptEngine engine;

    const auto version = require_ok(engine.execute("app.version();"), "script api builtins");
    require(value_is_string(version), "app.version should return a string");
    require(value_to_string(version) == "1.0.0", "app.version return mismatch");

    const auto doubled = require_ok(engine.execute("math.double(21);"), "script api custom call");
    require_close(value_to_number(doubled), 42.0, 1e-9, "custom script api mismatch");
}

} // namespace

int main() {
    assert_basic_execution();
    assert_native_registration();
    assert_string_helpers();
    assert_control_flow_and_scope();
    assert_functions_and_arrays();
    assert_script_api_bridge();
    std::cout << "script_engine_smoke_ok" << std::endl;
    return 0;
}
