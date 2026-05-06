# Best Practices Guide

Learn how to write efficient, maintainable, and robust code with HaLa.

## Code Organization

### Project Structure

```
my_project/
├── src/
│   ├── __init__.py
│   ├── data_processing.py
│   ├── models.py
│   └── utils.py
├── tests/
│   ├── test_data_processing.py
│   └── test_models.py
├── examples/
│   └── example_usage.py
├── requirements.txt
└── README.md
```

### Module Design

```python
# Good: Clear separation of concerns
# data_processing.py
import hala as hl

def load_data(filepath):
    """Load and preprocess data."""
    return hl.loadtxt(filepath)

def normalize(data):
    """Normalize data to [0, 1]."""
    return (data - hl.min(data)) / (hl.max(data) - hl.min(data))

# models.py
class LinearModel:
    def __init__(self):
        self.weights = None
    
    def fit(self, X, y):
        self.weights = hl.linalg.lstsq(X, y)[0]
    
    def predict(self, X):
        return X @ self.weights
```

## Performance Optimization

### 1. Vectorization

```python
# Bad: Python loops
result = []
for i in range(len(x)):
    result.append(x[i] ** 2 + 2 * x[i] + 1)
result = hl.array(result)

# Good: Vectorized operations
result = x ** 2 + 2 * x + 1
```

### 2. Preallocate Arrays

```python
# Bad: Growing arrays
result = hl.array([])
for i in range(1000):
    result = hl.append(result, compute(i))

# Good: Preallocate
result = hl.zeros(1000)
for i in range(1000):
    result[i] = compute(i)

# Best: Vectorize completely
result = compute(hl.arange(1000))
```

### 3. Use Appropriate Data Types

```python
# Use float32 for better performance when precision allows
x = hl.array(data, dtype=hl.float32)

# Use int32 for indices
indices = hl.array([0, 1, 2], dtype=hl.int32)
```

### 4. In-place Operations

```python
# Creates new array
x = x + 1

# In-place (saves memory)
x += 1
hl.add(x, 1, out=x)
```

### 5. Avoid Unnecessary Copies

```python
# Creates copy
y = x[:]

# Creates view (shares memory)
y = x

# Explicit copy when needed
y = x.copy()
```

## Memory Management

### Monitor Memory Usage

```python
import hala as hl

# Check memory usage
print(f"Allocated: {hl.memory.get_allocated() / 1e9:.2f} GB")
print(f"Reserved: {hl.memory.get_reserved() / 1e9:.2f} GB")

# Clear cache
hl.memory.empty_cache()
```

### Process Large Datasets in Chunks

```python
def process_large_file(filepath, chunk_size=10000):
    results = []
    with open(filepath) as f:
        while True:
            chunk = read_chunk(f, chunk_size)
            if chunk is None:
                break
            result = process(chunk)
            results.append(result)
    return hl.concatenate(results)
```

### Use Memory-mapped Files

```python
# For very large arrays
data = hl.memmap('large_data.dat', dtype=hl.float32, 
                 mode='r', shape=(1000000, 1000))
```

## Error Handling

### Validate Inputs

```python
def compute_mean(x):
    if not isinstance(x, hl.ndarray):
        raise TypeError("Input must be a HaLa array")
    if x.size == 0:
        raise ValueError("Cannot compute mean of empty array")
    return hl.mean(x)
```

### Handle Numerical Issues

```python
# Check for NaN and Inf
if hl.any(hl.isnan(x)):
    raise ValueError("Input contains NaN values")

if hl.any(hl.isinf(x)):
    raise ValueError("Input contains infinite values")

# Numerical stability
# Bad: Can overflow
result = hl.exp(x) / hl.sum(hl.exp(x))

# Good: Numerically stable
x_max = hl.max(x)
exp_x = hl.exp(x - x_max)
result = exp_x / hl.sum(exp_x)
```

### Use Context Managers

```python
# Temporary backend switch
with hl.backends.use('cuda'):
    result = compute_on_gpu(data)

# Temporary precision change
with hl.precision(hl.float64):
    accurate_result = sensitive_computation(data)
```

## Testing Strategies

### Unit Tests

```python
import unittest
import hala as hl

class TestLinearAlgebra(unittest.TestCase):
    def test_matrix_multiply(self):
        A = hl.array([[1, 2], [3, 4]])
        B = hl.array([[5, 6], [7, 8]])
        C = A @ B
        expected = hl.array([[19, 22], [43, 50]])
        hl.testing.assert_array_equal(C, expected)
    
    def test_matrix_inverse(self):
        A = hl.array([[1, 2], [3, 4]])
        A_inv = hl.linalg.inv(A)
        identity = A @ A_inv
        hl.testing.assert_array_almost_equal(
            identity, hl.eye(2), decimal=10
        )
```

### Numerical Tolerance

```python
# Use appropriate tolerance for floating-point comparisons
hl.testing.assert_allclose(result, expected, rtol=1e-5, atol=1e-8)

# For approximate equality
assert hl.allclose(a, b, rtol=1e-5)
```

### Property-based Testing

```python
from hypothesis import given
from hypothesis.strategies import floats
import hala as hl

@given(floats(min_value=-100, max_value=100))
def test_sqrt_property(x):
    if x >= 0:
        result = hl.sqrt(x)
        assert hl.allclose(result ** 2, x, rtol=1e-5)
```

## Documentation

### Docstrings

```python
def solve_linear_system(A, b, method='lu'):
    """
    Solve the linear system Ax = b.
    
    Parameters
    ----------
    A : array_like, shape (n, n)
        Coefficient matrix
    b : array_like, shape (n,) or (n, k)
        Right-hand side vector or matrix
    method : {'lu', 'qr', 'cholesky'}, optional
        Solution method (default: 'lu')
    
    Returns
    -------
    x : ndarray, shape (n,) or (n, k)
        Solution to the system
    
    Raises
    ------
    ValueError
        If A is singular or dimensions don't match
    
    Examples
    --------
    >>> A = hl.array([[3, 1], [1, 2]])
    >>> b = hl.array([9, 8])
    >>> x = solve_linear_system(A, b)
    >>> print(x)
    [2. 3.]
    
    Notes
    -----
    For large sparse systems, consider using sparse solvers.
    
    References
    ----------
    .. [1] Golub, G. H., & Van Loan, C. F. (2013). Matrix computations.
    """
    A = hl.asarray(A)
    b = hl.asarray(b)
    
    if A.shape[0] != A.shape[1]:
        raise ValueError("A must be square")
    if A.shape[0] != b.shape[0]:
        raise ValueError("Dimensions don't match")
    
    if method == 'lu':
        return hl.linalg.solve(A, b)
    elif method == 'qr':
        Q, R = hl.linalg.qr(A)
        return hl.linalg.solve(R, Q.T @ b)
    elif method == 'cholesky':
        L = hl.linalg.cholesky(A)
        y = hl.linalg.solve(L, b)
        return hl.linalg.solve(L.T, y)
    else:
        raise ValueError(f"Unknown method: {method}")
```

## Debugging

### Enable Debugging Mode

```python
import hala as hl

# Enable debug mode
hl.set_debug_mode(True)

# Check for numerical issues
hl.seterr(all='raise')  # Raise exceptions on numerical errors
```

### Profiling

```python
import hala as hl
from hala.profiler import profile

@profile
def expensive_computation(x):
    return hl.linalg.svd(x @ x.T)

# Run and see profiling results
result = expensive_computation(data)
```

### Visualization for Debugging

```python
# Visualize intermediate results
import hala as hl
from hala.visualization import imshow

def debug_image_processing(image):
    # Show original
    imshow(image, title='Original')
    
    # Show after each step
    filtered = apply_filter(image)
    imshow(filtered, title='After filtering')
    
    segmented = segment(filtered)
    imshow(segmented, title='After segmentation')
    
    return segmented
```

## Reproducibility

### Set Random Seeds

```python
import hala as hl

# Set seed for reproducibility
hl.random.seed(42)

# Generate random data
data = hl.random.randn(100, 10)
```

### Version Control

```python
# Save version information
import hala as hl

print(f"HaLa version: {hl.__version__}")
print(f"Backend: {hl.backends.get_current()}")
print(f"Device: {hl.get_default_device()}")
```

## Parallel Computing

### Multi-threading

```python
import hala as hl

# Set number of threads
hl.set_num_threads(8)

# Parallel operations are automatic
result = hl.matmul(large_matrix_a, large_matrix_b)
```

### GPU Acceleration

```python
import hala as hl

if hl.cuda.is_available():
    # Move data to GPU
    x_gpu = x.to('cuda')
    y_gpu = y.to('cuda')
    
    # Compute on GPU
    result_gpu = x_gpu @ y_gpu
    
    # Move back to CPU
    result = result_gpu.to('cpu')
```

## Common Pitfalls

### 1. Modifying Arrays During Iteration

```python
# Bad: Modifying array being iterated
for i in range(len(x)):
    x[i] = x[i] ** 2  # Can cause issues

# Good: Create new array or use vectorization
x = x ** 2
```

### 2. Broadcasting Mistakes

```python
# Be careful with shapes
A = hl.array([[1, 2, 3]])  # shape (1, 3)
B = hl.array([[1], [2], [3]])  # shape (3, 1)
C = A + B  # shape (3, 3) - might not be intended!
```

### 3. Integer Division

```python
# Bad: Integer division in Python 2 style
result = 5 / 2  # 2 in Python 2, 2.5 in Python 3

# Good: Be explicit
result = 5 // 2  # Integer division: 2
result = 5 / 2   # Float division: 2.5
```

### 4. Comparing Floating-Point Numbers

```python
# Bad: Direct comparison
if x == 0.1 + 0.2:  # Might fail due to floating-point precision

# Good: Use tolerance
if hl.allclose(x, 0.1 + 0.2):
```

## Next Steps

- [Performance Optimization Guide](performance.md) - Advanced performance tuning
- [Troubleshooting Manual](troubleshooting.md) - Common issues and solutions
- [API Reference](../api/) - Detailed API documentation
