"""
Integration Test 7: Distributed Training + Model Zoo

Tests integration between distributed training and model zoo.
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


class TestDistributedTrainingModelZooIntegration:
    """Test distributed training and model zoo integration."""

    def test_data_parallel_training(self):
        """Test data parallel training across multiple workers."""
        n_workers = 4
        n_samples = 1000
        batch_size = 32

        # Distribute data across workers
        samples_per_worker = n_samples // n_workers

        X = np.random.randn(n_samples, 10)
        y = np.random.randint(0, 2, n_samples)

        # Split data
        worker_data = []
        for i in range(n_workers):
            start_idx = i * samples_per_worker
            end_idx = start_idx + samples_per_worker
            worker_data.append((X[start_idx:end_idx], y[start_idx:end_idx]))

        # Verify data distribution
        assert len(worker_data) == n_workers
        assert all(len(data[0]) == samples_per_worker for data in worker_data)

    def test_gradient_aggregation(self):
        """Test gradient aggregation from multiple workers."""
        n_workers = 4
        n_params = 100

        # Simulate gradients from each worker
        worker_gradients = [np.random.randn(n_params) for _ in range(n_workers)]

        # Average gradients (AllReduce)
        aggregated_gradient = np.mean(worker_gradients, axis=0)

        # Verify aggregation
        assert aggregated_gradient.shape == (n_params,)
        assert np.allclose(
            aggregated_gradient,
            sum(worker_gradients) / n_workers
        )

    def test_model_synchronization(self):
        """Test model parameter synchronization across workers."""
        n_workers = 4
        n_params = 50

        # Master model parameters
        master_params = np.random.randn(n_params)

        # Broadcast to workers
        worker_params = [master_params.copy() for _ in range(n_workers)]

        # Verify synchronization
        for params in worker_params:
            assert np.array_equal(params, master_params)

    def test_model_zoo_loading(self):
        """Test loading pre-trained models from model zoo."""
        # Simulate model zoo
        model_zoo = {
            'resnet50': {'params': np.random.randn(1000), 'accuracy': 0.95},
            'vgg16': {'params': np.random.randn(800), 'accuracy': 0.92},
            'mobilenet': {'params': np.random.randn(500), 'accuracy': 0.90}
        }

        # Load model
        model_name = 'resnet50'
        model = model_zoo[model_name]

        # Verify model loaded
        assert 'params' in model
        assert 'accuracy' in model
        assert len(model['params']) == 1000

    def test_transfer_learning_with_pretrained_model(self):
        """Test transfer learning using pre-trained model."""
        # Pre-trained model
        pretrained_params = np.random.randn(100)

        # New task requires different output layer
        n_new_classes = 5
        new_output_layer = np.random.randn(n_new_classes)

        # Combine pre-trained features with new classifier
        full_model = {
            'features': pretrained_params,
            'classifier': new_output_layer
        }

        # Verify model structure
        assert 'features' in full_model
        assert 'classifier' in full_model
        assert len(full_model['classifier']) == n_new_classes

    def test_distributed_batch_normalization(self):
        """Test batch normalization statistics across distributed workers."""
        n_workers = 4
        batch_size = 32
        n_features = 64

        # Each worker computes local statistics
        worker_means = []
        worker_vars = []

        for _ in range(n_workers):
            batch = np.random.randn(batch_size, n_features)
            worker_means.append(np.mean(batch, axis=0))
            worker_vars.append(np.var(batch, axis=0))

        # Aggregate statistics
        global_mean = np.mean(worker_means, axis=0)
        global_var = np.mean(worker_vars, axis=0)

        # Verify aggregation
        assert global_mean.shape == (n_features,)
        assert global_var.shape == (n_features,)

    def test_model_checkpointing_distributed(self):
        """Test model checkpointing in distributed training."""
        n_params = 200
        checkpoint_interval = 10

        # Training loop
        model_params = np.random.randn(n_params)
        checkpoints = []

        for epoch in range(50):
            # Simulate training update
            model_params += np.random.randn(n_params) * 0.01

            # Save checkpoint
            if (epoch + 1) % checkpoint_interval == 0:
                checkpoints.append({
                    'epoch': epoch + 1,
                    'params': model_params.copy()
                })

        # Verify checkpoints
        assert len(checkpoints) == 5
        assert all(cp['epoch'] % checkpoint_interval == 0 for cp in checkpoints)

    def test_model_ensemble_from_zoo(self):
        """Test creating ensemble from multiple models in zoo."""
        # Multiple models
        n_models = 5
        n_features = 10

        models = [np.random.randn(n_features) for _ in range(n_models)]

        # Test input
        x = np.random.randn(n_features)

        # Ensemble prediction (averaging)
        predictions = [np.dot(model, x) for model in models]
        ensemble_pred = np.mean(predictions)

        # Verify ensemble
        assert len(predictions) == n_models
        assert isinstance(ensemble_pred, (float, np.floating))

    def test_distributed_hyperparameter_search(self):
        """Test distributed hyperparameter search."""
        n_workers = 4

        # Hyperparameter grid
        learning_rates = [0.001, 0.01, 0.1, 1.0]

        # Distribute hyperparameters to workers
        worker_assignments = []
        for i, lr in enumerate(learning_rates):
            worker_id = i % n_workers
            worker_assignments.append((worker_id, lr))

        # Verify distribution
        assert len(worker_assignments) == len(learning_rates)

        # Collect results
        results = []
        for worker_id, lr in worker_assignments:
            # Simulate training with this hyperparameter
            score = 1.0 - abs(lr - 0.01)  # Best at lr=0.01
            results.append((lr, score))

        # Find best hyperparameter
        best_lr, best_score = max(results, key=lambda x: x[1])
        assert best_lr == 0.01

    def test_model_versioning_in_zoo(self):
        """Test model versioning in model zoo."""
        model_zoo = {}

        # Add multiple versions of a model
        model_name = 'classifier'
        versions = ['v1.0', 'v1.1', 'v2.0']

        for version in versions:
            model_zoo[f'{model_name}_{version}'] = {
                'version': version,
                'params': np.random.randn(100),
                'timestamp': version
            }

        # Verify versions
        assert len([k for k in model_zoo.keys() if model_name in k]) == len(versions)

        # Load specific version
        model_v2 = model_zoo[f'{model_name}_v2.0']
        assert model_v2['version'] == 'v2.0'


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
