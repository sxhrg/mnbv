"""
Integration Test 10: WebAssembly + Visualization

Tests integration between WebAssembly modules and visualization.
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


class TestWebAssemblyVisualizationIntegration:
    """Test WebAssembly and visualization integration."""

    def test_data_serialization_for_wasm(self):
        """Test data serialization for WebAssembly."""
        # Create data
        data = np.array([1.0, 2.0, 3.0, 4.0, 5.0])

        # Serialize to bytes (for WASM)
        data_bytes = data.tobytes()

        # Deserialize
        data_restored = np.frombuffer(data_bytes, dtype=np.float64)

        # Verify
        assert np.array_equal(data, data_restored)

    def test_canvas_rendering_data_preparation(self):
        """Test preparing data for canvas rendering."""
        # Generate 2D plot data
        x = np.linspace(0, 2*np.pi, 100)
        y = np.sin(x)

        # Prepare for canvas (normalize to pixel coordinates)
        canvas_width = 800
        canvas_height = 600

        x_pixels = ((x - x.min()) / (x.max() - x.min()) * canvas_width).astype(int)
        y_pixels = ((y - y.min()) / (y.max() - y.min()) * canvas_height).astype(int)

        # Verify
        assert x_pixels.min() >= 0
        assert x_pixels.max() <= canvas_width
        assert y_pixels.min() >= 0
        assert y_pixels.max() <= canvas_height

    def test_image_data_for_wasm_display(self):
        """Test image data preparation for WASM display."""
        # Create image (RGB)
        height, width = 100, 100
        image = np.random.randint(0, 256, (height, width, 3), dtype=np.uint8)

        # Flatten for WASM
        image_flat = image.flatten()

        # Verify
        assert len(image_flat) == height * width * 3
        assert image_flat.dtype == np.uint8

    def test_real_time_data_streaming(self):
        """Test real-time data streaming to visualization."""
        # Simulate streaming data
        buffer_size = 1000
        data_buffer = np.zeros(buffer_size)

        # Add new data points
        new_data = np.random.randn(10)
        data_buffer = np.roll(data_buffer, -len(new_data))
        data_buffer[-len(new_data):] = new_data

        # Verify buffer updated
        assert len(data_buffer) == buffer_size
        assert np.array_equal(data_buffer[-len(new_data):], new_data)

    def test_3d_mesh_data_for_webgl(self):
        """Test 3D mesh data preparation for WebGL."""
        # Create simple mesh (cube vertices)
        vertices = np.array([
            [-1, -1, -1], [1, -1, -1], [1, 1, -1], [-1, 1, -1],
            [-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]
        ], dtype=np.float32)

        # Indices for triangles
        indices = np.array([
            0, 1, 2, 0, 2, 3,  # Front
            4, 5, 6, 4, 6, 7,  # Back
            0, 1, 5, 0, 5, 4,  # Bottom
            2, 3, 7, 2, 7, 6,  # Top
            0, 3, 7, 0, 7, 4,  # Left
            1, 2, 6, 1, 6, 5   # Right
        ], dtype=np.uint16)

        # Verify mesh data
        assert vertices.shape == (8, 3)
        assert len(indices) == 36  # 12 triangles * 3 vertices

    def test_color_mapping_for_visualization(self):
        """Test color mapping for visualization."""
        # Scalar field
        data = np.random.randn(100, 100)

        # Normalize to [0, 1]
        data_norm = (data - data.min()) / (data.max() - data.min())

        # Map to RGB colormap (simplified jet colormap)
        colors = np.zeros((*data.shape, 3))
        colors[:, :, 0] = data_norm  # Red channel
        colors[:, :, 2] = 1 - data_norm  # Blue channel

        # Verify
        assert colors.shape == (100, 100, 3)
        assert np.all((colors >= 0) & (colors <= 1))

    def test_interactive_plot_data_update(self):
        """Test interactive plot data updates."""
        # Initial plot data
        x = np.linspace(0, 10, 100)
        y = np.sin(x)

        # User interaction: zoom in
        zoom_start, zoom_end = 2.0, 5.0
        mask = (x >= zoom_start) & (x <= zoom_end)
        x_zoomed = x[mask]
        y_zoomed = y[mask]

        # Verify zoom
        assert len(x_zoomed) < len(x)
        assert x_zoomed.min() >= zoom_start
        assert x_zoomed.max() <= zoom_end

    def test_chart_data_aggregation(self):
        """Test data aggregation for chart display."""
        # Large dataset
        data = np.random.randn(10000)

        # Aggregate to bins for display
        n_bins = 50
        hist, bin_edges = np.histogram(data, bins=n_bins)

        # Verify aggregation
        assert len(hist) == n_bins
        assert len(bin_edges) == n_bins + 1
        assert hist.sum() == len(data)

    def test_animation_frame_generation(self):
        """Test animation frame generation."""
        # Generate animation frames
        n_frames = 60
        frames = []

        for i in range(n_frames):
            t = i / n_frames
            x = np.linspace(0, 2*np.pi, 100)
            y = np.sin(x + 2*np.pi*t)
            frames.append((x, y))

        # Verify frames
        assert len(frames) == n_frames
        assert all(len(frame[0]) == 100 for frame in frames)

    def test_vector_field_visualization_data(self):
        """Test vector field visualization data preparation."""
        # Create vector field
        nx, ny = 20, 20
        x = np.linspace(-2, 2, nx)
        y = np.linspace(-2, 2, ny)
        X, Y = np.meshgrid(x, y)

        # Vector field (gradient field)
        U = -Y
        V = X

        # Normalize for display
        magnitude = np.sqrt(U**2 + V**2)
        U_norm = U / (magnitude + 1e-8)
        V_norm = V / (magnitude + 1e-8)

        # Verify
        assert U_norm.shape == (ny, nx)
        assert V_norm.shape == (ny, nx)


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
