# HaLa Examples - C Language

This directory contains C language examples for the HaLa library.

## Building Examples

### Using GCC

```bash
# Basic compilation
gcc -o example 01_hello_world.c -lhala

# With optimization
gcc -O3 -o example 01_hello_world.c -lhala

# With OpenMP support
gcc -O3 -fopenmp -o example 01_hello_world.c -lhala

# With debugging symbols
gcc -g -o example 01_hello_world.c -lhala
```

### Using CMake

```bash
mkdir build && cd build
cmake ..
make
```

## Example CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.15)
project(HaLa_Examples C)

# Find HaLa
find_package(HaLa REQUIRED)

# Add examples
add_executable(hello_world 01_hello_world.c)
target_link_libraries(hello_world HaLa::hala)

add_executable(linear_algebra 02_linear_algebra.c)
target_link_libraries(linear_algebra HaLa::hala)
```

## Running Examples

```bash
# Run example
./example

# Run with specific number of threads
OMP_NUM_THREADS=4 ./example

# Run with verbose output
HALA_VERBOSE=1 ./example
```

## Example List

### Basic Examples
- `01_hello_world.c` - Basic array operations
- `02_linear_algebra.c` - Matrix operations
- `03_statistics.c` - Statistical functions

### Intermediate Examples
- `04_integration.c` - Numerical integration
- `05_optimization.c` - Optimization algorithms
- `06_sparse_matrix.c` - Sparse matrix operations

### Advanced Examples
- `07_parallel.c` - Parallel computing with OpenMP
- `08_custom_algorithm.c` - Implementing custom algorithms
- `09_memory_management.c` - Advanced memory management

## Code Style

Follow these conventions:

```c
#include <hala/hala.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char** argv) {
    // Initialize HaLa
    hala_init();
    
    // Your code here
    
    // Cleanup
    hala_finalize();
    
    return 0;
}
```

## Error Handling

```c
hala_array_t* arr = hala_array_create(10, HALA_FLOAT64);
if (arr == NULL) {
    fprintf(stderr, "Error: Failed to create array\n");
    return 1;
}

// Use array...

hala_array_destroy(arr);
```

## Memory Management

```c
// Always free allocated resources
hala_array_t* arr = hala_array_create(100, HALA_FLOAT64);

// Use array...

// Free memory
hala_array_destroy(arr);
```

## Compilation Flags

### Recommended Flags

```bash
# Release build
gcc -O3 -march=native -DNDEBUG -o example example.c -lhala

# Debug build
gcc -g -O0 -Wall -Wextra -o example example.c -lhala

# With OpenMP
gcc -O3 -fopenmp -o example example.c -lhala

# With CUDA (if available)
gcc -O3 -o example example.c -lhala -lcudart
```

## Linking

### Static Linking

```bash
gcc -o example example.c -static -lhala -lopenblas -lgfortran -lm
```

### Dynamic Linking

```bash
gcc -o example example.c -lhala
```

## Troubleshooting

### Library Not Found

```bash
# Add library path
export LD_LIBRARY_PATH=/usr/local/lib:$LD_LIBRARY_PATH

# Or use rpath
gcc -o example example.c -lhala -Wl,-rpath,/usr/local/lib
```

### Header Not Found

```bash
# Specify include path
gcc -I/usr/local/include -o example example.c -lhala
```

## Performance Tips

1. **Enable optimization**: Use `-O3` flag
2. **Use native architecture**: Add `-march=native`
3. **Enable OpenMP**: Add `-fopenmp`
4. **Link with optimized BLAS**: Use OpenBLAS or MKL
5. **Profile your code**: Use `gprof` or `perf`

## Next Steps

- [Python Examples](../README.md)
- [Documentation](../../docs/)
- [API Reference](../../docs/api/)
