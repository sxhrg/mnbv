from __future__ import annotations

import copy
import hashlib
import json
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Union


_ASSET_DIR = Path(__file__).with_name("assets")
_ASSET_FILES = {
    "visualization_2d_acceptance_gates": "visualization_2d_acceptance_gates.json",
    "visualization_2d_acceptance_samples": "visualization_2d_acceptance_samples.json",
    "visualization_2d_capability_commitments": "visualization_2d_capability_commitments.json",
    "visualization_2d_backflow_contract": "visualization_2d_backflow_contract.json",
    "visualization_2d_relationship_contracts": "visualization_2d_relationship_contracts.json",
    "visualization_2d_diagnostic_contracts": "visualization_2d_diagnostic_contracts.json",
    "visualization_2d_external_bridge_plan": "visualization_2d_external_bridge_plan.json",
    "visualization_2d_performance_baseline": "visualization_2d_performance_baseline.json",
    "visualization_2d_foundation_freeze_manifest": "visualization_2d_foundation_freeze_manifest.json",
    "visualization_2d_workspace_templates": "visualization_2d_workspace_templates.json",
}


def _hala_visualization_2d_asset_path(name: str) -> Path:
    try:
        filename = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown visualization asset: {name}") from exc
    return _ASSET_DIR / filename


@lru_cache(maxsize=None)
def _hala_visualization_2d_asset_text(name: str) -> str:
    return _hala_visualization_2d_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_visualization_2d_asset_json(name: str) -> Any:
    return json.loads(_hala_visualization_2d_asset_text(name))


def _hala_visualization_2d_canonical(value: Any) -> str:
    return json.dumps(value, indent=2, sort_keys=True, ensure_ascii=True)


def hala_visualization_2d_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def hala_visualization_2d_asset(name: str) -> Any:
    return copy.deepcopy(_hala_visualization_2d_asset_json(name))


def hala_visualization_2d_asset_text(name: str) -> str:
    return _hala_visualization_2d_asset_text(name)


def hala_visualization_2d_asset_path(name: str) -> str:
    return str(_hala_visualization_2d_asset_path(name))


def hala_visualization_2d_asset_digest(name: str) -> str:
    payload = _hala_visualization_2d_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_visualization_2d_asset_version(name: str) -> str:
    payload = _hala_visualization_2d_asset_json(name)
    if not isinstance(payload, dict):
        raise TypeError(f"visualization asset {name} is not a mapping")
    version = payload.get("version")
    if isinstance(version, str):
        return version
    version_tag = payload.get("version_tag")
    if isinstance(version_tag, str):
        return version_tag
    raise KeyError(f"visualization asset {name} does not declare version or version_tag")


def _hala_visualization_2d_asset_manifest_entry(name: str) -> Dict[str, str]:
    return {
        "asset_name": name,
        "version": hala_visualization_2d_asset_version(name),
        "asset_path": hala_visualization_2d_asset_path(name),
        "digest": hala_visualization_2d_asset_digest(name),
    }


def hala_visualization_2d_asset_manifest() -> tuple[Dict[str, str], ...]:
    return tuple(_hala_visualization_2d_asset_manifest_entry(name) for name in hala_visualization_2d_asset_names())


def hala_visualization_2d_assets() -> Dict[str, Any]:
    return {
        name: hala_visualization_2d_asset(name)
        for name in hala_visualization_2d_asset_names()
    }


def hala_visualization_2d_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _hala_visualization_2d_canonical(left[name])
        right_blob = _hala_visualization_2d_canonical(right[name])
        if left_blob != right_blob:
            changed.append(
                {
                    "asset_name": name,
                    "left_digest": hashlib.sha256(left_blob.encode("utf-8")).hexdigest(),
                    "right_digest": hashlib.sha256(right_blob.encode("utf-8")).hexdigest(),
                }
            )

    return {
        "added": sorted(right_names - left_names),
        "removed": sorted(left_names - right_names),
        "changed": changed,
    }


def hala_visualization_2d_foundation_asset_validation_summary(
    assets: Mapping[str, Any] | None = None,
) -> Dict[str, Any]:
    asset_map = hala_visualization_2d_assets() if assets is None else dict(assets)
    asset_names = set(asset_map)
    manifest = asset_map.get("visualization_2d_foundation_freeze_manifest")
    commitments = asset_map.get("visualization_2d_capability_commitments")
    acceptance_gates = asset_map.get("visualization_2d_acceptance_gates")
    acceptance_samples = asset_map.get("visualization_2d_acceptance_samples")
    backflow_contract = asset_map.get("visualization_2d_backflow_contract")
    external_bridge_plan = asset_map.get("visualization_2d_external_bridge_plan")
    workspace_templates = asset_map.get("visualization_2d_workspace_templates")

    manifest_present = isinstance(manifest, Mapping)
    commitments_present = isinstance(commitments, Mapping)
    acceptance_gates_present = isinstance(acceptance_gates, Mapping)
    acceptance_samples_present = isinstance(acceptance_samples, Mapping)
    backflow_contract_present = isinstance(backflow_contract, Mapping)
    external_bridge_plan_present = isinstance(external_bridge_plan, Mapping)
    workspace_templates_present = isinstance(workspace_templates, Mapping)

    manifest = manifest if manifest_present else {}
    commitments = commitments if commitments_present else {}
    acceptance_gates = acceptance_gates if acceptance_gates_present else {}
    acceptance_samples = acceptance_samples if acceptance_samples_present else {}
    backflow_contract = backflow_contract if backflow_contract_present else {}
    external_bridge_plan = external_bridge_plan if external_bridge_plan_present else {}
    workspace_templates = workspace_templates if workspace_templates_present else {}

    manifest_assets = tuple(
        item for item in manifest.get("asset_files", ()) if isinstance(item, str)
    )
    governance_assets = tuple(
        value
        for value in manifest.get("formal_governance_assets", {}).values()
        if isinstance(value, str)
    )
    supporting_assets = tuple(
        item for item in backflow_contract.get("supporting_assets", ()) if isinstance(item, str)
    )
    whole_machine_entry = commitments.get("whole_machine_entry", {})
    if not isinstance(whole_machine_entry, Mapping):
        whole_machine_entry = {}
    public_capabilities = tuple(
        str(item["capability_id"])
        for item in commitments.get("capability_commitments", ())
        if isinstance(item, Mapping)
        and item.get("current_commitment") == "public_mainline"
        and isinstance(item.get("capability_id"), str)
    )
    internal_validation_capabilities = tuple(
        str(item["capability_id"])
        for item in commitments.get("capability_commitments", ())
        if isinstance(item, Mapping)
        and item.get("current_commitment") == "internal_validation"
        and isinstance(item.get("capability_id"), str)
    )
    public_sample_ids = tuple(
        str(item["sample_id"])
        for item in acceptance_samples.get("samples", ())
        if isinstance(item, Mapping)
        and item.get("public_example")
        and isinstance(item.get("sample_id"), str)
    )
    internal_validation_sample_ids = tuple(
        str(item["sample_id"])
        for item in acceptance_samples.get("samples", ())
        if isinstance(item, Mapping)
        and item.get("commitment") == "internal_validation"
        and isinstance(item.get("sample_id"), str)
    )
    gate_dimensions = tuple(
        str(item["dimension"])
        for item in acceptance_gates.get("gates", ())
        if isinstance(item, Mapping) and isinstance(item.get("dimension"), str)
    )
    deliverable_categories = tuple(
        str(item["category"])
        for item in manifest.get("stage_deliverables", ())
        if isinstance(item, Mapping) and isinstance(item.get("category"), str)
    )
    formal_object_ids = tuple(
        str(item["object_id"])
        for item in manifest.get("formal_objects", ())
        if isinstance(item, Mapping) and isinstance(item.get("object_id"), str)
    )
    workspace_formal_object_ids = tuple(
        str(item["object_id"])
        for item in workspace_templates.get("formal_object_templates", ())
        if isinstance(item, Mapping) and isinstance(item.get("object_id"), str)
    )
    whole_machine_route_ids = tuple(
        str(item["entry_id"])
        for item in workspace_templates.get("whole_machine_entries", ())
        if isinstance(item, Mapping) and isinstance(item.get("entry_id"), str)
    )
    preview_surface = workspace_templates.get("preview_surface", {})
    preview_surface_id = (
        str(preview_surface.get("surface_id", ""))
        if isinstance(preview_surface, Mapping)
        else ""
    )
    preview_surface_asset = (
        str(preview_surface.get("asset_path", ""))
        if isinstance(preview_surface, Mapping)
        else ""
    )
    desktop_shell_route = next(
        (
            item
            for item in workspace_templates.get("whole_machine_entries", ())
            if isinstance(item, Mapping) and item.get("entry_id") == "desktop_shell.workspace"
        ),
        {},
    )
    desktop_preview_asset = (
        str(desktop_shell_route.get("default_preview_asset", ""))
        if isinstance(desktop_shell_route, Mapping)
        else ""
    )
    bridge_scope = tuple(item for item in external_bridge_plan.get("scope", ()) if isinstance(item, str))
    bridge_exit_conditions = tuple(
        item for item in external_bridge_plan.get("exit_conditions", ()) if isinstance(item, str)
    )

    missing_manifest_assets = sorted(set(manifest_assets) - asset_names)
    if not manifest_present:
        missing_manifest_assets.insert(0, "visualization_2d_foundation_freeze_manifest")

    missing_governance_assets = sorted(
        (set(governance_assets) - asset_names)
        | (
            {
                "visualization_2d_capability_commitments"
                if not commitments_present
                else None,
                "visualization_2d_backflow_contract"
                if not backflow_contract_present
                else None,
                "visualization_2d_external_bridge_plan"
                if not external_bridge_plan_present
                else None,
                "visualization_2d_workspace_templates"
                if not workspace_templates_present
                else None,
            }
            - {None}
        )
    )
    missing_supporting_assets = sorted(
        (set(supporting_assets) - asset_names)
        | (
            {
                "visualization_2d_acceptance_gates"
                if not acceptance_gates_present
                else None,
                "visualization_2d_acceptance_samples"
                if not acceptance_samples_present
                else None,
            }
            - {None}
        )
    )

    checks = {
        "manifest_assets_registered": manifest_present and not missing_manifest_assets,
        "governance_assets_registered": manifest_present and not missing_governance_assets,
        "supporting_assets_registered": backflow_contract_present and not missing_supporting_assets,
        "public_capabilities_frozen": (
            manifest_present
            and commitments_present
            and tuple(
                item for item in manifest.get("public_capabilities", ()) if isinstance(item, str)
            )
            == public_capabilities
        ),
        "internal_validation_capabilities_frozen": tuple(
            item
            for item in manifest.get("internal_validation_only_capabilities", ())
            if isinstance(item, str)
        )
        == internal_validation_capabilities
        if manifest_present and commitments_present
        else False,
        "acceptance_dimensions_frozen": acceptance_gates_present and gate_dimensions
        == (
            "functional_completeness",
            "numerical_stability",
            "performance_ceiling",
        ),
        "public_samples_frozen": (
            manifest_present
            and acceptance_samples_present
            and tuple(
                item for item in manifest.get("public_sample_ids", ()) if isinstance(item, str)
            )
            == public_sample_ids
        ),
        "deliverable_categories_complete": manifest_present and set(deliverable_categories)
        == {
            "function",
            "performance",
            "diagnostics",
            "documentation",
            "templates",
            "public_samples",
            "integration",
        },
        "bridge_governance_frozen": external_bridge_plan_present
        and bool(external_bridge_plan.get("bridge_id"))
        and bool(external_bridge_plan.get("active_bridge"))
        and bool(bridge_scope)
        and external_bridge_plan.get("replacement_stage") == "first_usable_capability"
        and bool(bridge_exit_conditions),
        "formal_objects_frozen": manifest_present
        and workspace_templates_present
        and formal_object_ids
        == (
            "chart_object",
            "axis_config_table",
            "series_style_archive",
            "result_description_card",
        )
        and workspace_formal_object_ids == formal_object_ids,
        "whole_machine_routes_frozen": commitments_present
        and workspace_templates_present
        and str(whole_machine_entry.get("entry_id", ""))
        == str(workspace_templates.get("workspace_entry_id", ""))
        and whole_machine_route_ids
        == (
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space",
        ),
        "preview_surface_routed": workspace_templates_present
        and preview_surface_id == "native_svg_preview_surface"
        and bool(preview_surface_asset)
        and preview_surface_asset == desktop_preview_asset,
    }
    missing_assets = {
        "manifest_assets": missing_manifest_assets,
        "governance_assets": missing_governance_assets,
        "supporting_assets": missing_supporting_assets,
    }

    return {
        "version_tag": manifest.get("version_tag"),
        "stage": manifest.get("stage"),
        "asset_count": len(asset_map),
        "manifest_asset_count": len(manifest_assets),
        "public_capability_ids": list(public_capabilities),
        "internal_validation_capability_ids": list(internal_validation_capabilities),
        "formal_object_ids": list(formal_object_ids),
        "whole_machine_route_ids": list(whole_machine_route_ids),
        "public_sample_ids": list(public_sample_ids),
        "internal_validation_sample_ids": list(internal_validation_sample_ids),
        "acceptance_gate_dimensions": list(gate_dimensions),
        "deliverable_categories": sorted(set(deliverable_categories)),
        "preview_surface_id": preview_surface_id,
        "preview_surface_asset": preview_surface_asset,
        "missing_assets": missing_assets,
        "checks": checks,
        "passed": all(checks.values()),
    }


def _hala_visualization_2d_expected_frozen_assets() -> Dict[str, Any]:
    from hala.visualization._foundation import (
        HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
        HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
        hala_visualization_2d_acceptance_gates,
        hala_visualization_2d_acceptance_samples,
        hala_visualization_2d_backflow_contract,
        hala_visualization_2d_capability_commitments,
        hala_visualization_2d_diagnostic_contracts,
        hala_visualization_2d_external_bridges,
        hala_visualization_2d_external_bridge_plan,
        hala_visualization_2d_formal_objects,
        hala_visualization_2d_foundation_freeze_manifest,
        hala_visualization_2d_performance_baseline,
        hala_visualization_2d_relationship_contracts,
        hala_visualization_2d_whole_machine_commitment,
        hala_visualization_2d_workspace_templates,
    )

    def _trim_optional_fields(payload: Mapping[str, Any], *optional_fields: str) -> Dict[str, Any]:
        return {
            key: value
            for key, value in payload.items()
            if key not in optional_fields or value not in (None, [], {}, "")
        }

    foundation_manifest = hala_visualization_2d_foundation_freeze_manifest().to_dict()
    foundation_manifest.pop("external_bridge_count", None)
    foundation_manifest["formal_objects"] = [
        {
            key: value
            for key, value in item.to_dict().items()
            if key not in {"schema_version", "version_tag"}
        }
        for item in hala_visualization_2d_formal_objects()
    ]
    foundation_manifest["external_bridges"] = [
        item.to_dict() for item in hala_visualization_2d_external_bridges()
    ]
    workspace_templates = hala_visualization_2d_workspace_templates()
    workspace_templates_payload = {
        "object_type": workspace_templates.object_type,
        "version_tag": workspace_templates.version_tag,
        "workspace_entry_id": workspace_templates.workspace_entry_id,
        "foundation_assets": dict(workspace_templates.foundation_assets),
        "formal_object_templates": [
            _trim_optional_fields(
                item.to_dict(),
                "diagnostic_tags",
                "integration_targets",
                "runtime_alignment",
                "entry_fields",
                "explanation_reference_profiles",
            )
            for item in workspace_templates.formal_object_templates
        ],
        "package_templates": [
            _trim_optional_fields(
                item.to_dict(),
                "required_objects",
                "required_fields",
                "runtime_alignment",
            )
            for item in workspace_templates.package_templates
        ],
        "whole_machine_entries": [
            _trim_optional_fields(
                item.to_dict(),
                "default_preview_asset",
                "required_diagnostic_tags",
            )
            for item in workspace_templates.whole_machine_entries
        ],
        "preview_surface": workspace_templates.preview_surface.to_dict(),
    }

    return {
        "visualization_2d_acceptance_gates": {
            "object_type": "hala.visualization_2d_acceptance_gates",
            "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
            "gates": [item.to_dict() for item in hala_visualization_2d_acceptance_gates()],
        },
        "visualization_2d_acceptance_samples": {
            "object_type": "hala.visualization_2d_acceptance_samples",
            "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
            "samples": [item.to_dict() for item in hala_visualization_2d_acceptance_samples()],
        },
        "visualization_2d_capability_commitments": {
            "object_type": "hala.visualization_2d_capability_commitments",
            "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
            "stage": "foundation_frozen",
            "capability_commitments": [
                item.to_dict() for item in hala_visualization_2d_capability_commitments()
            ],
            "whole_machine_entry": hala_visualization_2d_whole_machine_commitment().to_dict(),
        },
        "visualization_2d_backflow_contract": hala_visualization_2d_backflow_contract().to_dict(),
        "visualization_2d_relationship_contracts": (
            hala_visualization_2d_relationship_contracts().to_dict()
        ),
        "visualization_2d_diagnostic_contracts": (
            hala_visualization_2d_diagnostic_contracts().to_dict()
        ),
        "visualization_2d_external_bridge_plan": {
            "object_type": "hala.visualization_2d_external_bridge_plan",
            "packet": HALA_VISUALIZATION_2D_FOUNDATION_PACKET,
            "stage": "foundation_frozen",
            "version_tag": HALA_VISUALIZATION_2D_OBJECT_VERSION_TAG,
            **hala_visualization_2d_external_bridge_plan().to_dict(),
        },
        "visualization_2d_performance_baseline": (
            hala_visualization_2d_performance_baseline().to_dict()
        ),
        "visualization_2d_foundation_freeze_manifest": foundation_manifest,
        "visualization_2d_workspace_templates": workspace_templates_payload,
    }


def hala_visualization_2d_frozen_asset_alignment_report(
    assets: Mapping[str, Any] | None = None,
) -> Dict[str, Any]:
    asset_map = hala_visualization_2d_assets() if assets is None else copy.deepcopy(dict(assets))
    expected_assets = _hala_visualization_2d_expected_frozen_assets()
    version_tag = str(
        expected_assets["visualization_2d_foundation_freeze_manifest"]["version_tag"]
    )
    comparison = hala_visualization_2d_compare_assets(expected_assets, asset_map)
    drifted_assets = []
    changed_by_name = {
        entry["asset_name"]: entry
        for entry in comparison["changed"]
    }

    for asset_name in sorted(changed_by_name):
        expected_payload = expected_assets[asset_name]
        actual_payload = asset_map[asset_name]
        expected_keys = (
            sorted(expected_payload.keys())
            if isinstance(expected_payload, Mapping)
            else []
        )
        actual_keys = (
            sorted(actual_payload.keys())
            if isinstance(actual_payload, Mapping)
            else []
        )
        drifted_assets.append(
            {
                "asset_name": asset_name,
                "expected_digest": changed_by_name[asset_name]["left_digest"],
                "actual_digest": changed_by_name[asset_name]["right_digest"],
                "missing_top_level_fields": sorted(set(expected_keys) - set(actual_keys)),
                "unexpected_top_level_fields": sorted(set(actual_keys) - set(expected_keys)),
            }
        )

    aligned_assets = sorted(
        set(expected_assets)
        - set(comparison["removed"])
        - {item["asset_name"] for item in drifted_assets}
    )

    return {
        "version_tag": version_tag,
        "checked_assets": sorted(expected_assets),
        "aligned_assets": aligned_assets,
        "missing_assets": comparison["removed"],
        "unexpected_assets": comparison["added"],
        "drifted_assets": drifted_assets,
        "passed": not comparison["removed"] and not comparison["added"] and not drifted_assets,
    }


def hala_visualization_2d_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, filename in _ASSET_FILES.items():
        target = root_path / filename
        target.write_text(_hala_visualization_2d_asset_text(name), encoding="utf-8")
        written[name] = str(target)

    manifest_target = root_path / "asset_manifest.json"
    manifest_target.write_text(
        json.dumps(hala_visualization_2d_asset_manifest(), indent=2, ensure_ascii=False, allow_nan=False),
        encoding="utf-8",
    )
    written["asset_manifest"] = str(manifest_target)
    return written


VISUALIZATION_2D_ACCEPTANCE_GATES = hala_visualization_2d_asset("visualization_2d_acceptance_gates")
VISUALIZATION_2D_ACCEPTANCE_SAMPLES = hala_visualization_2d_asset("visualization_2d_acceptance_samples")
VISUALIZATION_2D_CAPABILITY_COMMITMENTS = hala_visualization_2d_asset("visualization_2d_capability_commitments")
VISUALIZATION_2D_BACKFLOW_CONTRACT = hala_visualization_2d_asset("visualization_2d_backflow_contract")
VISUALIZATION_2D_RELATIONSHIP_CONTRACTS = hala_visualization_2d_asset("visualization_2d_relationship_contracts")
VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS = hala_visualization_2d_asset("visualization_2d_diagnostic_contracts")
VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN = hala_visualization_2d_asset("visualization_2d_external_bridge_plan")
VISUALIZATION_2D_PERFORMANCE_BASELINE = hala_visualization_2d_asset("visualization_2d_performance_baseline")
VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST = hala_visualization_2d_asset("visualization_2d_foundation_freeze_manifest")
VISUALIZATION_2D_WORKSPACE_TEMPLATES = hala_visualization_2d_asset("visualization_2d_workspace_templates")


__all__ = [
    "VISUALIZATION_2D_ACCEPTANCE_GATES",
    "VISUALIZATION_2D_ACCEPTANCE_SAMPLES",
    "VISUALIZATION_2D_CAPABILITY_COMMITMENTS",
    "VISUALIZATION_2D_BACKFLOW_CONTRACT",
    "VISUALIZATION_2D_RELATIONSHIP_CONTRACTS",
    "VISUALIZATION_2D_DIAGNOSTIC_CONTRACTS",
    "VISUALIZATION_2D_EXTERNAL_BRIDGE_PLAN",
    "VISUALIZATION_2D_PERFORMANCE_BASELINE",
    "VISUALIZATION_2D_FOUNDATION_FREEZE_MANIFEST",
    "VISUALIZATION_2D_WORKSPACE_TEMPLATES",
    "hala_visualization_2d_asset_names",
    "hala_visualization_2d_asset",
    "hala_visualization_2d_asset_text",
    "hala_visualization_2d_asset_path",
    "hala_visualization_2d_asset_digest",
    "hala_visualization_2d_asset_version",
    "hala_visualization_2d_asset_manifest",
    "hala_visualization_2d_assets",
    "hala_visualization_2d_compare_assets",
    "hala_visualization_2d_foundation_asset_validation_summary",
    "hala_visualization_2d_frozen_asset_alignment_report",
    "hala_visualization_2d_archive_assets",
]
