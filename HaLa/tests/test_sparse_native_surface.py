import unittest

import numpy as np

from hala.core import IterativeSolveResult
from hala.sparse import (
    COOMatrix,
    CSRMatrix,
    bicgstab,
    cg,
    dense_to_sparse,
    gmres,
    sparse_to_dense,
    spmm,
    spmv,
)


class SparseNativeSurfaceTests(unittest.TestCase):
    def test_dense_round_trip_preserves_values(self):
        dense = np.array([[3.0, 0.0, 4.0], [0.0, 5.0, 0.0]])

        sparse = dense_to_sparse(dense)

        self.assertIsInstance(sparse, CSRMatrix)
        self.assertTrue(np.allclose(sparse_to_dense(sparse), dense))

    def test_public_spmv_matches_sparse_matmul(self):
        matrix = dense_to_sparse(np.array([[2.0, 0.0], [1.0, 3.0]]))
        vector = np.array([4.0, 5.0])

        self.assertTrue(np.allclose(spmv(matrix, vector), matrix @ vector))

    def test_public_spmm_matches_sparse_matmul(self):
        matrix = dense_to_sparse(np.array([[1.0, 2.0], [0.0, 3.0]]))
        other = np.array([[2.0, 0.0], [1.0, 4.0]])

        self.assertTrue(np.allclose(spmm(matrix, other), matrix @ other))

    def test_non_csr_sparse_matmul_paths_remain_available(self):
        matrix = COOMatrix(
            np.array([1.0, 2.0, 3.0]),
            np.array([0, 1, 1], dtype=np.int64),
            np.array([0, 0, 1], dtype=np.int64),
            shape=(2, 2),
        )
        vector = np.array([3.0, 4.0])
        dense_other = np.array([[1.0, 0.0], [0.0, 2.0]])

        self.assertTrue(np.allclose(matrix @ vector, np.array([3.0, 18.0])))
        self.assertTrue(np.allclose(matrix @ dense_other, matrix.toarray() @ dense_other))

    def test_iterative_solver_wrappers_preserve_result_contracts(self):
        matrix = CSRMatrix.from_dense(np.array([[4.0, 1.0], [1.0, 3.0]]))
        rhs = np.array([1.0, 2.0])
        solvers = (
            ("cg", lambda: cg(matrix, rhs), lambda: cg(matrix, rhs, return_result=True)),
            ("gmres", lambda: gmres(matrix, rhs, restart=2), lambda: gmres(matrix, rhs, restart=2, return_result=True)),
            ("bicgstab", lambda: bicgstab(matrix, rhs), lambda: bicgstab(matrix, rhs, return_result=True)),
        )

        for name, legacy_call, result_call in solvers:
            with self.subTest(method=name):
                legacy_x, legacy_info = legacy_call()
                result = result_call()

                self.assertIsInstance(result, IterativeSolveResult)
                self.assertTrue(np.allclose(legacy_x, result.solution))
                self.assertEqual(legacy_info["converged"], result.converged)
                self.assertEqual(legacy_info["iterations"], result.iterations)
                self.assertEqual(result.to_legacy()[1]["converged"], legacy_info["converged"])


if __name__ == "__main__":
    unittest.main()
