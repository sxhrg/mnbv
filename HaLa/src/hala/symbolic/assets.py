from __future__ import annotations

import copy
from collections.abc import Mapping as MappingABC
from dataclasses import fields, is_dataclass
from enum import Enum
import hashlib
from importlib import import_module
import json
from functools import lru_cache
from pathlib import Path
from typing import (
    TYPE_CHECKING,
    Any,
    Callable,
    Dict,
    Mapping,
    Union,
    get_args,
    get_origin,
    get_type_hints,
)

from hala._paths import hala_resource_root

if TYPE_CHECKING:
    from hala.symbolic._foundation import (
        SymbolicAcceptanceEvaluation,
        SymbolicAcceptanceGate,
        SymbolicAcceptanceSample,
        SymbolicCapabilityCommitment,
        SymbolicCheckedInAssetDrift,
        SymbolicCrossModulePacket,
        SymbolicDeliveryAssetDigest,
        SymbolicDeliveryCategory,
        SymbolicExternalBridge,
        SymbolicFoundationDeliveryAudit,
        SymbolicFoundationFreezeSnapshot,
        SymbolicFoundationPacket,
        SymbolicFormalAssetPackLedgerEntry,
        SymbolicFormalFoundationAssetLedgerEntry,
        SymbolicFormalObjectLedgerEntry,
        SymbolicFirstUsablePacket,
        SymbolicFirstUsableWorkflowCapability,
        SymbolicHardwarePath,
        SymbolicHardwarePathKind,
        SymbolicHardwarePromotionEvaluation,
        SymbolicHybridSamplePackage,
        SymbolicPerformanceClosurePacket,
        SymbolicResearchSampleAsset,
        SymbolicResultObjectPackage,
        SymbolicRuleRewriteCachePackage,
        SymbolicStage,
        SymbolicStageMilestone,
        SymbolicTemplateAsset,
        SymbolicTeachingSampleAsset,
        SymbolicWorkflowContract,
        SymbolicWorkflowKind,
        SymbolicWorkspaceEntry,
    )


_ASSET_FILES = {
    "foundation_packet": "foundation_packet.json",
    "first_usable_packet": "first_usable_packet.json",
    "cross_module_packet": "cross_module_packet.json",
    "performance_closure_packet": "performance_closure_packet.json",
    "foundation_freeze_snapshot": "acceptance_reports/foundation_freeze_snapshot.json",
    "foundation_delivery_audit": "acceptance_reports/foundation_delivery_audit.json",
    "workspace_entry": "workspace_entry.json",
    "shared_binomial_result_object": "packages/symbolic-result-object-package/shared_binomial_result_object.json",
    "rewrite_cache_template": "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json",
    "hybrid_symbolic_numeric_sample": "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json",
    "expression_tree_ir_teaching_sample": "teaching_samples/expression_tree_ir_teaching_sample.json",
    "lexer_parser_reproduction_sample": "research_samples/lexer_parser_reproduction_sample.json",
    "hardware_promotion_evaluation": "performance_profiles/hardware_promotion_evaluation.json",
    "formal_modeling_domain_capability": "capabilities/formal_modeling_domain_capability.json",
    "formal_parser_asset_load_capability": "capabilities/formal_parser_asset_load_capability.json",
    "formal_rule_strategy_capability": "capabilities/formal_rule_strategy_capability.json",
}
_ASSET_NAME_BY_PATH = {
    asset_path: asset_name for asset_name, asset_path in _ASSET_FILES.items()
}

_FORMAL_ASSET_CLASS_NAMES = {
    "foundation_packet": "SymbolicFoundationPacket",
    "first_usable_packet": "SymbolicFirstUsablePacket",
    "cross_module_packet": "SymbolicCrossModulePacket",
    "performance_closure_packet": "SymbolicPerformanceClosurePacket",
    "foundation_freeze_snapshot": "SymbolicFoundationFreezeSnapshot",
    "foundation_delivery_audit": "SymbolicFoundationDeliveryAudit",
    "workspace_entry": "SymbolicWorkspaceEntry",
    "shared_binomial_result_object": "SymbolicResultObjectPackage",
    "rewrite_cache_template": "SymbolicRuleRewriteCachePackage",
    "hybrid_symbolic_numeric_sample": "SymbolicHybridSamplePackage",
    "expression_tree_ir_teaching_sample": "SymbolicTeachingSampleAsset",
    "lexer_parser_reproduction_sample": "SymbolicResearchSampleAsset",
    "hardware_promotion_evaluation": "SymbolicHardwarePromotionEvaluation",
    "formal_modeling_domain_capability": "SymbolicFirstUsableWorkflowCapability",
    "formal_parser_asset_load_capability": "SymbolicFirstUsableWorkflowCapability",
    "formal_rule_strategy_capability": "SymbolicFirstUsableWorkflowCapability",
}

_FORMAL_PACKAGE_IDS = {
    "shared_binomial_result_object": "symbolic-result-object-package",
    "rewrite_cache_template": "rule-and-rewrite-cache-package",
    "hybrid_symbolic_numeric_sample": "hybrid-symbolic-numeric-sample-package",
}

_FORMAL_CAPABILITY_PRIMARY_KINDS = {
    "formal_modeling_domain_capability": "symbolic-result-object-package",
    "formal_parser_asset_load_capability": "rule-and-rewrite-cache-package",
    "formal_rule_strategy_capability": "hybrid-symbolic-numeric-sample-package",
}

_FORMAL_SAMPLE_IDS = {
    "expression_tree_ir_teaching_sample": "teaching-shared-binomial",
    "lexer_parser_reproduction_sample": "parser-research-piecewise",
    "formal_modeling_domain_capability": "teaching-shared-binomial",
    "formal_parser_asset_load_capability": "parser-research-piecewise",
    "formal_rule_strategy_capability": "hybrid-symbolic-numeric-summation",
    "hybrid_symbolic_numeric_sample": "hybrid-symbolic-numeric-summation",
    "workspace_entry": "teaching-shared-binomial",
}

_FORMAL_WORKFLOW_IDS = {
    "formal_modeling_domain_capability": "expression-modeling-and-domain-boundary-confirmation",
    "formal_parser_asset_load_capability": "input-parsing-and-formula-asset-loading",
    "formal_rule_strategy_capability": "rule-selection-and-derivation-strategy-configuration",
}

_FORMAL_CAPABILITY_IDS = {
    "formal_modeling_domain_capability": "formal-modeling-domain-capability",
    "formal_parser_asset_load_capability": "formal-parser-asset-load-capability",
    "formal_rule_strategy_capability": "formal-rule-strategy-capability",
}

_FORMAL_ASSET_PACK_ASSET_NAMES = {
    "symbolic-result-object-package": "shared_binomial_result_object",
    "rule-and-rewrite-cache-package": "rewrite_cache_template",
    "hybrid-symbolic-numeric-sample-package": "hybrid_symbolic_numeric_sample",
}

_FORMAL_OBJECT_FIELD_BY_ID = {
    "expression-object": "expression_object",
    "node-tag-table": "node_tag_table",
    "shared-subexpression-index": "shared_subexpression_index",
    "ir-version-descriptor": "ir_version_descriptor",
}


def _hala_symbolic_repo_root() -> Path:
    return hala_resource_root(__file__).parent


def _hala_symbolic_asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-symbolic")


def _hala_symbolic_asset_path(name: str) -> Path:
    try:
        relative_path = _ASSET_FILES[name]
    except KeyError as exc:
        raise KeyError(f"unknown symbolic asset: {name}") from exc
    return _hala_symbolic_asset_dir() / relative_path


@lru_cache(maxsize=None)
def _hala_symbolic_asset_text(name: str) -> str:
    return _hala_symbolic_asset_path(name).read_text(encoding="utf-8")


@lru_cache(maxsize=None)
def _hala_symbolic_asset_json(name: str) -> Any:
    return json.loads(_hala_symbolic_asset_text(name))


def _hala_symbolic_plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_hala_symbolic_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_hala_symbolic_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _hala_symbolic_plain_value(item) for key, item in value.items()}
    return value


def _hala_symbolic_canonical(value: Any) -> str:
    return json.dumps(_hala_symbolic_plain_value(value), indent=2, sort_keys=True, ensure_ascii=True)


@lru_cache(maxsize=None)
def _hala_symbolic_foundation_module():
    return import_module("hala.symbolic._foundation")


@lru_cache(maxsize=None)
def _hala_symbolic_formal_asset_type(name: str) -> type:
    foundation = _hala_symbolic_foundation_module()
    try:
        class_name = _FORMAL_ASSET_CLASS_NAMES[name]
    except KeyError as exc:
        raise KeyError(f"unknown symbolic formal asset: {name}") from exc
    return getattr(foundation, class_name)


@lru_cache(maxsize=None)
def _hala_symbolic_type_hints(cls: type) -> Dict[str, Any]:
    foundation = _hala_symbolic_foundation_module()
    return get_type_hints(cls, vars(foundation), vars(foundation))


def _hala_symbolic_type_name(annotation: Any) -> str:
    if isinstance(annotation, type):
        return annotation.__name__
    return str(annotation)


def _hala_symbolic_enum_value(value: Any) -> Any:
    return getattr(value, "value", value)


def _hala_symbolic_formal_asset_pack_descriptor(pack: Any) -> tuple[Any, ...]:
    return (
        _hala_symbolic_enum_value(pack.pack_id),
        pack.display_name,
        pack.asset_path,
        tuple(pack.included_objects),
        tuple(pack.integration_targets),
        tuple(_hala_symbolic_enum_value(item) for item in pack.workflow_mask),
        _hala_symbolic_enum_value(pack.commitment),
        pack.schema_version,
        pack.version_tag,
    )


def _hala_symbolic_workflow_contract_descriptor(workflow: Any) -> tuple[Any, ...]:
    return (
        workflow.workflow_id,
        _hala_symbolic_enum_value(workflow.public_scope),
        workflow.upstream_dependency,
        workflow.downstream_consumer,
        workflow.benchmark_reference,
        _hala_symbolic_enum_value(workflow.public_commitment),
        tuple(_hala_symbolic_enum_value(item) for item in workflow.produced_assets),
    )


def _hala_symbolic_acceptance_sample_descriptor(sample: Any) -> tuple[Any, ...]:
    return (
        sample.sample_id,
        sample.scenario_name,
        sample.expression_text,
        tuple(_hala_symbolic_enum_value(item) for item in sample.required_workflows),
        sample.minimum_node_count,
        sample.minimum_shared_subexpression_count,
        sample.minimum_functionality_score,
        sample.minimum_stability_score,
        sample.minimum_performance_score,
        sample.expected_interpretation,
        sample.asset_path,
    )


def _hala_symbolic_template_asset_descriptor(template_asset: Any) -> tuple[Any, ...]:
    return (
        template_asset.asset_id,
        template_asset.display_name,
        template_asset.asset_path,
        template_asset.scenario_name,
        tuple(
            _hala_symbolic_enum_value(item)
            for item in template_asset.required_workflows
        ),
        _hala_symbolic_enum_value(template_asset.commitment),
    )


def _hala_symbolic_hardware_path_descriptor(hardware_path: Any) -> tuple[Any, ...]:
    return (
        _hala_symbolic_enum_value(hardware_path.path_id),
        hardware_path.scope_name,
        hardware_path.promotion_rule,
        hardware_path.promoted_to_mainline,
        tuple(_hala_symbolic_enum_value(item) for item in hardware_path.workflows),
    )


def _hala_symbolic_external_bridge_descriptor(external_bridge: Any) -> tuple[Any, ...]:
    return (
        external_bridge.bridge_id,
        external_bridge.upstream,
        external_bridge.scope,
        external_bridge.replacement_plan,
        external_bridge.exit_condition,
        _hala_symbolic_enum_value(external_bridge.commitment),
    )


def _hala_symbolic_capability_commitment_descriptor(
    commitment: Any,
) -> tuple[Any, ...]:
    return (
        commitment.capability_id,
        commitment.display_name,
        _hala_symbolic_enum_value(commitment.commitment),
        _hala_symbolic_enum_value(commitment.current_stage),
        _hala_symbolic_enum_value(commitment.review_stage),
        tuple(_hala_symbolic_enum_value(item) for item in commitment.required_workflows),
        tuple(commitment.frozen_objects),
        tuple(commitment.supporting_assets),
        tuple(commitment.integration_targets),
        tuple(commitment.user_roles),
        tuple(_hala_symbolic_enum_value(item) for item in commitment.delivery_categories),
        commitment.review_rule,
    )


def _hala_symbolic_stage_milestone_descriptor(stage_milestone: Any) -> tuple[Any, ...]:
    return (
        _hala_symbolic_enum_value(stage_milestone.stage),
        stage_milestone.focus,
        tuple(stage_milestone.exit_criteria),
        tuple(stage_milestone.blocked_by),
        tuple(stage_milestone.promotion_targets),
    )


def _hala_symbolic_validate_sequence_projection(
    name: str,
    field_name: str,
    loaded: Any,
    expected: Any,
    *,
    error_code: str,
) -> None:
    loaded_tuple = tuple(_hala_symbolic_enum_value(item) for item in loaded)
    expected_tuple = tuple(_hala_symbolic_enum_value(item) for item in expected)
    if loaded_tuple != expected_tuple:
        raise ValueError(
            f"{error_code}: {name} expected {field_name} {expected_tuple} but loaded "
            f"{loaded_tuple}"
        )


def _hala_symbolic_decode_formal_value(value: Any, annotation: Any) -> Any:
    if annotation is Any:
        return value

    origin = get_origin(annotation)

    if origin is Union:
        args = get_args(annotation)
        non_none = tuple(arg for arg in args if arg is not type(None))
        if len(non_none) + 1 == len(args) and value is None:
            return None
        last_error: Exception | None = None
        for option in non_none if len(non_none) + 1 == len(args) else args:
            try:
                return _hala_symbolic_decode_formal_value(value, option)
            except (KeyError, TypeError, ValueError) as exc:
                last_error = exc
        if last_error is not None:
            raise last_error
        return value

    if origin is tuple:
        if not isinstance(value, (list, tuple)):
            raise TypeError(
                f"expected tuple-compatible value for {_hala_symbolic_type_name(annotation)}"
            )
        args = get_args(annotation)
        if len(args) == 2 and args[1] is Ellipsis:
            return tuple(_hala_symbolic_decode_formal_value(item, args[0]) for item in value)
        if len(args) != len(value):
            raise ValueError(
                f"tuple arity mismatch for {_hala_symbolic_type_name(annotation)}: "
                f"expected {len(args)}, received {len(value)}"
            )
        return tuple(
            _hala_symbolic_decode_formal_value(item, item_type)
            for item, item_type in zip(value, args)
        )

    if origin is list:
        if not isinstance(value, list):
            raise TypeError(
                f"expected list-compatible value for {_hala_symbolic_type_name(annotation)}"
            )
        item_type = get_args(annotation)[0] if get_args(annotation) else Any
        return [_hala_symbolic_decode_formal_value(item, item_type) for item in value]

    if origin is dict or (isinstance(origin, type) and issubclass(origin, MappingABC)):
        if not isinstance(value, dict):
            raise TypeError(
                f"expected mapping-compatible value for {_hala_symbolic_type_name(annotation)}"
            )
        key_type, value_type = get_args(annotation) if get_args(annotation) else (Any, Any)
        return {
            _hala_symbolic_decode_formal_value(item_key, key_type): _hala_symbolic_decode_formal_value(
                item_value, value_type
            )
            for item_key, item_value in value.items()
        }

    if isinstance(annotation, type) and issubclass(annotation, Enum):
        return annotation(value)

    if annotation is bool:
        if not isinstance(value, bool):
            raise TypeError(f"expected bool, received {type(value).__name__}")
        return value

    if annotation is int:
        if isinstance(value, bool) or not isinstance(value, int):
            raise TypeError(f"expected int, received {type(value).__name__}")
        return value

    if annotation is float:
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            raise TypeError(f"expected float, received {type(value).__name__}")
        return float(value)

    if annotation is str:
        if not isinstance(value, str):
            raise TypeError(f"expected str, received {type(value).__name__}")
        return value

    if is_dataclass(annotation):
        if not isinstance(value, dict):
            raise TypeError(
                f"expected object payload for {_hala_symbolic_type_name(annotation)}"
            )
        hints = _hala_symbolic_type_hints(annotation)
        decoded: Dict[str, Any] = {}
        for field in fields(annotation):
            if field.name not in value:
                raise KeyError(
                    f"missing field '{field.name}' in {_hala_symbolic_type_name(annotation)}"
                )
            decoded[field.name] = _hala_symbolic_decode_formal_value(
                value[field.name],
                hints.get(field.name, field.type),
            )
        return annotation(**decoded)

    return value


def _hala_symbolic_validate_formal_asset(name: str, asset: Any) -> None:
    foundation = _hala_symbolic_foundation_module()
    expected_path = _ASSET_FILES[name]
    actual_path = getattr(asset, "asset_path", expected_path)
    if actual_path != expected_path:
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_PATH_MISMATCH: {name} expected "
            f"'{expected_path}' but loaded '{actual_path}'"
        )

    schema_version = getattr(asset, "schema_version", None)
    if schema_version is not None and schema_version != foundation.HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION:
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_SCHEMA_MISMATCH: {name} expected schema "
            f"{foundation.HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION} but loaded {schema_version}"
        )

    version_tag = getattr(asset, "version_tag", None)
    if version_tag is not None and version_tag != foundation.HALA_SYMBOLIC_OBJECT_VERSION_TAG:
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_VERSION_TAG_MISMATCH: {name} expected "
            f"'{foundation.HALA_SYMBOLIC_OBJECT_VERSION_TAG}' but loaded '{version_tag}'"
        )

    frozen_objects = getattr(asset, "frozen_objects", None)
    expected_frozen_objects = tuple(foundation.hala_symbolic_frozen_objects())
    if frozen_objects is not None and tuple(frozen_objects) != expected_frozen_objects:
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_FROZEN_OBJECT_MISMATCH: {name} expected "
            f"{expected_frozen_objects} but loaded {tuple(frozen_objects)}"
        )

    ir_version_descriptor = getattr(asset, "ir_version_descriptor", None)
    if (
        ir_version_descriptor is not None
        and ir_version_descriptor != foundation.hala_symbolic_ir_version_descriptor()
    ):
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_IR_DESCRIPTOR_MISMATCH: {name} does not match "
            "the frozen symbolic IR descriptor"
        )

    expression_object = getattr(asset, "expression_object", None)
    if expression_object is not None and expression_object.ir_version != foundation.HALA_SYMBOLIC_IR_VERSION:
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_IR_VERSION_MISMATCH: {name} expected IR "
            f"{foundation.HALA_SYMBOLIC_IR_VERSION} but loaded {expression_object.ir_version}"
        )

    expected_package_id = _FORMAL_PACKAGE_IDS.get(name)
    package_id = getattr(asset, "package_id", None)
    if expected_package_id is not None:
        loaded_package_id = getattr(package_id, "value", package_id)
        if loaded_package_id != expected_package_id:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PACKAGE_MISMATCH: {name} expected package "
                f"'{expected_package_id}' but loaded '{loaded_package_id}'"
            )

    expected_primary_kind = _FORMAL_CAPABILITY_PRIMARY_KINDS.get(name)
    primary_asset_kind = getattr(asset, "primary_asset_kind", None)
    if expected_primary_kind is not None:
        loaded_primary_kind = getattr(primary_asset_kind, "value", primary_asset_kind)
        if loaded_primary_kind != expected_primary_kind:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PRIMARY_KIND_MISMATCH: {name} expected "
                f"'{expected_primary_kind}' but loaded '{loaded_primary_kind}'"
            )

    primary_asset_pack = getattr(asset, "primary_asset_pack", None)
    if primary_asset_pack is not None:
        if primary_asset_pack.schema_version != foundation.HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PRIMARY_PACK_SCHEMA_MISMATCH: {name} expected "
                f"{foundation.HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION} but loaded "
                f"{primary_asset_pack.schema_version}"
            )
        if primary_asset_pack.version_tag != foundation.HALA_SYMBOLIC_OBJECT_VERSION_TAG:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PRIMARY_PACK_VERSION_TAG_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_OBJECT_VERSION_TAG}' but loaded "
                f"'{primary_asset_pack.version_tag}'"
            )
        if primary_asset_kind is not None and primary_asset_pack.pack_id != primary_asset_kind:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PRIMARY_PACK_KIND_MISMATCH: {name} expected "
                f"'{getattr(primary_asset_kind, 'value', primary_asset_kind)}' but loaded "
                f"'{getattr(primary_asset_pack.pack_id, 'value', primary_asset_pack.pack_id)}'"
            )

    expected_sample_id = _FORMAL_SAMPLE_IDS.get(name)
    sample = getattr(asset, "sample", None)
    if sample is not None and expected_sample_id is not None and sample.sample_id != expected_sample_id:
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_SAMPLE_MISMATCH: {name} expected sample "
            f"'{expected_sample_id}' but loaded '{sample.sample_id}'"
        )
    acceptance_sample = getattr(asset, "acceptance_sample", None)
    if (
        acceptance_sample is not None
        and expected_sample_id is not None
        and acceptance_sample.sample_id != expected_sample_id
    ):
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_SAMPLE_MISMATCH: {name} expected sample "
            f"'{expected_sample_id}' but loaded '{acceptance_sample.sample_id}'"
        )

    acceptance_sample_id = getattr(asset, "acceptance_sample_id", None)
    if (
        acceptance_sample_id is not None
        and expected_sample_id is not None
        and acceptance_sample_id != expected_sample_id
    ):
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_SAMPLE_MISMATCH: {name} expected sample "
            f"'{expected_sample_id}' but loaded '{acceptance_sample_id}'"
        )

    expected_workflow_id = _FORMAL_WORKFLOW_IDS.get(name)
    workflow_id = getattr(asset, "workflow_id", None)
    if expected_workflow_id is not None and workflow_id is not None:
        loaded_workflow_id = _hala_symbolic_enum_value(workflow_id)
        if loaded_workflow_id != expected_workflow_id:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKFLOW_ID_MISMATCH: {name} expected "
                f"'{expected_workflow_id}' but loaded '{loaded_workflow_id}'"
            )

    literal_semantic_probes = getattr(asset, "literal_semantic_probes", None)
    if literal_semantic_probes is not None and len(literal_semantic_probes) == 0:
        raise ValueError(
            f"HALA_SYMBOLIC_FORMAL_ASSET_PROBE_MISMATCH: {name} must ship literal semantic probes"
        )

    if name == "foundation_packet":
        if asset.packet != foundation.HALA_SYMBOLIC_FOUNDATION_PACKET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PACKET_MISMATCH: {name} expected packet "
                f"'{foundation.HALA_SYMBOLIC_FOUNDATION_PACKET}' but loaded '{asset.packet}'"
            )
        loaded_stage = _hala_symbolic_enum_value(asset.stage)
        if loaded_stage != foundation.SymbolicStage.FOUNDATION_FREEZE.value:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MISMATCH: {name} expected stage "
                f"'{foundation.SymbolicStage.FOUNDATION_FREEZE.value}' but loaded '{loaded_stage}'"
            )
        if asset.delivery_audit_asset != foundation.HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_DELIVERY_AUDIT_LINK_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET}' but loaded "
                f"'{asset.delivery_audit_asset}'"
            )
        _hala_symbolic_validate_sequence_projection(
            name,
            "frozen_objects",
            asset.frozen_objects,
            foundation.hala_symbolic_frozen_objects(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_FROZEN_OBJECTS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "public_capabilities",
            asset.public_capabilities,
            foundation.hala_symbolic_public_capabilities(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_PUBLIC_CAPABILITIES_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "internal_validation_capabilities",
            asset.internal_validation_capabilities,
            foundation.hala_symbolic_internal_validation_capabilities(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_INTERNAL_CAPABILITIES_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "runtime_alignment",
            asset.runtime_alignment,
            foundation._symbolic_runtime_alignment(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_RUNTIME_ALIGNMENT_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "integration_targets",
            asset.integration_targets,
            foundation._symbolic_integration_targets(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_INTEGRATION_TARGETS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "workspace_targets",
            asset.workspace_targets,
            foundation._symbolic_workspace_targets(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_TARGETS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "reference_profiles",
            asset.reference_profiles,
            foundation._symbolic_reference_profiles(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_REFERENCE_PROFILES_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "formal_objects",
            (item.object_id for item in asset.formal_objects),
            (item.object_id for item in foundation.hala_symbolic_formal_objects()),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_FORMAL_OBJECTS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "formal_asset_packs",
            (
                _hala_symbolic_formal_asset_pack_descriptor(item)
                for item in asset.formal_asset_packs
            ),
            (
                _hala_symbolic_formal_asset_pack_descriptor(item)
                for item in foundation.hala_symbolic_formal_asset_packs()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_FORMAL_ASSET_PACKS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "workflows",
            (
                _hala_symbolic_workflow_contract_descriptor(item)
                for item in asset.workflows
            ),
            (
                _hala_symbolic_workflow_contract_descriptor(item)
                for item in foundation.hala_symbolic_workflow_contracts()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_WORKFLOW_RECORDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "acceptance_samples",
            (
                _hala_symbolic_acceptance_sample_descriptor(item)
                for item in asset.acceptance_samples
            ),
            (
                _hala_symbolic_acceptance_sample_descriptor(item)
                for item in foundation.hala_symbolic_acceptance_samples()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_ACCEPTANCE_SAMPLE_RECORDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "template_assets",
            (
                _hala_symbolic_template_asset_descriptor(item)
                for item in asset.template_assets
            ),
            (
                _hala_symbolic_template_asset_descriptor(item)
                for item in foundation.hala_symbolic_template_assets()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_TEMPLATE_ASSET_RECORDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "hardware_paths",
            (
                _hala_symbolic_hardware_path_descriptor(item)
                for item in asset.hardware_paths
            ),
            (
                _hala_symbolic_hardware_path_descriptor(item)
                for item in foundation.hala_symbolic_hardware_paths()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_HARDWARE_PATH_RECORDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "external_bridges",
            (
                _hala_symbolic_external_bridge_descriptor(item)
                for item in asset.external_bridges
            ),
            (
                _hala_symbolic_external_bridge_descriptor(item)
                for item in foundation.hala_symbolic_external_bridges()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_EXTERNAL_BRIDGES_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "capability_commitments",
            (
                _hala_symbolic_capability_commitment_descriptor(item)
                for item in asset.capability_commitments
            ),
            (
                _hala_symbolic_capability_commitment_descriptor(item)
                for item in foundation.hala_symbolic_capability_commitments()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_COMMITMENT_RECORDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "stage_milestones",
            (
                _hala_symbolic_stage_milestone_descriptor(item)
                for item in asset.stage_milestones
            ),
            (
                _hala_symbolic_stage_milestone_descriptor(item)
                for item in foundation.hala_symbolic_stage_milestones()
            ),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MILESTONE_RECORDS_MISMATCH",
        )

    if name == "foundation_freeze_snapshot":
        if asset.packet != foundation.HALA_SYMBOLIC_FOUNDATION_PACKET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PACKET_MISMATCH: {name} expected packet "
                f"'{foundation.HALA_SYMBOLIC_FOUNDATION_PACKET}' but loaded '{asset.packet}'"
            )
        loaded_stage = _hala_symbolic_enum_value(asset.stage)
        if loaded_stage != foundation.SymbolicStage.FOUNDATION_FREEZE.value:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MISMATCH: {name} expected stage "
                f"'{foundation.SymbolicStage.FOUNDATION_FREEZE.value}' but loaded '{loaded_stage}'"
            )
        if asset.delivery_audit_asset != foundation.HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_DELIVERY_AUDIT_LINK_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET}' but loaded "
                f"'{asset.delivery_audit_asset}'"
            )
        evaluation_count = len(asset.evaluations)
        if asset.evaluation_count != evaluation_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_EVALUATION_COUNT_MISMATCH: {name} expected "
                f"{evaluation_count} evaluations but loaded {asset.evaluation_count}"
            )
        passed_count = sum(1 for item in asset.evaluations if item.passed)
        if asset.passed_evaluation_count != passed_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PASSED_EVALUATION_COUNT_MISMATCH: {name} expected "
                f"{passed_count} passed evaluations but loaded {asset.passed_evaluation_count}"
            )
        functionality_pass_count = sum(
            1 for item in asset.evaluations if item.acceptance_report.functionality_pass
        )
        if asset.functionality_pass_count != functionality_pass_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FUNCTIONALITY_COUNT_MISMATCH: {name} expected "
                f"{functionality_pass_count} functionality passes but loaded "
                f"{asset.functionality_pass_count}"
            )
        stability_pass_count = sum(
            1 for item in asset.evaluations if item.acceptance_report.stability_pass
        )
        if asset.stability_pass_count != stability_pass_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STABILITY_COUNT_MISMATCH: {name} expected "
                f"{stability_pass_count} stability passes but loaded {asset.stability_pass_count}"
            )
        performance_pass_count = sum(
            1 for item in asset.evaluations if item.acceptance_report.performance_pass
        )
        if asset.performance_pass_count != performance_pass_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_COUNT_MISMATCH: {name} expected "
                f"{performance_pass_count} performance passes but loaded "
                f"{asset.performance_pass_count}"
            )
        _hala_symbolic_validate_sequence_projection(
            name,
            "frozen_objects",
            asset.frozen_objects,
            foundation.hala_symbolic_frozen_objects(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_FROZEN_OBJECTS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "public_capabilities",
            asset.public_capabilities,
            foundation.hala_symbolic_public_capabilities(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_PUBLIC_CAPABILITIES_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "internal_validation_capabilities",
            asset.internal_validation_capabilities,
            foundation.hala_symbolic_internal_validation_capabilities(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_INTERNAL_CAPABILITIES_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "runtime_alignment",
            asset.runtime_alignment,
            foundation._symbolic_runtime_alignment(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_RUNTIME_ALIGNMENT_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "integration_targets",
            asset.integration_targets,
            foundation._symbolic_integration_targets(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_INTEGRATION_TARGETS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "reference_profiles",
            asset.reference_profiles,
            foundation._symbolic_reference_profiles(),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_REFERENCE_PROFILES_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "formal_object_ids",
            asset.formal_object_ids,
            (item.object_id for item in foundation.hala_symbolic_formal_objects()),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_FORMAL_OBJECT_IDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "formal_asset_pack_ids",
            asset.formal_asset_pack_ids,
            (item.pack_id for item in foundation.hala_symbolic_formal_asset_packs()),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_FORMAL_ASSET_PACK_IDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "workflow_ids",
            asset.workflow_ids,
            (item.workflow_id for item in foundation.hala_symbolic_workflow_contracts()),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_WORKFLOW_IDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "template_asset_ids",
            asset.template_asset_ids,
            (item.asset_id for item in foundation.hala_symbolic_template_assets()),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_TEMPLATE_ASSET_IDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "external_bridge_ids",
            asset.external_bridge_ids,
            (item.bridge_id for item in foundation.hala_symbolic_external_bridges()),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_EXTERNAL_BRIDGE_IDS_MISMATCH",
        )
        _hala_symbolic_validate_sequence_projection(
            name,
            "capability_commitment_ids",
            asset.capability_commitment_ids,
            (item.capability_id for item in foundation.hala_symbolic_capability_commitments()),
            error_code="HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_COMMITMENT_IDS_MISMATCH",
        )
        expected_snapshot = foundation.hala_symbolic_foundation_freeze_snapshot(frozen=True)
        if asset.foundation_ready != expected_snapshot.foundation_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FOUNDATION_READY_MISMATCH: {name} expected "
                f"foundation_ready={expected_snapshot.foundation_ready} but loaded "
                f"{asset.foundation_ready}"
            )
        if asset.surface_packet != expected_snapshot.surface_packet:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_SURFACE_PACKET_MISMATCH: {name} does not match "
                "the frozen surface packet baseline"
            )
        if asset.acceptance_gate != expected_snapshot.acceptance_gate:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_ACCEPTANCE_GATE_MISMATCH: {name} does not match "
                "the frozen acceptance gate baseline"
            )
        if asset.evaluations != expected_snapshot.evaluations:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_EVALUATIONS_BASELINE_MISMATCH: {name} does not "
                "match the frozen acceptance-evaluation baseline"
            )
        if asset.minimum_functionality_score != expected_snapshot.minimum_functionality_score:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_MIN_FUNCTIONALITY_MISMATCH: {name} expected "
                f"{expected_snapshot.minimum_functionality_score} but loaded "
                f"{asset.minimum_functionality_score}"
            )
        if asset.minimum_stability_score != expected_snapshot.minimum_stability_score:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_MIN_STABILITY_MISMATCH: {name} expected "
                f"{expected_snapshot.minimum_stability_score} but loaded "
                f"{asset.minimum_stability_score}"
            )
        if asset.minimum_performance_score != expected_snapshot.minimum_performance_score:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_MIN_PERFORMANCE_MISMATCH: {name} expected "
                f"{expected_snapshot.minimum_performance_score} but loaded "
                f"{asset.minimum_performance_score}"
            )
        if asset.stage_milestones != expected_snapshot.stage_milestones:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MILESTONES_MISMATCH: {name} does not "
                "match the frozen stage-milestone baseline"
            )
        if asset.diagnostics != expected_snapshot.diagnostics:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_DIAGNOSTICS_MISMATCH: {name} does not match "
                "the frozen diagnostics baseline"
            )

    if name == "foundation_delivery_audit":
        if asset.packet != foundation.HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_PACKET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PACKET_MISMATCH: {name} expected packet "
                f"'{foundation.HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_PACKET}' but loaded "
                f"'{asset.packet}'"
            )
        loaded_stage = _hala_symbolic_enum_value(asset.stage)
        if loaded_stage != foundation.SymbolicStage.FOUNDATION_FREEZE.value:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MISMATCH: {name} expected stage "
                f"'{foundation.SymbolicStage.FOUNDATION_FREEZE.value}' but loaded '{loaded_stage}'"
            )
        if asset.foundation_packet_asset != foundation.HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FOUNDATION_PACKET_LINK_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET}' but loaded "
                f"'{asset.foundation_packet_asset}'"
            )
        if asset.foundation_snapshot_asset != foundation.HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FOUNDATION_SNAPSHOT_LINK_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET}' but loaded "
                f"'{asset.foundation_snapshot_asset}'"
            )
        asset_count = len(asset.asset_digests)
        if asset.asset_count != asset_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_COUNT_MISMATCH: {name} expected "
                f"{asset_count} digests but loaded {asset.asset_count}"
            )
        drift_count = len(asset.checked_in_asset_drifts)
        if asset.checked_in_asset_drift_count != drift_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_DRIFT_COUNT_MISMATCH: {name} expected "
                f"{drift_count} checked-in drifts but loaded {asset.checked_in_asset_drift_count}"
            )
        if asset.checked_in_asset_match != (drift_count == 0):
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_DRIFT_STATUS_MISMATCH: {name} expected "
                f"checked_in_asset_match={drift_count == 0} but loaded "
                f"{asset.checked_in_asset_match}"
            )
        expected_categories = tuple(foundation._SYMBOLIC_REQUIRED_DELIVERY_CATEGORIES)
        if tuple(asset.required_delivery_categories) != expected_categories:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_REQUIRED_CATEGORY_MISMATCH: {name} expected "
                f"{expected_categories} but loaded {tuple(asset.required_delivery_categories)}"
            )
        covered_categories = tuple(asset.covered_delivery_categories)
        expected_missing = tuple(
            category for category in expected_categories if category not in covered_categories
        )
        if tuple(asset.missing_delivery_categories) != expected_missing:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_MISSING_CATEGORY_MISMATCH: {name} expected "
                f"{expected_missing} but loaded {tuple(asset.missing_delivery_categories)}"
            )
        if asset.audit_ready and (expected_missing or not asset.checked_in_asset_match):
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_READY_MISMATCH: {name} cannot be ready when "
                "required delivery categories are missing or checked-in assets drift"
            )
        expected_audit = foundation.hala_symbolic_foundation_delivery_audit(frozen=True)
        if tuple(asset.covered_delivery_categories) != expected_audit.covered_delivery_categories:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_COVERED_CATEGORIES_MISMATCH: {name} does "
                "not match the frozen delivery-category baseline"
            )
        if tuple(asset.missing_delivery_categories) != expected_audit.missing_delivery_categories:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_MISSING_CATEGORIES_MISMATCH: {name} does "
                "not match the frozen missing-category baseline"
            )
        if asset.asset_digests != expected_audit.asset_digests:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_DIGESTS_MISMATCH: {name} does not match "
                "the frozen asset-digest baseline"
            )
        if asset.checked_in_asset_drifts != expected_audit.checked_in_asset_drifts:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_DRIFTS_MISMATCH: {name} does not match "
                "the frozen checked-in-drift baseline"
            )
        if asset.capability_commitment_ids != expected_audit.capability_commitment_ids:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_CAPABILITIES_MISMATCH: {name} does not "
                "match the frozen capability-commitment baseline"
            )
        if asset.stage_ids != expected_audit.stage_ids:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_STAGE_IDS_MISMATCH: {name} does not "
                "match the frozen stage-id baseline"
            )
        if asset.diagnostics != expected_audit.diagnostics:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_AUDIT_DIAGNOSTICS_MISMATCH: {name} does not "
                "match the frozen diagnostics baseline"
            )

    if name == "expression_tree_ir_teaching_sample":
        if asset.result_object_asset != foundation.HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_RESULT_OBJECT_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET}' but loaded "
                f"'{asset.result_object_asset}'"
            )
        if asset.workspace_entry_asset != foundation.HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_ENTRY_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET}' but loaded "
                f"'{asset.workspace_entry_asset}'"
            )

    if name == "lexer_parser_reproduction_sample":
        if asset.rule_rewrite_cache_asset != foundation.HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_RULE_CACHE_MISMATCH: {name} expected "
                f"'{foundation.HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET}' but loaded "
                f"'{asset.rule_rewrite_cache_asset}'"
            )
        required_workflows = tuple(
            getattr(item, "value", item) for item in asset.required_workflows
        )
        if required_workflows != (foundation.SymbolicWorkflowKind.PARSE_ASSET_LOAD.value,):
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKFLOW_MISMATCH: {name} expected "
                f"'{foundation.SymbolicWorkflowKind.PARSE_ASSET_LOAD.value}' but loaded "
                f"{required_workflows}"
            )
        primary_pack_id = getattr(asset.primary_asset_pack.pack_id, "value", asset.primary_asset_pack.pack_id)
        if primary_pack_id != foundation.SymbolicAssetPackageKind.RULE_REWRITE_CACHE.value:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PRIMARY_PACK_MISMATCH: {name} expected "
                f"'{foundation.SymbolicAssetPackageKind.RULE_REWRITE_CACHE.value}' but loaded "
                f"'{primary_pack_id}'"
            )
        template_asset_ids = tuple(item.asset_id for item in asset.template_assets)
        if "lexer_parser_reproduction_sample" not in template_asset_ids:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_TEMPLATE_MISMATCH: {name} must reference "
                "'lexer_parser_reproduction_sample'"
            )

    if name == "workspace_entry":
        expected_sample_id = _FORMAL_SAMPLE_IDS[name]
        expected_sample = foundation.hala_symbolic_acceptance_sample_find(
            expected_sample_id
        )
        if expected_sample is None:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_SAMPLE_UNKNOWN: "
                f"{name} references unknown frozen sample '{expected_sample_id}'"
            )
        expected_workspace = foundation.hala_symbolic_workspace_entry(
            expected_sample.expression_text,
            foundation.SymbolicWorkflowKind.MODELING_DOMAIN,
            foundation.SymbolicAssetPackageKind.RESULT_OBJECT,
            sample_id=expected_sample_id,
            frozen=True,
        )

        if asset.acceptance_sample_id != expected_workspace.acceptance_sample_id:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_SAMPLE_MISMATCH: {name} expected "
                f"'{expected_workspace.acceptance_sample_id}' but loaded "
                f"'{asset.acceptance_sample_id}'"
            )

        workspace_object_error_codes = {
            "expression-object": "HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_EXPRESSION_OBJECT_MISMATCH",
            "node-tag-table": "HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_NODE_TAG_TABLE_MISMATCH",
            "shared-subexpression-index": (
                "HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_SHARED_SUBEXPR_MISMATCH"
            ),
            "ir-version-descriptor": (
                "HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_IR_DESCRIPTOR_MISMATCH"
            ),
        }
        for object_id, field_name in _FORMAL_OBJECT_FIELD_BY_ID.items():
            payload = getattr(asset, field_name)
            _hala_symbolic_validate_formal_object_payload(
                object_id,
                payload,
                asset_path=f"{expected_path}#{field_name}",
            )
            if payload != getattr(expected_workspace, field_name):
                raise ValueError(
                    f"{workspace_object_error_codes[object_id]}: {name} does not match "
                    f"the frozen workspace {object_id} baseline"
                )

        if asset.primary_asset_pack != expected_workspace.primary_asset_pack:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_PRIMARY_PACK_MISMATCH: {name} does "
                "not match the frozen workspace primary asset pack baseline"
            )
        if asset.workflow_contract != expected_workspace.workflow_contract:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_WORKFLOW_CONTRACT_MISMATCH: {name} "
                "does not match the frozen workspace workflow contract baseline"
            )
        if asset.acceptance_gate != expected_workspace.acceptance_gate:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_ACCEPTANCE_GATE_MISMATCH: {name} "
                "does not match the frozen workspace acceptance gate baseline"
            )
        if asset.acceptance_report != expected_workspace.acceptance_report:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_ACCEPTANCE_REPORT_MISMATCH: {name} "
                "does not match the frozen workspace acceptance report baseline"
            )
        if asset.status != expected_workspace.status:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_STATUS_MISMATCH: {name} expected "
                f"'{expected_workspace.status}' but loaded '{asset.status}'"
            )
        if asset.desktop_shell_entry != expected_workspace.desktop_shell_entry:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_DESKTOP_TARGET_MISMATCH: {name} expected "
                f"'{expected_workspace.desktop_shell_entry}' but loaded "
                f"'{asset.desktop_shell_entry}'"
            )
        if asset.scheduler_entry != expected_workspace.scheduler_entry:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_SCHEDULER_TARGET_MISMATCH: {name} expected "
                f"'{expected_workspace.scheduler_entry}' but loaded '{asset.scheduler_entry}'"
            )
        if asset.project_space_entry != expected_workspace.project_space_entry:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_PROJECT_TARGET_MISMATCH: {name} expected "
                f"'{expected_workspace.project_space_entry}' but loaded "
                f"'{asset.project_space_entry}'"
            )

        workspace_targets = tuple(asset.workspace_targets)
        if workspace_targets != expected_workspace.workspace_targets:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_TARGETS_MISMATCH: {name} expected "
                f"{expected_workspace.workspace_targets} but loaded {workspace_targets}"
            )
        if workspace_targets != (
            asset.desktop_shell_entry,
            asset.scheduler_entry,
            asset.project_space_entry,
        ):
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_TARGET_LINK_MISMATCH: {name} expected "
                "workspace_targets to match desktop/scheduler/project entries"
            )
        if asset.diagnostics != expected_workspace.diagnostics:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_WORKSPACE_DIAGNOSTICS_MISMATCH: {name} does "
                "not match the frozen workspace diagnostics baseline"
            )

    if name in _FORMAL_CAPABILITY_IDS:
        expected_capability = foundation.hala_symbolic_first_usable_capability_find(
            _FORMAL_CAPABILITY_IDS[name],
            frozen=True,
        )
        if expected_capability is None:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_UNKNOWN: "
                f"{name} references an unknown first-usable capability baseline"
            )

        expected_stage = foundation.SymbolicStage.FIRST_USABLE.value
        loaded_stage = _hala_symbolic_enum_value(asset.stage)
        if loaded_stage != expected_stage:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_STAGE_MISMATCH: {name} expected "
                f"stage '{expected_stage}' but loaded '{loaded_stage}'"
            )
        if asset.capability_id != expected_capability.capability_id:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_ID_MISMATCH: {name} expected "
                f"capability_id '{expected_capability.capability_id}' but loaded "
                f"'{asset.capability_id}'"
            )
        expected_workflow_id = _FORMAL_WORKFLOW_IDS[name]
        loaded_workflow_id = _hala_symbolic_enum_value(asset.workflow_id)
        if loaded_workflow_id != expected_workflow_id:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_WORKFLOW_MISMATCH: {name} expected "
                f"workflow_id '{expected_workflow_id}' but loaded '{loaded_workflow_id}'"
            )
        expected_primary_asset_kind = _FORMAL_CAPABILITY_PRIMARY_KINDS[name]
        loaded_primary_asset_kind = _hala_symbolic_enum_value(asset.primary_asset_kind)
        if loaded_primary_asset_kind != expected_primary_asset_kind:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_PRIMARY_ASSET_KIND_MISMATCH: "
                f"{name} expected primary_asset_kind '{expected_primary_asset_kind}' but "
                f"loaded '{loaded_primary_asset_kind}'"
            )
        if asset.asset_path != expected_path:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_PATH_MISMATCH: {name} expected "
                f"asset_path '{expected_path}' but loaded '{asset.asset_path}'"
            )
        if asset.acceptance_sample != expected_capability.acceptance_sample:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_ACCEPTANCE_SAMPLE_MISMATCH: "
                f"{name} does not match the frozen acceptance-sample baseline"
            )
        if asset.primary_asset_pack != expected_capability.primary_asset_pack:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_PRIMARY_PACK_MISMATCH: {name} "
                "does not match the frozen primary asset-pack baseline"
            )
        if asset.primary_asset_payload != expected_capability.primary_asset_payload:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_PRIMARY_PAYLOAD_MISMATCH: {name} "
                "does not match the frozen primary asset payload baseline"
            )
        if asset.workspace_entry != expected_capability.workspace_entry:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_WORKSPACE_MISMATCH: {name} does "
                "not match the frozen workspace-entry baseline"
            )
        if tuple(asset.reusable_asset_paths) != expected_capability.reusable_asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_REUSABLE_ASSETS_MISMATCH: "
                f"{name} does not match the frozen reusable-asset baseline"
            )
        if tuple(asset.supporting_asset_paths) != expected_capability.supporting_asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_SUPPORTING_ASSETS_MISMATCH: "
                f"{name} does not match the frozen supporting-asset baseline"
            )
        if asset.review_rule != expected_capability.review_rule:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_REVIEW_RULE_MISMATCH: {name} "
                "does not match the frozen review-rule baseline"
            )
        if asset.ready_for_public_reuse != expected_capability.ready_for_public_reuse:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_READY_STATE_MISMATCH: {name} "
                "does not match the frozen public-reuse readiness baseline"
            )
        if asset.diagnostics != expected_capability.diagnostics:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CAPABILITY_DIAGNOSTICS_MISMATCH: {name} "
                "does not match the frozen diagnostics baseline"
            )

    if name == "first_usable_packet":
        loaded_stage = _hala_symbolic_enum_value(asset.stage)
        expected_stage = foundation.SymbolicStage.FIRST_USABLE.value
        if asset.packet != foundation.HALA_SYMBOLIC_FIRST_USABLE_PACKET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PACKET_MISMATCH: {name} expected packet "
                f"'{foundation.HALA_SYMBOLIC_FIRST_USABLE_PACKET}' but loaded "
                f"'{asset.packet}'"
            )
        if loaded_stage != expected_stage:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MISMATCH: {name} expected stage "
                f"'{expected_stage}' but loaded '{loaded_stage}'"
            )
        capability_count = len(asset.capabilities)
        if asset.capability_count != capability_count:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_CAPABILITY_COUNT_MISMATCH: "
                f"{name} expected {capability_count} capabilities but loaded "
                f"{asset.capability_count}"
            )
        ready_capability_count = sum(
            1 for capability in asset.capabilities if capability.ready_for_public_reuse
        )
        if asset.ready_capability_count != ready_capability_count:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_READY_COUNT_MISMATCH: "
                f"{name} expected {ready_capability_count} ready capabilities but loaded "
                f"{asset.ready_capability_count}"
            )
        capability_ids = tuple(capability.capability_id for capability in asset.capabilities)
        if tuple(asset.capability_ids) != capability_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_CAPABILITY_IDS_MISMATCH: "
                f"{name} expected capability_ids {capability_ids} but loaded "
                f"{tuple(asset.capability_ids)}"
            )
        workflow_ids = tuple(capability.workflow_id for capability in asset.capabilities)
        if tuple(asset.workflow_ids) != workflow_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_WORKFLOW_IDS_MISMATCH: "
                f"{name} expected workflow_ids {workflow_ids} but loaded "
                f"{tuple(asset.workflow_ids)}"
            )
        expected_packet = foundation.hala_symbolic_first_usable_packet(frozen=True)
        if asset.foundation_ready != expected_packet.foundation_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_FOUNDATION_READY_MISMATCH: "
                f"{name} expected foundation_ready={expected_packet.foundation_ready} but "
                f"loaded {asset.foundation_ready}"
            )
        if asset.first_usable_ready != expected_packet.first_usable_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_READY_STATE_MISMATCH: {name} "
                "does not match the frozen first-usable readiness baseline"
            )
        if asset.surface_packet != expected_packet.surface_packet:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_SURFACE_PACKET_MISMATCH: {name} "
                "does not match the frozen surface-packet baseline"
            )
        if asset.capabilities != expected_packet.capabilities:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_CAPABILITIES_MISMATCH: {name} "
                "does not match the frozen capability baseline"
            )
        if tuple(asset.capability_ids) != expected_packet.capability_ids:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_CAPABILITY_ID_BASELINE_MISMATCH: "
                f"{name} does not match the frozen capability-id baseline"
            )
        if tuple(asset.workflow_ids) != expected_packet.workflow_ids:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_WORKFLOW_ID_BASELINE_MISMATCH: "
                f"{name} does not match the frozen workflow-id baseline"
            )
        if tuple(asset.supporting_asset_paths) != expected_packet.supporting_asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_SUPPORTING_ASSETS_MISMATCH: "
                f"{name} does not match the frozen supporting-asset baseline"
            )
        if asset.stage_milestone != expected_packet.stage_milestone:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_STAGE_MILESTONE_MISMATCH: "
                f"{name} does not match the frozen stage-milestone baseline"
            )
        if asset.diagnostics != expected_packet.diagnostics:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_FIRST_USABLE_DIAGNOSTICS_MISMATCH: {name} "
                "does not match the frozen diagnostics baseline"
            )

    if name == "cross_module_packet":
        loaded_stage = _hala_symbolic_enum_value(asset.stage)
        expected_stage = foundation.SymbolicStage.CROSS_MODULE.value
        if asset.packet != foundation.HALA_SYMBOLIC_CROSS_MODULE_PACKET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PACKET_MISMATCH: {name} expected packet "
                f"'{foundation.HALA_SYMBOLIC_CROSS_MODULE_PACKET}' but loaded "
                f"'{asset.packet}'"
            )
        if loaded_stage != expected_stage:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MISMATCH: {name} expected stage "
                f"'{expected_stage}' but loaded '{loaded_stage}'"
            )
        review_commitment_count = len(asset.review_commitments)
        if asset.review_commitment_count != review_commitment_count:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_REVIEW_COUNT_MISMATCH: "
                f"{name} expected {review_commitment_count} review commitments but loaded "
                f"{asset.review_commitment_count}"
            )
        review_commitment_ids = tuple(
            commitment.capability_id for commitment in asset.review_commitments
        )
        if tuple(asset.review_commitment_ids) != review_commitment_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_REVIEW_IDS_MISMATCH: "
                f"{name} expected review_commitment_ids {review_commitment_ids} but loaded "
                f"{tuple(asset.review_commitment_ids)}"
            )
        expected_packet = foundation.hala_symbolic_cross_module_packet(frozen=True)
        if asset.foundation_ready != expected_packet.foundation_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_FOUNDATION_READY_MISMATCH: "
                f"{name} expected foundation_ready={expected_packet.foundation_ready} but "
                f"loaded {asset.foundation_ready}"
            )
        if asset.first_usable_ready != expected_packet.first_usable_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_FIRST_USABLE_READY_MISMATCH: "
                f"{name} does not match the frozen first-usable readiness baseline"
            )
        if asset.workspace_routing_ready != expected_packet.workspace_routing_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_ROUTING_READY_MISMATCH: {name} "
                "does not match the frozen workspace-routing baseline"
            )
        if asset.project_space_asset_reuse_ready != expected_packet.project_space_asset_reuse_ready:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_PROJECT_SPACE_REUSE_MISMATCH: "
                f"{name} does not match the frozen project-space reuse baseline"
            )
        if asset.external_bridge_retirement_ready != expected_packet.external_bridge_retirement_ready:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_BRIDGE_RETIREMENT_MISMATCH: "
                f"{name} does not match the frozen external-bridge retirement baseline"
            )
        if asset.cross_module_ready != expected_packet.cross_module_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_READY_STATE_MISMATCH: {name} "
                "does not match the frozen cross-module readiness baseline"
            )
        if asset.surface_packet != expected_packet.surface_packet:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_SURFACE_PACKET_MISMATCH: {name} "
                "does not match the frozen surface-packet baseline"
            )
        if asset.workspace_entry != expected_packet.workspace_entry:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_WORKSPACE_MISMATCH: {name} "
                "does not match the frozen workspace-entry baseline"
            )
        if asset.review_commitments != expected_packet.review_commitments:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_REVIEW_BASELINE_MISMATCH: {name} "
                "does not match the frozen review-commitment baseline"
            )
        if tuple(asset.review_commitment_ids) != expected_packet.review_commitment_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_REVIEW_ID_BASELINE_MISMATCH: "
                f"{name} does not match the frozen review-commitment id baseline"
            )
        if tuple(asset.shared_integration_targets) != expected_packet.shared_integration_targets:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_INTEGRATION_TARGETS_MISMATCH: "
                f"{name} does not match the frozen integration-target baseline"
            )
        if tuple(asset.project_space_asset_paths) != expected_packet.project_space_asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_PROJECT_SPACE_ASSETS_MISMATCH: "
                f"{name} does not match the frozen project-space asset baseline"
            )
        if tuple(asset.active_external_bridge_ids) != expected_packet.active_external_bridge_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_ACTIVE_BRIDGES_MISMATCH: "
                f"{name} does not match the frozen active-bridge baseline"
            )
        if asset.stage_milestone != expected_packet.stage_milestone:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_STAGE_MILESTONE_MISMATCH: "
                f"{name} does not match the frozen stage-milestone baseline"
            )
        if tuple(asset.supporting_asset_paths) != expected_packet.supporting_asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_SUPPORTING_ASSETS_MISMATCH: "
                f"{name} does not match the frozen supporting-asset baseline"
            )
        if asset.diagnostics != expected_packet.diagnostics:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_CROSS_MODULE_DIAGNOSTICS_MISMATCH: {name} "
                "does not match the frozen diagnostics baseline"
            )

    if name == "performance_closure_packet":
        loaded_stage = _hala_symbolic_enum_value(asset.stage)
        expected_stage = foundation.SymbolicStage.PERFORMANCE_CLOSURE.value
        if asset.packet != foundation.HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PACKET_MISMATCH: {name} expected packet "
                f"'{foundation.HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET}' but loaded "
                f"'{asset.packet}'"
            )
        if loaded_stage != expected_stage:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_STAGE_MISMATCH: {name} expected stage "
                f"'{expected_stage}' but loaded '{loaded_stage}'"
            )
        review_commitment_count = len(asset.review_commitments)
        if asset.review_commitment_count != review_commitment_count:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_REVIEW_COUNT_MISMATCH: "
                f"{name} expected {review_commitment_count} review commitments but loaded "
                f"{asset.review_commitment_count}"
            )
        hardware_path_count = len(asset.hardware_paths)
        if asset.hardware_path_count != hardware_path_count:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_PATH_COUNT_MISMATCH: "
                f"{name} expected {hardware_path_count} hardware paths but loaded "
                f"{asset.hardware_path_count}"
            )
        expected_packet = foundation.hala_symbolic_performance_closure_packet(frozen=True)
        if asset.foundation_ready != expected_packet.foundation_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_FOUNDATION_READY_MISMATCH: "
                f"{name} expected foundation_ready={expected_packet.foundation_ready} but "
                f"loaded {asset.foundation_ready}"
            )
        if asset.first_usable_ready != expected_packet.first_usable_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_FIRST_USABLE_READY_MISMATCH: "
                f"{name} does not match the frozen first-usable readiness baseline"
            )
        if asset.cross_module_ready != expected_packet.cross_module_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_CROSS_MODULE_READY_MISMATCH: "
                f"{name} does not match the frozen cross-module readiness baseline"
            )
        if asset.review_ready != expected_packet.review_ready:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_REVIEW_READY_MISMATCH: {name} "
                "does not match the frozen review-ready baseline"
            )
        if asset.performance_closure_ready != expected_packet.performance_closure_ready:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_READY_STATE_MISMATCH: "
                f"{name} does not match the frozen performance-closure readiness baseline"
            )
        if asset.surface_packet != expected_packet.surface_packet:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_SURFACE_PACKET_MISMATCH: {name} "
                "does not match the frozen surface-packet baseline"
            )
        if asset.review_commitments != expected_packet.review_commitments:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_REVIEW_BASELINE_MISMATCH: {name} "
                "does not match the frozen review-commitment baseline"
            )
        if tuple(asset.review_commitment_ids) != expected_packet.review_commitment_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_REVIEW_ID_BASELINE_MISMATCH: "
                f"{name} does not match the frozen review-commitment id baseline"
            )
        if asset.hardware_paths != expected_packet.hardware_paths:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_PATH_BASELINE_MISMATCH: {name} "
                "does not match the frozen hardware-path baseline"
            )
        if tuple(asset.evaluation_ready_path_ids) != expected_packet.evaluation_ready_path_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_EVALUATION_READY_MISMATCH: "
                f"{name} does not match the frozen evaluation-ready baseline"
            )
        if tuple(asset.gain_evidence_path_ids) != expected_packet.gain_evidence_path_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_GAIN_EVIDENCE_MISMATCH: "
                f"{name} does not match the frozen gain-evidence baseline"
            )
        if tuple(asset.promotion_ready_path_ids) != expected_packet.promotion_ready_path_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_PROMOTION_READY_MISMATCH: "
                f"{name} does not match the frozen promotion-ready baseline"
            )
        if tuple(asset.promoted_path_ids) != expected_packet.promoted_path_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_PROMOTED_PATHS_MISMATCH: "
                f"{name} does not match the frozen promoted-path baseline"
            )
        if tuple(asset.deferred_path_ids) != expected_packet.deferred_path_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_DEFERRED_PATHS_MISMATCH: "
                f"{name} does not match the frozen deferred-path baseline"
            )
        if tuple(asset.workflow_ids) != expected_packet.workflow_ids:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_WORKFLOW_IDS_MISMATCH: {name} "
                "does not match the frozen workflow-id baseline"
            )
        if asset.long_regression_window != expected_packet.long_regression_window:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_REGRESSION_WINDOW_MISMATCH: "
                f"{name} does not match the frozen long-regression-window baseline"
            )
        if asset.regression_window_green != expected_packet.regression_window_green:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_REGRESSION_STATE_MISMATCH: "
                f"{name} does not match the frozen regression-state baseline"
            )
        if asset.user_visible_gain_evidence != expected_packet.user_visible_gain_evidence:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_USER_GAIN_MISMATCH: "
                f"{name} does not match the frozen user-visible-gain baseline"
            )
        if asset.performance_profile_asset != expected_packet.performance_profile_asset:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_PROFILE_ASSET_MISMATCH: "
                f"{name} does not match the frozen hardware-profile baseline"
            )
        if asset.stage_milestone != expected_packet.stage_milestone:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_STAGE_MILESTONE_MISMATCH: "
                f"{name} does not match the frozen stage-milestone baseline"
            )
        if tuple(asset.supporting_asset_paths) != expected_packet.supporting_asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_SUPPORTING_ASSETS_MISMATCH: "
                f"{name} does not match the frozen supporting-asset baseline"
            )
        if asset.diagnostics != expected_packet.diagnostics:
            raise ValueError(
                f"HALA_SYMBOLIC_FORMAL_ASSET_PERFORMANCE_DIAGNOSTICS_MISMATCH: {name} "
                "does not match the frozen diagnostics baseline"
            )


def hala_symbolic_asset_names() -> tuple[str, ...]:
    return tuple(_ASSET_FILES.keys())


def hala_symbolic_asset(name: str) -> Any:
    return copy.deepcopy(_hala_symbolic_asset_json(name))


def hala_symbolic_formal_asset_names() -> tuple[str, ...]:
    return tuple(_FORMAL_ASSET_CLASS_NAMES.keys())


def hala_symbolic_formal_asset(name: str) -> Any:
    payload = hala_symbolic_asset(name)
    decoded = _hala_symbolic_decode_formal_value(payload, _hala_symbolic_formal_asset_type(name))
    _hala_symbolic_validate_formal_asset(name, decoded)
    return decoded


def hala_symbolic_formal_foundation_packet() -> SymbolicFoundationPacket:
    return hala_symbolic_formal_asset("foundation_packet")


def hala_symbolic_formal_foundation_freeze_snapshot() -> SymbolicFoundationFreezeSnapshot:
    return hala_symbolic_formal_asset("foundation_freeze_snapshot")


def hala_symbolic_formal_foundation_delivery_audit() -> SymbolicFoundationDeliveryAudit:
    return hala_symbolic_formal_asset("foundation_delivery_audit")


def hala_symbolic_formal_first_usable_packet() -> SymbolicFirstUsablePacket:
    return hala_symbolic_formal_asset("first_usable_packet")


def hala_symbolic_formal_cross_module_packet() -> SymbolicCrossModulePacket:
    return hala_symbolic_formal_asset("cross_module_packet")


def hala_symbolic_formal_performance_closure_packet() -> SymbolicPerformanceClosurePacket:
    return hala_symbolic_formal_asset("performance_closure_packet")


def hala_symbolic_formal_hardware_promotion_evaluation() -> SymbolicHardwarePromotionEvaluation:
    return hala_symbolic_formal_asset("hardware_promotion_evaluation")


def hala_symbolic_formal_workspace_entry() -> SymbolicWorkspaceEntry:
    return hala_symbolic_formal_asset("workspace_entry")


def hala_symbolic_formal_shared_binomial_result_object() -> SymbolicResultObjectPackage:
    return hala_symbolic_formal_asset("shared_binomial_result_object")


def hala_symbolic_formal_rewrite_cache_template() -> SymbolicRuleRewriteCachePackage:
    return hala_symbolic_formal_asset("rewrite_cache_template")


def hala_symbolic_formal_hybrid_symbolic_numeric_sample() -> SymbolicHybridSamplePackage:
    return hala_symbolic_formal_asset("hybrid_symbolic_numeric_sample")


def hala_symbolic_formal_modeling_domain_capability() -> SymbolicFirstUsableWorkflowCapability:
    return hala_symbolic_formal_asset("formal_modeling_domain_capability")


def hala_symbolic_formal_parser_asset_load_capability() -> SymbolicFirstUsableWorkflowCapability:
    return hala_symbolic_formal_asset("formal_parser_asset_load_capability")


def hala_symbolic_formal_rule_strategy_capability() -> SymbolicFirstUsableWorkflowCapability:
    return hala_symbolic_formal_asset("formal_rule_strategy_capability")


def hala_symbolic_expression_tree_ir_teaching_sample() -> SymbolicTeachingSampleAsset:
    return hala_symbolic_formal_asset("expression_tree_ir_teaching_sample")


def hala_symbolic_lexer_parser_reproduction_sample() -> SymbolicResearchSampleAsset:
    return hala_symbolic_formal_asset("lexer_parser_reproduction_sample")


def hala_symbolic_formal_expression_tree_ir_teaching_sample() -> SymbolicTeachingSampleAsset:
    return hala_symbolic_formal_asset("expression_tree_ir_teaching_sample")


def hala_symbolic_formal_lexer_parser_reproduction_sample() -> SymbolicResearchSampleAsset:
    return hala_symbolic_formal_asset("lexer_parser_reproduction_sample")


def _hala_symbolic_expected_foundation_asset_names() -> tuple[str, ...]:
    foundation = _hala_symbolic_foundation_module()
    expected_audit = foundation.hala_symbolic_foundation_delivery_audit(frozen=True)
    asset_names = []

    for digest in expected_audit.asset_digests:
        try:
            asset_name = _ASSET_NAME_BY_PATH[digest.asset_path]
        except KeyError as exc:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_FOUNDATION_ASSET_PATH_UNKNOWN: "
                f"delivery audit referenced unknown asset path '{digest.asset_path}'"
            ) from exc
        asset_names.append(asset_name)

    asset_names_tuple = tuple(asset_names)
    if len(asset_names_tuple) != len(set(asset_names_tuple)):
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_FOUNDATION_ASSET_DUPLICATE: "
            f"duplicate foundation asset names detected {asset_names_tuple}"
        )
    return asset_names_tuple


def hala_symbolic_formal_foundation_asset_names() -> tuple[str, ...]:
    return _hala_symbolic_expected_foundation_asset_names() + (
        "foundation_delivery_audit",
    )


def _hala_symbolic_formal_foundation_asset_name(
    asset_name: str,
    *,
    asset_locator: str | None = None,
) -> str:
    if asset_name not in hala_symbolic_formal_foundation_asset_names():
        if asset_locator is not None:
            raise KeyError(f"unknown symbolic formal foundation asset path: {asset_locator}")
        raise KeyError(f"unknown symbolic formal foundation asset: {asset_name}")
    return asset_name


def hala_symbolic_formal_foundation_asset_paths() -> tuple[str, ...]:
    return tuple(_ASSET_FILES[name] for name in hala_symbolic_formal_foundation_asset_names())


def hala_symbolic_formal_foundation_asset(name: str) -> Any:
    asset_name = _hala_symbolic_formal_foundation_asset_name(name)
    return hala_symbolic_formal_asset(asset_name)


def hala_symbolic_formal_foundation_asset_path(name: str) -> str:
    asset_name = _hala_symbolic_formal_foundation_asset_name(name)
    return hala_symbolic_asset_path(asset_name)


def hala_symbolic_formal_foundation_assets() -> Dict[str, Any]:
    foundation = _hala_symbolic_foundation_module()
    asset_names = _hala_symbolic_expected_foundation_asset_names()
    assets = {name: hala_symbolic_formal_asset(name) for name in asset_names}
    assets["foundation_delivery_audit"] = hala_symbolic_formal_foundation_delivery_audit()
    if assets["foundation_delivery_audit"].asset_count != len(asset_names):
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_FOUNDATION_ASSET_COUNT_MISMATCH: foundation delivery "
            f"audit expected {assets['foundation_delivery_audit'].asset_count} audited "
            f"assets but resolved {len(asset_names)}"
        )
    return assets


def hala_symbolic_validate_formal_foundation_assets(
    *,
    require_audit_ready: bool = True,
) -> Dict[str, Any]:
    assets = hala_symbolic_formal_foundation_assets()
    audit = assets["foundation_delivery_audit"]

    if not audit.checked_in_asset_match:
        drift_paths = tuple(item.asset_path for item in audit.checked_in_asset_drifts)
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_FOUNDATION_ASSET_DRIFT: checked-in foundation assets "
            f"drifted from the formal delivery audit for {drift_paths}"
        )

    if require_audit_ready and not audit.audit_ready:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_FOUNDATION_AUDIT_NOT_READY: checked-in foundation "
            "assets loaded, but the foundation delivery audit is not ready"
        )

    validated_asset_names = tuple(assets.keys())
    expected_asset_names = hala_symbolic_formal_foundation_asset_names()
    if validated_asset_names != expected_asset_names:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_FOUNDATION_ASSET_SET_MISMATCH: expected "
            f"{expected_asset_names} but loaded {validated_asset_names}"
        )

    hala_symbolic_validate_formal_object_carriers()
    hala_symbolic_validate_formal_asset_packs()
    return assets


def hala_symbolic_formal_assets() -> Dict[str, Any]:
    return {name: hala_symbolic_formal_asset(name) for name in hala_symbolic_formal_asset_names()}


def hala_symbolic_formal_asset_documents() -> Dict[str, Any]:
    return {
        _ASSET_FILES[name]: _hala_symbolic_plain_value(payload)
        for name, payload in hala_symbolic_formal_assets().items()
    }


def hala_symbolic_formal_asset_document(asset_path: str) -> Any | None:
    path = str(asset_path).strip()
    if not path:
        return None
    document = hala_symbolic_formal_asset_documents().get(path)
    return None if document is None else _hala_symbolic_plain_value(document)


def hala_symbolic_formal_asset_document_read(
    asset_path: str,
    root: str | Path | None = None,
) -> str:
    return _hala_symbolic_formal_asset_document_read(
        asset_path,
        known_documents=hala_symbolic_formal_asset_documents(),
        error_label="formal asset",
        root=root,
    )


def _hala_symbolic_split_asset_locator(asset_locator: str) -> tuple[str, tuple[str, ...]]:
    if not isinstance(asset_locator, str):
        raise TypeError(
            "symbolic asset locator must be a string "
            f"(received {type(asset_locator).__name__})"
        )
    if not asset_locator:
        raise ValueError("symbolic asset locator must not be empty")

    base_path, has_fragment, fragment = asset_locator.partition("#")
    if not base_path:
        raise ValueError(f"symbolic asset locator '{asset_locator}' is missing an asset path")
    if not has_fragment:
        return base_path, ()
    if not fragment:
        raise ValueError(f"symbolic asset locator '{asset_locator}' has an empty fragment")

    fragment_parts = tuple(part for part in fragment.split(".") if part)
    if not fragment_parts:
        raise ValueError(f"symbolic asset locator '{asset_locator}' has an invalid fragment")
    return base_path, fragment_parts


def _hala_symbolic_asset_name_from_locator(asset_locator: str) -> str:
    asset_path, _ = _hala_symbolic_split_asset_locator(asset_locator)
    try:
        return _ASSET_NAME_BY_PATH[asset_path]
    except KeyError as exc:
        raise KeyError(f"unknown symbolic asset path: {asset_path}") from exc


def _hala_symbolic_resolve_asset_fragment(
    value: Any,
    fragment_parts: tuple[str, ...],
    *,
    asset_locator: str,
) -> Any:
    current = value

    for fragment in fragment_parts:
        if is_dataclass(current):
            if not hasattr(current, fragment):
                raise KeyError(
                    f"symbolic asset locator '{asset_locator}' does not expose dataclass "
                    f"field '{fragment}'"
                )
            current = getattr(current, fragment)
            continue

        if isinstance(current, MappingABC):
            if fragment not in current:
                raise KeyError(
                    f"symbolic asset locator '{asset_locator}' does not contain mapping "
                    f"key '{fragment}'"
                )
            current = current[fragment]
            continue

        if isinstance(current, (list, tuple)):
            if not fragment.isdigit():
                raise KeyError(
                    f"symbolic asset locator '{asset_locator}' requires a numeric index "
                    f"at fragment '{fragment}'"
                )
            index = int(fragment)
            try:
                current = current[index]
            except IndexError as exc:
                raise KeyError(
                    f"symbolic asset locator '{asset_locator}' index {index} is out of range"
                ) from exc
            continue

        if not hasattr(current, fragment):
            raise KeyError(
                f"symbolic asset locator '{asset_locator}' cannot resolve fragment "
                f"'{fragment}' from {type(current).__name__}"
            )
        current = getattr(current, fragment)

    return copy.deepcopy(current)


def hala_symbolic_asset_text(name: str) -> str:
    return _hala_symbolic_asset_text(name)


def hala_symbolic_asset_path(name: str) -> str:
    return str(_hala_symbolic_asset_path(name))


def hala_symbolic_asset_name_from_path(asset_path: str) -> str:
    return _hala_symbolic_asset_name_from_locator(asset_path)


def hala_symbolic_asset_from_path(asset_path: str) -> Any:
    asset_name = _hala_symbolic_asset_name_from_locator(asset_path)
    _, fragment_parts = _hala_symbolic_split_asset_locator(asset_path)
    return _hala_symbolic_resolve_asset_fragment(
        hala_symbolic_asset(asset_name),
        fragment_parts,
        asset_locator=asset_path,
    )


def hala_symbolic_formal_asset_from_path(asset_path: str) -> Any:
    asset_name = _hala_symbolic_asset_name_from_locator(asset_path)
    _, fragment_parts = _hala_symbolic_split_asset_locator(asset_path)
    return _hala_symbolic_resolve_asset_fragment(
        hala_symbolic_formal_asset(asset_name),
        fragment_parts,
        asset_locator=asset_path,
    )


def hala_symbolic_formal_foundation_asset_name_from_path(asset_path: str) -> str:
    asset_name = _hala_symbolic_asset_name_from_locator(asset_path)
    return _hala_symbolic_formal_foundation_asset_name(
        asset_name,
        asset_locator=asset_path,
    )


def hala_symbolic_formal_foundation_asset_from_path(asset_path: str) -> Any:
    hala_symbolic_formal_foundation_asset_name_from_path(asset_path)
    return hala_symbolic_formal_asset_from_path(asset_path)


def hala_symbolic_formal_foundation_asset_ledger(
) -> tuple[SymbolicFormalFoundationAssetLedgerEntry, ...]:
    foundation = _hala_symbolic_foundation_module()
    assets = hala_symbolic_validate_formal_foundation_assets(require_audit_ready=False)
    ledger = []
    asset_names = set()
    asset_paths = set()

    for asset_name in hala_symbolic_formal_foundation_asset_names():
        asset_path = _ASSET_FILES[asset_name]
        if asset_name in asset_names:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_FOUNDATION_ASSET_DUPLICATE: duplicate frozen "
                f"foundation asset '{asset_name}'"
            )
        if asset_path in asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_FOUNDATION_ASSET_PATH_DUPLICATE: duplicate frozen "
                f"foundation asset path '{asset_path}'"
            )

        ledger.append(
            foundation.SymbolicFormalFoundationAssetLedgerEntry(
                asset_name=asset_name,
                asset_path=asset_path,
                payload=assets[asset_name],
            )
        )
        asset_names.add(asset_name)
        asset_paths.add(asset_path)

    return tuple(ledger)


def hala_symbolic_formal_foundation_asset_ledger_find(
    asset_name: str,
) -> SymbolicFormalFoundationAssetLedgerEntry | None:
    for entry in hala_symbolic_formal_foundation_asset_ledger():
        if entry.asset_name == asset_name:
            return entry
    return None


def hala_symbolic_formal_foundation_asset_documents() -> Dict[str, Any]:
    return {
        entry.asset_path: _hala_symbolic_plain_value(entry.payload)
        for entry in hala_symbolic_formal_foundation_asset_ledger()
    }


def hala_symbolic_formal_foundation_asset_document(asset_path: str) -> Any | None:
    path = str(asset_path).strip()
    if not path:
        return None
    document = hala_symbolic_formal_foundation_asset_documents().get(path)
    return None if document is None else _hala_symbolic_plain_value(document)


def hala_symbolic_formal_foundation_asset_document_read(
    asset_path: str,
    root: str | Path | None = None,
) -> str:
    return _hala_symbolic_formal_asset_document_read(
        asset_path,
        known_documents=hala_symbolic_formal_foundation_asset_documents(),
        error_label="formal foundation asset",
        root=root,
    )


def _hala_symbolic_formal_asset_document_read(
    asset_locator: str,
    *,
    known_documents: Mapping[str, Any],
    error_label: str,
    root: str | Path | None = None,
) -> str:
    locator = str(asset_locator).strip()
    if not locator or locator not in known_documents:
        raise KeyError(f"unknown symbolic {error_label} document: {asset_locator}")
    root_path = Path(root) if root is not None else _hala_symbolic_asset_dir()
    asset_path, fragment_parts = _hala_symbolic_split_asset_locator(locator)
    payload = (root_path / asset_path).read_text(encoding="utf-8")
    if not fragment_parts:
        return payload
    return _hala_symbolic_canonical(
        _hala_symbolic_resolve_asset_fragment(
            json.loads(payload),
            fragment_parts,
            asset_locator=locator,
        )
    )


def _hala_symbolic_formal_object_descriptor(object_id: str) -> Any:
    foundation = _hala_symbolic_foundation_module()
    formal_object = foundation.hala_symbolic_formal_object_find(object_id)
    if formal_object is None:
        raise KeyError(f"unknown symbolic formal object: {object_id}")
    return formal_object


def _hala_symbolic_load_validated_formal_object_payload(formal_object: Any) -> Any:
    payload = hala_symbolic_formal_asset_from_path(formal_object.asset_path)
    _hala_symbolic_validate_formal_object_payload(
        formal_object.object_id,
        payload,
        asset_path=formal_object.asset_path,
    )
    return payload


def _hala_symbolic_formal_asset_pack_lookup(pack_id: Any) -> Any:
    foundation = _hala_symbolic_foundation_module()
    formal_asset_pack = foundation.hala_symbolic_formal_asset_pack_find(pack_id)
    if formal_asset_pack is None:
        raise KeyError(f"unknown symbolic formal asset pack: {pack_id}")
    return formal_asset_pack


def _hala_symbolic_load_validated_formal_asset_pack_payload(formal_asset_pack: Any) -> Any:
    payload = hala_symbolic_formal_asset_from_path(formal_asset_pack.asset_path)
    _hala_symbolic_validate_formal_asset_pack_payload(formal_asset_pack, payload)
    return payload


def hala_symbolic_formal_object_payload(object_id: str) -> Any:
    formal_object = _hala_symbolic_formal_object_descriptor(object_id)
    return _hala_symbolic_load_validated_formal_object_payload(formal_object)


def hala_symbolic_formal_object_ledger() -> tuple[SymbolicFormalObjectLedgerEntry, ...]:
    foundation = _hala_symbolic_foundation_module()
    ledger = []
    asset_paths = set()
    object_ids = set()

    for formal_object in foundation.hala_symbolic_formal_objects():
        if formal_object.object_id in object_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_DUPLICATE: duplicate frozen object id "
                f"'{formal_object.object_id}'"
            )
        if formal_object.asset_path in asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_ASSET_DUPLICATE: duplicate frozen object "
                f"asset path '{formal_object.asset_path}'"
            )

        ledger.append(
            foundation.SymbolicFormalObjectLedgerEntry(
                formal_object=formal_object,
                payload=_hala_symbolic_load_validated_formal_object_payload(formal_object),
            )
        )
        object_ids.add(formal_object.object_id)
        asset_paths.add(formal_object.asset_path)

    return tuple(ledger)


def hala_symbolic_formal_object_ledger_find(
    object_id: str,
) -> SymbolicFormalObjectLedgerEntry | None:
    for entry in hala_symbolic_formal_object_ledger():
        if entry.formal_object.object_id == object_id:
            return entry
    return None


def hala_symbolic_formal_object_documents() -> Dict[str, Any]:
    return {
        entry.formal_object.asset_path: _hala_symbolic_plain_value(entry.payload)
        for entry in hala_symbolic_formal_object_ledger()
    }


def hala_symbolic_formal_object_document(asset_path: str) -> Any | None:
    path = str(asset_path).strip()
    if not path:
        return None
    document = hala_symbolic_formal_object_documents().get(path)
    return None if document is None else _hala_symbolic_plain_value(document)


def hala_symbolic_formal_object_document_read(
    asset_path: str,
    root: str | Path | None = None,
) -> str:
    return _hala_symbolic_formal_asset_document_read(
        asset_path,
        known_documents=hala_symbolic_formal_object_documents(),
        error_label="formal object",
        root=root,
    )


def hala_symbolic_formal_object_carriers() -> Dict[str, Any]:
    return hala_symbolic_validate_formal_object_carriers()


def hala_symbolic_formal_asset_pack_payload(pack_id: Any) -> Any:
    formal_asset_pack = _hala_symbolic_formal_asset_pack_lookup(pack_id)
    return _hala_symbolic_load_validated_formal_asset_pack_payload(formal_asset_pack)


def hala_symbolic_formal_asset_pack_ledger() -> tuple[SymbolicFormalAssetPackLedgerEntry, ...]:
    foundation = _hala_symbolic_foundation_module()
    ledger = []
    asset_paths = set()
    known_object_ids = {item.object_id for item in foundation.hala_symbolic_formal_objects()}
    pack_ids = set()

    for pack in foundation.hala_symbolic_formal_asset_packs():
        pack_id = pack.pack_id.value if isinstance(pack.pack_id, Enum) else str(pack.pack_id)
        if pack_id in pack_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_DUPLICATE: duplicate frozen asset pack "
                f"id '{pack_id}'"
            )
        if pack.asset_path in asset_paths:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_ASSET_DUPLICATE: duplicate frozen asset "
                f"pack path '{pack.asset_path}'"
            )
        if not pack.workflow_mask:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_WORKFLOW_EMPTY: frozen asset pack "
                f"'{pack_id}' must advertise at least one workflow"
            )
        if not pack.included_objects:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_OBJECTS_EMPTY: frozen asset pack "
                f"'{pack_id}' must include at least one formal object"
            )
        if len(pack.included_objects) != len(set(pack.included_objects)):
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_OBJECT_DUPLICATE: frozen asset pack "
                f"'{pack_id}' repeats one or more included objects"
            )

        unknown_object_ids = tuple(
            object_id for object_id in pack.included_objects if object_id not in known_object_ids
        )
        if unknown_object_ids:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_OBJECT_UNKNOWN: frozen asset pack "
                f"'{pack_id}' references unknown formal objects {unknown_object_ids}"
            )

        expected_asset_name = _FORMAL_ASSET_PACK_ASSET_NAMES.get(pack_id)
        if expected_asset_name is None:
            raise KeyError(f"unknown symbolic formal asset pack: {pack_id}")
        if pack.asset_path != _ASSET_FILES[expected_asset_name]:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_PATH_UNEXPECTED: frozen asset pack "
                f"'{pack_id}' expected asset path '{_ASSET_FILES[expected_asset_name]}' "
                f"but advertises '{pack.asset_path}'"
            )

        ledger.append(
            foundation.SymbolicFormalAssetPackLedgerEntry(
                formal_asset_pack=pack,
                payload=_hala_symbolic_load_validated_formal_asset_pack_payload(pack),
            )
        )
        pack_ids.add(pack_id)
        asset_paths.add(pack.asset_path)

    return tuple(ledger)


def hala_symbolic_formal_asset_pack_ledger_find(
    pack_id: SymbolicAssetPackageKind | str,
) -> SymbolicFormalAssetPackLedgerEntry | None:
    expected_pack_id = _hala_symbolic_enum_value(pack_id)
    for entry in hala_symbolic_formal_asset_pack_ledger():
        if _hala_symbolic_enum_value(entry.formal_asset_pack.pack_id) == expected_pack_id:
            return entry
    return None


def hala_symbolic_formal_asset_pack_documents() -> Dict[str, Any]:
    return {
        entry.formal_asset_pack.asset_path: _hala_symbolic_plain_value(entry.payload)
        for entry in hala_symbolic_formal_asset_pack_ledger()
    }


def hala_symbolic_formal_asset_pack_document(asset_path: str) -> Any | None:
    path = str(asset_path).strip()
    if not path:
        return None
    document = hala_symbolic_formal_asset_pack_documents().get(path)
    return None if document is None else _hala_symbolic_plain_value(document)


def hala_symbolic_formal_asset_pack_document_read(
    asset_path: str,
    root: str | Path | None = None,
) -> str:
    return _hala_symbolic_formal_asset_document_read(
        asset_path,
        known_documents=hala_symbolic_formal_asset_pack_documents(),
        error_label="formal asset pack",
        root=root,
    )


def hala_symbolic_formal_delivery_asset_digests() -> tuple[SymbolicDeliveryAssetDigest, ...]:
    return hala_symbolic_formal_foundation_delivery_audit().asset_digests


def hala_symbolic_formal_delivery_asset_digest_find(
    asset_path: str,
) -> SymbolicDeliveryAssetDigest | None:
    path = str(asset_path).strip()
    if not path:
        return None
    for digest in hala_symbolic_formal_delivery_asset_digests():
        if digest.asset_path == path:
            return digest
    return None


def hala_symbolic_formal_delivery_category_assets(
    category: SymbolicDeliveryCategory | str,
) -> tuple[str, ...]:
    expected_category = _hala_symbolic_enum_value(category)
    asset_paths = []
    for digest in hala_symbolic_formal_delivery_asset_digests():
        if any(
            _hala_symbolic_enum_value(item) == expected_category
            for item in digest.delivery_categories
        ):
            asset_paths.append(digest.asset_path)
    return tuple(asset_paths)


def hala_symbolic_formal_checked_in_asset_drifts() -> tuple[SymbolicCheckedInAssetDrift, ...]:
    return hala_symbolic_formal_foundation_delivery_audit().checked_in_asset_drifts


def hala_symbolic_formal_checked_in_asset_drift_find(
    asset_path: str,
) -> SymbolicCheckedInAssetDrift | None:
    path = str(asset_path).strip()
    if not path:
        return None
    for drift in hala_symbolic_formal_checked_in_asset_drifts():
        if drift.asset_path == path:
            return drift
    return None


def hala_symbolic_formal_foundation_manifest() -> Dict[str, Any]:
    foundation_packet = hala_symbolic_formal_foundation_packet()
    snapshot = hala_symbolic_formal_foundation_freeze_snapshot()
    audit = hala_symbolic_formal_foundation_delivery_audit()
    return {
        "packet": foundation_packet.packet,
        "stage": _hala_symbolic_enum_value(foundation_packet.stage),
        "delivery_audit_asset": foundation_packet.delivery_audit_asset,
        "foundation_ready": snapshot.foundation_ready,
        "audit_ready": audit.audit_ready,
        "required_delivery_categories": tuple(
            _hala_symbolic_enum_value(item) for item in audit.required_delivery_categories
        ),
        "covered_delivery_categories": tuple(
            _hala_symbolic_enum_value(item) for item in audit.covered_delivery_categories
        ),
        "missing_delivery_categories": tuple(
            _hala_symbolic_enum_value(item) for item in audit.missing_delivery_categories
        ),
        "foundation_assets": {
            entry.asset_name: entry.asset_path
            for entry in hala_symbolic_formal_foundation_asset_ledger()
        },
        "delivery_asset_digests": {
            digest.asset_path: _hala_symbolic_plain_value(digest)
            for digest in hala_symbolic_formal_delivery_asset_digests()
        },
        "delivery_category_assets": {
            _hala_symbolic_enum_value(category): hala_symbolic_formal_delivery_category_assets(
                category
            )
            for category in audit.required_delivery_categories
        },
        "checked_in_asset_drifts": {
            drift.asset_path: _hala_symbolic_plain_value(drift)
            for drift in hala_symbolic_formal_checked_in_asset_drifts()
        },
        "formal_object_assets": {
            entry.formal_object.object_id: entry.formal_object.asset_path
            for entry in hala_symbolic_formal_object_ledger()
        },
        "formal_asset_pack_assets": {
            _hala_symbolic_enum_value(entry.formal_asset_pack.pack_id): entry.formal_asset_pack.asset_path
            for entry in hala_symbolic_formal_asset_pack_ledger()
        },
    }


def hala_symbolic_formal_acceptance_gate() -> SymbolicAcceptanceGate:
    return hala_symbolic_formal_foundation_packet().acceptance_gate


def hala_symbolic_formal_acceptance_samples() -> tuple[SymbolicAcceptanceSample, ...]:
    return hala_symbolic_formal_foundation_packet().acceptance_samples


def hala_symbolic_formal_acceptance_sample_find(
    sample_id: str,
) -> SymbolicAcceptanceSample | None:
    for sample in hala_symbolic_formal_acceptance_samples():
        if sample.sample_id == sample_id:
            return sample
    return None


def hala_symbolic_formal_acceptance_evaluations() -> tuple[SymbolicAcceptanceEvaluation, ...]:
    return hala_symbolic_formal_foundation_freeze_snapshot().evaluations


def hala_symbolic_formal_acceptance_evaluation_find(
    sample_id: str,
) -> SymbolicAcceptanceEvaluation | None:
    for evaluation in hala_symbolic_formal_acceptance_evaluations():
        if evaluation.sample.sample_id == sample_id:
            return evaluation
    return None


def _hala_symbolic_formal_registry_document_key(
    registry_key: Any,
    *,
    normalize: Callable[[Any], Any] | None = None,
) -> str:
    if registry_key is None:
        return ""
    normalized_key = normalize(registry_key) if normalize is not None else registry_key
    if normalized_key is None:
        return ""
    return str(normalized_key).strip()


def _hala_symbolic_formal_registry_document(
    registry_key: Any,
    *,
    documents: Mapping[str, Any],
    error_label: str,
    normalize: Callable[[Any], Any] | None = None,
) -> Any | None:
    key = _hala_symbolic_formal_registry_document_key(registry_key, normalize=normalize)
    if not key:
        return None
    document = documents.get(key)
    return None if document is None else _hala_symbolic_plain_value(document)


def _hala_symbolic_formal_registry_document_read(
    registry_key: Any,
    *,
    documents: Mapping[str, Any],
    error_label: str,
    normalize: Callable[[Any], Any] | None = None,
) -> str:
    key = _hala_symbolic_formal_registry_document_key(registry_key, normalize=normalize)
    if not key or key not in documents:
        raise KeyError(f"unknown symbolic formal {error_label}: {registry_key}")
    return _hala_symbolic_canonical(documents[key])


def hala_symbolic_formal_workflow_contracts() -> tuple[SymbolicWorkflowContract, ...]:
    return hala_symbolic_formal_foundation_packet().workflows


def hala_symbolic_formal_workflow_contract_find(
    workflow_id: SymbolicWorkflowKind | str,
) -> SymbolicWorkflowContract | None:
    expected_workflow = _hala_symbolic_enum_value(workflow_id)
    for contract in hala_symbolic_formal_workflow_contracts():
        if _hala_symbolic_enum_value(contract.workflow_id) == expected_workflow:
            return contract
    return None


def hala_symbolic_formal_workflow_contract_documents() -> Dict[str, Any]:
    return {
        _hala_symbolic_enum_value(contract.workflow_id): _hala_symbolic_plain_value(contract)
        for contract in hala_symbolic_formal_workflow_contracts()
    }


def hala_symbolic_formal_workflow_contract_document(
    workflow_id: SymbolicWorkflowKind | str,
) -> Any | None:
    return _hala_symbolic_formal_registry_document(
        workflow_id,
        documents=hala_symbolic_formal_workflow_contract_documents(),
        error_label="workflow contract",
        normalize=_hala_symbolic_enum_value,
    )


def hala_symbolic_formal_workflow_contract_document_read(
    workflow_id: SymbolicWorkflowKind | str,
) -> str:
    return _hala_symbolic_formal_registry_document_read(
        workflow_id,
        documents=hala_symbolic_formal_workflow_contract_documents(),
        error_label="workflow contract",
        normalize=_hala_symbolic_enum_value,
    )


def hala_symbolic_formal_template_assets() -> tuple[SymbolicTemplateAsset, ...]:
    return hala_symbolic_formal_foundation_packet().template_assets


def hala_symbolic_formal_template_asset_find(asset_id: str) -> SymbolicTemplateAsset | None:
    for asset in hala_symbolic_formal_template_assets():
        if asset.asset_id == asset_id:
            return asset
    return None


def hala_symbolic_formal_template_asset_documents() -> Dict[str, Any]:
    return {
        asset.asset_id: _hala_symbolic_plain_value(asset)
        for asset in hala_symbolic_formal_template_assets()
    }


def hala_symbolic_formal_template_asset_document(asset_id: str) -> Any | None:
    return _hala_symbolic_formal_registry_document(
        asset_id,
        documents=hala_symbolic_formal_template_asset_documents(),
        error_label="template asset",
    )


def hala_symbolic_formal_template_asset_document_read(asset_id: str) -> str:
    return _hala_symbolic_formal_registry_document_read(
        asset_id,
        documents=hala_symbolic_formal_template_asset_documents(),
        error_label="template asset",
    )


def hala_symbolic_formal_hardware_paths() -> tuple[SymbolicHardwarePath, ...]:
    return hala_symbolic_formal_foundation_packet().hardware_paths


def hala_symbolic_formal_hardware_path_find(
    path_id: SymbolicHardwarePathKind | str,
) -> SymbolicHardwarePath | None:
    expected_path = _hala_symbolic_enum_value(path_id)
    for path in hala_symbolic_formal_hardware_paths():
        if _hala_symbolic_enum_value(path.path_id) == expected_path:
            return path
    return None


def hala_symbolic_formal_hardware_path_documents() -> Dict[str, Any]:
    return {
        _hala_symbolic_enum_value(path.path_id): _hala_symbolic_plain_value(path)
        for path in hala_symbolic_formal_hardware_paths()
    }


def hala_symbolic_formal_hardware_path_document(
    path_id: SymbolicHardwarePathKind | str,
) -> Any | None:
    return _hala_symbolic_formal_registry_document(
        path_id,
        documents=hala_symbolic_formal_hardware_path_documents(),
        error_label="hardware path",
        normalize=_hala_symbolic_enum_value,
    )


def hala_symbolic_formal_hardware_path_document_read(
    path_id: SymbolicHardwarePathKind | str,
) -> str:
    return _hala_symbolic_formal_registry_document_read(
        path_id,
        documents=hala_symbolic_formal_hardware_path_documents(),
        error_label="hardware path",
        normalize=_hala_symbolic_enum_value,
    )


def hala_symbolic_formal_external_bridges() -> tuple[SymbolicExternalBridge, ...]:
    return hala_symbolic_formal_foundation_packet().external_bridges


def hala_symbolic_formal_external_bridge_find(
    bridge_id: str,
) -> SymbolicExternalBridge | None:
    for bridge in hala_symbolic_formal_external_bridges():
        if bridge.bridge_id == bridge_id:
            return bridge
    return None


def hala_symbolic_formal_external_bridge_documents() -> Dict[str, Any]:
    return {
        bridge.bridge_id: _hala_symbolic_plain_value(bridge)
        for bridge in hala_symbolic_formal_external_bridges()
    }


def hala_symbolic_formal_external_bridge_document(bridge_id: str) -> Any | None:
    return _hala_symbolic_formal_registry_document(
        bridge_id,
        documents=hala_symbolic_formal_external_bridge_documents(),
        error_label="external bridge",
    )


def hala_symbolic_formal_external_bridge_document_read(bridge_id: str) -> str:
    return _hala_symbolic_formal_registry_document_read(
        bridge_id,
        documents=hala_symbolic_formal_external_bridge_documents(),
        error_label="external bridge",
    )


def hala_symbolic_formal_capability_commitments() -> tuple[SymbolicCapabilityCommitment, ...]:
    return hala_symbolic_formal_foundation_packet().capability_commitments


def hala_symbolic_formal_capability_commitment_find(
    capability_id: str,
) -> SymbolicCapabilityCommitment | None:
    for commitment in hala_symbolic_formal_capability_commitments():
        if commitment.capability_id == capability_id:
            return commitment
    return None


def hala_symbolic_formal_capability_commitment_documents() -> Dict[str, Any]:
    return {
        commitment.capability_id: _hala_symbolic_plain_value(commitment)
        for commitment in hala_symbolic_formal_capability_commitments()
    }


def hala_symbolic_formal_capability_commitment_document(capability_id: str) -> Any | None:
    return _hala_symbolic_formal_registry_document(
        capability_id,
        documents=hala_symbolic_formal_capability_commitment_documents(),
        error_label="capability commitment",
    )


def hala_symbolic_formal_capability_commitment_document_read(capability_id: str) -> str:
    return _hala_symbolic_formal_registry_document_read(
        capability_id,
        documents=hala_symbolic_formal_capability_commitment_documents(),
        error_label="capability commitment",
    )


def hala_symbolic_formal_stage_milestones() -> tuple[SymbolicStageMilestone, ...]:
    return hala_symbolic_formal_foundation_packet().stage_milestones


def hala_symbolic_formal_stage_milestone_find(
    stage: SymbolicStage | str,
) -> SymbolicStageMilestone | None:
    expected_stage = _hala_symbolic_enum_value(stage)
    for milestone in hala_symbolic_formal_stage_milestones():
        if _hala_symbolic_enum_value(milestone.stage) == expected_stage:
            return milestone
    return None


def hala_symbolic_formal_stage_milestone_documents() -> Dict[str, Any]:
    return {
        _hala_symbolic_enum_value(milestone.stage): _hala_symbolic_plain_value(milestone)
        for milestone in hala_symbolic_formal_stage_milestones()
    }


def hala_symbolic_formal_stage_milestone_document(
    stage: SymbolicStage | str,
) -> Any | None:
    return _hala_symbolic_formal_registry_document(
        stage,
        documents=hala_symbolic_formal_stage_milestone_documents(),
        error_label="stage milestone",
        normalize=_hala_symbolic_enum_value,
    )


def hala_symbolic_formal_stage_milestone_document_read(
    stage: SymbolicStage | str,
) -> str:
    return _hala_symbolic_formal_registry_document_read(
        stage,
        documents=hala_symbolic_formal_stage_milestone_documents(),
        error_label="stage milestone",
        normalize=_hala_symbolic_enum_value,
    )


def _hala_symbolic_validate_formal_object_payload(
    object_id: str,
    payload: Any,
    *,
    asset_path: str,
) -> None:
    foundation = _hala_symbolic_foundation_module()

    if object_id == "expression-object":
        if not isinstance(payload, foundation.SymbolicExpressionObject):
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_TYPE_MISMATCH: expression-object expected "
                f"SymbolicExpressionObject at '{asset_path}' but loaded "
                f"{type(payload).__name__}"
            )
        if payload.object_name != object_id:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_NAME_MISMATCH: expression-object expected "
                f"object_name '{object_id}' at '{asset_path}' but loaded "
                f"'{payload.object_name}'"
            )
        if payload.ir_version != foundation.HALA_SYMBOLIC_IR_VERSION:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_IR_VERSION_MISMATCH: expression-object "
                f"expected IR version {foundation.HALA_SYMBOLIC_IR_VERSION} at "
                f"'{asset_path}' but loaded {payload.ir_version}"
            )
        if payload.node_tag_table_name != "node-tag-table":
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE_LINK_MISMATCH: "
                "expression-object expected node_tag_table_name "
                f"'node-tag-table' at '{asset_path}' but loaded "
                f"'{payload.node_tag_table_name}'"
            )
        if payload.shared_subexpression_index_name != "shared-subexpression-index":
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_SUBEXPR_LINK_MISMATCH: "
                "expression-object expected shared_subexpression_index_name "
                f"'shared-subexpression-index' at '{asset_path}' but loaded "
                f"'{payload.shared_subexpression_index_name}'"
            )
        if payload.ir_version_name != "ir-version-descriptor":
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_IR_DESCRIPTOR_LINK_MISMATCH: "
                "expression-object expected ir_version_name "
                f"'ir-version-descriptor' at '{asset_path}' but loaded "
                f"'{payload.ir_version_name}'"
            )
        if foundation.hala_symbolic_node_tag_table_find(payload.root_tag) is None:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_ROOT_TAG_UNKNOWN: expression-object "
                f"references unknown root_tag '{payload.root_tag}' at '{asset_path}'"
            )
        if payload.node_count <= 0:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_NODE_COUNT_INVALID: expression-object "
                f"must report a positive node_count at '{asset_path}'"
            )
        if payload.repeated_occurrence_count < payload.repeated_subexpression_count:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_REPEATED_OCCURRENCE_UNDERFLOW: "
                "expression-object cannot report fewer repeated occurrences than "
                f"repeated subexpressions at '{asset_path}'"
            )
        return

    if object_id == "node-tag-table":
        if not isinstance(payload, tuple):
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_TYPE_MISMATCH: node-tag-table expected "
                f"a tuple of SymbolicNodeTagTableEntry at '{asset_path}' but loaded "
                f"{type(payload).__name__}"
            )
        if not payload:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_EMPTY: node-tag-table payload must not be "
                f"empty at '{asset_path}'"
            )
        if not all(isinstance(item, foundation.SymbolicNodeTagTableEntry) for item in payload):
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_MEMBER_TYPE_MISMATCH: node-tag-table "
                f"contains a non-SymbolicNodeTagTableEntry payload at '{asset_path}'"
            )
        expected_table = foundation.hala_symbolic_node_tag_table()
        if payload != expected_table:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_NODE_TAG_TABLE_BASELINE_MISMATCH: "
                "node-tag-table must match the frozen symbolic baseline at "
                f"'{asset_path}'"
            )
        return

    if object_id == "shared-subexpression-index":
        if not isinstance(payload, foundation.SymbolicSharedSubexpressionIndex):
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_TYPE_MISMATCH: shared-subexpression-index "
                f"expected SymbolicSharedSubexpressionIndex at '{asset_path}' but "
                f"loaded {type(payload).__name__}"
            )
        if payload.entry_count != len(payload.entries):
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_ENTRY_COUNT_MISMATCH: "
                "shared-subexpression-index expected entry_count to match the number "
                f"of entries at '{asset_path}'"
            )
        if payload.shared_entry_count > payload.entry_count:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_ENTRY_OVERFLOW: "
                "shared-subexpression-index cannot report more shared entries than "
                f"total entries at '{asset_path}'"
            )
        expected_shared_entry_count = sum(
            1 for entry in payload.entries if entry.occurrence_count > 1
        )
        if payload.shared_entry_count != expected_shared_entry_count:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_ENTRY_COUNT_MISMATCH: "
                "shared-subexpression-index expected shared_entry_count to match "
                f"entries with occurrence_count > 1 at '{asset_path}'"
            )
        expected_total_occurrences = sum(entry.occurrence_count for entry in payload.entries)
        if payload.total_occurrences != expected_total_occurrences:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_TOTAL_OCCURRENCE_MISMATCH: "
                "shared-subexpression-index expected total_occurrences to match "
                f"the sum of entry occurrence counts at '{asset_path}'"
            )
        for entry in payload.entries:
            if not entry.expression_text:
                raise ValueError(
                    "HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_ENTRY_TEXT_EMPTY: "
                    "shared-subexpression-index entries must carry expression_text "
                    f"at '{asset_path}'"
                )
            if entry.occurrence_count <= 0:
                raise ValueError(
                    "HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_ENTRY_OCCURRENCE_INVALID: "
                    "shared-subexpression-index entries must report occurrence_count "
                    f"> 0 at '{asset_path}'"
                )
            if entry.subtree_node_count <= 0:
                raise ValueError(
                    "HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_ENTRY_SUBTREE_INVALID: "
                    "shared-subexpression-index entries must report "
                    f"subtree_node_count > 0 at '{asset_path}'"
                )
            if entry.first_postorder_index < 0:
                raise ValueError(
                    "HALA_SYMBOLIC_FORMAL_OBJECT_SHARED_ENTRY_POSTORDER_INVALID: "
                    "shared-subexpression-index entries must report "
                    f"first_postorder_index >= 0 at '{asset_path}'"
                )
        return

    if object_id == "ir-version-descriptor":
        if not isinstance(payload, foundation.SymbolicIrVersionDescriptor):
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_TYPE_MISMATCH: ir-version-descriptor "
                f"expected SymbolicIrVersionDescriptor at '{asset_path}' but loaded "
                f"{type(payload).__name__}"
            )
        if payload.object_name != object_id:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_NAME_MISMATCH: ir-version-descriptor "
                f"expected object_name '{object_id}' at '{asset_path}' but loaded "
                f"'{payload.object_name}'"
            )
        if payload.api_version != foundation.HALA_SYMBOLIC_IR_VERSION:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_API_VERSION_MISMATCH: "
                "ir-version-descriptor expected api_version "
                f"{foundation.HALA_SYMBOLIC_IR_VERSION} at '{asset_path}' but loaded "
                f"{payload.api_version}"
            )
        if payload.abi_revision != foundation.HALA_SYMBOLIC_IR_ABI_REVISION:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_ABI_REVISION_MISMATCH: "
                "ir-version-descriptor expected abi_revision "
                f"{foundation.HALA_SYMBOLIC_IR_ABI_REVISION} at '{asset_path}' but "
                f"loaded {payload.abi_revision}"
            )
        if payload != foundation.hala_symbolic_ir_version_descriptor():
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_OBJECT_IR_DESCRIPTOR_BASELINE_MISMATCH: "
                "ir-version-descriptor must match the frozen symbolic baseline at "
                f"'{asset_path}'"
            )
        return

    raise KeyError(f"unknown symbolic formal object: {object_id}")


def _hala_symbolic_validate_formal_object_carrier_links(
    carriers: Mapping[str, Any],
) -> None:
    foundation = _hala_symbolic_foundation_module()
    expected_object_ids = tuple(foundation.hala_symbolic_frozen_objects())
    carrier_ids = tuple(carriers)
    if carrier_ids != expected_object_ids:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_SET_MISMATCH: expected frozen "
            f"objects {expected_object_ids} but loaded {carrier_ids}"
        )

    expression_object = carriers["expression-object"]
    node_tag_table = carriers["node-tag-table"]
    shared_index = carriers["shared-subexpression-index"]
    ir_descriptor = carriers["ir-version-descriptor"]

    if expression_object.ir_version != ir_descriptor.api_version:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_IR_VERSION_MISMATCH: "
            f"expression-object reports IR {expression_object.ir_version} but "
            f"ir-version-descriptor reports {ir_descriptor.api_version}"
        )
    if expression_object.ir_version_name != ir_descriptor.object_name:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_IR_LINK_MISMATCH: "
            f"expression-object links '{expression_object.ir_version_name}' but "
            f"loaded descriptor is '{ir_descriptor.object_name}'"
        )

    tag_names = tuple(entry.tag_name for entry in node_tag_table)
    if len(tag_names) != len(set(tag_names)):
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_NODE_TAG_DUPLICATE: node-tag-table "
            "contains duplicate tag names"
        )
    if expression_object.root_tag not in tag_names:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_ROOT_TAG_MISMATCH: "
            f"expression-object root_tag '{expression_object.root_tag}' is not present "
            "in the frozen node-tag-table"
        )

    if shared_index.status != expression_object.status:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_STATUS_MISMATCH: "
            f"expression-object status '{expression_object.status}' but "
            f"shared-subexpression-index status '{shared_index.status}'"
        )
    if shared_index.total_occurrences != expression_object.node_count:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_NODE_COUNT_MISMATCH: "
            f"expression-object node_count {expression_object.node_count} but "
            f"shared-subexpression-index total_occurrences "
            f"{shared_index.total_occurrences}"
        )
    if shared_index.shared_entry_count != expression_object.repeated_subexpression_count:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_SHARED_COUNT_MISMATCH: "
            f"expression-object repeated_subexpression_count "
            f"{expression_object.repeated_subexpression_count} but "
            f"shared-subexpression-index shared_entry_count "
            f"{shared_index.shared_entry_count}"
        )

    repeated_occurrence_count = sum(
        max(entry.occurrence_count - 1, 0) for entry in shared_index.entries
    )
    if repeated_occurrence_count != expression_object.repeated_occurrence_count:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_REPEATED_OCCURRENCE_MISMATCH: "
            f"expression-object repeated_occurrence_count "
            f"{expression_object.repeated_occurrence_count} but "
            f"shared-subexpression-index derives {repeated_occurrence_count}"
        )

    root_entries = tuple(
        entry
        for entry in shared_index.entries
        if entry.structural_hash == expression_object.structural_hash
        and entry.subtree_node_count == expression_object.node_count
    )
    if len(root_entries) != 1:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_ROOT_ENTRY_MISMATCH: "
            f"expected exactly one shared-subexpression root entry for structural_hash "
            f"{expression_object.structural_hash} but loaded {len(root_entries)}"
        )
    root_entry = root_entries[0]
    if root_entry.expression_text != expression_object.normalized_expression_text:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_ROOT_TEXT_MISMATCH: "
            f"root entry text '{root_entry.expression_text}' does not match normalized "
            f"expression text '{expression_object.normalized_expression_text}'"
        )
    if root_entry.occurrence_count != 1:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_OBJECT_CARRIER_ROOT_OCCURRENCE_MISMATCH: "
            f"root entry occurrence_count must be 1 but loaded "
            f"{root_entry.occurrence_count}"
        )


def _hala_symbolic_validate_formal_asset_pack_payload(
    pack: Any,
    payload: Any,
) -> None:
    foundation = _hala_symbolic_foundation_module()
    pack_id = pack.pack_id.value if isinstance(pack.pack_id, Enum) else str(pack.pack_id)

    expected_type_by_pack_id = {
        foundation.SymbolicAssetPackageKind.RESULT_OBJECT.value: foundation.SymbolicResultObjectPackage,
        foundation.SymbolicAssetPackageKind.RULE_REWRITE_CACHE.value: foundation.SymbolicRuleRewriteCachePackage,
        foundation.SymbolicAssetPackageKind.HYBRID_SAMPLE.value: foundation.SymbolicHybridSamplePackage,
    }
    expected_type = expected_type_by_pack_id.get(pack_id)
    if expected_type is None:
        raise KeyError(f"unknown symbolic formal asset pack: {pack_id}")
    if not isinstance(payload, expected_type):
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_ASSET_PACK_TYPE_MISMATCH: "
            f"{pack_id} expected {expected_type.__name__} at '{pack.asset_path}' but "
            f"loaded {type(payload).__name__}"
        )
    if payload.package_id != pack.pack_id:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_ASSET_PACK_ID_MISMATCH: "
            f"{pack_id} expected package_id '{pack.pack_id.value}' at '{pack.asset_path}' "
            f"but loaded '{payload.package_id.value}'"
        )
    if payload.asset_path != pack.asset_path:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_ASSET_PACK_PATH_MISMATCH: "
            f"{pack_id} expected asset_path '{pack.asset_path}' but loaded "
            f"'{payload.asset_path}'"
        )
    if payload.frozen_objects != pack.included_objects:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_ASSET_PACK_OBJECT_SET_MISMATCH: "
            f"{pack_id} expected frozen objects {pack.included_objects} at "
            f"'{pack.asset_path}' but loaded {payload.frozen_objects}"
        )
    if not payload.workspace_targets:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_ASSET_PACK_WORKSPACE_TARGETS_EMPTY: "
            f"{pack_id} must advertise workspace_targets at '{pack.asset_path}'"
        )
    expected_workspace_targets = foundation._symbolic_workspace_targets()
    workspace_targets = tuple(payload.workspace_targets)
    if workspace_targets != expected_workspace_targets:
        raise ValueError(
            "HALA_SYMBOLIC_FORMAL_ASSET_PACK_WORKSPACE_TARGETS_MISMATCH: "
            f"{pack_id} expected workspace_targets {expected_workspace_targets} at "
            f"'{pack.asset_path}' but loaded {workspace_targets}"
        )

    for object_id in pack.included_objects:
        field_name = _FORMAL_OBJECT_FIELD_BY_ID[object_id]
        _hala_symbolic_validate_formal_object_payload(
            object_id,
            getattr(payload, field_name),
            asset_path=f"{pack.asset_path}#{field_name}",
        )

    for workflow_id in pack.workflow_mask:
        workflow_contract = foundation.hala_symbolic_workflow_contract_find(workflow_id)
        if workflow_contract is None:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_WORKFLOW_UNKNOWN: "
                f"{pack_id} references unknown workflow '{workflow_id.value}'"
            )
        produced_assets = tuple(
            item.value if isinstance(item, Enum) else str(item)
            for item in workflow_contract.produced_assets
        )
        if pack_id not in produced_assets:
            raise ValueError(
                "HALA_SYMBOLIC_FORMAL_ASSET_PACK_WORKFLOW_OUTPUT_MISMATCH: "
                f"{pack_id} is advertised for workflow '{workflow_id.value}' but that "
                f"workflow produces {produced_assets}"
            )


def hala_symbolic_validate_formal_object_carriers() -> Dict[str, Any]:
    carriers = {
        entry.formal_object.object_id: entry.payload
        for entry in hala_symbolic_formal_object_ledger()
    }
    _hala_symbolic_validate_formal_object_carrier_links(carriers)
    return carriers


def hala_symbolic_validate_formal_asset_packs() -> Dict[str, Any]:
    return {
        _hala_symbolic_enum_value(entry.formal_asset_pack.pack_id): entry.payload
        for entry in hala_symbolic_formal_asset_pack_ledger()
    }


def hala_symbolic_asset_digest(name: str) -> str:
    payload = _hala_symbolic_asset_text(name).encode("utf-8")
    return hashlib.sha256(payload).hexdigest()


def hala_symbolic_assets() -> Dict[str, Any]:
    return {name: hala_symbolic_asset(name) for name in hala_symbolic_asset_names()}


def hala_symbolic_compare_assets(
    left: Mapping[str, Any],
    right: Mapping[str, Any],
) -> Dict[str, Any]:
    left_names = set(left.keys())
    right_names = set(right.keys())
    changed = []

    for name in sorted(left_names & right_names):
        left_blob = _hala_symbolic_canonical(left[name])
        right_blob = _hala_symbolic_canonical(right[name])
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


def hala_symbolic_archive_assets(root: Union[str, Path]) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    written: Dict[str, str] = {}
    for name, relative_path in _ASSET_FILES.items():
        target = root_path / relative_path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(_hala_symbolic_asset_text(name), encoding="utf-8")
        written[name] = str(target)
    return written


def _hala_symbolic_bind_asset_globals() -> None:
    global SYMBOLIC_FOUNDATION_PACKET
    global SYMBOLIC_FIRST_USABLE_PACKET
    global SYMBOLIC_CROSS_MODULE_PACKET
    global SYMBOLIC_PERFORMANCE_CLOSURE_PACKET
    global SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT
    global SYMBOLIC_FOUNDATION_DELIVERY_AUDIT
    global SYMBOLIC_WORKSPACE_ENTRY
    global SYMBOLIC_SHARED_BINOMIAL_RESULT_OBJECT
    global SYMBOLIC_REWRITE_CACHE_TEMPLATE
    global SYMBOLIC_HYBRID_SYMBOLIC_NUMERIC_SAMPLE
    global SYMBOLIC_EXPRESSION_TREE_IR_TEACHING_SAMPLE
    global SYMBOLIC_LEXER_PARSER_REPRODUCTION_SAMPLE
    global SYMBOLIC_HARDWARE_PROMOTION_EVALUATION
    global SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY
    global SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY
    global SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY

    def _safe_asset(name: str) -> Any:
        try:
            return hala_symbolic_asset(name)
        except FileNotFoundError:
            return None

    SYMBOLIC_FOUNDATION_PACKET = _safe_asset("foundation_packet")
    SYMBOLIC_FIRST_USABLE_PACKET = _safe_asset("first_usable_packet")
    SYMBOLIC_CROSS_MODULE_PACKET = _safe_asset("cross_module_packet")
    SYMBOLIC_PERFORMANCE_CLOSURE_PACKET = _safe_asset("performance_closure_packet")
    SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT = _safe_asset("foundation_freeze_snapshot")
    SYMBOLIC_FOUNDATION_DELIVERY_AUDIT = _safe_asset("foundation_delivery_audit")
    SYMBOLIC_WORKSPACE_ENTRY = _safe_asset("workspace_entry")
    SYMBOLIC_SHARED_BINOMIAL_RESULT_OBJECT = _safe_asset("shared_binomial_result_object")
    SYMBOLIC_REWRITE_CACHE_TEMPLATE = _safe_asset("rewrite_cache_template")
    SYMBOLIC_HYBRID_SYMBOLIC_NUMERIC_SAMPLE = _safe_asset("hybrid_symbolic_numeric_sample")
    SYMBOLIC_EXPRESSION_TREE_IR_TEACHING_SAMPLE = _safe_asset("expression_tree_ir_teaching_sample")
    SYMBOLIC_LEXER_PARSER_REPRODUCTION_SAMPLE = _safe_asset("lexer_parser_reproduction_sample")
    SYMBOLIC_HARDWARE_PROMOTION_EVALUATION = _safe_asset("hardware_promotion_evaluation")
    SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY = _safe_asset(
        "formal_modeling_domain_capability"
    )
    SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY = _safe_asset(
        "formal_parser_asset_load_capability"
    )
    SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY = _safe_asset(
        "formal_rule_strategy_capability"
    )


def hala_symbolic_reload_assets() -> None:
    _hala_symbolic_asset_text.cache_clear()
    _hala_symbolic_asset_json.cache_clear()
    _hala_symbolic_bind_asset_globals()


_hala_symbolic_bind_asset_globals()


__all__ = [
    "SYMBOLIC_FOUNDATION_PACKET",
    "SYMBOLIC_FIRST_USABLE_PACKET",
    "SYMBOLIC_CROSS_MODULE_PACKET",
    "SYMBOLIC_PERFORMANCE_CLOSURE_PACKET",
    "SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT",
    "SYMBOLIC_FOUNDATION_DELIVERY_AUDIT",
    "SYMBOLIC_WORKSPACE_ENTRY",
    "SYMBOLIC_SHARED_BINOMIAL_RESULT_OBJECT",
    "SYMBOLIC_REWRITE_CACHE_TEMPLATE",
    "SYMBOLIC_HYBRID_SYMBOLIC_NUMERIC_SAMPLE",
    "SYMBOLIC_EXPRESSION_TREE_IR_TEACHING_SAMPLE",
    "SYMBOLIC_LEXER_PARSER_REPRODUCTION_SAMPLE",
    "SYMBOLIC_HARDWARE_PROMOTION_EVALUATION",
    "SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY",
    "SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY",
    "SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY",
    "hala_symbolic_asset_names",
    "hala_symbolic_asset",
    "hala_symbolic_formal_asset_names",
    "hala_symbolic_formal_asset",
    "hala_symbolic_formal_foundation_packet",
    "hala_symbolic_formal_foundation_freeze_snapshot",
    "hala_symbolic_formal_foundation_delivery_audit",
    "hala_symbolic_formal_first_usable_packet",
    "hala_symbolic_formal_cross_module_packet",
    "hala_symbolic_formal_performance_closure_packet",
    "hala_symbolic_formal_hardware_promotion_evaluation",
    "hala_symbolic_formal_workspace_entry",
    "hala_symbolic_formal_shared_binomial_result_object",
    "hala_symbolic_formal_rewrite_cache_template",
    "hala_symbolic_formal_hybrid_symbolic_numeric_sample",
    "hala_symbolic_formal_modeling_domain_capability",
    "hala_symbolic_formal_parser_asset_load_capability",
    "hala_symbolic_formal_rule_strategy_capability",
    "hala_symbolic_expression_tree_ir_teaching_sample",
    "hala_symbolic_lexer_parser_reproduction_sample",
    "hala_symbolic_formal_expression_tree_ir_teaching_sample",
    "hala_symbolic_formal_lexer_parser_reproduction_sample",
    "hala_symbolic_formal_foundation_asset_names",
    "hala_symbolic_formal_foundation_asset_paths",
    "hala_symbolic_formal_foundation_asset",
    "hala_symbolic_formal_foundation_asset_path",
    "hala_symbolic_formal_foundation_assets",
    "hala_symbolic_formal_foundation_asset_name_from_path",
    "hala_symbolic_formal_foundation_asset_from_path",
    "hala_symbolic_formal_foundation_asset_ledger",
    "hala_symbolic_formal_foundation_asset_ledger_find",
    "hala_symbolic_formal_foundation_asset_documents",
    "hala_symbolic_formal_foundation_asset_document",
    "hala_symbolic_formal_foundation_asset_document_read",
    "hala_symbolic_validate_formal_foundation_assets",
    "hala_symbolic_validate_formal_object_carriers",
    "hala_symbolic_validate_formal_asset_packs",
    "hala_symbolic_formal_assets",
    "hala_symbolic_formal_asset_documents",
    "hala_symbolic_formal_asset_document",
    "hala_symbolic_formal_asset_document_read",
    "hala_symbolic_asset_text",
    "hala_symbolic_asset_path",
    "hala_symbolic_asset_name_from_path",
    "hala_symbolic_asset_from_path",
    "hala_symbolic_formal_asset_from_path",
    "hala_symbolic_formal_object_carriers",
    "hala_symbolic_formal_object_ledger",
    "hala_symbolic_formal_object_ledger_find",
    "hala_symbolic_formal_object_documents",
    "hala_symbolic_formal_object_document",
    "hala_symbolic_formal_object_document_read",
    "hala_symbolic_formal_object_payload",
    "hala_symbolic_formal_asset_pack_ledger",
    "hala_symbolic_formal_asset_pack_ledger_find",
    "hala_symbolic_formal_asset_pack_documents",
    "hala_symbolic_formal_asset_pack_document",
    "hala_symbolic_formal_asset_pack_document_read",
    "hala_symbolic_formal_asset_pack_payload",
    "hala_symbolic_formal_delivery_asset_digests",
    "hala_symbolic_formal_delivery_asset_digest_find",
    "hala_symbolic_formal_delivery_category_assets",
    "hala_symbolic_formal_checked_in_asset_drifts",
    "hala_symbolic_formal_checked_in_asset_drift_find",
    "hala_symbolic_formal_foundation_manifest",
    "hala_symbolic_formal_acceptance_gate",
    "hala_symbolic_formal_acceptance_samples",
    "hala_symbolic_formal_acceptance_sample_find",
    "hala_symbolic_formal_acceptance_evaluations",
    "hala_symbolic_formal_acceptance_evaluation_find",
    "hala_symbolic_formal_workflow_contracts",
    "hala_symbolic_formal_workflow_contract_find",
    "hala_symbolic_formal_workflow_contract_documents",
    "hala_symbolic_formal_workflow_contract_document",
    "hala_symbolic_formal_workflow_contract_document_read",
    "hala_symbolic_formal_template_assets",
    "hala_symbolic_formal_template_asset_find",
    "hala_symbolic_formal_template_asset_documents",
    "hala_symbolic_formal_template_asset_document",
    "hala_symbolic_formal_template_asset_document_read",
    "hala_symbolic_formal_hardware_paths",
    "hala_symbolic_formal_hardware_path_find",
    "hala_symbolic_formal_hardware_path_documents",
    "hala_symbolic_formal_hardware_path_document",
    "hala_symbolic_formal_hardware_path_document_read",
    "hala_symbolic_formal_external_bridges",
    "hala_symbolic_formal_external_bridge_find",
    "hala_symbolic_formal_capability_commitments",
    "hala_symbolic_formal_capability_commitment_find",
    "hala_symbolic_formal_capability_commitment_documents",
    "hala_symbolic_formal_capability_commitment_document",
    "hala_symbolic_formal_capability_commitment_document_read",
    "hala_symbolic_formal_stage_milestones",
    "hala_symbolic_formal_stage_milestone_find",
    "hala_symbolic_asset_digest",
    "hala_symbolic_assets",
    "hala_symbolic_compare_assets",
    "hala_symbolic_archive_assets",
    "hala_symbolic_reload_assets",
]
