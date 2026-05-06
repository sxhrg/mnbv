"""
HaLa CLI 模块

提供命令行界面。
"""

from typing import Any

__all__ = ["main", "REPL"]


def __getattr__(name: str) -> Any:
    if name == "main":
        from hala.cli.main import main

        return main
    if name == "REPL":
        from hala.cli.repl import REPL

        return REPL
    raise AttributeError(f"module 'hala.cli' has no attribute {name!r}")
