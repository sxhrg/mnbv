"""
优化器基准测试（各种算法）
"""
import numpy as np
from typing import List, Dict, Any
import scipy.optimize as opt


class OptimBenchmark:
    """优化器基准测试"""

    def __init__(self):
        self.dimensions = [10, 50, 100]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有优化器基准测试"""
        benchmarks = []

        # 无约束优化
        benchmarks.extend(self._unconstrained_benchmarks())

        # 约束优化
        benchmarks.extend(self._constrained_benchmarks())

        # 最小二乘
        benchmarks.extend(self._least_squares_benchmarks())

        return benchmarks

    def _unconstrained_benchmarks(self) -> List[Dict[str, Any]]:
        """无约束优化基准测试"""
        benchmarks = []

        for dim in self.dimensions:
            # BFGS
            benchmarks.append({
                'name': f'Optim_BFGS_dim{dim}',
                'func': self._optimize_bfgs,
                'args': [dim],
                'category': 'Optim_Unconstrained',
                'metadata': {'dimension': dim, 'method': 'BFGS'},
            })

            # L-BFGS-B
            benchmarks.append({
                'name': f'Optim_LBFGSB_dim{dim}',
                'func': self._optimize_lbfgsb,
                'args': [dim],
                'category': 'Optim_Unconstrained',
                'metadata': {'dimension': dim, 'method': 'L-BFGS-B'},
            })

            # CG
            benchmarks.append({
                'name': f'Optim_CG_dim{dim}',
                'func': self._optimize_cg,
                'args': [dim],
                'category': 'Optim_Unconstrained',
                'metadata': {'dimension': dim, 'method': 'CG'},
            })

            # Nelder-Mead
            benchmarks.append({
                'name': f'Optim_NelderMead_dim{dim}',
                'func': self._optimize_nelder_mead,
                'args': [dim],
                'category': 'Optim_Unconstrained',
                'metadata': {'dimension': dim, 'method': 'Nelder-Mead'},
            })

        return benchmarks

    def _constrained_benchmarks(self) -> List[Dict[str, Any]]:
        """约束优化基准测试"""
        benchmarks = []

        for dim in [10, 50]:
            # SLSQP
            benchmarks.append({
                'name': f'Optim_SLSQP_dim{dim}',
                'func': self._optimize_slsqp,
                'args': [dim],
                'category': 'Optim_Constrained',
                'metadata': {'dimension': dim, 'method': 'SLSQP'},
            })

            # Trust-constr
            benchmarks.append({
                'name': f'Optim_TrustConstr_dim{dim}',
                'func': self._optimize_trust_constr,
                'args': [dim],
                'category': 'Optim_Constrained',
                'metadata': {'dimension': dim, 'method': 'trust-constr'},
            })

        return benchmarks

    def _least_squares_benchmarks(self) -> List[Dict[str, Any]]:
        """最小二乘基准测试"""
        benchmarks = []

        for dim in self.dimensions:
            # Levenberg-Marquardt
            benchmarks.append({
                'name': f'Optim_LeastSquares_dim{dim}',
                'func': self._least_squares,
                'args': [dim],
                'category': 'Optim_LeastSquares',
                'metadata': {'dimension': dim, 'method': 'lm'},
            })

        return benchmarks

    # 测试函数
    def _rosenbrock(self, x):
        """Rosenbrock函数"""
        return np.sum(100.0 * (x[1:] - x[:-1]**2)**2 + (1 - x[:-1])**2)

    def _rosenbrock_grad(self, x):
        """Rosenbrock函数梯度"""
        grad = np.zeros_like(x)
        grad[:-1] = -400 * x[:-1] * (x[1:] - x[:-1]**2) - 2 * (1 - x[:-1])
        grad[1:] += 200 * (x[1:] - x[:-1]**2)
        return grad

    def _sphere(self, x):
        """球函数"""
        return np.sum(x**2)

    # 无约束优化实现
    def _optimize_bfgs(self, dim: int):
        """BFGS优化"""
        x0 = np.random.randn(dim)
        return opt.minimize(self._rosenbrock, x0, method='BFGS',
                          jac=self._rosenbrock_grad)

    def _optimize_lbfgsb(self, dim: int):
        """L-BFGS-B优化"""
        x0 = np.random.randn(dim)
        return opt.minimize(self._rosenbrock, x0, method='L-BFGS-B',
                          jac=self._rosenbrock_grad)

    def _optimize_cg(self, dim: int):
        """CG优化"""
        x0 = np.random.randn(dim)
        return opt.minimize(self._rosenbrock, x0, method='CG',
                          jac=self._rosenbrock_grad)

    def _optimize_nelder_mead(self, dim: int):
        """Nelder-Mead优化"""
        x0 = np.random.randn(dim)
        return opt.minimize(self._rosenbrock, x0, method='Nelder-Mead')

    # 约束优化实现
    def _optimize_slsqp(self, dim: int):
        """SLSQP优化"""
        x0 = np.random.randn(dim)
        constraints = {'type': 'ineq', 'fun': lambda x: x}  # x >= 0
        return opt.minimize(self._rosenbrock, x0, method='SLSQP',
                          jac=self._rosenbrock_grad, constraints=constraints)

    def _optimize_trust_constr(self, dim: int):
        """Trust-constr优化"""
        x0 = np.random.randn(dim)
        constraints = opt.LinearConstraint(np.eye(dim), 0, np.inf)  # x >= 0
        return opt.minimize(self._rosenbrock, x0, method='trust-constr',
                          jac=self._rosenbrock_grad, constraints=constraints)

    # 最小二乘实现
    def _least_squares(self, dim: int):
        """最小二乘优化"""
        def residuals(x):
            return x**2 - 1

        x0 = np.random.randn(dim)
        return opt.least_squares(residuals, x0, method='lm')
