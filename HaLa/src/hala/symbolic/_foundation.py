"""Foundation-frozen expression-tree and IR contracts for the HaLa symbolic surface."""

from __future__ import annotations

import ctypes
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
import hashlib
from importlib import import_module
import json
import math
from pathlib import Path
from typing import Any, Dict, List, Mapping, Optional, Sequence, Tuple

from hala._paths import hala_resource_root
try:
    from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
except ModuleNotFoundError as _hala_symbolic_foundation_import_error:
    if getattr(_hala_symbolic_foundation_import_error, "name", None) != "numpy":
        raise

    class DiagnosticSeverity(str, Enum):
        INFO = "info"
        WARNING = "warning"
        ERROR = "error"


    @dataclass(frozen=True)
    class DiagnosticRecord:
        code: str
        severity: DiagnosticSeverity
        message: str
        context: Mapping[str, Any]

        def to_dict(self) -> Dict[str, Any]:
            return {
                "code": self.code,
                "severity": self.severity.value,
                "message": self.message,
                "context": _plain_value(dict(self.context)),
            }
else:
    if not all(
        hasattr(DiagnosticSeverity, name) for name in ("INFO", "WARNING", "ERROR")
    ):
        # Some core-foundation builds only ship INFO/WARNING. Symbolic foundation
        # freezes error-tag semantics as part of its public contract, so normalize
        # to a local three-level enum instead of failing at import time.
        _imported_diagnostic_severity = DiagnosticSeverity

        def _symbolic_diagnostic_severity_value(
            name: str,
            default: str,
        ) -> str:
            member = getattr(_imported_diagnostic_severity, name, None)
            return getattr(member, "value", member) or default


        class DiagnosticSeverity(str, Enum):
            INFO = _symbolic_diagnostic_severity_value("INFO", "info")
            WARNING = _symbolic_diagnostic_severity_value("WARNING", "warning")
            ERROR = _symbolic_diagnostic_severity_value("ERROR", "error")

try:
    from hala.numeric._surface import (
        PythonSurfaceBackendPacket,
        available_native_backends,
    )
except ModuleNotFoundError as _hala_symbolic_numeric_surface_import_error:
    if getattr(_hala_symbolic_numeric_surface_import_error, "name", None) != "numpy":
        raise

    @dataclass(frozen=True)
    class PythonSurfaceBackendPacket:
        surface: str
        selected_backend: str
        fallback_backend: str
        native_library_loaded: bool
        available_backends: Mapping[str, bool]
        operations: Tuple[str, ...]
        diagnostics: Tuple[DiagnosticRecord, ...]

        def to_dict(self) -> Dict[str, Any]:
            return {
                "surface": self.surface,
                "selected_backend": self.selected_backend,
                "fallback_backend": self.fallback_backend,
                "native_library_loaded": self.native_library_loaded,
                "available_backends": dict(self.available_backends),
                "operations": list(self.operations),
                "diagnostics": _plain_value(list(self.diagnostics)),
            }


    def available_native_backends() -> Tuple[Tuple[str, bool], ...]:
        return (
            ("c_pybind", False),
            ("rust", False),
            ("zig", False),
        )
from hala.symbolic._native_bridge import symbolic_native_library, symbolic_native_probe
from hala.symbolic.expression import (
    Expr as PureExpr,
    Symbol as PureSymbol,
    Integer as PureInteger,
    Rational as PureRational,
    Float as PureFloat,
    NamedConstant,
    Add,
    Sub,
    Mul,
    Div,
    Pow,
    Neg,
    Derivative as PureDerivative,
    Function as PureFunction,
    Log,
    e as pure_e,
    E as pure_E,
)
from hala.symbolic.calculus_pure import (
    Limit as PureLimit,
    Sum as PureSum,
    Product as PureProduct,
    Integral as PureIntegral,
    Factorial as PureFactorial,
)
from hala.symbolic.solvers_pure import Eq as PureEq


HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION = 1
HALA_SYMBOLIC_OBJECT_VERSION_TAG = "hala.symbolic.foundation.v1"
HALA_SYMBOLIC_FOUNDATION_PACKET = "P1-SYMBOLIC-FOUNDATION-001"

HALA_SYMBOLIC_IR_VERSION = 1
HALA_SYMBOLIC_IR_ABI_REVISION = 1
HALA_SYMBOLIC_IR_VERSION_STRING = "1.0.0"

HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET = "foundation_packet.json"
HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET = "first_usable_packet.json"
HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET = "cross_module_packet.json"
HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET = "performance_closure_packet.json"
HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET = "workspace_entry.json"
HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET = (
    "packages/symbolic-result-object-package/shared_binomial_result_object.json"
)
HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET = (
    "packages/rule-and-rewrite-cache-package/rewrite_cache_template.json"
)
HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET = (
    "packages/hybrid-symbolic-numeric-sample-package/hybrid_symbolic_numeric_sample.json"
)
HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET = "teaching_samples/expression_tree_ir_teaching_sample.json"
HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET = "research_samples/lexer_parser_reproduction_sample.json"
HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET = "performance_profiles/hardware_promotion_evaluation.json"
HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET = (
    "capabilities/formal_modeling_domain_capability.json"
)
HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET = (
    "capabilities/formal_parser_asset_load_capability.json"
)
HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET = (
    "capabilities/formal_rule_strategy_capability.json"
)
HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET = (
    "acceptance_reports/foundation_freeze_snapshot.json"
)
HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET = (
    "acceptance_reports/foundation_delivery_audit.json"
)

_SYMBOLIC_ASSET_NAME_BY_PATH = {
    HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET: "foundation_packet",
    HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET: "first_usable_packet",
    HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET: "cross_module_packet",
    HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET: "performance_closure_packet",
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET: "foundation_freeze_snapshot",
    HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET: "foundation_delivery_audit",
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET: "workspace_entry",
    HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET: "shared_binomial_result_object",
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET: "rewrite_cache_template",
    HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET: "hybrid_symbolic_numeric_sample",
    HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET: "expression_tree_ir_teaching_sample",
    HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET: "lexer_parser_reproduction_sample",
    HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET: "hardware_promotion_evaluation",
    HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET: (
        "formal_modeling_domain_capability"
    ),
    HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET: (
        "formal_parser_asset_load_capability"
    ),
    HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET: (
        "formal_rule_strategy_capability"
    ),
}
_SYMBOLIC_ASSET_PATH_BY_NAME = {
    asset_name: asset_path for asset_path, asset_name in _SYMBOLIC_ASSET_NAME_BY_PATH.items()
}

_SYMBOLIC_PUBLIC_OPERATIONS = (
    "expression_modeling_and_domain_boundary_confirmation",
    "input_parsing_and_formula_asset_loading",
    "rule_selection_and_derivation_strategy_configuration",
    "workspace_result_object_routing",
    "desktop_scheduler_project_space_integration",
)

_SYMBOLIC_PUBLIC_CAPABILITIES = (
    "formal_expression_object",
    "formal_node_tag_table",
    "formal_shared_subexpression_index",
    "formal_ir_version_descriptor",
    "formal_symbolic_result_object_package",
    "formal_rule_rewrite_cache_package",
    "formal_hybrid_symbolic_numeric_sample_package",
    "formal_workspace_entry",
)

_SYMBOLIC_FROZEN_OBJECTS = (
    "expression-object",
    "node-tag-table",
    "shared-subexpression-index",
    "ir-version-descriptor",
)

_SYMBOLIC_INTERNAL_VALIDATION_CAPABILITIES = (
    "wolfram_mathematica_workflow_reference",
    "maple_template_threshold",
    "sympy_result_interpretation_threshold",
    "avx2_symbol_scan_batch_evaluation",
    "avx512_pattern_batch_evaluation",
    "cuda_hybrid_symbolic_numeric_evaluation",
)

_SYMBOLIC_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_SYMBOLIC_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_SYMBOLIC_REFERENCE_PROFILES = (
    "wolfram_mathematica_workflow_reference",
    "maple_template_threshold",
    "sympy_result_interpretation_threshold",
)

_SYMBOLIC_WORKSPACE_TARGETS = (
    "hala://desktop/symbolic-workspace/expression-object",
    "hala://scheduler/symbolic-ir",
    "hala://project/symbolic-assets",
)

_SYMBOLIC_DEFAULT_REWRITE_STRATEGY = "default-derivation-strategy"
_SYMBOLIC_DEFAULT_REWRITE_RULES = (
    "normalize-add-mul-canonical-order",
    "capture-shared-subexpressions-before-rule-selection",
)

_SYMBOLIC_SAMPLE_DEFAULT_NUMERIC_BINDINGS: Mapping[str, Mapping[str, float]] = {
    "hybrid-symbolic-numeric-summation": {"x": 3.0},
}

HALA_SYMBOLIC_HARDWARE_EVALUATION_PACKET = "P1-SYMBOLIC-HARDWARE-EVALUATION-001"
HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_PACKET = "P1-SYMBOLIC-DELIVERY-AUDIT-001"
HALA_SYMBOLIC_FIRST_USABLE_PACKET = "P1-SYMBOLIC-FIRST-USABLE-001"
HALA_SYMBOLIC_CROSS_MODULE_PACKET = "P1-SYMBOLIC-CROSS-MODULE-001"
HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET = "P1-SYMBOLIC-PERFORMANCE-CLOSURE-001"

_ARITY_VARIADIC = -1

_TAG_PROPERTY_ATOM = "atom"
_TAG_PROPERTY_NUMERIC = "numeric"
_TAG_PROPERTY_COMMUTATIVE = "commutative"
_TAG_PROPERTY_ASSOCIATIVE = "associative"
_TAG_PROPERTY_COLLECTION = "collection"
_TAG_PROPERTY_PATTERN = "pattern"
_TAG_PROPERTY_CALCULUS = "calculus"
_TAG_PROPERTY_RELATION = "relation"
_TAG_PROPERTY_LOGIC = "logic"
_TAG_PROPERTY_REWRITE = "rewrite"
_TAG_PROPERTY_CALLABLE = "callable"
_TAG_PROPERTY_CONTROL = "control"
_TAG_PROPERTY_PUBLIC = "public"


class SymbolicStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class SymbolicCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class SymbolicWorkflowKind(str, Enum):
    MODELING_DOMAIN = "expression-modeling-and-domain-boundary-confirmation"
    PARSE_ASSET_LOAD = "input-parsing-and-formula-asset-loading"
    RULE_STRATEGY = "rule-selection-and-derivation-strategy-configuration"


class SymbolicAssetPackageKind(str, Enum):
    RESULT_OBJECT = "symbolic-result-object-package"
    RULE_REWRITE_CACHE = "rule-and-rewrite-cache-package"
    HYBRID_SAMPLE = "hybrid-symbolic-numeric-sample-package"


class SymbolicHardwarePathKind(str, Enum):
    AVX2_TOKEN_SCAN = "avx2-token-scan"
    AVX512_PATTERN_BATCH = "avx512-pattern-batch"
    CUDA_HYBRID_SUBTASK = "cuda-hybrid-subtask"


class SymbolicDeliveryCategory(str, Enum):
    FUNCTIONALITY = "functionality"
    PERFORMANCE = "performance"
    DIAGNOSTICS = "diagnostics"
    DOCUMENTATION = "documentation"
    TEMPLATES = "templates"
    PUBLIC_SAMPLES = "public_samples"


_SYMBOLIC_USER_ROLES = (
    "symbolic-computing-algorithm-engineer",
    "symbolic-computing-application-researcher",
)

_SYMBOLIC_REQUIRED_DELIVERY_CATEGORIES = (
    SymbolicDeliveryCategory.FUNCTIONALITY,
    SymbolicDeliveryCategory.PERFORMANCE,
    SymbolicDeliveryCategory.DIAGNOSTICS,
    SymbolicDeliveryCategory.DOCUMENTATION,
    SymbolicDeliveryCategory.TEMPLATES,
    SymbolicDeliveryCategory.PUBLIC_SAMPLES,
)

_SYMBOLIC_DELIVERY_ASSET_CLASSIFICATION = {
    HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.DOCUMENTATION,
            SymbolicDeliveryCategory.DIAGNOSTICS,
        ),
    ),
    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.PERFORMANCE,
            SymbolicDeliveryCategory.DIAGNOSTICS,
            SymbolicDeliveryCategory.DOCUMENTATION,
        ),
    ),
    HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.FUNCTIONALITY,
            SymbolicDeliveryCategory.DIAGNOSTICS,
        ),
    ),
    HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.FUNCTIONALITY,
            SymbolicDeliveryCategory.DOCUMENTATION,
        ),
    ),
    HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.FUNCTIONALITY,
            SymbolicDeliveryCategory.TEMPLATES,
        ),
    ),
    HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.FUNCTIONALITY,
            SymbolicDeliveryCategory.PUBLIC_SAMPLES,
        ),
    ),
    HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.PUBLIC_SAMPLES,
            SymbolicDeliveryCategory.DOCUMENTATION,
        ),
    ),
    HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET: (
        SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        (
            SymbolicDeliveryCategory.PUBLIC_SAMPLES,
            SymbolicDeliveryCategory.TEMPLATES,
        ),
    ),
    HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET: (
        SymbolicCommitmentLevel.INTERNAL_VALIDATION,
        (
            SymbolicDeliveryCategory.PERFORMANCE,
            SymbolicDeliveryCategory.DIAGNOSTICS,
        ),
    ),
}


@dataclass(frozen=True)
class SymbolicIrVersionDescriptor:
    api_version: int
    abi_revision: int
    major: int
    minor: int
    patch: int
    version_string: str
    object_name: str
    stage_name: str
    version_semantics: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicNodeTagTableEntry:
    tag_id: int
    tag_name: str
    family_name: str
    min_arity: int
    max_arity: int
    property_flags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicSharedSubexpressionEntry:
    expression_text: str
    structural_hash: int
    occurrence_count: int
    subtree_node_count: int
    first_postorder_index: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicSharedSubexpressionIndex:
    entries: Tuple[SymbolicSharedSubexpressionEntry, ...]
    entry_count: int
    shared_entry_count: int
    total_occurrences: int
    max_probe_distance: int
    status: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicExpressionObject:
    expression_text: str
    normalized_expression_text: str
    root_tag: str
    ir_version: int
    structural_hash: int
    node_count: int
    edge_count: int
    max_depth: int
    symbol_node_count: int
    numeric_leaf_count: int
    function_node_count: int
    validation_issue_count: int
    undefined_node_count: int
    nonfinite_numeric_count: int
    repeated_subexpression_count: int
    repeated_occurrence_count: int
    accumulated_flags: Tuple[str, ...]
    status: str
    object_name: str = "expression-object"
    node_tag_table_name: str = "node-tag-table"
    shared_subexpression_index_name: str = "shared-subexpression-index"
    ir_version_name: str = "ir-version-descriptor"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicWorkflowContract:
    workflow_id: SymbolicWorkflowKind
    public_scope: str
    upstream_dependency: str
    downstream_consumer: str
    benchmark_reference: str
    public_commitment: bool
    produced_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: SymbolicCommitmentLevel
    required_by_workflows: Tuple[SymbolicWorkflowKind, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_SYMBOLIC_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFormalAssetPack:
    pack_id: SymbolicAssetPackageKind
    display_name: str
    asset_path: str
    included_objects: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    workflow_mask: Tuple[SymbolicWorkflowKind, ...]
    commitment: SymbolicCommitmentLevel = SymbolicCommitmentLevel.PUBLIC_MAINLINE
    schema_version: int = HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_SYMBOLIC_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFormalObjectLedgerEntry:
    formal_object: SymbolicFormalObject
    payload: Any

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFormalAssetPackLedgerEntry:
    formal_asset_pack: SymbolicFormalAssetPack
    payload: Any

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFormalFoundationAssetLedgerEntry:
    asset_name: str
    asset_path: str
    payload: Any

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicAcceptanceSample:
    sample_id: str
    scenario_name: str
    expression_text: str
    required_workflows: Tuple[SymbolicWorkflowKind, ...]
    minimum_node_count: int
    minimum_shared_subexpression_count: int
    minimum_functionality_score: float
    minimum_stability_score: float
    minimum_performance_score: float
    expected_interpretation: str
    asset_path: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicAcceptanceGate:
    gate_id: str
    functionality_floor: float
    stability_floor: float
    performance_floor: float
    long_regression_window: int
    requires_engineer_workflow: bool
    requires_researcher_workflow: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicAcceptanceReport:
    functionality_score: float
    stability_score: float
    performance_score: float
    functionality_pass: bool
    stability_pass: bool
    performance_pass: bool
    passed: bool
    failing_dimensions: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicHardwarePath:
    path_id: SymbolicHardwarePathKind
    scope_name: str
    promotion_rule: str
    promoted_to_mainline: bool
    workflows: Tuple[SymbolicWorkflowKind, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicHardwarePathEvaluation:
    path_id: SymbolicHardwarePathKind
    required_workflows: Tuple[SymbolicWorkflowKind, ...]
    baseline_sample_ids: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    minimum_baseline_performance_score: float
    regression_window_green: bool
    baseline_ready: bool
    evaluation_ready: bool
    user_visible_gain_evidence: bool
    promoted_to_mainline: bool
    promotion_ready: bool
    blocked_by: Tuple[str, ...]
    evidence_rule: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicTemplateAsset:
    asset_id: str
    display_name: str
    asset_path: str
    scenario_name: str
    required_workflows: Tuple[SymbolicWorkflowKind, ...]
    commitment: SymbolicCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    replacement_plan: str
    exit_condition: str
    commitment: SymbolicCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicCapabilityCommitment:
    capability_id: str
    display_name: str
    commitment: SymbolicCommitmentLevel
    current_stage: SymbolicStage
    review_stage: SymbolicStage
    required_workflows: Tuple[SymbolicWorkflowKind, ...]
    frozen_objects: Tuple[str, ...]
    supporting_assets: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    user_roles: Tuple[str, ...]
    delivery_categories: Tuple[SymbolicDeliveryCategory, ...]
    review_rule: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicStageMilestone:
    stage: SymbolicStage
    focus: str
    exit_criteria: Tuple[str, ...]
    blocked_by: Tuple[str, ...]
    promotion_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicStatusDescriptor:
    status_name: str
    diagnostic_tag: str
    severity: DiagnosticSeverity
    default_message: str
    status_code: Optional[int] = None

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicDeliveryAssetDigest:
    asset_path: str
    sha256: str
    commitment: SymbolicCommitmentLevel
    delivery_categories: Tuple[SymbolicDeliveryCategory, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicCheckedInAssetDrift:
    asset_name: str
    asset_path: str
    drift_kind: str
    generated_sha256: Optional[str]
    checked_in_sha256: Optional[str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFoundationDeliveryAudit:
    packet: str
    stage: SymbolicStage
    schema_version: int
    version_tag: str
    audit_ready: bool
    checked_in_asset_match: bool
    checked_in_asset_drift_count: int
    asset_count: int
    required_delivery_categories: Tuple[SymbolicDeliveryCategory, ...]
    covered_delivery_categories: Tuple[SymbolicDeliveryCategory, ...]
    missing_delivery_categories: Tuple[SymbolicDeliveryCategory, ...]
    asset_digests: Tuple[SymbolicDeliveryAssetDigest, ...]
    checked_in_asset_drifts: Tuple[SymbolicCheckedInAssetDrift, ...]
    capability_commitment_ids: Tuple[str, ...]
    stage_ids: Tuple[SymbolicStage, ...]
    foundation_packet_asset: str
    foundation_snapshot_asset: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicResultObjectPackage:
    package_id: SymbolicAssetPackageKind
    asset_path: str
    frozen_objects: Tuple[str, ...]
    expression_object: SymbolicExpressionObject
    node_tag_table: Tuple[SymbolicNodeTagTableEntry, ...]
    shared_subexpression_index: SymbolicSharedSubexpressionIndex
    ir_version_descriptor: SymbolicIrVersionDescriptor
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicRuleRewriteCachePackage:
    package_id: SymbolicAssetPackageKind
    asset_path: str
    frozen_objects: Tuple[str, ...]
    expression_text: str
    normalized_expression_text: str
    expression_object: SymbolicExpressionObject
    node_tag_table: Tuple[SymbolicNodeTagTableEntry, ...]
    ir_version_descriptor: SymbolicIrVersionDescriptor
    selected_strategy: str
    rewrite_rules: Tuple[str, ...]
    shared_subexpression_index: SymbolicSharedSubexpressionIndex
    reusable_cache_keys: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicHybridSamplePackage:
    package_id: SymbolicAssetPackageKind
    asset_path: str
    frozen_objects: Tuple[str, ...]
    expression_object: SymbolicExpressionObject
    node_tag_table: Tuple[SymbolicNodeTagTableEntry, ...]
    shared_subexpression_index: SymbolicSharedSubexpressionIndex
    ir_version_descriptor: SymbolicIrVersionDescriptor
    numeric_bindings: Mapping[str, float]
    numeric_preview: Optional[float]
    acceptance_sample_id: str
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicWorkspaceEntry:
    frozen_objects: Tuple[str, ...]
    expression_object: SymbolicExpressionObject
    node_tag_table: Tuple[SymbolicNodeTagTableEntry, ...]
    shared_subexpression_index: SymbolicSharedSubexpressionIndex
    ir_version_descriptor: SymbolicIrVersionDescriptor
    acceptance_gate: SymbolicAcceptanceGate
    acceptance_report: SymbolicAcceptanceReport
    acceptance_sample_id: Optional[str]
    workflow_contract: SymbolicWorkflowContract
    primary_asset_pack: SymbolicFormalAssetPack
    desktop_shell_entry: str
    scheduler_entry: str
    project_space_entry: str
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    status: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFoundationPacket:
    packet: str
    stage: SymbolicStage
    surface_packet: PythonSurfaceBackendPacket
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    ir_version_descriptor: SymbolicIrVersionDescriptor
    formal_objects: Tuple[SymbolicFormalObject, ...]
    formal_asset_packs: Tuple[SymbolicFormalAssetPack, ...]
    workflows: Tuple[SymbolicWorkflowContract, ...]
    acceptance_gate: SymbolicAcceptanceGate
    acceptance_samples: Tuple[SymbolicAcceptanceSample, ...]
    template_assets: Tuple[SymbolicTemplateAsset, ...]
    hardware_paths: Tuple[SymbolicHardwarePath, ...]
    external_bridges: Tuple[SymbolicExternalBridge, ...]
    capability_commitments: Tuple[SymbolicCapabilityCommitment, ...]
    stage_milestones: Tuple[SymbolicStageMilestone, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    workspace_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    delivery_audit_asset: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicAcceptanceEvaluation:
    sample: SymbolicAcceptanceSample
    workflow_id: SymbolicWorkflowKind
    asset_pack_id: SymbolicAssetPackageKind
    asset_path: str
    expression_object: SymbolicExpressionObject
    acceptance_report: SymbolicAcceptanceReport
    workspace_targets: Tuple[str, ...]
    workspace_status: str
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFoundationFreezeSnapshot:
    packet: str
    stage: SymbolicStage
    schema_version: int
    version_tag: str
    foundation_ready: bool
    surface_packet: PythonSurfaceBackendPacket
    acceptance_gate: SymbolicAcceptanceGate
    evaluations: Tuple[SymbolicAcceptanceEvaluation, ...]
    evaluation_count: int
    passed_evaluation_count: int
    functionality_pass_count: int
    stability_pass_count: int
    performance_pass_count: int
    minimum_functionality_score: float
    minimum_stability_score: float
    minimum_performance_score: float
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    formal_object_ids: Tuple[str, ...]
    formal_asset_pack_ids: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    template_asset_ids: Tuple[str, ...]
    external_bridge_ids: Tuple[str, ...]
    capability_commitment_ids: Tuple[str, ...]
    stage_milestones: Tuple[SymbolicStageMilestone, ...]
    delivery_audit_asset: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFirstUsableWorkflowProfile:
    capability_id: str
    display_name: str
    stage: SymbolicStage
    workflow_id: SymbolicWorkflowKind
    primary_asset_kind: SymbolicAssetPackageKind
    primary_asset_path: str
    acceptance_sample_id: str
    capability_asset_path: str
    reusable_asset_paths: Tuple[str, ...]
    supporting_asset_paths: Tuple[str, ...]
    review_rule: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFirstUsableWorkflowCapability:
    capability_id: str
    display_name: str
    asset_path: str
    stage: SymbolicStage
    workflow_id: SymbolicWorkflowKind
    primary_asset_kind: SymbolicAssetPackageKind
    acceptance_sample: SymbolicAcceptanceSample
    primary_asset_pack: SymbolicFormalAssetPack
    primary_asset_payload: Mapping[str, Any]
    workspace_entry: SymbolicWorkspaceEntry
    reusable_asset_paths: Tuple[str, ...]
    supporting_asset_paths: Tuple[str, ...]
    review_rule: str
    ready_for_public_reuse: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicFirstUsablePacket:
    packet: str
    stage: SymbolicStage
    schema_version: int
    version_tag: str
    foundation_ready: bool
    first_usable_ready: bool
    surface_packet: PythonSurfaceBackendPacket
    capabilities: Tuple[SymbolicFirstUsableWorkflowCapability, ...]
    capability_count: int
    ready_capability_count: int
    capability_ids: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    supporting_asset_paths: Tuple[str, ...]
    stage_milestone: Optional[SymbolicStageMilestone]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicCrossModulePacket:
    packet: str
    stage: SymbolicStage
    schema_version: int
    version_tag: str
    foundation_ready: bool
    first_usable_ready: bool
    workspace_routing_ready: bool
    project_space_asset_reuse_ready: bool
    external_bridge_retirement_ready: bool
    cross_module_ready: bool
    surface_packet: PythonSurfaceBackendPacket
    workspace_entry: SymbolicWorkspaceEntry
    review_commitments: Tuple[SymbolicCapabilityCommitment, ...]
    review_commitment_count: int
    review_commitment_ids: Tuple[str, ...]
    shared_integration_targets: Tuple[str, ...]
    project_space_asset_paths: Tuple[str, ...]
    active_external_bridge_ids: Tuple[str, ...]
    stage_milestone: Optional[SymbolicStageMilestone]
    supporting_asset_paths: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicPerformanceClosurePacket:
    packet: str
    stage: SymbolicStage
    schema_version: int
    version_tag: str
    foundation_ready: bool
    first_usable_ready: bool
    cross_module_ready: bool
    review_ready: bool
    performance_closure_ready: bool
    surface_packet: PythonSurfaceBackendPacket
    review_commitments: Tuple[SymbolicCapabilityCommitment, ...]
    review_commitment_count: int
    review_commitment_ids: Tuple[str, ...]
    hardware_paths: Tuple[SymbolicHardwarePath, ...]
    hardware_path_count: int
    evaluation_ready_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    gain_evidence_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    promotion_ready_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    promoted_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    deferred_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    workflow_ids: Tuple[SymbolicWorkflowKind, ...]
    long_regression_window: int
    regression_window_green: bool
    user_visible_gain_evidence: bool
    performance_profile_asset: str
    stage_milestone: Optional[SymbolicStageMilestone]
    supporting_asset_paths: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicHardwarePromotionEvaluation:
    packet: str
    stage: SymbolicStage
    asset_path: str
    frozen_objects: Tuple[str, ...]
    hardware_paths: Tuple[SymbolicHardwarePath, ...]
    path_evaluations: Tuple[SymbolicHardwarePathEvaluation, ...]
    evaluation_ready_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    gain_evidence_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    promotion_ready_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    blocked_path_ids: Tuple[SymbolicHardwarePathKind, ...]
    regression_window_green: bool
    minimum_performance_score: float
    runtime_alignment: Tuple[str, ...]
    workflow_contracts: Tuple[SymbolicWorkflowContract, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicTeachingSampleAsset:
    asset_path: str
    frozen_objects: Tuple[str, ...]
    sample: SymbolicAcceptanceSample
    acceptance_gate: SymbolicAcceptanceGate
    acceptance_report: SymbolicAcceptanceReport
    result_object_asset: str
    workspace_entry_asset: str
    literal_semantic_probes: Tuple[Mapping[str, Any], ...]
    workspace_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SymbolicResearchSampleAsset:
    asset_path: str
    frozen_objects: Tuple[str, ...]
    sample: SymbolicAcceptanceSample
    acceptance_gate: SymbolicAcceptanceGate
    acceptance_report: SymbolicAcceptanceReport
    workspace_status: str
    primary_asset_pack: SymbolicFormalAssetPack
    required_tag_names: Tuple[str, ...]
    required_workflows: Tuple[SymbolicWorkflowKind, ...]
    rule_rewrite_cache_asset: str
    template_assets: Tuple[SymbolicTemplateAsset, ...]
    literal_semantic_probes: Tuple[Mapping[str, Any], ...]
    workflow_contracts: Tuple[SymbolicWorkflowContract, ...]
    workspace_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


_SYMBOLIC_STATUS_BLUEPRINTS = (
    (
        "ok",
        "HALA_SYMBOLIC_STATUS_OK",
        DiagnosticSeverity.INFO,
        "symbolic foundation operation completed successfully",
    ),
    (
        "null_pointer",
        "HALA_RUNTIME_NULL_PTR",
        DiagnosticSeverity.ERROR,
        "symbolic foundation received a null pointer",
    ),
    (
        "invalid_argument",
        "HALA_RUNTIME_INVALID_ARGUMENT",
        DiagnosticSeverity.ERROR,
        "symbolic foundation received an invalid argument",
    ),
    (
        "allocation_failed",
        "HALA_RUNTIME_ALLOCATION_FAILED",
        DiagnosticSeverity.ERROR,
        "symbolic foundation failed to allocate memory",
    ),
    (
        "null_tree",
        "HALA_SYMBOLIC_NULL_TREE",
        DiagnosticSeverity.ERROR,
        "symbolic foundation expected a non-null expression tree",
    ),
    (
        "invalid_tree",
        "HALA_SYMBOLIC_INVALID_TREE",
        DiagnosticSeverity.ERROR,
        "symbolic foundation rejected an invalid expression tree",
    ),
    (
        "index_build_failed",
        "HALA_SYMBOLIC_INDEX_BUILD_FAILED",
        DiagnosticSeverity.ERROR,
        "symbolic foundation failed to build the shared-subexpression index",
    ),
    (
        "index_lookup_failed",
        "HALA_SYMBOLIC_INDEX_LOOKUP_FAILED",
        DiagnosticSeverity.ERROR,
        "symbolic foundation failed to look up the shared-subexpression index",
    ),
    (
        "workflow_error",
        "HALA_SYMBOLIC_WORKFLOW_ERROR",
        DiagnosticSeverity.ERROR,
        "symbolic foundation rejected the requested workflow contract",
    ),
    (
        "asset_package_error",
        "HALA_SYMBOLIC_ASSET_PACKAGE_ERROR",
        DiagnosticSeverity.ERROR,
        "symbolic foundation rejected the requested asset package",
    ),
    (
        "acceptance_sample_error",
        "HALA_SYMBOLIC_ACCEPTANCE_SAMPLE_ERROR",
        DiagnosticSeverity.ERROR,
        "symbolic foundation rejected the requested acceptance sample",
    ),
)


def _symbolic_status_descriptor_from_blueprint(
    status_name: str,
    diagnostic_tag: str,
    severity: DiagnosticSeverity,
    default_message: str,
    *,
    status_code: Optional[int] = None,
) -> SymbolicStatusDescriptor:
    return SymbolicStatusDescriptor(
        status_name=status_name,
        diagnostic_tag=diagnostic_tag,
        severity=severity,
        default_message=default_message,
        status_code=status_code,
    )


def _symbolic_status_catalog_fallback() -> Tuple[SymbolicStatusDescriptor, ...]:
    return tuple(
        _symbolic_status_descriptor_from_blueprint(*blueprint)
        for blueprint in _SYMBOLIC_STATUS_BLUEPRINTS
    )


def _symbolic_status_severity(severity_name: str) -> DiagnosticSeverity:
    try:
        return DiagnosticSeverity(severity_name)
    except ValueError:
        return DiagnosticSeverity.ERROR


class _NativeSymbolicIrVersionDescriptor(ctypes.Structure):
    _fields_ = [
        ("api_version", ctypes.c_uint32),
        ("abi_revision", ctypes.c_uint32),
        ("major", ctypes.c_uint32),
        ("minor", ctypes.c_uint32),
        ("patch", ctypes.c_uint32),
        ("version_string", ctypes.c_char_p),
        ("object_name", ctypes.c_char_p),
        ("stage_name", ctypes.c_char_p),
        ("version_semantics", ctypes.c_char_p),
    ]


class _NativeSymbolicNodeTagTableEntry(ctypes.Structure):
    _fields_ = [
        ("tag", ctypes.c_int32),
        ("tag_name", ctypes.c_char_p),
        ("family_name", ctypes.c_char_p),
        ("min_arity", ctypes.c_int32),
        ("max_arity", ctypes.c_int32),
        ("property_flags", ctypes.c_uint32),
    ]


class _NativeSymbolicWorkflowContract(ctypes.Structure):
    _fields_ = [
        ("kind", ctypes.c_int32),
        ("workflow_name", ctypes.c_char_p),
        ("public_scope", ctypes.c_char_p),
        ("upstream_dependency", ctypes.c_char_p),
        ("downstream_consumer", ctypes.c_char_p),
        ("benchmark_reference", ctypes.c_char_p),
        ("public_commitment", ctypes.c_uint32),
    ]


class _NativeSymbolicAssetPackage(ctypes.Structure):
    _fields_ = [
        ("kind", ctypes.c_int32),
        ("package_name", ctypes.c_char_p),
        ("canonical_path", ctypes.c_char_p),
        ("description", ctypes.c_char_p),
        ("workflow_mask", ctypes.c_uint32),
        ("desktop_shell_visible", ctypes.c_uint32),
        ("scheduler_visible", ctypes.c_uint32),
        ("project_space_visible", ctypes.c_uint32),
    ]


class _NativeSymbolicAcceptanceSample(ctypes.Structure):
    _fields_ = [
        ("sample_name", ctypes.c_char_p),
        ("scenario_name", ctypes.c_char_p),
        ("expression_text", ctypes.c_char_p),
        ("workflow_mask", ctypes.c_uint32),
        ("minimum_node_count", ctypes.c_uint32),
        ("minimum_shared_subexpression_count", ctypes.c_uint32),
        ("minimum_functionality_score", ctypes.c_double),
        ("minimum_stability_score", ctypes.c_double),
        ("minimum_performance_score", ctypes.c_double),
        ("expected_interpretation", ctypes.c_char_p),
    ]


class _NativeSymbolicAcceptanceGate(ctypes.Structure):
    _fields_ = [
        ("gate_name", ctypes.c_char_p),
        ("functionality_floor", ctypes.c_double),
        ("stability_floor", ctypes.c_double),
        ("performance_floor", ctypes.c_double),
        ("long_regression_window", ctypes.c_uint32),
        ("requires_engineer_workflow", ctypes.c_uint32),
        ("requires_researcher_workflow", ctypes.c_uint32),
    ]


class _NativeSymbolicAcceptanceReport(ctypes.Structure):
    _fields_ = [
        ("functionality_score", ctypes.c_double),
        ("stability_score", ctypes.c_double),
        ("performance_score", ctypes.c_double),
        ("functionality_pass", ctypes.c_uint32),
        ("stability_pass", ctypes.c_uint32),
        ("performance_pass", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _NativeSymbolicHardwarePath(ctypes.Structure):
    _fields_ = [
        ("kind", ctypes.c_int32),
        ("path_name", ctypes.c_char_p),
        ("scope_name", ctypes.c_char_p),
        ("promotion_rule", ctypes.c_char_p),
        ("promoted_to_mainline", ctypes.c_uint32),
        ("workflow_mask", ctypes.c_uint32),
    ]


class _NativeSymbolicFormalObject(ctypes.Structure):
    _fields_ = [
        ("object_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
        ("object_mask", ctypes.c_uint32),
        ("workflow_mask", ctypes.c_uint32),
        ("integration_target_mask", ctypes.c_uint32),
        ("schema_version", ctypes.c_uint32),
        ("version_tag", ctypes.c_char_p),
    ]


class _NativeSymbolicFormalAssetPack(ctypes.Structure):
    _fields_ = [
        ("kind", ctypes.c_int32),
        ("display_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
        ("included_object_mask", ctypes.c_uint32),
        ("workflow_mask", ctypes.c_uint32),
        ("integration_target_mask", ctypes.c_uint32),
        ("schema_version", ctypes.c_uint32),
        ("version_tag", ctypes.c_char_p),
    ]


class _NativeSymbolicTemplateAsset(ctypes.Structure):
    _fields_ = [
        ("asset_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("scenario_name", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
        ("workflow_mask", ctypes.c_uint32),
    ]


class _NativeSymbolicExternalBridge(ctypes.Structure):
    _fields_ = [
        ("bridge_id", ctypes.c_char_p),
        ("upstream_name", ctypes.c_char_p),
        ("scope_name", ctypes.c_char_p),
        ("replacement_plan", ctypes.c_char_p),
        ("exit_condition", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
    ]


class _NativeSymbolicCapabilityCommitment(ctypes.Structure):
    _fields_ = [
        ("capability_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("commitment", ctypes.c_int32),
        ("current_stage", ctypes.c_int32),
        ("review_stage", ctypes.c_int32),
        ("workflow_mask", ctypes.c_uint32),
        ("frozen_object_mask", ctypes.c_uint32),
        ("supporting_assets", ctypes.POINTER(ctypes.c_char_p)),
        ("supporting_asset_count", ctypes.c_uint32),
        ("integration_target_mask", ctypes.c_uint32),
        ("user_roles", ctypes.POINTER(ctypes.c_char_p)),
        ("user_role_count", ctypes.c_uint32),
        ("delivery_category_mask", ctypes.c_uint32),
        ("review_rule", ctypes.c_char_p),
    ]


class _NativeSymbolicStageMilestone(ctypes.Structure):
    _fields_ = [
        ("stage", ctypes.c_int32),
        ("focus", ctypes.c_char_p),
        ("exit_criteria", ctypes.POINTER(ctypes.c_char_p)),
        ("exit_criteria_count", ctypes.c_uint32),
        ("blocked_by", ctypes.POINTER(ctypes.c_char_p)),
        ("blocked_by_count", ctypes.c_uint32),
        ("promotion_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("promotion_target_count", ctypes.c_uint32),
    ]


class _NativeSymbolicFirstUsableWorkflowProfile(ctypes.Structure):
    _fields_ = [
        ("capability_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("stage", ctypes.c_int32),
        ("workflow_kind", ctypes.c_int32),
        ("primary_asset_kind", ctypes.c_int32),
        ("primary_asset_path", ctypes.c_char_p),
        ("acceptance_sample_name", ctypes.c_char_p),
        ("capability_asset_path", ctypes.c_char_p),
        ("reusable_asset_paths", ctypes.POINTER(ctypes.c_char_p)),
        ("reusable_asset_path_count", ctypes.c_uint32),
        ("supporting_asset_paths", ctypes.POINTER(ctypes.c_char_p)),
        ("supporting_asset_path_count", ctypes.c_uint32),
        ("review_rule", ctypes.c_char_p),
    ]


def _native_symbolic_workflow_contract_from_struct(
    contract: _NativeSymbolicWorkflowContract,
) -> SymbolicWorkflowContract:
    workflow_id = _native_enum_from_index(
        (
            SymbolicWorkflowKind.MODELING_DOMAIN,
            SymbolicWorkflowKind.PARSE_ASSET_LOAD,
            SymbolicWorkflowKind.RULE_STRATEGY,
        ),
        contract.kind,
    )
    return SymbolicWorkflowContract(
        workflow_id=workflow_id,
        public_scope=_native_decode_string(contract.public_scope),
        upstream_dependency=_native_decode_string(contract.upstream_dependency),
        downstream_consumer=_native_decode_string(contract.downstream_consumer),
        benchmark_reference=_native_decode_string(contract.benchmark_reference),
        public_commitment=bool(contract.public_commitment),
        produced_assets=_native_workflow_produced_assets(workflow_id),
    )


def _native_symbolic_formal_object_from_struct(
    formal_object: _NativeSymbolicFormalObject,
) -> SymbolicFormalObject:
    return SymbolicFormalObject(
        object_id=_native_decode_string(formal_object.object_id),
        display_name=_native_decode_string(formal_object.display_name),
        asset_path=_native_decode_string(formal_object.asset_path),
        commitment=_native_commitment_level(formal_object.commitment),
        required_by_workflows=_native_workflows_from_mask(formal_object.workflow_mask),
        integration_targets=_native_integration_targets_from_mask(
            formal_object.integration_target_mask
        ),
        schema_version=int(formal_object.schema_version),
        version_tag=_native_decode_string(formal_object.version_tag),
    )


def _native_symbolic_formal_asset_pack_from_struct(
    pack: _NativeSymbolicFormalAssetPack,
) -> SymbolicFormalAssetPack:
    return SymbolicFormalAssetPack(
        pack_id=_native_asset_package_kind(pack.kind),
        display_name=_native_decode_string(pack.display_name),
        asset_path=_native_decode_string(pack.asset_path),
        included_objects=_native_frozen_objects_from_mask(pack.included_object_mask),
        integration_targets=_native_integration_targets_from_mask(pack.integration_target_mask),
        workflow_mask=_native_workflows_from_mask(pack.workflow_mask),
        commitment=_native_commitment_level(pack.commitment),
        schema_version=int(pack.schema_version),
        version_tag=_native_decode_string(pack.version_tag),
    )


def _native_symbolic_acceptance_sample_from_struct(
    sample: _NativeSymbolicAcceptanceSample,
) -> SymbolicAcceptanceSample:
    sample_id = _native_decode_string(sample.sample_name)
    return SymbolicAcceptanceSample(
        sample_id=sample_id,
        scenario_name=_native_decode_string(sample.scenario_name),
        expression_text=_native_decode_string(sample.expression_text),
        required_workflows=_native_workflows_from_mask(sample.workflow_mask),
        minimum_node_count=int(sample.minimum_node_count),
        minimum_shared_subexpression_count=int(sample.minimum_shared_subexpression_count),
        minimum_functionality_score=float(sample.minimum_functionality_score),
        minimum_stability_score=float(sample.minimum_stability_score),
        minimum_performance_score=float(sample.minimum_performance_score),
        expected_interpretation=_native_decode_string(sample.expected_interpretation),
        asset_path=_NATIVE_SYMBOLIC_ACCEPTANCE_SAMPLE_ASSETS.get(sample_id, ""),
    )


def _native_symbolic_acceptance_gate_from_struct(
    gate: _NativeSymbolicAcceptanceGate,
) -> SymbolicAcceptanceGate:
    return SymbolicAcceptanceGate(
        gate_id=_native_decode_string(gate.gate_name),
        functionality_floor=float(gate.functionality_floor),
        stability_floor=float(gate.stability_floor),
        performance_floor=float(gate.performance_floor),
        long_regression_window=int(gate.long_regression_window),
        requires_engineer_workflow=bool(gate.requires_engineer_workflow),
        requires_researcher_workflow=bool(gate.requires_researcher_workflow),
    )


def _native_symbolic_acceptance_report_from_struct(
    report: _NativeSymbolicAcceptanceReport,
) -> SymbolicAcceptanceReport:
    failing_dimensions: List[str] = []
    if not bool(report.functionality_pass):
        failing_dimensions.append("functional_completeness")
    if not bool(report.stability_pass):
        failing_dimensions.append("numerical_stability")
    if not bool(report.performance_pass):
        failing_dimensions.append("performance_ceiling")
    return SymbolicAcceptanceReport(
        functionality_score=float(report.functionality_score),
        stability_score=float(report.stability_score),
        performance_score=float(report.performance_score),
        functionality_pass=bool(report.functionality_pass),
        stability_pass=bool(report.stability_pass),
        performance_pass=bool(report.performance_pass),
        passed=int(report.status) == _NATIVE_STATUS_OK and not failing_dimensions,
        failing_dimensions=tuple(failing_dimensions),
        diagnostics=(),
    )


class _NativeSymbolicStatusDescriptor(ctypes.Structure):
    _fields_ = [
        ("status_code", ctypes.c_int32),
        ("status_name", ctypes.c_char_p),
        ("diagnostic_tag", ctypes.c_char_p),
        ("severity_name", ctypes.c_char_p),
        ("default_message", ctypes.c_char_p),
    ]


class _NativeHalaSymContext(ctypes.Structure):
    pass


class _NativeHalaSymExpr(ctypes.Structure):
    pass


class _NativeHalaSymSourceLoc(ctypes.Structure):
    _fields_ = [
        ("line", ctypes.c_uint32),
        ("col", ctypes.c_uint32),
        ("offset", ctypes.c_uint32),
    ]


class _NativeHalaSymParseError(ctypes.Structure):
    _fields_ = [
        ("loc", _NativeHalaSymSourceLoc),
        ("message", ctypes.c_char * 256),
    ]


class _NativeHalaSymParseResult(ctypes.Structure):
    _fields_ = [
        ("expr", ctypes.POINTER(_NativeHalaSymExpr)),
        ("errors", ctypes.POINTER(_NativeHalaSymParseError)),
        ("error_count", ctypes.c_uint32),
        ("error_capacity", ctypes.c_uint32),
    ]


class _NativeSymbolicSharedSubexpressionEntry(ctypes.Structure):
    _fields_ = [
        ("expr", ctypes.POINTER(_NativeHalaSymExpr)),
        ("structural_hash", ctypes.c_uint32),
        ("occurrence_count", ctypes.c_uint32),
        ("subtree_node_count", ctypes.c_uint32),
        ("first_postorder_index", ctypes.c_uint32),
    ]


class _NativeSymbolicSharedSubexpressionIndex(ctypes.Structure):
    _fields_ = [
        ("entries", ctypes.POINTER(_NativeSymbolicSharedSubexpressionEntry)),
        ("bucket_to_entry", ctypes.POINTER(ctypes.c_int32)),
        ("entry_count", ctypes.c_uint32),
        ("entry_capacity", ctypes.c_uint32),
        ("bucket_capacity", ctypes.c_uint32),
        ("shared_entry_count", ctypes.c_uint32),
        ("total_occurrences", ctypes.c_uint32),
        ("max_probe_distance", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _NativeSymbolicExpressionObject(ctypes.Structure):
    _fields_ = [
        ("root", ctypes.POINTER(_NativeHalaSymExpr)),
        ("root_tag", ctypes.c_int32),
        ("ir_version", ctypes.c_uint32),
        ("structural_hash", ctypes.c_uint32),
        ("node_count", ctypes.c_uint32),
        ("edge_count", ctypes.c_uint32),
        ("max_depth", ctypes.c_uint32),
        ("symbol_node_count", ctypes.c_uint32),
        ("numeric_leaf_count", ctypes.c_uint32),
        ("function_node_count", ctypes.c_uint32),
        ("validation_issue_count", ctypes.c_uint32),
        ("undefined_node_count", ctypes.c_uint32),
        ("nonfinite_numeric_count", ctypes.c_uint32),
        ("repeated_subexpression_count", ctypes.c_uint32),
        ("repeated_occurrence_count", ctypes.c_uint32),
        ("accumulated_flags", ctypes.c_uint32),
        ("status", ctypes.c_int32),
        ("object_name", ctypes.c_char_p),
        ("node_tag_table_name", ctypes.c_char_p),
        ("shared_subexpression_index_name", ctypes.c_char_p),
        ("ir_version_name", ctypes.c_char_p),
    ]


class _NativeSymbolicFoundationPacket(ctypes.Structure):
    _fields_ = [
        ("packet_id", ctypes.c_char_p),
        ("stage_name", ctypes.c_char_p),
        ("frozen_objects", ctypes.POINTER(ctypes.c_char_p)),
        ("frozen_object_count", ctypes.c_uint32),
        ("public_capabilities", ctypes.POINTER(ctypes.c_char_p)),
        ("public_capability_count", ctypes.c_uint32),
        ("internal_validation_capabilities", ctypes.POINTER(ctypes.c_char_p)),
        ("internal_validation_capability_count", ctypes.c_uint32),
        ("runtime_alignment", ctypes.POINTER(ctypes.c_char_p)),
        ("runtime_alignment_count", ctypes.c_uint32),
        ("integration_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("integration_target_count", ctypes.c_uint32),
        ("reference_profiles", ctypes.POINTER(ctypes.c_char_p)),
        ("reference_profile_count", ctypes.c_uint32),
        ("ir_version_descriptor", ctypes.POINTER(_NativeSymbolicIrVersionDescriptor)),
        ("formal_objects", ctypes.POINTER(_NativeSymbolicFormalObject)),
        ("formal_object_count", ctypes.c_uint32),
        ("formal_asset_packs", ctypes.POINTER(_NativeSymbolicFormalAssetPack)),
        ("formal_asset_pack_count", ctypes.c_uint32),
        ("workflow_contracts", ctypes.POINTER(_NativeSymbolicWorkflowContract)),
        ("workflow_contract_count", ctypes.c_uint32),
        ("acceptance_gate", ctypes.POINTER(_NativeSymbolicAcceptanceGate)),
        ("acceptance_samples", ctypes.POINTER(_NativeSymbolicAcceptanceSample)),
        ("acceptance_sample_count", ctypes.c_uint32),
        ("template_assets", ctypes.POINTER(_NativeSymbolicTemplateAsset)),
        ("template_asset_count", ctypes.c_uint32),
        ("hardware_paths", ctypes.POINTER(_NativeSymbolicHardwarePath)),
        ("hardware_path_count", ctypes.c_uint32),
        ("external_bridges", ctypes.POINTER(_NativeSymbolicExternalBridge)),
        ("external_bridge_count", ctypes.c_uint32),
        ("capability_commitments", ctypes.POINTER(_NativeSymbolicCapabilityCommitment)),
        ("capability_commitment_count", ctypes.c_uint32),
        ("stage_milestones", ctypes.POINTER(_NativeSymbolicStageMilestone)),
        ("stage_milestone_count", ctypes.c_uint32),
        ("workspace_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("workspace_target_count", ctypes.c_uint32),
        ("delivery_audit_asset_path", ctypes.c_char_p),
    ]


class _NativeSymbolicResultObjectPackage(ctypes.Structure):
    _fields_ = [
        ("package_kind", ctypes.c_int32),
        ("package_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("frozen_objects", ctypes.POINTER(ctypes.c_char_p)),
        ("frozen_object_count", ctypes.c_uint32),
        ("expression_text", ctypes.c_char_p),
        ("normalized_expression_text", ctypes.c_char_p),
        ("expression_object", _NativeSymbolicExpressionObject),
        ("node_tag_table", ctypes.POINTER(_NativeSymbolicNodeTagTableEntry)),
        ("node_tag_table_count", ctypes.c_uint32),
        ("shared_subexpression_index", _NativeSymbolicSharedSubexpressionIndex),
        ("ir_version_descriptor", ctypes.POINTER(_NativeSymbolicIrVersionDescriptor)),
        ("asset_package", ctypes.POINTER(_NativeSymbolicAssetPackage)),
        ("formal_asset_pack", ctypes.POINTER(_NativeSymbolicFormalAssetPack)),
        ("workspace_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("workspace_target_count", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _NativeSymbolicRuleRewriteCachePackage(ctypes.Structure):
    _fields_ = [
        ("package_kind", ctypes.c_int32),
        ("package_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("frozen_objects", ctypes.POINTER(ctypes.c_char_p)),
        ("frozen_object_count", ctypes.c_uint32),
        ("expression_text", ctypes.c_char_p),
        ("normalized_expression_text", ctypes.c_char_p),
        ("expression_object", _NativeSymbolicExpressionObject),
        ("node_tag_table", ctypes.POINTER(_NativeSymbolicNodeTagTableEntry)),
        ("node_tag_table_count", ctypes.c_uint32),
        ("shared_subexpression_index", _NativeSymbolicSharedSubexpressionIndex),
        ("ir_version_descriptor", ctypes.POINTER(_NativeSymbolicIrVersionDescriptor)),
        ("selected_strategy", ctypes.c_char_p),
        ("rewrite_rules", ctypes.POINTER(ctypes.c_char_p)),
        ("rewrite_rule_count", ctypes.c_uint32),
        ("reusable_cache_keys", ctypes.POINTER(ctypes.c_char_p)),
        ("reusable_cache_key_count", ctypes.c_uint32),
        ("asset_package", ctypes.POINTER(_NativeSymbolicAssetPackage)),
        ("formal_asset_pack", ctypes.POINTER(_NativeSymbolicFormalAssetPack)),
        ("workspace_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("workspace_target_count", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _NativeSymbolicHybridSamplePackage(ctypes.Structure):
    _fields_ = [
        ("package_kind", ctypes.c_int32),
        ("package_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("frozen_objects", ctypes.POINTER(ctypes.c_char_p)),
        ("frozen_object_count", ctypes.c_uint32),
        ("expression_text", ctypes.c_char_p),
        ("normalized_expression_text", ctypes.c_char_p),
        ("expression_object", _NativeSymbolicExpressionObject),
        ("node_tag_table", ctypes.POINTER(_NativeSymbolicNodeTagTableEntry)),
        ("node_tag_table_count", ctypes.c_uint32),
        ("shared_subexpression_index", _NativeSymbolicSharedSubexpressionIndex),
        ("ir_version_descriptor", ctypes.POINTER(_NativeSymbolicIrVersionDescriptor)),
        ("numeric_binding_names", ctypes.POINTER(ctypes.c_char_p)),
        ("numeric_binding_values", ctypes.POINTER(ctypes.c_double)),
        ("numeric_binding_count", ctypes.c_uint32),
        ("has_numeric_preview", ctypes.c_uint32),
        ("numeric_preview", ctypes.c_double),
        ("acceptance_sample", ctypes.POINTER(_NativeSymbolicAcceptanceSample)),
        ("acceptance_sample_name", ctypes.c_char_p),
        ("asset_package", ctypes.POINTER(_NativeSymbolicAssetPackage)),
        ("formal_asset_pack", ctypes.POINTER(_NativeSymbolicFormalAssetPack)),
        ("workspace_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("workspace_target_count", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _NativeSymbolicWorkspaceEntry(ctypes.Structure):
    _fields_ = [
        ("expression_object", _NativeSymbolicExpressionObject),
        ("node_tag_table", ctypes.POINTER(_NativeSymbolicNodeTagTableEntry)),
        ("node_tag_table_count", ctypes.c_uint32),
        ("shared_subexpression_index", _NativeSymbolicSharedSubexpressionIndex),
        ("ir_version_descriptor", ctypes.POINTER(_NativeSymbolicIrVersionDescriptor)),
        ("frozen_objects", ctypes.POINTER(ctypes.c_char_p)),
        ("frozen_object_count", ctypes.c_uint32),
        ("acceptance_gate", _NativeSymbolicAcceptanceGate),
        ("acceptance_report", _NativeSymbolicAcceptanceReport),
        ("acceptance_sample", ctypes.POINTER(_NativeSymbolicAcceptanceSample)),
        ("acceptance_sample_name", ctypes.c_char_p),
        ("workflow_contract", ctypes.POINTER(_NativeSymbolicWorkflowContract)),
        ("primary_asset_package", ctypes.POINTER(_NativeSymbolicAssetPackage)),
        ("primary_formal_asset_pack", ctypes.POINTER(_NativeSymbolicFormalAssetPack)),
        ("foundation_packet", ctypes.c_void_p),
        ("desktop_shell_entry", ctypes.c_char_p),
        ("scheduler_entry", ctypes.c_char_p),
        ("project_space_entry", ctypes.c_char_p),
        ("workspace_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("workspace_target_count", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _NativeSymbolicFirstUsableWorkflowCapability(ctypes.Structure):
    _fields_ = [
        ("capability_id", ctypes.c_char_p),
        ("display_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("stage", ctypes.c_int32),
        ("workflow_kind", ctypes.c_int32),
        ("primary_asset_kind", ctypes.c_int32),
        ("acceptance_sample", ctypes.POINTER(_NativeSymbolicAcceptanceSample)),
        ("primary_asset_pack", ctypes.POINTER(_NativeSymbolicFormalAssetPack)),
        ("reusable_asset_paths", ctypes.POINTER(ctypes.c_char_p)),
        ("reusable_asset_path_count", ctypes.c_uint32),
        ("supporting_asset_paths", ctypes.POINTER(ctypes.c_char_p)),
        ("supporting_asset_path_count", ctypes.c_uint32),
        ("review_rule", ctypes.c_char_p),
        ("owned_context", ctypes.POINTER(_NativeHalaSymContext)),
        ("root", ctypes.POINTER(_NativeHalaSymExpr)),
        ("result_object_package", _NativeSymbolicResultObjectPackage),
        ("rule_rewrite_cache_package", _NativeSymbolicRuleRewriteCachePackage),
        ("hybrid_sample_package", _NativeSymbolicHybridSamplePackage),
        ("workspace_entry", _NativeSymbolicWorkspaceEntry),
        ("acceptance_passed", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _NativeSymbolicPerformanceClosurePacket(ctypes.Structure):
    _fields_ = [
        ("packet_id", ctypes.c_char_p),
        ("stage", ctypes.c_int32),
        ("schema_version", ctypes.c_uint32),
        ("version_tag", ctypes.c_char_p),
        ("foundation_ready", ctypes.c_uint32),
        ("first_usable_ready", ctypes.c_uint32),
        ("cross_module_ready", ctypes.c_uint32),
        ("review_ready", ctypes.c_uint32),
        ("performance_closure_ready", ctypes.c_uint32),
        ("evaluation_count", ctypes.c_uint32),
        ("performance_pass_count", ctypes.c_uint32),
        ("minimum_performance_score", ctypes.c_double),
        ("review_commitment_count", ctypes.c_uint32),
        ("hardware_path_count", ctypes.c_uint32),
        ("evaluation_ready_path_count", ctypes.c_uint32),
        ("gain_evidence_path_count", ctypes.c_uint32),
        ("promotion_ready_path_count", ctypes.c_uint32),
        ("promoted_path_count", ctypes.c_uint32),
        ("deferred_path_count", ctypes.c_uint32),
        ("workflow_count", ctypes.c_uint32),
        ("long_regression_window", ctypes.c_uint32),
        ("regression_window_green", ctypes.c_uint32),
        ("user_visible_gain_evidence", ctypes.c_uint32),
        ("performance_profile_asset_path", ctypes.c_char_p),
        ("stage_milestone", ctypes.c_void_p),
        ("status", ctypes.c_int32),
    ]


@dataclass(frozen=True)
class _NativeSymbolicFoundationPacketSnapshot:
    packet_id: str
    stage_name: str
    frozen_object_count: int
    public_capability_count: int
    internal_validation_capability_count: int
    runtime_alignment_count: int
    integration_target_count: int
    reference_profile_count: int
    formal_object_count: int
    formal_asset_pack_count: int
    workflow_contract_count: int
    acceptance_sample_count: int
    template_asset_count: int
    hardware_path_count: int
    external_bridge_count: int
    capability_commitment_count: int
    stage_milestone_count: int
    workspace_targets: Tuple[str, ...]
    delivery_audit_asset_path: str


_NATIVE_STATUS_OK = 0
_NATIVE_SYMBOLIC_INTEGRATION_TARGET_MASKS = (
    (0x0001, _SYMBOLIC_INTEGRATION_TARGETS[0]),
    (0x0002, _SYMBOLIC_INTEGRATION_TARGETS[1]),
    (0x0004, _SYMBOLIC_INTEGRATION_TARGETS[2]),
)
_NATIVE_SYMBOLIC_FORMAL_OBJECT_MASKS = (
    (0x0001, "expression-object"),
    (0x0002, "node-tag-table"),
    (0x0004, "shared-subexpression-index"),
    (0x0008, "ir-version-descriptor"),
)
_NATIVE_SYMBOLIC_TAG_PROPERTY_MASKS = (
    (0x0001, _TAG_PROPERTY_ATOM),
    (0x0002, _TAG_PROPERTY_NUMERIC),
    (0x0004, _TAG_PROPERTY_COMMUTATIVE),
    (0x0008, _TAG_PROPERTY_ASSOCIATIVE),
    (0x0010, _TAG_PROPERTY_COLLECTION),
    (0x0020, _TAG_PROPERTY_PATTERN),
    (0x0040, _TAG_PROPERTY_CALCULUS),
    (0x0080, _TAG_PROPERTY_RELATION),
    (0x0100, _TAG_PROPERTY_LOGIC),
    (0x0200, _TAG_PROPERTY_REWRITE),
    (0x0400, _TAG_PROPERTY_CALLABLE),
    (0x0800, _TAG_PROPERTY_CONTROL),
    (0x1000, _TAG_PROPERTY_PUBLIC),
)
_NATIVE_SYMBOLIC_ACCEPTANCE_SAMPLE_ASSETS = {
    "teaching-shared-binomial": HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET,
    "parser-research-piecewise": HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
    "hybrid-symbolic-numeric-summation": HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
}


def _native_decode_string(value: Any) -> str:
    if value is None:
        return ""
    if isinstance(value, bytes):
        return value.decode("utf-8", errors="replace")
    return str(value)


def _native_decode_string_array(values: Any, count: int) -> Tuple[str, ...]:
    if not values or int(count) <= 0:
        return ()
    return tuple(_native_decode_string(values[index]) for index in range(int(count)))


def _native_enum_from_index(options: Sequence[Enum], index: int) -> Enum:
    index = int(index)
    if index < 0 or index >= len(options):
        raise ValueError(f"native symbolic enum index out of range: {index}")
    return options[index]


def _native_workflows_from_mask(mask: int) -> Tuple[SymbolicWorkflowKind, ...]:
    workflows = (
        SymbolicWorkflowKind.MODELING_DOMAIN,
        SymbolicWorkflowKind.PARSE_ASSET_LOAD,
        SymbolicWorkflowKind.RULE_STRATEGY,
    )
    return tuple(workflow for bit, workflow in enumerate(workflows) if int(mask) & (1 << bit))


def _native_commitment_level(level: int) -> SymbolicCommitmentLevel:
    return _native_enum_from_index(
        (
            SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            SymbolicCommitmentLevel.INTERNAL_VALIDATION,
        ),
        level,
    )


def _native_stage(stage: int) -> SymbolicStage:
    return _native_enum_from_index(
        (
            SymbolicStage.FOUNDATION_FREEZE,
            SymbolicStage.FIRST_USABLE,
            SymbolicStage.CROSS_MODULE,
            SymbolicStage.PERFORMANCE_CLOSURE,
        ),
        stage,
    )


def _native_asset_package_kind(kind: int) -> SymbolicAssetPackageKind:
    return _native_enum_from_index(
        (
            SymbolicAssetPackageKind.RESULT_OBJECT,
            SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            SymbolicAssetPackageKind.HYBRID_SAMPLE,
        ),
        kind,
    )


def _native_workflow_kind_value(kind: SymbolicWorkflowKind) -> int:
    order = (
        SymbolicWorkflowKind.MODELING_DOMAIN,
        SymbolicWorkflowKind.PARSE_ASSET_LOAD,
        SymbolicWorkflowKind.RULE_STRATEGY,
    )
    return order.index(kind)


def _native_asset_package_kind_value(kind: SymbolicAssetPackageKind) -> int:
    order = (
        SymbolicAssetPackageKind.RESULT_OBJECT,
        SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
        SymbolicAssetPackageKind.HYBRID_SAMPLE,
    )
    return order.index(kind)


def _native_hardware_path_kind(kind: int) -> SymbolicHardwarePathKind:
    return _native_enum_from_index(
        (
            SymbolicHardwarePathKind.AVX2_TOKEN_SCAN,
            SymbolicHardwarePathKind.AVX512_PATTERN_BATCH,
            SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK,
        ),
        kind,
    )


def _native_integration_targets_from_mask(mask: int) -> Tuple[str, ...]:
    return tuple(
        target
        for flag, target in _NATIVE_SYMBOLIC_INTEGRATION_TARGET_MASKS
        if int(mask) & flag
    )


def _native_frozen_objects_from_mask(mask: int) -> Tuple[str, ...]:
    return tuple(
        object_name
        for flag, object_name in _NATIVE_SYMBOLIC_FORMAL_OBJECT_MASKS
        if int(mask) & flag
    )


def _native_delivery_categories_from_mask(mask: int) -> Tuple[SymbolicDeliveryCategory, ...]:
    categories = (
        SymbolicDeliveryCategory.FUNCTIONALITY,
        SymbolicDeliveryCategory.PERFORMANCE,
        SymbolicDeliveryCategory.DIAGNOSTICS,
        SymbolicDeliveryCategory.DOCUMENTATION,
        SymbolicDeliveryCategory.TEMPLATES,
        SymbolicDeliveryCategory.PUBLIC_SAMPLES,
    )
    return tuple(category for bit, category in enumerate(categories) if int(mask) & (1 << bit))


def _native_tag_properties(flags: int) -> Tuple[str, ...]:
    return tuple(name for bit, name in _NATIVE_SYMBOLIC_TAG_PROPERTY_MASKS if int(flags) & bit)


@lru_cache(maxsize=1)
def _symbolic_native_lib():
    lib = symbolic_native_library(require="foundation")
    if lib is None:
        return None

    def _configure(name: str, restype: Any, *argtypes: Any) -> None:
        fn = getattr(lib, name)
        fn.restype = restype
        fn.argtypes = list(argtypes)

    try:
        _configure(
            "hala_symbolic_ir_version_descriptor_get",
            ctypes.POINTER(_NativeSymbolicIrVersionDescriptor),
        )
        _configure("hala_symbolic_node_tag_table_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_node_tag_table_get",
            ctypes.POINTER(_NativeSymbolicNodeTagTableEntry),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_workflow_contract_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_workflow_contract_get",
            ctypes.POINTER(_NativeSymbolicWorkflowContract),
            ctypes.c_int32,
        )
        _configure(
            "hala_symbolic_workflow_contract_find",
            ctypes.POINTER(_NativeSymbolicWorkflowContract),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_asset_package_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_asset_package_get",
            ctypes.POINTER(_NativeSymbolicAssetPackage),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_frozen_object_count", ctypes.c_int32)
        _configure("hala_symbolic_frozen_object_get", ctypes.c_char_p, ctypes.c_int32)
        _configure("hala_symbolic_public_capability_count", ctypes.c_int32)
        _configure("hala_symbolic_public_capability_get", ctypes.c_char_p, ctypes.c_int32)
        _configure("hala_symbolic_internal_validation_capability_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_internal_validation_capability_get",
            ctypes.c_char_p,
            ctypes.c_int32,
        )
        _configure("hala_symbolic_runtime_alignment_count", ctypes.c_int32)
        _configure("hala_symbolic_runtime_alignment_get", ctypes.c_char_p, ctypes.c_int32)
        _configure("hala_symbolic_integration_target_count", ctypes.c_int32)
        _configure("hala_symbolic_integration_target_get", ctypes.c_char_p, ctypes.c_int32)
        _configure("hala_symbolic_reference_profile_count", ctypes.c_int32)
        _configure("hala_symbolic_reference_profile_get", ctypes.c_char_p, ctypes.c_int32)
        _configure("hala_symbolic_formal_object_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_formal_object_get",
            ctypes.POINTER(_NativeSymbolicFormalObject),
            ctypes.c_int32,
        )
        _configure(
            "hala_symbolic_formal_object_find",
            ctypes.POINTER(_NativeSymbolicFormalObject),
            ctypes.c_char_p,
        )
        _configure("hala_symbolic_formal_asset_pack_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_formal_asset_pack_get",
            ctypes.POINTER(_NativeSymbolicFormalAssetPack),
            ctypes.c_int32,
        )
        _configure(
            "hala_symbolic_formal_asset_pack_find",
            ctypes.POINTER(_NativeSymbolicFormalAssetPack),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_acceptance_sample_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_acceptance_sample_get",
            ctypes.POINTER(_NativeSymbolicAcceptanceSample),
            ctypes.c_int32,
        )
        _configure(
            "hala_symbolic_acceptance_sample_find",
            ctypes.POINTER(_NativeSymbolicAcceptanceSample),
            ctypes.c_char_p,
        )
        _configure(
            "hala_symbolic_acceptance_gate_default",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicAcceptanceGate),
        )
        _configure("hala_symbolic_hardware_path_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_hardware_path_get",
            ctypes.POINTER(_NativeSymbolicHardwarePath),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_template_asset_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_template_asset_get",
            ctypes.POINTER(_NativeSymbolicTemplateAsset),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_external_bridge_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_external_bridge_get",
            ctypes.POINTER(_NativeSymbolicExternalBridge),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_capability_commitment_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_capability_commitment_get",
            ctypes.POINTER(_NativeSymbolicCapabilityCommitment),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_stage_milestone_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_stage_milestone_get",
            ctypes.POINTER(_NativeSymbolicStageMilestone),
            ctypes.c_int32,
        )
        _configure(
            "hala_symbolic_stage_milestone_find",
            ctypes.POINTER(_NativeSymbolicStageMilestone),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_first_usable_workflow_profile_count", ctypes.c_int32)
        _configure(
            "hala_symbolic_first_usable_workflow_profile_get",
            ctypes.POINTER(_NativeSymbolicFirstUsableWorkflowProfile),
            ctypes.c_int32,
        )
        _configure(
            "hala_symbolic_first_usable_workflow_profile_find",
            ctypes.POINTER(_NativeSymbolicFirstUsableWorkflowProfile),
            ctypes.c_char_p,
        )
        _configure(
            "hala_symbolic_first_usable_workflow_profile_find_by_workflow",
            ctypes.POINTER(_NativeSymbolicFirstUsableWorkflowProfile),
            ctypes.c_int32,
        )
        _configure("hala_symbolic_first_usable_packet_asset_path", ctypes.c_char_p)
        _configure("hala_symbolic_cross_module_packet_asset_path", ctypes.c_char_p)
        _configure("hala_symbolic_performance_closure_packet_asset_path", ctypes.c_char_p)
        _configure("hala_symbolic_workspace_target_count", ctypes.c_int32)
        _configure("hala_symbolic_workspace_target_get", ctypes.c_char_p, ctypes.c_int32)
        _configure("hala_symbolic_foundation_delivery_audit_asset_path", ctypes.c_char_p)
        _configure(
            "hala_symbolic_foundation_packet_get",
            ctypes.POINTER(_NativeSymbolicFoundationPacket),
        )
        _configure(
            "hala_symbolic_result_object_package_init",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicResultObjectPackage),
        )
        _configure(
            "hala_symbolic_result_object_package_build",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicResultObjectPackage),
            ctypes.POINTER(_NativeHalaSymExpr),
            ctypes.c_char_p,
        )
        _configure(
            "hala_symbolic_result_object_package_destroy",
            None,
            ctypes.POINTER(_NativeSymbolicResultObjectPackage),
        )
        _configure(
            "hala_symbolic_rule_rewrite_cache_package_init",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicRuleRewriteCachePackage),
        )
        _configure(
            "hala_symbolic_rule_rewrite_cache_package_build",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicRuleRewriteCachePackage),
            ctypes.POINTER(_NativeHalaSymExpr),
            ctypes.c_char_p,
            ctypes.c_char_p,
            ctypes.POINTER(ctypes.c_char_p),
            ctypes.c_uint32,
        )
        _configure(
            "hala_symbolic_rule_rewrite_cache_package_destroy",
            None,
            ctypes.POINTER(_NativeSymbolicRuleRewriteCachePackage),
        )
        _configure(
            "hala_symbolic_hybrid_sample_package_init",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicHybridSamplePackage),
        )
        _configure(
            "hala_symbolic_hybrid_sample_package_build",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicHybridSamplePackage),
            ctypes.POINTER(_NativeHalaSymExpr),
            ctypes.c_char_p,
            ctypes.c_char_p,
            ctypes.POINTER(ctypes.c_char_p),
            ctypes.POINTER(ctypes.c_double),
            ctypes.c_uint32,
        )
        _configure(
            "hala_symbolic_hybrid_sample_package_destroy",
            None,
            ctypes.POINTER(_NativeSymbolicHybridSamplePackage),
        )
        _configure(
            "hala_symbolic_workspace_entry_init",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicWorkspaceEntry),
        )
        _configure(
            "hala_symbolic_workspace_entry_build",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicWorkspaceEntry),
            ctypes.POINTER(_NativeHalaSymExpr),
            ctypes.c_int32,
            ctypes.c_int32,
        )
        _configure(
            "hala_symbolic_workspace_entry_build_for_sample",
            ctypes.c_int32,
            ctypes.POINTER(_NativeSymbolicWorkspaceEntry),
            ctypes.POINTER(_NativeHalaSymExpr),
            ctypes.c_int32,
            ctypes.c_int32,
            ctypes.c_char_p,
        )
        _configure(
            "hala_symbolic_workspace_entry_destroy",
            None,
            ctypes.POINTER(_NativeSymbolicWorkspaceEntry),
        )
    except AttributeError:
        return None

    return lib


def _configure_native_symbolic_analysis_exports(lib: Any) -> bool:
    try:
        lib.hala_sym_context_create.restype = ctypes.POINTER(_NativeHalaSymContext)
        lib.hala_sym_context_create.argtypes = []
        lib.hala_sym_context_destroy.restype = None
        lib.hala_sym_context_destroy.argtypes = [ctypes.POINTER(_NativeHalaSymContext)]
        lib.hala_sym_parse.restype = _NativeHalaSymParseResult
        lib.hala_sym_parse.argtypes = [
            ctypes.POINTER(_NativeHalaSymContext),
            ctypes.c_char_p,
        ]
        lib.hala_sym_parse_result_free.restype = None
        lib.hala_sym_parse_result_free.argtypes = [
            ctypes.POINTER(_NativeHalaSymContext),
            ctypes.POINTER(_NativeHalaSymParseResult),
        ]
        lib.hala_sym_to_string.restype = ctypes.c_int32
        lib.hala_sym_to_string.argtypes = [
            ctypes.POINTER(_NativeHalaSymContext),
            ctypes.POINTER(_NativeHalaSymExpr),
            ctypes.c_char_p,
            ctypes.c_int32,
        ]
        lib.hala_symbolic_expression_object_init.restype = ctypes.c_int32
        lib.hala_symbolic_expression_object_init.argtypes = [
            ctypes.POINTER(_NativeSymbolicExpressionObject),
            ctypes.POINTER(_NativeHalaSymExpr),
        ]
        lib.hala_symbolic_shared_subexpression_index_init.restype = ctypes.c_int32
        lib.hala_symbolic_shared_subexpression_index_init.argtypes = [
            ctypes.POINTER(_NativeSymbolicSharedSubexpressionIndex),
        ]
        lib.hala_symbolic_shared_subexpression_index_build.restype = ctypes.c_int32
        lib.hala_symbolic_shared_subexpression_index_build.argtypes = [
            ctypes.POINTER(_NativeSymbolicSharedSubexpressionIndex),
            ctypes.POINTER(_NativeHalaSymExpr),
        ]
        lib.hala_symbolic_shared_subexpression_index_destroy.restype = None
        lib.hala_symbolic_shared_subexpression_index_destroy.argtypes = [
            ctypes.POINTER(_NativeSymbolicSharedSubexpressionIndex),
        ]
    except AttributeError:
        return False

    return True


def _configure_native_symbolic_first_usable_capability_exports(lib: Any) -> bool:
    try:
        lib.hala_symbolic_first_usable_workflow_capability_init.restype = (
            ctypes.c_int32
        )
        lib.hala_symbolic_first_usable_workflow_capability_init.argtypes = [
            ctypes.POINTER(_NativeSymbolicFirstUsableWorkflowCapability),
        ]
        lib.hala_symbolic_first_usable_workflow_capability_build.restype = (
            ctypes.c_int32
        )
        lib.hala_symbolic_first_usable_workflow_capability_build.argtypes = [
            ctypes.POINTER(_NativeSymbolicFirstUsableWorkflowCapability),
            ctypes.c_char_p,
        ]
        (
            lib.hala_symbolic_first_usable_workflow_capability_build_by_workflow
        ).restype = ctypes.c_int32
        (
            lib.hala_symbolic_first_usable_workflow_capability_build_by_workflow
        ).argtypes = [
            ctypes.POINTER(_NativeSymbolicFirstUsableWorkflowCapability),
            ctypes.c_int32,
        ]
        lib.hala_symbolic_first_usable_workflow_capability_destroy.restype = None
        lib.hala_symbolic_first_usable_workflow_capability_destroy.argtypes = [
            ctypes.POINTER(_NativeSymbolicFirstUsableWorkflowCapability),
        ]
    except AttributeError:
        return False

    return True


def _configure_native_symbolic_performance_closure_packet_exports(lib: Any) -> bool:
    try:
        lib.hala_symbolic_performance_closure_packet_init.restype = ctypes.c_int32
        lib.hala_symbolic_performance_closure_packet_init.argtypes = [
            ctypes.POINTER(_NativeSymbolicPerformanceClosurePacket),
        ]
        lib.hala_symbolic_performance_closure_packet_build.restype = ctypes.c_int32
        lib.hala_symbolic_performance_closure_packet_build.argtypes = [
            ctypes.POINTER(_NativeSymbolicPerformanceClosurePacket),
        ]
        lib.hala_symbolic_performance_closure_packet_destroy.restype = None
        lib.hala_symbolic_performance_closure_packet_destroy.argtypes = [
            ctypes.POINTER(_NativeSymbolicPerformanceClosurePacket),
        ]
    except AttributeError:
        return False

    return True


def _configure_native_symbolic_status_descriptor_exports(lib: Any) -> bool:
    try:
        lib.hala_symbolic_status_descriptor_count.restype = ctypes.c_int32
        lib.hala_symbolic_status_descriptor_count.argtypes = []
        lib.hala_symbolic_status_descriptor_get.restype = ctypes.POINTER(
            _NativeSymbolicStatusDescriptor
        )
        lib.hala_symbolic_status_descriptor_get.argtypes = [ctypes.c_int32]
    except AttributeError:
        return False

    return True


@lru_cache(maxsize=None)
def _native_symbolic_string_tuple(count_name: str, get_name: str) -> Optional[Tuple[str, ...]]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        count = int(getattr(lib, count_name)())
        getter = getattr(lib, get_name)
        return tuple(_native_decode_string(getter(index)) for index in range(count))
    except Exception:
        return None


def _native_symbolic_struct_tuple(
    count_name: str,
    get_name: str,
    convert: Any,
) -> Optional[Tuple[Any, ...]]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        count = int(getattr(lib, count_name)())
        getter = getattr(lib, get_name)
        items: List[Any] = []
        for index in range(count):
            pointer = getter(index)
            if not pointer:
                return None
            items.append(convert(pointer.contents))
        return tuple(items)
    except Exception:
        return None


def _native_symbolic_struct_find(
    find_name: str,
    key: Any,
    convert: Any,
) -> Optional[Any]:
    lib = _symbolic_native_lib()
    if lib is None or key is None:
        return None

    try:
        pointer = getattr(lib, find_name)(key)
        if not pointer:
            return None
        return convert(pointer.contents)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_symbolic_status_catalog() -> Optional[Tuple[SymbolicStatusDescriptor, ...]]:
    lib = _symbolic_native_lib()
    if lib is None or not _configure_native_symbolic_status_descriptor_exports(lib):
        return None

    return _native_symbolic_struct_tuple(
        "hala_symbolic_status_descriptor_count",
        "hala_symbolic_status_descriptor_get",
        lambda descriptor: SymbolicStatusDescriptor(
            status_name=_native_decode_string(descriptor.status_name),
            diagnostic_tag=_native_decode_string(descriptor.diagnostic_tag),
            severity=_symbolic_status_severity(
                _native_decode_string(descriptor.severity_name)
            ),
            default_message=_native_decode_string(descriptor.default_message),
            status_code=int(descriptor.status_code),
        ),
    )


@lru_cache(maxsize=1)
def _native_symbolic_ir_version_descriptor() -> Optional[SymbolicIrVersionDescriptor]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        pointer = lib.hala_symbolic_ir_version_descriptor_get()
        if not pointer:
            return None
        value = pointer.contents
        return SymbolicIrVersionDescriptor(
            api_version=int(value.api_version),
            abi_revision=int(value.abi_revision),
            major=int(value.major),
            minor=int(value.minor),
            patch=int(value.patch),
            version_string=_native_decode_string(value.version_string),
            object_name=_native_decode_string(value.object_name),
            stage_name=_native_decode_string(value.stage_name),
            version_semantics=_native_decode_string(value.version_semantics),
        )
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_symbolic_frozen_objects() -> Optional[Tuple[str, ...]]:
    return _native_symbolic_string_tuple(
        "hala_symbolic_frozen_object_count",
        "hala_symbolic_frozen_object_get",
    )


@lru_cache(maxsize=1)
def _native_symbolic_public_capabilities() -> Optional[Tuple[str, ...]]:
    return _native_symbolic_string_tuple(
        "hala_symbolic_public_capability_count",
        "hala_symbolic_public_capability_get",
    )


@lru_cache(maxsize=1)
def _native_symbolic_internal_validation_capabilities() -> Optional[Tuple[str, ...]]:
    return _native_symbolic_string_tuple(
        "hala_symbolic_internal_validation_capability_count",
        "hala_symbolic_internal_validation_capability_get",
    )


@lru_cache(maxsize=1)
def _native_symbolic_runtime_alignment() -> Optional[Tuple[str, ...]]:
    return _native_symbolic_string_tuple(
        "hala_symbolic_runtime_alignment_count",
        "hala_symbolic_runtime_alignment_get",
    )


@lru_cache(maxsize=1)
def _native_symbolic_integration_targets() -> Optional[Tuple[str, ...]]:
    return _native_symbolic_string_tuple(
        "hala_symbolic_integration_target_count",
        "hala_symbolic_integration_target_get",
    )


@lru_cache(maxsize=1)
def _native_symbolic_reference_profiles() -> Optional[Tuple[str, ...]]:
    return _native_symbolic_string_tuple(
        "hala_symbolic_reference_profile_count",
        "hala_symbolic_reference_profile_get",
    )


@lru_cache(maxsize=1)
def _native_symbolic_workspace_targets() -> Optional[Tuple[str, ...]]:
    return _native_symbolic_string_tuple(
        "hala_symbolic_workspace_target_count",
        "hala_symbolic_workspace_target_get",
    )


@lru_cache(maxsize=1)
def _native_symbolic_node_tag_table() -> Optional[Tuple[SymbolicNodeTagTableEntry, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_node_tag_table_count",
        "hala_symbolic_node_tag_table_get",
        lambda entry: SymbolicNodeTagTableEntry(
            tag_id=int(entry.tag),
            tag_name=_native_decode_string(entry.tag_name),
            family_name=_native_decode_string(entry.family_name),
            min_arity=int(entry.min_arity),
            max_arity=int(entry.max_arity),
            property_flags=_native_tag_properties(entry.property_flags),
        ),
    )


@lru_cache(maxsize=1)
def _native_symbolic_asset_packages() -> Optional[Tuple[Tuple[SymbolicAssetPackageKind, int], ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_asset_package_count",
        "hala_symbolic_asset_package_get",
        lambda package: (
            _native_asset_package_kind(package.kind),
            int(package.workflow_mask),
        ),
    )


@lru_cache(maxsize=1)
def _native_symbolic_formal_asset_packs() -> Optional[Tuple[SymbolicFormalAssetPack, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_formal_asset_pack_count",
        "hala_symbolic_formal_asset_pack_get",
        _native_symbolic_formal_asset_pack_from_struct,
    )


def _native_workflow_produced_assets(
    workflow_id: SymbolicWorkflowKind,
) -> Tuple[str, ...]:
    asset_packages = _native_symbolic_asset_packages()
    if asset_packages is None:
        return tuple(
            pack.pack_id.value for pack in hala_symbolic_formal_asset_packs() if workflow_id in pack.workflow_mask
        )

    return tuple(
        pack_kind.value
        for pack_kind, workflow_mask in asset_packages
        if workflow_id in _native_workflows_from_mask(workflow_mask)
    )


@lru_cache(maxsize=1)
def _native_symbolic_workflow_contracts() -> Optional[Tuple[SymbolicWorkflowContract, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_workflow_contract_count",
        "hala_symbolic_workflow_contract_get",
        _native_symbolic_workflow_contract_from_struct,
    )


def _native_symbolic_workflow_contract_find(
    workflow_id: SymbolicWorkflowKind | str,
) -> Optional[SymbolicWorkflowContract]:
    try:
        workflow_kind = (
            workflow_id
            if isinstance(workflow_id, SymbolicWorkflowKind)
            else SymbolicWorkflowKind(workflow_id)
        )
    except ValueError:
        return None

    return _native_symbolic_struct_find(
        "hala_symbolic_workflow_contract_find",
        _native_workflow_kind_value(workflow_kind),
        _native_symbolic_workflow_contract_from_struct,
    )


@lru_cache(maxsize=1)
def _native_symbolic_formal_objects() -> Optional[Tuple[SymbolicFormalObject, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_formal_object_count",
        "hala_symbolic_formal_object_get",
        _native_symbolic_formal_object_from_struct,
    )


def _native_symbolic_formal_object_find(
    object_id: str,
) -> Optional[SymbolicFormalObject]:
    if object_id is None:
        return None

    return _native_symbolic_struct_find(
        "hala_symbolic_formal_object_find",
        str(object_id).encode("utf-8"),
        _native_symbolic_formal_object_from_struct,
    )


@lru_cache(maxsize=1)
def _native_symbolic_acceptance_samples() -> Optional[Tuple[SymbolicAcceptanceSample, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_acceptance_sample_count",
        "hala_symbolic_acceptance_sample_get",
        _native_symbolic_acceptance_sample_from_struct,
    )


def _native_symbolic_formal_asset_pack_find(
    pack_id: SymbolicAssetPackageKind | str,
) -> Optional[SymbolicFormalAssetPack]:
    try:
        asset_pack_kind = (
            pack_id
            if isinstance(pack_id, SymbolicAssetPackageKind)
            else SymbolicAssetPackageKind(pack_id)
        )
    except ValueError:
        return None

    return _native_symbolic_struct_find(
        "hala_symbolic_formal_asset_pack_find",
        _native_asset_package_kind_value(asset_pack_kind),
        _native_symbolic_formal_asset_pack_from_struct,
    )


def _native_symbolic_acceptance_sample_find(
    sample_id: str,
) -> Optional[SymbolicAcceptanceSample]:
    if sample_id is None:
        return None

    return _native_symbolic_struct_find(
        "hala_symbolic_acceptance_sample_find",
        str(sample_id).encode("utf-8"),
        _native_symbolic_acceptance_sample_from_struct,
    )


@lru_cache(maxsize=1)
def _native_symbolic_acceptance_gate() -> Optional[SymbolicAcceptanceGate]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        gate = _NativeSymbolicAcceptanceGate()
        status = int(lib.hala_symbolic_acceptance_gate_default(ctypes.byref(gate)))
        if status != _NATIVE_STATUS_OK:
            return None
        return _native_symbolic_acceptance_gate_from_struct(gate)
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_symbolic_hardware_paths() -> Optional[Tuple[SymbolicHardwarePath, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_hardware_path_count",
        "hala_symbolic_hardware_path_get",
        lambda path: SymbolicHardwarePath(
            path_id=_native_hardware_path_kind(path.kind),
            scope_name=_native_decode_string(path.scope_name),
            promotion_rule=_native_decode_string(path.promotion_rule),
            promoted_to_mainline=bool(path.promoted_to_mainline),
            workflows=_native_workflows_from_mask(path.workflow_mask),
        ),
    )


@lru_cache(maxsize=1)
def _native_symbolic_template_assets() -> Optional[Tuple[SymbolicTemplateAsset, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_template_asset_count",
        "hala_symbolic_template_asset_get",
        lambda asset: SymbolicTemplateAsset(
            asset_id=_native_decode_string(asset.asset_id),
            display_name=_native_decode_string(asset.display_name),
            asset_path=_native_decode_string(asset.asset_path),
            scenario_name=_native_decode_string(asset.scenario_name),
            required_workflows=_native_workflows_from_mask(asset.workflow_mask),
            commitment=_native_commitment_level(asset.commitment),
        ),
    )


@lru_cache(maxsize=1)
def _native_symbolic_external_bridges() -> Optional[Tuple[SymbolicExternalBridge, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_external_bridge_count",
        "hala_symbolic_external_bridge_get",
        lambda bridge: SymbolicExternalBridge(
            bridge_id=_native_decode_string(bridge.bridge_id),
            upstream=_native_decode_string(bridge.upstream_name),
            scope=_native_decode_string(bridge.scope_name),
            replacement_plan=_native_decode_string(bridge.replacement_plan),
            exit_condition=_native_decode_string(bridge.exit_condition),
            commitment=_native_commitment_level(bridge.commitment),
        ),
    )


@lru_cache(maxsize=1)
def _native_symbolic_capability_commitments() -> Optional[Tuple[SymbolicCapabilityCommitment, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_capability_commitment_count",
        "hala_symbolic_capability_commitment_get",
        lambda commitment: SymbolicCapabilityCommitment(
            capability_id=_native_decode_string(commitment.capability_id),
            display_name=_native_decode_string(commitment.display_name),
            commitment=_native_commitment_level(commitment.commitment),
            current_stage=_native_stage(commitment.current_stage),
            review_stage=_native_stage(commitment.review_stage),
            required_workflows=_native_workflows_from_mask(commitment.workflow_mask),
            frozen_objects=_native_frozen_objects_from_mask(commitment.frozen_object_mask),
            supporting_assets=_native_decode_string_array(
                commitment.supporting_assets,
                commitment.supporting_asset_count,
            ),
            integration_targets=_native_integration_targets_from_mask(commitment.integration_target_mask),
            user_roles=_native_decode_string_array(commitment.user_roles, commitment.user_role_count),
            delivery_categories=_native_delivery_categories_from_mask(commitment.delivery_category_mask),
            review_rule=_native_decode_string(commitment.review_rule),
        ),
    )


@lru_cache(maxsize=1)
def _native_symbolic_stage_milestones() -> Optional[Tuple[SymbolicStageMilestone, ...]]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_stage_milestone_count",
        "hala_symbolic_stage_milestone_get",
        _native_symbolic_stage_milestone_from_struct,
    )


def _native_symbolic_stage_milestone_from_struct(
    milestone: _NativeSymbolicStageMilestone,
) -> SymbolicStageMilestone:
    return SymbolicStageMilestone(
        stage=_native_stage(milestone.stage),
        focus=_native_decode_string(milestone.focus),
        exit_criteria=_native_decode_string_array(
            milestone.exit_criteria,
            milestone.exit_criteria_count,
        ),
        blocked_by=_native_decode_string_array(
            milestone.blocked_by,
            milestone.blocked_by_count,
        ),
        promotion_targets=_native_decode_string_array(
            milestone.promotion_targets,
            milestone.promotion_target_count,
        ),
    )


def _native_symbolic_stage_milestone_find(
    stage: SymbolicStage | str,
) -> Optional[SymbolicStageMilestone]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        stage_value = _native_stage_value(SymbolicStage(stage))
        milestone = lib.hala_symbolic_stage_milestone_find(stage_value)
        if not milestone:
            return None
        return _native_symbolic_stage_milestone_from_struct(milestone.contents)
    except Exception:
        return None


def _native_symbolic_first_usable_workflow_profile_from_struct(
    profile: _NativeSymbolicFirstUsableWorkflowProfile,
) -> SymbolicFirstUsableWorkflowProfile:
    return SymbolicFirstUsableWorkflowProfile(
        capability_id=_native_decode_string(profile.capability_id),
        display_name=_native_decode_string(profile.display_name),
        stage=_native_stage(profile.stage),
        workflow_id=_native_enum_from_index(
            (
                SymbolicWorkflowKind.MODELING_DOMAIN,
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
            profile.workflow_kind,
        ),
        primary_asset_kind=_native_asset_package_kind(profile.primary_asset_kind),
        primary_asset_path=_native_decode_string(profile.primary_asset_path),
        acceptance_sample_id=_native_decode_string(profile.acceptance_sample_name),
        capability_asset_path=_native_decode_string(profile.capability_asset_path),
        reusable_asset_paths=_native_decode_string_array(
            profile.reusable_asset_paths,
            profile.reusable_asset_path_count,
        ),
        supporting_asset_paths=_native_decode_string_array(
            profile.supporting_asset_paths,
            profile.supporting_asset_path_count,
        ),
        review_rule=_native_decode_string(profile.review_rule),
    )


@lru_cache(maxsize=1)
def _native_symbolic_first_usable_workflow_profiles() -> Optional[
    Tuple[SymbolicFirstUsableWorkflowProfile, ...]
]:
    return _native_symbolic_struct_tuple(
        "hala_symbolic_first_usable_workflow_profile_count",
        "hala_symbolic_first_usable_workflow_profile_get",
        _native_symbolic_first_usable_workflow_profile_from_struct,
    )


def _native_stage_value(stage: SymbolicStage) -> int:
    order = (
        SymbolicStage.FOUNDATION_FREEZE,
        SymbolicStage.FIRST_USABLE,
        SymbolicStage.CROSS_MODULE,
        SymbolicStage.PERFORMANCE_CLOSURE,
    )
    return order.index(stage)


def _native_symbolic_first_usable_workflow_profile_find(
    capability: str | SymbolicWorkflowKind,
) -> Optional[SymbolicFirstUsableWorkflowProfile]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        if isinstance(capability, SymbolicWorkflowKind):
            profile = lib.hala_symbolic_first_usable_workflow_profile_find_by_workflow(
                _native_workflow_kind_value(capability)
            )
        else:
            profile = lib.hala_symbolic_first_usable_workflow_profile_find(
                str(capability).encode("utf-8")
            )
        if not profile:
            return None
        return _native_symbolic_first_usable_workflow_profile_from_struct(
            profile.contents
        )
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_symbolic_foundation_delivery_audit_asset_path() -> Optional[str]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        return _native_decode_string(lib.hala_symbolic_foundation_delivery_audit_asset_path())
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_symbolic_foundation_packet_snapshot() -> Optional[_NativeSymbolicFoundationPacketSnapshot]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        native_packet_ptr = lib.hala_symbolic_foundation_packet_get()
        if not native_packet_ptr:
            return None
        native_packet = native_packet_ptr.contents
        return _NativeSymbolicFoundationPacketSnapshot(
            packet_id=_native_decode_string(native_packet.packet_id),
            stage_name=_native_decode_string(native_packet.stage_name),
            frozen_object_count=int(native_packet.frozen_object_count),
            public_capability_count=int(native_packet.public_capability_count),
            internal_validation_capability_count=int(
                native_packet.internal_validation_capability_count
            ),
            runtime_alignment_count=int(native_packet.runtime_alignment_count),
            integration_target_count=int(native_packet.integration_target_count),
            reference_profile_count=int(native_packet.reference_profile_count),
            formal_object_count=int(native_packet.formal_object_count),
            formal_asset_pack_count=int(native_packet.formal_asset_pack_count),
            workflow_contract_count=int(native_packet.workflow_contract_count),
            acceptance_sample_count=int(native_packet.acceptance_sample_count),
            template_asset_count=int(native_packet.template_asset_count),
            hardware_path_count=int(native_packet.hardware_path_count),
            external_bridge_count=int(native_packet.external_bridge_count),
            capability_commitment_count=int(native_packet.capability_commitment_count),
            stage_milestone_count=int(native_packet.stage_milestone_count),
            workspace_targets=_native_decode_string_array(
                native_packet.workspace_targets,
                native_packet.workspace_target_count,
            ),
            delivery_audit_asset_path=_native_decode_string(
                native_packet.delivery_audit_asset_path
            ),
        )
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_symbolic_cross_module_packet_asset_path() -> Optional[str]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        return _native_decode_string(lib.hala_symbolic_cross_module_packet_asset_path())
    except Exception:
        return None


@lru_cache(maxsize=1)
def _native_symbolic_performance_closure_packet_asset_path() -> Optional[str]:
    lib = _symbolic_native_lib()
    if lib is None:
        return None

    try:
        return _native_decode_string(lib.hala_symbolic_performance_closure_packet_asset_path())
    except Exception:
        return None


def _native_symbolic_expression_text_input(
    expr: Any,
    expression_text: Optional[str],
) -> Optional[Tuple[str, str]]:
    parse_text = expression_text or (expr if isinstance(expr, str) else None)
    if not isinstance(parse_text, str) or not parse_text:
        return None
    reported_expression_text = expression_text or parse_text
    return parse_text, reported_expression_text


def _native_symbolic_render_expr_text(
    lib: Any,
    ctx: ctypes.POINTER(_NativeHalaSymContext),
    expr: ctypes.POINTER(_NativeHalaSymExpr),
) -> Optional[str]:
    required = int(lib.hala_sym_to_string(ctx, expr, None, 0))
    if required < 0:
        return None
    buffer = ctypes.create_string_buffer(max(required + 1, 1))
    written = int(lib.hala_sym_to_string(ctx, expr, buffer, len(buffer)))
    if written < 0:
        return None
    return buffer.value.decode("utf-8", errors="replace")


def _native_symbolic_root_tag_name(tag_id: int) -> str:
    entry = hala_symbolic_node_tag_table_find(int(tag_id))
    if entry is not None:
        return entry.tag_name
    return f"TAG_{int(tag_id)}"


def _native_symbolic_expression_object_from_struct(
    value: _NativeSymbolicExpressionObject,
    *,
    reported_expression_text: str,
    normalized_expression_text: str,
) -> SymbolicExpressionObject:
    root_tag = _native_symbolic_root_tag_name(value.root_tag)
    payload = {
        "expression_text": reported_expression_text or normalized_expression_text,
        "normalized_expression_text": normalized_expression_text,
        "root_tag": root_tag,
        "ir_version": int(value.ir_version),
        "structural_hash": int(value.structural_hash),
        "node_count": int(value.node_count),
        "edge_count": int(value.edge_count),
        "max_depth": int(value.max_depth),
        "symbol_node_count": int(value.symbol_node_count),
        "numeric_leaf_count": int(value.numeric_leaf_count),
        "function_node_count": int(value.function_node_count),
        "validation_issue_count": int(value.validation_issue_count),
        "undefined_node_count": int(value.undefined_node_count),
        "nonfinite_numeric_count": int(value.nonfinite_numeric_count),
        "repeated_subexpression_count": int(value.repeated_subexpression_count),
        "repeated_occurrence_count": int(value.repeated_occurrence_count),
        "accumulated_flags": (),
        "status": (
            "ok"
            if int(value.status) == _NATIVE_STATUS_OK and root_tag != "UNDEFINED"
            else "invalid_tree"
        ),
        "object_name": _native_decode_string(value.object_name) or "expression-object",
        "node_tag_table_name": _native_decode_string(value.node_tag_table_name) or "node-tag-table",
        "shared_subexpression_index_name": _native_decode_string(value.shared_subexpression_index_name)
        or "shared-subexpression-index",
        "ir_version_name": _native_decode_string(value.ir_version_name) or "ir-version-descriptor",
    }
    base = SymbolicExpressionObject(**payload)
    payload["accumulated_flags"] = _expression_flags(reported_expression_text, base)
    return SymbolicExpressionObject(**payload)


def _native_symbolic_shared_subexpression_index_from_struct(
    lib: Any,
    ctx: ctypes.POINTER(_NativeHalaSymContext),
    value: _NativeSymbolicSharedSubexpressionIndex,
) -> Optional[SymbolicSharedSubexpressionIndex]:
    entries: List[SymbolicSharedSubexpressionEntry] = []
    for index in range(int(value.entry_count)):
        entry = value.entries[index]
        expression_text = _native_symbolic_render_expr_text(lib, ctx, entry.expr)
        if expression_text is None:
            return None
        entries.append(
            SymbolicSharedSubexpressionEntry(
                expression_text=expression_text,
                structural_hash=int(entry.structural_hash),
                occurrence_count=int(entry.occurrence_count),
                subtree_node_count=int(entry.subtree_node_count),
                first_postorder_index=int(entry.first_postorder_index),
            )
        )

    return SymbolicSharedSubexpressionIndex(
        entries=tuple(entries),
        entry_count=int(value.entry_count),
        shared_entry_count=int(value.shared_entry_count),
        total_occurrences=int(value.total_occurrences),
        max_probe_distance=int(value.max_probe_distance),
        status="ok" if int(value.status) == _NATIVE_STATUS_OK else "invalid_tree",
    )


@lru_cache(maxsize=256)
def _native_symbolic_analysis_bundle_for_text(
    parse_text: str,
    reported_expression_text: str,
) -> Optional[Tuple[SymbolicExpressionObject, SymbolicSharedSubexpressionIndex]]:
    lib = _symbolic_native_lib()
    if lib is None or not _configure_native_symbolic_analysis_exports(lib):
        return None

    ctx = lib.hala_sym_context_create()
    if not ctx:
        return None

    parse_result = _NativeHalaSymParseResult()
    native_index = _NativeSymbolicSharedSubexpressionIndex()

    try:
        parse_result = lib.hala_sym_parse(ctx, parse_text.encode("utf-8"))
        if not parse_result.expr or int(parse_result.error_count) != 0:
            return None

        normalized_expression_text = _native_symbolic_render_expr_text(
            lib,
            ctx,
            parse_result.expr,
        )
        if normalized_expression_text is None:
            return None

        native_object = _NativeSymbolicExpressionObject()
        status = int(
            lib.hala_symbolic_expression_object_init(
                ctypes.byref(native_object),
                parse_result.expr,
            )
        )
        if status != _NATIVE_STATUS_OK:
            return None

        status = int(lib.hala_symbolic_shared_subexpression_index_init(ctypes.byref(native_index)))
        if status != _NATIVE_STATUS_OK:
            return None

        try:
            status = int(
                lib.hala_symbolic_shared_subexpression_index_build(
                    ctypes.byref(native_index),
                    parse_result.expr,
                )
            )
            if status != _NATIVE_STATUS_OK:
                return None

            shared_index = _native_symbolic_shared_subexpression_index_from_struct(
                lib,
                ctx,
                native_index,
            )
            if shared_index is None:
                return None
        finally:
            lib.hala_symbolic_shared_subexpression_index_destroy(ctypes.byref(native_index))

        return (
            _native_symbolic_expression_object_from_struct(
                native_object,
                reported_expression_text=reported_expression_text,
                normalized_expression_text=normalized_expression_text,
            ),
            shared_index,
        )
    finally:
        try:
            lib.hala_sym_parse_result_free(ctx, ctypes.byref(parse_result))
        finally:
            lib.hala_sym_context_destroy(ctx)


def _native_symbolic_analysis_bundle(
    expr: Any,
    *,
    expression_text: Optional[str] = None,
) -> Optional[Tuple[SymbolicExpressionObject, SymbolicSharedSubexpressionIndex]]:
    payload = _native_symbolic_expression_text_input(expr, expression_text)
    if payload is None:
        return None
    parse_text, reported_expression_text = payload
    try:
        return _native_symbolic_analysis_bundle_for_text(
            parse_text,
            reported_expression_text,
        )
    except Exception:
        return None


def _native_symbolic_with_parsed_expr(
    parse_text: str,
    reported_expression_text: str,
    build: Any,
) -> Any:
    lib = _symbolic_native_lib()
    if lib is None or not parse_text or not _configure_native_symbolic_analysis_exports(lib):
        return None

    ctx = lib.hala_sym_context_create()
    if not ctx:
        return None

    parse_result = _NativeHalaSymParseResult()
    try:
        parse_result = lib.hala_sym_parse(ctx, parse_text.encode("utf-8"))
        if not parse_result.expr or int(parse_result.error_count) != 0:
            return None
        return build(lib, ctx, parse_result.expr, reported_expression_text)
    finally:
        try:
            lib.hala_sym_parse_result_free(ctx, ctypes.byref(parse_result))
        finally:
            lib.hala_sym_context_destroy(ctx)


def _native_symbolic_result_object_package_from_struct(
    lib: Any,
    ctx: ctypes.POINTER(_NativeHalaSymContext),
    native_package: _NativeSymbolicResultObjectPackage,
    reported_text: str,
) -> Optional[SymbolicResultObjectPackage]:
    expression_text_value = _native_decode_string(native_package.expression_text) or reported_text
    normalized_expression_text = (
        _native_decode_string(native_package.normalized_expression_text)
        or expression_text_value
    )
    shared_index = _native_symbolic_shared_subexpression_index_from_struct(
        lib,
        ctx,
        native_package.shared_subexpression_index,
    )
    if shared_index is None:
        return None

    expression_object = _native_symbolic_expression_object_from_struct(
        native_package.expression_object,
        reported_expression_text=expression_text_value,
        normalized_expression_text=normalized_expression_text,
    )
    diagnostics: List[DiagnosticRecord] = []
    if expression_object.status != "ok":
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_RESULT_OBJECT_INVALID",
                DiagnosticSeverity.WARNING,
                "result object package captured validation issues",
                validation_issue_count=expression_object.validation_issue_count,
            )
        )

    return SymbolicResultObjectPackage(
        package_id=_native_asset_package_kind(native_package.package_kind),
        asset_path=_native_decode_string(native_package.asset_path)
        or HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
        frozen_objects=_native_decode_string_array(
            native_package.frozen_objects,
            native_package.frozen_object_count,
        )
        or hala_symbolic_frozen_objects(),
        expression_object=expression_object,
        node_tag_table=_native_symbolic_node_tag_table() or hala_symbolic_node_tag_table(),
        shared_subexpression_index=shared_index,
        ir_version_descriptor=_native_symbolic_ir_version_descriptor()
        or hala_symbolic_ir_version_descriptor(),
        workspace_targets=_native_decode_string_array(
            native_package.workspace_targets,
            native_package.workspace_target_count,
        )
        or _symbolic_workspace_targets(),
        diagnostics=tuple(diagnostics),
    )


def _native_symbolic_rule_rewrite_cache_package_from_struct(
    lib: Any,
    ctx: ctypes.POINTER(_NativeHalaSymContext),
    native_package: _NativeSymbolicRuleRewriteCachePackage,
    reported_text: str,
    *,
    selected_strategy: str,
) -> Optional[SymbolicRuleRewriteCachePackage]:
    expression_text_value = _native_decode_string(native_package.expression_text) or reported_text
    normalized_expression_text = (
        _native_decode_string(native_package.normalized_expression_text)
        or expression_text_value
    )
    shared_index = _native_symbolic_shared_subexpression_index_from_struct(
        lib,
        ctx,
        native_package.shared_subexpression_index,
    )
    if shared_index is None:
        return None

    expression_object = _native_symbolic_expression_object_from_struct(
        native_package.expression_object,
        reported_expression_text=expression_text_value,
        normalized_expression_text=normalized_expression_text,
    )
    diagnostics: List[DiagnosticRecord] = []
    if shared_index.shared_entry_count == 0:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_RULE_CACHE_NO_SHARED_SUBEXPR",
                DiagnosticSeverity.INFO,
                "rewrite cache package contains no repeated subexpression evidence",
                structural_hash=f"{expression_object.structural_hash:08x}",
            )
        )

    return SymbolicRuleRewriteCachePackage(
        package_id=_native_asset_package_kind(native_package.package_kind),
        asset_path=_native_decode_string(native_package.asset_path)
        or HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
        frozen_objects=_native_decode_string_array(
            native_package.frozen_objects,
            native_package.frozen_object_count,
        )
        or hala_symbolic_frozen_objects(),
        expression_text=expression_text_value,
        normalized_expression_text=normalized_expression_text,
        expression_object=expression_object,
        node_tag_table=_native_symbolic_node_tag_table() or hala_symbolic_node_tag_table(),
        ir_version_descriptor=_native_symbolic_ir_version_descriptor()
        or hala_symbolic_ir_version_descriptor(),
        selected_strategy=_native_decode_string(native_package.selected_strategy)
        or selected_strategy,
        rewrite_rules=_native_decode_string_array(
            native_package.rewrite_rules,
            native_package.rewrite_rule_count,
        ),
        shared_subexpression_index=shared_index,
        reusable_cache_keys=_native_decode_string_array(
            native_package.reusable_cache_keys,
            native_package.reusable_cache_key_count,
        ),
        workspace_targets=_native_decode_string_array(
            native_package.workspace_targets,
            native_package.workspace_target_count,
        )
        or _symbolic_workspace_targets(),
        diagnostics=tuple(diagnostics),
    )


def _native_symbolic_hybrid_sample_package_from_struct(
    lib: Any,
    ctx: ctypes.POINTER(_NativeHalaSymContext),
    native_package: _NativeSymbolicHybridSamplePackage,
    reported_text: str,
) -> Optional[SymbolicHybridSamplePackage]:
    expression_text_value = _native_decode_string(native_package.expression_text) or reported_text
    normalized_expression_text = (
        _native_decode_string(native_package.normalized_expression_text)
        or expression_text_value
    )
    shared_index = _native_symbolic_shared_subexpression_index_from_struct(
        lib,
        ctx,
        native_package.shared_subexpression_index,
    )
    if shared_index is None:
        return None

    expression_object = _native_symbolic_expression_object_from_struct(
        native_package.expression_object,
        reported_expression_text=expression_text_value,
        normalized_expression_text=normalized_expression_text,
    )
    native_bindings = {
        name: float(native_package.numeric_binding_values[index])
        for index, name in enumerate(
            _native_decode_string_array(
                native_package.numeric_binding_names,
                native_package.numeric_binding_count,
            )
        )
    }

    diagnostics: List[DiagnosticRecord] = []
    if native_package.has_numeric_preview == 0 and native_bindings:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_HYBRID_PREVIEW_UNAVAILABLE",
                DiagnosticSeverity.WARNING,
                "hybrid symbolic-numeric sample package could not produce a numeric preview",
                binding_keys=sorted(native_bindings),
            )
        )

    return SymbolicHybridSamplePackage(
        package_id=_native_asset_package_kind(native_package.package_kind),
        asset_path=_native_decode_string(native_package.asset_path)
        or HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
        frozen_objects=_native_decode_string_array(
            native_package.frozen_objects,
            native_package.frozen_object_count,
        )
        or hala_symbolic_frozen_objects(),
        expression_object=expression_object,
        node_tag_table=_native_symbolic_node_tag_table() or hala_symbolic_node_tag_table(),
        shared_subexpression_index=shared_index,
        ir_version_descriptor=_native_symbolic_ir_version_descriptor()
        or hala_symbolic_ir_version_descriptor(),
        numeric_bindings=native_bindings,
        numeric_preview=(
            float(native_package.numeric_preview)
            if native_package.has_numeric_preview
            else None
        ),
        acceptance_sample_id=(
            _native_decode_string(native_package.acceptance_sample_name) or None
        ),
        workspace_targets=_native_decode_string_array(
            native_package.workspace_targets,
            native_package.workspace_target_count,
        )
        or _symbolic_workspace_targets(),
        diagnostics=tuple(diagnostics),
    )


def _native_symbolic_result_object_package(
    expr: Any,
    *,
    expression_text: Optional[str] = None,
) -> Optional[SymbolicResultObjectPackage]:
    payload = _native_symbolic_expression_text_input(expr, expression_text)
    if payload is None:
        return None
    parse_text, reported_expression_text = payload

    def _build(
        lib: Any,
        ctx: ctypes.POINTER(_NativeHalaSymContext),
        root: ctypes.POINTER(_NativeHalaSymExpr),
        reported_text: str,
    ) -> Optional[SymbolicResultObjectPackage]:
        native_package = _NativeSymbolicResultObjectPackage()
        status = int(
            lib.hala_symbolic_result_object_package_build(
                ctypes.byref(native_package),
                root,
                reported_text.encode("utf-8"),
            )
        )
        if status != _NATIVE_STATUS_OK:
            return None

        try:
            return _native_symbolic_result_object_package_from_struct(
                lib,
                ctx,
                native_package,
                reported_text,
            )
        finally:
            lib.hala_symbolic_result_object_package_destroy(ctypes.byref(native_package))

    try:
        return _native_symbolic_with_parsed_expr(
            parse_text,
            reported_expression_text,
            _build,
        )
    except Exception:
        return None


def _native_symbolic_rule_rewrite_cache_package(
    expr: Any,
    *,
    expression_text: Optional[str] = None,
    selected_strategy: str,
    rewrite_rules: Sequence[str],
) -> Optional[SymbolicRuleRewriteCachePackage]:
    payload = _native_symbolic_expression_text_input(expr, expression_text)
    if payload is None:
        return None
    parse_text, reported_expression_text = payload
    effective_strategy = selected_strategy or _SYMBOLIC_DEFAULT_REWRITE_STRATEGY
    effective_rules = tuple(rewrite_rules)
    encoded_rules = tuple(rule.encode("utf-8") for rule in effective_rules)
    rewrite_rule_array = (ctypes.c_char_p * len(encoded_rules))(*encoded_rules)

    def _build(
        lib: Any,
        ctx: ctypes.POINTER(_NativeHalaSymContext),
        root: ctypes.POINTER(_NativeHalaSymExpr),
        reported_text: str,
    ) -> Optional[SymbolicRuleRewriteCachePackage]:
        native_package = _NativeSymbolicRuleRewriteCachePackage()
        status = int(
            lib.hala_symbolic_rule_rewrite_cache_package_build(
                ctypes.byref(native_package),
                root,
                reported_text.encode("utf-8"),
                effective_strategy.encode("utf-8"),
                rewrite_rule_array,
                len(effective_rules),
            )
        )
        if status != _NATIVE_STATUS_OK:
            return None

        try:
            return _native_symbolic_rule_rewrite_cache_package_from_struct(
                lib,
                ctx,
                native_package,
                reported_text,
                selected_strategy=effective_strategy,
            )
        finally:
            lib.hala_symbolic_rule_rewrite_cache_package_destroy(
                ctypes.byref(native_package)
            )

    try:
        return _native_symbolic_with_parsed_expr(
            parse_text,
            reported_expression_text,
            _build,
        )
    except Exception:
        return None


def _native_symbolic_hybrid_sample_package(
    expression_text: str,
    *,
    numeric_bindings: Mapping[str, float],
    sample_id: Optional[str],
) -> Optional[SymbolicHybridSamplePackage]:
    if not expression_text:
        return None

    binding_items = tuple(
        (str(name), float(value)) for name, value in numeric_bindings.items()
    )
    encoded_binding_names = tuple(name.encode("utf-8") for name, _ in binding_items)
    binding_name_array = (ctypes.c_char_p * len(encoded_binding_names))(
        *encoded_binding_names
    )
    binding_value_array = (ctypes.c_double * len(binding_items))(
        *(value for _, value in binding_items)
    )
    sample_name_bytes = sample_id.encode("utf-8") if sample_id else None

    def _build(
        lib: Any,
        ctx: ctypes.POINTER(_NativeHalaSymContext),
        root: ctypes.POINTER(_NativeHalaSymExpr),
        reported_text: str,
    ) -> Optional[SymbolicHybridSamplePackage]:
        native_package = _NativeSymbolicHybridSamplePackage()
        status = int(
            lib.hala_symbolic_hybrid_sample_package_build(
                ctypes.byref(native_package),
                root,
                reported_text.encode("utf-8"),
                sample_name_bytes,
                binding_name_array,
                binding_value_array,
                len(binding_items),
            )
        )
        if status != _NATIVE_STATUS_OK:
            return None

        try:
            return _native_symbolic_hybrid_sample_package_from_struct(
                lib,
                ctx,
                native_package,
                reported_text,
            )
        finally:
            lib.hala_symbolic_hybrid_sample_package_destroy(ctypes.byref(native_package))

    try:
        return _native_symbolic_with_parsed_expr(
            expression_text,
            expression_text,
            _build,
        )
    except Exception:
        return None


def _native_symbolic_first_usable_capability(
    capability: str | SymbolicWorkflowKind,
    *,
    frozen: bool,
    foundation_ready: bool,
) -> Optional[SymbolicFirstUsableWorkflowCapability]:
    lib = _symbolic_native_lib()
    if lib is None or not _configure_native_symbolic_first_usable_capability_exports(lib):
        return None

    resolved_profile = hala_symbolic_first_usable_workflow_profile_find(capability)
    if resolved_profile is None:
        return None

    native_capability = _NativeSymbolicFirstUsableWorkflowCapability()
    init_status = int(
        lib.hala_symbolic_first_usable_workflow_capability_init(
            ctypes.byref(native_capability)
        )
    )
    if init_status != _NATIVE_STATUS_OK:
        return None

    if isinstance(capability, SymbolicWorkflowKind) or (
        str(capability).strip() == resolved_profile.workflow_id.value
    ):
        build_status = int(
            lib.hala_symbolic_first_usable_workflow_capability_build_by_workflow(
                ctypes.byref(native_capability),
                _native_workflow_kind_value(resolved_profile.workflow_id),
            )
        )
    else:
        build_status = int(
            lib.hala_symbolic_first_usable_workflow_capability_build(
                ctypes.byref(native_capability),
                resolved_profile.capability_id.encode("utf-8"),
            )
        )
    if build_status != _NATIVE_STATUS_OK:
        lib.hala_symbolic_first_usable_workflow_capability_destroy(
            ctypes.byref(native_capability)
        )
        return None

    try:
        sample_id = None
        if native_capability.acceptance_sample:
            sample_id = _native_decode_string(
                native_capability.acceptance_sample.contents.sample_name
            )
        sample = _sample_lookup(sample_id) if sample_id else None
        if sample is None:
            return None

        primary_asset_kind = _native_asset_package_kind(
            native_capability.primary_asset_kind
        )
        primary_asset_pack = hala_symbolic_formal_asset_pack_find(primary_asset_kind)
        if primary_asset_pack is None:
            return None

        if primary_asset_kind == SymbolicAssetPackageKind.RESULT_OBJECT:
            payload_object = _native_symbolic_result_object_package_from_struct(
                lib,
                native_capability.owned_context,
                native_capability.result_object_package,
                sample.expression_text,
            )
        elif primary_asset_kind == SymbolicAssetPackageKind.RULE_REWRITE_CACHE:
            payload_object = _native_symbolic_rule_rewrite_cache_package_from_struct(
                lib,
                native_capability.owned_context,
                native_capability.rule_rewrite_cache_package,
                sample.expression_text,
                selected_strategy="default-derivation-strategy",
            )
        elif primary_asset_kind == SymbolicAssetPackageKind.HYBRID_SAMPLE:
            payload_object = _native_symbolic_hybrid_sample_package_from_struct(
                lib,
                native_capability.owned_context,
                native_capability.hybrid_sample_package,
                sample.expression_text,
            )
        else:
            return None

        if payload_object is None:
            return None

        workflow_id = _native_enum_from_index(
            (
                SymbolicWorkflowKind.MODELING_DOMAIN,
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
            native_capability.workflow_kind,
        )
        workspace = hala_symbolic_workspace_entry(
            sample.expression_text,
            workflow_kind=workflow_id,
            asset_kind=primary_asset_kind,
            expression_text=sample.expression_text,
            sample_id=sample.sample_id,
            frozen=frozen,
        )
        ready_for_public_reuse = (
            foundation_ready
            and workspace.status == "ok"
            and bool(native_capability.acceptance_passed)
        )

        diagnostics: List[DiagnosticRecord] = [
            _diagnostic(
                "HALA_SYMBOLIC_FIRST_USABLE_CAPABILITY_BUILT",
                DiagnosticSeverity.INFO,
                "first-usable symbolic workflow capability reuses frozen asset carriers directly",
                capability_id=_native_decode_string(native_capability.capability_id),
                workflow_id=workflow_id.value,
                primary_asset_path=primary_asset_pack.asset_path,
            )
        ]
        if ready_for_public_reuse:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_FIRST_USABLE_CAPABILITY_READY",
                    DiagnosticSeverity.INFO,
                    "first-usable symbolic workflow capability is ready for direct public reuse",
                    capability_id=_native_decode_string(native_capability.capability_id),
                    acceptance_sample_id=sample.sample_id,
                )
            )
        else:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_FIRST_USABLE_CAPABILITY_BLOCKED",
                    DiagnosticSeverity.WARNING,
                    "first-usable symbolic workflow capability is blocked by foundation readiness or workspace acceptance state",
                    capability_id=_native_decode_string(native_capability.capability_id),
                    foundation_ready=foundation_ready,
                    workspace_status=workspace.status,
                    acceptance_passed=bool(native_capability.acceptance_passed),
                )
            )

        return SymbolicFirstUsableWorkflowCapability(
            capability_id=_native_decode_string(native_capability.capability_id),
            display_name=_native_decode_string(native_capability.display_name),
            asset_path=_native_decode_string(native_capability.asset_path),
            stage=_native_stage(native_capability.stage),
            workflow_id=workflow_id,
            primary_asset_kind=primary_asset_kind,
            acceptance_sample=sample,
            primary_asset_pack=primary_asset_pack,
            primary_asset_payload=_plain_value(payload_object),
            workspace_entry=workspace,
            reusable_asset_paths=_native_decode_string_array(
                native_capability.reusable_asset_paths,
                native_capability.reusable_asset_path_count,
            ),
            supporting_asset_paths=_native_decode_string_array(
                native_capability.supporting_asset_paths,
                native_capability.supporting_asset_path_count,
            ),
            review_rule=_native_decode_string(native_capability.review_rule),
            ready_for_public_reuse=ready_for_public_reuse,
            diagnostics=tuple(diagnostics),
        )
    except Exception:
        return None
    finally:
        lib.hala_symbolic_first_usable_workflow_capability_destroy(
            ctypes.byref(native_capability)
        )


def _native_symbolic_performance_closure_packet(
    *,
    frozen: bool,
) -> Optional[SymbolicPerformanceClosurePacket]:
    lib = _symbolic_native_lib()
    if lib is None or not _configure_native_symbolic_performance_closure_packet_exports(
        lib
    ):
        return None

    native_packet = _NativeSymbolicPerformanceClosurePacket()
    init_status = int(
        lib.hala_symbolic_performance_closure_packet_init(
            ctypes.byref(native_packet)
        )
    )
    if init_status != _NATIVE_STATUS_OK:
        return None

    build_status = int(
        lib.hala_symbolic_performance_closure_packet_build(
            ctypes.byref(native_packet)
        )
    )
    if build_status != _NATIVE_STATUS_OK:
        lib.hala_symbolic_performance_closure_packet_destroy(
            ctypes.byref(native_packet)
        )
        return None

    try:
        surface_packet = hala_symbolic_surface_packet(frozen=frozen)
        review_commitments = hala_symbolic_performance_closure_review_commitments()
        hardware_paths = hala_symbolic_hardware_paths()
        hardware_evaluation = hala_symbolic_hardware_promotion_evaluation(
            frozen=frozen
        )
        evaluation_ready_path_ids = hardware_evaluation.evaluation_ready_path_ids
        gain_evidence_path_ids = hardware_evaluation.gain_evidence_path_ids
        promotion_ready_path_ids = hardware_evaluation.promotion_ready_path_ids
        promoted_path_ids = tuple(
            path.path_id for path in hardware_paths if path.promoted_to_mainline
        )
        deferred_path_ids = tuple(
            path.path_id for path in hardware_paths if not path.promoted_to_mainline
        )
        workflow_ids = tuple(
            sorted(
                {
                    workflow
                    for path in hardware_paths
                    for workflow in path.workflows
                },
                key=lambda item: item.value,
            )
        )
        stage_milestone = hala_symbolic_stage_milestone_find(
            SymbolicStage.PERFORMANCE_CLOSURE
        )

        if int(native_packet.review_commitment_count) != len(review_commitments):
            return None
        if int(native_packet.hardware_path_count) != len(hardware_paths):
            return None
        if int(native_packet.evaluation_ready_path_count) != len(
            evaluation_ready_path_ids
        ):
            return None
        if int(native_packet.gain_evidence_path_count) != len(
            gain_evidence_path_ids
        ):
            return None
        if int(native_packet.promotion_ready_path_count) != len(
            promotion_ready_path_ids
        ):
            return None
        if int(native_packet.promoted_path_count) != len(promoted_path_ids):
            return None
        if int(native_packet.deferred_path_count) != len(deferred_path_ids):
            return None
        if int(native_packet.workflow_count) != len(workflow_ids):
            return None

        supporting_asset_paths = tuple(
            sorted(
                {
                    _symbolic_cross_module_packet_asset_path(),
                    HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
                    HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
                    *(
                        asset_path
                        for commitment in review_commitments
                        for asset_path in commitment.supporting_assets
                    ),
                }
            )
        )

        review_ready = bool(native_packet.review_ready)
        regression_window_green = bool(native_packet.regression_window_green)
        user_visible_gain_evidence = bool(
            native_packet.user_visible_gain_evidence
        )
        performance_closure_ready = bool(
            native_packet.performance_closure_ready
        )
        minimum_performance_score = float(native_packet.minimum_performance_score)

        diagnostics: List[DiagnosticRecord] = [
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_BUILT",
                DiagnosticSeverity.INFO,
                "performance-closure symbolic packet collects gated hardware-promotion state above the cross-module layer",
                hardware_path_ids=[path.path_id.value for path in hardware_paths],
                review_commitment_ids=[
                    commitment.capability_id for commitment in review_commitments
                ],
                packet_asset_path=_symbolic_performance_closure_packet_asset_path(),
            )
        ]

        if review_ready:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_REVIEW_READY",
                    DiagnosticSeverity.INFO,
                    "performance-closure review can proceed because cross-module routing is stable and hardware-promotion inputs are present",
                    cross_module_ready=bool(native_packet.cross_module_ready),
                    hardware_path_count=len(hardware_paths),
                    evaluation_ready_path_count=len(evaluation_ready_path_ids),
                )
            )
        else:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_REVIEW_BLOCKED",
                    DiagnosticSeverity.WARNING,
                    "performance-closure review is blocked by missing cross-module readiness, review commitments or hardware-path inventory",
                    cross_module_ready=bool(native_packet.cross_module_ready),
                    review_commitment_count=len(review_commitments),
                    hardware_path_count=len(hardware_paths),
                )
            )

        if user_visible_gain_evidence:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_GAIN_EVIDENCE_PRESENT",
                    DiagnosticSeverity.INFO,
                    "at least one hardware-path review track has recorded user-visible gain evidence",
                    gain_evidence_path_ids=[
                        path_id.value for path_id in gain_evidence_path_ids
                    ],
                )
            )
        else:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_GAIN_EVIDENCE_PENDING",
                    DiagnosticSeverity.WARNING,
                    "review harness coverage exists, but no hardware-path track has recorded user-visible gain evidence yet",
                    evaluation_ready_path_ids=[
                        path_id.value for path_id in evaluation_ready_path_ids
                    ],
                    deferred_path_ids=[path_id.value for path_id in deferred_path_ids],
                )
            )

        if regression_window_green:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_REGRESSION_WINDOW_GREEN",
                    DiagnosticSeverity.INFO,
                    "formal symbolic regression windows remain green for the current performance-closure review state",
                    long_regression_window=int(native_packet.long_regression_window),
                    minimum_performance_score=minimum_performance_score,
                )
            )
        else:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_REGRESSION_WINDOW_BLOCKED",
                    DiagnosticSeverity.WARNING,
                    "performance-closure review is blocked because formal regression windows are not green enough",
                    long_regression_window=int(native_packet.long_regression_window),
                    minimum_performance_score=minimum_performance_score,
                    performance_floor=hala_symbolic_acceptance_gate().performance_floor,
                )
            )

        if performance_closure_ready:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_READY",
                    DiagnosticSeverity.INFO,
                    "performance-closure symbolic packet is ready for end-to-end hardware-promotion review",
                    promotion_ready_path_ids=[
                        path_id.value for path_id in promotion_ready_path_ids
                    ],
                )
            )
        else:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_BLOCKED",
                    DiagnosticSeverity.WARNING,
                    "performance-closure symbolic packet remains blocked until review readiness, gain evidence and regression stability all align",
                    review_ready=review_ready,
                    user_visible_gain_evidence=user_visible_gain_evidence,
                    regression_window_green=regression_window_green,
                )
            )

        return SymbolicPerformanceClosurePacket(
            packet=_native_decode_string(native_packet.packet_id),
            stage=_native_stage(native_packet.stage),
            schema_version=int(native_packet.schema_version),
            version_tag=_native_decode_string(native_packet.version_tag),
            foundation_ready=bool(native_packet.foundation_ready),
            first_usable_ready=bool(native_packet.first_usable_ready),
            cross_module_ready=bool(native_packet.cross_module_ready),
            review_ready=review_ready,
            performance_closure_ready=performance_closure_ready,
            surface_packet=surface_packet,
            review_commitments=review_commitments,
            review_commitment_count=len(review_commitments),
            review_commitment_ids=tuple(
                commitment.capability_id for commitment in review_commitments
            ),
            hardware_paths=hardware_paths,
            hardware_path_count=len(hardware_paths),
            evaluation_ready_path_ids=evaluation_ready_path_ids,
            gain_evidence_path_ids=gain_evidence_path_ids,
            promotion_ready_path_ids=promotion_ready_path_ids,
            promoted_path_ids=promoted_path_ids,
            deferred_path_ids=deferred_path_ids,
            workflow_ids=workflow_ids,
            long_regression_window=int(native_packet.long_regression_window),
            regression_window_green=regression_window_green,
            user_visible_gain_evidence=user_visible_gain_evidence,
            performance_profile_asset=_native_decode_string(
                native_packet.performance_profile_asset_path
            ),
            stage_milestone=stage_milestone,
            supporting_asset_paths=supporting_asset_paths,
            diagnostics=tuple(diagnostics),
        )
    except Exception:
        return None
    finally:
        lib.hala_symbolic_performance_closure_packet_destroy(
            ctypes.byref(native_packet)
        )


def _native_symbolic_workspace_entry_payload(
    expression_text: str,
    *,
    workflow_kind: SymbolicWorkflowKind,
    asset_kind: SymbolicAssetPackageKind,
    sample_id: Optional[str],
) -> Optional[Dict[str, Any]]:
    if not expression_text:
        return None

    workflow_value = _native_workflow_kind_value(workflow_kind)
    asset_value = _native_asset_package_kind_value(asset_kind)
    sample_name_bytes = sample_id.encode("utf-8") if sample_id else None

    def _build(
        lib: Any,
        ctx: ctypes.POINTER(_NativeHalaSymContext),
        root: ctypes.POINTER(_NativeHalaSymExpr),
        reported_text: str,
    ) -> Optional[Dict[str, Any]]:
        native_entry = _NativeSymbolicWorkspaceEntry()
        if sample_name_bytes is None:
            status = int(
                lib.hala_symbolic_workspace_entry_build(
                    ctypes.byref(native_entry),
                    root,
                    workflow_value,
                    asset_value,
                )
            )
        else:
            status = int(
                lib.hala_symbolic_workspace_entry_build_for_sample(
                    ctypes.byref(native_entry),
                    root,
                    workflow_value,
                    asset_value,
                    sample_name_bytes,
                )
            )
        if status != _NATIVE_STATUS_OK:
            return None

        try:
            normalized_expression_text = _native_symbolic_render_expr_text(
                lib,
                ctx,
                root,
            )
            if normalized_expression_text is None:
                return None

            shared_index = _native_symbolic_shared_subexpression_index_from_struct(
                lib,
                ctx,
                native_entry.shared_subexpression_index,
            )
            if shared_index is None:
                return None

            expression_object = _native_symbolic_expression_object_from_struct(
                native_entry.expression_object,
                reported_expression_text=reported_text,
                normalized_expression_text=normalized_expression_text,
            )
            acceptance_sample = (
                _native_symbolic_acceptance_sample_from_struct(
                    native_entry.acceptance_sample.contents
                )
                if native_entry.acceptance_sample
                else None
            )
            workflow_contract = (
                _native_symbolic_workflow_contract_from_struct(
                    native_entry.workflow_contract.contents
                )
                if native_entry.workflow_contract
                else None
            )
            primary_asset_pack = (
                _native_symbolic_formal_asset_pack_from_struct(
                    native_entry.primary_formal_asset_pack.contents
                )
                if native_entry.primary_formal_asset_pack
                else None
            )

            return {
                "frozen_objects": _native_decode_string_array(
                    native_entry.frozen_objects,
                    native_entry.frozen_object_count,
                )
                or hala_symbolic_frozen_objects(),
                "expression_object": expression_object,
                "node_tag_table": _native_symbolic_node_tag_table()
                or hala_symbolic_node_tag_table(),
                "shared_subexpression_index": shared_index,
                "ir_version_descriptor": _native_symbolic_ir_version_descriptor()
                or hala_symbolic_ir_version_descriptor(),
                "acceptance_gate": _native_symbolic_acceptance_gate_from_struct(
                    native_entry.acceptance_gate
                ),
                "acceptance_report": _native_symbolic_acceptance_report_from_struct(
                    native_entry.acceptance_report
                ),
                "acceptance_sample_id": (
                    acceptance_sample.sample_id
                    if acceptance_sample is not None
                    else (
                        _native_decode_string(native_entry.acceptance_sample_name) or None
                    )
                ),
                "workflow_contract": workflow_contract,
                "primary_asset_pack": primary_asset_pack,
                "desktop_shell_entry": _native_decode_string(
                    native_entry.desktop_shell_entry
                )
                or _symbolic_workspace_targets()[0],
                "scheduler_entry": _native_decode_string(native_entry.scheduler_entry)
                or _symbolic_workspace_targets()[1],
                "project_space_entry": _native_decode_string(
                    native_entry.project_space_entry
                )
                or _symbolic_workspace_targets()[2],
                "workspace_targets": _native_decode_string_array(
                    native_entry.workspace_targets,
                    native_entry.workspace_target_count,
                )
                or _symbolic_workspace_targets(),
                "status": "ok" if int(native_entry.status) == _NATIVE_STATUS_OK else "invalid_tree",
            }
        finally:
            lib.hala_symbolic_workspace_entry_destroy(ctypes.byref(native_entry))

    try:
        return _native_symbolic_with_parsed_expr(
            expression_text,
            expression_text,
            _build,
        )
    except Exception:
        return None


def _symbolic_public_capabilities() -> Tuple[str, ...]:
    return _native_symbolic_public_capabilities() or _SYMBOLIC_PUBLIC_CAPABILITIES


def _symbolic_internal_validation_capabilities() -> Tuple[str, ...]:
    return _native_symbolic_internal_validation_capabilities() or _SYMBOLIC_INTERNAL_VALIDATION_CAPABILITIES


def _symbolic_runtime_alignment() -> Tuple[str, ...]:
    return _native_symbolic_runtime_alignment() or _SYMBOLIC_RUNTIME_ALIGNMENT


def _symbolic_integration_targets() -> Tuple[str, ...]:
    return _native_symbolic_integration_targets() or _SYMBOLIC_INTEGRATION_TARGETS


def _symbolic_reference_profiles() -> Tuple[str, ...]:
    return _native_symbolic_reference_profiles() or _SYMBOLIC_REFERENCE_PROFILES


def _symbolic_workspace_targets() -> Tuple[str, ...]:
    native_packet = _native_symbolic_foundation_packet_snapshot()
    if native_packet is not None and native_packet.workspace_targets:
        return native_packet.workspace_targets
    return _native_symbolic_workspace_targets() or _SYMBOLIC_WORKSPACE_TARGETS


def _symbolic_foundation_delivery_audit_asset_path() -> str:
    native_packet = _native_symbolic_foundation_packet_snapshot()
    if native_packet is not None and native_packet.delivery_audit_asset_path:
        return native_packet.delivery_audit_asset_path
    return _native_symbolic_foundation_delivery_audit_asset_path() or HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET


def _symbolic_cross_module_packet_asset_path() -> str:
    return _native_symbolic_cross_module_packet_asset_path() or HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET


def _symbolic_performance_closure_packet_asset_path() -> str:
    return (
        _native_symbolic_performance_closure_packet_asset_path()
        or HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET
    )


@dataclass(frozen=True)
class _CanonicalNode:
    tag_name: str
    payload: Any
    children: Tuple["_CanonicalNode", ...]


@dataclass(frozen=True)
class _ExpressionTextToken:
    kind: str
    value: str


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


def _clamp_unit(value: float) -> float:
    return max(0.0, min(1.0, float(value)))


def _enum_matches(value: Enum, candidate: Any) -> bool:
    if isinstance(candidate, value.__class__):
        return value == candidate
    if isinstance(candidate, str):
        normalized = candidate.strip()
        return normalized == value.value or normalized.upper() == value.name
    return False


def _format_float(value: float) -> str:
    return format(float(value), ".17g")


def _signature_hash(node: _CanonicalNode) -> int:
    digest = hashlib.sha1(repr(node).encode("utf-8")).hexdigest()
    return int(digest[:8], 16)


def _coerce_expr(value: Any) -> Any:
    if isinstance(value, (PureExpr, NamedConstant)):
        return value
    if isinstance(value, bool):
        return PureInteger(int(value))
    if isinstance(value, int):
        return PureInteger(value)
    if isinstance(value, float):
        return PureFloat(value)
    return value


def _func_call_node(name: str, args: Sequence[_CanonicalNode]) -> _CanonicalNode:
    return _CanonicalNode("FUNC_CALL", None, (_CanonicalNode("SYMBOL", name, ()), *tuple(args)))


def _tokenize_expression_text(expression_text: str) -> Tuple[_ExpressionTextToken, ...]:
    tokens: List[_ExpressionTextToken] = []
    index = 0
    length = len(expression_text)

    while index < length:
        current = expression_text[index]

        if current.isspace():
            index += 1
            continue

        if current.isalpha() or current == "_":
            start = index
            index += 1
            while index < length and (expression_text[index].isalnum() or expression_text[index] == "_"):
                index += 1
            tokens.append(_ExpressionTextToken("IDENT", expression_text[start:index]))
            continue

        if current.isdigit() or (current == "." and index + 1 < length and expression_text[index + 1].isdigit()):
            start = index
            has_decimal = current == "."
            has_exponent = False
            index += 1
            while index < length and expression_text[index].isdigit():
                index += 1
            if (
                index < length
                and expression_text[index] == "."
                and (index + 1 >= length or expression_text[index + 1] != ".")
            ):
                has_decimal = True
                index += 1
                while index < length and expression_text[index].isdigit():
                    index += 1
            if index < length and expression_text[index] in "eE":
                exponent_start = index
                has_exponent = True
                index += 1
                if index < length and expression_text[index] in "+-":
                    index += 1
                if index >= length or not expression_text[index].isdigit():
                    raise ValueError(f"invalid exponent in expression text at offset {exponent_start}")
                while index < length and expression_text[index].isdigit():
                    index += 1
            token_kind = "FLOAT" if has_decimal or has_exponent else "INTEGER"
            tokens.append(_ExpressionTextToken(token_kind, expression_text[start:index]))
            continue

        if current in "\"'":
            quote = current
            start = index
            index += 1
            escaped = False
            while index < length:
                if escaped:
                    escaped = False
                    index += 1
                    continue
                if expression_text[index] == "\\":
                    escaped = True
                    index += 1
                    continue
                if expression_text[index] == quote:
                    literal = expression_text[start:index + 1]
                    tokens.append(_ExpressionTextToken("STRING", json.loads(literal)))
                    index += 1
                    break
                index += 1
            else:
                raise ValueError("unterminated string literal in expression text")
            continue

        two_char = expression_text[index:index + 2]
        if two_char in {"<=", ">=", "==", "!=", "&&", "||", ":=", "->", ".."}:
            tokens.append(_ExpressionTextToken("OP", two_char))
            index += 2
            continue

        if current in "+-*/^(),;{}[]<>!:|":
            tokens.append(_ExpressionTextToken("OP", current))
            index += 1
            continue

        raise ValueError(f"unsupported character in expression text: {current!r}")

    tokens.append(_ExpressionTextToken("EOF", "EOF"))
    return tuple(tokens)


def _symbolic_call_node(name: str, args: Sequence[_CanonicalNode]) -> _CanonicalNode:
    lower_name = name.lower()

    if name == "Piecewise":
        return _CanonicalNode("PIECEWISE", None, tuple(args))

    if name in {"Sum", "Product"}:
        range_args: Tuple[_CanonicalNode, ...] = ()
        if len(args) == 2 and args[1].tag_name in {"LIST", "SET", "TUPLE", "SEQUENCE"} and len(args[1].children) == 3:
            range_args = tuple(args[1].children)
        elif len(args) == 4:
            range_args = tuple(args[1:4])
        if range_args:
            return _CanonicalNode("SUM" if name == "Sum" else "PRODUCT", None, (args[0], *range_args))

    if name in {"Integral", "Integrate"}:
        if len(args) == 2:
            if args[1].tag_name in {"LIST", "SET", "TUPLE", "SEQUENCE"} and len(args[1].children) == 3:
                return _CanonicalNode("INTEGRAL", None, (args[0], *tuple(args[1].children)))
            return _CanonicalNode("INTEGRAL", None, (args[0], args[1]))
        if len(args) == 4:
            return _CanonicalNode("INTEGRAL", None, tuple(args[:4]))

    if name == "Limit" and len(args) >= 3:
        return _CanonicalNode("LIMIT", None, tuple(args[:3]))

    if name in {"D", "Derivative"} and len(args) >= 2:
        return _CanonicalNode("DERIVATIVE", None, tuple(args[:3]))

    if name == "Lambda" and len(args) == 2:
        return _CanonicalNode("LAMBDA", None, tuple(args))

    if name == "Eq" and len(args) == 2:
        return _CanonicalNode("EQ", None, tuple(args))

    if lower_name == "set":
        return _CanonicalNode("SET", None, tuple(args))

    if lower_name == "sequence":
        return _CanonicalNode("SEQUENCE", None, tuple(args))

    if lower_name == "compound":
        return _CanonicalNode("COMPOUND", None, tuple(args))

    if lower_name == "range" and len(args) == 2:
        return _CanonicalNode("RANGE", None, tuple(args))

    if lower_name == "implies" and len(args) == 2:
        return _CanonicalNode("IMPLIES", None, tuple(args))

    if lower_name == "conditional" and len(args) == 2:
        return _CanonicalNode("CONDITIONAL", None, tuple(args))

    if lower_name in {"blank", "blanksequence", "blanknullsequence"} and len(args) <= 1:
        tag_name = {
            "blank": "BLANK",
            "blanksequence": "BLANK_SEQ",
            "blanknullsequence": "BLANK_NULL_SEQ",
        }[lower_name]
        child = args[0] if args else _CanonicalNode("UNDEFINED", None, ())
        return _CanonicalNode(tag_name, None, (child,))

    if lower_name == "pattern" and len(args) == 2:
        return _CanonicalNode("PATTERN", None, tuple(args))

    if lower_name == "patterntest" and len(args) == 2:
        return _CanonicalNode("PATTERN_TEST", None, tuple(args))

    builtin_tag = {
        "sin": "SIN",
        "cos": "COS",
        "tan": "TAN",
        "asin": "ASIN",
        "acos": "ACOS",
        "atan": "ATAN",
        "sinh": "SINH",
        "cosh": "COSH",
        "tanh": "TANH",
        "exp": "EXP",
        "log": "LOG",
        "log2": "LOG2",
        "log10": "LOG10",
        "sqrt": "SQRT",
        "cbrt": "CBRT",
        "abs": "ABS",
        "sign": "SIGN",
        "floor": "FLOOR",
        "ceil": "CEIL",
        "round": "ROUND",
    }.get(lower_name)
    if builtin_tag and args:
        return _CanonicalNode(builtin_tag, None, tuple(args))

    return _func_call_node(name, args)


class _ExpressionTextParser:
    def __init__(self, expression_text: str):
        self._tokens = _tokenize_expression_text(expression_text)
        self._index = 0

    def parse(self) -> _CanonicalNode:
        node = self._parse_expression()
        self._expect("EOF")
        return node

    def _current(self) -> _ExpressionTextToken:
        return self._tokens[self._index]

    def _advance(self) -> _ExpressionTextToken:
        token = self._tokens[self._index]
        self._index += 1
        return token

    def _expect(self, value: str) -> _ExpressionTextToken:
        token = self._current()
        if token.value != value:
            raise ValueError(f"expected {value!r}, got {token.value!r}")
        return self._advance()

    def _match(self, *values: str) -> bool:
        if self._current().value in values:
            self._advance()
            return True
        return False

    def _parse_expression(self) -> _CanonicalNode:
        return self._parse_compound()

    def _parse_compound(self) -> _CanonicalNode:
        items = [self._parse_assignment()]
        while self._match(";"):
            if self._current().value in {"EOF", ")", "]", "}", ","}:
                break
            items.append(self._parse_assignment())
        return items[0] if len(items) == 1 else _CanonicalNode("COMPOUND", None, tuple(items))

    def _parse_assignment(self) -> _CanonicalNode:
        node = self._parse_or()
        if self._match("|"):
            self._expect("->")
            return _CanonicalNode("LAMBDA", None, (node, self._parse_assignment()))
        if self._match("="):
            return _CanonicalNode("ASSIGN", None, (node, self._parse_assignment()))
        if self._match(":="):
            return _CanonicalNode("RULE_DELAYED", None, (node, self._parse_assignment()))
        if self._match("->"):
            return _CanonicalNode("RULE", None, (node, self._parse_assignment()))
        return node

    def _parse_or(self) -> _CanonicalNode:
        node = self._parse_and()
        while self._match("||"):
            node = _CanonicalNode("OR", None, (node, self._parse_and()))
        return node

    def _parse_and(self) -> _CanonicalNode:
        node = self._parse_comparison()
        while self._match("&&"):
            node = _CanonicalNode("AND", None, (node, self._parse_comparison()))
        return node

    def _parse_comparison(self) -> _CanonicalNode:
        node = self._parse_range()
        while self._current().value in {"==", "!=", "<", "<=", ">", ">="}:
            operator = self._advance().value
            right = self._parse_range()
            node = _CanonicalNode(
                {
                    "==": "EQ",
                    "!=": "NE",
                    "<": "LT",
                    "<=": "LE",
                    ">": "GT",
                    ">=": "GE",
                }[operator],
                None,
                (node, right),
            )
        return node

    def _parse_range(self) -> _CanonicalNode:
        node = self._parse_addition()
        if self._match(".."):
            node = _CanonicalNode("RANGE", None, (node, self._parse_addition()))
        return node

    def _parse_addition(self) -> _CanonicalNode:
        node = self._parse_multiplication()
        while self._current().value in {"+", "-"}:
            operator = self._advance().value
            right = self._parse_multiplication()
            if operator == "+":
                node = _CanonicalNode("ADD", None, (node, right))
            else:
                node = _CanonicalNode("ADD", None, (node, _CanonicalNode("NEG", None, (right,))))
        return node

    def _parse_multiplication(self) -> _CanonicalNode:
        node = self._parse_unary()
        while self._current().value in {"*", "/"}:
            operator = self._advance().value
            right = self._parse_unary()
            if operator == "*":
                node = _CanonicalNode("MUL", None, (node, right))
            else:
                node = _CanonicalNode("MUL", None, (node, _CanonicalNode("POW", None, (right, _CanonicalNode("INTEGER", -1, ())))))
        return node

    def _parse_power(self) -> _CanonicalNode:
        node = self._parse_postfix()
        if self._match("^"):
            node = _CanonicalNode("POW", None, (node, self._parse_unary()))
        return node

    def _parse_unary(self) -> _CanonicalNode:
        if self._match("-"):
            return _CanonicalNode("NEG", None, (self._parse_unary(),))
        if self._match("!"):
            return _CanonicalNode("NOT", None, (self._parse_unary(),))
        return self._parse_power()

    def _parse_postfix(self) -> _CanonicalNode:
        node = self._parse_primary()
        while True:
            if self._match("("):
                args: List[_CanonicalNode] = []
                if not self._match(")"):
                    args.append(self._parse_expression())
                    while self._match(","):
                        args.append(self._parse_expression())
                    self._expect(")")
                if node.tag_name != "SYMBOL" or not isinstance(node.payload, str):
                    raise ValueError("function call target must be a symbol")
                node = _symbolic_call_node(node.payload, tuple(args))
                continue

            if self._match("["):
                indices: List[_CanonicalNode] = []
                if self._match("]"):
                    raise ValueError("subscript requires at least one index")
                indices.append(self._parse_expression())
                while self._match(","):
                    indices.append(self._parse_expression())
                self._expect("]")
                index_node = (
                    indices[0]
                    if len(indices) == 1
                    else _CanonicalNode("TUPLE", None, tuple(indices))
                )
                node = _func_call_node("Subscript", (node, index_node))
                continue

            return node

    def _parse_primary(self) -> _CanonicalNode:
        token = self._current()

        if token.kind == "INTEGER":
            self._advance()
            return _CanonicalNode("INTEGER", int(token.value), ())

        if token.kind == "FLOAT":
            self._advance()
            return _CanonicalNode("FLOAT", float(token.value), ())

        if token.kind == "STRING":
            self._advance()
            return _CanonicalNode("STRING", token.value, ())

        if token.kind == "IDENT":
            return self._parse_identifier()

        if self._match("("):
            if self._match(")"):
                return _CanonicalNode("TUPLE", None, ())
            first = self._parse_expression()
            if self._match(","):
                items = [first, self._parse_expression()]
                while self._match(","):
                    items.append(self._parse_expression())
                self._expect(")")
                return _CanonicalNode("TUPLE", None, tuple(items))
            self._expect(")")
            return first

        if self._match("["):
            items: List[_CanonicalNode] = []
            if not self._match("]"):
                items.append(self._parse_expression())
                while self._match(","):
                    items.append(self._parse_expression())
                self._expect("]")
            return _CanonicalNode("SEQUENCE", None, tuple(items))

        if self._match("{"):
            items: List[_CanonicalNode] = []
            if not self._match("}"):
                items.append(self._parse_expression())
                while self._match(","):
                    items.append(self._parse_expression())
                self._expect("}")
            return _CanonicalNode("LIST", None, tuple(items))

        raise ValueError(f"unexpected token {token.value!r} in expression text")

    def _parse_identifier(self) -> _CanonicalNode:
        name = self._advance().value

        if name == "True":
            return _CanonicalNode("BOOLEAN", True, ())
        if name == "False":
            return _CanonicalNode("BOOLEAN", False, ())
        if name == "Undefined":
            return _CanonicalNode("UNDEFINED", None, ())
        return _CanonicalNode("SYMBOL", name, ())


def _canonicalize_expression_text(expression_text: str) -> _CanonicalNode:
    return _ExpressionTextParser(expression_text).parse()


def _canonicalize_pure_expr(expr: Any) -> Optional[_CanonicalNode]:
    expr = _coerce_expr(expr)

    if isinstance(expr, PureInteger):
        return _CanonicalNode("INTEGER", int(expr.value), ())
    if isinstance(expr, PureRational):
        return _CanonicalNode("RATIONAL", (int(expr.numerator), int(expr.denominator)), ())
    if isinstance(expr, PureFloat):
        return _CanonicalNode("FLOAT", float(expr.value), ())
    if isinstance(expr, NamedConstant):
        return _CanonicalNode("SYMBOL", expr.name, ())
    if isinstance(expr, PureSymbol):
        return _CanonicalNode("SYMBOL", expr.name, ())
    if isinstance(expr, PureEq):
        return _CanonicalNode("EQ", None, (_canonicalize(expr.lhs), _canonicalize(expr.rhs)))
    if isinstance(expr, Add):
        return _CanonicalNode("ADD", None, (_canonicalize(expr.left), _canonicalize(expr.right)))
    if isinstance(expr, Sub):
        return _CanonicalNode("ADD", None, (_canonicalize(expr.left), _CanonicalNode("NEG", None, (_canonicalize(expr.right),))))
    if isinstance(expr, Mul):
        return _CanonicalNode("MUL", None, (_canonicalize(expr.left), _canonicalize(expr.right)))
    if isinstance(expr, Div):
        return _CanonicalNode(
            "MUL",
            None,
            (
                _canonicalize(expr.left),
                _CanonicalNode("POW", None, (_canonicalize(expr.right), _CanonicalNode("INTEGER", -1, ()))),
            ),
        )
    if isinstance(expr, Pow):
        return _CanonicalNode("POW", None, (_canonicalize(expr.left), _canonicalize(expr.right)))
    if isinstance(expr, Neg):
        return _CanonicalNode("NEG", None, (_canonicalize(expr.arg),))
    if isinstance(expr, PureDerivative):
        return _CanonicalNode("DERIVATIVE", None, (_canonicalize(expr.expr), _canonicalize(expr.var)))
    if isinstance(expr, PureLimit):
        return _CanonicalNode("LIMIT", None, (_canonicalize(expr.expr), _canonicalize(expr.var), _canonicalize(expr.x0)))
    if isinstance(expr, PureSum):
        return _CanonicalNode(
            "SUM",
            None,
            (
                _canonicalize(expr.expr),
                _canonicalize(expr.var),
                _canonicalize(expr.a),
                _canonicalize(expr.b),
            ),
        )
    if isinstance(expr, PureProduct):
        return _CanonicalNode(
            "PRODUCT",
            None,
            (
                _canonicalize(expr.expr),
                _canonicalize(expr.var),
                _canonicalize(expr.a),
                _canonicalize(expr.b),
            ),
        )
    if isinstance(expr, PureIntegral):
        if expr.a is not None and expr.b is not None:
            return _CanonicalNode(
                "INTEGRAL",
                None,
                (
                    _canonicalize(expr.expr),
                    _canonicalize(expr.var),
                    _canonicalize(expr.a),
                    _canonicalize(expr.b),
                ),
            )
        return _CanonicalNode("INTEGRAL", None, (_canonicalize(expr.expr), _canonicalize(expr.var)))
    if isinstance(expr, PureFactorial):
        return _func_call_node("factorial", (_canonicalize(expr.n),))
    if isinstance(expr, Log):
        if expr.base == pure_e or expr.base == pure_E:
            return _CanonicalNode("LOG", None, (_canonicalize(expr.arg),))
        return _func_call_node("log", (_canonicalize(expr.arg), _canonicalize(expr.base)))
    if isinstance(expr, PureFunction):
        func_name = getattr(expr, "func_name", type(expr).__name__).lower()
        tag_name = {
            "sin": "SIN",
            "cos": "COS",
            "tan": "TAN",
            "exp": "EXP",
            "ln": "LOG",
            "sqrt": "SQRT",
            "abs": "ABS",
            "sinh": "SINH",
            "cosh": "COSH",
            "tanh": "TANH",
            "asin": "ASIN",
            "acos": "ACOS",
            "atan": "ATAN",
        }.get(func_name)
        if tag_name:
            return _CanonicalNode(tag_name, None, (_canonicalize(expr.arg),))
        return _func_call_node(func_name, (_canonicalize(expr.arg),))

    return None


def _canonicalize_sympy_expr(expr: Any) -> Optional[_CanonicalNode]:
    type_name = type(expr).__name__
    module_name = type(expr).__module__

    if not module_name.startswith("sympy"):
        return None

    if type_name == "Symbol":
        return _CanonicalNode("SYMBOL", str(expr), ())
    if getattr(expr, "is_NumberSymbol", False):
        return _CanonicalNode("SYMBOL", str(expr), ())
    if getattr(expr, "is_Integer", False):
        return _CanonicalNode("INTEGER", int(expr), ())
    if getattr(expr, "is_Rational", False):
        return _CanonicalNode("RATIONAL", (int(expr.p), int(expr.q)), ())
    if getattr(expr, "is_Float", False):
        return _CanonicalNode("FLOAT", float(expr), ())
    if type_name in {"BooleanTrue", "BooleanFalse"}:
        return _CanonicalNode("BOOLEAN", bool(expr), ())
    if type_name == "Add":
        return _CanonicalNode("ADD", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Mul":
        return _CanonicalNode("MUL", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Pow":
        return _CanonicalNode("POW", None, tuple(_canonicalize(arg) for arg in expr.args[:2]))
    if type_name == "Equality":
        return _CanonicalNode("EQ", None, tuple(_canonicalize(arg) for arg in expr.args[:2]))
    if type_name == "Unequality":
        return _CanonicalNode("NE", None, tuple(_canonicalize(arg) for arg in expr.args[:2]))
    if type_name == "StrictLessThan":
        return _CanonicalNode("LT", None, tuple(_canonicalize(arg) for arg in expr.args[:2]))
    if type_name == "LessThan":
        return _CanonicalNode("LE", None, tuple(_canonicalize(arg) for arg in expr.args[:2]))
    if type_name == "StrictGreaterThan":
        return _CanonicalNode("GT", None, tuple(_canonicalize(arg) for arg in expr.args[:2]))
    if type_name == "GreaterThan":
        return _CanonicalNode("GE", None, tuple(_canonicalize(arg) for arg in expr.args[:2]))
    if type_name == "Tuple":
        return _CanonicalNode("TUPLE", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "FiniteSet":
        return _CanonicalNode("SET", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Piecewise":
        return _CanonicalNode("PIECEWISE", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Derivative":
        return _CanonicalNode("DERIVATIVE", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Integral":
        return _CanonicalNode("INTEGRAL", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Sum":
        return _CanonicalNode("SUM", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Product":
        return _CanonicalNode("PRODUCT", None, tuple(_canonicalize(arg) for arg in expr.args))
    if type_name == "Lambda":
        return _CanonicalNode("LAMBDA", None, tuple(_canonicalize(arg) for arg in expr.args))

    func_name = getattr(getattr(expr, "func", None), "__name__", type_name).lower()
    tag_name = {
        "sin": "SIN",
        "cos": "COS",
        "tan": "TAN",
        "asin": "ASIN",
        "acos": "ACOS",
        "atan": "ATAN",
        "sinh": "SINH",
        "cosh": "COSH",
        "tanh": "TANH",
        "exp": "EXP",
        "log": "LOG" if len(getattr(expr, "args", ())) == 1 else None,
        "sqrt": "SQRT",
        "abs": "ABS",
    }.get(func_name)

    if tag_name:
        return _CanonicalNode(tag_name, None, tuple(_canonicalize(arg) for arg in expr.args))

    if hasattr(expr, "args"):
        return _func_call_node(func_name, tuple(_canonicalize(arg) for arg in expr.args))

    return None


def _canonicalize(expr: Any) -> _CanonicalNode:
    node = _canonicalize_pure_expr(expr)
    if node is not None:
        return node

    node = _canonicalize_sympy_expr(expr)
    if node is not None:
        return node

    expr = _coerce_expr(expr)
    if isinstance(expr, str):
        return _CanonicalNode("STRING", expr, ())
    if expr is None:
        return _CanonicalNode("UNDEFINED", None, ())
    return _CanonicalNode("UNDEFINED", repr(expr), ())


def _canonicalize_input(expr: Any, expression_text: Optional[str] = None) -> _CanonicalNode:
    for candidate in (expression_text, expr if isinstance(expr, str) else None):
        if candidate:
            try:
                return _canonicalize_expression_text(candidate)
            except Exception:
                continue
    return _canonicalize(expr)


def _node_precedence(node: _CanonicalNode) -> int:
    if node.tag_name in {"INTEGER", "RATIONAL", "FLOAT", "COMPLEX", "SYMBOL", "STRING", "BOOLEAN", "UNDEFINED"}:
        return 100
    if node.tag_name == "FUNC_CALL":
        return 90
    if node.tag_name in {"NEG", "NOT"}:
        return 80
    if node.tag_name == "POW":
        return 70
    if node.tag_name == "MUL":
        return 60
    if node.tag_name == "ADD":
        return 50
    if node.tag_name == "RANGE":
        return 45
    if node.tag_name in {"EQ", "NE", "LT", "LE", "GT", "GE"}:
        return 40
    if node.tag_name == "AND":
        return 30
    if node.tag_name == "OR":
        return 20
    if node.tag_name in {"ASSIGN", "RULE", "RULE_DELAYED", "LAMBDA"}:
        return 10
    if node.tag_name == "COMPOUND":
        return 0
    return 10


def _node_text(node: _CanonicalNode, parent_precedence: int = 0) -> str:
    tag_name = node.tag_name

    if tag_name == "INTEGER":
        return str(node.payload)
    if tag_name == "RATIONAL":
        return f"{node.payload[0]}/{node.payload[1]}"
    if tag_name == "FLOAT":
        return _format_float(node.payload)
    if tag_name == "COMPLEX":
        return f"({_format_float(node.payload[0])} + {_format_float(node.payload[1])}*I)"
    if tag_name == "SYMBOL":
        return str(node.payload)
    if tag_name == "STRING":
        return json.dumps(node.payload, ensure_ascii=False)
    if tag_name == "BOOLEAN":
        return "True" if node.payload else "False"
    if tag_name == "UNDEFINED":
        return "Undefined" if node.payload is None else f"Undefined({node.payload})"
    if tag_name == "NEG":
        child = _node_text(node.children[0], _node_precedence(node))
        rendered = f"-{child}"
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "NOT":
        child = _node_text(node.children[0], _node_precedence(node))
        rendered = f"!{child}"
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "ADD":
        rendered = " + ".join(_node_text(child, _node_precedence(node)) for child in node.children)
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "MUL":
        rendered = " * ".join(_node_text(child, _node_precedence(node)) for child in node.children)
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "POW":
        base = _node_text(node.children[0], _node_precedence(node) + 1)
        exponent = _node_text(node.children[1], _node_precedence(node))
        rendered = f"{base}^{exponent}"
        return f"({rendered})" if _node_precedence(node) <= parent_precedence else rendered
    if tag_name in {"EQ", "NE", "LT", "LE", "GT", "GE"}:
        operator = {"EQ": "==", "NE": "!=", "LT": "<", "LE": "<=", "GT": ">", "GE": ">="}[tag_name]
        rendered = f"{_node_text(node.children[0], _node_precedence(node))} {operator} {_node_text(node.children[1], _node_precedence(node))}"
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "RANGE":
        rendered = f"{_node_text(node.children[0], _node_precedence(node))} .. {_node_text(node.children[1], _node_precedence(node))}"
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name in {"AND", "OR"}:
        operator = " && " if tag_name == "AND" else " || "
        rendered = operator.join(_node_text(child, _node_precedence(node)) for child in node.children)
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name in {"ASSIGN", "RULE", "RULE_DELAYED"}:
        operator = {"ASSIGN": "=", "RULE": "->", "RULE_DELAYED": ":="}[tag_name]
        rendered = f"{_node_text(node.children[0], _node_precedence(node))} {operator} {_node_text(node.children[1], _node_precedence(node) - 1)}"
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "COMPOUND":
        rendered = "; ".join(_node_text(child, _node_precedence(node)) for child in node.children)
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "FUNC_CALL" and node.children:
        if (
            len(node.children) == 3
            and node.children[0].tag_name == "SYMBOL"
            and node.children[0].payload == "Subscript"
        ):
            return f"{_node_text(node.children[1], _node_precedence(node))}[{_node_text(node.children[2])}]"
        func_name = _node_text(node.children[0])
        args = ", ".join(_node_text(child) for child in node.children[1:])
        return f"{func_name}({args})"
    if tag_name in {
        "SIN",
        "COS",
        "TAN",
        "ASIN",
        "ACOS",
        "ATAN",
        "SINH",
        "COSH",
        "TANH",
        "EXP",
        "LOG",
        "LOG2",
        "LOG10",
        "SQRT",
        "CBRT",
        "ABS",
        "SIGN",
        "FLOOR",
        "CEIL",
        "ROUND",
    }:
        return f"{tag_name.lower()}({_node_text(node.children[0])})"
    if tag_name in {"LIST", "SET", "TUPLE", "SEQUENCE"}:
        opening, closing = {"LIST": ("{", "}"), "SET": ("set(", ")"), "TUPLE": ("(", ")"), "SEQUENCE": ("[", "]")}[tag_name]
        return f"{opening}{', '.join(_node_text(child) for child in node.children)}{closing}"
    if tag_name == "PIECEWISE":
        return f"Piecewise({', '.join(_node_text(child) for child in node.children)})"
    if tag_name == "INTEGRAL":
        if len(node.children) == 4:
            return f"Integral({_node_text(node.children[0])}, {{{_node_text(node.children[1])}, {_node_text(node.children[2])}, {_node_text(node.children[3])}}})"
        return f"Integral({_node_text(node.children[0])}, {_node_text(node.children[1])})"
    if tag_name in {"SUM", "PRODUCT"} and len(node.children) == 4:
        return f"{tag_name.title()}({_node_text(node.children[0])}, {{{_node_text(node.children[1])}, {_node_text(node.children[2])}, {_node_text(node.children[3])}}})"
    if tag_name == "LIMIT" and len(node.children) >= 3:
        return f"Limit({_node_text(node.children[0])}, {_node_text(node.children[1])}, {_node_text(node.children[2])})"
    if tag_name == "DERIVATIVE":
        return f"Derivative({', '.join(_node_text(child) for child in node.children)})"
    if tag_name == "LAMBDA" and len(node.children) == 2:
        rendered = f"{_node_text(node.children[0], _node_precedence(node))} |-> {_node_text(node.children[1], _node_precedence(node) - 1)}"
        return f"({rendered})" if _node_precedence(node) < parent_precedence else rendered
    if tag_name == "IMPLIES" and len(node.children) == 2:
        return f"Implies({_node_text(node.children[0])}, {_node_text(node.children[1])})"
    if tag_name == "CONDITIONAL" and len(node.children) == 2:
        return f"Conditional({_node_text(node.children[0])}, {_node_text(node.children[1])})"
    if tag_name == "PATTERN" and len(node.children) == 2:
        return f"Pattern({_node_text(node.children[0])}, {_node_text(node.children[1])})"
    if tag_name == "PATTERN_TEST" and len(node.children) == 2:
        return f"PatternTest({_node_text(node.children[0])}, {_node_text(node.children[1])})"
    if tag_name in {"BLANK", "BLANK_SEQ", "BLANK_NULL_SEQ"} and len(node.children) == 1:
        func_name = {
            "BLANK": "Blank",
            "BLANK_SEQ": "BlankSequence",
            "BLANK_NULL_SEQ": "BlankNullSequence",
        }[tag_name]
        child = node.children[0]
        if child.tag_name == "UNDEFINED" and child.payload is None and not child.children:
            return f"{func_name}()"
        return f"{func_name}({_node_text(child)})"
    return f"({tag_name} {' '.join(_node_text(child) for child in node.children)})"


def _build_node_tag_table() -> Tuple[SymbolicNodeTagTableEntry, ...]:
    entries: List[SymbolicNodeTagTableEntry] = []

    def add(tag_id: int, tag_name: str, family_name: str, min_arity: int, max_arity: int, *property_flags: str) -> None:
        entries.append(
            SymbolicNodeTagTableEntry(
                tag_id=tag_id,
                tag_name=tag_name,
                family_name=family_name,
                min_arity=min_arity,
                max_arity=max_arity,
                property_flags=tuple(property_flags),
            )
        )

    for tag_id, tag_name, numeric in (
        (0, "INTEGER", True),
        (1, "RATIONAL", True),
        (2, "FLOAT", True),
        (3, "COMPLEX", True),
        (4, "SYMBOL", False),
        (5, "STRING", False),
        (6, "BOOLEAN", False),
        (7, "UNDEFINED", False),
    ):
        flags = [_TAG_PROPERTY_ATOM, _TAG_PROPERTY_PUBLIC]
        if numeric:
            flags.append(_TAG_PROPERTY_NUMERIC)
        add(tag_id, tag_name, "atom", 0, 0, *flags)

    add(10, "ADD", "arithmetic", 2, _ARITY_VARIADIC, _TAG_PROPERTY_COMMUTATIVE, _TAG_PROPERTY_ASSOCIATIVE, _TAG_PROPERTY_PUBLIC)
    add(11, "MUL", "arithmetic", 2, _ARITY_VARIADIC, _TAG_PROPERTY_COMMUTATIVE, _TAG_PROPERTY_ASSOCIATIVE, _TAG_PROPERTY_PUBLIC)
    add(12, "POW", "arithmetic", 2, 2, _TAG_PROPERTY_PUBLIC)
    add(13, "NEG", "arithmetic", 1, 1, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name in ((20, "EQ"), (21, "NE"), (22, "LT"), (23, "LE"), (24, "GT"), (25, "GE")):
        add(tag_id, tag_name, "relation", 2, 2, _TAG_PROPERTY_RELATION, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name, arity in ((30, "AND", _ARITY_VARIADIC), (31, "OR", _ARITY_VARIADIC), (32, "NOT", 1), (33, "IMPLIES", 2)):
        min_arity = 2 if tag_name in {"AND", "OR"} else arity
        add(tag_id, tag_name, "logic", min_arity, arity, _TAG_PROPERTY_LOGIC, _TAG_PROPERTY_PUBLIC)

    add(40, "FUNC_CALL", "function", 1, _ARITY_VARIADIC, _TAG_PROPERTY_CALLABLE, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name in (
        (50, "SIN"),
        (51, "COS"),
        (52, "TAN"),
        (53, "ASIN"),
        (54, "ACOS"),
        (55, "ATAN"),
        (56, "SINH"),
        (57, "COSH"),
        (58, "TANH"),
        (59, "EXP"),
        (60, "LOG"),
        (61, "LOG2"),
        (62, "LOG10"),
        (63, "SQRT"),
        (64, "CBRT"),
        (65, "ABS"),
        (66, "SIGN"),
        (67, "FLOOR"),
        (68, "CEIL"),
        (69, "ROUND"),
    ):
        add(tag_id, tag_name, "function", 1, 1, _TAG_PROPERTY_CALLABLE, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name, min_arity, max_arity in (
        (70, "DERIVATIVE", 2, 3),
        (71, "INTEGRAL", 2, 4),
        (72, "LIMIT", 2, 3),
        (73, "SUM", 2, 4),
        (74, "PRODUCT", 2, 4),
    ):
        add(tag_id, tag_name, "calculus", min_arity, max_arity, _TAG_PROPERTY_CALCULUS, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name, min_arity in (
        (80, "LIST", 0),
        (81, "SET", 0),
        (82, "TUPLE", 0),
        (83, "RANGE", 2),
        (90, "MATRIX", 1),
        (91, "VECTOR", 1),
        (120, "SEQUENCE", 0),
        (121, "COMPOUND", 0),
    ):
        max_arity = _ARITY_VARIADIC if tag_name != "RANGE" else 2
        add(tag_id, tag_name, "collection", min_arity, max_arity, _TAG_PROPERTY_COLLECTION, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name in ((100, "EQUATION"), (101, "INEQUALITY")):
        add(tag_id, tag_name, "relation", 2, 2, _TAG_PROPERTY_RELATION, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name in ((110, "ASSIGN"), (111, "RULE"), (112, "RULE_DELAYED")):
        add(tag_id, tag_name, "rewrite", 2, 2, _TAG_PROPERTY_REWRITE, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name, min_arity, max_arity in (
        (130, "PATTERN", 2, 2),
        (131, "PATTERN_TEST", 2, 2),
        (132, "BLANK", 1, 1),
        (133, "BLANK_SEQ", 1, 1),
        (134, "BLANK_NULL_SEQ", 1, 1),
    ):
        add(tag_id, tag_name, "pattern", min_arity, max_arity, _TAG_PROPERTY_PATTERN, _TAG_PROPERTY_PUBLIC)

    for tag_id, tag_name, min_arity, max_arity in (
        (140, "PIECEWISE", 1, _ARITY_VARIADIC),
        (141, "CONDITIONAL", 2, 2),
        (142, "LAMBDA", 2, 2),
    ):
        add(tag_id, tag_name, "control", min_arity, max_arity, _TAG_PROPERTY_CONTROL, _TAG_PROPERTY_PUBLIC)

    known_tag_ids = {entry.tag_id for entry in entries}
    for tag_id in range(143):
        if tag_id not in known_tag_ids:
            add(
                tag_id,
                f"RESERVED_{tag_id:03d}",
                "reserved",
                0,
                0,
                _TAG_PROPERTY_PUBLIC,
            )

    return tuple(sorted(entries, key=lambda item: item.tag_id))


_NODE_TAG_TABLE = _build_node_tag_table()
_NODE_TAG_TABLE_BY_NAME = {entry.tag_name: entry for entry in _NODE_TAG_TABLE}
_NODE_TAG_TABLE_BY_ID = {entry.tag_id: entry for entry in _NODE_TAG_TABLE}


def hala_symbolic_ir_version_descriptor() -> SymbolicIrVersionDescriptor:
    native = _native_symbolic_ir_version_descriptor()
    if native is not None:
        return native

    return SymbolicIrVersionDescriptor(
        api_version=HALA_SYMBOLIC_IR_VERSION,
        abi_revision=HALA_SYMBOLIC_IR_ABI_REVISION,
        major=1,
        minor=0,
        patch=0,
        version_string=HALA_SYMBOLIC_IR_VERSION_STRING,
        object_name="ir-version-descriptor",
        stage_name="foundation-freeze",
        version_semantics="semantic-versioning-with-frozen-tag-table-and-object-carriers",
    )


def hala_symbolic_frozen_objects() -> Tuple[str, ...]:
    native = _native_symbolic_frozen_objects()
    if native is not None:
        return native
    return _SYMBOLIC_FROZEN_OBJECTS


def hala_symbolic_public_capabilities() -> Tuple[str, ...]:
    return _symbolic_public_capabilities()


def hala_symbolic_internal_validation_capabilities() -> Tuple[str, ...]:
    return _symbolic_internal_validation_capabilities()


def hala_symbolic_node_tag_table() -> Tuple[SymbolicNodeTagTableEntry, ...]:
    native = _native_symbolic_node_tag_table()
    if native is not None:
        return native
    return _NODE_TAG_TABLE


def hala_symbolic_node_tag_table_find(tag: str | int) -> Optional[SymbolicNodeTagTableEntry]:
    native = _native_symbolic_node_tag_table()
    if native is not None:
        if isinstance(tag, str):
            normalized = tag.upper()
            for entry in native:
                if entry.tag_name == normalized:
                    return entry
            return None
        tag_id = int(tag)
        for entry in native:
            if entry.tag_id == tag_id:
                return entry
        return None

    if isinstance(tag, str):
        return _NODE_TAG_TABLE_BY_NAME.get(tag.upper())
    return _NODE_TAG_TABLE_BY_ID.get(int(tag))


def _scan_node(node: _CanonicalNode, depth: int, metrics: Dict[str, Any], postorder_state: Dict[str, Any]) -> int:
    metrics["node_count"] += 1
    metrics["max_depth"] = max(metrics["max_depth"], depth)

    entry = hala_symbolic_node_tag_table_find(node.tag_name)
    if entry is None:
        metrics["validation_issue_count"] += 1
    else:
        child_count = len(node.children)
        if child_count < entry.min_arity:
            metrics["validation_issue_count"] += 1
        if entry.max_arity != _ARITY_VARIADIC and child_count > entry.max_arity:
            metrics["validation_issue_count"] += 1
        if _TAG_PROPERTY_CALLABLE in entry.property_flags:
            metrics["function_node_count"] += 1
        metrics["accumulated_flags"].update(entry.property_flags)

    if node.tag_name == "SYMBOL":
        metrics["symbol_node_count"] += 1
    if node.tag_name == "UNDEFINED":
        metrics["undefined_node_count"] += 1
    if node.tag_name in {"INTEGER", "RATIONAL", "FLOAT", "COMPLEX"} and not node.children:
        metrics["numeric_leaf_count"] += 1
    if node.tag_name == "FLOAT" and not math.isfinite(float(node.payload)):
        metrics["nonfinite_numeric_count"] += 1
    if node.tag_name == "COMPLEX":
        if not math.isfinite(float(node.payload[0])) or not math.isfinite(float(node.payload[1])):
            metrics["nonfinite_numeric_count"] += 1

    metrics["edge_count"] += len(node.children)

    subtree_node_count = 1
    for child in node.children:
        subtree_node_count += _scan_node(child, depth + 1, metrics, postorder_state)

    signature = node
    if signature not in postorder_state["entries"]:
        postorder_state["entries"][signature] = {
            "occurrence_count": 1,
            "subtree_node_count": subtree_node_count,
            "first_postorder_index": postorder_state["postorder_index"],
        }
        postorder_state["order"].append(signature)
    else:
        postorder_state["entries"][signature]["occurrence_count"] += 1

    postorder_state["postorder_index"] += 1
    return subtree_node_count


def hala_symbolic_shared_subexpression_index(
    expr: Any,
    *,
    expression_text: Optional[str] = None,
) -> SymbolicSharedSubexpressionIndex:
    native_bundle = _native_symbolic_analysis_bundle(
        expr,
        expression_text=expression_text,
    )
    if native_bundle is not None:
        return native_bundle[1]

    node = _canonicalize_input(expr, expression_text=expression_text)
    metrics = {
        "node_count": 0,
        "edge_count": 0,
        "max_depth": 0,
        "symbol_node_count": 0,
        "numeric_leaf_count": 0,
        "function_node_count": 0,
        "validation_issue_count": 0,
        "undefined_node_count": 0,
        "nonfinite_numeric_count": 0,
        "accumulated_flags": set(),
    }
    postorder_state = {"entries": {}, "order": [], "postorder_index": 0}
    _scan_node(node, 1, metrics, postorder_state)

    entries: List[SymbolicSharedSubexpressionEntry] = []
    for signature in postorder_state["order"]:
        entry_data = postorder_state["entries"][signature]
        entries.append(
            SymbolicSharedSubexpressionEntry(
                expression_text=_node_text(signature),
                structural_hash=_signature_hash(signature),
                occurrence_count=int(entry_data["occurrence_count"]),
                subtree_node_count=int(entry_data["subtree_node_count"]),
                first_postorder_index=int(entry_data["first_postorder_index"]),
            )
        )

    return SymbolicSharedSubexpressionIndex(
        entries=tuple(entries),
        entry_count=len(entries),
        shared_entry_count=sum(1 for entry in entries if entry.occurrence_count > 1),
        total_occurrences=sum(entry.occurrence_count for entry in entries),
        max_probe_distance=0,
        status=(
            "ok"
            if metrics["validation_issue_count"] == 0 and metrics["undefined_node_count"] == 0
            else "invalid_tree"
        ),
    )


def _expression_flags(original_expr: Any, obj: SymbolicExpressionObject) -> Tuple[str, ...]:
    flags: List[str] = ["foundation-frozen"]
    if isinstance(original_expr, (Sub, Div)):
        flags.append("lowered-arithmetic-sugar")
    if obj.numeric_leaf_count == obj.node_count and obj.node_count > 0:
        flags.append("numeric-only")
    if obj.repeated_subexpression_count > 0:
        flags.append("shared-subexpression-present")
    if obj.validation_issue_count == 0:
        flags.append("validated")
    return tuple(flags)


def hala_symbolic_expression_object(expr: Any, *, expression_text: Optional[str] = None) -> SymbolicExpressionObject:
    native_bundle = _native_symbolic_analysis_bundle(
        expr,
        expression_text=expression_text,
    )
    if native_bundle is not None:
        return native_bundle[0]

    node = _canonicalize_input(expr, expression_text=expression_text)
    normalized_expression_text = _node_text(node)
    metrics = {
        "node_count": 0,
        "edge_count": 0,
        "max_depth": 0,
        "symbol_node_count": 0,
        "numeric_leaf_count": 0,
        "function_node_count": 0,
        "validation_issue_count": 0,
        "undefined_node_count": 0,
        "nonfinite_numeric_count": 0,
        "accumulated_flags": set(),
    }
    postorder_state = {"entries": {}, "order": [], "postorder_index": 0}
    _scan_node(node, 1, metrics, postorder_state)

    obj = SymbolicExpressionObject(
        expression_text=expression_text or normalized_expression_text,
        normalized_expression_text=normalized_expression_text,
        root_tag=node.tag_name,
        ir_version=HALA_SYMBOLIC_IR_VERSION,
        structural_hash=_signature_hash(node),
        node_count=int(metrics["node_count"]),
        edge_count=int(metrics["edge_count"]),
        max_depth=int(metrics["max_depth"]),
        symbol_node_count=int(metrics["symbol_node_count"]),
        numeric_leaf_count=int(metrics["numeric_leaf_count"]),
        function_node_count=int(metrics["function_node_count"]),
        validation_issue_count=int(metrics["validation_issue_count"]),
        undefined_node_count=int(metrics["undefined_node_count"]),
        nonfinite_numeric_count=int(metrics["nonfinite_numeric_count"]),
        repeated_subexpression_count=sum(1 for entry in postorder_state["entries"].values() if int(entry["occurrence_count"]) > 1),
        repeated_occurrence_count=sum(int(entry["occurrence_count"]) - 1 for entry in postorder_state["entries"].values()),
        accumulated_flags=tuple(sorted(metrics["accumulated_flags"])),
        status="ok" if metrics["validation_issue_count"] == 0 and node.tag_name != "UNDEFINED" else "invalid_tree",
    )
    return SymbolicExpressionObject(
        expression_text=obj.expression_text,
        normalized_expression_text=obj.normalized_expression_text,
        root_tag=obj.root_tag,
        ir_version=obj.ir_version,
        structural_hash=obj.structural_hash,
        node_count=obj.node_count,
        edge_count=obj.edge_count,
        max_depth=obj.max_depth,
        symbol_node_count=obj.symbol_node_count,
        numeric_leaf_count=obj.numeric_leaf_count,
        function_node_count=obj.function_node_count,
        validation_issue_count=obj.validation_issue_count,
        undefined_node_count=obj.undefined_node_count,
        nonfinite_numeric_count=obj.nonfinite_numeric_count,
        repeated_subexpression_count=obj.repeated_subexpression_count,
        repeated_occurrence_count=obj.repeated_occurrence_count,
        accumulated_flags=_expression_flags(expr, obj),
        status=obj.status,
    )


def hala_symbolic_workflow_contracts() -> Tuple[SymbolicWorkflowContract, ...]:
    native = _native_symbolic_workflow_contracts()
    if native is not None:
        return native

    return (
        SymbolicWorkflowContract(
            workflow_id=SymbolicWorkflowKind.MODELING_DOMAIN,
            public_scope="public-mainline",
            upstream_dependency="unified-runtime-and-error-model",
            downstream_consumer="input-parsing-and-formula-asset-loading",
            benchmark_reference="wolfram-mathematica-modeling-workflow",
            public_commitment=True,
            produced_assets=(SymbolicAssetPackageKind.RESULT_OBJECT.value, SymbolicAssetPackageKind.HYBRID_SAMPLE.value),
        ),
        SymbolicWorkflowContract(
            workflow_id=SymbolicWorkflowKind.PARSE_ASSET_LOAD,
            public_scope="public-mainline",
            upstream_dependency="expression-modeling-and-domain-boundary-confirmation",
            downstream_consumer="rule-selection-and-derivation-strategy-configuration",
            benchmark_reference="sympy-parser-and-asset-interpretation-threshold",
            public_commitment=True,
            produced_assets=(SymbolicAssetPackageKind.RULE_REWRITE_CACHE.value, SymbolicAssetPackageKind.HYBRID_SAMPLE.value),
        ),
        SymbolicWorkflowContract(
            workflow_id=SymbolicWorkflowKind.RULE_STRATEGY,
            public_scope="public-mainline",
            upstream_dependency="input-parsing-and-formula-asset-loading",
            downstream_consumer="symbolic-result-object-package",
            benchmark_reference="maple-rule-template-and-result-interpretation-threshold",
            public_commitment=True,
            produced_assets=(
                SymbolicAssetPackageKind.RESULT_OBJECT.value,
                SymbolicAssetPackageKind.RULE_REWRITE_CACHE.value,
                SymbolicAssetPackageKind.HYBRID_SAMPLE.value,
            ),
        ),
    )


def hala_symbolic_workflow_contract_find(
    workflow_id: SymbolicWorkflowKind | str,
) -> Optional[SymbolicWorkflowContract]:
    native = _native_symbolic_workflow_contract_find(workflow_id)
    if native is not None:
        return native

    for contract in hala_symbolic_workflow_contracts():
        if _enum_matches(contract.workflow_id, workflow_id):
            return contract
    return None


def hala_symbolic_formal_objects() -> Tuple[SymbolicFormalObject, ...]:
    native = _native_symbolic_formal_objects()
    if native is not None:
        return native

    return (
        SymbolicFormalObject(
            object_id="expression-object",
            display_name="Expression Object",
            asset_path=f"{HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET}#expression_object",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(SymbolicWorkflowKind.MODELING_DOMAIN, SymbolicWorkflowKind.PARSE_ASSET_LOAD, SymbolicWorkflowKind.RULE_STRATEGY),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
        ),
        SymbolicFormalObject(
            object_id="node-tag-table",
            display_name="Node Tag Table",
            asset_path=f"{HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET}#node_tag_table",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(SymbolicWorkflowKind.MODELING_DOMAIN, SymbolicWorkflowKind.PARSE_ASSET_LOAD),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
        ),
        SymbolicFormalObject(
            object_id="shared-subexpression-index",
            display_name="Shared Subexpression Index",
            asset_path=f"{HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET}#shared_subexpression_index",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(SymbolicWorkflowKind.PARSE_ASSET_LOAD, SymbolicWorkflowKind.RULE_STRATEGY),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
        ),
        SymbolicFormalObject(
            object_id="ir-version-descriptor",
            display_name="IR Version Descriptor",
            asset_path=f"{HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET}#ir_version_descriptor",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            required_by_workflows=(SymbolicWorkflowKind.MODELING_DOMAIN, SymbolicWorkflowKind.RULE_STRATEGY),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
        ),
    )


def hala_symbolic_formal_object_find(object_id: str) -> Optional[SymbolicFormalObject]:
    native = _native_symbolic_formal_object_find(object_id)
    if native is not None:
        return native

    for formal_object in hala_symbolic_formal_objects():
        if formal_object.object_id == object_id:
            return formal_object
    return None


def hala_symbolic_formal_asset_packs() -> Tuple[SymbolicFormalAssetPack, ...]:
    native = _native_symbolic_formal_asset_packs()
    if native is not None:
        return native

    return (
        SymbolicFormalAssetPack(
            pack_id=SymbolicAssetPackageKind.RESULT_OBJECT,
            display_name="Symbolic Result Object Package",
            asset_path=HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
            included_objects=_SYMBOLIC_FROZEN_OBJECTS,
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            workflow_mask=(SymbolicWorkflowKind.MODELING_DOMAIN, SymbolicWorkflowKind.RULE_STRATEGY),
        ),
        SymbolicFormalAssetPack(
            pack_id=SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            display_name="Rule And Rewrite Cache Package",
            asset_path=HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
            included_objects=_SYMBOLIC_FROZEN_OBJECTS,
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            workflow_mask=(SymbolicWorkflowKind.PARSE_ASSET_LOAD, SymbolicWorkflowKind.RULE_STRATEGY),
        ),
        SymbolicFormalAssetPack(
            pack_id=SymbolicAssetPackageKind.HYBRID_SAMPLE,
            display_name="Hybrid Symbolic Numeric Sample Package",
            asset_path=HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
            included_objects=_SYMBOLIC_FROZEN_OBJECTS,
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            workflow_mask=(
                SymbolicWorkflowKind.MODELING_DOMAIN,
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
        ),
    )


def hala_symbolic_formal_asset_pack_find(
    pack_id: SymbolicAssetPackageKind | str,
) -> Optional[SymbolicFormalAssetPack]:
    native = _native_symbolic_formal_asset_pack_find(pack_id)
    if native is not None:
        return native

    for pack in hala_symbolic_formal_asset_packs():
        if _enum_matches(pack.pack_id, pack_id):
            return pack
    return None


def hala_symbolic_acceptance_samples() -> Tuple[SymbolicAcceptanceSample, ...]:
    native = _native_symbolic_acceptance_samples()
    if native is not None:
        return native

    return (
        SymbolicAcceptanceSample(
            sample_id="teaching-shared-binomial",
            scenario_name="expression-tree-and-ir-teaching-sample",
            expression_text="((x + 1)^2) + ((x + 1)^2)",
            required_workflows=(SymbolicWorkflowKind.MODELING_DOMAIN,),
            minimum_node_count=7,
            minimum_shared_subexpression_count=1,
            minimum_functionality_score=0.85,
            minimum_stability_score=0.90,
            minimum_performance_score=0.70,
            expected_interpretation="the shared-subexpression index should report one repeated power subtree and a stable public expression object",
            asset_path=HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET,
        ),
        SymbolicAcceptanceSample(
            sample_id="parser-research-piecewise",
            scenario_name="lexer-parser-research-reproduction",
            expression_text="Piecewise((x^2, x >= 0), (-x, x < 0))",
            required_workflows=(SymbolicWorkflowKind.PARSE_ASSET_LOAD,),
            minimum_node_count=8,
            minimum_shared_subexpression_count=0,
            minimum_functionality_score=0.85,
            minimum_stability_score=0.90,
            minimum_performance_score=0.60,
            expected_interpretation="the node-tag table should keep control-form arity and relation semantics interpretable for parser experiments",
            asset_path=HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
        ),
        SymbolicAcceptanceSample(
            sample_id="hybrid-symbolic-numeric-summation",
            scenario_name="mixed-symbolic-numeric-sample-package",
            expression_text="Sum((x + 1)^2, {x, 0, 8})",
            required_workflows=(SymbolicWorkflowKind.RULE_STRATEGY,),
            minimum_node_count=6,
            minimum_shared_subexpression_count=0,
            minimum_functionality_score=0.85,
            minimum_stability_score=0.90,
            minimum_performance_score=0.65,
            expected_interpretation="the result object package should preserve calculus intent while remaining consumable by numeric follow-up tasks",
            asset_path=HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
        ),
    )


def hala_symbolic_acceptance_sample_find(sample_id: str) -> Optional[SymbolicAcceptanceSample]:
    native = _native_symbolic_acceptance_sample_find(sample_id)
    if native is not None:
        return native

    for sample in hala_symbolic_acceptance_samples():
        if sample.sample_id == sample_id:
            return sample
    return None


def hala_symbolic_acceptance_gate() -> SymbolicAcceptanceGate:
    native = _native_symbolic_acceptance_gate()
    if native is not None:
        return native

    return SymbolicAcceptanceGate(
        gate_id="foundation-freeze-gate",
        functionality_floor=0.85,
        stability_floor=0.90,
        performance_floor=0.70,
        long_regression_window=16,
        requires_engineer_workflow=True,
        requires_researcher_workflow=True,
    )


def hala_symbolic_status_catalog() -> Tuple[SymbolicStatusDescriptor, ...]:
    native = _native_symbolic_status_catalog()
    if native is not None:
        return native
    return _symbolic_status_catalog_fallback()


def hala_symbolic_status_descriptor(
    status: int | str,
) -> Optional[SymbolicStatusDescriptor]:
    if isinstance(status, str):
        for descriptor in hala_symbolic_status_catalog():
            if (
                descriptor.status_name == status
                or descriptor.diagnostic_tag == status
            ):
                return descriptor
        return None

    try:
        status_value = int(status)
    except (TypeError, ValueError):
        return None

    for descriptor in hala_symbolic_status_catalog():
        if descriptor.status_code == status_value:
            return descriptor
    if status_value == _NATIVE_STATUS_OK:
        return hala_symbolic_status_descriptor("ok")
    return None


def hala_symbolic_status_name(status: int | str) -> Optional[str]:
    descriptor = hala_symbolic_status_descriptor(status)
    return descriptor.status_name if descriptor is not None else None


def hala_symbolic_status_diagnostic_tag(status: int | str) -> Optional[str]:
    descriptor = hala_symbolic_status_descriptor(status)
    return descriptor.diagnostic_tag if descriptor is not None else None


def hala_symbolic_status_message(status: int | str) -> Optional[str]:
    descriptor = hala_symbolic_status_descriptor(status)
    return descriptor.default_message if descriptor is not None else None


def _diagnostic(code: str, severity: DiagnosticSeverity, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=severity, message=message, context=context)


def hala_symbolic_acceptance_report(
    expression_object: SymbolicExpressionObject,
    shared_subexpression_index: SymbolicSharedSubexpressionIndex,
    *,
    gate: Optional[SymbolicAcceptanceGate] = None,
    sample: Optional[SymbolicAcceptanceSample] = None,
) -> SymbolicAcceptanceReport:
    effective_gate = gate or hala_symbolic_acceptance_gate()
    diagnostics: List[DiagnosticRecord] = []
    functionality_floor = effective_gate.functionality_floor
    stability_floor = effective_gate.stability_floor
    performance_floor = effective_gate.performance_floor

    if sample is not None:
        functionality_floor = max(
            functionality_floor,
            sample.minimum_functionality_score,
        )
        stability_floor = max(
            stability_floor,
            sample.minimum_stability_score,
        )
        performance_floor = max(
            performance_floor,
            sample.minimum_performance_score,
        )

    functionality_score = 0.0
    if expression_object.root_tag:
        functionality_score += 0.25
    if expression_object.node_count > 0:
        functionality_score += 0.20
    if expression_object.structural_hash != 0:
        functionality_score += 0.20
    if hala_symbolic_node_tag_table_find(expression_object.root_tag) is not None:
        functionality_score += 0.15
    if shared_subexpression_index.entry_count > 0:
        functionality_score += 0.20

    stability_score = 1.0
    if expression_object.status != "ok":
        stability_score -= 0.40
    if expression_object.validation_issue_count > 0:
        stability_score -= 0.25
    if expression_object.undefined_node_count > 0:
        stability_score -= 0.20
    if expression_object.nonfinite_numeric_count > 0:
        stability_score -= 0.15

    performance_score = 0.10
    if expression_object.node_count > 0:
        performance_score += 0.20
        performance_score += min(0.30, expression_object.repeated_occurrence_count / float(expression_object.node_count))
        if expression_object.max_depth <= expression_object.node_count:
            performance_score += 0.10
    if shared_subexpression_index.entry_count > 0:
        performance_score += 0.20
        if shared_subexpression_index.shared_entry_count <= shared_subexpression_index.entry_count:
            performance_score += 0.10

    if sample is not None:
        if expression_object.node_count < sample.minimum_node_count:
            functionality_score -= 0.15
            diagnostics.append(_diagnostic("HALA_SYMBOLIC_SAMPLE_NODE_COUNT_MISS", DiagnosticSeverity.WARNING, "acceptance sample minimum node count was not satisfied", sample_id=sample.sample_id, actual=expression_object.node_count, minimum=sample.minimum_node_count))
        if expression_object.repeated_subexpression_count < sample.minimum_shared_subexpression_count:
            performance_score -= 0.15
            diagnostics.append(_diagnostic("HALA_SYMBOLIC_SAMPLE_SHARED_SUBEXPR_MISS", DiagnosticSeverity.WARNING, "acceptance sample minimum shared-subexpression count was not satisfied", sample_id=sample.sample_id, actual=expression_object.repeated_subexpression_count, minimum=sample.minimum_shared_subexpression_count))

    functionality_score = _clamp_unit(functionality_score)
    stability_score = _clamp_unit(stability_score)
    performance_score = _clamp_unit(performance_score)

    failing_dimensions: List[str] = []
    functionality_pass = functionality_score >= _clamp_unit(functionality_floor)
    stability_pass = stability_score >= _clamp_unit(stability_floor)
    performance_pass = performance_score >= _clamp_unit(performance_floor)

    if not functionality_pass:
        failing_dimensions.append("functional_completeness")
    if not stability_pass:
        failing_dimensions.append("numerical_stability")
    if not performance_pass:
        failing_dimensions.append("performance_ceiling")

    if failing_dimensions:
        diagnostics.append(_diagnostic("HALA_SYMBOLIC_ACCEPTANCE_GATE_FAILED", DiagnosticSeverity.WARNING, "symbolic foundation acceptance gate failed", gate_id=effective_gate.gate_id, failing_dimensions=failing_dimensions))
    else:
        diagnostics.append(_diagnostic("HALA_SYMBOLIC_ACCEPTANCE_GATE_PASSED", DiagnosticSeverity.INFO, "symbolic foundation acceptance gate passed", gate_id=effective_gate.gate_id, sample_id=sample.sample_id if sample is not None else None))

    return SymbolicAcceptanceReport(
        functionality_score=functionality_score,
        stability_score=stability_score,
        performance_score=performance_score,
        functionality_pass=functionality_pass,
        stability_pass=stability_pass,
        performance_pass=performance_pass,
        passed=not failing_dimensions,
        failing_dimensions=tuple(failing_dimensions),
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_hardware_paths() -> Tuple[SymbolicHardwarePath, ...]:
    native = _native_symbolic_hardware_paths()
    if native is not None:
        return native

    return (
        SymbolicHardwarePath(
            path_id=SymbolicHardwarePathKind.AVX2_TOKEN_SCAN,
            scope_name="symbolic-lexical-scan-and-token-batch",
            promotion_rule="promote-only-when-parser-latency-and-user-visible-throughput-improve",
            promoted_to_mainline=True,
            workflows=(SymbolicWorkflowKind.PARSE_ASSET_LOAD,),
        ),
        SymbolicHardwarePath(
            path_id=SymbolicHardwarePathKind.AVX512_PATTERN_BATCH,
            scope_name="large-expression-pattern-matching-and-batch-rewrite",
            promotion_rule="promote-only-when-rule-selection-and-batch-rewrite-show-clear-mainline-benefit",
            promoted_to_mainline=False,
            workflows=(SymbolicWorkflowKind.RULE_STRATEGY,),
        ),
        SymbolicHardwarePath(
            path_id=SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK,
            scope_name="hybrid-symbolic-numeric-subtasks",
            promotion_rule="promote-only-when-mixed-symbolic-numeric-workflows-win-end-to-end",
            promoted_to_mainline=False,
            workflows=(SymbolicWorkflowKind.MODELING_DOMAIN, SymbolicWorkflowKind.RULE_STRATEGY),
        ),
    )


def hala_symbolic_hardware_path_find(
    path_id: SymbolicHardwarePathKind | str,
) -> Optional[SymbolicHardwarePath]:
    for path in hala_symbolic_hardware_paths():
        if _enum_matches(path.path_id, path_id):
            return path
    return None


def _symbolic_hardware_path_evaluation_ready(
    path: SymbolicHardwarePath,
    *,
    surface_packet: PythonSurfaceBackendPacket,
) -> bool:
    if not surface_packet.native_library_loaded:
        return False
    return path.path_id in (
        SymbolicHardwarePathKind.AVX2_TOKEN_SCAN,
        SymbolicHardwarePathKind.AVX512_PATTERN_BATCH,
    )


def hala_symbolic_hardware_promotion_evaluation(
    *,
    frozen: bool = False,
) -> SymbolicHardwarePromotionEvaluation:
    hardware_paths = hala_symbolic_hardware_paths()
    workflow_contracts = hala_symbolic_workflow_contracts()
    acceptance_gate = hala_symbolic_acceptance_gate()
    snapshot = hala_symbolic_foundation_freeze_snapshot(frozen=frozen)
    surface_packet = hala_symbolic_surface_packet(frozen=frozen)
    contract_by_workflow = {
        contract.workflow_id: contract for contract in workflow_contracts
    }

    path_evaluations: List[SymbolicHardwarePathEvaluation] = []
    for path in hardware_paths:
        relevant_evaluations = tuple(
            item for item in snapshot.evaluations if item.workflow_id in path.workflows
        )
        baseline_ready = bool(relevant_evaluations)
        minimum_baseline_performance_score = min(
            (
                item.acceptance_report.performance_score
                for item in relevant_evaluations
            ),
            default=0.0,
        )
        regression_window_green = (
            baseline_ready
            and all(item.acceptance_report.performance_pass for item in relevant_evaluations)
            and minimum_baseline_performance_score >= acceptance_gate.performance_floor
        )
        evaluation_ready = _symbolic_hardware_path_evaluation_ready(
            path,
            surface_packet=surface_packet,
        )
        user_visible_gain_evidence = bool(path.promoted_to_mainline)
        promotion_ready = (
            evaluation_ready
            and regression_window_green
            and user_visible_gain_evidence
        )
        blocked_by: List[str] = []
        if not baseline_ready:
            blocked_by.append(
                "formal baseline sample coverage is missing for this hardware path"
            )
        if not evaluation_ready:
            if not surface_packet.native_library_loaded:
                blocked_by.append(
                    "native symbolic review harness is not loaded for hardware-path evaluation"
                )
            elif path.path_id == SymbolicHardwarePathKind.CUDA_HYBRID_SUBTASK:
                blocked_by.append(
                    "no CUDA-backed symbolic review harness is wired into the current symbolic surface"
                )
            else:
                blocked_by.append(
                    "no native review harness is wired into the current symbolic surface for this hardware path"
                )
        if baseline_ready and not regression_window_green:
            blocked_by.append(
                "relevant formal regression windows are not green enough for this hardware path"
            )
        if not user_visible_gain_evidence:
            blocked_by.append(
                "no user-visible gain evidence has been recorded for this hardware path yet"
            )

        path_evaluations.append(
            SymbolicHardwarePathEvaluation(
                path_id=path.path_id,
                required_workflows=path.workflows,
                baseline_sample_ids=tuple(
                    item.sample.sample_id for item in relevant_evaluations
                ),
                reference_profiles=tuple(
                    contract_by_workflow[workflow].benchmark_reference
                    for workflow in path.workflows
                    if workflow in contract_by_workflow
                ),
                minimum_baseline_performance_score=minimum_baseline_performance_score,
                regression_window_green=regression_window_green,
                baseline_ready=baseline_ready,
                evaluation_ready=evaluation_ready,
                user_visible_gain_evidence=user_visible_gain_evidence,
                promoted_to_mainline=bool(path.promoted_to_mainline),
                promotion_ready=promotion_ready,
                blocked_by=tuple(blocked_by),
                evidence_rule=path.promotion_rule,
            )
        )

    path_evaluations_tuple = tuple(path_evaluations)
    evaluation_ready_path_ids = tuple(
        item.path_id for item in path_evaluations_tuple if item.evaluation_ready
    )
    gain_evidence_path_ids = tuple(
        item.path_id for item in path_evaluations_tuple if item.user_visible_gain_evidence
    )
    promotion_ready_path_ids = tuple(
        item.path_id for item in path_evaluations_tuple if item.promotion_ready
    )
    blocked_path_ids = tuple(
        item.path_id for item in path_evaluations_tuple if not item.promotion_ready
    )
    regression_window_green = (
        snapshot.performance_pass_count == snapshot.evaluation_count
        and snapshot.minimum_performance_score >= acceptance_gate.performance_floor
    )

    diagnostics: List[DiagnosticRecord] = [
        _diagnostic(
            "HALA_SYMBOLIC_HARDWARE_EVALUATION_PROFILE_BUILT",
            DiagnosticSeverity.INFO,
            "hardware-promotion evaluation profile maps baseline samples, review harness readiness and gain-evidence blockers for each symbolic hardware path",
            hardware_path_ids=[path.path_id.value for path in hardware_paths],
            evaluation_ready_path_ids=[path_id.value for path_id in evaluation_ready_path_ids],
        )
    ]

    if evaluation_ready_path_ids:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_HARDWARE_EVALUATION_REVIEW_READY",
                DiagnosticSeverity.INFO,
                "native symbolic review harnesses are available for at least one hardware-path evaluation track",
                evaluation_ready_path_ids=[
                    path_id.value for path_id in evaluation_ready_path_ids
                ],
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_HARDWARE_EVALUATION_REVIEW_BLOCKED",
                DiagnosticSeverity.WARNING,
                "no hardware-path evaluation track currently has a native symbolic review harness ready",
                hardware_path_ids=[path.path_id.value for path in hardware_paths],
            )
        )

    if gain_evidence_path_ids:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_HARDWARE_EVALUATION_GAIN_PRESENT",
                DiagnosticSeverity.INFO,
                "at least one hardware path has recorded user-visible gain evidence",
                gain_evidence_path_ids=[
                    path_id.value for path_id in gain_evidence_path_ids
                ],
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_HARDWARE_EVALUATION_GAIN_PENDING",
                DiagnosticSeverity.WARNING,
                "hardware-path reviews have baseline coverage, but user-visible gain evidence is still pending",
                blocked_path_ids=[path_id.value for path_id in blocked_path_ids],
            )
        )

    return SymbolicHardwarePromotionEvaluation(
        packet=HALA_SYMBOLIC_HARDWARE_EVALUATION_PACKET,
        stage=SymbolicStage.FOUNDATION_FREEZE,
        asset_path=HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
        frozen_objects=hala_symbolic_frozen_objects(),
        hardware_paths=hardware_paths,
        path_evaluations=path_evaluations_tuple,
        evaluation_ready_path_ids=evaluation_ready_path_ids,
        gain_evidence_path_ids=gain_evidence_path_ids,
        promotion_ready_path_ids=promotion_ready_path_ids,
        blocked_path_ids=blocked_path_ids,
        regression_window_green=regression_window_green,
        minimum_performance_score=snapshot.minimum_performance_score,
        runtime_alignment=_symbolic_runtime_alignment(),
        workflow_contracts=workflow_contracts,
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_template_assets() -> Tuple[SymbolicTemplateAsset, ...]:
    native = _native_symbolic_template_assets()
    if native is not None:
        return native

    return (
        SymbolicTemplateAsset(
            asset_id="expression_tree_ir_teaching_sample",
            display_name="Expression Tree And IR Teaching Sample",
            asset_path=HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET,
            scenario_name="expression-tree-and-ir-teaching-sample",
            required_workflows=(SymbolicWorkflowKind.MODELING_DOMAIN,),
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        ),
        SymbolicTemplateAsset(
            asset_id="lexer_parser_reproduction_sample",
            display_name="Lexer Parser Reproduction Sample",
            asset_path=HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
            scenario_name="lexer-parser-research-reproduction",
            required_workflows=(SymbolicWorkflowKind.PARSE_ASSET_LOAD,),
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
        ),
        SymbolicTemplateAsset(
            asset_id="hardware_promotion_evaluation",
            display_name="Hardware Promotion Evaluation",
            asset_path=HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
            scenario_name="performance-closure-reference",
            required_workflows=(SymbolicWorkflowKind.PARSE_ASSET_LOAD, SymbolicWorkflowKind.RULE_STRATEGY),
            commitment=SymbolicCommitmentLevel.INTERNAL_VALIDATION,
        ),
    )


def hala_symbolic_template_asset_find(asset_id: str) -> Optional[SymbolicTemplateAsset]:
    for asset in hala_symbolic_template_assets():
        if asset.asset_id == asset_id:
            return asset
    return None


def hala_symbolic_external_bridges() -> Tuple[SymbolicExternalBridge, ...]:
    native = _native_symbolic_external_bridges()
    if native is not None:
        return native

    return tuple()


def hala_symbolic_external_bridge_find(bridge_id: str) -> Optional[SymbolicExternalBridge]:
    for bridge in hala_symbolic_external_bridges():
        if bridge.bridge_id == bridge_id:
            return bridge
    return None


def hala_symbolic_capability_commitments() -> Tuple[SymbolicCapabilityCommitment, ...]:
    native = _native_symbolic_capability_commitments()
    if native is not None:
        return native

    return (
        SymbolicCapabilityCommitment(
            capability_id="formal-expression-object-carrier",
            display_name="Formal Expression Object Carrier",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=SymbolicStage.FOUNDATION_FREEZE,
            review_stage=SymbolicStage.FIRST_USABLE,
            required_workflows=(
                SymbolicWorkflowKind.MODELING_DOMAIN,
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
            frozen_objects=_SYMBOLIC_FROZEN_OBJECTS,
            supporting_assets=(
                HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
                HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
            ),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            user_roles=_SYMBOLIC_USER_ROLES,
            delivery_categories=(
                SymbolicDeliveryCategory.FUNCTIONALITY,
                SymbolicDeliveryCategory.DOCUMENTATION,
                SymbolicDeliveryCategory.DIAGNOSTICS,
            ),
            review_rule="promote when the frozen expression object, node-tag table, shared-subexpression index and IR descriptor stay regression-stable across modeling, parsing and rule-strategy workflows",
        ),
        SymbolicCapabilityCommitment(
            capability_id="parser-tag-interpretation-contract",
            display_name="Parser Tag Interpretation Contract",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=SymbolicStage.FOUNDATION_FREEZE,
            review_stage=SymbolicStage.FIRST_USABLE,
            required_workflows=(
                SymbolicWorkflowKind.MODELING_DOMAIN,
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
            ),
            frozen_objects=(
                "expression-object",
                "node-tag-table",
                "ir-version-descriptor",
            ),
            supporting_assets=(
                HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
                HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
            ),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            user_roles=_SYMBOLIC_USER_ROLES,
            delivery_categories=(
                SymbolicDeliveryCategory.FUNCTIONALITY,
                SymbolicDeliveryCategory.TEMPLATES,
                SymbolicDeliveryCategory.PUBLIC_SAMPLES,
            ),
            review_rule="promote when parser research reproductions no longer depend on temporary scripts and the tag table remains interpretable for formal parser assets",
        ),
        SymbolicCapabilityCommitment(
            capability_id="rule-rewrite-cache-routing",
            display_name="Rule Rewrite Cache Routing",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=SymbolicStage.FOUNDATION_FREEZE,
            review_stage=SymbolicStage.FIRST_USABLE,
            required_workflows=(
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
            frozen_objects=(
                "expression-object",
                "shared-subexpression-index",
                "ir-version-descriptor",
            ),
            supporting_assets=(
                HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
                HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
            ),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            user_roles=_SYMBOLIC_USER_ROLES,
            delivery_categories=(
                SymbolicDeliveryCategory.FUNCTIONALITY,
                SymbolicDeliveryCategory.TEMPLATES,
                SymbolicDeliveryCategory.DIAGNOSTICS,
            ),
            review_rule="promote when rule-selection and derivation-strategy workflows can reuse frozen cache carriers and shared-subexpression traces in formal task flows",
        ),
        SymbolicCapabilityCommitment(
            capability_id="workspace-routing-entry",
            display_name="Workspace Routing Entry",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=SymbolicStage.FOUNDATION_FREEZE,
            review_stage=SymbolicStage.CROSS_MODULE,
            required_workflows=(
                SymbolicWorkflowKind.MODELING_DOMAIN,
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
            frozen_objects=_SYMBOLIC_FROZEN_OBJECTS,
            supporting_assets=(
                HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
                HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
                HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
            ),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            user_roles=_SYMBOLIC_USER_ROLES,
            delivery_categories=(
                SymbolicDeliveryCategory.FUNCTIONALITY,
                SymbolicDeliveryCategory.DIAGNOSTICS,
                SymbolicDeliveryCategory.DOCUMENTATION,
            ),
            review_rule="promote when desktop shell, scheduler and project-space routing consume the same frozen workspace entry without per-module forks",
        ),
        SymbolicCapabilityCommitment(
            capability_id="foundation-delivery-coverage-audit",
            display_name="Foundation Delivery Coverage Audit",
            commitment=SymbolicCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=SymbolicStage.FOUNDATION_FREEZE,
            review_stage=SymbolicStage.FIRST_USABLE,
            required_workflows=(
                SymbolicWorkflowKind.MODELING_DOMAIN,
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
            frozen_objects=_SYMBOLIC_FROZEN_OBJECTS,
            supporting_assets=(
                HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
                HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
                HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET,
            ),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            user_roles=_SYMBOLIC_USER_ROLES,
            delivery_categories=_SYMBOLIC_REQUIRED_DELIVERY_CATEGORIES,
            review_rule="promote when delivery audit coverage remains complete and the frozen asset bundle keeps matching formal checked-in engineering assets",
        ),
        SymbolicCapabilityCommitment(
            capability_id="hardware-promotion-evaluation",
            display_name="Hardware Promotion Evaluation",
            commitment=SymbolicCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=SymbolicStage.FOUNDATION_FREEZE,
            review_stage=SymbolicStage.PERFORMANCE_CLOSURE,
            required_workflows=(
                SymbolicWorkflowKind.PARSE_ASSET_LOAD,
                SymbolicWorkflowKind.RULE_STRATEGY,
            ),
            frozen_objects=(
                "expression-object",
                "shared-subexpression-index",
            ),
            supporting_assets=(
                HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
                HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
            ),
            integration_targets=_SYMBOLIC_INTEGRATION_TARGETS,
            user_roles=_SYMBOLIC_USER_ROLES,
            delivery_categories=(
                SymbolicDeliveryCategory.PERFORMANCE,
                SymbolicDeliveryCategory.DIAGNOSTICS,
            ),
            review_rule="keep internal until AVX2, AVX-512 or CUDA paths improve end-to-end user-visible throughput without regressing stability or integration complexity",
        ),
    )


def hala_symbolic_capability_commitment_find(
    capability_id: str,
) -> Optional[SymbolicCapabilityCommitment]:
    for commitment in hala_symbolic_capability_commitments():
        if commitment.capability_id == capability_id:
            return commitment
    return None


def hala_symbolic_cross_module_review_commitments() -> Tuple[SymbolicCapabilityCommitment, ...]:
    return tuple(
        commitment
        for commitment in hala_symbolic_capability_commitments()
        if commitment.review_stage == SymbolicStage.CROSS_MODULE
    )


def hala_symbolic_performance_closure_review_commitments() -> Tuple[SymbolicCapabilityCommitment, ...]:
    return tuple(
        commitment
        for commitment in hala_symbolic_capability_commitments()
        if commitment.review_stage == SymbolicStage.PERFORMANCE_CLOSURE
    )


def hala_symbolic_stage_milestones() -> Tuple[SymbolicStageMilestone, ...]:
    native = _native_symbolic_stage_milestones()
    if native is not None:
        return native

    return (
        SymbolicStageMilestone(
            stage=SymbolicStage.FOUNDATION_FREEZE,
            focus="freeze formal object semantics, shared-foundation reclaim points, acceptance samples and workspace routing carriers",
            exit_criteria=(
                "expression-object, node-tag-table, shared-subexpression-index and ir-version-descriptor are versioned and regression-stable",
                "delivery audit covers functionality, performance, diagnostics, documentation, templates and public samples",
                "workspace entry routes frozen symbolic results into desktop shell, scheduler and project space",
            ),
            blocked_by=(
                "private exception semantics outside unified-runtime-and-error-model",
                "private cache models outside unified-memory-and-object-pool",
                "private shared operator exits outside tensor and sparse-container baselines",
            ),
            promotion_targets=(
                "formal-modeling-domain-capability",
                "formal-parser-asset-load-capability",
                "formal-rule-strategy-capability",
            ),
        ),
        SymbolicStageMilestone(
            stage=SymbolicStage.FIRST_USABLE,
            focus="promote modeling, parser asset-loading and rule-strategy workflows into first public usable capabilities",
            exit_criteria=(
                "algorithm engineers and application researchers complete formal tasks without temporary scripts",
                "formal result object, rewrite cache and hybrid sample packages are reused directly in official workflows",
            ),
            blocked_by=(
                "foundation-freeze regressions",
                "missing formal asset carriers in public workflows",
            ),
            promotion_targets=(
                "cross-module-workspace-routing",
                "project-space-asset-reuse",
            ),
        ),
        SymbolicStageMilestone(
            stage=SymbolicStage.CROSS_MODULE,
            focus="resolve cross-module coupling with runtime, memory pool, tensor-sparse containers, scheduler and workspace surfaces",
            exit_criteria=(
                "desktop shell, scheduler and project space share the same frozen symbolic carriers",
                "shared diagnostics and memory recovery points are reused instead of duplicated inside the symbolic direction",
            ),
            blocked_by=(
                "cross-module coupling remains unresolved",
                "formal assets diverge between symbolic and shared runtime layers",
            ),
            promotion_targets=("performance-closure-hardware-review",),
        ),
        SymbolicStageMilestone(
            stage=SymbolicStage.PERFORMANCE_CLOSURE,
            focus="review AVX2, AVX-512 and CUDA promotions strictly by end-to-end user-visible benefit",
            exit_criteria=(
                "hardware promotion improves user-visible latency or throughput in formal symbolic workflows",
                "long regression windows remain green after any promoted hardware path lands on the mainline",
            ),
            blocked_by=(
                "no measurable end-to-end user-visible gain",
                "numerical stability or integration regressions after hardware promotion",
            ),
            promotion_targets=("frozen-mainline-performance-baseline",),
        ),
    )


def hala_symbolic_stage_milestone_find(
    stage: SymbolicStage | str,
) -> Optional[SymbolicStageMilestone]:
    native = _native_symbolic_stage_milestone_find(stage)
    if native is not None:
        return native

    for milestone in hala_symbolic_stage_milestones():
        if _enum_matches(milestone.stage, stage):
            return milestone
    return None


def hala_symbolic_first_usable_workflow_profiles() -> Tuple[SymbolicFirstUsableWorkflowProfile, ...]:
    native = _native_symbolic_first_usable_workflow_profiles()
    if native is not None:
        return native

    return (
        SymbolicFirstUsableWorkflowProfile(
            capability_id="formal-modeling-domain-capability",
            display_name="Formal Modeling Domain Capability",
            stage=SymbolicStage.FIRST_USABLE,
            workflow_id=SymbolicWorkflowKind.MODELING_DOMAIN,
            primary_asset_kind=SymbolicAssetPackageKind.RESULT_OBJECT,
            primary_asset_path=HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
            acceptance_sample_id="teaching-shared-binomial",
            capability_asset_path=HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET,
            reusable_asset_paths=(
                HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
                HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
            ),
            supporting_asset_paths=(
                HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
                HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
                HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET,
            ),
            review_rule=(
                "promote when algorithm engineers complete modeling and domain-boundary "
                "tasks directly from the frozen result object package and workspace routing"
            ),
        ),
        SymbolicFirstUsableWorkflowProfile(
            capability_id="formal-parser-asset-load-capability",
            display_name="Formal Parser Asset-Load Capability",
            stage=SymbolicStage.FIRST_USABLE,
            workflow_id=SymbolicWorkflowKind.PARSE_ASSET_LOAD,
            primary_asset_kind=SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            primary_asset_path=HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
            acceptance_sample_id="parser-research-piecewise",
            capability_asset_path=HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET,
            reusable_asset_paths=(
                HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
                HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
            ),
            supporting_asset_paths=(
                HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
                HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
                HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
            ),
            review_rule=(
                "promote when parser researchers load formulas and frozen rewrite-cache "
                "assets without temporary translation scripts"
            ),
        ),
        SymbolicFirstUsableWorkflowProfile(
            capability_id="formal-rule-strategy-capability",
            display_name="Formal Rule Strategy Capability",
            stage=SymbolicStage.FIRST_USABLE,
            workflow_id=SymbolicWorkflowKind.RULE_STRATEGY,
            primary_asset_kind=SymbolicAssetPackageKind.HYBRID_SAMPLE,
            primary_asset_path=HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
            acceptance_sample_id="hybrid-symbolic-numeric-summation",
            capability_asset_path=HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET,
            reusable_asset_paths=(
                HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
                HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
            ),
            supporting_asset_paths=(
                HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
                HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
                HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
            ),
            review_rule=(
                "promote when rule-selection tasks reuse the hybrid symbolic-numeric package "
                "and workspace routing without per-task custom glue"
            ),
        ),
    )


def hala_symbolic_first_usable_workflow_profile_find(
    capability: str | SymbolicWorkflowKind,
) -> Optional[SymbolicFirstUsableWorkflowProfile]:
    native = _native_symbolic_first_usable_workflow_profile_find(capability)
    if native is not None:
        return native

    for profile in hala_symbolic_first_usable_workflow_profiles():
        if isinstance(capability, SymbolicWorkflowKind):
            if profile.workflow_id == capability:
                return profile
            continue
        normalized = str(capability).strip()
        if profile.capability_id == normalized or profile.workflow_id.value == normalized:
            return profile
    return None


def _sample_lookup(sample_id: str) -> Optional[SymbolicAcceptanceSample]:
    return hala_symbolic_acceptance_sample_find(sample_id)


def _sample_default_numeric_bindings(sample_id: str) -> Dict[str, float]:
    return dict(_SYMBOLIC_SAMPLE_DEFAULT_NUMERIC_BINDINGS.get(sample_id, {}))


def _resolve_sample_expression_text(
    expr: Any,
    expression_text: Optional[str],
    sample: Optional[SymbolicAcceptanceSample],
) -> Optional[str]:
    if sample is None:
        return expression_text

    sample_node = _canonicalize_expression_text(sample.expression_text)

    if expression_text is not None:
        if _canonicalize_expression_text(expression_text) != sample_node:
            raise ValueError(
                f"symbolic acceptance sample '{sample.sample_id}' does not match the provided expression_text"
            )

    try:
        expr_node = _canonicalize_input(expr)
    except Exception:
        expr_node = None

    if expr_node is not None and expr_node != sample_node:
        raise ValueError(
            f"symbolic acceptance sample '{sample.sample_id}' does not match the provided expr"
        )

    return sample.expression_text


def _safe_eval(expr: Any, bindings: Mapping[str, float]) -> Optional[float]:
    if expr is None:
        return None
    try:
        if isinstance(expr, PureExpr):
            symbol_bindings: Dict[Any, float] = {}
            for name, value in bindings.items():
                symbol = PureSymbol(name)
                symbol_bindings[symbol] = float(value)
                symbol_bindings[name] = float(value)
            return float(expr.eval(symbol_bindings))
        return float(expr.subs(bindings).evalf())
    except Exception:
        return None


def _symbolic_first_usable_profile_input(
    profile: SymbolicFirstUsableWorkflowProfile,
) -> Tuple[Any, str]:
    if profile.workflow_id == SymbolicWorkflowKind.MODELING_DOMAIN:
        expression_text = "((x + 1)^2) + ((x + 1)^2)"
        return _symbolic_default_teaching_expr(), expression_text
    if profile.workflow_id == SymbolicWorkflowKind.PARSE_ASSET_LOAD:
        sample = _sample_lookup(profile.acceptance_sample_id)
        if sample is None:
            raise ValueError(f"missing symbolic acceptance sample: {profile.acceptance_sample_id}")
        return sample.expression_text, sample.expression_text
    if profile.workflow_id == SymbolicWorkflowKind.RULE_STRATEGY:
        expression_text = "Sum((x + 1)^2, {x, 0, 8})"
        return _symbolic_default_hybrid_expr(), expression_text
    raise ValueError(f"unsupported symbolic first-usable workflow: {profile.workflow_id}")


def _symbolic_first_usable_primary_payload(
    profile: SymbolicFirstUsableWorkflowProfile,
    expr: Any,
    expression_text: str,
) -> Mapping[str, Any]:
    if profile.primary_asset_kind == SymbolicAssetPackageKind.RESULT_OBJECT:
        return _plain_value(
            hala_symbolic_result_object_package(expr, expression_text=expression_text)
        )
    if profile.primary_asset_kind == SymbolicAssetPackageKind.RULE_REWRITE_CACHE:
        return _plain_value(
            hala_symbolic_rule_rewrite_cache_package(
                expr,
                expression_text=expression_text,
            )
        )
    if profile.primary_asset_kind == SymbolicAssetPackageKind.HYBRID_SAMPLE:
        return _plain_value(
            hala_symbolic_hybrid_sample_package(
                expr,
                expression_text=expression_text,
                sample_id=profile.acceptance_sample_id,
            )
        )
    raise ValueError(f"unsupported symbolic asset pack: {profile.primary_asset_kind}")


def _symbolic_first_usable_capability_from_profile(
    profile: SymbolicFirstUsableWorkflowProfile,
    *,
    frozen: bool,
    foundation_ready: bool,
) -> SymbolicFirstUsableWorkflowCapability:
    expr, expression_text = _symbolic_first_usable_profile_input(profile)
    sample = _sample_lookup(profile.acceptance_sample_id)
    if sample is None:
        raise ValueError(f"missing symbolic acceptance sample: {profile.acceptance_sample_id}")
    primary_asset_pack = hala_symbolic_formal_asset_pack_find(profile.primary_asset_kind)
    if primary_asset_pack is None:
        raise ValueError(f"missing symbolic asset pack: {profile.primary_asset_kind}")

    workspace = hala_symbolic_workspace_entry(
        expr,
        workflow_kind=profile.workflow_id,
        asset_kind=profile.primary_asset_kind,
        expression_text=expression_text,
        sample_id=profile.acceptance_sample_id,
        frozen=frozen,
    )
    ready_for_public_reuse = (
        foundation_ready
        and workspace.status == "ok"
        and workspace.acceptance_report.passed
    )

    diagnostics: List[DiagnosticRecord] = [
        _diagnostic(
            "HALA_SYMBOLIC_FIRST_USABLE_CAPABILITY_BUILT",
            DiagnosticSeverity.INFO,
            "first-usable symbolic workflow capability reuses frozen asset carriers directly",
            capability_id=profile.capability_id,
            workflow_id=profile.workflow_id.value,
            primary_asset_path=profile.primary_asset_path,
        )
    ]
    if ready_for_public_reuse:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_FIRST_USABLE_CAPABILITY_READY",
                DiagnosticSeverity.INFO,
                "first-usable symbolic workflow capability is ready for direct public reuse",
                capability_id=profile.capability_id,
                acceptance_sample_id=profile.acceptance_sample_id,
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_FIRST_USABLE_CAPABILITY_BLOCKED",
                DiagnosticSeverity.WARNING,
                "first-usable symbolic workflow capability is blocked by foundation readiness or workspace acceptance state",
                capability_id=profile.capability_id,
                foundation_ready=foundation_ready,
                workspace_status=workspace.status,
                acceptance_passed=workspace.acceptance_report.passed,
            )
        )

    return SymbolicFirstUsableWorkflowCapability(
        capability_id=profile.capability_id,
        display_name=profile.display_name,
        asset_path=profile.capability_asset_path,
        stage=profile.stage,
        workflow_id=profile.workflow_id,
        primary_asset_kind=profile.primary_asset_kind,
        acceptance_sample=sample,
        primary_asset_pack=primary_asset_pack,
        primary_asset_payload=_symbolic_first_usable_primary_payload(
            profile,
            expr,
            expression_text,
        ),
        workspace_entry=workspace,
        reusable_asset_paths=profile.reusable_asset_paths,
        supporting_asset_paths=profile.supporting_asset_paths,
        review_rule=profile.review_rule,
        ready_for_public_reuse=ready_for_public_reuse,
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_first_usable_capabilities(
    *,
    frozen: bool = False,
) -> Tuple[SymbolicFirstUsableWorkflowCapability, ...]:
    foundation_ready = hala_symbolic_foundation_freeze_ready(frozen=frozen)
    native_capabilities = tuple(
        _native_symbolic_first_usable_capability(
            profile.capability_id,
            frozen=frozen,
            foundation_ready=foundation_ready,
        )
        for profile in hala_symbolic_first_usable_workflow_profiles()
    )
    if all(capability is not None for capability in native_capabilities):
        return tuple(
            capability
            for capability in native_capabilities
            if capability is not None
        )
    return tuple(
        _symbolic_first_usable_capability_from_profile(
            profile,
            frozen=frozen,
            foundation_ready=foundation_ready,
        )
        for profile in hala_symbolic_first_usable_workflow_profiles()
    )


def hala_symbolic_first_usable_capability_find(
    capability: str | SymbolicWorkflowKind,
    *,
    frozen: bool = False,
) -> Optional[SymbolicFirstUsableWorkflowCapability]:
    profile = hala_symbolic_first_usable_workflow_profile_find(capability)
    if profile is None:
        return None
    foundation_ready = hala_symbolic_foundation_freeze_ready(frozen=frozen)
    native_capability = _native_symbolic_first_usable_capability(
        capability,
        frozen=frozen,
        foundation_ready=foundation_ready,
    )
    if native_capability is not None:
        return native_capability
    return _symbolic_first_usable_capability_from_profile(
        profile,
        frozen=frozen,
        foundation_ready=foundation_ready,
    )


def hala_symbolic_result_object_package(expr: Any, *, expression_text: Optional[str] = None) -> SymbolicResultObjectPackage:
    native = _native_symbolic_result_object_package(
        expr,
        expression_text=expression_text,
    )
    if native is not None:
        return native

    expression_object = hala_symbolic_expression_object(expr, expression_text=expression_text)
    shared_index = hala_symbolic_shared_subexpression_index(expr, expression_text=expression_text)
    diagnostics: List[DiagnosticRecord] = []
    if expression_object.status != "ok":
        diagnostics.append(_diagnostic("HALA_SYMBOLIC_RESULT_OBJECT_INVALID", DiagnosticSeverity.WARNING, "result object package captured validation issues", validation_issue_count=expression_object.validation_issue_count))
    return SymbolicResultObjectPackage(
        package_id=SymbolicAssetPackageKind.RESULT_OBJECT,
        asset_path=HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
        frozen_objects=hala_symbolic_frozen_objects(),
        expression_object=expression_object,
        node_tag_table=hala_symbolic_node_tag_table(),
        shared_subexpression_index=shared_index,
        ir_version_descriptor=hala_symbolic_ir_version_descriptor(),
        workspace_targets=_symbolic_workspace_targets(),
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_rule_rewrite_cache_package(
    expr: Any,
    *,
    expression_text: Optional[str] = None,
    selected_strategy: str = _SYMBOLIC_DEFAULT_REWRITE_STRATEGY,
    rewrite_rules: Sequence[str] = _SYMBOLIC_DEFAULT_REWRITE_RULES,
) -> SymbolicRuleRewriteCachePackage:
    effective_strategy = selected_strategy or _SYMBOLIC_DEFAULT_REWRITE_STRATEGY
    effective_rules = tuple(rewrite_rules)
    native = _native_symbolic_rule_rewrite_cache_package(
        expr,
        expression_text=expression_text,
        selected_strategy=effective_strategy,
        rewrite_rules=effective_rules,
    )
    if native is not None:
        return native

    expression_object = hala_symbolic_expression_object(expr, expression_text=expression_text)
    shared_index = hala_symbolic_shared_subexpression_index(expr, expression_text=expression_text)
    cache_keys = (
        f"expr:{expression_object.structural_hash:08x}",
        f"strategy:{effective_strategy}",
        f"shared:{shared_index.shared_entry_count}",
    )
    diagnostics: List[DiagnosticRecord] = []
    if shared_index.shared_entry_count == 0:
        diagnostics.append(_diagnostic("HALA_SYMBOLIC_RULE_CACHE_NO_SHARED_SUBEXPR", DiagnosticSeverity.INFO, "rewrite cache package contains no repeated subexpression evidence", structural_hash=f"{expression_object.structural_hash:08x}"))
    return SymbolicRuleRewriteCachePackage(
        package_id=SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
        asset_path=HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
        frozen_objects=hala_symbolic_frozen_objects(),
        expression_text=expression_object.expression_text,
        normalized_expression_text=expression_object.normalized_expression_text,
        expression_object=expression_object,
        node_tag_table=hala_symbolic_node_tag_table(),
        ir_version_descriptor=hala_symbolic_ir_version_descriptor(),
        selected_strategy=effective_strategy,
        rewrite_rules=effective_rules,
        shared_subexpression_index=shared_index,
        reusable_cache_keys=cache_keys,
        workspace_targets=_symbolic_workspace_targets(),
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_hybrid_sample_package(
    expr: Any,
    *,
    expression_text: Optional[str] = None,
    numeric_bindings: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
) -> SymbolicHybridSamplePackage:
    sample = _sample_lookup(sample_id) if sample_id else None
    if sample_id and sample is None:
        raise ValueError(f"unknown symbolic acceptance sample: {sample_id}")
    effective_expression_text = _resolve_sample_expression_text(expr, expression_text, sample)
    bindings = _sample_default_numeric_bindings(sample.sample_id) if sample is not None else {}
    if numeric_bindings:
        bindings.update({name: float(value) for name, value in numeric_bindings.items()})
    if (expr is not None or expression_text is not None) and effective_expression_text:
        native = _native_symbolic_hybrid_sample_package(
            effective_expression_text,
            numeric_bindings=bindings,
            sample_id=sample.sample_id if sample is not None else None,
        )
        if native is not None:
            return native

    expression_object = hala_symbolic_expression_object(
        expr,
        expression_text=effective_expression_text,
    )
    shared_index = hala_symbolic_shared_subexpression_index(
        expr,
        expression_text=effective_expression_text,
    )
    preview = _safe_eval(expr, bindings) if bindings else None
    diagnostics: List[DiagnosticRecord] = []
    if preview is None and bindings:
        diagnostics.append(_diagnostic("HALA_SYMBOLIC_HYBRID_PREVIEW_UNAVAILABLE", DiagnosticSeverity.WARNING, "hybrid symbolic-numeric sample package could not produce a numeric preview", binding_keys=sorted(bindings)))
    return SymbolicHybridSamplePackage(
        package_id=SymbolicAssetPackageKind.HYBRID_SAMPLE,
        asset_path=HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
        frozen_objects=hala_symbolic_frozen_objects(),
        expression_object=expression_object,
        node_tag_table=hala_symbolic_node_tag_table(),
        shared_subexpression_index=shared_index,
        ir_version_descriptor=hala_symbolic_ir_version_descriptor(),
        numeric_bindings=bindings,
        numeric_preview=preview,
        acceptance_sample_id=sample.sample_id if sample is not None else None,
        workspace_targets=_symbolic_workspace_targets(),
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_workspace_entry(
    expr: Any,
    workflow_kind: SymbolicWorkflowKind,
    asset_kind: SymbolicAssetPackageKind,
    *,
    expression_text: Optional[str] = None,
    sample_id: Optional[str] = None,
    frozen: bool = False,
) -> SymbolicWorkspaceEntry:
    workflow_contract = hala_symbolic_workflow_contract_find(workflow_kind)
    primary_asset_pack = hala_symbolic_formal_asset_pack_find(asset_kind)
    if workflow_contract is None:
        raise ValueError(f"unknown symbolic workflow kind: {workflow_kind}")
    if primary_asset_pack is None:
        raise ValueError(f"unknown symbolic asset pack kind: {asset_kind}")
    sample = _sample_lookup(sample_id) if sample_id else None
    if sample_id and sample is None:
        raise ValueError(f"unknown symbolic acceptance sample: {sample_id}")
    effective_expression_text = _resolve_sample_expression_text(expr, expression_text, sample)
    native_payload = None
    if effective_expression_text:
        native_payload = _native_symbolic_workspace_entry_payload(
            effective_expression_text,
            workflow_kind=workflow_kind,
            asset_kind=asset_kind,
            sample_id=sample.sample_id if sample is not None else None,
        )
    if native_payload is not None:
        expression_object = native_payload["expression_object"]
        shared_index = native_payload["shared_subexpression_index"]
        node_tag_table = native_payload["node_tag_table"]
        ir_version_descriptor = native_payload["ir_version_descriptor"]
        frozen_objects = native_payload["frozen_objects"]
        acceptance_gate = native_payload["acceptance_gate"]
        report = native_payload["acceptance_report"]
        workflow_contract = native_payload["workflow_contract"] or workflow_contract
        primary_asset_pack = native_payload["primary_asset_pack"] or primary_asset_pack
        native_sample_id = native_payload["acceptance_sample_id"]
        if sample is None and native_sample_id:
            sample = _sample_lookup(native_sample_id)
        desktop_shell_entry = native_payload["desktop_shell_entry"]
        scheduler_entry = native_payload["scheduler_entry"]
        project_space_entry = native_payload["project_space_entry"]
        frozen_workspace_targets = native_payload["workspace_targets"]
        status = native_payload["status"]
    else:
        expression_object = hala_symbolic_expression_object(
            expr,
            expression_text=effective_expression_text,
        )
        shared_index = hala_symbolic_shared_subexpression_index(
            expr,
            expression_text=effective_expression_text,
        )
        node_tag_table = hala_symbolic_node_tag_table()
        ir_version_descriptor = hala_symbolic_ir_version_descriptor()
        frozen_objects = hala_symbolic_frozen_objects()
        frozen_workspace_targets = _symbolic_workspace_targets()
        desktop_shell_entry = frozen_workspace_targets[0]
        scheduler_entry = frozen_workspace_targets[1]
        project_space_entry = frozen_workspace_targets[2]
        acceptance_gate = hala_symbolic_acceptance_gate()
        report = hala_symbolic_acceptance_report(
            expression_object,
            shared_index,
            gate=acceptance_gate,
            sample=sample,
        )
        status = "ok" if expression_object.status == "ok" else "invalid_tree"

    diagnostics: List[DiagnosticRecord] = []
    surface_packet = hala_symbolic_surface_packet(frozen=frozen)
    using_python_fallback = native_payload is None

    if sample is not None:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_WORKSPACE_SAMPLE_BOUND",
                DiagnosticSeverity.INFO,
                "workspace entry is bound to a frozen symbolic acceptance sample",
                sample_id=sample.sample_id,
                workflow_id=workflow_kind.value,
                asset_pack_id=asset_kind.value,
            )
        )
        if workflow_kind not in sample.required_workflows:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_WORKSPACE_SAMPLE_WORKFLOW_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "workspace workflow does not match the frozen acceptance sample contract",
                    sample_id=sample.sample_id,
                    workflow_id=workflow_kind.value,
                    required_workflows=[item.value for item in sample.required_workflows],
                )
            )
            if status == "ok":
                status = "sample_workflow_mismatch"

    if workflow_kind not in primary_asset_pack.workflow_mask:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_WORKSPACE_ASSET_WORKFLOW_MISMATCH",
                DiagnosticSeverity.WARNING,
                "workspace asset pack does not advertise the selected symbolic workflow",
                workflow_id=workflow_kind.value,
                asset_pack_id=asset_kind.value,
                advertised_workflows=[item.value for item in primary_asset_pack.workflow_mask],
            )
        )
        if status == "ok":
            status = "workflow_asset_mismatch"

    if not surface_packet.native_library_loaded:
        diagnostics.append(
            _diagnostic(
                (
                    "HALA_SYMBOLIC_WORKSPACE_FALLBACK_ACTIVE"
                    if using_python_fallback
                    else "HALA_SYMBOLIC_WORKSPACE_NATIVE_PENDING"
                ),
                (
                    DiagnosticSeverity.INFO
                    if using_python_fallback
                    else DiagnosticSeverity.WARNING
                ),
                (
                    "workspace routing is using the frozen Python fallback because the native symbolic backend is unavailable"
                    if using_python_fallback
                    else "workspace routing is available but the native symbolic backend is not loaded"
                ),
                selected_backend=surface_packet.selected_backend,
                fallback_backend=surface_packet.fallback_backend,
                workflow_id=workflow_kind.value,
                asset_pack_id=asset_kind.value,
            )
        )
        if status == "ok" and not using_python_fallback:
            status = "native_backend_pending"

    if status == "ok":
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_WORKSPACE_READY",
                DiagnosticSeverity.INFO,
                "workspace entry is ready for desktop shell, scheduler and project-space routing",
                workflow_id=workflow_kind.value,
                asset_pack_id=asset_kind.value,
                sample_id=sample.sample_id if sample is not None else None,
            )
        )

    return SymbolicWorkspaceEntry(
        frozen_objects=frozen_objects,
        expression_object=expression_object,
        node_tag_table=node_tag_table,
        shared_subexpression_index=shared_index,
        ir_version_descriptor=ir_version_descriptor,
        acceptance_gate=acceptance_gate,
        acceptance_report=report,
        acceptance_sample_id=sample.sample_id if sample is not None else None,
        workflow_contract=workflow_contract,
        primary_asset_pack=primary_asset_pack,
        desktop_shell_entry=desktop_shell_entry,
        scheduler_entry=scheduler_entry,
        project_space_entry=project_space_entry,
        workspace_targets=frozen_workspace_targets,
        diagnostics=tuple(diagnostics),
        status=status,
    )


def hala_symbolic_pack_to_json(value: Any, *, indent: int = 2) -> str:
    return json.dumps(_plain_value(value), indent=indent, ensure_ascii=False, sort_keys=True)


def hala_symbolic_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(hala_symbolic_pack_to_json(value, indent=indent), encoding="utf-8")
    return output_path


def hala_symbolic_surface_packet(*, frozen: bool = False) -> PythonSurfaceBackendPacket:
    if frozen:
        return PythonSurfaceBackendPacket(
            surface="symbolic",
            selected_backend="c_ctypes",
            fallback_backend="python",
            native_library_loaded=True,
            available_backends={
                "c_ctypes": True,
                "c_pybind": True,
                "rust": False,
                "zig": False,
            },
            operations=tuple(_SYMBOLIC_PUBLIC_OPERATIONS),
            diagnostics=(
                DiagnosticRecord(
                    code="HALA_SYMBOLIC_CTYPES_ACTIVE",
                    severity=DiagnosticSeverity.INFO,
                    message="symbolic surface is dispatching through the ctypes native bridge",
                    context={"backend": "c_ctypes"},
                ),
            ),
        )

    probe = symbolic_native_probe()
    backends = dict(available_native_backends())
    backends["c_ctypes"] = probe.foundation_ready

    diagnostics: Tuple[DiagnosticRecord, ...]
    if probe.foundation_ready:
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SYMBOLIC_CTYPES_ACTIVE",
                severity=DiagnosticSeverity.INFO,
                message="symbolic surface is dispatching through the ctypes native bridge",
                context={"backend": "c_ctypes"},
            ),
        )
        selected_backend = "c_ctypes"
        native_library_loaded = True
    elif probe.library_loaded:
        if probe.missing_foundation_exports:
            fallback_message = (
                "symbolic surface is using the Python fallback because the loaded "
                "ctypes library does not expose the required symbolic foundation exports"
            )
        else:
            fallback_message = (
                "symbolic surface is using the Python fallback because the loaded "
                "ctypes library failed the symbolic foundation contract smoke check"
            )
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SYMBOLIC_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message=fallback_message,
                context={
                    "missing_exports": list(probe.missing_foundation_exports[:8]),
                    "missing_export_count": len(probe.missing_foundation_exports),
                    "foundation_contract_diagnostic": probe.foundation_contract_diagnostic,
                },
            ),
        )
        selected_backend = "python"
        native_library_loaded = False
    elif any(backends.values()):
        enabled = sorted(name for name, is_enabled in backends.items() if is_enabled)
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SYMBOLIC_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.INFO,
                message="symbolic surface is using the Python fallback because the ctypes bridge is unavailable",
                context={"available_native_backends": enabled},
            ),
        )
        selected_backend = "python"
        native_library_loaded = False
    else:
        diagnostics = (
            DiagnosticRecord(
                code="HALA_SYMBOLIC_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message="symbolic surface is using the Python fallback because no symbolic native backend is currently available",
                context={"preferred_backend": "c_ctypes"},
            ),
        )
        selected_backend = "python"
        native_library_loaded = False

    return PythonSurfaceBackendPacket(
        surface="symbolic",
        selected_backend=selected_backend,
        fallback_backend="python",
        native_library_loaded=native_library_loaded,
        available_backends=backends,
        operations=tuple(_SYMBOLIC_PUBLIC_OPERATIONS),
        diagnostics=diagnostics,
    )


def _symbolic_default_teaching_expr() -> PureExpr:
    x = PureSymbol("x")
    shared_binomial = Pow(Add(x, PureInteger(1)), PureInteger(2))
    return Add(shared_binomial, shared_binomial)


def _symbolic_default_hybrid_expr() -> PureExpr:
    x = PureSymbol("x")
    return PureSum(Pow(Add(x, PureInteger(1)), PureInteger(2)), x, PureInteger(0), PureInteger(8))


def _symbolic_literal_semantic_probes() -> Tuple[Dict[str, Any], ...]:
    probes = (
        ("empty-tuple-literal", "()", "TUPLE"),
        ("empty-list-literal", "{}", "LIST"),
        ("empty-sequence-literal", "[]", "SEQUENCE"),
    )
    results: List[Dict[str, Any]] = []
    for probe_id, expression_text, expected_root_tag in probes:
        node = _canonicalize_input(expression_text, expression_text=expression_text)
        expression_object = hala_symbolic_expression_object(
            expression_text,
            expression_text=expression_text,
        )
        results.append(
            {
                "probe_id": probe_id,
                "expression_text": expression_text,
                "expected_root_tag": expected_root_tag,
                "expected_child_count": 0,
                "actual_root_tag": expression_object.root_tag,
                "actual_child_count": len(node.children),
                "validation_issue_count": expression_object.validation_issue_count,
                "status": expression_object.status,
            }
        )
    return tuple(results)


def _symbolic_teaching_sample_asset() -> Dict[str, Any]:
    sample = _sample_lookup("teaching-shared-binomial")
    if sample is None:
        raise ValueError("missing teaching-shared-binomial acceptance sample")
    workspace = hala_symbolic_workspace_entry(
        _symbolic_default_teaching_expr(),
        workflow_kind=SymbolicWorkflowKind.MODELING_DOMAIN,
        asset_kind=SymbolicAssetPackageKind.RESULT_OBJECT,
        sample_id=sample.sample_id,
    )
    return {
        "asset_path": HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET,
        "frozen_objects": hala_symbolic_frozen_objects(),
        "sample": sample,
        "acceptance_gate": hala_symbolic_acceptance_gate(),
        "acceptance_report": workspace.acceptance_report,
        "result_object_asset": HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
        "workspace_entry_asset": HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
        "literal_semantic_probes": _symbolic_literal_semantic_probes(),
        "workspace_targets": _symbolic_workspace_targets(),
    }


def _symbolic_research_sample_asset() -> Dict[str, Any]:
    sample = _sample_lookup("parser-research-piecewise")
    if sample is None:
        raise ValueError("missing parser-research-piecewise acceptance sample")
    workspace = hala_symbolic_workspace_entry(
        sample.expression_text,
        workflow_kind=SymbolicWorkflowKind.PARSE_ASSET_LOAD,
        asset_kind=SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
        sample_id=sample.sample_id,
    )
    template_asset = next(
        asset
        for asset in hala_symbolic_template_assets()
        if asset.asset_id == "lexer_parser_reproduction_sample"
    )
    workflow = next(
        contract
        for contract in hala_symbolic_workflow_contracts()
        if contract.workflow_id == SymbolicWorkflowKind.PARSE_ASSET_LOAD
    )
    return {
        "asset_path": HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
        "frozen_objects": hala_symbolic_frozen_objects(),
        "sample": sample,
        "acceptance_gate": hala_symbolic_acceptance_gate(),
        "acceptance_report": workspace.acceptance_report,
        "workspace_status": workspace.status,
        "primary_asset_pack": workspace.primary_asset_pack,
        "required_tag_names": ["PIECEWISE", "GE", "LT", "NEG", "POW"],
        "required_workflows": [SymbolicWorkflowKind.PARSE_ASSET_LOAD],
        "rule_rewrite_cache_asset": HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
        "template_assets": [template_asset],
        "literal_semantic_probes": _symbolic_literal_semantic_probes(),
        "workflow_contracts": [workflow],
        "workspace_targets": _symbolic_workspace_targets(),
    }


def _symbolic_hardware_profile_asset() -> Dict[str, Any]:
    return hala_symbolic_hardware_promotion_evaluation(frozen=True).to_dict()


def _symbolic_sample_evaluations(
    *,
    frozen: bool = False,
) -> Tuple[SymbolicAcceptanceEvaluation, ...]:
    sample_bindings = (
        (
            "teaching-shared-binomial",
            SymbolicWorkflowKind.MODELING_DOMAIN,
            SymbolicAssetPackageKind.RESULT_OBJECT,
            _symbolic_default_teaching_expr(),
            "((x + 1)^2) + ((x + 1)^2)",
        ),
        (
            "parser-research-piecewise",
            SymbolicWorkflowKind.PARSE_ASSET_LOAD,
            SymbolicAssetPackageKind.RULE_REWRITE_CACHE,
            "Piecewise((x^2, x >= 0), (-x, x < 0))",
            "Piecewise((x^2, x >= 0), (-x, x < 0))",
        ),
        (
            "hybrid-symbolic-numeric-summation",
            SymbolicWorkflowKind.RULE_STRATEGY,
            SymbolicAssetPackageKind.HYBRID_SAMPLE,
            _symbolic_default_hybrid_expr(),
            "Sum((x + 1)^2, {x, 0, 8})",
        ),
    )
    evaluations: List[SymbolicAcceptanceEvaluation] = []

    for sample_id, workflow_kind, asset_kind, expr, expression_text in sample_bindings:
        sample = _sample_lookup(sample_id)
        if sample is None:
            raise ValueError(f"missing symbolic acceptance sample: {sample_id}")
        workspace = hala_symbolic_workspace_entry(
            expr,
            workflow_kind=workflow_kind,
            asset_kind=asset_kind,
            expression_text=expression_text,
            sample_id=sample_id,
            frozen=frozen,
        )
        evaluations.append(
            SymbolicAcceptanceEvaluation(
                sample=sample,
                workflow_id=workflow_kind,
                asset_pack_id=asset_kind,
                asset_path=workspace.primary_asset_pack.asset_path,
                expression_object=workspace.expression_object,
                acceptance_report=workspace.acceptance_report,
                workspace_targets=workspace.workspace_targets,
                workspace_status=workspace.status,
                passed=workspace.status == "ok" and workspace.acceptance_report.passed,
            )
        )

    return tuple(evaluations)


def hala_symbolic_foundation_freeze_snapshot(
    *,
    frozen: bool = True,
) -> SymbolicFoundationFreezeSnapshot:
    evaluations = _symbolic_sample_evaluations(frozen=frozen)
    surface_packet = hala_symbolic_surface_packet(frozen=frozen)
    diagnostics: List[DiagnosticRecord] = []
    evaluation_count = len(evaluations)
    passed_evaluation_count = sum(1 for item in evaluations if item.passed)
    functionality_pass_count = sum(1 for item in evaluations if item.acceptance_report.functionality_pass)
    stability_pass_count = sum(1 for item in evaluations if item.acceptance_report.stability_pass)
    performance_pass_count = sum(1 for item in evaluations if item.acceptance_report.performance_pass)
    minimum_functionality_score = min(item.acceptance_report.functionality_score for item in evaluations)
    minimum_stability_score = min(item.acceptance_report.stability_score for item in evaluations)
    minimum_performance_score = min(item.acceptance_report.performance_score for item in evaluations)
    foundation_ready = (
        surface_packet.native_library_loaded
        and passed_evaluation_count == evaluation_count
    )

    diagnostics.append(
        _diagnostic(
            "HALA_SYMBOLIC_FOUNDATION_SNAPSHOT_BUILT",
            DiagnosticSeverity.INFO,
            "foundation-freeze snapshot aggregates teaching, parser research and hybrid symbolic-numeric samples",
            sample_ids=[item.sample.sample_id for item in evaluations],
            workflow_ids=[item.workflow_id.value for item in evaluations],
        )
    )

    if not foundation_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_FOUNDATION_SNAPSHOT_BLOCKED",
                DiagnosticSeverity.WARNING,
                "foundation-freeze snapshot is blocked by failed acceptance samples or a missing native symbolic backend",
                native_library_loaded=surface_packet.native_library_loaded,
                failed_sample_ids=[item.sample.sample_id for item in evaluations if not item.passed],
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_FOUNDATION_SNAPSHOT_READY",
                DiagnosticSeverity.INFO,
                "foundation-freeze snapshot confirms that frozen symbolic objects are ready for formal reuse",
                passed_sample_count=passed_evaluation_count,
            )
        )

    return SymbolicFoundationFreezeSnapshot(
        packet=HALA_SYMBOLIC_FOUNDATION_PACKET,
        stage=SymbolicStage.FOUNDATION_FREEZE,
        schema_version=HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        version_tag=HALA_SYMBOLIC_OBJECT_VERSION_TAG,
        foundation_ready=foundation_ready,
        surface_packet=surface_packet,
        acceptance_gate=hala_symbolic_acceptance_gate(),
        evaluations=evaluations,
        evaluation_count=evaluation_count,
        passed_evaluation_count=passed_evaluation_count,
        functionality_pass_count=functionality_pass_count,
        stability_pass_count=stability_pass_count,
        performance_pass_count=performance_pass_count,
        minimum_functionality_score=minimum_functionality_score,
        minimum_stability_score=minimum_stability_score,
        minimum_performance_score=minimum_performance_score,
        frozen_objects=hala_symbolic_frozen_objects(),
        public_capabilities=_symbolic_public_capabilities(),
        internal_validation_capabilities=_symbolic_internal_validation_capabilities(),
        runtime_alignment=_symbolic_runtime_alignment(),
        integration_targets=_symbolic_integration_targets(),
        reference_profiles=_symbolic_reference_profiles(),
        formal_object_ids=tuple(item.object_id for item in hala_symbolic_formal_objects()),
        formal_asset_pack_ids=tuple(item.pack_id for item in hala_symbolic_formal_asset_packs()),
        workflow_ids=tuple(item.workflow_id for item in hala_symbolic_workflow_contracts()),
        template_asset_ids=tuple(item.asset_id for item in hala_symbolic_template_assets()),
        external_bridge_ids=tuple(item.bridge_id for item in hala_symbolic_external_bridges()),
        capability_commitment_ids=tuple(
            item.capability_id for item in hala_symbolic_capability_commitments()
        ),
        stage_milestones=hala_symbolic_stage_milestones(),
        delivery_audit_asset=_symbolic_foundation_delivery_audit_asset_path(),
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_foundation_freeze_ready(*, frozen: bool = True) -> bool:
    return hala_symbolic_foundation_freeze_snapshot(frozen=frozen).foundation_ready


def hala_symbolic_first_usable_packet(
    *,
    frozen: bool = False,
) -> SymbolicFirstUsablePacket:
    capabilities = hala_symbolic_first_usable_capabilities(frozen=frozen)
    surface_packet = hala_symbolic_surface_packet(frozen=frozen)
    stage_milestone = hala_symbolic_stage_milestone_find(SymbolicStage.FIRST_USABLE)
    foundation_ready = hala_symbolic_foundation_freeze_ready(frozen=frozen)
    ready_capability_count = sum(
        1 for capability in capabilities if capability.ready_for_public_reuse
    )
    first_usable_ready = foundation_ready and ready_capability_count == len(capabilities)
    supporting_asset_paths = tuple(
        sorted(
            {
                HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
                HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
                *(
                    asset_path
                    for capability in capabilities
                    for asset_path in (
                        capability.asset_path,
                        *capability.reusable_asset_paths,
                        *capability.supporting_asset_paths,
                    )
                ),
            }
        )
    )

    diagnostics: List[DiagnosticRecord] = [
        _diagnostic(
            "HALA_SYMBOLIC_FIRST_USABLE_PACKET_BUILT",
            DiagnosticSeverity.INFO,
            "first-usable symbolic packet promotes formal workflow carriers above the foundation-freeze layer",
            capability_ids=[capability.capability_id for capability in capabilities],
            workflow_ids=[capability.workflow_id.value for capability in capabilities],
        )
    ]
    if first_usable_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_FIRST_USABLE_PACKET_READY",
                DiagnosticSeverity.INFO,
                "first-usable symbolic packet is ready for direct public workflow reuse",
                ready_capability_count=ready_capability_count,
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_FIRST_USABLE_PACKET_BLOCKED",
                DiagnosticSeverity.WARNING,
                "first-usable symbolic packet is blocked by foundation readiness or incomplete workflow promotion",
                foundation_ready=foundation_ready,
                ready_capability_count=ready_capability_count,
                blocked_capability_ids=[
                    capability.capability_id
                    for capability in capabilities
                    if not capability.ready_for_public_reuse
                ],
            )
        )
    if not surface_packet.native_library_loaded:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_FIRST_USABLE_NATIVE_PENDING",
                DiagnosticSeverity.WARNING,
                "first-usable workflow promotion is available through Python fallback but the native symbolic backend is not loaded",
                selected_backend=surface_packet.selected_backend,
                fallback_backend=surface_packet.fallback_backend,
            )
        )

    return SymbolicFirstUsablePacket(
        packet=HALA_SYMBOLIC_FIRST_USABLE_PACKET,
        stage=SymbolicStage.FIRST_USABLE,
        schema_version=HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        version_tag=HALA_SYMBOLIC_OBJECT_VERSION_TAG,
        foundation_ready=foundation_ready,
        first_usable_ready=first_usable_ready,
        surface_packet=surface_packet,
        capabilities=capabilities,
        capability_count=len(capabilities),
        ready_capability_count=ready_capability_count,
        capability_ids=tuple(capability.capability_id for capability in capabilities),
        workflow_ids=tuple(capability.workflow_id for capability in capabilities),
        supporting_asset_paths=supporting_asset_paths,
        stage_milestone=stage_milestone,
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_cross_module_packet(
    *,
    frozen: bool = False,
) -> SymbolicCrossModulePacket:
    surface_packet = hala_symbolic_surface_packet(frozen=frozen)
    first_usable_packet = hala_symbolic_first_usable_packet(frozen=frozen)
    workspace_entry = hala_symbolic_workspace_entry(
        _symbolic_default_teaching_expr(),
        workflow_kind=SymbolicWorkflowKind.MODELING_DOMAIN,
        asset_kind=SymbolicAssetPackageKind.RESULT_OBJECT,
        sample_id="teaching-shared-binomial",
        frozen=frozen,
    )
    review_commitments = hala_symbolic_cross_module_review_commitments()
    stage_milestone = hala_symbolic_stage_milestone_find(SymbolicStage.CROSS_MODULE)
    integration_targets = _symbolic_integration_targets()
    workspace_targets = _symbolic_workspace_targets()

    shared_integration_targets = tuple(
        target
        for target in integration_targets
        if all(
            target in capability.primary_asset_pack.integration_targets
            for capability in first_usable_packet.capabilities
        )
    )
    project_space_asset_paths = tuple(
        sorted(
            {
                HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
                *(
                    capability.primary_asset_pack.asset_path
                    for capability in first_usable_packet.capabilities
                    if "project_space" in capability.primary_asset_pack.integration_targets
                ),
            }
        )
    )
    active_external_bridge_ids = tuple(
        bridge.bridge_id
        for bridge in hala_symbolic_external_bridges()
        if bridge.commitment == SymbolicCommitmentLevel.INTERNAL_VALIDATION
    )
    workspace_routing_ready = (
        first_usable_packet.first_usable_ready
        and workspace_entry.status == "ok"
        and tuple(workspace_entry.workspace_targets) == workspace_targets
        and shared_integration_targets == integration_targets
    )
    project_space_asset_reuse_ready = (
        first_usable_packet.first_usable_ready
        and len(project_space_asset_paths) == len(first_usable_packet.capabilities) + 1
        and all(
            "project_space" in capability.primary_asset_pack.integration_targets
            for capability in first_usable_packet.capabilities
        )
    )
    external_bridge_retirement_ready = (
        workspace_routing_ready and project_space_asset_reuse_ready
    )
    cross_module_ready = (
        external_bridge_retirement_ready and not active_external_bridge_ids
    )
    supporting_asset_paths = tuple(
        sorted(
            {
                HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
                HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET,
                HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
                HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
                HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
                *project_space_asset_paths,
                *(
                    asset_path
                    for commitment in review_commitments
                    for asset_path in commitment.supporting_assets
                    if asset_path != _symbolic_cross_module_packet_asset_path()
                ),
            }
        )
    )

    diagnostics: List[DiagnosticRecord] = [
        _diagnostic(
            "HALA_SYMBOLIC_CROSS_MODULE_PACKET_BUILT",
            DiagnosticSeverity.INFO,
            "cross-module symbolic packet captures shared workspace routing and project-space asset reuse evidence",
            packet_asset_path=_symbolic_cross_module_packet_asset_path(),
            review_commitment_ids=[
                commitment.capability_id for commitment in review_commitments
            ],
            workspace_status=workspace_entry.status,
        )
    ]
    if workspace_routing_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_CROSS_MODULE_ROUTING_READY",
                DiagnosticSeverity.INFO,
                "desktop shell, scheduler and project space consume the same symbolic workspace entry",
                workspace_targets=list(workspace_entry.workspace_targets),
                shared_integration_targets=list(shared_integration_targets),
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_CROSS_MODULE_ROUTING_BLOCKED",
                DiagnosticSeverity.WARNING,
                "cross-module workspace routing is not yet aligned across symbolic public workflow carriers",
                workspace_status=workspace_entry.status,
                first_usable_ready=first_usable_packet.first_usable_ready,
                shared_integration_targets=list(shared_integration_targets),
                expected_integration_targets=list(integration_targets),
                workspace_targets=list(workspace_entry.workspace_targets),
                expected_workspace_targets=list(workspace_targets),
            )
        )
    if project_space_asset_reuse_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PROJECT_SPACE_ASSET_REUSE_READY",
                DiagnosticSeverity.INFO,
                "project-space reuse is backed by the same public symbolic asset packs promoted in first-usable workflows",
                project_space_asset_paths=list(project_space_asset_paths),
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PROJECT_SPACE_ASSET_REUSE_BLOCKED",
                DiagnosticSeverity.WARNING,
                "project-space reuse is blocked because one or more promoted symbolic asset packs do not advertise project-space routing",
                project_space_asset_paths=list(project_space_asset_paths),
            )
        )
    if active_external_bridge_ids:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_EXTERNAL_BRIDGE_RETIREMENT_PENDING",
                DiagnosticSeverity.WARNING,
                "cross-module routing evidence is present, but internal external-reference bridges remain active and block promotion",
                bridge_ids=list(active_external_bridge_ids),
                retirement_ready=external_bridge_retirement_ready,
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_EXTERNAL_BRIDGE_RETIRED",
                DiagnosticSeverity.INFO,
                "no internal external-reference bridges remain active for cross-module symbolic delivery",
            )
        )
    if cross_module_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_CROSS_MODULE_PACKET_READY",
                DiagnosticSeverity.INFO,
                "cross-module symbolic packet is ready for promotion into shared workspace and project-space routing",
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_CROSS_MODULE_PACKET_BLOCKED",
                DiagnosticSeverity.WARNING,
                "cross-module symbolic packet remains blocked until routing alignment is stable and internal reference bridges are retired",
                workspace_routing_ready=workspace_routing_ready,
                project_space_asset_reuse_ready=project_space_asset_reuse_ready,
                active_external_bridge_ids=list(active_external_bridge_ids),
            )
        )
    if not surface_packet.native_library_loaded:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_CROSS_MODULE_NATIVE_PENDING",
                DiagnosticSeverity.WARNING,
                "cross-module packet can be assembled in Python fallback, but the native symbolic backend is not loaded",
                selected_backend=surface_packet.selected_backend,
                fallback_backend=surface_packet.fallback_backend,
            )
        )

    return SymbolicCrossModulePacket(
        packet=HALA_SYMBOLIC_CROSS_MODULE_PACKET,
        stage=SymbolicStage.CROSS_MODULE,
        schema_version=HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        version_tag=HALA_SYMBOLIC_OBJECT_VERSION_TAG,
        foundation_ready=first_usable_packet.foundation_ready,
        first_usable_ready=first_usable_packet.first_usable_ready,
        workspace_routing_ready=workspace_routing_ready,
        project_space_asset_reuse_ready=project_space_asset_reuse_ready,
        external_bridge_retirement_ready=external_bridge_retirement_ready,
        cross_module_ready=cross_module_ready,
        surface_packet=surface_packet,
        workspace_entry=workspace_entry,
        review_commitments=review_commitments,
        review_commitment_count=len(review_commitments),
        review_commitment_ids=tuple(
            commitment.capability_id for commitment in review_commitments
        ),
        shared_integration_targets=shared_integration_targets,
        project_space_asset_paths=project_space_asset_paths,
        active_external_bridge_ids=active_external_bridge_ids,
        stage_milestone=stage_milestone,
        supporting_asset_paths=supporting_asset_paths,
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_performance_closure_packet(
    *,
    frozen: bool = False,
) -> SymbolicPerformanceClosurePacket:
    native_packet = _native_symbolic_performance_closure_packet(frozen=frozen)
    if native_packet is not None:
        return native_packet

    surface_packet = hala_symbolic_surface_packet(frozen=frozen)
    cross_module_packet = hala_symbolic_cross_module_packet(frozen=frozen)
    snapshot = hala_symbolic_foundation_freeze_snapshot(frozen=frozen)
    acceptance_gate = hala_symbolic_acceptance_gate()
    review_commitments = hala_symbolic_performance_closure_review_commitments()
    hardware_paths = hala_symbolic_hardware_paths()
    hardware_evaluation = hala_symbolic_hardware_promotion_evaluation(
        frozen=frozen
    )
    stage_milestone = hala_symbolic_stage_milestone_find(SymbolicStage.PERFORMANCE_CLOSURE)
    evaluation_ready_path_ids = hardware_evaluation.evaluation_ready_path_ids
    gain_evidence_path_ids = hardware_evaluation.gain_evidence_path_ids
    promotion_ready_path_ids = hardware_evaluation.promotion_ready_path_ids
    promoted_path_ids = tuple(
        path.path_id for path in hardware_paths if path.promoted_to_mainline
    )
    deferred_path_ids = tuple(
        path.path_id for path in hardware_paths if not path.promoted_to_mainline
    )
    workflow_ids = tuple(
        sorted(
            {
                workflow
                for path in hardware_paths
                for workflow in path.workflows
            },
            key=lambda item: item.value,
        )
    )
    review_ready = (
        cross_module_packet.cross_module_ready
        and bool(review_commitments)
        and bool(hardware_paths)
    )
    regression_window_green = hardware_evaluation.regression_window_green
    user_visible_gain_evidence = bool(gain_evidence_path_ids)
    performance_closure_ready = review_ready and bool(promotion_ready_path_ids)
    supporting_asset_paths = tuple(
        sorted(
            {
                _symbolic_cross_module_packet_asset_path(),
                HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
                HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
                *(
                    asset_path
                    for commitment in review_commitments
                    for asset_path in commitment.supporting_assets
                ),
            }
        )
    )

    diagnostics: List[DiagnosticRecord] = [
        _diagnostic(
            "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_BUILT",
            DiagnosticSeverity.INFO,
            "performance-closure symbolic packet collects gated hardware-promotion state above the cross-module layer",
            hardware_path_ids=[path.path_id.value for path in hardware_paths],
            review_commitment_ids=[commitment.capability_id for commitment in review_commitments],
            packet_asset_path=_symbolic_performance_closure_packet_asset_path(),
        )
    ]

    if review_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_REVIEW_READY",
                DiagnosticSeverity.INFO,
                "performance-closure review can proceed because cross-module routing is stable and hardware-promotion inputs are present",
                cross_module_ready=cross_module_packet.cross_module_ready,
                hardware_path_count=len(hardware_paths),
                evaluation_ready_path_count=len(evaluation_ready_path_ids),
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_REVIEW_BLOCKED",
                DiagnosticSeverity.WARNING,
                "performance-closure review is blocked by missing cross-module readiness, review commitments or hardware-path inventory",
                cross_module_ready=cross_module_packet.cross_module_ready,
                review_commitment_count=len(review_commitments),
                hardware_path_count=len(hardware_paths),
            )
        )

    if user_visible_gain_evidence:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_GAIN_EVIDENCE_PRESENT",
                DiagnosticSeverity.INFO,
                "at least one hardware-path review track has recorded user-visible gain evidence",
                gain_evidence_path_ids=[path_id.value for path_id in gain_evidence_path_ids],
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_GAIN_EVIDENCE_PENDING",
                DiagnosticSeverity.WARNING,
                "review harness coverage exists, but no hardware-path track has recorded user-visible gain evidence yet",
                evaluation_ready_path_ids=[
                    path_id.value for path_id in evaluation_ready_path_ids
                ],
                deferred_path_ids=[path_id.value for path_id in deferred_path_ids],
            )
        )

    if regression_window_green:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_REGRESSION_WINDOW_GREEN",
                DiagnosticSeverity.INFO,
                "formal symbolic regression windows remain green for the current performance-closure review state",
                long_regression_window=acceptance_gate.long_regression_window,
                minimum_performance_score=snapshot.minimum_performance_score,
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_REGRESSION_WINDOW_BLOCKED",
                DiagnosticSeverity.WARNING,
                "performance-closure review is blocked because formal regression windows are not green enough",
                long_regression_window=acceptance_gate.long_regression_window,
                minimum_performance_score=snapshot.minimum_performance_score,
                performance_floor=acceptance_gate.performance_floor,
            )
        )

    if performance_closure_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_READY",
                DiagnosticSeverity.INFO,
                "performance-closure packet is ready to propose a frozen mainline performance baseline",
                promotion_ready_path_ids=[
                    path_id.value for path_id in promotion_ready_path_ids
                ],
            )
        )
    else:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_BLOCKED",
                DiagnosticSeverity.WARNING,
                "performance-closure packet remains blocked until user-visible gain evidence and regression safety are both satisfied",
                cross_module_ready=cross_module_packet.cross_module_ready,
                user_visible_gain_evidence=user_visible_gain_evidence,
                regression_window_green=regression_window_green,
                blocked_by=list(stage_milestone.blocked_by) if stage_milestone is not None else [],
            )
        )

    return SymbolicPerformanceClosurePacket(
        packet=HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET,
        stage=SymbolicStage.PERFORMANCE_CLOSURE,
        schema_version=HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        version_tag=HALA_SYMBOLIC_OBJECT_VERSION_TAG,
        foundation_ready=cross_module_packet.foundation_ready,
        first_usable_ready=cross_module_packet.first_usable_ready,
        cross_module_ready=cross_module_packet.cross_module_ready,
        review_ready=review_ready,
        performance_closure_ready=performance_closure_ready,
        surface_packet=surface_packet,
        review_commitments=review_commitments,
        review_commitment_count=len(review_commitments),
        review_commitment_ids=tuple(
            commitment.capability_id for commitment in review_commitments
        ),
        hardware_paths=hardware_paths,
        hardware_path_count=len(hardware_paths),
        evaluation_ready_path_ids=evaluation_ready_path_ids,
        gain_evidence_path_ids=gain_evidence_path_ids,
        promotion_ready_path_ids=promotion_ready_path_ids,
        promoted_path_ids=promoted_path_ids,
        deferred_path_ids=deferred_path_ids,
        workflow_ids=workflow_ids,
        long_regression_window=acceptance_gate.long_regression_window,
        regression_window_green=regression_window_green,
        user_visible_gain_evidence=user_visible_gain_evidence,
        performance_profile_asset=HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
        stage_milestone=stage_milestone,
        supporting_asset_paths=supporting_asset_paths,
        diagnostics=tuple(diagnostics),
    )


def _symbolic_core_asset_bundle(*, frozen: bool = True) -> Dict[str, Any]:
    teaching_text = "((x + 1)^2) + ((x + 1)^2)"
    teaching_expr = _symbolic_default_teaching_expr()
    hybrid_expr = _symbolic_default_hybrid_expr()

    return {
        HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET: hala_symbolic_foundation_packet(frozen=frozen),
        HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET: hala_symbolic_foundation_freeze_snapshot(
            frozen=frozen
        ),
        HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET: hala_symbolic_workspace_entry(
            teaching_expr,
            workflow_kind=SymbolicWorkflowKind.MODELING_DOMAIN,
            asset_kind=SymbolicAssetPackageKind.RESULT_OBJECT,
            sample_id="teaching-shared-binomial",
            frozen=frozen,
        ),
        HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET: hala_symbolic_result_object_package(
            teaching_expr,
            expression_text=teaching_text,
        ),
        HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET: hala_symbolic_rule_rewrite_cache_package(
            teaching_expr,
            expression_text=teaching_text,
        ),
        HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET: hala_symbolic_hybrid_sample_package(
            hybrid_expr,
            sample_id="hybrid-symbolic-numeric-summation",
        ),
        HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET: _symbolic_teaching_sample_asset(),
        HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET: _symbolic_research_sample_asset(),
        HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET: _symbolic_hardware_profile_asset(),
    }


def _symbolic_first_usable_asset_bundle(*, frozen: bool = True) -> Dict[str, Any]:
    capabilities = hala_symbolic_first_usable_capabilities(frozen=frozen)
    bundle: Dict[str, Any] = {
        HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET: hala_symbolic_first_usable_packet(
            frozen=frozen
        )
    }
    for capability in capabilities:
        bundle[capability.asset_path] = capability
    return bundle


def _symbolic_cross_module_asset_bundle(*, frozen: bool = True) -> Dict[str, Any]:
    return {
        HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET: hala_symbolic_cross_module_packet(
            frozen=frozen
        )
    }


def _symbolic_performance_closure_asset_bundle(*, frozen: bool = True) -> Dict[str, Any]:
    return {
        _symbolic_performance_closure_packet_asset_path(): hala_symbolic_performance_closure_packet(
            frozen=frozen
        )
    }


def _symbolic_checked_in_asset_drifts(
    generated_bundle: Mapping[str, Any],
    *,
    asset_root: Optional[str | Path] = None,
) -> Tuple[SymbolicCheckedInAssetDrift, ...]:
    symbolic_assets = import_module("hala.symbolic.assets")
    checked_in_root = Path(asset_root) if asset_root is not None else None
    generated_named_assets: Dict[str, Any] = {}
    checked_in_named_assets: Dict[str, Any] = {}
    drifts: List[SymbolicCheckedInAssetDrift] = []

    for asset_path, value in generated_bundle.items():
        asset_name = _SYMBOLIC_ASSET_NAME_BY_PATH[asset_path]
        generated_named_assets[asset_name] = value
        try:
            if checked_in_root is None:
                checked_in_named_assets[asset_name] = symbolic_assets.hala_symbolic_asset(
                    asset_name
                )
            else:
                checked_in_named_assets[asset_name] = json.loads(
                    (checked_in_root / asset_path).read_text(encoding="utf-8")
                )
        except FileNotFoundError:
            drifts.append(
                SymbolicCheckedInAssetDrift(
                    asset_name=asset_name,
                    asset_path=asset_path,
                    drift_kind="missing_checked_in_asset",
                    generated_sha256=hashlib.sha256(
                        hala_symbolic_pack_to_json(value).encode("utf-8")
                    ).hexdigest(),
                    checked_in_sha256=None,
                )
            )

    comparison = symbolic_assets.hala_symbolic_compare_assets(
        checked_in_named_assets,
        {name: generated_named_assets[name] for name in checked_in_named_assets},
    )
    for item in comparison["changed"]:
        asset_name = item["asset"]
        drifts.append(
            SymbolicCheckedInAssetDrift(
                asset_name=asset_name,
                asset_path=_SYMBOLIC_ASSET_PATH_BY_NAME[asset_name],
                drift_kind="content_drift",
                generated_sha256=item["right_digest"],
                checked_in_sha256=item["left_digest"],
            )
        )

    drifts.sort(key=lambda item: item.asset_path)
    return tuple(drifts)


def hala_symbolic_foundation_delivery_audit(
    *,
    frozen: bool = True,
    asset_root: Optional[str | Path] = None,
) -> SymbolicFoundationDeliveryAudit:
    core_bundle = _symbolic_core_asset_bundle(frozen=frozen)
    diagnostics: List[DiagnosticRecord] = []
    asset_digests: List[SymbolicDeliveryAssetDigest] = []
    covered_categories = set()

    for asset_path, value in core_bundle.items():
        commitment, delivery_categories = _SYMBOLIC_DELIVERY_ASSET_CLASSIFICATION[asset_path]
        digest = hashlib.sha256(
            hala_symbolic_pack_to_json(value).encode("utf-8")
        ).hexdigest()
        asset_digests.append(
            SymbolicDeliveryAssetDigest(
                asset_path=asset_path,
                sha256=digest,
                commitment=commitment,
                delivery_categories=tuple(delivery_categories),
            )
        )
        covered_categories.update(delivery_categories)

    missing_categories = tuple(
        category
        for category in _SYMBOLIC_REQUIRED_DELIVERY_CATEGORIES
        if category not in covered_categories
    )
    covered_delivery_categories = tuple(
        category
        for category in _SYMBOLIC_REQUIRED_DELIVERY_CATEGORIES
        if category in covered_categories
    )

    snapshot = core_bundle[HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET]
    snapshot_ready = (
        isinstance(snapshot, SymbolicFoundationFreezeSnapshot)
        and snapshot.foundation_ready
    )
    checked_in_asset_drifts = _symbolic_checked_in_asset_drifts(
        core_bundle,
        asset_root=asset_root,
    )
    checked_in_asset_match = not checked_in_asset_drifts
    audit_ready = (
        snapshot_ready
        and not missing_categories
        and checked_in_asset_match
    )

    diagnostics.append(
        _diagnostic(
            "HALA_SYMBOLIC_DELIVERY_AUDIT_BUILT",
            DiagnosticSeverity.INFO,
            "foundation delivery audit mapped frozen symbolic assets to required delivery categories",
            asset_paths=sorted(core_bundle.keys()),
            covered_categories=[item.value for item in covered_delivery_categories],
        )
    )

    if missing_categories:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_DELIVERY_AUDIT_MISSING_COVERAGE",
                DiagnosticSeverity.WARNING,
                "foundation delivery audit is missing one or more required delivery categories",
                missing_categories=[item.value for item in missing_categories],
            )
        )
    if not checked_in_asset_match:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_DELIVERY_AUDIT_CHECKED_IN_DRIFT",
                DiagnosticSeverity.WARNING,
                "foundation delivery audit found drift between generated symbolic assets and checked-in engineering assets",
                drift_count=len(checked_in_asset_drifts),
                asset_paths=[item.asset_path for item in checked_in_asset_drifts],
                drift_kinds=[item.drift_kind for item in checked_in_asset_drifts],
            )
        )
    if not snapshot_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_DELIVERY_AUDIT_BLOCKED",
                DiagnosticSeverity.WARNING,
                "foundation delivery audit has full category coverage but the freeze snapshot is not yet ready",
                foundation_ready=getattr(snapshot, "foundation_ready", False),
            )
        )
    if not missing_categories and checked_in_asset_match and snapshot_ready:
        diagnostics.append(
            _diagnostic(
                "HALA_SYMBOLIC_DELIVERY_AUDIT_READY",
                DiagnosticSeverity.INFO,
                "foundation delivery audit confirms that the frozen symbolic bundle covers all required delivery categories",
                asset_count=len(asset_digests),
                checked_in_asset_match=True,
            )
        )

    return SymbolicFoundationDeliveryAudit(
        packet=HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_PACKET,
        stage=SymbolicStage.FOUNDATION_FREEZE,
        schema_version=HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION,
        version_tag=HALA_SYMBOLIC_OBJECT_VERSION_TAG,
        audit_ready=audit_ready,
        checked_in_asset_match=checked_in_asset_match,
        checked_in_asset_drift_count=len(checked_in_asset_drifts),
        asset_count=len(asset_digests),
        required_delivery_categories=_SYMBOLIC_REQUIRED_DELIVERY_CATEGORIES,
        covered_delivery_categories=covered_delivery_categories,
        missing_delivery_categories=missing_categories,
        asset_digests=tuple(asset_digests),
        checked_in_asset_drifts=checked_in_asset_drifts,
        capability_commitment_ids=tuple(
            item.capability_id for item in hala_symbolic_capability_commitments()
        ),
        stage_ids=tuple(item.stage for item in hala_symbolic_stage_milestones()),
        foundation_packet_asset=HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
        foundation_snapshot_asset=HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET,
        diagnostics=tuple(diagnostics),
    )


def hala_symbolic_asset_bundle(*, frozen: bool = True) -> Dict[str, Any]:
    bundle = _symbolic_core_asset_bundle(frozen=frozen)
    bundle.update(_symbolic_first_usable_asset_bundle(frozen=frozen))
    bundle.update(_symbolic_cross_module_asset_bundle(frozen=frozen))
    bundle.update(_symbolic_performance_closure_asset_bundle(frozen=frozen))
    bundle[HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET] = (
        hala_symbolic_foundation_delivery_audit(frozen=frozen)
    )
    return bundle


def hala_symbolic_refresh_assets(
    root: Optional[str | Path] = None,
    *,
    frozen: bool = True,
    indent: int = 2,
) -> Dict[str, str]:
    asset_root = Path(root) if root is not None else hala_resource_root(__file__, "hala-symbolic")
    written: Dict[str, str] = {}
    bundle = hala_symbolic_asset_bundle(frozen=frozen)
    bundle.pop(HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET, None)
    for relative_path, value in bundle.items():
        target_path = asset_root / relative_path
        written[relative_path] = str(hala_symbolic_write_asset(target_path, value, indent=indent))

    # Write the delivery audit last so its drift report reflects the materialized asset set.
    audit_path = HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET
    audit_value = hala_symbolic_foundation_delivery_audit(
        frozen=frozen,
        asset_root=asset_root,
    )
    written[audit_path] = str(
        hala_symbolic_write_asset(asset_root / audit_path, audit_value, indent=indent)
    )

    if root is None:
        symbolic_assets = import_module("hala.symbolic.assets")
        symbolic_assets.hala_symbolic_reload_assets()
    return written


def hala_symbolic_foundation_packet(*, frozen: bool = False) -> SymbolicFoundationPacket:
    surface_packet = hala_symbolic_surface_packet(frozen=frozen)
    diagnostics = list(surface_packet.diagnostics)
    native_packet = _native_symbolic_foundation_packet_snapshot()
    frozen_objects = hala_symbolic_frozen_objects()
    public_capabilities = _symbolic_public_capabilities()
    internal_validation_capabilities = _symbolic_internal_validation_capabilities()
    ir_version_descriptor = hala_symbolic_ir_version_descriptor()
    formal_objects = hala_symbolic_formal_objects()
    formal_asset_packs = hala_symbolic_formal_asset_packs()
    workflows = hala_symbolic_workflow_contracts()
    acceptance_gate = hala_symbolic_acceptance_gate()
    acceptance_samples = hala_symbolic_acceptance_samples()
    template_assets = hala_symbolic_template_assets()
    hardware_paths = hala_symbolic_hardware_paths()
    external_bridges = hala_symbolic_external_bridges()
    capability_commitments = hala_symbolic_capability_commitments()
    stage_milestones = hala_symbolic_stage_milestones()
    runtime_alignment = _symbolic_runtime_alignment()
    integration_targets = _symbolic_integration_targets()
    workspace_targets = _symbolic_workspace_targets()
    reference_profiles = _symbolic_reference_profiles()
    delivery_audit_asset = _symbolic_foundation_delivery_audit_asset_path()
    frozen_workspace_targets = _SYMBOLIC_WORKSPACE_TARGETS
    frozen_delivery_audit_asset = HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET

    if not frozen and not surface_packet.native_library_loaded:
        diagnostics.append(_diagnostic("HALA_SYMBOLIC_FOUNDATION_NATIVE_PENDING", DiagnosticSeverity.WARNING, "symbolic foundation contracts are frozen but the native expression-tree backend is not loaded", integration_targets=list(integration_targets)))
    else:
        diagnostics.append(_diagnostic("HALA_SYMBOLIC_FOUNDATION_FROZEN", DiagnosticSeverity.INFO, "symbolic foundation contracts are aligned with runtime, memory, tensor-container and numeric baselines", runtime_alignment=list(runtime_alignment)))

    diagnostics.append(_diagnostic("HALA_SYMBOLIC_EXTERNAL_REFERENCE_SCOPED", DiagnosticSeverity.INFO, "external symbolic systems remain reference profiles and comparison baselines, not the primary frozen carrier path", reference_profiles=list(reference_profiles)))

    if native_packet is not None:
        normalized_stage = native_packet.stage_name.replace("-", "_")
        packet_mismatches: List[Dict[str, Any]] = []
        if native_packet.packet_id and native_packet.packet_id != HALA_SYMBOLIC_FOUNDATION_PACKET:
            packet_mismatches.append(
                {
                    "field": "packet_id",
                    "expected": HALA_SYMBOLIC_FOUNDATION_PACKET,
                    "native": native_packet.packet_id,
                }
            )
        if normalized_stage and normalized_stage != SymbolicStage.FOUNDATION_FREEZE.value:
            packet_mismatches.append(
                {
                    "field": "stage_name",
                    "expected": SymbolicStage.FOUNDATION_FREEZE.value,
                    "native": native_packet.stage_name,
                }
            )

        count_pairs = (
            ("frozen_objects", native_packet.frozen_object_count, len(frozen_objects)),
            ("public_capabilities", native_packet.public_capability_count, len(public_capabilities)),
            (
                "internal_validation_capabilities",
                native_packet.internal_validation_capability_count,
                len(internal_validation_capabilities),
            ),
            ("runtime_alignment", native_packet.runtime_alignment_count, len(runtime_alignment)),
            ("integration_targets", native_packet.integration_target_count, len(integration_targets)),
            ("reference_profiles", native_packet.reference_profile_count, len(reference_profiles)),
            ("formal_objects", native_packet.formal_object_count, len(formal_objects)),
            ("formal_asset_packs", native_packet.formal_asset_pack_count, len(formal_asset_packs)),
            ("workflows", native_packet.workflow_contract_count, len(workflows)),
            ("acceptance_samples", native_packet.acceptance_sample_count, len(acceptance_samples)),
            ("template_assets", native_packet.template_asset_count, len(template_assets)),
            ("hardware_paths", native_packet.hardware_path_count, len(hardware_paths)),
            ("external_bridges", native_packet.external_bridge_count, len(external_bridges)),
            (
                "capability_commitments",
                native_packet.capability_commitment_count,
                len(capability_commitments),
            ),
            ("stage_milestones", native_packet.stage_milestone_count, len(stage_milestones)),
            ("workspace_targets", len(native_packet.workspace_targets), len(workspace_targets)),
        )
        for field_name, native_count, python_count in count_pairs:
            if native_count != python_count:
                packet_mismatches.append(
                    {
                        "field": field_name,
                        "expected": python_count,
                        "native": native_count,
                    }
                )
        if tuple(native_packet.workspace_targets) != tuple(frozen_workspace_targets):
            packet_mismatches.append(
                {
                    "field": "workspace_targets",
                    "expected": list(frozen_workspace_targets),
                    "native": list(native_packet.workspace_targets),
                }
            )
        if native_packet.delivery_audit_asset_path != frozen_delivery_audit_asset:
            packet_mismatches.append(
                {
                    "field": "delivery_audit_asset",
                    "expected": frozen_delivery_audit_asset,
                    "native": native_packet.delivery_audit_asset_path,
                }
            )
        if packet_mismatches:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_FOUNDATION_NATIVE_PACKET_MISMATCH",
                    DiagnosticSeverity.WARNING,
                    "native symbolic foundation packet metadata diverges from the Python snapshot",
                    mismatches=packet_mismatches,
                )
            )
        else:
            diagnostics.append(
                _diagnostic(
                    "HALA_SYMBOLIC_FOUNDATION_NATIVE_PACKET_ALIGNED",
                    DiagnosticSeverity.INFO,
                    "native symbolic foundation packet metadata matches the Python snapshot",
                    stage_name=native_packet.stage_name,
                    delivery_audit_asset=delivery_audit_asset,
                    workspace_target_count=len(workspace_targets),
                )
            )

    return SymbolicFoundationPacket(
        packet=HALA_SYMBOLIC_FOUNDATION_PACKET,
        stage=SymbolicStage.FOUNDATION_FREEZE,
        surface_packet=surface_packet,
        frozen_objects=frozen_objects,
        public_capabilities=public_capabilities,
        internal_validation_capabilities=internal_validation_capabilities,
        ir_version_descriptor=ir_version_descriptor,
        formal_objects=formal_objects,
        formal_asset_packs=formal_asset_packs,
        workflows=workflows,
        acceptance_gate=acceptance_gate,
        acceptance_samples=acceptance_samples,
        template_assets=template_assets,
        hardware_paths=hardware_paths,
        external_bridges=external_bridges,
        capability_commitments=capability_commitments,
        stage_milestones=stage_milestones,
        runtime_alignment=runtime_alignment,
        integration_targets=integration_targets,
        workspace_targets=workspace_targets,
        reference_profiles=reference_profiles,
        delivery_audit_asset=delivery_audit_asset,
        diagnostics=tuple(diagnostics),
    )


__all__ = [
    "HALA_SYMBOLIC_CROSS_MODULE_PACKET",
    "HALA_SYMBOLIC_CROSS_MODULE_PACKET_ASSET",
    "HALA_SYMBOLIC_FOUNDATION_PACKET",
    "HALA_SYMBOLIC_FIRST_USABLE_PACKET",
    "HALA_SYMBOLIC_FIRST_USABLE_PACKET_ASSET",
    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET",
    "HALA_SYMBOLIC_PERFORMANCE_CLOSURE_PACKET_ASSET",
    "HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_ASSET",
    "HALA_SYMBOLIC_FOUNDATION_DELIVERY_AUDIT_PACKET",
    "HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET",
    "HALA_SYMBOLIC_FOUNDATION_FREEZE_SNAPSHOT_ASSET",
    "HALA_SYMBOLIC_FORMAL_MODELING_DOMAIN_CAPABILITY_ASSET",
    "HALA_SYMBOLIC_FORMAL_PARSER_ASSET_LOAD_CAPABILITY_ASSET",
    "HALA_SYMBOLIC_FORMAL_RULE_STRATEGY_CAPABILITY_ASSET",
    "HALA_SYMBOLIC_HARDWARE_EVALUATION_PACKET",
    "HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET",
    "HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET",
    "HALA_SYMBOLIC_IR_ABI_REVISION",
    "HALA_SYMBOLIC_IR_VERSION",
    "HALA_SYMBOLIC_IR_VERSION_STRING",
    "HALA_SYMBOLIC_OBJECT_SCHEMA_VERSION",
    "HALA_SYMBOLIC_OBJECT_VERSION_TAG",
    "HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET",
    "HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET",
    "HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET",
    "HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET",
    "HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET",
    "SymbolicAcceptanceGate",
    "SymbolicAcceptanceEvaluation",
    "SymbolicAcceptanceReport",
    "SymbolicAcceptanceSample",
    "SymbolicAssetPackageKind",
    "SymbolicCapabilityCommitment",
    "SymbolicCheckedInAssetDrift",
    "SymbolicCommitmentLevel",
    "SymbolicCrossModulePacket",
    "SymbolicDeliveryAssetDigest",
    "SymbolicDeliveryCategory",
    "SymbolicExpressionObject",
    "SymbolicExternalBridge",
    "SymbolicFoundationDeliveryAudit",
    "SymbolicFormalAssetPack",
    "SymbolicFormalAssetPackLedgerEntry",
    "SymbolicFormalFoundationAssetLedgerEntry",
    "SymbolicFormalObject",
    "SymbolicFormalObjectLedgerEntry",
    "SymbolicFirstUsablePacket",
    "SymbolicFirstUsableWorkflowCapability",
    "SymbolicFirstUsableWorkflowProfile",
    "SymbolicFoundationPacket",
    "SymbolicFoundationFreezeSnapshot",
    "SymbolicHardwarePath",
    "SymbolicHardwarePathEvaluation",
    "SymbolicHardwarePathKind",
    "SymbolicHardwarePromotionEvaluation",
    "SymbolicHybridSamplePackage",
    "SymbolicIrVersionDescriptor",
    "SymbolicNodeTagTableEntry",
    "SymbolicPerformanceClosurePacket",
    "SymbolicResearchSampleAsset",
    "SymbolicResultObjectPackage",
    "SymbolicRuleRewriteCachePackage",
    "SymbolicSharedSubexpressionEntry",
    "SymbolicSharedSubexpressionIndex",
    "SymbolicStage",
    "SymbolicStageMilestone",
    "SymbolicStatusDescriptor",
    "SymbolicTeachingSampleAsset",
    "SymbolicTemplateAsset",
    "SymbolicWorkflowContract",
    "SymbolicWorkflowKind",
    "SymbolicWorkspaceEntry",
    "hala_symbolic_acceptance_gate",
    "hala_symbolic_acceptance_report",
    "hala_symbolic_acceptance_sample_find",
    "hala_symbolic_acceptance_samples",
    "hala_symbolic_asset_bundle",
    "hala_symbolic_capability_commitment_find",
    "hala_symbolic_capability_commitments",
    "hala_symbolic_cross_module_packet",
    "hala_symbolic_cross_module_review_commitments",
    "hala_symbolic_expression_object",
    "hala_symbolic_external_bridge_find",
    "hala_symbolic_external_bridges",
    "hala_symbolic_formal_asset_pack_find",
    "hala_symbolic_formal_asset_packs",
    "hala_symbolic_formal_object_find",
    "hala_symbolic_formal_objects",
    "hala_symbolic_first_usable_capabilities",
    "hala_symbolic_first_usable_capability_find",
    "hala_symbolic_first_usable_packet",
    "hala_symbolic_first_usable_workflow_profile_find",
    "hala_symbolic_first_usable_workflow_profiles",
    "hala_symbolic_foundation_delivery_audit",
    "hala_symbolic_foundation_packet",
    "hala_symbolic_foundation_freeze_ready",
    "hala_symbolic_foundation_freeze_snapshot",
    "hala_symbolic_frozen_objects",
    "hala_symbolic_hardware_path_find",
    "hala_symbolic_hardware_paths",
    "hala_symbolic_hardware_promotion_evaluation",
    "hala_symbolic_hybrid_sample_package",
    "hala_symbolic_ir_version_descriptor",
    "hala_symbolic_internal_validation_capabilities",
    "hala_symbolic_node_tag_table",
    "hala_symbolic_node_tag_table_find",
    "hala_symbolic_pack_to_json",
    "hala_symbolic_performance_closure_packet",
    "hala_symbolic_performance_closure_review_commitments",
    "hala_symbolic_public_capabilities",
    "hala_symbolic_refresh_assets",
    "hala_symbolic_result_object_package",
    "hala_symbolic_rule_rewrite_cache_package",
    "hala_symbolic_shared_subexpression_index",
    "hala_symbolic_surface_packet",
    "hala_symbolic_status_catalog",
    "hala_symbolic_status_descriptor",
    "hala_symbolic_status_diagnostic_tag",
    "hala_symbolic_status_message",
    "hala_symbolic_status_name",
    "hala_symbolic_stage_milestone_find",
    "hala_symbolic_stage_milestones",
    "hala_symbolic_template_asset_find",
    "hala_symbolic_template_assets",
    "hala_symbolic_workflow_contract_find",
    "hala_symbolic_workflow_contracts",
    "hala_symbolic_workspace_entry",
    "hala_symbolic_write_asset",
]
