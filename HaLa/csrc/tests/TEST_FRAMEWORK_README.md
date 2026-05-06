# HaLa Test Framework Documentation

完善的C++测试框架和基准测试系统，用于HaLa项目的质量保证。

## 目录

1. [概述](#概述)
2. [单元测试框架](#单元测试框架)
3. [性能基准测试](#性能基准测试)
4. [数值精度测试](#数值精度测试)
5. [参数化测试](#参数化测试)
6. [压力测试](#压力测试)
7. [回归测试](#回归测试)
8. [编译和运行](#编译和运行)

## 概述

HaLa测试框架提供了全面的测试工具集：

- **单元测试框架** (`hala_test_framework.hpp`) - 自动测试发现、丰富的断言、测试夹具
- **性能基准测试** (`hala_benchmark.hpp`) - 高精度计时、内存统计、性能比较
- **数值精度测试** (`hala_numerical_test.hpp`) - ULP比较、相对/绝对误差检查
- **参数化测试** (`hala_parameterized_test.hpp`) - 数据驱动测试
- **压力测试** (`hala_stress_test.hpp`) - 大规模数据、并发测试、内存泄漏检测
- **回归测试** (`hala_regression_test.hpp`) - 测试覆盖率、CI/CD集成

## 单元测试框架

### 基本用法

```cpp
#include "hala_test_framework.hpp"

// 简单测试
TEST(TestSuite, TestName) {
    ASSERT_EQ(2 + 2, 4);
    ASSERT_TRUE(true);
    ASSERT_FALSE(false);
}

int main() {
    return RUN_ALL_TESTS();
}
```

### 断言宏

```cpp
// 布尔断言
ASSERT_TRUE(condition);
ASSERT_FALSE(condition);

// 相等性断言
ASSERT_EQ(expected, actual);
ASSERT_NE(val1, val2);

// 比较断言
ASSERT_LT(val1, val2);  // val1 < val2
ASSERT_LE(val1, val2);  // val1 <= val2
ASSERT_GT(val1, val2);  // val1 > val2
ASSERT_GE(val1, val2);  // val1 >= val2

// 浮点数断言
ASSERT_NEAR(expected, actual, tolerance);

// 指针断言
ASSERT_NULL(ptr);
ASSERT_NOT_NULL(ptr);
```

### 测试夹具

```cpp
class MyFixture : public hala::test::TestCase {
protected:
    void SetUp() override {
        // 初始化代码
        data = new int[100];
    }

    void TearDown() override {
        // 清理代码
        delete[] data;
    }

    int* data;
};

TEST_F(MyFixture, TestWithFixture) {
    data[0] = 42;
    ASSERT_EQ(data[0], 42);
}
```

## 性能基准测试

### 基本基准测试

```cpp
#include "hala_benchmark.hpp"

BENCHMARK(MyBenchmark) {
    // 要测试的代码
    std::vector<int> vec(1000);
    std::sort(vec.begin(), vec.end());
}

int main() {
    RUN_ALL_BENCHMARKS();
    return 0;
}
```

### 自定义配置

```cpp
hala::benchmark::BenchmarkRunner runner;
hala::benchmark::BenchmarkConfig config;

config.min_iterations = 100;
config.max_iterations = 10000;
config.warmup_iterations = 5;
config.min_time_seconds = 1.0;
config.track_memory = true;

runner.SetConfig(config);

auto result = runner.Run("MyTest", []() {
    // 测试代码
});

runner.PrintResult(result);
```

### 性能比较

```cpp
auto baseline = runner.Run("Baseline", baseline_func);
auto optimized = runner.Run("Optimized", optimized_func);
runner.CompareResults(baseline, optimized);
```

## 数值精度测试

### 浮点数比较

```cpp
#include "hala_numerical_test.hpp"

TEST(NumericalTests, FloatComparison) {
    float a = 1.0f / 3.0f;
    float b = 0.333333f;
    ASSERT_FLOAT_EQ(a, b);
}

TEST(NumericalTests, DoubleComparison) {
    double pi = 3.141592653589793;
    double approx = std::acos(-1.0);
    ASSERT_DOUBLE_EQ(pi, approx);
}
```

### 数组比较

```cpp
double expected[] = {1.0, 2.0, 3.0};
double actual[] = {1.0, 2.0, 3.0};
ASSERT_ARRAY_NEAR(expected, actual, 3, 1e-10);
```

### ULP比较

```cpp
double a = 1.0;
double b = 1.0 + std::numeric_limits<double>::epsilon();
ASSERT_ULP_NEAR(a, b, 2);  // 允许2个ULP的差异
```

### 自定义比较器

```cpp
hala::numerical::NumericalComparator<double> comp;
comp.SetAbsoluteTolerance(1e-10);
comp.SetRelativeTolerance(1e-8);
comp.SetUlpTolerance(4);

auto result = comp.Compare(expected, actual);
if (!result.passed) {
    std::cout << result.message << std::endl;
}
```

## 参数化测试

### 值参数化

```cpp
#include "hala_parameterized_test.hpp"

class MyParamTest : public hala::test::TestWithParam<int> {
};

TEST_P(MyParamTest, TestWithParam) {
    int value = GetParam();
    ASSERT_GT(value, 0);
}

INSTANTIATE_TEST_SUITE_P(
    MyTests,
    MyParamTest,
    hala::test::Values(1, 2, 3, 4, 5)
);
```

### 范围参数化

```cpp
INSTANTIATE_TEST_SUITE_P(
    RangeTests,
    MyParamTest,
    hala::test::Range(0, 100, 10)  // 0, 10, 20, ..., 90
);
```

### 组合参数化

```cpp
class MultiParamTest : public hala::test::TestWithParam<std::tuple<int, double>> {
};

TEST_P(MultiParamTest, CombinedTest) {
    int i = std::get<0>(GetParam());
    double d = std::get<1>(GetParam());
    // 测试代码
}

INSTANTIATE_TEST_SUITE_P(
    Combined,
    MultiParamTest,
    hala::test::Combine<int, double>(
        hala::test::Values(1, 2, 3),
        hala::test::Values(1.0, 2.0, 3.0)
    )
);
```

## 压力测试

### 迭代压力测试

```cpp
#include "hala_stress_test.hpp"

hala::stress::StressTestRunner runner;
hala::stress::StressTestConfig config;

config.num_iterations = 10000;
config.check_memory_leaks = true;

runner.SetConfig(config);

auto result = runner.RunIterations("MyStressTest", []() {
    // 要压力测试的代码
});

runner.PrintResult(result);
```

### 并发压力测试

```cpp
config.num_iterations = 10000;
config.num_threads = 4;

auto result = runner.RunConcurrent("ConcurrentTest", []() {
    // 线程安全的代码
});
```

### 时长压力测试

```cpp
config.duration_seconds = 60.0;  // 运行60秒

auto result = runner.RunDuration("LongRunningTest", []() {
    // 测试代码
});
```

### 大数据测试

```cpp
auto data = hala::stress::LargeDataGenerator<double>::Generate(
    1000000,  // 100万个元素
    0.0,      // 最小值
    1.0       // 最大值
);

// 使用data进行测试
```

## 回归测试

### 测试套件

```cpp
#include "hala_regression_test.hpp"

hala::regression::RegressionTestRunner runner;
runner.SetOutputDirectory("./test_results");

std::vector<std::pair<std::string, std::function<void()>>> tests = {
    {"Test1", test_func1},
    {"Test2", test_func2},
    {"Test3", test_func3}
};

runner.RunSuite("MySuite", tests);
```

### 覆盖率跟踪

```cpp
auto& coverage = runner.GetCoverageTracker();
coverage.AddFile("module.cpp", 100, 95);  // 总行数, 覆盖行数
coverage.AddFunction("module.cpp", 10, 9); // 总函数数, 覆盖函数数

coverage.PrintReport();
coverage.SaveToFile("coverage_report.txt");
```

### CI/CD集成

```cpp
// 检查是否在CI环境中运行
if (hala::regression::CIHelper::IsRunningInCI()) {
    std::cout << "Running in: " 
              << hala::regression::CIHelper::GetCISystem() 
              << std::endl;
}

// 生成JUnit XML报告
hala::regression::CIHelper::GenerateJUnitXML(
    suite_result, 
    "junit_report.xml"
);
```

### 结果持久化

```cpp
hala::regression::RegressionDatabase db;

// 保存结果
db.SaveToFile("test_results.txt");

// 加载结果
db.LoadFromFile("test_results.txt");
```

## 编译和运行

### 编译单个测试

```bash
# 使用g++
g++ -std=c++14 -I. example_framework_test.cpp -o test_framework
./test_framework

# 使用clang++
clang++ -std=c++14 -I. example_benchmark_test.cpp -o test_benchmark
./test_benchmark
```

### 编译所有测试

```bash
# 编译所有示例测试
g++ -std=c++14 -I. example_framework_test.cpp -o test_framework
g++ -std=c++14 -I. example_benchmark_test.cpp -o test_benchmark
g++ -std=c++14 -I. example_stress_test.cpp -o test_stress -pthread
g++ -std=c++14 -I. example_regression_test.cpp -o test_regression

# 运行所有测试
./test_framework
./test_benchmark
./test_stress
./test_regression
```

### Makefile示例

```makefile
CXX = g++
CXXFLAGS = -std=c++14 -Wall -Wextra -I.
LDFLAGS = -pthread

TESTS = test_framework test_benchmark test_stress test_regression

all: $(TESTS)

test_framework: example_framework_test.cpp hala_test_framework.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

test_benchmark: example_benchmark_test.cpp hala_benchmark.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

test_stress: example_stress_test.cpp hala_stress_test.hpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $< -o $@

test_regression: example_regression_test.cpp hala_regression_test.hpp
	$(CXX) $(CXXFLAGS) $< -o $@

run: all
	@echo "Running all tests..."
	./test_framework
	./test_benchmark
	./test_stress
	./test_regression

clean:
	rm -f $(TESTS)
	rm -rf test_results

.PHONY: all run clean
```

## 最佳实践

### 1. 测试组织

- 将相关测试放在同一个测试套件中
- 使用描述性的测试名称
- 每个测试应该测试一个特定的功能

### 2. 断言使用

- 优先使用特定的断言（如ASSERT_EQ而不是ASSERT_TRUE）
- 为浮点数比较使用ASSERT_NEAR或数值比较器
- 在断言失败时提供有用的错误信息

### 3. 测试夹具

- 在SetUp中初始化共享资源
- 在TearDown中清理资源
- 保持夹具简单和可重用

### 4. 基准测试

- 进行足够的预热迭代
- 运行足够长的时间以获得稳定的结果
- 比较基准时使用相同的配置

### 5. 压力测试

- 从小规模开始，逐步增加负载
- 监控内存使用情况
- 测试边界条件和极端情况

### 6. 回归测试

- 定期运行回归测试套件
- 跟踪测试覆盖率
- 将测试集成到CI/CD流程中

## 示例输出

### 单元测试输出

```
========================================
  HaLa Test Framework
========================================
Running 15 tests

[Suite] MathTests
  [TEST] Addition ... PASSED (0.05 ms)
  [TEST] Subtraction ... PASSED (0.03 ms)
  [Summary] MathTests: 2 passed

========================================
  Test Results
========================================
Total:  15 tests
Passed: 15
Failed: 0
Time:   12.50 ms
========================================
```

### 基准测试输出

```
Benchmark: VectorSort
------------------------------------------------------------
Iterations:  1000 (warmup: 3)
Mean:        125.50 μs
Median:      124.20 μs
Min:         118.30 μs
Max:         145.80 μs
Std Dev:     8.45 μs

Memory:
Allocated:   4.00 KB
Peak:        8.50 MB
------------------------------------------------------------
```

### 压力测试输出

```
Stress Test: ConcurrentTest
============================================================
Status:      PASSED
Iterations:  10000 / 10000
Threads:     4
Duration:    2.35 s
Throughput:  4255.32 iter/s

Memory:
Initial:     12.50 MB
Final:       12.52 MB
Peak:        15.80 MB
============================================================
```

## 故障排除

### 编译错误

- 确保使用C++14或更高版本
- 包含所有必要的头文件
- 对于并发测试，链接pthread库

### 测试失败

- 检查断言条件
- 验证测试数据
- 使用verbose模式获取更多信息

### 性能问题

- 减少迭代次数进行调试
- 检查内存泄漏
- 使用性能分析工具

## 许可证

本测试框架是HaLa项目的一部分。

## 贡献

欢迎贡献！请遵循项目的编码标准和测试指南。
