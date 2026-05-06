# Quick Start Tutorial

Get started with HaLa in just 5 minutes! This tutorial will walk you through the basics.

## Installation

If you haven't installed HaLa yet:

```bash
pip install hala
```

## Your First HaLa Program

Let's start with a simple example:

```python
import hala as hl

# Create arrays
x = hl.array([1, 2, 3, 4, 5])
y = hl.array([2, 4, 6, 8, 10])

# Perform operations
z = x + y
print(f"Sum: {z}")

# Compute statistics
mean = hl.mean(x)
std = hl.std(x)
print(f"Mean: {mean}, Std: {std}")
```

Output:
```
Sum: [ 3  6  9 12 15]
Mean: 3.0, Std: 1.4142135623730951
```

## Basic Array Operations

### Creating Arrays

```python
import hala as hl

# From Python lists
a = hl.array([1, 2, 3])

# Zeros and ones
b = hl.zeros(5)
c = hl.ones((3, 3))

# Identity matrix
d = hl.eye(4)

# Ranges
e = hl.arange(0, 10, 2)  # [0, 2, 4, 6, 8]
f = hl.linspace(0, 1, 5)  # [0.0, 0.25, 0.5, 0.75, 1.0]

# Random arrays
g = hl.random.rand(3, 3)  # Uniform [0, 1)
h = hl.random.randn(3, 3)  # Standard normal
```

### Array Properties

```python
x = hl.array([[1, 2, 3], [4, 5, 6]])

print(x.shape)   # (2, 3)
print(x.ndim)    # 2
print(x.size)    # 6
print(x.dtype)   # float64
```

### Indexing and Slicing

```python
x = hl.array([[1, 2, 3], [4, 5, 6], [7, 8, 9]])

# Single element
print(x[0, 0])  # 1

# Rows and columns
print(x[0, :])  # [1, 2, 3]
print(x[:, 1])  # [2, 5, 8]

# Subarray
print(x[0:2, 1:3])  # [[2, 3], [5, 6]]
```

## Mathematical Operations

### Element-wise Operations

```python
a = hl.array([1, 2, 3, 4])
b = hl.array([5, 6, 7, 8])

# Arithmetic
print(a + b)  # [ 6  8 10 12]
print(a * b)  # [ 5 12 21 32]
print(a ** 2)  # [ 1  4  9 16]

# Mathematical functions
print(hl.sqrt(a))  # [1.0, 1.414, 1.732, 2.0]
print(hl.exp(a))   # [2.718, 7.389, 20.086, 54.598]
print(hl.sin(a))   # [0.841, 0.909, 0.141, -0.757]
```

### Aggregation Functions

```python
x = hl.array([[1, 2, 3], [4, 5, 6]])

print(hl.sum(x))      # 21
print(hl.mean(x))     # 3.5
print(hl.max(x))      # 6
print(hl.min(x))      # 1

# Along axes
print(hl.sum(x, axis=0))   # [5, 7, 9]
print(hl.mean(x, axis=1))  # [2.0, 5.0]
```

## Linear Algebra

### Matrix Operations

```python
# Matrix multiplication
A = hl.array([[1, 2], [3, 4]])
B = hl.array([[5, 6], [7, 8]])
C = A @ B  # or hl.matmul(A, B)
print(C)
# [[19 22]
#  [43 50]]

# Transpose
print(A.T)
# [[1 3]
#  [2 4]]

# Determinant
det = hl.linalg.det(A)
print(det)  # -2.0

# Inverse
A_inv = hl.linalg.inv(A)
print(A_inv)
# [[-2.   1. ]
#  [ 1.5 -0.5]]
```

### Solving Linear Systems

```python
# Solve Ax = b
A = hl.array([[3, 1], [1, 2]])
b = hl.array([9, 8])
x = hl.linalg.solve(A, b)
print(x)  # [2. 3.]

# Verify solution
print(A @ x)  # [9. 8.]
```

### Eigenvalues and Eigenvectors

```python
A = hl.array([[4, -2], [1, 1]])
eigenvalues, eigenvectors = hl.linalg.eig(A)
print(f"Eigenvalues: {eigenvalues}")
print(f"Eigenvectors:\n{eigenvectors}")
```

## Numerical Computing

### Integration

```python
from hala.integrate import quad

# Integrate x^2 from 0 to 1
def f(x):
    return x**2

result, error = quad(f, 0, 1)
print(f"Integral: {result:.6f} ± {error:.2e}")
# Integral: 0.333333 ± 3.70e-15
```

### Optimization

```python
from hala.optimize import minimize

# Minimize (x-2)^2 + (y-3)^2
def objective(x):
    return (x[0] - 2)**2 + (x[1] - 3)**2

result = minimize(objective, x0=[0, 0])
print(f"Minimum at: {result.x}")
# Minimum at: [2. 3.]
```

### Root Finding

```python
from hala.optimize import fsolve

# Find root of x^2 - 4 = 0
def equation(x):
    return x**2 - 4

root = fsolve(equation, x0=1.0)
print(f"Root: {root}")
# Root: [2.]
```

### Differential Equations

```python
from hala.integrate import odeint

# Solve dy/dt = -k*y
def dydt(y, t, k):
    return -k * y

y0 = 1.0
k = 0.5
t = hl.linspace(0, 10, 100)

y = odeint(dydt, y0, t, args=(k,))
print(f"y(0) = {y[0]:.3f}, y(10) = {y[-1]:.3f}")
# y(0) = 1.000, y(10) = 0.007
```

## Signal Processing

### Fast Fourier Transform

```python
# Generate a signal
t = hl.linspace(0, 1, 1000)
signal = hl.sin(2 * hl.pi * 50 * t) + hl.sin(2 * hl.pi * 120 * t)

# Compute FFT
from hala.fft import fft, fftfreq
spectrum = fft(signal)
freqs = fftfreq(len(signal), t[1] - t[0])

# Find dominant frequencies
dominant_freqs = freqs[hl.argsort(hl.abs(spectrum))[-2:]]
print(f"Dominant frequencies: {hl.abs(dominant_freqs)}")
# Dominant frequencies: [50. 120.]
```

## Visualization

```python
import hala as hl
from hala.visualization import plot, show

# Create data
x = hl.linspace(0, 2*hl.pi, 100)
y1 = hl.sin(x)
y2 = hl.cos(x)

# Plot
plot(x, y1, label='sin(x)')
plot(x, y2, label='cos(x)')
show()
```

## Working with Real Data

### Loading Data

```python
import hala as hl

# From CSV
data = hl.loadtxt('data.csv', delimiter=',')

# From NumPy
import numpy as np
np_array = np.array([1, 2, 3])
hl_array = hl.array(np_array)

# From file
data = hl.load('data.npy')
```

### Saving Data

```python
# Save array
x = hl.array([1, 2, 3, 4, 5])
hl.save('output.npy', x)

# Save to CSV
hl.savetxt('output.csv', x, delimiter=',')
```

## Performance Tips

### Use Vectorization

```python
# Slow: Python loop
result = []
for i in range(len(x)):
    result.append(x[i] ** 2)

# Fast: Vectorized operation
result = x ** 2
```

### Preallocate Arrays

```python
# Slow: Growing array
result = hl.array([])
for i in range(1000):
    result = hl.append(result, i**2)

# Fast: Preallocate
result = hl.zeros(1000)
for i in range(1000):
    result[i] = i**2

# Even faster: Vectorize
result = hl.arange(1000) ** 2
```

### Choose Appropriate Data Types

```python
# Use float32 for less precision but better performance
x = hl.array([1, 2, 3], dtype=hl.float32)

# Use int32 for integer operations
indices = hl.array([0, 1, 2], dtype=hl.int32)
```

## Common Patterns

### Broadcasting

```python
# Add a vector to each row of a matrix
A = hl.array([[1, 2, 3], [4, 5, 6]])
v = hl.array([10, 20, 30])
result = A + v
print(result)
# [[11 22 33]
#  [14 25 36]]
```

### Conditional Operations

```python
x = hl.array([1, 2, 3, 4, 5])

# Boolean indexing
print(x[x > 3])  # [4, 5]

# Where function
y = hl.where(x > 3, x, 0)
print(y)  # [0, 0, 0, 4, 5]
```

### Reshaping

```python
x = hl.arange(12)
print(x.reshape(3, 4))
# [[ 0  1  2  3]
#  [ 4  5  6  7]
#  [ 8  9 10 11]]

print(x.reshape(2, -1))  # Auto-calculate dimension
# [[ 0  1  2  3  4  5]
#  [ 6  7  8  9 10 11]]
```

## Next Steps

Now that you've learned the basics, explore these topics:

1. **[Core Concepts](core_concepts.md)** - Deep dive into HaLa's architecture
2. **[Complete Feature Guide](features.md)** - Explore all available features
3. **[API Reference](../api/)** - Detailed API documentation
4. **[Tutorials](../tutorials/)** - Step-by-step tutorials for specific tasks
5. **[Examples](../../examples/)** - Real-world code examples

## Getting Help

- **Documentation**: Full documentation at https://hala.readthedocs.io
- **Examples**: Check the `examples/` directory
- **Community**: Join our forum at https://discuss.hala.dev
- **Issues**: Report bugs at https://github.com/yourusername/hala/issues

## Quick Reference Card

```python
# Array creation
hl.array([1,2,3])      # From list
hl.zeros(5)            # Zeros
hl.ones((3,3))         # Ones
hl.eye(4)              # Identity
hl.arange(0,10,2)      # Range
hl.linspace(0,1,5)     # Linear space
hl.random.rand(3,3)    # Random uniform
hl.random.randn(3,3)   # Random normal

# Operations
x + y, x - y, x * y, x / y  # Element-wise
x @ y                        # Matrix multiply
x.T                          # Transpose
hl.sum(x), hl.mean(x)       # Aggregation
hl.sqrt(x), hl.exp(x)       # Math functions

# Linear algebra
hl.linalg.solve(A, b)   # Solve Ax=b
hl.linalg.inv(A)        # Inverse
hl.linalg.det(A)        # Determinant
hl.linalg.eig(A)        # Eigenvalues

# Indexing
x[0]        # Single element
x[0:5]      # Slice
x[x > 0]    # Boolean indexing
```

Happy computing with HaLa!
