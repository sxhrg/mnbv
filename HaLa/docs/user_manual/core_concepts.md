# Core Concepts

This guide explains the fundamental concepts behind HaLa's design and architecture.

## Table of Contents

1. [Arrays and Tensors](#arrays-and-tensors)
2. [Data Types](#data-types)
3. [Memory Layout](#memory-layout)
4. [Broadcasting](#broadcasting)
5. [Backend Architecture](#backend-architecture)
6. [Computational Graph](#computational-graph)
7. [Automatic Differentiation](#automatic-differentiation)

## Arrays and Tensors

### What is an Array?

An array is a multi-dimensional container of elements of the same type. In HaLa, arrays are the fundamental data structure for numerical computing.

```python
import hala as hl

# 1D array (vector)
v = hl.array([1, 2, 3, 4])

# 2D array (matrix)
M = hl.array([[1, 2], [3, 4]])

# 3D array (tensor)
T = hl.array([[[1, 2], [3, 4]], [[5, 6], [7, 8]]])
```

### Array Attributes

```python
x = hl.array([[1, 2, 3], [4, 5, 6]])

print(x.shape)   # (2, 3) - dimensions
print(x.ndim)    # 2 - number of dimensions
print(x.size)    # 6 - total number of elements
print(x.dtype)   # float64 - data type
print(x.itemsize) # 8 - bytes per element
print(x.nbytes)  # 48 - total bytes
```

### Array vs Tensor

- **Array**: General term for multi-dimensional data
- **Tensor**: Mathematical object with specific transformation properties
- In HaLa, we use "array" for the data structure and "tensor" when referring to mathematical operations

## Data Types

### Numeric Types

HaLa supports various numeric data types:

```python
# Integer types
hl.int8, hl.int16, hl.int32, hl.int64
hl.uint8, hl.uint16, hl.uint32, hl.uint64

# Floating-point types
hl.float16  # Half precision
hl.float32  # Single precision
hl.float64  # Double precision

# Complex types
hl.complex64   # Two float32
hl.complex128  # Two float64

# Boolean
hl.bool_
```

### Type Conversion

```python
x = hl.array([1, 2, 3], dtype=hl.int32)
y = x.astype(hl.float64)

# Automatic type promotion
a = hl.array([1, 2], dtype=hl.int32)
b = hl.array([1.5, 2.5], dtype=hl.float32)
c = a + b  # Result is float32
```

### Choosing the Right Type

- **float64**: Default, best precision, slower
- **float32**: Good balance, recommended for most applications
- **float16**: Low precision, fast, useful for deep learning
- **int32**: Standard integer operations
- **int64**: Large integer values

## Memory Layout

### Row-major vs Column-major

HaLa uses **row-major** (C-style) memory layout by default:

```python
# Row-major: elements in rows are contiguous
x = hl.array([[1, 2, 3], [4, 5, 6]])
# Memory: [1, 2, 3, 4, 5, 6]

# Column-major (Fortran-style)
y = hl.array([[1, 2, 3], [4, 5, 6]], order='F')
# Memory: [1, 4, 2, 5, 3, 6]
```

### Strides

Strides define how to traverse the array in memory:

```python
x = hl.array([[1, 2, 3], [4, 5, 6]])
print(x.strides)  # (24, 8) for float64
# Move 24 bytes to next row, 8 bytes to next column
```

### Contiguous Arrays

```python
x = hl.array([[1, 2, 3], [4, 5, 6]])
print(x.flags['C_CONTIGUOUS'])  # True (row-major)
print(x.flags['F_CONTIGUOUS'])  # False

# Transpose creates a view with different strides
y = x.T
print(y.flags['C_CONTIGUOUS'])  # False
print(y.flags['F_CONTIGUOUS'])  # True

# Make contiguous copy
z = hl.ascontiguousarray(y)
print(z.flags['C_CONTIGUOUS'])  # True
```

### Views vs Copies

```python
x = hl.array([1, 2, 3, 4, 5])

# View: shares memory with original
y = x[1:4]
y[0] = 999
print(x)  # [1, 999, 3, 4, 5] - original changed!

# Copy: independent memory
z = x[1:4].copy()
z[0] = 777
print(x)  # [1, 999, 3, 4, 5] - original unchanged
```

## Broadcasting

Broadcasting allows operations on arrays of different shapes:

### Broadcasting Rules

1. If arrays have different number of dimensions, prepend 1s to the smaller shape
2. Arrays are compatible if dimensions are equal or one of them is 1
3. The result shape is the maximum along each dimension

```python
# Example 1: Vector + Scalar
a = hl.array([1, 2, 3])  # shape (3,)
b = 10                    # shape ()
c = a + b                 # shape (3,)
# Result: [11, 12, 13]

# Example 2: Matrix + Vector
A = hl.array([[1, 2, 3],
              [4, 5, 6]])  # shape (2, 3)
v = hl.array([10, 20, 30]) # shape (3,)
C = A + v                  # shape (2, 3)
# Result: [[11, 22, 33],
#          [14, 25, 36]]

# Example 3: Matrix + Column Vector
A = hl.array([[1, 2, 3],
              [4, 5, 6]])     # shape (2, 3)
v = hl.array([[10], [20]])    # shape (2, 1)
C = A + v                     # shape (2, 3)
# Result: [[11, 12, 13],
#          [24, 25, 26]]
```

### Manual Broadcasting

```python
# Expand dimensions
v = hl.array([1, 2, 3])
v_col = v[:, hl.newaxis]  # shape (3, 1)
v_row = v[hl.newaxis, :]  # shape (1, 3)

# Broadcast to specific shape
x = hl.array([1, 2, 3])
y = hl.broadcast_to(x, (4, 3))
# [[1, 2, 3],
#  [1, 2, 3],
#  [1, 2, 3],
#  [1, 2, 3]]
```

## Backend Architecture

HaLa supports multiple computational backends:

### Available Backends

1. **Native C/C++**: Default, optimized CPU implementation
2. **Rust**: Alternative high-performance backend
3. **CUDA**: NVIDIA GPU acceleration
4. **ROCm**: AMD GPU acceleration
5. **Metal**: Apple GPU acceleration
6. **OpenCL**: Cross-platform GPU support

### Backend Selection

```python
import hala as hl

# List available backends
print(hl.backends.list_available())

# Get current backend
print(hl.backends.get_current())

# Set backend
hl.backends.set_backend('cuda')

# Context manager for temporary backend
with hl.backends.use('rust'):
    x = hl.array([1, 2, 3])
    y = x ** 2
```

### Device Management

```python
# Check CUDA availability
if hl.cuda.is_available():
    # Create array on GPU
    x = hl.array([1, 2, 3], device='cuda')
    
    # Move between devices
    y = x.to('cpu')
    z = y.to('cuda:0')  # Specific GPU
    
    # Get device info
    print(hl.cuda.device_count())
    print(hl.cuda.get_device_name(0))
```

## Computational Graph

HaLa can build computational graphs for optimization and automatic differentiation:

### Graph Construction

```python
import hala as hl

# Enable graph mode
with hl.graph_mode():
    x = hl.variable([1.0, 2.0, 3.0])
    y = hl.variable([4.0, 5.0, 6.0])
    
    # Operations are recorded in graph
    z = x * y + x ** 2
    
    # Compile and execute
    result = z.eval()
```

### Graph Optimization

```python
# HaLa automatically optimizes:
# - Common subexpression elimination
# - Constant folding
# - Operation fusion
# - Memory reuse

# Example: These operations are fused
x = hl.array([1, 2, 3, 4, 5])
y = ((x + 1) * 2 - 3) / 4  # Single fused kernel
```

## Automatic Differentiation

HaLa supports automatic differentiation for gradient computation:

### Forward Mode

```python
from hala.autograd import forward_diff

def f(x):
    return x ** 3 + 2 * x ** 2 + x

x = 2.0
df_dx = forward_diff(f, x)
print(df_dx)  # 21.0 (derivative at x=2)
```

### Reverse Mode (Backpropagation)

```python
from hala.autograd import grad

def f(x):
    return hl.sum(x ** 2)

x = hl.array([1.0, 2.0, 3.0])
gradient = grad(f)(x)
print(gradient)  # [2.0, 4.0, 6.0]
```

### Gradient Tape

```python
import hala as hl

# Record operations
with hl.GradientTape() as tape:
    x = hl.variable([1.0, 2.0, 3.0])
    y = x ** 2 + 2 * x + 1
    loss = hl.sum(y)

# Compute gradients
gradients = tape.gradient(loss, x)
print(gradients)  # [4.0, 6.0, 8.0]
```

### Higher-order Derivatives

```python
from hala.autograd import grad

def f(x):
    return x ** 4

# First derivative
df = grad(f)
print(df(2.0))  # 32.0

# Second derivative
d2f = grad(df)
print(d2f(2.0))  # 48.0
```

## Memory Management

### Memory Pools

```python
# HaLa uses memory pools to reduce allocation overhead
import hala as hl

# Get memory info
print(hl.memory.get_allocated())
print(hl.memory.get_reserved())

# Clear cache
hl.memory.empty_cache()

# Set memory limit
hl.memory.set_per_process_memory_fraction(0.8)
```

### Lazy Evaluation

```python
# Operations are lazily evaluated when possible
x = hl.array([1, 2, 3])
y = x + 1  # Not computed yet
z = y * 2  # Still not computed

result = z.eval()  # Now computed efficiently
```

## Performance Considerations

### Vectorization

Always prefer vectorized operations over loops:

```python
# Slow
result = []
for i in range(len(x)):
    result.append(x[i] ** 2)

# Fast
result = x ** 2
```

### In-place Operations

Use in-place operations to save memory:

```python
x = hl.array([1, 2, 3, 4, 5])

# Creates new array
y = x + 1

# In-place (modifies x)
x += 1
```

### Batch Operations

Process data in batches for better cache utilization:

```python
# Process in batches
batch_size = 1000
for i in range(0, len(data), batch_size):
    batch = data[i:i+batch_size]
    result = process(batch)
```

## Next Steps

- [Complete Feature Guide](features.md) - Explore all HaLa features
- [Best Practices](best_practices.md) - Learn optimization techniques
- [Performance Guide](performance.md) - Advanced performance tuning
- [API Reference](../api/) - Detailed API documentation
