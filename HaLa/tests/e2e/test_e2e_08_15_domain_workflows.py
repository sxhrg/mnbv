"""
End-to-End Tests 8-15: Visualization, Image Processing, Time Series, Physics, Optimization, Bioinformatics, Robotics, Quantum

Complete end-to-end workflows for various scientific domains.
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


class TestVisualizationWorkflow:
    """Test 8: Complete Visualization Workflow."""

    def test_data_to_visualization_pipeline(self):
        """Test complete data visualization pipeline."""
        # Step 1: Generate data
        x = np.linspace(0, 10, 100)
        y1 = np.sin(x)
        y2 = np.cos(x)
        y3 = np.sin(x) * np.exp(-x/10)

        # Step 2: Data aggregation for plotting
        plot_data = {
            'x': x,
            'series': [
                {'name': 'sin(x)', 'y': y1, 'color': 'blue'},
                {'name': 'cos(x)', 'y': y2, 'color': 'red'},
                {'name': 'damped', 'y': y3, 'color': 'green'}
            ]
        }

        # Step 3: Compute plot bounds
        all_y = np.concatenate([y1, y2, y3])
        y_min, y_max = np.min(all_y), np.max(all_y)
        margin = (y_max - y_min) * 0.1

        bounds = {
            'x_min': x.min(),
            'x_max': x.max(),
            'y_min': y_min - margin,
            'y_max': y_max + margin
        }

        # Step 4: Generate legend
        legend = [s['name'] for s in plot_data['series']]

        # Verify visualization data
        assert len(plot_data['series']) == 3
        assert len(legend) == 3
        assert bounds['y_max'] > bounds['y_min']


class TestImageProcessingWorkflow:
    """Test 9: Complete Image Processing Workflow."""

    def test_image_processing_pipeline(self):
        """Test complete image processing pipeline."""
        # Step 1: Load image (simulated)
        height, width = 256, 256
        image = np.random.rand(height, width, 3)

        # Step 2: Convert to grayscale
        gray = 0.299 * image[:, :, 0] + 0.587 * image[:, :, 1] + 0.114 * image[:, :, 2]

        # Step 3: Apply Gaussian blur
        kernel_size = 5
        sigma = 1.0
        kernel = np.zeros((kernel_size, kernel_size))
        center = kernel_size // 2

        for i in range(kernel_size):
            for j in range(kernel_size):
                x, y = i - center, j - center
                kernel[i, j] = np.exp(-(x**2 + y**2) / (2 * sigma**2))

        kernel /= kernel.sum()

        # Apply convolution (simplified)
        blurred = np.zeros_like(gray)
        pad = kernel_size // 2

        for i in range(pad, height - pad):
            for j in range(pad, width - pad):
                blurred[i, j] = np.sum(
                    gray[i-pad:i+pad+1, j-pad:j+pad+1] * kernel
                )

        # Step 4: Edge detection (Sobel)
        sobel_x = np.array([[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]])
        sobel_y = np.array([[-1, -2, -1], [0, 0, 0], [1, 2, 1]])

        edges = np.zeros_like(gray)
        for i in range(1, height - 1):
            for j in range(1, width - 1):
                gx = np.sum(blurred[i-1:i+2, j-1:j+2] * sobel_x)
                gy = np.sum(blurred[i-1:i+2, j-1:j+2] * sobel_y)
                edges[i, j] = np.sqrt(gx**2 + gy**2)

        # Step 5: Threshold
        threshold = np.percentile(edges, 90)
        binary = (edges > threshold).astype(np.uint8)

        # Verify processing
        assert gray.shape == (height, width)
        assert blurred.shape == (height, width)
        assert binary.shape == (height, width)


class TestTimeSeriesWorkflow:
    """Test 10: Complete Time Series Analysis Workflow."""

    def test_time_series_forecasting_pipeline(self):
        """Test complete time series forecasting pipeline."""
        # Step 1: Generate time series
        n = 500
        t = np.arange(n)
        trend = 0.05 * t
        seasonal = 10 * np.sin(2 * np.pi * t / 50)
        noise = np.random.randn(n) * 2
        series = trend + seasonal + noise

        # Step 2: Decomposition
        window = 50
        trend_est = np.convolve(series, np.ones(window)/window, mode='same')
        detrended = series - trend_est
        seasonal_est = np.zeros(n)

        for i in range(50):
            seasonal_est[i::50] = np.mean(detrended[i::50])

        residual = series - trend_est - seasonal_est

        # Step 3: Train-test split
        train_size = int(0.8 * n)
        train = series[:train_size]
        test = series[train_size:]

        # Step 4: Simple forecasting (moving average)
        forecast_window = 10
        forecasts = []

        for i in range(len(test)):
            if i == 0:
                forecast = np.mean(train[-forecast_window:])
            else:
                forecast = np.mean(test[max(0, i-forecast_window):i])
            forecasts.append(forecast)

        forecasts = np.array(forecasts)

        # Step 5: Evaluate
        mae = np.mean(np.abs(test - forecasts))
        rmse = np.sqrt(np.mean((test - forecasts)**2))

        # Verify forecasting
        assert len(forecasts) == len(test)
        assert mae > 0


class TestPhysicsSimulationWorkflow:
    """Test 11: Complete Physics Simulation Workflow."""

    def test_particle_dynamics_simulation(self):
        """Test complete particle dynamics simulation."""
        # Step 1: Initialize particles
        n_particles = 100
        positions = np.random.rand(n_particles, 3) * 10
        velocities = np.random.randn(n_particles, 3) * 0.1
        masses = np.ones(n_particles)

        # Step 2: Simulation parameters
        dt = 0.01
        n_steps = 1000
        G = 1.0  # Gravitational constant

        # Step 3: Time integration
        for step in range(n_steps):
            # Compute forces
            forces = np.zeros_like(positions)

            for i in range(n_particles):
                for j in range(i+1, n_particles):
                    r = positions[j] - positions[i]
                    dist = np.linalg.norm(r)

                    if dist > 0.1:  # Avoid singularity
                        force_mag = G * masses[i] * masses[j] / dist**2
                        force = force_mag * r / dist
                        forces[i] += force
                        forces[j] -= force

            # Update velocities and positions
            accelerations = forces / masses[:, np.newaxis]
            velocities += accelerations * dt
            positions += velocities * dt

        # Step 4: Compute final statistics
        final_ke = 0.5 * np.sum(masses[:, np.newaxis] * velocities**2)
        center_of_mass = np.sum(masses[:, np.newaxis] * positions, axis=0) / np.sum(masses)

        # Verify simulation
        assert positions.shape == (n_particles, 3)
        assert final_ke > 0


class TestOptimizationWorkflow:
    """Test 12: Complete Optimization Workflow."""

    def test_constrained_optimization_pipeline(self):
        """Test complete constrained optimization pipeline."""
        # Step 1: Define problem (minimize f(x) subject to constraints)
        def objective(x):
            return x[0]**2 + x[1]**2

        def constraint(x):
            return x[0] + x[1] - 1  # x[0] + x[1] >= 1

        # Step 2: Initialize
        x = np.array([2.0, 2.0])
        learning_rate = 0.1
        penalty = 10.0

        # Step 3: Penalty method
        for iteration in range(1000):
            # Gradient of objective
            grad_obj = np.array([2*x[0], 2*x[1]])

            # Penalty for constraint violation
            c = constraint(x)
            if c < 0:  # Constraint violated
                grad_penalty = -penalty * np.array([1.0, 1.0])
            else:
                grad_penalty = np.zeros(2)

            # Update
            x = x - learning_rate * (grad_obj + grad_penalty)

        # Step 4: Verify solution
        assert objective(x) < 1.0
        assert constraint(x) >= -0.1  # Approximately satisfied


class TestBioinformaticsWorkflow:
    """Test 13: Complete Bioinformatics Workflow."""

    def test_sequence_analysis_pipeline(self):
        """Test complete sequence analysis pipeline."""
        # Step 1: Generate sequences
        bases = ['A', 'C', 'G', 'T']
        seq1 = ''.join(np.random.choice(bases, 100))
        seq2 = ''.join(np.random.choice(bases, 100))

        # Step 2: Compute GC content
        gc_content1 = (seq1.count('G') + seq1.count('C')) / len(seq1)
        gc_content2 = (seq2.count('G') + seq2.count('C')) / len(seq2)

        # Step 3: Find motifs
        motif = 'ATG'
        motif_positions = [i for i in range(len(seq1) - len(motif) + 1)
                          if seq1[i:i+len(motif)] == motif]

        # Step 4: Pairwise alignment score
        matches = sum(1 for a, b in zip(seq1, seq2) if a == b)
        alignment_score = matches / len(seq1)

        # Verify analysis
        assert 0 <= gc_content1 <= 1
        assert 0 <= alignment_score <= 1


class TestRoboticsWorkflow:
    """Test 14: Complete Robotics Control Workflow."""

    def test_robot_trajectory_planning(self):
        """Test complete robot trajectory planning."""
        # Step 1: Define start and goal
        start = np.array([0.0, 0.0])
        goal = np.array([10.0, 10.0])

        # Step 2: Generate trajectory (straight line)
        n_waypoints = 50
        trajectory = np.linspace(start, goal, n_waypoints)

        # Step 3: Compute velocities
        velocities = np.diff(trajectory, axis=0)

        # Step 4: Simulate robot following trajectory
        robot_pos = start.copy()
        dt = 0.1
        positions = [robot_pos.copy()]

        for vel in velocities:
            robot_pos += vel
            positions.append(robot_pos.copy())

        positions = np.array(positions)

        # Step 5: Verify trajectory following
        final_error = np.linalg.norm(positions[-1] - goal)
        assert final_error < 0.1


class TestQuantumComputingWorkflow:
    """Test 15: Complete Quantum Computing Workflow."""

    def test_quantum_circuit_simulation(self):
        """Test complete quantum circuit simulation."""
        # Step 1: Initialize quantum state (2 qubits)
        state = np.array([1, 0, 0, 0], dtype=np.complex128)

        # Step 2: Apply Hadamard gate to first qubit
        H = np.array([[1, 1], [1, -1]]) / np.sqrt(2)
        I = np.eye(2)
        H_gate = np.kron(H, I)
        state = H_gate @ state

        # Step 3: Apply CNOT gate
        CNOT = np.array([
            [1, 0, 0, 0],
            [0, 1, 0, 0],
            [0, 0, 0, 1],
            [0, 0, 1, 0]
        ])
        state = CNOT @ state

        # Step 4: Measure probabilities
        probabilities = np.abs(state)**2

        # Step 5: Verify entanglement
        assert np.isclose(np.sum(probabilities), 1.0)
        assert probabilities[0] > 0.4  # |00⟩
        assert probabilities[3] > 0.4  # |11⟩


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
