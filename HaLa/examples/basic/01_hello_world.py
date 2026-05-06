"""
HaLa Basic Example: Hello World
================================

This is the simplest possible HaLa program demonstrating:
- Library initialization
- Array creation
- Basic operations
- Cleanup

Author: HaLa Development Team
License: See LICENSE file
"""

import hala
import numpy as np


def main():
    """Main function demonstrating basic HaLa usage."""

    print("=" * 60)
    print("HaLa Basic Example: Hello World")
    print("=" * 60)

    # Display version information
    print(f"\nHaLa Version: {hala.__version__}")
    print(f"Backend: {hala.get_backend()}")

    # Create a simple array
    print("\n1. Creating an array:")
    arr = hala.array([1, 2, 3, 4, 5])
    print(f"   Array: {arr}")
    print(f"   Shape: {arr.shape}")
    print(f"   Dtype: {arr.dtype}")

    # Basic arithmetic operations
    print("\n2. Basic operations:")
    print(f"   Sum: {arr.sum()}")
    print(f"   Mean: {arr.mean()}")
    print(f"   Max: {arr.max()}")
    print(f"   Min: {arr.min()}")

    # Element-wise operations
    print("\n3. Element-wise operations:")
    squared = arr ** 2
    print(f"   Squared: {squared}")

    sqrt_arr = hala.sqrt(arr)
    print(f"   Square root: {sqrt_arr}")

    # Array creation functions
    print("\n4. Array creation:")
    zeros = hala.zeros(5)
    print(f"   Zeros: {zeros}")

    ones = hala.ones(5)
    print(f"   Ones: {ones}")

    range_arr = hala.arange(0, 10, 2)
    print(f"   Range: {range_arr}")

    linspace_arr = hala.linspace(0, 1, 5)
    print(f"   Linspace: {linspace_arr}")

    # Matrix operations
    print("\n5. Matrix operations:")
    A = hala.array([[1, 2], [3, 4]])
    B = hala.array([[5, 6], [7, 8]])

    print(f"   Matrix A:\n{A}")
    print(f"   Matrix B:\n{B}")

    C = hala.matmul(A, B)
    print(f"   A @ B:\n{C}")

    print("\n" + "=" * 60)
    print("Example completed successfully!")
    print("=" * 60)


if __name__ == "__main__":
    main()
