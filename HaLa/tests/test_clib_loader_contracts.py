import ctypes as ct
import unittest
import warnings

from hala.backends import _clib as clib
from hala.backends._native_types import HALA_HANDLE_MAGIC, HalaAbiInfo


class _FakeAbiFunction:
    def __init__(self, info: HalaAbiInfo | None):
        self._info = info
        self.argtypes = None
        self.restype = None

    def __call__(self):
        if self._info is None:
            return None
        return ct.pointer(self._info)


class _FakeVersionFunction:
    def __init__(self, value: bytes | None):
        self._value = value
        self.argtypes = None
        self.restype = None

    def __call__(self):
        return self._value


class _FakeLibrary:
    def __init__(
        self,
        info: HalaAbiInfo | None = None,
        *,
        expose_abi: bool = True,
        version: bytes | None = b"0.3.0-dev",
        origin_path: str | None = None,
    ):
        if expose_abi:
            self.hala_abi_info = _FakeAbiFunction(info)
        if version is not None:
            self.hala_version = _FakeVersionFunction(version)
        self._hala_origin_path = origin_path


def _make_info(*, abi_version=0x0003_0000, build_id=b"build-a", compiler=b"GCC", pointer_size=8, alignment=64):
    info = HalaAbiInfo()
    info.magic = HALA_HANDLE_MAGIC
    info.abi_version = abi_version
    info.struct_size = ct.sizeof(HalaAbiInfo)
    info.build_id = build_id
    info.compiler = compiler
    info.pointer_size = pointer_size
    info.alignment = alignment
    return info


class ClibLoaderContractTests(unittest.TestCase):
    def test_probe_abi_snapshot_decodes_native_fields(self):
        snapshot = clib._probe_abi_snapshot(_FakeLibrary(_make_info(build_id=b"core-build", compiler=b"GCC")))

        self.assertEqual(snapshot["magic"], HALA_HANDLE_MAGIC)
        self.assertEqual(snapshot["abi_version"], 0x0003_0000)
        self.assertEqual(snapshot["build_id"], "core-build")
        self.assertEqual(snapshot["compiler"], "GCC")
        self.assertEqual(snapshot["pointer_size"], 8)
        self.assertEqual(snapshot["alignment"], 64)

    def test_select_library_bundle_warns_on_build_provenance_drift(self):
        surface = _FakeLibrary(_make_info(build_id=b"surface-build"))
        core = _FakeLibrary(_make_info(build_id=b"core-build"))

        with warnings.catch_warnings(record=True) as seen:
            warnings.simplefilter("always")
            selected = clib._select_library_bundle(surface, core)

        self.assertIs(selected, core)
        self.assertTrue(any("build provenance" in str(item.message) for item in seen))

    def test_select_library_bundle_prefers_core_on_hard_abi_mismatch(self):
        surface = _FakeLibrary(_make_info(abi_version=0x0002_0000))
        core = _FakeLibrary(_make_info(abi_version=0x0003_0000))

        with warnings.catch_warnings(record=True) as seen:
            warnings.simplefilter("always")
            selected = clib._select_library_bundle(surface, core)

        self.assertIs(selected, core)
        self.assertTrue(any("refused to combine" in str(item.message) for item in seen))

    def test_select_library_bundle_keeps_combined_loader_when_one_side_is_unverified(self):
        surface = _FakeLibrary(
            expose_abi=False,
            origin_path=r"F:\same\hala_c.dll",
        )
        core = _FakeLibrary(
            _make_info(),
            origin_path=r"F:\same\hala_core.dll",
        )

        with warnings.catch_warnings(record=True) as seen:
            warnings.simplefilter("always")
            combined = clib._select_library_bundle(surface, core)

        self.assertIsInstance(combined, clib._CombinedCDLL)
        self.assertTrue(any("could not fully verify" in str(item.message) for item in seen))

    def test_select_library_bundle_prefers_core_when_unverified_side_has_version_drift(self):
        surface = _FakeLibrary(
            expose_abi=False,
            version=b"0.2.9-dev",
            origin_path=r"F:\same\hala_c.dll",
        )
        core = _FakeLibrary(
            _make_info(),
            version=b"0.3.0-dev",
            origin_path=r"F:\same\hala_core.dll",
        )

        with warnings.catch_warnings(record=True) as seen:
            warnings.simplefilter("always")
            selected = clib._select_library_bundle(surface, core)

        self.assertIs(selected, core)
        self.assertTrue(any("version" in str(item.message) for item in seen))


if __name__ == "__main__":
    unittest.main()
