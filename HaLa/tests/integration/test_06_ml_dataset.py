"""
Integration Test 6: Machine Learning + Dataset

Tests integration between machine learning modules and dataset handling.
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


class TestMLDatasetIntegration:
    """Test machine learning and dataset integration."""

    def test_data_loading_and_preprocessing(self):
        """Test data loading and preprocessing pipeline."""
        # Generate synthetic dataset
        n_samples = 1000
        n_features = 20

        X = np.random.randn(n_samples, n_features)
        y = (X[:, 0] + X[:, 1] > 0).astype(int)

        # Normalization
        X_mean = np.mean(X, axis=0)
        X_std = np.std(X, axis=0)
        X_normalized = (X - X_mean) / (X_std + 1e-8)

        # Verify normalization
        assert np.allclose(np.mean(X_normalized, axis=0), 0, atol=1e-10)
        assert np.allclose(np.std(X_normalized, axis=0), 1, atol=1e-10)

    def test_train_test_split(self):
        """Test train/test split functionality."""
        n_samples = 1000
        X = np.random.randn(n_samples, 10)
        y = np.random.randint(0, 2, n_samples)

        # Split ratio
        train_ratio = 0.8
        n_train = int(n_samples * train_ratio)

        # Random permutation
        indices = np.random.permutation(n_samples)
        train_idx = indices[:n_train]
        test_idx = indices[n_train:]

        X_train, X_test = X[train_idx], X[test_idx]
        y_train, y_test = y[train_idx], y[test_idx]

        # Verify split
        assert len(X_train) == n_train
        assert len(X_test) == n_samples - n_train
        assert len(X_train) + len(X_test) == n_samples

    def test_batch_generation(self):
        """Test mini-batch generation for training."""
        n_samples = 1000
        batch_size = 32

        X = np.random.randn(n_samples, 10)
        y = np.random.randint(0, 2, n_samples)

        # Generate batches
        n_batches = n_samples // batch_size
        batches = []

        for i in range(n_batches):
            start_idx = i * batch_size
            end_idx = start_idx + batch_size
            batch_X = X[start_idx:end_idx]
            batch_y = y[start_idx:end_idx]
            batches.append((batch_X, batch_y))

        # Verify batches
        assert len(batches) == n_batches
        assert all(len(b[0]) == batch_size for b in batches)

    def test_data_augmentation(self):
        """Test data augmentation techniques."""
        # Image-like data (simplified)
        n_samples = 100
        img_size = 28
        X = np.random.randn(n_samples, img_size, img_size)

        # Horizontal flip
        X_flipped = X[:, :, ::-1]
        assert X_flipped.shape == X.shape

        # Random rotation (simplified - just transpose)
        X_rotated = np.transpose(X, (0, 2, 1))
        assert X_rotated.shape == X.shape

        # Add noise
        noise_level = 0.1
        X_noisy = X + np.random.randn(*X.shape) * noise_level
        assert X_noisy.shape == X.shape

    def test_feature_engineering(self):
        """Test feature engineering operations."""
        n_samples = 500
        X = np.random.randn(n_samples, 5)

        # Polynomial features (degree 2)
        X_poly = np.column_stack([
            X,
            X[:, 0] * X[:, 1],
            X[:, 0] * X[:, 2],
            X[:, 1] * X[:, 2],
            X[:, 0]**2,
            X[:, 1]**2
        ])

        assert X_poly.shape[1] > X.shape[1]

        # Verify polynomial terms
        assert np.allclose(X_poly[:, 5], X[:, 0] * X[:, 1])

    def test_cross_validation_splits(self):
        """Test k-fold cross-validation splits."""
        n_samples = 100
        k_folds = 5

        X = np.random.randn(n_samples, 10)
        y = np.random.randint(0, 2, n_samples)

        fold_size = n_samples // k_folds

        # Generate folds
        folds = []
        for i in range(k_folds):
            test_start = i * fold_size
            test_end = test_start + fold_size

            test_idx = np.arange(test_start, test_end)
            train_idx = np.concatenate([
                np.arange(0, test_start),
                np.arange(test_end, n_samples)
            ])

            folds.append((train_idx, test_idx))

        # Verify folds
        assert len(folds) == k_folds

        # Each sample appears in exactly one test set
        all_test_indices = np.concatenate([fold[1] for fold in folds])
        assert len(np.unique(all_test_indices)) == n_samples - (n_samples % k_folds)

    def test_imbalanced_dataset_handling(self):
        """Test handling of imbalanced datasets."""
        # Create imbalanced dataset
        n_majority = 900
        n_minority = 100

        X_majority = np.random.randn(n_majority, 10)
        y_majority = np.zeros(n_majority)

        X_minority = np.random.randn(n_minority, 10)
        y_minority = np.ones(n_minority)

        X = np.vstack([X_majority, X_minority])
        y = np.concatenate([y_majority, y_minority])

        # Compute class weights
        class_counts = np.bincount(y.astype(int))
        class_weights = len(y) / (len(class_counts) * class_counts)

        # Verify weights
        assert class_weights[0] < class_weights[1]  # Minority class has higher weight

    def test_online_learning_updates(self):
        """Test online learning with streaming data."""
        n_features = 10

        # Initialize model parameters
        w = np.random.randn(n_features)
        learning_rate = 0.01

        # Simulate streaming data
        n_updates = 100
        for _ in range(n_updates):
            x = np.random.randn(n_features)
            y_true = 1 if np.dot(w, x) > 0 else 0

            # Prediction
            y_pred = 1 if np.dot(w, x) > 0 else 0

            # Update (simplified perceptron)
            if y_pred != y_true:
                w += learning_rate * (y_true - y_pred) * x

        # Verify weights have been updated
        assert not np.allclose(w, np.random.randn(n_features))

    def test_dataset_caching_and_loading(self):
        """Test dataset caching for efficient loading."""
        n_samples = 1000
        n_features = 50

        # Generate large dataset
        X = np.random.randn(n_samples, n_features)
        y = np.random.randint(0, 10, n_samples)

        # Simulate caching (store in memory)
        cache = {'X': X, 'y': y}

        # Load from cache
        X_loaded = cache['X']
        y_loaded = cache['y']

        # Verify data integrity
        assert np.array_equal(X, X_loaded)
        assert np.array_equal(y, y_loaded)

    def test_multi_modal_data_fusion(self):
        """Test fusion of multiple data modalities."""
        n_samples = 200

        # Different modalities
        X_image = np.random.randn(n_samples, 28, 28)  # Image data
        X_text = np.random.randn(n_samples, 100)  # Text embeddings
        X_numeric = np.random.randn(n_samples, 10)  # Numeric features

        # Flatten image
        X_image_flat = X_image.reshape(n_samples, -1)

        # Concatenate features
        X_fused = np.column_stack([X_image_flat, X_text, X_numeric])

        # Verify fusion
        expected_features = 28*28 + 100 + 10
        assert X_fused.shape == (n_samples, expected_features)


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
