# API Reference

Complete API documentation for HaLa.

## Table of Contents

### Core Modules
- [hala.core](#halacore) - Core array operations
- [hala.linalg](#halalinalg) - Linear algebra
- [hala.sparse](#halasparse) - Sparse matrices
- [hala.fft](#halafft) - Fast Fourier Transform

### Numerical Computing
- [hala.numeric](#halanumeric) - Numerical methods
- [hala.integrate](#halaintegrate) - Integration and ODEs
- [hala.optimize](#halaoptimize) - Optimization
- [hala.interpolate](#halainterpolate) - Interpolation

### Engineering & Simulation
- [hala.fem](#halafem) - Finite Element Method
- [hala.physics](#halaphysics) - Physics simulation
- [hala.circuit](#halacircuit) - Circuit simulation
- [hala.robotics](#halarobotics) - Robotics algorithms

### Signal & Image Processing
- [hala.signal](#halasignal) - Signal processing
- [hala.fft](#halafft) - Fourier transforms
- [hala.image](#halaimage) - Image processing
- [hala.cv](#halacv) - Computer vision

### Machine Learning
- [hala.ml](#halaml) - Machine learning algorithms
- [hala.dl](#haladl) - Deep learning
- [hala.stats](#halastats) - Statistics

### Advanced Topics
- [hala.graph](#halagraph) - Graph algorithms
- [hala.symbolic](#halasymbolic) - Symbolic computing
- [hala.quantum](#halaquantum) - Quantum computing
- [hala.parallel](#halaparallel) - Parallel computing

### Domain Applications
- [hala.finance](#halafinance) - Financial computing
- [hala.geo](#halageo) - Geospatial analysis
- [hala.bioinformatics](#halabioinformatics) - Bioinformatics

## hala.core

Core array operations and data structures.

### Array Creation

#### `hala.array(object, dtype=None, copy=True, order='K')`

Create an array.

**Parameters:**
- `object` : array_like - Input data
- `dtype` : data-type, optional - Desired data type
- `copy` : bool, optional - If True, copy the object
- `order` : {'K', 'A', 'C', 'F'}, optional - Memory layout

**Returns:**
- `ndarray` : Array interpretation of object

**Examples:**
```python
>>> import hala as hl
>>> hl.array([1, 2, 3])
array([1, 2, 3])
>>> hl.array([[1, 2], [3, 4]], dtype=hl.float32)
array([[1., 2.],
       [3., 4.]], dtype=float32)
```

#### `hala.zeros(shape, dtype=float64)`

Return array of zeros.

#### `hala.ones(shape, dtype=float64)`

Return array of ones.

#### `hala.eye(N, M=None, k=0, dtype=float64)`

Return 2-D array with ones on diagonal.

#### `hala.arange(start, stop=None, step=1, dtype=None)`

Return evenly spaced values within interval.

#### `hala.linspace(start, stop, num=50, endpoint=True, dtype=None)`

Return evenly spaced numbers over interval.

### Array Manipulation

#### `hala.reshape(a, newshape, order='C')`

Give new shape to array without changing data.

#### `hala.transpose(a, axes=None)`

Permute dimensions of array.

#### `hala.concatenate(arrays, axis=0)`

Join sequence of arrays along existing axis.

#### `hala.stack(arrays, axis=0)`

Join sequence of arrays along new axis.

### Mathematical Functions

#### `hala.add(x1, x2, out=None)`

Add arguments element-wise.

#### `hala.multiply(x1, x2, out=None)`

Multiply arguments element-wise.

#### `hala.power(x1, x2, out=None)`

First array elements raised to powers from second array.

#### `hala.sqrt(x, out=None)`

Return non-negative square-root element-wise.

#### `hala.exp(x, out=None)`

Calculate exponential of all elements.

#### `hala.log(x, out=None)`

Natural logarithm, element-wise.

#### `hala.sin(x, out=None)`

Trigonometric sine, element-wise.

#### `hala.cos(x, out=None)`

Cosine element-wise.

### Aggregation Functions

#### `hala.sum(a, axis=None, keepdims=False)`

Sum of array elements over given axis.

#### `hala.mean(a, axis=None, keepdims=False)`

Compute arithmetic mean along specified axis.

#### `hala.std(a, axis=None, ddof=0, keepdims=False)`

Compute standard deviation along specified axis.

#### `hala.var(a, axis=None, ddof=0, keepdims=False)`

Compute variance along specified axis.

#### `hala.min(a, axis=None, keepdims=False)`

Return minimum along axis.

#### `hala.max(a, axis=None, keepdims=False)`

Return maximum along axis.

## hala.linalg

Linear algebra operations.

### Matrix Operations

#### `hala.linalg.matmul(a, b, out=None)`

Matrix product of two arrays.

**Parameters:**
- `a` : array_like - First argument
- `b` : array_like - Second argument
- `out` : ndarray, optional - Output array

**Returns:**
- `ndarray` : Matrix product

**Examples:**
```python
>>> A = hl.array([[1, 2], [3, 4]])
>>> B = hl.array([[5, 6], [7, 8]])
>>> hl.linalg.matmul(A, B)
array([[19, 22],
       [43, 50]])
```

#### `hala.linalg.dot(a, b, out=None)`

Dot product of two arrays.

#### `hala.linalg.outer(a, b, out=None)`

Compute outer product of two vectors.

#### `hala.linalg.trace(a, offset=0)`

Return sum along diagonals of array.

### Matrix Decompositions

#### `hala.linalg.lu(a)`

Compute LU decomposition.

**Parameters:**
- `a` : array_like, shape (M, N) - Matrix to decompose

**Returns:**
- `P` : ndarray, shape (M, M) - Permutation matrix
- `L` : ndarray, shape (M, K) - Lower triangular
- `U` : ndarray, shape (K, N) - Upper triangular

#### `hala.linalg.qr(a, mode='reduced')`

Compute QR decomposition.

#### `hala.linalg.cholesky(a)`

Compute Cholesky decomposition.

#### `hala.linalg.svd(a, full_matrices=True, compute_uv=True)`

Singular Value Decomposition.

#### `hala.linalg.eig(a)`

Compute eigenvalues and eigenvectors.

### Solving Linear Systems

#### `hala.linalg.solve(a, b)`

Solve linear equation ax = b.

**Parameters:**
- `a` : array_like, shape (M, M) - Coefficient matrix
- `b` : array_like, shape (M,) or (M, K) - Ordinate values

**Returns:**
- `x` : ndarray, shape (M,) or (M, K) - Solution

**Raises:**
- `LinAlgError` : If a is singular

**Examples:**
```python
>>> A = hl.array([[3, 1], [1, 2]])
>>> b = hl.array([9, 8])
>>> x = hl.linalg.solve(A, b)
>>> print(x)
[2. 3.]
```

#### `hala.linalg.lstsq(a, b, rcond=None)`

Return least-squares solution to linear equation.

#### `hala.linalg.inv(a)`

Compute multiplicative inverse of matrix.

#### `hala.linalg.pinv(a, rcond=1e-15)`

Compute Moore-Penrose pseudo-inverse.

### Matrix Properties

#### `hala.linalg.det(a)`

Compute determinant of array.

#### `hala.linalg.matrix_rank(a, tol=None)`

Return matrix rank using SVD.

#### `hala.linalg.norm(x, ord=None, axis=None, keepdims=False)`

Matrix or vector norm.

## hala.sparse

Sparse matrix operations.

### Sparse Matrix Classes

#### `class hala.sparse.csr_matrix(arg1, shape=None, dtype=None, copy=False)`

Compressed Sparse Row matrix.

**Attributes:**
- `shape` : tuple - Shape of matrix
- `dtype` : dtype - Data type
- `nnz` : int - Number of non-zero elements

**Methods:**
- `toarray()` : Convert to dense array
- `tocsc()` : Convert to CSC format
- `tocoo()` : Convert to COO format
- `transpose()` : Transpose matrix

**Examples:**
```python
>>> from hala.sparse import csr_matrix
>>> data = [1, 2, 3, 4]
>>> row = [0, 1, 2, 3]
>>> col = [0, 1, 2, 3]
>>> A = csr_matrix((data, (row, col)), shape=(4, 4))
```

#### `class hala.sparse.csc_matrix`

Compressed Sparse Column matrix.

#### `class hala.sparse.coo_matrix`

COOrdinate format sparse matrix.

### Sparse Linear Algebra

#### `hala.sparse.linalg.spsolve(A, b)`

Solve sparse linear system Ax = b.

#### `hala.sparse.linalg.splu(A)`

Compute LU decomposition of sparse matrix.

#### `hala.sparse.linalg.cg(A, b, x0=None, tol=1e-5, maxiter=None)`

Conjugate Gradient iteration.

#### `hala.sparse.linalg.gmres(A, b, x0=None, tol=1e-5, maxiter=None)`

GMRES iteration.

#### `hala.sparse.linalg.eigs(A, k=6, which='LM')`

Find k eigenvalues and eigenvectors of sparse matrix.

## hala.integrate

Integration and differential equations.

### Numerical Integration

#### `hala.integrate.quad(func, a, b, args=(), epsabs=1.49e-8, epsrel=1.49e-8)`

Compute definite integral.

**Parameters:**
- `func` : callable - Function to integrate
- `a` : float - Lower limit
- `b` : float - Upper limit
- `args` : tuple, optional - Extra arguments to func

**Returns:**
- `y` : float - Integral value
- `abserr` : float - Estimate of absolute error

**Examples:**
```python
>>> from hala.integrate import quad
>>> quad(lambda x: x**2, 0, 1)
(0.33333333333333337, 3.700743415417189e-15)
```

#### `hala.integrate.dblquad(func, a, b, gfun, hfun, args=())`

Compute double integral.

#### `hala.integrate.tplquad(func, a, b, gfun, hfun, qfun, rfun, args=())`

Compute triple integral.

### Ordinary Differential Equations

#### `hala.integrate.odeint(func, y0, t, args=(), tfirst=False)`

Integrate ODE using LSODA.

**Parameters:**
- `func` : callable - Right-hand side of ODE
- `y0` : array_like - Initial condition
- `t` : array_like - Time points
- `args` : tuple, optional - Extra arguments to func

**Returns:**
- `y` : ndarray, shape (len(t), len(y0)) - Solution

**Examples:**
```python
>>> def dydt(y, t, k):
...     return -k * y
>>> y = odeint(dydt, y0=1.0, t=hl.linspace(0, 10, 100), args=(0.5,))
```

#### `hala.integrate.solve_ivp(fun, t_span, y0, method='RK45', t_eval=None, args=())`

Solve initial value problem for ODE.

## hala.optimize

Optimization algorithms.

### Scalar Optimization

#### `hala.optimize.minimize_scalar(fun, bounds=None, method='brent')`

Minimization of scalar function.

### Multidimensional Optimization

#### `hala.optimize.minimize(fun, x0, args=(), method=None, jac=None, hess=None, bounds=None, constraints=())`

Minimization of scalar function of one or more variables.

**Parameters:**
- `fun` : callable - Objective function
- `x0` : ndarray - Initial guess
- `method` : str, optional - Optimization method
- `jac` : callable, optional - Gradient
- `bounds` : sequence, optional - Bounds on variables
- `constraints` : dict or sequence, optional - Constraints

**Returns:**
- `res` : OptimizeResult - Optimization result

**Examples:**
```python
>>> def rosen(x):
...     return (1 - x[0])**2 + 100*(x[1] - x[0]**2)**2
>>> result = hl.optimize.minimize(rosen, [0, 0], method='BFGS')
>>> print(result.x)
[1. 1.]
```

### Root Finding

#### `hala.optimize.root_scalar(f, args=(), method='brentq', bracket=None, x0=None)`

Find root of scalar function.

#### `hala.optimize.fsolve(func, x0, args=())`

Find roots of function.

### Least Squares

#### `hala.optimize.least_squares(fun, x0, jac='2-point', bounds=(-inf, inf), method='trf')`

Solve nonlinear least-squares problem.

#### `hala.optimize.curve_fit(f, xdata, ydata, p0=None, sigma=None, bounds=(-inf, inf))`

Use non-linear least squares to fit function to data.

## Complete API Documentation

For complete API documentation including all modules, classes, and functions, see:

- [Python API Reference](python_api.md) - Complete Python API
- [C/C++ API Reference](cpp_api.md) - Complete C/C++ API
- [Module-specific Documentation](modules/) - Detailed module docs

## See Also

- [User Manual](../user_manual/) - User guides and tutorials
- [Examples](../../examples/) - Code examples
- [Tutorials](../tutorials/) - Step-by-step tutorials
