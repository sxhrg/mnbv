"""
Backend orchestration for the HaLa Python surface.

The cleanup keeps one explicit interpreter backend: Python. Native acceleration
is handled separately by the C/Rust/Zig probing modules instead of pretending
that the project still has multiple language-runtime frontends.
"""

from abc import ABC, abstractmethod
from enum import Enum
import importlib
from typing import Any, Dict, Optional

from hala.core.config import BackendType, get_config


class BackendStatus(Enum):
    NOT_INITIALIZED = "not_initialized"
    INITIALIZING = "initializing"
    READY = "ready"
    ERROR = "error"


class BackendError(Exception):
    """Backend-related error."""


class BaseBackend(ABC):
    def __init__(self) -> None:
        self._status = BackendStatus.NOT_INITIALIZED
        self._error_message: Optional[str] = None

    @property
    def status(self) -> BackendStatus:
        return self._status

    @property
    def is_ready(self) -> bool:
        return self._status == BackendStatus.READY

    @property
    def error_message(self) -> Optional[str]:
        return self._error_message

    @abstractmethod
    def initialize(self) -> bool:
        raise NotImplementedError

    @abstractmethod
    def execute(self, code: str) -> Any:
        raise NotImplementedError

    @abstractmethod
    def call_function(self, func_name: str, *args, **kwargs) -> Any:
        raise NotImplementedError

    @abstractmethod
    def get_variable(self, name: str) -> Any:
        raise NotImplementedError

    @abstractmethod
    def set_variable(self, name: str, value: Any) -> None:
        raise NotImplementedError


class PythonBackend(BaseBackend):
    """In-process Python execution backend."""

    def __init__(self) -> None:
        super().__init__()
        self._namespace: Dict[str, Any] = {}
        self._modules: Dict[str, Any] = {}

    def initialize(self) -> bool:
        self._status = BackendStatus.INITIALIZING
        self._error_message = None
        try:
            numpy_module = importlib.import_module("numpy")
            self._modules = {"numpy": numpy_module}
            self._namespace = {
                "np": numpy_module,
            }
            try:
                sympy_module = importlib.import_module("sympy")
            except ImportError:
                sympy_module = None
            if sympy_module is not None:
                self._modules["sympy"] = sympy_module
                self._namespace["sp"] = sympy_module
            self._status = BackendStatus.READY
            return True
        except ImportError as exc:
            self._status = BackendStatus.ERROR
            self._error_message = f"无法导入必要模块: {exc}"
            return False
        except Exception as exc:  # pragma: no cover - defensive
            self._status = BackendStatus.ERROR
            self._error_message = f"初始化失败: {exc}"
            return False

    def execute(self, code: str) -> Any:
        if not self.is_ready:
            raise BackendError("Python 后端未初始化")
        try:
            compiled = compile(code, "<hala>", "exec")
            exec(compiled, self._namespace)
            return self._namespace.get("_result")
        except Exception as exc:
            raise BackendError(f"执行错误: {exc}") from exc

    def call_function(self, func_name: str, *args, **kwargs) -> Any:
        if not self.is_ready:
            raise BackendError("Python 后端未初始化")

        obj: Any = self._namespace
        for part in func_name.split("."):
            if isinstance(obj, dict):
                obj = obj.get(part)
            else:
                obj = getattr(obj, part, None)
            if obj is None:
                raise BackendError(f"找不到函数: {func_name}")

        if not callable(obj):
            raise BackendError(f"{func_name} 不是可调用对象")
        return obj(*args, **kwargs)

    def get_variable(self, name: str) -> Any:
        if name not in self._namespace:
            raise BackendError(f"变量不存在: {name}")
        return self._namespace[name]

    def set_variable(self, name: str, value: Any) -> None:
        self._namespace[name] = value

    def import_module(self, module_name: str, alias: Optional[str] = None) -> Any:
        try:
            module = importlib.import_module(module_name)
        except ImportError as exc:
            raise BackendError(f"无法导入模块 {module_name}: {exc}") from exc
        key = alias if alias else module_name.split(".")[-1]
        self._modules[module_name] = module
        self._namespace[key] = module
        return module


class Backend:
    """Unified backend manager."""

    def __init__(self) -> None:
        self._python = PythonBackend()
        self._current: Optional[BaseBackend] = None
        self._initialized = False

    def initialize(self, backend_type: Optional[BackendType] = None) -> bool:
        backend_type = backend_type or get_config().backend
        # AUTO currently resolves to the Python surface plus optional native
        # acceleration dispatched elsewhere.
        if backend_type not in (BackendType.PYTHON, BackendType.AUTO):
            raise BackendError(f"不支持的后端类型: {backend_type}")

        if not self._python.initialize():
            return False

        self._current = self._python
        self._initialized = True
        return True

    @property
    def is_initialized(self) -> bool:
        return self._initialized

    @property
    def python(self) -> PythonBackend:
        return self._python

    @property
    def current(self) -> BaseBackend:
        if self._current is None:
            raise BackendError("后端未初始化")
        return self._current

    def use_python(self) -> None:
        if not self._python.is_ready:
            raise BackendError("Python 后端不可用")
        self._current = self._python

    def execute(self, code: str, backend: Optional[str] = None) -> Any:
        if backend not in (None, "python", "auto"):
            raise BackendError(f"不支持的后端: {backend}")
        return self._python.execute(code) if backend in ("python", "auto") else self.current.execute(code)

    def call(self, func_name: str, *args, backend: Optional[str] = None, **kwargs) -> Any:
        if backend not in (None, "python", "auto"):
            raise BackendError(f"不支持的后端: {backend}")
        return (
            self._python.call_function(func_name, *args, **kwargs)
            if backend in ("python", "auto")
            else self.current.call_function(func_name, *args, **kwargs)
        )

    def auto_select(self, task_type: str) -> str:
        _ = task_type
        return "python"


_global_backend: Optional[Backend] = None


def get_backend() -> Backend:
    global _global_backend
    if _global_backend is None:
        _global_backend = Backend()
    return _global_backend


def set_backend(backend: Backend) -> None:
    global _global_backend
    _global_backend = backend


def init_backend(backend_type: Optional[BackendType] = None) -> bool:
    return get_backend().initialize(backend_type)
