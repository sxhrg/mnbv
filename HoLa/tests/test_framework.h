// tests/test_framework.h - 共享测试框架头文件
#pragma once

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <string>
#include <functional>

struct TestCase {
    std::string name;
    std::function<bool()> func;
};

// 全局测试注册表（非 static，外部链接）
std::vector<TestCase>& test_registry();

struct TestRegistrar {
    TestRegistrar(const char* name, std::function<bool()> func) {
        test_registry().push_back({name, std::move(func)});
    }
};

#define TEST(name) \
    static bool test_##name(); \
    static TestRegistrar reg_##name(#name, test_##name); \
    static bool test_##name()

#define ASSERT_TRUE(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "  FAIL: %s (line %d)\n", #expr, __LINE__); return false; } } while(0)

#define ASSERT_EQ(a, b) do { if ((a) != (b)) { \
    std::fprintf(stderr, "  FAIL: %s != %s (line %d)\n", #a, #b, __LINE__); return false; } } while(0)

#define ASSERT_NEAR(a, b, eps) do { if (std::abs((a) - (b)) > (eps)) { \
    std::fprintf(stderr, "  FAIL: %s ~= %s (line %d)\n", #a, #b, __LINE__); return false; } } while(0)
