# Benchmarking Guide | 基准测试指南

## Table of Contents | 目录

1. [Writing Benchmarks](#writing-benchmarks) | 编写基准测试
2. [Result Interpretation](#result-interpretation) | 结果解读
3. [Performance Comparison](#performance-comparison) | 性能对比
4. [Common Pitfalls](#common-pitfalls) | 常见陷阱

---

## Writing Benchmarks | 编写基准测试

### Basic Benchmark Structure | 基本基准测试结构

```cpp
#include <chrono>
#include <iostream>

class Timer {
    std::chrono::high_resolution_clock::time_point start;
    const char* name;
    
public:
    Timer(const char* name) : name(name) {
        start = std::chrono::high_resolution_clock::now();
    }
    
    ~Timer() {
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
            end - start).count();
        std::cout << name << ": " << duration << " us\n";
    }
};

void benchmark_function() {
    Timer t("MyFunction");
    my_function();
}
```

### Using Google Benchmark | 使用Google Benchmark

```cpp
#include <benchmark/benchmark.h>

// Simple benchmark | 简单基准测试
static void BM_VectorAdd(benchmark::State& state) {
    int n = state.range(0);
    std::vector<float> a(n, 1.0f);
    std::vector<float> b(n, 2.0f);
    std::vector<float> c(n);
    
    for (auto _ : state) {
        vector_add(a.data(), b.data(), c.data(), n);
    }
    
    // Report throughput | 报告吞吐量
    state.SetItemsProcessed(state.iterations() * n);
    state.SetBytesProcessed(state.iterations() * n * 3 * sizeof(float));
}

// Register benchmark with different sizes | 注册不同大小的基准测试
BENCHMARK(BM_VectorAdd)->Range(1<<10, 1<<20);

// Benchmark with custom arguments | 带自定义参数的基准测试
static void BM_MatrixMultiply(benchmark::State& state) {
    int N = state.range(0);
    std::vector<float> A(N*N), B(N*N), C(N*N);
    
    for (auto _ : state) {
        matmul(A.data(), B.data(), C.data(), N);
    }
    
    // Report FLOPS | 报告FLOPS
    double flops = 2.0 * N * N * N;  // 2n^3 operations
    state.counters["GFLOPS"] = benchmark::Counter(
        flops, benchmark::Counter::kIsIterationInvariantRate, 
        benchmark::Counter::kIs1000);
}

BENCHMARK(BM_MatrixMultiply)->Arg(64)->Arg(128)->Arg(256)->Arg(512);

BENCHMARK_MAIN();
```

### Benchmark Best Practices | 基准测试最佳实践

```cpp
// 1. Warm up before measurement | 1. 测量前预热
static void BM_WithWarmup(benchmark::State& state) {
    // Warm up | 预热
    for (int i = 0; i < 10; i++) {
        my_function();
    }
    
    // Actual benchmark | 实际基准测试
    for (auto _ : state) {
        my_function();
    }
}

// 2. Prevent compiler optimization | 2. 防止编译器优化
static void BM_PreventOptimization(benchmark::State& state) {
    std::vector<float> data(1000);
    
    for (auto _ : state) {
        float result = compute(data.data(), 1000);
        benchmark::DoNotOptimize(result);  // Prevent optimization
        benchmark::ClobberMemory();        // Prevent reordering
    }
}

// 3. Measure setup time separately | 3. 单独测量设置时间
static void BM_SeparateSetup(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        auto data = setup_data();  // Not measured
        state.ResumeTiming();
        
        process(data);  // Measured
    }
}

// 4. Use fixtures for complex setup | 4. 对复杂设置使用fixture
class MyFixture : public benchmark::Fixture {
public:
    std::vector<float> data;
    
    void SetUp(const ::benchmark::State& state) {
        data.resize(state.range(0));
        initialize_data(data);
    }
    
    void TearDown(const ::benchmark::State& state) {
        data.clear();
    }
};

BENCHMARK_F(MyFixture, ProcessData)(benchmark::State& state) {
    for (auto _ : state) {
        process(data.data(), data.size());
    }
}

BENCHMARK_REGISTER_F(MyFixture, ProcessData)->Range(1<<10, 1<<20);
```

### Statistical Significance | 统计显著性

```cpp
// Run multiple iterations for statistical validity
// 运行多次迭代以获得统计有效性
static void BM_Statistical(benchmark::State& state) {
    for (auto _ : state) {
        my_function();
    }
}

// Configure iterations and repetitions | 配置迭代和重复
BENCHMARK(BM_Statistical)
    ->MinIterations(100)      // At least 100 iterations
    ->Repetitions(10)         // Repeat 10 times
    ->ReportAggregatesOnly(); // Show mean/stddev only
```

---

## Result Interpretation | 结果解读

### Understanding Benchmark Output | 理解基准测试输出

```
Benchmark                Time        CPU   Iterations
---------------------------------------------------------
BM_VectorAdd/1024      156 ns      156 ns   4480000
BM_VectorAdd/4096      623 ns      623 ns   1120000
BM_VectorAdd/16384    2489 ns     2489 ns    280000

解读:
- Time: Wall clock time | 挂钟时间
- CPU: CPU time | CPU时间
- Iterations: Number of runs | 运行次数
```

### Calculating Performance Metrics | 计算性能指标

```cpp
// Throughput (items/second) | 吞吐量（项/秒）
double throughput = items_processed / time_seconds;

// Bandwidth (GB/s) | 带宽（GB/s）
double bandwidth = bytes_transferred / (time_seconds * 1e9);

// FLOPS (floating-point operations per second) | FLOPS（每秒浮点运算数）
double flops = operations / time_seconds;

// Latency (time per operation) | 延迟（每次操作时间）
double latency = time_seconds / operations;

// Speedup | 加速比
double speedup = baseline_time / optimized_time;

// Efficiency | 效率
double efficiency = speedup / num_processors;
```

### Example: Matrix Multiplication Analysis | 示例：矩阵乘法分析

```cpp
void analyze_matmul_performance(int N, double time_seconds) {
    // Theoretical peak performance | 理论峰值性能
    double cpu_freq = 3.0e9;           // 3 GHz
    int simd_width = 8;                // AVX2: 8 floats
    int fma_per_cycle = 2;             // 2 FMA units
    double peak_gflops = cpu_freq * simd_width * fma_per_cycle / 1e9;
    
    // Actual performance | 实际性能
    double flops = 2.0 * N * N * N;
    double actual_gflops = flops / (time_seconds * 1e9);
    
    // Efficiency | 效率
    double efficiency = actual_gflops / peak_gflops;
    
    printf("Matrix size: %d x %d\n", N, N);
    printf("Time: %.3f ms\n", time_seconds * 1000);
    printf("Performance: %.2f GFLOPS\n", actual_gflops);
    printf("Peak: %.2f GFLOPS\n", peak_gflops);
    printf("Efficiency: %.1f%%\n", efficiency * 100);
    
    // Memory bandwidth analysis | 内存带宽分析
    double bytes = 3.0 * N * N * sizeof(float);  // Read A, B, write C
    double bandwidth = bytes / (time_seconds * 1e9);
    printf("Bandwidth: %.2f GB/s\n", bandwidth);
}
```

### Roofline Analysis | 屋顶线分析

```cpp
// Determine if compute-bound or memory-bound
// 确定是计算受限还是内存受限

void roofline_analysis(double flops, double bytes, double time) {
    // Arithmetic intensity | 算术强度
    double ai = flops / bytes;
    
    // System parameters | 系统参数
    double peak_flops = 48e9;      // 48 GFLOPS
    double peak_bandwidth = 25e9;  // 25 GB/s
    
    // Ridge point | 脊点
    double ridge_point = peak_flops / peak_bandwidth;
    
    // Actual performance | 实际性能
    double actual_flops = flops / time;
    double actual_bandwidth = bytes / time;
    
    printf("Arithmetic Intensity: %.2f FLOP/byte\n", ai);
    printf("Ridge Point: %.2f FLOP/byte\n", ridge_point);
    
    if (ai < ridge_point) {
        printf("Status: MEMORY-BOUND\n");
        printf("Optimization: Improve cache locality, reduce memory traffic\n");
    } else {
        printf("Status: COMPUTE-BOUND\n");
        printf("Optimization: Use SIMD, improve ILP, better algorithms\n");
    }
}
```

---

## Performance Comparison | 性能对比

### Comparing Implementations | 比较实现

```cpp
#include <benchmark/benchmark.h>

// Baseline implementation | 基线实现
static void BM_Baseline(benchmark::State& state) {
    int n = state.range(0);
    std::vector<float> data(n);
    
    for (auto _ : state) {
        baseline_implementation(data.data(), n);
    }
}

// Optimized implementation | 优化实现
static void BM_Optimized(benchmark::State& state) {
    int n = state.range(0);
    std::vector<float> data(n);
    
    for (auto _ : state) {
        optimized_implementation(data.data(), n);
    }
}

BENCHMARK(BM_Baseline)->Range(1<<10, 1<<20);
BENCHMARK(BM_Optimized)->Range(1<<10, 1<<20);
```

### Comparative Analysis Script | 对比分析脚本

```python
import json
import matplotlib.pyplot as plt

def compare_benchmarks(baseline_file, optimized_file):
    """Compare two benchmark results"""
    with open(baseline_file) as f:
        baseline = json.load(f)
    with open(optimized_file) as f:
        optimized = json.load(f)
    
    # Extract data | 提取数据
    sizes = []
    baseline_times = []
    optimized_times = []
    speedups = []
    
    for b, o in zip(baseline['benchmarks'], optimized['benchmarks']):
        sizes.append(b['name'].split('/')[-1])
        baseline_times.append(b['cpu_time'])
        optimized_times.append(o['cpu_time'])
        speedups.append(b['cpu_time'] / o['cpu_time'])
    
    # Plot comparison | 绘制对比图
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 5))
    
    # Time comparison | 时间对比
    x = range(len(sizes))
    ax1.plot(x, baseline_times, 'o-', label='Baseline')
    ax1.plot(x, optimized_times, 's-', label='Optimized')
    ax1.set_xlabel('Problem Size')
    ax1.set_ylabel('Time (ns)')
    ax1.set_xticks(x)
    ax1.set_xticklabels(sizes)
    ax1.legend()
    ax1.set_title('Performance Comparison')
    ax1.set_yscale('log')
    
    # Speedup | 加速比
    ax2.bar(x, speedups)
    ax2.axhline(y=1.0, color='r', linestyle='--', label='No speedup')
    ax2.set_xlabel('Problem Size')
    ax2.set_ylabel('Speedup')
    ax2.set_xticks(x)
    ax2.set_xticklabels(sizes)
    ax2.legend()
    ax2.set_title('Speedup')
    
    plt.tight_layout()
    plt.savefig('benchmark_comparison.png')
    
    # Print summary | 打印摘要
    print("Performance Comparison Summary:")
    print(f"Average speedup: {sum(speedups)/len(speedups):.2f}x")
    print(f"Max speedup: {max(speedups):.2f}x")
    print(f"Min speedup: {min(speedups):.2f}x")
```

### Scaling Analysis | 扩展性分析

```cpp
// Strong scaling: fixed problem size, varying processors
// 强扩展: 固定问题大小，变化处理器数
void strong_scaling_benchmark() {
    const int N = 10000;
    std::vector<int> num_threads = {1, 2, 4, 8, 16};
    
    for (int threads : num_threads) {
        omp_set_num_threads(threads);
        
        auto start = std::chrono::high_resolution_clock::now();
        parallel_computation(N);
        auto end = std::chrono::high_resolution_clock::now();
        
        double time = std::chrono::duration<double>(end - start).count();
        double speedup = baseline_time / time;
        double efficiency = speedup / threads;
        
        printf("Threads: %2d, Time: %.3f s, Speedup: %.2fx, Efficiency: %.1f%%\n",
               threads, time, speedup, efficiency * 100);
    }
}

// Weak scaling: problem size scales with processors
// 弱扩展: 问题大小随处理器数扩展
void weak_scaling_benchmark() {
    const int N_per_thread = 1000;
    std::vector<int> num_threads = {1, 2, 4, 8, 16};
    
    double baseline_time = 0;
    
    for (int threads : num_threads) {
        int N = N_per_thread * threads;
        omp_set_num_threads(threads);
        
        auto start = std::chrono::high_resolution_clock::now();
        parallel_computation(N);
        auto end = std::chrono::high_resolution_clock::now();
        
        double time = std::chrono::duration<double>(end - start).count();
        
        if (threads == 1) {
            baseline_time = time;
        }
        
        double efficiency = baseline_time / time;
        
        printf("Threads: %2d, Size: %5d, Time: %.3f s, Efficiency: %.1f%%\n",
               threads, N, time, efficiency * 100);
    }
}
```

---

## Common Pitfalls | 常见陷阱

### Pitfall 1: Compiler Optimizations | 陷阱1: 编译器优化

```cpp
// Bad: Compiler optimizes away the computation | 差: 编译器优化掉计算
static void BM_OptimizedAway(benchmark::State& state) {
    for (auto _ : state) {
        int result = 2 + 2;  // Computed at compile time!
    }
}

// Good: Prevent optimization | 好: 防止优化
static void BM_NotOptimizedAway(benchmark::State& state) {
    volatile int a = 2;
    volatile int b = 2;
    
    for (auto _ : state) {
        int result = a + b;
        benchmark::DoNotOptimize(result);
    }
}
```

### Pitfall 2: Cold Cache | 陷阱2: 冷缓存

```cpp
// Bad: First iteration has cold cache | 差: 第一次迭代有冷缓存
static void BM_ColdCache(benchmark::State& state) {
    std::vector<float> data(1000000);
    
    for (auto _ : state) {
        process(data.data(), data.size());  // First iteration is slow!
    }
}

// Good: Warm up cache | 好: 预热缓存
static void BM_WarmCache(benchmark::State& state) {
    std::vector<float> data(1000000);
    
    // Warm up | 预热
    process(data.data(), data.size());
    
    for (auto _ : state) {
        process(data.data(), data.size());
    }
}
```

### Pitfall 3: Including Setup Time | 陷阱3: 包含设置时间

```cpp
// Bad: Measures allocation time | 差: 测量分配时间
static void BM_WithSetup(benchmark::State& state) {
    for (auto _ : state) {
        std::vector<float> data(1000000);  // Allocation measured!
        process(data.data(), data.size());
    }
}

// Good: Exclude setup time | 好: 排除设置时间
static void BM_WithoutSetup(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        std::vector<float> data(1000000);  // Not measured
        state.ResumeTiming();
        
        process(data.data(), data.size());  // Only this is measured
    }
}
```

### Pitfall 4: Insufficient Iterations | 陷阱4: 迭代次数不足

```cpp
// Bad: Too few iterations, high variance | 差: 迭代太少，方差大
static void BM_FewIterations(benchmark::State& state) {
    for (auto _ : state) {
        expensive_function();
    }
}
// Result: 1000 ns ± 500 ns (50% variance!)

// Good: Sufficient iterations | 好: 足够的迭代
static void BM_ManyIterations(benchmark::State& state) {
    for (auto _ : state) {
        expensive_function();
    }
}
BENCHMARK(BM_ManyIterations)->MinIterations(1000);
// Result: 1000 ns ± 10 ns (1% variance)
```

### Pitfall 5: System Noise | 陷阱5: 系统噪声

```bash
# Bad: Run with other processes | 差: 与其他进程一起运行
./benchmark

# Good: Isolate benchmark | 好: 隔离基准测试
# 1. Disable CPU frequency scaling | 1. 禁用CPU频率缩放
sudo cpupower frequency-set --governor performance

# 2. Pin to specific CPU | 2. 固定到特定CPU
taskset -c 0 ./benchmark

# 3. Increase priority | 3. 提高优先级
sudo nice -n -20 ./benchmark

# 4. Disable turbo boost | 4. 禁用睿频
echo 1 | sudo tee /sys/devices/system/cpu/intel_pstate/no_turbo
```

---

## Benchmark Suite Example | 基准测试套件示例

### Complete Benchmark Suite | 完整基准测试套件

```cpp
#include <benchmark/benchmark.h>
#include <vector>
#include <algorithm>

// Vector operations | 向量运算
static void BM_VectorAdd(benchmark::State& state) {
    int n = state.range(0);
    std::vector<float> a(n, 1.0f), b(n, 2.0f), c(n);
    
    for (auto _ : state) {
        vector_add(a.data(), b.data(), c.data(), n);
    }
    
    state.SetItemsProcessed(state.iterations() * n);
    state.SetBytesProcessed(state.iterations() * n * 3 * sizeof(float));
}
BENCHMARK(BM_VectorAdd)->RangeMultiplier(4)->Range(1<<10, 1<<20);

// Matrix operations | 矩阵运算
static void BM_MatMul(benchmark::State& state) {
    int N = state.range(0);
    std::vector<float> A(N*N), B(N*N), C(N*N);
    
    for (auto _ : state) {
        matmul(A.data(), B.data(), C.data(), N);
    }
    
    double flops = 2.0 * N * N * N;
    state.counters["GFLOPS"] = benchmark::Counter(
        flops, benchmark::Counter::kIsIterationInvariantRate,
        benchmark::Counter::kIs1000);
}
BENCHMARK(BM_MatMul)->Arg(64)->Arg(128)->Arg(256)->Arg(512);

// Sorting | 排序
static void BM_Sort(benchmark::State& state) {
    int n = state.range(0);
    std::vector<int> data(n);
    
    for (auto _ : state) {
        state.PauseTiming();
        std::generate(data.begin(), data.end(), std::rand);
        state.ResumeTiming();
        
        std::sort(data.begin(), data.end());
    }
    
    state.SetComplexityN(n);
}
BENCHMARK(BM_Sort)->RangeMultiplier(2)->Range(1<<10, 1<<20)->Complexity();

// Memory bandwidth | 内存带宽
static void BM_MemoryBandwidth(benchmark::State& state) {
    int n = state.range(0);
    std::vector<char> src(n), dst(n);
    
    for (auto _ : state) {
        memcpy(dst.data(), src.data(), n);
    }
    
    state.SetBytesProcessed(state.iterations() * n);
}
BENCHMARK(BM_MemoryBandwidth)->Range(1<<10, 1<<30);

BENCHMARK_MAIN();
```

### Running and Analyzing | 运行和分析

```bash
# Compile | 编译
g++ -O3 -march=native benchmark.cpp -lbenchmark -lpthread -o benchmark

# Run with JSON output | 运行并输出JSON
./benchmark --benchmark_format=json > results.json

# Run with specific filter | 运行特定过滤器
./benchmark --benchmark_filter=VectorAdd

# Run with repetitions | 运行并重复
./benchmark --benchmark_repetitions=10

# Compare two runs | 比较两次运行
./benchmark --benchmark_out=baseline.json
# ... make changes ...
./benchmark --benchmark_out=optimized.json
python compare.py baseline.json optimized.json
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **Warm Up**: Always warm up before measurement
   **预热**: 测量前总是预热

2. **Prevent Optimization**: Use DoNotOptimize and ClobberMemory
   **防止优化**: 使用DoNotOptimize和ClobberMemory

3. **Statistical Validity**: Run sufficient iterations
   **统计有效性**: 运行足够的迭代

4. **Isolate**: Minimize system noise
   **隔离**: 最小化系统噪声

5. **Metrics**: Report throughput, bandwidth, FLOPS
   **指标**: 报告吞吐量、带宽、FLOPS

### Benchmark Checklist | 基准测试检查清单

- [ ] Warm up before measurement | 测量前预热
- [ ] Prevent compiler optimization | 防止编译器优化
- [ ] Exclude setup time | 排除设置时间
- [ ] Run sufficient iterations | 运行足够的迭代
- [ ] Isolate from system noise | 与系统噪声隔离
- [ ] Report relevant metrics | 报告相关指标
- [ ] Compare with baseline | 与基线比较
- [ ] Analyze scaling behavior | 分析扩展行为
- [ ] Document test environment | 记录测试环境
- [ ] Automate in CI/CD | 在CI/CD中自动化

---

**Performance optimization is an iterative process. Profile, optimize, benchmark, repeat!**

**性能优化是一个迭代过程。分析、优化、基准测试、重复！**
