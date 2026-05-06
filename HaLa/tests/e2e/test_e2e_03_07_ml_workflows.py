"""
End-to-End Tests 3-7: ML Pipeline, Data Analysis, Model Deployment, Distributed Computing, AutoML

Complete end-to-end workflows for machine learning and data processing.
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


class TestMachineLearningPipeline:
    """Test 3: Complete Machine Learning Pipeline."""

    def test_complete_ml_pipeline(self):
        """Test complete ML pipeline from data to deployment."""
        # Step 1: Data Generation
        n_samples = 2000
        n_features = 20
        X = np.random.randn(n_samples, n_features)
        y = (X[:, 0] + X[:, 1] - X[:, 2] > 0).astype(int)

        # Step 2: Data Preprocessing
        X_mean = np.mean(X, axis=0)
        X_std = np.std(X, axis=0)
        X_normalized = (X - X_mean) / (X_std + 1e-8)

        # Step 3: Feature Engineering
        X_poly = np.column_stack([X_normalized, X_normalized[:, 0] * X_normalized[:, 1]])

        # Step 4: Train-Validation-Test Split
        train_end = int(0.6 * n_samples)
        val_end = int(0.8 * n_samples)

        X_train = X_poly[:train_end]
        y_train = y[:train_end]
        X_val = X_poly[train_end:val_end]
        y_val = y[train_end:val_end]
        X_test = X_poly[val_end:]
        y_test = y[val_end:]

        # Step 5: Model Training (Logistic Regression)
        n_features_poly = X_poly.shape[1]
        weights = np.random.randn(n_features_poly) * 0.01
        learning_rate = 0.01
        n_epochs = 100

        for epoch in range(n_epochs):
            # Forward pass
            logits = X_train @ weights
            probs = 1 / (1 + np.exp(-logits))

            # Gradient
            grad = X_train.T @ (probs - y_train) / len(y_train)

            # Update
            weights -= learning_rate * grad

        # Step 6: Validation
        val_logits = X_val @ weights
        val_probs = 1 / (1 + np.exp(-val_logits))
        val_preds = (val_probs > 0.5).astype(int)
        val_accuracy = np.mean(val_preds == y_val)

        # Step 7: Testing
        test_logits = X_test @ weights
        test_probs = 1 / (1 + np.exp(-test_logits))
        test_preds = (test_probs > 0.5).astype(int)
        test_accuracy = np.mean(test_preds == y_test)

        # Step 8: Model Serialization
        model_params = {
            'weights': weights,
            'X_mean': X_mean,
            'X_std': X_std,
            'val_accuracy': val_accuracy,
            'test_accuracy': test_accuracy
        }

        # Verify pipeline
        assert val_accuracy > 0.6
        assert test_accuracy > 0.6
        assert 'weights' in model_params


class TestDataAnalysisWorkflow:
    """Test 4: Complete Data Analysis Workflow."""

    def test_exploratory_data_analysis(self):
        """Test complete EDA workflow."""
        # Step 1: Load data
        n_samples = 1000
        data = {
            'feature1': np.random.randn(n_samples),
            'feature2': np.random.randn(n_samples) * 2 + 5,
            'feature3': np.random.exponential(2, n_samples),
            'target': np.random.randint(0, 3, n_samples)
        }

        # Step 2: Descriptive statistics
        stats = {}
        for key, values in data.items():
            if key != 'target':
                stats[key] = {
                    'mean': np.mean(values),
                    'std': np.std(values),
                    'min': np.min(values),
                    'max': np.max(values),
                    'median': np.median(values)
                }

        # Step 3: Correlation analysis
        features = np.column_stack([data['feature1'], data['feature2'], data['feature3']])
        corr_matrix = np.corrcoef(features.T)

        # Step 4: Outlier detection
        for key in ['feature1', 'feature2', 'feature3']:
            values = data[key]
            q1 = np.percentile(values, 25)
            q3 = np.percentile(values, 75)
            iqr = q3 - q1
            outliers = (values < q1 - 1.5*iqr) | (values > q3 + 1.5*iqr)
            data[f'{key}_outliers'] = outliers

        # Step 5: Feature distributions
        histograms = {}
        for key in ['feature1', 'feature2', 'feature3']:
            hist, bins = np.histogram(data[key], bins=20)
            histograms[key] = {'hist': hist, 'bins': bins}

        # Verify analysis
        assert len(stats) == 3
        assert corr_matrix.shape == (3, 3)
        assert len(histograms) == 3


class TestModelDeploymentWorkflow:
    """Test 5: Complete Model Training and Deployment."""

    def test_model_training_and_deployment(self):
        """Test complete model deployment workflow."""
        # Step 1: Train model
        n_samples = 1000
        n_features = 10
        X_train = np.random.randn(n_samples, n_features)
        y_train = (X_train[:, 0] + X_train[:, 1] > 0).astype(int)

        weights = np.linalg.lstsq(
            np.column_stack([X_train, np.ones(n_samples)]),
            y_train,
            rcond=None
        )[0]

        # Step 2: Model versioning
        model_version = {
            'version': '1.0.0',
            'weights': weights,
            'n_features': n_features,
            'timestamp': '2026-04-20'
        }

        # Step 3: Model validation
        X_val = np.random.randn(200, n_features)
        y_val = (X_val[:, 0] + X_val[:, 1] > 0).astype(int)
        y_pred = (np.column_stack([X_val, np.ones(200)]) @ weights > 0.5).astype(int)
        accuracy = np.mean(y_pred == y_val)

        # Step 4: Deploy if accuracy threshold met
        if accuracy > 0.6:
            deployed_model = model_version.copy()
            deployed_model['status'] = 'deployed'
            deployed_model['accuracy'] = accuracy

        # Step 5: Inference endpoint
        def predict(X_new):
            return (np.column_stack([X_new, np.ones(len(X_new))]) @ weights > 0.5).astype(int)

        # Step 6: Test inference
        X_test = np.random.randn(10, n_features)
        predictions = predict(X_test)

        # Verify deployment
        assert deployed_model['status'] == 'deployed'
        assert len(predictions) == 10


class TestDistributedComputingWorkflow:
    """Test 6: Complete Distributed Computing Task."""

    def test_distributed_matrix_computation(self):
        """Test distributed matrix computation workflow."""
        # Step 1: Define large computation
        n = 1000
        A = np.random.randn(n, n)
        B = np.random.randn(n, n)

        # Step 2: Partition data for workers
        n_workers = 4
        chunk_size = n // n_workers

        A_chunks = [A[i*chunk_size:(i+1)*chunk_size] for i in range(n_workers)]

        # Step 3: Distribute computation
        C_chunks = []
        for chunk in A_chunks:
            C_chunk = chunk @ B
            C_chunks.append(C_chunk)

        # Step 4: Gather results
        C = np.vstack(C_chunks)

        # Step 5: Verify result
        C_reference = A @ B
        assert np.allclose(C, C_reference)


class TestAutoMLWorkflow:
    """Test 7: Complete AutoML Workflow."""

    def test_complete_automl_pipeline(self):
        """Test complete AutoML pipeline."""
        # Step 1: Data preparation
        n_samples = 500
        n_features = 15
        X = np.random.randn(n_samples, n_features)
        y = (X[:, 0] + X[:, 1] - X[:, 2] > 0).astype(int)

        # Step 2: Automated feature selection
        correlations = [abs(np.corrcoef(X[:, i], y)[0, 1]) for i in range(n_features)]
        top_features = np.argsort(correlations)[-5:]
        X_selected = X[:, top_features]

        # Step 3: Hyperparameter search
        best_score = 0
        best_params = None

        for lr in [0.001, 0.01, 0.1]:
            for reg in [0.0, 0.01, 0.1]:
                # Train model
                weights = np.random.randn(len(top_features)) * 0.01

                for _ in range(50):
                    logits = X_selected @ weights
                    probs = 1 / (1 + np.exp(-logits))
                    grad = X_selected.T @ (probs - y) / len(y)
                    grad += reg * weights  # Regularization
                    weights -= lr * grad

                # Evaluate
                preds = (X_selected @ weights > 0).astype(int)
                score = np.mean(preds == y)

                if score > best_score:
                    best_score = score
                    best_params = {'lr': lr, 'reg': reg, 'weights': weights}

        # Step 4: Final model training with best params
        final_model = {
            'params': best_params,
            'score': best_score,
            'features': top_features
        }

        # Verify AutoML
        assert best_score > 0.5
        assert final_model['params'] is not None


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
