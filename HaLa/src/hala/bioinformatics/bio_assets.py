from __future__ import annotations

import copy
import hashlib
import json
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Tuple, Union


_ASSET_DIR = Path(__file__).with_name("assets")
_ASSET_FILES = {
    "bio_sequence_acceptance_gates": "bio_sequence_acceptance_gates.json",
    "bio_sequence_acceptance_samples": "bio_sequence_acceptance_samples.json",
    "bio_sequence_binary_bridge_fixtures": "bio_sequence_binary_bridge_fixtures.json",
    "bio_sequence_workspace_templates": "bio_sequence_workspace_templates.json",
    "bio_sequence_foundation_freeze_manifest": "bio_sequence_foundation_freeze_manifest.json",
    "bio_sequence_formal_asset_archive": "bio_sequence_formal_asset_archive.json",
}
_ASSET_NAME_BY_FILENAME = {filename: name for name, filename in _ASSET_FILES.items()}


def _bio_sequence_asset_path(name: str) -> Path:
    try:
        filename = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown bioinformatics asset: {name}") from exc
    return _ASSET_DIR / filename


@lru_cache(maxsize=None)
def _bio_sequence_asset_text(name: str) -> str:
    return _bio_sequence_asset_path(name).read_text(encoding="utf-8")


def _rewrite_asset_reference(value: str) -> str:
    prefix = "src/hala/bioinformatics/assets/"
    if not isinstance(value, str) or not value.startswith(prefix):
        return value

    asset_ref, fragment = (value.split("#", 1) + [""])[:2]
    filename = Path(asset_ref).name
    asset_name = _ASSET_NAME_BY_FILENAME.get(filename)
    if asset_name is None:
        return value

    resolved = str(_bio_sequence_asset_path(asset_name))
    return f"{resolved}#{fragment}" if fragment else resolved


def _normalize_asset_payload(value: Any) -> Any:
    if isinstance(value, dict):
        return {key: _normalize_asset_payload(item) for key, item in value.items()}
    if isinstance(value, list):
        return [_normalize_asset_payload(item) for item in value]
    if isinstance(value, str):
        return _rewrite_asset_reference(value)
    return value


@lru_cache(maxsize=None)
def _bio_sequence_asset_json(name: str) -> Any:
    return _normalize_asset_payload(json.loads(_bio_sequence_asset_text(name)))


def _bio_sequence_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


def bio_sequence_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def bio_sequence_asset(name: str) -> Any:
    return copy.deepcopy(_bio_sequence_asset_json(name))


def bio_sequence_asset_text(name: str) -> str:
    return _bio_sequence_asset_text(name)


def bio_sequence_asset_path(name: str) -> str:
    return str(_bio_sequence_asset_path(name))


def bio_sequence_asset_version(name: str) -> str:
    asset = _bio_sequence_asset_json(name)
    version = asset.get("version")
    if not isinstance(version, str) or not version:
        raise ValueError(f"bioinformatics asset {name} does not declare a version")
    return version


def bio_sequence_asset_digest(name: str) -> str:
    payload = _bio_sequence_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def bio_sequence_asset_manifest() -> Tuple[Dict[str, str], ...]:
    return tuple(
        {
            "asset_name": name,
            "path": bio_sequence_asset_path(name),
            "version": bio_sequence_asset_version(name),
            "sha256": bio_sequence_asset_digest(name),
        }
        for name in bio_sequence_asset_names()
    )


def bio_sequence_assets() -> Dict[str, Any]:
    return {name: bio_sequence_asset(name) for name in bio_sequence_asset_names()}


def bio_sequence_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _bio_sequence_canonical(left[name])
        right_blob = _bio_sequence_canonical(right[name])
        if left_blob != right_blob:
            changed.append(
                {
                    "asset": name,
                    "left_digest": hashlib.sha256(left_blob.encode("utf-8")).hexdigest(),
                    "right_digest": hashlib.sha256(right_blob.encode("utf-8")).hexdigest(),
                }
            )

    return {
        "added": sorted(right_names - left_names),
        "removed": sorted(left_names - right_names),
        "changed": changed,
    }


def bio_sequence_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, filename in _ASSET_FILES.items():
        target = root_path / filename
        target.write_text(_bio_sequence_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    asset_manifest_path = root_path / "asset_manifest.json"
    asset_manifest_path.write_text(
        json.dumps(list(bio_sequence_asset_manifest()), indent=2, ensure_ascii=True),
        encoding="utf-8",
    )
    written["asset_manifest"] = str(asset_manifest_path)
    return written


BIO_SEQUENCE_ACCEPTANCE_GATES = bio_sequence_asset("bio_sequence_acceptance_gates")
BIO_SEQUENCE_ACCEPTANCE_SAMPLES = bio_sequence_asset("bio_sequence_acceptance_samples")
BIO_SEQUENCE_BINARY_BRIDGE_FIXTURES = bio_sequence_asset("bio_sequence_binary_bridge_fixtures")
BIO_SEQUENCE_WORKSPACE_TEMPLATES = bio_sequence_asset("bio_sequence_workspace_templates")
BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST = bio_sequence_asset("bio_sequence_foundation_freeze_manifest")
BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE = bio_sequence_asset("bio_sequence_formal_asset_archive")


__all__ = [
    "BIO_SEQUENCE_ACCEPTANCE_GATES",
    "BIO_SEQUENCE_ACCEPTANCE_SAMPLES",
    "BIO_SEQUENCE_BINARY_BRIDGE_FIXTURES",
    "BIO_SEQUENCE_WORKSPACE_TEMPLATES",
    "BIO_SEQUENCE_FOUNDATION_FREEZE_MANIFEST",
    "BIO_SEQUENCE_FORMAL_ASSET_ARCHIVE",
    "bio_sequence_archive_assets",
    "bio_sequence_asset",
    "bio_sequence_asset_digest",
    "bio_sequence_asset_manifest",
    "bio_sequence_asset_names",
    "bio_sequence_asset_path",
    "bio_sequence_asset_text",
    "bio_sequence_asset_version",
    "bio_sequence_assets",
    "bio_sequence_compare_assets",
]
