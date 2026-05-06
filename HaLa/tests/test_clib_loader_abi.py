import ctypes
import importlib
import pathlib
import unittest
import warnings
from unittest import mock

import hala.backends._clib as clib
from hala.backends._native_types import HalaAbiInfo


def _make_abi_info(*, abi_version=0x00030000, build_id="build-a", compiler="GCC"):
    return HalaAbiInfo(
        magic=0x48614C61,
        abi_version=abi_version,
        struct_size=ctypes.sizeof(HalaAbiInfo),
        build_id=build_id.encode("utf-8"),
        compiler=compiler.encode("utf-8"),
        pointer_size=ctypes.sizeof(ctypes.c_void_p),
        alignment=64,
    )


class _FakeLib:
    def __init__(self, *, origin_path, version="0.3.0-dev", abi_info=None):
        self._hala_origin_path = str(pathlib.Path(origin_path))
        if version is not None:
            payload = version.encode("utf-8")

            def hala_version():
                return payload

            self.hala_version = hala_version
        if abi_info is not None:
            self._abi_info = abi_info

            def hala_abi_info():
                return ctypes.pointer(self._abi_info)

            self.hala_abi_info = hala_abi_info


class ClibLoaderAbiTests(unittest.TestCase):
    def setUp(self):
        importlib.reload(clib)

    def tearDown(self):
        importlib.reload(clib)

    def test_select_library_bundle_accepts_same_parent_and_version_when_surface_lacks_abi(self):
        surface = _FakeLib(origin_path="C:/hala/build/hala_c.dll", version="0.3.0-dev")
        core = _FakeLib(
            origin_path="C:/hala/build/hala_core.dll",
            version="0.3.0-dev",
            abi_info=_make_abi_info(build_id="core-build"),
        )

        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            bundle = clib._select_library_bundle(surface, core)

        self.assertIsInstance(bundle, clib._CombinedCDLL)
        self.assertEqual(bundle._hala_component_provenance["surface"]["origin_parent"], "C:\\hala\\build")
        self.assertEqual(bundle._hala_component_provenance["core"]["version"], "0.3.0-dev")
        self.assertTrue(any("allowing combined loader" in str(item.message) for item in caught))

    def test_select_library_bundle_rejects_mixed_directories_when_surface_lacks_abi(self):
        surface = _FakeLib(origin_path="C:/hala/old/hala_c.dll", version="0.3.0-dev")
        core = _FakeLib(
            origin_path="D:/hala/new/hala_core.dll",
            version="0.3.0-dev",
            abi_info=_make_abi_info(build_id="core-build"),
        )

        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            selected = clib._select_library_bundle(surface, core)

        self.assertIs(selected, core)
        self.assertTrue(any("preferring core library" in str(item.message) for item in caught))

    def test_select_library_bundle_rejects_version_mismatch_when_surface_lacks_abi(self):
        surface = _FakeLib(origin_path="C:/hala/build/hala_c.dll", version="0.2.9-dev")
        core = _FakeLib(
            origin_path="C:/hala/build/hala_core.dll",
            version="0.3.0-dev",
            abi_info=_make_abi_info(build_id="core-build"),
        )

        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            selected = clib._select_library_bundle(surface, core)

        self.assertIs(selected, core)
        self.assertTrue(any("version" in str(item.message) for item in caught))

    def test_select_library_bundle_rejects_hard_abi_mismatch(self):
        surface = _FakeLib(
            origin_path="C:/hala/build/hala_c.dll",
            version="0.3.0-dev",
            abi_info=_make_abi_info(abi_version=0x00030000, build_id="surface-build"),
        )
        core = _FakeLib(
            origin_path="C:/hala/build/hala_core.dll",
            version="0.3.0-dev",
            abi_info=_make_abi_info(abi_version=0x00040000, build_id="core-build"),
        )

        with warnings.catch_warnings(record=True) as caught:
            warnings.simplefilter("always")
            selected = clib._select_library_bundle(surface, core)

        self.assertIs(selected, core)
        self.assertTrue(any("abi_version" in str(item.message) for item in caught))

    def test_get_lib_refuses_incompatible_combination_and_stays_stable(self):
        surface = _FakeLib(origin_path="C:/hala/old/hala_c.dll", version="0.3.0-dev")
        core = _FakeLib(
            origin_path="D:/hala/new/hala_core.dll",
            version="0.3.0-dev",
            abi_info=_make_abi_info(build_id="core-build"),
        )

        with mock.patch.object(clib, "_load_first_library", side_effect=[surface, core]):
            lib = clib.get_lib()

        self.assertIs(lib, core)
        self.assertIs(clib.available(), core is not None)


if __name__ == "__main__":
    unittest.main()
