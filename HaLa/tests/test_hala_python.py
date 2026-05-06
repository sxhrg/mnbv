"""Smoke tests for the retained public package surface."""

import importlib
import os
import subprocess
import sys
from dataclasses import replace
from pathlib import Path
from unittest.mock import patch

import numpy as np
import pytest

import hala
import hala.numeric as numeric
import hala.fem.foundation as fem_foundation
import hala.text.foundation as text_foundation
from hala.core import (
    BackendType,
    Config,
    FragmentationStats,
    NativeDeviceBuffer,
    PagePoolConfig,
    PrecisionType,
    capture_global_fragmentation_stats,
    create_dense_array_from_device_buffer,
    create_native_device_buffer,
    create_native_device_buffer_from_array,
    get_config,
    memory_contract_packet,
    native_device_buffer_to_array,
    native_memory_available,
    page_pool_default_config,
    reset_config,
    set_config,
)

ROOT = Path(__file__).resolve().parents[1]


def test_top_level_exports_are_current():
    assert hala.__version__ == "0.2.0.dev0"
    assert "dl" in hala.__all__
    assert "fft" in hala.__all__
    assert "numeric" in hala.__all__
    assert "optim" in hala.__all__
    assert "quantum" in hala.__all__
    assert callable(hala.native_backends)
    assert callable(hala.c_accelerated)
    assert callable(hala.foundation_manifest)
    assert callable(hala.data_directory_database_manifest)
    assert callable(hala.publish_offline_delivery_manifest)
    assert callable(hala.master_application_integration_manifest)


def test_native_backend_probe_shape():
    backends = hala.native_backends()
    assert set(backends) == {"c_pybind", "c_ctypes", "rust", "zig"}
    assert all(isinstance(value, bool) for value in backends.values())
    assert isinstance(hala.c_accelerated(), bool)


def test_ctypes_bridge_exposes_matfunc_symbols_when_available():
    if not hala.native_backends()["c_ctypes"]:
        return

    from hala._c_bridge import _get_lib

    lib = _get_lib()
    assert lib is not None
    for name in (
        "hala_expm",
        "hala_logm",
        "hala_sqrtm",
        "hala_powm",
        "hala_sinm",
        "hala_cosm",
        "hala_matfunc",
        "hala_matfunc_result_free",
    ):
        assert hasattr(lib, name)


def test_config_roundtrip_without_optional_dependencies():
    cfg = Config()
    cfg.backend = BackendType.PYTHON
    cfg.numeric.precision = PrecisionType.DOUBLE
    cfg.numeric.parallel = True

    payload = cfg.to_dict()

    assert payload["backend"] == "python"
    assert payload["numeric"]["precision"] == "double"
    assert payload["numeric"]["parallel"] is True


def test_global_config_hooks():
    original = get_config()
    custom = Config()
    custom.backend = BackendType.PYTHON

    set_config(custom)
    assert get_config().backend is BackendType.PYTHON

    reset_config()
    assert isinstance(get_config(), Config)

    set_config(original)


def test_numeric_surface_imports_cleanly():
    numeric = hala.numeric

    assert callable(numeric.interp1d)
    assert callable(numeric.spline)
    assert callable(numeric.polyfit)
    assert callable(numeric.dense_vector_copy)
    assert callable(numeric.dense_vector_scal)
    assert callable(numeric.dense_vector_axpy)
    assert callable(numeric.precision_family_declaration)
    assert callable(numeric.reference_comparison_archive)
    assert callable(numeric.float_model_foundation_packet)
    assert callable(numeric.error_propagation_foundation_packet)
    assert callable(numeric.matfunc_foundation_packet)
    assert callable(numeric.matrix_function_backend_report)
    assert callable(numeric.random_foundation_packet)
    assert callable(numeric.numeric_dense_core_packet)
    assert callable(numeric.numeric_simd_state)
    assert callable(numeric.RandomStream)
    assert callable(numeric.CubicSpline)
    assert callable(numeric.DoubleDouble)
    assert callable(numeric.simd_fallback_statement)
    assert callable(numeric.parameter_sweep)
    assert numeric.SeriesParameterScanReplaySnapshot is numeric.SeriesParameterScanSnapshot
    assert callable(numeric.powm)
    assert callable(numeric.sinm)
    assert callable(numeric.cosm)


def test_numeric_dense_core_packet_and_simd_controls_are_public():
    packet = hala.numeric.numeric_dense_core_packet()
    original_state = hala.numeric.numeric_simd_state()

    assert packet.packet == "P1-NUMERIC-001"
    assert packet.simd_state.mode == original_state.mode
    assert "tests/numeric/test_dispatch.cpp" in packet.acceptance_entrypoints
    assert isinstance(packet.smoke_tests, tuple)

    try:
        auto_state = hala.numeric.set_numeric_simd_mode(hala.numeric.NumericSimdMode.AUTO)
        assert isinstance(auto_state, hala.numeric.NumericSimdState)

        for invalid_mode in ("bogus", hala.numeric.NumericSimdMode.UNAVAILABLE):
            try:
                hala.numeric.set_numeric_simd_mode(invalid_mode)
            except ValueError:
                pass
            else:  # pragma: no cover - regression guard
                raise AssertionError(f"set_numeric_simd_mode({invalid_mode!r}) should reject invalid modes")
    finally:
        if original_state.mode in (
            hala.numeric.NumericSimdMode.AUTO,
            hala.numeric.NumericSimdMode.FORCE_SCALAR,
        ):
            hala.numeric.set_numeric_simd_mode(original_state.mode)


def test_symbolic_surface_imports_cleanly():
    symbolic = hala.symbolic

    assert callable(symbolic.hala_symbolic_foundation_packet)
    assert callable(symbolic.hala_symbolic_surface_packet)
    assert callable(symbolic.hala_symbolic_expression_object)
    assert callable(symbolic.hala_symbolic_shared_subexpression_index)
    assert callable(symbolic.hala_symbolic_asset_bundle)
    assert callable(symbolic.hala_symbolic_assets)


def test_parallel_surface_imports_cleanly():
    parallel = hala.parallel

    assert hasattr(parallel, "Future")
    assert hasattr(parallel, "MapReduceJob")
    assert callable(parallel.hala_parallel_scheduler_foundation_packet)
    assert callable(parallel.hala_parallel_scheduler_foundation_manifest)
    assert callable(parallel.hala_parallel_scheduler_workflow_runtime)
    assert callable(parallel.hala_parallel_scheduler_runtime_archives)


def test_core_memory_surface_imports_cleanly():
    packet = memory_contract_packet()
    config = page_pool_default_config()
    stats = capture_global_fragmentation_stats()

    assert packet["packet"] == "P1-MEMORY-CONTRACTS-001"
    assert isinstance(packet["native_available"], bool)
    assert isinstance(config, PagePoolConfig)
    assert isinstance(stats, FragmentationStats)
    assert NativeDeviceBuffer.__name__ == "NativeDeviceBuffer"
    assert callable(create_native_device_buffer)
    assert callable(create_native_device_buffer_from_array)
    assert callable(create_dense_array_from_device_buffer)
    assert callable(native_device_buffer_to_array)
    assert isinstance(native_memory_available(), bool)


def test_matrix_explicit_native_device_buffer_roundtrip():
    try:
        matrix = hala.numeric.Matrix([[1.0, 2.0], [3.0, 4.0]])
        buffer = matrix.to_native_device_buffer(device_kind="cuda", device_id=0)
    except RuntimeError:
        return

    restored = hala.numeric.Matrix.from_native_device_buffer(
        buffer,
        shape=(2, 2),
        dtype=float,
    )
    assert isinstance(buffer, NativeDeviceBuffer)
    assert np.allclose(restored.data, matrix.data)
    assert callable(matrix.upload_to_native_device_buffer)
    assert callable(matrix.download_from_native_device_buffer)


def test_dl_surface_imports_cleanly():
    dl = hala.dl

    assert callable(dl.relu)
    assert callable(dl.sigmoid)
    assert callable(dl.softmax)
    assert callable(dl.mse_loss)
    assert callable(dl.cross_entropy)
    assert callable(dl.batch_norm)
    assert callable(dl.random_crop)
    assert callable(dl.Dense)
    assert callable(dl.Sequential)
    assert callable(dl.SGD)
    assert callable(dl.Adam)


def test_signal_and_sparse_result_types_are_public():
    import hala.ml.classification as ml_classification
    import hala.ml.regression as ml_regression

    assert hasattr(hala.ml, "ClassificationResult")
    assert hasattr(hala.ml, "RegressionResult")
    assert hasattr(ml_classification, "ClassificationResult")
    assert hasattr(ml_regression, "RegressionResult")
    assert hasattr(hala.signal, "FilterCoefficients")
    assert hasattr(hala.signal, "WaveletPacketNode")
    assert hasattr(hala.linalg, "CPTensor")
    assert hasattr(hala.linalg, "CPDecompositionResult")
    assert hasattr(hala.linalg, "DirectSolveResult")
    assert hasattr(hala.linalg, "LeastSquaresResult")
    assert hasattr(hala.linalg, "TensorCompletionResult")
    assert hasattr(hala.linalg, "TTDecompositionResult")
    assert hasattr(hala.linalg, "TuckerDecompositionResult")
    assert hasattr(hala.sparse, "DirectSolveResult")
    assert hasattr(hala.sparse, "IterativeSolveResult")


def test_python_surface_packets_and_fft_compatibility_are_public():
    fft = hala.fft
    packet_functions = (
        hala.numeric.numeric_surface_packet,
        hala.ode.ode_surface_packet,
        hala.optim.optim_surface_packet,
        hala.signal.signal_surface_packet,
        hala.image.image_surface_packet,
        hala.geometry.geometry_surface_packet,
        hala.visualization.visualization_surface_packet,
        hala.symbolic.hala_symbolic_surface_packet,
        fft.fft_surface_packet,
    )

    assert callable(fft.fft)
    assert callable(fft.fft_foundation_packet)
    assert callable(fft.power_spectrum)

    for packet_fn in packet_functions:
        packet = packet_fn()
        assert packet.selected_backend in {"python", "c_ctypes"}
        assert packet.fallback_backend == "python"
        assert isinstance(packet.available_backends, dict)
        assert set(packet.available_backends) == {"c_ctypes", "c_pybind", "rust", "zig"}
        assert isinstance(packet.native_library_loaded, bool)
        assert isinstance(packet.operations, tuple)
        assert isinstance(packet.diagnostics, tuple)


def test_float_model_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.float_model_foundation_packet()

    assert packet.packet == "P1-FLOAT-MODEL-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.float_model.foundation.v1"
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "reference_comparison_archive" in packet.formal_objects


def test_float_model_diagnostic_exports_are_public():
    import hala.numeric as numeric

    exported_symbols = (
        "FloatModelDiagnosticSnapshot",
        "FloatModelWarningLevel",
        "FloatModelWarningSnapshot",
        "float_model_diagnostic_snapshot",
        "float_model_warning_snapshot",
    )

    for symbol in exported_symbols:
        assert hasattr(numeric, symbol)
        assert symbol in numeric.__all__


def test_float_model_foundation_packet_freezes_acceptance_report(monkeypatch):
    import hala.numeric.float_model as float_model

    monkeypatch.setattr(float_model, "_native_round_snapshot_average_ns", lambda iterations=4096: 10_000_000)

    packet = float_model.float_model_foundation_packet()
    live_report = float_model.float_model_acceptance_report(packet, use_runtime_probes=True)

    assert packet.acceptance_report.passed is True
    assert any(
        gate.gate_id == "round_mode_snapshot_budget_gate" and not gate.passed
        for gate in live_report.gate_results
    )


def test_error_propagation_foundation_packet_freezes_acceptance_report(monkeypatch):
    import hala.numeric.error_propagation as error_propagation

    packet = error_propagation.error_propagation_foundation_packet()
    perf_counter_values = iter((1_000_000_000, 1_000_000_000 + error_propagation._PERFORMANCE_CAPTURE_BUDGET_NS + 1))

    monkeypatch.setattr(
        error_propagation,
        "error_propagation_live_alignment",
        lambda: packet.native_alignment,
    )
    monkeypatch.setattr(
        error_propagation.time,
        "perf_counter_ns",
        lambda: next(perf_counter_values),
    )

    live_report = error_propagation.error_propagation_acceptance_report(use_runtime_probes=True)

    assert packet.acceptance_report.passed is True
    assert live_report.passed is False
    assert live_report.performance_pass is False
    assert any(
        gate.gate_id == "tracker_capture_budget_gate" and gate.passed is False
        for gate in live_report.gate_results
    )


def test_error_propagation_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.error_propagation_foundation_packet()

    assert packet.packet == "P1-ERROR-PROPAGATION-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.error_propagation.foundation.v1"
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "error_propagation_tracker" in packet.formal_objects


def test_error_propagation_formal_objects_and_entrypoints_are_public():
    import hala.numeric as numeric

    exported_symbols = (
        "AcceptanceDimension",
        "FoundationStage",
        "StabilityLevel",
        "ErrorBudgetTable",
        "ConditionAmplificationRecord",
        "StabilityDiagnosticCard",
        "DistortionEvidence",
        "DistortionEvidencePack",
        "ErrorPropagationTrackerSnapshot",
        "error_propagation_foundation_packet",
        "error_propagation_acceptance_report",
        "error_propagation_workspace_entry",
    )

    for symbol in exported_symbols:
        assert hasattr(numeric, symbol)
        assert symbol in numeric.__all__


def test_multiprecision_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.multiprecision_foundation_packet()

    assert packet.packet == "P1-MULTIPRECISION-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.multiprecision.foundation.v1"
    assert packet.surface_packet.surface == "numeric_multiprecision"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "promotion_strategy_card_record" in packet.formal_objects
    assert "hala.numeric.DoubleDouble" in packet.public_capabilities
    assert len(packet.route_contracts) == 3
    assert len(packet.template_assets) == 2
    assert packet.public_sample_packages == ("multiprecision_public_samples",)
    assert packet.project_engineering_package.package_id == "project_package.multiprecision_foundation"
    assert packet.report_archive.archive_id == "report_archive.multiprecision_foundation"


def test_multiprecision_formal_objects_and_entrypoints_are_public():
    exported_symbols = (
        "MultiprecisionStage",
        "MultiprecisionGateDimension",
        "MultiprecisionSessionSummary",
        "PrecisionSwitchTraceArchive",
        "PromotionStrategyCardRecord",
        "TrustedResultArchive",
        "MultiprecisionWorkspaceEntry",
        "multiprecision_foundation_packet",
        "multiprecision_acceptance_report",
        "multiprecision_workspace_entry",
    )

    for symbol in exported_symbols:
        assert hasattr(numeric, symbol)
        assert symbol in numeric.__all__


def test_rootfind_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.rootfind_foundation_packet()

    assert packet.packet == "P1-ROOTFIND-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.rootfind.foundation.v1"
    assert packet.surface_packet.surface == "numeric_rootfind"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "root_candidate_set" in packet.formal_objects
    assert "hala.numeric.RootSet" in packet.public_capabilities
    assert packet.workspace_entry.entry_id == "workspace_entry.numeric_rootfind_foundation"
    assert packet.benchmark_reference_package.package_id == "benchmark_reference.rootfind_foundation"


def test_quadrature_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.quadrature_foundation_packet()

    assert packet.packet == "P1-QUADRATURE-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.quadrature.foundation.v1"
    assert packet.surface_packet.surface == "numeric_quadrature"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "integration_domain_object" in packet.formal_objects
    assert packet.workspace_entry.entry_id == "workspace_entry.numeric_quadrature_foundation"
    assert packet.diagnostic_cache_pack.pack_id == "quadrature_diagnostic_cache_pack"
    assert [item.code for item in packet.diagnostics].count("HALA_QUADRATURE_PROBE_COMPLETE") == 1


def test_diff_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.diff_foundation_packet()

    assert packet.packet == "P1-DIFF-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.diff.foundation.v1"
    assert packet.surface_packet.surface == "numeric_diff"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "difference_template_archive" in packet.formal_objects
    assert packet.workspace_entry.entry_id == "workspace_entry.numeric_diff_foundation"
    assert packet.diagnostic_cache_pack.pack_id == "diff_diagnostic_cache_pack"
    assert [item.code for item in packet.diagnostics].count("HALA_DIFF_PROBE_COMPLETE") == 1


def test_random_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.random_foundation_packet()

    assert packet.packet == "P1-RANDOM-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.random.foundation.v1"
    assert packet.surface_packet.surface == "numeric_random"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "random_stream_object" in packet.formal_objects
    assert "hala.numeric.random_foundation_packet" in packet.public_capabilities
    assert packet.workspace_entry.entry_id == "workspace_entry.numeric_random_foundation"
    assert packet.project_engineering_package.package_id == "project_package.random_foundation"
    assert packet.report_archive.archive_id == "report_archive.random_foundation"
    assert [item.code for item in packet.diagnostics].count("HALA_RANDOM_PROBE_COMPLETE") == 1


def test_series_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.series_foundation_packet()

    assert packet.packet == "P1-SERIES-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.series.foundation.v1"
    assert packet.surface_packet.surface == "numeric_series"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "series_term_cache" in packet.formal_objects
    assert packet.workspace_entry.entry_id == "workspace_entry.numeric_series_foundation"
    assert packet.project_engineering_package.package_id == "project_package.series_foundation"
    assert packet.report_archive.archive_id == "report_archive.series_foundation"
    assert packet.parameter_scan_snapshot.snapshot_id == "scan_snapshot.series_foundation"
    assert [item.code for item in packet.diagnostics].count("HALA_SERIES_PROBE_COMPLETE") == 1


def test_matfunc_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.matfunc_foundation_packet()

    assert packet.packet == "P1-MATFUNC-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.matfunc.foundation.v1"
    assert packet.surface_packet.surface == "numeric_matfunc"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "matrix_function_request_record" in packet.formal_objects
    assert "hala.numeric.matfunc_foundation_packet" in packet.public_capabilities
    assert "hala.numeric.powm" in packet.public_capabilities
    assert "hala.numeric.sinm" in packet.public_capabilities
    assert "hala.numeric.cosm" in packet.public_capabilities
    assert "hala.linalg.MatrixFunctionResult" in packet.public_capabilities
    assert packet.workspace_entry.entry_id == "workspace_entry.numeric_matfunc_foundation"
    assert packet.project_engineering_package.package_id == "project_package.matfunc_foundation"
    assert packet.report_archive.archive_id == "report_archive.matfunc_foundation"
    assert packet.parameter_scan_snapshot.snapshot_id == "scan_snapshot.matfunc_foundation"
    assert packet.benchmark_reference_pack.pack_id == "benchmark_pack.matfunc_foundation"


def test_units_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.units_foundation_packet()

    assert packet.packet == "P1-UNITS-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.units.foundation.v1"
    assert packet.surface_packet.surface == "numeric_units"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "unit_system_registry" in packet.formal_objects
    assert "hala.numeric.Unit" in packet.public_capabilities


def test_interval_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.interval_foundation_packet()

    assert packet.packet == "P1-INTERVAL-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.interval.foundation.v1"
    assert packet.surface_packet.surface == "numeric_interval"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "trusted_assertion_card" in packet.formal_objects
    assert "hala.numeric.Interval" in packet.public_capabilities


def test_units_foundation_packet_is_public_and_quantified():
    packet = hala.numeric.units_foundation_packet()

    assert packet.packet == "P1-UNITS-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.numeric.units.foundation.v1"
    assert packet.surface_packet.surface == "numeric_units"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report is not None
    assert packet.acceptance_report.passed is True
    assert "dimension_constraint_card" in packet.formal_objects
    assert "hala.numeric.Unit" in packet.public_capabilities
    assert packet.help_template_bundle.bundle_id == "help_template.units_foundation"
    assert packet.distribution_manifest.manifest_id == "distribution_manifest.units_foundation"


def test_fft_foundation_packet_is_public_and_quantified():
    packet = hala.fft.fft_foundation_packet()
    workspace = hala.fft.fft_workspace_entry()

    assert callable(hala.fft.fft_foundation_manifest)
    assert packet.packet == "P1-FFT-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_semantics == "hala.fft.foundation.v1"
    assert packet.surface_packet.surface == "fft"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report.passed is True
    assert len(packet.acceptance_gates) == 3
    assert len(packet.acceptance_samples) == 3
    assert "power_spectrum" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.fft.signal_analysis"
    assert len(workspace.public_sample_ids) == 3


def test_geometry_foundation_packet_is_public_and_quantified():
    packet = hala.geometry.geometry_foundation_packet()
    workspace = hala.geometry.geometry_workspace_entry()
    gate_ids = tuple(gate.gate_id for gate in packet.acceptance_gates)
    sample_ids = tuple(sample.sample_id for sample in packet.acceptance_samples)

    assert callable(hala.geometry.geometry_foundation_manifest)
    assert packet.packet == "P1-GEOMETRY-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_semantics == "hala.geometry.foundation.v1"
    assert packet.surface_packet.surface == "geometry"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert packet.acceptance_report.passed is True
    assert len(packet.acceptance_gates) == 4
    assert "geometry_segment_intersection_regression" in gate_ids
    assert len(packet.acceptance_samples) == 4
    assert "geometry_segment_intersection_reference" in sample_ids
    assert "geometry_backend_report" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.geometry.computational_geometry"
    assert len(workspace.public_sample_ids) == 4
    assert "geometry_segment_intersection_reference" in workspace.public_sample_ids


def test_crs_foundation_packet_is_public_and_quantified():
    packet = hala.geometry.crs_foundation_packet_record()
    workspace = hala.geometry.crs_workspace_entry_record()
    readiness = hala.geometry.crs_freeze_readiness_report()

    assert callable(hala.geometry.crs_foundation_manifest)
    assert packet.packet == "P1-GIS-CRS-FOUNDATION-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.version_semantics == "hala.gis.crs.foundation.v1"
    assert len(packet.public_capabilities) == 6
    assert len(packet.internal_capabilities) == 4
    assert len(packet.acceptance_gate_ids) == 7
    assert len(packet.public_sample_ids) == 3
    assert "crs_registry_asset" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.geometry.coordinate_reference_system"
    assert len(workspace.compare_ready_assets) == 12
    assert len(workspace.archive_ready_assets) == 12
    assert workspace.acceptance_report.all_passed is True
    assert readiness.status == "ready"
    assert readiness.compare_ready_asset_count == 12
    assert readiness.archive_ready_asset_count == 12


def test_ode_foundation_packet_is_public_and_quantified():
    packet = hala.ode.hala_ode_foundation_packet()
    workspace = hala.ode.hala_ode_workspace_entry()
    report = hala.ode.hala_ode_builtin_acceptance_report()

    assert packet.packet == "P1-ODE-FOUNDATION-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.version_semantics == "hala.ode.foundation.v1"
    assert packet.surface_packet.surface == "ode"
    assert packet.surface_packet.fallback_backend == "python"
    assert len(packet.formal_objects) == 4
    assert "formal_result_archive" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.ode_ivp"
    assert len(workspace.acceptance_samples) == 3
    assert report.overall_passed is True


def test_signal_foundation_packet_is_public_and_quantified():
    packet = hala.signal.signal_foundation_packet()
    workspace = hala.signal.signal_workspace_entry()

    assert packet.packet == "P1-SIGNAL-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.signal.representation.v1"
    assert packet.surface_packet.surface == "signal"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 4
    assert "signal_result_object_pack" in packet.public_capabilities
    assert "signal_foundation_freeze" in packet.public_capabilities
    assert "signal_foundation_packet" not in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.discrete_signal_representation"
    assert len(workspace.public_sample_reports) == 3
    assert workspace.acceptance_report.passed is True


def test_symbolic_foundation_packet_is_public_and_quantified():
    packet = hala.symbolic.hala_symbolic_foundation_packet()

    assert packet.packet == "P1-SYMBOLIC-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.surface_packet.surface == "symbolic"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) >= 4
    assert len(packet.acceptance_samples) == 3
    assert "formal_expression_object" in packet.public_capabilities


def test_graph_foundation_packet_is_public_and_quantified():
    packet = hala.graph.hala_graph_foundation_packet()
    workspace = hala.graph.hala_graph_foundation_workspace_entry()

    assert callable(hala.graph.hala_graph_foundation_manifest)
    assert packet.packet == "P1-GRAPH-FOUNDATION-001"
    assert packet.stage == "base_freeze"
    assert packet.version_semantics == "graph.foundation.v1"
    assert packet.acceptance_evaluation.passed is True
    assert len(packet.acceptance_cases) == 3
    assert len(packet.formal_objects) >= 4
    assert "graph_object_warehouse" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.graph.foundation"


def test_stats_foundation_packet_is_public_and_quantified():
    packet = hala.stats.hala_stats_foundation_packet()
    report = hala.stats.hala_stats_acceptance_suite()

    assert callable(hala.stats.hala_stats_foundation_manifest)
    assert packet.packet == "P1-STATS-DIRECTION07-FOUNDATION-001"
    assert packet.formal_object_packet == "P1-STATS-FORMAL-OBJECTS-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.stats.descriptive_robust.v1"
    assert len(packet.formal_objects) >= 4
    assert report.functionality_pass is True
    assert report.numerical_stability_pass is True
    assert report.performance_pass is True


def test_stats_acceptance_suite_is_repeatable_within_process():
    first = hala.stats.hala_stats_acceptance_suite()
    second = hala.stats.hala_stats_acceptance_suite()

    assert first is second
    assert second.functionality_pass is True
    assert second.numerical_stability_pass is True
    assert second.performance_pass is True


def test_parallel_scheduler_foundation_packet_is_public_and_quantified():
    packet = hala.parallel.hala_parallel_scheduler_foundation_packet()
    freeze_manifest = hala.parallel.hala_parallel_scheduler_foundation_manifest()
    runtime = hala.parallel.hala_parallel_scheduler_workflow_runtime("desktop_research_batch")
    archives = hala.parallel.hala_parallel_scheduler_runtime_archives()

    assert packet["packet_id"] == "P1-SCHED-FOUNDATION-001"
    assert packet["stage"] == "foundation_freeze"
    assert len(packet["formal_objects"]) == 10
    assert len(packet["workflows"]) == 3
    assert "workspace compare and archive support for all scheduler foundation assets" in packet["public_capabilities"]
    assert freeze_manifest["object_type"] == "hala.scheduler_foundation_freeze_manifest"
    assert "task_graph_definition_spec" in freeze_manifest["public_assets"]
    assert runtime["acceptance_profile"]["passes"] is True
    assert runtime["acceptance_evidence"]["topology_passes"] is True
    assert runtime["device_capability_catalog"]["catalog_revision"] == 6
    assert archives["task_graph_snapshot"]["entry_count"] == 3
    assert archives["schedule_log"]["entry_count"] == 3
    assert archives["device_capability_catalog"]["entries"][0]["payload"]["catalog_revision"] == 6


def test_notebook_foundation_packet_is_public_and_quantified():
    packet = hala.notebook.hala_notebook_foundation_packet()
    readiness = hala.notebook.hala_notebook_load_typed_formal_asset(
        "foundation_freeze_readiness_report"
    )
    workspace = hala.notebook.hala_notebook_workspace_entry()
    manifest = hala.notebook.hala_notebook_foundation_manifest()
    routes = hala.notebook.hala_notebook_workspace_routes()
    route_catalog = hala.notebook.hala_notebook_workspace_route_catalog()
    adapter_catalog = hala.notebook.hala_notebook_register_workspace_entry_routes()

    assert callable(hala.notebook.hala_notebook_foundation_manifest)
    assert callable(hala.notebook.foundation_manifest)
    assert callable(hala.notebook.hala_notebook_workspace_routes)
    assert callable(hala.notebook.hala_notebook_workspace_route_catalog)
    assert callable(hala.notebook.hala_notebook_register_workspace_entry_routes)
    assert packet.packet == "P1-NOTEBOOK-FOUNDATION-013"
    assert packet.stage.value == "foundation_frozen"
    assert packet.version_semantics == "hala.notebook.foundation.v1"
    assert packet.surface_packet.surface == "notebook"
    assert packet.surface_packet.selected_backend == "python"
    assert packet.surface_packet.fallback_backend == "python"
    assert len(packet.formal_objects) == 4
    assert len(packet.workflows) == 3
    assert len(packet.acceptance_gates) == 4
    assert isinstance(readiness, hala.notebook.NotebookFoundationFreezeReadinessReport)
    assert readiness.current_stage.value == "foundation_frozen"
    assert readiness.foundation_ready is True
    assert readiness.native_runtime_pending is True
    assert "native_runtime_pending" in readiness.first_usable_blockers
    assert (
        readiness.ipynb_import_export_bridge_exit_condition
        == "workspace_session_result_object_pack and execution_recovery_cache_pack cover all frozen workflows without relying on transient bridge metadata"
    )
    assert (
        "JupyterLab"
        in readiness.reference_threshold_semantics["jupyterlab_workflow_reference"]
    )
    assert "formal_notebook_workspace_entry" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.interactive_notebook_kernel"
    assert len(workspace.regression_samples) == 3
    assert len(routes) == 3
    assert len({route.route_id for route in routes}) == 3
    assert {route.target_surface for route in routes} == {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    }
    assert {route.canonical_surface for route in routes} == {
        "desktop_shell.workspace",
        "unified_task_scheduler",
        "project_space",
    }
    assert route_catalog.workspace_entry_id == workspace.entry_id
    assert route_catalog.route_count == 3
    assert route_catalog.canonical_surface_count == 3
    assert route_catalog.has_minimum_integration_set is True
    assert workspace.route_catalog.route_count == 3
    assert workspace.minimum_integration_set_complete is True
    assert adapter_catalog.has_minimum_integration_set is True
    assert manifest["packet"] == "P1-NOTEBOOK-FOUNDATION-013"
    assert manifest["workspace_entry_id"] == "workspace_entry.interactive_notebook_kernel"
    assert manifest["asset_manifest"]["foundation_bundle"] == "foundation_bundle.json"
    assert (
        manifest["asset_manifest"]["foundation_freeze_readiness_report"]
        == "foundation_freeze_readiness_report.json"
    )
    assert (
        manifest["asset_manifest"]["workspace_route_catalog"]
        == "workspace_entry/notebook_workspace_routes.json"
    )
    assert manifest["foundation_freeze_readiness_report"]["native_runtime_pending"] is True
    assert manifest["route_catalog"]["route_count"] == 3
    assert manifest["route_catalog"]["has_minimum_integration_set"] is True
    assert manifest["minimum_integration_set_complete"] is True
    assert "rsrc/hala-notebook/foundation_bundle.json" in manifest["asset_paths"]
    assert "rsrc/hala-notebook/foundation_freeze_readiness_report.json" in manifest["asset_paths"]
    assert manifest["validation"]["valid"] is True


def test_notebook_workspace_route_adapter_payload_is_stable():
    emitted_bindings = []

    catalog = hala.notebook.hala_notebook_register_workspace_entry_routes(emitted_bindings.append)

    assert catalog.route_count == 3
    assert len(emitted_bindings) == 3
    assert {binding["route_id"] for binding in emitted_bindings} == {
        "hala.notebook.desktop_workspace_entry",
        "hala.notebook.task_scheduler_entry",
        "hala.notebook.project_space_entry",
    }
    assert {binding["surface_name"] for binding in emitted_bindings} == {
        "desktop_shell.workspace",
        "task_scheduler",
        "project_space",
    }
    assert {binding["frozen_entry_id"] for binding in emitted_bindings} == {
        "hala.workspace.interactive_notebook_kernel",
        "hala.scheduler.interactive_notebook_kernel",
        "hala.project.interactive_notebook_kernel",
    }
    assert all(binding["entry_id"] == "workspace_entry.interactive_notebook_kernel" for binding in emitted_bindings)


def test_finance_market_data_foundation_packet_is_public_and_quantified():
    packet = hala.finance.hala_finance_market_data_foundation_packet()

    assert packet.packet == "P1-FIN-MARKET-DATA-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.market_data_catalog.asset_id == "market_data_catalog"
    assert packet.market_data_catalog.version_tag == "hala.finance.market_data.foundation.v1"
    assert packet.dataset_access_registry.asset_id == "dataset_access_grant"
    assert packet.trading_calendar_service.calendar_id == "cn_trading_calendar_core"
    assert len(packet.formal_objects) == 6
    assert len(packet.workflow_bindings) == 3
    assert len(packet.acceptance_suite.gates) == 5
    assert len(packet.acceptance_suite.cases) == 6
    assert "market_data_catalog_asset" in packet.public_capabilities
    assert packet.yield_curve_panel_summary.total_version_count == 3
    assert packet.factor_exposure_report_summary.factor_count == 4


def test_image_foundation_packet_is_public_and_quantified():
    packet = hala.image.hala_image_foundation_packet()
    workspace = hala.image.hala_image_workspace_entry()

    assert packet.packet_id == "P1-IMAGE-PIXEL-COLORSPACE-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.version_tag == "hala.image.pixel_colorspace.foundation.v1"
    assert packet.surface_packet.surface == "image_pixel_colorspace"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 4
    assert len(packet.workflow_service_bindings) == 3
    assert len(packet.acceptance_gates) == 3
    assert len(packet.acceptance_cases) == 4
    assert "formal_visual_result_object_package" in packet.public_capabilities
    assert workspace.entry_id == "workspace.image_pixel_colorspace.foundation.v1"
    assert workspace.acceptance_report.passed is True
    assert len(workspace.regression_samples) == 3


def test_image_foundation_shared_manifests_prefer_frozen_assets(monkeypatch):
    import hala.image.foundation as image_foundation

    def fail(*args, **kwargs):
        raise AssertionError("shared image manifests should read frozen assets instead of rebuilding samples")

    monkeypatch.setattr(image_foundation, "build_image_teaching_sample", fail)
    monkeypatch.setattr(image_foundation, "build_image_io_metadata_reproducibility_sample", fail)
    monkeypatch.setattr(image_foundation, "build_image_visual_result_object_package", fail)
    monkeypatch.setattr(image_foundation, "build_image_processing_cache_package", fail)
    monkeypatch.setattr(image_foundation, "build_image_regression_sample_package", fail)

    manifest = hala.foundation_manifest()["image_foundation"]
    workspace = image_foundation.hala_image_workspace_entry()
    report = image_foundation.image_acceptance_report()
    samples = image_foundation.image_regression_sample_packages()
    acceptance_asset = image_foundation.hala_image_asset("image_pixel_colorspace_acceptance_report")

    assert manifest["packet"] == "P1-IMAGE-PIXEL-COLORSPACE-001"
    assert workspace.entry_id == "workspace.image_pixel_colorspace.foundation.v1"
    assert report.passed is True
    assert len(samples) == 3
    assert acceptance_asset["kind"] == "image_acceptance_report"


def test_ml_autodiff_foundation_packet_is_public_and_quantified():
    packet = hala.ml.hala_ml_autodiff_foundation_packet()
    workspace = hala.ml.hala_ml_autodiff_workspace_entry()
    report = hala.ml.hala_ml_autodiff_asset_consistency_report(root="rsrc/hala-ml")

    assert packet.packet == "P1-ML-AUTODIFF-FOUNDATION-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.surface_packet.surface == "tensor_autodiff"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_gates) == 5
    assert len(packet.acceptance_cases) == 4
    assert len(packet.integration_entries) == 3
    assert "formal_gradient_object" in packet.public_capabilities
    assert workspace.entry_id == "hala.ml.autodiff.workspace_entry"
    assert workspace.acceptance_evaluation.passed is True
    assert len(workspace.acceptance_samples) == 4
    assert report.passed is True
    assert len(report.checked_assets) == 14
    assert report.missing_assets == ()
    assert report.invalid_assets == ()
    assert report.drifted_assets == ()


def test_ml_autodiff_hardware_governance_surface_is_public_and_stable():
    exported_symbols = (
        "AutodiffExternalBridgePlan",
        "AutodiffHardwareLanePromotion",
        "hala_ml_autodiff_external_bridge_plan",
        "hala_ml_autodiff_hardware_evaluation_lanes",
        "hala_ml_autodiff_hardware_lane_promotions",
        "hala_ml_autodiff_stage_exit_criteria",
    )

    for symbol in exported_symbols:
        assert hasattr(hala.ml, symbol)
        assert symbol in hala.ml.__all__

    lanes = hala.ml.hala_ml_autodiff_hardware_evaluation_lanes()
    promotions = hala.ml.hala_ml_autodiff_hardware_lane_promotions()
    bridge = hala.ml.hala_ml_autodiff_external_bridge_plan()
    stage_exit_criteria = hala.ml.hala_ml_autodiff_stage_exit_criteria()

    assert lanes == (
        "avx2_feature_processing_and_tree_batch_path",
        "avx512_tensor_operator_and_small_batch_training_path",
        "cuda_training_and_inference_batch_path",
    )
    assert len(promotions) == 3
    assert tuple(promotion.lane_id for promotion in promotions) == lanes
    assert all(
        isinstance(promotion, hala.ml.AutodiffHardwareLanePromotion)
        for promotion in promotions
    )
    assert isinstance(bridge, hala.ml.AutodiffExternalBridgePlan)
    assert bridge.replacement_stage is hala.ml.AutodiffStage.FIRST_USABLE
    assert len(bridge.temporary_scope) == 2
    assert len(bridge.exit_conditions) == 3
    assert len(stage_exit_criteria) == 5


def test_fem_foundation_packet_is_public_and_quantified():
    packet = hala.fem.hala_fem_foundation_packet()
    workspace = hala.fem.hala_fem_workspace_entry()
    report = hala.fem.hala_fem_acceptance_report()

    assert packet.packet == "P1-FEM-VARIATIONAL-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.surface_packet.surface == "fem"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_gates) == 8
    assert len(packet.workflows) == 3
    assert "formal_weak_form_object" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.weak_form_variational_framework"
    assert report.passed is True
    assert len(workspace.regression_samples) == 2


def test_fem_stage_deliverable_asset_descriptor_find_is_exported_and_resolves_expected_cases():
    exact_descriptor = hala.fem.hala_fem_stage_deliverable_asset_descriptor_find(
        "foundation_function_contracts"
    )
    deliverable = fem_foundation.FemStageDeliverable(
        deliverable_id="synthetic.workspace.deliverable",
        category="workspace_entry",
        asset_path="synthetic.workspace.logical_asset",
        stage=fem_foundation.FemStage.FOUNDATION_FREEZE,
        commitment=fem_foundation.FemCommitmentLevel.PUBLIC_MAINLINE,
        audience=("finite_element_algorithm_engineer",),
    )
    descriptors = (
        fem_foundation.FemFormalAssetDescriptor(
            asset_id="workspace_entry",
            kind="workspace_entry",
            storage="json",
            file_asset=fem_foundation.HALA_FEM_WORKSPACE_ENTRY_FILE_ASSET,
            commitment=fem_foundation.FemCommitmentLevel.PUBLIC_MAINLINE,
            logical_asset="synthetic.workspace.logical_asset",
        ),
    )
    with patch.object(
        fem_foundation,
        "hala_fem_stage_deliverable_find",
        return_value=deliverable,
    ), patch.object(
        fem_foundation,
        "hala_fem_formal_asset_descriptors",
        return_value=descriptors,
    ):
        logical_descriptor = hala.fem.hala_fem_stage_deliverable_asset_descriptor_find(
            "synthetic.workspace.deliverable"
        )

    assert exact_descriptor is not None
    assert exact_descriptor.asset_id == "pde_fem_result_object_pack"
    assert logical_descriptor is not None
    assert logical_descriptor.asset_id == "workspace_entry"
    assert (
        hala.fem.hala_fem_stage_deliverable_asset_descriptor_find("missing.foundation.deliverable")
        is None
    )


def test_optim_lp_foundation_packet_is_public_and_quantified():
    packet = hala.optim.hala_lp_foundation_packet()
    bundle = hala.optim.hala_lp_foundation_bundle()
    workspace = hala.optim.hala_lp_workspace_entry()
    report = hala.optim.hala_lp_acceptance_report()

    assert packet.packet == "P1-LP-001"
    assert packet.stage == "foundation_frozen"
    assert packet.version_tag == "hala.optim.lp.freeze.v1"
    assert len(packet.frozen_objects) == 4
    assert len(packet.workflow_bindings) == 3
    assert len(packet.acceptance_gates) == 3
    assert len(packet.template_assets) == 2
    assert len(packet.stage_deliverables) == 9
    assert len(packet.workspace_routes) == 3
    assert "lp_workspace_entry" in packet.public_capabilities
    assert bundle.workspace_entry.entry_id == "workspace_entry.lp.foundation"
    assert len(bundle.formal_objects) == 7
    assert len(bundle.workflow_contracts) == 3
    assert len(bundle.acceptance_cases) == 3
    assert len(bundle.regression_samples) == 3
    assert len(bundle.asset_records) == 23
    assert workspace.entry_id == "workspace_entry.lp.foundation"
    assert len(workspace.route_ids) == 3
    assert len(workspace.workflow_ids) == 3
    assert len(workspace.public_sample_names) == 3
    assert report.report_id == "acceptance_report.lp.foundation"
    assert len(report.failed_case_ids) == 0
    assert len(report.gate_results) == 3
    assert all(item.passed for item in report.gate_results)


def test_classic_control_foundation_packet_is_public_and_quantified():
    packet = hala.control.classic_control_foundation_packet()
    workspace = hala.control.classic_control_foundation_workspace_entry()

    assert callable(hala.control.classic_control_foundation_manifest)
    assert packet.packet == "P15-CLASSIC-CONTROL-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_semantics == "classic_control.foundation.v1"
    assert packet.surface_packet.topic == "control.classic"
    assert isinstance(packet.surface_packet.native_library_loaded, bool)
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_cases) == 2
    assert len(packet.route_contracts) == 3
    assert "classic_control_acceptance_evaluation" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.classic_control_foundation"
    assert workspace.acceptance_evaluation.passed is True


def test_circuit_foundation_packet_is_public_and_quantified():
    packet = hala.circuit.hala_circuit_foundation_packet()
    workspace = hala.circuit.hala_circuit_workspace_entry()

    assert packet.packet == "P1-CIRCUIT-SCHEMATIC-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.version_tag == "hala.circuit.foundation.v1"
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_cases) == 3
    assert len(packet.workflows) == 3
    assert "formal_schematic_object" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.circuit_schematic_modeling_foundation"
    assert len(workspace.route_contracts) == 3
    assert len(workspace.public_sample_packages) == 3
    assert workspace.acceptance_evaluation.passed is True


def test_quantum_foundation_packet_is_public_and_quantified():
    packet = hala.quantum.hala_quantum_foundation_packet()
    workspace = hala.quantum.hala_quantum_workspace_entry()

    assert packet.packet == "P1-QUANTUM-STATE-FOUNDATION-001"
    assert packet.stage == "foundation_freeze"
    assert packet.version_semantics == "quantum-state.foundation.v1"
    assert len(packet.frozen_objects) == 6
    assert len(packet.acceptance_cases) == 4
    assert len(packet.public_examples) == 2
    assert "state_vector_object" in packet.public_capabilities
    assert workspace.entry_id == "workspace.quantum.state_representation.foundation"
    assert len(workspace.public_example_ids) == 2
    assert len(workspace.acceptance_case_ids) == 4


def test_text_foundation_packet_is_public_and_quantified():
    packet = hala.text.hala_text_foundation_packet()
    workspace = hala.text.hala_text_foundation_workspace_entry()

    assert packet.packet == "P1-TEXT-FOUNDATION-001"
    assert packet.stage == "foundation_freeze"
    assert packet.version_semantics == "text.foundation.v1"
    assert packet.surface_packet.surface == "text"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 5
    assert len(packet.acceptance_cases) == 4
    assert len(packet.acceptance_gates) == 7
    assert len(packet.lexical_trace_samples) == 4
    assert "text_intake_report" in packet.public_capabilities
    assert "rsrc/hala-text/assets/text_foundation_freeze.json" in packet.asset_paths
    assert workspace.entry_id == "workspace_entry.text_foundation"
    assert workspace.acceptance_evaluation.passed is True
    assert len(workspace.lexical_trace_samples) == 4


def test_text_jats_metadata_fields_match_frozen_catalog_order():
    asset_path = ROOT / "rsrc" / "hala-text" / "corpora" / "jats_metadata.xml"
    expected_corpus_id = "corpus.jats.metadata.v1"
    required_declarations = {
        "declared_encoding",
        "article_id",
        "journal_title",
        "article_title",
    }
    report = hala.text.read_text_intake_report(asset_path)
    adapter_report = hala.text.hala_text_read_intake_report(asset_path)
    catalog_entry = next(
        entry for entry in hala.text.text_corpus_catalog() if entry.corpus_id == expected_corpus_id
    )
    adapter_catalog_entry = next(
        entry for entry in hala.text.hala_text_corpus_catalog() if entry.corpus_id == expected_corpus_id
    )

    assert report.format_kind == hala.text.TextFormatKind.JATS
    assert adapter_report.format_kind == hala.text.TextFormatKind.JATS
    assert catalog_entry.format_kind == hala.text.TextFormatKind.JATS
    assert adapter_catalog_entry.format_kind == hala.text.TextFormatKind.JATS
    assert report.metadata_fields == catalog_entry.metadata_fields
    assert adapter_report.metadata_fields == adapter_catalog_entry.metadata_fields
    assert report.metadata_fields == adapter_report.metadata_fields
    assert catalog_entry.metadata_fields == adapter_catalog_entry.metadata_fields
    assert required_declarations.issubset(report.metadata_declarations)
    assert required_declarations.issubset(adapter_report.metadata_declarations)


def test_text_workspace_jats_metadata_order_drift_is_reported(monkeypatch):
    asset_path = ROOT / "rsrc" / "hala-text" / "corpora" / "jats_metadata.xml"
    expected_corpus_id = "corpus.jats.metadata.v1"
    report = text_foundation.read_text_intake_report(asset_path)
    catalog = text_foundation.text_corpus_catalog()
    catalog_entry = next(entry for entry in catalog if entry.corpus_id == expected_corpus_id)

    observed_fields = report.metadata_fields
    assert catalog_entry.metadata_fields == observed_fields
    article_id_index = observed_fields.index("article_id")
    article_title_index = observed_fields.index("article_title")
    assert article_id_index < article_title_index

    patched_metadata_fields = list(observed_fields)
    patched_metadata_fields.pop(article_title_index)
    patched_metadata_fields.insert(article_id_index, "article_title")
    patched_metadata_fields = tuple(patched_metadata_fields)
    assert patched_metadata_fields != observed_fields
    assert set(patched_metadata_fields) == set(observed_fields)

    patched_entry = replace(catalog_entry, metadata_fields=patched_metadata_fields)
    patched_catalog = tuple(
        patched_entry if entry.corpus_id == expected_corpus_id else entry for entry in catalog
    )
    monkeypatch.setattr(text_foundation, "text_corpus_catalog", lambda: patched_catalog)

    workspaces = (
        text_foundation.text_foundation_workspace_entry(),
        text_foundation.hala_text_foundation_workspace_entry(),
    )

    for workspace in workspaces:
        order_drift_diagnostics = [
            diagnostic
            for diagnostic in workspace.diagnostics
            if diagnostic.code == "HALA_TEXT_WORKSPACE_CATALOG_METADATA_ORDER_DRIFT"
        ]
        assert len(order_drift_diagnostics) == 1
        assert order_drift_diagnostics[0].context == {
            "corpus_id": expected_corpus_id,
            "expected_fields": patched_metadata_fields,
            "observed_fields": observed_fields,
        }
        assert not any(
            diagnostic.code == "HALA_TEXT_WORKSPACE_CATALOG_METADATA_MISSING"
            for diagnostic in workspace.diagnostics
        )
        assert not any(
            diagnostic.code == "HALA_TEXT_WORKSPACE_CATALOG_METADATA_DRIFT"
            for diagnostic in workspace.diagnostics
        )


def test_visualization_2d_foundation_packet_is_public_and_quantified():
    packet = hala.visualization.hala_visualization_2d_foundation_packet()

    assert packet.packet == "P1-VIS2D-FOUNDATION-001"
    assert packet.stage.value == "foundation_frozen"
    assert packet.version_tag == "hala.visualization.2d.foundation.v1"
    assert packet.surface_packet.surface == "visualization"
    assert packet.surface_packet.selected_backend in {"python", "c_ctypes"}
    assert len(packet.formal_objects) == 4
    assert len(packet.workflows) == 3
    assert len(packet.acceptance_gates) == 3
    assert len(packet.acceptance_samples) == 3
    assert "visual_regression_gallery_entry" in packet.public_capabilities


def test_robotics_kinematics_foundation_packet_is_public_and_quantified():
    packet = hala.robotics.hala_robotics_kinematics_foundation_packet()
    workspace = hala.robotics.hala_robotics_kinematics_foundation_workspace_entry()

    assert callable(hala.robotics.hala_robotics_kinematics_foundation_manifest)
    assert packet.packet == "P1-ROBOTICS-KINEMATICS-020"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_semantics == "hala.robotics.kinematics.foundation.v1"
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_cases) == 3
    assert len(packet.route_contracts) == 3
    assert "kinematics_foundation_packet" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.robotics_kinematics_foundation"
    assert len(workspace.public_sample_packages) == 3
    assert len(workspace.route_contracts) == 3


def test_robotics_kinematics_public_sample_inventory_and_packages_are_consistent():
    workspace = hala.robotics.hala_robotics_kinematics_foundation_workspace_entry()
    packages = hala.robotics.hala_robotics_kinematics_public_sample_packages()
    inventory = hala.robotics.hala_robotics_kinematics_public_sample_inventory()
    teaching_object, teaching_case = hala.robotics.hala_robotics_kinematics_sample_by_index(0)
    dynamics_object, dynamics_case = hala.robotics.hala_robotics_kinematics_sample_dynamics()
    sensor_object, sensor_case = hala.robotics.hala_robotics_kinematics_sample_sensor_loading()

    assert [sample.sample_id for sample in packages] == [
        "robotics_kinematics_teaching_case_v1",
        "robotics_kinematics_dynamics_case_v1",
        "robotics_kinematics_sensor_case_v1",
    ]
    assert [item.sample_name for item in inventory] == [
        "teaching_planar_2r",
        "dynamics_replay_3r",
        "sensor_mount_rp",
    ]
    assert workspace.public_sample_contracts[0].sample_id == teaching_case.case_id
    assert workspace.public_sample_contracts[1].sample_id == dynamics_case.case_id
    assert workspace.public_sample_contracts[2].sample_id == sensor_case.case_id
    assert teaching_object.object_id == "teaching_planar_2r"
    assert dynamics_object.object_id == "dynamics_replay_3r"
    assert sensor_object.object_id == "sensor_mount_rp"
    assert packages[0].kinematics_object.object_id == teaching_object.object_id
    assert packages[1].kinematics_object.object_id == dynamics_object.object_id
    assert packages[2].kinematics_object.object_id == sensor_object.object_id
    assert packages[0].result_package.package_kind == hala.robotics.RoboticsKinematicsPackageKind.RESULT
    assert packages[0].cache_package.package_kind == hala.robotics.RoboticsKinematicsPackageKind.CACHE
    assert packages[0].scenario_package.package_kind == hala.robotics.RoboticsKinematicsPackageKind.SCENARIO
    assert packages[1].scenario_package.package_path == "robotics/regression-samples/dynamics_replay_3r"
    assert inventory[2].cache_package_path == "robotics/planning-cache/sensor_mount_rp"
    assert all(item.ready_for_freeze for item in inventory)
    assert all(sample.diagnostics for sample in packages)
    assert all(
        sample.diagnostics[0].code
        in {
            "HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_ACCEPTED",
            "HALA_ROBOTICS_KINEMATICS_PUBLIC_SAMPLE_PENDING",
        }
        for sample in packages
    )
    assert all(
        sample.explain_report.ready_for_freeze
        == (
            sample.explain_report.public_contract_level
            == hala.robotics.RoboticsKinematicsCommitmentLevel.PUBLIC
        )
        for sample in packages
    )


def test_robotics_kinematics_sample_package_builders_follow_acceptance_contracts():
    object_handle, acceptance_case = hala.robotics.hala_robotics_kinematics_sample_teaching()
    gate = hala.robotics.hala_robotics_kinematics_acceptance_gate_default()
    summary = hala.robotics.hala_robotics_kinematics_acceptance_run(object_handle, (acceptance_case,), gate)
    report = hala.robotics.hala_robotics_kinematics_report_build(
        object_handle,
        gate,
        summary,
        template_id=acceptance_case.template_id,
    )
    result_package = hala.robotics.hala_robotics_kinematics_result_package_init(
        "teaching_planar_2r_result_package",
        object_handle,
        acceptance_case,
        report,
        gate,
    )
    cache_package = hala.robotics.hala_robotics_kinematics_cache_package_init(
        "teaching_planar_2r_cache_package",
        object_handle,
        acceptance_case,
        report,
        gate,
    )
    scenario_package = hala.robotics.hala_robotics_kinematics_scenario_package_init(
        "teaching_planar_2r_scenario_package",
        object_handle,
        acceptance_case,
        report,
        gate,
    )

    assert result_package.package_kind == hala.robotics.RoboticsKinematicsPackageKind.RESULT
    assert result_package.package_path == "robotics/task-results/teaching_planar_2r"
    assert result_package.acceptance_case_id == acceptance_case.case_id
    assert result_package.object_id == object_handle.object_id
    assert result_package.report_id == report.report_id
    assert cache_package.package_kind == hala.robotics.RoboticsKinematicsPackageKind.CACHE
    assert cache_package.package_path == "robotics/planning-cache/teaching_planar_2r"
    assert scenario_package.package_kind == hala.robotics.RoboticsKinematicsPackageKind.SCENARIO
    assert scenario_package.package_path == "robotics/regression-samples/teaching_planar_2r"
    assert result_package.entry_targets == ("desktop_workspace", "task_scheduler", "project_engineering_space")
    assert result_package.reference_alignment == ("ROS 2 workflow", "MATLAB Robotics System Toolbox", "Isaac Sim")
    assert "dual_role_ready" in result_package.diagnostic_tags
    assert summary.case_count == 1
    assert summary.passed_case_count == 1
    assert summary.passes_functionality is True
    assert summary.passes_numerical_stability is True
    assert report.ready_for_freeze is summary.passes_performance
    assert report.public_contract_level == (
        hala.robotics.RoboticsKinematicsCommitmentLevel.PUBLIC
        if report.ready_for_freeze
        else hala.robotics.RoboticsKinematicsCommitmentLevel.VALIDATION
    )
    assert report.summary.startswith("stage=foundation_freeze cases=1 pass=1")


def test_physics_finite_volume_foundation_packet_is_public_and_quantified():
    packet = hala.physics.finite_volume_foundation_packet()
    workspace = hala.physics.finite_volume_workspace_entry()

    assert packet.packet == "P1-PHYSICS-FV-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.readiness.promotion_ready is True
    assert len(packet.acceptance_cases) == 3
    assert workspace.entry_id == "workspace_entry.control_volume_finite_volume_framework"
    assert len(workspace.regression_samples) == 3


def test_simulate_blockdiagram_foundation_packet_is_public_and_quantified():
    packet = hala.simulate.hala_blockdiagram_foundation_packet()
    workspace = hala.simulate.hala_blockdiagram_foundation_workspace_entry()

    assert callable(hala.simulate.hala_blockdiagram_foundation_manifest)
    assert packet.packet == "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_semantics == "hala.simulate.blockdiagram.foundation.v1"
    assert packet.surface_packet.surface == "simulate_blockdiagram"
    assert len(packet.acceptance_cases) == 2
    assert "blockdiagram_foundation_packet" in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.simulate.blockdiagram.foundation"
    assert len(workspace.public_sample_packages) == 2
    assert workspace.acceptance_evaluation.passed is True


def test_dense_linalg_foundation_packet_is_public_and_quantified():
    packet = hala.linalg.dense_linalg_foundation_packet()
    workspace = hala.linalg.dense_linalg_workspace_entry()
    readiness = hala.linalg.dense_linalg_foundation_readiness()

    assert packet.packet == "P1-LINALG-FOUNDATION-001"
    assert packet.stage == "foundation_freeze"
    assert packet.version_semantics == "dense-linalg.foundation.v1"
    assert packet.workspace_entry_id == "workspace_entry.dense_linalg_core"
    assert len(packet.acceptance_cases) == 8
    assert "dense_linalg_foundation_packet" in packet.public_capabilities
    assert "dense_linalg_workspace_entry" in packet.public_capabilities

    assert workspace.entry_id == "workspace_entry.dense_linalg_core"
    assert workspace.ready is True
    assert workspace.status == "ready"
    assert workspace.route_count == 3
    assert workspace.public_sample_count == 8
    assert workspace.acceptance_report.passed is True
    assert workspace.version_tag == "dense-linalg.foundation.v1"
    assert workspace.task_ids == (
        "task.dense_linalg.teaching.001",
        "task.dense_linalg.research.001",
        "task.dense_linalg.loading.001",
    )
    assert workspace.regression_sample_ids == tuple(
        case.case_id for case in packet.acceptance_cases
    )

    assert readiness.current_stage == "foundation_freeze"
    assert readiness.promotion_ready is True
    assert readiness.blocking_items == ()
    assert all(readiness.gate_statuses.values())


def test_geometry_backend_report_tracks_fast_path_contracts():
    report = hala.geometry.geometry_backend_report()

    assert report["public_surface_module"] == "hala.geometry"
    assert report["surface_packet"]["surface"] == "geometry"
    assert report["python_fallback_contract"] == "per_operation_try_native_then_delegate_to_python"
    assert set(report["fast_path_probe"]) == {
        "convex_hull",
        "point_in_polygon",
        "line_intersection",
    }
    assert set(report["accelerated_operations"]).issubset(report["fast_path_probe"])
    assert "kdtree" in report["python_only_operations"]


def test_numeric_and_linalg_backend_reports_expose_fallback_boundaries():
    numeric_report = hala.numeric.numeric_backend_report()
    dense_report = hala.linalg.dense_linalg_backend_report()
    sparse_report = hala.sparse.sparse_linalg_backend_report()

    assert numeric_report["shared_dense_linalg_surface"] == "hala.linalg"
    assert numeric_report["compatibility_dense_modules"] == ("hala.numeric.linalg",)
    assert "hala.numeric.linalg" not in numeric_report["direct_numpy_linalg_modules"]
    assert numeric_report["pending_native_surfaces"]["blas1"]["connected"] is True
    assert numeric_report["pending_native_surfaces"]["blas1"]["python_entrypoints"] == (
        "hala.numeric.dense_vector_copy",
        "hala.numeric.dense_vector_scal",
        "hala.numeric.dense_vector_axpy",
    )
    assert numeric_report["pending_native_surfaces"]["blas1"]["overlap_contract"] == (
        "exact_alias_ok_partial_overlap_rejected"
    )
    assert numeric_report["pending_native_surfaces"]["reduction"]["connected"] is True
    assert numeric_report["pending_native_surfaces"]["reduction"]["python_entrypoints"] == (
        "hala.numeric.Matrix.sum",
        "hala.numeric.Matrix.mean",
    )
    assert isinstance(
        numeric_report["pending_native_surfaces"]["reduction"]["native_library_loaded"],
        bool,
    )
    assert "hala_dense_vector_sum" in numeric_report["pending_native_surfaces"]["reduction"]["bridge_contract"]
    assert hala.numeric.solve is hala.linalg.solve
    assert hala.numeric.qr is hala.linalg.qr
    assert hala.numeric.eig is hala.linalg.eig
    assert "eig" in dense_report["numpy_linalg_fallback_methods"]
    assert dense_report["shared_dense_surface_aliases"] == ("hala.numeric", "hala.numeric.linalg", "hala.linalg")
    assert dense_report["native_eig_contract"] == "symmetric_real_only"
    assert dense_report["sparse_inputs_materialized_via_toarray"] is True
    assert sparse_report["conditional_direct_methods"] == ("spsolve",)
    assert sparse_report["shared_dense_surface"] == "hala.linalg"
    assert "spqr" in sparse_report["shared_dense_facade_methods"]
    assert sparse_report["python_materialization_methods"] == ()
    assert sparse_report["python_row_iteration_methods"] == (
        "spsolve_triangular",
        "jacobi",
        "gauss_seidel",
        "sor",
    )
    assert sparse_report["numpy_linalg_methods"] == ()
    assert sparse_report["materialization_contract"] == {
        "conditional_direct_methods": (
            "triangular_sparse_fast_path_else_delegate_sparse_input_to_hala_linalg_dense_contract"
        ),
        "shared_dense_facade_methods": "delegate_sparse_input_to_hala_linalg_dense_contract",
        "python_row_iteration_methods": "sparse_row_iteration_no_full_toarray",
        "python_iterative_methods": "sparse_iterative_no_full_toarray",
    }
    assert sparse_report["primary_materialization_blocker"]["route"] == (
        "delegate_sparse_input_to_hala_linalg_dense_contract"
    )
    assert sparse_report["primary_materialization_blocker"]["methods"] == (
        "splu",
        "spchol",
        "spqr",
        "eigs",
        "eigsh",
        "svds",
        "norm",
        "cond",
        "rank",
    )
    assert sparse_report["method_routes"]["spsolve"] == (
        "triangular_sparse_fast_path_else_delegate_sparse_input_to_hala_linalg_dense_contract"
    )
    assert sparse_report["method_routes"]["jacobi"] == (
        "sparse_row_iteration_no_full_toarray"
    )
    assert sparse_report["method_routes"]["cg"] == "sparse_iterative_no_full_toarray"


def test_sparse_dense_materialization_routes_through_shared_dense_surface(monkeypatch):
    import hala.linalg as dense_linalg
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[3.0, 1.0], [1.0, 2.0]]))
    rhs = np.array([9.0, 8.0])
    calls = {}

    def fake_solve(a, b):
        calls["a_type"] = type(a).__name__
        calls["a_has_toarray"] = hasattr(a, "toarray")
        calls["b_shape"] = np.asarray(b).shape
        return np.array([2.0, 3.0], dtype=float)

    monkeypatch.setattr(dense_linalg, "solve", fake_solve)

    solution = sparse_linalg.spsolve(matrix, rhs)

    assert np.allclose(solution, np.array([2.0, 3.0]))
    assert calls == {"a_type": "CSRMatrix", "a_has_toarray": True, "b_shape": (2,)}


def test_sparse_dense_materialization_result_path_wraps_legacy_dense_solve(monkeypatch):
    import hala.linalg as dense_linalg
    import hala.sparse.linalg as sparse_linalg
    from hala.linalg import DirectSolveResult

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[3.0, 1.0], [1.0, 2.0]]))
    rhs = np.array([9.0, 8.0])
    calls = {}

    def fake_solve(a, b):
        calls["a_type"] = type(a).__name__
        calls["a_has_toarray"] = hasattr(a, "toarray")
        calls["b_shape"] = np.asarray(b).shape
        return np.array([2.0, 3.0], dtype=float)

    monkeypatch.setattr(dense_linalg, "solve", fake_solve)

    result = sparse_linalg.spsolve(matrix, rhs, return_result=True)

    assert isinstance(result, DirectSolveResult)
    assert result.method == "spsolve"
    assert np.allclose(result.to_legacy(), np.array([2.0, 3.0]))
    assert calls == {"a_type": "CSRMatrix", "a_has_toarray": True, "b_shape": (2,)}


def test_sparse_backend_report_partitions_materialization_boundary():
    report = hala.sparse.sparse_linalg_backend_report()

    assert report["dense_materialization_methods"] == report["shared_dense_facade_methods"]
    assert tuple(
        method
        for method, route in report["method_routes"].items()
        if route
        == "triangular_sparse_fast_path_else_delegate_sparse_input_to_hala_linalg_dense_contract"
    ) == report["conditional_direct_methods"]
    assert tuple(
        method
        for method, route in report["method_routes"].items()
        if route == "sparse_row_iteration_no_full_toarray"
    ) == report["python_row_iteration_methods"]
    assert tuple(
        method
        for method, route in report["method_routes"].items()
        if route == "sparse_iterative_no_full_toarray"
    ) == report["python_iterative_methods"]


def test_sparse_backend_report_groups_shared_dense_blockers():
    report = hala.sparse.sparse_linalg_backend_report()
    groups = report["blocker_groups"]

    assert tuple(groups["direct_factorization_contract_gap"]["methods"]) == (
        "splu",
        "spchol",
        "spqr",
    )
    assert tuple(groups["direct_factorization_contract_gap"]["related_conditional_methods"]) == (
        "spsolve",
    )
    assert tuple(groups["direct_factorization_contract_gap"]["dense_delegate_methods"]) == (
        "solve",
        "lu",
        "cholesky",
        "qr",
    )

    assert tuple(groups["spectral_dense_contract_gap"]["methods"]) == (
        "eigs",
        "eigsh",
        "svds",
    )
    assert tuple(groups["spectral_dense_contract_gap"]["dense_delegate_methods"]) == (
        "eig",
        "eigh",
        "svd",
    )

    assert tuple(groups["matrix_metric_dense_contract_gap"]["methods"]) == (
        "norm",
        "cond",
        "rank",
    )
    assert tuple(groups["matrix_metric_dense_contract_gap"]["dense_delegate_methods"]) == (
        "norm",
        "cond",
        "rank",
    )

    grouped_methods = tuple(
        method
        for group_name in (
            "direct_factorization_contract_gap",
            "spectral_dense_contract_gap",
            "matrix_metric_dense_contract_gap",
        )
        for method in groups[group_name]["methods"]
    )
    assert grouped_methods == report["shared_dense_facade_methods"]


def test_sparse_backend_report_exposes_dense_contract_handoff_groups():
    report = hala.sparse.sparse_linalg_backend_report()
    groups = report["downstream_dense_contract_groups"]
    handoff = report["lane04_handoff"]
    owners = report["owner_buckets"]

    assert tuple(groups["dense_coercion_contract_gap"]["methods"]) == (
        "splu",
        "spchol",
        "spqr",
        "norm",
        "cond",
        "rank",
    )
    assert tuple(groups["dense_coercion_contract_gap"]["related_conditional_methods"]) == (
        "spsolve",
    )
    assert tuple(groups["dense_coercion_contract_gap"]["dense_contract_entrypoints"]) == (
        "hala.linalg._as_ndarray",
        "hala.linalg._native_matrix",
    )

    assert tuple(groups["spectral_dense_contract_handoff"]["methods"]) == (
        "eigs",
        "eigsh",
        "svds",
    )
    assert tuple(groups["spectral_dense_contract_handoff"]["lane04_native_boundary_methods"]) == (
        "eigs",
    )
    assert tuple(groups["spectral_dense_contract_handoff"]["dense_spectral_contract_methods"]) == (
        "eigsh",
        "svds",
    )

    assert tuple(handoff["dense_contract_only_methods"]) == (
        "spsolve",
        "splu",
        "spchol",
        "spqr",
        "norm",
        "cond",
        "rank",
    )
    assert tuple(handoff["lane04_native_boundary_methods"]) == ("eigs",)
    assert tuple(handoff["dense_spectral_contract_methods"]) == ("eigsh", "svds")
    assert tuple(owners["lane05_local_blockers"]) == ()
    assert tuple(owners["downstream_dense_contract_owner"]) == (
        "spsolve",
        "splu",
        "spchol",
        "spqr",
        "norm",
        "cond",
        "rank",
        "eigsh",
        "svds",
    )
    assert tuple(owners["lane04_native_contract_owner"]) == ("eigs",)


def test_sparse_group_a_delegates_without_wrapper_materialization(monkeypatch):
    import hala.linalg as dense_linalg
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[4.0, 1.0], [1.0, 3.0]], dtype=float))
    original_lu = dense_linalg.lu

    def fail_materialize(_value):
        raise AssertionError("wrapper materialization should not run for direct-factorization delegates")

    def fake_lu(a, return_result=False):
        assert type(a).__name__ == "CSRMatrix"
        assert hasattr(a, "toarray")
        assert return_result is True
        return original_lu(np.array([[4.0, 1.0], [1.0, 3.0]], dtype=float), return_result=True)

    monkeypatch.setattr(sparse_linalg, "_materialize_dense_array", fail_materialize)
    monkeypatch.setattr(dense_linalg, "lu", fake_lu)

    result = sparse_linalg.splu(matrix, return_result=True)

    assert result.method == "splu"


def test_sparse_group_b_delegates_without_wrapper_materialization(monkeypatch):
    import hala.linalg as dense_linalg
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[2.0, 1.0], [1.0, 2.0]], dtype=float))
    original_eigh = dense_linalg.eigh

    def fail_materialize(_value):
        raise AssertionError("wrapper materialization should not run for spectral delegates")

    def fake_eigh(a, return_result=False):
        assert type(a).__name__ == "CSRMatrix"
        assert hasattr(a, "toarray")
        assert return_result is True
        return original_eigh(np.array([[2.0, 1.0], [1.0, 2.0]], dtype=float), return_result=True)

    monkeypatch.setattr(sparse_linalg, "_materialize_dense_array", fail_materialize)
    monkeypatch.setattr(dense_linalg, "eigh", fake_eigh)

    result = sparse_linalg.eigsh(matrix, k=1, return_result=True)

    assert result.method == "eigsh"
    assert result.values.shape == (1,)


def test_sparse_group_c_delegates_without_wrapper_materialization(monkeypatch):
    import hala.linalg as dense_linalg
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[2.0, 1.0], [1.0, 2.0]], dtype=float))

    def fail_materialize(_value):
        raise AssertionError("wrapper materialization should not run for matrix-metric delegates")

    calls = {}

    def fake_norm(a, ord=None):
        calls["a_type"] = type(a).__name__
        calls["a_has_toarray"] = hasattr(a, "toarray")
        calls["ord"] = ord
        return 3.0

    monkeypatch.setattr(sparse_linalg, "_materialize_dense_array", fail_materialize)
    monkeypatch.setattr(dense_linalg, "norm", fake_norm)

    result = sparse_linalg.norm(matrix, ord="fro")

    assert result == 3.0
    assert calls == {"a_type": "CSRMatrix", "a_has_toarray": True, "ord": "fro"}


def test_sparse_group_a_and_c_share_dense_coercion_first_blocker(monkeypatch):
    import hala.linalg as dense_linalg
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[4.0, 1.0], [1.0, 3.0]], dtype=float))
    original_as_ndarray = dense_linalg._as_ndarray

    def fail_sparse_dense_coercion(value):
        if hasattr(value, "toarray"):
            raise RuntimeError("DENSE_CONTRACT_sparse_input_coercion")
        return original_as_ndarray(value)

    monkeypatch.setattr(dense_linalg, "_as_ndarray", fail_sparse_dense_coercion)

    for operation in (
        lambda: sparse_linalg.splu(matrix),
        lambda: sparse_linalg.norm(matrix),
    ):
        try:
            operation()
        except RuntimeError as exc:
            assert "DENSE_CONTRACT_sparse_input_coercion" in str(exc)
        else:  # pragma: no cover - regression guard
            raise AssertionError("dense coercion blocker should raise before sparse delegate completes")


def test_sparse_group_b_except_eigs_still_hits_dense_coercion_first(monkeypatch):
    import hala.linalg as dense_linalg
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[2.0, 1.0], [1.0, 2.0]], dtype=float))
    original_as_ndarray = dense_linalg._as_ndarray

    def fail_sparse_dense_coercion(value):
        if hasattr(value, "toarray"):
            raise RuntimeError("DENSE_SPECTRAL_sparse_input_coercion")
        return original_as_ndarray(value)

    monkeypatch.setattr(dense_linalg, "_as_ndarray", fail_sparse_dense_coercion)

    for operation in (
        lambda: sparse_linalg.eigsh(matrix, k=1),
        lambda: sparse_linalg.svds(matrix, k=1),
    ):
        try:
            operation()
        except RuntimeError as exc:
            assert "DENSE_SPECTRAL_sparse_input_coercion" in str(exc)
        else:  # pragma: no cover - regression guard
            raise AssertionError("dense spectral coercion should fire before lane04 handoff for eigsh/svds")


def test_sparse_row_iteration_paths_avoid_toarray_materialization(monkeypatch):
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(np.array([[4.0, 0.0], [1.0, 3.0]]))
    original_toarray = type(matrix).toarray

    def fail_toarray(self):
        raise AssertionError("row-iteration sparse paths should not call toarray()")

    monkeypatch.setattr(type(matrix), "toarray", fail_toarray)
    try:
        triangular = sparse_linalg.spsolve_triangular(matrix, np.array([8.0, 11.0]), lower=True)
        jacobi = sparse_linalg.jacobi(
            matrix,
            np.array([8.0, 11.0]),
            x0=np.zeros(2),
            tol=1e-8,
            maxiter=50,
        )
        gauss_seidel = sparse_linalg.gauss_seidel(
            matrix,
            np.array([8.0, 11.0]),
            x0=np.zeros(2),
            tol=1e-8,
            maxiter=50,
        )
        sor = sparse_linalg.sor(
            matrix,
            np.array([8.0, 11.0]),
            omega=1.0,
            x0=np.zeros(2),
            tol=1e-8,
            maxiter=50,
        )
    finally:
        monkeypatch.setattr(type(matrix), "toarray", original_toarray)

    expected = np.array([2.0, 3.0])
    assert np.allclose(triangular, expected)
    assert np.allclose(jacobi[0], expected, atol=1e-6)
    assert np.allclose(gauss_seidel[0], expected, atol=1e-8)
    assert np.allclose(sor[0], expected, atol=1e-8)


def test_sparse_spsolve_triangular_fast_path_avoids_toarray(monkeypatch):
    import hala.sparse.linalg as sparse_linalg

    matrix = hala.sparse.CSRMatrix.from_dense(
        np.array([[2.0, 0.0], [1.0, 3.0]], dtype=float)
    )
    original_toarray = type(matrix).toarray

    def fail_toarray(self):
        raise AssertionError("triangular sparse spsolve fast-path should not call toarray()")

    monkeypatch.setattr(type(matrix), "toarray", fail_toarray)
    try:
        vector_solution = sparse_linalg.spsolve(matrix, np.array([2.0, 5.0], dtype=float))
        matrix_solution = sparse_linalg.spsolve(
            matrix,
            np.array([[2.0, 4.0], [5.0, 10.0]], dtype=float),
        )
    finally:
        monkeypatch.setattr(type(matrix), "toarray", original_toarray)

    assert np.allclose(vector_solution, np.array([1.0, 4.0 / 3.0]))
    assert np.allclose(
        matrix_solution,
        np.array([[1.0, 2.0], [4.0 / 3.0, 8.0 / 3.0]], dtype=float),
    )


def test_cp_tensor_is_importable_from_public_linalg_surface():
    from hala.linalg import CPTensor

    tensor = CPTensor(np.ones(2), [np.ones((3, 2)), np.ones((4, 2))])
    assert tensor.rank == 2
    assert tensor.shape == (3, 4)


def test_hosvd_formal_result_is_available_from_public_linalg_surface():
    from hala.linalg import TuckerDecompositionResult, hosvd

    X = np.arange(1.0, 28.0).reshape(3, 3, 3)
    result = hosvd(X, ranks=(2, 2, 2), return_result=True)

    assert isinstance(result, TuckerDecompositionResult)
    assert result.method == "hosvd"
    assert result.to_legacy().core_shape == (2, 2, 2)


def test_direct_solve_formal_results_are_available_from_public_surfaces():
    from hala.linalg import DirectSolveResult, solve
    from hala.sparse import CSRMatrix
    import hala.sparse.linalg as sparse_linalg

    matrix = np.array([[3.0, 1.0], [1.0, 2.0]], dtype=float)
    rhs = np.array([9.0, 8.0], dtype=float)

    dense_result = solve(matrix, rhs, return_result=True)
    sparse_result = sparse_linalg.spsolve(CSRMatrix.from_dense(matrix), rhs, return_result=True)

    assert isinstance(dense_result, DirectSolveResult)
    assert dense_result.method == "solve"
    assert np.allclose(dense_result.to_legacy().data, np.array([2.0, 3.0]))

    assert isinstance(sparse_result, DirectSolveResult)
    assert sparse_result.method == "spsolve"
    assert np.allclose(sparse_result.to_legacy(), np.array([2.0, 3.0]))


def test_least_squares_formal_result_is_available_from_public_surface():
    from hala.linalg import LeastSquaresResult, lstsq

    matrix = np.array([[1.0, 1.0], [1.0, 2.0], [1.0, 3.0]], dtype=float)
    rhs = np.array([1.0, 2.0, 2.0], dtype=float)

    result = lstsq(matrix, rhs, return_result=True)

    assert isinstance(result, LeastSquaresResult)
    assert result.method == "lstsq"
    assert np.allclose(result.to_legacy()[0].data, result.solution)
    assert np.allclose(result.to_legacy()[1].data, result.residuals)
    assert result.rank == 2


def test_tt_arithmetic_formal_results_are_available_from_public_linalg_surface():
    from hala.linalg import TTDecompositionResult, tt_add, tt_hadamard, tt_svd

    left = tt_svd(np.einsum("i,j,k->ijk", [1.0, 2.0], [1.0, 3.0], [2.0, 4.0]), tol=1e-12, max_rank=1)
    right = tt_svd(
        np.einsum("i,j,k->ijk", [0.5, 1.5], [2.0, 1.0], [1.0, 0.25]),
        tol=1e-12,
        max_rank=1,
    )

    add_result = tt_add(left, right, return_result=True)
    hadamard_result = tt_hadamard(left, right, return_result=True)

    assert isinstance(add_result, TTDecompositionResult)
    assert add_result.method == "tt_add"
    assert add_result.within_tolerance is True
    assert np.allclose(add_result.to_legacy().full(), left.full() + right.full())

    assert isinstance(hadamard_result, TTDecompositionResult)
    assert hadamard_result.method == "tt_hadamard"
    assert hadamard_result.within_tolerance is True
    assert np.allclose(hadamard_result.to_legacy().full(), left.full() * right.full())


def test_standalone_dense_linalg_imports_cleanly_in_fresh_interpreter():
    env = dict(os.environ)
    env["PYTHONPATH"] = str(ROOT / "src")
    probe = subprocess.run(
        [
            sys.executable,
            "-c",
            (
                "import hala.linalg as dense; "
                "report = dense.dense_linalg_backend_report(); "
                "print(report['public_surface_module'])"
            ),
        ],
        cwd=ROOT,
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )

    assert probe.returncode == 0, probe.stderr
    assert probe.stdout.strip() == "hala.linalg"


def test_visualization_surface_tolerates_optional_pil_import_failures_in_fresh_interpreter():
    env = dict(os.environ)
    env["PYTHONPATH"] = str(ROOT / "src")
    script = """
import builtins
import importlib
import sys
import unittest.mock

original_import = builtins.__import__


def guarded_import(name, globals=None, locals=None, fromlist=(), level=0):
    if name == "matplotlib.pyplot":
        raise ImportError(
            "cannot import name '_version' from partially initialized module 'PIL'",
            name="PIL",
        )
    return original_import(name, globals, locals, fromlist, level)


for key in list(sys.modules):
    if (
        key == "hala.visualization"
        or key.startswith("hala.visualization.")
        or key.startswith("matplotlib")
        or key == "PIL"
        or key.startswith("PIL.")
    ):
        sys.modules.pop(key, None)


with unittest.mock.patch("builtins.__import__", side_effect=guarded_import):
    visualization = importlib.import_module("hala.visualization")

assert callable(visualization.hala_visualization_2d_foundation_packet)
assert "plot" not in visualization.__all__
print("ok")
"""
    probe = subprocess.run(
        [
            sys.executable,
            "-c",
            script,
        ],
        cwd=ROOT,
        env=env,
        capture_output=True,
        text=True,
        check=False,
    )

    assert probe.returncode == 0, probe.stderr
    assert probe.stdout.strip() == "ok"


def test_native_loader_ignores_bad_hala_lib_path(monkeypatch, tmp_path):
    import hala._c_bridge as c_bridge
    import hala.backends._clib as clib

    lib_name = {
        "win32": "hala_c.dll",
        "darwin": "libhala_c.dylib",
    }.get(sys.platform, "libhala_c.so")
    bad_dir = tmp_path / "bad-loader"
    bad_dir.mkdir()
    (bad_dir / lib_name).write_bytes(b"not-a-real-library")

    monkeypatch.setenv("HALA_LIB_PATH", str(bad_dir))
    clib = importlib.reload(clib)
    c_bridge = importlib.reload(c_bridge)

    try:
        available = clib.available()
        bridge_available = c_bridge.is_available()
    except OSError as exc:  # pragma: no cover - regression guard
        raise AssertionError(f"loader should swallow bad HALA_LIB_PATH entries: {exc}") from exc
    finally:
        monkeypatch.delenv("HALA_LIB_PATH", raising=False)
        importlib.reload(clib)
        importlib.reload(c_bridge)

    assert isinstance(available, bool)
    assert isinstance(bridge_available, bool)


def test_backend_probe_prefers_package_scoped_rust_module(monkeypatch):
    import hala._bindings as bindings

    bindings.available_backends.cache_clear()
    imported = []

    def fake_import(name):
        imported.append(name)
        if name == "hala._hala_rust":
            return object()
        raise ImportError(name)

    monkeypatch.setattr(bindings.importlib, "import_module", fake_import)
    monkeypatch.setattr(bindings, "_detect_zig_backend", lambda: False)
    try:
        backends = bindings.available_backends()

        assert backends["rust"] is True
        assert "hala._hala_rust" in imported
    finally:
        bindings.available_backends.cache_clear()


def test_backend_probe_uses_lightweight_ctypes_loader(monkeypatch):
    import hala._bindings as bindings
    import hala.backends._clib as clib

    bindings.available_backends.cache_clear()
    monkeypatch.setattr(bindings, "_module_available", lambda *names: False)
    monkeypatch.setattr(bindings, "_detect_zig_backend", lambda: False)
    monkeypatch.setattr(clib, "available", lambda: True)
    monkeypatch.setitem(sys.modules, "hala._c_bridge", None)

    try:
        backends = bindings.available_backends()
        assert backends == {
            "c_pybind": False,
            "c_ctypes": True,
            "rust": False,
            "zig": False,
        }
    finally:
        bindings.available_backends.cache_clear()


def test_c_accelerated_uses_lightweight_ctypes_loader(monkeypatch):
    import hala.backends._clib as clib

    monkeypatch.setattr(clib, "available", lambda: True)
    monkeypatch.setitem(sys.modules, "hala._c_bridge", None)

    assert hala.c_accelerated() is True


@pytest.mark.parametrize(
    ("module_name", "callable_name"),
    (
        ("hala.numeric._surface", "get_c_library"),
        ("hala.image._surface", "get_c_library"),
        ("hala.numeric.packet", "_get_lib"),
    ),
)
def test_surface_loaders_use_lightweight_ctypes_loader(
    monkeypatch,
    module_name,
    callable_name,
):
    import hala.backends._clib as clib

    sentinel = object()
    module = importlib.import_module(module_name)

    monkeypatch.setattr(clib, "get_lib", lambda: sentinel)
    monkeypatch.setitem(sys.modules, "hala._c_bridge", None)

    assert getattr(module, callable_name)() is sentinel
