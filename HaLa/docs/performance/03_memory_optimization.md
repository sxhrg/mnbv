# Memory Optimization Guide | 内存优化指南

## Table of Contents | 目录

1. [Memory Alignment](#memory-alignment) | 内存对齐
2. [Memory Pooling](#memory-pooling) | 内存池化
3. [Zero-Copy Techniques](#zero-copy-techniques) | 零拷贝技术
4. [NUMA Awareness](#numa-awareness) | NUMA感知
5. [Memory Access Patterns](#memory-access-patterns) | 内存访问模式

---

## Memory Alignment | 内存对齐

### Why Alignment Matters | 为什么对齐很重要

Aligned memory access is faster and enables SIMD vectorization. Misaligned access can cause performance penalties of 2-10x.

对齐的内存访问更快，并能启用SIMD向量化。未对齐的访问可能导致2-10倍的性能损失。

### Basic Alignment | 基本对齐

```cpp
// Bad: Unaligned allocation | 差: 未对齐的分配
float* data = (float*)malloc(n * sizeof(float));

// Good: Aligned allocation | 好: 对齐的分配
float* data;
posix_memalign((void**)&data, 64, n * sizeof(float));  // 64-byte aligned

// C++17 aligned allocation | C++17对齐分配
float* data = (float*)std::aligned_alloc(64, n * sizeof(float));

// Stack alignment | 栈对齐
alignas(64) float data[1024];
```

### Structure Alignment | 结构体对齐

```cpp
// Bad: Poor alignment and padding | 差: 对齐和填充不佳
struct BadLayout {
    char a;      // 1 byte
    double b;    // 8 bytes (7 bytes padding before)
    char c;      // 1 byte (7 bytes padding after)
    int d;       // 4 bytes
};  // Total: 32 bytes with padding

// Good: Optimized layout | 好: 优化的布局
struct GoodLayout {
    double b;    // 8 bytes
    int d;       // 4 bytes
    char a;      // 1 byte
    char c;      // 1 byte
    // 2 bytes padding
};  // Total: 16 bytes with padding
```

**Performance**: 2x memory reduction, better cache utilization  
**性能**: 内存减少2倍，更好的缓存利用率

### Cache Line Alignment | 缓存行对齐

```cpp
// Avoid false sharing in multithreaded code
// 避免多线程代码中的伪共享

// Bad: False sharing | 差: 伪共享
struct Counter {
    std::atomic<int64_t> count;
};
Counter counters[8];  // All in same cache line!

// Good: Cache line aligned | 好: 缓存行对齐
struct alignas(64) AlignedCounter {
    std::atomic<int64_t> count;
    char padding[64 - sizeof(std::atomic<int64_t>)];
};
AlignedCounter counters[8];  // Each in separate cache line

// Benchmark results | 基准测试结果:
// Unaligned: 1.2 GB/s (false sharing)
// Aligned: 8.5 GB/s (7x speedup)
```

---

## Memory Pooling | 内存池化

### Why Use Memory Pools | 为什么使用内存池

Memory allocation/deallocation is expensive (100-1000 cycles). Pooling reduces overhead and fragmentation.

内存分配/释放代价高昂（100-1000周期）。池化减少开销和碎片化。

### Simple Memory Pool | 简单内存池

```cpp
template<typename T, size_t BlockSize = 4096>
class MemoryPool {
private:
    union Node {
        T data;
        Node* next;
    };
    
    Node* freeList;
    std::vector<char*> blocks;
    
public:
    MemoryPool() : freeList(nullptr) {}
    
    ~MemoryPool() {
        for (char* block : blocks) {
            delete[] block;
        }
    }
    
    T* allocate() {
        if (!freeList) {
            // Allocate new block | 分配新块
            char* block = new char[BlockSize * sizeof(Node)];
            blocks.push_back(block);
            
            // Add nodes to free list | 添加节点到空闲列表
            Node* nodes = reinterpret_cast<Node*>(block);
            for (size_t i = 0; i < BlockSize - 1; i++) {
                nodes[i].next = &nodes[i + 1];
            }
            nodes[BlockSize - 1].next = nullptr;
            freeList = nodes;
        }
        
        Node* node = freeList;
        freeList = node->next;
        return reinterpret_cast<T*>(node);
    }
    
    void deallocate(T* ptr) {
        Node* node = reinterpret_cast<Node*>(ptr);
        node->next = freeList;
        freeList = node;
    }
};

// Usage | 使用
MemoryPool<MyObject> pool;
MyObject* obj = pool.allocate();
new (obj) MyObject();  // Placement new
// ... use object
obj->~MyObject();
pool.deallocate(obj);
```

**Performance**: 10-100x faster than malloc/free  
**性能**: 比malloc/free快10-100倍

### Arena Allocator | 竞技场分配器

```cpp
class Arena {
private:
    char* buffer;
    size_t size;
    size_t offset;
    
public:
    Arena(size_t size) : size(size), offset(0) {
        buffer = new char[size];
    }
    
    ~Arena() {
        delete[] buffer;
    }
    
    void* allocate(size_t bytes, size_t alignment = 8) {
        // Align offset | 对齐偏移
        size_t padding = (alignment - (offset % alignment)) % alignment;
        offset += padding;
        
        if (offset + bytes > size) {
            throw std::bad_alloc();
        }
        
        void* ptr = buffer + offset;
        offset += bytes;
        return ptr;
    }
    
    void reset() {
        offset = 0;  // Fast bulk deallocation | 快速批量释放
    }
};

// Usage for temporary allocations | 用于临时分配
Arena arena(1024 * 1024);  // 1 MB
float* temp1 = (float*)arena.allocate(1000 * sizeof(float));
int* temp2 = (int*)arena.allocate(500 * sizeof(int));
// ... use temporaries
arena.reset();  // Free all at once | 一次性释放所有
```

---

## Zero-Copy Techniques | 零拷贝技术

### Memory Mapping | 内存映射

```cpp
#include <sys/mman.h>
#include <fcntl.h>

// Map file to memory | 将文件映射到内存
void* map_file(const char* filename, size_t* size) {
    int fd = open(filename, O_RDONLY);
    if (fd < 0) return nullptr;
    
    struct stat sb;
    fstat(fd, &sb);
    *size = sb.st_size;
    
    void* addr = mmap(nullptr, *size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    
    // Advise kernel about access pattern | 建议内核访问模式
    madvise(addr, *size, MADV_SEQUENTIAL);
    
    return addr;
}

// Process mapped data | 处理映射的数据
size_t size;
float* data = (float*)map_file("data.bin", &size);
process_data(data, size / sizeof(float));
munmap(data, size);
```

**Performance**: Eliminates copy overhead, lazy loading  
**性能**: 消除拷贝开销，延迟加载

### In-Place Operations | 原地操作

```cpp
// Bad: Creates temporary copy | 差: 创建临时副本
std::vector<float> transform(const std::vector<float>& input) {
    std::vector<float> output(input.size());
    for (size_t i = 0; i < input.size(); i++) {
        output[i] = sqrt(input[i]);
    }
    return output;
}

// Good: In-place transformation | 好: 原地转换
void transform_inplace(std::vector<float>& data) {
    for (float& val : data) {
        val = sqrt(val);
    }
}

// Even better: SIMD in-place | 更好: SIMD原地
void transform_simd_inplace(float* data, size_t n) {
    for (size_t i = 0; i + 8 <= n; i += 8) {
        __m256 v = _mm256_loadu_ps(&data[i]);
        v = _mm256_sqrt_ps(v);
        _mm256_storeu_ps(&data[i], v);
    }
}
```

### Move Semantics | 移动语义

```cpp
// Bad: Unnecessary copy | 差: 不必要的拷贝
std::vector<float> create_large_vector() {
    std::vector<float> data(1000000);
    // ... fill data
    return data;  // Copy!
}

// Good: Move semantics (automatic in C++11+) | 好: 移动语义
std::vector<float> create_large_vector() {
    std::vector<float> data(1000000);
    // ... fill data
    return data;  // Move, not copy!
}

// Explicit move | 显式移动
std::vector<float> data1 = create_large_vector();
std::vector<float> data2 = std::move(data1);  // Transfer ownership
```

---

## NUMA Awareness | NUMA感知

### Understanding NUMA | 理解NUMA

NUMA (Non-Uniform Memory Access) systems have multiple memory nodes. Accessing remote memory is 2-3x slower.

NUMA（非统一内存访问）系统有多个内存节点。访问远程内存慢2-3倍。

### NUMA-Aware Allocation | NUMA感知分配

```cpp
#include <numa.h>

// Allocate on specific NUMA node | 在特定NUMA节点上分配
void* allocate_on_node(size_t size, int node) {
    return numa_alloc_onnode(size, node);
}

// Allocate local to current CPU | 在当前CPU本地分配
void* allocate_local(size_t size) {
    return numa_alloc_local(size);
}

// Interleave across all nodes | 在所有节点间交错
void* allocate_interleaved(size_t size) {
    return numa_alloc_interleaved(size);
}

// Free NUMA memory | 释放NUMA内存
void free_numa(void* ptr, size_t size) {
    numa_free(ptr, size);
}
```

### Thread Affinity | 线程亲和性

```cpp
#include <pthread.h>
#include <sched.h>

// Pin thread to specific CPU | 将线程固定到特定CPU
void pin_thread_to_cpu(int cpu) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu, &cpuset);
    pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset);
}

// NUMA-aware parallel processing | NUMA感知的并行处理
void parallel_process_numa(float* data, size_t n, int num_threads) {
    #pragma omp parallel num_threads(num_threads)
    {
        int tid = omp_get_thread_num();
        int node = tid / (num_threads / numa_num_configured_nodes());
        
        // Pin thread to NUMA node | 将线程固定到NUMA节点
        numa_run_on_node(node);
        
        // Process local chunk | 处理本地块
        size_t chunk_size = n / num_threads;
        size_t start = tid * chunk_size;
        size_t end = (tid == num_threads - 1) ? n : start + chunk_size;
        
        for (size_t i = start; i < end; i++) {
            data[i] = sqrt(data[i]);
        }
    }
}
```

**Performance**: 2-3x speedup on NUMA systems  
**性能**: 在NUMA系统上可获得2-3倍加速

---

## Memory Access Patterns | 内存访问模式

### Sequential Access | 顺序访问

```cpp
// Good: Sequential access (cache-friendly) | 好: 顺序访问（缓存友好）
void sequential_sum(float* data, size_t n) {
    float sum = 0.0f;
    for (size_t i = 0; i < n; i++) {
        sum += data[i];  // Sequential
    }
}

// Bad: Random access (cache-unfriendly) | 差: 随机访问（缓存不友好）
void random_sum(float* data, int* indices, size_t n) {
    float sum = 0.0f;
    for (size_t i = 0; i < n; i++) {
        sum += data[indices[i]];  // Random
    }
}
```

**Performance**: Sequential is 10-100x faster  
**性能**: 顺序访问快10-100倍

### Prefetching | 预取

```cpp
// Software prefetching for linked list | 链表的软件预取
struct Node {
    float data;
    Node* next;
};

float sum_list_prefetch(Node* head) {
    float sum = 0.0f;
    Node* curr = head;
    
    // Prefetch ahead | 提前预取
    const int PREFETCH_DISTANCE = 8;
    Node* prefetch = head;
    for (int i = 0; i < PREFETCH_DISTANCE && prefetch; i++) {
        prefetch = prefetch->next;
    }
    
    while (curr) {
        // Prefetch future node | 预取未来节点
        if (prefetch) {
            __builtin_prefetch(prefetch, 0, 3);
            prefetch = prefetch->next;
        }
        
        sum += curr->data;
        curr = curr->next;
    }
    
    return sum;
}
```

### Blocking for Cache | 缓存分块

```cpp
// Cache-blocked matrix transpose | 缓存分块的矩阵转置
void transpose_blocked(float* A, float* B, int N) {
    const int BLOCK = 32;  // Fit in L1 cache | 适应L1缓存
    
    for (int i = 0; i < N; i += BLOCK) {
        for (int j = 0; j < N; j += BLOCK) {
            // Transpose BLOCK x BLOCK submatrix
            // 转置 BLOCK x BLOCK 子矩阵
            for (int ii = i; ii < std::min(i + BLOCK, N); ii++) {
                for (int jj = j; jj < std::min(j + BLOCK, N); jj++) {
                    B[jj * N + ii] = A[ii * N + jj];
                }
            }
        }
    }
}
```

**Performance**: 5-10x speedup for large matrices  
**性能**: 大矩阵可获得5-10倍加速

---

## Memory Profiling | 内存分析

### Valgrind Massif | Valgrind Massif

```bash
# Profile memory usage | 分析内存使用
valgrind --tool=massif ./program

# Visualize results | 可视化结果
ms_print massif.out.12345
```

### Heaptrack | Heaptrack

```bash
# Track heap allocations | 跟踪堆分配
heaptrack ./program

# Analyze results | 分析结果
heaptrack_gui heaptrack.program.12345.gz
```

### Custom Memory Tracking | 自定义内存跟踪

```cpp
class MemoryTracker {
private:
    std::atomic<size_t> allocated{0};
    std::atomic<size_t> deallocated{0};
    
public:
    void* allocate(size_t size) {
        void* ptr = malloc(size);
        allocated.fetch_add(size);
        return ptr;
    }
    
    void deallocate(void* ptr, size_t size) {
        free(ptr);
        deallocated.fetch_add(size);
    }
    
    size_t current_usage() const {
        return allocated.load() - deallocated.load();
    }
    
    void report() {
        printf("Total allocated: %zu bytes\n", allocated.load());
        printf("Total deallocated: %zu bytes\n", deallocated.load());
        printf("Current usage: %zu bytes\n", current_usage());
    }
};
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **Alignment**: 64-byte alignment enables SIMD and avoids false sharing
   **对齐**: 64字节对齐启用SIMD并避免伪共享

2. **Pooling**: Memory pools provide 10-100x faster allocation
   **池化**: 内存池提供10-100倍更快的分配

3. **Zero-Copy**: Eliminates unnecessary data movement
   **零拷贝**: 消除不必要的数据移动

4. **NUMA**: Local allocation provides 2-3x speedup on NUMA systems
   **NUMA**: 本地分配在NUMA系统上提供2-3倍加速

5. **Access Patterns**: Sequential access is 10-100x faster than random
   **访问模式**: 顺序访问比随机访问快10-100倍

### Best Practices Checklist | 最佳实践清单

- [ ] Align data to cache line boundaries (64 bytes) | 将数据对齐到缓存行边界（64字节）
- [ ] Use memory pools for frequent allocations | 对频繁分配使用内存池
- [ ] Optimize structure layout to minimize padding | 优化结构体布局以最小化填充
- [ ] Use memory mapping for large files | 对大文件使用内存映射
- [ ] Prefer in-place operations over copies | 优先使用原地操作而非拷贝
- [ ] Be NUMA-aware on multi-socket systems | 在多插槽系统上注意NUMA
- [ ] Access memory sequentially when possible | 尽可能顺序访问内存
- [ ] Use prefetching for pointer-chasing code | 对指针追踪代码使用预取
- [ ] Block algorithms for cache locality | 对算法进行分块以提高缓存局部性
- [ ] Profile memory usage to find bottlenecks | 分析内存使用以找到瓶颈

---

**Next**: [Parallel Optimization](./04_parallel_optimization.md) | [并行优化](./04_parallel_optimization.md)
