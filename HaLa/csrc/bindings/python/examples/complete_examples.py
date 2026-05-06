"""
HaLa Python Bindings - Complete Examples
=========================================

This file demonstrates all major features of HaLa Python bindings.
"""

import numpy as np
import hala as hl


def example_basic_arrays():
    """Basic array creation and manipulation"""
    print("=" * 60)
    print("Basic Array Operations")
    print("=" * 60)

    # Create arrays
    a = hl.array([1, 2, 3, 4, 5])
    b = hl.zeros((3, 4))
    c = hl.ones((2, 3))
    d = hl.eye(4)

    print(f"Array a: {a}")
    print(f"Shape: {a.shape}, Size: {a.size}, Dtype: {a.dtype}")

    # Array operations
    reshaped = a.reshape((5, 1))
    print(f"Reshaped: {reshaped.shape}")

    # NumPy interop
    np_array = np.random.randn(5, 5)
    hl_array = hl.array(np_array)
    print(f"From NumPy: {hl_array.shape}")


def example_arithmetic():
    """Arithmetic operations"""
    print("\n" + "=" * 60)
    print("Arithmetic Operations")
    print("=" * 60)

    a = hl.array([1, 2, 3, 4, 5])
    b = hl.array([5, 4, 3, 2, 1])

    # Element-wise operations
    print(f"a + b = {(a + b).numpy()}")
    print(f"a - b = {(a - b).numpy()}")
    print(f"a * b = {(a * b).numpy()}")
    print(f"a / b = {(a / b).numpy()}")

    # Matrix operations
    A = hl.array([[1, 2], [3, 4]])
    B = hl.array([[5, 6], [7, 8]])
    C = A @ B
    print(f"Matrix multiplication:\n{C.numpy()}")


def example_math_functions():
    """Mathematical functions"""
    print("\n" + "=" * 60)
    print("Mathematical Functions")
    print("=" * 60)

    x = hl.linspace(0, 2*np.pi, 10)

    # Trigonometric
    y_sin = hl.sin(x)
    y_cos = hl.cos(x)
    print(f"sin(x): {y_sin.numpy()[:5]}...")
    print(f"cos(x): {y_cos.numpy()[:5]}...")

    # Exponential and logarithmic
    x2 = hl.array([1, 2, 3, 4, 5])
    y_exp = hl.exp(x2)
    y_log = hl.log(x2)
    print(f"exp(x): {y_exp.numpy()}")
    print(f"log(x): {y_log.numpy()}")

    # Other functions
    y_sqrt = hl.sqrt(x2)
    y_abs = hl.abs(hl.array([-1, -2, 3, -4, 5]))
    print(f"sqrt(x): {y_sqrt.numpy()}")
    print(f"abs(x): {y_abs.numpy()}")


def example_reductions():
    """Reduction operations"""
    print("\n" + "=" * 60)
    print("Reduction Operations")
    print("=" * 60)

    data = hl.array([1, 2, 3, 4, 5, 6, 7, 8, 9, 10])

    print(f"Sum: {data.sum()}")
    print(f"Mean: {data.mean()}")
    print(f"Min: {data.min()}")
    print(f"Max: {data.max()}")

    # Multi-dimensional
    matrix = hl.array([[1, 2, 3], [4, 5, 6]])
    print(f"Matrix:\n{matrix.numpy()}")
    print(f"Sum all: {matrix.sum()}")
    print(f"Sum axis 0: {hl.sum(matrix, axis=0).numpy()}")
    print(f"Sum axis 1: {hl.sum(matrix, axis=1).numpy()}")


def example_linear_algebra():
    """Linear algebra operations"""
    print("\n" + "=" * 60)
    print("Linear Algebra")
    print("=" * 60)

    # Solve linear system
    A = hl.array([[3.0, 1.0], [1.0, 2.0]])
    b = hl.array([9.0, 8.0])
    x = hl.linalg.solve(A, b)
    print(f"Solve Ax = b:")
    print(f"A =\n{A.numpy()}")
    print(f"b = {b.numpy()}")
    print(f"x = {x.numpy()}")

    # Matrix inverse
    A_inv = hl.linalg.inv(A)
    print(f"\nMatrix inverse:")
    print(f"A^-1 =\n{A_inv.numpy()}")

    # Determinant
    det = hl.linalg.det(A)
    print(f"\nDeterminant: {det}")

    # Norm
    norm = hl.linalg.norm(A)
    print(f"Frobenius norm: {norm}")

    # Cholesky decomposition
    print(f"\nCholesky decomposition:")
    L = hl.linalg.cholesky(A)
    print(f"L =\n{L.numpy()}")
    print(f"L @ L^T =\n{(L @ L.transpose()).numpy()}")

    # QR decomposition
    print(f"\nQR decomposition:")
    Q, R = hl.linalg.qr(A)
    print(f"Q =\n{Q.numpy()}")
    print(f"R =\n{R.numpy()}")

    # SVD
    print(f"\nSingular Value Decomposition:")
    U, S, Vt = hl.linalg.svd(A)
    print(f"Singular values: {S.numpy()}")

    # Eigenvalues
    print(f"\nEigenvalue decomposition:")
    eigenvalues, eigenvectors = hl.linalg.eigh(A)
    print(f"Eigenvalues: {eigenvalues.numpy()}")
    print(f"Eigenvectors:\n{eigenvectors.numpy()}")


def example_ode_solver():
    """ODE solver example"""
    print("\n" + "=" * 60)
    print("ODE Solver")
    print("=" * 60)

    # Solve dy/dt = -2*y, y(0) = 1
    # Analytical solution: y(t) = exp(-2*t)

    def f(t, y):
        return -2.0 * y

    result = hl.ode.solve_ivp(
        f,
        t_span=(0, 5),
        y0=[1.0],
        method='RK45',
        rtol=1e-6,
        atol=1e-9
    )

    print(f"ODE solution:")
    print(f"Success: {result.success}")
    print(f"Message: {result.message}")
    print(f"Function evaluations: {result.nfev}")
    print(f"Final value: {result.y[-1]}")
    print(f"Expected (exp(-10)): {np.exp(-10)}")


def example_optimization():
    """Optimization example"""
    print("\n" + "=" * 60)
    print("Optimization")
    print("=" * 60)

    # Minimize Rosenbrock function
    def rosenbrock(x):
        return (1 - x[0])**2 + 100*(x[1] - x[0]**2)**2

    result = hl.optim.minimize(
        rosenbrock,
        x0=[0.0, 0.0],
        method='BFGS',
        tol=1e-6
    )

    print(f"Optimization result:")
    print(f"Success: {result.success}")
    print(f"Minimum at: {result.x}")
    print(f"Function value: {result.fun}")
    print(f"Iterations: {result.nit}")
    print(f"Function evaluations: {result.nfev}")


def example_special_functions():
    """Special functions"""
    print("\n" + "=" * 60)
    print("Special Functions")
    print("=" * 60)

    # Gamma function
    x = 5.0
    gamma_x = hl.special.gamma(x)
    print(f"Gamma({x}) = {gamma_x}")
    print(f"Expected (4!) = {np.math.factorial(4)}")

    # Error function
    x = 1.0
    erf_x = hl.special.erf(x)
    print(f"\nerf({x}) = {erf_x}")

    # Bessel functions
    x = 2.0
    j0_x = hl.special.j0(x)
    j1_x = hl.special.j1(x)
    print(f"\nJ0({x}) = {j0_x}")
    print(f"J1({x}) = {j1_x}")


def example_statistics():
    """Statistical functions"""
    print("\n" + "=" * 60)
    print("Statistics")
    print("=" * 60)

    # Generate sample data
    data = hl.array(np.random.randn(1000))

    # Descriptive statistics
    print(f"Mean: {hl.stats.mean(data)}")
    print(f"Median: {hl.stats.median(data)}")
    print(f"Std dev: {np.sqrt(hl.stats.var(data))}")
    print(f"Skewness: {hl.stats.skewness(data)}")
    print(f"Kurtosis: {hl.stats.kurtosis(data)}")

    # Percentiles
    p25 = hl.stats.percentile(data, 25)
    p50 = hl.stats.percentile(data, 50)
    p75 = hl.stats.percentile(data, 75)
    print(f"\nPercentiles:")
    print(f"25th: {p25}")
    print(f"50th: {p50}")
    print(f"75th: {p75}")

    # Hypothesis testing
    t_stat, p_value = hl.stats.ttest_1samp(data, 0.0)
    print(f"\nOne-sample t-test (H0: mean = 0):")
    print(f"t-statistic: {t_stat}")
    print(f"p-value: {p_value}")


def example_signal_processing():
    """Signal processing"""
    print("\n" + "=" * 60)
    print("Signal Processing")
    print("=" * 60)

    # Generate signal
    t = hl.linspace(0, 1, 1000)
    signal = hl.sin(2*np.pi*50*t) + 0.5*hl.sin(2*np.pi*120*t)

    # FFT
    freq_domain = hl.fft.fft(signal)
    frequencies = hl.fft.fftfreq(len(signal), 1/1000)
    print(f"FFT computed, shape: {freq_domain.shape}")

    # Convolution
    kernel = hl.signal.hamming(51)
    filtered = hl.signal.convolve(signal, kernel, mode='same')
    print(f"Filtered signal shape: {filtered.shape}")

    # Windows
    hamming = hl.signal.hamming(100)
    hanning = hl.signal.hanning(100)
    blackman = hl.signal.blackman(100)
    print(f"Window functions created")


def example_image_processing():
    """Image processing"""
    print("\n" + "=" * 60)
    print("Image Processing")
    print("=" * 60)

    # Create synthetic image
    img = hl.array(np.random.rand(256, 256))

    # Gaussian blur
    blurred = hl.image.gaussian_blur(img, sigma=2.0)
    print(f"Blurred image shape: {blurred.shape}")

    # Edge detection
    edges_x = hl.image.sobel(img, axis=0)
    edges_y = hl.image.sobel(img, axis=1)
    print(f"Edge detection completed")

    # Resize
    resized = hl.image.resize(img, 128, 128, interp='bilinear')
    print(f"Resized image shape: {resized.shape}")


def example_performance_comparison():
    """Performance comparison with NumPy"""
    print("\n" + "=" * 60)
    print("Performance Comparison")
    print("=" * 60)

    import time

    n = 1000

    # NumPy
    A_np = np.random.randn(n, n)
    B_np = np.random.randn(n, n)

    start = time.time()
    C_np = A_np @ B_np
    numpy_time = time.time() - start

    # HaLa
    A_hl = hl.array(A_np)
    B_hl = hl.array(B_np)

    start = time.time()
    C_hl = A_hl @ B_hl
    hala_time = time.time() - start

    print(f"Matrix multiplication ({n}x{n}):")
    print(f"NumPy: {numpy_time:.4f}s")
    print(f"HaLa:  {hala_time:.4f}s")
    print(f"Speedup: {numpy_time/hala_time:.2f}x")


def example_memory_management():
    """Memory management"""
    print("\n" + "=" * 60)
    print("Memory Management")
    print("=" * 60)

    # Reset peak memory
    hl.reset_peak_memory()

    print(f"Initial memory: {hl.memory_usage() / 1024**2:.2f} MB")

    # Allocate large array
    large_array = hl.zeros((1000, 1000))
    print(f"After allocation: {hl.memory_usage() / 1024**2:.2f} MB")

    # Delete array
    del large_array
    print(f"After deletion: {hl.memory_usage() / 1024**2:.2f} MB")
    print(f"Peak memory: {hl.peak_memory_usage() / 1024**2:.2f} MB")


def example_type_hints():
    """Type hints example"""
    print("\n" + "=" * 60)
    print("Type Hints")
    print("=" * 60)

    from typing import Tuple

    def process_data(data: hl.Array) -> Tuple[hl.Array, float]:
        """
        Process data with type hints

        Parameters
        ----------
        data : hl.Array
            Input data

        Returns
        -------
        result : hl.Array
            Processed data
        mean : float
            Mean value
        """
        result = hl.sqrt(hl.abs(data))
        mean_val = result.mean()
        return result, mean_val

    data = hl.array([-1, 2, -3, 4, -5])
    result, mean = process_data(data)
    print(f"Result: {result.numpy()}")
    print(f"Mean: {mean}")


def main():
    """Run all examples"""
    print("\n" + "=" * 60)
    print("HaLa Python Bindings - Complete Examples")
    print("=" * 60)

    # Version info
    print(f"\nHaLa version: {hl.version()}")
    print(f"SIMD: {hl.simd_name()}")

    # Run examples
    example_basic_arrays()
    example_arithmetic()
    example_math_functions()
    example_reductions()
    example_linear_algebra()

    # Advanced examples (may not be implemented yet)
    try:
        example_ode_solver()
    except (AttributeError, NotImplementedError) as e:
        print(f"\nODE solver not available: {e}")

    try:
        example_optimization()
    except (AttributeError, NotImplementedError) as e:
        print(f"\nOptimization not available: {e}")

    try:
        example_special_functions()
    except (AttributeError, NotImplementedError) as e:
        print(f"\nSpecial functions not available: {e}")

    try:
        example_statistics()
    except (AttributeError, NotImplementedError) as e:
        print(f"\nStatistics not available: {e}")

    try:
        example_signal_processing()
    except (AttributeError, NotImplementedError) as e:
        print(f"\nSignal processing not available: {e}")

    try:
        example_image_processing()
    except (AttributeError, NotImplementedError) as e:
        print(f"\nImage processing not available: {e}")

    example_performance_comparison()
    example_memory_management()
    example_type_hints()

    print("\n" + "=" * 60)
    print("All examples completed!")
    print("=" * 60)


if __name__ == '__main__':
    main()
