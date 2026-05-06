// hola/workflow/script_bridge.cpp - 脚本桥接实现
#include "hola/workflow/script_bridge.h"

#include <algorithm>

namespace hola::workflow {

ScriptBridge& ScriptBridge::instance() {
    static ScriptBridge inst;
    return inst;
}

Status ScriptBridge::register_function(ScriptFunction func) {
    if (func.name.empty()) {
        return Status::invalid_argument("function name cannot be empty", "script_bridge");
    }
    if (!func.handler) {
        return Status::invalid_argument("function handler cannot be null", "script_bridge");
    }

    std::unique_lock lock(mutex_);
    for (const auto& f : functions_) {
        if (f.name == func.name) {
            return Status(StatusCode::AlreadyExists,
                          "function already registered: " + func.name, "script_bridge");
        }
    }
    functions_.push_back(std::move(func));
    return {};
}

Result<ScriptValue> ScriptBridge::call(std::string_view name, std::span<const ScriptValue> args) {
    std::shared_lock lock(mutex_);
    for (const auto& f : functions_) {
        if (f.name == name) {
            if (f.param_count >= 0 && static_cast<i32>(args.size()) != f.param_count) {
                return Status::invalid_argument(
                    "expected " + std::to_string(f.param_count) +
                    " args, got " + std::to_string(args.size()),
                    "script_bridge");
            }
            // Copy handler under shared lock, then release before calling
            auto handler = f.handler;
            lock.unlock();
            return handler(args);
        }
    }
    return Status::not_found("function not found: " + std::string(name), "script_bridge");
}

const ScriptFunction* ScriptBridge::find(std::string_view name) const {
    std::shared_lock lock(mutex_);
    for (const auto& f : functions_) {
        if (f.name == name) {
            return &f;
        }
    }
    return nullptr;
}

std::vector<const ScriptFunction*> ScriptBridge::enumerate() const {
    std::shared_lock lock(mutex_);
    std::vector<const ScriptFunction*> result;
    result.reserve(functions_.size());
    for (const auto& f : functions_) {
        result.push_back(&f);
    }
    return result;
}

i32 ScriptBridge::size() const {
    std::shared_lock lock(mutex_);
    return static_cast<i32>(functions_.size());
}

void ScriptBridge::clear() {
    std::unique_lock lock(mutex_);
    functions_.clear();
}

} // namespace hola::workflow
