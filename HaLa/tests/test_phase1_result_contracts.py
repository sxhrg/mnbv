import unittest

import numpy as np

from hala import signal
from hala.core import (
    CPDecompositionResult,
    CholeskyFactorizationResult,
    DirectSolveResult,
    EigenSolveResult,
    IterativeSolveResult,
    LeastSquaresResult,
    LUFactorizationResult,
    QRFactorizationResult,
    TensorCompletionResult,
    TTDecompositionResult,
    TuckerDecompositionResult,
    TruncatedSVDResult,
    NativeDeviceBuffer,
    foundation_manifest,
)
from hala.linalg import (
    CPTensor,
    DirectSolveResult as PublicDirectSolveResult,
    TTTensor,
    Tensor,
    TuckerTensor,
    cp_als,
    cp_nmu,
    hooi,
    hosvd,
    lstsq,
    solve,
    tt_add,
    tt_hadamard,
    tt_rounding,
    tt_svd,
    tucker_nmu,
)
from hala.linalg import tensor_completion_als, tensor_completion_nuclear
from hala.numeric import NumericDenseCorePacket, numeric_dense_core_packet, numeric_simd_state
from hala.sparse import CSRMatrix, cg, eigs, eigsh, spchol, splu, spqr, spsolve, svds


class Phase1ResultContractTests(unittest.TestCase):
    def test_tensor_objects_expose_diagnostics_and_descriptors(self):
        tensor = Tensor(np.arange(8.0).reshape(2, 2, 2))
        cp = CPTensor(np.ones(2), [np.ones((3, 2)), np.ones((4, 2))])
        tucker = TuckerTensor(
            np.ones((2, 2, 2)),
            [np.ones((3, 2)), np.ones((4, 2)), np.ones((5, 2))],
        )
        tt = TTTensor([np.ones((1, 3, 2)), np.ones((2, 4, 1))])

        self.assertIsInstance(tensor.diagnostics, tuple)
        self.assertEqual(tensor.describe(name="X").shape, (2, 2, 2))
        self.assertEqual(tensor.batch_layout(batch_dims=1, name="batch").batch_shape, (2,))

        self.assertIsInstance(cp.diagnostics, tuple)
        self.assertEqual(cp.describe_weights(name="weights").shape, (2,))
        self.assertEqual(cp.describe_factor(1, name="factor").shape, (4, 2))

        self.assertIsInstance(tucker.diagnostics, tuple)
        self.assertEqual(tucker.describe_core(name="core").shape, (2, 2, 2))
        self.assertEqual(tucker.describe_factor(2, name="factor").shape, (5, 2))

        self.assertIsInstance(tt.diagnostics, tuple)
        self.assertEqual(tt.describe_core(0, name="core0").shape, (1, 3, 2))

        tensor_buffer = tensor.native_device_buffer(device_kind="cpu", device_id=-1)
        cp_weights_buffer = cp.native_weights_buffer(device_kind="cpu", device_id=-1)
        tucker_core_buffer = tucker.native_core_buffer(device_kind="cpu", device_id=-1)
        tt_core_buffer = tt.native_core_buffer(0, device_kind="cpu", device_id=-1)

        with tensor_buffer, cp_weights_buffer, tucker_core_buffer, tt_core_buffer:
            self.assertIsInstance(tensor_buffer, NativeDeviceBuffer)
            self.assertIsInstance(cp_weights_buffer, NativeDeviceBuffer)
            self.assertIsInstance(tucker_core_buffer, NativeDeviceBuffer)
            self.assertIsInstance(tt_core_buffer, NativeDeviceBuffer)
            self.assertTrue(
                np.allclose(
                    Tensor.from_native_device_buffer(tensor_buffer, shape=tensor.shape).data,
                    tensor.data,
                )
            )

    def test_cp_decomposition_results_preserve_legacy_and_formal_paths(self):
        X = np.arange(1.0, 9.0).reshape(2, 2, 2)

        np.random.seed(0)
        legacy_cp, legacy_info = cp_als(X, rank=2, max_iter=2)
        np.random.seed(0)
        cp_result = cp_als(X, rank=2, max_iter=2, return_result=True)
        self.assertIsInstance(cp_result, CPDecompositionResult)
        self.assertTrue(np.allclose(legacy_cp.weights, cp_result.decomposition.weights))
        self.assertEqual(legacy_info["converged"], cp_result.converged)
        self.assertEqual(cp_result.describe_weights(name="weights").shape, (2,))
        self.assertIn("residual", cp_result.to_legacy()[1])
        cp_weights_buffer = cp_result.native_weights_buffer(device_kind="cuda", device_id=0)
        self.assertIsInstance(cp_weights_buffer, NativeDeviceBuffer)
        self.assertTrue(np.allclose(cp_weights_buffer.download(dtype=float, shape=(2,)), cp_result.decomposition.weights))

        np.random.seed(0)
        legacy_nmu, legacy_nmu_info = cp_nmu(X, rank=2, max_iter=2)
        np.random.seed(0)
        nmu_result = cp_nmu(X, rank=2, max_iter=2, return_result=True)
        self.assertIsInstance(nmu_result, CPDecompositionResult)
        self.assertTrue(np.allclose(legacy_nmu.weights, nmu_result.decomposition.weights))
        self.assertEqual(legacy_nmu_info["fit"], nmu_result.to_legacy()[1]["fit"])
        self.assertNotIn("residual", nmu_result.to_legacy()[1])

    def test_tucker_decomposition_results_preserve_legacy_and_formal_paths(self):
        X = np.arange(1.0, 28.0).reshape(3, 3, 3)

        legacy_hosvd = hosvd(X, ranks=(2, 2, 2))
        hosvd_result = hosvd(X, ranks=(2, 2, 2), return_result=True)
        self.assertIsInstance(hosvd_result, TuckerDecompositionResult)
        self.assertTrue(np.allclose(legacy_hosvd.core, hosvd_result.decomposition.core))
        self.assertTrue(hosvd_result.converged)
        self.assertEqual(hosvd_result.describe_core(name="core").shape, (2, 2, 2))
        self.assertTrue(np.allclose(hosvd_result.to_legacy().core, legacy_hosvd.core))
        hosvd_core_buffer = hosvd_result.native_core_buffer(device_kind="cuda", device_id=0)
        self.assertIsInstance(hosvd_core_buffer, NativeDeviceBuffer)
        self.assertTrue(
            np.allclose(
                hosvd_core_buffer.download(dtype=float, shape=hosvd_result.decomposition.core.shape),
                hosvd_result.decomposition.core,
            )
        )

        legacy_tucker, legacy_info = hooi(X, ranks=(2, 2, 2), max_iter=2)
        hooi_result = hooi(X, ranks=(2, 2, 2), max_iter=2, return_result=True)
        self.assertIsInstance(hooi_result, TuckerDecompositionResult)
        self.assertTrue(np.allclose(legacy_tucker.core, hooi_result.decomposition.core))
        self.assertEqual(legacy_info["converged"], hooi_result.converged)
        self.assertEqual(hooi_result.describe_core(name="core").shape, (2, 2, 2))
        self.assertNotIn("residual", hooi_result.to_legacy()[1])

        np.random.seed(0)
        legacy_nmu, legacy_nmu_info = tucker_nmu(X, ranks=(2, 2, 2), max_iter=2)
        np.random.seed(0)
        nmu_result = tucker_nmu(X, ranks=(2, 2, 2), max_iter=2, return_result=True)
        self.assertIsInstance(nmu_result, TuckerDecompositionResult)
        self.assertTrue(np.allclose(legacy_nmu.core, nmu_result.decomposition.core))
        self.assertEqual(legacy_nmu_info["fit"], nmu_result.to_legacy()[1]["fit"])
        self.assertEqual(nmu_result.describe_factor(1, name="factor").shape, (3, 2))

    def test_tensor_completion_results_preserve_legacy_and_formal_paths(self):
        X = np.arange(1.0, 9.0).reshape(2, 2, 2)
        mask = np.ones_like(X)
        mask[0, 1, 1] = 0.0

        np.random.seed(0)
        legacy_completed, legacy_info = tensor_completion_als(X, mask, rank=2, max_iter=2)
        np.random.seed(0)
        als_result = tensor_completion_als(X, mask, rank=2, max_iter=2, return_result=True)
        self.assertIsInstance(als_result, TensorCompletionResult)
        self.assertTrue(np.allclose(legacy_completed, als_result.completed_tensor))
        self.assertEqual(legacy_info["residual"], als_result.to_legacy()[1]["residual"])
        self.assertEqual(als_result.describe_tensor(name="Xhat").shape, (2, 2, 2))
        self.assertEqual(als_result.device_buffer(name="Xhat").storage_kind, "dense")

        legacy_nuclear, legacy_nuclear_info = tensor_completion_nuclear(X, mask, lam=0.1, max_iter=2)
        nuclear_result = tensor_completion_nuclear(X, mask, lam=0.1, max_iter=2, return_result=True)
        self.assertIsInstance(nuclear_result, TensorCompletionResult)
        self.assertTrue(np.allclose(legacy_nuclear, nuclear_result.completed_tensor))
        self.assertEqual(legacy_nuclear_info["converged"], nuclear_result.converged)
        self.assertAlmostEqual(nuclear_result.observed_fraction, 7.0 / 8.0)

    def test_tt_result_objects_preserve_legacy_and_formal_paths(self):
        a = np.array([1.0, 2.0])
        b = np.array([1.0, 3.0, 5.0])
        c = np.array([2.0, 4.0])
        X = np.einsum("i,j,k->ijk", a, b, c)

        legacy_tt = tt_svd(X, tol=1e-12, max_rank=1)
        tt_result = tt_svd(X, tol=1e-12, max_rank=1, return_result=True)
        self.assertIsInstance(tt_result, TTDecompositionResult)
        self.assertTrue(np.allclose(legacy_tt.full(), tt_result.decomposition.full()))
        self.assertTrue(tt_result.within_tolerance)
        self.assertEqual(tt_result.describe_core(0, name="core0").shape, legacy_tt.cores[0].shape)
        self.assertEqual(tt_result.to_legacy().shape, legacy_tt.shape)
        tt_core_buffer = tt_result.native_core_buffer(0, device_kind="cuda", device_id=0)
        self.assertIsInstance(tt_core_buffer, NativeDeviceBuffer)
        self.assertTrue(
            np.allclose(
                tt_core_buffer.download(dtype=float, shape=legacy_tt.cores[0].shape),
                legacy_tt.cores[0],
            )
        )

        legacy_rounded = tt_rounding(legacy_tt, tol=1e-12, max_rank=1)
        rounded_result = tt_rounding(legacy_tt, tol=1e-12, max_rank=1, return_result=True)
        self.assertIsInstance(rounded_result, TTDecompositionResult)
        self.assertTrue(np.allclose(legacy_rounded.full(), rounded_result.decomposition.full()))
        self.assertTrue(rounded_result.within_tolerance)
        self.assertEqual(rounded_result.describe_core(1, name="core1").shape, legacy_rounded.cores[1].shape)

    def test_tt_svd_respects_max_rank_cap(self):
        np.random.seed(0)
        X = np.random.randn(3, 4, 5)

        legacy_tt = tt_svd(X, tol=0.0, max_rank=1)
        tt_result = tt_svd(X, tol=0.0, max_rank=1, return_result=True)

        self.assertEqual(max(legacy_tt.ranks[1:-1]), 1)
        self.assertEqual(max(tt_result.decomposition.ranks[1:-1]), 1)
        self.assertEqual(tt_result.max_rank, 1)

    def test_tt_arithmetic_result_objects_preserve_legacy_and_formal_paths(self):
        a = np.array([1.0, 2.0])
        b = np.array([1.0, 3.0, 5.0])
        c = np.array([2.0, 4.0])
        d = np.array([0.5, 1.5])
        e = np.array([2.0, 1.0, 0.5])
        f = np.array([1.0, 0.25])

        left = tt_svd(np.einsum("i,j,k->ijk", a, b, c), tol=1e-12, max_rank=1)
        right = tt_svd(np.einsum("i,j,k->ijk", d, e, f), tol=1e-12, max_rank=1)

        legacy_add = tt_add(left, right)
        add_result = tt_add(left, right, return_result=True)
        self.assertIsInstance(add_result, TTDecompositionResult)
        self.assertEqual(add_result.method, "tt_add")
        self.assertTrue(np.allclose(legacy_add.full(), add_result.decomposition.full()))
        self.assertTrue(np.allclose(add_result.decomposition.full(), left.full() + right.full()))
        self.assertTrue(add_result.within_tolerance)
        self.assertEqual(add_result.to_legacy().shape, legacy_add.shape)

        legacy_hadamard = tt_hadamard(left, right)
        hadamard_result = tt_hadamard(left, right, return_result=True)
        self.assertIsInstance(hadamard_result, TTDecompositionResult)
        self.assertEqual(hadamard_result.method, "tt_hadamard")
        self.assertTrue(np.allclose(legacy_hadamard.full(), hadamard_result.decomposition.full()))
        self.assertTrue(
            np.allclose(
                hadamard_result.decomposition.full(),
                left.full() * right.full(),
            )
        )
        self.assertTrue(hadamard_result.within_tolerance)
        self.assertEqual(
            hadamard_result.describe_core(0, name="core0").shape,
            legacy_hadamard.cores[0].shape,
        )

    def test_sparse_iterative_solver_result_preserves_legacy_and_formal_paths(self):
        A = CSRMatrix.from_dense(np.array([[4.0, 1.0], [1.0, 3.0]]))
        b = np.array([1.0, 2.0])

        legacy_x, legacy_info = cg(A, b)
        result = cg(A, b, return_result=True)

        self.assertTrue(legacy_info["converged"])
        self.assertTrue(np.allclose(legacy_x, result.solution))
        self.assertIsInstance(result, IterativeSolveResult)
        self.assertTrue(result.converged)
        self.assertIsInstance(result.diagnostics, tuple)
        self.assertEqual(result.describe_solution(name="x").shape, (2,))
        self.assertEqual(result.device_buffer(name="x").storage_kind, "dense")
        self.assertEqual(result.to_legacy()[1]["converged"], True)

    def test_direct_solve_results_preserve_legacy_and_formal_paths(self):
        dense_matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=float)
        dense_rhs = np.array([9.0, 8.0], dtype=float)

        legacy_dense = solve(dense_matrix, dense_rhs)
        dense_result = solve(dense_matrix, dense_rhs, return_result=True)

        self.assertIsInstance(dense_result, DirectSolveResult)
        self.assertIsInstance(dense_result, PublicDirectSolveResult)
        self.assertTrue(np.allclose(legacy_dense.data, dense_result.solution))
        self.assertTrue(np.allclose(dense_result.to_legacy().data, legacy_dense.data))
        self.assertEqual(dense_result.describe_solution(name="x").shape, (2,))

        sparse_matrix = CSRMatrix.from_dense(dense_matrix)
        legacy_sparse = spsolve(sparse_matrix, dense_rhs)
        sparse_result = spsolve(sparse_matrix, dense_rhs, return_result=True)

        self.assertIsInstance(sparse_result, DirectSolveResult)
        self.assertTrue(np.allclose(legacy_sparse, sparse_result.solution))
        self.assertTrue(np.allclose(sparse_result.to_legacy(), legacy_sparse))
        self.assertEqual(sparse_result.device_buffer(name="x").storage_kind, "dense")

        native_buffer = sparse_result.native_device_buffer(device_kind="cuda", device_id=1)
        self.assertIsInstance(native_buffer, NativeDeviceBuffer)
        self.assertTrue(np.allclose(native_buffer.download(dtype=float, shape=(2,)), sparse_result.solution))

    def test_least_squares_result_preserves_legacy_and_formal_paths(self):
        matrix = np.array([[1.0, 1.0], [1.0, 2.0], [1.0, 3.0]], dtype=float)
        rhs = np.array([1.0, 2.0, 2.0], dtype=float)

        legacy_solution, legacy_residuals, legacy_rank, legacy_singular_values = lstsq(matrix, rhs)
        result = lstsq(matrix, rhs, return_result=True)

        self.assertIsInstance(result, LeastSquaresResult)
        self.assertTrue(np.allclose(legacy_solution.data, result.solution))
        self.assertTrue(np.allclose(legacy_residuals.data, result.residuals))
        self.assertEqual(legacy_rank, result.rank)
        self.assertTrue(np.allclose(legacy_singular_values.data, result.singular_values))
        self.assertEqual(result.describe_solution(name="x").shape, (2,))
        self.assertEqual(result.describe_residuals(name="residuals").shape, legacy_residuals.data.shape)
        self.assertEqual(result.device_buffer(name="x").storage_kind, "dense")

    def test_tensor_completion_result_can_materialize_explicit_native_device_buffer(self):
        X = np.arange(1.0, 9.0).reshape(2, 2, 2)
        mask = np.ones_like(X)
        mask[0, 1, 1] = 0.0

        np.random.seed(0)
        result = tensor_completion_als(X, mask, rank=2, max_iter=2, return_result=True)
        native_buffer = result.native_device_buffer(device_kind="cuda", device_id=0)

        self.assertIsInstance(native_buffer, NativeDeviceBuffer)
        self.assertTrue(
            np.allclose(
                native_buffer.download(dtype=float, shape=result.completed_tensor.shape),
                result.completed_tensor,
            )
        )

    def test_sparse_factorization_results_preserve_legacy_and_formal_paths(self):
        A = CSRMatrix.from_dense(np.array([[4.0, 1.0], [1.0, 3.0]]))

        legacy_lu = splu(A)
        lu_result = splu(A, return_result=True)
        self.assertIsInstance(lu_result, LUFactorizationResult)
        self.assertTrue(np.allclose(legacy_lu["L"], lu_result.lower))
        self.assertEqual(lu_result.describe_factor("U", name="U").shape, (2, 2))

        legacy_chol = spchol(A)
        chol_result = spchol(A, return_result=True)
        self.assertIsInstance(chol_result, CholeskyFactorizationResult)
        self.assertTrue(np.allclose(legacy_chol, chol_result.factor))
        self.assertEqual(chol_result.describe_factor(name="L").shape, (2, 2))

        legacy_q, legacy_r = spqr(A)
        qr_result = spqr(A, return_result=True)
        self.assertIsInstance(qr_result, QRFactorizationResult)
        self.assertTrue(np.allclose(legacy_q, qr_result.q))
        self.assertTrue(np.allclose(legacy_r, qr_result.r))
        self.assertEqual(qr_result.describe_factor("Q", name="Q").shape, (2, 2))

    def test_sparse_spectral_results_preserve_legacy_and_formal_paths(self):
        A = CSRMatrix.from_dense(np.diag([4.0, 3.0, 2.0, 1.0]))

        legacy_vals, legacy_vecs = eigs(A, k=2)
        eig_result = eigs(A, k=2, return_result=True)
        self.assertIsInstance(eig_result, EigenSolveResult)
        self.assertTrue(np.allclose(np.sort(np.abs(legacy_vals)), np.sort(np.abs(eig_result.values))))
        self.assertEqual(eig_result.describe_vectors(name="V").shape, (4, 2))

        legacy_sym_vals, _ = eigsh(A, k=2)
        eigsh_result = eigsh(A, k=2, return_result=True)
        self.assertIsInstance(eigsh_result, EigenSolveResult)
        self.assertTrue(np.allclose(np.sort(legacy_sym_vals), np.sort(eigsh_result.values)))

        legacy_u, legacy_s, legacy_vt = svds(A, k=2)
        svd_result = svds(A, k=2, return_result=True)
        self.assertIsInstance(svd_result, TruncatedSVDResult)
        self.assertTrue(np.allclose(legacy_s, svd_result.s))
        self.assertEqual(svd_result.describe_singular_values(name="S").shape, (2,))

    def test_signal_result_objects_are_public_and_diagnostic_aware(self):
        adaptive = signal.AdaptiveFilterResult(np.ones(4), np.zeros(4), np.ones(2))
        kalman = signal.KalmanResult(np.ones(2), np.eye(2), np.ones(2), np.eye(2), np.zeros(2))
        filt = signal.FilterCoefficients(np.array([1.0, 0.5]), np.array([1.0, -0.2]))
        cwt = signal.CWTResult(np.ones((2, 4)), np.array([1.0, 2.0]), np.array([1.0, 2.0]))
        wavelet = signal.WaveletDecomposition([np.ones(4), np.zeros(4)], "db1", "symmetric", 1)
        node = signal.WaveletPacketNode(np.ones(4), "a", 1)

        self.assertIsInstance(adaptive.diagnostics, tuple)
        self.assertEqual(adaptive.describe_output(name="y").shape, (4,))

        self.assertIsInstance(kalman.diagnostics, tuple)
        self.assertEqual(kalman.describe_state(name="x").shape, (2,))

        self.assertIsInstance(filt.diagnostics, tuple)
        self.assertEqual(filt.describe_numerator(name="b").shape, (2,))

        self.assertIsInstance(cwt.diagnostics, tuple)
        self.assertEqual(cwt.describe_coeffs(name="coeffs").shape, (2, 4))

        self.assertIsInstance(wavelet.diagnostics, tuple)
        self.assertEqual(wavelet.describe_level(0, name="level0").shape, (4,))

        self.assertIsInstance(node.diagnostics, tuple)
        self.assertEqual(node.describe(name="node").shape, (4,))

    def test_manifest_declares_result_contract_assets(self):
        manifest = foundation_manifest()

        self.assertTrue(manifest["result_contracts"]["assets"]["tensor_object_diagnostics"])
        self.assertTrue(manifest["result_contracts"]["assets"]["tensor_decomposition_result_objects"])
        self.assertTrue(manifest["result_contracts"]["assets"]["tensor_completion_result_objects"])
        self.assertTrue(manifest["result_contracts"]["assets"]["signal_result_diagnostics"])
        self.assertTrue(manifest["result_contracts"]["assets"]["direct_solver_result"])
        self.assertTrue(manifest["result_contracts"]["assets"]["least_squares_result"])
        self.assertTrue(manifest["result_contracts"]["assets"]["iterative_solver_result"])
        self.assertTrue(manifest["result_contracts"]["assets"]["factorization_result_objects"])
        self.assertTrue(manifest["result_contracts"]["assets"]["spectral_result_objects"])
        self.assertIn("hala.linalg.CPDecompositionResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.linalg.DirectSolveResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.linalg.LeastSquaresResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.linalg.TensorCompletionResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.linalg.TTDecompositionResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.linalg.TuckerDecompositionResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.sparse.DirectSolveResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.sparse.IterativeSolveResult", manifest["result_contracts"]["public_objects"])
        self.assertIn("hala.signal.FilterCoefficients", manifest["result_contracts"]["public_objects"])

    def test_numeric_dense_core_packet_is_public_and_queryable(self):
        packet = numeric_dense_core_packet()
        simd_state = numeric_simd_state()

        self.assertIsInstance(packet, NumericDenseCorePacket)
        self.assertEqual(packet.packet, "P1-NUMERIC-001")
        self.assertIn("float64", packet.dtype_support)
        self.assertEqual(packet.simd_state.mode, simd_state.mode)
        self.assertIn("tests/numeric/benchmark_dense_core.cpp", packet.acceptance_entrypoints)
        self.assertIn("tests/numeric/test_trusted_blas_parity.cpp", packet.optional_validation_lanes)
        self.assertIsInstance(packet.benchmark_targets, tuple)
        self.assertIsInstance(packet.diagnostics, tuple)


if __name__ == "__main__":
    unittest.main()
