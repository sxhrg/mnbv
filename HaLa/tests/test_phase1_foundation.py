import ctypes
import json
import unittest
from pathlib import Path
from unittest import mock

import numpy as np

from hala.core import (
    DeviceLeaseRecord,
    DeviceMemoryType,
    DeviceKind,
    FragmentationStats,
    LeakRecord,
    ObjectPoolConfig,
    ObjectPoolStats,
    PagePoolConfig,
    PagePoolStats,
    StorageOrder,
    describe_batch_layout,
    describe_dense,
    describe_device_buffer,
    describe_sparse,
    describe_view,
    foundation_manifest,
    memory_pool_foundation_packet,
)
from hala.numeric import (
    error_propagation_acceptance_report_document,
    error_propagation_diagnostic_cache_pack_document,
    error_propagation_foundation_asset_document,
    error_propagation_foundation_contract_document,
    error_propagation_public_samples_document,
    error_propagation_result_object_pack_document,
    error_propagation_template_bundle_document,
    error_propagation_workspace_entry_document,
    Matrix,
    float_model_acceptance_report_document,
    float_model_bridge_plan_document,
    float_model_diagnostic_cache_pack_document,
    float_model_foundation_asset_document,
    float_model_foundation_contract_document,
    float_model_hardware_profile_document,
    float_model_public_samples_document,
    float_model_reference_compare_batch_validation_document,
    float_model_result_object_pack_document,
    float_model_template_bundle_document,
    float_model_workspace_entry_document,
    multiprecision_acceptance_report_document,
    multiprecision_foundation_asset_document,
    multiprecision_foundation_contract_document,
    multiprecision_project_engineering_package_document,
    multiprecision_public_samples_document,
    multiprecision_template_bundle_document,
    multiprecision_route_contracts,
    multiprecision_report_archive_document,
    multiprecision_result_object_pack_document,
    multiprecision_workspace_entry_document,
    interval_acceptance_report_document,
    interval_foundation_asset_document,
    interval_foundation_contract_document,
    interval_public_samples_document,
    interval_result_object_pack_document,
    interval_workspace_entry_document,
    units_acceptance_report_document,
    units_foundation_asset_document,
    units_foundation_contract_document,
    units_help_template_bundle_document,
    units_offline_distribution_manifest_document,
    units_public_samples_document,
    units_result_object_pack_document,
    units_workspace_entry_document,
    quadrature_acceptance_report_document,
    quadrature_diagnostic_cache_pack_document,
    quadrature_foundation_asset_document,
    quadrature_foundation_contract_document,
    quadrature_public_samples_document,
    quadrature_result_object_pack_document,
    quadrature_template_bundle_document,
    quadrature_workspace_entry_document,
    diff_acceptance_report_document,
    diff_diagnostic_cache_pack_document,
    diff_foundation_asset_document,
    diff_foundation_contract_document,
    diff_public_samples_document,
    diff_result_object_pack_document,
    diff_template_bundle_document,
    diff_workspace_entry_document,
    random_acceptance_report_document,
    random_foundation_asset_document,
    random_foundation_contract_document,
    random_project_engineering_package_document,
    random_public_samples_document,
    random_report_archive_document,
    random_result_object_pack_document,
    random_template_bundle_document,
    random_workspace_entry_document,
    series_acceptance_report_document,
    series_foundation_asset_document,
    series_foundation_contract_document,
    series_parameter_scan_snapshot_document,
    series_project_engineering_package_document,
    series_public_samples_document,
    series_report_archive_document,
    series_result_object_pack_document,
    series_template_bundle_document,
    series_workspace_entry_document,
    matfunc_acceptance_report_document,
    matfunc_benchmark_reference_pack_document,
    matfunc_foundation_asset_document,
    matfunc_foundation_contract_document,
    matfunc_help_template_bundle_document,
    matfunc_parameter_scan_snapshot_document,
    matfunc_project_engineering_package_document,
    matfunc_public_samples_document,
    matfunc_report_archive_document,
    matfunc_workspace_entry_document,
    rootfind_acceptance_report_document,
    rootfind_benchmark_reference_package_document,
    rootfind_foundation_asset_document,
    rootfind_foundation_contract_document,
    rootfind_public_samples_document,
    rootfind_result_object_pack_document,
    rootfind_template_bundle_document,
    rootfind_workspace_entry_document,
)
from hala.sparse import CSRMatrix


class _DenseWrapper:
    def __init__(self, data):
        self.data = np.asarray(data)


class Phase1FoundationTests(unittest.TestCase):
    def _read_relative(self, relative_path: str) -> str:
        root = Path(__file__).resolve().parents[1]
        return (root / relative_path).read_text(encoding="utf-8")

    def _native_parallel_scheduler_workflow_bundle_text(self, workflow_name: str) -> str:
        from hala.backends._clib import get_lib

        lib = get_lib()
        if lib is None:
            self.skipTest("c_ctypes native backend unavailable")

        formatter = getattr(lib, "hala_sched_workflow_bundle_format", None)
        if formatter is None:
            self.skipTest("hala_sched_workflow_bundle_format unavailable in native library")

        formatter.argtypes = [
            ctypes.c_char_p,
            ctypes.POINTER(ctypes.c_char),
            ctypes.c_int32,
            ctypes.POINTER(ctypes.c_int32),
        ]
        formatter.restype = ctypes.c_int

        buffer = ctypes.create_string_buffer(131072)
        written = ctypes.c_int32()
        status = formatter(
            workflow_name.encode("utf-8"),
            buffer,
            ctypes.c_int32(ctypes.sizeof(buffer)),
            ctypes.byref(written),
        )
        self.assertEqual(status, 0)
        self.assertGreater(written.value, 0)
        return buffer.raw[: written.value].decode("utf-8")

    def _assert_runtime_foundation_surface(self, manifest_entry, packet, *, workspace=None):
        self.assertEqual(packet.packet, manifest_entry["packet"])
        for attr in ("stage", "version_tag", "version_semantics", "workspace_entry_id"):
            if hasattr(packet, attr) and attr in manifest_entry:
                value = getattr(packet, attr)
                if hasattr(value, "value"):
                    value = value.value
                self.assertEqual(value, manifest_entry[attr])

        for attr in (
            "asset_paths",
            "formal_objects",
            "template_assets",
            "acceptance_cases",
            "route_contracts",
            "public_sample_packages",
        ):
            if hasattr(packet, attr):
                self.assertGreater(len(getattr(packet, attr)), 0, attr)

        if workspace is None:
            return

        if "workspace_entry_id" in manifest_entry:
            self.assertEqual(workspace.entry_id, manifest_entry["workspace_entry_id"])

        for attr in ("asset_inventory", "route_contracts", "public_sample_packages", "template_assets"):
            if hasattr(workspace, attr):
                self.assertGreater(len(getattr(workspace, attr)), 0, attr)

    def test_dense_descriptor_accepts_data_wrappers(self):
        descriptor = describe_dense(_DenseWrapper([[1.0, 2.0], [3.0, 4.0]]), name="A")

        self.assertEqual(descriptor.name, "A")
        self.assertEqual(descriptor.shape, (2, 2))
        self.assertEqual(descriptor.dtype, "float64")
        self.assertEqual(descriptor.storage_order, StorageOrder.ROW_MAJOR)
        self.assertTrue(descriptor.contiguous)

    def test_sparse_descriptor_reports_format_and_density(self):
        sparse = CSRMatrix.from_dense(np.array([[1.0, 0.0], [0.0, 2.0], [0.0, 0.0]]))
        descriptor = describe_sparse(sparse, name="S")

        self.assertEqual(descriptor.name, "S")
        self.assertEqual(descriptor.format, "csr")
        self.assertEqual(descriptor.nnz, 2)
        self.assertGreater(descriptor.density, 0.0)
        self.assertLess(descriptor.density, 1.0)

    def test_view_descriptor_detects_shared_memory(self):
        base = np.arange(12.0).reshape(3, 4)
        view = base[:, ::2]
        descriptor = describe_view(base, view, name="slice")

        self.assertEqual(descriptor.base_shape, (3, 4))
        self.assertEqual(descriptor.shape, (3, 2))
        self.assertTrue(descriptor.shares_memory)
        self.assertFalse(descriptor.contiguous)
        self.assertEqual(descriptor.storage_order, StorageOrder.STRIDED)

    def test_device_buffer_handle_tracks_dense_buffers(self):
        array = np.arange(8.0)
        handle = describe_device_buffer(array, name="vector", device_kind=DeviceKind.CPU)

        self.assertEqual(handle.name, "vector")
        self.assertEqual(handle.storage_kind, "dense")
        self.assertEqual(handle.device_kind, DeviceKind.CPU)
        self.assertGreater(handle.nbytes, 0)

    def test_batch_layout_splits_batch_and_sample_axes(self):
        layout = describe_batch_layout(np.ones((5, 2, 3)), batch_dims=1, name="batch")

        self.assertEqual(layout.batch_shape, (5,))
        self.assertEqual(layout.sample_shape, (2, 3))
        self.assertEqual(layout.sample_count, 5)
        self.assertEqual(layout.sample_ndim, 2)

    def test_matrix_object_methods_match_foundation_contracts(self):
        matrix = Matrix(np.arange(12.0).reshape(3, 4), copy=False)
        view = matrix[1:, ::2]

        self.assertEqual(matrix.describe(name="A"), describe_dense(matrix.data, name="A"))
        self.assertEqual(
            view.describe_view(matrix, name="slice"),
            describe_view(matrix.data, view.data, name="slice"),
        )
        self.assertEqual(
            matrix.device_buffer(name="A", device_kind=DeviceKind.CPU),
            describe_device_buffer(matrix.data, name="A", device_kind=DeviceKind.CPU),
        )
        self.assertEqual(
            matrix.batch_layout(batch_dims=1, name="batch"),
            describe_batch_layout(matrix.data, batch_dims=1, name="batch"),
        )

    def test_sparse_object_methods_match_foundation_contracts(self):
        sparse = CSRMatrix.from_dense(np.array([[1.0, 0.0], [0.0, 2.0], [0.0, 0.0]]))

        self.assertEqual(sparse.describe(name="S"), describe_sparse(sparse, name="S"))
        self.assertEqual(
            sparse.device_buffer(name="S", device_kind=DeviceKind.CPU),
            describe_device_buffer(sparse, name="S", device_kind=DeviceKind.CPU),
        )

    def test_memory_pool_runtime_contract_objects_match_topic03_semantics(self):
        page_config = PagePoolConfig(page_size=4096, max_pages=4, initial_pages=1, zero_on_alloc=True)
        object_config = ObjectPoolConfig(
            object_size=32,
            alignment=64,
            slab_capacity=8,
            max_slabs=0,
            zero_on_alloc=True,
            name="topic03.object_pool",
        )
        page_stats = PagePoolStats(page_size=4096, total_pages=2, active_pages=1, cached_pages=1)
        object_stats = ObjectPoolStats(name="topic03.object_pool", object_size=32, total_objects=8, active_objects=2)
        lease = DeviceLeaseRecord(
            lease_id=7,
            size=512,
            mem_type=DeviceMemoryType.STAGING,
            device_id=1,
            acquire_time_us=1234,
        )
        leak = LeakRecord(
            size=96,
            file="csrc/tests/test_mempool.c",
            line=250,
            func="fragmentation_stats_capture_formal_objects",
            timestamp_us=4567,
            thread_id=11,
            pointer_label="0x0100",
        )
        stats = FragmentationStats.from_components(
            page_pool=page_stats,
            object_pools=[object_stats],
            leases=[lease],
            leaks=[leak],
            global_alloc_count=5,
            global_free_count=4,
            global_bytes_current=96,
            global_peak_bytes=192,
        )

        self.assertEqual(page_config.page_size, 4096)
        self.assertEqual(object_config.slab_capacity, 8)
        self.assertEqual(page_stats.total_bytes, 8192)
        self.assertEqual(object_stats.total_bytes, 256)
        self.assertAlmostEqual(object_stats.utilization, 0.25)
        self.assertEqual(lease.mem_type, DeviceMemoryType.STAGING)
        self.assertEqual(leak.pointer_label, "0x0100")
        self.assertEqual(stats.lease_active_count, 1)
        self.assertEqual(stats.leak_count, 1)
        self.assertGreater(stats.fragmentation_ratio, 0.5)
        self.assertLess(stats.fragmentation_ratio, 0.6)

    def test_sparse_device_buffer_tracks_mutability_from_storage_arrays(self):
        sparse = CSRMatrix.from_dense(np.array([[1.0, 0.0], [0.0, 2.0], [0.0, 0.0]]))
        sparse.data.flags.writeable = False
        sparse.indices.flags.writeable = False
        sparse.indptr.flags.writeable = False

        handle = describe_device_buffer(sparse, name="S", device_kind=DeviceKind.CPU)

        self.assertEqual(handle.storage_kind, "sparse")
        self.assertFalse(handle.mutable)

    def test_foundation_manifest_exposes_phase1_assets(self):
        manifest = foundation_manifest()
        container_contracts = manifest["container_contracts"]
        memory_contracts = manifest["memory_contracts"]
        memory_pool_foundation = manifest["memory_pool_foundation"]
        signal_foundation = manifest["signal_foundation"]
        float_model = manifest["numeric_float_model"]
        error_propagation = manifest["numeric_error_propagation"]
        multiprecision_foundation = manifest["numeric_multiprecision"]
        interval_foundation = manifest["numeric_interval"]
        quadrature_foundation = manifest["numeric_quadrature"]
        diff_foundation = manifest["numeric_diff"]
        random_foundation = manifest["numeric_random"]
        series_foundation = manifest["numeric_series"]
        matfunc_foundation = manifest["numeric_matfunc"]
        units_foundation = manifest["numeric_units"]
        rootfind_foundation = manifest["numeric_rootfind"]
        numeric_dense_core = manifest["numeric_dense_core"]
        fft_foundation = manifest["fft_foundation"]
        geometry_foundation = manifest["geometry_foundation"]
        crs_foundation = manifest["crs_foundation"]
        ode_foundation = manifest["ode_foundation"]
        dense_linalg_foundation = manifest["dense_linalg_foundation"]
        bio_sequence_foundation = manifest["bio_sequence_foundation"]
        fem_foundation = manifest["fem_foundation"]
        graph_foundation = manifest["graph_foundation"]
        stats_foundation = manifest["stats_foundation"]
        finance_market_data_foundation = manifest["finance_market_data_foundation"]
        image_foundation = manifest["image_foundation"]
        ml_autodiff_foundation = manifest["ml_autodiff_foundation"]
        optim_lp_foundation = manifest["optim_lp_foundation"]
        classic_control_foundation = manifest["classic_control_foundation"]
        circuit_foundation = manifest["circuit_foundation"]
        notebook_foundation = manifest["notebook_foundation"]
        text_foundation = manifest["text_foundation"]
        parallel_scheduler_foundation = manifest["parallel_scheduler_foundation"]
        data_directory_database = manifest["data_directory_database"]
        master_application_integration = manifest["master_application_integration"]
        quantum_foundation = manifest["quantum_foundation"]
        physics_finite_volume_foundation = manifest["physics_finite_volume_foundation"]
        robotics_kinematics_foundation = manifest["robotics_kinematics_foundation"]
        simulate_blockdiagram_foundation = manifest["simulate_blockdiagram_foundation"]
        visualization_2d_foundation = manifest["visualization_2d_foundation"]
        symbolic_foundation = manifest["symbolic_foundation"]

        self.assertEqual(manifest["phase"], "phase1")
        self.assertEqual(manifest["runtime_abi_contracts"]["packet"], "P1-RUNTIME-ABI-001")
        self.assertTrue(manifest["runtime_abi_contracts"]["assets"]["c_array_abi"])
        self.assertTrue(manifest["runtime_abi_contracts"]["assets"]["rust_ffi_fallback_snapshot"])
        self.assertIn("csrc/include/hala_abi.h", manifest["runtime_abi_contracts"]["c_surface"])
        self.assertIn("csrc/include/hala_mempool.h", manifest["runtime_abi_contracts"]["c_surface"])
        self.assertIn(
            "rsrc/hala-common/src/abi.rs",
            manifest["runtime_abi_contracts"]["source_docs"]["rust_surface"]["hala-common"],
        )
        self.assertIn(
            "rsrc/hala-common/src/memory.rs",
            manifest["runtime_abi_contracts"]["source_docs"]["rust_surface"]["hala-common"],
        )
        self.assertEqual(memory_contracts["packet"], "P1-MEMORY-CONTRACTS-001")
        self.assertEqual(memory_contracts["stage"], "foundation_freeze")
        self.assertTrue(memory_contracts["assets"]["allocator_stats"])
        self.assertTrue(memory_contracts["assets"]["pool_snapshot"])
        self.assertTrue(memory_contracts["assets"]["arena_snapshot"])
        self.assertTrue(memory_contracts["assets"]["page_pool"])
        self.assertTrue(memory_contracts["assets"]["object_pool"])
        self.assertTrue(memory_contracts["assets"]["device_lease"])
        self.assertTrue(memory_contracts["assets"]["leak_tracker"])
        self.assertTrue(memory_contracts["assets"]["fragmentation_stats"])
        self.assertTrue(memory_contracts["assets"]["global_snapshot"])
        self.assertIn("hala.core.AllocatorStats", memory_contracts["public_objects"])
        self.assertIn("hala.core.PoolSnapshot", memory_contracts["public_objects"])
        self.assertIn("hala.core.ArenaSnapshot", memory_contracts["public_objects"])
        self.assertIn("hala.core.PagePoolConfig", memory_contracts["public_objects"])
        self.assertIn("hala.core.FragmentationStats", memory_contracts["public_objects"])
        self.assertIn("rsrc/hala-common/src/memory.rs", memory_contracts["source_docs"]["rust_surface"])
        self.assertIn("tests/test_runtime_memory_contracts.py", memory_contracts["source_docs"]["validation_surface"])
        self.assertEqual(memory_pool_foundation["packet"], "P1-MEMPOOL-FOUNDATION-001")
        self.assertEqual(memory_pool_foundation["stage"], "foundation_freeze")
        self.assertIn("hala.core.runtime.PagePoolConfig", memory_pool_foundation["formal_objects"])
        self.assertIn("hala_runtime::FragmentationStats", memory_pool_foundation["formal_objects"])
        self.assertEqual(manifest["descriptor_contracts"]["packet"], "P1-DESCRIPTORS-001")
        self.assertEqual(container_contracts["packet"], "P1-CONTAINERS-001")
        self.assertEqual(container_contracts["doc_anchor"], container_contracts["packet"])
        self.assertTrue(manifest["descriptor_contracts"]["assets"]["shape_contract"])
        self.assertTrue(manifest["descriptor_contracts"]["assets"]["layout_contract"])
        self.assertTrue(manifest["descriptor_contracts"]["assets"]["view_contract"])
        self.assertIn("hala.core.DenseDescriptor", manifest["descriptor_contracts"]["public_objects"])
        self.assertIn("hala.core.NativeDeviceBuffer", manifest["descriptor_contracts"]["public_objects"])
        self.assertIn("hala.core.create_native_device_buffer", manifest["descriptor_contracts"]["public_objects"])
        self.assertIn("hala.core.create_native_device_buffer_from_array", manifest["descriptor_contracts"]["public_objects"])
        self.assertIn("hala.core.create_dense_array_from_device_buffer", manifest["descriptor_contracts"]["public_objects"])
        self.assertIn("hala.core.native_device_buffer_to_array", manifest["descriptor_contracts"]["public_objects"])
        self.assertTrue(container_contracts["assets"]["rust_container_surface"])
        self.assertTrue(container_contracts["assets"]["shape_codec"])
        self.assertTrue(container_contracts["assets"]["layout_codec"])
        self.assertTrue(container_contracts["assets"]["view_codec"])
        self.assertTrue(container_contracts["assets"]["dense_descriptor"])
        self.assertTrue(container_contracts["assets"]["sparse_descriptor"])
        self.assertIn("hala.core.NativeDeviceBuffer", container_contracts["public_objects"])
        self.assertIn("hala.core.create_native_device_buffer", container_contracts["public_objects"])
        self.assertIn("hala.core.create_native_device_buffer_from_array", container_contracts["public_objects"])
        self.assertIn("hala.core.create_dense_array_from_device_buffer", container_contracts["public_objects"])
        self.assertIn("hala.core.native_device_buffer_to_array", container_contracts["public_objects"])
        self.assertTrue(container_contracts["assets"]["matrix_object_methods"])
        self.assertTrue(container_contracts["assets"]["sparse_object_methods"])
        self.assertIn("hala_containers::Shape", container_contracts["rust_surface"])
        self.assertIn("hala_containers::StridedLayout", container_contracts["rust_surface"])
        self.assertIn("hala_containers::ArrayView", container_contracts["rust_surface"])
        self.assertIn("hala_containers::ArrayViewMut", container_contracts["rust_surface"])
        self.assertIn("hala_containers::ShapeCodec", container_contracts["rust_surface"])
        self.assertIn("hala_containers::LayoutCodec", container_contracts["rust_surface"])
        self.assertIn("hala_containers::ViewCodec", container_contracts["rust_surface"])
        self.assertIn("hala_containers::SmallBuffer", container_contracts["rust_surface"])
        self.assertIn("hala.numeric.Matrix", container_contracts["public_objects"])
        self.assertIn("hala.sparse.SparseMatrix", container_contracts["public_objects"])
        self.assertEqual(data_directory_database["packet"], "P1-DATA-DIRECTORY-DATABASE-001")
        self.assertEqual(data_directory_database["stage"], "first_usable_capability")
        self.assertIn("catalog_records", data_directory_database["formal_objects"])
        self.assertIn(
            "src/hala/core/data_directory_database.py",
            data_directory_database["source_docs"]["python_surface"],
        )
        self.assertEqual(
            master_application_integration["priority_recommendation"]["lane_id"],
            "publish_offline_delivery",
        )
        self.assertIn(
            "ops/scripts/run_phase1_installed_package_smoke.ps1",
            master_application_integration["priority_recommendation"]["target_files"],
        )
        self.assertIn("result_contracts", manifest)
        self.assertTrue(manifest["result_contracts"]["assets"]["iterative_solver_result"])
        self.assertTrue(manifest["result_contracts"]["assets"]["least_squares_result"])
        self.assertIn("hala.linalg.LeastSquaresResult", manifest["result_contracts"]["public_objects"])
        self.assertEqual(signal_foundation["packet"], "P1-SIGNAL-FOUNDATION-001")
        self.assertEqual(signal_foundation["stage"], "foundation_freeze")
        self.assertEqual(signal_foundation["version_tag"], "hala.signal.representation.v1")
        self.assertTrue(signal_foundation["acceptance_report"]["passed"])
        self.assertEqual(
            signal_foundation["workspace_entry_id"],
            "workspace_entry.discrete_signal_representation",
        )
        self.assertIn("signal_result_object_pack", signal_foundation["public_capabilities"])
        self.assertIn("rsrc/hala-signal/foundation_freeze.json", signal_foundation["asset_paths"])
        self.assertIn("src/hala/signal/_foundation.py", signal_foundation["source_docs"]["python_surface"])
        self.assertIn(
            "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
            signal_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn("tests/test_signal.py", signal_foundation["source_docs"]["validation_surface"])
        self.assertIn(
            "tests/test_hala_python.py",
            signal_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(float_model["packet"], "P1-FLOAT-MODEL-001")
        self.assertEqual(float_model["stage"], "foundation_freeze")
        self.assertEqual(float_model["version_tag"], "hala.numeric.float_model.foundation.v1")
        self.assertTrue(float_model["acceptance_report"]["passed"])
        self.assertIn("src/hala/numeric/float_model.py", float_model["source_docs"]["python_surface"])
        self.assertIn("csrc/include/hala_float_model.h", float_model["source_docs"]["native_surface"])
        self.assertIn(
            "csrc/numeric/float_model_bridge.h",
            float_model["source_docs"]["internal_native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/float_model.rs",
            float_model["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/float_model_foundation_freeze.json",
            float_model["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json",
            float_model["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/numeric/test_native_foundations.py",
            float_model["source_docs"]["validation_surface"],
        )
        self.assertEqual(error_propagation["packet"], "P1-ERROR-PROPAGATION-FOUNDATION-001")
        self.assertEqual(error_propagation["stage"], "foundation_freeze")
        self.assertEqual(
            error_propagation["version_tag"],
            "hala.numeric.error_propagation.foundation.v1",
        )
        self.assertTrue(error_propagation["acceptance_report"]["passed"])
        self.assertIn(
            "src/hala/numeric/error_propagation.py",
            error_propagation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_error_propagation.h",
            error_propagation["source_docs"]["native_surface"],
        )
        self.assertEqual(multiprecision_foundation["packet"], "P1-MULTIPRECISION-FOUNDATION-001")
        self.assertEqual(multiprecision_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            multiprecision_foundation["version_tag"],
            "hala.numeric.multiprecision.foundation.v1",
        )
        self.assertTrue(multiprecision_foundation["acceptance_report"]["passed"])
        self.assertIn(
            "trusted_result_archive",
            multiprecision_foundation["formal_objects"],
        )
        self.assertIn(
            "平台架构师",
            multiprecision_foundation["served_roles"],
        )
        self.assertIn(
            "version_maintainability",
            tuple(axis["axis_id"] for axis in multiprecision_foundation["acceptance_axes"]),
        )
        self.assertIn(
            "hala.numeric.DoubleDouble",
            multiprecision_foundation["public_capabilities"],
        )
        self.assertEqual(
            multiprecision_foundation["whole_machine_routes"]["project_space"],
            "hala://project/numeric/multiprecision",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/multiprecision_foundation_freeze.json",
            multiprecision_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json",
            multiprecision_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/templates/multiprecision_workflow_templates.json",
            multiprecision_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/reports/multiprecision_report_archive.json",
            multiprecision_foundation["asset_paths"],
        )
        self.assertEqual(
            len(multiprecision_foundation["route_contracts"]),
            3,
        )
        self.assertEqual(
            len(multiprecision_foundation["template_assets"]),
            2,
        )
        self.assertEqual(
            multiprecision_foundation["public_sample_packages"],
            ["multiprecision_public_samples"],
        )
        self.assertIn(
            "src/hala/numeric/multiprecision_foundation.py",
            multiprecision_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_multiprecision.h",
            multiprecision_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/multiprecision.rs",
            multiprecision_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(interval_foundation["packet"], "P1-INTERVAL-FOUNDATION-001")
        self.assertEqual(interval_foundation["stage"], "foundation_freeze")
        self.assertEqual(interval_foundation["version_tag"], "hala.numeric.interval.foundation.v1")
        self.assertTrue(interval_foundation["acceptance_report"]["passed"])
        self.assertIn("trusted_assertion_card", interval_foundation["formal_objects"])
        self.assertIn("hala.numeric.Interval", interval_foundation["public_capabilities"])
        self.assertEqual(
            interval_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_interval_foundation",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/interval_foundation_freeze.json",
            interval_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/numeric/interval_foundation.py",
            interval_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_interval.h",
            interval_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/interval.rs",
            interval_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(quadrature_foundation["packet"], "P1-QUADRATURE-FOUNDATION-001")
        self.assertEqual(quadrature_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            quadrature_foundation["version_tag"],
            "hala.numeric.quadrature.foundation.v1",
        )
        self.assertTrue(quadrature_foundation["acceptance_report"]["passed"])
        self.assertIn("integration_domain_object", quadrature_foundation["formal_objects"])
        self.assertIn("hala.numeric.quad", quadrature_foundation["public_capabilities"])
        self.assertEqual(
            quadrature_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_quadrature_foundation",
        )
        self.assertIn(
            "rsrc/hala-numeric/packages/quadrature_diagnostic_cache_pack.json",
            quadrature_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/templates/quadrature_template_bundle.json",
            quadrature_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/numeric/quadrature_foundation.py",
            quadrature_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_quadrature.h",
            quadrature_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/quadrature.rs",
            quadrature_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(units_foundation["packet"], "P1-UNITS-FOUNDATION-001")
        self.assertEqual(units_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            units_foundation["version_tag"],
            "hala.numeric.units.foundation.v1",
        )
        self.assertTrue(units_foundation["acceptance_report"]["passed"])
        self.assertIn("unit_system_registry", units_foundation["formal_objects"])
        self.assertIn("量纲约束卡", [item["display_name"] for item in units_foundation["formal_object_catalog"]])
        self.assertIn("hala.numeric.Unit", units_foundation["public_capabilities"])
        self.assertIn("质量与验收负责人", units_foundation["served_roles"])
        self.assertEqual(
            units_foundation["whole_machine_routes"]["publish_distribution"],
            "hala://distribution/numeric/units",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/units_foundation_freeze.json",
            units_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/templates/units_help_template_bundle.json",
            units_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json",
            units_foundation["asset_paths"],
        )
        self.assertEqual(len(units_foundation["route_contracts"]), 3)
        self.assertEqual(len(units_foundation["template_assets"]), 2)
        self.assertEqual(
            units_foundation["public_sample_packages"],
            ["units_public_samples"],
        )
        self.assertIn(
            "src/hala/numeric/units_foundation.py",
            units_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_units.h",
            units_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/units.rs",
            units_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(quadrature_foundation["packet"], "P1-QUADRATURE-FOUNDATION-001")
        self.assertEqual(quadrature_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            quadrature_foundation["version_tag"],
            "hala.numeric.quadrature.foundation.v1",
        )
        self.assertTrue(quadrature_foundation["acceptance_report"]["passed"])
        self.assertIn("integration_domain_object", quadrature_foundation["formal_objects"])
        self.assertIn("hala.numeric.quadrature_foundation_packet", quadrature_foundation["public_capabilities"])
        self.assertEqual(
            quadrature_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_quadrature_foundation",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/quadrature_foundation_freeze.json",
            quadrature_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/packages/quadrature_diagnostic_cache_pack.json",
            quadrature_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/templates/quadrature_template_bundle.json",
            quadrature_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/numeric/quadrature_foundation.py",
            quadrature_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_quadrature.h",
            quadrature_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/quadrature.rs",
            quadrature_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(diff_foundation["packet"], "P1-DIFF-FOUNDATION-001")
        self.assertEqual(diff_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            diff_foundation["version_tag"],
            "hala.numeric.diff.foundation.v1",
        )
        self.assertTrue(diff_foundation["acceptance_report"]["passed"])
        self.assertIn("difference_template_archive", diff_foundation["formal_objects"])
        self.assertIn("diff_foundation_packet", diff_foundation["public_capabilities"])
        self.assertEqual(
            diff_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_diff_foundation",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/diff_foundation_freeze.json",
            diff_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/packages/diff_diagnostic_cache_pack.json",
            diff_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/templates/diff_template_bundle.json",
            diff_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/numeric/diff_foundation.py",
            diff_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_diff.h",
            diff_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/diff.rs",
            diff_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(random_foundation["packet"], "P1-RANDOM-FOUNDATION-001")
        self.assertEqual(random_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            random_foundation["version_tag"],
            "hala.numeric.random.foundation.v1",
        )
        self.assertTrue(random_foundation["acceptance_report"]["passed"])
        self.assertIn("random_stream_object", random_foundation["formal_objects"])
        self.assertIn("hala.numeric.random_foundation_packet", random_foundation["public_capabilities"])
        self.assertEqual(
            random_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_random_foundation",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/random_foundation_freeze.json",
            random_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/packages/random_project_engineering_package.json",
            random_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/reports/random_report_archive.json",
            random_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/numeric/random_foundation.py",
            random_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_random.h",
            random_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/random.rs",
            random_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(series_foundation["packet"], "P1-SERIES-FOUNDATION-001")
        self.assertEqual(series_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            series_foundation["version_tag"],
            "hala.numeric.series.foundation.v1",
        )
        self.assertTrue(series_foundation["acceptance_report"]["passed"])
        self.assertIn("series_term_cache", series_foundation["formal_objects"])
        self.assertIn("hala.numeric.series_foundation_packet", series_foundation["public_capabilities"])
        self.assertEqual(
            series_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_series_foundation",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/series_foundation_freeze.json",
            series_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/reports/series_report_archive.json",
            series_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/scans/series_parameter_scan_snapshot.json",
            series_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/numeric/series_foundation.py",
            series_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_series.h",
            series_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/series.rs",
            series_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(matfunc_foundation["packet"], "P1-MATFUNC-FOUNDATION-001")
        self.assertEqual(matfunc_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            matfunc_foundation["version_tag"],
            "hala.numeric.matfunc.foundation.v1",
        )
        self.assertTrue(matfunc_foundation["acceptance_report"]["passed"])
        self.assertIn("matrix_function_request_record", matfunc_foundation["formal_objects"])
        self.assertIn("hala.numeric.matfunc_foundation_packet", matfunc_foundation["public_capabilities"])
        self.assertIn("hala.linalg.MatrixFunctionResult", matfunc_foundation["public_capabilities"])
        self.assertEqual(
            matfunc_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_matfunc_foundation",
        )
        self.assertIn(
            "rsrc/hala-numeric/assets/matfunc_foundation_freeze.json",
            matfunc_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/scans/matfunc_parameter_scan_snapshot.json",
            matfunc_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/packages/matfunc_benchmark_reference_pack.json",
            matfunc_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/numeric/matfunc_foundation.py",
            matfunc_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_matfunc.h",
            matfunc_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/matfunc.rs",
            matfunc_foundation["source_docs"]["rust_surface"],
        )
        self.assertEqual(rootfind_foundation["packet"], "P1-ROOTFIND-FOUNDATION-001")
        self.assertEqual(rootfind_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            rootfind_foundation["version_tag"],
            "hala.numeric.rootfind.foundation.v1",
        )
        self.assertTrue(rootfind_foundation["acceptance_report"]["passed"])
        self.assertIn("root_candidate_set", rootfind_foundation["formal_objects"])
        self.assertIn("hala.numeric.RootSet", rootfind_foundation["public_capabilities"])
        self.assertIn(
            "rsrc/hala-numeric/assets/rootfind_foundation_freeze.json",
            rootfind_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/packages/rootfind_benchmark_reference_package.json",
            rootfind_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-numeric/templates/rootfind_template_bundle.json",
            rootfind_foundation["asset_paths"],
        )
        self.assertEqual(
            rootfind_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.numeric_rootfind_foundation",
        )
        self.assertIn(
            "src/hala/numeric/rootfind_foundation.py",
            rootfind_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/numeric/rootfind.c",
            rootfind_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/src/rootfind.rs",
            rootfind_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn("numeric_dense_core", manifest)
        self.assertEqual(numeric_dense_core["packet"], "P1-NUMERIC-001")
        self.assertIn(
            "src/hala/numeric/packet.py",
            numeric_dense_core["source_docs"]["python_surface"],
        )
        self.assertIn(
            "src/hala/numeric/__init__.py",
            numeric_dense_core["source_docs"]["python_surface"],
        )
        self.assertIn(
            "docs/phase1/numeric_kernel_packet_dense_core.md",
            numeric_dense_core["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/numeric/benchmark_dense_core.cpp",
            numeric_dense_core["acceptance_entrypoints"],
        )
        self.assertIn(
            "tests/numeric/test_trusted_blas_parity.cpp",
            numeric_dense_core["optional_validation_lanes"],
        )
        self.assertIn(
            "csrc/numeric/reduction.cpp",
            numeric_dense_core["source_docs"]["native_surface"],
        )
        self.assertIn(
            "tests/numeric/test_dispatch.cpp",
            numeric_dense_core["source_docs"]["validation_surface"],
        )
        self.assertIn(
            "ops/scripts/run_phase1_smoke.ps1",
            numeric_dense_core["source_docs"]["ops_surface"],
        )
        self.assertIn(
            "ops/scripts/run_phase1_reference_benchmark.ps1",
            numeric_dense_core["source_docs"]["ops_surface"],
        )
        self.assertEqual(fft_foundation["packet"], "P1-FFT-FOUNDATION-001")
        self.assertEqual(fft_foundation["stage"], "foundation_freeze")
        self.assertEqual(fft_foundation["version_semantics"], "hala.fft.foundation.v1")
        self.assertTrue(fft_foundation["acceptance_report"]["passed"])
        self.assertEqual(
            fft_foundation["workspace_entry_id"],
            "workspace_entry.fft.signal_analysis",
        )
        self.assertIn("src/hala/fft/foundation.py", fft_foundation["source_docs"]["python_surface"])
        self.assertIn("csrc/include/hala_fft.h", fft_foundation["source_docs"]["native_surface"])
        self.assertIn("rsrc/hala-numeric/src/lib.rs", fft_foundation["source_docs"]["rust_surface"])
        self.assertIn(
            "src/hala/fft/assets/fft_foundation_packet.json",
            fft_foundation["asset_paths"],
        )
        self.assertIn(
            "tests/test_fft.py",
            fft_foundation["source_docs"]["validation_surface"],
        )
        self.assertIn(
            "csrc/tests/test_fft.cpp",
            fft_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(geometry_foundation["packet"], "P1-GEOMETRY-FOUNDATION-001")
        self.assertEqual(geometry_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            geometry_foundation["version_semantics"],
            "hala.geometry.foundation.v1",
        )
        self.assertTrue(geometry_foundation["acceptance_report"]["passed"])
        self.assertEqual(
            geometry_foundation["workspace_entry_id"],
            "workspace_entry.geometry.computational_geometry",
        )
        self.assertIn(
            "src/hala/geometry/foundation.py",
            geometry_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_algorithms.h",
            geometry_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-geometry/src/lib.rs",
            geometry_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "src/hala/geometry/assets/geometry_foundation_packet.json",
            geometry_foundation["asset_paths"],
        )
        self.assertIn(
            "tests/test_geometry.py",
            geometry_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(crs_foundation["packet"], "P1-GIS-CRS-FOUNDATION-001")
        self.assertEqual(crs_foundation["stage"], "foundation_frozen")
        self.assertEqual(
            crs_foundation["version_semantics"],
            "hala.gis.crs.foundation.v1",
        )
        self.assertEqual(
            crs_foundation["workspace_entry_id"],
            "workspace_entry.geometry.coordinate_reference_system",
        )
        self.assertEqual(crs_foundation["freeze_readiness"]["status"], "ready")
        self.assertTrue(crs_foundation["workspace_entry"]["acceptance_report"]["all_passed"])
        self.assertIn(
            "crs_registry_asset",
            crs_foundation["public_capabilities"],
        )
        self.assertIn(
            "src/hala/geometry/crs_foundation.py",
            crs_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/gis/hala_gis_crs.c",
            crs_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "src/hala/geometry/assets/crs_foundation_packet.json",
            crs_foundation["asset_paths"],
        )
        self.assertIn(
            "tests/test_geometry.py",
            crs_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(ode_foundation["packet"], "P1-ODE-FOUNDATION-001")
        self.assertEqual(ode_foundation["stage"], "foundation_frozen")
        self.assertEqual(ode_foundation["version_semantics"], "hala.ode.foundation.v1")
        self.assertTrue(ode_foundation["acceptance_report"]["overall_passed"])
        self.assertEqual(ode_foundation["workspace_entry_id"], "workspace_entry.ode_ivp")
        self.assertIn("formal_result_archive", ode_foundation["public_capabilities"])
        self.assertIn("rsrc/hala-ode/foundation_packet.json", ode_foundation["asset_paths"])
        self.assertIn("src/hala/ode/_foundation.py", ode_foundation["source_docs"]["python_surface"])
        self.assertIn("csrc/ode/ode_system.c", ode_foundation["source_docs"]["native_surface"])
        self.assertIn(
            "tests/test_integrate.py",
            ode_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(dense_linalg_foundation["packet"], "P1-LINALG-FOUNDATION-001")
        self.assertEqual(dense_linalg_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            dense_linalg_foundation["version_semantics"],
            "dense-linalg.foundation.v1",
        )
        self.assertTrue(dense_linalg_foundation["acceptance_gates"])
        self.assertEqual(
            dense_linalg_foundation["asset_paths"],
            [
                "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
                "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
                "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json",
            ],
        )
        self.assertIn(
            "src/hala/linalg/foundation.py",
            dense_linalg_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_linalg_foundation.h",
            dense_linalg_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-linalg/src/lib.rs",
            dense_linalg_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
            dense_linalg_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_linalg_api.py",
            dense_linalg_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(
            bio_sequence_foundation["foundation_packet"]["packet"],
            "P25-BIO-SEQUENCE-FOUNDATION-001",
        )
        self.assertEqual(
            bio_sequence_foundation["workspace_entry"]["entry_id"],
            "workspace_entry.bio_sequence_foundation",
        )
        self.assertTrue(bio_sequence_foundation["acceptance_evaluation"]["passed"])
        self.assertIn(
            "src/hala/bioinformatics/foundation.py",
            bio_sequence_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json",
            bio_sequence_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_bioinformatics_foundation.py",
            bio_sequence_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(fem_foundation["packet"], "P1-FEM-VARIATIONAL-001")
        self.assertEqual(fem_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            fem_foundation["version_semantics"],
            "hala.fem.variational.foundation.v1",
        )
        self.assertTrue(fem_foundation["acceptance_report"]["passed"])
        self.assertTrue(fem_foundation["foundation_freeze_snapshot"]["foundation_ready"])
        self.assertEqual(
            fem_foundation["workspace_entry_id"],
            "workspace_entry.weak_form_variational_framework",
        )
        self.assertEqual(len(fem_foundation["formal_objects"]), 4)
        self.assertEqual(len(fem_foundation["acceptance_gates"]), 8)
        self.assertEqual(len(fem_foundation["workflows"]), 3)
        self.assertIn("formal_weak_form_object", fem_foundation["public_capabilities"])
        self.assertIn(
            "rsrc/hala-fem/assets/variational_foundation_freeze.json",
            fem_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/fem/foundation.py",
            fem_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "src/hala/fem/__init__.py",
            fem_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/fem/hala_fem_variational_freeze.h",
            fem_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "csrc/legacy/fem/hala_fem_variational_freeze.c",
            fem_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "csrc/legacy/fem/test_hala_fem_variational_freeze.c",
            fem_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-fem/src/lib.rs",
            fem_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "tests/test_fem_foundation.py",
            fem_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(graph_foundation["packet"], "P1-GRAPH-FOUNDATION-001")
        self.assertEqual(graph_foundation["stage"], "base_freeze")
        self.assertEqual(graph_foundation["version_semantics"], "graph.foundation.v1")
        self.assertTrue(graph_foundation["acceptance_evaluation"]["passed"])
        self.assertEqual(graph_foundation["workspace_entry_id"], "workspace_entry.graph.foundation")
        self.assertIn("graph_object_warehouse", graph_foundation["public_capabilities"])
        self.assertIn(
            "src/hala/graph/foundation.py",
            graph_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/graph/hala_graph_freeze.c",
            graph_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-graph/src/lib.rs",
            graph_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-graph/assets/graph_foundation_freeze.json",
            graph_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_phase1_foundation.py",
            graph_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(stats_foundation["packet"], "P1-STATS-DIRECTION07-FOUNDATION-001")
        self.assertEqual(stats_foundation["stage"], "foundation_freeze")
        self.assertEqual(stats_foundation["version_tag"], "hala.stats.descriptive_robust.v1")
        self.assertTrue(stats_foundation["acceptance_report"]["functionality_pass"])
        self.assertTrue(stats_foundation["acceptance_report"]["numerical_stability_pass"])
        self.assertTrue(stats_foundation["acceptance_report"]["performance_pass"])
        self.assertEqual(
            stats_foundation["asset_paths"],
            [
                "rsrc/hala-stats/assets/stats_foundation_freeze.json",
                "rsrc/hala-stats/workspace_entry/stats_workspace_entry.json",
            ],
        )
        self.assertIn(
            "src/hala/stats/_foundation.py",
            stats_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "rsrc/hala-stats/Cargo.toml",
            stats_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-stats/src/lib.rs",
            stats_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-stats/assets/stats_foundation_freeze.json",
            stats_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "rsrc/hala-stats/workspace_entry/stats_workspace_entry.json",
            stats_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_stats.py",
            stats_foundation["source_docs"]["validation_surface"],
        )
        self.assertIn(
            "tests/test_phase1_foundation.py",
            stats_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(finance_market_data_foundation["packet"], "P1-FIN-MARKET-DATA-001")
        self.assertEqual(finance_market_data_foundation["stage"], "foundation_frozen")
        self.assertEqual(
            finance_market_data_foundation["market_data_catalog"]["asset_id"],
            "market_data_catalog",
        )
        self.assertEqual(
            finance_market_data_foundation["dataset_access_registry"]["asset_id"],
            "dataset_access_grant",
        )
        self.assertEqual(
            finance_market_data_foundation["trading_calendar_service"]["calendar_id"],
            "cn_trading_calendar_core",
        )
        self.assertEqual(
            finance_market_data_foundation["yield_curve_panel_summary"]["total_version_count"],
            3,
        )
        self.assertEqual(
            finance_market_data_foundation["factor_exposure_report_summary"]["factor_count"],
            4,
        )
        self.assertEqual(
            finance_market_data_foundation["asset_paths"],
            [
                "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
            ],
        )
        self.assertIn(
            "market_data_catalog_asset",
            finance_market_data_foundation["public_capabilities"],
        )
        self.assertIn(
            "src/hala/finance/market_data.py",
            finance_market_data_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/finance/hala_finance_market_data.c",
            finance_market_data_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-finance/src/lib.rs",
            finance_market_data_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "tests/test_hala_python.py",
            finance_market_data_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(image_foundation["packet"], "P1-IMAGE-PIXEL-COLORSPACE-001")
        self.assertEqual(image_foundation["stage"], "foundation_frozen")
        self.assertEqual(
            image_foundation["workspace_entry_id"],
            "workspace.image_pixel_colorspace.foundation.v1",
        )
        self.assertEqual(
            image_foundation["surface_packet"]["surface"],
            "image_pixel_colorspace",
        )
        self.assertTrue(image_foundation["acceptance_report"]["passed"])
        self.assertEqual(len(image_foundation["acceptance_cases"]), 4)
        self.assertEqual(len(image_foundation["public_regression_samples"]), 3)
        self.assertIn(
            "formal_visual_result_object_package",
            image_foundation["foundation_packet"]["public_capabilities"],
        )
        self.assertIn(
            "workspace/image_pixel_colorspace_entry",
            image_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/image/foundation.py",
            image_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/include/hala_image.h",
            image_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-image/src/lib.rs",
            image_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-image/foundation_packet.json",
            image_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_image_advanced.py",
            image_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(ml_autodiff_foundation["packet"], "P1-ML-AUTODIFF-FOUNDATION-001")
        self.assertEqual(ml_autodiff_foundation["stage"], "foundation_frozen")
        self.assertEqual(
            ml_autodiff_foundation["surface_packet"]["surface"],
            "tensor_autodiff",
        )
        self.assertTrue(ml_autodiff_foundation["acceptance_evaluation"]["passed"])
        self.assertEqual(
            ml_autodiff_foundation["workspace_entry_id"],
            "hala.ml.autodiff.workspace_entry",
        )
        self.assertEqual(len(ml_autodiff_foundation["formal_objects"]), 4)
        self.assertEqual(len(ml_autodiff_foundation["acceptance_gates"]), 5)
        self.assertIn("formal_gradient_object", ml_autodiff_foundation["public_capabilities"])
        self.assertIn(
            "rsrc/hala-ml/foundation_packet.json",
            ml_autodiff_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/ml/autodiff.py",
            ml_autodiff_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/ml/hala_ml.c",
            ml_autodiff_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-ml/src/lib.rs",
            ml_autodiff_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-ml/regression_reports/acceptance_evaluation.json",
            ml_autodiff_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_ml_autodiff_foundation.py",
            ml_autodiff_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(notebook_foundation["packet"], "P1-NOTEBOOK-FOUNDATION-013")
        self.assertEqual(notebook_foundation["stage"], "foundation_frozen")
        self.assertEqual(
            notebook_foundation["version_semantics"],
            "hala.notebook.foundation.v1",
        )
        self.assertEqual(
            notebook_foundation["workspace_entry_id"],
            "workspace_entry.interactive_notebook_kernel",
        )
        self.assertEqual(
            notebook_foundation["workspace_bundle_names"],
            [
                "notebook-kernel-teaching-sample",
                "script-engineering-reproduction-experiment",
                "interactive-usability-regression-pack",
            ],
        )
        self.assertEqual(
            notebook_foundation["asset_manifest"]["foundation_bundle"],
            "foundation_bundle.json",
        )
        self.assertEqual(
            notebook_foundation["asset_manifest"]["foundation_freeze_readiness_report"],
            "foundation_freeze_readiness_report.json",
        )
        self.assertIn(
            "formal_notebook_workspace_entry",
            notebook_foundation["public_capabilities"],
        )
        self.assertTrue(
            notebook_foundation["foundation_freeze_readiness_report"]["native_runtime_pending"]
        )
        self.assertIn(
            "rsrc/hala-notebook/foundation_bundle.json",
            notebook_foundation["asset_paths"],
        )
        self.assertIn(
            "rsrc/hala-notebook/foundation_freeze_readiness_report.json",
            notebook_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/notebook/_foundation.py",
            notebook_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "rsrc/hala-notebook/src/foundation.rs",
            notebook_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "tests/test_notebook.py",
            notebook_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(optim_lp_foundation["packet"], "P1-LP-001")
        self.assertEqual(optim_lp_foundation["stage"], "foundation_frozen")
        self.assertEqual(optim_lp_foundation["version_tag"], "hala.optim.lp.freeze.v1")
        self.assertEqual(optim_lp_foundation["workspace_entry_id"], "workspace_entry.lp.foundation")
        self.assertEqual(len(optim_lp_foundation["frozen_objects"]), 4)
        self.assertEqual(len(optim_lp_foundation["workflow_bindings"]), 3)
        self.assertEqual(len(optim_lp_foundation["acceptance_gates"]), 3)
        self.assertEqual(len(optim_lp_foundation["formal_objects"]), 7)
        self.assertEqual(len(optim_lp_foundation["acceptance_cases"]), 3)
        self.assertEqual(len(optim_lp_foundation["regression_samples"]), 3)
        self.assertEqual(len(optim_lp_foundation["asset_records"]), 23)
        self.assertEqual(optim_lp_foundation["acceptance_report"]["failed_case_ids"], [])
        self.assertTrue(
            all(item["passed"] for item in optim_lp_foundation["acceptance_report"]["gate_results"])
        )
        self.assertIn("lp_workspace_entry", optim_lp_foundation["public_capabilities"])
        self.assertIn(
            "rsrc/hala-optim/assets/lp.freeze.v1/foundation_packet.json",
            optim_lp_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/optim/lp_packet.py",
            optim_lp_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/optim/lp_freeze_impl.c",
            optim_lp_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-optim/src/lib.rs",
            optim_lp_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "tests/test_optimize.py",
            optim_lp_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(
            classic_control_foundation["packet"],
            "P15-CLASSIC-CONTROL-FOUNDATION-001",
        )
        self.assertEqual(
            classic_control_foundation["stage"],
            "foundation_freeze",
        )
        self.assertEqual(
            classic_control_foundation["version_semantics"],
            "classic_control.foundation.v1",
        )
        self.assertTrue(classic_control_foundation["acceptance_evaluation"]["passed"])
        self.assertEqual(
            classic_control_foundation["workspace_entry_id"],
            "workspace_entry.classic_control_foundation",
        )
        self.assertEqual(len(classic_control_foundation["route_contracts"]), 3)
        self.assertIn(
            "classic_control_acceptance_evaluation",
            classic_control_foundation["public_capabilities"],
        )
        self.assertIn(
            "rsrc/hala-control/assets/classic_control_foundation_freeze.json",
            classic_control_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/control/foundation.py",
            classic_control_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/control/hala_control_classic_freeze.c",
            classic_control_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "tests/test_control.py",
            classic_control_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(circuit_foundation["packet"], "P1-CIRCUIT-SCHEMATIC-001")
        self.assertEqual(circuit_foundation["stage"], "foundation_frozen")
        self.assertEqual(
            circuit_foundation["version_tag"],
            "hala.circuit.foundation.v1",
        )
        self.assertTrue(circuit_foundation["acceptance_evaluation"]["passed"])
        self.assertEqual(
            circuit_foundation["workspace_entry_id"],
            "workspace_entry.circuit_schematic_modeling_foundation",
        )
        self.assertEqual(len(circuit_foundation["formal_objects"]), 4)
        self.assertEqual(len(circuit_foundation["acceptance_cases"]), 3)
        self.assertEqual(len(circuit_foundation["workflows"]), 3)
        self.assertIn(
            "formal_schematic_object",
            circuit_foundation["public_capabilities"],
        )
        self.assertIn(
            "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
            circuit_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/circuit/foundation.py",
            circuit_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/circuit/hala_circuit_schematic.c",
            circuit_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-circuit/src/lib.rs",
            circuit_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "tests/test_hala_python.py",
            circuit_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(text_foundation["packet"], "P1-TEXT-FOUNDATION-001")
        self.assertEqual(text_foundation["stage"], "foundation_freeze")
        self.assertEqual(text_foundation["version_semantics"], "text.foundation.v1")
        self.assertEqual(text_foundation["surface_packet"]["surface"], "text")
        self.assertTrue(text_foundation["acceptance_report"]["passed"])
        self.assertEqual(text_foundation["workspace_entry_id"], "workspace_entry.text_foundation")
        self.assertEqual(len(text_foundation["acceptance_cases"]), 4)
        self.assertEqual(len(text_foundation["lexical_trace_samples"]), 4)
        self.assertIn("text_intake_report", text_foundation["public_capabilities"])
        self.assertIn(
            "rsrc/hala-text/assets/text_foundation_freeze.json",
            text_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/text/foundation.py",
            text_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/text/hala_text_intake.c",
            text_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-text/src/lib.rs",
            text_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
            text_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_hala_python.py",
            text_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(
            parallel_scheduler_foundation["packet_id"],
            "P1-SCHED-FOUNDATION-001",
        )
        self.assertEqual(parallel_scheduler_foundation["packet"], "P1-SCHED-FOUNDATION-001")
        self.assertEqual(parallel_scheduler_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            parallel_scheduler_foundation["freeze_manifest"]["object_type"],
            "hala.scheduler_foundation_freeze_manifest",
        )
        self.assertEqual(
            parallel_scheduler_foundation["runtime_archives"]["schedule_log"]["entry_count"],
            3,
        )
        self.assertEqual(
            parallel_scheduler_foundation["runtime_archives"]["gpu_job_ticket"]["entry_count"],
            3,
        )
        self.assertTrue(
            parallel_scheduler_foundation["workflow_bundles"]["desktop_research_batch"][
                "acceptance_profile"
            ]["passes"]
        )
        self.assertTrue(
            parallel_scheduler_foundation["workflow_bundles"]["gpu_submission_recovery"][
                "acceptance_evidence"
            ]["trace_passes"]
        )
        self.assertIn(
            "src/hala/parallel/scheduler_assets.py",
            parallel_scheduler_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/accel/task_scheduler.c",
            parallel_scheduler_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-common/src/scheduler_assets.rs",
            parallel_scheduler_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "src/hala/parallel/assets/scheduler_foundation_packet.json",
            parallel_scheduler_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "csrc/tests/test_task_scheduler.c",
            parallel_scheduler_foundation["source_docs"]["validation_surface"],
        )
        self.assertIn(
            "tests/test_parallel_advanced.py",
            parallel_scheduler_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(
            quantum_foundation["packet"],
            "P1-QUANTUM-STATE-FOUNDATION-001",
        )
        self.assertEqual(quantum_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            quantum_foundation["version_semantics"],
            "quantum-state.foundation.v1",
        )
        self.assertEqual(
            quantum_foundation["workspace_entry_id"],
            "workspace.quantum.state_representation.foundation",
        )
        self.assertEqual(len(quantum_foundation["acceptance_cases"]), 4)
        self.assertEqual(len(quantum_foundation["public_examples"]), 2)
        self.assertIn(
            "state_vector_object",
            quantum_foundation["public_capabilities"],
        )
        self.assertIn(
            "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
            quantum_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/quantum/foundation.py",
            quantum_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/quantum/hala_quantum_state.c",
            quantum_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-common/src/quantum_assets.rs",
            quantum_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "tests/test_hala_python.py",
            quantum_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(visualization_2d_foundation["packet"], "P1-VIS2D-FOUNDATION-001")
        self.assertEqual(visualization_2d_foundation["stage"], "foundation_frozen")
        self.assertEqual(
            visualization_2d_foundation["version_tag"],
            "hala.visualization.2d.foundation.v1",
        )
        self.assertEqual(
            visualization_2d_foundation["workspace_entry_id"],
            "workspace_entry.visualization_2d_foundation",
        )
        self.assertIn(
            "visual_regression_gallery_entry",
            visualization_2d_foundation["public_capabilities"],
        )
        self.assertIn(
            "visualization_result_object_pack",
            visualization_2d_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/visualization/_foundation.py",
            visualization_2d_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "src/hala/visualization/assets/visualization_2d_foundation_freeze_manifest.json",
            visualization_2d_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_visualization.py",
            visualization_2d_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(
            physics_finite_volume_foundation["packet"],
            "P1-PHYSICS-FV-FOUNDATION-001",
        )
        self.assertEqual(
            physics_finite_volume_foundation["stage"],
            "foundation_freeze",
        )
        self.assertTrue(physics_finite_volume_foundation["readiness"]["promotion_ready"])
        self.assertEqual(
            physics_finite_volume_foundation["workspace_entry_id"],
            "workspace_entry.control_volume_finite_volume_framework",
        )
        self.assertIn(
            "src/hala/physics/finite_volume.py",
            physics_finite_volume_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/physics/hala_physics_finite_volume.c",
            physics_finite_volume_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-physics/foundation_packet.json",
            physics_finite_volume_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_physics_finite_volume.py",
            physics_finite_volume_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(
            robotics_kinematics_foundation["packet"],
            "P1-ROBOTICS-KINEMATICS-020",
        )
        self.assertEqual(
            robotics_kinematics_foundation["stage"],
            "foundation_freeze",
        )
        self.assertEqual(
            robotics_kinematics_foundation["version_semantics"],
            "hala.robotics.kinematics.foundation.v1",
        )
        self.assertEqual(
            robotics_kinematics_foundation["workspace_entry_id"],
            "workspace_entry.robotics_kinematics_foundation",
        )
        self.assertEqual(len(robotics_kinematics_foundation["formal_objects"]), 4)
        self.assertEqual(len(robotics_kinematics_foundation["acceptance_cases"]), 3)
        self.assertEqual(len(robotics_kinematics_foundation["public_sample_packages"]), 3)
        self.assertEqual(len(robotics_kinematics_foundation["route_contracts"]), 3)
        self.assertIn(
            "kinematics_foundation_packet",
            robotics_kinematics_foundation["public_capabilities"],
        )
        self.assertIn(
            "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
            robotics_kinematics_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/robotics/foundation.py",
            robotics_kinematics_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/legacy/robotics/hala_robotics_kinematics.c",
            robotics_kinematics_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "rsrc/hala-robotics/src/foundation.rs",
            robotics_kinematics_foundation["source_docs"]["rust_surface"],
        )
        self.assertIn(
            "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
            robotics_kinematics_foundation["source_docs"]["asset_surface"],
        )
        self.assertNotIn(
            "rsrc/hala-robotics/templates/robotics_kinematics_planning_control_template.json",
            robotics_kinematics_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_phase1_foundation.py",
            robotics_kinematics_foundation["source_docs"]["validation_surface"],
        )
        self.assertIn(
            "tests/test_hala_python.py",
            robotics_kinematics_foundation["source_docs"]["validation_surface"],
        )
        self.assertIn(
            "tests/test_robotics_kinematics_foundation.py",
            robotics_kinematics_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(
            simulate_blockdiagram_foundation["packet"],
            "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001",
        )
        self.assertEqual(simulate_blockdiagram_foundation["stage"], "foundation_freeze")
        self.assertEqual(
            simulate_blockdiagram_foundation["version_semantics"],
            "hala.simulate.blockdiagram.foundation.v1",
        )
        self.assertTrue(simulate_blockdiagram_foundation["acceptance_evaluation"]["passed"])
        self.assertEqual(
            simulate_blockdiagram_foundation["workspace_entry_id"],
            "workspace_entry.simulate.blockdiagram.foundation",
        )
        self.assertIn(
            "workflow_model_object_modeling_and_system_boundary_confirmation",
            simulate_blockdiagram_foundation["public_capabilities"],
        )
        self.assertIn(
            "src/hala/simulate/foundation.py",
            simulate_blockdiagram_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json",
            simulate_blockdiagram_foundation["source_docs"]["asset_surface"],
        )
        self.assertIn(
            "tests/test_simulate.py",
            simulate_blockdiagram_foundation["source_docs"]["validation_surface"],
        )
        self.assertEqual(symbolic_foundation["packet"], "P1-SYMBOLIC-FOUNDATION-001")
        self.assertEqual(symbolic_foundation["stage"], "foundation_freeze")
        self.assertEqual(symbolic_foundation["surface_packet"]["surface"], "symbolic")
        self.assertIn("formal_expression_object", symbolic_foundation["public_capabilities"])
        self.assertEqual(len(symbolic_foundation["acceptance_samples"]), 3)
        self.assertIn(
            "rsrc/hala-symbolic/foundation_packet.json",
            symbolic_foundation["asset_paths"],
        )
        self.assertIn(
            "src/hala/symbolic/_foundation.py",
            symbolic_foundation["source_docs"]["python_surface"],
        )
        self.assertIn(
            "csrc/symbolic/hala_symbolic_foundation.c",
            symbolic_foundation["source_docs"]["native_surface"],
        )
        self.assertIn(
            "tests/test_symbolic.py",
            symbolic_foundation["source_docs"]["validation_surface"],
        )
        self.assertIn(
            "csrc/tests/test_symbolic_expr.c",
            symbolic_foundation["source_docs"]["validation_surface"],
        )
        self.assertIn("native_backends", manifest)

    def test_native_device_buffer_array_helpers_are_frozen_in_foundation_manifest(self):
        manifest = foundation_manifest()
        descriptor_public = manifest["descriptor_contracts"]["public_objects"]
        container_public = manifest["container_contracts"]["public_objects"]

        self.assertIn("hala.core.create_native_device_buffer_from_array", descriptor_public)
        self.assertIn("hala.core.create_dense_array_from_device_buffer", descriptor_public)
        self.assertIn("hala.core.native_device_buffer_to_array", descriptor_public)
        self.assertIn("hala.core.create_native_device_buffer_from_array", container_public)
        self.assertIn("hala.core.create_dense_array_from_device_buffer", container_public)
        self.assertIn("hala.core.native_device_buffer_to_array", container_public)

    def test_runtime_foundation_packets_load_from_public_package_exports(self):
        from hala.fft import fft_foundation_packet, fft_workspace_entry
        from hala.finance import hala_finance_market_data_foundation_packet
        from hala.fem import hala_fem_foundation_packet, hala_fem_workspace_entry
        from hala.geometry import crs_foundation_packet_record, crs_workspace_entry_record
        from hala.graph import hala_graph_foundation_packet, hala_graph_foundation_workspace_entry
        from hala.image import hala_image_foundation_packet, hala_image_workspace_entry
        from hala.ml import hala_ml_autodiff_foundation_packet, hala_ml_autodiff_workspace_entry
        from hala.notebook import hala_notebook_foundation_packet, hala_notebook_workspace_entry
        from hala.ode import hala_ode_foundation_packet, hala_ode_workspace_entry
        from hala.optim import hala_lp_foundation_packet, hala_lp_workspace_entry
        from hala.physics import finite_volume_foundation_packet, hala_physics_fv_workspace_entry
        from hala.signal import signal_foundation_packet, signal_workspace_entry
        from hala.simulate import (
            hala_blockdiagram_foundation_packet,
            hala_blockdiagram_foundation_workspace_entry,
        )
        from hala.symbolic import hala_symbolic_foundation_packet
        from hala.text import text_foundation_packet, text_foundation_workspace_entry
        from hala.visualization import hala_visualization_2d_foundation_packet

        manifest = foundation_manifest()
        surfaces = (
            ("signal_foundation", signal_foundation_packet, signal_workspace_entry),
            ("fft_foundation", fft_foundation_packet, fft_workspace_entry),
            ("crs_foundation", crs_foundation_packet_record, crs_workspace_entry_record),
            ("ode_foundation", hala_ode_foundation_packet, hala_ode_workspace_entry),
            ("finance_market_data_foundation", hala_finance_market_data_foundation_packet, None),
            ("image_foundation", hala_image_foundation_packet, hala_image_workspace_entry),
            ("ml_autodiff_foundation", hala_ml_autodiff_foundation_packet, hala_ml_autodiff_workspace_entry),
            ("notebook_foundation", hala_notebook_foundation_packet, hala_notebook_workspace_entry),
            ("optim_lp_foundation", hala_lp_foundation_packet, hala_lp_workspace_entry),
            ("text_foundation", text_foundation_packet, text_foundation_workspace_entry),
            ("fem_foundation", hala_fem_foundation_packet, hala_fem_workspace_entry),
            ("graph_foundation", hala_graph_foundation_packet, hala_graph_foundation_workspace_entry),
            (
                "physics_finite_volume_foundation",
                finite_volume_foundation_packet,
                lambda: hala_physics_fv_workspace_entry(public_only=True),
            ),
            (
                "simulate_blockdiagram_foundation",
                hala_blockdiagram_foundation_packet,
                hala_blockdiagram_foundation_workspace_entry,
            ),
            ("visualization_2d_foundation", hala_visualization_2d_foundation_packet, None),
            ("symbolic_foundation", lambda: hala_symbolic_foundation_packet(frozen=True), None),
        )

        for manifest_key, packet_builder, workspace_builder in surfaces:
            with self.subTest(surface=manifest_key):
                packet = packet_builder()
                workspace = workspace_builder() if workspace_builder else None
                self._assert_runtime_foundation_surface(
                    manifest[manifest_key],
                    packet,
                    workspace=workspace,
                )

    def test_container_contracts_gate_codec_boundary_hooks(self):
        container_contracts = foundation_manifest()["container_contracts"]
        source_docs = container_contracts["source_docs"]
        asset_docs = source_docs["asset_contracts"]

        self.assertEqual(
            set(asset_docs),
            {"rust_container_surface", "shape_codec", "layout_codec", "view_codec"},
        )
        for asset_name in asset_docs:
            self.assertTrue(container_contracts["assets"][asset_name])

        container_doc = self._read_relative(source_docs["phase1_container_contracts"])
        self.assertIn(container_contracts["doc_anchor"], container_doc)
        self.assertIn("ShapeCodec", container_doc)
        self.assertIn("LayoutCodec", container_doc)
        self.assertIn("ViewCodec", container_doc)
        self.assertIn("RingQueue", container_doc)
        self.assertIn("StableSlotMap", container_doc)
        self.assertIn("SmallBuffer", container_doc)
        self.assertIn("RingQueue::with_capacity", container_doc)
        self.assertIn("StableSlotMap::new", container_doc)
        self.assertIn("ring_queue.rs", container_doc)
        self.assertIn("slot_map.rs", container_doc)
        self.assertIn("small_buffer.rs", container_doc)

        for group in ("python_surface", "rust_surface", "validation_surface"):
            for relative_path in source_docs[group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        shape_source = self._read_relative(asset_docs["shape_codec"])
        layout_source = self._read_relative(asset_docs["layout_codec"])
        view_source = self._read_relative(asset_docs["view_codec"])
        ring_queue_source = self._read_relative("rsrc/hala_containers/src/ring_queue.rs")
        slot_map_source = self._read_relative("rsrc/hala_containers/src/slot_map.rs")
        small_buffer_source = self._read_relative("rsrc/hala_containers/src/small_buffer.rs")
        cargo_manifest = self._read_relative("rsrc/hala_containers/Cargo.toml")
        codec_validation = self._read_relative("rsrc/hala_containers/tests/codec_contract.rs")
        downstream_validation = self._read_relative("rsrc/hala_containers/tests/downstream_import.rs")
        phase1_validation = self._read_relative("tests/phase1/containers/test_shape_layout.rs")
        self.assertIn("rsrc/hala_containers/src/small_buffer.rs", asset_docs["rust_container_surface"])
        self.assertIn("pub trait ShapeCodec", shape_source)
        self.assertIn("pub trait LayoutCodec", layout_source)
        self.assertIn("pub trait ViewCodec", view_source)
        self.assertIn("pub struct Shape", shape_source)
        self.assertIn("pub struct StridedLayout", layout_source)
        self.assertIn("pub struct ArrayView<'a, T>", view_source)
        self.assertIn("pub struct ArrayViewMut<'a, T>", view_source)
        self.assertIn("pub struct RingQueue", ring_queue_source)
        self.assertIn("pub struct SlotKey", slot_map_source)
        self.assertIn("pub struct StableSlotMap", slot_map_source)
        self.assertIn("pub struct SmallBuffer", small_buffer_source)
        self.assertIn('name = "hala_containers"', cargo_manifest)
        self.assertIn('name = "test_shape_layout"', cargo_manifest)
        self.assertIn("impl ShapeCodec for ContractCodec", codec_validation)
        self.assertIn("impl LayoutCodec for ContractCodec", codec_validation)
        self.assertIn("impl<T: Clone> ViewCodec<T> for ContractCodec", codec_validation)
        self.assertIn("downstream_module_can_import_container_contracts", downstream_validation)
        self.assertIn("SmallBuffer", downstream_validation)
        self.assertIn("compile_only_downstream_import_works", phase1_validation)
        self.assertIn("ring_queue_capacity_and_fifo_wraparound_are_frozen", phase1_validation)
        self.assertIn("stable_slot_map_invalidates_stale_keys_and_reuses_slots", phase1_validation)
        self.assertIn("small_buffer_inline_then_spill_semantics_are_frozen", phase1_validation)

    def test_memory_contracts_track_native_and_python_surfaces(self):
        memory_contracts = foundation_manifest()["memory_contracts"]
        source_docs = memory_contracts["source_docs"]

        self.assertEqual(memory_contracts["packet"], "P1-MEMORY-CONTRACTS-001")
        self.assertEqual(memory_contracts["stage"], "foundation_freeze")
        self.assertEqual(memory_contracts["version_tag"], "hala.core.memory.topic03.v1")
        self.assertEqual(memory_contracts["python_surface"], "hala.core.memory")
        self.assertTrue(memory_contracts["assets"]["allocator_stats"])
        self.assertTrue(memory_contracts["assets"]["pool_snapshot"])
        self.assertTrue(memory_contracts["assets"]["arena_snapshot"])
        self.assertTrue(memory_contracts["assets"]["page_pool"])
        self.assertTrue(memory_contracts["assets"]["object_pool"])
        self.assertTrue(memory_contracts["assets"]["device_lease"])
        self.assertTrue(memory_contracts["assets"]["leak_tracker"])
        self.assertTrue(memory_contracts["assets"]["fragmentation_stats"])
        self.assertTrue(memory_contracts["assets"]["global_snapshot"])

        for group in ("python_surface", "ctypes_surface", "rust_surface", "native_surface", "validation_surface"):
            for relative_path in source_docs[group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        memory_doc = self._read_relative(source_docs["phase1_memory_contracts"])
        memory_source = self._read_relative("src/hala/core/memory.py")
        native_types = self._read_relative("src/hala/backends/_native_types.py")
        clib_source = self._read_relative("src/hala/backends/_clib.py")
        common_lib = self._read_relative("rsrc/hala-common/src/lib.rs")
        common_ffi = self._read_relative("rsrc/hala-common/src/ffi.rs")
        common_memory = self._read_relative("rsrc/hala-common/src/memory.rs")
        memory_header = self._read_relative("csrc/include/hala_memory.h")
        memory_source_native = self._read_relative("csrc/core/hala_memory.c")
        mempool_header = self._read_relative("csrc/include/hala_mempool.h")
        mempool_source = self._read_relative("csrc/core/hala_mempool.c")
        mempool_test = self._read_relative("csrc/tests/test_mempool.c")
        header_surface = self._read_relative("csrc/tests/test_hala_header_surface.c")

        self.assertIn(memory_contracts["doc_anchor"], memory_doc)
        self.assertIn("AllocatorStats", memory_doc)
        self.assertIn("PoolSnapshot", memory_doc)
        self.assertIn("ArenaSnapshot", memory_doc)
        self.assertIn("PagePoolConfig", memory_doc)
        self.assertIn("FragmentationStats", memory_doc)
        self.assertIn("hala_mem_get_stats()", memory_doc)
        self.assertIn("capture_allocator_stats", memory_doc)
        self.assertIn("hala_mempool_capture_global_stats()", memory_doc)
        self.assertIn("capture_global_fragmentation_stats", memory_doc)

        self.assertIn("MEMORY_CONTRACT_PACKET = \"P1-MEMORY-CONTRACTS-001\"", memory_source)
        self.assertIn("AllocatorStats = RuntimeAllocatorStats", memory_source)
        self.assertIn("PoolSnapshot = RuntimePoolSnapshot", memory_source)
        self.assertIn("ArenaSnapshot = RuntimeArenaSnapshot", memory_source)
        self.assertIn("class PagePoolConfig", memory_source)
        self.assertIn("class ObjectPoolConfig", memory_source)
        self.assertIn("class DeviceLease", memory_source)
        self.assertIn("class LeakEntry", memory_source)
        self.assertIn("class FragmentationStats", memory_source)
        self.assertIn("def capture_allocator_stats()", memory_source)
        self.assertIn("def pool_snapshot_from_native(", memory_source)
        self.assertIn("def arena_snapshot_from_native(", memory_source)
        self.assertIn("def pool_snapshot_from_pointer(", memory_source)
        self.assertIn("def arena_snapshot_from_pointer(", memory_source)
        self.assertIn("def reset_allocator_stats()", memory_source)
        self.assertIn("def capture_global_fragmentation_stats()", memory_source)
        self.assertIn("def memory_contract_packet()", memory_source)

        self.assertIn("class HalaMemStats", native_types)
        self.assertIn("class HalaPoolBlock(_ct.Structure):", native_types)
        self.assertIn("class HalaPool(_ct.Structure):", native_types)
        self.assertIn("HalaArena = HalaPool", native_types)
        self.assertIn("class HalaPagePoolConfig", native_types)
        self.assertIn("class HalaObjPoolConfig", native_types)
        self.assertIn("class HalaDeviceLease", native_types)
        self.assertIn("class HalaLeakEntry", native_types)
        self.assertIn("class HalaFragStats", native_types)

        self.assertIn('hala_mem_get_stats', clib_source)
        self.assertIn('hala_mem_reset_stats', clib_source)
        self.assertIn('hala_pool_create', clib_source)
        self.assertIn('hala_arena_create', clib_source)
        self.assertIn('hala_alloc', clib_source)
        self.assertIn('hala_page_pool_config_default', clib_source)
        self.assertIn('hala_obj_pool_create', clib_source)
        self.assertIn('hala_lease_mgr_create', clib_source)
        self.assertIn('hala_leak_tracker_create', clib_source)
        self.assertIn('hala_mempool_capture_global_stats', clib_source)

        self.assertIn("pub struct hala_pool_block_t", common_ffi)
        self.assertIn("pub struct hala_pool_t", common_ffi)
        self.assertIn("pub struct hala_page_pool_config_t", common_ffi)
        self.assertIn("pub struct hala_obj_pool_config_t", common_ffi)
        self.assertIn("pub struct hala_leak_entry_t", common_ffi)
        self.assertIn("pub struct hala_page_pool_t", common_ffi)
        self.assertIn("pub struct hala_obj_pool_t", common_ffi)
        self.assertIn("pub struct hala_lease_mgr_t", common_ffi)
        self.assertIn("pub struct hala_leak_tracker_t", common_ffi)
        self.assertIn("pub fn hala_pool_create(block_size: usize) -> *mut hala_pool_t;", common_ffi)
        self.assertIn("pub fn hala_arena_create(block_size: usize) -> *mut hala_arena_t;", common_ffi)
        self.assertIn("pub fn hala_page_pool_config_default() -> hala_page_pool_config_t;", common_ffi)
        self.assertIn("pub fn hala_page_pool_active_count(pool: *const hala_page_pool_t) -> usize;", common_ffi)
        self.assertIn("pub fn hala_obj_pool_active_count(pool: *const hala_obj_pool_t) -> usize;", common_ffi)
        self.assertIn("pub fn hala_lease_active_count(mgr: *const hala_lease_mgr_t) -> usize;", common_ffi)
        self.assertIn("pub fn hala_leak_tracker_get(", common_ffi)
        self.assertIn("pub struct hala_mem_stats_t", common_ffi)
        self.assertIn("pub fn hala_mem_get_stats()", common_ffi)
        self.assertIn("pub struct AllocatorStats", common_memory)
        self.assertIn("pub struct PoolSnapshot", common_memory)
        self.assertIn("pub struct ArenaSnapshot", common_memory)
        self.assertIn("pub struct PagePoolConfig", common_memory)
        self.assertIn("pub struct ObjectPoolConfig", common_memory)
        self.assertIn("pub struct LeakEntrySnapshot", common_memory)
        self.assertIn("pub fn allocator_stats_from_raw", common_memory)
        self.assertIn("pub fn pool_snapshot_from_raw", common_memory)
        self.assertIn("pub fn arena_snapshot_from_raw", common_memory)
        self.assertIn("pub fn capture_allocator_stats()", common_memory)
        self.assertIn("pub fn page_pool_config_from_raw", common_memory)
        self.assertIn("pub fn object_pool_config_from_raw", common_memory)
        self.assertIn("pub fn leak_entry_snapshot_from_raw", common_memory)
        self.assertIn("pub fn page_pool_default_config()", common_memory)
        self.assertIn("pub use memory::{", common_lib)
        self.assertIn("AllocatorStats", common_lib)
        self.assertIn("PoolSnapshot", common_lib)
        self.assertIn("ArenaSnapshot", common_lib)
        self.assertIn("PagePoolConfig", common_lib)
        self.assertIn("ObjectPoolConfig", common_lib)
        self.assertIn("LeakEntrySnapshot", common_lib)

        self.assertIn("hala_mem_stats_t", memory_header)
        self.assertIn("hala_mem_get_stats", memory_header)
        self.assertIn("hala_mem_reset_stats", memory_header)
        self.assertIn("hala_pool_create", memory_header)
        self.assertIn("hala_arena_create", memory_header)
        self.assertIn("hala_alloc", memory_header)
        self.assertIn("hala_mem_get_stats", memory_source_native)
        self.assertIn("hala_mem_reset_stats", memory_source_native)
        self.assertIn("hala_pool_create", memory_source_native)
        self.assertIn("hala_arena_create", memory_source_native)
        self.assertIn("hala_alloc", memory_source_native)
        self.assertIn("hala_page_pool_config_default", mempool_header)
        self.assertIn("hala_page_pool_config_t", mempool_header)
        self.assertIn("hala_obj_pool_config_t", mempool_header)
        self.assertIn("hala_device_lease_t", mempool_header)
        self.assertIn("hala_leak_entry_t", mempool_header)
        self.assertIn("hala_frag_stats_t", mempool_header)
        self.assertIn("hala_mempool_capture_global_stats", mempool_header)

        self.assertIn("HALA_EXPORT hala_page_pool_t* hala_page_pool_create", mempool_source)
        self.assertIn("HALA_EXPORT hala_obj_pool_t* hala_obj_pool_create", mempool_source)
        self.assertIn("HALA_EXPORT hala_device_lease_t hala_lease_acquire", mempool_source)
        self.assertIn("HALA_EXPORT void hala_leak_tracker_record_alloc", mempool_source)
        self.assertIn("HALA_EXPORT void hala_mempool_capture_global_stats", mempool_source)

        self.assertIn("TEST(page_pool_reuses_pages_and_respects_cache_limit)", mempool_test)
        self.assertIn("TEST(leak_tracker_records_and_clears_entries)", mempool_test)
        self.assertIn("TEST(global_registry_snapshot_tracks_registered_topic03_objects)", mempool_test)
        self.assertIn("hala_mempool_capture_global_stats", header_surface)

    def test_memory_pool_foundation_manifest_tracks_runtime_and_native_freeze_surfaces(self):
        memory_pool = foundation_manifest()["memory_pool_foundation"]
        packet = memory_pool_foundation_packet()

        self._assert_runtime_foundation_surface(memory_pool, packet)

        for group in ("python_surface", "rust_surface", "native_surface", "asset_surface", "validation_surface"):
            for relative_path in memory_pool["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file(), relative_path)

        runtime_doc = self._read_relative(memory_pool["source_docs"]["phase1_memory_pool_contracts"])
        runtime_source = self._read_relative("src/hala/core/runtime.py")
        rust_source = self._read_relative("rsrc/hala_runtime/src/memory.rs")
        rust_validation = self._read_relative("rsrc/hala_runtime/tests/memory_contract.rs")
        packet_asset = self._read_relative("rsrc/hala_runtime/assets/memory_pool_foundation_packet.json")
        workspace_asset = self._read_relative("rsrc/hala_runtime/workspace_entry/memory_pool_workspace_entry.json")

        self.assertIn("Packet: `P1-MEMPOOL-FOUNDATION-001`", runtime_doc)
        self.assertIn("PagePoolConfig", runtime_doc)
        self.assertIn("FragmentationStats", runtime_doc)
        self.assertIn("memory_pool_foundation_packet", runtime_source)
        self.assertIn("class PagePoolConfig", runtime_source)
        self.assertIn("class ObjectPoolStats", runtime_source)
        self.assertIn("class FragmentationStats", runtime_source)
        self.assertIn("pub struct PagePoolConfig", rust_source)
        self.assertIn("pub struct ObjectPoolStats", rust_source)
        self.assertIn("pub struct FragmentationStats", rust_source)
        self.assertIn("fragmentation_stats_aggregate_formal_objects", rust_validation)
        self.assertIn('"packet": "P1-MEMPOOL-FOUNDATION-001"', packet_asset)
        self.assertIn('"entry_id": "workspace_entry.memory_pool_foundation"', workspace_asset)

    def test_foundation_manifest_exposes_direction01_registry_and_priority_contracts(self):
        manifest = foundation_manifest()
        data_directory_database = manifest["data_directory_database"]
        master_application_integration = manifest["master_application_integration"]

        self.assertEqual(data_directory_database["packet"], "P1-DATA-DIRECTORY-DATABASE-001")
        self.assertEqual(data_directory_database["stage"], "first_usable_capability")
        self.assertIn("catalog_records", data_directory_database["formal_objects"])
        self.assertIn(
            "src/hala/core/data_directory_database.py",
            data_directory_database["source_docs"]["python_surface"],
        )
        self.assertEqual(
            data_directory_database["whole_machine_routes"]["catalog_records"],
            "hala://data/catalog/records",
        )
        self.assertEqual(
            master_application_integration["priority_recommendation"]["lane_id"],
            "publish_offline_delivery",
        )
        self.assertIn(
            "ops/scripts/run_phase1_installed_package_smoke.ps1",
            master_application_integration["priority_recommendation"]["target_files"],
        )
        self.assertIn(
            "csrc/include/hala/shell/delivery_registry.h",
            master_application_integration["source_docs"]["delivery_surface"],
        )
        self.assertIn(
            "csrc/include/hala/shell/offline_distribution_registry.h",
            master_application_integration["source_docs"]["delivery_surface"],
        )
        self.assertIn(
            "csrc/include/hala/shell/release_train_registry.h",
            master_application_integration["source_docs"]["delivery_surface"],
        )
        self.assertIn(
            "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json",
            master_application_integration["source_docs"]["delivery_surface"],
        )

    def test_signal_foundation_manifest_tracks_live_sources(self):
        signal_foundation = foundation_manifest()["signal_foundation"]

        for group in ("python_surface", "asset_surface", "validation_surface"):
            for relative_path in signal_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/signal/_foundation.py")
        public_source = self._read_relative("src/hala/signal/__init__.py")
        manifest_asset = self._read_relative("rsrc/hala-signal/foundation_freeze.json")
        workspace_asset = self._read_relative("rsrc/hala-signal/workspace_entry/signal_workspace_entry.json")
        validation_source = self._read_relative("tests/test_signal.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def signal_foundation_packet()", foundation_source)
        self.assertIn("signal_foundation_packet", public_source)
        self.assertIn('"packet": "P1-SIGNAL-FOUNDATION-001"', manifest_asset)
        self.assertIn('"signal_foundation_freeze"', manifest_asset)
        self.assertIn('"entry_id": "workspace_entry.discrete_signal_representation"', workspace_asset)
        self.assertIn('"foundation_freeze_asset": "rsrc/hala-signal/foundation_freeze.json"', workspace_asset)
        self.assertIn("test_signal_foundation_packet_tracks_public_freeze_contract", validation_source)
        self.assertIn("test_signal_foundation_packet_is_public_and_quantified", public_validation_source)

    def test_numeric_float_model_manifest_tracks_live_sources(self):
        float_model = foundation_manifest()["numeric_float_model"]

        for group in (
            "python_surface",
            "native_surface",
            "internal_native_surface",
            "rust_surface",
            "asset_surface",
            "validation_surface",
        ):
            for relative_path in float_model["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/float_model.py")
        native_header = self._read_relative("csrc/include/hala_float_model.h")
        bridge_header = self._read_relative("csrc/numeric/float_model_bridge.h")
        rust_source = self._read_relative("rsrc/hala-numeric/src/float_model.rs")
        native_test = self._read_relative("csrc/numeric/hala_numeric_float_model_test.c")
        validation_source = self._read_relative("tests/numeric/test_native_foundations.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("HALA_FLOAT_MODEL_FOUNDATION_PACKET", python_source)
        self.assertIn("def float_model_foundation_packet()", python_source)
        self.assertIn("def float_model_capability_boundaries()", python_source)
        self.assertIn("def float_model_bridge_plans()", python_source)
        self.assertIn("hala_fp_reference_compare", native_header)
        self.assertIn("hala_fp_native_wide_precision_desc_t", bridge_header)
        self.assertIn("hala_fp_get_native_wide_family_f80", bridge_header)
        self.assertIn("hala_fp_reference_compare_f80_dd", bridge_header)
        self.assertIn("pub struct NativeWidePrecisionDescriptor", rust_source)
        self.assertIn("pub fn native_wide_precision_descriptor", rust_source)
        self.assertIn("round_mode_exception_and_reference_compare_work", native_test)
        self.assertIn("native_wide_descriptor_and_f80_dd_compare_work", native_test)
        self.assertIn(
            "test_float_model_native_support_paths_execute_against_c_library",
            validation_source,
        )
        self.assertIn(
            "test_float_model_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )

    def test_numeric_float_model_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/float_model_foundation_freeze.json": float_model_foundation_asset_document(),
            "rsrc/hala-numeric/packages/float_model_result_object_pack.json": float_model_result_object_pack_document(),
            "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json": float_model_diagnostic_cache_pack_document(),
            "rsrc/hala-numeric/documentation/float_model_foundation_contract.json": float_model_foundation_contract_document(),
            "rsrc/hala-numeric/templates/float_model_workflow_templates.json": float_model_template_bundle_document(),
            "rsrc/hala-numeric/public_samples/float_model_public_samples.json": float_model_public_samples_document(),
            "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json": float_model_reference_compare_batch_validation_document(),
            "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json": float_model_hardware_profile_document(),
            "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json": float_model_bridge_plan_document(),
            "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json": float_model_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json": float_model_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_multiprecision_manifest_tracks_live_sources(self):
        multiprecision_foundation = foundation_manifest()["numeric_multiprecision"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in multiprecision_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/multiprecision_foundation.py")
        native_header = self._read_relative("csrc/include/hala_multiprecision.h")
        rust_source = self._read_relative("rsrc/hala-numeric/src/multiprecision.rs")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_multiprecision_test.c")

        self.assertIn("HALA_MULTIPRECISION_FOUNDATION_PACKET", python_source)
        self.assertIn("def multiprecision_foundation_packet()", python_source)
        self.assertIn("def multiprecision_formal_object_semantics()", python_source)
        self.assertIn("def multiprecision_acceptance_axes()", python_source)
        self.assertIn("def multiprecision_route_contracts()", python_source)
        self.assertIn("def multiprecision_template_assets()", python_source)
        self.assertIn("def multiprecision_project_engineering_package()", python_source)
        self.assertIn("def multiprecision_report_archive()", python_source)
        self.assertIn("hala_mp_session_t", native_header)
        self.assertIn("pub struct Session", rust_source)
        self.assertIn("promotion_ladders_reach_qd_and_arb_when_requested", native_validation)

    def test_numeric_multiprecision_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/multiprecision_foundation_freeze.json": multiprecision_foundation_asset_document(),
            "rsrc/hala-numeric/packages/multiprecision_result_object_pack.json": multiprecision_result_object_pack_document(),
            "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json": multiprecision_project_engineering_package_document(),
            "rsrc/hala-numeric/documentation/multiprecision_foundation_contract.json": multiprecision_foundation_contract_document(),
            "rsrc/hala-numeric/templates/multiprecision_workflow_templates.json": multiprecision_template_bundle_document(),
            "rsrc/hala-numeric/public_samples/multiprecision_public_samples.json": multiprecision_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/multiprecision_workspace_entry.json": multiprecision_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/multiprecision_foundation_freeze_regression.json": multiprecision_acceptance_report_document(),
            "rsrc/hala-numeric/reports/multiprecision_report_archive.json": multiprecision_report_archive_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

        contracts = multiprecision_route_contracts()
        self.assertEqual(len(contracts), 3)
        self.assertEqual(contracts[0].asset_bundle, "project_package.multiprecision_foundation")
        self.assertEqual(contracts[-1].asset_bundle, "report_archive.multiprecision_foundation")

    def test_numeric_rootfind_manifest_tracks_live_sources(self):
        rootfind_foundation = foundation_manifest()["numeric_rootfind"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in rootfind_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/rootfind_foundation.py")
        native_source = self._read_relative("csrc/numeric/rootfind.c")
        rust_source = self._read_relative("rsrc/hala-numeric/src/rootfind.rs")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_rootfind_test.c")

        self.assertIn("HALA_ROOTFIND_FOUNDATION_PACKET", python_source)
        self.assertIn("def rootfind_foundation_packet()", python_source)
        self.assertIn("def rootfind_benchmark_reference_package()", python_source)
        self.assertIn("def rootfind_template_assets()", python_source)
        self.assertIn("hala_rf_bisection", native_source)
        self.assertIn("pub struct Root", rust_source)
        self.assertIn("options_and_bracketing_helpers_work", native_validation)

    def test_numeric_rootfind_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/rootfind_foundation_freeze.json": rootfind_foundation_asset_document(),
            "rsrc/hala-numeric/packages/rootfind_result_object_pack.json": rootfind_result_object_pack_document(),
            "rsrc/hala-numeric/packages/rootfind_benchmark_reference_package.json": rootfind_benchmark_reference_package_document(),
            "rsrc/hala-numeric/templates/rootfind_template_bundle.json": rootfind_template_bundle_document(),
            "rsrc/hala-numeric/documentation/rootfind_foundation_contract.json": rootfind_foundation_contract_document(),
            "rsrc/hala-numeric/public_samples/rootfind_public_samples.json": rootfind_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/rootfind_workspace_entry.json": rootfind_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/rootfind_foundation_freeze_regression.json": rootfind_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_interval_manifest_tracks_live_sources(self):
        interval_foundation = foundation_manifest()["numeric_interval"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in interval_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/interval_foundation.py")
        native_header = self._read_relative("csrc/include/hala_interval.h")
        rust_source = self._read_relative("rsrc/hala-numeric/src/interval.rs")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_interval_test.c")

        self.assertIn("HALA_INTERVAL_FOUNDATION_PACKET", python_source)
        self.assertIn("def interval_foundation_packet()", python_source)
        self.assertIn("hala_iv_assertion_t", native_header)
        self.assertIn("pub struct Assertion", rust_source)
        self.assertIn("interval_newton_contracts_root_bracket", native_validation)

    def test_numeric_interval_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/interval_foundation_freeze.json": interval_foundation_asset_document(),
            "rsrc/hala-numeric/packages/interval_result_object_pack.json": interval_result_object_pack_document(),
            "rsrc/hala-numeric/documentation/interval_foundation_contract.json": interval_foundation_contract_document(),
            "rsrc/hala-numeric/public_samples/interval_public_samples.json": interval_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/interval_workspace_entry.json": interval_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/interval_foundation_freeze_regression.json": interval_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_units_manifest_tracks_live_sources(self):
        units_foundation = foundation_manifest()["numeric_units"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in units_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/units_foundation.py")
        native_header = self._read_relative("csrc/include/hala_units.h")
        rust_source = self._read_relative("rsrc/hala-numeric/src/units.rs")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_units_test.c")

        self.assertIn("HALA_UNITS_FOUNDATION_PACKET", python_source)
        self.assertIn("def units_foundation_packet()", python_source)
        self.assertIn("def units_help_template_bundle()", python_source)
        self.assertIn("def units_offline_distribution_manifest()", python_source)
        self.assertIn("hala_unit_constraint_card_t", native_header)
        self.assertIn("pub struct Unit", rust_source)
        self.assertIn("constraint_cards_capture_policy_and_dimension_rules", native_validation)

    def test_numeric_units_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/units_foundation_freeze.json": units_foundation_asset_document(),
            "rsrc/hala-numeric/packages/units_result_object_pack.json": units_result_object_pack_document(),
            "rsrc/hala-numeric/templates/units_help_template_bundle.json": units_help_template_bundle_document(),
            "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json": units_offline_distribution_manifest_document(),
            "rsrc/hala-numeric/documentation/units_foundation_contract.json": units_foundation_contract_document(),
            "rsrc/hala-numeric/public_samples/units_public_samples.json": units_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/units_workspace_entry.json": units_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/units_foundation_freeze_regression.json": units_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_quadrature_manifest_tracks_live_sources(self):
        quadrature_foundation = foundation_manifest()["numeric_quadrature"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in quadrature_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/quadrature_foundation.py")
        native_header = self._read_relative("csrc/include/hala_quadrature.h")
        rust_source = self._read_relative("rsrc/hala-numeric/src/quadrature.rs")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_quadrature_test.c")

        self.assertIn("HALA_QUADRATURE_FOUNDATION_PACKET", python_source)
        self.assertIn("def quadrature_foundation_packet()", python_source)
        self.assertIn("def quadrature_diagnostic_cache_pack()", python_source)
        self.assertIn("hala_qd_trace_record_t", native_header)
        self.assertIn("pub struct QuadResult", rust_source)
        self.assertIn("frozen_objects_and_trace_evidence_work", native_validation)

    def test_numeric_quadrature_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/quadrature_foundation_freeze.json": quadrature_foundation_asset_document(),
            "rsrc/hala-numeric/packages/quadrature_result_object_pack.json": quadrature_result_object_pack_document(),
            "rsrc/hala-numeric/packages/quadrature_diagnostic_cache_pack.json": quadrature_diagnostic_cache_pack_document(),
            "rsrc/hala-numeric/templates/quadrature_template_bundle.json": quadrature_template_bundle_document(),
            "rsrc/hala-numeric/documentation/quadrature_foundation_contract.json": quadrature_foundation_contract_document(),
            "rsrc/hala-numeric/public_samples/quadrature_public_samples.json": quadrature_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/quadrature_workspace_entry.json": quadrature_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/quadrature_foundation_freeze_regression.json": quadrature_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_diff_manifest_tracks_live_sources(self):
        diff_foundation = foundation_manifest()["numeric_diff"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in diff_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/diff_foundation.py")
        native_header = self._read_relative("csrc/include/hala_diff.h")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_diff_test.c")
        rust_source = self._read_relative("rsrc/hala-numeric/src/diff.rs")

        self.assertIn("HALA_DIFF_FOUNDATION_PACKET", python_source)
        self.assertIn("def diff_foundation_packet()", python_source)
        self.assertIn("hala_df_step_record_t", native_header)
        self.assertIn("adaptive_and_step_selection_return_consistent_metadata", native_validation)
        self.assertIn("pub struct DiffResult", rust_source)

    def test_numeric_diff_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/diff_foundation_freeze.json": diff_foundation_asset_document(),
            "rsrc/hala-numeric/documentation/diff_foundation_contract.json": diff_foundation_contract_document(),
            "rsrc/hala-numeric/packages/diff_result_object_pack.json": diff_result_object_pack_document(),
            "rsrc/hala-numeric/packages/diff_diagnostic_cache_pack.json": diff_diagnostic_cache_pack_document(),
            "rsrc/hala-numeric/templates/diff_template_bundle.json": diff_template_bundle_document(),
            "rsrc/hala-numeric/public_samples/diff_public_samples.json": diff_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/diff_workspace_entry.json": diff_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/diff_foundation_freeze_regression.json": diff_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_series_manifest_tracks_live_sources(self):
        series_foundation = foundation_manifest()["numeric_series"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in series_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/series_foundation.py")
        impl_source = self._read_relative("src/hala/numeric/series_foundation_impl.py")
        native_header = self._read_relative("csrc/include/hala_series.h")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_series_test.c")
        rust_source = self._read_relative("rsrc/hala-numeric/src/series.rs")

        self.assertIn("HALA_SERIES_FOUNDATION_PACKET", python_source)
        self.assertIn("def series_foundation_packet()", python_source)
        self.assertIn("def series_result_object_pack()", impl_source)
        self.assertIn("hala_sr_term_cache_t", native_header)
        self.assertIn("frozen_objects_capture_convergence_evidence", native_validation)
        self.assertIn("pub struct SeriesResult", rust_source)

    def test_numeric_series_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/series_foundation_freeze.json": series_foundation_asset_document(),
            "rsrc/hala-numeric/packages/series_result_object_pack.json": series_result_object_pack_document(),
            "rsrc/hala-numeric/packages/series_project_engineering_package.json": series_project_engineering_package_document(),
            "rsrc/hala-numeric/reports/series_report_archive.json": series_report_archive_document(),
            "rsrc/hala-numeric/scans/series_parameter_scan_snapshot.json": series_parameter_scan_snapshot_document(),
            "rsrc/hala-numeric/templates/series_template_bundle.json": series_template_bundle_document(),
            "rsrc/hala-numeric/documentation/series_foundation_contract.json": series_foundation_contract_document(),
            "rsrc/hala-numeric/public_samples/series_public_samples.json": series_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/series_workspace_entry.json": series_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/series_foundation_freeze_regression.json": series_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_matfunc_manifest_tracks_live_sources(self):
        matfunc_foundation = foundation_manifest()["numeric_matfunc"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in matfunc_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/matfunc_foundation.py")
        linalg_source = self._read_relative("src/hala/linalg/__init__.py")
        native_header = self._read_relative("csrc/include/hala_matfunc.h")
        native_source = self._read_relative("csrc/numeric/matfunc.c")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_matfunc_test.c")
        rust_source = self._read_relative("rsrc/hala-numeric/src/matfunc.rs")

        self.assertIn("HALA_MATFUNC_FOUNDATION_PACKET", python_source)
        self.assertIn("def matfunc_foundation_packet()", python_source)
        self.assertIn("def expm(a, return_result: bool = False):", linalg_source)
        self.assertIn("MatrixFunctionResult", linalg_source)
        self.assertIn("hala_matfunc_req_t", native_header)
        self.assertIn("HALA_EXPORT hala_matfunc_result_t hala_matfunc(", native_source)
        self.assertIn("frozen_objects_capture_operator_error_evidence", native_validation)
        self.assertIn("pub struct MatfuncEvidence", rust_source)

    def test_numeric_matfunc_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/matfunc_foundation_freeze.json": matfunc_foundation_asset_document(),
            "rsrc/hala-numeric/packages/matfunc_project_engineering_package.json": matfunc_project_engineering_package_document(),
            "rsrc/hala-numeric/reports/matfunc_report_archive.json": matfunc_report_archive_document(),
            "rsrc/hala-numeric/scans/matfunc_parameter_scan_snapshot.json": matfunc_parameter_scan_snapshot_document(),
            "rsrc/hala-numeric/packages/matfunc_benchmark_reference_pack.json": matfunc_benchmark_reference_pack_document(),
            "rsrc/hala-numeric/templates/matfunc_help_template_bundle.json": matfunc_help_template_bundle_document(),
            "rsrc/hala-numeric/documentation/matfunc_foundation_contract.json": matfunc_foundation_contract_document(),
            "rsrc/hala-numeric/public_samples/matfunc_public_samples.json": matfunc_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/matfunc_workspace_entry.json": matfunc_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/matfunc_foundation_freeze_regression.json": matfunc_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_random_manifest_tracks_live_sources(self):
        random_foundation = foundation_manifest()["numeric_random"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in random_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/random_foundation.py")
        native_header = self._read_relative("csrc/include/hala_random.h")
        native_validation = self._read_relative("csrc/numeric/hala_numeric_random_test.c")
        rust_source = self._read_relative("rsrc/hala-numeric/src/random.rs")

        self.assertIn("HALA_RANDOM_FOUNDATION_PACKET", python_source)
        self.assertIn("def random_foundation_packet()", python_source)
        self.assertIn("hala_rng_mc_result_t", native_header)
        self.assertIn("monte_carlo_and_quasi_sequences_match_reference_structure", native_validation)
        self.assertIn("pub struct McResult", rust_source)

    def test_numeric_random_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/random_foundation_freeze.json": random_foundation_asset_document(),
            "rsrc/hala-numeric/packages/random_result_object_pack.json": random_result_object_pack_document(),
            "rsrc/hala-numeric/packages/random_project_engineering_package.json": random_project_engineering_package_document(),
            "rsrc/hala-numeric/reports/random_report_archive.json": random_report_archive_document(),
            "rsrc/hala-numeric/templates/random_template_bundle.json": random_template_bundle_document(),
            "rsrc/hala-numeric/documentation/random_foundation_contract.json": random_foundation_contract_document(),
            "rsrc/hala-numeric/public_samples/random_public_samples.json": random_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/random_workspace_entry.json": random_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/random_foundation_freeze_regression.json": random_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_numeric_error_propagation_manifest_tracks_live_sources(self):
        error_propagation = foundation_manifest()["numeric_error_propagation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in error_propagation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/numeric/error_propagation.py")
        native_header = self._read_relative("csrc/include/hala_error_propagation.h")
        native_test = self._read_relative("csrc/numeric/hala_numeric_error_propagation_test.c")

        self.assertIn("HALA_ERROR_PROPAGATION_FOUNDATION_PACKET", python_source)
        self.assertIn("def error_propagation_foundation_packet()", python_source)
        self.assertIn("hala_ep_tracker_get_stability", native_header)
        self.assertIn("tracker_records_cancellation_and_division_risks", native_test)

    def test_numeric_error_propagation_frozen_assets_match_live_builders(self):
        root = Path(__file__).resolve().parents[1]
        asset_documents = {
            "rsrc/hala-numeric/assets/error_propagation_foundation_freeze.json": error_propagation_foundation_asset_document(),
            "rsrc/hala-numeric/documentation/error_propagation_foundation_contract.json": error_propagation_foundation_contract_document(),
            "rsrc/hala-numeric/packages/error_propagation_result_object_pack.json": error_propagation_result_object_pack_document(),
            "rsrc/hala-numeric/packages/error_propagation_diagnostic_cache_pack.json": error_propagation_diagnostic_cache_pack_document(),
            "rsrc/hala-numeric/templates/error_propagation_workflow_templates.json": error_propagation_template_bundle_document(),
            "rsrc/hala-numeric/public_samples/error_propagation_public_samples.json": error_propagation_public_samples_document(),
            "rsrc/hala-numeric/workspace_entry/error_propagation_workspace_entry.json": error_propagation_workspace_entry_document(),
            "rsrc/hala-numeric/acceptance_reports/error_propagation_foundation_freeze_regression.json": error_propagation_acceptance_report_document(),
        }

        for relative_path, expected in asset_documents.items():
            with self.subTest(asset=relative_path):
                actual = json.loads((root / relative_path).read_text(encoding="utf-8"))
                self.assertEqual(actual, expected)

    def test_bio_sequence_foundation_manifest_tracks_live_sources(self):
        bio_sequence_foundation = foundation_manifest()["bio_sequence_foundation"]

        for group in ("python_surface", "asset_surface", "validation_surface"):
            for relative_path in bio_sequence_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/bioinformatics/foundation.py")
        manifest_asset = self._read_relative(
            "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json"
        )
        validation_source = self._read_relative("tests/test_bioinformatics_foundation.py")

        self.assertIn("def bio_sequence_foundation_packet()", python_source)
        self.assertIn('"packet": "P25-BIO-SEQUENCE-FOUNDATION-001"', manifest_asset)
        self.assertIn("bio_sequence_foundation_workspace_entry", validation_source)

    def test_fem_foundation_manifest_tracks_live_sources(self):
        fem_foundation = foundation_manifest()["fem_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in fem_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/fem/foundation.py")
        public_source = self._read_relative("src/hala/fem/__init__.py")
        public_header = self._read_relative("csrc/include/hala_fem.h")
        public_native_header = self._read_relative("csrc/include/hala_fem_variational_freeze.h")
        native_header = self._read_relative("csrc/legacy/fem/hala_fem_variational_freeze.h")
        native_source = self._read_relative("csrc/legacy/fem/hala_fem_variational_freeze.c")
        native_validation_source = self._read_relative("csrc/legacy/fem/test_hala_fem_variational_freeze.c")
        root_build_source = self._read_relative("CMakeLists.txt")
        rust_manifest = self._read_relative("rsrc/hala-fem/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-fem/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-fem/assets/variational_foundation_freeze.json")
        workspace_asset = self._read_relative("rsrc/hala-fem/workspace_entry/variational_workspace_entry.json")
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        validation_source = self._read_relative("tests/test_fem_foundation.py")

        self.assertIn("def hala_fem_foundation_packet()", foundation_source)
        self.assertIn("def hala_fem_foundation_manifest()", foundation_source)
        self.assertIn(
            "def hala_fem_stage_deliverable_asset_descriptor_find(",
            foundation_source,
        )
        self.assertIn("hala_fem_foundation_packet", public_source)
        self.assertIn("hala_fem_stage_deliverable_asset_descriptor_find", public_source)
        self.assertIn("hala_fem_workspace_entry", public_source)
        self.assertIn('name = "hala-fem"', rust_manifest)
        self.assertIn(
            'pub const HALA_FEM_FOUNDATION_PACKET: &str = "P1-FEM-VARIATIONAL-001";',
            rust_source,
        )
        self.assertIn("pub fn hala_fem_workspace_entry_json()", rust_source)
        self.assertIn(
            "pub fn hala_fem_stage_deliverable_asset_descriptor_find(",
            rust_source,
        )
        self.assertIn('#include "hala_fem_variational_freeze.h"', public_header)
        self.assertIn("../legacy/fem/hala_fem_variational_freeze.h", public_native_header)
        self.assertIn("HALA_EXPORT const hala_fem_foundation_packet_t* hala_fem_foundation_packet_get(void);", native_header)
        self.assertIn(
            "hala_fem_stage_deliverable_asset_descriptor_find(const char* deliverable_id);",
            native_header,
        )
        self.assertIn("HALA_FEM_FOUNDATION_VERSION_SEMANTICS", native_source)
        self.assertIn("hala_fem_foundation_packet_get", native_source)
        self.assertIn("hala_fem_stage_deliverable_asset_descriptor_find(", native_source)
        self.assertIn("csrc/legacy/fem/hala_fem_variational_freeze.c", root_build_source)
        self.assertIn("csrc/legacy/fem/test_hala_fem_variational_freeze.c", root_build_source)
        self.assertIn(
            "install(FILES csrc/legacy/fem/hala_fem_variational_freeze.h DESTINATION legacy/fem)",
            root_build_source,
        )
        self.assertIn("TEST(fem_foundation_packet_is_public_and_quantified)", native_validation_source)
        self.assertIn(
            "TEST(fem_stage_deliverables_resolve_back_to_formal_assets)",
            native_validation_source,
        )
        self.assertIn(
            'hala_fem_stage_deliverable_asset_descriptor_find("foundation_function_contracts");',
            native_validation_source,
        )
        self.assertIn(
            "RUN_TEST(fem_stage_deliverables_resolve_back_to_formal_assets);",
            native_validation_source,
        )
        self.assertIn('"packet": "P1-FEM-VARIATIONAL-001"', manifest_asset)
        self.assertIn('"version_semantics": "hala.fem.variational.foundation.v1"', manifest_asset)
        self.assertIn('"entry_id": "workspace_entry.weak_form_variational_framework"', workspace_asset)
        self.assertIn("test_fem_foundation_packet_is_public_and_quantified", public_validation_source)
        self.assertIn("test_fem_foundation_packet_and_workspace_are_consistent", validation_source)

    def test_dense_linalg_foundation_manifest_tracks_live_sources(self):
        dense_linalg_foundation = foundation_manifest()["dense_linalg_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in dense_linalg_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/linalg/foundation.py")
        native_header = self._read_relative("csrc/include/hala_linalg_foundation.h")
        native_source = self._read_relative("csrc/linalg/foundation.cpp")
        rust_manifest = self._read_relative("rsrc/hala-linalg/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-linalg/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json")
        validation_source = self._read_relative("tests/test_linalg_api.py")

        self.assertIn("def dense_linalg_foundation_packet()", python_source)
        self.assertIn("#define HALA_LINALG_FOUNDATION_TAG_CAPACITY 48", native_header)
        self.assertIn("hala_linalg_workspace_budget_bytes", native_source)
        self.assertIn('name = "hala-linalg"', rust_manifest)
        self.assertIn("pub fn hala_dense_linalg_foundation_contracts()", rust_source)
        self.assertIn("pub fn hala_dense_linalg_workspace_entry()", rust_source)
        self.assertIn('"packet": "P1-LINALG-FOUNDATION-001"', manifest_asset)
        self.assertIn("test_dense_linalg_foundation_packet_tracks_frozen_contract_surface", validation_source)

    def test_fft_foundation_manifest_tracks_live_sources(self):
        fft_foundation = foundation_manifest()["fft_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in fft_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/fft/foundation.py")
        public_source = self._read_relative("src/hala/fft/__init__.py")
        native_header = self._read_relative("csrc/include/hala_fft.h")
        native_source = self._read_relative("csrc/fft/cooley_tukey.cpp")
        rust_manifest = self._read_relative("rsrc/hala-numeric/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-numeric/src/lib.rs")
        rust_py_source = self._read_relative("rsrc/hala-py/src/py_numeric.rs")
        packet_asset = self._read_relative("src/hala/fft/assets/fft_foundation_packet.json")
        workspace_asset = self._read_relative("src/hala/fft/assets/fft_workspace_entry.json")
        module_validation_source = self._read_relative("tests/test_fft.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        native_validation_source = self._read_relative("csrc/tests/test_fft.cpp")

        self.assertIn("def fft_foundation_packet()", foundation_source)
        self.assertIn("fft_foundation_packet", public_source)
        self.assertIn("fft_surface_packet", public_source)
        self.assertIn("HALA_EXPORT hala_array_t* hala_fft(const hala_array_t* x);", native_header)
        self.assertIn("HALA_EXPORT hala_array_t* hala_fft(const hala_array_t* x)", native_source)
        self.assertIn('name = "hala-numeric"', rust_manifest)
        self.assertIn("pub fn fft(", rust_source)
        self.assertIn("fn fft(x_re: Vec<f64>, x_im: Vec<f64>)", rust_py_source)
        self.assertIn('"packet": "P1-FFT-FOUNDATION-001"', packet_asset)
        self.assertIn('"entry_id": "workspace_entry.fft.signal_analysis"', workspace_asset)
        self.assertIn("test_fft_public_foundation_packet_is_importable", module_validation_source)
        self.assertIn("test_fft_foundation_packet_is_public_and_quantified", public_validation_source)
        self.assertIn("TEST(fft_ifft_roundtrip)", native_validation_source)

    def test_geometry_foundation_manifest_tracks_live_sources(self):
        geometry_foundation = foundation_manifest()["geometry_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in geometry_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/geometry/foundation.py")
        public_source = self._read_relative("src/hala/geometry/__init__.py")
        native_header = self._read_relative("csrc/include/hala_algorithms.h")
        native_domain_source = self._read_relative("csrc/legacy/hala_domains.c")
        native_geometry_source = self._read_relative("csrc/legacy/hala_geometry.c")
        rust_manifest = self._read_relative("rsrc/hala-geometry/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-geometry/src/lib.rs")
        rust_py_source = self._read_relative("rsrc/hala-py/src/py_geometry.rs")
        packet_asset = self._read_relative("src/hala/geometry/assets/geometry_foundation_packet.json")
        workspace_asset = self._read_relative("src/hala/geometry/assets/geometry_workspace_entry.json")
        module_validation_source = self._read_relative("tests/test_geometry.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def geometry_foundation_packet()", foundation_source)
        self.assertIn("geometry_foundation_packet", public_source)
        self.assertIn("def foundation_manifest()", public_source)
        self.assertIn(
            "void hala_geom_convex_hull(const double* px, const double* py, int n, int* hull_indices, int* hull_size);",
            native_header,
        )
        self.assertIn("void hala_geom_convex_hull(", native_domain_source)
        self.assertIn("int hg_intersect_line2(", native_geometry_source)
        self.assertIn('name = "hala-geometry"', rust_manifest)
        self.assertIn("pub fn convex_hull(", rust_source)
        self.assertIn("fn convex_hull(points: Vec<(f64, f64)>)", rust_py_source)
        self.assertIn('"packet": "P1-GEOMETRY-FOUNDATION-001"', packet_asset)
        self.assertIn('"entry_id": "workspace_entry.geometry.computational_geometry"', workspace_asset)
        self.assertIn("test_geometry_foundation_packet_tracks_public_surface_and_assets", module_validation_source)
        self.assertIn("test_geometry_foundation_packet_is_public_and_quantified", public_validation_source)

    def test_crs_foundation_manifest_tracks_live_sources(self):
        crs_foundation = foundation_manifest()["crs_foundation"]

        for group in ("python_surface", "native_surface", "asset_surface", "validation_surface"):
            for relative_path in crs_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/geometry/crs_foundation.py")
        public_source = self._read_relative("src/hala/geometry/__init__.py")
        native_header = self._read_relative("csrc/legacy/gis/hala_gis_crs.h")
        native_source = self._read_relative("csrc/legacy/gis/hala_gis_crs.c")
        packet_asset = self._read_relative("src/hala/geometry/assets/crs_foundation_packet.json")
        workspace_asset = self._read_relative("src/hala/geometry/assets/crs_workspace_entry.json")
        module_validation_source = self._read_relative("tests/test_geometry.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        native_validation_source = self._read_relative("csrc/legacy/gis/test_hala_gis_crs.c")

        self.assertIn(
            "def crs_foundation_packet_record() -> CrsFoundationPacket:",
            foundation_source,
        )
        self.assertIn(
            "def crs_workspace_entry_record() -> CrsWorkspaceEntry:",
            foundation_source,
        )
        self.assertIn("crs_foundation_packet_record", public_source)
        self.assertIn("crs_workspace_entry_record", public_source)
        self.assertIn('#define HALA_GIS_CRS_PACKET_ID "P1-GIS-CRS-FOUNDATION-001"', native_header)
        self.assertIn("hala_gis_crs_foundation_packet(void)", native_header)
        self.assertIn("s_task_sheet_temporal_contract_aligned", native_source)
        self.assertIn('"packet": "P1-GIS-CRS-FOUNDATION-001"', packet_asset)
        self.assertIn(
            '"entry_id": "workspace_entry.geometry.coordinate_reference_system"',
            workspace_asset,
        )
        self.assertIn("test_crs_foundation_packet_tracks_public_surface_and_assets", module_validation_source)
        self.assertIn("test_crs_foundation_packet_is_public_and_quantified", public_validation_source)
        self.assertIn("TEST(foundation_packet_counts_align)", native_validation_source)

    def test_ode_foundation_manifest_tracks_live_sources(self):
        ode_foundation = foundation_manifest()["ode_foundation"]

        for group in ("python_surface", "native_surface", "asset_surface", "validation_surface"):
            for relative_path in ode_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/ode/_foundation.py")
        public_source = self._read_relative("src/hala/ode/__init__.py")
        asset_module = self._read_relative("src/hala/ode/assets.py")
        native_header = self._read_relative("csrc/include/hala_ode_system.h")
        native_core_source = self._read_relative("csrc/ode/ode_system.c")
        native_companion_source = self._read_relative("csrc/numeric/hala_ode_foundation.c")
        native_validation_source = self._read_relative("csrc/numeric/hala_numeric_ode_foundation_test.c")
        foundation_asset = self._read_relative("rsrc/hala-ode/foundation_packet.json")
        workspace_asset = self._read_relative("rsrc/hala-ode/workspace_entry.json")
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        integrate_validation_source = self._read_relative("tests/test_integrate.py")

        self.assertIn("def hala_ode_foundation_packet()", foundation_source)
        self.assertIn("hala_ode_foundation_packet", public_source)
        self.assertIn('ODE_FOUNDATION_PACKET = hala_ode_asset("foundation_packet")', asset_module)
        self.assertIn("HALA_EXPORT const hala_ode_stepper_asset_t* hala_ode_stepper_asset_for_solver(", native_header)
        self.assertIn(
            'static const char HALA_ODE_FOUNDATION_VERSION_TAG[] = "hala.ode.foundation.v1";',
            native_core_source,
        )
        self.assertIn("hala_ode_event_hook_init", native_companion_source)
        self.assertIn("TEST(stepper_assets_cover_core_solvers)", native_validation_source)
        self.assertIn('"packet": "P1-ODE-FOUNDATION-001"', foundation_asset)
        self.assertIn('"entry_id": "workspace_entry.ode_ivp"', workspace_asset)
        self.assertIn("test_ode_foundation_packet_is_public_and_quantified", public_validation_source)
        self.assertIn("test_odeint_decay", integrate_validation_source)

    def test_stats_foundation_manifest_tracks_live_sources(self):
        stats_foundation = foundation_manifest()["stats_foundation"]

        for group in ("python_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in stats_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/stats/_foundation.py")
        public_source = self._read_relative("src/hala/stats/__init__.py")
        rust_source = self._read_relative("rsrc/hala-stats/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-stats/assets/stats_foundation_freeze.json")
        checklist_asset = self._read_relative(
            "rsrc/hala-stats/documentation/stats_foundation_stage_checklist.json"
        )
        workspace_asset = self._read_relative("rsrc/hala-stats/workspace_entry/stats_workspace_entry.json")
        validation_source = self._read_relative("tests/test_stats.py")

        self.assertIn("def hala_stats_foundation_packet()", foundation_source)
        self.assertIn("hala_stats_foundation_packet", public_source)
        self.assertIn("pub fn hala_stats_frozen_asset_registry()", rust_source)
        self.assertIn("pub fn hala_stats_frozen_asset(asset_path: &str)", rust_source)
        self.assertIn("pub fn hala_stats_internal_frozen_asset_registry()", rust_source)
        self.assertIn("pub fn hala_stats_internal_frozen_asset(asset_path: &str)", rust_source)
        self.assertIn('"packet": "P1-STATS-DIRECTION07-FOUNDATION-001"', manifest_asset)
        self.assertIn('"entry_id": "workspace_entry.stats_descriptive_robust"', workspace_asset)
        self.assertNotIn("internal_weighted_summary_benchmark_v1", manifest_asset)
        self.assertNotIn("internal_weighted_summary_benchmark_v1", checklist_asset)
        self.assertNotIn("internal_weighted_summary_benchmark_v1", workspace_asset)
        self.assertNotIn("hardware_promotion_evaluation.json", manifest_asset)
        self.assertNotIn("hardware_promotion_evaluation.json", checklist_asset)
        self.assertNotIn("hardware_promotion_evaluation.json", workspace_asset)
        self.assertIn("class TestDescriptive", validation_source)

    def test_stats_acceptance_suite_prefers_frozen_asset_report(self):
        import hala.stats._foundation as stats_foundation

        stats_foundation.hala_stats_acceptance_suite.cache_clear()
        try:
            with mock.patch.object(
                stats_foundation,
                "hala_stats_result_object_package",
                side_effect=AssertionError("acceptance suite should use the frozen asset report"),
            ):
                full_report = stats_foundation.hala_stats_acceptance_suite()
                public_report = stats_foundation.hala_stats_acceptance_suite(public_only=True)

            self.assertTrue(full_report.functionality_pass)
            self.assertTrue(full_report.numerical_stability_pass)
            self.assertTrue(full_report.performance_pass)
            self.assertEqual(
                full_report.sample_ids,
                (
                    "descriptive_teaching_case_v1",
                    "distribution_family_replication_case_v1",
                    "internal_weighted_summary_benchmark_v1",
                ),
            )
            self.assertEqual(
                public_report.sample_ids,
                (
                    "descriptive_teaching_case_v1",
                    "distribution_family_replication_case_v1",
                ),
            )
        finally:
            stats_foundation.hala_stats_acceptance_suite.cache_clear()

    def test_finance_market_data_foundation_manifest_tracks_live_sources(self):
        finance_market_data_foundation = foundation_manifest()["finance_market_data_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in finance_market_data_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        python_source = self._read_relative("src/hala/finance/market_data.py")
        public_source = self._read_relative("src/hala/finance/__init__.py")
        public_header = self._read_relative("csrc/include/hala_finance.h")
        public_market_data_header = self._read_relative("csrc/include/hala_finance_market_data.h")
        native_header = self._read_relative("csrc/legacy/finance/hala_finance_market_data.h")
        native_source = self._read_relative("csrc/legacy/finance/hala_finance_market_data.c")
        native_validation_source = self._read_relative("csrc/legacy/finance/test_hala_finance_market_data.c")
        root_build_source = self._read_relative("CMakeLists.txt")
        rust_manifest = self._read_relative("rsrc/hala-finance/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-finance/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-finance/assets/market_data_foundation_freeze.json")
        validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def hala_finance_market_data_foundation_packet()", python_source)
        self.assertIn("hala_finance_market_data_foundation_packet", public_source)
        self.assertIn('#include "hala_finance_market_data.h"', public_header)
        self.assertIn("../legacy/finance/hala_finance_market_data.h", public_market_data_header)
        self.assertIn(
            "typedef struct hala_finance_market_data_foundation_packet {",
            native_header,
        )
        self.assertIn(
            '#define HALA_FINANCE_MARKET_DATA_PACKET_ID_VALUE "P1-FIN-MARKET-DATA-001"',
            native_source,
        )
        self.assertIn("csrc/legacy/finance/hala_finance_market_data.c", root_build_source)
        self.assertIn("csrc/legacy/finance/test_hala_finance_market_data.c", root_build_source)
        self.assertIn("TEST(finance_market_data_foundation_packet_is_public_and_quantified)", native_validation_source)
        self.assertIn('name = "hala-finance"', rust_manifest)
        self.assertIn("pub fn finance_market_data_foundation_contracts()", rust_source)
        self.assertIn(
            "pub fn finance_market_data_catalog_entries_for_workflow(",
            rust_source,
        )
        self.assertIn('"packet": "P1-FIN-MARKET-DATA-001"', manifest_asset)
        self.assertIn(
            '"version_semantics": "hala.finance.market_data.foundation.v1"',
            manifest_asset,
        )
        self.assertIn(
            "test_finance_market_data_foundation_packet_is_public_and_quantified",
            validation_source,
        )

    def test_image_foundation_manifest_tracks_live_sources(self):
        image_foundation = foundation_manifest()["image_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in image_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/image/foundation.py")
        public_source = self._read_relative("src/hala/image/__init__.py")
        native_header = self._read_relative("csrc/include/hala_image.h")
        native_io_header = self._read_relative("csrc/include/hala_image_io.h")
        native_source = self._read_relative("csrc/image/pixel.c")
        rust_manifest = self._read_relative("rsrc/hala-image/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-image/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-image/foundation_packet.json")
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        module_validation_source = self._read_relative("tests/test_image_advanced.py")

        self.assertIn("def hala_image_foundation_packet()", foundation_source)
        self.assertIn("hala_image_foundation_packet", public_source)
        self.assertIn("image_foundation_manifest", public_source)
        self.assertIn("HALA_EXPORT hala_array_t* hala_gaussian_blur", native_header)
        self.assertIn("HALA_EXPORT hala_image_obj_t* hala_image_read(", native_io_header)
        self.assertIn("Color Space Information Table", native_source)
        self.assertIn('name = "hala-image"', rust_manifest)
        self.assertIn("pub struct ImageFoundationPacket", rust_source)
        self.assertIn('"packet_id": "P1-IMAGE-PIXEL-COLORSPACE-001"', manifest_asset)
        self.assertIn('"version_tag": "hala.image.pixel_colorspace.foundation.v1"', manifest_asset)
        self.assertIn("test_image_foundation_packet_is_public_and_quantified", public_validation_source)
        self.assertIn("class TestVideoProcessor", module_validation_source)

    def test_ml_autodiff_foundation_manifest_tracks_live_sources(self):
        ml_autodiff_foundation = foundation_manifest()["ml_autodiff_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in ml_autodiff_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/ml/autodiff.py")
        public_source = self._read_relative("src/hala/ml/__init__.py")
        native_header = self._read_relative("csrc/ml/hala_ml.h")
        native_source = self._read_relative("csrc/ml/hala_ml.c")
        rust_manifest = self._read_relative("rsrc/hala-ml/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-ml/src/lib.rs")
        foundation_asset = self._read_relative("rsrc/hala-ml/foundation_packet.json")
        workspace_asset = self._read_relative("rsrc/hala-ml/workspace_entry.json")
        validation_source = self._read_relative("tests/test_ml_autodiff_foundation.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn(
            "def hala_ml_autodiff_foundation_packet(*, frozen: bool = False) -> AutodiffFoundationPacket:",
            foundation_source,
        )
        self.assertIn("hala_ml_autodiff_foundation_packet", public_source)
        self.assertIn("hala_ml_autodiff_workspace_entry", public_source)
        self.assertIn(
            "HALA_EXPORT const hala_ml_autodiff_foundation_packet_t* hala_ml_autodiff_foundation_packet(void);",
            native_header,
        )
        self.assertIn(
            "static const hala_ml_autodiff_foundation_packet_t s_ml_autodiff_foundation_packet = {",
            native_source,
        )
        self.assertIn('name = "hala-ml"', rust_manifest)
        self.assertIn(
            "pub fn hala_ml_autodiff_foundation_packet() -> HalaMlAutodiffFoundationPacket {",
            rust_source,
        )
        self.assertIn('"packet": "P1-ML-AUTODIFF-FOUNDATION-001"', foundation_asset)
        self.assertIn('"entry_id": "hala.ml.autodiff.workspace_entry"', workspace_asset)
        self.assertIn(
            "test_ml_autodiff_foundation_packet_and_workspace_are_consistent",
            validation_source,
        )
        self.assertIn(
            "test_ml_autodiff_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )

    def test_optim_lp_foundation_manifest_tracks_live_sources(self):
        optim_lp_foundation = foundation_manifest()["optim_lp_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in optim_lp_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/optim/lp_packet.py")
        public_source = self._read_relative("src/hala/optim/__init__.py")
        native_header = self._read_relative("csrc/include/hala_lp.h")
        native_source = self._read_relative("csrc/optim/lp_freeze_impl.c")
        rust_manifest = self._read_relative("rsrc/hala-optim/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-optim/src/lib.rs")
        foundation_asset = self._read_relative("rsrc/hala-optim/assets/lp.freeze.v1/foundation_packet.json")
        workspace_asset = self._read_relative("rsrc/hala-optim/assets/lp.freeze.v1/workspace_entry.json")
        validation_source = self._read_relative("tests/test_optimize.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def hala_lp_foundation_packet() -> HalaLpFoundationPacket:", foundation_source)
        self.assertIn("hala_lp_foundation_packet", public_source)
        self.assertIn("hala_lp_foundation_bundle", public_source)
        self.assertIn("hala_lp_workspace_entry", public_source)
        self.assertIn("hala_lp_model_t", native_header)
        self.assertIn("Foundation-stage LP entrypoints and asset transport", native_source)
        self.assertIn('name = "hala-optim"', rust_manifest)
        self.assertIn(
            "pub fn hala_optim_lp_frozen_asset(name: &str) -> Option<&'static str> {",
            rust_source,
        )
        self.assertIn('"packet": "P1-LP-001"', foundation_asset)
        self.assertIn('"entry_id": "workspace_entry.lp.foundation"', workspace_asset)
        self.assertIn("test_lp_foundation_packet_and_workspace_are_consistent", validation_source)
        self.assertIn(
            "test_optim_lp_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )

    def test_classic_control_foundation_manifest_tracks_live_sources(self):
        classic_control_foundation = foundation_manifest()["classic_control_foundation"]

        for group in ("python_surface", "native_surface", "asset_surface", "validation_surface"):
            for relative_path in classic_control_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/control/foundation.py")
        public_source = self._read_relative("src/hala/control/__init__.py")
        native_header = self._read_relative("csrc/legacy/control/hala_control_classic_freeze.h")
        native_source = self._read_relative("csrc/legacy/control/hala_control_classic_freeze.c")
        manifest_asset = self._read_relative("rsrc/hala-control/assets/classic_control_foundation_freeze.json")
        validation_source = self._read_relative("tests/test_control.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def classic_control_foundation_packet()", foundation_source)
        self.assertIn("classic_control_foundation_packet", public_source)
        self.assertIn(
            "HALA_EXPORT void hala_control_classic_workspace_entry_reset(",
            native_header,
        )
        self.assertIn("HALA_CONTROL_CLASSIC_DEFAULT_PROFILE_NAME", native_source)
        self.assertIn('"packet": "P15-CLASSIC-CONTROL-FOUNDATION-001"', manifest_asset)
        self.assertIn(
            '"workspace_entry_id": "workspace_entry.classic_control_foundation"',
            manifest_asset,
        )
        self.assertIn("TestClassicControlFoundation", validation_source)
        self.assertIn(
            "test_classic_control_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )

    def test_classic_control_foundation_falls_back_to_frozen_public_samples(self):
        import hala.control.foundation as control_foundation

        with mock.patch.object(
            control_foundation,
            "_builder",
            side_effect=FileNotFoundError("classic_control_teaching_template.json"),
        ):
            packet = control_foundation.classic_control_foundation_packet()

        self.assertTrue(packet.acceptance_evaluation.passed)
        self.assertEqual(
            packet.acceptance_evaluation.metrics["frozen_sample_reproducibility_ratio"],
            1.0,
        )
        self.assertTrue(
            any(
                diag.code == "HALA_CONTROL_ACCEPTANCE_BUILDER_FALLBACK"
                for diag in packet.acceptance_evaluation.diagnostics
            )
        )

    def test_text_foundation_manifest_tracks_live_sources(self):
        text_foundation = foundation_manifest()["text_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in text_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/text/foundation.py")
        public_source = self._read_relative("src/hala/text/__init__.py")
        native_header = self._read_relative("csrc/legacy/text/hala_text_intake.h")
        native_source = self._read_relative("csrc/legacy/text/hala_text_intake.c")
        rust_manifest = self._read_relative("rsrc/hala-text/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-text/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-text/assets/text_foundation_freeze.json")
        lexical_trace_asset = self._read_relative("rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl")
        validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def text_foundation_packet()", foundation_source)
        self.assertIn("hala_text_foundation_packet", public_source)
        self.assertIn("int hala_text_detect_encoding(", native_header)
        self.assertIn(
            '"packet": "P1-TEXT-FOUNDATION-001"',
            manifest_asset,
        )
        self.assertIn(
            '"version_semantics": "text.foundation.v1"',
            manifest_asset,
        )
        self.assertIn(
            "int hala_text_scan_document_file(",
            native_source,
        )
        self.assertIn('name = "hala-text"', rust_manifest)
        self.assertIn("pub fn hala_text_foundation_packet() -> HalaTextFoundationPacket", rust_source)
        self.assertIn('"trace_id":"corpus.research.review.v1.lexical_trace"', lexical_trace_asset)
        self.assertIn("test_text_foundation_packet_is_public_and_quantified", validation_source)

    def test_quantum_foundation_manifest_tracks_live_sources(self):
        from hala.quantum import hala_quantum_foundation_packet, hala_quantum_workspace_entry

        quantum_foundation = foundation_manifest()["quantum_foundation"]
        packet = hala_quantum_foundation_packet()
        workspace = hala_quantum_workspace_entry()

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in quantum_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/quantum/foundation.py")
        public_source = self._read_relative("src/hala/quantum/__init__.py")
        native_header = self._read_relative("csrc/legacy/quantum/hala_quantum_state.h")
        native_source = self._read_relative("csrc/legacy/quantum/hala_quantum_state.c")
        rust_source = self._read_relative("rsrc/hala-common/src/quantum_assets.rs")
        manifest_asset = self._read_relative("src/hala/quantum/assets/quantum_foundation_freeze_manifest.json")
        public_examples_asset = self._read_relative("src/hala/quantum/assets/quantum_public_examples.json")
        validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertEqual(quantum_foundation["packet"], packet.packet)
        self.assertEqual(quantum_foundation["stage"], packet.stage)
        self.assertEqual(quantum_foundation["version_semantics"], packet.version_semantics)
        self.assertEqual(quantum_foundation["workspace_entry_id"], workspace.entry_id)
        self.assertEqual(len(quantum_foundation["acceptance_cases"]), len(packet.acceptance_cases))
        self.assertEqual(len(quantum_foundation["public_examples"]), len(packet.public_examples))
        self.assertIn("def hala_quantum_foundation_packet()", foundation_source)
        self.assertIn("hala_quantum_workspace_entry", public_source)
        self.assertIn(
            '#define HALA_QUANTUM_FOUNDATION_PACKET_ID "P1-QUANTUM-STATE-FOUNDATION-001"',
            native_header,
        )
        self.assertIn("HALA_QUANTUM_FOUNDATION_VERSION_TAG", native_source)
        self.assertIn(
            'pub const HALA_QUANTUM_FOUNDATION_PACKET_ID: &str = "P1-QUANTUM-STATE-FOUNDATION-001";',
            rust_source,
        )
        self.assertIn('"packet": "P1-QUANTUM-STATE-FOUNDATION-001"', manifest_asset)
        self.assertIn('"state_vector_object"', manifest_asset)
        self.assertIn('"example_id": "example.teaching.bell"', public_examples_asset)
        self.assertIn("test_quantum_foundation_packet_is_public_and_quantified", validation_source)

    def test_circuit_foundation_manifest_tracks_live_sources(self):
        from hala.circuit import hala_circuit_foundation_packet, hala_circuit_workspace_entry

        circuit_foundation = foundation_manifest()["circuit_foundation"]
        packet = hala_circuit_foundation_packet()
        workspace = hala_circuit_workspace_entry()

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in circuit_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/circuit/foundation.py")
        public_source = self._read_relative("src/hala/circuit/__init__.py")
        native_header = self._read_relative("csrc/legacy/circuit/hala_circuit_schematic.h")
        native_source = self._read_relative("csrc/legacy/circuit/hala_circuit_schematic.c")
        rust_source = self._read_relative("rsrc/hala-circuit/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json")
        workspace_asset = self._read_relative("rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json")
        validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertEqual(circuit_foundation["packet"], packet.packet)
        self.assertEqual(circuit_foundation["stage"], packet.stage.value)
        self.assertEqual(circuit_foundation["version_tag"], packet.version_tag)
        self.assertEqual(circuit_foundation["workspace_entry_id"], workspace.entry_id)
        self.assertTrue(circuit_foundation["acceptance_evaluation"]["passed"])
        self.assertEqual(len(circuit_foundation["formal_objects"]), len(packet.formal_objects))
        self.assertEqual(len(circuit_foundation["acceptance_cases"]), len(packet.acceptance_cases))
        self.assertIn("def hala_circuit_foundation_packet()", foundation_source)
        self.assertIn("hala_circuit_workspace_entry", public_source)
        self.assertIn(
            "HALA_EXPORT hala_status_t hala_circuit_workspace_entry_build(",
            native_header,
        )
        self.assertIn(
            'hala_circuit_copy_text(manifest->packet_id, sizeof(manifest->packet_id), "P1-CIRCUIT-SCHEMATIC-001");',
            native_source,
        )
        self.assertIn(
            "pub fn hala_circuit_foundation_asset_text(asset_id: &str) -> Option<&'static str> {",
            rust_source,
        )
        self.assertIn('"packet": "P1-CIRCUIT-SCHEMATIC-001"', manifest_asset)
        self.assertIn(
            '"entry_id": "workspace_entry.circuit_schematic_modeling_foundation"',
            workspace_asset,
        )
        self.assertIn("test_circuit_foundation_packet_is_public_and_quantified", validation_source)

    def test_robotics_kinematics_foundation_manifest_tracks_live_sources(self):
        from hala.robotics import (
            hala_robotics_kinematics_foundation_packet,
            hala_robotics_kinematics_foundation_workspace_entry,
        )

        dynamics_template_path = (
            "rsrc/hala-robotics/templates/"
            "robotics_kinematics_dynamics_replay_template.json"
        )
        legacy_template_path = (
            "rsrc/hala-robotics/templates/"
            "robotics_kinematics_planning_control_template.json"
        )
        robotics_kinematics_foundation = foundation_manifest()["robotics_kinematics_foundation"]
        packet = hala_robotics_kinematics_foundation_packet()
        workspace = hala_robotics_kinematics_foundation_workspace_entry()

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in robotics_kinematics_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/robotics/foundation.py")
        public_source = self._read_relative("src/hala/robotics/__init__.py")
        native_header = self._read_relative("csrc/legacy/robotics/hala_robotics_kinematics.h")
        native_source = self._read_relative("csrc/legacy/robotics/hala_robotics_kinematics.c")
        rust_source = self._read_relative("rsrc/hala-robotics/src/foundation.rs")
        manifest_asset = self._read_relative("rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json")
        workspace_asset = self._read_relative("rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json")
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        robotics_validation_source = self._read_relative("tests/test_robotics_kinematics_foundation.py")

        self.assertEqual(robotics_kinematics_foundation["packet"], packet.packet)
        self.assertEqual(robotics_kinematics_foundation["stage"], packet.stage.value)
        self.assertEqual(
            robotics_kinematics_foundation["version_semantics"],
            packet.version_semantics,
        )
        self.assertEqual(robotics_kinematics_foundation["workspace_entry_id"], workspace.entry_id)
        self.assertEqual(
            len(robotics_kinematics_foundation["route_contracts"]),
            len(packet.route_contracts),
        )
        self.assertEqual(
            len(robotics_kinematics_foundation["public_sample_packages"]),
            len(workspace.public_sample_packages),
        )
        self.assertIn(
            dynamics_template_path,
            robotics_kinematics_foundation["source_docs"]["asset_surface"],
        )
        self.assertNotIn(
            legacy_template_path,
            robotics_kinematics_foundation["source_docs"]["asset_surface"],
        )
        self.assertEqual(workspace.template_assets[-1].asset_path, dynamics_template_path)
        self.assertCountEqual(
            robotics_kinematics_foundation["source_docs"]["validation_surface"],
            [
                "tests/test_phase1_foundation.py",
                "tests/test_hala_python.py",
                "tests/test_robotics_kinematics_foundation.py",
            ],
        )
        self.assertIn("def hala_robotics_kinematics_foundation_packet()", foundation_source)
        self.assertIn("hala_robotics_kinematics_foundation_workspace_entry", public_source)
        self.assertIn(
            '#define HALA_ROBOTICS_KINEMATICS_PACKET_ID "P1-ROBOTICS-KINEMATICS-020"',
            native_header,
        )
        self.assertIn("hala_robotics_kinematics_sample_by_index(", native_source)
        self.assertIn(
            'pub const HALA_ROBOTICS_KINEMATICS_FOUNDATION_PACKET: &str = "P1-ROBOTICS-KINEMATICS-020";',
            rust_source,
        )
        self.assertIn('"packet": "P1-ROBOTICS-KINEMATICS-020"', manifest_asset)
        self.assertIn('"entry_id": "workspace_entry.robotics_kinematics_foundation"', workspace_asset)
        self.assertIn(
            "test_robotics_kinematics_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )
        self.assertIn(
            "def test_dynamics_template_uses_canonical_replay_entrypoints():",
            robotics_validation_source,
        )
        self.assertIn(
            "robotics_kinematics_dynamics_replay_template.json",
            robotics_validation_source,
        )
        self.assertIn(
            "hala_robotics_kinematics_foundation_workspace_entry()",
            robotics_validation_source,
        )
        self.assertIn(
            "def test_public_sample_package_lookup_helpers():",
            robotics_validation_source,
        )
        self.assertIn(
            "hala_robotics_kinematics_public_sample_inventory_find(",
            robotics_validation_source,
        )
        self.assertIn(
            "robotics_kinematics_dynamics_case_v1",
            robotics_validation_source,
        )

    def test_parallel_scheduler_foundation_manifest_tracks_live_sources(self):
        parallel_scheduler_foundation = foundation_manifest()["parallel_scheduler_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in parallel_scheduler_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/parallel/scheduler_assets.py")
        public_source = self._read_relative("src/hala/parallel/__init__.py")
        parallel_header = self._read_relative("csrc/include/hala_parallel.h")
        public_scheduler_header = self._read_relative("csrc/include/hala_parallel_scheduler.h")
        native_header = self._read_relative("csrc/accel/task_scheduler.h")
        native_source = self._read_relative("csrc/accel/task_scheduler.c")
        rust_source = self._read_relative("rsrc/hala-common/src/scheduler_assets.rs")
        packet_asset = self._read_relative("src/hala/parallel/assets/scheduler_foundation_packet.json")
        freeze_manifest_asset = self._read_relative(
            "src/hala/parallel/assets/scheduler_foundation_freeze_manifest.json"
        )
        build_source = self._read_relative("CMakeLists.txt")
        nested_build_source = self._read_relative("csrc/tests/CMakeLists.txt")
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        validation_source = self._read_relative("tests/test_parallel_advanced.py")
        native_validation_source = self._read_relative("csrc/tests/test_task_scheduler.c")

        self.assertIn("def hala_parallel_scheduler_foundation_packet()", foundation_source)
        self.assertIn("def hala_parallel_scheduler_foundation_manifest()", foundation_source)
        self.assertIn("hala_parallel_scheduler_foundation_packet", public_source)
        self.assertIn("hala_parallel_scheduler_foundation_manifest", public_source)
        self.assertIn('#include "hala_parallel_scheduler.h"', parallel_header)
        self.assertIn("../accel/task_scheduler.h", public_scheduler_header)
        self.assertIn(
            "HALA_EXPORT hala_status_t hala_sched_graph_load_acceptance_sample(",
            native_header,
        )
        self.assertIn("hala_sched_trace_capture_topology(", native_source)
        self.assertIn("pub fn hala_scheduler_workflow_bundles()", rust_source)
        self.assertIn("pub fn hala_scheduler_runtime_archives()", rust_source)
        self.assertIn('"packet_id": "P1-SCHED-FOUNDATION-001"', packet_asset)
        self.assertIn('"object_type": "hala.scheduler_foundation_freeze_manifest"', freeze_manifest_asset)
        self.assertIn("add_library(hala_scheduler STATIC ${HALA_SCHEDULER_SOURCES})", build_source)
        self.assertIn("csrc/tests/test_task_scheduler.c", build_source)
        self.assertIn("install(FILES csrc/accel/task_scheduler.h DESTINATION accel)", build_source)
        self.assertIn("add_executable(test_task_scheduler test_task_scheduler.c)", nested_build_source)
        self.assertIn(
            "target_link_libraries(test_task_scheduler PRIVATE hala_scheduler hala_core ${HALA_MATH_LIB})",
            nested_build_source,
        )
        self.assertIn("add_test(NAME test_task_scheduler COMMAND test_task_scheduler)", nested_build_source)
        self.assertIn(
            "test_parallel_scheduler_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )
        self.assertIn("test_scheduler_foundation_bundle_and_runtime", validation_source)
        self.assertIn('#include "hala_parallel.h"', native_validation_source)
        self.assertIn(
            "TEST(gpu_submission_runtime_artifacts_and_acceptance_profile_are_stable)",
            native_validation_source,
        )
        self.assertIn(
            "task_scheduler_workflow_bundle_exposes_operator_promotion_formal_object",
            native_validation_source,
        )

    def test_parallel_scheduler_bundle_export_parity(self):
        from hala.parallel import hala_parallel_scheduler_workflow_bundle

        bundle = hala_parallel_scheduler_workflow_bundle("desktop_research_batch")
        rust_source = self._read_relative("rsrc/hala-common/src/scheduler_assets.rs")
        native_bundle_text = self._native_parallel_scheduler_workflow_bundle_text(
            "desktop_research_batch"
        )

        self.assertIn("operator_promotion_list", bundle)
        self.assertEqual(
            bundle["operator_promotion_list"]["object_type"],
            "hala.operator_promotion_list",
        )
        self.assertIn(
            'pub fn hala_scheduler_workflow_bundle_json(name: &str)',
            rust_source,
        )
        self.assertIn('\\"operator_promotion_list\\": {}', rust_source)
        self.assertIn(
            "formal_object[",
            native_bundle_text,
        )
        self.assertIn(
            "object_name=operator_promotion_list",
            native_bundle_text,
        )
        self.assertIn(
            "asset_path=assets/operator_promotion_list.json",
            native_bundle_text,
        )

    def test_notebook_foundation_manifest_tracks_live_sources(self):
        notebook_foundation = foundation_manifest()["notebook_foundation"]

        for group in (
            "python_surface",
            "native_surface",
            "rust_surface",
            "asset_surface",
            "validation_surface",
        ):
            for relative_path in notebook_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/notebook/_foundation.py")
        public_source = self._read_relative("src/hala/notebook/__init__.py")
        build_source = self._read_relative("CMakeLists.txt")
        nested_build_source = self._read_relative("csrc/tests/CMakeLists.txt")
        native_workspace_header = self._read_relative("csrc/include/hala/shell/workspace_session.h")
        native_workspace_source = self._read_relative("csrc/shell/workspace/workspace_session.cpp")
        native_validation_source = self._read_relative("csrc/tests/test_shell_workspace.cpp")
        rust_manifest = self._read_relative("rsrc/hala-notebook/Cargo.toml")
        rust_source = self._read_relative("rsrc/hala-notebook/src/foundation.rs")
        rust_py_source = self._read_relative("rsrc/hala-py/src/py_notebook.rs")
        packet_asset = self._read_relative("rsrc/hala-notebook/foundation_packet.json")
        bundle_asset = self._read_relative("rsrc/hala-notebook/foundation_bundle.json")
        readiness_asset = self._read_relative(
            "rsrc/hala-notebook/foundation_freeze_readiness_report.json"
        )
        workspace_asset = self._read_relative(
            "rsrc/hala-notebook/workspace_entry/notebook_workspace_entry.json"
        )
        public_validation_source = self._read_relative("tests/test_hala_python.py")
        validation_source = self._read_relative("tests/test_notebook.py")

        self.assertIn(
            "def hala_notebook_foundation_packet() -> NotebookFoundationPacket:",
            foundation_source,
        )
        self.assertIn(
            "def hala_notebook_foundation_freeze_readiness_report() -> NotebookFoundationFreezeReadinessReport:",
            foundation_source,
        )
        self.assertIn("def hala_notebook_foundation_manifest() -> Dict[str, Any]:", foundation_source)
        self.assertIn("hala_notebook_foundation_packet", public_source)
        self.assertIn("hala_notebook_foundation_freeze_readiness_report", public_source)
        self.assertIn("hala_notebook_foundation_manifest", public_source)
        self.assertIn("def foundation_manifest():", public_source)
        self.assertIn("hala_notebook_workspace_entry", public_source)
        self.assertIn("class WorkspaceSession", native_workspace_header)
        self.assertIn("ShellResult<WorkspaceSession> WorkspaceSession::from_json", native_workspace_source)
        self.assertIn("add_library(hala_shell STATIC ${HALA_SHELL_SOURCES})", build_source)
        self.assertIn("csrc/shell/workspace/workspace_session.cpp", build_source)
        self.assertIn("csrc/shell/recovery/crash_recovery.cpp", build_source)
        self.assertIn("csrc/tests/test_shell_workspace.cpp", nested_build_source)
        self.assertIn(
            "target_link_libraries(test_shell_workspace PRIVATE hala_shell)",
            nested_build_source,
        )
        self.assertIn(
            "TEST(workspace_session_lifecycle_emits_events_and_roundtrips_json)",
            native_validation_source,
        )
        self.assertIn(
            "TEST(recent_projects_result_dock_and_crash_recovery_cover_workspace_assets)",
            native_validation_source,
        )
        self.assertIn('name = "hala-notebook"', rust_manifest)
        self.assertIn(
            'pub const HALA_NOTEBOOK_FOUNDATION_PACKET: &str = "P1-NOTEBOOK-FOUNDATION-013";',
            rust_source,
        )
        self.assertIn("pub fn hala_notebook_workspace_entry()", rust_source)
        self.assertIn("hala_notebook::Notebook::new(name)", rust_py_source)
        self.assertIn('"packet": "P1-NOTEBOOK-FOUNDATION-013"', packet_asset)
        self.assertIn('"native_runtime_pending": true', readiness_asset)
        self.assertIn('"foundation_ready": true', readiness_asset)
        self.assertIn('"reference_threshold_semantics"', readiness_asset)
        self.assertIn(
            '"workspace_bundle:notebook-kernel-teaching-sample": "workspace_bundles/notebook-kernel-teaching-sample.json"',
            bundle_asset,
        )
        self.assertIn('"foundation_freeze_readiness_report"', bundle_asset)
        self.assertIn(
            '"entry_id": "workspace_entry.interactive_notebook_kernel"',
            workspace_asset,
        )
        self.assertIn(
            "test_notebook_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )
        self.assertIn(
            "test_foundation_packet_is_public_and_quantified",
            validation_source,
        )
        self.assertIn(
            "test_foundation_freeze_readiness_report_is_a_formal_asset",
            validation_source,
        )
    def test_visualization_2d_foundation_manifest_tracks_live_sources(self):
        visualization_2d_foundation = foundation_manifest()["visualization_2d_foundation"]

        for group in ("python_surface", "asset_surface", "validation_surface"):
            for relative_path in visualization_2d_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/visualization/_foundation.py")
        public_source = self._read_relative("src/hala/visualization/__init__.py")
        asset_module = self._read_relative("src/hala/visualization/visualization_assets.py")
        manifest_asset = self._read_relative(
            "src/hala/visualization/assets/visualization_2d_foundation_freeze_manifest.json"
        )
        workspace_asset = self._read_relative(
            "src/hala/visualization/assets/visualization_2d_workspace_templates.json"
        )
        validation_source = self._read_relative("tests/test_visualization.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def hala_visualization_2d_foundation_packet()", foundation_source)
        self.assertIn("hala_visualization_2d_foundation_packet", public_source)
        self.assertIn("def hala_visualization_2d_asset(name: str) -> Any:", asset_module)
        self.assertIn('"packet": "P1-VIS2D-FOUNDATION-001"', manifest_asset)
        self.assertIn(
            '"workspace_entry_id": "workspace_entry.visualization_2d_foundation"',
            workspace_asset,
        )
        self.assertIn(
            "test_visualization_2d_foundation_packet_tracks_frozen_contract_surface",
            validation_source,
        )
        self.assertIn(
            "test_visualization_2d_foundation_packet_is_public_and_quantified",
            public_validation_source,
        )

    def test_graph_foundation_manifest_tracks_live_sources(self):
        graph_foundation = foundation_manifest()["graph_foundation"]

        for group in ("python_surface", "native_surface", "rust_surface", "asset_surface", "validation_surface"):
            for relative_path in graph_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/graph/foundation.py")
        public_source = self._read_relative("src/hala/graph/__init__.py")
        native_source = self._read_relative("csrc/legacy/graph/hala_graph_freeze.c")
        rust_source = self._read_relative("rsrc/hala-graph/src/lib.rs")
        manifest_asset = self._read_relative("rsrc/hala-graph/assets/graph_foundation_freeze.json")
        validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def hala_graph_foundation_packet()", foundation_source)
        self.assertIn("hala_graph_foundation_packet", public_source)
        self.assertIn('P1-GRAPH-FOUNDATION-001', native_source)
        self.assertIn("pub struct Graph", rust_source)
        self.assertIn('"packet": "P1-GRAPH-FOUNDATION-001"', manifest_asset)
        self.assertIn("test_graph_foundation_packet_is_public_and_quantified", validation_source)

    def test_physics_finite_volume_foundation_manifest_tracks_live_sources(self):
        physics_finite_volume_foundation = foundation_manifest()["physics_finite_volume_foundation"]

        for group in ("python_surface", "native_surface", "asset_surface", "validation_surface"):
            for relative_path in physics_finite_volume_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/physics/finite_volume.py")
        public_source = self._read_relative("src/hala/physics/__init__.py")
        native_header = self._read_relative("csrc/legacy/physics/hala_physics_finite_volume.h")
        native_source = self._read_relative("csrc/legacy/physics/hala_physics_finite_volume.c")
        asset_module = self._read_relative("src/hala/physics/finite_volume_assets.py")
        manifest_asset = self._read_relative(
            "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json"
        )
        validation_source = self._read_relative("tests/test_physics_finite_volume.py")

        self.assertIn("def finite_volume_foundation_packet()", foundation_source)
        self.assertIn("finite_volume_foundation_packet", public_source)
        self.assertIn("HALA_PHYSICS_FV_FOUNDATION_PACKET_ID", native_header)
        self.assertIn(
            "static hala_physics_fv_foundation_packet_t hala_physics_fv__make_packet_template(void)",
            native_source,
        )
        self.assertIn(
            'PHYSICS_FV_FOUNDATION_PACKET = hala_physics_fv_asset("foundation_packet")',
            asset_module,
        )
        self.assertIn('"packet": "P1-PHYSICS-FV-FOUNDATION-001"', manifest_asset)
        self.assertIn("test_foundation_packet_asset_matches_live_builder", validation_source)

    def test_simulate_blockdiagram_foundation_manifest_tracks_live_sources(self):
        simulate_blockdiagram_foundation = foundation_manifest()["simulate_blockdiagram_foundation"]

        for group in ("python_surface", "native_surface", "asset_surface", "validation_surface"):
            for relative_path in simulate_blockdiagram_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/simulate/foundation.py")
        public_source = self._read_relative("src/hala/simulate/__init__.py")
        public_header = self._read_relative("csrc/include/hala_simulate.h")
        public_native_header = self._read_relative("csrc/include/hala_simulate_blockdiag_freeze.h")
        native_header = self._read_relative("csrc/legacy/simulate/hala_simulate_blockdiag_freeze.h")
        native_source = self._read_relative("csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c")
        native_validation_source = self._read_relative("csrc/legacy/simulate/test_hala_simulate_blockdiag_freeze.c")
        root_build_source = self._read_relative("CMakeLists.txt")
        manifest_asset = self._read_relative("rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json")
        workspace_asset = self._read_relative(
            "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json"
        )
        validation_source = self._read_relative("tests/test_simulate.py")
        public_validation_source = self._read_relative("tests/test_hala_python.py")

        self.assertIn("def hala_blockdiagram_foundation_packet()", foundation_source)
        self.assertIn("hala_blockdiagram_foundation_packet", public_source)
        self.assertIn("hala_blockdiagram_foundation_manifest", public_source)
        self.assertIn('#include "hala_simulate_blockdiag_freeze.h"', public_header)
        self.assertIn("../legacy/simulate/hala_simulate_blockdiag_freeze.h", public_native_header)
        self.assertIn("HALA_EXPORT int hala_simulate_blockdiag_run_self_check(void);", native_header)
        self.assertIn("HALA_EXPORT hala_status_t hala_simulate_blockdiag_build_teaching_sample(", native_source)
        self.assertIn("csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c", root_build_source)
        self.assertIn("csrc/legacy/simulate/test_hala_simulate_blockdiag_freeze.c", root_build_source)
        self.assertIn("TEST(simulate_blockdiag_teaching_sample_builds_via_public_header)", native_validation_source)
        self.assertIn('"packet": "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001"', manifest_asset)
        self.assertIn('"entry_id": "workspace_entry.simulate.blockdiagram.foundation"', workspace_asset)
        self.assertIn("class TestSimulation", validation_source)
        self.assertIn("test_simulate_blockdiagram_foundation_packet_is_public_and_quantified", public_validation_source)

    def test_symbolic_foundation_manifest_tracks_live_sources(self):
        symbolic_foundation = foundation_manifest()["symbolic_foundation"]

        for group in ("python_surface", "native_surface", "asset_surface", "validation_surface"):
            for relative_path in symbolic_foundation["source_docs"][group]:
                self.assertTrue(Path(__file__).resolve().parents[1].joinpath(relative_path).is_file())

        foundation_source = self._read_relative("src/hala/symbolic/_foundation.py")
        public_source = self._read_relative("src/hala/symbolic/__init__.py")
        manifest_asset = self._read_relative("rsrc/hala-symbolic/foundation_packet.json")
        root_build_source = self._read_relative("CMakeLists.txt")
        validation_source = self._read_relative("tests/test_symbolic.py")
        native_expr_validation_source = self._read_relative("csrc/tests/test_symbolic_expr.c")
        native_validation_source = self._read_relative("csrc/tests/test_symbolic_foundation.c")

        self.assertIn("def hala_symbolic_foundation_packet(", foundation_source)
        self.assertIn("hala_symbolic_foundation_packet", public_source)
        self.assertIn("hala_symbolic_asset_bundle", public_source)
        self.assertIn('"packet": "P1-SYMBOLIC-FOUNDATION-001"', manifest_asset)
        self.assertIn("set(HALA_SYMBOLIC_NATIVE_SOURCES", root_build_source)
        self.assertIn("add_library(hala_symbolic_native STATIC ${HALA_SYMBOLIC_NATIVE_SOURCES})", root_build_source)
        self.assertIn("csrc/tests/test_symbolic_expr.c", root_build_source)
        self.assertIn("csrc/tests/test_symbolic_foundation.c", root_build_source)
        self.assertIn('elseif(test_name STREQUAL "test_symbolic_expr" OR test_name STREQUAL "test_symbolic_foundation")', root_build_source)
        self.assertIn("class TestSymbols", validation_source)
        self.assertIn("TEST(context_create_destroy)", native_expr_validation_source)
        self.assertIn("catalog_and_tag_table_are_stable", native_validation_source)


if __name__ == "__main__":
    unittest.main()
