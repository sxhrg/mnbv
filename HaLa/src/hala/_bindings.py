"""
HaLa 原生后端探测模块

探测和管理 C / Rust / Zig 三种原生后端的可用性。
提供统一的后端查询接口给 hala.__init__ 使用。
"""

import importlib
from functools import lru_cache


def _module_available(*module_names):
    """按顺序探测可选扩展模块，优先包内路径。"""
    for module_name in module_names:
        try:
            importlib.import_module(module_name)
            return True
        except ImportError:
            continue
    return False


@lru_cache(maxsize=1)
def available_backends():
    """
    检测所有可用的原生加速后端。

    Returns:
        dict: 后端名称 → 是否可用的映射，例如
              {'c_pybind': True, 'c_ctypes': True, 'rust': False, 'zig': False}
    """
    backends = {}

    # ── C 后端 (pybind11) ──
    backends["c_pybind"] = _module_available("hala._hala_core")

    # ── C 后端 (ctypes fallback) ──
    try:
        from hala.backends._clib import available as _clib_available

        backends["c_ctypes"] = _clib_available()
    except Exception:
        try:
            from hala._c_bridge import is_available

            backends["c_ctypes"] = is_available()
        except ImportError:
            backends["c_ctypes"] = False

    # ── Rust 后端 (PyO3) ──
    backends["rust"] = _module_available("hala._hala_rust")

    # ── Zig 后端 (C ABI shared library) ──
    backends["zig"] = _detect_zig_backend()

    return backends


def _detect_zig_backend():
    """检测 Zig 编译的共享库是否存在"""
    import ctypes
    import ctypes.util
    import sys
    from pathlib import Path

    lib_name = {
        "win32": "hala_zig.dll",
        "darwin": "libhala_zig.dylib",
    }.get(sys.platform, "libhala_zig.so")

    search_paths = [
        Path(__file__).parent.parent.parent.parent / "zigsrc" / "zig-out" / "lib" / lib_name,
        Path(__file__).parent / lib_name,
    ]

    for p in search_paths:
        if p.exists():
            return True

    return ctypes.util.find_library("hala_zig") is not None


def get_best_backend():
    """
    返回当前最优的可用后端名称。

    优先级: rust > c_pybind > c_ctypes > python
    """
    backends = available_backends()

    if backends.get("rust"):
        return "rust"
    if backends.get("c_pybind"):
        return "c_pybind"
    if backends.get("c_ctypes"):
        return "c_ctypes"
    return "python"


def backend_summary():
    """返回后端状态的人类可读摘要"""
    backends = available_backends()
    lines = ["HaLa 后端状态:"]
    status_map = {True: "✓ 可用", False: "✗ 不可用"}
    for name, ok in backends.items():
        lines.append(f"  {name:12s} {status_map[ok]}")
    lines.append(f"  当前最优:    {get_best_backend()}")
    return "\n".join(lines)
