from __future__ import annotations

import copy
import hashlib
import json
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Sequence, Tuple, Union

from hala._paths import hala_resource_root


_ASSET_FILES = {
    "finite_volume_foundation_freeze_manifest": "assets/control_volume_finite_volume_foundation_freeze.json",
    "foundation_packet": "foundation_packet.json",
    "workspace_entry": "workspace_entry.json",
    "control_volume_scalar_transport_teaching_sample": "teaching_samples/control_volume_scalar_transport.json",
    "mesh_import_boundary_reproduction": "research_samples/mesh_import_boundary_reproduction.json",
    "industrial_regression_case_pack": "industrial_samples/regression_case_pack.json",
    "foundation_frozen_face_update_baseline": "performance_profiles/foundation_frozen_face_update_baseline.json",
    "hardware_promotion_evaluation": "performance_profiles/hardware_promotion_evaluation.json",
}

_SAMPLE_ASSET_BY_ID = {
    "teaching_scalar_transport_1d": "control_volume_scalar_transport_teaching_sample",
    "research_mesh_import_boundary_reproduction": "mesh_import_boundary_reproduction",
    "industrial_regression_mixing_channel": "industrial_regression_case_pack",
}

_ASSET_NAME_BY_RELATIVE_PATH = {
    relative_path.replace("\\", "/"): name for name, relative_path in _ASSET_FILES.items()
}

_RESULT_OBJECT_PACK_ASSET_PREFIX = (
    "fluid_thermal_result_object_package/result_object_pack/"
)
_CONTROL_VOLUME_OBJECT_ASSET_PREFIX = (
    "fluid_thermal_result_object_package/control_volume_object/"
)
_FIELD_CACHE_PACK_ASSET_PREFIX = "solver_and_field_cache_package/field_cache_pack/"
_FLUX_TABLE_ASSET_PREFIX = "solver_and_field_cache_package/flux_table/"
_DISCRETIZATION_RECORD_ASSET_PREFIX = (
    "solver_and_field_cache_package/discretization_record/"
)
_INTERPRETATION_REPORT_ASSET_PREFIX = (
    "fluid_thermal_result_object_package/interpretation_report/"
)
_REGRESSION_SAMPLE_PACK_ASSET_PREFIX = (
    "industrial_case_and_public_regression_package/finite_volume_sample_pack/"
)
_TOPIC_SHELL_ROOT = "topic_shells"


def _hala_physics_fv_repo_root() -> Path:
    return hala_resource_root(__file__).parent


def _hala_physics_fv_asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-physics")


def _hala_physics_fv_asset_path(name: str) -> Path:
    try:
        relative_path = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown finite-volume asset: {name}") from exc
    return _hala_physics_fv_asset_dir() / relative_path


def _hala_physics_fv_relative_asset_path(asset_path: Union[str, Path]) -> str:
    value = str(asset_path).strip().replace("\\", "/")
    if not value:
        return ""
    asset_root = str(_hala_physics_fv_asset_dir()).replace("\\", "/").rstrip("/")
    if value.startswith(f"{asset_root}/"):
        value = value[len(asset_root) + 1 :]
    return value.lstrip("/")


def _hala_physics_fv_asset_name_from_path(asset_path: Union[str, Path]) -> str | None:
    return _ASSET_NAME_BY_RELATIVE_PATH.get(_hala_physics_fv_relative_asset_path(asset_path))


@lru_cache(maxsize=None)
def _hala_physics_fv_asset_text(name: str) -> str:
    return _hala_physics_fv_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_physics_fv_asset_json(name: str) -> Any:
    return json.loads(_hala_physics_fv_asset_text(name))


def _hala_physics_fv_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


def _hala_physics_fv_write_json(target: Path, value: Any) -> None:
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(_hala_physics_fv_canonical(value), encoding="utf-8")


def _hala_physics_fv_read_json(path: Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def _hala_physics_fv_normalize_sync_assets(assets: Mapping[str, Any]) -> Dict[str, Any]:
    normalized = copy.deepcopy(dict(assets))
    manifest = normalized.get("finite_volume_foundation_freeze_manifest")
    if isinstance(manifest, dict):
        inventory = manifest.get("asset_inventory")
        if isinstance(inventory, list):
            for item in inventory:
                if isinstance(item, dict) and "digest" in item:
                    item["digest"] = None
    return normalized


def _hala_physics_fv_strip_compare_noise(value: Any) -> Any:
    if isinstance(value, Mapping):
        return {
            str(key): _hala_physics_fv_strip_compare_noise(child)
            for key, child in value.items()
            if str(key) not in {"diagnostics", "surface_packet", "hardware_lane"}
        }
    if isinstance(value, list):
        return [_hala_physics_fv_strip_compare_noise(item) for item in value]
    if isinstance(value, tuple):
        return tuple(_hala_physics_fv_strip_compare_noise(item) for item in value)
    return copy.deepcopy(value)


def hala_physics_fv_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def hala_physics_fv_asset(name: str) -> Any:
    return copy.deepcopy(_hala_physics_fv_asset_json(name))


def hala_physics_fv_asset_text(name: str) -> str:
    return _hala_physics_fv_asset_text(name)


def hala_physics_fv_asset_path(name: str) -> str:
    return str(_hala_physics_fv_asset_path(name))


def hala_physics_fv_asset_digest(name: str) -> str:
    payload = _hala_physics_fv_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_physics_fv_assets() -> Dict[str, Any]:
    return {name: hala_physics_fv_asset(name) for name in hala_physics_fv_asset_names()}


def hala_physics_fv_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _hala_physics_fv_canonical(left[name])
        right_blob = _hala_physics_fv_canonical(right[name])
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


def hala_physics_fv_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, relative_path in _ASSET_FILES.items():
        target = root_path / relative_path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(_hala_physics_fv_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    return written


def hala_physics_fv_asset_manifest() -> tuple[Dict[str, Any], ...]:
    manifest = []
    for name in hala_physics_fv_asset_names():
        payload = _hala_physics_fv_asset_text(name)
        manifest.append(
            {
                "asset": name,
                "path": hala_physics_fv_asset_path(name),
                "digest": hashlib.sha256(payload.encode("utf-8")).hexdigest(),
                "bytes": len(payload.encode("utf-8")),
            }
        )
    return tuple(manifest)


@lru_cache(maxsize=1)
def hala_physics_fv_load_foundation_packet():
    from hala.physics.finite_volume import _foundation_packet_from_mapping

    return _foundation_packet_from_mapping(_hala_physics_fv_asset_json("foundation_packet"))


def hala_physics_fv_load_foundation_freeze_manifest() -> Dict[str, Any]:
    return hala_physics_fv_asset("finite_volume_foundation_freeze_manifest")


@lru_cache(maxsize=1)
def hala_physics_fv_load_foundation_manifest() -> Dict[str, Any]:
    return _hala_physics_fv_asset_json("finite_volume_foundation_freeze_manifest")


@lru_cache(maxsize=1)
def hala_physics_fv_load_workspace_entry():
    from hala.physics.finite_volume import _workspace_entry_from_mapping

    return _workspace_entry_from_mapping(_hala_physics_fv_asset_json("workspace_entry"))


@lru_cache(maxsize=1)
def hala_physics_fv_load_foundation_commitment_ledger():
    from hala.physics.finite_volume import _foundation_commitment_ledger_from_packet

    return _foundation_commitment_ledger_from_packet(
        hala_physics_fv_load_foundation_packet()
    )


@lru_cache(maxsize=1)
def hala_physics_fv_load_acceptance_thresholds():
    from hala.physics.finite_volume import _acceptance_thresholds_from_mapping

    return _acceptance_thresholds_from_mapping(
        dict(hala_physics_fv_load_foundation_packet().acceptance_thresholds)
    )


@lru_cache(maxsize=1)
def hala_physics_fv_load_foundation_readiness():
    return hala_physics_fv_load_foundation_packet().readiness


@lru_cache(maxsize=1)
def _hala_physics_fv_loaded_acceptance_suite() -> Tuple[Any, ...]:
    return tuple(hala_physics_fv_load_foundation_packet().acceptance_cases)


def hala_physics_fv_load_acceptance_suite(*, public_only: bool = False):
    cases = _hala_physics_fv_loaded_acceptance_suite()
    if public_only:
        return tuple(case for case in cases if case.public)
    return cases


def hala_physics_fv_load_acceptance_case(case_id: str):
    for case in _hala_physics_fv_loaded_acceptance_suite():
        if case.case_id == case_id:
            return case
    raise KeyError(f"unknown finite-volume acceptance case: {case_id}")


@lru_cache(maxsize=1)
def hala_physics_fv_load_face_update_baseline():
    from hala.physics.finite_volume import _face_update_baseline_from_mapping

    return _face_update_baseline_from_mapping(
        _hala_physics_fv_asset_json("foundation_frozen_face_update_baseline")
    )


@lru_cache(maxsize=1)
def hala_physics_fv_load_hardware_promotion_evaluation():
    from hala.physics.finite_volume import _hardware_promotion_evaluation_from_mapping

    return _hardware_promotion_evaluation_from_mapping(
        _hala_physics_fv_asset_json("hardware_promotion_evaluation")
    )


def _hala_physics_fv_sample_asset_name(sample_id: str) -> str:
    try:
        return _SAMPLE_ASSET_BY_ID[sample_id]
    except KeyError as exc:
        raise KeyError(f"unknown finite-volume sample id: {sample_id}") from exc


@lru_cache(maxsize=None)
def hala_physics_fv_load_regression_sample_pack(sample_id: str):
    from hala.physics.finite_volume import _regression_sample_pack_from_mapping

    asset_name = _hala_physics_fv_sample_asset_name(sample_id)
    return _regression_sample_pack_from_mapping(_hala_physics_fv_asset_json(asset_name))


@lru_cache(maxsize=1)
def _hala_physics_fv_loaded_regression_sample_packs() -> Tuple[Any, ...]:
    return tuple(
        hala_physics_fv_load_regression_sample_pack(sample_id)
        for sample_id in _SAMPLE_ASSET_BY_ID
    )


def hala_physics_fv_load_regression_sample_packs(*, public_only: bool = False):
    packs = _hala_physics_fv_loaded_regression_sample_packs()
    if public_only:
        return tuple(pack for pack in packs if pack.public)
    return packs


def hala_physics_fv_load_result_object_pack(sample_id: str):
    return hala_physics_fv_load_regression_sample_pack(sample_id).result_object_pack


def hala_physics_fv_load_field_cache_pack(sample_id: str):
    return hala_physics_fv_load_regression_sample_pack(sample_id).field_cache_pack


def hala_physics_fv_load_control_volume_object(sample_id: str):
    return hala_physics_fv_load_result_object_pack(sample_id).control_volume_object


def hala_physics_fv_load_flux_table(sample_id: str):
    return hala_physics_fv_load_field_cache_pack(sample_id).flux_table


def hala_physics_fv_load_discretization_record(sample_id: str):
    return hala_physics_fv_load_field_cache_pack(sample_id).discretization_record


def hala_physics_fv_load_interpretation_report(sample_id: str):
    return hala_physics_fv_load_result_object_pack(sample_id).interpretation_report


def _hala_physics_fv_live_foundation_record_documents(
    record_kind: str,
) -> Dict[str, Any]:
    from hala.physics.finite_volume import (
        finite_volume_formal_objects,
        finite_volume_stage_deliverables,
        finite_volume_template_assets,
    )

    if record_kind == "formal_object":
        records = finite_volume_formal_objects()
    elif record_kind == "template_asset":
        records = finite_volume_template_assets()
    elif record_kind == "stage_deliverable":
        records = finite_volume_stage_deliverables()
    else:
        raise KeyError(f"unknown finite-volume foundation record kind: {record_kind}")

    documents: Dict[str, Any] = {}
    for record in records:
        key = _hala_physics_fv_package_document_key(record.asset_path)
        if key:
            documents[key] = record.to_dict()
    return documents


def _hala_physics_fv_archived_foundation_record_documents(
    root: Union[str, Path],
    *,
    packet_field: str,
) -> Dict[str, Any]:
    foundation_packet_path = Path(root) / "live_assets" / "foundation_packet.json"
    if not foundation_packet_path.is_file():
        return {}
    foundation_packet = _hala_physics_fv_read_json(foundation_packet_path)
    documents: Dict[str, Any] = {}
    for item in foundation_packet.get(packet_field, ()):
        if not isinstance(item, dict):
            continue
        key = _hala_physics_fv_package_document_key(str(item.get("asset_path", "")))
        if key:
            documents[key] = copy.deepcopy(item)
    return documents


def _hala_physics_fv_foundation_record_mapping(
    asset_path: Union[str, Path],
    *,
    root: Union[str, Path, None] = None,
    record_kind: str,
    packet_field: str,
    label: str,
) -> Dict[str, Any]:
    key = _hala_physics_fv_package_document_key(asset_path)
    documents = (
        _hala_physics_fv_live_foundation_record_documents(record_kind)
        if root is None
        else _hala_physics_fv_archived_foundation_record_documents(
            root,
            packet_field=packet_field,
        )
    )
    if not key or key not in documents:
        raise KeyError(f"unknown finite-volume {label}: {asset_path}")
    return copy.deepcopy(documents[key])


def hala_physics_fv_load_formal_object_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _formal_object_from_mapping

    return _formal_object_from_mapping(
        _hala_physics_fv_foundation_record_mapping(
            asset_path,
            root=root,
            record_kind="formal_object",
            packet_field="formal_objects",
            label="formal object asset",
        )
    )


def hala_physics_fv_load_template_asset_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _template_asset_from_mapping

    return _template_asset_from_mapping(
        _hala_physics_fv_foundation_record_mapping(
            asset_path,
            root=root,
            record_kind="template_asset",
            packet_field="template_assets",
            label="template asset",
        )
    )


def hala_physics_fv_load_stage_deliverable_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _stage_deliverable_from_mapping

    return _stage_deliverable_from_mapping(
        _hala_physics_fv_foundation_record_mapping(
            asset_path,
            root=root,
            record_kind="stage_deliverable",
            packet_field="stage_deliverables",
            label="stage deliverable asset",
        )
    )


def _hala_physics_fv_package_document_mapping(
    asset_path: Union[str, Path],
    *,
    root: Union[str, Path, None] = None,
    prefix: str | None = None,
    label: str = "package document",
) -> Dict[str, Any]:
    key = _hala_physics_fv_package_document_key(asset_path)
    documents = _hala_physics_fv_live_package_documents()
    if (
        not key
        or key not in documents
        or (prefix is not None and not key.startswith(prefix))
    ):
        raise KeyError(f"unknown finite-volume {label}: {asset_path}")
    if root is None:
        return copy.deepcopy(documents[key])
    resolved_path = Path(root) / f"{key}.json"
    if not resolved_path.is_file():
        raise KeyError(f"unknown finite-volume {label}: {asset_path}")
    return _hala_physics_fv_read_json(resolved_path)


def _hala_physics_fv_archived_package_documents(
    root: Union[str, Path],
) -> Dict[str, Any]:
    root_path = Path(root)
    documents: Dict[str, Any] = {}
    for asset_path in _hala_physics_fv_live_package_documents():
        document_path = root_path / f"{asset_path}.json"
        if document_path.is_file():
            documents[asset_path] = _hala_physics_fv_read_json(document_path)
    return documents


def hala_physics_fv_load_result_object_pack_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _result_object_pack_from_mapping

    return _result_object_pack_from_mapping(
        _hala_physics_fv_package_document_mapping(
            asset_path,
            root=root,
            prefix=_RESULT_OBJECT_PACK_ASSET_PREFIX,
            label="result-object pack asset",
        )
    )


def hala_physics_fv_load_field_cache_pack_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _field_cache_pack_from_mapping

    return _field_cache_pack_from_mapping(
        _hala_physics_fv_package_document_mapping(
            asset_path,
            root=root,
            prefix=_FIELD_CACHE_PACK_ASSET_PREFIX,
            label="field-cache pack asset",
        )
    )


def hala_physics_fv_load_regression_sample_pack_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _regression_sample_pack_from_mapping

    return _regression_sample_pack_from_mapping(
        _hala_physics_fv_package_document_mapping(
            asset_path,
            root=root,
            prefix=_REGRESSION_SAMPLE_PACK_ASSET_PREFIX,
            label="regression-sample pack asset",
        )
    )


def hala_physics_fv_load_control_volume_object_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _control_volume_from_mapping

    return _control_volume_from_mapping(
        _hala_physics_fv_package_document_mapping(
            asset_path,
            root=root,
            prefix=_CONTROL_VOLUME_OBJECT_ASSET_PREFIX,
            label="control-volume object asset",
        )
    )


def hala_physics_fv_load_flux_table_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _flux_table_from_mapping

    return _flux_table_from_mapping(
        _hala_physics_fv_package_document_mapping(
            asset_path,
            root=root,
            prefix=_FLUX_TABLE_ASSET_PREFIX,
            label="flux-table asset",
        )
    )


def hala_physics_fv_load_discretization_record_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _discretization_record_from_mapping

    return _discretization_record_from_mapping(
        _hala_physics_fv_package_document_mapping(
            asset_path,
            root=root,
            prefix=_DISCRETIZATION_RECORD_ASSET_PREFIX,
            label="discretization-record asset",
        )
    )


def hala_physics_fv_load_interpretation_report_by_asset_path(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
):
    from hala.physics.finite_volume import _interpretation_report_from_mapping

    return _interpretation_report_from_mapping(
        _hala_physics_fv_package_document_mapping(
            asset_path,
            root=root,
            prefix=_INTERPRETATION_REPORT_ASSET_PREFIX,
            label="interpretation-report asset",
        )
    )


def _hala_physics_fv_package_document_key(asset_path: Union[str, Path]) -> str:
    value = str(asset_path).strip().replace("\\", "/").rstrip("/")
    if not value:
        return ""
    if value.endswith(".json"):
        value = value[:-5]
    return value.lstrip("/")


def _hala_physics_fv_unique_targets(values: Any) -> Tuple[str, ...]:
    seen = set()
    ordered = []
    for value in values:
        target = str(value).strip()
        if not target or target in seen:
            continue
        seen.add(target)
        ordered.append(target)
    return tuple(ordered)


def _hala_physics_fv_sync_target_breakdown(
    workspace_entry: Any,
) -> Dict[str, Tuple[str, ...]]:
    whole_machine_targets = _hala_physics_fv_unique_targets(
        route.target
        for route in workspace_entry.route_contracts
        if bool(getattr(route, "public", True))
        and str(getattr(route, "target", "")).strip()
    )
    integration_targets = _hala_physics_fv_unique_targets(
        workspace_entry.integration_targets
    )
    package_integration_targets = tuple(
        target for target in integration_targets if target not in set(whole_machine_targets)
    )
    return {
        "integration_targets": integration_targets,
        "package_integration_targets": package_integration_targets,
        "whole_machine_targets": whole_machine_targets,
    }


def _hala_physics_fv_live_package_documents() -> Dict[str, Any]:
    documents: Dict[str, Any] = {}
    for asset_name in _SAMPLE_ASSET_BY_ID.values():
        regression_pack = hala_physics_fv_asset(asset_name)
        result_pack = regression_pack.get("result_object_pack")
        field_pack = regression_pack.get("field_cache_pack")
        control_volume = (
            result_pack.get("control_volume_object")
            if isinstance(result_pack, Mapping)
            else None
        )
        interpretation_report = (
            result_pack.get("interpretation_report")
            if isinstance(result_pack, Mapping)
            else None
        )
        flux_table = (
            field_pack.get("flux_table")
            if isinstance(field_pack, Mapping)
            else None
        )
        discretization_record = (
            field_pack.get("discretization_record")
            if isinstance(field_pack, Mapping)
            else None
        )
        regression_key = _hala_physics_fv_package_document_key(
            str(regression_pack.get("asset_path", ""))
        )
        result_key = _hala_physics_fv_package_document_key(
            str(result_pack.get("asset_path", "")) if isinstance(result_pack, Mapping) else ""
        )
        field_key = _hala_physics_fv_package_document_key(
            str(field_pack.get("asset_path", "")) if isinstance(field_pack, Mapping) else ""
        )
        control_volume_key = _hala_physics_fv_package_document_key(
            str(control_volume.get("asset_path", ""))
            if isinstance(control_volume, Mapping)
            else ""
        )
        interpretation_report_key = _hala_physics_fv_package_document_key(
            str(interpretation_report.get("asset_path", ""))
            if isinstance(interpretation_report, Mapping)
            else ""
        )
        flux_table_key = _hala_physics_fv_package_document_key(
            str(flux_table.get("asset_path", ""))
            if isinstance(flux_table, Mapping)
            else ""
        )
        discretization_record_key = _hala_physics_fv_package_document_key(
            str(discretization_record.get("asset_path", ""))
            if isinstance(discretization_record, Mapping)
            else ""
        )
        if (
            not regression_key
            or not result_key
            or not field_key
            or not control_volume_key
            or not interpretation_report_key
            or not flux_table_key
            or not discretization_record_key
            or not isinstance(result_pack, Mapping)
            or not isinstance(field_pack, Mapping)
            or not isinstance(control_volume, Mapping)
            or not isinstance(interpretation_report, Mapping)
            or not isinstance(flux_table, Mapping)
            or not isinstance(discretization_record, Mapping)
        ):
            raise ValueError(
                f"frozen finite-volume regression asset is malformed: {asset_name}"
            )
        documents[result_key] = copy.deepcopy(dict(result_pack))
        documents[field_key] = copy.deepcopy(dict(field_pack))
        documents[regression_key] = copy.deepcopy(regression_pack)
        documents[control_volume_key] = copy.deepcopy(dict(control_volume))
        documents[interpretation_report_key] = copy.deepcopy(dict(interpretation_report))
        documents[flux_table_key] = copy.deepcopy(dict(flux_table))
        documents[discretization_record_key] = copy.deepcopy(dict(discretization_record))
    return documents


def hala_physics_fv_package_documents() -> Dict[str, Any]:
    return copy.deepcopy(_hala_physics_fv_live_package_documents())


def hala_physics_fv_package_document(
    asset_path: Union[str, Path],
) -> Dict[str, Any] | None:
    key = _hala_physics_fv_package_document_key(asset_path)
    if not key:
        return None
    document = _hala_physics_fv_live_package_documents().get(key)
    return None if document is None else copy.deepcopy(document)


def hala_physics_fv_package_document_read(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
) -> str:
    key = _hala_physics_fv_package_document_key(asset_path)
    if not key or key not in _hala_physics_fv_live_package_documents():
        raise KeyError(f"unknown finite-volume package document: {asset_path}")
    if root is None:
        return _hala_physics_fv_canonical(_hala_physics_fv_live_package_documents()[key])
    return (Path(root) / f"{key}.json").read_text(encoding="utf-8")


def hala_physics_fv_package_document_status(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
) -> Dict[str, Any] | None:
    key = _hala_physics_fv_package_document_key(asset_path)
    document = hala_physics_fv_package_document(asset_path)
    if not key or document is None:
        return None

    expected_payload = _hala_physics_fv_strip_compare_noise(document)
    expected_digest = hashlib.sha256(
        _hala_physics_fv_canonical(expected_payload).encode("utf-8")
    ).hexdigest()
    archive_path = f"{key}.json"
    resolved_path = archive_path if root is None else str(Path(root) / archive_path)
    actual_digest = expected_digest if root is None else None
    drift_fields = []
    exists = True
    in_sync = True

    if root is not None:
        exists = Path(resolved_path).exists()
        in_sync = False
        if exists:
            try:
                actual_document = _hala_physics_fv_read_json(Path(resolved_path))
            except json.JSONDecodeError:
                drift_fields.append("json_invalid")
            else:
                actual_payload = _hala_physics_fv_strip_compare_noise(actual_document)
                actual_digest = hashlib.sha256(
                    _hala_physics_fv_canonical(actual_payload).encode("utf-8")
                ).hexdigest()
                in_sync = actual_payload == expected_payload
                if not in_sync:
                    drift_fields.append("content")

    return {
        "package_key": key,
        "asset_path": archive_path,
        "resolved_path": resolved_path,
        "exists": exists,
        "in_sync": in_sync,
        "expected_digest": expected_digest,
        "actual_digest": actual_digest,
        "drift_fields": tuple(drift_fields),
    }


def hala_physics_fv_write_package_document(
    asset_path: Union[str, Path],
    root: Union[str, Path],
) -> str:
    document = hala_physics_fv_package_document(asset_path)
    key = _hala_physics_fv_package_document_key(asset_path)
    if document is None or not key:
        raise KeyError(f"unknown finite-volume package document: {asset_path}")
    target = Path(root) / f"{key}.json"
    _hala_physics_fv_write_json(target, document)
    return str(target)


def hala_physics_fv_write_package_documents(
    root: Union[str, Path],
    asset_paths: Sequence[Union[str, Path]] | None = None,
) -> Dict[str, str]:
    if asset_paths is None:
        documents = _hala_physics_fv_live_package_documents()
    else:
        documents = {}
        for asset_path in asset_paths:
            key = _hala_physics_fv_package_document_key(asset_path)
            documents[key] = _hala_physics_fv_package_document_mapping(asset_path)
    written: Dict[str, str] = {}
    for key, document in documents.items():
        if not key:
            raise KeyError("unknown finite-volume package document: ''")
        target = Path(root) / f"{key}.json"
        _hala_physics_fv_write_json(target, document)
        written[key] = str(target)
    return written


def _hala_physics_fv_stage_key(stage: Any = None) -> str:
    if stage is None:
        return hala_physics_fv_load_foundation_packet().stage.value
    value = str(getattr(stage, "value", stage)).strip().replace("\\", "/")
    return value or hala_physics_fv_load_foundation_packet().stage.value


def _hala_physics_fv_topic_shell_asset_path(topic_id: str, stage: str) -> str:
    return f"{_TOPIC_SHELL_ROOT}/{topic_id}/{stage}.json"


def _hala_physics_fv_topic_shell_reference(
    topic_reference: Union[str, Path],
    stage: Any = None,
) -> Tuple[str, str]:
    stage_key = _hala_physics_fv_stage_key(stage)
    value = str(topic_reference).strip().replace("\\", "/").rstrip("/")
    if not value:
        return "", stage_key
    if value.endswith(".json"):
        value = value[:-5]
    prefix = f"{_TOPIC_SHELL_ROOT}/"
    if value.startswith(prefix):
        value = value[len(prefix) :]
        if "/" in value:
            topic_id, inferred_stage = value.rsplit("/", 1)
            return topic_id.lstrip("/"), inferred_stage if stage is None else stage_key
    return value.lstrip("/"), stage_key


def _hala_physics_fv_live_topic_shell_documents(
    stage: Any = None,
) -> Dict[str, Any]:
    foundation_packet = hala_physics_fv_load_foundation_packet()
    workspace_entry = hala_physics_fv_load_workspace_entry()
    stage_key = _hala_physics_fv_stage_key(stage)
    documents: Dict[str, Any] = {}

    for topic_order, workflow in enumerate(foundation_packet.workflows, start=1):
        topic_id = workflow.workflow_id
        template_assets = [
            item for item in foundation_packet.template_assets if item.workflow_id == topic_id
        ]
        regression_samples = [
            item for item in workspace_entry.regression_samples if item.workflow_id == topic_id
        ]
        acceptance_cases = [
            item
            for item in foundation_packet.acceptance_cases
            if _hala_physics_fv_stage_key(item.stage) == stage_key
            and topic_id in item.workflow_lanes
        ]
        capability_contracts = [
            item
            for item in foundation_packet.capability_contracts
            if _hala_physics_fv_stage_key(item.availability_stage) == stage_key
            and topic_id in item.owner_workflows
        ]
        route_contracts = [
            item for item in workspace_entry.route_contracts if topic_id in item.workflow_ids
        ]
        relationship_contracts = [
            item
            for item in foundation_packet.relationship_contracts
            if item.counterpart == topic_id
        ]
        shared_recovery_points = [
            item
            for item in foundation_packet.shared_recovery_points
            if topic_id in item.trigger_workflows
        ]
        template_asset_paths = {item.asset_path for item in template_assets}
        regression_asset_paths = {item.asset_path for item in regression_samples}
        stage_deliverables = [
            item
            for item in foundation_packet.stage_deliverables
            if _hala_physics_fv_stage_key(item.stage) == stage_key
            and item.asset_path in template_asset_paths | regression_asset_paths
        ]
        workspace_targets = _hala_physics_fv_unique_targets(
            target
            for sample in regression_samples
            for target in sample.result_object_pack.workspace_targets
        )
        whole_machine_targets = _hala_physics_fv_unique_targets(
            route.target
            for route in route_contracts
            if bool(getattr(route, "public", True))
            and str(getattr(route, "target", "")).strip()
        )
        package_integration_targets = tuple(
            target for target in workspace_targets if target not in set(whole_machine_targets)
        )
        integration_targets = _hala_physics_fv_unique_targets(
            (*package_integration_targets, *whole_machine_targets)
        )

        if not any(
            (
                template_assets,
                regression_samples,
                acceptance_cases,
                capability_contracts,
                route_contracts,
                relationship_contracts,
                shared_recovery_points,
                stage_deliverables,
            )
        ):
            continue

        documents[topic_id] = {
            "topic_id": topic_id,
            "topic_order": topic_order,
            "display_name": workflow.display_name,
            "stage": stage_key,
            "asset_path": _hala_physics_fv_topic_shell_asset_path(topic_id, stage_key),
            "workflow": workflow.to_dict(),
            "template_ids": [item.template_id for item in template_assets],
            "sample_ids": [item.sample_id for item in regression_samples],
            "acceptance_case_ids": [item.case_id for item in acceptance_cases],
            "template_assets": [item.to_dict() for item in template_assets],
            "regression_samples": [item.to_dict() for item in regression_samples],
            "acceptance_cases": [item.to_dict() for item in acceptance_cases],
            "stage_deliverables": [item.to_dict() for item in stage_deliverables],
            "capability_contracts": [item.to_dict() for item in capability_contracts],
            "relationship_contracts": [item.to_dict() for item in relationship_contracts],
            "shared_recovery_points": [item.to_dict() for item in shared_recovery_points],
            "route_contracts": [item.to_dict() for item in route_contracts],
            "package_integration_targets": list(package_integration_targets),
            "whole_machine_targets": list(whole_machine_targets),
            "integration_targets": list(integration_targets),
        }

    return documents


def _hala_physics_fv_archived_topic_shell_documents(
    root: Union[str, Path],
    stage: Any = None,
) -> Dict[str, Any]:
    root_path = Path(root)
    documents: Dict[str, Any] = {}
    for topic_id, document in _hala_physics_fv_live_topic_shell_documents(stage).items():
        document_path = root_path / str(document["asset_path"])
        if document_path.is_file():
            documents[topic_id] = _hala_physics_fv_read_json(document_path)
    return documents


def hala_physics_fv_topic_shell_documents(
    stage: Any = None,
    *,
    root: Union[str, Path, None] = None,
) -> Dict[str, Any]:
    documents = (
        _hala_physics_fv_live_topic_shell_documents(stage)
        if root is None
        else _hala_physics_fv_archived_topic_shell_documents(root, stage)
    )
    return copy.deepcopy(documents)


def hala_physics_fv_topic_shell_document(
    topic_reference: Union[str, Path],
    stage: Any = None,
    *,
    root: Union[str, Path, None] = None,
) -> Dict[str, Any] | None:
    topic_id, stage_key = _hala_physics_fv_topic_shell_reference(topic_reference, stage)
    if not topic_id:
        return None
    documents = (
        _hala_physics_fv_live_topic_shell_documents(stage_key)
        if root is None
        else _hala_physics_fv_archived_topic_shell_documents(root, stage_key)
    )
    document = documents.get(topic_id)
    return None if document is None else copy.deepcopy(document)


def hala_physics_fv_topic_shell_document_read(
    topic_reference: Union[str, Path],
    root: Union[str, Path, None] = None,
    stage: Any = None,
) -> str:
    document = hala_physics_fv_topic_shell_document(
        topic_reference,
        stage=stage,
        root=root,
    )
    if document is None:
        raise KeyError(f"unknown finite-volume topic shell document: {topic_reference}")
    if root is None:
        return _hala_physics_fv_canonical(document)
    return (Path(root) / document["asset_path"]).read_text(encoding="utf-8")


def hala_physics_fv_topic_shell_document_status(
    topic_reference: Union[str, Path],
    root: Union[str, Path, None] = None,
    stage: Any = None,
) -> Dict[str, Any] | None:
    expected_document = hala_physics_fv_topic_shell_document(
        topic_reference,
        stage=stage,
    )
    if expected_document is None:
        return None

    expected_digest = hashlib.sha256(
        _hala_physics_fv_canonical(expected_document).encode("utf-8")
    ).hexdigest()
    resolved_path = expected_document["asset_path"]
    actual_digest = expected_digest if root is None else None
    drift_fields = []
    exists = True
    in_sync = True

    if root is not None:
        resolved_path = str(Path(root) / expected_document["asset_path"])
        exists = Path(resolved_path).exists()
        in_sync = False
        if exists:
            try:
                actual_document = _hala_physics_fv_read_json(Path(resolved_path))
            except json.JSONDecodeError:
                drift_fields.append("json_invalid")
            else:
                actual_digest = hashlib.sha256(
                    _hala_physics_fv_canonical(actual_document).encode("utf-8")
                ).hexdigest()
                in_sync = actual_document == expected_document
                if not in_sync:
                    drift_fields.append("content")
        else:
            drift_fields.append("missing")

    return {
        "topic_id": expected_document["topic_id"],
        "stage": expected_document["stage"],
        "asset_path": expected_document["asset_path"],
        "resolved_path": resolved_path,
        "exists": exists,
        "in_sync": in_sync,
        "expected_digest": expected_digest,
        "actual_digest": actual_digest,
        "drift_fields": tuple(drift_fields),
    }


def hala_physics_fv_write_topic_shell_document(
    topic_reference: Union[str, Path],
    root: Union[str, Path],
    stage: Any = None,
) -> str:
    document = hala_physics_fv_topic_shell_document(topic_reference, stage=stage)
    if document is None:
        raise KeyError(f"unknown finite-volume topic shell document: {topic_reference}")
    target = Path(root) / document["asset_path"]
    _hala_physics_fv_write_json(target, document)
    return str(target)


def hala_physics_fv_write_topic_shell_documents(
    root: Union[str, Path],
    topic_references: Sequence[Union[str, Path]] | None = None,
    stage: Any = None,
) -> Dict[str, str]:
    if topic_references is None:
        documents = _hala_physics_fv_live_topic_shell_documents(stage)
    else:
        documents = {}
        for topic_reference in topic_references:
            document = hala_physics_fv_topic_shell_document(topic_reference, stage=stage)
            if document is None:
                raise KeyError(
                    f"unknown finite-volume topic shell document: {topic_reference}"
                )
            documents[document["topic_id"]] = document
    written: Dict[str, str] = {}
    for topic_id, document in documents.items():
        target = Path(root) / document["asset_path"]
        _hala_physics_fv_write_json(target, document)
        written[topic_id] = str(target)
    return written


def hala_physics_fv_foundation_asset_documents() -> Dict[str, Any]:
    frozen_assets = hala_physics_fv_assets()
    return {
        relative_path.replace("\\", "/"): frozen_assets[name]
        for name, relative_path in _ASSET_FILES.items()
    }


def hala_physics_fv_foundation_asset_document(
    asset_path: Union[str, Path],
) -> Dict[str, Any] | None:
    path = _hala_physics_fv_relative_asset_path(asset_path)
    if not path:
        return None
    document = hala_physics_fv_foundation_asset_documents().get(path)
    return None if document is None else copy.deepcopy(document)


def hala_physics_fv_foundation_asset_document_read(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
) -> str:
    path = _hala_physics_fv_relative_asset_path(asset_path)
    if not path or path not in hala_physics_fv_foundation_asset_documents():
        raise KeyError(f"unknown finite-volume foundation asset document: {asset_path}")
    root_path = Path(root) if root is not None else _hala_physics_fv_asset_dir()
    return (root_path / path).read_text(encoding="utf-8")


def hala_physics_fv_write_foundation_asset_document(
    asset_path: Union[str, Path],
    root: Union[str, Path],
) -> str:
    path = _hala_physics_fv_relative_asset_path(asset_path)
    document = hala_physics_fv_foundation_asset_document(asset_path)
    if document is None or not path:
        raise KeyError(f"unknown finite-volume foundation asset document: {asset_path}")
    target = Path(root) / path
    _hala_physics_fv_write_json(target, document)
    return str(target)


def hala_physics_fv_write_foundation_asset_documents(
    root: Union[str, Path],
    asset_paths: Sequence[Union[str, Path]] | None = None,
) -> Dict[str, str]:
    if asset_paths is None:
        documents = hala_physics_fv_foundation_asset_documents()
    else:
        documents = {}
        for asset_path in asset_paths:
            path = _hala_physics_fv_relative_asset_path(asset_path)
            document = hala_physics_fv_foundation_asset_document(asset_path)
            if document is None or not path:
                raise KeyError(
                    f"unknown finite-volume foundation asset document: {asset_path}"
                )
            documents[path] = document
    written: Dict[str, str] = {}
    for path, document in documents.items():
        target = Path(root) / path
        _hala_physics_fv_write_json(target, document)
        written[path] = str(target)
    return written


def hala_physics_fv_foundation_asset_status(
    asset_path: Union[str, Path],
    root: Union[str, Path, None] = None,
) -> Dict[str, Any] | None:
    path = _hala_physics_fv_relative_asset_path(asset_path)
    asset_name = _hala_physics_fv_asset_name_from_path(path)
    if not path or asset_name is None:
        return None

    expected_document = hala_physics_fv_foundation_asset_documents()[path]
    root_path = Path(root) if root is not None else _hala_physics_fv_asset_dir()
    resolved_path = root_path / path
    expected_payload = _hala_physics_fv_normalize_sync_assets(
        {asset_name: expected_document}
    )[asset_name]
    expected_digest = hashlib.sha256(
        _hala_physics_fv_canonical(expected_payload).encode("utf-8")
    ).hexdigest()
    actual_digest = None
    drift_fields = []
    in_sync = False

    if resolved_path.exists():
        try:
            actual_document = _hala_physics_fv_read_json(resolved_path)
        except json.JSONDecodeError:
            drift_fields.append("json_invalid")
        else:
            actual_payload = _hala_physics_fv_normalize_sync_assets(
                {asset_name: actual_document}
            )[asset_name]
            actual_digest = hashlib.sha256(
                _hala_physics_fv_canonical(actual_payload).encode("utf-8")
            ).hexdigest()
            in_sync = actual_payload == expected_payload
            if not in_sync:
                drift_fields.append("content")

    return {
        "asset_name": asset_name,
        "asset_path": path,
        "resolved_path": str(resolved_path),
        "exists": resolved_path.exists(),
        "in_sync": in_sync,
        "expected_digest": expected_digest,
        "actual_digest": actual_digest,
        "drift_fields": tuple(drift_fields),
    }


def hala_physics_fv_generated_asset_bundle() -> Dict[str, Any]:
    from hala.physics.finite_volume import (
        finite_volume_face_update_baseline,
        finite_volume_foundation_manifest,
        finite_volume_foundation_packet,
        finite_volume_hardware_promotion_evaluation,
        finite_volume_regression_sample_packs,
        finite_volume_workspace_entry,
    )

    live_bundle = hala_physics_fv_assets()
    regression_packs = {
        pack.sample_id: pack.to_dict() for pack in finite_volume_regression_sample_packs()
    }
    live_bundle["finite_volume_foundation_freeze_manifest"] = (
        finite_volume_foundation_manifest()
    )
    live_bundle["foundation_packet"] = finite_volume_foundation_packet().to_dict()
    live_bundle["workspace_entry"] = finite_volume_workspace_entry().to_dict()
    live_bundle["foundation_frozen_face_update_baseline"] = (
        finite_volume_face_update_baseline().to_dict()
    )
    live_bundle["hardware_promotion_evaluation"] = (
        finite_volume_hardware_promotion_evaluation().to_dict()
    )
    live_bundle["control_volume_scalar_transport_teaching_sample"] = regression_packs[
        "teaching_scalar_transport_1d"
    ]
    live_bundle["mesh_import_boundary_reproduction"] = regression_packs[
        "research_mesh_import_boundary_reproduction"
    ]
    live_bundle["industrial_regression_case_pack"] = regression_packs[
        "industrial_regression_mixing_channel"
    ]
    return live_bundle


def hala_physics_fv_live_asset_bundle() -> Dict[str, Any]:
    return hala_physics_fv_assets()


def hala_physics_fv_live_asset_drift_report() -> Dict[str, Any]:
    return hala_physics_fv_compare_assets(
        hala_physics_fv_assets(),
        hala_physics_fv_live_asset_bundle(),
    )


def hala_physics_fv_live_asset_sync_report() -> Dict[str, Any]:
    from hala.physics.finite_volume import (
        finite_volume_foundation_packet,
        finite_volume_workspace_entry,
    )

    asset_names = hala_physics_fv_asset_names()
    static_assets = _hala_physics_fv_normalize_sync_assets(hala_physics_fv_assets())
    live_assets = _hala_physics_fv_normalize_sync_assets(hala_physics_fv_live_asset_bundle())
    drift_report = hala_physics_fv_compare_assets(static_assets, live_assets)
    foundation_packet = finite_volume_foundation_packet()
    foundation_manifest = hala_physics_fv_load_foundation_freeze_manifest()
    workspace_entry = finite_volume_workspace_entry(public_only=True)
    target_breakdown = _hala_physics_fv_sync_target_breakdown(workspace_entry)
    added = tuple(drift_report["added"])
    removed = tuple(drift_report["removed"])
    changed = tuple(drift_report["changed"])

    return {
        "gate_id": "foundation_asset_sync",
        "stage": foundation_packet.stage.value,
        "version_semantics": str(foundation_manifest.get("version_semantics", "")),
        "expected_asset_count": len(asset_names),
        "static_asset_count": len(static_assets),
        "live_asset_count": len(live_assets),
        "public_sample_count": len(workspace_entry.regression_samples),
        "workspace_route_count": len(workspace_entry.route_contracts),
        "integration_target_count": len(target_breakdown["integration_targets"]),
        "package_integration_target_count": len(
            target_breakdown["package_integration_targets"]
        ),
        "whole_machine_target_count": len(target_breakdown["whole_machine_targets"]),
        "integration_targets": list(target_breakdown["integration_targets"]),
        "package_integration_targets": list(
            target_breakdown["package_integration_targets"]
        ),
        "whole_machine_targets": list(target_breakdown["whole_machine_targets"]),
        "added_count": len(added),
        "removed_count": len(removed),
        "changed_count": len(changed),
        "passes": not added and not removed and not changed,
        "drift_report": {
            "added": list(added),
            "removed": list(removed),
            "changed": list(changed),
        },
    }


def hala_physics_fv_foundation_freeze_contract_report(
    root: Union[str, Path, None] = None,
) -> Dict[str, Any]:
    foundation_packet = hala_physics_fv_load_foundation_packet()
    workspace_entry = hala_physics_fv_load_workspace_entry()
    regression_packs = hala_physics_fv_load_regression_sample_packs()
    target_breakdown = _hala_physics_fv_sync_target_breakdown(workspace_entry)
    sync_report = hala_physics_fv_live_asset_sync_report()
    package_document_keys = tuple(_hala_physics_fv_live_package_documents())
    topic_shell_documents = _hala_physics_fv_live_topic_shell_documents()
    object_load_errors = []
    object_instance_count = 0
    loadable_object_instance_count = 0

    for pack in regression_packs:
        result_pack = pack.result_object_pack
        field_pack = pack.field_cache_pack
        object_loaders = (
            (
                "control_volume_object",
                result_pack.control_volume_object.asset_path,
                hala_physics_fv_load_control_volume_object_by_asset_path,
            ),
            (
                "flux_table",
                field_pack.flux_table.asset_path,
                hala_physics_fv_load_flux_table_by_asset_path,
            ),
            (
                "discretization_record",
                field_pack.discretization_record.asset_path,
                hala_physics_fv_load_discretization_record_by_asset_path,
            ),
            (
                "interpretation_report",
                result_pack.interpretation_report.asset_path,
                hala_physics_fv_load_interpretation_report_by_asset_path,
            ),
        )
        for object_kind, asset_path, loader in object_loaders:
            object_instance_count += 1
            try:
                loader(asset_path, root=root)
            except Exception as exc:  # pragma: no cover - exercised by archive drift callers.
                object_load_errors.append(
                    {
                        "sample_id": pack.sample_id,
                        "object_kind": object_kind,
                        "asset_path": asset_path,
                        "error": str(exc),
                    }
                )
            else:
                loadable_object_instance_count += 1

    package_statuses = tuple(
        hala_physics_fv_package_document_status(asset_path, root)
        for asset_path in package_document_keys
    )
    topic_shell_statuses = tuple(
        hala_physics_fv_topic_shell_document_status(asset_path, root)
        for asset_path in topic_shell_documents
    )
    foundation_asset_statuses = tuple(
        hala_physics_fv_foundation_asset_status(relative_path, root)
        for relative_path in _ASSET_FILES.values()
    )
    package_status_passes = all(
        status is not None and status["exists"] and status["in_sync"]
        for status in package_statuses
    )
    topic_shell_status_passes = all(
        status is not None and status["exists"] and status["in_sync"]
        for status in topic_shell_statuses
    )
    foundation_asset_status_passes = all(
        status is not None and status["exists"] and status["in_sync"]
        for status in foundation_asset_statuses
    )
    passes = (
        bool(foundation_packet.readiness.promotion_ready)
        and bool(sync_report.get("passes", False))
        and loadable_object_instance_count == object_instance_count
        and package_status_passes
        and topic_shell_status_passes
        and foundation_asset_status_passes
        and len(workspace_entry.route_contracts) >= 3
        and len(target_breakdown["whole_machine_targets"]) >= 3
    )

    return {
        "gate_id": "foundation_freeze_contract",
        "stage": foundation_packet.stage.value,
        "foundation_packet_id": foundation_packet.packet_id,
        "promotion_ready": bool(foundation_packet.readiness.promotion_ready),
        "sync_passes": bool(sync_report.get("passes", False)),
        "sample_count": len(regression_packs),
        "formal_object_kind_count": 4,
        "object_instance_count": object_instance_count,
        "loadable_object_instance_count": loadable_object_instance_count,
        "object_load_errors": object_load_errors,
        "package_document_count": len(package_document_keys),
        "package_document_in_sync_count": sum(
            1
            for status in package_statuses
            if status is not None and status["exists"] and status["in_sync"]
        ),
        "topic_shell_document_count": len(topic_shell_documents),
        "topic_shell_document_in_sync_count": sum(
            1
            for status in topic_shell_statuses
            if status is not None and status["exists"] and status["in_sync"]
        ),
        "foundation_asset_count": len(_ASSET_FILES),
        "foundation_asset_in_sync_count": sum(
            1
            for status in foundation_asset_statuses
            if status is not None and status["exists"] and status["in_sync"]
        ),
        "workflow_contract_count": len(foundation_packet.workflow_contracts),
        "workspace_route_count": len(workspace_entry.route_contracts),
        "integration_target_count": len(target_breakdown["integration_targets"]),
        "package_integration_target_count": len(
            target_breakdown["package_integration_targets"]
        ),
        "whole_machine_target_count": len(target_breakdown["whole_machine_targets"]),
        "whole_machine_targets": list(target_breakdown["whole_machine_targets"]),
        "passes": passes,
    }


def _hala_physics_fv_archive_package_documents(root: Union[str, Path]) -> Dict[str, str]:
    written = {}
    for asset_path, target in hala_physics_fv_write_package_documents(root).items():
        written[f"package_document:{asset_path}"] = target
    return written


def _hala_physics_fv_archive_topic_shell_documents(
    root: Union[str, Path],
    stage: Any = None,
) -> Dict[str, str]:
    written: Dict[str, str] = {}
    for topic_id, target in hala_physics_fv_write_topic_shell_documents(
        root,
        stage=stage,
    ).items():
        document = hala_physics_fv_topic_shell_document(topic_id, stage=stage)
        if document is None:
            continue
        written[f"topic_shell_document:{document['asset_path']}"] = target
    return written


def hala_physics_fv_archive_foundation(root: Union[str, Path]) -> Dict[str, str]:
    from hala.physics.finite_volume import (
        finite_volume_face_update_baseline,
        finite_volume_field_cache_packs,
        finite_volume_foundation_manifest,
        finite_volume_foundation_packet,
        finite_volume_hardware_promotion_evaluation,
        finite_volume_regression_sample_packs,
        finite_volume_result_object_packs,
        finite_volume_workspace_entry,
    )

    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    static_root = root_path / "static_assets"
    live_root = root_path / "live_assets"
    performance_root = live_root / "performance_profiles"
    result_root = live_root / "result_object_packs"
    field_root = live_root / "field_cache_packs"
    regression_root = live_root / "regression_sample_packs"

    static_written = hala_physics_fv_archive_assets(static_root)
    foundation_packet = finite_volume_foundation_packet()
    workspace_entry = finite_volume_workspace_entry()
    face_update_baseline = finite_volume_face_update_baseline()
    hardware_promotion_evaluation = finite_volume_hardware_promotion_evaluation()
    foundation_manifest = finite_volume_foundation_manifest()
    generated_bundle = hala_physics_fv_generated_asset_bundle()
    live_bundle = hala_physics_fv_live_asset_bundle()
    drift_report = hala_physics_fv_live_asset_drift_report()
    sync_report = hala_physics_fv_live_asset_sync_report()

    foundation_packet_path = live_root / "foundation_packet.json"
    workspace_entry_path = live_root / "workspace_entry.json"
    face_update_baseline_path = performance_root / "foundation_frozen_face_update_baseline.json"
    hardware_promotion_evaluation_path = (
        performance_root / "hardware_promotion_evaluation.json"
    )
    foundation_manifest_path = live_root / "foundation_manifest.json"
    live_foundation_freeze_manifest_path = (
        live_root / _ASSET_FILES["finite_volume_foundation_freeze_manifest"]
    )
    generated_bundle_path = root_path / "finite_volume_generated_asset_bundle.json"
    live_bundle_path = root_path / "finite_volume_live_asset_bundle.json"
    drift_report_path = root_path / "finite_volume_live_asset_drift_report.json"
    sync_report_path = root_path / "finite_volume_live_asset_sync_report.json"
    asset_manifest_path = root_path / "finite_volume_asset_manifest.json"

    _hala_physics_fv_write_json(foundation_packet_path, foundation_packet.to_dict())
    _hala_physics_fv_write_json(workspace_entry_path, workspace_entry.to_dict())
    _hala_physics_fv_write_json(face_update_baseline_path, face_update_baseline.to_dict())
    _hala_physics_fv_write_json(
        hardware_promotion_evaluation_path,
        hardware_promotion_evaluation.to_dict(),
    )
    _hala_physics_fv_write_json(foundation_manifest_path, foundation_manifest)
    _hala_physics_fv_write_json(
        live_foundation_freeze_manifest_path,
        foundation_manifest,
    )
    _hala_physics_fv_write_json(generated_bundle_path, generated_bundle)
    _hala_physics_fv_write_json(live_bundle_path, live_bundle)
    _hala_physics_fv_write_json(drift_report_path, drift_report)
    _hala_physics_fv_write_json(sync_report_path, sync_report)
    _hala_physics_fv_write_json(asset_manifest_path, list(hala_physics_fv_asset_manifest()))

    written: Dict[str, str] = {
        "static_assets_root": str(static_root),
        "live_assets_root": str(live_root),
        "live_foundation_packet": str(foundation_packet_path),
        "live_workspace_entry": str(workspace_entry_path),
        "live_face_update_baseline": str(face_update_baseline_path),
        "live_hardware_promotion_evaluation": str(hardware_promotion_evaluation_path),
        "foundation_manifest": str(foundation_manifest_path),
        "live_foundation_freeze_manifest": str(live_foundation_freeze_manifest_path),
        "generated_asset_bundle": str(generated_bundle_path),
        "live_asset_bundle": str(live_bundle_path),
        "live_asset_drift_report": str(drift_report_path),
        "live_asset_sync_report": str(sync_report_path),
        "asset_manifest": str(asset_manifest_path),
    }

    for name, path in static_written.items():
        written[f"static_asset:{name}"] = path

    for name, path in _hala_physics_fv_archive_package_documents(root_path).items():
        written[name] = path

    for name, path in _hala_physics_fv_archive_topic_shell_documents(
        root_path,
        stage=foundation_packet.stage.value,
    ).items():
        written[name] = path

    for pack in finite_volume_result_object_packs():
        target = result_root / f"{pack.sample_id}.json"
        _hala_physics_fv_write_json(target, pack.to_dict())
        written[f"result_object_pack:{pack.sample_id}"] = str(target)

    for pack in finite_volume_field_cache_packs():
        target = field_root / f"{pack.sample_id}.json"
        _hala_physics_fv_write_json(target, pack.to_dict())
        written[f"field_cache_pack:{pack.sample_id}"] = str(target)

    for pack in finite_volume_regression_sample_packs():
        target = regression_root / f"{pack.sample_id}.json"
        _hala_physics_fv_write_json(target, pack.to_dict())
        written[f"regression_sample_pack:{pack.sample_id}"] = str(target)

    return written


def hala_physics_fv_archive_validation_report(root: Union[str, Path]) -> Dict[str, Any]:
    from hala.physics.finite_volume import (
        finite_volume_foundation_manifest,
        finite_volume_foundation_packet,
        finite_volume_workspace_entry,
        finite_volume_field_cache_packs,
        finite_volume_regression_sample_packs,
        finite_volume_result_object_packs,
    )

    root_path = Path(root)
    static_archive_files = {
        name: root_path / "static_assets" / relative_path
        for name, relative_path in _ASSET_FILES.items()
    }
    live_archive_files = {
        "foundation_packet": root_path / "live_assets" / "foundation_packet.json",
        "workspace_entry": root_path / "live_assets" / "workspace_entry.json",
        "foundation_manifest": root_path / "live_assets" / "foundation_manifest.json",
        "live_foundation_freeze_manifest": root_path
        / "live_assets"
        / _ASSET_FILES["finite_volume_foundation_freeze_manifest"],
        "generated_asset_bundle": root_path / "finite_volume_generated_asset_bundle.json",
        "live_asset_bundle": root_path / "finite_volume_live_asset_bundle.json",
        "live_asset_drift_report": root_path / "finite_volume_live_asset_drift_report.json",
        "live_asset_sync_report": root_path / "finite_volume_live_asset_sync_report.json",
        "asset_manifest": root_path / "finite_volume_asset_manifest.json",
    }
    archived_result_pack_files = {
        pack.sample_id: root_path / "live_assets" / "result_object_packs" / f"{pack.sample_id}.json"
        for pack in finite_volume_result_object_packs()
    }
    archived_field_pack_files = {
        pack.sample_id: root_path / "live_assets" / "field_cache_packs" / f"{pack.sample_id}.json"
        for pack in finite_volume_field_cache_packs()
    }
    archived_regression_pack_files = {
        pack.sample_id: root_path
        / "live_assets"
        / "regression_sample_packs"
        / f"{pack.sample_id}.json"
        for pack in finite_volume_regression_sample_packs()
    }
    archived_package_document_files = {
        asset_path: root_path / f"{asset_path}.json"
        for asset_path in _hala_physics_fv_live_package_documents()
    }
    archived_topic_shell_files = {
        document["asset_path"]: root_path / document["asset_path"]
        for document in _hala_physics_fv_live_topic_shell_documents().values()
    }

    missing_paths = [
        str(path)
        for path in (
            *static_archive_files.values(),
            *live_archive_files.values(),
            *archived_result_pack_files.values(),
            *archived_field_pack_files.values(),
            *archived_regression_pack_files.values(),
            *archived_package_document_files.values(),
            *archived_topic_shell_files.values(),
        )
        if not path.is_file()
    ]

    archived_static_assets = {
        name: _hala_physics_fv_read_json(path)
        for name, path in static_archive_files.items()
        if path.is_file()
    }
    archived_live_snapshot = {
        name: _hala_physics_fv_read_json(path)
        for name, path in live_archive_files.items()
        if path.is_file()
    }
    archived_result_packs = {
        sample_id: _hala_physics_fv_read_json(path)
        for sample_id, path in archived_result_pack_files.items()
        if path.is_file()
    }
    archived_field_packs = {
        sample_id: _hala_physics_fv_read_json(path)
        for sample_id, path in archived_field_pack_files.items()
        if path.is_file()
    }
    archived_regression_packs = {
        sample_id: _hala_physics_fv_read_json(path)
        for sample_id, path in archived_regression_pack_files.items()
        if path.is_file()
    }
    archived_package_documents = {
        asset_path: _hala_physics_fv_read_json(path)
        for asset_path, path in archived_package_document_files.items()
        if path.is_file()
    }
    archived_topic_shell_documents = {
        asset_path: _hala_physics_fv_read_json(path)
        for asset_path, path in archived_topic_shell_files.items()
        if path.is_file()
    }

    expected_live_snapshot = {
        "foundation_packet": finite_volume_foundation_packet().to_dict(),
        "workspace_entry": finite_volume_workspace_entry().to_dict(),
        "foundation_manifest": finite_volume_foundation_manifest(),
        "live_foundation_freeze_manifest": finite_volume_foundation_manifest(),
        "generated_asset_bundle": hala_physics_fv_generated_asset_bundle(),
        "live_asset_bundle": hala_physics_fv_live_asset_bundle(),
        "live_asset_drift_report": hala_physics_fv_live_asset_drift_report(),
        "live_asset_sync_report": hala_physics_fv_live_asset_sync_report(),
        "asset_manifest": list(hala_physics_fv_asset_manifest()),
    }
    expected_result_packs = {
        pack.sample_id: pack.to_dict() for pack in finite_volume_result_object_packs()
    }
    expected_field_packs = {
        pack.sample_id: pack.to_dict() for pack in finite_volume_field_cache_packs()
    }
    expected_regression_packs = {
        pack.sample_id: pack.to_dict() for pack in finite_volume_regression_sample_packs()
    }
    expected_package_documents = _hala_physics_fv_live_package_documents()
    expected_topic_shell_documents = {
        document["asset_path"]: document
        for document in _hala_physics_fv_live_topic_shell_documents().values()
    }

    static_asset_drift = hala_physics_fv_compare_assets(
        hala_physics_fv_assets(),
        archived_static_assets,
    )
    live_snapshot_drift = hala_physics_fv_compare_assets(
        expected_live_snapshot,
        archived_live_snapshot,
    )
    result_object_pack_drift = hala_physics_fv_compare_assets(
        expected_result_packs,
        archived_result_packs,
    )
    field_cache_pack_drift = hala_physics_fv_compare_assets(
        expected_field_packs,
        archived_field_packs,
    )
    regression_sample_pack_drift = hala_physics_fv_compare_assets(
        expected_regression_packs,
        archived_regression_packs,
    )
    package_document_drift = hala_physics_fv_compare_assets(
        expected_package_documents,
        archived_package_documents,
    )
    topic_shell_document_drift = hala_physics_fv_compare_assets(
        expected_topic_shell_documents,
        archived_topic_shell_documents,
    )

    archived_sync_report = archived_live_snapshot.get("live_asset_sync_report", {})
    expected_sync_report = expected_live_snapshot["live_asset_sync_report"]
    sync_report_matches = (
        bool(archived_sync_report)
        and _hala_physics_fv_canonical(archived_sync_report)
        == _hala_physics_fv_canonical(expected_sync_report)
    )
    archived_sync_passes = bool(archived_sync_report.get("passes", False))

    def _is_clean(report: Mapping[str, Any]) -> bool:
        return not report["added"] and not report["removed"] and not report["changed"]

    passes = (
        not missing_paths
        and archived_sync_passes
        and sync_report_matches
        and _is_clean(static_asset_drift)
        and _is_clean(live_snapshot_drift)
        and _is_clean(result_object_pack_drift)
        and _is_clean(field_cache_pack_drift)
        and _is_clean(regression_sample_pack_drift)
        and _is_clean(package_document_drift)
        and _is_clean(topic_shell_document_drift)
    )

    return {
        "gate_id": "foundation_archive_roundtrip",
        "archive_root": str(root_path),
        "required_path_count": (
            len(static_archive_files)
            + len(live_archive_files)
            + len(archived_result_pack_files)
            + len(archived_field_pack_files)
            + len(archived_regression_pack_files)
            + len(archived_package_document_files)
            + len(archived_topic_shell_files)
        ),
        "missing_path_count": len(missing_paths),
        "missing_paths": missing_paths,
        "static_asset_count": len(archived_static_assets),
        "live_snapshot_count": len(archived_live_snapshot),
        "result_object_pack_count": len(archived_result_packs),
        "field_cache_pack_count": len(archived_field_packs),
        "regression_sample_pack_count": len(archived_regression_packs),
        "package_document_count": len(archived_package_documents),
        "topic_shell_document_count": len(archived_topic_shell_documents),
        "archived_sync_passes": archived_sync_passes,
        "sync_report_matches": sync_report_matches,
        "integration_target_count": int(
            expected_sync_report.get("integration_target_count", 0)
        ),
        "package_integration_target_count": int(
            expected_sync_report.get("package_integration_target_count", 0)
        ),
        "whole_machine_target_count": int(
            expected_sync_report.get("whole_machine_target_count", 0)
        ),
        "static_asset_drift": static_asset_drift,
        "live_snapshot_drift": live_snapshot_drift,
        "result_object_pack_drift": result_object_pack_drift,
        "field_cache_pack_drift": field_cache_pack_drift,
        "regression_sample_pack_drift": regression_sample_pack_drift,
        "package_document_drift": package_document_drift,
        "topic_shell_document_drift": topic_shell_document_drift,
        "passes": passes,
    }


PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST = hala_physics_fv_asset(
    "finite_volume_foundation_freeze_manifest"
)
PHYSICS_FV_FOUNDATION_PACKET = hala_physics_fv_asset("foundation_packet")
PHYSICS_FV_WORKSPACE_ENTRY = hala_physics_fv_asset("workspace_entry")
PHYSICS_FV_CONTROL_VOLUME_SCALAR_TRANSPORT_TEACHING_SAMPLE = hala_physics_fv_asset(
    "control_volume_scalar_transport_teaching_sample"
)
PHYSICS_FV_MESH_IMPORT_BOUNDARY_REPRODUCTION = hala_physics_fv_asset(
    "mesh_import_boundary_reproduction"
)
PHYSICS_FV_INDUSTRIAL_REGRESSION_CASE_PACK = hala_physics_fv_asset(
    "industrial_regression_case_pack"
)
PHYSICS_FV_FOUNDATION_FROZEN_FACE_UPDATE_BASELINE = hala_physics_fv_asset(
    "foundation_frozen_face_update_baseline"
)
PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION = hala_physics_fv_asset(
    "hardware_promotion_evaluation"
)


__all__ = [
    "PHYSICS_FV_FOUNDATION_FREEZE_MANIFEST",
    "PHYSICS_FV_FOUNDATION_PACKET",
    "PHYSICS_FV_WORKSPACE_ENTRY",
    "PHYSICS_FV_CONTROL_VOLUME_SCALAR_TRANSPORT_TEACHING_SAMPLE",
    "PHYSICS_FV_MESH_IMPORT_BOUNDARY_REPRODUCTION",
    "PHYSICS_FV_INDUSTRIAL_REGRESSION_CASE_PACK",
    "PHYSICS_FV_FOUNDATION_FROZEN_FACE_UPDATE_BASELINE",
    "PHYSICS_FV_HARDWARE_PROMOTION_EVALUATION",
    "hala_physics_fv_asset_names",
    "hala_physics_fv_asset",
    "hala_physics_fv_asset_text",
    "hala_physics_fv_asset_path",
    "hala_physics_fv_asset_digest",
    "hala_physics_fv_assets",
    "hala_physics_fv_compare_assets",
    "hala_physics_fv_archive_assets",
    "hala_physics_fv_asset_manifest",
    "hala_physics_fv_package_document",
    "hala_physics_fv_package_document_read",
    "hala_physics_fv_package_document_status",
    "hala_physics_fv_write_package_document",
    "hala_physics_fv_package_documents",
    "hala_physics_fv_write_package_documents",
    "hala_physics_fv_topic_shell_document",
    "hala_physics_fv_topic_shell_document_read",
    "hala_physics_fv_topic_shell_document_status",
    "hala_physics_fv_topic_shell_documents",
    "hala_physics_fv_write_topic_shell_document",
    "hala_physics_fv_write_topic_shell_documents",
    "hala_physics_fv_foundation_asset_document",
    "hala_physics_fv_foundation_asset_document_read",
    "hala_physics_fv_write_foundation_asset_document",
    "hala_physics_fv_foundation_asset_documents",
    "hala_physics_fv_write_foundation_asset_documents",
    "hala_physics_fv_foundation_asset_status",
    "hala_physics_fv_load_foundation_commitment_ledger",
    "hala_physics_fv_load_acceptance_case",
    "hala_physics_fv_load_acceptance_suite",
    "hala_physics_fv_load_control_volume_object",
    "hala_physics_fv_load_control_volume_object_by_asset_path",
    "hala_physics_fv_load_discretization_record",
    "hala_physics_fv_load_discretization_record_by_asset_path",
    "hala_physics_fv_load_field_cache_pack",
    "hala_physics_fv_load_field_cache_pack_by_asset_path",
    "hala_physics_fv_load_face_update_baseline",
    "hala_physics_fv_load_formal_object_by_asset_path",
    "hala_physics_fv_load_flux_table",
    "hala_physics_fv_load_flux_table_by_asset_path",
    "hala_physics_fv_load_foundation_manifest",
    "hala_physics_fv_load_foundation_freeze_manifest",
    "hala_physics_fv_load_foundation_packet",
    "hala_physics_fv_load_acceptance_thresholds",
    "hala_physics_fv_load_foundation_readiness",
    "hala_physics_fv_load_hardware_promotion_evaluation",
    "hala_physics_fv_load_interpretation_report",
    "hala_physics_fv_load_interpretation_report_by_asset_path",
    "hala_physics_fv_load_regression_sample_pack",
    "hala_physics_fv_load_regression_sample_pack_by_asset_path",
    "hala_physics_fv_load_regression_sample_packs",
    "hala_physics_fv_load_result_object_pack",
    "hala_physics_fv_load_result_object_pack_by_asset_path",
    "hala_physics_fv_load_stage_deliverable_by_asset_path",
    "hala_physics_fv_load_template_asset_by_asset_path",
    "hala_physics_fv_load_workspace_entry",
    "hala_physics_fv_generated_asset_bundle",
    "hala_physics_fv_foundation_freeze_contract_report",
    "hala_physics_fv_live_asset_bundle",
    "hala_physics_fv_live_asset_drift_report",
    "hala_physics_fv_live_asset_sync_report",
    "hala_physics_fv_archive_validation_report",
    "hala_physics_fv_archive_foundation",
]
