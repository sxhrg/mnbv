# Installation Guide

## System Requirements

### Minimum Requirements
- Operating System: Linux, macOS, or Windows
- C Compiler: GCC 7.0+, Clang 6.0+, or MSVC 2019+
- CMake: 3.15 or higher
- Python: 3.8 or higher (for Python bindings)
- RAM: 4 GB minimum, 8 GB recommended

### Optional Dependencies
- OpenBLAS or Intel MKL (for optimized linear algebra)
- CUDA Toolkit 11.0+ (for GPU acceleration)
- OpenMP (for parallel computing)
- Doxygen (for building documentation)

## Installation Methods

### Method 1: Install from Source (Recommended)

#### Linux/macOS

```bash
# Clone repository
git clone https://github.com/your-org/HaLa.git
cd HaLa

# Create build directory
mkdir build && cd build

# Configure with CMake
cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=ON \
    -DBUILD_PYTHON_BINDINGS=ON \
    -DENABLE_OPENMP=ON \
    -DENABLE_CUDA=OFF

# Build (use all CPU cores)
make -j$(nproc)

# Run tests
ctest --output-on-failure

# Install
sudo make install
```

#### Windows

```powershell
# Clone repository
git clone https://github.com/your-org/HaLa.git
cd HaLa

# Create build directory
mkdir build
cd build

# Configure with CMake
cmake .. -G "Visual Studio 16 2019" -A x64 ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DBUILD_SHARED_LIBS=ON ^
    -DBUILD_PYTHON_BINDINGS=ON

# Build
cmake --build . --config Release

# Run tests
ctest -C Release --output-on-failure

# Install
cmake --install . --config Release
```

### Method 2: Install Python Package

```bash
# Install from PyPI
pip install hala

# Or install with extras
pip install hala[all]  # All optional dependencies
pip install hala[viz]  # Visualization tools
pip install hala[ml]   # Machine learning extras
```

### Method 3: Install from Conda

```bash
conda install -c conda-forge hala
```

## Build Options

### CMake Configuration Options

| Option | Default | Description |
|--------|---------|-------------|
| `BUILD_SHARED_LIBS` | ON | Build shared libraries |
| `BUILD_STATIC_LIBS` | OFF | Build static libraries |
| `BUILD_PYTHON_BINDINGS` | ON | Build Python bindings |
| `BUILD_TESTS` | ON | Build test suite |
| `BUILD_EXAMPLES` | ON | Build examples |
| `BUILD_DOCS` | OFF | Build documentation |
| `ENABLE_OPENMP` | ON | Enable OpenMP support |
| `ENABLE_CUDA` | OFF | Enable CUDA support |
| `ENABLE_MKL` | OFF | Use Intel MKL |
| `ENABLE_OPENBLAS` | ON | Use OpenBLAS |

### Example Configurations

#### Minimal Build
```bash
cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_PYTHON_BINDINGS=OFF \
    -DBUILD_TESTS=OFF \
    -DBUILD_EXAMPLES=OFF
```

#### GPU-Accelerated Build
```bash
cmake .. \
    -DCMAKE_BUILD_TYPE=Release \
    -DENABLE_CUDA=ON \
    -DCUDA_TOOLKIT_ROOT_DIR=/usr/local/cuda
```

#### Development Build
```bash
cmake .. \
    -DCMAKE_BUILD_TYPE=Debug \
    -DBUILD_TESTS=ON \
    -DBUILD_EXAMPLES=ON \
    -DBUILD_DOCS=ON \
    -DENABLE_COVERAGE=ON
```

## Verifying Installation

### C Library

```c
#include <hala/hala.h>
#include <stdio.h>

int main() {
    printf("HaLa version: %s\n", hala_version());
    return 0;
}
```

Compile and run:
```bash
gcc -o test test.c -lhala
./test
```

### Python Package

```python
import hala
print(f"HaLa version: {hala.__version__}")
print(f"BLAS backend: {hala.get_blas_backend()}")
print(f"OpenMP enabled: {hala.has_openmp()}")
print(f"CUDA enabled: {hala.has_cuda()}")
```

## Troubleshooting

### Common Issues

#### Issue: CMake cannot find dependencies

**Solution:**
```bash
# Set CMAKE_PREFIX_PATH
cmake .. -DCMAKE_PREFIX_PATH="/path/to/dependencies"

# Or set individual paths
cmake .. \
    -DOPENBLAS_ROOT=/usr/local/openblas \
    -DCUDA_TOOLKIT_ROOT_DIR=/usr/local/cuda
```

#### Issue: Python bindings not found

**Solution:**
```bash
# Add to PYTHONPATH
export PYTHONPATH=/usr/local/lib/python3.x/site-packages:$PYTHONPATH

# Or install in user directory
cmake .. -DCMAKE_INSTALL_PREFIX=$HOME/.local
```

#### Issue: Linking errors on Windows

**Solution:**
- Ensure Visual Studio is properly installed
- Use the correct generator for your VS version
- Build in Release mode for better compatibility

#### Issue: OpenMP not working

**Solution:**
```bash
# Linux: Install OpenMP
sudo apt-get install libomp-dev

# macOS: Use Homebrew
brew install libomp

# Set compiler flags
export CFLAGS="-fopenmp"
export LDFLAGS="-fopenmp"
```

### Performance Verification

Run the benchmark suite:
```bash
cd build
./bin/hala_benchmark
```

Expected output:
```
Matrix multiplication (1000x1000): 0.123 seconds
FFT (1M points): 0.045 seconds
Linear solve (1000x1000): 0.089 seconds
```

## Uninstallation

### From Source
```bash
cd build
sudo make uninstall
```

### Python Package
```bash
pip uninstall hala
```

### Conda
```bash
conda remove hala
```

## Next Steps

- [Quick Start Guide](quickstart.md) - Get started with HaLa
- [Configuration Guide](configuration.md) - Configure HaLa for your needs
- [Examples](../../examples/) - Browse code examples
