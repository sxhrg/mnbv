"""
HaLa public package entrypoint.

HaLa keeps Python as the public API/orchestration layer and treats native
implementations in C/C++/Rust/Zig as optional acceleration backends.
"""

import importlib
import os
from pathlib import Path

_DLL_DIRECTORIES = []
if os.name == "nt" and hasattr(os, "add_dll_directory"):
    _package_dir = Path(__file__).resolve().parent
    for _dll_dir in (_package_dir, _package_dir / "_native"):
        if _dll_dir.is_dir():
            try:
                _DLL_DIRECTORIES.append(os.add_dll_directory(str(_dll_dir)))
            except OSError:
                pass

__version__ = "0.2.0.dev0"
__author__ = "HaLa Contributors"

try:
    from hala.core import backend, config
except ImportError:  # pragma: no cover - defensive import guard
    config = None
    backend = None


_SUBMODULES = [
    "numeric",
    "fft",
    "symbolic",
    "visualization",
    "control",
    "simulate",
    "fem",
    "signal",
    "image",
    "stats",
    "ml",
    "dl",
    "audio",
    "cv",
    "graph",
    "geometry",
    "comm",
    "circuit",
    "quantum",
    "physics",
    "finance",
    "bioinformatics",
    "robotics",
    "optim",
    "linalg",
    "ode",
    "text",
    "parallel",
    "notebook",
]


def __getattr__(name):
    if name in _SUBMODULES:
        return importlib.import_module(f"hala.{name}")
    raise AttributeError(f"module 'hala' has no attribute {name!r}")


def native_backends():
    from hala._bindings import available_backends

    return available_backends()


def c_accelerated():
    try:
        from hala.backends._clib import available as is_available

        return is_available()
    except Exception:
        try:
            from hala._c_bridge import is_available

            return is_available()
        except ImportError:
            return False


def backend_info():
    from hala._bindings import backend_summary

    return backend_summary()


def foundation_manifest():
    from hala.core import foundation_manifest as _foundation_manifest

    return _foundation_manifest()


def data_directory_database_manifest():
    from hala.core import data_directory_database_manifest as _data_directory_database_manifest

    return _data_directory_database_manifest()


def publish_offline_delivery_manifest():
    from hala.core import publish_offline_delivery_manifest as _publish_offline_delivery_manifest

    return _publish_offline_delivery_manifest()


def master_application_integration_manifest():
    from hala.core import (
        master_application_integration_manifest as _master_application_integration_manifest,
    )

    return _master_application_integration_manifest()


def master_application_convergence_status():
    from hala.core import (
        master_application_convergence_status as _master_application_convergence_status,
    )

    return _master_application_convergence_status()


def master_application_convergence_status_text():
    from hala.core import (
        master_application_convergence_status_text as _master_application_convergence_status_text,
    )

    return _master_application_convergence_status_text()


def project_engineering_space_manifest():
    from hala.core import (
        project_engineering_space_manifest as _project_engineering_space_manifest,
    )

    return _project_engineering_space_manifest()


def workspace_entry_registry_manifest():
    from hala.core import (
        workspace_entry_registry_manifest as _workspace_entry_registry_manifest,
    )

    return _workspace_entry_registry_manifest()


__all__ = [
    "__version__",
    "config",
    "backend",
    "native_backends",
    "c_accelerated",
    "backend_info",
    "foundation_manifest",
    "data_directory_database_manifest",
    "publish_offline_delivery_manifest",
    "master_application_integration_manifest",
    "master_application_convergence_status",
    "master_application_convergence_status_text",
    "project_engineering_space_manifest",
    "workspace_entry_registry_manifest",
] + _SUBMODULES
