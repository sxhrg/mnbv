from __future__ import annotations

from functools import lru_cache
from pathlib import Path


@lru_cache(maxsize=None)
def hala_package_root(module_file: str | Path) -> Path:
    module_path = Path(module_file).resolve()
    for candidate in (module_path.parent, *module_path.parents):
        if candidate.name == "hala" and (candidate / "__init__.py").is_file():
            return candidate
    raise RuntimeError(f"unable to locate the hala package root for {module_path}")


@lru_cache(maxsize=None)
def hala_project_root(module_file: str | Path) -> Path:
    package_root = hala_package_root(module_file)
    parent = package_root.parent
    if parent.name == "src":
        return parent.parent
    return parent


def hala_resolve_path(module_file: str | Path, path: str | Path) -> Path:
    requested = Path(path)
    if requested.is_absolute():
        return requested

    package_root = hala_package_root(module_file)
    project_root = hala_project_root(module_file)
    candidates = [project_root / requested]

    if len(requested.parts) >= 2 and requested.parts[:2] == ("src", "hala"):
        candidates.append(package_root / Path(*requested.parts[2:]))

    if requested.parts and requested.parts[0] == "rsrc":
        legacy_root = package_root.parent.parent / requested
        package_local_root = package_root / requested
        if legacy_root not in candidates:
            candidates.append(legacy_root)
        if package_local_root not in candidates:
            candidates.append(package_local_root)

    for candidate in candidates:
        if candidate.exists():
            return candidate
    return candidates[0]


def hala_resource_root(module_file: str | Path, *parts: str) -> Path:
    return hala_resolve_path(module_file, Path("rsrc").joinpath(*parts))
