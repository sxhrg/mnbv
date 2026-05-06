# HaLa测试框架快速入门

## 5分钟快速开始

### 1. 编译示例测试

```bash
cd /f/xunlie/xunlie/backstage-master/HaLa/csrc/tests
make all
```

### 2. 运行所有测试

```bash
make run
```

### 3. 运行单个测试

```bash
# 运行单元测试
make run-framework

# 运行基准测试
make run-benchmark

# 运行压力测试
make run-stress

# 运行回归测试
make run-regression
```

## 创建你的第一个测试

### 单元测试示例

创建文件 `my_first_test.cpp`:

```cpp
#include "hala_test_framework.hpp"

TEST(MyFirstTest, BasicAssertion) {
    ASSERT_EQ(1 + 1, 2);
}

TEST(MyFirstTest, StringTest) {
    std::string hello = "Hello";
    ASSERT_EQ(hello, "Hello");
}

int main() {
    return RUN_ALL_TESTS();
}
```

编译并运行:

```bash
g++ -std=c++14 -I. my_first_test.cpp -o my_first_test
./my_first_test
```

### 基准测试示例

创建文件 `my_first_benchmark.cpp`:

```cpp
#include "hala_benchmark.hpp"
#include <vector>

BENCHMARK(VectorPushBack) {
    std::vector<int> vec;
    for (int i = 0; i < 1000; ++i) {
        vec.push_back(i);
    }
}

int main() {
    RUN_ALL_BENCHMARKS();
    return 0;
}
```

编译并运行:

```bash
g++ -std=c++14 -I. my_first_benchmark.cpp -o my_first_benchmark
./my_first_benchmark
```

## 常用命令

```bash
# 查看帮助
make help

# 编译所有测试
make all

# 运行所有测试
make run

# 清理构建文件
make clean

# 调试构建
make debug

# 发布构建（优化）
make release

# 使用地址消毒器构建
make sanitize
```

## 框架特性一览

### 1. 单元测试框架 (`hala_test_framework.hpp`)

- ✅ 自动测试发现和注册
- ✅ 丰富的断言宏（ASSERT_EQ, ASSERT_NEAR等）
- ✅ 测试夹具支持（SetUp/TearDown）
- ✅ 彩色输出
- ✅ 详细的错误报告

### 2. 性能基准测试 (`hala_benchmark.hpp`)

- ✅ 高精度计时（纳秒级）
- ✅ 自动迭代次数调整
- ✅ 统计分析（均值、中位数、标准差）
- ✅ 内存使用跟踪
- ✅ 性能比较

### 3. 数值精度测试 (`hala_numerical_test.hpp`)

- ✅ 浮点数比较（float/double）
- ✅ 相对误差和绝对误差检查
- ✅ ULP（Unit in Last Place）比较
- ✅ 数组比较
- ✅ 可配置的容差

### 4. 参数化测试 (`hala_parameterized_test.hpp`)

- ✅ 值参数化
- ✅ 范围参数化
- ✅ 组合参数化
- ✅ 数据驱动测试

### 5. 压力测试 (`hala_stress_test.hpp`)

- ✅ 迭代压力测试
- ✅ 并发压力测试
- ✅ 时长压力测试
- ✅ 内存泄漏检测
- ✅ 大数据生成器

### 6. 回归测试 (`hala_regression_test.hpp`)

- ✅ 测试套件管理
- ✅ 测试覆盖率跟踪
- ✅ CI/CD集成（JUnit XML）
- ✅ 结果持久化
- ✅ 自动化测试运行

## 项目结构

```
csrc/tests/
├── hala_test_framework.hpp      # 单元测试框架
├── hala_benchmark.hpp            # 性能基准测试
├── hala_numerical_test.hpp       # 数值精度测试
├── hala_parameterized_test.hpp   # 参数化测试
├── hala_stress_test.hpp          # 压力测试
├── hala_regression_test.hpp      # 回归测试
├── example_framework_test.cpp    # 框架示例
├── example_benchmark_test.cpp    # 基准测试示例
├── example_stress_test.cpp       # 压力测试示例
├── example_regression_test.cpp   # 回归测试示例
├── Makefile                      # 构建脚本
├── TEST_FRAMEWORK_README.md      # 详细文档
└── QUICKSTART.md                 # 本文件
```

## 常见问题

### Q: 如何只运行特定的测试？

A: 目前框架运行所有注册的测试。要运行特定测试，可以创建单独的测试文件。

### Q: 如何调整基准测试的迭代次数？

A: 使用自定义配置：

```cpp
hala::benchmark::BenchmarkConfig config;
config.min_iterations = 100;
config.max_iterations = 10000;
runner.SetConfig(config);
```

### Q: 如何在CI/CD中使用？

A: 回归测试框架支持生成JUnit XML：

```cpp
hala::regression::CIHelper::GenerateJUnitXML(suite_result, "junit.xml");
```

### Q: 如何检测内存泄漏？

A: 使用压力测试框架：

```cpp
config.check_memory_leaks = true;
runner.SetConfig(config);
```

### Q: 浮点数比较失败怎么办？

A: 使用数值比较器并调整容差：

```cpp
hala::numerical::NumericalComparator<double> comp;
comp.SetAbsoluteTolerance(1e-10);
comp.SetRelativeTolerance(1e-8);
```

## 下一步

1. 阅读完整文档：`TEST_FRAMEWORK_README.md`
2. 查看示例代码：`example_*.cpp`
3. 为你的模块编写测试
4. 集成到CI/CD流程

## 获取帮助

- 查看详细文档：`TEST_FRAMEWORK_README.md`
- 运行 `make help` 查看所有可用命令
- 查看示例代码了解最佳实践

## 贡献

欢迎贡献新的测试用例和改进！请遵循现有的代码风格。

---

**祝测试愉快！** 🚀
