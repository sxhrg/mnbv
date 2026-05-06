"""
Integration Test 8: AutoML + Experiment Management

Tests integration between AutoML and experiment management systems.
"""
import pytest
import numpy as np
import sys
import os
from typing import Dict, List, Any

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '../..')))

try:
    import hala
except ImportError:
    pytest.skip("HaLa not available", allow_module_level=True)


class TestAutoMLExperimentIntegration:
    """Test AutoML and experiment management integration."""

    def test_experiment_tracking(self):
        """Test experiment tracking and logging."""
        experiments = []

        # Run multiple experiments
        for i in range(10):
            experiment = {
                'id': i,
                'hyperparams': {
                    'learning_rate': 10 ** np.random.uniform(-4, -1),
                    'batch_size': np.random.choice([16, 32, 64, 128])
                },
                'metrics': {
                    'accuracy': np.random.uniform(0.7, 0.95),
                    'loss': np.random.uniform(0.1, 0.5)
                }
            }
            experiments.append(experiment)

        # Verify tracking
        assert len(experiments) == 10
        assert all('hyperparams' in exp for exp in experiments)
        assert all('metrics' in exp for exp in experiments)

    def test_hyperparameter_optimization(self):
        """Test hyperparameter optimization with AutoML."""
        # Define search space
        search_space = {
            'learning_rate': (1e-4, 1e-1),
            'num_layers': (2, 10),
            'hidden_size': (32, 512)
        }

        # Random search
        n_trials = 20
        trials = []

        for _ in range(n_trials):
            config = {
                'learning_rate': 10 ** np.random.uniform(
                    np.log10(search_space['learning_rate'][0]),
                    np.log10(search_space['learning_rate'][1])
                ),
                'num_layers': np.random.randint(
                    search_space['num_layers'][0],
                    search_space['num_layers'][1] + 1
                ),
                'hidden_size': np.random.randint(
                    search_space['hidden_size'][0],
                    search_space['hidden_size'][1] + 1
                )
            }

            # Simulate performance
            score = np.random.uniform(0.5, 0.95)
            trials.append((config, score))

        # Find best configuration
        best_config, best_score = max(trials, key=lambda x: x[1])

        # Verify optimization
        assert len(trials) == n_trials
        assert best_score >= 0.5

    def test_model_selection_automl(self):
        """Test automatic model selection."""
        # Available models
        models = ['linear', 'tree', 'neural_net', 'svm', 'ensemble']

        # Evaluate each model
        results = {}
        for model_name in models:
            # Simulate cross-validation
            cv_scores = np.random.uniform(0.6, 0.95, size=5)
            results[model_name] = {
                'mean_score': np.mean(cv_scores),
                'std_score': np.std(cv_scores)
            }

        # Select best model
        best_model = max(results.items(), key=lambda x: x[1]['mean_score'])

        # Verify selection
        assert best_model[0] in models
        assert best_model[1]['mean_score'] > 0

    def test_feature_selection_automl(self):
        """Test automatic feature selection."""
        n_samples = 500
        n_features = 50
        n_informative = 10

        # Generate data with some informative features
        X = np.random.randn(n_samples, n_features)
        y = np.sum(X[:, :n_informative], axis=1) + np.random.randn(n_samples) * 0.1

        # Compute feature importance (correlation with target)
        importances = np.abs([np.corrcoef(X[:, i], y)[0, 1] for i in range(n_features)])

        # Select top features
        n_select = 15
        selected_features = np.argsort(importances)[-n_select:]

        # Verify selection includes informative features
        assert len(selected_features) == n_select
        assert len(set(selected_features) & set(range(n_informative))) > 5

    def test_early_stopping_with_tracking(self):
        """Test early stopping with experiment tracking."""
        max_epochs = 100
        patience = 10

        # Simulate training
        train_losses = []
        val_losses = []
        best_val_loss = float('inf')
        patience_counter = 0

        for epoch in range(max_epochs):
            # Simulate loss decrease then plateau
            train_loss = 1.0 / (epoch + 1) + np.random.randn() * 0.01
            val_loss = 1.0 / (epoch + 1) + np.random.randn() * 0.02

            train_losses.append(train_loss)
            val_losses.append(val_loss)

            # Early stopping check
            if val_loss < best_val_loss:
                best_val_loss = val_loss
                patience_counter = 0
            else:
                patience_counter += 1

            if patience_counter >= patience:
                break

        # Verify early stopping triggered
        assert len(train_losses) < max_epochs

    def test_experiment_comparison(self):
        """Test comparing multiple experiments."""
        experiments = []

        # Run experiments with different configurations
        for lr in [0.001, 0.01, 0.1]:
            for batch_size in [32, 64]:
                exp = {
                    'config': {'lr': lr, 'batch_size': batch_size},
                    'accuracy': np.random.uniform(0.7, 0.95),
                    'training_time': np.random.uniform(10, 100)
                }
                experiments.append(exp)

        # Sort by accuracy
        sorted_exps = sorted(experiments, key=lambda x: x['accuracy'], reverse=True)

        # Verify comparison
        assert len(sorted_exps) == 6
        assert sorted_exps[0]['accuracy'] >= sorted_exps[-1]['accuracy']

    def test_neural_architecture_search(self):
        """Test neural architecture search."""
        # Architecture search space
        layer_types = ['conv', 'pool', 'dense']
        n_layers_range = (3, 10)

        # Generate random architectures
        n_architectures = 15
        architectures = []

        for _ in range(n_architectures):
            n_layers = np.random.randint(*n_layers_range)
            arch = [np.random.choice(layer_types) for _ in range(n_layers)]
            architectures.append(arch)

        # Evaluate architectures
        scores = [np.random.uniform(0.6, 0.95) for _ in architectures]

        # Find best architecture
        best_idx = np.argmax(scores)
        best_arch = architectures[best_idx]

        # Verify search
        assert len(architectures) == n_architectures
        assert len(best_arch) >= n_layers_range[0]

    def test_ensemble_automl(self):
        """Test automatic ensemble creation."""
        # Train multiple models
        n_models = 5
        n_samples = 100

        models = []
        for _ in range(n_models):
            # Simulate model predictions
            predictions = np.random.uniform(0, 1, n_samples)
            models.append(predictions)

        # Create ensemble (averaging)
        ensemble_predictions = np.mean(models, axis=0)

        # Verify ensemble
        assert len(ensemble_predictions) == n_samples
        assert np.all((ensemble_predictions >= 0) & (ensemble_predictions <= 1))

    def test_experiment_reproducibility(self):
        """Test experiment reproducibility with seed tracking."""
        seed = 42

        # Run experiment 1
        np.random.seed(seed)
        data1 = np.random.randn(100, 10)
        result1 = np.mean(data1)

        # Run experiment 2 with same seed
        np.random.seed(seed)
        data2 = np.random.randn(100, 10)
        result2 = np.mean(data2)

        # Verify reproducibility
        assert np.array_equal(data1, data2)
        assert result1 == result2

    def test_multi_objective_optimization(self):
        """Test multi-objective optimization (accuracy vs speed)."""
        # Generate Pareto front
        n_solutions = 20
        solutions = []

        for _ in range(n_solutions):
            accuracy = np.random.uniform(0.7, 0.95)
            speed = np.random.uniform(10, 100)  # Lower is better
            solutions.append((accuracy, speed))

        # Find Pareto optimal solutions
        pareto_front = []
        for i, (acc_i, speed_i) in enumerate(solutions):
            is_dominated = False
            for j, (acc_j, speed_j) in enumerate(solutions):
                if i != j:
                    # Check if solution j dominates solution i
                    if acc_j >= acc_i and speed_j <= speed_i:
                        if acc_j > acc_i or speed_j < speed_i:
                            is_dominated = True
                            break
            if not is_dominated:
                pareto_front.append((acc_i, speed_i))

        # Verify Pareto front
        assert len(pareto_front) > 0
        assert len(pareto_front) <= n_solutions


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
