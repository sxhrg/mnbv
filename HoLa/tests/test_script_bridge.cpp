// test_script_bridge.cpp - ScriptBridge 单元测试
#include "test_framework.h"
#include "hola/workflow/script_bridge.h"

using namespace hola;
using namespace hola::workflow;

TEST(ScriptBridge_register_and_call) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    ScriptFunction fn;
    fn.name = "add";
    fn.description = "add two integers";
    fn.param_count = 2;
    fn.handler = [](std::span<const ScriptValue> args) -> Result<ScriptValue> {
        auto a = std::get<i64>(args[0]);
        auto b = std::get<i64>(args[1]);
        return ScriptValue{a + b};
    };

    auto st = bridge.register_function(std::move(fn));
    ASSERT_TRUE(st.ok());

    ScriptValue args[] = {ScriptValue{i64(3)}, ScriptValue{i64(7)}};
    auto result = bridge.call("add", args);
    ASSERT_TRUE(result.ok());
    ASSERT_EQ(std::get<i64>(result.value()), i64(10));
    return true;
}

TEST(ScriptBridge_find) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    ScriptFunction fn;
    fn.name = "greet";
    fn.description = "say hello";
    fn.param_count = 0;
    fn.handler = [](std::span<const ScriptValue>) -> Result<ScriptValue> {
        return ScriptValue{std::string("hello")};
    };
    bridge.register_function(std::move(fn));

    auto* found = bridge.find("greet");
    ASSERT_TRUE(found != nullptr);
    ASSERT_EQ(found->name, std::string("greet"));
    ASSERT_EQ(found->param_count, 0);

    auto* missing = bridge.find("nonexistent");
    ASSERT_TRUE(missing == nullptr);
    return true;
}

TEST(ScriptBridge_enumerate) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    for (int i = 0; i < 3; ++i) {
        ScriptFunction fn;
        fn.name = "func_" + std::to_string(i);
        fn.description = "";
        fn.param_count = 0;
        fn.handler = [](std::span<const ScriptValue>) -> Result<ScriptValue> {
            return ScriptValue{};
        };
        bridge.register_function(std::move(fn));
    }

    auto list = bridge.enumerate();
    ASSERT_EQ(static_cast<i32>(list.size()), 3);
    ASSERT_EQ(bridge.size(), 3);
    return true;
}

TEST(ScriptBridge_duplicate_name_rejected) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    auto make_fn = [](const std::string& name) {
        ScriptFunction fn;
        fn.name = name;
        fn.description = "";
        fn.param_count = 0;
        fn.handler = [](std::span<const ScriptValue>) -> Result<ScriptValue> {
            return ScriptValue{};
        };
        return fn;
    };

    ASSERT_TRUE(bridge.register_function(make_fn("dup")).ok());
    auto st = bridge.register_function(make_fn("dup"));
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::AlreadyExists);
    return true;
}

TEST(ScriptBridge_param_count_validation) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    ScriptFunction fn;
    fn.name = "need_two";
    fn.description = "";
    fn.param_count = 2;
    fn.handler = [](std::span<const ScriptValue> args) -> Result<ScriptValue> {
        return ScriptValue{std::get<i64>(args[0]) + std::get<i64>(args[1])};
    };
    bridge.register_function(std::move(fn));

    // 传入错误数量的参数
    ScriptValue one_arg[] = {ScriptValue{i64(1)}};
    auto result = bridge.call("need_two", one_arg);
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::InvalidArgument);
    return true;
}

TEST(ScriptBridge_call_not_found) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    auto result = bridge.call("ghost", {});
    ASSERT_TRUE(!result.ok());
    ASSERT_EQ(result.error().code(), StatusCode::NotFound);
    return true;
}

TEST(ScriptBridge_empty_name_rejected) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    ScriptFunction fn;
    fn.name = "";
    fn.param_count = 0;
    fn.handler = [](std::span<const ScriptValue>) -> Result<ScriptValue> {
        return ScriptValue{};
    };
    auto st = bridge.register_function(std::move(fn));
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(ScriptBridge_null_handler_rejected) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    ScriptFunction fn;
    fn.name = "bad";
    fn.param_count = 0;
    fn.handler = nullptr;
    auto st = bridge.register_function(std::move(fn));
    ASSERT_TRUE(!st.ok());
    ASSERT_EQ(st.code(), StatusCode::InvalidArgument);
    return true;
}

TEST(ScriptBridge_variadic_function) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    ScriptFunction fn;
    fn.name = "sum";
    fn.description = "sum all integers";
    fn.param_count = -1;  // 可变参数
    fn.handler = [](std::span<const ScriptValue> args) -> Result<ScriptValue> {
        i64 total = 0;
        for (const auto& a : args) total += std::get<i64>(a);
        return ScriptValue{total};
    };
    bridge.register_function(std::move(fn));

    ScriptValue args3[] = {ScriptValue{i64(1)}, ScriptValue{i64(2)}, ScriptValue{i64(3)}};
    auto r = bridge.call("sum", args3);
    ASSERT_TRUE(r.ok());
    ASSERT_EQ(std::get<i64>(r.value()), i64(6));

    // 零参数也可以
    auto r0 = bridge.call("sum", {});
    ASSERT_TRUE(r0.ok());
    ASSERT_EQ(std::get<i64>(r0.value()), i64(0));
    return true;
}

TEST(ScriptBridge_clear) {
    auto& bridge = ScriptBridge::instance();
    bridge.clear();

    ScriptFunction fn;
    fn.name = "temp";
    fn.param_count = 0;
    fn.handler = [](std::span<const ScriptValue>) -> Result<ScriptValue> {
        return ScriptValue{};
    };
    bridge.register_function(std::move(fn));
    ASSERT_EQ(bridge.size(), 1);

    bridge.clear();
    ASSERT_EQ(bridge.size(), 0);
    ASSERT_TRUE(bridge.find("temp") == nullptr);
    return true;
}
