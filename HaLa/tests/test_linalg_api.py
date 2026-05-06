from __future__ import annotations

import ctypes
import sys
from pathlib import Path
from types import SimpleNamespace

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))

import hala.numeric as hala_numeric_module
import hala.linalg as hala_linalg_module
import hala.linalg._abi as hala_linalg_abi
import hala.linalg.foundation as hala_linalg_foundation_module
from hala.linalg import (
    CholeskyFactorizationResult,
    DirectSolveResult,
    EigenSolveResult,
    LeastSquaresResult,
    LUFactorizationResult,
    MatrixFunctionResult,
    Matrix,
    QRFactorizationResult,
    TruncatedSVDResult,
    cholesky,
    cond,
    dense_linalg_backend_report,
    dense_linalg_foundation_packet,
    det,
    eig,
    eigh,
    expm,
    inv,
    logm,
    lstsq,
    lu,
    matrix_power,
    matrix_function_backend_report,
    pinv,
    powm,
    qr,
    rank,
    result_validation_report,
    solve,
    sinm,
    sqrtm,
    svd,
    trace,
    workspace_budget_table,
    cosm,
)


def test_lu_return_result_matches_legacy_payload():
    matrix = np.array([[4.0, 3.0], [6.0, 3.0]], dtype=np.float64)

    legacy_p, legacy_l, legacy_u = lu(matrix)
    result = lu(matrix, return_result=True)

    assert isinstance(result, LUFactorizationResult)
    assert isinstance(legacy_p, Matrix)
    np.testing.assert_allclose(result.permutation, legacy_p.data)
    np.testing.assert_allclose(result.lower, legacy_l.data)
    np.testing.assert_allclose(result.upper, legacy_u.data)
    np.testing.assert_allclose(result.permutation @ matrix, result.lower @ result.upper, atol=1e-8)


def test_qr_return_result_matches_legacy_payload():
    matrix = np.array([[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]], dtype=np.float64)

    legacy_q, legacy_r = qr(matrix)
    result = qr(matrix, return_result=True)

    assert isinstance(result, QRFactorizationResult)
    np.testing.assert_allclose(result.q, legacy_q.data)
    np.testing.assert_allclose(result.r, legacy_r.data)
    np.testing.assert_allclose(result.q @ result.r, matrix, atol=1e-8)


def test_qr_complete_contract_is_stable_for_wide_inputs():
    matrix = np.array([[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]], dtype=np.float64)

    reduced_q, reduced_r = qr(matrix, mode="reduced")
    complete_q, complete_r = qr(matrix, mode="complete")
    complete_result = qr(matrix, mode="complete", return_result=True)

    assert reduced_q.data.shape == (2, 2)
    assert reduced_r.data.shape == (2, 3)
    assert complete_q.data.shape == (2, 2)
    assert complete_r.data.shape == (2, 3)
    np.testing.assert_allclose(complete_result.q, complete_q.data)
    np.testing.assert_allclose(complete_result.r, complete_r.data)
    np.testing.assert_allclose(complete_q.data @ complete_r.data, matrix, atol=1e-8)


def test_cholesky_return_result_preserves_triangular_contract():
    matrix = np.array([[9.0, 3.0], [3.0, 5.0]], dtype=np.float64)

    legacy_lower = cholesky(matrix)
    legacy_upper = cholesky(matrix, lower=False)
    result = cholesky(matrix, return_result=True)

    assert isinstance(result, CholeskyFactorizationResult)
    np.testing.assert_allclose(result.factor, legacy_lower.data)
    np.testing.assert_allclose(legacy_upper.data, legacy_lower.data.T)
    np.testing.assert_allclose(result.factor @ result.factor.T, matrix, atol=1e-8)


def test_svd_return_result_matches_legacy_payload():
    matrix = np.array([[3.0, 1.0], [1.0, 3.0], [0.0, 2.0]], dtype=np.float64)

    legacy_u, legacy_s, legacy_vt = svd(matrix, full_matrices=False)
    result = svd(matrix, full_matrices=False, return_result=True)

    assert isinstance(result, TruncatedSVDResult)
    np.testing.assert_allclose(result.u, legacy_u.data)
    np.testing.assert_allclose(result.s, legacy_s.data)
    np.testing.assert_allclose(result.vt, legacy_vt.data)
    reconstructed = result.u @ np.diag(result.s) @ result.vt
    np.testing.assert_allclose(reconstructed, matrix, atol=1e-8)


def test_svd_default_public_contract_is_reduced():
    matrix = np.array([[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]], dtype=np.float64)

    legacy_u, legacy_s, legacy_vt = svd(matrix)

    assert legacy_u.data.shape == (3, 2)
    assert legacy_s.data.shape == (2,)
    assert legacy_vt.data.shape == (2, 2)
    np.testing.assert_allclose(legacy_u.data @ np.diag(legacy_s.data) @ legacy_vt.data, matrix, atol=1e-8)


def test_eig_and_eigh_support_result_objects():
    general = np.array([[2.0, 1.0], [0.0, 3.0]], dtype=np.float64)
    symmetric = np.array([[2.0, 1.0], [1.0, 3.0]], dtype=np.float64)

    eig_values, eig_vectors = eig(general)
    eig_result = eig(general, return_result=True)
    eigh_values, eigh_vectors = eigh(symmetric)
    eigh_result = eigh(symmetric, return_result=True)

    assert isinstance(eig_result, EigenSolveResult)
    assert isinstance(eigh_result, EigenSolveResult)
    np.testing.assert_allclose(eig_result.values, eig_values.data)
    np.testing.assert_allclose(eig_result.vectors, eig_vectors.data)
    np.testing.assert_allclose(eigh_result.values, eigh_values.data)
    np.testing.assert_allclose(eigh_result.vectors, eigh_vectors.data)


def test_solve_and_lstsq_preserve_legacy_matrix_wrappers():
    matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64)
    rhs = np.array([9.0, 8.0], dtype=np.float64)
    overdetermined = np.array([[1.0, 1.0], [1.0, 2.0], [1.0, 3.0]], dtype=np.float64)
    over_rhs = np.array([1.0, 2.0, 2.0], dtype=np.float64)

    solution = solve(matrix, rhs)
    least_squares = lstsq(overdetermined, over_rhs)

    assert isinstance(solution, Matrix)
    assert all(
        isinstance(item, Matrix) if index != 2 else isinstance(item, int)
        for index, item in enumerate(least_squares)
    )
    np.testing.assert_allclose(matrix @ solution.data, rhs, atol=1e-8)
    expected, _, _, _ = np.linalg.lstsq(overdetermined, over_rhs, rcond=None)
    np.testing.assert_allclose(least_squares[0].data, expected, atol=1e-8)


def test_solve_return_result_matches_legacy_payload():
    matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64)
    rhs = np.array([9.0, 8.0], dtype=np.float64)

    legacy_solution = solve(matrix, rhs)
    result = solve(matrix, rhs, return_result=True)

    assert isinstance(result, DirectSolveResult)
    assert isinstance(legacy_solution, Matrix)
    np.testing.assert_allclose(result.solution, legacy_solution.data)
    np.testing.assert_allclose(result.to_legacy().data, legacy_solution.data)
    assert result.describe_solution(name="x").shape == (2,)
    assert result.device_buffer(name="x").storage_kind == "dense"
    assert result.residual_norm <= 1e-10


def test_lstsq_return_result_matches_legacy_payload():
    matrix = np.array([[1.0, 1.0], [1.0, 2.0], [1.0, 3.0]], dtype=np.float64)
    rhs = np.array([1.0, 2.0, 2.0], dtype=np.float64)

    legacy_solution, legacy_residuals, legacy_rank, legacy_singular_values = lstsq(matrix, rhs)
    result = lstsq(matrix, rhs, return_result=True)

    assert isinstance(result, LeastSquaresResult)
    np.testing.assert_allclose(result.solution, legacy_solution.data)
    np.testing.assert_allclose(result.residuals, legacy_residuals.data)
    assert result.rank == legacy_rank
    np.testing.assert_allclose(result.singular_values, legacy_singular_values.data)

    roundtrip_solution, roundtrip_residuals, roundtrip_rank, roundtrip_singular_values = result.to_legacy()
    np.testing.assert_allclose(roundtrip_solution.data, legacy_solution.data)
    np.testing.assert_allclose(roundtrip_residuals.data, legacy_residuals.data)
    assert roundtrip_rank == legacy_rank
    np.testing.assert_allclose(roundtrip_singular_values.data, legacy_singular_values.data)
    assert result.describe_solution(name="x").shape == (2,)
    assert result.describe_residuals(name="residuals").shape == legacy_residuals.data.shape
    assert result.describe_singular_values(name="sigma").shape == legacy_singular_values.data.shape


def test_complex_general_eig_and_hermitian_eigh_preserve_complex_contracts():
    rotation = np.array([[0.0, -1.0], [1.0, 0.0]], dtype=np.float64)
    hermitian = np.array([[5.0, 1.0 + 2.0j], [1.0 - 2.0j, 6.0]], dtype=np.complex128)

    eig_values, eig_vectors = eig(rotation)
    eig_result = eig(rotation, return_result=True)
    eigh_values, eigh_vectors = eigh(hermitian)
    eigh_result = eigh(hermitian, return_result=True)

    assert isinstance(eig_result, EigenSolveResult)
    assert isinstance(eigh_result, EigenSolveResult)
    np.testing.assert_allclose(np.sort_complex(eig_values.data), np.array([-1.0j, 1.0j]))
    np.testing.assert_allclose(np.sort_complex(eig_result.values), np.array([-1.0j, 1.0j]))
    np.testing.assert_allclose(
        rotation @ eig_vectors.data,
        eig_vectors.data @ np.diag(eig_values.data),
        atol=1e-8,
    )
    np.testing.assert_allclose(
        rotation @ eig_result.vectors,
        eig_result.vectors @ np.diag(eig_result.values),
        atol=1e-8,
    )
    np.testing.assert_allclose(eigh_result.values, eigh_values.data)
    np.testing.assert_allclose(eigh_result.vectors, eigh_vectors.data)
    np.testing.assert_allclose(
        hermitian @ eigh_result.vectors,
        eigh_result.vectors @ np.diag(eigh_result.values),
        atol=1e-8,
    )
    assert np.iscomplexobj(eigh_vectors.data)
    assert np.iscomplexobj(eigh_result.vectors)


def test_complex_cholesky_and_svd_keep_imaginary_parts_in_results():
    hermitian = np.array([[5.0, 1.0 + 2.0j], [1.0 - 2.0j, 6.0]], dtype=np.complex128)
    matrix = np.array(
        [[1.0 + 1.0j, 2.0 - 1.0j], [1.0j, 3.0 + 0.5j], [2.0 - 2.0j, -1.0j]],
        dtype=np.complex128,
    )

    lower = cholesky(hermitian)
    upper = cholesky(hermitian, lower=False)
    chol_result = cholesky(hermitian, return_result=True)
    legacy_u, legacy_s, legacy_vt = svd(matrix, full_matrices=False)
    svd_result = svd(matrix, full_matrices=False, return_result=True)

    assert isinstance(chol_result, CholeskyFactorizationResult)
    assert isinstance(svd_result, TruncatedSVDResult)
    assert np.iscomplexobj(lower.data)
    assert np.iscomplexobj(upper.data)
    assert np.iscomplexobj(legacy_u.data)
    assert np.iscomplexobj(svd_result.u)
    assert np.iscomplexobj(svd_result.vt)
    np.testing.assert_allclose(chol_result.factor, lower.data)
    np.testing.assert_allclose(lower.data @ lower.data.conj().T, hermitian, atol=1e-8)
    np.testing.assert_allclose(upper.data.conj().T @ upper.data, hermitian, atol=1e-8)
    np.testing.assert_allclose(svd_result.u, legacy_u.data)
    np.testing.assert_allclose(svd_result.s, legacy_s.data)
    np.testing.assert_allclose(svd_result.vt, legacy_vt.data)
    reconstructed = svd_result.u @ np.diag(svd_result.s) @ svd_result.vt
    np.testing.assert_allclose(reconstructed, matrix, atol=1e-8)


def test_complex_dense_solver_and_scalar_helpers_match_numpy():
    matrix = np.array([[2.0 + 1.0j, 1.0 - 1.0j], [1.0 + 2.0j, 3.0 - 1.0j]], dtype=np.complex128)
    rhs = np.array([1.0 - 2.0j, 4.0 + 1.0j], dtype=np.complex128)
    overdetermined = np.array(
        [[1.0 + 1.0j, 1.0], [1.0, 2.0 - 1.0j], [1.0 - 2.0j, 3.0 + 1.0j]],
        dtype=np.complex128,
    )
    over_rhs = np.array([1.0 + 1.0j, 2.0 - 1.0j, 0.5 + 0.25j], dtype=np.complex128)

    solution = solve(matrix, rhs)
    solution_result = solve(matrix, rhs, return_result=True)
    inverse = inv(matrix)
    least_squares = lstsq(overdetermined, over_rhs)
    least_squares_result = lstsq(overdetermined, over_rhs, return_result=True)
    pseudo = pinv(overdetermined)

    assert np.iscomplexobj(solution.data)
    assert isinstance(solution_result, DirectSolveResult)
    assert isinstance(least_squares_result, LeastSquaresResult)
    assert np.iscomplexobj(solution_result.solution)
    assert np.iscomplexobj(inverse.data)
    assert np.iscomplexobj(least_squares[0].data)
    assert np.iscomplexobj(least_squares_result.solution)
    assert np.iscomplexobj(pseudo.data)
    np.testing.assert_allclose(solution.data, np.linalg.solve(matrix, rhs), atol=1e-8)
    np.testing.assert_allclose(solution_result.solution, solution.data, atol=1e-8)
    np.testing.assert_allclose(matrix @ inverse.data, np.eye(2, dtype=np.complex128), atol=1e-8)
    expected_solution, expected_residuals, expected_rank, expected_singular_values = np.linalg.lstsq(
        overdetermined,
        over_rhs,
        rcond=None,
    )
    np.testing.assert_allclose(least_squares[0].data, expected_solution, atol=1e-8)
    np.testing.assert_allclose(least_squares[1].data, expected_residuals, atol=1e-8)
    assert least_squares[2] == expected_rank
    np.testing.assert_allclose(least_squares[3].data, expected_singular_values, atol=1e-8)
    np.testing.assert_allclose(least_squares_result.solution, expected_solution, atol=1e-8)
    np.testing.assert_allclose(least_squares_result.residuals, expected_residuals, atol=1e-8)
    assert least_squares_result.rank == expected_rank
    np.testing.assert_allclose(least_squares_result.singular_values, expected_singular_values, atol=1e-8)
    np.testing.assert_allclose(pseudo.data, np.linalg.pinv(overdetermined), atol=1e-8)
    np.testing.assert_allclose(det(matrix), np.linalg.det(matrix), atol=1e-8)
    np.testing.assert_allclose(trace(matrix), np.trace(matrix), atol=1e-8)
    np.testing.assert_allclose(cond(matrix), np.linalg.cond(matrix), atol=1e-8)
    assert rank(overdetermined) == int(np.linalg.matrix_rank(overdetermined))


def test_dense_linalg_backend_report_closes_surface_and_binding_loop():
    report = dense_linalg_backend_report()

    assert report["public_surface_module"] == "hala.linalg"
    assert report["shadow_module_file_exists"] is False
    assert report["bridge_entrypoint"] == "hala._c_bridge._get_lib"
    assert report["binding_surface"] == "hala._c_bridge._get_lib"
    assert report["shared_dense_surface_aliases"] == ("hala.numeric", "hala.numeric.linalg", "hala.linalg")
    assert isinstance(report["native_library_loaded"], bool)
    assert report["shared_native_bridge_loaded"] == report["native_library_loaded"]
    assert report["public_surface_files"][0].endswith("src\\hala\\linalg\\__init__.py")
    assert report["native_symbol_routes"]["solve"] == "hala_solve"
    assert "csrc/linalg/solve.cpp" in report["native_kernel_files"]
    assert "eig" not in report["shared_native_methods"]
    assert "eig" in report["numpy_linalg_fallback_methods"]
    assert report["native_eig_contract"] == "symmetric_real_only"
    assert "eig(general)" in report["disabled_native_paths"]
    assert (
        "eigh" in report["runtime_validated_native_ready_methods"]
        or "eigh(symmetric-real)" in report["disabled_native_paths"]
    )
    assert "norm(ord=-1)" not in report["disabled_native_paths"]
    assert report["qr_shape_contract"]["reduced"] == "Q:(m,k), R:(k,n), k=min(m,n)"
    assert report["qr_shape_contract"]["complete"] == "Q:(m,m), R:(m,n)"
    assert report["qr_shape_contract"]["native_mode"] == "complete"
    assert report["qr_shape_contract"]["wide_input_supported"] is True
    assert report["noncontiguous_dense_input_materialization_required"] is True
    assert report["native_bridge_materialization_contract"] == {
        "dense_python_to_native_bridge": (
            "materialize_noncontiguous_dense_input_to_contiguous_before_hala_array_from_data"
        )
    }
    assert report["native_bridge_stride_contract"] == (
        "dense Python/native bridge guarantees value, shape, and dtype only after contiguous "
        "materialization; it does not preserve original NumPy stride or layout metadata across "
        "hala_array_from_data"
    )
    assert report["primary_native_bridge_blocker"] == {
        "route": "materialize_noncontiguous_dense_input_to_contiguous_before_hala_array_from_data",
        "entrypoints": ("hala.linalg._numpy_to_hala", "hala.linalg._abi.native_array_from_numpy"),
        "reason": (
            "hala_array_from_data(...) accepts only a data pointer plus shape/dtype metadata, so "
            "the bridge cannot pass original NumPy stride/layout metadata through to native "
            "consumers"
        ),
        "root_cause": "hala_array_from_data(...) is a shape-only ABI",
        "upgrade_path": (
            "extend hala_array_from_data(...) or add a sibling ABI that accepts explicit "
            "strides/layout metadata before promising stride/layout passthrough"
        ),
    }
    assert report["native_symbol_routes"]["expm"] == "hala_expm"
    assert report["native_symbol_routes"]["powm"] == "hala_powm"
    assert report["native_symbol_routes"]["sqrtm"] == "hala_sqrtm"
    assert report["asset_names"] == ("foundation_packet", "task_sheet", "workspace_entry")
    assert set(report["asset_name_path_map"]) == set(hala_linalg_module.dense_linalg_asset_names())
    assert report["asset_name_path_map"]["workspace_entry"].endswith(
        "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json"
    )


def test_dense_linalg_backend_report_marks_symmetric_real_eigh_disabled_without_native_bridge(
    monkeypatch,
):
    monkeypatch.setattr(hala_linalg_module, "_get_c_lib", lambda: None)

    report = dense_linalg_backend_report()

    assert report["native_library_loaded"] is False
    assert report["shared_native_bridge_loaded"] is False
    assert report["runtime_validated_native_ready_methods"] == ()
    assert report["disabled_native_paths"]["eigh(symmetric-real)"] == (
        "native symmetric eigh is unavailable in the currently loaded bridge build"
    )


def test_native_array_from_numpy_materializes_strided_views_before_shape_only_bridge():
    class SpyHalaArrayFromData:
        def __init__(self):
            self.argtypes = None
            self.restype = None
            self.calls = []

        def __call__(self, data_ptr, ndim, shape, dtype):
            ndim_value = int(getattr(ndim, "value", ndim))
            dtype_value = int(getattr(dtype, "value", dtype))
            logical_shape = tuple(int(shape[index]) for index in range(ndim_value))
            logical_size = int(np.prod(logical_shape, dtype=np.int64))
            ctype = np.ctypeslib.as_ctypes_type(np.float64)
            flat = np.ctypeslib.as_array(
                ctypes.cast(data_ptr, ctypes.POINTER(ctype)),
                shape=(logical_size,),
            )
            self.calls.append(
                {
                    "data_ptr": ctypes.cast(data_ptr, ctypes.c_void_p).value,
                    "shape": logical_shape,
                    "dtype": dtype_value,
                    "payload": flat.copy().reshape(logical_shape),
                }
            )
            return ctypes.pointer(hala_linalg_abi._HalaArray())

    spy_hala_array_from_data = SpyHalaArrayFromData()
    fake_lib = SimpleNamespace(hala_array_from_data=spy_hala_array_from_data)
    base = np.arange(12, dtype=np.float64).reshape(3, 4)
    view = base[:, ::2]

    assert view.flags.c_contiguous is False

    handle, bridged = hala_linalg_abi.native_array_from_numpy(fake_lib, view)

    assert bool(handle)
    assert bridged.flags.c_contiguous is True
    assert bridged.shape == view.shape
    assert bridged.dtype == view.dtype
    assert np.shares_memory(bridged, view) is False
    np.testing.assert_array_equal(bridged, view)

    assert len(spy_hala_array_from_data.calls) == 1
    assert spy_hala_array_from_data.argtypes == [
        ctypes.c_void_p,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_int64),
        ctypes.c_int32,
    ]
    assert spy_hala_array_from_data.restype == ctypes.POINTER(hala_linalg_abi._HalaArray)

    call = spy_hala_array_from_data.calls[0]
    assert call["shape"] == view.shape
    assert call["dtype"] == hala_linalg_abi._numpy_to_hala_dtype(view.dtype)
    assert call["data_ptr"] == bridged.ctypes.data
    assert call["data_ptr"] != view.ctypes.data
    np.testing.assert_array_equal(call["payload"], view)


def test_matrix_function_backend_report_tracks_native_symbol_readiness():
    report = matrix_function_backend_report()

    assert report["public_surface_module"] == "hala.linalg"
    assert report["bridge_entrypoint"] == "hala._c_bridge._get_lib"
    assert report["result_object"] == "MatrixFunctionResult"
    assert report["evidence_object"] == "MatrixFunctionEvidence"
    assert report["method_symbol_routes"]["expm"] == "hala_expm"
    assert report["method_symbol_routes"]["powm"] == "hala_powm"
    assert report["method_symbol_routes"]["logm"] == "hala_logm"
    assert report["method_symbol_routes"]["sinm"] == "hala_sinm"
    assert report["method_symbol_routes"]["cosm"] == "hala_cosm"
    assert report["method_symbol_routes"]["sqrtm"] == "hala_sqrtm"
    assert set(report["shared_surface_aliases"]) == {"hala.numeric", "hala.numeric.linalg", "hala.linalg"}
    assert set(report["ctypes_ready_methods"]).issubset(set(report["method_symbol_routes"]))
    assert set(report["python_fallback_methods"]).issubset(set(report["method_symbol_routes"]))


def test_dense_linalg_foundation_packet_tracks_frozen_contract_surface():
    packet = dense_linalg_foundation_packet()

    assert packet.packet == "P1-LINALG-FOUNDATION-001"
    assert packet.stage == "foundation_freeze"
    assert packet.version_semantics == "dense-linalg.foundation.v1"
    assert packet.frozen_objects == (
        "matrix_property_archive",
        "layout_descriptor",
        "workspace_budget_table",
        "result_validation_report",
    )
    assert packet.public_capabilities[:8] == (
        "lu",
        "qr",
        "cholesky",
        "ldl",
        "svd",
        "solve",
        "lstsq",
        "det",
    )
    assert tuple(case.case_id for case in packet.acceptance_cases) == (
        "dense_teaching_lu_3x3",
        "dense_research_qr_hilbert_4",
        "dense_research_cholesky_spd_4",
        "dense_research_ldl_indefinite_3",
        "dense_research_svd_rank_drop_4x3",
        "dense_research_eigh_symmetric_3",
        "dense_loading_solve_rhs_bundle",
        "dense_loading_lstsq_tall_bundle",
    )
    assert packet.asset_paths == (
        "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
        "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
        "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json",
    )
    assert packet.diagnostics[0].code == "HALA_LINALG_FOUNDATION_FROZEN"
    assert tuple(item.code for item in packet.diagnostics).count(
        "HALA_LINALG_EXTERNAL_REFERENCE_FROZEN"
    ) == 3


def test_dense_linalg_rust_resource_surface_pins_foundation_exports():
    cargo_manifest = (ROOT / "rsrc" / "hala-linalg" / "Cargo.toml").read_text(encoding="utf-8")
    rust_source = (ROOT / "rsrc" / "hala-linalg" / "src" / "lib.rs").read_text(encoding="utf-8")

    assert 'name = "hala-linalg"' in cargo_manifest
    assert 'pub const HALA_DENSE_LINALG_FOUNDATION_PACKET: &str = "P1-LINALG-FOUNDATION-001";' in rust_source
    assert 'pub const HALA_DENSE_LINALG_WORKSPACE_ENTRY_ID: &str = "workspace_entry.dense_linalg_core";' in rust_source
    assert "pub fn hala_dense_linalg_foundation_contracts()" in rust_source
    assert "pub fn hala_dense_linalg_assets()" in rust_source
    assert "pub fn hala_dense_linalg_workspace_entry()" in rust_source
    assert "fn test_dense_linalg_foundation_contracts()" in rust_source


def test_workspace_budget_table_prefers_native_foundation_symbol_when_available(monkeypatch):
    calls = []

    def normalize_native_value(value):
        if hasattr(value, "value"):
            return int(value.value)
        if isinstance(value, bytes):
            return int.from_bytes(value, byteorder="little", signed=False)
        return int(value)

    class FakeWorkspaceBudget:
        def __call__(self, operation, rows, cols, nrhs, strategy):
            values = tuple(
                normalize_native_value(value)
                for value in (operation, rows, cols, nrhs, strategy)
            )
            calls.append(values)
            return {1: 160, 2: 320}[values[-1]]

    fake_budget = FakeWorkspaceBudget()

    class FakeBridge:
        hala_linalg_workspace_budget_bytes = fake_budget

    monkeypatch.setattr(
        hala_linalg_foundation_module,
        "load_dense_linalg_bridge",
        lambda: FakeBridge(),
    )

    table = workspace_budget_table(
        "solve",
        np.eye(3, dtype=np.float64),
        rhs=np.ones((3, 2), dtype=np.float64),
        strategy="optimal",
    )

    assert calls == [
        (5, 3, 3, 2, 1),
        (5, 3, 3, 2, 2),
    ]
    assert table.minimal_workspace_bytes == 160
    assert table.recommended_workspace_bytes == 320
    assert table.result_storage_bytes == 48
    assert table.peak_workspace_bytes == 488


def test_dense_linalg_foundation_packet_reports_missing_native_budget_symbol(monkeypatch):
    monkeypatch.setattr(
        hala_linalg_foundation_module,
        "load_dense_linalg_bridge",
        lambda: object(),
    )

    packet = dense_linalg_foundation_packet()

    assert len(packet.diagnostics) == 5
    diagnostic = next(
        item
        for item in packet.diagnostics
        if item.code == "HALA_LINALG_FOUNDATION_NATIVE_SYMBOL_MISSING"
    )
    assert diagnostic.code == "HALA_LINALG_FOUNDATION_NATIVE_SYMBOL_MISSING"
    assert diagnostic.context == {"symbol": "hala_linalg_workspace_budget_bytes"}
    assert tuple(item.code for item in packet.diagnostics).count(
        "HALA_LINALG_EXTERNAL_REFERENCE_FROZEN"
    ) == 3


def test_result_validation_report_tracks_solve_residual_contract():
    matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64)
    rhs = np.array([9.0, 8.0], dtype=np.float64)
    solution = np.linalg.solve(matrix, rhs)

    report = result_validation_report("solve", matrix, solution, rhs=rhs)
    failed_report = result_validation_report("solve", matrix, solution + np.array([0.5, 0.0]), rhs=rhs)

    assert report.validation_mode is hala_linalg_foundation_module.DenseValidationMode.RESIDUAL
    assert report.passed is True
    assert report.metrics["residual_norm"] <= report.thresholds["residual_norm"]
    assert failed_report.passed is False
    assert failed_report.metrics["residual_norm"] > failed_report.thresholds["residual_norm"]


def test_numeric_surface_reuses_shared_dense_linalg_facade():
    matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=np.float64)
    rhs = np.array([9.0, 8.0], dtype=np.float64)
    rotation = np.array([[0.0, -1.0], [1.0, 0.0]], dtype=np.float64)

    np.testing.assert_allclose(hala_numeric_module.solve(matrix, rhs).data, solve(matrix, rhs).data, atol=1e-10)
    np.testing.assert_allclose(hala_numeric_module.qr(matrix)[0].data, qr(matrix)[0].data, atol=1e-10)
    np.testing.assert_allclose(np.sort_complex(hala_numeric_module.eig(rotation)[0].data), np.sort_complex(eig(rotation)[0].data), atol=1e-10)
    np.testing.assert_allclose(hala_numeric_module.matrix_power(matrix, 2).data, matrix_power(matrix, 2).data, atol=1e-10)
    np.testing.assert_allclose(hala_numeric_module.expm(rotation).data, expm(rotation).data, atol=1e-10)
    np.testing.assert_allclose(hala_numeric_module.logm(np.eye(2, dtype=np.float64)).data, logm(np.eye(2, dtype=np.float64)).data, atol=1e-10)
    np.testing.assert_allclose(hala_numeric_module.sqrtm(np.eye(2, dtype=np.float64)).data, sqrtm(np.eye(2, dtype=np.float64)).data, atol=1e-10)


def test_matrix_function_identities_are_stable_on_small_dense_inputs():
    identity = np.eye(2, dtype=np.float64)
    zero = np.zeros((2, 2), dtype=np.float64)

    np.testing.assert_allclose(expm(zero).data, identity, atol=1e-10)
    np.testing.assert_allclose(logm(identity).data, zero, atol=1e-10)
    np.testing.assert_allclose(sqrtm(identity).data, identity, atol=1e-10)


def test_matrix_function_closed_forms_match_reference_cases():
    generator = np.array([[0.0, -1.0], [1.0, 0.0]], dtype=np.float64)
    diagonal_log = np.diag([1.0, np.e]).astype(np.float64)
    diagonal_sqrt = np.diag([1.0, 4.0]).astype(np.float64)

    exp_result = expm(generator).data
    log_result = logm(diagonal_log).data
    sqrt_result = sqrtm(diagonal_sqrt).data

    np.testing.assert_allclose(
        exp_result,
        np.array([[np.cos(1.0), -np.sin(1.0)], [np.sin(1.0), np.cos(1.0)]], dtype=np.float64),
        atol=1e-8,
    )
    np.testing.assert_allclose(log_result, np.diag([0.0, 1.0]), atol=1e-8)
    np.testing.assert_allclose(sqrt_result, np.diag([1.0, 2.0]), atol=1e-8)


def test_matrix_function_return_result_preserves_legacy_payload_and_evidence():
    zero = np.zeros((2, 2), dtype=np.float64)
    legacy = expm(zero)
    result = expm(zero, return_result=True)

    assert isinstance(result, MatrixFunctionResult)
    np.testing.assert_allclose(result.result, legacy.data)
    np.testing.assert_allclose(result.to_legacy().data, legacy.data)
    assert result.backend in {"python", "c_ctypes"}
    assert result.evidence.scaling_squarings >= 0
    assert result.evidence.pade_order >= 0
    assert np.isfinite(result.evidence.frobenius_residual)
    assert np.isfinite(result.evidence.spectral_norm_est)
    assert result.describe_result(name="f").shape == (2, 2)
    assert result.device_buffer(name="f").storage_kind == "dense"


def test_matrix_function_extended_public_surface_matches_reference_cases():
    diagonal = np.diag([1.0, 4.0]).astype(np.float64)
    generator = np.array([[0.0, -1.0], [1.0, 0.0]], dtype=np.float64)

    np.testing.assert_allclose(powm(diagonal, 0.5).data, np.diag([1.0, 2.0]), atol=1e-8)
    np.testing.assert_allclose(
        sinm(generator).data,
        np.array([[0.0, -np.sinh(1.0)], [np.sinh(1.0), 0.0]], dtype=np.float64),
        atol=1e-8,
    )
    np.testing.assert_allclose(
        cosm(generator).data,
        np.cosh(1.0) * np.eye(2, dtype=np.float64),
        atol=1e-8,
    )
    pow_result = powm(diagonal, 0.5, return_result=True)
    assert isinstance(pow_result, MatrixFunctionResult)
    np.testing.assert_allclose(pow_result.result, np.diag([1.0, 2.0]), atol=1e-8)


def test_matrix_exponential_preserves_complex_inputs():
    value = np.array([[1.0j]], dtype=np.complex128)
    result = expm(value).data

    np.testing.assert_allclose(result, np.array([[np.exp(1.0j)]], dtype=np.complex128), atol=1e-10)


def test_linalg_abi_header_pins_eig_and_qr_contracts():
    header = (ROOT / "csrc" / "include" / "hala_linalg.h").read_text(encoding="utf-8")

    assert "#define HALA_EIG_NATIVE_CONTRACT_SYMMETRIC_REAL_ONLY 1" in header
    assert "#define HALA_QR_NATIVE_MODE_COMPLETE_ONLY 1" in header
    assert "#define HALA_QR_NATIVE_WIDE_MATRIX_SUPPORTED 1" in header


def test_linalg_foundation_header_exports_frozen_native_contract():
    header = (ROOT / "csrc" / "include" / "hala_linalg_foundation.h").read_text(encoding="utf-8")

    assert "#define HALA_LINALG_FOUNDATION_TAG_CAPACITY 48" in header
    assert "typedef struct hala_linalg_layout_descriptor" in header
    assert "typedef struct hala_linalg_matrix_property_archive" in header
    assert "typedef struct hala_linalg_workspace_budget_table" in header
    assert "typedef struct hala_linalg_result_validation_report" in header
    assert "hala_linalg_budget_operation_name" in header
    assert "hala_linalg_result_storage_bytes" in header
    assert "hala_linalg_layout_descriptor_init" in header
    assert "hala_linalg_matrix_property_archive_init" in header
    assert "hala_linalg_workspace_budget_table_init" in header
    assert "hala_linalg_validation_report_lu_init" in header
    assert "hala_linalg_validation_report_lstsq_init" in header


def test_general_eig_stays_on_numpy_fallback_until_native_contract_is_fixed():
    rotation = np.array([[0.0, -1.0], [1.0, 0.0]], dtype=np.float64)
    original = hala_linalg_module._native_eig

    def fail_native(*args, **kwargs):
        raise AssertionError("general eig should not call the native path yet")

    hala_linalg_module._native_eig = fail_native
    try:
        values, vectors = eig(rotation)
    finally:
        hala_linalg_module._native_eig = original

    np.testing.assert_allclose(np.sort_complex(values.data), np.array([-1.0j, 1.0j]))
    np.testing.assert_allclose(rotation @ vectors.data, vectors.data @ np.diag(values.data), atol=1e-8)


def test_symmetric_real_eigh_consumes_native_path_when_native_eig_returns_a_result(monkeypatch):
    symmetric = np.array([[2.0, 1.0], [1.0, 3.0]], dtype=np.float64)
    numpy_values, numpy_vectors = np.linalg.eigh(symmetric)
    expected_values = numpy_values[::-1].copy()
    expected_vectors = numpy_vectors[:, ::-1].copy()
    calls = []

    def fake_native_eig(a, *, symmetric):
        calls.append((np.array(a, copy=True), symmetric))
        return {
            "values": expected_values.copy(),
            "vectors": expected_vectors.copy(),
        }

    monkeypatch.setattr(hala_linalg_module, "_native_eig", fake_native_eig)

    values, vectors = eigh(symmetric)

    assert len(calls) == 1
    np.testing.assert_allclose(calls[0][0], symmetric, atol=0.0)
    assert calls[0][1] is True
    assert np.allclose(expected_values, numpy_values) is False
    np.testing.assert_allclose(values.data, expected_values, atol=1e-8)
    np.testing.assert_allclose(vectors.data, expected_vectors, atol=1e-8)
    np.testing.assert_allclose(symmetric @ vectors.data, vectors.data @ np.diag(values.data), atol=1e-8)


def test_symmetric_real_eigh_falls_back_to_numpy_when_native_eig_returns_none(monkeypatch):
    symmetric = np.array([[2.0, 1.0], [1.0, 3.0]], dtype=np.float64)
    expected_values, expected_vectors = np.linalg.eigh(symmetric)
    calls = []

    def fake_native_eig(a, *, symmetric):
        calls.append((np.array(a, copy=True), symmetric))
        return None

    monkeypatch.setattr(hala_linalg_module, "_native_eig", fake_native_eig)

    values, vectors = eigh(symmetric)
    result = eigh(symmetric, return_result=True)

    assert len(calls) == 2
    np.testing.assert_allclose(calls[0][0], symmetric, atol=0.0)
    assert calls[0][1] is True
    np.testing.assert_allclose(calls[1][0], symmetric, atol=0.0)
    assert calls[1][1] is True
    np.testing.assert_allclose(values.data, expected_values, atol=1e-8)
    np.testing.assert_allclose(vectors.data, expected_vectors, atol=1e-8)
    np.testing.assert_allclose(result.values, expected_values, atol=1e-8)
    np.testing.assert_allclose(result.vectors, expected_vectors, atol=1e-8)
    np.testing.assert_allclose(result.to_legacy()[0], values.data, atol=1e-8)
    np.testing.assert_allclose(result.to_legacy()[1], vectors.data, atol=1e-8)
    np.testing.assert_allclose(symmetric @ vectors.data, vectors.data @ np.diag(values.data), atol=1e-8)


def test_norm_ord_negative_one_uses_native_shortcut_and_keeps_numpy_semantics():
    original = hala_linalg_module._native_scalar
    calls = []

    def fake_native_scalar(function_name, a, *, ord_value=None, ndim=2, square=False):
        calls.append((function_name, ord_value))
        if ord_value == -1:
            return float(np.linalg.norm(np.asarray(a), ord=-1))
        return 123.0

    hala_linalg_module._native_scalar = fake_native_scalar
    try:
        one_norm = hala_linalg_module.norm(np.array([[1.0, 2.0], [3.0, 4.0]]), ord=1)
        vector_negative_one = hala_linalg_module.norm(np.array([2.0, -3.0, 4.0]), ord=-1)
        matrix_negative_one = hala_linalg_module.norm(np.array([[1.0, 10.0], [2.0, 3.0]]), ord=-1)
    finally:
        hala_linalg_module._native_scalar = original

    assert one_norm == 123.0
    assert calls == [("hala_norm", 1), ("hala_norm", -1), ("hala_norm", -1)]
    np.testing.assert_allclose(vector_negative_one, np.linalg.norm(np.array([2.0, -3.0, 4.0]), ord=-1), atol=1e-8)
    np.testing.assert_allclose(
        matrix_negative_one,
        np.linalg.norm(np.array([[1.0, 10.0], [2.0, 3.0]]), ord=-1),
        atol=1e-8,
    )


def test_qr_wide_matrix_shape_contract_and_reconstruction():
    matrix = np.array([[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]], dtype=np.float64)

    reduced_q, reduced_r = qr(matrix, mode="reduced")
    complete_q, complete_r = qr(matrix, mode="complete")

    assert reduced_q.data.shape == (2, 2)
    assert reduced_r.data.shape == (2, 3)
    assert complete_q.data.shape == (2, 2)
    assert complete_r.data.shape == (2, 3)
    np.testing.assert_allclose(reduced_q.data @ reduced_r.data, matrix, atol=1e-8)
    np.testing.assert_allclose(complete_q.data @ complete_r.data, matrix, atol=1e-8)
