# Tutorial 1: Array Operations and Broadcasting

## Learning Objectives

By the end of this tutorial, you will be able to:
- Create and manipulate multi-dimensional arrays
- Understand array indexing and slicing
- Apply broadcasting rules for efficient computations
- Use vectorization to optimize performance

## Prerequisites

- Basic Python knowledge
- HaLa installed (`pip install hala`)
- Familiarity with basic mathematics

## Introduction

Arrays are the fundamental data structure in HaLa. Understanding how to create, manipulate, and operate on arrays efficiently is crucial for scientific computing. This tutorial covers array basics and the powerful concept of broadcasting.

## Array Creation

### From Python Lists

```python
import hala as hl

# 1D array
a = hl.array([1, 2, 3, 4, 5])
print(f"1D array: {a}")
print(f"Shape: {a.shape}, Dtype: {a.dtype}")

# 2D array
b = hl.array([[1, 2, 3], [4, 5, 6]])
print(f"2D array:\n{b}")
print(f"Shape: {b.shape}")

# 3D array
c = hl.array([[[1, 2], [3, 4]], [[5, 6], [7, 8]]])
print(f"3D array shape: {c.shape}")
```

### Special Arrays

```python
# Zeros
zeros = hl.zeros((3, 4))
print(f"Zeros:\n{zeros}")

# Ones
ones = hl.ones((2, 3))
print(f"Ones:\n{ones}")

# Identity matrix
identity = hl.eye(4)
print(f"Identity:\n{identity}")

# Range
range_arr = hl.arange(0, 10, 2)
print(f"Range: {range_arr}")

# Linear space
linspace = hl.linspace(0, 1, 5)
print(f"Linspace: {linspace}")

# Random arrays
random_uniform = hl.random.rand(3, 3)
random_normal = hl.random.randn(3, 3)
print(f"Random uniform:\n{random_uniform}")
print(f"Random normal:\n{random_normal}")
```

### Specifying Data Types

```python
# Integer array
int_arr = hl.array([1, 2, 3], dtype=hl.int32)
print(f"Int32 array: {int_arr}, dtype: {int_arr.dtype}")

# Float array
float_arr = hl.array([1, 2, 3], dtype=hl.float32)
print(f"Float32 array: {float_arr}, dtype: {float_arr.dtype}")

# Type conversion
converted = int_arr.astype(hl.float64)
print(f"Converted to float64: {converted}, dtype: {converted.dtype}")
```

## Array Properties

```python
x = hl.array([[1, 2, 3], [4, 5, 6]])

print(f"Shape: {x.shape}")        # (2, 3)
print(f"Dimensions: {x.ndim}")    # 2
print(f"Size: {x.size}")          # 6
print(f"Dtype: {x.dtype}")        # float64
print(f"Item size: {x.itemsize}") # 8 bytes
print(f"Total bytes: {x.nbytes}") # 48 bytes
```

## Indexing and Slicing

### Basic Indexing

```python
x = hl.array([10, 20, 30, 40, 50])

# Single element
print(x[0])    # 10
print(x[-1])   # 50

# Slicing
print(x[1:4])  # [20, 30, 40]
print(x[:3])   # [10, 20, 30]
print(x[2:])   # [30, 40, 50]
print(x[::2])  # [10, 30, 50] - every other element
```

### Multi-dimensional Indexing

```python
x = hl.array([[1, 2, 3],
              [4, 5, 6],
              [7, 8, 9]])

# Single element
print(x[0, 0])  # 1
print(x[1, 2])  # 6

# Rows and columns
print(x[0, :])  # [1, 2, 3] - first row
print(x[:, 1])  # [2, 5, 8] - second column

# Subarray
print(x[0:2, 1:3])
# [[2, 3],
#  [5, 6]]

# Advanced slicing
print(x[::2, ::2])
# [[1, 3],
#  [7, 9]]
```

### Boolean Indexing

```python
x = hl.array([1, 2, 3, 4, 5, 6])

# Boolean mask
mask = x > 3
print(f"Mask: {mask}")
print(f"Elements > 3: {x[mask]}")  # [4, 5, 6]

# Direct boolean indexing
print(x[x % 2 == 0])  # [2, 4, 6] - even numbers

# Conditional assignment
x[x > 3] = 0
print(x)  # [1, 2, 3, 0, 0, 0]
```

### Fancy Indexing

```python
x = hl.array([10, 20, 30, 40, 50])

# Index array
indices = hl.array([0, 2, 4])
print(x[indices])  # [10, 30, 50]

# Multiple index arrays
x = hl.array([[1, 2], [3, 4], [5, 6]])
rows = hl.array([0, 1, 2])
cols = hl.array([1, 0, 1])
print(x[rows, cols])  # [2, 3, 6]
```

## Array Manipulation

### Reshaping

```python
x = hl.arange(12)
print(f"Original: {x}")

# Reshape to 2D
y = x.reshape(3, 4)
print(f"Reshaped (3, 4):\n{y}")

# Reshape to 3D
z = x.reshape(2, 2, 3)
print(f"Reshaped (2, 2, 3):\n{z}")

# Auto-calculate dimension
w = x.reshape(3, -1)  # -1 means "figure it out"
print(f"Reshaped (3, -1):\n{w}")

# Flatten
flat = y.flatten()
print(f"Flattened: {flat}")

# Ravel (returns view if possible)
raveled = y.ravel()
print(f"Raveled: {raveled}")
```

### Transposing

```python
x = hl.array([[1, 2, 3], [4, 5, 6]])
print(f"Original:\n{x}")

# Transpose
y = x.T
print(f"Transposed:\n{y}")

# Explicit transpose
z = hl.transpose(x)
print(f"Explicit transpose:\n{z}")

# Multi-dimensional transpose
x = hl.arange(24).reshape(2, 3, 4)
y = hl.transpose(x, axes=(2, 0, 1))
print(f"Original shape: {x.shape}")
print(f"Transposed shape: {y.shape}")
```

### Concatenation and Stacking

```python
a = hl.array([[1, 2], [3, 4]])
b = hl.array([[5, 6], [7, 8]])

# Concatenate along axis 0 (rows)
c = hl.concatenate([a, b], axis=0)
print(f"Concatenate axis 0:\n{c}")

# Concatenate along axis 1 (columns)
d = hl.concatenate([a, b], axis=1)
print(f"Concatenate axis 1:\n{d}")

# Vertical stack
e = hl.vstack([a, b])
print(f"Vstack:\n{e}")

# Horizontal stack
f = hl.hstack([a, b])
print(f"Hstack:\n{f}")

# Stack along new axis
g = hl.stack([a, b], axis=0)
print(f"Stack shape: {g.shape}")
```

## Broadcasting

Broadcasting allows operations on arrays of different shapes.

### Broadcasting Rules

1. If arrays have different number of dimensions, prepend 1s to smaller shape
2. Arrays are compatible if dimensions are equal or one is 1
3. Result shape is maximum along each dimension

### Examples

```python
# Example 1: Scalar and array
a = hl.array([1, 2, 3])
b = 10
c = a + b
print(f"Array + Scalar: {c}")  # [11, 12, 13]

# Example 2: 1D and 2D
a = hl.array([[1, 2, 3],
              [4, 5, 6]])  # shape (2, 3)
b = hl.array([10, 20, 30])  # shape (3,)
c = a + b
print(f"2D + 1D:\n{c}")
# [[11, 22, 33],
#  [14, 25, 36]]

# Example 3: Column and row vectors
a = hl.array([[1], [2], [3]])  # shape (3, 1)
b = hl.array([[10, 20, 30]])   # shape (1, 3)
c = a + b
print(f"Column + Row:\n{c}")
# [[11, 21, 31],
#  [12, 22, 32],
#  [13, 23, 33]]

# Example 4: Explicit broadcasting
a = hl.array([1, 2, 3])
b = a[:, hl.newaxis]  # Convert to column vector
print(f"Column vector shape: {b.shape}")
c = a + b
print(f"Broadcasted addition:\n{c}")
```

### Practical Broadcasting Examples

```python
# Normalize each row
data = hl.array([[1, 2, 3],
                 [4, 5, 6],
                 [7, 8, 9]])
row_means = hl.mean(data, axis=1, keepdims=True)
normalized = data - row_means
print(f"Row-normalized:\n{normalized}")

# Standardize each column
col_means = hl.mean(data, axis=0)
col_stds = hl.std(data, axis=0)
standardized = (data - col_means) / col_stds
print(f"Column-standardized:\n{standardized}")

# Distance matrix
points = hl.array([[1, 2], [3, 4], [5, 6]])
# Compute pairwise distances
diff = points[:, hl.newaxis, :] - points[hl.newaxis, :, :]
distances = hl.sqrt(hl.sum(diff**2, axis=2))
print(f"Distance matrix:\n{distances}")
```

## Vectorization

Vectorization replaces explicit loops with array operations.

### Performance Comparison

```python
import time

# Create large arrays
n = 1000000
a = hl.random.rand(n)
b = hl.random.rand(n)

# Method 1: Python loop (slow)
start = time.time()
result = []
for i in range(n):
    result.append(a[i] + b[i])
result = hl.array(result)
loop_time = time.time() - start

# Method 2: Vectorized (fast)
start = time.time()
result = a + b
vectorized_time = time.time() - start

print(f"Loop time: {loop_time:.4f}s")
print(f"Vectorized time: {vectorized_time:.4f}s")
print(f"Speedup: {loop_time / vectorized_time:.1f}x")
```

### Vectorization Examples

```python
# Example 1: Element-wise operations
x = hl.linspace(0, 2*hl.pi, 100)
y = hl.sin(x) * hl.exp(-x/10)

# Example 2: Conditional operations
data = hl.random.randn(1000)
# Replace negative values with 0
data_positive = hl.where(data > 0, data, 0)
# Or using maximum
data_positive = hl.maximum(data, 0)

# Example 3: Complex calculations
x = hl.arange(1000)
result = hl.sqrt(x**2 + 1) / (x + 1)
```

## Exercises

### Exercise 1: Array Creation
Create a 5x5 array with values ranging from 0 to 24.

### Exercise 2: Indexing
Extract the diagonal elements from a 4x4 matrix.

### Exercise 3: Broadcasting
Create a multiplication table (10x10) using broadcasting.

### Exercise 4: Vectorization
Compute the Euclidean distance between all pairs of points in a set of 100 random 2D points.

## Solutions

### Solution 1
```python
arr = hl.arange(25).reshape(5, 5)
print(arr)
```

### Solution 2
```python
matrix = hl.arange(16).reshape(4, 4)
diagonal = hl.diag(matrix)
# Or: diagonal = matrix[hl.arange(4), hl.arange(4)]
print(diagonal)
```

### Solution 3
```python
x = hl.arange(1, 11)
y = hl.arange(1, 11)
table = x[:, hl.newaxis] * y[hl.newaxis, :]
print(table)
```

### Solution 4
```python
points = hl.random.rand(100, 2)
diff = points[:, hl.newaxis, :] - points[hl.newaxis, :, :]
distances = hl.sqrt(hl.sum(diff**2, axis=2))
print(f"Distance matrix shape: {distances.shape}")
```

## Summary

In this tutorial, you learned:
- How to create arrays using various methods
- Array indexing and slicing techniques
- Array manipulation operations
- Broadcasting rules and applications
- The importance of vectorization for performance

## Further Reading

- [NumPy Broadcasting](https://numpy.org/doc/stable/user/basics.broadcasting.html)
- [Array Programming](https://en.wikipedia.org/wiki/Array_programming)
- [Next Tutorial: Linear Algebra Fundamentals](02_linear_algebra.md)

## Practice Projects

1. Implement image filtering using array operations
2. Create a Conway's Game of Life simulator using vectorized operations
3. Build a simple neural network layer using only array operations
