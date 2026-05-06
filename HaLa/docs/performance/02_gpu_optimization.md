# GPU Optimization Guide | GPU优化指南

## Table of Contents | 目录

1. [CUDA Basics](#cuda-basics) | CUDA基础
2. [Memory Access Optimization](#memory-access-optimization) | 内存访问优化
3. [Occupancy Optimization](#occupancy-optimization) | 占用率优化
4. [Kernel Optimization](#kernel-optimization) | 核函数优化
5. [Advanced Techniques](#advanced-techniques) | 高级技术

---

## CUDA Basics | CUDA基础

### Thread Hierarchy | 线程层次结构

CUDA uses a three-level Grid > Block > Thread hierarchy. Optimization requires proper configuration of these parameters.

CUDA使用Grid > Block > Thread的三层结构。优化的关键是合理配置这些参数。

```cpp
// Basic kernel | 基础核函数
__global__ void vector_add(float* a, float* b, float* c, int n) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < n) {
        c[idx] = a[idx] + b[idx];
    }
}

// Launch configuration | 启动配置
int blockSize = 256;  // Threads per block | 每个块的线程数
int numBlocks = (n + blockSize - 1) / blockSize;
vector_add<<<numBlocks, blockSize>>>(d_a, d_b, d_c, n);
```

### Memory Hierarchy | 内存层次

```
Speed Comparison | 速度对比:
- Registers | 寄存器: ~1 cycle
- Shared Memory | 共享内存: ~5 cycles  
- L1 Cache | L1缓存: ~25 cycles
- L2 Cache | L2缓存: ~200 cycles
- Global Memory | 全局内存: ~400-800 cycles
```

### Choosing Block Size | 选择块大小

```cpp
// Find optimal block size | 找到最优块大小
int minGridSize, blockSize;
cudaOccupancyMaxPotentialBlockSize(&minGridSize, &blockSize, 
                                   kernel, 0, 0);

// Or use common sizes | 或使用常见大小
// 128, 256, 512 threads per block work well
// 每块128、256、512线程通常效果良好
```

---

## Memory Access Optimization | 内存访问优化

### Coalesced Memory Access | 合并内存访问

Consecutive threads accessing consecutive memory addresses can be coalesced into a single transaction, maximizing bandwidth utilization.

连续线程访问连续内存地址可以合并为单次事务，提升带宽利用率。

```cpp
// Good: Coalesced access | 好: 合并访问
__global__ void coalesced_access(float* data, int n) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < n) {
        data[idx] = data[idx] * 2.0f;  // Consecutive access
    }
}

// Bad: Strided access | 差: 跨步访问
__global__ void strided_access(float* data, int n, int stride) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < n) {
        data[idx * stride] = data[idx * stride] * 2.0f;  // Non-consecutive
    }
}
```

**Performance**: Coalesced access is 5-10x faster than strided access  
**性能**: 合并访问比跨步访问快5-10倍

### Shared Memory Optimization | 共享内存优化

```cpp
// Matrix transpose using shared memory to avoid uncoalesced access
// 矩阵转置 - 使用共享内存避免非合并访问
__global__ void transpose_shared(float* input, float* output, 
                                 int width, int height) {
    __shared__ float tile[32][33];  // +1 to avoid bank conflicts
    
    int x = blockIdx.x * 32 + threadIdx.x;
    int y = blockIdx.y * 32 + threadIdx.y;
    
    // Load from global memory (coalesced) | 从全局内存加载（合并）
    if (x < width && y < height) {
        tile[threadIdx.y][threadIdx.x] = input[y * width + x];
    }
    
    __syncthreads();
    
    // Transpose indices | 转置索引
    x = blockIdx.y * 32 + threadIdx.x;
    y = blockIdx.x * 32 + threadIdx.y;
    
    // Store to global memory (coalesced) | 存储到全局内存（合并）
    if (x < height && y < width) {
        output[y * height + x] = tile[threadIdx.x][threadIdx.y];
    }
}
```

**Performance**: 10-20x speedup over naive transpose  
**性能**: 比朴素转置快10-20倍

### Bank Conflict Avoidance | 避免Bank冲突

```cpp
// Bad: Bank conflicts | 差: Bank冲突
__shared__ float shared[32][32];
float value = shared[threadIdx.x][threadIdx.x];  // Conflicts!

// Good: No bank conflicts - add padding | 好: 无Bank冲突 - 添加填充
__shared__ float shared[32][33];  // Extra column
float value = shared[threadIdx.x][threadIdx.x];  // No conflicts

// Example: Reduction with bank conflict avoidance
// 示例: 避免Bank冲突的归约
__global__ void reduce_no_conflicts(float* input, float* output, int n) {
    __shared__ float sdata[256 + 8];  // Padding to avoid conflicts
    
    int tid = threadIdx.x;
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    
    sdata[tid] = (idx < n) ? input[idx] : 0.0f;
    __syncthreads();
    
    // Reduction without bank conflicts | 无Bank冲突的归约
    for (int s = blockDim.x / 2; s > 0; s >>= 1) {
        if (tid < s) {
            sdata[tid] += sdata[tid + s];
        }
        __syncthreads();
    }
    
    if (tid == 0) output[blockIdx.x] = sdata[0];
}
```

### Memory Alignment | 内存对齐

```cpp
// Ensure proper alignment for coalescing | 确保合并的正确对齐
float* d_data;
cudaMalloc(&d_data, n * sizeof(float));  // Automatically aligned

// For custom allocations | 对于自定义分配
size_t pitch;
cudaMallocPitch(&d_data, &pitch, width * sizeof(float), height);
```

---

## Occupancy Optimization | 占用率优化

### Understanding Occupancy | 理解占用率

Occupancy = Active warps / Maximum warps per SM. High occupancy helps hide memory latency through warp switching.

占用率 = 活跃warp数 / 每个SM的最大warp数。高占用率有助于通过warp切换隐藏内存延迟。

```cpp
// Check occupancy | 检查占用率
int numBlocks;
cudaOccupancyMaxActiveBlocksPerMultiprocessor(&numBlocks, kernel, 
                                              blockSize, 0);

cudaDeviceProp prop;
cudaGetDeviceProperties(&prop, 0);
int maxWarpsPerSM = prop.maxThreadsPerMultiProcessor / 32;
float occupancy = (numBlocks * blockSize / 32.0f) / maxWarpsPerSM;

printf("Occupancy: %.2f%%\n", occupancy * 100);
```

### Register Usage Optimization | 寄存器使用优化

```cpp
// Limit register usage to increase occupancy
// 限制寄存器使用以提高占用率
__global__ void __launch_bounds__(256, 4)
kernel_limited_registers(float* data, int n) {
    // Max 256 threads/block, min 4 blocks/SM
    // 最多256线程/块，最少4个块/SM
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < n) {
        data[idx] = sqrt(data[idx]);
    }
}

// Compile with register limit | 使用寄存器限制编译
// nvcc -maxrregcount=32 kernel.cu
```

### Shared Memory Configuration | 共享内存配置

```cpp
// Configure shared memory vs L1 cache split
// 配置共享内存与L1缓存的分配
cudaFuncSetCacheConfig(kernel, cudaFuncCachePreferShared);  // 48KB shared
// or | 或
cudaFuncSetCacheConfig(kernel, cudaFuncCachePreferL1);      // 48KB L1
// or | 或
cudaFuncSetCacheConfig(kernel, cudaFuncCachePreferEqual);   // 32KB each

// Dynamic shared memory | 动态共享内存
kernel<<<numBlocks, blockSize, sharedMemSize>>>(args);
```

### Balancing Resources | 平衡资源

```cpp
// Calculate occupancy for different configurations
// 计算不同配置的占用率
void find_optimal_config(void* kernel) {
    int maxBlockSize;
    cudaOccupancyMaxPotentialBlockSize(nullptr, &maxBlockSize, kernel, 0, 0);
    
    printf("Optimal block size: %d\n", maxBlockSize);
    
    // Test different block sizes | 测试不同的块大小
    for (int bs = 64; bs <= 1024; bs *= 2) {
        int numBlocks;
        cudaOccupancyMaxActiveBlocksPerMultiprocessor(&numBlocks, kernel, bs, 0);
        float occ = (numBlocks * bs / 32.0f) / 64.0f;  // Assuming 64 max warps
        printf("Block size %d: %.2f%% occupancy\n", bs, occ * 100);
    }
}
```

---

## Kernel Optimization | 核函数优化

### Loop Unrolling | 循环展开

```cpp
// Manual unrolling for reduction | 手动展开归约
__global__ void reduce_unrolled(float* input, float* output, int n) {
    __shared__ float sdata[256];
    int tid = threadIdx.x;
    int idx = blockIdx.x * blockDim.x * 4 + threadIdx.x;
    
    // 4-way unrolled load | 4路展开加载
    float sum = 0.0f;
    if (idx < n) sum += input[idx];
    if (idx + blockDim.x < n) sum += input[idx + blockDim.x];
    if (idx + 2*blockDim.x < n) sum += input[idx + 2*blockDim.x];
    if (idx + 3*blockDim.x < n) sum += input[idx + 3*blockDim.x];
    
    sdata[tid] = sum;
    __syncthreads();
    
    // Unrolled reduction | 展开的归约
    if (blockDim.x >= 512) { if (tid < 256) sdata[tid] += sdata[tid + 256]; __syncthreads(); }
    if (blockDim.x >= 256) { if (tid < 128) sdata[tid] += sdata[tid + 128]; __syncthreads(); }
    if (blockDim.x >= 128) { if (tid < 64) sdata[tid] += sdata[tid + 64]; __syncthreads(); }
    
    // Warp-level reduction (no sync needed) | Warp级归约（无需同步）
    if (tid < 32) {
        volatile float* smem = sdata;
        smem[tid] += smem[tid + 32];
        smem[tid] += smem[tid + 16];
        smem[tid] += smem[tid + 8];
        smem[tid] += smem[tid + 4];
        smem[tid] += smem[tid + 2];
        smem[tid] += smem[tid + 1];
    }
    
    if (tid == 0) output[blockIdx.x] = sdata[0];
}
```

**Performance**: 2-3x speedup over non-unrolled version  
**性能**: 比未展开版本快2-3倍

### Warp-Level Primitives | Warp级原语

```cpp
// Use warp shuffle for efficient communication
// 使用warp shuffle进行高效通信
__global__ void warp_reduce(float* input, float* output, int n) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    float val = (idx < n) ? input[idx] : 0.0f;
    
    // Warp-level reduction using shuffle | 使用shuffle的Warp级归约
    for (int offset = 16; offset > 0; offset /= 2) {
        val += __shfl_down_sync(0xffffffff, val, offset);
    }
    
    // First thread in each warp writes result
    // 每个warp的第一个线程写入结果
    if (threadIdx.x % 32 == 0) {
        atomicAdd(output, val);
    }
}
```

### Kernel Fusion | 核函数融合

```cpp
// Bad: Multiple kernel launches | 差: 多次核函数启动
__global__ void add(float* a, float* b, float* c, int n) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < n) c[idx] = a[idx] + b[idx];
}

__global__ void multiply(float* a, float* b, float* c, int n) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < n) c[idx] = a[idx] * b[idx];
}

// Good: Fused kernel | 好: 融合的核函数
__global__ void add_multiply_fused(float* a, float* b, float* c, 
                                   float* d, float* result, int n) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < n) {
        float temp = a[idx] + b[idx];
        result[idx] = temp * d[idx];
    }
}
```

**Performance**: Eliminates kernel launch overhead and intermediate memory traffic  
**性能**: 消除核函数启动开销和中间内存传输

### Grid-Stride Loops | 网格跨步循环

```cpp
// Grid-stride loop for processing large arrays
// 网格跨步循环处理大数组
__global__ void process_large_array(float* data, int n) {
    int stride = blockDim.x * gridDim.x;
    
    for (int idx = blockIdx.x * blockDim.x + threadIdx.x; 
         idx < n; 
         idx += stride) {
        data[idx] = sqrt(data[idx]);
    }
}

// Launch with fixed grid size | 使用固定网格大小启动
int numBlocks = 256;  // Fixed, not dependent on n
int blockSize = 256;
process_large_array<<<numBlocks, blockSize>>>(d_data, n);
```

---

## Advanced Techniques | 高级技术

### Streams and Concurrency | 流和并发

```cpp
// Overlap computation and memory transfer | 重叠计算和内存传输
cudaStream_t streams[4];
for (int i = 0; i < 4; i++) {
    cudaStreamCreate(&streams[i]);
}

int chunkSize = n / 4;
for (int i = 0; i < 4; i++) {
    int offset = i * chunkSize;
    
    // Async copy H2D | 异步拷贝主机到设备
    cudaMemcpyAsync(&d_data[offset], &h_data[offset], 
                    chunkSize * sizeof(float), 
                    cudaMemcpyHostToDevice, streams[i]);
    
    // Kernel launch | 核函数启动
    kernel<<<numBlocks, blockSize, 0, streams[i]>>>(&d_data[offset], chunkSize);
    
    // Async copy D2H | 异步拷贝设备到主机
    cudaMemcpyAsync(&h_result[offset], &d_result[offset], 
                    chunkSize * sizeof(float), 
                    cudaMemcpyDeviceToHost, streams[i]);
}

cudaDeviceSynchronize();
```

### Unified Memory Optimization | 统一内存优化

```cpp
// Allocate unified memory | 分配统一内存
float* data;
cudaMallocManaged(&data, n * sizeof(float));

// Prefetch to GPU | 预取到GPU
cudaMemPrefetchAsync(data, n * sizeof(float), 0);

// Launch kernel | 启动核函数
kernel<<<numBlocks, blockSize>>>(data, n);

// Prefetch back to CPU | 预取回CPU
cudaMemPrefetchAsync(data, n * sizeof(float), cudaCpuDeviceId);
```

### Cooperative Groups | 协作组

```cpp
#include <cooperative_groups.h>
namespace cg = cooperative_groups;

__global__ void cooperative_kernel(float* data, int n) {
    cg::grid_group grid = cg::this_grid();
    cg::thread_block block = cg::this_thread_block();
    
    int idx = block.group_index().x * block.size() + block.thread_rank();
    
    if (idx < n) {
        data[idx] = sqrt(data[idx]);
    }
    
    // Grid-wide synchronization | 网格范围同步
    grid.sync();
}

// Launch with cooperative groups | 使用协作组启动
void* args[] = {&d_data, &n};
cudaLaunchCooperativeKernel((void*)cooperative_kernel, numBlocks, blockSize, args);
```

### Tensor Cores (for Matrix Operations) | 张量核心（用于矩阵运算）

```cpp
#include <mma.h>
using namespace nvcuda;

__global__ void wmma_kernel(half* A, half* B, float* C, int M, int N, int K) {
    // Declare fragments | 声明片段
    wmma::fragment<wmma::matrix_a, 16, 16, 16, half, wmma::row_major> a_frag;
    wmma::fragment<wmma::matrix_b, 16, 16, 16, half, wmma::col_major> b_frag;
    wmma::fragment<wmma::accumulator, 16, 16, 16, float> c_frag;
    
    // Initialize accumulator | 初始化累加器
    wmma::fill_fragment(c_frag, 0.0f);
    
    // Load matrices | 加载矩阵
    wmma::load_matrix_sync(a_frag, A, K);
    wmma::load_matrix_sync(b_frag, B, K);
    
    // Perform matrix multiplication | 执行矩阵乘法
    wmma::mma_sync(c_frag, a_frag, b_frag, c_frag);
    
    // Store result | 存储结果
    wmma::store_matrix_sync(C, c_frag, N, wmma::mem_row_major);
}
```

**Performance**: 8-10x speedup for FP16 matrix operations  
**性能**: FP16矩阵运算可获得8-10倍加速

---

## Performance Measurement | 性能测量

### CUDA Events | CUDA事件

```cpp
cudaEvent_t start, stop;
cudaEventCreate(&start);
cudaEventCreate(&stop);

cudaEventRecord(start);
kernel<<<numBlocks, blockSize>>>(d_data, n);
cudaEventRecord(stop);

cudaEventSynchronize(stop);
float milliseconds = 0;
cudaEventElapsedTime(&milliseconds, start, stop);

printf("Kernel time: %.3f ms\n", milliseconds);
printf("Bandwidth: %.2f GB/s\n", 
       (n * sizeof(float) * 2) / (milliseconds * 1e6));
```

### NVIDIA Profiler | NVIDIA分析器

```bash
# Use Nsight Compute for kernel profiling | 使用Nsight Compute进行核函数分析
ncu --set full -o profile ./program

# Use Nsight Systems for timeline analysis | 使用Nsight Systems进行时间线分析
nsys profile -o timeline ./program

# Key metrics to check | 要检查的关键指标:
# - Occupancy | 占用率
# - Memory throughput | 内存吞吐量
# - Compute throughput | 计算吞吐量
# - Warp execution efficiency | Warp执行效率
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **Memory Access**: Coalesced access provides 5-10x speedup
   **内存访问**: 合并访问可提供5-10倍加速

2. **Shared Memory**: Reduces global memory traffic by 10-20x
   **共享内存**: 减少全局内存流量10-20倍

3. **Occupancy**: 50-75% occupancy is usually sufficient
   **占用率**: 50-75%的占用率通常足够

4. **Kernel Fusion**: Eliminates launch overhead and memory traffic
   **核函数融合**: 消除启动开销和内存传输

### Optimization Checklist | 优化清单

- [ ] Use coalesced memory access patterns | 使用合并内存访问模式
- [ ] Leverage shared memory for data reuse | 利用共享内存进行数据重用
- [ ] Avoid bank conflicts in shared memory | 避免共享内存中的Bank冲突
- [ ] Optimize occupancy (balance registers/shared memory) | 优化占用率（平衡寄存器/共享内存）
- [ ] Unroll loops in critical kernels | 展开关键核函数中的循环
- [ ] Use warp-level primitives when possible | 尽可能使用Warp级原语
- [ ] Fuse kernels to reduce overhead | 融合核函数以减少开销
- [ ] Use streams for concurrent execution | 使用流进行并发执行
- [ ] Profile with Nsight tools | 使用Nsight工具进行分析
- [ ] Measure bandwidth and compute utilization | 测量带宽和计算利用率

---

**Next**: [Memory Optimization](./03_memory_optimization.md) | [内存优化](./03_memory_optimization.md)
