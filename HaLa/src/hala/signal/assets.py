from __future__ import annotations

import copy
import hashlib
import json
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Union

from hala._paths import hala_resource_root


_ASSET_FILES = {
    "foundation_freeze_asset": "assets/discrete_signal_foundation_freeze.json",
    "foundation_freeze": "foundation_freeze.json",
    "stage_manifest": "foundation_stage_manifest.json",
    "teaching_sample": "teaching_samples/discrete_signal_representation.json",
    "research_sample": "research_samples/fft_spectrum_reproduction.json",
    "sampling_boundary_sample": "regression_samples/sampling_boundary_confirmation.json",
    "audio_regression_sample": "audio_communication_regression_pack/bpsk_frame_baseline.json",
    "acceptance_report": "regression_samples/signal_acceptance_report.json",
    "performance_profile": "performance_profiles/discrete_signal_serialization_baseline.json",
    "workspace_entry": "workspace_entry/signal_workspace_entry.json",
}

_ASSET_ALIASES = {
    "foundation_packet": "foundation_freeze",
    "foundation_snapshot": "foundation_freeze",
}


def _signal_asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-signal")


def _signal_asset_path(name: str) -> Path:
    canonical_name = _ASSET_ALIASES.get(name, name)
    try:
        relative_path = _ASSET_FILES[canonical_name]
    except KeyError as exc:
        raise KeyError(f"unknown signal asset: {name}") from exc
    return _signal_asset_dir() / relative_path


@lru_cache(maxsize=None)
def _signal_asset_text(name: str) -> str:
    return _signal_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _signal_asset_json(name: str) -> Any:
    return json.loads(_signal_asset_text(name))


def _signal_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


def signal_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def signal_asset(name: str) -> Any:
    return copy.deepcopy(_signal_asset_json(name))


def signal_asset_text(name: str) -> str:
    return _signal_asset_text(name)


def signal_asset_path(name: str) -> str:
    return str(_signal_asset_path(name))


def signal_asset_digest(name: str) -> str:
    return hashlib.sha256(_signal_asset_text(name).encode("utf-8")).hexdigest()


def signal_assets() -> Dict[str, Any]:
    return {name: signal_asset(name) for name in signal_asset_names()}


def signal_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _signal_canonical(left[name])
        right_blob = _signal_canonical(right[name])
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


def signal_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, relative_path in _ASSET_FILES.items():
        target = root_path / relative_path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(_signal_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    return written


SIGNAL_FOUNDATION_FREEZE_ASSET = signal_asset("foundation_freeze_asset")
SIGNAL_FOUNDATION_FREEZE = signal_asset("foundation_freeze")
SIGNAL_STAGE_MANIFEST = signal_asset("stage_manifest")
SIGNAL_TEACHING_SAMPLE = signal_asset("teaching_sample")
SIGNAL_RESEARCH_SAMPLE = signal_asset("research_sample")
SIGNAL_SAMPLING_BOUNDARY_SAMPLE = signal_asset("sampling_boundary_sample")
SIGNAL_AUDIO_REGRESSION_SAMPLE = signal_asset("audio_regression_sample")
SIGNAL_ACCEPTANCE_REPORT = signal_asset("acceptance_report")
SIGNAL_PERFORMANCE_PROFILE = signal_asset("performance_profile")
SIGNAL_WORKSPACE_ENTRY = signal_asset("workspace_entry")


__all__ = [
    "SIGNAL_ACCEPTANCE_REPORT",
    "SIGNAL_AUDIO_REGRESSION_SAMPLE",
    "SIGNAL_FOUNDATION_FREEZE_ASSET",
    "SIGNAL_FOUNDATION_FREEZE",
    "SIGNAL_PERFORMANCE_PROFILE",
    "SIGNAL_RESEARCH_SAMPLE",
    "SIGNAL_SAMPLING_BOUNDARY_SAMPLE",
    "SIGNAL_STAGE_MANIFEST",
    "SIGNAL_TEACHING_SAMPLE",
    "SIGNAL_WORKSPACE_ENTRY",
    "signal_archive_assets",
    "signal_asset",
    "signal_asset_digest",
    "signal_asset_names",
    "signal_asset_path",
    "signal_asset_text",
    "signal_assets",
    "signal_compare_assets",
]
