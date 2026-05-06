# Performance Optimization Guide

## Introduction

This guide covers techniques for optimizing HaLa applications to achieve maximum performance.

## Table of Contents

1. [Profiling and Benchmarking](#profiling-and-benchmarking)
2. [Vectorization](#vectorization)
3. [Memory Optimization](#memory-optimization)
4. [Parallel Computing](#parallel-computing)
5. [GPU Acceleration](#gpu-acceleration)
6. [Algorithm Selection](#algorithm-selection)

## Profiling and Benchmarking

### Timing Operations

```python
import hala
import time

# Simple timing
start = time.time()
result = hala.matmul(A, B)
elapsed = time.time() - start
print(f"Time: {elapsed:.4f} seconds")

# More accurate timing
import timeit
time_taken = timeit.timeit(
    lambda: hala.matmul(A, B),
    number=10
) / 10
print(f"Average time: {time_taken:.4f} seconds")
```

### Using HaLa's Built-in Profiler

```python
# Enable profiling
hala.enable_profiling()

# Your code here
result = hala.matmul(A, B)

# Get profiling results
stats = hala.get_profile_stats()
print(stats)

# Disable profiling
hala.disable_profiling()
```

### Memory Profiling

```python
# Check memory usage
mem_before = hala.get_memory_usage()
A = hala.random.randn(10000, 10000)
mem_after = hala.get_memory_usage()
print(f"Memory used: {(mem_after - mem_before) / 1e9:.2f} GB")

# Track peak memory
hala.reset_peak_memory()
# ... operations ...
peak = hala.get_peak_memory()
print(f"Peak memory: {peak / 1e9:.2f} GB")
```

## Vectorization

### Avoid Loops

**Bad:**
```python
# Slow: Python loop
result = hala.zeros(n)
for i in range(n):
    result[i] = hala.sin(x[i]) + hala.cos(x[i])
```

**Good:**
```python
# Fast: Vectorized operation
result = hala.sin(x) + hala.cos(x)
```

### Broadcasting

```python
# Efficient broadcasting
A = hala.random.randn(1000, 100)
b = hala.random.randn(100)

# Automatically broadcasts b to match A's shape
C = A + b  # Fast

# Avoid explicit loops
# for i in range(1000):
#     C[i, :] = A[i, :] + b  # Slow
```

### Universal Functions (ufuncs)

```python
# Use built-in ufuncs
x = hala.linspace(0, 10, 1000000)

# Fast
y = hala.sin(x) * hala.exp(-x)

# Slow
# y = hala.array([hala.sin(xi) * hala.exp(-xi) for xi in x])
```

## Memory Optimization

### In-place Operations

```python
# Creates temporary arrays (memory inefficient)
A = A + B
A = A * 2
A = hala.sqrt(A)

# In-place operations (memory efficient)
A += B
A *= 2
hala.sqrt(A, out=A)
```

### Preallocate Arrays

**Bad:**
```python
# Growing array dynamically
result = hala.array([])
for i in range(n):
    result = hala.append(result, compute(i))
```

**Good:**
```python
# Preallocate
result = hala.zeros(n)
for i in range(n):
    result[i] = compute(i)
```

### Use Appropriate Data Types

```python
# Float64 (8 bytes per element)
A_f64 = hala.random.randn(10000, 10000)  # ~800 MB

# Float32 (4 bytes per element)
A_f32 = hala.random.randn(10000, 10000, dtype=hala.float32)  # ~400 MB

# For integer data
indices = hala.arange(1000000, dtype=hala.int32)  # 4 MB vs 8 MB for int64
```

### Memory Views and Slicing

```python
# Slicing creates views (no copy)
A = hala.random.randn(1000, 1000)
B = A[100:200, :]  # View, not copy

# Explicit copy when needed
C = A[100:200, :].copy()
```

### Delete Unused Arrays

```python
# Free memory explicitly
A = hala.random.randn(10000, 10000)
# ... use A ...
del A  # Free memory immediately
```

## Parallel Computing

### OpenMP Threading

```python
# Check available cores
n_cores = hala.get_num_cores()
print(f"Available cores: {n_cores}")

# Set number of threads
hala.set_num_threads(n_cores)

# Operations automatically use multiple threads
C = hala.matmul(A, B)  # Parallel
```

### Thread-safe Operations

```python
from concurrent.futures import ThreadPoolExecutor

def process_chunk(chunk):
    return hala.sum(chunk ** 2)

# Split data into chunks
chunks = hala.array_split(data, n_cores)

# Process in parallel
with ThreadPoolExecutor(max_workers=n_cores) as executor:
    results = list(executor.map(process_chunk, chunks))

total = sum(results)
```

### Parallel Loops

```python
# Use HaLa's parallel map
def compute(x):
    return hala.sin(x) * hala.exp(-x)

# Parallel execution
results = hala.parallel_map(compute, data_list, n_jobs=n_cores)
```

## GPU Acceleration

### Check GPU Availability

```python
if hala.has_cuda():
    print(f"GPU: {hala.cuda.get_device_name()}")
    print(f"Memory: {hala.cuda.get_memory_info()}")
else:
    print("CUDA not available")
```

### Transfer Data to GPU

```python
# Create data on CPU
A_cpu = hala.random.randn(5000, 5000)
B_cpu = hala.random.randn(5000, 5000)

# Transfer to GPU
A_gpu = hala.cuda.to_device(A_cpu)
B_gpu = hala.cuda.to_device(B_cpu)

# Compute on GPU
C_gpu = hala.cuda.matmul(A_gpu, B_gpu)

# Transfer back to CPU
C_cpu = hala.cuda.to_host(C_gpu)
```

### Minimize Data Transfers

**Bad:**
```python
# Multiple transfers
for i in range(n):
    A_gpu = hala.cuda.to_device(A_cpu)
    result_gpu = hala.cuda.compute(A_gpu)
    result_cpu = hala.cuda.to_host(result_gpu)
```

**Good:**
```python
# Single transfer
A_gpu = hala.cuda.to_device(A_cpu)
for i in range(n):
    result_gpu = hala.cuda.compute(A_gpu)
result_cpu = hala.cuda.to_host(result_gpu)
```

### GPU Memory Management

```python
# Check GPU memory
free, total = hala.cuda.get_memory_info()
print(f"Free: {free / 1e9:.2f} GB / {total / 1e9:.2f} GB")

# Free GPU memory
del A_gpu
hala.cuda.empty_cache()
```

## Algorithm Selection

### Choose Appropriate Solvers

```python
# For small dense systems: direct solver
x = hala.linalg.solve(A, b)  # LU decomposition

# For large sparse systems: iterative solver
from hala.sparse.linalg import cg
x = cg(A_sparse, b)  # Conjugate gradient

# For symmetric positive definite: Cholesky
L = hala.linalg.cholesky(A)
x = hala.linalg.solve_triangular(L.T, hala.linalg.solve_triangular(L, b, lower=True))
```

### Matrix Decomposition Reuse

**Bad:**
```python
# Solve multiple systems inefficiently
for b in b_list:
    x = hala.linalg.solve(A, b)  # Decomposes A each time
```

**Good:**
```python
# Decompose once, solve multiple times
lu, piv = hala.linalg.lu_factor(A)
for b in b_list:
    x = hala.linalg.lu_solve((lu, piv), b)
```

### Exploit Matrix Structure

```python
# Symmetric matrix
A_sym = (A + A.T) / 2
eigenvals = hala.linalg.eigvalsh(A_sym)  # Faster than eig()

# Sparse matrix
from hala.sparse import csr_matrix
A_sparse = csr_matrix(A)
x = hala.sparse.linalg.spsolve(A_sparse, b)  # Much faster for sparse A
```

## Performance Checklist

- [ ] Profile code to identify bottlenecks
- [ ] Use vectorized operations instead of loops
- [ ] Preallocate arrays
- [ ] Use in-place operations when possible
- [ ] Choose appropriate data types
- [ ] Enable multi-threading for large operations
- [ ] Consider GPU acceleration for very large problems
- [ ] Select appropriate algorithms for your problem
- [ ] Reuse matrix decompositions
- [ ] Exploit matrix structure (symmetric, sparse, etc.)
- [ ] Minimize data transfers (CPU-GPU)
- [ ] Free unused memory

## Benchmarking Example

```python
import hala
import time

def benchmark_matmul(n, dtype=hala.float64):
    """Benchmark matrix multiplication."""
    A = hala.random.randn(n, n, dtype=dtype)
    B = hala.random.randn(n, n, dtype=dtype)
    
    # Warmup
    _ = hala.matmul(A, B)
    
    # Benchmark
    n_runs = 5
    times = []
    for _ in range(n_runs):
        start = time.time()
        C = hala.matmul(A, B)
        times.append(time.time() - start)
    
    avg_time = sum(times) / len(times)
    flops = 2 * n**3 / avg_time / 1e9  # GFLOPS
    
    print(f"Size: {n}x{n}, Dtype: {dtype}")
    print(f"  Time: {avg_time:.4f} s")
    print(f"  Performance: {flops:.2f} GFLOPS")

# Run benchmarks
for n in [100, 500, 1000, 2000]:
    benchmark_matmul(n)
    print()
```

## Next Steps

- [Parallel Computing Guide](parallel_computing.md)
- [Benchmarks](benchmarks.md)
- [Advanced Examples](../../examples/advanced/)
