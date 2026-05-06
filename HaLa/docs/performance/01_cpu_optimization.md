# CPU Optimization Guide | CPU优化指南

## Table of Contents | 目录

1. [SIMD Vectorization](#simd-vectorization) | SIMD向量化
2. [Cache Optimization](#cache-optimization) | 缓存优化
3. [Branch Prediction](#branch-prediction) | 分支预测
4. [Instruction-Level Parallelism](#instruction-level-parallelism) | 指令级并行
5. [Performance Measurement](#performance-measurement) | 性能测量

---

## SIMD Vectorization | SIMD向量化

### Overview | 概述

SIMD (Single Instruction Multiple Data) allows processing multiple data elements in parallel using vector instructions. Modern CPUs support AVX2 (256-bit) and AVX-512 (512-bit) instructions.

SIMD（单指令多数据）允许使用向量指令并行处理多个数据元素。现代CPU支持AVX2（256位）和AVX-512（512位）指令。

### Basic SIMD Example | 基础SIMD示例

```cpp
// Scalar version (slow) | 标量版本（慢）
void add_scalar(float* a, float* b, float* c, size_t n) {
    for (size_t i = 0; i < n; i++) {
        c[i] = a[i] + b[i];
    }
}

// SIMD version using AVX2 (8x faster) | 使用AVX2的SIMD版本（快8倍）
#include <immintrin.h>

void add_simd_avx2(float* a, float* b, float* c, size_t n) {
    size_t i = 0;
    
    // Process 8 floats at a time | 一次处理8个浮点数
    for (; i + 8 <= n; i += 8) {
        __m256 va = _mm256_loadu_ps(&a[i]);
        __m256 vb = _mm256_loadu_ps(&b[i]);
        __m256 vc = _mm256_add_ps(va, vb);
        _mm256_storeu_ps(&c[i], vc);
    }
    
    // Handle remaining elements | 处理剩余元素
    for (; i < n; i++) {
        c[i] = a[i] + b[i];
    }
}
```

**Performance**: 8x speedup on AVX2, 16x on AVX-512  
**性能**: AVX2上8倍加速，AVX-512上16倍加速

### Advanced SIMD: Matrix Multiplication | 高级SIMD：矩阵乘法

```cpp
// Optimized matrix multiplication using SIMD | 使用SIMD优化的矩阵乘法
void matmul_simd(const float* A, const float* B, float* C, 
                 int M, int N, int K) {
    for (int i = 0; i < M; i++) {
        for (int j = 0; j < N; j += 8) {
            __m256 sum = _mm256_setzero_ps();
            
            for (int k = 0; k < K; k++) {
                __m256 a = _mm256_set1_ps(A[i * K + k]);
                __m256 b = _mm256_loadu_ps(&B[k * N + j]);
                sum = _mm256_fmadd_ps(a, b, sum);  // FMA: a*b+sum
            }
            
            _mm256_storeu_ps(&C[i * N + j], sum);
        }
    }
}
```

### Compiler Auto-Vectorization | 编译器自动向量化

```cpp
// Write vectorization-friendly code | 编写向量化友好的代码
void process_array(float* __restrict__ data, size_t n) {
    // Use __restrict__ to tell compiler no aliasing
    // 使用__restrict__告诉编译器无别名
    
    #pragma omp simd  // Hint to compiler | 提示编译器
    for (size_t i = 0; i < n; i++) {
        data[i] = sqrt(data[i] * 2.0f + 1.0f);
    }
}

// Compile with: g++ -O3 -march=native -ffast-math
// 编译命令: g++ -O3 -march=native -ffast-math
```

### SIMD Best Practices | SIMD最佳实践

1. **Alignment**: Align data to 32-byte (AVX2) or 64-byte (AVX-512) boundaries
   **对齐**: 将数据对齐到32字节（AVX2）或64字节（AVX-512）边界

```cpp
alignas(32) float data[1024];  // 32-byte aligned
```

2. **Avoid Unaligned Loads**: Use aligned loads when possible
   **避免非对齐加载**: 尽可能使用对齐加载

```cpp
__m256 v = _mm256_load_ps(data);   // Aligned (faster)
__m256 v = _mm256_loadu_ps(data);  // Unaligned (slower)
```

3. **Loop Unrolling**: Unroll loops to reduce overhead
   **循环展开**: 展开循环以减少开销

```cpp
for (size_t i = 0; i + 32 <= n; i += 32) {
    __m256 v0 = _mm256_loadu_ps(&a[i]);
    __m256 v1 = _mm256_loadu_ps(&a[i + 8]);
    __m256 v2 = _mm256_loadu_ps(&a[i + 16]);
    __m256 v3 = _mm256_loadu_ps(&a[i + 24]);
    // Process 4 vectors at once | 一次处理4个向量
}
```

### ARM NEON Optimization | ARM NEON优化

```cpp
#include <arm_neon.h>

void add_neon(float* a, float* b, float* c, size_t n) {
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        float32x4_t va = vld1q_f32(&a[i]);
        float32x4_t vb = vld1q_f32(&b[i]);
        float32x4_t vc = vaddq_f32(va, vb);
        vst1q_f32(&c[i], vc);
    }
    for (; i < n; i++) {
        c[i] = a[i] + b[i];
    }
}

float dot_product_neon(const float* a, const float* b, size_t n) {
    float32x4_t sum = vdupq_n_f32(0.0f);
    size_t i = 0;
    
    for (; i + 4 <= n; i += 4) {
        float32x4_t va = vld1q_f32(&a[i]);
        float32x4_t vb = vld1q_f32(&b[i]);
        sum = vmlaq_f32(sum, va, vb);
    }
    
    float result = vaddvq_f32(sum);
    for (; i < n; i++) {
        result += a[i] * b[i];
    }
    return result;
}
```

---

## Cache Optimization | 缓存优化

### Cache Hierarchy | 缓存层次结构

```
L1 Cache: 32-64 KB, 4 cycles latency    | L1缓存: 32-64 KB, 4周期延迟
L2 Cache: 256-512 KB, 12 cycles latency | L2缓存: 256-512 KB, 12周期延迟
L3 Cache: 8-64 MB, 40 cycles latency    | L3缓存: 8-64 MB, 40周期延迟
RAM: GB-TB, 200+ cycles latency         | 内存: GB-TB, 200+周期延迟
```

### Cache-Friendly Data Layout | 缓存友好的数据布局

```cpp
// Bad: Array of Structures (AoS) - poor cache locality
// 差: 结构体数组 - 缓存局部性差
struct Particle {
    float x, y, z;     // Position | 位置
    float vx, vy, vz;  // Velocity | 速度
    float mass;
};
Particle particles[10000];

// Update only positions - loads unnecessary velocity/mass data
// 仅更新位置 - 加载不必要的速度/质量数据
for (int i = 0; i < 10000; i++) {
    particles[i].x += dt * particles[i].vx;
    particles[i].y += dt * particles[i].vy;
    particles[i].z += dt * particles[i].vz;
}

// Good: Structure of Arrays (SoA) - excellent cache locality
// 好: 数组的结构体 - 优秀的缓存局部性
struct ParticlesSoA {
    float* x;   float* y;   float* z;
    float* vx;  float* vy;  float* vz;
    float* mass;
};

// Only loads position and velocity data
// 仅加载位置和速度数据
for (int i = 0; i < 10000; i++) {
    particles.x[i] += dt * particles.vx[i];
    particles.y[i] += dt * particles.vy[i];
    particles.z[i] += dt * particles.vz[i];
}
```

**Performance**: 2-3x speedup with SoA layout  
**性能**: SoA布局可获得2-3倍加速

### Cache Blocking (Tiling) | 缓存分块

```cpp
// Naive matrix multiplication - poor cache usage
// 朴素矩阵乘法 - 缓存使用差
void matmul_naive(float* A, float* B, float* C, int N) {
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            float sum = 0.0f;
            for (int k = 0; k < N; k++) {
                sum += A[i*N + k] * B[k*N + j];  // B has poor locality
            }
            C[i*N + j] = sum;
        }
    }
}

// Cache-blocked version - excellent cache usage
// 缓存分块版本 - 优秀的缓存使用
void matmul_blocked(float* A, float* B, float* C, int N) {
    const int BLOCK = 64;  // Tune for L1 cache size | 根据L1缓存大小调整
    
    for (int i0 = 0; i0 < N; i0 += BLOCK) {
        for (int j0 = 0; j0 < N; j0 += BLOCK) {
            for (int k0 = 0; k0 < N; k0 += BLOCK) {
                // Process BLOCK x BLOCK submatrix
                // 处理 BLOCK x BLOCK 子矩阵
                for (int i = i0; i < std::min(i0+BLOCK, N); i++) {
                    for (int j = j0; j < std::min(j0+BLOCK, N); j++) {
                        float sum = C[i*N + j];
                        for (int k = k0; k < std::min(k0+BLOCK, N); k++) {
                            sum += A[i*N + k] * B[k*N + j];
                        }
                        C[i*N + j] = sum;
                    }
                }
            }
        }
    }
}
```

**Performance**: 5-10x speedup for large matrices  
**性能**: 大矩阵可获得5-10倍加速

### Prefetching | 预取

```cpp
// Manual prefetching for linked list traversal
// 链表遍历的手动预取
struct Node {
    int data;
    Node* next;
};

void process_list(Node* head) {
    Node* curr = head;
    
    while (curr != nullptr) {
        // Prefetch next node while processing current
        // 在处理当前节点时预取下一个节点
        if (curr->next != nullptr) {
            __builtin_prefetch(curr->next, 0, 3);  // GCC/Clang
            // _mm_prefetch((char*)curr->next, _MM_HINT_T0);  // Intel
        }
        
        // Process current node | 处理当前节点
        process(curr->data);
        curr = curr->next;
    }
}
```

### Cache Line Alignment | 缓存行对齐

```cpp
// Avoid false sharing in multithreaded code
// 避免多线程代码中的伪共享

// Bad: False sharing | 差: 伪共享
struct Counter {
    int count;  // Multiple threads write to adjacent counters
};
Counter counters[8];  // All in same cache line!

// Good: Pad to cache line size | 好: 填充到缓存行大小
struct alignas(64) Counter {
    int count;
    char padding[60];  // Pad to 64 bytes (cache line size)
};
Counter counters[8];  // Each in separate cache line
```

---

## Branch Prediction | 分支预测

### Understanding Branch Misprediction | 理解分支预测错误

Branch misprediction costs 10-20 CPU cycles. Modern CPUs predict branches with ~95% accuracy.

分支预测错误代价为10-20个CPU周期。现代CPU的分支预测准确率约95%。

### Avoid Unpredictable Branches | 避免不可预测的分支

```cpp
// Bad: Unpredictable branch | 差: 不可预测的分支
int sum_positive(int* data, size_t n) {
    int sum = 0;
    for (size_t i = 0; i < n; i++) {
        if (data[i] > 0) {  // Random branch!
            sum += data[i];
        }
    }
    return sum;
}

// Good: Branchless version | 好: 无分支版本
int sum_positive_branchless(int* data, size_t n) {
    int sum = 0;
    for (size_t i = 0; i < n; i++) {
        int mask = data[i] > 0;  // 0 or 1
        sum += data[i] * mask;
    }
    return sum;
}

// Even better: SIMD branchless | 更好: SIMD无分支
int sum_positive_simd(int* data, size_t n) {
    __m256i sum_vec = _mm256_setzero_si256();
    
    for (size_t i = 0; i + 8 <= n; i += 8) {
        __m256i v = _mm256_loadu_si256((__m256i*)&data[i]);
        __m256i mask = _mm256_cmpgt_epi32(v, _mm256_setzero_si256());
        __m256i masked = _mm256_and_si256(v, mask);
        sum_vec = _mm256_add_epi32(sum_vec, masked);
    }
    
    // Horizontal sum | 水平求和
    int result[8];
    _mm256_storeu_si256((__m256i*)result, sum_vec);
    return result[0] + result[1] + result[2] + result[3] +
           result[4] + result[5] + result[6] + result[7];
}
```

**Performance**: 3-5x speedup for random data  
**性能**: 随机数据可获得3-5倍加速

### Branch Prediction Hints | 分支预测提示

```cpp
// Use __builtin_expect for predictable branches
// 对可预测的分支使用__builtin_expect

#define likely(x)   __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)

void process(int* data, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (unlikely(data[i] == 0)) {  // Rare case
            handle_zero();
        } else {
            normal_processing(data[i]);
        }
    }
}
```

### Computed Goto for Switch Statements | 计算跳转替代Switch语句

```cpp
// Bad: Large switch with unpredictable cases
// 差: 不可预测的大型switch
void execute_opcode(int opcode) {
    switch (opcode) {
        case 0: op_add(); break;
        case 1: op_sub(); break;
        // ... 100 more cases
    }
}

// Good: Jump table (GCC extension)
// 好: 跳转表（GCC扩展）
void execute_opcode_fast(int opcode) {
    static void* jump_table[] = {
        &&op_add, &&op_sub, &&op_mul, &&op_div
        // ... more labels
    };
    
    goto *jump_table[opcode];
    
    op_add: op_add(); return;
    op_sub: op_sub(); return;
    op_mul: op_mul(); return;
    op_div: op_div(); return;
}
```

---

## Instruction-Level Parallelism | 指令级并行

### Loop Unrolling | 循环展开

```cpp
// Original loop | 原始循环
for (int i = 0; i < n; i++) {
    c[i] = a[i] + b[i];
}

// Unrolled 4x - exposes more ILP | 4倍展开 - 暴露更多ILP
for (int i = 0; i < n; i += 4) {
    c[i+0] = a[i+0] + b[i+0];
    c[i+1] = a[i+1] + b[i+1];
    c[i+2] = a[i+2] + b[i+2];
    c[i+3] = a[i+3] + b[i+3];
}
```

### Dependency Breaking | 打破依赖

```cpp
// Bad: Sequential dependency chain | 差: 顺序依赖链
float sum = 0.0f;
for (int i = 0; i < n; i++) {
    sum += data[i];  // Each iteration depends on previous
}

// Good: Multiple accumulators | 好: 多个累加器
float sum1 = 0.0f, sum2 = 0.0f, sum3 = 0.0f, sum4 = 0.0f;
for (int i = 0; i < n; i += 4) {
    sum1 += data[i+0];
    sum2 += data[i+1];
    sum3 += data[i+2];
    sum4 += data[i+3];
}
float sum = sum1 + sum2 + sum3 + sum4;
```

**Performance**: 2-4x speedup by breaking dependencies  
**性能**: 打破依赖可获得2-4倍加速

### Software Pipelining | 软件流水线

```cpp
// Process array with 3-stage pipeline
// 使用3级流水线处理数组
void pipeline_process(float* data, size_t n) {
    if (n < 3) return;
    
    // Stage 1: Load | 阶段1: 加载
    float v0 = data[0];
    float v1 = data[1];
    
    for (size_t i = 2; i < n; i++) {
        // Stage 1: Load next | 阶段1: 加载下一个
        float v2 = data[i];
        
        // Stage 2: Compute | 阶段2: 计算
        float result = compute(v0, v1, v2);
        
        // Stage 3: Store | 阶段3: 存储
        data[i-2] = result;
        
        // Shift pipeline | 移动流水线
        v0 = v1;
        v1 = v2;
    }
}
```

### Compiler Optimization Hints | 编译器优化提示

```cpp
// Restrict pointers to enable better optimization
// 限制指针别名以实现更好的优化
void vector_add_restrict(float* __restrict__ a, 
                        float* __restrict__ b,
                        float* __restrict__ c, 
                        size_t n) {
    for (size_t i = 0; i < n; i++) {
        c[i] = a[i] + b[i];
    }
}

// Vectorization hints | 向量化提示
void process_array(float* data, size_t n) {
    #pragma GCC ivdep
    #pragma clang loop vectorize(enable)
    #pragma omp simd
    for (size_t i = 0; i < n; i++) {
        data[i] = sqrt(data[i]) * 2.0f;
    }
}
```

---

## Performance Measurement | 性能测量

### Cycle-Accurate Timing | 周期精确计时

```cpp
#include <x86intrin.h>

uint64_t rdtsc() {
    return __rdtsc();
}

void benchmark() {
    uint64_t start = rdtsc();
    
    // Code to benchmark | 要测试的代码
    compute_something();
    
    uint64_t end = rdtsc();
    uint64_t cycles = end - start;
    
    printf("Cycles: %lu\n", cycles);
}
```

### Cache Miss Measurement | 缓存未命中测量

```bash
# Use perf on Linux | 在Linux上使用perf
perf stat -e cache-references,cache-misses,cycles,instructions ./program

# Output example | 输出示例:
# 1,234,567 cache-references
#    12,345 cache-misses  # 1% miss rate (excellent!)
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
    
    void start() { ioctl(fd, PERF_EVENT_IOC_RESET, 0); 
                   ioctl(fd, PERF_EVENT_IOC_ENABLE, 0); }
    void stop() { ioctl(fd, PERF_EVENT_IOC_DISABLE, 0); }
    
    uint64_t read() {
        uint64_t count;
        ::read(fd, &count, sizeof(count));
        return count;
    }
};

// Usage | 使用
PerfCounter cache_misses(PERF_TYPE_HARDWARE, PERF_COUNT_HW_CACHE_MISSES);
cache_misses.start();
// ... code to measure
cache_misses.stop();
printf("Cache misses: %lu\n", cache_misses.read());
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **SIMD**: 8-16x speedup for data-parallel operations
   **SIMD**: 数据并行操作可获得8-16倍加速

2. **Cache**: SoA layout and blocking provide 2-10x speedup
   **缓存**: SoA布局和分块可提供2-10倍加速

3. **Branches**: Branchless code avoids 10-20 cycle penalties
   **分支**: 无分支代码避免10-20周期惩罚

4. **ILP**: Loop unrolling and dependency breaking provide 2-4x speedup
   **ILP**: 循环展开和打破依赖可提供2-4倍加速

### Optimization Priority | 优化优先级

1. Profile first - find hotspots | 先分析 - 找到热点
2. Algorithm optimization (biggest impact) | 算法优化（影响最大）
3. Cache optimization | 缓存优化
4. SIMD vectorization | SIMD向量化
5. Branch optimization | 分支优化
6. ILP optimization | ILP优化

### Best Practices Checklist | 最佳实践清单

- [ ] Use SIMD instructions for batch data processing | 使用SIMD指令处理批量数据
- [ ] Optimize data layout to SoA | 优化数据布局为SoA
- [ ] Align data to cache line boundaries | 对齐数据到缓存行边界
- [ ] Use blocking algorithms to improve cache hit rate | 使用分块算法提高缓存命中率
- [ ] Eliminate or reduce branches | 消除或减少分支
- [ ] Unroll critical loops | 展开关键循环
- [ ] Use restrict keyword | 使用restrict关键字
- [ ] Enable compiler optimization flags | 启用编译器优化标志
- [ ] Measure actual performance | 测量实际性能
- [ ] Use profiling tools to identify hotspots | 使用性能分析工具识别热点

---

**Next**: [GPU Optimization](./02_gpu_optimization.md) | [GPU优化](./02_gpu_optimization.md)

