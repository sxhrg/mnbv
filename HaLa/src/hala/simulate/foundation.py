"""Foundation-frozen block-diagram modeling contracts."""

from __future__ import annotations

import ctypes
import json
import os
import shutil
import subprocess
import tempfile
from dataclasses import dataclass, fields, is_dataclass
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Callable, Dict, Iterable, List, Mapping, Optional, Sequence, Tuple

from hala._paths import hala_project_root, hala_resolve_path, hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet
from hala.simulate.blockdiagram import (
    AcceptanceThresholds,
    BLOCK_DIAGRAM_CACHE_PACKAGE,
    BLOCK_DIAGRAM_REGRESSION_PACKAGE,
    BLOCK_DIAGRAM_RESULT_PACKAGE,
    BlockDiagram,
    BlockDiagramAcceptanceReport,
    BlockDiagramAssetPackage,
    BlockDiagramObject,
    ConnectionTopologyTable,
    LayoutRecord,
    SemanticCard,
    build_blockdiagram_template,
    hala_blockdiagram_default_block_factory,
)


HALA_BLOCKDIAGRAM_FOUNDATION_PACKET = "P1-SIMULATE-BLOCKDIAGRAM-FOUNDATION-001"
HALA_BLOCKDIAGRAM_FOUNDATION_VERSION = "hala.simulate.blockdiagram.foundation.v1"
HALA_BLOCKDIAGRAM_FOUNDATION_STAGE = "foundation_freeze"

_PUBLIC_OPERATIONS = (
    "hala_blockdiagram_foundation_packet",
    "hala_blockdiagram_acceptance_suite",
    "hala_blockdiagram_run_acceptance_case",
    "hala_blockdiagram_native_self_check",
    "hala_blockdiagram_teaching_sample_package",
    "hala_blockdiagram_research_sample_package",
    "hala_blockdiagram_load_foundation_freeze",
    "hala_blockdiagram_load_foundation_packet",
    "hala_blockdiagram_load_foundation_boundary",
    "hala_blockdiagram_load_foundation_workspace_entry",
    "hala_blockdiagram_load_acceptance_evaluation",
    "hala_blockdiagram_load_package",
    "hala_blockdiagram_load_block_diagram",
    "hala_blockdiagram_load_formal_object",
    "hala_blockdiagram_load_block_diagram_object",
    "hala_blockdiagram_load_connection_topology_table",
    "hala_blockdiagram_load_layout_record",
    "hala_blockdiagram_load_semantic_card",
)


class BlockDiagramFoundationStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_USABLE_CAPABILITY = "first_usable_capability"
    CROSS_MODULE_COORDINATION = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class BlockDiagramCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class BlockDiagramGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


_NATIVE_SELF_CHECK_REQUIRED_STAGE = BlockDiagramFoundationStage.FIRST_USABLE_CAPABILITY
_ENV_FLAG_TRUE_VALUES = {"1", "true", "yes", "on"}
_ENV_FLAG_FALSE_VALUES = {"0", "false", "no", "off"}
_NATIVE_EXPORT_CANONICAL_JSON_ASSETS = (
    ("foundation_freeze", "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json"),
    ("foundation_packet", "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json"),
    ("foundation_boundary", "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json"),
    ("foundation_manifest", "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json"),
    (
        "foundation_workspace_entry",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json",
    ),
    ("acceptance_evaluation", "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json"),
)
_NATIVE_EXPORT_CANONICAL_PACKAGE_ASSETS = (
    ("teaching_sample", "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json"),
    ("research_sample", "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json"),
    (
        "hardware_promotion_evaluation",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json",
    ),
)
_FREEZE_STAGE_EXPORT_ROOT_PARTS = ("rsrc", "hala-simulate", "freeze-stage")
_TEMPLATE_RELATIONSHIP_WARNING_CODES = frozenset(
    {
        "HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_WORKFLOW_MISMATCH",
        "HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_PACKAGE_MISMATCH",
        "HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_COMMITMENT_MISMATCH",
        "HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_CASE_MISSING",
        "HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_WORKFLOW_MISMATCH",
        "HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_PACKAGE_MISMATCH",
        "HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_VISIBILITY_MISMATCH",
    }
)
_FORMAL_OBJECT_LEDGER_WARNING_CODES = frozenset(
    {
        "HALA_BLOCKDIAGRAM_FORMAL_OBJECT_LEDGER_MISMATCH",
        "HALA_BLOCKDIAGRAM_FORMAL_OBJECT_ASSET_PATH_MISMATCH",
        "HALA_BLOCKDIAGRAM_FORMAL_OBJECT_INTEGRATION_TARGET_GAP",
    }
)


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _freeze_stage_acceptance_report_dict(
    report: BlockDiagramAcceptanceReport,
) -> Dict[str, Any]:
    # Freeze-stage assets keep stable contractual evidence instead of host-specific wall-clock noise.
    thresholds = report.thresholds
    return {
        "version": report.version,
        "diagram_name": report.diagram_name,
        "functional_completeness": float(report.functional_completeness),
        "numerical_stability": float(report.numerical_stability),
        "performance_ceiling": float(report.performance_ceiling),
        "compile_seconds": float(thresholds.max_compile_seconds),
        "simulation_seconds": float(thresholds.max_simulation_seconds),
        "samples_per_second": float(thresholds.min_samples_per_second),
        "nonfinite_signal_count": int(report.nonfinite_signal_count),
        "accepted": bool(report.accepted),
        "passed": bool(report.passed),
        "failure_count": int(report.failure_count),
        "messages": list(report.messages),
        "thresholds": _freeze_stage_value(thresholds),
        "measurement_semantics": "frozen_acceptance_contract",
        "measurement_note": (
            "runtime measurements are omitted from freeze-stage assets; "
            "threshold ceilings and floors define the stable contractual baseline"
        ),
        "diagnostics": _freeze_stage_value(report.diagnostics),
    }


def _freeze_stage_value(value: Any) -> Any:
    if isinstance(value, BlockDiagramAcceptanceReport):
        return _freeze_stage_acceptance_report_dict(value)
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return _freeze_stage_value(value.to_dict())
    if is_dataclass(value):
        return {
            field.name: _freeze_stage_value(getattr(value, field.name))
            for field in fields(value)
        }
    if isinstance(value, tuple):
        return [_freeze_stage_value(item) for item in value]
    if isinstance(value, list):
        return [_freeze_stage_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _freeze_stage_value(item) for key, item in value.items()}
    return value


def _project_root() -> Path:
    return hala_project_root(__file__)


def _asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-simulate", "freeze-stage")


def _materialized_freeze_stage_root(root: str | Path | None) -> Path:
    if root is None:
        return _asset_dir()

    root_path = Path(root)
    normalized_name = root_path.name.lower()
    if normalized_name == _FREEZE_STAGE_EXPORT_ROOT_PARTS[-1]:
        return root_path

    if normalized_name == _FREEZE_STAGE_EXPORT_ROOT_PARTS[-2]:
        return root_path / _FREEZE_STAGE_EXPORT_ROOT_PARTS[-1]

    candidate = root_path / _FREEZE_STAGE_EXPORT_ROOT_PARTS[-1]
    if candidate.is_dir():
        return candidate

    return root_path.joinpath(*_FREEZE_STAGE_EXPORT_ROOT_PARTS)


def _foundation_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_foundation_freeze.json"


def _acceptance_evaluation_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_acceptance_evaluation.json"


def _foundation_manifest_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_foundation_manifest.json"


def _foundation_packet_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_foundation_packet.json"


def _foundation_boundary_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_foundation_boundary.json"


def _workspace_entry_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_foundation_workspace_entry.json"


def _teaching_sample_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_teaching_sample.json"


def _research_sample_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_research_sample.json"


def _hardware_promotion_evaluation_asset_path() -> Path:
    return _asset_dir() / "blockdiagram_hardware_promotion_evaluation.json"


def _env_flag_enabled(name: str) -> bool:
    value = os.environ.get(name, "").strip().lower()
    return value in _ENV_FLAG_TRUE_VALUES


def _native_asset_export_env_override() -> Optional[bool]:
    value = os.environ.get("HALA_SIMULATE_BLOCKDIAGRAM_PREFER_NATIVE_ASSETS", "").strip().lower()
    if value in _ENV_FLAG_TRUE_VALUES:
        return True
    if value in _ENV_FLAG_FALSE_VALUES:
        return False
    return None


def _load_json_payload(path: Path) -> Optional[Dict[str, Any]]:
    if not path.exists():
        return None
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _inline_json_payload(reference: Any, *, label: str) -> Optional[Dict[str, Any]]:
    if isinstance(reference, Mapping):
        return dict(reference)
    if isinstance(reference, (bytes, bytearray)):
        candidate = bytes(reference).decode("utf-8")
    elif isinstance(reference, str):
        candidate = reference
    else:
        return None

    stripped = candidate.lstrip("\ufeff").strip()
    if not stripped or stripped[0] not in "{[":
        return None

    payload = json.loads(stripped)
    if not isinstance(payload, Mapping):
        raise ValueError(f"{label} payload must decode to a JSON object")
    return dict(payload)


def _native_asset_export_matches_canonical_json(asset_id: str, asset_path: str) -> bool:
    native_payload = _load_native_json_asset(asset_id)
    if native_payload is None:
        return False
    canonical_payload = _load_json_payload(_repo_asset_path(asset_path))
    if canonical_payload is None:
        return True
    return native_payload == canonical_payload


def _native_asset_export_matches_canonical_package(asset_id: str, asset_path: str) -> bool:
    native_payload = _load_native_json_asset(asset_id, allow_sample_fallback=True)
    if native_payload is None:
        return False

    try:
        native_package = BlockDiagramAssetPackage.from_dict(native_payload)
    except Exception:
        return False

    resolved_path = _repo_asset_path(asset_path)
    if not resolved_path.exists():
        return True
    canonical_package = _load_package_from_asset_file(asset_path)
    return native_package.to_dict() == canonical_package.to_dict()


@lru_cache(maxsize=1)
def _native_asset_exports_ready() -> bool:
    if _blockdiagram_native_asset_export() is None:
        return False
    for asset_id, asset_path in _NATIVE_EXPORT_CANONICAL_JSON_ASSETS:
        if not _native_asset_export_matches_canonical_json(asset_id, asset_path):
            return False
    for asset_id, asset_path in _NATIVE_EXPORT_CANONICAL_PACKAGE_ASSETS:
        if not _native_asset_export_matches_canonical_package(asset_id, asset_path):
            return False
    return True


def _prefer_native_asset_exports() -> bool:
    override = _native_asset_export_env_override()
    if override is not None:
        return override
    return _native_asset_exports_ready()


def _eager_native_probe_enabled() -> bool:
    return _env_flag_enabled("HALA_SIMULATE_BLOCKDIAGRAM_EAGER_NATIVE_PROBE")


def _native_self_check_source_paths() -> Tuple[Path, ...]:
    asset_paths = tuple(
        str(item)
        for item in _foundation_asset().get("native_bridge_policy", {}).get("source_contract_assets", ())
    )
    if not asset_paths:
        asset_paths = (
            "csrc/legacy/simulate/hala_simulate_blockdiag_freeze.h",
            "csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c",
        )
    return tuple(hala_resolve_path(__file__, path.replace("\\", "/")) for path in asset_paths)


def _native_self_check_required_stage() -> BlockDiagramFoundationStage:
    raw_stage = str(
        _foundation_asset()
        .get("native_bridge_policy", {})
        .get("required_stage", _NATIVE_SELF_CHECK_REQUIRED_STAGE.value)
    )
    try:
        return BlockDiagramFoundationStage(raw_stage)
    except ValueError:
        return _NATIVE_SELF_CHECK_REQUIRED_STAGE


def _native_self_check_freeze_blocking() -> bool:
    return bool(
        _foundation_asset()
        .get("native_bridge_policy", {})
        .get("foundation_freeze_blocking", False)
    )


def _native_source_contract_markers() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("native_bridge_policy", {})
        .get("required_source_markers", ())
    )


def _native_source_contract_marker_status(
    source_paths: Sequence[Path],
) -> Mapping[str, bool]:
    markers = _native_source_contract_markers()
    if not markers:
        return {}
    text_fragments: List[str] = []
    for path in source_paths:
        if not path.exists():
            continue
        try:
            text_fragments.append(path.read_text(encoding="utf-8"))
        except UnicodeDecodeError:
            text_fragments.append(path.read_text(encoding="utf-8", errors="ignore"))
    contract_text = "\n".join(text_fragments)
    return {marker: (marker in contract_text) for marker in markers}


def _write_json_asset(path: Path, payload: Any) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(_freeze_stage_value(payload), indent=2, ensure_ascii=True), encoding="utf-8")
    return path


def _diagnostics_from_payload(items: Iterable[Mapping[str, Any]]) -> Tuple[DiagnosticRecord, ...]:
    return tuple(
        DiagnosticRecord(
            code=str(item["code"]),
            severity=DiagnosticSeverity(str(item["severity"])),
            message=str(item["message"]),
            context=dict(item.get("context", {})),
        )
        for item in items
    )


def _load_frozen_acceptance_evaluation() -> Optional["BlockDiagramAcceptanceEvaluation"]:
    asset_path = _acceptance_evaluation_asset_path()
    if not asset_path.exists() or _prefer_native_asset_exports():
        return None
    with asset_path.open("r", encoding="utf-8") as handle:
        payload = json.load(handle)
    return BlockDiagramAcceptanceEvaluation(
        metrics={str(key): float(value) for key, value in payload.get("metrics", {}).items()},
        case_reports=tuple(
            BlockDiagramAcceptanceReport.from_dict(item)
            for item in payload.get("case_reports", ())
        ),
        passed=bool(payload.get("passed", False)),
        failing_gate_ids=tuple(str(item) for item in payload.get("failing_gate_ids", ())),
        diagnostics=_diagnostics_from_payload(payload.get("diagnostics", ())),
    )


def _normalized_asset_reference(reference: str | Path) -> str:
    return str(reference).replace("\\", "/").strip().lower()


def _resolve_existing_json_reference(reference: str | Path) -> Optional[Path]:
    raw_reference = str(reference).strip()
    if not raw_reference:
        return None

    candidates = []
    direct_path = Path(raw_reference)
    if direct_path.is_absolute():
        candidates.append(direct_path)
        if direct_path.suffix.lower() != ".json":
            candidates.append(direct_path.with_suffix(".json"))
    else:
        repo_relative = _repo_asset_path(raw_reference)
        asset_relative = _asset_dir() / raw_reference
        candidates.extend((repo_relative, asset_relative))
        if not raw_reference.lower().endswith(".json"):
            candidates.extend(
                (
                    repo_relative.with_suffix(".json"),
                    asset_relative.with_suffix(".json"),
                )
            )

    for candidate in candidates:
        if candidate.exists() and candidate.is_file():
            return candidate
    return None


def _canonical_workspace_entry_payload() -> Dict[str, Any]:
    canonical_asset = _load_json_payload(_workspace_entry_asset_path())
    if canonical_asset is not None:
        return canonical_asset
    return _freeze_stage_value(hala_blockdiagram_foundation_workspace_entry())


def _canonical_foundation_freeze_payload() -> Dict[str, Any]:
    canonical_asset = _load_json_payload(_foundation_asset_path())
    if canonical_asset is not None:
        return canonical_asset
    return _freeze_stage_value(hala_blockdiagram_foundation_freeze())


def _canonical_acceptance_evaluation_payload() -> Dict[str, Any]:
    canonical_asset = _load_json_payload(_acceptance_evaluation_asset_path())
    if canonical_asset is not None:
        return canonical_asset
    return _freeze_stage_value(hala_blockdiagram_acceptance_evaluation(public_only=True))


def _canonical_foundation_packet_payload() -> Dict[str, Any]:
    canonical_asset = _load_json_payload(_foundation_packet_asset_path())
    if canonical_asset is not None:
        return canonical_asset
    return _freeze_stage_value(hala_blockdiagram_foundation_packet())


def _canonical_foundation_boundary_payload() -> Dict[str, Any]:
    canonical_asset = _load_json_payload(_foundation_boundary_asset_path())
    if canonical_asset is not None:
        return canonical_asset
    return _freeze_stage_value(hala_blockdiagram_foundation_boundary())


def _canonical_foundation_manifest_payload() -> Dict[str, Any]:
    canonical_asset = _load_json_payload(_foundation_manifest_asset_path())
    if canonical_asset is not None:
        return canonical_asset
    return _freeze_stage_value(hala_blockdiagram_foundation_manifest())


def _template_asset_by_id(template_id: str) -> BlockDiagramTemplateAsset:
    normalized_template_id = str(template_id)
    for template_asset in hala_blockdiagram_template_assets():
        if template_asset.template_id == normalized_template_id:
            return template_asset
    raise KeyError(f"blockdiagram template asset is not declared: {template_id}")


def _acceptance_cases_for_scope(public_only: bool) -> Tuple["BlockDiagramAcceptanceCase", ...]:
    return hala_blockdiagram_acceptance_suite(public_only=public_only)


def _public_sample_packages_for_scope(
    public_only: bool,
) -> Tuple["BlockDiagramPublicSamplePackage", ...]:
    return hala_blockdiagram_public_sample_packages(public_only=public_only)


def _template_relationship_diagnostics(
    *,
    public_only: bool,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    templates = tuple(
        template
        for template in hala_blockdiagram_template_assets()
        if not public_only or template.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
    )
    sample_by_template_id = {
        sample.template_id: sample for sample in _public_sample_packages_for_scope(public_only)
    }
    acceptance_cases_by_template_id: Dict[str, List[BlockDiagramAcceptanceCase]] = {}
    for case in _acceptance_cases_for_scope(public_only):
        acceptance_cases_by_template_id.setdefault(case.template_id, []).append(case)

    for template in templates:
        sample = sample_by_template_id.get(template.template_id)
        cases = tuple(acceptance_cases_by_template_id.get(template.template_id, ()))
        expected_public = template.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE

        if sample is not None:
            if template.workflow_id and template.workflow_id not in set(sample.workflow_ids):
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_WORKFLOW_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="block-diagram template workflow is not published by the matching sample package",
                        context={
                            "template_id": template.template_id,
                            "workflow_id": template.workflow_id,
                            "sample_id": sample.sample_id,
                            "sample_workflow_ids": list(sample.workflow_ids),
                        },
                    )
                )
            if sample.package_asset != template.package_asset:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_PACKAGE_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="block-diagram template package asset drifted from the matching sample package",
                        context={
                            "template_id": template.template_id,
                            "sample_id": sample.sample_id,
                            "expected_package_asset": template.package_asset,
                            "actual_package_asset": sample.package_asset,
                        },
                    )
                )
            if sample.commitment != template.commitment:
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_COMMITMENT_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="block-diagram template commitment drifted from the matching sample package",
                        context={
                            "template_id": template.template_id,
                            "sample_id": sample.sample_id,
                            "expected_commitment": template.commitment.value,
                            "actual_commitment": sample.commitment.value,
                        },
                    )
                )

        if not cases:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_CASE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram template does not have a matching acceptance case",
                    context={"template_id": template.template_id, "workflow_id": template.workflow_id},
                )
            )
            continue

        if template.workflow_id and not any(
            template.workflow_id in set(case.workflow_lanes) for case in cases
        ):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_WORKFLOW_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram template workflow is not covered by any matching acceptance case",
                    context={
                        "template_id": template.template_id,
                        "workflow_id": template.workflow_id,
                        "case_ids": [case.case_id for case in cases],
                        "workflow_lanes": [list(case.workflow_lanes) for case in cases],
                    },
                )
            )

        package_mismatches = [
            {
                "case_id": case.case_id,
                "actual_package_asset": case.package_asset,
            }
            for case in cases
            if case.package_asset != template.package_asset
        ]
        if package_mismatches:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_PACKAGE_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram acceptance case package asset drifted from the matching template",
                    context={
                        "template_id": template.template_id,
                        "expected_package_asset": template.package_asset,
                        "package_mismatches": package_mismatches,
                    },
                )
            )

        visibility_mismatches = [
            case.case_id for case in cases if bool(case.public) != expected_public
        ]
        if visibility_mismatches:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_TEMPLATE_ACCEPTANCE_VISIBILITY_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram acceptance case visibility drifted from the matching template commitment",
                    context={
                        "template_id": template.template_id,
                        "expected_public": expected_public,
                        "case_ids": visibility_mismatches,
                    },
                )
            )

    return tuple(diagnostics)


def _canonical_template_package_payload(
    template_id: str,
    canonical_path: Path,
) -> Dict[str, Any]:
    canonical_asset = _load_json_payload(canonical_path)
    if canonical_asset is not None:
        return canonical_asset
    return _template_package(template_id).to_dict()


def _load_frozen_template_package(
    reference: str | Path | bytes | Mapping[str, Any],
    *,
    template_id: str,
    canonical_path: Path,
    label: str,
    aliases: Sequence[str] = (),
) -> BlockDiagramAssetPackage:
    template_asset = _template_asset_by_id(template_id)
    canonical_package = _template_package(template_id)
    normalized_reference = _normalized_asset_reference(reference)
    recognized_references = {
        "",
        _normalized_asset_reference(template_id),
        _normalized_asset_reference(template_asset.package_asset),
        _normalized_asset_reference(canonical_path),
        _normalized_asset_reference(canonical_path.name),
        _normalized_asset_reference(canonical_path.stem),
    }
    recognized_references.update(_normalized_asset_reference(alias) for alias in aliases)
    if normalized_reference in recognized_references:
        return canonical_package

    inline_payload = _inline_json_payload(reference, label=label)
    if inline_payload is not None:
        expected_payload = _canonical_template_package_payload(template_id, canonical_path)
        if inline_payload != expected_payload:
            raise ValueError(f"{label} payload drifted from the frozen contract")
        return canonical_package

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(f"unknown {label} reference: {reference}")

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(f"{label} asset is missing: {resolved_path}")

    expected_payload = _canonical_template_package_payload(template_id, canonical_path)
    if payload != expected_payload:
        raise ValueError(f"{label} payload drifted from the frozen contract")
    return canonical_package


def _native_self_check_deferred(
    required_stage: BlockDiagramFoundationStage,
    freeze_blocking: bool,
) -> bool:
    return (
        required_stage != BlockDiagramFoundationStage.FOUNDATION_FREEZE
        and not freeze_blocking
    )


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    asset_path = _foundation_asset_path()
    if asset_path.exists() and not _prefer_native_asset_exports():
        with asset_path.open("r", encoding="utf-8") as handle:
            return json.load(handle)

    native_asset = _load_native_json_asset("foundation_freeze")
    if native_asset is not None:
        return native_asset

    if not asset_path.exists():
        return {
            "packet": HALA_BLOCKDIAGRAM_FOUNDATION_PACKET,
            "stage": HALA_BLOCKDIAGRAM_FOUNDATION_STAGE,
            "version_semantics": HALA_BLOCKDIAGRAM_FOUNDATION_VERSION,
            "frozen_objects": (),
            "public_capabilities": (),
            "internal_validation_only_capabilities": (),
            "formal_objects": (),
            "capability_contracts": (),
            "workflow_contracts": (),
            "acceptance_gates": (),
            "bridge_plans": (),
            "module_relationships": {},
            "template_assets": (),
            "stage_deliverables": (),
            "runtime_alignment": (),
            "reference_profiles": (),
            "shared_foundation_alignment": {},
            "acceptance_thresholds": {},
            "acceptance_cases": (),
            "promotion_rules": (),
            "asset_paths": (),
            "integration_targets": (),
            "workspace_entry_id": "workspace_entry.simulate.blockdiagram.foundation",
            "route_contracts": (),
            "hardware_evaluation_lanes": (),
            "external_bridge_policy": {},
            "native_bridge_policy": {"required_source_markers": ()},
        }
    with asset_path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _repo_asset_path(asset_path: str) -> Path:
    return hala_resolve_path(__file__, str(asset_path).replace("\\", "/"))


def _resolve_asset_path(asset_path: str) -> Path:
    return _repo_asset_path(asset_path)


def _required_integration_targets_from_asset(asset: Mapping[str, Any]) -> Tuple[str, ...]:
    required_targets = tuple(
        str(item)
        for item in asset.get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_integration_targets", ())
    )
    if required_targets:
        return required_targets
    return tuple(str(item) for item in asset.get("integration_targets", ()))


def _normalized_formal_object_entries(asset: Mapping[str, Any]) -> Tuple[Dict[str, Any], ...]:
    fallback_targets = _required_integration_targets_from_asset(asset)
    normalized_entries = []
    for item in asset.get("formal_objects", ()):
        entry = dict(item)
        integration_targets = tuple(
            str(target) for target in entry.get("integration_targets", ())
        ) or fallback_targets
        entry["integration_targets"] = list(integration_targets)
        normalized_entries.append(entry)
    return tuple(normalized_entries)


def _formal_object_asset_package_prefixes() -> Tuple[str, ...]:
    return (
        f"{BLOCK_DIAGRAM_RESULT_PACKAGE}/",
        f"{BLOCK_DIAGRAM_CACHE_PACKAGE}/",
        f"{BLOCK_DIAGRAM_REGRESSION_PACKAGE}/",
    )


def _ordered_text_delta(
    expected: Iterable[str],
    actual: Iterable[str],
) -> Tuple[Tuple[str, ...], Tuple[str, ...]]:
    expected_items = tuple(str(item) for item in expected)
    actual_items = tuple(str(item) for item in actual)
    missing = tuple(item for item in expected_items if item not in actual_items)
    extra = tuple(item for item in actual_items if item not in expected_items)
    return missing, extra


def _formal_object_ledger_diagnostics(
    frozen_objects: Iterable[str],
    formal_objects: Iterable["BlockDiagramFormalObject"],
    integration_targets: Iterable[str],
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: List[DiagnosticRecord] = []
    formal_object_items = tuple(formal_objects)
    frozen_object_ids = tuple(str(item) for item in frozen_objects)
    formal_object_ids = tuple(item.object_id for item in formal_object_items)
    missing_objects, extra_objects = _ordered_text_delta(frozen_object_ids, formal_object_ids)
    required_targets = tuple(str(item) for item in integration_targets)

    if missing_objects or extra_objects:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_FORMAL_OBJECT_LEDGER_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram formal object ledger drifted from the frozen object list",
                context={
                    "missing_objects": list(missing_objects),
                    "extra_objects": list(extra_objects),
                    "frozen_objects": list(frozen_object_ids),
                    "formal_objects": list(formal_object_ids),
                },
            )
        )

    allowed_prefixes = _formal_object_asset_package_prefixes()
    for formal_object in formal_object_items:
        asset_path = str(formal_object.asset_path).replace("\\", "/")
        if not any(asset_path.startswith(prefix) for prefix in allowed_prefixes):
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_FORMAL_OBJECT_ASSET_PATH_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram formal object points outside the frozen package carriers",
                    context={
                        "object_id": formal_object.object_id,
                        "asset_path": asset_path,
                        "allowed_package_prefixes": list(allowed_prefixes),
                    },
                )
            )

        missing_targets, _ = _ordered_text_delta(required_targets, formal_object.integration_targets)
        if missing_targets:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_FORMAL_OBJECT_INTEGRATION_TARGET_GAP",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram formal object does not publish all whole-machine integration targets",
                    context={
                        "object_id": formal_object.object_id,
                        "missing_integration_targets": list(missing_targets),
                        "integration_targets": list(formal_object.integration_targets),
                    },
                )
            )

    return tuple(diagnostics)


def _canonical_asset_paths() -> Tuple[str, ...]:
    return (
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_boundary.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json",
        "rsrc/hala-simulate/freeze-stage/blockdiagram_hardware_promotion_evaluation.json",
    )


def _foundation_freeze_asset_payload() -> Dict[str, Any]:
    asset = dict(_foundation_asset())
    asset["formal_objects"] = [
        dict(entry) for entry in _normalized_formal_object_entries(asset)
    ]
    asset["asset_paths"] = list(_canonical_asset_paths())
    return asset


def _load_package_from_asset_file(asset_path: str) -> BlockDiagramAssetPackage:
    with _repo_asset_path(asset_path).open("r", encoding="utf-8") as handle:
        return BlockDiagramAssetPackage.from_dict(json.load(handle))


def _native_template_id_for_package_asset(asset_path: str) -> Optional[str]:
    normalized_asset_path = str(asset_path).replace("\\", "/")
    for item in _foundation_asset().get("template_assets", ()):
        if str(item.get("package_asset", "")).replace("\\", "/") != normalized_asset_path:
            continue
        template_id = str(item.get("template_id", "")).strip()
        if template_id:
            return template_id
    return None


def _resolve_blockdiagram_native_json_export(symbol_name: str) -> Optional[Any]:
    def _configure(native_function: Any) -> Any:
        native_function.argtypes = [
            ctypes.c_char_p,
            ctypes.c_void_p,
            ctypes.c_size_t,
            ctypes.POINTER(ctypes.c_size_t),
        ]
        native_function.restype = ctypes.c_int
        return native_function

    try:
        from hala._c_bridge import _get_lib

        primary_bridge = _get_lib()
    except Exception:
        primary_bridge = None

    if primary_bridge is not None:
        native_function = getattr(primary_bridge, symbol_name, None)
        if native_function is not None:
            return _configure(native_function)

    for surface_path, core_path in _blockdiagram_native_bridge_candidates():
        candidate_bridge = _load_candidate_bridge(surface_path, core_path)
        if candidate_bridge is None:
            continue
        native_function = getattr(candidate_bridge, symbol_name, None)
        if native_function is None:
            continue
        return _configure(native_function)

    sidecar_bridge, _, _ = _load_blockdiagram_native_self_check_sidecar(symbol_name)
    if sidecar_bridge is not None:
        native_function = getattr(sidecar_bridge, symbol_name, None)
        if native_function is not None:
            return _configure(native_function)

    return None


def _call_blockdiagram_native_json_export(
    native_export: Any,
    asset_name_or_path: str,
) -> Optional[Dict[str, Any]]:
    asset_key = str(asset_name_or_path).strip()
    if not asset_key:
        return None

    asset_id = asset_key.encode("utf-8")
    required_size = ctypes.c_size_t(0)
    status = int(native_export(asset_id, None, 0, ctypes.byref(required_size)))
    if status != 0 or required_size.value == 0:
        return None

    buffer = ctypes.create_string_buffer(required_size.value)
    status = int(native_export(asset_id, buffer, len(buffer), ctypes.byref(required_size)))
    if status != 0:
        return None

    try:
        payload = json.loads(buffer.value.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError):
        return None
    return payload


@lru_cache(maxsize=1)
def _blockdiagram_native_asset_export() -> Optional[Any]:
    return _resolve_blockdiagram_native_json_export("hala_simulate_blockdiag_export_asset_json")


@lru_cache(maxsize=1)
def _blockdiagram_native_sample_export() -> Optional[Any]:
    return _resolve_blockdiagram_native_json_export("hala_simulate_blockdiag_export_sample_json")


def _load_native_json_asset(
    asset_name_or_path: str,
    *,
    allow_sample_fallback: bool = False,
) -> Optional[Dict[str, Any]]:
    native_export = _blockdiagram_native_asset_export()
    if native_export is None:
        payload = None
    else:
        payload = _call_blockdiagram_native_json_export(native_export, asset_name_or_path)
        if payload is not None:
            return payload

    if allow_sample_fallback:
        template_id = _native_template_id_for_package_asset(asset_name_or_path)
        if template_id:
            sample_export = _blockdiagram_native_sample_export()
            if sample_export is not None:
                return _call_blockdiagram_native_json_export(sample_export, template_id)
    return None


def _load_native_template_package(template_id: str) -> Optional[BlockDiagramAssetPackage]:
    payload = _load_native_json_asset(template_id)
    if payload is not None:
        return BlockDiagramAssetPackage.from_dict(payload)
    sample_export = _blockdiagram_native_sample_export()
    if sample_export is None:
        return None
    payload = _call_blockdiagram_native_json_export(sample_export, template_id)
    if payload is None:
        return None
    return BlockDiagramAssetPackage.from_dict(payload)


def _load_package(asset_path: str) -> BlockDiagramAssetPackage:
    resolved_path = _repo_asset_path(asset_path)
    if resolved_path.exists() and not _prefer_native_asset_exports():
        return _load_package_from_asset_file(asset_path)

    native_payload = _load_native_json_asset(asset_path, allow_sample_fallback=True)
    if native_payload is not None:
        native_package = BlockDiagramAssetPackage.from_dict(native_payload)
        template_id = _native_template_id_for_package_asset(asset_path)
        if template_id and resolved_path.exists():
            # Preserve a deterministic file-backed fallback if the exported sample drifts.
            canonical_package = _load_package_from_asset_file(asset_path)
            if native_package.to_dict() != canonical_package.to_dict():
                return canonical_package
        return native_package
    return _load_package_from_asset_file(asset_path)


@lru_cache(maxsize=8)
def _template_package(template_id: str) -> BlockDiagramAssetPackage:
    normalized_template_id = str(template_id)
    for item in _foundation_asset().get("template_assets", ()):
        if str(item.get("template_id")) != normalized_template_id:
            continue
        package_asset = str(item.get("package_asset", ""))
        if package_asset:
            return _load_package(package_asset)
        return build_blockdiagram_template(
            normalized_template_id,
            include_internal=True,
        ).freeze()
    raise KeyError(f"blockdiagram template package is not declared: {normalized_template_id}")


class _CombinedNativeBridge:
    def __init__(self, *libraries: ctypes.CDLL) -> None:
        self._libraries = tuple(lib for lib in libraries if lib is not None)

    def __getattr__(self, name: str) -> Any:
        for library in self._libraries:
            try:
                return getattr(library, name)
            except AttributeError:
                continue
        raise AttributeError(name)


def _unique_paths(paths: Iterable[Path]) -> Tuple[Path, ...]:
    seen = set()
    unique: List[Path] = []
    for path in paths:
        try:
            resolved = path.resolve()
        except OSError:
            resolved = path
        normalized = str(resolved).lower()
        if normalized in seen:
            continue
        seen.add(normalized)
        unique.append(resolved)
    return tuple(unique)


def _blockdiagram_surface_library_names() -> Tuple[str, ...]:
    if os.name == "nt":
        return (
            "hala_simulate_blockdiag_freeze.dll",
            "libhala_simulate_blockdiag_freeze.dll",
            "hala_simulate_blockdiag.dll",
            "libhala_simulate_blockdiag.dll",
            "hala_c.dll",
            "libhala_c.dll",
            "libhala.dll",
        )
    return (
        "libhala_simulate_blockdiag_freeze.so",
        "libhala_simulate_blockdiag.so",
        "libhala_c.so",
        "libhala.so",
    )


def _blockdiagram_core_library_names() -> Tuple[str, ...]:
    if os.name == "nt":
        return ("hala_core.dll", "libhala_core.dll")
    return ("libhala_core.so",)


def _pick_first_existing(directory: Path, names: Sequence[str]) -> Optional[Path]:
    for name in names:
        candidate = directory / name
        if candidate.exists():
            return candidate.resolve()
    return None


@lru_cache(maxsize=1)
def _blockdiagram_native_bridge_candidates() -> Tuple[Tuple[Path, Optional[Path]], ...]:
    root = _project_root()
    directories: List[Path] = []

    env_path = os.environ.get("HALA_LIB_PATH", "").strip()
    if env_path:
        env_candidate = Path(env_path)
        if env_candidate.suffix:
            directories.append(env_candidate.parent)
        else:
            directories.append(env_candidate)

    directories.extend(
        (
            root / "src" / "hala" / "simulate",
            root / "src" / "hala",
            root / "build",
            root / "build" / "Release",
            root / "build" / "Debug",
            root / "build" / "bin",
            root / "csrc" / "legacy" / "simulate",
        )
    )
    directories.extend(sorted((root / "build").glob("lib.*/hala")))
    directories.extend(sorted((root / "dist").glob("*/hala")))

    candidate_groups: List[Tuple[Path, Optional[Path]]] = []
    seen = set()
    for directory in _unique_paths(path for path in directories if path.exists()):
        surface_path = _pick_first_existing(directory, _blockdiagram_surface_library_names())
        if surface_path is None:
            continue
        core_path = _pick_first_existing(directory, _blockdiagram_core_library_names())
        key = (
            str(surface_path).lower(),
            str(core_path).lower() if core_path is not None else "",
        )
        if key in seen:
            continue
        seen.add(key)
        candidate_groups.append((surface_path, core_path))
    return tuple(candidate_groups)


def _loaded_bridge_library_paths(library: Any) -> Tuple[Path, ...]:
    if library is None:
        return ()

    libraries = getattr(library, "_libraries", None)
    if not libraries:
        libraries = (library,)

    paths: List[Path] = []
    for entry in libraries:
        raw_name = getattr(entry, "_name", "")
        if not raw_name:
            continue
        path = Path(str(raw_name))
        if path.exists():
            paths.append(path)
    return _unique_paths(paths)


def _load_cdll(path: Path, dependency_dirs: Sequence[Path]) -> Optional[ctypes.CDLL]:
    add_dir_handles = []
    try:
        if hasattr(os, "add_dll_directory"):
            for directory in _unique_paths(dependency_dirs):
                try:
                    add_dir_handles.append(os.add_dll_directory(str(directory)))
                except OSError:
                    continue
        return ctypes.CDLL(str(path))
    except OSError:
        return None
    finally:
        for handle in reversed(add_dir_handles):
            try:
                handle.close()
            except Exception:
                continue


def _load_candidate_bridge(surface_path: Path, core_path: Optional[Path]) -> Optional[Any]:
    dependency_dirs = [surface_path.parent]
    if core_path is not None:
        dependency_dirs.append(core_path.parent)

    surface_library = _load_cdll(surface_path, dependency_dirs)
    if surface_library is None:
        return None
    if core_path is None:
        return surface_library

    core_library = _load_cdll(core_path, dependency_dirs)
    if core_library is None:
        return surface_library
    return _CombinedNativeBridge(surface_library, core_library)


def _path_strings(paths: Iterable[Path]) -> Tuple[str, ...]:
    return tuple(str(path).replace("\\", "/") for path in _unique_paths(paths))


def _blockdiagram_native_sidecar_output_path() -> Path:
    suffix = ".dll" if os.name == "nt" else ".so"
    return (
        Path(tempfile.gettempdir())
        / "hala"
        / "simulate"
        / "blockdiagram"
        / f"hala_simulate_blockdiag_freeze{suffix}"
    )


@lru_cache(maxsize=1)
def _blockdiagram_gcc_like_compiler() -> Optional[Path]:
    candidates: List[str] = []
    env_cc = os.environ.get("CC", "").strip()
    if env_cc:
        candidates.append(env_cc)
    candidates.extend(("gcc", "clang"))

    for candidate in candidates:
        if not candidate:
            continue
        resolved = shutil.which(candidate)
        if resolved:
            return Path(resolved).resolve()
        candidate_path = Path(candidate)
        if candidate_path.exists():
            return candidate_path.resolve()
    return None


def _blockdiagram_choose_latest_path(paths: Iterable[Path]) -> Optional[Path]:
    latest_path: Optional[Path] = None
    latest_mtime = -1
    for path in _unique_paths(path for path in paths if path.exists()):
        try:
            mtime = path.stat().st_mtime_ns
        except OSError:
            continue
        if mtime > latest_mtime:
            latest_mtime = mtime
            latest_path = path
    return latest_path


@lru_cache(maxsize=1)
def _blockdiagram_import_library(name: str) -> Optional[Path]:
    root = _project_root()
    search_roots = (
        root / ".phase1verify",
        root / ".tmp",
        root / "build",
        root / "dist",
        root / "src" / "hala",
    )

    matches: List[Path] = []
    for search_root in search_roots:
        if not search_root.exists():
            continue
        matches.extend(search_root.rglob(name))
    return _blockdiagram_choose_latest_path(matches)


def _blockdiagram_sidecar_is_current(output_path: Path, dependencies: Sequence[Path]) -> bool:
    if not output_path.exists():
        return False
    try:
        output_mtime = output_path.stat().st_mtime_ns
    except OSError:
        return False
    for dependency in dependencies:
        if not dependency.exists():
            return False
        try:
            if dependency.stat().st_mtime_ns > output_mtime:
                return False
        except OSError:
            return False
    return True


def _build_blockdiagram_native_self_check_sidecar(
    symbol_name: str,
) -> Tuple[Optional[Path], Tuple[DiagnosticRecord, ...]]:
    diagnostics: List[DiagnosticRecord] = []
    if os.name != "nt":
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_UNSUPPORTED",
                severity=DiagnosticSeverity.INFO,
                message="block-diagram native sidecar fallback is only enabled on Windows hosts",
                context={"symbol": symbol_name, "platform": os.name},
            )
        )
        return None, tuple(diagnostics)

    compiler = _blockdiagram_gcc_like_compiler()
    if compiler is None:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_COMPILER_MISSING",
                severity=DiagnosticSeverity.INFO,
                message="block-diagram native sidecar fallback skipped because no gcc-like compiler is available",
                context={"symbol": symbol_name},
            )
        )
        return None, tuple(diagnostics)

    compiler_name = compiler.name.lower()
    if "gcc" not in compiler_name and "clang" not in compiler_name:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_COMPILER_UNSUPPORTED",
                severity=DiagnosticSeverity.INFO,
                message="block-diagram native sidecar fallback requires a gcc-like compiler command line",
                context={"symbol": symbol_name, "compiler": str(compiler)},
            )
        )
        return None, tuple(diagnostics)

    root = _project_root()
    source_c = root / "csrc" / "legacy" / "simulate" / "hala_simulate_blockdiag_freeze.c"
    source_h = root / "csrc" / "legacy" / "simulate" / "hala_simulate_blockdiag_freeze.h"

    output_path = _blockdiagram_native_sidecar_output_path()
    dependencies = (source_c, source_h)
    if _blockdiagram_sidecar_is_current(output_path, dependencies):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_REUSED",
                severity=DiagnosticSeverity.INFO,
                message="block-diagram native self-check sidecar is already current",
                context={"symbol": symbol_name, "sidecar_path": str(output_path).replace("\\", "/")},
            )
        )
        return output_path, tuple(diagnostics)

    output_path.parent.mkdir(parents=True, exist_ok=True)
    command = [
        str(compiler),
        "-std=c11",
        "-O2",
        "-shared",
        "-DHALA_BUILDING",
        "-DHALA_SIMULATE_BLOCKDIAG_STANDALONE_SIDECAR",
        f"-I{root / 'csrc' / 'include'}",
        f"-I{root / 'csrc'}",
        f"-I{root / 'csrc' / 'legacy' / 'simulate'}",
        str(source_c),
        "-lm",
        "-o",
        str(output_path),
    ]
    try:
        result = subprocess.run(
            command,
            check=False,
            capture_output=True,
            text=True,
            cwd=str(root),
        )
    except OSError as exc:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_BUILD_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram native self-check sidecar could not be launched",
                context={"symbol": symbol_name, "compiler": str(compiler), "error": str(exc)},
            )
        )
        return None, tuple(diagnostics)

    if result.returncode != 0 or not output_path.exists():
        try:
            output_path.unlink()
        except OSError:
            pass
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_LINK_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram native self-check sidecar build failed",
                context={
                    "symbol": symbol_name,
                    "compiler": str(compiler),
                    "returncode": int(result.returncode),
                    "stderr_tail": result.stderr.strip().splitlines()[-8:],
                },
            )
        )
        return None, tuple(diagnostics)

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_BUILT",
            severity=DiagnosticSeverity.INFO,
            message="block-diagram native self-check sidecar was built from the frozen C source contract",
            context={
                "symbol": symbol_name,
                "compiler": str(compiler),
                "sidecar_path": str(output_path).replace("\\", "/"),
            },
        )
    )
    return output_path, tuple(diagnostics)


def _load_blockdiagram_native_self_check_sidecar(
    symbol_name: str,
) -> Tuple[Optional[Any], Tuple[Path, ...], Tuple[DiagnosticRecord, ...]]:
    diagnostics: List[DiagnosticRecord] = []
    sidecar_path, build_diagnostics = _build_blockdiagram_native_self_check_sidecar(symbol_name)
    diagnostics.extend(build_diagnostics)
    if sidecar_path is None:
        return None, (), tuple(diagnostics)

    dependency_dirs = [sidecar_path.parent]
    runtime_dir = _project_root() / "src" / "hala"
    if runtime_dir.exists():
        dependency_dirs.append(runtime_dir)

    sidecar_library = _load_cdll(sidecar_path, dependency_dirs)
    if sidecar_library is None:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_LOAD_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram native self-check sidecar was built but could not be loaded",
                context={
                    "symbol": symbol_name,
                    "sidecar_path": str(sidecar_path).replace("\\", "/"),
                    "dependency_dirs": _path_strings(dependency_dirs),
                },
            )
        )
        return None, (), tuple(diagnostics)

    loaded_paths = _loaded_bridge_library_paths(sidecar_library) or _unique_paths((sidecar_path,))
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_SIDECAR_LOADED",
            severity=DiagnosticSeverity.INFO,
            message="block-diagram native self-check sidecar loaded successfully",
            context={
                "symbol": symbol_name,
                "loaded_library_paths": _path_strings(loaded_paths),
            },
        )
    )
    return sidecar_library, loaded_paths, tuple(diagnostics)



@dataclass(frozen=True)
class BlockDiagramFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: BlockDiagramCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramCapabilityContract:
    capability: str
    state: str
    object_type: str
    dependency: str
    note: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: BlockDiagramCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramAcceptanceGate:
    gate_id: str
    dimension: BlockDiagramGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: BlockDiagramCommitmentLevel
    reference_profile: str
    package_asset: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: str
    summary: str
    public: bool = True

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramAcceptanceCase:
    case_id: str
    stage: str
    scenario: str
    template_id: str
    package_asset: str
    t_span: Tuple[float, float]
    dt: float
    method: str
    expected_functional_completeness_min: float
    expected_numerical_stability_min: float
    expected_performance_ceiling_min: float
    min_samples_per_second: float
    max_compile_seconds: float
    max_simulation_seconds: float
    max_nonfinite_signals: int
    workflow_lanes: Tuple[str, ...]
    public: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramPublicSamplePackage:
    sample_id: str
    template_id: str
    scenario: str
    package_asset: str
    commitment: BlockDiagramCommitmentLevel
    result_package: str
    cache_package: str
    regression_package: str
    entry_targets: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...] = ()

    @property
    def package_kinds(self) -> Tuple[str, ...]:
        return (
            self.result_package,
            self.cache_package,
            self.regression_package,
        )

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramPromotionRule:
    capability_id: str
    current_state: str
    target_state: str
    target_stage: str
    condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramCapabilityStageStatus:
    capability: str
    commitment: BlockDiagramCommitmentLevel
    current_stage: BlockDiagramFoundationStage
    current_state: str
    public_entry: bool
    object_type: str
    dependency: str
    note: str
    target_stage: str
    target_state: str
    promotion_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramWorkspaceRouteContract:
    route_id: str
    target: str
    required_objects: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    package_kinds: Tuple[str, ...]
    workspace_entry: str
    scheduler_entry: str
    project_entry: str
    public: bool = True

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramAcceptanceEvaluation:
    metrics: Mapping[str, float]
    case_reports: Tuple[BlockDiagramAcceptanceReport, ...]
    passed: bool
    failing_gate_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramNativeSelfCheck:
    library_loaded: bool
    symbol_available: bool
    status_code: int
    passed: bool
    required_stage: BlockDiagramFoundationStage
    freeze_blocking: bool
    source_contract_frozen: bool
    source_contract_paths: Tuple[str, ...]
    source_contract_marker_coverage: float
    source_contract_markers: Mapping[str, bool]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramBridgePlan:
    bridge_id: str
    scope: str
    allowed_stage: str
    replacement_plan: str
    exit_condition: str
    validation_reference: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramFoundationPacket:
    packet: str
    version_semantics: str
    stage: BlockDiagramFoundationStage
    frozen_objects: Tuple[str, ...]
    surface_packet: PythonSurfaceBackendPacket
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    formal_objects: Tuple[BlockDiagramFormalObject, ...]
    capability_contracts: Tuple[BlockDiagramCapabilityContract, ...]
    capability_stage_matrix: Tuple[BlockDiagramCapabilityStageStatus, ...]
    workflows: Tuple[BlockDiagramWorkflowContract, ...]
    acceptance_gates: Tuple[BlockDiagramAcceptanceGate, ...]
    bridge_plans: Tuple[BlockDiagramBridgePlan, ...]
    module_relationships: Mapping[str, Mapping[str, str]]
    template_assets: Tuple[BlockDiagramTemplateAsset, ...]
    stage_deliverables: Tuple[BlockDiagramStageDeliverable, ...]
    acceptance_cases: Tuple[BlockDiagramAcceptanceCase, ...]
    public_sample_packages: Tuple[BlockDiagramPublicSamplePackage, ...]
    promotion_rules: Tuple[BlockDiagramPromotionRule, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    workspace_entry_id: str
    route_contracts: Tuple[BlockDiagramWorkspaceRouteContract, ...]
    reference_profiles: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    acceptance_thresholds: Mapping[str, Any]
    asset_paths: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_policy: Mapping[str, str]
    native_self_check: BlockDiagramNativeSelfCheck
    acceptance_evaluation: BlockDiagramAcceptanceEvaluation
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramFoundationWorkspaceEntry:
    entry_id: str
    foundation_packet: BlockDiagramFoundationPacket
    route_contracts: Tuple[BlockDiagramWorkspaceRouteContract, ...]
    public_sample_packages: Tuple[BlockDiagramPublicSamplePackage, ...]
    template_assets: Tuple[BlockDiagramTemplateAsset, ...]
    stage_deliverables: Tuple[BlockDiagramStageDeliverable, ...]
    acceptance_evaluation: BlockDiagramAcceptanceEvaluation
    asset_inventory: Mapping[str, bool]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramFoundationLaneBoundary:
    commitment: BlockDiagramCommitmentLevel
    capabilities: Tuple[BlockDiagramCapabilityStageStatus, ...]
    formal_objects: Tuple[BlockDiagramFormalObject, ...]
    workflows: Tuple[BlockDiagramWorkflowContract, ...]
    template_assets: Tuple[BlockDiagramTemplateAsset, ...]
    acceptance_cases: Tuple[BlockDiagramAcceptanceCase, ...]
    sample_packages: Tuple[BlockDiagramPublicSamplePackage, ...]
    stage_deliverables: Tuple[BlockDiagramStageDeliverable, ...]
    route_contracts: Tuple[BlockDiagramWorkspaceRouteContract, ...]
    promotion_rules: Tuple[BlockDiagramPromotionRule, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BlockDiagramFoundationBoundary:
    stage: BlockDiagramFoundationStage
    frozen_objects: Tuple[str, ...]
    public_mainline: BlockDiagramFoundationLaneBoundary
    internal_validation: BlockDiagramFoundationLaneBoundary
    bridge_plans: Tuple[BlockDiagramBridgePlan, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_policy: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    asset_paths: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


def hala_blockdiagram_formal_objects() -> Tuple[BlockDiagramFormalObject, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=BlockDiagramCommitmentLevel(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        )
        for item in _normalized_formal_object_entries(asset)
    )


@lru_cache(maxsize=1)
def hala_blockdiagram_capability_contracts() -> Tuple[BlockDiagramCapabilityContract, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramCapabilityContract(
            capability=str(item["capability"]),
            state=str(item["state"]),
            object_type=str(item["object_type"]),
            dependency=str(item.get("dependency", "")),
            note=str(item.get("note", "")),
        )
        for item in asset.get("capability_contracts", ())
    )


@lru_cache(maxsize=1)
def hala_blockdiagram_capability_stage_matrix() -> Tuple[BlockDiagramCapabilityStageStatus, ...]:
    asset = _foundation_asset()
    current_stage = BlockDiagramFoundationStage(
        str(asset.get("stage", HALA_BLOCKDIAGRAM_FOUNDATION_STAGE))
    )
    public_capabilities = tuple(str(item) for item in asset.get("public_capabilities", ()))
    internal_capabilities = tuple(
        str(item) for item in asset.get("internal_validation_only_capabilities", ())
    )
    capability_contracts = {
        item.capability: item for item in hala_blockdiagram_capability_contracts()
    }
    promotion_rules = {item.capability_id: item for item in hala_blockdiagram_promotion_rules()}
    ordered_capabilities = []
    seen = set()
    for capability in (
        *public_capabilities,
        *internal_capabilities,
        *capability_contracts.keys(),
        *promotion_rules.keys(),
    ):
        if capability in seen:
            continue
        seen.add(capability)
        ordered_capabilities.append(capability)

    stage_matrix = []
    for capability in ordered_capabilities:
        contract = capability_contracts.get(capability)
        promotion_rule = promotion_rules.get(capability)
        current_state = (
            contract.state
            if contract is not None
            else (
                BlockDiagramCommitmentLevel.PUBLIC_MAINLINE.value
                if capability in public_capabilities
                else BlockDiagramCommitmentLevel.INTERNAL_VALIDATION.value
            )
        )
        commitment = (
            BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
            if capability in public_capabilities
            or current_state == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE.value
            else BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
        )
        target_stage = (
            promotion_rule.target_stage
            if promotion_rule is not None
            else current_stage.value
        )
        target_state = (
            promotion_rule.target_state
            if promotion_rule is not None
            else current_state
        )
        promotion_condition = (
            promotion_rule.condition
            if promotion_rule is not None
            else (
                "frozen in the foundation-freeze public contract"
                if commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
                else "kept internal until later-stage promotion criteria are defined"
            )
        )
        stage_matrix.append(
            BlockDiagramCapabilityStageStatus(
                capability=capability,
                commitment=commitment,
                current_stage=current_stage,
                current_state=current_state,
                public_entry=capability in public_capabilities,
                object_type=contract.object_type if contract is not None else "",
                dependency=contract.dependency if contract is not None else "",
                note=contract.note if contract is not None else "",
                target_stage=target_stage,
                target_state=target_state,
                promotion_condition=promotion_condition,
            )
        )
    return tuple(stage_matrix)


def hala_blockdiagram_workflow_contracts() -> Tuple[BlockDiagramWorkflowContract, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            commitment=BlockDiagramCommitmentLevel(str(item["commitment"])),
        )
        for item in asset.get("workflow_contracts", ())
    )


def hala_blockdiagram_acceptance_gates() -> Tuple[BlockDiagramAcceptanceGate, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramAcceptanceGate(
            gate_id=str(item["gate_id"]),
            dimension=BlockDiagramGateDimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in asset.get("acceptance_gates", ())
    )


@lru_cache(maxsize=1)
def hala_blockdiagram_bridge_plans() -> Tuple[BlockDiagramBridgePlan, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramBridgePlan(
            bridge_id=str(item["bridge_id"]),
            scope=str(item["scope"]),
            allowed_stage=str(item["allowed_stage"]),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
            validation_reference=str(item.get("validation_reference", "")),
        )
        for item in asset.get("bridge_plans", ())
    )


@lru_cache(maxsize=1)
def hala_blockdiagram_module_relationships() -> Mapping[str, Mapping[str, str]]:
    return {
        str(key): {str(inner_key): str(inner_value) for inner_key, inner_value in value.items()}
        for key, value in _foundation_asset().get("module_relationships", {}).items()
    }


@lru_cache(maxsize=1)
def hala_blockdiagram_template_assets() -> Tuple[BlockDiagramTemplateAsset, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=BlockDiagramCommitmentLevel(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
            package_asset=str(item["package_asset"]),
        )
        for item in asset.get("template_assets", ())
    )


def hala_blockdiagram_template_asset(
    template_id: str,
) -> BlockDiagramTemplateAsset | None:
    normalized_template_id = str(template_id)
    for template_asset in hala_blockdiagram_template_assets():
        if template_asset.template_id == normalized_template_id:
            return template_asset
    return None


@lru_cache(maxsize=1)
def hala_blockdiagram_stage_deliverables() -> Tuple[BlockDiagramStageDeliverable, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=str(item.get("stage", HALA_BLOCKDIAGRAM_FOUNDATION_STAGE)),
            summary=str(item.get("summary", "")),
            public=bool(item.get("public", True)),
        )
        for item in asset.get("stage_deliverables", ())
    )


def hala_blockdiagram_stage_deliverable(
    deliverable_id: str,
    *,
    public_only: bool = False,
) -> BlockDiagramStageDeliverable | None:
    normalized_deliverable_id = str(deliverable_id)
    for deliverable in hala_blockdiagram_stage_deliverables():
        if public_only and not deliverable.public:
            continue
        if deliverable.deliverable_id == normalized_deliverable_id:
            return deliverable
    return None


def hala_blockdiagram_acceptance_suite(
    case_id: Optional[str] = None,
    *,
    public_only: bool = False,
) -> Tuple[BlockDiagramAcceptanceCase, ...]:
    asset = _foundation_asset()
    cases = []
    for item in asset.get("acceptance_cases", ()):
        case = BlockDiagramAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=str(item["stage"]),
            scenario=str(item["scenario"]),
            template_id=str(item["template_id"]),
            package_asset=str(item["package_asset"]),
            t_span=(float(item["t_span"][0]), float(item["t_span"][1])),
            dt=float(item["dt"]),
            method=str(item.get("method", "euler")),
            expected_functional_completeness_min=float(item["expected_functional_completeness_min"]),
            expected_numerical_stability_min=float(item["expected_numerical_stability_min"]),
            expected_performance_ceiling_min=float(item["expected_performance_ceiling_min"]),
            min_samples_per_second=float(item["min_samples_per_second"]),
            max_compile_seconds=float(item["max_compile_seconds"]),
            max_simulation_seconds=float(item["max_simulation_seconds"]),
            max_nonfinite_signals=int(item.get("max_nonfinite_signals", 0)),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            public=bool(item.get("public", True)),
        )
        if public_only and not case.public:
            continue
        if case_id is not None and case.case_id != case_id:
            continue
        cases.append(case)
    return tuple(cases)


def hala_blockdiagram_acceptance_case(
    case_id: str,
    *,
    public_only: bool = False,
) -> BlockDiagramAcceptanceCase | None:
    cases = hala_blockdiagram_acceptance_suite(
        str(case_id),
        public_only=public_only,
    )
    if not cases:
        return None
    return cases[0]


@lru_cache(maxsize=1)
def hala_blockdiagram_promotion_rules() -> Tuple[BlockDiagramPromotionRule, ...]:
    asset = _foundation_asset()
    return tuple(
        BlockDiagramPromotionRule(
            capability_id=str(item["capability_id"]),
            current_state=str(item["current_state"]),
            target_state=str(item["target_state"]),
            target_stage=str(item["target_stage"]),
            condition=str(item["condition"]),
        )
        for item in asset.get("promotion_rules", ())
    )


@lru_cache(maxsize=1)
def hala_blockdiagram_native_self_check() -> BlockDiagramNativeSelfCheck:
    diagnostics: List[DiagnosticRecord] = []
    symbol_name = "hala_simulate_blockdiag_run_self_check"
    library_loaded = False
    native_function = None
    loaded_paths: Tuple[Path, ...] = ()
    searched_candidates: List[Path] = []
    required_stage = _native_self_check_required_stage()
    freeze_blocking = _native_self_check_freeze_blocking()
    deferred = _native_self_check_deferred(required_stage, freeze_blocking)
    source_paths = _native_self_check_source_paths()
    source_contract_frozen = all(path.exists() for path in source_paths)
    source_contract_paths = _path_strings(path for path in source_paths if path.exists())
    source_contract_markers = dict(_native_source_contract_marker_status(source_paths))
    source_contract_marker_coverage = (
        sum(1.0 for present in source_contract_markers.values() if present)
        / len(source_contract_markers)
        if source_contract_markers
        else 1.0
    )
    if source_contract_markers and source_contract_marker_coverage < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SOURCE_CONTRACT_MARKER_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram native source contract is missing one or more required freeze-stage markers",
                context={
                    "missing_markers": sorted(
                        marker
                        for marker, present in source_contract_markers.items()
                        if not present
                    ),
                    "required_marker_count": len(source_contract_markers),
                    "source_contract_paths": list(source_contract_paths),
                },
            )
        )
    elif source_contract_markers:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SOURCE_CONTRACT_MARKERS_READY",
                severity=DiagnosticSeverity.INFO,
                message="block-diagram native source contract carries every required freeze-stage marker",
                context={
                    "required_marker_count": len(source_contract_markers),
                    "source_contract_paths": list(source_contract_paths),
                },
            )
        )

    if deferred and not _eager_native_probe_enabled():
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_DEFERRED",
                severity=DiagnosticSeverity.INFO,
                message=(
                    "block-diagram native self-check probing is deferred until the required promotion stage; "
                    "set HALA_SIMULATE_BLOCKDIAGRAM_EAGER_NATIVE_PROBE=1 to force bridge discovery"
                ),
                context={
                    "symbol": symbol_name,
                    "required_stage": required_stage.value,
                    "freeze_blocking": freeze_blocking,
                    "source_contract_frozen": source_contract_frozen,
                    "source_contract_paths": list(source_contract_paths),
                },
            )
        )
        return BlockDiagramNativeSelfCheck(
            library_loaded=False,
            symbol_available=False,
            status_code=-1,
            passed=False,
            required_stage=required_stage,
            freeze_blocking=freeze_blocking,
            source_contract_frozen=source_contract_frozen,
            source_contract_paths=source_contract_paths,
            source_contract_marker_coverage=source_contract_marker_coverage,
            source_contract_markers=source_contract_markers,
            diagnostics=tuple(diagnostics),
        )

    try:
        from hala._c_bridge import _get_lib

        lib = _get_lib()
    except Exception as exc:
        lib = None
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_LOAD_FAILED",
                severity=DiagnosticSeverity.INFO if deferred else DiagnosticSeverity.WARNING,
                message=(
                    "block-diagram native self-check could not load the shared C bridge; "
                    "native integration remains deferred beyond foundation freeze"
                    if deferred
                    else "block-diagram native self-check could not load the shared C bridge"
                ),
                context={
                    "symbol": symbol_name,
                    "error": str(exc),
                    "required_stage": required_stage.value,
                },
            )
        )

    if lib is not None:
        library_loaded = True
        loaded_paths = _loaded_bridge_library_paths(lib)
        native_function = getattr(lib, symbol_name, None)

    seen_candidate_keys = {
        tuple(str(path).lower() for path in loaded_paths)
    } if loaded_paths else set()
    if native_function is None:
        for surface_path, core_path in _blockdiagram_native_bridge_candidates():
            candidate_paths = tuple(path for path in (surface_path, core_path) if path is not None)
            candidate_key = tuple(str(path).lower() for path in candidate_paths)
            if candidate_key in seen_candidate_keys:
                continue
            seen_candidate_keys.add(candidate_key)
            searched_candidates.extend(candidate_paths)
            candidate_bridge = _load_candidate_bridge(surface_path, core_path)
            if candidate_bridge is None:
                continue
            library_loaded = True
            candidate_loaded_paths = _loaded_bridge_library_paths(candidate_bridge) or _unique_paths(candidate_paths)
            if not loaded_paths:
                loaded_paths = candidate_loaded_paths
            candidate_function = getattr(candidate_bridge, symbol_name, None)
            if candidate_function is None:
                continue
            lib = candidate_bridge
            native_function = candidate_function
            loaded_paths = candidate_loaded_paths
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_FALLBACK_BRIDGE_LOADED",
                    severity=DiagnosticSeverity.INFO,
                    message="block-diagram native self-check resolved through a discovered bridge candidate",
                    context={
                        "symbol": symbol_name,
                        "loaded_library_paths": _path_strings(loaded_paths),
                    },
                )
            )
            break

    if not library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_UNAVAILABLE",
                severity=DiagnosticSeverity.INFO if deferred and source_contract_frozen else DiagnosticSeverity.WARNING,
                message=(
                    "block-diagram native self-check is not required during foundation freeze; "
                    "the source contract is frozen and native bridge loading remains deferred"
                    if deferred and source_contract_frozen
                    else "block-diagram native self-check is unavailable because the shared C bridge is not loaded"
                ),
                context={
                    "symbol": symbol_name,
                    "searched_candidate_paths": _path_strings(searched_candidates)[:8],
                    "searched_candidate_count": len(_unique_paths(searched_candidates)),
                    "required_stage": required_stage.value,
                    "source_contract_frozen": source_contract_frozen,
                    "source_contract_paths": list(source_contract_paths),
                },
            )
        )
        return BlockDiagramNativeSelfCheck(
            library_loaded=False,
            symbol_available=False,
            status_code=-1,
            passed=False,
            required_stage=required_stage,
            freeze_blocking=freeze_blocking,
            source_contract_frozen=source_contract_frozen,
            source_contract_paths=source_contract_paths,
            source_contract_marker_coverage=source_contract_marker_coverage,
            source_contract_markers=source_contract_markers,
            diagnostics=tuple(diagnostics),
        )

    if native_function is None:
        sidecar_bridge, sidecar_loaded_paths, sidecar_diagnostics = (
            _load_blockdiagram_native_self_check_sidecar(symbol_name)
        )
        diagnostics.extend(sidecar_diagnostics)
        if sidecar_bridge is not None:
            library_loaded = True
            lib = sidecar_bridge
            native_function = getattr(sidecar_bridge, symbol_name, None)
            loaded_paths = sidecar_loaded_paths

    if native_function is None:
        loaded_library_paths = _path_strings(loaded_paths)
        searched_candidate_paths = _path_strings(searched_candidates)
        if deferred and source_contract_frozen:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_DEFERRED",
                    severity=DiagnosticSeverity.INFO,
                    message=(
                        "block-diagram native self-check source contract is frozen, but symbol integration "
                        "remains deferred until the required promotion stage"
                    ),
                    context={
                        "symbol": symbol_name,
                        "required_stage": required_stage.value,
                        "loaded_library_paths": loaded_library_paths,
                        "searched_candidate_paths": searched_candidate_paths[:8],
                        "searched_candidate_count": len(_unique_paths(searched_candidates)),
                        "source_contract_paths": list(source_contract_paths),
                    },
                )
            )
        else:
            diagnostics.append(
                DiagnosticRecord(
                    code=(
                        "HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_STALE_BRIDGE"
                        if loaded_library_paths
                        else "HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_MISSING"
                    ),
                    severity=DiagnosticSeverity.WARNING,
                    message=(
                        "block-diagram native self-check symbol is absent from the loaded bridge and discovered bridge candidates"
                        if loaded_library_paths
                        else "block-diagram native self-check symbol is missing from the shared C bridge"
                    ),
                    context={
                        "symbol": symbol_name,
                        "required_stage": required_stage.value,
                        "loaded_library_paths": loaded_library_paths,
                        "searched_candidate_paths": searched_candidate_paths[:8],
                        "searched_candidate_count": len(_unique_paths(searched_candidates)),
                        "source_contract_frozen": source_contract_frozen,
                    },
                )
            )
        return BlockDiagramNativeSelfCheck(
            library_loaded=library_loaded,
            symbol_available=False,
            status_code=-1,
            passed=False,
            required_stage=required_stage,
            freeze_blocking=freeze_blocking,
            source_contract_frozen=source_contract_frozen,
            source_contract_paths=source_contract_paths,
            source_contract_marker_coverage=source_contract_marker_coverage,
            source_contract_markers=source_contract_markers,
            diagnostics=tuple(diagnostics),
        )

    try:
        native_function.argtypes = []
        native_function.restype = ctypes.c_int
        status_code = int(native_function())
    except Exception as exc:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_EXECUTION_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram native self-check raised an exception during execution",
                context={"symbol": symbol_name, "error": str(exc)},
            )
        )
        return BlockDiagramNativeSelfCheck(
            library_loaded=True,
            symbol_available=True,
            status_code=-1,
            passed=False,
            required_stage=required_stage,
            freeze_blocking=freeze_blocking,
            source_contract_frozen=source_contract_frozen,
            source_contract_paths=source_contract_paths,
            source_contract_marker_coverage=source_contract_marker_coverage,
            source_contract_markers=source_contract_markers,
            diagnostics=tuple(diagnostics),
        )

    passed = status_code == 0
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_PASSED"
                if passed
                else "HALA_BLOCKDIAGRAM_NATIVE_SELF_CHECK_FAILED"
            ),
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message=(
                "block-diagram native self-check passed"
                if passed
                else "block-diagram native self-check failed"
            ),
            context={
                "symbol": symbol_name,
                "status_code": status_code,
                "loaded_library_paths": _path_strings(loaded_paths),
            },
        )
    )
    return BlockDiagramNativeSelfCheck(
        library_loaded=library_loaded,
        symbol_available=True,
        status_code=status_code,
        passed=passed,
        required_stage=required_stage,
        freeze_blocking=freeze_blocking,
        source_contract_frozen=source_contract_frozen,
        source_contract_paths=source_contract_paths,
        source_contract_marker_coverage=source_contract_marker_coverage,
        source_contract_markers=source_contract_markers,
        diagnostics=tuple(diagnostics),
    )


def _compare_metric(value: float, comparator: str, threshold: float) -> bool:
    if comparator == ">=":
        return value >= threshold
    if comparator == ">":
        return value > threshold
    if comparator == "<=":
        return value <= threshold
    if comparator == "<":
        return value < threshold
    if comparator == "==":
        return value == threshold
    raise ValueError(f"unsupported block-diagram gate comparator: {comparator}")


def _required_frozen_objects() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_frozen_objects", ())
    )


def _required_workflows() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_workflows", ())
    )


def _required_integration_targets() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_integration_targets", ())
    )


def _required_capability_contracts() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_capability_contracts", ())
    )


def _required_module_relationships() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_module_relationships", ())
    )


def _required_deliverable_categories() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_deliverable_categories", ())
    )


def _required_bridge_plans() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_bridge_plans", ())
    )


def _required_promotion_capabilities() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("functional_completeness", {})
        .get("required_promotion_capabilities", ())
    )


@lru_cache(maxsize=1)
def hala_blockdiagram_workspace_route_contracts() -> Tuple[BlockDiagramWorkspaceRouteContract, ...]:
    asset = _foundation_asset()
    routes = []
    for item in asset.get("route_contracts", ()):
        routes.append(
            BlockDiagramWorkspaceRouteContract(
                route_id=str(item["route_id"]),
                target=str(item["target"]),
                required_objects=tuple(str(name) for name in item.get("required_objects", ())),
                workflow_ids=tuple(str(name) for name in item.get("workflow_ids", ())),
                package_kinds=tuple(str(name) for name in item.get("package_kinds", ())),
                workspace_entry=str(item.get("workspace_entry", "hala.workspace.blockdiagram")),
                scheduler_entry=str(item.get("scheduler_entry", "hala.scheduler.blockdiagram")),
                project_entry=str(item.get("project_entry", "hala.project.blockdiagram")),
                public=bool(item.get("public", True)),
            )
        )
    return tuple(routes)


@lru_cache(maxsize=1)
def hala_blockdiagram_foundation_boundary() -> BlockDiagramFoundationBoundary:
    stage_matrix = hala_blockdiagram_capability_stage_matrix()
    commitment_by_capability = {
        status.capability: status.commitment for status in stage_matrix
    }
    template_assets = hala_blockdiagram_template_assets()
    acceptance_cases = hala_blockdiagram_acceptance_suite(public_only=False)
    sample_packages = hala_blockdiagram_public_sample_packages(public_only=False)
    stage_deliverables = hala_blockdiagram_stage_deliverables()
    route_contracts = hala_blockdiagram_workspace_route_contracts()
    promotion_rules = hala_blockdiagram_promotion_rules()

    public_mainline = BlockDiagramFoundationLaneBoundary(
        commitment=BlockDiagramCommitmentLevel.PUBLIC_MAINLINE,
        capabilities=tuple(
            status
            for status in stage_matrix
            if status.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
        ),
        formal_objects=tuple(
            item
            for item in hala_blockdiagram_formal_objects()
            if item.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
        ),
        workflows=tuple(
            item
            for item in hala_blockdiagram_workflow_contracts()
            if item.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
        ),
        template_assets=tuple(
            item
            for item in template_assets
            if item.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
        ),
        acceptance_cases=tuple(item for item in acceptance_cases if item.public),
        sample_packages=tuple(
            item
            for item in sample_packages
            if item.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
        ),
        stage_deliverables=tuple(item for item in stage_deliverables if item.public),
        route_contracts=tuple(item for item in route_contracts if item.public),
        promotion_rules=tuple(
            item
            for item in promotion_rules
            if commitment_by_capability.get(item.capability_id)
            == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
        ),
    )

    internal_validation = BlockDiagramFoundationLaneBoundary(
        commitment=BlockDiagramCommitmentLevel.INTERNAL_VALIDATION,
        capabilities=tuple(
            status
            for status in stage_matrix
            if status.commitment == BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
        ),
        formal_objects=tuple(
            item
            for item in hala_blockdiagram_formal_objects()
            if item.commitment == BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
        ),
        workflows=tuple(
            item
            for item in hala_blockdiagram_workflow_contracts()
            if item.commitment == BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
        ),
        template_assets=tuple(
            item
            for item in template_assets
            if item.commitment == BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
        ),
        acceptance_cases=tuple(item for item in acceptance_cases if not item.public),
        sample_packages=tuple(
            item
            for item in sample_packages
            if item.commitment == BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
        ),
        stage_deliverables=tuple(item for item in stage_deliverables if not item.public),
        route_contracts=tuple(item for item in route_contracts if not item.public),
        promotion_rules=tuple(
            item
            for item in promotion_rules
            if commitment_by_capability.get(item.capability_id)
            == BlockDiagramCommitmentLevel.INTERNAL_VALIDATION
        ),
    )

    packet = hala_blockdiagram_foundation_packet()
    return BlockDiagramFoundationBoundary(
        stage=packet.stage,
        frozen_objects=packet.frozen_objects,
        public_mainline=public_mainline,
        internal_validation=internal_validation,
        bridge_plans=packet.bridge_plans,
        hardware_evaluation_lanes=packet.hardware_evaluation_lanes,
        external_bridge_policy=dict(packet.external_bridge_policy),
        integration_targets=packet.integration_targets,
        asset_paths=packet.asset_paths,
    )


@lru_cache(maxsize=2)
def hala_blockdiagram_public_sample_packages(
    public_only: bool = True,
) -> Tuple[BlockDiagramPublicSamplePackage, ...]:
    packages = []
    for template in hala_blockdiagram_template_assets():
        if public_only and template.commitment != BlockDiagramCommitmentLevel.PUBLIC_MAINLINE:
            continue
        package = _template_package(template.template_id)
        packages.append(
            BlockDiagramPublicSamplePackage(
                sample_id=template.template_id,
                template_id=template.template_id,
                scenario=template.scenario,
                package_asset=template.package_asset,
                commitment=template.commitment,
                result_package=package.block_diagram_object.result_package,
                cache_package=package.block_diagram_object.cache_package,
                regression_package=package.block_diagram_object.regression_package,
                entry_targets=tuple(str(name) for name in package.semantic_card.integration_targets),
                workflow_ids=tuple(str(name) for name in package.semantic_card.workflow_bindings),
                diagnostics=package.diagnostics,
            )
        )
    return tuple(packages)


def hala_blockdiagram_public_sample_package(
    sample_id: str | Path,
    *,
    public_only: bool = True,
) -> BlockDiagramPublicSamplePackage | None:
    normalized_sample_id = _normalized_asset_reference(sample_id)
    if not normalized_sample_id:
        return None
    for package in hala_blockdiagram_public_sample_packages(public_only=public_only):
        if normalized_sample_id in _blockdiagram_public_sample_reference_keys(package):
            return package
    return None


def _blockdiagram_workspace_route_reference_keys(
    route: BlockDiagramWorkspaceRouteContract,
) -> Tuple[str, ...]:
    route_id = str(route.route_id).strip()
    target = str(route.target).strip()
    workspace_entry = str(route.workspace_entry).strip()
    scheduler_entry = str(route.scheduler_entry).strip()
    project_entry = str(route.project_entry).strip()
    normalized_keys = {
        _normalized_asset_reference(candidate)
        for candidate in (
            route_id,
            target,
            workspace_entry,
            scheduler_entry,
            project_entry,
        )
        if candidate
    }
    return tuple(sorted(key for key in normalized_keys if key))


def _resolve_blockdiagram_workspace_route_reference(
    route_reference: BlockDiagramWorkspaceRouteContract | str,
    *,
    workspace_entry: BlockDiagramFoundationWorkspaceEntry,
) -> BlockDiagramWorkspaceRouteContract:
    if isinstance(route_reference, BlockDiagramWorkspaceRouteContract):
        route_keys = set(_blockdiagram_workspace_route_reference_keys(route_reference))
        for route in workspace_entry.route_contracts:
            if route_keys.intersection(_blockdiagram_workspace_route_reference_keys(route)):
                return route
        raise KeyError(
            f"unknown block-diagram workspace route reference: {route_reference.route_id}"
        )

    normalized_reference = _normalized_asset_reference(route_reference)
    if not normalized_reference:
        raise KeyError("block-diagram workspace route reference must not be empty")

    for route in workspace_entry.route_contracts:
        if normalized_reference in _blockdiagram_workspace_route_reference_keys(route):
            return route

    raise KeyError(f"unknown block-diagram workspace route reference: {route_reference}")


def _blockdiagram_public_sample_reference_keys(
    sample: BlockDiagramPublicSamplePackage,
) -> Tuple[str, ...]:
    sample_id = str(sample.sample_id).strip()
    template_id = str(sample.template_id).strip()
    package_asset = str(sample.package_asset).strip()
    package_name = Path(package_asset).name if package_asset else ""
    package_stem = Path(package_asset).stem if package_asset else ""
    normalized_keys = {
        _normalized_asset_reference(candidate)
        for candidate in (
            sample_id,
            template_id,
            package_asset,
            package_name,
            package_stem,
            sample_id[len("blockdiagram_") :] if sample_id.startswith("blockdiagram_") else "",
            template_id[len("blockdiagram_") :]
            if template_id.startswith("blockdiagram_")
            else "",
            package_stem[len("blockdiagram_") :]
            if package_stem.startswith("blockdiagram_")
            else "",
        )
        if candidate
    }
    return tuple(sorted(key for key in normalized_keys if key))


def _resolve_blockdiagram_public_sample_reference(
    sample_reference: BlockDiagramPublicSamplePackage | str | Path,
    *,
    workspace_entry: BlockDiagramFoundationWorkspaceEntry,
) -> BlockDiagramPublicSamplePackage:
    if isinstance(sample_reference, BlockDiagramPublicSamplePackage):
        sample_keys = set(_blockdiagram_public_sample_reference_keys(sample_reference))
        for sample in workspace_entry.public_sample_packages:
            if sample_keys.intersection(_blockdiagram_public_sample_reference_keys(sample)):
                return sample_reference
        raise KeyError(
            f"unknown public block-diagram sample reference: {sample_reference.sample_id}"
        )

    normalized_reference = _normalized_asset_reference(sample_reference)
    if not normalized_reference:
        raise KeyError("block-diagram public sample reference must not be empty")

    for sample in workspace_entry.public_sample_packages:
        if normalized_reference in _blockdiagram_public_sample_reference_keys(sample):
            return sample

    raise KeyError(f"unknown public block-diagram sample reference: {sample_reference}")


def _blockdiagram_package_kinds(package: BlockDiagramAssetPackage) -> Tuple[str, ...]:
    block_object = package.block_diagram_object
    return tuple(
        value
        for value in (
            block_object.result_package,
            block_object.cache_package,
            block_object.regression_package,
        )
        if value
    )


def _validate_blockdiagram_workspace_route_package(
    route: BlockDiagramWorkspaceRouteContract,
    sample: BlockDiagramPublicSamplePackage,
    package: BlockDiagramAssetPackage,
) -> None:
    available_objects = {
        "block_diagram_object",
        "connection_topology_table",
        "layout_record",
        "semantic_card",
    }
    unknown_required_objects = sorted(set(route.required_objects).difference(available_objects))
    if unknown_required_objects:
        raise ValueError(
            "block-diagram workspace route names formal objects that the package surface "
            f"does not expose: {route.route_id} missing {unknown_required_objects}"
        )

    block_object = package.block_diagram_object
    entry_bindings = {
        "workspace_entry": block_object.workspace_entry == route.workspace_entry,
        "scheduler_entry": block_object.scheduler_entry == route.scheduler_entry,
        "project_entry": block_object.project_entry == route.project_entry,
    }
    if not all(entry_bindings.values()):
        raise ValueError(
            "loaded block-diagram package does not match the workspace route entry bindings: "
            f"{sample.sample_id} -> {route.route_id} {entry_bindings}"
        )

    if route.target not in package.semantic_card.integration_targets:
        raise ValueError(
            "loaded block-diagram package does not expose the required whole-machine route target: "
            f"{sample.sample_id} -> {route.target}"
        )

    missing_package_kinds = sorted(
        set(route.package_kinds).difference(_blockdiagram_package_kinds(package))
    )
    if missing_package_kinds:
        raise ValueError(
            "loaded block-diagram package does not expose every package kind required by the "
            f"workspace route: {sample.sample_id} missing {missing_package_kinds}"
        )

    missing_workflow_ids = sorted(
        set(route.workflow_ids).difference(package.semantic_card.workflow_bindings)
    )
    if missing_workflow_ids:
        raise ValueError(
            "loaded block-diagram package does not expose every workflow required by the "
            f"workspace route: {sample.sample_id} missing {missing_workflow_ids}"
        )


def hala_blockdiagram_load_workspace_route_block_diagram(
    route_reference: BlockDiagramWorkspaceRouteContract | str,
    sample_reference: BlockDiagramPublicSamplePackage | str | Path = "teaching_sample",
    *,
    workspace_entry: BlockDiagramFoundationWorkspaceEntry | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_foundation_workspace_entry"
    ),
    block_factory: Optional[Callable[..., Any] | Mapping[str, Callable[..., Any]]] = None,
    require_executable_blocks: bool = True,
) -> BlockDiagram:
    resolved_workspace_entry = (
        workspace_entry
        if isinstance(workspace_entry, BlockDiagramFoundationWorkspaceEntry)
        else hala_blockdiagram_load_foundation_workspace_entry(workspace_entry)
    )
    route = _resolve_blockdiagram_workspace_route_reference(
        route_reference,
        workspace_entry=resolved_workspace_entry,
    )
    sample = _resolve_blockdiagram_public_sample_reference(
        sample_reference,
        workspace_entry=resolved_workspace_entry,
    )

    if not route.public:
        raise ValueError(
            f"block-diagram workspace route is not exposed on the public freeze-stage entry: {route.route_id}"
        )

    if route.target not in sample.entry_targets:
        raise ValueError(
            "block-diagram public sample does not expose the required whole-machine route target: "
            f"{sample.sample_id} -> {route.target}"
        )

    missing_package_kinds = sorted(set(route.package_kinds).difference(sample.package_kinds))
    if missing_package_kinds:
        raise ValueError(
            "block-diagram public sample does not expose every package kind required by the "
            f"workspace route: {sample.sample_id} missing {missing_package_kinds}"
        )

    missing_workflow_ids = sorted(set(route.workflow_ids).difference(sample.workflow_ids))
    if missing_workflow_ids:
        raise ValueError(
            "block-diagram public sample does not expose every workflow required by the "
            f"workspace route: {sample.sample_id} missing {missing_workflow_ids}"
        )

    resolved_block_factory = (
        block_factory if block_factory is not None else hala_blockdiagram_default_block_factory
    )
    package_reference = sample.package_asset or sample.sample_id
    package = hala_blockdiagram_load_package(package_reference)
    _validate_blockdiagram_workspace_route_package(route, sample, package)
    return BlockDiagram.from_formal_objects(
        package.block_diagram_object,
        package.connection_topology_table,
        layout_record=package.layout_record,
        semantic_card=package.semantic_card,
        diagnostics=package.diagnostics,
        block_factory=resolved_block_factory,
        require_executable_blocks=require_executable_blocks,
    )


@lru_cache(maxsize=2)
def hala_blockdiagram_acceptance_evaluation(
    public_only: bool = True,
) -> BlockDiagramAcceptanceEvaluation:
    if public_only:
        frozen = _load_frozen_acceptance_evaluation()
        if frozen is not None:
            return frozen

    diagnostics = []
    case_reports = []
    covered_workflows = set()
    native_self_check = hala_blockdiagram_native_self_check()

    for case in hala_blockdiagram_acceptance_suite(public_only=public_only):
        _, report = hala_blockdiagram_run_acceptance_case(case)
        case_reports.append(report)
        covered_workflows.update(case.workflow_lanes)
        diagnostics.extend(report.diagnostics)
    diagnostics.extend(native_self_check.diagnostics)

    required_objects = set(_required_frozen_objects())
    required_workflows = set(_required_workflows())
    required_targets = set(_required_integration_targets())
    required_capability_contracts = set(_required_capability_contracts())
    required_relationships = set(_required_module_relationships())
    required_deliverable_categories = set(_required_deliverable_categories())
    required_bridge_plan_ids = set(_required_bridge_plans())
    required_promotion_capabilities = set(_required_promotion_capabilities())
    formal_object_ids = {item.object_id for item in hala_blockdiagram_formal_objects()}
    capability_contract_ids = {
        item.capability for item in hala_blockdiagram_capability_contracts()
    }
    workflow_ids = {item.workflow_id for item in hala_blockdiagram_workflow_contracts()}
    module_relationship_ids = set(hala_blockdiagram_module_relationships())
    stage_deliverables = hala_blockdiagram_stage_deliverables()
    deliverable_categories = {
        item.category for item in stage_deliverables if item.public or not public_only
    }
    bridge_plan_ids = {item.bridge_id for item in hala_blockdiagram_bridge_plans()}
    promotion_rule_ids = {item.capability_id for item in hala_blockdiagram_promotion_rules()}
    route_contracts = hala_blockdiagram_workspace_route_contracts()
    route_targets = {route.target for route in route_contracts if route.public or not public_only}

    public_samples = hala_blockdiagram_public_sample_packages(public_only=public_only)
    reproducible_count = 0
    for sample in public_samples:
        try:
            rebuilt = build_blockdiagram_template(
                sample.template_id,
                include_internal=True,
            ).to_package_dict()
            frozen = (
                _load_package(sample.package_asset).to_dict()
                if sample.package_asset
                else rebuilt
            )
        except Exception as exc:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_SAMPLE_REBUILD_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram frozen sample package cannot be rebuilt from the formal template id",
                    context={"template_id": sample.template_id, "error": str(exc)},
                )
            )
            continue
        if rebuilt == frozen:
            reproducible_count += 1
        else:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_SAMPLE_REPRODUCIBILITY_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram frozen sample package drifted from the current formal builder output",
                    context={"template_id": sample.template_id, "package_asset": sample.package_asset},
                )
            )

    if not case_reports:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_CASES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation acceptance evaluation has no runnable acceptance cases",
                context={"public_only": public_only},
            )
        )

    formal_object_coverage_ratio = (
        len(required_objects.intersection(formal_object_ids)) / len(required_objects)
        if required_objects
        else 1.0
    )
    required_workflow_coverage_ratio = (
        len(required_workflows.intersection(workflow_ids)) / len(required_workflows)
        if required_workflows
        else 1.0
    )
    capability_contract_coverage_ratio = (
        len(required_capability_contracts.intersection(capability_contract_ids))
        / len(required_capability_contracts)
        if required_capability_contracts
        else 1.0
    )
    module_relationship_coverage_ratio = (
        len(required_relationships.intersection(module_relationship_ids))
        / len(required_relationships)
        if required_relationships
        else 1.0
    )
    stage_deliverable_coverage_ratio = (
        len(required_deliverable_categories.intersection(deliverable_categories))
        / len(required_deliverable_categories)
        if required_deliverable_categories
        else 1.0
    )
    bridge_plan_coverage_ratio = (
        len(required_bridge_plan_ids.intersection(bridge_plan_ids)) / len(required_bridge_plan_ids)
        if required_bridge_plan_ids
        else 1.0
    )
    promotion_rule_coverage_ratio = (
        len(required_promotion_capabilities.intersection(promotion_rule_ids))
        / len(required_promotion_capabilities)
        if required_promotion_capabilities
        else 1.0
    )
    workflow_acceptance_case_coverage_ratio = (
        len(required_workflows.intersection(covered_workflows)) / len(required_workflows)
        if required_workflows
        else 1.0
    )
    frozen_sample_reproducibility_ratio = (
        reproducible_count / len(public_samples) if public_samples else 1.0
    )
    whole_machine_route_coverage_ratio = (
        len(required_targets.intersection(route_targets)) / len(required_targets)
        if required_targets
        else 1.0
    )
    finite_signal_ratio_and_nonfinite_count = (
        min(
            (
                report.numerical_stability
                if report.nonfinite_signal_count <= report.thresholds.max_nonfinite_signals
                else 0.0
            )
            for report in case_reports
        )
        if case_reports
        else 0.0
    )
    normalized_samples_per_second_ratio = (
        min(report.performance_ceiling for report in case_reports) if case_reports else 0.0
    )
    acceptance_pass_ratio = (
        sum(1.0 for report in case_reports if report.passed) / len(case_reports)
        if case_reports
        else 0.0
    )

    metrics = {
        "formal_object_coverage_ratio": formal_object_coverage_ratio,
        "required_workflow_coverage_ratio": required_workflow_coverage_ratio,
        "capability_contract_coverage_ratio": capability_contract_coverage_ratio,
        "module_relationship_coverage_ratio": module_relationship_coverage_ratio,
        "stage_deliverable_coverage_ratio": stage_deliverable_coverage_ratio,
        "bridge_plan_coverage_ratio": bridge_plan_coverage_ratio,
        "promotion_rule_coverage_ratio": promotion_rule_coverage_ratio,
        "workflow_acceptance_case_coverage_ratio": workflow_acceptance_case_coverage_ratio,
        "frozen_sample_reproducibility_ratio": frozen_sample_reproducibility_ratio,
        "whole_machine_route_coverage_ratio": whole_machine_route_coverage_ratio,
        "finite_signal_ratio_and_nonfinite_count": finite_signal_ratio_and_nonfinite_count,
        "normalized_samples_per_second_ratio": normalized_samples_per_second_ratio,
        "acceptance_pass_ratio": acceptance_pass_ratio,
        "native_self_check_available_ratio": 1.0 if native_self_check.symbol_available else 0.0,
        "native_self_check_pass_ratio": 1.0 if native_self_check.passed else 0.0,
        "native_self_check_freeze_readiness_ratio": 0.0 if native_self_check.freeze_blocking else 1.0,
        "native_self_check_source_contract_ratio": (
            1.0 if native_self_check.source_contract_frozen else 0.0
        ),
        "native_source_contract_marker_coverage_ratio": float(
            native_self_check.source_contract_marker_coverage
        ),
    }

    failing_gate_ids = []
    for gate in hala_blockdiagram_acceptance_gates():
        metric_value = metrics.get(gate.metric_id)
        if metric_value is None:
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_GATE_METRIC_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram acceptance gate references an unknown metric",
                    context={"gate_id": gate.gate_id, "metric_id": gate.metric_id},
                )
            )
            continue
        if not _compare_metric(metric_value, gate.comparator, gate.threshold):
            failing_gate_ids.append(gate.gate_id)
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram foundation acceptance gate failed",
                    context={
                        "gate_id": gate.gate_id,
                        "metric_id": gate.metric_id,
                        "metric_value": metric_value,
                        "comparator": gate.comparator,
                        "threshold": gate.threshold,
                    },
                )
            )

    if workflow_acceptance_case_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_WORKFLOW_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram acceptance suite does not cover every required frozen workflow",
                context={
                    "covered_workflows": sorted(covered_workflows),
                    "required_workflows": list(required_workflows),
                },
            )
        )
    if capability_contract_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_CAPABILITY_CONTRACT_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation packet does not declare every required capability contract",
                context={
                    "declared_capabilities": sorted(capability_contract_ids),
                    "required_capability_contracts": list(required_capability_contracts),
                },
            )
        )
    if module_relationship_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_MODULE_RELATIONSHIP_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation packet does not cover every required module relationship",
                context={
                    "declared_module_relationships": sorted(module_relationship_ids),
                    "required_module_relationships": list(required_relationships),
                },
            )
        )
    if stage_deliverable_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_DELIVERABLE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation packet is missing one or more required stage deliverable categories",
                context={
                    "declared_deliverable_categories": sorted(deliverable_categories),
                    "required_deliverable_categories": list(required_deliverable_categories),
                },
            )
        )
    if bridge_plan_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_BRIDGE_PLAN_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation packet is missing a required external bridge exit plan",
                context={
                    "declared_bridge_plans": sorted(bridge_plan_ids),
                    "required_bridge_plans": list(required_bridge_plan_ids),
                },
            )
        )
    if promotion_rule_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_PROMOTION_RULE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation packet does not define every required capability promotion rule",
                context={
                    "declared_promotion_rules": sorted(promotion_rule_ids),
                    "required_promotion_capabilities": list(required_promotion_capabilities),
                },
            )
        )
    if frozen_sample_reproducibility_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_SAMPLE_REPRODUCIBILITY_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more frozen public sample packages are not reproducible from the current formal builders",
                context={"frozen_sample_reproducibility_ratio": frozen_sample_reproducibility_ratio},
            )
        )
    if whole_machine_route_coverage_ratio < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_ROUTE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="whole-machine route contracts do not cover every required integration target",
                context={
                    "route_targets": sorted(route_targets),
                    "required_integration_targets": list(required_targets),
                },
            )
        )
    if native_self_check.source_contract_marker_coverage < 1.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ACCEPTANCE_NATIVE_SOURCE_CONTRACT_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="native block-diagram source contract does not yet expose every required freeze-stage marker",
                context={
                    "source_contract_marker_coverage": float(
                        native_self_check.source_contract_marker_coverage
                    ),
                    "missing_markers": sorted(
                        marker
                        for marker, present in native_self_check.source_contract_markers.items()
                        if not present
                    ),
                },
            )
        )

    passed = (
        not failing_gate_ids
        and all(report.passed for report in case_reports)
        and capability_contract_coverage_ratio >= 1.0
        and module_relationship_coverage_ratio >= 1.0
        and stage_deliverable_coverage_ratio >= 1.0
        and bridge_plan_coverage_ratio >= 1.0
        and promotion_rule_coverage_ratio >= 1.0
        and workflow_acceptance_case_coverage_ratio >= 1.0
        and frozen_sample_reproducibility_ratio >= 1.0
        and whole_machine_route_coverage_ratio >= 1.0
        and not native_self_check.freeze_blocking
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_BLOCKDIAGRAM_ACCEPTANCE_EVALUATED",
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message="block-diagram foundation acceptance evaluation is ready"
            if passed
            else "block-diagram foundation acceptance evaluation requires follow-up before freeze promotion",
            context={
                "case_count": len(case_reports),
                "failing_gate_ids": list(failing_gate_ids),
                "native_self_check_passed": native_self_check.passed,
                "native_self_check_symbol_available": native_self_check.symbol_available,
                "native_self_check_freeze_blocking": native_self_check.freeze_blocking,
                "native_self_check_required_stage": native_self_check.required_stage.value,
                "public_only": public_only,
            },
        )
    )

    return BlockDiagramAcceptanceEvaluation(
        metrics=metrics,
        case_reports=tuple(case_reports),
        passed=passed,
        failing_gate_ids=tuple(failing_gate_ids),
        diagnostics=tuple(diagnostics),
    )


def hala_blockdiagram_teaching_sample_package() -> BlockDiagramAssetPackage:
    return _template_package("blockdiagram_teaching_sample")


def hala_blockdiagram_research_sample_package() -> BlockDiagramAssetPackage:
    return _template_package("blockdiagram_research_sample")


def hala_blockdiagram_hardware_promotion_evaluation_package() -> BlockDiagramAssetPackage:
    return _template_package("blockdiagram_hardware_promotion_evaluation")


def hala_blockdiagram_load_teaching_sample_package(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_teaching_sample",
) -> BlockDiagramAssetPackage:
    return _load_frozen_template_package(
        reference,
        template_id="blockdiagram_teaching_sample",
        canonical_path=_teaching_sample_asset_path(),
        label="block-diagram teaching sample package",
        aliases=("teaching_sample",),
    )


def hala_blockdiagram_load_research_sample_package(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_research_sample",
) -> BlockDiagramAssetPackage:
    return _load_frozen_template_package(
        reference,
        template_id="blockdiagram_research_sample",
        canonical_path=_research_sample_asset_path(),
        label="block-diagram research sample package",
        aliases=("research_sample",),
    )


def hala_blockdiagram_load_hardware_promotion_evaluation_package(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_hardware_promotion_evaluation",
) -> BlockDiagramAssetPackage:
    return _load_frozen_template_package(
        reference,
        template_id="blockdiagram_hardware_promotion_evaluation",
        canonical_path=_hardware_promotion_evaluation_asset_path(),
        label="block-diagram hardware promotion evaluation package",
        aliases=("hardware_promotion_evaluation",),
    )


def hala_blockdiagram_load_package(
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_teaching_sample"
    ),
) -> BlockDiagramAssetPackage:
    return _load_formal_object_package_reference(
        reference,
        label="block-diagram formal object package",
    )


def hala_blockdiagram_load_block_diagram(
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_teaching_sample"
    ),
    *,
    block_factory: Optional[Callable[..., Any] | Mapping[str, Callable[..., Any]]] = None,
    require_executable_blocks: bool = False,
) -> BlockDiagram:
    package = _load_formal_object_package_reference(
        reference,
        label="block-diagram executable restore package",
    )
    return BlockDiagram.from_formal_objects(
        package.block_diagram_object,
        package.connection_topology_table,
        layout_record=package.layout_record,
        semantic_card=package.semantic_card,
        diagnostics=package.diagnostics,
        block_factory=block_factory,
        require_executable_blocks=require_executable_blocks,
    )


def _load_formal_object_package_reference(
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any],
    *,
    label: str,
) -> BlockDiagramAssetPackage:
    if isinstance(reference, BlockDiagramAssetPackage):
        return reference

    inline_payload = _inline_json_payload(reference, label=label)
    if inline_payload is not None:
        try:
            return BlockDiagramAssetPackage.from_dict(inline_payload)
        except (KeyError, TypeError, ValueError) as exc:
            raise ValueError(f"{label} must decode to a block-diagram asset package") from exc

    normalized_reference = (
        _normalized_asset_reference(reference)
        if isinstance(reference, (str, Path))
        else ""
    )
    if not normalized_reference:
        return hala_blockdiagram_teaching_sample_package()

    for item in _foundation_asset().get("template_assets", ()):
        template_id = str(item.get("template_id", "")).strip()
        package_asset = str(item.get("package_asset", "")).strip()
        package_name = Path(package_asset).name if package_asset else ""
        package_stem = Path(package_asset).stem if package_asset else ""
        candidate_keys = {
            _normalized_asset_reference(candidate)
            for candidate in (
                template_id,
                package_asset,
                template_id[len("blockdiagram_") :] if template_id.startswith("blockdiagram_") else "",
                package_name,
                package_stem,
                package_stem[len("blockdiagram_") :]
                if package_stem.startswith("blockdiagram_")
                else "",
                str(item.get("asset_path", "")).strip(),
                str(item.get("sample_id", "")).strip(),
            )
            if candidate
        }
        if normalized_reference not in candidate_keys:
            continue
        if package_asset:
            return _load_package(package_asset)
        if template_id:
            return _template_package(template_id)

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(f"unknown {label} reference: {reference}")

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(f"{label} asset is missing: {resolved_path}")

    try:
        return BlockDiagramAssetPackage.from_dict(payload)
    except (KeyError, TypeError, ValueError) as exc:
        raise ValueError(f"{label} must resolve to a block-diagram asset package") from exc


def hala_blockdiagram_load_formal_object(
    object_id: str,
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_teaching_sample"
    ),
) -> BlockDiagramObject | ConnectionTopologyTable | LayoutRecord | SemanticCard:
    package = _load_formal_object_package_reference(
        reference,
        label="block-diagram formal object package",
    )
    normalized_object_id = str(object_id).strip()

    if normalized_object_id == "block_diagram_object":
        return package.block_diagram_object
    if normalized_object_id == "connection_topology_table":
        return package.connection_topology_table
    if normalized_object_id == "layout_record":
        return package.layout_record
    if normalized_object_id == "semantic_card":
        return package.semantic_card

    raise KeyError(f"unknown block-diagram formal object id: {object_id}")


def hala_blockdiagram_load_block_diagram_object(
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_teaching_sample"
    ),
) -> BlockDiagramObject:
    return hala_blockdiagram_load_formal_object(
        "block_diagram_object",
        reference=reference,
    )


def hala_blockdiagram_load_connection_topology_table(
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_teaching_sample"
    ),
) -> ConnectionTopologyTable:
    return hala_blockdiagram_load_formal_object(
        "connection_topology_table",
        reference=reference,
    )


def hala_blockdiagram_load_layout_record(
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_teaching_sample"
    ),
) -> LayoutRecord:
    return hala_blockdiagram_load_formal_object(
        "layout_record",
        reference=reference,
    )


def hala_blockdiagram_load_semantic_card(
    reference: BlockDiagramAssetPackage | str | Path | bytes | Mapping[str, Any] = (
        "blockdiagram_teaching_sample"
    ),
) -> SemanticCard:
    return hala_blockdiagram_load_formal_object(
        "semantic_card",
        reference=reference,
    )


def hala_blockdiagram_run_acceptance_case(
    case: BlockDiagramAcceptanceCase | str,
) -> Tuple[BlockDiagramAssetPackage, BlockDiagramAcceptanceReport]:
    resolved_case = case
    if isinstance(case, str):
        matches = hala_blockdiagram_acceptance_suite(case)
        if not matches:
            raise KeyError(f"unknown block-diagram acceptance case: {case}")
        resolved_case = matches[0]

    package = _load_package(resolved_case.package_asset)
    diagram = BlockDiagram.from_package_dict(
        package.to_dict(),
        block_factory=hala_blockdiagram_default_block_factory,
    )
    report = diagram.assess_acceptance(
        t_span=resolved_case.t_span,
        dt=resolved_case.dt,
        method=resolved_case.method,
        thresholds=AcceptanceThresholds(
            functional_completeness_min=resolved_case.expected_functional_completeness_min,
            numerical_stability_min=resolved_case.expected_numerical_stability_min,
            performance_ceiling_min=resolved_case.expected_performance_ceiling_min,
            min_samples_per_second=resolved_case.min_samples_per_second,
            max_compile_seconds=resolved_case.max_compile_seconds,
            max_simulation_seconds=resolved_case.max_simulation_seconds,
            max_nonfinite_signals=resolved_case.max_nonfinite_signals,
        ),
    )
    return package, report


def _asset_inventory() -> Dict[str, bool]:
    asset = _foundation_asset()
    return {
        str(path): _resolve_asset_path(str(path)).exists()
        for path in asset.get("asset_paths", ())
    }


def hala_blockdiagram_foundation_freeze() -> Mapping[str, Any]:
    return _freeze_stage_value(_foundation_freeze_asset_payload())


@lru_cache(maxsize=1)
def hala_blockdiagram_foundation_packet() -> BlockDiagramFoundationPacket:
    asset = _foundation_asset()
    surface_packet = python_surface_backend_packet("simulate_blockdiagram", _PUBLIC_OPERATIONS)
    native_self_check = hala_blockdiagram_native_self_check()
    acceptance_evaluation = hala_blockdiagram_acceptance_evaluation(public_only=True)
    capability_contracts = hala_blockdiagram_capability_contracts()
    capability_stage_matrix = hala_blockdiagram_capability_stage_matrix()
    bridge_plans = hala_blockdiagram_bridge_plans()
    module_relationships = hala_blockdiagram_module_relationships()
    template_assets = hala_blockdiagram_template_assets()
    stage_deliverables = hala_blockdiagram_stage_deliverables()
    public_sample_packages = hala_blockdiagram_public_sample_packages(public_only=True)
    promotion_rules = hala_blockdiagram_promotion_rules()
    route_contracts = hala_blockdiagram_workspace_route_contracts()
    formal_objects = hala_blockdiagram_formal_objects()
    diagnostics = list(surface_packet.diagnostics)
    native_asset_exports_ready = _native_asset_exports_ready()
    native_assets_preferred = _prefer_native_asset_exports()
    frozen_objects = tuple(str(item) for item in asset.get("frozen_objects", ()))
    integration_targets = tuple(str(item) for item in asset.get("integration_targets", ()))
    missing_assets = [
        str(path)
        for path in asset.get("asset_paths", ())
        if not _resolve_asset_path(str(path)).exists()
    ]
    diagnostics.extend(
        _formal_object_ledger_diagnostics(
            frozen_objects,
            formal_objects,
            integration_targets,
        )
    )

    if not _foundation_asset_path().exists():
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ASSET_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation asset is missing from the simulate resource bundle",
                context={"expected_path": str(_foundation_asset_path())},
            )
        )
    elif missing_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_FOUNDATION_ASSET_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more block-diagram foundation assets are missing",
                context={"missing_assets": missing_assets},
            )
        )
    if native_asset_exports_ready:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_ASSET_EXPORTS_READY",
                severity=DiagnosticSeverity.INFO,
                message=(
                    "block-diagram native asset exports match the canonical freeze-stage contracts "
                    "and can serve as the primary asset source"
                ),
                context={
                    "preferred_by_default": native_assets_preferred,
                    "json_asset_count": len(_NATIVE_EXPORT_CANONICAL_JSON_ASSETS),
                    "package_asset_count": len(_NATIVE_EXPORT_CANONICAL_PACKAGE_ASSETS),
                },
            )
        )
    if (
        native_asset_exports_ready
        and asset.get("external_bridge_policy", {}).get("fmi_import") == "temporary_bridge_with_exit_plan"
    ):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_BRIDGE_EXIT_PLAN_READY",
                severity=DiagnosticSeverity.INFO,
                message=(
                    "native asset loading is ready to replace the temporary bridge path for "
                    "public block-diagram workflows"
                ),
                context={
                    "bridge_plan_ids": [item.bridge_id for item in bridge_plans],
                    "public_sample_count": len(public_sample_packages),
                    "preferred_by_default": native_assets_preferred,
                },
            )
        )
    if not surface_packet.native_library_loaded:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_PENDING",
                severity=(
                    DiagnosticSeverity.INFO
                    if _native_self_check_deferred(
                        native_self_check.required_stage,
                        native_self_check.freeze_blocking,
                    )
                    else DiagnosticSeverity.WARNING
                ),
                message=(
                    "block-diagram frozen objects are ready and native bridge loading remains deferred beyond foundation freeze"
                    if _native_self_check_deferred(
                        native_self_check.required_stage,
                        native_self_check.freeze_blocking,
                    )
                    else "block-diagram frozen objects are ready but native bridge integration is not loaded"
                ),
                context={
                    "integration_targets": list(asset.get("integration_targets", ())),
                    "required_stage": native_self_check.required_stage.value,
                    "source_contract_frozen": native_self_check.source_contract_frozen,
                },
            )
        )
    elif not native_self_check.symbol_available and not native_self_check.freeze_blocking:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_NATIVE_DEFERRED",
                severity=DiagnosticSeverity.INFO,
                message=(
                    "block-diagram native symbol integration is deferred beyond foundation freeze; "
                    "current freeze relies on formal source contracts and Python acceptance evidence"
                ),
                context={
                    "required_stage": native_self_check.required_stage.value,
                    "source_contract_frozen": native_self_check.source_contract_frozen,
                    "source_contract_paths": list(native_self_check.source_contract_paths),
                },
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_FOUNDATION_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message="block-diagram frozen objects are aligned with runtime, memory, container, acceptance, and route baselines",
                context={
                    "runtime_alignment": list(asset.get("runtime_alignment", ())),
                    "route_count": len(route_contracts),
                    "public_sample_count": len(public_sample_packages),
                    "stage_deliverable_count": len(stage_deliverables),
                    "capability_contract_count": len(capability_contracts),
                },
            )
        )
    if not capability_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_CAPABILITY_CONTRACTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation is missing capability contracts for public and internal promises",
                context={"public_capabilities": list(asset.get("public_capabilities", ()))},
            )
        )
    if not module_relationships:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_MODULE_RELATIONSHIPS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation is missing formal module relationship descriptions",
                context={"expected_relationships": list(_required_module_relationships())},
            )
        )
    if not stage_deliverables:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_STAGE_DELIVERABLES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation is missing stage deliverables for function, performance, diagnostics, documentation, templates, or samples",
                context={"expected_categories": list(_required_deliverable_categories())},
            )
        )
    if not promotion_rules:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_PROMOTION_RULES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation is missing capability promotion rules beyond foundation freeze",
                context={"expected_capabilities": list(_required_promotion_capabilities())},
            )
        )
    if (
        asset.get("external_bridge_policy", {}).get("fmi_import") == "temporary_bridge_with_exit_plan"
        and not bridge_plans
    ):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_BRIDGE_PLANS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation declares a temporary bridge policy but no formal bridge exit plan",
                context={"required_bridge_plans": list(_required_bridge_plans())},
            )
        )
    if not template_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_TEMPLATE_ASSETS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation is missing formal template assets",
                context={"stage": asset.get("stage", HALA_BLOCKDIAGRAM_FOUNDATION_STAGE)},
            )
        )
    if not public_sample_packages:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_PUBLIC_SAMPLES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation is missing public sample packages",
                context={"template_count": len(template_assets)},
            )
        )
    if not bridge_plans and asset.get("external_bridge_policy", {}):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_BRIDGE_PLAN_INVENTORY_EMPTY",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation declares external bridge policy but does not list bridge plans",
                context={"external_bridge_policy": dict(asset.get("external_bridge_policy", {}))},
            )
        )
    if not route_contracts:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ROUTE_CONTRACTS_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation is missing whole-machine route contracts",
                context={"integration_targets": list(asset.get("integration_targets", ()))},
            )
        )

    diagnostics.extend(_template_relationship_diagnostics(public_only=True))
    diagnostics.extend(acceptance_evaluation.diagnostics)

    return BlockDiagramFoundationPacket(
        packet=str(asset.get("packet", HALA_BLOCKDIAGRAM_FOUNDATION_PACKET)),
        version_semantics=str(asset.get("version_semantics", HALA_BLOCKDIAGRAM_FOUNDATION_VERSION)),
        stage=BlockDiagramFoundationStage(str(asset.get("stage", HALA_BLOCKDIAGRAM_FOUNDATION_STAGE))),
        frozen_objects=frozen_objects,
        surface_packet=surface_packet,
        public_capabilities=tuple(str(item) for item in asset.get("public_capabilities", ())),
        internal_validation_capabilities=tuple(
            str(item) for item in asset.get("internal_validation_only_capabilities", ())
        ),
        formal_objects=formal_objects,
        capability_contracts=capability_contracts,
        capability_stage_matrix=capability_stage_matrix,
        workflows=hala_blockdiagram_workflow_contracts(),
        acceptance_gates=hala_blockdiagram_acceptance_gates(),
        bridge_plans=bridge_plans,
        module_relationships=module_relationships,
        template_assets=template_assets,
        stage_deliverables=stage_deliverables,
        acceptance_cases=hala_blockdiagram_acceptance_suite(public_only=True),
        public_sample_packages=public_sample_packages,
        promotion_rules=promotion_rules,
        runtime_alignment=tuple(str(item) for item in asset.get("runtime_alignment", ())),
        integration_targets=integration_targets,
        workspace_entry_id=str(
            asset.get("workspace_entry_id", "workspace_entry.simulate.blockdiagram.foundation")
        ),
        route_contracts=route_contracts,
        reference_profiles=tuple(str(item) for item in asset.get("reference_profiles", ())),
        shared_foundation_alignment=dict(asset.get("shared_foundation_alignment", {})),
        acceptance_thresholds=dict(asset.get("acceptance_thresholds", {})),
        asset_paths=tuple(str(item) for item in asset.get("asset_paths", ())),
        hardware_evaluation_lanes=tuple(str(item) for item in asset.get("hardware_evaluation_lanes", ())),
        external_bridge_policy=dict(asset.get("external_bridge_policy", {})),
        native_self_check=native_self_check,
        acceptance_evaluation=acceptance_evaluation,
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def hala_blockdiagram_foundation_workspace_entry() -> BlockDiagramFoundationWorkspaceEntry:
    foundation_packet = hala_blockdiagram_foundation_packet()
    workflow_ids = {workflow.workflow_id for workflow in foundation_packet.workflows}
    diagnostics = list(foundation_packet.diagnostics)
    template_contract_ready = not any(
        record.code in _TEMPLATE_RELATIONSHIP_WARNING_CODES
        and record.severity != DiagnosticSeverity.INFO
        for record in diagnostics
    )
    formal_object_ledger_ready = not any(
        record.code in _FORMAL_OBJECT_LEDGER_WARNING_CODES
        and record.severity != DiagnosticSeverity.INFO
        for record in diagnostics
    )
    public_template_ids = {
        template.template_id
        for template in foundation_packet.template_assets
        if template.commitment == BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
    }
    public_sample_ids = {sample.template_id for sample in foundation_packet.public_sample_packages}
    route_contract_ready = bool(foundation_packet.route_contracts)

    if not public_template_ids.issubset(public_sample_ids):
        template_contract_ready = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_TEMPLATE_SAMPLE_GAP",
                severity=DiagnosticSeverity.WARNING,
                message="one or more public block-diagram templates do not have matching public sample packages",
                context={
                    "public_template_ids": sorted(public_template_ids),
                    "public_sample_ids": sorted(public_sample_ids),
                },
            )
        )
    if not any(item.public for item in foundation_packet.stage_deliverables):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_PUBLIC_DELIVERABLES_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="block-diagram foundation workspace entry cannot expose stage deliverables because none are marked public",
                context={"deliverable_count": len(foundation_packet.stage_deliverables)},
            )
        )

    for route in foundation_packet.route_contracts:
        route_passed = True
        route_workflow_ids = set(route.workflow_ids)
        if route.target not in foundation_packet.integration_targets:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_ROUTE_TARGET_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram workspace route target is outside the frozen integration targets",
                    context={"route_id": route.route_id, "target": route.target},
                )
            )
        if not set(route.required_objects).issubset(set(foundation_packet.frozen_objects)):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_ROUTE_OBJECT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram workspace route requires objects outside the frozen object set",
                    context={
                        "route_id": route.route_id,
                        "required_objects": list(route.required_objects),
                    },
                )
            )
        if not set(route.workflow_ids).issubset(workflow_ids):
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_ROUTE_WORKFLOW_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram workspace route references workflows outside the frozen workflow set",
                    context={"route_id": route.route_id, "workflow_ids": list(route.workflow_ids)},
                )
            )
        if not route.package_kinds:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_ROUTE_PACKAGE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram workspace route does not declare supported package kinds",
                    context={"route_id": route.route_id},
                )
            )
        if not route.workspace_entry or not route.scheduler_entry or not route.project_entry:
            route_passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BLOCKDIAGRAM_ROUTE_BINDING_INCOMPLETE",
                    severity=DiagnosticSeverity.WARNING,
                    message="block-diagram workspace route is missing workspace, scheduler, or project binding",
                    context={"route_id": route.route_id},
                )
            )
        for sample in foundation_packet.public_sample_packages:
            if route.target not in sample.entry_targets:
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BLOCKDIAGRAM_ROUTE_SAMPLE_TARGET_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="public block-diagram sample does not expose the frozen route target",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "target": route.target,
                        },
                    )
                )
            if not set(route.package_kinds).issubset(set(sample.package_kinds)):
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BLOCKDIAGRAM_ROUTE_SAMPLE_PACKAGE_GAP",
                        severity=DiagnosticSeverity.WARNING,
                        message="public block-diagram sample does not expose all package kinds required by the route contract",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "required_package_kinds": list(route.package_kinds),
                        },
                    )
                )
            missing_sample_workflows = sorted(route_workflow_ids.difference(sample.workflow_ids))
            if missing_sample_workflows:
                route_passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BLOCKDIAGRAM_ROUTE_SAMPLE_WORKFLOW_GAP",
                        severity=DiagnosticSeverity.WARNING,
                        message="public block-diagram sample does not expose all workflows required by the route contract",
                        context={
                            "route_id": route.route_id,
                            "sample_id": sample.sample_id,
                            "missing_workflow_ids": missing_sample_workflows,
                        },
                    )
                )
        route_contract_ready = route_contract_ready and route_passed
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BLOCKDIAGRAM_ROUTE_READY",
                severity=DiagnosticSeverity.INFO if route_passed else DiagnosticSeverity.WARNING,
                message="block-diagram workspace route contract is ready for whole-machine integration"
                if route_passed
                else "block-diagram workspace route contract requires correction before whole-machine integration",
                context={"route_id": route.route_id, "target": route.target, "passed": route_passed},
            )
        )

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_BLOCKDIAGRAM_WORKSPACE_ENTRY_READY",
            severity=(
                DiagnosticSeverity.INFO
                if (
                    foundation_packet.acceptance_evaluation.passed
                    and route_contract_ready
                    and template_contract_ready
                    and formal_object_ledger_ready
                )
                else DiagnosticSeverity.WARNING
            ),
            message="block-diagram foundation workspace entry is ready for unified desktop, scheduler, and project routes"
            if (
                foundation_packet.acceptance_evaluation.passed
                and route_contract_ready
                and template_contract_ready
                and formal_object_ledger_ready
            )
            else "block-diagram foundation workspace entry is present but one or more route or acceptance checks are still failing",
            context={
                "entry_id": foundation_packet.workspace_entry_id,
                "route_count": len(foundation_packet.route_contracts),
                "public_sample_count": len(foundation_packet.public_sample_packages),
                "template_contract_ready": template_contract_ready,
                "formal_object_ledger_ready": formal_object_ledger_ready,
                "route_contract_ready": route_contract_ready,
            },
        )
    )

    return BlockDiagramFoundationWorkspaceEntry(
        entry_id=foundation_packet.workspace_entry_id,
        foundation_packet=foundation_packet,
        route_contracts=foundation_packet.route_contracts,
        public_sample_packages=foundation_packet.public_sample_packages,
        template_assets=foundation_packet.template_assets,
        stage_deliverables=foundation_packet.stage_deliverables,
        acceptance_evaluation=foundation_packet.acceptance_evaluation,
        asset_inventory=_asset_inventory(),
        integration_targets=foundation_packet.integration_targets,
        diagnostics=tuple(diagnostics),
    )


def hala_blockdiagram_load_foundation_packet(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_foundation_packet",
) -> BlockDiagramFoundationPacket:
    canonical_packet = hala_blockdiagram_foundation_packet()
    normalized_reference = _normalized_asset_reference(reference)
    canonical_path = _foundation_packet_asset_path()
    recognized_references = {
        "",
        _normalized_asset_reference(canonical_packet.packet),
        _normalized_asset_reference(canonical_path),
        _normalized_asset_reference(canonical_path.name),
        _normalized_asset_reference(canonical_path.stem),
        "foundation_packet",
        "blockdiagram_foundation_packet",
    }
    if normalized_reference in recognized_references:
        return canonical_packet

    inline_payload = _inline_json_payload(reference, label="block-diagram foundation packet")
    if inline_payload is not None:
        expected_payload = _canonical_foundation_packet_payload()
        if inline_payload != expected_payload:
            raise ValueError(
                "block-diagram foundation packet payload drifted from the frozen contract"
            )
        return canonical_packet

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(
            f"unknown block-diagram foundation packet reference: {reference}"
        )

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(
            f"block-diagram foundation packet asset is missing: {resolved_path}"
        )

    expected_payload = _canonical_foundation_packet_payload()
    if payload != expected_payload:
        raise ValueError(
            "block-diagram foundation packet payload drifted from the frozen contract"
        )
    return canonical_packet


def hala_blockdiagram_load_foundation_boundary(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_foundation_boundary",
) -> BlockDiagramFoundationBoundary:
    canonical_boundary = hala_blockdiagram_foundation_boundary()
    normalized_reference = _normalized_asset_reference(reference)
    canonical_path = _foundation_boundary_asset_path()
    recognized_references = {
        "",
        _normalized_asset_reference(canonical_path),
        _normalized_asset_reference(canonical_path.name),
        _normalized_asset_reference(canonical_path.stem),
        "foundation_boundary",
        "blockdiagram_foundation_boundary",
    }
    if normalized_reference in recognized_references:
        return canonical_boundary

    inline_payload = _inline_json_payload(reference, label="block-diagram foundation boundary")
    if inline_payload is not None:
        expected_payload = _canonical_foundation_boundary_payload()
        if inline_payload != expected_payload:
            raise ValueError(
                "block-diagram foundation boundary payload drifted from the frozen contract"
            )
        return canonical_boundary

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(
            f"unknown block-diagram foundation boundary reference: {reference}"
        )

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(
            f"block-diagram foundation boundary asset is missing: {resolved_path}"
        )

    expected_payload = _canonical_foundation_boundary_payload()
    if payload != expected_payload:
        raise ValueError(
            "block-diagram foundation boundary payload drifted from the frozen contract"
        )
    return canonical_boundary


def hala_blockdiagram_load_foundation_freeze(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_foundation_freeze",
) -> Mapping[str, Any]:
    canonical_freeze = hala_blockdiagram_foundation_freeze()
    normalized_reference = _normalized_asset_reference(reference)
    canonical_path = _foundation_asset_path()
    recognized_references = {
        "",
        _normalized_asset_reference(canonical_freeze.get("packet", "")),
        _normalized_asset_reference(canonical_path),
        _normalized_asset_reference(canonical_path.name),
        _normalized_asset_reference(canonical_path.stem),
        "foundation_freeze",
        "blockdiagram_foundation_freeze",
    }
    if normalized_reference in recognized_references:
        return canonical_freeze

    inline_payload = _inline_json_payload(reference, label="block-diagram foundation freeze")
    if inline_payload is not None:
        expected_payload = _canonical_foundation_freeze_payload()
        if inline_payload != expected_payload:
            raise ValueError(
                "block-diagram foundation freeze payload drifted from the frozen contract"
            )
        return canonical_freeze

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(
            f"unknown block-diagram foundation freeze reference: {reference}"
        )

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(
            f"block-diagram foundation freeze asset is missing: {resolved_path}"
        )

    expected_payload = _canonical_foundation_freeze_payload()
    if payload != expected_payload:
        raise ValueError(
            "block-diagram foundation freeze payload drifted from the frozen contract"
        )
    return canonical_freeze


def hala_blockdiagram_load_acceptance_evaluation(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_acceptance_evaluation",
) -> BlockDiagramAcceptanceEvaluation:
    canonical_evaluation = hala_blockdiagram_acceptance_evaluation(public_only=True)
    normalized_reference = _normalized_asset_reference(reference)
    canonical_path = _acceptance_evaluation_asset_path()
    recognized_references = {
        "",
        _normalized_asset_reference(canonical_path),
        _normalized_asset_reference(canonical_path.name),
        _normalized_asset_reference(canonical_path.stem),
        "acceptance_evaluation",
        "blockdiagram_acceptance_evaluation",
    }
    if normalized_reference in recognized_references:
        return canonical_evaluation

    inline_payload = _inline_json_payload(reference, label="block-diagram acceptance evaluation")
    if inline_payload is not None:
        expected_payload = _canonical_acceptance_evaluation_payload()
        if inline_payload != expected_payload:
            raise ValueError(
                "block-diagram acceptance evaluation payload drifted from the frozen contract"
            )
        return canonical_evaluation

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(
            f"unknown block-diagram acceptance evaluation reference: {reference}"
        )

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(
            f"block-diagram acceptance evaluation asset is missing: {resolved_path}"
        )

    expected_payload = _canonical_acceptance_evaluation_payload()
    if payload != expected_payload:
        raise ValueError(
            "block-diagram acceptance evaluation payload drifted from the frozen contract"
        )
    return canonical_evaluation


def hala_blockdiagram_load_foundation_workspace_entry(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_foundation_workspace_entry",
) -> BlockDiagramFoundationWorkspaceEntry:
    canonical_entry = hala_blockdiagram_foundation_workspace_entry()
    normalized_reference = _normalized_asset_reference(reference)
    canonical_path = _workspace_entry_asset_path()
    recognized_references = {
        "",
        _normalized_asset_reference(canonical_entry.entry_id),
        _normalized_asset_reference(canonical_path),
        _normalized_asset_reference(canonical_path.name),
        _normalized_asset_reference(canonical_path.stem),
        "foundation_workspace_entry",
        "blockdiagram_foundation_workspace_entry",
    }
    if normalized_reference in recognized_references:
        return canonical_entry

    inline_payload = _inline_json_payload(reference, label="block-diagram foundation workspace entry")
    if inline_payload is not None:
        expected_payload = _canonical_workspace_entry_payload()
        if inline_payload != expected_payload:
            raise ValueError(
                "block-diagram foundation workspace entry payload drifted from the frozen contract"
            )
        return canonical_entry

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(
            f"unknown block-diagram foundation workspace entry reference: {reference}"
        )

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(
            f"block-diagram foundation workspace entry asset is missing: {resolved_path}"
        )

    expected_payload = _canonical_workspace_entry_payload()
    if payload != expected_payload:
        raise ValueError(
            "block-diagram foundation workspace entry payload drifted from the frozen contract"
        )
    return canonical_entry


def hala_blockdiagram_foundation_manifest() -> Mapping[str, Any]:
    foundation_boundary = hala_blockdiagram_foundation_boundary()
    foundation_packet = hala_blockdiagram_foundation_packet()
    workspace_entry = hala_blockdiagram_foundation_workspace_entry()
    internal_validation_packages = tuple(
        package
        for package in hala_blockdiagram_public_sample_packages(public_only=False)
        if package.commitment != BlockDiagramCommitmentLevel.PUBLIC_MAINLINE
    )
    return {
        "surface_packet": foundation_packet.surface_packet,
        "foundation_boundary": foundation_boundary,
        "foundation_packet": foundation_packet,
        "workspace_entry": workspace_entry,
        "capability_contracts": foundation_packet.capability_contracts,
        "capability_stage_matrix": foundation_packet.capability_stage_matrix,
        "bridge_plans": foundation_packet.bridge_plans,
        "template_assets": foundation_packet.template_assets,
        "stage_deliverables": foundation_packet.stage_deliverables,
        "public_sample_packages": workspace_entry.public_sample_packages,
        "internal_validation_packages": internal_validation_packages,
        "promotion_rules": foundation_packet.promotion_rules,
        "native_self_check": foundation_packet.native_self_check,
        "acceptance_evaluation": workspace_entry.acceptance_evaluation,
        "route_contracts": foundation_packet.route_contracts,
        "asset_inventory": dict(workspace_entry.asset_inventory),
        "asset_paths": list(foundation_packet.asset_paths),
        "shared_foundation_alignment": dict(foundation_packet.shared_foundation_alignment),
        "module_relationships": {
            key: dict(value) for key, value in foundation_packet.module_relationships.items()
        },
        "external_bridge_policy": dict(foundation_packet.external_bridge_policy),
    }


def hala_blockdiagram_load_foundation_manifest(
    reference: str | Path | bytes | Mapping[str, Any] = "blockdiagram_foundation_manifest",
) -> Mapping[str, Any]:
    canonical_manifest = hala_blockdiagram_foundation_manifest()
    normalized_reference = _normalized_asset_reference(reference)
    canonical_path = _foundation_manifest_asset_path()
    recognized_references = {
        "",
        _normalized_asset_reference(canonical_path),
        _normalized_asset_reference(canonical_path.name),
        _normalized_asset_reference(canonical_path.stem),
        "foundation_manifest",
        "blockdiagram_foundation_manifest",
    }
    if normalized_reference in recognized_references:
        return canonical_manifest

    inline_payload = _inline_json_payload(reference, label="block-diagram foundation manifest")
    if inline_payload is not None:
        expected_payload = _canonical_foundation_manifest_payload()
        if inline_payload != expected_payload:
            raise ValueError(
                "block-diagram foundation manifest payload drifted from the frozen contract"
            )
        return canonical_manifest

    resolved_path = _resolve_existing_json_reference(reference)
    if resolved_path is None:
        raise FileNotFoundError(
            f"unknown block-diagram foundation manifest reference: {reference}"
        )

    payload = _load_json_payload(resolved_path)
    if payload is None:
        raise FileNotFoundError(
            f"block-diagram foundation manifest asset is missing: {resolved_path}"
        )

    expected_payload = _canonical_foundation_manifest_payload()
    if payload != expected_payload:
        raise ValueError(
            "block-diagram foundation manifest payload drifted from the frozen contract"
        )
    return canonical_manifest


def hala_blockdiagram_write_foundation_assets(root: str | Path | None = None) -> Tuple[Path, ...]:
    root_path = _materialized_freeze_stage_root(root)
    _native_asset_exports_ready.cache_clear()
    _foundation_asset.cache_clear()
    _template_package.cache_clear()
    _blockdiagram_native_asset_export.cache_clear()
    _blockdiagram_native_sample_export.cache_clear()
    hala_blockdiagram_capability_contracts.cache_clear()
    hala_blockdiagram_capability_stage_matrix.cache_clear()
    hala_blockdiagram_bridge_plans.cache_clear()
    hala_blockdiagram_module_relationships.cache_clear()
    hala_blockdiagram_native_self_check.cache_clear()
    hala_blockdiagram_template_assets.cache_clear()
    hala_blockdiagram_stage_deliverables.cache_clear()
    hala_blockdiagram_promotion_rules.cache_clear()
    hala_blockdiagram_workspace_route_contracts.cache_clear()
    hala_blockdiagram_public_sample_packages.cache_clear()
    hala_blockdiagram_acceptance_evaluation.cache_clear()
    hala_blockdiagram_foundation_packet.cache_clear()
    hala_blockdiagram_foundation_boundary.cache_clear()
    hala_blockdiagram_foundation_workspace_entry.cache_clear()

    # Freeze-stage assets are contractual artifacts. When canonical payloads are checked in,
    # materialization must preserve those frozen objects instead of replaying host-local native
    # self-check or bridge state into the exported JSON.
    foundation_freeze_path = _write_json_asset(
        root_path / "blockdiagram_foundation_freeze.json",
        _canonical_foundation_freeze_payload(),
    )
    _foundation_asset.cache_clear()
    teaching_path = _write_json_asset(
        root_path / "blockdiagram_teaching_sample.json",
        _canonical_template_package_payload(
            "blockdiagram_teaching_sample",
            _teaching_sample_asset_path(),
        ),
    )
    research_path = _write_json_asset(
        root_path / "blockdiagram_research_sample.json",
        _canonical_template_package_payload(
            "blockdiagram_research_sample",
            _research_sample_asset_path(),
        ),
    )
    hardware_path = _write_json_asset(
        root_path / "blockdiagram_hardware_promotion_evaluation.json",
        _canonical_template_package_payload(
            "blockdiagram_hardware_promotion_evaluation",
            _hardware_promotion_evaluation_asset_path(),
        ),
    )
    written = (
        foundation_freeze_path,
        teaching_path,
        research_path,
        hardware_path,
        _write_json_asset(
            root_path / "blockdiagram_acceptance_evaluation.json",
            _canonical_acceptance_evaluation_payload(),
        ),
        _write_json_asset(
            root_path / "blockdiagram_foundation_packet.json",
            _canonical_foundation_packet_payload(),
        ),
        _write_json_asset(
            root_path / "blockdiagram_foundation_boundary.json",
            _canonical_foundation_boundary_payload(),
        ),
        _write_json_asset(
            root_path / "blockdiagram_foundation_workspace_entry.json",
            _canonical_workspace_entry_payload(),
        ),
        _write_json_asset(
            root_path / "blockdiagram_foundation_manifest.json",
            _canonical_foundation_manifest_payload(),
        ),
    )
    return written


__all__ = [
    "BlockDiagramAcceptanceCase",
    "BlockDiagramAcceptanceEvaluation",
    "BlockDiagramAcceptanceGate",
    "BlockDiagramBridgePlan",
    "BlockDiagramCapabilityContract",
    "BlockDiagramCapabilityStageStatus",
    "BlockDiagramCommitmentLevel",
    "BlockDiagramFormalObject",
    "BlockDiagramFoundationBoundary",
    "BlockDiagramFoundationLaneBoundary",
    "BlockDiagramFoundationPacket",
    "BlockDiagramFoundationStage",
    "BlockDiagramFoundationWorkspaceEntry",
    "BlockDiagramGateDimension",
    "BlockDiagramNativeSelfCheck",
    "BlockDiagramPromotionRule",
    "BlockDiagramPublicSamplePackage",
    "BlockDiagramStageDeliverable",
    "BlockDiagramTemplateAsset",
    "BlockDiagramWorkspaceRouteContract",
    "BlockDiagramWorkflowContract",
    "HALA_BLOCKDIAGRAM_FOUNDATION_PACKET",
    "HALA_BLOCKDIAGRAM_FOUNDATION_STAGE",
    "HALA_BLOCKDIAGRAM_FOUNDATION_VERSION",
    "hala_blockdiagram_acceptance_case",
    "hala_blockdiagram_load_acceptance_evaluation",
    "hala_blockdiagram_load_package",
    "hala_blockdiagram_load_block_diagram",
    "hala_blockdiagram_load_workspace_route_block_diagram",
    "hala_blockdiagram_load_block_diagram_object",
    "hala_blockdiagram_load_connection_topology_table",
    "hala_blockdiagram_load_formal_object",
    "hala_blockdiagram_load_hardware_promotion_evaluation_package",
    "hala_blockdiagram_load_layout_record",
    "hala_blockdiagram_load_semantic_card",
    "hala_blockdiagram_acceptance_evaluation",
    "hala_blockdiagram_acceptance_gates",
    "hala_blockdiagram_acceptance_suite",
    "hala_blockdiagram_bridge_plans",
    "hala_blockdiagram_capability_contracts",
    "hala_blockdiagram_capability_stage_matrix",
    "hala_blockdiagram_foundation_boundary",
    "hala_blockdiagram_foundation_freeze",
    "hala_blockdiagram_formal_objects",
    "hala_blockdiagram_public_sample_package",
    "hala_blockdiagram_load_foundation_freeze",
    "hala_blockdiagram_load_foundation_boundary",
    "hala_blockdiagram_load_foundation_packet",
    "hala_blockdiagram_load_foundation_manifest",
    "hala_blockdiagram_foundation_manifest",
    "hala_blockdiagram_load_research_sample_package",
    "hala_blockdiagram_load_teaching_sample_package",
    "hala_blockdiagram_load_foundation_workspace_entry",
    "hala_blockdiagram_foundation_packet",
    "hala_blockdiagram_foundation_workspace_entry",
    "hala_blockdiagram_module_relationships",
    "hala_blockdiagram_native_self_check",
    "hala_blockdiagram_promotion_rules",
    "hala_blockdiagram_public_sample_packages",
    "hala_blockdiagram_hardware_promotion_evaluation_package",
    "hala_blockdiagram_research_sample_package",
    "hala_blockdiagram_run_acceptance_case",
    "hala_blockdiagram_stage_deliverable",
    "hala_blockdiagram_stage_deliverables",
    "hala_blockdiagram_teaching_sample_package",
    "hala_blockdiagram_template_asset",
    "hala_blockdiagram_template_assets",
    "hala_blockdiagram_write_foundation_assets",
    "hala_blockdiagram_workspace_route_contracts",
    "hala_blockdiagram_workflow_contracts",
]
