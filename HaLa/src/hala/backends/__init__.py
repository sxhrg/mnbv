"""
hala.backends — C/Rust/Zig 原生加速层

提供对编译后的 C 共享库的 ctypes 访问，以及后端可用性检测。
"""
from ._clib import get_lib, available

__all__ = ["get_lib", "available"]
