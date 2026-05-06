# Installation Guide

This guide covers all methods for installing HaLa on different platforms.

## Quick Install

For most users, the simplest way to install HaLa is via pip:

```bash
pip install hala
```

## System Requirements

### Minimum Requirements
- **Python**: 3.8 or later
- **RAM**: 4 GB
- **Disk Space**: 500 MB
- **OS**: Windows 10+, Linux (kernel 3.10+), macOS 10.14+

### Recommended Requirements
- **Python**: 3.10 or later
- **RAM**: 8 GB or more
- **Disk Space**: 2 GB
- **CPU**: Multi-core processor with AVX2 support
- **GPU** (optional): CUDA-capable GPU for acceleration

## Installation Methods

### 1. Install via pip (Recommended)

#### Stable Release

```bash
pip install hala
```

#### Latest Development Version

```bash
pip install git+https://github.com/yourusername/hala.git
```

#### With Optional Dependencies

```bash
# Install with all optional features
pip install hala[all]

# Install with specific features
pip install hala[gpu]        # GPU acceleration
pip install hala[viz]        # Visualization tools
pip install hala[ml]         # Machine learning extras
pip install hala[dev]        # Development tools
```

### 2. Install via Conda

```bash
# Create a new environment
conda create -n hala python=3.10
conda activate hala

# Install HaLa
conda install -c conda-forge hala
```

### 3. Install from Source

#### Prerequisites

**Linux/macOS:**
```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install build-essential cmake git python3-dev

# macOS (with Homebrew)
brew install cmake gcc python3
```

**Windows:**
- Install [Visual Studio 2019 or later](https://visualstudio.microsoft.com/) with C++ tools
- Install [CMake](https://cmake.org/download/)
- Install [Git](https://git-scm.com/download/win)

#### Build and Install

```bash
# Clone the repository
git clone https://github.com/yourusername/hala.git
cd hala

# Install in development mode
pip install -e ".[dev]"
```

#### Build Options

```bash
# Build with specific backends
export HALA_BUILD_RUST=ON
export HALA_BUILD_ZIG=OFF
pip install -e .

# Build with GPU support
export HALA_ENABLE_CUDA=ON
pip install -e .

# Build with optimizations
export HALA_OPTIMIZE=ON
pip install -e .
```

### 4. Docker Installation

```bash
# Pull the official image
docker pull hala/hala:latest

# Run HaLa in a container
docker run -it hala/hala:latest python

# With GPU support
docker run --gpus all -it hala/hala:gpu python
```

## Platform-Specific Instructions

### Windows

#### Using Windows Subsystem for Linux (WSL)

For the best experience on Windows, we recommend using WSL2:

```bash
# In WSL2 terminal
sudo apt-get update
sudo apt-get install python3-pip
pip3 install hala
```

#### Native Windows Installation

```bash
# Using PowerShell or Command Prompt
pip install hala
```

**Note**: Some features may require Visual C++ Redistributable. Download from [Microsoft](https://support.microsoft.com/en-us/help/2977003/the-latest-supported-visual-c-downloads).

### Linux

#### Ubuntu/Debian

```bash
sudo apt-get update
sudo apt-get install python3-pip python3-dev
pip3 install hala
```

#### Fedora/RHEL/CentOS

```bash
sudo dnf install python3-pip python3-devel
pip3 install hala
```

#### Arch Linux

```bash
sudo pacman -S python-pip
pip install hala
```

### macOS

#### Using Homebrew

```bash
brew install python3
pip3 install hala
```

#### Using MacPorts

```bash
sudo port install python310
pip3 install hala
```

## GPU Acceleration Setup

### NVIDIA CUDA

1. Install [CUDA Toolkit](https://developer.nvidia.com/cuda-downloads) (11.0 or later)
2. Install cuDNN (optional but recommended)
3. Install HaLa with GPU support:

```bash
pip install hala[gpu]
```

4. Verify GPU support:

```python
import hala as hl
print(hl.cuda.is_available())
print(hl.cuda.device_count())
```

### AMD ROCm

```bash
# Install ROCm (Linux only)
# Follow instructions at https://rocmdocs.amd.com/

# Install HaLa with ROCm support
pip install hala[rocm]
```

### Apple Metal (macOS)

Metal acceleration is automatically enabled on macOS 12.3+ with Apple Silicon:

```python
import hala as hl
print(hl.metal.is_available())
```

## Verification

After installation, verify that HaLa is working correctly:

```python
import hala as hl

# Check version
print(f"HaLa version: {hl.__version__}")

# Run a simple test
x = hl.array([1, 2, 3, 4, 5])
y = hl.array([2, 4, 6, 8, 10])
z = x + y
print(f"Test result: {z}")

# Check available backends
print(f"Available backends: {hl.backends.list_available()}")

# Run built-in tests
hl.test()
```

## Troubleshooting

### Import Error

**Problem**: `ImportError: No module named 'hala'`

**Solution**:
```bash
# Ensure pip is using the correct Python version
python -m pip install hala

# Or specify Python version explicitly
python3.10 -m pip install hala
```

### Build Errors

**Problem**: Compilation fails during source installation

**Solution**:
```bash
# Install build dependencies
pip install --upgrade pip setuptools wheel

# Try building with verbose output
pip install -e . -v

# Check CMake version (should be 3.15+)
cmake --version
```

### Missing Dependencies

**Problem**: `ImportError: libhala_core.so: cannot open shared object file`

**Solution**:
```bash
# Linux: Update library cache
sudo ldconfig

# macOS: Set library path
export DYLD_LIBRARY_PATH=/path/to/hala/lib:$DYLD_LIBRARY_PATH

# Windows: Add to PATH
set PATH=%PATH%;C:\path\to\hala\bin
```

### GPU Not Detected

**Problem**: GPU is not recognized by HaLa

**Solution**:
```bash
# Check CUDA installation
nvidia-smi

# Verify CUDA environment variables
echo $CUDA_HOME
echo $LD_LIBRARY_PATH

# Reinstall with GPU support
pip uninstall hala
pip install hala[gpu] --no-cache-dir
```

## Updating HaLa

### Update to Latest Version

```bash
pip install --upgrade hala
```

### Update to Specific Version

```bash
pip install hala==1.2.3
```

### Update Development Installation

```bash
cd /path/to/hala
git pull
pip install -e . --force-reinstall
```

## Uninstallation

```bash
pip uninstall hala
```

To remove all configuration files:

```bash
# Linux/macOS
rm -rf ~/.hala

# Windows
rmdir /s %USERPROFILE%\.hala
```

## Next Steps

- [Quick Start Tutorial](quickstart.md) - Get started in 5 minutes
- [Core Concepts](core_concepts.md) - Understand HaLa fundamentals
- [API Reference](../api/) - Explore the complete API

## Getting Help

- **Documentation**: https://hala.readthedocs.io
- **GitHub Issues**: https://github.com/yourusername/hala/issues
- **Community Forum**: https://discuss.hala.dev
- **Stack Overflow**: Tag your questions with `hala`
