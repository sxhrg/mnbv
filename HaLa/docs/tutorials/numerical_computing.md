# Numerical Computing Tutorial

## Introduction

This tutorial covers numerical computing with HaLa, including linear algebra, numerical integration, optimization, and more.

## Table of Contents

1. [Array Operations](#array-operations)
2. [Linear Algebra](#linear-algebra)
3. [Numerical Integration](#numerical-integration)
4. [Root Finding](#root-finding)
5. [Interpolation](#interpolation)
6. [Optimization](#optimization)

## Array Operations

### Creating Arrays

```python
import hala as hl
import numpy as np

# Basic arrays
a = hl.array([1, 2, 3, 4, 5])
b = hl.zeros(10)
c = hl.ones((3, 3))
d = hl.eye(4)  # Identity matrix

# Ranges
e = hl.arange(0, 10, 0.5)
f = hl.linspace(0, 1, 100)

# Random arrays
g = hl.random.rand(5, 5)  # Uniform [0, 1)
h = hl.random.randn(5, 5)  # Standard normal
```

### Array Manipulation

```python
# Reshaping
a = hl.arange(12)
b = a.reshape(3, 4)
c = a.reshape(-1, 2)  # Auto-calculate dimension

# Transposing
d = b.T
e = hl.transpose(b, axes=(1, 0))

# Concatenation
f = hl.concatenate([a, a])
g = hl.vstack([b, b])
h = hl.hstack([b, b])

# Slicing
i = b[0, :]  # First row
j = b[:, 1]  # Second column
k = b[1:3, 1:3]  # Submatrix
```

### Element-wise Operations

```python
a = hl.array([1, 2, 3, 4])
b = hl.array([5, 6, 7, 8])

# Arithmetic
c = a + b
d = a - b
e = a * b
f = a / b
g = a ** 2

# Mathematical functions
h = hl.sqrt(a)
i = hl.exp(a)
j = hl.log(a)
k = hl.sin(a)
l = hl.cos(a)

# Comparison
m = a > 2
n = hl.where(a > 2, a, 0)  # Conditional selection
```

## Linear Algebra

### Matrix Operations

```python
# Matrix multiplication
A = hl.random.randn(100, 50)
B = hl.random.randn(50, 30)
C = hl.matmul(A, B)  # or A @ B

# Matrix-vector multiplication
x = hl.random.randn(50)
y = hl.matmul(A, x)  # or A @ x

# Dot product
a = hl.array([1, 2, 3])
b = hl.array([4, 5, 6])
c = hl.dot(a, b)

# Outer product
d = hl.outer(a, b)
```

### Matrix Decompositions

```python
# LU decomposition
A = hl.random.randn(100, 100)
P, L, U = hl.linalg.lu(A)

# QR decomposition
Q, R = hl.linalg.qr(A)

# Cholesky decomposition (for positive definite matrices)
A_pd = A @ A.T + hl.eye(100)
L = hl.linalg.cholesky(A_pd)

# Singular Value Decomposition (SVD)
U, s, Vt = hl.linalg.svd(A)

# Eigenvalue decomposition
eigenvals, eigenvecs = hl.linalg.eig(A)
```

### Solving Linear Systems

```python
# Solve Ax = b
A = hl.array([[3, 1], [1, 2]])
b = hl.array([9, 8])
x = hl.linalg.solve(A, b)

# Solve multiple right-hand sides
B = hl.random.randn(100, 10)
X = hl.linalg.solve(A, B)

# Least squares solution
A = hl.random.randn(100, 50)
b = hl.random.randn(100)
x, residuals, rank, s = hl.linalg.lstsq(A, b)

# Matrix inversion (use solve when possible)
A_inv = hl.linalg.inv(A)
```

### Sparse Matrices

```python
from hala.sparse import csr_matrix, csc_matrix

# Create sparse matrix
data = [1, 2, 3, 4]
row = [0, 1, 2, 3]
col = [0, 1, 2, 3]
A_sparse = csr_matrix((data, (row, col)), shape=(4, 4))

# Sparse matrix operations
b = hl.array([1, 2, 3, 4])
x = A_sparse @ b

# Solve sparse linear system
from hala.sparse.linalg import spsolve
x = spsolve(A_sparse, b)
```

## Numerical Integration

### Definite Integrals

```python
from hala.integrate import quad, dblquad, tplquad

# Single integral
def f(x):
    return x**2

result, error = quad(f, 0, 1)
print(f"Integral: {result} ± {error}")

# Double integral
def f(x, y):
    return x * y

result, error = dblquad(f, 0, 1, 0, 1)

# Triple integral
def f(x, y, z):
    return x * y * z

result, error = tplquad(f, 0, 1, 0, 1, 0, 1)
```

### Ordinary Differential Equations (ODEs)

```python
from hala.integrate import odeint, solve_ivp

# Example: Exponential decay dy/dt = -k*y
def dydt(y, t, k):
    return -k * y

y0 = 1.0
k = 0.5
t = hl.linspace(0, 10, 100)

# Solve using odeint
y = odeint(dydt, y0, t, args=(k,))

# Solve using solve_ivp (more options)
def dydt_ivp(t, y, k):
    return -k * y

sol = solve_ivp(dydt_ivp, [0, 10], [y0], args=(k,), 
                dense_output=True, method='RK45')
y_ivp = sol.sol(t)
```

### System of ODEs

```python
# Lotka-Volterra equations (predator-prey model)
def lotka_volterra(t, z, alpha, beta, gamma, delta):
    x, y = z
    dxdt = alpha * x - beta * x * y
    dydt = -gamma * y + delta * x * y
    return [dxdt, dydt]

# Parameters
alpha, beta, gamma, delta = 1.5, 1.0, 3.0, 1.0
z0 = [10, 5]  # Initial populations

# Solve
t = hl.linspace(0, 15, 1000)
sol = solve_ivp(lotka_volterra, [0, 15], z0, 
                args=(alpha, beta, gamma, delta),
                t_eval=t, method='RK45')
```

## Root Finding

### Scalar Root Finding

```python
from hala.optimize import root_scalar, brentq, newton

# Find root of f(x) = x^2 - 2
def f(x):
    return x**2 - 2

# Brent's method
root = brentq(f, 0, 3)
print(f"sqrt(2) ≈ {root}")

# Newton's method (requires derivative)
def df(x):
    return 2 * x

root = newton(f, x0=1.0, fprime=df)

# Generic root_scalar
result = root_scalar(f, bracket=[0, 3], method='brentq')
print(f"Root: {result.root}")
```

### Multidimensional Root Finding

```python
from hala.optimize import fsolve, root

# System of equations
def equations(x):
    return [x[0]**2 + x[1]**2 - 1,
            x[0] - x[1]]

# Solve
x0 = [1, 1]
solution = fsolve(equations, x0)
print(f"Solution: {solution}")

# Using root (more options)
result = root(equations, x0, method='hybr')
print(f"Solution: {result.x}")
print(f"Success: {result.success}")
```

## Interpolation

### 1D Interpolation

```python
from hala.interpolate import interp1d, CubicSpline

# Data points
x = hl.array([0, 1, 2, 3, 4, 5])
y = hl.array([0, 1, 4, 9, 16, 25])

# Linear interpolation
f_linear = interp1d(x, y, kind='linear')
x_new = hl.linspace(0, 5, 50)
y_new = f_linear(x_new)

# Cubic spline interpolation
f_cubic = CubicSpline(x, y)
y_cubic = f_cubic(x_new)

# Polynomial interpolation
from hala.interpolate import lagrange
poly = lagrange(x, y)
y_poly = poly(x_new)
```

### 2D Interpolation

```python
from hala.interpolate import interp2d, RectBivariateSpline

# Grid data
x = hl.linspace(0, 4, 5)
y = hl.linspace(0, 4, 5)
X, Y = hl.meshgrid(x, y)
Z = hl.sin(X) * hl.cos(Y)

# 2D interpolation
f = interp2d(x, y, Z, kind='cubic')

# Evaluate at new points
x_new = hl.linspace(0, 4, 20)
y_new = hl.linspace(0, 4, 20)
Z_new = f(x_new, y_new)
```

## Optimization

### Unconstrained Optimization

```python
from hala.optimize import minimize

# Rosenbrock function
def rosenbrock(x):
    return (1 - x[0])**2 + 100 * (x[1] - x[0]**2)**2

# Gradient
def rosenbrock_grad(x):
    return hl.array([
        -2 * (1 - x[0]) - 400 * x[0] * (x[1] - x[0]**2),
        200 * (x[1] - x[0]**2)
    ])

# Minimize using BFGS
x0 = hl.array([0, 0])
result = minimize(rosenbrock, x0, method='BFGS', jac=rosenbrock_grad)
print(f"Minimum at: {result.x}")
print(f"Function value: {result.fun}")

# Other methods
result_nm = minimize(rosenbrock, x0, method='Nelder-Mead')
result_cg = minimize(rosenbrock, x0, method='CG', jac=rosenbrock_grad)
```

### Constrained Optimization

```python
from hala.optimize import minimize

# Objective function
def objective(x):
    return x[0]**2 + x[1]**2

# Constraints
constraints = [
    {'type': 'ineq', 'fun': lambda x: x[0] + x[1] - 1},  # x0 + x1 >= 1
    {'type': 'eq', 'fun': lambda x: x[0] - 2*x[1]}       # x0 = 2*x1
]

# Bounds
bounds = [(0, None), (0, None)]

# Minimize
x0 = [1, 1]
result = minimize(objective, x0, method='SLSQP', 
                 constraints=constraints, bounds=bounds)
```

### Least Squares Optimization

```python
from hala.optimize import least_squares, curve_fit

# Fit exponential decay
def model(t, A, k):
    return A * hl.exp(-k * t)

# Generate noisy data
t_data = hl.linspace(0, 10, 50)
y_true = model(t_data, 2.5, 0.5)
y_data = y_true + 0.1 * hl.random.randn(len(t_data))

# Fit using curve_fit
params, covariance = curve_fit(model, t_data, y_data, p0=[1, 1])
print(f"Fitted parameters: A={params[0]:.3f}, k={params[1]:.3f}")

# Fit using least_squares (more control)
def residuals(params):
    return y_data - model(t_data, *params)

result = least_squares(residuals, [1, 1])
```

## Performance Tips

1. **Vectorize operations**: Use array operations instead of loops
2. **Preallocate arrays**: Avoid growing arrays dynamically
3. **Use appropriate data types**: Float32 vs Float64
4. **Leverage BLAS**: Use built-in linear algebra functions
5. **Profile your code**: Identify bottlenecks

## Next Steps

- [Machine Learning Tutorial](machine_learning.md)
- [Scientific Computing Tutorial](scientific_computing.md)
- [Performance Optimization Guide](../performance/optimization_guide.md)
