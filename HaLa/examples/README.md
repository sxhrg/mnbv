# HaLa Examples

This directory contains example code demonstrating various features and use cases of the HaLa library.

## Directory Structure

### Basic Examples (`basic/`)
Simple examples for getting started with HaLa:
- `01_hello_world.py` - Basic array operations and library initialization
- `02_linear_algebra.py` - Matrix operations, solving linear systems, decompositions
- `03_statistics.py` - Statistical functions and data analysis
- `04_random.py` - Random number generation and sampling

### Intermediate Examples (`intermediate/`)
More complex examples for common computational tasks:
- `01_integration_odes.py` - Numerical integration and solving ODEs
- `02_optimization.py` - Optimization algorithms and curve fitting
- `03_signal_processing.py` - FFT, filtering, and signal analysis
- `04_interpolation.py` - Various interpolation methods

### Advanced Examples (`advanced/`)
Advanced topics and performance optimization:
- `01_parallel_computing.py` - Multi-threading and GPU acceleration
- `02_custom_algorithms.py` - Implementing custom numerical algorithms
- `03_memory_optimization.py` - Memory-efficient operations for large datasets
- `04_mixed_precision.py` - Using different numerical precisions

### Domain-Specific Examples (`domains/`)
Real-world applications in various domains:
- `01_cfd_cavity_flow.py` - Computational Fluid Dynamics simulation
- `02_fem_heat_equation.py` - Finite Element Method for heat transfer
- `03_molecular_dynamics.py` - Molecular dynamics simulation
- `04_financial_modeling.py` - Option pricing and risk analysis
- `05_image_processing.py` - Image filtering and transformations
- `06_machine_learning.py` - Neural networks and ML algorithms

### Templates (`templates/`)
Project templates and boilerplate code:
- `project_template.py` - Basic project structure
- `algorithm_template.py` - Custom algorithm implementation
- `plugin_template.py` - Plugin development template

## Running Examples

### Python Examples

```bash
# Run a single example
python basic/01_hello_world.py

# Run with specific parameters
python intermediate/01_integration_odes.py --method=RK45

# Run all examples in a directory
for f in basic/*.py; do python "$f"; done
```

### C Examples

```bash
# Compile and run
gcc -o example basic/01_hello_world.c -lhala
./example

# With optimization
gcc -O3 -o example basic/01_hello_world.c -lhala -fopenmp
./example
```

## Example Categories

### By Difficulty Level

**Beginner** (Start here if you're new to HaLa):
- `basic/01_hello_world.py`
- `basic/02_linear_algebra.py`
- `basic/03_statistics.py`

**Intermediate** (After mastering the basics):
- `intermediate/01_integration_odes.py`
- `intermediate/02_optimization.py`
- `domains/04_financial_modeling.py`

**Advanced** (For performance-critical applications):
- `advanced/01_parallel_computing.py`
- `advanced/03_memory_optimization.py`
- `domains/01_cfd_cavity_flow.py`

### By Topic

**Linear Algebra**:
- `basic/02_linear_algebra.py`
- `advanced/02_custom_algorithms.py`

**Numerical Methods**:
- `intermediate/01_integration_odes.py`
- `intermediate/02_optimization.py`
- `intermediate/04_interpolation.py`

**Scientific Computing**:
- `domains/01_cfd_cavity_flow.py`
- `domains/02_fem_heat_equation.py`
- `domains/03_molecular_dynamics.py`

**Performance**:
- `advanced/01_parallel_computing.py`
- `advanced/03_memory_optimization.py`
- `advanced/04_mixed_precision.py`

## Requirements

### Python Dependencies
```bash
pip install hala numpy matplotlib scipy
```

### Optional Dependencies
```bash
# For visualization
pip install matplotlib seaborn plotly

# For machine learning examples
pip install scikit-learn tensorflow

# For parallel computing
pip install dask joblib
```

## Contributing Examples

We welcome contributions of new examples! Please follow these guidelines:

1. **Code Style**: Follow PEP 8 for Python, K&R style for C
2. **Documentation**: Include docstrings and comments
3. **Testing**: Ensure examples run without errors
4. **Dependencies**: Minimize external dependencies
5. **Output**: Examples should produce clear, informative output

### Example Template

```python
"""
Brief description of what this example demonstrates.

Author: Your Name
License: See LICENSE file
"""

import hala

def main():
    # Your code here
    pass

if __name__ == "__main__":
    main()
```

## Getting Help

- [Documentation](../docs/) - Full documentation
- [Tutorials](../docs/tutorials/) - Step-by-step tutorials
- [API Reference](../docs/api/) - Complete API documentation
- [FAQ](../docs/troubleshooting/faq.md) - Frequently asked questions

## License

All examples are licensed under the same license as HaLa. See [LICENSE](../LICENSE) for details.
