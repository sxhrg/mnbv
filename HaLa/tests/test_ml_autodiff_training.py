import numpy as np
import pytest

import hala.ml as ml


def test_linear_reg_fit_accepts_epochs_alias_in_config_mapping():
    X = np.array([[1.0], [2.0], [3.0], [4.0]], dtype=float)
    y = np.array([2.0, 4.0, 6.0, 8.0], dtype=float)

    result = ml.hala_ml_autodiff_linear_reg_fit(
        X,
        y,
        backend="python",
        config={"epochs": 30, "learning_rate": 0.05},
    )

    assert 0 < result.report.epochs_completed <= 30
    assert result.report.final_loss < result.report.initial_loss
    assert result.score(X, y) > 0.99


def test_binary_logistic_reg_fit_accepts_max_iter_alias_in_config_mapping():
    X = np.array([[-2.0], [-1.0], [1.0], [2.0]], dtype=float)
    y = np.array([0, 0, 1, 1], dtype=int)

    result = ml.hala_ml_autodiff_binary_logistic_reg_fit(
        X,
        y,
        backend="python",
        config={"max_iter": 40, "learning_rate": 0.2},
    )

    assert 0 < result.report.epochs_completed <= 40
    assert result.report.final_loss < result.report.initial_loss
    assert result.score(X, y) == 1.0


def test_multiclass_logistic_reg_fit_accepts_random_state_alias_in_config_mapping():
    X = np.array(
        [
            [2.0, 0.0],
            [0.0, 2.0],
            [-2.0, 0.0],
            [1.8, 0.2],
            [0.2, 1.8],
            [-1.8, -0.2],
        ],
        dtype=float,
    )
    y = np.array([0, 1, 2, 0, 1, 2], dtype=int)
    config = {
        "max_iter": 60,
        "learning_rate": 0.1,
        "random_state": 5,
        "batch_size": 2,
    }

    result_a = ml.hala_ml_autodiff_multiclass_logistic_reg_fit(
        X,
        y,
        3,
        backend="python",
        config=config,
    )
    result_b = ml.hala_ml_autodiff_multiclass_logistic_reg_fit(
        X,
        y,
        3,
        backend="python",
        config=config,
    )

    assert 0 < result_a.report.epochs_completed <= 60
    assert result_a.report.final_loss < result_a.report.initial_loss
    assert result_a.score(X, y) == 1.0
    np.testing.assert_allclose(result_a.coef_, result_b.coef_)
    np.testing.assert_allclose(result_a.intercept_, result_b.intercept_)


def test_linear_reg_fit_rejects_conflicting_iteration_aliases():
    X = np.array([[1.0], [2.0]], dtype=float)
    y = np.array([2.0, 4.0], dtype=float)

    with pytest.raises(TypeError, match="conflicting values"):
        ml.hala_ml_autodiff_linear_reg_fit(
            X,
            y,
            backend="python",
            config={"epochs": 10, "max_iterations": 20},
        )
