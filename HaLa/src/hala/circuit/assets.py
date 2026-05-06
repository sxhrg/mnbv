from __future__ import annotations

import copy
import hashlib
import json
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Union

from hala._paths import hala_resource_root


_ASSET_FILES = {
    "foundation_packet": "assets/schematic_modeling_foundation_freeze.json",
    "foundation_workspace_entry": "workspace-entry/schematic_modeling_workspace_entry.json",
    "teaching_voltage_divider": "freeze-stage/teaching_voltage_divider.json",
    "device_library_rc_filter_repro": "freeze-stage/device_library_rc_filter_repro.json",
    "solver_condition_lc_startup": "freeze-stage/solver_condition_lc_startup.json",
    "schematic_boundary_confirmation_contract": "templates/schematic_boundary_confirmation_contract.json",
    "device_library_loading_contract": "templates/device_library_loading_contract.json",
    "solver_condition_setup_contract": "templates/solver_condition_setup_contract.json",
    "external_reference_exit": "bridge-plans/external_reference_exit.json",
    "hardware_promotion_evaluation": "performance-profiles/hardware_promotion_evaluation.json",
}


def _hala_circuit_repo_root() -> Path:
    return hala_resource_root(__file__).parent


def _hala_circuit_asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-circuit")


def _hala_circuit_asset_path(name: str) -> Path:
    try:
        relative_path = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown circuit asset: {name}") from exc
    return _hala_circuit_asset_dir() / relative_path


def _hala_circuit_archive_target(root: Union[str, Path], name: str) -> Path:
    return Path(root) / _ASSET_FILES[name]


@lru_cache(maxsize=None)
def _hala_circuit_asset_text(name: str) -> str:
    return _hala_circuit_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_circuit_asset_json(name: str) -> Any:
    return json.loads(_hala_circuit_asset_text(name))


def _hala_circuit_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


def hala_circuit_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def hala_circuit_asset(name: str) -> Any:
    return copy.deepcopy(_hala_circuit_asset_json(name))


def hala_circuit_asset_text(name: str) -> str:
    return _hala_circuit_asset_text(name)


def hala_circuit_asset_path(name: str) -> str:
    return str(_hala_circuit_asset_path(name))


def hala_circuit_asset_digest(name: str) -> str:
    payload = _hala_circuit_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_circuit_assets() -> Dict[str, Any]:
    return {name: hala_circuit_asset(name) for name in hala_circuit_asset_names()}


def hala_circuit_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _hala_circuit_canonical(left[name])
        right_blob = _hala_circuit_canonical(right[name])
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


def hala_circuit_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, relative_path in _ASSET_FILES.items():
        target = root_path / relative_path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(_hala_circuit_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    return written


def hala_circuit_archive_asset(root: Union[str, Path], name: str) -> str:
    target = _hala_circuit_archive_target(root, name)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(_hala_circuit_asset_text(name), encoding="utf-8")
    return str(target)


def hala_circuit_archived_asset_text(root: Union[str, Path], name: str) -> str:
    return _hala_circuit_archive_target(root, name).read_text(encoding="utf-8")


def hala_circuit_archived_asset(root: Union[str, Path], name: str) -> Any:
    return json.loads(hala_circuit_archived_asset_text(root, name))


def hala_circuit_archived_asset_status(
    root: Union[str, Path],
    name: str,
) -> Dict[str, Any]:
    target = _hala_circuit_archive_target(root, name)
    expected_blob = _hala_circuit_canonical(hala_circuit_asset(name))
    expected_digest = hashlib.sha256(expected_blob.encode("utf-8")).hexdigest()

    status: Dict[str, Any] = {
        "name": name,
        "asset_path": _ASSET_FILES[name],
        "archived_path": str(target),
        "exists": target.exists(),
        "in_sync": False,
        "expected_digest": expected_digest,
        "actual_digest": None,
        "drift_fields": (),
    }

    if not target.exists():
        status["drift_fields"] = ("missing",)
        return status

    archived_text = target.read_text(encoding="utf-8")
    try:
        archived_blob = _hala_circuit_canonical(json.loads(archived_text))
    except json.JSONDecodeError:
        status["actual_digest"] = hashlib.sha256(archived_text.encode("utf-8")).hexdigest()
        status["drift_fields"] = ("invalid_json",)
        return status

    actual_digest = hashlib.sha256(archived_blob.encode("utf-8")).hexdigest()
    status["actual_digest"] = actual_digest
    status["in_sync"] = actual_digest == expected_digest
    status["drift_fields"] = () if status["in_sync"] else ("content_mismatch",)
    return status


def hala_circuit_verify_archived_assets(root: Union[str, Path]) -> Dict[str, Any]:
    statuses = tuple(
        hala_circuit_archived_asset_status(root, name)
        for name in hala_circuit_asset_names()
    )
    missing_assets = tuple(
        status["name"]
        for status in statuses
        if "missing" in status["drift_fields"]
    )
    drifted_assets = tuple(
        status["name"]
        for status in statuses
        if status["drift_fields"] and "missing" not in status["drift_fields"]
    )
    return {
        "root_path": str(Path(root)),
        "checked_assets": len(statuses),
        "in_sync": not missing_assets and not drifted_assets,
        "missing_assets": missing_assets,
        "drifted_assets": drifted_assets,
        "asset_statuses": statuses,
    }


def _hala_circuit_foundation_freeze_manifest() -> Dict[str, Any]:
    foundation_packet = hala_circuit_asset("foundation_packet")
    workspace_entry = hala_circuit_asset("foundation_workspace_entry")
    return {
        **copy.deepcopy(foundation_packet),
        "foundation_packet": copy.deepcopy(foundation_packet),
        "workspace_entry": workspace_entry,
        "public_sample_packages": copy.deepcopy(
            foundation_packet.get("public_sample_packages", [])
        ),
        "route_contracts": copy.deepcopy(foundation_packet.get("route_contracts", [])),
        "workflow_reviews": copy.deepcopy(workspace_entry.get("workflow_reviews", [])),
    }


CIRCUIT_FOUNDATION_PACKET = hala_circuit_asset("foundation_packet")
CIRCUIT_FOUNDATION_FREEZE_MANIFEST = _hala_circuit_foundation_freeze_manifest()
CIRCUIT_FOUNDATION_WORKSPACE_ENTRY = hala_circuit_asset("foundation_workspace_entry")
CIRCUIT_TEACHING_VOLTAGE_DIVIDER = hala_circuit_asset("teaching_voltage_divider")
CIRCUIT_DEVICE_LIBRARY_RC_FILTER_REPRO = hala_circuit_asset("device_library_rc_filter_repro")
CIRCUIT_SOLVER_CONDITION_LC_STARTUP = hala_circuit_asset("solver_condition_lc_startup")
CIRCUIT_SCHEMATIC_BOUNDARY_CONFIRMATION_CONTRACT = hala_circuit_asset(
    "schematic_boundary_confirmation_contract"
)
CIRCUIT_DEVICE_LIBRARY_LOADING_CONTRACT = hala_circuit_asset("device_library_loading_contract")
CIRCUIT_SOLVER_CONDITION_SETUP_CONTRACT = hala_circuit_asset("solver_condition_setup_contract")
CIRCUIT_EXTERNAL_REFERENCE_EXIT = hala_circuit_asset("external_reference_exit")
CIRCUIT_HARDWARE_PROMOTION_EVALUATION = hala_circuit_asset("hardware_promotion_evaluation")


__all__ = [
    "CIRCUIT_FOUNDATION_PACKET",
    "CIRCUIT_FOUNDATION_FREEZE_MANIFEST",
    "CIRCUIT_FOUNDATION_WORKSPACE_ENTRY",
    "CIRCUIT_TEACHING_VOLTAGE_DIVIDER",
    "CIRCUIT_DEVICE_LIBRARY_RC_FILTER_REPRO",
    "CIRCUIT_SOLVER_CONDITION_LC_STARTUP",
    "CIRCUIT_SCHEMATIC_BOUNDARY_CONFIRMATION_CONTRACT",
    "CIRCUIT_DEVICE_LIBRARY_LOADING_CONTRACT",
    "CIRCUIT_SOLVER_CONDITION_SETUP_CONTRACT",
    "CIRCUIT_EXTERNAL_REFERENCE_EXIT",
    "CIRCUIT_HARDWARE_PROMOTION_EVALUATION",
    "hala_circuit_archive_asset",
    "hala_circuit_asset_names",
    "hala_circuit_asset",
    "hala_circuit_asset_text",
    "hala_circuit_asset_path",
    "hala_circuit_asset_digest",
    "hala_circuit_assets",
    "hala_circuit_archived_asset",
    "hala_circuit_archived_asset_status",
    "hala_circuit_archived_asset_text",
    "hala_circuit_compare_assets",
    "hala_circuit_archive_assets",
    "hala_circuit_verify_archived_assets",
]
