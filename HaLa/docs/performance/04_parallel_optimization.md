# Parallel Optimization Guide | 并行优化指南

## Table of Contents | 目录

1. [OpenMP Best Practices](#openmp-best-practices) | OpenMP最佳实践
2. [MPI Optimization](#mpi-optimization) | MPI优化
3. [Asynchronous Execution](#asynchronous-execution) | 异步执行
4. [Load Balancing](#load-balancing) | 负载均衡
5. [Synchronization](#synchronization) | 同步

---

## OpenMP Best Practices | OpenMP最佳实践

### Basic Parallelization | 基本并行化

```cpp
// Simple parallel loop | 简单并行循环
void parallel_sum(float* data, size_t n, float* result) {
    float sum = 0.0f;
    
    #pragma omp parallel for reduction(+:sum)
    for (size_t i = 0; i < n; i++) {
        sum += data[i];
    }
    
    *result = sum;
}

// Parallel matrix multiplication | 并行矩阵乘法
void matmul_parallel(float* A, float* B, float* C, int N) {
    #pragma omp parallel for collapse(2)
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

### Thread Affinity | 线程亲和性

```cpp
// Set thread affinity for better cache locality
// 设置线程亲和性以获得更好的缓存局部性

// Compact: threads close together | 紧凑: 线程靠近
#pragma omp parallel proc_bind(close)
{
    // Work here | 在此工作
}

// Spread: threads far apart | 分散: 线程分散
#pragma omp parallel proc_bind(spread)
{
    // Work here | 在此工作
}

// Master: bind to master thread's place | 主线程: 绑定到主线程位置
#pragma omp parallel proc_bind(master)
{
    // Work here | 在此工作
}
```

### NUMA-Aware Initialization | NUMA感知初始化

```cpp
// First-touch policy: initialize data in parallel
// 首次触摸策略: 并行初始化数据
void numa_aware_init(float* data, size_t n) {
    #pragma omp parallel for
    for (size_t i = 0; i < n; i++) {
        data[i] = 0.0f;  // Each thread initializes its chunk
    }
}

// Then process in parallel with same distribution
// 然后以相同分布并行处理
void numa_aware_process(float* data, size_t n) {
    #pragma omp parallel for
    for (size_t i = 0; i < n; i++) {
        data[i] = sqrt(data[i]);  // Same thread accesses same data
    }
}
```

**Performance**: 2-3x speedup on NUMA systems  
**性能**: 在NUMA系统上可获得2-3倍加速

### Task Parallelism | 任务并行

```cpp
// Task-based parallelism for irregular workloads
// 基于任务的并行处理不规则工作负载
void process_tree(Node* root) {
    if (!root) return;
    
    #pragma omp task
    {
        process_node(root);
    }
    
    #pragma omp task
    {
        process_tree(root->left);
    }
    
    #pragma omp task
    {
        process_tree(root->right);
    }
    
    #pragma omp taskwait
}

// Launch tasks | 启动任务
#pragma omp parallel
{
    #pragma omp single
    {
        process_tree(root);
    }
}
```

### Avoiding False Sharing | 避免伪共享

```cpp
// Bad: False sharing | 差: 伪共享
float partial_sums[NUM_THREADS];

#pragma omp parallel
{
    int tid = omp_get_thread_num();
    for (int i = tid; i < n; i += NUM_THREADS) {
        partial_sums[tid] += data[i];  // False sharing!
    }
}

// Good: Padded to cache line | 好: 填充到缓存行
struct alignas(64) PaddedSum {
    float value;
    char padding[60];
};
PaddedSum partial_sums[NUM_THREADS];

#pragma omp parallel
{
    int tid = omp_get_thread_num();
    for (int i = tid; i < n; i += NUM_THREADS) {
        partial_sums[tid].value += data[i];  // No false sharing
    }
}
```

**Performance**: 5-10x speedup by avoiding false sharing  
**性能**: 避免伪共享可获得5-10倍加速

### Dynamic Scheduling | 动态调度

```cpp
// Static scheduling (default) | 静态调度（默认）
#pragma omp parallel for schedule(static)
for (int i = 0; i < n; i++) {
    process(data[i]);  // Equal work per iteration
}

// Dynamic scheduling for load imbalance | 动态调度处理负载不平衡
#pragma omp parallel for schedule(dynamic, 64)
for (int i = 0; i < n; i++) {
    process(data[i]);  // Variable work per iteration
}

// Guided scheduling | 引导调度
#pragma omp parallel for schedule(guided)
for (int i = 0; i < n; i++) {
    process(data[i]);  // Decreasing chunk sizes
}
```

---

## MPI Optimization | MPI优化

### Non-Blocking Communication | 非阻塞通信

```cpp
// Bad: Blocking communication | 差: 阻塞通信
MPI_Send(send_buf, count, MPI_FLOAT, dest, tag, MPI_COMM_WORLD);
MPI_Recv(recv_buf, count, MPI_FLOAT, source, tag, MPI_COMM_WORLD, &status);

// Good: Non-blocking communication | 好: 非阻塞通信
MPI_Request send_req, recv_req;
MPI_Isend(send_buf, count, MPI_FLOAT, dest, tag, MPI_COMM_WORLD, &send_req);
MPI_Irecv(recv_buf, count, MPI_FLOAT, source, tag, MPI_COMM_WORLD, &recv_req);

// Do computation while communication happens | 通信时进行计算
compute_internal_data();

// Wait for communication to complete | 等待通信完成
MPI_Wait(&send_req, &status);
MPI_Wait(&recv_req, &status);
```

### Collective Operations | 集合操作

```cpp
// Efficient reduction | 高效归约
float local_sum = compute_local_sum();
float global_sum;
MPI_Allreduce(&local_sum, &global_sum, 1, MPI_FLOAT, MPI_SUM, MPI_COMM_WORLD);

// Efficient broadcast | 高效广播
if (rank == 0) {
    // Prepare data | 准备数据
}
MPI_Bcast(data, count, MPI_FLOAT, 0, MPI_COMM_WORLD);

// Efficient gather | 高效收集
MPI_Gather(local_data, local_count, MPI_FLOAT,
           global_data, local_count, MPI_FLOAT, 0, MPI_COMM_WORLD);

// Efficient scatter | 高效分散
MPI_Scatter(global_data, chunk_size, MPI_FLOAT,
            local_data, chunk_size, MPI_FLOAT, 0, MPI_COMM_WORLD);
```

### Derived Datatypes | 派生数据类型

```cpp
// Send non-contiguous data efficiently | 高效发送非连续数据

// Bad: Multiple sends | 差: 多次发送
for (int i = 0; i < n; i++) {
    MPI_Send(&matrix[i][start], count, MPI_FLOAT, dest, tag, MPI_COMM_WORLD);
}

// Good: Derived datatype | 好: 派生数据类型
MPI_Datatype column_type;
MPI_Type_vector(n, count, stride, MPI_FLOAT, &column_type);
MPI_Type_commit(&column_type);

MPI_Send(&matrix[0][start], 1, column_type, dest, tag, MPI_COMM_WORLD);

MPI_Type_free(&column_type);
```

**Performance**: 10-100x reduction in message count  
**性能**: 消息数量减少10-100倍

### One-Sided Communication | 单边通信

```cpp
// RMA (Remote Memory Access) for low-latency communication
// RMA（远程内存访问）用于低延迟通信

MPI_Win win;
float* shared_data;

// Create window | 创建窗口
MPI_Win_allocate(size * sizeof(float), sizeof(float), MPI_INFO_NULL,
                 MPI_COMM_WORLD, &shared_data, &win);

// Put data to remote process | 将数据放到远程进程
MPI_Win_lock(MPI_LOCK_EXCLUSIVE, target_rank, 0, win);
MPI_Put(local_data, count, MPI_FLOAT, target_rank, offset, count, MPI_FLOAT, win);
MPI_Win_unlock(target_rank, win);

// Get data from remote process | 从远程进程获取数据
MPI_Win_lock(MPI_LOCK_SHARED, target_rank, 0, win);
MPI_Get(local_data, count, MPI_FLOAT, target_rank, offset, count, MPI_FLOAT, win);
MPI_Win_unlock(target_rank, win);

MPI_Win_free(&win);
```

### Hybrid MPI+OpenMP | 混合MPI+OpenMP

```cpp
// Initialize MPI with thread support | 初始化支持线程的MPI
int provided;
MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);

int rank, size;
MPI_Comm_rank(MPI_COMM_WORLD, &rank);
MPI_Comm_size(MPI_COMM_WORLD, &size);

// Hybrid parallelization | 混合并行化
#pragma omp parallel
{
    int tid = omp_get_thread_num();
    int num_threads = omp_get_num_threads();
    
    // Each MPI rank has multiple OpenMP threads
    // 每个MPI rank有多个OpenMP线程
    size_t chunk_size = n / (size * num_threads);
    size_t start = (rank * num_threads + tid) * chunk_size;
    size_t end = start + chunk_size;
    
    for (size_t i = start; i < end; i++) {
        data[i] = compute(data[i]);
    }
}

MPI_Finalize();
```

**Performance**: Better scaling on multi-core clusters  
**性能**: 在多核集群上更好的扩展性

---

## Asynchronous Execution | 异步执行

### C++ Async | C++异步

```cpp
#include <future>
#include <vector>

// Launch async tasks | 启动异步任务
std::vector<std::future<float>> futures;

for (int i = 0; i < num_tasks; i++) {
    futures.push_back(std::async(std::launch::async, [i, &data]() {
        return compute_chunk(data, i);
    }));
}

// Collect results | 收集结果
float total = 0.0f;
for (auto& future : futures) {
    total += future.get();
}
```

### Thread Pool | 线程池

```cpp
class ThreadPool {
private:
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex queue_mutex;
    std::condition_variable condition;
    bool stop;
    
public:
    ThreadPool(size_t num_threads) : stop(false) {
        for (size_t i = 0; i < num_threads; i++) {
            workers.emplace_back([this] {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(queue_mutex);
                        condition.wait(lock, [this] { 
                            return stop || !tasks.empty(); 
                        });
                        
                        if (stop && tasks.empty()) return;
                        
                        task = std::move(tasks.front());
                        tasks.pop();
                    }
                    task();
                }
            });
        }
    }
    
    template<class F>
    void enqueue(F&& f) {
        {
            std::unique_lock<std::mutex> lock(queue_mutex);
            tasks.emplace(std::forward<F>(f));
        }
        condition.notify_one();
    }
    
    ~ThreadPool() {
        {
            std::unique_lock<std::mutex> lock(queue_mutex);
            stop = true;
        }
        condition.notify_all();
        for (std::thread& worker : workers) {
            worker.join();
        }
    }
};

// Usage | 使用
ThreadPool pool(8);
for (int i = 0; i < 100; i++) {
    pool.enqueue([i] {
        process_task(i);
    });
}
```

### Pipeline Parallelism | 流水线并行

```cpp
// Three-stage pipeline | 三级流水线
void pipeline_process(std::vector<Data>& input) {
    std::queue<Data> stage1_output;
    std::queue<Data> stage2_output;
    std::mutex mutex1, mutex2;
    
    // Stage 1: Load and preprocess | 阶段1: 加载和预处理
    std::thread stage1([&]() {
        for (auto& item : input) {
            Data processed = preprocess(item);
            std::lock_guard<std::mutex> lock(mutex1);
            stage1_output.push(processed);
        }
    });
    
    // Stage 2: Compute | 阶段2: 计算
    std::thread stage2([&]() {
        while (true) {
            Data item;
            {
                std::lock_guard<std::mutex> lock(mutex1);
                if (stage1_output.empty()) {
                    std::this_thread::sleep_for(std::chrono::microseconds(10));
                    continue;
                }
                item = stage1_output.front();
                stage1_output.pop();
            }
            
            Data result = compute(item);
            
            {
                std::lock_guard<std::mutex> lock(mutex2);
                stage2_output.push(result);
            }
        }
    });
    
    // Stage 3: Store results | 阶段3: 存储结果
    std::thread stage3([&]() {
        while (true) {
            Data item;
            {
                std::lock_guard<std::mutex> lock(mutex2);
                if (stage2_output.empty()) {
                    std::this_thread::sleep_for(std::chrono::microseconds(10));
                    continue;
                }
                item = stage2_output.front();
                stage2_output.pop();
            }
            
            store_result(item);
        }
    });
    
    stage1.join();
    stage2.join();
    stage3.join();
}
```

---

## Load Balancing | 负载均衡

### Static Load Balancing | 静态负载均衡

```cpp
// Equal-sized chunks | 等大小块
void static_balance(float* data, size_t n, int num_threads) {
    size_t chunk_size = n / num_threads;
    
    #pragma omp parallel
    {
        int tid = omp_get_thread_num();
        size_t start = tid * chunk_size;
        size_t end = (tid == num_threads - 1) ? n : start + chunk_size;
        
        for (size_t i = start; i < end; i++) {
            data[i] = compute(data[i]);
        }
    }
}
```

### Dynamic Load Balancing | 动态负载均衡

```cpp
// Work stealing for irregular workloads | 工作窃取处理不规则工作负载
class WorkQueue {
private:
    std::vector<Task> tasks;
    std::atomic<size_t> next_task{0};
    
public:
    void add_task(Task task) {
        tasks.push_back(task);
    }
    
    bool get_task(Task& task) {
        size_t idx = next_task.fetch_add(1);
        if (idx >= tasks.size()) return false;
        task = tasks[idx];
        return true;
    }
};

void dynamic_balance(WorkQueue& queue, int num_threads) {
    #pragma omp parallel num_threads(num_threads)
    {
        Task task;
        while (queue.get_task(task)) {
            process_task(task);
        }
    }
}
```

### Guided Self-Scheduling | 引导自调度

```cpp
// Decreasing chunk sizes for better load balance
// 递减块大小以获得更好的负载均衡
void guided_scheduling(float* data, size_t n) {
    std::atomic<size_t> next_idx{0};
    size_t remaining = n;
    
    #pragma omp parallel
    {
        int num_threads = omp_get_num_threads();
        
        while (true) {
            // Chunk size decreases over time | 块大小随时间递减
            size_t chunk_size = std::max(1UL, remaining / (2 * num_threads));
            size_t start = next_idx.fetch_add(chunk_size);
            
            if (start >= n) break;
            
            size_t end = std::min(start + chunk_size, n);
            remaining -= (end - start);
            
            for (size_t i = start; i < end; i++) {
                data[i] = compute(data[i]);
            }
        }
    }
}
```

**Performance**: 20-50% improvement for irregular workloads  
**性能**: 不规则工作负载可提升20-50%

---

## Synchronization | 同步

### Lock-Free Programming | 无锁编程

```cpp
// Lock-free stack | 无锁栈
template<typename T>
class LockFreeStack {
private:
    struct Node {
        T data;
        Node* next;
    };
    
    std::atomic<Node*> head{nullptr};
    
public:
    void push(const T& data) {
        Node* new_node = new Node{data, nullptr};
        new_node->next = head.load();
        
        while (!head.compare_exchange_weak(new_node->next, new_node)) {
            // Retry | 重试
        }
    }
    
    bool pop(T& result) {
        Node* old_head = head.load();
        
        while (old_head && 
               !head.compare_exchange_weak(old_head, old_head->next)) {
            // Retry | 重试
        }
        
        if (!old_head) return false;
        
        result = old_head->data;
        delete old_head;
        return true;
    }
};
```

**Performance**: 10-100x faster than mutex-based stack  
**性能**: 比基于互斥锁的栈快10-100倍

### Read-Write Locks | 读写锁

```cpp
#include <shared_mutex>

class ConcurrentCache {
private:
    std::unordered_map<int, float> cache;
    mutable std::shared_mutex mutex;
    
public:
    // Multiple readers can access simultaneously
    // 多个读者可以同时访问
    bool get(int key, float& value) const {
        std::shared_lock<std::shared_mutex> lock(mutex);
        auto it = cache.find(key);
        if (it == cache.end()) return false;
        value = it->second;
        return true;
    }
    
    // Only one writer at a time | 一次只有一个写者
    void put(int key, float value) {
        std::unique_lock<std::shared_mutex> lock(mutex);
        cache[key] = value;
    }
};
```

### Barrier Synchronization | 屏障同步

```cpp
// OpenMP barrier | OpenMP屏障
#pragma omp parallel
{
    // Phase 1 | 阶段1
    compute_phase1();
    
    #pragma omp barrier  // Wait for all threads | 等待所有线程
    
    // Phase 2 | 阶段2
    compute_phase2();
}

// Custom barrier | 自定义屏障
class Barrier {
private:
    std::mutex mutex;
    std::condition_variable cv;
    size_t count;
    size_t waiting;
    size_t generation;
    
public:
    Barrier(size_t count) : count(count), waiting(0), generation(0) {}
    
    void wait() {
        std::unique_lock<std::mutex> lock(mutex);
        size_t gen = generation;
        
        if (++waiting == count) {
            generation++;
            waiting = 0;
            cv.notify_all();
        } else {
            cv.wait(lock, [this, gen] { return gen != generation; });
        }
    }
};
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **OpenMP**: Easy parallelization with good scaling up to 64 cores
   **OpenMP**: 易于并行化，在64核以内扩展良好

2. **MPI**: Necessary for distributed memory systems (clusters)
   **MPI**: 分布式内存系统（集群）所必需

3. **Async**: Overlap I/O and computation for better utilization
   **异步**: 重叠I/O和计算以获得更好的利用率

4. **Load Balancing**: Critical for irregular workloads
   **负载均衡**: 对不规则工作负载至关重要

5. **Synchronization**: Minimize locks, use lock-free when possible
   **同步**: 最小化锁，尽可能使用无锁

### Scaling Efficiency | 扩展效率

```
Ideal scaling: Speedup = N (number of cores)
Good scaling: Speedup > 0.8 * N
Acceptable: Speedup > 0.5 * N

理想扩展: 加速比 = N（核心数）
良好扩展: 加速比 > 0.8 * N
可接受: 加速比 > 0.5 * N
```

### Best Practices Checklist | 最佳实践清单

- [ ] Use OpenMP for shared memory parallelism | 使用OpenMP进行共享内存并行
- [ ] Use MPI for distributed memory parallelism | 使用MPI进行分布式内存并行
- [ ] Avoid false sharing with proper padding | 通过适当填充避免伪共享
- [ ] Use non-blocking communication in MPI | 在MPI中使用非阻塞通信
- [ ] Implement dynamic load balancing for irregular workloads | 为不规则工作负载实现动态负载均衡
- [ ] Minimize synchronization overhead | 最小化同步开销
- [ ] Use lock-free data structures when possible | 尽可能使用无锁数据结构
- [ ] Profile parallel efficiency | 分析并行效率
- [ ] Test scaling on target hardware | 在目标硬件上测试扩展性
- [ ] Consider hybrid MPI+OpenMP for clusters | 考虑在集群上使用混合MPI+OpenMP

---

**Next**: [I/O Optimization](./05_io_optimization.md) | [I/O优化](./05_io_optimization.md)
