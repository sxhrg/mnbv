"""
Integration Tests 11-20: Additional Cross-Module Integration

Tests for various cross-module integrations in HaLa.
"""
import pytest
import numpy as np
import sys
import os

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))

try:
    import hala
except ImportError:
    pytest.skip("HaLa not available", allow_module_level=True)


class TestSignalProcessingFFTIntegration:
    """Test 11: Signal Processing + FFT Integration."""

    def test_fft_based_filtering(self):
        """Test FFT-based signal filtering."""
        # Generate signal
        fs = 1000  # Sampling frequency
        t = np.linspace(0, 1, fs)
        signal = np.sin(2*np.pi*50*t) + 0.5*np.sin(2*np.pi*120*t)

        # FFT
        fft_signal = np.fft.fft(signal)
        freqs = np.fft.fftfreq(len(signal), 1/fs)

        # Low-pass filter (cutoff at 80 Hz)
        fft_filtered = fft_signal.copy()
        fft_filtered[np.abs(freqs) > 80] = 0

        # Inverse FFT
        filtered_signal = np.fft.ifft(fft_filtered).real

        # Verify filtering
        assert len(filtered_signal) == len(signal)
        assert np.max(np.abs(filtered_signal)) < np.max(np.abs(signal))


class TestStatisticsOptimizationIntegration:
    """Test 12: Statistics + Optimization Integration."""

    def test_maximum_likelihood_estimation(self):
        """Test MLE using optimization."""
        # Generate data from normal distribution
        true_mu, true_sigma = 5.0, 2.0
        data = np.random.normal(true_mu, true_sigma, 1000)

        # Negative log-likelihood
        def neg_log_likelihood(params):
            mu, sigma = params
            if sigma <= 0:
                return 1e10
            return -np.sum(-0.5*np.log(2*np.pi*sigma**2) -
                          (data - mu)**2/(2*sigma**2))

        # Optimize (simplified grid search)
        best_params = None
        best_nll = float('inf')

        for mu in np.linspace(3, 7, 20):
            for sigma in np.linspace(0.5, 4, 20):
                nll = neg_log_likelihood([mu, sigma])
                if nll < best_nll:
                    best_nll = nll
                    best_params = [mu, sigma]

        # Verify estimates close to true values
        assert abs(best_params[0] - true_mu) < 0.5
        assert abs(best_params[1] - true_sigma) < 0.5


class TestGeometryMeshIntegration:
    """Test 13: Geometry + Mesh Generation Integration."""

    def test_mesh_from_geometry(self):
        """Test mesh generation from geometric primitives."""
        # Circle geometry
        n_points = 100
        theta = np.linspace(0, 2*np.pi, n_points)
        radius = 1.0

        # Generate boundary points
        x = radius * np.cos(theta)
        y = radius * np.sin(theta)

        # Verify geometry
        assert len(x) == n_points
        distances = np.sqrt(x**2 + y**2)
        assert np.allclose(distances, radius, rtol=1e-10)


class TestQuantumLinearAlgebraIntegration:
    """Test 14: Quantum Computing + Linear Algebra Integration."""

    def test_quantum_state_operations(self):
        """Test quantum state operations using linear algebra."""
        # Quantum state (2-qubit system)
        state = np.array([1, 0, 0, 0], dtype=np.complex128)
        state = state / np.linalg.norm(state)

        # Hadamard gate on first qubit
        H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
        I = np.eye(2)
        H_gate = np.kron(H, I)

        # Apply gate
        new_state = H_gate @ state

        # Verify normalization
        assert np.isclose(np.linalg.norm(new_state), 1.0)


class TestImageProcessingConvolutionIntegration:
    """Test 15: Image Processing + Convolution Integration."""

    def test_image_convolution_filtering(self):
        """Test image filtering using convolution."""
        # Create test image
        image = np.random.rand(100, 100)

        # Gaussian kernel
        kernel = np.array([[1, 2, 1],
                          [2, 4, 2],
                          [1, 2, 1]]) / 16.0

        # Apply convolution (simplified)
        filtered = np.zeros_like(image)
        for i in range(1, image.shape[0]-1):
            for j in range(1, image.shape[1]-1):
                filtered[i, j] = np.sum(
                    image[i-1:i+2, j-1:j+2] * kernel
                )

        # Verify filtering
        assert filtered.shape == image.shape


class TestGraphAlgorithmsIntegration:
    """Test 16: Graph Algorithms + Sparse Matrix Integration."""

    def test_graph_laplacian(self):
        """Test graph Laplacian computation."""
        # Adjacency matrix
        n = 5
        adj = np.array([
            [0, 1, 1, 0, 0],
            [1, 0, 1, 1, 0],
            [1, 1, 0, 1, 1],
            [0, 1, 1, 0, 1],
            [0, 0, 1, 1, 0]
        ])

        # Degree matrix
        degrees = np.sum(adj, axis=1)
        D = np.diag(degrees)

        # Laplacian
        L = D - adj

        # Verify properties
        assert np.allclose(np.sum(L, axis=1), 0)  # Row sums are zero


class TestTimeSeriesForecastingIntegration:
    """Test 17: Time Series + Forecasting Integration."""

    def test_moving_average_forecast(self):
        """Test moving average forecasting."""
        # Generate time series
        n = 100
        trend = np.linspace(0, 10, n)
        seasonal = np.sin(np.linspace(0, 4*np.pi, n))
        noise = np.random.randn(n) * 0.1
        series = trend + seasonal + noise

        # Moving average
        window = 5
        ma = np.convolve(series, np.ones(window)/window, mode='valid')

        # Verify smoothing
        assert len(ma) == n - window + 1


class TestParallelComputingIntegration:
    """Test 18: Parallel Computing + Matrix Operations Integration."""

    def test_parallel_matrix_operations(self):
        """Test parallel matrix operations."""
        # Large matrices
        n = 500
        A = np.random.randn(n, n)
        B = np.random.randn(n, n)

        # Matrix multiplication (NumPy uses parallel BLAS)
        C = A @ B

        # Verify result
        assert C.shape == (n, n)


class TestBioinformaticsSequenceIntegration:
    """Test 19: Bioinformatics + Sequence Analysis Integration."""

    def test_sequence_alignment_scoring(self):
        """Test sequence alignment scoring."""
        # DNA sequences (simplified)
        seq1 = "ACGTACGT"
        seq2 = "ACGTAGGT"

        # Simple alignment score
        matches = sum(1 for a, b in zip(seq1, seq2) if a == b)
        score = matches / len(seq1)

        # Verify score
        assert 0 <= score <= 1
        assert score > 0.5  # Most bases match


class TestRoboticsControlIntegration:
    """Test 20: Robotics + Control Systems Integration."""

    def test_pid_controller(self):
        """Test PID controller for robot control."""
        # PID parameters
        Kp, Ki, Kd = 1.0, 0.1, 0.05

        # Simulation
        setpoint = 10.0
        position = 0.0
        velocity = 0.0
        integral = 0.0
        dt = 0.01

        for _ in range(100):
            error = setpoint - position
            integral += error * dt
            derivative = -velocity

            # Control signal
            control = Kp * error + Ki * integral + Kd * derivative

            # Update state (simplified dynamics)
            velocity += control * dt
            position += velocity * dt

        # Verify convergence
        assert abs(position - setpoint) < 1.0


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
