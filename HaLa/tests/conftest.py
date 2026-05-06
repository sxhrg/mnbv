"""
HaLa 测试配置

为所有测试提供统一的 fixtures 和标记，
处理可选模块的优雅跳过。
"""
import os
import sys

import pytest

# 确保 src/ 在 Python 路径中
_project_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
_src_dir = os.path.join(_project_root, "src")
if _src_dir not in sys.path:
    sys.path.insert(0, _src_dir)


# ── 后端检测 fixtures ──────────────────────────────────────────

@pytest.fixture(scope="session")
def has_c_backend():
    """检测 C 后端是否可用"""
    try:
        from hala._c_bridge import is_available
        return is_available()
    except ImportError:
        return False


@pytest.fixture(scope="session")
def has_rust_backend():
    """检测 Rust 后端是否可用"""
    try:
        import _hala_rust
        return True
    except ImportError:
        return False


@pytest.fixture(scope="session")
def has_c_pybind():
    """检测 pybind11 C 后端是否可用"""
    try:
        from hala import _hala_core
        return True
    except ImportError:
        return False


# ── 可选依赖 fixtures ──────────────────────────────────────────

@pytest.fixture(scope="session")
def has_scipy():
    try:
        import scipy
        return True
    except ImportError:
        return False


@pytest.fixture(scope="session")
def has_sympy():
    try:
        import sympy
        return True
    except ImportError:
        return False


@pytest.fixture(scope="session")
def has_matplotlib():
    try:
        import matplotlib
        return True
    except ImportError:
        return False


@pytest.fixture(scope="session")
def has_sklearn():
    try:
        import sklearn
        return True
    except ImportError:
        return False


@pytest.fixture(scope="session")
def has_pandas():
    try:
        import pandas
        return True
    except ImportError:
        return False


# ── 常用 pytest 标记 ──────────────────────────────────────────

def pytest_configure(config):
    """注册自定义标记"""
    config.addinivalue_line("markers", "c_backend: requires C backend")
    config.addinivalue_line("markers", "rust_backend: requires Rust backend")
    config.addinivalue_line("markers", "slow: marks tests as slow")
    config.addinivalue_line("markers", "gpu: requires GPU")


# ── 辅助函数 ──────────────────────────────────────────────────

def skip_if_no_module(module_name, reason=None):
    """跳过缺少指定模块的测试"""
    if reason is None:
        reason = f"{module_name} not installed"
    return pytest.importorskip(module_name, reason=reason)
