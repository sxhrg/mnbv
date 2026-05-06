# Common Issues and Solutions

## Installation Issues

### Issue: CMake cannot find compiler

**Symptoms:**
```
CMake Error: CMAKE_C_COMPILER not set
```

**Solution:**
```bash
# Linux/macOS
export CC=gcc
export CXX=g++
cmake ..

# Or specify directly
cmake .. -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
```

### Issue: Missing dependencies

**Symptoms:**
```
Could not find OpenBLAS
Could not find LAPACK
```

**Solution:**
```bash
# Ubuntu/Debian
sudo apt-get install libopenblas-dev liblapack-dev

# macOS
brew install openblas lapack

# Or specify paths
cmake .. -DOPENBLAS_ROOT=/path/to/openblas
```

### Issue: Python bindings not building

**Symptoms:**
```
Could not find Python development files
```

**Solution:**
```bash
# Ubuntu/Debian
sudo apt-get install python3-dev

# macOS
brew install python

# Specify Python version
cmake .. -DPYTHON_EXECUTABLE=/usr/bin/python3.9
```

## Runtime Issues

### Issue: Segmentation fault

**Symptoms:**
```
Segmentation fault (core dumped)
```

**Common Causes and Solutions:**

1. **Array index out of bounds**
```python
# Bad
arr = hala.zeros(10)
arr[10] = 5  # Index 10 is out of bounds

# Good
arr[9] = 5  # Last valid index is 9
```

2. **Incompatible array shapes**
```python
# Bad
A = hala.random.randn(10, 5)
B = hala.random.randn(10, 5)
C = hala.matmul(A, B)  # Shape mismatch

# Good
C = hala.matmul(A, B.T)  # Now shapes are compatible
```

3. **Using freed memory**
```python
# Bad
A = hala.array([1, 2, 3])
del A
print(A[0])  # A is already freed

# Good
A = hala.array([1, 2, 3])
print(A[0])
del A
```

### Issue: Memory allocation failure

**Symptoms:**
```
MemoryError: Unable to allocate array
```

**Solutions:**

1. **Reduce array size**
```python
# Use smaller data type
A = hala.random.randn(10000, 10000, dtype=hala.float32)  # Instead of float64
```

2. **Process data in chunks**
```python
# Bad: Load all data at once
data = hala.load('huge_file.npy')

# Good: Process in chunks
for chunk in hala.load_chunks('huge_file.npy', chunk_size=1000):
    process(chunk)
```

3. **Free unused memory**
```python
# Free memory explicitly
del large_array
hala.empty_cache()
```

### Issue: Numerical instability

**Symptoms:**
```
RuntimeWarning: invalid value encountered
Result contains NaN or Inf
```

**Solutions:**

1. **Check for division by zero**
```python
# Bad
result = a / b

# Good
result = hala.where(b != 0, a / b, 0)
```

2. **Use stable algorithms**
```python
# Bad: Direct computation
result = hala.exp(x) / hala.sum(hala.exp(x))

# Good: Log-sum-exp trick
max_x = hala.max(x)
exp_x = hala.exp(x - max_x)
result = exp_x / hala.sum(exp_x)
```

3. **Regularization**
```python
# Add small epsilon for numerical stability
epsilon = 1e-10
result = hala.log(x + epsilon)
```

## Performance Issues

### Issue: Slow matrix operations

**Symptoms:**
Operations are much slower than expected.

**Solutions:**

1. **Check BLAS backend**
```python
print(hala.get_blas_backend())
# Should show 'OpenBLAS' or 'MKL', not 'Reference'
```

2. **Enable multi-threading**
```python
hala.set_num_threads(hala.get_num_cores())
```

3. **Use appropriate data types**
```python
# Float32 is faster than float64 for large arrays
A = hala.random.randn(10000, 10000, dtype=hala.float32)
```

### Issue: High memory usage

**Symptoms:**
Program uses more memory than expected.

**Solutions:**

1. **Use in-place operations**
```python
# Bad: Creates temporary arrays
A = A + B
A = A * 2

# Good: In-place operations
A += B
A *= 2
```

2. **Delete temporary variables**
```python
temp = compute_something()
result = process(temp)
del temp  # Free memory immediately
```

3. **Use memory-mapped arrays for large files**
```python
# Instead of loading entire file
data = hala.load('large_file.npy', mmap_mode='r')
```

## Import Issues

### Issue: Cannot import hala

**Symptoms:**
```python
ImportError: No module named 'hala'
```

**Solutions:**

1. **Check installation**
```bash
pip list | grep hala
```

2. **Install if missing**
```bash
pip install hala
```

3. **Check PYTHONPATH**
```bash
export PYTHONPATH=/path/to/hala:$PYTHONPATH
```

### Issue: Symbol not found errors

**Symptoms:**
```
ImportError: dlopen: cannot load library
Symbol not found: _LAPACK_dgesv
```

**Solutions:**

1. **Reinstall with proper dependencies**
```bash
pip uninstall hala
pip install hala --no-cache-dir
```

2. **Check library paths**
```bash
# Linux
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH

# macOS
export DYLD_LIBRARY_PATH=/usr/local/lib:$DYLD_LIBRARY_PATH
```

## GPU Issues

### Issue: CUDA not found

**Symptoms:**
```python
hala.has_cuda()  # Returns False
```

**Solutions:**

1. **Install CUDA toolkit**
```bash
# Check CUDA installation
nvcc --version

# Set CUDA path
export CUDA_HOME=/usr/local/cuda
export PATH=$CUDA_HOME/bin:$PATH
export LD_LIBRARY_PATH=$CUDA_HOME/lib64:$LD_LIBRARY_PATH
```

2. **Rebuild with CUDA support**
```bash
cmake .. -DENABLE_CUDA=ON -DCUDA_TOOLKIT_ROOT_DIR=/usr/local/cuda
make clean
make -j$(nproc)
```

### Issue: Out of GPU memory

**Symptoms:**
```
RuntimeError: CUDA out of memory
```

**Solutions:**

1. **Reduce batch size**
```python
# Process in smaller batches
batch_size = 32  # Instead of 128
```

2. **Free GPU memory**
```python
del gpu_array
hala.cuda.empty_cache()
```

3. **Use CPU for some operations**
```python
# Keep large static data on CPU
# Only transfer what's needed for computation
```

## Debugging Tips

### Enable verbose output

```python
hala.set_verbose(True)
```

### Check array properties

```python
print(f"Shape: {arr.shape}")
print(f"Dtype: {arr.dtype}")
print(f"Size: {arr.size}")
print(f"Memory: {arr.nbytes / 1e6:.2f} MB")
print(f"Min: {arr.min()}, Max: {arr.max()}")
print(f"Contains NaN: {hala.any(hala.isnan(arr))}")
print(f"Contains Inf: {hala.any(hala.isinf(arr))}")
```

### Use assertions

```python
# Check assumptions
assert A.shape[1] == B.shape[0], "Matrix dimensions incompatible"
assert hala.all(x >= 0), "All values must be non-negative"
assert not hala.any(hala.isnan(result)), "Result contains NaN"
```

### Enable warnings

```python
import warnings
warnings.filterwarnings('error')  # Convert warnings to errors
```

## Getting More Help

If your issue is not listed here:

1. Check the [FAQ](faq.md)
2. Search [GitHub Issues](https://github.com/your-org/HaLa/issues)
3. Ask on [GitHub Discussions](https://github.com/your-org/HaLa/discussions)
4. Read the [Debugging Guide](debugging.md)

When reporting issues, please include:
- HaLa version: `hala.__version__`
- Python version: `python --version`
- Operating system
- Minimal reproducible example
- Full error message and traceback
