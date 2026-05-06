"""
HaLa Advanced Example: Parallel Computing and GPU Acceleration
===============================================================

Demonstrates:
- Multi-threaded operations with OpenMP
- GPU acceleration with CUDA
- Performance comparison
- Memory management for large datasets

Author: HaLa Development Team
License: See LICENSE file
"""

import hala
import numpy as np
import time


def benchmark_operation(func, *args, name="Operation", n_runs=5):
    """Benchmark a function with multiple runs."""
    times = []
    for _ in range(n_runs):
        start = time.time()
        result = func(*args)
        end = time.time()
        times.append(end - start)

    avg_time = np.mean(times)
    std_time = np.std(times)

    print(f"{name}:")
    print(f"  Average time: {avg_time:.4f} ± {std_time:.4f} seconds")
    print(f"  Best time: {min(times):.4f} seconds")

    return result, avg_time


def parallel_matrix_multiplication():
    """Compare serial vs parallel matrix multiplication."""
    print("\n" + "=" * 60)
    print("Parallel Matrix Multiplication")
    print("=" * 60)

    # Create large matrices
    n = 2000
    print(f"\nMatrix size: {n} x {n}")

    A = hala.random.randn(n, n)
    B = hala.random.randn(n, n)

    # Serial execution
    print("\n--- Serial Execution ---")
    hala.set_num_threads(1)
    C_serial, time_serial = benchmark_operation(
        hala.matmul, A, B, name="Serial matmul"
    )

    # Parallel execution
    print("\n--- Parallel Execution ---")
    n_threads = hala.get_num_cores()
    hala.set_num_threads(n_threads)
    print(f"Using {n_threads} threads")

    C_parallel, time_parallel = benchmark_operation(
        hala.matmul, A, B, name="Parallel matmul"
    )

    # Verify results match
    error = hala.linalg.norm(C_serial - C_parallel) / hala.linalg.norm(C_serial)
    print(f"\nRelative error: {error:.2e}")

    # Speedup
    speedup = time_serial / time_parallel
    print(f"\nSpeedup: {speedup:.2f}x")
    print(f"Efficiency: {speedup / n_threads * 100:.1f}%")


def parallel_element_wise():
    """Demonstrate parallel element-wise operations."""
    print("\n" + "=" * 60)
    print("Parallel Element-wise Operations")
    print("=" * 60)

    # Large array
    n = 10_000_000
    print(f"\nArray size: {n:,} elements")

    x = hala.random.randn(n)

    # Complex computation: y = exp(sin(x) + cos(x))
    def compute(x):
        return hala.exp(hala.sin(x) + hala.cos(x))

    # Serial
    print("\n--- Serial Execution ---")
    hala.set_num_threads(1)
    y_serial, time_serial = benchmark_operation(
        compute, x, name="Serial computation"
    )

    # Parallel
    print("\n--- Parallel Execution ---")
    n_threads = hala.get_num_cores()
    hala.set_num_threads(n_threads)
    print(f"Using {n_threads} threads")

    y_parallel, time_parallel = benchmark_operation(
        compute, x, name="Parallel computation"
    )

    # Verify
    error = hala.linalg.norm(y_serial - y_parallel) / hala.linalg.norm(y_serial)
    print(f"\nRelative error: {error:.2e}")

    speedup = time_serial / time_parallel
    print(f"Speedup: {speedup:.2f}x")


def gpu_acceleration():
    """Demonstrate GPU acceleration (if available)."""
    print("\n" + "=" * 60)
    print("GPU Acceleration")
    print("=" * 60)

    if not hala.has_cuda():
        print("\nCUDA not available, skipping GPU examples")
        return

    print(f"\nGPU: {hala.cuda.get_device_name()}")
    print(f"CUDA version: {hala.cuda.get_version()}")

    # Create data on CPU
    n = 5000
    print(f"\nMatrix size: {n} x {n}")

    A_cpu = hala.random.randn(n, n)
    B_cpu = hala.random.randn(n, n)

    # CPU computation
    print("\n--- CPU Computation ---")
    C_cpu, time_cpu = benchmark_operation(
        hala.matmul, A_cpu, B_cpu, name="CPU matmul"
    )

    # Transfer to GPU
    print("\n--- GPU Computation ---")
    print("Transferring data to GPU...")
    start = time.time()
    A_gpu = hala.cuda.to_device(A_cpu)
    B_gpu = hala.cuda.to_device(B_cpu)
    transfer_time = time.time() - start
    print(f"Transfer time: {transfer_time:.4f} seconds")

    # GPU computation
    C_gpu, time_gpu = benchmark_operation(
        hala.cuda.matmul, A_gpu, B_gpu, name="GPU matmul"
    )

    # Transfer back
    print("\nTransferring result back to CPU...")
    start = time.time()
    C_gpu_cpu = hala.cuda.to_host(C_gpu)
    transfer_back_time = time.time() - start
    print(f"Transfer time: {transfer_back_time:.4f} seconds")

    # Verify
    error = hala.linalg.norm(C_cpu - C_gpu_cpu) / hala.linalg.norm(C_cpu)
    print(f"\nRelative error: {error:.2e}")

    # Performance analysis
    total_gpu_time = transfer_time + time_gpu + transfer_back_time
    print(f"\nTotal GPU time (including transfers): {total_gpu_time:.4f} seconds")
    print(f"Pure computation speedup: {time_cpu / time_gpu:.2f}x")
    print(f"Overall speedup: {time_cpu / total_gpu_time:.2f}x")


def memory_efficient_operations():
    """Demonstrate memory-efficient operations for large datasets."""
    print("\n" + "=" * 60)
    print("Memory-Efficient Operations")
    print("=" * 60)

    n = 10_000
    print(f"\nMatrix size: {n} x {n}")

    # Memory usage before
    mem_before = hala.get_memory_usage()
    print(f"Memory usage before: {mem_before / 1e9:.2f} GB")

    # Create large matrix
    A = hala.random.randn(n, n)

    mem_after_create = hala.get_memory_usage()
    print(f"Memory after creation: {mem_after_create / 1e9:.2f} GB")
    print(f"Matrix size: {A.nbytes / 1e9:.2f} GB")

    # In-place operations (memory efficient)
    print("\n--- In-place Operations ---")

    # Bad: creates temporary arrays
    def not_inplace(A):
        return A + A * 2 + A ** 2

    # Good: uses in-place operations
    def inplace(A):
        A *= 2
        A += A
        hala.square(A, out=A)
        return A

    # Benchmark memory usage
    A_copy = A.copy()

    print("\nNon-in-place version:")
    start = time.time()
    mem_peak = hala.get_peak_memory()
    result1 = not_inplace(A_copy)
    time1 = time.time() - start
    mem_used1 = hala.get_peak_memory() - mem_peak
    print(f"  Time: {time1:.4f} seconds")
    print(f"  Peak memory: {mem_used1 / 1e9:.2f} GB")

    A_copy = A.copy()

    print("\nIn-place version:")
    start = time.time()
    mem_peak = hala.get_peak_memory()
    result2 = inplace(A_copy)
    time2 = time.time() - start
    mem_used2 = hala.get_peak_memory() - mem_peak
    print(f"  Time: {time2:.4f} seconds")
    print(f"  Peak memory: {mem_used2 / 1e9:.2f} GB")

    print(f"\nMemory savings: {(1 - mem_used2/mem_used1) * 100:.1f}%")


def parallel_reduction():
    """Demonstrate parallel reduction operations."""
    print("\n" + "=" * 60)
    print("Parallel Reduction Operations")
    print("=" * 60)

    n = 100_000_000
    print(f"\nArray size: {n:,} elements")

    x = hala.random.randn(n)

    operations = [
        ("Sum", lambda x: hala.sum(x)),
        ("Mean", lambda x: hala.mean(x)),
        ("Max", lambda x: hala.max(x)),
        ("Norm", lambda x: hala.linalg.norm(x)),
    ]

    for name, op in operations:
        print(f"\n--- {name} ---")

        # Serial
        hala.set_num_threads(1)
        result_serial, time_serial = benchmark_operation(
            op, x, name=f"Serial {name.lower()}", n_runs=3
        )

        # Parallel
        n_threads = hala.get_num_cores()
        hala.set_num_threads(n_threads)
        result_parallel, time_parallel = benchmark_operation(
            op, x, name=f"Parallel {name.lower()}", n_runs=3
        )

        # Verify
        rel_error = abs(result_serial - result_parallel) / abs(result_serial)
        print(f"Relative error: {rel_error:.2e}")
        print(f"Speedup: {time_serial / time_parallel:.2f}x")


def main():
    """Run all examples."""
    print("=" * 60)
    print("HaLa Parallel Computing Examples")
    print("=" * 60)

    # System information
    print(f"\nSystem Information:")
    print(f"  CPU cores: {hala.get_num_cores()}")
    print(f"  OpenMP available: {hala.has_openmp()}")
    print(f"  CUDA available: {hala.has_cuda()}")
    print(f"  BLAS backend: {hala.get_blas_backend()}")

    parallel_matrix_multiplication()
    parallel_element_wise()
    gpu_acceleration()
    memory_efficient_operations()
    parallel_reduction()

    print("\n" + "=" * 60)
    print("All examples completed successfully!")
    print("=" * 60)


if __name__ == "__main__":
    main()
