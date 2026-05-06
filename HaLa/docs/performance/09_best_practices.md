# Performance Best Practices | 性能最佳实践

## Table of Contents | 目录

1. [Code Patterns](#code-patterns) | 代码模式
2. [Anti-Patterns](#anti-patterns) | 反模式
3. [Performance Checklist](#performance-checklist) | 性能检查清单
4. [Case Studies](#case-studies) | 案例研究

---

## Code Patterns | 代码模式

### Pattern 1: Data-Oriented Design | 模式1: 面向数据设计

```cpp
// Bad: Object-Oriented (cache-unfriendly) | 差: 面向对象（缓存不友好）
class Particle {
    Vector3 position;
    Vector3 velocity;
    float mass;
    Color color;
    
public:
    void update(float dt) {
        position += velocity * dt;
    }
};

std::vector<Particle> particles(10000);
for (auto& p : particles) {
    p.update(dt);  // Loads unnecessary data (color, mass)
}

// Good: Data-Oriented (cache-friendly) | 好: 面向数据（缓存友好）
struct ParticleSystem {
    std::vector<Vector3> positions;
    std::vector<Vector3> velocities;
    std::vector<float> masses;
    std::vector<Color> colors;
    
    void update(float dt) {
        for (size_t i = 0; i < positions.size(); i++) {
            positions[i] += velocities[i] * dt;  // Only loads needed data
        }
    }
};
```

**Performance**: 3-5x speedup from better cache utilization  
**性能**: 更好的缓存利用率可获得3-5倍加速

### Pattern 2: Batch Processing | 模式2: 批处理

```cpp
// Bad: Process one at a time | 差: 一次处理一个
for (int i = 0; i < n; i++) {
    float result = expensive_function(data[i]);
    results[i] = result;
}

// Good: Batch processing with SIMD | 好: 使用SIMD的批处理
void batch_process(float* data, float* results, int n) {
    for (int i = 0; i + 8 <= n; i += 8) {
        __m256 v = _mm256_loadu_ps(&data[i]);
        __m256 r = expensive_function_simd(v);
        _mm256_storeu_ps(&results[i], r);
    }
    
    // Handle remainder | 处理剩余
    for (int i = (n / 8) * 8; i < n; i++) {
        results[i] = expensive_function(data[i]);
    }
}
```

### Pattern 3: Lazy Evaluation | 模式3: 延迟求值

```cpp
// Bad: Eager computation | 差: 急切计算
Matrix compute_all() {
    Matrix A = load_matrix();
    Matrix B = expensive_transform(A);
    Matrix C = another_transform(B);
    return C;  // What if C is never used?
}

// Good: Lazy evaluation | 好: 延迟求值
class LazyMatrix {
    std::function<Matrix()> compute;
    mutable std::optional<Matrix> cached;
    
public:
    LazyMatrix(std::function<Matrix()> f) : compute(f) {}
    
    const Matrix& get() const {
        if (!cached) {
            cached = compute();  // Compute only when needed
        }
        return *cached;
    }
};
```

### Pattern 4: Memory Pooling | 模式4: 内存池化

```cpp
// Bad: Frequent allocation/deallocation | 差: 频繁分配/释放
void process_tasks(std::vector<Task>& tasks) {
    for (auto& task : tasks) {
        auto* buffer = new char[1024];  // Slow!
        process(task, buffer);
        delete[] buffer;
    }
}

// Good: Reuse memory pool | 好: 重用内存池
class MemoryPool {
    std::vector<char*> free_buffers;
    const size_t buffer_size = 1024;
    
public:
    char* allocate() {
        if (free_buffers.empty()) {
            return new char[buffer_size];
        }
        char* buf = free_buffers.back();
        free_buffers.pop_back();
        return buf;
    }
    
    void deallocate(char* buf) {
        free_buffers.push_back(buf);
    }
};

void process_tasks_pooled(std::vector<Task>& tasks, MemoryPool& pool) {
    for (auto& task : tasks) {
        char* buffer = pool.allocate();  // Fast!
        process(task, buffer);
        pool.deallocate(buffer);
    }
}
```

### Pattern 5: Precomputation | 模式5: 预计算

```cpp
// Bad: Compute every time | 差: 每次都计算
float compute_distance(Vector3 a, Vector3 b) {
    return sqrt((a.x-b.x)*(a.x-b.x) + 
                (a.y-b.y)*(a.y-b.y) + 
                (a.z-b.z)*(a.z-b.z));
}

// Good: Precompute and cache | 好: 预计算和缓存
class DistanceCache {
    std::unordered_map<std::pair<int,int>, float> cache;
    std::vector<Vector3>& points;
    
public:
    float get_distance(int i, int j) {
        auto key = std::make_pair(std::min(i,j), std::max(i,j));
        
        auto it = cache.find(key);
        if (it != cache.end()) {
            return it->second;
        }
        
        float dist = compute_distance(points[i], points[j]);
        cache[key] = dist;
        return dist;
    }
};
```

---

## Anti-Patterns | 反模式

### Anti-Pattern 1: Premature Optimization | 反模式1: 过早优化

```cpp
// Bad: Optimizing before profiling | 差: 分析前优化
void process() {
    // Spent 2 days optimizing this function
    // 花了2天优化这个函数
    highly_optimized_but_rarely_called_function();
    
    // This is the actual bottleneck (90% of time)
    // 这才是真正的瓶颈（90%的时间）
    simple_but_frequently_called_function();
}

// Good: Profile first, then optimize hotspots | 好: 先分析，然后优化热点
// 1. Run profiler: perf record ./program
// 2. Find hotspots: perf report
// 3. Optimize functions using >10% of time
```

### Anti-Pattern 2: Micro-Optimizations | 反模式2: 微优化

```cpp
// Bad: Micro-optimize at expense of readability | 差: 以可读性为代价进行微优化
int fast_but_unreadable(int x) {
    return ((x & 1) == 0) ? (x >> 1) : ((x + 1) >> 1);
}

// Good: Clear code, let compiler optimize | 好: 清晰的代码，让编译器优化
int clear_and_fast(int x) {
    return (x + 1) / 2;  // Compiler generates same code with -O2
}
```

### Anti-Pattern 3: Ignoring Cache | 反模式3: 忽略缓存

```cpp
// Bad: Column-major access of row-major matrix | 差: 行主矩阵的列主访问
void bad_matrix_sum(float** matrix, int rows, int cols) {
    for (int j = 0; j < cols; j++) {
        for (int i = 0; i < rows; i++) {
            sum += matrix[i][j];  // Cache miss every access!
        }
    }
}

// Good: Row-major access | 好: 行主访问
void good_matrix_sum(float** matrix, int rows, int cols) {
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            sum += matrix[i][j];  // Cache-friendly
        }
    }
}
```

### Anti-Pattern 4: Unnecessary Copies | 反模式4: 不必要的拷贝

```cpp
// Bad: Unnecessary copies | 差: 不必要的拷贝
std::vector<float> process(std::vector<float> data) {  // Copy!
    std::vector<float> result = data;  // Another copy!
    for (auto& x : result) {
        x = sqrt(x);
    }
    return result;  // Copy (without RVO)!
}

// Good: Move semantics and references | 好: 移动语义和引用
void process(std::vector<float>& data) {  // Reference, no copy
    for (auto& x : data) {
        x = sqrt(x);
    }
}
```

### Anti-Pattern 5: Synchronous I/O | 反模式5: 同步I/O

```cpp
// Bad: Blocking I/O | 差: 阻塞I/O
void process_files(const std::vector<std::string>& files) {
    for (const auto& file : files) {
        auto data = read_file(file);  // Blocks!
        process(data);
    }
}

// Good: Async I/O with pipelining | 好: 带流水线的异步I/O
void process_files_async(const std::vector<std::string>& files) {
    std::future<Data> next_data = std::async(read_file, files[0]);
    
    for (size_t i = 0; i < files.size(); i++) {
        auto data = next_data.get();
        
        if (i + 1 < files.size()) {
            next_data = std::async(read_file, files[i+1]);
        }
        
        process(data);  // Overlaps with next read
    }
}
```

---

## Performance Checklist | 性能检查清单

### Before Optimization | 优化前

- [ ] Profile to identify hotspots | 分析以识别热点
- [ ] Measure baseline performance | 测量基线性能
- [ ] Set performance goals | 设定性能目标
- [ ] Understand algorithmic complexity | 理解算法复杂度
- [ ] Check for obvious inefficiencies | 检查明显的低效

### During Optimization | 优化期间

- [ ] Focus on hotspots (>10% runtime) | 关注热点（>10%运行时间）
- [ ] Optimize algorithms before code | 先优化算法再优化代码
- [ ] Use appropriate data structures | 使用适当的数据结构
- [ ] Apply SIMD vectorization | 应用SIMD向量化
- [ ] Improve cache locality | 改善缓存局部性
- [ ] Reduce branch mispredictions | 减少分支预测错误
- [ ] Minimize memory allocations | 最小化内存分配
- [ ] Use compiler optimizations | 使用编译器优化

### After Optimization | 优化后

- [ ] Verify correctness | 验证正确性
- [ ] Measure performance improvement | 测量性能改进
- [ ] Check for regressions | 检查回归
- [ ] Document optimizations | 记录优化
- [ ] Add performance tests | 添加性能测试
- [ ] Review code readability | 审查代码可读性

---

## Case Studies | 案例研究

### Case Study 1: Matrix Multiplication Optimization | 案例研究1: 矩阵乘法优化

**Problem**: Naive matrix multiplication too slow  
**问题**: 朴素矩阵乘法太慢

```cpp
// Baseline: Naive implementation | 基线: 朴素实现
// Performance: 2.5 GFLOPS | 性能: 2.5 GFLOPS
void matmul_naive(float* A, float* B, float* C, int N) {
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            float sum = 0.0f;
            for (int k = 0; k < N; k++) {
                sum += A[i*N + k] * B[k*N + j];
            }
            C[i*N + j] = sum;
        }
    }
}
```

**Optimization 1**: Cache blocking  
**优化1**: 缓存分块

```cpp
// Performance: 15 GFLOPS (6x speedup) | 性能: 15 GFLOPS（6倍加速）
void matmul_blocked(float* A, float* B, float* C, int N) {
    const int BLOCK = 64;
    for (int i0 = 0; i0 < N; i0 += BLOCK) {
        for (int j0 = 0; j0 < N; j0 += BLOCK) {
            for (int k0 = 0; k0 < N; k0 += BLOCK) {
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

**Optimization 2**: SIMD vectorization  
**优化2**: SIMD向量化

```cpp
// Performance: 45 GFLOPS (18x speedup) | 性能: 45 GFLOPS（18倍加速）
void matmul_simd(float* A, float* B, float* C, int N) {
    const int BLOCK = 64;
    for (int i0 = 0; i0 < N; i0 += BLOCK) {
        for (int j0 = 0; j0 < N; j0 += BLOCK) {
            for (int k0 = 0; k0 < N; k0 += BLOCK) {
                for (int i = i0; i < std::min(i0+BLOCK, N); i++) {
                    for (int j = j0; j < std::min(j0+BLOCK, N); j += 8) {
                        __m256 sum = _mm256_loadu_ps(&C[i*N + j]);
                        for (int k = k0; k < std::min(k0+BLOCK, N); k++) {
                            __m256 a = _mm256_set1_ps(A[i*N + k]);
                            __m256 b = _mm256_loadu_ps(&B[k*N + j]);
                            sum = _mm256_fmadd_ps(a, b, sum);
                        }
                        _mm256_storeu_ps(&C[i*N + j], sum);
                    }
                }
            }
        }
    }
}
```

**Results**: 18x speedup through cache blocking + SIMD  
**结果**: 通过缓存分块 + SIMD获得18倍加速

---

### Case Study 2: Sparse Matrix-Vector Multiplication | 案例研究2: 稀疏矩阵向量乘法

**Problem**: Dense SpMV wastes computation on zeros  
**问题**: 稠密SpMV在零元素上浪费计算

```cpp
// Baseline: Dense matrix (1000x slower for 99% sparse)
// 基线: 稠密矩阵（99%稀疏时慢1000倍）
void spmv_dense(float** A, float* x, float* y, int n) {
    for (int i = 0; i < n; i++) {
        float sum = 0.0f;
        for (int j = 0; j < n; j++) {
            sum += A[i][j] * x[j];  // Multiplies many zeros!
        }
        y[i] = sum;
    }
}
```

**Optimization**: CSR format  
**优化**: CSR格式

```cpp
// Performance: 1000x speedup for 99% sparse matrices
// 性能: 99%稀疏矩阵可获得1000倍加速
struct CSR {
    std::vector<int> row_ptr;
    std::vector<int> col_idx;
    std::vector<float> values;
};

void spmv_csr(const CSR& A, float* x, float* y, int n) {
    for (int i = 0; i < n; i++) {
        float sum = 0.0f;
        for (int j = A.row_ptr[i]; j < A.row_ptr[i+1]; j++) {
            sum += A.values[j] * x[A.col_idx[j]];  // Only non-zeros!
        }
        y[i] = sum;
    }
}
```

**Results**: 1000x speedup by exploiting sparsity  
**结果**: 通过利用稀疏性获得1000倍加速

---

### Case Study 3: Particle Simulation | 案例研究3: 粒子模拟

**Problem**: Poor cache locality in particle updates  
**问题**: 粒子更新中的缓存局部性差

```cpp
// Baseline: AoS layout (2.1 GB/s bandwidth)
// 基线: AoS布局（2.1 GB/s带宽）
struct Particle {
    float x, y, z;
    float vx, vy, vz;
    float mass;
    float charge;
};

void update_aos(std::vector<Particle>& particles, float dt) {
    for (auto& p : particles) {
        p.x += p.vx * dt;  // Loads entire struct (32 bytes)
        p.y += p.vy * dt;  // Only uses 24 bytes
        p.z += p.vz * dt;
    }
}
```

**Optimization**: SoA layout  
**优化**: SoA布局

```cpp
// Performance: 6.8 GB/s bandwidth (3.2x speedup)
// 性能: 6.8 GB/s带宽（3.2倍加速）
struct ParticlesSoA {
    std::vector<float> x, y, z;
    std::vector<float> vx, vy, vz;
    std::vector<float> mass;
    std::vector<float> charge;
};

void update_soa(ParticlesSoA& particles, float dt, int n) {
    for (int i = 0; i < n; i++) {
        particles.x[i] += particles.vx[i] * dt;  // Only loads needed data
        particles.y[i] += particles.vy[i] * dt;
        particles.z[i] += particles.vz[i] * dt;
    }
}
```

**Results**: 3.2x speedup from better memory layout  
**结果**: 更好的内存布局获得3.2倍加速

---

### Case Study 4: Image Processing Pipeline | 案例研究4: 图像处理流水线

**Problem**: Sequential processing of image filters  
**问题**: 图像滤镜的顺序处理

```cpp
// Baseline: Sequential (450 ms for 4K image)
// 基线: 顺序（4K图像450 ms）
Image process_image(const Image& input) {
    Image temp1 = blur(input);        // 150 ms
    Image temp2 = sharpen(temp1);     // 150 ms
    Image output = color_correct(temp2); // 150 ms
    return output;
}
```

**Optimization**: Kernel fusion + SIMD  
**优化**: 核函数融合 + SIMD

```cpp
// Performance: 85 ms (5.3x speedup)
// 性能: 85 ms（5.3倍加速）
void process_image_fused(const float* input, float* output, int n) {
    for (int i = 0; i + 8 <= n; i += 8) {
        // Load | 加载
        __m256 pixels = _mm256_loadu_ps(&input[i]);
        
        // Blur (simplified) | 模糊（简化）
        __m256 blurred = blur_simd(pixels);
        
        // Sharpen | 锐化
        __m256 sharpened = sharpen_simd(blurred);
        
        // Color correct | 色彩校正
        __m256 corrected = color_correct_simd(sharpened);
        
        // Store | 存储
        _mm256_storeu_ps(&output[i], corrected);
    }
}
```

**Results**: 5.3x speedup from fusion + SIMD  
**结果**: 融合 + SIMD获得5.3倍加速

---

### Case Study 5: Database Query Optimization | 案例研究5: 数据库查询优化

**Problem**: Linear scan for filtered queries  
**问题**: 过滤查询的线性扫描

```cpp
// Baseline: Linear scan (2.5 seconds for 10M records)
// 基线: 线性扫描（1000万记录2.5秒）
std::vector<Record> query_linear(const std::vector<Record>& data, 
                                  int min_age, int max_age) {
    std::vector<Record> results;
    for (const auto& record : data) {
        if (record.age >= min_age && record.age <= max_age) {
            results.push_back(record);
        }
    }
    return results;
}
```

**Optimization**: Index + binary search  
**优化**: 索引 + 二分查找

```cpp
// Performance: 0.003 seconds (833x speedup)
// 性能: 0.003秒（833倍加速）
class IndexedDatabase {
    std::vector<Record> data;
    std::map<int, std::vector<int>> age_index;  // age -> record indices
    
public:
    void build_index() {
        for (size_t i = 0; i < data.size(); i++) {
            age_index[data[i].age].push_back(i);
        }
    }
    
    std::vector<Record> query(int min_age, int max_age) {
        std::vector<Record> results;
        auto it_start = age_index.lower_bound(min_age);
        auto it_end = age_index.upper_bound(max_age);
        
        for (auto it = it_start; it != it_end; ++it) {
            for (int idx : it->second) {
                results.push_back(data[idx]);
            }
        }
        return results;
    }
};
```

**Results**: 833x speedup with proper indexing  
**结果**: 适当的索引获得833倍加速

---

## Summary | 总结

### Key Lessons from Case Studies | 案例研究的关键教训

1. **Algorithm matters most**: 1000x speedup from sparse format
   **算法最重要**: 稀疏格式获得1000倍加速

2. **Cache locality**: 3-6x speedup from SoA layout
   **缓存局部性**: SoA布局获得3-6倍加速

3. **SIMD vectorization**: 8-18x speedup for data-parallel code
   **SIMD向量化**: 数据并行代码获得8-18倍加速

4. **Kernel fusion**: 5x speedup by eliminating intermediate storage
   **核函数融合**: 消除中间存储获得5倍加速

5. **Data structures**: 800x speedup with proper indexing
   **数据结构**: 适当的索引获得800倍加速

### Optimization Priority | 优化优先级

```
1. Algorithm (1000x potential) | 算法（1000倍潜力）
2. Data structures (100x potential) | 数据结构（100倍潜力）
3. Cache optimization (10x potential) | 缓存优化（10倍潜力）
4. SIMD (8x potential) | SIMD（8倍潜力）
5. Compiler flags (2x potential) | 编译器标志（2倍潜力）
```

---

**Next**: [Benchmarking Guide](./10_benchmarking.md) | [基准测试指南](./10_benchmarking.md)
