# Compiler Optimization Guide | 编译器优化指南

## Table of Contents | 目录

1. [Compiler Flags](#compiler-flags) | 编译器标志
2. [Link-Time Optimization](#link-time-optimization) | 链接时优化
3. [Profile-Guided Optimization](#profile-guided-optimization) | 配置文件引导优化
4. [Auto-Vectorization](#auto-vectorization) | 自动向量化

---

## Compiler Flags | 编译器标志

### GCC/Clang Optimization Levels | GCC/Clang优化级别

```bash
# No optimization (for debugging) | 无优化（用于调试）
g++ -O0 -g program.cpp -o program

# Basic optimization | 基本优化
g++ -O1 program.cpp -o program

# Recommended for production | 生产环境推荐
g++ -O2 program.cpp -o program

# Aggressive optimization | 激进优化
g++ -O3 program.cpp -o program

# Optimize for size | 优化大小
g++ -Os program.cpp -o program

# Optimize for speed (may increase size) | 优化速度（可能增加大小）
g++ -Ofast program.cpp -o program  # Enables -O3 + fast-math
```

### Architecture-Specific Flags | 架构特定标志

```bash
# Auto-detect CPU features | 自动检测CPU特性
g++ -O3 -march=native program.cpp -o program

# Specific architectures | 特定架构
g++ -O3 -march=skylake program.cpp      # Intel Skylake
g++ -O3 -march=znver2 program.cpp       # AMD Zen 2
g++ -O3 -march=armv8-a program.cpp      # ARM v8

# Enable specific instruction sets | 启用特定指令集
g++ -O3 -mavx2 -mfma program.cpp        # AVX2 + FMA
g++ -O3 -mavx512f program.cpp           # AVX-512
```

**Performance**: 20-50% speedup with -march=native  
**性能**: 使用-march=native可获得20-50%加速

### Fast Math Flags | 快速数学标志

```bash
# Enable aggressive floating-point optimizations
# 启用激进的浮点优化
g++ -O3 -ffast-math program.cpp

# Individual fast-math flags | 单独的快速数学标志
g++ -O3 -fno-math-errno \
        -fno-trapping-math \
        -ffinite-math-only \
        -fno-signed-zeros \
        -fassociative-math \
        -freciprocal-math \
        program.cpp
```

**Warning**: May reduce numerical accuracy  
**警告**: 可能降低数值精度

### Recommended Flags for HaLa | HaLa推荐标志

```bash
# Debug build | 调试构建
g++ -O0 -g -Wall -Wextra -fsanitize=address,undefined \
    program.cpp -o program_debug

# Release build | 发布构建
g++ -O3 -march=native -DNDEBUG -flto \
    -fno-exceptions -fno-rtti \
    program.cpp -o program_release

# Profile build | 性能分析构建
g++ -O2 -g -march=native -fno-omit-frame-pointer \
    program.cpp -o program_profile
```

---

## Link-Time Optimization | 链接时优化

### LTO Basics | LTO基础

```bash
# Enable LTO | 启用LTO
g++ -O3 -flto program.cpp -o program

# LTO with multiple files | 多文件LTO
g++ -O3 -flto -c file1.cpp -o file1.o
g++ -O3 -flto -c file2.cpp -o file2.o
g++ -O3 -flto file1.o file2.o -o program

# Parallel LTO (faster compilation) | 并行LTO（更快编译）
g++ -O3 -flto=8 program.cpp -o program  # Use 8 threads
```

**Performance**: 5-15% speedup from cross-file optimization  
**性能**: 跨文件优化可获得5-15%加速

### Thin LTO (Clang) | Thin LTO（Clang）

```bash
# Thin LTO: faster than full LTO, similar performance
# Thin LTO: 比完整LTO更快，性能相似
clang++ -O3 -flto=thin program.cpp -o program

# With parallel jobs | 使用并行作业
clang++ -O3 -flto=thin -Wl,--thinlto-jobs=8 program.cpp -o program
```

### LTO with CMake | 使用CMake的LTO

```cmake
# CMakeLists.txt
cmake_minimum_required(VERSION 3.9)
project(HaLa)

# Enable LTO for Release builds | 为Release构建启用LTO
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_executable(program main.cpp utils.cpp)
```

---

## Profile-Guided Optimization | 配置文件引导优化

### PGO Workflow | PGO工作流程

```bash
# Step 1: Compile with instrumentation | 步骤1: 使用插桩编译
g++ -O3 -fprofile-generate program.cpp -o program_instrumented

# Step 2: Run with representative workload | 步骤2: 使用代表性工作负载运行
./program_instrumented < typical_input.txt

# Step 3: Compile with profile data | 步骤3: 使用配置文件数据编译
g++ -O3 -fprofile-use program.cpp -o program_optimized

# Clean up profile data | 清理配置文件数据
rm -f *.gcda
```

**Performance**: 10-30% speedup from better branch prediction and inlining  
**性能**: 更好的分支预测和内联可获得10-30%加速

### PGO with Clang | 使用Clang的PGO

```bash
# Step 1: Instrumentation | 步骤1: 插桩
clang++ -O3 -fprofile-instr-generate program.cpp -o program_instrumented

# Step 2: Run and collect profile | 步骤2: 运行并收集配置文件
LLVM_PROFILE_FILE="program.profraw" ./program_instrumented

# Step 3: Convert profile data | 步骤3: 转换配置文件数据
llvm-profdata merge -output=program.profdata program.profraw

# Step 4: Compile with profile | 步骤4: 使用配置文件编译
clang++ -O3 -fprofile-instr-use=program.profdata program.cpp -o program_optimized
```

### PGO Best Practices | PGO最佳实践

```bash
# Use multiple training runs | 使用多次训练运行
for i in {1..10}; do
    LLVM_PROFILE_FILE="run_$i.profraw" ./program_instrumented < input_$i.txt
done

# Merge all profiles | 合并所有配置文件
llvm-profdata merge -output=merged.profdata run_*.profraw

# Compile with merged profile | 使用合并的配置文件编译
clang++ -O3 -fprofile-instr-use=merged.profdata program.cpp -o program
```

---

## Auto-Vectorization | 自动向量化

### Enabling Auto-Vectorization | 启用自动向量化

```bash
# GCC auto-vectorization (enabled at -O3) | GCC自动向量化（-O3启用）
g++ -O3 -ftree-vectorize -fopt-info-vec program.cpp

# Show vectorization report | 显示向量化报告
g++ -O3 -ftree-vectorize -fopt-info-vec-optimized program.cpp
g++ -O3 -ftree-vectorize -fopt-info-vec-missed program.cpp

# Clang vectorization | Clang向量化
clang++ -O3 -Rpass=loop-vectorize program.cpp
clang++ -O3 -Rpass-missed=loop-vectorize program.cpp
```

### Writing Vectorizable Code | 编写可向量化的代码

```cpp
// Good: Simple loop, easily vectorized | 好: 简单循环，易于向量化
void vectorizable(float* __restrict__ a, float* __restrict__ b, 
                  float* __restrict__ c, int n) {
    #pragma omp simd
    for (int i = 0; i < n; i++) {
        c[i] = a[i] + b[i];
    }
}

// Bad: Loop-carried dependency | 差: 循环携带依赖
void not_vectorizable(float* data, int n) {
    for (int i = 1; i < n; i++) {
        data[i] = data[i-1] + 1.0f;  // Dependency!
    }
}

// Bad: Function call in loop | 差: 循环中的函数调用
void not_vectorizable2(float* data, int n) {
    for (int i = 0; i < n; i++) {
        data[i] = complex_function(data[i]);  // Can't inline
    }
}

// Good: Inline or use intrinsics | 好: 内联或使用内建函数
void vectorizable2(float* data, int n) {
    #pragma omp simd
    for (int i = 0; i < n; i++) {
        data[i] = sqrt(data[i]);  // Compiler intrinsic
    }
}
```

### Vectorization Pragmas | 向量化编译指示

```cpp
// Force vectorization | 强制向量化
#pragma omp simd
for (int i = 0; i < n; i++) {
    c[i] = a[i] + b[i];
}

// Specify alignment | 指定对齐
#pragma omp simd aligned(a,b,c:64)
for (int i = 0; i < n; i++) {
    c[i] = a[i] + b[i];
}

// Specify vector length | 指定向量长度
#pragma omp simd simdlen(8)
for (int i = 0; i < n; i++) {
    c[i] = a[i] + b[i];
}

// Allow unsafe math optimizations | 允许不安全的数学优化
#pragma omp simd
#pragma clang loop vectorize(enable) interleave(enable)
for (int i = 0; i < n; i++) {
    c[i] = sqrt(a[i] * b[i]);
}
```

### Checking Vectorization | 检查向量化

```cpp
// Compile with vectorization report | 使用向量化报告编译
// g++ -O3 -fopt-info-vec-all program.cpp

void test_vectorization() {
    const int n = 1024;
    alignas(64) float a[n], b[n], c[n];
    
    // This should vectorize | 这应该被向量化
    #pragma omp simd
    for (int i = 0; i < n; i++) {
        c[i] = a[i] + b[i];
    }
    
    // Check assembly to verify | 检查汇编以验证
    // Look for vmovaps, vaddps (AVX), etc.
}
```

---

## Advanced Optimization Techniques | 高级优化技术

### Function Attributes | 函数属性

```cpp
// Always inline | 总是内联
__attribute__((always_inline))
inline float fast_function(float x) {
    return x * x + 1.0f;
}

// Never inline | 从不内联
__attribute__((noinline))
void debug_function() {
    // Keep for debugging | 保留用于调试
}

// Hot function (optimize aggressively) | 热函数（激进优化）
__attribute__((hot))
void critical_path() {
    // Performance-critical code | 性能关键代码
}

// Cold function (optimize for size) | 冷函数（优化大小）
__attribute__((cold))
void error_handler() {
    // Rarely executed | 很少执行
}

// Pure function (no side effects) | 纯函数（无副作用）
__attribute__((pure))
float compute(float x, float y) {
    return x * x + y * y;
}

// Const function (no side effects, no memory access)
// 常量函数（无副作用，无内存访问）
__attribute__((const))
float square(float x) {
    return x * x;
}
```

### Loop Optimization Hints | 循环优化提示

```cpp
// Unroll loop | 展开循环
#pragma GCC unroll 4
for (int i = 0; i < n; i++) {
    process(data[i]);
}

// Assume no aliasing | 假设无别名
void process(float* __restrict__ a, float* __restrict__ b, int n) {
    for (int i = 0; i < n; i++) {
        b[i] = a[i] * 2.0f;
    }
}

// Assume alignment | 假设对齐
void process_aligned(float* a, int n) {
    __builtin_assume_aligned(a, 64);
    for (int i = 0; i < n; i++) {
        a[i] *= 2.0f;
    }
}

// Assume condition | 假设条件
void process_positive(float* data, int n) {
    for (int i = 0; i < n; i++) {
        __builtin_assume(data[i] > 0);
        data[i] = sqrt(data[i]);
    }
}
```

### Whole Program Optimization | 全程序优化

```bash
# Combine LTO + PGO for maximum performance
# 结合LTO + PGO以获得最大性能

# Step 1: Instrumented build with LTO | 步骤1: 使用LTO的插桩构建
g++ -O3 -flto -fprofile-generate program.cpp -o program_instr

# Step 2: Training run | 步骤2: 训练运行
./program_instr < training_data.txt

# Step 3: Optimized build with LTO + PGO | 步骤3: 使用LTO + PGO的优化构建
g++ -O3 -flto -fprofile-use -march=native program.cpp -o program_final
```

**Performance**: 30-60% total speedup with all optimizations  
**性能**: 所有优化可获得30-60%总加速

---

## Compiler Comparison | 编译器比较

### Performance Characteristics | 性能特征

```
Compiler    | Optimization | Compile Time | Binary Size | Performance
------------|--------------|--------------|-------------|------------
GCC         | Good         | Medium       | Medium      | Good
Clang       | Good         | Fast         | Small       | Good
Intel ICC   | Excellent    | Slow         | Large       | Excellent
MSVC        | Good         | Medium       | Medium      | Good

GCC         | 良好         | 中等         | 中等        | 良好
Clang       | 良好         | 快           | 小          | 良好
Intel ICC   | 优秀         | 慢           | 大          | 优秀
MSVC        | 良好         | 中等         | 中等        | 良好
```

### Compiler-Specific Optimizations | 编译器特定优化

```bash
# Intel Compiler (best for Intel CPUs) | Intel编译器（Intel CPU最佳）
icpc -O3 -xHost -ipo -no-prec-div -fp-model fast=2 program.cpp

# GCC (good all-around) | GCC（全面良好）
g++ -O3 -march=native -flto -ffast-math program.cpp

# Clang (fast compilation, good optimization) | Clang（快速编译，良好优化）
clang++ -O3 -march=native -flto=thin program.cpp

# MSVC (Windows) | MSVC（Windows）
cl /O2 /GL /arch:AVX2 program.cpp
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **Optimization Flags**: -O3 -march=native provides 20-50% speedup
   **优化标志**: -O3 -march=native可提供20-50%加速

2. **LTO**: Cross-file optimization adds 5-15% speedup
   **LTO**: 跨文件优化增加5-15%加速

3. **PGO**: Profile-guided optimization adds 10-30% speedup
   **PGO**: 配置文件引导优化增加10-30%加速

4. **Auto-Vectorization**: Compiler can vectorize simple loops automatically
   **自动向量化**: 编译器可以自动向量化简单循环

5. **Combined**: LTO + PGO + native arch = 30-60% total speedup
   **组合**: LTO + PGO + 本地架构 = 30-60%总加速

### Recommended Build Configurations | 推荐的构建配置

```bash
# Development | 开发
g++ -O0 -g -Wall -Wextra -fsanitize=address program.cpp

# Testing | 测试
g++ -O2 -g -march=native program.cpp

# Production | 生产
g++ -O3 -march=native -flto -DNDEBUG program.cpp

# Maximum Performance | 最大性能
# 1. Profile build | 1. 配置文件构建
g++ -O3 -march=native -fprofile-generate program.cpp -o program_prof
./program_prof < training_data.txt

# 2. Optimized build | 2. 优化构建
g++ -O3 -march=native -flto -fprofile-use -DNDEBUG program.cpp -o program
```

### Best Practices Checklist | 最佳实践清单

- [ ] Use -O3 for production builds | 生产构建使用-O3
- [ ] Enable -march=native for target hardware | 为目标硬件启用-march=native
- [ ] Use LTO for multi-file projects | 多文件项目使用LTO
- [ ] Apply PGO for performance-critical applications | 性能关键应用使用PGO
- [ ] Check vectorization reports | 检查向量化报告
- [ ] Use function attributes for hot/cold paths | 对热/冷路径使用函数属性
- [ ] Profile before and after optimization | 优化前后进行分析
- [ ] Test numerical accuracy with -ffast-math | 使用-ffast-math测试数值精度
- [ ] Compare different compilers | 比较不同编译器
- [ ] Document optimization flags in build system | 在构建系统中记录优化标志

---

**Next**: [Performance Analysis](./08_performance_analysis.md) | [性能分析](./08_performance_analysis.md)
