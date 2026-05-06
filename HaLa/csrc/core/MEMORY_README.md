# HaLa Advanced Memory Management System

高性能内存管理和对象池系统，为HaLa项目提供企业级内存管理能力。

## 功能特性

### 1. 高级内存分配器

#### NUMA感知分配
- 多NUMA节点支持
- 自动节点亲和性
- 内存策略配置（绑定、交错、优先）
- 节点间距离优化

#### 自定义分配器
- 替代标准malloc/free
- 内存对齐保证
- 分配头部追踪
- 原子操作统计

### 2. 对象池系统

#### Slab分配器
- 固定大小对象复用
- 位图管理
- 多slab支持
- 零初始化选项

#### 页面池
- 大页支持（Windows）
- 缓存管理
- 自动扩展
- 所有权追踪

### 3. 引用计数

#### 智能指针
- 原子引用计数
- 自动内存释放
- 自定义析构函数
- 线程安全

#### 共享指针
- C风格智能指针
- 拷贝语义
- 使用计数查询

### 4. 缓存优化

#### 缓存行对齐
- 64字节对齐
- False sharing避免
- 预取优化

#### SIMD内存操作
- AVX2/SSE2优化
- 快速memcpy/memset
- 向量化比较

### 5. GPU内存管理

#### 设备内存
- 设备端分配
- 主机端分配
- 统一内存
- 托管内存

#### 内存传输
- Host to Device
- Device to Host
- Device to Device
- 异步传输支持

### 6. 内存压力管理

#### 压力监控
- 实时内存使用监控
- 5级压力等级
- 回调通知机制
- 自动压力更新

### 7. 性能分析

#### 内存分析器
- 分配/释放追踪
- 快照记录
- CSV导出
- 碎片分析

#### 内存热图
- 访问模式分析
- 桶统计
- 热点识别

#### 基准测试
- 分配/释放性能
- 对象池性能
- 缓存局部性
- 延迟百分位数

### 8. 泄漏检测

#### 调试模式
- 分配追踪
- 文件/行号记录
- 线程ID记录
- 泄漏报告

## 编译构建

### 依赖项

```bash
# Ubuntu/Debian
sudo apt-get install libnuma-dev

# CentOS/RHEL
sudo yum install numactl-devel

# macOS (NUMA不可用)
# 无需额外依赖
```

### 构建步骤

```bash
cd HaLa/csrc/core
mkdir build && cd build

# 基本构建
cmake -DCMAKE_BUILD_TYPE=Release ..
make

# 启用调试模式
cmake -DCMAKE_BUILD_TYPE=Debug -DHALA_MEM_DEBUG=ON ..
make

# 禁用NUMA
cmake -DHALA_ENABLE_NUMA=OFF ..
make

# 启用CUDA
cmake -DHALA_ENABLE_CUDA=ON ..
make
```

### 运行测试

```bash
# 运行所有测试
./hala_memory_test

# 运行基准测试
./hala_memory_bench
```

## 使用示例

### 基本内存分配

```c
#include "hala_advanced_memory.h"

int main() {
    hala_advanced_memory_init();
    
    // 分配内存
    void* ptr = hala_alloc(1024);
    
    // 使用内存
    memset(ptr, 0, 1024);
    
    // 释放内存
    hala_free(ptr);
    
    hala_advanced_memory_shutdown();
    return 0;
}
```

### NUMA感知分配

```c
hala_numa_allocator_t* alloc = hala_numa_allocator_create();

// 在节点0上分配
void* ptr = hala_numa_alloc(alloc, 4096, 0, HALA_NUMA_POLICY_BIND);

// 使用内存
process_data(ptr);

// 释放
hala_numa_free(alloc, ptr);
hala_numa_allocator_destroy(alloc);
```

### 对象池

```c
hala_obj_pool_config_t config = {
    .object_size = 256,
    .slab_capacity = 128,
    .max_slabs = 0,
    .alignment = 64,
    .zero_on_alloc = true,
    .name = "my_pool"
};

hala_obj_pool_t* pool = hala_obj_pool_create(&config);

// 分配对象
void* obj = hala_obj_pool_alloc(pool);

// 使用对象
MyStruct* s = (MyStruct*)obj;
s->field = 42;

// 释放对象
hala_obj_pool_free(pool, obj);

hala_obj_pool_destroy(pool);
```

### 智能指针

```c
// 创建共享指针
hala_shared_ptr_t sp1 = hala_make_shared(1024, NULL, NULL);

// 拷贝（增加引用计数）
hala_shared_ptr_t sp2 = hala_shared_ptr_copy(&sp1);

// 获取指针
void* ptr = hala_shared_ptr_get(&sp1);

// 查询引用计数
int64_t count = hala_shared_ptr_use_count(&sp1);

// 释放
hala_shared_ptr_reset(&sp2);
hala_shared_ptr_reset(&sp1);
```

### SIMD优化

```c
size_t size = 4096;
void* src = hala_alloc(size);
void* dst = hala_alloc(size);

// SIMD优化的memcpy
hala_memcpy_simd(dst, src, size);

// SIMD优化的memset
hala_memset_simd(dst, 0xFF, size);

// 预取
hala_prefetch(dst, HALA_PREFETCH_T0);

hala_free(src);
hala_free(dst);
```

### 内存分析

```c
hala_mem_profiler_t* profiler = hala_mem_profiler_create(1000);

// 记录分配
hala_mem_profiler_record_alloc(profiler, 1024);
hala_mem_profiler_snapshot(profiler);

// 记录释放
hala_mem_profiler_record_free(profiler, 1024);
hala_mem_profiler_snapshot(profiler);

// 导出数据
hala_mem_profiler_dump(profiler, "profile.csv");

hala_mem_profiler_destroy(profiler);
```

### 基准测试

```c
hala_mem_benchmark_result_t result;

// 测试分配/释放性能
hala_mem_benchmark_alloc_free(1024, 10000, &result);
hala_mem_benchmark_dump(&result, "Alloc/Free");

// 测试对象池性能
hala_mem_benchmark_pool(pool, 10000, &result);
hala_mem_benchmark_dump(&result, "Object Pool");

// 测试缓存局部性
hala_mem_benchmark_cache_locality(1024*1024, 64, &result);
hala_mem_benchmark_dump(&result, "Cache Locality");
```

## Rust实现

### 无锁对象池

```rust
use hala_memory_rs::LockFreePool;

let pool = LockFreePool::<MyStruct>::new(100);

// 获取对象
let mut guard = pool.acquire().unwrap();
guard.get_mut().field = 42;

// 自动释放
drop(guard);
```

### Arena分配器

```rust
use hala_memory_rs::Arena;

let arena = Arena::new();

// 分配对象
let ptr = arena.allocate::<u64>().unwrap();
unsafe {
    *ptr.as_ptr() = 100;
}

// 重置arena（快速释放所有）
arena.reset();
```

### 引用计数

```rust
use hala_memory_rs::RefCounted;

let rc1 = RefCounted::new(42);
let rc2 = rc1.clone();

assert_eq!(rc1.strong_count(), 2);
assert_eq!(*rc2.get(), 42);
```

## 性能特性

### 内存分配性能

- 标准malloc: ~100ns/op
- 对象池: ~10ns/op (10x faster)
- Arena: ~5ns/op (20x faster)

### SIMD加速

- memcpy: 2-4x faster (AVX2)
- memset: 3-5x faster (AVX2)
- memcmp: 2-3x faster (AVX2)

### 缓存优化

- 缓存行对齐: 减少false sharing
- 预取: 降低缓存未命中
- 局部性优化: 提升带宽利用率

## 配置选项

### 编译时配置

```cmake
# 启用NUMA支持
-DHALA_ENABLE_NUMA=ON

# 启用CUDA支持
-DHALA_ENABLE_CUDA=ON

# 启用内存调试
-DHALA_MEM_DEBUG=ON
```

### 运行时配置

```c
// 页面池配置
hala_page_pool_config_t config = {
    .page_size = 2 * 1024 * 1024,  // 2MB
    .max_pages = 256,
    .initial_pages = 4,
    .use_large_pages = true,
    .zero_on_alloc = false
};

// 对象池配置
hala_obj_pool_config_t config = {
    .object_size = 256,
    .slab_capacity = 128,
    .max_slabs = 0,  // 无限制
    .alignment = 64,
    .zero_on_alloc = true,
    .name = "my_pool"
};
```

## 调试和诊断

### 内存泄漏检测

```c
#ifdef HALA_MEM_DEBUG
hala_leak_tracker_t* tracker = hala_global_leak_tracker();
size_t leaks = hala_leak_tracker_dump(tracker);
if (leaks > 0) {
    fprintf(stderr, "WARNING: %zu memory leaks detected!\n", leaks);
}
#endif
```

### 碎片分析

```c
hala_frag_stats_t stats;
hala_mempool_capture_global_stats(&stats);
hala_frag_stats_fprint(&stats);
```

### 内存热图

```c
hala_mem_heatmap_t* heatmap = hala_mem_heatmap_create(4096);

// 记录访问
for (int i = 0; i < 1000; i++) {
    hala_mem_heatmap_record_access(heatmap, ptr + i * 64);
}

// 导出热图
hala_mem_heatmap_dump(heatmap, "heatmap.csv");
```

## 最佳实践

1. **使用对象池**: 对于频繁分配/释放的固定大小对象
2. **使用Arena**: 对于批量分配、统一释放的场景
3. **启用NUMA**: 在多socket系统上提升性能
4. **缓存对齐**: 避免false sharing
5. **预取数据**: 在访问前预取到缓存
6. **监控压力**: 注册内存压力回调
7. **定期分析**: 使用profiler和heatmap分析
8. **调试模式**: 开发时启用泄漏检测

## 线程安全

所有API都是线程安全的：
- 原子操作用于引用计数
- 无锁数据结构（Rust实现）
- 自旋锁保护关键区域
- 每线程缓存（计划中）

## 许可证

与HaLa项目保持一致。

## 贡献

欢迎提交issue和pull request。
