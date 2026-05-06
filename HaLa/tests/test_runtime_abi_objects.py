import importlib.util
import sys
import types
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
RUNTIME_PATH = ROOT / "src" / "hala" / "core" / "runtime.py"
SPEC = importlib.util.spec_from_file_location("hala_runtime_direct_abi_contracts", RUNTIME_PATH)
RUNTIME = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = RUNTIME
assert SPEC.loader is not None
SPEC.loader.exec_module(RUNTIME)

ABI_HANDLE_MAGIC = RUNTIME.ABI_HANDLE_MAGIC
AbiInfoSnapshot = RUNTIME.AbiInfoSnapshot
FfiTypeDescriptor = RUNTIME.FfiTypeDescriptor
HandleOwnership = RUNTIME.HandleOwnership
HandleTypeTag = RUNTIME.HandleTypeTag
HandleSnapshot = RUNTIME.HandleSnapshot
PluginDescriptorSnapshot = RUNTIME.PluginDescriptorSnapshot
abi_info_snapshot = RUNTIME.abi_info_snapshot
ffi_type_descriptors = RUNTIME.ffi_type_descriptors
handle_type_name = RUNTIME.handle_type_name
runtime_version_text = RUNTIME.runtime_version_text


class RuntimeAbiObjectsTests(unittest.TestCase):
    def test_abi_info_snapshot_validates_magic(self):
        snapshot = AbiInfoSnapshot(
            magic=ABI_HANDLE_MAGIC,
            abi_version=0x00030000,
            struct_size=32,
            build_id="phase1-runtime-abi",
            compiler="python",
            pointer_size=8,
            alignment=64,
        )
        self.assertTrue(snapshot.has_valid_magic())

    def test_handle_snapshot_from_native_namespace(self):
        native = types.SimpleNamespace(
            magic=ABI_HANDLE_MAGIC,
            type_tag=0x0100,
            ownership=HandleOwnership.SHARED,
            flags=1,
            generation=9,
            ptr=0x1000,
            ref_count=object(),
        )
        snapshot = HandleSnapshot.from_native(native)
        self.assertEqual(snapshot.ownership, HandleOwnership.SHARED)
        self.assertEqual(snapshot.pointer_label, "0x0000000000001000")
        self.assertTrue(snapshot.has_ref_count)
        self.assertTrue(snapshot.has_valid_magic())

    def test_ffi_type_descriptor_from_native_namespace(self):
        native = types.SimpleNamespace(
            type=16,
            size=32,
            alignment=8,
            name=b"handle",
            c_type=b"hala_handle_t",
            rust_type=b"HalaHandle",
            python_type=b"HalaHandle",
        )
        descriptor = FfiTypeDescriptor.from_native(native)
        self.assertEqual(descriptor.type_id, 16)
        self.assertEqual(descriptor.name, "handle")
        self.assertEqual(descriptor.c_type, "hala_handle_t")

    def test_handle_type_name_falls_back_to_frozen_map(self):
        self.assertEqual(handle_type_name(HandleTypeTag.ARRAY), "array")
        self.assertEqual(handle_type_name(HandleTypeTag.PLUGIN), "plugin")
        self.assertEqual(handle_type_name(0x7FFF), "unknown")

    def test_plugin_descriptor_snapshot_from_native_namespace(self):
        abi = types.SimpleNamespace(
            magic=ABI_HANDLE_MAGIC,
            abi_version=0x00030000,
            struct_size=32,
            build_id=b"phase1-plugin",
            compiler=b"python",
            pointer_size=8,
            alignment=64,
        )
        native = types.SimpleNamespace(
            abi_info=types.SimpleNamespace(contents=abi),
            plugin_name=b"demo.plugin",
            plugin_version=b"0.3.0",
            init=object(),
            shutdown=object(),
        )
        snapshot = PluginDescriptorSnapshot.from_native(native)
        self.assertEqual(snapshot.plugin_name, "demo.plugin")
        self.assertEqual(snapshot.plugin_version, "0.3.0")
        self.assertTrue(snapshot.abi_info.has_valid_magic())
        self.assertTrue(snapshot.has_init)
        self.assertTrue(snapshot.has_shutdown)

    def test_fallback_runtime_abi_helpers_are_available_without_native_lib(self):
        snapshot = abi_info_snapshot()
        self.assertTrue(snapshot.has_valid_magic())
        self.assertGreaterEqual(snapshot.alignment, 64)
        descriptors = ffi_type_descriptors()
        self.assertIsInstance(descriptors, tuple)
        self.assertIsInstance(runtime_version_text(), str)


if __name__ == "__main__":
    unittest.main()
