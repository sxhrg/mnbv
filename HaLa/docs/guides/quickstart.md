# Quick Start Guide

## Installation

### From Source

```bash
git clone https://github.com/your-org/HaLa.git
cd HaLa
mkdir build && cd build
cmake ..
make -j$(nproc)
sudo make install
```

### Using pip (Python bindings)

```bash
pip install hala
```

## Your First HaLa Program

### C Example

```c
#include <hala/hala.h>
#include <stdio.h>

int main() {
    // Initialize HaLa
    hala_init();
    
    // Create a vector
    hala_array_t* vec = hala_array_create(10, HALA_FLOAT64);
    
    // Fill with values
    for (int i = 0; i < 10; i++) {
        hala_array_set(vec, i, (double)i);
    }
    
    // Compute sum
    double sum = hala_reduce_sum(vec);
    printf("Sum: %f\n", sum);
    
    // Cleanup
    hala_array_destroy(vec);
    hala_finalize();
    
    return 0;
}
```

Compile and run:
```bash
gcc -o example example.c -lhala
./example
```

### Python Example

```python
import hala
import numpy as np

# Create array
arr = hala.array([1, 2, 3, 4, 5])

# Compute statistics
print(f"Sum: {arr.sum()}")
print(f"Mean: {arr.mean()}")
print(f"Std: {arr.std()}")

# Matrix operations
A = hala.array([[1, 2], [3, 4]])
B = hala.array([[5, 6], [7, 8]])
C = hala.matmul(A, B)
print(f"Matrix product:\n{C}")
```

## Basic Operations

### Array Creation

```python
import hala

# From list
a = hala.array([1, 2, 3, 4, 5])

# Zeros
b = hala.zeros(10)

# Ones
c = hala.ones((3, 3))

# Range
d = hala.arange(0, 10, 0.5)

# Random
e = hala.random.randn(5, 5)
```

### Element-wise Operations

```python
a = hala.array([1, 2, 3, 4])
b = hala.array([5, 6, 7, 8])

# Arithmetic
c = a + b
d = a * b
e = hala.sqrt(a)
f = hala.exp(a)
```

### Linear Algebra

```python
# Matrix multiplication
A = hala.random.randn(100, 100)
B = hala.random.randn(100, 100)
C = hala.matmul(A, B)

# Solve linear system Ax = b
A = hala.array([[3, 1], [1, 2]])
b = hala.array([9, 8])
x = hala.linalg.solve(A, b)

# Eigenvalues
eigenvals = hala.linalg.eigvals(A)

# SVD
U, s, Vt = hala.linalg.svd(A)
```

### Optimization

```python
from hala.optimize import minimize

# Define objective function
def rosenbrock(x):
    return (1 - x[0])**2 + 100 * (x[1] - x[0]**2)**2

# Minimize
result = minimize(rosenbrock, x0=[0, 0], method='BFGS')
print(f"Minimum at: {result.x}")
print(f"Function value: {result.fun}")
```

### Differential Equations

```python
from hala.integrate import odeint

# Define ODE: dy/dt = -k*y
def dydt(y, t, k):
    return -k * y

# Initial condition
y0 = 1.0
k = 0.5

# Time points
t = hala.linspace(0, 10, 100)

# Solve
y = odeint(dydt, y0, t, args=(k,))
```

## Performance Tips

1. **Use vectorized operations** instead of loops
2. **Preallocate arrays** when possible
3. **Use in-place operations** to reduce memory allocation
4. **Enable parallel computing** for large datasets
5. **Profile your code** to identify bottlenecks

## Next Steps

- [Tutorials](../tutorials/) - In-depth tutorials on specific topics
- [API Reference](../api/) - Complete API documentation
- [Examples](../../examples/) - More code examples
- [Performance Guide](../performance/optimization_guide.md) - Optimize your code

## Getting Help

- [FAQ](../troubleshooting/faq.md) - Frequently asked questions
- [Common Issues](../troubleshooting/common_issues.md) - Solutions to common problems
- GitHub Issues: https://github.com/your-org/HaLa/issues
