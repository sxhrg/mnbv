// hola/workflow/script_bridge.h - 脚本桥接基元
// 为未来脚本语言绑定提供基础：统一值类型、函数注册与调用
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"

#include <functional>
#include <mutex>
#include <shared_mutex>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace hola::workflow {

// ---- 脚本值 ----
using ScriptValue = std::variant<std::monostate, bool, i64, f64, std::string>;

// ---- 脚本函数 ----
struct ScriptFunction {
    std::string name;
    std::string description;
    i32 param_count;  // -1 表示可变参数
    std::function<Result<ScriptValue>(std::span<const ScriptValue>)> handler;
};

// ---- 脚本桥接（单例，shared_mutex 保护） ----
class ScriptBridge {
public:
    static ScriptBridge& instance();

    Status register_function(ScriptFunction func);
    Result<ScriptValue> call(std::string_view name, std::span<const ScriptValue> args);
    const ScriptFunction* find(std::string_view name) const;
    std::vector<const ScriptFunction*> enumerate() const;
    i32 size() const;
    void clear();

    ScriptBridge(const ScriptBridge&) = delete;
    ScriptBridge& operator=(const ScriptBridge&) = delete;

private:
    ScriptBridge() = default;

    mutable std::shared_mutex mutex_;
    std::vector<ScriptFunction> functions_;
};

} // namespace hola::workflow
