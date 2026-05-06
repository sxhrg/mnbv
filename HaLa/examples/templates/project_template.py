"""
HaLa Project Template
=====================

This template provides a starting point for HaLa-based projects.

Directory structure:
project_name/
├── src/              # Source code
├── include/          # Header files
├── tests/            # Unit tests
├── examples/         # Example programs
├── docs/             # Documentation
├── CMakeLists.txt    # Build configuration
└── README.md         # Project description

Author: Your Name
License: Your License
"""

import hala
import numpy as np


class MyAlgorithm:
    """
    Template class for implementing custom algorithms.

    This class demonstrates the basic structure for a HaLa-based algorithm.
    """

    def __init__(self, param1=1.0, param2=10):
        """
        Initialize the algorithm.

        Parameters:
        -----------
        param1 : float
            First parameter
        param2 : int
            Second parameter
        """
        self.param1 = param1
        self.param2 = param2

        print(f"MyAlgorithm initialized with:")
        print(f"  param1 = {param1}")
        print(f"  param2 = {param2}")

    def preprocess(self, data):
        """
        Preprocess input data.

        Parameters:
        -----------
        data : array_like
            Input data

        Returns:
        --------
        processed_data : hala.array
            Preprocessed data
        """
        # Convert to HaLa array
        data = hala.array(data)

        # Example preprocessing: normalize
        mean = hala.mean(data)
        std = hala.std(data)
        processed_data = (data - mean) / std

        return processed_data

    def compute(self, data):
        """
        Main computation method.

        Parameters:
        -----------
        data : array_like
            Input data

        Returns:
        --------
        result : hala.array
            Computation result
        """
        # Preprocess
        data = self.preprocess(data)

        # Example computation
        result = hala.zeros_like(data)

        for i in range(self.param2):
            result += self.param1 * hala.sin(data * (i + 1))

        return result

    def postprocess(self, result):
        """
        Postprocess results.

        Parameters:
        -----------
        result : array_like
            Raw results

        Returns:
        --------
        final_result : dict
            Processed results with metadata
        """
        return {
            'data': result,
            'mean': hala.mean(result),
            'std': hala.std(result),
            'min': hala.min(result),
            'max': hala.max(result),
        }

    def run(self, data):
        """
        Run the complete algorithm pipeline.

        Parameters:
        -----------
        data : array_like
            Input data

        Returns:
        --------
        results : dict
            Final results with metadata
        """
        print("\nRunning algorithm...")

        # Compute
        result = self.compute(data)

        # Postprocess
        final_result = self.postprocess(result)

        print("Algorithm completed!")

        return final_result


def example_usage():
    """Demonstrate usage of the template."""
    print("=" * 60)
    print("HaLa Project Template Example")
    print("=" * 60)

    # Create algorithm instance
    algo = MyAlgorithm(param1=2.0, param2=5)

    # Generate sample data
    data = hala.random.randn(100)

    # Run algorithm
    results = algo.run(data)

    # Display results
    print("\nResults:")
    print(f"  Mean: {results['mean']:.4f}")
    print(f"  Std:  {results['std']:.4f}")
    print(f"  Min:  {results['min']:.4f}")
    print(f"  Max:  {results['max']:.4f}")

    print("\n" + "=" * 60)


if __name__ == "__main__":
    example_usage()
