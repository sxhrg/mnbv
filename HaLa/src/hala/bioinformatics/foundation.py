"""Foundation-freeze assets and acceptance logic for HaLa bioinformatics."""

from __future__ import annotations

import json
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Sequence, Tuple

from hala._paths import hala_project_root, hala_resolve_path
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import PythonSurfaceBackendPacket, python_surface_backend_packet

from hala.bioinformatics.bio_assets import (
    bio_sequence_archive_assets,
    bio_sequence_asset,
    bio_sequence_asset_digest,
    bio_sequence_asset_manifest,
    bio_sequence_asset_names,
    bio_sequence_asset_path,
    bio_sequence_compare_assets,
)


BIO_SEQUENCE_FOUNDATION_PACKET = "P25-BIO-SEQUENCE-FOUNDATION-001"
BIO_SEQUENCE_FOUNDATION_STAGE = "foundation_freeze"
BIO_SEQUENCE_FOUNDATION_VERSION = "bio.sequence.foundation.v1"

_PUBLIC_OPERATIONS = (
    "bio_sequence_foundation_packet",
    "bio_sequence_acceptance_samples",
    "bio_sequence_acceptance_sample_ids",
    "bio_sequence_acceptance_sample_id_find",
    "bio_sequence_input_route_contracts",
    "bio_sequence_input_route_contract_find",
    "bio_sequence_public_capabilities",
    "bio_sequence_internal_validation_capabilities",
    "bio_sequence_integration_targets",
    "bio_sequence_public_workspace_integration_targets",
    "bio_sequence_public_workspace_integration_target_find",
    "bio_sequence_public_sample_ids",
    "bio_sequence_public_sample_id_find",
    "bio_sequence_shared_foundation_alignment",
    "bio_sequence_reference_alignment",
    "bio_sequence_handoff_contracts",
    "bio_sequence_degradation_paths",
    "bio_sequence_evaluate_acceptance",
    "bio_sequence_archive_records",
    "bio_sequence_archive_record_find",
    "bio_sequence_validate_formal_asset_archive",
    "bio_sequence_workflow_asset_packs",
    "bio_sequence_delivery_coverage",
    "bio_sequence_freeze_readiness_report",
    "bio_sequence_foundation_workspace_entry",
    "bio_sequence_asset_manifest",
    "bio_sequence_compare_assets",
    "bio_sequence_archive_assets",
    "bio_sequence_archive_workspace",
    "bio_sequence_archive_public_workspace",
    "bio_sequence_archive_foundation",
    "bio_sequence_public_acceptance_evaluation",
    "bio_sequence_public_acceptance_evaluation_contract",
    "bio_sequence_public_delivery_coverage",
    "bio_sequence_public_foundation_manifest_contract",
    "bio_sequence_public_foundation_manifest",
    "bio_sequence_public_foundation_packet_contract",
    "bio_sequence_public_foundation_packet",
    "bio_sequence_public_formal_output_find",
    "bio_sequence_public_formal_output_inventory",
    "bio_sequence_public_formal_output_sample_find",
    "bio_sequence_public_formal_output_sample_id_find",
    "bio_sequence_public_formal_output_sample_ids",
    "bio_sequence_public_formal_output_samples",
    "bio_sequence_public_freeze_readiness_report",
    "bio_sequence_public_workspace_entry",
    "bio_sequence_public_workspace_entry_id",
    "bio_sequence_public_workspace_packet_id",
    "bio_sequence_public_workspace_asset_path",
)


class BioSequenceCommitmentLevel(str, Enum):
    INTERNAL_VALIDATION = "internal_validation"
    PUBLIC_FREEZE = "public_freeze"
    MAINLINE_READY = "mainline_ready"


class BioSequenceSupportLevel(str, Enum):
    NONE = "none"
    INTERNAL_VALIDATE = "internal_validate"
    FORMAL_PUBLIC = "formal_public"


class BioSequenceGateDimension(str, Enum):
    BIOLOGICAL_RESULT_CORRECTNESS = "biological_result_correctness"
    DIAGNOSTIC_TRACEABILITY = "diagnostic_traceability"
    WORKFLOW_INTEGRATION = "workflow_integration"
    MEDICAL_IMAGE_PRECISION_HANDOFF = "medical_image_precision_handoff"
    THROUGHPUT_AND_MEMORY = "throughput_and_memory"


class BioSequenceFormatKind(str, Enum):
    UNKNOWN = "unknown"
    FASTA = "fasta"
    FASTQ = "fastq"
    SAM = "sam"
    BAM = "bam"
    CRAM = "cram"
    VCF = "vcf"
    BCF = "bcf"
    FASTA_INDEX = "fasta_index"
    GZIP_INDEX = "gzip_index"
    SEQUENCE_INDEX_REPO = "sequence_index_repo"
    SAMPLE_METADATA_DIRECTORY = "sample_metadata_directory"
    QC_REPORT = "qc_report"
    VARIANT_RESULT_PACKAGE = "variant_result_package"


class BioSequenceMoleculeKind(str, Enum):
    UNKNOWN = "unknown"
    DNA = "dna"
    RNA = "rna"
    PROTEIN = "protein"


class BioSequenceObjectKind(str, Enum):
    UNKNOWN = "unknown"
    SEQUENCE_BATCH = "sequence_batch"
    SAMPLE_METADATA_DIRECTORY = "sample_metadata_directory"
    QC_REPORT = "qc_report"
    SEQUENCE_INDEX_REPOSITORY = "sequence_index_repository"
    VARIANT_RESULT_PACKAGE = "variant_result_package"
    RAW_ALIGNMENT = "raw_alignment"
    RAW_VARIANT = "raw_variant"
    RAW_INDEX = "raw_index"


class BioSequenceAssetKind(str, Enum):
    UNKNOWN = "unknown"
    SEQUENCE_BATCH = "sequence_batch"
    SAMPLE_METADATA_DIRECTORY = "sample_metadata_directory"
    QC_REPORT = "qc_report"
    SEQUENCE_INDEX_REPOSITORY = "sequence_index_repository"
    VARIANT_RESULT_PACKAGE = "variant_result_package"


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


def _project_root() -> Path:
    return hala_project_root(__file__)


def _resolve_path(path: str) -> Path:
    return hala_resolve_path(__file__, path)


def _commitment_level(value: str) -> BioSequenceCommitmentLevel:
    try:
        return BioSequenceCommitmentLevel(str(value))
    except ValueError:
        return BioSequenceCommitmentLevel.INTERNAL_VALIDATION


def _format_kind(value: str) -> BioSequenceFormatKind:
    try:
        return BioSequenceFormatKind(str(value))
    except ValueError:
        return BioSequenceFormatKind.UNKNOWN


def _molecule_kind(value: str) -> BioSequenceMoleculeKind:
    try:
        return BioSequenceMoleculeKind(str(value).lower())
    except ValueError:
        return BioSequenceMoleculeKind.UNKNOWN


def _object_kind(value: str) -> BioSequenceObjectKind:
    try:
        return BioSequenceObjectKind(str(value))
    except ValueError:
        return BioSequenceObjectKind.UNKNOWN


def _asset_kind(value: str) -> BioSequenceAssetKind:
    try:
        return BioSequenceAssetKind(str(value))
    except ValueError:
        return BioSequenceAssetKind.UNKNOWN


def _support_level(value: str) -> BioSequenceSupportLevel:
    try:
        return BioSequenceSupportLevel(str(value))
    except ValueError:
        return BioSequenceSupportLevel.NONE


def _gate_dimension(value: str) -> BioSequenceGateDimension:
    try:
        return BioSequenceGateDimension(str(value))
    except ValueError:
        return BioSequenceGateDimension.DIAGNOSTIC_TRACEABILITY


def _metric_passes(comparator: str, actual: float, threshold: float) -> bool:
    if comparator == ">=":
        return bool(actual >= threshold)
    if comparator == "<=":
        return bool(actual <= threshold)
    if comparator == "==":
        return bool(actual == threshold)
    raise ValueError(f"unsupported comparator: {comparator}")


def _required_value_present(value: Any) -> bool:
    if value is None:
        return False
    if isinstance(value, str):
        return bool(value.strip())
    if isinstance(value, Sequence) and not isinstance(value, (str, bytes, bytearray)):
        return bool(value)
    if isinstance(value, Mapping):
        return bool(value)
    return True


@dataclass(frozen=True)
class BioSequenceAcceptanceGate:
    gate_id: str
    dimension: BioSequenceGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceInputRouteContract:
    format_kind: BioSequenceFormatKind
    route_id: str
    object_kind: BioSequenceObjectKind
    asset_kind: BioSequenceAssetKind
    promoted_object_kind: BioSequenceObjectKind
    promoted_asset_kind: BioSequenceAssetKind
    commitment: BioSequenceCommitmentLevel
    read_level: BioSequenceSupportLevel
    write_level: BioSequenceSupportLevel
    formal_asset: bool
    external_bridge_required: bool
    workflow_lanes: Tuple[str, ...]
    diagnostic_tag: str
    diagnostic_message: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceAcceptanceSample:
    sample_id: str
    title: str
    scenario: str
    format_kind: BioSequenceFormatKind
    molecule: BioSequenceMoleculeKind
    workflow_role: str
    public: bool
    input_text: str
    input_fixture_id: str
    source_archive_record_id: str
    expected_object_kind: BioSequenceObjectKind
    expected_asset_kind: BioSequenceAssetKind
    promoted_asset_kind: BioSequenceAssetKind
    expected_record_count: int
    expected_total_bases: int
    expected_ambiguous_bases: int
    expected_bridge_required: bool
    template_id: str
    workflow_lanes: Tuple[str, ...]
    gate_ids: Tuple[str, ...]
    required_formal_outputs: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceAcceptanceSampleReport:
    sample_id: str
    observed_object_kind: BioSequenceObjectKind
    observed_asset_kind: BioSequenceAssetKind
    observed_record_count: int
    observed_total_bases: int
    observed_ambiguous_bases: int
    observed_bridge_required: bool
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: BioSequenceCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceFormalAssetPack:
    pack_id: str
    display_name: str
    asset_path: str
    commitment: BioSequenceCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: BioSequenceCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceTemplateAsset:
    template_id: str
    display_name: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: BioSequenceCommitmentLevel
    reference_profile: str
    workspace_object_kind: BioSequenceObjectKind
    required_fields: Tuple[str, ...]
    required_metadata: Tuple[str, ...]
    version_trace_fields: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceArchiveRecord:
    record_id: str
    display_name: str
    scenario: str
    workflow_ids: Tuple[str, ...]
    object_kind: BioSequenceObjectKind
    asset_kind: BioSequenceAssetKind
    format_kind: BioSequenceFormatKind
    template_id: str
    asset_path: str
    commitment: BioSequenceCommitmentLevel
    source_sample_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    archive_scope: Tuple[str, ...]
    required_diagnostic_tags: Tuple[str, ...]
    serialized_text: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceWorkflowAssetPack:
    pack_id: str
    display_name: str
    scenario: str
    workflow_ids: Tuple[str, ...]
    record_ids: Tuple[str, ...]
    commitment: BioSequenceCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePublicFormalOutputSample:
    sample_id: str
    title: str
    format_kind: BioSequenceFormatKind
    molecule: BioSequenceMoleculeKind
    workflow_role: str
    expected_object_kind: BioSequenceObjectKind
    expected_asset_kind: BioSequenceAssetKind
    source_archive_record_id: str
    expected_record_count: int
    expected_total_bases: int
    expected_ambiguous_bases: int
    expected_bridge_required: bool
    template_id: str
    workspace_path: str
    workflow_lanes: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePublicFormalOutputRecord:
    public_sample_id: str
    display_name: str
    object_kind: BioSequenceObjectKind
    template_id: str
    workflow_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    archive_scope: Tuple[str, ...]
    archive_asset_path: str
    workspace_path: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePublicWorkspaceEntry:
    entry_id: str
    packet_id: str
    public_sample_ids: Tuple[str, ...]
    acceptance_sample_ids: Tuple[str, ...]
    formal_output_inventory: Tuple[BioSequencePublicFormalOutputRecord, ...]
    integration_targets: Tuple[str, ...]
    asset_path: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePublicAcceptanceSampleReport:
    sample_id: str
    observed_object_kind: BioSequenceObjectKind
    observed_asset_kind: BioSequenceAssetKind
    observed_record_count: int
    observed_total_bases: int
    observed_ambiguous_bases: int
    observed_bridge_required: bool
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePublicAcceptanceEvaluation:
    metrics: Mapping[str, float]
    sample_reports: Tuple[BioSequencePublicAcceptanceSampleReport, ...]
    passed: bool
    failing_gate_ids: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePublicFoundationPacket:
    packet: str
    stage: str
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    formal_objects: Tuple[BioSequenceFormalObject, ...]
    workflows: Tuple[BioSequenceWorkflowContract, ...]
    acceptance_gates: Tuple[BioSequenceAcceptanceGate, ...]
    acceptance_samples: Tuple[BioSequenceAcceptanceSample, ...]
    template_assets: Tuple[BioSequenceTemplateAsset, ...]
    external_bridges: Tuple[BioSequenceExternalBridge, ...]
    promotion_rules: Tuple[BioSequencePromotionRule, ...]
    stage_deliverables: Tuple[BioSequenceStageDeliverable, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    reference_alignment: Mapping[str, Any]
    handoff_contracts: Mapping[str, str]
    hardware_evaluation_lanes: Tuple[str, ...]
    degradation_paths: Mapping[str, str]
    delivery_coverage: BioSequenceDeliveryCoverage
    freeze_readiness_report: BioSequenceFreezeReadinessReport
    stage_exit_criteria: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePublicFoundationManifest:
    stage: str
    foundation_packet: BioSequencePublicFoundationPacket
    public_samples: Tuple[BioSequenceAcceptanceSample, ...]
    acceptance_evaluation: BioSequencePublicAcceptanceEvaluation
    workspace_entry: BioSequencePublicWorkspaceEntry
    stage_deliverables: Tuple[BioSequenceStageDeliverable, ...]
    workflows: Tuple[BioSequenceWorkflowContract, ...]
    acceptance_gates: Tuple[BioSequenceAcceptanceGate, ...]
    template_assets: Tuple[BioSequenceTemplateAsset, ...]
    asset_manifest: Tuple[Mapping[str, str], ...]
    asset_inventory: Mapping[str, Mapping[str, str]]
    asset_paths: Tuple[str, ...]
    public_sample_ids: Tuple[str, ...]
    delivery_coverage: BioSequenceDeliveryCoverage
    freeze_readiness_report: BioSequenceFreezeReadinessReport
    shared_foundation_alignment: Mapping[str, str]
    reference_alignment: Mapping[str, Any]
    handoff_contracts: Mapping[str, str]
    degradation_paths: Mapping[str, str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceExternalBridge:
    bridge_id: str
    upstream: str
    scope: str
    commitment: BioSequenceCommitmentLevel
    replacement_plan: str
    exit_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequencePromotionRule:
    capability_id: str
    current_commitment: BioSequenceCommitmentLevel
    target_commitment: BioSequenceCommitmentLevel
    target_stage: str
    condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: str
    commitment: BioSequenceCommitmentLevel
    audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceAcceptanceEvaluation:
    metrics: Mapping[str, float]
    sample_reports: Tuple[BioSequenceAcceptanceSampleReport, ...]
    passed: bool
    failing_gate_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class _BioSequenceArchiveParsedPayload:
    observed_record_count: int
    observed_total_bases: int
    observed_ambiguous_bases: int
    metadata_keys: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    field_paths: Tuple[str, ...]


@dataclass(frozen=True)
class BioSequenceArchiveValidationReport:
    record_id: str
    observed_record_count: int
    observed_total_bases: int
    observed_ambiguous_bases: int
    observed_metadata_keys: Tuple[str, ...]
    observed_diagnostic_tags: Tuple[str, ...]
    observed_field_paths: Tuple[str, ...]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceDeliveryCoverage:
    functional: Tuple[str, ...]
    performance: Tuple[str, ...]
    diagnostic: Tuple[str, ...]
    documentation: Tuple[str, ...]
    template: Tuple[str, ...]
    asset_archive: Tuple[str, ...]
    public_sample: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceFreezeReadinessReport:
    packet_id: str
    stage: str
    status: str
    public_capability_count: int
    internal_validation_capability_count: int
    formal_object_count: int
    workflow_count: int
    stage_deliverable_count: int
    acceptance_sample_count: int
    public_sample_count: int
    archive_record_count: int
    workflow_asset_pack_count: int
    external_bridge_count: int
    promotion_rule_count: int
    shared_foundation_alignment_count: int
    integration_target_count: int
    public_capability_coverage_ratio: float
    internal_validation_coverage_ratio: float
    formal_object_coverage_ratio: float
    workflow_coverage_ratio: float
    stage_deliverable_coverage_ratio: float
    acceptance_sample_coverage_ratio: float
    public_sample_coverage_ratio: float
    archive_record_coverage_ratio: float
    workflow_asset_pack_coverage_ratio: float
    bridge_exit_coverage_ratio: float
    shared_foundation_alignment_ratio: float
    integration_target_coverage_ratio: float
    gate_statuses: Mapping[str, bool]
    blocking_items: Tuple[str, ...]
    promotion_ready: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceFoundationPacket:
    packet: str
    stage: str
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    formal_objects: Tuple[BioSequenceFormalObject, ...]
    formal_asset_packs: Tuple[BioSequenceFormalAssetPack, ...]
    workflows: Tuple[BioSequenceWorkflowContract, ...]
    acceptance_gates: Tuple[BioSequenceAcceptanceGate, ...]
    acceptance_samples: Tuple[BioSequenceAcceptanceSample, ...]
    template_assets: Tuple[BioSequenceTemplateAsset, ...]
    external_bridges: Tuple[BioSequenceExternalBridge, ...]
    promotion_rules: Tuple[BioSequencePromotionRule, ...]
    stage_deliverables: Tuple[BioSequenceStageDeliverable, ...]
    workflow_asset_packs: Tuple[BioSequenceWorkflowAssetPack, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    reference_alignment: Mapping[str, Any]
    handoff_contracts: Mapping[str, str]
    hardware_evaluation_lanes: Tuple[str, ...]
    degradation_paths: Mapping[str, str]
    delivery_coverage: BioSequenceDeliveryCoverage
    freeze_readiness_report: BioSequenceFreezeReadinessReport
    stage_exit_criteria: Tuple[str, ...]
    surface_packet: PythonSurfaceBackendPacket
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BioSequenceFoundationWorkspaceEntry:
    entry_id: str
    foundation_packet: BioSequenceFoundationPacket
    public_samples: Tuple[BioSequenceAcceptanceSample, ...]
    template_assets: Tuple[BioSequenceTemplateAsset, ...]
    acceptance_evaluation: BioSequenceAcceptanceEvaluation
    asset_inventory: Mapping[str, Mapping[str, str]]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@lru_cache(maxsize=1)
def _manifest_asset() -> Dict[str, Any]:
    return dict(bio_sequence_asset("bio_sequence_foundation_freeze_manifest"))


@lru_cache(maxsize=1)
def _gates_asset() -> Dict[str, Any]:
    return dict(bio_sequence_asset("bio_sequence_acceptance_gates"))


@lru_cache(maxsize=1)
def _samples_asset() -> Dict[str, Any]:
    return dict(bio_sequence_asset("bio_sequence_acceptance_samples"))


@lru_cache(maxsize=1)
def _templates_asset() -> Dict[str, Any]:
    return dict(bio_sequence_asset("bio_sequence_workspace_templates"))


@lru_cache(maxsize=1)
def _archive_asset() -> Dict[str, Any]:
    return dict(bio_sequence_asset("bio_sequence_formal_asset_archive"))


@lru_cache(maxsize=1)
def _binary_bridge_fixtures_asset() -> Dict[str, Any]:
    return dict(bio_sequence_asset("bio_sequence_binary_bridge_fixtures"))


@lru_cache(maxsize=1)
def _binary_bridge_fixture_map() -> Dict[str, Mapping[str, Any]]:
    return {
        str(item["fixture_id"]): item
        for item in _binary_bridge_fixtures_asset().get("fixtures", ())
    }


def bio_sequence_formal_objects() -> Tuple[BioSequenceFormalObject, ...]:
    manifest = _manifest_asset()
    return tuple(
        BioSequenceFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=_commitment_level(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        )
        for item in manifest.get("formal_objects", ())
    )


def bio_sequence_formal_asset_packs() -> Tuple[BioSequenceFormalAssetPack, ...]:
    manifest = _manifest_asset()
    return tuple(
        BioSequenceFormalAssetPack(
            pack_id=str(item["pack_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=_commitment_level(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", ())),
        )
        for item in manifest.get("formal_asset_packs", ())
    )


def bio_sequence_workflow_contracts() -> Tuple[BioSequenceWorkflowContract, ...]:
    manifest = _manifest_asset()
    return tuple(
        BioSequenceWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            commitment=_commitment_level(str(item["commitment"])),
        )
        for item in manifest.get("workflows_served", ())
    )


def bio_sequence_acceptance_gates() -> Tuple[BioSequenceAcceptanceGate, ...]:
    gates = _gates_asset()
    return tuple(
        BioSequenceAcceptanceGate(
            gate_id=str(item["gate_id"]),
            dimension=_gate_dimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(name) for name in item.get("evidence_assets", ())),
        )
        for item in gates.get("acceptance_gates", ())
    )


def bio_sequence_acceptance_samples(*, public_only: bool = False) -> Tuple[BioSequenceAcceptanceSample, ...]:
    samples = []
    for item in _samples_asset().get("acceptance_samples", ()):
        sample = BioSequenceAcceptanceSample(
            sample_id=str(item["sample_id"]),
            title=str(item["title"]),
            scenario=str(item["scenario"]),
            format_kind=_format_kind(str(item["format"])),
            molecule=_molecule_kind(str(item["molecule"])),
            workflow_role=str(item["workflow_role"]),
            public=bool(item.get("public", True)),
            input_text=str(item.get("input_text", "")),
            input_fixture_id=str(item.get("input_fixture_id", "")),
            source_archive_record_id=str(item.get("source_archive_record_id", "")),
            expected_object_kind=_object_kind(str(item.get("expected_object_kind", "unknown"))),
            expected_asset_kind=_asset_kind(str(item.get("expected_asset_kind", "unknown"))),
            promoted_asset_kind=_asset_kind(str(item.get("promoted_asset_kind", "unknown"))),
            expected_record_count=int(item.get("expected_record_count", 0)),
            expected_total_bases=int(item.get("expected_total_bases", 0)),
            expected_ambiguous_bases=int(item.get("expected_ambiguous_bases", 0)),
            expected_bridge_required=bool(item.get("expected_bridge_required", False)),
            template_id=str(item.get("template_id", "")),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            gate_ids=tuple(str(name) for name in item.get("gate_ids", ())),
            required_formal_outputs=tuple(str(name) for name in item.get("required_formal_outputs", ())),
        )
        if not public_only or sample.public:
            samples.append(sample)
    return tuple(samples)


def bio_sequence_template_assets() -> Tuple[BioSequenceTemplateAsset, ...]:
    templates = _templates_asset()
    return tuple(
        BioSequenceTemplateAsset(
            template_id=str(item["template_id"]),
            display_name=str(item["display_name"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=_commitment_level(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
            workspace_object_kind=_object_kind(str(item["workspace_object_kind"])),
            required_fields=tuple(str(name) for name in item.get("required_fields", ())),
            required_metadata=tuple(str(name) for name in item.get("required_metadata", ())),
            version_trace_fields=tuple(str(name) for name in item.get("version_trace_fields", ())),
        )
        for item in templates.get("template_assets", ())
    )


def _foundation_packet_acceptance_samples() -> Tuple[BioSequenceAcceptanceSample, ...]:
    return tuple(
        sample
        for sample in bio_sequence_acceptance_samples(public_only=True)
        if sample.expected_object_kind is BioSequenceObjectKind.SEQUENCE_BATCH
    )


def _workspace_public_sequence_samples() -> Tuple[BioSequenceAcceptanceSample, ...]:
    return tuple(
        sample
        for sample in _foundation_packet_acceptance_samples()
        if sample.scenario != "proteome_reference_analysis"
    )


def bio_sequence_archive_records() -> Tuple[BioSequenceArchiveRecord, ...]:
    archive = _archive_asset()
    return tuple(
        BioSequenceArchiveRecord(
            record_id=str(item["record_id"]),
            display_name=str(item["display_name"]),
            scenario=str(item["scenario"]),
            workflow_ids=tuple(str(name) for name in item.get("workflow_ids", ())),
            object_kind=_object_kind(str(item["object_kind"])),
            asset_kind=_asset_kind(str(item["asset_kind"])),
            format_kind=_format_kind(str(item["format"])),
            template_id=str(item["template_id"]),
            asset_path=str(item["asset_path"]),
            commitment=_commitment_level(str(item["commitment"])),
            source_sample_ids=tuple(
                str(name) for name in item.get("source_sample_ids", ())
            ),
            integration_targets=tuple(
                str(name) for name in item.get("integration_targets", ())
            ),
            archive_scope=tuple(str(name) for name in item.get("archive_scope", ())),
            required_diagnostic_tags=tuple(
                str(name) for name in item.get("required_diagnostic_tags", ())
            ),
            serialized_text=str(item.get("serialized_text", "")),
        )
        for item in archive.get("archive_records", ())
    )


def bio_sequence_workflow_asset_packs() -> Tuple[BioSequenceWorkflowAssetPack, ...]:
    archive = _archive_asset()
    return tuple(
        BioSequenceWorkflowAssetPack(
            pack_id=str(item["pack_id"]),
            display_name=str(item["display_name"]),
            scenario=str(item["scenario"]),
            workflow_ids=tuple(str(name) for name in item.get("workflow_ids", ())),
            record_ids=tuple(str(name) for name in item.get("record_ids", ())),
            commitment=_commitment_level(str(item["commitment"])),
        )
        for item in archive.get("workflow_asset_packs", ())
    )


def bio_sequence_external_bridges() -> Tuple[BioSequenceExternalBridge, ...]:
    manifest = _manifest_asset()
    return tuple(
        BioSequenceExternalBridge(
            bridge_id=str(item["bridge_id"]),
            upstream=str(item["upstream"]),
            scope=str(item["scope"]),
            commitment=_commitment_level(str(item["commitment"])),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
        )
        for item in manifest.get("external_bridges", ())
    )


def bio_sequence_promotion_rules() -> Tuple[BioSequencePromotionRule, ...]:
    manifest = _manifest_asset()
    return tuple(
        BioSequencePromotionRule(
            capability_id=str(item["capability_id"]),
            current_commitment=_commitment_level(str(item["current_commitment"])),
            target_commitment=_commitment_level(str(item["target_commitment"])),
            target_stage=str(item["target_stage"]),
            condition=str(item["condition"]),
        )
        for item in manifest.get("promotion_rules", ())
    )


def bio_sequence_stage_deliverables() -> Tuple[BioSequenceStageDeliverable, ...]:
    manifest = _manifest_asset()
    return tuple(
        BioSequenceStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=str(item["stage"]),
            commitment=_commitment_level(str(item["commitment"])),
            audience=tuple(str(name) for name in item.get("audience", ())),
        )
        for item in manifest.get("stage_deliverables", ())
    )


def bio_sequence_public_sample_ids() -> Tuple[str, ...]:
    manifest = _manifest_asset()
    declared = tuple(str(item) for item in manifest.get("public_sample_ids", ()))
    if declared:
        return declared
    return tuple(
        sample.sample_id for sample in bio_sequence_acceptance_samples(public_only=True)
    )


def bio_sequence_public_sample_id_find(sample_id: str | None) -> str | None:
    if not sample_id:
        return None
    for candidate in bio_sequence_public_sample_ids():
        if candidate == sample_id:
            return candidate
    return None


def bio_sequence_public_formal_output_samples() -> Tuple[BioSequencePublicFormalOutputSample, ...]:
    return tuple(
        BioSequencePublicFormalOutputSample(
            sample_id=sample.sample_id,
            title=sample.title,
            format_kind=sample.format_kind,
            molecule=sample.molecule,
            workflow_role=sample.workflow_role,
            expected_object_kind=sample.expected_object_kind,
            expected_asset_kind=sample.expected_asset_kind,
            source_archive_record_id=sample.source_archive_record_id,
            expected_record_count=sample.expected_record_count,
            expected_total_bases=sample.expected_total_bases,
            expected_ambiguous_bases=sample.expected_ambiguous_bases,
            expected_bridge_required=sample.expected_bridge_required,
            template_id=sample.template_id,
            workspace_path=_bio_sequence_public_formal_output_workspace_path(
                sample.sample_id,
                sample.expected_object_kind,
            ),
            workflow_lanes=sample.workflow_lanes,
        )
        for sample in bio_sequence_acceptance_samples(public_only=True)
        if sample.expected_object_kind is not BioSequenceObjectKind.SEQUENCE_BATCH
    )


def bio_sequence_public_formal_output_sample_ids() -> Tuple[str, ...]:
    return tuple(sample.sample_id for sample in bio_sequence_public_formal_output_samples())


def bio_sequence_public_formal_output_sample_id_find(sample_id: str | None) -> str | None:
    if not sample_id:
        return None
    for candidate in bio_sequence_public_formal_output_sample_ids():
        if candidate == sample_id:
            return candidate
    return None


def bio_sequence_public_formal_output_sample_find(
    sample_id: str | None,
) -> BioSequencePublicFormalOutputSample | None:
    if not sample_id:
        return None
    for sample in bio_sequence_public_formal_output_samples():
        if sample.sample_id == sample_id:
            return sample
    return None


def bio_sequence_acceptance_sample_ids() -> Tuple[str, ...]:
    return tuple(sample.sample_id for sample in _foundation_packet_acceptance_samples())


def bio_sequence_acceptance_sample_id_find(sample_id: str | None) -> str | None:
    if not sample_id:
        return None
    for candidate in bio_sequence_acceptance_sample_ids():
        if candidate == sample_id:
            return candidate
    return None


def bio_sequence_public_capabilities() -> Tuple[str, ...]:
    manifest = _manifest_asset()
    return tuple(str(item) for item in manifest.get("public_capabilities", ()))


def bio_sequence_internal_validation_capabilities() -> Tuple[str, ...]:
    manifest = _manifest_asset()
    return tuple(
        str(item) for item in manifest.get("internal_validation_only_capabilities", ())
    )


def bio_sequence_integration_targets() -> Tuple[str, ...]:
    manifest = _manifest_asset()
    return tuple(str(item) for item in manifest.get("integration_targets", ()))


def bio_sequence_public_workspace_integration_targets() -> Tuple[str, ...]:
    return bio_sequence_integration_targets()


def bio_sequence_public_workspace_integration_target_find(target: str | None) -> str | None:
    if not target:
        return None
    for candidate in bio_sequence_public_workspace_integration_targets():
        if candidate == target:
            return candidate
    return None


def bio_sequence_shared_foundation_alignment() -> Dict[str, str]:
    manifest = _manifest_asset()
    return {
        str(key): str(value)
        for key, value in manifest.get("shared_foundation_alignment", {}).items()
    }


def bio_sequence_reference_alignment() -> Dict[str, str]:
    manifest = _manifest_asset()
    return {
        str(key): str(value)
        for key, value in manifest.get("reference_alignment", {}).items()
    }


def bio_sequence_handoff_contracts() -> Dict[str, str]:
    manifest = _manifest_asset()
    return {
        str(key): str(value) for key, value in manifest.get("handoff_contracts", {}).items()
    }


def bio_sequence_degradation_paths() -> Dict[str, str]:
    manifest = _manifest_asset()
    return {
        str(key): str(value) for key, value in manifest.get("degradation_paths", {}).items()
    }


def bio_sequence_acceptance_gate_find(gate_id: str) -> BioSequenceAcceptanceGate | None:
    for gate in bio_sequence_acceptance_gates():
        if gate.gate_id == gate_id:
            return gate
    return None


def bio_sequence_acceptance_sample_find(sample_id: str) -> BioSequenceAcceptanceSample | None:
    for sample in bio_sequence_acceptance_samples():
        if sample.sample_id == sample_id:
            return sample
    return None


def bio_sequence_formal_object_find(object_id: str) -> BioSequenceFormalObject | None:
    for formal_object in bio_sequence_formal_objects():
        if formal_object.object_id == object_id:
            return formal_object
    return None


def bio_sequence_formal_asset_pack_find(pack_id: str) -> BioSequenceFormalAssetPack | None:
    for pack in bio_sequence_formal_asset_packs():
        if pack.pack_id == pack_id:
            return pack
    return None


def bio_sequence_template_asset_find(template_id: str) -> BioSequenceTemplateAsset | None:
    for template in bio_sequence_template_assets():
        if template.template_id == template_id:
            return template
    return None


def bio_sequence_archive_record_find(record_id: str) -> BioSequenceArchiveRecord | None:
    for record in bio_sequence_archive_records():
        if record.record_id == record_id:
            return record
    return None


def bio_sequence_workflow_contract_find(workflow_id: str) -> BioSequenceWorkflowContract | None:
    for workflow in bio_sequence_workflow_contracts():
        if workflow.workflow_id == workflow_id:
            return workflow
    return None


def bio_sequence_workflow_asset_pack_find(pack_id: str) -> BioSequenceWorkflowAssetPack | None:
    for pack in bio_sequence_workflow_asset_packs():
        if pack.pack_id == pack_id:
            return pack
    return None


def bio_sequence_external_bridge_find(bridge_id: str) -> BioSequenceExternalBridge | None:
    for bridge in bio_sequence_external_bridges():
        if bridge.bridge_id == bridge_id:
            return bridge
    return None


def bio_sequence_promotion_rule_find(capability_id: str) -> BioSequencePromotionRule | None:
    for rule in bio_sequence_promotion_rules():
        if rule.capability_id == capability_id:
            return rule
    return None


def bio_sequence_stage_deliverable_find(deliverable_id: str) -> BioSequenceStageDeliverable | None:
    for deliverable in bio_sequence_stage_deliverables():
        if deliverable.deliverable_id == deliverable_id:
            return deliverable
    return None


_INPUT_ROUTE_CONTRACTS = (
    {
        "format_kind": "fasta",
        "route_id": "route.fasta.sequence_batch",
        "object_kind": "sequence_batch",
        "asset_kind": "sequence_batch",
        "promoted_object_kind": "sequence_batch",
        "promoted_asset_kind": "sequence_batch",
        "commitment": "public_freeze",
        "read_level": "formal_public",
        "write_level": "formal_public",
        "formal_asset": True,
        "external_bridge_required": False,
        "workflow_lanes": (
            "sequence_and_omics_data_ingress",
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "",
        "diagnostic_message": "",
    },
    {
        "format_kind": "fastq",
        "route_id": "route.fastq.sequence_batch",
        "object_kind": "sequence_batch",
        "asset_kind": "sequence_batch",
        "promoted_object_kind": "sequence_batch",
        "promoted_asset_kind": "sequence_batch",
        "commitment": "public_freeze",
        "read_level": "formal_public",
        "write_level": "formal_public",
        "formal_asset": True,
        "external_bridge_required": False,
        "workflow_lanes": (
            "sequence_and_omics_data_ingress",
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "",
        "diagnostic_message": "",
    },
    {
        "format_kind": "sam",
        "route_id": "route.sam.alignment_bridge",
        "object_kind": "raw_alignment",
        "asset_kind": "unknown",
        "promoted_object_kind": "unknown",
        "promoted_asset_kind": "unknown",
        "commitment": "internal_validation",
        "read_level": "internal_validate",
        "write_level": "none",
        "formal_asset": False,
        "external_bridge_required": True,
        "workflow_lanes": (
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "input.bridge.alignment",
        "diagnostic_message": "raw alignment input must be bridged into a formal workflow asset",
    },
    {
        "format_kind": "bam",
        "route_id": "route.bam.alignment_bridge",
        "object_kind": "raw_alignment",
        "asset_kind": "unknown",
        "promoted_object_kind": "unknown",
        "promoted_asset_kind": "unknown",
        "commitment": "internal_validation",
        "read_level": "internal_validate",
        "write_level": "none",
        "formal_asset": False,
        "external_bridge_required": True,
        "workflow_lanes": (
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "input.bridge.alignment",
        "diagnostic_message": "raw alignment input must be bridged into a formal workflow asset",
    },
    {
        "format_kind": "cram",
        "route_id": "route.cram.alignment_bridge",
        "object_kind": "raw_alignment",
        "asset_kind": "unknown",
        "promoted_object_kind": "unknown",
        "promoted_asset_kind": "unknown",
        "commitment": "internal_validation",
        "read_level": "internal_validate",
        "write_level": "none",
        "formal_asset": False,
        "external_bridge_required": True,
        "workflow_lanes": (
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "input.bridge.alignment",
        "diagnostic_message": "raw alignment input must be bridged into a formal workflow asset",
    },
    {
        "format_kind": "vcf",
        "route_id": "route.vcf.variant_bridge",
        "object_kind": "raw_variant",
        "asset_kind": "unknown",
        "promoted_object_kind": "variant_result_package",
        "promoted_asset_kind": "variant_result_package",
        "commitment": "internal_validation",
        "read_level": "internal_validate",
        "write_level": "none",
        "formal_asset": False,
        "external_bridge_required": True,
        "workflow_lanes": ("variation_and_expression_analysis",),
        "diagnostic_tag": "input.bridge.variant",
        "diagnostic_message": "raw variant input must be promoted into a formal variant result package",
    },
    {
        "format_kind": "bcf",
        "route_id": "route.bcf.variant_bridge",
        "object_kind": "raw_variant",
        "asset_kind": "unknown",
        "promoted_object_kind": "variant_result_package",
        "promoted_asset_kind": "variant_result_package",
        "commitment": "internal_validation",
        "read_level": "internal_validate",
        "write_level": "none",
        "formal_asset": False,
        "external_bridge_required": True,
        "workflow_lanes": ("variation_and_expression_analysis",),
        "diagnostic_tag": "input.bridge.variant",
        "diagnostic_message": "raw variant input must be promoted into a formal variant result package",
    },
    {
        "format_kind": "fasta_index",
        "route_id": "route.fasta_index.raw_index_bridge",
        "object_kind": "raw_index",
        "asset_kind": "sequence_index_repository",
        "promoted_object_kind": "sequence_index_repository",
        "promoted_asset_kind": "sequence_index_repository",
        "commitment": "internal_validation",
        "read_level": "internal_validate",
        "write_level": "none",
        "formal_asset": False,
        "external_bridge_required": True,
        "workflow_lanes": (
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "input.bridge.index",
        "diagnostic_message": "raw index input must be promoted into a formal sequence index repository",
    },
    {
        "format_kind": "gzip_index",
        "route_id": "route.gzip_index.raw_index_bridge",
        "object_kind": "raw_index",
        "asset_kind": "sequence_index_repository",
        "promoted_object_kind": "sequence_index_repository",
        "promoted_asset_kind": "sequence_index_repository",
        "commitment": "internal_validation",
        "read_level": "internal_validate",
        "write_level": "none",
        "formal_asset": False,
        "external_bridge_required": True,
        "workflow_lanes": (
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "input.bridge.index",
        "diagnostic_message": "raw index input must be promoted into a formal sequence index repository",
    },
    {
        "format_kind": "sequence_index_repo",
        "route_id": "route.sequence_index_repo.formal_asset",
        "object_kind": "sequence_index_repository",
        "asset_kind": "sequence_index_repository",
        "promoted_object_kind": "sequence_index_repository",
        "promoted_asset_kind": "sequence_index_repository",
        "commitment": "public_freeze",
        "read_level": "formal_public",
        "write_level": "formal_public",
        "formal_asset": True,
        "external_bridge_required": False,
        "workflow_lanes": (
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "",
        "diagnostic_message": "",
    },
    {
        "format_kind": "sample_metadata_directory",
        "route_id": "route.sample_metadata_directory.formal_asset",
        "object_kind": "sample_metadata_directory",
        "asset_kind": "sample_metadata_directory",
        "promoted_object_kind": "sample_metadata_directory",
        "promoted_asset_kind": "sample_metadata_directory",
        "commitment": "public_freeze",
        "read_level": "formal_public",
        "write_level": "formal_public",
        "formal_asset": True,
        "external_bridge_required": False,
        "workflow_lanes": (
            "sequence_and_omics_data_ingress",
            "quality_control_and_preprocessing",
        ),
        "diagnostic_tag": "",
        "diagnostic_message": "",
    },
    {
        "format_kind": "qc_report",
        "route_id": "route.qc_report.formal_asset",
        "object_kind": "qc_report",
        "asset_kind": "qc_report",
        "promoted_object_kind": "qc_report",
        "promoted_asset_kind": "qc_report",
        "commitment": "public_freeze",
        "read_level": "formal_public",
        "write_level": "formal_public",
        "formal_asset": True,
        "external_bridge_required": False,
        "workflow_lanes": (
            "quality_control_and_preprocessing",
            "variation_and_expression_analysis",
        ),
        "diagnostic_tag": "",
        "diagnostic_message": "",
    },
    {
        "format_kind": "variant_result_package",
        "route_id": "route.variant_result_package.formal_asset",
        "object_kind": "variant_result_package",
        "asset_kind": "variant_result_package",
        "promoted_object_kind": "variant_result_package",
        "promoted_asset_kind": "variant_result_package",
        "commitment": "public_freeze",
        "read_level": "formal_public",
        "write_level": "formal_public",
        "formal_asset": True,
        "external_bridge_required": False,
        "workflow_lanes": ("variation_and_expression_analysis",),
        "diagnostic_tag": "",
        "diagnostic_message": "",
    },
)


@lru_cache(maxsize=1)
def bio_sequence_input_route_contracts() -> Tuple[BioSequenceInputRouteContract, ...]:
    return tuple(
        BioSequenceInputRouteContract(
            format_kind=_format_kind(str(item["format_kind"])),
            route_id=str(item["route_id"]),
            object_kind=_object_kind(str(item["object_kind"])),
            asset_kind=_asset_kind(str(item["asset_kind"])),
            promoted_object_kind=_object_kind(str(item["promoted_object_kind"])),
            promoted_asset_kind=_asset_kind(str(item["promoted_asset_kind"])),
            commitment=_commitment_level(str(item["commitment"])),
            read_level=_support_level(str(item["read_level"])),
            write_level=_support_level(str(item["write_level"])),
            formal_asset=bool(item["formal_asset"]),
            external_bridge_required=bool(item["external_bridge_required"]),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            diagnostic_tag=str(item.get("diagnostic_tag", "")),
            diagnostic_message=str(item.get("diagnostic_message", "")),
        )
        for item in _INPUT_ROUTE_CONTRACTS
    )


def bio_sequence_input_route_contract_find(
    format_kind: BioSequenceFormatKind | str | None,
) -> BioSequenceInputRouteContract | None:
    if format_kind is None:
        return None
    kind = format_kind if isinstance(format_kind, BioSequenceFormatKind) else _format_kind(str(format_kind))
    if kind is BioSequenceFormatKind.UNKNOWN:
        return None
    for contract in bio_sequence_input_route_contracts():
        if contract.format_kind is kind:
            return contract
    return None


def _route_contract(format_kind: BioSequenceFormatKind) -> tuple[BioSequenceObjectKind, BioSequenceAssetKind, bool]:
    contract = bio_sequence_input_route_contract_find(format_kind)
    if contract is None:
        return BioSequenceObjectKind.UNKNOWN, BioSequenceAssetKind.UNKNOWN, False
    return contract.object_kind, contract.asset_kind, contract.external_bridge_required


def _allowed_alphabet(molecule: BioSequenceMoleculeKind) -> set[str]:
    if molecule is BioSequenceMoleculeKind.RNA:
        return {"A", "C", "G", "U"}
    if molecule is BioSequenceMoleculeKind.PROTEIN:
        return set("ABCDEFGHIKLMNPQRSTVWY")
    return {"A", "C", "G", "T"}


def _count_ambiguous(sequence: str, molecule: BioSequenceMoleculeKind) -> int:
    allowed = _allowed_alphabet(molecule)
    return sum(1 for char in sequence.upper() if char and char not in allowed)


def _sample_input_text(sample: BioSequenceAcceptanceSample) -> str:
    text = str(sample.input_text)
    if text.strip():
        return text

    record_id = str(sample.source_archive_record_id).strip()
    if not record_id:
        return text

    record = bio_sequence_archive_record_find(record_id)
    if record is None:
        raise ValueError(f"bio sample references a missing archive record: {record_id}")
    return record.serialized_text


def _binary_bridge_fixture_payload(fixture_id: str) -> bytes:
    fixture = _binary_bridge_fixture_map().get(str(fixture_id).strip())
    if fixture is None:
        raise ValueError(f"bio sample references a missing binary fixture: {fixture_id}")
    if str(fixture.get("encoding", "")).lower() != "hex":
        raise ValueError(f"binary fixture {fixture_id} uses an unsupported encoding")
    payload_hex = str(fixture.get("payload_hex", "")).strip()
    if not payload_hex:
        raise ValueError(f"binary fixture {fixture_id} does not define payload_hex")
    try:
        return bytes.fromhex(payload_hex)
    except ValueError as exc:
        raise ValueError(f"binary fixture {fixture_id} contains malformed hex payload") from exc


def _sample_input_bytes(sample: BioSequenceAcceptanceSample) -> bytes:
    fixture_id = str(sample.input_fixture_id).strip()
    if fixture_id:
        return _binary_bridge_fixture_payload(fixture_id)
    return _sample_input_text(sample).encode("utf-8")


def _parse_fasta(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    record_count = 0
    total_bases = 0
    ambiguous = 0
    current = []

    for raw_line in _sample_input_text(sample).splitlines():
        line = raw_line.strip()
        if not line:
            continue
        if line.startswith(">"):
            if current:
                sequence = "".join(current)
                record_count += 1
                total_bases += len(sequence)
                ambiguous += _count_ambiguous(sequence, sample.molecule)
                current = []
            continue
        current.append(line)
    if current:
        sequence = "".join(current)
        record_count += 1
        total_bases += len(sequence)
        ambiguous += _count_ambiguous(sequence, sample.molecule)
    if record_count == 0:
        raise ValueError("fasta sample does not contain any records")
    return record_count, total_bases, ambiguous


def _parse_fastq(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    lines = [line.rstrip() for line in _sample_input_text(sample).splitlines() if line.strip()]
    if len(lines) % 4 != 0:
        raise ValueError("fastq sample is not divisible into four-line records")

    record_count = 0
    total_bases = 0
    ambiguous = 0

    for index in range(0, len(lines), 4):
        header, sequence, plus, quality = lines[index : index + 4]
        if not header.startswith("@"):
            raise ValueError("fastq header line must start with '@'")
        if not plus.startswith("+"):
            raise ValueError("fastq quality separator must start with '+'")
        if len(sequence) != len(quality):
            raise ValueError("fastq sequence and quality lengths differ")
        record_count += 1
        total_bases += len(sequence)
        ambiguous += _count_ambiguous(sequence, sample.molecule)
    return record_count, total_bases, ambiguous


def _parse_sam(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    record_count = 0
    total_bases = 0
    ambiguous = 0
    alignment_count = 0

    for raw_line in _sample_input_text(sample).splitlines():
        line = raw_line.strip()
        if not line or line.startswith("@"):
            continue

        alignment_count += 1
        fields = line.split("\t")
        if len(fields) < 11:
            raise ValueError("sam sample record must expose at least eleven tab fields")

        sequence = fields[9].strip()
        quality = fields[10].strip()
        if not sequence or sequence == "*":
            continue
        if quality not in ("", "*") and len(sequence) != len(quality):
            raise ValueError("sam sample sequence and quality lengths differ")

        record_count += 1
        total_bases += len(sequence)
        ambiguous += _count_ambiguous(sequence, sample.molecule)

    if record_count == 0:
        if alignment_count > 0:
            raise ValueError("sam sample does not contain any sequence payload records")
        raise ValueError("sam sample does not contain any alignment records")
    return record_count, total_bases, ambiguous


def _read_u32_le(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise ValueError("binary fixture ended before a 32-bit field was complete")
    return int.from_bytes(data[offset : offset + 4], "little", signed=False)


def _read_i32_le(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise ValueError("binary fixture ended before a signed 32-bit field was complete")
    return int.from_bytes(data[offset : offset + 4], "little", signed=True)


def _read_u64_le(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 8 > len(data):
        raise ValueError("binary fixture ended before a 64-bit field was complete")
    return int.from_bytes(data[offset : offset + 8], "little", signed=False)


def _decode_bam_base(code: int) -> str:
    return {
        1: "A",
        2: "C",
        4: "G",
        8: "T",
        15: "N",
    }.get(code & 0x0F, "N")


def _decode_bam_sequence(data: bytes, offset: int, length: int) -> str:
    byte_count = (length + 1) // 2
    if offset < 0 or offset + byte_count > len(data):
        raise ValueError("bam fixture ended before the sequence payload was complete")
    sequence: list[str] = []
    for index in range(length):
        packed = data[offset + (index // 2)]
        code = (packed >> 4) if (index % 2) == 0 else (packed & 0x0F)
        sequence.append(_decode_bam_base(code))
    return "".join(sequence)


def _parse_bam(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    data = _sample_input_bytes(sample)
    if len(data) < 8 or data[:4] != b"BAM\x01":
        raise ValueError("bam sample requires a BAMv1 magic header")
    header_length = _read_u32_le(data, 4)
    offset = 8
    if offset + header_length > len(data):
        raise ValueError("bam sample header text overruns the payload")
    offset += header_length
    reference_count = _read_u32_le(data, offset)
    offset += 4
    for _ in range(reference_count):
        name_length = _read_u32_le(data, offset)
        offset += 4
        if offset + name_length + 4 > len(data):
            raise ValueError("bam sample reference section is truncated")
        offset += name_length
        offset += 4

    record_count = 0
    total_bases = 0
    ambiguous = 0
    while offset < len(data):
        block_size = _read_u32_le(data, offset)
        offset += 4
        if offset + block_size > len(data):
            raise ValueError("bam sample record block overruns the payload")
        block_end = offset + block_size
        if offset + 32 > block_end:
            raise ValueError("bam sample record core is truncated")
        read_name_length = data[offset + 8]
        cigar_count = int.from_bytes(data[offset + 12 : offset + 14], "little", signed=False)
        sequence_length = _read_i32_le(data, offset + 16)
        if sequence_length < 0:
            raise ValueError("bam sample sequence length must not be negative")
        record_offset = offset + 32
        if record_offset + read_name_length > block_end:
            raise ValueError("bam sample read name overruns the record block")
        record_offset += read_name_length
        cigar_bytes = cigar_count * 4
        if record_offset + cigar_bytes > block_end:
            raise ValueError("bam sample cigar payload overruns the record block")
        record_offset += cigar_bytes
        sequence = _decode_bam_sequence(data, record_offset, sequence_length)
        record_offset += (sequence_length + 1) // 2
        quality_length = 0 if sequence_length == 0 else sequence_length
        if record_offset + quality_length > block_end:
            raise ValueError("bam sample quality payload overruns the record block")
        record_count += 1
        total_bases += sequence_length
        ambiguous += _count_ambiguous(sequence, sample.molecule)
        offset = block_end
    return record_count, total_bases, ambiguous


def _parse_vcf(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    record_count = sum(
        1
        for line in _sample_input_text(sample).splitlines()
        if line.strip() and not line.startswith("#")
    )
    if record_count == 0:
        raise ValueError("vcf sample does not contain any variant records")
    return record_count, 0, 0


def _parse_fasta_index(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    record_count = 0
    total_bases = 0

    for raw_line in _sample_input_text(sample).splitlines():
        line = raw_line.strip()
        if not line:
            continue
        fields = line.split("\t")
        if len(fields) < 5:
            raise ValueError("fasta index sample line must expose at least five tab fields")
        try:
            total_bases += int(fields[1])
        except ValueError as exc:
            raise ValueError("fasta index sample length field must be an integer") from exc
        record_count += 1

    if record_count == 0:
        raise ValueError("fasta index sample does not contain any index records")
    return record_count, total_bases, 0


def _parse_cram(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    data = _sample_input_bytes(sample)
    if len(data) < 26 or data[:4] != b"CRAM":
        raise ValueError("cram sample requires a CRAM magic header and file identifier")
    return 0, 0, 0


def _parse_bcf(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    data = _sample_input_bytes(sample)
    if len(data) < 9 or data[:3] != b"BCF":
        raise ValueError("bcf sample requires a BCF magic header")
    header_length = _read_u32_le(data, 5)
    offset = 9
    if header_length == 0 or offset + header_length > len(data):
        raise ValueError("bcf sample requires a complete embedded header block")
    header = data[offset : offset + header_length]
    offset += header_length
    if header.endswith(b"\0"):
        header = header[:-1]
    if b"#CHROM" not in header:
        raise ValueError("bcf sample requires an embedded #CHROM header line")
    record_count = 0
    while offset < len(data):
        shared_length = _read_u32_le(data, offset)
        indiv_length = _read_u32_le(data, offset + 4)
        offset += 8
        payload_length = shared_length + indiv_length
        if offset + payload_length > len(data):
            raise ValueError("bcf sample record payload overruns the binary fixture")
        offset += payload_length
        record_count += 1
    if record_count == 0:
        raise ValueError("bcf sample does not contain any variant records")
    return record_count, 0, 0


def _parse_gzip_index(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    data = _sample_input_bytes(sample)
    if len(data) < 8:
        raise ValueError("gzip index sample requires a pair-count header")
    pair_count = _read_u64_le(data, 0)
    expected_size = 8 + (pair_count * 16)
    if expected_size != len(data):
        raise ValueError("gzip index sample length does not match the declared pair count")
    return int(pair_count), 0, 0


def _parse_sample(sample: BioSequenceAcceptanceSample) -> tuple[int, int, int]:
    if sample.format_kind is BioSequenceFormatKind.FASTA:
        return _parse_fasta(sample)
    if sample.format_kind is BioSequenceFormatKind.FASTQ:
        return _parse_fastq(sample)
    if sample.format_kind is BioSequenceFormatKind.SAM:
        return _parse_sam(sample)
    if sample.format_kind is BioSequenceFormatKind.BAM:
        return _parse_bam(sample)
    if sample.format_kind is BioSequenceFormatKind.CRAM:
        return _parse_cram(sample)
    if sample.format_kind is BioSequenceFormatKind.FASTA_INDEX:
        return _parse_fasta_index(sample)
    if sample.format_kind is BioSequenceFormatKind.GZIP_INDEX:
        return _parse_gzip_index(sample)
    if sample.format_kind is BioSequenceFormatKind.VCF:
        return _parse_vcf(sample)
    if sample.format_kind is BioSequenceFormatKind.BCF:
        return _parse_bcf(sample)
    if sample.format_kind in (
        BioSequenceFormatKind.SAMPLE_METADATA_DIRECTORY,
        BioSequenceFormatKind.QC_REPORT,
        BioSequenceFormatKind.SEQUENCE_INDEX_REPO,
        BioSequenceFormatKind.VARIANT_RESULT_PACKAGE,
    ):
        parsed = _parse_archive_payload_text(sample.format_kind, _sample_input_text(sample))
        return (
            parsed.observed_record_count,
            parsed.observed_total_bases,
            parsed.observed_ambiguous_bases,
        )
    return 0, 0, 0


def _evaluate_sample(sample: BioSequenceAcceptanceSample) -> BioSequenceAcceptanceSampleReport:
    diagnostics = []
    observed_object_kind, observed_asset_kind, observed_bridge_required = _route_contract(sample.format_kind)
    observed_record_count = 0
    observed_total_bases = 0
    observed_ambiguous_bases = 0
    passed = True
    template = bio_sequence_template_asset_find(sample.template_id)

    try:
        observed_record_count, observed_total_bases, observed_ambiguous_bases = _parse_sample(sample)
    except ValueError as exc:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_PARSE_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message=str(exc),
                context={"sample_id": sample.sample_id, "format": sample.format_kind.value},
            )
        )

    if observed_object_kind is not sample.expected_object_kind:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_OBJECT_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="bio sample routed to an unexpected formal object kind",
                context={
                    "sample_id": sample.sample_id,
                    "expected_object_kind": sample.expected_object_kind.value,
                    "observed_object_kind": observed_object_kind.value,
                },
            )
        )

    if observed_asset_kind is not sample.expected_asset_kind:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_ASSET_KIND_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="bio sample routed to an unexpected asset kind",
                context={
                    "sample_id": sample.sample_id,
                    "expected_asset_kind": sample.expected_asset_kind.value,
                    "observed_asset_kind": observed_asset_kind.value,
                },
            )
        )

    if observed_bridge_required != sample.expected_bridge_required:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_BRIDGE_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="bio sample bridge expectation diverged from the frozen input route",
                context={
                    "sample_id": sample.sample_id,
                    "expected_bridge_required": sample.expected_bridge_required,
                    "observed_bridge_required": observed_bridge_required,
                },
            )
        )

    if observed_record_count != sample.expected_record_count:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_RECORD_COUNT_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="bio sample record count does not match the frozen expectation",
                context={
                    "sample_id": sample.sample_id,
                    "expected_record_count": sample.expected_record_count,
                    "observed_record_count": observed_record_count,
                },
            )
        )

    if observed_total_bases != sample.expected_total_bases:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_TOTAL_BASES_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="bio sample total base count does not match the frozen expectation",
                context={
                    "sample_id": sample.sample_id,
                    "expected_total_bases": sample.expected_total_bases,
                    "observed_total_bases": observed_total_bases,
                },
            )
        )

    if observed_ambiguous_bases != sample.expected_ambiguous_bases:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_AMBIGUOUS_BASES_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message="bio sample ambiguous-base count does not match the frozen expectation",
                context={
                    "sample_id": sample.sample_id,
                    "expected_ambiguous_bases": sample.expected_ambiguous_bases,
                    "observed_ambiguous_bases": observed_ambiguous_bases,
                },
            )
        )

    expected_template_object_kind = (
        sample.expected_object_kind.value
        if sample.expected_object_kind
        not in (
            BioSequenceObjectKind.UNKNOWN,
            BioSequenceObjectKind.RAW_ALIGNMENT,
            BioSequenceObjectKind.RAW_VARIANT,
            BioSequenceObjectKind.RAW_INDEX,
        )
        else sample.promoted_asset_kind.value
    )
    if template is None:
        passed = False
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_TEMPLATE_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="bio sample references a missing workspace template",
                context={
                    "sample_id": sample.sample_id,
                    "template_id": sample.template_id,
                },
            )
        )
    else:
        if template.workspace_object_kind != expected_template_object_kind:
            passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BIO_SAMPLE_TEMPLATE_OBJECT_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="bio sample template does not match the frozen object semantic",
                    context={
                        "sample_id": sample.sample_id,
                        "template_id": sample.template_id,
                        "expected_template_object_kind": expected_template_object_kind,
                        "observed_template_object_kind": template.workspace_object_kind,
                    },
                )
            )
        if template.workflow_id not in sample.workflow_lanes:
            passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BIO_SAMPLE_TEMPLATE_WORKFLOW_MISMATCH",
                    severity=DiagnosticSeverity.WARNING,
                    message="bio sample template workflow is not covered by the frozen workflow lanes",
                    context={
                        "sample_id": sample.sample_id,
                        "template_id": sample.template_id,
                        "template_workflow_id": template.workflow_id,
                        "workflow_lanes": sample.workflow_lanes,
                    },
                )
            )

    if passed:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BIO_SAMPLE_ACCEPTED",
                severity=DiagnosticSeverity.INFO,
                message="bio sample passed the frozen input-route checks",
                context={"sample_id": sample.sample_id, "template_id": sample.template_id},
            )
        )

    return BioSequenceAcceptanceSampleReport(
        sample_id=sample.sample_id,
        observed_object_kind=observed_object_kind,
        observed_asset_kind=observed_asset_kind,
        observed_record_count=observed_record_count,
        observed_total_bases=observed_total_bases,
        observed_ambiguous_bases=observed_ambiguous_bases,
        observed_bridge_required=observed_bridge_required,
        passed=passed,
        diagnostics=tuple(diagnostics),
    )


def _asset_file(asset_path: str) -> Path:
    location = str(asset_path).split("#", 1)[0]
    candidate = Path(location)
    if candidate.is_absolute():
        return candidate
    return _resolve_path(location)


def _template_map() -> Dict[str, BioSequenceTemplateAsset]:
    return {template.template_id: template for template in bio_sequence_template_assets()}


_ARCHIVED_FORMAL_OUTPUT_KINDS = (
    BioSequenceAssetKind.SAMPLE_METADATA_DIRECTORY,
    BioSequenceAssetKind.QC_REPORT,
    BioSequenceAssetKind.SEQUENCE_INDEX_REPOSITORY,
    BioSequenceAssetKind.VARIANT_RESULT_PACKAGE,
)

_REQUIRED_PUBLIC_INPUT_OBJECT_KINDS = (
    BioSequenceObjectKind.SEQUENCE_BATCH,
    BioSequenceObjectKind.SAMPLE_METADATA_DIRECTORY,
    BioSequenceObjectKind.QC_REPORT,
    BioSequenceObjectKind.SEQUENCE_INDEX_REPOSITORY,
    BioSequenceObjectKind.VARIANT_RESULT_PACKAGE,
)


def _archive_expected_magic(format_kind: BioSequenceFormatKind) -> str:
    if format_kind is BioSequenceFormatKind.SAMPLE_METADATA_DIRECTORY:
        return "#HALA-BIO-SAMPLE-METADATA\t1"
    if format_kind is BioSequenceFormatKind.QC_REPORT:
        return "#HALA-BIO-QC-REPORT\t1"
    if format_kind is BioSequenceFormatKind.SEQUENCE_INDEX_REPO:
        return "#HALA-BIO-INDEX\t1"
    if format_kind is BioSequenceFormatKind.VARIANT_RESULT_PACKAGE:
        return "#HALA-BIO-VARIANT-PACKAGE\t1"
    raise ValueError(f"unsupported archive format: {format_kind.value}")


def _parse_archive_int(value: str) -> int:
    text = str(value).strip()
    if not text:
        return 0
    try:
        return int(text)
    except ValueError:
        return int(float(text))


def _archive_required_metadata_path(
    format_kind: BioSequenceFormatKind,
    metadata_key: str,
) -> str:
    if (
        format_kind is BioSequenceFormatKind.SAMPLE_METADATA_DIRECTORY
        and metadata_key
        in {
            "sample_id",
            "subject_id",
            "specimen_id",
            "library_id",
            "assay_name",
            "platform_name",
            "run_id",
            "source_uri",
        }
    ):
        return f"records.{metadata_key}"
    return f"metadata.{metadata_key}"


def _parse_archive_payload_text(
    format_kind: BioSequenceFormatKind,
    serialized_text: str,
) -> _BioSequenceArchiveParsedPayload:
    lines = [line for line in serialized_text.splitlines() if line.strip()]
    if not lines:
        raise ValueError("archive record does not include serialized text")
    expected_magic = _archive_expected_magic(format_kind)
    if lines[0] != expected_magic:
        raise ValueError("archive record magic header does not match the declared format")

    top_fields: Dict[str, str] = {}
    metadata_values: Dict[str, str] = {}
    metadata_keys: set[str] = set()
    diagnostic_tags: set[str] = set()
    field_paths: set[str] = set()
    sample_entries: Dict[str, Dict[str, str]] = {}
    record_count = 0

    for line in lines[1:]:
        parts = line.split("\t")
        tag = parts[0]

        if tag == "@metadata":
            if len(parts) != 3:
                raise ValueError("metadata line is malformed")
            key = parts[1]
            metadata_keys.add(key)
            metadata_values[key] = parts[2]
            field_paths.add("metadata")
            field_paths.add(f"metadata.{key}")
            continue

        if tag == "@diagnostic":
            if len(parts) != 5:
                raise ValueError("diagnostic line is malformed")
            diagnostic_tags.add(parts[3])
            field_paths.add("diagnostics")
            field_paths.add("diagnostics.timestamp_us")
            continue

        if tag == "@record":
            if len(parts) != 9:
                raise ValueError("sample metadata record line is malformed")
            record_count += 1
            field_paths.add("records")
            for name in (
                "sample_id",
                "subject_id",
                "specimen_id",
                "library_id",
                "assay_name",
                "platform_name",
                "run_id",
                "source_uri",
            ):
                field_paths.add(f"records.{name}")
            sample_entries.setdefault(parts[1], {})
            continue

        if tag == "@entry":
            if len(parts) != 4:
                raise ValueError("sample metadata entry line is malformed")
            sample_id, key, value = parts[1], parts[2], parts[3]
            sample_entries.setdefault(sample_id, {})[key] = value
            metadata_keys.add(key)
            field_paths.add("records")
            field_paths.add("records.entries.key")
            field_paths.add("records.entries.value")
            field_paths.add(f"metadata.{key}")
            continue

        if tag == "@bucket":
            if len(parts) != 4:
                raise ValueError("index bucket line is malformed")
            field_paths.add("buckets")
            continue

        if tag == "@hit":
            if len(parts) != 3:
                raise ValueError("index hit line is malformed")
            field_paths.add("hits")
            continue

        if not tag.startswith("@") or len(parts) != 2:
            raise ValueError("archive line is malformed")

        field_name = tag[1:]
        top_fields[field_name] = parts[1]
        field_paths.add(field_name)

    if format_kind is BioSequenceFormatKind.SAMPLE_METADATA_DIRECTORY:
        total_bases = sum(
            _parse_archive_int(entries.get("total_bases", "0"))
            for entries in sample_entries.values()
        )
        ambiguous_bases = sum(
            _parse_archive_int(entries.get("ambiguous_bases", "0"))
            for entries in sample_entries.values()
        )
        observed_record_count = record_count
    elif format_kind is BioSequenceFormatKind.QC_REPORT:
        observed_record_count = _parse_archive_int(top_fields.get("total_records", "0"))
        total_bases = _parse_archive_int(top_fields.get("total_bases", "0"))
        ambiguous_bases = _parse_archive_int(top_fields.get("ambiguous_bases", "0"))
    elif format_kind is BioSequenceFormatKind.SEQUENCE_INDEX_REPO:
        observed_record_count = _parse_archive_int(top_fields.get("sequence_count", "0"))
        total_bases = _parse_archive_int(top_fields.get("total_bases", "0"))
        ambiguous_bases = 0
    elif format_kind is BioSequenceFormatKind.VARIANT_RESULT_PACKAGE:
        observed_record_count = _parse_archive_int(
            metadata_values.get("variant_record_count", "0")
        )
        total_bases = 0
        ambiguous_bases = 0
    else:
        raise ValueError(f"unsupported archive format: {format_kind.value}")

    return _BioSequenceArchiveParsedPayload(
        observed_record_count=observed_record_count,
        observed_total_bases=total_bases,
        observed_ambiguous_bases=ambiguous_bases,
        metadata_keys=tuple(sorted(metadata_keys)),
        diagnostic_tags=tuple(sorted(diagnostic_tags)),
        field_paths=tuple(sorted(field_paths)),
    )


def _parse_archive_record_payload(
    record: BioSequenceArchiveRecord,
) -> _BioSequenceArchiveParsedPayload:
    return _parse_archive_payload_text(record.format_kind, record.serialized_text)


@lru_cache(maxsize=1)
def _archive_validation_reports() -> Tuple[BioSequenceArchiveValidationReport, ...]:
    reports = []
    for record in bio_sequence_archive_records():
        diagnostics = []
        passed = True
        template = bio_sequence_template_asset_find(record.template_id)

        try:
            parsed = _parse_archive_record_payload(record)
        except ValueError as exc:
            reports.append(
                BioSequenceArchiveValidationReport(
                    record_id=record.record_id,
                    observed_record_count=0,
                    observed_total_bases=0,
                    observed_ambiguous_bases=0,
                    observed_metadata_keys=(),
                    observed_diagnostic_tags=(),
                    observed_field_paths=(),
                    passed=False,
                    diagnostics=(
                        DiagnosticRecord(
                            code="HALA_BIO_ARCHIVE_PARSE_FAILED",
                            severity=DiagnosticSeverity.WARNING,
                            message=str(exc),
                            context={"record_id": record.record_id},
                        ),
                    ),
                )
            )
            continue

        if template is None:
            passed = False
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BIO_ARCHIVE_TEMPLATE_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="archive record references a missing template contract",
                    context={
                        "record_id": record.record_id,
                        "template_id": record.template_id,
                    },
                )
            )
        else:
            if template.workspace_object_kind != record.object_kind.value:
                passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BIO_ARCHIVE_TEMPLATE_OBJECT_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="archive record template does not match the formal object semantic",
                        context={
                            "record_id": record.record_id,
                            "template_id": record.template_id,
                            "expected_object_kind": record.object_kind.value,
                            "observed_template_object_kind": template.workspace_object_kind,
                        },
                    )
                )
            if template.workflow_id not in record.workflow_ids:
                passed = False
                diagnostics.append(
                    DiagnosticRecord(
                        code="HALA_BIO_ARCHIVE_TEMPLATE_WORKFLOW_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="archive record template workflow is not declared in the frozen workflow contract",
                        context={
                            "record_id": record.record_id,
                            "template_id": record.template_id,
                            "template_workflow_id": template.workflow_id,
                            "workflow_ids": record.workflow_ids,
                        },
                    )
                )
            field_paths = set(parsed.field_paths)
            diagnostic_tags = set(parsed.diagnostic_tags)
            for field_name in template.required_fields:
                if field_name not in field_paths:
                    passed = False
                    diagnostics.append(
                        DiagnosticRecord(
                            code="HALA_BIO_ARCHIVE_REQUIRED_FIELD_MISSING",
                            severity=DiagnosticSeverity.WARNING,
                            message="archive record is missing a required field",
                            context={
                                "record_id": record.record_id,
                                "required_field": field_name,
                            },
                        )
                    )
            for metadata_key in template.required_metadata:
                required_path = _archive_required_metadata_path(
                    record.format_kind,
                    metadata_key,
                )
                if required_path not in field_paths:
                    passed = False
                    diagnostics.append(
                        DiagnosticRecord(
                            code="HALA_BIO_ARCHIVE_METADATA_MISSING",
                            severity=DiagnosticSeverity.WARNING,
                            message="archive record is missing a required metadata field",
                            context={
                                "record_id": record.record_id,
                                "required_metadata": metadata_key,
                            },
                        )
                    )
            for version_field in template.version_trace_fields:
                if version_field not in field_paths:
                    passed = False
                    diagnostics.append(
                        DiagnosticRecord(
                            code="HALA_BIO_ARCHIVE_VERSION_TRACE_MISSING",
                            severity=DiagnosticSeverity.WARNING,
                            message="archive record is missing a required version trace field",
                            context={
                                "record_id": record.record_id,
                                "required_version_trace_field": version_field,
                            },
                        )
                    )
            for diagnostic_tag in record.required_diagnostic_tags:
                if diagnostic_tag not in diagnostic_tags:
                    passed = False
                    diagnostics.append(
                        DiagnosticRecord(
                            code="HALA_BIO_ARCHIVE_DIAGNOSTIC_MISSING",
                            severity=DiagnosticSeverity.WARNING,
                            message="archive record is missing a required diagnostic tag",
                            context={
                                "record_id": record.record_id,
                                "required_diagnostic_tag": diagnostic_tag,
                            },
                        )
                    )

        if passed:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_BIO_ARCHIVE_VALIDATED",
                    severity=DiagnosticSeverity.INFO,
                    message="archive record satisfies the frozen formal asset contract",
                    context={"record_id": record.record_id},
                )
            )

        reports.append(
            BioSequenceArchiveValidationReport(
                record_id=record.record_id,
                observed_record_count=parsed.observed_record_count,
                observed_total_bases=parsed.observed_total_bases,
                observed_ambiguous_bases=parsed.observed_ambiguous_bases,
                observed_metadata_keys=parsed.metadata_keys,
                observed_diagnostic_tags=parsed.diagnostic_tags,
                observed_field_paths=parsed.field_paths,
                passed=passed,
                diagnostics=tuple(diagnostics),
            )
        )

    return tuple(reports)


def bio_sequence_validate_formal_asset_archive() -> Tuple[BioSequenceArchiveValidationReport, ...]:
    return _archive_validation_reports()


def _formal_output_archive_ratio() -> float:
    archive_asset_kinds = {
        record.asset_kind
        for record in bio_sequence_archive_records()
        if record.commitment
        in (
            BioSequenceCommitmentLevel.PUBLIC_FREEZE,
            BioSequenceCommitmentLevel.MAINLINE_READY,
        )
    }
    if not _ARCHIVED_FORMAL_OUTPUT_KINDS:
        return 1.0
    return sum(
        1 for kind in _ARCHIVED_FORMAL_OUTPUT_KINDS if kind in archive_asset_kinds
    ) / len(_ARCHIVED_FORMAL_OUTPUT_KINDS)


def _formal_output_traceability_ratio() -> float:
    reports = _archive_validation_reports()
    if not reports:
        return 0.0
    return sum(1 for report in reports if report.passed) / len(reports)


def _public_input_object_coverage_ratio(
    samples: Sequence[BioSequenceAcceptanceSample],
    reports: Sequence[BioSequenceAcceptanceSampleReport],
) -> float:
    if not _REQUIRED_PUBLIC_INPUT_OBJECT_KINDS:
        return 1.0

    observed = {
        report.observed_object_kind
        for sample, report in zip(samples, reports)
        if sample.public and report.passed
    }
    return sum(1 for kind in _REQUIRED_PUBLIC_INPUT_OBJECT_KINDS if kind in observed) / len(
        _REQUIRED_PUBLIC_INPUT_OBJECT_KINDS
    )


def _formal_route_archive_ratio(samples: Sequence[BioSequenceAcceptanceSample]) -> float:
    required_routes: set[tuple[str, BioSequenceAssetKind]] = set()
    for sample in samples:
        if not (sample.public or sample.expected_bridge_required):
            continue
        for output_kind in sample.required_formal_outputs:
            asset_kind = _asset_kind(output_kind)
            if asset_kind is BioSequenceAssetKind.UNKNOWN:
                continue
            required_routes.add((sample.sample_id, asset_kind))

    if not required_routes:
        return 1.0

    archived_routes = {
        (source_sample_id, record.asset_kind)
        for record in bio_sequence_archive_records()
        if record.commitment
        in (
            BioSequenceCommitmentLevel.PUBLIC_FREEZE,
            BioSequenceCommitmentLevel.MAINLINE_READY,
        )
        for source_sample_id in record.source_sample_ids
    }
    return sum(1 for route in required_routes if route in archived_routes) / len(required_routes)


def _formal_asset_metadata_completion_ratio() -> float:
    formal_objects = bio_sequence_formal_objects()
    if not formal_objects:
        return 0.0

    template_by_path = {
        template.asset_path: template for template in bio_sequence_template_assets()
    }
    complete = 0
    for formal_object in formal_objects:
        template = template_by_path.get(formal_object.asset_path)
        if template is None:
            continue
        if not _asset_file(formal_object.asset_path).is_file():
            continue
        if not _required_value_present(template.required_fields):
            continue
        if not _required_value_present(template.required_metadata):
            continue
        if not _required_value_present(template.version_trace_fields):
            continue
        complete += 1
    return complete / len(formal_objects)


def _version_trace_completion_ratio() -> float:
    templates = bio_sequence_template_assets()
    if not templates:
        return 0.0

    complete = 0
    for template in templates:
        if not _asset_file(template.asset_path).is_file():
            continue
        if not _required_value_present(template.version_trace_fields):
            continue
        complete += 1
    return complete / len(templates)


def _bridge_scope_violations(
    samples: Sequence[BioSequenceAcceptanceSample],
    reports: Sequence[BioSequenceAcceptanceSampleReport],
) -> float:
    documented_bridges = bio_sequence_external_bridges()
    documented_bridge_scope = bool(documented_bridges)
    violations = 0

    for sample, report in zip(samples, reports):
        if report.observed_bridge_required and not documented_bridge_scope:
            violations += 1
        if report.observed_bridge_required != sample.expected_bridge_required:
            violations += 1
    return float(violations)


def _medical_image_handoff_ready_ratio() -> float:
    manifest = _manifest_asset()
    handoff_status = str(
        manifest.get("handoff_contracts", {}).get("medical_image_precision", "")
    ).strip()
    return 1.0 if handoff_status == "ready" else 0.0


def _normalize_lane_key(value: str) -> str:
    normalized = str(value).strip().lower()
    suffix = "_fallback_plan"
    if normalized.endswith(suffix):
        normalized = normalized[: -len(suffix)]
    return normalized


def _hardware_degradation_path_ready_ratio() -> float:
    manifest = _manifest_asset()
    lanes = tuple(str(item) for item in manifest.get("hardware_evaluation_lanes", ()))
    if not lanes:
        return 1.0

    degradation_paths = {
        _normalize_lane_key(key): str(value)
        for key, value in manifest.get("degradation_paths", {}).items()
    }
    ready_count = 0
    for lane in lanes:
        key = _normalize_lane_key(lane)
        if key in degradation_paths and degradation_paths[key]:
            ready_count += 1
    return ready_count / len(lanes)


def _acceptance_metrics(
    samples: Sequence[BioSequenceAcceptanceSample],
    reports: Sequence[BioSequenceAcceptanceSampleReport],
) -> Dict[str, float]:
    public_reports = [
        report for sample, report in zip(samples, reports) if sample.public
    ]
    public_case_pass_ratio = 1.0
    if public_reports:
        public_case_pass_ratio = sum(
            1 for report in public_reports if report.passed
        ) / len(public_reports)

    return {
        "public_case_pass_ratio": float(public_case_pass_ratio),
        "public_input_object_coverage_ratio": float(
            _public_input_object_coverage_ratio(samples, reports)
        ),
        "formal_asset_metadata_completion": float(
            _formal_asset_metadata_completion_ratio()
        ),
        "formal_output_archive_ratio": float(_formal_output_archive_ratio()),
        "formal_output_traceability_ratio": float(
            _formal_output_traceability_ratio()
        ),
        "formal_route_archive_ratio": float(_formal_route_archive_ratio(samples)),
        "version_trace_completion": float(_version_trace_completion_ratio()),
        "max_bridge_scope_violations": float(
            _bridge_scope_violations(samples, reports)
        ),
        "medical_image_handoff_ready_ratio": float(
            _medical_image_handoff_ready_ratio()
        ),
        "hardware_degradation_path_ready_ratio": float(
            _hardware_degradation_path_ready_ratio()
        ),
    }


def _coverage_ratio(matched: int, total: int) -> float:
    if total <= 0:
        return 1.0
    return float(matched) / float(total)


_EXPECTED_PUBLIC_CAPABILITIES = (
    "detect_input_route",
    "read_fasta_fastq",
    "write_fasta_fastq",
    "build_sample_metadata_directory",
    "reconcile_samples",
    "build_qc_report",
    "build_sequence_index_repository",
    "archive_formal_asset_records",
    "validate_formal_asset_archive",
    "serialize_formal_assets",
    "compare_formal_assets",
    "ingest_formal_workspace_assets",
)

_EXPECTED_INTERNAL_VALIDATION_CAPABILITIES = (
    "read_sam_bam_cram_headers",
    "bridge_raw_vcf_bcf_into_variant_package",
    "bridge_raw_fai_gzi_into_index_repository",
    "anchor_extension_execution_chain",
    "batch_effect_correction_planning",
)

_EXPECTED_FORMAL_OBJECTS = (
    "sequence_batch",
    "sample_metadata_directory",
    "qc_report",
    "sequence_index_repository",
    "variant_result_package",
)

_EXPECTED_WORKFLOWS = (
    "sequence_and_omics_data_ingress",
    "quality_control_and_preprocessing",
    "variation_and_expression_analysis",
)

_EXPECTED_STAGE_DELIVERABLE_CATEGORIES = (
    "functional",
    "performance",
    "diagnostic",
    "documentation",
    "template",
    "asset_archive",
    "public_sample",
)

_EXPECTED_PUBLIC_SAMPLE_IDS = (
    "genome_reference_fasta_public",
    "genome_reads_fastq_public",
    "transcriptome_reads_fastq_public",
    "protein_reference_fasta_public",
    "protein_metadata_directory_public",
    "transcriptome_qc_report_public",
    "sequence_index_repository_public",
    "variant_result_package_public",
)

_PUBLIC_FORMAL_OUTPUT_WORKSPACE_PATHS = {
    "genome_reference_fasta_public": "project://bio_sequence_foundation/genome_variant_analysis/genome_reference_fasta_public",
    "genome_reads_fastq_public": "project://bio_sequence_foundation/genome_variant_analysis/genome_reads_fastq_public",
    "transcriptome_reads_fastq_public": "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public",
    "protein_reference_fasta_public": "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public",
    "protein_metadata_directory_public": "project://bio_sequence_foundation/proteome_reference_analysis/protein_reference_fasta_public",
    "transcriptome_qc_report_public": "project://bio_sequence_foundation/transcriptome_single_cell_analysis/transcriptome_reads_fastq_public",
    "sequence_index_repository_public": "project://bio_sequence_foundation/genome_variant_analysis/sequence_index_repository_public",
    "variant_result_package_public": "project://bio_sequence_foundation/genome_variant_analysis/variant_result_package_public",
}

_EXPECTED_ARCHIVE_OBJECT_KINDS = (
    "sample_metadata_directory",
    "qc_report",
    "sequence_index_repository",
    "variant_result_package",
)

_EXPECTED_INTEGRATION_TARGETS = (
    "desktop_workspace",
    "scheduler",
    "project_space",
    "visualization",
    "reporting",
    "database",
)

_EXPECTED_WORKFLOW_ASSET_PACKS = (
    "workflow_pack.genome_variant_analysis.public_outputs",
    "workflow_pack.transcriptome_single_cell_analysis.public_outputs",
    "workflow_pack.genome_reference_analysis.public_outputs",
    "workflow_pack.proteome_reference_analysis.public_outputs",
)

_EXPECTED_SHARED_FOUNDATION_ALIGNMENT = (
    "\u7edf\u4e00\u8fd0\u884c\u65f6\u4e0e\u9519\u8bef\u6a21\u578b",
    "\u7edf\u4e00\u5185\u5b58\u5206\u914d\u4e0e\u5bf9\u8c61\u6c60",
    "\u6570\u7ec4\u5f20\u91cf\u4e0e\u7a00\u758f\u5bb9\u5668",
    "\u6570\u503c\u4e0e\u7279\u6b8a\u51fd\u6570\u6838\u5fc3",
    "\u4f18\u5316\u4e0e\u81ea\u52a8\u5fae\u5206",
    "\u4efb\u52a1\u8c03\u5ea6\u4e0e\u5de5\u4f5c\u7a83\u53d6",
    "SIMD \u4e0e CPU \u5fae\u5185\u6838",
    "GPU \u540e\u7aef\u4e0e\u8bbe\u5907\u62bd\u8c61",
)


def bio_sequence_evaluate_acceptance(
    samples: Sequence[BioSequenceAcceptanceSample] | None = None,
    *,
    public_only: bool = False,
) -> BioSequenceAcceptanceEvaluation:
    selected_samples = (
        tuple(samples)
        if samples is not None
        else bio_sequence_acceptance_samples(public_only=public_only)
    )
    sample_reports = tuple(_evaluate_sample(sample) for sample in selected_samples)
    metrics = _acceptance_metrics(selected_samples, sample_reports)

    failing_gate_ids = []
    diagnostics = []
    for report in sample_reports:
        diagnostics.extend(report.diagnostics)
    for archive_report in _archive_validation_reports():
        diagnostics.extend(archive_report.diagnostics)

    for gate in bio_sequence_acceptance_gates():
        actual = float(metrics.get(gate.metric_id, 0.0))
        gate_passed = _metric_passes(gate.comparator, actual, gate.threshold)
        if not gate_passed:
            failing_gate_ids.append(gate.gate_id)
        diagnostics.append(
            DiagnosticRecord(
                code=(
                    "HALA_BIO_ACCEPTANCE_GATE_PASSED"
                    if gate_passed
                    else "HALA_BIO_ACCEPTANCE_GATE_FAILED"
                ),
                severity=(
                    DiagnosticSeverity.INFO
                    if gate_passed
                    else DiagnosticSeverity.WARNING
                ),
                message=(
                    "bio foundation acceptance gate passed"
                    if gate_passed
                    else "bio foundation acceptance gate failed"
                ),
                context={
                    "gate_id": gate.gate_id,
                    "metric_id": gate.metric_id,
                    "actual": actual,
                    "threshold": gate.threshold,
                    "comparator": gate.comparator,
                },
            )
        )

    passed = all(report.passed for report in sample_reports) and not failing_gate_ids
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_BIO_ACCEPTANCE_SUITE_PASSED"
                if passed
                else "HALA_BIO_ACCEPTANCE_SUITE_FAILED"
            ),
            severity=DiagnosticSeverity.INFO if passed else DiagnosticSeverity.WARNING,
            message=(
                "bio foundation acceptance suite passed"
                if passed
                else "bio foundation acceptance suite failed"
            ),
            context={
                "sample_count": len(sample_reports),
                "failing_gate_ids": tuple(failing_gate_ids),
            },
        )
    )

    return BioSequenceAcceptanceEvaluation(
        metrics=metrics,
        sample_reports=sample_reports,
        passed=passed,
        failing_gate_ids=tuple(failing_gate_ids),
        diagnostics=tuple(diagnostics),
    )


@lru_cache(maxsize=1)
def bio_sequence_delivery_coverage() -> BioSequenceDeliveryCoverage:
    manifest = _manifest_asset()
    categories: Dict[str, list[str]] = {
        "functional": [],
        "performance": [],
        "diagnostic": [],
        "documentation": [],
        "template": [],
        "asset_archive": [],
        "public_sample": [],
    }

    for deliverable in bio_sequence_stage_deliverables():
        bucket = categories.get(deliverable.category)
        if bucket is not None:
            bucket.append(deliverable.deliverable_id)

    return BioSequenceDeliveryCoverage(
        functional=tuple(categories["functional"]),
        performance=tuple(categories["performance"]),
        diagnostic=tuple(categories["diagnostic"]),
        documentation=tuple(categories["documentation"]),
        template=tuple(categories["template"]),
        asset_archive=tuple(categories["asset_archive"]),
        public_sample=tuple(categories["public_sample"]),
        public_capabilities=tuple(
            str(item) for item in manifest.get("public_capabilities", ())
        ),
        internal_validation_capabilities=tuple(
            str(item)
            for item in manifest.get("internal_validation_only_capabilities", ())
        ),
    )


@lru_cache(maxsize=1)
def bio_sequence_freeze_readiness_report() -> BioSequenceFreezeReadinessReport:
    manifest = _manifest_asset()
    packet_id = str(manifest.get("packet", BIO_SEQUENCE_FOUNDATION_PACKET))
    stage = str(manifest.get("stage", BIO_SEQUENCE_FOUNDATION_STAGE))
    public_capabilities = tuple(
        str(item) for item in manifest.get("public_capabilities", ())
    )
    internal_validation_capabilities = tuple(
        str(item) for item in manifest.get("internal_validation_only_capabilities", ())
    )
    formal_objects = bio_sequence_formal_objects()
    workflows = bio_sequence_workflow_contracts()
    stage_deliverables = bio_sequence_stage_deliverables()
    acceptance_samples = bio_sequence_acceptance_samples()
    archive_records = bio_sequence_archive_records()
    workflow_asset_packs = bio_sequence_workflow_asset_packs()
    external_bridges = bio_sequence_external_bridges()
    promotion_rules = bio_sequence_promotion_rules()
    public_sample_ids = bio_sequence_public_sample_ids()
    integration_targets = tuple(
        str(item) for item in manifest.get("integration_targets", ())
    )
    shared_foundation_alignment = {
        str(key): str(value)
        for key, value in manifest.get("shared_foundation_alignment", {}).items()
    }

    public_capability_set = set(public_capabilities)
    internal_validation_set = set(internal_validation_capabilities)
    integration_target_set = set(integration_targets)
    shared_foundation_set = set(shared_foundation_alignment)

    public_capability_coverage_ratio = _coverage_ratio(
        sum(1 for item in _EXPECTED_PUBLIC_CAPABILITIES if item in public_capability_set),
        len(_EXPECTED_PUBLIC_CAPABILITIES),
    )
    internal_validation_coverage_ratio = _coverage_ratio(
        sum(
            1
            for item in _EXPECTED_INTERNAL_VALIDATION_CAPABILITIES
            if item in internal_validation_set
        ),
        len(_EXPECTED_INTERNAL_VALIDATION_CAPABILITIES),
    )
    formal_object_coverage_ratio = _coverage_ratio(
        sum(
            1
            for object_id in _EXPECTED_FORMAL_OBJECTS
            if any(
                item.object_id == object_id
                and bool(item.asset_path)
                and bool(item.required_by_workflows)
                and bool(item.integration_targets)
                for item in formal_objects
            )
        ),
        len(_EXPECTED_FORMAL_OBJECTS),
    )
    workflow_coverage_ratio = _coverage_ratio(
        sum(
            1
            for workflow_id in _EXPECTED_WORKFLOWS
            if any(
                item.workflow_id == workflow_id
                and bool(item.required_objects)
                and bool(item.outputs)
                for item in workflows
            )
        ),
        len(_EXPECTED_WORKFLOWS),
    )

    deliverable_categories = {item.category for item in stage_deliverables}
    stage_deliverable_coverage_ratio = _coverage_ratio(
        sum(
            1
            for category in _EXPECTED_STAGE_DELIVERABLE_CATEGORIES
            if category in deliverable_categories
        ),
        len(_EXPECTED_STAGE_DELIVERABLE_CATEGORIES),
    )
    acceptance_sample_coverage_ratio = _coverage_ratio(
        sum(
            1
            for sample in acceptance_samples
            if bool(sample.template_id)
            and bool(sample.workflow_lanes)
            and bool(sample.gate_ids)
        ),
        len(acceptance_samples),
    )
    public_sample_coverage_ratio = _coverage_ratio(
        sum(
            1
            for sample_id in _EXPECTED_PUBLIC_SAMPLE_IDS
            if any(
                sample.sample_id == sample_id and sample.public
                for sample in acceptance_samples
            )
        ),
        len(_EXPECTED_PUBLIC_SAMPLE_IDS),
    )
    archive_record_coverage_ratio = _coverage_ratio(
        sum(
            1
            for object_kind in _EXPECTED_ARCHIVE_OBJECT_KINDS
            if any(
                record.object_kind.value == object_kind
                and bool(record.required_diagnostic_tags)
                for record in archive_records
            )
        ),
        len(_EXPECTED_ARCHIVE_OBJECT_KINDS),
    )
    workflow_asset_pack_coverage_ratio = _coverage_ratio(
        sum(
            1
            for pack_id in _EXPECTED_WORKFLOW_ASSET_PACKS
            if any(
                pack.pack_id == pack_id
                and bool(pack.workflow_ids)
                and bool(pack.record_ids)
                for pack in workflow_asset_packs
            )
        ),
        len(_EXPECTED_WORKFLOW_ASSET_PACKS),
    )
    bridge_exit_coverage_ratio = _coverage_ratio(
        sum(
            1
            for bridge in external_bridges
            if bool(bridge.scope)
            and bool(bridge.replacement_plan)
            and bool(bridge.exit_condition)
        ),
        len(external_bridges),
    )
    shared_foundation_alignment_ratio = _coverage_ratio(
        sum(
            1
            for item in _EXPECTED_SHARED_FOUNDATION_ALIGNMENT
            if item in shared_foundation_set
        ),
        len(_EXPECTED_SHARED_FOUNDATION_ALIGNMENT),
    )
    integration_target_coverage_ratio = _coverage_ratio(
        sum(
            1 for item in _EXPECTED_INTEGRATION_TARGETS if item in integration_target_set
        ),
        len(_EXPECTED_INTEGRATION_TARGETS),
    )

    declared_public_sample_ids = tuple(public_sample_ids)
    gate_statuses = {
        "public_capability_coverage": public_capability_coverage_ratio >= 1.0,
        "internal_validation_coverage": internal_validation_coverage_ratio >= 1.0,
        "formal_object_coverage": formal_object_coverage_ratio >= 1.0,
        "workflow_coverage": workflow_coverage_ratio >= 1.0,
        "stage_deliverable_coverage": stage_deliverable_coverage_ratio >= 1.0,
        "acceptance_sample_coverage": acceptance_sample_coverage_ratio >= 1.0,
        "public_sample_coverage": public_sample_coverage_ratio >= 1.0,
        "archive_record_coverage": archive_record_coverage_ratio >= 1.0,
        "workflow_asset_pack_coverage": workflow_asset_pack_coverage_ratio >= 1.0,
        "bridge_exit_coverage": bridge_exit_coverage_ratio >= 1.0,
        "shared_foundation_alignment": shared_foundation_alignment_ratio >= 1.0,
        "integration_target_coverage": integration_target_coverage_ratio >= 1.0,
        "promotion_rules_documented": bool(promotion_rules),
        "public_sample_manifest_declared": (
            len(declared_public_sample_ids) == len(_EXPECTED_PUBLIC_SAMPLE_IDS)
            and set(declared_public_sample_ids) == set(_EXPECTED_PUBLIC_SAMPLE_IDS)
        ),
    }
    blocking_items = tuple(
        gate_id for gate_id, passed in gate_statuses.items() if not passed
    )
    promotion_ready = not blocking_items

    return BioSequenceFreezeReadinessReport(
        packet_id=packet_id,
        stage=stage,
        status="ready" if promotion_ready else "blocked",
        public_capability_count=len(public_capabilities),
        internal_validation_capability_count=len(internal_validation_capabilities),
        formal_object_count=len(formal_objects),
        workflow_count=len(workflows),
        stage_deliverable_count=len(stage_deliverables),
        acceptance_sample_count=len(acceptance_samples),
        public_sample_count=len(public_sample_ids),
        archive_record_count=len(archive_records),
        workflow_asset_pack_count=len(workflow_asset_packs),
        external_bridge_count=len(external_bridges),
        promotion_rule_count=len(promotion_rules),
        shared_foundation_alignment_count=len(shared_foundation_alignment),
        integration_target_count=len(integration_targets),
        public_capability_coverage_ratio=public_capability_coverage_ratio,
        internal_validation_coverage_ratio=internal_validation_coverage_ratio,
        formal_object_coverage_ratio=formal_object_coverage_ratio,
        workflow_coverage_ratio=workflow_coverage_ratio,
        stage_deliverable_coverage_ratio=stage_deliverable_coverage_ratio,
        acceptance_sample_coverage_ratio=acceptance_sample_coverage_ratio,
        public_sample_coverage_ratio=public_sample_coverage_ratio,
        archive_record_coverage_ratio=archive_record_coverage_ratio,
        workflow_asset_pack_coverage_ratio=workflow_asset_pack_coverage_ratio,
        bridge_exit_coverage_ratio=bridge_exit_coverage_ratio,
        shared_foundation_alignment_ratio=shared_foundation_alignment_ratio,
        integration_target_coverage_ratio=integration_target_coverage_ratio,
        gate_statuses=gate_statuses,
        blocking_items=blocking_items,
        promotion_ready=promotion_ready,
    )


def _asset_inventory() -> Dict[str, Dict[str, str]]:
    inventory: Dict[str, Dict[str, str]] = {}
    for asset_name in bio_sequence_asset_names():
        asset_path = bio_sequence_asset_path(asset_name)
        inventory[asset_name] = {
            "path": asset_path,
            "digest": bio_sequence_asset_digest(asset_name),
            "exists": "true" if Path(asset_path).is_file() else "false",
        }
    return inventory


@lru_cache(maxsize=1)
def bio_sequence_foundation_packet() -> BioSequenceFoundationPacket:
    manifest = _manifest_asset()
    surface_packet = python_surface_backend_packet(
        "bioinformatics",
        _PUBLIC_OPERATIONS,
    )
    acceptance_evaluation = bio_sequence_evaluate_acceptance()
    delivery_coverage = bio_sequence_delivery_coverage()
    freeze_readiness_report = bio_sequence_freeze_readiness_report()

    diagnostics = list(surface_packet.diagnostics)
    diagnostics.extend(acceptance_evaluation.diagnostics)
    for asset_name in bio_sequence_asset_names():
        asset_path = Path(bio_sequence_asset_path(asset_name))
        asset_exists = asset_path.is_file()
        diagnostics.append(
            DiagnosticRecord(
                code=(
                    "HALA_BIO_FOUNDATION_ASSET_TRACKED"
                    if asset_exists
                    else "HALA_BIO_FOUNDATION_ASSET_MISSING"
                ),
                severity=(
                    DiagnosticSeverity.INFO
                    if asset_exists
                    else DiagnosticSeverity.WARNING
                ),
                message=(
                    "bio foundation asset is tracked and available"
                    if asset_exists
                    else "bio foundation asset is missing from the package tree"
                ),
                context={
                    "asset_name": asset_name,
                    "asset_path": str(asset_path),
                    "asset_digest": bio_sequence_asset_digest(asset_name),
                },
            )
        )

    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_BIO_FREEZE_READINESS_READY"
                if freeze_readiness_report.promotion_ready
                else "HALA_BIO_FREEZE_READINESS_BLOCKED"
            ),
            severity=(
                DiagnosticSeverity.INFO
                if freeze_readiness_report.promotion_ready
                else DiagnosticSeverity.WARNING
            ),
            message=(
                "bio foundation freeze readiness checks are satisfied"
                if freeze_readiness_report.promotion_ready
                else "bio foundation freeze readiness checks are blocked"
            ),
            context={
                "status": freeze_readiness_report.status,
                "blocking_items": freeze_readiness_report.blocking_items,
            },
        )
    )

    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_BIO_FOUNDATION_PACKET_READY"
                if acceptance_evaluation.passed
                else "HALA_BIO_FOUNDATION_PACKET_DEGRADED"
            ),
            severity=(
                DiagnosticSeverity.INFO
                if acceptance_evaluation.passed
                else DiagnosticSeverity.WARNING
            ),
            message=(
                "bioinformatics foundation packet is frozen and acceptance-backed"
                if acceptance_evaluation.passed
                else "bioinformatics foundation packet is present but acceptance-backed checks failed"
            ),
            context={
                "public_sample_count": len(_foundation_packet_acceptance_samples()),
                "failing_gate_ids": acceptance_evaluation.failing_gate_ids,
            },
        )
    )

    return BioSequenceFoundationPacket(
        packet=str(manifest.get("packet", BIO_SEQUENCE_FOUNDATION_PACKET)),
        stage=str(manifest.get("stage", BIO_SEQUENCE_FOUNDATION_STAGE)),
        version_semantics=str(
            manifest.get("version_semantics", BIO_SEQUENCE_FOUNDATION_VERSION)
        ),
        frozen_objects=tuple(str(item) for item in manifest.get("frozen_objects", ())),
        public_capabilities=tuple(
            str(item) for item in manifest.get("public_capabilities", ())
        ),
        internal_validation_only_capabilities=tuple(
            str(item)
            for item in manifest.get("internal_validation_only_capabilities", ())
        ),
        formal_objects=bio_sequence_formal_objects(),
        formal_asset_packs=bio_sequence_formal_asset_packs(),
        workflows=bio_sequence_workflow_contracts(),
        acceptance_gates=bio_sequence_acceptance_gates(),
        acceptance_samples=_foundation_packet_acceptance_samples(),
        template_assets=bio_sequence_template_assets(),
        external_bridges=bio_sequence_external_bridges(),
        promotion_rules=bio_sequence_promotion_rules(),
        stage_deliverables=bio_sequence_stage_deliverables(),
        workflow_asset_packs=bio_sequence_workflow_asset_packs(),
        asset_paths=tuple(str(item) for item in manifest.get("asset_paths", ())),
        integration_targets=tuple(
            str(item) for item in manifest.get("integration_targets", ())
        ),
        shared_foundation_alignment={
            str(key): str(value)
            for key, value in manifest.get("shared_foundation_alignment", {}).items()
        },
        reference_alignment={
            str(key): value for key, value in manifest.get("reference_alignment", {}).items()
        },
        handoff_contracts={
            str(key): str(value)
            for key, value in manifest.get("handoff_contracts", {}).items()
        },
        hardware_evaluation_lanes=tuple(
            str(item) for item in manifest.get("hardware_evaluation_lanes", ())
        ),
        degradation_paths={
            str(key): str(value)
            for key, value in manifest.get("degradation_paths", {}).items()
        },
        delivery_coverage=delivery_coverage,
        freeze_readiness_report=freeze_readiness_report,
        stage_exit_criteria=tuple(
            str(item) for item in manifest.get("stage_exit_criteria", ())
        ),
        surface_packet=surface_packet,
        diagnostics=tuple(diagnostics),
    )


def bio_sequence_foundation_workspace_entry() -> BioSequenceFoundationWorkspaceEntry:
    manifest = _manifest_asset()
    foundation_packet = bio_sequence_foundation_packet()
    public_samples = _workspace_public_sequence_samples()
    acceptance_evaluation = bio_sequence_evaluate_acceptance(public_only=True)
    diagnostics = list(foundation_packet.diagnostics)
    diagnostics.extend(acceptance_evaluation.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_BIO_WORKSPACE_ENTRY_READY",
            severity=DiagnosticSeverity.INFO,
            message="bio foundation workspace entry is ready for public workflow sequence samples",
            context={
                "entry_id": str(
                    manifest.get(
                        "workspace_entry_id",
                        "workspace_entry.bio_sequence_foundation",
                    )
                ),
                "public_sample_count": len(public_samples),
            },
        )
    )

    return BioSequenceFoundationWorkspaceEntry(
        entry_id=str(
            manifest.get("workspace_entry_id", "workspace_entry.bio_sequence_foundation")
        ),
        foundation_packet=foundation_packet,
        public_samples=public_samples,
        template_assets=bio_sequence_template_assets(),
        acceptance_evaluation=acceptance_evaluation,
        asset_inventory=_asset_inventory(),
        integration_targets=foundation_packet.integration_targets,
        diagnostics=tuple(diagnostics),
    )


def _bio_sequence_archive_payloads(*, public_only_acceptance: bool = False) -> Dict[str, Any]:
    acceptance_evaluation = bio_sequence_evaluate_acceptance(
        public_only=public_only_acceptance
    )
    return {
        "foundation_packet": bio_sequence_foundation_packet().to_dict(),
        "acceptance_evaluation": acceptance_evaluation.to_dict(),
        "delivery_coverage": bio_sequence_delivery_coverage().to_dict(),
        "freeze_readiness_report": bio_sequence_freeze_readiness_report().to_dict(),
        "workspace_entry": bio_sequence_foundation_workspace_entry().to_dict(),
        "foundation_manifest": bio_sequence_foundation_manifest(),
        "asset_manifest": list(bio_sequence_asset_manifest()),
    }


def _bio_sequence_public_acceptance_payload() -> Dict[str, Any]:
    return bio_sequence_public_acceptance_evaluation_contract().to_dict()


def _bio_sequence_public_delivery_coverage_payload() -> Dict[str, Any]:
    return bio_sequence_delivery_coverage().to_dict()


def _bio_sequence_public_freeze_readiness_report_payload() -> Dict[str, Any]:
    return bio_sequence_freeze_readiness_report().to_dict()


@lru_cache(maxsize=1)
def bio_sequence_public_workspace_entry_contract() -> BioSequencePublicWorkspaceEntry:
    manifest = _manifest_asset()
    foundation_packet = bio_sequence_foundation_packet()
    return BioSequencePublicWorkspaceEntry(
        entry_id=str(
            manifest.get("workspace_entry_id", "workspace_entry.bio_sequence_foundation")
        ),
        packet_id=foundation_packet.packet,
        public_sample_ids=bio_sequence_public_sample_ids(),
        acceptance_sample_ids=tuple(
            sample.sample_id for sample in foundation_packet.acceptance_samples
        ),
        formal_output_inventory=bio_sequence_public_formal_output_inventory(),
        integration_targets=foundation_packet.integration_targets,
        asset_path=bio_sequence_asset_path("bio_sequence_foundation_freeze_manifest"),
    )


def _bio_sequence_public_workspace_entry_payload() -> Dict[str, Any]:
    return bio_sequence_public_workspace_entry_contract().to_dict()


def bio_sequence_public_workspace_entry() -> Mapping[str, Any]:
    return dict(_bio_sequence_public_workspace_entry_payload())


def bio_sequence_public_workspace_entry_id() -> str:
    return bio_sequence_public_workspace_entry_contract().entry_id


def bio_sequence_public_workspace_packet_id() -> str:
    return bio_sequence_public_workspace_entry_contract().packet_id


def bio_sequence_public_workspace_asset_path() -> str:
    return bio_sequence_public_workspace_entry_contract().asset_path


def bio_sequence_public_workspace_entry_public_sample_ids() -> Tuple[str, ...]:
    return bio_sequence_public_workspace_entry_contract().public_sample_ids


def bio_sequence_public_workspace_entry_public_sample_id_count() -> int:
    return len(bio_sequence_public_workspace_entry_public_sample_ids())


def bio_sequence_public_workspace_entry_public_sample_id_get(
    index: int,
) -> str | None:
    public_sample_ids = bio_sequence_public_workspace_entry_public_sample_ids()
    if index < 0 or index >= len(public_sample_ids):
        return None
    return public_sample_ids[index]


def bio_sequence_public_workspace_entry_public_sample_id_find(
    sample_id: str | None,
) -> str | None:
    if not sample_id:
        return None
    for candidate in bio_sequence_public_workspace_entry_public_sample_ids():
        if candidate == sample_id:
            return candidate
    return None


def bio_sequence_public_workspace_entry_acceptance_sample_ids() -> Tuple[str, ...]:
    return bio_sequence_public_workspace_entry_contract().acceptance_sample_ids


def bio_sequence_public_workspace_entry_acceptance_sample_id_count() -> int:
    return len(bio_sequence_public_workspace_entry_acceptance_sample_ids())


def bio_sequence_public_workspace_entry_acceptance_sample_id_get(
    index: int,
) -> str | None:
    acceptance_sample_ids = bio_sequence_public_workspace_entry_acceptance_sample_ids()
    if index < 0 or index >= len(acceptance_sample_ids):
        return None
    return acceptance_sample_ids[index]


def bio_sequence_public_workspace_entry_acceptance_sample_id_find(
    sample_id: str | None,
) -> str | None:
    if not sample_id:
        return None
    for candidate in bio_sequence_public_workspace_entry_acceptance_sample_ids():
        if candidate == sample_id:
            return candidate
    return None


def bio_sequence_public_workspace_entry_formal_output_inventory(
) -> Tuple[BioSequencePublicFormalOutputRecord, ...]:
    return bio_sequence_public_workspace_entry_contract().formal_output_inventory


def bio_sequence_public_workspace_entry_formal_output_count() -> int:
    return len(bio_sequence_public_workspace_entry_formal_output_inventory())


def bio_sequence_public_workspace_entry_formal_output_get(
    index: int,
) -> BioSequencePublicFormalOutputRecord | None:
    formal_outputs = bio_sequence_public_workspace_entry_formal_output_inventory()
    if index < 0 or index >= len(formal_outputs):
        return None
    return formal_outputs[index]


def bio_sequence_public_workspace_entry_formal_output_find(
    public_sample_id: str | None,
    object_kind: BioSequenceObjectKind | str | None = None,
) -> BioSequencePublicFormalOutputRecord | None:
    if not public_sample_id:
        return None

    expected_object_kind = None
    if object_kind is not None:
        expected_object_kind = (
            object_kind
            if isinstance(object_kind, BioSequenceObjectKind)
            else _object_kind(str(object_kind))
        )

    for record in bio_sequence_public_workspace_entry_formal_output_inventory():
        if record.public_sample_id != public_sample_id:
            continue
        if expected_object_kind is not None and record.object_kind is not expected_object_kind:
            continue
        return record
    return None


def bio_sequence_public_workspace_entry_integration_targets() -> Tuple[str, ...]:
    return bio_sequence_public_workspace_entry_contract().integration_targets


def bio_sequence_public_workspace_entry_integration_target_count() -> int:
    return len(bio_sequence_public_workspace_entry_integration_targets())


def bio_sequence_public_workspace_entry_integration_target_get(
    index: int,
) -> str | None:
    integration_targets = bio_sequence_public_workspace_entry_integration_targets()
    if index < 0 or index >= len(integration_targets):
        return None
    return integration_targets[index]


def bio_sequence_public_workspace_entry_integration_target_find(
    target: str | None,
) -> str | None:
    if not target:
        return None
    for candidate in bio_sequence_public_workspace_entry_integration_targets():
        if candidate == target:
            return candidate
    return None


def bio_sequence_public_acceptance_evaluation() -> Mapping[str, Any]:
    return dict(_bio_sequence_public_acceptance_payload())


@lru_cache(maxsize=1)
def bio_sequence_public_acceptance_evaluation_contract() -> (
    BioSequencePublicAcceptanceEvaluation
):
    evaluation = bio_sequence_evaluate_acceptance(public_only=True)
    return BioSequencePublicAcceptanceEvaluation(
        metrics={str(metric_id): float(value) for metric_id, value in evaluation.metrics.items()},
        sample_reports=tuple(
            BioSequencePublicAcceptanceSampleReport(
                sample_id=sample_report.sample_id,
                observed_object_kind=sample_report.observed_object_kind,
                observed_asset_kind=sample_report.observed_asset_kind,
                observed_record_count=sample_report.observed_record_count,
                observed_total_bases=sample_report.observed_total_bases,
                observed_ambiguous_bases=sample_report.observed_ambiguous_bases,
                observed_bridge_required=sample_report.observed_bridge_required,
                passed=sample_report.passed,
            )
            for sample_report in evaluation.sample_reports
        ),
        passed=evaluation.passed,
        failing_gate_ids=evaluation.failing_gate_ids,
    )


def bio_sequence_public_delivery_coverage() -> Mapping[str, Any]:
    return dict(_bio_sequence_public_delivery_coverage_payload())


@lru_cache(maxsize=1)
def bio_sequence_public_foundation_packet_contract() -> BioSequencePublicFoundationPacket:
    packet = bio_sequence_foundation_packet()
    return BioSequencePublicFoundationPacket(
        packet=packet.packet,
        stage=packet.stage,
        version_semantics=packet.version_semantics,
        frozen_objects=packet.frozen_objects,
        public_capabilities=packet.public_capabilities,
        internal_validation_only_capabilities=packet.internal_validation_only_capabilities,
        formal_objects=packet.formal_objects,
        workflows=packet.workflows,
        acceptance_gates=packet.acceptance_gates,
        acceptance_samples=packet.acceptance_samples,
        template_assets=packet.template_assets,
        external_bridges=packet.external_bridges,
        promotion_rules=packet.promotion_rules,
        stage_deliverables=packet.stage_deliverables,
        asset_paths=packet.asset_paths,
        integration_targets=packet.integration_targets,
        shared_foundation_alignment=packet.shared_foundation_alignment,
        reference_alignment=packet.reference_alignment,
        handoff_contracts=packet.handoff_contracts,
        hardware_evaluation_lanes=packet.hardware_evaluation_lanes,
        degradation_paths=packet.degradation_paths,
        delivery_coverage=packet.delivery_coverage,
        freeze_readiness_report=packet.freeze_readiness_report,
        stage_exit_criteria=packet.stage_exit_criteria,
    )


def bio_sequence_public_foundation_packet() -> Mapping[str, Any]:
    return dict(_bio_sequence_public_foundation_packet_payload())


@lru_cache(maxsize=1)
def bio_sequence_public_foundation_manifest_contract() -> BioSequencePublicFoundationManifest:
    foundation_packet = bio_sequence_public_foundation_packet_contract()
    workspace_entry = bio_sequence_foundation_workspace_entry()
    return BioSequencePublicFoundationManifest(
        stage=foundation_packet.stage,
        foundation_packet=foundation_packet,
        public_samples=workspace_entry.public_samples,
        acceptance_evaluation=bio_sequence_public_acceptance_evaluation_contract(),
        workspace_entry=bio_sequence_public_workspace_entry_contract(),
        stage_deliverables=foundation_packet.stage_deliverables,
        workflows=foundation_packet.workflows,
        acceptance_gates=foundation_packet.acceptance_gates,
        template_assets=foundation_packet.template_assets,
        asset_manifest=bio_sequence_asset_manifest(),
        asset_inventory=workspace_entry.asset_inventory,
        asset_paths=foundation_packet.asset_paths,
        public_sample_ids=bio_sequence_public_sample_ids(),
        delivery_coverage=foundation_packet.delivery_coverage,
        freeze_readiness_report=foundation_packet.freeze_readiness_report,
        shared_foundation_alignment=foundation_packet.shared_foundation_alignment,
        reference_alignment=foundation_packet.reference_alignment,
        handoff_contracts=foundation_packet.handoff_contracts,
        degradation_paths=foundation_packet.degradation_paths,
    )


def bio_sequence_public_foundation_manifest() -> Mapping[str, Any]:
    return dict(_bio_sequence_public_foundation_manifest_payload())


def bio_sequence_public_freeze_readiness_report() -> Mapping[str, Any]:
    return dict(_bio_sequence_public_freeze_readiness_report_payload())


def _bio_sequence_public_formal_output_workspace_path(
    public_sample_id: str,
    object_kind: BioSequenceObjectKind,
) -> str:
    _ = object_kind
    return _PUBLIC_FORMAL_OUTPUT_WORKSPACE_PATHS.get(public_sample_id, "")


def bio_sequence_public_formal_output_inventory() -> Tuple[BioSequencePublicFormalOutputRecord, ...]:
    public_samples = bio_sequence_acceptance_samples(public_only=True)
    records_by_id = {
        record.record_id: record for record in bio_sequence_archive_records()
    }
    inventory: list[BioSequencePublicFormalOutputRecord] = []
    seen: set[tuple[str, str]] = set()

    for sample in public_samples:
        candidate_records: list[BioSequenceArchiveRecord] = []
        if sample.source_archive_record_id:
            direct_record = records_by_id.get(sample.source_archive_record_id)
            if direct_record is not None:
                candidate_records.append(direct_record)
        candidate_records.extend(
            record
            for record in records_by_id.values()
            if sample.sample_id in record.source_sample_ids
        )

        for record in candidate_records:
            dedupe_key = (sample.sample_id, record.object_kind.value)
            if dedupe_key in seen:
                continue
            seen.add(dedupe_key)
            inventory.append(
                BioSequencePublicFormalOutputRecord(
                    public_sample_id=sample.sample_id,
                    display_name=(
                        sample.title if sample.source_archive_record_id else record.display_name
                    ),
                    object_kind=record.object_kind,
                    template_id=record.template_id,
                    workflow_ids=record.workflow_ids,
                    integration_targets=record.integration_targets,
                    archive_scope=record.archive_scope,
                    archive_asset_path=bio_sequence_asset_path(
                        "bio_sequence_formal_asset_archive"
                    ),
                    workspace_path=_bio_sequence_public_formal_output_workspace_path(
                        sample.sample_id,
                        record.object_kind,
                    ),
                )
            )

    return tuple(inventory)


def bio_sequence_public_formal_output_find(
    public_sample_id: str,
    object_kind: BioSequenceObjectKind | str | None = None,
) -> BioSequencePublicFormalOutputRecord | None:
    expected_object_kind = None
    if object_kind is not None:
        expected_object_kind = (
            object_kind
            if isinstance(object_kind, BioSequenceObjectKind)
            else _object_kind(str(object_kind))
        )

    for record in bio_sequence_public_formal_output_inventory():
        if record.public_sample_id != public_sample_id:
            continue
        if expected_object_kind is not None and record.object_kind is not expected_object_kind:
            continue
        return record
    return None


def _bio_sequence_public_foundation_packet_payload() -> Dict[str, Any]:
    return bio_sequence_public_foundation_packet_contract().to_dict()


def _bio_sequence_public_foundation_manifest_payload() -> Dict[str, Any]:
    return bio_sequence_public_foundation_manifest_contract().to_dict()


def _write_bio_sequence_archive_json(path: Path, payload: Any) -> str:
    path.write_text(json.dumps(payload, indent=2, ensure_ascii=True), encoding="utf-8")
    return str(path)


def bio_sequence_archive_workspace(root: str | Path) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    payloads = _bio_sequence_archive_payloads()
    written = bio_sequence_archive_assets(root_path)
    outputs = {
        "foundation_packet": "foundation_packet.json",
        "acceptance_evaluation": "acceptance_evaluation.json",
        "delivery_coverage": "delivery_coverage.json",
        "freeze_readiness_report": "freeze_readiness_report.json",
        "workspace_entry": "workspace_entry.json",
        "foundation_manifest": "foundation_manifest.json",
        "asset_manifest": "asset_manifest.json",
    }

    for key, file_name in outputs.items():
        written[key] = _write_bio_sequence_archive_json(root_path / file_name, payloads[key])
    return written


def bio_sequence_archive_public_workspace(root: str | Path) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    payloads = _bio_sequence_archive_payloads(public_only_acceptance=True)
    payloads["foundation_packet"] = _bio_sequence_public_foundation_packet_payload()
    payloads["acceptance_evaluation"] = _bio_sequence_public_acceptance_payload()
    payloads["delivery_coverage"] = _bio_sequence_public_delivery_coverage_payload()
    payloads["freeze_readiness_report"] = _bio_sequence_public_freeze_readiness_report_payload()
    payloads["workspace_entry"] = _bio_sequence_public_workspace_entry_payload()
    payloads["foundation_manifest"] = _bio_sequence_public_foundation_manifest_payload()
    written = bio_sequence_archive_assets(root_path)
    outputs = {
        "foundation_packet": "foundation_packet.json",
        "acceptance_evaluation": "acceptance_evaluation.json",
        "delivery_coverage": "delivery_coverage.json",
        "freeze_readiness_report": "freeze_readiness_report.json",
        "workspace_entry": "workspace_entry.json",
        "foundation_manifest": "foundation_manifest.json",
        "asset_manifest": "asset_manifest.json",
    }

    for key, file_name in outputs.items():
        written[key] = _write_bio_sequence_archive_json(root_path / file_name, payloads[key])
    return written


def bio_sequence_archive_foundation(root: str | Path) -> Dict[str, str]:
    root_path = Path(root)
    root_path.mkdir(parents=True, exist_ok=True)

    payloads = _bio_sequence_archive_payloads()
    written = bio_sequence_archive_assets(root_path)
    outputs = {
        "foundation_packet": "bio_sequence_foundation_packet.json",
        "acceptance_evaluation": "bio_sequence_acceptance_evaluation.json",
        "delivery_coverage": "bio_sequence_delivery_coverage.json",
        "freeze_readiness_report": "bio_sequence_freeze_readiness_report.json",
        "workspace_entry": "bio_sequence_foundation_workspace_entry.json",
        "foundation_manifest": "bio_sequence_foundation_manifest.json",
        "asset_manifest": "bio_sequence_asset_manifest.json",
    }

    for key, file_name in outputs.items():
        written[key] = _write_bio_sequence_archive_json(root_path / file_name, payloads[key])
    return written


def bio_sequence_foundation_manifest() -> Mapping[str, Any]:
    foundation_packet = bio_sequence_foundation_packet()
    workspace_entry = bio_sequence_foundation_workspace_entry()
    acceptance_evaluation = workspace_entry.acceptance_evaluation
    workflow_asset_packs = bio_sequence_workflow_asset_packs()
    delivery_coverage = bio_sequence_delivery_coverage()
    freeze_readiness_report = bio_sequence_freeze_readiness_report()
    return {
        "stage": foundation_packet.stage,
        "surface_packet": foundation_packet.surface_packet.to_dict(),
        "foundation_packet": foundation_packet.to_dict(),
        "public_samples": _plain_value(workspace_entry.public_samples),
        "acceptance_evaluation": acceptance_evaluation.to_dict(),
        "workspace_entry": workspace_entry.to_dict(),
        "stage_deliverables": _plain_value(foundation_packet.stage_deliverables),
        "workflows": _plain_value(foundation_packet.workflows),
        "acceptance_gates": _plain_value(foundation_packet.acceptance_gates),
        "template_assets": _plain_value(foundation_packet.template_assets),
        "archive_records": _plain_value(bio_sequence_archive_records()),
        "archive_asset_packs": _plain_value(workflow_asset_packs),
        "workflow_asset_packs": _plain_value(workflow_asset_packs),
        "archive_validation": _plain_value(_archive_validation_reports()),
        "asset_manifest": list(bio_sequence_asset_manifest()),
        "asset_inventory": dict(workspace_entry.asset_inventory),
        "asset_paths": list(foundation_packet.asset_paths),
        "public_sample_ids": list(bio_sequence_public_sample_ids()),
        "delivery_coverage": delivery_coverage.to_dict(),
        "freeze_readiness_report": freeze_readiness_report.to_dict(),
        "shared_foundation_alignment": dict(
            foundation_packet.shared_foundation_alignment
        ),
        "reference_alignment": dict(foundation_packet.reference_alignment),
        "handoff_contracts": dict(foundation_packet.handoff_contracts),
        "degradation_paths": dict(foundation_packet.degradation_paths),
    }


__all__ = [
    "BIO_SEQUENCE_FOUNDATION_PACKET",
    "BIO_SEQUENCE_FOUNDATION_STAGE",
    "BIO_SEQUENCE_FOUNDATION_VERSION",
    "BioSequenceAcceptanceEvaluation",
    "BioSequenceAcceptanceGate",
    "BioSequenceAcceptanceSample",
    "BioSequenceAcceptanceSampleReport",
    "BioSequenceArchiveValidationReport",
    "BioSequenceArchiveRecord",
    "BioSequenceAssetKind",
    "BioSequenceCommitmentLevel",
    "BioSequenceDeliveryCoverage",
    "BioSequenceExternalBridge",
    "BioSequenceFormalAssetPack",
    "BioSequenceFormalObject",
    "BioSequenceFreezeReadinessReport",
    "BioSequenceFormatKind",
    "BioSequenceFoundationPacket",
    "BioSequenceFoundationWorkspaceEntry",
    "BioSequenceGateDimension",
    "BioSequenceInputRouteContract",
    "BioSequenceMoleculeKind",
    "BioSequenceObjectKind",
    "BioSequencePromotionRule",
    "BioSequencePublicAcceptanceEvaluation",
    "BioSequencePublicAcceptanceSampleReport",
    "BioSequencePublicFoundationManifest",
    "BioSequencePublicFoundationPacket",
    "BioSequencePublicFormalOutputRecord",
    "BioSequencePublicFormalOutputSample",
    "BioSequencePublicWorkspaceEntry",
    "BioSequenceStageDeliverable",
    "BioSequenceSupportLevel",
    "BioSequenceTemplateAsset",
    "BioSequenceWorkflowAssetPack",
    "BioSequenceWorkflowContract",
    "bio_sequence_archive_assets",
    "bio_sequence_acceptance_gate_find",
    "bio_sequence_acceptance_gates",
    "bio_sequence_acceptance_sample_id_find",
    "bio_sequence_acceptance_sample_ids",
    "bio_sequence_acceptance_sample_find",
    "bio_sequence_acceptance_samples",
    "bio_sequence_archive_record_find",
    "bio_sequence_archive_records",
    "bio_sequence_archive_foundation",
    "bio_sequence_archive_public_workspace",
    "bio_sequence_archive_workspace",
    "bio_sequence_asset_manifest",
    "bio_sequence_validate_formal_asset_archive",
    "bio_sequence_compare_assets",
    "bio_sequence_delivery_coverage",
    "bio_sequence_degradation_paths",
    "bio_sequence_evaluate_acceptance",
    "bio_sequence_external_bridge_find",
    "bio_sequence_external_bridges",
    "bio_sequence_formal_asset_pack_find",
    "bio_sequence_formal_asset_packs",
    "bio_sequence_formal_object_find",
    "bio_sequence_formal_objects",
    "bio_sequence_freeze_readiness_report",
    "bio_sequence_foundation_manifest",
    "bio_sequence_foundation_packet",
    "bio_sequence_foundation_workspace_entry",
    "bio_sequence_handoff_contracts",
    "bio_sequence_input_route_contract_find",
    "bio_sequence_input_route_contracts",
    "bio_sequence_integration_targets",
    "bio_sequence_internal_validation_capabilities",
    "bio_sequence_promotion_rule_find",
    "bio_sequence_promotion_rules",
    "bio_sequence_public_acceptance_evaluation",
    "bio_sequence_public_acceptance_evaluation_contract",
    "bio_sequence_public_delivery_coverage",
    "bio_sequence_public_foundation_manifest_contract",
    "bio_sequence_public_foundation_manifest",
    "bio_sequence_public_foundation_packet",
    "bio_sequence_public_foundation_packet_contract",
    "bio_sequence_public_capabilities",
    "bio_sequence_public_formal_output_find",
    "bio_sequence_public_formal_output_inventory",
    "bio_sequence_public_formal_output_sample_find",
    "bio_sequence_public_formal_output_sample_id_find",
    "bio_sequence_public_formal_output_sample_ids",
    "bio_sequence_public_formal_output_samples",
    "bio_sequence_public_freeze_readiness_report",
    "bio_sequence_public_sample_id_find",
    "bio_sequence_public_sample_ids",
    "bio_sequence_public_workspace_asset_path",
    "bio_sequence_public_workspace_entry",
    "bio_sequence_public_workspace_entry_acceptance_sample_id_count",
    "bio_sequence_public_workspace_entry_acceptance_sample_id_find",
    "bio_sequence_public_workspace_entry_acceptance_sample_id_get",
    "bio_sequence_public_workspace_entry_acceptance_sample_ids",
    "bio_sequence_public_workspace_entry_contract",
    "bio_sequence_public_workspace_entry_formal_output_count",
    "bio_sequence_public_workspace_entry_formal_output_find",
    "bio_sequence_public_workspace_entry_formal_output_get",
    "bio_sequence_public_workspace_entry_formal_output_inventory",
    "bio_sequence_public_workspace_entry_id",
    "bio_sequence_public_workspace_entry_integration_target_count",
    "bio_sequence_public_workspace_entry_integration_target_find",
    "bio_sequence_public_workspace_entry_integration_target_get",
    "bio_sequence_public_workspace_entry_integration_targets",
    "bio_sequence_public_workspace_entry_public_sample_id_count",
    "bio_sequence_public_workspace_entry_public_sample_id_find",
    "bio_sequence_public_workspace_entry_public_sample_id_get",
    "bio_sequence_public_workspace_entry_public_sample_ids",
    "bio_sequence_public_workspace_integration_target_find",
    "bio_sequence_public_workspace_integration_targets",
    "bio_sequence_public_workspace_packet_id",
    "bio_sequence_reference_alignment",
    "bio_sequence_shared_foundation_alignment",
    "bio_sequence_stage_deliverable_find",
    "bio_sequence_stage_deliverables",
    "bio_sequence_template_asset_find",
    "bio_sequence_template_assets",
    "bio_sequence_workflow_contract_find",
    "bio_sequence_workflow_contracts",
    "bio_sequence_workflow_asset_pack_find",
    "bio_sequence_workflow_asset_packs",
]
