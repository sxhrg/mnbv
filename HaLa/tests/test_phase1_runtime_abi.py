import re
import unittest
from pathlib import Path

from hala.core import (
    ABI_HANDLE_MAGIC,
    Backend,
    BackendError,
    BackendType,
    AbiInfoSnapshot,
    CancellationToken,
    CompatibilityLevel,
    CompatibilityWindow,
    ConfigLayer,
    ConfigLayerKind,
    ConfigValue,
    ErrorCode,
    FfiTypeDescriptor,
    FeatureDecisionSource,
    FeatureGate,
    FeatureRegistry,
    FeatureStage,
    HandleOwnership,
    HandleSnapshot,
    LayeredConfig,
    LifecycleMachine,
    LifecycleState,
    MigrationTag,
    ObjectId,
    ObjectNamespace,
    SemanticVersion,
    StableRef,
    TaskOutcome,
    abi_info_snapshot,
    execute_task,
    ffi_type_descriptors,
    foundation_manifest,
)


ROOT = Path(__file__).resolve().parents[1]


class Phase1RuntimeAbiTests(unittest.TestCase):
    def _read_relative(self, relative_path: str) -> str:
        return (ROOT / relative_path).read_text(encoding="utf-8")

    def test_manifest_declares_runtime_and_descriptor_packets(self):
        manifest = foundation_manifest()
        runtime_contracts = manifest["runtime_abi_contracts"]
        descriptor_contracts = manifest["descriptor_contracts"]
        snapshot_contract = runtime_contracts["snapshot_contract"]

        self.assertEqual(runtime_contracts["packet"], "P1-RUNTIME-ABI-001")
        self.assertEqual(runtime_contracts["python_surface"], "hala.core.backend")
        self.assertEqual(runtime_contracts["python_contract_surface"], "hala.core.runtime")
        self.assertEqual(snapshot_contract["coverage_boundary"], "partial_header_subset")
        self.assertFalse(snapshot_contract["exact_match_claim_allowed"])
        self.assertEqual(descriptor_contracts["packet"], "P1-DESCRIPTORS-001")
        self.assertEqual(
            runtime_contracts["source_docs"]["phase1_runtime_abi_contracts"],
            "docs/phase1/runtime_abi_contracts.md",
        )
        self.assertEqual(
            runtime_contracts["source_docs"]["python_runtime_gateway"],
            "src/hala/core/backend.py",
        )
        self.assertEqual(
            runtime_contracts["source_docs"]["python_runtime_contracts"],
            "src/hala/core/runtime.py",
        )
        self.assertEqual(
            descriptor_contracts["source_docs"]["phase1_descriptor_contracts"],
            "docs/phase1/descriptor_contracts.md",
        )
        for key in (
            "error_code_family",
            "allocator_contracts",
            "execution_contracts",
            "config_contracts",
            "feature_contracts",
            "identity_contracts",
            "lifecycle_contracts",
            "version_contracts",
            "warning_contracts",
            "crash_evidence_contracts",
            "diagnostic_snapshot_contracts",
        ):
            self.assertTrue(runtime_contracts["assets"][key], key)
        self.assertEqual(runtime_contracts["rust_surface"], ["hala_runtime", "hala-common"])
        self.assertEqual(
            runtime_contracts["c_surface"],
            [
                "csrc/include/hala.h",
                "csrc/include/hala_platform.h",
                "csrc/include/hala_runtime.h",
                "csrc/include/hala_abi.h",
                "csrc/include/hala_memory.h",
                "csrc/include/hala_mempool.h",
                "csrc/include/hala_array.h",
                "csrc/include/hala_ops.h",
                "csrc/include/hala_linalg.h",
            ],
        )
        self.assertEqual(
            set(runtime_contracts["source_docs"]["rust_surface"]),
            set(runtime_contracts["rust_surface"]),
        )

    def test_runtime_manifest_source_docs_close_assets_and_rust_surface(self):
        runtime_contracts = foundation_manifest()["runtime_abi_contracts"]
        source_docs = runtime_contracts["source_docs"]
        asset_docs = source_docs["asset_contracts"]
        rust_surface_docs = source_docs["rust_surface"]

        self.assertTrue((ROOT / source_docs["python_runtime_gateway"]).is_file())
        self.assertTrue((ROOT / source_docs["python_runtime_contracts"]).is_file())
        self.assertEqual(set(asset_docs), set(runtime_contracts["assets"]))
        for asset_name, enabled in runtime_contracts["assets"].items():
            self.assertTrue(enabled)
            self.assertTrue((ROOT / asset_docs[asset_name]).is_file(), asset_docs[asset_name])

        self.assertEqual(set(rust_surface_docs), set(runtime_contracts["rust_surface"]))
        for crate_name, relative_paths in rust_surface_docs.items():
            self.assertGreater(len(relative_paths), 0, crate_name)
            for relative_path in relative_paths:
                self.assertTrue((ROOT / relative_path).is_file(), relative_path)
        for relative_path in source_docs["native_surface"]:
            self.assertTrue((ROOT / relative_path).is_file(), relative_path)

        for relative_path in source_docs["native_surface"]:
            self.assertTrue((ROOT / relative_path).is_file(), relative_path)

    def test_runtime_source_docs_link_container_packet_without_expanding_runtime_packet(self):
        manifest = foundation_manifest()
        runtime_contracts = manifest["runtime_abi_contracts"]
        container_contracts = manifest["container_contracts"]
        descriptor_contracts = manifest["descriptor_contracts"]
        container_bridge = runtime_contracts["source_docs"]["cross_packet_docs"]["container_descriptor_bridge"]

        self.assertEqual(runtime_contracts["rust_surface"], ["hala_runtime", "hala-common"])
        self.assertEqual(container_bridge["packet"], container_contracts["packet"])
        self.assertEqual(container_bridge["doc_anchor"], container_contracts["doc_anchor"])
        self.assertFalse(container_bridge["included_in_runtime_packet"])
        self.assertIn("does not expand the runtime packet boundary", container_bridge["coverage_note"])
        self.assertEqual(
            container_bridge["docs"]["phase1_container_contracts"],
            container_contracts["source_docs"]["phase1_container_contracts"],
        )
        self.assertEqual(
            container_bridge["docs"]["phase1_descriptor_contracts"],
            descriptor_contracts["source_docs"]["phase1_descriptor_contracts"],
        )
        for relative_path in container_bridge["docs"].values():
            self.assertTrue((ROOT / relative_path).is_file(), relative_path)

        rust_surface_docs = container_bridge["rust_surface"]["hala_containers"]
        self.assertEqual(
            rust_surface_docs,
            container_contracts["source_docs"]["asset_contracts"]["rust_container_surface"],
        )
        for relative_path in rust_surface_docs:
            self.assertTrue((ROOT / relative_path).is_file(), relative_path)

    def test_runtime_review_gate_tracks_boundary_assets_and_symbols(self):
        runtime_contracts = foundation_manifest()["runtime_abi_contracts"]
        review_gate = runtime_contracts["source_docs"]["review_gate"]["runtime_boundary_assets"]
        runtime_doc = self._read_relative(runtime_contracts["source_docs"]["phase1_runtime_abi_contracts"])
        asset_docs = runtime_contracts["source_docs"]["asset_contracts"]

        self.assertEqual(
            set(review_gate),
            {
                "error_code_family",
                "allocator_contracts",
                "execution_contracts",
                "config_contracts",
                "feature_contracts",
                "identity_contracts",
                "lifecycle_contracts",
                "version_contracts",
                "warning_contracts",
                "crash_evidence_contracts",
                "diagnostic_snapshot_contracts",
            },
        )
        for asset_name, gate in review_gate.items():
            self.assertTrue(runtime_contracts["assets"][asset_name])
            source_text = self._read_relative(asset_docs[asset_name])
            for doc_symbol in gate["doc_symbols"]:
                self.assertIn(doc_symbol, runtime_doc)
            for source_symbol in gate["source_symbols"]:
                self.assertIn(source_symbol, source_text)

    def test_runtime_docs_and_sources_gate_runtime_symbols(self):
        runtime_contracts = foundation_manifest()["runtime_abi_contracts"]
        source_docs = runtime_contracts["source_docs"]
        runtime_doc = self._read_relative(source_docs["phase1_runtime_abi_contracts"])
        backend_source = self._read_relative(source_docs["python_runtime_gateway"])
        python_runtime_source = self._read_relative(source_docs["python_runtime_contracts"])
        runtime_rust_surface = source_docs["rust_surface"]["hala_runtime"]
        runtime_lib = self._read_relative(source_docs["rust_surface"]["hala_runtime"][0])
        common_lib = self._read_relative(source_docs["rust_surface"]["hala-common"][0])
        common_ffi = self._read_relative(source_docs["rust_surface"]["hala-common"][1])
        common_array = self._read_relative(source_docs["rust_surface"]["hala-common"][2])
        common_abi = self._read_relative(source_docs["rust_surface"]["hala-common"][3])
        common_memory = self._read_relative(source_docs["rust_surface"]["hala-common"][4])
        error_source = self._read_relative(source_docs["asset_contracts"]["error_code_family"])
        alloc_source = self._read_relative(source_docs["asset_contracts"]["allocator_contracts"])
        exec_source = self._read_relative(source_docs["asset_contracts"]["execution_contracts"])
        config_source = self._read_relative(source_docs["asset_contracts"]["config_contracts"])
        feature_source = self._read_relative(source_docs["asset_contracts"]["feature_contracts"])
        identity_source = self._read_relative(source_docs["asset_contracts"]["identity_contracts"])
        lifecycle_source = self._read_relative(source_docs["asset_contracts"]["lifecycle_contracts"])
        diagnostics_source = self._read_relative(source_docs["asset_contracts"]["warning_contracts"])
        version_source = self._read_relative(source_docs["asset_contracts"]["version_contracts"])

        for expected in (
            "`hala.core.backend.Backend`",
            "`hala.core.runtime`",
            "`hala_runtime::ErrorCode`",
            "`hala_runtime::RuntimeError`",
            "`hala_runtime::AllocRequest`",
            "`Allocation`",
            "`Allocator`",
            "`hala_runtime::CancellationToken`",
            "`TaskOutcome`",
            "`hala_runtime::LayeredConfig`",
            "`ConfigLayer`",
            "`ConfigLayerKind`",
            "`hala_runtime::FeatureRegistry`",
            "`FeatureGate`",
            "`FeatureDecision`",
            "`hala_runtime::ObjectId`",
            "`StableRef`",
            "`hala.core.runtime.HandleTypeTag`",
            "`PluginDescriptorSnapshot`",
            "`handle_type_name()`",
            "`runtime_version_text()`",
            "`hala_runtime::LifecycleMachine`",
            "`LifecycleState`",
            "`hala_runtime::WarningSetSnapshot`",
            "`WarningEntry`",
            "`WarningLevel`",
            "`hala_runtime::CrashEvidence`",
            "`hala_runtime::DiagnosticSnapshot`",
            "`hala_runtime::SemanticVersion`",
            "`CompatibilityWindow`",
            "`hala-common::AbiInfoSnapshot`",
            "`FfiTypeDescriptor`",
            "`HandleSnapshot`",
            "`FragmentationStats`",
        ):
            self.assertIn(expected, runtime_doc)
        self.assertIn("`rsrc/hala-common/src/abi.rs`", runtime_doc)
        self.assertIn("`rsrc/hala-common/src/memory.rs`", runtime_doc)
        self.assertIn("`hala_containers` is not part of the `P1-RUNTIME-ABI-001` Rust surface.", runtime_doc)
        self.assertIn("`P1-CONTAINERS-001`", runtime_doc)
        self.assertIn("`P1-DESCRIPTORS-001`", runtime_doc)
        self.assertIn("`docs/phase1/container_contracts.md`", runtime_doc)
        self.assertIn("`docs/phase1/descriptor_contracts.md`", runtime_doc)
        self.assertNotIn("rsrc/hala-csrc-ffi", runtime_doc)
        self.assertIn("class Backend:", backend_source)
        self.assertIn("class PythonBackend(BaseBackend):", backend_source)
        self.assertIn("BackendType.PYTHON", backend_source)
        self.assertIn("BackendType.AUTO", backend_source)
        self.assertIn('return "python"', backend_source)
        self.assertIn("class ConfigLayerKind(IntEnum):", python_runtime_source)
        self.assertIn("class FeatureRegistry:", python_runtime_source)
        self.assertIn("class AbiInfoSnapshot:", python_runtime_source)
        self.assertIn("class HandleTypeTag(IntEnum):", python_runtime_source)
        self.assertIn("class HandleSnapshot:", python_runtime_source)
        self.assertIn("class FfiTypeDescriptor:", python_runtime_source)
        self.assertIn("class PluginDescriptorSnapshot:", python_runtime_source)
        self.assertIn("class ObjectId:", python_runtime_source)
        self.assertIn("class LifecycleMachine:", python_runtime_source)
        self.assertIn("class SemanticVersion:", python_runtime_source)
        self.assertIn("def abi_info_snapshot()", python_runtime_source)
        self.assertIn("def ffi_type_descriptors()", python_runtime_source)
        self.assertIn("def handle_type_name(", python_runtime_source)
        self.assertIn("def runtime_version_text()", python_runtime_source)
        self.assertEqual(
            runtime_rust_surface,
            [
                "rsrc/hala_runtime/src/lib.rs",
                "rsrc/hala_runtime/src/error.rs",
                "rsrc/hala_runtime/src/alloc.rs",
                "rsrc/hala_runtime/src/exec.rs",
                "rsrc/hala_runtime/src/config.rs",
                "rsrc/hala_runtime/src/feature.rs",
                "rsrc/hala_runtime/src/identity.rs",
                "rsrc/hala_runtime/src/lifecycle.rs",
                "rsrc/hala_runtime/src/diagnostics.rs",
                "rsrc/hala_runtime/src/version.rs",
            ],
        )

        self.assertIn(
            "pub use alloc::{AllocRequest, Allocation, AllocationOwnership, Allocator, SystemAllocator};",
            runtime_lib,
        )
        self.assertIn(
            "pub use error::{normalize_panic, ErrorCategory, ErrorCode, RuntimeError, RuntimeResult};",
            runtime_lib,
        )
        self.assertIn("pub use exec::{execute_task, CancellationToken, TaskOutcome};", runtime_lib)
        self.assertIn("pub use config::{ConfigLayer, ConfigLayerKind, ConfigValue, LayeredConfig};", runtime_lib)
        self.assertIn(
            "pub use feature::{FeatureDecision, FeatureDecisionSource, FeatureGate, FeatureRegistry, FeatureStage};",
            runtime_lib,
        )
        self.assertIn("pub use identity::{ObjectId, ObjectNamespace, StableRef};", runtime_lib)
        self.assertIn("pub use lifecycle::{LifecycleMachine, LifecycleState};", runtime_lib)
        self.assertIn(
            "pub use version::{CompatibilityLevel, CompatibilityWindow, MigrationTag, SemanticVersion};",
            runtime_lib,
        )
        self.assertIn("pub enum ErrorCode", error_source)
        self.assertIn("pub struct RuntimeError", error_source)
        self.assertIn("pub struct AllocRequest", alloc_source)
        self.assertIn("pub struct Allocation", alloc_source)
        self.assertIn("pub trait Allocator", alloc_source)
        self.assertIn("pub struct CancellationToken", exec_source)
        self.assertIn("pub enum TaskOutcome", exec_source)
        self.assertIn("pub struct LayeredConfig", config_source)
        self.assertIn("pub struct ConfigLayer", config_source)
        self.assertIn("pub struct FeatureRegistry", feature_source)
        self.assertIn("pub struct FeatureGate", feature_source)
        self.assertIn("pub struct ObjectId", identity_source)
        self.assertIn("pub struct StableRef", identity_source)
        self.assertIn("pub struct LifecycleMachine", lifecycle_source)
        self.assertIn("pub enum LifecycleState", lifecycle_source)
        self.assertIn("pub enum WarningLevel", diagnostics_source)
        self.assertIn("pub struct WarningEntry", diagnostics_source)
        self.assertIn("pub struct WarningSetSnapshot", diagnostics_source)
        self.assertIn("pub struct CrashEvidence", diagnostics_source)
        self.assertIn("pub struct DiagnosticSnapshot", diagnostics_source)
        self.assertIn("pub struct SemanticVersion", version_source)
        self.assertIn("pub struct CompatibilityWindow", version_source)
        self.assertIn("pub struct MigrationTag", version_source)
        self.assertIn("pub mod abi;", common_lib)
        self.assertIn("pub mod memory;", common_lib)
        self.assertIn("pub use abi::{", common_lib)
        self.assertIn("pub use memory::{", common_lib)
        self.assertIn("pub mod ffi;", common_lib)
        self.assertIn("pub mod array;", common_lib)
        self.assertIn("pub const HALA_MAX_NDIM: usize = 32;", common_ffi)
        self.assertIn("pub struct HalaArray", common_array)
        self.assertIn("pub fn as_slice_f64(&self) -> Option<&[f64]>", common_array)
        self.assertIn("pub struct AbiInfoSnapshot", common_abi)
        self.assertIn("pub struct FfiTypeDescriptor", common_abi)
        self.assertIn("pub struct HandleSnapshot", common_abi)
        self.assertIn("pub struct PluginDescriptorSnapshot", common_abi)
        self.assertIn("pub fn plugin_descriptor_snapshot_from_raw", common_abi)
        self.assertIn("pub fn handle_type_name(", common_abi)
        self.assertIn("pub fn runtime_version_text()", common_abi)
        self.assertIn("pub struct FragmentationStats", common_memory)
        self.assertIn("pub struct DeviceLeaseSnapshot", common_memory)

    def test_backend_gateway_executes_phase1_python_runtime(self):
        backend = Backend()

        self.assertTrue(backend.initialize(BackendType.AUTO))
        self.assertTrue(backend.is_initialized)
        self.assertTrue(backend.python.is_ready)
        self.assertIs(backend.current, backend.python)
        self.assertEqual(backend.auto_select("phase1-runtime"), "python")
        self.assertEqual(backend.execute("_result = np.arange(3).sum()", backend="auto"), 3)
        self.assertEqual(backend.call("np.sum", [1, 2, 3], backend="python"), 6)

        uninitialized = Backend()
        with self.assertRaises(BackendError):
            _ = uninitialized.current

    def test_python_runtime_contract_objects_match_frozen_semantics(self):
        defaults = ConfigLayer("defaults", ConfigLayerKind.DEFAULT)
        defaults.insert("runtime.scheduler.threads", 4)
        defaults.insert("runtime.logs.level", "info")
        session = ConfigLayer("session", ConfigLayerKind.SESSION)
        session.insert("runtime.logs.level", "debug")
        layered = ConfigLayer("project", ConfigLayerKind.PROJECT)
        layered.insert("runtime.snapshot.enabled", True)
        runtime_config = ConfigLayer("override", ConfigLayerKind.OVERRIDE)
        runtime_config.insert("runtime.scheduler.threads", 8)

        stack = LayeredConfig()
        stack.push_layer(defaults)
        stack.push_layer(session)
        stack.push_layer(layered)
        stack.push_layer(runtime_config)
        self.assertEqual(stack.get_integer("runtime.scheduler.threads"), 8)
        self.assertEqual(stack.get_text("runtime.logs.level"), "debug")
        self.assertEqual(stack.get_bool("runtime.snapshot.enabled"), True)
        self.assertEqual(stack.merged_view()["runtime.logs.level"], ConfigValue("debug"))

        registry = FeatureRegistry()
        registry.register(
            FeatureGate.new(
                "runtime.experimental_snapshot",
                FeatureStage.EXPERIMENTAL,
                "runtime",
                "cross-module snapshot exports",
            )
        )
        decision = registry.evaluate("runtime.experimental_snapshot")
        self.assertFalse(decision.is_enabled())
        self.assertEqual(decision.source, FeatureDecisionSource.DEFAULT)
        self.assertEqual(decision.reason, "explicit opt-in required")
        registry.set_override("runtime.experimental_snapshot", True)
        self.assertTrue(registry.is_enabled("runtime.experimental_snapshot"))

        abi = AbiInfoSnapshot(
            magic=ABI_HANDLE_MAGIC,
            abi_version=0x00030000,
            struct_size=32,
            build_id="phase1-runtime-abi",
            compiler="python",
            pointer_size=8,
            alignment=64,
        )
        self.assertTrue(abi.has_valid_magic())

        handle = HandleSnapshot(
            magic=ABI_HANDLE_MAGIC,
            type_tag=0x0100,
            ownership=HandleOwnership.SHARED,
            flags=1,
            generation=7,
            pointer_label="0x0000000000000100",
            has_ref_count=True,
        )
        self.assertTrue(handle.has_valid_magic())
        self.assertEqual(handle.ownership, HandleOwnership.SHARED)

        ffi_desc = FfiTypeDescriptor(
            type_id=16,
            size=32,
            alignment=8,
            name="handle",
            c_type="hala_handle_t",
            rust_type="HalaHandle",
            python_type="HalaHandle",
        )
        self.assertEqual(ffi_desc.name, "handle")

        fallback_abi = abi_info_snapshot()
        self.assertTrue(fallback_abi.has_valid_magic())
        self.assertGreaterEqual(fallback_abi.alignment, 64)
        self.assertIsInstance(ffi_type_descriptors(), tuple)

        object_id = ObjectId.new(ObjectNamespace.ASSET)
        parsed_object_id = ObjectId.parse(object_id.to_hex())
        self.assertEqual(parsed_object_id, object_id)
        stable_ref = object_id.stable_ref().with_generation(7).with_fragment("render.outputs[0]")
        parsed_ref = StableRef.parse(str(stable_ref))
        self.assertEqual(parsed_ref.namespace, ObjectNamespace.ASSET)
        self.assertEqual(parsed_ref.generation, 7)
        self.assertEqual(parsed_ref.fragment, "render.outputs[0]")

        lifecycle = LifecycleMachine()
        lifecycle.transition(LifecycleState.INITIALIZING)
        lifecycle.transition(LifecycleState.READY)
        lifecycle.transition(LifecycleState.SUSPENDED)
        lifecycle.transition(LifecycleState.READY)
        self.assertEqual(lifecycle.state, LifecycleState.READY)
        self.assertEqual(lifecycle.revision, 4)
        lifecycle.fail(ErrorCode.INTERNAL)
        self.assertEqual(lifecycle.last_failure, ErrorCode.INTERNAL)

        current = SemanticVersion.parse("1.4.0")
        window = CompatibilityWindow(
            current=current,
            minimum_reader=SemanticVersion.parse("1.2.0"),
            minimum_writer=SemanticVersion.parse("1.3.0"),
        )
        self.assertEqual(window.classify_peer(current), CompatibilityLevel.EXACT)
        self.assertEqual(
            window.classify_peer(SemanticVersion.parse("1.5.0")),
            CompatibilityLevel.FORWARD_COMPATIBLE,
        )
        self.assertTrue(window.allows_reader(SemanticVersion.parse("1.2.1")))
        self.assertFalse(window.allows_writer(SemanticVersion.parse("1.5.0")))

        migration = MigrationTag(
            "scheduler.task-priority.v2",
            SemanticVersion.parse("1.3.0"),
            SemanticVersion.parse("1.4.0"),
            False,
        )
        self.assertEqual(migration.name, "scheduler.task-priority.v2")
        self.assertFalse(migration.is_breaking())
        self.assertEqual(ConfigValue.coerce("debug").as_text(), "debug")

    def test_python_runtime_execution_contracts_preserve_cancellation_outcomes(self):
        token = CancellationToken()
        token.check()

        success = execute_task(token, lambda active: 3 if not active.is_cancelled() else 0)
        self.assertIsInstance(success, TaskOutcome)
        self.assertEqual(success.kind, "success")
        self.assertEqual(success.value, 3)

        token.cancel()
        self.assertTrue(token.is_cancelled())
        cancelled = execute_task(token, lambda active: active.check())
        self.assertTrue(cancelled.is_cancelled())
        self.assertEqual(cancelled.error_code(), ErrorCode.CANCELLED)

    def test_runtime_ffi_snapshot_boundary_tracks_missing_header_symbols(self):
        runtime_contracts = foundation_manifest()["runtime_abi_contracts"]
        snapshot_contract = runtime_contracts["snapshot_contract"]
        ffi_snapshot = self._read_relative("rsrc/hala-common/src/ffi.rs")
        for header_name in ("hala_dtype.h", "hala_array.h", "hala_ops.h", "hala_linalg.h"):
            self.assertIn(header_name, ffi_snapshot)
        self.assertEqual(snapshot_contract["header_symbol_gaps"], {})

        for relative_path, symbols in snapshot_contract["header_symbol_gates"].items():
            header_text = self._read_relative(relative_path)
            for symbol in symbols:
                with self.subTest(header=relative_path, symbol=symbol):
                    self.assertIn(symbol, header_text)
                    self.assertIn(f"pub fn {symbol}", ffi_snapshot)

    def test_runtime_array_wrapper_blockers_track_view_slice_safety_gaps(self):
        runtime_contracts = foundation_manifest()["runtime_abi_contracts"]
        view_slice_gaps = runtime_contracts["snapshot_contract"]["view_slice_safety_gaps"]
        array_source = self._read_relative("rsrc/hala-common/src/array.rs")
        validate_body = array_source.split(
            "fn validate_f64_slice_export(arr: &ffi::hala_array_t, require_writeable: bool) -> HalaResult<usize> {",
            1,
        )[1].split("Ok(logical_len)", 1)[0]

        self.assertFalse(view_slice_gaps["as_slice_f64"]["requires_base_guard"])
        self.assertFalse(view_slice_gaps["as_slice_f64"]["requires_stride_guard"])
        self.assertFalse(view_slice_gaps["as_slice_f64"]["requires_contiguity_guard"])
        self.assertIn("arr.base", validate_body)
        self.assertIn("slice export rejects array views with non-null base", validate_body)
        self.assertIn("let actual = &arr.strides[..rank];", validate_body)
        self.assertIn("if !layout.is_contiguous_row_major()", validate_body)
        self.assertIn("HALA_FLAG_CONTIGUOUS", validate_body)

        self.assertFalse(view_slice_gaps["as_mut_slice_f64"]["requires_base_guard"])
        self.assertFalse(view_slice_gaps["as_mut_slice_f64"]["requires_stride_guard"])
        self.assertFalse(view_slice_gaps["as_mut_slice_f64"]["requires_contiguity_guard"])
        self.assertIn("validate_f64_slice_export(arr, false)?", array_source)
        self.assertIn("validate_f64_slice_export(arr, true)?", array_source)

    def test_python_native_bridge_tracks_topic02_abi_structs_and_signatures(self):
        native_types = self._read_relative("src/hala/backends/_native_types.py")
        clib_source = self._read_relative("src/hala/backends/_clib.py")

        self.assertIn("HALA_HANDLE_MAGIC = 0x48614C61", native_types)
        self.assertIn("HALA_ABI_VERSION_PACKED =", native_types)
        self.assertIn("HALA_HANDLE_CONTEXT = 0x0001", native_types)
        self.assertIn("HALA_HANDLE_PLUGIN = 0x0500", native_types)
        self.assertIn("HALA_FFI_HANDLE = 16", native_types)
        self.assertIn("HALA_FFI_PTR = 18", native_types)
        self.assertIn("class HalaAbiInfo(_ct.Structure):", native_types)
        self.assertIn("class HalaHandle(_ct.Structure):", native_types)
        self.assertIn("class HalaFfiTypeDesc(_ct.Structure):", native_types)
        self.assertIn("class HalaPluginDesc(_ct.Structure):", native_types)
        self.assertIn("HalaDestructorFn = _ct.CFUNCTYPE(None, _ct.c_void_p)", native_types)
        self.assertIn('_sig(lib, "hala_abi_info", [], POINTER(HalaAbiInfo))', clib_source)
        self.assertIn('_sig(lib, "hala_abi_check_compat", [POINTER(HalaAbiInfo)], c_int)', clib_source)
        self.assertIn('_sig(lib, "hala_abi_init", [])', clib_source)
        self.assertIn('_sig(lib, "hala_abi_shutdown", [])', clib_source)
        self.assertIn('_sig(lib, "hala_handle_create", [c_int, c_void_p], HalaHandle)', clib_source)
        self.assertIn('_sig(lib, "hala_handle_borrow", [c_int, c_void_p], HalaHandle)', clib_source)
        self.assertIn('_sig(lib, "hala_handle_share", [c_int, c_void_p, POINTER(c_int)], HalaHandle)', clib_source)
        self.assertIn('_sig(lib, "hala_handle_validate", [POINTER(HalaHandle), c_int], c_int)', clib_source)
        self.assertIn('_sig(lib, "hala_handle_deref", [POINTER(HalaHandle), c_int], c_void_p)', clib_source)
        self.assertIn('_sig(lib, "hala_handle_is_null", [POINTER(HalaHandle)], ctypes.c_bool)', clib_source)
        self.assertIn('_sig(lib, "hala_handle_type_name", [c_int], c_char_p)', clib_source)
        self.assertIn('_sig(lib, "hala_handle_register_destructor", [c_int, HalaDestructorFn], c_int)', clib_source)
        self.assertIn('_sig(lib, "hala_ffi_type_info", [c_int], POINTER(HalaFfiTypeDesc))', clib_source)
        self.assertIn('_sig(lib, "hala_ffi_type_count", [], c_int)', clib_source)
        self.assertIn('_sig(lib, "hala_plugin_load", [c_char_p], HalaHandle)', clib_source)
        self.assertIn('_sig(lib, "hala_plugin_unload", [POINTER(HalaHandle)])', clib_source)
        self.assertIn('_sig(lib, "hala_init", [])', clib_source)
        self.assertIn('_sig(lib, "hala_shutdown", [])', clib_source)
        self.assertIn('_sig(lib, "hala_version", [], c_char_p)', clib_source)
        self.assertIn("def _probe_abi_snapshot(lib):", clib_source)
        self.assertIn("def _hard_abi_mismatch_fields(surface_abi, core_abi):", clib_source)
        self.assertIn("def _select_library_bundle(surface_lib, core_lib):", clib_source)
        self.assertIn("warnings.warn(", clib_source)

    def test_rust_ffi_snapshot_tracks_topic02_handle_plugin_and_lifecycle_exports(self):
        ffi_snapshot = self._read_relative("rsrc/hala-common/src/ffi.rs")

        self.assertIn("pub const HALA_HANDLE_CONTEXT: hala_handle_type_t = 0x0001;", ffi_snapshot)
        self.assertIn("pub const HALA_HANDLE_PLUGIN: hala_handle_type_t = 0x0500;", ffi_snapshot)
        self.assertIn('pub const HALA_PLUGIN_ENTRY_NAME: &[u8] = b"hala_plugin_entry\\0";', ffi_snapshot)
        self.assertIn("pub type hala_destructor_fn", ffi_snapshot)
        self.assertIn("pub struct hala_plugin_desc_t", ffi_snapshot)
        self.assertIn("pub fn hala_abi_init();", ffi_snapshot)
        self.assertIn("pub fn hala_abi_shutdown();", ffi_snapshot)
        self.assertIn("pub fn hala_handle_borrow(type_: hala_handle_type_t, ptr: *mut c_void) -> hala_handle_t;", ffi_snapshot)
        self.assertIn("pub fn hala_handle_share(", ffi_snapshot)
        self.assertIn("pub fn hala_handle_type_name(type_: hala_handle_type_t) -> *const c_char;", ffi_snapshot)
        self.assertIn("pub fn hala_handle_register_destructor(", ffi_snapshot)
        self.assertIn("pub fn hala_plugin_load(path: *const c_char) -> hala_handle_t;", ffi_snapshot)
        self.assertIn("pub fn hala_plugin_unload(plugin_handle: *mut hala_handle_t);", ffi_snapshot)
        self.assertIn("pub fn hala_init();", ffi_snapshot)
        self.assertIn("pub fn hala_shutdown();", ffi_snapshot)
        self.assertIn("pub fn hala_version() -> *const c_char;", ffi_snapshot)

    def test_windows_packaging_build_graph_and_gate_scripts_stay_aligned(self):
        cmake_root = self._read_relative("CMakeLists.txt")
        cmake_python = self._read_relative("cmake/HalaPython.cmake")
        setup_source = self._read_relative("setup.py")
        installed_smoke = self._read_relative("ops/scripts/run_phase1_installed_package_smoke.ps1")
        regression_gate = self._read_relative("ops/scripts/run_phase1_windows_regression_gate.ps1")

        self.assertEqual(len(re.findall(r"install\(TARGETS hala_core\b", cmake_root)), 2)
        self.assertEqual(len(re.findall(r"install\(TARGETS hala_c\b", cmake_root)), 2)
        self.assertIn(
            'hala_apply_python_output_dirs(hala_core "${HALA_PYTHON_ARTIFACT_DIR}")',
            cmake_root,
        )
        self.assertIn(
            'hala_apply_python_output_dirs(hala_c "${HALA_PYTHON_ARTIFACT_DIR}")',
            cmake_root,
        )
        self.assertIn("function(hala_apply_python_output_dirs target output_dir)", cmake_python)
        self.assertIn("hala_collect_mingw_runtime_dlls(_hala_runtime_dlls)", cmake_python)
        self.assertIn('copy_if_different "${_hala_runtime_dll}" "${output_dir}"', cmake_python)

        self.assertIn("_prune_cache_artifacts(build_lib)", setup_source)
        self.assertIn("data_files=_resource_data_files()", setup_source)
        self.assertIn('"hala/control/assets"', setup_source)
        self.assertIn('_copy_source_package_json_tree(build_lib, Path("src") / "hala")', setup_source)
        self.assertIn('"bdist_wheel": CleanBdistWheel', setup_source)
        self.assertIn(
            "def _find_cmake_compiler_executable(cls, language: str) -> str | None:",
            setup_source,
        )
        self.assertIn('cmake_args.append(f"-DCMAKE_C_COMPILER={c_compiler}")', setup_source)
        self.assertIn('cmake_args.append(f"-DCMAKE_CXX_COMPILER={cxx_compiler}")', setup_source)
        self.assertIn('build_env.setdefault("CC", c_compiler)', setup_source)
        self.assertIn('build_env.setdefault("CXX", cxx_compiler)', setup_source)
        self.assertIn("extdir.mkdir(parents=True, exist_ok=True)", setup_source)
        self.assertIn("self._remove_expected_artifacts(extdir, ext_fullpath.name)", setup_source)
        self.assertIn("python_artifact_dir = self._resolve_python_artifact_dir(build_temp)", setup_source)
        self.assertIn("python_artifact_dir.mkdir(parents=True, exist_ok=True)", setup_source)
        self.assertIn("def _resolve_python_artifact_dir(build_temp: Path) -> Path:", setup_source)
        self.assertIn('return build_temp / "python-artifacts"', setup_source)
        self.assertIn("*self._cmake_output_args(python_artifact_dir, native_archive_dir)", setup_source)
        self.assertIn('f"-DHALA_PYTHON_PACKAGE_DIR={python_artifact_dir}"', setup_source)
        self.assertIn('CMAKE_C_COMPILER:STRING', setup_source)
        self.assertIn('CMAKE_CXX_COMPILER:STRING', setup_source)
        self.assertIn('requested_generator = os.environ.get("CMAKE_GENERATOR")', setup_source)
        self.assertIn('self._is_mingw_toolchain(c_compiler, cxx_compiler)', setup_source)
        self.assertIn('if ninja_executable:', setup_source)
        self.assertIn('elif self._is_mingw_toolchain(c_compiler, cxx_compiler):', setup_source)
        self.assertIn('["-G", "Ninja", f"-DCMAKE_MAKE_PROGRAM={ninja_executable}"]', setup_source)
        self.assertIn('["-G", "MinGW Makefiles"]', setup_source)
        self.assertIn("def _resolve_cmake_build_temp_root(", setup_source)
        self.assertIn('HALA_CMAKE_BUILD_ROOT', setup_source)
        self.assertIn('if sys.platform == "win32" and self.dist_info_dir:', setup_source)
        self.assertIn("self.dist_info_dir = None", setup_source)
        self.assertIn('Path(__file__).resolve().parent / ".tmp" / "wheel"', setup_source)
        self.assertIn('mingw32-make.exe', setup_source)
        self.assertIn("def _remove_expected_artifacts(cls, dest_dir: Path, ext_filename: str):", setup_source)
        self.assertIn("def _expected_artifact_candidates(cls, ext_filename: str):", setup_source)
        self.assertIn("def _find_mingw_make_executable(cls, *compiler_paths: str | None) -> str | None:", setup_source)
        self.assertNotIn("shutil.rmtree(build_root", setup_source)

        self.assertIn('"site-packages" in package_file.parts', installed_smoke)
        self.assertIn('"source_tree_like_path"', installed_smoke)
        self.assertIn('"backend_probe"', installed_smoke)
        self.assertIn('"foundation_probe"', installed_smoke)
        self.assertIn('"result_contracts"', installed_smoke)
        self.assertIn('"least_squares_result"', installed_smoke)
        self.assertIn('"hala.linalg.LeastSquaresResult"', installed_smoke)
        self.assertIn('"hala.sparse.IterativeSolveResult"', installed_smoke)
        self.assertIn('"fft_foundation"', installed_smoke)
        self.assertIn('"geometry_foundation"', installed_smoke)
        self.assertIn('"--system-site-packages"', installed_smoke)
        self.assertIn('"--no-deps"', installed_smoke)
        self.assertIn('PIP_PROGRESS_BAR = "off"', installed_smoke)
        self.assertIn("missing phase1 foundation keys from installed package", installed_smoke)
        self.assertIn('"classic_control_probe"', installed_smoke)
        self.assertIn('"bio_sequence_probe"', installed_smoke)
        self.assertIn('"result_contract_probe"', installed_smoke)
        self.assertIn('"foundation_runtime_probe"', installed_smoke)
        self.assertIn('"geometry_packet"', installed_smoke)
        self.assertIn('"parallel_scheduler_packet"', installed_smoke)
        self.assertIn('"circuit_packet"', installed_smoke)
        self.assertIn('"quantum_packet"', installed_smoke)
        self.assertIn('"robotics_packet"', installed_smoke)
        self.assertIn('"dense_linalg_packet"', installed_smoke)
        self.assertIn('"-m", "pip", "wheel"', installed_smoke)
        self.assertIn("Get-LatestRepoInputTimestamp", installed_smoke)
        self.assertIn("requestedWheelPathWasStale", installed_smoke)
        self.assertIn("requestedWheelPathTriggeredRepoRefresh", installed_smoke)
        self.assertIn("function Remove-DistWheelOutputs", installed_smoke)
        self.assertIn("$staleDistWheelPaths = Remove-DistWheelOutputs -DistDir $distDir", installed_smoke)
        self.assertIn("removedDistWheelPaths", installed_smoke)
        self.assertIn("primaryWheelNeedsFallback", installed_smoke)
        self.assertIn("def _resolve_packaged_file(raw_path, *, module_root=None):", installed_smoke)
        self.assertIn("def _require_packaged_files(paths, label, *, module_root=None):", installed_smoke)
        self.assertIn('step("numeric_float_model_probe", numeric_float_model_probe)', installed_smoke)
        self.assertIn('step("stats_foundation_probe", stats_foundation_probe)', installed_smoke)
        self.assertIn(
            'step("dense_linalg_foundation_probe", dense_linalg_foundation_probe)',
            installed_smoke,
        )
        self.assertIn(
            'step("geometry_foundation_probe", geometry_foundation_probe)',
            installed_smoke,
        )
        self.assertIn(
            'step("circuit_foundation_probe", circuit_foundation_probe)',
            installed_smoke,
        )
        self.assertIn(
            'step("quantum_foundation_probe", quantum_foundation_probe)',
            installed_smoke,
        )
        self.assertIn(
            'step("robotics_kinematics_foundation_probe", robotics_kinematics_foundation_probe)',
            installed_smoke,
        )
        self.assertIn(
            'step("parallel_scheduler_foundation_probe", parallel_scheduler_foundation_probe)',
            installed_smoke,
        )
        self.assertIn('step("result_contract_probe", result_contract_probe)', installed_smoke)
        self.assertIn(
            '"base_executable"',
            installed_smoke,
        )
        self.assertIn(
            "VenvSeedPython:",
            installed_smoke,
        )
        self.assertIn(
            "requested dist wheel matches the current packaged Python surface and will be snapshotted as provided",
            installed_smoke,
        )
        self.assertIn(
            "requested dist wheel predates repo inputs; rebuilding from source",
            installed_smoke,
        )
        self.assertIn(
            "requested wheel path predates repo inputs; using latest fresh dist wheel",
            installed_smoke,
        )
        self.assertIn(
            "requested wheel path predates repo inputs; using freshly rebuilt dist wheel",
            installed_smoke,
        )
        self.assertIn(
            "requested wheel path matches the current packaged Python surface and will be snapshotted as provided",
            installed_smoke,
        )
        self.assertIn(
            "requested wheel path is missing current packaged Python surface entries; using latest fresh dist wheel",
            installed_smoke,
        )
        self.assertIn(
            "requested wheel path is missing current packaged Python surface entries; using freshly rebuilt dist wheel",
            installed_smoke,
        )
        self.assertIn(
            "requested wheel path predates repo inputs but will be used as provided",
            installed_smoke,
        )
        self.assertIn(
            "latest dist wheel predates repo inputs; rebuilding a fresh dist wheel before snapshotting",
            installed_smoke,
        )
        self.assertIn(
            "latest dist wheel matches the current packaged Python surface and will be snapshotted as provided",
            installed_smoke,
        )
        self.assertIn(
            "default lane06 path builds a fresh dist wheel before snapshotting",
            installed_smoke,
        )
        self.assertIn(
            "setup.py bdist_wheel",
            installed_smoke,
        )
        self.assertIn(
            "Wheel install failed in the clean venv, including the cached retry.",
            installed_smoke,
        )
        self.assertIn(
            "wheel_install_selected_strategy",
            installed_smoke,
        )
        self.assertIn(
            "cached pip retry",
            installed_smoke,
        )

        self.assertIn("tests.test_phase1_runtime_abi", regression_gate)
        self.assertIn('"site-packages" in package_file.parts', regression_gate)
        self.assertIn("contract replay did not import hala from site-packages", regression_gate)
        self.assertIn("phase1 contract bundle failed against the installed wheel", regression_gate)

    def test_rust_ffi_snapshot_matches_phase1_header_shape_and_signatures(self):
        header = (ROOT / "csrc" / "include" / "hala_array.h").read_text(encoding="utf-8")
        abi_header = (ROOT / "csrc" / "include" / "hala_abi.h").read_text(encoding="utf-8")
        mempool_header = (ROOT / "csrc" / "include" / "hala_mempool.h").read_text(encoding="utf-8")
        ops_header = (ROOT / "csrc" / "include" / "hala_ops.h").read_text(encoding="utf-8")
        linalg_header = (ROOT / "csrc" / "include" / "hala_linalg.h").read_text(encoding="utf-8")
        ffi_snapshot = (ROOT / "rsrc" / "hala-common" / "src" / "ffi.rs").read_text(encoding="utf-8")
        rust_wrapper = (ROOT / "rsrc" / "hala-common" / "src" / "array.rs").read_text(encoding="utf-8")

        self.assertIn("int64_t         shape[HALA_MAX_NDIM];", header)
        self.assertIn("int64_t         strides[HALA_MAX_NDIM];", header)
        self.assertIn("struct hala_array* base;", header)

        self.assertIn("pub const HALA_MAX_NDIM: usize = 32;", ffi_snapshot)
        self.assertIn("pub const HALA_HANDLE_MAGIC: u32 = 0x48614C61;", ffi_snapshot)
        self.assertIn("pub shape: [i64; HALA_MAX_NDIM],", ffi_snapshot)
        self.assertIn("pub strides: [i64; HALA_MAX_NDIM],", ffi_snapshot)
        self.assertIn("pub base: *mut hala_array_t,", ffi_snapshot)
        self.assertNotIn("pub shape: *mut i64,", ffi_snapshot)
        self.assertNotIn("pub strides: *mut i64,", ffi_snapshot)
        self.assertIn("} hala_abi_info_t;", abi_header)
        self.assertIn("} hala_handle_t;", abi_header)
        self.assertIn("} hala_ffi_type_desc_t;", abi_header)
        self.assertIn("} hala_device_lease_t;", mempool_header)
        self.assertIn("} hala_frag_stats_t;", mempool_header)
        self.assertIn("pub struct hala_abi_info_t", ffi_snapshot)
        self.assertIn("pub struct hala_handle_t", ffi_snapshot)
        self.assertIn("pub struct hala_ffi_type_desc_t", ffi_snapshot)
        self.assertIn("pub struct hala_device_lease_t", ffi_snapshot)
        self.assertIn("pub struct hala_frag_stats_t", ffi_snapshot)

        self.assertIn(
            "hala_array_full(int32_t ndim, const int64_t* shape, hala_dtype_t dtype, const void* value)",
            header,
        )
        self.assertIn("pub fn hala_array_full(", ffi_snapshot)
        self.assertIn("value: *const c_void,", ffi_snapshot)
        self.assertIn("&value as *const f64 as *const libc::c_void", rust_wrapper)

        self.assertIn(
            "hala_array_slice(hala_array_t* arr, int32_t axis, int64_t start, int64_t stop, int64_t step)",
            header,
        )
        self.assertRegex(
            ffi_snapshot,
            re.compile(
                r"pub fn hala_array_slice\(\s*arr: \*mut hala_array_t,\s*axis: i32,\s*start: i64,\s*stop: i64,\s*step: i64,\s*\)",
                re.MULTILINE,
            ),
        )

        self.assertIn(
            "HALA_EXPORT hala_array_t* hala_sum(const hala_array_t* a, int32_t axis, bool keepdims);",
            ops_header,
        )
        self.assertIn(
            "HALA_EXPORT hala_array_t* hala_mean(const hala_array_t* a, int32_t axis, bool keepdims);",
            ops_header,
        )
        self.assertIn(
            "HALA_EXPORT hala_array_t* hala_min_reduce(const hala_array_t* a, int32_t axis, bool keepdims);",
            ops_header,
        )
        self.assertIn(
            "HALA_EXPORT hala_array_t* hala_max_reduce(const hala_array_t* a, int32_t axis, bool keepdims);",
            ops_header,
        )
        self.assertIn("pub fn hala_sum(a: *const hala_array_t, axis: c_int, keepdims: bool)", ffi_snapshot)
        self.assertIn("pub fn hala_mean(a: *const hala_array_t, axis: c_int, keepdims: bool)", ffi_snapshot)
        self.assertIn(
            "pub fn hala_min_reduce(a: *const hala_array_t, axis: c_int, keepdims: bool)",
            ffi_snapshot,
        )
        self.assertIn(
            "pub fn hala_max_reduce(a: *const hala_array_t, axis: c_int, keepdims: bool)",
            ffi_snapshot,
        )
        self.assertIn("ffi::hala_sum(self.as_ptr(), axis, false)", rust_wrapper)
        self.assertIn("ffi::hala_mean(self.as_ptr(), axis, false)", rust_wrapper)
        self.assertIn("ffi::hala_min_reduce(self.as_ptr(), axis, false)", rust_wrapper)
        self.assertIn("ffi::hala_max_reduce(self.as_ptr(), axis, false)", rust_wrapper)

        self.assertIn(
            "HALA_EXPORT hala_array_t* hala_dot(const hala_array_t* a, const hala_array_t* b);",
            ops_header,
        )
        self.assertIn(
            "pub fn hala_dot(a: *const hala_array_t, b: *const hala_array_t) -> *mut hala_array_t;",
            ffi_snapshot,
        )
        self.assertIn("pub fn dot(&self, other: &HalaArray) -> HalaResult<Self>", rust_wrapper)

        self.assertIn("int64_t*      piv;", linalg_header)
        self.assertIn("int32_t       n_swaps;", linalg_header)
        self.assertIn("pub piv: *mut i64,", ffi_snapshot)
        self.assertIn("pub n_swaps: i32,", ffi_snapshot)

    def test_runtime_and_descriptor_docs_exist(self):
        runtime_doc = ROOT / "docs" / "phase1" / "runtime_abi_contracts.md"
        descriptor_doc = ROOT / "docs" / "phase1" / "descriptor_contracts.md"

        self.assertTrue(runtime_doc.is_file())
        self.assertTrue(descriptor_doc.is_file())
        self.assertIn("P1-RUNTIME-ABI-001", runtime_doc.read_text(encoding="utf-8"))
        self.assertIn("P1-DESCRIPTORS-001", descriptor_doc.read_text(encoding="utf-8"))

    def test_native_runtime_abi_memory_surface_is_wired_into_public_headers_and_install_surface(self):
        runtime_doc = self._read_relative("docs/phase1/runtime_abi_contracts.md")
        umbrella_header = self._read_relative("csrc/include/hala.h")
        platform_header = self._read_relative("csrc/include/hala_platform.h")
        runtime_header = self._read_relative("csrc/include/hala_runtime.h")
        abi_header = self._read_relative("csrc/include/hala_abi.h")
        memory_header = self._read_relative("csrc/include/hala_memory.h")
        mempool_header = self._read_relative("csrc/include/hala_mempool.h")
        runtime_test = self._read_relative("csrc/tests/test_runtime.c")
        abi_test = self._read_relative("csrc/tests/test_abi.c")
        mempool_test = self._read_relative("csrc/tests/test_mempool.c")
        header_surface_test = self._read_relative("csrc/tests/test_hala_header_surface.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_runtime.h"', umbrella_header)
        self.assertIn('#include "hala_abi.h"', umbrella_header)
        self.assertIn('#include "hala_memory.h"', umbrella_header)
        self.assertIn('#include "hala_mempool.h"', umbrella_header)

        self.assertIn("typedef int32_t hala_status_t;", platform_header)
        self.assertIn("hala_status_type_is_i32_", platform_header)
        self.assertIn("Topic 01", runtime_header)
        self.assertIn("Topic 02", abi_header)
        self.assertIn("Topic 03", mempool_header)
        self.assertIn("Aligned allocation, memory pools, and allocation tracking.", memory_header)

        self.assertIn('#include "hala_runtime.h"', runtime_test)
        self.assertIn('#include "hala.h"', abi_test)
        self.assertIn('#include "hala.h"', mempool_test)
        self.assertIn("hala_abi_info()", header_surface_test)
        self.assertIn("hala_abi_check_compat(abi_info)", header_surface_test)
        self.assertIn("hala_global_lease_manager()", header_surface_test)
        self.assertIn("hala_mempool_capture_global_stats(&stats)", header_surface_test)

        self.assertIn("csrc/tests/test_runtime.c", cmake_root)
        self.assertIn("csrc/tests/test_abi.c", cmake_root)
        self.assertIn("csrc/tests/test_mempool.c", cmake_root)
        self.assertIn("csrc/tests/test_hala_header_surface.c", cmake_root)
        self.assertIn("install(DIRECTORY csrc/include/ DESTINATION include)", cmake_root)

        self.assertIn("`csrc/include/hala.h`", runtime_doc)
        self.assertIn("`csrc/include/hala_runtime.h`", runtime_doc)
        self.assertIn("`csrc/include/hala_abi.h`", runtime_doc)
        self.assertIn("`csrc/include/hala_mempool.h`", runtime_doc)
        self.assertIn("`hala_status_t`", runtime_doc)
        self.assertIn("`csrc/tests/test_runtime.c`", runtime_doc)
        self.assertIn("`csrc/tests/test_abi.c`", runtime_doc)
        self.assertIn("`csrc/tests/test_mempool.c`", runtime_doc)

    def test_handle_generation_guards_keep_stale_copy_rejection_executable(self):
        runtime_doc = self._read_relative("docs/phase1/runtime_abi_contracts.md")
        abi_header = self._read_relative("csrc/include/hala_abi.h")
        abi_source = self._read_relative("csrc/core/hala_abi.c")
        abi_test = self._read_relative("csrc/tests/test_abi.c")
        array_test = self._read_relative("csrc/tests/test_array.c")

        self.assertIn("`hala_handle_t.generation` is a live-handle token", runtime_doc)
        self.assertIn("`hala_handle_validate()` must reject stale copied handles", runtime_doc)
        self.assertIn("generation is a live-handle token", abi_header)
        self.assertIn("checks magic, type tag, and that the generation token", abi_header)
        self.assertIn("g_live_handle_generations", abi_source)
        self.assertIn("hala_handle_generation_is_live", abi_source)
        self.assertIn("hala_register_live_generation", abi_source)
        self.assertIn("hala_unregister_live_generation", abi_source)
        self.assertIn("handle_stale_copy_is_rejected_after_release", abi_test)
        self.assertIn("borrowed_handle_stale_copy_is_rejected_after_release", abi_test)
        self.assertIn(
            "shared_handle_stale_copy_rejects_generation_but_independent_handle_survives",
            abi_test,
        )
        self.assertIn("device_buffer_stale_copy_is_rejected_after_release", array_test)

    def test_plugin_loader_smoke_surface_is_wired_into_topic02_abi_contracts(self):
        runtime_doc = self._read_relative("docs/phase1/runtime_abi_contracts.md")
        root_cmake = self._read_relative("CMakeLists.txt")
        tests_cmake = self._read_relative("csrc/tests/CMakeLists.txt")
        plugin_fixture = self._read_relative("csrc/tests/test_plugin_fixture.c")
        bad_plugin_fixture = self._read_relative("csrc/tests/test_plugin_bad_abi_fixture.c")
        plugin_loader = self._read_relative("csrc/tests/test_plugin_loader.c")

        self.assertIn("`test_plugin_loader.c`", runtime_doc)
        self.assertIn("plugin-loader smoke surfaces", runtime_doc)
        self.assertIn("csrc/tests/test_plugin_loader.c", root_cmake)
        self.assertIn("add_library(test_plugin_fixture SHARED", root_cmake)
        self.assertIn("add_library(test_plugin_bad_abi_fixture SHARED", root_cmake)
        self.assertIn('HALA_TEST_PLUGIN_FIXTURE_PATH="$<TARGET_FILE:test_plugin_fixture>"', root_cmake)
        self.assertIn("add_executable(test_plugin_loader test_plugin_loader.c)", tests_cmake)
        self.assertIn('HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH="$<TARGET_FILE:test_plugin_bad_abi_fixture>"', tests_cmake)
        self.assertIn("hala_plugin_entry", plugin_fixture)
        self.assertIn("HALA_ABI_VERSION_PACKED", plugin_fixture)
        self.assertIn("hala_plugin_entry", bad_plugin_fixture)
        self.assertIn("HALA_ABI_VERSION_MAJOR + 1", bad_plugin_fixture)
        self.assertIn("hala_plugin_load(HALA_TEST_PLUGIN_FIXTURE_PATH)", plugin_loader)
        self.assertIn("hala_plugin_load(HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH)", plugin_loader)
        self.assertIn("hala_plugin_unload(&plugin)", plugin_loader)

    def test_runtime_abi_native_subdir_cmake_keeps_runtime_abi_memory_tests_in_lockstep(self):
        tests_cmake = self._read_relative("csrc/tests/CMakeLists.txt")

        self.assertIn("add_executable(test_runtime test_runtime.c)", tests_cmake)
        self.assertIn("add_executable(test_abi test_abi.c)", tests_cmake)
        self.assertIn("add_executable(test_mempool test_mempool.c)", tests_cmake)
        self.assertIn(
            "add_executable(test_hala_header_surface test_hala_header_surface.c)",
            tests_cmake,
        )
        self.assertIn("target_link_libraries(test_runtime PRIVATE hala_core", tests_cmake)
        self.assertIn("target_link_libraries(test_abi PRIVATE hala_core", tests_cmake)
        self.assertIn("target_link_libraries(test_mempool PRIVATE hala_core", tests_cmake)
        self.assertIn(
            "target_link_libraries(test_hala_header_surface PRIVATE hala_core",
            tests_cmake,
        )

    def test_native_em_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        em_header = self._read_relative("csrc/include/hala_em.h")
        em_freeze_header = self._read_relative("csrc/include/hala_em_freeze.h")
        em_test = self._read_relative("csrc/legacy/em/test_hala_em_freeze.c")
        em_deep_test = self._read_relative("csrc/legacy/em/hala_em_freeze_test.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_em.h"', umbrella_header)
        self.assertIn('#include "hala_em_freeze.h"', em_header)
        self.assertIn('../legacy/em/hala_em_freeze.h', em_freeze_header)
        self.assertIn('#include "hala_em.h"', em_test)
        self.assertIn('#include "hala_em.h"', em_deep_test)
        self.assertIn("csrc/legacy/em/hala_em_freeze.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/em/hala_em_freeze.h DESTINATION legacy/em)",
            cmake_root,
        )

    def test_native_control_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        control_header = self._read_relative("csrc/include/hala_control.h")
        control_freeze_header = self._read_relative("csrc/include/hala_control_classic_freeze.h")
        control_test = self._read_relative("csrc/legacy/control/test_hala_control_classic_freeze.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_control.h"', umbrella_header)
        self.assertIn('#include "hala_control_classic_freeze.h"', control_header)
        self.assertIn("../legacy/control/hala_control_classic_freeze.h", control_freeze_header)
        self.assertIn('#include "hala_control.h"', control_test)
        self.assertIn("csrc/legacy/control/hala_control_classic_freeze.c", cmake_root)
        self.assertIn("csrc/legacy/control/test_hala_control_classic_freeze.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/control/hala_control_classic_freeze.h DESTINATION legacy/control)",
            cmake_root,
        )

    def test_native_gis_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        gis_header = self._read_relative("csrc/include/hala_gis.h")
        gis_crs_header = self._read_relative("csrc/include/hala_gis_crs.h")
        gis_test = self._read_relative("csrc/legacy/gis/test_hala_gis_crs.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_gis.h"', umbrella_header)
        self.assertIn('#include "hala_gis_crs.h"', gis_header)
        self.assertIn("../legacy/gis/hala_gis_crs.h", gis_crs_header)
        self.assertIn('#include "hala_gis.h"', gis_test)
        self.assertIn("csrc/legacy/gis/hala_gis_crs.c", cmake_root)
        self.assertIn("csrc/legacy/gis/test_hala_gis_crs.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/gis/hala_gis_crs.h DESTINATION legacy/gis)",
            cmake_root,
        )

    def test_native_circuit_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        circuit_header = self._read_relative("csrc/include/hala_circuit.h")
        circuit_schematic_header = self._read_relative("csrc/include/hala_circuit_schematic.h")
        circuit_test = self._read_relative("csrc/legacy/circuit/test_hala_circuit_schematic.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_circuit.h"', umbrella_header)
        self.assertIn('#include "hala_circuit_schematic.h"', circuit_header)
        self.assertIn("../legacy/circuit/hala_circuit_schematic.h", circuit_schematic_header)
        self.assertIn('#include "hala_circuit.h"', circuit_test)
        self.assertIn("csrc/legacy/circuit/hala_circuit_schematic.c", cmake_root)
        self.assertIn("csrc/legacy/circuit/test_hala_circuit_schematic.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/circuit/hala_circuit_schematic.h DESTINATION legacy/circuit)",
            cmake_root,
        )

    def test_native_graph_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        graph_header = self._read_relative("csrc/include/hala_graph.h")
        graph_freeze_header = self._read_relative("csrc/include/hala_graph_freeze.h")
        graph_test = self._read_relative("csrc/legacy/graph/test_hala_graph_freeze.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_graph.h"', umbrella_header)
        self.assertIn('#include "hala_graph_freeze.h"', graph_header)
        self.assertIn("../legacy/graph/hala_graph_freeze.h", graph_freeze_header)
        self.assertIn('#include "hala_graph.h"', graph_test)
        self.assertIn("csrc/legacy/graph/hala_graph_freeze.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/graph/hala_graph_freeze.h DESTINATION legacy/graph)",
            cmake_root,
        )

    def test_native_quantum_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        quantum_header = self._read_relative("csrc/include/hala_quantum.h")
        quantum_state_header = self._read_relative("csrc/include/hala_quantum_state.h")
        quantum_test = self._read_relative("csrc/legacy/quantum/test_hala_quantum_state.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_quantum.h"', umbrella_header)
        self.assertIn('#include "hala_quantum_state.h"', quantum_header)
        self.assertIn("../legacy/quantum/hala_quantum_state.h", quantum_state_header)
        self.assertIn('#include "hala_quantum.h"', quantum_test)
        self.assertIn("csrc/legacy/quantum/hala_quantum_state.c", cmake_root)
        self.assertIn("csrc/legacy/quantum/test_hala_quantum_state.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/quantum/hala_quantum_state.h DESTINATION legacy/quantum)",
            cmake_root,
        )

    def test_native_robotics_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        robotics_header = self._read_relative("csrc/include/hala_robotics.h")
        robotics_kinematics_header = self._read_relative("csrc/include/hala_robotics_kinematics.h")
        robotics_test = self._read_relative("csrc/legacy/robotics/test_hala_robotics_kinematics.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_robotics.h"', umbrella_header)
        self.assertIn('#include "hala_robotics_kinematics.h"', robotics_header)
        self.assertIn("../legacy/robotics/hala_robotics_kinematics.h", robotics_kinematics_header)
        self.assertIn('#include "hala_robotics.h"', robotics_test)
        self.assertIn("csrc/legacy/robotics/hala_robotics_kinematics.c", cmake_root)
        self.assertIn("csrc/legacy/robotics/test_hala_robotics_kinematics.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/robotics/hala_robotics_kinematics.h DESTINATION legacy/robotics)",
            cmake_root,
        )

    def test_native_physics_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        physics_header = self._read_relative("csrc/include/hala_physics.h")
        physics_fv_header = self._read_relative("csrc/include/hala_physics_finite_volume.h")
        physics_test = self._read_relative("csrc/legacy/physics/test_hala_physics_finite_volume.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_physics.h"', umbrella_header)
        self.assertIn('#include "hala_physics_finite_volume.h"', physics_header)
        self.assertIn("../legacy/physics/hala_physics_finite_volume.h", physics_fv_header)
        self.assertIn('#include "hala_physics.h"', physics_test)
        self.assertIn("csrc/legacy/physics/hala_physics_finite_volume.c", cmake_root)
        self.assertIn("csrc/legacy/physics/test_hala_physics_finite_volume.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/physics/hala_physics_finite_volume.h DESTINATION legacy/physics)",
            cmake_root,
        )

    def test_native_fem_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        fem_header = self._read_relative("csrc/include/hala_fem.h")
        fem_freeze_header = self._read_relative("csrc/include/hala_fem_variational_freeze.h")
        fem_test = self._read_relative("csrc/legacy/fem/test_hala_fem_variational_freeze.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_fem.h"', umbrella_header)
        self.assertIn('#include "hala_fem_variational_freeze.h"', fem_header)
        self.assertIn("../legacy/fem/hala_fem_variational_freeze.h", fem_freeze_header)
        self.assertIn('#include "hala_fem.h"', fem_test)
        self.assertIn("csrc/legacy/fem/hala_fem_variational_freeze.c", cmake_root)
        self.assertIn("csrc/legacy/fem/test_hala_fem_variational_freeze.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/fem/hala_fem_variational_freeze.h DESTINATION legacy/fem)",
            cmake_root,
        )

    def test_native_text_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        text_header = self._read_relative("csrc/include/hala_text.h")
        text_intake_header = self._read_relative("csrc/include/hala_text_intake.h")
        text_test = self._read_relative("csrc/legacy/text/test_hala_text_intake.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_text.h"', umbrella_header)
        self.assertIn('#include "hala_text_intake.h"', text_header)
        self.assertIn("../legacy/text/hala_text_intake.h", text_intake_header)
        self.assertIn('#include "hala_text.h"', text_test)
        self.assertIn("csrc/legacy/text/hala_text_intake.c", cmake_root)
        self.assertIn("csrc/legacy/text/test_hala_text_intake.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/text/hala_text_intake.h DESTINATION legacy/text)",
            cmake_root,
        )

    def test_native_visualization_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        visualization_header = self._read_relative("csrc/include/hala_visualization.h")
        visualization_2d_header = self._read_relative("csrc/include/hala_visualization_2d.h")
        visualization_test = self._read_relative("csrc/legacy/visualization/test_hala_visualization_2d.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_visualization.h"', umbrella_header)
        self.assertIn('#include "hala_visualization_2d.h"', visualization_header)
        self.assertIn("../legacy/visualization/hala_visualization_2d_contract.h", visualization_2d_header)
        self.assertIn('#include "hala_visualization.h"', visualization_test)
        self.assertIn("csrc/legacy/visualization/hala_visualization_2d_contract.c", cmake_root)
        self.assertIn("csrc/legacy/visualization/test_hala_visualization_2d.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/visualization/hala_visualization_2d_contract.h DESTINATION legacy/visualization)",
            cmake_root,
        )

    def test_native_bio_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        bio_header = self._read_relative("csrc/include/hala_bio.h")
        bio_io_index_header = self._read_relative("csrc/include/hala_bio_io_index.h")
        bio_test = self._read_relative("csrc/legacy/bio/test_hala_bio_io_index.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_bio.h"', umbrella_header)
        self.assertIn('#include "hala_bio_io_index.h"', bio_header)
        self.assertIn("../legacy/bio/hala_bio_io_index.h", bio_io_index_header)
        self.assertIn('#include "hala_bio.h"', bio_test)
        self.assertIn("csrc/legacy/bio/hala_bio_io_index.c", cmake_root)
        self.assertIn("csrc/legacy/bio/test_hala_bio_io_index.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/bio/hala_bio_io_index.h DESTINATION legacy/bio)",
            cmake_root,
        )

    def test_native_finance_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        finance_header = self._read_relative("csrc/include/hala_finance.h")
        finance_market_data_header = self._read_relative("csrc/include/hala_finance_market_data.h")
        finance_test = self._read_relative("csrc/legacy/finance/test_hala_finance_market_data.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_finance.h"', umbrella_header)
        self.assertIn('#include "hala_finance_market_data.h"', finance_header)
        self.assertIn("../legacy/finance/hala_finance_market_data.h", finance_market_data_header)
        self.assertIn('#include "hala_finance.h"', finance_test)
        self.assertIn("csrc/legacy/finance/hala_finance_market_data.c", cmake_root)
        self.assertIn("csrc/legacy/finance/test_hala_finance_market_data.c", cmake_root)
        self.assertIn('test_name STREQUAL "test_hala_finance_market_data" OR', cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/finance/hala_finance_market_data.h DESTINATION legacy/finance)",
            cmake_root,
        )

    def test_native_simulate_surface_is_wired_into_public_headers_and_legacy_library(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        simulate_header = self._read_relative("csrc/include/hala_simulate.h")
        simulate_freeze_header = self._read_relative("csrc/include/hala_simulate_blockdiag_freeze.h")
        simulate_test = self._read_relative("csrc/legacy/simulate/test_hala_simulate_blockdiag_freeze.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_simulate.h"', umbrella_header)
        self.assertIn('#include "hala_simulate_blockdiag_freeze.h"', simulate_header)
        self.assertIn("../legacy/simulate/hala_simulate_blockdiag_freeze.h", simulate_freeze_header)
        self.assertIn('#include "hala_simulate.h"', simulate_test)
        self.assertIn("csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c", cmake_root)
        self.assertIn("csrc/legacy/simulate/test_hala_simulate_blockdiag_freeze.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/legacy/simulate/hala_simulate_blockdiag_freeze.h DESTINATION legacy/simulate)",
            cmake_root,
        )

    def test_native_scheduler_surface_is_wired_into_public_headers_and_install_surface(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        parallel_header = self._read_relative("csrc/include/hala_parallel.h")
        scheduler_header = self._read_relative("csrc/include/hala_parallel_scheduler.h")
        scheduler_test = self._read_relative("csrc/tests/test_task_scheduler.c")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala_parallel.h"', umbrella_header)
        self.assertIn('#include "hala_parallel_scheduler.h"', parallel_header)
        self.assertIn("../accel/task_scheduler.h", scheduler_header)
        self.assertIn('#include "hala_parallel.h"', scheduler_test)
        self.assertIn("add_library(hala_scheduler STATIC ${HALA_SCHEDULER_SOURCES})", cmake_root)
        self.assertIn("csrc/tests/test_task_scheduler.c", cmake_root)
        self.assertIn(
            "install(FILES csrc/accel/task_scheduler.h DESTINATION accel)",
            cmake_root,
        )

    def test_shell_delivery_and_offline_distribution_build_graph_stays_wired(self):
        umbrella_header = self._read_relative("csrc/include/hala_shell.h")
        delivery_header = self._read_relative("csrc/include/hala/shell/delivery_registry.h")
        offline_header = self._read_relative("csrc/include/hala/shell/offline_distribution_registry.h")
        release_train_header = self._read_relative("csrc/include/hala/shell/release_train_registry.h")
        delivery_source = self._read_relative("csrc/shell/delivery/delivery_registry.cpp")
        offline_source = self._read_relative("csrc/shell/delivery/offline_distribution_registry.cpp")
        release_train_source = self._read_relative("csrc/shell/delivery/release_train_registry.cpp")
        delivery_test = self._read_relative("csrc/tests/test_shell_delivery_registry.cpp")
        offline_test = self._read_relative("csrc/tests/test_shell_offline_distribution.cpp")
        release_train_test = self._read_relative("csrc/tests/test_shell_release_train_registry.cpp")
        route_test = self._read_relative("csrc/tests/test_shell_route_registry.cpp")
        tests_cmake = self._read_relative("csrc/tests/CMakeLists.txt")
        cmake_root = self._read_relative("CMakeLists.txt")

        self.assertIn('#include "hala/shell/delivery_registry.h"', umbrella_header)
        self.assertIn('#include "hala/shell/offline_distribution_registry.h"', umbrella_header)
        self.assertIn('#include "hala/shell/release_train_registry.h"', umbrella_header)
        self.assertIn("enum class DeliveryArtifactKind", delivery_header)
        self.assertIn("enum class DeliveryEvidenceKind", delivery_header)
        self.assertIn("class OfflineDistributionRegistry", offline_header)
        self.assertIn("enum class ReleaseGateKind", release_train_header)
        self.assertIn("class ReleaseTrainRegistry", release_train_header)
        self.assertIn("RouteRegistry scratch_registry = route_registry_;", delivery_source)
        self.assertIn("ShellStatus DeliveryRegistry::register_bundle_from_json", delivery_source)
        self.assertIn("ShellStatus OfflineDistributionRegistry::register_artifact", offline_source)
        self.assertIn("register_bundle_from_json", offline_header)
        self.assertIn("ShellStatus OfflineDistributionRegistry::register_bundle_from_json", offline_source)
        self.assertIn("has_existing_artifact_sources", offline_source)
        self.assertIn("ReleaseCandidateReport ReleaseTrainRegistry::release_candidate_report", release_train_source)
        self.assertIn("register_release_train_bundle_from_json", release_train_source)
        self.assertIn("has_result_backflow_set", release_train_source)
        self.assertIn("TEST(delivery_registry_parses_offline_manifest_and_normalizes_routes)", delivery_test)
        self.assertIn(
            "TEST(offline_distribution_registry_reports_ready_enterprise_delivery_when_full_inventory_exists)",
            offline_test,
        )
        self.assertIn(
            "TEST(offline_distribution_registry_registers_bundle_manifest_from_json_and_verifies_asset_sources)",
            offline_test,
        )
        self.assertIn(
            "TEST(delivery_registry_registers_delivery_guard_bundle_from_json_and_reports_release_guard)",
            delivery_test,
        )
        self.assertIn(
            "TEST(release_train_registry_reports_ready_release_candidate_when_all_gates_and_delivery_are_present)",
            release_train_test,
        )
        self.assertIn(
            "TEST(release_train_registry_parses_release_train_bundle_asset_and_reports_ready_candidate)",
            release_train_test,
        )
        self.assertIn(
            "TEST(release_train_registry_requires_result_backflow_even_when_delivery_is_ready)",
            release_train_test,
        )
        self.assertIn("TEST(route_registry_reports_whole_machine_coverage_once_all_surfaces_exist)", route_test)
        self.assertIn("add_executable(test_shell_delivery_registry test_shell_delivery_registry.cpp)", tests_cmake)
        self.assertIn(
            "add_executable(test_shell_offline_distribution test_shell_offline_distribution.cpp)",
            tests_cmake,
        )
        self.assertIn(
            "add_executable(test_shell_release_train_registry test_shell_release_train_registry.cpp)",
            tests_cmake,
        )
        self.assertIn("add_executable(test_shell_route_registry test_shell_route_registry.cpp)", tests_cmake)
        self.assertIn("csrc/shell/delivery/delivery_registry.cpp", cmake_root)
        self.assertIn("csrc/shell/delivery/offline_distribution_registry.cpp", cmake_root)
        self.assertIn("csrc/shell/delivery/release_train_registry.cpp", cmake_root)
        self.assertIn("csrc/tests/test_shell_delivery_registry.cpp", cmake_root)
        self.assertIn("csrc/tests/test_shell_offline_distribution.cpp", cmake_root)
        self.assertIn("csrc/tests/test_shell_release_train_registry.cpp", cmake_root)
        self.assertIn("csrc/tests/test_shell_route_registry.cpp", cmake_root)
        self.assertIn('test_name STREQUAL "test_shell_offline_distribution" OR', cmake_root)
        self.assertIn('test_name STREQUAL "test_shell_release_train_registry" OR', cmake_root)
        self.assertIn("install(TARGETS hala_shell", cmake_root)
        self.assertTrue((ROOT / "rsrc/hala-numeric/distribution/phase1_delivery_guard_bundle.json").is_file())
        self.assertTrue((ROOT / "rsrc/hala-numeric/distribution/phase1_release_train_bundle.json").is_file())

    def test_direction01_shell_delivery_surface_is_wired_into_headers_and_build_graph(self):
        shell_header = self._read_relative("csrc/include/hala_shell.h")
        delivery_header = self._read_relative("csrc/include/hala/shell/delivery_registry.h")
        route_header = self._read_relative("csrc/include/hala/shell/route_registry.h")
        delivery_source = self._read_relative("csrc/shell/delivery/delivery_registry.cpp")
        delivery_test = self._read_relative("csrc/tests/test_shell_delivery_registry.cpp")
        route_test = self._read_relative("csrc/tests/test_shell_route_registry.cpp")
        root_cmake = self._read_relative("CMakeLists.txt")
        nested_cmake = self._read_relative("csrc/tests/CMakeLists.txt")

        self.assertIn('#include "hala/shell/route_registry.h"', shell_header)
        self.assertIn('#include "hala/shell/delivery_registry.h"', shell_header)
        self.assertIn("enum class DeliveryEvidenceKind", delivery_header)
        self.assertIn("class DeliveryRegistry", delivery_header)
        self.assertIn("enum class RouteSurface", route_header)
        self.assertIn("RouteRegistry scratch_registry = route_registry_;", delivery_source)
        self.assertIn('binding.object_type = "hala.offline_distribution_manifest";', delivery_source)
        self.assertIn("register_manifest_from_json", delivery_test)
        self.assertIn("register_bundle_from_json", delivery_test)
        self.assertIn("register_evidence", delivery_test)
        self.assertIn("route_registry_reports_whole_machine_coverage_once_all_surfaces_exist", route_test)
        self.assertIn("csrc/shell/delivery/delivery_registry.cpp", root_cmake)
        self.assertIn("csrc/shell/route/route_registry.cpp", root_cmake)
        self.assertIn("csrc/tests/test_shell_delivery_registry.cpp", root_cmake)
        self.assertIn("csrc/tests/test_shell_route_registry.cpp", root_cmake)
        self.assertIn("install(TARGETS hala_shell", root_cmake)
        self.assertIn(
            "add_executable(test_shell_delivery_registry test_shell_delivery_registry.cpp)",
            nested_cmake,
        )
        self.assertIn(
            "add_executable(test_shell_route_registry test_shell_route_registry.cpp)",
            nested_cmake,
        )
        self.assertIn(
            "target_link_libraries(test_shell_delivery_registry PRIVATE hala_shell)",
            nested_cmake,
        )
        self.assertIn(
            "target_link_libraries(test_shell_route_registry PRIVATE hala_shell)",
            nested_cmake,
        )

    def test_native_device_buffer_surface_is_wired_into_abi_and_container_contracts(self):
        umbrella_header = self._read_relative("csrc/include/hala.h")
        container_header = self._read_relative("csrc/include/hala_container.h")
        abi_source = self._read_relative("csrc/core/hala_abi.c")
        container_source = self._read_relative("csrc/core/hala_container.c")
        array_test = self._read_relative("csrc/tests/test_array.c")

        self.assertIn('#include "hala_container.h"', umbrella_header)
        self.assertIn("typedef struct {", container_header)
        self.assertIn("hala_device_buffer_desc_t;", container_header)
        self.assertIn("HALA_BFLAG_CPU_FALLBACK", container_header)
        self.assertIn("HALA_BFLAG_HOST_VISIBLE", container_header)
        self.assertIn("hala_device_buffer_new(", container_header)
        self.assertIn("hala_device_buffer_describe_handle(", container_header)
        self.assertIn("hala_device_buffer_upload_handle(", container_header)
        self.assertIn("hala_device_buffer_download_handle(", container_header)
        self.assertIn("hala_device_buffer_copy_handle(", container_header)
        self.assertIn("hala_device_buffer_share(", container_header)

        self.assertIn("device_buffer_destructor", abi_source)
        self.assertIn("HALA_HANDLE_DEVICE", abi_source)
        self.assertIn("static void hala_ensure_abi_initialized(void)", abi_source)
        self.assertIn(
            "g_destructors[(uint16_t)HALA_HANDLE_DEVICE] = device_buffer_destructor;",
            abi_source,
        )
        self.assertIn("hala_device_buffer_new(", container_source)
        self.assertIn("hala_device_buffer_describe_handle(", container_source)
        self.assertIn("hala_device_buffer_upload_handle(", container_source)
        self.assertIn("hala_device_buffer_download_handle(", container_source)
        self.assertIn("hala_device_buffer_copy_handle(", container_source)
        self.assertIn("HALA_BFLAG_CPU_FALLBACK", container_source)
        self.assertIn("device_buffer_handle_exports_stable_descriptor_and_payload_paths", array_test)

    def test_native_device_buffer_public_surface_is_frozen_in_foundation_manifest(self):
        manifest = foundation_manifest()
        descriptor_public = manifest["descriptor_contracts"]["public_objects"]
        container_public = manifest["container_contracts"]["public_objects"]

        self.assertIn("hala.core.NativeDeviceBuffer", descriptor_public)
        self.assertIn("hala.core.create_native_device_buffer", descriptor_public)
        self.assertIn("hala.core.create_native_device_buffer_from_array", descriptor_public)
        self.assertIn("hala.core.create_dense_array_from_device_buffer", descriptor_public)
        self.assertIn("hala.core.native_device_buffer_to_array", descriptor_public)
        self.assertIn("hala.core.NativeDeviceBuffer", container_public)
        self.assertIn("hala.core.create_native_device_buffer", container_public)
        self.assertIn("hala.core.create_native_device_buffer_from_array", container_public)
        self.assertIn("hala.core.create_dense_array_from_device_buffer", container_public)
        self.assertIn("hala.core.native_device_buffer_to_array", container_public)

    def test_native_array_device_bridge_is_wired_into_array_surface_and_contract_tests(self):
        array_header = self._read_relative("csrc/include/hala_array.h")
        array_source = self._read_relative("csrc/core/hala_array.c")
        array_test = self._read_relative("csrc/tests/test_array.c")
        common_ffi = self._read_relative("rsrc/hala-common/src/ffi.rs")
        common_array = self._read_relative("rsrc/hala-common/src/array.rs")
        common_device = self._read_relative("rsrc/hala-common/src/device_buffer.rs")

        self.assertIn("hala_array_to_device_buffer(", array_header)
        self.assertIn("hala_array_upload_to_device_buffer(", array_header)
        self.assertIn("hala_array_download_from_device_buffer(", array_header)
        self.assertIn("hala_array_from_device_buffer(", array_header)
        self.assertIn("hala_array_to_device_buffer(", array_source)
        self.assertIn("hala_array_upload_to_device_buffer(", array_source)
        self.assertIn("hala_array_download_from_device_buffer(", array_source)
        self.assertIn("hala_array_from_device_buffer(", array_source)
        self.assertIn("array_device_buffer_roundtrip_preserves_f64_payload_and_descriptor", array_test)
        self.assertIn("array_device_buffer_bridge_materializes_non_contiguous_views", array_test)
        self.assertIn("pub fn hala_array_to_device_buffer(", common_ffi)
        self.assertIn("pub fn hala_array_from_device_buffer(", common_ffi)
        self.assertIn("pub fn to_device_buffer(", common_array)
        self.assertIn("hala_array_from_device_buffer", common_device)

    def test_array_handle_surface_is_wired_into_runtime_abi_and_rust_ffi(self):
        array_header = self._read_relative("csrc/include/hala_array.h")
        abi_source = self._read_relative("csrc/core/hala_abi.c")
        array_source = self._read_relative("csrc/core/hala_array.c")
        abi_test = self._read_relative("csrc/tests/test_abi.c")
        rust_ffi = self._read_relative("rsrc/hala-common/src/ffi.rs")
        rust_array = self._read_relative("rsrc/hala-common/src/array.rs")

        self.assertIn("hala_array_borrow(hala_array_t* arr)", array_header)
        self.assertIn("hala_array_share(hala_array_t* arr)", array_header)
        self.assertIn("hala_array_borrow_handle(const hala_handle_t* handle)", array_header)
        self.assertIn("hala_array_share_handle(const hala_handle_t* handle)", array_header)

        self.assertIn("array_destructor", abi_source)
        self.assertIn("g_destructors[(uint16_t)HALA_HANDLE_ARRAY] = array_destructor;", abi_source)
        self.assertIn("hala_array_borrow(hala_array_t* arr)", array_source)
        self.assertIn("hala_array_share_handle(const hala_handle_t* handle)", array_source)

        self.assertIn("pub fn hala_array_borrow(arr: *mut hala_array_t) -> hala_handle_t;", rust_ffi)
        self.assertIn("pub fn hala_array_share_handle(handle: *const hala_handle_t) -> hala_handle_t;", rust_ffi)
        self.assertIn("pub unsafe fn from_raw_handle(handle: ffi::hala_handle_t) -> HalaResult<Self>", rust_array)
        self.assertIn("pub fn from_handle(handle: &ffi::hala_handle_t) -> HalaResult<Self>", rust_array)
        self.assertIn("pub fn shared_handle(&self) -> HalaResult<ffi::hala_handle_t>", rust_array)
        self.assertIn("array_handle_release_tracks_refcount_and_borrow_semantics", abi_test)

    def test_rust_device_façade_keeps_generic_typed_array_bridge(self):
        csrc_ffi = self._read_relative("rsrc/hala-csrc-ffi/src/lib.rs")
        device_test = self._read_relative("rsrc/hala-csrc-ffi/tests/device_bridge_contract.rs")

        self.assertIn("pub fn from_array(", csrc_ffi)
        self.assertIn("pub fn to_array(buffer: &HalaDeviceBuffer, shape: &[i64], dtype: DType)", csrc_ffi)
        self.assertIn("device_module_supports_typed_array_bridge_beyond_f64", device_test)

    def test_explicit_native_buffer_entrypoints_are_wired_into_matrix_and_result_objects(self):
        foundation_source = self._read_relative("src/hala/core/foundation.py")
        matrix_source = self._read_relative("src/hala/numeric/matrix.py")
        results_source = self._read_relative("src/hala/core/results.py")
        tensor_source = self._read_relative("src/hala/linalg/tensor.py")
        device_buffer_test = self._read_relative("tests/test_core_device_buffer.py")

        self.assertIn("def create_native_device_buffer_from_array(", foundation_source)
        self.assertIn("def create_dense_array_from_device_buffer(", foundation_source)
        self.assertIn("def native_device_buffer_to_array(", foundation_source)
        self.assertIn("def to_native_device_buffer(self, *, device_kind=\"cpu\", device_id=0):", matrix_source)
        self.assertIn("def upload_to_native_device_buffer(self, buffer)", matrix_source)
        self.assertIn("def download_from_native_device_buffer(self, buffer)", matrix_source)
        self.assertIn("def from_native_device_buffer(", matrix_source)
        self.assertIn("def native_device_buffer(", results_source)
        self.assertIn("_native_buffer_from_dense_result(", results_source)
        self.assertIn("def native_device_buffer(self, *, device_kind=\"cpu\", device_id=0):", tensor_source)
        self.assertIn("def upload_to_native_device_buffer(self, buffer)", tensor_source)
        self.assertIn("def download_from_native_device_buffer(self, buffer)", tensor_source)
        self.assertIn("def from_native_device_buffer(cls, buffer, *, shape=None, dtype=float)", tensor_source)
        self.assertIn("def native_weights_buffer(self, *, device_kind=\"cpu\", device_id=0):", tensor_source)
        self.assertIn("def native_core_buffer(self, *, device_kind=\"cpu\", device_id=0):", tensor_source)
        self.assertIn("test_multi_component_result_objects_materialize_named_native_buffers", device_buffer_test)


if __name__ == "__main__":
    unittest.main()
