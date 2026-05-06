# Performance Analysis Guide | 性能分析指南

## Table of Contents | 目录

1. [Profiling Tools](#profiling-tools) | 性能分析工具
2. [Hotspot Identification](#hotspot-identification) | 热点识别
3. [Bottleneck Analysis](#bottleneck-analysis) | 瓶颈分析
4. [Performance Regression Detection](#performance-regression-detection) | 性能回归检测

---

## Profiling Tools | 性能分析工具

### Linux Perf | Linux Perf

```bash
# Record performance data | 记录性能数据
perf record -g ./program

# View report | 查看报告
perf report

# Record specific events | 记录特定事件
perf record -e cycles,instructions,cache-misses ./program

# System-wide profiling | 系统范围分析
perf record -a -g sleep 10

# Flame graph generation | 生成火焰图
perf record -F 99 -g ./program
perf script | stackcollapse-perf.pl | flamegraph.pl > flamegraph.svg
```

### perf stat | perf统计

```bash
# Basic statistics | 基本统计
perf stat ./program

# Detailed statistics | 详细统计
perf stat -d ./program

# Custom events | 自定义事件
perf stat -e cycles,instructions,cache-references,cache-misses,\
branches,branch-misses ./program

# Example output | 示例输出:
# Performance counter stats for './program':
#
#   1,234,567,890  cycles
#     987,654,321  instructions    # 0.80 insn per cycle
#      12,345,678  cache-references
#         123,456  cache-misses    # 1.0% of all cache refs
```

### gprof | gprof

```bash
# Compile with profiling | 使用分析编译
g++ -pg -O2 program.cpp -o program

# Run program | 运行程序
./program

# Generate report | 生成报告
gprof program gmon.out > analysis.txt

# Flat profile shows time per function
# 平面配置文件显示每个函数的时间
# Call graph shows caller/callee relationships
# 调用图显示调用者/被调用者关系
```

### Valgrind Callgrind | Valgrind Callgrind

```bash
# Profile with callgrind | 使用callgrind分析
valgrind --tool=callgrind ./program

# Visualize with kcachegrind | 使用kcachegrind可视化
kcachegrind callgrind.out.12345

# Cache simulation | 缓存模拟
valgrind --tool=cachegrind ./program
cg_annotate cachegrind.out.12345
```

### Intel VTune | Intel VTune

```bash
# Hotspot analysis | 热点分析
vtune -collect hotspots ./program

# Microarchitecture analysis | 微架构分析
vtune -collect uarch-exploration ./program

# Memory access analysis | 内存访问分析
vtune -collect memory-access ./program

# View results | 查看结果
vtune-gui
```

### NVIDIA Nsight | NVIDIA Nsight

```bash
# Profile CUDA kernel | 分析CUDA核函数
ncu --set full -o profile ./cuda_program

# Timeline analysis | 时间线分析
nsys profile -o timeline ./cuda_program

# View in GUI | 在GUI中查看
ncu-ui profile.ncu-rep
nsys-ui timeline.qdrep
```

---

## Hotspot Identification | 热点识别

### CPU Profiling Example | CPU分析示例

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

void analyze_performance() {
    {
        Timer t("Function A");
        function_a();  // 10 ms
    }
    
    {
        Timer t("Function B");
        function_b();  // 100 ms  ← Hotspot!
    }
    
    {
        Timer t("Function C");
        function_c();  // 5 ms
    }
}
```

### Sampling Profiler | 采样分析器

```cpp
// Simple sampling profiler | 简单采样分析器
#include <signal.h>
#include <unordered_map>
#include <execinfo.h>

std::unordered_map<void*, int> sample_counts;

void sample_handler(int sig) {
    void* buffer[64];
    int nptrs = backtrace(buffer, 64);
    
    if (nptrs > 0) {
        sample_counts[buffer[0]]++;
    }
}

void start_profiling() {
    struct sigaction sa;
    sa.sa_handler = sample_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGPROF, &sa, nullptr);
    
    struct itimerval timer;
    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = 1000;  // 1ms
    timer.it_value = timer.it_interval;
    setitimer(ITIMER_PROF, &timer, nullptr);
}

void stop_profiling() {
    struct itimerval timer = {};
    setitimer(ITIMER_PROF, &timer, nullptr);
    
    // Print top functions | 打印顶部函数
    for (auto& [addr, count] : sample_counts) {
        printf("%p: %d samples\n", addr, count);
    }
}
```

### Instrumentation Profiling | 插桩分析

```cpp
// Function-level instrumentation | 函数级插桩
class FunctionProfiler {
    static std::unordered_map<std::string, uint64_t> call_counts;
    static std::unordered_map<std::string, uint64_t> total_time;
    
    std::string name;
    std::chrono::high_resolution_clock::time_point start;
    
public:
    FunctionProfiler(const char* name) : name(name) {
        call_counts[name]++;
        start = std::chrono::high_resolution_clock::now();
    }
    
    ~FunctionProfiler() {
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(
            end - start).count();
        total_time[name] += duration;
    }
    
    static void report() {
        printf("Function Profiling Report:\n");
        printf("%-30s %10s %15s %15s\n", 
               "Function", "Calls", "Total (ms)", "Avg (us)");
        
        for (auto& [name, count] : call_counts) {
            double total_ms = total_time[name] / 1e6;
            double avg_us = total_time[name] / (count * 1e3);
            printf("%-30s %10lu %15.3f %15.3f\n", 
                   name.c_str(), count, total_ms, avg_us);
        }
    }
};

#define PROFILE_FUNCTION() FunctionProfiler __profiler__(__FUNCTION__)

void my_function() {
    PROFILE_FUNCTION();
    // Function body | 函数体
}
```

---

## Bottleneck Analysis | 瓶颈分析

### CPU-Bound vs Memory-Bound | CPU受限vs内存受限

```bash
# Check if CPU-bound or memory-bound | 检查是CPU受限还是内存受限
perf stat -e cycles,instructions,cache-misses,LLC-load-misses ./program

# CPU-bound indicators | CPU受限指标:
# - High IPC (instructions per cycle > 1.0)
# - Low cache miss rate (< 5%)
# - High CPU utilization (> 90%)

# Memory-bound indicators | 内存受限指标:
# - Low IPC (< 0.5)
# - High cache miss rate (> 10%)
# - High memory bandwidth usage
```

### Roofline Model | 屋顶线模型

```cpp
// Measure arithmetic intensity | 测量算术强度
// AI = FLOPs / Bytes transferred
// AI = 浮点运算数 / 传输字节数

void analyze_kernel() {
    // Example: Vector addition | 示例: 向量加法
    // FLOPs: n additions = n FLOPs
    // Bytes: 3n * sizeof(float) = 12n bytes (read a, b, write c)
    // AI = n / 12n = 1/12 ≈ 0.083 FLOPs/byte
    // → Memory-bound! | → 内存受限!
    
    // Example: Matrix multiplication | 示例: 矩阵乘法
    // FLOPs: 2n^3 (n^3 multiplications + n^3 additions)
    // Bytes: 3n^2 * sizeof(float) = 12n^2 bytes
    // AI = 2n^3 / 12n^2 = n/6 FLOPs/byte
    // → Compute-bound for large n! | → 大n时计算受限!
}
```

### Identifying Bottlenecks | 识别瓶颈

```cpp
// Systematic bottleneck analysis | 系统性瓶颈分析

void bottleneck_analysis() {
    // 1. Profile to find hotspots | 1. 分析找到热点
    // Use perf, VTune, or custom profiler
    
    // 2. Analyze hotspot characteristics | 2. 分析热点特征
    // - High cache misses → Memory access pattern
    // - High branch misses → Branch prediction
    // - Low IPC → Instruction dependencies
    // - High cycles → Computation intensive
    
    // 3. Apply targeted optimizations | 3. 应用针对性优化
    // - Memory: Cache blocking, prefetching
    // - Branches: Branchless code, hints
    // - ILP: Loop unrolling, dependency breaking
    // - Compute: SIMD, algorithm optimization
}
```

### Performance Counters | 性能计数器

```cpp
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <unistd.h>

class PerfCounter {
    int fd;
    
public:
    PerfCounter(uint32_t type, uint64_t config) {
        struct perf_event_attr pe;
        memset(&pe, 0, sizeof(pe));
        pe.type = type;
        pe.size = sizeof(pe);
        pe.config = config;
        pe.disabled = 1;
        pe.exclude_kernel = 1;
        pe.exclude_hv = 1;
        
        fd = syscall(__NR_perf_event_open, &pe, 0, -1, -1, 0);
    }
    
    void start() {
        ioctl(fd, PERF_EVENT_IOC_RESET, 0);
        ioctl(fd, PERF_EVENT_IOC_ENABLE, 0);
    }
    
    void stop() {
        ioctl(fd, PERF_EVENT_IOC_DISABLE, 0);
    }
    
    uint64_t read() {
        uint64_t count;
        ::read(fd, &count, sizeof(count));
        return count;
    }
    
    ~PerfCounter() {
        close(fd);
    }
};

void measure_performance() {
    PerfCounter cycles(PERF_TYPE_HARDWARE, PERF_COUNT_HW_CPU_CYCLES);
    PerfCounter instructions(PERF_TYPE_HARDWARE, PERF_COUNT_HW_INSTRUCTIONS);
    PerfCounter cache_misses(PERF_TYPE_HARDWARE, PERF_COUNT_HW_CACHE_MISSES);
    
    cycles.start();
    instructions.start();
    cache_misses.start();
    
    // Code to measure | 要测量的代码
    compute_something();
    
    cycles.stop();
    instructions.stop();
    cache_misses.stop();
    
    uint64_t c = cycles.read();
    uint64_t i = instructions.read();
    uint64_t m = cache_misses.read();
    
    printf("Cycles: %lu\n", c);
    printf("Instructions: %lu\n", i);
    printf("IPC: %.2f\n", (double)i / c);
    printf("Cache misses: %lu\n", m);
}
```

---

## Performance Regression Detection | 性能回归检测

### Continuous Benchmarking | 持续基准测试

```cpp
// Automated performance testing | 自动化性能测试
#include <benchmark/benchmark.h>

static void BM_VectorAdd(benchmark::State& state) {
    int n = state.range(0);
    std::vector<float> a(n), b(n), c(n);
    
    for (auto _ : state) {
        vector_add(a.data(), b.data(), c.data(), n);
    }
    
    state.SetItemsProcessed(state.iterations() * n);
    state.SetBytesProcessed(state.iterations() * n * 3 * sizeof(float));
}

BENCHMARK(BM_VectorAdd)->Range(1<<10, 1<<20);

BENCHMARK_MAIN();
```

### Performance Tracking | 性能跟踪

```python
# Track performance over time | 跟踪性能随时间变化
import json
import matplotlib.pyplot as plt
from datetime import datetime

def record_benchmark(name, value):
    """Record benchmark result with timestamp"""
    data = {
        'timestamp': datetime.now().isoformat(),
        'name': name,
        'value': value
    }
    
    with open('benchmark_history.jsonl', 'a') as f:
        f.write(json.dumps(data) + '\n')

def plot_performance_history(name):
    """Plot performance over time"""
    timestamps = []
    values = []
    
    with open('benchmark_history.jsonl', 'r') as f:
        for line in f:
            data = json.loads(line)
            if data['name'] == name:
                timestamps.append(data['timestamp'])
                values.append(data['value'])
    
    plt.plot(timestamps, values)
    plt.xlabel('Time')
    plt.ylabel('Performance')
    plt.title(f'Performance History: {name}')
    plt.xticks(rotation=45)
    plt.tight_layout()
    plt.savefig(f'{name}_history.png')
```

### Regression Detection | 回归检测

```python
# Detect performance regressions | 检测性能回归
def detect_regression(current, baseline, threshold=0.05):
    """
    Detect if current performance is significantly worse than baseline
    检测当前性能是否显著差于基线
    
    Args:
        current: Current benchmark result
        baseline: Baseline benchmark result
        threshold: Regression threshold (5% by default)
    
    Returns:
        True if regression detected
    """
    regression = (baseline - current) / baseline
    
    if regression > threshold:
        print(f"⚠️  REGRESSION DETECTED!")
        print(f"   Baseline: {baseline:.2f}")
        print(f"   Current:  {current:.2f}")
        print(f"   Change:   {regression*100:.1f}% slower")
        return True
    elif regression < -threshold:
        print(f"✓ IMPROVEMENT!")
        print(f"   Baseline: {baseline:.2f}")
        print(f"   Current:  {current:.2f}")
        print(f"   Change:   {-regression*100:.1f}% faster")
    else:
        print(f"✓ No significant change")
    
    return False
```

### CI/CD Integration | CI/CD集成

```yaml
# .github/workflows/performance.yml
name: Performance Tests

on: [push, pull_request]

jobs:
  benchmark:
    runs-on: ubuntu-latest
    
    steps:
    - uses: actions/checkout@v2
    
    - name: Build
      run: |
        mkdir build && cd build
        cmake -DCMAKE_BUILD_TYPE=Release ..
        make -j$(nproc)
    
    - name: Run Benchmarks
      run: |
        cd build
        ./benchmarks --benchmark_format=json > results.json
    
    - name: Compare with Baseline
      run: |
        python scripts/compare_benchmarks.py \
          results.json \
          baseline.json \
          --threshold 0.05
    
    - name: Upload Results
      uses: actions/upload-artifact@v2
      with:
        name: benchmark-results
        path: results.json
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **Profiling**: Use perf, VTune, or Nsight to find hotspots
   **分析**: 使用perf、VTune或Nsight找到热点

2. **Hotspots**: Focus on functions consuming >10% of runtime
   **热点**: 关注消耗>10%运行时间的函数

3. **Bottlenecks**: Identify if CPU-bound or memory-bound
   **瓶颈**: 识别是CPU受限还是内存受限

4. **Regression**: Automate performance testing in CI/CD
   **回归**: 在CI/CD中自动化性能测试

5. **Metrics**: Track IPC, cache misses, bandwidth utilization
   **指标**: 跟踪IPC、缓存未命中、带宽利用率

### Profiling Workflow | 分析工作流程

```
1. Profile → Find hotspots (perf record)
2. Analyze → Understand bottleneck (perf stat)
3. Optimize → Apply targeted fixes
4. Verify → Measure improvement
5. Repeat → Iterate until satisfied

1. 分析 → 找到热点 (perf record)
2. 分析 → 理解瓶颈 (perf stat)
3. 优化 → 应用针对性修复
4. 验证 → 测量改进
5. 重复 → 迭代直到满意
```

### Best Practices Checklist | 最佳实践清单

- [ ] Profile before optimizing | 优化前先分析
- [ ] Focus on hotspots (>10% runtime) | 关注热点（>10%运行时间）
- [ ] Measure IPC and cache miss rate | 测量IPC和缓存未命中率
- [ ] Use multiple profiling tools | 使用多种分析工具
- [ ] Profile on target hardware | 在目标硬件上分析
- [ ] Automate performance testing | 自动化性能测试
- [ ] Track performance over time | 跟踪性能随时间变化
- [ ] Set regression thresholds | 设置回归阈值
- [ ] Document performance characteristics | 记录性能特征
- [ ] Compare with theoretical limits | 与理论极限比较

---

**Next**: [Best Practices](./09_best_practices.md) | [最佳实践](./09_best_practices.md)
