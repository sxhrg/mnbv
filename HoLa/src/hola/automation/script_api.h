// hola/automation/script_api.h - Script interface foundation
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include <string>
#include <vector>
#include <functional>
#include <unordered_map>
#include <variant>

namespace hola::automation {

using namespace hola;

// Script value type
using ScriptValue = std::variant<std::monostate, bool, i64, f64, std::string>;

// A registered script function
struct ScriptFunction {
    std::string name;
    std::string description;
    std::string category;
    std::vector<std::string> param_names;
    std::vector<std::string> param_types;   // "bool", "int", "float", "string"
    std::string return_type;

    using Impl = std::function<Result<ScriptValue>(const std::vector<ScriptValue>&)>;
    Impl implementation;
};

// Script API registry
class ScriptAPI {
public:
    static ScriptAPI& instance();

    // Register a function
    void register_function(ScriptFunction func);

    // Call a function by name
    Result<ScriptValue> call(std::string_view name, const std::vector<ScriptValue>& args);

    // Query
    const ScriptFunction* find(std::string_view name) const;
    std::vector<std::string> function_names() const;
    std::vector<const ScriptFunction*> functions_in_category(std::string_view category) const;
    std::vector<std::string> categories() const;
    bool has(std::string_view name) const;

    // Register built-in API functions
    void register_builtins();

    // Generate API documentation
    std::string generate_docs() const;

    void clear();

private:
    ScriptAPI() = default;
    std::unordered_map<std::string, ScriptFunction> functions_;
};

// Helper to convert ScriptValue to typed values
bool script_to_bool(const ScriptValue& v, bool default_val = false);
i64 script_to_int(const ScriptValue& v, i64 default_val = 0);
f64 script_to_float(const ScriptValue& v, f64 default_val = 0.0);
std::string script_to_string(const ScriptValue& v, std::string_view default_val = "");

} // namespace hola::automation
